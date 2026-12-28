# Windows GP1 integration of upstream f9d396e

Independent QA found that the default Windows build of the original candidate
failed to link the journal regression. See [I12-QA-01](#i12-qa-01--windows-journal-test-link)
for the correction and its separate verification. The results below retain
their original source and scope.

The local branch `codex/upstream-f9d396e-i1-i2` carries the Windows GP1 player
and installer source forward to the 26 December 2026 Beta 3 development
revision. It includes the upstream settings, fire and subtitle artwork and
the surface material catalogue. The [Windows build instructions](../../BUILDING.md)
cover the source-build route. [Accepted Windows evidence](WINDOWS-UPSTREAM1002.md)
and [Unicode installer evidence](../../BUILDING.md)
describe their respective earlier revisions.

## Source and merge boundaries

| Input | Commit |
| --- | --- |
| Public GP1 Windows | `ef2cd2e6025dd92175a0b8ad28f5a22145e7b80f` |
| Unicode installer QA2 | `38ddf37e6838e5b60439fcefc6f477313ac73596` |
| GP2 S0 | `1345cdb37c6425474c8f7ef5989f9080f6064fdc` |
| GP2 S1 with QA-01 correction | `c1b8b2d4d4cc45e14a9f2c2b8b2aa1fb401fafda` |
| Prior upstream | `1002ef5c8358039c971f25a1e55968a027fb2d84` |
| Target upstream | `f9d396e27ea86b8b411534c68730c1a9557199d8` |

Both Windows lines descend from the public Windows source. The S1 commit
descends from S0. The I1 merge `9cf7898fb36ee416c26becfe34bf419388b19377`
has parents `abfb53c98d45a88d68586eb24c5931934fb30186` and the target
upstream. The first parent combines the exact S1 and Unicode checkpoints.
Git fetched the pinned public object through the existing upstream remote.

The combination of S1 and Unicode had one build-guide conflict. The subsequent
upstream merge had twelve conflicts, including the GP2 player and CMake graph
since the audit's probe stopped at S0. GP1 benchmark code retains Unicode
path decoding and completion and state logs alongside upstream surface
columns and film integration. The textured submission merge keeps the
diagnostic hook and the upstream lamp path. GP2 retains the native crash
filename helper and UTF-8 paths in the moved player entry points, with the
upstream custom-player split and the existing Linux preview condition.
GP2 Windows graph verification belongs to I3.

## GP1 Windows compilation and generated inputs

The Windows graph adds surface lamps, the PC subtitle bridge and the shared
C++ presenter. The executable, observer and OEM preflight use the upstream
GNU link wrappers around the relevant translated entry points and the COM
vtable factory. The production HLE object list replaces the standalone
DirectSound compilation unit with `dsound_clock.c`, which includes the same
pinned mixer and attaches the existing observer before the SDL callback.
The Unicode player and diagnostic observer link with `-municode`. The observer
forwards wide arguments through the same game entry function. MinGW header
macros required renaming the dome near/far parameters and the surface-lamp
overflow capacity constant. The Windows GL link
uses `opengl32`; the normal Linux target uses its existing ELF GL link.

`prepare_windows.py` invokes the pinned original-disc extraction and lift,
including the updated world options and register handoffs, then verifies
the canonical disc-table digests. The additional surface catalogue generator
matches decoded textures from the same OEM import to the reviewed material
classes. A retained catalogue is checked against the media and class list.
The shared CMake helper embeds the supplied title, body, subtitle and fire
data where needed. The HD pack generator checks the compressed inputs
against the expected expanded sizes and SHA-256 values before making new
files visible and refuses conflicting retained bytes. The two large packs use
the same upstream rules during both preparation and configuration.

## Subtitle host services and limits

GP1's configuration enables the shared presenter. The PC layer observes
DirectSound playback and sends caption timing to the presenter, which
discovers a supplied pack relative to the executable or accepts the
`GP_SUBTITLE_PACK` host override. The Windows source build copies the English
pack into the build tree for that relative lookup. An absolute UTF-8 override
goes through the S1 wide environment reader and the read-only Win32 mapping
already used by the audio path. The file must have an acceptable size before
mapping, and the parser updates its output only after full validation. Linux
keeps its nonblocking regular-file read and size checks. The upstream private
track format also accepts Windows absolute Unicode paths.

Windows resolves modern GL entry points through the S1 SDL context lookup.
The existing upstream presenter rebuilds its resources when the context or
texture identity changes. A missing required entry point disables that draw.
The renderer uses the same presentation logic and settings on both platforms.

Upstream offline film extraction uses a POSIX FIFO and a spawned
`/usr/bin/sha256sum` process. The Windows source graph carries the parser and
normal replay call sites, and fails explicitly if `GP_DEMO_FILM` requests
export. A Windows encoder transport would need its own approved design.
Packaging the subtitle data for an installed revision and qualifying the
resulting payload belong to I5.

## Reproduction and evidence

Run from the integration worktree. Use the existing pinned LLVM/MinGW UCRT
toolchain, prepared vcpkg dependencies and an owned supported OEM import
as described in the [build guide](../../BUILDING.md). The private
`local/i12-evidence/` directory holds the exact commands and development checks.
The accepted installer package is a read-only reference for its setup checks.

The compiled source checkpoint is `ddd07326f32a625cfd7cdbd208bd208b9c8a0919`.
Build outputs are in `build/windows-debug` and `build/windows-release`.
The source, setup and observer binaries have the following developer evidence.

| Check | Result and coverage |
| --- | --- |
| Windows configure and build | Debug and Release built the game, campaign launcher, observer, OEM preflight and selected regression executables with Clang 22.1.8 and the existing GNU/UCRT and vcpkg inputs. |
| CMake graph and PE imports | Both graphs compile one DirectSound observer unit, one PC subtitle bridge and one presenter. The graph and linked symbol table show the eight presentation wrappers, one wide game entry, and `opengl32` on Windows. The separate copy with only GP1, shared, root build support and generated inputs configured with 436 compile commands. |
| CTest | 14/14 per configuration. The selected fixtures cover the OEM bind and refusal checks, guest environment, Unicode persistence, launcher, read-only mapping, DirectSound notifications, lifted register handoffs, graphics settings, subtitle controls, HD presentation and three hidden render queue modes. |
| Subtitle presenter | The actual Windows renderer archive opened the supplied pack from a Czech directory and basename via the wide environment. Each configuration rendered 1,668 lit caption pixels in each of two successive private GL contexts. Missing, damaged and directory inputs left caption playback disabled. The upstream pack fixture also passed 39 invalid source checks and 40 negative file, path, game and pack checks. |
| Preparation | The lift kept 177 C units and verified 160 native handoffs. The surface catalogue matched 730 textures and 10,875 identities. Repeating preparation in a separate GP1-only copy matched 183 selected input records before and after, including canonical lifted source bytes and timestamps on the protected snapshot, HD packs and surface catalogue. The snapshot and HD conflict checks preserved the modified test files. |
| Installer infrastructure | 28 synthetic transaction tests, six runtime-record tests, and three native helper checks per configuration passed. The transaction suite used a short private scratch root to stay within the installer's 120 UTF-16 code-unit destination limit. The accepted bundle's manifest and setup hashes matched the existing handoff. |
| Offline film platform contract | A private probe returned success with film disabled and status 2 with the expected Linux pipe/helper diagnostic when film export was requested on Windows. |

The binary SHA-256 values are
`c4a6a33b498faf02e5d6afb66741a4884daafe798f670fffaa4d7df83b2c19ae`
for Debug and
`17fe12310c38de75e9068d746c014eb37313464a2218b16d31d9771f3c8586af`
for Release. See `debug-graph.json`, `release-graph.json` and the corresponding
PE imports, plus `input-manifest.json` for asset sizes and SHA-256 values.
`build.ps1` reproduces the Windows preset commands with the selected
dependencies. The `*-tests-final.xml`, `*-presenter-final.log`,
`setup-native/native-results.json`, and `prepare-reuse.log` files carry the
results. `preparation-hashes.py` records the generated-source and protected
file comparison. The logs and generated files contain private local paths
and stay with the worktree.

Linux retains the standard GNU/ELF target and POSIX film and subtitle paths.
This Windows host has no WSL environment, so actual Linux compilation and
execution remain open. The focused developer fixtures leave campaign
playthrough, dialogue timing and installed-payload qualification to their
respective QA stages. Independent QA can use the two exact build outputs
and run the same checks from private folders with copies of owned media
and profiles.

## I12-QA-01 — Windows journal test link

Independent QA reproduced the linker failure in Debug and Release at
`ddd0732`. The journal target already compiled the real recorder and replay
code in `demo_tools.c`. After the upstream merge that file references the
film reader and the camera lens interface. The player linked both, while the
enabled journal executable in the default build omitted them.

The journal target now compiles the production Windows `demo_film.c`. The
fixture implements only the camera callback at its existing test boundary
and fails if the ordinary journal lifecycle requests a film lens change.
The journal, clip publication and failure-path assertions still exercise
the real recorder and Windows file storage. Offline film export continues
to require the Linux pipe and helper. See [Demo controls and storage](DEMO-TOOLS.md).

Both Windows presets configured. Running the documented default build command
`cmake --build build/windows-<config> --parallel 2` linked
`windows-demo-journal-test.exe` in Debug and Release. Both overall builds
returned status 1 at the separate `windows-weapon-fx` target. Its
`weapon_fx.c` includes the upstream fire card code, which references zlib's
`uncompress`, but the fixture's link line omits zlib. This dependency is
outside the approved journal correction. See
[I12-QA-02](#i12-qa-02--windows-weapon-fixture-link) for the later fix.

`windows-demo-journal-lifecycle` passed 1/1 in each configuration with zero
skips. It checked the Unicode scratch directory, journal ownership and
cleanup, clip publication and collisions, and retention after an induced
storage failure. The separate probe linked the production film unit and
returned 0 with film disabled and 2, with the Linux pipe/helper diagnostic,
when `GP_DEMO_FILM` was set. No mission replay or campaign was run.

The private evidence is in `local/i12-qa01-evidence/`. Run `check.ps1` from
the worktree root with `debug` or `release` for the configure, default build,
targeted journal build and CTest commands. The logs preserve both build
outcomes, and the JUnit reports identify the executed lifecycle test.
`check-film.ps1` reproduces the platform probe. This is a developer delta
for independent QA. The earlier independent FAIL remains on record.

## I12-QA-02 — Windows weapon fixture link

Independent QA confirmed I12-QA-01 closed on `27904a8`. Its separate QA-02
finding reproduced the remaining default build failure in both configurations.
The Windows `windows-weapon-fx` test compiles the production `weapon_fx.c`
directly. Its fire card code expands the embedded atlas through zlib's
`uncompress`, so the test executable needs its own link dependency.
It now uses the existing CMake target `ZLIB::ZLIB`, which selects the
appropriate import library for each configuration. The existing assertions
exercise the real effects code and atlas path with a synthetic renderer.

The normal default build, `cmake --build build/windows-<config> --parallel 2`,
returned 0 for both presets. The registered `windows-weapon-fx` CTest
passed 1/1 in Debug and Release with zero failures and skips. The built
executables import `uncompress` from the configuration-specific zlib DLL.
The test logs include deliberately induced renderer failures that assert
fallback behaviour. The lifecycle result for I12-QA-01 is covered by its
previous independent delta QA.

Private reproduction files are in `local/i12-qa02-evidence/`. Run
`check.ps1` from the worktree root with `debug` or `release` for the
preset configure, default build, explicit target build and the exact
CTest filter `^windows-weapon-fx$`. The directory contains the full logs,
return codes, JUnit output, PE imports and hashes. These are developer
results for independent delta QA.
