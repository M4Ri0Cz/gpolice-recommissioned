# Windows GPed E3 — player routing and separate Play window

E3 starts at the accepted E2 checkpoint `dd0d881fa94a5c7f4cbb874e119b56f8a27a6f98`.
The opt-in `gped-windows-e3` preset adds the Windows x64 Custom Player,
Route Checker and owned session worker as explicit targets. Normal Windows
Debug and Release presets retain their independent campaign graph. The E3
GP2 executable advertises its own campaign role. The Custom Player
advertises format support, `stills=1` and `preview=0`. E0 remains the
editor's own viewport backend.

## Runtime and ownership

The editor keeps its existing map-format routing. The GP1 native executable
comes from the trusted library setup, version 1 GP2 maps use the GP2 player,
and supported combined City and Orbital formats use the Custom Player.
Windows checks the PE machine and image kind before invoking trusted
binaries, checks capability replies, and revalidates the pinned executable
identity before launch. The route checker is beside the selected Custom
Player. It consumes the same bounded input and steering/collision resources
as before. Users provide the library inputs, never an executable path in a
map. The GP1 check uses its accepted version 2 configuration contract.

On Windows the F5 command starts a separate window. Qt launches the owned
worker, which uses the existing Windows Job Object service to run the local
Python session entry point. The worker compiles the map in its private run
directory and launches the verified player. The native Custom Player checks
the Unicode mission path, staged profile and session record before creating
the window. The session owns config, home, state, cache, saves and temporary
files. The editor restores its layout after process exit. Stop requests
cancellation through the job owner, with a bounded kill fallback. Cleanup
briefly retries transient Windows sharing failures as player handles close.

Stills Review queries the actual Custom Player. Import converts the staged
image, records its metadata and publishes the original image with its
sidecar using the existing project transaction. A missing or incompatible
capability remains an actionable error.

## Private reproduction

Set the accepted LLVM-MinGW and vcpkg variables as for the normal Windows
GP2 build. Configure and explicitly build the E3 targets:

```powershell
cmake --preset gped-windows-e3 -S gp2 -DVCPKG_INSTALLED_DIR=<accepted-dependencies>
cmake --build build/gped-windows-e3 --parallel 2 --target gped-owned-worker gped-player gped-routes woj-native-mission
```

Stage the accepted app-local dependencies, S3 cockpit and stock audio
inputs, and E0 Qt preview DLL. Use the private Qt/Pillow/Cairo/NumPy runtime
from E2 and a local Python with the S3 import dependencies. Point
`GPED_GP1_ROOT`, `GPED_GP1_DATA`, `GPED_GP1_BINARY`, `WOJ_CUE`,
`WOJ_NATIVE_BINARY`, `GPED_PLAYER`, `GPED_PREVIEW_DLL` and
`WOJ_FFMPEG` at the trusted files. Keep XDG, AppData and temporary paths
isolated. The private evidence includes a runner that supplies those
project-specific paths. The ordinary editor launch is described in the
[E2 guide](GPED-WINDOWS-E2.md).

```powershell
<python> -I -B -X utf8 gp2/verification/gped-windows-e3.py <qt-deps> <other-deps> <scratch>
```

## Developer results

The probe used actual binaries for all three roles and rejected malformed PE,
a mismatched role and an invalid private session. The real Route Checker
completed six motorway drives with 960 samples, rejected the same journey on
an empty city and rejected a malformed request. Qt Stills Review converted a
synthetic PNG, imported it and verified the committed image and sidecar from
the reopened portable project. The source PNG was unchanged.

The actual Qt action bound to F5 compiled and opened separate windows for
Custom City, GP2 and GP1 projects in a Czech/CJK scratch path. Automated
close events returned all three roles to editing. An additional Custom run
used Stop. The probe checked the owned PIDs and session directory after
each return. City v3 and Orbital v2 also compiled into valid Custom Player
mission folders. Those additional packages were checked without launching
flight. The window probe invokes the QAction directly; no physical key press or
interactive gameplay acceptance is claimed. Both normal Windows campaign
graph checks passed, and the E0–E2 storage and native preview source paths
were preserved.

The tested scope is startup, routing, task ownership, route checking and
Stills import. Full mission play, exhaustive map compatibility, Linux
runtime, advanced live preview, embedding and installer integration remain
outside this result.

## Independent acceptance

Independent QA issued a technical startup and tooling PASS on
`979540f5f72a96e278920f74f13abe78f061dbab`. QA independently checked the
three player roles, Route Checker and F7. It repeated actual Qt Stills
conversion and import and verified the stored image and metadata in a new
OS process. This qualifies the Stills import deferred from E2. Applying the
imported texture in a live mission remains unverified.

QA verified normal close in all three roles, Custom Stop and Restart, editor
close with a player open, and cleanup after an invalid session or cancellation
during preflight. The ordinary campaign graph results were reviewed from
developer evidence. QA did not produce new ALL builds or run the Debug
Custom Player. Linux runtime, timeout injection, prolonged play, hardware
audio and live gameplay remain open. The existing full install check still
requires preview protocol 1. Windows E3 reports `preview=0`. E5 must report
the supported readiness scope. The private E3 backlog entry indexes the
independent report and evidence.
