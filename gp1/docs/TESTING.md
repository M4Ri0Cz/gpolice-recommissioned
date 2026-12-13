# Native testing and manual handover

`windows-bench-pace` executes nine bounded scripted-clock cases against the
actual production pacing function, without SDL, a game process or hardware.
[Deadline-safe pacing and test commands](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing--13-december-2026).


Focused projection regressions are documented in [LIGHT-STREAKS](LIGHT-STREAKS.md).
The `windows-light-projection-range` and `windows-light-projection-integration`
CTest names cover pure arithmetic and reproducible lift integration. The latter
and original-instruction replay require an owned supported OEM EXE. Synthetic
pixel tests need no game run. Keep imported/generated data and all test outputs
outside Git.


For this source distribution, see [building and testing from your own disc](../BUILDING.md). Historical results below describe their recorded checkpoints.

The controls regressions exercise two simultaneously attached SDL virtual pads. `native-control-menu-input` checks mouse OK and Cancel, reset, extra button capture, device selection, and keyboard navigation across the Debug controls divider on both tabs. `native-graphics-menu-integration` checks the generated callback that draws the original metallic title. The final release also ran in Original and Recommissioned styles on private displays. [Controls guide](CONTROL-SETUP.md) · [Release suite and visual checks (public measurements)](measurements/control-setup-layout-20261108.json)

## Native model transform check — 9 December 2026

`scripts/check_native_transform.sh [CASES [SEED…]]` (default 20,000 cases, seeds 1 and 2) compares the lifted model transform `4875B8` with the [native one](FRAMERATE-REWRITES.md#rewrite-2--native-model-transform) on random input, then times both, on x86-64 and on i686 with the release flags. It copies the lifted routine from the ignored lift (`generated/recomp_0085.c`) into `.local/native-transform-check/` and builds `tests/native_transform_harness.c` there, so it needs a lifted tree and is not a CTest target. Each line reports cases compared by format, mismatches (must be 0), calls left to the lifted routine because a hand-over fell due, calls declined for an overlap, and calls declined without a reason (must be 0). The script exits non-zero on a mismatch.

In play, `GP_MODEL_ORACLE=4875b8:97` compares one call in 97 with the native routine (`GP_MODEL_ORACLE_CONTINUE=1` keeps going after a difference), and `GP_NATIVE_TRANSFORM=0` gives the lifted side for picture and frame-rate comparisons. Compare attract-demo captures only between runs whose game clocks agree: the game's clock can start one 7 ms step apart from run to run ([why](FRAMERATE-REWRITES.md#the-picture-check)). `GP_GUEST_DUMP_DIR` and `GP_GUEST_DUMP_PASSES` show that directly, as the game clock at `0x52511C`.

## Traffic density flights — 9 December 2026

`scripts/bench_traffic.py sweep OUTPUT --player LABEL=PATH` flies [bench/traffic-mission1.txt](../bench/traffic-mission1.txt) once for every architecture, screen size, shadow mode and Traffic Density, with the fixed clock and pinning by default (`--step-ms 7 --cpus 3-5,9-11`). `PATH` may contain `{bits}`, which becomes `build` or `build32`; the player's directory needs the game's `assets` beside it. A second `--player` makes it a comparison, `--repeats 2` adds a pass in reverse order, `--parts` records frame parts, `--player-env LABEL:GP_NAME=VALUE` sets a switch for one player only, and `--ini SECTION.KEY=VALUE` changes another setting in every flight's private INI. A flight whose `result.json` exists is skipped, so an interrupted sweep resumes. `summary OUTPUT` writes `summary.md` and `summary.json`: frame rates per section, the cost of Medium and High traffic over Low, draws and casters, frame parts, and with two players the candidate's change. Output must be under `gp1/.local`. [Method and results](TRAFFIC-PERFORMANCE-20261209.md)

`bench_shadows.py` gained the shadow modes `medium` and `high` (Graphics Setup's Medium and High tiers, hard edges) and `run --ini SECTION.KEY=VALUE`. The unit tests `shadow-indexes` and `shadow-indexes-linear` (the same test with `GP_CASTER_INDEX=0`) check that the shadow registry, caster and pose indexes find exactly what the linear scans find, and that the Medium tier's early rejection rejects only what every source would. [The changes](TRAFFIC-PERFORMANCE-20261209.md#the-changes)

## Repeatable benchmark flights — 9 December 2026

Both Mission 1 routes now wait for the mission start instead of sleeping 9 seconds: `until-no-world 100` finds the frames that draw no city, and `until-world 100 1000` waits until the city has been drawn for a second. `bench_shadows.py` fails a flight with a frame of a second or more in any timed section, or with empty frames at the start of the first timed section. `summary DIR --after-load` re-analyses flights recorded on the old routes.

For a before/after series, run every flight with `--step-ms 7 --cpus 3-5,9-11`. `GP_BENCH_STEP_MS` gives the game a fixed clock, so two flights of one player draw the same work frame for frame. `taskset` keeps them on one L3 cluster of this workstation's Ryzen 5 3600. Both players in a comparison need the fixed-clock support, so the stage 2 baseline must be rebuilt with it. Check that the work columns match where they should, and report fixed-clock FPS as their own series. [Findings and method](BENCH-DETERMINISM-20261209.md#recommended-method)

## Developer switches in benchmark flights — 9 December 2026

`bench_shadows.py` removes every `GP_` variable of the calling shell before it starts the game, so a switch set in the shell never reaches a flight. Pass one explicitly: `run --env GP_NAME=VALUE` (repeatable), or `matrix --baseline-env GP_NAME=VALUE` and `--candidate-env GP_NAME=VALUE` to set it on one side of the alternation only. The baseline and candidate may then be the same player, for example `--baseline-env GP_OWNED_READS=0 --baseline-env GP_TEXTURE_MEMO=0` to time the [frame-rate rewrites](FRAMERATE-REWRITES.md) against the paths they replaced. Only `GP_` names are accepted. A variable the script sets for that flight cannot be overridden: always `GP_FRAME_LOG` and `GP_BENCH_INPUT`, and `GP_BENCH_STEP_MS`, `GP_SHADOW_TRACE` or `GP_FRAME_PARTS` when `--step-ms`, `--trace` or `--parts` is given. Each flight's `result.json` records its `GP_` environment.

## Shadow fixture switches and screenshots — 10 December 2026

* `scripts/compare_shadow_batches.py … --candidate-env KEY=VALUE` (repeatable) passes a switch to the candidate's fixture runs only, for example `GP_SHADOW_FEATHER=0`. It is recorded as `candidate_env` in `comparison.json`.
* `native-shadow-surfaces-test` first compares the paired SSE2 unprojection with the scalar one on random and extreme input and prints `paired unprojection active: N vertices identical`.
* The `capture NAME` route step writes the next presented frame to `GP_BENCH_CAPTURE_DIR` as a PPM ([route script (reference)](HISTORICAL-REFERENCES.md#ref-632ea80c0efc)). With `--step-ms`, two players reach the same frames, so captures compare byte for byte; the frame-rate counter is the only expected difference.

[Guide and results](SHADOW-GPU-20261210.md#verification)

## Batched vehicle shadows — 8 December 2026

`shadow-batch-compare` (built with the normal CMake build, outside CTest) renders ten multi-vehicle shadow scenes through the public interfaces and writes each scene's final frame, post-shadow depth/stencil buffer and post-shadow GL state. Because it uses only public interfaces, the same file builds against an older tree. `scripts/compare_shadow_batches.py OUTPUT --baseline DIR --candidate DIR` runs it from two build directories at 0/2/4 samples, radii 0, 1, 6, 12, 17, 48 and 512 on GL 3.2 and radii 0 and 6 on GL 3.1. It also runs the candidate with `GP_SHADOW_BATCH=0`, requires every file to match, and compares the 36-caster `shadow-gpu-benchmark` frames when both directories have it. Use `--lib-path` with the i686 sysroot for 32-bit builds and `--vendor mesa --quick` for llvmpipe on a private Xvfb display. Output must be under `gp1/.local`.

`scripts/bench_shadows.py` flies `bench/shadow-mission1.txt` offscreen on the NVIDIA GPU at 1920 × 1080 with a private HOME, saves and INI copy. `run` is one flight; `matrix` alternates baseline, candidate, candidate, baseline per mode (soft, hard, off) and architecture; `summary` writes per-section FPS, mean and p95 frame times, `part_shadows_ms` from `--parts` runs, and casters and groups per frame. Run timed flights with no other GPU or build work. [Method and results](SHADOW-BATCHING-20261208.md) *(9 December 2026: the 8 December city-turn figures included the mission start; see the [correction](SHADOW-BATCHING-20261208.md#correction-9-december-2026) and the section above.)*

## 4K preset, haze and shadow comparisons — 8 November 2026

The repeatable Mission 4 route is three 2.5-second forward-flight samples on offscreen NVIDIA EGL at 3840 × 2160. A separate frozen-camera trial selects Off, Original and Atmospheric haze twice each. Measure the GPU opaque pass separately so blocking timer reads never affect the flight results. Record the private saves, driver, drawable size, MSAA samples, simulation clock, player displacement and selected graphics options alongside frame counts.

For the isolated shadow benchmark, run `build/shadow-gpu-benchmark gpu 4 large-floor` under the same offscreen EGL environment. The last argument selects one large flat quad receiving shadows from 36 gunships. Omit it for the subdivided floor or pass `moving` for the changing sloped scene. `GP_SHADOW_FEATHER=0` selects hard edges and `GP_SHADOW_FEATHER=1` uses the fixture's six-pixel kernel. Set `GP_SHADOW_BENCH_IMAGE` to a fresh local PPM path to compare entire rendered frames across builds. [Recorded results and private reproduction files](TRAFFIC-SHADOW-4K-20261108.md)

The [gamepad verification (reference)](HISTORICAL-REFERENCES.md#ref-acf9deebc77f) records the private physical detection, virtual SDL input, two Mission 4 layouts and release suite. The [controller guide](NATIVE-CONTROLLER.md) describes expected controls and edge cases.

## Mint XFCE regression suite

From the native repository, run the suite against the NVIDIA EGL vendor on
this host. EGL creates a hardware OpenGL context without a desktop window.

```sh
python3 scripts/test_headless_egl.py local/mint-suite-NEW --egl-vendor /usr/share/glvnd/egl_vendor.d/10_nvidia.json
```

Use a fresh output name for each run. The runner removes desktop display
addresses, selects SDL's offscreen video backend and uses the verified
[private audio route](PRIVATE-AUDIO.md). It writes the complete CTest log,
JUnit XML and audio topology/cleanup records into that directory. Individual
unit fixtures retain their declared SDL settings. The game and the user's
saves are never opened by the runner. The installed `ctest` must support
`--output-junit` (CMake 3.21 or later).

Mint's Xvfb software renderer allocated four samples when the haze pixel
fixture requested exactly two. The renderer correctly refused that mismatch.
The GTX 1660 SUPER supplies exact 2× and 4× MSAA under offscreen EGL.
Gameplay and focus/capture checks still use a separate X11 display with
copied settings and saves. Desktop performance and perceived sound require
the normal shortcut. The earlier Gamescope procedure remains available on
its supported host. Removing the EGL runner leaves the CTest registrations
and game executable unchanged.

## Style refresh with an unavailable archive — 2026-11-07

`billboard-texture` now overwrites the original palette/bitmap and disallows
resource acquisition after upload. Across 25 slot/palette pairs it injects a
failed GPU replacement, verifies that the old image survives, then successfully
refreshes twice and compares every original pixel. Run this check with memory
sanitizers as well as CTest. Private gameplay must actually save a different
menu/HUD style after mission return, then load another mission; saving the same
preset does not exercise the resource refresh. See
[the dated evidence and exact coverage](GRAPHICS-REFRESH-20261107.md).

## Expanded graphics menu — 2026-11-07

Run `native-graphics-settings`, `native-graphics-menu-input`,
`native-graphics-menu-integration`, config/store
and projection checks for preset/dependency/migration coverage. The separate
`graphics-renderer-update-test` exercises all 48 AA/filter transitions across
two rounds, including exact hardware 2×/4× allocations. Run it and the haze
pixel suite in the isolated GPU display; software Mesa can substitute 4× for
2× and is not evidence for that mode. [The implementation record](GRAPHICS-MENU-20261107.md)
contains actual screen/mission coverage and failure/cleanup evidence.
The FPS pixel target accepts optional `samples width height` arguments; test
physical size at 640×480, 1600×1000 and 3200×2000, and test the hidden/menu paths.
`billboard-texture` now verifies only original pixels across 25 slot/palette
pairs. The input fixture drives actual menu code for hover, arrow-only changes, every
control limit, display-mode bounds, scroll, one-click save/cancel, release gating
and confirmation. `tests/frontend_image_original.py --exe <pinned-original-exe>`
also compares all 65,536 original BGR555 colours against the native decoder.
See [refinement evidence](GRAPHICS-MENU-REFINEMENT-20261107.md).
Graphics mouse checks must include leaving the page and steering in
flight, to verify that absolute-pointer ownership restores relative capture.


## Distance update — 2026-11-07

For the [radial distance change](PLAYER-DISTANCE-20261107.md), run the haze
model/source tests and private `scripts/check_haze_gpu.py` fixture. The dated
report describes fixed-world angular invariance and private frame-rate measurement.
The [follow-up](RADIAL-DISTANCE-REPAIR-20261107.md) adds 151 pitch-allowance
values and actual large-depth GPU cases at both Further and maximum unlocked
range, covering opaque, alpha and additive draws. Include steep pitch beyond
the original allowance threshold in runtime comparisons; shallow angles alone
do not exercise the reported city/dome range mismatch.

## Resource recycling and crash context — 2026-11-07

The native-render-oem regression now exceeds 4,096 cached handles, traverses the reuse cursor, protects active leases, invalidates reclaimed revisions and checks all-slots-leased failure/recovery. The crash-reporting harness checks real fatal signals, bounded long event history and transition/resource details in the saved summary. See [the detailed repair guide](MENU-RETURN-CRASH-20261107.md).

## Extreme and gamma selection regressions — 2026-11-07

`native-graphics-capabilities-original` executes the native capability statements
and original x86 selection, menu-maximum and Haze/Lensflare validation slices.
Resource loading is mocked there; separate private Mission 4/35 probes validate
actual loading. `selective-bloom-catalog` covers all 15 gamma settings for an
original tracer and rejects altered pixels. `native-bloom-gamma-catalog-integrity`
checks generated-header and base-mask hashes plus sorted/bounded indices.
Run `scripts/catalog_bloom_gamma.py --check` after catalogue changes. The
[graphics guide](GRAPHICS-OPTIONS.md) records the final 120-test suite, real GPU
sampler checks, full-archive gamma audit and bounded live acceptance.


## Haze optimisation comparisons — 2026-11-07

`tests/haze_pixels.c` can write every full RGB result to `GP_HAZE_PIXEL_DUMP`.
With `--reference <frozen haze-pixels executable>` in ordinary pixel mode,
`scripts/check_haze_gpu.py` runs both renderers, retains the two byte streams
and fails if they differ. Use the same fixture source for both executables.
The comparison includes the 40%–80% profile at varied heights, bank and ranges,
fractional edges, depth offsets, long lines and crossing triangles, transparent
and additive effects, and a profile refresh after opaque submissions. The
existing cutout, coplanar, far-building, dither and interface checks remain.

For timing, `GP_HAZE_BENCH_CURRENT=1` selects the current 40%–80% dome profile;
`GP_HAZE_BENCH_DENSE=1` changes the synthetic grid from 16 to 6,400 quads.
`--benchmark --reference <frozen haze-benchmark>` compares the same harness at
0×/2×/4× AA; `--reverse` reverses each pair to expose order effects. Upload and composite work are inside the timestamp interval; CPU
capture before the initial flush is excluded. These are isolated pass timings,
not whole-game FPS. See [implementation and evidence](WORLD-HAZE-20261106.md#equivalent-output-optimisation--2026-11-07).

## World-anchored dome haze — 2026-11-06

`native-haze-model-scene` checks scene ownership, original/OFF gates, numerical
integration, five active distance ranges, conservative bounds, and checked
nearest-vertex retention for pointer/indexed faces. `native-haze-pixels` checks
0×/2×/4× AA, RGB, altitude, silhouettes, cutout holes, duplicate/hidden faces,
sloping depth reproduction, finite horizon equality and transparent/UI ordering.
`native-haze-source-integration` checks the scene/horizon and 35 cull seams,
idempotent regeneration and atomic refusal of changed source. `haze-benchmark`
and `scripts/check_haze_gpu.py --benchmark --reference <binary>` compare GPU
composite and resolve cost. The retired `GP_HAZE_SAMPLE_LOOP` switch no longer
selects a route. Use `GP_HAZE_MODE=original` for a private vanilla comparison.
See [the current guide](WORLD-HAZE-20261106.md) for evidence and coverage limits.

The November 7 regressions cover five raw ranges with four camera depth scales,
including the observed 16:10 projection ratio; a far building patch must match
empty sky across its top at that converted endpoint. A constant 12.25-code-value
haze field must distribute pixels between 12 and 13, preserve zero/equal colour
channels, average within 0.05 and repeat byte-for-byte. Adjacent transparent
materials with different haze flags must remain separate. Run the same 0/2/4
sample GPU fixture and the guarded early-preparation integration test.

## Complete bloom coverage audit — 2026-11-06

Run scripts/catalog_bloom.py --check for both generated catalogues, then scripts/audit_bloom_assets.py --output DIR for all 3,682 decoded original images and fifteen owned GPU fixtures. Set GP_BLOOM_AUDIT_FIXTURES to the absolute DIR/fixtures.bin path when invoking scripts/check_bloom_gpu.py with the private runtime. The CTests cover remapped plain slots and scope isolation; GPU checks cover dim red/ordinary plain emission and source masks. Private matched ON/OFF/ON scenes supplement these fixtures. See [implementation and validation](SELECTIVE-BLOOM.md#complete-source-and-draw-path-audit--2026-11-06) and [audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-7ef2742b6cbf).


## Bloom coverage correction — 2026-11-06

The selective-bloom-catalog regression compares original trac01 and its actual runtime palette variant, rejecting unrelated colour/alpha/layout changes. The GPU fixture now derives emission through this catalogue before drawing a runtime-style tracer. Coverage-correction evidence includes 115 CTests, five private GPU runs, a 361-texture capture, and frozen external-view G off/on. See [cause, implementation and limits](SELECTIVE-BLOOM.md#coverage-correction-from-user-comparisons--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-112cc815df0f).


## Bloom keyboard toggle — 2026-11-05

The routing checks below describe the historical flight-only implementation. Current coverage uses [global SDL-event fixtures](SELECTIVE-BLOOM.md#global-g-toggle--2026-11-06).

The G-toggle checks extend the existing control adapter and bloom GPU fixture: physical scan routing, pause/focus gating, menu/generation release, held-key suppression, exact restoration of halo intensity and startup-off enablement. Keyboard validator cases reject G for flight/strafe mappings; config cases accept 0 and 100 and reject out-of-range values. See [guide](SELECTIVE-BLOOM.md#g-toggle--2026-11-05) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-20716eb0bd19).


## Combat polygon correction — 2026-11-03

The linked textured decoder now follows the original endpoint and texture-coordinate
selection for disconnected or repeated edge endpoints, addressing the reported
Mission 4 first-shot polygon rejection. Memory, cycle and capacity guards remain.
See the [implementation and validation](NATIVE-TEXTURED-VARIANTS.md#combat-edge-stream-correction--2026-11-03)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fb1b92fd497), including the exact-encounter
reproduction limit. Haze and Lensflare remain enabled.

## Haze and Lensflare restoration — 2026-11-03

[Haze and Lensflare](HAZE-LENSFLARE.md) explains the native capability correction,
original region-coloured horizon and flare paths, CFG ownership, verification
and remaining visual limits.

## CRT presentation checks — 2026-11-03

The [CRT guide](CRT-PRESENTATION.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-bb3336e1f2f7) record the original monitor,
movie, loading, input and menu FPS coverage. `crt-presentation-timing-geometry`,
`crt-shader-embed` and `crt-monitor-assets` are ordinary CTests. The first covers
90,999 deterministic checks at ten simulated refresh rates; it does not change
the user's display mode. The other checks verify readable shader embedding and
the exact preserved source/package identities.

Build `crt-pixels-test` and run `scripts/check_crt_gpu.py --runtime PATH --output
NEW_DIRECTORY --matrix` on the private display. Eleven resolutions check
black/neutral glass, coloured spill, aspect fit, external FPS placement, curved
pointer coordinates, actual unchanged-source transition presentations, settled
cache reuse and exact gameplay/disabled pixels. `--suite` instead runs all
CTest regressions inside that owned GPU display. Neither route touches the
user's game session or host audio. The fixture timing includes simple source
drawing and GPU completion; do not label it incremental shader overhead.

`probe_wayland.py --refresh 24..240` now selects the private compositor refresh
for actual-game checks and records it in `result.json`. Its physical display
and the user's panel are separate. Capture times use one comma-separated
`--capture-at` argument. Synchronous screenshot capture can delay scheduled
test actions, so inspect delivered timestamps and do not interpret delayed
captures as transition-speed measurements. The pure state test and GPU fixture
provide the controlled transition checks. Preserve copied saves and verify
owned native/audio cleanup after every runtime probe.

The native port is the sole active development baseline. See NATIVE-BASELINE.md
for implemented versus optional features and the latest DEVELOPMENT.md entries
for the current binary and regression checks. The Stage 1/2 and Stage 3 sign-off
results below preserve their historical build/configuration identities. Later
renderer fixes and the current 2× MSAA / 4× AF / nearest / shadows-enabled
profile have separate evidence.

## Campaign selection and demos — 2026-11-03

B opens the paused weapons editor; L opens the main-menu selector. R starts/stops
recording directly during flight or while already paused; it does not restart the
mission. P opens the recordings browser. [DEBUG-TOOLS.md](DEBUG-TOOLS.md) and
[DEMO-TOOLS.md](DEMO-TOOLS.md) explain current behavior and provenance.

`native-debug-tools` covers ammunition transactions, input ownership, all 35 campaign
commits, disabling the chooser without restoring old progress, and isolated special
mission restoration. `native-campaign-selection-original` executes pinned original
success/save-field/load/Continue/ending regions. `native-demo-tools` covers streaming
files beyond both former caps, multiple clips and preceding history, 64-bit clock
wrap, validated seeks, malformed-file pauses, scan-event reconstruction and campaign
restoration. The current layout-revision checks must reject earlier private v2
layouts while retaining published v1 reading. Demo fixtures cover recorded
semantic/eye-camera and view/configuration inputs scoped to simulation, distinct
pre-action and post-action/pre-simulation views and nine-word configuration blocks,
action callbacks overwriting view/configuration, full-word fixed-point fields,
type-2 query chunk ordering/completeness, zero-query steps and
65,536-query bounds. The visibility cases require exact site/order/count, reject
unknown sites and missing/extra reads, preserve other returned flag bits, and
leave object flags untouched. These cases live in `native-demo-tools`; the rejected
whole-list bitmap helper and its standalone test have been removed. Camera tests check playback HUD ownership, look/view isolation and
host-time movement while paused. `native-demo-bar` checks edges, focus boundaries,
mouse ownership/dragging, keyboard seeks and hidden-bar behavior. Guarded integration
tests check exact source seams, idempotence and refusal on unknown layouts.

Use the private runtime harness to select Mission 2 through L/New Mission, start R
in flight, move with mouse/Q/E, and stop R without pausing. Compare mission clock,
player and campaign fields before/after the toggle. Record beyond 80 seconds and
close a second active clip through the mission menu; verify complete files and no
unfinalized `.part`. Replay a copied recording through P, inspect comparison logs,
pause, use the camera, hide/show the bar, click/drag the timeline, rewind while
paused and seek to the end. The expected EOF is a paused final frame, followed by
Escape restoring the prior HUD/campaign ownership. Never infer deterministic
replay from an attractive screenshot; do not inject random-state values merely
to silence a failing gameplay comparison.

The current adapter records the original semantic traffic camera, eye-camera,
view, simulation visibility-query results and visual RNG input separately from the spectator
display. Failed early candidates identified render-to-simulation dependencies;
those development recordings are not evidence for the final layout revision 5.
The whole-spatial-list snapshot candidate was rejected when transient render
effects changed its list count despite matching gameplay random state. It must
not be used as evidence that ordinal bitmap restoration is stable. The later
revision-4 candidate completed a first 91-second replay but failed direct rewind:
a stopped car's orientation differed at 32.620 seconds, followed by an extra
random call at 51.702 seconds and query failure at 56.213 seconds. Preserve that
sequence as investigation evidence, not final acceptance.
The final runtime check must exercise changed views, attached look, detached
camera and different seek/render cadence, then inspect replay comparison logs.
Do not infer identical simulation from preserved camera controls or successful
query parsing. Verify no temporary trace instrumentation remains in the final
build. Exercise a query mismatch discovered after action execution: K and T must
not run the consumed action again, while a seek must request an original mission
rebuild before retrying. Confirm full spectator camera configuration is restored
after the callback even if that callback changed its view. The runner must also
install recorded configuration before each boundary: verify the opening continues
through the original camera-distance evolution and post-four-second view
transition. Saving/restoring spectator fields alone was the rejected candidate's
defect. Revision-5 checks must additionally verify type-3 outer animation ticks
replay in their recorded order, expiry callbacks retain ordering, and live
outer-frame ticks do not run during v2 playback. Paused timeline checks must
include animation matrices. Repeat direct rewind and altered display/seek cadence
with traffic present; the new source path is not a runtime pass.
Each record is 288 bytes, but storage rate depends on action, scan, animation and
query-event rates plus preceding history. Measure that combined rate on the
current candidate rather than carrying forward the earlier per-action estimate.
Scan events require a separate scene/device acceptance case;
unit/original-call coverage is not full-mission scan validation. All aircraft,
mission completion/save-file UI, physical controllers and Windows remain separate
acceptance. Revisit capture once controller/joystick support improves.

Use only owned private displays, copied saves/settings and hardware-free silent
audio. Verify native children are gone and audio cleanup completed. Normal user
files must retain their hashes. [Transport evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53)
records the streaming implementation. [Earlier campaign/demo evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050)
retains the first restart-based version and original campaign checks;
[99-test evidence (reference)](HISTORICAL-REFERENCES.md#ref-a808874d0cf3) retains the B/L remap.
The old campaign practice-restoration expectation applies only to historical
builds and current special levels.

## Smoke experiment checks — 2026-11-02

`native-smoke-pixels-test` checks the optional ordered smoke layer on a private
GPU display through `scripts/check_smoke_gpu.py`. It covers AA off, exact 2× and
4× MSAA and SMAA, original versus separate pixels, ordered overlapping effects,
texture mutation and resizing. `--benchmark` measures complete GPU frame work;
`--suite` runs CTest in the same private environment. See the
[smoke guide](SMOKE-PASS-20261102.md) and
[measurement record (reference)](HISTORICAL-REFERENCES.md#ref-6565f3305c55). Performance regressed,
so pixel correctness did not qualify this experiment for default activation.

## Untextured facade occlusion — 2026-11-05

`native-depth-layers` now invokes the six real untextured polygon adapters with
an initialized material owner, across world/cockpit/menu layers and both opacity
switch values (36 cases). It checks effective depth/blending, receiver observation
and preservation of the OEM state. Earlier unbound polygon fixtures selected a
correct fallback and therefore could not detect the live-owner depth omission.

`native-shadow-stencil-test`, run by `scripts/check_stencil_gpu.py` on a private
display, draws a foreground face through each adapter and checks that a shadow
on the road behind cannot change its colour. Run the standard hard/soft,
0/2/4-sample matrix. The saved old adapter fails this assertion; the corrected
one passes. See [implementation and runtime limits](NATIVE-POLYGON-VARIANTS.md#world-depth-and-shadow-occlusion--2026-11-05)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-8570fc77f60b).

## GPU feather checks — 2026-11-03

The private stencil runner now runs hard and feathered modes at each of 0, 2
and 4 samples. Pixel assertions check the shared 70% centre opacity, the narrow edge
profile, no bright internal triangle seams, no spill onto the casting owner,
small vehicle receivers, multiple casters sharing mask storage, distant slopes,
blockers and later UI state. `GP_SHADOW_FIXTURE_IMAGE` optionally writes the
rectangle fixture as a PPM; this is test-only readback, not a gameplay operation.

Add `--benchmark --feather-benchmark` to compare hard and feathered **GPU** paths,
alternating twice. Add `--moving` for changing poses and slopes. The runner sets
`GP_SHADOW_FEATHER` explicitly and records the value alongside the binary hash.
Without `--feather-benchmark`, benchmark mode still compares CPU against GPU,
but GPU now includes feathering. Earlier hard-shadow measurements are historical.
See [the feather report](SHADOW-FEATHER-20261103.md) for the actual checks and
performance cost. Run on the private display, sequentially after builds/tests.

## GPU stencil implementation checkpoint — 2026-11-02

The GPU stencil implementation had **97 passing CTests** at its checkpoint and adds real GL
fixtures outside CTest so they cannot accidentally run on the user's desktop.
The current [GPU report](SHADOW-GPU-20261102.md) records 0, 2 and 4-sample checks,
focused ASan/UBSan checks, benchmark scope, exact binary identity and private
traffic captures. The [receiver report](SHADOW-RECEIVERS-20261102.md) preserves
the earlier CPU build's separate results. [SHADOWS.md](SHADOWS.md) explains the
current CPU/GPU split and limitations.

Build `native-shadow-stencil-test` and `shadow-gpu-benchmark` with the normal
CMake build. Run `scripts/check_stencil_gpu.py --runtime <gamescope-usr-directory>
--output <new-local-directory>` for the pixel fixtures. Add `--benchmark` for
cached flat-road timing, and `--benchmark --moving` for distinct vehicles with
continuously changing yaw on sloped terrain. Each benchmark alternates CPU/GPU
runs twice, excludes ten warmup frames and measures 90 frames per run. It records
CPU submission and completed GPU work including synchronization/readback.

Run benchmarks sequentially after builds/tests, not while CTest or another GPU
probe is running. Preserve each output directory. Do not quote preliminary
fixtures with invalid geometry or pre-fix shadow coverage as performance wins.
The benchmark's PPM images support direct coverage comparison; its timings are
shadow workload measurements, not whole-game FPS predictions.

## Adjustable shadow widths — 2026-11-03

`[Shadows] SoftnessPixels` accepts integer values 0–512 and defaults to 0 (hard)
when absent. Positive widths remain experimental/debug options. *(10 December 2026:
soft shadows are retired. A game run applies the width only with the hidden
`EnableAbandonedSoftShadows=true`; `config-test` checks that lock and that neither key is in the template,
and `bench_shadows.py --mode soft` sets the flag. The GPU fixtures set the
renderer's radius directly and are unaffected. [Retired soft shadows](SHADOWS.md#retired-soft-shadows).)* Configuration tests check custom values, boundaries and rejection of
fractions/out-of-range values. The private GPU runner accepts
`--widths 0 1 12 17 24 48 511 512` to add correctness-only fixtures at 0/2/4
samples. Each compares every pixel against an independent discrete Gaussian
rectangle oracle, then checks duplicate triangles, owner protection, volume-path
coverage, reused storage and post-shadow UI. The baseline hard/six-pixel cases
still run. See [the width report](SHADOW-WIDTHS-20261103.md) for the tested binary,
private gameplay and cleanup limitation. No rendering-cost measurement was
requested or run for this update; benchmark options remain separate diagnostics.

## Current controls and shadow checks

The [debris regression](SHADOW-DEBRIS-20261103.md) checks every exported face
against its corresponding original full-mesh triangle fan. `shadow-casters`
checks changing fragment selections on one cached archive identity, invalid
indices, return to the complete hull, signed pivot rounding, rotation/scale and
overflow rejection. `native-shadow-live` compares three queued fragment shadows
with independently calculated original polygon areas, then checks that an
invalid selector leaves no stale shadow. The integration test guards all seven
fragment draw hooks and rejects changed callsites atomically.

The private GPU correctness fixture switches full hull → left fragment → right
fragment → left fragment → full hull and checks shaded and unshaded pixels.
It runs in both hard and six-pixel experimental modes at 0/2/4 MSAA samples.
It also checks that a fragment below a roof cannot shadow that roof when its
pivot-adjusted origin is above it. These are correctness checks, not
rendering-cost measurements. For a live
explosion check, destroy a vehicle and watch pieces tumble while looking at
their shadows; then move the pieces outside the view while keeping their landing
area visible. Bounded `[shadow-debris]` diagnostics under `GP_SHADOW_TRACE=1`
should show individual face numbers and small meshes through both `draw` and
`registry` paths. This correction's final private run sampled 19 debris models
through `draw`, all with one or two triangles. It did not sample `registry`
debris, and the still captures do not establish full temporal visual acceptance.

The [offscreen pose correction](SHADOW-ORIENTATION-20261103.md) adds lifecycle
tests for spatial-component/model resolution, exact selected-distance boundaries,
lazy current position, owner exclusion, invalid links and address reuse.
`native-shadow-live` checks animation before any drawing pass is open, unchanged
stored visibility, preserved guest registers, and disabled/F4-off behavior.
Demo tests check that recording captures the effective bit and replay does not
invoke the live shadow helper; integration tests retain IDs 51–53 and migrate
previously integrated sources without changing the other visibility reads.

For gameplay validation, point the camera at the road below a vehicle while the
vehicle is outside the view. `GP_SHADOW_TRACE=1` samples `[shadow-animation]`
lines with its real visibility byte, current origin and nine matrix values.
Repeated samples for the same invisible model should change as it turns.
This diagnostic is bounded and does not measure rendering cost. Record and play
a new clip, then verify that spectator view changes do not cause a visibility
query or state-hash mismatch. Rendering snapshots alone do not prove an animation
advanced; retain the trace or a temporal capture as evidence.

For a current run, assign **Free camera**, **Toggle HUD**, **Toggle shadows** and the desired camera speed and FOV actions. The 2 November tests used F2, F3 and F4. [Control Setup](CONTROL-SETUP.md) · [Historical shortcut checks](HOTKEYS-20261102.md)

For appearance validation, toggle shadows off and on from the same camera position.
Check the player against a nearby roof, an inclined face, a small vehicle and
a larger vehicle. Move a caster out of camera view while its receiving road
remains visible; it should continue casting within the selected distance.
Check partial overhangs and grazing views, recording whether their blocking
faces were submitted. Hard edges and vertical projection are intentional.
The effect cannot infer a roof absent from the collected scene.

For component regressions, use `ctest --test-dir build -R shadow --output-on-failure`;
run the full suite when required by the implementation change. GPU fixtures
need the documented private GL setup and exact requested sample count. Automated
gameplay uses copied saves/settings, a private offscreen display, hardware-free
silent audio and owned-process cleanup; see [PRIVATE-AUDIO.md](PRIVATE-AUDIO.md).
Do not operate the user's live game or substitute dummy audio for sound evidence.

## Historical hard-shadow checkpoint

The [hard-shadow report](SHADOW-HARD-20261102.md) records 93 passing CTests,
silhouette/mesh sanitizers and bounded hard-edge GPU/private-gameplay checks.
That build used F10 before the remap to F4. Its test count and binary identity
are historical; the current system additionally includes all-vehicle casting,
offscreen lifetime tracking and owner-aware first-hit receiving.

## Previous shadow depth correction — 2026-11-02

See `SHADOW-DEPTH-20261102.md` and `evidence/native-shadow-depth-20261102.json`.
The 92-test suite adds world/cockpit layer and rendered-surface receiver checks.
The controlled GPU fixture verifies near-ship occlusion, unchanged scene depth
and the dense core/tighter feather. Private live roof and normal-exit runs are
separate evidence; the user's exact close ship/building angles remain a visual
acceptance check. Saves/settings are preserved.

## Previous shadow correction — 2026-11-02

See `SHADOW-APPEARANCE-20261102.md` and
`evidence/native-shadow-appearance-20261102.json` for that checkpoint's binary,
direct/deferred suppression, near-black core and interpolated feather checks.
The full 90-test suite and three focused ASan/UBSan shadow targets pass.

## Previous edge-fix and requested-profile verification — 2026-11-02

Binary `c92f6aee65f48a4180c0da2bdcac71bc5cb82310c8ccdcc57c76d13998e25efe`
passes 90/90 CTests, sanitized original-code geometry comparisons and 13 framework
patch checks. A silent private 3200×2000 X11/Xwayland run completed 67 inputs,
18 captures, camera sweeps, detached downward view, firing, pause/resume and
normal ExitProcess(0). Actual gameplay uses 2 MSAA samples, AF 4 and enabled
shadows; 999 matched enhanced-shadow meshes were submitted. Save/CFG hashes
are unchanged and owned processes cleaned up. The live INI intentionally changed
at the user's request. See `EDGE-RENDERING-20261102.md` and
`evidence/native-edge-rendering-20261102.json` for identities and limits.

Campaign testing remains user-led. These checks do not claim an exact replay of
the supplied video, full Venom-shadow parity or Windows acceptance. The original
Graphics Options availability gap is listed in `NATIVE-BASELINE.md`.

## Historical Stage 1/2 acceptance

**Stages 1 and 2 passed on the current Linux host.** The repaired build completed
Mission 1 on the visible X11/Xwayland desktop through normal gameplay. The user
confirmed completion, no crash and a saved result. A fresh private instance
loaded a copy of that save into the Mission 2 briefing. No guest/mission state
was written by test tools.

Accepted binary SHA-256:
`c17bff62884e3097636f5a98ca45c68df96099fe8d1698d9b830efe269cb935a`.
Supported original: PC OEM v1.19.2, EXE SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
Prepared state SHA-256:
`26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`.

## Verified behavior

| Requirement | Actual result |
| --- | --- |
| Native execution | Linux x86-64 ELF runs generated C; asset view has no EXE/DLL; no Wine/Proton/guest-instruction interpreter at runtime |
| Original startup/menu | Startup options, main/campaign menus, movies, briefing and loadout render and accept original input |
| Keyboard and mouse | Native keyboard navigation/flight; relative menu cursor movement and button action measured; joystick/force feedback unsupported |
| Mission 1 | Complete essential mission route accepted: hostile kill, gate travel, cargo and suspect scans, final enemy destruction, original accomplishment and ending |
| Flight | Both steering and pitch directions, hover altitude and forward movement measured from original state |
| Pause/resume | Visible original pause menu, pause flag changes and identical paused position across two seconds; resume changes state again |
| Collision | Contact feedback and blocking at a dome boundary observed, without a crash; not complete collision/physics equivalence |
| Mission teardown | Original quit confirmation returns to campaign menu; Continue reopens campaign movie |
| Audio | Actual stereo menu/movie/mission output captured on hardware-free private sink; subjective fidelity and individual effects still need listening |
| Linux backends | Visible X11/Xwayland Mission 1 accepted; private native Wayland startup/flight/pause/resume pass; native Wayland visible desktop remains a separate check |
| Persistence | Sound Setup SFX5→4 with OK survives reload; completed Mission 1 save independently loads into Mission 2 briefing; source save remains unchanged |
| Original preservation | All 39 original assets retain recorded hashes; normal restoration and its launcher remain separate |
| CPU/runtime tests | Eighteen CTests; 272 original CPU cases, 804 synthetic x87 cases, 54 original string cases; bounded movie/renderer/thread tests documented separately |

`native-mission-initial.json`, `native-wayland-flight.json`, the configuration
persistence report, and the component documents preserve exact evidence and
limits. Screenshots, raw PCM, generated code and snapshots remain local.

## Run the native build yourself

From this directory:

```sh
python3 scripts/play_native.py --video x11
```

The earlier visible Wayland startup test had a mouse problem. The updated build
restores the startup arrow and private Wayland Play/Exit clicks pass; GNOME at
200% scaling still needs a visible check. X11/Xwayland passed the complete visible mission test. Private display results do not certify desktop pointer behavior.
This user-started command opens a visible window with normal system audio. The launcher was used for the accepted visible Mission 1 session;
private tests additionally use isolated silent audio and bounded cleanup. `--check` validates
paths without launching. It uses `local/original-v2.gpn`, `local/data-view-v2`
and new separate `local/play-saves` by default. Logs go to `local/play-runs/`.
The original restoration's executable, DLLs, launcher and saves are not used.

1. Use the G-Police: Recommissioned shortcut. The native OpenGL backend is selected by
   `GPoliceNative.ini`; the original startup device label does not select a
   wrapper or change the native backend. Click Play in the startup dialog.
   Escape skips movies. Choose New Mission and continue through briefing
   and loadout. Allow the original opening scene to finish.
2. Use the mouse to aim; W/S for thrust, A/D to turn, Q/E to strafe, Space/Left
   Ctrl to rise/descend, and Left Shift to brake. Left mouse fires, right mouse
   scans, the wheel changes weapons, and C changes view. Escape opens Pause;
   Return on Resume continues. F11 toggles fullscreen.
3. To inspect objectives: Pause, select Map, then C. The original map also shows
   dome connections. Follow the mission briefing and waypoints. The original
   script requires the first hostile encounter before the cargo route opens;
   see MISSION1-ACCEPTANCE.md for the exact recovered trigger chain.
4. Tap the right mouse button once for scanning, release it, and keep the target centered. Holding it
   can repeatedly reset the scan. Verify an actual objective transition, combat,
   gate travel and audio while playing; input delivery alone is not success.
5. To exit: Pause → Quit → Yes. From the campaign menu choose Main Menu and
   confirm Yes, then Quit Game and confirm Yes. Save settings through their OK
   button. Report the behavior and the latest local/play-runs log if it fails.

The launcher now imports your saved mod flight controls once per native save
folder. See MOD-CONTROLS.md for W/S, A/D, Q/E, mouse and wheel bindings. The
original bindings in PROTOTYPE-CONTROLS.md apply only to an unimported overlay.

## Historical Stage 1/2 limits and performance observations

The first bounded navigation tests did not complete objectives; those historical
results are superseded by the complete visible Mission 1 run. Both primary
objectives completed (mask 0x3); the optional Epsilon objective did not complete.
The save screen correctly reports 2/3 objectives and Level Completed 1. This is
not full-campaign or optional-objective certification.

No hardware Direct3D renderer, controller support, Windows build, full physics
or subjective audiovisual-parity claim is made. One end-of-mission music resume
request fails because the original caller carries MSF position data into TMSF;
success/menu playback still works. MUSIC-ADAPTER.md records this nonfatal issue
and the proposed Stage 3 compatibility fix. Unknown dispatch/instruction/template
cases retain explicit failures.

This is a large Debug build. Active flight was reached by the 25-second capture
in scripted startup runs; that includes intentional input timing and is not a
load-time benchmark. A live private-game sample used 473,520 KiB resident memory
and 49 threads. Concurrent background tests and software display presentation
make it unsuitable as a desktop-performance benchmark. No measured FPS or
optimized-build performance claim exists; Stage 3 should profile the accepted
behavior before optimization.

The core remains generated C with explicit handwritten host interfaces. Rust is
optional for future well-defined components; rewriting the translated engine
would not resolve original CPU/API semantics by itself. See LANGUAGE.md,
DEVELOPMENT.md, and STAGE3-PLAN.md.


## Final Mission 1 acceptance and campaign reload

The accepted session is local/play-runs/20261101-154736-gu_uyu7_. After the user
flew to the first enemy, ordinary controls fired the cannon and destroyed it;
the 3→4 gate opened in the same sampled interval (280.6111,280.8132] seconds.
The next gate was traversed at 524.433s. Assisted navigation ended with the game
paused near the cargo; the user then performed the remaining mission gameplay.
Cargo 20 scan completed the first primary objective at 910.355s. Suspects 3/4/5/6
were scanned at 985.875/1019.624/1046.537/1063.004s; suspect 6 was destroyed at
1082.294s, setting completed mask 0x3 and mission accomplishment 1. Accomplishment
persisted for 27 samples before the ending transition; failed mask remained 0.
Times are bounds from non-atomic read-only samples, not exact event timestamps.
The user explicitly confirmed the mission completed without a crash and saved.

The resulting local/play-saves/gpolice.sav is 919 bytes, SHA-256
`16461540e005ea853decceee39d377859ea265d09a576929d030669cf0e91333`.
A separate private X11 instance used a copy, with isolated silent PipeWire audio.
The original Load Mission menu displayed Level Completed 1, Objectives Achieved
2/3, enemy kills 6, civilian kills 0 and hit ratio 84%. Selecting the slot and OK
loaded the Mission 2 briefing. The first exploratory reload probe idled into
attract mode; it is not counted as save-load proof. The successful probe is
local/combat-crash/save-reload-v2. It then exited normally with code 0 through
the original menus; all owned private audio services were cleaned up. The source
save and copied campaign file retained the same hash. Screenshots and private save data remain local.
Aggregate acceptance is in evidence/mission1-completion.json.

The source-clean experiment independently reproduced all 178 generated files and
the expected snapshot, built from empty output directories and passed 18/18
CTests. See BUILD-REPRODUCIBILITY.md. Crash-reporting regressions cover 12
controlled cases; callback integration verifies the six restored original
entries, wrong-image rejection and idempotence. No runtime source changed after
this build and gameplay acceptance. Full clean rebuilding for later documentation
changes is unnecessary.

## Historical Stage 3 sign-off acceptance

The early build10 checkpoint below is historical. Final implementation and
acceptance are recorded in [STAGE3-ACCEPTANCE.md](STAGE3-ACCEPTANCE.md).
Final normal executable182e31e1 passes85/85 host CTests without skips, plus14 hidden
Intel GPU fixtures at exact2× MSAA. Their executable and source identities are
in `evidence/stage3-renderer-component-final.json`. The manual fixtures include
frontend reuse and shadow depth/pixels; they are additional to the85 CTests.
Independent final clean run05 reproduces all178 generated files and the snapshot,
with no source drift. All targets build;82 tests pass and3 GPU tests skip under
SDL dummy, with zero failures. A source-clean dummy run cannot establish GPU
parity; the separate85/85 host suite and14 GPU fixtures supply that evidence.

The exact final binary and activated config also pass the ordinary launcher:
loadout → Mission1 flight at3200×2000/RGB8/MSAA2 → campaign menu → ExitProcess(0),
with an empty crash log. A second run passes the unchanged formerly failing
loadout-Escape sequence through92seconds, ending via bounded cleanup. See
`evidence/stage3-normal-launcher-final.json`. The nested silent audio capture
contains5,137,845 nonzero samples; this does not establish subjective fidelity.
The observed15.8FPS under concurrent compilation is not a controlled benchmark.
The existing shortcut now uses OpenGL; saves, controls and original preferences
are preserved in `evidence/stage3-signoff.json`.

Actual direct rendering reaches3200×2000 RGB8 with exact2× MSAA through private
X11 and Wayland. Both complete repeated mission/menu/mission loads; Wayland also
returns to the main menu and quits normally with ExitProcess(0). The user's
copied completed-M2 slot loads M3 and passes bounded native flight after the
allocator-address ownership correction; see `evidence/stage3-mission3-entry.json`.
The user completed M2 on the preceding build and explicitly confirmed Options
opens correctly through the existing shortcut. The identical scripted click
failure in both private reference/native probes is a harness limitation, not
evidence of a native input defect. No full-campaign completion is claimed.

## Historical early Stage 3 development checks (2026-11-01)

At this checkpoint integrated build10 passed47CTest checks. This is development
coverage, not a replacement for the historical Stage2 acceptance above.
Original-code oracles and private GPU fixtures have separate reports because
some require the user-supplied OEM file or an owned GL display.

| Area | Observed result | Acceptance limit |
|---|---|---|
| Native directory settings | Strict parsing, original preference recovery, atomic Mouse-editor persistence and conflict handling pass | Requested renderer values are not proof of actual output |
| Camera/world/FOV | Private Mission2 flight, detached camera, HUD/FOV changes, bounded atmosphere and full-detail counters verified | Other domes/missions/extreme distances and broad visual parity remain |
| Keyboard | ApplyKeyboard=true with Fire=B fires; F is unbound; original focal460 becomes368 at125% | Default policy remains ApplyKeyboard=false; no wholesale keyboard overwrite |
| Mouse persistence | VisibleOK saves110/110, reversed pitch and middle-button Fire; new process reloads; Cancel preserves file bytes | See MOUSE-MENU.md for Defaults and pointer activity evidence |
| Mouse flight | In Mission2, six observed middle-button samples fire, six left-button samples do not, seven keyboardF samples still fire | No mission completion or physical extra-button acceptance |
| Isolated audio | Mouse flight recorded2,795,162 nonzero stereo samples on a hardware-free sink; owned audio cleanup passed | Nonzero PCM is not subjective mix/synchronization parity |
| Original resources | Campaign census and2,251/2,252 indexed texture sets validated; unsupported domestar remains explicit | Static resource coverage is not a campaign runtime pass |
| Direct native graphics | GL3.3core startup, direct primitive/image pixel fixtures and actual changing original movie frames | Incomplete frontend/material/world primitives still gate gameplay |
| Presentation | Original glyph/background/movie arithmetic compared exhaustively or across documented case sets; FPS bitmap/vector routing tested inGL | Actual mission HUD/map/FPS/artwork composition still needs acceptance |
| Shutdown | Real movie window-close exits0 in reference and direct GL; original owners detach before final release and decoder cancellation precedes engine teardown | Playback-close is accepted for these bounded probes; early setup-close is component-tested, natural movie completion remains open |

The final build9 executable also passed a fresh original-renderer regression in
`local/stage3/reference-regression9`: 98 stable samples match M2's exact object
and event layouts, with 82 distinct player positions, pause at the end and
normal window-close exit0 at40.055seconds. Its isolated stereo capture contains
2,801,084 nonzero samples; owned audio cleanup passes. The completed-objective
mask stays0 and mission accomplishment stays0. Reviewed30s/38s captures show
flight and the original pause menu. `evidence/reference-regression-stage3.json`
records identities and limits. Build10 only adds the storage-orientation test
target; the game ELF hash remains7ed55d5ec7763608357246309a78782b6961d20d0b96675fa802a1aad3b5ffd8.

The private probe records both the result before its cleanup and the result
thereafter, plus any crash report. Controlled termination, actual window/menu
exit, and a successful mission are distinct outcomes. It never modifies guest
state to advance progression. The normal user save and INI hashes were rechecked
unchanged after these experiments.

Next gameplay acceptance should use the normal shortcut for reference regression
and an explicitly isolated diagnostic run for new GPU work. For each selected
mission, record loading, controls, firing/impacts, objectives, scripted transitions,
success/failure, save/reload and normal exit separately. Do not use a changed
mission variable to claim progression. Continue the complete matrix in
CAMPAIGN-COMPATIBILITY.md; currently onlyMission1 has accepted primary completion.


## T time-stop — 2026-11-03

The current operation and clock/update ownership are described in
[Camera tools](CAMERA-TOOLS.md#time-stop). `native-camera-state` and
`native-camera-adapter` now exercise T, frozen camera/FOV/HUD input, repeated
presses, focus/menu transitions, held-fire release and nested clock ownership.
`native-timestop-source-integration` checks all five sites (40 copies), repeated
application and refusal without partial writes. `native-keyboard-settings`
checks T reservation alongside the original keyboard settings.

For gameplay, use the existing private headless Gamescope helper, copied native
INI and copied saves, with its hardware-free silent audio. The action sequence
and bounded captures live under `local/timestop-20261103/`; the portable summary
is [timestop-20261103.json (reference)](HISTORICAL-REFERENCES.md#ref-e2471fdb5d32). Observe the
simulation time, clock pause count, player position and mission objects before,
during and after T. Exercise F2, Space, left Ctrl, mouse look, keypad FOV and
F3 while frozen; compare two stationary, HUD-free captures; then check Escape
opens/closes its own menu and that T resumes without a large time jump. The
observer reads these fields without writing guest state. Source/unit success
alone does not establish that this real input/clock path is frozen.


## Loading artwork — 2026-11-03

Loading-artwork regression coverage checks six-master parsing, old-pack fallback,
alpha and pixel preservation, crop aspect through wide/tall viewports, repeated
progress-frame ownership and scope exit, plus guarded scaled-entry suppression
after material transitions. The presentation integrator test covers the loading
entry and both return aliases, idempotence and refusal on seam drift. Runtime
evidence and capture limits are in [the loading record (reference)](HISTORICAL-REFERENCES.md#ref-6bd3b49e448c).


### Shadow INI policy regression checks (2026-11-03)

`native-configuration` checks the six coverage values, percent range, legacy
Enabled/Opacity migration, percentage endpoints and explicit new-key precedence. `native-shadow-live` exercises
the six-mode cross product with civilian/mission ownership and fragment/full
geometry, original-projection off versus vanilla, scoped alpha and offscreen
animation eligibility. `vehicle-shadows` checks shared visible/unseen distance
selection and the fade curve. The private `native-shadow-stencil-test` checks
actual GPU composite brightness at the near, middle and outer fade positions,
plus vanilla scope restoration, in hard/soft and all three AA settings. See
[the settings report](SHADOW-SETTINGS-20261103.md) for commands/evidence locations,
the full-suite result and the separate compositor teardown failure. Do not
interpret those correctness fixtures as rendering-cost measurements.

## Cockpit live/pause regression — 2026-11-03

The `cockpit-extension-geometry` fixture checks both shared centre variants,
the default-on and opt-out gates, six-before-centre/four-after-bottom packet
split, marked viewport coverage, unchanged guest memory and near-plane bounds.
`cockpit-extension-data` checks the generated data against the authored faces.
Run the exact-OEM cockpit integrator with `--check` to validate all nineteen
shape aliases plus the three complete-view/glass/order seams.

Runtime acceptance needs flight, pause and resume at FOV 100 / 16:10, with the
original lower access panel present, neutral joins and no reopened console
notches. Use private offscreen gameplay, copied settings/saves and silent
audio. A T time-stop comparison separates pause state from ongoing simulation
and animated textures; do not equate ordinary moving-scene pixel differences
with missing geometry. The [current guide](COCKPIT-COMPLETION.md) and
[live evidence (reference)](HISTORICAL-REFERENCES.md#ref-239c394d08d5) identify actual builds,
checks and limits.

### Original billboard preservation

The optional replacement portrait was removed on 2026-11-07. The texture cache
now uploads and returns the original billboard images without an extra image
or rotation-dependent substitution. The regression fixture checks five original
slots against all five original palettes and repeated cache refreshes. See
[the graphics update](GRAPHICS-MENU-20261107.md).

The [submenu zoom follow-up (reference)](HISTORICAL-REFERENCES.md#ref-a9b63218f94b) extends
the CRT fixture with close-view reflection and pointer checks and deterministic
checks for symmetrical top/bottom bezel, all timing sample rates and interrupted
movie/submenu opacity. See the current [framing guide](CRT-PRESENTATION.md) for
the 888-pixel source crop and private actual-menu validation limits.

[Training and Load Mission evidence (reference)](HISTORICAL-REFERENCES.md#ref-e80a156ffb0b)
confirms that their original active-panel pointer selects the close camera and
that Cancel restores the main-menu distance on a private 3200×2000 display.

The [height consistency check (reference)](HISTORICAL-REFERENCES.md#ref-a91f25983cca)
asserts the same 816/888 output-height fraction and equal top/bottom bezel
across landscape, square, portrait and ultrawide dimensions. Portrait clips
the monitor sides by design.

## Audio rates — 2026-11-03

**Superseded on 2026-11-04:** the 44,100 Hz effects extension and its test
were removed. This section records the previous build; see [current audio
settings](AUDIO-SETTINGS.md).

`audio-settings-original` runs the original CFG codec, sample loader and pitch
setter against deterministic fixtures. `scripts/audit_audio_sources.py` reads
the preserved archives/music and checks unchanged hashes. Runtime acceptance
uses private silent capture plus the observer audio fields: chosen option,
actual mix rate, channels and bits. See [audio settings](AUDIO-SETTINGS.md).

## Reconstructed menu fonts — 2026-11-04

The optional GPoliceMenuFonts.bin pack supplies high-resolution lettering while retaining original logical texture coordinates. See [font rendering, build commands, ownership and validation](FONT-RECONSTRUCTIONS.md). The focused menu-fonts-pack test accompanies existing texture, bitmap-text and CRT tests; private menu captures are recorded in the linked evidence.

## Phosphor HUD — 2026-11-04

The 2026-11-05 crosshair regression adds vertical, reversed and skewed OEM-style
thick-line polygons to `hud-pixels-test`. It requires nonempty, pixel-identical
images with phosphor scope off and on, ensuring unsupported shapes survive
the rectangle conversion. See [correction and scope](HUD-PHOSPHOR.md#crosshair-correction--2026-11-05).

`hud-phosphor-art` checks pack bounds and fallback, exact source matching,
excluded symbol owners, all quarter-turn/reflection combinations and fixed
texture/font crop boundaries. `native-configuration` covers the default,
explicit true/false and invalid values for `[HUD] Phosphor`.
`scripts/check_hud_gpu.py --runtime <gamescope-runtime/usr> --output <new-directory>`
runs `hud-pixels-test` and the existing keyed-effect pixel fixture on an owned
headless display with isolated silent audio. The HUD fixture measures core/glow,
following-draw isolation and additive background preservation with an ignored
original vertex alpha of 128.

The [current guide](HUD-PHOSPHOR.md) and
[installation evidence (reference)](HISTORICAL-REFERENCES.md#ref-c1b47a373532) record
eight focused CTest passes, two GPU passes and final Mission 2 flight at
3200×2000 through time-stop, pause and resume. The disabled INI path was checked
on the preceding build, before a correction confined to enabled HUD draws.
Preserve original archives/settings and use copied saves for runtime checks.
No full-campaign, alternate-craft, Windows or performance result is implied.

## Audio rollback and briefing rotation — 2026-11-04

The lift no longer includes the removed 44,100 Hz effects extension.
`integrate_loadout_spin.py` now guards both the loadout angle at `0x00427890`
and the briefing angle at `0x00427AAE`; both use elapsed time with independent
clock state. The 113-test result, focused sanitizers, original-audio waveform
comparison and private Mission 1 scope are documented in
[audio settings](AUDIO-SETTINGS.md), [preview rotation](LOADOUT-SPIN.md) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-8ed2a876dc77). The monotonic clock
wrapper is validated on Linux; future Windows integration remains untested.

## Marked HUD layout — 2026-11-05

`hud-pixels-test` now checks complete owner-group placement: 80% radar bounds,
independently translated original-size red/green markers, equal corner margins,
centred 85% shield digits alongside an unscaled, unclipped warning using the
same atlas, untouched subsequent draws, and the disabled
Phosphor path. Crosshair geometry and additive transparency checks remain in
the fixture. Private playback uses copied saves/settings and silent audio;
see [layout guide](HUD-PHOSPHOR.md#marked-layout-changes--2026-11-05) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-a55aef1626fc) for actual coverage.

## HUD text isolation — 2026-11-05

The [text correction](HUD-PHOSPHOR.md#text-isolation-and-visible-health-centring--2026-11-05)
adds actual-pack GPU checks for health 100/99/5/1/0 in both original font sizes,
visible core centring, separate CRITICAL text and clean E/M/N/Q/U margins.
`check_hud_gpu.py` supplies `GP_HUD_TEST_PACK` (installed pack by default; override
for candidate testing). The pack test checks distant margins in all 120 isolated
cells. Eight focused CTests and both GPU fixtures passed. Private Mission 2
flight/pause/resume confirms the actual visible result with copied settings and
saves, silent audio and owned cleanup; see [evidence (reference)](HISTORICAL-REFERENCES.md#ref-98081c0d9997).
This supersedes the synthetic-only centring coverage in the earlier layout
check. No full campaign, Windows or performance claim is made.

## HUD numeral weight and intensity — 2026-11-05

[Current HUD checks](HUD-PHOSPHOR.md#digit-weight-and-independent-intensity--2026-11-05)
add legacy/new master precedence, intensity range validation, all49 exact core
planes at zero, real `96` numeral centring, analytic0/100 samples and tagged
texture brightness with following-draw isolation. The keyed-effect fixture is
retained. Private Mission2 runs cover0/75/100 with freeze/pause/resume and owned
silent cleanup. See [evidence (reference)](HISTORICAL-REFERENCES.md#ref-5413066c1450).


## Selective bloom — 2026-11-05

Run scripts/catalog_bloom.py --check for catalogue reproducibility. Run scripts/check_bloom_gpu.py with --runtime and a fresh --output directory on an owned headless display for bloom, HUD and keyed-effect GPU fixtures. The ordinary suite remains 114 tests. See the guide for exact sample, visibility, lifecycle, runtime and comparison coverage. See [implementation and evidence](SELECTIVE-BLOOM.md).

## Scaled-source crash regression — 2026-11-06

The scaled-source regression uses the exact normal-play crash tuple through `native-scaled-entry`. The expanded `tests/native_quad_family_scaled_original.py` compares 6144 cases for each callback, including signed sources, overrun, rotation and clipping. `native-quad-family-pixels-test` checks out-of-image sampling against an independent CPU edge-clamp reference at 0×, 2× and 4× MSAA on the private display. See [repair evidence (reference)](HISTORICAL-REFERENCES.md#ref-7b2c434108bc) and [scope](NATIVE-QUAD-FAMILY.md#signed-scaled-source-crash-repair--2026-11-06).

## Selective interface bloom — 2026-11-06

The bloom pixel fixture now covers textured and analytic UI sources, dim/unknown/low-alpha exclusion, covering panels, texture replacement, repeated frontend frames and off/on cache invalidation. The HUD text unit test also checks its explicit reduced emission gain. See [UI evidence (reference)](HISTORICAL-REFERENCES.md#ref-9eb237dc4007) for final GPU and private scene results.

## Global bloom shortcut — 2026-11-06

`bloom-pixels-test` now drives G through the real SDL event watch in gameplay and frontend phases, with repeat/focus/window filtering, between-frame taps, paired presses, startup-off enablement and cache invalidation. The flight-controls test retains its unrelated movement/pause assertions after removing obsolete bloom routing mocks. See [current design](SELECTIVE-BLOOM.md#global-g-toggle--2026-11-06) and [executed checks (reference)](HISTORICAL-REFERENCES.md#ref-b91426d0a3a2).
