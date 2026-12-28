# Native testing and manual handover

The [Windows f9d396e developer handoff](WINDOWS-UPSTREAM-F9D396E.md) records
the I1–I2 build targets, private fixture results and independent QA limits.

<a id="presentation-20261226"></a>
**26 December 2026.** Run [the eight presentation and isolation tests](../BUILDING.md#menu-artwork-and-crt) after updating. The standalone test copies both archives and the decompressor so it can configure GP1 independently. The earlier notes on stand-in settings fonts refer to the previous public build. The supplied faces now match the development build.

**26 December 2026.** Use the [current player settings](../README.md) for Furthest, the four Effects levels and optional subtitles. Follow the [updated contributor steps](../BUILDING.md) for the generated tables. [Offline capture](DEMO-TOOLS.md) uses a separate replay table. Ordinary playback requires no capture variables.

The current Windows upstream-1002 integration and its validation scope are
[documented here](WINDOWS-UPSTREAM1002.md). Earlier Windows correction records
retain their named checkpoint; use the upstream helper contract for new lifts.


`windows-bench-pace` executes nine bounded scripted-clock cases against the
actual production pacing function, without SDL, a game process or hardware.
[Deadline-safe pacing and test commands](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing--13-december-2026).


The current `windows-light-projection-range` and
`windows-light-projection-integration` registrations execute upstream arithmetic
and three-unit generation regressions. They require a prepared owned lift; the
integration fixture reads scratch copies and does not change it. The Windows
build also runs upstream `--build` validation before compiling generated objects.
Earlier original-instruction/image evidence belongs to the
[historical Windows correction](LIGHT-STREAKS.md); it was not rerun here.

<a id="hd-presentation"></a>
## HD presentation defaults and fallback · 18 December 2026

**New CTest case `native-hd-presentation`** ([tests/hd_presentation.c](../tests/hd_presentation.c), target `hd-presentation-test`), so G-Police has 151 CTest cases. It needs no display, disc or pack: it writes small packs into a private temporary folder, with real headers and record tables and the picture areas left as holes, which the start-up check never reads. Its two arguments are the shipped `config/GPoliceNative.ini` and `config/GPoliceLegacy.ini`. It checks:

- the start-up check of each of the four packs: present (the menu pack with four or six pictures), missing, an empty file, a folder in its place, a wrong signature, an extra byte, a short file, the monitor's recorded checksum, and `GP_HUD_PHOSPHOR=0`;
- the defaults: the template and a first run give HD and Recommissioned, the USB profile Original and Original, and every preset on the modern and the legacy renderer (Low to Extreme give HD and Recommissioned, or HD and HD 4:3 on the legacy renderer);
- with the HUD pack missing, damaged or switched off: the HUD row greyed out with its line, the original HUD shown, `[HUD] Style = hd` kept through a preset and through `gp_config_store`, and HD shown again once the pack is back;
- with the monitor, menu or menu font pack missing: Recommissioned skipped or the row greyed out, the line, and the style shown (HD 4:3 or Original);
- Original chosen with every pack present: nothing greyed out and nothing changed;
- the legacy renderer, `OpenGLVersion = 2.1` and the automatic legacy fall-back: Recommissioned skipped with "Recommissioned needs the OpenGL 3.0+ renderer", HD 4:3 shown;
- a schema-1 profile: each switch turned off for the session, and the CRT always with the menu pictures.

Run it alone with `ctest -R native-hd-presentation` in a build folder. It prints "hd presentation: probe, defaults, grey-out, hints and fallback passed". **Results with this change:** x86-64 on the maintainers' desktop with a private Xvfb display, 151 of 151. `--compat32` in the private multilib image, 150 of 151: `packaging-installer`, added on 18 December, fails there because the image has no `flock` or `gzip`, and fails the same way at `25038d1`. `--compat32` on that desktop through `tools/with-i686`, 150 of 151: `native-mouse-original-hit-testing`, as [above](#ctest-eight-20261217) (no 32-bit C library). `native-hd-presentation` and `standalone-gp1-tree` passed on all three. [What it covers](GRAPHICS-MENU.md#hd-presentation) · [Results](DEVELOPMENT.md#hd-presentation-default-20261218)

*Public edition.* A build from this repository, checked on 18 December 2026, passed its 149 enabled cases on x86-64 and 148 of 149 as i686 in a multilib container, where `packaging-installer` cannot link `flock` and `gzip`; `native-hd-presentation` passed on both. `menu-fonts-pack` and `hud-phosphor-art` are disabled there, because the repository has no HUD or menu font pack ([record](DEVELOPMENT.md#beta-3-20261218b)).

<a id="unrun-20261218"></a>
## Programs and scripts that no automated check runs · 18 December 2026

The tidy audit of 18 December 2026 found G-Police test programs and scripts that neither CTest nor any script in the repository runs. The owner decided to keep every one of them and list them here. Each entry says what the item checks and how to run it by hand. Results are from the maintainers' hand run on 18 December 2026. No automated check runs any of them, so a later change can break one without notice.

<a id="packaging-installer"></a>
**Now in CTest: the installer tests.** [packaging/test_installer.py](../packaging/test_installer.py) had never been run by CTest. It is now the case `packaging-installer`, so G-Police has 150 CTest cases. Its nine tests cover disc image and cue detection, destination prompts and folder boundaries, locks, the `sudo` path for the default `/Games/G-Police`, save and settings retention on uninstall and on a failed reinstall, and the shell wrapper's `--help`, unknown options and `--check` dependency report. They work in temporary folders, patch `mkdir` and `sudo`, and write nothing to the home folder. A run with an empty private `HOME` and `TMPDIR` passed and left both folders empty. Run it alone with `python3 -B packaging/test_installer.py` from `gp1/`.

<a id="manual-fixtures"></a>
### Pixel fixtures outside the default build

These 15 fixtures are not in the default build since 18 December 2026; before that, every build compiled them. `gp_test_program(... MANUAL ...)` in `CMakeLists.txt` marks them. No script calls them by a build-folder path. The GPU checks (`scripts/check_*_gpu.py`), `scripts/verify_legacy_submission.py` and `scripts/build.sh` use other targets. Build one by name:

```sh
cmake --build build --target native-render-line-pixels-test
```

Most fixtures take one argument, the exact MSAA sample count (0, 2 or 4). Run them on an owned private display with [native_render_driver.py](../tests/native_render_driver.py). It starts its own Xvfb, runs the program at 0, 2 and 4 samples with software Mesa, and writes `results.json` to a new folder. Exit code 77 means the driver refused that exact sample count:

```sh
python3 tests/native_render_driver.py --xvfb /usr/bin/Xvfb --binary build/native-render-line-pixels-test --out .local/NEW-FOLDER
```

| Target | Source | What it checks | Described in | 18 December 2026 |
| --- | --- | --- | --- | --- |
| `native-render-pixels-test` | [native_render.c](../tests/native_render.c) | Direct OpenGL output: RGB8, depth, classified alpha, original indexed textures, cache replacement and leases, UV, tint, fog and opacity, clipped sprites | [NATIVE-RENDERER.md](NATIVE-RENDERER.md) | 0 and 4 pass; 2 refused |
| `native-render-session-test` | [native_render_session.c](../tests/native_render_session.c) | The real GL frame and cache lifecycle with bounded mock memory; does not boot the game | [NATIVE-RENDERER.md](NATIVE-RENDERER.md) | 0 and 4 pass; 2 refused |
| `native-render-line-pixels-test` | [native_render_line_pixels.c](../tests/native_render_line_pixels.c) | The four indexed and gradient line adapters through the GL backend | [NATIVE-LINES.md](NATIVE-LINES.md) | 0 and 4 pass; 2 refused |
| `native-render-rect-pixels-test` | [native_render_rect_pixels.c](../tests/native_render_rect_pixels.c) | Rectangles against independently specified output, within one quantisation step | [NATIVE-RECTANGLE.md](NATIVE-RECTANGLE.md) | 0 and 4 pass; 2 refused |
| `native-render-aux-pixels-test` | [native_render_aux_pixels.c](../tests/native_render_aux_pixels.c) | Gradient directions, cropped half alpha and the one-corner quad colour ramp | [NATIVE-AUX-PRIMITIVES.md](NATIVE-AUX-PRIMITIVES.md) | 0 and 4 pass; 2 refused |
| `native-render-material-pixels-test` | [native_render_material_pixels.c](../tests/native_render_material_pixels.c) | Additive blending, depth-writing and non-writing blended draws, alpha compositing | [NATIVE-MATERIAL.md](NATIVE-MATERIAL.md) | 0 and 4 pass; 2 refused |
| `native-sprite-storage-pixels-test` | [native_sprite_storage_pixels.c](../tests/native_sprite_storage_pixels.c) | Sprite storage: physical and logical sizes, six orientations, alpha, clipping and origin, the empty boot call | [NATIVE-SPRITE-STORAGE.md](NATIVE-SPRITE-STORAGE.md) | 0 and 4 pass; 2 refused |
| `native-tinted-sprite-pixels-test` | [native_tinted_sprite_pixels.c](../tests/native_tinted_sprite_pixels.c) | Tinted sprites: non-square textures, RGBA, keyed and general alpha, clipped source and viewport origin | [NATIVE-TINTED-SPRITE.md](NATIVE-TINTED-SPRITE.md) | 0 and 4 pass; 2 refused |
| `native-quad-family-pixels-test` | [native_quad_family_pixels.c](../tests/native_quad_family_pixels.c) | Direct and scaled quads: crop, alpha and key, scaled tint, framebuffer clipping | [NATIVE-QUAD-FAMILY.md](NATIVE-QUAD-FAMILY.md) | 0 and 4 pass; 2 refused |
| `native-movie-pixels-test` | [native_movie_pixels.c](../tests/native_movie_pixels.c) | The framebuffer handed to SDL around films: black boot frames, movie RGB, the menu after the intro | [NATIVE-MOVIES.md](NATIVE-MOVIES.md), [Startup presentation (reference)](HISTORICAL-REFERENCES.md#ref-80a58ac5617d) | 0 and 4 pass; 2 refused |
| `native-frontend-cache-pixels-test` | [native_frontend_cache_pixels.c](../tests/native_frontend_cache_pixels.c) | Frontend cache reuse, skipped swaps, refreshes, pulse and texture ordering | none | 0, 2 and 4 pass |
| `fps-overlay-pixels-test` | [fps_overlay_pixels.c](../tests/fps_overlay_pixels.c) | The FPS label's pixels and position; optional `samples width height` | [NATIVE-FPS.md](NATIVE-FPS.md) | 0 and 4 pass; 2 refused |
| `native-shadow-pixels-test` | [native_shadow_pixels.c](../tests/native_shadow_pixels.c) | Shadow darkening, depth and alpha, and that a shadow never shows through a closer surface | none | 0 and 4 pass when run directly. The runner stops at 2: the fixture asserts when the driver gives 4 samples for 2, where the others exit 77. The baseline commit `449db67` behaves the same |
| `graphics-renderer-update-test` | [graphics_renderer_update.c](../tests/graphics_renderer_update.c) | All 48 anti-aliasing and filter transitions, twice | [Expanded graphics menu](#expanded-graphics-menu--2026-11-07) | Fails at 0 samples under software Mesa (texture minification filter assertion), as does a build of `449db67`. Its section asks for the isolated GPU display; not run there |
| `legacy-submission-benchmark` | [legacy_submission_benchmark.c](../tests/legacy_submission_benchmark.c) | A synthetic legacy-submission benchmark that writes its 640 × 480 frame to the PPM named by its one argument; built with the legacy fixtures | [LEGACY-SUBMISSION-20261128.md (reference)](HISTORICAL-REFERENCES.md#ref-bc7df6ea1c8d), [LEGACY-HARDWARE.md (reference)](HISTORICAL-REFERENCES.md#ref-fe35ee0d8531) | Not run |

<a id="unwired-tests"></a>
### Test sources that CMake does not build

These eight sources date from 1 and 7 November 2026 and were never added to CTest. The three `controls_strafe_*` files cover the C055 strafe that commit `bdda780` replaced. Run them from `gp1/`, with a private `HOME`. `GPOLICE.EXE` is the owner's verified executable; `local/oem-disc/GPOLICE.EXE` is the default layout ([the disc layout (reference)](HISTORICAL-REFERENCES.md#ref-747f3fb84116)). Use `.venv/bin/python` where a script needs Unicorn or `pefile`.

| Source | What it checks | Run by hand | 18 December 2026 |
| --- | --- | --- | --- |
| [controls_strafe_motion.c](../tests/controls_strafe_motion.c) | Slide response, reversal, thrust and bank against rows captured from the PAL GAMEGYRO code | `cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc tests/controls_strafe_motion.c -lm -o OUT && OUT` | Passes |
| [controls_strafe_speed.c](../tests/controls_strafe_speed.c) | Native strafe speed targets; with a file argument it writes 3,744 fixture rows | Same compile line; `OUT [FIXTURES.bin]` | Passes |
| [controls_strafe_speed_differential.py](../tests/controls_strafe_speed_differential.py) | Those speed targets against the unchanged OEM instruction blocks | `.venv/bin/python tests/controls_strafe_speed_differential.py --exe GPOLICE.EXE --out NEW-FOLDER` | Passes |
| [test_controls_import.py](../tests/test_controls_import.py) | Saved control settings take precedence and are narrowed once | `python3 -m unittest tests/test_controls_import.py` | 2 tests pass |
| [test_controls_integration.py](../tests/test_controls_integration.py) | The controls integrator's hook replacements on a fixture | `python3 -m unittest tests/test_controls_integration.py` | 3 tests pass |
| [test_world_options_integration.py](../tests/test_world_options_integration.py) | The world-options integrator's guards and aliases against original reads | `.venv/bin/python tests/test_world_options_integration.py --exe GPOLICE.EXE` | 7 tests pass |
| [watcom_overlap_differential.py](../tests/watcom_overlap_differential.py) | The lifted Watcom `strstr`, with overlapping instruction streams, against the original bytes in Unicorn | `.venv/bin/python tests/watcom_overlap_differential.py --exe GPOLICE.EXE --out NEW-FOLDER` | 54 pass, 0 fail |
| [x87_precision_differential.py](../tests/x87_precision_differential.py) | Synthetic x87 arithmetic, rounding and conversions, byte for byte against Unicorn | `.venv/bin/python tests/x87_precision_differential.py --out NEW-FOLDER` | 0 failures |

<a id="probe-navigator"></a>
### The probe navigator and its scenarios

- [scripts/navigate_probe.py](../scripts/navigate_probe.py) steers an owned private X11 probe. It reads JSON observations and appends ordinary keyboard and mouse actions to the probe's queue; it never touches process memory. Usage: `navigate_probe.py OBSERVATIONS QUEUE --target X Y Z`. [Mission 1 acceptance](MISSION1-ACCEPTANCE.md) describes "the earlier adaptive probe" without naming a file. These are likely the same thing, but no record names it.
- [tests/navigate_probe.py](../tests/navigate_probe.py) tests the navigator's controller and queue safety with no display or game. `python3 tests/navigate_probe.py` passed on 18 December 2026.
- [scripts/queue_native_input.py](../scripts/queue_native_input.py) appends timed keyboard actions to the same queue: `queue_native_input.py QUEUE OBSERVATIONS ...`.
- `tests/scenarios/mission1-controls.json` and `mission1-pause-quit.json` are timed key lists (`at`, `key`, `hold`) for the Mission 1 control run and the pause-and-quit run. The [development record](DEVELOPMENT.md) mentions them once, in its Mission 1 entry; no code reads them.

<a id="bitmap-text"></a>
### The bitmap text helper

`src/render/bitmap_text.c` is compiled into the `native-render` library, but no program calls it. Only [bitmap_text_original.py](../tests/bitmap_text_original.py) uses it: it compiles the helper with the lifted original routine at `44C184` and compares the glyph requests for every byte value, scales 1 to 32 and both opacities ([NATIVE-PRESENTATION.md](NATIVE-PRESENTATION.md)). Run `.venv/bin/python tests/bitmap_text_original.py --exe GPOLICE.EXE [--sanitize]`. On 18 December 2026 it failed before compiling anything: its pinned SHA-256 of the lifted `44C184` body in `generated/recomp_0045.c` no longer matches the generated code here. The generated folder is not in Git, so this is not a change from this branch. Repairing the pin is a separate decision.

<a id="ctest-eight-20261217"></a>
## All 149 CTest cases pass · 17 December 2026

From 5 December 2026, every check of this game's CTest run reported the same eight failures. The records put them down to "optional packs or a display". On 17 December the user asked for the useful ones to be fixed and the rest retired. All eight turned out to be useful: none was retired, none needed a pack, and only one depends on the graphics driver. With the changes below, CTest passes **149 of 149** on x86-64 and on the plain i686 build ([plain `--32`](#plain32-20261217)).

*Public edition.* This section describes the maintainers' private checkout. In this repository the two mouse-menu tests had already been fixed on 15 December 2026 ([mouse and gamepad checks](#mouse-gamepad)); those versions are kept, and the other changes in the table are included. `menu-fonts-pack` and `hud-phosphor-art` need the optional packs made from the game's own fonts and HUD artwork, which are not in this repository; without them CTest lists the two as disabled. `../.local/toolchain/python-wheels` is the maintainers' folder of bundled wheels: a contributor makes `.venv` with `sh scripts/bootstrap.sh` ([building](../BUILDING.md#set-up-a-checkout)). The public tree's own results are in the [development record](DEVELOPMENT.md#beta-3-20261217).

| Test | What was wrong | What changed |
| --- | --- | --- |
| `optional-resource-overrides`, `verified-oem-callback-integration`, `native-graphics-capabilities-original` | Not run: they use the game's Python environment, `gp1/.venv`, with `capstone`, `pefile` and `unicorn` from [requirements.txt](../requirements.txt). That environment had not been made in this checkout. | Nothing in the tests. Make the environment as `scripts/bootstrap.sh` does. Without the network, install from the bundled package files: `python3 -m venv .venv` and `.venv/bin/pip install --no-index --find-links ../.local/toolchain/python-wheels -r requirements.txt`, run in `gp1/`. Git ignores `.venv/`. |
| `menu-fonts-pack`, `hud-phosphor-art` | The packs `assets/fonts/GPoliceMenuFonts.bin` and `assets/hud/GPoliceHUD.bin` are tracked, but the tests named them as `../assets/…` from the build folder. That path only works when the build folder is `gp1/build`, and every check build since has used a scratch folder. | [CMakeLists.txt](../CMakeLists.txt) names them from the source folder. |
| `native-mouse-menu-integration` | It expected 73 mouse-menu hook copies. On 5 December the gamepad menu change (`31621fd`) added two to [integrate_mouse_menu.py](../scripts/integrate_mouse_menu.py) on purpose: while a gamepad drives a menu, the arrow-key path owns selection. That makes 75. | [mouse_menu_integration.py](../tests/mouse_menu_integration.py) expects 75, with the reason. *In this repository:* the test was fixed publicly on 15 December 2026 and that fix is kept ([mouse and gamepad checks](#mouse-gamepad), [record](DEVELOPMENT.md#mouse-gamepad-20261215)); the private fix of 17 December 2026 described here was set aside for it. |
| `native-mouse-original-hit-testing` | It pins a SHA-256 of the lifted hit test `sub_0042D008`. One of those two hooks sits inside that function, so the hash no longer matched. With the hook taken out, the text matched the pinned hash exactly, and the bottom-row drawing code was unchanged. | [mouse_menu_hit_original.py](../tests/mouse_menu_hit_original.py) checks that the hook is the function's only change and pins the original text without it. It then compiles the hooked function as the game runs it, with a stand-in for `gp_menu_uses_gamepad()`, and adds a case: while a gamepad drives the menu, no pointer position selects a row. *In this repository:* the test was fixed publicly on 15 December 2026 and that fix is kept ([mouse and gamepad checks](#mouse-gamepad), [record](DEVELOPMENT.md#mouse-gamepad-20261215)); the private fix of 17 December 2026 described here was set aside for it. |
| `native-haze-pixels` | It draws at 0, 2 and 4 samples. Software Mesa allocates 4 samples when 2 are asked for. The renderer refuses that silent change by design, so the test asserted. | [haze_pixels.c](../tests/haze_pixels.c) skips a sample count that `gp_render_msaa_supported()` reports the driver cannot allocate exactly, and prints `SKIP`. That count is greyed out in the game, which never renders with it. Every other assertion is unchanged. On Mesa the test checks 0 and 4 samples. |

**Run on 17 December 2026** from the working tree over `509bc85`. All builds and runs were in the private multilib image described [below](#plain32-20261217), with a private home and silent audio.
- `ctest -j10 --timeout 900` in an x86-64 build of every target: 149 of 149.
- The same in the plain `--32` build: 149 of 149.
- `native-haze-pixels` printed `PASS` at 0 and 4 samples and `SKIP` at 2, on both builds.
- On the host, the three Python-environment tests ran with `.venv/bin/python`. They printed:
  - `PASS optional resource pack: …`;
  - `"passed": true` (10 registration and 2 removal sites, 8,744 dispatch entries);
  - `PASS four original animation/cockpit/scenery choices, …`.

<a id="plain32-20261217"></a>
## Plain `--32` on a multilib system · 17 December 2026

*Public edition.* `tools/build`, `tools/cc32`, `tools/cxx32`, `tools/with-i686`, the offline build image and the local toolchain under `.local/` belong to the maintainers' private checkout and are not in this repository. On a distribution with its 32-bit development packages, configure a new `build32/` with `-DCMAKE_TOOLCHAIN_FILE=cmake/linux-i686.cmake` ([building](../BUILDING.md)); for the sequel use `./build.sh --32` in `gp2/`. The packages that section names are the ones such a system needs.

`tools/build gp1|gp2 --32` uses the system compiler with `cmake/linux-i686.cmake`. It is meant for a distribution with its 32-bit development packages installed. `--compat32`, which builds the shipped i686 players, brings its own 32-bit libraries instead: `tools/cc32`, `tools/cxx32` and the sysroot in `.local/toolchain/sysroot`. This workstation and the offline build image (`.local/build-environment`) have no multilib, so plain `--32` stops in CMake's compiler test (`cannot find Scrt1.o`).

**The test system.** A private copy of the offline build image, `.local/plain32-20261217/root`, is a hard-link copy with packages extracted over it. Into it went:
- the bundled 32-bit packages in `.local/toolchain/debs`;
- three Ubuntu 24.04 packages a multilib install also brings, at the image's own versions, downloaded from Launchpad's Ubuntu archive on 17 December 2026 with the user's approval. Each matched Launchpad's published SHA-256 and was added to `.local/toolchain/debs`:

  | Package | SHA-256 |
  | --- | --- |
  | `libc6-i386_2.39-0ubuntu8.12_amd64.deb` | `f3357fce…` |
  | `gcc-multilib_13.2.0-7ubuntu1_amd64.deb` | `535a70c8…` |
  | `libfreetype-dev_2.13.2+dfsg-1ubuntu0.2_i386.deb` | `0d2f9ee9…` |

- the two things their install scripts or dependencies would add:
  - the `/lib32 → usr/lib32` link that `libc6-i386`'s `postinst` makes;
  - the 32-bit `libpcre2-8.so.0.11.2`, which GLib needs. It is taken from the bundled sysroot, the file listed in `docs/BETA2-INPUTS-20261204.sha256`.

`.local/plain32-20261217/run.sh COMMAND` runs a command in that system with the checkout at `/work`. The original image is unchanged: its archive still passes `sha256sum -c`, and it still has no `/usr/lib32`.

**What each missing piece did.** Without `libc6-i386` the link failed at `/lib32/libc.so.6`. Without `gcc-multilib`, G-Police failed at `asm/types.h`. Without `libfreetype-dev:i386`, Weapons of Justice did not configure, because FreeType was not found. Without the PCRE2 library, G-Police failed to link. No source change was needed.

**Results:**
- `run.sh env RECOMMISSIONED_BUILD_DIR=/work/.local/plain32-20261217/gp1-c /bin/bash /work/tools/build gp1 --32`, then every target: return 0. CTest gives 149 of 149, as above.
- `… gp2-c … tools/build gp2 --32`: return 0, an i686 `woj-native-mission`. All 113 `woj-*` and `gped-preview` targets built.
- The sequel's media-free checks (`gp2/.local/shared-20261217/run-checks.sh` with `tools/with-i686`) gave the same exit codes and counts as its x86-64 run: display 909 of 909, controls 156 of 156, saves 27, frame pacing 31 of 31, frame interpolation 36 of 36, remastered effects 50 of 50, campaign profile 90, surface marks 56 of 56.

<a id="standalone-tree"></a>
## G-Police without Weapons of Justice · 17 December 2026

G-Police builds from `gp1/` and the top-level [`shared/`](../../shared/README.md) folder alone ([the rule (reference)](HISTORICAL-REFERENCES.md#ref-67e05c4c6919)). Two CTest cases keep it so. Both run in every CTest run, need no media and no display, and print one line.

- **`standalone-gp1-tree`** runs [standalone_tree.py](../tests/standalone_tree.py). It copies `CMakeLists.txt`, `cmake/`, `src/` and `tests/` of `gp1/`, and `shared/`, into a temporary folder with no `gp2/`, links the lifted code in `generated/`, and configures it with the same CMake, generator, compilers, toolchain file and `PCRECOMP` as the build being tested. It fails if configuring fails; if any CMake file of `gp1/` or `shared/` names `gp2` outside a comment; if an `#include` in `gp1/src`, `gp1/tests` or `shared/` names `gp2/` or reaches by `..` outside `gp1/` and `shared/`; or if the compile commands, cache, generated build files or CTest file of the configured tree name a `gp2/` path. It then deletes the folder. It returns 77, which CTest shows as skipped, when `PCRECOMP` holds no framework checkout (no `runtime/win32hle`). Every run first checks its own pattern on a few made-up lines (`--self-test` runs only that). `--keep DIR` configures into `DIR` and leaves it for inspection; `--no-generated` leaves out the lifted code, which is enough to see the include and CMake checks fail.
- **`smaa-shader-embed`** runs `shared/embed-smaa.py --check`, which fails if `shared/smaa_shader.inc` is not the string literal the script makes from `shared/smaa/SMAA.hlsl`.

From the checkout root, by hand:

python3 -B gp1/tests/standalone_tree.py --self-test
python3 -B gp1/tests/standalone_tree.py --cmake cmake --pcrecomp "$PWD/gp1/third_party/pcrecomp"
python3 -B shared/embed-smaa.py --check
python3 -B gp1/scripts/prepare_settings_fonts.py --check

On 17 December 2026 the second line printed `PASS: gp1/ and shared/ configure without gp2/ (704 compile commands, none naming gp2/; 419 source files checked)` in about four seconds, and the last two reported that the shader and both settings faces match. The last needs Pillow and the fonts in `gp1/assets/fonts`; it checks `shared/SettingsFont.bin` and `gp1/src/SettingsTitles.bin`, which the build embeds, against what the script would make.

*Public edition before 26 December 2026.* `prepare_settings_fonts.py` needs the game's own fonts, which are not in this repository, and checks the maintainers' prepared faces; a contributor makes stand-in faces with `python3 ../tools/prepare-contributor-fonts.py` instead ([building](../BUILDING.md#set-up-a-checkout)). The commit `44e9259` below is in the maintainers' history; in this repository use the public tip before this update, `1a1ebde`, leaving `shared` out of `git archive` and making an empty `shared/` beside `gp1/`, since that commit has none: on 17 December 2026 the guard failed there as it should, naming the same `CMakeLists.txt:3`, `graphics_menu.c:5` and `:6` and `settings_ui.h:4`. In the next paragraph, `tools/build`, the i686 compilers and `.local/toolchain` are the maintainers' own; a contributor builds the copy with CMake as in the [build guide](../BUILDING.md).

**Negative control.** Run the guard against the files of the commit before the shared folder: `git archive 44e9259 gp1/CMakeLists.txt gp1/cmake gp1/src gp1/tests shared | tar -x -C "$tmp"`, copy the new script into `"$tmp/gp1/tests"`, and run it there with `--no-generated`. It fails and names `CMakeLists.txt:3`, which included `../gp2/native/common/settings_font.cmake`, the includes of `gp2/` in `graphics_menu.c` (lines 5 and 6) and `settings_ui.h` (line 4), and the configure error for the missing file.

**A whole tree without `gp2/`.** The CTest case checks configuring. To build and test as well, copy `gp1/`, `shared/` and the root `tools/` (for `tools/build` and the i686 compilers) to a new folder with no `gp2/`, link the ignored inputs (`gp1/generated`, `gp1/third_party/pcrecomp`, and `.local/toolchain` for i686), and run `tools/build gp1` and `tools/build gp1 --compat32` there with `RECOMMISSIONED_BUILD_DIR` set, then `cmake --build` for every target and `ctest` in each build folder. Many CTest cases write to `/tmp`; run them where `/tmp` is writable, and run i686 tests through `tools/with-i686`. The results of 17 December 2026 are in the [development record](DEVELOPMENT.md#shared-folder-20261217).

<a id="mouse-gamepad"></a>
## Mouse selection and gamepad navigation

From `gp1/`, use [prepared sources and configured builds](../BUILDING.md).
Reconfigure both build directories after updating the tests so CTest passes
the target width to the hit test. Run from an isolated test environment.

```sh
for dir in build build32; do
  cmake -S . -B "$dir"
  cmake --build "$dir" --target mouse-menu-test
  ctest --test-dir "$dir" --verbose -R '^native-mouse-'
done
```

Expect four passes in each directory. The hit test must print `64-bit`
and `32-bit` respectively, each with 289,536 positions. The Python test
compiles a temporary C program using `cc`. On x86-64 the i686 check needs
multilib headers, libraries and support for running 32-bit programs.
The 64-bit test allocates guest memory relative to a base. The 32-bit test
uses the player's flat addressing and reserves the range from `0x400000` up
to but excluding `0x800000` without replacing any existing mapping. A compiler,
mapping or execution failure should be investigated on that architecture.

If the count or a fingerprint changes, inspect the [two gamepad conditions](MOUSE-MENU.md#gamepad-handoff)
and the generated function before changing the expected values. A real
controller check should also verify that the highlighted option follows
the pad while the mouse is stationary and that moving the mouse restores
pointer selection.

<a id="texture-name-pool"></a>
## Queued texture allocation

Work in a disposable copy of `gp1` with [prepared input and both Release builds](../BUILDING.md).
Keep the player, config and captures private. The [reservation test](../tests/texture_name_pool.c)
needs only C11. Run at both optimisation levels and add `-m32` for the second
ABI on a multilib host. CMake also keeps assertions enabled in this test.

```sh
set -eu
mkdir -p .local/texture-tests
for opt in 0 2; do
  cc -std=c11 -Wall -Wextra -Werror -O"$opt" -UNDEBUG -Isrc/render \
    tests/texture_name_pool.c -o .local/texture-tests/pool
  .local/texture-tests/pool
done
```

Expect every combination of 0–64 held names and requests of 1–64 to deliver
unique names in order. Verify the generation count, untouched output guards,
remaining stock, repeated close, 10,000 mixed calls, delegation outside the
pooled range and refusal of an impossible stock count. With four held and a
request for five, the mock omits each of 60 results in turn. Each trial must
return only the new reservations to the driver and leave all four old names
available. This test never runs an unsafe implementation.

For the [GL fixture](../tests/flight_shutter_pixels.c), start with a fresh
directory and the correct local EGL driver and libraries for each ABI. Use
the following in a private shell. Ensure the test build contains the latest
fixture. The second argument to the fixture selects SMAA.

```sh
set -eu
mkdir -p .local/texture-tests
private=$(mktemp -d "$PWD/.local/texture-tests/run.XXXXXXXX")
export HOME="$private/home" XDG_CONFIG_HOME="$private/config"
export XDG_DATA_HOME="$private/data" XDG_CACHE_HOME="$private/cache"
export XDG_RUNTIME_DIR="$private/runtime"
mkdir -m 700 "$HOME" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_RUNTIME_DIR"
unset DISPLAY WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS PULSE_SERVER
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
for dir in build build32; do
  cmake --build "$dir" --target texture-name-pool-test flight-shutter-pixels-test
  ctest --test-dir "$dir" --output-on-failure -R '^texture-name-pool$'
  for mode in off inplace on; do
    for aa in '0 0' '0 1' '2 0' '4 0'; do
      GP_RENDER_THREAD="$mode" timeout 60 "$dir/flight-shutter-pixels-test" $aa
    done
  done
done
```

On hardware supporting all four settings, require 982 checks per combination
and confirm the requested mode in the log. Each of 32 cycles creates a red
image, draws it with blur off, updates it to green and draws it with blur on,
reads the centre pixel both times and releases the handle. The drawable changes
between 320×240 and 160×120 every two cycles. Every other cycle disables
anti-aliasing. A missing shutter, wrong size or sample count, stale image
or unchanged handle after replacement fails the fixture. Check software GL
separately with `LIBGL_ALWAYS_SOFTWARE=1` and verify the logged device.

### Private flight checks

The benchmark runner explicitly sets blur off. To exercise the five-target
allocation, override it as below. Apply the [vendor and i686 library setup](#bench-pace)
to a private runner copy where necessary. Supply a new output directory
for each run. The shadow `--mode` and the render thread switch are independent.

```sh
mkdir "$private/pictures"
python3 -B scripts/bench_shadows.py run "$private/flight" \
  --binary build/gpolice-native --bits 64 --mode off --size 1920x1080 \
  --route bench/projection-mission9.txt --timeout 310 --step-ms 14 \
  --ini Graphics.BlurMode=remastered --ini Graphics.AntiAliasing=msaa4 \
  --ini Overlay.ShowFPS=false --ini DebugKey.Levels=38 --ini Camera.HorPlus=false \
  --env GP_RENDER_THREAD=on --env "GP_BENCH_CAPTURE_DIR=$private/pictures"
```

Require `mission_index=8`, the expected thread mode, a Remastered shutter
message of the right size, the two captures, section `end` and a clean exit.
Investigate any reservation, attachment, fallback, GL or stale-handle error.
Compare RGB values per channel at both events against the previous direct
player at identical settings. Investigate differences above one 8-bit level.
Repeat at 3840×2160 with STEP 28, and at 1024×768 with i686, STEP 21 and
`smaa`. For repeated starts omit the capture directory, use 640×480 with
STEP 14 or 28 and test all three modes. The menu uses wall time. If the
attract demo starts before L, shorten the initial 1,000 ms wait in a private
route copy. If L is lost, allow the menu to settle longer. Reject runs
that missed the mission or timed out even when they exit with status zero.

Check the legacy renderer separately. It should report the existing lack of
blur support. For real-time checks omit both benchmark clocks, pause a flight
with Escape, resume and try **Restart** from the pause menu. Wait for flight
to return before repeating. Use separate, uncaptured runs for timing. See
[validation scope](DEVELOPMENT.md#texture-name-pool-20261215).

<a id="object-projection"></a>
## Object projection

Work from `gp1` in an isolated development copy with the pinned dependencies
and prepared owned input described in [the build guide](../BUILDING.md).
Keep private settings, saves, audio, display and XDG directories for every run.
The standalone test has no game or graphics dependencies. Add `-m32` on a
multilib host to check the other ABI.

```sh
mkdir -p .local/projection
cc -std=c11 -Wall -Wextra -Werror -O2 -UNDEBUG -Isrc tests/projection_range.c -o .local/projection/bounds
.local/projection/bounds
```

[The numeric test](../tests/projection_range.c) uses an independent division
bound, floor shifts, signed extremes, both local endpoints and the reported
corner values. It models the previous wrap in unsigned arithmetic. A wrong
sign, extra shift at a boundary or out-of-range sum fails the test. For a
clean lift, start with an empty generated directory in the disposable copy.

```sh
exe=local/oem-disc/GPOLICE.EXE
bash scripts/prepare-dev.sh
.venv/bin/python -B scripts/integrate_projection_range.py --exe "$exe" --check
.venv/bin/python -B scripts/integrate_projection_range.py --verify
.venv/bin/python -B scripts/integrate_register_handoffs.py --check
.venv/bin/python -B tests/test_projection_integration.py --exe "$exe"
.venv/bin/python -B tests/projection_range_integration.py
```

A dry run reports the number of files it would change. Verification requires
zero. Expect X/Y counts of 17/18, 10/11 and 1/1 and 159 handoffs at this
revision. The [integration test](../tests/projection_range_integration.py)
reconstructs the original branches in temporary copies, tests repeat application,
alters site identities, targets, headers and axes, and forces a replacement to
fail. It checks rollback and rejection of the interrupted tree. After
[building both players](../BUILDING.md), run the full suite in both
build directories. For a short check use the following filter.

```sh
ctest --test-dir build --output-on-failure -R 'native-projection|lifted-native-register-handoffs'
ctest --test-dir build32 --output-on-failure -R 'native-projection|lifted-native-register-handoffs'
```

For a private Mission 9 flight use the [capture route](../bench/projection-mission9.txt).
The example assumes the runner's default EGL vendor is installed. For Mesa use
its installed vendor JSON in the private runner's `NVIDIA_EGL` variable. For
i686 set `I386` to the private 32-bit library directory as needed. Each output
must be new. Use the same settings and route for both binaries.

```sh
mkdir -p .local/projection/captures
python3 -B scripts/bench_shadows.py run .local/projection/mission9 \
  --binary build/gpolice-native --bits 64 --mode off --size 3840x2160 \
  --route bench/projection-mission9.txt --timeout 220 --step-ms 28 \
  --ini Graphics.AntiAliasing=off --ini Overlay.ShowFPS=false \
  --ini DebugKey.Levels=38 --ini Camera.HorPlus=false \
  --env GP_RENDER_THREAD=1 --env "GP_BENCH_CAPTURE_DIR=$PWD/.local/projection/captures"
```

Verify `mission_index=8`, both capture messages, the renderer and the thread
mode in `game.log`. Reject an accidental Mission 1 launch even if the program
exited successfully. The selector runs on wall time. The supplied route allows one second after
`menu` for it to settle. Increase that wait if a keystroke is lost. The route starts comparison after the first
sustained world frames. Compare each RGB channel at the two named events.
Repeat changed views, localise differences above one level and check geometry
before accepting them. Never time the readbacks. Use separate unpaced runs of
`bench/shadow-mission1.txt` in both orders and inspect the logged workload.
[Validation scope](DEVELOPMENT.md#object-projection-20261215).

<a id="bench-pace"></a>
## Benchmark pacing

From `gp1`, [prepare and configure a build](../BUILDING.md). For i686 use
`build32` in place of `build`. Run the real-clock probes separately from
performance measurements.

```sh
cmake --build build --target gpolice-native bench-pace bench-pace-sdl
ctest --test-dir build --output-on-failure -R '^bench-pace(-runner)?$'
timeout 5 build/bench-pace-sdl 14 32
timeout 5 build/bench-pace-sdl 14 4 late
```

The [clock fixture](../tests/bench_pace.c) checks the exact counter reads,
sleeps and next target. The [runner test](../tests/bench_pace_runner.py)
checks both log formats, missing or mismatched settings and summary filtering.
The [SDL probe](../tests/bench_pace_sdl.c) must exit successfully even when
the first sleep crosses the target. Elapsed times depend on the scheduler.

For an optional flight after disc preparation, use a fresh private directory.
The [runner](../scripts/bench_shadows.py) selects NVIDIA EGL by default.
For Mesa, point `NVIDIA_EGL` in a local runner copy in `scripts/` to the
installed Mesa vendor file. For i686 use the matching libraries and adjust
`I386` in the copy if needed. It creates private settings, home and saves
and uses silent offscreen SDL. It clears inherited `GP_*` variables.

```sh
python3 -B scripts/bench_shadows.py run .local/pace-check-64 \
  --binary build/gpolice-native --bits 64 --mode off --size 640x480 \
  --route bench/shadow-mission1.txt --ini Graphics.AntiAliasing=off \
  --step-ms 14 --env GP_BENCH_PACE_MS=14 --timeout 180
```

Check the STEP and wall-clock messages in `game.log`, `pace_ms` in
`result.json` and a clean exit. Allow more wall time for slower settings.
Omit PACE when measuring throughput. [Clock behaviour](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing).

For campaign changes use the [private GTK and Qt checks](../../gp2/docs/GPED-IMPLEMENTATION.md#qt-regression). Save two different slots in a temporary library. Restore one, confirm the other still contains the edit, then check the normal launcher against that isolated installation.

<a id="surface-marks-test"></a>
**16 December 2026 · Surface marks.** A new CTest case, `surface-marks` (`tests/surface_marks.cpp` with `src/render/surface_marks.cpp`, built with assertions on), checks laying and grouping on synthetic faces (a wall, a floor whose texture repeats every tile, an offset of a third of a period, a corner, no face, a floor out of reach, a hit on a moving model above and below the street, more than four grids, faces moved as whole screen pixels would move them) and then the whole module through a stand-in renderer and camera: nothing at Original, the one-frame delay, the soot and embers, a deepening round, the dissolve, a clock going back and a hit on a model. It is given `--golden shared/marks-golden.txt`, the reference masks Weapons of Justice checks too, and fails if that file cannot be read; it reads nothing under `gp2/`. `weapon-fx` links a stub of the marks (`tests/surface_marks_stub.c`). CTest now has 147 tests, 139 passing on both architectures with the usual eight needing optional packs or a display. Flights, sheets and how to reproduce them: [validation](WEAPON-EFFECTS.md#validation-marks).

<a id="surface-stand-test"></a>
**Later on 16 December 2026 · Hits on the surface and eight scorch groups.** No new CTest case; two grew. `surface-marks` now also checks that a hit is not taken at Original and nothing is reported; that the hit's surface is reported, by its seed, with its mark (on the street under it); that a round into the hole is answered at once on the hole (`gp_surface_marks_on_mark`) while one beside it, a laser hit or a round from the other side is not; that the deepening round is reported at its own point on the hole; that a hit on a model is reported as finding no surface; and, in place of "four groups", that a scorch over sixteen textures takes eight groups and a hole over sixteen takes four (1,192 checks). `weapon-fx` now also checks, in a block before "Original draws none of it", with the marks stub taking hits (`stub_marks_taking`): a cannon spike and its dome held back with nothing drawn and nothing started for two frames; answered, both drawn at the surface point at the size the engine's own shapes have at that depth, and the ten particles started; a hit with no surface drawn where the original put it; a hit never answered giving up after four to seven frames; a laser haze, spike and bit waiting and standing together; and a later laser hit on a burn standing at once. With the stub not taking hits nothing waits, so every earlier check is unchanged. Flights, sheets and how to reproduce them: [validation](WEAPON-EFFECTS.md#validation-stand).

<a id="weapon-fx-laser"></a>
**16 December 2026 · LASER effect (checked before the install of 13:36 that day).** No new CTest case: `weapon-fx` grew again. CTest still has 146 tests, 138 passing on both architectures with the usual eight needing optional packs or a display.

- `weapon-fx` now also checks, in one block before "Original draws none of it": the catalogue's sizes with the new kind `LASER`; nothing at Original; the bolt replaced and red-gold; one gun flare for each bolt and none for a bolt first seen at the screen's edge; the afterimage's two ribbons, kept while the game is paused and gone 50 ms after the bolt; a reused model counted as a new bolt; thin lines close to the camera; at Medium a red light with the bolt and none at Low; the haze red with no particles of its own; a spike with a laser haze starting 15 particles where the same spike without one starts the cannon's 10; each further hit on the place adding 16; the scar outliving the sparks and gone after 3.4 s; a spike drawn before its haze adopted late; the hit's light red against the cannon's gold; and a laser's thrown bit close up keeping under half of its star.
- The generator checks are the same four commands as below; `catalog_weapon_fx.py --check` now reports 1,503 entries with the kind `LASER`.
- **A full i686 build prints warnings in unchanged files.** Built into a new, empty folder the i686 player prints 2 warnings in third-party code (`win32hle/module.c`, `win32hle/storage.c`), and 5 more with every CTest target (`win32hle/hle_path_selftest.c`, `gp1/tests/save_overlay.c`). An incremental build into an existing folder does not recompile them and prints none, which is what the bombs' "no warning" referred to. To count a change's warnings, look for its own files in the log (`grep -i weapon_fx`).
- **To reproduce**, from the private kit `gp1/.local/weapon-fx-20261213/`, with the sandbox off for builds and flights:
  - `./laser_final.sh build build32` builds `players/laser-64` (with every CTest target, the `weapon-fx` test and the catalogue check) and `players/laser-32`; `./laser_ctest.sh lzfin` runs every CTest of both, with the 32-bit library folders set.
  - `./laser_final.sh fly measure` flies the six LASER routes at Original, Low, Medium and without fire (24 flights, four at a time) and prints the scene check, light by phase, the far bolts from behind and the counter lines; `./laser_final.sh same sheets` adds the quick proof of the nine (two routes) and the eleven sheets. A flight that `scene_same.py` reports in `ANOTHER SCENE` is flown again with `./set_bomb.sh players/laser-64/gpolice-native fin LEVEL ROUTE`.
  - `./laser_round.sh` flies the rest of the round (installed Original on both architectures, i686 at three levels, the OpenGL 3.0 ceiling with and without multisampling, the legacy renderer), and `./laser_report.sh` reads it into `report-laser.txt`.
  - `./laser_same.sh new PAIRS` and `./laser_same.sh ctl PAIRS` fly the nine finished weapons beside the installed build and the control; `python3 laser_steps.py A B` counts the differing pixels at each step.
  - `./laser_a2med.sh` flies `laser-a2` at Medium four more times, twice on the final player and twice on the tuning player, to show the two states of that route.
  - `python3 laser_trace.py FLIGHT` reads a level-2 trace: the bolts, the hazes and whether any moved after it appeared, the spikes and the bits and how far they start from a haze.
  - Frame time, on a quiet machine: `python3 mklasertime.py` writes `routes/laser-time.txt` and its check twin, `./time_laser_all.sh` flies the final and the installed player alternately (24 flights through the bombs' `time_bomb.sh`), and `python3 timing_laser.py tlzfin` and `tlzinst` print the tables ([figures](WEAPON-EFFECTS.md#performance-laser)).
  - The video: `video/mkroutes_laser.sh`, `video/fly_all_laser.sh idle original medium` (refuses to fly with under 40 GB free) and `python3 -B video/video_laser.py build video/effects-comparison-laser.mp4`; `video_laser.py sheet OUT.png CHAPTER FRAME…` writes stills.
- **Where to fire a laser.** On Mission 1's pad right at the start a stream stops after 7 bolts; the routes wait 5 s first, which gives all 12 of a 1.2 s hold. On the pad, Left and Right do not turn the craft, so a route that wants the stream to sweep must take off first; no route that strikes a flying craft was found.
- Nobody has played it. [What was flown and what it showed](WEAPON-EFFECTS.md#validation-laser)

<a id="weapon-fx-bombs"></a>
**16 December 2026 · BOMBLETS, BMB-1000 and BMB-500 effects, and FOAM (checked before the install of 09:22 that day).** No new CTest case: `weapon-fx` grew again. CTest still has 146 tests, 138 passing on both architectures with the usual eight needing optional packs or a display.

- `weapon-fx` now also checks:
  - **Bomblets:** the catalogue's new kind; that a bomblet's body is never held back while its fuse is drawn over it and counted; a thread that grows behind it as it falls; that a burst haze appearing where a bomblet fell a moment before starts exactly twenty-eight particles (sixteen sparks, six embers, a scorch, four flames and the cluster's one glow) and keeps more than twice the dome light of the same haze with no bomblet near, which is a Starburst's and throws nothing; nothing at Original.
  - **Bombs:** that the red-gold glow at scale 128 and the blue glow at scale 212 under a missile's body are not drawn as the missile's jet; that the light beats (its brightest frame over 0.9 s is more than 1.2 times its dimmest), leaves a thread and sheds sparks; that at Medium it casts light in its own colour (red over blue for the 500 kg bomb, blue over red for the 1000 kg bomb).
  - **The glow seen from inside:** the 500 kg bomb brought towards the camera from 2,800 to 2,000 units in steps of 100, across the distance at which its shell changes: the lit part of the picture never grows by half or shrinks under 0.6 from one step to the next. With the true-size shading taken out it steps from 214 to 3,256 pixels and the case fails, so the case tells the two apart.
  - **The blast:** a large haze that has shrunk by 55 of scale after 40 ms (a missile's) starts nothing; one that has shrunk by 42 (a 500 kg bomb's) throws at least thirty particles; one that has shrunk by 32 throws more (a 1000 kg bomb's). A fireball inside a bomb's blast starts no explosion of its own, leaves two or three fires in 300 ms while it runs outward along the surface and none while it rises; the same fireball with no blast near starts its own explosion. At Medium the scorch casts one light in the fire's colour; at Low none. Nothing at Original.
  - **Close to the camera:** a launch puff right at the camera has its hottest corner under half as bright as one seen from outside; the sparks of a bomb falling 600 units from the camera are thin lines (the widest lit triangle of the aftermath is under 8 pixels high over its longest edge; without the rule it is 29); and a shock ring of a bomb's blast that is large on the screen is soft (the same three layers and triangles, with its brightest corner under 0.7 of that of the same ring with no blast near; measured 218 against 538 as the sum of the three colour channels), while a ring of the blast that is small on the screen is exactly a lone ring's; and the glow a blast leaves, large on the screen on a surface tilted 60 degrees from the line of sight, lies on that surface (the nearest corner of the aftermath's largest lit triangle is more than half nearer than its farthest; measured 0.957, and 0.016 with the rule taken out), while the same blast fifteen times as far away still has a glow that faces the viewer (measured 0). In the same case a fireball of the blast is drawn with its haze, before the blast is known, and starts an explosion of its own (thirteen particles: twelve embers and a glow that faces the viewer); once the blast is known that glow lies on the surface too, so that near by no large lit triangle of the aftermath lies across the view (the largest measured 71 square pixels, and 34,917 while the glow was not handed to the blast; the case asks for under 2,000).
  - The stand-in renderer of the test gained four measures for these: how far from the screen's centre a clearly lit corner was drawn, the largest height of a lit triangle over its longest edge, how much nearer the nearest corner of the largest lit triangle is than its farthest, and the area of the largest lit triangle that lies across the view (all three corners at one depth to within 2 %).
- The generator checks are the same four commands as below; `catalog_weapon_fx.py --check` now reports 1,401 entries with the kind `BOMBLET`.
- **[bench_shadows.py](../scripts/bench_shadows.py) accepts option names with underscores** in `--ini SECTION.KEY=VALUE`, as the `[Keyboard]` section's have (`Keyboard.Hover_Down=KEY_X`). Before, such an override was refused. Nothing else in the script changed.
- **What the route language cannot do, found here:**
  - A route holds at most 512 steps and a line at most 255 characters ([bench_input.c](../src/bench_input.c)); a longer file is refused with `too many steps`. The 35-mission scan and the timing route were cut to fit.
  - Key names have no spaces, so Hover_Down's default, Left Ctrl, cannot be pressed. The bomb flights bind it to X in their private settings (`Keyboard.Hover_Down=KEY_X`).
  - A campaign mission other than the first is reached with the [mission chooser](DEBUG-TOOLS.md) on a key of the flight's own (`DebugKey.Levels=38`, the scan code of L; `[Debug] LevelSelection` on). Mission 21 needs its own route. *(Until later on 16 December 2026 this read "Mission 21 did not start that way in three attempts".)* It starts, but it opens in the air under fire, without the launch sequence the other missions' routes wait for (`until-no-world`, `until-world`), and an idle craft is destroyed about twenty seconds in; a route must pause or fly at once (`routes/foam3-m21.txt`, `routes/m21-watch.txt`). Missions 1, 6, 11, 16, 21, 26 and 31 play a cutscene between the chooser and the mission, which `until-game Return 1500 …` skips. **Do not let a route wait at the main menu:** with the fixed game step, a flight flown alone left the main menu for the rolling demo within the 1.5 s the chooser routes slept before their first key (`sleep 1500` after `menu`); with `sleep 300` the chooser opened. Six flights at a time had been slow enough for the longer wait to work. The likely reason is that the fixed step counts game time by frames, and an idle menu draws them very fast; it was not looked into further.
  - Weapon_Select_Up steps backwards from the last armed row of the weapons editor's list, so the number of taps that selects a weapon depends on what the mission issues.
  - The 1000 kg bomb releases one bomb for a press of Fire and no second one within 2.25 s; holding Fire for 3 s released one. A 500 kg bomb leaves about every 400 ms while Fire is held (three in 1.2 s on the exploring route; the check routes' 1.2 s hold releases four, the last as the key comes up), and bomblets sixteen in 1.2 s.
- **Two flights of one build are not the same pictures, and what seeds them is the model's address.** A missile's flicker and sparks are seeded from the address of its flame's model, and the engine does not always place the models alike: on one route two or three sets of addresses turn up, more often different when the machine is busy. Two flights can be set side by side capture for capture only when the sets agree (`same_bomb.sh` compares the set of kind and model address of every catalogued shape drawn, from trace level 2, and flies a pair again until they do, at most five times). Even then two flights of the installed build differ by 1,100 to 3,400 pixels a route with a step of 2 on a handful of them (`same_ctl.sh`), so that is the floor for such a comparison ([figures](WEAPON-EFFECTS.md#validation-bombs)).
- **A flight can start in another scene.** Now and then a flight shows different traffic from its first capture on, before anything is fired. It was seen on the unchanged i686 player on 15 December and on this work's x86-64 player at Medium; a re-flight of the same player is normal. Such a flight cannot be compared or measured: `scene_same.py` finds it.
- **Captures filled the disk on 15 December 2026.** A 1,920 × 1,080 capture is 6 MB as the game writes it, and the kit had grown to about 110 GB. The bomb scripts now pack each flight's captures without loss as it lands (`pack.py`: written as PNG, read back, compared byte for byte, and only then removed) and refuse to fly with under 6 GB free. **On 16 December 2026 every capture set in the kit was packed that way** (311 folders, the six earlier weapons' among them; 53 GB freed), and the two missile videos' kept windows were deflated ([note](WEAPON-EFFECTS.md#video-flight)). The earlier work's own scripts (`caps_mis2.py`, `report_mis2.py`, `compare_caps.py`, `sheet.py` and the like) read `.ppm` files directly: to use them on a packed set, read its captures with `capio.load(FOLDER, NAME)`, as `caps_bomb.py`, `phases.py` and `sheet2.py` do. A legacy flight's screen captures keep their second suffix (`f08.x`).
- The private kit `gp1/.local/weapon-fx-20261213/` gained:
  - `mkbomb.py NAME DOWNS VIEW CLIMB_MS PITCH_MS HOLD_MS GAPS…` (capture routes for one armed bomb weapon and their no-fire twins; options for the mission, the number of select taps, thrust, braking and sinking before the release), `fly_bomb.sh` (a flight with Hover_Down on X and the mission chooser's key) and `set_bomb.sh PLAYER TAG LEVELS ROUTE…` (the three levels and the no-fire flight of each route, four at a time);
  - `capio.py` and `pack.py` (captures as written or packed), `sheet2.py` (contact sheets with a crop), `caps_bomb.py A B` (two flights' captures by pixels), `phases.py ROUTE ORIGINAL OTHER… NAME:FIRST-LAST…` (the light each flight adds over the no-fire flight, summed over the phases of an effect, with the full-white area) and `scene_same.py REFERENCE FLIGHT…` (flights that started in another scene);
  - `final_bomb.sh` (the 63 check flights of the final build: three levels on ten routes, i686 against the installed i686 player, an OpenGL 3.0 ceiling with and without multisampling, and the legacy renderer at its default tier and at an OpenGL 1.4 ceiling), `report_bomb.sh` (reads them into `report-bomb.txt`: captures and error lines, each flight's scene, Original by pixels, light by phase, the counters; run it as `bash report_bomb.sh`), `table_bomb.py` (the guide's table of light by phase from that report and from `phases-installed.txt`, the installed version's figures), `same_bomb.sh` (the six earlier weapons on the final and the installed build side by side, each pair flown until every model address agrees) and `same_ctl.sh` (its control: the installed build flown twice the same way, or beside another player named in `SECOND`);
  - `mkbombtime.py`, `time_bomb.sh`, `time_bomb_all.sh` and `timing_bomb.py` (the frame-time route for the three bomb weapons, flown alternately with the installed players);
  - `scan_foam.sh` and `scan_foam2.sh` (FOAM armed and fired in every campaign mission; [what they found](WEAPON-EFFECTS.md#foam));
  - the video scripts `video/video_bomb.py`, `fly_video_bomb.sh`, `fly_all_bomb.sh` and `light_bomb.py` (the light each side of the video adds, chapter by chapter).
- Nobody has played it. [What was flown and what it showed](WEAPON-EFFECTS.md#validation-bombs)

<a id="weapon-fx-flight"></a>
**15 December 2026 · Missiles in flight (installed that day at 18:42).** No new CTest case: `weapon-fx` grew again. CTest now has 146 tests (it had 141 when the entries below were written; the others came with the changes of 14 December), 138 passing on both architectures with the usual eight needing optional packs or a display.

- `weapon-fx` now also checks: the new layers (the flame's halo and corona in the missile's own colours, the trail glow's and mote's halo reaching 1.9 half-widths, the bolt's aura and its head at the bolt's front); that no asset has more layers than the module keeps a level for; the Rockets' pink flame; a missile followed across the view (its record, a thread that grows behind it, sparks shed on the way, nothing added while the game is paused, the thread lingering and gone after 2.6 s, the same model far away counted as the next missile); the back-blast (eight sparks, once, only from a fresh launch puff and only once the missile moves); the travelling light (none at Low; none during the engine's own launch tint; in the flame's colour afterwards); the IR missile's unlit start (no trail, spark or light until it lights; the light 0.8 s later); the split flash; the filament drawn from right beside the bolt without a bad vertex; the bolt's head fading to about 0.6 when the bolt is very near while its discs stay whole; flashes and burst domes that stand together sharing their light when large on the screen and whole when small; a Starburst's flash, known by its dome or by a blue bolt a frame before, keeping about a third, and a flash beside a green bolt staying whole; and the lens flare (the four fingerprints and nothing else; the rings in the packet's rectangle, tint and blend; brightest at the rim, or at the centre for the dot; never brighter than the tint; a whole disc of 28 sides drawn as 364 triangles over 232 shared vertices; cut where the engine cut the sprite; left alone for another blend, tag, shape or a menu frame; the sprite drawn when the renderer refuses the rings).
- Five other tests (`billboard-texture`, `hud-phosphor-art`, `menu-fonts-pack`, `native-texture-capacity`, `native-texture-stage`) gained a one-line stand-in for the renderer's texture tag call (`gp_render_texture_tag()`), which the texture upload now makes for a lens flare image.
- **32-bit CTest in the build environment** needs the 32-bit sysroot's library folders in `LD_LIBRARY_PATH` (`usr/lib/i386-linux-gnu` and its `pulseaudio` folder under `.local/toolchain/sysroot`). Without them 43 tests fail to load SDL, which is the environment and not the game.
- The generator checks are the same three commands as below; the catalogue's `--check` now also covers the four lens flare fingerprints.
- The private kit `gp1/.local/weapon-fx-20261213/` gained, for the flights:
  - `mkstd.py` (routes for the weapons Mission 1 carries, each with a no-fire twin), `matrix_mis2.sh` (the renderer matrix of 50 flights, with the IR missile and the Rockets) and `final_mis2.sh` (the single-weapon routes at Medium);
  - `report_mis2.py` (the matrix's summary: Original against the unchanged player by pixels, and each level's last counter line), `caps_mis2.py A B` (two flights' captures one by one), `frames_mis2.py A B` (two flights' frame counts) and `added_mis2.py ROUTE ORIGINAL NEW [EARLIER] [FIRST-LAST]` (the light a flight adds over the no-fire flight of its route);
  - `control_mis2.sh` (two controls on the unchanged players), `ctest_mis2.sh TAG` (every CTest of both kit builds, with the 32-bit library folders set) and the frame-time flights against the installed version, flown alternately: `time_mis2a.sh` and `time_mis2b.sh` for the second build (two halves of `time_mis2.sh`), `time_mis3a.sh` and `time_mis3b.sh` for the final one;
  - `flare_mis2.sh` (frame time with Graphics Setup's Lensflare off, to find the lens flare's share of the cost) and `flare_same.sh` (the proof that the cheaper lens flare draws the same triangles: a second `main` on the test file dumps every triangle of 20,000 packets, built against the source before and after, on both architectures; [guide](WEAPON-EFFECTS.md#flare-cost));
  - `same_mis3.sh` and `same_mis3b.sh` (the final build's captures against the second build's on the IR missile's route: each flies one build until the flame's model address, which seeds the flicker and the sparks, equals the other's kept flight; flights with different addresses cannot be compared picture for picture);
  - the video scripts `video/video_mis2.py`, `fly_video_mis2.sh`, `fly_all_mis2.sh` and `light_mis2.py`.
- **A flight's last counter line is not its total** ([diagnostics](WEAPON-EFFECTS.md#diagnostics)): to compare what two players or renderers were given to draw, count the `[weapon-fx-draw]` lines of trace level 2 by kind.
- Nobody has played it. [What was flown and what it showed](WEAPON-EFFECTS.md#validation-flight)

**13 December 2026 · MIS-HYP, MIS-FIRE and MIS-STAR effects (installed on 14 December 2026 at 09:08).** No new CTest case: `weapon-fx` grew, and CTest still has 141 tests, 133 passing on both architectures with the usual eight needing optional packs or a display.

- `weapon-fx` now also checks the new catalogue kinds and glow variants; that a missile's flame takes its missile's colour and that the same glow under any other model is left alone; the bolt standing alone (shrinking with its scale, seen from behind and from the side) and carried by a Starburst submunition; the Firestreak's trail (three glows, two ribbon links, never joined to an IR missile's trail); the thrown bits (a tail only while they move, kept through a pause, dropped after a gap); the star's glare at Medium; the burst dome's colour and size; the explosion's cloud without the launch ignition; and the shock ring seen from its own plane.
- The generator checks are the same three commands as below. `preview_weapon_fx.py --details` is not a pass-or-fail check; its figures for the new meshes are in the [guide](WEAPON-EFFECTS.md#bolt-detail).
- These weapons are not carried in Mission 1, so every flight arms them with the [weapons editor](DEBUG-TOOLS.md): the private kit's `fly_mis.sh` is `fly_fx.sh` with `DebugKey.Weapons=48`, `mkmis.py` and `mkall.py` write the routes, `time_mis.sh` and `timing_mis.py` are the timing pair, and `matrix_mis.sh` flies the whole renderer matrix. Nobody has played it. [What was flown and what it showed](WEAPON-EFFECTS.md#validation-missiles)

**13 December 2026 · Effects levels.** The setting is now **Effects** with Original, Low and Medium, and four CTest cases cover it on both architectures (141 tests in all, 133 passing; the usual eight need optional packs or a display):

- `weapon-fx` also checks the three levels, the aftermath (one per hit, its life on the game clock, pause, clock jumps, the frontend, a refused draw), the direction of gravity, the missile ribbon, and the lights handed to the renderer at Medium.
- `native-graphics-settings` checks the Effects row, the presets, a file without the key, the earlier `WeaponEffects` key, and that Medium is unavailable on the legacy renderer.
- `native-configuration` checks that the startup report lists `Effects` as active and `WeaponEffects` as retired.
- `native-shadow-live` links the world-complete step that applies the cast light.

The generator checks of the paragraph below are unchanged; `fit_weapon_fx.py --check` leaves the added layers out. Glare and cast light run on the graphics card and have no unit test: they are checked in scripted flights, as is everything on the legacy renderer. The private kit `gp1/.local/weapon-fx-20261213/` holds the scripts: `fly_fx.sh NAME PLAYER ROUTE SIZE Graphics.Effects=LEVEL …` for a capture flight, `legacy_fx.py NAME LEVEL ROUTE [OPENGL-CEILING]` under `xvfb-run` for the legacy renderer, and `time_fx.sh PREFIX ROUTE PLAYER ORDER…` with `timing_levels.py PREFIX` for frame times. Nobody has played it yet. [What each covers, and the flights](WEAPON-EFFECTS.md#validation)

**13 December 2026 · Weapon effects.** CTest registers `weapon-fx` on both architectures, 141 tests in all. It checks the generated effect tables and the rules for replacing an original effect shape with a stand-in renderer, and needs no game data. `native-graphics-settings` also covers the Weapon Effects row. The generated files have their own checks, run from `gp1`: `python3 -B scripts/catalog_weapon_fx.py --check` and `python3 -B scripts/fit_weapon_fx.py --check` (both read the prepared game data under `local/`), the Blender bake `blender --background --python scripts/weapon_fx_blender.py -- --check`, and `python3 -B scripts/preview_weapon_fx.py --details` for the detail versions. [What each covers, and the flights](WEAPON-EFFECTS.md#validation)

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
*(18 December 2026: `graphics-renderer-update-test` and `fps-overlay-pixels-test` are no longer in the default build; build them with `--target`. [Fixtures outside the default build](#manual-fixtures).)*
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
