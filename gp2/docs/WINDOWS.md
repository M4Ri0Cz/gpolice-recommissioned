# Windows x64 preparation — S0 and S1

For the native player build, Unicode command line and current DLL verification, see [Windows S2](WINDOWS-S2.md).

For the later f9d396e campaign graph and regression results, see [Windows I3](WINDOWS-I3-F9D396E.md). The S0 inventory below is historical.

S0 received independent QA PASS at `1345cdb`. The owner subsequently activated
S1, implemented in this same isolated worktree. The current [Windows platform
services guide](WINDOWS-PLATFORM.md) describes S1 ownership, tests and remaining
boundaries. S2 is not activated. The original S0 record below remains evidence
for its named checkpoint, including the then-existing CRT compile blocker.

## S0 groundwork (historical checkpoint)

The S0 source change implements the approved first stage of a Windows port of
the native C++ Weapons of Justice player. It starts at Windows source
`ef2cd2e6025dd92175a0b8ad28f5a22145e7b80f`, with GP2 exactly at upstream
`1002ef5c8358039c971f25a1e55968a027fb2d84`. **S0 is a configure/build-graph and
input-validation result, not a working Windows game.** Platform services, full
native linking, media preparation, gameplay and packaging require separate stages.
No GPed or reference-backend Windows port is provided.

## Native graph and dependencies

`GP2_BUILD_REFERENCE` and `GP2_BUILD_GPED_PREVIEW` are explicit CMake options.
Both default to ON so the existing Linux build workflow keeps its reference host
and preview library. Windows presets set both OFF; the reference executable and
the entire preview shared library are then absent, including the preview's ELF
link flags/dependency edge. `woj-mission` stays a real static library containing
62 original C++ units and `woj-native-mission` a real executable with three more.
No crash, audio, video or other unsupported unit was removed. Optional monitor
art may add its existing data-generation utility, never an editor/reference host.
The audited source list is in `cmake/s0-native-sources.json`.

`CMakePresets.json` uses the existing root Clang 22.1.8 GNU/UCRT toolchain and
`x64-mingw-ucrt` triplet. GP2 has its own `vcpkg.json`: SDL2 2.32.10#1, FreeType
2.15.0#0 and zlib 1.3.2#3, pinned to registry baseline
`ec48c11eae9448c8c6e7739d93e06fa2433aa95f`. FreeType and zlib are direct
requirements, not assumed side effects of GP1's SDL_ttf. The GP1 manifest,
presets, shared CMake and runtime sources remain unchanged.

The Windows presets disable manifest auto-install and default to an independent
project-local dependency directory. Supply an explicit existing validated prefix
for reuse. The developer validation reused its declared read-only installed
prefix; it did **not** exercise a new dependency bootstrap or download packages.
CMake receives an explicit Python3 interpreter for generators and S0 checks,
instead of resolving an arbitrary `python3` from the process PATH. CMake 3.25 or
newer is required for these presets; the Linux project's 3.16 minimum is retained.

## Canonical and contributor inputs

Keep `gp1/`, `gp2/` and `shared/` together. The game uses the tracked first-game
weapon-effect mesh header, not its lift, generated OEM C or pcrecomp framework.
The display verification oracle is a separate EXCLUDE_FROM_ALL consumer of GP1
data and is not a native player dependency.

Run `tools/prepare-windows-s0.py --font YOUR_LOCAL.ttf` with a Python environment
containing Pillow. It calls the existing root `tools/prepare-contributor-fonts.py`,
which creates missing settings/title atlases and seven contributor TTF paths.
Existing prepared faces are retained and checked unchanged; generated faces are
development substitutes, not a claim of approved original styling. Supply only
fonts you may use locally. No font or media is downloaded or added to Git.

The wrapper verifies the existing importer pin and exact Git blob for
`gp1/assets/cockpit/extension.json`. It can replace CRLF checkout bytes with that
same canonical blob, but refuses edited content. The targeted root `.gitattributes`
rule keeps this file LF on subsequent checkouts. In an isolated source tree
materialized by the root preparation tool, the wrapper checks the cockpit entry
in the hydration receipt and independently hashes the local bytes against the
same importer pin. The isolated tree does not need a Git checkout or rewrite
the cockpit file. The canonical SHA-256 remains
`a26363faa24835a4b9687debb8096f9522d89bf034870c55c4e97a417e593a92`; the importer
and its guard are unchanged. No general JSON rewrite or hash bypass occurs.

The wrapper also creates CMake File API queries **before** configuration. A
query written during configure is too late for the first reply. Native Windows
S0 configuration diagnoses a missing query instead of silently omitting graph
verification. Private input hashes, source font/generator identity, Pillow version
and retained-face provenance are written to `.local/s0/input-provenance.json`.
That file and all binary fonts/atlases remain local.

## Reproduce the S0 checks

From a clean source checkout, set these variables only in the working PowerShell
process. Use an existing compiler, vcpkg checkout, dependency prefix and Python
with Pillow; no system install or global PATH change is needed. The dependency
prefix contains the triplet subdirectory, not just its `share` folder.

```powershell
$env:LLVM_MINGW_ROOT = '<existing-clang-toolchain>'
$env:VCPKG_ROOT = '<existing-vcpkg-checkout>'
$py = '<existing-python-with-Pillow.exe>'
$deps = '<existing-vcpkg-installed-prefix>'
& $py -B gp2/tools/prepare-windows-s0.py --font '<local-font.ttf>'
cmake --preset gp2-windows-debug -S gp2 "-DVCPKG_INSTALLED_DIR=$deps" "-DPython3_EXECUTABLE=$py" "-DGP2_S0_INPUT_PROVENANCE=$PWD/gp2/.local/s0/input-provenance.json"
cmake --preset gp2-windows-release -S gp2 "-DVCPKG_INSTALLED_DIR=$deps" "-DPython3_EXECUTABLE=$py" "-DGP2_S0_INPUT_PROVENANCE=$PWD/gp2/.local/s0/input-provenance.json"
cmake --build build/gp2-windows-debug --target gp2-s0-input-check --parallel 2
cmake --build build/gp2-windows-release --target gp2-s0-input-check --parallel 2
ctest --test-dir build/gp2-windows-debug -L gp2-s0 --parallel 1 --output-on-failure
ctest --test-dir build/gp2-windows-release -L gp2-s0 --parallel 1 --output-on-failure
```

An absolute CMake executable is preferable when the shell has several versions;
the recorded validation used CMake 4.4.4. Tools/TEMP/logs and binary directories
belong on the project's selected drive. This is a developer source workflow,
not an installer or a game launcher.

The two S0 checks exercise different things. `gp2-s0-input-check` compiles the
actual generated settings atlas, three TrueType faces, config and CRT headers,
then validates their format/content. It does not link `woj-mission` or replace
the player. `check-windows-s0.py` reads the real File API/cache/Ninja ALL graph,
requires the two Windows exclusions and x64 GNU target, checks all 65 original
units and pinned/provenance inputs, and reports generated-header hashes.

Seven existing native checks are also registered: saves, campaign profile,
display/config, presentation, controls, interpolation and pacing. They retain
their real EXCLUDE_FROM_ALL targets and private scratch/HOME/TEMP settings.
Registration does not make them Windows-buildable. S0 did **not** build or run
them, disable them or count them as skipped/passed. `ctest -N --show-only=json-v1`
lists all nine registrations. Full CTest execution requires later native library
and test-closure work; use the S0 label for this stage. Existing audio wrapping
and GPU verification tools remain outside this initial registration.

## Validation and limits, 26 December 2026

Developer checks passed Debug/Release configuration and 2/2 S0 tests per build,
with no S0 failures/skips in the final run. All 65 native units remain present;
the selected native closure and ALL rule exclude GPed/reference. A fresh GP2
configuration also passed while this checkout's GP1 generated C, pcrecomp and
snapshot were temporarily unavailable, then restored. Shared mesh/source headers
and declared fonts/dependencies remained available. No game media was imported.

Default-option graph comparison retained all 114 original target types and C++
source lists, including reference/preview when ON. This is a structural check
on the Windows host, **not** a new Linux compile/runtime pass. Linux build/test
execution remains unverified here. The original Linux build script and all
runtime/shared sources are unchanged. GP1 Debug/Release presets configured and
passed config-store plus settings-font checks, 2/2 in each, using their own
unchanged manifest and private prepared GP1 inputs.

Contributor generation also passed in an empty owned fixture without the old
GP1 preparation cache. Exact supplied faces used in this checkout are recorded
separately in provenance. A fresh autocrlf=true checkout of the extension matched
the LF pin; CRLF/edited inputs and the reference-enabled graph were rejected by
negative checks. Debug/Release generated headers have matching fingerprints.

One initial S0 test failed because the File API request had been created too late;
the preparation/query ordering correction and original log are retained. The
bounded native executable build failed in both configurations at the unchanged
CRT monitor's POSIX `setenv`/`unsetenv`. No native executable or link/DLL closure
is claimed. Further audited process/crash/filesystem/C++ path/GL-dispatch issues
remain S1/S2 work, not fixed by omitting sources or suppressing link failures.
No game, VM, BIOS, GPed, GPU, Save/Load or campaign acceptance was run.

S0 ends with local source/evidence handoff for independent QA. S1 needs separate
owner activation. No push, release, upstream communication or distribution is
authorized by this result.
