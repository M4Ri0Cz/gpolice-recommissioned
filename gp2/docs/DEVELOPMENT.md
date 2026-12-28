# Weapons of Justice public development record

**27 December 2026 · GPed Windows E3.** Developer checks covered the three player roles, separate F5 window and cleanup, native road checks and actual Stills import. Independent QA passed startup, tooling and actual Stills import on `979540f`. See [the E3 acceptance scope](GPED-WINDOWS-E3.md#independent-acceptance).

**27 December 2026 · GPed Windows E2.** The actual Qt workspace passed the targeted project open/edit/history/save/reopen and native preview checks. Independent QA passed that workflow on `6127ae5`. See [the acceptance scope](GPED-WINDOWS-E2.md#independent-acceptance) for the subsequent basic completion, PlayHints fix and E3 Stills import, and [installed qualification](GPED-WINDOWS-E2.md#installed-windows-qualification) for D01/D02 and the scope of the final Beta 3 verdict.

**27 December 2026 · GPed Windows E1.** Windows project storage passed developer Unicode save and process-interruption recovery checks. See the [E1 guide](GPED-WINDOWS-E1.md). Independent QA is pending.

**27 December 2026 · GPed Windows E0.** The private Qt pilot renders via the existing preview DLL, verifies its six exports and exercises widget/context replacement. See the [E0 procedure and boundary](GPED-WINDOWS-E0.md). Independent QA is pending.

**27 December 2026 · Windows S3 candidate.** Private PAL cold/warm import, concurrent publication, failure and cancellation checks, and hidden native menu startup passed developer verification. See the [S3 implementation and evidence guide](WINDOWS-S3.md). Independent QA is pending.

## 27 December 2026 — GP2 Windows S2 native player

The Windows campaign now links through the accepted S1 services and has a
Unicode entry point and app-local runtime dependencies.
[Build, diagnostics and QA handoff](WINDOWS-S2.md).

## 26 December 2026 — I3-QA-01 graph relocation

The I3 checker now uses checkout-relative source identities.
[Relocation checks and preserved S2 gates](WINDOWS-I3-F9D396E.md#i3-qa-01--checker-relocation).

## 26 December 2026 — Windows I3 campaign graph

The local f9d396e integration isolates the Windows campaign from editor host
code and qualifies the new subtitle calls against S1.
[Graph, verification and S2 blockers](WINDOWS-I3-F9D396E.md).

<a id="presentation-20261226"></a>
## 26 December 2026 · HD artwork on both development branches

The `gped` and `beta-3` source now carries the production artwork, UI typefaces and icons. This supersedes the earlier December notes about missing packs and stand-in typefaces. Both English tracks remain included. The Beta 2 installer and its separate, optional sound packs are unchanged. The public update contains no remastered sound banks.

Using the same offline Mint SDK and Release settings as the installed players, we built the public source on x86-64 and i686. The resulting executables and presentation libraries matched the installed files byte for byte. SHA-256 follows.

- `gp2/build/woj-native-mission` — `4b3e19652e6d0664e24961748c6297f488a5457f27324e6348c1c8c0ee54b3a8`
- `gp2/build/WOJMonitor.bin` — `e9ad02326c3629e408f13a40d8744d58ac5094d55bf73ac1a904b7290d905290`
- `gp2/build/gped-player` — `dee55a3c9ecee617025d3497944e403286970a2b5c6c3dd10405e5284d27cd27`
- `gp2/build/gped-routes` — `a261929ea73bd568574d5473f5060e05b8d4ced0825b4156436abcc4fbb7696e`
- `gp2/build/libgped-preview.so` — `144786fc3efc57e332cc438de86fe07935365b48712bd124d5bc2b4562b36991`
- `gp2/build32/woj-native-mission` — `60bc26a6608ecbf3f1d9907318ec74080aa87d08b93c225fe50aca44c8e194ea`
- `gp2/build32/WOJMonitor.bin` — `e9ad02326c3629e408f13a40d8744d58ac5094d55bf73ac1a904b7290d905290`
- `gp2/build32/gped-player` — `98c8a39829404c52bb6d28657efe3666ca31b45ad6d48235eee18b115be94826`
- `gp2/build32/gped-routes` — `0395a855cca9962b9b03fbfbf52ac8d53f7417a801906cc86ea252d1eaa85a37`
- `gp2/build32/libgped-preview.so` — `e113e84bd3d56c85739116a74c1e0c0aa92ba18f51c9cbeb5414c1ba04a2aaa4`

Automated runs used private homes, XDG directories, configuration, cards and saves, Xvfb, Mesa software OpenGL and silent SDL audio. The clean visual export used original sound, 960 × 720 windowed, the tracked INI templates, HD instruments, Recommissioned menus and English captions enabled for the menu tests. Both game folders passed `sha256sum -c presentation.sha256` after disc preparation. The same run checked 58 unique files including the built expansion monitor. These comparisons concern the same renderer, inputs and settings. They do not cover other drivers or a full playthrough.

**Weapons of Justice.** We used the English European PAL SCES_016.25 disc (boot SHA-256 `8c89fea443bb78b28a403a2a88b7eb02efab3804b760fb46f7a7bb26847256cb`) and the English PC OEM 1.19.2 library. The [preparation commands](../README.md#prepare-your-game-libraries) reproduced all four cockpit descriptions, the cursor and the police mark. All twelve files in `tools/release-ui.sha256` passed. `./GPed --check-install` reported both libraries and Custom Player preview and stills support.

On each architecture we ran `./play --native --menu --config "$WOJ_CONFIG" --windowed --resolution 960x720 --controls-log "$HOME/controls.csv"`, replacing `--native` with `--32` for i686. The dispatch animation loaded 384 frames at 24 Hz. After at least 40 root-menu fields, SIGTERM ended both runs with status 0.

With the original template and the Beta 2 empty audio index, the same players ran `--mission 1 --replay "$HOME/flight.pad" --capture-dir "$HOME/.local/caps"` in place of the menu and control log. Replay steps were `run 20 0`, `snap start`, `run 70 1`, `snap before`, `run 45 1`, `snap middle`, `run 100 1`, `snap last`. Both reported remastered HUD lettering. SHA-256 matched the installed game for all four frames on each architecture. The [runtime guide](../../shared/PRESENTATION.md) explains placement and recovery.

<a id="source-20261226"></a>
## 26 December 2026 · GPed, Custom Player and campaign graphics

Both `gped` and `beta-3` carry the City library, floating tools, camera gestures, native preview and portable missions. See the [handbook](GPED.md) and [implementation guide](GPED-IMPLEMENTATION.md). The campaign player also includes the four effects levels, extended dome view and optional subtitle playback.

We built x86-64 Release with the [contributor fonts](../README.md#build-the-native-player) and `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` from `gp2`. We ran `cmake --build build --parallel 5 --target woj-native-mission` with all ten check targets. The following SHA-256 values identify this source build.

- `woj-native-mission` — `a15ad1d6170bb4d442b5ec0764d564bae6bf5aa58f7127ace8a3d5673a288ac1`
- `libgped-preview.so` — `19f9cdffdc8ca971a5a8880741e66e8d479a1af9e9831f5babed3b7204a242b9`
- `gped-player` — `262a6d38ece0397a69c3af452b2629f26623ff75ed018694afd12e57cc8ae3c5`
- `gped-routes` — `cc3e4dc91fe3cb7bf7f91bc3c82e96f6a30dfd5dbfe8c91460f7156ee7aefa6d`

All ten `woj-…-check` programs passed. The targets cover display, controls, save, frame pacing, frame interpolation, remaster effects, campaign profile, surface marks, presentation and surface. Display and presentation used separate temporary directories. Surface marks used `--golden ../shared/marks-golden.txt`.

The editor check used private home and configuration directories, Xvfb, dummy audio, the European PAL SCES_016.25 disc (boot SHA-256 `8c89fea443bb78b28a403a2a88b7eb02efab3804b760fb46f7a7bb26847256cb`) and English OEM 1.19.2 data with `gpolice-native` SHA-256 `178b152b564630e41964780cb9cace7eef8316ae15221f0f167b613be64d1fcb`. The first check detected the missing Havoc cockpit description. After supplying [locally prepared assets](../README.md#prepare-your-game-libraries), `./GPed --check-install` reported both libraries and preview and stills support in the Custom Player. Running `./GPed --check` on each of the eleven `examples/gped/*.gped` maps and the Night Shift project validated all eleven maps and both project missions. Both players passed `--gped-capabilities` and the campaign player accepted the private template with `--check-config`.

A separate `python3 -B verification/gped-custom-maps.py --flight` run exercised the x86-64 Custom Player in a private offscreen session with software rendering and dummy audio. Relay, orbital, walker, timer and Venom all passed at 640 × 480, windowed with blur disabled. Each replay sampled the start after 20 steps at input 0 and three more states after 70, 45 and 100 additional steps at input 1. These tests did not cover an interactive F5 session or a campaign flight.

Both public x86-64 players also ran with `GP_SUBTITLE_TRACE=1`, no pack override, a 960 × 720 window and `[Subtitles] Enabled = true` in private copies of their templates. GP1 (`178b152b564630e41964780cb9cace7eef8316ae15221f0f167b613be64d1fcb`) ran the benchmark input `section boot` → `menu 240000` → `sleep 500` → `section end` → `quit`. GP2 (`a15ad1d6170bb4d442b5ec0764d564bae6bf5aa58f7127ace8a3d5673a288ac1`) used `./play --native --menu --menu-page subtitles --config "$WOJ_CONFIG" --windowed --resolution 960x720` and received SIGTERM three seconds after startup reported enabled captions. Both exited with status 0. The [supplied English tracks](../../shared/SUBTITLE-PACK.md) loaded with 682 and 723 recordings respectively, Medium size, 75% opacity and speaker labels. This verified discovery and settings. Dialogue timing and complete campaign coverage were outside this check.

## 26 December 2026 — GP2-S1-QA-01 diagnostic path delta

Independent QA found that the S1 caller round-tripped a native Unicode basename
through a narrow path when deriving its crash log. It now appends an ASCII suffix
to the original native path via the same helper exercised by the real crash test.
Debug/Release delta checks passed exact ASCII/Unicode placement, retained configs,
bounded four-breadcrumb reports and open-error/empty-path stderr fallback. The
backend and other S1 services remain unchanged; original QA FAIL evidence stays.
[Correction, reproduction and delta limits](WINDOWS-PLATFORM.md#gp2-s1-qa-01--diagnostic-filename-correction).
Independent delta QA is pending; S2 is not activated.

## 26 December 2026 — Private Windows S1 platform contracts

Extended QA-passed S0 with Windows helper jobs, bounded asynchronous stdout,
cancellation and preflight; Unicode host paths and exclusive atomic persistence;
Win32 crash breadcrumbs; and context-local CRT/HUD dispatch. GP1 and GP2 now use
the same small C GL resolver, and both titles retain the existing immutable file
mapper. GP2-only host adapters stay under its platform directory. Debug/Release
contracts and narrow GP1 regression passed; full native linking, Linux execution,
data preparation and gameplay are not claimed. S2 requires separate approval.
[Ownership, operation, reproduction and limits](WINDOWS-PLATFORM.md).

## 26 December 2026 — Private Windows S0 build graph

Starting at Windows `ef2cd2e` / upstream `1002ef5`, added independent GP2 Windows
presets and direct SDL2/FreeType/zlib manifest. Explicit editor/reference options
preserve the Linux defaults while removing those targets in native Windows
presets. Reused the contributor font generator, staged only the canonical pinned
extension, and added real generated-input/File API checks plus seven deferred
native CTest registrations. Developer Debug/Release S0 checks and narrow GP1
preservation checks passed. Native compilation still fails at original POSIX
environment calls in the CRT monitor; no S1 repair or gameplay was attempted.
[Design, reproduction and limits](WINDOWS.md).

<a id="beta-3-20261218b"></a>
<a id="hd-presentation-default-20261218"></a>
<a id="disc-folder-20261218"></a>
<a id="tidy-20261218"></a>
## 18 December 2026, later · HD presentation with a fallback, G-Police's disc folder and a source tidy

The `beta-3` branch carries this work. It is not a release; `main` still holds the Beta 2 source.

* **HD presentation by default, greyed out where it cannot be shown.** The user asked for the HD HUD, the CRT and the remastered backgrounds to stay the default unless files are missing or the system cannot display them, and for such choices to be greyed out. The defaults were already HD: `display::Settings` and the [template](../config/GPoliceWOJ.ini) set `[CRT] Enabled`, `[Graphics] HDMenuFonts`, `[HUD] HDFonts` and `[HUD] HDInstruments` to `true`; Low, Medium, High and Extreme set all four, with the CRT only where OpenGL 3.0 post-processing is available (HD 4:3 otherwise, as before); Original sets all four to `false`; `./play --legacy` keeps the PlayStation look. What changed is what happens when something is missing:

  | Choice | Needs | How it is detected | Line under the list | Shown instead |
  | --- | --- | --- | --- | --- |
  | HUD → HD | `fonts.bin` in the mission folder | the renderer's font load | HD fonts missing: run ./play to prepare them | the original HUD: PlayStation instruments and lettering |
  | Menus → HD 4:3 | `fonts.bin` and the five pictures of `.local/ui/menu-scenes-v1` | the font load; each picture's size, signature and number; its pixel checksum when drawn | HD fonts missing: …, or Menu art missing (or damaged): menu-scenes-v1 | Original menus |
  | Menus → Recommissioned | those, `WOJMonitor.bin` beside the player and OpenGL 3.0 | the pack's size, signature, dimensions and recorded checksum; the renderer tier | Monitor pack missing (or damaged): WOJMonitor.bin, or Recommissioned needs OpenGL 3.0 | HD 4:3, or Original menus |

  The INI keeps the saved switches. The game settles what to show at start-up, after each renderer opens and after each save, and logs one line per row that shows less, for example `[presentation] Menus = Recommissioned shows HD 4:3 menus: Monitor pack missing: WOJMonitor.bin`. **Faults fixed:** a missing `WOJMonitor.bin` stopped the game at start-up ("Missing or damaged CRT artwork …"); a missing `fonts.bin` drew the HD instruments with PlayStation lettering; missing menu pictures put the PlayStation pictures with the HD lettering inside the monitor, and a picture with a bad checksum fell back alone among HD ones. **Code:** [presentation.cpp](../native/mission/presentation.cpp) and `.hpp` settle the choices; `main.cpp` logs them, `graphics_menu.cpp` and `graphics_page.cpp` grey them out and draw the line, `frontend.cpp` turns the HD menus off when a picture fails its checksum, and `crt/monitor.cpp` turns the CRT off when its pack fails to load. The first game made the same change ([its entry](../../gp1/docs/DEVELOPMENT.md#hd-presentation-default-20261218)). **Graphics-feature rule:** point 2; a choice that cannot be shown is greyed out with its reason, the game runs with the setting a player would get there and logs why, and every fallback is an existing style.
  - **Checked by the maintainers** on their own media (disc PAL SCES-01625), with a private home, cards and saves, Xvfb or offscreen video and silent audio: the new check [woj-presentation-check](../native/mission/tests/presentation.cpp) passed 82 of 82 on x86-64 and i686, and the other check programs gave their earlier results. With every pack present the HUD views and five menu pages were identical before and after, apart from the blinking title prompt and the turning craft of the briefing page, which differ between any two runs; each fallback matched, pixel for pixel, the style it falls to, also at `OpenGLVersion = 2.1`. No run changed its INI.
  - **In a build from this repository** the monitor pack is absent, since its master picture is private artwork, so Recommissioned is greyed out and the menus show HD 4:3 with the menu pictures and the original menus without them.
  - **Not checked:** the Graphics Setup page with a greyed row was not captured, the game was not played by hand, and no i686 picture was taken. A menu picture that fails its checksum while the menu runs shows its PlayStation picture inside the monitor for one frame before the flat menus.
* **G-Police's disc folder.** `tools/asset-quality.py`, `verification/gped-qualification.py` and GPed read G-Police's disc from `gp1/local/oem-disc`, the folder `scripts/import_disc.py` makes and the other public scripts read. GPed falls back to `local/oem-v1.19.2-game-data` when `oem-disc` is missing ([technical guide](GPED-IMPLEMENTATION.md#disc-folder-20261218), [handbook](GPED.md#installation-libraries-and-configuration), [G-Police's entry](../../gp1/docs/DEVELOPMENT.md#disc-folder-20261218)). No player changed.
* **Source tidy: nothing a player or GPed user sees changes.** The maintainers' 18 December audit removed unused code and imports and recorded what nothing runs: 33 unused imports in 18 GPed editor modules ([technical guide](GPED-IMPLEMENTATION.md#tidy-20261218), [handbook](GPED.md#tidy-20261218)), an unread constant and three imports in the tools, `waypoint_tick`, five accessors nothing calls, `text_width`, `bloom::to_string(Kind)`, two includes and unused variables in four check programs. The 102 identical check-program declarations in [CMakeLists.txt](../CMakeLists.txt) are now `woj_check(NAME SOURCE)`, and `woj-destruction-feedback-check`, `woj-destruction-feedback-render-check` and `woj-special-cannon-check` are no longer in the default build, like the other check programs. [.gitignore](../.gitignore) ignores `releases/`, where the Debian builder writes, and says which matching files the maintainers track on purpose. `native/mission/fps_glyphs.hpp` includes G-Police's glyph table from [shared/hud_glyphs.h](../../shared/hud_glyphs.h) inside its own namespace instead of keeping a copy, and [shared/README.md](../../shared/README.md) names the second use of G-Police's folder: `woj-display-check`'s gamma reference imports G-Police's `scripts/catalog_bloom_gamma.py`.
  - **Checked by the maintainers:** each removed function was in a dead-code list made by re-linking every program and had no other use; the configure snapshots before and after the `woj_check()` change were identical; both players, `libgped-preview.so` and `woj-frame-pacing-check` built byte for byte the same before and after the shared glyph table; the 25 check programs gave their earlier exit codes in both widths, ten of them passing with their counts; `verification/native-patrol.py --captures` gave nine pictures byte-identical to the baseline's; `GPed --check` validated all eleven examples, and `gped-blocks.py`, `gped-block-transfer.py`, `gped-custom-maps.py` and the GTK `gped-workspace.py` passed before and after. The Qt checks were not run on that desktop, which has no PySide6; the Qt edits remove import names only.
* **Public tree:** a copy of exactly the files of this update, built in a scratch folder on 18 December 2026, built every sequel and GPed target but the libretro host, `woj-mission` and the monitor pack (111 targets, 51 warnings). Its nine media-free checks passed, `woj-presentation-check` 82 of 82 among them. GPed checked its installation and all 11 sample maps, reading G-Police's disc from `gp1/local/oem-disc`, and `verification/gped-custom-maps.py` passed without flights. G-Police's results are in [its record](../../gp1/docs/DEVELOPMENT.md#beta-3-20261218b).

<a id="beta-3-20261218"></a>
<a id="missile-scorch-20261217"></a>
<a id="gped-tools-20261217"></a>
## 18 December 2026 · Missile scorches and GPed's editing tools

The `beta-3` branch carries this work. It is not a release; `main` still holds the Beta 2 source.

* **Missile scorch (17 December 2026).** At `[Graphics] Effects = low` and `medium`, a missile's or seeker's blast on a wall or street leaves a missile scorch: smaller and plainer than a bomb's, without patches or fires, sized from the explosion it starts ([surface_marks.cpp](../native/mission/surface_marks.cpp), [session.cpp](../native/mission/session.cpp), [remaster_effects.cpp](../native/mission/remaster_effects.cpp)). Hits on craft, a missile that has not armed, expired and pulse hits, and space leave none. Eight are kept at once, apart from the bombs' six, for 120 seconds, and they are never merged. The explosion stands over its scorch. The pattern and its cooling figures are in [`shared/`](../../shared/README.md), with two missile masks in `shared/marks-golden.txt`; the first game reads the same files ([its entry](../../gp1/docs/DEVELOPMENT.md#missile-scorch-20261217)). Original is unchanged.
* **GPed City construction (14 December 2026).** City documents of version 3 hold block recipes: placed blocks from either game's libraries, edited contents, roads, bridges, ramps and prefabs ([block_library.py](../editor/block_library.py), [block_link.py](../editor/block_link.py), [construction.py](../editor/construction.py), [qt_blocks.py](../editor/qt_blocks.py); [handbook](GPED.md#modular-construction), [technical guide](GPED-IMPLEMENTATION.md#modular-terrain)). The player reports `--gped-terrain-version 3`. New sample maps: [motorway-workshop](../examples/gped/motorway-workshop.gped) and [blackout-run](../examples/gped/blackout-run.gped).
* **GPed's Qt tools (15 to 17 December 2026).** A command registry with search and an explicit editing target ([qt_commands.py](../editor/qt_commands.py); [handbook](GPED.md#m1)); a map camera with four profiles ([qt_camera.py](../editor/qt_camera.py), [navigation.py](../editor/navigation.py); [handbook](GPED.md#m2)); precision handles and numeric transforms ([precision.py](../editor/precision.py), [qt_precision.py](../editor/qt_precision.py), [qt_handles.py](../editor/qt_handles.py); [handbook](GPED.md#m3)); rapid placement, duplication, alignment and measuring ([placement.py](../editor/placement.py), [qt_placement.py](../editor/qt_placement.py); [handbook](GPED.md#m4)); the City workshop ([city_workshop.py](../editor/city_workshop.py), [qt_city.py](../editor/qt_city.py); [handbook](GPED.md#m5)); mission and world tools with link review and test results tied to a revision ([qt_links.py](../editor/qt_links.py), [qt_world.py](../editor/qt_world.py), [qt_results.py](../editor/qt_results.py); [handbook](GPED.md#m6)); themes, display scaling, option buttons, floating windows and viewport order ([qt_theme.py](../editor/qt_theme.py), [qt_chrome.py](../editor/qt_chrome.py), [qt_panes.py](../editor/qt_panes.py), [view_colours.py](../editor/view_colours.py)); and a refinement pass on delays and recovery ([handbook](GPED.md#m65)). The [technical guide](GPED-IMPLEMENTATION.md) has a dated section for each.

**Checks.** Run by the maintainers on their own media, with a private home, XDG folders, settings and cards, offscreen video and dummy audio; disc PAL SCES-01625.
- **Missile scorch:** `woj-surface-marks-check --golden ../shared/marks-golden.txt` 61 of 61; `woj-remaster-effects-check` 50 of 50; `woj-marks-render-check` all 12 cases, among them the new `missile-14000`, which the build before the change fails as it should. At Original the blast, bolt, fall and marks stills and Story 1's stills were byte for byte the earlier build's; at Low and Medium only the missile case's 15 stills changed.
- **GPed:** each tool was checked when it was built with its program in `verification/` (`gped-blocks.py`, `gped-camera.py`, `gped-precision.py`, `gped-placement.py`, `gped-city.py`, `gped-mission.py`, `gped-themes.py`, `gped-interface.py`, `gped-panes.py`, `gped-float.py`, `gped-refine.py` and their helpers). Several of them say in their first line that they are run through the maintainers' private wrapper, which copies the inputs into a fresh private profile; that wrapper and the evidence they wrote are not in this repository.
- **Public tree:** in a copy of exactly the files in this update, the sequel's 110 native targets built (the player, GPed's preview library and the check and tool programs) and the media-free checks passed: display 909 of 909, controls 156 of 156, saves 27, frame pacing 31 of 31, frame interpolation 36 of 36, remastered effects 50 of 50, campaign profile 90 and surface marks 61 of 61. With the maintainers' game data, `verification/gped-custom-maps.py` without flights passed, `./GPed --check-install` reported both libraries and the combined player ready, and `./GPed --check` passed on each of the 11 sample maps, among them the two new ones. All 343 Python files of both games parse. GPed's window was not opened from this tree and no flight was flown from it.
- **Not checked:** a missile or seeker on a wall in flight, frame time with a missile scorch, the hands-on review of every GPed tool listed here, physical window-manager dragging, native Wayland and a release package.

<a id="shared-folder-20261217"></a>
<a id="effects-20261216"></a>
<a id="gped-browsers-20261214"></a>
<a id="gped-viewer-20261214"></a>
## 17 December 2026 · Shared folder, weapon effects, surface marks and GPed's model viewer

The `beta-3` branch carries this work. It is not a release; `main` still holds the Beta 2 source.

* **Shared folder (17 December 2026).** Code both games use now has one copy in the top-level [`shared/`](../../shared/README.md) folder: the crash host, the CRT geometry, the menu sight, the OpenGL version tiers, the read-only file mapping, the window MSAA formats, the settings layout and body face, the surface-mark rules and the pinned SMAA shader with its licence. `native/common/`, `third_party/smaa/`, `native/mission/crt/crt_presentation.h`, `native/mission/smaa_shader.inc`, `tools/embed-smaa.py` and `.gitattributes` are gone from this folder. Sources reach `shared/` by relative includes, [CMakeLists.txt](../CMakeLists.txt) includes `../shared/shared.cmake`, and `graphics.cpp` takes the SMAA shader text from `shared/smaa_shader.inc`, which `shared/embed-smaa.py` writes for both games. The settings title face and its script moved to the first game, which alone uses them. The [release builder](../tools/beta2/build.py) carries `shared/` ([builder notes](../tools/beta2/README.md)). The first game's [record](../../gp1/docs/DEVELOPMENT.md#shared-folder-20261217) has the full entry, and the [handbook](GPED.md#shared-folder) and [technical guide](GPED-IMPLEMENTATION.md#shared-graphics) say what a GPed source copy needs.
* **Weapon effects (16 December 2026).** `[Graphics] Effects = original|low|medium` and the Graphics Setup row **Effects** draw the weapon effects this game shares with the first game ([remaster_effects.cpp](../native/mission/remaster_effects.cpp), [configuration template](../config/GPoliceWOJ.ini)). Low uses the first game's remastered effects. Medium, the default, adds the first game's glare and cast light and needs OpenGL 3.0; where it is missing Graphics Setup greys Medium out and a saved `medium` runs as Low with a log line. In space, sparks and embers fly out, slow and fade instead of falling.
* **Bullet holes and burn marks (16 December 2026).** At Low and Medium cannon rounds, laser hits and the Vanguard Mk II and Cluster Bombs mark the texels of the walls and streets they hit ([surface_marks.cpp](../native/mission/surface_marks.cpp)); the patterns and cooling follow the rules in [`shared/`](../../shared/README.md), which the first game uses too. Cannon and laser hits stand on the surface where their mark lies.
* **GPed scenery and actor browsers and model viewer (14 December 2026).** Independent Scenery and Actor windows with **Dock** and **Pop out**, grouped sources, favourites, recent choices and thumbnails, and a textured 3D viewer ([asset_browser.py](../editor/asset_browser.py), [qt_assets.py](../editor/qt_assets.py), [gtk_assets.py](../editor/gtk_assets.py), [model_view.py](../editor/model_view.py); [handbook](GPED.md#browse-scenery-and-actors), [technical guide](GPED-IMPLEMENTATION.md#independent-asset-browsers)).

**Checks.** Run by the maintainers on their own media, with a private home, XDG folders, settings and cards, offscreen video and dummy audio; disc PAL SCES-01625.
- **Shared folder:** the player, `libgped-preview.so` and `WOJMonitor.bin` built from the commit before and after the move into one scratch tree were byte-identical on x86-64 and i686, so no frames were compared. All 110 check and tool targets built. The media-free checks passed on both architectures: display 909 of 909, controls 156 of 156, saves 27, frame pacing 31 of 31, frame interpolation 36 of 36, remastered effects 50 of 50, campaign profile 90, surface marks 56 of 56 (`woj-surface-marks-check --golden ../shared/marks-golden.txt`). On a multilib system the i686 toolchain file that `./build.sh --32` uses, `cmake/linux-i686.cmake`, built the i686 player and all 113 check, tool and preview targets, and the media-free checks gave the same results.
- **Effects and marks:** Story 1 flown to field 9,300 at Original, Low and Medium with `python3 -B verification/effects-compare.py` on both architectures: no OpenGL error, 24 marks laid and five hits standing on the surface; on x86-64 every still matched the earlier check flight. Frame times as in the [player guide](../README.md).
- **GPed:** the browser checks (`python3 -B gp2/verification/gped-model-view.py catalogue`, then `qt` and `gtk` under Xvfb at 1440 × 900, and Qt again at 150 %) recovered all 27,326 scenery sources of Relay shift from 1,966 headings, 61,938 material bindings and 634 actor templates, and exercised docking, thumbnails, the viewer and save and reopen with another tower source. `./GPed --check-install` passed, and `./GPed --check` passed all nine sample maps.
- **Not checked:** play by a person, Medium on a driver that greys it out, physical window-manager dragging of a browser, native Wayland and a release package.

<a id="gped-qt-20261214"></a>
<a id="gped-graphics-20261214"></a>
<a id="gped-install-20261214"></a>
<a id="gped-qt-installed-20261214"></a>
<a id="installed-campaign-missions"></a>
## 14 December 2026 · Integrated GPed workspace

The Qt 6 interface keeps the six tools on the left and the 3D, Plan, Side and Front views together. F5 launches the current draft inside 3D by default. The custom map library replaces the separate browser. Qt and GTK share the project format, graphics profiles and campaign readers. The GP1 Effects selector checks the installed template and disables Medium below OpenGL 3.0. See the [handbook](GPED.md) and [implementation](GPED-IMPLEMENTATION.md).

Built the 64-bit Linux sequel and preview from the public source using a contributor font. With game resources supplied separately, verified all nine sample maps and ran the [Qt regression](GPED-IMPLEMENTATION.md#qt-regression) on a private X11 display. Checks covered editing, four views, campaign events, graphics settings, live mission state, embedded play and restart. Separately verified the installed original campaigns reached startup in 64-bit and i686 builds and tested the GTK graphics and play workflow. These checks cover startup and short play sessions. Full campaigns, hardware coverage and installer upgrades remain open.

Earlier records below document the standalone browser before integration.

<a id="gped-combined-20261213"></a>

## 13 December 2026 · Combined GPed maps and standalone play

The `beta-3` branch carries this work. It is not a release; `main` still holds the Beta 2 source.

* **One map, both games.** GPed starts from one blank city or orbital sector and authors a portable mission (project format 2) with shared resources, vehicle handovers and custom objectives. A map can place the first game's PC scenery beside the sequel's actors. One instance of the Weapons of Justice native player runs the finished mission, so a handover keeps a single clock, collision world, objective state and active vehicle ([handbook](GPED.md), [technical guide](GPED-IMPLEMENTATION.md), [commands](GPED-COMMANDS.md)).
* **Custom Maps browser.** `./play --custom-maps` and `./GPed --maps` list portable `.gped` files, preview their briefing, equipment and objectives and start a private flight ([custom_browser.py](../editor/custom_browser.py)). Maps play apart from campaign progress.
* **Instruments.** On Auto, the Havoc and Venom fly with GP1-style instruments; GP2 can be chosen, and specialist vehicles keep their own HUD. The GP1 option is an adaptation using PC shield artwork and native readings. It does not reproduce the PC simulation or every original HUD element.
* **Setup.** The [setup script](../tools/beta2/setup.py) selects the editor only when both games are present. `--editor` requires both games and GPed; `--without-editor` keeps the custom browser and compiler and leaves out the authoring window.
* **Owners.** [custom_maps.py](../editor/custom_maps.py) checks availability, builds the blank environment, selects vehicle resources, validates objectives and writes the custom sidecars. [custom_ui.py](../editor/custom_ui.py) owns the New and Mission settings dialogs, and [catalogue.py](../editor/catalogue.py) collects resources from both libraries. [session.cpp](../native/mission/session.cpp) ties the compiled data to the simulation, instruments and replay reports.
* **Samples.** [Relay shift](../examples/gped/relay-shift.gped) and [Outer beacon](../examples/gped/outer-beacon.gped).

**Checks.** Media: the PC OEM v1.19.2 data and the English PAL disc SCES-01625. `python3 -B gp2/verification/gped-custom-maps.py --flight`, run from the repository root, passed on the 64-bit and 32-bit players. Each flight used a private home and XDG locations, a dedicated absolute settings file, private saves, offscreen SDL, dummy audio, software OpenGL, a 640 × 480 window and blur off. The input sequence was `run 20 0`, `snap start`, `run 70 1`, `snap before`, `run 45 1`, `snap middle`, `run 100 1`, `snap last`, and successful flights also ran the native no-input success tail.

| Replay | Observed |
| --- | --- |
| Relay shift | GP1 relay scenery, a deployed PAL aircraft with a scripted attack order and a Havoc using GP1-style instruments. After the handover, Rhino model 782 used its own HUD and received the depot waypoint. Objective 1 complete and 2 active at field 135; both complete at 235. Final result 1. |
| Outer beacon | Corsair model 953 with its own instruments in a sector without source scenery. Final result 1. |
| Raptor variant | An early success action did not end the mission. Model 3483 took over, kept the waypoint and finished both required tasks. |
| Timer | An optional failure and an early success request left the required task active at field 90. The two-second flag condition completed it by field 135 and the mission succeeded. |
| Venom | Model 3365 with GP1-style instruments, no objectives and no automatic victory. |

A player-only tree without the authoring modules refused authoring, and its browser and compiler played the same Relay shift file to success. The first game's player still reached its frontend, and the sequel still loaded an unmodified campaign mission with its original events and objectives. The version 1 sample projects still pass `GPed --check`.

**Not checked.** Packaging and a package installation from end to end, real upgrades and player-only installs. A real window manager, embedded gameplay in the editor, mouse capture, a controller, long missions and full campaign play. Sight lines blocked by buildings inside one region, and clearance over complex terrain.

<a id="beta-3-blur-shadows"></a>

## 11 December 2026 · Speed-scaled flight blur, Blur Intensity, cockpit shadows and hard shadow edges

The `beta-3` branch carries this work and replaces `performance-rewrite`. It is not a release; `main` still holds the Beta 2 source. Unlike the shadow rewrites below, these changes alter the picture on purpose, as options.

* **Remastered flight blur grows with speed.** **Options → Graphics Setup → Blur Mode → Remastered (Beta)** now blurs the world more the faster you fly. It keeps the cockpit sharp, and in third-person view the player's own craft too ([frontend_blur.cpp](../native/mission/frontend_blur.cpp), [shutter_shader.hpp](../native/mission/shutter_shader.hpp)). The first game uses the same technique.
* **Blur Intensity.** `[Graphics] BlurIntensity`, 10–100 with a default of 100, sets the length of the trails. 100 is twice the 10 December blur, which is now 50. The row follows Blur Mode in Graphics Setup and is greyed out unless Blur Mode is Remastered and post-processing is available. `./play --blur-intensity N` applies a value for one launch, and `--set-display` saves it ([display_config.cpp](../native/mission/display_config.cpp), [graphics_menu.cpp](../native/mission/graphics_menu.cpp), [play](../play), [template](../config/GPoliceWOJ.ini)).
* **Shadow names and cockpit shadows.** Graphics Setup names the shadow choices as the first game does: Off (0), Low (1 or 2), Medium (3), High (4) and Extreme (5). Medium and above also shade the inside of the cockpit, at the caster's real size, when a craft is above you. The cockpit's screens and lamps stay bright and glow in the bloom. `WOJ_COCKPIT_SHADOWS=off` turns off only the cockpit part for one launch ([shadows.cpp](../native/mission/shadows.cpp), [render.cpp](../native/mission/render.cpp), [bloom_catalog.cpp](../native/mission/bloom_catalog.cpp)).
* **Soft shadows retired.** Shadow edges are always hard. A visual review found that the unfinished feathering:
  * kept a hard but fainter outline;
  * faded with camera distance;
  * depended on resolution rather than height;
  * cost about four times as much as hard shadows.

  G-Police casts its shadows straight down by convention, and hard edges suit its look and technical limits better. `[Shadows] SoftnessPixels` (0–512 drawable pixels) now applies only with the hidden `EnableAbandonedSoftShadows = true`.

<a id="shadow-rewrites"></a>

## 10 December 2026 · Faster vehicle shadows and no stall on the first flight frame

The `performance-rewrite` branch carries this work. It is not a release; `main` still holds the Beta 2 source. Pictures are unchanged. *(11 December 2026: now on `beta-3`, which replaces `performance-rewrite`.)*

* **Vehicle shadows cost less CPU time.** The same three ideas as the first game's shadow work are adapted to [shadows.cpp](../native/mission/shadows.cpp).
  * Receiver capture stores one copy of each pose instead of two matrices per captured range, and finds its sources and range bounds through hash tables.
  * A per-frame index of receiver parts by map cell finds the parts each shadow can fall on.
  * On OpenGL 3.2 and later, shadows that do not overlap on screen are drawn as one group, one step at a time.
  * Every caster still tests the same parts in the same order, and every draw keeps its program, geometry and state.
* **i686.** The receiver index is on by default on x86-64 only. On i686 it costs more than it saves, because glibc's `floor` there has no single-instruction form. Two other i686 costs were found and removed: a 64-bit hash key narrowed to 32 bits, and a per-caster list of every part.
* **Comparison switches.** `WOJ_SHADOW_INDEX=off|on` and `WOJ_SHADOW_BATCH=off` reverse the index and the grouping, for comparison only. With `--frame-log FILE.csv`, five `shadow_*` columns count each frame's shadow work.
* **Stale OpenGL errors.** The shadow pass now ignores OpenGL errors left by earlier drawing. On SDL's offscreen video driver, the loading screen's `glDrawBuffer(GL_FRONT)` left one that switched shadows off. A player's normal window was not affected. The first game's [frame-rate gap assessment](../../gp1/docs/FRAMERATE-GAP-ASSESSMENT-20261209.md#woj-flights-without-shadows) carries a correction, because its Weapons of Justice reference flights ran without shadows for this reason.
* **First flight frame.** Remastered blur's shaders are now prepared during loading ([render.cpp](../native/mission/render.cpp), [main.cpp](../native/mission/main.cpp)). On a cold shader cache, after a driver update for example, the first flight frame took 373 ms through `./play`; it now takes 19 ms.

**Verification.** The comparisons used development players built from the development checkpoint `a35d2b3` with the checkpoint compiler: x86-64 `f560f6054014f93636b2d6aba92acdea54604034520bcdba5ad132cbb7b81576`, i686 `98b36b921e109f58883b523f1c038eeb03034027f6122b1825199d0662a729a9`. They used the European PAL SCES-01625 disc, a private home, configuration and saves, and silent audio. The workstation was a Ryzen 5 3600 with a GTX 1660 SUPER and NVIDIA 580.196.07.

* Back on Patrol at 1920 × 1080, uncapped, with `FrameQueue = 1`. Three flights each, alternating with the previous code:

  | Settings | x86-64 | i686 |
  | --- | --- | --- |
  | Shipped | +12.6 % (296.5–301.0 → 334.5–337.5 FPS) | +6.0 % (181.4–185.5 → 194.5–195.5 FPS) |
  | Motion blur off | +8.2 % | +6.0 % |

  Every section of the route was faster on both.
* Recorded patrol replays (144 and 42 snapshots) were byte-identical to the previous code for hard shadows, soft shadows and the OpenGL 3.1 projector, on both architectures, also with each switch reversed. MSAA images vary between runs of the previous code by the same amount.
* This public tree, with DejaVu Sans contributor fonts, built `woj-native-mission` with CMake Release on x86-64.

<a id="beta2-installer-revision"></a>

## 7 December 2026 · 0.2.0 Beta 2 Debian release

Package revision `0.2.0~beta.2-1` builds the players locally. The revised HUD compiles with FreeType 2.14.2, virtual controller attachment supports SDL 2.0.20, and the packaged tools support Python 3.10 and Pillow 9.0. The final package installed in a fresh Ubuntu 22.04 amd64 profile with both discs and sound packs. The installed launchers reached Mission 1 and Back on Patrol. GPed validated Gate Watch. The final Debian 12 i386 check resolved dependencies. Native i386 gameplay was tested on the earlier candidate. [Package hashes, environments and coverage](../verification/evidence/2026-12-07-0.2.0-beta.2.json)

Package inspection showed that the Games menu entry invokes the wrapper without arguments, which selects the main menu. The installed PAL image contains the films. The mission checks did not exercise startup playback. [Boot commands and first-use cache](../tools/beta2/README.md#startup-films)

## 6 December 2026 · Beta 2 package artwork

Development checkpoint `5efccbb` added checksum verification for the [twelve release artwork files](../tools/release-ui.sha256). A private packaging rehearsal verified all 260 ZIP members, the twelve SHA-256 values after extraction and all 77 resolution levels in the eleven still images. Missing and corrupt input tests both preserved the previous ZIP.

The packaged x86-64 player (SHA-256 `43b3a445ad06499a84c0e8f1981e15b2a3e35f028d7b81b2b1fcb47492dcd334`) and i686 player (`8eeab20cac2a859306e93341f9388272d886969213f03d5aa1c064a4aae1de57`) ran Back on Patrol with the European PAL SCES-01625 disc identified below. Both used private home, configuration and saves, a 960 × 720 Xvfb display, software OpenGL and silent audio. The flight command below used `--native` on x86-64 and `--32` on i686. With `run 10 0`, both finished at field 10 with hull 100 on the workstation.

## 6 December 2026 · Beta 2 source update

The public contributor tree is based on the local development checkpoint `b1d86c7`. It contains the native player, the PAL importers, GPed, and the tools that prepare local data. The contributor font helper uses a supplied TrueType font. CMake builds the monitor pack when the separately supplied illustration is available.

On x86-64 Linux, CMake Release built `woj-native-mission` and `woj-display-check` using DejaVu Sans for the contributor faces. The executable SHA-256 was `2e7f97fa5548d5af1331d40eedb395e8d553e1ac7b51c5edb5eef65b757ff20c` for the player and `274731989a4f48105539ef666ed2e616e97c2002234f331479e99702c5ae9555` for the fixture. The display fixture passed 775 of 775 checks. The [setup commands](../README.md) regenerated all four cockpit files from the PC OEM v1.19.2 resources and the European PAL SCES-01625 disc (BIN SHA-256 `d8ab752890a3f186a97f42758632c072606b6f63703c2c5a4e9ac70938d9b20d`). Each file matched the development copy byte for byte. GPed validated `examples/gped/gate-watch.gped`.

The flight smoke check used that disc, the existing prepared audio pack, a private HOME, XDG configuration, save directory, explicit INI, a 960 × 720 Xvfb display, software OpenGL and SDL dummy audio. From `gp2/`, the command was `./play --native --first-mission --replay "$run/neutral.pad" --config "$WOJ_CONFIG" --capture-dir "$run/captures"`. The pad contained `run 10 0`. It finished at field 10 in the cockpit with hull 100. The i686 build and full campaign were outside this source-export check.
