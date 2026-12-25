# Build and test the native Linux port

For the Windows GNU/UCRT presets use [the Windows procedure](../BUILDING.md)
and [current integration scope](docs/WINDOWS-UPSTREAM1002.md). The native Linux
instructions below are retained for their platform.


Run the commands below from the `gp1/` directory. Work in your own checkout on x86-64 Linux. The instructions use Ubuntu or Linux Mint, Python 3.11 or newer, CMake 3.20 or newer, and an OpenGL-capable desktop for playing. Allow several GB for the disc import and generated code. The first build can take tens of minutes.

## Updating an existing build

For the [object projection correction](docs/NATIVE-PROJECTION.md#object-projection),
regenerate the game code from the supported disc in a fresh build tree. Run
`bash scripts/prepare-dev.sh` after bootstrap and disc import as described
below, then configure and rebuild both players. Reusing a lift from before
this change will fail verification. Keep any interrupted working tree for
diagnosis and start again in a clean copy. [Check the result](docs/TESTING.md#object-projection).

## Set up a checkout

From `gp1/`, install the development dependencies and fetch the pinned Python packages and recompilation framework. Git and pip need internet access for the first bootstrap. The framework revision is stored in `evidence/pcrecomp-commit.txt`. The bootstrap verifies and applies the project’s patches. The SDL libraries come from the system package manager.

```sh
sudo apt-get update
sudo apt-get install git build-essential cmake python3 python3-venv libsdl2-dev libsdl2-ttf-dev libgl-dev zlib1g-dev genisoimage python3-pil python3-numpy ffmpeg fonts-dejavu-core
python3 ../tools/prepare-contributor-fonts.py /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
sh scripts/bootstrap.sh
```

Import your **G-Police (1997) PC OEM v1.19.2** disc. For the supported single-BIN/CUE dump, pass the BIN named by the CUE. Give the importer a new destination. Once it succeeds you can reuse the imported directory.

```sh
python3 scripts/import_disc.py --bin "/path/to/G-Police.bin" --output local/oem-disc
```

For an optical drive, install `cdparanoia` and use `--drive /dev/sr0` in place of `--bin "/path/to/G-Police.bin"`. The importer checks the executable and collects 39 runtime files including the ten music tracks. The [player installation guide](INSTALL.md) describes the edition and image checks.

## Compile and play

```sh
bash scripts/prepare-dev.sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --target gpolice-native --parallel 2
python3 scripts/play_native.py --check
python3 scripts/play_native.py
```

Preparation creates the startup snapshot, extracts the original configuration format strings, translates the verified game executable into C and rebuilds the six reference graphics tables. It also generates the two texture test fixtures and the renderer integration manifest locally. The registered mesh, bloom and smoke digests must match before compilation. `local/data-view-v2` exposes only runtime data to the game. New saves and run logs live under `local/play-saves` and `local/play-runs`. Keep private playtests in this checkout or pass a separate save folder with `--saves`.

For ordinary edits to native C, rerun the CMake build. Rerun preparation after changing a translation or asset generator. Direct fixes to translated C will be lost at regeneration. A failed preparation can be rerun after correcting the error. If disc import failed, follow the importer’s diagnostic before selecting a new, empty import destination.

### Menu artwork and CRT

The first native launch copies `config/GPoliceNative.ini` to `build/` if
the profile is missing. New profiles start with `[Frontend] Style = recommissioned`.
This selects the project's menu backgrounds and the animated CRT room.
Existing profiles keep their choice. To opt in, set `Style = recommissioned`
under `[Frontend]` in the active INI. Use `hd-4x3` for flat replacement
menus or `original` for disc menus. Legacy rendering does not enable CRT.
The contributor HUD stays on original artwork. The font helper prepares the
settings typeface. The optional HD game font and HUD packs remain separate.

*18 December 2026:* the template now sets `[HUD] Style = hd` too, and each HD
choice needs its packs: HUD → HD needs `assets/hud/GPoliceHUD.bin`, Menus →
HD 4:3 needs `assets/menus/GPoliceMenus.bin` and
`assets/fonts/GPoliceMenuFonts.bin`, and Recommissioned also
`assets/monitor/GPoliceMonitor.bin` and the OpenGL 3.0+ renderer. The steps
below make the menu and monitor packs. The HUD pack and the menu font pack
are made from the game's own artwork and are not in this repository, so a
build from it greys out HUD → HD and the whole Menus row and shows the
original HUD and menus, logging one `[presentation]` line for each, for
example `[presentation] [Frontend] Style = recommissioned shows Original menus:
Menu font pack missing: assets/fonts/GPoliceMenuFonts.bin`. With your own
copies of those two packs in place, the HD HUD and the CRT room appear. The
saved styles are never rewritten. [What each choice needs](docs/GRAPHICS-MENU.md#hd-presentation)

`prepare-dev.sh` runs [the artwork build](scripts/prepare-presentation.sh).
It uses Pillow for the [six menu images](assets/menus/README.md) and
[monitor plate](assets/monitor/README.md), then FFmpeg and NumPy for the
384-frame room loop. Both architectures share the three local packs. To
upgrade an already prepared checkout, install the dependencies above and
run these commands from `gp1/` before launching.

```sh
bash scripts/prepare-presentation.sh
cmake -S . -B build
cmake --build build --target config-test frontend-art-test frontend-background-test
ctest --test-dir build --output-on-failure -R 'native-configuration|crt-monitor-assets|preserved-frontend-assets|native-frontend-(master-art|image-resources)'
```

Repeat the CMake and CTest commands with `build32` for a configured i686
tree. If a checksum differs, preserve any local edits and move the affected
pack aside before rebuilding. A missing or damaged monitor pack can prevent
CRT startup *(until 18 December 2026; it now greys out Recommissioned and
the game shows HD 4:3)*. Check the source files against their manifests and rerun the
artwork build. Keep `build/` and `build32/` directly under `gp1/` so both
players can find `assets/`.

For a separate i686 build on a multilib host, pass `-DCMAKE_TOOLCHAIN_FILE=cmake/linux-i686.cmake` when configuring a new `build32/` directory. Build `gpolice-native` there and launch with `python3 scripts/play_native.py --32`. Select `--legacy` for the OpenGL 1.4+ profile.

## Run regression tests

A quick CPU-only check builds and runs three tests covering keyboard/gamepad setup, billboard texture preservation and bloom classification. These tests use the locally generated fixtures.

```sh
cmake --build build --parallel 2 --target control-menu-input-test billboard-texture-test bloom-catalog-test
ctest --test-dir build --output-on-failure -R '^(native-control-menu-input|billboard-texture|selective-bloom-catalog)$'
```

The full CMake project and test sources are included. Use `ctest --test-dir build -N` to see the registrations. Build the relevant test binaries before invoking CTest. Some historical tests require private remastered art packs, recorded scenarios, or specific driver and audio tooling. CMake marks six art-pack checks disabled when their inputs are absent. Rerun configuration after supplying the corresponding art files. The [testing guide](docs/TESTING.md) records the setup used for those results. Running the three tests above verifies those components only.

## Find a file

| Directory | Contents |
| --- | --- |
| `src/` | Handwritten game integration, controls, audio, renderer, and configuration |
| `scripts/`, `patches/` | Disc and translation tools, framework patches, launcher and probes |
| `tests/` | Native and Python regressions, scenarios and test reference implementations |
| `config/` | Portable settings and recipes for the local disc-derived files |
| `docs/`, `assets/` | Feature manuals, studies, developer history, art specifications and research |
| `packaging/` | Linux installer source and maintainer instructions |
| `notices/`, `../shared/smaa/` | Included license texts and attributions |
| `../shared/` | Code and data both games use: the settings layout and body face, crash diagnostics, CRT geometry, OpenGL version tiers, the surface-mark rules and the pinned SMAA shader ([contents](../shared/README.md)) |

[Historical project README](PORT-HISTORY.md) · [Current feature guides](docs/README.md) · [Contribution workflow](../CONTRIBUTING.md)
