# GP2 Windows I3 on upstream f9d396e

See [Windows S2](WINDOWS-S2.md) for the later build results and the disposition of the compiler blockers recorded here.

I3 starts at independently accepted I1–I2 commit
`eb7094cc57e43c1d93447a60b14502beb6cc264e` with upstream
`f9d396e27ea86b8b411534c68730c1a9557199d8`. Work is isolated on
`codex/upstream-f9d396e-i3`. The [S0 graph](WINDOWS.md) and
[S1 platform contracts](WINDOWS-PLATFORM.md) keep their original checkpoints.

## Campaign and editor dependencies

Upstream moved shared player code into `woj-mission` and introduced a small
`campaign_main.cpp` entry for `woj-native-mission`. The Windows graph
compiles 71 archive units, including mission loading, video and the shared
subtitle presenter, and one campaign entry unit. The campaign uses the
monitor artwork generator, SDL2, OpenGL32, FreeType and zlib. The static
archive and campaign executable remain in the default Ninja `ALL` graph.

The portable map profile type remains available from `gped_profile.hpp`.
On Windows the campaign uses the normal view range, animation step one and
flare off without reading editor overrides. Windows excludes the custom
entry, seam commands, editor state writer and POSIX live-preview source.
The File API closure contains the monitor generator, the archive and the
player. There is no editor preview library, Custom Player, route helper or
reference executable in that Windows graph. The compiled campaign object
also has no references to the excluded editor entry points.

Linux retains the upstream reference, editor and campaign defaults. Its
preview library and route checker stay in the campaign's dependency order,
and its Custom Player still enters the shared flight code. No Linux build
was run. The accepted `gp1/` and `shared/` trees carry over byte for byte.

## Platform services and source inputs

GP2 wires subtitle settings from launch and menu updates into the shared
presenter already integrated in I2. The Windows presenter reads
`GP_SUBTITLE_PACK` as a native wide environment path and opens the bounded
pack through the S1 Windows read-only mapping. It only replaces the returned
pack after validation. CMake copies the supplied GP2 English pack to the
source build's executable-relative lookup location. Qualifying that layout
as an installed payload belongs to a later stage.

Loading art and frontend blur use the S1 current-context procedure resolver.
This keeps modern OpenGL function addresses tied to the active SDL context.
The existing mission and movie helper adapters still route Windows work
through the S1 owned child service. Their arguments cross the Windows
boundary as UTF-8 before conversion to native paths. The original Linux
helper branches remain in place.

The [I3 inventory](../cmake/i3-native-inputs.json) lists the reviewed source
paths and exact upstream hashes, including the seven supplied GP2 fonts,
the settings, subtitle and fire data and the canonical cockpit JSON.
The I3 checker verifies those files and creates the File API query before
configure. This checkout uses the supplied fonts directly. The contributor
font workflow remains part of the earlier S0 record.

## Verification and reproduction

From the worktree root, run
`python -B gp2/tools/check-windows-i3.py --prepare build/gp2-windows-debug`
before configuring the Windows Debug preset, and use the corresponding
release directory for Release. Use the existing GNU/UCRT and vcpkg inputs
documented in [Windows preparation](WINDOWS.md). The CTest
`gp2-s0-build-graph` invokes the I3 checker against the actual configure
reply and Ninja ALL rule. The private evidence is in `local/i3-evidence/`.
`check.ps1` reproduces the configure, default ALL dry run, selected build
and CTest commands for each configuration. `check-native-objects.ps1`
builds the selected production objects and monitor target, checks campaign
symbols and inventories native archive compile failures without attempting
the player link.


Debug and Release each passed **13/13** selected CTests, including both
S0 checks, all seven S1 contracts and four GP2 subtitle cases. The new
fixture links the actual shared presenter and loads the supplied pack from a
Czech directory and basename. Invalid, missing and directory candidates
leave the previously valid parser state intact and keep caption playback
disabled in fresh presenter instances. Two successive hidden OpenGL
contexts per configuration each drew 1,668 lit preview pixels. The S1
loading and child cases exercised cancellation of owned helpers.

Both configurations compiled the selected campaign entry, campaign caller,
mission loading, loading art, video, frontend blur and subtitle objects.
The monitor generator succeeded in both. The ALL dry runs included the
real player link as the final action. An archive-only keep-going build
failed in both configurations on 21 compilation units. The logs identify
the affected objects and their first diagnostics. The two observed groups
are Win32 legacy identifier macros, including `near` and `far` in the
renderer and effects headers, and an icon load in `display.cpp:109` that
passes a wide native path to SDL's narrow `SDL_RWFromFile` interface.

These blockers remain for S2, along with Windows production argument
conversion and validation of the final player link and DLLs. The I3 graph
check qualifies the planned closure and selected components. The default
ALL build has no successful result, and the final campaign PE was neither
linked nor launched. Gameplay and installer qualification remain separate.

## I3-QA-01 — checker relocation

Independent QA reproduced a graph-check failure when configuring the same
source in another folder. CMake reports the shared subtitle source with an
absolute path, and the original inventory recorded that machine-specific
prefix.

The inventory now records all compiled sources relative to the repository
root, with slash-separated paths such as `gp2/native/mission/main.cpp` and
`shared/subtitle_s1.cpp`. The checker verifies the File API source root,
resolves each compiled source relative to it when needed and rejects any
source outside the checkout. It compares the resulting complete path sets.
The 71 archive sources, one campaign entry source, dependency closure and
pinned input hashes are retained.

The registered `gp2-s0-build-graph` CTest passed 1/1 without skips in Debug
and Release at the original location and in a fresh source export at
`local/I3 QA01 relocated checkout` under the project root. Both locations
ran the preparation and configure commands. No dependency installation
or player build was needed. Controlled changes in the private export were
rejected with exit 1 for an unexpected in-tree source, an external copy
of the expected presenter and a hash-edited cockpit JSON. The restored
export passed again.

The separate `local/i3-qa01-evidence/` directory holds commands, configure
logs, JUnit, graph reports and the hashes. Run `check.ps1` from the I3
worktree root with the exported checkout, configuration and a log label.
The `check-rejections.py` probe takes that private checkout and the
original worktree's presenter path as arguments. The original independent
FAIL evidence remains intact. This is a checker-only correction. The
native archive failures and full player link remain S2 gates.
