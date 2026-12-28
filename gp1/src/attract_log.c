#include "host_path_io.h"
/* Diagnostic log for the five shipped menu-idle demos.
 *
 * Original playback (0x4684A0) runs one simulation step per recorded frame
 * until the recorded clock catches up with the host clock, so physics follows
 * the recording. Everything else in a host frame runs once per presented
 * frame: the demo camera picks a view every four simulation seconds through
 * the shared gameplay generator (0x45889D -> 0x469084), and rendering feeds
 * camera, visibility and visual-generator state back into simulation
 * (docs/DEMO-TOOLS.md). This log records each step and every frame in which
 * work outside the steps drew from either generator, so two logs of the same
 * demo can be compared to find the first step at which they part.
 *
 * The log only reads guest memory. See docs/ATTRACT-DEMOS.md#diagnostic-log. */
#include "win32hle.h"
#include "attract_log.h"
#include "ship_collisions.h"
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include <time.h>

enum { MAX_RECORDS = 512, MAX_EVENTS = 512, RECORDING_BYTES = 4096 * 8,
       FRONTEND_SETTLE_MS = 2000, FRONTEND_LIMIT_MS = 30000, MAX_DRAWS = 1 << 20 };
enum { IDLE, FLYING, ENDED };

static int enabled, state, have_settings, seeds_valid, recording_logged, renderer_logged, frontend_valid;
static char directory[PATH_MAX], path[PATH_MAX], renderer_text[640];
static GPConfig settings;
static FILE *out;
static uint32_t buffer, record_time, record_mask, record_index, demo, selector, shipped;
static uint64_t steps, frames, presents, steps_this_frame, zero_step_frames, max_steps_in_frame;
static uint64_t second_frames, second_presents, second_steps, second_zero, second_max;
static uint32_t second_start, end_host, frontend_idle_since;
static uint32_t gameplay_seed, visual_seed, camera_time, camera_mode;
static uint64_t step_draws[2], outside_draws[2], camera_switches, outside_frames;
static uint32_t objectives[6], exit_code, menu_gate, pause_flag, contact_time, contact_count, mission_root;
static int32_t health, min_health;
static uint32_t last_sim, frontend_last[7];
static unsigned record_count, event_count;
static struct { int32_t id; uint8_t flags, category; uint32_t object; } records[MAX_RECORDS];
static struct { uint8_t id, active, condition; } events[MAX_EVENTS];
/* Camera and view words that original simulation consumes (docs/DEMO-TOOLS.md). */
static const uint32_t view_words[] = {0x53116c, 0x53117c, 0x531150, 0x509444, 0x509458, 0x531240, 0x531224, 0x531228, 0x50944c};
static const uint32_t objective_words[6] = {0x531fcc, 0x5321b8, 0x5321b4, 0x5321ac, 0x5321a0, 0x5321a8};
static const char *objective_names[6] = {"defined", "completed", "shown", "failed", "accomplished", "accomplished_time"};

static uint32_t read32(uint32_t address) { uint32_t v; memcpy(&v, hle_ptr(address), 4); return v; }
static uint16_t read16(uint32_t address) { uint16_t v; memcpy(&v, hle_ptr(address), 2); return v; }
static long draws(uint32_t from, uint32_t to) {
    /* Both OEM generators (0x469060 visual, 0x469084 gameplay) step seed*0x3039+1. */
    for (long n = 0; n <= MAX_DRAWS; ++n) { if (from == to) return n; from = from * 0x3039u + 1u; }
    return -1; /* reseeded (0x4690A8) or more than MAX_DRAWS draws */
}
static uint32_t view_hash(void) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < sizeof view_words / sizeof *view_words; ++i)
        for (unsigned b = 0; b < 4; ++b) h = (h ^ MEM8(view_words[i] + b)) * 16777619u;
    return h;
}
static const char *exit_meaning(uint32_t code) {
    return code == 0 ? "none" : code == 12 ? "return to the menu (original end of replay, cutoff or Escape)" : "not the replay end";
}

static void log_changes(uint32_t t);

static void close_log(const char *reason) {
    if (!out) return;
    fprintf(out, "CLOSED %s\n", reason);
    fclose(out);
    out = NULL;
    fprintf(stderr, "[attract-log] %s %u log closed (%s): %s\n", shipped ? "Demo" : "Replay index", demo, reason, path);
    state = IDLE;
}
static void finish_at_exit(void) { close_log("game closed"); }

void gp_attract_log_configure(int on, const char *config_path, const GPConfig *config) {
    enabled = !!on;
    if (!enabled) return;
    char *chosen = gp_host_getenv_path("GP_ATTRACT_LOG_DIR");
    int n;
    if (chosen && *chosen) n = snprintf(directory, sizeof directory, "%s", chosen);
    else {
        const char *slash = config_path ? strrchr(config_path, '/') : NULL;
        n = slash ? snprintf(directory, sizeof directory, "%.*s/attract-logs", (int)(slash - config_path), config_path)
                  : snprintf(directory, sizeof directory, "attract-logs");
    }
    free(chosen);
    if (n < 0 || n >= (int)sizeof directory) {
        fprintf(stderr, "[attract-log] Log directory path is too long; attract logging is off\n");
        enabled = 0;
        return;
    }
    if (config) { settings = *config; have_settings = 1; }
    atexit(finish_at_exit);
    fprintf(stderr, "[attract-log] On: each shipped demo writes a log in %s\n", directory);
}

static void open_log(int shipped_demo) {
#ifdef _WIN32
    _mkdir(directory);
#else
    mkdir(directory, 0775); /* existing directory is fine; fopen reports real failures */
#endif
    time_t now = time(NULL);
    struct tm local;
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &local);
    demo = MEM32(0x505350);
    selector = MEM32(0x509e88);
    shipped = !!shipped_demo;
    int n = shipped ? snprintf(path, sizeof path, "%s/attract-%s-demo%u.log", directory, stamp, demo)
                    : snprintf(path, sizeof path, "%s/attract-%s-replay.log", directory, stamp);
    if (n < 0 || n >= (int)sizeof path || !(out = gp_host_fopen(path, "w"))) {
        fprintf(stderr, "[attract-log] Cannot write the demo %u log in %s\n", demo, directory);
        out = NULL;
        return;
    }
    setvbuf(out, NULL, _IOFBF, 1 << 16);
    char created[64];
    strftime(created, sizeof created, "%Y-%m-%d %H:%M:%S %z", &local);
    const char *build = getenv("GP_BUILD_SHA256");
    fprintf(out, "# G-Police: Recommissioned attract diagnostic log, format 1\n"
                 "# Written because [Diagnostics] AttractLog = true. It only reads game state.\n"
                 "created %s\nbuild_sha256 %s\n", created, build && *build ? build : "unknown (launch through scripts/play_native.py)");
    fprintf(out, "demo %u selector %u (original zero-based selectors 47..51 are demos 1..5) replay_flag %u custom_buffer %u\n",
            demo, selector, MEM32(0x509e64), MEM32(0x509e68));
    fprintf(out, "classification %s\n", shipped
            ? "shipped menu-idle demo (replay flag set, no custom buffer, index 1..5, selector 47..51)"
            : "NOT a shipped demo: a replay outside the attract scope, so the configured collision rules apply");
    fprintf(out, "civilian_collisions preference %s effective %s (shipped demos use the original rules)\n",
            gp_ship_collision_preference() ? "on" : "off", gp_ship_collision_effective() ? "on" : "off");
    fprintf(out, "random_at_mission_begin gameplay %08x visual %08x frame_phase %u\n",
            MEM32(0x50b034), MEM32(0x50b030), MEM8(0x509ea0));
    fprintf(out, "guest_options 0x504fd0..0x504fdf");
    for (unsigned i = 0; i < 16; ++i) fprintf(out, " %02x", MEM8(0x504fd0 + i));
    fprintf(out, " (traffic 0x504fdd=%u, view depth 0x504fde=%u)\n", MEM8(0x504fdd), MEM8(0x504fde));
    if (renderer_text[0]) fprintf(out, "presentation %s\n", renderer_text);
    if (have_settings) {
        fprintf(out, "--- active configuration ---\n");
        gp_config_report(&settings, out);
    }
    fprintf(out,
        "--- legend ---\n"
        "S step t=simulation ms r=record index m=recorded action mask f=host frame.step within frame\n"
        "  g/v=gameplay/visual generator after the step +draws during it, ph=frame phase 0x509ea0\n"
        "  pos/vel=player transform+0x68/+0x80, o=heading,pitch,bank (65536 per turn), hp=health\n"
        "  thr=throttle demand/state/mode, cam=demo camera mode, vw=view/camera word hash, x=mission exit code\n"
        "F frame where work outside the steps changed a generator or the camera (camera switch draws one)\n"
        "P once per host second: frames, presented frames, steps, frames without a step, most steps in a frame\n"
        "E state change: objectives, events, mission records, health, contact, exit code, pause\n"
        "M frontend after the demo: descriptor 0x506c18, active 0x506c1c, kind 0x50535c, pages, action, gate\n"
        "--- demo ---\n");
    fflush(out);
    fprintf(stderr, shipped ? "[attract-log] Demo %u: %s\n" : "[attract-log] Replay outside the attract scope (index %u): %s\n",
            demo, path);
    state = FLYING;
    seeds_valid = recording_logged = frontend_valid = 0;
    buffer = record_time = record_mask = record_index = 0;
    steps = frames = presents = steps_this_frame = zero_step_frames = max_steps_in_frame = 0;
    second_frames = second_presents = second_steps = second_zero = second_max = 0;
    second_start = hle_ticks_ms();
    memset(step_draws, 0, sizeof step_draws);
    memset(outside_draws, 0, sizeof outside_draws);
    camera_switches = outside_frames = 0;
    camera_time = MEM32(0x531954);
    camera_mode = MEM32(0x531184);
    for (unsigned i = 0; i < 6; ++i) objectives[i] = MEM32(objective_words[i]);
    exit_code = MEM32(0x531940);
    menu_gate = MEM32(0x5324ac);
    pause_flag = MEM32(0x532494);
    health = min_health = INT32_MIN;
    contact_time = contact_count = 0;
    mission_root = 0;
    record_count = event_count = 0;
    last_sim = 0;
}

void gp_attract_log_mission_begin(int shipped_demo) {
    if (!enabled) return;
    if (out) close_log("a new mission began before the frontend settled");
    /* Any replay is logged: one the attract scope misses would also miss the
     * collision exemption, which the header's classification line shows. */
    if (shipped_demo || MEM32(0x509e64)) open_log(shipped_demo);
}

void gp_attract_log_mission_event(int begin, int shipped_demo) {
    if (begin) gp_attract_log_mission_begin(shipped_demo);
    else gp_attract_log_teardown();
}

/* Common teardown 0x458c2a. Original playback ends a demo after its last
 * step (0x468586 or 0x458872), so the exit code is first seen here. */
void gp_attract_log_teardown(void) {
    if (!out || state != FLYING) return;
    log_changes(last_sim);
    if (state == FLYING) {
        fprintf(out, "END t=%u teardown with exit code %u (%s) after %" PRIu64 " steps\n", last_sim, MEM32(0x531940),
                exit_meaning(MEM32(0x531940)), steps);
        fflush(out);
        state = ENDED;
        end_host = hle_ticks_ms();
        frontend_idle_since = 0;
    }
    fprintf(out, "E teardown replay_ended %u cursor %u exit %u\n", MEM32(0x5324b4), MEM32(0x5324b0), MEM32(0x531940));
}

void gp_attract_log_buffer(uint32_t data) {
    if (out && state == FLYING) buffer = data;
}

void gp_attract_log_record(void) {
    if (!out || state != FLYING || !buffer) return;
    uint32_t cursor = MEM32(0x5324b0);
    if (cursor < 8 || cursor > RECORDING_BYTES) return;
    record_index = cursor / 8 - 1;
    record_time = read32(buffer + cursor - 8);
    record_mask = read32(buffer + cursor - 4);
    if (!recording_logged) {
        uint64_t h = 14695981039346656037ull;
        for (uint32_t i = 0; i < RECORDING_BYTES; ++i) h = (h ^ MEM8(buffer + i)) * 1099511628211ull;
        fprintf(out, "recording buffer %08x bytes %u fnv1a64 %016" PRIx64 " last_record_time %u\n",
                buffer, RECORDING_BYTES, h, read32(buffer + RECORDING_BYTES - 8));
        recording_logged = 1;
    }
}

static void log_mission_data(uint32_t t) {
    uint32_t root = MEM32(0x5321e8);
    if (!root) { mission_root = 0; return; }
    unsigned count = read16(root), ecount = read16(root + 4);
    if (count > MAX_RECORDS || ecount > MAX_EVENTS) return;
    int fresh = root != mission_root || count != record_count || ecount != event_count;
    if (fresh) fprintf(out, "E t=%u mission data root %08x records %u events %u\n", t, root, count, ecount);
    uint32_t node = read32(root + 8);
    for (unsigned i = 0; i < count && node; ++i) {
        int32_t id = (int32_t)read32(node + 4);
        uint8_t flags = MEM8(node + 8), category = MEM8(node + 9);
        uint32_t object = (flags & 2) && category <= 4 ? read32(node + 0x18) : 0;
        if (!fresh && (records[i].flags != flags || records[i].object != object)) {
            fprintf(out, "E t=%u record %u id %d category %u flags %02x->%02x object %08x->%08x",
                    t, i, id, category, records[i].flags, flags, records[i].object, object);
            uint32_t transform = object ? read32(object + 0x2c) : 0;
            if (transform) fprintf(out, " pos %d,%d,%d", (int32_t)read32(transform + 0x68),
                                   (int32_t)read32(transform + 0x6c), (int32_t)read32(transform + 0x70));
            fputc('\n', out);
        }
        records[i].id = id; records[i].flags = flags; records[i].category = category; records[i].object = object;
        node = read32(node);
    }
    uint32_t table = read32(root + 0x10);
    for (unsigned i = 0; i < ecount && table; ++i) {
        uint32_t event = read32(table + 4 * i);
        if (!event) continue;
        uint8_t id = MEM8(event), active = MEM8(event + 1), condition = MEM8(event + 2);
        if (!fresh && (events[i].active != active || events[i].condition != condition))
            fprintf(out, "E t=%u event %u id %u active %u->%u condition %u->%u\n",
                    t, i, id, events[i].active, active, events[i].condition, condition);
        events[i].id = id; events[i].active = active; events[i].condition = condition;
    }
    mission_root = root; record_count = count; event_count = ecount;
}

static void log_changes(uint32_t t) {
    for (unsigned i = 0; i < 6; ++i) {
        uint32_t v = MEM32(objective_words[i]);
        if (v != objectives[i]) fprintf(out, "E t=%u objectives %s %08x->%08x\n", t, objective_names[i], objectives[i], v);
        objectives[i] = v;
    }
    uint32_t v = MEM32(0x5324ac);
    if (v != menu_gate) fprintf(out, "E t=%u gate 0x5324ac %08x->%08x\n", t, menu_gate, v);
    menu_gate = v;
    v = MEM32(0x532494);
    if (v != pause_flag) fprintf(out, "E t=%u pause %u->%u\n", t, pause_flag, v);
    pause_flag = v;
    log_mission_data(t);
    v = MEM32(0x531940);
    if (v != exit_code) {
        fprintf(out, "E t=%u exit code %u->%u: %s; replay_ended %u cursor %u\n", t, exit_code, v, exit_meaning(v),
                MEM32(0x5324b4), MEM32(0x5324b0));
        exit_code = v;
        if (v) {
            fprintf(out, "END t=%u steps %" PRIu64 " last_record %u frames %" PRIu64 " min_health %d exit %u (%s)\n"
                         "END draws in steps gameplay %" PRIu64 " visual %" PRIu64 "; outside steps gameplay %" PRIu64
                         " visual %" PRIu64 " in %" PRIu64 " frames; camera switches %" PRIu64 "\n"
                         "END frames without a step %" PRIu64 ", most steps in one frame %" PRIu64 "\n",
                    t, steps, record_index, frames, min_health, v, exit_meaning(v), step_draws[0], step_draws[1],
                    outside_draws[0], outside_draws[1], outside_frames, camera_switches, zero_step_frames, max_steps_in_frame);
            fprintf(out, "END objectives defined %08x completed %08x shown %08x failed %08x accomplished %u\n",
                    objectives[0], objectives[1], objectives[2], objectives[3], objectives[4]);
            fflush(out);
            state = ENDED;
            end_host = hle_ticks_ms();
            frontend_idle_since = 0;
        }
    }
}

void gp_attract_log_step(void) {
    if (!out || state != FLYING) return;
    uint32_t t = MEM32(0x509e90), g = MEM32(0x50b034), vis = MEM32(0x50b030);
    long dg = seeds_valid ? draws(gameplay_seed, g) : 0, dv = seeds_valid ? draws(visual_seed, vis) : 0;
    if (dg > 0) step_draws[0] += (uint64_t)dg;
    if (dv > 0) step_draws[1] += (uint64_t)dv;
    gameplay_seed = g; visual_seed = vis; seeds_valid = 1;
    ++steps; ++steps_this_frame; ++second_steps;
    last_sim = t;
    fprintf(out, "S %" PRIu64 " t=%u r=%u m=%08x f=%" PRIu64 ".%" PRIu64 " g=%08x+%ld v=%08x+%ld ph=%u",
            steps, t, record_index, record_mask, frames, steps_this_frame, g, dg, vis, dv, MEM8(0x509ea0));
    uint32_t player = MEM32(0x531314);
    int32_t hp = INT32_MIN;
    uint32_t collider = 0;
    if (player) {
        uint32_t transform = read32(player + 0x2c);
        collider = read32(player + 0x34);
        if (transform)
            fprintf(out, " pos=%d,%d,%d vel=%d,%d,%d", (int32_t)read32(transform + 0x68), (int32_t)read32(transform + 0x6c),
                    (int32_t)read32(transform + 0x70), (int32_t)read32(transform + 0x80), (int32_t)read32(transform + 0x84),
                    (int32_t)read32(transform + 0x88));
        hp = (int32_t)read32(player + 0x1f3);
        fprintf(out, " o=%u,%u,%u hp=%d thr=%d/%u/%u", MEM16(0x5095b4), MEM16(0x5095b6), MEM16(0x5095b8), hp,
                (int16_t)read16(player + 0x17b), MEM8(player + 0x17f), MEM8(player + 0x180));
    }
    fprintf(out, " cam=%u vw=%08x x=%u\n", MEM32(0x531184), view_hash(), MEM32(0x531940));
    if (hp != INT32_MIN) {
        if (health != INT32_MIN && hp != health) fprintf(out, "E t=%u health %d->%d\n", t, health, hp);
        health = hp;
        if (min_health == INT32_MIN || hp < min_health) min_health = hp;
    }
    if (collider) {
        uint32_t ct = read32(collider + 0xc4), cc = read32(collider + 0xc8);
        if (ct != contact_time || cc != contact_count) {
            if (contact_time || contact_count) fprintf(out, "E t=%u contact callback time %u count %u\n", t, ct, cc);
            contact_time = ct; contact_count = cc;
        }
    }
    log_changes(t);
}

void gp_attract_log_frame(void) {
    if (!out || state != FLYING) return;
    uint32_t host = hle_ticks_ms();
    if (frames) {
        if (!steps_this_frame) { ++zero_step_frames; ++second_zero; }
        if (steps_this_frame > max_steps_in_frame) max_steps_in_frame = steps_this_frame;
        if (steps_this_frame > second_max) second_max = steps_this_frame;
    }
    ++frames; ++second_frames;
    steps_this_frame = 0;
    uint32_t g = MEM32(0x50b034), vis = MEM32(0x50b030), ct = MEM32(0x531954), cm = MEM32(0x531184);
    if (seeds_valid) {
        long og = draws(gameplay_seed, g), ov = draws(visual_seed, vis);
        int switched = ct != camera_time || cm != camera_mode;
        if (og || ov || switched) {
            fprintf(out, "F %" PRIu64 " host=%u t=%u outside g=%08x+%ld v=%08x+%ld cam=%u switched_at=%u%s\n",
                    frames, host, MEM32(0x509e90), g, og, vis, ov, cm, ct, switched ? " camera switch" : "");
            ++outside_frames;
        }
        if (og > 0) outside_draws[0] += (uint64_t)og;
        if (ov > 0) outside_draws[1] += (uint64_t)ov;
        if (switched) ++camera_switches;
    } else if (!frames || frames == 1) {
        fprintf(out, "F %" PRIu64 " host=%u first playback frame: random gameplay %08x visual %08x frame_phase %u cam=%u\n",
                frames, host, g, vis, MEM8(0x509ea0), cm);
    }
    gameplay_seed = g; visual_seed = vis; seeds_valid = 1;
    camera_time = ct; camera_mode = cm;
    if (host - second_start >= 1000) {
        fprintf(out, "P host=%u t=%u frames=%" PRIu64 " presented=%" PRIu64 " steps=%" PRIu64 " no_step_frames=%" PRIu64
                     " max_steps_in_frame=%" PRIu64 "\n",
                host, MEM32(0x509e90), second_frames, second_presents, second_steps, second_zero, second_max);
        second_frames = second_presents = second_steps = second_zero = second_max = 0;
        second_start = host;
        fflush(out);
    }
    log_changes(MEM32(0x509e90));
}

void gp_attract_log_present(int game, int drawable_width, int drawable_height, const char *vendor,
                            const char *renderer, const char *version) {
    if (!enabled) return;
    if (!renderer_logged && renderer && *renderer) {
        snprintf(renderer_text, sizeof renderer_text, "drawable %dx%d GL vendor \"%s\" renderer \"%s\" version \"%s\"",
                 drawable_width, drawable_height, vendor ? vendor : "", renderer, version ? version : "");
        renderer_logged = 1;
        if (out) fprintf(out, "presentation %s\n", renderer_text);
    }
    if (!out) return;
    ++presents; ++second_presents;
    if (state != ENDED || game) return;
    uint32_t host = hle_ticks_ms();
    uint32_t now[7] = {MEM32(0x506c18), MEM32(0x506c1c), MEM32(0x50535c), MEM32(0x5052a0), MEM32(0x5052a4),
                       MEM32(0x505618), MEM32(0x5324ac)};
    if (!frontend_valid || memcmp(now, frontend_last, sizeof now)) {
        fprintf(out, "M +%ums descriptor %08x active %08x kind %u pages %u/%u action %u gate %08x exit %u\n",
                host - end_host, now[0], now[1], now[2], now[3], now[4], now[5], now[6], MEM32(0x531940));
        memcpy(frontend_last, now, sizeof now);
        frontend_valid = 1;
        frontend_idle_since = 0;
    }
    /* The idle root menu observed after every completed demo. */
    if (now[0] == 0x506be7 && !now[1]) {
        if (!frontend_idle_since) frontend_idle_since = host ? host : 1;
        else if (host - frontend_idle_since >= FRONTEND_SETTLE_MS) close_log("returned to the main menu");
    }
    if (out && host - end_host >= FRONTEND_LIMIT_MS) close_log("frontend did not return to the idle main menu within 30 seconds");
}
