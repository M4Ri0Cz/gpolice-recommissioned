# G-Police: Recommissioned development record

## 26 December 2026 — I12-QA-02 Windows weapon regression

The Windows weapon regression now declares its existing zlib dependency
for the production fire card atlas decoder.
[Integration and validation](WINDOWS-UPSTREAM-F9D396E.md#i12-qa-02--windows-weapon-fixture-link).

## 26 December 2026 — I12-QA-01 Windows journal regression

The journal regression now links the same Windows film implementation as the
player, with a test-only camera boundary for calls outside ordinary journal
operation. The [integration handoff](WINDOWS-UPSTREAM-F9D396E.md#i12-qa-01--windows-journal-test-link)
distinguishes the targeted correction from verification of the full default
build.

## 26 December 2026 — Windows f9d396e I1–I2

The local integration combines the accepted Windows and S1 histories with the
new upstream and adapts GP1 generation, native linking and subtitle host I/O.
[Integration, reproduction and QA limits](WINDOWS-UPSTREAM-F9D396E.md).

<a id="presentation-20261226"></a>
## 26 December 2026 · HD artwork on both development branches

The `gped` and `beta-3` source now carries the production artwork, UI typefaces and icons. This supersedes the earlier December notes about missing packs and stand-in typefaces. Both English tracks remain included. The Beta 2 installer and its separate, optional sound packs are unchanged. The public update contains no remastered sound banks.

Using the same offline Mint SDK and Release settings as the installed players, we built the public source on x86-64 and i686. The resulting executables and presentation libraries matched the installed files byte for byte. SHA-256 follows.

- `gp1/build/gpolice-native` — `f16b9c612426028047b31f24e77bf2bfe597814a318102babee2e3d8bd8405c5`
- `gp1/build32/gpolice-native` — `a03598e02552b6077e88fec7b3adee29fdaea0a07cd1904e10eaea626035dc02`

Automated runs used private homes, XDG directories, configuration, cards and saves, Xvfb, Mesa software OpenGL and silent SDL audio. The clean visual export used original sound, 960 × 720 windowed, the tracked INI templates, HD instruments, Recommissioned menus and English captions enabled for the menu tests. Both game folders passed `sha256sum -c presentation.sha256` after disc preparation. The same run checked 58 unique files including the built expansion monitor. These comparisons concern the same renderer, inputs and settings. They do not cover other drivers or a full playthrough.

**G-Police.** The PC OEM 1.19.2 executable had SHA-256 `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`. The 64-bit build reused a prepared translation. The 32-bit build used the fresh [source preparation](../BUILDING.md). The resulting startup snapshot matched. Of 191 generated inputs, 189 matched byte for byte. The billboard and bloom test headers differed in formatting, with identical array names and bytes. The first cached build ran before unpacking on a read-only mount and could not write. Running `bash scripts/prepare-presentation.sh` before mounting resolved it.

The isolated build test initially copied neither the unpacker nor the two archives. After adding those to its input list, all eight [artwork and independent build checks](../BUILDING.md#menu-artwork-and-crt) passed, including `menu-fonts-pack` and `hud-phosphor-art`. A truncated archive produced no partial output. A different existing file was preserved. Restoring the input and preparing twice verified recovery and reuse.

Each player ran `GP_BENCH_INPUT` with `section boot` → `menu 240000` → `sleep 500` → `section end` → `quit` against the snapshot and data view, with an explicit private INI and saves. Both exited 0, loaded 99 high-resolution text textures and 49 HUD textures and selected original sound without the optional pack.

<a id="source-20261226"></a>
## 26 December 2026 · GPed and both native players

The `gped` and `beta-3` branches now share the editor and game changes. These include the fourth effects level, dome view distance, surface lighting, optional subtitles and the offline replay camera. Follow [the build guide](../BUILDING.md) for the required inputs.

The x86-64 source check used the English 1.19.2 OEM data (GPOLICE.EXE SHA-256 `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`), a previously prepared lift and the pinned runtime. Running `python3 scripts/catalog_weapon_fx.py --data local/oem-disc` and `python3 scripts/catalog_surfaces.py --data local/oem-disc` from `gp1` reproduced both reference headers byte for byte. The run reused prepared inputs and did not exercise a fresh disc import.

From `gp1`, run `cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo`, `cmake --build build --parallel 6` and `ctest --test-dir build --output-on-failure -j4 --timeout 240`. The first run placed the scratch tree inside the expansion directory. That absolute prefix appeared in every compile command and tripped `standalone-gp1-tree`. Rebuilding with only `gp1`, `shared` and `tools` in a separate directory produced `gpolice-native` SHA-256 `bb039f615098d6c4f71909b7bd752c530948cf3fb3f519213f0dbe19ffe3a854`. All 158 enabled tests passed. The two disabled artwork tests were `menu-fonts-pack` and `hud-phosphor-art`. These automated tests used a private home, configuration, Xvfb and silent audio. No live campaign or capture session was part of this public build check.

Both public x86-64 players also ran with `GP_SUBTITLE_TRACE=1`, no pack override, a 960 × 720 window and `[Subtitles] Enabled = true` in private copies of their templates. GP1 (`178b152b564630e41964780cb9cace7eef8316ae15221f0f167b613be64d1fcb`) ran the benchmark input `section boot` → `menu 240000` → `sleep 500` → `section end` → `quit`. GP2 (`a15ad1d6170bb4d442b5ec0764d564bae6bf5aa58f7127ace8a3d5673a288ac1`) used `./play --native --menu --menu-page subtitles --config "$WOJ_CONFIG" --windowed --resolution 960x720` and received SIGTERM three seconds after startup reported enabled captions. Both exited with status 0. The [supplied English tracks](../../shared/SUBTITLE-PACK.md) loaded with 682 and 723 recordings respectively, Medium size, 75% opacity and speaker labels. This verified discovery and settings. Dialogue timing and complete campaign coverage were outside this check.

## 26 December 2026 — Owner-approved Unicode installation paths

Added Windows UTF-16 command-line to UTF-8 conversion and scoped wide stdio/access
for installation-derived host files. Preserved Linux entry behavior, guest ABI,
root-relative data/profile protection, accepted binary and media. Extended the
private builder with explicit runtime/source fingerprint validation and the
worker with a Unicode-capability gate. Added native argument/file and atomic
configuration-persistence tests plus packager stale-input tests. New executable
and actual installed-runtime validation are separate from earlier acceptance.
[Implementation](../../BUILDING.md).

## 26 December 2026 — Installer QA findings

Independent QA rejected the initial frontend's success/error result handling
and left Czech destinations unaccepted. Prepared a retained-process-handle and
terminal-status correction shared by CLI/UI, and restricted source errors to
the media the front end supports. Added actual owned-form event-handler tests.
No game rebuild or runtime Unicode change is included; the latter needs a scope
decision. [Implementation and limits](../../BUILDING.md).

## 26 December 2026 — Private Windows installation candidate

Added a Windows Forms front end over the existing media importer and campaign
auditor, with project-local portable tools, staged installation, atomic revision
selection and profile-preserving updates. The accepted game EXE, original media,
upstream fixes and retained reference installation are not changed. Added failure
and preservation tests and Debug/Release native launcher/setup checks. This is
developer validation for a private candidate; GUI interaction and independent QA
remain separate. [Implementation and validation](../../BUILDING.md).

## 25 December 2026 — Windows upstream-1002 publication preparation

Prepared the accepted Windows implementation for a source-only update with
public upstream ancestry. Preserved license/credits and Windows ABI, profiles
and worker-lifetime protections. Updated build/runtime requirements and separated
technical, mission-entry, manual and performance evidence from full-campaign
or exact GP1-010 reproducer claims. No new gameplay, build, binary release or
network publication was performed for this preparation.
[Implementation and validation](WINDOWS-UPSTREAM1002.md).

## 25 December 2026 — Windows upstream integration, stages 1 and 2

Historical stages 1–2 record: the local candidate took upstream `1002ef5` with shared headers, C++17 marks,
effects, presentation validation and upstream projection/pacing/texture-pool
implementations. Windows ABI, file/profile safety and owned shutdown remain.
The stages 1–2 evidence remains in the private archive.
[Current implementation, accepted checks and limits](WINDOWS-UPSTREAM1002.md).
No production installation, gameplay acceptance or public publication is changed.


## 13 December 2026 — benchmark pacing integration

Prepared the accepted deadline-before-subtraction correction separately from
the projection repair. Production function/test bytes are unchanged from the
accepted implementation; private runtime evidence is not published. STEP,
renderer and ordinary-play behaviour are outside this correction.
[Behaviour and focused checks](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing--13-december-2026).


## 13 December 2026 — projection repair integration

Prepared the accepted Windows projection repair as one logical source change,
covering both 48EF80 and 487988, with generation guards, focused tests and
optional replay tool source. Private captures, logs, binaries and handoff records
are excluded. No new gameplay run was performed for this integration.
[Implementation and reproduction](LIGHT-STREAKS.md).


## 12 December 2026 — publication follow-up findings

Verified the documented dependency bootstrap from empty project-local targets:
all nine packages built, zero restored from a prior cache, followed by successful
project configuration, a hardware-free dependency runtime probe and one focused
project contract. The initial isolated registry-directory setup error is retained
as a failed attempt; no private dependency cache replaced the clean run. BUILDING
now makes registry/temp creation and binary-feed isolation explicit. The three
optional asset checks retain their disabled status. [Scope and new evidence](WINDOWS.md#dependency-bootstrap-follow-up--12-december-2026).

Documented the approved owner-controlled push/default-branch/live-form sequence
in CONTRIBUTING without performing public changes. README now attributes the
78 versus 168 FPS mission-9 reading and unchanged input response to the owner's
direct 12 December confirmation, separately from controlled A/B evidence. No
new measurement, renderer change or gameplay acceptance is claimed.

## 12 December 2026 — Windows source publication preparation

Prepared a Windows source branch directly from public Beta 3, retaining Windows implementations, tests and reproducible patches without private history, data or run reports. Environment-selected build roots, a Windows-Python override for the original generation pipeline and contributor font preparation replace workstation-specific prerequisites. CRLF patch input is handled separately from source validation. The source launcher preserves existing profiles and disables optional unbounded recording in new profiles. [Build and failure behavior](WINDOWS.md), [Windows contribution workflow](../../CONTRIBUTING.md). This is source preparation, not a public binary release or gameplay approval.

<a id="mouse-gamepad-20261215"></a>
## 15 December 2026 · Mouse menu regression checks

The integration test still expected 73 insertions after the gamepad checks
brought the count to 75. The original hit-test fingerprint also stopped the
test before it could check a single pointer position. Both failures occurred
on the earlier public source and remained after the CRT update.

The tests now check both [gamepad conditions](MOUSE-MENU.md#gamepad-handoff)
and verify the current and original arithmetic. CTest selects the compiled
fixture’s pointer width from the configured target. The i686 fixture uses
flat memory. No player code or settings changed.

The four focused checks passed on x86-64 and i686, including 289,536 pointer
positions per build across mouse, simulated gamepad and mouse again.
Removing either guard in a disposable copy caused the checks to fail.
The full Linux Release suites each passed all 144 enabled tests. The optional
game font and HUD artwork tests were disabled. Physical controller switching
and live cursor appearance were outside this check. [Reproduction](TESTING.md#mouse-gamepad).

## 15 December 2026 · Public CRT artwork

The source edition now includes the [monitor still and loop](../assets/monitor/README.md)
and [menu masters and layers](../assets/menus/README.md). Both Linux players
share the locally built packs. The native template selects `recommissioned`
so fresh profiles use CRT. The HUD, legacy renderer and existing profiles
keep their previous settings. [Build and check the packs](../BUILDING.md#menu-artwork-and-crt).

<a id="texture-name-pool-20261215"></a>
## 15 December 2026 · Queued texture allocation

[Mario (M4Ri0Cz)](https://github.com/M4Ri0Cz) identified the queued texture allocation defect and supplied renderer comparisons and diagnostic evidence in [Issue #3](https://github.com/CynicMimic/gpolice-recommissioned/issues/3).

The group of five names for [motion blur](FLIGHT-BLUR.md#shutter-allocation)
could overfill a partially used pool. Both recording modes now keep existing
reservations and check the refill before delivery. The renderer also checks
for zero names and reports attachment and handle failures separately.
On both Linux architectures the pool tests and offscreen shutter fixture
passed in direct, in-place and threaded rendering with no anti-aliasing,
SMAA, 2× MSAA and 4× MSAA. This confirms the capacity repair. The exact
sequence of symptoms on the reported Windows configuration remains unverified.

[How texture reservations work](RENDER-THREAD.md#texture-name-pool) · [Reproduce the checks](TESTING.md#texture-name-pool) · [Credits](../../CREDITS.md#port-contributors).

<a id="object-projection-20261215"></a>
## 15 December 2026 · Object projection

[Mario (M4Ri0Cz)](https://github.com/M4Ri0Cz) traced stretched polygons in Mission 9 to signed overflow and contributed the focal-dependent bound, examples and regression tests in [PR #1](https://github.com/CynicMimic/gpolice-recommissioned/pull/1).

The accepted guard allows room for every signed 16-bit model coordinate.
The lift applies it before multiplication at all 59 copies of the setup
loops. The build checks the generated units again. Both Linux architectures
passed the numeric boundary cases, integration checks and register handoff
audit. This guards the covered object paths. A new distortion still needs
a reproducible view and camera settings for diagnosis.

[Range and rounding](NATIVE-PROJECTION.md#object-projection) · [Reproduce the checks](TESTING.md#object-projection) · [Credits](../../CREDITS.md#port-contributors).

<a id="bench-pace-20261215"></a>
## 15 December 2026 · Benchmark pacing

[Mario (M4Ri0Cz)](https://github.com/M4Ri0Cz) identified and fixed the deadline underflow and contributed regression tests in [PR #2](https://github.com/CynicMimic/gpolice-recommissioned/pull/2).

The player and clock fixtures now use the same wait loop. The runner
validates the requested interval and keeps paced records out of performance
summaries. The scripted clock checks exact deadlines, delayed wakeups,
preemption, disabled pacing and boundary intervals. A separate real-time
probe checks SDL. Scheduler delays can still change frame intervals.

[How STEP and PACE interact](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing) · [Reproduce the checks](TESTING.md#bench-pace) · [Credits](../../CREDITS.md#port-contributors).

<a id="campaign-launcher"></a>
## 14 December 2026 · Campaign revisions and i686 launch

`scripts/play_native.py` pins a published [campaign revision](../../gp2/docs/GPED-IMPLEMENTATION.md#four-view-workspace-and-campaign-compatibility) while the game reads it. Explicit `--data` selects the supplied directory. For the i686 player, `--32` prepends `build32/local-libs/lib/i386-linux-gnu` when present. This allows a local i386 SDL2_ttf runtime without changing 64-bit library selection. Otherwise install the distribution’s i386 SDL2_ttf runtime.

Run `python3 scripts/play_native.py --check` from `gp1/`, then repeat with `--32` after building that player. Confirm the selected executable and dependencies. Both installed player builds reached an original startup movie frame with private settings and silent audio.

## 10 December 2026 · Frame-rate work on the `performance-rewrite` branch

This branch carries the first game's frame-rate work since the Beta 2 source. It is not a release, and `main` still holds the Beta 2 source. Every change below keeps the pictures the same: each was checked against the previous code with byte-for-byte image, depth and state comparisons, or with identical guest-memory results. Build and test as described in the [build guide](../BUILDING.md).

* **Vehicle shadows cost less CPU time.** Vehicles whose shadows do not overlap on screen are drawn as one group, and within a group the stencil renderer runs each phase once for all of them: clears, ground coverage, volume and blocker counts, mask copies, edge filter and darkening. Receiver capture unprojects two vertices at a time with SSE2 and stores only the triangles it keeps. Traffic-density lookups for shadows are indexed. ([native_shadow_stencil.inc](../src/render/shadows/native_shadow_stencil.inc), [native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c), [vehicle_shadows.c](../src/render/shadows/vehicle_shadows.c))
* **Faster reads of the original game's memory.** The engine thread reads guest memory without locks where that is safe, and each face's texture identity is remembered. On 32-bit hosts, cached reads of 1 to 32 bytes are copied inline ([pcrecomp-owner-reads.patch](../patches/pcrecomp-owner-reads.patch); run `python3 -B scripts/verify_patches.py --apply` and `scripts/lift.sh` after updating a checkout). `GP_OWNED_READS=0` and `GP_TEXTURE_MEMO=0` turn the first two off for comparisons.
* **Native model transform.** The routine that turns each model's vertices into camera space (`4875B8`) runs as native C and writes exactly the same guest state ([native_transform.c](../src/native_transform.c)). `GP_NATIVE_TRANSFORM=0` returns to the lifted routine. An oracle that replays the routine and compares every byte it writes is built in and off by default ([model_oracle.c](../src/model_oracle.c)).
* **Repeatable benchmarks.** `GP_BENCH_INPUT` routes in [bench/](../bench/) drive Mission 1 flights, `GP_BENCH_STEP_MS` fixes the game clock so every build reaches the same frames, `GP_FRAME_LOG` writes a per-frame CSV, and the `capture NAME` route step saves a frame to `GP_BENCH_CAPTURE_DIR`. [bench_shadows.py](../scripts/bench_shadows.py) and [bench_traffic.py](../scripts/bench_traffic.py) fly them; [compare_shadow_batches.py](../scripts/compare_shadow_batches.py) compares shadow pictures between two builds. Benchmark captures come from your own disc: keep them private.
* **Attract-demo diagnostics.** `AttractLog = 1` under `[Diagnostics]` writes a log for each shipped menu-idle demo, so two runs can be compared step by step ([attract_log.c](../src/attract_log.c), [read_attract_log.py](../scripts/read_attract_log.py), [compare_attract.py](../scripts/compare_attract.py)). It is off by default. Weapons of Justice logs whether civilian collisions apply and how each scripted scene ends.

An experimental OpenGL 4 shadow submission was built and measured during this work. It drew the same pictures but was slower, so it is not included.

**11 December 2026 · Now on `beta-3`.** The public `beta-3` branch replaces `performance-rewrite`. It carries everything above, and `main` still holds the Beta 2 source. It also adds:

* **Speed-scaled flight blur and Blur Intensity.** Remastered blur grows with flight speed and keeps the cockpit, HUD and player's craft sharp. A slider below Blur Mode sets the trail length ([speed-scaled blur](#speed-scaled-flight-blur), [Blur Intensity](#blur-intensity)). These change the picture on purpose, as options.
* **Cockpit shadows.** At Medium shadows and above, craft overhead shade the cockpit, while its screens and lamps stay lit and glow ([entry](#cockpit-shadows)).
* **Soft shadows retired.** Shadow edges are always hard; the unfinished option is kept only behind a hidden flag ([entry](#soft-shadows-retired)).
* **Rewrite 3, first stages.** `GP_RESIDENT_WORLD=1` draws city cells through a native path with identical pictures and game state. It is a test switch and off by default ([plan](GPU-RESIDENT-GEOMETRY.md), [entries](#resident-a0-a1)). *(12 December 2026: finished for this round and on by default; see below.)*
* **Frame rate at 1080p and 4K.** Measurements from maximum settings down, beside Weapons of Justice ([guide](FRAMERATE-4K-1080P-20261211.md)).

**13 December 2026 · `beta-3` updated.** Every change in this update keeps the pictures the same, checked with captures and frame logs on the 64-bit and 32-bit builds, except Blur Mode's new default. Each is on by default where the system supports it, with a switch to compare against the previous behaviour:

* **Rewrite 3 finished for this round.** City cells draw through the resident path, and every other face gets a native face routine (`489434`) with a direct hand-off to the bridge. `GP_RESIDENT_WORLD=0` turns it off ([entry](#rewrite-3-completion)).
* **Resident runs.** A city cell's faces that share a texture reach the renderer together. `GP_RESIDENT_RUNS=0` turns it off ([entry](#resident-runs)).
* **A render thread.** With two or more CPU threads, the renderer's OpenGL calls are recorded and run in the same order on a second thread that owns the context; one CPU thread keeps the direct calls. `GP_RENDER_THREAD=0` turns it off ([entry](#render-thread), [guide](RENDER-THREAD.md)).
* **Shadow-receiver capture on a worker thread**, with three or more CPU threads. `GP_RECEIVER_THREAD=off` turns it off ([entry](#receiver-thread)).
* **A GPU frame limit.** After each swap the game lets the graphics card fall at most two frames behind, which removes long stalls where the card is the slower side, as at 4K. It needs OpenGL 3.2 or `GL_ARB_sync`. `GP_GPU_FRAMES=0` turns it off ([entry](#gpu-frame-limit)).
* **Remastered flight blur on by default.** `[Graphics] BlurMode` defaults to `remastered`, as in Weapons of Justice. Below OpenGL 3.0 and on the legacy renderer it stays greyed out and draws Off ([entry](#defaults-on-20261213)).

**14 December 2026 · `beta-3` updated.** This update changes the pictures on purpose, as an option; at its Original level the pictures are the same as before, checked by pixels on the 64-bit and 32-bit builds.

* **Effects: Original, Low and Medium.** A new Graphics Setup row, saved as `[Graphics] Effects`. At Low and Medium the fire of the Cannon, the Rockets and the IR missile is drawn as animated 3D meshes in the original colours, in place of each original shape at the moment the engine draws it. Low adds sparks, embers, hot spots, afterglow and a missile ribbon on every renderer. Medium adds glare and cast light; it needs the full renderer and is greyed out on the legacy renderer, which runs it as Low ([first version](#weapon-effects-20261213), [levels](#effects-levels-20261213), [guide](WEAPON-EFFECTS.md)).
* **Three more missiles.** The hypervelocity, Firestreak and Starburst missiles are drawn the same way ([entry](#missile-effects-20261213)).
* **A generated catalogue.** The game recognises the original effect shapes through `src/render/weapon_fx_catalog.h`, which `scripts/prepare-dev.sh` generates from your own game data with `scripts/catalog_weapon_fx.py`. It is not in this repository, like the other catalogues made from the disc.

<a id="beta-3-20261217"></a>
**17 December 2026 · `beta-3` updated.** This update changes the pictures on purpose at Low and Medium; Original draws as before, checked by pixels on the 64-bit and 32-bit builds. No new setting.

* **Missiles in flight.** Every missile leaves a thread that lingers, sheds sparks, has a halo and a flickering flame, and the lens flare discs are drawn smooth; at Medium a missile lights what it passes ([entry](#missile-flight-20261215), [guide](WEAPON-EFFECTS.md#flight)).
* **What falls.** BOMBLETS, BMB-1000 and BMB-500 have an effect from release to their last ember. FOAM has no projectile in the game: firing it after arming it with the weapons editor stops the game, as it always did ([entry](#bomb-effects-20261216), [FOAM](WEAPON-EFFECTS.md#foam)).
* **The LASER.** A red-gold bolt with an afterimage, a hit with sparks and a scar that heats and cools ([entry](#laser-effects-20261216), [guide](WEAPON-EFFECTS.md#laser)).
* **Surface marks.** Cannon holes, laser burns and bomb scorches in the texels of the walls and streets, with the rules Weapons of Justice uses; cannon and laser hits stand on the surface where their mark lies ([entries](#surface-marks-20261216), [on the surface](#surface-stand-20261216), [guide](WEAPON-EFFECTS.md#marks)).
* **A shared folder.** Code both games use is in the top-level [`shared/`](../../shared/README.md) folder, and G-Police builds from `gp1/` and `shared/` alone ([entry](#shared-folder-20261217), [guard](TESTING.md#standalone-tree)). Run `python3 ../tools/prepare-contributor-fonts.py` again after updating: it now writes the settings faces to `../shared/` and `src/`. The effects catalogue grew, so run `scripts/prepare-dev.sh` again too.
* **Tests.** Six of the eight long-failing CTest cases were repaired ([what changed](TESTING.md#ctest-eight-20261217)); the two mouse-menu tests keep the public fix of 15 December 2026 ([entry](#mouse-gamepad-20261215)).
* **Public tree check.** A copy of exactly the files in this update was given what a contributor prepares: the public scripts made the settings faces from DejaVu Sans, the menu and monitor packs and the effects catalogue (byte for byte the maintainers' catalogue), and the lifted code, the framework, the imported disc, `.venv` and the evidence that `scripts/prepare-dev.sh` writes were supplied. Every G-Police target built on x86-64 and, on a multilib system with `cmake/linux-i686.cmake`, on i686, with only the known warnings in the framework and an unchanged test. CTest passed 147 of 147 enabled cases on each, among them `standalone-gp1-tree`, `smaa-shader-embed`, `surface-marks` and the four mouse-menu tests; `menu-fonts-pack` and `hud-phosphor-art` are disabled without the optional packs made from the game's fonts and HUD. Three integration tests need `GPOLICE.EXE` in `local/oem-disc`, and `native-bloom-gamma-catalog-integrity` the evidence `prepare-dev.sh` writes. The player also built from a copy of `gp1/`, `shared/` and `tools/` with no `gp2/`, and the standalone guard failed as it should on the public tip before this update. The sequel's player, GPed's preview library and its 110 check and tool targets built; its media-free checks passed (display 909 of 909, controls 156 of 156, saves 27, frame pacing 31 of 31, frame interpolation 36 of 36, remastered effects 50 of 50, campaign profile 90, surface marks 56 of 56), and so did the custom map check without flights.

<a id="beta-3-20261218"></a>
**18 December 2026 · `beta-3` updated.** Original draws as before, checked by pixels; Low and Medium gain a mark on purpose. No new setting.

* **Missile scorches.** At Low and Medium a missile or rocket that strikes a wall, a street or the landing pad leaves a scorch, with the rules Weapons of Justice uses. Bombs and missiles that burst on the pad now mark it, and the IR missile's blast is drawn as a missile's ([entry](#missile-scorch-20261217), [guide](WEAPON-EFFECTS.md#missile-scorch)).
* **A sign when a recording starts and stops.** A small plate at the top left for two and a half seconds, also when a recording cannot start or stops by itself ([entry](#recording-sign-20261217), [guide](DEMO-TOOLS.md#recording-sign)).
* **Recordings made after a pause play.** A demo recorded after or across any number of pauses now plays to its end, and so does one with a sideways slide, which could go wrong even without a pause. New recordings are layout revision 7. Revisions 5 and 6 still play; a build older than this update does not list revision 7 ([entry](#pause-replay-20261217), [guide](DEMO-TOOLS.md#pauses-in-a-recording)).
* **Public tree check.** A copy of exactly the files in this update was given what a contributor prepares: the public scripts made the settings faces from DejaVu Sans, the menu and monitor packs and the effects catalogue (byte for byte the maintainers' catalogue), and the lifted code, the framework, the imported disc, `.venv` and the evidence that `scripts/prepare-dev.sh` writes were supplied. Every G-Police target built on x86-64 and, on a multilib system with `cmake/linux-i686.cmake`, on i686, with only the known warnings in the framework and an unchanged test. CTest passed 147 of 147 enabled cases on each, among them `native-demo-tools`, `native-demo-tools-integration`, `native-strafe-adapter`, `surface-marks`, `standalone-gp1-tree` and the four mouse-menu tests; `menu-fonts-pack` and `hud-phosphor-art` are disabled without the optional packs made from the game's fonts and HUD. The player also built from a copy of `gp1/`, `shared/` and `tools/` with no `gp2/`, and the standalone guard failed as it should on a copy whose `CMakeLists.txt` had one added line naming `gp2`. The sequel's 110 native targets built (the player, GPed's preview library and the check and tool programs); its media-free checks passed (display 909 of 909, controls 156 of 156, saves 27, frame pacing 31 of 31, frame interpolation 36 of 36, remastered effects 50 of 50, campaign profile 90, surface marks 61 of 61), and so did the custom map check without flights, GPed's `--check-install` and `--check` on each of the 11 sample maps. No flight was flown from this tree, and GPed's window was not opened from it.

<a id="beta-3-20261218b"></a>
**18 December 2026, later · `beta-3` updated.** With every pack present the pictures are unchanged, checked by pixels; the change is what the game shows when a pack is missing. No new setting.

* **HD presentation by default, greyed out where it cannot be shown.** The HD HUD, the CRT monitor and the recommissioned menu pictures remain the defaults of the template, a first run and the Low to Extreme presets, and the shipped [settings template](../config/GPoliceNative.ini) now also sets `[HUD] Style = hd`, as the maintainers' does. At start-up the game checks the four packs. A choice whose pack is missing or damaged, or Recommissioned without the OpenGL 3.0+ renderer, is greyed out with a line saying why, and the game shows the next lower style with one `[presentation]` log line; the saved choice is kept. A missing monitor or menu pack no longer stops the game, and a missing HUD pack no longer draws vector lettering over the original HUD ([entry](#hd-presentation-default-20261218), [guide](GRAPHICS-MENU.md#hd-presentation), [test](TESTING.md#hd-presentation)). *In a build from this repository* `scripts/prepare-dev.sh` makes the menu and monitor packs, but not the HUD pack or the menu font pack, which are made from the game's own artwork, so the HUD and the menus show their original styles ([build guide](../BUILDING.md#menu-artwork-and-crt)).
* **The disc folder.** Every script and test reads the disc from `local/oem-disc`, the folder `scripts/import_disc.py` makes; three here and four in the sequel and GPed still named an older folder ([entry](#disc-folder-20261218)).
* **Diagnostic trace switches.** `GP_CONTROLS_LOG`, `GP_HUD_LAYOUT_TRACE`, `GP_MENU_FONT_TRACE` and `GP_RESOURCE_TRACE` are documented ([entry](#trace-switches-20261218), [guide](NATIVE-CONFIG.md#trace-switches)).
* **Source tidy.** Unused functions and imports removed; 117 standard test programs declared through `gp_test_program()`; 15 pixel fixtures that no check runs left out of the default build (build them by name) and every unrun program and script indexed ([TESTING.md](TESTING.md#unrun-20261218)); the installer's own tests in CTest as `packaging-installer`; the HUD vector glyphs moved to [shared/hud_glyphs.h](../../shared/hud_glyphs.h); `scripts/play_native.py` is executable and the installer template is not; the ignore files say which matching files the maintainers track on purpose. Nothing a player sees changes ([entry](#tidy-20261218)).
* **Public tree check.** A copy of exactly the files of this update was built as a contributor would, in a scratch folder, on 18 December 2026. The public scripts made the settings faces from DejaVu Sans, the effects catalogue and the menu and monitor packs, each equal to the maintainers' own, and no HUD or menu font pack. G-Police built every target, the 15 fixtures by name included, on x86-64 (2 warnings, both in the framework's self-test) and as i686 with `cmake/linux-i686.cmake` in a multilib container (7 warnings, as before). CTest passed 149 of the 149 enabled cases on x86-64, `native-hd-presentation`, `packaging-installer` and `standalone-gp1-tree` among them; `menu-fonts-pack` and `hud-phosphor-art` are disabled without their packs. On i686 it passed 148 of 149: `packaging-installer` failed one of its nine tests only because the container has no `flock` or `gzip` for the test to link. A copy without `gp2` configured and built the player. The player, started from the template settings with a 1280 × 720 window, a snapshot and data view made from `local/oem-disc`, a private home, a private Xvfb display (Mesa llvmpipe, OpenGL 4.5) and silent audio, reached the main menu and flew the tracked Mission 1 route (`bench/shadow-capture-mission1.txt`, 16 ms steps) to its end with exit 0. It showed the original menus and HUD and logged `[presentation] [HUD] Style = hd shows the original HUD: HUD pack missing: assets/hud/GPoliceHUD.bin` and `[presentation] [Frontend] Style = recommissioned shows Original menus: Menu font pack missing: assets/fonts/GPoliceMenuFonts.bin`. The sequel's results are in [its record](../../gp2/docs/DEVELOPMENT.md#beta-3-20261218b).

<a id="optimisation-rule"></a>

**Optimisation rule.** Since 6 December 2026 every optimisation in both games follows this rule. The guides record how each change met it.

1. **Rewrite only when all three hold:**
   - The pictures stay the same or very close. Show this with a pixel comparison against the previous code: one 8-bit step is the expected bound, anything larger must be explained.
   - The rewrite applies to every system. No separate reduced-quality path for older hardware.
   - It can improve performance across the board, not only on the machine being tested.
2. **When a lower OpenGL version or a driver's limits cannot display an effect, and no rewrite meets point 1,** grey out that effect in the options menu on that system. Fall back at run time to the setting the player would get there, and log why. Never ship a substitute that looks noticeably different, and never let a driver run a program it cannot execute.

The ThinkPad T43 measures where the port is slow. Fixes must be general improvements, not T43-specific tuning.

**Guides.** [Batched vehicle shadows](SHADOW-BATCHING-20261208.md) · [Fewer OpenGL calls for vehicle shadows](SHADOW-GPU-20261210.md) · [Repeatable benchmark flights](BENCH-DETERMINISM-20261209.md) · [Native model drawing path assessment](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md) · [Frame-rate gap with Weapons of Justice](FRAMERATE-GAP-ASSESSMENT-20261209.md) · [Frame-rate rewrites](FRAMERATE-REWRITES.md) · [Traffic density cost](TRAFFIC-PERFORMANCE-20261209.md) · [Demo playback findings](ATTRACT-PLAYBACK-20261208.md) · [GPU-resident geometry](GPU-RESIDENT-GEOMETRY.md) · [Frame rate at 1080p and 4K](FRAMERATE-4K-1080P-20261211.md). The dated entries below are the development record for this work, newest first.

<a id="hd-presentation-default-20261218"></a>
## 18 December 2026 · HD presentation by default, greyed out where it cannot be shown

**Request.** The user, on 18 December: "hd hud with the crts and backgrounds should be default unless files are missing or the ststem cant display it", and, asked whether to grey such choices out, "yes, grey it out". The same change was made in Weapons of Justice ([its record](../../gp2/docs/DEVELOPMENT.md#hd-presentation-default-20261218)).

**What a player sees.** The defaults were already HD; what changes is what happens when a file is missing or the renderer cannot show the monitor room ([guide](GRAPHICS-MENU.md#hd-presentation)).

| Profile or preset | `[HUD] Style` | `[Frontend] Style` |
| --- | --- | --- |
| Template `config/GPoliceNative.ini`, a first run (writes Medium), no `[HUD]`/`[Frontend]` keys | `hd` | `recommissioned` |
| Low, Medium, High, Extreme | `hd` | `recommissioned`; `hd-4x3` on the legacy renderer |
| Original, and the USB profile `config/GPoliceLegacy.ini` | `original` | `original` |

The legacy renderer keeps HD 4:3 because the monitor room's shader programs are GLSL 1.30 (`#version 130`, `src/render/crt_renderer.inc`), which the fixed-function renderer cannot run; it was already so before this change.

| Choice | Needs | How it is detected | Greyed line | Shown instead |
| --- | --- | --- | --- | --- |
| HUD → HD | `assets/hud/GPoliceHUD.bin` | `GPHUD004` header, record table and exact length; `GP_HUD_PHOSPHOR=0` | HUD pack missing/damaged: assets/hud/GPoliceHUD.bin; HUD pack switched off by GP_HUD_PHOSPHOR=0 | the original HUD, without the vector lettering |
| Menus → HD 4:3 | `assets/menus/GPoliceMenus.bin` and `assets/fonts/GPoliceMenuFonts.bin` | `GPMENU01` and `GPFONT01` headers, tables and exact lengths; the loaders' picture checksums later | Menu pack missing/damaged: …; Menu font pack missing/damaged: … | Original menus |
| Menus → Recommissioned | those two, `assets/monitor/GPoliceMonitor.bin` and OpenGL 3.0+ | `GPCRT01` header, 2773 × 1191, exact length and the recorded checksum; the legacy renderer, `OpenGLVersion` below 3.0 or the automatic legacy fall-back | Monitor pack missing/damaged: …; Recommissioned needs the OpenGL 3.0+ renderer | HD 4:3, or Original menus |

The whole row is greyed when its first HD choice cannot be shown; otherwise Left and Right skip Recommissioned. The line is drawn in dim lettering between Cancel and OK while the row is highlighted. The saved styles are never rewritten: only the runtime switches `[HUD] Remastered`, `[Frontend] Enabled` and `[CRT] Enabled` are derived from them, and Graphics Setup saves only the rows the player changes. Each fall-back logs one `[presentation]` line.

**Faults fixed.** With the HUD pack absent, `Style = hd` drew the original HUD with the HD vector lettering laid over it ([recorded 17 December (reference)](HISTORICAL-REFERENCES.md#ref-3515a436407f)). With the monitor pack absent the game stopped when the renderer opened (exit 3, "Cannot open CRT monitor asset"); with the menu pack absent it stopped at start-up (exit 64, "Cannot open native menu master pack"); with the menu font pack absent it showed the HD pictures in the monitor with the original low-resolution lettering. Each now shows a whole existing style. The front-end image load is no longer fatal, and the CRT loader turns the monitor off instead of failing the renderer.

**Files.** New [presentation_packs.c](../src/presentation_packs.c) and `.h` (the start-up check) and [tests/hd_presentation.c](../tests/hd_presentation.c). Changed: `src/config.c` and `.h` (pack states, reasons, `gp_config_hud_shown`, `gp_config_menus_shown`, the schema-1 settle), `src/graphics_settings.c` and `.h` (greyed choices and the line), `src/graphics_menu.c` (drawing it), `src/main.c` (the probe, the log, loader failures, the HUD lettering condition), `src/render/crt_renderer.inc` and `native_render.h` (`gp_render_crt_asset_failed`), `CMakeLists.txt` (the source and the test). Guides: [GRAPHICS-MENU.md](GRAPHICS-MENU.md#hd-presentation), [HUD-PHOSPHOR.md](HUD-PHOSPHOR.md), [CRT-PRESENTATION.md](CRT-PRESENTATION.md), [TESTING.md](TESTING.md#hd-presentation) and the [README](../README.md). G-Police's build still names nothing in `gp2`.

**Builds.** Everything ran from `.local/hd-default-20261218/` at the checkout root (ignored). `scripts/make-tree.sh` exported `25038d1` (`tree-before`) and the working tree (`tree-after`); `scripts/build.sh LABEL TREE gp1 64|32` built each inside the offline build image (`.local/build-environment`, bwrap, no network) the way the installed players are built.

| `gpolice-native` | SHA-256 |
| --- | --- |
| kit player x86-64, `players/after/gp1-64` | `fc2fee10e3063878a04297a5fd6c1921c99fbb2e1fb94d5c9fab074f13d1fbfb` |
| kit player i686, `players/after/gp1-32` | `36943f2ca09f2aef2dd132a2145e054d6329ce7a96b1ae429b29a53f33c744e4` |
| `25038d1` x86-64 / i686, `players/before-25038d1` | `6093c4b3…16e8` / `21c8f93c…f582` |

**CTest.** 151 cases: the 150 at `25038d1` and `native-hd-presentation`.
Each CTest build was made from the same scratch tree by `scripts/build-ctest.sh` (`tools/build gp1`, then every target).
- x86-64, built and run on the host with a private home, Xvfb and silent audio (`scripts/run-ctest.sh host …/ct/gp1-host64`): **151 of 151 passed**.
- i686 built (`--compat32`) and run in the private multilib image (`.local/plain32-20261217/run.sh`, `scripts/run-ctest.sh image …/ct/gp1-imgc32`): 150 of 151. `packaging-installer` fails because the image has no `flock` or `gzip`, so a test that links them gets `None`; the unchanged `25038d1` copy of `packaging/test_installer.py` fails the same way in the image. That test was added on 18 December, after the earlier 149-case i686 runs.
- i686 built on the host (`tools/build gp1 --compat32`) and run through `tools/with-i686` (`…/ct/gp1-hostc32`): 150 of 151. `packaging-installer` passes here; `native-mouse-original-hit-testing` fails because the host has no 32-bit C headers (`bits/libc-header-start.h`) to compile its oracle with `cc -m32`.
- So every case passed on at least one i686 route, and `native-hd-presentation` and `standalone-gp1-tree` passed on all three.

**Pictures.** Disc: the English PC OEM disc (v1.19.2), as the prepared snapshot `local/original-v2.gpn` and data view `local/data-view-v2`. Each run had a scratch game folder holding a copy of the player and links to `gp1/assets` minus the packs the case left out (the real packs were never moved), the template INI with only 1280 × 720 windowed, VSync, the frame counter and the attract log off and the case's keys changed, a private home, saves and INI, silent audio, and the NVIDIA EGL offscreen surface. `GPoliceMonitor.motion` was always left out: it moves the room on the wall clock. Scripts: `scripts/gp1_capture.py`, `gp1-matrix.sh`, `gp1-matrix2.sh`, `compare.py`; captures under the kit's `.local/gp1/`.

- **Flight** (`gp1-flight-route3.txt`, fixed clock `GP_BENCH_STEP_MS=16`): Return tapped every 200 ms from boot until the game starts (skips the film, chooses New Mission, skips the briefing and cutscene), then the first frame without the world (*load*) and the city after 3 s and 3.5 s (*flight*, *flight2*). The first game frame (*intro*) differs between two runs of one player and is not used.
- **Menus** (`gp1-menu-route.txt`, wall clock): the main menu in the monitor after 1.5 s, then Return and the next page after 3 s. The highlighted item pulses with the wall clock, so any two runs of one player differ inside the box (318, 116)–(889, 180) by up to 7 steps; every menu comparison was checked for changes outside that box.
- **Legacy renderer and OpenGL 2.1**: the menu route in an Xvfb window with Mesa, copying the screen (`-fbdir`), because the legacy renderer's read-back fails on the offscreen surface (OpenGL error 0x502).

| Comparison (before B, after A) | load, flight, flight2 | menu |
| --- | --- | --- |
| Defaults, B against A; A against A again; B against B again | identical | identical outside the box |
| Original/Original, HD 4:3, HUD Original: B against A | identical | identical outside the box |
| i686 defaults, B against A | identical | not captured |
| HUD pack absent, A against HUD Original A (menu: against the default A) | identical | identical outside the box |
| HUD pack absent, B against HUD Original A | 15,367 pixels differ, up to 231 steps: the vector lettering over the original HUD | — |
| Monitor pack absent, A against HD 4:3 A | identical | identical outside the box |
| Menu pack absent, or menu font pack absent, A against Menus Original A | identical | identical outside the box |
| Menu font pack absent, B against Menus Original A | — | 884,368 pixels outside the box: HD pictures with original lettering in the monitor |
| Monitor or menu pack absent, B | — | stopped: exit 3 and exit 64 |
| Legacy renderer: B against A; Recommissioned against HD 4:3; HUD pack absent against present | — | identical outside the box |
| `OpenGLVersion = 2.1`: B against A; against legacy HD 4:3 | — | identical outside the box |

The briefing film page after Return was identical before and after in the default style. Logged lines in the after runs, for example `[presentation] [Frontend] Style = recommissioned shows HD 4:3 menus: Monitor pack missing: assets/monitor/GPoliceMonitor.bin` and `[presentation] [HUD] Style = hd shows the original HUD: HUD pack missing: assets/hud/GPoliceHUD.bin`; the legacy and 2.1 runs logged `Recommissioned needs the OpenGL 3.0+ renderer`. All 50 runs' INI hashes were the same after the run, so the game did not rewrite a saved choice. Results: `logs/compare-gp1-flight.json`, `compare-gp1-menu.json`, `compare-gp1-i686.json`.

**Graphics-feature rule.** Point 2 applies: a choice the system cannot show is greyed out with its reason, the game runs with the setting a player would get there and logs why, and nothing new is drawn. The comparisons show that with every pack present the pictures are unchanged, and that each fall-back is pixel for pixel the style it falls to. No frame-time test was run.

**Not done.** Not played by hand; the Graphics Setup page with a greyed row and its line was not captured, only covered by the test. i686 menus and the legacy renderer on i686 were not captured. The "loading screen" is represented by the menu in the monitor and the mission's first frame without the world. A menu or monitor picture that fails its checksum after the start-up check is handled by code that was compiled and reviewed but not exercised with a damaged file.

<a id="disc-folder-20261218"></a>
## 18 December 2026 · Every script reads the disc from `local/oem-disc`

The user asked for the public and private trees to match ("fix what differs in public from private, make them match"). On 17 December thirteen scripts and tests moved to the public default, `local/oem-disc` ([that change (reference)](HISTORICAL-REFERENCES.md#ref-20fc047757d8)). Seven files, the same in both trees, still named the older checkout folder `local/oem-v1.19.2-game-data`. They now read `local/oem-disc` too:
- `scripts/fit_weapon_fx.py`, `tests/attract_demo5_throttle.py` and `tests/audio_remaster.py` here;
- in the sequel, `tools/asset-quality.py`, `verification/gped-qualification.py` and GPed's [media.py](../../gp2/editor/media.py) and [libraries.py](../../gp2/editor/libraries.py).

GPed falls back to the older folder only when `oem-disc` is missing, so a checkout that has not made it keeps working ([GPed technical guide](../../gp2/docs/GPED-IMPLEMENTATION.md#disc-folder-20261218)). The maintainers' development checkout has `local/oem-disc` as 40 links: every file of the older folder plus `GPOLICE.EXE` ([layout (reference)](HISTORICAL-REFERENCES.md#ref-747f3fb84116)), so each script opens the same bytes as before.

**Checked.** All seven compile. `ls` of both folders differs only by `GPOLICE.EXE`. GPed's `default_pc_data()` returns `oem-disc` here and for a port with neither folder. The two G-Police tests are manual, not in CTest, and were not run: they open the same files through the links. No player changed.

<a id="trace-switches-20261218"></a>
## 18 December 2026 · The four diagnostic trace switches are documented

**Request.** The tidy audit found four environment switches in G-Police's source that no document named (finding G1S-07, [below](#tidy-20261218)): `GP_CONTROLS_LOG`, `GP_HUD_LAYOUT_TRACE`, `GP_MENU_FONT_TRACE` and `GP_RESOURCE_TRACE`. The look into decision 7 recommended documenting them and proposed a paragraph. Asked whether to add them to the developer documentation, the owner answered "Yes, document them".

**Change.** Documentation only. [NATIVE-CONFIG.md](NATIVE-CONFIG.md#trace-switches) has a new section that says what each switch prints, when, from which function, how to turn it on and off, and where the output goes. The [documentation index](README.md) links it. No source file changed.

**How it was checked.** Each statement was read from the source of 18 December 2026, not taken from the proposed paragraph: `src/controls.c:66-92,204-206,255-256`, `src/render/hud_layout.inc:48-89`, `src/render/engine_texture.c:192-228`, `src/render/native_session.c:53-60,80-85,114-124`, `src/render/oem_resources.c:29-53`, the group numbers in `src/render/native_render.h:294`, and what `scripts/play_native.py:239-244` and `scripts/bench_shadows.py` remove from the environment. That reading corrected the proposed paragraph in three places:

- `GP_CONTROLS_LOG` is read only after `gp_controls_init` has loaded the imported controls profile, `.native-controls.ini` in the save folder. Without that file the function returns first and the switch does nothing. The proposal did not say so.
- The other three switches test only whether the variable exists. The proposal said to set a non-empty value; in fact `=0` and an empty value turn them on too, and only removing the variable turns them off.
- The failed-resource line of `GP_RESOURCE_TRACE` is printed as `[native-render] OEM acquire failed: …`, not under `[resource-trace]`.

The repository's local links were checked with the audit kit's link checker; the count of broken links is unchanged.

**Not done.** No flight was run, following the rule that documentation-only work does not launch gameplay. The line formats are those of the `fprintf` calls and were not compared with captured output. No test covers the switches.

<a id="tidy-20261218"></a>
## 18 December 2026 · Source tidy: nothing a player sees changes

**Request.** The owner approved the 18 December tidy audit's decisions 1, 3, 4 and 5 and "all safe improvements", and asked for decision 7 to be looked into. Decisions 2 and 6, finding XG-01 and every finding the audit classed "leave" were not touched. The maintainers made one commit per finding from their baseline `449db67`, then merged them into their `beta-3`; the commit names below are theirs, and this update carries the result. Nothing was reverted. The working kit, `.local/tidy-20261218/`, is private.

**What changed in G-Police and the shared folder.**

| Commit | Finding | Change |
| --- | --- | --- |
| `2c09ff6` | DOC-01–03, XG-06 | Seven broken links repaired, five guides added to [the guide index](README.md), the shared header note corrected |
| `1d65ff5` | G1T-05, G1T-06 | `heat_curve` (never called) and seven unused Python imports removed |
| `aadba6f` | G1S-03–06 | Five functions no program reaches removed (`gp_config_legacy_fallback`, the binding helpers `gp_binding_unique_mouse` and `gp_binding_mouse_down`, `gp_native_faces_stats`, `gp_shadow_triangle`) and one unused variable. `row_y` was kept |
| `9afc9f9` | G1S-01 | 117 standard test programs in [CMakeLists.txt](../CMakeLists.txt) are declared through `gp_test_program()` |
| `62e0612` | DOC-06 | The maintainers' handoff sections from 28 November to 14 December moved word for word to an archive; neither is in this repository |
| `9f5d660` | DOC-07 | The player guide's dated update notes moved word for word to [README-ARCHIVE-20261217.md](../README-ARCHIVE-20261217.md) (in this repository, the public guide's own notes) |
| `8dba22b` | G1S-02, decision 4 | 15 fixtures that no check runs are left out of the default build, through a `MANUAL` option; [TESTING.md](TESTING.md#unrun-20261218) indexes every unrun program and script |
| `dd047e8` | XG-03 | [shared/README.md](../../shared/README.md) names the sequel's second use of G-Police: its gamma oracle |
| `cd8ae4d`, `0668478` | ART-17, ART-18 | The installer template lost its executable bit; `scripts/play_native.py`, which [FRAME-PARTS.md (reference)](HISTORICAL-REFERENCES.md#ref-7fc54c97a68b) runs directly, gained it |
| `98b1a51` | ART-01 | The ignore files now say which matching files are tracked on purpose. Comments only; the same files are tracked and ignored as before |
| `eadfa25` | G1S-08 | Eight build lines use `CMAKE_CURRENT_SOURCE_DIR`, and `graphics-menu-input-test` uses `GP_PCRECOMP_INCLUDES` |
| `afa2631` | G1T-03 | CTest runs the installer's own tests as `packaging-installer` (9 tests, about 1 s) |
| `47fcfc9` | XG-02 | The HUD vector glyphs live once, in [shared/hud_glyphs.h](../../shared/hud_glyphs.h); the sequel includes the same file inside its own namespace |

The sequel's commits are in [its record](../../gp2/docs/DEVELOPMENT.md#tidy-20261218).

**How each kind of change was checked.**

- **Removed code.** The kit's dead-code pass builds both games at `-O0` with one section per function, re-links every program with a discard report and lists what no linked program keeps (`deadcode/build.sh`, `relink.sh`, `analyse.py gp1`). It found each removed function. A word search of `gp1`, `gp2`, `shared` and `tools` found no other use. Python imports were checked by an AST scan that also counts names used in strings.
- **Build files.** `cfg-snapshot.sh` records the sorted compile commands, `--target help`, `ctest -N -V` and its JSON, every `link.txt` and `build.make`, and the `all` lists. Before and after `9afc9f9`, `8dba22b` and `eadfa25` everything matched except the intended change: `all` lost the 15 fixtures (139 to 124 entries). `afa2631` added only the one test.
- **Moved documents.** Each move is word for word (the moved lines `diff` clean against the baseline). Every link that pointed at a moved heading now points into the archive. The kit's link check over all tracked Markdown found 112 broken or ignored targets before and after (missing private files, ignored `.local` paths); none is new. The anchors that moved are listed in `.local/tidy-20261218/moved-anchors.txt`.
- **Shared glyphs.** The four players, the editor's preview library and `woj-frame-pacing-check` built from `47fcfc9` are byte for byte the builds from the commit before (`cmp`). The specimen script's `fps_sample` output is byte-identical too.
- **Tests.** `verify.sh LABEL` runs G-Police's CTest and the sequel's 25 check programs in both widths and compares them with baseline pass `a`. It ran four times during the work (`c4` to `c7`) and once at the close. Each time G-Police matched the baseline, apart from the new `packaging-installer`, which passed: 150 of 150 on x86-64, and 149 of 150 on i686. There `native-mouse-original-hit-testing` fails as at baseline, because that desktop has no 32-bit C headers. The sequel's ten media-free checks passed and the others gave their baseline exit codes.
- **Pictures.** `captures.sh` flies G-Police's tracked route (`bench/shadow-capture-mission1.txt`, 7 ms steps, Max, 960 × 540, three captures) and the sequel's `native-patrol.py --captures` (nine checkpoints). `compare-pictures.py` compares them with baseline flight 1. The sequel's pictures are byte-identical in every round. G-Police's differ from flight 1 in at most two pixels, by one 8-bit step: (919, 10) in `city-ahead` and (234, 10) in `city-turn`, scene edges in row 10. The baseline player does the same between its own flights: `city-turn` differed in 7 of 11 baseline flights and 5 of 10 candidate flights, `city-ahead` in 1 of 11 and 2 of 10. So it is run-to-run noise, within the optimisation rule's one-step bound, not a change.

**Hand runs for the index** (the maintainers' desktop, 18 December, candidate build, private HOME, software Mesa on a private display). The results are in [TESTING.md](TESTING.md#unrun-20261218).
- 12 of the 15 fixtures pass at 0 and 4 samples and refuse 2 (exit 77). `native-frontend-cache-pixels-test` passes at 0, 2 and 4.
- `native-shadow-pixels-test` passes at 0 and 4 but asserts at 2, because the driver gives 4 samples when asked for 2. `graphics-renderer-update-test` fails at 0 on a texture min-filter assertion under software Mesa; its guide wants the GPU display. A build of `449db67` behaves the same in both cases. `legacy-submission-benchmark` was not run.
- Of the unwired sources, the strafe tests, `controls_strafe_speed_differential.py`, `test_controls_import` (2), `test_controls_integration` (3), `test_world_options_integration` (7), `watcom_overlap_differential` (54 passed), `x87_precision_differential` (0 failed) and `tests/navigate_probe.py` pass. `bitmap_text_original.py` stops at its hash check of the lifted body in the untracked `generated/recomp_0045.c`, which this branch did not change.

**Decision 7, looked into; nothing changed** (kit `decision-7.md`).
- G1S-07: four live diagnostic switches nothing documents: `GP_CONTROLS_LOG`, `GP_HUD_LAYOUT_TRACE`, `GP_MENU_FONT_TRACE`, `GP_RESOURCE_TRACE`. Recommend documenting them; the proposed text is in the kit. *(Later on 18 December 2026: the owner agreed and they are documented, with three corrections to that text, [above](#trace-switches-20261218).)*
- The legacy fallback flag is still read by `gp_config_legacy_renderer()` (`src/config.c`), so it stays.
- `gp_native_engine_require_primitive` is the default call `scripts/integrate_native_render.py` writes for an unhandled address. Nothing defines it, so it stops such a build at link time. Leave it.
- G1T-07's copied helpers keep each generator standalone. Leave them.
- G1T-16, for the owner: `tools/new-workspace` still copies the old Wine-prefix path and not `gp1/local/oem-disc`, the scripts' default layout.

**Not done.** `graphics-renderer-update-test` was not run on a GPU display.

**Close (18 December 2026).**

- **Clean builds.** `clean-builds.sh` exports a commit with `git archive`, links in the untracked build inputs (`gp1/third_party`, `gp1/generated`, `.local/toolchain`, `gp2/.local/deps`), then builds both games with `tools/build` in both widths and all 113 sequel check and GPed targets. Built this way, `449db67` reproduces the baseline exactly. On the branch every build exits 0, and the sequel's 113 targets build in both widths with no warnings. The branch's players have the same allocated sections as the incrementally built ones the tests used.

| Measure | `449db67` | Branch |
| --- | --- | --- |
| G-Police player, x86-64 | 72,676,856 B, 10 warnings | 72,676,720 B, 10 warnings |
| G-Police player, i686 | 75,312,380 B, 7 warnings | 75,312,264 B, 7 warnings |
| Sequel player, x86-64 | 5,623,952 B, 52 warnings | 5,618,584 B, 51 warnings |
| Sequel player, i686 | 5,865,220 B, 52 warnings | 5,859,928 B, 51 warnings |
| Tracked files (`counts.py`, before this record) | 4,060 files, 1,394,872,227 B | 4,066 files, 1,394,885,081 B |
| Source lines: gp1, gp2, shared, tools | 188,912; 131,047; 16,070; 426 | 188,255; 130,637; 16,364; 426 |

The warning that went is `-Wunused-function` for `text_width`, which was removed. The six new files are the five archives and the sequel's index. `shared` grew by the glyph table, and the sequel shrank by more.

- **Dead-code pass, rerun.** All 138 G-Police links and 111 sequel links re-linked without a failure (the 16 build-by-name G-Police programs were built for it). G-Police's list fell from 254 to 250 entries and the sequel's from 1,434 to 1,407. Every entry that went is code this branch removed, and no new entry appeared.
- **Final tests and pictures.** `verify.sh final`: G-Police 150 of 150 on x86-64 and 149 of 150 on i686 (only `native-mouse-original-hit-testing`, as at baseline). The sequel's 25 check programs gave their baseline exit codes in both widths. `captures.sh final` with the clean branch players: the sequel's nine checkpoint pictures are byte-identical to the baseline's. Both G-Police flights (start counts 1644 and 1645) match baseline flight 1 except the known pixel (234, 10) in `city-turn`, by one step. Over all rounds that pixel differed in 7 of 12 candidate flights and 7 of 11 baseline flights.
- **Kit.** `clean-builds.sh`, `counts.py`, `verify.sh`, `captures.sh`, the `deadcode/` scripts and every log are in `.local/tidy-20261218/`.

<a id="pause-replay-20261217"></a>
## Later on 17 December 2026 · Recordings made after a pause play

The user started a separate session on the fault found with the [recording sign](#recording-sign-20261217): a recording made after the mission had been paused and resumed stopped in playback with "visibility input does not match simulation". [Guide](DEMO-TOOLS.md#pauses-in-a-recording).

**Cause.** The recorder wrote nothing while the pause flag `0x532494` was set, but the game runs three kinds of step then that matter. The evidence is in the two failing clips of that evening (`t-pause-1`, `t-pause-2` in the recording-sign kit) and the lifted runner:
- The runner `0x4684A0` sets the flag *after* the recorder has captured the step, and still simulates it: `append_record` then threw it away.
- The pause menu `0x465D70` clears the flag in the middle of a step, after the recorder had declined it. Each failing clip holds exactly one animation tick (type 3) with no step (type 0) at its time, at 12,373 and 12,388 ms. The clips that play hold none. Replay was one gameplay random draw behind from there, and asked a visibility question out of order 71 and 72 ms later.
- A paused step can also run at a later time than the one before, with another key, or with an event that drawing queued. Effects and scans that complete on the pause screen were dropped as well.

**A second cause, found by the new routes.** A slide (Q and E, on by default) also failed to play, with no pause at all: on the installed player two flights of two drifted, with the first difference some 10 to 15 ms into the slide. `gdb` on both halves of a flight showed the slide's own 20 ms timer (`tick_remainder` in `src/controls_strafe.c`) out of phase, at 17 ms against 18 in one flight and 15 against 12 in another, before any key was pressed. It had started one step later in playback (10,523 ms against 10,507). A pause and time-stop restart the same timer, so the recording has to hold it for a pause to replay too, and it is repaired here rather than apart.

**Change.**
- **`src/demo_tools.c`:** layout revision 7. The step that enters a pause, the step that resumes and any paused step that is due are recorded (`step_due`, `gp_demo_tools_capture`, `gp_demo_tools_simulation_begin`, `gp_demo_tools_record_write`); the other paused steps are not. Effects and scans on the pause screen are recorded. Byte 265 says whether a step was simulated paused and byte 266 holds the slide's timer; playback sets both. Recordings still end before the mission-end menu (`mission_over`). A clip with steps but no time is not saved. Revisions 5 and 6 are read as before.
- **`src/controls_strafe.c`, `.h`:** `gp_controls_strafe_record_timer` and `gp_controls_strafe_replay_timer`.
- **`tests/demo_tools.c`:** `test_pause_recording`, `test_stopped_clock_recording`, `test_pause_playback`, and the rewind test for revision 7. **`tests/controls_strafe.c`:** the timer after a pause, a lost focus and in replay.
- The generated code and its seams are unchanged.

**Tried and taken back.** Recording the animation tick of the frame that stops time seemed right by the same reasoning. `p-timestop`, which the installed player plays cleanly, then ended with "simulation differences detected": one difference, in the visual random word. Time-stop is recorded as before.

**Build.** The maintainers' `beta-3` working tree with the [recording sign](#recording-sign-20261217) and the [missile scorch](#missile-scorch-20261217), in the private kit `gp1/.local/pause-replay-20261217/`: `./build-3jobs.sh 64 b64 all`, `./build-3jobs.sh 32 b32 all`; no warnings from the changed files.

| Player | SHA-256 |
| --- | --- |
| x86-64, `players/fix-64/gpolice-native` | `457ba9014be97c5720ca3aa16597c50ecfcbc4c6523cdd1e287f25b493490d54` |
| i686, `players/fix-32/gpolice-native` | `a2ba399eca60bb96eb1f7b10f0711f19e909e7b8807a0a32864312ad26d6bea6` |
| Compared with, `players/old-64` and `old-32` | the installed `1efbd704…` and `83d98e6e…` |

**Checks.** Mission 1, the English PC OEM disc (v1.19.2), every option at its maximum, real time, offscreen 1920 × 1080, a private home, settings file and saves, silent audio: `./round.sh fix fix-64 64 ROUTE:N …` and `./round.sh fix32 fix-32 32 …` from the kit. A flight counts as playing only if it ends with "End of recording" and logs no state difference.

| Route | What happens before or in the clip | Installed, x86-64 | Fixed, x86-64 | Fixed, i686 |
| --- | --- | --- | --- | --- |
| `t-pause` | One pause before | 0 of 1 | 3 of 3 | 2 of 2 |
| `p-many` | Several pauses before | 0 of 1 | 3 of 3 | 2 of 2 |
| `p-inside` | Two pauses during the clip | 0 of 1 | 3 of 3 | 2 of 2 |
| `p-menu` | Firing into a pause, menu keys moved | 0 of 1 | 2 of 2 | 1 of 1 |
| `p-strafe` | A slide into a pause, then another slide | not counted | 3 of 3 | 2 of 2 |
| `p-busy` | Thrust, fire and slides into two pauses | not counted | 3 of 3 | 2 of 2 |
| `t-strafe` | A slide, no pause | 0 of 2 | 3 of 3 | 2 of 2 |
| `p-timestop` | Time-stop | 1 of 1 | 2 of 2 | 1 of 1 |
| `p-strafe-timestop` | A slide into time-stop | 0 of 1 | 2 of 2 | 1 of 1 |
| `t-view`, `t-hud`, `t-wait` | The three controls | 2 of 2 each on the 20:44 player *(recording-sign kit)*; `t-view` 1 of 1 here | 2 of 2 each | 2 of 2 each |

- `p-strafe` and `p-busy` were flown on the installed player with an earlier form that still held keys on the pause screen. Escape did not resume the mission then, so those two flights recorded nothing.
- On i686 the installed player `83d98e6e…` failed the same two ways: `t-pause` stopped (0 of 1) and `t-strafe` drifted (0 of 1).
- Older recordings (`./play.sh`): revision-6 clips of the three controls, saved by the x86-64 player `61ff4215…`, play to the end without a difference on x86-64, and two of them (`t-view`, `t-hud`) on i686. The revision-6 clip made after a pause still stops, as it must. The installed player does not list a revision-7 clip.
- `pauses.py` lists what a clip holds around each pause: in `p-busy` two paused steps and the one that resumes, for each of two pauses; in `p-strafe` one and one.
- CTest: 149 of 149 on x86-64 (`./ctest.sh 64 b64`). On i686 148 of 149 (`./sbx.sh 32 b32 LD_LIBRARY_PATH=… -- ctest --test-dir /work/.local/build32 -j3`, with the toolchain's i386 libraries); `native-mouse-original-hit-testing` fails as before, because the build image has no 32-bit C headers.
- The unit test fails when any one of fourteen parts of the change is undone (`mutant/make.py`, then `mutant/run.sh`).

**Optimisation rule.** Not an optimisation. Nothing drawn changes, and there is one path on every system.

**Not done.** Not flown: other missions, a pad, a pause while time is stopped, a clip that runs up to the end of a mission (the unit test covers that end), and a scan that completes on the pause screen (unit test only).

<a id="recording-sign-20261217"></a>
## Later on 17 December 2026 · A sign when a recording starts and stops

The user asked: "put a little sign on the screen when a recording starts and when it stops during gameplay". In flight this game showed nothing at either moment; only the pause screen and the terminal log did. Weapons of Justice already shows `REC 0:12` while recording and a message at each end, so it was not changed. [Guide](DEMO-TOOLS.md#recording-sign).

**Change.**
- **`src/demo_tools.c`, `.h`:** `sign()` sets the status text and notes the time; `gp_demo_tools_record_start` and `gp_demo_tools_record_close` use it for every way a recording starts, fails to start or ends. `gp_demo_tools_sign(now)` gives the text for 2,500 ms, and nothing during playback. Two messages were reworded, because they are now read in flight: "Recording from here - R stops and saves" is "Recording" (the key has been the player's choice since 8 November), and "Recording ended before any new simulation steps" is "Recording stopped - nothing was recorded". The recording file format is unchanged.
- **`src/debug_tools_draw.c`:** `recording_sign()` draws the plate at the top left of the picture, with a red mark while the recording runs. `text()` keeps its strokes at least a pixel wide; at 640 × 480 "SAVED" had read as "SNVED".
- **`tests/demo_tools.c`:** `test_recording_sign`: start, save, an empty clip, a refused start, a mission's end, the time limit, and none during playback.

**Build.** The maintainers' `beta-3` working tree with the [missile scorch](#missile-scorch-20261217), in the private kit `gp1/.local/recording-sign-20261217/`: `./build-3jobs.sh 64 b64 all` and `./build-3jobs.sh 32 b32 all`, no warnings. Players in the kit:

| Player | SHA-256 |
| --- | --- |
| x86-64, `players/sign-64/gpolice-native` | `1efbd7041b80dfb872208b72ab9e9bf1aa7073f83093f40b3a71c9c480c9c547` |
| i686, `players/sign-32/gpolice-native` | `83d98e6e2ac6cd9035f83712df4b9026679d5359d34b67f130a9746077285f89` |

**Checks.** Mission 1, the English PC OEM disc (v1.19.2), every option at its maximum, offscreen 1920 × 1080, a private home, settings file and saves, silent audio, with `DebugKey.Record=19`, `DebugKey.HUD=35` and `DebugKey.DemoBrowser=25`.
- CTest 149 of 149 on x86-64, 148 of 149 on i686. The one failure, `native-mouse-original-hit-testing`, is the known one: the build image has no 32-bit C headers.
- Real time (`./fly_real.sh real64 … sign-play.txt`, and `real32` with `bits=32`): the sign came up 0.2 s after each start and stop and was gone 3 s later in flight, with the HUD hidden and on the pause screen, the same on both architectures. A playback started within 2.5 s of a save did not show it.
- Fixed 7 ms step (`./fly_nofps.sh step-sign … sign.txt`) against the installed player `61ff4215…`: the three captures without a sign are identical, and the other twelve differ only inside the plate. The sign runs on the computer's clock and not the game's, so in a fixed-step flight it can outlast 2.5 s of game time.
- The legacy renderer at OpenGL 2.1 and 640 × 480, in a private virtual display with Mesa's software OpenGL (`legacy_fx.py … routes/legacy.txt 2.1`): both signs there and readable.

**Found on the way, not repaired.** A recording made after the mission was paused and resumed may not play: the installed player `61ff4215…` stopped with "visibility input does not match simulation" in two flights of two with one pause before the clip (`routes/t-pause.txt`; step 19,608 at 12,444 ms and step 19,609 at 12,460 ms). With a view change, the HUD hidden and shown, or a 20-second wait instead (`t-view`, `t-hud`, `t-wait`) it played to the end in two of two each. The longer route, which also pauses, stopped on both architectures with and without the sign. The cause is not known ([guide](DEMO-TOOLS.md#pause-replay-fault)). *(Found and repaired later that day, [above](#pause-replay-20261217).)*

**Optimisation rule.** Not an optimisation. One path on every system and renderer, and pictures without a sign are unchanged.

**Not done.** Not seen in a flight: the messages for a full or failing disk, a recording ended by the end of a mission or by a restart (the unit test covers the mission's end), and other missions.

<a id="missile-scorch-20261217"></a>
## Later on 17 December 2026 · Missile scorch

The user asked: "implement missile scorch effects to both games as planned". The plan was offered on 16 December and deferred ("we'll come back to it"). The design is the sequel's ([missile scorch (reference)](HISTORICAL-REFERENCES.md#ref-d0dbc1d6277a)); this game's side is in its guide ([missile scorch](WEAPON-EFFECTS.md#missile-scorch)), and the sequel's record has [its side](../../gp2/docs/DEVELOPMENT.md#missile-scorch-20261217).

**Change.**
- **Shared rules** ([shared folder](../../shared/README.md)): `mark_patterns.hpp` gains the kind `MISSILE` and `missile_scorch` (a scorch with no patches or fires, kept 120 s, a ring of 8, embers over 1,520 ms); `weapon_cooling.hpp` the explosion's glow figures and `MISSILE_SCORCH` 0.75 and `EXPLOSION_LIFT` 0.012; `marks-golden.txt` two missile masks, written by the sequel's `tools/marks-design-figures.py`.
- **`src/render/surface_marks.h`, `.hpp`, `.cpp`:** `GP_MARK_MISSILE` and the three figures (checked against the shared ones at compile time); a missile scorch takes up to eight grids, never merges, and has a scorch's embers; a blast's (a bomb's or a missile's) surface is looked for 600 units in front as well as behind, the nearest face either way (`BLAST_FRONT`, `front_for`, `meet`); a hit with no surface traces where the nearest face on its line lies.
- **`src/render/weapon_fx.c`:** missile strikes, a dome paired with its explosion (`strike_dome`, `strike_explosion`, `strike_sweep`, `strike_pair`), the scorch, and the glow moved over it (`strike_glow`); `missile_arrived`, which makes the IR missile's blast a missile's; a trace line for each blast's verdict; the afterglow's life from the shared figure.
- **`tests/surface_marks.cpp`:** the golden file's missile cases, a missile's scorch over sixteen textures, a missile hit with and without reach through the module, and blasts under, between and out of reach of surfaces.

**Build.** The maintainers' `beta-3` working tree. In the private kit `gp1/.local/marks-20261216/`: `./build-3jobs.sh 64 missile64 all`, the kit's `build.sh` with three jobs. A first build with five jobs stopped at 94 % when the desktop restarted. The cause is not known, and the three objects written last were removed before the build was resumed. Then `./ctest.sh 64 missile64`, new, which brings the build up to date and runs CTest in the same offline environment. x86-64 player `61ff421542ef189567e91060d0dff27d76fcab07aa6d3c0a9e2c16fe1e4abb6b`, copied to `players/missile-64`. No i686 player was built.

**Checks.** Mission 1, the English PC OEM disc (v1.19.2), every option at its maximum, a fixed 7 ms step, offscreen 1920 × 1080, a private home, settings file and saves, silent audio, `GP_WEAPON_FX_TRACE=2`; routes `fire-close`, `hyp-close`, `star-close`, `ir-close` and `rk-close` (new: the far routes with the nose pitched down), `fx-close2-chase`, `d5-close`, `d1-close`, `xs-close`, `mis-all-close`, and for walls `fire-burst` and the `side` routes. The [validation table](WEAPON-EFFECTS.md#validation-missile-scorch) has every result. In short:
- CTest 149 of 149; `surface-marks` 2,888 of 2,888, the two missile masks byte for byte.
- Every missile's blast on the pad, the street and a tower's wall laid a missile scorch, and its glow stood over it. Bombs stayed bombs, with the same scorches as on 16 December. The cannon's dome was never followed.
- Original against the installed player (`surface-64`, `0777244e…`) on four routes: 6, 13, 16 and 13 differing pixels, largest step 1.

**Found on the way and changed.** On the pad the original sets a blast's dome under the surface it draws, so neither a missile's nor a bomb's scorch found the pad ([blasts look in front](WEAPON-EFFECTS.md#marks-blast-front)). The IR missile's blast was taken for a BMB-500's, because both hazes shrink at about 1.1 of scale a ms, and drew a bomb's blast at Low and Medium in the installed players ([the IR missile](WEAPON-EFFECTS.md#missile-scorch-ir)). A salvo of Rockets paired its later domes with the first Rocket's explosion; each explosion now takes one dome.

**Optimisation rule.** Original unchanged within one step, as above; one path on every system and renderer; nothing greyed out, as nothing needs a feature a system may lack.

**Not done.** The i686 player, the legacy renderer, frame time, flat roofs, a missile on a craft standing on a street. *(Later that day the i686 player was built and checked, below.)*

**The i686 player (later that day).**
* **Build and CTest.** `./build-3jobs.sh 32 missile32 all` in the kit, copied into `players/missile-32`. CTest in the build environment with the toolchain's i386 libraries on `LD_LIBRARY_PATH` (`./sbx.sh 32 missile32 LD_LIBRARY_PATH=… -- ctest --test-dir /work/.local/build32 -j3`): 148 of 149. The one failure, `native-mouse-original-hit-testing`, compiles a 32-bit program while it runs, and the 64-bit build image has no 32-bit C headers (`bits/libc-header-start.h`); it passes on x86-64. Without that library path 37 tests could not load a 32-bit SDL, the environment and not the player.
* **Its round** (`./round32.sh jobs-missile-32.txt`, the kit's `round.sh` with `bits=32`): `ir-close` and `rk-close` at Low, `star-close` at Medium, `fire-close` at Low. Each strike was read as a missile's and laid its scorch, as on x86-64: the IR missile 1, the Rockets 3, the Firestreak 1, the Starburst 6 with 2 submunitions at the pad's edge laying none. The IR missile's scorch lay at the same point with the same grid as on x86-64. Low's sparks and rays fall differently between the architectures (Original matches), so Low was compared by eye: the same blast, then the same dark scorch on the pad under the cooling glow. Original against the installed i686 player: `fire-close` 5 and `ir-close` 12 differing pixels, largest step 1; against the x86-64 player 4 and 13, step 1.

<a id="ctest-plain32-20261217"></a>
## 17 December 2026 · All 149 tests pass; plain `--32` builds both games

**Request.** The user asked why the 32-bit build could not be tested in a sandbox ("weve tested i686 on this machine before"). After the answer they approved three package downloads, asked about the eight failing tests, then said: "fix tests that are still useful, retire any you determine are not".

**Plain `--32`.** It was tested in a private multilib system: a copy of the offline build image with the bundled 32-bit packages, plus three Ubuntu packages fetched from Launchpad and checked against its SHA-256. Both games built. G-Police passed 149 of 149 tests, and the sequel's checks matched its x86-64 run ([how and results](TESTING.md#plain32-20261217)).

**The eight tests.** All eight are useful; none was retired ([table](TESTING.md#ctest-eight-20261217)).
- Three needed the game's Python environment `gp1/.venv`. It was made from the bundled wheels, with no network.
- Two named their tracked packs by a path that works only from `gp1/build`. They now name them from the source folder.
- Two mouse-menu tests had not been updated for the gamepad hooks of 5 December. They now pin the original code without the hook and run the hooked code. *(Public edition: this repository keeps its own fix of these two tests from 15 December 2026, [above](#mouse-gamepad-20261215).)*
- The haze pixels test now skips a sample count the driver cannot allocate exactly, as the game greys it out.

**Checks.**
- In the private image, from the working tree over `509bc85`: CTest 149 of 149 in an x86-64 build and in the plain `--32` build.
- The three Python tests were also run by hand with `.venv/bin/python`.
- Players are unaffected: only tests and their CTest registration changed.

**Optimisation rule.** Not applicable: no game code changed.

<a id="shared-folder-20261217"></a>
## 17 December 2026 · A shared folder: G-Police builds without Weapons of Justice

**Request.** The user asked for the roadmap item [shared-code-20261216 (reference)](HISTORICAL-REFERENCES.md#ref-a2693c7dbcdc) to be done ("just do 4"). G-Police is the main game and Weapons of Justice its expansion: G-Police must build, install and play without `gp2/`. A parent session gave the item to a sub-session, with no installing, committing or frame timing.

**Change** ([shared folder](../../shared/README.md), [the rule (reference)](HISTORICAL-REFERENCES.md#ref-67e05c4c6919)).
- **Moved into `shared/`, one copy each:** `crash_host.h` (from `src/`), `opengl_version.h` (`src/`), `readonly_file.h` (`src/common/`), `window_msaa.h` (`src/common/`), `menu_target.h` (`src/render/`) and `crt_presentation.h` (`src/render/`); the sequel's byte-identical copies are deleted. From `gp2/native/common/`: `settings_layout.h`, `settings_type.h`, `settings_font.cmake`, `settings_font_data.h.in` and `SettingsFont.bin`. Each pair was compared byte for byte before the move; `readonly_file.h` gained only a comment.
- **Moved into `gp1/`:** `SettingsTitles.bin` and `settings_title_data.h.in` to `src/`, and `prepare_settings_fonts.py` to `scripts/`, because only this game uses the title face. The script now writes `shared/SettingsFont.bin` and `src/SettingsTitles.bin` and has a `--check` mode.
- **SMAA, one copy:** `third_party/smaa/` moved to `shared/smaa/` with its licence; the sequel's copy is deleted. The sequel's `embed-smaa.py` moved to `shared/` and now writes `shared/smaa_shader.inc`, only the string literal. `native_smaa.c` includes it as the initialiser of `gp_smaa_shader_source`, as the sequel's `graphics.cpp` does for its own variable. `scripts/embed_smaa.py` and `src/render/native_smaa_shader.inc` are deleted. The sequel's `.gitattributes` (`smaa/* -whitespace`) moved to `shared/`.
- **Build:** `shared/shared.cmake` (sets `GP_SHARED_DIR`, includes `settings_font.cmake`) is included by both games' `CMakeLists.txt`. Sources reach the shared files by relative includes, for example `#include "../../shared/opengl_version.h"` from `src/`; no include directory was added. The links `src/render/mark_patterns.hpp` and `weapon_cooling.hpp` (and the sequel's) are replaced by relative includes.
- **Tests:** two new CTest cases, `standalone-gp1-tree` ([tests/standalone_tree.py](../tests/standalone_tree.py)) and `smaa-shader-embed` ([how they work](TESTING.md#standalone-tree)). `scripts/check_clean_build.py` now records and copies `shared/` with `gp1/` and checks it for changes.
- **Package:** `export()` in `gp2/tools/beta2/build.py` exports `shared` for a public commit that has it and otherwise copies it from the checkout; the Beta 2 list for the pinned commit is unchanged ([builder notes](../../gp2/tools/beta2/README.md)).
- **Documents:** this entry, [TESTING.md](TESTING.md#standalone-tree), the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-f26b3d401963), the [player guide](../README.md)'s layout, and dated notes where a guide named an old place ([NATIVE-SMAA.md](NATIVE-SMAA.md), [BUILD-REPRODUCIBILITY.md](BUILD-REPRODUCIBILITY.md), [LOW-MEMORY.md (reference)](HISTORICAL-REFERENCES.md#ref-1cc70e62f84e), [RENDERER-TIERS.md (reference)](HISTORICAL-REFERENCES.md#ref-22495be41dd5), [OPENGL-VERSION.md (reference)](HISTORICAL-REFERENCES.md#ref-0262b9d4fe57), [CRASH-REPORTING.md](CRASH-REPORTING.md), [GRAPHICS-MENU.md](GRAPHICS-MENU.md), [CRT-PRESENTATION.md](CRT-PRESENTATION.md), [WEAPON-EFFECTS.md](WEAPON-EFFECTS.md)); the sequel's guides, GPed's handbook and technical guide, the root README, AGENTS.md, roadmap and checkpoint. The sequel's [record](../../gp2/docs/DEVELOPMENT.md#shared-folder-20261217) lists its side.

**Deviations from the item, and why.**
- Relative includes rather than an include directory: many checks under `tests/` and the sequel's `verification/` compile single files by hand with their own `-I` flags, and `native_render.h` includes `crt_presentation.h`, so an include directory would have meant changing every one of them. A relative path also says in the source that a file is shared.
- `SettingsTitles.bin` went to `src/`, not `assets/`, because the build embeds it and `src/` is what the public export carries as code.
- One shared literal-only `smaa_shader.inc` rather than one generated file per game, so both games keep their own variable name and their players stay byte-identical.
- The package list is conditional, because `build.py` exports from a pinned public commit that predates `shared/`.

**Build and disc.** Working tree on `beta-3` over `44e9259`. No disc and no flight: nothing is drawn differently, and the players are compared byte for byte instead. Private kit `.local/shared-20261217/` at the checkout root (scripts `make-tree.sh`, `make-nogp2.sh`, `build-players.sh`, `run-ctest.sh`), and the build folders `gp1/.local/shared-20261217/` and `gp2/.local/shared-20261217/`. Host GCC 13.3, CMake 3.28.3, no i686 multilib; i686 with `--compat32` and the project's sysroot.

**Checks and results.**
- **Same players, byte for byte.** `make-tree.sh HEAD tree` (files of `44e9259`) then `build-players.sh before`; the tree moved aside, `make-tree.sh WORK tree` (this change) in the same place, then `build-players.sh after`. Each builds with the tree's own `tools/build` into the same folders, `gp1/.local/b-64` and `b-32`, `gp2/.local/b-64` and `b-32`. Every file is identical:

  | File | x86-64 SHA-256 | i686 SHA-256 |
  | --- | --- | --- |
  | `gpolice-native` | `e701aa4e245986dde3a6e8b77c4e1569b47487560ce56915aa457038204ecba1` | `ae17ee42f1c4a088056c6d4ebc997a5a3f1bb795f536f049ec85b68b90eb8c3b` |
  | `woj-native-mission` | `c1cdc4f846e815ad86c23add986ecdc45c2aa4de3ee61040cac2670d4369bd7b` | `93a55ea453491aa927c5c8207af98a33af165b816ec3dd66c0dbe15dc0ff13b0` |
  | `libgped-preview.so` | `93a3deb72cce20a7809d80f74af491d669ad76f26b3ca99cb035620f0ae4e07a` | `a3f16bd0bc64f27c9ee8dbb95c1654b389370d595cf841a58de7f446d591ca6f` |
  | `WOJMonitor.bin` | `e9ad02326c3629e408f13a40d8744d58ac5094d55bf73ac1a904b7290d905290` | the same |

  They differ from the installed players, which `tools/build-offline` builds in its own container with another toolchain setup; the comparison is between the two scratch builds. The sequel's x86-64 player built from the change into a different folder, `gp2/.local/shared-20261217/b64`, was again `c1cdc4f8…`, so the include paths do not reach the binary. Identical players draw identical pictures, so no frames were compared.
- **G-Police without `gp2/`.** `make-nogp2.sh nogp2` made a tree of `gp1/`, `shared/` and the root `tools/` (the files of the next release's list) with the ignored inputs linked, and no `gp2/`. In it, `RECOMMISSIONED_BUILD_DIR=… tools/build gp1` and `tools/build gp1 --compat32` returned 0, then `cmake --build` of every target returned 0 on both. The players are the same bytes as above (`e701aa4e…`, `ae17ee42…`). The builds printed only the known warnings: x86-64 5 (third-party `win32hle`), i686 2 for the player and 5 with every target (`hle_path_selftest.c`, `tests/save_overlay.c`), none in a changed file. CTest under `run-ctest.sh` (i686 through `tools/with-i686`): **141 of 149 on both architectures**, the usual eight failing for optional packs or a GPU display (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`), the same eight as on 16 December. No build file in either folder names a `gp2` path, and no `gp2/` appeared.
- **Every mode of `tools/build`.** From the checkout root with `RECOMMISSIONED_BUILD_DIR` under `gp1/.local/shared-20261217/` and `gp2/.local/shared-20261217/`: `tools/build gp1` and `tools/build gp2` returned 0, and so did `--compat32` (the scratch tree above). Every target built: G-Police's in `gp1/.local/shared-20261217/b64` and in the tree without `gp2/` on both architectures; the sequel's 110 check and tool targets on both ([its record](../../gp2/docs/DEVELOPMENT.md#shared-folder-20261217)). `tools/build gp1 --32` and `tools/build gp2 --32` stop in CMake's compiler test (`cannot find Scrt1.o`), at `44e9259` as after the change, because this host has no 32-bit multilib; that mode was not tested.
- **CTest**, with a private home, a private X display (`xvfb-run`) and silent audio, outside the sandbox because many cases write to `/tmp` (`run-ctest.sh`): x86-64 from the working tree in `gp1/.local/shared-20261217/b64`, 141 of 149, and both architectures in the tree without `gp2/` as above, all with the usual eight failing. *Before that, three runs inherited the desktop's display by mistake instead of Xvfb: `44e9259` in the scratch tree gave 140 of 147 on both architectures and the change 142 of 149 on x86-64, the same seven failing; `native-haze-pixels` passed there because it had a GPU display. Nothing else differed, and they wrote only to a private home.* The two new cases pass; `standalone-gp1-tree` took 2.5 s.
- **Guard on the commit before:** the guard run on the files of `44e9259` fails as it should, naming `CMakeLists.txt:3`, `graphics_menu.c:5` and `:6`, `settings_ui.h:4` and the missing `settings_font.cmake` ([negative control](TESTING.md#standalone-tree)).
- **Generators:** `python3 -B shared/embed-smaa.py --check` and `python3 -B gp1/scripts/prepare_settings_fonts.py --check` match; `python3 -B gp1/scripts/check_clean_build.py --self-test` and `python3 -B gp1/tests/standalone_tree.py --self-test` pass.
- **The sequel's checks** (its side, in [its record](../../gp2/docs/DEVELOPMENT.md#shared-folder-20261217)): 110 check and tool targets built; the media-free checks passed.
- **Package list:** `export()` run against a made-up Git repository with a Beta 2-like commit exported the same paths as before (`gp1/third_party/smaa`, `gp2/third_party`, no `shared`), and against a commit with `shared/` exported `shared` and neither old folder. The `nogp2` tree above holds the new list's G-Police paths.
- **Installed players untouched:** `gp1/build`, `gp1/build32`, `gp2/build` and `gp2/build32`, `gp1/build/GPoliceNative.ini`, the sequel's own settings file and the saves were not built into, read by a check or changed.

**Not done.** A package built from the new list, and installing G-Police from the PC disc alone with it: `build.py` exports from a pinned public commit, and no public commit has `shared/` yet. Plain `--32` on a host with multilib.

**How the change meets the optimisation and graphics-feature rule.** No code is rewritten and no picture changes: every player and library is byte-identical before and after on both architectures. Nothing is greyed out.

<a id="surface-stand-20261216"></a>
## 16 December 2026, late evening · Cannon and laser hits on the surface; eight groups for a scorch

**Request.** The user asked for the sequel's new effects to be ported so the games match ("port all of the new effects back to gp1 so the games are matched, then install"). The port below measured this game's hits 140 to 400 units in front of their surface, the fault the sequel had; for the sequel the user had said "you certainly may break the rule for this effect, make it work as well as possible. do on the surface". The parent session therefore decided to port the sequel's fix as part of matching the games, and to widen the scorch's group cap if that removed visible cuts. *(Corrected on 17 December 2026: this paragraph first quoted the parent session's brief as the user's words.)* The brief: move the remastered hit's spike, dome, hot spot, sparks, a laser's scar, pop and thrown bits and Medium's light to the point the mark lies at; hold the hit back, drawing nothing, until that point is known, and never draw it at the original's place first; give up after a few frames; let a laser stream's later hits on a burn stand at once; leave bombs and Original alone; add a trace line; and give scorches up to eight texel grids if the atlas allows it and the stills show the cut gone.

**Change** ([guide](WEAPON-EFFECTS.md#marks-surface)).
- `src/render/weapon_fx.c`: anchors, one per cannon or laser hit, at the place the original put it (`anchor`, `anchor_find`, `anchor_new`, `anchor_set`, `anchor_now`, `anchor_hit`, `ANCHOR_SAME` 4 units, `ANCHOR_FRAMES` 4, `ANCHOR_KEEP` 240); `stand()`, called by `replace()` before the mesh is placed, which registers a spike's hit (moved there from the later `SPIKE` and `PARTICLE` cases), holds a waiting layer back and gives the place to draw it; the spike's aftermath now waits in its record (`instance.waits`, `hit_tick`) and starts where the spike is first drawn, born at the hit's moment; a thrown bit's tail starts from where it stands; `gp_weapon_fx_hit_surface()`, the marks' answer; `mark_hit()` returns whether the hit waits. A laser haze held back is still noted, so its spike and bits are still known as the laser's.
- `src/render/surface_marks.h` and `.cpp`: `gp_surface_marks_hit` returns 1 when the hit waits; each bullet or laser hit is answered from `lay_pending()` (the mark's centre, or a deepening hit's own point on the mark, or no surface; also when off the screen or never drawn round); new `gp_surface_marks_on_mark` (a hit on a mark already laid, answered at once by the rule that deepens it) and `gp_surface_marks_taking`.
- `src/render/surface_marks.hpp`: `MAX_GROUPS` 8 and `HIT_GROUPS` 4; `groups_for(kind)` gives a scorch eight and a hole or burn four; `lay()` uses it.
- `tests/surface_marks.cpp`, `tests/surface_marks_stub.c` and `tests/weapon_fx.c`: the checks in the [testing guide](TESTING.md#surface-stand-test). The stub can now take hits for the test.
- Documents: the guide (new [on the surface](WEAPON-EFFECTS.md#marks-surface) and [eight groups](WEAPON-EFFECTS.md#marks-groups), dated notes on the earlier passages, [validation](WEAPON-EFFECTS.md#validation-stand), limits, history), [TESTING.md](TESTING.md#surface-stand-test), the [player guide](../README.md), the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-685da3eceb7c), and the sequel's [marks design (reference)](HISTORICAL-REFERENCES.md#ref-951f8f9c1b61) (decision 8's note). No sequel source changed; the shared rules did not change.

**Deviations from the brief.** None in behaviour. Two things it did not name: a hit with the marks off (Original, or marks turned off by a failure) never waits; and a second spike of one hit (the engine's, within the cannon's one-aftermath rule) takes the first one's answer. The wait is two frames, not one: the faces round a hit are copied on the frame after it, and its mark is laid when that frame's opaque world is complete, after that frame's effects are drawn.

**Build and disc.** Kit `gp1/.local/marks-20261216/`, offline build environment, working tree on `beta-3` over `39bf57b`. Final players: x86-64 `players/surface-64/gpolice-native` `0777244e0aea8364558348ef4bb8e1ffcbe9362fd7f662e4f8c2c0ffa2569764`; i686 `players/surface-32/gpolice-native` `c5985e7163126f3ebb86dde892f83daf980632cac784db5e1e6becce39c6128c`. The stills were flown with `players/stand-64` `c47fb23e4a69559072bfd859748923835ef6259e716a61e9884a47417c2a7613`, built before `ANCHOR_KEEP` was added. Disc: the English PC OEM disc, v1.19.2. Every flight: Mission 1, a private home, settings file and saves, silent audio, offscreen 1920 × 1080, fixed 7 ms step, `GP_WEAPON_FX_TRACE` 1. Compared with the installed LASER players through their kit copies (`3a54f283…`, `a90a5fc5…`).

**Checks and results** ([validation](WEAPON-EFFECTS.md#validation-stand)).
- **Unit tests:** `surface-marks` 1,192 of 1,192 with the shared reference masks; `weapon-fx` passes. CTest 139 of 147 on both final players, the usual eight failing for optional packs or a display. No warning in a changed file.
- **Where hits stand** (trace lines, Low and Medium): cannon at a wall 358 units behind the original's place and the second round into its hole 367, at once; cannon at the pad 143 and 227; laser at a wall 183 and 184, and the third hit on a burn 196, at once. The final i686 player gave the same points; the legacy renderer, in its 800 × 600 window, 338 and 347.
- **No jump, frame by frame** (2× enlarged, brightened sheets, every 7 ms): on every first hit one frame with nothing, one with the mark's ember alone, then the flash over the ember, steady in every later frame; at 600 ms the hot spot lies inside its ember, where before it sat beside it. Nothing was drawn at the original's place. The same on x86-64 at Low and Medium, on i686 and on the legacy renderer.
- **Bombs and scorches:** no bomb wrote a "stands" line. The BMB-1000's scorch laid eight groups (four before) and its straight cuts at the kerb line and below the second road marking are gone; it still found more than eight grids. The bomblet's scorch needed three, as before.
- **Original against the installed players:** x86-64 `mk-cannon-wall` 0 differing pixels, `fx-close2-chase` 14, largest step 1; i686 `fx-close2-chase` 17, largest step 1.
- **Repeat flights:** the same player flown twice at Low differs from the trigger on (largest step 245; the hits stand at the same points); with `GP_WEAPON_FX_TRACE=2` the two builds were handed the same 1,714 effect records and drew the same within step 1. The cause of the flight-to-flight difference was not traced.
- Sheets in the kit: `sheets/stand-cannon-wall.png`, `stand-cannon-wall-before-after.png`, `stand-cannon-street.png`, `stand-laser-wall.png`, `stand-bmb1000.png`, `stand-cannon-wall-final.png`, `stand-cannon-wall-legacy.png`.

**Not done.** Frame time, the OpenGL 3.0 ceiling, a real graphics driver, a comparison video, play by the user, a hit on a flying craft.

**How the change meets the optimisation and graphics-feature rule.** Original is unchanged: the new code runs only for an effect being replaced, which Original never draws, and the Original flights match the installed players within one step. Low and Medium change where cannon and laser hits are drawn and how far a scorch reaches, on purpose and at the user's word; one path does it on every system and renderer, nothing is reduced for older hardware, and nothing needs greying out because nothing needs a feature a system may lack.

<a id="surface-marks-20261216"></a>
## 16 December 2026 · Surface marks ported from Weapons of Justice

**Request.** The user asked for the sequel's new effects to be ported back to the first game so the games match, then installed. A parent session gave this port to a sub-session with a brief: share the rules, not the plumbing; collect faces cheaply; lay as the sequel's `marks::lay` does; draw again from the faces' own texture coordinates; and leave installing to the parent. Later the same day the user set G-Police as the main game and Weapons of Justice as an expansion, so the rules went into a new top-level `shared/` folder rather than being linked from `gp2/` ([roadmap (reference)](HISTORICAL-REFERENCES.md#ref-a2693c7dbcdc)).

**Change.** Bullet holes, laser burns and bomb scorches at Low and Medium ([guide](WEAPON-EFFECTS.md#marks)). New: `src/render/surface_marks.h`, `surface_marks.hpp`, `surface_marks.cpp`, `tests/surface_marks.cpp`, `tests/surface_marks_stub.c`, and the links `src/render/mark_patterns.hpp` and `weapon_cooling.hpp` to `shared/`. Changed: `weapon_fx.c` and `.h` (the hits, the frame hooks, `gp_weapon_fx_in_effect`, the camera and ember colours), `engine_live_material.c` and `.h` (the face observer and moving brackets), `shadows/native_shadow_live.c` (the owner test; blended effects deferred while marks are live), `native_render.c` and `.h` (the modulate-2× blend and the atlas calls), `legacy_render.inc` (the same blend), `CMakeLists.txt` (C++17 enabled; the new test), the two settings templates' comments, and in the shared root `tools/build` (the i686 compatibility build now also passes `tools/cxx32`, which C++ in this game needs). `shared/mark_patterns.hpp` and `shared/weapon_cooling.hpp` were moved from `gp2/native/mission/` with `git mv` and are byte-identical; the sequel's copies are now links too. `shared/marks-golden.txt` is a copy of the sequel's reference masks; it holds only synthetic output and was regenerated byte for byte from the sequel's script.

**Deviations from the brief, and why.**
- Static and moving faces: the brief's assumption that faces outside shape brackets are the static city held only for the ground. Buildings are drawn in brackets too. A bracket is now moving when its model's owner has a class of its own (not the plain world object `4FF554`), and a weapon effect's faces are skipped. A moving face within 64 units of the static surface does not refuse a hit.
- Precision: the sequel's 1 % map test became 10 % with least-squares maps and a whole-period slack, because faces come back from whole pixels and 16-unit depth steps.
- Dissolve and cooling are baked into the atlas on the CPU with a one-texel neutral ring, not a per-mark alpha test; soot is a surface decal with a manual slope bias, embers additive after the aftermath.
- The "stand on the surface" fix was not ported, although hits are 140 to 400 units in front of their surface (over the brief's 100): the surface is known a frame late here, so the move would shift effects already started and change the finished cannon and laser pictures. Recorded as an open decision. *(Decided and done later on 16 December 2026, [above](#surface-stand-20261216).)*

**Build and disc.** Kit `gp1/.local/marks-20261216/`, offline build environment, working tree on `beta-3` over `39bf57b`. x86-64 `players/marks-64/gpolice-native` `83240e5f1bf4b9baa9d680c54a34cbad664a160aba25e1e37ad768ca5d352805`; i686 `players/marks-32/gpolice-native` `18a9ece01bb631832ac483d2d5db1146de7d21207c6566429928fafb34dc2c9f`. Compared with the installed LASER players through their kit copies (`3a54f283…`, `a90a5fc5…`). English PC OEM disc, v1.19.2. Every flight: Mission 1, a private home, settings file and saves, silent audio, offscreen 1920 × 1080, fixed 7 ms step, `GP_WEAPON_FX_TRACE` 1 or 2.

**Checks and results.**
- CTest: 139 of 147 on x86-64 and i686, the usual eight failing; `surface-marks` 1,184 of 1,184 with the nine reference masks byte for byte.
- Original against installed: six routes on x86-64, largest step 1 (2, 23, 2, 38, 49 and 1 pixels); the final player again on two routes (16, 67); i686 one route (17). All step 1, as flights of one player differ.
- Low and Medium on six routes and the legacy renderer on two: every capture, no error line, marks laid as the [validation](WEAPON-EFFECTS.md#validation-marks) lists. Sheets in the kit's `sheets/`.
- The sequel unchanged by the move: `woj-native-mission` and `woj-surface-marks-check` built before and after in `gp2/.local/shared-20261216/build` (same path, clean rebuild) are byte-identical (`c1cdc4f8…`, `e6dbf5c3…`), and `woj-surface-marks-check --golden` passes 56 of 56 with the old file and with `../shared/marks-golden.txt`.
- Hit-to-surface distance (`[marks-depth]`): cannon on a wall 344 to 404 units, on the pad 143 to 192, laser on a wall 166 to 192, bombs 196 to 214.

**Not done.** Frame time, the OpenGL 3.0 ceiling, a real graphics driver, a comparison video, play by the user.

**How the change meets the optimisation and graphics-feature rule.** Original is unchanged within the step-1 bound on both architectures; the marks are new pictures drawn by one path on every renderer, the legacy one included; nothing is greyed out because nothing needs a feature a system may lack.

<a id="laser-effects-20261216"></a>
## 16 December 2026 · Effects for the LASER

**Request.** After the bombs were installed mimic asked what of the remaining effects could still be remastered, and how to use the two models: "dont design anything from scratch with opus, once fable allowance is nearly exhausted, finish or pause design steps with a clean handoff to opus to do remaining implementation work, and stop implementing new designs". The remaining rows were probed and ordered ([above in this record](#remaining-rows-20261216)), LASER first. Its design was made and every value decided on the first model; the second built it, ran the complete check round, measured the frame time, made the comparison video and wrote these documents, changing no value. No commit and no install without being told.

**Result.** At **Low** a laser bolt is the bolt mesh in the engine glow's red-gold, with a soft red glow round its head, a short afterimage behind it (a hot gold line in a soft red band, the stretch it flew in the last 50 ms) and a flare at the gun as it leaves. Its hit is the haze as a dome in the haze texture's own colours, the cannon's gold spike with a pop in the laser's colours, fourteen sparks, and a scar on the surface that heats from dull red to gold while the stream stays on it, drips once hot, and cools for 3.4 s after the last hit, 1.8 s longer than the engine's haze. At **Medium** the bolt, the hit and the scar also light what is around them. **Original** is unchanged. No setting, key, menu row or mesh was added. **Built for both architectures and checked; not play-tested.** [Guide](WEAPON-EFFECTS.md#laser)

**What was changed** (all in the working tree on `beta-3` over `dd69203`):

* **Catalogue.** [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) and the generated [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d): 1,503 entries (1,401 before), with the new kind `LASER` (102 entries): variant 0 the bolt `GpNewLaser`, variant 1 the hit haze `GpHazemag`.
* **Module.** [weapon_fx.c](../src/render/weapon_fx.c), 3,055 lines (2,605 before): the 57 `LASER_*` constants under a comment that states the design; the `laser` record (`fx.lasers[64]`); the palette `PALETTE_LASER` built by `own_palette()` from ten stops measured from the haze texture, with its gamma copy; the particle kind `P_GLINT` (the gun flare) and the scar (`P_HOTSPOT` with `soft` 3); the functions `laser_threads()` (the afterimage), `bolt_close()` (the `BOLT` case's close-range arithmetic, moved), `laser_track()`, `spawn_muzzle()` and `spawn_laser_hit()`; and the `LASER` and `SPIKE` cases of `replace()`, the thrown-bit rule, the pop drawn after the main draw, and the scar, glint and soft-tail branches of `aftermath()`.
* **Tests.** [tests/weapon_fx.c](../tests/weapon_fx.c), 1,172 lines (1,041 before): a laser block ([testing guide](TESTING.md#weapon-fx-laser)).
* **No new asset.** [weapon_fx_assets.h](../src/render/weapon_fx_assets.h) and the `.blend` are unchanged.
* **Documents.** The guide (the LASER, its targets and results, validation, performance, video, the rule, limits, history; the catalogue, the remaining rows and the next work with dated notes), [TESTING.md](TESTING.md#weapon-fx-laser), the [index](README.md), the [player guide](../README.md) and the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-7322db77ba7d). [DEBUG-TOOLS.md](DEBUG-TOOLS.md) needed no change: the weapons editor arms the laser as any other row.

**Decisions** (the design's, recorded in its private note, `notes/LASER.md` in the kit; none was changed here):

* **Recognition.** The bolt and the haze are drawn by the laser only, so they are a kind of their own. The spike and the bits are shared with the cannon and the Firestreak and are the laser's only beside its haze (within 1,500 units, in the same or the previous frame); the cannon's spike variant has no haze and is left alone.
* **No new mesh.** The bolt is the existing bolt mesh in the bolt texture's own red-gold; the hit is the existing dome and spike, the dome and pop in a palette of the haze texture's own colours.
* **The afterimage never joins bolts into a beam**, and the gun flare has no sparks, which read as stray red scratches from the nose camera.
* **The scar is the hit's life after the original's**: the engine's haze lasts 1.6 s and the scar 3.4 s after the last hit, heating as a stream stays on one place.
* **No ripple.** A ring along the surface was tried; its rings were hard thin circles at every distance.
* **Two targets accepted under their bands**: the flight from behind 1.31 and 1.34 against 1.5 to 2.0 (that picture is the bolt beside the craft, held back by the close-range rules; a stronger head glow reached 1.40 from behind and 2.24 from ahead, over the 2.2 limit), and the hits at a distance 1.02 and 1.08 against 1.2 to 1.4 (the engine's own haze is large and saturated, and the one thing that reached 1.25 was the ripple). **Accepted by the designer; not yet judged by the user.**
* **A scar stays where its first hit landed**; a conditional rule for a haze that moves with its target is written in the note, to be applied only if a flight shows one.

**Builds.** The project's offline build environment through the private kit `gp1/.local/weapon-fx-20261213/` (`./laser_final.sh build`, `build32`), from `weapon_fx.c` SHA-256 `8a7077e02b6b6b3408b33c3b9f8c88be9f37cef925a19f3cfd0a03fcca05937f` and `tests/weapon_fx.c` `28031a0f2a4921927e799a4dd3e4bd99ab84676a5cea4d4cf747bba5bb40efb6`:

  * x86-64 `players/laser-64` `3a54f283af287b203f2a627171c50669c1bb9065389a9b8e13262448ed8c3f04`, every target, into the folder of an earlier cycle: no error, no warning;
  * i686 `players/laser-32` `a90a5fc57e73ffb61608dfbd2f7cea50f8d7a1ca34040986b81d5c5181ca2c2b`, a full build into a new folder: no error and **2 warnings** in unchanged third-party code (`win32hle/module.c:68`, `win32hle/storage.c:194` and `:254`); then every CTest target into the same folder, **5 more** in unchanged third-party and test files (`win32hle/hle_path_selftest.c:92` and `:33`, `gp1/tests/save_overlay.c:34` three times), with the player's bytes unchanged. None in `gp1/src/` or `gp1/tests/weapon_fx.c`. **Correction:** the bombs' entry below says "no error and no warning"; their builds were incremental into existing folders that never recompiled those files, so that statement held for those builds and not for a full build of the tree.
  * The tuning player of the design, `players/laser-tune-64` `ce3198d0…`, is the same code with its values read from the environment and the ripple at level 0; the first plain build, `5d0192ae…`, was replaced by the final one in the same folder.
  * The installed players for comparison are `players/final-64` `db89f990…` and `final-32` `c6fe9c6f…`, the same bytes as `build/gpolice-native` and `build32/gpolice-native`.

**Tests.** CTest, 146 tests (`./laser_ctest.sh lzfin`): 138 pass on x86-64 and on i686, and the same eight fail on both as in the bombs' round. `weapon-fx` passes on both. **Generated files**, from `gp1` with a private home, each with return code 0: `catalog_weapon_fx.py --check` (1,503 entries, 102 `LASER`), `fit_weapon_fx.py --check` (0.02, 0.07, 0.10 as before), `preview_weapon_fx.py --details` (40 of 255 as before), and the Blender 5.2.3 bake's `--check` (matches; no mesh added).

**Flights.** The English PC OEM release, v1.19.2; the flight tool [bench_shadows.py](../scripts/bench_shadows.py) through the kit's `fly_bomb.sh`; a fixed 7 ms step, a private home, settings file and saves, silent audio, an offscreen 1920 × 1080 surface with every option at its maximum; Mission 1, the weapons editor on a key of the flight's own (`[DebugKey] Weapons = 48`). Input sequence (`mkbomb.py NAME 11 VIEW 0 0 1200 GAPS [options]`): start Mission 1; choose the view with Change_View (four taps from behind, three the external camera, one the nose camera); open the weapons editor, Down eleven times from MIS-IR to LASER, Right eight times; close it; one tap of Weapon_Select_Up; wait 5 s on the pad (or fly forward and brake for the wall routes); hold Fire 1.2 s; 36 captures 119 ms apart from the press of Fire. Routes `laser-b2`, `-a2`, `-n2`, `-wb2`, `-x4`, `-x6` and their no-fire twins ([what each flies](WEAPON-EFFECTS.md#validation-laser)).

* **The design note's items** (`./laser_final.sh fly measure same sheets`): 24 flights, all in their scene, 38 captures, no error line. Every light figure within 0.08 of the design's except one: `laser-a2` passing the camera at Medium, 1.64 against 1.85. Four more flights (`./laser_a2med.sh`) showed the same code gives either: the final player 1.64 three times, the tuning player 1.85 once and 1.64 once; Low 1.59 every time. Counter lines exactly as the design required: `laser-b2` at Medium `replaced=6086 particles=202 ribbons=4856 lights=775`, at Low the same with no light.
* **The round** (`./laser_round.sh`, `./laser_report.sh`): 63 flights, none with an error line, all in their scene (the three without anti-aliasing flagged for their edges, as before). Original against the installed players' Original, largest step 1: x86-64 `laser-b2` 59 pixels, `-a2` 110, `-n2` 3, `-wb2` 35, `-x4` 1, `-x6` 10 in 38 captures; i686 69, 75 and 1. Counters the same on x86-64, i686 and the 3.0 ceiling; legacy `laser-b2` the same, `laser-x6` 6,074 effects against 6,057 (the engine draws a different set at 640 × 480). The legacy renderer runs a saved Medium as Low and logs why.
* **Light by phase** ([table](WEAPON-EFFECTS.md#laser-targets)): from behind, flight 1.31 and 1.34, hits 1.02 and 1.08; from ahead 1.84 to 2.16, all under 2.2; close in front 0.92 to 1.26 with 0.83 to 1.16 of the full-white area; the wall right in front after the stream 3.44 and 3.67. i686 within 0.01 except `laser-a2` passing (1.79 and 1.91).
* **The nine finished weapons beside the installed build** (`./laser_same.sh new` and `ctl`, thirteen pairs each way): the same draws by kind and the same counters in every pair; twelve pairs within the control. On `mis-all-far` at Medium one pixel (capture `m3-01`, (923, 497)) differs by 3 on its blue channel, where three control pairs reach 2 ([table](WEAPON-EFFECTS.md#validation-laser)). Not investigated further.
* **A hit on a moving target:** no haze moved on any Original flight with the level-2 trace, and three routes meant to sweep the stream (`lz-mv1` to `lz-mv3`) struck one building: the craft does not turn on the pad and the charge ran out after about 1.2 s. The design's conditional rule for it was neither needed nor ruled out.
* **Stills:** the eleven sheets of the final flights against the designer's, the close-ups enlarged and brightened: the same things, placement apart; no hard ring, flat spark, cut glow or white-out beyond the original's.

**Frame time** (1920 × 1080, every option at maximum, fixed 7 ms step, no frame limit, no captures, no trace; the load checked first and nothing else run; route `laser-time.txt` from the kit's `mklasertime.py`: from behind on the pad, 2.5 s idle, then three 12-bolt streams with 5.4 s after each, checked with a traced twin that drew 36 bolts and 36 hazes; the final player `3a54f283…` and the installed player `db89f990…` flown alternately in one sitting, four flights with each level for each, 24 flights, all ended normally; `time_laser_all.sh`, then `timing_laser.py tlzfin` and `tlzinst`, results in `timing-laser-final.txt` and `timing-laser-installed.txt`). While the stream is in the air: Original 7.41 ms (135 frames a second), Low +0.36 ms (4.9 %), Medium +0.28 ms (3.7 %); the installed player +0.17 and +0.13 ms over its own Original of 7.30 ms. Over stream and aftermath: +0.18 and +0.09 ms against +0.06 and −0.01 ms. Idle −0.00 to +0.11 ms (installed −0.12 to −0.01 ms). Single flights in the stream: Low 7.63 to 7.92 ms, Medium 7.65 to 7.76 ms; installed 7.33 to 7.55 and 7.32 to 7.60 ms. **One laser stream costs about 0.15 to 0.2 ms a frame more than the installed build**, at the edge of the scatter of about 0.1 ms. [Tables](WEAPON-EFFECTS.md#performance-laser)

**Comparison video.** `gp1/.local/weapon-fx-20261213/video/effects-comparison-laser.mp4`, private, with a copy kept outside the repository, made at the install: 1920 × 1080, 30 frames a second, 1,356 frames, 45.2 s, 46,306,807 bytes, H.264, no sound. Four chapters at 0.9× speed, from behind, seen from ahead, from the nose and a wall in front, each as the game draws it and then the effects alone; ORIGINAL on the left, Medium on the right as RECOMMISSIONED. Twelve passes of 208 captures 30 game ms apart, all with no error line: no-fire and Original on the installed x86-64 player `db89f990…`, Medium on the final LASER player `3a54f283…` (`video/mkroutes_laser.sh`, `fly_all_laser.sh idle original medium`, `video_laser.py build`). Medium divided by Original over each chapter: 1.03, 1.61, 0.99 and 1.09 (`video/light-laser.txt`). Stills from the finished file were looked at (`sheets/video-laser/`): plainest from ahead, where the bolts are smaller glows on a thin gold line in a soft halo instead of large soft blobs; at every view a red scar stays some three seconds after the original's haze has gone; at the wall the thrown stars are larger and flatter than the original's sparkles. **Nobody has watched it through.** [What it shows](WEAPON-EFFECTS.md#video-laser)

**Optimisation and graphics-feature rule.** Original's pictures are unchanged (largest step 1 against the installed players on six routes on x86-64 and three on i686). Everything new at Low is the one CPU-shaded additive path every renderer has, flown on the full renderer, at an OpenGL 3.0 ceiling and on the legacy renderer at its default tier and at a 1.4 ceiling, with the same effects replaced on each. The light of a bolt, a hit and a scar belongs to Medium, which is greyed out on the legacy renderer as before; a saved Medium runs there as Low and logs why. No shader, texture, mesh, setting, key or greyed-out choice was added; the new palette is a CPU table like the others. The close-range rules depend only on size and nearness on the screen. Nothing was rewritten for speed. The nine finished weapons differ from the installed build by what two of its flights differ by, apart from one pixel at three steps on one route, which is over the rule's one-step bound by two steps on one channel, found and recorded, not explained. [Guide](WEAPON-EFFECTS.md#optimisation-rule)

**Not checked, and limits.** No play test, and nothing seen in motion beyond the video's frames. A laser hitting a moving craft (so the design's conditional rule is untested), a laser fired by another craft, hits on the ground, at a grazing angle or seen from above, bolts flown to full range; any mission but the first; the cockpit; Gamma Correction levels other than the default and resolutions other than 1920 × 1080; the legacy and 3.0-ceiling stills by eye; why `laser-a2` at Medium has two states; the frame time on i686, on the legacy renderer and on any other machine; real old hardware. Two light figures are under their targets and accepted by the designer only. [All limits](WEAPON-EFFECTS.md#limits)

<a id="bomb-effects-20261216"></a>
## 16 December 2026 · Effects for what falls: BOMBLETS, BMB-1000 and BMB-500; FOAM

**Request.** On 15 December 2026 mimic asked for the effects of the next four weapons in the weapons editor's order, BOMBLETS, FOAM, BMB-1000 and BMB-500, in the pattern of the six finished ones, each finished before the next, and for the result to be striking at the first attempt: twice before, the first version had been "a subtle enhancement" and had to be made stronger afterwards. The brief asked that the whole life of each effect be treated as the job (release, fall or flight, impact, aftermath), set a target for the light of each phase against the original, to be reported for each weapon, phase and view, and asked that what looks wrong close to the camera be repaired instead of listed as a limit. It kept the rules of the earlier work: the engine decides when, where, how large and how long; the original's colours; nothing that reads as another game's effect; Original stays exactly the original; FOAM is not a fire effect and was to be looked at first for what the game means it to be. Then one comparison video in the style of the last. No commit and no install without being told.

**Result.** Three of the four are built at the existing levels, with no setting, key, menu row, mesh or palette added. **Original** is unchanged and was compared by pixels with the installed players. At **Low** a bomblet falls with a small burning fuse and bursts into a blue-grey dome with sparks, embers, a ripple along the ground, an amber glow on the street and small flames left burning; a bomb is a round light in its glow's own colour that beats faster as it falls, with a thread and sparks behind it, and its blast throws debris, leaves a scorch and embers that rain back, and a star of small fires along the lines the engine's own fire ran. At **Medium** the falling light and the scorch also light what is around them and carry the glare. Eight rules hold the nose view to the original's light and keep hard shapes out of it. **FOAM has no effect, because the game has none to replace:** it is a name and two sounds without a projectile, no mission issues it, and firing it after arming it with the weapons editor ends the game with a segmentation fault ([what was found](WEAPON-EFFECTS.md#foam)). [Guide](WEAPON-EFFECTS.md#bombs)

**What was changed.**

* **Catalogue.** [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) and the generated [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d): 1,401 entries (1,350 before), with the new kind `BOMBLET` for the bomblet's body `GpBmbClstr`, which is followed and never replaced.
* **Module.** [weapon_fx.c](../src/render/weapon_fx.c), 2,605 lines (1,749 before): the record of something that falls (`fall()`, `falls[]`, `fall_point()`, `spawn_eject()`), the bomblet's fuse (`bomblet_after()`), burst (`bomb_near()`, `spawn_bomblet()`, `spawn_bomblet_glow()`, `bomblet_weight()`) and ripple, the bomb's light (`bomb_kind()`, `bomb_beat()`), the blast (`blast_seen()`, `blast_near()`, `spawn_bomb()`, `blast_adopt()`, `blast_fire()`, `bombs[]`), the particle kind `P_FLAME` and the light a hot spot casts, the rules for the close view (`near_keep()`, `thin()`, `puff_weight()`, `ring_weight()`, the shell rule in `emit()`, the glow that lies on the surface), a fourteenth by-kind counter, and a particle pool of 512 (384 before).
* **No new asset.** Everything is drawn from the existing meshes and palettes (`mote` and `shock` among them, and the fire colours) and from particles. [weapon_fx_assets.h](../src/render/weapon_fx_assets.h) and [weapon-fx.blend](../assets/effects/weapon-fx.blend) are unchanged.
* **Tests.** [tests/weapon_fx.c](../tests/weapon_fx.c), 1,041 lines (804 before): the cases listed in the [testing guide](TESTING.md#weapon-fx-bombs), and four new measures in its stand-in renderer.
* **Flight tool.** [bench_shadows.py](../scripts/bench_shadows.py) accepts option names with underscores in `--ini SECTION.KEY=VALUE` (`Keyboard.Hover_Down=KEY_X`); nothing else in it changed.
* **Documents.** The guide (new sections for what falls, the close view, FOAM, the targets and results, the video, performance and validation; earlier passages that this work overtakes are kept and labelled with the date), [TESTING.md](TESTING.md#weapon-fx-bombs), [DEBUG-TOOLS.md](DEBUG-TOOLS.md) (arming the bombs; do not fire FOAM), the [index](README.md), the [player guide](../README.md) and the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01).

**Decisions and findings on the way.**

* **FOAM first.** Before anything was made brighter the row was armed and fired in every campaign mission. No mission issues it, the data holds its short name and two sounds and nothing else, and firing it faults in the engine routine that places a projectile's model, called with none. A search of what is written about the game found no foam weapon. It is a leftover, so nothing was drawn for it and nothing invented. The fault is the original's and was not guarded ([detail](WEAPON-EFFECTS.md#foam)).
* **The engine draws a bomb as it draws a missile's engine**, with the IR missile's glow or the Firestreak's under a missile's body. The installed version therefore gave a bomb a jet, a plume and a missile's travelling light. A bomb is told apart by its glow's scale (128 and 212; no missile's is either) and drawn as the round light the original shows.
* **The beat is the bomb's own life.** A first idea, a star glint crossing the glow, read as another game's effect and was taken out before anything was measured. The glow now sinks and comes back, faster the longer it falls, and is never brighter than the original's; what is added is a halo in the glow's colour.
* **A bomblet's burst haze is the Starburst's shape**, so a bomblet's burst is known by a bomblet having just fallen there. The original lays that haze flat on the surface, and on Mission 1's landing pad and on flat roofs it is sorted behind the surface and does not show; the routes therefore drop bomblets on the street, and one route keeps the pad.
* **A bomb's blast begins with the same haze as a missile's explosion.** How fast the haze shrinks tells them apart 40 ms after it appears (1.375 of scale a millisecond for a missile, 1.0 and 0.733 for the bombs). The twelve or more fireballs of a blast are then marked as its parts: the installed version gave each its own embers and afterglow, which lay over one another as an orange patch.
* **Where the original shows least became the aftermath:** its fire runs out along the ground and a second later nothing marks the place. Each fireball that runs along the surface now leaves small fires behind it, so the burning star stands where the engine's own fire ran, and differs from drop to drop as the engine's fire does.
* **The bomblets' glow took three forms.** A glow for every burst spot added up to one yellow-white disc that outshone the burst; a disc facing the viewer was cut by the street in a straight line; the final one is a single amber disc for the cluster that lies on the street and comes up as the blue haze fades.
* **Eight rules for the nose view, three of them found late.** From the nose camera a bomb is released under the lens and its blast fills the picture. The first five rules came out of the first flights. Three more were found only in stills of builds that had passed every test and flight: sparks as flat kites, a blast's shock rings as hard white bands, and the blast's glow cut by the street in a straight line. Each cost a new build and a complete round of checks, and each now has a test case. The light figures showed none of them; only the stills did, the last one only at full size ([the rules](WEAPON-EFFECTS.md#bomb-close)).
* **The cut glow took two builds.** The fifth build laid the blast's own glow on the street and passed its round. Its nose-view stills, enlarged to twice their size and brightened, still showed a fainter straight edge at the same place. A throwaway build that drew each kind of glow in its own colour showed whose it was: a blast is known 40 ms after its haze appears, and a fireball the engine draws in that time starts a missile-style explosion of its own, with a glow that faces the viewer. The sixth build hands that glow to the blast when the blast becomes known.
* **The larger particle pool changes the earlier weapons' pictures by one step.** With every draw record and counter the same as the installed build's, one missile's impact glow still differed by one 8-bit step in 250 to 570 pixels of a capture. A probe build with the pool at 384 and everything else final brought that to the level two flights of one build differ by. The pool is a ring, so its size changes which slot a new particle takes, and with it the order in which overlapping additive glows are added and rounded. 512 was kept: a 1000 kg bomb's blast alone starts about 150 particles ([figures](WEAPON-EFFECTS.md#validation-bombs)).
* **Two flights of one build are not the same pictures.** Model addresses, which seed sparks and flicker, come out in two or three sets on one route, and a flight now and then starts in another scene altogether. The comparison scripts were made to detect both and to fly a pair again until the addresses agree ([testing guide](TESTING.md#weapon-fx-bombs)).
* **The disk filled on 15 December** with unpacked captures (about 110 GB in the kit). Captures are now packed without loss as each flight lands, and the scripts refuse to fly with under 6 GB free.
* **What the route language could not do** is listed in the [testing guide](TESTING.md#weapon-fx-bombs): no key name with a space (Hover Down was bound to X), 512 steps a route, and a mission chooser key of the flight's own.

**Builds.** The project's offline build environment, every target, no error and no warning (`./build.sh 64 players/final-64 all`, `./build.sh 32 players/final-32 all` in the private kit `gp1/.local/weapon-fx-20261213/`). *(16 December 2026, the LASER's round: those were incremental builds into existing folders. A full i686 build of the same tree prints 2 warnings in unchanged third-party code, and 5 more with every CTest target, none in this work's files ([LASER](#laser-effects-20261216)).)* Six pairs were meant to be final:

  * the first and the second, not kept: the stills of the first showed a falling bomb's sparks as flat kites under the nose camera, and the figures of the second showed bomblet bursts that added too little at a distance;
  * the third, `05ee0a6406f0…` and `739530fb8269…`, which passed a complete round of checks and whose stills then showed a blast's shock rings as hard white bands from the nose camera;
  * the fourth, `e6c35cef8a74a2d20c341e70963c6a4c367ab5e633d01bcc38e1dab5e9882205` and `2d8647211f580af189ecf347bd3ffa6ce2603a961e3b510c21b5477cd164fe53`, which passed the round again and whose stills at full size showed the blast's glow cut by the street in a straight line;
  * the fifth, `9e2d7f1928664e02b8430f64b9cc24da373f13cf59e9d0bdc01a2954bd44e323` and `94ea433d3013af939449e9e44cf91be74e7aa22877c0014782d8bf1d7d95c94e`, which passed the round a third time and whose stills, enlarged and brightened, still showed a fainter straight edge from the first fireball's glow;
  * **the final**, `players/final-64` `db89f990a1e9602d32726c08298506913aa56d6b9fe7c8071beed493621d36f8` and `players/final-32` `c6fe9c6f64fc2f73e2ce17714126bcd8dc443cc8da7fd2891a2013588ca97332`, from `weapon_fx.c` of 2,605 lines and `tests/weapon_fx.c` of 1,041. It differs from the fifth in `blast_adopt()` and its test case.

  The installed players for comparison are `players/new-64` `ae23a209…` and `new-32` `8378be6d…`, the same bytes as `build/gpolice-native` and `build32/gpolice-native`.

**Tests.** CTest, 146 tests: 138 pass on x86-64 and on i686; the same eight fail on both for want of optional packs or a display in the build environment, as before this work. `weapon-fx` passes on both ([what it gained](TESTING.md#weapon-fx-bombs)). Each of the two glow cases was shown to tell the rule from its absence with a throwaway build: 0.957 with the blast's glow on the surface and 0.016 without; 71 square pixels with the first fireball's glow handed over and 34,917 without.

**Generated files**, run from `gp1` on the final tree with a private home, each ending with return code 0: `python3 -B scripts/catalog_weapon_fx.py --check` (1,401 entries, 51 of them the new kind `BOMBLET`); `python3 -B scripts/fit_weapon_fx.py --check` (largest differences 0.02, 0.07 and 0.10, as before); `python3 -B scripts/preview_weapon_fx.py --details` (largest difference between neighbouring detail versions 40 of 255, as before); and the Blender 5.2.3 bake `blender --background --python scripts/weapon_fx_blender.py -- --check` (“weapon_fx_assets.h matches the .blend”).

**Flights.** The disc is the English PC OEM release, v1.19.2, as in the earlier work. Every flight used the flight tool [bench_shadows.py](../scripts/bench_shadows.py) through the kit's `fly_bomb.sh`, with a fixed 7 ms game step, a private home, settings file and saves, silent audio, an offscreen 1920 × 1080 surface with every option at its maximum and a capture every 100 ms; the legacy renderer flew at 640 × 480 on a private virtual display with software OpenGL. All in Mission 1. The private settings give the weapons editor a key of the flight's own (`[DebugKey] Weapons = 48`) and bind Hover_Down to X. The input sequences are the routes the kit's `mkbomb.py` writes: start Mission 1, choose the view (from behind, the external camera, or the nose camera), open the weapons editor and add the weapon (from MIS-IR, Down five times for BOMBLETS, seven for BMB-1000, eight for BMB-500, then Right for the rounds), fly off the pad over the street, stop, sink to the drop height, pitch down, select the weapon and hold Fire (0.2 s for one 1000 kg bomb, 1.2 s for four 500 kg bombs, 0.4 s for a stream of bomblets), with 80 or 42 captures from the release on ([routes and captures](WEAPON-EFFECTS.md#validation-bombs)). `final_bomb.sh` flies the 63 check flights of a build and `bash report_bomb.sh` reads them into `report-bomb.txt`.

The round was flown in full on the third, the fourth, the fifth and the sixth build. The sixth build's results:

* **All 63 flights landed, none with an error line,** each on the player it was meant to fly (the result files carry `db89f990…` and `c6fe9c6f…`), and every one started in its scene. The three flights without anti-aliasing are flagged by the scene check for about 116,000 pixels of edges against an anti-aliased reference; their scenes are the same.
* **Original against the installed players' Original**, differing pixels with a largest step of 1 on every route: 1000 kg bomb 66, 43 and 56 in 80 captures (from behind, external camera, nose camera); 500 kg bombs 109, 23 and 35; bomblets 9, 16 and 1 in 42 captures; on the pad 118. On i686, the three external-camera routes: 35, 32 and 23.
* **Light by phase** is in the [guide's table](WEAPON-EFFECTS.md#bomb-targets), made by `table_bomb.py` from the report. In short, at Low and Medium against Original: a falling bomb 1.51 to 1.87 times from behind and from the external camera; a 500 kg blast at a distance 1.17 to 1.18 and 1.23 to 1.26; a 1000 kg blast 1.01; bomblet bursts from the external camera 1.33 and 1.41, from behind 1.08 and 1.16; from the nose camera a 1000 kg blast 1.04 and 1.05 with 0.96 and 1.04 of the full-white area, a 500 kg blast 1.10 and 1.16 with 0.81 and 0.90; bomblets bursting 10 m below the craft, as one group over 1.7 s, 1.25 and 1.30 with 1.08 and 1.13 of the full-white area. i686 is within 0.01 of x86-64 in every phase.
* **Counters**, the same on x86-64 and i686 and with and without the OpenGL 3.0 ceiling: 1000 kg bomb from behind 4,011 effects replaced, 5,527 lengths of thread and at Medium 1,103 lights; 500 kg bombs from behind 8,093, 10,985 and 2,217; from the external camera 4,022, 5,304 and 1,147, and 8,049, 14,242 and 2,494. Particles differ by a few between flights (147 to 152 for the 1000 kg bomb, 415 to 425 for the 500 kg bombs). At the 3.0 ceiling the cast light is set up with `samples=4`, and with `samples=0` when anti-aliasing is off; the flight tool prints `FAILED` for those nine flights because it expects the stencil shadow backend, as in the earlier work, and the game ended normally.
* **Legacy renderer:** twelve flights (Original, Low and Medium at the default tier, Low at `OpenGLVersion = 1.4`, three routes from behind), all with return code 0 and every capture. 1000 kg bomb 4,013 effects, 146 particles, 5,527 lengths, the same at the 1.4 ceiling; 500 kg bombs 8,083, 417 and 10,976. Medium logs “Effects = medium needs the full renderer; the legacy renderer runs low” in all three and has Low's counters.
* **The six earlier weapons beside the installed build** (`same_bomb.sh`; the control `same_ctl.sh`, the installed build flown twice, was flown once on 16 December and stands): all seven pairs drew the same shapes kind for kind with no error line; one pair needed a third flight before the engine's model addresses agreed. Differing pixels: IR missile 1,026 at Low (largest step 1) and 1,098 at Medium (1 at step 2); Rockets 501; Cannon, Rockets and IR missile together 616; the Firestreak's larger explosion 2,215; the three later missiles 6,867 at Low (17 at step 2) and 6,636 at Medium (15 at step 2 and one pixel at 3). The control gives 1,117, 2,383 and 3,291 on its three routes with 3 to 7 pixels at step 2. The three later missiles' route is the particle pool ([above](#bomb-effects-20261216), and the [guide](WEAPON-EFFECTS.md#validation-bombs)).
* **Stills** of the sixth build were looked at: every weapon from behind, from the external camera and close in front at four moments, Original, installed and this work in three columns (`sheets/final3-…`); both bombs' nose views at 0.8 of full size and enlarged and brightened where the straight edge had been (`sheets/final6-d5close-full.png`, `final6-d1close-full.png`, `final6-close-line.png`), with no straight edge left; the 3.0 ceiling (`final6-gl30.png`) and the legacy renderer (`final6-legacy.png`).

**Frame time** (1920 × 1080, every option at maximum, fixed 7 ms step, no frame limit, no captures, no trace, nothing else running; route `bomb-time.txt`; the sixth build's player and the installed player flown alternately in one sitting, four flights with each level for each, 24 flights, all ended normally; `time_bomb_all.sh`, then `timing_bomb.py tbfin` and `tbinst`). Original 3.50 ms a frame over the three weapons (286 frames a second). Low +0.44 ms (12.6 %), Medium +0.42 ms (12.0 %). The installed players, against their own Original of 3.46 ms: +0.33 ms (9.6 %) and +0.36 ms (10.4 %). By part at Low and Medium, this work against the installed players: BMB-500 +0.67 and +0.66 against +0.51 and +0.64 ms; BMB-1000 +0.34 and +0.24 against +0.24 and +0.17 ms; BOMBLETS +0.32 and +0.37 against +0.25 and +0.28 ms; idle −0.12 and −0.01 against −0.01 and +0.05 ms. Single flights of one player at one level differ by 0.1 to 0.2 ms over the three weapons, and the fifth build's sitting gave +0.42 and +0.38 ms against the installed players' +0.40 and +0.39 ms, so this work costs between nothing and 0.1 ms a frame more than the installed players and no closer figure can be given. The first pair of the fifth build's timing flights was disturbed by a measurement script started beside it and was flown again. [Tables](WEAPON-EFFECTS.md#performance-bombs)

**Comparison video.** `gp1/.local/weapon-fx-20261213/video/effects-comparison-bombs.mp4`, private: 1920 × 1080, 30 frames a second, 3,744 frames, 124.8 s, 198,031,420 bytes, H.264, no sound; a byte-identical copy is kept outside the repository, outside the repository. Nine chapters of 13.9 s, BOMBLETS, BMB-1000 and BMB-500 each from behind, from the external camera (labelled “seen from ahead”, as in the earlier videos) and close in front, each as the game draws it and then the effects alone; ORIGINAL on the left, Medium on the right as RECOMMISSIONED. FOAM has no chapter. Twenty-seven passes of 208 captures, all ended with return code 0 and no error line: the no-fire and Original passes on the installed x86-64 player `ae23a209…` (15 December), the Medium passes on the sixth build's player `db89f990…` (16 December). It was built first from the fifth build's Medium passes and built again from the sixth's. Medium divided by Original over each whole chapter's window: BOMBLETS 1.12, 1.54 and 1.27; BMB-1000 1.05, 1.10 and 1.16; BMB-500 1.31, 1.25 and 1.20 (`video/light-bomb.txt`). Stills from the finished file were looked at, 24 as drawn and the same 24 as effects alone (`sheets/video-bombs-final-drawn.png`, `-alone.png`); **nobody has watched it through.** [What it shows](WEAPON-EFFECTS.md#video-bombs)


**Optimisation and graphics-feature rule.** Original's pictures are unchanged (largest step 1 against the installed players on ten routes on x86-64 and three on i686). Everything new at Low is the one CPU-shaded additive path every renderer has, flown on the full renderer, at an OpenGL 3.0 ceiling and on the legacy renderer at its default tier and at a 1.4 ceiling, with the same effects replaced on each. The light a falling bomb and a scorch cast belongs to Medium, which is greyed out on the legacy renderer as before; a saved Medium runs there as Low and logs why. No shader, texture, mesh, palette, setting, key or greyed-out choice was added or changed, and the close-range rules depend only on how large or how near a thing is on the screen, never on the hardware. The changed pictures of these three weapons at Low and Medium are features that were asked for. Nothing was rewritten for speed. One change reaches the six earlier weapons' pictures, the particle pool of 512: one step of 255 on up to 567 pixels of a capture on one route, with 15 to 17 pixels of that route at two steps and one at three, found, traced to the pool with a probe build and recorded; everywhere else those weapons differ from the installed build by no more than two flights of the installed build differ. [Guide](WEAPON-EFFECTS.md#optimisation-rule)

**Not checked, and limits.** No play test; the checks watched nothing in motion, so the beat of a falling bomb, the embers' fall and the fires' flicker have only been seen as stills 100 ms apart and as video frames. Only Mission 1, the player's craft, its street and its landing pad, the outside views and the nose view; not the cockpit, not a target, not the missions that issue these weapons. The legacy renderer and the 3.0 ceiling were flown from behind only, i686 from the external camera only. The frame time was measured on x86-64 on one machine. A 1000 kg bomb's blast adds nothing to the original's light while the engine's white flash fills the view. A 500 kg bomb's blast at a distance is at 1.17 to 1.18 times at Low, just under the 1.2 that was asked for. Bomblets seen from behind burst under the camera and are held to 1.08 to 1.16. The rules that cure hard rings, flat shells and cut glows apply to the bombs only; a missile's still show them. FOAM still ends the game when armed with the weapons editor and fired. No real old hardware; the legacy pictures are from software OpenGL. [All limits](WEAPON-EFFECTS.md#limits)

**Cleanup.** While the work ran mimic asked: “once you're finished do another cleanup of my space to get rid of big files that we dont need anymore”. It was done in the private kit only, and nothing was removed that cannot be made again or was not superseded:

* 150 capture and flight folders of this work's own superseded builds were removed during the work (5.5 GB).
* Every capture set still stored as the game writes it, 311 folders with the earlier weapons' among them, was packed without loss by the kit's `pack.py` (each picture written as PNG, read back, compared, and only then its plain copy removed): 53 GB freed, no picture reported as different.
* The kept windows of the two missile videos were deflated in place the same way by `video/deflate_windows.py`: 46 windows, 29.4 GB to 6.9 GB, the twenty hard links between the two folders kept.
* Five superseded working builds of this work were removed from `players/` (`bomb-64`, `bomb-64b`, `bomb-64c`, `bomb-32`, `probe-64`; 1.8 GB).
* Kept: the six videos, the routes, scripts and logs, `players/final-64`, `final-32`, `new-64`, `new-32` and the earlier documented players, and this video's windows (`video/windows-bomb/`, 2.2 GB).

The kit went from 112 GB to 39 GB and the volume's free space from 14 GB to 86 GB. The earlier work's own scripts read `.ppm` files directly and need `capio.load` to read a packed set ([testing guide](TESTING.md#weapon-fx-bombs)).

**Found on the way, not this work's.** FOAM faults in the original engine when fired; the original's bomblet haze is hidden on the landing pad and on flat roofs; Mission 21 opens in the air under fire and destroys an idle craft in about twenty seconds, so the scan's route never got through it (see the addendum below; until later that day this read "did not start"); the installed version drew a bomb as a missile's jet, with 18 times the original's full-white area from the nose camera while a 1000 kg bomb fell; on the legacy renderer the original's haze and glow sprites are much dimmer than on the full renderer (the roadmap item of 13 December); scripted flights now and then start in another scene, and the engine's model addresses differ between flights of one build.

**Addendum, later on 16 December 2026: questions from mimic after the report.**

* **FOAM's sounds exported.** Asked to “export the audio from foam into a folder of the user's”. The kit's `foam_sounds.py` reads the prepared game data (the English PC OEM release, v1.19.2) with the readers of [audit_campaign.py](../scripts/audit_campaign.py) and writes the two records as they are stored: `WAV FOAMRLES` (resource 34, 10,604 bytes, 22,050 Hz, mono, 16 bits, 5,280 frames, 0.24 s, SHA-256 `9a50f7a0…`) and `WAV FOAMHITS` (resource 32, 41,730 bytes, 20,843 frames, 0.95 s, `b3e23a55…`), both in the effects table `RDA SFX`. The `VAG` entries 33 and 31 are 16-byte stubs. Copies, byte for byte, are kept outside the repository; the game data was not changed.
* **Mission 21 starts.** The record above said it did not start in three scripted attempts. The logs of those attempts show the chooser selecting it, the chapter's cutscene, `enter-mission` and the game view, and then a menu while the route still waited. Two new flights on the installed x86-64 player `ae23a209…` at Original, 1280 × 720, with a private home, settings file and saves and silent audio: `routes/m21-watch.txt` (the chooser, Mission 21, then one capture a second for 30 s and no other input) shows the craft in the air at 30 m in the cockpit view, the shield at 96 after two seconds, 30 after five and 5 after nine, and “MISSION FAILED” before the thirtieth; `routes/foam3-m21.txt` (the scan's route without its wait for a launch sequence) opens the weapons editor at once: Cannon 99, MIS-IR 20, MIS-HYP 40, MIS-FIRE 20, MIS-STAR 14, BEACON 1, LASER 99, WINGMEN 1, and FOAM 8 after eight were given, so Mission 21 issues none either. The craft was destroyed before the weapon selection reached FOAM, so FOAM was not fired there; no fault in that flight. **So no mission of the 35 issues FOAM, and it faults in the 34 where it was fired.**
* **A route must not wait at the main menu.** The first of those flights never reached the chooser: flown alone, the game left the main menu for the rolling demo during the route's 1.5 s wait before its first key. With 0.3 s the chooser opened. The scan had flown six at a time, slowly enough for the longer wait. The [testing guide](TESTING.md#weapon-fx-bombs) has the rule.
* The guide's [FOAM](WEAPON-EFFECTS.md#foam) section, the testing guide and the handoff were corrected, with the earlier wording kept as dated history. No source file changed; the players are the sixth build's as before.

<a id="remaining-rows-20261216"></a>
**The remaining rows probed (16 December 2026, after the install).** The user asked what of the remaining effects could still be remastered and how to divide the work between models. Fourteen flights on the installed x86-64 player `db89f990…`, Mission 1, 1280 × 720, level-4 trace, private home, settings file and saves, silent audio: `probe-beacon`, `-plasma`, `-laser`, `-epp`, `-wingmen`, `-dropbomb`, `-supplies` at Original (the row armed with eight rounds in the weapons editor, one tap of Weapon_Select_Up, Fire held 0.6 s, seven captures); `probe-plasma2` and `probe-plasma3` (Fire held 4 s and 2.5 s, because PLASMA fires on release); `probem-laser`, `-epp`, `-beacon` and `-plasma3` at Medium; `idle-probe-dropbomb` without Fire. All ended with return code 0, no error line and no fault. The findings and the order they give are in the guide ([the remaining rows](WEAPON-EFFECTS.md#remaining-rows)); the plan is in the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-7322db77ba7d). No source file changed.

<a id="missile-flight-20261215"></a>
## 15 December 2026 · Effects: missiles in flight

**Request.** With the three later missiles installed, mimic found them good, "but outside of the explosions its a subtle enhancement", and asked how the effects could be made more impressive without losing authenticity to the original aesthetic. The assessment answered that the gap is the stretch between launch and hit, and proposed five measures in order of gain (a light that travels with the missile, a trail that lingers, the launch, stronger shapes in flight, wider glare on the flame and bolt head) and two repairs (the bolt's filament when it passes the camera, and overlapping Starburst flashes close in front), the light and the trail also for the IR missile and the Rockets. On 15 December mimic asked to "proceed with all these refinements" and to "recreate the same video as before that again shows original vs new effects". The earlier constraints stand: the engine still decides when, where, how large and how long; the original colours; no commit and no install unless asked.

**Result.** All five measures and both repairs are built, at the existing levels: no setting, key or menu row changed. **Original** is unchanged and was compared by pixels with the installed players. At **Low** every missile leaves a thread along its path that lingers for 2.6 s, sheds sparks, throws a back-blast as its engine lights, has a wide halo around its flame and a flicker in it, and a bolt has an aura with a pulse and a hot head; a Starburst's submunition marks the lighting of its bolt with a small blue flash; the lens flare discs of a launch are drawn smooth; the Rockets' pink engine glow is a mesh. At **Medium** the flame and the bolt's head also drive the glare and the missile lights the walls and ground it passes, once the engine's own launch tint is over. The guide is [Remastered effects](WEAPON-EFFECTS.md#flight). The player's own settings file was not read or changed.

**What was changed.**

* **Catalogue.** [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) and the generated [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d): 1,350 entries (1,299 before); `MISSILE_GLOW` gained variant 3, `GpGlowmhy`, the Rockets' glow; and a second table of fingerprints for the four lens flare images `TEX lf1` to `lf4`, raw and under each Gamma Correction level, with `gp_weapon_fx_flare()` (`GP_WEAPON_FX_FLARE_ONLY` gives a file that needs only that).
* **Module.** [weapon_fx.c](../src/render/weapon_fx.c), 1,749 lines: `missile_track()` and `flight()` (a record per engine flame; the lingering trail's points and `trail()`; `spawn_shed()`, `spawn_backblast()`; the travelling light), the flame's flicker, the split flash, the filament's widening and the close-pass rule (`BOLT_NEAR`), `flare_draw()` with the flare images' ring colours and its kept circle tables, the crowd rule (`crowd()`, `crowd_weight()`, `hit_note()`, `hit_seen()`, `BURST_CLOSE`), and the counters `missiles` and `flares`. [weapon_fx.h](../src/render/weapon_fx.h): the two counters.
* **Renderer.** [native_render.h](../src/render/native_render.h) and [native_render.c](../src/render/native_render.c): a tag on a texture (`gp_render_texture_tag()`) and one hook for packets drawn with a tagged texture (`gp_render_tagged_draws()`), in the packet path both renderers share ([renderer guide](NATIVE-RENDERER.md#texture-tags)). [engine_texture.c](../src/render/engine_texture.c) tags the lens flare images at upload.
* **Assets.** [weapon_fx_model.py](../scripts/weapon_fx_model.py): the palette `glow_pink` (23 in all), the layers `halo` and `corona` of `missile_flame`, `halo` of `trail_glow` and `mote`, `aura` and `head` of `bolt`. Regenerated: [weapon_fx_assets.h](../src/render/weapon_fx_assets.h) (3,272,334 bytes; 16,229 vertices and 31,368 triangles over all detail versions, 10,554 and 20,326 in the near ones) and [weapon-fx.blend](../assets/effects/weapon-fx.blend).
* **Tests.** [tests/weapon_fx.c](../tests/weapon_fx.c) grew by the cases listed in the [testing guide](TESTING.md#weapon-fx-flight); five other tests gained a one-line stand-in for the texture tag call.
* **Documents.** The guide (new sections for the flight, the lens flare, the crowd rule and the travelling light; earlier passages that this work overtakes are kept and labelled with the date), [NATIVE-RENDERER.md](NATIVE-RENDERER.md), [TESTING.md](TESTING.md), [NATIVE-CONFIG.md](NATIVE-CONFIG.md), [GRAPHICS-MENU.md](GRAPHICS-MENU.md), the [index](README.md), the [player guide](../README.md), the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01) and the shared [checkpoint (reference)](HISTORICAL-REFERENCES.md#ref-3e9464396ca4).

**Decisions and findings on the way.**

* **The "launch discs" are the engine's lens flare.** The assessment called them large translucent discs around a missile leaving the rail and proposed a soft bloom in their place. Traced, they turned out to be four small images (`TEX lf1` to `lf4`) that the engine stretches over screen rectangles along a line through the screen whenever a bright glow is in view. They are sprites, not shapes, so the catalogue of shapes could not take them. They are now recognised by a fingerprint of their pixels and redrawn as smooth ring fans in the engine's own rectangle, tint and blend. The discs were kept rather than replaced by something else: where, how large and how bright they are is the engine's, and only the blocky edges of the magnified texels were the fault. The back-blast is separate: eight sparks from the launch puff.
* **The IR missile and the Firestreak appear before they light.** Their flame is drawn at scale 8 for 0.65 s and about a second, then at 132. The first build started the trail, the sparks and the light at the unlit appearance; `flight()` now waits for the flame to reach scale 16, and the light counts from the moment of lighting.
* **The engine's own launch tint was measured for the IR missile and the Rockets** (Original against a flight that does not fire, world pixels away from the effect, captures 100 ms apart): the Rockets tint the surroundings for about 0.6 s from the launch; the IR missile lights 0.65 to 0.7 s after the trigger and tints them by about −3, −10, −9 of 255 for about 0.8 s. The travelling light starts after that for each missile ([table](WEAPON-EFFECTS.md#travelling-light)).
* **The split flash was first far too large**: at the impact flash's own size and in white it filled the view with a star. It is now 0.2 of the bolt's scale, in the bolt's blue, at 0.8 of the light, for 260 ms.
* **The filament repair** widens and dims the filament only where its half-width on screen would exceed 1/360 of the screen's height; elsewhere the bolt is unchanged. **It needed a second step.** The first complete build (x86-64 `9ad5ff6d…`, i686 `0c280858…`) passed the whole matrix, and its video passes were flown; the stills of the chapter that shows a Starburst from ahead then showed a white flare in one corner on the single frame in which a submunition passes the camera (57,907 full-white pixels added in that 4K window against the original's 14,031), from the bolt's hot head and the split flash right in front of the lens. The other added layers and the split flash now fade from four times the filament's limit (`BOLT_NEAR`). Both players were rebuilt (the second build, x86-64 `9ede7772…`, i686 `6c7a0fce…`) and every check, flight and video pass was repeated on them.
* **The crowd rule took three forms.** Sharing light among flashes that stand together, first as a harmonic sum and then as 1/n, changed almost nothing on the route that bursts a Starburst on the pad close in front: the bursts arrive two to five at a time, and one flash with its dome already fills its part of the screen with white, because the meshes stand whole where the original's sprites are cut by the ground. Switching the flash, the dome and both off in turn showed that both carry it, and a quarter of each brought light and white area to the original's. The final rule keeps 0.35 of a Starburst's flash and dome while they are large on screen, on top of the 1/n share; a Starburst's flash is known by the blue bolt the engine drew there a frame before or by its dome, so a rocket's flash is untouched. The switches used for those trials are not in the source.
* **In-flight strength.** The aim was about one and a half times the original's light in flight, below the tracer's 2.2 to 2.3 times, with the added light in the missile's colour. The halo adds about 0.45 of its flame's glow by construction. Measured over whole pictures (below), the flights reach 1.4 to 1.6 times where the flames carry the picture, and less where the engine's own lens flare does. One view falls short of the original: the hypervelocity wake seen from behind, at 0.90 (0.83 in the installed version).
* **The travelling light was too weak at first** and was given a longer reach (20,000 units plus 60 for each unit of flame scale) and a strength of 1.3.
* **The sparks of a flight are not exactly repeatable.** Their irregularities are seeded from the address of the flame's model, and the engine does not always give a missile the same model slot in two runs of one route. Two flights therefore differ by a few sparks; the path, the trail and the timings repeat.
* **The detail measure rose.** `preview_weapon_fx.py --details` now gives a largest difference of 40 of 255 (26 before), at the bolt aura's change from the near to the middle version, on 1 % of lit pixels with a mean of 0.5.
* **The lens flare's cost was found by the frame-time comparison, and cut without changing a triangle.** Flown alternately with the installed player, the second build cost 0.52 ms a frame at Low while the three later missiles fire, against the installed version's 0.28 ms, and the Firestreak's part alone 0.73 against 0.21 ms. The Firestreak and the IR missile are the two with a lens flare in view as they fly away. Flown again with Graphics Setup's Lensflare off, the Firestreak's part differed by 0.17 ms between the two players instead of 0.56 ms. `flare_draw()` worked out about 3,600 sines and cosines for each disc and gave every triangle its own three vertices. It now keeps the unit circle in a table for each number of sides and shares a whole disc's vertices (520 for 832 triangles at 64 sides). The kit's `flare_same.sh` builds the test file with a second `main` that dumps every triangle the hook draws for 20,000 packets, against the source before and after: the two dumps are byte for byte the same on x86-64 and on i686 (11.2 million triangles, SHA-256 `e3b26478a583ec32…`). Both players were built a third time, and the tests, the generator checks, the whole flight matrix, the single routes and the timing were run again on them. The Firestreak's part fell to 0.53 ms and the IR missile's from 1.32 to 0.89 ms; about 0.2 ms a frame of lens flare is left, which is the discs' triangles themselves ([guide](WEAPON-EFFECTS.md#flare-cost)).
* **A counter line is not a total.** On the far route the new player's last counter line showed 3,008 bolts replaced where the installed version's showed 2,320, and the legacy renderer's 2,695. None of that was a difference in what is drawn: the line is a running total printed every so many effects (every 2,000 before this work, every 250 now), so a last line stops short of the flight's end. Counted from the draw trace, the engine draws the same 3,166 bolts for the installed and the new player on the full renderer, and 2,731 for both on the legacy renderer, where the engine itself draws fewer lengths of the hypervelocity wake at 640 × 480. The guide and the testing guide now say so, and the totals of earlier entries are last lines.

**Builds.** The project's offline build environment, every target, no error and no warning. Three complete builds, all kept in the private kit `gp1/.local/weapon-fx-20261213/` (`./build.sh 64 fx-64 all`, `./build.sh 32 fx-32 all`):

  * the first, `players/pre-close-64` `9ad5ff6d…` and `pre-close-32` `0c280858…`, before the close-pass rule;
  * the second, `players/second-64` `9ede77725b7827eb922dcc4fd9fdf5478a6adcc46a6c8e12f243fe30bfdaac25` and `second-32` `6c7a0fce7598f81367d4830c98b6e9617149c670389bfad31b6f7784497c0a90`, from which the video is made;
  * **the final**, `players/new-64` `ae23a209b35482d3c4e151df2a648558447e80befed018644c80cf26b0bee49e` and `players/new-32` `8378be6deba6f6047ce3e5fd9155a6803924e12c7a4a78d1bca100333bc2e439`, from `weapon_fx.c` of 1,749 lines and `tests/weapon_fx.c` of 804. It differs from the second in the lens flare's disc building only.

  The unchanged players for comparison are `players/head-64` `0ae9a397…` and `head-32` `527846fe…`, the same bytes as the installed `build/gpolice-native` and `build32/gpolice-native`.

**Tests.** CTest, 146 tests: 138 pass on x86-64 and on i686; the same eight fail on both for want of optional packs or a display in the build environment, as before this work. `weapon-fx` passes on both ([what it gained](TESTING.md#weapon-fx-flight)). The i686 run needs the 32-bit sysroot's library folders in `LD_LIBRARY_PATH`; without them 43 tests fail to load SDL (the kit's `ctest_mis2.sh` sets them).

**Generated files**, from `gp1` on the final tree, each with return code 0: `catalog_weapon_fx.py --check` (1,350 entries, the header current); the Blender 5.2.3 bake with `-- --check` (“weapon_fx_assets.h matches the .blend”; 3,272,334 bytes, 16,229 vertices, 31,368 triangles); `fit_weapon_fx.py --check` (0.02, 0.07, 0.10, as before); `preview_weapon_fx.py --details` (largest difference 40 of 255).

**Flights.** The English PC OEM release v1.19.2 from the prepared image `26102bf8…`, Mission 1, a fixed 7 ms game step, a private home, settings file and saves, silent audio, 1920 × 1080 offscreen, every option at maximum, `[DebugKey] Weapons = 48` and the weapons editor on key B where the later missiles are needed. All on the final players, after the same flights on the second build had given the same results; the kit's `matrix_mis2.sh` (50 flights), `final_mis2.sh` (10) and `control_mis2.sh` (3, on the unchanged players), read with `report_mis2.py`, `frames_mis2.py`, `caps_mis2.py` and `added_mis2.py`. Every flight ended with all its captures and no error line. [Full table](WEAPON-EFFECTS.md#validation-flight)

  * **Original against the unchanged player, x86-64**, seven routes: 150 differing pixels in 94 captures (far), 24 (close), 308 (side), 30 in 36 (burst), 32 in 27 (IR missile), 43 in 27 (Rockets), 29 in 22 (the first three weapons); largest step 1 everywhere; draw, triangle, packet and shadow counts identical on every compared frame (5,023, 5,112, 5,023, 2,273, 390, 402, 1,933). The second build: 133, 39, 289, 68, 43, 35 and 38 pixels, step 1.
  * **i686:** far route 113 pixels of step 1, counts identical on 5,022 frames. Burst route: at most 6 pixels of step 1 a capture before the explosion, whose debris lies differently in any two i686 flights as found on 13 December; counts identical on 2,265 frames.
  * **What the engine draws** (trace level 2, far route at Low): the same by kind for the unchanged player and this work's, apart from the 708 draws of the Rockets' glow that the catalogue now holds; the same again at Medium, on i686 and at an OpenGL 3.0 ceiling.
  * **Counters at Low and Medium** (last lines): far 15,581 effects, about 710 particles, 124,167 ribbon links, tails and trail lengths, 18 missiles, 2,425 lens flare discs, 2,309 lights at Medium; close 12,212, 650, 80,153, 18, 540, 1,753; side 4,790, 275, 83,565, 18, 635, 120; burst 10,035, 335, 43,623, 8, 1,830, 1,636; IR missile 1,516, 13, 5,134, 1, 1,395, 163; Rockets 1,255, 74, 9,315, 3, 0, 231; the first three weapons 8,120, 300, 43,319, 7, 1,460, 1,769. i686 gives the same on the far and burst routes and for the IR missile and the Rockets. Particle counts differ by up to six between two flights of one route (the sparks' seed, above). Every other counter is the same in the second build's matrix and the final build's.
  * **Medium at `OpenGLVersion = 3.0`**, with 4× multisampling and with anti-aliasing off, far and burst: cast light set up with `samples=4` and `samples=0`, the same counters, no error line. The flight tool prints FAILED for these, as before, because it expects the GPU shadow backend.
  * **Legacy renderer** (640 × 480, Mesa software OpenGL on a private virtual display): far route at Original, Low and Medium at the default and Low and Medium at `OpenGLVersion = 1.4`; burst route at Low at both; IR missile at Low. Return code 0 for all eight. Low's counters at both ceilings: 15,287 effects, 712 particles, 124,505 lengths, 18 missiles, 2,425 discs; Medium logged the fallback line and ran at level 1 with the same counters. The screen grabs show flames, glows, bolts and threads in full colour at Low.
  * **The final build against the second, picture for picture**, where the flame's model address (the seed of flicker and sparks) came out the same in both flights: the Firestreak and the Starburst from the side, 336 differing pixels in 29 captures and 658 in 32, largest step 1; the IR missile's route, flown one at a time until the address matched (`same_mis3.sh`, `same_mis3b.sh`), 1,032 pixels at Low and 1,022 at Medium in 27 captures, largest step 1 except on 34 pixels of one capture at Low, which differ by 2. The control, the final build twice at Low with the same address: 970 pixels, and the same step of 2 on 32 pixels of that capture, where glows, halo and lens flare lie over one another. Flights with different addresses are not comparable (285,000 pixels, steps to 79, on that route).
  * **Light added in flight at Medium**, over the no-fire flight of the same route, as a multiple of what Original adds (in brackets the installed version; the second and the final build give the same figures): Starburst flames from behind 1.53 (1.02) and from the side 1.59 (1.11); Firestreak from the side 1.53 (1.08) and from behind 1.18 (1.00), rising to 2.26 as it recedes; hypervelocity from the side 1.28 (1.14) and from behind 0.90 (0.83); Rockets 1.42 (1.00); IR missile 1.10 (0.96), where the engine's unchanged lens flare carries most of the light.
  * **The travelling light**, as Medium minus Low on the IR missile's route: from about 2.2 s after the trigger the building face ahead is lit red-gold, on 24,000 to 35,000 pixels by a mean of 8 to 13 of 255 in red, at most 45 to 98 (the second build's flights: 24,000 to 33,000, 8 to 12, 71 to 85).
  * **A bolt passing the camera** (the one capture of the side route): Original adds 12.9 million and 141 full-white pixels; the installed version 1.28 times and 2,302; the first build of this work 1.95 times and 5,019; the final players 1.19 times and 1,429.
  * **A Starburst bursting close in front** (eight captures): the installed version adds 1.48 times the original's light at Medium with 2.68 times the full-white pixels; this work 1.31 times with 1.67 times. At Low 1.46 and 2.59 before, 1.28 and 1.51 now.
  * **One flight that did not repeat.** In the first build's matrix one flight of the unchanged i686 player on the burst route showed a different scene from its first capture on (the traffic stood elsewhere; 281,200 differing pixels in the capture of the weapons editor, before anything is fired). Seven other flights of that route, four of them of the same unchanged player, agree with one another within 8 pixels a capture before the explosion. Not explained and not this work's; four of its captures are kept in the kit under `anomaly-i686-burst/`.

**Frame time** (1920 × 1080, every option at maximum, a fixed 7 ms step, no captures, no trace, nothing else running; the final x86-64 player and the installed version's flown alternately in one sitting, four flights with each level each on the far route and two on the others; `time_mis3a.sh`, `time_mis3b.sh`). [Tables](WEAPON-EFFECTS.md#performance-flight)

  * **MIS-STAR, MIS-FIRE and MIS-HYP firing in turn at a distance:** Original 7.44 ms a frame; Low +0.41 ms (5.5 %), Medium +0.40 ms (5.4 %): 134 frames a second become 128. The installed version: +0.29 and +0.34 ms. By missile at Low, this work against the installed version: MIS-STAR +0.54 against +0.50 ms, MIS-FIRE +0.53 against +0.11 ms, MIS-HYP +0.15 against +0.25 ms.
  * **Mission 1's weapons:** IR missile +0.89 ms (11.7 %) at Low and +0.99 ms (13.1 %) at Medium against +0.74 and +0.75 ms; Rockets +0.37 and +0.45 against +0.26 and +0.29 ms; Cannon +0.13 and +0.13 against +0.18 and +0.21 ms.
  * **Fired at something close, all three:** +0.46 and +0.35 ms against +0.20 and +0.34 ms.
  * **How far to trust it:** a difference under about 0.15 ms with four flights, or 0.3 ms with two, means nothing. What stands clear is the Firestreak's part at a distance, 0.3 to 0.4 ms dearer than the installed version's, and probably the IR missile's, by 0.15 to 0.25 ms; about 0.2 ms of each is the lens flare. Nothing else can be told apart from the installed version.
  * **The second build**, before the lens flare was made cheaper (`time_mis2a.sh`, `time_mis2b.sh`): +0.52 and +0.56 ms over the three missiles against the installed version's +0.28 and +0.26 ms; MIS-FIRE +0.73 ms; IR missile +1.32 ms.
  * Not profiled (the machine does not let an ordinary user run the profiler), and not measured on old hardware, at 3840 × 2160, on i686 or on the legacy renderer.

**Comparison video.** `gp1/.local/weapon-fx-20261213/video/effects-comparison-missiles-flight.mp4`: 1920 × 1080, 30 frames a second, 139.5 s, 4,184 frames, 125 MB, H.264, no sound; private, because it is made from the disc's pictures; a copy is kept outside the repository. The third video's ten chapters again, with the same routes, views, speeds and labels (ORIGINAL on the left, Medium on the right as RECOMMISSIONED), and two added chapters for the IR missile and the Rockets. Sixteen flights at 3840 × 2160 for the final file: the twelve Medium passes on the second build's x86-64 player and the no-fire and Original passes of the two added chapters; the left side and the no-fire pictures of the ten chapters are the third video's kept windows, after one of its Original passes was flown again on this work's player and found the same (largest step 1). Medium adds 1.11 to 1.76 times the original's light in the chapters at a distance and from the side (1.06 to 1.27 in the third video), 2.66 and 2.33 times in the close hits of MIS-HYP and MIS-FIRE (as before) and 1.66 in the Starburst's close bursts (1.85). Stills were checked at sixteen times of the finished file; the checks did not include watching it through. It was not made again for the final build, which draws the same triangles. mimic's remark after the copy was in place: "looking very nice". [Details](WEAPON-EFFECTS.md#video-flight)

**Optimisation and graphics-feature rule.** Original's pictures are unchanged (largest step 1 against the installed players on seven routes on x86-64 and one on i686, identical frame counts). Everything new at Low is the one CPU-shaded additive path every renderer has, flown on the full renderer, at an OpenGL 3.0 ceiling and on the legacy renderer at its default and at a 1.4 ceiling; the lens flare is redrawn through a hook in the packet path both renderers share, which costs a packet without a tagged texture one test. The travelling light and the two new glare layers belong to Medium, which is greyed out on the legacy renderer as before. No shader, texture, setting, key or greyed-out choice was added or changed. The changed pictures of Low and Medium are features that were asked for. The one rewrite for speed, the lens flare's disc building, meets point 1: the same triangles to the last bit on both architectures, one code path for every system, and less work for each disc on any processor. [Guide](WEAPON-EFFECTS.md#optimisation-rule)

**Not checked, and limits.** No play test; the checks watched nothing in motion, so the trail's fading, the flicker, the pulse and the travelling light have only been seen as stills and video frames. Only Mission 1, the player's craft, the outside views. The hypervelocity wake seen from behind adds less light than the original's. A bolt passing the camera is still somewhat whiter than the original on those frames. The lens flare still costs about 0.2 ms a frame while a missile with a flare in view flies away. The travelling light does not show for a missile that hits within its first half second to two seconds. More than 448 trail points or 16 lights at once were not provoked. No real old hardware; Medium at an OpenGL 3.0 ceiling ran on a driver that offers more; the legacy pictures are from software OpenGL. [All limits](WEAPON-EFFECTS.md#limits)

<a id="missile-effects-20261213"></a>
## 13 December 2026 · Effects for MIS-HYP, MIS-FIRE and MIS-STAR

**Request.** mimic asked to continue the remastered effects with the next three weapons in the weapons editor's order, MIS-HYP, then MIS-FIRE, then MIS-STAR, "following the pattern already used for the Cannon, Rockets and IR missile", finishing and checking one before starting the next. The levels stay as they are and there are no new settings. The constraints, in the request's words: "Authentic first: the engine still decides when, where, how large and how long. Use the original colours. More impressive, not different." and "Do not commit and do not install unless I say so." Also asked for: the further frame-time cost on a timing route, the documents in the same change, and a comparison video with the sides labelled ORIGINAL and RECOMMISSIONED.

**Result.** At **Low** and **Medium** the three missiles are drawn as meshes: a green bolt behind the hypervelocity missile, a violet trail and thrown glowing bits with tails for the Firestreak, blue bolts and blue-grey burst domes for the Starburst, and each missile's engine flame in its own colour. **Original** is unchanged and was compared by pixels with the installed player. No setting, key or menu row changed. One effect of the installed players changed: the IR missile's shock ring is now a thin line when seen from its own plane, as the original's flat ring is. The guide is [Remastered effects](WEAPON-EFFECTS.md). Nothing was installed and nothing was committed; the installed players are still the 17:56 ones, and the player's own settings file was not read or changed. *(Installed at 09:08 on 14 December 2026: [below (reference)](HISTORICAL-REFERENCES.md#ref-5b0d5d71788b).)*

**What was changed.**

* **Catalogue.** [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) and the generated [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d): 1,299 entries (891 before). New kinds `BOLT` (`GpNewLaserGreen`, `GpNewLaserBlue`), `GLOW` (`GpGlowwp`, `GpGlowwyo`), `PARTICLE` (`GpPart2`) and `BURST_HAZE` (`GpHazebom`); `MISSILE_GLOW` gained the variants `GpGlowmfs` and `GpGlowmst`.
* **Module.** [weapon_fx.c](../src/render/weapon_fx.c): the [rules](WEAPON-EFFECTS.md#catalogue) for the new kinds (a missile's flame under the models 7214 and 7211 in that missile's colour; the bolt standing alone or carried; a trail glow or a thrown bit by colour and first scale; the explosion's cloud without the launch ignition); [tails](WEAPON-EFFECTS.md#tails) behind thrown bits from the engine's own motion (`drift()`, up to 48 a frame); a [ribbon](WEAPON-EFFECTS.md#ribbon) line and palette per kind of trail; the burst dome at 0.664 of the impact dome; one palette of a mesh exchanged for another at draw time for the flame, bolt, mote and dome; the `OUTSIDE` layer flag; layers left out per draw; trace level 4 (`[weapon-fx-shape]`); and the [shock ring](WEAPON-EFFECTS.md#shock-edge) flattened and dimmed below a 30-degree view of its plane, for which `emit()` takes a level factor. No cast light was added for the new shapes.
* **Assets.** [weapon_fx_model.py](../scripts/weapon_fx_model.py): the `bolt` and `mote` meshes, six palettes sampled from the original textures (22 in all), `inside=False` for a layer that must not light from within, and coarser versions of the bolt's discs and sheath. [weapon_fx_blender.py](../scripts/weapon_fx_blender.py) bakes the flag; [preview_weapon_fx.py](../scripts/preview_weapon_fx.py) has views for the two meshes. Regenerated: [weapon_fx_assets.h](../src/render/weapon_fx_assets.h) (3,050,127 bytes; 14,848 vertices and 28,658 triangles over all detail versions, 9,790 and 18,822 in the near ones, 13 assets) and [weapon-fx.blend](../assets/effects/weapon-fx.blend).
* **Test.** [tests/weapon_fx.c](../tests/weapon_fx.c): the stand-in renderer records colour sums; new cases for every rule above ([testing guide](TESTING.md)).
* **Documents.** The guide, [TESTING.md](TESTING.md), [DEBUG-TOOLS.md](DEBUG-TOOLS.md) (the weapons editor in key routes), [NATIVE-CONFIG.md](NATIVE-CONFIG.md) (trace level 4), [GRAPHICS-MENU.md](GRAPHICS-MENU.md), [NATIVE-BASELINE.md](NATIVE-BASELINE.md), the [index](README.md), the [player guide](../README.md), the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01) and the shared [checkpoint (reference)](HISTORICAL-REFERENCES.md#ref-3e9464396ca4). Passages that said "Mission 1's weapons" were kept and labelled with their date.

**How each weapon was done.** Mission 1 does not carry these missiles, so each flight arms them with the [weapons editor](DEBUG-TOOLS.md) on a key given in the flight's private settings file (`[DebugKey] Weapons = 48`); the first capture of each route shows the editor, and a later one the HUD naming the weapon with its count falling as it fires. For each weapon in turn: trace level 4 named the shapes the catalogue did not hold, the catalogue was extended, level 3 gave the original's packets and screen boxes, the mesh was authored and baked, the rules and tests were written, and a far, a side and a close route were flown at Original, Low and Medium and reviewed before the next weapon was begun. [Measurements](WEAPON-EFFECTS.md#sizes-missiles)

**Decisions and findings on the way.**

* **The bolt is the original's own construction.** `GpNewLaser*` is ten flat glow quads across the flight axis. Ten balls in their place read thinner and greener from behind than the original; ten flat discs with rings on the glow palette's stops matched its width and white heart. The added filament was first 95 units thick and hot, which made the side view a white laser beam where the original is a string of green glows; it is now 30 units and dimmer.
* **No light for the bolt.** One was written and removed: the Original captures show the engine tinting the surroundings itself for all three missiles ([figures](WEAPON-EFFECTS.md#cast-light)).
* **The glow textures' blue colour key** is filtered into the rim of each original glow by the port, so Original's bolt has a blue-cyan fringe. The meshes use the textures' own colours and have none. Left as a visible difference and documented ([why](WEAPON-EFFECTS.md#colour-key)).
* **The Firestreak ends in two ways.** Against a wall or the pad: flash, impact dome, fireballs. In one route: a larger explosion with a shock ring, a large cloud, thrown glows and stars, and flat untextured debris. What decides was not established; the debris suggests something the missile struck. The IR missile's burst on the earlier capture route, traced at Low for this, draws the firecloud and the shock ring but none of the thrown shapes within the 987 ms the route records.
* **The shock ring was a white bar seen edge-on**, in the installed players too. Found in that explosion, measured (15 pixels high at full brightness against the original's 7-pixel line), and fixed for every weapon that draws the ring.
* **The burst dome was half again too wide** at the impact dome's own size (223 pixels against 150). `GpHazebom` is a quad of half-width 2,001; the factor 0.664 follows from that.
* **The first coarse versions of the bolt changed its colour.** `preview_weapon_fx.py --details`, run before the timing flights, showed the far discs giving 1.7 times the red light of the near ones (mean difference 12 of 255). The coarse discs were redesigned ([how](WEAPON-EFFECTS.md#bolt-detail)), both players rebuilt, and every flight below repeated on the rebuilt players. The players before that were x86-64 `750084a4…` and i686 `1e6edd92…`.
* **The Rockets' own engine glow** (`GpGlowmhy`, pink, under the model the hypervelocity missile shares) is not in the catalogue and still draws as the original sprite. Not part of this request; listed as next work.

**Verification.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…`, Mission 1. Source: the working tree on `beta-3` at `e4cc9ac`; SHA-256 of `weapon_fx.c` starts `b409301f32c04004`, `weapon_fx_assets.h` `4308ff161af93ae8`, `weapon_fx_catalog.h` `a6680653e6cde161`, `weapon_fx_model.py` `6dd80cec933a3d36`, `tests/weapon_fx.c` `98f15b5146dc9231`. The kit is the ignored `gp1/.local/weapon-fx-20261213/`. Every flight has a private home, settings file and saves, silent audio and `[DebugKey] Weapons = 48` in its settings file. The full tables are in the guide's [validation](WEAPON-EFFECTS.md#validation-missiles).

* **Builds** (`build.sh 64|32 OUTDIR all`): x86-64 `27e821f7476e0fb22d033fdfea88ab2df830e15057bf2d59787c8833b7e70dbe`, i686 `4ffb31274de3512f0d87ef75d5a800bd2e34e82bdeb545d8344c68af289b79f4`, kept in the kit as `players/wip-64` and `players/wip-32`. No error or warning line on either.
* **CTest** on the final source (`sbx.sh 64 fx-64 -- ctest --test-dir /work/.local/build64 --output-on-failure -j4`; for i686 the same with `LD_LIBRARY_PATH` set to the 32-bit sysroot's library folders, without which about forty tests fail to find SDL): 133 of 141 pass on each, with the same eight failures as before this work. `weapon-fx` passes on both. After the coarse discs were widened the test's rule that every detail version has the same radius within 0.1 % failed, as it should; it now allows the bolt 0.5 %.
* **Generators**, each with return code 0: `catalog_weapon_fx.py --check` (1,299 entries), the Blender 5.2.3 bake with `-- --check` ("weapon_fx_assets.h matches the .blend"), `fit_weapon_fx.py --check` (0.02 lit, 0.07 hot, 0.10 middle, unchanged). `preview_weapon_fx.py --details`: largest difference 26 of 255.
* **Routes** (`mkmis.py`, `mkall.py`): Escape, key B, Down to the row, Right eight times, Return, Escape; a capture of the editor; Weapon Select until the missile is chosen; Fire held. `mis-all-far.txt`, `mis-all-close.txt` and `mis-all-side.txt` arm all three and fire MIS-STAR, MIS-FIRE and MIS-HYP in turn for 1.2 s each, with a capture every 150 ms (94 captures); `fire-burst.txt` (36 captures) fires Firestreaks until one ends in the larger explosion.
* **Flights** of the final players (`fly_mis.sh NAME PLAYER ROUTE 1920x1080 Graphics.Effects=LEVEL …`, offscreen at Max, `--step-ms 7`; all of them by `matrix_mis.sh`, results in `matrix-mis.log`). Every flight ended with all its captures and no error line.
  * **Original** against the installed x86-64 player's Original: far 147 differing pixels in 94 captures, close 30, side 306, burst 44 in 36; largest step 1; frame counts identical on 5,027, 5,120, 5,040 and 2,263 frames.
  * **x86-64, Low and Medium:** far 14,053 effects replaced, 377 particles, 2,381 ribbon links and tails, 1,806 lights at Medium; close 12,029, 377, 403 and 1,753; side 4,004, none, 633 and 120; burst 8,039, 214, 2,979 and 1,206. Crops reviewed against Original for each.
  * **i686:** far and burst at three levels with the same counts. Its Original on the far route differs from the installed x86-64 player's by 169 pixels of step 1. On the burst route the explosion's debris lies differently in any two i686 flights (2,749 pixels between two flights of one build), so only the captures before it were compared with the installed i686 player's: 37 pixels of step 1.
  * **Medium at `OpenGLVersion = 3.0`**, with 4× multisampling and with anti-aliasing off, far and burst: cast light set up with `samples=4` and `samples=0`, the same counts, no error line. The flight tool prints FAILED for these, as before, because it expects the GPU shadow backend.
  * **Legacy renderer** (`legacy_fx.py` under `xvfb-run` with a frame-buffer folder, 640 × 480, Mesa llvmpipe): far route at Original, Low and Medium at the default and Low and Medium at `OpenGLVersion = 1.4`, burst route at Low at both. Return code 0 for all seven. Low replaced 14,050 effects; Medium logged the fallback line and ran at level 1 with the same totals. `legacy_fx.py` now takes the player from `FX_PLAYER`.
  * **While each weapon was built:** a far, a side and a close route per weapon at three levels, on the builds of that stage, each ending normally. Screen boxes of the original's packets and of the replacement from trace level 3 agree within two pixels, except one edge of the carried blue bolt, which is nine pixels inside the original quad's ([table](WEAPON-EFFECTS.md#sizes-missiles)).

**Frame time** (the development desktop, 1920 × 1080 offscreen, every option at maximum, fixed 7 ms step, no frame limit, no captures, no trace, nothing else running; `time_mis.sh` and `timing_mis.py`; the final x86-64 player). The route `mis-time.txt` arms the three missiles and holds Fire for three seconds with each at the far wall, each followed by 2.5 s. Four flights per level in the orders O L M M L O and M L O O L M; then the installed player `13ff99f0…` the same way.

| Part | Original | Low | Medium | Installed version: Low · Medium |
| --- | --- | --- | --- | --- |
| Idle (286 frames) | 7.28 ms | −0.04 ms | −0.07 ms | +0.03 · +0.02 ms |
| MIS-STAR (874) | 7.58 ms | +0.30 ms (3.9 %) | +0.32 ms (4.2 %) | +0.33 · +0.32 ms |
| MIS-FIRE (874) | 7.49 ms | +0.15 ms (2.0 %) | +0.15 ms (2.0 %) | +0.26 · +0.14 ms |
| MIS-HYP (874) | 7.32 ms | +0.32 ms (4.3 %) | +0.20 ms (2.7 %) | +0.10 · +0.11 ms |
| All three (2,622) | 7.46 ms | +0.25 ms (3.4 %) | +0.22 ms (3.0 %) | +0.23 · +0.19 ms |

Single flights differ by 0.2 to 0.4 ms in a part, so differences under about 0.15 ms mean nothing. The installed version already replaced these missiles' launch puffs, hits and explosions, which is where the time goes; the further cost of this work shows only for MIS-HYP (0.1 to 0.2 ms), whose wake is 5,700 bolt draws on the route. Close in front (`mis-time-close.txt`, two flights per level, good to about ±0.3 ms): MIS-STAR +0.58 and +0.54 ms on 6.65 ms, MIS-FIRE +0.16 and +0.10, MIS-HYP +0.38 and +0.30, all three +0.37 ms (5.7 %) and +0.32 ms (4.8 %) on 6.62 ms. The module's own time on the route, from a separate traced flight at Low: 26,131 effects at 34.8 µs each. [Tables](WEAPON-EFFECTS.md#performance-missiles)

**Comparison video.** `gp1/.local/weapon-fx-20261213/video/effects-comparison-missiles.mp4`: 1920 × 1080, 30 frames a second, 110.8 s, 3,324 frames, 101 MB, H.264, no sound; private, because it is made from the disc's pictures. Ten chapters (three for MIS-HYP, four for MIS-FIRE, three for MIS-STAR), each as the game draws it and then the effects alone, with ORIGINAL on the left and Medium on the right labelled RECOMMISSIONED. Thirty flights of the final x86-64 player at 3840 × 2160 (`video/fly_all_mis.sh`: a no-fire, an Original and a Medium pass of ten routes from `video/mkroutes_mis.py`), each ending normally with 200 captures. Medium adds 1.06 to 1.27 times the original's light in the views from behind and from ahead and 1.85 to 2.66 times close in front (`video/light_mis.py`). `ffprobe` confirms the size, rate and frame count; stills at six times show the labels and captions. Nobody has watched it through. The cropped windows (18 GB) are kept in the kit for a rebuild. [How it is made](WEAPON-EFFECTS.md#video-missiles)

**Optimisation and graphics-feature rule.** Original's pictures are unchanged (largest step 1 against the installed player on four routes, identical frame counts). The new effects use the one CPU-shaded additive path that every renderer has, flown on the full renderer, at an OpenGL 3.0 ceiling and on the legacy renderer at its default and at a 1.4 ceiling; no shader, texture, setting or greyed-out choice was added or changed. The bolt's detail versions are one rule by size on screen for every system. The shock ring's change is a correction of Low and Medium towards the original's picture, on every system. [Guide](WEAPON-EFFECTS.md#optimisation-rule)

**Not checked, and limits.** No play test; nothing was watched in motion except as stills. The missiles were only fired in Mission 1, from the player's craft, at its walls and pad: not at the targets of the missions that issue them, not by other craft, and not in the cockpit view. A Starburst bursting close in front washes out to a white ball at Low and Medium where the original is a wispy haze, and a Starburst bolt passing the camera shows a sharp white line the original does not have. The original's blue fringe on the bolt is not reproduced. What decides the Firestreak's larger explosion is not established. Whether the LASER weapon also draws `GpNewLaser*` was not checked; if it does, it now draws this bolt at Low and Medium. Medium at an OpenGL 3.0 ceiling ran on a driver that offers more; the legacy pictures are from software OpenGL; no old hardware (T43 testing is deferred to release preparation). Frame time was measured on one machine at 1920 × 1080 only. [Limits and next work](WEAPON-EFFECTS.md#limits)

<a id="effects-levels-20261213"></a>
## 13 December 2026 · Effects: Original, Low and Medium

**Requests.** After the comparison video of the first version ([entry below](#weapon-effects-video-20261213)), mimic wrote: "they look good, but its a subtle enhancement. assess how you could make the effects more impressive without losing authenticity to the original aesthetic". Five measures were proposed in order of gain: stronger shapes, glare, light on the surroundings, aftermath, and a ribbon for the missile's trail. The answer: "build all 5. we will change the weapon effect settings to just "effects" because we will expand to remastering all effects. options will be "original" "low" and "medium", high will come later. for now, low effects has everything the legacy renderer is capable of, medium has the rest." Added while the work ran: "once finished, recreate the video showing new effects vs original" and "note if these have any further impacts on framerate".

**Result.** Graphics Setup's Weapon Effects row is now **Effects**, saved as `[Graphics] Effects = original|low|medium`. **Low** draws the eleven meshes with added layers, sparks, embers, hot spots and afterglows after a hit, and a ribbon along a missile's trail; all of it is shaded on the CPU and drawn as plain additive triangles, so it works on every renderer. **Medium** adds a wide glare and light cast on the surroundings; both run on the graphics card, need the full renderer, and are greyed out on the legacy renderer, where a saved Medium runs as Low and says so in the log. **Original** is unchanged. The guide is [Remastered effects](WEAPON-EFFECTS.md). When the checks were finished nothing was installed and nothing was committed: the installed players were still the first version's from 14:08, and the player's own settings file was not read or changed. *(Installed at 17:56 the same day; [below (reference)](HISTORICAL-REFERENCES.md#ref-70b55974cae9).)*

**What was changed.**

* **Module.** [weapon_fx.c](../src/render/weapon_fx.c) and [weapon_fx.h](../src/render/weapon_fx.h): `gp_weapon_fx_configure(level)` takes 0, 1 or 2; the [aftermath](WEAPON-EFFECTS.md#aftermath) (a pool of 384 particles, 24 remembered hits, moved on the game clock, drawn when the world pass ends); the [ribbon](WEAPON-EFFECTS.md#ribbon) (up to 96 trail glows and 12 flames noted per frame and linked by distance); at level 2 the glare gain on eight layers and up to 48 lights gathered per frame, of which the 16 strongest go to the renderer; new trace fields.
* **Renderer.** New [fx_light_pass.inc](../src/render/fx_light_pass.inc), the [cast-light](WEAPON-EFFECTS.md#cast-light) pass, with `gp_render_fx_lights()`, `gp_render_fx_lights_enable()`, `gp_render_fx_lights_available()` and `gp_render_fx_glare_enable()` in [native_render.h](../src/render/native_render.h) and [native_render.c](../src/render/native_render.c). The limit on a material's emission gain went from 1 to 8 (`GP_RENDER_EMISSION_MAX`). [bloom_pass.inc](../src/render/bloom_pass.inc) gained `bloom_note()` and `bloom_glare()` ([glare](WEAPON-EFFECTS.md#glare)). [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) calls `gp_weapon_fx_lights_apply()` once the opaque world is complete and holds the frame's blended draws until then.
* **Assets.** [weapon_fx_model.py](../scripts/weapon_fx_model.py) describes the added layers (marked `extra`) and the `glare` flag; [weapon_fx_blender.py](../scripts/weapon_fx_blender.py) bakes them and no longer leaves a `weapon-fx.blend1` backup beside the asset; [fit_weapon_fx.py](../scripts/fit_weapon_fx.py) leaves the added layers out of the fit; [preview_weapon_fx.py](../scripts/preview_weapon_fx.py) follows. Regenerated: [weapon_fx_assets.h](../src/render/weapon_fx_assets.h) (2,729,534 bytes; 12,665 vertices and 24,574 triangles over all detail versions) and [weapon-fx.blend](../assets/effects/weapon-fx.blend). The catalogue is unchanged.
* **Setting.** `Effects` and its values in [config_schema.inc](../src/config_schema.inc), where the first name `WeaponEffects` is now marked retired; the rules for a file without the key and for the earlier key, and `gp_config_legacy_renderer()`, in [config.c](../src/config.c); the row, help line, presets and the rule that Medium is unavailable on the legacy renderer in [graphics_settings.c](../src/graphics_settings.c) and [graphics_settings.h](../src/graphics_settings.h); [graphics_menu.c](../src/graphics_menu.c); `effects_level()` in [main.c](../src/main.c), which lowers Medium to Low on the legacy renderer and logs why. Templates: [GPoliceNative.ini](../config/GPoliceNative.ini) has `Effects = medium`, [GPoliceLegacy.ini](../config/GPoliceLegacy.ini) `Effects = original`.
* **Tests.** [tests/weapon_fx.c](../tests/weapon_fx.c) (levels, cast lights, aftermath, gravity, ribbon), [tests/graphics_settings.c](../tests/graphics_settings.c) (the row, the earlier key, the legacy renderer), [tests/config.c](../tests/config.c) (the retired key in the startup report), [tests/native_shadow_live.c](../tests/native_shadow_live.c) (stand-ins).
* **Documents.** The guide, [GRAPHICS-MENU.md](GRAPHICS-MENU.md), [NATIVE-CONFIG.md](NATIVE-CONFIG.md), [RENDERER-TIERS.md (reference)](HISTORICAL-REFERENCES.md#ref-22495be41dd5), [SELECTIVE-BLOOM.md](SELECTIVE-BLOOM.md), [TESTING.md](TESTING.md), [NATIVE-BASELINE.md](NATIVE-BASELINE.md), the [index](README.md), the [player guide](../README.md), the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01), the shared [checkpoint (reference)](HISTORICAL-REFERENCES.md#ref-3e9464396ca4) and a dated note on the [roadmap's (reference)](HISTORICAL-REFERENCES.md#ref-8d754bd6628b) legacy-glow item. Passages about `WeaponEffects` and Remastered were kept and labelled as the first form.

**Decisions and findings on the way.**

* **Where Low ends and Medium begins.** The user's rule was "low effects has everything the legacy renderer is capable of, medium has the rest". Everything the module shades and submits itself (stronger shapes, aftermath, ribbon) goes through the untextured additive path that every renderer has: Low. Glare needs the bloom's buffers and cast light a shader over the depth buffer; the legacy renderer has neither: Medium.
* **The original engine already lights a launch.** Walls and ground near the craft turn purple when a rocket leaves and red when a missile does, and large translucent discs are drawn around a missile leaving the rail, at every level including Original. A cast light on top of the launch looked wrong and was removed; the launch puff and the missile's flame cast none.
* **More is not better.** Rays 1.5 and 2.3 times as long made the rocket flash a white star that hid the orange explosion under it; they were shortened to 1.25 and 1.75. Large white layers wash an effect's colours out, so the added layers are small or soft. The first cannon hit read smaller and oranger than the original's white starburst; the pop was enlarged, the sparks made larger and the hot spot smaller. The first ribbon read as a solid bar and was dimmed.
* **Gravity was the wrong way round.** The first builds assumed +Y is down. The trace (`GP_WEAPON_FX_TRACE=2`) from a hover over Mission 1's pad puts the muzzle flash at Y 35,475 and the hits on the pad at Y 24,465 with the normal +Y: +Y is up. The sign was corrected, the measurement is in the source comment, and the unit test now fails if it is reversed. Both final players were rebuilt after it.
* **The startup report** printed the retired key as `active` beside `Effects`. The key is now marked retired in the schema and a test holds that.
* **The flight tool prints FAILED for flights at an OpenGL 3.0 ceiling** with these settings. Its check expects the GPU shadow backend, and at that ceiling the shadows run on the CPU. The flights themselves completed with every capture and no error line.

**Verification.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…`. Source: the working tree on `beta-3` at `e4cc9ac`; SHA-256 of `weapon_fx.c` starts `c723e1d421d79e80`, `fx_light_pass.inc` `c5aedbab91b71cdc`, `bloom_pass.inc` `50e4226c7cb8abf7`, `weapon_fx_assets.h` `c6598dd0c6ed4ae8`. The kit is the ignored `gp1/.local/weapon-fx-20261213/`. Details and the full table are in the guide's [validation](WEAPON-EFFECTS.md#validation).

* **Builds** (`build.sh 64|32 OUTDIR all`): x86-64 `13ff99f0bff8d141317875535952b4206ed3bb6ac7ce8be0173e2e24f145b16d`, i686 `c993d78851cfc6fa389ec3a12ae9e8a0d2ad40ff7ee2e6b2989d4d39570d67f9`, kept in the kit as `players/fx2-64` and `players/fx2-32`. No error or warning. A rebuild of unchanged source gave the same bytes. The build of an hour earlier, with gravity the wrong way, was `c8caf300…` and `2a2c5dbc…`.
* **CTest** on the final source (`sbx.sh 64 fx-64 -- ctest --output-on-failure -j 4`; for i686 the same with the 32-bit sysroot's library path): 133 of 141 pass on each, with the same eight failures as before. `weapon-fx`, `native-graphics-settings`, `native-configuration` and `native-shadow-live` pass on both. The gravity case was also built by hand against the reversed sign and failed there, as it should.
* **Generators:** `catalog_weapon_fx.py --check` (891 entries), the Blender 5.2.3 bake with `-- --check`, and `fit_weapon_fx.py --check` (largest differences 0.02 lit, 0.07 hot, 0.10 middle) pass; `preview_weapon_fx.py --details` gives a largest difference of 19 of 255 between neighbouring detail versions. A full re-bake after the backup-file change reproduced `weapon_fx_assets.h` byte for byte.
* **Flights** of the final players (`fly_fx.sh NAME PLAYER ROUTE 1920x1080 Graphics.Effects=LEVEL …`, which runs `scripts/bench_shadows.py run … --step-ms 7` offscreen at Max with a private home, settings file and saves):
  * **Original** against the installed 14:08 player's Original on the capture route: 32 differing pixels in 22 captures, largest step 1, frame counts identical on 1,939 frames. Two flights of the final player differ by 31 pixels of step 1.
  * **Close route** (`fx-close2-chase.txt`: the nose pitched down, each weapon fired at the pad in front), Original, Low and Medium: no error line; Medium replaced 4,012 effects, started 130 particles, drew 158 ribbon links and handed over 667 lights. Crops reviewed.
  * **Views:** the capture route in the chase view at Low and Medium (6,014 effects each) and the cockpit view at Medium (6,008); the side-view route at Low and Medium for the ribbon.
  * **Medium at `OpenGLVersion = 3.0`**, with 4× multisampling and without: cast light set up with `samples=4` and `samples=0`, 667 lights, no error line, pictures as at the full version.
  * **Legacy renderer** (`legacy_fx.py` under `xvfb-run`, 640 × 480, Mesa software OpenGL): Original, Low and Medium at the default and Low and Medium at `OpenGLVersion = 1.4`. All ended normally with 31 captures and no error line; Low replaced 4,015 effects with 130 particles and 165 links; Medium logged the fallback line once and ran at level 1 with the same totals and the same pictures.
  * **i686**, close route at Medium: 4,012 effects, 130 particles, 158 links, 667 lights, no error line.
  * **Medium with Bloom off**, an earlier build of this version: meshes, aftermath and cast light draw; no glare.
* **Frame time** (`time_fx.sh` and `timing_levels.py`; final x86-64 player, 1920 × 1080, Max, no captures or trace, four flights per level with nothing else running). Mean frame, Original / Low / Medium:

  | Part | Original | Low | Medium | First version |
  | --- | --- | --- | --- | --- |
  | Idle (noise) | 7.37 ms | −0.14 ms | +0.10 ms | +0.10 ms |
  | Cannon | 7.41 ms | +0.18 ms (2.4 %) | +0.17 ms (2.3 %) | +0.23 ms (3.2 %) |
  | Rockets | 7.45 ms | +0.37 ms (5.0 %) | +0.35 ms (4.6 %) | +0.27 ms (3.7 %) |
  | IR missiles | 7.40 ms | +0.86 ms (11.6 %) | +0.87 ms (11.8 %) | +0.62 ms (8.4 %) |
  | All three | 7.42 ms | +0.52 ms (7.0 %) | +0.51 ms (6.9 %) | +0.40 ms (5.4 %) |

  So this version costs about 0.1 ms more than the first while firing, mostly in missile salvos, and Medium costs the same as Low on this machine. Fired at the pad close in front (two flights per level, good to about ±0.3 ms): +0.62 ms (9.5 %) at Low and +0.59 ms (9.0 %) at Medium overall, about +1 ms in the missile salvo. The module's own time per replaced effect, traced on the timing route with the earlier build: 37.1 µs at Low, 37.3 µs at Medium, 28.7 µs for the first version. A first confirmation run on the final build overlapped a test build on the same machine (one Original flight read 8.75 ms) and was discarded; the table is the repeat. [Performance](WEAPON-EFFECTS.md#performance)

**Comparison video.** *(Relabelled after the install: the file to watch is `effects-comparison-recommissioned.mp4`, [below](#effects-levels-video-label-20261213).)* For "recreate the video showing new effects vs original": `gp1/.local/weapon-fx-20261213/video/effects-comparison-medium.mp4`, 111.4 seconds at 1920 × 1080 (3,342 frames, H.264, 93 MB), private because it is made from the disc's pictures; the first video is kept beside it. Twelve chapters: nine with Original left and Medium right, each as the game draws it and then as the effects alone, and three with Low left and Medium right. Twenty-seven capture flights of the final x86-64 player at 3840 × 2160, Max, `--step-ms 7`, 240 captures each, all ended normally; `video.py crop` keeps each flight's chapter windows and deletes its 6 GB of frames, and the windows (20 GB) were deleted after the build. `video.py` gained that step, a wide half-size window and a "near" view. In its frames Medium adds 2.2 to 2.3 times the original's light for the Cannon's tracers, 1.26 (far) and 2.38 (close) for the Rockets, and 0.96, 1.39 and 1.71 for the missile's launch, burst and close explosion; Medium adds 1.01 to 1.07 times Low's. Stills from six chapters of the finished file were checked; nobody has watched it through. [How it is made](WEAPON-EFFECTS.md#video)

**The optimisation and graphics-feature rule.** Existing pictures are unchanged: Original is pixel-checked against the player installed at 14:08, and the bloom pass and draw order changed for Medium run none of the new code at Original or Low. Low is one CPU-shaded path for every renderer and OpenGL version. Medium cannot be drawn by the legacy renderer and no rewrite would make it so, so it is greyed out and skipped there, a saved Medium falls back at run time to Low (the setting the player would get there) with a log line, and nothing is substituted; the legacy renderer never builds the cast-light program. A failure of the cast-light pass on the full renderer turns only that pass off, with a log line. Low and Medium are new features asked for by the user, not rewrites, so no pixel bound applies between them and the first version. [Details](WEAPON-EFFECTS.md#optimisation-rule)

**Limits.** Nobody has played it: the look was judged from still captures, and the motion of sparks and embers was not watched. Medium was run at an OpenGL 3.0 ceiling on a driver that offers 4.6, not on a driver that stops there, and on no AMD or Intel driver. No real old hardware; the legacy pictures are from software OpenGL. No frame times at 3840 × 2160, on the i686 player or on the legacy renderer, and no separate GPU time. Sparks, embers and cast light ignore walls. The ribbon joins glows by distance and could join two missiles flying side by side; not seen, not tested further. The cannon tracer is still wider and brighter than the original's. The launch discs and the launch tint are the original's at every level. [Limits and next work](WEAPON-EFFECTS.md#limits)

<a id="effects-levels-video-label-20261213"></a>
**The video's wording (after the install).** For "just edit the video so instead of medium it says "recommissioned"": `gp1/.local/weapon-fx-20261213/video/effects-comparison-recommissioned.mp4` (111.4 seconds, 3,342 frames, 86 MB). Its labels read ORIGINAL and RECOMMISSIONED, and LOW and RECOMMISSIONED with "Low against Recommissioned" captions in the three closing chapters. The chapter windows had been deleted after the build, so the kit's new `video/relabel.py` decoded the finished video, drew every label and caption again on a solid black box over the old one, and encoded with the build's settings; `video/video.py` now names the level that way too (`SHOWN`), for a later build. Checked: the frame count equals the source's; on ten frames the picture outside the labels differs from the source by a mean of 0.002 to 1.08 of 255; the label strips of those ten frames, which straddle four changes of caption and include the last frame, read as intended and show no "Medium". The setting itself is unchanged: its value is still Medium. The earlier file, labelled MEDIUM, is kept beside it. No game source changed. [How it is made](WEAPON-EFFECTS.md#video)

<a id="weapon-effects-20261213"></a>
## 13 December 2026 · Remastered weapon effects for Mission 1's weapons

**Request.** "recreate the effects of weapon fire in gp1 for all weapons that are used in mission 1. use 3d animated assets, as close as possible to the original style and colours but in a higher fidelity, designed to look great but have a minimal impact on framerate". Added while the work ran: "blender is installed"; about the muzzle flash, "perhaps its used only by enemy ships? but we could apply it to player ship if its not there natively. check its not supposed to be drawn though" and "ensure this muzzle flash fix is applied regardless of what we do with the new assets".

**Result.** With **Graphics Setup → Weapon Effects → Remastered**, the fire of the Cannon, the Rockets and the IR missile is drawn as eleven animated meshes authored in Blender, in the original's colours, sizes, places and timing. **Original** draws the game's own effects, unchanged. The guide is [Remastered weapon effects](WEAPON-EFFECTS.md); this entry records what was changed and checked. Nothing is committed, and the player's own settings file was not read or changed. *(Installed at 14:08 the same day; [below (reference)](HISTORICAL-REFERENCES.md#ref-4c1101eff6b0).)*

**What was changed.**

* **New module.** [weapon_fx.c](../src/render/weapon_fx.c) and [weapon_fx.h](../src/render/weapon_fx.h) recognise an original effect shape when the engine draws it, draw a mesh in its place and hold the original's packets back only once the mesh has been accepted ([how it works](WEAPON-EFFECTS.md#how-it-works)). [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) calls it from the existing shape-draw bracket and from the frame and world-complete points.
* **Generated data.** [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d) (891 archive locations of the effect shapes, from [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py)) and [weapon_fx_assets.h](../src/render/weapon_fx_assets.h) (the meshes, baked from [weapon-fx.blend](../assets/effects/weapon-fx.blend) by [weapon_fx_blender.py](../scripts/weapon_fx_blender.py)). The meshes are defined in [weapon_fx_model.py](../scripts/weapon_fx_model.py); [fit_weapon_fx.py](../scripts/fit_weapon_fx.py) fits the two explosions to the original frames and [preview_weapon_fx.py](../scripts/preview_weapon_fx.py) draws and measures them offline.
* **Setting.** `[Graphics] WeaponEffects = original|remastered` in [config_schema.inc](../src/config_schema.inc); the row, help line and preset values in [graphics_settings.c](../src/graphics_settings.c) and [graphics_settings.h](../src/graphics_settings.h); its place on the page in [graphics_menu.c](../src/graphics_menu.c); startup and live application in [main.c](../src/main.c); the rule for a settings file without the key in [config.c](../src/config.c); both shipped templates ([setting](WEAPON-EFFECTS.md#setting)).
* **Renderer.** [native_render.c](../src/render/native_render.c) and [native_render.h](../src/render/native_render.h) gained `gp_render_observe_suppressed()`, which shows held-back packets to one observer. Only the measurement trace installs it ([diagnostics](WEAPON-EFFECTS.md#diagnostics)).
* **Flight tool.** [bench_input.c](../src/bench_input.c) now prints the renderer's reason when a capture step fails.
* **Tests.** New [tests/weapon_fx.c](../tests/weapon_fx.c), registered as `weapon-fx` in [CMakeLists.txt](../CMakeLists.txt); additions to [tests/graphics_settings.c](../tests/graphics_settings.c); four empty stand-ins in [tests/native_shadow_live.c](../tests/native_shadow_live.c).

**Findings about the original**, measured in game with the module's trace ([measurements](WEAPON-EFFECTS.md#sizes)):

* Every glow, flash and explosion frame is a camera-facing quad of raw ±3323 units drawn at the transform's scale / 256; the shape's own header scale is not applied to these. All effect packets are additive with visibility 1.000, that is, never fogged.
* The engine's camera matrix carries the field of view (its X and Y columns are about 0.5625 long), so it cannot be inverted by its transpose.
* **Muzzle flash.** The original draws it as a part of the gun inside the craft's draw, for one frame per shot, on the player's craft too. From the cockpit the craft is not drawn, so the flash is not either. Nothing was missing, so there is no fix to apply. What the request's last sentence asks for is met by a guarantee instead: the original flash is held back only on a frame where its replacement is already in the picture, so with Original, or after any failure, it draws exactly as before ([muzzle flash](WEAPON-EFFECTS.md#muzzle-flash)).

**Two cost measures, added after the first frame-time flights.** The first complete version cost 49.4 µs per replaced effect and +1.09 ms per frame in a continuous missile salvo. Round layers are now drawn from one of three versions chosen by their size on screen, and only vertices that reach the screen are transformed and sent. That brought it to 29.5 µs and +0.62 ms ([detail](WEAPON-EFFECTS.md#detail), [cost](WEAPON-EFFECTS.md#cost), [performance](WEAPON-EFFECTS.md#performance)). A coarser version of the explosion billows was tried and dropped: it differed by a mean of 27 of 255.

**Verification.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…`. Source: the working tree on `beta-3` at `e4cc9ac`; `weapon_fx.c` SHA-256 starts `1a680616a4afb53e`, `weapon_fx_assets.h` `fd362b3724bac15f`, `weapon-fx.blend` `4d196d582eff38b4`. The kit is the ignored `gp1/.local/weapon-fx-20261213/`.

* **Builds** (`build.sh 64|32 OUTDIR all`, the offline build environment): x86-64 `aa71814d7147949d772bb006706c1f14c0f40675cba35153da2d10adcb002181`, i686 `27eb81e90e4fa9df7e58268ebdee85ec85ad06dd1c8e8d19683886dbdadb2a25`. No warnings from the new or changed files.
* **CTest** (`sbx.sh 64 fx-64 -- ctest --output-on-failure -j6`; for i686 the same with the 32-bit sysroot's library path): 133 of 141 pass on each, with the same eight failures as without the change. `weapon-fx` and `native-graphics-settings` pass on both.
* **Generators:** `catalog_weapon_fx.py --check`, the Blender 5.2.3 bake with `-- --check`, and `fit_weapon_fx.py --check` (largest differences 0.02 lit, 0.07 hot, 0.10 middle) pass. `preview_weapon_fx.py --details`: largest difference between neighbouring detail versions at the switch sizes 19 of 255, means 0.07 to 2.67.
* **Flights** (`fly.py NAME max PLAYER route=routes/… [bits=32] [ini=SECTION.KEY=VALUE] [env=GP_…=…]`, which runs `scripts/bench_shadows.py run … --step-ms 7` offscreen at 1920 × 1080 with a private home, settings file and saves; captures compared with `maskcmp.py`, frame logs with `framecmp.py`, frame times with `timing.py`). The questions, flights and results are tabled in the guide's [validation](WEAPON-EFFECTS.md#validation); in short:
  * Original against the installed player `a31b28f0…`: 34 pixels of one step in 22 captures, frame logs identical on 1,943 frames.
  * The leaner shading against the shading before it: largest step 2. Detail by size against the finest detail: largest step 19 on a few pixels, no visible difference in zoomed crops.
  * Animated Textures Low, Gamma Correction +4, the i686 player, and the legacy renderer at an OpenGL 1.4 ceiling under Mesa's software OpenGL: every effect replaced, no failure, pictures as expected.
  * Frame time, four flights of each setting: +0.23 ms (3.2 %) in continuous cannon fire, +0.27 ms (3.7 %) with rockets, +0.62 ms (8.4 %) in a continuous missile salvo, against 7.4 ms; ±0.2 ms between single flights.

**The optimisation and graphics-feature rule.** Existing pictures are unchanged (Original is pixel-checked against the installed player). One CPU-shaded path serves every renderer and OpenGL version, so there is nothing to grey out and the row is never disabled. Detail follows size on screen on every system; there is no reduced path for older hardware. The two rewrites made on the way were each compared by pixels. Details and the one figure above the one-step bound are in [the guide](WEAPON-EFFECTS.md#optimisation-rule).

**Limits.** Nobody has played it: the look was judged from still captures of scripted flights. No real old hardware was used; the legacy pictures are from software OpenGL, and on the NVIDIA driver's legacy tier only the acceptance of the draws was checked, with an earlier build of the day. Two flights do not always start the mission at the same game clock, so pixel comparisons were made only where the clocks coincide or the scene is still. Only Mission 1's weapons are covered ([limits and next work](WEAPON-EFFECTS.md#limits)).

**Seen on the way, not part of this change:** on the legacy renderer the original glow sprite `GpGlowmaa` draws much dimmer than on the full renderer. Not investigated. *(Later on 13 December 2026: a [roadmap item (reference)](HISTORICAL-REFERENCES.md#ref-8d754bd6628b), added at the user's request.)*

<a id="weapon-effects-video-20261213"></a>
**Comparison video (later on 13 December 2026).** The user asked: "would it be easy for you to create a simple comparison video of the effects isolated that clearly shows the differences?" No game source changed for it.

* **Made:** `gp1/.local/weapon-fx-20261213/video/weapon-effects-comparison.mp4`, 49.8 seconds at 1920 × 1080 (1,494 frames, H.264, 32 MB), private because it is made from the disc's pictures. Six chapters (Cannon from ahead, tracers passing the camera, hits on the wall, Rockets, IR missile launch and burst), Original left and Remastered right, each first as the game draws it and then as the effects alone. What it shows, how it is made and how exact "alone" is are in the guide's [comparison video](WEAPON-EFFECTS.md#video-first) section.
* **Flights:** fifteen capture flights of the x86-64 player `aa71814d…` at 3840 × 2160, Max, `--step-ms 7`, each with a private home, settings file and saves: a no-fire, an Original and a Remastered pass of five routes written by the kit's `video/mkroutes.py`, 240 captures each. All fifteen exited normally with their 240 captures. The flight tool flags six as failed only because writing 25 MB frames makes frames longer than its timing check allows. Three earlier missile flights were replaced, because the burst ran past the end of their capture window.
* **Finding:** summed over each chapter's frames, Remastered adds 1.02 times the original's light for the Rockets, 0.94 for the missile's launch and 0.95 for its burst, but 1.55 to 1.62 times for the Cannon in the side view and 1.28 from behind. The Remastered tracer is wider and brighter than the original, most of all its red tail. It was sized by its screen box, not by its light. Recorded as a [limit](WEAPON-EFFECTS.md#limits); not tuned. Seen in stills and not measured: the missile burst's shock ring is thicker and dimmer than the original's thin bright shell.
* **Limits:** "the effects alone" is a subtraction of a no-fire pass, not a separate rendering, so it keeps the explosions' light on the world and faint traces of bright backgrounds and of traffic. The 4K captures (84 GB) were deleted after the build. Stills from all six chapters were checked; nobody has watched the video through.

<a id="defaults-on-20261213"></a>
## 13 December 2026 · Implemented features on by default, players installed, all work committed

**Request.** "everything that has been implemented so far should be on by default unless the system environment cannot support it. commit everything currently pending, install latest versions here, and upload it all to public git. remaining optimisations should be on the roadmap if they arent already"

**Defaults reviewed.** Every environment switch the players read (`getenv` in `gp1/src` and `gp2/native`) and every option in GP1's settings schema that defaults to off was checked in the source.

* **GP1's optimisations were all already on**, with automatic fallbacks where a system cannot run them:
  * Rewrite 3 (`GP_RESIDENT_WORLD`, `GP_NATIVE_FACES`, `GP_DIRECT_FACES`) and resident runs (`GP_RESIDENT_RUNS`);
  * the native transform, owned reads and the texture memo;
  * renderer batching and streams, and the shadow batch;
  * indexed legacy submission and the legacy state filter;
  * the render thread (two or more CPUs) and the receiver thread (three or more CPUs);
  * the GPU frame limit (OpenGL 3.2 or `GL_ARB_sync`).

  The other switches are traces, oracles, benchmark aids or diagnostics.
* **Weapons of Justice's switches are on:** view culling, shadow batching, cockpit shadows, the visible city path and indexed legacy submission. The one exception is the shadow part index on i686, which the user turned off there on 10 December 2026 because it cost more than it saved. That decision stands.
* **Changed: GP1's Blur Mode now defaults to Remastered**, as Weapons of Justice already did.
  * The default is in `src/config_schema.inc` and the template `config/GPoliceNative.ini`.
  * Below OpenGL 3.0 and on the legacy renderer the row is greyed out and the game draws Off, as before. The legacy profile template `config/GPoliceLegacy.ini` keeps `off`, the setting a player gets there.
  * A settings file that names `BlurMode` keeps its value. The player's own `build/GPoliceNative.ini` was not read or changed, so it keeps whatever it names. [Flight blur (reference)](HISTORICAL-REFERENCES.md#ref-352266561480)
* **Kept off, with reasons:**
  * `[Resources] Enabled`: no override pack has been made, and without one it changes nothing.
  * The hidden abandoned soft shadows: retired by the user on 10 December 2026.
  * `[Diagnostics] AttractLog`: a diagnostic log.
  * Unlocked draw distance and the other preset-owned quality options: the presets set them, and the template stays the Medium preset.
  * V-Sync: a player preference.
* **The GPU frame limit stays on by default.** This answers the question left on 12 December ([frame limit](RENDER-THREAD.md#gpu-frame-limit)).
* **Harnesses.** `scripts/bench_shadows.py` writes `BlurMode = off` unless a mode or `--ini` names it, and `scripts/verify_attract.py` writes `off`. Flights and attract checks therefore stay comparable with earlier ones. The private sweep's Max case already names `remastered` and its presets name `off`, so those flights are unaffected.

**Roadmap.** The remaining optimisations without an item of their own each have one now: a native model face loop (`489158`), the render thread's vertex streams written straight into its ring, two native costs (the corner calculation and receiver owner changes), and GPU post-processing at 4K. The review points at them and records the frame-limit decision ([roadmap (reference)](HISTORICAL-REFERENCES.md#ref-f56270895376)).

**Players.** Built with `gp1/.local/release-20261213/build-both.sh` in the offline build environment from the working tree at `2fcdd5e`, before committing. The source fingerprint over `gp1/src gp1/tests gp1/CMakeLists.txt gp1/config gp1/scripts` is `19f4499b66d0da82`.

| Player | SHA-256 |
| --- | --- |
| x86-64 | `a31b28f06897f518aa0a0e60656f53247d2080d0f19b21da0aabacc1d4e5ab7d` |
| i686 | `c723f99734bc6530269e92ad7d7dc750fe058773deea03a62eb67c1416034613` |

Weapons of Justice was rebuilt from the current source with the kit's `build-woj.sh`, with the build folder bound where its installed players were built. The result was its installed players byte for byte: x86-64 `d5618e62…` and i686 `cc9526ea…`. They are therefore the latest and were left in place.

**Checks** (kept minimal):
* **CTest.** 132 of 140 on both builds. The eight failures are the known ones: optional-resource-overrides, native-mouse-menu-integration, native-mouse-original-hit-testing, verified-oem-callback-integration, menu-fonts-pack, hud-phosphor-art, native-haze-pixels and native-graphics-capabilities-original.
* **Flights.** One flight per build of the T43 city route at Max, 1920 × 1080, with the kit's `check.sh`. The frame logs are identical to the frame-limit players' flights of 12 December, frame for frame:
  * x86-64 `r64-hd` against `f64-hd-on-2`: 2,835 frames;
  * i686 `r32-hd` against `f32-hd-on`: 2,837 frames.

  The logs show the frame limit, the render thread and the receiver thread on automatically. No timing was measured, because a build was compiling during the flights.
* **Disc.** English PC OEM v1.19.2 prepared image `26102bf8…`.

**Installed** at 00:39 in `gp1/build/gpolice-native` and `gp1/build32/gpolice-native`, by copying the checked kit players. They replace `5e41188b…` and `19e37d49…`, which are kept in `gp1/.local/release-20261213/previous/`. The settings file `gp1/build/GPoliceNative.ini` was not read or changed (same size, last changed 10:28 on 12 December). The desktop launchers on this machine start the checkout's players, so they now start these. The local Beta 2 installation named in the checkpoint is not on this computer and was not touched.

**Rule.** The blur default changes the picture on purpose, as an existing menu option. The frame-limit and optimisation changes were checked under the [optimisation rule](DEVELOPMENT.md#optimisation-rule) when they were built. Where the blur cannot run, the existing greying out and Off fallback with its logged reason apply (point 2).

**Committed** on `beta-3` with all pending work in both games, including the Beta 2 installation notes written in another session.

<a id="gpu-frame-limit"></a>
## 12 December 2026 · The 4K freeze explained, and a GPU frame limit that removes it; stage A3 prepared; not installed

*(13 December 2026: committed, installed and kept on by default; [record](#defaults-on-20261213).)*

**Request.** The user asked: "look into the 4k freeze but keep tests minimal, then prep for stage a3 and do some initial investigation". Work on `beta-3` at `def6086` in the main checkout, uncommitted. *(At 23:48 another session's docs-only commit moved `beta-3` on. As first made (`2deda59`) it took this entry's lines in `gp1/README.md` and `ROADMAP.md`; at 23:57 it was amended to `2fcdd5e` without them, so everything in this entry is uncommitted. The source fingerprint is the same at `2fcdd5e`.)* Private kit: `gp1/.local/freeze-4k-20261212/` (copies of the GPU-buffers kit's tools; new: `build-both.sh`, `build-diag.sh`, `freeze-flights.sh`, `hd-check*.sh`, `last-flights.sh`, `ctest-both.sh`, `pace.py`, `a3_profile.py`, `diag-a3.patch`). [Guide: the GPU frame limit](RENDER-THREAD.md#gpu-frame-limit) · [Guide: stage A3 preparation](GPU-RESIDENT-GEOMETRY.md#stage-a3-preparation)

**Finding.** The long frame at `city-turn` frame 828 at 4K, and the shorter ones every 3 seconds or so after it, are not a job of their own. In the offscreen test window the swap never waits for the GPU, and at 4K the GPU is now slower than the game in light views, so up to 131 swapped frames (x86-64) wait unfinished on the GPU. A texture creation's `glGenerateMipmap` then waits for all of them. The stall follows the CPU's lead, not the screen: 1.15–1.19 s with the render thread on and 0.66–0.75 s off on x86-64, 0.66–0.81 s and 0.34–0.35 s on i686. The [render-thread guide](RENDER-THREAD.md#4k) had named the call earlier the same day.

**Change.**
* [render_queue.inc](../src/render/render_queue.inc): the GPU frame limit. After each swap a fence; the thread that owns the context waits for the fence of the frame `GP_GPU_FRAMES` swaps earlier (`auto` = 2; `0`/`off` = no fences; `1`–`3`). `GP_GPU_FRAMES_STATS=1` reports the deepest backlog and the waits every ten seconds, with the limit on or off. Called from `exec_swap` (render thread) and from both direct swaps in `queue_swap`. Off, with a log line, without OpenGL 3.2 or `GL_ARB_sync`, or after a fence fails or takes over 5 s.
* [native_render.c](../src/render/native_render.c): `gpu_frames_open()` before `queue_start()` in `gp_render_open` (both renderers), `gpu_frames_close()` after `queue_stop()` in `gp_render_close`. [native_render.h](../src/render/native_render.h): the present sample's `swap_end` comment.
* [CMakeLists.txt](../CMakeLists.txt): `native-batch-pixels-gpu-frames` and `legacy-render-pixels-gpu-frames`, the two pixel fixtures with the render thread on, a limit of one frame and the statistics, through core sync objects and through `GL_ARB_sync` on the 1.4 legacy context.

**Players** (built with the kit's `build.sh 64|32 frame-64|frame-32 all` in the offline build environment, not installed; source fingerprint `git diff -- gp1/src gp1/tests gp1/CMakeLists.txt | sha256sum` at `def6086` starts `05de23e4a87ec0a5`):

| Build | SHA-256 |
| --- | --- |
| x86-64 `players/frame-64` | `f1a0bdca17445bc5ef761685942cc7a7a75e032a0480e2ccb5fb5a8cd096cc72` |
| i686 `players/frame-32` | `b0f0219b32add07e3fac7034879ee3272b99baac618b7c41e7358c769ffa5dfc` |

**Verification.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…`. Every flight: `fly.py NAME max PLAYER bits=64|32 [size=3840x2160] route=routes/t43-city.txt ini=Overlay.ShowFPS=false [env=…]`, that is `scripts/bench_shadows.py run --mode hard --step-ms 7`, Max settings, private HOME, XDG tree, INI and saves, SDL offscreen video on the GTX 1660 SUPER (NVIDIA 580.196.07), dummy audio, CPUs 3–5 and 9–11. Input: the route's own sequence (Return through the menu until the game starts, the intro and the load while hovering, then hold D for 12 s in `city-turn`, release, 8 s in `city-ahead`, quit). One flight per case, run by `freeze-flights.sh`, then `hd-check.sh`, `hd-check2.sh`, `hd-check3.sh` and `last-flights.sh` for the 1080p cost. Captures: route `routes/t43-city-cap.txt` with `env=GP_BENCH_CAPTURE_DIR=captures/c-…`.

| Flight | Player, size, switches | `city-turn` / `city-ahead` FPS | Longest city frame | Frame log |
| --- | --- | --- | ---: | --- |
| `f64-uhd-off-stats` | x86-64, 4K, `GP_GPU_FRAMES=0 GP_GPU_FRAMES_STATS=1` | 87.0 / 61.3 | 1,475 ms (flagged) | = `g64-uhd-tauto-1` |
| `f64-uhd-on` | x86-64, 4K | 80.5 / 65.3 | 56 ms | = `g64-uhd-tauto-1` |
| `f64-uhd-t0` | x86-64, 4K, `GP_RENDER_THREAD=0` | 78.2 / 57.0 | 41 ms | = `g64-uhd-tauto-1` |
| `f32-uhd-off-stats` | i686, 4K, `GP_GPU_FRAMES=0 GP_GPU_FRAMES_STATS=1` | 78.5 / 48.8 | 732 ms | = `g32-uhd-tauto-1` |
| `f32-uhd-on` | i686, 4K | 74.3 / 50.9 | 42 ms | = `g32-uhd-tauto-1`, = `f64-uhd-on` |
| `f32-uhd-t0` | i686, 4K, `GP_RENDER_THREAD=0` | 61.9 / 37.2 | 38 ms | = `g32-uhd-tauto-1` |
| `c-base-64` | installed x86-64 `5e41188b…`, 4K, capture route | 85.1 / 60.6 | 1,002 ms (flagged) | |
| `c-frame-64` | x86-64, 4K, capture route | 81.7 / 64.6 | 67 ms | = `c-base-64` |
| `f64-hd-on`, `f64-hd-on-2` | x86-64, 1080p | 119.5, 118.9 / 64.6, 66.2 | 19 ms | = `g64-rt-1-1`, = `b64-hd` |
| `f64-hd-on-stats` | x86-64, 1080p, `GP_GPU_FRAMES_STATS=1` | 121.2 / 66.1 | 22 ms | = `g64-rt-1-1` |
| `f64-hd-off-stats` | x86-64, 1080p, `GP_GPU_FRAMES=0 GP_GPU_FRAMES_STATS=1` | 121.7 / 65.0 | 27 ms | = `g64-rt-1-1` |
| `f64-hd-off` | x86-64, 1080p, `GP_GPU_FRAMES=0` | 121.3 / 67.6 | 25 ms | = `g64-rt-1-1` |
| `b64-hd`, `b64-hd-2` | installed x86-64 `5e41188b…`, 1080p | 123.6, 123.1 / 68.2, 66.5 | 28 ms | |
| `f32-hd-on` | i686, 1080p | 89.0 / 49.6 | 26 ms | = `f64-hd-on` |
| `f32-hd-on-stats` | i686, 1080p, `GP_GPU_FRAMES_STATS=1` | 89.4 / 50.4 | 36 ms | = `b32-hd` |
| `b32-hd` | installed i686 `19e37d49…`, 1080p | 90.8 / 50.5 | 27 ms | = `g32-rt-1-1` |
| `a3-count` | counting player `9494f341…` (x86-64: the limit plus `diag-a3.patch`), 1080p, `GP_A3_COUNT=1` | 122.6 / 66.7 | 18 ms | = `g64-rt-1-1` |
Baselines: the installed players' acceptance flights from earlier the same day, in `gp1/.local/gpu-buffers-20261212/flights/` (`g64-uhd-tauto-0/1`, `g64-uhd-t0-0/1`, `g32-uhd-*`, `g64-rt-1-1…4`, `g32-rt-1-1…4`). Comparisons: `pace.py` (FPS, work, swap and `shown_ms`, frames over 40 ms, longest frame), `compare_frames.py`, and for the pair `where_diff.py` and `compare_caps.py`.

* **Backlog** (`[gpu-frames] window` lines). Limit off, 4K: deepest 131 and 77 in the `city-turn` windows on x86-64, 63 and 57 on i686, and the ring's 256 in the menu and loading windows. Limit on, 1080p: deepest 1–2 in every city window, `waited_ms/frame=0.000`.
* **4K, against the installed flights:** longest city frame 38–56 ms instead of 0.34–1.48 s; `city-ahead` −1 to +7 %; `city-turn` −3 to −13 % (−4 to −8 % against this session's flights without the limit). `shown_ms` in `city-turn` with the render thread on: x86-64 5.6–7.0 → 2.7 ms, i686 5.6–6.3 → 3.5 ms.
* **1080p:** the limit never waits in the city. `city-ahead` overlaps throughout. In `city-turn` the new x86-64 player is 1–3 % below the installed one with or without fences, so that is the build or the spread, not the limit's wait. i686: the limit 89.0 and 89.4 / 49.6 and 50.4 FPS, the installed player 90.8 / 50.5 in this session (92.1–94.6 / 51.2–52.6 earlier); deepest backlog 1–2 in the city windows and no wait. The counting player, which carries the limit, ran 122.6 / 66.7, level with the installed x86-64 player.
* **Pictures** (`captures/c-base-64` against `captures/c-frame-64`, Max, MSAA 4×): `turn-a`, `turn-b` and `turn-c` identical; `ahead-a` 5 pixels and `ahead-b` 8 pixels, one step in green only, on HUD-green pixels of row 456, the bottom row of the known HUD-ring band scaled to 4K. No world pixel differs. Frame logs identical over 2,844 frames.
* **CTest** (`ctest-both.sh`, logs `ctest-frame-64.log` and `ctest-frame-32.log`): 132 of 140 on both builds, the known eight failures (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). The two new fixtures pass on both builds; run verbosely, they log `[gpu-frames] at most 1 frame on the GPU after a swap (GP_GPU_FRAMES); statistics on`, on OpenGL 4.5 (llvmpipe) and on the 1.4 legacy context.
* **A media transcoder** was running on the workstation through this session's flights, so their absolute figures are slightly lower than earlier ones; same-session pairs are the fair comparison.

**Rule.** Pictures: the same drawing calls; the capture pair and the frame logs confirm it. Every system: one path for both builds and renderers; without sync objects the limit is off and logged. Effect: it removes the freezes wherever the GPU is the slower side and never waits where the CPU is (1080p); at 4K it lowers the offscreen `city-turn` average, which relied on an unbounded queue. Keeping it on by default is the user's decision.

**Not done.** A real window (where the driver's own swap throttle applies), the T43, more than one flight per case at 4K, and a capture pair on i686. Not installed, not committed.

**Stage A3, prepared** (research and a plan; nothing kept). Profile reading of `gp1/.local/gpu-buffers-20261212/flights/prof-recvg64g-on` with the kit's `a3_profile.py`; static reading of the lifted `48866C` (`generated/recomp_0086.c`); one counting flight of a private player built from `diag-a3.patch` (`9494f341…`, built by the kit's `build-diag.sh 64 diag-a3-64` from `diag-src`, a copy of `gp1/src` with `diag-a3.patch` (`be0b6948…`) applied, bound over `gp1/src` inside the build environment; flight `a3-count` at 1080p with `env=GP_A3_COUNT=1`). The patch was reverted from the working tree before CTest and the counting build, and the source fingerprint is back to `05de23e4a87ec0a5`. Findings and the recommended plan are in [the guide](GPU-RESIDENT-GEOMETRY.md#stage-a3-preparation).

<a id="receiver-thread"></a>
## 12 December 2026 · Shadow-receiver capture on a worker thread, on by default with three or more CPUs; accepted on the final players; installed at 22:27 and committed

**Request.** After the assessment of the output side ("Yes, assess it"), which recommended moving shadow-receiver capture to one worker thread, the user said "Yes, build it". The brief asked for a switch on with at least two CPUs, an oracle, captures in every anti-aliasing mode on both builds and both renderers, identical frame logs, and timing at 1080p and 4K with the render thread on and off and with the game limited to two CPUs. Measured, two CPUs gave no gain, so the automatic setting needs three ([why](GPU-RESIDENT-GEOMETRY.md#receiver-thread-timing)). [Guide](GPU-RESIDENT-GEOMETRY.md#receiver-thread)

**Change** (on `beta-3` at `ef30e58`, on top of the uncommitted resident runs; uncommitted).
* [native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c):
  - The steps that change a set (`begin`, `begin_scene`, `owner`, `exclude`, `add_pair`) became inline `*_now` functions. The public functions queue them into an 8 MiB ordered ring that one worker thread, `gp-receivers`, runs in order. Every reading function waits for the queue first (`drain`).
  - Faces are queued compactly, steps are handed over in 64 KiB batches, and each side's fields have their own cache line. *(Corrected about 22:20: the worker also reads the ring's address and the spin count from a game-thread line. The profile shows no cost there, so only the source comment changed; see the status below.)*
  - Repeated owners are skipped. Owner and exclude steps run directly when the game thread last saw the queue idle.
  - The worker copies the game thread's MXCSR. With fewer than three CPUs there is no spinning.
  - `GP_RECEIVER_THREAD` (auto, on, off; auto counts the process's CPU affinity) and `GP_RECEIVER_ORACLE=1` (an inline twin per set, compared field by field at every read after new steps).
  - `gp_native_shadow_surfaces_thread_configure`, `_thread_stop` and `_thread_counts` ([header](../src/render/shadows/native_shadow_surfaces.h)).
* [native_shadow_live.c](../src/render/shadows/native_shadow_live.c): configures the worker before creating the sets, stops it after destroying them.
* [tests/native_shadow_surfaces.c](../tests/native_shadow_surfaces.c): `receiver_thread()`, worker with oracle against inline over 120 random frames. [CMakeLists.txt](../CMakeLists.txt): `pthread` for the seven test programs that compile the receiver module.

**Status (about 22:20).** The user said "resume". The final players were rebuilt from the unchanged source (fingerprint `9820d97f5c61383a`) and came out byte-identical. They then passed the full acceptance (flights `g64-*` and `g32-*`) and a game-thread profile (`prof-recvg64g-on`); the results are under Verification below.
- The profile showed that a source comment was wrong: it said a queued step touches no line the worker reads. The comment was corrected without changing the line count, and both players rebuilt byte-identical (`5e41188b…`, `19e37d49…`).
- The source fingerprint is now `b35e9f3e3b5fb763` (`git diff -- gp1/src gp1/tests gp1/CMakeLists.txt | sha256sum`, at `ef30e58`).
- Not installed and not committed. *(Installed at 22:27, then committed at 22:30; see below.)*

<a id="installed-20261212c"></a>
**Installed (22:27).** The user said "Yes, install both". From the shared root, `BUILD_JOBS=10 tools/build-offline gp1` and `BUILD_JOBS=10 tools/build-offline gp1 --32` built the working tree (fingerprint `b35e9f3e3b5fb763`, at `ef30e58`). Logs: `install-recv-64.log` and `install-recv-32.log` in the kit. The command ran outside the command sandbox.

| Installed file | SHA-256 | Replaces |
| --- | --- | --- |
| `gp1/build/gpolice-native` (22:26) | `5e41188b9b403c4907914dbbdf088df08c2067e29e9766ca60566c3f60f18023` | `1b687e3a…` (10:23) |
| `gp1/build32/gpolice-native` (22:27) | `19e37d493d5de49e21f1fed7febc9be592a3fe0d6dcd7d643054b2f97ff4b4a2` | `bd6b354b…` (10:43) |

- Both are byte for byte the `recvg` kit players that passed the acceptance below. They carry resident runs and the receiver thread, both on by default, on top of the 10:43 render-thread players.
- The settings file `gp1/build/GPoliceNative.ini` was not read or changed: same size, last changed 10:28.
- The replaced players remain in `gp1/.local/render-thread-20261212/rt6-64p` and `rt6-32p`.
- Not committed. *(Committed at 22:30 on `beta-3` at the user's request ("Yes, commit GP1 work"), together with resident runs and the GP1 docs.)*
- Desktop play with the installed players has not been tested here; the user tests changes themselves.

*Earlier status, kept for the record:* **(about 20:10)** Paused at the user's request ("pause cleanly"). The final players are built, pass CTest and the receiver unit test, and are kept in the kit. Their acceptance flights have not run; the flights below ran on the players just before them, which differ only in the idle check (`queue_idle` loaded the worker's position; the final form uses the game thread's copy). The remaining steps are in [the handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01).

**Players.** Kit `gp1/.local/gpu-buffers-20261212/` (build folders `recv-64`, `recv-32`; copies under `players/`). Builds and flights ran outside the command sandbox.

| Name | x86-64 | i686 | What it holds |
| --- | --- | --- | --- |
| **`recvg`** (final) | **`5e41188b9b403c4907914dbbdf088df08c2067e29e9766ca60566c3f60f18023`** | **`19e37d493d5de49e21f1fed7febc9be592a3fe0d6dcd7d643054b2f97ff4b4a2`** | the final sources; CTest and the unit test, then *(about 22:20)* the full acceptance (`recv-accept.sh` again, flights `g64-*` and `g32-*`) and the profile `prof-recvg64g-on`; rebuilt byte-identical after the comment correction |
| `recvf` | `0c365fafdd3164fd070c27b9936130bed86c1ba7975f1721ff9cc465f75cf18e` | `fb0e8c711688ec5ab7377d6a7891940b0fd424498c5dee87cd102b94f5a7ab37` | three-CPU rule, idle check loading the worker's position; the full acceptance (`recv-accept.sh`, flights `a64-*`, `a32-*`) and a profile |
| no spinning, two-CPU rule | `7e1bd998…` | `f956325a…` | two-CPU and 1080p timing (`recv-final.sh`), three-CPU timing (`fcpu3-*`), the MSAA 4× rerun |
| compact faces, two-CPU rule | `10dd7b0b…` | `fe9319ae…` | the first acceptance queue (`recv-queue.sh`, flights `rt*`, `rpic-*`, `rgl21-*`, `rorc-*`, `rnothread-*`, `rcpu2-*`, `rcpu1-*`, `ruhd-*`) |
| earlier forms | `24c241d1…`, `f3e660c8…`, `2fe656e8…` | `29e88cff…` | first version (slower), batches, compact faces ([history](GPU-RESIDENT-GEOMETRY.md#receiver-thread-history)) |
| installed, unchanged *(replaced at 22:27 by `recvg`; [install](#installed-20261212c))* | `1b687e3a…` | `bd6b354b…` | the render thread (10:43), in this checkout's `build` and `build32`. The Beta 2 installation recorded above runs the resident-runs player `777269bc…`, which does not include this change |

**Verification.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…` (every `result.json`). Development PC: Ryzen 5 3600, GTX 1660 SUPER. Flights: `fly.py NAME max PLAYER [bits=32] [size=3840x2160] [cpus=3-5|3-4|3] route=routes/t43-city.txt|t43-city-cap.txt ini=Overlay.ShowFPS=false env=GP_RECEIVER_THREAD=0|auto [env=GP_RENDER_THREAD=0] [env=GP_RECEIVER_ORACLE=1] [env=GP_BENCH_CAPTURE_DIR=…] [ini=Graphics.AntiAliasing=msaa4|msaa2|smaa|off] [ini=Native.OpenGLVersion=2.1]` (private HOME, XDG_CONFIG_HOME, INI and saves per flight, offscreen video, dummy audio, the fixed 7 ms game clock, cores 3–5 and 9–11 unless `cpus` is given). Read with `work_report.py`, `compare_caps.py`, `where_diff.py` and `compare_frames.py`. The profile flight is `MODES=on ./prof.sh players/recvg-64/gpolice-native recvg64g`, read with `dump_world.py` and `pcs.py`.

**Final players, about 22:20** (`5e41188b…` and `19e37d49…`, flights `g64-*` and `g32-*`):
* **Timing** ([table](GPU-RESIDENT-GEOMETRY.md#receiver-thread-timing)), 1080p, render thread on, four flights a side:
  - x86-64: `city-turn` 8.48 → 8.08 ms, `city-ahead` 15.64 → 14.94 ms (about 63.9 → 66.9 FPS);
  - i686: 11.01 → 10.67 and 20.28 → 19.28 ms (about 49.3 → 51.9 FPS).
  - Every other case gains too, by 0.22–1.17 ms a frame (1.9–6.7 %): render thread off, 4K with the render thread on and off, the legacy renderer, and three CPUs.
  - With two CPUs the automatic setting leaves the worker off; the log says so.
* **Oracle:** 162,000 reads, 324,000 sets and 810,025,772 receivers on each build, no difference.
* **Pictures.** SMAA and off are identical worker off and on, on both builds; MSAA 4× shows only the HUD-ring noise. Across all eight MSAA 2× captures of these and the earlier players, three pixels outside the HUD band differ by one step. They change in worker-off and worker-on flights alike, so they are run-to-run noise ([checks](GPU-RESIDENT-GEOMETRY.md#receiver-thread-checks)).
* **Frame logs** identical in every pair: 1080p, three CPUs, render thread off, two CPUs, the oracle, the 4K group, the legacy-renderer pair, the capture flights, between the builds, against the earlier players, and the profile flight.
* **CTest** 130 of 138 on both builds, the known eight; the receiver unit test passes on both.
* **Profile** (x86-64, `city-ahead`, 15.17 ms a frame): 0.31 ms queuing faces, 0.22 ms in owner changes (unchanged, so the first idle check's load was not the cost), 0.10 ms waiting for the worker, 0.07 ms in `capture_surface` and 0.07 ms waking the worker ([limits](GPU-RESIDENT-GEOMETRY.md#receiver-thread-limits)).
* **4K.** The pre-existing long frame at `city-turn` frame 828 recurs: 1.15–1.19 s on x86-64 (flagged by the bench script), 0.66–0.81 s on i686. It is not investigated here.

**Earlier players, about 20:10:**
* **Timing** ([table](GPU-RESIDENT-GEOMETRY.md#receiver-thread-timing)), 1080p, render thread on, work per frame: x86-64 `city-turn` 8.52 → 8.08 ms, `city-ahead` 15.55 → 14.99 ms (about 64.3 → 66.7 FPS); i686, four flights a side, 11.16 → 10.74 and 20.30 → 19.80 ms. Gains also with the render thread off, at 4K, on the legacy renderer and with three CPUs on both builds. Two CPUs gave a loss in one view on both builds, with and without spinning, so the automatic setting needs three CPUs; with two the worker is off (`a64-cpu2-auto`, `a32-cpu2-auto`).
* **Oracle** (`GP_RECEIVER_ORACLE=1`): no difference on either build in 324,000 sets and about 810 million receivers.
* **Pictures** in every anti-aliasing mode on both builds: identical or the known one-step HUD-ring noise. There was one extra i686 MSAA 2× world pixel, one step. It was traced to the worker-off flight as run-to-run noise ([checks](GPU-RESIDENT-GEOMETRY.md#receiver-thread-checks)). An earlier x86-64 MSAA 4× pair differed everywhere because its worker-off flight took a different path from frame 1; the rerun matched.
* **Frame logs** identical in every off/on pair, with the legacy renderer on both builds and between the builds.
* **CTest** (`sbx.sh 64|32 recv-64|recv-32 [LD_LIBRARY_PATH=…] -- ctest --test-dir /work/.local/build64|32 --output-on-failure -j6`): 130 of 138 on both builds, the known eight environment failures, for every player in the table; `native-shadow-surfaces`, `native-shadow-live` and the other shadow tests pass with the worker on and off.
* **Not measured:** the T43 (testing deferred); the final players' flights *(run about 22:20; see above)*.

**How the optimisation rule is met.** The sets are bit for bit what the inline steps build (oracle), so the pictures and frame logs are the same. There is one path for both builds and both renderers; with fewer than three CPUs the unchanged inline path runs, which is the same code, not a reduced variant. The gain comes from using a spare CPU, measured on both builds at 1080p and 4K, with the render thread on and off, on the legacy renderer and with three CPUs. Where no CPU is spare it is not used, because there it measured no gain. [Rule](GPU-RESIDENT-GEOMETRY.md#receiver-thread-rule)

<a id="resident-runs"></a>
## 12 December 2026 · Rewrite 3's GPU buffers step: measured, then built as resident runs on the CPU side, on by default; not installed

*(Later on 12 December 2026: installed at 22:27 in this checkout's `build` and `build32`, together with the receiver thread, and committed with it at 22:30; [install](#installed-20261212c).)*

**Request.** "lets do the GPU buffer step, open a new thread for it"; during the work "pause everything cleanly", and later "resume the GPU buffer step". The parent session's brief: texture coordinates and fan indices resident per shape, positions and colour streamed per corner, one draw per run of identical state, no shader change; keep it only with a measured general gain on both builds, otherwise stop with a measured reason; a switch to turn it off; oracles, captures per anti-aliasing mode on both builds and both renderers, frame logs, CTest, 1080p and 4K timing with the render thread on and off. Not to replace the installed players or commit. Later the user asked to check that MSAA and SMAA come before the HUD, and then to leave that alone (below).

**Measured first** (x86-64 `1b687e3a…`, the installed player; Max, 1,920 × 1,080, fixed clock, the T43 city route, `city-ahead`). [Guide](GPU-RESIDENT-GEOMETRY.md#why-not-gpu-buffers)
* A profile of the game thread with the render thread on: 17.09 ms of work a frame; the renderer's submission 2.81 ms; the resident cells' per-face submission 4.30 ms (shadow receivers 1.27 ms of it). The kit's stack sampler (`stack64.so`) records nothing while the render thread runs (it samples the thread that swaps, and SDL's threads block `SIGPROF`); `profiler/stack-game.c` (`cd3d38d7…`) samples the game thread on its own CPU clock.
* A private diagnostic player (`diag-64`, `52e24141…`, built from `diag-batches.patch` and then removed from the source) counted how resident faces fall into draws: per frame 24,753 packets, 7,093 draws, 17,000 resident faces; 18 % in a draw of one cell alone, 63 % in 217 draws shared with other cells, 19 % in 22 draws shared with other faces.
* **Decision: no per-shape buffers on the graphics card.** They need each cell's own attribute offsets and so each cell's own draws, which raises the draw count (forbidden by the frame-log check) or leaves the 82 % that share draws on the current path; the bytes saved are small (texture coordinates are 8 of a corner's 28 bytes).

**Change** (on `beta-3` at `ef30e58`; uncommitted). Resident runs: a city cell's consecutive faces with the same callback, texture object, record, slot and opacity are submitted together, after their guest steps, with the per-face bookkeeping done once a run and everything else per face. [Guide](GPU-RESIDENT-GEOMETRY.md#resident-runs)
* [resident_world_draw.c](../src/render/resident_world_draw.c): `face_draw` split into `face_begin` and `face_end`; `face_run` and `run_flush`; an object takes runs only when no back-edge hand-over can fall due inside it; a face whose identity is not in the memo is drawn alone, and the object continues face by face only if that lookup ran guest code; `GP_RESIDENT_RUNS` (default on; `GP_ENGINE_PERF=1` and `GP_EFFECT_TRACE` keep per-face submission); `run_objects`, `run_calls`, `run_faces`, `run_alone` and `per_face_objects` in the 1,000-pass line.
* [engine_bridge.c](../src/render/engine_bridge.c): `gp_native_engine_textured_run()` (identity and material words once a run, each face's material events in order, groups of equal post-event state and fog visibility, one guest-mirror commit after the last face; under `GP_MATERIAL_ORACLE=1` every run face's own material is resolved and compared with its group's) and `gp_native_engine_identity_ready()`.
* [engine_live_material.c](../src/render/engine_live_material.c): `draw()` split into `draw_material()` and `observe()`; `gp_native_material_projected()`, `gp_native_material_draw_projected_fans()`, `gp_native_material_effect_trace()`.
* [native_render.c](../src/render/native_render.c): `gp_render_draw_fans()` ([native_render.h](../src/render/native_render.h)), with `draw_packet()` split after the ground-texture substitution. [engine_textured_variants.h](../src/render/engine_textured_variants.h): `gp_engine_run_face`.
* Tests: [native_batch_pixels.c](../tests/native_batch_pixels.c) (runs of fans against one draw per face), [native_depth_layers.c](../tests/native_depth_layers.c) (a group's material and receivers), stand-ins in [native_material_commit.c](../tests/native_material_commit.c) and [native_live_material_stubs.c](../tests/native_live_material_stubs.c).

**Players.** Kit: `gp1/.local/gpu-buffers-20261212/` (`build.sh 64|32 NAME [all]`, `sbx.sh`, `ab.sh`, `queue-check.sh`, `gpu-fixtures.sh`, `fly.py`, `compare_caps.py`, `compare_frames.py`, `where_diff.py`, `work_report.py`, `flight_report.py`; copies under `players/`). Builds and flights ran outside the command sandbox, which blocks the build environment's namespaces and the GPU.

| Name | x86-64 | i686 | What it holds |
| --- | --- | --- | --- |
| **`runs`** (build folders `runs-64`, `runs-32`) | **`777269bc5c476d870737570b604c20d022ed60c5412c3b7be063b1ced4a40739`** | **`0abef8e2b77f6ec0e72cae6b2bfbfc5c02b571b6a4fd6f81c6f1fadf804f4b2c`** | the final sources; every check below except the first oracle flight |
| first prototype | `9486a53909be460933b140cce7e69f351b967d8a054a33d94e120c1094225b5e` | — | before faces drawn alone could continue in runs; one material-oracle flight |
| installed, unchanged | `1b687e3a…` | `bd6b354b…` | the render thread (10:43) |

**Verification.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…` (every `result.json`). Development PC: Ryzen 5 3600, GTX 1660 SUPER. Flights: `fly.py NAME max PLAYER [bits=32] [size=3840x2160] route=routes/t43-city.txt|t43-city-cap.txt ini=Overlay.ShowFPS=false [env=GP_RESIDENT_RUNS=0] [env=GP_RENDER_THREAD=0] [env=GP_BENCH_CAPTURE_DIR=…] [ini=Graphics.AntiAliasing=…|ini=Native.OpenGLVersion=2.1]`, which runs `scripts/bench_shadows.py run` with a 7 ms fixed step, a private HOME, XDG tree, INI and saves, dummy audio and an offscreen window, pinned to cores 3–5 and 9–11.
* **Timing, 1080p, render thread on, two flights a side alternating (`ab.sh`):** x86-64 `city-turn` 9.46 → 8.49 ms (105.7 → 117.8 FPS), `city-ahead` 17.31 → 15.57 ms (57.8 → 64.2); i686 12.44 → 11.10 ms (80.4 → 90.0) and 23.39 → 20.52 ms (42.8 → 48.7). Render thread off, two a side: x86-64 10.48 → 9.67 and 19.29 → 17.53 ms, i686 15.90 → 14.64 and 29.85 → 26.91 ms. 4K and the legacy renderer, one a side: [table](GPU-RESIDENT-GEOMETRY.md#resident-runs-timing).
* **Runs taken:** 99.3 % of the route's 44,477,888 resident faces, 5.5 faces a run call.
* **Pictures** (`queue-check.sh`, one flight a side per mode and build): MSAA 2×, SMAA and off byte-identical on both builds; MSAA 4× only one-step HUD-ring noise in the known band (`where_diff.py`: x86-64 7 and 6 pixels, i686 3 and 14). Frame logs identical in every off/on pair, including 4K, the render thread off and the legacy renderer on both builds, and between the builds.
* **Oracles:** `GP_MATERIAL_ORACLE=1 GP_FACES_ORACLE=1` on both builds and `GP_MATERIAL_ORACLE=1` on the first prototype: no difference. `GP_RESIDENT_ORACLE=1` on both builds: no face, end-state, stack, callback-state or back-edge difference; the known 4 first-use cache-list cells and 2 changes below the stack, as in Rewrite 3's completion flights.
* **CTest** (`sbx.sh 64|32 runs-64|runs-32 [LD_LIBRARY_PATH=…] -- ctest --test-dir /work/.local/build64|32 --output-on-failure -j6`): 130 of 138 on both builds; the 8 failures are the known environment ones listed in [the render thread's record](#render-thread). `render-queue-generated`, `native-batch-pixels` and `native-depth-layers` pass. The kit's `ctest.sh` sets SDL's dummy video driver, where four more pixel tests cannot open a window.
* **GPU pixel fixtures** (`gpu-fixtures.sh`, the host's NVIDIA driver, offscreen, private HOME): eight programs, `native-batch-pixels` included, pass with the render thread off, on and in place on both builds.

**How the optimisation rule is met.** Same pictures: no world pixel differs and the frame logs are identical, because the renderer receives the same packets in the same order. One path for both builds and both renderers, with no reduced variant. The gain removes per-face bookkeeping every system does, measured on both builds at 1080p and 4K, with the render thread on and off and on the legacy renderer; the T43 is not measured (testing deferred). [Details](GPU-RESIDENT-GEOMETRY.md#resident-runs-rule)

**MSAA, SMAA and the HUD** (checked by reading the source at the user's request; no change made, at the user's request). In the modern renderer the HUD's phosphor draws, bracketed by `gp_render_hud_scope()` hooks that [integrate_hud_phosphor.py](../scripts/integrate_hud_phosphor.py) adds, and the HUD layout pass ([hud_layout.inc](../src/render/hud_layout.inc)) draw into the same frame target as the world. `gp_render_end()` then resolves MSAA and applies SMAA to the whole frame, so both anti-aliasing methods cover the HUD. Drawing the HUD after them would change HUD pixels and was expected, not measured, to make no noticeable difference to the frame rate; the user chose to leave it.

**Profile after runs** (at the user's request, "Yes, profile it", after a recommendation to profile before choosing the next speed-up). `MODES=on ./prof.sh players/runs-64/gpolice-native runs64g` (flight `prof-runs64g-on`: the T43 city route, Max, 1080p, render thread on, sampler `stackgame64.so` `fdb9037d…` built from `profiler/stack-game.c` `cd3d38d7…`), read with `dump_world.py`, `under2.py` and `libc_callers.py` for `city-ahead` (1,121 frames, 8,834 samples). Game-thread work 17.09 → 15.76 ms a frame against the pre-runs profile; the resident cells' faces 7.10 → 5.80 ms, of which corner prediction 2.24, shadow receivers 1.27 and the renderer's run submission 1.00. Models (`487988`) are unchanged at 5.63 ms and, with the cells' clipping faces, now the largest block runs have not reached: their faces cost nearly three times a resident face, because the lifted loop `489158` runs guest code between them. [Table](GPU-RESIDENT-GEOMETRY.md#resident-runs-profile)

**Runs for model faces, looked into and not built** (at the user's request, "Yes, look into it"). [Guide](GPU-RESIDENT-GEOMETRY.md#model-runs)
* **Static audit.** `generated/` reads or writes the material mirror `57963C`–`579648` only in the polygon callbacks and material routines (`494A18`–`4A0BFC`) and `4A6900`–`4A703D`; never in `489158`, `48866C`, `489434`, `487988` or `4875B8`.
* **Counting player.** `diag-model-runs.patch` (kit) was applied to the working tree, built as x86-64 `b908aa14a12a31b60e792dd7312a4051b93279f282ae0c1aed41a6b5ab84ceb0` (`build.sh 64 diag-model-64`), and the two source files were restored from copies, with the working tree's diff hash checked equal afterwards. One flight: `fly.py diag-model max players/diag-model-64/gpolice-native route=…/routes/t43-city.txt ini=Overlay.ShowFPS=false` (114.2 and 62.3 FPS), read with `model_runs.py flights/diag-model`. Disc `26102bf8…`.
* **Result.** `city-ahead`: 6,544 direct textured faces and 507 objects a frame. 49.4 % would join the previous face's run within an object (1.98 faces a run), 50.7 % across objects. `city-turn`: 47.5 % (1.91).
* **Decision.** At about 88 ns saved a joining face, as in the city blocks, that predicts about 0.3 ms of 15.8 ms. That is close to the spread between repeat flights, and the run would need checks in the renderer's draw entries, the guest-call and hand-over hooks and before every lifted callback. Not built. A native `489158` for models would change the answer.

**Worker threads for the corner calculation, looked into and not built** (at the user's request, "Yes, look into it"). [Guide](GPU-RESIDENT-GEOMETRY.md#corner-workers)
* **Data flow** (read from [resident_world_draw.c](../src/render/resident_world_draw.c)): `predict` runs once per cell when the lifted walk calls it, reads the vertex records, lights and scratch words the lifted set-up has just written, together with the guest stack pointer and registers, and its results (vertex records, stack words, scratch words, back-edges) are read by the walk as soon as the call returns.
* **Size** (`t64-on-1`'s last 1,000 passes, `city-ahead`): about 1,074 cells and 17,180 faces a frame; 2.24 ms a frame in the profile, about 2.1 µs a cell.
* **Hand-off cost.** `gcc -O2 -pthread profiler/handoff.c` (kit, `32f4d675…`), run on the host's Ryzen 5 3600 from core 3. Spinning round trip 79 ns (core 4) and 49 ns (core 9, the other hardware thread); condition-variable round trip 8.3 µs and 9.8 µs.
* **Decision.** A sleeping worker costs four times the work. A spinning worker would keep a core busy through the world pass, compete with the render thread on two CPUs and be off on one, so it is not a general gain. Not built. The output side (renderer batching and recording, receiver capture, the shadow pass's world completion and the draw corners, about 5.5 ms a frame), which nothing in the guest reads, is the form of parallel work that fits; it is not yet assessed.

**Moving the output side off the game thread, assessed** (at the user's request, "Yes, assess it"; nothing built). [Guide](GPU-RESIDENT-GEOMETRY.md#output-side-threads)
* **Render-thread load with runs.** `rt-stats.sh` (kit) flew `rtstats-64` and `rtstats-32`: the `runs` players, `env=GP_RENDER_THREAD_STATS=1`, the T43 city route, Max, otherwise as above. In the busiest window (about 18,300 commands a frame), the render thread was busy 5.97 ms a frame at 63.9 FPS on x86-64 and 10.81 ms at 50.1 FPS on i686. While `rtstats-32` ran, `/proc` showed the game thread at 12.4 s of CPU, the render thread (`gp-render`) at 7.7 s and every other thread under 0.1 s.
* **Reading the source.** Receivers are written only during the world pass (`capture_surface` → `gp_vehicle_shadows_surface_pair` → `gp_native_shadow_surfaces_add_pair`). They are read at the world pass's end and after it, except once by the CPU shadow path's first mesh build. The renderer's draw-time state is read back by the game (`gp_render_haze_world_pending` in the corner calculation, `gp_render_suppressed_draws`, `gp_render_get_info`, the texture table). Profile shares (x86-64, `city-ahead`): receivers 1.69 ms, batching and recording 2.34 ms, haze replay at the world pass's end 0.64 ms.
* **Result.** Recommended: receiver capture on one worker thread, behind an ordered queue inside the receiver module, waiting for the queue before any read, inline on one CPU; estimated 1.2–1.4 ms of game-thread work on x86-64 (not measured; i686 not profiled). Not recommended now: renderer batching behind the queue.

**Not touched.** The installed players, `build/GPoliceNative.ini` and the saves were not read or changed. Nothing was committed.

**Next.** See [the handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01).

<a id="render-thread"></a>
## 12 December 2026 · The render thread (Variant A): OpenGL calls recorded on the game thread and run on a second thread; not installed

*(Later on 12 December 2026: installed on both builds and committed; [install and play report (reference)](HISTORICAL-REFERENCES.md#ref-5d875a7adacb).)*

**Request.** "once finished [Rewrite 3], work on variant A in a new thread. work in the beta 3 branch", and "work autonomously and make reasonable decisions without my input throughout this task, remember our main goals and decisions should be in line with them". The parent session's brief set the roadmap item's design and acceptance (same pictures, both builds and both renderers, 1080p and 4K, the recording cost, latency in the frame log), said not to replace the installed players, and not to commit.

**Change** (on `beta-3` at `0f82c50`, on top of the uncommitted Rewrite 3; uncommitted). [Guide](RENDER-THREAD.md)
* **Recording at the OpenGL calls.** [generate_render_queue.py](../scripts/generate_render_queue.py) generates [render_queue_gl.inc](../src/render/render_queue_gl.inc) from the renderer's four function lists: a recording stub per entry point (64 async, 12 copying an input array, 29 synchronous). [render_queue.inc](../src/render/render_queue.inc) holds the 32 MiB ring, the render thread, sync calls, deferred error checks, the game-thread answers (cached constants, tracked scissor and unpack state, a texture-name pool, a uniform-location cache), the legacy renderer's client arrays, exclusive operations, presentation and statistics.
* **Decision: the OpenGL calls, not the roadmap's 79 `gp_render_*` functions.** The game reads many of those functions' results at once, and every OpenGL call already passes through one table, so recording there gives the same calls in the same order by construction ([reasons](RENDER-THREAD.md#why-the-opengl-calls-not-the-79-renderer-functions)).
* **Decision: frames ahead `auto`.** The game thread runs one frame ahead only while the render thread has already swapped the previous frame, so no frame is ever queued behind a slow render thread or graphics card. Allowing a full extra frame of delay stays the user's decision (`GP_RENDER_THREAD_AHEAD=1`); `auto` adds none ([latency](RENDER-THREAD.md#latency-results)).
* **Decision: one CPU calls OpenGL directly.** `auto` runs the thread when SDL reports two or more logical CPUs. The recording costs 2–3 % of the game thread's work, which a one-CPU computer would lose.
* [native_render.c](../src/render/native_render.c): `check_gl` records its check while the thread runs; `queue_start()` and `queue_stop()`; the three swaps; exclusive wrappers for `gp_render_update`, `gp_render_msaa_supported`, `gp_render_read_rgb` and the `gp_render_debug_*` readbacks; `gp_render_debug_inject_gl_error()`; the present sample's `shown_previous` ([native_render.h](../src/render/native_render.h)).
* `check_gl_now()` in native_render.c, used by `make_target` and by the allocations in [bloom_pass.inc](../src/render/bloom_pass.inc), [flight_shutter.inc](../src/render/flight_shutter.inc) and [smoke_pass.inc](../src/render/smoke_pass.inc) (the late fix below).
* [legacy_render.inc](../src/render/legacy_render.inc): the state filter can be unwrapped and wrapped again. [native_smaa.c](../src/render/native_smaa.c): `gp_smaa_dispatch()`. [haze_pass.inc](../src/render/haze_pass.inc): its per-frame `glGetError` became `check_gl`, so it no longer stalls.
* [bench_input.c](../src/bench_input.c): the window identifier from `gp_render_window()`; the frame log's new `shown_ms` column ([columns (reference)](HISTORICAL-REFERENCES.md#ref-9d9646df8738)). [graphics_menu.c](../src/graphics_menu.c): capabilities when the renderer has a window, not when the game thread holds a context.
* Tests: [native_batch_pixels.c](../tests/native_batch_pixels.c) raises its OpenGL error through the new hook and accepts the report at presentation; [native_movie_pixels.c](../tests/native_movie_pixels.c) runs with no frame ahead; [CMakeLists.txt](../CMakeLists.txt) adds `legacy-render-pixels-thread-{off,inplace,on}`, `native-batch-pixels-thread-{off,inplace,on}` and `render-queue-generated`.

**Players.** Kit: `gp1/.local/render-thread-20261212/` (`build.sh 64|32 NAME [all]`, as in the Rewrite 3 kit: the main checkout's working tree in the offline build environment, bound where `tools/build-offline` builds).

| Name | x86-64 | i686 | What it holds |
| --- | --- | --- | --- |
| `rt3` (build folders `rt1-*`) | `390854f8e6c1f6be8b7637b25992ec80075a2cde62769ed8134b10c23d6c30d7` | `5982472c9dda2c13b63e1731c72d3ca8e8fad4e812c90390fc348b943c684b2e` | the render thread; every acceptance flight below |
| `diag-64` (private) | `2be36e3af068c41c92e8f06c26489d40536e389bc13700985edeecff644dd269` | — | `rt3` with every recorded command timed, for the 4K diagnosis only |
| **final, `rt6`** (build folders `rt5-*`) | **`1b687e3a89b6eb22d162e164b39500b1198f305a322a1a639e20b7129adb8dd0`** | **`bd6b354b1542c662ce93bf06a3b5232f6ccb1646a580e87c63c7ddb2ac2d3123`** | `rt3` with `check_gl_now()` at the four fallback allocations (below); the final sources |
| installed, unchanged | `eb57acad…` | `b9a99066…` | Rewrite 3 (00:50) |

**Verification.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…` (every `result.json`). Development PC: Ryzen 5 3600, GTX 1660 SUPER, NVIDIA 580.196.07. Flights: `fly.py NAME max PLAYER [bits=32] [size=3840x2160] route=routes/t43-city.txt|t43-city-cap.txt ini=Overlay.ShowFPS=false env=GP_RENDER_THREAD=off|on|inplace [env=GP_RENDER_THREAD_STATS=1] [env=GP_BENCH_CAPTURE_DIR=…] [ini=Graphics.AntiAliasing=…|ini=Native.OpenGLVersion=2.1]`, which runs `scripts/bench_shadows.py run` with a 7 ms fixed step, a private HOME, XDG tree, INI and saves, SDL dummy audio and an offscreen window, pinned to cores 3–5 and 9–11. The sets are `queue-final.sh` and `queue-extra.sh`; `where_diff.py`, `compare_caps.py`, `compare_frames.py`, `work_report.py` and `flight_report.py` compare them.
* **CTest** (`sbx.sh 64|32 rt1-64|rt1-32 [LD_LIBRARY_PATH=…] -- ctest --test-dir /work/.local/build64|32 --output-on-failure -j6`: the offline environment with no SDL video driver set; i686 with the sysroot's 32-bit libraries on `LD_LIBRARY_PATH`. The kit's `ctest.sh` sets SDL's dummy video driver, where four more pixel tests cannot open a window): 130 of 138 pass on both builds, including all seven new tests. The 8 failures are the same with `GP_RENDER_THREAD=0` and do not involve this change: three cannot find `gp1/.venv` (Not Run), the two mouse-menu tests disagree with the current lift as in Rewrite 3's record, and `menu-fonts-pack`, `hud-phosphor-art` and `native-haze-pixels` abort without a window or assets in the sandbox.
* **GPU pixel fixtures on the NVIDIA driver** (the build folders' test programs run on the host, `SDL_VIDEODRIVER=offscreen`, private HOME; i686 with the sysroot's libraries): `native-haze-pixels`, which covers the changed haze check, passes at 2 and 4 samples with the thread off, in place and on, on both builds. Mesa's software renderer cannot run it (it gives 4 samples for 2). Twenty renderer test programs pass in all three modes on both builds; the eight that open the renderer ran on the render thread.
* **Generator:** `generate_render_queue.py --check` matches the committed file.
* **Pictures** (one flight a side per mode, five captures): MSAA 4×, MSAA 2×, SMAA and off on both builds: SMAA and off byte-identical; the others differ only by one-step HUD-ring noise in the known band, as two thread-off flights of the same player do (3 and 12 pixels). Frame logs identical in every pair, including the legacy renderer and 4K. [Table](RENDER-THREAD.md#pictures)
* **Timing, 1080p, two flights a side alternating:** x86-64 `city-turn` 95.0 → 108.5 FPS (work 10.49 → 9.22 ms), `city-ahead` 51.9 → 58.6 (19.24 → 17.07 ms); i686 64.1 → 83.7 (15.55 → 11.94 ms) and 34.6 → 45.5 (28.87 → 21.97 ms). Legacy renderer (x86-64, OpenGL 2.1, one a side) 53.1 → 54.7 and 42.1 → 46.0. [Tables](RENDER-THREAD.md#frame-rate-and-work-1920--1080)
* **Recording cost** (`inplace`, one flight): +0.30 and +0.59 ms on x86-64 (2.9 %, 3.1 %), +0.28 and +0.60 ms on i686 (1.8 %, 2.1 %).
* **4K** (3,840 × 2,160, x86-64, three flights a side alternating): `city-turn` 82.0 → 86.6 FPS (work 12.15 → 9.37 ms), `city-ahead` 50.3 → 56.0 (19.85 → 17.26 ms); frame logs identical. `bench_shadows.py` marks two of the three thread-on flights FAILED for a frame over 1 s. Every 4K flight, on or off, has 13–17 long frames in the city sections (none at 1080p): 3.06–3.20 s a flight off (longest 583–596 ms), 4.25–4.48 s on (990–1,033 ms). A private diagnostic build (`diag-64`, `2be36e3a…`, the same sources with every recorded command timed; the source file was restored byte for byte afterwards, `d3f86809…`) showed that the time is spent in `glGenerateMipmap`, spinning at full CPU (thread states sampled every 10 ms with `threadstate.py`), both on the render thread and in place. With `GP_FRAME_PARTS=finish` neither mode has a long frame. GPU memory peaked near 3 GB of 6 GB (`nvidia-smi`, 100 ms). Conclusion: the offscreen window's swap does not throttle, so at 4K the GPU falls seconds behind and the mipmap call drains the backlog; the thread submits faster, so it drains more. `inplace` 2.73 s (545 ms), frames ahead `0` 3.38 s (680 ms). In a real window the swap limits the backlog; that is derived, not observed. [Details](RENDER-THREAD.md#4k)
* **Latency** (`shown_ms`): with the thread a frame reaches the window 0.8–1.2 ms (x86-64) and 2.4–3.7 ms (i686) after it is ready, and work + shown is 0.5–3.3 ms shorter than without it. Frames ahead `0`, one x86-64 flight: the same delay at 98.4 and 54.8 FPS. [Table](RENDER-THREAD.md#latency-results)

**Late fix: synchronous allocation checks.** Reviewing the guide against the source found that the frame-target, bloom, flight-shutter and smoke allocations checked errors with `check_gl`, which the thread defers, so a driver out of memory there would have failed a later frame instead of taking the fallback it takes without the thread. `check_gl_now()` reads the error at once at those four places (in smoke only when that call allocated). It changes nothing with the thread off, and the allocations run only at start-up and on resizes. Re-checked on the final players (`reverify.sh`): CTest 130 of 138 on both builds with the same 8 environment failures and all seven new tests passing; the eight GPU pixel programs pass with the thread off, on and in place on both builds; MSAA 4× captures thread off against on differ only by one-step HUD-ring noise (x86-64 7 pixels in one capture, i686 8 and 14 in two) and the frame logs are identical (x86-64, i686, legacy renderer); one timing pair a build agrees with the tables (x86-64 work 10.57 → 9.35 and 19.20 → 17.13 ms, 94.3 → 106.9 and 52.0 → 58.4 FPS; i686 15.67 → 12.16 and 28.79 → 21.77 ms, 63.6 → 82.2 and 34.7 → 45.9 FPS; legacy 15.69 → 14.75 and 23.51 → 21.52 ms). The i686 picture pair's FPS is not a timing result: a CTest run overlapped its thread-off flight.

**How the optimisation rule is met.** Same pictures by construction and by check (no world pixel differs; frame logs identical). One renderer for every system and both builds; a one-CPU computer makes the same calls directly, with nothing reduced. The gain comes from moving the driver's own work, which every system has, off the game thread ([details](RENDER-THREAD.md#how-the-optimisation-rule-is-met)).

**Not touched.** The installed players, `build/GPoliceNative.ini` and the saves were not read or changed; every flight used its own HOME, XDG tree, INI and saves. Nothing was committed.

**Next.** See [the handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01).

<a id="rewrite-3-completion"></a>
## 11–12 December 2026 · Rewrite 3 finished for this round and on by default: a native face routine for every caller, players installed

*(Later on 12 December 2026: committed, and the installed players replaced by the render thread's, which include this work; [install (reference)](HISTORICAL-REFERENCES.md#ref-5d875a7adacb).)*

**Request.** "finish rewrite 3, make it on by default, update my installed application for me to test. once finished, work on variant A in a new thread. work in the beta 3 branch". Later: "work autonomously and make reasonable decisions without my input throughout this task, remember our main goals and decisions should be in line with them". Mid-task the user also asked for a roadmap item on worker threads that prepare objects inside the renderer while one thread submits (added to [ROADMAP.md (reference)](HISTORICAL-REFERENCES.md#ref-8c49fefb6a4d)).

**Change** (on `beta-3` at `0f82c50`, uncommitted):
* **Default on.** `gp_resident_world_configure()` in [resident_world_draw.c](../src/render/resident_world_draw.c) turns the resident path on unless `GP_RESIDENT_WORLD=0`. The same variable now also turns off the native face routine, so `0` gives the whole of the previous drawing.
* **Stage A2.** A native `489434` for every caller ([native_faces.c](../src/native_faces.c), hooked by [integrate_model_oracle.py](../scripts/integrate_model_oracle.py) and dispatched in [model_oracle.c](../src/model_oracle.c)), with textured faces handed to the bridge's direct entry (`gp_native_textured_direct_entry()` in [engine_bridge.c](../src/render/engine_bridge.c), `gp_engine_decode_textured_variant_direct()` in [engine_textured_variants.c](../src/render/engine_textured_variants.c)), and the switches `GP_NATIVE_FACES`, `GP_DIRECT_FACES`, `GP_FACES_ORACLE` and `GP_NATIVE_FACES_STATS`. `gp_oem_runtime_guest()` in [oem_runtime.c](../src/render/oem_runtime.c) gives the direct reads the guest image.
* **Resident buffers step, tried and not kept.** Shared corner positions and a material commit window were built, checked exact (oracles, unit test) and timed: level on x86-64, slower on i686 ([measurements](GPU-RESIDENT-GEOMETRY.md#the-resident-buffers-step)). Both were removed. What stays is a `runs` count in the resident path's 1,000-pass log line.
* **Tests.** [native_faces_harness.c](../tests/native_faces_harness.c) and [check_native_faces.sh](../scripts/check_native_faces.sh); random comparisons added to [native_textured_variants.c](../tests/native_textured_variants.c); a stand-in `gp_oem_runtime_guest()` in [native_session_stubs.c](../tests/native_session_stubs.c) for the three bridge tests that link no runtime.

**Players.** Kit: `gp1/.local/rewrite3-finish-20261211/` (`build.sh 64|32 NAME [all]` builds the main checkout's working tree in the offline build environment, bound where `tools/build-offline` builds, so equal sources give equal players).

| Name | x86-64 | i686 | What it holds |
| --- | --- | --- | --- |
| `base64` | `20a5b0919a7b8ef71ec5663a0b57269dc55c2c07496a3ad531a59916cb9b1bf0` | — | beta-3 unchanged (the installed 21:17 player) |
| `a2` | `eb57acad7241bf820a85cfd812a0434a093eb210a6a334d8cd395b65d95f486f` | `b9a99066e9e608dc16b149e17540679a55c568ae7f0a0e137f7db0f6ada07874` | default on and stage A2 |
| `a2b` | `e613f3c940cf1d2d6b02064476cb84fe3ca8c05d08dcf0fbe57cb473fc40f01a` | — | `a2` with a null check on the guest image (a mistake, removed: see below), and every test target |
| `rb` | `2063a8fc58e070d4c7b70a5ead43156bed040754ce52b0327fd63f8917688697` | `54485fc4afd90e45c181c57622feae7923f53e7c400598f097f3fb280fcf6cbd` | `a2b` and the resident buffers step (not kept) |
| `cw` | `0b9d2e5d837c907d…` | `75e8d9a1bc1b9717…` | `rb` without shared positions (not kept) |
| first install, replaced | `e613f3c940cf1d2d…` (= `a2b`) | `63cb4d75710afee3…` | `a2b`'s sources; the i686 player read no face directly (below) |
| **installed** | **`eb57acad7241bf820a85cfd812a0434a093eb210a6a334d8cd395b65d95f486f`** | **`b9a99066e9e608dc16b149e17540679a55c568ae7f0a0e137f7db0f6ada07874`** | the final sources; byte-identical to `a2` |

**Verification.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…`. Flights: `fly.py NAME max|P-extreme PLAYER [bits=32] route=routes/t43-city.txt|t43-city-cap.txt ini=Overlay.ShowFPS=false [env=…]`, which runs `scripts/bench_shadows.py run` at 1,920 × 1,080 with a 7 ms fixed step, a private HOME, XDG tree, INI and saves, SDL dummy audio and an offscreen window, pinned to cores 3–5 and 9–11. `flightcheck.sh pictures TAG PLAYER BITS N` flies N pairs, switch off then on, with five captures each; `compare_caps.py` and `compare_frames.py` compare them; `work_report.py` gives work per frame.
* Harness `scripts/check_native_faces.sh 20000 1 2`: no mismatch on either build (x86-64 16,129 and 16,252 calls compared, i686 18,785 and 18,820).
* CTest (`ctest.sh 64 a2b`): 119 of 131 pass. The 12 failures do not involve this change: seven pixel and art tests cannot open an OpenGL window or find assets in the build sandbox, three need `gp1/.venv`, and the two mouse-menu tests disagree with the current lift and with their own script (73 copies expected, 75 found), in files this change does not touch. On `rb`, the six decoder, view, material and quad tests passed, including 200,000 random shared-position corners (test removed with the step).
* Oracle flights: A2, both builds, every direct face compared (x86-64 16,514,408, i686 16,515,406), no difference. `rb` (not kept): the resident oracle compared 44,477,888 faces with no difference beyond the 4 known first-pass cache-list cells; the material oracle checked 36,246,405 skipped commits.
* CTest on the final sources (`fin-ct-64`, whose player is `eb57acad…` again): the 13 decoder, view, material, sprite and quad tests pass.
* Legacy renderer (`ini=Native.OpenGLVersion=2.1`, installed x86-64 player, route without captures, one flight a side): frame logs identical over 2,840 frames; `city-turn` 20.67 → 15.67 ms, `city-ahead` 34.43 → 23.42 ms. `bench_shadows.py` prints FAILED for these flights only because it expects GPU-stencil shadows, which the legacy renderer does not use; the game exited normally. The legacy renderer cannot read captures back, so pictures were not compared there.
* Pictures and frame logs: see [the guide](GPU-RESIDENT-GEOMETRY.md#completion-checks). No world pixel differs; one-step HUD-ring noise appears between any two flights, including two flights of the unchanged player. Frame logs identical between switch off and on on every build and preset flown.
* Timing: see [the guide](GPU-RESIDENT-GEOMETRY.md#completion-timing). x86-64 Max `city-ahead` 31.34 → 19.95 ms with A2 (36 %); i686 41.83 → 29.48 ms (30 %).

**How the optimisation rule is met.** Same pictures (no world pixel differs, frame logs identical), one path for every system with the lifted code wherever the native code declines, and less work for every face on every system ([details](GPU-RESIDENT-GEOMETRY.md#completion-rule)).

**The guest-image null check.** `a2b` added a test that `gp_oem_runtime_guest()` is not null before the bridge's direct reads, to fix three test links. On i686 the guest image is mapped flat at address 0, so the test turned the direct reads off there. It was found when the i686 oracle flight of the first install (`fin-oracle-32`) logged `0 read directly, 16528545 through the checked decoder`. The pictures were unaffected (that player takes the checked decoder, the old path). But it also built the private `rb` and `cw` i686 players, whose i686 timings therefore do not measure the resident buffers step ([guide](GPU-RESIDENT-GEOMETRY.md#the-resident-buffers-step)). The test was removed; the stand-in in `native_session_stubs.c` only has to link, because no test reaches the direct path.

**Resident buffers step, decision.** Level on x86-64 (`rb` 10.76 → 10.75 and 19.31 → 19.69 ms; `cw` 10.54 → 10.48 and 19.32 → 19.28 ms; two flights a side, alternating with `a2`). No general gain, so not kept under the optimisation rule. The i686 cuts were not measured again.

<a id="installed-20261212"></a>
**Installed** with `tools/build-offline gp1` and `tools/build-offline gp1 --32` from the shared root (`BUILD_JOBS=10`), which build the main checkout's working tree into `gp1/build` and `gp1/build32`.
* 00:41–00:42 AEST, 12 December: `e613f3c9…` and `63cb4d75…`, from sources that still had the null check.
* **00:50 AEST: `eb57acad…` (x86-64) and `b9a99066…` (i686)**, after the check was removed. They are byte-identical to `a2`, the players that the oracle, picture, frame-log and timing flights above used.
* The previous players, beta-3's `20a5b091…` and `88582f5e…` (the 21:17 install of 11 December), are kept in `.local/rewrite3-finish-20261211/previous-installed/`.
* The menu launcher `~/.local/share/applications/gpolice-recomp.desktop` was not changed. It still sets `GP_RESIDENT_WORLD=1`, which is now the default and harmless.

**Not touched.** `build/GPoliceNative.ini` and the saves were not read or changed; every flight used its own HOME, XDG tree, INI and saves. No game of the user's was running. Nothing was committed.

**Next.** The render thread (Variant A in [the 4K/1080p study](FRAMERATE-4K-1080P-20261211.md#a-render-thread-now-and-after-a-gpu-resident-world)), in its own session on `beta-3`.

<a id="blur-intensity"></a>
## 11 December 2026 · Blur Intensity slider, with the Remastered blur twice as strong by default

**Request.** On 11 December 2026 the user asked to double the intensity of the blur and to add a slider to the graphics settings, with the doubled intensity as its highest level. During the work they added that the slider must be greyed out when Blur Mode is Original or Off. This game has no Original mode, so here it is greyed out with Off. Weapons of Justice got the same change. [GP2 record (reference)](HISTORICAL-REFERENCES.md#ref-4829cd5aa34a)

The work is on `fidelity` from `d28cc90`, uncommitted, on top of the uncommitted [speed-scaled blur](#speed-scaled-flight-blur). Nothing was installed. *(Later on 11 December 2026: it was [installed together with Rewrite 3 (reference)](HISTORICAL-REFERENCES.md#ref-0fa9bcfbe591), then committed as `be9e2b2` and [merged with Rewrite 3 (reference)](HISTORICAL-REFERENCES.md#ref-47411f9492fa).)* The players in `build/` and `build32/` are the ones installed at 18:30 from the `performance-rewrite` worktree (`29781bc9…`, `6da73d9e…`). They add that branch's Rewrite 3 to the 07:16 players and draw the same blur pictures; that install is recorded on `performance-rewrite`. The comparisons below use the 07:16 players, `9117507a…` and `9d087d24…`, which are the speed-blur kit's final builds.

**Change.**

* **Setting.** [config_schema.inc](../src/config_schema.inc) adds `[Graphics] BlurIntensity`, an integer from 10 to 100 with a default of 100. [GPoliceNative.ini](../config/GPoliceNative.ini) and [GPoliceLegacy.ini](../config/GPoliceLegacy.ini) carry it with a comment.
* **Menu.** [graphics_settings.h](../src/graphics_settings.h) adds `GP_GRAPHICS_BLUR_INTENSITY` after `GP_GRAPHICS_BLUR`, and [graphics_menu.c](../src/graphics_menu.c) shows it there.
  * [graphics_settings.c](../src/graphics_settings.c) defines the row: “Blur Intensity”, 10 to 100, shown as `N%`, with the help line “Remastered trail length; 100% is strongest. Remembered while Blur Mode is Off.”
  * `gp_graphics_disabled` greys it out on the legacy renderer and whenever `BlurMode` is not `remastered`.
  * Presets do not change it. The Preset help now reads “Preserves resolution, blur, FOV, V-Sync, gamma, intensity and opacity sliders.”
* **Renderer.** [flight_shutter.inc](../src/render/flight_shutter.inc) adds `gp_render_shutter_intensity` (declared in [native_render.h](../src/render/native_render.h)). [main.c](../src/main.c) calls it at start and after Graphics Setup, beside `gp_render_shutter_enable`.
  * The composite multiplies `viewportPixels` by `shutter_full_gain` (2) × the intensity share, and the longest trail by the share.
  * `shutter_longest_trail` is now 0.06, and tiles are sized from it. The allocation log reads `trails up to N px at full intensity`, and `GP_SHUTTER_TRACE` adds `intensity=N%`.
  * [flight_shutter_glsl.h](../src/render/flight_shutter_glsl.h) raises the gather's sample cap from 12 to 24.
* **Tests.**
  * [tests/flight_shutter_pixels.c](../tests/flight_shutter_pixels.c) runs its earlier checks at 50 % and adds an intensity section (406 checks, was 380).
  * [tests/graphics_settings.c](../tests/graphics_settings.c) covers the row's default, label, steps, limits, greying out, legacy and 3.0 renderers, and presets.
  * [tests/graphics_menu_input.c](../tests/graphics_menu_input.c) checks that neither the slider nor the arrows act while it is greyed out.

**Why a gain rather than a longer exposure.** This is the same reasoning as in the sequel. Scaling the reconstructed displacement gives the same trail as a longer exposure for steady motion. It leaves the exposure curve, the 35 % turn share and the hit response unchanged, and the slider needs no new targets.

**The graphics-feature rule.** This is a feature at the user's request, not an optimisation, so part 2 of the [rule](DEVELOPMENT.md#optimisation-rule) applies:
* On the legacy renderer the slider is greyed out with Blur Mode.
* A settings file that asks for Remastered there still draws as Off and logs once.
* There is one code path for every system, and its cost is measured below.

**Builds.** `.local/blur-intensity-20261211/build.sh 64|32 [targets]` builds into that folder. It installs nothing.

| Player | SHA-256 |
| --- | --- |
| x86-64 `gpolice-native` | `f7da1c12938d7a3665b37b0974afde03dd7922d8941350ad95e5fce11e69eed1` |
| i686 `gpolice-native` | `ba07fad243a55e6b905aca2d0bd917b9ca9a76f1a5c103f3a54501efc066c94b` |
| Compared against | x86-64 `9117507a…`, i686 `9d087d24…` (07:16 players, the 10 December blur) |

**Data and machine.** PC OEM v1.19.2 snapshot `26102bf8…` with its data view. `scripts/bench_shadows.py run` gave each flight a fresh private HOME and XDG tree, empty saves and a private INI from `config/GPoliceNative.ini` (`48e7389e…`). The overrides were `--mode hard` (Shadows 5), `Overlay.ShowFPS=false`, `Graphics.BlurMode=remastered` and, where stated, `Graphics.BlurIntensity`. Video was SDL offscreen with NVIDIA EGL, at 1920 × 1080, with dummy audio, on the GTX 1660 SUPER, pinned to CPUs 3–5 and 9–11. `build/GPoliceNative.ini` and the saves were not read or changed.

**Checks.**

* `flight-shutter-pixels-test MSAA SMAA`: 406 checks pass with `0 0`, `0 1`, `2 0` and `4 0` on x86-64, and `0 0`, `0 1` and `2 0` on i686 with the private i386 libraries. The earlier checks, at 50 %, give the 10 December fixture's spill figures exactly: full 457.4, slower 215.0, hit 492.1, turn 213.3, turn with a hit 546.1; with SMAA, 434.9, 205.4 and 472.6. The new section checks:
  * hovering stays sharp at 100 %;
  * full speed trails 12 pixels at 100 % and 3 pixels at 25 % at 240 rows, with nothing beyond either trail.
* Full suite in the offline environment (`ctest-all.sh`), x86-64: `native-configuration`, `native-graphics-settings`, `native-graphics-menu-integration`, `native-graphics-menu-input` and `legacy-configuration` pass.
  * The first run failed 12 of 131. Two of those were `menu-fonts-pack` and `hud-phosphor-art`, because this new build folder lacked the `assets` link that their `../assets` paths need. With the link added, both pass.
  * The rest are as before: the two mouse tests, three tests not run, and five GL pixel tests that abort there for want of a display. Those five pass when run directly on the offscreen driver.

**Pictures.** The 10 December capture route (`.local/speed-blur-20261210/blur-route.txt`, `--step-ms 7`, Remastered, hard shadows) was flown with the new x86-64 player at 50 % and 100 %. `pics.py` gives the mean absolute RGB difference from the 10 December Off captures, against the 07:16 player's captures from the install check:

| Capture | 100 % | 50 % | 10 December blur (07:16 player) | Pixels over 8 levels, 100 % / 50 % / 10 December |
| --- | ---: | ---: | ---: | ---: |
| Hover | 0.000 | 0.000 | 0.000 | 0 % / 0 % / 0 % |
| After 6 s of thrust (stopped against a building) | 0.000 | 0.000 | 0.000 | 0 % / 0 % / 0 % |
| Full speed, turning beside a building | 10.22 | 8.03 | 8.05 | 32.4 % / 27.1 % / 27.1 % |
| First view change (no cockpit) | 5.27 | 2.75 | 2.76 | 20.0 % / 10.6 % / 10.6 % |
| Overhead chase view | 6.05 | 4.18 | 4.20 | 19.8 % / 13.6 % / 13.6 % |
| Rear chase view | 4.81 | 2.72 | 2.72 | 16.6 % / 9.7 % / 9.7 % |
| Rear chase view, turning | 4.92 | 2.77 | 2.77 | 17.1 % / 10.0 % / 10.0 % |

* **100 %.** The chase views roughly double their difference from Off. The full-speed turn rises less, because its trails were already near the 50 % limit and reach the longer limit at 100 %. Hovering and the stop stay exactly sharp. The craft's box still keeps its own pixels, since the gain changes only displacements. This was not measured separately at 100 %.
* **50 % against the 07:16 player.** Hover, the stop and both rear chase captures are byte-identical. The others differ slightly:
  * the full-speed turn by a mean of 0.70, with 2.2 % of pixels more than 8 levels apart and a largest step of 110;
  * the first view change by 0.05 (0.17 %, largest step 85);
  * the overhead view by 0.17 (0.53 %, largest step 76).
* **Diagnostic (observed).** These differences come from the larger tiles, sized for 100 %, and the 24-sample cap. `diag-build.sh both` binds `diag-src/both/flight_shutter.inc` and `flight_shutter_glsl.h` over the sources inside the build sandbox only. Those copies have 10 December tiles (`.03f*h`) and the 12-sample cap. The resulting x86-64 player, `1017a362…`, flew the route at 50 % (`diag-fly.sh`), and all seven captures were pixel-identical to the 07:16 player's (largest step 0). Which of the two contributes more was not separated. The same diagnostic in the sequel gave the same result. [GP2 record (reference)](HISTORICAL-REFERENCES.md#ref-4829cd5aa34a)

**Frame rate.** The route was `.local/speed-blur-20261210/blur-bench-route.txt`, as on 10 December: hover, full thrust, a fast turn, the overhead chase view and a chase turn, in real time at 1920 × 1080, uncapped, pinned to CPUs 3–5 and 9–11.
* **The template.** The 07:16 player refuses the current template's new key (`[config] line 31: unknown option [Graphics] BlurIntensity`, exit 64), so both players read the `d28cc90` template. `chain-gp1.sh` runs `bench_base.py`, a private copy of `scripts/bench_shadows.py` that reads `template-d28cc90.ini`. The new player therefore ran at its default, 100 %, unless `Graphics.BlurIntensity=50` was given.
* **The order.** x86-64 ran two blocks: base, new, new 50 %, new 50 %, new, base, then later base, new, new, base. i686 ran one block: base, new, new, base. The FPS is the runner's per-section figure (`result.json`).

x86-64, FPS:

| Section | 07:16 player (four runs) | New, 100 % (four runs) | New, 50 % (two runs) | 100 % against 07:16, mean |
| --- | ---: | ---: | ---: | ---: |
| Hover | 129.5 / 132.5 / 127.7 / 125.7 | 123.8 / 128.2 / 121.7 / 126.2 | 126.1 / 125.2 | −3.0 % |
| Full thrust | 188.1 / 192.6 / 189.1 / 191.9 | 187.2 / 192.8 / 187.6 / 187.9 | 186.1 / 192.3 | −0.8 % |
| Full speed, turning | 169.0 / 173.6 / 162.2 / 165.4 | 168.7 / 170.7 / 163.2 / 167.9 | 169.5 / 170.0 | +0.0 % |
| Overhead chase view | 342.5 / 379.2 / 370.1 / 390.8 | 341.3 / 349.5 / 382.2 / 331.2 | 338.5 / 377.4 | −5.3 % |
| Chase view, turning | 377.0 / 378.5 / 357.1 / 386.1 | 377.1 / 376.2 / 367.1 / 375.3 | 379.2 / 371.0 | −0.2 % |

i686, FPS:

| Section | 07:16 player | New, 100 % | New against 07:16, mean |
| --- | ---: | ---: | ---: |
| Hover | 98.3 / 95.5 | 94.7 / 95.7 | −1.8 % |
| Full thrust | 143.0 / 145.7 | 140.4 / 144.9 | −1.2 % |
| Full speed, turning | 124.8 / 129.3 | 125.8 / 125.6 | −1.1 % |
| Overhead chase view | 307.1 / 283.7 | 292.8 / 305.1 | +1.2 % |
| Chase view, turning | 297.0 / 291.8 | 293.3 / 311.0 | +2.6 % |

* **Most of the flight is unchanged.** Full thrust, the fast turn and the chase turn are within 1 % on x86-64. In this game the translated engine sets the frame time, and the blur's GPU work mostly hides behind it.
* **Hover and the overhead view are slower on x86-64,** by 3.0 % and 5.3 % across both blocks. The first block alone gave −3.8 % and −4.3 %, the second −2.2 % and −6.2 %.
  * Runs of the same player varied by 5 % in hover and up to 15 % in the overhead view.
  * At 50 % hover was 4.1 % slower too, against −0.6 to −0.9 % elsewhere, so the hover difference is not from the longer trails.
  * The overhead view at 50 % was within 1 % in the first block, so the longer trails probably cost something there. The sequel measured about 0.08 ms a frame, which is 2 to 3 % at 370 FPS.
* **i686** stays within −1.8 to +2.6 %. This is similar to the 10 December comparison of two blurs of equal cost, −3.8 to +1.9 %.
* **Discarded attempts.** Two earlier attempts were deleted and rerun; the tables use only the clean runs.
  * `chain.sh`'s first runs compared against `build/gpolice-native`, which is the 18:30 player with Rewrite 3, and it exited 64 on the new template.
  * When that script was stopped, one of the new player's flights kept running beside the next attempt's runs.

**Reproduce.** Everything private is in `gp1/.local/blur-intensity-20261211/` (with an `assets` link to `../../assets`):
* `build.sh 64|32 [targets]`, `ctest.sh` and `ctest-all.sh`;
* `flights/` with the captures and `pics.py` to compare them;
* `bench/` with the timing;
* `chain.sh`, which ran the pictures for both games and the sequel's timing;
* `chain-gp1.sh`, which ran this game's timing;
* `diag-build.sh`, `diag-src/`, `diag-fly.sh` and `diag64/` for the 50 % diagnostic;
* `diag-chain.sh`, which ran both games' diagnostics and the second timing block.

<a id="resident-a1-memo"></a>
## 11 December 2026 · Rewrite 3: a material memo for resident faces pays for the stack work, with identical pictures

**Request.** After the [stack report](#resident-a1-stack), the user answered "continue and yes delete unneeded files" to the question whether to start the resident buffers and the material memo next, and to the offer to delete the allocator traces. This session did both in the `performance-rewrite` worktree. Nothing is committed, merged or installed, and T43 testing stays deferred.

**Deleted.** The allocator traces, their dumps, the superseded players and the captures of the first A1 flights: about 9.6 GB of the private kit `gp1/.local/rewrite3`, which then held 6.4 GB.

**What was measured first.** A private build read the cycle counter between the steps of each resident face's submission. About 300 ns a face went to these steps ([guide](GPU-RESIDENT-GEOMETRY.md#the-material-memo)):

- the material's words through the checked owner reader and the events: 85 ns;
- the vehicle-shadow receiver capture: 75 to 90 ns;
- batching, with the flushes and OpenGL submission: 50 to 90 ns;
- the renderer's packet checks: 33 ns.

The material step was the cheapest exact cut, so it came first.

**What changed.**

- **[engine_bridge.c](../src/render/engine_bridge.c).** `gp_native_engine_textured_submit()` takes a reader for the words a face's material events read. Resident faces use it, and a memo of the last face's events. When a face's input words and starting state equal the last memoised face's, it takes that face's events, end state and result, and counts the same number of transitions. The owner words are still committed to the guest mirror for every face. `GP_MATERIAL_ORACLE=1` now also runs the full step for every hit and stops on any difference. The decoder path is unchanged.
- **[engine_textured_material.h](../src/render/engine_textured_material.h).** `gp_engine_material_words`, the words the events read.
- **[resident_world_draw.c](../src/render/resident_world_draw.c).** The reader copies those words straight from guest memory after the texture identity, whose first use can run guest code. Each predicted face's record is cleared only up to its corners, which are read only as far as the face's count writes them. The 1,000-pass log line gives the memo's hits and misses.

**How it was checked.** Max and Extreme city sections and the Max full route, fixed clock, 1,920 × 1,080, private HOME, INI and saves, offscreen with silent audio. Players x86-64 `b7796123…` and i686 `f32e723a…`; the first x86-64 material oracle used `ac130dc7…`, the memo before the smaller clear.

- **Material oracle.** With the switch on, every memo hit also ran the full step, and none differed: Max city sections on x86-64 (35,378,697 hits of 44,477,888 resident faces) and i686 (35,391,293 of 44,492,960), Extreme (3,382,744 of 6,002,532) and the full route (36,822,688 of 46,254,672).
- **Draw oracle.** On x86-64 2,779,868 cells and on i686 2,780,810, with no difference beyond the known first-pass list cases.
- **Pictures and frame logs.** Every flight drew the captures known for its start count, at Max and Extreme, on both builds and on the full route. Every pair's frame logs were identical.
- **Guest dumps at an equal pace.** At 1,645 frames, switch-on and switch-off dumps matched at passes 2,000, 5,000 and 7,000, apart from the two areas that always differ and from bytes that also vary between flights of one player and switch. Those are the mission timestamp at `505624`, an allocator word and heap bytes in one switch-on flight, and a few words at `52D3EC` in one switch-off flight ([guide](GPU-RESIDENT-GEOMETRY.md#the-material-memo)).
- **Timing, x86-64.** Switch on, alternating the player before the memo with the new one: `city-turn` 12.16 → 11.53 ms and `city-ahead` 22.95 → 21.56 ms, 5 to 6 % less work. That is more than the stack work cost (0.19 and 0.38 ms). Against the current path, the switch now saves 23 % in `city-turn` (15.16 → 11.68 ms) and 26 % in `city-ahead` (29.46 → 21.74 ms). On the full route it saves 28 % in the intro and 16 to 19 % in the climb, dive and level sections.
- **Timing, i686.** The same alternating flights: `city-turn` 17.38 → 16.69 ms and `city-ahead` 32.87 → 31.37 ms, 4 to 5 % less work.
- **The bridge's stages** (`GP_ENGINE_PERF`). The material stage fell from 0.14 to 0.09 µs a resident face, and the resident path's drawing steps from 2.34 to 1.98 ms a pass.
- **CTest.** 126 of 131 on both architectures, the five known failures.

**How the rule is met.** Pictures are byte-identical in every pair with equal start counts, on both builds. The memo is exact by construction: it reuses a result only for the same inputs and starting state, and the oracle confirmed every hit. One path serves every system. The gain comes from work every system does for each resident face. The T43 is not measured; its testing stays deferred.

**Not done.**

- **The resident buffers proper:** keeping each shape's faces and UVs on the graphics card, one copy of the corners and draws of identical state in runs. They take on the batching and submission measured above. The receiver capture belongs to stage A4.
- **The random-input harness.**
- **The switch's default** stays off until the user accepts the change.

<a id="resident-a1-stack"></a>
## 11 December 2026 · Rewrite 3: the last guest-dump difference was a stack word, and the resident path now leaves it as the loop does

**Request.** After the [resident path report](#resident-a1-path), the user answered "yes, then continue to next steps" to the question whether to log the allocator's calls by thread to settle the last dump difference. This session did that in the `performance-rewrite` worktree. Nothing is committed, merged or installed, and T43 testing stays deferred.

**What was found.** Details are in the [guide](GPU-RESIDENT-GEOMETRY.md#the-stack-the-loop-leaves).

- **Not the audio thread.** A private build logged every call of the game's allocator routines with its thread, caller and registers. In paced flights with equal start counts, the main thread made the same 9.49 million calls, with the same routine, caller and argument, with the switch off and on. The audio-thread guess in the [resident path entry](#resident-a1-path) was wrong.
- **An uninitialised stack word.** The allocator's state first differed after a call of `4BFC6C` from `471ED4` with the same registers in both builds. `4BFC6C` compares an eviction stamp read from a local it never writes, 32 bytes below its entry stack pointer. With the switch off, that word held stack addresses pushed by the lifted face loop's callees; with it on, other leftovers. They differed in 622 of 6,278 calls.
- **The loop's footprint.** A measuring mode (`GP_RESIDENT_STACK_LOG`, oracle only) filled the stack below each city cell's call with a pattern and logged it after the loop. The loop writes 134 of the 140 bytes below its call and nothing deeper. Each word comes from `489158`, from `489434` for the last drawn face, or from `47F888`, `4707BC` and `471174` after the last callback.

**What changed.**

- **[resident_world_draw.c](../src/render/resident_world_draw.c).** The computation now writes those 140 bytes as the loop would, from the registers at the call, each face's fade path and lighting, the last texture object and `52A327`. The resident path writes them after the last face. For each face it also keeps the registers and stack that the loop's callback finds, including the light loop's calls to `4C2414` and `482180`.
- **[oem_runtime.c](../src/render/oem_runtime.c).** `call_engine`, through which the bridge calls guest code, now calls an optional hook first. The resident path sets it. When a texture's first use calls `47F8B8` inside a resident face, that code gets the callback's stack, registers and stack pointer, and the path puts its own registers back after the face.
- **The oracle.** After each cell it compares the 140 bytes and checks that nothing changed from 140 to 1,024 bytes below. At each face's callback it compares the stack pointer, `eax`, the six registers and the 140 bytes.

**How it was checked.** Max, city sections, fixed clock, 1,920 × 1,080, private HOME, INI and saves, offscreen with silent audio.

- **Oracle.** x86-64 `4670aeb0…`: 2,780,810 cells and 44,492,960 faces, with no difference in the faces, end state, back-edges, stack after each cell, or registers and stack at each callback. The 7 first-pass cells where a texture's first use runs guest code inside the loop showed the known cache-list differences, and 3 of them a changed byte below the footprint. The oracle does not predict that guest code; the resident path runs it.
- **Guest dumps at an equal pace.** Five flights at 50 ms a frame, three with the switch off and two with it on. One switch-off and both switch-on flights started at 1,644 frames and drew the same captures; the others started at 1,645. Between the 1,644-frame flights, beyond the run-to-run noise of each build, the allocator's data and its heap page now match. Six bytes remain outside the two areas that always differ, and neither difference comes from the switch. One is a mission timestamp at `505624`, one fixed-clock frame apart, whose other value an earlier switch-off flight also showed. The other is five heap bytes that differed in one switch-off flight only. Each switch-on flight made 31 guest calls inside resident faces, all in the first 1,000 game passes.
- **The switch on i686, on Extreme and on the full route** ([guide](GPU-RESIDENT-GEOMETRY.md#the-switch-on-extreme-and-the-full-route)). The oracle found no difference on i686 (2,780,810 cells), on Extreme (1,148,320 cells, including 153,796 hazed faces) or on the full mission-1 route at Max (2,890,917 cells), apart from 4 to 10 first-pass list cases each, all in boot passes 1 and 3. In every pair with equal start counts the `world-after` and emission captures were byte-identical with the switch off and on. That covers Max city sections on x86-64 and i686, Extreme after four extra flights, and the full route, and the captures matched across the two builds. Every pair's frame logs were identical from the first `city-turn` frame, through 7,905 frames on the full route.
- **Timing, without the part timer** (two flights a side). Max city sections: x86-64 `city-turn` 15.13 → 12.08 ms and `city-ahead` 29.25 → 22.75 ms (20 and 22 % less work); i686 20.70 → 17.61 and 40.47 → 32.94 (15 and 19 %). Extreme city sections: 7.20 → 6.66 and 9.28 → 8.59 (8 and 7 %), because Extreme draws about a seventh as many city faces. The full route also gains in the intro's flight over the city (20.45 → 15.92 ms) and in the climb, dive and level sections (13 to 14 %); the sky, ground and forward sections do not change.
- **The bridge's stages** (`GP_ENGINE_PERF=1`, one flight a side, x86-64, whole-flight means). Per face, texture identity 0.04 µs, material events 0.14 µs and the draw call 0.28 µs, with the switch off or on. Per game pass the switch removes 1.64 ms of decoding (2.26 → 0.62 ms). The resident path's computation took 0.65 ms a pass and its drawing steps 2.34 ms. So the resident buffers' target, the per-face submission, is about 3.6 times the computation that replaced the lifted loop ([guide](GPU-RESIDENT-GEOMETRY.md#the-bridges-stages)).
- **What the stack work costs.** Four alternating switch-on flights of the player from before this work (`d5eb6ef9…`) and the final player: 0.19 ms more work a frame in `city-turn` (11.94 → 12.13 ms) and 0.38 ms more in `city-ahead` (22.51 → 22.89 ms), about 1.6 % of the frame and 6 % of the switch's gain. It comes from tracking the loop's registers, writing its stack words and keeping each face's callback state. It is left for the resident buffers, which restructure the per-face work.
- **Final players.** The final source adds a check that the guest-call hook stages state only for the thread drawing the face. x86-64 `b0a9230d…`: oracle on the Max city sections, 2,779,868 cells with no difference and 4 first-pass list cases. i686 `524e914f…`: a switch-on flight drew the x86-64 capture for its start count, with 31 guest calls. Extreme flights of the x86-64 player gave the matched captures above.
- **CTest.** 126 of 131 on both architectures, the five known failures. The i686 tests need the private toolchain's library path, as the flights do.

**How the rule is met.** Pictures are byte-identical in every matched pair on both builds, at Max and Extreme. One path serves every system, with no reduced variant, and a declined cell still runs the lifted loop. The gain comes from work every system does for each city face. The T43 is not measured; its testing stays deferred.

**Not done.**

- **The resident buffers and the material memo** on both renderers, which take on the per-face submission measured above. They were not started in this session. *(Later on 11 December 2026: the material memo was added; [see the later entry](#resident-a1-memo).)*
- **The random-input harness.**
- **The switch's default** stays off until the user accepts the change.

<a id="resident-a1-path"></a>
## 11 December 2026 · Rewrite 3: the resident path draws city cells without the lifted loop, with identical pictures

**Request.** After the [A0 and first A1 report](#resident-a0-a1), the user said "good job, continue". This session continued stage A1 in the `performance-rewrite` worktree. Nothing is committed, merged or installed, and T43 testing stays deferred.

**What changed.** Details are in the [guide](GPU-RESIDENT-GEOMETRY.md#stage-a1-resident-path-11-december-2026).

- **The switch.** `GP_RESIDENT_WORLD=1`, off by default, makes `gp_resident_world_faces()` return 1 at `476DD6` for every city cell the computation takes, so the lifted `489158` is skipped. [resident_world_draw.c](../src/render/resident_world_draw.c) then does what the loop does:
  - each face goes through the bridge's own submission;
  - the face's texture reference, `52A327` and cache-list steps of `48A5F7`–`48A68C`;
  - the back-edges at the loop's own points, handing the machine over when one falls due;
  - after the last face, the projected vertex records and scratch words.

  A declined cell runs the lifted loop.
- **The bridge.** In [engine_bridge.c](../src/render/engine_bridge.c), `textured_variant()` is split into the decoder and `textured_submit()`, which the resident path reaches through `gp_native_engine_textured_submit()`. The fade word for fog is now a parameter, read from `53E070` on the decoder path, so the decoder path does the same work as before.
- **Registers.** `gp_resident_world_faces` is now a `publish` handoff in [lifted-native-handoffs.json](../evidence/lifted-native-handoffs.json), because a texture's first draw calls guest code on the guest stack. `scripts/integrate_register_handoffs.py` regenerated the four lifted units that call it.
- **Oracle.** `GP_RESIDENT_ORACLE` now also checks the loop's back-edges (leaving out those of guest code the bridge runs) and replays the cache-list steps on a private overlay.
- **Guest dumps.** [model_oracle.c](../src/model_oracle.c)'s dump line now gives the stack pointer.
- **Pace.** [bench_input.c](../src/bench_input.c) gains `GP_BENCH_PACE_MS`, benchmark only and off by default. With the fixed clock, it holds each gameplay frame to a fixed wall-clock time, so the real-time threads see the same time per frame in builds of different speed ([BENCH-DETERMINISM-20261209.md](BENCH-DETERMINISM-20261209.md#fixed-clock)).

**How it was checked.** Max, city sections, fixed clock, 1,920 × 1,080, private HOME, INI and saves, offscreen with silent audio.

- **Oracle.** x86-64 `e81c1098…`: 2,780,810 city cells and 44,492,960 faces with no face, end-state or back-edge difference. The cache-list replay differed in 7 objects of the first game pass, where a texture's first use runs `47F8B8` inside the loop and the resident path makes the same call. The i686 player `e750eb86…` gave the same counts and results.
- **Pictures.** In twelve x86-64 flights, six with the switch off and six on, every flight whose mission start took 1,645 frames drew the same `world-after` and emission captures (`ac7f7649…`), and so did every flight at 1,644 frames (`8cbf42a2…`). The baseline `d6406c1e…` drew the same 1,645-frame capture, and the first piece's player `6e3cbb1c…` the same 1,644-frame one. On i686, two switch-off and two switch-on flights at 1,644 frames drew the same captures, and two more switch-on flights drew the same as each other at 1,645 frames; both match the x86-64 captures at those counts byte for byte.
- **Frame logs.** Every switch pair, and the baseline against the switch on, drew the same draws, triangles, packets, casters and shadow groups in every city frame.
- **Guest dumps.** They are not byte-identical. Details are in the [guide](GPU-RESIDENT-GEOMETRY.md#guest-dumps-at-an-equal-pace).
  - **First attempt.** The first version took an object's back-edges after its last face. That moved hand-overs past the cache-list moves, and the dumps differed by 135,307 bytes in the texture cache manager and its heap. Taking them at the loop's points removed that.
  - **Speed.** Without a pace, what remained beyond run-to-run noise followed speed. For example, the radio-message timer `531778` kept 3,500 ms with the switch on, 3,003 with it off, and 2,506 in a slower lifted flight (the oracle). Five textures of the cache list were in a different order.
  - **At an equal pace** (50 ms a frame, four x86-64 flights of `d5eb6ef9…`, alternating), the radio timer, the texture cache list and the main stack below its pointer were identical in all four flights at passes 2,000, 5,000 and 7,000. Beyond the noise, 3 or 4 bytes still differ in the game allocator's data area at `8002A0`–`8003B0`, and 68 to 104 bytes in the heap page its word at `8003B0` points into. Each build reproduces its own values. The rest of the 823, 108 and 441 bytes is in two areas that differ run to run anyway.
  - **Cause not shown** *(superseded later on 11 December 2026: the cause was an uninitialised stack word, not the audio thread; see [the later entry](#resident-a1-stack))*. City drawing calls game code only through the texture lookup in the shared submission. The likely cause is the audio thread, which runs the game's stream reader in real time ([mss.c (reference)](HISTORICAL-REFERENCES.md#ref-95eebe6b11da)) and can reach the allocator before or after a main-thread allocation depending on how long the frame's work takes. That is not yet shown. The next check is a log of the allocator's calls by thread.

**Timing.** Workstation, Max, 1,080p, the city sections. Without the part timer, the work per frame fell:

| Build | `city-turn` | `city-ahead` |
| --- | --- | --- |
| x86-64 | 15.12 → 11.96 ms (×1.26) | 29.17 → 22.34 ms (×1.31) |
| i686 | 20.53 → 16.92 ms (×1.21) | 39.51 → 31.84 ms (×1.24) |

With `GP_FRAME_PARTS=cpu` (two flights a side), the engine part fell by 1.7 to 5.0 ms and the bridge part by 1.8 to 4.0 ms; drawing and shadows did not change. The bridge part now holds the computation and the per-face submission. The [guide](GPU-RESIDENT-GEOMETRY.md#timing) has the table. The plan's estimate for all of Phase A was 1.5 to 1.9 times; models and the resident buffers are still to come.

**How the optimisation rule is met.**

1. **Pictures.** Byte-identical captures, through the same submission with the same values.
2. **Every system.** One path for x86-64 and i686 and for both renderers, which share the submission. There is no reduced path, and a declined cell runs the lifted loop.
3. **General gain.** It removes CPU work every system does for each city face: the lifted loop and the decoder. Measured on the workstation only; the T43 stays deferred.

**Builds and tests.** The flights above used players x86-64 `e81c10984d5c2639…` and i686 `e750eb860e9834e2…`. The final players, x86-64 `d5eb6ef93d2b4952…` and i686 `51f95046e87da109…`, add only the pace switch. All are built from the private trees `gp1/.local/rewrite3/build` and `build32`. The full CTest suite, run the same way as for the [first piece](#resident-a0-a1), gave 126 of 131 on both builds, before and after the pace switch, with the same five known failures. `lifted-native-register-handoffs` passes with the `publish` change.

**Not done.**

- Resident buffers on both renderers and the material memo. The per-face identity, material and batching work remains.
- The switch on Extreme and on the full route.
- The random-input harness.
- The allocator call log that would explain the last dump difference *(done later on 11 December 2026, [later entry](#resident-a1-stack))*.
- The switch's default stays off until the user accepts the change.

<a id="resident-a0-a1"></a>
## 11 December 2026 · Rewrite 3: stage A0 passes its gate, and stage A1's computation matches the current path exactly

**Request.** The session that planned Rewrite 3 started this one to begin it: stage A0 of the [plan](GPU-RESIDENT-GEOMETRY.md), and stage A1 if A0 passed its gate. The work stays in the `performance-rewrite` worktree. Nothing is committed, merged or installed, and T43 testing stays deferred.

**Setting up the worktree.**

- `gp1/generated` and `gp1/third_party/pcrecomp` were copied from the `shadow-gpu` worktree, and `gp1/local` links to the main checkout's. The main checkout's `generated` differs from `shadow-gpu`'s only in `recomp_0050.c`, by `fidelity`'s cockpit-shadow hooks. The integration scripts are unchanged between `0481623` and `cf81532` apart from `bench_shadows.py`, so `shadow-gpu`'s copy matches this branch.
- The worktree's `.local/toolchain` links to the main checkout's, so `bench_shadows.py` finds the i686 runtime libraries.
- Both private build trees (`gp1/.local/rewrite3/build` and `build32`) first rebuilt the committed `02ddd9a` players byte for byte: x86-64 `d6406c1e…` with the system GCC 13.3, i686 `ac7736e2…` with the main checkout's `tools/cc32` and the i686 toolchain file. CTest then gave the recorded result on both, except one test that failed because the hand-off manifest was edited during the run; it passed once the hooks were integrated.

**What changed in the code.**

- **Hooks around the face loops.** [integrate_resident_world.py](../scripts/integrate_resident_world.py), run by [lift.sh](../scripts/lift.sh), adds `gp_resident_world_faces()` before and `gp_resident_world_faces_done()` after each lifted call of `489158`, and the `linked` pair around each call of `48866C`. That is 8 call sites and 64 lifted copies; [resident-world-integration.json (reference)](HISTORICAL-REFERENCES.md#ref-77f9d655a075) records them. The four functions are in the [hand-off manifest](../evidence/lifted-native-handoffs.json). They return 0, so the lifted loops always run.
- **Survey** (`GP_RESIDENT_SURVEY`, [resident_world.c](../src/render/resident_world.c)). It counts, for each game pass, what the face loops met and drew, and what stage A1 could take. Its inputs come from three small observers: every face the bridge draws ([engine_bridge.c](../src/render/engine_bridge.c), [engine_polygon_variants.c](../src/render/engine_polygon_variants.c)), retained shadow receivers ([native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c)), and the route section ([bench_input.c](../src/bench_input.c)).
- **A1 computation and draw oracle** (`GP_RESIDENT_ORACLE`, [resident_world_draw.c](../src/render/resident_world_draw.c)). For each city cell, before the ordinary loop runs, it builds the shape cache and works out every face's corners, tint, texture, opacity and visibility, and the guest state the loop will leave. Then it compares them with what the bridge decodes and the guest holds afterwards. Two entry points serve it: `gp_engine_textured_corner()` in [engine_textured_variants.c](../src/render/engine_textured_variants.c) runs the decoder's own vertex conversion on one record; `gp_native_engine_world_view()` and `gp_native_engine_decoded_observer()` in the bridge give it the world view and each decoded face.
- Everything new is off unless its variable is set. Nothing here draws or writes guest memory.

**Players.**

| Player | x86-64 | i686 |
| --- | --- | --- |
| Rebuilt `02ddd9a` (baseline) | `d6406c1e…` | `ac7736e2…` |
| A0 survey, first flights | `c26508cd…` | `f70868c1…` |
| A0 survey, shape changes by owner | `b63195c4…` | `703c0377…` |
| A1 oracle flights | `31cf2a52…` | `8d6a6a32…` |
| Final, this entry's source | `6e3cbb1c…` | `d13db245…` |

The final players differ from the oracle players only in how the polygon-variant observer is set. That move fixed a link failure of `native-polygon-variants-test`, which `cmake --build` of every target found.

**Method.** Each flight is `scripts/bench_shadows.py run --mode hard --step-ms 7` (fixed game clock) through the private `gp1/.local/rewrite3/fly.py`. That wrapper takes its cases from the main checkout's private `framerate-4k-20261211/sweep.py`, which it reads and never edits: `max` (hard shadows and the Max options) and `P-extreme` (the Extreme preset). Each flight ran at 1920×1080 with SDL offscreen on NVIDIA EGL, dummy audio, CPUs 3–5 and 9–11, and a fresh private HOME, XDG tree, saves and INI. Nothing read or wrote `build/GPoliceNative.ini`. The route is `bench/t43-mission1.txt`, or a private copy of its sections up to `city-ahead`. Disc: English PC OEM v1.19.2 prepared image `26102bf8…`.

```bash
cd gp1/.local/rewrite3
python3 -B fly.py a0-max-64 max players/a0-64 env=GP_RESIDENT_SURVEY="$PWD/flights/a0-max-64.survey.csv"
python3 -B survey_report.py flights/a0-max-64.survey.csv flights/a0-max-64
python3 -B fly.py a1o-max-64 max players/a1o-64 route="$PWD/routes/t43-city.txt" env=GP_RESIDENT_ORACLE=1
```

**Stage A0 results.** The [plan's results section](GPU-RESIDENT-GEOMETRY.md#stage-a0-results-11-december-2026) answers all eight questions. In short:

- `476248` fills the lattice once a frame.
- `489434` neither clips nor tests back faces. A cell that straddles a frustum plane goes wholly to `48866C`, which is the clipping loop: the plan's "linked faces".
- City cells are lit, with a light table that changes from cell to cell.
- No code outside the drawing path reads the face loop's per-face writes.

| Max, per frame | `city-turn` | `city-ahead` |
| --- | ---: | ---: |
| Face draws from the two face loops | 11,525 | 24,374 |
| Faces A1 can take | 7,856 | 16,824 |
| Share | 68.2 % | **69.0 %** |

The share was the same on i686. Extreme takes 33.6 % and 32.8 %, because its shorter distance leaves fewer city cells and relatively more models. **The gate (60 % at Max `city-ahead`, no per-face reader) is passed.**

**Stage A1 results.** The [A1 section](GPU-RESIDENT-GEOMETRY.md#stage-a1-progress-11-december-2026) describes the computation and the oracle. Five oracle flights compared 10,257,980 city cells and 138,899,555 faces, with no difference in the decoded faces or in the end state:

- x86-64 and i686 at Max on the city sections;
- x86-64 at Max and at Extreme on the full route (157,388 faces dropped by the haze at Extreme, all reproduced);
- x86-64 at Extreme with `GP_HAZE_MODE=original`, which turns the radial haze off so the fade division runs: 1,319,031 faded faces.

No city cell was declined. Nothing draws through the resident path yet.

**Picture check.** Nothing in this entry changes drawing, so the check asks whether the instrumented player draws the same frames as the baseline.

- **First attempt, not a comparison.** The private route `routes/t43-city-cap.txt` used the route's `capture` steps. They fire on wall-clock time, so each flight captured a different game frame (game clock 66.2, 70.2 and 66.8 s for the first capture).
- **Method used.** The bloom pass's world-frame capture (`GP_BLOOM_CAPTURE_DIR`, `GP_BLOOM_CAPTURE_FRAME=1800`), Max, the city sections. `compare_pictures.py` and `compare_frames.py` in the private kit do the comparisons.
- **Same player `6e3cbb1c…`, oracle off and on.** All five flights (four off, one on) started on 1,644 frames. `world-after` (`8cbf42a2…`) and the emission buffer were byte-identical in all five.
- **Baseline `d6406c1e…`.** Four of five flights started on 1,645 frames, and their `world-after` was `ac7f7649…` every time. The fifth started on 1,644, but it captured frame 1,801, which drew no bloom source, so nothing was written. So no baseline capture shares a start count with an instrumented one, and the two builds' captures fall on different route frames. A byte comparison across the two builds is still outstanding. A1's drawing will be checked with a same-player switch (`GP_RESIDENT_WORLD`), which this split does not affect.
- **Frame logs, aligned on the first `city-turn` frame.** The baseline and the instrumented player, with the oracle off and on, drew the same draws, triangles, packets, shadow casters and shadow groups in every frame: 2,839 to 2,847 frames a pair.
- **`world-before` varies between runs.** This capture is taken before the bloom pass. It differed between runs of the same player with the same start count, by one 8-bit step in a few pixels (3 in the pair measured), while `world-after` matched. The baseline does the same, so this is a property of that capture, not of this change. It was not investigated further.

**Tests.** Every target was built in both trees, and the full CTest suite was run with a private HOME and XDG tree, SDL offscreen and dummy audio, and NVIDIA EGL (i686 with the sysroot's libraries). Both gave 126 of 131, the recorded result. The five failures are the known ones: three not run because the worktree has no `.venv` (`optional-resource-overrides`, `verified-oem-callback-integration`, `native-graphics-capabilities-original`), and the two stale mouse-menu tests (`native-mouse-menu-integration`, `native-mouse-original-hit-testing`). `lifted-native-register-handoffs` passes with the four new hooks.

**How the optimisation rule is met.** Nothing in this entry changes what is drawn. The hooks return 0, so the lifted loops run as before, and the survey and oracle only read. The picture check above shows the instrumented player draws byte-identical frames with the oracle off and on, and the same geometry as the baseline in every frame; the byte comparison across the two builds is still outstanding. The resident drawing that A1 will add must meet the rule with its own same-player picture comparison; the oracle is the first part of that proof.

**Next.** The rest of A1, as listed in the [plan](GPU-RESIDENT-GEOMETRY.md#what-remains-for-a1): resident buffers and per-object drawing on both renderers behind `GP_RESIDENT_WORLD`; the material memo; the per-face texture reference and cache-list effects; back-edge counts; the receiver test; then picture, guest-dump and timing checks.

<a id="gpu-resident-plan"></a>
## 11 December 2026 · Render thread on the roadmap, a plan for GPU-resident geometry, and the work moved to `performance-rewrite`

**Request.** Later on 11 December the user asked for three things:

- the render thread to go on the roadmap;
- an assessment of where and how to move GP1's geometry to the graphics card, with everything recorded;
- a new thread to begin the rewrite.

They then asked for this thread and the next to work on `performance-rewrite`.

**Branch.** This thread's work had been written into the main checkout, which is on `fidelity` with other uncommitted `fidelity` work. It was moved to a new worktree, `.local/worktrees/performance-rewrite`, on branch `performance-rewrite` at `cf81532`. The moved work was:

- the frame-rate guide and its evidence JSON;
- the dated sections in both games' development records, the GP1 handoff, README, graphics-menu guide and gap assessment;
- the SMAA and render-thread roadmap items.

Only those sections moved; the `fidelity` checkout keeps everything else it had. A copy of each moved section is in the main checkout's private `.local/thread-move-20261211/`. The frame-rate guide notes that its players carried two `fidelity` changes this branch lacks: cockpit shadows (`d28cc90`) and the uncommitted speed-scaled blur.

**Roadmap.** Two beta 3 goals were added to the [roadmap (reference)](HISTORICAL-REFERENCES.md#ref-a4f64f9b420a): the render thread (variant A, after or with Rewrite 3) and GPU-resident geometry.

**Assessment.** No game code changed, and nothing was built, flown or timed. [Plan](GPU-RESIDENT-GEOMETRY.md)

- **Sources read:** the lifted routines `476A0C`, `476DFC`, `47725C` and `47762C` in the main checkout's `gp1/generated/recomp_0074.c`; their callers and callees across `gp1/generated`; the bridge (`engine_bridge.c`, `engine_textured_variants.c`); and the renderer's scene shader.
- **Profile split:** `classify_city.py` (private, `gp1/.local/framerate-gap-20261209/`) over the 11 December Max 1080p profile, `CITY_ONLY=1`, sections `city-turn,city-ahead`: 1,418 frames, 14.092 ms of CPU a frame, 12.183 ms in the world pass.

**Findings.**

- **Where the world pass goes:**
  - City cells (`476A0C`) take 7.76 ms (6.99 ordinary faces, 0.77 linked faces).
  - Models (`487988`) take 3.54 ms (2.93 and 0.61).
  - Other work takes 0.89 ms.
  - Per-face work in all is about 10.5 ms.
- **City cells take their vertices from a per-frame lattice at `5338B0`** and never call the model transform `4875B8`. So the 9 December world-geometry survey covered models only.
- **The graphics card already receives whole-pixel positions, plus a depth and reciprocal worked out in C,** for every world face. The current path clips on the graphics card.

**Plan.**

- **Phase A** keeps faces, texture coordinates and material runs resident on the graphics card. Each vertex's position is still computed by the existing C code, so pictures are identical by construction. Its derived gain is 1.5 to 1.9 times the city frame rate.
- **Phase B** would move positions into vertex programs. The integer screen positions can be exact, but the float inputs may differ in the last bit, so Phase B needs a pixel comparison and possibly the user's decision.
- **Stages A0–A5 and B**, with gates and effort, are in the [plan](GPU-RESIDENT-GEOMETRY.md#stages-gates-and-effort).

**Labelled passages.** The 9 December "not exact" verdict was labelled with this date in the [gap assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#rewrite-3--gpu-resident-world-geometry-as-woj-does-it), the [rewrites guide](FRAMERATE-REWRITES.md#rewrite-3--world-geometry-survey) and the [frame-rate guide](FRAMERATE-4K-1080P-20261211.md#are-major-rewrites-needed).

**Next.** Stage A0 begins in a new session on this worktree.

<a id="framerate-4k-1080p"></a>
## 11 December 2026 · Frame rate at 1080p and 4K, from maximum settings down, against Weapons of Justice

**Request.** The user asked for frame-rate tests of GP1 at 4K and 1080p: settings at maximum first, then reduced. The aims were to find what makes the frame rate drop, to assess optimisation techniques, and to judge whether major rewrites are needed to reach the frame rates seen in Weapons of Justice. No source changed. Nothing was installed or committed. [Guide](FRAMERATE-4K-1080P-20261211.md) · [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-3baa176ae96f)

**Builds and data.**

| Item | Identity |
| --- | --- |
| GP1 x86-64, installed player used in place | `9117507ad151698d7a525a15e07fe481e7f38612d37f719c2b6b4dcdedbcdcf9` (87 flights) |
| GP1 i686 | `9d087d24e6ac5431b2212bed838204293182d00f4689bbc8c80504f072f8e0d9` (4 flights) |
| Weapons of Justice x86-64 | `861e6993bf4aaa78466fc52f21250afd9d470aec501da549c8e592d5d06983ab` (12 flights) |
| Disc | English PC OEM v1.19.2 prepared image `26102bf8…` |
| GP1 route | `bench/t43-mission1.txt` `ac122d48…` |
| WOJ input | `verification/t43/bench-patrol.pad` `e3eb1cb2…` |

Every GP1 `result.json` records the hash above, so no flight used another player.

**Method.** Each GP1 flight is `scripts/bench_shadows.py run` with a private HOME, saves and INI. It used SDL offscreen video on NVIDIA EGL, dummy audio and CPUs 3–5 and 9–11, with one `--ini` per option. The cases are in the private `.local/framerate-4k-20261211/sweep.py`, and the order flown is in `chain.sh`, `chain2.sh` and `chain3.sh`. At each of 1920 × 1080 and 3840 × 2160 the sweep flew:

- three Max repeats;
- 16 leave-one-out flights;
- the ladder through the five presets to a floor;
- seven single-change splits;
- `GP_FRAME_PARTS=cpu` and `=finish` flights;
- a SIGPROF-sampled profile of Max;
- i686 flights of Max and Extreme.

At 4K only, it also flew five splits of the Low preset. nvidia-smi sampled the GPU every 250 ms. WOJ flew `./play --native --first-mission --resolution RES --windowed --vsync off --frame-rate uncapped --frame-queue 1|driver` with three profiles: its shipped INI, an Extreme-matched profile and a Max-matched profile. It used private homes and the INI passed with `--config`. All flights ran on 11 December 2026 between 07:52 and 10:10 AEST.

**Results (measured).**

- **Max.** 1080p ran `city-turn` / `city-ahead` at 92.4 / 43.6 FPS; 4K at 87.7 / 40.2. Over open ground: 512 FPS at 1080p, 154.6 at 4K. The city is CPU-bound at both sizes: the swap takes 0.02 ms and the GPU is 25–58 % busy.
- **The city frame follows the face count.** Every city frame of the Max repeats fits 1.14 ms + 1.193 ms per 1,000 packets at 1080p, and 1.39 ms + 1.243 ms at 4K.
- **The settings that change the face count cost most** (`city-ahead`):
  - Unlocked distance: 9.0–10.3 ms.
  - Full Detail: 4.9–5.7 ms.
  - Full ground: 5.0 ms.
  - Further against Very Far view depth at Medium: 4.3 ms. This is the whole Medium-to-Low step.
  - Near against Very Far at Original: 1.5 ms.
- **Other settings, compared at the same packet count:**
  - Shadows Extreme: 1.2–1.9 ms.
  - At 4K only, bloom, blur and anti-aliasing: 0.7–1.1 ms each.
  - Everything else: within noise.
- **4K over open ground:**
  - SMAA: 2.7–3.0 ms, against 4× MSAA's 1.9 ms. Medium and Low are therefore slower than High and Extreme there.
  - Remastered blur: 2.5 ms.
  - Bloom: 1.5 ms.
  - Full Detail: 3.9 ms (0.1 ms at 1080p; cause not found).
- **Frame parts at Max, 1080p `city-ahead`:** `bridge` 13.84, `engine` 8.17, `draw` 2.97, `shadows` 1.32 ms.
- **Profile, Max city frames:** the port's own world-pass work takes 9.21 of 14.09 ms (65 %). The recompiled original takes 2.97 ms (21 %).
- **i686:** 1.27–1.55 times slower than x86-64 in the city.
- **Low at 4K** runs `city-turn` slowly for its first 7–8 s. This is GPU work left over from loading frames drawn at about 2,000 FPS. With mipmapped filters the same backlog shows instead as one 2–11 s final load frame. A GPU wait before each present removes it (121 FPS from the first second). It was seen offscreen only.
- **WOJ, same day.**
  - 1080p `city-turn` / `city-ahead`:

    | Profile | FrameQueue 1 | Driver queue | GP1 |
    | --- | --- | --- | --- |
    | Extreme | 347.9 / 369.0 | 446.2 / 477.8 | 153.5 / 94.6 |
    | Max | 202.8 / 173.8 | 293.0 / 217.8 | 92.4 / 43.6 |
    | Shipped | 269.1 / 296.0 | — | 167.1 / 102.5 (Medium) |

  - 4K: Extreme 180.1 / 198.8 at FrameQueue 1, Max 89.5 / 94.5, shipped 115.3 / 133.1.
  - In the city WOJ is 2.2–5.1 times faster at 1080p and 1.0–2.9 times at 4K. Outside the city GP1 is as fast or faster, except over the ground at 4K against WOJ's driver queue.
  - All 12 WOJ flights exited 0 with no shadow error.

**Assessment (derived).**

- Matching WOJ's 1080p city still needs a 74–75 % cut in GP1's `city-ahead` frame. Only GPU-resident geometry (Rewrite 3, not pixel-exact) reaches that.
- At 4K, an exact native pipeline plus cheaper GPU effects would come close: about 170–175 FPS against WOJ's 199.
- New exact candidates:
  - **SMAA blending weights limited to edge pixels.** Exact by construction, every SMAA-capable system.
  - **A pipelined render thread.** Up to 16–22 % of the city CPU frame on multi-core CPUs, none on a single core, so it is the user's decision.
  - **Limiting loading frames,** after a check in a real window.

[Techniques table](FRAMERATE-4K-1080P-20261211.md#optimisation-techniques-assessed) · [Verdict](FRAMERATE-4K-1080P-20261211.md#are-major-rewrites-needed)

**Later on 11 December 2026: SMAA on the roadmap, and the render thread worked out.** The user asked for the SMAA change to go on the roadmap. It is now a beta 3 goal for both games in the [roadmap (reference)](HISTORICAL-REFERENCES.md#ref-a4f64f9b420a), because Weapons of Justice's `smaa_pass` in `gp2/native/mission/graphics.cpp` also runs the weight pass on every pixel.

The user also asked for the render-thread option to be expanded, and whether it would help if more of GP1's rendering moved to the GPU. Nothing was built or flown; the figures are derived from this entry's Max city profile and WOJ's flights. [Section](FRAMERATE-4K-1080P-20261211.md#a-render-thread-now-and-after-a-gpu-resident-world)

- **Source facts.**
  - Every OpenGL call is in the renderer's own files, behind 79 `gp_render_*` functions.
  - Normal play reads nothing back from the GPU.
  - The bridge's textured-face entry writes no guest memory.
  - WOJ draws from one thread.
- **OpenGL alone on a second thread** makes the Max city frame about 15–20 % shorter.
- **Moving the bridge's decoding as well,** from copied face inputs, gives up to 1.4–1.8 times the frame rate. That is comparable to the exact native pipeline, and overlaps it.
- **After GPU-resident geometry,** a render thread still helps at 1080p on a CPU with a spare core: the frame is 20–35 % shorter, a larger share of a much smaller frame. At 4K, GP1's own GPU effects set the pace, so it helps little.
- **Costs in every case.** Up to one game-thread frame of extra latency. No gain on one core, where the same commands would run in place. Pictures stay identical only if each face's inputs are copied complete.
- **Recommended order.** Decide Rewrite 3 first.

In the guide's verdict, the line "both together: still roughly half WOJ's figure" was corrected, with its date: the exact pipeline plus the OpenGL thread gives about 4.2 ms, and WOJ stays 1.5–2 times faster.

**Not done.** The T43 was not measured (deferred). Nothing was built to test a technique. The `forward` section is excluded because its scene changes with the frame rate. One flight was made per case, except Max (three) and Low at 4K (two). The private reports are `report.py`, `loo.py` and `resid.py`, with `summary.json`, in `.local/framerate-4k-20261211/`; WOJ's are `report-woj.py` and `summary-woj-*.json` in `gp2/.local/framerate-4k-20261211/`.

<a id="speed-scaled-flight-blur"></a>
## 10 December 2026 · Speed-scaled flight blur from Weapons of Justice, with the player's craft kept sharp

**Request.** On 10 December 2026 the user asked for the following:

* Rewrite Weapons of Justice's Remastered blur for G-Police: pleasing, subtle, stronger with speed, and optimised. [GP2 record (reference)](HISTORICAL-REFERENCES.md#ref-7c6dbb9d8d13)
* Then port it to this game and add an option for it in the settings. The user chose to reuse the existing **Blur Mode** row.
* Ignore the cockpit, and the player's craft in third-person view.
* Test the frame rate in both games.

The work is on `fidelity` from `d28cc90`, uncommitted. Nothing was installed: every build went into a private folder, and `build/` and `build32/` still hold `984f059b…` and `a99611a6…`. *(11 December 2026: the final builds were [installed for testing (reference)](HISTORICAL-REFERENCES.md#ref-60498fea458c).)* [Guide (reference)](HISTORICAL-REFERENCES.md#ref-03a41be948f6)

**Change.**

* **Passes.** [flight_shutter.inc](../src/render/flight_shutter.inc) was rewritten.
  * It has five targets: the sharp copy, motion (RGBA16F), and the block, tile and neighbour maxima. It has three programs, a 3 % trail limit and 8-pixel blocks.
  * `shutter_exposure` holds the speed curve: 2,700 to 30,000 units per second, a 0.2 + 0.3 field ramp, a 0.35 turn share and a 0.95-field hit ceiling.
  * `shutter_transform` applies the partial camera turn (Rodrigues) and keeps the whole movement. `shutter_craft` maps eye space to the craft's axes.
  * `shutter_legacy_frame` logs once when the legacy renderer is asked for Remastered.
  * The previous-scene history, its ping-pong targets and the 65 % weights were removed. `GP_SHUTTER_TRACE=1` prints speed, exposure and turn share per world.
* **Shaders.** In [flight_shutter_glsl.h](../src/render/flight_shutter_glsl.h), the motion shader adds the craft box test. The reduction and gather shaders were generated from GP2's `shutter_shader.hpp` by a script. It removed the SMAA blend, because GP1 runs SMAA later on the whole image, and reads the centre colour with `texelFetch`.
* **Pose.** `gp_shutter_pose` in [native_render.h](../src/render/native_render.h) gains `craft`, `craft_basis`, `craft_low` and `craft_high`. `shutter_camera()` in [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) reads the player root's position (`root+0x68`) and basis (`root+0x36`) and the craft type, as the shadow code does. `gp_native_shadow_craft_bounds` in [native_shadow_mesh.c](../src/render/shadows/native_shadow_mesh.c) gives the Havoc's or Venom's mesh bounds. The Havoc's are x ±1,664, y ±1,675 and z −7,140 to 3,170; the Venom's are x ±2,697, y −1,092 to 1,248 and z −6,145 to 3,654. A 64-unit margin is added.
* **Menu.** The row's help line in [graphics_settings.c](../src/graphics_settings.c) now reads “Blur grows with flight speed; cockpit, HUD and craft stay sharp. Modern renderer.”, at 81 characters. The row, choices, key and grey-out are unchanged. `native_render.c` calls the legacy notice.
* **Tests.** [tests/flight_shutter_pixels.c](../tests/flight_shutter_pixels.c) was rewritten (380 checks). [tests/native_shadow_live.c](../tests/native_shadow_live.c) stubs the new bounds function.

**Craft mask.** The first version masked a sphere of radius 7,800 (Havoc) or 6,800 (Venom) around the craft's root. The root lies near the nose and the meshes reach 7,140 units behind it, so the sphere covered a large empty space ahead of the craft. It was replaced by the craft's own box. In the Mission 1 chase views both kept the craft identical to Off, and with the box the road blurs right up to the hull.

**Speeds (observed).** `GP_SHUTTER_TRACE` on Mission 1 at a fixed 7 ms step: hovering 140–710 units per second, and full thrust (W held) 30,700–31,300. Hence 2,700 and 30,000 here, against 4,000 and 45,000 in the sequel.

**The graphics-feature rule.** This is a new effect at the user's request, not an optimisation, so part 2 of the [rule](DEVELOPMENT.md#optimisation-rule) applies. The legacy renderer (OpenGL 1.4–2.1) greys the row out, as before, and now also logs once when a settings file asks for Remastered there: `[shutter] Remastered flight blur needs the OpenGL 3.0 renderer; the legacy renderer draws flight without blur`. A failed allocation logs `[shutter] Keeping sharp world: …` and draws sharp.

**Builds.** `.local/speed-blur-20261210/build.sh 64|32 [targets]` runs `tools/build gp1` in the offline build environment into that folder's `build64` or `build32`. It installs nothing.

| Player | SHA-256 |
| --- | --- |
| x86-64 `gpolice-native`, final | `9117507ad151698d7a525a15e07fe481e7f38612d37f719c2b6b4dcdedbcdcf9` |
| i686 `gpolice-native`, final | `9d087d24e6ac5431b2212bed838204293182d00f4689bbc8c80504f072f8e0d9` |
| Installed, compared against | x86-64 `984f059b…`, i686 `a99611a6…` |

**Data and machine.** PC OEM v1.19.2 snapshot `26102bf8…` with its data view. The runs used `scripts/bench_shadows.py run`, which gives each flight a fresh private HOME and XDG tree, empty saves and a private INI from `config/GPoliceNative.ini`. Overrides were `--mode hard` (Shadows 5), `Overlay.ShowFPS=false` and the stated `Graphics.BlurMode`. Video was SDL offscreen with NVIDIA EGL, at 1920 × 1080, with dummy audio. The GPU is a GTX 1660 SUPER with NVIDIA 580.196.07, on the OpenGL 3.2 renderer.

**Checks.**

* `flight-shutter-pixels-test MSAA SMAA`: 380 checks pass with `0 0`, `0 1`, `2 0` and `4 0` on x86-64, and `0 0`, `0 1` and `4 0` on i686 with the private i386 libraries. GP1 accepts MSAA 0, 2 or 4, and SMAA only without MSAA.
* Full suite in the offline environment (`ctest-all.sh`): 121 of 131 pass. The failures are the known two mouse tests and three tests that were not run. The other five are GL pixel tests that abort there for want of a display. Those five, and the three SMAA and aspect tests that skip there, pass when run directly on the offscreen driver.
* The configuration and settings subset (`ctest.sh`) passes 9 of 10, as before. `optional-resource-overrides` is not run.

**Flights and pictures.** The route was `.local/speed-blur-20261210/blur-route.txt`: hover, hold W, turn with D, then cycle views with C, with captures. The flights were `--step-ms 7`, so every player saved the same game frame. Mean absolute RGB difference from Off:

| Capture | New | Installed (old blur) | Pixels over 8 levels, new / old |
| --- | ---: | ---: | ---: |
| Hover | 0.000 | 0.022 | 0 % / 0.06 % |
| After 6 s of thrust (the craft had stopped against a building) | 0.000 | 0.023 | 0 % / 0 % |
| Full speed, turning beside a building | 8.05 | 5.38 | 27.1 % / 21.4 % |
| First view change (no cockpit) | 2.76 | 1.89 | 10.6 % / 6.7 % |
| Overhead chase view | 4.20 | 2.32 | 13.6 % / 7.0 % |
| Rear chase view | 2.72 | 3.36 | 9.7 % / 12.4 % |
| Rear chase view, turning | 2.77 | 3.30 | 10.0 % / 12.7 % |

In both chase views the craft's pixels equal Off, while the old blur smeared it. Its additive engine glows blur at their edges with the road behind them.

**Frame rate.** The route was `.local/speed-blur-20261210/blur-bench-route.txt`, in real time with no captures. It hovers for 8 s, holds W for 8 s, turns right for 4 s at full speed, switches to the overhead chase view for 8 s, then turns for 4 s. Runs were at 1920 × 1080, uncapped, pinned to CPUs 3–5 and 9–11, in the order installed, new, new Off, new Off, new, installed on x86-64, and installed, new, new, installed on i686. The FPS is the runner's per-section figure (`result.json`).

x86-64, FPS (first / second run):

| Section | Installed, Remastered | New, Remastered | New, Off | New against installed, mean |
| --- | ---: | ---: | ---: | ---: |
| Hover | 131.2 / 127.8 | 130.6 / 130.2 | 131.7 / 129.7 | +0.7 % |
| Full thrust | 198.4 / 192.1 | 193.9 / 195.0 | 199.5 / 195.7 | -0.4 % |
| Full speed, turning | 168.6 / 172.6 | 166.9 / 172.0 | 169.7 / 171.3 | -0.7 % |
| Overhead chase view | 384.4 / 356.9 | 387.2 / 345.7 | 393.7 / 387.2 | -1.1 % |
| Chase view, turning | 381.7 / 364.1 | 376.7 / 371.3 | 378.1 / 396.4 | +0.3 % |

i686, FPS (first / second run):

| Section | Installed, Remastered | New, Remastered | New against installed, mean |
| --- | ---: | ---: | ---: |
| Hover | 94.2 / 93.3 | 94.3 / 96.7 | +1.9 % |
| Full thrust | 144.0 / 143.4 | 139.4 / 145.0 | -1.1 % |
| Full speed, turning | 127.4 / 126.7 | 129.5 / 124.7 | +0.0 % |
| Overhead chase view | 284.3 / 293.0 | 259.4 / 295.7 | -3.8 % |
| Chase view, turning | 292.2 / 290.9 | 273.7 / 296.1 | -2.3 % |

Every difference between the new and installed blur is smaller than the spread between two runs of the same player: up to 10 % in the chase views. In this game the translated original engine sets the frame time, and the blur's GPU work hides behind it. Against Off, the new blur costs nothing measurable while the cockpit view is on screen. In the chase views, at 350–390 FPS, it costs about 3 to 6 % (one run of each was an outlier).

**Legacy renderer (observed).** The `legacy64` flight used `[Native] Renderer = legacy` with Remastered requested. It flew every section, drew flight without blur and logged `[shutter] Remastered flight blur needs the OpenGL 3.0 renderer; the legacy renderer draws flight without blur` once. The runner marks it failed only because it expects the GPU shadow backend, which the legacy renderer does not have.

**Reproduce.** Everything private is in `gp1/.local/speed-blur-20261210/` (with an `assets` link to `../../assets`):

* `build.sh 64|32 [targets]` builds the players;
* `ctest.sh` and `ctest-all.sh` run the tests;
* `blur-route.txt` and `flights/` hold the pictures;
* `blur-bench-route.txt` and `bench/` hold the timing;
* `chain.sh` runs the final frame-rate sequence for both games.

<a id="cockpit-shadows"></a>

## 10 December 2026 · Cockpit shadows, unshaded cockpit screens and their glow

**Request.** On 10 December 2026, for both games, the user asked for the following:

* At Medium and above, shadows should fall inside the cockpit when the player flies below another craft, at their correct size relative to the world.
* The screens and other lights in the cockpit should not darken.
* Bloom may be added to those screens and lights.
* The work goes on a branch called `fidelity`, and its effect on performance should be tested.

Weapons of Justice was done first, and this game follows it. The work is on `fidelity` from `cf81532`, uncommitted. Nothing was installed. *(Later on 10 December 2026: the final builds were [installed for testing (reference)](HISTORICAL-REFERENCES.md#ref-62e63ecb64e4), and the work was committed on `fidelity`.)*

**Change.**

* **Cockpit pass.** [cockpit_shadows.c](../src/render/shadows/cockpit_shadows.c) captures, places and clips. [cockpit_shadow_render.inc](../src/render/shadows/cockpit_shadow_render.inc) draws, on the 3.2 renderer and the legacy renderer. Two hooks in [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) bracket the original cockpit call. [vehicle_shadows.c](../src/render/shadows/vehicle_shadows.c) supplies the casters, the world blockers and the reach test. [native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c) supplies the blocker selection. [How it works](SHADOWS.md#cockpit-shadows).
* **Seam.** [integrate_native_shadows.py](../scripts/integrate_native_shadows.py) wraps all 36 copies of the call at `458A85`. The two hooks are listed as `arguments` handoffs in [lifted-native-handoffs.json](../evidence/lifted-native-handoffs.json). The observers are in [engine_live_material.c](../src/render/engine_live_material.c) and [cockpit_extension.c](../src/cockpit_extension.c).
* **Legacy stencil.** [legacy_render.inc](../src/render/legacy_render.inc) and [main.c](../src/main.c) request an 8-bit stencil for the legacy window when `[Shadows] Setting` is 3 or more, and record the bits obtained.
* **Lit masks and glow.** [catalog_cockpit_lit.py](../scripts/catalog_cockpit_lit.py) writes [cockpit_lit_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-ea6816ff5ea7) and the [evidence (reference)](HISTORICAL-REFERENCES.md#ref-a3fab9686354) (465 identities). [engine_texture.c](../src/render/engine_texture.c) registers the masks, and `bloom_mask` in [bloom_pass.inc](../src/render/bloom_pass.inc) uses them in the interface pass. [Selection and rule](SELECTIVE-BLOOM.md#cockpit-screens-and-lamps--10-december-2026).
* **Tests.** The new GPU fixture [tests/cockpit_shadows.c](../tests/cockpit_shadows.c) is the `cockpit-shadows-test` target. Like `native-shadow-stencil-test`, it needs a display and is not a CTest test. A reach case was added to [tests/vehicle_shadows.c](../tests/vehicle_shadows.c), and link stubs to six other tests.

**The graphics-feature rule.** Cockpit shadows are a new effect, not an optimisation. Where they cannot run, part 2 of the [rule](DEVELOPMENT.md#optimisation-rule) applies:

* A legacy window without a stencil buffer skips only the cockpit pass and logs why, once.
* The menu does not grey out Medium to Extreme there, because those tiers still choose their world casters, and the world shadows on that renderer need no stencil.
* The pass never runs where it cannot execute.

**Builds.** `.local/cockpit-shadows-20261210/build.sh 64|32` runs `tools/build gp1` in the offline build environment into that folder's `build64` or `build32`. It installs nothing. The i686 build's warnings are the existing third-party ones.

| Player | SHA-256 |
| --- | --- |
| x86-64, first complete build | `b5ca8f10ff2d33236415d6b23d790ae688fb4941693f362778e8145a0ad551e7` |
| i686, first complete build | `90ea0da66578689d07e7997777332ac31af84310574e61d8a9061de6e827e2bf` |
| Private probe, not in the source | `7ae5bfd0082f7f091b020dbd002bdcf8b71dcd00bc9d58fe44f6db907f395d75`: an earlier tree plus `GP_COCKPIT_SHADOW_PROBE=N`, which adds a caster N units above the eye every frame |
| Baseline: the installed players from `02ddd9a` | x86-64 `d6406c1e…`, i686 `ac7736e2…` |

**Verification (observed, 10 December 2026).** Settings for every flight:

* NVIDIA GeForce GTX 1660 SUPER, driver 580.196.07, OpenGL 3.2 and the GPU stencil backend;
* English PC OEM v1.19.2 image `local/original-v2.gpn` (`26102bf8…`);
* Mission 1 at 1920 × 1080, offscreen, `--step-ms 7`;
* private homes, saves and INIs, and dummy audio;
* `[Shadows] Setting=5` unless stated.

Checks on the first complete build:

* **Fixture.** `cockpit-shadows-test` passed on x86-64 with the 3.2 renderer, the legacy renderer (`GP_TEST_LEGACY=1`) and the legacy renderer without a stencil buffer (`GP_TEST_LEGACY=nostencil`), at 0, 2 and 4 samples, and on i686 at 0 and 4 samples. The run command was `.local/cockpit-shadows-20261210/priv.sh env GP_TEST_LEGACY=… build64/cockpit-shadows-test SAMPLES`. The configure step does not offer 8 samples.
* **Unit tests and checks.** These passed on both architectures: `native-shadow-stencil-test`, `native-shadow-live-test`, `vehicle-shadows-test` and `tests/native_shadow_integration.py`. These also passed:
  * `scripts/integrate_native_shadows.py --check`: 0 changed;
  * `scripts/integrate_register_handoffs.py --check`: 154 handoffs verified, 0 updated;
  * `scripts/catalog_cockpit_lit.py --check`: 465 identities match.
* **CTest.** On x86-64, 126 of 131 passed. The other five also fail on the baseline: three need a `gp1/.venv` that the sandbox lacks, and two are mouse-menu source checks whose expected values no longer match the source.
* **Traced flight** (`bench/shadow-capture-mission1.txt`, `GP_SHADOW_TRACE=1`, an earlier build `2fc62108…` with the same capture). The cockpit has 170 opaque faces each frame. There were 9 to 84 other casters, and none within the cockpit's reach (`near=0`): no craft passes over the player on this route.
* **Probe flight** (probe build, `GP_COCKPIT_SHADOW_PROBE=700`, route `.local/cockpit-shadows-20261210/probe-route.txt`: boot, Mission 1, capture, quit). The trace read `shades=1 pieces=773 runs=120 draws=243`. In the capture, the dashboard and struts darken under the caster, while the screens' symbols and the lamps keep their colour.
* **Glow** (probe route, installed player against the new one, `GP_BLOOM_TRACE=1`). The new build registered 31 `[cockpit-lit]` images, and the installed one none. With `Graphics.AntiAliasing=off`, 15,898 cockpit pixels brightened and none darkened. With the default SMAA, 36 edge pixels came out one or two levels darker: SMAA finds edges again around the new glow.

**Timing, first complete build** (`.local/cockpit-shadows-20261210/matrix.sh`). This ran `scripts/bench_shadows.py matrix` with `--route bench/shadow-mission1.txt --step-ms 7 --cpus 3-5,9-11 --repeats 1 --parts`, in ABBA order (baseline, candidate, candidate, baseline). FPS is the mean of the two flights of each player:

| Arch | Mode | city-turn | city-ahead | dive | ground | intro | load |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| x86-64 | hard (Setting 5) | 134.1 → 132.8 (−0.9 %) | 103.2 → 102.8 (−0.3 %) | 384.9 → 378.5 (−1.7 %) | 573.1 → 563.8 (−1.6 %) | 126.5 → 124.7 (−1.4 %) | 395.3 → 390.0 (−1.4 %) |
| x86-64 | medium (Setting 3) | 139.4 → 141.0 (+1.1 %) | 107.3 → 106.6 (−0.7 %) | 420.4 → 412.9 (−1.8 %) | 637.9 → 634.9 (−0.5 %) | 125.4 → 125.6 (+0.1 %) | 404.7 → 401.1 (−0.9 %) |
| i686 | hard (Setting 5) | 100.1 → 99.5 (−0.6 %) | 77.6 → 77.3 (−0.3 %) | 293.1 → 294.8 (+0.6 %) | 443.8 → 442.0 (−0.4 %) | 93.4 → 94.6 (+1.3 %) | 312.7 → 315.5 (+0.9 %) |

The x86-64 hard flights were consistently a little slower: 0.03 to 0.07 ms a frame. The frame parts put the difference in `bridge` (0.01 to 0.08 ms) and `draw` (up to 0.02 ms), where the cockpit's 170 faces were captured every frame, and 0.01 to 0.02 ms in `shadows`. None of these frames had a caster near the cockpit. So this cost bought no picture.

The `boot` section is left out of the table. It times only the first 30 or so flight frames and skips the first. The one-time shadow setup, about 150 ms in every build, lands either in that skipped frame or in the next. So `boot` read 124.1 → 75.3 FPS at hard and 79.5 → 75.9 at medium, but the total shadow time in the section was 158 to 165 ms in all eight flights.

**Worst case** (probe build against itself, the candidate with `GP_COCKPIT_SHADOW_PROBE=700`, x86-64 hard, the same matrix). Every frame shades the cockpit:

| Section | FPS | `shadows` part, ms |
| --- | ---: | ---: |
| city-turn | 131.8 → 127.6 (−3.2 %) | 0.62 → 0.84 |
| city-ahead | 102.3 → 100.6 (−1.7 %) | 0.66 → 0.77 |
| dive | 379.9 → 371.1 (−2.3 %) | 0.32 → 0.38 |
| ground | 563.4 → 553.8 (−1.7 %) | 0.27 → 0.30 |
| load | 388.8 → 366.7 (−5.7 %) | 0.13 → 0.22 |

The other frame parts did not change, so the pass costs 0.02 to 0.21 ms of processor time a frame while a craft is overhead. Its GPU work stays inside the frame time.

The answer was the sequel's: skip the capture unless some caster is within the cockpit's reach. That build is measured below.

**Reach test (later on 10 December 2026).** `gp_vehicle_shadows_cockpit_near` and the reach check in `gp_native_shadow_live_cockpit_begin` work as described in the [guide](SHADOWS.md#cockpit-shadows). This is an optimisation of the new pass, so part 1 of the rule applies:

* **Same pictures.** A skipped frame is one on which `gp_cockpit_shadows_finish` would have found no caster near the cockpit and drawn nothing. The flights below compare captures with the first complete build.
* **Every system.** The test runs on both renderers and both shadow backends. The CPU backend computes the footprint, and the GPU backend reads its cached pose bounds. The unit test checks that both give the same answer at the edges.
* **General gain.** It removes the capture, the placement and the caster transforms from frames with nothing overhead.

A cockpit captured beyond the reach switches the test off for the session, with a log line, so a wrong assumption costs speed, never a shadow. Weapons of Justice received the same guard. It fired there for three of the five cockpits, whose fixed 2,048 reach was too small, so that game now measures each cockpit's reach instead ([its record (reference)](HISTORICAL-REFERENCES.md#ref-30138929758e)). This game's cockpit was measured at 1,920 units at most, and the traced flight below did not log the guard.

| Player | SHA-256 |
| --- | --- |
| x86-64, final | `984f059b4de946b725e399aff01c5ececb53136352a6d07869cd3d11923458b5` |
| i686, final | `a99611a686b70bd7000a43733a94830b6fd8bbd746ea39eac614a8dc9a2bbfc0` |

Checks on the final build:

* `vehicle-shadows-test` passed on x86-64 and i686, including the new reach cases. The first build attempt failed to compile the test (a second `eye` in `main`). The build script exits with the last target's status, so the failure showed only in the log. It was fixed by renaming the variable, then rebuilt and rerun.
* `cockpit-shadows-test` passed on all the configurations listed above, on both architectures. So did `native-shadow-stencil-test` and `native-shadow-live-test`.
* These passed again: `tests/native_shadow_integration.py`; `integrate_register_handoffs.py --check` (154 verified); `integrate_native_shadows.py --exe local/baseline/wine-prefix/drive_c/GPoliceData/GPOLICE.EXE --check` (0 changed); and `catalog_cockpit_lit.py --check` (465).

**Pictures (reach build).** `.local/cockpit-shadows-20261210/pics2.sh` flew `bench/shadow-capture-mission1.txt` at Setting 5 (hard) with the first complete build and with the reach build, on x86-64 and i686. All six captures (`city-turn`, `city-ahead` and `ground` on each architecture) were byte-identical between the two builds. A traced x86-64 flight (`GP_SHADOW_TRACE=1`) logged no cockpit capture and no `cockpit reaches` line: on this route no craft comes within reach. The script's first run lost its captures, because the capture folders did not exist; it now creates them, and the run above is the second.

**Timing of the reach build** (`.local/cockpit-shadows-20261210/matrix2.sh`, observed). This used the same route, settings and ABBA order as the first matrix, against the installed players.

| Arch | Mode | city-turn | city-ahead | dive | ground | intro | load |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| x86-64 | hard (Setting 5) | 131.9 → 133.9 (+1.5 %) | 103.2 → 103.6 (+0.4 %) | 377.3 → 385.8 (+2.2 %) | 566.0 → 570.4 (+0.8 %) | 125.9 → 123.6 (−1.8 %) | 395.9 → 393.0 (−0.7 %) |
| x86-64 | medium (Setting 3) | 142.9 → 142.2 (−0.5 %) | 109.0 → 108.2 (−0.8 %) | 424.9 → 419.1 (−1.4 %) | 646.3 → 639.1 (−1.1 %) | 127.2 → 126.8 (−0.3 %) | 405.2 → 402.2 (−0.8 %) |
| i686 | hard (Setting 5) | 101.1 → 100.1 (−1.1 %) | 78.5 → 77.6 (−1.2 %) | 294.2 → 293.5 (−0.2 %) | 448.5 → 445.5 (−0.7 %) | 94.5 → 93.4 (−1.2 %) | 321.5 → 320.8 (−0.2 %) |

On x86-64 hard, the `shadows` part in `city-turn` read 0.63 and 0.58 ms with the installed player and 0.58 and 0.59 with the reach build. The first build's 0.01 to 0.02 ms there, and its `bridge` and `draw` cost, are gone. `boot` again read −5.8, +4.1 and −2.7 % for the reason given above.

The i686 loss sat in `bridge`: 3.50 to 3.52 ms with the installed player and 3.63 to 3.64 ms with the reach build. `bridge` does not contain the reach test or the capture. `.local/cockpit-shadows-20261210/matrix3.sh` therefore ran two more i686 hard matrices:

| Comparison | city-turn | city-ahead | dive | ground | intro | load |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| A: first complete build → reach build | 99.2 → 100.8 (+1.5 %) | 77.2 → 78.1 (+1.2 %) | 294.2 → 294.4 (+0.1 %) | 442.4 → 444.6 (+0.5 %) | 93.7 → 93.8 (+0.1 %) | 315.3 → 315.7 (+0.1 %) |
| B: reach build → the same build with `GP_COCKPIT_SHADOWS=0` | 100.1 → 100.2 (+0.2 %) | 77.7 → 77.4 (−0.3 %) | 291.8 → 291.4 (−0.1 %) | 443.0 → 441.7 (−0.3 %) | 93.7 → 93.4 (−0.3 %) | 320.3 → 325.2 (+1.5 %) |

* **A.** The reach build is faster than the first build where that build captured the cockpit: `shadows` went from 1.21 and 1.16 to 1.10 and 1.11 ms in `city-turn`.
* **B.** This compares one player with itself, so its spread, −0.3 to +1.5 %, is the run-to-run noise. Within that noise, the cockpit pass costs nothing in a normal flight.
* **`bridge`.** In these runs `bridge` ranged from 3.49 to 3.64 ms for the same builds, so the i686 difference in the matrix above is noise in a part the change does not touch.

**Conclusion (part 1 of the rule).** The reach test meets all three conditions:

* **Same pictures.** The captures above are byte-identical to the first complete build's.
* **Every system.** It runs on both renderers and backends.
* **General gain.** It removes the capture from every frame without a craft in reach.

A normal flight is within noise of the installed player. A craft overhead every frame still costs what the worst-case table shows, because such a frame is always within reach.

**Documents.**

* [Shadow guide: cockpit shadows](SHADOWS.md#cockpit-shadows) (new section, with dated notes in the settings tables).
* [Selective bloom: cockpit screens and lamps](SELECTIVE-BLOOM.md#cockpit-screens-and-lamps--10-december-2026) (new section).
* [Graphics Setup](GRAPHICS-MENU.md), the [README](../README.md) and the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01).
* Weapons of Justice's matching change is [in its record (reference)](HISTORICAL-REFERENCES.md#ref-30138929758e).

<a id="soft-shadows-retired"></a>

## 10 December 2026 · Soft shadows retired behind a hidden flag

**Request.** The user decided to retire soft shadows after a visual review of Weapons of Justice's feather, which was adapted from this game's and uses the same algorithm. The instruction was to lock it behind a hidden INI flag and document what to add to enable it. The documents must explain that it was unfinished and abandoned, and why: hard shadows suit G-Police's aesthetic and technical limitations better. The user asked for the same in this game ("look in original gp too"). [Review and reasoning (reference)](HISTORICAL-REFERENCES.md#ref-a93294690852)

**Change.**

* [`config_schema.inc`](../src/config_schema.inc) marks `[Shadows] SoftnessPixels` as retired (status 2). It adds `[Shadows] EnableAbandonedSoftShadows`, a boolean that defaults to `false`, also with status 2. The schema is strict, so the flag has to be a real key.
* `gp_config_shadow_softness` in [`config.c`](../src/config.c) returns `SoftnessPixels` only when the flag is `true`. [`main.c`](../src/main.c) uses it for the startup render options and for Graphics Setup's `gp_render_update`. At startup it logs either that a radius was ignored or that the feature was unlocked.
* [`config/GPoliceNative.ini`](../config/GPoliceNative.ini) and [`config/GPoliceLegacy.ini`](../config/GPoliceLegacy.ini) no longer list `SoftnessPixels`.
* [`tests/config.c`](../tests/config.c) checks the following:
  * neither key is in the template it is given;
  * a radius alone and the flag alone stay hard;
  * the flag unlocks the radius, from a call and from a file;
  * an invalid flag value is rejected.
* The `soft` mode of [`scripts/bench_shadows.py`](../scripts/bench_shadows.py) sets the flag.
* The renderer, the feather shaders, `GP_SHADOW_FEATHER` and the GPU fixtures, which set `gp_render_options.shadow_softness` directly, are unchanged.

**Builds.** These are private builds from the working tree on `performance-rewrite` (`3c5288b` plus these changes). `.local/soft-retire-20261210/build.sh 64|32` runs `tools/build gp1` in the offline build environment, into `.local/soft-retire-20261210/build64` or `build32`. It installs nothing.

| Player | SHA-256 |
| --- | --- |
| x86-64 `gpolice-native` | `d6406c1e630552010939d6be5052720fe21f20f4803bb7fa77321135b2380e6b` |
| i686 `gpolice-native` | `ac7736e21188cc36f8152347e2989502872178ae174bca1a2dce917d8dc63858` (built; not flown) |
| Installed, unchanged | x86-64 `80be201e…`, i686 `5573ac66…` *(later on 10 December 2026: replaced by these players, committed as `02ddd9a`; [install entry (reference)](HISTORICAL-REFERENCES.md#ref-ec8b19858f8d))* |

**Verification (observed, 10 December 2026).**

* **Tests.** `.local/soft-retire-20261210/ctest.sh` built every target in the offline environment and ran `ctest -R "configuration|settings|world-options|graphics-menu|resource-overrides"`. These nine tests passed:
  * `native-configuration` (`config-test` with the native template);
  * `legacy-configuration`;
  * `native-keyboard-settings` and `native-world-options`;
  * `native-settings-migration` and `native-settings-persistence`;
  * `native-graphics-settings`, `native-graphics-menu-integration` and `native-graphics-menu-input`.

  `optional-resource-overrides` did not run, because it needs `gp1/.venv`, which the sandbox lacks; it does not touch shadows.
* **Pictures.** `.local/soft-retire-20261210/flights.sh` ran `scripts/bench_shadows.py run … --bits 64 --route bench/shadow-capture-mission1.txt` (`bf4a4cce…`) with `--step-ms 7 --cpus 3-5,9-11 --ini Overlay.ShowFPS=false` and `GP_BENCH_CAPTURE_DIR`. Settings:
  * Mission 1 at 1920 × 1080, offscreen.
  * NVIDIA GeForce GTX 1660 SUPER, driver 580.196.07, OpenGL 3.2, GPU stencil backend.
  * English PC OEM v1.19.2 image `local/original-v2.gpn` (`26102bf8…`).
  * Private homes, saves and INIs, dummy audio.

  "Before" is a copy of the installed `80be201e…`.

  | Flight | Compared with | Identical captures |
  | --- | --- | ---: |
  | After, hard | before, hard | 3/3 |
  | After, hard with `SoftnessPixels=6` (locked) | before, hard | 3/3 |
  | After, `--mode soft` (flag and 6 px) | before, `SoftnessPixels=6` | 3/3 |
  | Before, `SoftnessPixels=6` | before, hard | 0/3 (the feather is visible) |

  The logs showed `[config] retired [Shadows] SoftnessPixels=6` and `EnableAbandonedSoftShadows=false`, the ignored-radius message, and the unlocked message.
* **Not repeated.** *(Later on 10 December 2026: the [install entry (reference)](HISTORICAL-REFERENCES.md#ref-ec8b19858f8d) added i686 picture comparisons.)* The first attempt (`flights-failed-no-assets`) exited with status 64 in every flight, including the unchanged player. The copied players had no `../assets` beside them, so the menu master pack was missing. A link `.local/soft-retire-20261210/assets -> ../../assets` fixed it. No i686 flights, Mesa runs or frame-time measurements were made. Hard shadows run the same code as before, and the feather costs nothing at radius 0.

**Documents.**

* [Shadow guide: retired soft shadows](SHADOWS.md#retired-soft-shadows) (new section).
* Dated labels in the [README](../README.md), [configuration](NATIVE-CONFIG.md), [baseline](NATIVE-BASELINE.md), [testing](TESTING.md), [renderer](NATIVE-RENDERER.md), [renderer tiers (reference)](HISTORICAL-REFERENCES.md#ref-22495be41dd5), [engine architecture](ENGINE-ARCHITECTURE.md) and [roadmap (reference)](HISTORICAL-REFERENCES.md#ref-0d96796e2b2a).
* A new question in the [documentation index](README.md).
* Weapons of Justice's matching change is [in its record (reference)](HISTORICAL-REFERENCES.md#ref-f00b0e40b6d0).

<a id="woj-reference-shadows-20261210"></a>

## 10 December 2026 · Frame-rate gap assessment corrected: the WOJ reference flights had no shadows

**Finding (observed).** The 9 December [frame-rate gap assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md) compared GP1 with shadows on against WOJ flights that had none. Every offscreen WOJ flight turned shadows off on its first flight frame, because a stale OpenGL error from WOJ's loading screen reached its shadow pass. GP1 code and figures are unaffected. [Cause and fix in WOJ](../../gp2/docs/DEVELOPMENT.md#shadow-rewrites)

**Correction.** A dated note in the assessment ([WOJ flights without shadows](FRAMERATE-GAP-ASSESSMENT-20261209.md#woj-flights-without-shadows)) gives WOJ figures with shadows working. They come from two flights each of the WOJ control players `04e4d63b…` (x86-64) and `0704d857…` (i686), flown 10 December 2026 on the same route, settings and machine. The city gap becomes 1.9–3.4 times on x86-64 (was 3.1–5.0) and 1.8–2.8 on i686 (was 3.5–6.1). The assessment's original tables are kept. Its analysis of GP1's per-face cost and its rewrite levels still hold.

<a id="shadow-gpu-submission"></a>

## 10 December 2026 · Vehicle shadows: phase-ordered submission and cheaper receiver capture kept; OpenGL 4 submission built, measured and rejected

**Request.** After the [shadow CPU profile](#shadow-cpu-split) the user asked for GPU shadow submission as an OpenGL 4.0 feature, with older systems falling back to the earlier path. They also asked for the profile's other recommendations and for before and after screenshots. Mid-way they called a second screenshot run without the frame-rate counter needless, so it was stopped and its partial output deleted.

**Change** (branch `shadow-gpu` from `c4a762f`, fast-forwarded into `performance-rewrite`; [guide](SHADOW-GPU-20261210.md)):

* **Phase-ordered submission**, on every system that draws GPU stencil shadows. [native_shadow_stencil.inc](../src/render/shadows/native_shadow_stencil.inc) `stencil_group` runs each phase for a whole group of screen-disjoint casters, so programs and state are set once per phase rather than once per caster.
* **Cheaper receiver capture**, for every renderer with enhanced shadows. [native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c) unprojects two vertices at a time with SSE2 (`unproject_all`, bit-identical operations) and writes a receiver record only for kept triangles.
* **Tools.**
  - The `capture NAME` route step writes the next presented frame to `GP_BENCH_CAPTURE_DIR` ([bench_input.c](../src/bench_input.c), [bench/shadow-capture-mission1.txt](../bench/shadow-capture-mission1.txt)).
  - `compare_shadow_batches.py --candidate-env`.
  - A paired-against-scalar unprojection check in `native-shadow-surfaces-test`.

**OpenGL 4 submission: built, measured, rejected.**
* *Design.* Instanced draws covered up to 16 casters. Per-caster values came from a buffer texture, and `gl_ViewportIndex` selected each caster's scissor rectangle. It needed a 4.0 core context, `GL_ARB_viewport_array`, 16 viewports, its programs to compile, and a start-up scissor probe drawn exactly. [Design](SHADOW-GPU-20261210.md#opengl-4-submission-prototype-rejected)
* *Prototype.* The prototype made it the default where available and made `OpenGLVersion = auto` ask for a 4.0 context first.
* *Speed.* In the fixture it was 0.02–0.24 ms slower than phase-ordered submission. In game it was slower in every section: by 0.1–0.7 % on x86-64 and 0.6–1.4 % on i686. That fails point 3 of the [optimisation rule](DEVELOPMENT.md#optimisation-rule), a general gain.
* *Opt-in build.* The next build made phase-ordered submission the default, put OpenGL 4 behind `GP_SHADOW_SUBMIT=gpu`, and took the 4.0 request out of `auto`.
* *Rejected.* After seeing those results the user rejected the OpenGL 4 work. Its code, its switches (`GP_SHADOW_SUBMIT`, `GP_SHADOW_CHUNK`, the fixtures' `GP_TEST_GL_VERSION`) and its start-up log line were removed before the commit. The opt-in build is kept in the development checkout as the local tag `archive/shadow-opengl4-20261210` (`9e149d2`), which is on no branch and is not published.

Also during the prototype: on llvmpipe, sending flat coverage and the darkening composite through the geometry shader changed 29 edge pixels of the `many` scene. A bisection showed the composite caused it. Both phases went back to the earlier programs, one caster at a time, and llvmpipe then matched exactly.

**Builds** (bundled offline environment, SDK `c3353a5b…`, private build directories under `.local/shadow-gpu-builds/`):

| Build | Source | x86-64 player | i686 player |
| --- | --- | --- | --- |
| Baseline | `c4a762f` | `f238bbb0…` (byte-identical to the committed player) | `f105dc47…` |
| Screenshot baseline | `c4a762f` plus only the capture step | `69970347…` | – |
| Prototype | OpenGL 4 default, `auto` asks for 4.0 | `07137edd…` | `a5875ce8…` |
| Opt-in build | `9e149d2`: phase-ordered default, OpenGL 4 opt-in | `1cb74e6b…` | `989b35ef…` |
| Committed | this commit, OpenGL 4 removed | `80be201e…` | `5573ac66…` |

**Verification (observed).** Private HOME, XDG directories, saves and INI copies; SDL dummy audio; offscreen video, or a private Xvfb display for llvmpipe. Nothing read or wrote `build/GPoliceNative.ini`. PC OEM v1.19.2 snapshot `26102bf8…`. NVIDIA GeForce GTX 1660 SUPER, driver 580.196.07. Mesa 25.2.8 llvmpipe.

* **Pixels, depth/stencil and post-shadow state** (`compare_shadow_batches.py`, ten scenes per configuration, each also run with `GP_SHADOW_BATCH=0`):
  - Prototype, OpenGL 4 and phase-ordered each: 27/27 identical on NVIDIA x86-64 and i686, 18/18 on llvmpipe.
  - Opt-in build, default and OpenGL 4 each: 27/27, 27/27 and 18/18 identical. The start-up lines named the expected path in every run.
  - Committed players: 27/27 (NVIDIA x86-64), 27/27 (NVIDIA i686) and 18/18 (llvmpipe) identical (`compare-committed-*`).
  - The first i686 phase-ordered prototype run had one differing `GP_SHADOW_BATCH=0` scene and a failed depth read-back. Its rerun matched in full, and 12 repeats each of the baseline and candidate in that configuration all drew the same image. The cause is unknown; the run is kept as `compare-nvidia32-phase-run1`.
* **Unit tests** on the committed x86-64 and i686 builds, all passed: `native-shadow-surfaces` (1,229,700 vertices identical, paired against scalar), `vehicle-shadows`, `shadow-receivers`, `shadow-optimization`, `native-shadow-stencil-test` and `native-shadow-live-test`. On the opt-in build the GPU tests had also passed on every submission path, and `gpu` without a 4.0 context had stopped with its reason.
  - On the prototype, the full x86-64 CTest suite passed the same 126 of 131 tests as the baseline. The other five fail there too: three need a missing `.venv`, and two are stale mouse-menu source checks.
* **Screenshots.**
  - Setup: route `bf4a4cce…`, x86-64, 1920 × 1080, fixed 7 ms clock, INIs soft `509808c9…` and hard `8ba92993…`. The captures `city-turn`, `city-ahead` and `ground` were taken with the screenshot baseline and the prototype (OpenGL 4 soft and hard, phase-ordered soft).
  - Result: in all nine comparisons, every differing pixel (162 to 1,379) lies inside the frame-rate counter at the top right (x 1696–1914, y 7–33), whose figure is each run's real speed. Nothing differs outside it.
  - The opt-in build `1cb74e6b…` (soft, phase-ordered, 3.2.0 context) gave the same result: 677, 1,678 and 690 differing pixels, all inside the counter. The committed players run the same shadow source and were not captured again.
  - The logged game clock at each capture differed by up to 2.1 s between runs, while the pictures were identical.
  - The PNGs are disc-derived and stay private in `.local/shadow-gpu-20261210/shots/png/`.
* **Frame rates** (route `cc7f777e…`, `--step-ms 7 --cpus 3-5,9-11`, one ABBA block per mode, INIs soft `509808c9…`, hard `8ba92993…`, off `a08a6520…`; tables in the [guide](SHADOW-GPU-20261210.md#in-game-measurements)):
  - Prototype run phase-ordered, against `c4a762f`: x86-64 city +3.9 to +5.7 % with shadows, i686 +2.0 to +4.5 %; shadows-off control within 1 %. Every phase-ordered city flight beat every baseline city flight.
  - OpenGL 4 against phase-ordered, same player: −0.1 to −0.7 % on x86-64, −0.6 to −1.4 % on i686.
  - Opt-in build against `c4a762f`, both in 3.2.0 contexts (`matrix-final`, soft and hard): x86-64 city +3.2 to +3.9 % (soft `city-turn` 131.5 → 136.3 FPS), i686 +2.1 to +3.8 % (100.7 → 104.5). Every opt-in-build city flight beat every baseline city flight. `dive` gained 0.5–2.5 %; `ground`, with one caster, changed by −0.6 to +1.7 %.
  - Committed players against `c4a762f` (`matrix-committed`, soft only): x86-64 city +4.5 to +4.8 % (`city-turn` 129.6 → 135.8 FPS), i686 +2.9 to +3.9 % (99.2 → 103.1). Every committed-player city flight beat every baseline city flight. These baseline flights were slower than the morning's (129.6 against 131.5 FPS).
  - The prototype's larger x86-64 figure came mostly from slower baseline flights that morning (128.2 against 131.5 FPS), not from its 4.0 context.
* **Profile.** One flight each of `f238bbb0…` and the opt-in build `1cb74e6b…` (phase-ordered), hard shadows, x86-64, `--step-ms 7 --cpus 3-5,9-11`, with the stack sampler `stack64.so` (`c8a221b7…`, 2 ms of CPU time a sample). Analysed by `shadow_split.py` over the same 4,573 city frames. The sampler slows the game, so the figures locate time and are not frame rates.

| Shadow stage (main-thread CPU, ms a city frame) | `c4a762f` `f238bbb0…` | Opt-in build `1cb74e6b…` | Change |
| --- | ---: | ---: | ---: |
| OpenGL submission, including the driver (`gp_render_shadow_stencil`) | 0.500 | 0.286 | −0.214 |
| Receiver capture (`gp_native_shadow_surfaces_add_pair`) | 0.591 | 0.515 | −0.076 |
| Receiver index and per-caster selection | 0.164 | 0.156 | −0.008 |
| Caster gathering | 0.084 | 0.068 | −0.016 |
| Other shadow code (live world, caster collection, animation) | 0.482 | 0.461 | −0.021 |
| Not shadows | 7.256 | 7.195 | −0.061 |
| Whole frame | 9.080 | 8.682 | −0.398 |

  Submission fell by 0.21 ms a frame, inside the 0.1–0.25 ms [estimated](#shadow-cpu-split) for phase ordering. Receiver capture fell by 0.08 ms. Together, 0.29 ms matches the unprofiled flights: hard `city-turn` 7.36 → 7.09 ms and `city-ahead` 9.47 → 9.18 ms a frame. A first attempt passed the sampler from a path containing spaces, which `bench_shadows.py` refuses; the rerun used a copy without spaces. A baseline profile left half-written when its script was stopped was deleted and flown again.

**How the rule was met.**
1. *Same pictures:* zero 8-bit steps in every comparison. The llvmpipe edge difference of the prototype was removed, not accepted.
2. *Every system:* phase-ordered submission and receiver capture run on every system that uses them, including the i686 build. There is no reduced-quality path, and nothing is greyed out, because no effect changed.
3. *General gain:* fewer state changes and less capture work help every driver and CPU. The OpenGL 4 path did not gain, which is one reason it is gone.

The ThinkPad T43 was not measured: T43 testing is deferred.

**Not done.**
* AMD and Intel drivers, Windows and the T43 were not checked.
* The screenshots are x86-64 only.
* The screenshot rerun without the frame-rate counter was dropped at the user's request.
* The cause of the one-off i686 fixture difference is unknown.

**Commands.** In the [guide's reproduction section](SHADOW-GPU-20261210.md#reproduction). The flight matrices, from `gp1` with `P=.local/shadow-gpu-builds/players` of the shared root. `GP_SHADOW_SUBMIT` existed only in the prototype and opt-in builds:

```sh
python3 -B scripts/bench_shadows.py matrix .local/shadow-gpu-20261210/matrix-phase --baseline "$P/before/{bits}/gpolice-native" \
    --candidate "$P/after/{bits}/gpolice-native" --candidate-env GP_SHADOW_SUBMIT=phase --bits 64 32 --modes soft hard off \
    --repeats 1 --step-ms 7 --cpus 3-5,9-11
python3 -B scripts/bench_shadows.py matrix .local/shadow-gpu-20261210/matrix-gl4 --baseline "$P/after/{bits}/gpolice-native" \
    --candidate "$P/after/{bits}/gpolice-native" --baseline-env GP_SHADOW_SUBMIT=phase --bits 64 32 --modes soft hard \
    --repeats 1 --step-ms 7 --cpus 3-5,9-11
python3 -B scripts/bench_shadows.py matrix .local/shadow-gpu-20261210/matrix-final --baseline "$P/before/{bits}/gpolice-native" \
    --candidate "$P/final/{bits}/gpolice-native" --bits 64 32 --modes soft hard --repeats 1 --step-ms 7 --cpus 3-5,9-11
python3 -B scripts/bench_shadows.py matrix .local/shadow-gpu-committed/matrix-committed --baseline "$P/before/{bits}/gpolice-native" \
    --candidate "$P/final/{bits}/gpolice-native" --bits 64 32 --modes soft --repeats 1 --step-ms 7 --cpus 3-5,9-11
```

`before` links to `base-*`, `after` to `proto-*` and `final` to `final-*`, which held the opt-in build for `matrix-final` and the committed players for `matrix-committed`. The committed checks are in `committed-checks.sh`; their output was moved into the kit afterwards. Each architecture was run as a separate invocation (`--bits 64`, then `--bits 32`) for the first two matrices. Private kit and results: `gp1/.local/shadow-gpu-20261210/` of the main checkout.

<a id="shadow-cpu-split"></a>

## 10 December 2026 · Where the vehicle-shadow CPU time goes, and what the GPU could take

**Question.** After the [resolution measurement](#shadow-resolution-cost) showed that shadows cost CPU time rather than GPU fill, the user asked whether more of the shadow work could be handed to the GPU, and whether that would help. This is an assessment only; no code changed.

**Method.** Two flights of the installed x86-64 player `4d0c0d17…` on `bench/shadow-mission1.txt` (`cc7f777e…`), hard shadows and shadows off, 1920 × 1080. Both used `--step-ms 7 --cpus 3-5,9-11` and the private stack sampler `stack64.so` (`c8a221b7…`, copied from the Rewrite 2 kit to a path without spaces). The sampler records the main thread's stack every 2 ms of CPU time; it slows the game, so its figures locate time and are not frame rates. Flight INIs `8ba92993…` (hard) and `a08a6520…` (off), PC OEM v1.19.2 snapshot `26102bf8…`, private HOME, XDG directories and saves, silent audio. Analysis: `.local/shadow-gpu-20261210/shadow_split.py` assigns each sample in the 4,573 city frames to the innermost shadow function on its stack.

**Results (observed).** City frames took 8.88 ms of CPU with hard shadows and 7.35 ms without: 1.53 ms for shadows, matching the 1.35–1.50 ms of the unprofiled flights.

| Shadow stage | ms a frame | Where |
| --- | ---: | --- |
| Receiver capture: unprojecting every opaque world face back to world space as it is drawn | 0.58 | `gp_native_shadow_surfaces_add_pair` |
| Receiver grid index and per-caster receiver selection | 0.15 | `…_surfaces_index`, `…_surfaces_stencil` |
| OpenGL submission, including the driver | 0.44 | `gp_render_shadow_stencil` |
| Caster collection: game-memory reads, poses, off-screen overlap tests | 0.25 | `gp_native_shadow_casters_collect` |
| Animation and other caster checks | 0.09 | `…_caster_needs_animation`, `…_live_draw_begin` |
| Elsewhere in the frame (more draws, flushes) | about 0.2 | difference of the remaining samples |

Shadows add 5.0 renderer draws per caster (169 a frame for 33.7 casters in `city-turn`), so most casters run one volume batch, one blocker batch and the final darkening. Counted from [the stencil renderer](../src/render/shadows/native_shadow_stencil.inc), such a caster issues about 50 OpenGL calls, most of them state changes between those passes: about 1,900 calls a frame.

**Static assessment.**

* *Receiver capture on the GPU.* The world's faces are already uploaded for drawing. A shader could unproject them, test which are receivers and select each caster's receivers in a geometry shader. Two obstacles. First, the CPU unprojects in double precision, and OpenGL 3.2 shaders have no doubles. World coordinates reach about 7 million units, where a float resolves only about half a unit. Receiver selection, blocker volumes and the flat-receiver test would therefore change at some shadow edges, by the full shadow strength rather than one 8-bit step. Second, selection would test every receiver against every caster in geometry shaders (up to about 30 casters × 10,000 world triangles a frame), which are slow on the older GPUs that run the OpenGL 3.2 path. It fails the rule's "same pictures" point and risks its "every system" point.
* *Submission on the GPU.* Counting volumes in a colour target, or drawing a group's casters instanced and clipped by clip distances, would remove most calls. With MSAA, an exact per-sample result needs sample shading or sample masks (OpenGL 4.0). Clipping a triangle is also not guaranteed to rasterise the same pixels as scissoring it. Not exact on OpenGL 3.2.
* *Caster collection* reads the game's memory and must stay on the CPU.

**Conclusion.** Handing shadow work to the GPU could save up to about 1.2 ms of the 1.53 ms on this workstation, whose GPU has headroom, but not within the [optimisation rule](DEVELOPMENT.md#optimisation-rule). **Leads (untested, exact on every OpenGL 3.2 system):**

* Order each group's work by phase, as stage 3 already does for the mask, filter and darkening passes. Run all clears, then all volumes, all folds, all blockers and all folds, so state is set once per phase rather than per caster. The disjoint-rectangle argument of stage 3 applies unchanged. That should cut about 50 calls per caster to about 20; the estimated saving is 0.1–0.25 ms.
* Make receiver capture cheaper on the CPU, with the same arithmetic. Each retained triangle writes a 208-byte record. Unprojecting only faces that a caster can reach would need a careful exactness argument, because selection also sets each caster's scissor rectangle and flat test.

*(10 December 2026, later: both leads were built and kept, byte-exact. Submission fell by 0.21 ms a frame and receiver capture by 0.08 ms ([next entry](#shadow-gpu-submission)). The user then asked for GPU submission as an OpenGL 4.0 feature. Drawing a group's casters instanced, with `gl_ViewportIndex` selecting a scissor rectangle per caster, was exact on NVIDIA and llvmpipe after a start-up probe. It was slower than phase-ordered submission, and the user rejected it; it is not in the game. "Not exact on OpenGL 3.2" above still holds for clip distances.)*

<a id="shadow-resolution-cost"></a>

## 10 December 2026 · Stencil shadow cost does not depend on resolution

**Question.** The user asked whether drawing the GPU stencil shadows at a lower resolution would raise the frame rate. Measured before any change; no code changed.

**Method.** The installed x86-64 player `4d0c0d17…` flew `bench/shadow-mission1.txt` (`cc7f777e…`) at 960 × 540, 1920 × 1080 and 3840 × 2160, each with shadows off, hard and soft (`scripts/bench_shadows.py run … --mode MODE --size SIZE --step-ms 7 --cpus 3-5,9-11`), 06:24–06:33 AEST. Disc: PC OEM v1.19.2 snapshot `26102bf8…`. Configuration: template `config/GPoliceNative.ini` (`74afc4db…`) with the benchmark overrides (flight INI `8ba92993…` for 1080p hard), SMAA, NVIDIA EGL offscreen, vsync off, private HOME, XDG directories and saves, silent audio. Every section had the same frame count in all nine flights, and triangles and packets per frame agreed within 0.1 %, so all nine drew the same world. Script and logs: `.local/shadow-resolution-20261210/` (`series.sh`, `analyse.py`).

**Results (observed).** Shadow cost is the mean frame time with shadows minus without, one flight each:

| Size | `city-turn` off | hard cost | soft cost | `city-ahead` off | hard cost | soft cost |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 960 × 540 | 6.08 ms | +1.14 ms | +1.41 ms | 7.97 ms | +1.36 ms | +1.57 ms |
| 1920 × 1080 | 6.02 ms | +1.35 ms | +1.47 ms | 7.91 ms | +1.50 ms | +1.68 ms |
| 3840 × 2160 | 6.63 ms | +1.03 ms | +1.23 ms | 8.09 ms | +1.44 ms | +1.59 ms |

Sixteen times the pixels left the shadow cost unchanged within flight variation: 1.0–1.5 ms a frame for 29–34 casters, about 18 % of the city frame rate at 1080p. Frames were CPU-bound at every size: work time made up almost the whole interval, and the swap waited under 0.02 ms. The cost is the CPU side of shadows: receivers, casters and the dozens of OpenGL calls each caster issues. Filling stencil and mask pixels on the GPU runs alongside and is not what limits the frame. The November 4K measurements put that GPU work at 0.17–0.43 ms ([traffic and shadows at 4K](TRAFFIC-SHADOW-4K-20261108.md#switching-shadow-implementations-within-one-frozen-4k-scene)).

**Conclusion.** A lower shadow resolution would save almost nothing on this workstation, even at 4K. It would also change pictures: stair-stepped hard edges and shadow leaking at depth edges, far beyond the one 8-bit step the [optimisation rule](DEVELOPMENT.md#optimisation-rule) allows. The T43 uses the CPU shadow projector, so GPU shadow resolution does not affect it. Not pursued. **Lead (untested):** cutting the per-caster OpenGL calls and the CPU receiver work could reduce the 1.0–1.5 ms while keeping pictures identical. This is the merge step listed under the [stage 3 limitations](SHADOW-BATCHING-20261208.md#limitations-and-next-steps).

<a id="native-faces-measured"></a>

## 10 December 2026 · Native face processing `489434` written, exact on random input, measured and not kept

**Request.** The session that closed Rewrite 2 asked for step 4 of the [native model path](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#recommendation) as separate work. The aim was to run the face routine `489434` as exact native C, ideally handing textured faces straight to the native bridge. The brief set a gate: build an oracle, compare in play and on random input, then time the routine in a harness. If the derived saving were under about 0.3 ms of a city frame, the work was to stop and report instead of flying. Frame-rate flights needed the user's permission, which was not asked for, because the gate was not passed.

**Outcome.** No game code changed. The native routine was written and matched the lifted routine on 20,000 random cases on two architectures. It is 1.3–1.6 times faster per textured face in a harness. The city calls it about 4,130 times a frame, so the derived saving is 0.15–0.23 ms of an 8.24 ms x86-64 city frame, under the bar. It was taken out and kept privately; the oracle for it was not built, and nothing was flown. The earlier estimate of 0.5–0.9 ms was wrong for this hand-off, because the bridge still decodes each face from guest memory. The [guide](FRAMERATE-REWRITES.md#rewrite-2--native-face-processing-measured-not-kept) has the design, the tables and the reasons.

**Builds and data.**

* **Worktree.** `.local/worktrees/native-489434`, branch `native-489434`, created from `performance-rewrite` at `08c1455`.
* **Inputs.** `gp1/generated` and `gp1/third_party/pcrecomp` were copied from the main checkout, and `gp1/local` links to the main checkout's `gp1/local`. All three are untracked.
* **Private Release trees.** `gp1/.local/n489434/build` (gcc 13.3) and `build32`. `build32` was configured with `-DCMAKE_C_COMPILER=<main checkout>/tools/cc32 -DCMAKE_TOOLCHAIN_FILE=gp2/cmake/linux-i686.cmake -DCMAKE_C_FLAGS="-m32 -march=pentium-m -mtune=generic -mfpmath=sse" -DCMAKE_EXE_LINKER_FLAGS=-m32`. The worktree's own `tools/cc32` finds no sysroot.
* **Assets.** `gp1/.local/n489434/assets` links to the worktree's `assets`, which the game looks for beside the build directory.
* **Disc.** English PC OEM v1.19.2 prepared image `local/original-v2.gpn` (`26102bf8…`) with `local/data-view-v2`.
* **Machine and time.** Ryzen 5 3600 with the NVIDIA GPU, night of 9–10 December 2026 (AEST).

Private material, none of it committed, in `gp1/.local/n489434/`:

* **`candidate/`:**
  - `native_faces.c` (`39970d59…`)
  - `native_faces_harness.c` (`4c733860…`)
  - `check_native_faces.sh` (`e0ecf15f…`)
  - `tracked.patch` (`19051613…`): the `489434` entry hook in `scripts/integrate_model_oracle.py`, its dispatch in `gp_model_oracle_enter`, the CMake source line and `evidence/model-oracle-integration.json`
  - `recomp_0087.with-hook.c`, the hooked lift unit
* **`lifted/`:** private copies of the lifted bodies and an instruction listing.
* **`profile/incl.py`:** inclusive time under a symbol in city frames, read from the earlier private profile `64-hard-c72c087`.
* **`flights/count64`, `flights/count64b` and `fly.sh`:** the counting runs and their script.
* **`NOTES.md`:** working notes.

Players:

* **Counting players.** `68b98902b7a3d3c6…` is the committed source plus the candidate, x86-64. `b608f85269f11845…` is the same plus a temporary per-frame `faces` column in the frame log, reverted afterwards.
* **i686 candidate.** `f3224cd6d36c1c9b…`, built but not run in the game.
* **After the candidate was removed.** Both trees rebuilt from this source byte-identical to the committed players: x86-64 `f238bbb06267fdcb…`, i686 `f105dc479ce3da27…`.

**Configuration and inputs.**

* *Random harness:* `CC32="<main checkout>/tools/cc32" scripts/check_native_faces.sh 5000 1 2` (from the candidate). It copies the lifted `489434`, `4C2414`, `482180`, `47F888`, `4707BC` and `471174` from `generated/`. It builds `harness64` with `gcc -O3 -DNDEBUG` and `harness32` with `cc32 -m32 -march=pentium-m -mtune=generic -mfpmath=sse -O3 -DNDEBUG -DRECOMP_FLAT_MEMORY`, and runs `check 5000` for seeds 1 and 2 on each. The 32-bit host skips declined inputs whose lifted path follows pointers the harness does not map.
* *Harness timing:* `harness64 time` and `harness32 time`. Each takes the best of seven rounds of 200,000 calls per face type.
* *Counting runs:* `.local/n489434/fly.sh count64 64 t43-city.txt GP_NATIVE_FACES_STATS=1`, then `fly.sh count64b 64 t43-city.txt` with the column player. Both run `scripts/bench_shadows.py run OUT --binary PLAYER --bits 64 --mode hard --step-ms 7 --route .local/n489434/routes/t43-city.txt --cpus 3-5,9-11 --timeout 600`. The route (`73d20133…`) is a private copy of the T43 route ending after `ground`. The runs used a fresh private HOME, XDG tree, saves and INI, SDL dummy audio, an offscreen 1920 × 1080 window and a fixed 7 ms game clock. They were for counting only, and their frame times were not used.

**Results.**

* *Exact on random input.* The x86-64 seeds compared 4,020 and 4,076 cases, 252 of them with a hand-over inside the call. 444 were left with a hand-over due and 1,460 were declined. The i686 seeds compared 4,713 and 4,719 cases (307 with a hand-over), with 450 left and 118 declined. There were 0 differences in memory, registers, flags, back-edges, hand-overs, current function or indirect-call trace. Every declined call left the state untouched. Three harness faults were found and fixed on the way (listed in the guide); none was in the routine.
* *Speed in the harness.* Lit textured faces with 2–3 lights save 46.5–46.7 ns a call on x86-64 (137.4 → 90.7 ns with two lights) and 55.6–81.6 ns on i686. Faded and plain textured faces save about 23 ns on x86-64. Plain flat faces save 5.7 ns on x86-64 and lose 6.2 ns on i686. The full table is in the guide.
* *In the city.* The first counting run made 18.2 million calls with no fault, abort, unresolved call or bridge refusal. 98.9 % ran natively, 94 % straight to the bridge. 1.1 % were declined, all for per-vertex gouraud shading, and 2,043 were left with a hand-over due. No descriptor was tagged.
  - Paths: lit textured 84.7 %, faded textured 10.1 %, lit flat 4.0 %, faded flat 0.9 %, others under 0.3 %.
  - Lit faces by light count: 0 lights 264,251; 1 light 492,722; 2 lights 1,215,882; 3 lights 14,036,449.
  - Calls a frame (second run): `city-turn` 3,582.7, `city-ahead` 4,942.7, about 4,130 over the profiled city frames.
* *Derived saving.* The harness savings weighted by the path mix give about 42 ns a call on x86-64 and 54 ns on i686: 0.15 ms of a `city-turn` frame and 0.21 ms of a `city-ahead` frame on x86-64. The profile gives about a third of the 0.68 ms the routine replaces, 0.20–0.23 ms. Both are under the 0.3 ms bar. *(Derived; not flown.)*

**How the optimisation rule was met.** It was not reached. The routine is exact on random input on every system but was not compared in play. Its derived gain, about 2–3 % of a city frame, is below the bar this step set, so it is not in the game. Players see nothing new, so `README.md` is unchanged.

<a id="i686-owner-copy-kept"></a>

## 9 December 2026 · Inline owner copy kept on i686 only; Rewrite 2 closed

**Requests.** After the [investigation](#owner-copy-investigation), the user asked whether the x86-64 copy could be confirmed as not slower. A direct test was started and the user stopped it ("no more testing. stop"). The user then asked to apply the inline copy only on i686 and commit it, to close Rewrite 2, to commit anything remaining that offered a clear improvement, to work on step 4 in a separate session, and to update the documentation in high detail.

**Outcome.**

* The inline owner copy is in the game on 32-bit hosts (i686) and on by default. The 64-bit host keeps `memcpy`. Every read delivers the same bytes as before. The [guide section](FRAMERATE-REWRITES.md#rewrite-1--inline-owner-copy-on-i686) explains the change, its data flow, why it is exact, why i686 only, how the optimisation rule applies, the measurements and the limits.
* Rewrite 2 is [closed](FRAMERATE-REWRITES.md#rewrite-2--closed). Its step 4, a native `489434`, moved to separate work, begun the same evening.
* Nothing else remaining offered a clear improvement. The private candidates were the native projection (exact, slower) and the copy on x86-64 (unresolved). Both stay out of the game. The worktree had no other uncommitted change.
* The previous entry's conclusion went too far and is corrected with a dated note in the guide: in play, the copy's x86-64 effect is unresolved, not shown to be a placement effect.

**Change.**

* `patches/pcrecomp-owner-reads.patch`: `owned_copy` is now inside `#ifdef HLE_FLAT`, its comment says why, and the 64-bit `hle_vm_read_owned` keeps `memcpy`. The flat `hle_vm_read_owned` uses `owned_copy` for kept-range hits and pinned-image reads, as in the measured candidate. Hunk headers were recounted.
* `third_party/pcrecomp/runtime/win32hle/guest_mem.c` (ignored by Git; follows the patch): edited to match, then checked against the patch stack.
* `tests/guest_mem_pinned_reads.c`: `copy_check` checks every size from 0 to 64 at every source and destination alignment. It is compiled only on 32-bit hosts and is a no-op on 64-bit ones. The summary line names the copy check only on i686.

**Builds.** Source: `rewrite-2` at `d9bd8eb` plus this change, in the private build trees of the `rewrite-2` worktree.

* `cmake --build .local/rewrite2/build --target gpolice-native guest-mem-pinned-reads-test --parallel 12` gave x86-64 `f238bbb06267fdcb…`. This is byte-identical to the player built before the change, so x86-64 is unchanged.
* The same command for `.local/rewrite2/build32` gave i686 `f105dc479ce3da27…`, byte-identical to the inline-copy candidate flown in the [measured matrix](#native-projection-measured). The previous i686 player was `62741248bfeb78d8…`.
* Nothing was installed. The installed players are still `4d0c0d17…` and `236e5354…`.

**Checks run.**

* `python3 -B scripts/verify_patches.py`: passed, 17 files. The patched pinned upstream equals the working runtime.
* `--apply` was not used in the worktree. It refuses a `guest_mem.c` that carries the previous owner-read patch, as designed, so the runtime file was edited by hand and then verified. After the fast-forward, the main checkout's runtime was updated with the procedure in the guide, and `verify_patches.py` passed there too.
* Both players and both test programs were built. The player hashes were compared as above.

**Checks not run, at the user's request.** No game was run and no frame rate was measured for this entry. The copy test was not re-run after the change was narrowed to i686. It passed on both hosts on 9 December 2026 against the candidate, whose 32-bit code is the same, and the i686 player's byte identity with that candidate stands in for a new run. No picture capture was made for the copy (see the guide's rule section).

**Stopped test (earlier the same evening).** To answer whether the x86-64 copy was slower, matched players were built. In each pair, every function except the read function itself and an unused padding function sits at the same address, so a pair differs only by the copy. The pairs moved the runtime code after the read function by 192, 1,216, 2,240, 3,264 and 4,096 bytes from the committed player.

* Builds, with `bench/variant.sh NAME base|cand PAD` and `bench/pairs.sh` in `.local/rewrite2/owner-copy/`. Without the copy: `control` `479d9101…`, `n1216` `2ac9558f…`, `n2240` `bd43d02f…`, `n3264` `052abb04…`, `n4096` `4615c043…`. With it: `cand` `395c36a4…`, `c1216` `dfed68e2…`, `c2240` `ba6da9b3…`, `c3264` `78cdd5b9…`, `c4096` `a39a589e…`.
* `bench/pairs_check.py` confirmed that no other function differs within a pair. In each pair, 1,105 functions sat S bytes later than in the committed player.
* The first matrix (`pair-192`, `control` against `cand`, x86-64, hard shadows, the usual method) was stopped by the user before it finished. Its partial flights were not used, and no result exists. The private x86-64 player was then rebuilt from the committed source (`f238bbb0…`).
* Derived from the earlier `control` and candidate matrices, the copy was 1.2–1.8 % slower than `control` at `city-turn`, `city-ahead`, `climb`, `intro` and `load`, and 0.1–2.7 % faster at `sky`, `dive` and `ground`. Those matrices were flown about 40 minutes apart, so this is not a side-by-side result.

**How the optimisation rule applies.** Same pictures: every read gives the same bytes, checked for every size and alignment; no capture was made. Every system: every 32-bit system runs the same code. The 64-bit build keeps `memcpy`, a per-architecture choice the user made between two paths that give identical bytes. General gain: i686 was 4.6–6.4 % faster in every section on the workstation, from removing a 32-bit library call that any processor running the i686 build pays. The T43 has not been measured.

<a id="owner-copy-investigation"></a>

## 9 December 2026 · Why the inline owner copy helped i686 and hurt x86-64

**Request.** After the [previous entry](#native-projection-measured), the user asked why the inline owner copy made i686 faster but x86-64 slower.

**Outcome.** The copy is faster on both architectures; the x86-64 loss came from where the code after it landed. *(Corrected later on 9 December 2026: the isolated timing shows the copy faster on both, but in play its x86-64 effect is unresolved. `control` and the candidate differ only by the copy, and against each other (derived from two matrices) the copy was slower in the city. See the [next entry](#i686-owner-copy-kept) and the guide's dated correction.)* No game code changed, and both private players were restored to `f238bbb0…` and `62741248…`. The [guide](FRAMERATE-REWRITES.md#why-i686-gained-and-x86-64-lost) explains it. One figure in the previous entry was wrong and is corrected there with a dated note: the candidate's profiled read time was 1.15 ms, not 0.86 ms. Its samples had been named with the symbols of the committed player, which had since been rebuilt in the same place.

**Builds and data.** Private, in `gp1/.local/rewrite2/owner-copy/` of the `rewrite-2` worktree, nothing committed:

* `bench/`: the read benchmark (`main.c` `d7c5d17c…`, `mem.c` `82fac36b…`, `held.c` `6d70d624…`) and the two runtime files it includes (`guest_mem_base.c` `d04bfe4a…`, the committed source; `guest_mem_cand.c` `6f8dcecc…`, with the inline copy). Also `variant.sh` (`5cfeee97…`), which builds an x86-64 player from either file with N bytes of padding after `hle_vm_read_owned`, and `shifts.py` (`5aea91b9…`), which reports how far functions moved.
* `control/build/gpolice-native` (`479d9101d46bc639…`): `variant.sh control base 180`, the committed source plus 192 bytes of padding.
* `cand4k/build/gpolice-native` (`5b1d3e50c5231673…`): `variant.sh cand4k cand 3892`, the candidate plus padding to a whole-page shift.
* `matrix-control/` and `matrix-cand4k/`: the flights. `profile/64-hard-copy-sym/` re-points the candidate's sampled profile at the saved candidate player.

Disc and machine as in the previous entry.

**Commands and inputs.**

* *Benchmark:* `bench64_{base,cand}` built with `gcc -O3 -DNDEBUG -std=gnu11`. `bench32_{base,cand}` built with `tools/cc32 -m32 -march=pentium-m -mtune=generic -mfpmath=sse -O3 -fno-pie` and linked with `-no-pie`. Both use the runtime's include folders. Run as `taskset -c 4 ./benchNN_V pattern|random` twice, alternating base and candidate, with the i686 sysroot on `LD_LIBRARY_PATH`.
* *Layout:* `nm -S --defined-only` on the base and candidate players of both architectures, and `shifts.py cand control cand4k`.
* *Matrices:* `bench_shadows.py matrix .local/rewrite2/owner-copy/matrix-NAME --baseline .local/rewrite2/owner-copy/base/{bits}/gpolice-native --candidate .local/rewrite2/owner-copy/NAME/{bits}/gpolice-native --bits 64 --modes hard --repeats 2 --step-ms 7 --cpus 3-5,9-11 --route .local/rewrite2/routes/t43-city.txt`, for `control` (22:13–22:20) and `cand4k` (22:20–22:26), with nothing else running.
* *Profile:* `CITY_ONLY=1 python3 -B profile/reads.py profile/64-hard-copy-sym city-turn,city-ahead` and the private `leaves.py` on both profiles.

**Results.**

* *Benchmark, ns a read, committed → inline copy:* x86-64 6.94 → 6.26 (face pattern) and 12.76 → 11.98 (random sizes); i686 8.84–9.34 → 6.36–6.50 and 18.61–20.50 → 13.70–13.75. Both players call `memcpy` through the procedure linkage table.
* *Corrected profile:* guest reads 1.204 → 1.150 ms a frame. The library copy fell 0.267 ms, and `hle_vm_read_owned` rose 0.233 ms.
* *Layout:* `hle_vm_read_owned` grew 713 → 910 bytes on x86-64 and 866 → 1,273 bytes on i686. No lifted or bridge function moved. 1,105 x86-64 functions after it moved +192 bytes (1,337 on i686, +400). `control` reproduced the candidate's shifts exactly; `cand4k` moved the same functions +4,096 bytes.
* *Matrices, FPS change against the committed player:* `control` `city-turn` 0.0 %, `city-ahead` −0.7 %, `ground` −1.5 %, `sky` +0.5 %, `dive` −1.0 %, `climb` +0.2 %, `intro` −0.3 %, `load` −0.4 %. `cand4k` +2.0 %, +2.3 %, +1.6 %, +1.9 %, +1.3 %, +1.7 %, +1.9 %, +1.5 % in the same order. All 16 flights passed and drew identical work in every frame of every section from `load` on.

**How the optimisation rule applies.** The copy gives the same bytes on every system and was faster on both architectures, both on its own and in play once placement was held. Padding the binary to the placement that measured well here would be tuning to one processor, so it is not proposed. The copy stays out of the game until a comparison averaged over several placements gives an x86-64 verdict.

<a id="native-projection-measured"></a>

## 9 December 2026 · Rewrite 2: native corner projection measured and not kept; where a city frame's time goes now

**Request.** After the native transform, the user asked to continue Rewrite 2 with the projection in `489158` and the per-face processing `489434` (stage 4 steps 3 and 4 of the [native model path](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#recommendation)), each checked by an oracle that does not draw twice.

**Outcome.** No game code changed. The native corner projection was written and found exact, but it is slower than the lifted loop, so it was taken out again under the [optimisation rule](DEVELOPMENT.md#optimisation-rule). A fresh profile of the city then showed that the bridge's reads of guest memory cost more than all the lifted face code that step 4 would replace. An inline copy for those reads was tried: about 5 % faster on i686 but 1.4–2.2 % slower in the x86-64 city, so it was not kept either. The players built from this entry's source are byte-identical to the previous entry's: x86-64 `f238bbb06267fdcb…` and i686 `62741248bfeb78d8…`. The [guide](FRAMERATE-REWRITES.md#rewrite-2--native-corner-projection-measured-not-kept) explains the projection, and its [city profile](FRAMERATE-REWRITES.md#city-profile-after-the-transform) the new measurements.

**Builds and data.** Worktree `.local/worktrees/rewrite-2`, branch `rewrite-2` at `c72c087`. Private Release trees `gp1/.local/rewrite2/build` and `build32` as in the [previous entry](#native-transform). Private material, none of it committed, in `gp1/.local/rewrite2/`:

* `projection/`: the candidate as a patch against `c72c087` (`native-projection.patch`, `97b6f930…`: native loop, two-hook oracle, harness and check-script additions, manifest entries), its splice script (`integrate_native_projection.py`, `8e6e0b29…`) and report, and the extracted lifted loop (`lifted_corner_loop.c`, `807dd087…`). The projection player was x86-64 `8208ea7649f2226f…`.
* `profile/`: two sampled flights (`64-hard-c72c087` with the committed player, `64-hard-copy` with the inline-copy player), the sampler library (`stack64.so`, built with `gcc -O2 -shared -fPIC` from the private `gp1/.local/framerate-gap-20261209/stack.c`, `b4fe6190…`) and three analysis scripts: `reads.py` (`ab0c7472…`, guest-read time by caller), `chain.py` (`34ff87f4…`, caller chains of chosen leaves) and `pcs.py` (`d9e47415…`, samples by instruction).
* `count/`: the counting player (`e35147911f11cf03…`; the committed source plus counters in `hle_vm_read_owned`, reverted afterwards) and its flight.
* `owner-copy/`: the inline-copy change as a patch (`inline-owner-copy.patch`, `b4350c0b…`), its players (x86-64 `395c36a4568a236b…`, i686 `f105dc479ce3da27…`) beside copies of the committed ones, and the matrix.

Disc: English PC OEM v1.19.2 prepared image `local/original-v2.gpn` (`26102bf8…`) with `local/data-view-v2`. Ryzen 5 3600 with the NVIDIA GPU, evening of 9 December 2026 (AEST).

**Configuration and inputs.**

* *Projection oracle:* `.local/rewrite2/run.sh proj97 PLAYER 600 GP_MODEL_ORACLE=489283:97 GP_MODEL_ORACLE_CONTINUE=1` with the projection player: attract demo 1 as in the previous entry (private HOME, XDG directories, saves and INI, silent audio, software Mesa on a private Xvfb display, `GP_BENCH_STEP_MS=7`, Escape twice to reach the menu, then no input).
* *Projection harness:* `scripts/check_native_transform.sh 20000 1` as extended by the candidate patch, which runs `harness64` and `harness32` with `check` and `project 20000 1`, then `time`.
* *Profile and counting flights:* `scripts/bench_shadows.py run OUT --binary PLAYER --bits 64 --mode hard --step-ms 7 --cpus 3-5,9-11 --route .local/rewrite2/routes/t43-city.txt` (`73d20133…`, the private T43 route ending after `ground`), offscreen at 1920 × 1080 on the NVIDIA GPU with the INI `8ba92993…`, plus `--profiler …/stack64.so` for the sampled flights. Analysis: `CITY_ONLY=1 python3 -B SCRIPT RUN city-turn,city-ahead` with the private `classify_city.py` and `leaves.py` from `gp1/.local/framerate-gap-20261209/` and the scripts above. `CITY_ONLY` keeps the frames that drew at least 100 draws and were not the mission-load frame.

**Results.**

* *Projection, exact.* The two-hook oracle compared 14,000 of 1,358,000 faces with no difference (the last report before the exit; the run's exit does not run the final report). The native loop ran 1,357,907 faces, 4.80 corners and 1.90 projections a face, left 93 to the lifted loop because a hand-over fell due and declined none. Random cases: 17,263 compared on x86-64 and 17,220 on i686, 0 mismatches; 1,560 and 1,595 left to the lifted loop for a hand-over; 1,177 and 1,185 declined for planted overlaps; none declined without a reason.
* *Projection, slower.* The timing table is in the [guide](FRAMERATE-REWRITES.md#rewrite-2--native-corner-projection-measured-not-kept): 0.85–1.01 × the lifted loop's speed on x86-64 and 0.72–0.90 × on i686. Two harness defects were found and fixed before these numbers: the timing loop did not reset the loop counter (the first table made the lifted loop look six times faster), and one i686 random layout let the lifted loop overwrite its own counter. The candidate was then removed, and both players rebuilt byte-identical to the committed ones.
* *City profile, committed player.* 2,858 city frames with 2,579 draws, 4,558 packets and 10,808 triangles a frame; 8.24 ms of CPU a frame under the sampler, 6.61 ms of it in the world pass. Guest reads (samples whose leaf is in the read path) 1.20 ms a frame. Lifted `489434` 0.39 ms and `489158` 0.22 ms of self time. The full table is in the guide.
* *Read count.* The counting player made 616,562,688 owner reads in its flight, 47 a draw over the flight's 13,036,058 draws. All but 54 hit the owned-range cache. By size: 68.6 million of 1–2 bytes, 343.2 million of 3–4, 50.6 million of 5–8, 130.5 million of 9–32 and 23.7 million larger.
* *Inline owner copy:* `bench_shadows.py matrix .local/rewrite2/owner-copy/matrix --baseline .local/rewrite2/owner-copy/base/{bits}/gpolice-native --candidate .local/rewrite2/owner-copy/cand/{bits}/gpolice-native --bits 64 32 --modes hard --repeats 2 --step-ms 7 --cpus 3-5,9-11 --route .local/rewrite2/routes/t43-city.txt`, 21:42–21:57 with nothing else running. Each `base` and `cand` folder links the worktree's `assets` beside its players; the first attempt without it failed every flight at start-up with exit 64 (no menu pack). Exactness: `copy_check` (every size 0–64 at every alignment) and the random owner-read test in `tests/guest_mem_pinned_reads.c` passed on x86-64 (built with `cc -O2`) and on i686 (the `guest-mem-pinned-reads-test` target of `build32`). Frame rates, committed → candidate: x86-64 `city-turn` 135.4 → 133.5 (−1.4 %), `city-ahead` 105.7 → 103.4 (−2.2 %), `ground` 583.4 → 590.5 (+1.2 %); i686 `city-turn` 98.6 → 103.8 (+5.4 %), `city-ahead` 77.0 → 80.6 (+4.6 %), every other section +4.6–6.4 %. guest-read time was 1.20 → 1.15 ms a frame and total CPU 8.24 → 8.28 ms *(corrected later on 9 December 2026 from 0.86 ms, which came from naming the candidate's samples with the committed player's symbols; see the [investigation](#owner-copy-investigation))* All 16 flights passed the checks. All flights started the city after 1,644 game frames, except one x86-64 candidate flight (1,645). Fifteen drew identical work in every frame after `intro`. `32-hard-r1-2-candidate` drew different traffic from `load` frame 585 to the end; the cause is not known.

**How the optimisation rule was met.** The projection was exact on every system but was not faster, so it fails the rule's third condition and is not in the game. The inline copy gives the same bytes on every system, but it was not faster across the board: the x86-64 city lost 1.4–2.2 % while i686 gained 4.6–6.4 %. It therefore fails the third condition as one change and is not in the game. An i686-only version is left to the user, after the drifted i686 flight is explained.

<a id="native-transform"></a>

## 9 December 2026 · Rewrite 2: the model transform `4875B8` runs natively, exactly

**Request.** The user asked to start Rewrite 2 of the [frame-rate rewrites](FRAMERATE-REWRITES.md): stage 4 step 3 of the [native model path](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#recommendation), a native `4875B8`, checked by the oracle until it shows no differences. Frame-rate checks had been approved earlier the same day. T43 runs remain deferred.

**Change.**

* *The routine.* `src/native_transform.c` computes the transform natively (formats 0–3) and reproduces everything the lifted routine leaves behind:
  - the records, the product table and the count;
  - the five pushed registers and the stack locals;
  - `eax`, `edx`, `esp` and the lazy flags;
  - the back-edge count.

  It leaves a call to the lifted routine when a thread hand-over falls due inside it, when its written regions meet its read regions, or when a span would pass 4 GiB.
* *Dispatch.* `gp_model_oracle_enter` (`src/model_oracle.c`) calls it on every call the oracle does not sample. The oracle's run B is now the native routine, and `GP_NATIVE_TRANSFORM=0` restores the lifted self-replay; `gp_model_oracle_candidate` was removed. `CMakeLists.txt` adds the new file.
* *Diagnostic.* `GP_GUEST_DUMP_DIR` and `GP_GUEST_DUMP_PASSES` write every guest range at chosen game passes.
* *Check tool.* `tests/native_transform_harness.c` with `scripts/check_native_transform.sh` compares both versions on random input and times them.

The [guide](FRAMERATE-REWRITES.md#rewrite-2--native-model-transform) explains the routine, its refusals and the checks.

**Builds and data.** Worktree `.local/worktrees/rewrite-2`, branch `rewrite-2` from `performance-rewrite` (`1c1c8f7`, fast-forwarded to `5dfbe5c` before this entry), uncommitted work as committed with this entry. Private Release trees in `gp1/.local/rewrite2/`: `build` (x86-64, `cmake -DCMAKE_BUILD_TYPE=Release -DPCRECOMP=…/gp1/third_party/pcrecomp`) and `build32` (the same with `-DCMAKE_TOOLCHAIN_FILE=gp2/cmake/linux-i686.cmake -DCMAKE_C_COMPILER=tools/cc32`).

* *Final players:* x86-64 `f238bbb06267fdcb2703c2e3d3e013c57807822456f9176d3cd990d6029f4d25` and i686 `62741248bfeb78d8c18fc2947942edd7139db0897735971712d3f8db33a503e5`.
* *Earlier i686 player:* the flights below that name i686 `53c5f5f941655d7e…` used it. It is the final source without the guest-dump diagnostic; `native_transform.c` is the same.
* *Trace player:* `build-trace` (`2d241e7c…`), the final source plus a private clock-trace patch (`.local/rewrite2/trace/clock-trace.patch`, `3fa34281…`, not committed).
* *Installation:* nothing was installed in `build/` or `build32/` of the main checkout.

Disc: English PC OEM v1.19.2 prepared image `local/original-v2.gpn` (`26102bf8…`) with `local/data-view-v2`. Ryzen 5 3600 with the NVIDIA GPU for the flights, evening of 9 December 2026 (AEST).

**Configuration and inputs.**

* *Attract demo 1:* `.local/rewrite2/run.sh NAME PLAYER 600 [GP_NAME=VALUE…]`, which runs this worktree's `scripts/verify_attract.py OUT --demo 1 --seconds 240 --binary PLAYER` with software Mesa on a private Xvfb display. Each run gets a private HOME, XDG directories and saves, silent audio, the template `config/GPoliceNative.ini` (`74afc4db…`) copied into the run, `GP_BENCH_STEP_MS=7`, and bloom capture of world frame 600.
* *City flights:* `.local/rewrite2/fly.sh NAME BITS ROUTE [GP_NAME=VALUE…]`, which runs `scripts/bench_shadows.py run OUT --binary PLAYER --bits BITS --mode hard --step-ms 7 --cpus 3-5,9-11 --route ROUTE` with `GP_BLOOM_CAPTURE_FRAME=1800`. They ran offscreen at 1920 × 1080 on the NVIDIA GPU, with the INI `8ba92993…`. The routes are private copies of the T43 route that end after `ground`: `t43-city.txt` (`73d20133…`), and `t43-city-oracle.txt` (`fe98a1c1…`), whose wall-clock wait limits are 20 times longer and which ends after `city-ahead`.
* *Random harness:* `harness64` and `harness32` built from `tests/native_transform_harness.c` (`884e9261…`) with the release flags; `check 40000 SEED` for seeds 2 and 3, and `time`.

**Results.**

* *Oracle in play.*
  - City route, `GP_MODEL_ORACLE=4875b8:97`: x86-64 (`f238bbb0…`) and i686 (`53c5f5f9…`) each compared 8,000 of 776,000 calls with 0 mismatches. The native routine ran 775,299 and 775,327 calls, left 701 and 673 to the lifted routine because a hand-over fell due, and declined 0.
  - Attract demo 1 on x86-64, final player (`fin97`, `fin1`). `4875b8:97` compared 4,000 of 388,000 calls; the native routine ran 387,709 and left 291 to the lifted routine for a hand-over. `4875b8:1` compared all 8,000 calls the run reached: every call copies the guest memory, so the run is slow. Both had 0 mismatches, as the same two runs on earlier revisions had.
  - Every compared call in play was format 2.
  - Lifted self-replay (`GP_NATIVE_TRANSFORM=0`), attract demo 1: 4,000 compared, 0 mismatches.
* *Random harness.* Final code, 40,000 cases for each of seeds 2 and 3 on each architecture: 130,775 compared, covering formats 0/1/2/3, with 0 mismatches. 18,063 calls were left to the lifted routine because a hand-over fell due, 11,162 were declined for an overlap, and none was declined without a reason. Earlier revisions passed 160,000 cases. Six deliberately wrong versions of an earlier revision were each caught: wrong record flag byte, missing stack local, wrong carry flag, wrong back-edge count, wrong shift, wrong `edx`.
* *Routine timing* (`time`, best of five rounds of 200,000 calls): x86-64 2.17–2.46 × faster (format 2 with 80 vertices: 890 → 410 ns), i686 1.53–2.06 × (857 → 561 ns). The first native revision was 1.2 × and 0.78 ×; it was rewritten before the checks above.
* *City pictures and work.* Flights `c64-on1/2`, `c64-off1/2`, `c32-on1/2` and `c32-off1/2` (off = `GP_NATIVE_TRANSFORM=0`), plus the two oracle flights:
  - The mission start took 1,644 game frames before `city-turn` in `c64-on1`, `c32-on1`, `c32-on2` and `o32`; every capture of that route frame was `world-after` `93579b8c…`.
  - It took 1,645 frames in `c64-off1`, `c64-off2`, `c64-on2`, `c32-off1`, `c32-off2` and `o64`; every capture was `8cab9bd8…`.
  - These are the same two frames, with the same hashes, as in the [rewrites entry](#framerate-rewrites-start).
  - Draws, triangles, packets, shadow casters and groups matched in every frame of `city-turn` (1,715), `city-ahead` (1,143) and the common length of `ground`, against `c64-on1` and `c32-on1`.
  - These flights shared the machine with other runs, so their frame rates are not used.
* *Attract picture.*
  - Player `f238bbb0…`, frame 600: native on drew `72bc1956…` (twice); `GP_NATIVE_TRANSFORM=0` drew `0530f043…` (twice). That is 3,483 bytes in the engine-glow sprite, largest step 133.
  - *Guest dumps* at passes 1, 2, 3, 5, 10, 20, 50, 150, 300, 450 and 600 (runs `dumpon`, `dumpoff`, `dumpoff2`, `eon`, `eoff`). With the native routine, the game clock `0x52511C` and the target time `0x50AFE0` were 7 ms ahead from pass 1, and the simulation clock `0x509E90` was 16 ms ahead at pass 1 (19 against 3). The two off runs agreed on every clock.
  - *Clock trace.* The trace player (`2d241e7c…`) drew `72bc1956…` with the native routine (`tron`). Off, it drew `0530f043…` in `troff` and `72bc1956…` in `troff2`. An earlier trace build without the thread column drew `72bc1956…` both on and off. The traces show the game's clock reset falling before the last loading-screen present (first game frame reads 7 ms) or after it (reads 0). Every present came from one thread, and no `GetTickCount` read happened before the game.
  - The difference therefore varies from run to run during the mission load and is not caused by the transform ([explanation](FRAMERATE-REWRITES.md#the-picture-check)).
* *Frame rate.* `bench_shadows.py matrix .local/rewrite2/matrix --baseline PLAYER --candidate PLAYER --bits 64 32 --modes hard --repeats 2 --baseline-env GP_NATIVE_TRANSFORM=0 --step-ms 7 --cpus 3-5,9-11 --route .local/rewrite2/routes/t43-city.txt` with `PLAYER` = `.local/rewrite2/{bits}/gpolice-native` (final players), 20:43–20:58 with nothing else running. All 16 flights passed. Every frame of every timed section drew the same work on both sides. The mission start took 1,644 or 1,645 frames on both sides.
  - x86-64 lifted → native: `city-turn` 130.6 → 130.7 FPS (+0.1 %), `city-ahead` 102.3 → 102.0 (−0.3 %), `ground` 569.3 → 574.7 (+1.0 %), `dive` 394.3 → 400.1 (+1.5 %), `sky` 510.4 → 509.7.
  - i686: `city-turn` 96.4 → 97.0 (+0.6 %), `city-ahead` 75.6 → 75.2 (−0.5 %), `ground` 427.5 → 430.3 (+0.7 %).
  - The flights of one side spread over 1–2 %, so no change is resolved. An earlier set of 8 capture flights ran while other work shared the machine, and its frame rates are not used.
* *Check script.* `scripts/check_native_transform.sh 20000 1 2` passed on both architectures: 65,273 compared, 0 mismatches, 0 declined without a reason. Its timings agree with the harness's (x86-64 2.24–2.65 ×, i686 1.53–2.12 ×).
* *Unit tests.* Every target was rebuilt in `.local/rewrite2/build` and `build32`, and the players reproduced the hashes above. Each tree ran `ctest -j6 -E '^legacy-render-pixels$'` with a private HOME and XDG directories and dummy audio; the i686 tree also used the sysroot `LD_LIBRARY_PATH`. Each passed 125 of 130, as before this change: the two known mouse failures (`native-mouse-menu-integration`, `native-mouse-original-hit-testing`), and three tests not run because they need private data. A first i686 run without the sysroot path failed tests at start-up and was discarded. `scripts/verify_patches.py` passed.

**How the optimisation rule is met.**

* *Pictures:* identical wherever two runs' game clocks agree. The one larger difference is explained above and is not caused by the change.
* *Every system:* one C implementation for both architectures and every renderer, with no reduced path.
* *General gain:* the runtime's per-access and flag emulation is removed for every call, on any CPU. The routine is 1.5–2.5 times faster, but the frame rate on the workstation did not change measurably; the routine is about 1 % of a city frame. The change is kept on because it is exact and faster, and the rest of the model path builds on it.

[Guide table](FRAMERATE-REWRITES.md#how-the-optimisation-rule-is-met).

<a id="video-export-assessment"></a>

## 9 December 2026 · Video export from demo playback assessed; nothing changed

**Request.** The user asked for an assessment of a demo playback mode that slows the game when the frame rate falls below a target and exports a video that plays at normal speed, then for the findings as a report in docs. The joint report is in the Weapons of Justice docs. [Report (reference)](HISTORICAL-REFERENCES.md#ref-8d3c940fd99a) · [WOJ record (reference)](HISTORICAL-REFERENCES.md#ref-573dbec0ebcb)

**Method.** Static reading only, of the source at `1c1c8f7` (`performance-rewrite`, clean tree):

* `src/bench_input.c`, `demo_tools.c`, `music.c`, `loadout_spin.c`, `render/native_render.c` and `render/engine_bridge.c`;
* the runtime layer's `dsound.c` and `winmm.c`;
* `scripts/verify_attract.py`;
* [DEMO-TOOLS.md](DEMO-TOOLS.md), [ATTRACT-PLAYBACK-20261208.md](ATTRACT-PLAYBACK-20261208.md), [BENCH-DETERMINISM-20261209.md](BENCH-DETERMINISM-20261209.md), [NATIVE-FPS.md](NATIVE-FPS.md) and [AUDIO-SETTINGS.md](AUDIO-SETTINGS.md).

No build, disc, game run, settings file, save or recording was used.

**Findings for this game (static).**

* **What can be reused.** `GP_BENCH_STEP_MS` already gives a game clock that advances once per presented frame. It accepts whole milliseconds only. Version 2 recordings already replay exactly, whatever the drawing speed.
* **Smoothness.** The game has no blending between steps. Recorded steps follow the frame rate the clip was recorded at, so an export can't move more smoothly than that recording.
* **Display size.** `demo_tools.c` lines 439–440 refuse playback at a display size other than the recorded one.
* **Real-time sources** that must follow an export clock:
  * the DirectSound mixer and play cursors;
  * CD music;
  * the 10 ms timer thread, which counts down timed missions and ends them with exit code 6;
  * the spectator camera.

  Two `GetTickCount` reads, two `timeSetEvent` calls and three threads are still untraced.
* **Risks:**
  * a hang if the game waits for sound notifications that only the main thread would produce;
  * the OpenGL errors that the runtime layer's capture left on the 3.2 renderer.
* **Estimate:** 8–12 days, plus 1–2 days to test lifting the display-size check.

**Next.** The user decides whether to implement export. The report recommends Weapons of Justice first.

<a id="traffic-performance"></a>

## 9 December 2026 · Traffic density: cost measured, shadow lookups made faster with identical pictures

**Request.** "work in performance rewrite. test traffic density setting framerates at different states, resolutions, and shadow settings, compare and optimise performance of this setting", then "in gp1". During the picture check the user wrote "dont do the reflights". [Guide](TRAFFIC-PERFORMANCE-20261209.md)

**Change.** On `performance-rewrite`, on top of `bf8d246`. Four changes, each giving exactly the same result faster ([details](TRAFFIC-PERFORMANCE-20261209.md#the-changes)):

* *Model registry index* (`native_shadow_casters.c`). A hash table from model address to registry position replaces the linear searches. The array and its creation order are kept. If the table cannot be allocated, the linear search is used.
* *Medium-tier early rejection* (`gp_native_shadow_caster_excluded`, used by `native_shadow_live.c`). Civilian traffic is rejected before its source and transform are read, applying the same owner test that `gp_native_shadow_caster_allowed` applies last.
* *Caster index and pose cache* (`vehicle_shadows.c`):
  - an identity index for the per-frame caster table;
  - 512 cached poses instead of 128;
  - a 4,096-slot pose table, verified against the whole key before it is used.
* *Cockpit test first* (`cockpit_extension.c`). `getenv("GP_COCKPIT_EXTENSION")` now runs only for the two cockpit models.

The first three are switched off together by `GP_CASTER_INDEX=0`, for comparisons only. Tools and tests:
* `tests/shadow_indexes.c`, with the ctest entries `shadow-indexes` and `shadow-indexes-linear`;
* `scripts/bench_traffic.py` (new);
* the `bench_shadows.py` modes `medium` and `high`, and `run --ini`;
* the route [bench/traffic-mission1.txt](../bench/traffic-mission1.txt).

[Testing](TESTING.md#traffic-density-flights--9-december-2026) · [Shadows](SHADOWS.md)

**Builds and data.**
* *Baseline:* the installed players before this work, x86-64 `1cdfc3b0…` and i686 `06d8f7a2…` (`bf8d246`).
* *Candidate:* x86-64 `4d0c0d17…` and i686 `236e5354…`. They were built at 16:08 AEST by the checkpoint compiler's offline environment (`c3353a5b…`), after the last source change.
* *Replaced first candidate:* `8989cfe5…` and `d7f55c9f…`. Its registry index reallocated its table on every removal and aborted if that failed. It was replaced before any flight was kept.
* *Disc:* English PC OEM v1.19.2 prepared image `26102bf8…`, OEM `GPOLICE.EXE` `7bfd6236…`.
* *Route:* `bench/traffic-mission1.txt` (`ea1f9391…`) is `bench/t43-mission1.txt` (`ac122d48…`) up to `ground`, then `quit`.

**Configuration and inputs.** Common to every flight:
* *Runner and isolation:* one `bench_shadows.py` flight per configuration, with a private HOME, XDG directories, saves and INI copy for each, and dummy audio.
* *Display:* SDL offscreen on NVIDIA EGL, V-Sync off.
* *Clock and CPUs:* `--step-ms 7` (fixed game clock) and `--cpus 3-5,9-11`.
* *Shadow modes:* `off`, `medium` (setting 3), `high` (4) and `soft` (5 with 6 px edges).
* *Machine:* Ryzen 5 3600, GTX 1660 SUPER, NVIDIA 580.196.07.
* *Other work:* none ran during timed flights.

The series:
* *Baseline sweep*, 14:29–15:32: `bench_traffic.py sweep OUT --player baseline=…/{bits}/gpolice-native`. That is 640 × 480, 1920 × 1080 and 3840 × 2160 × four shadow modes × three densities: 72 flights an architecture.
* *Baseline parts, profiles and traces*, 15:32–15:52:
  - `--parts` flights at 1080p;
  - stack-sampler flights of the x86-64 player with Medium and High shadows, at Low and High traffic;
  - `--trace` flights at High shadows for the registry sizes.
* *Pictures*, 16:08–16:42: 36 untimed flights at 1080p with High traffic, `GP_BLOOM_CAPTURE_FRAME` 1800 or 4000.
  - Sides: baseline, candidate, and candidate with `GP_CASTER_INDEX=0`.
  - Modes: both architectures, Medium, High and soft.
  - After 18:48: one re-flight. The next was stopped at the user's request and set aside unused.
* *Comparison*, 16:42–18:48:
  - two players at 1080p, every mode and density, `--repeats 2`: 96 flights an architecture;
  - 640 × 480 and 3840 × 2160, Medium and High shadows, High traffic, `--repeats 2`;
  - `--parts` at 1080p, High traffic;
  - two candidate stack-sampler flights.

**Results.** Fixed-clock figures: compare them only with each other.

* *Cost of High traffic over Low, baseline, 1080p:*
  - in the city: 0.90–1.98 ms on x86-64 and 1.30–2.61 ms on i686, rising with the shadow tier;
  - outside the city: 0.02–0.44 ms.
* *What the cost is made of.* In the city, High traffic draws about 480 more models a frame (1,673 → 2,149 in `city-turn` with shadows off). The time goes to bridge, draw and the original engine.
* *What the changes target.* The profiles found shadow work that grew with the number of registered vehicles:
  - linear registry and caster searches;
  - a 128-pose cache that was refilled every frame;
  - Medium shadows reading and transforming civilian vehicles they never cast;
  - a `getenv` for every drawn model.
* *Pictures.* 30 of 36 pairs shared a mission start count. All 30 were byte-identical in `world-before`, `emission` (8-bit and float) and `world-after`, with identical work columns. No pair differed. The six not compared are in three 1,800-frame groups where one side started a frame later. The one re-flight started late again.
* *1080p, candidate against baseline* (two passes each):
  - faster in 94 of 96 configurations, with the passes apart in 86;
  - the two slower were within their own spread (+0.039 and +0.001 ms);
  - with High traffic, frames were up to 0.20 ms shorter (0.04–0.20 ms with shadows on). Examples:
    - x86-64 Medium `city-turn` 144.9 → 147.4 FPS and `sky` 539.5 → 571.3;
    - i686 Medium `ground` 502.1 → 537.5.
  - The Medium tier's extra cost from High traffic outside the city halved: x86-64 `sky` +0.18 → +0.10 ms, i686 +0.20 → +0.10.
* *Other sizes:* faster in 28 of 32 configurations, by up to 8.5 % (x86-64 640 × 480 Medium `ground`).
* *4K `ground`, where the graphics card limits the frame:* three configurations are equal within their spread. The fourth, i686 with High shadows, was 2.9 % slower (242.7 → 235.7 FPS, passes apart). The difference is confined to the first quarter of the section, where the baseline was faster than every other flight, and the work is identical frame by frame. Unexplained; a `--parts` pair is listed as next work.
* *Frame parts:* `shadows` is 0.05–0.07 ms shorter with Medium shadows and 0.01–0.04 ms with High and soft. Most of the rest is in `engine`.
* *Profiles (x86-64, city):* sampled CPU fell 0.22 ms a frame with Medium and 0.10 ms with High, the targeted shadow functions fell to 0.001–0.004 ms, and `getenv` halved.
* *T43:* not measured; T43 testing is deferred.

**Tests.** Private suite trees built from the working tree, 18:50–19:02 AEST. Each ran with a private HOME and XDG directories, dummy audio, and `ctest -j6 -E '^legacy-render-pixels$'`; the i686 tree used the sysroot `LD_LIBRARY_PATH`.
* *Both architectures:* 125 of 130.
* *Failures:* the same two as before, `native-mouse-menu-integration` and `native-mouse-original-hit-testing`.
* *Not run:* the same three as before.
* *New tests:* `shadow-indexes` and `shadow-indexes-linear` pass on both.
* *Earlier result:* 123 of 128 before these two tests were added.
* *Two first aborts on x86-64:* `menu-fonts-pack` and `hud-phosphor-art` aborted on the first x86-64 run. They read `../assets` relative to the build tree, and the new suite tree had no `assets` link beside it. With the link added, both passed.
* *Checked earlier:* the unit test's no-memory fallback, and identical output on both architectures.

**Installed.** 19:02–19:03 AEST: `scripts/verify_patches.py` passed (17 files, none updated). Then `tools/build-offline gp1` and `--32` installed x86-64 `4d0c0d17…` and i686 `236e5354…`, identical to the tested candidates. The build was incremental in the trees that produced them; no clean rebuild was made for this entry. The previous players are kept in `.local/traffic-density-20261209/baseline/`.

**Rule.** All four changes are in shared code, with no system-specific path and nothing greyed out ([rule table](TRAFFIC-PERFORMANCE-20261209.md#how-the-optimisation-rule-is-met)):
* *Pictures:* the changes find the same entries and footprints, the unit tests compare them with the scans, and the pictures are byte-identical against the previous players.
* *Gain:* measured on both architectures, at three sizes, with every shadow mode and density. It is larger outside the city with Medium shadows. The one exception is a GPU-bound 4K result, recorded above.
* *Evidence:* [traffic-performance-20261209.json (reference)](HISTORICAL-REFERENCES.md#ref-d8a532ab9c01).

<a id="framerate-rewrites-measured"></a>

## 9 December 2026 · Frame-rate rewrites measured: the city runs 6–13 % faster

**Request.** After the picture checks of the [frame-rate rewrites](#framerate-rewrites-start), the user wrote: "you are now approved for fps checks". [Guide](FRAMERATE-REWRITES.md#measurements)

**Change.** Measurement only; the installed players are unchanged.

* *Benchmark switches.* `scripts/bench_shadows.py` removes the calling shell's `GP_` variables, so a developer switch never reached a flight. `run --env GP_NAME=VALUE` and `matrix --baseline-env`/`--candidate-env` now pass one explicitly; a variable the script sets for the flight cannot be overridden. [Testing guide](TESTING.md#developer-switches-in-benchmark-flights--9-december-2026)
* A private copy of `bench/t43-mission1.txt` that ends after `ground` (below), because the full route's `forward` section has a 10.5-second loading frame on these players and `bench_shadows.py` rejects a timed section with one.

**Builds and data.** Candidates: the installed players x86-64 `1cdfc3b0…` and i686 `06d8f7a2…` from the [rewrites entry](#framerate-rewrites-start). Baselines: the stage 3 players x86-64 `3f0396ed…` and i686 `a0a174be…`, built with the fixed clock in `.local/bench-determinism-20261209/proto/build` and `build32`. English PC OEM v1.19.2 prepared image `26102bf8…` (OEM `GPOLICE.EXE` `7bfd6236…`). Route `.local/framerate-rewrites-20261209/t43-city.txt` (`73d20133…`): `bench/t43-mission1.txt` (`ac122d48…`) up to `section level`, then `section end` and `quit`.

**Configuration and inputs.**

* `scripts/bench_shadows.py matrix`, `--mode hard` (the shipped INI with five hard-edged shadows; flight INI `8ba92993…`) and `--mode off`, 1920 × 1080, SDL offscreen on NVIDIA EGL with vsync off, `--step-ms 7` (fixed game clock), `--cpus 3-5,9-11`, baseline–candidate–candidate–baseline order. Private HOME, XDG directories and saves for every flight, dummy audio. Ryzen 5 3600, GTX 1660 SUPER, NVIDIA 580.196.07. No other game, build or GPU work ran during the timed flights.
* Same player, 11:27–11:43 AEST: `matrix OUT --baseline '{bits}/gpolice-native' --candidate '{bits}/gpolice-native' --baseline-env GP_OWNED_READS=0 --baseline-env GP_TEXTURE_MEMO=0 --bits 64 32 --modes hard --repeats 2 --route ROUTE --step-ms 7 --cpus 3-5,9-11`.
* Old against new, 11:43–11:58 and 12:05–12:20: `--baseline '.local/bench-determinism-20261209/proto/{bits}/gpolice-native' --candidate '{bits}/gpolice-native' --modes hard off --repeats 2`, otherwise the same.
* Frame parts, 12:20–12:29: as the same-player series with `--repeats 1 --parts` (`GP_FRAME_PARTS=cpu`).

**Results.** These are fixed-clock figures: compare them only with each other, not with real-time flights such as the [gap assessment](#framerate-gap)'s.

* *Same work.* Within each architecture and shadow mode, every flight drew the same draws, triangles, packets, shadow casters and groups in every frame of `load`, `city-turn`, `city-ahead`, `climb`, `sky` and `dive`, rewrites on or off, old player or new. Only the mission-start wait and the length of the last section, `ground`, vary by a few frames. Every flight's frame rate per section is in the [evidence file (reference)](HISTORICAL-REFERENCES.md#ref-2ea21013b164).
* *Same player, rewrites off against on* (four flights each):

  | Section | x86-64 off | x86-64 on | Change | i686 off | i686 on | Change |
  | --- | ---: | ---: | ---: | ---: | ---: | ---: |
  | `city-turn` | 123.7 | 133.0 | +7.5 % | 86.9 | 95.6 | +10.0 % |
  | `city-ahead` | 95.8 | 103.6 | +8.1 % | 67.6 | 74.5 | +10.3 % |
  | `sky` | 454.9 | 500.0 | +9.9 % | 322.9 | 363.6 | +12.6 % |
  | `ground` | 518.5 | 567.6 | +9.5 % | 378.1 | 424.4 | +12.3 % |

  In `city-turn` the four flights of each side lie within 2.5 % of each other and the sides do not overlap (x86-64 122–125 against 132–134). City frames are 0.57 ms (`city-turn`) and 0.79 ms (`city-ahead`) shorter on x86-64, 1.05 and 1.38 ms on i686: 0.25 µs and 0.45–0.47 µs a draw. The 95th-percentile frame falls by a similar proportion (6.6–9.7 %).
* *Old players against new* (four flights each):

  | Section | x86-64 hard, old | new | Change | x86-64 off, old | new | Change | i686 hard, old | new | Change | i686 off, old | new | Change |
  | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
  | `city-turn` | 124.6 | 131.8 | +5.8 % | 153.3 | 162.1 | +5.7 % | 86.6 | 95.5 | +10.2 % | 103.4 | 115.5 | +11.7 % |
  | `city-ahead` | 97.1 | 103.4 | +6.5 % | 116.8 | 123.7 | +5.9 % | 67.4 | 74.2 | +10.1 % | 78.2 | 88.4 | +13.1 % |

  City frames are 0.35–0.63 ms shorter on x86-64 (0.16–0.21 µs a draw) and 1.01–1.48 ms on i686 (0.46–0.52 µs a draw). The old players run within 1 % of the new ones with the rewrites switched off (x86-64 `city-turn` 124.6 against 123.7, i686 86.6 against 86.9). On x86-64 the new player with the switches off is about 0.06 ms a frame slower than the old player (its switch checks, the dormant oracle hook and the rest of the new code; not separated), so the same-player series slightly overstates the gain there; this series is the gain a player sees. One x86-64 new-player flight was slow (128.4 in `city-turn`, against 132.7–133.3 for the other three).
* *Against the assessment's prediction.* It predicted about 0.31 µs a face on x86-64 and 0.45 µs on i686; those estimates were made before the in-order draw merging it listed was found to exist already. Measured: 0.16–0.21 µs a draw on x86-64 (0.25 µs in the same-player series) and 0.45–0.52 µs on i686. Its gate, a bridge saving of at least 0.3 ms on x86-64, is met by the whole city frame (0.35–0.79 ms across both series) and by the bridge part alone (0.46–0.48 ms, below).
* *Frame parts* (`--parts`, two flights a side; the part timers lengthen every frame, so these frame rates are lower than above). The bridge part, which does the engine reads and texture lookups, falls by 0.46 ms in `city-turn` (3.48 → 3.02 ms) and 0.48 ms in `city-ahead` (4.64 → 4.16) on x86-64, and by 0.87 ms (4.87 → 4.00) and 1.12 ms (6.53 → 5.42) on i686. Shadows fall by up to 0.08 ms (their live reads use owner reads too), the engine part by up to 0.17 ms and draw by up to 0.06 ms. One x86-64 rewrites-on flight was slow in `city-ahead` (92.6 against 97.8 FPS).
* *T43.* Not measured. The laptop's flights run from the USB kit (`sh play.sh bench-gp1`), which still carries older players.
* *Branch check, later on 9 December 2026.* At the user's request the work was split: `performance-rewrite` holds the batched shadows (`44706a0`), the repeatable benchmarks (`4160ff5`) and this work (`f5222bd`) on top of `main` ([branches (reference)](HISTORICAL-REFERENCES.md#ref-3e9464396ca4)). On that branch, 14:02–14:09 AEST: `scripts/verify_patches.py` passed with `pcrecomp-owner-reads.patch` last. `tools/build-offline gp1` and `--32`, from empty build directories (the earlier ones kept as `gp1-64.before-branch-check` and `gp1-32.before-branch-check`), rebuilt both players bit for bit (`1cdfc3b0…`, `06d8f7a2…`), so every check and flight above applies to the branch unchanged. Both private suite trees, rebuilt from the branch: 123 of 128 on each architecture, the same two failures and three not run as before. `scripts/compare_shadow_batches.py` with the branch build as baseline and candidate, on the NVIDIA GPU (i686 with `--lib-path` for the sysroot and its `pulseaudio` directory): 27 fixture configurations on each architecture, 0 differing comparisons, so batched shadows still match the unbatched path (`GP_SHADOW_BATCH=0`) exactly with the rewrites in place.

**Rule.** The gain applies to every system and renderer, with no reduced path. It was measured on both workstation architectures, with and without vehicle shadows, and is larger on i686, the build that older 32-bit machines run. The pictures are the same: identical frames for one player with the rewrites on and off, and identical work frame for frame in every flight above. The T43 measurement is still to be made.

<a id="framerate-rewrites-start"></a>

## 9 December 2026 · Frame-rate rewrites started: exact Rewrite 1 pieces, the Rewrite 2 oracle and the Rewrite 3 survey

**Request.** After the [frame-rate gap assessment](#framerate-gap) the user asked: "start all proposed rewrites. dont perform framerate testing until i givr permission". [Guide](FRAMERATE-REWRITES.md)

**Change.** Built and installed in both players; no setting added, and players see no difference. *(Later the same day: apart from a higher frame rate, [measured](#framerate-rewrites-measured).)*

* *Rewrite 1, owner reads.* `hle_vm_read_owned` in the runtime's `guest_mem.c` serves every engine read of the original game's memory on the thread that holds the machine. It keeps the last four ranges it validated, tagged with a release generation that every release bumps under the range lock, and copies from them without the lock. `hle_machine_held` (new in `host_lite.c`: the thread is inside lifted code, depth > 0) gates it; the reference is weak so range-table unit tests that do not link the host keep the locked path. Used by `oem_runtime.c` `read_memory`, the material mirror's pre-write check and the vehicle-shadow `read_bytes`. `GP_READ_ORACLE=1` checks every read against `hle_vm_read`; `GP_OWNED_READS=0` turns the owner path off.
* *Rewrite 1, texture identity memo.* `engine_bridge.c` `indexed_identity` keeps 256 entries of each indexed textured face's GPU texture and slot link, keyed by handle, registration index and device binding and valid for one `gp_engine_resource_generation`. Every mutating entry point of the texture cache, the registration owner and the native session bumps the generation first. Fixtures that link the bridge or the owner without `engine_texture.c` get weak fallbacks: a generation that changes on every call, and a no-op bump. `GP_MATERIAL_ORACLE=1` checks every hit against the full lookup; `GP_TEXTURE_MEMO=0` turns the memo off.
* *Rewrite 1, colour scan.* `engine_live_material.c` no longer compares every vertex colour before resolving a material; `gp_engine_material_resolve` ignored the result.
* *Rewrite 1, in-order legacy merging.* No change. `draw_packet` already merges adjacent identical-state packets on every renderer, including OpenGL 1.4–2.1. The assessment carries a dated correction.
* *Rewrite 2, oracle.* `src/model_oracle.c` and `scripts/integrate_model_oracle.py` (now in `scripts/lift.sh`, before the register-handoff audit). `GP_MODEL_ORACLE=4875b8[:every]` replays one call in `every` of the transform `4875B8` from a saved copy of every guest range and the register file and requires identical writes and registers. `gp_model_oracle_enter` is a `publish` handoff in `evidence/lifted-native-handoffs.json`; the hook sits after `RECOMP_REGS_LOCALS` and returns through `RECOMP_REGS_IN(); RECOMP_RETURN();` so the audit's no-bare-return rule holds. The runtime gained `hle_vm_ranges` for it. During its two runs the oracle clears the lifted loops' yield hook (`recomp_yield_hook`) and puts it back afterwards, so the runtime's hand-over code (`hle_yield`, `hle_block_begin`, `hle_block_end`) is unchanged.
* *Rewrite 3, survey.* `GP_WORLD_SURVEY=1` reports, every 1,000 game passes, the shapes `4875B8` transforms per game pass and over the run, read only. (The game leaves through `ExitProcess`, which skips `atexit`, so an exit-only report never printed.) `engine_bridge.c` gained `gp_native_engine_game_pass_observer` to count passes.
* *Tests.* `tests/guest_mem_pinned_reads.c` also compares owner reads, with and without the machine, against the reference scan. `tests/native_shadow_live.c` stubs the owner read beside its existing `hle_vm_read` stub.

**Optimisation rule.** Each piece reads the same bytes and draws the same faces in the same order with the same state, on both architectures and every renderer, with no reduced path; the oracles and the pixel comparison below check it. The gain is general (a lock and table search per read, two hash lookups and a slot resolution per face, a per-vertex loop) but has **not been measured**: the user asked for no frame-rate testing until they permit it. *(Later the same day the user permitted it: [measured](#framerate-rewrites-measured).)* [How each piece meets the rule](FRAMERATE-REWRITES.md#how-the-optimisation-rule-is-met)

**Builds and data.** Installed players x86-64 `1cdfc3b0bbb74261e4419ed999f91edf003b3e42870243b9727ce95be50086ec` and i686 `06d8f7a27fda32337d80f4020e61e3823b87e69a2e0e977f9173babbe099b115`, built from uncommitted work on commit `13f5eea` with `tools/build-offline gp1` and `tools/build-offline gp1 --32`. *(Committed later the same day with this record, unchanged, on the branch `performance-rewrite`; the runtime changes are `patches/pcrecomp-owner-reads.patch`, which `scripts/verify_patches.py` reproduces byte for byte.)* A first installation at 10:21 (`e2797ab2…`, `f3fc5817…`) changed the runtime's hand-over code; it was replaced at about 11:05, after the picture check below. Baselines `3f0396ed…` (x86-64) and `a0a174be…` (i686), commit `13f5eea`. English PC OEM v1.19.2 prepared image `26102bf8…` (OEM `GPOLICE.EXE` `7bfd6236…`). Private comparison builds, all in `.local/framerate-rewrites-20261209/variants`: T `61c2bbd5…` (switches added), Tnh `d7f770f8…` (T without the oracle hook), V1 `bf995770…` (colour scan back), V2 `434d987d…` (old hand-over bodies), R `1cdfc3b0…` (the final source; byte-identical to the installed player), R-pattern `bc9a0960…` and R-zero `9f618717…` (`-ftrivial-auto-var-init` on the runtime and renderer libraries).

**Configuration and inputs.** `scripts/verify_attract.py OUT --demo 1 --seconds 240 --binary PLAYER`: x11 driver (software Mesa on a private Xvfb display), template `config/GPoliceNative.ini` (`74afc4db…`) copied into each run directory, private HOME, XDG directories and saves, silent audio, 640 × 480. `GP_BENCH_STEP_MS=7` (fixed game clock) and `GP_BLOOM_CAPTURE_DIR=…`, `GP_BLOOM_CAPTURE_FRAME=600`. Wrapper `.local/framerate-rewrites-20261209/run.sh NAME PLAYER 600 [oracle]`, with `STEP=7` and optional `CPUS` (pinning, scheduling checks only) and `RUN_SECONDS`; `compare.py A B` compares the four capture files byte by byte. Oracle runs set `GP_READ_ORACLE=1 GP_MATERIAL_ORACLE=1 GP_MODEL_ORACLE=4875b8:97 GP_WORLD_SURVEY=1`. Ryzen 5 3600, 9 December 2026, 10:25–11:30 AEST. No frame time was read or reported.

**Results.**

* *Repeatability.* Two runs of the baseline gave byte-identical captures (`world-after` `0530f043…`), and so did two runs of each new build.
* *Same player, rewrites on against off.* Byte-identical `world-before`, `emission` (8-bit and float) and `world-after` captures for Tnh with defaults against `GP_OWNED_READS=0 GP_TEXTURE_MEMO=0`, and for R with defaults against the same switches (`world-after` `72bc1956…` in all four).
* *Oracles.* On R: the read and material oracles compared every engine read and every memo hit through the capture and beyond without a difference; the model oracle compared 4,000 calls of `4875B8` (one in 97 of 388,000) with 0 mismatches, 353.8 bytes in 65.4 runs written per call. The capture with every oracle on was byte-identical to the plain run. The same held on the first installation (2,000 calls compared, 0 mismatches).
* *Across builds.* Every new build drew frame 600 like the baseline except one purple engine-glow sprite at the left edge, drawn in a different animation phase: 1,251 pixels (3,483 bytes of `world-after`) in (0,148)–(40,194), largest step 133. The cause is not the rewrites. Tnh with the switches off, R with the switches off, R-pattern and R-zero all drew the moved sprite; V2 with the switches off drew the baseline's. V2 and R differ only in code that does not run in these checks. Per-function machine code of the baseline and Tnh is identical for every lifted routine; every function that differs is in a file this change edited. Pinned to one CPU (`CPUS=4` and `8`, `RUN_SECONDS=600`), the scene shifted against the unpinned runs for both players (275,540 bytes differ), but the two players again differed only in that sprite (1,771 bytes). So thread timing is not the cause, and neither are uninitialised locals in the runtime or renderer. The source of the dependence is not identified ([guide](FRAMERATE-REWRITES.md#the-picture-check)). Until it is, pictures of one change are compared with the same player and its off switch.
* *Hand-over code.* The first installation added two thread-local accesses to `hle_yield`, `hle_block_begin` and `hle_block_end` for the oracle. They are gone: `hle_machine_held` is `depth > 0` (the runtime already forbids touching guest-shared state between block begin and end), and the oracle clears the yield hook instead of a yield hold. Per-function comparison confirms `hle_yield`, `hle_block_begin`, `hle_block_end`, `shim_entry`, `yield_hook`, `mach_enter` and `mach_leave` are the baseline's machine code.
* *Survey.* Attract demos on R, 6,000 game passes: 488,626 transforms of `4875B8` (81.4 a pass, at most 257), 20.9 distinct shapes a pass (at most 62), 205 distinct shapes in the run, 204 of them in more than one pass, 12 whose record or data pointer changed while in use; formats 0/1/2/3 = 0/2,147/486,479/0 calls.
* *Unit tests.* Private suite trees `.local/framerate-rewrites-20261209/build` and `build32` (the i686 one with `tools/cc32` and `cmake/linux-i686.cmake`), every target rebuilt from the final source, `ctest -j6 -E '^legacy-render-pixels$'` with private HOME and XDG directories and dummy audio: 123 of 128 passed on each architecture, including `guest-mem-pinned-reads` (owner reads against the reference table scan, with and without the machine), `flat-memory-bounds` and `lifted-native-register-handoffs`. Not run: `optional-resource-overrides`, `verified-oem-callback-integration` and `native-graphics-capabilities-original` (they need private data or the project `.venv`). Failed as before this work: `native-mouse-menu-integration` and `native-mouse-original-hit-testing` (75 lifted copies against 73). An earlier run on the first installation had the same results, plus one `input-events` abort on i686 under `-j6` that did not recur alone (3 of 3), with `--repeat until-fail:20` (20 of 20) or under parallel load (20 of 20).
* *i686.* `verify_attract.py` reads the game's memory through an observer that supports only the 64-bit host, so the i686 player was checked in flights instead: a private copy of the T43 route ending after `ground` (`.local/framerate-rewrites-20261209/t43-city.txt`, `73d20133…`), `bench_shadows.py run --bits 32 --mode hard --step-ms 7`, 1920 × 1080 on the NVIDIA GPU, `GP_BLOOM_CAPTURE_FRAME=1800` passed with `--env`. The mission start took 1,644 or 1,645 game frames before `city-turn`, so each capture fell on one of two route frames, and every capture of the same route frame was byte-identical. Route frame 1,644 (`world-after` `93579b8c…`): x86-64 with the rewrites on, i686 with them on (one flight) and i686 with them off (three flights). Route frame 1,645 (`8cab9bd8…`): x86-64 with them off, i686 with them on (two flights) and the i686 oracle flight. The two route frames differ in 18,954 pixels of moving traffic and effects. The oracle flight (`GP_READ_ORACLE=1 GP_MATERIAL_ORACLE=1 GP_MODEL_ORACLE=4875b8 GP_WORLD_SURVEY=1`, on a copy of the route with wall-clock wait limits 20 times longer that ends after `city-ahead`, `t43-city-oracle.txt`) finished without a difference: the model oracle compared 8,000 of 776,000 calls with 0 mismatches (408.4 bytes in 68.3 runs written a compared call), neither other oracle stopped the game, and its draws, triangles, packets and shadow casters matched the plain flights frame for frame. Its survey over 8,000 game passes in the city: 795,090 transforms (99.4 a pass, at most 865), 23.3 distinct shapes a pass (at most 74), 101 shapes in the run, 99 of them in more than one pass, none whose record or data pointer changed; every call was format 2. A first oracle flight on the unmodified route copy was stopped by the mission start's 60-second wall-clock wait.

**Rule.** The pixel comparison the rule asks for is the same-player one, and it is exact. The cross-build sprite difference is larger than one 8-bit step and is explained above as a pre-existing dependence of the demo's state on the build, present with the rewrites switched off. Frame rates have not been measured: the user has not yet permitted it. *(Measured later the same day: [frame rates](#framerate-rewrites-measured).)*

<a id="framerate-gap"></a>

## 9 December 2026 · Research tools updated; the frame-rate gap with Weapons of Justice assessed

**Request.** The user asked: "update ghidra and rea, then deep dive into the code and assess what would need to be rewritten to bring the framerate of gpolice more in line with the framerate of weapons of justice". [Report](FRAMERATE-GAP-ASSESSMENT-20261209.md) · [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-2e7dfc411aef)

**Change.** Research tools and documentation only. Neither game's source, build or installed player changed.

* `tools/research-env.sh` now selects REA 7.0.0 by default, with Ghidra 12.2, Temurin JDK 25.0.5.1+2 and Node 24.22.3. `rea-6.10.1` selects the previous set and `historical` the nexus-env set. REA 7.0.0 is installed in `.local/research/tools/rea-7.0.0` (`package.json` pins `rea-agents` 7.0.0; `package-lock.json` SHA-256 `a4511854…`). Ghidra 12.2 was already installed and is still the newest release.
* Checked: `rea --version` and `rea doctor` in all three sets. `rea decompile GPOLICE.EXE 0x4875b8 --detail complete` returned `ev_fafa5812…`. `rea inspect-native-instruction GPOLICE.EXE 0x4a1cb4` returned `not-in-listing` (`ev_e35ebd40…`), because Ghidra never reaches that routine. Its callers were taken from the lifted listing instead; the [report](FRAMERATE-GAP-ASSESSMENT-20261209.md#research-tools-updated) records this adaptation.

**Builds and data.** GP1 x86-64 `3f0396eda06330ec14900419aeeea792efcd67195b317a37aa636702ebc9aeec` and i686 `a0a174be2f43005bd62a2ac48abdf17fe790c4e28bfb672c16c98eceefcb3aab` (commit `13f5eea`, as installed). WOJ x86-64 `4570fbc2c92c8de2262f99c504b9ed1c10b35442bd5e891899db9a9a403c22cd` and i686 `abc887c934b22976d5a34b92afa956069aae095c8dc786d84fcea42aa7b6e63c`. English PC OEM v1.19.2 prepared image `26102bf8…` (OEM `GPOLICE.EXE` `7bfd6236…`); PAL SCES-01625 for WOJ.

**Configuration and inputs.**

* GP1: route `bench/t43-mission1.txt` (`ac122d48…`), `bench_shadows.py run --mode hard` (shipped INI with five shadows and hard edges), 1920 × 1080, `--cpus 3-5,9-11`.
* WOJ: shipped `config/GPoliceWOJ.ini` (`ea0e0883…`) copied into a private directory and passed with `--config`. Back on Patrol with `verification/t43/bench-patrol.pad` (`e3eb1cb2…`), 1920 × 1080, vsync off, uncapped, frame queue 1 and driver, pinned to the same cores.
* Private HOME, XDG directories and saves for every run, SDL offscreen with NVIDIA EGL, silent audio. Ryzen 5 3600, GTX 1660 SUPER, NVIDIA 580.196.07. 9 December 2026, 09:00–09:15 AEST.
* Commands are in the report's [reproduction section](FRAMERATE-GAP-ASSESSMENT-20261209.md#reproduction-and-limits).

**Results.**

* **Measured gap, observed.** The gap is confined to the city.

  | City section | GP1 x86-64 | WOJ x86-64, FrameQueue 1 | WOJ x86-64, FrameQueue driver | GP1 i686 | WOJ i686 |
  | --- | --- | --- | --- | --- | --- |
  | `city-turn` | 142.4 FPS | 434.0 | 710.1 | 97.5 | 342.3 |
  | `city-ahead` | 90.2 FPS | 450.6 | 735.6 | 62.4 | 380.2 |

  In `sky` and `ground` the games are within 1.0–1.4 times of each other at shipped settings. GP1 is faster in `forward`. A repeat pair agreed within 4 %.
* **Cost per face, measured.**
  * GP1 costs 0.55 ms + 1.85 µs per face on x86-64, and 0.75 ms + 2.69 µs per face on i686.
  * WOJ's drawing costs 1.13–1.35 ms + 0.008–0.013 µs per city triangle, plus about 1 µs per city draw.
  * On the T43 (field runs of 6 December), GP1 costs about 19.5 µs per face (untimed city turn 25.74 FPS). WOJ holds 49–60 FPS there, drawing in 8.2–8.4 ms.
* **City-frame profile.** The stage 3 x86-64 city frames, reanalysed with the load frame and the frames that drew no city excluded, take 6.86 ms. The bridge takes 2.70 ms, the recompiled world geometry 1.41 ms and vehicle shadows 1.81 ms. Texture upload takes 0.02–0.03 ms and the simulation 0.05 ms.
* **Texture trace, observed.** In the city, the port uploads 63 and 83 new textures over 1,641 and 724 frames. No handle is uploaded twice.
* **Assessment.** All figures are derived; see the [report](FRAMERATE-GAP-ASSESSMENT-20261209.md#what-would-have-to-be-rewritten).
  * Rewrite 1, exact bridge fast paths and in-order legacy merging: about 1.1 ms of a 6.86 ms city frame. 16–25 days.
  * Rewrite 2, an exact native world pipeline: about 3.0 ms, roughly halving the city frame. 55–85 days.
  * Rewrite 3, GPU-resident world geometry, is the only path in line with WOJ. It is not exact, so it needs the user's decision under the optimisation rule.
  * Recommendation: Rewrite 1 first, measured on the T43, then the user's decision.

**Corrections to earlier entries.** The [stage 4 entry](#native-model-assessment) and its report used sampled flights whose `city-turn` contained the 3.6 s mission-load frame.

* Its "0.73 ms of texture upload" is 0.02 ms in city frames.
* Its complete-path saving becomes 2.05 ms (1.42–2.64) of 6.86 ms on x86-64 and 1.99 ms (1.34–2.60) of 7.86 ms on i686.

Both passages are labelled with this date, not rewritten.

**Optimisation rule.** Nothing was implemented. The report states how each proposed rewrite would meet the rule, or why it would not.

**Limits.**

* One flight per architecture and game, plus one x86-64 repeat pair.
* WOJ i686 was flown only with the shipped frame queue.
* The i686 profile has program-counter samples only.
* T43 savings are derived from the 6 December field runs.
* Effort figures are estimates.
* An untested WOJ lead: 1–10 % of WOJ frames report the whole city (413,020 triangles) ([WOJ record (reference)](HISTORICAL-REFERENCES.md#ref-eee8ea0b4521)).

<a id="bench-determinism"></a>

## 9 December 2026 · Repeatable benchmark flights and the stage 3 frame-rate correction

**Request.** After the [stage 3 report](#shadow-batching), the user pointed out that frame rates varied a great deal between flights of the same player, and asked how to find the cause and reduce it. Of the options offered, they asked for the route and summary script to be fixed and for option 2, a deterministic fixed time step, to be investigated, without rerunning the benchmark yet. They also asked whether the original game's `GetTickCount` counter does anything better than the port's FPS counter. [Report](BENCH-DETERMINISM-20261209.md)

**Change.** Benchmark tools only. Nothing changes unless their variables or route commands are used.

* `src/bench_input.c` adds the route commands `until-no-world DRAWS [TIMEOUT_MS]` and `until-world DRAWS [HOLD_MS [TIMEOUT_MS]]`, which read the renderer's draw counters. It also adds the experimental `GP_BENCH_STEP_MS`:
  * a `GPBench.timeGetTime` shim returns a virtual time that advances by the step at every presented frame;
  * route steps after the first `until-game` run frame by frame in the presentation hook;
  * the virtual time advances 1 ms after 4,096 reads without a frame;
  * `gp_bench_import` exposes the shim.
* `src/snapshot.c` asks `gp_bench_import` first when binding each import. Without `GP_BENCH_STEP_MS` it returns 0 and every import binds as before.
* `bench/shadow-mission1.txt` and `bench/t43-mission1.txt` replace the 9-second `sleep` with an `intro` section (`until-no-world 100 60000`) and a `load` section (`until-world 100 1000 120000`). The shadow route's header no longer claims that traffic repeats.
* `scripts/bench_shadows.py` records frames without the city and the longest frame in each section, and fails flights that time the load. It adds `--step-ms`, `--cpus` (runs the game under `taskset -c`), `summary --after-load` and per-flight FPS columns.

**Builds.** Base `a56159b` plus this working-tree change. Built from the shared root with `BUILD_JOBS=10 tools/build-offline gp1` and `tools/build-offline gp1 --32` (SDK `c3353a5b…`) and installed. The object files of the changed sources are newer than the final edits, and the private copies used for the flights have the same hashes.

| Artifact | SHA-256 |
| --- | --- |
| `build/gpolice-native` (installed) | `3f0396eda06330ec14900419aeeea792efcd67195b317a37aa636702ebc9aeec` |
| `build32/gpolice-native` (installed) | `a0a174be2f43005bd62a2ac48abdf17fe790c4e28bfb672c16c98eceefcb3aab` |
| Earlier x86-64 prototype without frame-exact input, used only for the `hover.txt` pairs (private) | `4a99baad6154b91cef84cd77bbf115b80e60419903dbe17e0550b4de3946110b` |
| `bench/shadow-mission1.txt`, final | `cc7f777e9b3836b350527e58aee1ce8f9016d0f5884e6d27df70539d3d074c8a` |
| `bench/shadow-mission1.txt`, as flown (differs only in the header comment) | `01114924882aea3924ccbc15a642a723ad32e30970840604fb2949d1d93657c9` |
| `bench/t43-mission1.txt` | `ac122d48e933fdb68709904ebd95c66f10485206d9628b8b07392b53d63249c1` |

**Disc and configuration.** PC OEM v1.19.2 snapshot `local/original-v2.gpn` (`26102bf8…`) with `local/data-view-v2`. Each flight copied the template `config/GPoliceNative.ini` (`74afc4db…`) with the stage 3 overrides: 1920 × 1080 fixed windowed, VSync off, `[Shadows] DrawDistancePercent=100`, `OpacityPercent=70` and `AttractLog=false`. Shadows were soft (`Setting=5`, `SoftnessPixels=6`), except for the T43 route check, which had them off. Each flight had a private HOME, XDG directories and saves, `SDL_AUDIODRIVER=dummy`, and the offscreen SDL driver on NVIDIA EGL. The player's `build/GPoliceNative.ini` was neither read nor changed.

**Input sequences.**

* `hover.txt` (private): films skipped, Return until Mission 1 starts, the two new waits, then 20 s with no input (`hover`), quit.
* `shadow-mission1.txt`: as in stage 3, with the two waits in place of the 9 s sleep.
* `t43-mission1.txt`: as in USB v7.1, with the two waits.

**Commands.** From `gp1`, on 9 December. Re-analysis (no game run):

```sh
python3 scripts/bench_shadows.py summary .local/shadow-batch-20261208/matrix --after-load
python3 scripts/bench_shadows.py summary .local/shadow-batch-20261208/parts --after-load
```

Flights, 08:18–08:38, with `D=.local/bench-determinism-20261209`. `PLAYER` is `$D/proto/build/gpolice-native` for x86-64 and `$D/proto/build32/gpolice-native` with `--bits 32` for i686.

```sh
python3 scripts/bench_shadows.py run $D/fixed-1 --binary $D/proto/build/gpolice-native --bits 64 --mode soft --route $D/hover.txt --step-ms 7 --label fixed    # also fixed-2 (build 4a99baad…)
python3 scripts/bench_shadows.py run $D/real-1 --binary … --bits 64 --mode soft --route $D/hover.txt --label real                # also real-2
python3 scripts/bench_shadows.py run $D/route-fixed-1 --binary PLAYER --bits 64 --mode soft --step-ms 7 --label fixed          # also -2; route32-fixed-1/-2
python3 scripts/bench_shadows.py run $D/route-pinned-1 --binary PLAYER --bits 64 --mode soft --step-ms 7 --cpus 3-5,9-11 --label pinned  # also -2; route32-pinned-1/-2
python3 scripts/bench_shadows.py run $D/t43-route-smoke --binary PLAYER --bits 64 --mode off --route bench/t43-mission1.txt --label smoke
```

Pairs were compared with a one-off script over the per-frame `draws`, `triangles`, `packets`, `shadow_casters` and `shadow_groups` columns. After installation, the installed x86-64 player was started four times with private HOME, XDG and INI and `GP_BENCH_STEP_MS` set to `0`, `101`, `7x` and `abc`. Each run printed the range message and exited with status 2.

**Results.**

* **Mission start (observed).** In all 48 matrix flights `city-turn` began with roughly 900–1,900 frames that drew no city (22–30 draws), then one frame of 3.5–4.9 s while the city loaded. The length of that frame decided most of the spread. In the 6 December T43 field runs, `city-turn` began with 66–70 such frames: run 01 is 25.74 FPS without them, not 29.01.
* **Corrected stage 3 frame rates (observed, re-analysed).** x86-64 soft `city-turn` 123.5 → 134.1 FPS (+8.6 %), with every stage 3 flight faster than every stage 2 flight. Shadow work in `city-turn` fell by 0.54 ms (x86-64 soft), 0.18 ms (x86-64 hard), 0.63 ms (i686 soft) and 0.23 ms (i686 hard), with 28–30 casters a frame. The other changes, −3.5 % to +8.8 %, are within the spread. [Tables](SHADOW-BATCHING-20261208.md#correction-9-december-2026)
* **Time sources (static).** `timeGetTime` drives the game clock `0x482540`. The scheduler `0x4684A0` takes one simulation step per drawn frame below 32 ms. A 10 ms timer thread counts down `0x53B8E4`. `GetTickCount` feeds only the original debug FPS counter (`0x509EA4`, read only at `0x44C8DF` under debug flag `0x509638`); two further uses at `0x4D8BEB` and `0x4D8F1A` were not traced. The port's overlay and frame log measure presented frames more finely than that counter.
* **Fixed clock (observed).** With a 7 ms step, two flights of one player drew identical frame columns: 3,855 frames hovering, 8,340 frames of the shadow route on x86-64, and 8,354 on i686 apart from the first gameplay frame. On the real clock, the hover pair differed from the second gameplay frame.
* **CPU placement (observed).** Unpinned fixed-clock pairs still differed by 0.4–4.0 % (x86-64) and 3.5–7.8 % (i686) in the city sections. Pinned to CPUs 3–5 and 9–11, they agreed within 0.0–0.8 %.
* **Checks.** The re-analysis reported no problem flight. The T43 route check passed both waits and every section.

No new before/after series was run, as the user asked.

**Optimisation rule.** Not an optimisation: rendering and simulation are unchanged unless a benchmark variable is set.

**Earlier entry.** The frame-rate bullet of the [8 December stage 3 entry](#shadow-batching) is corrected above. It is labelled there, not rewritten.

<a id="native-model-assessment"></a>

## 9 December 2026 · Native model drawing path assessment (stage 4)

**Request.** The Beta 3 roadmap item from 8 December: use the stage 2 and stage 3 profiles to estimate what a native model drawing path would save on each architecture, trace the original path, design a comparison for a prototype and recommend whether to proceed. Assessment only, run as a scheduled task.

**Result.** [NATIVE-MODEL-PATH-ASSESSMENT-20261209.md](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md). Likely savings for a complete native path: 1.60 ms (1.11–2.07) of 6.29 ms CPU on x86-64 stage 3 city views; 1.27 ms (0.86–1.66) of 5.82 ms on i686 (derived from PC-only samples); 0.41 ms in the light dive and ground views; T43 0.7–4.7 ms of 34 ms (derived bounds). Recommendation: proceed partially, steps 1–3 in 12–18 days, then decide. Findings that correct [structural options, section C (reference)](HISTORICAL-REFERENCES.md#ref-23320c016df9): `4C2414` is a Q14 dot product, not a divide helper; the lifted model code is now 0.76 ms of the city frame and the bridge's checked reads and decoding 1.26 ms; the earlier 2–3.5 ms becomes 1.5–3.0 ms with the same assumptions. The section C text is kept as its dated estimate. *(Corrected 9 December 2026: these flights' `city-turn` included the 3.6 s mission-load frame. With city frames only, the complete path saves 2.05 ms (1.42–2.64) of 6.86 ms on x86-64 and 1.99 ms (1.34–2.60) of 7.86 ms on i686, and texture upload is 0.02 ms, not 0.73 ms. [Frame-rate gap entry](#framerate-gap).)*

**Evidence.** Reanalysis of the stage 3 sampler flights (`gp1/.local/shadow-batch-20261208/profile/`, `profile-t43-soft-64`): stage 2 players `367d90c4…` (x86-64) and `9920402d…` (i686) from `cf9082d`, stage 3 `77970271…` and `15f29932…` (`a56159b`), PC OEM v1.19.2 snapshot `26102bf8…`, route `bench/shadow-mission1.txt` (`eb5966b2…`), 1920 × 1080, soft shadows, NVIDIA 580.196.07. No new flight, game process or game build was run. Commands, from `gp1/.local/native-model-assessment-20261209`: `python3 -B classify.py RUN city-turn,city-ahead --json OUT` (add `--flat` for i686), `python3 -B estimate.py`.

**Calibration.** `sh bench/run.sh` compiled the lifted `4875B8` and `4C2414` with the release lift definitions against plain C (GCC 13.3.0, Ryzen 5 3600; i686 through `tools/cc32` with `-march=pentium-m -DRECOMP_FLAT_MEMORY`). Outputs matched; native transform 2.0–2.6 × faster, dot product 6.8–10.6 ×. Binaries `bench64` `fff650c9…`, `bench32` `c2c7e881…`.

**Limits.** One sampler flight per build and architecture; i686 world-pass shares derived; T43 has no lifted-code profile and an uncertain call count; the fractions removed are assumptions.

<a id="shadow-batching"></a>

## 8 December 2026 · Batched vehicle shadows (stage 3)

**Request.** The user asked for vehicle shadows to be batched, sharing shadow work across vehicles where possible. Hard and feathered edges at different heights, and depth and stencil state, had to match stage 2. Soft, hard and disabled shadows were to be measured on x86-64 and i686, with a logged run before and after the change to show the effect on frame rate. This is [roadmap stage 3 (reference)](HISTORICAL-REFERENCES.md#ref-4b3b0a4bab1c). During the work the user asked whether overlapping shadows should darken twice. Physically they should not, but changing it alters pictures, so on the user's instruction it is recorded as a [possible later step (reference)](HISTORICAL-REFERENCES.md#ref-ed81fb76c426) and in the [root roadmap (reference)](HISTORICAL-REFERENCES.md#ref-a4f64f9b420a). [Report](SHADOW-BATCHING-20261208.md)

**Change.**

* `vehicle_shadows.c` gathers the frame's contributing vehicles, in their original order, and calls the stencil renderer once per frame with one receiver range per vehicle. It flushes early only when the 32,768-triangle transfer buffer or the caster list cannot take the next vehicle.
* `gp_render_shadow_stencil` takes the caster list. It prepares each caster's values as stage 2 did, uploads all receivers once, sets the shared uniforms and state once, and draws the casters in groups whose scissor rectangles do not overlap. Casters whose rectangles overlap keep their relative order, so every buffer receives the same writes in the same order wherever two casters touch the same pixels. It restores state once and leaves the scissor box at the last submitted caster's rectangle, as stage 2 did.
* `GP_SHADOW_BATCH=0` puts every caster in its own group, for comparison. The frame log gains `shadow_casters` and `shadow_groups` columns, and `GP_SHADOW_TRACE` reports `batches=N`.
* New checks and tools: `tests/shadow_batch_compare.c` (ten scenes; RGB, depth/stencil and 57 lines of GL state), `scripts/compare_shadow_batches.py`, the route `bench/shadow-mission1.txt` and casters and groups in `scripts/bench_shadows.py`. `vehicle-shadows-test` checks the single call and the per-caster receiver limit.

No setting, default, shader or OpenGL feature changed. GL 3.0/3.1 and the legacy renderer keep the CPU projector, unchanged.

**Builds.** Base `cf9082d` plus this working-tree change, built from the shared root with `BUILD_JOBS=10 tools/build-offline gp1` and `tools/build-offline gp1 --32` (SDK `c3353a5b…`). The stage 2 comparison builds came from a private copy of `cf9082d` with the comparison fixture added, in `.local/shadow-stage2-20261208/gp1`. The stage 2 renderer sources are identical at the stage 2 commit `b3fd739` and at `cf9082d`.

| Artifact | SHA-256 |
| --- | --- |
| Stage 3 `build/gpolice-native` (installed) | `779702714753627e8d6aa9994465ecd1c24c183150a9c548b3f77dc9979ca9ff` |
| Stage 3 `build32/gpolice-native` (installed) | `15f2993264b69e4a45e5f8b4a9743e2d9f014f19ca9e01bcf9dab3975efc1e70` |
| Stage 2 x86-64 player (previously installed) | `367d90c4c7e380f2c1fbef6056ba8fb7a8e80a1b72fab3fbe880c3c2dbc61080` |
| Stage 2 i686 player (previously installed) | `9920402d4e8328b806a2a6d3390aee66abbb2d3c97dbe3f6f6173c20f348c2f3` |
| `shadow-batch-compare`, stage 2 / stage 3 x86-64 | `e796950e…` / `bf2df021…` |
| `shadow-batch-compare`, stage 2 / stage 3 i686 | `ec9578b5…` / `c11a8bff…` |
| `bench/shadow-mission1.txt` | `eb5966b2acdb31eeb0c22ff1a478559f034c985e0ba7c753d8658531356d5043` |

**Disc and configuration.** PC OEM v1.19.2 snapshot `local/original-v2.gpn` (`26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`) with `local/data-view-v2`. Each flight copied the tracked template `config/GPoliceNative.ini` (`74afc4db…`) and set 1920 × 1080 fixed windowed output, VSync off, `[Shadows] DrawDistancePercent=100` and `OpacityPercent=70`, and `AttractLog=false`. Soft was `Setting=5`, `SoftnessPixels=6`; hard `Setting=5`, `SoftnessPixels=0`; off `Setting=0`. Every process had a private HOME, XDG tree and empty saves, SDL offscreen video through NVIDIA EGL (GeForce GTX 1660 SUPER, driver 580.196.07), `__GL_SYNC_TO_VBLANK=0` and SDL dummy audio. The player's `build/GPoliceNative.ini` was not read or changed.

**Input sequence.** `GP_BENCH_INPUT=bench/shadow-mission1.txt`: menu Return presses until Mission 1 starts, then `intro` 9 s, `city-turn` with D held 12 s, `city-ahead` 20 s, `dive` with Down held 3 s, `ground` 12 s, quit.

**Commands.** From `gp1`, at 22:59 on 8 December:

```sh
python3 scripts/compare_shadow_batches.py .local/shadow-batch-20261208/pixel-x86-64 --baseline STAGE2-64 --candidate STAGE3-64
python3 scripts/compare_shadow_batches.py .local/shadow-batch-20261208/pixel-i686 --lib-path SYSROOT/i386-linux-gnu --lib-path SYSROOT/i386-linux-gnu/pulseaudio --baseline STAGE2-32 --candidate STAGE3-32
python3 scripts/compare_shadow_batches.py .local/shadow-batch-20261208/pixel-x86-64-mesa --vendor mesa --quick --baseline STAGE2-64 --candidate STAGE3-64
```

Then `.local/shadow-batch-20261208/series.sh`, 23:01 on 8 December to 00:14 on 9 December: `bench_shadows.py matrix` with `--repeats 2` for each architecture (soft, hard and off; stage 2, stage 3, stage 3, stage 2, twice: 48 flights), one `bench_shadows.py run … --parts` flight per build, mode and architecture (12), and one soft flight per build and architecture under the private stack sampler (4). CTest ran inside the offline build environment because its commands use the sandbox's `/work` paths.

**Results.**

* **Pixels.** Stage 3 and stage 3 with `GP_SHADOW_BATCH=0` matched stage 2 byte for byte in every file: 27 configurations and 9 benchmark frames on x86-64 NVIDIA and on i686 NVIDIA, and 8 configurations and 6 benchmark frames on Mesa 25.2.8 llvmpipe. The configurations cover GL 3.2 at 0, 2 and 4 samples with radii 0, 1, 6, 12, 17, 48 and 512, and GL 3.1 (CPU projector) at radii 0 and 6.
* **Fixture timing** (36 casters, one run each): complete time fell 23–84 % on both architectures. [Table](SHADOW-BATCHING-20261208.md#fixture-timing)
* **Shadow work in game** (`part_shadows_ms`, one parts flight each). Soft: x86-64 city-turn 0.66 → 0.43 ms and city-ahead 1.47 → 1.16 ms; i686 0.53 → 0.39 and 1.43 → 1.22. Hard: x86-64 0.44 → 0.37 and 1.09 → 0.84; i686 0.41 → 0.34 and 1.12 → 1.08. Off and `ground` were unchanged.
* **Profile** (x86-64 soft, city sections): `gp_render_shadow_stencil` 1.08 → 0.70 ms a frame, NVIDIA driver own time 1.70 → 1.35 ms. The original engine's textured polygons rose 2.43 → 2.61 ms with the traffic. On i686 the driver fell 1.21 → 1.07 ms.
* **Frame rate** (four flights per build; *corrected 9 December 2026: city-turn included the mission start, see [the correction](#bench-determinism)*). x86-64 soft city-turn +4.0 % and city-ahead +8.8 %; x86-64 hard −3.1 % and −0.2 %; i686 soft +5.8 % and −4.6 %; i686 hard −12.4 % and −3.5 %; off within ±1.2 %. Single flights in the shadowed city sections spread by up to 70 FPS within one build. Traffic depends on the host frame rate, so these changes are within flight-to-flight variation. [Tables and interpretation](SHADOW-BATCHING-20261208.md#in-game-measurements)
* **Tests.** `vehicle-shadows-test` and `native-shadow-live-test` passed on both architectures. `native-shadow-stencil-test` passed 18 runs on each. CTest passed 121 of 129, with the eight environmental failures recorded for [USB v7 (reference)](HISTORICAL-REFERENCES.md#ref-7c4eff562e21). `native-haze-pixels` fails identically with the stage 2 build in the sandbox, where llvmpipe gives four samples instead of two.

**Superseded runs.** A first version grouped only consecutive casters, and a second left the scissor box at the last caster drawn. Both passed every pixel and depth/stencil comparison; the second differed only in the `scissor_box` state line. Its matrix flights were stopped and are not used. In one of those comparisons a single stage 2 frame (x86-64, 4×, radius 48, `many`) differed in 1,056 bytes. Three further runs of each build all gave the stage 3 image, so this was variation in the baseline run. All are kept under `.local/shadow-batch-20261208/`.

**Optimisation rule.** Pictures: identical, zero 8-bit steps of difference. Every system: one path wherever GPU stencil shadows run, using only OpenGL calls stage 2 already used; the CPU projector, including the T43's, is untouched. General gain: fewer framebuffer binds, state changes and uploads, cheaper on both architectures and both drivers measured.

<a id="attract-playback-report"></a>

## 8 December 2026 · Demo playback findings report

**Request.** The user asked for documentation of the attract demo findings, for use if demo playback is worked on again. [Report](ATTRACT-PLAYBACK-20261208.md)

**Change.** Documentation only. The new dated report [ATTRACT-PLAYBACK-20261208.md](ATTRACT-PLAYBACK-20261208.md) covers how shipped demo playback works, where the frame rate and settings enter, the measurements, the user's failure, prior work in the port's own demo player, four fix options, verification, open experiments and the private evidence. It is linked from [the index](README.md), [ATTRACT-DEMOS.md (reference)](HISTORICAL-REFERENCES.md#ref-20f53402de77), [DEMO-TOOLS.md](DEMO-TOOLS.md), [NATIVE-BASELINE.md](NATIVE-BASELINE.md), [the handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01) and [the roadmap (reference)](HISTORICAL-REFERENCES.md#ref-8c49fefb6a4d). No source, setting, build or installed player changed; the players remain `367d90c4…` (x86-64) and `9920402d…` (i686).

**Method.** No game was launched. All work read existing files.

* **Logs.** The software-Mesa log `.local/attract-20261208/log-demo4` came from player `f61545a7…`. The six GPU logs in `nvidia-rotation2` came from `e27429c3…`. The user's ten logs in `local/play-runs/20261208-212433-b9683k1q` came from `367d90c4…`, and the user's failing launch `20261208-201547-icd6m229` left a `run.log` from `c6a82284…`. All used snapshot `local/original-v2.gpn` (`26102bf8…`). The `END`, `random_at_mission_begin` and first-playback-frame lines were read with `grep`, and the settings with `diff` of the `[config] active` lines. The four demo 4 logs were compared in pairs through `parse()` in `scripts/read_attract_log.py`.
* **Draws during setup.** A scratch C program stepped the generator from zero until it reached the state logged at the first playback frame. It was not kept; the formula is in the report.
* **Lifted code.** `grep` over `generated/` counted the generator calls and found every instruction that touches the two generator states. A scratch Python script built a direct-call graph from the `RECOMP_CALL` lines and searched it from the per-frame routines to the generators. It was not kept either.

**Results beyond the earlier entry.**

* The mission start resets both generators to zero at `0x458317`–`0x458319`, the only place that sets them.
* At the first playback frame the gameplay generator stood at 0 in 16 of 17 logs and at 1 in one.
* Setup drew 283–297 visual values with the reference settings and 499–513 with the user's, the same for each demo and profile.
* No log drew visual values outside the steps.
* With the user's settings, 90 % or more of host frames in demos 1–4 drew gameplay values outside the steps, against 14–55 % in the reference. The user's settings also raised the draws inside the steps.
* The animation tick `0x402038` calls the gameplay generator directly, and the world-walk effect factories at `0x47AD9C` and `0x47AEF2` reach it within two calls.
* The original playback routine ends a demo at the end of the recording, the 75-second cutoff or an input. The 32,760-byte read limit is the port's own guard in `gp_demo_tools_next`.

The user's failure is still unexplained, and no fix has been started.

<a id="attract-diagnostic-log"></a>

## 8 December 2026 · Attract demo retest and diagnostic log

**Request and report.** The user asked for both games' menu-idle demonstrations to be replayed, with the civilian collision exemption checked, and confirmed failures repaired. During this work the user reported that on their own machine the fourth or fifth GP1 demo ended in **Mission Failed** and showed the failure screen. The earlier demos in the same idle cycle looked normal. The user then asked for a log, switchable in the INI, that records how this happens, so they can reproduce it. [Guide (reference)](HISTORICAL-REFERENCES.md#ref-da981d3e2ca0)

**Builds.** Source baseline `69439bb` plus this working-tree change. Built from the shared root with `BUILD_JOBS=8 tools/build-offline gp1` and `tools/build-offline gp1 --32`.

| Artifact | SHA-256 |
| --- | --- |
| Previous x86-64 player, kept in `.local/attract-20261208/before/` | `c6a82284d57dab305586446171ed8fda0fff3373b5e6d7f77b9ea9c163da6bb0` |
| Previous i686 player, kept beside it | `431a7ee78e3e99ae19b95ec3741b90c8f851d2f9503050ec2e16efe51cedaeaa` |
| First logging x86-64 player (used for the software-Mesa demo 4 log) | `f61545a78bd1c2258cfb8b3b409de8a3389e79e3f8c7c2b5037e120902a2efbe` |
| x86-64 player with replay classification (used for the GPU rotation) | `e27429c3b645d4491d953d9d4302a57de19c4fb674a93bb97509178642b0bf92` |
| i686 player with replay classification | `a44f6f49e1775b40c95a6c1ab330c8b4e61dd637920b94784d577f31228e6b7f` |
| Installed x86-64 player, fresh-install default added (see below) | `367d90c4c7e380f2c1fbef6056ba8fb7a8e80a1b72fab3fbe880c3c2dbc61080` |
| Installed i686 player, fresh-install default added | `9920402d4e8328b806a2a6d3390aee66abbb2d3c97dbe3f6f6173c20f348c2f3` |

**Disc and settings.** Every run used the PC OEM v1.19.2 snapshot `local/original-v2.gpn` (`26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`) and `local/data-view-v2`. `--demo N` writes a private copy with the attract index preset. Settings came from the tracked template (`74afc4db…` after this change), copied into each run directory with fixed 640 × 480 windowed output, anti-aliasing and VSync off, CRT off, shadows 0, the requested `CivilianShipCollisions`, and `AttractLog = true` where logged. The logged private INI is `32645186156709b79a88bc3ff08fc965cb828ab5c5f7325600415253a424ac03`. Each run had a private HOME, XDG tree, empty save overlay and private PulseAudio sink. No run read or changed `build/GPoliceNative.ini`.

**Input.** x11 runs: Escape twice, one second apart, two seconds after launch, then no input, then `WM_DELETE_WINDOW`. Offscreen runs: Escape every half second while a startup film is open or the menu is not idle, Enter on the Quit dialog, until 15 seconds of idle root menu with no film; then no input; then SDL_QUIT through the input shim.

**Change.** `[Diagnostics] AttractLog`, default false, in [config_schema.inc](../src/config_schema.inc), both INI templates and [the settings guide](NATIVE-CONFIG.md#attract-diagnostic-log--8-december-2026). [attract_log.c](../src/attract_log.c) writes the log. [ship_collisions.c](../src/ship_collisions.c) gains a mission hook at seam `0x458293` and teardown `0x458c2a`, plus preference and effective-state accessors. [demo_tools.c](../src/demo_tools.c) forwards the playback routine's frame, record and step seams. [main.c](../src/main.c) configures the log and reports each presented frame. [play_native.py](../scripts/play_native.py) points the log at the launch's run directory. The checking tools changed as well. [verify_attract.py](../scripts/verify_attract.py) gained `--driver`, `--cpus` and `--attract-log`, extra state fields and offscreen startup-film handling. New are [compare_attract.py](../scripts/compare_attract.py), which reads the samples, and [read_attract_log.py](../scripts/read_attract_log.py), which reads the logs. With the key off, every log entry point returns at once and play is unchanged.

**Commands.** From `gp1`, with the results under `.local/attract-20261208/`:

| Run | Command | Result |
| --- | --- | --- |
| `rotation-true`, `rotation-false` | `python3 scripts/verify_attract.py DIR --seconds 660 --collision true` (or `false`), player `c6a82284…`, x11 | Exit 0, audio cleanup passed. Demos 1–5 and the wrap to demo 1 each reached the cutoff with exit 12 and no failed objective, flew with the original masks and restored the preference in the menu. Minimum health 4801–5001. |
| On/off comparison | `python3 scripts/compare_attract.py rotation-true rotation-false --json rotation-compare.json` | All routes matched. Largest difference beyond one frame: 658 units (demo 5), 272 (demo 3), 228 (demo 2), 63 (demo 4), 35 (wrap demo 1). |
| `demo4-true/false`, `demo5-true/false` | `--demo 4 --seconds 135` and `--demo 5 --seconds 135`, player `c6a82284…` | All four reached the cutoff and returned to the menu. A fresh demo 4 differs from a demo 4 reached in rotation from 1.1 s, so state carries between demos. |
| `log-demo4` | `--demo 4 --seconds 110 --collision true --attract-log`, player `f61545a7…`, x11 | Exit 0. Log of 816,826 bytes: 4,096 steps, `END` at t=74,877 with exit 12, `M` lines, `CLOSED returned to the main menu`. |
| `nvidia-rotation2` | `--driver nvidia --seconds 640 --collision true --attract-log`, player `e27429c3…` | Exit 0, audio cleanup passed, 236,049 presented frames at a mean of 360 a second. Six logs. All flights passed in `compare_attract.py`. |
| Mesa against GPU | `python3 scripts/compare_attract.py rotation-true nvidia-rotation2` | All routes matched. Largest difference 594 units (demo 5). |
| Demo 4 logs | `python3 scripts/read_attract_log.py log-demo4/attract-*-demo4.log nvidia-rotation2/attract-*-demo4.log` | Identical recorded input. The gameplay generator differs from step 2, the camera view and visual generator from step 208 (4.02 s), and the player position from step 1,449 (26.97 s, a hover). The gap holds at about 472 units. |

The first GPU attempt, `nvidia-rotation`, is kept as an incomplete run. The menu descriptor already reads idle while a startup film plays, so its offscreen input loop stopped pressing Escape and a 3,271-frame film played out. It was stopped at 2.5 minutes, before any demo, and its orphaned private game process was ended by process group. The film handling described in [the guide (reference)](HISTORICAL-REFERENCES.md#ref-ea297955d1b6) replaced that loop. An earlier smoke test, `nvidia-smoke`, ended with SIGABRT. The input shim's capture had left OpenGL error 0x502, which the 3.2 renderer treats as fatal, so offscreen runs no longer capture frames.

**Tests.** A private test build configured with `cmake -S . -B .local/attract-20261208/test-build -DCMAKE_BUILD_TYPE=Release` passed `native-configuration`, `native-demo-tools` and `civilian-ship-collisions`. Of the twelve `integration|ship-collision` tests, ten passed. `native-mouse-menu-integration` expects 73 lifted copies and finds 75; neither the lifted code nor that test changed in this work. `verified-oem-callback-integration` did not run because this checkout has no `.venv`. A `gcc -fsyntax-only -Wall -Wextra` check of `attract_log.c` was clean. The i686 player was built but not run in these checks.

**Findings.** The exemption is effective. Original playback depends on the host frame rate, because host-frame work draws from the gameplay random generator that the steps use. The user's **Mission Failed** was not reproduced. [Details and limits (reference)](HISTORICAL-REFERENCES.md#ref-62f8edac7b20)

**Fresh-install default, later on 8 December.** The user asked for the key to be present, set to false, in every fresh install's INI. The launcher (`play_native.py`), the Debian package's `setup.py` and the T43 USB `launch` script copy the templates, which already carry it. The game's own first-run writer did not. When launched directly with no INI, `gp_graphics_first_run` in [graphics_settings.c](../src/graphics_settings.c) wrote a minimal Medium-preset file without a `[Diagnostics]` section. It now also writes `[Diagnostics]`, the templates' one-line comment and `AttractLog = false`. [The settings test](../tests/graphics_settings.c) now asserts that the line is in the written file and that the parsed value is false. Existing INIs are not migrated.

**The user's sessions, later on 8 December.** The user's launch `local/play-runs/20261208-201547-icd6m229` (player `c6a82284…`, no log) shows demo 4, mission 50, ending in a failure. CD track 4 began about 55 seconds in, a 1920 × 1080 frontend screen appeared while the mission was loaded, and the return opened a submenu. The user's logged launch `20261208-212433-b9683k1q` (player `367d90c4…`) played ten demos, all of which ended normally. Its active `[config]` lines differ from the earlier launch only by `AttractLog=true`. `scripts/read_attract_log.py` compared the four logged demo 4 runs. The player's route stayed within 472 units with no health lost, while mission objects and events varied between 45 and 52 seconds. [Analysis (reference)](HISTORICAL-REFERENCES.md#ref-ac13e6cc3614)

Rebuilt with `BUILD_JOBS=8 tools/build-offline gp1` and `tools/build-offline gp1 --32`; the hashes are in the table above. In the private test build, `native-graphics-settings`, `native-graphics-menu-input` and `native-configuration` passed. A copy of the new x86-64 player was placed alone in `.local/attract-20261208/firstrun/` with no INI. It was launched with the snapshot, data view and a private save directory as its only arguments, with `GP_NATIVE_CONFIG` unset, private HOME and XDG directories, the SDL offscreen video driver, dummy audio and a ten-second timeout. It wrote `GPoliceNative.ini` beside itself with `AttractLog = false` under `[Diagnostics]`. It then exited 64, as a copy without its assets is expected to ("Cannot open native menu master pack"). `build/gpolice-native --check-config` accepted that file and both templates. No input was given.

## 6 December 2026 · Public Beta 2 source

The public checkout carries the native source from development checkpoint `b1d86c7`. The first game lives under `gp1/` and includes its own importer, pinned recompilation framework patches and disc-derived table generators. The shared settings renderer loads the locally prepared body and title atlas headers during compilation. [Current build instructions](../BUILDING.md)

On x86-64 Linux, the contributor preparation used the PC OEM v1.19.2 executable (SHA-256 `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`) and matching PC game data. The check used cached copies of the pinned upstream framework and Python wheels. It applied the patch stack, generated the snapshot and lifted C locally, verified 151 native register handoffs, and passed all six checksums in `disc-tables.sha256`. The three CPU regressions in the build guide passed on a Release configuration. They cover control-menu input, billboard textures and the selective bloom catalogue. A separate x86-64 Debug link with `-O0 -g0` built the full native player (SHA-256 `b3027e8ccfd87ed0dea1f4b95d8abf794037ae4b2f8f748e28de988f6dd23adc`). The launcher preflight used `python3 scripts/play_native.py --check --audio isolated --config ABSOLUTE_TEST_INI --saves ABSOLUTE_TEST_SAVES`, a private HOME and the contributor INI. It validated the binary, snapshot, configuration and disc data. It took no gameplay input.

For this source distribution, see [building and testing from your own disc](../BUILDING.md). Historical results below describe their recorded checkpoints.

## 2026-11-08 — Contributor source distribution

The [contributor build guide](../BUILDING.md) documents disc import, local generation of the development fixtures, the original-art defaults and the portable regression commands. The [historical reference index](HISTORICAL-REFERENCES.md) identifies private supporting material cited by the guides.

## 2026-11-08 — Restored Control Setup title and separated debug bindings

The original metallic title now draws above both input tabs. The first two mouse buttons read Left Click and Right Click. A full-width Debug controls divider separates navigation and debug bindings and stays out of keyboard and mouse selection. [Controls guide](CONTROL-SETUP.md) · [Original and Recommissioned layout checks (public measurements)](measurements/control-setup-layout-20261108.json)

## 2026-11-08 — Unified controls and selectable gamepads

The scrolling controls editor uses the saved Mint flight layout as its reset target and places optional debug actions at the bottom. Original and Recommissioned share the same logical cursor, scrollbar and transaction. Extra mouse buttons, four scroll directions, pad buttons, directional axes and hats can be captured. [Implementation and operation](CONTROL-SETUP.md) · [Build and verification (public measurements)](measurements/control-setup-20261108.json)

## 2026-11-08 — Reverted the HUD and menu bloom experiment

Local commit `6f901f7` restores the renderer and its tests to the traffic/shadow checkpoint `32ebc82`. The experiment reduced GPU time for the HUD, but the pooled 4K flight runs showed lower FPS on High and essentially level FPS on Extreme. The rebuilt executable matched the saved binary and passed all 123 registered tests. [Rollback verification](BLOOM-PERFORMANCE-20261108.md#rollback-verification)

## 2026-11-08 — Bloom filtering around HUD and menu emitters

The trial in commit `588acd7` bounded both filtering passes and additive composition to occupied interface regions. The 4K Mission 4 HUD previously paid to shade a rectangle spanning 93.2% of the display. High and Extreme saved 18.2% and 25.7% of HUD bloom GPU time respectively. Full-size multisample resolves and the original shader remain in use. [Current guide](SELECTIVE-BLOOM.md) · [GPU timing, flight, pixel equivalence and rollback](BLOOM-PERFORMANCE-20261108.md) · [Measurement record (public measurements)](measurements/bloom-performance-20261108.json)

## 2026-11-08 — Full-density traffic, vehicle shadows and measured 4K haze

Commit `fa59d16` reduces repeated work for traffic and city faces in the geometry bridge and OpenGL submission path. Commit `fb3605c` bounds flat shadow work to the caster footprint. Mixed-height receiver lists dominated the first High and Extreme spawn measurements. Commit `778eaf3` removes a masked stencil clear from each of their mesh and blocker batches. The controlled 36-caster fixtures were byte-identical in 16 image configurations. The two shadow implementations also produced identical full 4K RGBA world images in the frozen High and Extreme mission checks. All 123 registered tests passed in 32.40 seconds. On the final 4K Mission 4 flight, High went from 85.7 to 102.0 FPS. The comparison includes each preset, the user's Custom profile and separate whole-frame and GPU haze measurements. [Performance and rollback](TRAFFIC-SHADOW-4K-20261108.md) · [Measurement record (public measurements)](measurements/traffic-shadow-4k-20261108.json)

## 2026-11-07 — Modern controller default, PAL gunship movement and 4K preset measurements

Made the requested right-stick flight controls the default on the Xbox 360 and other mapped SDL pads. Replaced the C055 lateral velocity and its separate visual lean with the recovered PAL response and bank in the gunship transform. The installed release opened the physical pad; standard and reordered virtual mappings and a private Mission 4 flight exercised the actions. Checkpoints are `d3da0a7` for defaults, `231df61` for PAL evidence, `bdda780` for flight integration and `42fd0d2` for the differential oracle. All 123 regression tests passed in 32.65 seconds. The 4K tests retained the player’s Custom settings and recorded a separate Custom run. [Controller verification (reference)](HISTORICAL-REFERENCES.md#ref-521f9b8b3382) · [Strafe mechanics and rollback](WOJ-STRAFE.md) · [4K preset comparison](GRAPHICS-PRESET-PERFORMANCE-20261107.md)

## 2026-11-07 — XFCE Games menu entry

Repaired the hidden application entry, removed the desktop copy and verified a visible native launch. See the [menu repair and recovery instructions](MINT-XFCE-20261107.md#xfce-applications-menu-repair-7-november-2026).

## 2026-11-07 — Weapons of Justice gunship controls

Investigated the PAL disc, booted its button configuration screen and brought its two analog layouts to the native game. The adapter handles separate fire buttons through the PC weapon selector and adds modern controller mappings. The [current guide](NATIVE-CONTROLLER.md), [disc analysis](WEAPONS-OF-JUSTICE-CONTROLS-20261107.md) and [verification record (reference)](HISTORICAL-REFERENCES.md#ref-acf9deebc77f) cover the implementation, tests and rollback.

## 2026-11-07 — Recommissioned restored to the shared Mint SSD

Checkpointed the complete imported working state, rebuilt against the Mint ABI, restored the personal INI and save tree, and adapted private audio, controller tests and headless GPU validation. See the [implementation, recovery and test results](MINT-XFCE-20261107.md) and [machine-readable evidence (reference)](HISTORICAL-REFERENCES.md#ref-2818089b6e7a).

## 2026-11-07 — Stable distance range and precision

Repaired the original city pitch allowance leaking into the visible radius
while dome culling kept the shorter configured range. Switched distance
reconstruction from quantized depth to clip W for opaque, alpha and additive
world surfaces. Preserved current settings, saves and original culling/lighting.
See [implementation and validation](RADIAL-DISTANCE-REPAIR-20261107.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-56b809afc3ae).

## 2026-11-07 — Graphics style refresh after mission return

Repaired graphics style refresh reopening dormant mission archive handles,
causing “TEX resource unavailable” and poisoning later mission loads. The native
texture owner now retains source copies and replaces GPU images without original
archive access. Added overwritten-source, closed-archive and failed-upload
regressions. The user then reported missing weapon-wheel input: restored its
INI bindings and fixed Mouse Setup defaults clearing them. See [the report](GRAPHICS-REFRESH-20261107.md),
[current ownership guide](GRAPHICS-MENU.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-99158da28603).

## 2026-11-07 — Graphics slider, mouse, FOV and panel follow-up

Set the FOV default/maximum to 80/90, added compatible loading of old 91–100
values, preserved relative menu cursor motion and added click-and-drag numeric
sliders. Changed the panel to neutral black at about 50% opacity and removed the
FOV suffix. Haze was compared without changing its renderer, pending the user's
retest. See [the report](GRAPHICS-FIXES-20261107.md),
[current controls](GRAPHICS-MENU.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-0a1e6182be1b).


## 2026-11-07 — Graphics menu layout, original font and pointer refinement

Narrowed the transparent panel to the user's marked bounds, centred values and
slider groups between bounded arrows, and reused the accepted v4 native
interface glyphs. Restored the target cursor, hover feedback and one-click
save/cancel. Removed duplicate headings and footer descriptions. Corrected the
Original background's BGR555 channel interpretation against all 65,536 values
from the original upload loop. The final build passes all 123 regression tests.
See the [refinement record](GRAPHICS-MENU-REFINEMENT-20261107.md),
[current guide](GRAPHICS-MENU.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-d56045226132).


## 2026-11-07 — Expanded graphics menu, original billboards and fixed-size FPS

Implemented the approved scrolling Graphics Setup, semantic schema-2 settings,
quality presets, 4:3-baseline FOV and display Keep/Revert transaction. The user
selected Medium for the installed profile. HUD/menu changes refresh resources
without restarting; gamma/traffic/animation take effect on the next mission.
The final requested adjustments simplify V-Sync to Off/On, remove Racc from the
menu/INI/game and add gameplay-only Display FPS under More. FPS retains a fixed
24-pixel cell height across output resolutions. All 122 regression checks,
48 GPU AA/filter transitions and five FPS pixel cases pass; bounded private
game results and limitations are recorded in the
[implementation report](GRAPHICS-MENU-20261107.md). See the
[current graphics guide](GRAPHICS-MENU.md), [FPS guide](NATIVE-FPS.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-b686066f5a6b).


## 2026-11-07 — Expanded graphics menu review proposal

Prepared a [detailed graphics menu plan](GRAPHICS-MENU-PLAN-20261107.md), an
interactive review mockup using the existing artwork/fonts, and a separate
[proposed INI (reference)](HISTORICAL-REFERENCES.md#ref-09df8d8dc918).
The plan specifies twenty controls, cumulative presets, a larger scrolling
panel, staged saving, resolution recovery, missing renderer behavior and
combination/runtime testing. User decisions select Medium for the eventual
update, a 4:3 horizontal FOV baseline, Original HUD/menu presentation with the
Original preset, HD/Recommissioned for other tiers, six independent personal
preferences, and unchanged Extreme advert selection with a future Racc
follow-up. At that planning checkpoint the new INI was not consumable by the then-current
build. That planning phase changed no game code, live INI, original CFG,
executable or save. Implementation is recorded separately above.
See [review checks and their limits (reference)](HISTORICAL-REFERENCES.md#ref-d57ef537f0d3).

## 2026-11-07 — G-Police: Recommissioned naming

Named the native port **G-Police: Recommissioned** in the rebuilt game window,
launcher messages, installed shortcut, configuration comments and current
documentation. Existing paths, desktop ID, icon, settings values and saves are
preserved. The private silent X11 startup verified the exact title and normal
window-close exit; five focused tests and launcher preflight passed. See
[scope, compatibility and recovery](PROJECT-NAME.md) and
[validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-57fa63899490). Historical
sign-offs and conversation archives retain their recorded identities.

## 2026-11-07 — Player-centred draw distance and matching haze

The user's video showed the distance boundary moving when the view rotated.
The native world pass now computes distance from the player's cached world
position, shares its spherical horizon with haze and removes original per-face
forward-depth darkening. Haze off retains radial distance fading. Settings and
saves are preserved. All 120 regression tests pass, including new GPU angular
invariance and boundary checks at 0/2/4 samples. See the
[implementation, performance method and limits](PLAYER-DISTANCE-20261107.md)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-6161541a2b8d).

## 2026-11-07 — Equivalent-output haze replay optimisation

Retained exact four-float positions instead of full material vertices, removed
replay primitives wholly outside the padded existing haze scissor, and packed
positions/indices into one upload without copying the positions again. The
40%–80% profile, original shader, dither, AA and draw distance are preserved.
All 120 tests pass; frozen/final GPU fixtures match byte-for-byte across 162
frames. Alternating-frame
dense benchmarks show about 2%–3% median pass savings; private Mission 4 total
FPS is essentially unchanged. Separate-upload and shader-shortcut experiments
were not kept. See [implementation, measurements and limits](WORLD-HAZE-20261106.md#equivalent-output-optimisation--2026-11-07)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-617c7e512edf).

## 2026-11-07 — Lower haze to the 40%–80% dome band

Adjusted the shared atmosphere base and transition span so haze begins at 40%
of dome height and reaches maximum density at 80%. The native build and both
focused haze model/source-integration tests pass; gameplay and performance were
not remeasured. See the [height-profile explanation](WORLD-HAZE-20261106.md#lowered-height-profile--2026-11-07)
and [build evidence (reference)](HISTORICAL-REFERENCES.md#ref-263a60e6f8d3).

## 2026-11-07 — Extreme menu return and automatic crash context

Reproduced the reported return-to-menu abort on TEX `graph8`: the native
resource-copy owner had 4,096 occupied entries and one active lease. Reuse now
recycles eligible dependency copies within that existing bound, preserves every
active lease and published texture-descriptor revision, and gives recycled
identities new revisions. Extreme stays enabled. The preserved old implementation
fails the new exhaustion regression; the repair passes sanitizer checks and
all 120 regression tests. The final private Mission 4 exit reaches the campaign
menu without a native failure, with silent audio and owned cleanup verified.

Crash reports now retain timestamped transitions, graphics/mission state,
registration context and exact resource-cache failure details. Synthetic signal,
worker, overflow, long-report and launcher-summary checks pass. The original
Extreme billboard table replaces the sumo family, explaining the absent raccoon;
no artwork or saved option was changed. See the [complete repair and limits](MENU-RETURN-CRASH-20261107.md),
[crash guide](CRASH-REPORTING.md) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-6dca211fef9a).

## 2026-11-07 — Extreme animation and graphics option audit

Corrected the native legacy-memory capability to 16 MiB so Extreme/V_HIGH selects
its authored explosion, scenery and cockpit resources. Lower tiers remain distinct.
The broader audit found gamma-dependent bloom identity loss; exact original gamma
variants now retain the reviewed gains/masks without changing uploaded pixels.
Saved INI/CFG hashes are unchanged. Validation includes the final 120-test suite,
original consumer regressions, real GPU sampler queries, all four presets in
private Mission 4, Extreme in Mission 35, and 55,230 archive/gamma cases. Shared
emitters remain classified across three live gamma levels. This is focused Linux
acceptance, not campaign completion or a performance guarantee. See the
[current guide](GRAPHICS-OPTIONS.md), [bloom implementation](SELECTIVE-BLOOM.md)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-9fdce45d365a).


## Animated Textures option assessment — 2026-11-07

Traced all four original animation-detail choices through CFG, menu capability
limits, mission model substitutions, explosion variants and cockpit resources.
The native capability callback currently reports zero at the legacy memory
field, causing every requested tier to take the Low setup path despite the
saved V_HIGH choice. Source-extracted capability execution and isolated OEM
probes confirm the mismatch and intended selections; no repair or live test
was performed. See [the assessment](ANIMATED-TEXTURES-20261107.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-e99ca9805c6b). Runtime files, settings,
saves and original assets were not changed by this investigation.

## 2026-11-07 — Building-top haze coverage and colour banding

The user's later recording exposed a camera-projected/raw-distance mismatch
and opaque city geometry drawn before haze preparation in the recursive dome
branch. Preparation now begins at `4719AF`; projected fade endpoints match the
actual culling domain. Static sub-code-value dither reduces RGB8 bands without
extra images or passes. Haze height, authored colours, INI range and saved AA
are retained. Material batching respects the haze flag.

All 118 tests pass, including scaled-distance, coverage, dither and migration
regressions. Private Mission 4 pixel tracing confirms previously missed building
coverage; those expensive diagnostics are absent from the final binary. The
saved-2× synthetic composite measures 0.578 ms versus 0.568 ms for the preserved
previous build. The final repeated Mission 4 run is 42–48 FPS versus 44–54 for
the previous build; the earlier final run was slower, so the report retains all
windows and distinguishes shader cost from newly covered geometry. All 13 save
files are unchanged, and an external live bloom-strength edit to 70 is preserved.
See the [current implementation, runtime coverage and limits](WORLD-HAZE-20261106.md#building-tops-and-colour-bands--2026-11-07)
and [third-refinement evidence (reference)](HISTORICAL-REFERENCES.md#ref-3b154deb88ed).

## 2026-11-06 — Haze coverage replay and spanning-polygon culling

The user reported smaller remaining segments and a frame-rate gap to vanilla
following the first haze refinement. Four original face families rejected whole
polygons at their average depth; 35 guarded lifted copies now retain a spanning
face until its nearest vertex reaches the active far boundary. Original fade
arithmetic remains bounded and the user's distance/AA preferences are unchanged.
Opaque haze now replays captured coverage against scene depth with a stencil
mask, removing the multisampled depth-reading shader and its target requirement.

All 118 tests pass, including new sloping-plane, cutout, overlap, checked cull
and source regeneration cases; ASan/UBSan model/cull checks also pass. At
3200×2000 the paired 2× GPU composite falls from 3.86 to 0.54 ms (resolve-inclusive
4.64 to 1.77 ms). The 0× composite costs 0.28 ms more, recorded as a tradeoff.
Private Mission 4 windows are 39–43 FPS versus 40–45 with vanilla in the same
final build/settings. The exact user route and broad campaign remain unverified.
All 14 protected save/settings files are unchanged; owned private processes
were cleaned up. See [implementation and limits](WORLD-HAZE-20261106.md) and
[exact build, checks and timings (reference)](HISTORICAL-REFERENCES.md#ref-531d39ccf73f).

## Traffic density and capacity assessment — 2026-11-06

Verified the saved native profile is High and traced its 120-per-family ambient
budgets together with 400 shared collision slots. Isolated original-code probes
confirm all profile-byte cases, the original construction-loop family asymmetry,
quadratic collision-table storage and an unsafe full-slot constructor store.
The [assessment](TRAFFIC-DENSITY-20261106.md) explains regional reductions and
proposes a bounded 125% experiment only after capacity/exhaustion handling and
private gameplay measurements. [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-c83ccebd8066)
separates stubbed original-code slices from runtime acceptance. No game launch,
runtime implementation, settings or save changes were made.

## Raised haze, draw-distance boundary and GPU cost — 2026-11-06

The user recording exposed low heavy haze, segmented geometry disappearance and
poor frame rate. Raised the layer to 60–90% of each dome's authored height and
matched its finite background to the active camera's configured fade boundary,
including the atmosphere-mode safety gap. Replaced the depth copy with shared
scene attachments, added one-submission MSAA sample shading and conservative
clear-air bounds. See [implementation and limitations](WORLD-HAZE-20261106.md)
and [measurements and validation (reference)](HISTORICAL-REFERENCES.md#ref-7d9f5beb0750).

## World-anchored dome haze and direction correction — 2026-11-06

Replaced the camera gradient with a common active-dome height/distance atmosphere
using original RGB, without editing mission assets. Corrected the initial density
orientation after the user reported it was flipped: air now becomes denser upward.
Preserved the original Haze option, Lensflare independence, guest horizon state,
MSAA edge coverage, transparent-effect ordering and cockpit/UI isolation. See
[the implementation guide](WORLD-HAZE-20261106.md) and [validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-a84f787e9561).

## Global bloom shortcut — 2026-11-06

Moved G out of flight controls into the focused native window event path. Menus, pause screens and playback now share the same session switch, with operating-system repeat suppressed and short taps retained until frame start. Original text input still receives G. See [implementation and recovery](SELECTIVE-BLOOM.md#global-g-toggle--2026-11-06) and [validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-b91426d0a3a2).

## Haze scope correction for dome loading — 2026-11-06

The user clarified that destination domes are unloaded and invisible until entry.
The [revised report](HAZE-MAP-APPROACH-20261106.md) removes cross-gate atmospheric
integration from the current target. Per-dome height fog with active-scene lifecycle
handling is moderate work; explicit local bounds are optional. Earlier cross-gate
examples and the associated regional estimate are superseded. Documentation only;
the loading constraint is user-provided, not a new runtime trace.

## Selective HUD/menu bloom — 2026-11-06

Implemented the requested interface treatment with separate source gains, core-only emission and a fresh post-world mask. Menu cache identity and repeated-frame composition prevent accumulated glow. Explicitly covered the vector HUD text path and native debug-menu text. See [the current guide](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-9eb237dc4007).

## Map-anchored haze study — 2026-11-06

Expanded the report with a side-by-side flight scenario, rendering and authoring
costs, and the distinction between density models, regional bounds and volumetric
lighting. Bounded height fog is the recommended eventual target; clouds and shafts
remain optional proposals. Documentation only; no new runtime claims.

The [completed approach report](HAZE-MAP-APPROACH-20261106.md) confirms stored
red, olive and cyan region RGB values in original Missions 1, 2 and 4, explains
player-region selection, and proposes height-dependent atmosphere followed by
bounded regional volumes. A full map editor is not required. This is source and
asset analysis only; no renderer or settings changed. See [extraction evidence (reference)](HISTORICAL-REFERENCES.md#ref-8d6a0c0d943f).

## Softer bloom spread — 2026-11-06

Widened the compact selective filter by 40% at the user's request, retaining normalized weights, the two-pass budget and the crash repair. Updated the work bounds with the same radius. See [the guide](SELECTIVE-BLOOM.md#softer-wider-spread--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-b03906f1d6fe) for checks and limits.

## Scaled-source normal-play crash — 2026-11-06

Diagnosed the reported SIGABRT from the preserved normal-play crash log. A pre-existing source-containment guard rejected a valid negative texture coordinate. Repaired both scaled callbacks without changing bloom or user settings. The [renderer guide](NATIVE-QUAD-FAMILY.md#signed-scaled-source-crash-repair--2026-11-06) explains the bounds, original-code equivalence, sampler limitation and recovery; [evidence (reference)](HISTORICAL-REFERENCES.md#ref-7b2c434108bc) records the failing regression and subsequent checks.

## Mission 4 traffic concentration investigation — 2026-11-06

Investigated the user's heavier-traffic observation near the first gate. Fresh
Mission 4 extraction and 13,888 isolated map lookups establish relevant road
types, gate positions, region controls and authored actors. Further original-byte
probes verify spawn eligibility, occupied-cell rejection, candidate enumeration,
absolute steering targets and deterministic route scoring. The [report](TRAFFIC-DISTRIBUTION-20261106.md)
separates confirmed mechanisms and synthetic heading frequencies from unmeasured
live traffic. [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-673236b07673) retains
inputs, checks and limitations. Original archives remain hash-identical; no game
launch, runtime code, configuration or save change occurred.

## Map authoring, editor residue and AI visualisation — 2026-11-06

Documented the resource/mission assembly pipeline and separated surviving debug
tools from unproven map-authoring functionality. Extracted Mission 1/2 regions,
gate descriptors, authored placements, explicit points and resource membership;
27,776 isolated original tile lookups establish static terrain/traffic codes.
The [report](MAP-AUTHORING-AND-AI-VISUALISATION-20261106.md) explains a read-only
atlas, traffic decision views, combat/event traces and observation safeguards.
The interactive atlas passes offline data/logic checks; browser preview access
was blocked, so visual acceptance is not claimed. The [evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fde1f5d7445)
records scope and preservation. No game launch, normal build, gameplay source,
configuration or save change was made by this investigation.

## 2026-11-06 — Complete bloom source and plain-light audit

Expanded reviewed selection to 1,758 texture entries and all four dome grids,
including later city windows, vehicle lamps and complete reviewed animation
families. Added model-scoped plain emission through linked/indexed/clipped paths,
following the OEM loader's palette remapping. Corrected the gate that suppressed
dim/tinted emitters. The [current guide](SELECTIVE-BLOOM.md#complete-source-and-draw-path-audit--2026-11-06)
explains source ownership, masks, routing, failure policy and maintenance; the
[audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-7ef2742b6cbf) records final build, source,
GPU and private gameplay checks. Settings, saves and original assets preserved.
Earlier limited coverage reports remain historical. Full campaign playthrough,
other drivers and Windows remain separate acceptance work.


## Expanded traffic and SetMood report — 2026-11-06

Expanded the AI study with [a self-contained report](TRAFFIC-AND-SETMOOD-REPORT-20261106.md)
on traffic ownership, intersection scheduling, variable millisecond intervals,
render-dependent sensing, range/population policy and staged improvements.
Twenty-two original-byte arithmetic cases confirm threshold and timing behaviour.
A fresh SetMood argument census finds only scalar 0/1/2, no explicit NPC target,
and 274 authored records in 33 scripts (242 in 27 campaign missions). Twelve
original-byte dispatch cases never read the scalar and write only frame-local
bookkeeping. Encounter-context associations do not establish its intended purpose
or an NPC mood system. The [evidence (reference)](HISTORICAL-REFERENCES.md#ref-e0113a635dd3)
separates new probes from historical results. No gameplay launch, runtime source,
normal executable, configuration or save change occurred.


## NPC AI probe and improvement assessment — 2026-11-06

Traced original mission orders, group/side targeting, firing gates and ambient
traffic. A fresh archive census covers 51 scripts including all 35 campaign
missions; SetMood has 242 authored campaign occurrences but a no-op command
branch. Isolated original logic passes 28 order and 163 group-selector cases;
nine original-byte spread executions confirm negative offsets on every vector
axis before normalization. Source tracing also links stopped-traffic sensing to
animation-derived heading. The [detailed assessment](NPC-AI-STUDY-20261106.md)
ranks telemetry, simulation-owned heading, optional aim correction and constrained
target/traffic improvements, with compatibility and gameplay acceptance gates.
See [evidence and limits (reference)](HISTORICAL-REFERENCES.md#ref-c2f49503a031). No game launch,
normal build, gameplay source, setting or save change occurred.


## Bloom coverage correction — 2026-11-06

User screenshots established partial window/light coverage and unchanged exhaust. Runtime textures differed from archived art by the lowest RGB6 step, breaking exact fingerprints. Canonicalized only decoded RGB 0/4 for identity, preserved alpha/other colour data, and added six reviewed high-rise masks. The old matcher fails the new tracer regression; all 115 CTests and GPU checks pass. Private external-view off/on confirms a visible result. See [cause, implementation and limits](SELECTIVE-BLOOM.md#coverage-correction-from-user-comparisons--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-112cc815df0f).


## Bloom keyboard toggle — 2026-11-05

Added G, checked unassigned in the current saved keyboard/INI/strafe mappings, as a release-gated session toggle. Startup enablement is independent of strength, so startup-off can toggle on at the selected 0–100 intensity. Holding, menu and focus transitions cannot retrigger it. See [guide](SELECTIVE-BLOOM.md#g-toggle--2026-11-05) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-20716eb0bd19).


## Selective bloom implementation and comparison — 2026-11-05

Implemented selected-image emission with masked windows/lamps, ordered world
visibility and a compact halo before cockpit/HUD. The broad prototype and compact
version were compared with no bloom on one captured world frame; compact replay
matches the live capture exactly. The final compact pass limits work to source
bounds. Defaults are Enabled=true / Strength=35. All 114 CTests and focused GPU
cases passed; private Mission 2 evidence remains bounded. See the
[complete guide and recovery](SELECTIVE-BLOOM.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-9049ad25eb99). The assessment below records
the earlier documentation-only checkpoint.

## Untextured facade shadow occlusion — 2026-11-05

Routed all six untextured polygon adapters through the established projected
world-material path. Opaque faces now write depth and enter shadow collection;
blended faces retain non-writing depth tests, with cockpit/menu policy preserved.
Bound-owner and GPU regressions fail with the old adapter and pass with the fix;
the ordinary suite passes 114/114. See [implementation and recovery](NATIVE-POLYGON-VARIANTS.md#world-depth-and-shadow-occlusion--2026-11-05)
and [Mission 4 evidence (reference)](HISTORICAL-REFERENCES.md#ref-8570fc77f60b).

## Selective world bloom assessment — 2026-11-05

Assessed a separate emission attachment for original luminous effects, lights,
billboards and masked building windows, followed by a restrained blur before
cockpit/HUD rendering. The [assessment](SELECTIVE-BLOOM-ASSESSMENT-20261105.md)
records inspected source, proposed selection/visibility rules, memory cost,
shadow/smoke interactions and validation requirements. Window/light coverage
still requires an asset audit. Documentation only: no implementation, build,
gameplay launch or configuration change.

## Stencil shadows before effects — 2026-11-05

Deferred blended world packets until the complete stencil pass, preserving their
relative order and solid depth testing. Original effect assets and simulation
remain active. Added dispatcher and GPU order/occlusion/lifetime regressions.
All 114 CTests and six hard/soft GPU cases passed. Private Mission 2 firing and
F4 off/on checks completed with owned cleanup; normal saves and INI hashes are
unchanged. The exact supplied explosion view remains unverified.
See [implementation, limits and rollback](SHADOWS.md#shadows-before-world-effects--2026-11-05)
and [test/build evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f08bac6993f).

## Chunkier HUD digits and adjustable phosphors — 2026-11-05

Added fuller segmented numerals with a tighter halo and independent startup
controls: Remastered=true and PhosphorIntensity=75. Intensity0 retains exact
clean remastered artwork/layout;100 strengthens glow and emitted light. Legacy
Phosphor files remain compatible with explicit new-key precedence. GPHUD004
holds clean/phosphor planes and compacts to one plane after startup blending.
Cockpit, excluded symbols and unrelated settings are preserved. See [design,
controls, tests and recovery](HUD-PHOSPHOR.md#digit-weight-and-independent-intensity--2026-11-05)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-5413066c1450).


## Weapon-effects work cancelled and reverted — 2026-11-05

Restored the exact pre-task executable and live INI at the user's request.
Removed replacement emitters, engine/renderer integration, the G shortcut and
Effects settings while preserving unrelated work. Source restoration hashes,
all 11 normal saves and baseline assets verified; build metadata regenerated.
No new build or gameplay launch followed cancellation. See
[rollback verification](WEAPON-EFFECTS-REVERT-20261105.md) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-c4231b5908d8).

## HUD text artifacts and health centring — 2026-11-05

Corrected shared-atlas phosphor bleed with independently rendered, padded cells
from the exact reviewed glyphs. GPHUD003 carries source/export rectangles and
measured unfiltered core bounds; the renderer centres health numbers using
visible strokes. Preserved warning placement, cockpit, all 47 gauge pixel
payloads, original sources and settings. Real-font GPU tests, eight focused
CTests and private Mission 2 pause/resume pass. Independent source and capture
review found no actionable issue. See [implementation and recovery](HUD-PHOSPHOR.md#text-isolation-and-visible-health-centring--2026-11-05)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-98081c0d9997).


## Marked HUD layout — 2026-11-05

Applied the user's annotated placement request: radar body and contacts at 80%,
heading arrows translated independently with original size retained, shield
digits at 85% centred on their ring, and 4%-of-height corner margins for the
shield, altitude and weapon displays. The existing Phosphor switch owns the
layout. Cockpit, outer arcs, crosshair, target symbols, pack and INI are preserved.

Five audited original HUD groups supply copied draw packets to a bounded layout
pass; transformed copies replay in order with their materials and individual
phosphor scope. No game state or original source coordinates are changed.
Four focused CTests, both private GPU fixtures and integration idempotence /
unknown-boundary refusal passed. Final private Mission 2 at 3200×2000 confirms
the marked layout and crosshair through pause/resume, with owned cleanup.
An independent subagent review found that the low-shield CRITICAL warning
shared the digit atlas and would be incorrectly included in number centring.
Both original numeric calls now have explicit scopes. A same-atlas warning
fixture verifies that digits centre independently while warning size and
vertical placement are preserved, with horizontal clipping prevented. The
subagent reviewed the correction and found no further actionable issue.
The first fixture's invalid atlas and first candidate's shared marker alignment
are retained as diagnostic history. Alternate craft, weapon sets, resolutions,
Windows and performance remain unverified. See [layout implementation and
recovery](HUD-PHOSPHOR.md#marked-layout-changes--2026-11-05) and
[exact-build evidence (reference)](HISTORICAL-REFERENCES.md#ref-a55aef1626fc).


## Original effects and replacement feasibility — 2026-11-05

Completed a static OEM asset/source investigation for a faithful real-time effects
upgrade. The bounded inventory includes 282 candidate SHPs and 281 decoded TEXs,
with 277 parsed shapes, palette/bitmap sharing, reference sequences, source
hashes and an original-art contact sheet. Traced the descriptor-driven visual
constructor, scheduled lifetime/callback handling, fragment emission and native
renderer integration precedents. No game launch, rebuild, settings/save change
or effect replacement was performed. Five physical missile/bomb shapes remain
outside the mesh parser; exact weapon/emitter mapping and live appearance/timing
remain future prototype checks.

See [the assessment](EFFECTS-STUDY-20261105.md) for per-family techniques,
style criteria, depth/transparency/replay constraints, staged effort estimates
and [local evidence (reference)](HISTORICAL-REFERENCES.md#ref-8302fbea75ab).
The earlier smoke/AA work is correctly distinguished as a performance
optimization preserving appearance, not a previous smoke-quality upgrade.

## Crosshair restored with phosphor enabled — 2026-11-05

The initial phosphor rectangle conversion discarded the original crosshair's
thin irregular polygons. Added a four-edge rectangle eligibility check;
unsupported quads retain their original geometry and blend state. Their strokes
use the original appearance while the texture pack, eligible phosphor shapes,
transparent radar and INI switch remain active. Cockpit, pack and settings are
unchanged.

Three focused CTests and both private GPU fixtures passed. The added regression
compares complete enabled/disabled images for vertical, reversed and skewed
thick lines, with 80 lit pixels. Private Mission 2 flight at 3200×2000 shows the
crosshair before and after pause/resume; private audio and child cleanup passed.
Alternate reticles/craft, all missions and Windows remain untested. See the
[correction and ownership](HUD-PHOSPHOR.md#crosshair-correction--2026-11-05) and
[build-specific evidence (reference)](HISTORICAL-REFERENCES.md#ref-456a647935d9).


## Phosphor HUD installation and radar transparency — 2026-11-04

Installed the 49 reviewed HUD textures, including smoothed aradar02, plus local
phosphor rendering for the original reticle and weapon bar. Exact original
resource identities select the replacements; cockpit assets and geometry,
menu fonts and the four excluded target symbols retain their previous paths.
Added `[HUD] Phosphor = true` to the schema, template and normal INI; setting
it to `false` and restarting restores the previous HUD and configured vector
text. All prior INI values are preserved.

The first full texture candidate incorrectly used ordinary alpha for additive
radar draws, obscuring the world. Following the user's screenshot, restored
additive destination blending with fractional source coverage and preserved
the original mode's ignored vertex-alpha behavior. A GPU regression verifies
that background RGB (20,30,40) survives and receives the 110 green core.

Eight focused CTests and two private GPU fixtures passed. The final installed
build reached Mission 2 at 3200×2000 and retained transparent radar rendering
through time-stop, pause and resume. A separate preceding-build flight verified
the disabled INI path. Owned processes and private audio were cleaned up;
original archive and protected cockpit/menu-font hashes match. These are
bounded Linux results, without campaign-wide, Windows or performance claims.
See [implementation, settings and recovery](HUD-PHOSPHOR.md) and
[build-specific evidence (reference)](HISTORICAL-REFERENCES.md#ref-c1b47a373532).

## Audio rollback and briefing rotation — 2026-11-04

Removed the requested 44,100 Hz effects extension after the user reported
high-pitched sound and then requested rollback. Two original sound-start
paths had been missed by its normalization; the earlier fixture did not cover
them. Restored all fifteen original seams and 22,050 Hz maximum/default in
Sound Setup, templates and the current profile. Music already used 44,100 Hz
stereo and remains independent. Historical results are retained and marked
superseded; see [current audio behaviour](AUDIO-SETTINGS.md).

Fresh-launch Mission 1 briefing at actual 22,050 Hz matches original waveform
excerpts at 3/10/20/40/55 seconds with a constant capture offset, completes its
59.33-second source duration, then reaches flight and cannon firing. The user's
reported residual fast audio at 22,050 is not reproduced after restart;
a pending menu choice leaving the former mixer at 44,100 is a plausible cause,
not verified history of their session.

The separate briefing model callback still added a fixed angle per frame.
It now shares the loadout elapsed-time algorithm with its own clock state;
private measurements are about 58.6 degrees/second with the briefing overlay
showing 354 fps. All 113 CTests, focused sanitizers, integration idempotence
and unknown-seam refusal pass. See [rotation ownership and limits](LOADOUT-SPIN.md)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-8ed2a876dc77). Normal settings
other than the requested rate and original media are preserved. This is a
bounded private Mission 1 result; Windows and other briefings remain untested.


## 2026-11-04 — Reconstructed native menu fonts

Integrated the reviewed metallic v3 and interface v2 lettering through bounded exact-identity texture replacements. Preserved original menu geometry and colour behaviour, and replaced the old paired word shadows with the v3 glyph shadows. See [implementation and rebuild guide](FONT-RECONSTRUCTIONS.md) and [validation record (reference)](HISTORICAL-REFERENCES.md#ref-ae7935dd393c).


## 44,100 Hz audio default — 2026-11-03

Sound Setup now cycles 11,025 / 22,050 / 44,100 Hz. The new default is active
in the shipped settings and local play profile. The extended original CFG
codec preserves the selection; mixer pitch normalization retains source timing
and the original 11/22 kHz sample data. Auditing original files found 776 mono
effect/speech payloads and ten 44,100 Hz stereo music tracks; originals remain
unchanged. See [audio settings and source formats](AUDIO-SETTINGS.md).

All 113 CTests pass, including original-code sample loading, 8,072 pitch cases,
CFG round trips and integration guards; the focused sanitizer run also passes.
Private silent tests verify the menu, saving/reloading, Mission 1 flight and
weapon firing at 44,100 Hz stereo, and a separate normal window close exiting
0. This is bounded runtime evidence, not full-campaign or Windows acceptance.
See [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-a47e6b09f382). Rollback copies
and the one-field profile migration record are under
`local/audio-rate-20261103/`.

## Height-locked submenu framing — 2026-11-03

The submenu's close view now scales only with output height, so changing aspect
ratio never changes its vertical coverage or the equal bezel above and below.
Screens narrower than the 4:3 opening crop equal amounts at the sides. The
main-menu and FMV anchors keep their existing framing rules. The pure test
passed 108,369 checks over thirteen shapes and ten simulated refresh rates;
four focused CTests passed. A private 1200×1600/60 Hz Sound Setup capture
confirms the vertical framing and side crop with complete owned cleanup. See the
[current geometry and limits](CRT-PRESENTATION.md#height-consistency-across-screen-shapes--2026-11-03)
and [validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-a91f25983cca).

## Load Mission and Training submenu zoom — 2026-11-03

A private check found that Load Mission and Training retained the main-menu
background and descriptor, so the first submenu classifier left them at the
wide view. Both set the original active-panel pointer when opened. The
classifier now requires that pointer to be clear for the wide main menu.
Private 3200×2000 captures confirm both pages zoom to the centred close view
and Cancel restores the wide view. The three focused renderer tests pass.
The existing CRT INI switch and live settings are unchanged. See the
[updated presentation guide](CRT-PRESENTATION.md#submenu-framing-update--2026-11-03)
and [run evidence (reference)](HISTORICAL-REFERENCES.md#ref-e80a156ffb0b).

## Symmetrical submenu camera zoom — 2026-11-03

Options and other pre-game pages now zoom from the main menu's full-monitor
view to a centred close view with equal bezel above and below the glass.
Nested pages retain that distance; returning to the main menu pulls back.
Camera movement and environment fading are independent, keeping reflections
and room light visible throughout menu navigation while preserving standalone
FMV fades. The FPS overlay remains at the outer top-right. The existing master
CRT switch, live INI and ordinary saves are preserved.

All 112 native CTests and the eleven-resolution GPU matrix pass. Private
3200×2000/120 Hz captures verify Options, Sound Setup and return to main;
1920×1080/60 Hz captures verify Mission 2 briefing/loadout and gameplay bypass.
Timing and symmetric framing are also checked at ten simulated refresh rates.
Physical panel appearance and full campaign coverage remain outside these checks.
See the [current guide](CRT-PRESENTATION.md#submenu-framing-update--2026-11-03)
and [build/test evidence (reference)](HISTORICAL-REFERENCES.md#ref-a9b63218f94b).

## Combat polygon correction — 2026-11-03

The linked textured decoder now follows the original endpoint and texture-coordinate
selection for disconnected or repeated edge endpoints, addressing the reported
Mission 4 first-shot polygon rejection. Memory, cycle and capacity guards remain.
See the [implementation and validation](NATIVE-TEXTURED-VARIANTS.md#combat-edge-stream-correction--2026-11-03)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fb1b92fd497), including the exact-encounter
reproduction limit. Haze and Lensflare remain enabled.

This is a chronological ledger. Start with the [documentation index](README.md), [current baseline](NATIVE-BASELINE.md) and the relevant current feature guide. The [documentation policy](DOCUMENTATION.md) requires readable implementation explanations alongside this dated history. Old plans, test counts and settings below remain historical evidence.

## Raccoon billboard rotation synchronization — 2026-11-03

The supplied video exposed abrupt changes caused by the independent six-second
picture timer. The renderer now changes the next picture only when all eight
original strips have settled on the emblem face, then holds it through the
complete next sumo-face appearance. Both the base sumo texture and its ATX
frames qualify; the actual Mission 4 gate billboard uses the base texture.
`[Billboards] Racc=0|1` and the live INI are unchanged. All 112 CTests pass.
Private Mission 4 frame sequences show alternating complete appearances and
an eight-second time-stop/resume check, with owned cleanup complete. These
sampled captures do not establish all-mission or Windows acceptance.

See the [current implementation guide](RACCOON-BILLBOARD.md) and
[build, test and runtime evidence (reference)](HISTORICAL-REFERENCES.md#ref-c602b4a0f66f).

## CRT monitor menus and whole-screen FPS — 2026-11-03

The normal native launch path now uses the supplied monitor/room as a frontend
environment. High-resolution artwork receives a mild curved, 480-line SDR
CRT treatment with brightness-dependent beams, resolution-aware phosphor detail,
neutral lamp reflections and content-coloured bezel light. Height fixes the
room scale; aspect ratio determines horizontal cropping, with black beyond
the source's faded outer edges. Movies use a standalone height-fitted 4:3 CRT
view and time-based zooms. Loading follows the preceding presentation, and
gameplay/pause bypass all CRT effects. The existing FPS counter is also drawn
at the top-right of the complete screen in menus, after composition. Idle
retained menus can show 1–2 FPS; that is actual presentation rate, not rendering
capacity. An active 3200×2000 menu capture shows 202.4 FPS with VSync off.

The [implementation guide](CRT-PRESENTATION.md) explains research choices,
optics, geometry, mode transitions, original relative-input ownership, cache
invalidation, GL lifetime, performance and recovery. The
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-bb3336e1f2f7) identifies the installed binary
`951028e114e34f7847970f3955d5099109501869b5482a61a3b8cddb0975145e`,
preserved asset hashes, private runs and limitations. The whole presentation
can be disabled with `[CRT] Enabled=false` and a restart. The live INI gained
only that section and a comment; its preceding bytes and ordinary saves are
unchanged. Baseline binary, INI, source and HLE files are retained under
`local/crt-monitor-20261103/baseline/`.

Validation includes 106/106 full-suite CTests and the new asset identity CTest
separately, 90,999 state/geometry checks with ASan/UBSan, exact framework patch
replay, and eleven Intel GPU resolutions from 640×480 to 4K/ultrawide. The GPU
fixture checks real presentation of unchanged-source camera motion, settled
reuse, neutral black/reflections, coloured spill, FPS location and exact
gameplay/disabled pixels. Its complete simple-frame timing at 3200×2000 was
3.939 ms, not incremental CRT overhead or a game FPS claim.

Private 60/120/144 Hz sessions show main/options menus, briefing, rotating
loadout, later FMV, flight, pause/resume, return to menus and the INI-off path.
The successful mouse selection uses sustained original relative movement;
absolute test warps and one-shot activity were not valid selection evidence.
The 162-second natural launch run completed INTA and continued into INTH, so
natural completion of every startup video is not claimed. All final owned
native/audio processes were cleaned up. Direct movie-to-loading retention is
state/GPU-tested, while full campaign transitions, physical panel appearance,
normal Quit Game acceptance on this build, other GPUs and Windows remain
unverified. Earlier failed/tentative tests remain recorded separately.

## Offscreen orientation and hard-shadow default — 2026-11-03

The original animation runner skipped invisible vehicles even though the native
shadow collector refreshed their transforms. Three animation/expiry reads now
allow catalogued live shadow vehicles within the selected draw distance to keep
animating. The helper resolves the original spatial component to its drawable
model, then applies source, owner and current-position checks. It leaves real
visibility and mesh culling unchanged, and uses the original animation tick.
Demo recording captures the effective decision at existing IDs 51–53; replay
uses that recorded bit independently of its spectator view. The
[current guide](SHADOWS.md) and [dated report](SHADOW-ORIENTATION-20261103.md)
explain the cause, component relationship, conservative range, traffic/replay
semantics, intermediate findings and remaining boundaries.

Hard edges (`SoftnessPixels=0`) are now the parser/template default; the live INI
already selected zero and remains byte-identical. Positive widths 1–512 remain
experimental/debug only, with opacity 179 unchanged. The final build passes
104 CTests and live configuration validation. A private 105-second session shows
changing matrices at invisible animation queries, renders hard offscreen aircraft
shadows, and records/replays a 35.001-second clip to its end without a mismatch.
All owned native/audio processes and private runtimes were removed. Normal save
and INI hashes are unchanged. No rendering-cost test was run. The
[evidence record (reference)](HISTORICAL-REFERENCES.md#ref-b8b553616d9e) preserves identities,
logs, sampled-pose limits and the earlier unsuccessful diagnostic candidates;
full campaign, Windows and final user visual acceptance remain open.

## Custom GPU shadow widths — 2026-11-03

`[Shadows] SoftnessPixels` now accepts any integer 0–512: 0 selects hard edges,
6 retains the prior soft appearance, and the live file selects 12 for the first
trial. Other positive widths use full-resolution separable GPU Gaussian filtering
with an R16F intermediate. Original coverage/depth/owner rules, opacity 179,
straight-down projection, draw distance and F4 remain intact. The
[current guide](SHADOWS.md) explains configuration, data flow, precision, storage
and limits; the [dated report](SHADOW-WIDTHS-20261103.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-dc940b183c65) preserve validation details.

The build, 104 CTests and 30 GPU correctness cases pass, covering requested widths,
custom odd values, zero and the 512 boundary at 0/2/4 samples. Private gameplay
loads width 12 and shows F4 off/on. The private compositor again aborted during
owned termination after captures; its native child and private audio processes
were removed. The initial candidate's missing-artwork startup failure is retained
alongside the corrected private packaging. User settings other than the new key
and normal save hashes were preserved. Rendering-cost checks were explicitly
excluded, so no benchmark or performance comparison was run. Visual acceptance,
all gameplay overlaps, live resize and Windows remain unverified.

## Shadow performance interpretation — 2026-11-03

The user reported improved performance after the six-pixel feather revision.
Reviewing existing benchmark records found small mixed changes against the
three-pixel checkpoint, with variation also present in the hard control. This
does not establish a speedup caused by widening the filter. The final hard/soft
comparison still measures additional work for feathering. The
[dated shadow report](SHADOW-FEATHER-20261103.md#interpreting-the-reported-performance-improvement)
records the comparison and separates earlier GPU rewrite savings from possible
scene, presentation and system-load effects. This was a source/evidence review;
no code, settings or runtime tests changed.

## GPU edge feather and 70% opacity — 2026-11-03

The native GPU shadow path now softens only a six-pixel band at the outline,
using a reusable full-resolution coverage mask and a GPU filter. Flat coverage
writes the mask in its existing draw; volumes copy their completed stencil union.
Final exact receiver depth and stencil still prevent outward spill. The shared
opacity is now 179/255 (approximately 70%) in the live file, template and parser,
covering hard, feathered and retained CPU modes. Other user settings and saves
are preserved. F4 remains the session toggle; `GP_SHADOW_FEATHER=0` is the hard
GPU diagnostic. Independent resolution/width settings are not exposed.

The final build passes 104 CTests and all hard/soft GPU fixtures at 0/2/4 samples.
Private 3200×2000/MSAA2 captures verify F4 off/on and rendering. Final owned cleanup
returned compositor exit 0 with the native child and private audio runtime removed.
An intermediate three-pixel candidate's compositor teardown fault remains in the
report as history; the successful final run does not establish its cause. Bounded
36-vehicle timing adds 1.626 ms on flat roads and 2.602 ms on moving/sloped scenes;
CPU submission increases about 0.12–0.28 ms, including driver calls. These are not whole-game FPS claims.
See the [current guide](SHADOWS.md), [implementation and measurements](SHADOW-FEATHER-20261103.md)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-505856a3e350). Earlier two-pixel,
opacity-250 candidates remain preserved as development history.

## Active baseline — 2026-11-02

The user selected this native Linux port as the sole development baseline and
retired further work on the former Wine/DLL mod. Preserve the old installation,
experiments and supplied media as read-only provenance. Do not resume wrapper
or DLL development as part of native work. Original assets now have their own
verified 39-file copy in `local/oem-v1.19.2-game-data/`; the normal local asset
view no longer points into the retired mod. The existing G-Police Recomp shortcut
continues to use `build/gpolice-native`, `build/GPoliceNative.ini` and the native
campaign saves. No old-mod files were changed or removed.

Start with [NATIVE-BASELINE.md](NATIVE-BASELINE.md) for current feature status and
[STAGE-STATUS.md](STAGE-STATUS.md) for acceptance scope. The entries below retain
their original dates, hashes and test counts; later entries supersede historical
plans. Stage 3 sign-off is a dated milestone, not evidence that subsequently
reported renderer defects were already fixed. Full campaign progression remains
user testing; Windows implementation/testing and installers remain deferred.

## Historical development record begun 2026-11-01

## N001: preserved input, isolated repository, actual tools

Selected original OEM v1.19.2, not the modified normal installation. PE32 i386,
Watcom-style AUTO/DGROUP sections, entry VA 0x4beb4c, base 0x400000, image size
0x445000. Ghidra 12.1.4 via REA reports 1956 procedures and 1449 defined strings;
this is discovered coverage, not a complete code census. Entry pseudocode has
implicit ECX register inputs and stack tracking warnings. Retain machine-state
lifting rather than treating pseudocode signatures as trustworthy C interfaces.

Host: Ubuntu 26.04.1, x86-64, GNOME Wayland/Xwayland, GCC 15.2, CMake 4.2.3.
Exact tool input and upstream revision are in `evidence/`. SDL headers and Python
modules were downloaded only into this isolated directory; no system install.

Previous restoration ledger C058/C060 documents successful private mission runs;
these are historical reference evidence, not a fresh baseline or native success.
Private launches must retain verified hardware-free audio routing. Native SDL
dummy audio checks may test CPU/API paths but cannot certify audible output.

## Acceptance

Stages 1 and 2 are complete on the tested Linux host. The source-clean build
passed and the repaired native executable completed Mission 1 on the visible
X11/Xwayland desktop through ordinary controls. The user confirmed no crash and
saved the result; a private copy reloads into the Mission 2 briefing. Read-only
state observations independently verify the primary objective chain and mission
accomplishment. See N016–N018, TESTING.md and STAGE-STATUS.md. Earlier numbered
entries retain historical failures and the acceptance boundaries at that time.
Full-campaign, Windows and audiovisual equivalence remain Stage 3 work.

## Initial experiments

- Fresh pcrecomp clone; revision pinned in evidence/pcrecomp-commit.txt.
- PE inventory in evidence/pe-headers-imports.txt and pe-analysis.json.
- Full default translator running; logs and discovered function catalog retained.
- Framework research: pcrecomp preferred; recomp-kit credible secondary candidate.
  PSX G-Police project targets MIPS and disc/BIOS runtime, not this PC binary.
  McSema archived, IDA-dependent; uwin experimental; retrowin32 emulator, not AOT.
- Known unvalidated risks: x87 uses double registers; original Direct3D execute
  interfaces differ from runtime D3D3; Watcom register ABI, indirect dispatch and
  function boundaries require actual runtime and differential tests.

## N002: full translation and native Linux link

Pinned pcrecomp revision: ef3f0da6e08a8eb7a3f869273f3df071ca8d7373.
Default whole-image recovery emitted 8737 candidate functions/entry labels in
175 C translation units, approximately 162 seconds for translation. This is not
8737 confirmed original source functions; candidate recovery includes overlapping
and likely spurious boundaries. Ghidra found 1956 procedures independently.

The generated image links with the Linux win32hle runtime as an x86-64 ELF
(`build/gpolice-native`, Debug approximately 182 MiB). Initial interrupted builds
were resumed; final compilation succeeds. The framework host selftest passes.
This validates the host/compile path, not the game's original behaviour.

41 emitted UNIMPLEMENTED instruction sites now abort explicitly if reached.
Some far calls/IRET/CLI sites are likely misidentified data; original Watcom int 6
paths may be meaningful. Do not delete them or silently return success. The
strictification script is idempotent and preserves the inventory. Validate actual
reachable unsupported addresses against disassembly before rewriting.

Preparation hash-gates the unmodified OEM executable. Watcom sections have zero
VirtualSize but nonzero raw data. Upstream PE loader uses min(raw, virtual) and
would discard them; the separate preparer retains the complete raw sections.
`GPNAT001` stores image state and named import records. It contains original
instruction bytes mixed with constants/tables, retained as non-executable data;
this is not a code-free asset extraction. The host executes generated C dispatch,
not these bytes, and does not need Wine, Proton or the original EXE file at runtime. The snapshot and generated C are proprietary local outputs; never publish.

Snapshot: 4479812 bytes; SHA256
049b8c33c1d61c6485c13fc02e23ba3dab6572c69f589b80d820efd95d02a845.
Raw snapshot loader validates structural bounds; scripts/run.py additionally
validates the complete expected snapshot hash. Only this OEM build is supported.

## N003: measured CPU correctness limits

`tests/original_cpu_differential.py` lifts bounded, exact original instruction
blocks and compares the C execution with Unicorn x86 under controlled inputs.
59 cases cover member access, integer multiply/carry, render fixed-point math,
volume arithmetic, input comparisons and Watcom x87 routines. Upstream: 56 pass,
3 fail. FNINIT was emitted as a comment and did not reset the control word.
`patches/pcrecomp-fninit.patch` resets the available model state; regenerated tests
pass 58/59. The unresolved original CRT TBYTE multiply at 0x4e575d loses the low
mantissa bit of (1 + 2^-63) at CW 0x037f because the runtime stores double.
Original code at 0x4e570c sets extended precision. This is an actual numerical
mismatch; its effect on gameplay has not yet been measured. Full x87 status,
exceptions, rounding and per-instruction precision remain unaudited.

The oracle is an emulator, not real x87 hardware. Controlled sub-block agreement
does not prove caller ABI, recovery boundaries or a complete function/game.
The test now returns nonzero for mismatches; the one failure is an explicit known
failure, not a passing suite. Raw byte-derived results remain local in
`evidence/cpu*`; `cpu-fninit-summary.txt` records aggregate results.

## N004: original startup executing through host replacements

The host maps C: to a private save directory and D: to existing game assets, with
read-through asset/write-to-save overlay. It seeds the original registry paths.
Manual code is separate in src/; no original executable instructions were patched.
The startup dialog hook posts the actual Play-button command (control 102) only
under GP_AUTOPLAY. It does not assign game success flags.

Implemented and exercised by original startup:
- Win95 version identity, avoiding unimplemented NT-only CRT branches.
- UTF-16 command-line string still requested by the CRT.
- Fixed-count Windows-1252 CharUpperBuffA, including embedded NUL bytes.
- Process-local screensaver query/set, without changing the desktop.
- Registry value enumeration with name/data buffer bounds and real stored values.
  `registry-test` checks values, short buffers, size query, exhaustion and errors.
- Local CD-audio MCI adapter and volume control using existing extracted WAV
  aliases. It supports the observed MSF/TMSF status, ranges, playback/pause/stop
  and notifications. Exact source-disc INDEX01 positions are needed by the
  original disc validator; WAV lengths alone differ at a one-frame gap.

The ten aliases are MENU, NUMISUC, NUFAIL, SPACE, M1PAT, FIGHT, M1COM, WARPAT,
STEALTH and STELTH2 (.DA WAV files). The read-only OEM CUE TOC is recorded in
`evidence/disc-toc.json`. Native run 010 onwards passes the original CD validation
without skipping its code. Runtime audio fidelity, notifications and complete
cross-track operation remain unverified; SDL dummy is only an API-path test.

Failures and fixes in retained native-run logs:
001 import diagnostic string lifetime; 002 missing GetModuleFileNameW; 003 missing
GetCommandLineW; 004 missing CharUpperBuffA; 005 missing pump hook caused premature
startup return; 006 missing mciSendCommandA; 007 wrong MCI type flag; 008 missing
MSF handling; 009 incorrect disc TOC; 010 missing SystemParametersInfoA; 011 missing
RegEnumValueA. Runs 007/008 retry-loop logs are compressed. MessageBoxA now stops
with an explicit fatal diagnostic instead of automatically retrying a prompt.

Run 012 (exit SIGABRT, -6) gets through registry config, window class creation,
DirectDrawCreate and IDirectDraw2 cooperative-level setup. It then stops at missing
DirectInputCreateA, called through original thunk 0x4f7c32 from 0x4829c3.
That is the current furthest startup checkpoint. Remaining imports at load include
joySetCapture/joyReleaseCapture and unvisited Unicode CRT calls. Do not implement
missing functions as success-return stubs.

Original startup control logic constructs resource 101. A private Xvfb/X11 test
successfully opens SDL's software renderer, but the captured window is black;
this is NOT a displayed startup dialog or original graphical menu pass. Inspect
HLE dialog/GDI painting and presentation, then repeat capture. No native Wayland
or user-session visual test has passed. No native mission has loaded.

## N005: fresh existing-restoration baseline

A fully separate copied Wine prefix runs C058/bundle035, with the known preserved
OEM-derived restoration, original assets and existing mod menus/graphics. This is
a baseline of the user's current installation, NOT the pristine OEM binary and
NOT the native executable. All inputs route to the exact private prefix/display.

The completed retry reached main menu, briefing/loadout, Mission 1 at 3200x2000,
changed player position and angles under mouse/W input, paused and resumed,
returned to the main menu and exited with launcher status 0. The retained flight
capture visibly renders the environment/HUD. A dedicated hardware-free PipeWire
server with WirePlumber policy had only silent-test; captured PCM has 98304 samples,
97762 nonzero, peak 8050. This proves produced samples, not subjective fidelity.
Owned game and private audio socket are gone after cleanup. Normal EXE, GPMOD,
ddraw, INI, CFG and renderer-config hashes are unchanged. Details are in
`evidence/baseline-summary.json` and `normal-preservation-result.json`; raw images,
PCM, process route and observer records stay private under evidence/baseline-retry.
Earlier baseline attempts were interrupted/incomplete and are not acceptance.
No full mission-objective or campaign completion test was performed.

## N006: alternative frameworks and portability

recomp-kit was fetched at 487b94ac17bc10c4796dc4bce8d16ddbdeb7ec1d. Strict whole-image
translation from entry alone rejects 289 literal targets absent from entrypoints.
A second attempt seeded 1812 nonexternal Ghidra procedures; its retained log has
many unadopted-entry warnings and no confirmed complete build (interrupted).
Five original small integer/x87 leaves translate with no reported unmodelled
instructions, but were not execution-differential-tested. Its runtime contains
an interpreter fallback and success-like missing-import defaults that must be
removed/disabled before it qualifies for this task's strict native path. It also
uses double for x87 storage. It is a credible recovery comparison, not an accepted
replacement. Alternative native-test wrapper also encountered missing Ninja;
no passing alternative full runtime test is claimed.

PSX G-Police recompilation targets MIPS/PS1 BIOS/disc behaviour and SLUS-00544,
not this PE32/Watcom PC engine. Use its findings only when a shared asset or game
algorithm is independently demonstrated. A source generator existing does not
establish their full gameplay acceptance. McSema is archived and IDA-dependent;
uwin is experimental; retrowin32 is an emulator; ReXGlue targets Xbox 360 PowerPC;
LLBT's published ARM work is not a drop-in PE32/DirectX host.

Primary references used:
- https://github.com/sp00nznet/pcrecomp
- https://github.com/veritr1x/recomp-kit
- https://github.com/alexbeavs-ps1-ports/g-police-recomp
- https://github.com/NationalSecurityAgency/ghidra
- https://github.com/lifting-bits/mcsema

Current host/build relies on Linux/POSIX, pthreads, Linux SDL shared-object names,
and an x86-64 local SDK include path. These are actual current build limitations,
not a completed cross-platform layer. Separate Windows CMake/library discovery,
address-space allocation and filesystem implementation will be needed. Core guest
state uses fixed-width types and SDL is a suitable shared host boundary. Do not
assume C long double has the same precision on Windows; test or provide a portable
extended-precision implementation. See LANGUAGE.md for the Rust recommendation.

## Historical resume plan at N006 (superseded by README, TESTING and N011)

1. Start with README, this ledger, native-run-012.log and LANGUAGE.md. Rebuild with
   both local pcrecomp patches, and retain the known failing x87 case.
2. Inspect original input setup 0x4829c3 and polling 0x4837f4. Implement the exact
   DirectInput version/device vtables, data format and cooperative/acquire/state
   semantics using SDL events; verify original keyboard/mouse paths and failures.
3. Repair native startup-dialog painting and verify a real image/navigation path.
4. Trace the original 8-bit software renderer as the shortest likely initial path.
   The original hardware path queries IDirect3D v1; upstream supplies D3D3, not
   v1 execute-buffer compatibility. Do not alias different interface vtables.
5. Continue explicit missing-function/control-flow recovery, resource loading and
   full original menu/mission tests. Expand x87 tests around reached paths, compare
   with real i386 hardware where feasible, then fix extended precision/rounding.
6. Validate Mission 1 movement, collision, objectives, effects/music, pause/resume,
   teardown/reload, and real Wayland/X11 delivery before claiming Stage 2 complete.
7. Only after that gate: Stage 3 should package install-time input verification,
   consolidate platform services, add Windows builds, reproducible release builds,
   regression recordings and campaign coverage, then selectively rewrite readable
   modules. Rust is optional at small stable interfaces; no engine-wide rewrite
   is justified by current evidence.

No native gameplay acceptance, Windows binary, installer or published repository
exists. The runnable ELF is an incomplete startup/debug prototype.

## N007: resumed work — input, original dialog, resource paths and initial state

The user clarified that the Rust question did not pause development. Work resumed
without resetting the prior evidence. Original startup options now visibly render
on private Xvfb/X11 using resource101. `native-dialog-v2.json/png` records exact
corrected-snapshot identity and an actual pointer click on Exit/control103 causing
the original WM_COMMAND handler to exit0. `DIALOG-PAINTING.md` explains the narrow
classic-control painter and DC-origin correction. This is startup options, not
the in-game frontend. Fonts are host substitutes, not pixel-identical Win95.

src/dinput.c now supplies DirectInputCreateA(version0x500), system mouse/keyboard
COM objects, standard formats, state and buffered events. Real original setup
calls SetDataFormat/SetCooperativeLevel/SetProperty/Acquire for both devices.
Synthetic events verify relative movement consumption, extended scan codes,
buffer peeking/consumption/overflow and unacquired failure. Controller/force
feedback and arbitrary custom formats are not implemented. Further input review
and live gameplay validation remain in progress.

The first crash after input setup revealed `res.RDR` could not be found because
the process cwd and C: pointed at saves. The corrected host cwd and C: point at
original game data; the read-through overlay supplies private replacements and
redirects writes to saves. D: also maps original data. Actual CreateFile/ReadFile/
WriteFile tests cover relative case-insensitive resources plus relative and C:
configuration writes; original fixture files remain unchanged. Main restoration
and source data are never intentionally written.

More significantly, the first preparer was wrong for Watcom BSS. This image's
uninitialised section has RVA0x12c000, raw-size0x2d7600, raw-pointer0, VirtualSize0,
and IMAGE_SCN_CNT_UNINITIALIZED_DATA. pefile.get_data returned bytes from the EXE
header, which were copied into zero-initialised globals. A bad surface pointer
0x531e68b3 at guest0x587fdc exposed this. Preparation now skips uninitialised
sections and bounds-checks every file-backed section. `tests/prepared_state.py`
independently checks every known file-backed range plus all BSS bytes zero. The
old snapshot remains local but is rejected by the runner; direct loading also
rejects nonzero BSS in the next rebuilt binary.

Corrected state: local/original-v2.gpn, 4479812bytes, SHA256
26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64.
All earlier run evidence used the invalid initial state and establishes only the
specific exercised API/CPU observations, not whole-image correctness. A new
corrected-state private startup/Exit pass is recorded separately.

Corrected state progresses through resource files RES.RDR/RES.RDA/RES.RDT and
DISK1.RDT/DISK2.RDT, initializes original 640x480x8 software rendering, palettes,
flip/backbuffer and keyboard buffering. It then crashes at0x484fe8 in Watcom
strstr, called by keyboard configuration parsing. Original assembly uses
intentionally overlapping instruction streams; generated blocks incorrectly
fall through into a second overlapping body, including an extra POP ES. This is
a lifter control-flow error, not resource corruption or a reason to rewrite
keyboard configuration. Generic fallthrough repair/regression work is ongoing.

Extended x87 patches now pass272/272 exact OEM block cases and804/804 synthetic
arithmetic/conversion cases at O0 and O2, plus374/374 upstream cases in both modes.
`evidence/x87-verification.json` retains scope and platform limits: GCC15.2 x86-64,
masked basic arithmetic/conversions/precision/rounding; full exceptions/status/
tags/transcendentals remain incomplete. Unsupported control words abort.
Strict dispatch now aborts missing ICALL/ITAIL targets instead of returning0;
the valid return-address sentinel remains supported. The whole-game extended
build requires regenerated C and consistent definitions; integration ongoing.

## N008: integrated CPU fixes, original movie decoder and generated code

The overlap repair is complete: old whole-function `strstr` translation crashes,
while the repaired generator passes54/54 controlled cases at bothO0/O2 against
Unicorn, all modeled registers/flags/writes and Python substring results. Added
explicit actual-successor jumps preserve both original overlapping streams.
All six recorded framework patches apply to a pristine pinned checkout and
exactly reproduce the eight changed files (`patch-integration.json`).

Full generation took144.5s; all8737 candidates compile with extended x87 and
strict indirect dispatch. The eight host tests pass. Native binary SHA256
136aab335c90497ff3502b1877df50aa7082f26d18f1f2e0362c6161220f86f9
passes the earlier keyboard configuration crash and initializes DirectSound and
the original intro's640x480x32 surface, opensINTA.MPG and starts decoding it.
Run `startup-20261101-123947` uses local/data-view, which contains39 linked
asset files and noEXE/DLL/installer. `scripts/asset_view.py` builds a new view
without replacing existing directories; writes still require a separate overlay.

Strict dispatch now exposes a real runtime-generated-code dependency. Original
0x4f1c1a calls an entry selected from the table at0x52b018. The target is in a
heap allocation (0x121bcb51 in GDB runs), holding actual generated32-bit x86.
Its observed body combines four-dword table lookups and writes a block; it is
not a corrupt raw-file pointer. The guest bytes remain nonexecutable. Captured
local/movie-heap.bin and movie-stack.bin plus evidence/movie-state-gdb.log retain
an exact state for a native algorithm replacement and differential tests.
Investigating its generation/parameterization is the next runtime task. Do not
silently return from the missing target or execute the heap's original code.

Input review is complete at the adapter level (INPUT-ADAPTER.md): held state,
focus reacquisition, guest-clock timestamps, enumeration and both original
foreground/nonexclusive hidden-cursor capture and exclusive capture pass dummy
and ownedX11 tests. Actual native flight remains untested. Audio review is in
progress; known play-range/time-format, pause/volume and notification defects
are being repaired, so current audio does not yet establish correct playback.

Current resume order supersedes N006's older checklist: finish generated movie
kernel recovery, continue original frontend/mission startup, integrate/retest
music fixes, then run visible private menu/flight and isolated real-audio checks.
Stage2 remains incomplete and normal restoration files remain unchanged.

## N009: native movie transforms, CD semantics and DirectSound notifications

The movie-generated-code dependency is now a finite native C algorithm, with
strict recognition of the original generator's256 known output templates. Its
39,519 generatedbytes stay nonexecutable data. The algorithm sums four wrapping
32-bit lookup values for selected coefficient rows; context-dependent addresses
are explicit parameters. All256masks×8columns×4inputpatterns (8,192cases) match
Unicorn's original generatedcode on all integer registers, defined flags/DF and
the complete capturedheap. A separate2,048case synthetic suite passes. See
MOVIE-KERNELS.md and movie-kernel-differential.json. Verified binding is inserted
after originalcall0x4d881c, and unbinding after0x4abe27 precedes arena cleanup.
The postprocessor guards exact original callsites and keeps the generated-code
macro ahead of the movie header. Unknown/changed entries remain strict misses.

The CD adapter now respects MSF/TMSF play ranges, media-end defaults, disc/track
status, cross-track timing, paused volume changes and cancellation/completion
notifications. Direct sourceBIN reads proved all nine pregaps are silent (eight
150frames; one149frames). Synthetic PCM tests plus real SDLdummy queued playback
pass atO2 and with adapter-scoped ASan/UBSan. MUSIC-ADAPTER.md records the remaining
loudness/fidelity/command-subset limits. This is not native-mission audio proof.

Actual privateX11 Escape input exercises the original intro-skip branch and
reaches main sound initialization. It exposed an invalid upstream COM alias:
QueryInterface returned IDirectSoundBuffer for IID_IDirectSoundNotify, so the
original SetNotificationPositions call reached GetCaps with guestaddress2.
The distinct notification interface now shares buffer lifetime, retains event
objects, signals real mixer position/loop/stop transitions, and rejects unknown
IIDs. Public COM/mixer and SDLdummy tests pass, including duplicate isolation,
registration rollback, release-order lifetimes and handle close/reuse.

Host event references retain event objects independently of reusable handles.
Audio threads only atomically signal the retainedobject; they never access the
handle table or take the guest machine lock. The event test passes2,000threaded
transitions, auto/manual reset, closure and handle reuse. This closes a concrete
lifetime/race introduced by notifications without broadening the whole wait API.

Integrated binary236f0bcf... passes12hosttests. Native no-skip startup binds the
movie kernels and decodes originalINTA.MPG before stalling in an original timer
poll loop. The intro-skip private run visibly renders originalTITLE.BMP at640x480
scaled2x, initializes the original streamingbuffer/notificationthread, then
stalls. Screenshotlocal/menu-probe-notify-fixed/frame-10.png was reviewed. This
is title artwork, not the in-game menu or playablemission.

GDB identifies advanced-lifter scheduling omission: original soundworker
0x4a8e94 spins4a8ead→4a8f7e→4a8f85 while holding the guest machine; main is blocked
in hle_yield waiting for it. Original movie polling in0x4db6e0 similarly prevents
timer callbacks from running. No generatedadvanced C containsRECOMP_BACKEDGE,
although the runtime and old generator implement that protocol. General loop
scheduling plus full sharedCPUstate preservation is the active repair. Probe
logs underlocal/menu-probe-hang-gdb andmovie-probe-hang-gdb preserve allthreads.
An X11 focus race producedBadWindow during one probe; the harness now records
Xerrors, retries stalefocus handles and cleans up the ownedprocessgroup. Host
process inspection confirmed no nativegame/Xvfb/GDB process left running.

Neither title capture nor component tests completeStage2. Native frontend,
mission, flight/collision/objectives and actual private audio output remain open.

## N010: cooperative scheduling, preserved saves and native menus

The generator now inserts scheduling probes at backward/self branches and
computed transfers. Full modeled CPU context is preserved across guest-thread
handoffs, including lazy flags, exact x87 sidecars, SIMD and segment state.
Four synthetic two-guest-thread configurations pass 32 flag exchanges; removing
the probes reproduces starvation and the earlier context saver fails state
assertions. Both default and extended x87 suites pass 374 cases, and the original
Watcom string-search regression still passes 54 cases. THREAD-YIELD.md records
coverage and limitations. Full regeneration emitted the same 8,737 candidates
in 147.2 seconds, with strict failures retained at 41 unsupported sites.

A separate MCI_WAIT defect held the guest lock during SDL delays. Concurrent
close/replacement now ends the original wait safely using playback generations;
volume changes retain the logical playback. The old concurrent close blocked
for 1,066 ms. Corrected O2 tests return after 87 ms for close and 22 ms for
replacement. These are synthetic dummy-audio tests, not actual music acceptance.

The first real native startup also exposed DeleteFileA bypassing the save layer.
Only a temporary asset-view symlink was removed; all 39 original assets retained
their recorded hashes. Mutations now use private persistent deletion markers,
copy-on-write rename, and guarded private paths. Tests cover deletion/recreation,
plain-file write readback, readonly attributes, truncation, merged enumeration,
rollback, and private symlink/hardlink aliases. Original payload contents, inodes,
modes and modification times remain unchanged in those fixtures. A new
local/data-view-v2 contains 39 fresh asset links; subsequent native menu runs
leave both these links and all original source hashes intact. See
OVERLAY-MUTATIONS.md and native-menu-asset-preservation.json.

The combined build passes all 12 CTests. All checked-in patches replay onto the
pristine pinned upstream tree and match the tested source. Bootstrap now validates
the whole stack, recognizes known intermediate states, and refuses unknown edits
or a non-pinned existing checkout before changing it. The scheduling patch is
last because it depends on the extended CPU-state and manual-dispatch patches.

Native binary e36de625... now renders the original main menu. Escape opens the
quit prompt, and Return on No returns to the main menu (reviewed screenshot
local/menu-probe-keyboard/frame-3.png). The former repeated intro-skip Escape
inputs now reach the menu quickly enough to open that prompt; it is a test
sequence effect, not a runtime failure. Absolute mouse warps are not valid
menu placement while the original relative-input cursor is active. Original
0x42ca08 adds DI deltas directly to 0x5052ec/0x5052f0; relative-motion testing is
being added without changing that behavior.

Binary 29fe540b... includes final save-cache invalidation and clearer music
diagnostics. New Mission opens CAM1A.MPG; reviewed frames at 4 and 10 seconds
show the original logo transition and a later animated campaign scene. Escape
skips that movie into Mission 1's briefing. The reviewed 6-second capture is
local/briefing-probe/frame-6.png. These are actual original menu actions through
XTest on an owned Xvfb display, not internal game-state overrides. Mission launch
is the next test. All these probes use SDL dummy audio; music's second device
open currently returns MCI error 257 and requires a real isolated audio run.

Continuing from the briefing exposes the next real renderer limitation. Original
sub_004C862A writes a palette pointer into four instruction displacements,
including 0x4c8896. The generated C retains the initial 0x12345 placeholder;
its load at original 0x4c8894 segfaults. This is self-patched operand data, distinct
from the movie's generated instruction templates. GDB captured exact first-entry
registers and all three readable guest-memory ranges (63 MiB) under
local/renderer-entry for differential validation. Native-data reads for verified
patched operands are under development. No mission load or gameplay pass exists.

The same binary subsequently passed actual private native audio capture on a
dedicated hardware-free PipeWire server with WirePlumber policy and an explicit
Pulse socket. Only silent-test and its monitor were present. Native DirectSound
opened pulseaudio at 44.1 kHz, CD track 2 queued 10,929,744 bytes, and New Mission
played CAM1A.MPG. The 12.38-second stereo capture contains 771,552 nonzero samples
with peak 16,816; all owned audio groups and the private runtime were removed.
This verifies signal output along the menu/movie path, not subjective fidelity,
event synchronization or mission audio. The earlier music-open error does not
occur on this real isolated backend. `native-menu-movie-audio.json` records the
result; PRIVATE-AUDIO.md describes the helper and its failure/cleanup tests.

Private run local/native-menu-exit selected Yes using Right then Return and
exited naturally with status 0 after 2.68 seconds, before harness cleanup. It
used real isolated audio; all owned audio groups were removed. Its generated
configuration confirms the original keyboard bindings, recorded in
PROTOTYPE-CONTROLS.md. A separate native relative-mouse run measured exact
(20,-10) cursor movement and dismissed the quit prompt with a button event.
No cursor-scaling runtime change was needed. NATIVE-OBSERVATION.md records
read-only diagnostic fields and the correction from invalid float orientation
interpretation to verified 16-bit angle words.

## N011: native renderer operands and first Mission 1 flight

The renderer's mutable instruction operands now remain guest data read by the
generated C. A verified catalog covers 219 direct stores, 125 store targets and
116 affected instruction sites, appearing in 605 generated copies across six
files. Seven embedded data targets retain normal data reads. Finite ModR/M and
conditional-branch variants have explicit native cases and reject unknown forms;
no guest instruction stream is executed. The integration is reproducible from
scripts/lift.sh. See RENDERER-OPERANDS.md for byte checks and coverage limits.

All 464 isolated cases pass at O0 and O2. The original captured renderer routine
matches registers, defined flags and all 98 changed memory bytes; the unpatched
negative control produces 23 wrong pixels. Inventory, pristine integration,
idempotency and refusal checks pass. The combined native build passes 12 CTests.

Binary f5011966ecdc32a9d59a899daa89dba9c0af182bd067d6ac7bff2a4d76a5c51f
loads Mission 1, plays its scene transition and renders the city, other aircraft,
cockpit and HUD. The 55-second real-input run changes heading in both directions,
pitch down/up, hover altitude and forward position. It renders the original pause
menu and resumes. Building contact produces visible damage feedback; this is
bounded collision evidence, not complete physics equivalence. Fire and scan
events were delivered, but projectile/target completion requires further proof.

A separate run records pause flag 1 and exactly identical cached position at
26 and 28 seconds. Resume clears the flag. The mission quit prompt uses vertical
Yes/No choices; Up and Return release the player and return to the campaign menu.
Selecting Continue then starts CAM1A.MPG again without a crash. All three mission
probes remained running until their bounded harness cleanup; the final logged
ExitProcess is not evidence of a natural user exit. Original menu exit remains
separately verified in N010.

Actual mission-path stereo PCM was captured through the private silent sink;
the 55-second control run has 4,381,872 nonzero samples and peak 28,167. This
establishes signal production across gameplay and pause/resume, with subjective
fidelity and individual effect attribution still open. Owned services were
removed. All 39 source assets and their new view symlinks remain intact.
evidence/native-mission-initial.json records observations and reviewed frame
hashes; tests/scenarios contains the real-input control and pause/quit sequences.

Native Wayland startup, intro, main menu and campaign movie also pass in a
private headless Gamescope compositor, including native Wayland keyboard input
and isolated stereo audio. NATIVE-WAYLAND.md records backend-specific results,
exact hashes and cleanup. A misleading cached image preview initially suggested
a logo-only startup defect; byte-identical saved captures show the complete
dialog, so no runtime painting change was needed. A subsequent 42-second native
Wayland run loads Mission 1 and verifies heading, pitch and hover changes plus
visible pause/resume. It captures 3,150,357 nonzero PCM samples, peak 26,000, with
all owned processes cleaned. Visible GNOME and complete Wayland mission
acceptance remain distinct from this private test.

Stage 2 remains open for cargo/objective progress, fuller combat/collision
coverage, repeat mission loading and save/reload. STAGE3-PLAN.md describes later
engineering work without treating this partial milestone as completion.

## N012: configuration persistence and manual progression handover

The original Sound Setup OK path saves SFX volume5 to4, exits naturally with
status0 and reloads the identical configuration in a fresh private launch. The
reload UI visibly retains four SFX bars with music at5. Pause-only volume changes
do not persist. The original settings save also normalizes four software graphics
flags from ON to OFF in private saves; this remains an observed unresolved detail,
not a host rewrite. CONFIG-PERSISTENCE.md records the complete diff and tests.
All39 original assets and view links remain unchanged.

The user elected to test progression manually. The adaptive private flight run
was stopped and cleaned after147.67seconds with health100, no completed objective
and no tunnel crossing. Its final observations are diagnostic evidence, not a
saved position. MISSION1-ACCEPTANCE.md records the original mission trigger chain,
scan semantics and gates; heading0 moves toward increasingZ, heading90 toward
increasingX. The first hostile encounter precedes the cargo-route opening.

The user-started scripts/play_native.py validates the supported prepared state,
checks required assets, rejects nested asset/save directories and retains private
saves/logs. Its check-only path creates no saves. An owned private X11 launch
displayed the intro and captured245817nonzero PCM samples; interrupt cleanup
removed the child/audio services. This is launcher-path proof, not visible desktop
acceptance. TESTING.md is the current manual test and handover entry point.

## N013: visible Wayland mouse failure

The user reports the visible native Wayland startup window accepts no mouse
clicks. This supersedes any implication of complete desktop-input acceptance.
That process subsequently exited0. The same native build was relaunched with
X11/Xwayland for manual comparison; private X11 startup clicking previously
passed. No Wayland root cause or repaired desktop mouse path is claimed.

## N014 — saved mod flight controls and startup cursor (2026-11-01)

The user requested continued development with their existing restoration's
controls for the next play test. Read the actual installed CFG and INI; preserved
both byte-for-byte. The separate native launcher now imports only keyboard
bindings and mouse/strafe preferences, once per private overlay, preserving
other settings and later Control Setup edits. Exact profile/hashes and rollback
are in MOD-CONTROLS.md. Original mod free-camera/HUD/FOV tools are separate and
remain deferred.

Native adaptation reuses C026/C053/C054 mouse displacement, gates and wheel
policy, and C055 lateral thrust/visual lean. It observes the single original
mouse poll, preserves keyboard precedence, uses the original physics setter and
post-contact velocity, and keeps native simulation/aim matrices separate from
render copies. KEY_NONE has a guarded keyboard-only codec; the original fallback
would reset the complete CFG. Integration checks the original EXE identity and
all 127 copies at 19 native integration sites; fresh lifts run the same script.

Seventeen CTests, four import/integration Python tests, nine Wayland input
confinement cases, 3,744 original speed-block comparisons and adapter math/ABI
sanitizer checks pass. Original state is observed read-only during GUI tests.
Private X11 flights verify hover/thrust/turn actions, Q/E movement, left Fire,
right Scan, wheel pulses, view change, +/-360-degree raw mouse displacement,
+/-16000 pitch limits and immediate reversal, pause suppression and held-Q
rearming. Real stereo output is retained from the hardware-free sink. X11 v2's
attempted Quit sequence resumed flight; it is not a new normal-exit pass.

Private native Wayland first missed the movie-skip timing and reached loadout,
so that run is explicitly not flight evidence. The corrected route verified
mouse yaw/pitch, Fire/Scan, Q/E, pause/resume and resumed mouse input. It exposed
pause-arrow inversion. An initial action-mask adjustment (binary 74777522...)
passed its unit check but failed the real menu test: Down still moved upward.
That candidate is superseded. OEM pause-list code at 0x465ed3/0x465f26 and
0x465f82/0x465fba queries the saved pitch scan codes directly through 0x48373c,
independent of the action mask. Four guarded call-site hooks now supply physical
Up/Down only while paused on the imported keyboard profile. The original
key-edge/repeat handler and flight layout remain intact. Final private Wayland
runtime evidence confirms Down selects Restart, Up
returns Resume, Down twice reaches Quit, and Return opens its confirmation.
The corrected build SHA-256 is
`0d7e8df5304f009e404b31877a60b6f9a6a994192b4b3488ad226232bef7dadf`.
All 17 CTests and the four import/integration cases pass.
The original pre-controls checkpoint is retained in checkpoint-n013.json.

The startup had hidden the SDL arrow regardless of the original ShowCursor
state. Main now supplies hle_cursor_shown as the screen cursor hook. Actual
Wayland pointer clicks reach original Play/Exit; protocol shows a real cursor
surface at startup and hides it when the game draws its own cursor. The
Gamescope capture omits native cursor pixels. No speculative HiDPI warp change
was made: this OEM path does not import SetCursorPos/GetCursorPos. Visible GNOME
at200% remains a user acceptance check.

All39 original asset hashes/view symlinks and the original installed mod CFG/INI
remain unchanged. Tests use private displays/audio and clean owned processes.
Stage2 remains incomplete: mission objectives/completion and full acceptance
are still pending. STAGE-STATUS.md answers the user's requested Stage1/2 work
list and distinguishes Stage3 work from prototype requirements.

The final confirmation pass (`local/modern-controls-wayland-quit`) selects Yes
with Up and returns from Mission 1 to the campaign menu. All 14 imported keys,
including KEY_NONE, remain in the saved CFG. This run captured 3,666,271 nonzero
stereo samples on the verified hardware-free sink; its owned game/compositor
and audio services were cleaned up. It is a mission-quit pass, not mission
completion or a full natural program-exit pass. The existing visible game was
not disturbed; its next launcher run applies the saved profile once.

## N015 — application-menu shortcut (2026-11-01)

Created the user-requested `G-Police Recomp` entry at
`~/.local/share/applications/gpolice-recomp.desktop`. It runs this project's
`scripts/play_native.py --video x11` with system Python, normal audio and the
existing separate native save/profile workflow. Its own icon is copied from the
installed original game icon to
`~/.local/share/icons/hicolor/32x32/apps/gpolice-recomp.png`.

The launcher preflight and desktop-file validation pass. Application and icon
caches were refreshed; GIO resolves the exact name, command and visible menu
entry. The original Wine launcher hash is unchanged. No game was launched for
this shortcut-only request; a GNOME menu click was not automated. Exact paths
and hashes are recorded in `local/application-menu/result.json`.

Rollback: remove only the two newly installed `gpolice-recomp` files above and
refresh the application/icon caches. Native saves, controls and the original
G-Police launcher are independent of this menu registration.


## N016 — enemy-hit crash and retained crash reports (2026-11-01)

The user reported two crashes when firing at an enemy, possibly when a shot hit.
Both original launcher runs, local/play-runs/20261101-152333 and 20261101-152426,
retained SIGABRT (-6) and the same fatal diagnostic:
`ICALL: unresolved VA 0x00417D08 from 0x0047DB90`. Both used N014's 0d7e8df5
build; these logs remain unchanged. The reported enemy is beyond the first
warp gate, consistent with the original Mission 1 event/actor analysis.

The original registration at 0x416656 stores callback 0x417D08. This is a valid
Watcom entry starting push ECX/ESI/EDI/EBP. Heuristic discovery instead retained
a false overlapping candidate at 0x417CF0, beginning in an adjacent jump table;
its decode at 0x417D05 consumes the actual entry byte. The callback was absent
from native dispatch. An audit of literal stored code pointers found six omitted
entries. scripts/integrate_callbacks.py hash-checks the original executable and
all six registration instructions, lifts their exact bodies and required direct
dependencies, checks unresolved calls/tails, and installs sorted declarations
and dispatch entries. It does not skip the callback or supply a success stub.
The fresh-lift pipeline now applies this integration before native hooks.
Dispatch contains 8743 entries; the six new bodies introduce no unsupported
instructions. Guarded, idempotent integration and wrong-image refusal pass.

The launcher now pins the opened native ELF identity, retains unique run folders
and writes early/final status plus crash.txt, run.log and a failure summary.
Fatal-signal handling records signal/host address, best-effort shared guest state
and recent indirect calls without dereferencing guest pointers. It preserves
the fatal signal and uses a main-thread alternate stack. Twelve controlled
cases pass, including stack overflow and two independent retained crashes.
The actual error dialog was rendered and dismissed on an owned private X11
display. See CRASH-REPORTING.md and evidence/crash-reporting.json for limits.

The repaired build SHA-256 is
`c17bff62884e3097636f5a98ca45c68df96099fe8d1698d9b830efe269cb935a`.
All 18 CTests pass. Callback integration, eight observer fixtures, four controls
import/integration cases and nine navigation-helper cases pass. Full enemy-hit
and mission acceptance is being tested separately; these component results do
not establish it. Early firing-at-scenery probes did not reproduce the user's
crash and are not combat acceptance. One private navigation attempt stopped
because a screenshot delayed live input ingestion; that is a probe limitation,
not a native-game crash. Subsequent navigation separates screenshots from the
probe input loop.

The visible X11 session `local/play-runs/20261101-154736-gu_uyu7_` uses the
exact repaired ELF. The user flew to the first enemy and explicitly handed over
the paused session. Read-only observation runs in the launcher's ancestor; input
uses ordinary X11 keyboard/mouse events. Initial keyboard-only-focus attempts
did not deliver useful relative aiming. Placing the pointer inside the paused
client before resuming corrected the test-input setup. No native control change
was needed. Normal cannon Fire was observed in seven consecutive samples; enemy
ID 8 disappeared and gate 3-to-4 opened together between observer seconds
280.6111 and 280.8132. Player health remained 4938 throughout that firing interval.
The process remained alive and crash.txt empty. Subsequent ordinary flight crossed
the newly opened gate into dome 4. This is a successful enemy-hit/kill regression,
not just firing into scenery. See evidence/combat-regression.json and the local
user-handover validation-derived.json for exact identities and sample bounds.

## N017 — complete clean build and Stage 1 closeout

The isolated source-clean experiment in local/clean-build-combat-final replayed
all patches onto the pinned framework, regenerated from empty generated/ and
build/ directories, reproduced every one of the 178 generated files and the
correct startup snapshot, and passed all 18 CTests. All 99 frozen build inputs
and both framework trees remained unchanged. Total elapsed time was 908.958s.
Compile/link settings match after normalizing project paths. The clean ELF hash
differs because this is a Debug build in a different source path; bit-identical
binaries, a hermetic toolchain and a fresh-machine bootstrap are not claimed.
This closes Stage 1's clean-build criterion. BUILD-REPRODUCIBILITY.md and
evidence/clean-build-summary.json retain the procedure and exact evidence.

## N018 — complete Mission 1, saved campaign and Stage 2 closeout

The visible session continued after the successful enemy-hit regression. The
user resumed from the cargo approach, scanned cargo 20 and suspects 3/4/5/6, then
destroyed the armed final suspect. Read-only observations recorded primary
completed mask 0x0→0x1→0x3 and mission accomplishment 1 across 27 samples. Failed
mask stayed 0; the optional Epsilon bit 0x10000 did not complete. The original
ending/menu transition cleared the player pointer. The user explicitly reported
“mission complete, no crash, made a save.” No mission state was assigned by the
observer/input tools. This closes the essential gameplay acceptance, not just
menu or flight acceptance. Detailed brackets and limits are in
local/combat-crash/user-handover-20261101-154735/validation-mission-completion.json.

The new native gpolice.sav is 919 bytes, SHA-256
16461540e005ea853decceee39d377859ea265d09a576929d030669cf0e91333.
An independent process on an owned private X11 display with isolated silent
PipeWire audio loaded a copy through the original Load Mission menu. It showed
Level Completed 1, Objectives Achieved 2/3, enemy kills 6, civilian kills 0, 84% hit
ratio, and opened the Mission 2 briefing after load confirmation. No Mission 2
gameplay claim is made. The original user's save was not altered by this check.
The exploratory v1 reload probe idled into attract mode; only v2 establishes
save loading. The public game was left open without further automated controls.

One nonfatal music resume request near the ending was rejected with error 282. Original
TOC code leaves MSF selected; pause caches that word, reopen selects TMSF, and
resume submits the cached value unchanged. Success and menu tracks still queue.
MUSIC-ADAPTER.md and evidence/music-mission1-transition.json preserve exact
addresses, API contract and a proposed guarded compatibility fix for Stage 3.
No runtime change was made after the accepted build and clean-build experiment.

Stage 1 and Stage 2 are complete for this host and supported OEM release.
README.md, TESTING.md, STAGE-STATUS.md and evidence/checkpoint.json now reflect
the accepted build. The pre-repair checkpoint is retained as checkpoint-n014.json.
Stage 3 retains full-campaign/optional-objective testing, audiovisual parity,
performance, platform portability and persistent debug-checkpoint experiments.

The v2 reload instance subsequently exited through the original menus with code 0
at 216.773s. No X11 errors occurred; all private audio services were cleaned up.
The copied save and original user save retained the same recorded hash. All 99
frozen build inputs still match the accepted clean-build manifest after reporting.


## N019 — native settings, restoration modules and direct graphics development (2026-11-01)

The accepted Stage2 commit17233dc is tagged and its executable/snapshot are
retained under local/stage3/baseline-17233dc. The original restoration repository
and all synced sources remain read-only. Windows implementation is deferred.

The directory INI was reconstructed from the actual current mod settings, not
historical assumed defaults. Strict native parsing and atomic Mouse-editor
updates preserve later edits. The original CFG remains authoritative for saved
keyboard/audio/profile preferences. One-time migration backs up the prior CFG,
retains independent graphics profiles and records source/output hashes.

Native source now implements detached F8camera, pause-aware F9HUD, keypadFOV,
optional keyboard presets, capture policy, original full-detail and bounded world
range, baseline FOV scaling and actual-process memory logging. Private Mission2
runs verify these finite changes and selected rebinding behavior with read-only
observation and normal input. They do not establish mission completion. Mouse
visibleOK/save, fresh-process reload and Cancel are recorded separately from the
remaining Defaults/live-action checks in MOUSE-MENU.md.

The direct renderer uses OpenGL3.3core through SDL2. Its checked resource reader,
original allocator leases, palette decoder, texture lifetime, geometry/lines,
frontend images, original/supplied artwork, angular/bitmap text and movie output
are native source modules. The original movie decoder, frame queue, audio and
mission/game logic remain compiled original code. No DirectDraw/D3D packet
translation or software-world framebuffer upload is used by the new backend.
Unsupported active paths stop explicitly. The normal launcher retains the
playable reference path while coverage is incomplete.

Actual native boots found an inlined original display alias escaping the first
integration and an SDL GL-attribute ordering error. Complete alias guards and a
post-video-init/pre-window hook repaired both. The next boot reached the missing
movie output, now implemented with all16777216 Y/Cb/Cr combinations compared to
the original table builder. Actual changing INTA frames were reviewed on private
Mesa core output. Frontend primitives and shutdown faults remain tracked in
native-render-boot-stage3.json; component passes are not gameplay acceptance.

The integrated build3 passed44CTest checks. Additional original-code/sanitizer
and GL pixel fixtures have their own explicit scope in the feature documents.
The source-clean build procedure now includes restoration asset inputs. Preserve
all earlier clean-build evidence as historical Stage1/2 proof and record the
Stage3 reproduction separately. The latest source, current integration failures
and next acceptance steps are in ENGINE-ARCHITECTURE.md, NATIVE-RENDERER.md,
NATIVE-PRESENTATION.md, NATIVE-MOVIES.md and CAMPAIGN-COMPATIBILITY.md.


## N020 — native menu/input and movie ownership regressions (2026-11-01)

The Mouse editor now has actual OK/save, new-process reload, Cancel, Defaults,
Defaults/Cancel and pointer-activated Defaults evidence. An original100ms menu
activity gate dropped already-consumed motion/button edges; the native editor
uses the captured activity before that gate, only within its session. Its
original-code comparison covers2,800 cases. In Mission2, saved middle-button
Fire produced six observed Fire samples, old left-button Fire produced none,
and keyboardF remained active. The original user save and native INI are intact.

The direct frontend reached49FD04, reconstructed from the original rectangle
arguments with65,536 original-code comparisons and GL pixel checks. The next
failure exposed a font TEX storage-orientation flag: physical32x16 is used as
logical16x32. Native49C778 now honors that original transformation, with67,584
comparisons. Boot9 passes these paths and stops explicitly at49E480. This is
progress through frontend integration, not complete menu or GPU gameplay proof.

A real movie window-close initially dispatched stale input-object addresses as
new sound objects and crashed. Input globals now detach before final Release.
The remaining decoder continued because close did not request its separate
cancellation flag and tore down its supporting services too early. Three guarded
source seams now request original cancellation, preserve a close arriving during
setup, and allow original movie cleanup before engine shutdown. Normal completion
and skip compare identically against pinned original routines; ASan/UBSan pass.

Actual WM_DELETE_WINDOW at about8seconds now exits0 in the reference and native
renderer with no crash/Xerrors or harness termination. Native playback presented
173 frames; its hardware-free silent sink captured472,191 nonzero stereo samples
and owned-service cleanup passed. This does not establish audio synchronization
or natural full-movie completion. See MOVIE-CLOSE.md and the curated evidence.

Build9 passes all46 CTests. The maintained private probe now distinguishes actual
window-close, a process alive at its deadline, forced cleanup and crash reports.
The direct backend remains diagnostic-only, while the normal launcher preserves
the playable reference renderer. The separate Stage3 clean regeneration now passes: all178 generated files and
the prepared snapshot match, the fresh build passes47CTest checks, and source/
framework drift is empty. See evidence/clean-build-stage3.json. Its identities
remain separate from the preserved Stage1/2 acceptance.


## N021 — tinted menu sprite and first visible native frontend (2026-11-01)

Original49E480 now consumes its original coordinates, raw colours and material
state through a checked native adapter. It preserves clipping before resource
access and the keyed-alpha override even when general opacity is disabled.
All256 original flag bytes are covered across16,384 original-code comparisons;
unit/adapter and private GL pixels pass optimized and ASan/UBSan.

Build11 passes48 CTests. A private silent launch reaches actual main-menu and
Mission1 briefing artwork and then explicitly rejects unsupported polygon496530.
An initially suspected font reflection was checked against actual software
reference captures and quantified shared-title silhouettes. It was not confirmed,
and no cosmetic glyph change was made. No complete menu or native gameplay
acceptance is claimed. Original user files
and the normal reference launcher remain unchanged. The preceding reproducible
47-test checkpoint is commit0eb374b; build11 is an incremental build, not a new
clean-regeneration claim.


## N022 — paused model-switch handoff (2026-11-01)

The user explicitly requested a pause and clean handoff. All workers stopped;
owned private processes are gone. No new development/tests/launches after the
pause. Resume only on a subsequent user instruction. Start with
MODEL-SWITCH-HANDOFF.md and evidence/stage3-pause-20261101.json.

Six polygon variants are now integrated:496530/4968AC,497368/49777C and
497BAC/497FD4. Original comparison covers24,576 cases/603,614 vertices;
unit and private0/4sample GL checks pass, including a correction to refresh
per-object projected origin/dimensions/depth bias. Build13 contains that
correction and passes49 CTests; it has not been launched as a game.

A later engine_bridge change applies the same per-draw scene refresh to the
existing flat/textured paths. Its standalone optimized unit passed, but this
change is newer than build13 and requires sanitizer/full-build verification.
The new native_engine_view unit is not yet in CMake.

Auxiliary49EFC8/4A00CC source and original oracle are preserved but unintegrated.
The optimized oracle passes131,072 cases. The sanitized report incorrectly says
passed:true after nonfatal misaligned uint64 loads in the original fixture;
this is NOT sanitizer acceptance. Separate unit/pixel tests are unfinished.
Textured499138/499608/49B5E4/49B5F4 remain research only; independent blending,
depth-write and inherited-state semantics are not implemented. No new material
API or interpolation-policy change was made. Stage3 was estimated40percent,
not a measured acceptance percentage. The previous clean checkpoint remains
0eb374b, separate from this recoverable paused work-in-progress commit.


## N023 — resumed direct-graphics work (2026-11-01)

The user resumed Stage 3 and took ownership of campaign progression testing.
Engineering continues source-backed graphics development and bounded private
launch checks; the campaign matrix records user outcomes separately from static
or short diagnostic evidence.

A per-draw engine-view fixture now checks the current viewport origin,
dimensions and depth bias. Build14 passed50 CTests and its private direct-GL
launch advanced past the polygon variants, stopping explicitly at textured
callback499138. No native GPU gameplay completion follows from that launch.

Auxiliary UI49EFC8/4A00CC passed131,072 exact original-function comparisons,
optimized/sanitized unit checks and private0×/4× GL pixel checks. The original
oracle's unaligned x86 packed loads are normalized only in its private
comparison source; the runtime remains untouched. Both entries were integrated
with exact stack cleanup. A direct49C2D4 quad passed4,096 original-function
cases, an owned-cache adapter test and private pixels; it was also integrated.
The hash-guarded source integrator is idempotent after these three hooks.
Build17 passed52 CTests. A build16 diagnostic launch (before the quad hook)
again stopped at499138, with no new crash or X error; it is not a mission test.

The direct renderer now has an explicit per-draw material API for blend mode,
depth test/write and cutout. Synthetic GL checks passed optimized and ASan/
UBSan at0×/4×; exact2× was rejected by the private Mesa driver. The four
textured variants have a geometry-only decoder compared against8,192 original
cases/146,216 vertices. They remain unhooked because their blend, colour-key,
stipple and depth state may be inherited. Original-source tracing corrected an
older claim: TEX0x800 selects stippled-alpha state33 in these callbacks; it
does not select depth write. A prototype logical state tracker begins with
unknown texture binding and depth-write state. The state trace identifies22
already hooked bodies that skip original cache writes, which must be modeled
before inherited textured draws are safe. See NATIVE-MATERIAL-STATE-TRACE.md,
NATIVE-MATERIAL-TRACKER.md and NATIVE-TEXTURED-VARIANTS.md.

## N024 — material handoff and scaled-quad correction (2026-11-01)

The diagnostic native backend still hooks35 of45 guarded primitive entries.
Build20 passes59 CTests, and the guarded source integrator reports zero files
to update. A private build19 launch with copied saves and dummy audio reached
the same explicit unsupported `499138` stop after the new `49C2D4` hook; it
reported no X11 errors. This is a startup boundary check, not gameplay or
campaign acceptance. The normal launcher still selects the Stage2 reference
renderer.

An original-code state trace found22 already hooked bodies that write shared
`57963C/579640` material caches in their OEM paths. Isolated transition
helpers now reproduce sixteen of those bodies, including six lines, eight
flat-face variants, the `49E9F0` sprite and `49FD04` rectangle. The separate
UI decoder covers `49C2D4/49C778/49E480`. Original differential oracles
also verify material packets for the four unhooked textured variants and the
two unhooked scaled quads. A mixed three-draw oracle passed512 original
line → UI → textured sequences (3,072 ordered events); deliberately omitting
the UI cache handoff changed every next-draw result. These event decoders are
compiled into the native renderer library but are not wired to live hooks.

The `49D0B4/49DA44` bottom-clipping operands were rechecked against each
function's stack frame. They read the caller's source-height argument, not an
uninitialized local. The original formula uses current source width in the
bottom crop. Both geometry decoders now match4,096 original cases each,
including1,786 bottom-clipped cases, and private0×/4× GL pixels. Their
material decoder matches8,192 original cases; neither callback is hooked.

The fail-closed material translator recognizes proven blend factors and depth
toggles only after every required original field is known. `499138` itself
does not set state14 depth writes, and the initial setup and earlier native
hooks cannot yet establish the inherited value. Its texture device token is
not the stable resource owner. Preserve the diagnostic stop until a session
owner tracks all prior material transitions, resolves the texture identity,
and establishes historical depth/stipple pixel behavior. See
NATIVE-MATERIAL-RESOLVE.md, NATIVE-MATERIAL-SEQUENCE.md and
NATIVE-TEXTURED-OWNERS.md.

## N025 — material initialization and texture identity (2026-11-01)

Build23 passes63 CTests and the guarded source integrator still reports zero
files to update. The executable hash remains
`b6ce935f9398400751f38f2652aae660b3a0c7c84d96614976c9f9eae0ee5ecb`:
the new source is compiled into the library but has no live game-path caller.
The normal launcher remains on the playable Stage2 reference renderer. No new
campaign or diagnostic boot was performed for this checkpoint.

Source-pinned original-code comparisons now cover the complete `4A09D0`
initial material packet (8,192 cases, 147,456 ordered events), `494A18`
scene-material transitions (16,384 cases, 24,028 ordered events), and the
72-byte `4A1CB4` texture registration record (8,192 cases). Both optimized
and ASan/UBSan versions pass. The scene function is already a native session
hook, but its current replacement only copies selected logical fields;
original cache and command effects are omitted. The registration hook caches
native texture resources but does not yet construct the original record or
state-slot identity. These decoders have unit tests and are included in the
build; none is wired into the live hooks.

The logical state tracker now has isolated reached-path models for21 of22
cache-writing primitive hooks and the cached path of the remaining `4A6900`
image hook. The additional auxiliary and UI comparisons pass4,096 and24,576
original cases respectively. The initial `4A6900` comparison covered640
draw/no-draw cases but stubbed an original helper; N026 corrects that scope.
The mixed line → UI → textured comparison still passes512
sequences and detects stale cache in all512 omitted-UI scenarios. The image
hook's uncached creation path, live event owner, and source-backed session
baseline remain unfinished.

The original `494068` initialization is also a native session hook. It skips
capability-selected mode globals `5429B8..5429CC`; the original `4A09D0`
packet is not executed in the direct session. Applying `494A18` cache bits
alone would let later callbacks suppress state commands that no native owner
applied, so the new decoder remains isolated. A contemporaneous DirectX5
reference says depth writes default enabled, but the exact OEM device path and
later indirect writes have not been established. `499138` remains an explicit
diagnostic stop. See NATIVE-MATERIAL-INITIAL.md, NATIVE-MATERIAL-SCENE.md,
NATIVE-TEXTURE-REGISTRATION.md, NATIVE-DEPTH-OWNER.md and
NATIVE-MATERIAL-TRACKER.md. Evidence is in
`evidence/stage3-native-material-checkpoint-2.json`.

## N026 — mode selection, upload-slot link, image-state correction (2026-11-01)

Build26 passes65 CTests; optimized and ASan/UBSan original-code oracles pass.
The guarded integrator remains idempotent and the executable hash remains the
same as N025, so no live game path changed. The normal launcher is still the
Stage2 reference renderer. No campaign or private game launch was performed.

The pure `494068` mode selector matches16,384 combinations of the original
source slice, including its two capability-dependent alternate branches.
It requires five verified inputs from the omitted COM/config path before a
native session may use the result. The `4A1CB4` record's `+0` identity was
clarified as the address of the owner handle cell, not the descriptor pointer.
A new checked decoder links that record's `+0x44` upload slot to the slot's
`+8` legacy device token, while retaining the native resource lease as a
separate identity. The original upload commit depends on a Direct3D device;
no slot is declared valid from an unverified zero or a native GL texture ID.

The earlier `4A6900` image oracle had stubbed its `494ED4` callee and counted
only six tile packets: 18 events per draw and 2,304 across128 cached draws.
The full pinned callee emits an unconditional background texture-bind event
first. The corrected oracle now compares **19 events per draw, 2,432 total**
across128 draws and512 early exits, plus both full cache words, in optimized
and sanitized builds. A separately marked test-only jump verifies the same
post-creation material continuation after bypassing COM resource creation;
it does not validate creation, upload, or device effects. The image helper
requires caller proof of completed creation for that route. The scope of the
N025 JSON result has been annotated rather than silently replacing its
historical number. See NATIVE-MATERIAL-MODE.md, NATIVE-TEXTURE-SLOT.md,
NATIVE-MATERIAL-TRACKER.md and
`evidence/stage3-native-material-checkpoint-3.json`.

The direct textured callback `499138` remains disabled until the native
session owns source-backed capability selection, material initialization,
ordered earlier hook transitions, upload-slot validity, and an established
depth-write state. Its wider material/stipple pixel behavior also needs
bounded comparison before user-facing use.

## N027 — loadout timing and live native ownership (2026-11-01, in progress)

The user reported Mission 2 completed and saved, with no new gameplay fault
apart from excessive loadout weapon rotation. This is user acceptance of the
launched reference build, not proof of the direct graphics backend. The campaign
matrix records the report without inventing weapon, objective, or reload checks.

The loadout update at `427890` adds356 angle units on every rendered frame.
It now uses elapsed milliseconds with an explicit30fps reference assumption
(10,680 units/second). A copied Mission2 save reproduced the excessive speed;
the updated build measured roughly2,670 units per quarter second. The private
12-second run closed normally with no X errors. Evidence:
`local/stage3/loadout-spin-fixed-host-2/`. See LOADOUT-SPIN.md for clock-wrap,
object-reset, long-gap and fractional-step behavior. No global frame limiter or
simulation-rate change was introduced.

The direct session now owns material initialization, scene transitions and
ordered primitive state. Native capabilities are explicit alpha blending and
RGBA texture modulation; alpha stipple is disabled by this native policy rather
than claimed as an observed historical HAL. The source mode selector derives
blend pairs; native initial texture binding is0 and depth-write is1, while the
original initial state disables depth tests. The original resource handle,
registration index, logical binding token and GPU image are distinct identities.
TEX registration indices are mirrored into the leased descriptor snapshot and
original logical memory without manufacturing a content revision.

Flat shading now selects the first vertex and affine UV interpolation follows
the material perspective flag. Keyed texels are discarded before vertex alpha
modulation, so low-alpha keyed effects remain valid. Focused native pixel tests
cover these paths with optimized and sanitized builds (0 and4 samples on this
Mesa driver); explicit unsupported sample requests remain failures. This is
component evidence, not original hardware rasterization parity.

Linked textured callbacks `498430/498440/49A668/49A678` now have a direct original
comparison:32,768 cases and105,298 ordered material events pass both optimized
and ASan/UBSan runs. This corrected a real ordering distinction: the lit family
changes blend and key state before flat shade, while the fullbright family
changes shade first. Their vertex alpha is retained even when the global
opacity switch is off because keyed textures may independently enable blending.
The same oracle compares linked positions, UVs and packed colour. Evidence:
`local/stage3/linked-textured-original{,-asan}.json`.

The indexed UV domain was corrected using original upload scale
`width/(255*atlas_width)`, which becomes1/255 for individually owned native
images. The optimized original oracle passes8,192 cases/146,216 vertices.
Previous fixtures that arbitrarily supplied1/65535 to the registration record
were insufficient proof of the live upload contract.

Private direct-native flight now runs through loading, steering, firing,
pause/resume and clean window close. The original loader only registers TEX
metadata; native decoding/upload now happens on first draw. This avoids rejecting
the malformed but unused `domestar` descriptor during registration. Strict
validation remains at use. The final general-polygon callback is implemented,
bringing the guarded primitive inventory to45/45. This is source coverage,
not proof that every campaign path has executed.

`local/stage3/native-session-flight-accept-02/` records a47-second640×480
native mission regression, normal exit0 and hardware-free isolated stereo audio
(3.53 million nonzero samples). The original simulation clock remained unchanged
through pause and resumed afterward. A zero-height HUD quad found during the
first flight attempt is an original no-draw case, now preserved for49D0B4 and
49DA44; optimized and sanitized original-body comparisons include those cases.
The apparent menu-glyph orientation issue also occurs in the reference build
and original artwork; no unsupported flip was introduced.

The original indexed-depth family can use a positive depth bias of150625.
The earlier32767 native validation domain rejected this valid source case. The
native domain now covers positive signed32-bit depths, with8,192 cases and
146,216 vertices checked against original output including the larger bias.
It remains a native projection mapping, not historical device rasterization
certification.

## N028 — native enhancements and selected-resolution acceptance (in progress)

The native SMAA module uses pinned MIT-licensed upstream shaders and lookup data,
with direct owned OpenGL passes. Gameplay→frontend→gameplay pixel tests prove
that menu AA remains off and gameplay AA returns. Exact2× RGB8/depth24 allocation
and material pixels pass on the host Intel Iris Xe GPU. Xvfb software GL rounds
that allocation to4× and is correctly rejected for2× gameplay. See NATIVE-SMAA.md
and `local/stage3/material-pixels-host-2.txt`; no wrapper or vkBasalt is used.

Native frontend command reuse preserves ordered draws, original highlight pulse,
shortened lists and texture-update ordering. Optimized and ASan/UBSan pixel
checks pass; presentations and reused draw counts remain distinct. See
NATIVE-FRONTEND-CACHE.md. Native SDL controller/rebinding support is implemented
and virtual-device tests pass; physical device behavior requires a user test
if that optional, default-disabled feature is used.

The C036 optional same-size resource-ID override loader is ported at the actual
completed resource-load seam47FAE6. It retains the closed catalog, original
identity/CRC/relocation guards, atomic invalid-pack fallback and default-disabled
choice. No new font artwork is supplied. Parser, source-integration idempotency,
identity gates and every truncation length pass; see NATIVE-RESOURCE-OVERRIDES.md.

Ordinary `Renderer=opengl` selection is wired while the installed choice remains
reference pending acceptance. Native aspect selection validates matching logical
scene dimensions and letterboxes the output; frontend remains4:3. Unsupported
16-bit native output fails explicitly. The prior TextureFiltering key is retained
as retired; native TextureFilterMode selects the actual sampler. Configuration
edits and original campaign saves are preserved.

A full shared build passes82 tests. Actual selected3200×2000 gameplay exposed a
missing dimension hook: the large output window alone did not change the original
640×480 scene. Dimension selection is being bound at the two source mission
setup calls, including all five copies of one site. Generated native calls use
a placeholder return address, so stack-based caller identification is invalid.
The corrected source callsites now produce actual3200×2000 native gameplay,
Hor+ focal1917 and exact2× MSAA on Intel Iris Xe. Both private Wayland and X11
49-second probes pass with original stereo audio and copied saves. The X11 log
records `phase=game logical=3200x2000 drawable=3200x2000 samples=2`, with memory
about428MiB late in that bounded run. Frame22 is RGB output with more than256
colours; the source indexed textures themselves remain authentic. Evidence:
`local/stage3/native-wayland-highres-msaa-03/`,
`local/stage3/native-gamescope-x11-highres-02/`, and
`local/stage3/native-fullcolour-capture.json`.

Longer lifecycle, optimized-build, clean-regeneration and optional C060 shadow
checks remain in progress. This entry is not a completed Stage3 handoff.

## N029 — frontend ownership and final lifecycle corrections (in progress)

The first high-resolution gameplay captures were correct, but full-size menu
captures exposed a separate regression: logical menus had also become3200×2000,
leaving their original640×480 content in the upper-left. The two shared mode
setup calls run for both phases. An initial selected-mode-index discriminator
was rejected after tracing the same index3 in both transitions. Pinned original
callers457E33 (game request) and42848E (frontend return) now carry explicit
ownership into dimension selection. A component case covers game index0 and
frontend index3, so numeric mode values cannot accidentally choose the phase.

`local/stage3/native-mode-owner-accept-01/` proves full-size logical640 menus
and3200×2000/MSAA2 flight. Returning to frontend640 exposed an unregistered
sprite after renderer reinitialization. That run aborted and is not lifecycle
acceptance; the resource-registration lifetime is being repaired before handoff.
Its bounded optimized flight intervals recorded roughly40–55 completed
presentations/second at the chosen resolution, with mixed actions/camera states.
These are interval observations, not a controlled performance benchmark or a
minimum-frame-rate promise. The FPS overlay independently measures successful
swaps over half-second windows, while ten-second diagnostics report cumulative
counts; neither uses simulation ticks as its timebase.

The native C058 port now also skips presentation of an exactly repeated menu
command stream, waits4ms, and refreshes after one second or SDL expose/restore/
focus events. Changed pulse colours draw and present normally. The event watch
sets only an atomic request; all GL work remains on its owning thread. Hidden
Intel pixel checks verify exact image reuse, skipped swaps, expose and periodic
refresh, changed command lists and texture-update ordering. SMAA game/menu/menu/
game checks retain four submissions but three actual presentations and restore
gameplay AA. ASan/UBSan passes the updated cache/presentation fixture; leak
tracing is disabled for the driver fixture. Evidence:
`local/stage3/frontend-idle-host-2.txt`, `frontend-idle-asan-host.txt`,
and `smaa-idle-host.txt`. These are component checks, not desktop focus acceptance.

Optional C060 live testing found substantial unused work:1,367 receiver meshes
but119 exact visible player records. Mesh construction is now lazy at the exact
record, once per updated pose, retaining original update/queue calls. A separate
source review identified a16× depth-unit mismatch between absolute receiver
coordinates and original projected geometry. XY ratios alone looked plausible;
actual depth/occlusion needed correction. Final pixel and timing checks continue.

The current user's Mission2 save (SHA256525152239cb5813ff18f8fb98096f727a4603d1c3502797120f0e1656f87aea7),
CFG and INI are recorded in `local/stage3/pre-native-default-manifest.json`.
Private tests use copies. The normal renderer choice remains unchanged until
final acceptance. No original media, synced sources or system audio settings
were modified.

The optimized candidate217cce78 passes84/84 registered host tests with no skips.
Texture registration now follows the original2048-record array (index0 reserved),
the native TEX cache holds2048 records and the GPU registry has2303 usable slots
for TEX plus frontend/movie images. Bounds, stale-token rejection and1100
simultaneous GPU images are tested. This capacity correction does not substitute
for correct release on mission transitions. An optimized repeat-load probe
exposed a remaining lazy frontend sprite path that a Debug run did not reach;
that failure is being repaired before accepting lifecycle or changing defaults.

The current save contains two occupied slots. The original menu independently
shows slot2 at LevelCompleted2 with6/7 objectives,14 enemy kills,1 civilian kill
and72% hit ratio. Slot1 loads M2 and runs49seconds at3200×2000 with isolated
stereo audio. Loading slot2 instead aborts at native4A1CB4 because the original
allocator reuses a cached TEX address before flight. This is a newly found
resource-lifetime defect, not failed campaign progression by the user. Both
private runs used copies; original save hashes remain unchanged. The failure
and positive first-slot evidence are retained separately in
`evidence/stage3-current-save-interim.json`; final acceptance remains open.

The same optimized217cce78 executable using the original reference renderer
survived the identical private X11 flight/return sequence through70seconds,
showing the campaign menu at62/68seconds. This isolates the return fault to
the direct-native resource path. The run was ended by private compositor
cleanup, not a normal Quit: `local/stage3/reference-return-compare-01`.
The ordinary launcher now includes native renderer guard diagnostics in its
saved short crash summary, alongside the complete crash register/call trace.
The existing controlled-crash suite passes with the new summary regression.

The allocator-address repair now passes actual current-slot2 load and M3 flight
on optimizedd0e01274. The native cache clears a historical CPU-address mapping
only after a read-only OEM ownership check proves replacement with no lease;
it retains the old handle/GPU image for valid original slot users. Live/unknown
aliasing still fails. Focused optimized and ASan/UBSan tests pass. The49-second
Wayland flight has selector2,51objects/70events,3200×2000 RGB8/MSAA2 and3,764,250
nonzero isolated audio samples; no crash, owned cleanup complete. It ended with
compositor cleanup, not normal Quit. See `evidence/stage3-mission3-entry.json`.

A read-only shadow depth probe found scene depth1.0 at on-screen shadow triangle
centroids before submission, while shadow depth was0.99920–0.99931. The optional
shadow pass runs before receiver ground geometry, which can overwrite it. A
source-backed later world pass is being implemented; disabling depth testing
or adding arbitrary depth bias is not an accepted fix.

The retained per-handle image/token prototype survives the former return abort,
but visual acceptance failed: the campaign menu showed opaque green glyph
backgrounds, warm artwork and oversized FPS. Root inspected the actual log and
found `phase=game logical=640x480 samples=2` after the explicit frontend return.
The frame classifier used only5324AC bit0 even though that bit can remain set
in the campaign menu; the mode owner already identified frontend correctly.
The phase fix and transparent-glyph cause are being verified before acceptance.
This is why a normal exit or absence of a crash alone is insufficient.

The return-menu defect is now resolved at its source. Original494D84 calls
4A09D0 at494D93 on every frame, rebuilding the18-state device baseline from
current scene globals. The native path had done this only during494068 setup.
A mode changed outside an active frame therefore left stale additive ONE/ONE
blend factors, even though the menu's keyed texture decoded correctly: a
read-only histogram found transparent green texels and no opaque green texels.
The native frame now reapplies the original initializer projection, separately
from one-time capability selection. Logical texture0/depth-write1 remain
explicit native policy for states absent from that packet. Session regression
covers outside-frame mode changes and the frontend mode owner overriding a
stale5324AC bit. A private return capture now has transparent labels and selected
blue artwork: `local/stage3/native-return-frame-material-01`, frame62.

The optional shadow now snapshots bounded geometry at the exact player record
and submits at original458A44, after world geometry and before cockpit/HUD.
Same-frame readbacks prove a receiver footprint, without disabling depth tests
or changing bias: the chosen3200×2000/MSAA2 run darkened4,595 pixels with zero
brightened. Changed sample pixels persist through frame end. Frame/phase resets
and exact model/slot rechecks prevent stale geometry crossing a transition.
Final timing and repeated-load/normal-exit checks continue.

The Stage3 source/template renderer default is now OpenGL in preparation for
clean rebuilding. This does not overwrite the live INI: its existing reference
choice, save, CFG, startup state and application-menu file still match the
pre-migration manifest. The ordinary launcher migration follows final checks.

The full optimized host suite passes84/84 with no skips on9827d94a, followed
by14 hidden Intel GPU fixtures at exact2× MSAA. The broader manual suite caught
a shader regression outside the registered tests: diffuse tint had become
screen-linear despite the existing unequal-depth perspective-colour contract.
Perspective tint is restored; first-vertex flat tint and the independently
selected affine UV path remain. The non-square sprite test also sampled exactly
on nearest-filter texel boundaries, giving driver-dependent neighbouring texels.
Its fixture now assigns matching colours to those horizontal pairs, retaining
the independent coordinate oracle and checks of every output pixel. No game
texture, sampling mode, coordinate offset or tolerance was changed for that test.
The all-target build also required bounded guest-dispatch stubs in the synthetic
bridge fixtures after shadow frame hooks introduced the additional link path.
Clean-build candidate01 was interrupted before acceptance so corrected fixture
source can be regenerated from an empty directory. See
`evidence/stage3-renderer-component-final.json` and
`local/stage3/final-host-validation-02`.

The user explicitly confirmed the normal shortcut's Options click opens Options.
Identical synthetic clicks selected New Mission in both private reference/native
probes; no input semantics were changed on that basis. Optimized9827d94a now
passes mission/menu/mission lifecycle on X11 and Wayland. The latter also returns
to the main menu and exits through Quit Game with ExitProcess(0), followed by
complete private compositor/audio cleanup. No normal user game was running at
the pre-activation process check.

Clean candidate02 stopped before compiling because recomp_0025.c differed only
in loadout_spin.h include placement. The header contains declarations only, and
removing its sole include line made both files identical. The current generated
file was aligned with the deterministic fresh-lift ordering; no source/script
behavior changed. Candidate03 repeats the complete clean check. The previous
normal executable and INI are retained under local/stage3/pre-native-activation.

Final ordinary-launcher testing on newly compiled96642497 reached the original
weapon loadout but aborted during the scripted return sequence: unresolved
scheduler callback43B7C0 from40114C. This target is absent from both the prior
optimized9827d94a and the fresh executable, so it is not evidence of a compiler
regression. The original instructions exist under an incorrectly discovered
overlapping body, but require their own correctly decoded entry and dispatch
record. The crash logs and short summary were successfully saved under
local/play-runs/20261102-000123-v99gespg. Activation remains withheld while the
exact guarded callback integration and broader scheduler-target audit run.

Clean03 reproduced all178 generated files and the prepared snapshot, then built
all targets. Its suite failed the shadow integration fixture because that test
hardcoded the live local/baseline executable path, absent from a fresh directory.
The fixture now accepts GP_ORIGINAL_EXE; the clean runner supplies its already
hash-verified original input. Both explicit-input and normal local-path tests
pass. Three GPU tests were expected skips under SDL dummy. Clean03 is retained
as a failed attempt, not clean acceptance; the final repaired source will be
regenerated and compiled again.

The bounded scheduler audit distinguishes insertion401054 (stores input EAX at
node+0xC) from removal4010DC. All23 immediate insertion targets now have dispatch
entries. The shared42C9CD call receives431428 or431B78; both are dispatched.
The43B7C0 target has four distinct insertion sites and two removal references,
all now guarded by original instruction and callsite bytes. This is a bounded
static audit, not proof of dynamically computed callbacks in every mission.
Commit02efb84 restores the exact original447-instruction callback and adds a
registered regression requiring the real generated entry, bringing CTest to85.
The prior component, graphics and lifecycle proofs are retained with their exact
build identities; clean04 and the final actual-launcher rerun use repaired source.

The new callback CTest initially selected system Python, which lacks the pinned
Capstone dependency. Commit1719302 runs that test with the project .venv Python.
Clean04 was interrupted and retained when this test-only input changed; clean05
froze the complete repaired source. The subsequent user interruption stopped the
normal compiler before linking, while clean05 survived. On the user's request
to sign off, normal compilation resumed from its existing objects, and clean05
again reproduced all178 generated files before the fresh build. No final-source
activation or full-campaign claim was made from the interrupted attempt.

## Stage 3 final engineering acceptance — 2026-11-02

On the user's instruction to sign off, final source1719302 completed all gates.
Normal executable182e31e1 passed85/85 host CTests without skips and14 additional
Intel GPU fixtures at exact2× MSAA. Independent clean05 reproduced178 generated
files and the expected snapshot, built all targets and passed82 tests with3
expected dummy-display GPU skips,0 failures and no input/source drift.

The actual ordinary launcher with the exact activation candidate entered native
3200×2000/RGB8/MSAA2 Mission1 flight, returned to campaign frontend and exited
through original Quit Game/ExitProcess(0), with no crash log. The old loadout-back
sequence independently returned to the frontend and survived92seconds without
callback failure; it ended by private compositor cleanup. The first run provides
normal-exit evidence. Private nested audio recorded5,137,845 nonzero samples.
A15.8FPS capture under concurrent build load is not a desktop benchmark.

With no game process running, atomically activated the already-tested INI:
reference→opengl, refreshed comments, explicit disabled Shadows defaults.
All other parsed choices were preserved. User campaign save, original CFG,
prepared snapshot and desktop shortcut hashes are unchanged. The previous
binary/INI are backed up in local/stage3/pre-native-activation. The installed
ordinary launcher --check passed. No extra runtime/source changes were made
after final tests; only acceptance documents and curated evidence were finalized.

See STAGE3-ACCEPTANCE.md and evidence/stage3-signoff.json, plus final component,
ordinary-launcher and clean-build evidence. Campaign progression is the user's
testing; Windows implementation/testing is deferred. Optional device/craft cases
and broader hardware/performance retain their documented evidence boundaries.
The repository stays local-only; no remote publication or installer is implied.

## Graphics profile adjustment — 2026-11-02

At the user's request, disabled AA and AF in the live native INI and made the
two switches adjacent and plainly commented in both the live file and tracked
template. `ModernAA=off` disables gameplay MSAA/SMAA; `Anisotropy=1` disables
AF. `TextureFilterMode=bilinear` retains ordinary smoothing. The retained
`MSAASamples=2` only applies if AA is later switched to `msaa`.

The prior live INI is backed up in `local/stage3/pre-aa-af-off/`. Native config
validation and the ordinary launcher check mode pass with the new file. The
game executable, campaign save, original preferences, prepared snapshot and
shortcut were not changed. The prior Stage3 sign-off runtime remains evidence
for its exact earlier INI hash; no new gameplay/performance claim is made for
this settings-only change. See `evidence/graphics-aa-af-off.json`.

## Nearest filtering, dense-scene performance and graphics menu follow-up — 2026-11-02

At the user's request, the live INI and tracked template now put the three
graphics switches together: `ModernAA=off`, `Anisotropy=1` and
`TextureFilterMode=nearest`. Both files match; the prior live INI is retained
at `local/stage3/pre-nearest-filter/GPoliceNative.ini`. The native config check
and ordinary launcher check pass. This change removes bilinear filtering in the
direct GL texture sampler; `MipmappedFiltering=true` does not override nearest.

The user's ordinary desktop run in
`local/play-runs/20261102-084654-fmphqz1k/run.log` independently confirms the
reported slowdown. At 3200×2000, with AA samples zero and VSync off, a lighter
view sent about 2,200–2,800 draws per frame at 101–137 FPS. A sustained dense
city view sent 9,187 draws/17,891 triangles per frame at 26.8–28.5 FPS for
more than two minutes. This is not a controlled comparison against the earlier
wrapped Windows renderer or the exact same camera in a private run. The user's
chosen view distance and detail were preserved.

An opt-in `GP_RENDER_PERF=1` logger samples ten-second render intervals without
changing default behaviour. An isolated, silent 3200×2000 flight with nearest
filtering measured draw submission as the largest timed part of a light-view
frame. A depth/blend state-cache trial did not improve that run and was removed.
Packing each draw's vertices and indices into one staging upload reduced GL
draw-submission time at about 1,323 draws/frame from 3.36–3.46 ms to
2.02–2.03 ms, and the measured rate rose from 207–213 to 272–273 FPS in the
same private action sequence. Both recordings looked upward through the dome;
that result must not be presented as a city-view FPS result. The new upload
preserves vertex/index order and material/error checks, guards allocation
sizes and frees its staging buffer on renderer close. All 85 host CTests pass.
An additional down-pitch private flight entered a dark near-surface view with
about 1,100 draws/frame, so it also did not reproduce the user's 9,187-draw
city view. The ordinary launcher still needs a user city-view check for this
new build; neither 120 FPS nor a specific city gain is claimed.
See `evidence/native-performance-investigation.json` for build identities and
the remaining city-view measurement boundary.

The user's Graphics Options screenshot shows Filtering, Haze, Anti-Aliasing
and Lensflare as Unavailable. In the original menu, the native launch's
software-mode flag causes the draw and navigation paths to disable these rows;
hardware capability bits add further conditions. Merely painting the words as
available would leave navigation and GL behaviour disconnected. The wrapped
version reportedly greyed only Anti-Aliasing. Filtering works through the INI
but its original menu row is not yet connected to the native sampler. Haze and
Lensflare need effect and persistence verification before restoring their
controls. This is a discovered menu integration gap beyond the earlier bounded
Stage 3 sign-off; the graphics menu has not been represented as fixed.

## Microphone-directed stationary city and edge-clipping repair — 2026-11-02

Reviewed the user's 90.944-second `2026-11-02 09-16-39.mkv`, extracting only its
Mic stream locally with whisper.cpp. The spoken instructions require a new
Mission 1, no propulsion, and camera turns; the clip also identifies texture
squeezing at screen edges. The time-aligned review is in
`docs/VIDEO-AND-PERFORMANCE-20261102.md` and
`evidence/native-video-review-20261102.json`. Original media is untouched.

Reproduced the dense starting city with menu inputs only. The previous tested
build 5cb9f5dc measured 34.4 FPS / ~7,528 draws per frame in this private 3200×2000
run. A texture handle index removed repeated 2,048-entry scans. Checked grouped
geometry reads and one 16-byte material mirror write reduce repeated callbacks;
the original bounds/ownership checks remain. GPU geometry now commits only its
counted spans instead of clearing/copying capacity for 256 vertices per face.
Adjacent exact-compatible gameplay packets are combined in a bounded queue,
preserving order, depth/blend/fog/texture state and explicit mutation/readback/
suppression/frame flush boundaries. Logical packets and GL draws are separate
counters. There is no primitive sorting, detail/distance reduction, wrapper,
shader colour workaround or FOV change. A guest-reservation search experiment
was reverted because only 15 ranges were present and it showed no clear gain.

The exact same intermediate binary measured about 49.7 FPS with batching off
and 67.2–70.2 FPS with batching on. Final compact-decoder candidate 25c4b0f4
measured 82.8–83.9 FPS with coarse per-call timing enabled; an independent repeat
without that extra timing measured 77.3–80.9 FPS. About 7,500 logical packets
become 2,250 GL draws. These are private Intel Iris Xe/OpenGL measurements, not
a controlled comparison to the old Windows wrapper or a 120 FPS claim. The
remaining roughly 8.5 ms outside measured GL submission still includes original
scene work, checked geometry/material processing and native validation.

Both indexed and linked textured GPU paths now retain projected XY and let
homogeneous clipping interpolate UV/reciprocal depth. The exact OEM decoders
remain for differential tests. Analytic perspective-gradient pixel fixtures
cover left/right edges at 4:3 and 16:10; same-position camera-turn captures were
reviewed in both old and final builds. Traffic and vertical hover vary, so these
whole-game captures are not pixel-identical replays.

Final gates: 88/88 host CTests pass without skips using offscreen Mesa software
GL; actual private gameplay uses Intel hardware GL 4.6. Batch A/B pixels are
identical across transparency/order, texture lifecycle, readbacks, suppression,
lines, capacity splits, frame boundaries and deferred error/reopen checks.
Sanitized OEM indexed 8,192 cases / 146,216 vertices and linked 32,768 cases / 105,298
material-event checks pass. Compact GPU decoding passes ASan/UBSan. All 13
pinned framework patches verify; normal config and launcher check mode pass.

The final 166.8-second silent private run delivered all 34 actions, observed
headings 0/315/45 and pitches ±60 with fixed horizontal position, returned to
the frontend and exited via original ExitProcess(0). No crash log; all owned
audio/display processes cleaned up. Save/config/INI hashes are unchanged. The
ordinary G-Police Recomp shortcut targets the tested executable in build/.
Full hashes, raw interval records and runtime evidence are in
`evidence/native-city-performance-20261102.json`; rollback executable/INI are
in `local/perf-deep-20261102/baseline/`. Normal AA off / AF off/nearest choices,
controls, full detail and atmosphere distance are preserved.

Campaign progression remains user testing, Windows remains deferred with new
port notes, and the earlier original-menu availability gap remains open. No
remote publication or installer was created.


## 2026-11-02 — combat colour crash, keyed effects, further city throughput

Fixed the reported SIGABRT in the user's build 25c4b0f4/run
`local/play-runs/20261102-100534-d3oc5swq`. The OEM sprite instructions accept
full 32-bit colour words and shift/OR them into packed colour; rejecting values
over 255 was incorrect. Native sprites now preserve the original channel spill
and full-word blend comparison. Tinted sprites and direct quads use the same
semantics. UI material gates also compare the full alpha word separately from
its packed byte. Original-code oracles pass 2,048 sprite, 16,384 tinted sprite,
4,096 direct quad and 24,576 UI material cases. Pointer/geometry checks remain.

Reproduced and traced the reported blue effect squares to a keyed TEX palette
entry `(4,4,252,0)` under additive ONE/ONE blending, which ignores texture alpha.
Owned texture key metadata now reaches native material resolution. Keyed
additive draws use the existing texture-alpha cutout before fog/depth. Original
logical state, decoded palette RGB and source assets remain unchanged. A new
full decode/upload/material/draw pixel regression tests colour, nonblack fog,
depth occlusion, alpha 127, and genuine unkeyed blue. The cyan horizontal strip
seen during review was confirmed by the user as landing-pad animation; preserved.

Reduced repeated checked material/view/global reads without frame caching.
Added a bounded ordered geometry upload stream across material/texture changes;
all draws retain original order and state. Capacity, oversize, texture lifecycle,
readback, suppression, frame and teardown boundaries flush correctly. Four-way
batch/stream pixel comparisons pass, including capacity splits and error/reopen;
ASan/UBSan also pass. No resolution, detail, distance, FOV, or simulation changes.

Controlled private 3200x2000 city measurement this session: prior binary
66.6/68.8/69.3 FPS, same grouped-read candidate stream off 66.4/72.5/73.4,
stream on 85.7/91.3/93.7. Final release steady intervals 88.9/93.7/90.3/92.6.
GL submission dropped from about 4ms to 1ms/frame. Roughly one-third overall
improvement in this scene; not a Windows-wrapper comparison or 120FPS promise.
No heavy builds/tests ran during stationary measurements; traffic/hover vary.

Final binary SHA-256
`a493ae56b59e0dda12b538cbcb1cc0a1c8c19c083d6261fe82e55b59aed195eb`
is installed in build/ and used by the unchanged G-Police Recomp shortcut.
89/89 CTests, all 13 framework patches, config and launcher checks pass.
Exact-release silent private gameplay ran 166.9 seconds, delivered 40/40 inputs,
rendered repeated cannon fire/impacts, observed pause/resume, and exited via
original ExitProcess(0). No crash; all owned audio/display/game processes cleaned
up. User saves/config/INI hashes are unchanged. Temporary diagnostic code was
removed and the rebuilt normal binary matches the frozen tested release.

Detailed analysis/limitations: `docs/COMBAT-EFFECTS-PERFORMANCE-20261102.md`.
Hashes, raw intervals and capture/state evidence:
`evidence/native-combat-effects-20261102.json`.
Local rollback: `local/combat-fix-20261102/baseline/` (restores the known faults).
The exact enemy encounter was not replayed; campaign progression remains user
testing. Windows implementation/testing deferred; port notes updated. Earlier
graphics-menu availability integration remains separately open. Local-only work;
no remote publication or installer.

## 2026-11-02 — screen-edge correction and native baseline adoption

Reviewed and preserved the user's 24.284-second 3200×2000 recording
`2026-11-02 10-48-25.mkv`; its microphone stream is digitally silent. Frame and
media hashes are in `evidence/native-edge-video-20261102.json`.

Fixed remaining native flat/Gouraud/general-polygon viewport clamps while
retaining exact OEM decoder APIs for original-code comparisons. GPU submission
now preserves offscreen projected positions. Reached material tracing exposed
another cause: original state 4=0 selected affine UVs for varying-depth world
surfaces. An explicit projected-3D material adapter selects perspective-correct
UVs for all three textured 3D families while preserving the logical state and
ordinary UI/sprite policy. New full live-owner edge fixtures cover left/right
edges at 4:3/16:10; flat/Gouraud and general/widened-quad geometry regressions
also pass. A separate original-projection trace showed its sampled boundary
vertex correctly projects to x3199; no speculative upstream clamp or frustum
change was made. No detail, distance, FOV, culling or simulation reduction.

The complete final build passes 90/90 CTests. Sanitized OEM polygon comparisons
pass 24,576 cases / 603,614 vertices and general 49F330 passes 1,024 cases. All 13
framework patches and the normal configuration/launcher checks pass.
Final binary SHA-256:
`c92f6aee65f48a4180c0da2bdcac71bc5cb82310c8ccdcc57c76d13998e25efe`.
The user subsequently requested enhanced shadows, 2× AA and 4× AF for this build.
The live INI and tracked template now select shadows=true, MSAA 2, AF 4 and retain
nearest texture sampling; both hash to
`bb1996e8e36235e5901a8459ffa21b29e14195cc3c4e725280f4819e759486b0`.

The exact final release completed a 166.8-second silent private 3200×2000 X11/
Xwayland run with 67/67 inputs and 18 complete captures. It exercised camera
sweeps, a detached downward view, firing, pause/resume, frontend return and
original ExitProcess(0). The log confirms actual gameplay samples=2 and 999
matched enhanced-shadow mesh submissions. All owned audio/display/game
processes cleaned up; real stereo PCM stayed on the hardware-free sink. The
ordinary shortcut points to the matching tested build. User campaign save and
original CFG hashes remain unchanged; the INI changes were explicitly requested.
No new FPS improvement is claimed with this changed quality profile. The exact
user viewpoint and full campaign are not a replay acceptance result.

Native is now the sole development base. Copied and hash-verified 39 original
assets (681,809,699 bytes) into `local/oem-v1.19.2-game-data/`; all active asset
view links resolve there. The former view is preserved under
`local/edge-fix-20261102/data-view-before-native-base/`. No old mod, source media
or old launcher was changed/deleted. The current G-Police skill routing points
to this native repository; its pre-change copy is retained in the same local
experiment folder. Updated README, feature matrix, architecture, settings,
projection/material/geometry reports, testing, stage/handoff pointers and
Windows notes; dated historical identities remain intact.

The enhanced shadow was already natively implemented, not a missing port. The
remaining original-menu gap is Filtering/Haze/Lensflare availability and effect
control parity; native filtering/AA/AF work in the INI. Broader shadows/hardware
validation remains bounded; campaign progression is user-owned and Windows/
installers deferred. See `docs/NATIVE-BASELINE.md`,
`docs/EDGE-RENDERING-20261102.md` and
`evidence/native-edge-rendering-20261102.json`. Local-only commit, no publication.
Rollback executable/INI: `local/edge-fix-20261102/baseline/`, which also restores
the reported rendering faults and prior quality settings.

## 2026-11-02 — Native deferred-shadow suppression and near-black feather

Fixed the overlap reported by the user: enqueue-time suppression missed the
original shadow's later queue drain. Guarded source integration now wraps all
19 resolved `487988` draw callsites and suppresses only the exact prepared
player shadow, preserving original execution and failure fallback. Raised
opacity 210→250, strengthened core coverage and interpolated edge alpha across
triangles and clipping. Current Linux profile uses the tested appearance.

90/90 CTests and mesh/project/live ASan/UBSan pass. Private exact-binary Intel
OpenGL gameplay at 3200×2000 / actual MSAA2 completed 42 actions, eight captures,
pause/resume and ExitProcess(0), suppressing 8,952 original packets while
submitting 1,346 replacement meshes. The separate no-MSAA pixel fixture confirms
near-black core and soft edge; its Xvfb 2-sample request was rejected because
llvmpipe allocated 4. The actual Intel run verifies 2-sample operation. Saves,
original CFG and all live settings except requested opacity are preserved.

Binary `34a31f5652ab1e9b319c7b17567027dc0b46fd2c9895c32416b655986620f0e8`.
See `SHADOW-APPEARANCE-20261102.md` and
`evidence/native-shadow-appearance-20261102.json`. Rollback is under
`local/shadow-fix-20261102/baseline/`. Player-only, bounded Havoc live evidence;
user appearance acceptance, broader geometry/campaign and Windows remain open.

## 2026-11-02 — Native shadow/ship depth and tighter visible-surface shadow

Accepted the user's two screenshots as evidence of shadow/body overlap, building
overlap and moving fine seams. Native opaque world draws now write/test depth,
blends test without writing, and the cockpit starts its own overlay policy at
the original world-complete seam. GPU adapters normalize model-scaled depth
using the active saved transform (53E018+4A), retaining reference decoding.

Correct depth exposed collision/visible roof differences. The final native pass
collects bounded solid visible receivers, excludes the caster, and clips mask
cells directly against their triangles; resampling experiments that left gaps
are superseded. Continuous subpixel projection and shadow-only polygon offset
address joins/coplanar precision. The blur sigma is halved; opacity stays250.

Final binary `29e28a77a27b128257595a7f63edff069f8674bc425a2fb4979e4f5d049cca6b`
passes92/92 CTests, focused sanitizer checks and the private no-MSAA GPU pixel
fixture (near ship proxy remains in front of later building/shadow packets).
Final Intel MSAA2 roof run9 is a bounded37-second diagnostic; earlier run7
completed46 actions, eight captures, pause/resume and ExitProcess(0). User
saves/CFG/INIs are unchanged. Exact supplied close angles, broader geometry,
performance and Windows acceptance remain open. See `SHADOW-DEPTH-20261102.md`
and `evidence/native-shadow-depth-20261102.json`; backups and failed candidates
are retained under `local/shadow-depth-20261102/`.


## 2026-11-02 — Continuous hard player silhouette and F10

F10 now toggles both enhanced and original flat player shadows off/on, with
held-key/menu/focus guards and no saved-setting write. The user explicitly
requires vertical projection. Steep inclined receivers are eligible; perfectly
vertical walls remain parallel to downward rays, with no artificial wrapping.

The user rejected the initial unblurred65x65 mask as pixelated. It is superseded
by a continuous planar union of projected source triangles, with no raster
outline or alpha feather. Disjoint trapezoids preserve uniform near-black
opacity250 and are clipped directly to receiver planes. Existing captured
solid surfaces avoid redundant collision preparation; collision remains fallback.
Translation reuses the union, while craft/basis changes rebuild it.

Final binary `5a459feabefecc738f9e0cdd7bf044ed8371c8c101c7564a6ff14473e64f7b68`.
93-test suite plus focused exact-coverage/translation/slope/toggle checks and
silhouette/mesh sanitizers pass. GPU fixture:56 deep pixels, zero feather,
nearer geometry and scene depth preserved. Private Intel MSAA2 runs retain the
rejected coarse version, continuous-outline intermediate and final visible-first
candidate separately, each with ON/OFF/ON captures and silent audio/copied saves.
All live INIs/save/CFG preserved. Full findings, counters, limitations and hashes:
SHADOW-HARD-20261102.md and evidence/native-shadow-hard-20261102.json.
Rollback: local/shadow-hard-20261102/baseline/gpolice-native. User close views,
live steep-face crossings, overhang occlusion and Windows remain open.

## 2026-11-02 — Debug shortcut reassignment

The native Linux port now assigns F2 free camera, F3 HUD visibility and F4 session-only player-shadow toggle. These avoid the user's existing game bindings; camera speed brackets and keypad FOV stay as they are. F8/F9/F10 are released. The HUD path was verified in private cockpit and detached-camera runs before remapping. See `HOTKEYS-20261102.md` for final checks and preserved settings.


## 2026-11-02 — Allied, enemy and civilian vehicle shadows

The existing hard downward player pass is joined by an allegiance-independent
vehicle pass. Resolved archive identities cover 63 vehicle skins, city traffic
and additional vehicle bodies: 105 resource IDs, 102 distinct meshes and 1,588
archive locations. Live component poses and scales drive continuous silhouettes;
a bounded scene receiver collector, depth testing and world-complete submission
keep shadows on visible solid geometry and behind foreground hulls. Player-owned
parts are excluded from the additional pass. F4 toggles the complete effect.

94 CTests pass, including all source meshes in two poses and multi-caster lifetime,
deduplication, distant/contact receiver, scale and player-owner guards. ASan/UBSan
pass with LeakSanitizer disabled because of the tool's ptrace environment. Private
silent MSAA2 flights verify traffic submissions and F4 off/on. See
VEHICLE-SHADOWS-20261102.md and evidence/vehicle-shadows-20261102.json for exact
build/capture/cleanup evidence, bounded caches, source reproduction and limitations.
The normal native binary is rebuilt; user settings and saves remain preserved.
All-mission visual acceptance, offscreen casters, first-hit overhang occlusion,
performance guarantees and Windows remain unverified or outside this change.


## 2026-11-02 — Exact-output all-vehicle shadow optimization

Share player/scene receiver decoding, index the scene spatially, cache exact
source/pose silhouettes across instances, hash duplicate silhouette edges and
skip the unused player collision mask when visible receivers are available.
Hard opacity250 downward shadows and all caster/update/receiver eligibility are
preserved. Optional acceleration failures retain the original calculation.

95 CTests pass, including 612 source/pose/height comparisons against frozen
c2ecca2 implementations and identical output across 60 busy replay frames.
Measured shadow CPU preparation falls from 4.090 to 1.416 ms/frame (65.4%);
this is a CPU fixture, not a whole-game FPS claim. ASan/UBSan pass with leak
checking disabled. Private final MSAA2 flight confirms F4 off/on and completes
captures; its compositor aborts during forced cleanup, with no native child or
audio processes remaining. Normal-exit behavior is not established by that run.

The ordinary binary is rebuilt; INI/CFG hashes match their prechange manifest.
See SHADOW-OPTIMIZATION-20261102.md and evidence/shadow-optimization-20261102.json
for exact output, runtime, bounded memory, portability and rollback evidence.


## 2026-11-02 — Offscreen vehicle shadow continuity

The original visible-draw-only caster eligibility is superseded by model lifetime
tracking at47A2D8/47A2E4. Unseen OEM vehicle models resolve through resident or
unloaded archive identity without extra resource loads, refresh their current
poses through original47A59C, and contribute within the active draw distance when
their downward footprint reaches visible receiving geometry. Already drawn models
are deduplicated. The cache grows beyond256 contributing instances as required.
Hard opacity250, straight-down projection, F4 and exact receiver clipping remain.

96 CTests, registry/vehicle ASan/UBSan, generator reproduction and the previous
612 exact-output cases pass. Private final MSAA2 traffic captures show aircraft
shadows while the hulls are outside the view; trace samples add up to3 unseen
casters, with zero logged shadow build/overflow failures. F4 off/on works. The
targeted test compositor aborts during forced cleanup after captures, with all
owned children/audio removed; an earlier same-build flight cleans up with0.
Normal in-game exit and all-campaign inactive-model behavior remain unestablished.
See SHADOW-OFFSCREEN-20261102.md and evidence/shadow-offscreen-20261102.json.
Normal binary rebuilt, user settings/saves preserved; rollback source7d3d9bb.


## 2026-11-02 — Shadow receiving and geometry leakage

User screenshots establish geometry leakage and inconsistent smaller-vehicle
receiving. Replace slope-scaled decal offset with a constant one-unit depth
allowance; the old bias fails the new grazing-depth GPU regression. Capture
vehicle receivers with per-entity ownership, excluding the caster and attached
parts only. Exact first-hit clipping removes covered portions of lower collected
receivers. Keep hard opacity250, straight-down projection, selected distance/F4.

97 CTests, receiver ASan/UBSan and Intel MSAA2 pixel checks pass. The final private
silent traffic run completes F4 off/on captures, zero logged build/refinement
failures, compositor cleanup0 and no owned native/audio children. Ordinary binary
rebuilt; settings/saves preserved. Exact reported views remain user acceptance;
unsubmitted roof faces and cutouts are not recovered by the collected-surface
occlusion check. See SHADOW-RECEIVERS-20261102.md and its evidence JSON for scope,
hashes, bounded memory, earlier cleanup failure and rollback. GPU replacement,
Windows and installers remain deferred.

## 2026-11-02 — Documentation audit and required implementation guides

The user identified a documentation maintenance gap. Recent changes had dated
reports, but current entry points still contained old debug keys, visible-only
shadow descriptions, incomplete native activation language and historical
unintegrated renderer states. The audit inventoried the existing 89 Markdown
documents, reviewed affected current guidance against source and settings, and
corrected those contradictions without rewriting historical test outcomes.

[SHADOWS.md](SHADOWS.md) now provides a complete current implementation guide:
source-model and pose selection, offscreen lifetime tracking, geometric outlines,
receiving surfaces and ownership, first-hit clipping, world/cockpit layers,
CPU/GPU work, caches, capacity/failure behaviour, verification and recovery.
The [documentation index](README.md) provides direct routes and a complete
catalogue. Current controls, settings, material semantics, renderer guidance
and evidence pointers were reconciled; older reports have clear status notices.

The tracked [AGENTS.md](../AGENTS.md) and [documentation policy](DOCUMENTATION.md)
make detailed, readable implementation documentation part of completing every
change. The G-Police skill also routes future tasks to this rule. A journal entry
or evidence JSON alone does not satisfy it: maintainers must update the current
guide, affected instructions, evidence limits and links together.

This was documentation-only work. Link/source/consistency checks and the CTest
catalogue were inspected; gameplay, GPU fixtures and the 97-test suite were not
rerun. The executable, live settings, saved controls, tracked implementation and
conversation archives were preserved. See the
[audit report](DOCUMENTATION-AUDIT-20261102.md) and
[audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-bd528ee01d74) for the findings,
scope, checks and identities.

## 2026-11-02 — GPU stencil shadows and further optimization

The native default shadow path now uses GPU stencil coverage. Vertex/geometry
shaders transform and project cached source meshes, combine downward volumes
and remove portions blocked by higher collected receivers. Final compositing
replays original receiver depth; the player shares the vehicle manager and its
original flat projection remains suppressed. Exactly horizontal receiving sets
use a direct GPU projection fast path. Exact pose bounds are shared and reused
for offscreen selection. F2/F3/F4, hard vertical silhouettes, opacity, selected
draw distance, source detail and antialiasing remain intact.

The [implementation guide](SHADOWS.md) explains the CPU/GPU division, counted
stencil batches, owner filtering, receiver replay, precision corrections,
resources, failures and CPU fallback. The
[dated GPU report](SHADOW-GPU-20261102.md) records why the first prototype needed
further optimization and why reconstructed blocker depth was replaced with exact
receiver caps. The documentation index, architecture, renderer, baseline,
configuration, testing and Windows portability notes were updated together.

All 97 CTests pass, focused ASan/UBSan checks pass, and real GPU fixtures pass at
0/2/4 samples. Accepted two-run means reduce CPU shadow submission by 55.5% on
cached flat roads and 87.3% with changing vehicles on slopes; complete shadow
work including synchronization/resolve falls 43.8% and 63.9%, respectively.
These are bounded shadow workloads, not whole-game FPS gains or pixel-identical
output claims. A private 3200×2000/MSAA2 traffic session completes F4 off/on and
owned-process cleanup with no shadow errors. Supplied exact views, all overlaps,
unsubmitted blockers, campaign and Windows remain outside that acceptance.

Normal settings/saves are preserved. `GP_SHADOW_BACKEND=cpu` selects the retained
implementation; prechange binaries are under `local/shadow-gpu-stencil-20261102/baseline/`.
Exact hashes, the final comment-only rebuild comparison and raw artifact paths
are recorded in the [GPU evidence (reference)](HISTORICAL-REFERENCES.md#ref-ba610d24771c).

## 2026-11-02 — ordered single-sample smoke experiment, default-off decision

Implemented a full-resolution diffuse-smoke layer in the native Linux renderer,
with fingerprint-based original texture classification, consecutive ordered
groups, RGB8 background-preserving blending and exact MSAA edge replay. AA off,
2×/4× MSAA and SMAA retain their normal final processing. The
[implementation guide](SMOKE-PASS-20261102.md) explains the component flow,
ownership, fallback, resource lifetime, rejected prototypes and reproduction.

Both streamed and direct GPU fixtures match reference pixels exactly in all
four AA modes, including resize checks; texture updates revoke classification
and frontend draws bypass it. All 97 CTests pass with the feature off and on.
Shadow GPU fixtures pass on the opt-in MSAA attachments. The 26 source image
identities reproduce from the owned archives. The private weapon-impact trace
registered no catalogued smoke, so it supplies no actual smoke FPS claim.

Final whole-frame GPU means in the 3200×2000, 64-layer fixture are 30.01 ms
original versus 60.64 ms separate at 2× MSAA, and 29.87 versus 87.93 ms at 4×.
AA off and SMAA also regress. This fails the user's end-frame-rate priority: the
feature stays disabled by default and the previous normal executable is restored
and hash-verified. The frozen candidate remains separate for investigation.
The source and settings guides, architecture, baseline, test instructions, index
and Windows notes reflect this status. Exact identities, raw artifact paths,
cleanup and unchanged user configuration/save hashes are in the
[measurement record (reference)](HISTORICAL-REFERENCES.md#ref-6565f3305c55).


## 2026-11-02 — Native loadout background replacement

Implemented the supplied 1448×1086 weapon-loadout composite through the native
frontend image owner, matched to resource 1464 / IMG pcwr by its original CRC.
The fifth pack entry preserves all four earlier records and existing development
layers. Original weapon models, selection, descriptions, pulse and 4:3 layout
remain active; no gameplay or user settings changes. The native reader retains
four-image-pack compatibility and the new builder reproduces exact pixels.

Five focused CTests, extended corruption/compatibility checks and ASan/UBSan
passed (LeakSanitizer disabled due sandbox ptrace). Private silent 3200×2000
Mission 2 loadout verifies cannon/IR selection and aligned artwork; owned cleanup
passed after termination, not a normal-exit test. Installed exact tested binary
and pack, preserving configuration/saves and unrelated working-tree changes.
Full implementation, hashes, limitations and rollback are in
[NATIVE-PRESENTATION.md](NATIVE-PRESENTATION.md) and
[evidence/loadout-art-20261102.json (reference)](HISTORICAL-REFERENCES.md#ref-90ff97a45933).


## 2026-11-02 — Export original loading artwork

Located loading1–4 TEX/PAL/BMP resources in the native port's owned OEM archives.
Exported original 128×128 transparent parts, joined GP logo, separate LOADING
label and a clearly labelled combined editing preview. Decoded pixels match both
archive-group copies; no upscaling or installed-game changes. See the loading
export section of [NATIVE-PRESENTATION.md](NATIVE-PRESENTATION.md) and
`local/exports/loading-screen-20261102/README.md` for provenance and the unverified
full-viewport placement limit.


## 2026-11-02 — Restored native weapons editor and level selection

Restored the hidden ammunition editor as F5 in pause and level selection as F6
at the main menu. The editor shows all 17 original counters, keeps Cannon
read-only, bounds changes and commits only on Enter; Escape discards changes.
The chooser exposes 35 campaign, five training and six secret levels as pending
practice choices. New Mission uses the original briefing/loadout/loader, and
returning restores the prior campaign selection and continuation. Buffered
input is consumed through release so Apply/Cancel cannot activate the underlying
pause/menu action. The original keyboard-versus-mouse mode is preserved.

The [detailed guide](DEBUG-TOOLS.md) explains ownership, exact integration,
bounds, source regeneration, diagnostics, rollback and limits. All 99 CTests
pass, including new transaction/selector and 43-seam integration regressions.
The [validation record (reference)](HISTORICAL-REFERENCES.md#ref-706d2a877e95) identifies the
build, actual private gameplay checks and owned cleanup. Early black special
level captures were taken during the original mission-entry transition; delayed
captures verify the settled world. No renderer workaround or diagnostic draw
instrumentation remains. Normal settings and saves are preserved; full campaign,
every secret objective and Windows remain unverified.

## 2026-11-03 — Developer-screen shortcuts moved off function keys

The normal native build now uses B for the weapons editor while paused and L
for level selection at the main menu. The former F5/F6 keys no longer open
these screens. The checked live preset and original saved keyboard controls
leave B and L unassigned; existing Q/E strafe, bracket camera-speed controls,
F2/F3/F4 and editor navigation remain separate. Future user rebinding may
change that collision check.

The native scan-code checks and visible hints changed together. All 99 CTests
passed. A private 3200×2000 Linux gameplay run observed L opening the selector,
Mission 2 entry, F5 leaving Pause alone, B opening the editor, Cancel preserving
IR ammunition, Apply changing it from 10 to 11, and resumed flight. F6 left the
main menu alone. The ordinary INI and saved CFG hashes matched before and after;
the test used disposable saves and owned silent audio with complete cleanup.
See [the current guide](DEBUG-TOOLS.md) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-a808874d0cf3). The previous
[F5/F6 validation (reference)](HISTORICAL-REFERENCES.md#ref-706d2a877e95) remains historical;
physical user keyboard behaviour and Windows remain untested by this private run.

The [feature guide](DEBUG-TOOLS.md#what-came-from-the-original-game) now also
separates the inherited ammunition counters, hidden editor/helper and original
mission flow from the two newly drawn Linux panels and their native state logic.


## 2026-11-03 — selected campaign progression and restored demos

Campaign selections now become the real starting point at New Mission. The original
successful-result, Save and Continue paths own progression thereafter, including
when `[Debug] LevelSelection` is disabled. Special training/secret choices retain
isolation. R/P in pause expose the original hidden recording/playback restart paths
through new confirmation/browser panels and bounded native files. The documentation
explicitly distinguishes new UI/file/safety code from original game machinery and
records the user's requested controller/joystick capture follow-up.

The final build passes 102 CTests and the sanitized original campaign oracle.
The final private Mission 2 recording replays all 1,480 steps with matching comparison hashes,
including mouse and both strafe directions. The first candidate diverged at 4 seconds:
the original attract-camera random-state consumption was responsible, and native
player replay now skips that branch. Private Load Mission on the preceding build reaches
Mission 2 briefing from an existing copied save with the selector disabled.
Cleanup completes and normal INI/CFG/save hashes are unchanged. Objective completion
plus full Save-file write UI, all missions/devices, full world-state determinism and
Windows remain outside this acceptance. Exact hashes, per-build distinctions,
failures and cleanup records are in [the evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050).
See [campaign/weapon ownership](DEBUG-TOOLS.md), [demo implementation](DEMO-TOOLS.md)
and [testing procedure](TESTING.md).


## 2026-11-03: T time-stop with live camera tools

Implemented the user's requested time-stop on **T**, a currently unassigned
letter key. It freezes ordinary-flight simulation and scheduled events while
retaining F2 detachment, Space/up, left Ctrl/down, mouse look, keypad FOV and
F3 HUD/crosshair removal, with no camera/time-stop overlay text. T resumes;
Escape's pause menu nests without losing the frozen state. Held aircraft inputs
must release on resume, and mission teardown releases the clock owner.

The first private checks caught a real clock integration problem: the OEM main
loop calls resume every unpaused frame. Guarding all 36 copies of that call
preserves time-stop's last reference while allowing an Escape reference to drain.
The four ordinary simulation/event call sites are separately guarded; input and
rendering remain live. Demo capture/playback are excluded, and music and already
playing sound are not stopped. Full implementation, recovery and current controls
are documented in [Camera tools](CAMERA-TOOLS.md#time-stop), with exact observations
and binary identity in [timestop-20261103.json (reference)](HISTORICAL-REFERENCES.md#ref-e2471fdb5d32).

The final native build passed 103 CTests. Private Mission 2 gameplay verified a
fixed simulation clock/player/observed mission records while camera/FOV/HUD
controls worked, identical stationary pixels two seconds apart, nested Escape
pause and resume without catch-up. Normal INI, CFG and campaign-save hashes
were unchanged; all owned private processes/audio cleaned up. Existing unrelated
working-tree changes were preserved. Visible desktop, broad campaign and Windows
acceptance remain separate; no claim is made that these bounded checks cover them.

## 2026-11-03 — Continuous demo recording, playback transport and clean views

R now starts and stops recording during flight without pausing or restarting.
The fixed duration/step limits are removed, and common mission teardown saves an
active recording before closing, restarting or switching missions. Normal
campaign advancement and saving remain available while recording. Playback gains
a bottom bar with play/pause, five-second jumps and a draggable timeline; H hides
it and `[Demo] ShowControls` sets its initial visibility. C, mouse look, F2 free
camera and K/T playback pause remain available. Playback automatically hides the
HUD, cockpit and FPS, removes the old DEMO indicator, and restores the previous
HUD preference on exit.

The native journal reconstructs the mission history before an in-flight clip.
Streaming version-2 layout revision 5 stores action, scan, visibility-query and
outer animation events, while spectator controls own the displayed camera.
The original action, physics, event, animation and mission machinery remains in
use; the file format, journaling, UI, transport and spectator ownership are new.
The [current guide](DEMO-TOOLS.md) explains that boundary, storage/recovery,
controls and implementation, and retains both requested follow-ups: revisit
capture after controller/joystick improvements and add a visible Demo Playback
entry when the menus improve.

An earlier candidate replayed a long clip once but failed late rewind. Causal
tracing found that a stopped traffic car's orientation depended on the original
per-frame animation update; fast reconstruction omitted that update cadence and
later changed traffic avoidance and random calls. Journaling those animation
ticks and their visibility queries resolved the reproduced failure. The failed
candidates remain in [the dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53).

The final executable passed 104 CTests and focused address/undefined-behavior
checks. Private offscreen Mission 2 runs recorded and replayed 91.012 seconds,
verified mouse pause/scrub, Home/End and direct late rewind, and moved the camera
while the simulation clock/player position stayed fixed. Inspected captures show
automatic HUD/cockpit/FPS/DEMO removal and independent bar hiding. A separate
Quit Mission run automatically preserved a 6.042-second recording with no partial
file remaining. All owned processes/audio cleaned up, and normal INI/CFG/campaign
save hashes were unchanged. Full world-state equality, every mission/device and
Windows remain unverified; leak checking was unavailable under the process-tracing
sandbox. The earlier restart-based demo and time-stop entries above retain their
historical behavior and test counts.

## 2026-11-03 — Loading artwork in the original layout

Installed the supplied 1536×1024 loading artwork in the native Linux port. The
logo and LOADING label use separate source crops fitted into the original
640×480 layout, preserving their proportions and the original spacing within
the centred 4:3 viewport. The supplied PNG is unchanged; separate SVG crop views
and layout metadata remain with the development assets. The sixth pack record
adds loading artwork without changing the five earlier records.

The original loading routine assumed retained framebuffer content after its
first draw. Native frames clear that content, so later progress frames previously
lost the emblem. An explicit loading scope now submits the two cached source
regions with each loading frame and ends at the routine return. The original
progress bar, timing and resource transitions remain in place. See the
[presentation guide](NATIVE-PRESENTATION.md#loading-replacement-and-frame-lifetime--2026-11-03)
for source coordinates, fallback behavior and rollback instructions.

Nine focused CTests and art/owner address/undefined-behavior checks passed;
leak checking was disabled. The pack reproduces byte for byte. Private
3200×2000 captures show stable artwork across advancing progress, and the same
build reached city gameplay without a persistent loading image. Normal settings
and saves stayed unchanged; all owned test processes/audio cleaned up. The
installed executable matches the tested candidate. Full-campaign, Windows and
visible-desktop acceptance remain unverified. Capture identities and earlier
missed/failed probe attempts are retained in the
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-6bd3b49e448c).

## 2026-11-03 — Individual explosion debris shadows

Fixed fragment shadows reusing a complete vehicle silhouette. Original debris
retains the parent SHP resource but selects one polygon and a local pivot. The
catalogue now preserves 4,538 compact polygon meshes across its existing 102
distinct shapes. Visible fragment draws and offscreen collection resolve that
selector, apply the original pivot conversion and submit only the selected
geometry. The GPU keeps reusable immutable source buffers. Hard defaults,
opacity, projection direction and offscreen orientation behavior are preserved.

All 104 CTests passed on the final implementation, including visible-fragment
area and actual-height ceiling checks. Catalogue reproduction, guarded integration, caster
address/undefined-behavior checks and six private GPU pixel cases passed. The
initial 85-second private gameplay run produced no debris samples. A final
65-second run exercised 19 fragment models with one or two triangles each,
confirming the actual game draw path uses individual polygons. Both runs cleaned
up owned processes, with normal settings and eleven save/profile files unchanged.
Full temporal visual acceptance and unseen-debris gameplay coverage remain open. No
rendering-cost benchmark was run. See the updated [shadow guide](SHADOWS.md),
[implementation report](SHADOW-DEBRIS-20261103.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-5373c336713d).

## 2026-11-03 — INI shadow modes and relative distance

Added `[Shadows] Setting=0..5`, `DrawDistancePercent=0..100` and
`OpacityPercent=0..100`. Opacity defaults to 70%, preserving internal alpha 179;
the old 0–255 Opacity key migrates on read unless the new percentage is explicit. The live profile
and template retain all vehicles/debris at full selected range (5/100). Shorter
ranges use a smooth opacity fade in their final 15%, including vanilla mode,
without softening hard edges. Visible, unseen and player casters share the range;
extra offscreen animation also respects mode/range. Runtime civilian ownership
and selected polygon geometry distinguish traffic and debris without guessing
from model names. Legacy Enabled migration and F4 behavior are documented.

All 104 CTests, six private GPU pixel cases and targeted address/undefined-behavior
checks pass. Setting-3/50% private gameplay reached city views and F4 off/on with
clean shutdown. A second setting-5/100% run captured gameplay and projection
suppression but its private compositor aborted during teardown; it is not counted
as a clean shutdown pass. Eleven save/profile files and unrelated INI values were
preserved. No rendering-cost measurements were made. See the updated
[shadow guide](SHADOWS.md), [implementation record](SHADOW-SETTINGS-20261103.md)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-416a77f194f3).

## 2026-11-03 — Cockpit completion narrowed to the marked regions

The first wide-FOV candidate added broad shoulders that the user rejected. The
replacement follows the subsequently supplied six marked regions: two original
side braces, two original lower sill strips/walls, and four plain closure faces
beneath the two console edges. Both aircraft select the same interior resources.
There are no broad side wings, new instruments or central backing.

The separate candidate and packed Blender file preserve the original cockpit
geometry. FOV 100 / 3200×2000 private gameplay and the marked-region coverage
fixture verify the requested extent; original mesh reopen checks and targeted
sanitizers pass. A source-hook adjacency conflict found by the full regression
suite was corrected by keeping the existing shadow scope intact. The
[feature guide](COCKPIT-COMPLETION.md) explains the data flow and limits, and the
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-ee5371307a4b) identifies exact results.
Normal executable/settings remain unchanged. User appearance acceptance is
pending; Venom was established through shared resources, not separate gameplay.

## 2026-11-03 — Close the two marked cockpit brace joins

Matched only four supplement endpoints to the original centre frame to close
the user's newly marked hairline gaps. Outer endpoints, all lower panels,
original mesh data, colours and face count remain unchanged. Both focused
cockpit CTests pass. Blender reopen validation confirms exactly four changed
vertices and matching shared endpoints. The [current guide](COCKPIT-COMPLETION.md#two-small-brace-joins--follow-up-on-2026-11-03)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-510f35047dec) record this correction.
Normal build/settings remain unchanged.

## 2026-11-03 — Consistent live cockpit, neutral joins and bottom closures

The supplied recording used the old normal binary. A separate candidate still
revealed a real OEM selection difference: straight-ahead flight omitted original
pieces that pause drew, including the lower access panel. The normal build now
uses complete opaque cockpit submission in both states. The original lower
translucent sheet caused the pink seams; it is skipped while completion is on.
The four small console faces draw after the original bottom lip, closing the
notches while retaining the user's preferred paused appearance. The ten-face
geometry itself is unchanged; no side wings or details were invented.

All 109 CTests pass, and private FOV 100 / 16:10 tests cover city views, pause,
resume, glass isolation and the normal executable. User saves, settings and
launcher are preserved. The pre-update binary is retained for rollback. See the
[current guide](COCKPIT-COMPLETION.md) and [exact live evidence (reference)](HISTORICAL-REFERENCES.md#ref-239c394d08d5)
for build identities, packet/pixel comparisons, cleanup and verification limits.

## 2026-11-03 — close the remaining canopy brace hairline

Reproduced the user's right-brace seam during private banked flight and added a
small longitudinal underlap at the two mirrored joins. Only four supplemental
vertices move; the accepted lower cockpit and original meshes remain intact.
Rebuilt the normal executable, passed both focused checks, verified banked
flight and fixed-pose pause/resume, and updated/reopened the Blender package.
User files were preserved and private cleanup completed. See the
[current explanation](COCKPIT-COMPLETION.md#banked-canopy-hairline--follow-up-on-2026-11-03)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-3e5809fa4476).

## 2026-11-03 — Optional player collisions with civilian ships

Enabled normal player–civilian contact across all eight ambient collision
classes, reused the original mission-ship deflection/sound and matched contact
health rules while retaining civilian destruction/respawn ownership. The new
`[Gameplay] CivilianShipCollisions` switch defaults on; false restores the
original masks on restart. See the [implementation guide](SHIP-COLLISIONS.md),
[change evidence (reference)](HISTORICAL-REFERENCES.md#ref-b0f69007a5a1) and
[original-branch checks (reference)](HISTORICAL-REFERENCES.md#ref-36c036112ad1).
All 110 existing tests and the subsequently added original-branch test pass.
Private flight and cleanup pass; visible civilian collision acceptance remains
open. Source, settings and original assets were preserved outside this change.

## 2026-11-03 — Billboard resource investigation

Identified the two supplied billboard images, decoded their original indexed
artwork, traced fixed mesh/animation references and compared mission resource
tables and Dome model dependencies. Shared artwork is reused across levels,
with authored level-specific availability and geometry. The segmented boards
use eight UV slices. See [the investigation](BILLBOARDS-20261103.md) and
[resource census (reference)](HISTORICAL-REFERENCES.md#ref-edbd5f97128a). No gameplay launch or
runtime/settings/save changes were made; exact screenshot pose and broad
mission visibility remain outside this static investigation.

## 2026-11-03 — Extra raccoon picture in sumo billboard family

Added the exact supplied 64×64 artwork to native texture ownership, guarded by
the original sumo bitmap and four palettes. A shared game-clock schedule retains
the original animated image and gives the raccoon an additional six-second
interval. Confirmed original ATX timing/selection routines and pause-aware
clock; no archive or generated-OEM edits were needed. Full suite: 112 passes;
final targeted texture checks: four passes. Isolated gameplay runs use copied
saves and silent audio. User said they will check; broad visual acceptance remains
pending. See [guide](RACCOON-BILLBOARD.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-923bdaaf1e75).


## 2026-11-03 — Correct Mission 4 raccoon billboard recognition and orientation

The first implementation rejected most live sumo palettes despite exact bitmap
identity. Recognition now validates the descriptor and complete original bitmap,
allowing valid runtime palette changes and the static counterpart. A real
Mission 4 gate-side capture then exposed the unnecessary vertical row reversal;
the final upload preserves the supplied row order. The raccoon is visually
confirmed upright on the billboard to the right of the closed gate, with the
original sumo and other faces still present in the cycle. All 112 tests passed
for recognition, followed by the focused billboard test for final image data.
Private final gameplay/audio cleanup passed; settings, source image and original
archives remain preserved. Other missions and pause visual acceptance are not
claimed. See [the current guide](RACCOON-BILLBOARD.md) and
[correction evidence (reference)](HISTORICAL-REFERENCES.md#ref-716f5722371e).


## 2026-11-03 — Add Racc INI switch

Added `[Billboards] Racc=1` to the template and live native INI. `0` disables
the extra portrait and `1` enables him after restart; the parser fallback is 1.
The validated startup value passes through native session options to the existing
billboard selection gate. The diagnostic environment opt-out remains available
and cannot override an INI opt-out. Other user settings and saves are preserved.
See [the feature guide](RACCOON-BILLBOARD.md),
[native settings](NATIVE-CONFIG.md), and
[validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-922faa21f645).


## 2026-11-03 — Observe billboard transition defect in user recording

Reviewed the supplied 28.234-second video and timestamped frames. Around 6 seconds
sumo switches to raccoon without a panel turn; near 24 seconds he switches back
during the outgoing rotation. The native six-second image timer acts immediately
and independently of the rotating geometry. A proper correction must retain one
selection through a complete visible turn and switch while hidden; the physical
rotation phase still needs tracing. This was read-only diagnosis, with no game
code/configuration changes or runtime launch. See
[the current feature guide](RACCOON-BILLBOARD.md) and
[video evidence (reference)](HISTORICAL-REFERENCES.md#ref-01c7f15002b9).

## Haze, coloured horizon and Lensflare restored — 2026-11-03

The native capability query omitted the blending flag required by the original
startup and Graphics Setup. That omission cleared Haze and Lensflare even when
the CFG had them ON. Advertise supported blending and the original Haze
navigation capability while retaining mode 8 and INI ownership of filtering/AA.
The existing native polygon path now displays the original coloured horizon;
level RGB values and original camera/altitude handling are preserved, including
the ability to use red or other colours rather than a fixed olive replacement.
The user's two current GFX1 choices were backed up and enabled, with no other
CFG changes. All 112 CTests pass; private Mission 4 captures show the gradient
and private menu checks verify both toggles and OK persistence. Individual flare
source/occlusion and red-region visual acceptance remain unverified. See the
[implementation and recovery guide](HAZE-LENSFLARE.md) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-a985d4017414). Earlier ledger entries
calling these rows unavailable describe the pre-restoration build.


## 2026-11-04 — Preserve final reconstructed menu and interface lettering

Saved the final heavy metallic menu A–Z version 3 and the nine-face interface
font pack version 2 in `assets/fonts/`, with editable complete archives, smaller
TTF archives, previews and SHA-256 checksums. The menu revision rounds B's lower
bowl and counter, gives J a distinct returning hook and preserves the earlier
N gap; the user kept the fuller B. The interface review corrected Kim/Maz
letterforms, added 12 symbols and refined font spacing and provenance labels.
The independent visual reviews, artifact validation and separate rebuilds are
documented in the [current font guide](FONT-RECONSTRUCTIONS.md) and the review
records inside each archive. This saves source material for later tasks; the
current game rendering and user settings were not changed.

## 2026-11-04 — Menu font source and atlas repairs

Corrected editable interface sources and installed their derived runtime pack. Shared metrics replace per-glyph bitmap stretching; overlapping V/W cells retain a blank guard strip. The briefing T is connected and lowercase i is lighter. See [implementation and bounded validation](FONT-RECONSTRUCTIONS.md#font-repairs--2026-11-04-third-pass-superseded-placement) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-9000b07fdb4c). Previous archives and runtime pack remain recoverable.

## 2026-11-04 — Uniform font strokes and display consistency

Interface v4 replaces per-glyph ink stretching with common strokes applied after centreline fitting. Shared punctuation artwork, variable mission-digit cells and guarded baseline placement repair the remaining gaps and raised d. Independent review and a multi-resolution display matrix are recorded in [the guide](FONT-RECONSTRUCTIONS.md#uniform-strokes-and-shared-texture-cells--2026-11-04-fourth-pass) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-268db6f0c53b). Previous packs remain recoverable.

## HUD source study and phosphor review — 2026-11-04

Extracted the original HUD resources with palettes, storage flags, resource locators and hashes, then prepared scalable clean/phosphor artwork and exact representative reticle/weapon-bar calls from bounded original-code traces. This is a review-only package: the user required approval before replacement, excluded the cockpit, and rejected the four target-symbol reconstructions. Those candidates were removed; the cockpit and symbols remain original. The game was not launched, rebuilt or changed. See the [source study, reconstruction choices and limits](HUD-PHOSPHOR-REVIEW-20261104.md) and [review page (text)](design-reviews/hud-phosphor-review-v1/Browse.txt).

Follow-up: smoothed only aradar02 (7107) with a source-bounded elliptical arc and regenerated its clean/phosphor exports. The original fill colour and anchors are preserved. Other candidate assets and original extracts were hash-checked unchanged; this is still awaiting review, with no runtime replacement.
