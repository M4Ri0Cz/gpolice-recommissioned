# Native weapons editor and level selection

**Arming the bombs, and FOAM, 16 December 2026.** The effects of BOMBLETS, BMB-1000 and BMB-500 were built and checked by arming them in Mission 1 ([remastered effects](WEAPON-EFFECTS.md#bombs)). The editor itself is unchanged.

- **Do not fire FOAM.** The editor arms the FOAM row like any other, but the game has no projectile for it: in each of the 34 campaign missions it was tried in, the game stopped with a segmentation fault the moment FOAM was fired ([what was found](WEAPON-EFFECTS.md#foam)). No mission issues FOAM, so this can only happen through the editor. The fault is the original game's and is not repaired.
- From MIS-IR, Down five times is BOMBLETS, six FOAM, seven BMB-1000 and eight BMB-500.
- Weapon Select Up steps backwards from the last armed row of the list, so with one of these rows armed in Mission 1 one press from the Cannon selects it.
- The 1000 kg bomb releases one bomb for a press of Fire and no second one within 2.25 s. Released from 20 m it destroyed the craft that dropped it; from 40 m the craft was unharmed.
- In a key route, Hover Down needs a key whose name has no space; the bomb flights use `Keyboard.Hover_Down=KEY_X` in their private settings. A campaign mission other than the first is chosen with the mission chooser on a key of the flight's own (`[DebugKey] Levels = 38`, the scan code of L).

**The weapons editor in scripted flights, 13 December 2026.** The effects of MIS-HYP, MIS-FIRE and MIS-STAR were built and checked by arming them in Mission 1, which does not carry them ([remastered effects](WEAPON-EFFECTS.md#validation-missiles)). The editor itself is unchanged. What a key route needs:

- Give the editor a key in the flight's private settings file, for example `[DebugKey] Weapons = 48` (the scan code of B). Debug inputs start unassigned.
- In the route: Escape to pause, the editor's key, Down once per row (the editor opens on MIS-IR; one Down is MIS-HYP, two MIS-FIRE, three MIS-STAR), Right once per round, Return to apply, Escape to resume.
- Weapon Select then reaches the armed missile. With one missile armed, two presses from the Cannon select it (Cannon, Rockets, the armed missile, MIS-IR). With MIS-HYP, MIS-FIRE and MIS-STAR all armed, the presses after Rockets gave MIS-STAR, MIS-FIRE and MIS-HYP in that order.
- Take a capture after arming and confirm in it that the HUD names the weapon and that its count falls when it fires, before measuring anything. A route step's key name cannot contain a space.

**Controls update, 8 November 2026.** The native game now uses [Mouse and keyboard and Gamepad setup](CONTROL-SETUP.md). Debug shortcuts start unassigned. Key names and menu instructions below describe the earlier bindings used for the recorded feature checks.

**Naming update — 2026-11-07:** the application shortcut is now **G-Police: Recommissioned**.
Older G-Police Recomp references below describe their recorded checkpoint;
see [current project naming](PROJECT-NAME.md).

The Linux port restores two hidden developer features through native screens.
The original weapons screen was an ammunition-counter editor: it did not edit
weapon models, damage definitions or projectile physics. The restored version
keeps that scope, adds explicit Apply and Cancel, and makes every supported row
visible. The level chooser replaces the original debug helper's unsafe coupling
between the displayed mission and the campaign continuation byte.

The 3 November checks used B to open the paused weapons editor and L for mission selection at the main menu. This followed the 2 November F5/F6 assignments. The progression change
and first demo restoration are covered by [campaign and demo evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050).
Use the [current demo guide](DEMO-TOOLS.md) for the later recording and playback controls.

## What came from the original game

The original executable already contained the 17 ammunition counters, a
hidden weapons-editing path, mission IDs and a debug level-selection helper.
It also supplied the pause and main-menu flow, New Mission briefing, loadout,
mission archive loader and campaign progression rules. Those are reused through
checked source integration; the Linux port does not replace the game or its
mission files to provide these tools.

The two **visible panels were created for this Linux port**. The weapons panel
and its row labels, highlighting, bounds, pending edits and Apply/Cancel flow
are native code in `src/debug_tools.c` and `src/debug_tools_draw.c`, rather
than a recovered rendering of the original hidden screen. The level selector
is a new browsable 46-entry panel over the original mission identifiers; the
original helper changed levels through keys and did not provide this panel.
Its pending choice, safe handoff to New Mission and restoration of the prior
campaign state for special missions are also new native code. Campaign selections
now commit to the original progression state instead of being restored on return. Both panels use the existing native
renderer and keyboard adapter, while the game still performs the actual
mission load and ammunition use. For that reason a percentage split would be
misleading: the screen/interface code is new, and the underlying game state
and mission machinery are original.

## Controls and operation

Press **Escape** during flight to pause, then use the assigned **Weapons editor** input.
Up/Down chooses a row; Left/Right changes its pending count by one. Hold Shift
while pressing Left/Right for steps of five. Enter applies all pending changes;
Escape or B cancels them. Both return to the ordinary pause screen. Press Escape
again or choose Resume to fly. Counts change only when Apply succeeds.

All 17 original counter rows are shown. Cannon remains read-only, matching the
original editor. The other 16 rows are editable between zero and 99, except
Beacon, which is limited to three. Negative original values are displayed as
`NATIVE SPECIAL` and survive unchanged if that row is untouched. Editing one
starts at zero; the editor does not manufacture negative values or label them
universally as unlimited. The original weapons use those values differently.

At the main menu, use the assigned **Mission selection** input. Up/Down or Page Up/Page Down moves
one entry; Left/Right jumps ten; Home/End reaches the endpoints. Enter selects a
pending mission, shown in the main-menu hint, then choose the original **New Mission**
entry to follow its normal briefing and loadout path. Selecting a campaign mission
changes your campaign starting point: completing it advances to the next mission
and permits the original Save option. Escape or the same binding closes the chooser. Backspace
clears an unlaunched choice. Load Mission, Training, Options or Quit also cancels
a pending choice. The current original difficulty and loadout rules still apply.

For example, choosing mission 12 and starting New Mission makes 12 your active
campaign mission. A successful eligible result advances to 13; save through the
original results/menu flow. Loading that save restores 13 even when
`[Debug] LevelSelection = false`. This setting only hides the mission chooser and hint;
it does not revert progress, invalidate saves or disable Continue. Its parser
default is true. Other original cheat/failure restrictions on saving still apply.

The list includes campaign missions 1–35, five training entries (original IDs
37–41), and six secret entries (42–47). ID 36 is a campaign-end marker and is
excluded. Attract-mode demo IDs 48–52 are also excluded. These are the port's
existing mission identifiers; the selector does not rename or reorder archives.
Individual missions still depend on the supplied original data and existing
native engine support.

**Weapons editor** requires a paused mission with a player present. **Mission selection** opens at the main menu when enabled by `[Debug] LevelSelection`. Navigate the two panels with the keyboard. Weapon edits apply to the current session.

**Record demo** starts or stops recording during flight or from the ordinary pause screen. Closing, restarting or switching the mission finalizes the recording. **Demo browser** opens from pause or the main menu. The settings editor saves each shortcut under its action name. [Recording and playback](DEMO-TOOLS.md) · [Control Setup](CONTROL-SETUP.md)

## Ownership and game integration

`src/debug_tools.c` owns a small native state object. Opening the weapons screen
copies 17 signed 32-bit counters from original address `0x531274`. Adjustments
change only that native copy. Apply first checks that every original counter
still matches the opening snapshot. An unexpected external change cancels the
transaction without partially writing it; otherwise slots 1–16 are committed
while the simulation remains paused. Cannon slot zero is never written.
Cancel simply discards the pending copy. Ammunition changes do not grant a
weapon an original targeting system or change its damage properties.

Selecting a mission snapshots the current selection but keeps the new choice in
native memory until New Mission. At that transition, campaign IDs 1–35 are written
to both the original selected mission (`0x509e88`) and continuation byte
(`0x50506f`). The adapter requests the normal mission-data refresh
(`0x5052c8 = 2`), clears only the selection cheat guard (`0x531a0c`) and relinquishes
temporary ownership. It does not clear unrelated cheats or force a successful
result. The original game then owns mission loading, completion, saving and
continuation. Turning off the chooser later cannot restore the preselection state.

The original result block increments both mission identifiers for an eligible
successful campaign result and enables Save. Its record stores the completed
mission; the original loader adds one when restoring active/continuation IDs.
Finishing mission 35 reaches the campaign-end marker 36. No custom campaign save
format or extra persistence file is introduced. Choosing a level does not itself
save: use the original Save action after an eligible completion.

Training and secret missions (37–47) retain the earlier isolated practice path.
The adapter changes only the selected mission, enables the progression guard,
and restores the prior campaign selection/continuation after original result
processing. These missions do not acquire an invented next campaign mission or
save progression. Cancelling a pending choice before New Mission simply discards
native state. Quitting the process before saving follows the original game's
persistence rules.

The checked source integration in `scripts/integrate_debug_tools.py` runs after
lifting the supported OEM executable. It verifies the original executable hash
and exact occurrence counts before modifying generated source. It adds the
frontend input boundary at `0x42b511`, paused input entry at `0x465d70`, and the
frontend-return boundary at `0x457d4d`. New Mission preparation runs at
`0x42c64b`, before the original transition is scheduled. Generated aliases of that return all need
the same hook. A narrow guard at `0x42adc2` prevents the original frontend from
silently replacing selected training/secret IDs with the campaign continuation.
Main-menu activation and Escape boundaries cancel pending selections when another
operation is selected. The old Page Up/Page Down helper is not reconnected: its
out-of-range key presses could still change the continuation byte after the
visible mission number had reached its limit.

There are 43 verified source seams, including repeated generated aliases.

The UI reads the existing host input snapshot instead of polling relative mouse
movement a second time. It tracks press edges and input-focus generations.
While a screen owns input, `gp_input_discard_menu_events()` discards buffered
DirectInput events under the existing input mutex, and the adapter clears the
original held/edge keyboard latch. Otherwise Escape or Enter could be replayed
by the original menu after the native screen closes. Ownership lasts through
release of held keys and mouse buttons. The original keyboard-versus-mouse menu mode is retained. Physical held state is preserved in the
host; normal input resumes after release. No SDL event pump or guest CPU call is
introduced by the screen's input callback.

`src/debug_tools_draw.c` draws through the existing native frame overlay in
`src/main.c`. It uses centered 640×480 logical coordinates, scaled to the active
viewport, and the established vector glyph data. Glyph strokes are triangles so
they retain readable weight at high resolution. Since 17 December 2026 a stroke is also never thinner than one pixel, which keeps letters whole in windows smaller than about 915 × 686. Native panels are opaque and
cover the original menu beneath them. Rendering reads the state owned by the
machine/frame path; it does not modify ammunition or mission selection.

For temporary input diagnostics, `GP_DEBUG_TOOLS_TRACE=1` logs press edges, focus,
release gating and input generations. It is off during ordinary launches.

## Validation and maintenance

The current campaign change is covered by `native-debug-tools` (all 35 selections,
disabled-panel ownership and special-level restoration) and
`native-campaign-selection-original` (seven hash-pinned original code regions,
25 aliases). The latter executes successful advancement, 175 guard/failure refusals,
35 saved-mission field/load/Continue roundtrips, and the campaign-end marker. It
checks the record field and original control flow, not complete save-file I/O or
objective completion. See [current evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050)
for the actual private runtime checks and remaining limits.

For this progression/demo change, the prechange executable and preserved file
hashes are under `local/campaign-demo-20261103/baseline/`. Restoring the executable
reverts the chooser behavior but must not overwrite newer saves/settings. The
historical rollback below predates both the B/L remap and campaign progression.

### Historical 2026-11-03 shortcut-only checkpoint


The 2026-11-03 remap changes only the two DirectInput scan-code checks in
`src/debug_tools.c` and their visible hints in `src/debug_tools_draw.c`.
The existing input ownership, Apply/Cancel transactions and mission staging
are unchanged. The focused regression now asserts that old F5/F6 presses do not
open either screen and that B/L still exercise those paths. The current private
game check, build hash and unchanged user-file hashes are in
[the key-change evidence (reference)](HISTORICAL-REFERENCES.md#ref-a808874d0cf3).

### Historical 2026-11-02 validation with F5/F6

The focused C regression exercises cancellation, atomic Apply, read-only Cannon,
Beacon and general bounds, Shift steps, preserved negative values, conflicting
updates, held keys, focus changes, selector endpoints, preview restoration and
cancellation before other main-menu operations. The input-device regression
checks that discarding buffered input preserves a physically held Escape key
while removing its queued event. Python integration tests exercise exact source
counts, repeatability, missing-header rejection and no partial writes on a
rejected source layout, including disposable copies of the actual generated
units.

Private game checks use the normal native renderer with an owned offscreen
Gamescope display, copied INI, disposable saves and hardware-free silent audio.
The evidence records actual mission, continuation, guard and ammunition fields
alongside screenshots. Those snapshots are read-only and non-atomic; paused
counter comparisons are the appropriate place to check the editor transaction.
The original user INI and pre-change executable are preserved in
`local/hidden-tools-20261102/baseline/`.

Runtime findings and final build identity are recorded in
[the validation record (reference)](HISTORICAL-REFERENCES.md#ref-706d2a877e95). Full campaign completion, every secret
mission's objectives, Windows execution and controller-only operation are not
established by the bounded checks. The implementation uses the existing C,
SDL input and native renderer interfaces; no Java runtime or decompiler is
required to build or use these restored screens.

### 2026-11-02 native build and observed results

The ordinary G-Police Recomp shortcut now resolves to the tested native
`build/gpolice-native`, SHA-256
`f6478d3ef5133d9643f9ed8a5e70aea776a035d7e9711bb81e15daae7d359c83`.
All 99 CTests passed in 6.51 seconds. Three final private runs used this exact
binary at 3200×2000 with 2× MSAA, 4× anisotropy, nearest texture sampling and
vehicle shadows enabled.

| Check | Observed result |
| --- | --- |
| Pending Mission 2 choice | The original campaign remained at 1 until New Mission; the transition then prepared ID 2 with the progression guard active. |
| Weapons Cancel | The panel displayed pending IR ammunition 11 while the original counter stayed 10; Cancel retained 10 and stayed paused. |
| Weapons Apply and resume | Apply committed 11 while paused; Resume cleared pause and retained 11. |
| Return from practice | Quitting Mission 2 and returning to the main menu restored mission 1, continuation 1 and the previous zero guard. F6 reopened normally. |
| Training 1 and Secret 6 | Both entered their original levels, displayed settled scenery and HUD, and opened F5 while paused. The Secret 6 main-menu hint named the selected level correctly. |
| Configuration and cleanup | The ordinary INI matched its pre-change hash. Each run used a separate saves directory and hardware-free audio; all native/audio children were gone after controlled cleanup. |

The original normal Training route was also checked as a comparison during the
investigation. These observations do not certify every objective or a successful
practice mission's full result sequence. The progress guard's success-path
behavior is supported by original-code inspection; the recorded runtime return
used Quit Mission. Controlled test cleanup is distinct from normal game Quit.

### Reproducing the historical 2026-11-02 private checks

Build with the ordinary CMake configuration and run CTest. The two added tests
are `native-debug-tools` and `native-debug-tools-integration`. The former uses
the real native adapter with controlled input snapshots; the latter checks both
synthetic invalid source layouts and disposable copies of the actual generated
units. The ordinary input-device test also covers queued-event disposal.

For actual gameplay, use `scripts/probe_wayland.py` following the existing private
probe procedure in [TESTING.md](TESTING.md), with `--observe-state`, a copied
`GP_NATIVE_CONFIG`, and a new output directory. The final action schedules and
screenshots live under `local/hidden-tools-20261102/`. Observe the pending choice,
New Mission transition, gameplay, pause, cancelled edit, applied edit, resume,
result menu and return to the previous campaign selection. Do not equate a
zero-based gameplay selector with the one-based frontend ID: Mission 2 becomes
1 in flight, Training 1 becomes 36, and Secret 6 becomes 46.

Early training and secret captures showed a black world while the original
mission-entry transition was still in progress. Pausing immediately froze that
intermediate view. A later unpaused Training 1 capture shows the world, cockpit,
gates and HUD normally. A temporary rendering diagnostic confirmed valid geometry
and lighting; it was removed. Delaying the cheat guard did not resolve the early
capture, and no renderer workaround was retained. Allow the intro and fade to
settle before pausing or drawing conclusions from a screenshot.

The earlier direct selection implementation and input failures are retained in
the local run history. Fixes initialize the mouse-button snapshot accumulator,
discard queued input through key release, preserve the original keyboard/mouse
menu mode, and stage level selection until the original New Mission transition.
Source regeneration reapplies the checked seams rather than relying on manual
edits to ignored generated C files.

To roll back this feature, preserve the current build first, then restore the
pre-change executable from `local/hidden-tools-20261102/baseline/build/gpolice-native`.
The saved baseline INI is evidence, not an instruction to overwrite later user
preferences. For a source rollback, remove only the debug-tools integration,
native source additions, overlay call and queue-disposal changes, leaving the
other ongoing menu-art and smoke work intact; regenerate and rebuild normally.
