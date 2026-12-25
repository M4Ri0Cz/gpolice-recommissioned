# Native Mouse control setup

<a id="gamepad-handoff"></a>
## Mouse and gamepad selection · 15 December 2026

On the original menu pages, a stationary pointer over **OK** should leave
the selection alone while a gamepad navigates the menu. The next mouse
movement, button press or wheel event returns control to the mouse.
[The input handler](../src/dinput.c) records the active device.
[The menu integration](../scripts/integrate_mouse_menu.py) reads that state
in two places. At `0042D00E` the hit test sees zero selectable rectangles
while the pad is active. It returns 128, the value for no pointer selection.
At `0042CF73` the cursor branch skips drawing. In mouse mode the original
rectangle count and cursor visibility flag apply again.

The [integration test](../tests/mouse_menu_integration.py) checks all 75
insertions and verifies the two conditions individually. The [hit test](../tests/mouse_menu_hit_original.py)
checks the current function’s SHA-256, then removes just the gamepad condition
in memory to check the earlier fingerprint. The compiled test uses the current
function. The original label drawing code has a separate fingerprint.
For every pointer position it compares the selection to the expected rectangle,
switches to a simulated pad and expects no pointer selection, then returns to
the mouse and requires the original result. The cursor check exercises the
generated branch with the visibility flag both on and off.

These checks cover decisions made after the input handler reports a device.
Physical device switching and the final cursor image need a live check.
[Run the tests](TESTING.md#mouse-gamepad) · [Validation record](DEVELOPMENT.md#mouse-gamepad-20261215).

**Controls update, 8 November 2026.** The native game now uses [Mouse and keyboard and Gamepad setup](CONTROL-SETUP.md). Debug shortcuts start unassigned. Key names and menu instructions below describe the earlier bindings used for the recorded feature checks.

## Weapon-wheel reset repair — 2026-11-07

The native reset previously cleared weapon-wheel bindings even though the
shipped INI/schema defaults use 9/10. Restore Defaults now reinstates both wheel
directions on OK; Cancel still leaves the file unchanged, and ordinary saves
preserve custom or explicitly unassigned bindings. The current user INI had
both values at zero and was repaired to 9/10 at the user’s request. This is a
binding/reset correction; graphics event watching does not consume gameplay
wheel events. See [validation](GRAPHICS-REFRESH-20261107.md#weapon-wheel-follow-up).
Earlier defaults evidence below retains its original zero-wheel result.

This source port restores the original **Options → Control Setup → Mouse**
screen from C032/C052/C055. The game still draws its own chooser, control rows,
slider, reverse-pitch checkbox, buttons, duplicate-binding messages and capture
prompts. The module also works with the original software frontend; it adds no
renderer or injected overlay dependency.

Mouse input supplements the saved keyboard layout. Selecting Mouse opens its
settings; it does not select the original exclusive mouse flight controller.
After the screen closes, keyboard movement, native mouse input and the user's
strafe keys continue together. The Mouse identity is confined to the menu and
the original CFG writer receives the keyboard identity.

## Behavior

- **OK** saves the changed native mouse options to `GPoliceNative.ini`, enables
  native mouse control, and applies accepted mouse/strafe settings immediately.
- **Cancel**, including Cancel after Restore Defaults, writes no INI bytes and
  restores the saved keyboard assignments.
- The original sensitivity slider has eleven positions, 50–150 percent in
  steps of ten. Moving it applies the chosen percentage to both mouse axes.
  Leaving it alone preserves independent INI X/Y values and values outside the
  slider's display range.
- Reverse Pitch controls `Mouse.InvertY`.
- The original capture UI assigns buttons 1–3. Button 4–8 and wheel bindings
  remain available through the INI. An unchanged row preserves all of them;
  button 4 is included, fixing the old DLL's inconsistent `>4` preservation
  test. Selecting a new binding for that row replaces its previous binding.
- A captured mouse button supplements that action's keyboard key. An explicit
  captured keyboard key changes that key and removes its mouse binding.
  Implicit unassignment by the original duplicate-binding UI does not erase
  the underlying keyboard key. Reserved strafe keys remain reserved.
- Restore Defaults prepares 100/100 percent, normal Y, button 1 Fire, button 2
  Scan, wheel up/down for Weapon Select Up/Down (bindings 9/10), and zero for
  other mouse actions, including mouse-strafe.
  It preserves the keyboard layout. Changes become durable only with OK.

Choosing Keyboard does not implicitly disable native mouse input. The original
keyboard/CFG save path continues to handle keyboard edits; this module neither
rewrites the CFG externally nor continuously reapplies the INI keyboard preset.

## INI persistence

`gp_config_store` reads the current file when committing, validates every
proposed change with the native schema, and compares each touched value with
the value observed when the menu opened. Unrelated external changes are merged.
An externally changed value which the menu also changes rejects the entire
save. Reopening the menu loads the latest valid INI for another attempt.

The writer preserves existing comments, key case, indentation, spacing, line
endings, BOM and unrelated text. Missing explicit keys are appended without
reformatting existing sections. It preserves file permissions and writes a
validated, flushed temporary candidate beside the INI, then replaces the file
and syncs the directory. It rejects symlink paths, malformed configuration,
held locks and detected changes during reading or immediately before publish.
The advisory lock cannot exclude a noncooperating external editor; the final
content check reduces that race but is not an atomic compare-and-swap.

Failure leaves the accepted control configuration and keyboard layout intact,
reports the reason to stderr and optional `GP_MENU_LOG`, and does not publish an
invalid candidate. There is no new failure popup. Changes to unrelated options
in the merged file retain their normal application policy; this callback reloads
controls only, without resetting the camera, mission or keyboard preset.

## Original boundaries and ownership

Reference implementation: the old project's `mod/src/mouse-menu/menu.c`,
`watcom-menu.S`, `docs/MOUSE-MENU-C032.md`, and strafe bindings module. This port
uses their original engine data contracts, replacing DLL hooks with generated C
source integrations checked against OEM SHA256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.

| Original seam | Native purpose | Generated copies |
| --- | --- | ---: |
| `42CE84` | Retain consumed pointer activity between original timer checks, during this editor only | 1 |
| `4324CD`, `432762` | Retain Mouse chooser entry | 2 + 4 |
| `432821`–`432823` | Keep selected Mouse entry | 8 |
| `432C73` | Use consecutive chooser rows | 7 |
| `43283B`, `43285B`–`432862`, `432883` | Keyboard/Mouse/Joystick identity and available-controller selection | 8 each |
| `433744` → `43DFC0` | Mark accepted setup | 10 |
| `4335D1` → `43DD50` | Prepare mouse defaults while preserving keyboard | 10 |
| `432F1B` → `43929C` | Commit/rollback before original CFG save | 1 |
| `sub_004321E0` entry and returns `432465`, `432485`, `432914` | Scope chooser keyboard snapshot | 4 |
| `sub_00432D80` entry and return `4348A5` | Scope Mouse settings state | 2 |

Total: 73 checked source changes in generated units 0027/0029/0030. Repeated lifted
aliases are covered, while function-entry/return callbacks remain scoped to the
real menu functions. The original branch/flag behavior remains available when
the native menu is not configured. Missing or duplicate seams cause failure
before any generated file is written; re-running integration is idempotent.

Original configuration/controller values are `506D48` and runtime `5324B8`;
the active key pointer is `5009B4`, normally pointing to `50097C`. Saved and
working keyboard tables are `52CD80` and `52CDB8`. Native screen sensitivity is
the unaligned float at `504FCF`, with reverse pitch at `504FD3`. Both that float
and pointers in the original five-byte key-name table use `memcpy` accesses,
avoiding host alignment assumptions. Callbacks preserve simulated CPU state.

## Integration

Build `src/mouse_menu.c` and `src/config_store.c` into the native executable.
Configure once after the native INI and initial controls have loaded:

```c
gp_mouse_menu_configure(requested_config, &config, mouse_settings_applied, NULL);

static void mouse_settings_applied(const GPConfig *accepted, void *unused) {
    (void)unused;
    config = *accepted;
    gp_controls_configure(&config);
}
```

The module copies the path and configuration. A NULL path/config disables it.
The callback runs under the machine lock; use the existing controls reload to
clear transient/held input state. Do not call camera or keyboard configuration
again here. Include `mouse_menu.h` and add to the generation pipeline:

```sh
python3 scripts/integrate_mouse_menu.py --exe "$exe"
```

CTest build lists:

- `tests/config_store.c`, `src/config.c`, `src/config_store.c`; include `src`.
- `tests/mouse_menu.c`, `src/mouse_menu.c`, `src/config.c`,
  `src/config_store.c`; include `src`, link `hle`, compile with `-UNDEBUG`,
  run with dummy SDL video/audio.
- `python3 tests/mouse_menu_integration.py`.
- `python3 tests/mouse_activity_original.py`.

## Component validation and remaining acceptance

Completed without starting a game:

- Both new implementation modules compile with `-Wall -Wextra -Werror`.
- Persistence tests pass: BOM/CRLF/comment/format/permission preservation,
  existing and missing keys, final-newline handling, unrelated external merge,
  touched-value conflict, invalid/duplicate update rejection, held-lock and
  symlink rejection, zero-write operations and temporary-file cleanup.
- Guest-state tests pass: chooser ownership, keyboard preservation, independent
  and out-of-range sensitivity, button 4/wheel preservation, accepted live apply,
  Cancel after Defaults, explicit keyboard capture, Defaults, external conflict
  and merge, and unchanged CPU/flag state.
- Integration tests pass: 73 idempotent changes, unknown seam/header refusal
  without writes, and C syntax checks against disposable copies of the actual
  lifted 0027/0029/0030 source while leaving working generated files untouched.
- Persistence and guest-state tests pass with AddressSanitizer/UBSan. Leak
  detection is disabled because LeakSanitizer is unsupported in this sandbox.
  The packed-pointer correction also passes the keyboard adapter against its
  synthetic fixture and the read-only original OEM token table under sanitizers.

Private X11 software-frontend acceptance now verifies the visible Mouse editor:
110-percent sensitivity, Reverse Pitch YES and Fire MOUSE3 were edited normally,
then visible OK at hotspot(498,425) produced `accept` and `saved`. A fresh process
reloaded those settings, and Cancel left the INI byte-identical. Evidence is
`local/stage3/mouse-hitfix/`, `mouse-hitfix-menu.log` and
`local/stage3/mouse-reload-cancel/`, `mouse-reload-cancel-menu.log`; both the
accepted snapshot and post-Cancel INI hash to
`010b73cb953359808560d3ef287beba7d62d66900385ea026a6f7a8578162012`.
Defaults acceptance is now also verified through ordinary keyboard navigation:
Down twelve times from Sensitivity selects Restore Default Settings, Enter opens
confirmation, and a second Enter restores pending values. A final Enter saves;
Left followed by Enter instead selects Cancel. The private save case logged
`defaults`, `accept`, `saved`; a fresh process visibly reloaded NORMAL sensitivity,
Pitch Reverse NO and Fire MOUSE1. Both axes were saved as 100, Scan stayed button
2, and all other mouse bindings became zero. The Defaults/Cancel case logged
`defaults`, `cancel` and left the accepted 110-percent INI byte-identical. Evidence:
`evidence/mouse-defaults-stage3.json` and its three private capture directories.

The root's separate `local/stage3/mouse-remap-flight/` test verifies the accepted
MOUSE3 binding in Mission 2: held middle button produced Fire in six observed
samples, held left button produced none in six samples, and keyboard F produced
Fire in seven samples. The saved F scan code remained 33. Frame 29 showed firing;
the bounded session stayed alive without a crash or X11 error, and its isolated
audio recording contained nonzero samples. No Windows runtime proof is claimed.

For a future Windows native port, the menu/state code is platform-independent;
replace the POSIX file lock, no-follow open, sibling temporary-file creation,
flush, atomic replacement and directory durability operations with native
equivalents while retaining conflict detection and formatting tests.
## Original bottom-button hit regions

The private live test exposed an original hidden-menu defect: its final three
hit rectangles disagree with the positions at which the original renderer draws
Restore Defaults, OK and Cancel. At hotspot(498,425), the original routine
`0x42D008` returns128(no item), despite the visible OK label. This explains the
failed clicks; it is separate from short synthetic button presses being missed.

`mouse_menu_layout.h` follows the actual `0x434995` Mouse layout and bottom-label
arithmetic at `0x4362A0`..`0x4363AA`: Defaults starts(116,388), OK(490,418),
Cancel(115,418). `mouse_menu.c` borrows corrected final rectangles only during
the Mouse settings callback, then restores every byte, including the overlapping
next-screen table entry. The original selected-item mapping, input edges, edit
mode, confirmation and save/cancel logic remain authoritative. The original
hit test adds16 to the stored cursor coordinates; callers must not add it twice.

`tests/mouse_menu_hit_original.py` executes hash-pinned original drawing
arithmetic and the actual original hit-test function. All289,536 sampled
hotspots, the three visible buttons and preserved registers pass. The ordinary
session test also proves temporary rectangle restoration. `GP_MENU_LOG` reports selected byte,
capture flag and stored cursor coordinates, in addition to the prior change-only
fields, to distinguish editing from final acceptance.

Normal navigation has two separate steps: select Mouse in the Control Setup
chooser, then activate that chooser's highlighted OK to open the Mouse editor.
The visible chooser is not the editor, even though its Primary Control label
already says Mouse. Restore Defaults in the editor opens the original reset
confirmation; OK accepts the pending reset, and the final editor OK publishes
it. An already active slider or binding capture must first be exited. Private
synthetic input uses settled presses of about0.3seconds because shorter pulses
can be missed by the original menu's polling and edge behavior.

## Pointer activity between original timer checks

An independent private diagnosis found that cursor movement could remain in
keyboard navigation mode. The original `42CA08` consumes relative deltas and
reduces held mouse buttons to a one-frame edge, but its `42CE84` branch skips
activity detection until a 100-millisecond deadline. At native polling rates,
motion and the button edge can fall entirely between those checks. Read-only
telemetry recorded 60 motion events moving the cursor 120 pixels while the
sampled deltas remained zero and keyboard capture stayed active.

During an active native Mouse editor, the guarded source condition now lets
nonzero dx, dy or a button edge reach the existing original activity block
immediately. That block still controls pointer fade, selection and capture. The
change neither polls input again nor selects a button on the user's behalf.
Quiet samples, due timers and all input outside this editor retain the original
behavior. `tests/mouse_activity_original.py` checks 2,800 cases against the exact
hash-pinned original block, including the lost-event reproduction, immediate
takeover, no replay on the next quiet poll, and unchanged outside-editor paths.
Optimized and AddressSanitizer/UBSan runs pass; the full menu state/persistence
suite and disposable actual-lift integration tests also pass. The root's build6
passed all 45 CTests.

The corrected live pointer path now passes in
`local/stage3/mouse-defaults-pointer-fixed/`: one ordinary relative move switches
to pointer mode and highlights the visible Restore Defaults label. Clicking it
opens confirmation; clicking the visible OK restores pending defaults; clicking
OK again produces `accept` and `saved`. Frame 14 shows the Defaults confirmation
and pointer, and frame 17 shows NORMAL/NO/MOUSE1 with the pointer over OK. The INI
is byte-identical to the independently verified keyboard Defaults result. The
session remained alive to its 23.225-second bound with no crash or X11 error;
the harness then terminated it with SIGTERM. Source, detailed settings, binary
hash and captures are recorded in `evidence/mouse-defaults-stage3.json`.
