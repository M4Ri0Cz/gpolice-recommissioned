# Code both games share

<a id="presentation-20261226"></a>
**26 December 2026.** Both players now embed the supplied [settings face](SettingsFont.bin). The production files supersede the earlier contributor font instructions. [Artwork and verification](PRESENTATION.md).

This folder holds the code and data that G-Police (`gp1/`) and Weapons of Justice (`gp2/`) both use and that must stay identical in the two games. It was created on 16 December 2026 for the surface marks and completed on 17 December 2026.

**26 December 2026.** [Dome range](dome_range.h) sets common fade thresholds. [Surface shading](surface_shading.h) selects the material and lighting features for each Effects level. [Fire cards](fx_card.h) and [fire artwork](fire_art.h) describe the animation and texture layout. The [artwork builder](fire_art.py) packs the project’s own drawings into [FireArt.bin](FireArt.bin).

For optional timed English captions, see the [GPSB format](SUBTITLE-PACK.md), [timeline](subtitle_timeline.hpp) and [presenter](subtitle_s1.cpp). Both builds embed the [Lato Bold coverage table](SubtitleFace.bin) under its [font licence](SubtitleFace-LICENSE.txt). Both English tracks ship with the source.

**The rule.** G-Police is the main game and Weapons of Justice its expansion (the user, 16 December 2026). G-Police builds, installs and plays from `gp1/` and `shared/` alone. Weapons of Justice may use G-Police's folder. Its build uses it twice: G-Police's baked weapon-effect meshes, [weapon_fx_assets.h](../gp1/src/render/weapon_fx_assets.h), and the gamma oracle of the check program `woj-display-check`, which [build-gamma-reference.py](../gp2/tools/build-gamma-reference.py) builds from G-Police's [catalog_bloom_gamma.py](../gp1/scripts/catalog_bloom_gamma.py). The original native graph names the other folder only for these dependencies; the subsequent Windows test-only reuse is noted below. *(18 December 2026: this sentence earlier named only the meshes.)* The G-Police test `standalone-gp1-tree` fails if G-Police's build names `gp2/` ([how it works](../gp1/docs/TESTING.md#standalone-tree)).

**What belongs here.** Only code that both games use now and that should stay identical. When the games do the same job with different code, each keeps its own version: G-Police keeps `weapon_fx.c` and Weapons of Justice keeps `remaster_effects.cpp`, for example. The `.h` headers compile as both C (G-Police) and C++ (Weapons of Justice); keep them that way. The `.hpp` headers, `mark_patterns.hpp` and `weapon_cooling.hpp`, are C++ only: G-Police reaches them from its C++ sources (`gp1/src/render/surface_marks.cpp` and its test) behind a C interface. *(Corrected 18 December 2026: this sentence earlier said every header compiles as C and C++.)*

The private Windows S1 contract targets additionally reuse GP1's C immutable
mapping test from `gp1/tests/windows-memory`; this is test-only and does not add
GP1's lift to the GP2 player. GP1 still builds without `gp2/`. GP2-specific C++
helper/file backends remain in its platform folder because GP1's existing rooted
persistence and launcher have different ownership contracts. See the
[Windows platform guide](../gp2/docs/WINDOWS-PLATFORM.md) for the deferred
extraction rationale and the two real shared GL/mapping consumers.

## Contents

| File | What it is | G-Police uses it in | Weapons of Justice uses it in |
| --- | --- | --- | --- |
| [shared.cmake](shared.cmake) | The one build file each game includes. It sets `GP_SHARED_DIR` and includes `settings_font.cmake`. | `gp1/CMakeLists.txt` | `gp2/CMakeLists.txt` |
| [settings_font.cmake](settings_font.cmake), [settings_font_data.h.in](settings_font_data.h.in), `SettingsFont.bin` | The prepared settings body face, embedded at configure time as `settings/settings_font_data.h` in the build folder. `embed_settings_face(FACE TEMPLATE HEADER)` is the function that does it. | the settings pages (`src/graphics_menu.c`); its metallic titles, `gp1/src/SettingsTitles.bin`, use the same function | `native/mission/frontend.cpp` |
| [settings_layout.h](settings_layout.h), [settings_type.h](settings_type.h) | The 512 × 256 settings canvas, its row positions and the body face's advances. | `src/settings_ui.h`, `src/graphics_menu.c` | `native/mission/frontend.cpp`, `graphics_page.cpp`, `graphics_menu.hpp`, `controls_page.cpp` |
| [crash_host.h](crash_host.h) | Linux crash diagnostics: the startup probe and the incident probes. | `src/crash.c` | `native/mission/crash_log.cpp` |
| [crt_presentation.h](crt_presentation.h) | The CRT presentation's state and geometry, without a renderer. | `src/render/native_render.h`, `tests/crt_presentation.c` | `native/mission/crt/monitor.hpp` |
| [menu_target.h](menu_target.h) | The orange menu sight, drawn on a 512 × 512 grid. | `src/render/engine_texture.c` | `native/mission/render.cpp` |
| [opengl_version.h](opengl_version.h) | The `[Native] OpenGLVersion` values and their support tiers. | `src/config.c`, `graphics_settings.c`, `main.c`, `render/legacy_render.inc` and three tests | `native/mission/display_config.cpp`, `graphics.cpp` and two verification programs |
| [gl_proc.h](gl_proc.h) | Context-checked SDL GL lookup shared as C/C++; no cross-context cache. | `src/render/native_render.c` | graphics/frontend loaders and CRT/HUD adapters; see [Windows services](../gp2/docs/WINDOWS-PLATFORM.md#gl-binding) |
| [readonly_file.h](readonly_file.h) | Read-only file mappings for local audio. | `src/audio_remaster.c`, `src/music.c` | `native/mission/audio.hpp` |
| [window_msaa.h](window_msaa.h) | The exact-sample window formats the legacy renderers ask for. | `src/render/native_render.c` | `native/mission/main_menu.cpp`, `verification/native-context-check.cpp` |
| [smaa/](smaa) | The official SMAA shader and lookup tables (see [Licence](#licence)). | `src/render/native_smaa.c` | `native/mission/graphics.cpp`, and GPed's preview library through it |
| [smaa_shader.inc](smaa_shader.inc), [embed-smaa.py](embed-smaa.py) | `SMAA.hlsl` as one C string literal, generated by the script. Each game includes it as the initialiser of its own shader string. | `src/render/native_smaa.c` (`gp_smaa_shader_source`) | `native/mission/graphics.cpp` (`smaa_shader_source`) |
| [mark_patterns.hpp](mark_patterns.hpp), [weapon_cooling.hpp](weapon_cooling.hpp) | The rules of the surface marks and the cooling light's figures (C++); since 17 December 2026 also the missile scorch and its explosion's figures. | `src/render/surface_marks.hpp` | `native/mission/surface_marks.hpp`, `remaster_effects.cpp`, and since 17 December 2026 `session.cpp` |
| [marks-golden.txt](marks-golden.txt) | The reference masks both games' marks checks compare against. Written by `gp2/tools/marks-design-figures.py --golden`. | the `surface-marks` test | `woj-surface-marks-check --golden` |
| [hud_glyphs.h](hud_glyphs.h) | The angular vector glyphs, '*' to 'Z' in a 10 × 10 cell, of G-Police's HUD text and both games' FPS counters. Moved here from `gp1/src/render/` on 18 December 2026; the sequel had kept an unchanged copy. | `src/render/hud_text.c`, `fps_overlay.c`, `crt_renderer.inc`, `src/demo_bar.c`, `src/debug_tools_draw.c`, `tests/hud_coverage.c` | `native/mission/fps_glyphs.hpp`, which includes it inside `woj::mission::fps_glyphs` for `fps_counter.cpp`; read as text by `docs/font-design/specimens.py` |

## How the builds reach it

Each game's `CMakeLists.txt` includes `../shared/shared.cmake` near its top. Sources include the shared headers by relative paths, so a header's path always says that it is shared:

```c
#include "../../shared/opengl_version.h"       /* from gp1/src */
#include "../../../shared/crt_presentation.h"  /* from gp1/src/render or gp2/native/mission */
```

The games do not add `shared/` as an include directory. Relative paths mean the many scripts that compile one source file on their own, such as G-Police's `tests/*_original.py` and Weapons of Justice's `verification/*.py`, need no new `-I` option, and a header in `shared/` can never hide a game's own header of the same name.

The settings faces are embedded at configure time. `shared.cmake` runs `embed_settings_face` for `SettingsFont.bin`, and `gp1/CMakeLists.txt` runs it again for G-Police's own `src/SettingsTitles.bin`. Each call writes a header into the build folder's `settings/` directory, which the consuming source files add to their include path.

## Changing a shared file

A change here changes both games. Build both, and run both games' checks for the file you changed; the table above names the users.

- **SMAA.** After updating `smaa/SMAA.hlsl`, run `python3 shared/embed-smaa.py` and commit the regenerated `smaa_shader.inc`. `python3 shared/embed-smaa.py --check` confirms they match; G-Police's CTest runs it as `smaa-shader-embed`.
- **The settings faces.** `python3 gp1/scripts/prepare_settings_fonts.py` prepares `SettingsFont.bin` here and G-Police's `gp1/src/SettingsTitles.bin` from G-Police's interface and metallic menu faces in `gp1/assets/fonts` (Pillow needed). With `--check` it writes nothing and reports whether both files match; on 17 December 2026 both matched byte for byte with Pillow 10.2.0. *Public edition:* the two faces are made from the game's own fonts and are not in this repository; from a game folder, `python3 ../tools/prepare-contributor-fonts.py FONT.ttf` writes stand-ins made from a font of your own, as the build guides say.
- **The marks.** From `gp2/`, `python3 -B tools/marks-design-figures.py --golden ../shared/marks-golden.txt` rewrites the reference masks from synthetic inputs. G-Police's `surface-marks` test and Weapons of Justice's `woj-surface-marks-check --golden ../shared/marks-golden.txt` compare against them.

## Packages

A package must carry `shared/` beside `gp1/` and `gp2/`, or neither game builds from it. The Debian builder [gp2/tools/beta2/build.py](../gp2/tools/beta2/build.py) exports `shared` from the public commit when it has the folder, and otherwise copies it from the checkout ([details](../gp2/tools/beta2/README.md)). The shipped Beta 2 package was built before this folder existed and is unchanged.

## Licence

`smaa/` holds the official SMAA 1x files from [iryoku/smaa](https://github.com/iryoku/smaa), commit `71c806a838bdd7d517df19192a20f0c61b3ca29d`: `SMAA.hlsl`, `AreaTex.h`, `SearchTex.h` and their MIT licence, [smaa/LICENSE.txt](smaa/LICENSE.txt). They are byte-identical to the copies each game kept in `third_party/smaa` until 17 December 2026. `smaa_shader.inc` is derived from `SMAA.hlsl` and carries its copyright notice in the shader text. [.gitattributes](.gitattributes) keeps Git's whitespace checks off the vendored files so they stay byte for byte as published. Everything else here is the project's own work under the [project licence](../LICENSE.md).

## Windows GP1 integration

The GP1 Windows graph now consumes this folder directly. Its read-only helper
preserves UTF-8 Windows paths, read-only mapping and failed-open ownership while
keeping the POSIX and C++ interfaces. Presentation probes validate the opened
stream rather than restating its path. Only GP1 is built and tested in this
integration; changes do not constitute Windows GP2 support or Linux runtime
acceptance. [Details and validation](../gp1/docs/WINDOWS-UPSTREAM1002.md).
The contributor-font helper's `--gp1-only` prepares shared settings and GP1 titles
without modifying GP2 assets.
