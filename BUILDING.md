# Building GP1 for Windows x64

The current Windows source targets upstream `1002ef5` and requires both
`gp1/` and `shared/`. C and C++17 use the pinned GNU/UCRT toolchain; GP2 is not a
build input. See [accepted validation and limits](gp1/docs/WINDOWS-UPSTREAM1002.md).


This is a source build, not a Windows installer. Use ASCII paths for the checkout,
tools and profiles; ASCII spaces are supported. Allow several GB for private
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

Supply a TrueType font that you may use locally. The upstream contributor-font
helper creates shared body and GP1 title faces with `--gp1-only`; it does not fetch or publish
commercial art. These faces may differ from private playtest builds.

```powershell
python gp1/scripts/bootstrap_windows.py --font <path-to-your-font.ttf>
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
or redistributed. Original inputs remain read-only. Optional presentation/audio
packs are not a build prerequisite.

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
