# GPed retail command matrix

<a id="reviewed-popouts"></a>
## Opening tools · 25 December 2026

| Action | Result |
| --- | --- |
| Block, Road, Plan route or Terrain blocks | Opens City construction separately. Reuses its current position while open. |
| Window panels, Scenery browser, Actor browser or Materials | Opens a separate window. |
| Dock, then close and reopen | Attaches until closed. The next open floats. |
| F6 | Temporarily hides or restores the workspace panels. |
| Restart, Restore workspace… or Reset workspace | Automatic startup floats panels. An explicitly restored named arrangement can attach them. Reset clears them. |
| Search All for `confirmed` | Shows all 6,955 reviewed stock designs with both supported libraries. |

[Worked examples](GPED.md#reviewed-popouts)

<a id="city-library-grid"></a>
## City Construction · 25 December 2026

| Scope | Command or control | Result |
| --- | --- | --- |
| Objects | Ctrl+Shift+P → Terrain blocks | Browse without arming a brush |
| Cells | Tools → Block → Place blocks | Pick a target or drag a block to Plan |
| Library | Arrows, star beside search, star beside preview, × and Reset filters | Navigate, filter favourites, save an exact origin or remove filters |
| Preview | Left drag, right drag, wheel, double-click | Orbit, pan, zoom, reset |
| Placement | R / Shift+R, PgUp / PgDown, Enter, Esc | Turn, adjust height, place a pending design or cancel. Occupied targets need Replace… |
| Contents | Enter on a selected cell, Edit contents, Ctrl or Shift, double-click | Enter the scope, extend selection, inspect exact properties |
| Build | Pin point, Backspace, Preview stroke, Apply changes | Review an 8 × 8 stroke before writing. Manage linked prefabs contains unlink, explode and revert |
| Roads | Check adjoining cell, Plan route, Inspect connections | Single checked extension, multi-cell planning or sample review |
| Map focus | Ctrl+Z, Ctrl+Shift+Z, F7, F5, Shift+F5 | Undo, redo, Check, Play, stop and edit |

Existing command identifiers and custom shortcuts remain valid. See the [walkthrough](GPED.md#city-library-grid).

**25 December 2026 · Drag the 3D camera.** In Qt GPed, choose **Objects → Select** (1), then left-drag the yellow circle or its direction wedge in Plan, Side or Front. The 3D preview follows immediately. Right-click **Move camera here** still works. [Recovery and follow](GPED.md).

**21 December 2026 · [Street connections in Plan](GPED.md#street-fit).** In Road, a single click sets a starting square. Drag directly or after that click. Release to fit automatically. Holding the pointer still shows the checked green path. Amber means checking. Red means blocked. The amber perimeter marks the wall. Drag onto a standard Street for a T or across it for a crossing. Esc cancels and Ctrl+Z restores the previous roads together. Multiple clicks still create a manual route with Enter to apply.

**21 December 2026 · [Plan controls in a combined City](GPED.md#plan-drag).** Road opens Street. Drag to check and place. Click to pin a manual route. Right-click Road for **Within one block (8 × 8)**. Block offers a single drop from a Library row or **Drag to Plan**, brush painting across empty cells, a centre drag to move a placed block, and a drag from an edge handle for Street. The Plan menu switches tools and recalls recent blocks. **R / Shift+R** turn, **Esc** cancels and **Ctrl+Z** reverts a complete drag. Release outside Plan to discard. Review other road types with **Enter**.

**21 December 2026 · Anchored camera drags.** Right-drag in 3D to look around or in Plan, Front or Side to pan. After the drag threshold the pointer stays hidden and is repeatedly returned to the first press on X11/XWayland. Release the last button or press Esc to finish. Switching applications releases capture without moving the pointer back into GPed. Ordinary clicks, selection and object edits keep their previous controls. Restart GPed after changing display scale. If forced to native Wayland, global pointer return is unavailable. Use the normal launcher with XWayland available.

<a id="stills"></a>
## Still textures · 19 December 2026

| Qt action | Control and effect |
|---|---|
| Save a copy as project… | File menu. Make a separate map folder including just its bound stills |
| Project textures | Window → Assets. Opens Project → Sources. No placement or binding |
| Import image… | Browse or drop a local PNG, JPEG, BMP or TGA. Import creates a new ID |
| Convert… / Reimport… | Review the current source or choose a revised file. Replace shared source keeps its ID |
| Undo import / Redo import | Sources buttons. One guarded conversion step |
| Assign… | Enters surface inspection. Ctrl+Shift+I also toggles it. T over a textured scenery face opens the assignment dialog. Esc exits |
| Ctrl+Z / Ctrl+Shift+Z | Undo / redo face or mapping edits in the active map |
| Find uses / Relink… | Check saved and open users / restore the original by digest |
| Manage | Rename or move, duplicate, change explicit mission uses, resolve a duplicate ID or delete unused artwork |
| Settings → 3D renderer | Select Editor, Native · Custom Player, Retry native or Renderer details… |
| Check flight appearance / Restore previous renderer and range | Same submenu in Qt and GTK. Temporarily request Native with Flight fog, then return. No default key. [Controls](GPED.md#flight-check) |
| F7 / F5 / F8 / Shift+F5 | Check, play from the actual start, release mouse, stop. Restart relaunches the snapshot |

No new mission opcode. `./GPed --check-install` reports stills 1 on the Custom Player. `./GPed --check "Night Shift/project.gpedproject"` checks every map when run from its parent folder. [Complete workflow and troubleshooting](GPED.md#stills).

<a id="live-6b"></a>
## Installed Row 6b controls · 19 December 2026

| Where | Action |
|---|---|
| Games → GPed or `./GPed` | Open the combined editor. Starts with Editor selected. `--ui gtk` selects GTK. |
| Settings → 3D renderer | Editor, Native · Custom Player or Retry native. Read the active badge separately from the requested item. Qt offers Renderer details… after a reply. |
| Settings → Toggle native renderer | Qt action `settings.native`, unbound. Assign under Keyboard shortcuts… or find with Ctrl+Shift+P. |
| Settings → Graphics… → World | Use flight range in 3D view, also Flight fog on the toolbar. Off extends the construction view. Apply saves. Cancel discards. |
| View → Inspect surface | Qt Ctrl+Shift+I, Esc ends. Choose Off or SMAA. Waypoint → Visible surface → Offset 0, aim, wait, click or Enter. |
| Mission | Check F7, Play map F5, Mission debugger, Restart test (unbound), Stop and edit Shift+F5. F8 releases the embedded mouse. Move off the image before using editor shortcuts. |
| `./GPed --check-install` | Verify the games, road helper, editor graphics library and player protocols. `gped-player --gped-capabilities` includes preview 1. `--gped-preview` is a private pipe protocol. |

[Worked example](GPED.md#live-6b) · [Routing and recovery](GPED-IMPLEMENTATION.md#live-6b).

<a id="snap-wire"></a>
## Snap grid and Plan wireframes · 21 December 2026

See [grid and wireframe controls](GPED.md#snap-wire) and [implementation and checks](GPED-IMPLEMENTATION.md#snap-wire). Restart GPed after updating all four drawing modules.


**21 December 2026 · Optional 3D ground grid.** Use **3D Grid** beside **Grid** on the lower toolbar. It starts off each session. Grid independently controls Plan, Front and Side and starts on. Neither switch changes snap, object wireframes or F5 Play.


**21 December 2026 · City browser previews.** Open Block → Library and select a source. Drag the divider to give the right-hand model more space. Drag inside the model to orbit or use the wheel to zoom. Extend keeps checked blocks on the left. Route replaces those choices with route controls in the same column. If space is tight, use Pop out and widen the window. A new floating browser opens up to 930 logical pixels wide, limited by the screen.

<a id="m73"></a>
**19 December 2026 · [Plan route](GPED.md#m73)** (`city.plan-route`) is a Qt combined City editor command. Use Block → Route, the Road flyout or Build. Pin in Plan or by number, retrace to branch, choose Street, Motorway, Raised crossing or Upper deck and compare the list with [ and ]. To gate marks a flying approach. R / Shift+R rotate around the start. Backspace, Remove pin or a Plan right-click removes one. Esc cancels. Click Apply route or press Enter in Plan after presentation. Ctrl+Z and Ctrl+Shift+Z cover the whole change. F7 and F5 follow placement. No new mission opcode.

<a id="row5a"></a>
**19 December 2026 · [Extend](GPED.md#city-block-fits)** in Qt City **Block** takes a single placed cell. Choose ↑ N, → E, ↓ S or ← W above Library, a Plan edge handle or the adjacent empty cell. Tab and Space operate buttons. Select a picture with a click or arrows. R / Shift+R turn the proposal ±90° and recheck. Click the in-map preview or use Enter in the map/list to place once and check the next cell. Esc cancels and returns to Library. Ctrl+Z / Ctrl+Shift+Z undo and redo. More pages through choices. Check source… accepts `P-M1/22 90 0` (source, degrees, base steps). Details… shows reasons. Browse → Blocks → Themes… edits confirmed tags. Pick as brush arms manual use. Replace… stays explicit. No new mission commands.

<a id="m72"></a>
**18 December 2026 · [Visible surface](GPED.md#m72)** is an optional Qt 3D target under Objects for City Scenery, Waypoint, Actor and exact v3 Lamp. Plane Y remains the default and Plan target. Set Offset Y (0, native units, positive up). Aim in 3D or Return in Offset Y starts at centre. Point or use Alt+arrow (1), Alt+Shift+arrow (10), then click once or Enter on a presented preview. Shift+drag aims an Actor. Review Apply or Cancel. Esc or Cancel tool discards. Ctrl+Z and Ctrl+Shift+Z in the map undo and redo the full edit. Ctrl+Shift+I remains inspection only. Choose Plane Y for typed XYZ, Add here and explicit operations. No new mission opcode.

<a id="m71"></a>
**18 December 2026 · [Inspect surface](GPED.md#m71)** is the Qt View command `view.surface`, off at startup. Use Ctrl+Shift+I or the menu to enter. In 3D, point or click to read, arrows move one logical pixel, Shift+arrows move ten and Enter samples. Esc, Exit or the shortcut ends inspection. Existing shortcuts have priority. It reports the current opaque primitive or a reason. No retail opcode, project key, placement action or native player binding is added.

<a id="play-keys"></a>
**18 December 2026 · [Embedded Play keys](GPED.md#play-keys).** F5 starts Play. F8 releases the mouse. Click the picture to take control. Esc pauses or resumes. Shift+F5 replaces Ctrl+Esc for **Mission → Stop and edit** (`mission.stop`). Both shortcuts appear in the 3D header during embedded Play. The command IDs and script language stay unchanged.

<a id="play-capture"></a>
**18 December 2026 · [Embedded Play](GPED.md#play-capture).** F5 starts the test and requests capture. F8 releases the mouse while the mission continues. Left-click the picture once to capture again without shooting. Esc pauses or resumes. Shift+F5 stops. F8 is local to embedded Play. No script command, external-player binding or editor viewport binding changes.

<a id="play-camera"></a>
**18 December 2026 · [Embedded Play camera](GPED.md#play-camera).** F5 starts Play. Mouse movement turns and pitches the craft. A/D turn, Esc pauses or resumes and Shift+F5 stops. The Wayland correction adds no binding, command or script opcode.

<a id="p1"></a>
## Portable projects • 18 December 2026

| Qt command | Binding or command ID | Effect |
| --- | --- | --- |
| File → New project… | `file.project-new` | Create a folder containing a City or Orbital map. Ctrl+N stays loose. |
| File → Save a copy as project… | `file.project-copy` | Copy the current map and draft to a new project. |
| File → Add project source… | `file.project-source` | Copy original bytes. Offer a project copy for a loose map. |
| Window → Project | `panel.project` | Show Missions and Sources. These four commands have no default key. |
| File → Open… / Custom maps… | Ctrl+O / `file.library` | Choose a manifest anywhere or a library project. Open the starred mission. |
| File → Save / Save as… | Ctrl+S / Ctrl+Shift+S | Save the active mission or create a detached map. |
| Check / Play / Restart test / Stop test | F7 / F5 / `mission.restart` / Shift+F5 | Validate reachable sources. Play the supported map with stock libraries. |

**Missions** offers Details, Refresh, Open, Set start, Move up/down, New map and Add map. **Sources** offers Refresh sources, search, mission filter, Add source, Find uses, Relink and **Manage** for assignment, metadata, rename or move, duplicate, replacement, ID repair and deletion. Changes to the folder commit immediately. Map Undo/Redo uses Ctrl+Z/Ctrl+Shift+Z. No script command or player opcode was added.

`./GPed project.gpedproject` opens the start map in Qt from the project directory. `./GPed --check project.gpedproject` checks the complete saved project. Use an individual `.gped` for an existing build command. See [worked examples and limitations](GPED.md#p1).

<a id="m65"></a>
## 17 December 2026 · Focus and recovery in M6.5

No key or native opcode assignments changed. [Walkthrough](GPED.md#m65)

| Action | Expected behaviour |
| --- | --- |
| Ctrl+Shift+P, type a command, Enter | Search remains available at compact sizes. Return focus to a pane before using map shortcuts. |
| Ctrl+Z or Redo | An editable field owns its text history. Map history pauses while Mission script has an unapplied draft. Apply script or Revert, then focus a pane. |
| Block → Find fits | Sets the adjacent Cells destination and Recommended filters together. Search again after changing a constraint. Hide and reopen to retry a failed scan. |
| Link → Pick target | Choose a visible, unlocked object in the reviewed revision. Esc cancels the pick. Apply link commits the reviewed change. |
| F7, F5, Restart, Shift+F5 | Check, build and test the current revision. Return to the active map pane after ownership is released. A stale Restart cannot replay another tab. |
| File → Recover… (`file.recover`) | Choose the dated interrupted snapshot and Save As a new map. Already claimed snapshots are excluded. |

<a id="m6"></a>
## 17 December 2026 · Mission and world commands in Qt

[Worked examples and defaults](GPED.md#m6) · [Implementation](GPED-IMPLEMENTATION.md#m6). The six Edit tools and existing shortcut assignments remain in place. Use Ctrl+Shift+P to find the menu actions by name.

| Command | Stable ID | Input and effect |
| --- | --- | --- |
| Mission → Link… / Find script uses | `mission.link` / `mission.uses` | Filter or pick a source. Choose the specific event and operand. Go to source selects its line. Original records support `uses:obj1`. |
| Set navigation target… | Properties on a custom player or actor | Pick target in a map or enter an ID. Preview an existing destination or a new Startup Move. Apply link commits. Esc cancels. |
| Proximity extent | Link, operands 3/4/5 | Type X/Y/Z half-extent or drag its square in a flat view containing that axis. Release previews. Apply link commits. |
| Map → Domes and gates… | `map.domes` | Add dome or Connect domes. Drag the overview square for a new footprint. Review both directions before Apply. |
| Map → Orbital sectors… | `map.sectors` | Choose, add or remove. Type centre and size or drag the size grip. Choose [Background and Stars](GPED.md#sky-controls). Review changed owners before Apply. |
| Mission → Mission settings… | `mission.settings` | [Sky · RGB](GPED.md#sky-controls) sets the active dome colour on GP2 urban and combined City maps. |
| Check / Play map | `mission.check` / `mission.play` | F7 validates and links. F5 builds and runs, or stops a running test. |
| Mission debugger | `mission.debugger` | Inspect current or historical stages. Double-click a mapped event to stop and inspect source. |
| Play from here | `mission.here` | Committed City cell, temporary player and skipped-trigger warning. |
| Restart test / Stop and edit | `mission.restart` / `mission.stop` | Restart rebuilds. Shift+F5 returns to editing. |

`Move` and `navigate` share a destination role. `Proximity` and `within` share the verified GP2 extent roles. No new native command, file version or GP1 condition signature is introduced.

<a id="floating-windows"></a>
## 17 December 2026 · Floating window controls

| Action | Input |
| --- | --- |
| Move a floating window | Left-drag its title or the space next to the title. Release anywhere. No modifier is needed. |
| Attach a floating panel | Click Dock. A title drag or double-click keeps it floating. |
| Detach a panel | Click the overlapping squares on its attached title, or Pop out in City construction and the asset browsers. |
| Reorder the views | Drag a viewport header to another viewport. This operates inside the map grid. |

[Example](GPED.md#floating-windows)

<a id="pane-order"></a>
## 17 December 2026 · Viewport positions

| Action | Input and result |
| --- | --- |
| Focus or swap | Click the name to focus. In Pair or Four, left-drag the name, empty header or 3D readout onto a different pane. Release over its header or canvas to exchange the two positions. |
| Cancel | Esc, or release outside the grid or on the source pane. |
| Cycle or restore | Ctrl+Tab follows the arranged order. Space maximises or restores. In Single restore a second pane before dragging. |
| Keep a layout | Close normally to remember it. Window → Save workspace… saves another copy. Restore workspace… recalls a copy and Reset workspace restores the original grid and panels. |

[Motorway workshop example](GPED.md#pane-order)

<a id="themes"></a>
## 17 December 2026 · Editor colours

Use **Settings → Editor display…** (`settings.display`). Corsair (Dark) is the default. Choose it, Recommissioned, Corsair (Light), UnrealED or System, then OK. UnrealED gives all three drawings a shared grey background and uses deep indigo for selections. The others keep Plan darker than Side and Front. Esc cancels the dialog. Leave Interface scale unchanged for a colour-only switch. No shortcut or tool bindings changed. [Examples and settings](GPED.md#themes).

<a id="interface"></a>
## 17 December 2026 · Options on command buttons

[Worked example](GPED.md#interface)

| Control | Left-click anywhere, including the fold | Right-click anywhere or focus and press Menu or Shift+F10 |
| --- | --- | --- |
| Scenery, Actor, Waypoint, Lamp | Arm or choose the source | Placement options for that tool |
| Block, Paint, Road, Prefab, Contents | Activate the main tool | Construction variants |
| Check | Check the draft (F7) | Check or Problems |
| Play / Stop | Start a test (F5) or stop it (Shift+F5) | Restart test, Stop and edit, Mission debugger, Play from here, as available |

The fold has no separate action. A downward chevron on a list selector means left-click to open. Esc closes a menu. Command IDs, text-field routing and viewport gestures are unchanged.

<a id="m5-speed"></a>
## 17 December 2026 · M5 placement with Recommended open

[Try the combined workflow](GPED.md#m5-speed). The [City commands](#m5), bindings and focus rules are unchanged. Find fits sets the destination. Select returns to Objects. A visible Library page can keep its search while the map accepts an object edit. Focus a map view for map Undo and Redo. In a text field, these commands still operate on that field. A changed City layout or an active construction preview requires a fresh review.

<a id="m5"></a>
## 16 December 2026 · City workshop controls

[Worked interchange](GPED.md#m5) · [Command routing](../editor/city_actions.py). Use a map pane for local shortcuts. Text fields and the model preview retain their own keys. New variants are in Tools → Construction and command search. Right-click the tool or open options with Shift+F10 or the Menu key when focused. The IDs below are for shortcut settings.

| Input or ID | Scope and result |
| --- | --- |
| `tool.block`, `tool.contents`, `tool.paint` | Existing cell, component and kit tools. Select returns to Objects. Browsing alone leaves that choice intact. |
| `city.modular-block`, `city.modular-sub-block`, `city.modular-pavement` | Choose the City library depth. Use Build for the local square. |
| `city.kit-block`, `city.kit-sub-block`, `city.kit-pavement` | Kit brush scale. Independently confirm discarded child edits. |
| `city.road`, `city.t-junction`, `city.junction`, `city.supported-bridge`, `city.deck`, `city.overpass`, `city.ramp`, `city.wall-row` | Arm a within-block run. Enter previews, Backspace removes a pin, Esc cancels. Accept applies the reviewed stroke. |
| `city.raise`, `city.flatten`, `city.terrace`, `city.trace-floor-and-deck` | Local floor strokes and a separate lane readout. The Deck switch selects the upper readout. |
| `city.prefab`, `city.save-cell-prefab`, `city.import-prefab`, `city.update-pinned-prefab` | Browse, save, import or update a linked source. Independent copy, Unlink, Explode and Revert remain explicit. |
| R / Shift+R, PgUp / PgDown, `city.move-cells`, `city.cell-pivot` | Cells turn in quarters, change base in 2,048-unit steps or move by integer rows and columns. |
| Alt+. / Alt+, · `city.next-owner` / `city.previous-owner` | Cycle from one selected part or light in Contents. Hidden entries are excluded. |
| `city.move-components`, `city.component-properties`, `city.local-light`, `city.mesh-and-surfaces` | Preview relative movement in Parent, Block or World, enter absolute local values or edit a local surface. |
| `city.inspect-seams`, `city.probe-chosen-lanes`, `city.connection-problems`, `city.closure-note` | Inspect the chosen world edge, sample highlighted rows, report map connections or annotate a local edge. |
| `city.classic-city-copy` | Check representability and export a separate v2 copy. |

The existing Block Enter action still places a preview on a free cell or enters Contents without a preview. An occupied destination requires Replace. Backspace on a pending stroke takes precedence over removing the last continued placement. Ctrl+Z and Ctrl+Shift+Z act on the map when a viewport has focus.

**16 December 2026 · Scenery and Lamp follow-up.** [Repeat on Motorway workshop](GPED.md#m4-items) keeps the commands below. Use Plane Y **2,048** and focus the map for Ctrl+Z and Ctrl+Shift+Z. A text field retains its own Undo and Redo.

<a id="m4-keys"></a>
## 16 December 2026 · Rapid placement commands

The [M4 performance update](GPED.md#m4-perf) keeps all bindings. With a map pane focused, use Ctrl+Z and Ctrl+Shift+Z for project Undo and Redo. Text entries retain their own history.

Use Tools, the rail or Ctrl+Shift+P. The four previous placement actions retain their IDs. The new commands start without global key assignments. Change bindings in Settings → Keyboard shortcuts. [Examples and numeric defaults](GPED.md#m4) · [Transaction rules](GPED-IMPLEMENTATION.md#gped-m4-install).

| ID or input | Action |
| --- | --- |
| `tool.scenery`, `tool.actor`, `tool.waypoint`, `tool.lamp` | Left-click arms a choice. Right-click the button or use Menu or Shift+F10 for variants. |
| `place.scenery.recent`, `place.scenery.favourites`, `place.actor.recent`, `place.actor.favourites` | Open a filtered browser. Use selection accepts a source. |
| `place.sample`, `place.replace` | Sample existing, or deliberately replace a selected model. |
| `place.repeat`, `place.numeric` | Toggle Repeat or focus Placement values. Enter applies typed values. Escape cancels. |
| Stationary right release | Add last here or choose an addition once at the stored plane point. |
| Left click in active Plan / 3D | Place at snapped X/Z. Aim an Actor with Plan left drag or 3D Shift-left drag. |
| `tool.duplicate`, `tool.align` | Interactive copy, signed arrays, origin alignment, equal spacing and heading. `edit.duplicate` remains Ctrl+D. |
| `tool.measure` | Two plane points or typed endpoints. Two selected objects seed the inputs. |

A custom Actor addition proposes `Appear <fresh-id>` in Startup. Cancel leaves no line behind. Ordinary waypoints generate no action. The mission command language has no new opcode.

<a id="m3-keys"></a>
## 15 December 2026 · Qt precision commands

[Use the controls](GPED.md#m3) · [Validation and recovery](GPED-IMPLEMENTATION.md#gped-m3-install). These are editor actions. Scripts and the two players keep their own controls.

| Registered ID | Default in an idle map pane | Meaning |
| --- | --- | --- |
| `tool.select` | 1 | Return to Objects, click to select, Shift-click to toggle. |
| `tool.move` | 2 | Axis, labelled plane or centre. World, Delta snap and 2,048 initially. |
| `tool.rotate` | 3 | Y heading, 15° drag increments and bounds centre initially. Use a picked Plan point or typed X/Z for a group. |
| `tool.resize` | 4 | Map lamp radius, 1–65,535. Drag horizontally or type an absolute radius. |
| `tool.numeric` | Tools → Numeric transform | Focus the first numeric field. Return applies. Esc cancels. |
| `eligible.move`, `eligible.rotate`, `eligible.resize` | Tools → Select eligible only · operation | Explicitly retain compatible members of a blocked group. |

Use Ctrl+Shift+P to find commands and disabled reasons. Use Settings → Keyboard shortcuts… to resolve saved assignments. Shift-click passes through a handle to selection. Right press cancels a captured handle. Right-click Plan during group Rotate to pick a pivot. Map Ctrl+Z and Ctrl+Shift+Z reverse one accepted edit at a time. Numeric entry is exact at native storage precision. F7 checks and F5 runs the draft. Shift+F5 returns to editing.

<a id="camera-keys"></a>
## 15 December 2026 · Qt map camera commands

[All four profiles and examples](GPED.md#m2) · [Session state and conflicts](GPED-IMPLEMENTATION.md#gped-m2-install). The following editor commands are outside the retail script vocabulary. No opcode, campaign record, example or player binding changed.

| With a map pane focused | Command or alternative |
| --- | --- |
| F / Home | Frame eligible objects, cells or components / fit active pane. Legacy Home in 3D keeps target framing |
| Ctrl+1…4 / Alt+1…4 | Store / recall this map's session slots. View → Camera → Session bookmarks also works with conflicting shortcuts |
| WASD or arrows, E / Q, Shift | 3D flight, up / down, boost. Modern needs right held or Latch keyboard flight |
| Keyboard Look, arrows, + / −, Esc | Turn by steps, dolly, end Look. Esc during a gesture cancels it |
| Fly header or View → Camera | Fly, Orbit, Pan, Flight speed, Fine control, Level view, Camera Back, Go to player, Reset view, Plan overview, orthographic guides and following |
| Right-click | Set orbit point here on a 3D depth hit, Pick list for objects, Move camera here in 2D. Right-wheel in 3D adjusts speed |
| Settings → Viewport controls… | Balanced, GPed Legacy, Classic or Modern, sensitivity, pitch inversion, reduced motion, no chords and profile reset |

Space, Ctrl+Tab, F6, F7, F5, Shift+F5, Ctrl+Shift+P and both history commands retain their assignments. So do the construction commands and the model viewer's R. Older entries below refer to their dated versions.

**15 December 2026 · Milestone 1.** [Qt commands and scope](GPED.md#m1) · Current action states · Script focus check. **Script** opens the source or campaign event editor. **Window → Script panel** toggles the dock. The Ctrl+D draft test in Relay shift now leaves the comment unapplied and the selection and history intact. Map focus directs Duplicate, Frame and Delete to the explicit scope. **Tools → Construction** lists viewport shortcuts. No retail opcode, project version or example changed.

### Earlier observations

**15 December 2026 · Workspace controls.** The mission language and sample files are unchanged. In [Relay shift](../examples/gped/relay-shift.gped) leave the source editor before using scene shortcuts. Ctrl+D on a valid unapplied comment applied the draft and duplicated the selected prop in the private test. Check the draft before invoking Check, Save or Play.

**14 December 2026 · City v3.** The [motorway example](../examples/gped/motorway-workshop.gped) keeps the combined v2 mission vocabulary and adds block recipes to the project. Open **Blocks**. R and Shift+R rotate, Enter confirms, Escape backs out, [ and ] step through groups and Page Up or Page Down change the base. Double-click for Contents. **Trace lanes**, **Probe seams** and **Mark closure…** are editor actions. A closure note has no mission command or runtime effect. F7 checks dependencies and terrain counts. F5 builds and runs the draft. [Full controls](GPED.md#find-and-extend-a-street) · [Native commands](GPED-IMPLEMENTATION.md#matching-views-and-road-tests). Previous command notes follow.

**14 December 2026 · Qt controls.** In [Relay shift](../examples/gped/relay-shift.gped), open **Mission → Mission script**, locate the `land` event and inspect `Transfer Rhino yard`. **Insert** adds a command and **Insert ID** adds a reference. **Apply script** validates the draft. F7 also checks linked assets. Click an error in Problems to visit its line. F5 runs the draft in 3D. Open **Mission → Mission debugger** to inspect event state and use Shift+F5 to return. Original campaign logic opens a record editor. The command vocabulary and map formats are unchanged. [Worked example and controls](GPED.md#edit-check-and-fly) · [Regression](GPED-IMPLEMENTATION.md#qt-regression).

**Model inspection.** [Scenery and Actor browsers](GPED.md#browse-scenery-and-actors) open separately. Click Dock or Pop out to attach or detach a browser. Use [View in 3D…](GPED.md#inspect-a-model-in-3d) to examine the Relay shift tower. Drag to orbit, scroll to zoom and press R to reset with the preview focused. These are editor controls. They add no script commands or saved camera fields.

## Combined maps from 13 December 2026

Version 2 uses the PAL vocabulary with the following changes. See the [worked handover](GPED.md#build-a-vehicle-handover) and [compiler notes](GPED-IMPLEMENTATION.md). [Graphics settings](GPED.md#graphics) belong to the local editor profile. Sharing a script or project leaves the recipient’s settings intact.

| Command | Combined behavior |
| --- | --- |
| `Transfer Rhino yard` | City event only. Use Havoc, Venom, Rhino or Raptor and a placed waypoint. Later `player` references follow the transfer. |
| `TimeRelative`, `Every`, `TimeActivated` | Whole seconds. TimeActivated takes a flag and the duration it must remain set. |
| `Seen`, `NotSeen` | Visibility through static geometry between deployed actors in one region. Both need a live pair. |
| `Objective Done`, `Objective Fail` | IDs 1–16 required, 17–32 optional. All required tasks must succeed. |
| `MissionAcomplished` | Requests success when no required tasks remain. The final required completion also requests success. |
| `QuickTimeRelative`, `Wrecked` | Excluded. Use seconds and a tested destruction or removal condition. |

## Original command tables

The earlier version 1 target pickers supported the retail tables below. The source verification compiled each retail spelling and its GPed alias and compared their native output. Startup is the section that owns the initial actions. Each stock count is the number of occurrences decoded by the original-event inspector. **Edit** identifies a stock row whose single changed operand was checked against every neighboring byte and the complete relocation list. Zero occurrences leave no stock edit to measure. Operandless commands have no field to change. Source checks · Full corpus and edit addresses.

**Native fixture** names an observed fired event containing the command, or a condition that fired. A dash means none of the indexed private flights recorded a firing for that row. PC final snapshots can miss an earlier firing after an event has rearmed. A parent event firing establishes execution of its action list. Separate retail-handler and state measurements qualify the effects of individual commands. Indexed native observations · Conditions · Shared actions · PAL actions.

Values occupy little-endian 32-bit words unless a row specifies signed bytes. An object or event name encodes an offset within its mission. Distances use native position units. General signed amounts accept ±8,000,000, retained raw words accept the full signed 32-bit range. Nullable fields accept a dash. Both games address flags 0–63 in two 32-bit words. Objectives use author-facing numbers 1–32. [Script syntax and special references](GPED.md#mission-scripting).

## PC v1.19.2

### Conditions

| Opcode | Retail command | Operands in order | Stock | Edit | Native fixture |
|---:|---|---|---:|---|---|
| 0 | `Startup` | — | 133 | — | Beacon, Counter |
| 1 | `TimeRelative` | nonnegative amount, nonnegative amount | 335 | story/1 event2/when | Counter, Range |
| 2 | `TimeActivated` | flag, hold duration (2 mission polls per unit) | 37 | story/2 event27/when | Sight |
| 3 | `Every` | interval (seconds), timer workspace (use 0) | 15 | story/6 event5/when | Beacon (3 pulses via Count) |
| 4 | `Proximity` | object or group, object or group, nonnegative amount, nonnegative amount, nonnegative amount | 638 | story/1 event6/when | Urban, Clearance |
| 5 | `NotProximity` | object or group, object or group, nonnegative amount, nonnegative amount, nonnegative amount | 77 | story/1 event11/when | — |
| 6 | `Identify` | object or group, any/all (0/1) | 35 | story/1 event16/when | — |
| 7 | `Collided` | object or group, object or group | 0 | — | — |
| 8 | `Wrecked` | actor/group, original auxiliary word (use 0) | 0 | — | Road wreck (armed) |
| 9 | `Attacked` | attacker/group, victim/group | 54 | story/1 event26/when | — |
| 10 | `Destroyed` | object or group, any/all (0/1) | 175 | story/1 event33/when | — |
| 11 | `Seen` | live first actor/group, live second actor/group | 1 | story/7 event80/when | Sight |
| 12 | `NotSeen` | live first actor/group, live second actor/group | 0 | — | Sight |
| 13 | `Count` | event or -, nonnegative amount | 52 | story/2 event6/when | Beacon, Counter |
| 14 | `And` | event or -, event or -, event or - | 102 | story/1 event80/when | Sight, Clearance |
| 15 | `Or` | event or -, event or -, event or - | 26 | story/6 event53/when | Clearance |
| 16 | `Exists` | object or group, any/all (0/1) | 80 | story/1 event90/when | Range |
| 17 | `CheckFlagSet` | flag | 48 | story/1 event81/when | — |
| 18 | `CheckFlagNotSet` | flag | 70 | story/1 event82/when | — |
| 19 | `NotExists` | object or group, any/all (0/1) | 314 | story/1 event4/when | Range |
| 20 | `Disabled` | actor or group, 0 any member / 1 all | 15 | story/2 event25/when | — |
| 21 | `IsInDome` | object or group, integer, any/all (0/1) | 136 | story/1 event3/when | — |
| 22 | `IsNotInDome` | object or group, integer, any/all (0/1) | 36 | story/2 event58/when | — |
| 23 | `AttackedBySide` | victim/group, attacking side 0–3, original auxiliary word (use 0) | 19 | story/8 event82/when | — |
| 24 | `NotExistsSideAll` | side 0–3 | 6 | story/2 event85/when | — |

### Actions

| Opcode | Retail command | Operands in order | Stock | Edit | Native fixture |
|---:|---|---|---:|---|---|
| 0 | `ActivateEvent` | event | 2642 | story/1 event1/do5 | Beacon, Counter |
| 1 | `DeactivateEvent` | event | 525 | story/1 event3/do2 | Beacon, Counter |
| 2 | `Attack` | object or group, object or group | 399 | story/1 event5/do5 | Class/state |
| 3 | `Patrol` | object or group, object or group | 142 | story/1 event1/do7 | — |
| 4 | `Move` | object or group, object or group | 595 | story/1 event1/do0 | Urban, Clearance |
| 5 | `Appear` | object or group | 699 | story/1 event0/do0 | Beacon, Counter |
| 6 | `Disappear` | object or group | 96 | story/1 event5/do3 | — |
| 7 | `Explode` | actor or group to destroy | 162 | story/3 event30/do7 | Range |
| 8 | `Flee` | fleeing actor or group, threat | 29 | story/3 event24/do0 | Range, Class/state |
| 9 | `Communicate` | message | 836 | story/1 event0/do1 | Urban |
| 10 | `Objective Done` | objective | 227 | story/1 event17/do10 | Beacon, Counter |
| 11 | `Objective Fail` | objective | 76 | story/1 event51/do2 | Urban |
| 12 | `MissionAcomplished` | — | 41 | — | Beacon, Counter |
| 13 | `Crash` | actor or group ordered to crash | 11 | story/5 event16/do0 | Range |
| 14 | `Wreck` | entity (retail handler advances without effect) | 0 | — | Range |
| 15 | `SetFlag` | flag | 157 | story/1 event93/do0 | Counter, Sight |
| 16 | `UnSetFlag` | flag | 56 | story/2 event28/do0 | Counter |
| 17 | `IncrementCount` | event | 0 | — | Clearance |
| 18 | `DecrementCount` | event | 42 | story/7 event52/do0 | Clearance |
| 19 | `SetCount` | event, nonnegative amount | 0 | — | Clearance |
| 20 | `Special` | mode (1–3 lap, 4 timed mission, sequel 5 special flag) | 0 | — | Range, Class/state |
| 21 | `Stop` | object or group | 58 | story/2 event3/do0 | Urban |
| 22 | `OffRoad` | object or group, object or group | 230 | story/1 event18/do0 | Class/state |
| 23 | `OpenGate` | integer, integer | 62 | story/1 event4/do5 | — |
| 24 | `CloseGate` | integer, integer | 76 | story/1 event1/do2 | — |
| 25 | `OpenAll` | — | 25 | — | — |
| 26 | `CloseAll` | — | 4 | — | — |
| 27 | `SetShield` | object or group, nonnegative amount | 41 | story/6 event39/do11 | — |
| 28 | `MoveAppear` | object or group, object or group | 28 | story/1 event19/do3 | — |
| 29 | `ReArm` | 17 signed inventory bytes, slot order | 86 | story/1 event1/do4 | Range |
| 30 | `OnRoad` | road vehicle or group, road destination | 52 | story/2 event23/do1 | Range, Class/state |
| 31 | `SetMood` | integer | 242 | story/1 event1/do9 | — |
| 32 | `AttackSide` | attacker or group, target side 0–3, add 4 to include placed objects | 99 | story/6 event39/do8 | Range, Class/state |
| 33 | `ChangeLight` | light selector 0–255 (retail helper returns immediately) | 1 | story/6 event15/do0 | Range |
| 34 | `DeactivateAll` | — | 52 | — | — |
| 35 | `MoveCarFast` | vehicle or group, destination | 67 | story/1 event21/do0 | Range, Class/state |
| 36 | `SideFlee` | threat, fleeing side 0–3 or -1 for all craft | 56 | story/1 event51/do0 | Range, Class/state |
| 37 | `ChangeCamView` | entity (retail handler advances without effect) | 11 | story/2 event65/do3 | Range |
| 38 | `ObjectiveAvailable` | objective | 236 | story/1 event1/do11 | Beacon, Counter |
| 39 | `PutInAList` | aggressor or group, recipient or group | 70 | story/7 event2/do3 | Range |
| 40 | `MakeScanned` | object or group | 8 | story/29 event14/do0 | — |

## PAL SCES-01625

### Conditions

| Opcode | Retail command | Operands in order | Stock | Edit | Native fixture |
|---:|---|---|---:|---|---|
| 0 | `Startup` | — | 185 | — | Clearance, Range |
| 1 | `TimeRelative` | nonnegative amount, nonnegative amount | 616 | story/1 event6/when | Range, Gate Watch |
| 2 | `TimeActivated` | flag, hold duration (2 mission polls per unit) | 0 | — | Condition range |
| 3 | `Every` | interval (seconds), timer workspace (use 0) | 0 | — | Condition range |
| 4 | `Proximity` | object or group, object or group, nonnegative amount, nonnegative amount, nonnegative amount | 421 | story/1 event3/when | Clearance, Formation |
| 5 | `NotProximity` | object or group, object or group, nonnegative amount, nonnegative amount, nonnegative amount | 26 | story/2 event8/when | — |
| 6 | `Identify` | object or group, any/all (0/1) | 28 | story/1 event53/when | — |
| 7 | `Collided` | object or group, object or group | 186 | bonus/11 event4/when | — |
| 8 | `Wrecked` | actor/group, original auxiliary word (use 0) | 0 | — | Road wreck (armed) |
| 9 | `Attacked` | attacker/group, victim/group | 69 | story/1 event5/when | — |
| 10 | `Destroyed` | object or group, any/all (0/1) | 221 | story/1 event7/when | — |
| 11 | `Seen` | live first actor/group, live second actor/group | 0 | — | Turret (armed) |
| 12 | `NotSeen` | live first actor/group, live second actor/group | 0 | — | Turret (armed) |
| 13 | `Count` | event or -, nonnegative amount | 16 | story/3 event42/when | Clearance, Condition range |
| 14 | `And` | event or -, event or -, event or - | 1 | story/9 event21/when | Clearance, Condition range |
| 15 | `Or` | event or -, event or -, event or - | 0 | — | Clearance |
| 16 | `Exists` | object or group, any/all (0/1) | 63 | story/3 event51/when | Range |
| 17 | `CheckFlagSet` | flag | 49 | story/4 event41/when | Parallax |
| 18 | `CheckFlagNotSet` | flag | 27 | story/1 event26/when | Parallax |
| 19 | `NotExists` | object or group, any/all (0/1) | 458 | story/1 event16/when | Range |
| 20 | `Disabled` | actor or group, 0 any member / 1 all | 25 | story/3 event14/when | — |
| 21 | `IsInDome` | object or group, integer, any/all (0/1) | 14 | story/2 event18/when | Gate Watch |
| 22 | `IsNotInDome` | object or group, integer, any/all (0/1) | 8 | story/8 event28/when | — |
| 23 | `AttackedBySide` | victim/group, attacking side 0–3, original auxiliary word (use 0) | 4 | story/13 event15/when | — |
| 24 | `NotExistsSideAll` | side 0–3 | 0 | — | — |
| 25 | `CarBackOnRoad` | returning car/group, original auxiliary word (use 0) | 1 | story/2 event71/when | Road |
| 26 | `DollyArrived` | moving camera, original auxiliary word (use 0) | 35 | story/1 event71/when | Gate Watch |
| 27 | `PlayerKillCount` | kill counter 0 enemy / 1 civilian, kill threshold | 0 | — | — |
| 28 | `GroundTeamSent` | selected target/group or -, unused reference (use -) | 5 | story/2 event62/when | — |
| 29 | `ShieldGreater` | object or group, nonnegative amount, any/all (0/1) | 0 | — | — |
| 30 | `ShieldLessThan` | object or group, nonnegative amount, any/all (0/1) | 8 | story/2 event6/when | — |
| 31 | `ProximityOffset` | tested object/group, reference object/group, X half-extent (units), Y half-extent (units), Z half-extent (units), world X offset on reference, world Y offset on reference, world Z offset on reference | 0 | — | Condition range |
| 32 | `NotProximityOffset` | tested object/group, reference object/group, X half-extent (units), Y half-extent (units), Z half-extent (units), world X offset on reference, world Y offset on reference, world Z offset on reference | 0 | — | Condition range |
| 33 | `IsInGame` | actor or group, 0 any member / 1 all | 0 | — | Staffed team |
| 34 | `NotIsInGame` | actor or group, 0 any member / 1 all | 0 | — | Staffed team |
| 35 | `Easy` | — | 0 | — | — |
| 36 | `Normal` | — | 0 | — | — |
| 37 | `Hard` | — | 0 | — | — |
| 38 | `QuickTimeRelative` | nonnegative amount, nonnegative amount | 0 | — | Clearance, Condition range |
| 39 | `BarossaShieldDown` | remaining shield threshold | 0 | — | Formation |
| 40 | `Nearest` | candidate group, reference actor/point, filter X word, filter Y word, filter Z word | 0 | — | Condition range |

### Actions

| Opcode | Retail command | Operands in order | Stock | Edit | Native fixture |
|---:|---|---|---:|---|---|
| 0 | `ActivateEvent` | event | 2471 | story/1 event1/do10 | Clearance, Range |
| 1 | `DeactivateEvent` | event | 588 | story/1 event2/do0 | Gate Watch, Parallax |
| 2 | `Attack` | object or group, object or group | 691 | story/1 event28/do0 | Class/state |
| 3 | `Patrol` | object or group, object or group | 73 | story/1 event31/do6 | — |
| 4 | `Move` | object or group, object or group | 1199 | story/1 event1/do3 | Clearance, Gate Watch |
| 5 | `Appear` | object or group | 1358 | story/1 event0/do0 | Clearance, Range |
| 6 | `Disappear` | object or group | 631 | story/1 event2/do3 | — |
| 7 | `Explode` | actor or group to destroy | 434 | story/1 event7/do0 | Range |
| 8 | `Flee` | fleeing actor or group, threat | 111 | story/1 event32/do3 | Range, Class/state |
| 9 | `Communicate` | message | 860 | story/1 event1/do9 | Gate Watch, Parallax |
| 10 | `Objective Done` | objective | 176 | story/1 event31/do0 | Clearance, Range |
| 11 | `Objective Fail` | objective | 105 | story/1 event16/do0 | Gate Watch, Parallax |
| 12 | `MissionAcomplished` | — | 46 | — | Clearance, Range |
| 13 | `Crash` | actor or group ordered to crash | 35 | story/2 event29/do0 | Range |
| 14 | `Wreck` | entity (retail handler advances without effect) | 0 | — | Range |
| 15 | `SetFlag` | flag | 87 | story/1 event5/do0 | Condition range, Formation |
| 16 | `UnSetFlag` | flag | 36 | story/4 event32/do0 | Condition range |
| 17 | `IncrementCount` | event | 0 | — | Clearance |
| 18 | `DecrementCount` | event | 109 | story/3 event29/do0 | Clearance |
| 19 | `SetCount` | event, nonnegative amount | 0 | — | Clearance |
| 20 | `Special` | mode (1–3 lap, 4 timed mission, sequel 5 special flag) | 26 | bonus/2 event1/do0 | Range, Class/state |
| 21 | `Stop` | object or group | 16 | story/1 event3/do0 | — |
| 22 | `OffRoad` | object or group, object or group | 105 | story/1 event2/do30 | Class/state |
| 23 | `OpenGate` | integer, integer | 42 | story/3 event1/do0 | — |
| 24 | `CloseGate` | integer, integer | 13 | story/3 event2/do0 | — |
| 25 | `OpenAll` | — | 33 | — | Gate Watch |
| 26 | `CloseAll` | — | 22 | — | Gate Watch |
| 27 | `SetShield` | object or group, nonnegative amount | 96 | story/1 event23/do2 | Formation |
| 28 | `MoveAppear` | object or group, object or group | 129 | story/3 event6/do3 | — |
| 29 | `ReArm` | 15 signed inventory bytes, slot order | 64 | story/1 event1/do5 | Range, Raptor berth |
| 30 | `OnRoad` | road vehicle or group, road destination | 14 | story/1 event18/do0 | Range, Road, Class/state |
| 31 | `SetMood` | integer | 162 | story/1 event1/do8 | — |
| 32 | `AttackSide` | attacker or group, target side 0–3, add 4 to include placed objects | 0 | — | Range, Class/state |
| 33 | `ChangeLight` | light selector 0–255 (retail helper returns immediately) | 0 | — | Range |
| 34 | `DeactivateAll` | — | 64 | — | — |
| 35 | `MoveCarFast` | vehicle or group, destination | 20 | story/1 event65/do5 | Range, Class/state |
| 36 | `SideFlee` | threat, fleeing side 0–3 or -1 for all craft | 0 | — | Range, Class/state |
| 37 | `ChangeCamView` | entity (retail handler advances without effect) | 0 | — | Range |
| 38 | `ObjectiveAvailable` | objective | 172 | story/1 event1/do6 | Clearance, Range |
| 39 | `PutInAList` | aggressor or group, recipient or group | 11 | story/1 event61/do3 | Range |
| 40 | `MakeScanned` | object or group | 8 | story/1 event55/do3 | — |
| 41 | `AddObjectToTeam` | object or group, object or group | 67 | story/9 event13/do0 | Staffed team |
| 42 | `RemoveObjectFromTeam` | object or group, object or group | 14 | story/23 event6/do1 | Staffed team |
| 43 | `DollyFromToVel` | object or group, object or group, nonnegative amount | 101 | story/1 event70/do3 | Gate Watch |
| 44 | `MissionCamera` | object or group, object or group, integer | 246 | story/1 event70/do1 | Formation, Gate Watch |
| 45 | `SetAmbient` | nonnegative amount, nonnegative amount, nonnegative amount, nonnegative amount | 108 | story/1 event1/do1 | — |
| 46 | `SetSun` | nonnegative amount, nonnegative amount, nonnegative amount, nonnegative amount | 114 | story/1 event1/do0 | — |
| 47 | `SetMissionVar` | object to remember, mission variable slot (1 or 2) | 34 | story/2 event40/do8 | Formation, Staffed team |
| 48 | `GoCrazy` | acting object, target object | 1 | story/10 event78/do5 | Formation, Class/state |
| 49 | `TeamDefend` | object or group, object or group | 9 | story/9 event13/do7 | — |
| 50 | `GroundTeamAssign` | object or group | 3 | story/2 event57/do0 | — |
| 51 | `EppAttack` | object or group, object or group | 9 | story/3 event17/do4 | Class/state |
| 52 | `MoveAppearOffset` | actor to deploy, origin object, X offset (game units), Y offset (game units), Z offset (game units), retained word (default 0) | 0 | — | Formation |
| 53 | `MoveAppearOffsetRot` | actor to deploy, origin object, X offset (game units), Y offset (game units), Z offset (game units), yaw (low 16 bits, 65536 per turn) | 117 | story/1 event61/do0 | Formation |
| 54 | `Teleport` | live actor, destination placement | 3 | story/2 event15/do0 | Formation |
| 55 | `MoveOffset` | live aircraft or road vehicle, destination object, X offset (game units), Y offset (game units), Z offset (game units), retained word (default 0) | 0 | — | Formation, Parallax |
| 56 | `MissionCameraOffset` | camera origin, look-at object, X offset (game units), Y offset (game units), Z offset (game units), retained word (default 0) | 2 | story/11 event8/do0 | Formation, Parallax |
| 57 | `TrainingMessage` | training message | 11 | story/1 event2/do36 | Formation |
| 58 | `RelativeMotion` | X drift (velocity units), Y drift (velocity units), Z drift (velocity units), retained word (default 0) | 7 | story/26 event2/do0 | Formation |
| 59 | `InheritShield` | recipient object, shield donor | 9 | story/26 event11/do1 | Formation |
| 60 | `MoveAppearRandom` | actor to deploy, origin object, X offset (game units), Y offset (game units), Z offset (game units), random spread (0 wide, nonzero narrow) | 0 | — | Formation |
| 61 | `ReduceBarossaShield` | shield amount to subtract (starts at 10000) | 0 | — | Formation |
| 62 | `RemoveArnCol` | live aircraft | 0 | — | Formation |
| 63 | `ReplaceArnCol` | live aircraft | 0 | — | Formation |

## Behavioral evidence and limits

TimeActivated requires a continuously held flag. Each authored unit consumes two mission polls (normally one second on PC and half a second on PAL). A cleared flag restores its full countdown. Every uses seconds and schedules subsequent firings from the preceding deadline. PC Seen and NotSeen require live actors while armed. Their PAL activation and ordinary poll entries leave the events armed. Use a different condition in a PAL design that needs to detect sight. Each condition has a field-by-field description, dispatcher entry and bounded evidence in the condition ledger.

ReArm uses the signed byte grants and preserves the final alignment bytes of a stock edit. During a PAL proximity berth it also changes player pose, hull and inventory. Retail Wreck and ChangeCamView advance to the next action. Dock camera phases, vehicle-specific callbacks and other effects without individual measurements are itemized in the shared action ledger.

PAL MoveAppearOffsetRot rotates an offset about an actor origin or uses world axes at a waypoint. The local formation check includes cardinal headings, positive and negative offsets, an inherited shield and mission-variable lookup. The camera offset and random placement have separate measurements. Per-class timing and original-console physics remain separate qualification tasks. PAL action ledger.

**Earlier aircraft delivery tests, 2 December 2026.** PC `Wrecked` stayed armed after the same aircraft fired `Destroyed`. The original PAL game retained both wreck watchers and all four sight watchers through three private Story 14 trials. The PAL native flight separately covered near and far ranges, crash and removal. [Wreck and sight evidence](GPED.md#wreck-and-sight-triggers-in-the-retail-vocabulary).

## Class and state in flight

**Observed on PC v1.19.2.** Story 1 supplied paired class-1 aircraft, class-3 craft and class-4 road vehicles. Story 2 supplied class 5 and Story 6 supplied class 6. The authored mission deployed one member of each pair and left the other dormant. The OEM child exposed a MOB order and target on both. Only the live member had a world position. Order numbers below are the OEM runtime values. The PAL column gives separate native flight results. The Script editor shows these observations below the operand list.

| Action and initial state | PC OEM | PAL SCES-01625 |
| --- | --- | --- |
| Attack a known player | Classes 1, 3, 4, 5, 6 stored order 6 and the target pointer in both states. | Classes 0, 1, 3, 4, 5, 6, 12 and 15 stored order 2 with the player target in both states. The visiting fighter separately hit the player. |
| OnRoad following Attack | The five sampled classes stored order 12 and the destination in both states. | Class 4 stored ground mode 30 and retained its combat order and target. The other classes stored order 30 and the road destination. |
| MoveCarFast after OnRoad | Both states stored order 14. | Both states stored order 35. Class 4 retained its separate road mode. |
| AttackSide with selector 4 | Both states stored order 13 and selector 4. | Live non-player subjects acquired a target and switched to attack. The active class-0 handover and dormant subjects kept order 32 and had no target. |
| GoCrazy, then group EppAttack | Sequel vocabulary. | Both states accepted order 48 and its target. EppAttack then set order 2. Only deployed group members acquired the EPP flag. |
| SideFlee with side −1 after EppAttack | After a fresh Attack, live classes 1, 3 and 4 switched from order 6 to 4. Classes 5, 6 and all dormant subjects retained order 6. | Live classes 1, 3, 4 and 15 changed to flee. Classes 0, 5, 6 and 12 retained their preceding attack. Dormant subjects retained their orders. |
| OffRoad | Both states stored order 10. | Class 4 updated ground mode to 22 and retained combat state. Other sampled classes stored order 22. |
| Direct Flee | Both states stored order 4 and the threat. | Both states stored order 8 and the threat. Class 4 retained its separate ground destination. |
| Special, modes in succession | Mode 1 enables lap display. Mode 2 starts the clock. Mode 3 stores the elapsed lap (2,000 ms in the paired tests). Mode 4 activates the timed mission. | Modes 1–4 produced the lap/time state transitions. Mode 5 set the PAL special flag. These are mission-wide states. |

Appearing a second class-0 Havoc transfers control to the new player record. During verification the native loader first asked for an extra mounts file for the same model. The fixed flight reopened the original deployment mounts and completed the live/dormant comparisons.

The PAL fixtures use Story 14 for classes 1, 3, 4, 5 and 15, Story 2 for 6 and 12, and a separate Story 3 trial for the additional class-0 player record. In Story 14 the order checkpoints are fields 125, 225, 325, 425, 525, 625, 725, 825 and 925. The output includes membership, active state, targets, XYZ, road destination, selector, EPP and lap/timer fields. A stored order establishes its dispatch effect. Movement, successful fire and destruction have independent evidence for the flying class-1 pair. PAL class fixture · OEM class fixture · Reciprocal aircraft.

### Wreck and sight delivery

**Observed.** The first game's class-4 road vehicle was destroyed and removed after Wreck followed by Explode. A second vehicle received Crash. Neither wreck objective fired. The completed objective mask was 0x23. In original PAL Story 14 a class-5 placed turret received Wreck, Crash and Explode in separate restores. Its crash flags changed from 2 to 6. Its Explode trial fired Destroyed. A proximity control fired each time. Both wreck watchers and all four self/target sight watchers stayed armed through 320 fields in every trial. Earlier trials on aircraft remain recorded above. Road vehicle fixture · Original PAL delivery fixture.

**Static evidence.** The OEM activation and polling paths skip Wrecked. The identified destruction dispatches send other condition numbers. The PAL activation and ordinary poll entries for Wrecked, Seen and NotSeen leave armed slots alone. The retail scripts contain no instance of these three PAL conditions. **Untested lead.** A different asynchronous sender or game state could change this bound. The evidence provides no supported positive trigger to offer a designer on these releases. PC dispatcher and delivery · PAL dispatch tables.

### Raptor waypoint berth

**Observed.** Two original Story 14 restores used the same ReArm operands and waypoint, except for one X unit. The exact registered point (1393322, 47541, 7727443) set visit byte 0 to 1. The displaced point left it 0. Both runs changed view 2 to view 1 at relative field 18, saved view 2 and selected chase distance 33000, height 1500 and tilt −1000. The first visible white field was 22. During the hold the ordinary instruments give way to a shrinking green rearming strip. The authored Raptor now does this as well. Mean image luminance was 243.35 on the plateau, 185.82 at field 50 and 22.34 at field 80. View 2 and its (0, 200, 0) preset returned at field 332. The release pulse appeared at 336 and had ended by 395. Entry/release clocks were 14500 and 21013. Both flashes requested 1200 clocks. In the authored player the counterpart switches were fields 13 and 326. Different starting poll phases account for the absolute field numbers. The native hold lasted 313 fields and the retail sample 314. Paired original fixture · Authored Raptor flight.

**Static evidence.** The GAMERAPT update separates a 1700-clock service phase from the 6500-clock release threshold. Resident code registers waypoint berths at mission load, compares all three coordinates before the docking height adjustment and marks every exact match. A separate display consumer projects registered points and chooses intensities 255 or 128 according to the visit byte. The paired offset trial isolated this state update from the camera sequence. The original additive flash helper takes RGB 255 and mode 0. The native display uses the measured four-field onset and a five-bit intensity ramp for this Raptor effect. The public evidence identifies the analysis snapshots, procedures and REA Evidence IDs. Analysis and field ledger.

**Untested leads.** The registered marker's drawn colour has static evidence. A screenshot that isolates the actual projected marker, and camera timelines for other vehicle overlays, remain open. The native dark-background deciles at +3/+4/+22/+32/+47/+62 fields were 0/248/216/160/72/0 on both pulses. Both matched the corresponding retail samples within two 5-bit brightness steps. The Raptor measurement covers the two camera presets and display phases. The same scene can have different whole-picture luminance in the two renderers.
