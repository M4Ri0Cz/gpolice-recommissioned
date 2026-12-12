# Build and test the native Linux port

**Windows fork:** use [the root Windows build guide](../BUILDING.md). The instructions below remain the Linux workflow.

This is the 6 December 2026 Beta 2 contributor source. Run the commands below from the `gp1/` directory. Work in your own checkout on x86-64 Linux. The instructions use Ubuntu or Linux Mint, Python 3.11 or newer, CMake 3.20 or newer, and an OpenGL-capable desktop for playing. Allow several GB for the disc import and generated code. The first build can take tens of minutes.

## Set up a checkout

From `gp1/`, install the development dependencies and fetch the pinned Python packages and recompilation framework. Git and pip need internet access for the first bootstrap. The framework revision is stored in `evidence/pcrecomp-commit.txt`. The bootstrap verifies and applies the project’s patches. The SDL libraries come from the system package manager.

```sh
sudo apt-get update
sudo apt-get install git build-essential cmake python3 python3-venv libsdl2-dev libsdl2-ttf-dev libgl-dev zlib1g-dev genisoimage python3-pil fonts-dejavu-core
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

The font helper prepares missing settings faces from the supplied TrueType font. The contributor INI selects original menu and HUD artwork so a developer can run the game using the disc alone. The player beta also has remastered menus, fonts, HUD and monitor art. The [art guides](assets/menus/README.md) describe the formats and builders. Work on the optional packs requires separately supplied assets.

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
| `notices/`, `third_party/smaa/` | Included license texts and attributions |

[Historical project README](PORT-HISTORY.md) · [Current feature guides](docs/README.md) · [Contribution workflow](../CONTRIBUTING.md)
