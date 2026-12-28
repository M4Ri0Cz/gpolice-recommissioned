# Windows GPed E2 — Qt workspace and project round-trip

E2 uses the existing Qt editor on Windows x64. The entry point selects Qt
on Windows and reports a missing Qt installation instead of attempting the
GTK frontend. `GPED_PREVIEW_DLL` optionally directs Windows to the accepted
E0 preview DLL using an absolute path. Keep its app-local C++ runtime DLLs
next to it. Qt owns the viewport context and framebuffer. The ordinary
editor renderer draws the map and the existing DLL supplies native preview
postprocessing inside that context. Linux keeps its normal frontend and
preview-library lookup.

## Private setup

Use the accepted x64 CPython 3.13 runtime. Reuse the E0 wheel cache or
download the exact wheels listed in
[the Windows requirements](../verification/gped-windows-e2-requirements.txt).
Install only to a private dependency folder, including on QA hosts:

```powershell
python -m pip install --only-binary=:all: --require-hashes --no-index --find-links <wheel-folder> --no-compile --target <deps> -r gp2/verification/gped-windows-e2-requirements.txt
```

Set `GPED_GP1_DATA` to the authorized GP1 PC OEM data folder and
`WOJ_CUE` to the authorized PAL GP2 CUE. Use the existing S3 cockpit input
under the ignored `gp2/assets/cockpit`. Set `XDG_CONFIG_HOME`,
`XDG_DATA_HOME`, `XDG_CACHE_HOME`, `LOCALAPPDATA`, `TEMP` and `TMP`
to dedicated private paths. Use `QT_QPA_PLATFORM=windows` and set
`GPED_PREVIEW_DLL` to the E0 stage. Do not copy media into the editor tree.

Run the bounded workspace probe from the repository root:

```powershell
<python> -I -B -X utf8 gp2/verification/gped-windows-e2.py <qt-deps> <other-deps> <scratch>
```

The dependency arguments may point to a single pinned target directory.
Add `--launch <project.gpedproject>` to open an existing project through
the ordinary GPed Qt entry point, without the bounded probe.

## Developer results and scope

The probe starts the actual GPed Qt entry point and uses its real Studio
window. It opens a private portable project in a Unicode path, edits the
mission title and moves its waypoint, undoes both changes, redoes them,
saves through the editor, closes the window and opens a new Studio from
disk. The title and position must match the saved values. The test captures
the rendered 3D viewport with a nonuniform image and an active native
preview target. The window stays offscreen and no playtest is launched.

This sequence passed with Qt scale factors 1, 1.5 and 2, producing
512×249, 768×374 and 1024×498 framebuffer images on the test host with
desktop OpenGL 3.2 core. It verifies the requested workspace transaction
and basic preview. It does not qualify every Plan/Elevation, model browser,
terrain, dock, drag/drop, keyboard or still-texture workflow from the wider
E2 plan. No other hardware, Linux runtime, F5 player, route checker,
advanced live preview or packaging was exercised.

## Independent acceptance

Initial independent QA issued a scoped PASS on
`6127ae544bdd4c7ed04f9887c20a8006e6799554`. Three offscreen processes used
the default Windows entry point at Qt scales 1, 1.5 and 2. Each edited a
Unicode portable project through Studio commands, performed undo and redo,
saved and opened a new Studio from disk in the same process. The 512×249,
768×374 and 1024×498 framebuffers had active E0 native targets. GTK refusal,
missing-Qt diagnostics and relative preview DLL rejection also passed.

Later completion QA used the same production checkpoint with documentation
HEAD `a2e0ce23c6fce0f30a2f287b40d7301ce50edc7f`. It saved through the Qt
dialog, exited and reopened the project in a new OS process with theme, scale
and Pair/Side layout preserved. The targeted checks covered Plan, Side and
Front, scenery browser and preview, terrain catalogue and Qt undo, tab
navigation, URL drop and Scene panel. All nine ordinary resize and layout
checks passed.

GE2-QA-01 was discovered through a diagnostic PlayHints resize that imported
Xlib. The fix moved the hint text to a platform-independent module shared
with the capture backend. Independent delta QA passed and closed the issue
on `dd0d881fa94a5c7f4cbb874e119b56f8a27a6f98`. Show/hide, resize, wrapping,
tooltip, accessibility, grab and the original workspace grab passed, with
no Xlib, GI or capture module import. Linux capture remained source-reviewed.

Stills Review originally depended on E3. Independent QA on
`979540f5f72a96e278920f74f13abe78f061dbab` passed actual conversion,
import, sidecar verification and readback in a new OS process. See the
[E3 guide](GPED-WINDOWS-E3.md) for the accepted player and tooling scope.

## Installed Windows qualification

Independent B3-FINAL-QA on E5 source
`10527b2d6149b27768840ce0845dfd208ecb6ade`, documentation HEAD
`67a8b9ff7ee1eaeb46039bd38cffe0ccad4b8a15`, bundle
`2ba49054c3be1540a68a9ce0fe28e9a0`, passed D01 and D02. The normal
installed entry point loaded editor modules and Python dependencies from
the installed revision, with no worktree on the module search path.
QA observed the active Qt/WGL preview at 512×249, edited a Unicode project,
used undo and redo, saved and loaded it in a new process. Editor scale 125
also persisted across a separate restart.

This new evidence closes B3-QA-01. The historical Developer entry probe
used E2 workspace source with installed dependencies and a preview DLL.
The installed result is specific to D01 and D02. Overall B3-FINAL-QA was
FAIL because B3-QA-02 affects GP2 menu art in a Unicode installation.
See the [E5 guide](../../BUILDING.md) for the package layout and the private
E2, E3 and B3-FINAL-QA acceptance records for the reports and artifacts.

The evidence leaves face assignment, UV editing and history, reimport,
painted textures in native gameplay, physical Windows input, Explorer/OLE
drop, live monitor DPI transitions and full editor parity unqualified.
Linux runtime, broader storage durability and concurrency, large assets,
performance and distribution rights also remain outside this acceptance.
This status has no effect on GP2 S4.
