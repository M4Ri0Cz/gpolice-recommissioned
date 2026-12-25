# GPed handbook

*Public edition, 18 December 2026: files that are not in this repository (verification evidence, private checks and records, plans, artwork made from the game's models) are named in plain text instead of linked. The dated sections below describe the editor's tools as the maintainers built them between 14 and 17 December 2026; each was checked with the programs in `verification/`, and none has yet had its hands-on review. The maintainers' notes on their own installations are left out.*

<a id="tidy-20261218"></a>
## 18 December 2026 · Source tidy: nothing changes for you

The editor's source no longer imports names it never used. Menus, tools, shortcuts, themes, file formats, settings, examples and the desktop entries are unchanged, and no map needs converting or re-checking. Nothing needs reinstalling. [What changed and how it was checked](GPED-IMPLEMENTATION.md#tidy-20261218).

<a id="m65"></a>
## 17 December 2026 · Editing and returning to work

Save your work, close the old window and reopen GPed. The Arc + Orbit icon, settings, five themes, key assignments and map formats carry over. A fresh Qt workspace starts with Balanced navigation and Corsair (Dark). You can keep your own profile.

### Try a round trip

1. In **File → Custom maps…**, open **Example · motorway-workshop**. Use Ctrl+Shift+S to work on a copy. Choose **Block**, select `0/27`, inspect its east seam and choose **Find fits**. The destination should become `0/28`. Allow the first scan to finish. Try Lanes, then change the height lock. If you see no common pose, clear the exit or height constraints and compare the adjoining cells before replacing anything.
2. Leave Recommended open, choose **Select** and check the scope reads **Objects**. Inspect both asset browsers. Search for `7936` and choose the exact GP1 Story 1 source. Set Plane Y to 12288 and place in Plan. Select the copy, press Ctrl+D, select the pair and preview Align. Measure between two points without changing the map. Repeat with the browser hidden. Plane Y stays explicit even when the pointer is over a bridge.
3. In **Contents** at `0/35`, filter for `5832`. Select `m/8/part/0`. In Transform, keep **Parent** axes and add 128 to X. Check `m/9/part/0` stays still. Switch back to Objects, focus Plan, undo, redo, F7, save and reopen the copy. The scope beside the tabs determines what Ctrl+D and Delete affect.
4. In a copy of **Relay shift**, use **Mission → Link…** to preview changing only the Startup destination `approach` to `finish`. Show and unlock the destination layer if picking is refused. Cancel once. Apply once, undo and redo with map focus. The separate land test must keep its original centre. Restore the original route before flight. [Mission and world walkthrough](#m6)
5. Press **F7**. For **F5**, allow extra time for the first build and game startup. A visible game window can still be loading. Repeat Play or Restart in the same editor window to reuse driver work where supported. Each run still builds a private snapshot. **Stop** or **Ctrl+Esc** returns to the previous layout and pane. Wait for the player to exit before editing. For a real mission result, test from the saved start.

### When work is interrupted

- On battery, use Single with Plan or minimise GPed when you want the 3D camera timer to sleep. Returning to Four restores visible texture animation. Movement keys wake a static view. This works on mains too. There is no new power setting or change to visual quality. A running Play session continues to use resources until you stop it.
- A pending Mission script draft takes priority. Undo inside the editor changes text. With a map pane focused, choose **Apply script** to commit it or **Revert** to discard it before using map history. **Return to draft** takes you back from the Link prompt. F7 or Save can also apply a valid draft.
- If a catalogue scan fails, inspect the message, close the browser and reopen it. Hover over the count for cache write errors. The current library can still be used when caching fails. Free space or restore write access and try again. Reopen GPed after changing an installed library. A previous catalogue may need one fresh scan.
- A failed recovery write refuses the edit. Read **Problems** and the status line. Check free space and write access before retrying. If Save reports that it succeeded but a recovery copy remains, check the saved file before using the older snapshot.
- After an unexpected exit choose **File → Recover…**. Use the local date and time to pick an interrupted edit. Copies already open in another window are reserved. Recovered maps start unsaved. Verify the contents and use **Save As** under a new name. This protects committed edits, including applied scripts. Unapplied text, active drags and running game state are outside the recovery file.
- If a result becomes Historical, check the tab, dependencies and draft, then rerun F7 or F5. If Stop is still waiting, let it finish. A retry can be cancelled if the tested revision changed. See the [technical guide](GPED-IMPLEMENTATION.md#m65).

<a id="m6"></a>
## 17 December 2026 · Mission and world tools

Save your work, close GPed and reopen **Games → GPed**. Keep both installed game libraries available. If Check reports missing data, verify the paths in Game libraries and restart the editor. No new preference or conversion is needed. [Controls](GPED-COMMANDS.md#m6) · [Technical guide](GPED-IMPLEMENTATION.md#m6)

### Fly Blackout Run

1. Choose **File → Custom maps… → Example · blackout-run → Open**. Save As a new name in your Custom folder. Reopen that copy. The [editable City project](../examples/gped/blackout-run.gped) includes the briefing, debrief, a Havoc with 48 Cannon and 6 Scatter rounds, four towers, four coloured lamps, two waypoints, two domes and a gate pair. See **Mission → Mission settings…** and **Mission → Mission script**. All the instructions and events travel with the map. Models come from the installed games.
2. Press **F7**, then **F5**. Use the normal start. Keep the aircraft level and hold forward thrust (**W** on the default keyboard) between the amber pylons. The key opens the gate and starts a 15-second timer. The first objective turns complete. The second is still required.
3. Keep flying straight through the gate between the blue towers. Reaching the receiver cancels the timer and restores power. Wait for the debrief. On another run release thrust as soon as the key loads and wait short of the receiver. The timer closes the gate and fails objective 2. If you coast too far, release earlier.
4. Open **Mission → Mission debugger**. Double-click `blackout · fired` to stop and see the timed condition, line 25 in the supplied file. The success event is `restore`, line 21. To change the challenge, try `TimeRelative 20` in your copy and update the briefing and radio message to agree. Check again. **Ctrl+Esc** returns from Play. **Mission → Restart test** reruns a test.

### Review a link before changing it

Choose **1 Select** with a map focused, then use **Mission → Link…** or **Find script uses**. Both are searchable with **Ctrl+Shift+P**. Properties offers **Find script uses** on one selected object and **Set navigation target…** on a custom player or actor. A pending script has three choices. **Apply draft** validates it as its own revision and rebuilds the list. **Return to draft** restores the script panel. **Cancel** leaves it alone.

- Open a copy of **Relay shift**. Filter by `approach`, or use **Pick source** and click the waypoint in a map pane. Read the event, action, operand number and objective where known. Selecting a declaration or unsupported operand gives a reason. **Go to source** selects that line. Clear the filter to include other events.
- Choose the Startup `Move player approach` destination, operand 2. Type or choose `finish` in **New operand**, or use **Pick target** and click the visible, unlocked destination in Plan, Front, Side or 3D. Follow the labelled arrow. Check the minus and plus lines. **Cancel** or **Esc** discards the proposal. Repeat and choose **Apply link**. Only this destination changes. Undo and Redo once each. Save a copy, reopen and check `land` and the Rhino transfer. Restore `approach` before normal play. If the actor lacks a Startup Move, review the proposed extra line starting with `+` before applying.
- Select `land` on the **X half-extent** row. The dashed box shows the event around `approach`. Drag the square in Plan or Front and release to preview, or enter `14000`. **Apply link** changes 12000, 18000, 12000 to 14000, 18000, 12000. The waypoint stays put. Plan shows X/Z, Front X/Y and Side Z/Y. Values are native units from the centre on either side, 0–8,000,000 inclusive. 3D shows the region. Numerical entry works even when a grip is off screen.
- This handle is limited to verified GP2 Proximity/within with a single object and a waypoint as centre. GP1, group and unverified condition shapes remain available for inspection. Use the script for other supported edits. If Links or the affected layer is locked, unlock it first. A changed tab, draft, selection, scope or map can invalidate the review. Reopen Link. On a recovery error check free space and permissions before retrying.
- For original logic the same route opens **Original mission events**. Filter by record key or `uses:obj1` for exact references. Select an operand under **Replace one**, choose a reference, click **Preview** and inspect **Operands or text** before **OK**. Keep the number and order of fields. Unknown or fixed layouts are read-only. Work on a Save As copy of a campaign mission.

### Add a neighbour and connect it

On a new City select the source dome. Open **Map → Domes and gates…**. **Add dome** starts with East, 6 × 6 blocks, initial block 0 and ceiling 196608. Drag the square in the overview and release inside it, or type 3–32 columns and rows and a ceiling of 8192–500000. Review the bounds, kit and counts. **Apply** selects the new dome. Existing domes keep their size.

Reopen the form. Choose **Connect domes**, the original dome as destination and **West** to face it. Try altitude 12288 and width code 1. Check both directions in Review and the line in the overview. **Apply** records the pair together. One Undo removes the pair. A second Undo removes the addition. Use a neighbouring wall with at least two blocks of shared frontage. Wrong wall, an occupied midpoint, overlap, a full list, locked Terrain or Gates, or a ceiling at or below the gate blocks Apply. The altitude defaults to 10240 and must be 0–196608 and below both ceilings. The width code is an integer 0–127, with no conversion to metres. A code accepted by the format still needs a flight test.

### Review orbital ownership

On **Outer beacon**, choose **Map → Orbital sectors…**. The box shows the linked half-extent. The dashed circle shows the derived flight sphere in flat views. Exact membership uses a signed grid. Read the ownership list near a boundary. Choose **New sector…** for a centre at the player and half-extent 100000. Type X/Y/Z or drag the square to change the size. Choose **Background** and **Stars** independently. Where spheres overlap, the last matching sector owns the placement. Compare `S1 → S2`, then try **Remove sector** on a saved copy and check the new numbering.

Use coordinates from −8388607 to 8388607, half-extent 1–8388607 and 1–128 sectors. Keep the player and content covered. If an item would be stranded, extend a neighbour or reposition the item first. On inherited **Orbital**, Cancel keeps the original layout and assignment rules. Applying the proposal explicitly authors a sector list. Read the stock compound changes first. Undo restores the previous layout.

<a id="sky-controls"></a>
### Choose a sky in the current editor

**Orbital.** On a copy of [Outer beacon](../examples/gped/outer-beacon.gped), open **Map → Orbital sectors…**. Select S1, change **Background** from *Low Orbit* to *Mining Platform* and click **Apply**. Turn the 3D camera inside the sector to inspect the whole sky. Save, reopen and try F5. Changing **Stars** alone looks the same because all eight choices share the same 371 stars. The camera selects the background as it crosses a sector boundary.

**City.** In a combined City or GP2 urban map, select a dome and open **Mission → Mission settings… → Sky · RGB**. Each channel runs from 0 to 255. Try 12, 34, 56 on a copy of [Relay shift](../examples/gped/relay-shift.gped). If the colour is hard to see, check **Settings → Graphics… → World → Haze**. The colour belongs to the dome. The haze settings belong to your graphics preferences. GP1 campaign maps have no RGB override here.

Individual sky objects cannot be edited yet. The background selector changes the whole arrangement.

### Read the result of a test

**F7** applies a valid script draft, checks the project and links dependencies. See Problems and **Mission → Mission debugger**. Each tab retains its latest Check and Play number and a short fingerprint. A dash means that stage has no result. **F5** also builds and launches a private copy. Only observed mission data fills Play. A live result alone says nothing about success. Double-click a problem with a source, cell, asset or original record, or a mapped event in the debugger. Generated events may have no editable source.

**Historical** means the result no longer describes the current input. Restore the tested state or run again. After changing a library or game files, reopen GPed. Resolve a script draft before trying **Block → select a committed City cell → Mission → Play from here**. Confirm the warning only for local inspection. This temporary start can skip events and uses a copy of the player position. Restart asks again. Use ordinary F5 from the saved start for mission evidence.

<a id="floating-windows"></a>
## 17 December 2026 · Move a floating window

Save your work and reopen GPed. There is no setting or modifier key to remember.

1. Open **Motorway workshop** and choose **Block**. Grab the title or the empty space at the top of **City construction**. Drag it over Properties, the map or another edge of GPed and release. The window stays separate. Even a quick double-click on its title leaves it floating.
2. Click **Dock** in the title bar when you want it attached. Click **Pop out** in the attached City panel to detach it again.
3. Try **Window → Scene**. Use the overlapping squares beside the close button to float the panel. The same move-only title and **Dock** button apply to Scene, Layers, Properties, Mission script, Problems and Debugger. Dragging a title that is already attached still lets you arrange that panel. Tabbed panels detach individually.

The Scenery and Actor browsers keep their independent **Dock** and **Pop out** controls. [Viewport headers](#pane-order) still swap views within the grid. Desktop window tiling, monitor boundaries and window placement on Wayland follow the desktop’s own settings.

[Save or recover a workspace](#arrange-the-workspace) · [Implementation](GPED-IMPLEMENTATION.md#floating-windows)

<a id="pane-order"></a>
## 17 December 2026 · Rearrange the viewports

Save open work and reopen GPed. No new setting is required.

1. Choose **Four**. On a new workspace the top row is **3D, Plan** and the bottom row is **Side, Front**.
2. Hold the left button on **3D**, drag diagonally over **Front** and release when you see **Swap 3D ↔ Front**. Front moves to the top left and 3D becomes active at the bottom right. Plan and Side keep their positions. You can drop anywhere inside the highlighted pane.
3. Drag the dividers to set each row’s widths and the height of the two rows. Close GPed normally and reopen it. The order, active pane, layout mode and divider proportions come back. To keep several arrangements use **Window → Save workspace…** and **Restore workspace…**. **Reset workspace** restores the default order and centres the dividers. It also resets the panels. Save a named workspace first if you want to keep the current one.

**Where to grab.** Use the name, the spare header space or the camera readout. A hand cursor marks the drag area. A click still focuses the pane. Press **Esc** before releasing to cancel, or drop on the original pane or outside the grid. Starting in the drawing still edits or moves the camera. The depth and camera menus and maximise button keep their usual actions.

**Pair** shows 3D with Plan or Side with Front in their current reading order. Swapping a pair exchanges those two positions in Four as well. **Ctrl+Tab** cycles in the new order. From **Single**, restore with **Space** or the maximise button before dragging. Return from Play with **Ctrl+Esc** first. Viewports stay in the grid. Panels and asset browsers retain their own docking controls.

The arrangement applies to all tabs on this desktop. A swap keeps the live camera, zoom, depth slices, selection and editing tool with the views. The saved workspace describes layout only. Map files and Undo history are unaffected. See [workspace settings](#arrange-the-workspace) and [technical details](GPED-IMPLEMENTATION.md#pane-order).

<a id="themes"></a>
## 17 December 2026 · Editor themes

Save your work and reopen GPed. Choose **Settings → Editor display… → Theme**, select a name and press **OK**. The colours change immediately in the Qt editor, including open asset windows and docks. Cancel leaves the previous choice in place.

| Theme | Appearance |
| --- | --- |
| **Recommissioned** | Graphite panels, blue controls, a dark petrol Plan and silver-green elevations. |
| **Corsair (Light)** | Soft grey controls, a slate-blue Plan, pale blue-grey elevations and dark amber warnings. |
| **Corsair (Dark)** | Default for a new workspace. Charcoal panels, pale blue commands, a deep blue Plan and cooler steel-grey elevations. |
| **UnrealED** | Classic silver controls, navy lines and the same neutral grey grid paper in Plan, Side and Front. Deep indigo marks the selected tool, tab, menu item, list row, active pane and selected object rings in the drawings. |
| **System** | Desktop controls with the light or dark Corsair drawing colours selected from the desktop window brightness. |

In **Four**, try **Motorway workshop**. Select Havoc, press **F** and compare the roads in Plan with the structures in Side and Front. Up in Plan is +Z along the ground. Up in either elevation is +Y, the height. Recommissioned and both Corsair palettes pick out X in coral, Y in green and Z in blue in full pane titles. System uses desktop text colours and UnrealED keeps plain titles. Compact titles may omit the axes. Hover over a title for the full name.

Switch to **UnrealED** to compare all three drawings on the same grey. GPed keeps its own tools, Y-up coordinates, object symbols and rendered 3D view. To find the amber eye and dashed guide, enable **View → Camera → Orthographic views → Show 3D camera**. **Grid** toggles the lines independently of **Snap**. Each view adjusts the visible grid interval to its zoom. In other themes Plan is darker and the elevations are lighter wherever you put them.

For a side-by-side check, open **Browse → Scenery** and **Browse → Actor** on Motorway workshop. Keep the same items selected, change to Corsair (Light) and then Corsair (Dark). Check the lists, search fields, tabs, Use selection and the City construction window. The asset, 3D materials, active tool, layout and draft stay the same. The [folded corners](#interface) still mean right-click for options.

Keep **Interface scale (%)** on **Auto** or leave your current value selected when changing colour. Scale controls type and spacing separately. At large type scroll the display dialog to reach the scale control. On a very short screen find Settings under **More → Menus**.

The choice is saved with your other editor settings in `$XDG_CONFIG_HOME/gped/qt-workspace.ini`, normally `~/.config/gped/qt-workspace.ini`. Saved choices take priority over the default. An older Graphite preference opens as Recommissioned. To use the default again, select Corsair (Dark) and press OK. If the theme list is missing, save work and reopen the updated Qt editor through Games. Desktop title bars, native file pickers, the separate GTK editor and the games keep their own appearance.

[Technical details](GPED-IMPLEMENTATION.md#themes)

<a id="interface"></a>
## 17 December 2026 · Folded corners and display scaling

Save your work and reopen GPed. Instructions about separate arrow buttons describe previous versions. Keep your existing maps, game libraries, layouts and shortcuts.

**A folded lower-right corner means right-click for options.** A left-click anywhere on the button, including the tip, runs the main command. Right-click anywhere on it to see its options. With keyboard focus on the button, use Menu or Shift+F10. Press Esc to dismiss. Controls with a downward chevron, such as Browse, the camera mode and editing scope, open a list with a normal click.

1. On a copy of Motorway workshop, click the bottom-right of **Waypoint**. The tool arms. Click in Plan only when ready to place a point. Right-click the same button to inspect its options.
2. Open **Properties** and choose **Road**. Pick a cell. The panel identifies the current tool and target, map turn and base height. **Show City construction** returns to the working controls. Select returns to object editing. A library window can stay open.
3. Right-click **Check** for Problems or **Play** for testing options. Left-click Check (F7) to validate. Play (F5) becomes Stop in the same space. Ctrl+Esc returns from the test.

**Settings → Editor display…** defaults to Corsair (Dark) with Auto sizing. Auto follows the desktop font and Qt follows each screen’s display scale. System uses the desktop palette. The 100, 125, 150, 175 and 200 percent options adjust type independently of the desktop scale. Keep Auto for the reference proportions on a 200% desktop. The settings live in `~/.config/gped/qt-workspace.ini` or the corresponding XDG configuration directory.

If labels disappear as you shrink the window, hover over a tool, scroll the rail or use Ctrl+Shift+P. Find grouped commands under Panels, the layout selector or More. At large type on a very short display, look under **More → Menus**. Use Single or maximise a pane if Four leaves too little room. Larger text, different fonts and less usable space can change which labels fit.

[Controls](GPED-COMMANDS.md#interface) · [How sizing works](GPED-IMPLEMENTATION.md#interface)

<a id="m5-speed"></a>
## 17 December 2026 · Keep the block search open while placing objects

Reopen GPed. Use **Save as…** on [Motorway workshop](../examples/gped/motorway-workshop.gped) before experimenting. The [City workshop walkthrough](#m5) and all existing shortcuts still apply.

1. In **Block**, select `0/27`. Open **Seams**, choose **East** and click **Find fits**. Check the destination `0/28` and the **West only** and **Both** filters. Wait for the catalogue on first use.
2. Leave Recommended on the Library page. Choose **Select** to work on objects. Place a Waypoint, a Scenery object and a Lamp in Plan with Repeat on. The library can keep the results while you edit objects. Selecting a browser window alone leaves the map tool unchanged.
3. Focus the map and try **Undo** and **Redo**. Watch the selection, the object's position, the lighting and the placement fields. Undo inside a text field still edits text. Esc cancels a pending preview.
4. Return to Block. After changing a neighbour, reopen Seams and check the new revision before relying on a lane sample. Find fits checks the chosen edge. A preview still reports other occupied neighbours.

The first catalogue scan, a new block preview, lighting changes and saving recovery data can still take longer. No preference changes are needed. [Technical details](GPED-IMPLEMENTATION.md#m5-speed).

<a id="m5"></a>
## 16 December 2026 · City workshop

Reopen GPed. Use **Save as…** on a disposable copy of [Motorway workshop](../examples/gped/motorway-workshop.gped). Keep the example for comparison. Earlier build notes below describe those versions. [Commands](GPED-COMMANDS.md#m5) · [Technical guide](GPED-IMPLEMENTATION.md#m5).

### Choose the editing scope

**Browse → Blocks** opens the library independently of the tool. You can leave it open while using Select or the Scenery and Actor browsers. The scope button identifies Objects, Cells or Contents and the current target. Right-click a rail button with a folded corner or use Shift+F10 with the button focused. Use **Tools → Construction** or Ctrl+Shift+P to find the variants. On a small screen, scroll the window and its active page, or float it.

| Tool | Use it for | Before you commit |
| --- | --- | --- |
| Block | Click a City cell in Plan or 3D. Shift-click to extend. Pick a complete source, modular sub-block or pavement from Library. Set the local column and row in Build for smaller units. | Check the full library and slot, turn, height and neighbours. Use Place or Enter on an empty cell. For occupied cells use **Replace…** and review lost edits. Esc cancels a preview. |
| Paint | The main button selects kit Paint in Properties. Right-click the button to choose a kit block, sub-block or pavement, or a local Raise, Flatten or Terrace stroke. | A kit click stamps one tile. Orange shows child overrides at risk in a north-up diagram. Show Details lists their paths. No cancels. Modular recipes are protected. Use Contents for local surfaces. |
| Road | Pin start, each bend and end in Plan or with Build → Pin point. Coordinates run 0–7 east and south from the local north-west corner, even after rotation. | Stay in one block. Use orthogonal segments. Backspace removes the last pin. Enter or Preview stroke prepares the ghost. Review both levels, then **Accept**. Esc or Cancel discards it. |
| Prefab | Use My Prefabs or Import. Save a single cell or a marked assembly. Check pivot, whole footprint, source, turns and occupied members. | Instances keep their pin by default. Choose Independent copy explicitly when wanted. Inspect changes before Update linked, Revert, Unlink or Explode. Resolve missing sources and conflicting overrides before retrying. |
| Contents | Inspect owner paths and edit one component, a group, a local light or a supported mesh and its surfaces. | The selected path identifies the instance. Check Parent XYZ, the coloured axes and the world destination in the move dialog. Apply commits one history entry. Cancel leaves the draft alone. |

**Road and floor details.** Choose Road, T junction, Junction, Supported bridge, Deck, Overpass, Ramp or Wall row. For a wall, select the embedded model in Contents first. Structures take two endpoints on a row or column of sub-blocks. A full ramp needs four sub-blocks. For a quick road on a spare flat cell, pin (0,4) → (3,4) → (3,7). Zoom into Plan to see traffic arrows. The Deck checkbox selects the upper readout for guides and Trace lanes. It does not move the floor or change the stroke type. Raise adds the amount to each fine floor, Flatten sets it and Terrace uses successive multiples starting at zero. The initial amount is 2,048 units. Changing a pin or the amount requires a fresh preview. Revert affected child edits explicitly before replacing their parent. Check steering, collision and headroom separately.

### Inspect the interchange

1. Pick **Block**, select `0/27` and press F. Confirm `W-M1/36` at base 0. Inspect cells 19, 27, 35 and 43 in dome 0. The sources are 28 → 36 → 44 → 52, with bases +16, 0, 0, +16. One step is 2,048 units. Use Side and Front for the heights.
2. In **Seams**, choose North, East, South or West. The eight strips run clockwise looking at the chosen cell from above. Each side shows floor / upper road in absolute Y. A dash indicates no corresponding surface. At 27 the north/south route is at **32,768** and the east/west lanes at **0**. The north floor step still deserves inspection.
3. Select one or several trip rows with Ctrl or Shift and press **Probe selected**. **Probe edge** checks all listed rows on that edge. Read the revision, direction, in/out, lane, altitude and outcome together. The player advances 24 straight steps for each requested row. Untested, unavailable, blocked and lane changes are distinct. Even a clear row gives no verdict on turns, gates, grade transitions, supports, a different vehicle or the rest of the map.
4. Choose East → **Find fits**. The library now targets `0/28` from the west. Narrow Recommended by lanes, floors and deck heights, or both. Switch to All neighbours to require the chosen evidence at every occupied neighbour. No common pose is a possible result. Preview checks all neighbours even during a one-edge search.
5. Switch Library to All. Choose `W-M1/40` at 0° and base 0. Inspect the occupied warning and the west seam. Cancel and confirm `W-M1/37` remains. **Connection problems** checks the committed layout. Activate a City entry in Problems to jump to its cell and edge. Rerun the report after an edit. A closure note refers to a local edge and turns with the block. It records intent without closing the road.
6. Enter **Contents** at `0/35`, filter to `5832` and select `m/8/part/0`. Focus a map pane. Alt+. and Alt+, step between coincident owners or matching source instances. Choose Move components, Parent and ΔX **128**. Inspect the destination and apply. Check `m/9/part/0` separately. Focus the map and use Ctrl+Z and Ctrl+Shift+Z. Return to Block and rotate the edited cell with R. World ΔX still means east after the turn.
7. **Move cells** takes whole columns east, rows south and clockwise quarter turns. Negative values reverse direction. Review the outlined destinations. Occupied destinations outside the selection, invalid pivots and out-of-dome moves are refused. Cell bases range from −32 to +31. A local light needs exact multiples of 128 in parent XYZ. X and Z range from −65,536 to 65,408 and Y from −262,144 to 262,016. A radial light has no heading.

Run **F7** for project and resource checks. Use **F5** for private Play and **Ctrl+Esc** to return. On v2 Cities, browsing, previews and cancelled edits preserve v2. The first accepted modular recipe promotes the draft to v3. Give it a new filename. **Classic City copy** only writes to a new path when everything can be represented in v2. Keep your v3 original and use its matching player. The settings in `~/.config/gped/qt-workspace.ini` retain existing display and shortcut preferences. Working guides, lane results and previews are temporary. No new configuration is required.

<a id="m4-items"></a>
## 16 December 2026 · Repeating Scenery and Lamps in Motorway workshop

Save your work, close the earlier session and reopen **Games → GPed** or `gpolice-editor --ui qt`. No setting or map conversion is required. [Technical guide](GPED-IMPLEMENTATION.md#m4-items)

1. Use **File → Save as…** on [Motorway workshop](../examples/gped/motorway-workshop.gped). Choose **Four**, press **1**, select the player and press **F**. Click the Plan header. Use **Plane Y** and X/Z snap of **2,048** each.
2. Choose **Scenery**, browse for `gp1/story/1/7936` and press **Use selection**. Leave **Repeat** checked. Place several towers near the player. Watch the model, its Plan footprint and the Properties coordinates on each click.
3. Choose **Lamp**. The default RGB555 is **32,767** and radius **16,384**. Place lights along the road. Try **31,744** and **65,535** for a wider red light. Only the two strongest lights on each model count, so a weaker nearby light may have no visible effect. Check the Lamp marker and its coordinates.
4. With a map pane focused, use **Ctrl+Z** and **Ctrl+Shift+Z** to undo and redo individual placements. Check lamp colour, selection and camera. Press **F7**, save the copy and reopen it. **F5** starts Play and **Ctrl+Esc** returns.

A new model, changed construction, pinned prefab or texture override may take longer. A click still waits for validation and the recovery file. If refused, read the status, correct the input and try again. For modular City lamps, use exact 128-unit local steps and stay inside the packed range. An invalid coordinate such as Y **2,049** on this example must leave history unchanged. [Other placement controls and limits](#m4) still apply. The placement plane cannot identify which road deck you see.

<a id="m4-perf"></a>
## 16 December 2026 · Milestone 4 placement performance update

Open **Games → GPed** after closing the old session. [Technical guide](GPED-IMPLEMENTATION.md#m4-perf). Your tools, shortcuts, saved preferences and file formats stay the same. There is no performance switch.

On a copy of [Motorway workshop](../examples/gped/motorway-workshop.gped), use Four, select the player, press F and activate the Plan header. Choose Waypoint and leave Repeat on. Place several points near the player at **Plane Y 2,048**. Watch Plan and the other panes, then press **1**, **Ctrl+Z** and **Ctrl+Shift+Z** with the map focused. The 3D marker appears only if its position is in view. A point on the plane can be well below the player. Set Plane Y to the player's height to compare markers at the same level.

A first placement may still take longer. A changed block, prop, lamp, material or prefab may need more work. Source, native limits and recovery errors still refuse the edit. Use F7 to recheck the map. Save a copy and use F5 then Ctrl+Esc to test. See the measurements and remaining limits.

<a id="m4"></a>
## 16 December 2026 · Rapid placement in Qt

Use **Games → GPed** or `gpolice-editor --ui qt`. Start with **File → Save as…** on a copy, particularly for original campaign maps. Use the [command table](GPED-COMMANDS.md#m4-keys). The new controls are in Qt. GTK retains its existing controls.

### Choose and place

1. Choose **Objects** with **1 Select**. In [Relay shift](../examples/gped/relay-shift.gped) select `relay` and press F. Choose **Tools → Sample existing** or use Ctrl+Shift+P. The exact donor `gp1/story/1/7936`, native heading and Y 0 come from the tower. Sampling a placement can carry its name, model, controller, heading, colour or radius. Every addition gets its own ID. Groups and mission links stay with the original.
2. The main **Scenery** or **Actor** button arms the tab’s chosen source. Without a compatible choice it opens the appropriate browser and waits for **Use selection**. Closing it leaves the prior tool active. Right-click the button or press Menu or Shift+F10 to open its variants. **Browse** is for inspection. Opening the second browser leaves the first available. For a fresh Actor choice the rail starts on Matching rig. The browser still checks the actual controller.
3. Activate Plan, then move the pointer. Check the anchor, dashed projected model box or point, heading, altitude stalk and Properties. Click once to place. In 3D aim toward **Plane Y**. Changing panes with a click can take just the focus. Click the header first to be certain. When entering placement from an elevation with Plan visible, Plan becomes active. Front and Side show guides but cannot infer the missing coordinate.
4. The initial world plane is **2,048**. Edit **Plane Y** to set absolute height. For mouse placement the lower strip snaps X and Z to the nearest grid line. Free uses whole units. The choices are Free, 512, 2,048 (default), 8,192, 16,384 and 131,072. For Duplicate the grid applies once to the primary displacement. Y and typed coordinates are exact. Choose **Tools → Placement values** to focus Properties. Enter in an entry or **Apply placement** uses the form. Enter in a pane accepts a live preview. Escape cancels a drag first, then leaves the tool. Camera and model-viewer controls stay separate.
5. Leave **Repeat** checked for successive placements. Uncheck it for a single placement and return to the prior editing tool. On a stationary right release, check the pane, area and Y, then choose **Add last here** or a specific type. This menu adds once even with Repeat checked. For an unchosen source use the browser and accept the exact row. Moving the camera or changing the map can expire a recorded location. Right-click again. Cells and Contents keep their own commands.
6. Use **Scenery → Favourites** or Recent to compare `gp1/story/6/7936` against the first tower. Search the exact string, click the star and **Use selection**. Place it, save and reopen. The two references must remain different. The flyout gives the first five saved keys per collection and the full browser lists the rest. Local lists remain in `$XDG_CONFIG_HOME/gped/asset-browser.json`, with up to 24 recent keys per family. A missing key requires an explicit new choice. Select a prop and use **Replace selected model…** to replace it deliberately.

### What each tool changes

- **Scenery** shows a transformed model box and footprint. This box estimates visual extent. It cannot certify collision, clearance or support.
- **Actor** shows body, template and local controller. Click for the displayed heading, or drag from the anchor in Plan. In 3D use **Shift + left drag** to aim. Heading 0 faces +Z, 16,384 faces +X. Typed headings use 0–65,535. Sample `fighter` in Relay shift. Review the proposed `Appear actor1` under Startup, then Cancel or Apply. An unapplied draft blocks deployment. Apply it deliberately in Mission script first. A committed custom actor and its deployment undo together. Original logic receives no automatic event.
- **Waypoint** accepts a name up to 100 characters. Blank uses the proposed ID, initially `point1` if free. No mission event is added.
- **Lamp** is for City maps. A fresh lamp has RGB555 **32,767** (white) and radius **16,384**. Enter 0–32,767 and 1–65,535 respectively. Check the packed local coordinates. Classic terrain rounds local coordinates in steps of 128 and constrains the block edges. Modular v3 requires exact 128-unit steps within the packed range. Use **4 Resize** after placement. Local Contents lights keep their independent 24,576 default. Orbital has no map lamps.

### Copies, alignment and measuring

**Duplicate** on the rail or **Tools → Interactive Duplicate** previews a group from its primary origin, selected last. Keep the originals visible. Click to review, or enter signed Gap ΔX/Y/Z, Copies and Turn step °. A group of two with Copies 3 creates six new IDs. For example use (−2,048, +256, +4,096) and −90°. Each successive group advances by that gap. Headings advance from the original by the specified step times the copy index. Relative positions within each copy stay fixed. Use a zero turn step for lamps. The last accepted gap starts the next preview with the final group selected. Review all IDs, coordinates, headings and Startup additions under Details. One Apply gives one history entry. **Ctrl+D** keeps its direct copy and scope-specific clipboard behaviour.

**Align** takes the last selected placement as the fixed reference. Choose Origin X, Y, Z, XY, XZ or YZ. Dotted lines show displacement. Space X, Y or Z needs three or more origins with an endpoint last. The two ends stay fixed and intermediate values round to whole native coordinates. Match heading changes only heading. Lamps lack a heading. A protected start, compound, gate, locked or hidden member stops the whole operation. Bounds, floor and deck alignment are unavailable.

**Measure** starts from the first and last selected origins. Alternatively pick two points on explicit planes in Plan and 3D or type A and B. Set Plane Y before each pick. Read signed deltas, horizontal run, straight distance and rise/run. In [Gate Watch](../examples/gped/gate-watch.gped), Receiver yard, select `relay` then `beacon`. Expect vertical +13,000. Move only the beacon up one Delta step of 2,048 and repeat for +15,048. Undo the move. Type (0,0,0) and (3,000,12,000,4,000) for run 5,000, distance 13,000 and slope +2.4. Coincident points have no slope. Measurement makes no revision.

**If a preview stops**, check the active dome or sector, visibility, locks, source and script draft. Position checks do not promise a successful link. F7 rechecks dependencies. Use F5 and Ctrl+Esc on your copy. A plane remains a plane even through glass or over a bridge. [Motorway workshop](../examples/gped/motorway-workshop.gped) has levels near 0 and 32,768. Choose Y deliberately. The current picker cannot certify a visible surface from the displayed frame. Behind-camera, parallel, clipped and letterbox rays are refused. At large scales scroll the rail or Properties, widen the dock or use Single.

<a id="m3"></a>
## 15 December 2026 · Precision editing in Qt

Reopen **Games → GPed** or run `gpolice-editor --ui qt`. Use File → Save as… on a disposable copy.

### Choose the target first

In **Objects**, pick a visible object or use Scene. Shift-click to toggle another one. The last added member is the primary. It has a solid outline, other selected markers use dashes. Right-click for **Pick list** at overlapping objects. Orthographic lists show ID and depth. The 3D picker uses visible hits. F frames the selection. Block and Contents still use the construction controls. Choose Select to leave construction.

With an idle map pane focused, use the first two rows of the left rail, the Tools menu, or **Ctrl+Shift+P**. Select **1** retains plain marker drags and box selection. **2 Move**, **3 Rotate** and **4 Resize** open Properties. Numbers in script, text and numeric controls stay there. Saved shortcuts take priority. Inspect Settings → Keyboard shortcuts… if a digit is unavailable. Ctrl+1…4 and Alt+1…4 retain their camera functions. Ctrl and Alt movement in 3D Select and Modern Alt-orbit retain their existing meanings.

A disabled tool gives its reason in the tooltip and command palette. For a blocked group, show and unlock its layers or explicitly choose **Tools → Select eligible only · Move**, **Rotate** or **Resize**. This changes the selection without editing the map. A gate uses its existing discrete controls. One incompatible member blocks a group transform.

| Tool | Drag | Numeric entry in Properties |
| --- | --- | --- |
| Move | Drag X, Y or Z, a labelled plane, or the centre. The centre obeys the lower movement selector. Plan and 3D default to XZ, Front to XY and Side to ZY. | Delta adds signed offsets. Absolute positions the primary and translates every member equally. Blank fields stay unchanged. |
| Rotate | Drag around the ring. Clockwise is positive about world Y. The arc shows the signed turn. | Delta adds degrees. Absolute sets the primary heading with the same turn applied throughout the group. Native 16,384 is 90°. |
| Resize | Drag the square lamp grip horizontally. Right increases radius. The rim stays centred. Near an edge the grip moves inwards to leave drag room. | Absolute starts selected and sets all selected lamp radii. Delta adjusts each existing radius. Enter 1–65,535 native units for a final radius. Colour and position stay fixed. |

**Keyboard route.** Focus the map, press the tool digit, open **Tools → Numeric transform** from search, then Tab between fields. Choose Entry with the arrow keys. Mixed means the original values differ. Enter a value in just the fields you want. Press Return in a numeric field or choose Apply once. Typed values bypass drag snapping. Use Esc in a field or Cancel preview to discard it. Use Ctrl+Z and Ctrl+Shift+Z with a map pane focused to undo and redo the named operation. Editing a text box uses its own history.

**Movement.** World and Delta snap are the defaults. Choose Free, 512, 2,048 (default), 8,192, 16,384 or 131,072 below the views. **Grid** beside Labels toggles grid visibility. **Drag snap → Grid** in Properties lands on a grid line. The first step in either direction goes to the next line. Delta retains the original off-grid offset. The primary is snapped once. On a heading-bearing primary, Local uses its starting yaw for Plan, 3D and typed Delta. Elevations and Absolute stay world-aligned. Local uses Delta snap. Vertical is always world Y. A step smaller than the drag threshold uses at least one threshold of travel. For more control zoom in. For an end-on axis or plane, use Front, Side or numeric entry. A blocked drag never jumps to another axis.

**Turning.** Choose Free, 1°, 5°, 15° (default), 45° or 90°. A single target turns in place. A group starts at **Bounds centre**. Select **Primary**, **Individual** or right-click Plan → **Set rotation pivot here**. For keyboard access enter Pivot X and Pivot Z and choose **Set world pivot**. Picked pivots belong to this selection. Changing selection discards the point. A lamp cannot turn. Resize is limited to City map lamps. Models, blocks, gates, triggers, sectors and local block lights have no free scale here.

**Read the preview.** Check the old outline, proposed marker and model bounds, signed change, primary result, selection count and ✓ Valid or ✕ Stop. The 3D lamp circle shows the radius at the lamp's depth. The preview leaves the linked model in its original place until release. Zoom or maximise with Space if labels overlap. Properties gives the full readout on narrow panes. A valid project can still fail resource linking or have blocked routes. Run F7, F5 and Ctrl+Esc separately.

**Five-minute example.** In [Gate Watch](../examples/gped/gate-watch.gped) choose Receiver yard and select `beacon` above `relay`. Focus Front, press F then 2. Drag Y up one Delta step, from 13,000 to 15,048. Esc before release restores the start. Compare Grid at 14,336 and cancel again. Repeat Delta and release. X stays 7,377,120 and Z stays 2,448,832. Press 4 and enter radius 32,768 in place of 28,416. Undo twice, redo twice and save a copy. In [Relay shift](../examples/gped/relay-shift.gped) try four +90° turns of `relay`, then add `approach` and compare the pivots.

**Recovery.** Esc, a conflicting right press, a lost drag, hiding its pane, switching tabs or starting Play abandons a live handle. A failed recovery write refuses the edit or history change. Check disk space and the permissions of `$XDG_STATE_HOME/gped/recovery` (normally `~/.local/state/gped/recovery`), save a separate copy and retry. Source text still being edited is separate from the committed recovery snapshot. Do not rely on recovery for unapplied text. Tool choices, grid step and pivots live in the current tab. Key overrides stay in `$XDG_CONFIG_HOME/gped/qt-workspace.ini`. No portable settings, player settings or GTK keys change.

<a id="m2"></a>
## 15 December 2026 · Navigating a map in Qt

Save any open work, close the editor and reopen GPed, or run `gpolice-editor --ui qt`. Both game libraries are required. No map conversion is needed.

**Start here.** Choose **Settings → Viewport controls…**. Fresh workspaces start on **Balanced**. Existing workspaces retain **GPed Legacy** and get an invitation in the status bar. Choose Balanced and OK to try it. Return to this dialog to switch back. The profile and its options live in `$XDG_CONFIG_HOME/gped/qt-workspace.ini`, normally `~/.config/gped/qt-workspace.ini`. GTK and the model previews keep their own controls.

Click the **3D** title to focus without placing. The **Fly** button next to it opens the same menu as **View → Camera**. Its label changes with the mode. The readout gives speed, pivot source and distance in native units. Hover for the full coordinates, effective speed and profile hints. On small screens use **Space** or **□** to maximise, or choose **Single**. The menu bar can be under **More → Menus**. **Ctrl+Shift+P** finds the named camera commands.

| Gesture | Balanced | GPed Legacy | Classic | Modern |
| --- | --- | --- | --- | --- |
| Left drag in Fly with Select | Empty background drives level and turns | Look | Drive, including over unselected geometry | Box visible objects from background |
| Right drag | Look in place | Look | Look | Look and enable flight while held |
| Middle drag or left and right together | Strafe and lift | Middle looks, chord cancels | Strafe and lift | Track in the screen plane |
| Shift + middle | Orbit | Orbit | Orbit | Orbit |
| Ctrl + left drag on a selection | Move in XZ | Same | Same | Same |
| Alt + left drag | Change height | Change height | Change height | Orbit. To edit height use Move Y in Front or Side |
| Flight with 3D focus | WASD or arrows, E up, Q down | Same | Same | Hold right or choose Latch keyboard flight |
| Wheel or vertical two-finger scroll | Dolly by distance | Fixed forward step | Dolly by distance | Dolly by distance |
| Plan background | Left box, middle or right pan | Same | Left slow pan, right fast pan, both vertical zoom. Choose Camera → Orthographic views → Marquee in Plan for a box | Same as Balanced |

**Picking and placement.** Left-click selects or places on release. Shift-click toggles a marker. Classic also accepts Ctrl-click. Right-click opens a menu. On a visible surface choose **Set orbit point here**. Use **Pick list** for nearby visible markers or search Scene. A blank pixel offers no surface point. Area selection respects depth, alpha holes, locks and visibility. A visible marker is a separate selection target. Existing Plan and elevation marker drags still edit. Scroll at the pointer to zoom in any orthographic view. In Front and Side use middle or right to pan. Classic also pans and zooms on empty elevation background.

**Using fewer buttons.** Choose **Orbit** or **Pan** and left-drag the background. Pan moves the eye and pivot together. Select **No chords** in Viewport controls to disable two-button gestures and allow this left drag over geometry too. Use **Fly** to restore normal selection gestures. In a placement tool, right-drag is always available. Avoid a stationary left click if you intend only to navigate. With keyboard alone choose **Keyboard Look** from Camera or the palette. Arrows turn in steps, + or − dollies and Esc ends Look. Use **Latch keyboard flight** in Modern for hands-free flight keys. Tab and Enter reach the menu options. A device that cannot provide relative motion uses a bounded drag. Release and start a fresh drag at the edge.

**Adjusting speed.** Hold right and scroll to change speed without opening a menu, or use **Flight speed**. The steps are ⅛, ¼, ½, 1, 2, 4, 8 and 16×. At 1× you travel 65,536 units/s, half a City block each second. Shift multiplies keyboard flight by 3.25. **Fine control** multiplies translation and dolly input by ⅛. A vertical drive of 400 logical pixels corresponds to one second of level travel. The default turn is 0.006 radians per logical pixel. **Look sensitivity** accepts 10–400%, initially 100%. **Invert pitch**, **Reduced motion** and **No chords** start off. Reduced motion halves translation, turning and dolly input. Choose **Reset this profile** and OK to reset the selected profile. Applying a profile starts in Fly at 1× without Fine or a latch. There is no smoothing.

**Find your way back.**

- **F** frames the visible unlocked selection across the retained panes. The scope beside the tabs decides between objects, cells and contents. Balanced, Classic and Modern preserve direction and use the transformed bounds. Point targets get two grid steps of radius, with 2,048 per step in Free. Legacy retains target-relative framing. With no eligible target use **Go to player**.
- **Home** fits the active orthographic view or tries to fit the district or orbital sector in 3D. Legacy 3D Home frames the selected target or player. If fog or clipping hides detail, use **Plan overview**, select a smaller target and press F. A wholly out-of-range fit can open Plan automatically. Check Flight fog, the active district, layer visibility and the elevation depth filter. Framing does not remove intervening structures.
- **Level view** sets pitch to zero without moving. **Camera Back** reverses a camera jump. **Go to player** frames the start. **Reset view** returns to the opening player pose, clears following and resets motion settings for this tab. Blocks → **Return to view** still restores the pre-frame pose. Map Undo is separate.
- With a map pane focused, **Ctrl+1…4** store and **Alt+1…4** recall the four slots in this tab. **Camera → Session bookmarks** works if the desktop or a saved command takes a key. A saved shortcut wins. Check **Settings → Keyboard shortcuts…** before rebinding. Slots disappear when the map closes. No camera history enters a project, recovery copy, save or card.
- **Camera → Orthographic views → Show 3D camera** starts on. The hollow eye, heading wedge and dashed pivot line are guides. Right-click **Move camera here** in Plan, Front or Side to move just the two visible coordinates. **Follow 3D** starts off for each pane. Turn it on individually. Panning or zooming by hand pauses that pane until re-enabled.

**Practice without saving.** Open [Relay shift](../examples/gped/relay-shift.gped), pick `relay` in Scene, focus 3D and press F. Orbit halfway, drive past the tower and lift with both buttons. Store slot 1. In [Gate Watch](../examples/gped/gate-watch.gped) select Receiver yard and `beacon`, press F, lower speed and inspect the mast gap. Try Back. In [Outer beacon](../examples/gped/outer-beacon.gped) speed up, level and frame `beacon`. Switch back and recall slot 1. In [Motorway workshop](../examples/gped/motorway-workshop.gped) choose Block, pick `0/35`, frame, enter Contents and frame `m/8/part/0`. Test F5 and Ctrl+Esc. A held movement key must be pressed again. Esc, switching tabs or leaving a pane cancels pending input. A chord, a drag out and back or a speed change must never place an item. Automated evidence and open checks.

<a id="m1"></a>
## 15 December 2026 · Which target am I editing?

Save your work and reopen **Games → GPed** or run `gpolice-editor --ui qt`. The local [Milestone 1 installation](GPED-IMPLEMENTATION.md#gped-m1-install) keeps existing layouts and bindings. A new map starts in **Objects** with **Select**. Look beside the map tabs for the current scope. Click that button to switch, or use **Tools**. A browser may stay open in every scope.

| You want to | Use | What changes |
| --- | --- | --- |
| Inspect a library | **Browse → Blocks**, Scenery browser, Actor browser or Materials | Opening a browser preserves the tool and draft. In a City, picking a library row previews a source. Choose **Block** to work on the map. The independent model windows still have Dock and Pop out. |
| Edit an object | **Select**, then click a marker in Plan or a Scene entry | **Objects**. Ctrl+D duplicates, F frames and Delete removes the selected editable objects. The player, gates, compounds and locked layers have restrictions. |
| Edit a City square | **Block**, then click the destination in Plan or 3D | **Cells** shows the address. Ctrl+D copies the selection. Choose a free destination and press Ctrl+V to paste. F frames the cell. Delete clears selected cells. Right-click in Plan and check the menu address before acting. |
| Edit part of a block | **Contents** or double-click a City square with Select | Select a model part or light. F frames the selected component. Ctrl+D adds an independent copy 2,048 units along local X. Delete removes the selected editable components. |
| Return to objects | **Select** or choose an object in Scene | Construction ends even with the browser open. Closing the browser alone leaves the scope active. With a map focused, Esc cancels a drag, a preview or a stroke first. Otherwise it backs out of Contents to Cells, then Objects. |

**Try it without saving.** In **File → Custom maps…** open [Relay shift](../examples/gped/relay-shift.gped). Choose `relay` in Scene, open **Browse → Blocks**, focus Plan and press Ctrl+D, F, Delete. Undo the deletion and the duplication separately with Ctrl+Z. Open [Motorway workshop](../examples/gped/motorway-workshop.gped), choose **Block**, select `0/35`, press Enter with no pending preview and filter Contents for `5832`. Choose the half under `m/8`. Return focus to the map, press F, Ctrl+D, Delete and undo twice. Hiding the browser leaves these targets intact. Copy, Frame and browsing add no undo steps. If editing is disabled, check the reason in the palette, show and unlock Terrain, then confirm a cell or component is selected. [Gate Watch](../examples/gped/gate-watch.gped) uses the original kit picker. [Outer beacon](../examples/gped/outer-beacon.gped) has no City terrain.

**Find a command.** After Redo come Single, Pair, Four, Fit (Home), Frame (F), Browse and the panel buttons. **Script** opens custom source or the original event editor. **Window → Script panel** toggles the dock. **Check** (F7) has a Problems menu. **Play** (F5) becomes **Stop**. Ctrl+Esc returns from play. Space restores the previous split. On a narrow screen use **Panels**, the current layout button or **More**. At large type on very short screens the full menu bar moves to **More → Menus**. Scroll the tool rail and use Single when Four leaves too little height. Compact depth labels ±8k, ±32k and ±128k mean 8,192, 32,768 and 131,072 units.

**Keyboard and recovery.** Press Ctrl+Shift+P, search a command or dock, select a result and press Enter. Construction shortcuts need a focused map pane. Leave text, number and model controls before using map keys. Use **Settings → Keyboard shortcuts…** to rebind. Each construction shortcut takes one key combination. A repeated assignment is rejected. [Workspace settings](#arrange-the-workspace) stay in the same file. If the strip is missing after reopening, check [the selected installation](GPED-IMPLEMENTATION.md#gped-m1-install) and the Qt option. The GTK workspace keeps its earlier controls.

A placement click commits on release. A drag beyond the click threshold and back, an extra button, Esc or losing focus cancels a pending click. A placement double-click creates at most one edit. The [Milestone 2 camera](#m2) supersedes the earlier navigation controls. Precision tool development remains separate. If preserving an exact native heading, avoid applying unchanged properties until the rounding issue is resolved.

GPed creates combined maps for the two native Linux games. A map can use a PC building, a sequel actor and several player vehicles in one continuous mission. Both games must be installed to edit or play. The original campaigns still launch individually. [Technical guide](GPED-IMPLEMENTATION.md) · [Mission commands](GPED-COMMANDS.md) · [Example city](../examples/gped/relay-shift.gped) · [Example sector](../examples/gped/outer-beacon.gped)

## Qt workspace

### Start GPed

Choose **Games → GPed** or run `gpolice-editor` in an installation that includes the editor. For source builds follow the steps below. Open **File → Custom maps… → Example · relay-shift** and choose **Open and play**. Press Ctrl+Esc to return to the editor. F5 plays the current draft in the 3D pane.

Both workspaces share projects. The original games keep their x86-64 and i686 targets. New editor and custom map development targets 64-bit Linux first. Windows and macOS releases depend on both games being ported there. The preview uses OpenGL. Vulkan experiments for the editor and both games are planned.

### Starting the development editor

Build or install both games with their [libraries](#installation-libraries-and-configuration), matching player and preview library. On a Debian-family system with split PySide6 packages, install `python3-pyside6.qtwidgets`, `python3-pyside6.qtopengl`, `python3-pyside6.qtopenglwidgets`, `python3-cairo`, `python3-numpy` and `python3-xlib` for the system Python. Use the Qt platform plugin for your desktop, an OpenGL 3.2 driver and, for integrated Wayland play, `xvfb`. From the checkout root run

```sh
gp2/GPed --check-install
gp2/GPed --ui qt gp2/examples/gped/relay-shift.gped
```

Use `gp2/GPed --ui qt --libraries` to set missing paths in a source checkout, then reopen it. `--check-install` checks the games. Launching the editor also checks the toolkit. `--ui auto` prefers Qt and tries GTK 3 if the Qt imports are missing. Use `--ui gtk` for the earlier editor. The command line takes priority over `GPED_UI`, which accepts `qt`, `gtk` or `auto`. If Qt reports a platform plugin or GL context failure, repair the plugin or driver or select GTK explicitly.

### Arrange the workspace

The left rail groups commands under Edit, Place and Build. Scroll the rail on short screens. A new profile opens Four with 3D and Plan above Side and Front, Plan active, snapping at 2,048 units, Grid and Labels on. Properties opens by default at a window width of at least 1,150 logical pixels. The [viewport guide](#vandora-style-workspace) describes the shared tools and axes. The following instructions cover the Qt menus where they differ from GTK.

| Task | Qt control |
| --- | --- |
| [Rearrange](#pane-order) | Drag a viewport title onto another pane to swap them. Esc cancels. The order is saved on normal exit and in named workspaces. |
| Navigate | Click a pane or press Ctrl+Tab to cycle. Use Single, Pair or Four after Redo, under the current layout button or in More. Press Space or click □ to maximise and restore. Home fits the active pane. F frames the selection. |
| Move | Scroll to zoom and middle- or right-drag to pan in the orthographic panes. Shift-click adds or removes a marker. Drag in Front or Side to change altitude. Escape cancels that drag. Choose a depth range in the pane header. |
| Fly in 3D | Drag to look, use WASD and Q/E to move. Ctrl-drag translates a selection and Alt-drag adjusts its height. |
| Manage panels | In **Window**, open Scene, Layers, Properties, Script panel, Debugger or Problems. Drag an attached panel title to rearrange it, over another panel to tab them, or outside to float. [Floating titles](#floating-windows) move the window freely. Use Dock to attach it. F6 hides and restores those panels. [Asset browsers](#browse-scenery-and-actors) have their own Dock button. |
| Save a layout | Arrange Scene and Properties for object placement. Choose **Window → Save workspace…**, enter `Placement` and press OK. Open **Restore workspace…** to recall it. **Reset workspace** returns to Four with centred dividers. |
| Appearance and keys | Choose **Settings → Editor display…** for Recommissioned, Corsair (Light), Corsair (Dark) (default), UnrealED or System, and Auto or 100, 125, 150, 175 or 200 percent. **Keyboard shortcuts…** changes menu keys. Duplicate assignments go to Problems. Ctrl+Shift+P searches available commands. |

Qt saves the last layout, window geometry, named layouts, shortcuts and appearance in `$XDG_CONFIG_HOME/gped/qt-workspace.ini`, usually `~/.config/gped/qt-workspace.ini`. On first use it reads compatible layout choices from GTK’s `workspace.json`. Use **Reset workspace** to recover a missing panel. Reopen maps after restarting. Only local interface preferences persist in that file.

### Browse scenery and actors

**Open two independent windows.** In Qt use **Window → Assets → Scenery browser** and **Window → Assets → Actor browser**. In GTK the two commands are directly under **Window**. You can also choose **Scenery → Browse scenery…** or **Actor → Browse actors…** in Properties. Each window opens separately by default. Leave both open and click the map to keep editing. Drag a title bar to move a window anywhere, including over the editor. Dragging never docks it.

**Dock deliberately.** Click **Dock** inside one browser to attach it on the right. Its list moves above its preview. Dock the other browser to use tabs. Click **Pop out** in either one to detach it. Each keeps its own filters, exact source and preview. The divider adjusts the space between the two views. The docking choice lasts for this editing session. Changing map tabs or starting play closes the browsers so the next selection uses the correct map. Reopen them with the same commands. Old layouts that contained an Assets panel cannot pull a floating browser back in.

**Find a source.** Start with **Both games**, **All missions**, **All** and **Catalogue** order. Search a name, ID or full path. Narrow the game and story or bonus mission together, or use one of these collections.

| Collection | What it shows |
| --- | --- |
| Current kit | Sources from the active map’s resource library. |
| Used in map | Placed scenery references, authored actor templates or donors, or material replacements. Stock scenery embedded in terrain is outside this list. |
| Favourites / Recent | Click the star to add or remove the exact source. Recent keeps the last 24 distinct choices per type, newest first by default. |
| Actor bodies / Skin parts / Terrain parts | Scenery referenced by actors or skins, or compact pavement and terrain detail. These uses can overlap. Use **Paint → Browse blocks…** to place pavement. |
| Matching rig | Local actor templates and donors with a matching joint and skin layout. Selecting a candidate runs the full transfer check. |

**Compare variants.** Click a heading to sort the full result, then click again to reverse it. You can also use the order selector and arrow. **Previous** and **Next** move by 300 groups or individual actor rows. Expand a scenery or replacement material row to see its sources. Selecting a heading shows the first matching source, preferring the current kit in catalogue order. The selector above the preview always identifies the source that **Use selection** will take. **Thumbnails** switches to a visual grid. Click it again to return to the list. The small images sample colours from the model. Use the interactive viewer to check the full texture. Actors keep separate template rows even when their bodies look alike. GTK’s original campaign projects also offer **Browse by kit…** for the earlier target and donor picker.

**Example.** In [Relay shift](../examples/gped/relay-shift.gped), search Scenery for `GpctCltower`. Expand the GP1 row to compare its 22 sources. Choose Story 6 and click the star. Try **Favourites**, clear the search and check the exact source above the viewer. Choose **Use selection**, click in Plan and select the new prop. Its reference should be `gp1/story/6/7936`. The original relay still uses Story 1. To find that source directly, switch back to **All** and search `gp1/story/1/7936`. In the Actor browser, **Used in map** finds the patrol template in this example.

**Installation and recovery.** Reopen the updated editor with [both game libraries configured](#starting-the-development-editor). No extra package or map conversion is needed. Qt and GTK share `$XDG_CONFIG_HOME/gped/asset-browser.json`, normally `~/.config/gped/asset-browser.json`. Favourites and recent choices are local. For an empty list clear the search and reset all three filters. Hover over an unavailable count to see which saved references are absent from the current catalogue. Check the map and library paths. A visible model can still fail a controller or material check. Read the message beside **Use selection**. Select the original prop and unlock Scenery before applying a replacement.

### Inspect a model in 3D

Open **Window → Assets → Scenery browser** in Qt or choose **Scenery → Browse scenery…** in Properties. GTK opens a separate library window. Pick a model to see its textures from any side. The combined **Actors** browser also shows the source body. In a combined Qt City, **Browse → Blocks** opens the [textured construction browser](#modular-construction). Original campaigns and GTK keep the plan preview. **Materials** uses an image preview.

| In the model view | Action |
| --- | --- |
| Hold the left button and drag | Turn the model horizontally and look above or below it. Click the model view to focus it, then use the arrow keys for 15° steps. |
| Scroll up or down, or press + or − | Zoom from ¼× to 8×. Each new selection starts at 1×, fitted to the view. |
| Hold the right button and drag | Move the picture to inspect a detail when zoomed in. |
| Double-click, press R or choose **Reset** | Restore the centred three-quarter view. The map camera and object heading stay put. |
| Choose **View in 3D…** | Open a resizable viewer with its own camera. In Qt the button sits below the preview. In both interfaces it is also available in Properties for chosen scenery or a selected prop. Close it to resume editing. |

**Try the relay tower.** Open [Relay shift](../examples/gped/relay-shift.gped), search for `gp1/story/1/7936` in Scenery and turn the tower to inspect its yellow band. Choose **Use selection** and click in Plan to add a copy. Select that prop and choose **View in 3D…** to inspect it again, or **Replace model…** to browse alternatives. Turning a preview never rotates the placement. Set **Heading °** in Properties and apply the change to turn the placed object. Undo the copy with Ctrl+Z if you were only trying it out.

**What the preview shows.** The source mesh uses brighter inspection lighting and the first frame of each animated material. Check the map’s 3D pane for material replacements and animation, and use F5 for articulated vehicles in motion. The viewer has no saved settings and needs the same OpenGL 3.2 setup as the [editor](#starting-the-development-editor). No map conversion or additional download is needed.

**If something is missing.** Click **Pop out** in a docked browser to resize it independently. If a row is missing, clear the filter and choose **Both games**. A model can be visible while **Use selection** is disabled. Read the compatibility reason below the button. A pavement record needs **Paint → Browse blocks…**. For missing media check **Settings → Game libraries…** and restart. If all models fail, check the OpenGL driver. [Implementation and browser assessment](GPED-IMPLEMENTATION.md#model-viewer).

### Edit, check and fly

1. Open **File → Custom maps… → Example · relay-shift → Open**. Save a copy with Ctrl+Shift+S. Ctrl+N opens a new city or orbital tab. Ctrl+O opens a file. Dropping local `.gped` files also opens tabs. Each tab keeps its own selection, cameras, script draft and undo history. A dot marks unsaved edits. Ctrl+S saves, Ctrl+W closes and **File → Recover…** lists interrupted, committed edits. Apply free-form script changes to include them in recovery.
2. In a combined City, **Paint → Browse blocks…** opens [construction](#modular-construction). Choose **Block** to target cells. Pick an empty destination in Plan, select a design and choose **Place**. Keep the original Relay shift file by saving under a new name. Ctrl+Z and Ctrl+Shift+Z undo and redo. **Window → Assets** also [previews scenery and actors in 3D](#inspect-a-model-in-3d) and displays material images. Filter by text or source game and page through 300 headings or templates at a time. For material transfer select the existing texture first, then the replacement. An incompatible asset explains why **Use selection** is disabled. Paint and Lamp require city terrain.
3. Return to Relay shift. Search for `approach` in **Scene**, select it and choose **Find script uses** in Properties. Choose the exact operand in [Link](#m6) and use **Go to source** to inspect its line. **Mission → Mission script** opens the source panel for custom logic or a searchable record editor for original logic. Use **Insert** for a command, **Insert ID** for a reference, **Apply script** to validate it or **Revert** to discard the draft. F7 checks the project and linked resources. Try an invalid command on a new line, press F7, click the error, remove that line and check again. For original events filter by record or operand, choose a record, edit its operands or text and accept. Unknown signatures stay read-only.
4. Press F5. The native player runs the current draft **inside the 3D pane** by default. The other visible panes stay in place and editing pauses. If 3D was hidden, it opens temporarily. Click inside to play. **Mission → Mission debugger** shows available state and events. Activate an event row to stop and inspect its source. **Restart test** rebuilds the snapshot. Ctrl+Esc or **Mission → Stop and edit** returns to the same map, selection and layout. F5 also stops with editor focus. Use **Open and play** for the same route directly from the library.
5. If Play fails, read **Problems**, run F7 and check both games with `--check-install`. For embedded play check python-xlib and the display. On Wayland check Xvfb as well. Qt reports a missing bridge. Select **Settings → Graphics… → Display → Windowed** or **Fullscreen** explicitly if desired. Switch back to **Embedded** for in-pane tests. The live game, unlike the editing camera, runs the full simulation and instruments.

[Qt source and reproducible checks](GPED-IMPLEMENTATION.md#qt-workspace) · [Dated results and limits](DEVELOPMENT.md#gped-qt-20261214)

## Play a map

1. Start **GPed** (`gpolice-editor` or `./GPed` from `gp2`). Choose **File → Custom maps…**. The library now lives inside the editor. Remove any old Custom Maps pin from your desktop.
2. Choose **Example · relay-shift**. Read the briefing, loadout and objectives. Choose **Open and play**. Use **Open** instead to inspect the map, then **Play map** (F5) to test your changes. The first run may take time to prepare local media.
3. Use forward thrust (W on the default keyboard) to reach the relay. The Havoc hands over to a Rhino. Continue forward to the depot. The second waypoint follows the new vehicle. The results screen shows the debrief. Use the displayed exit control to return to GPed. Use **Stop and edit** or **Stop test** to end a run early. Stop before switching maps.
4. Choose **Example · outer-beacon** for an orbital flight. Keep the Corsair on its starting heading and move forward to reach the beacon.
5. Use **File → Open…** (Ctrl+O) for a file anywhere, then F5. For a permanent library, put the source file directly in `$XDG_DATA_HOME/gpolice-recommissioned/Custom Maps`, normally `~/.local/share/gpolice-recommissioned/Custom Maps`. **Refresh** rereads the list and briefing.

## Graphics

Choose **Settings → Graphics…**. Try **Medium** on the **Relay shift** example, turn **Use flight range in 3D view** on under **World**, then choose **Apply**. Inspect a street in the 3D pane and press F5. To compare, return to the editor, change **Haze** to **Atmospheric**, set strength to 150% and apply. Start Play again. A running flight keeps its original settings.

**Original**, **Low**, **Medium**, **High** and **Extreme** adjust groups of effects while keeping your display, field of view and intensity sliders. **Custom** indicates a combination outside those presets. **Defaults** restores the full draft. **Cancel** discards it. **Apply** saves your choices for later sessions without changing the project, either campaign’s INI or its saves.

| Tab | Controls and starting values |
| --- | --- |
| Picture | SMAA, trilinear filtering, normal texture gamma, Remastered flight blur at 100%, selective bloom at 35%, lens flare on, Medium GP1 effects and Extreme animated textures. Choose Off, SMAA or supported 2×/4× MSAA. Original blur uses the sequel feedback effect and turns blur off in GP1. |
| World | Long editor view, Further depth at 1% for GP1 and combined maps, original GP1 depth Very far, unlocked range off (8,388,608 units), Original haze, 213% atmospheric strength, full model detail and Sharp GP1 ground. High distance and traffic can slow a large city. |
| Vehicles | 80° horizontal field of view at 4∶3, automatic framing and gameplay view, completed cockpit, Extreme shadows at 70% opacity and 100% range, high traffic and extended civilian range. Original shadows are specific to GP1 and disabled in sequel play. |
| Interface | Auto combined instruments, HUD visible, HD instruments and lettering, scaled lines, 75% phosphor, scaled GP1 labels, vector text at 150%, frame counter, remastered menus, CRT and movie height scaling on. Screen adjustments start at zero. Menu and movie controls only affect screens that actually appear. |
| Display | Embedded play, fixed 1024 × 768, monitor 0, VSync off, uncapped frame rate, 60 fps when fixed, queue 1, nearest GP1 scaling, automatic OpenGL version. Choose Windowed or Fullscreen to use desktop size or set a resolution and monitor. All play modes start in GPed. |

**Effects · GP1** controls the first game’s flight effects. Original and Low presets choose the matching effects level. Medium and above choose Medium, which adds glow and local lighting. Below OpenGL 3.0 Medium falls back to Low. This row is disabled for older GP1 installations. Combined and GP2 maps use the sequel’s effects.

The 3D pane previews framing, field of view, material filtering, anti-aliasing, palette gamma, bloom, atmospheric effects, combined lens flare and texture animation, and orbital detail. Flight range controls the city fade. Leave it off for distant edits. **Play** shows moving traffic, vehicle shadows, blur, cockpit, HUD and final screen presentation. Plan, Side and Front stay clear for editing. GP1 uses its own renderer for original missions. The combined player uses the sequel renderer with a new flare based on visible bright materials, the GP1 distance scale and animation tiers. A game name on a control indicates its scope. GP1’s original Near through Very far options take effect in flight. The pane uses Very far for that group.

Settings live under `$XDG_CONFIG_HOME/gped` (usually `~/.config/gped`). `graphics.json` stores the profile and `custom-hud.txt` stores instrument layout. The old `CustomMaps.ini` is left in place and ignored. To recover from an invalid profile, open **Graphics… → Defaults → Apply**. If a choice is grey, check its parent option, driver support and the OpenGL ceiling. For missing preview effects rebuild the matching native player and preview library, then reopen GPed. [Build and tests](GPED-IMPLEMENTATION.md#shared-graphics)

## First flight

1. Open **GPed** or run `./GPed` in `gp2`. The editor starts in a blank 6 × 6 city. Choose **File → New** or Ctrl+N for another size. **City** accepts 3–32 blocks on each axis. **Orbital** accepts a sector radius of 16,384–8,388,607 world units, initially 524,288. The first scene has a single player start. There is no tutorial route to delete.
2. Choose **Mission → Mission settings…**. Give the map a title, briefing and success debrief. Both texts allow up to 4,096 Latin-1 characters. A short first sentence works best on the results panel. Select a starting vehicle. Changing between air and ground families resets the start altitude to 16,384 or 2,048 respectively. Check clearance after changing terrain or ceiling. The city sky colour applies to the active dome.
3. For a free flight, press **Check**, then **Mission → Play / stop test** or F5. An empty `Startup` gives free play. For a short mission, choose **Waypoint**, set the altitude to 16,384 and place a point ahead of the Havoc. In a default city, set its inspector position to X 4,063,232, Y 16,384, Z 4,103,232 and press **Apply properties**.
4. Open **Mission → Mission script…** and replace the text with the example below. Use the point's actual ID from the scene list if it differs from `point1`. Choose **Apply script**, **Save as**, **Check**, then F5. Hold W. Passing through the goal completes the mission.
5. Click in the game to play. Ctrl+Esc or **Stop and edit** returns from an embedded test. **Restart** recompiles your edits. If integration is unavailable, close the separate game window or use the editor's stop button. **3D view** shows the world without running the mission.

```text
objective 1 "Reach the marker."
Startup
  ObjectiveAvailable 1
  Move player point1
  ActivateEvent arrival

when arrival Proximity player point1 9000 12000 9000
  Objective Done 1
```

## Vehicle and HUD options

| Environment | Starting vehicle | Other choices | Auto instruments |
| --- | --- | --- | --- |
| City | Havoc | Venom, Rhino, Raptor | GP1 style on Havoc and Venom. Rhino and Raptor have dedicated panels. |
| Orbital | Corsair | None | Corsair panel |

**Custom starting loadout** enables quantities from 0 to 99 per displayed slot. Leave it off to use the vehicle defaults. A change of vehicle refreshes the available slots. Crew commands depend on the mission. A later transfer uses the incoming vehicle's normal starting inventory.

Choose **Auto**, **GP1** or **GP2** in **Settings → Graphics… → Interface** or **Mission settings…**. GP1 style uses the PC shield ring, compact radar, green altitude and throttle readings and paired equipment readouts. GP2 selects the sequel instruments for the shared craft. Specialist craft always keep their own instruments. Auto and GP1 therefore look alike for the current five vehicles. The preference belongs to the player and travels across sessions. A shared file cannot override it. All vehicles use the sequel simulation and its controls.

## Build a vehicle handover

Open [Relay shift](../examples/gped/relay-shift.gped) with `./GPed examples/gped/relay-shift.gped`. Save a copy in your maps folder before editing. Find the `land` event. It runs when the Havoc enters a box around `approach`. It completes objective 1, shows objective 2, then runs these actions.

```text
  Transfer Rhino yard
  Move player finish
  ActivateEvent delivery
```

Use **Waypoint** to place the arrival point `yard` above a clear surface. Specify the vehicle exactly as shown in the selector. A city event can transfer once to a Havoc, Venom, Rhino or Raptor. A subsequent `player` reference follows the incoming vehicle. Use separate events at different times for successive changes. Transfers during Startup, simultaneous changes and city-to-orbit transitions are unsupported.

### Objectives, timers and sight

- Declare objectives **1–16** for required tasks and **17–32** for optional tasks. `ObjectiveAvailable` reveals a task. A hidden required task still counts. The last required `Objective Done` starts success. An early `MissionAcomplished` cannot skip required tasks. Failure of a required task ends the mission. A failed optional task can coexist with success.
- A map with zero required tasks stays open until an explicit success action or the player exits. **Check** catches required tasks with no completion action. It cannot prove that every path reaches the action. Use the debugger to check the events that actually fired.
- Use `TimeRelative 5` for a five-second delay and `Every 2` to repeat. `TimeActivated 1 2` requires flag 1 to stay set for two seconds. Use whole seconds. Clear the flag to restart the countdown.
- `Seen player fighter` and `NotSeen player fighter` test a clear line between deployed actors. At least one live pair is required. A view through a wall or across separate regions is blocked. Camera orientation and other moving vehicles do not affect this test. Use `Proximity` as an additional condition for range.
- Use `Destroyed` or `NotExists` as appropriate for the actor's lifecycle. The raw retail conditions `Wrecked` and `QuickTimeRelative` are unavailable on combined maps.

## Saving and finding your maps

Use **File → Save** (Ctrl+S). A new combined map starts in **Custom Maps**, normally `~/.local/share/gpolice-recommissioned/Custom Maps`. Enter a name such as `Night patrol.gped`. In **File → Custom maps…**, choose **Refresh** and select **Night patrol**. The list uses the file name. The briefing shows the title from **Mission → Mission settings…**. To edit it again, press Ctrl+O in GPed.

**Save as…** (Ctrl+Shift+S) makes a separate copy. A bundled example always asks for a destination. For a file outside the library, the chooser remembers its containing folder while it is open. The library lists `*.gped` files directly inside **Custom Maps**. For a file in a subfolder or elsewhere, choose **File → Open…**. If a map fails to load, read the message below its name and run **Mission → Check** in GPed.

Combined maps use format 2. **File → New** never changes a campaign slot. Older campaign projects and their copies stay in format 1. They open in GPed and retain their original game and mission. Saving one in **Custom Maps** does not convert it. Use a fresh combined project to list the map in **File → Custom maps…**.

## Opening an original game map

Choose **File → Open…** (Ctrl+O). From a combined project, select **Campaign Maps** in the file chooser sidebar. From a version 1 project the chooser starts there. Choose **gp1** for the first game's 35 numbered campaign missions or **gp2** for the sequel's 30 story and 15 bonus missions. The game folders also expose these same files at `gp1/maps` and `gp2/maps` inside the installation. For example, open `gp1/maps/Mission 1.gped` or `gp2/maps/Story 01 - Back on Patrol.gped`. Each stable filename identifies a campaign slot, even if you change the mission title. The sequel's bonus missions use their retail Database names.

**Save** or **Ctrl+S** on an installed mission publishes it to that slot. Launch the normal game and select the mission through the campaign. If the game is open, relaunch it to pick up the edit. For a campaign mission **File → Save as…** suggests **Campaign Maps/Custom** and switches the editor to that file. Further saves there update only the custom project. **File → Restore retail mission…** reloads the selected original from the configured media after confirmation. Other edited missions and custom files keep their changes. New projects and bundled examples also suggest **Custom**. **Play map** still runs the editor's current work in a private session.

The installed library lives in `$XDG_DATA_HOME/gpolice-recommissioned/Campaign Maps`, normally under `~/.local/share`. Setup links each game's `maps` directory to its persistent library. Mission projects contain editable instructions and refer to the installed game resources. Save compiles those instructions into the archive records or mission package the game loads. The OEM files and the PAL disc supply retail restoration. A failed build leaves the previous installed mission available. If another GPed window saved the same slot, reopen it to use its current contents or use Save As to keep your own edits.

PC training, secret and recorded-demo routes and the sequel's scripted Database movie routes still require their own bindings and playback checks. [Campaign storage and checks](GPED-IMPLEMENTATION.md#four-view-workspace-and-campaign-compatibility).

## Earlier examples for individual games

These version 1 projects remain available for development and historical checks. Open them directly in GPed. New always creates a combined project. The two combined examples above are the ones offered by **File → Custom maps…**.

The four introductory sample missions have one objective you can fly to using forward thrust (W). The PC relay uses a sequel model. The sequel relay uses a first-game model. Meridian is a newly designed city and Orbital Survey uses a Corsair mission kit. [First-game patrol](../examples/gped/relay-gp1.gped) · [Sequel patrol](../examples/gped/relay-gp2.gped) · [Two-dome Meridian](../examples/gped/meridian.gped) · [Orbital survey](../examples/gped/orbital.gped).

### Three earlier operations to fly

Open the project, choose **Check**, then **Play map**. Save a separate copy to revise it. Each file contains the source and portable resource references. Recipients need access to the two game libraries for the mixed scenery.

| Operation | Fly it | What to watch |
| --- | --- | --- |
| [Urban clearance](../examples/gped/urban-clearance.gped), first game, Story 1 | Advance through New Mission, briefing and weapon review. Hold W along the starting heading to reach the approach within 20 seconds. Stay in flight for the tug transmission. For failure, wait at the start. | The approach arms a second objective, cancels the deadline and orders the AI tug to its exit. The PC frontend uses the kit’s debrief presentation after the authored outcome. Flight record. |
| [Gate Watch](../examples/gped/gate-watch.gped), sequel, two urban domes | Watch the inspection camera, then hold W straight through the gate. Wait in the starting dome to miss the 12-second clearance window. | A moving launch, the camera's arrival, two objectives and a real transition into the receiver yard. The failed draft was repaired by repainting the blocked corridor, saving and reopening. Flight and repair. |
| [Parallax exchange](../examples/gped/orbital-formation.gped), sequel, Story 25 | Hold W for the near transmitter. Wait 11 seconds before advancing to take the reserve route. Stay still for 30 seconds to miss both. | A Corsair, scripted courier camera, moved compound and three linked PC relay towers. The reserve route can complete the required objective after the optional objective fails. Three routes. |

## Vandora-style workspace

A fresh profile opens in **Four**, with Plan active. The workspace shows 3D above Side on the left and Plan above Front on the right. **Pair** shows 3D and Plan when either is active, or Side and Front when an elevation is active. The View menu activates a view. Use Single to show it alone. The signal-blue outline marks the active pane. **□** maximises that pane and restores the previous split. Drag a divider to adjust it. Each view keeps its camera while the layout changes. **Home** fits the active elevation or Plan to the district or orbital scene. In Qt 3D it fits the active area except on GPed Legacy, which frames a target. **Frame** centres the eligible selection across retained panes.

The graphite-grey menu bar carries map, mission, view and window commands. The left rail keeps the six original tools and adds Duplicate, Block and Contents. Early UnrealEd informs the grey panels and light elevation grids. The six blue tool symbols are a pointer for Select, a flat brush for Paint, a cube for Scenery, a patrol craft for Actor, a location pin for Waypoint and a bulb for Lamp. G-Police blue marks the active pane, selected tool, layout and Paint preview. Plan keeps its terrain shading and 3D retains G-Police materials and lighting. **Scene** exposes the district, searchable names and stable IDs, and saved placement groups. **Layers** controls visibility and locks. **Properties** follows the selection or current placement tool. It can be pinned beside a wide map and returns to a separate utility window on a compact screen. **F6** hides and restores panels. **Settings** contains interface scale and game libraries. Mission validation, the script editor, the debugger and native play remain available from **Mission**.

| View | Horizontal | Vertical | A marker drag preserves |
| --- | --- | --- | --- |
| Plan | X | Z | Y altitude |
| Front | X | Y altitude | Z depth |
| Side | Z | Y altitude | X depth |

In Plan, nearby labels move to free space around their markers. The primary selection gets priority. Zoom in or select an object in Scene to see a label omitted at low zoom.

In Front and Side, scroll at the pointer to zoom. Middle- or right-drag to pan. Click a marker to select it and drag to translate. Choose the axis in the lower strip for a horizontal-only or altitude-only move. Snapping aligns the primary object's moving coordinates. Every selected object receives the same displacement. Releasing commits one validated edit. Escape during a drag discards its preview. New placements and terrain stamps use Plan or 3D. Each elevation can show all depths or restrict objects to ±8,192, ±32,768 or ±131,072 native units around the selected object's hidden coordinate. With no selection the filter uses the player. For overlapping markers, search **Scene** by ID and use **Frame**. Layer locks also apply to a group containing a locked member.

Front and Side draw the model edges at every zoom, including when **Fit** shows the whole district. The **Terrain** layer covers the current district’s stock buildings, streets, pavement, ceiling and floor levels. Roads viewed edge-on appear as lines at road height. **Scenery** and **Actors** control the separately placed models, including imported shapes and orbital compounds. The grid, markers and labels stay legible over the wireframe. With **All depths** a building behind the selected object can overlap it. Choose **±8,192** beside the pane title to see the part of the street crossing a narrow band around the selection. A mesh crossing either end of the band appears up to the cut, even when its marker is outside. Orbital sectors keep their bounds. The textured 3D view includes materials, lighting and camera-relative sky scenery.

The textured and elevation views share the block placement list and cell centres in [perspective.py](../editor/perspective.py). Coarse, medium and fine stamps come from the edited GRD tables. [elevation.py](../editor/elevation.py) transforms the resource edges into native world coordinates, including block height, heading and compound part offsets. It clips edges along Z for Front and along X for Side. A point or lamp with no mesh keeps its marker. The elevation renderer uses Cairo and the game libraries configured in **Settings**.

Each elevation remembers recent zoom positions and depth bands. Panning back over the same ground, returning to a recent zoom, or editing a briefing can reuse the city wireframe. Painting a cell or changing its level rebuilds the affected district view. The first visit to a new zoom takes longer, especially at high display scales. [Elevation performance check](../verification/gped-elevation-performance.py).

**Try Gate Watch.** Open the example, select **Receiver yard** in Scene and search for `beacon`. Select **Receiver lamp**, choose **Four**, then **Frame**. The mast and lamp share X and Z, so their Plan markers coincide. Both elevations show the lamp 13,000 units above the mast origin. In Front, choose **Move Y** and drag the lamp up. Inspect Y in Properties and Undo. Click Side to check its independent axis setting.

**GTK layout.** Layout, active pane, divider proportions, previous split when maximised, utility-window sizes and the Properties pin preference are saved on a normal close in `$XDG_CONFIG_HOME/gped/workspace.json`, normally `~/.config/gped/workspace.json`. A missing or unreadable file opens Four with Plan active. An existing Single, Pair or Four choice takes precedence. Missing or invalid divider fractions start at one half. Camera positions, selections and depth slices last for the session. View changes keep a saved map clean. [GTK workspace](../editor/workspace.py) · [Orthographic projection and input](../editor/elevation.py) · [Workspace regression check](../verification/gped-workspace.py).

## Editor scale and selection

**GTK display settings.** Choose **Settings → Editor display…**. **Auto** uses the GTK desktop font size and effective text DPI. Overrides of 100%, 125%, 150%, 175% and 200% use a logical 14 px base at 100%. GTK separately supplies the framebuffer scale. A 4K desktop using 2× scaling can use Auto. Choose an override to enlarge or shrink text, previews, buttons, map labels and handles together. **Apply** takes effect in the current session. Open panels, previews and the Paint inspector resize immediately, and Auto follows a later desktop font or DPI change. It writes `{"scale":"125%"}`, for example, to `$XDG_CONFIG_HOME/gped/editor.json`, normally `~/.config/gped/editor.json`. A missing, unreadable or unrecognised scale uses Auto. An unset, empty or relative `XDG_CONFIG_HOME` uses `~/.config`. (Before the 2 December robustness audit, Apply with the Paint inspector open stopped with an error and left the dialog open. Panels created earlier could keep their old size. [Audit](#robustness-audit-2-december-2026).) The game's INI and its render resolution are independent.

The main window and dialogs initially fit the active monitor’s logical work area. Scroll the side panels or a narrow tool strip for additional controls. The plan converts GTK coordinates to world X/Z before snapping. The perspective projects markers into logical coordinates and samples a depth-tested colour ID at the underlying framebuffer pixel when picking a visible surface. Transparent texels and foreground terrain affect that pick. Marker centres let you select points and actors with small meshes. Native X11 embedding works in physical child pixels. Ctrl+Esc returns focus to the viewport. Camera framing and visibility are session controls. A project saves the actual object poses. [Scale and work area](../editor/display_style.py) · [Plan](../editor/canvas.py) · [OpenGL picking](../editor/perspective.py) · [Embedding](../editor/playview.py).

Shift-click a marker to add or remove a member. In the plan, drag a rectangle from empty space to select its unlocked visible markers. Shift-drag adds the enclosed objects. Scene, Properties and all four viewports use the same selection. Use **Move XZ**, **Move X** or **Move Z** to constrain a horizontal drag. Alt-drag in perspective changes altitude except on Modern, where it orbits. Use Move Y in an elevation for that profile. For an exact group transformation, enter signed XYZ offsets in the inspector and choose **Apply offsets**. Undo restores every member in one step.

Select two or more placements and use **Save placement group** to name the set. **Scene → Select placement group** recalls it after reopening. Use **Duplicate selection** for another instance on the same map. To reuse the set elsewhere, select an anchor on the receiving map, then **Map → Import placement group…**, open the donor project and choose its set. The first member is placed at the anchor, or at the player start if nothing is selected. All offsets and headings are retained relative to the new anchor. Scenery carries its donor resource ID. Import actors into the same game and kit, and city lamps into an urban kit. Import creates fresh scene IDs and its own group, and automatically deploys imported custom-mode actors. Design their event references in the receiving script. Out-of-bounds scenery or an incompatible member rejects the whole import. Player starts, gates and orbital compounds belong to the kit topology.

## Diagnosing an objective

For Qt use [Edit, check and fly](#edit-check-and-fly). The following steps describe GTK. Select a placement and choose **Find script uses**. In a custom script, use the category and identifier selectors, **Find uses**, and **Go to line** to inspect declarations and typed references, including events referenced before their declaration. **Apply and show in scene** frames a selected spatial reference. The original inspector accepts `uses:event1` to find the exact reference across original records and staged edits. Select a reference slot to replace it or frame its placed object. A source validation error selects the offending line.

Choose **Mission debugger…** during a test or after returning. Select an event and read its armed/fired status, objective states and available counters. **Edit selected event** returns to the matching custom source line or original event record. For Gate Watch, a timeout with the second objective failed and the crossing event unfired points to the condition or the flight path. Check the receiving dome, gate and intervening terrain, then replay. PAL supplies a short list of recent firings, flags, registered counts and two mission variable record numbers. PC reports stable live event slots, objective masks, both 32-bit flag banks and the remaining values of registered Count records. After a Count fires the PC unlinks the record. The debugger preserves its last valid mission sample through debrief. Measured PC debugger. Latches can clear on reactivation. Polling can miss short intermediate transitions. A sampled event firing alone does not measure every action’s visual effect. [Source navigation](../editor/script_tools.py) · [Debugger](../editor/play_debug.py).

After a validated edit, GPed atomically saves a recovery project under `$XDG_STATE_HOME/gped/recovery/window-*/unsaved.gped`, normally beneath `~/.local/state`. An unset, empty or relative `XDG_STATE_HOME` uses `~/.local/state`. Recovery copies and playtest snapshots are readable only by their owner (mode 0600). Open windows hold separate locks. After an interruption, start GPed and choose **Recover…**. Pick the title and time, then **Save as** to choose its destination. Normal saves and intentional closes clear the recovery copy. A clean return by Undo clears it too. Unapplied text inside a modal dialog has not entered the project history. A failed recovery write leaves the editing session available and reports the error. [Storage and locking](../editor/recovery.py).

## Installation, libraries and configuration

The launcher uses the system `/usr/bin/python3`. For Qt use the [Qt dependencies](#starting-the-development-editor). The GTK interface needs PyGObject, GTK 3, Pycairo and the GObject Cairo bridge, NumPy, libGL and a working OpenGL 3.2 context for perspective. Integrated play uses python-xlib. Wayland play also requires Xvfb. The compiler tries a Linux file clone when supported and otherwise copies the file. On Debian/Ubuntu the Python packages include `python3-gi`, `python3-gi-cairo`, `python3-cairo`, `python3-numpy`, `python3-xlib` and `gir1.2-gtk-3.0`. Use the existing native projects' installation guides for the players. Each UI and compiler module ships in this checkout. [Sequel player](../README.md).

Use **Settings → Game libraries…** in a source checkout or run `./GPed --libraries`. Set both game folders or files and reopen the application. Blank entries use the defaults. Locations are saved in `$XDG_CONFIG_HOME/gped/libraries.json`. The packaged launchers select the current installation. If an installed game is missing, rerun setup with both discs.

| Input | Environment override | Default |
| --- | --- | --- |
| PC port checkout | `GPED_GP1_ROOT` | Sibling `gp1` folder |
| PC media directory | `GPED_GP1_DATA` | `local/oem-disc` under the selected port. A checkout without that folder falls back to the older `local/oem-v1.19.2-game-data` *(since 18 December 2026; before then a checkout used the older folder first)* |
| PC game player and snapshot | under the port | `build/gpolice-native` and `local/original-v2.gpn` |
| Sequel disc | `WOJ_CUE` | English European CUE under the library configured in [pal_disc.py](../pal_disc.py) |
| Sequel player | `WOJ_NATIVE_BINARY` | `build/woj-native-mission` under this checkout |

An environment override takes precedence over the saved location, then the default. PC media needs RES.RDI, RES.RDA, RES.RDT, DISK1.RDT and DISK2.RDT and the installed game's accompanying data for play. A sequel CUE must resolve its BIN. Supported identities are in the verification record. Other pressings, languages and console releases of the first game have no compatibility qualification here.

### Applications menu

For a source build run `python3 tools/install-app-shortcut.py --app gped` from `gp2/`. Open **Games → GPed**. If you move the checkout, repeat the command. Without optional icon artwork the entry uses the desktop games icon. For an installation managed by setup, enable the editor with both games present and use `gpolice-editor`.

<a id="shared-folder"></a>

**17 December 2026 · The shared folder.** The sequel's player and GPed's preview library, `libgped-preview.so`, now compile code that both games share from the top-level `shared/` folder of the checkout: the SMAA shader, the OpenGL version tiers and the settings layout among them ([what is there](../../shared/README.md)). Nothing changes in GPed itself: the same controls, settings, libraries and defaults. A source checkout needs `shared/` beside `gp1/` and `gp2/` to build. For example, `./build.sh --native` in `gp2/` builds the player and the preview library together. Installed packages carry the folder and setup copies it with the games.

- **Troubleshooting.** If CMake stops with `include could not find requested file: .../gp2/../shared/shared.cmake`, or a compiler error names a missing `../../../shared/...` header, the checkout or copy is missing `shared/`. Copy the whole project, not only `gp2/`, or restore the folder with `git checkout -- shared`, then build again. An installed GPed is not affected: it uses the player and preview library already built, and `./GPed --check-install` checks them as before.
- **Limitation.** The preview library and the player still have to come from the same build, as before.

## Creating and editing a map

**New** creates an independent city or orbital map. See [First flight](#first-flight) for sizes, a complete first mission and controls.

Choose a dome in **Scene**. Search by stable ID or display name. Double-click a list entry or use **Frame selection** to frame its position. Actors appear in play when the script deploys them. Placing a new actor adds an `Appear` instruction to Startup. Move that line to an event to delay deployment.

Use the layer visibility checkboxes for terrain, actors, waypoints, scenery, lamps, gates and links. Lock an object layer to keep its contents out of drag picking and editing. Links trace referenced pairs in custom script statements. The grid and name labels can be switched independently. Snap steps are Free, 512, 2,048, 8,192, 16,384 and 131,072 native units. The visible plan grid coarsens as you zoom out.

| Task | Control |
| --- | --- |
| Pan, zoom and fit plan | Middle or right drag, mouse wheel at pointer, Home |
| Place an object | Select its tool and click in plan, or aim the 3D camera at its placement altitude and click |
| Move a placed object | Drag its plan marker, or select it in perspective and Ctrl+drag to move in its horizontal plane |
| Change altitude | Inspector, or Alt+drag in perspective |
| Move the preview camera | WASD or arrows, Q down, E up, Shift boosts, vertical scroll dollies. Modern needs right held or keyboard flight latched |
| Look around or pick in 3D | Right-drag to look. Click a visible editable mesh or marker. See [Qt profile differences](#m2) |
| Switch views | In Qt use the View menu, layout buttons or Ctrl+Tab. Click a pane title to activate it. The earlier GTK workspace also has a lower view selector and Tab |
| Duplicate, delete, undo, redo | Ctrl+D, Delete, Ctrl+Z, Ctrl+Shift+Z. The earlier GTK workspace also accepts Ctrl+Y. |
| File operations | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S |
| Test and return | F5, then Ctrl+Esc in an embedded test |

The inspector uses native X, altitude Y, Z and heading in degrees. Apply commits the displayed values as one edit. A project stores heading as a 16-bit turn, where 16,384 is 90°. Actor and scenery stamps retain their original model orientation. **Duplicate** copies an editable instance with an offset. **Delete** removes project additions. Undo retains up to 80 project revisions in memory. Saving records the current revision to disk.

## Terrain, districts and orbital scenery

Urban placement uses the original GRD hierarchy. A city block is 131,072 units on each side. Its 4 × 4 sub-blocks each span 32,768 units. Each sub-block contains four 16,384-unit pavement cells. The layer inspector's **Paint** scale selects the level to stamp. Browse the block thumbnails, then set a quarter turn or height. Heights for blocks and sub-blocks are signed steps of 2,048 units. Pavement uses the sub-block floor height. The fine brush's upper-road code, quarter turn and nonnegative rise control its overhead route.

A whole-block stamp replaces its local detail edits. A sub-block stamp replaces the four local pavement overrides below it. Changing one occurrence produces a private tile variant, so another occurrence of the same original block keeps its own layout. The compiler rebuilds native road data and ground collision from those records. The original tile catalogue and the one-byte native template limits apply. Candidate upper-road codes are format values. Use codes authored for the selected kit and check the route in flight.

**Domes and gates** adds a district of 3–32 columns and rows, with an initial terrain block and a ceiling of 8,192–500,000 units. Choose a wall on the current dome. GPed aligns the new district across that wall, edge to edge on combined maps. The older PC fixtures use a one-block passage. The games carry world position through a gate. Both ends share the same tangent coordinate. Projects support 1–32 authored domes and 2,048 total authored coarse cells. Select a source dome, distinct destination, wall and gate altitude to add paired entrance and exit records in both directions. Select a gate in the plan to adjust its endpoints, quarter-turn heading, width code and dome index. Some original layouts have unequal inbound and outbound lists. To author a new connected network in those cases, start with a cleared city. Sequel urban **Mission settings** also exposes per-dome sky RGB.

The **Lamp** tool adds a native block point light. Set its position, altitude, radius (1–65,535) and RGB555 colour (0–32,767, red in the high five bits). The GRD format quantizes the local position to steps of 128 units and permits a limited signed height relative to the coarse cell. The editor previews local lamp falloff. Use **Flight fog range** to inspect city visibility and F5 to see scripted lights and effects in flight.

Orbital maps use GP3DSP sectors. New sectors start empty. Compounds in original fixtures are selectable in the scene and carry a position, yaw, pitch and roll. Use **Frame selection** to inspect a distant compound. **Scenery** adds an instance from either library to a containing sector. The builder emits the compound table, transformed pieces, sky sidecar and orbital collision. Choose **Orbital sectors…** to add or remove sectors, resize them or [choose a background and star kit](#sky-controls). [Sector fields, ownership and verification](GPED-QUALIFICATION.md#orbital-sectors). An orbital map does not have urban roads, lamps or gates.

## Asset exchange and sharing

**Can I bring my own artwork or audio?** The current browsers use the installed games. **Transfer material…** takes a texture from those libraries. Copying a PNG, mesh or recording beside a map won’t add it. Importing your own artwork, models and audio is future work. For now, [save a loose map](#saving-and-finding-your-maps) and share the `.gped` file.

**Scenery → Browse scenery** opens both libraries in the [grouped browser](#browse-scenery-and-actors). Filter by **GP1** or **GP2**, search by name, number or source path, then use **Previous** and **Next** to page through results. Try `gp1/story/1/7936` for the relay. Inspect its preview, choose **Use selection** and click in either viewport. **Replace model** changes an existing prop. **Transfer material…** selects a destination slot, then a replacement texture from either library. Every use of the slot sees that replacement.

The portable reference is `game/category/mission/resource`, for example `gp1/story/1/7936`. Resource numbers alone are ambiguous. The compiler resolves the referenced model, texture descriptors, bitmap pixels and palettes locally. Transferred geometry uses the destination's native mesh layout, with new resource slots chosen from the appropriate namespace. The first game's resource-name catalogue reserves descriptor slots. GPed allocates concrete unbound names of the required type. The sequel allocates free numeric IDs. Large meshes split at polygon boundaries. Converted PC models have fitted box collision in the sequel. Transferred animated model materials retain their ATX sequence, frame dependencies and native timing. The perspective viewport advances the material on the target clock. The [3D model viewer](#inspect-a-model-in-3d) displays the first material frame. Converted meshes use one detail level. Some PC flat colours use a neutral fallback. Compact sequel pavement belongs to the terrain brush.

The chooser runs the target linker before placement and shows the source and destination references, dependency counts, animation frame count and period, plus actor or skin use where available. A link failure identifies the resource and relevant Game libraries setting. The animated tower was checked against a frozen reference at 20 PAL fields. The PC player advanced a transferred PAL sequence through all 22 frame entries. A private exterior-view fixture also displayed the full converted donor mesh and its animated band. Its render dispatch requires the animated-material bit on those faces. The stationary range camera did not view all donor faces. Transfer evidence.

**Actor → Browse actors** lists native templates and candidate aircraft from both games. Select a row to check the body and joints against a controller. An incompatible entry displays the reason and disables **Use selection**. A compatible donor supplies the articulated model. The local controller supplies movement, AI, effects and sound. A building or static model never acquires AI merely by being placed as scenery. [Actor compatibility and earlier tests](GPED-QUALIFICATION.md#actors-from-the-other-game).

Share the saved `.gped` file alone. It contains placement data, resource references and script source. Each recipient needs the supported PC and PAL installations. They can open it in GPed with Ctrl+O and play with F5. Keep compiled directories under `.local` because they contain privately resolved media.

## Mission scripting

In custom mode, **Mission script** opens the source editor. Choose a command to see its operand hints. **Insert ID** (GTK **Insert reference**) inserts a scene ID at the cursor. **Apply script** validates the whole program and commits it as one undoable edit. In Qt, **Set navigation target…** in Properties previews a destination change or a new `Move`. Review the diff and choose **Apply link**.

```text
objective 1 "Reach the survey marker."
message cleared "Dispatch has cleared your patrol."
Startup
  ObjectiveAvailable 1
  Communicate cleared
  Move player survey
  ActivateEvent arrival

when arrival Proximity player survey 9000 12000 9000
  Objective Done 1
  MissionAcomplished
```

**What comes from the original games.** Both shipped programs contain tables pairing command names with operand-format IDs. The PC snapshot has 25 conditions and 41 actions. The sequel has 41 conditions and 64 actions. Every PC slot agrees with the corresponding PAL name and format. `MissionAcomplished` is the retail spelling. GPed writes the game's compiled event records and resolves references to native offsets. The original event viewer shows all recovered names and their decimal opcode in brackets. Its editable rows and the custom command picker use known operand layouts. A name in a retail table alone does not establish its complete runtime behavior. [Opcode catalogue](../editor/opcodes.py) · Binary-table regression.

Gavin Whitlock credits his work on the sequel's mission editor and compiled mission scripting. The binary tables establish the vocabulary and formats. Psygnosis's editor source grammar, punctuation and original project files have not been verified. The `when NAME` wrapper, named declarations, quotes and comments below are GPed authoring syntax. A stock compiled mission can be opened directly through **New → Edit original mission**. [Developer’s credits](https://zerply.com/gavin-whitlock/converse).

**Writing events.** Use one `Startup` section. Write `when NAME CONDITION operands` for each additional event, followed by its actions in order. Enable it with `ActivateEvent NAME`. The compiler supplies the player's initial deployment and vehicle handoff. One action occupies one line. Indentation is optional. A `#` starts a comment outside quotes. Commands accept mixed case. IDs retain their case. A GPed project can mix old shorthand and retail spellings. In action position the earlier lowercase `identify` means `MakeScanned`. In condition position `Identify` tests whether an object has been identified.

**Declarations.** Write `objective O "text"` or `message ID "text"` with 1–240 printable Latin-1 characters. Objective IDs are 1–32. The PC native objective report has 60-byte rows including the terminator. GPed fits objective labels within that byte limit and a 530-logical-pixel line budget, using the advances of the original PC briefing face. Labels that exceed either limit end with three dots. Both script and original-event edits keep the full label in the `.gped` file. PAL objective labels and radio retain the full authored text. Named identifiers begin with a letter and allow up to 47 further letters, digits, underscores or hyphens. Named events, objectives and messages may be forward referenced. Declare actor groups before use, e.g. `group convoy transport1 transport2`. Members must be distinct actor or player IDs. In the sequel, declare an initially empty runtime team with `team support`, then use `AddObjectToTeam support actor` and `RemoveObjectFromTeam support actor`. Declared groups have fixed membership. The picker also lists original non-spatial groups and teams as `@groupN` and `@teamN` for that kit. PC groups hold at most five members. The PAL format stores an explicit count. GPed allows up to 512 total events including the three startup records, 256 messages and 255 actions per event. Errors identify the source line for unresolved references and invalid operands.

In the tables, **E** is an object or actor group, **T** an event, **M** a message, **O** an objective, **F** a flag (0–63), and **B** a group selector (0 for any member, 1 for all). Distances and times are nonnegative. GPed bounds general numeric operands at 8,000,000 in magnitude.

| Condition | Operands | Earlier shorthand |
| --- | --- | --- |
| `Startup` | Opens the startup section | `start` |
| `TimeRelative` | Seconds, optional second native word (defaults to 0) | `after` |
| `Proximity`, `NotProximity` | E, E, X/Y/Z half-extents in game units | `within`, `outside` |
| `Collided` | E, E | `contact` |
| `Identify`, `Destroyed`, `Exists`, `NotExists` | E, B | `scanned`, `destroyed`, `alive`, `gone` |
| `CheckFlagSet`, `CheckFlagNotSet` | F | `flag-set`, `flag-clear` |
| `IsInDome`, `IsNotInDome` | E, zero-based dome index, B | `inside-dome`, `outside-dome` |
| `And`, `Or` | One to three event IDs. Omitted slots and `-` encode a null reference. At least one named event is required. | |
| `Count` | Watched event or `-`, initial nonnegative count | |
| `TimeActivated` | Flag, continuous duration in seconds | |
| `Seen`, `NotSeen` | Two deployed actors or groups | |
| Sequel `ShieldGreater`, `ShieldLessThan` | E, hull threshold, B | `hull-above`, `hull-below` |
| Sequel `Easy`, `Normal`, `Hard` | No operands | `easy`, `normal`, `hard` |

| Action | Operands | Earlier shorthand |
| --- | --- | --- |
| `ActivateEvent`, `DeactivateEvent` | T | `arm`, `cancel` |
| `Attack`, `Patrol`, `Move`, `OffRoad` | E acting, E target | `attack`, `escort`, `navigate`, `drive` |
| `Appear`, `Disappear`, `Stop` | E | `deploy`, `remove`, `hold` |
| `Communicate` | M | `radio` |
| `ObjectiveAvailable`, `Objective Done`, `Objective Fail` | O | `show`, `complete`, `fail` |
| `MissionAcomplished`, `OpenAll`, `CloseAll` | No operands | `win`, `open-all`, `close-all` |
| `SetFlag`, `UnSetFlag` | F | `set`, `clear` |
| `OpenGate`, `CloseGate` | Source and destination dome indices | `open-gate`, `close-gate` |
| `SetShield` | E, maximum hull | `limit-hull` |
| `SetMood` | Native mood 0–14 | `mood` |
| `IncrementCount`, `DecrementCount`, `SetCount` | T naming a Count event. SetCount takes a second operand, the new nonnegative count. | |
| `MoveAppear`, `DeactivateAll`, `MakeScanned` | E and target E, no operands, or one E respectively | `deploy-at`, `clear-events`, `identify` |
| Sequel `TeamDefend`, `EppAttack` | E acting, E target | `team-defend`, `team-attack` |
| Sequel `GroundTeamAssign` | E | `ground-team` |
| Sequel `AddObjectToTeam`, `RemoveObjectFromTeam` | E team, E affected | `join-team`, `leave-team` |
| Sequel `DollyFromToVel`, `MissionCamera` | E source, E target, speed or view mode (0–10) respectively | `camera-move`, `camera-view` |
| Sequel `SetAmbient`, `SetSun` | Red, green, blue (0–255), fade duration in seconds | `ambient-light`, `directional-light` |

The [command matrix](GPED-COMMANDS.md) includes retail spellings, aliases and original behavior. For combined maps use the [custom rules](#objectives-timers-and-sight) above. The reference picker reads declarations from the current buffer. The reserved references are `@var1`, `@var2`, `@first` and `@second`. Use the actor or group ID shown in the scene for ordinary references.

`ReArm` takes 17 signed inventory bytes on PC and 15 on PAL. Source values must be –128 through 127. GPed aligns the next record and only patches the actual slots in a stock command. PAL offset actions expose signed X, Y and Z in game units. Where the handler ignores a final word, custom source may omit it to write zero. The stock inspector retains that word. The yaw word in `MoveAppearOffsetRot` uses its low 16 bits for one full turn. Consult the matrix before designing around a rare command.

**Combining conditions.** For a patrol that finishes after a timer and an arrival, activate all three events from `Startup`. Define the first two with `when clearance TimeRelative 1` and `when arrival Proximity player survey 9000 12000 9000`. Define the third with `when finish And clearance arrival`, then put `Objective Done 1` and `MissionAcomplished` under it. `Or` accepts any listed event. An armed `Count` counts down when its watched event fires, or through `DecrementCount`. A zero transition fires its actions. A null watched event lets a script drive the counter entirely through actions. [Compiler and validation](../editor/mission.py).

**Version 1 project compatibility.** Existing valid aliases and native names use the same encoder. An old PC script containing `hull-above` or `hull-below` now gets a target error during validation. These had been accepted by GPed before the PC opcode table was checked. Those tests exist in the sequel. To keep a PC map, change the condition to one available in the PC picker, such as `Destroyed` if that matches the mission's objective.

### Editing an original program in a version 1 fixture

For a version 1 project set to **Original mission events**, open **Mission script** and search by event ID, command, radio line or objective. Select the row, edit its typed values and choose **Set selected value** or press Enter. **Apply changes** commits the staged edit list. Object/event/message operands use stable IDs such as `player`, `obj7`, `event3` and `message0`. Objective numbers start at one. English message and objective strings are editable. The original opcode, script placement chain, class data and relocations are preserved. Rows with no operands, special native references or an unsupported signature retain their original data. A fresh custom script can be selected in **Mission settings**. Original-mode changes are retained in the project if you later return to that mode.

## File format and compilation

Combined maps use version 2 UTF-8 JSON or version 3 for [modular City](#modular-construction) projects. The size limit is 8 MiB. The [technical guide](GPED-IMPLEMENTATION.md) describes every top-level field, the compiled files and player rules. Earlier projects use a separate version 1 reader. Their source fields and original mission behavior apply only to those fixtures.

Coarse cell keys are `dome/index` in row-major order from the north. Each value is `[block, quarterTurn, heightSteps]`. Detail keys inside a cell use `m/subblock` with the same triple or `f/subblock/pavement` with `[fine, quarterTurn, upperHeight, upperCode, upperTurn]`. Lamp RGB555 is packed as `(red << 10) | (green << 5) | blue` using components 0–31. Portal pairs contain entrance and exit records with XYZ, width code, dome byte and quarter-turn heading. Let the paired-gate UI generate game-specific dome-byte conventions. The [Meridian project](../examples/gped/meridian.gped) is a working schema example.

| Owner | Responsibility |
| --- | --- |
| [GPed](../GPed), [libraries.py](../editor/libraries.py) | CLI, project startup, library lookup and preferences |
| [project.py](../editor/project.py), [media.py](../editor/media.py) | Schema validation, atomic save/load, RDI/RDA library, PAL media and mission-scoped asset identity |
| [assets.py](../editor/assets.py) | Model readers, texture dependencies, typed slot allocation and bidirectional static mesh conversion |
| [terrain.py](../editor/terrain.py), [districts.py](../editor/districts.py), [orbital.py](../editor/orbital.py) | Transform hierarchies, cell-local variants, lamp packing, dome bounds, gate pairs and orbital compound writing |
| [mission.py](../editor/mission.py), [stock_events.py](../editor/stock_events.py) | Custom source, original typed operand/text edits, native MOB and MOT data |
| [window.py](../editor/window.py), [widgets.py](../editor/widgets.py) | Editor commands, inspector, modal tools, project history and child lifecycle |
| [canvas.py](../editor/canvas.py), [perspective.py](../editor/perspective.py) | Plan projection, district tiles, OpenGL geometry/material preview, selection and placement |
| [build.py](../editor/build.py), [playview.py](../editor/playview.py) | Private compilation, native launch parameters and X11 embedding |

**Check** resolves references, validates required objectives and links the geometry and mission in memory. **Play map** uses a temporary snapshot of the applied edits. It builds the world, collision, vehicle data and mission in a private directory, then launches the combined player. For a reusable local inspection build, run these commands from `gp2`.

```sh
./GPed --check examples/gped/relay-shift.gped
./GPed --build .local/relay-test examples/gped/relay-shift.gped
```

Choose a new or empty build destination. Compilation happens in a sibling temporary directory, followed by a same-filesystem rename. A failed compiler leaves the selected destination available for retry. Saving a project writes, flushes and replaces a temporary file beside the destination. A replaced project keeps its existing permissions. A new project gets the ordinary permissions allowed by your umask, normally 0644, so you can share it. Projects are always read and written as UTF-8, even under a C/POSIX locale. Player INIs, HOME, XDG configuration, caches and saves are isolated in the playtest directory. GPed passes the explicit private INI to the selected native player. Clean stops remove the play session. A failed runtime preserves its log at `.local/gped/error-play-*.log`. An abrupt host termination can leave a stale directory under `.local/gped/sessions/`. After the corresponding GPed and game process exit, that directory can be discarded. The shared sequel import cache is under `.local/native-mission/`.

## Diagnosis and evidence

| Symptom | Check or recovery |
| --- | --- |
| Media or native executable missing | Set the matching library location, verify the pressing and restart. Inspect the process's environment overrides. A referenced asset needs the source kit as well as the target kit. |
| 3D view reports a GL error | Check the Qt OpenGL Widgets or GTK GLArea installation and an OpenGL 3.2 context. Plan, Front and Side remain available. |
| Scenery will not link | Check the game/category/mission combination, use the terrain brush for compact pavement, and read the specific model/material diagnostic. Destination types and free slots are limited. |
| Script refuses an edit | Use the reported line, object ID, operand count and target game. Remove references or change the script before deleting a referenced point or actor. |
| Game starts in its own window | Select **Settings → Graphics… → Display → Embedded**. On X11 check python-xlib. On Wayland the status line names a missing Xvfb or python-xlib. Install it for integrated play, or keep testing in the separate window and use **Stop test**. Use **Stop and edit** to release a child before relaunching. |
| A runtime differs from the 3D preview | Check the map in the native player. Compare fog range, camera origin, scripted lighting, animation phase and the HUD. See the [three operation comparisons](GPED-QUALIFICATION.md#comparing-perspective-with-the-player). |
| A playtest fails or the map reaches a native table limit | Read the status or retained log, reduce distinct tile variants or incompatible resources, choose another kit, then rebuild. |

The regression tools check all 80 kits for byte-identical original script round trips. They also link materials in both directions and exercise original operand/text changes. Native flight checks cover two reciprocal relay missions, a newly constructed urban mission and an orbital edit as detailed in the dated record. The UI harness checks placement, history, disk round trip, perspective, native-window ownership, flight, stop and restart. A successful reference lookup is different evidence from a flown objective. Results and remaining gaps are recorded in the development log and [handoff](HANDOFF.md).

### Robustness audit, 2 December 2026

An independent review of the editor found and fixed these defects. verification/gped-robustness.py checks each fix on a private display.

| Defect before the audit | Behaviour now |
| --- | --- |
| **Editor display… → Apply** raised `UnboundLocalError`, or `TypeError` for Auto. The dialog stayed open whenever a size-requested widget such as the Paint preview was alive. A live font or DPI change failed the same way. A weak registry also lost most logical sizes, so earlier panels kept their old size. | Every live widget keeps its logical size request, and Apply rescales all open windows. The dialog closes. Errors are reported in a message instead of stopping the handler. |
| **Save** changed a shared project to owner-only (0600), the temporary file's mode. | Existing permissions are kept. New files follow the umask. Recovery copies and playtest snapshots stay 0600. |
| Projects, `libraries.json` and `editor.json` used the locale encoding. Under `LANG=C`, a map titled `Café` failed with `UnicodeDecodeError`. The sequel's compiled `mission.txt` title was written the same way. | All of these files are UTF-8. |
| An empty `XDG_CONFIG_HOME` or `XDG_STATE_HOME` put settings and recovery files under the current directory. | Unset, empty or relative values use the XDG defaults. |
| In 3D view, releasing W/A/S/D/Q/E while holding Ctrl was ignored, so the camera kept flying until focus changed. | A release always stops the movement. |
| Smooth (touchpad) and horizontal scroll moved the 3D camera backward. Horizontal scroll zoomed the plan. | Smooth scroll follows its direction. Horizontal scroll does nothing in either view. |
| A key without a keysym name (keyval 0) raised an error in both key handlers when Ctrl was held. | Such keys are ignored. |
| A playtest failing between the play view starting and the worker launching left the session directory, log and X connection open. A worker exiting between poll and stop raised `ProcessLookupError`. | Failed launches release the play view, log and session. Stop tolerates a process that has already gone. |
| A missing first-game settings template produced a bare `KeyError: 'Display'` from the playtest worker. | The error names the template and the Game libraries setting to check. |

Review that found no defect: project validation rejected 16 malformed project variants with `ValueError`. These included wrong collection types, bad cell and detail records, bad gate tuples and non-list group members. The command matrix output was byte-identical before and after the changes. Linting reported no undefined names. Known limitation, not changed: co-located plan labels overlap (for example the Relay patrol player start and relay tower).

### Review of the sector, actor and Wayland changes, 2 December 2026

A second review covered the orbital sector, cross-game actor, perspective and Wayland play changes recorded in the [qualification guide](GPED-QUALIFICATION.md). It fixed these defects. Dated record.

| Defect before the review | Behaviour now |
| --- | --- |
| **Browse actors** listed every actor twice when a kit change clamped the kit number, for example from Other game kit 33 back to the target kit. | The list is rebuilt once per change. |
| On Wayland, F5 replaced the editor with a black play page during the whole build. Build progress and its errors were hidden until the game appeared. | The editor stays visible with its status line until the game window exists, as on X11. The play page then names the map. |
| On Wayland, keys were forwarded by their character. A key whose character did not exist on a US keyboard, such as any key on a Cyrillic layout, did not reach the game. On other layouts the game received the character's US position. | Keys are forwarded by physical position. WASD keeps its place on every layout, and each release matches its press. |
| On Wayland without Xvfb or python-xlib, Play stopped with an error and no playtest was possible. | The game opens in its own window and the status line names the missing component. |
| The status line showed a playtest's progress only if it was in the last 6,000 bytes of the play log at a poll. The first-game player logs its whole configuration at startup. If that came first, the instruction to choose the mission with L for Level Select never appeared. This predates the sector and actor work. | Every new log line is checked, so each progress message appears once, including a line written across two polls. |
| A damaged material clock, an orbital detail chain error, an unavailable donor actor library or an unavailable sector sky kit permanently disabled 3D view for the session. | The affected item is drawn without animation or detail, or skipped. The rest of the scene still draws. |

## Wreck and sight triggers in the retail vocabulary

The following observations describe the original games as tested on 2 December 2026. Combined maps use the separate [sight and timer rules](#objectives-timers-and-sight).

A private PAL Story 1 flight armed `Wrecked obj5 0`, `Seen player obj5` and `NotSeen player obj5`. The same deployed aircraft passed a near-position check, teleported past the far threshold, entered its crash state and was removed. All three watched objectives stayed available through mission success. The PC OEM flight also left `Wrecked` armed after its subject's `Destroyed` and `NotExists` events fired. Earlier PC sight tests did produce positive `Seen` and `NotSeen` firings.

The original PAL game was also run under Beetle PSX from a private Story 14 checkpoint. Across three 320-field trials, the proximity control fired in every trial. Exploding the same deployed aircraft fired its original `Destroyed` watcher. The two `Wrecked` watchers (raw auxiliary 0 and 1) and all four self/target sight watchers stayed armed. The PC activated `Wrecked` watchers also stayed armed during its tested crash and destruction. These tests establish a practical limitation for a designer using these releases. Original PAL flight evidence · Retail dispatcher audit · PC destruction and crash evidence.

For an objective about destruction, use `Destroyed` on PC. In the sequel, `NotIsInGame` detected the tested aircraft's transition out of play, and `NotExists` detected its absence. For a range-based sequel encounter, use `Proximity` and `NotProximity`. Geometry and occlusion can make a sight test differ from a range test. The original spellings and stored operands remain available for opening and editing stock-format projects. PAL flight and inputs.

**Additional actor classes, 2 December.** On PC a class-4 road pair separated removal and destruction from a still-armed wreck watcher (objective mask 0x23). The original PAL Story 14 placed turret entered crash flags 6 and its explosion fired Destroyed. In three 320-field trials the self/target sight watchers and both wreck watchers stayed armed. The retail activation/poll tables and identified destruction senders explain these results for the tested paths. A new sender or game state would need an independent flight control. [New evidence and command table](GPED-COMMANDS.md#class-and-state-in-flight).

## Qualification and remaining designer tasks

The table below records version 1 testing from 2 December 2026. For combined maps use the [current implementation and acceptance record](GPED-IMPLEMENTATION.md#verification).

The command inventory covers 66 PC and 105 PAL entries. All 23,971 instructions found in the 80 campaign kits decoded. The test edited one field of 54 distinct PC and 68 distinct PAL opcodes present with editable operands. The matrix names a fixture when an event was observed in a native player. Command-by-command ledgers also distinguish an observed display or state change from reaching a dispatcher, an inactive retail entry, or an unresolved effect. [Command matrix and evidence](GPED-COMMANDS.md).

| Designer task | Current qualification |
| --- | --- |
| Add, move or resize an orbital sector and choose its sky | Both edited layouts reached their objectives with a moved compound and three new towers in the added sector. [Sector authoring](GPED-QUALIFICATION.md#orbital-sectors). |
| Transfer a working enemy | Compatible class-1 fighters moved, animated, attacked and were destroyed in each game. The chooser explains class and rig refusals. [Actors](GPED-QUALIFICATION.md#actors-from-the-other-game). |
| Trigger a scene from wrecking or sight | Documented negative for the tested PC road/aircraft and PAL aircraft/turret wreck paths, and the PAL sight paths. PC sight is qualified. [Delivery results](#wreck-and-sight-triggers-in-the-retail-vocabulary). |
| Choreograph a dock or class-specific order | The Raptor fixture measures entry, two flashes, hold, saved view, release and the exact-position registry. Retail scanout, native rendering and other vehicle overlays have separate limits. The operand hints list measured live and dormant effects. [Command measurements](GPED-COMMANDS.md#class-and-state-in-flight). |
| Judge appearance before launch | Local lights, ATX clocks, orbital detail, city haze and sector skies are available with software GL. The three captures show differences in viewpoint, lighting and composition. [Preview comparisons](GPED-QUALIFICATION.md#comparing-perspective-with-the-player). |
| Return from an integrated Linux playtest | Both games passed on native GTK Wayland under nested Muffin and on private X11. One connected display prevented a physical handoff or an in-motion fractional transformation. [Display verification](GPED-QUALIFICATION.md#returning-from-a-wayland-playtest). |
| Publish a voiced campaign or master a disc | Campaign progression, donor speech and disc mastering require separate workflows. |

**Earlier assessment on 2 December, before these flights.** The table below records the limits at that time.

| Designer task | Earlier boundary |
| --- | --- |
| Trigger a scene from wrecking or line of sight | Positive `Wrecked` firing remains unverified in both games. PC sight needs two live actors. PAL `Seen` and `NotSeen` remained armed in the retail activation/poll probes. |
| Choreograph a retail-identical dock or class-specific attack | Native tests demonstrate docking pose, hull and inventory grants. Camera fade, hold and release phases and the registry callback remain unqualified. The effects of some special, road and attack actions depend on craft class and initial state. Retained auxiliary fields with unresolved meaning are identified in the ledgers. |
| Transfer an articulated enemy as a functioning unit | The chooser verifies static geometry and material dependencies in both directions. Actor classes, skeletons, skin controllers, weapon behavior and sound banks are target-kit dependencies. Use a target actor for movement and behavior. The model viewer keeps the first material frame while you orbit. Asset measurements. |
| Author a bespoke voiced campaign and publish a disc | The demonstrations are reference-only native missions. Campaign progression, debrief presentation, donor speech, original-tool source projects, mastering a retail disc and importing new voice recordings have separate formats or workflows. |
| Qualify a mixed physical desktop or legacy GPU | Five simulated X11 configurations cover laptop through 4K, GTK 1×/2× and fractional editor scaling. A live font-DPI notification was exercised on a private display. (2 December audit: that run had no size-requested widget still alive. The robustness check now repeats the live change with the Paint inspector open.) A physical monitor handoff, a live fractional compositor transformation, native Wayland embedding and Windows desktop integration remain unmeasured. |

On PC Story 29 and PAL Story 11, the previous compiler failed on a terrain catalogue containing 256 entries. Both now build. In one matched PAL Story 21 run with software rendering, compile took 122 ms (previously 2,742 ms), Play to embed 1.47 s (3.96 s) and Restart to embed 1.86 s (6.06 s). Selection and 3D navigation did not get faster in that run. Full geometry export still applies after a placement or terrain edit. Exact inputs, build identities and timings are retained in the development record.

## Editor design references

The supplied Vandora build devotes its centre to four viewports. Its menu and command strips sit above the map, tools occupy a narrow rail, and a border identifies the pane receiving input. The GPed implementation uses that arrangement for 3D, Plan and two native-coordinate elevations. The six labelled tools cover GPed placement and terrain authoring. Scene, Layers and Properties can be opened when a task needs them. The native mission script, validation and playtest actions remain within reach. Unreal brush construction, BSP rebuilds and package management have no counterpart in GPed's mission data.

The original fixed columns left 843 × 593 pixels for Plan in a 1,366 × 768 window and 501 × 525 at 1,024 × 700. In the revised Single layout those measurements were 1,224 × 629 and 882 × 584 respectively at 100%. Four trades some space and rendering time for a simultaneous top, front, side and textured view. Gate Watch illustrates the benefit: the lamp and mast share a plan position while the elevations reveal their 13,000-unit vertical separation.

The GTK palette uses `#4B4F53` for panel faces, `#414549` for headers and `#373B3F` for inset areas. Selection uses `#245887` with `#68B9FF` for the active pane outline and primary action. The Cairo tool symbols use a navy outline and let the button face show through around them. The stylesheet sets their normal fill to `#98CEFF`, the selected fill to `#D0EAFF` and the unavailable fill to `#93A2AF`. They follow the editor scale and GTK monitor scale. [Palette](../editor/style.css) · [Workspace controls](#vandora-style-workspace).

Tiled's object property type stores an object reference and lets a designer jump to it. Its connection diagram makes a relationship visible where the designer is working. GPed uses persistent scene IDs, a target picker, plan arrows and line-numbered errors for broken script references. [Tiled object properties](https://doc.mapeditor.org/en/stable/manual/custom-properties/) · [Tiled object connections](https://doc.mapeditor.org/en/stable/manual/objects/#connecting-objects) · [Reference screenshot](https://doc.mapeditor.org/en/stable/_images/object-connection.png).

TrenchBroom's grid, camera and inspector informed GPed's switchable plan/perspective workspace. Visibility and locking let designers concentrate on one kind of object in a dense city. Its build and launch dialogs distinguish compilation from running the actual game. GPed combines those operations behind Play and keeps the last editable state available on return. [TrenchBroom manual](https://trenchbroom.github.io/manual/latest/) · [Grid screenshot](https://trenchbroom.github.io/manual/latest/images/MainWindow.png) · [Layer screenshot](https://trenchbroom.github.io/manual/latest/images/LayerEditor.png) · [Compile screenshot](https://trenchbroom.github.io/manual/latest/images/CompilationDialog.png) · [Engine launch screenshot](https://trenchbroom.github.io/manual/latest/images/LaunchGameEngineDialog.png).
## Modular construction

Use the 64-bit Qt editor with both installed game libraries. The City tools run locally. The first catalogue scan reads both games in the background. After replacing media, close all editor windows and restart. See the [technical guide](GPED-IMPLEMENTATION.md#modular-terrain) for file formats.

### Start a workshop

1. Reopen **Games → GPed**. Choose **File → Custom maps…** and open [Motorway workshop](../examples/gped/motorway-workshop.gped). Alternatively, use **Ctrl+N → City**. A blank City begins with a flat starter and no authored neighbours. Orbital and original campaign maps have their own workflows.
2. Choose **Block** on the left to edit cells. To inspect sources first use **Browse → Blocks** or **Window → Assets → Blocks**, then click **Block** to edit. Move the floating window by its title bar. Click **Dock** to attach it or **Pop out** to detach it. Keep Plan and 3D visible. The Terrain layer has to be shown and unlocked for edits.
3. In Plan, click a square. The breadcrumb shows the dome and a zero-based `dome/cell` address. Cells run west to east, then north to south. Use **Frame** or F with the viewport focused. The Build tab has **Return to view** for the last frame.
4. Type `W-M1/36` in Library and choose the exact slot. Hover briefly or select a row for the textured preview. Drag the model to orbit, scroll to zoom and click **Reset view** to recenter. The city shows a temporary placement. Click a new destination to move the preview. Click the same cell, double-click the result or press Enter to place. An occupied target needs **Replace…** and confirmation. Check the lane warning before accepting a mismatch.
5. Use **Ctrl+Shift+S** and give the draft its own name. The first modular edit of a v2 map promotes the draft to v3. Qt asks for a new file on Save. Keep the earlier source for an older player. **Build → Classic copy…** writes a separate v2 file when the design fits. Resolve the named unsupported edit if export stops.
6. F7 resolves dependencies and reports the three terrain table counts. F5 starts a private session using the saved or unsaved draft. **Ctrl+Esc** returns to the editor. **Play from here** moves the start above this block in the test copy. Check overhead geometry before flying.

### Find and extend a street

**All** starts with populated sources grouped by design. Expand the first column to see origins. **Every source** separates them. **Empty** also includes empty originals, including `W-M1/0`. An explicitly placed void constrains the next join. Clearing a cell in a blank City makes it unfilled again. The separate `Flat/0` is the synthetic starter. **‹ / ›** page through groups, 120 per page. There is no result cap.

**P** means the PC game and **W** means the sequel. M is a story library, S and T select additional PC libraries, REC selects recordings, B selects bonus stages and G selects an additional PAL group. Search by name or number, or combine words such as `unused bridge`, `two-level`, `corner`, `ramp`, `lights` and `gate-code`. Click ★ for a favourite. **Recent** retains up to 80 placed sources. **In Use** also lists edited instances. **Unavailable** shows scan errors. A full scan on the tested libraries found 10,649 populated slots, including 75 unused in their source grids. The individual transfer results record the tested media.

Use **N E S W** below the preview or the corresponding Plan handle to search outwards. With a city selection the browser targets the adjacent square. Without one, choose a source and a direction to compare a pair. **Recommended** retains compatible floor patterns, lane patterns and original contacts, even when those contacts need review. Each result is a particular turn and base. The same pose has to satisfy all occupied sides. Single-block shelf designs and edited instances can match by floor or lane. Multi-block designs are available in **My Prefabs**. Use **Probe seams** on their preview before placing.

**Keep base** restricts the search to the current height. Type `E S -N` in Exits to require eastern and southern traffic and exclude a northern lane. **Clear** removes the text and height filters. **Best fit** clears manual pose pins and selects the first result on the current page. **All** remains available if no common pose exists. **Continue** follows the sole remaining open traffic edge. If several remain, select one. **Repeat** keeps the placed design ready for another click. **Pick as brush** also reuses a local design.

| Viewport control | Effect in Cells unless marked Contents |
| --- | --- |
| R / Shift+R | Rotate the preview or selected blocks a quarter turn clockwise / anticlockwise. Plan also has a circular handle and a right-click menu. |
| Enter / Esc | Accept the preview or enter Contents. Escape cancels a preview, backs out of Contents or returns from Cells to Objects. The library can stay open. |
| [ / ] | Previous or next result group. Expand a group to pick a particular origin. |
| Page Up / Page Down | Raise or lower by one 2,048-unit step. The legal base range is −32 to +31. |
| Shift-click in Plan | Toggle cells. **Pivot…** takes column and row offsets in half-cell steps measured from the first cell centre. The default pivot is the selection bounds centre. |
| Ctrl+C / Ctrl+X / Ctrl+V | Copy, cut or paste cells, anchored on the last selected cell. Pasting makes independent copies and refuses overlaps. **Move cells…** offsets a selection in whole columns and rows. |
| Ctrl+D / Delete | Prepare a block copy for pasting or clear cells. In Contents duplicate or delete selected model parts and lights. |
| Ctrl+Z / Ctrl+Shift+Z | Undo or redo one transaction. Backspace undoes the last placement while it is still the newest change. |
| Ctrl+drag / Ctrl+Alt+drag in Plan | Move selected contents with snapping or box-select handles. Shift adds or removes selections. |

Change bindings under **Settings → Keyboard shortcuts…**. Give a map pane focus before using viewport keys. R in the orbit viewer resets its camera. Numerical turns use 0°, 90°, 180° or 270°. Use **Place** to commit a numerical change to a selected instance. If rotating a rectangular selection requests a half-cell translation, choose a grid corner or centre as pivot. A quarter turn cannot move cells outside the dome or over another authored cell.

### Motorway and diagnostics

In the 8 × 8 workshop, inspect `0/19`, `0/27`, `0/35` and `0/43` from north to south. They are `W-M1` slots 28, 36, 44 and 52 at bases +16, 0, 0 and +16 with zero turns. Blocks 35 and 37 flank 36 at ground level. The deck runs north to south at 32,768. The ground road crosses underneath. To reproduce this on an empty grid, place 36 first, extend north to 28 and south to 44 then 52. Always check the displayed levels. The eastern options include 37 and 8 at 0°, 6 at 90° and `P-M1/22` at 90°.

Try **Probe seams** before accepting an eastern replacement. The six straight samples from 36 cleared 37, 8 and rotated PC 22 in the workshop. Rotated 6 matched the lane pattern but the straight test encountered junction and lane-change cases. Follow those manually.

Inspect 39 → 40 at `0/29` and `0/30`. Preview 40 directly east of 36 to see lane disagreements at positions 2, 5, 6 and 8. The orange dots locate discrepancies. Positions start at one and follow the source edge clockwise. Cancel to keep 37 in place. **Original review** lists original contacts with lane differences. **Mark closure…** stores a local edge and reason. Leave the reason blank to remove the note. An annotation keeps the warning visible and does not change traffic.

- **Check selection** samples the current design's visible triangles for ground, clearance and obstacles. The sample body is 3,072 units tall with radius 900. Treat warnings about vertical faces and slopes as prompts to inspect the mesh.
- **Connections** lists authored seams, closures and gate-code warnings. Activate a report row to frame the cell in the current dome. A gate road also needs a real link under **Map → Domes and gates…**.
- **Probe seams** builds native road and collision data for the draft, including the pending placement. Expand the result for each lane. A clear straight sample covers 24 advances. Turning lanes, changes of lane, slopes, traffic interactions and dynamic gates still need inspection. An aligned floor alone gives no guarantee of clearance.
- **Build changed** prepares changed block previews and relinks the document. **Build all** exports the entire native mission in a disposable folder. Neither action saves a project. F5 compiles again for play.

### Edit the two tower halves

Double-click `0/35` in Plan or 3D. In **Contents** filter for `5832`. Each half has its own parent, `m/8` or `m/9`. Select one half and use **Move…** with X = 128. Only that instance moves. Choose **Matching → Select** to select both halves and **Delete** to remove both. Undo once to restore the pair. **Add light** places a white light at the Build cursor, Y = 16,384, radius 24,576. Save, reopen and rotate four times. Local changes follow the block.

Select by visible handle in Plan, rendered model in 3D or owner path in the list. Use the list for coincident components. **All**, **Invert**, **Matching**, **Group**, **Owner** and the memory operations act on the filtered rows. **Group…** assigns a name. Leave it blank to remove membership. **Copy parts** and **Paste parts** carry models and lights in local block coordinates. In Contents the clipboard keys target these parts. **Save parts…** creates a reusable selection on a flat starter. **Lock** toggles protection. **Hide** suppresses preview and **Show all** restores hidden rows. The build includes hidden content. **Revert selection** removes the selected local overrides. Undo restores deleted inherited items.

Double-click an item for **Properties…**. Source names refer to a slot at the selected level, or a resource ID for a model. Use parent-local X, Y and Z coordinates. One quarter turn of yaw is 16,384 in the 0–65,535 range. Lights snap to multiples of 128. X and Z range from −65,536 to 65,408 and Y from −262,144 to 262,016. Colour is RGB555 from 0 to 32,767. Radius is 1–65,535. A medium height is −32 to +31 steps. A fine **Floor** offset is −65,536 to +65,536 world units. Fine **Height** is the upper overlay height in 0–63 steps. Upper and Direction select a native overlay code minus 50 and a quarter turn. Zero in both fields disables it. A traffic code by itself supplies no supporting mesh.

### Build roads and terrain

In **Build**, column and row are 0–7 from the block's local north-west corner. Set them there before choosing **Sub-blocks** or **Pavement** in Library. The preview replaces the corresponding part in context. Confirm **Replace…** on occupied cells. A replacement can require reverting edited children first.

Pin points by clicking the current block in Plan or entering a column and row and pressing **Pin point**. Try **Road** through (0,4), (3,4), (3,7). Pin every bend. Use **Preview stroke**, then **Accept** or **Cancel**. Roads use stock traffic templates. Crossing a supported existing road combines exits. **T junction** starts north/east/south and **Junction** supplies four exits. Use a fine turn for other orientations. **Trace lanes** reads the chosen tile's 4 × 4 manoeuvres. Tick **Upper** for the deck. A dash marks no manoeuvre.

For a **Ramp**, pin (0,2) and (7,2). This lays a full four-sub-block approach towards the second point. **Deck**, **Supported bridge** and **Overpass** use whole stock assemblies. They need two different sub-blocks on one line. Inspect their lower pavement and supports before accepting. **Wall row** repeats a model selected in Contents. **Raise** adds the amount to the floor, **Flatten** sets it and **Terrace** starts at zero and adds the amount per square. The default amount is 2,048 units. A stroke stays within one block. Inspect each seam before continuing next door.

### Mesh and prefab work

Select one model part, then **Mesh and surfaces…**. Face and vertex numbers begin at zero. **Surface** changes material (−1 keeps the current material), U/V pan, scale, rotation or Fit once. Try Fit once and U scale −1 to mirror one face. UVs must fit the target byte coordinates. **Vertex** sets XYZ in signed 16-bit model units at the displayed scale. **New vertex** appends a point. **New face** takes three or four vertex indices, separated by spaces, and a local material. **Split** separates a face's vertices. **Weld** uses X as the destination vertex index. **Flip**, **Triangulate**, **Inset** (U scale as factor), **Extrude** (XYZ delta) and **Delete** operate on a face. **Reset** discards local mesh edits. Original planes stay in place by default. Choose **Box** for bounding planes or **Visual only** for a cosmetic model. Ground and traffic are separate. Check collision after changing a silhouette.

Select one block or Shift-select several and choose **Build → Save prefab…**. The last selected cell is the pivot. The default shelf is `~/.local/share/gpolice-recommissioned/Prefabs`. Share the `.gpedprefab` file with someone who has matching libraries. Use **My Prefabs** or **Import…**, inspect the placement and confirm it. Links are pinned by default. Tick **Independent copy** before placing to omit them. The map includes a recipe for each linked member, so moving the shelf file leaves the map usable.

**Update linked…** applies a chosen file to selected members. Save a replacement assembly with the same name and offsets. Updates preserve placed poses. Changed footprints need a new placement. Resolve a conflicting override with **Revert selection**, **Revert to prefab** or **Unlink**. **Explode** detaches and opens the component hierarchy. A model made of one mesh needs face editing to change its individual surfaces. Restore the matching media if a donor is missing. Keep the source file while diagnosing a failure.
