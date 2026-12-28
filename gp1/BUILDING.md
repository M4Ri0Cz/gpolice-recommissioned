# Build and test the native Linux port

**Updating an existing checkout on 26 December 2026.** Run `bash scripts/prepare-dev.sh` again from `gp1` with the imported OEM disc in `local/oem-disc`. This refreshes the native world hooks and the weapon catalogue. It also runs [catalog_surfaces.py](scripts/catalog_surfaces.py) to create `src/render/surface_catalog.h`. The table is local. Run `python3 scripts/catalog_surfaces.py --check` to compare it with your media and the [reviewed classes](scripts/surface_classes.txt). Rebuild the player after preparation. Keep the top-level `shared` directory beside `gp1`.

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
sudo apt-get install git build-essential cmake python3 python3-venv libsdl2-dev libsdl2-ttf-dev libgl-dev zlib1g-dev genisoimage python3-pil python3-numpy ffmpeg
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
The source includes the HD instruments and phosphor lettering, menu typefaces, six menu images, monitor pack, 384-frame room animation, settings faces and icons. Keep `build/` or `build32/` directly under `gp1/`. Both architectures use the same data.

**26 December 2026.** [prepare-dev.sh](scripts/prepare-dev.sh) calls [prepare-presentation.sh](scripts/prepare-presentation.sh). The [HD artwork helper](scripts/prepare_hd_packs.py) expands the two gzip archives for the HUD and menu fonts and verifies the decompressed size and SHA-256 before installation. It uses a temporary directory beside each output and never overwrites a different file. CMake also runs this check on configure, including upgrades of older workspaces. Prepare the files on a writable filesystem before mounting the tree read-only. Leave about 240 MiB free for the two expanded files in addition to your normal build space.

To repeat the presentation checks after an update, use the following commands from `gp1`.

```sh
bash scripts/prepare-presentation.sh
sha256sum -c presentation.sha256
cmake -S . -B build
cmake --build build --parallel 2 --target config-test frontend-art-test frontend-background-test menu-fonts-test hud-art-test
ctest --test-dir build --output-on-failure -R '^(native-configuration|crt-monitor-assets|preserved-frontend-assets|native-frontend-(master-art|image-resources)|menu-fonts-pack|hud-phosphor-art|standalone-gp1-tree)$'
```

A differing expanded file stops preparation. Move your edited copy aside, restore the matching archive from Git if necessary and repeat. The game still checks presentation support at launch. Incomplete packs or an older OpenGL renderer can grey out a style without rewriting the saved choice. [Artwork checks and recovery](../shared/PRESENTATION.md) · [Graphics options](docs/GRAPHICS-MENU.md#hd-presentation)

For a separate i686 build on a multilib host, pass `-DCMAKE_TOOLCHAIN_FILE=cmake/linux-i686.cmake` when configuring a new `build32/` directory. Build `gpolice-native` there and launch with `python3 scripts/play_native.py --32`. Select `--legacy` for the OpenGL 1.4+ profile.

## Run regression tests

A quick CPU-only check builds and runs three tests covering keyboard/gamepad setup, billboard texture preservation and bloom classification. These tests use the locally generated fixtures.

```sh
cmake --build build --parallel 2 --target control-menu-input-test billboard-texture-test bloom-catalog-test
ctest --test-dir build --output-on-failure -R '^(native-control-menu-input|billboard-texture|selective-bloom-catalog)$'
```

The full CMake project and test sources are included. Use `ctest --test-dir build -N` to see the registrations. Build the relevant test binaries before invoking CTest. Some historical tests require recorded scenarios or specific driver and audio tooling. CMake marks six art-pack checks disabled when their inputs are absent. Rerun configuration after supplying the corresponding art files. The [testing guide](docs/TESTING.md) records the setup used for those results. Running the three tests above verifies those components only.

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
