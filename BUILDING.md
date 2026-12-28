# Building G-Police, Weapons of Justice and GPed on Windows x64

## Prepare an isolated source tree

Keep a clean committed source checkout. Supply a separate local upstream Git
repository that already contains Beta 3 commit
f9d396e27ea86b8b411534c68730c1a9557199d8. The tool reads that local Git
object database and verifies the mode, blob identity and size of each held
local input. It leaves both checkouts untouched and performs no fetch.

~~~powershell
python -B tools/prepare-windows-source.py --upstream <local-upstream-repository> --output <new-build-source-folder>
Set-Location <new-build-source-folder>
~~~

The output is a separate build source tree with a local input receipt.
Keep that directory, generated assets, OEM data and executable outputs
private. Use the normal local GP1 and GP2 media import below. Prepare a
new build tree after changing the source checkout.

## Windows GP1

This is a source build, not a Windows installer. Use ASCII paths for the checkout,
and tools; ASCII spaces are supported. The new runtime separately supports
Unicode installed profiles/destinations; Unicode compiler/checkouts have not
been validated. Allow several GB for private
imported data, generation and builds. Run commands from the repository root in
PowerShell. Environment changes below affect that shell and its children only.

## Tools and pinned dependencies

Use Git for Windows including Git Bash, Python 3.11+, and CMake 3.25+.
The validated compiler is Windows x64 GNU/UCRT Clang 22.1.8 from
[RetroPorting-Toolchains v1.0.14](https://github.com/RetroPortingToolKit/RetroPorting-Toolchains/releases/tag/v1.0.14),
asset `cmake-clang-v1-windows-x64.zip`, SHA-256
`28da9742385e7ff875b3d9311e8ed89dbdc84f27b6ecba2bc0d0acc11f6d2b4d`.
Verify `Get-FileHash` before extracting into `.tools/llvm`; `bin` must contain
`cc.exe`, `windres.exe`, `llvm-readobj.exe` and `ninja.exe`. The toolchain file
checks version/target and UCRT sysroot; CMake verifies the winpthread DLL before
staging it. MSVC is not an equivalent drop-in for the translated guest ABI.

Prepare vcpkg locally, or explicitly select an existing compatible installation:

```powershell
git clone https://github.com/microsoft/vcpkg.git .tools/vcpkg
git -C .tools/vcpkg checkout ec48c11eae9448c8c6e7739d93e06fa2433aa95f
& .tools/vcpkg/bootstrap-vcpkg.bat -disableMetrics
$env:LLVM_MINGW_ROOT = (Resolve-Path .tools/llvm).Path
$env:VCPKG_ROOT = (Resolve-Path .tools/vcpkg).Path
$env:PATH = "$env:LLVM_MINGW_ROOT\bin;$env:PATH"
$env:CMAKE_BUILD_PARALLEL_LEVEL = '2'
$env:VCPKG_MAX_CONCURRENCY = '2'
New-Item -ItemType Directory -Force .tools/vcpkg-binary-cache,.tools/downloads | Out-Null
$env:VCPKG_DEFAULT_BINARY_CACHE = (Resolve-Path .tools/vcpkg-binary-cache).Path
$env:VCPKG_DOWNLOADS = (Resolve-Path .tools/downloads).Path
$env:VCPKG_BINARY_SOURCES = "clear;files,$env:VCPKG_DEFAULT_BINARY_CACHE,readwrite"
New-Item -ItemType Directory -Force .tools/vcpkg-registries,.tools/tool-temp | Out-Null
$env:X_VCPKG_REGISTRIES_CACHE = (Resolve-Path .tools/vcpkg-registries).Path
$env:TEMP = (Resolve-Path .tools/tool-temp).Path
$env:TMP = $env:TEMP
```

`vcpkg.json` pins that baseline, SDL 2.32.10#1 and SDL_ttf 2.24.0, using the
`x64-mingw-ucrt` overlay triplet. Presets use these environment-selected roots
and project-local `build/windows-dependencies`. The first dependency build needs
internet access. No old developer cache or global tool configuration is required.
For a clean-bootstrap check, start with empty download, binary-cache, registry
and `build/windows-dependencies` directories. The `clear` binary-source prefix
prevents inherited cache feeds from supplying packages. The registry/temp
directories must exist before invoking vcpkg. Do not delete a working installation
or somebody else's cache to obtain an empty target; use a new checkout instead.

## Owned data and preparation

The pinned checkout supplies the body, title and subtitle faces and the fire
artwork. Use the supplied files for reproducible builds. The optional
`--font` argument is for contributor checkouts missing the body or title face.

```powershell
python gp1/scripts/bootstrap_windows.py
```

Bootstrap creates `gp1/.venv`, installs pinned requirements plus Pillow 11.3.0,
checks out pcrecomp at `gp1/evidence/pcrecomp-commit.txt`, and applies 37 patches.
Unrecognized edits to patch-touched framework files are refused. Linux users retain the
original bootstrap/generation workflow in `gp1/BUILDING.md`.

Import your supported PC OEM v1.19.2 disc into `gp1/local/oem-disc` with the
existing `gp1/scripts/import_disc.py`. This needs functioning `isoinfo`; Git Bash
does not supply it. Use a Windows-compatible ISO tool in the process PATH or run
the importer on Linux/already available WSL and copy its output. WSL is optional
and never installed by these scripts. See [the edition/import guide](gp1/INSTALL.md).

With compatible `isoinfo` available in the invoking environment:

```powershell
& gp1/.venv/Scripts/python.exe gp1/scripts/import_disc.py --bin <owned-disc.bin> --output gp1/local/oem-disc
& gp1/.venv/Scripts/python.exe gp1/scripts/prepare_windows.py --media gp1/local/oem-disc --bash 'C:\Program Files\Git\bin\bash.exe'
```

`--media` can instead name an existing verified import. Required files are copied
once into the ignored local directory; different existing files are refused.
Preparation verifies the OEM EXE and ten CD-audio tracks, regenerates defaults,
fixtures, snapshot, translated C and graphics catalogues, then checks canonical
reference-table digests. It invokes the original `lift.sh` sequence with Windows
Python; Linux defaults remain unchanged. Generated outputs must not be committed
or redistributed. Original inputs remain read-only. Optional remastered audio
packs are not a build prerequisite. Preparation verifies or restores
the two supplied compressed HD packs and verifies the local surface catalogue.

Preparation reuses an existing snapshot only after comparing it with a fresh
upstream extraction in private scratch space; its metadata must also agree.
Missing snapshot/metadata files are created exclusively, and conflicting or
reparse outputs are refused. Repeating preparation does not overwrite the
retained original snapshot.


## Configure, compile and check

```powershell
cmake --preset windows-release -S gp1
cmake --build build/windows-release --parallel 2
& gp1/.venv/Scripts/python.exe gp1/scripts/play_windows.py --check
```

To reuse an existing compatible vcpkg installation without changing it,
configure with `-DVCPKG_MANIFEST_INSTALL=OFF` and set
`-DVCPKG_INSTALLED_DIR` to that dependency directory. Otherwise let the
preset install dependencies in the new build directory. Never point a
manifest-install build at a dependency directory used by another checkout.

For Debug substitute `windows-debug` / `build/windows-debug`, and pass
`--build build/windows-debug` to the launch helper. Keep staged SDL/compiler DLLs
beside `gpolice-native-windows.exe`, including `libc++.dll`, `libunwind.dll`
and `libwinpthread-1.dll` from the selected compiler. Do not fetch arbitrary
replacement DLLs or rely on compiler PATH when running the application.
`check_windows_dll_closure.py --help` describes the static dependency check.

```powershell
$env:SDL_AUDIODRIVER = 'dummy'
ctest --test-dir build/windows-release --output-on-failure --parallel 1
ctest --test-dir build/windows-debug --output-on-failure --parallel 1
& gp1/.venv/Scripts/python.exe gp1/scripts/verify_patches.py
```

`ctest --test-dir build/windows-release -N` lists all registrations. Optional
HQ-motion, official-font identity and legacy-font checks are explicitly disabled
without their exact optional inputs or when contributor faces are used. Disabled
is not passed. Private benchmark baselines/logs and historical reports are not
build prerequisites. See [current validation](gp1/docs/WINDOWS.md).

## Windows GP2 and GPed

Use the same pinned Win64 UCRT toolchain. Build the GP2 vcpkg manifest with
its pinned baseline and triplet in a local dependency directory. Keep SDL2,
FreeType, zlib and compiler DLLs beside their players.

~~~powershell
python -B gp2/tools/check-windows-i3.py --prepare build/gp2-windows-release
cmake --preset gp2-windows-release -S gp2 "-DVCPKG_INSTALLED_DIR=<local-dependency-dir>"
cmake --build build/gp2-windows-release --parallel 2
cmake --build build/gp2-windows-release --parallel 2 --target `
  woj-save-check woj-campaign-profile-check woj-display-check woj-presentation-check `
  woj-controls-check woj-frame-interpolation-check woj-frame-pacing-check `
  gp2-s0-input-check gp2-s1-files gp2-s1-child gp2-s1-crash gp2-s1-gl `
  gp2-s1-mapping-c gp2-s1-loading gp2-s1-gl-c gp2-i3-subtitles
ctest --test-dir build/gp2-windows-release --output-on-failure --parallel 1
~~~

Use the equivalent Debug preset and preparation directory for a Debug
build. Set WOJ_CUE to your original European PAL CUE and WOJ_NATIVE_BINARY
to the resulting standalone woj-native-mission.exe. Use locally installed
Python with Pillow and NumPy. Set WOJ_PYTHON and WOJ_FFMPEG to explicit
process-local tools when needed. Put WOJ_MENU_CACHE, WOJ_MISSION_CACHE and
WOJ_VIDEO_CACHE in private writable directories. Start with
python -B gp2/play --native --menu. The importer prepares local caches
from the matching BIN referenced by the CUE.

Before editor checks, follow the [GP2 cockpit, UI and disc-audio prerequisites](gp2/README.md#prepare-your-game-libraries)
in the isolated tree. Use your locally prepared PC data and original PAL CUE
for the cockpit, cursor and emblem commands. Keep an existing prepared audio
index or create the documented stock-disc index when it is absent.

Prepare the graph query in each editor build directory before configuring its
preset. Follow the [E0 DLL build and manual staging procedure](gp2/docs/GPED-WINDOWS-E0.md#build-and-stage-the-preview-dll)
for basic native Qt preview. The E3 preset builds the Windows Custom Player,
Route Checker and owned worker. Use
compatible x64 PySide6, Shiboken, Pycairo, NumPy and Pillow in a local
Python environment. Consult the Windows [E3 guide](gp2/docs/GPED-WINDOWS-E3.md)
for individual role paths. For GPed set GPED_GP1_ROOT, GPED_GP1_DATA,
GPED_GP1_BINARY, WOJ_CUE, WOJ_NATIVE_BINARY, GPED_PLAYER and
GPED_PREVIEW_DLL to the local game and tool locations. Use the E3 GP2
campaign player for editor F5. Point XDG config/data/cache/state and TEMP
to private writable locations, then launch python -B gp2/GPed.

The Windows editor advertises stills=1 and preview=0. Basic Qt preview
does not satisfy the upstream advanced-preview check. The Windows GP1
offline film exporter and GPed embedded or live preview are outside this
source update.
