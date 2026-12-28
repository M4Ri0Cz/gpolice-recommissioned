# Native camera tools

**26 December 2026.** The replay camera also supports fixed capture rows. See [offline replay capture](DEMO-TOOLS.md) for the inputs, checks and recovery. The interactive camera bindings are unchanged.

**Controls update, 8 November 2026.** The native game now uses [Mouse and keyboard and Gamepad setup](CONTROL-SETUP.md). Debug shortcuts start unassigned. Key names and menu instructions below describe the earlier bindings used for the recorded feature checks.

The native source ports the user's C042/C043 free camera and HUD visibility,
plus C047 number-pad FOV tools. It uses the existing captured input sample and
the original compiled camera routines. It does not poll SDL again, patch code
bytes, change aircraft transforms, or inject rendering. The T time-stop tool
separately freezes the world while these camera controls remain available.
Native demo playback also supports a spectator camera and its own paused
timeline, described below and in [the demo guide](DEMO-TOOLS.md).

The implementation is integrated into the main executable. A private Mission 2
run on 2026-11-01 visually verified detachment, movement, mouse look, the then-F9 HUD
hide/show, cockpit return, keypad9 FOV change and pause/resume. W moved the camera
59940 world units in about two seconds while the aircraft's horizontal position
and heading stayed unchanged; its original vertical motion continued. Audio remained active on a verified private silent
sink. See `evidence/native-config-camera-stage3.json` and the locally retained
captures. This is bounded feature acceptance, not Mission 2 completion or a
claim about all camera/aircraft/script combinations.

## Controls and configuration

| Control Setup action or input | Effect |
|---|---|
| Time-stop | Freeze/resume the world during ordinary keyboard gameplay, or pause/resume the native demo timeline. Camera, FOV and HUD controls stay available. |
| Cycle demo view | Cycle the original player views and reset attached mouse look. |
| Free camera | Detach from the current player view; press again to return to cockpit. |
| Mouse | Look around; normal Y by default. |
| Camera forward / Camera backward | Move forward / backward along the camera view. |
| Camera left / Camera right | Move left / right. |
| Camera rise / Camera descend | Move up / down in world space. |
| Camera boost | Four times movement speed. |
| Camera slower / Camera faster | Halve / double camera speed, within 1000–240000 units/second. |
| Toggle HUD | Toggle gameplay HUD visibility, including the crosshair and FPS overlay. Pause navigation remains visible. |
| Toggle bloom | Toggle selective world bloom for this session, using INI Bloom.Strength (0–100); see [bloom controls](SELECTIVE-BLOOM.md). |
| Toggle shadows | Toggle the configured shadow mode off/on for this session (startup mode 0 temporarily enables mode 5); see [SHADOWS.md](SHADOWS.md). |
| FOV 10 through FOV 90 | Horizontal FOV 10–90 degrees, in ten-degree steps. |
| FOV 100 / FOV 110 / FOV 120 | Horizontal FOV 100 / 110 / 120 degrees. |

Native `GPoliceNative.ini` supplies `FreeCamera.Enabled=true`, `Speed=30000`,
`Sensitivity=100`, `InvertY=false`, `HUD.Visible=true` and `Debug.FOVNumpad=true`.
Toggle HUD and FOV remain independently available when free camera is disabled. These
temporary hotkey changes do not rewrite the user's INI. End of mission or
camera initialization clears detached/FOV state; the original camera setup
establishes the new projection. HUD visibility and the selected movement speed
remain session preferences.

Detaching requires a player view observed within 500 ms and the current viewed
entity to be the player. The camera suppresses aircraft inputs while detached;
Escape remains available. It freezes camera input on pause or focus loss while
the original pause UI keeps control. Held movement keys need release after such
a transition, and the first reacquired relative mouse sample is discarded.
Returning to the aircraft suppresses all held keys/buttons until a valid mouse
sample confirms release. A failed input acquisition cannot release this guard.
Scripted/cinematic state restores the original view without forcing a cockpit
over the script's camera. Original aircraft simulation and missions continue unless time-stop is active.

## Time-stop

Press the input assigned to **Time-stop** once to freeze the world and again to resume. This works from the cockpit or with **Free camera** active. While frozen, you can move the detached camera, select a bound FOV preset and toggle the HUD. Hold-to-repeat is disabled for the toggle.

Each mission starts with the clock running. The current freeze state is temporary. The assigned input is saved in the native controls configuration. Disabling free camera still allows time-stop, HUD and enabled FOV controls to operate. Opening and closing the pause menu preserves the freeze state.

Focus loss suspends camera input and keeps
the scene frozen; held shortcuts must be released before they can toggle again.
Leaving ordinary gameplay or tearing down the mission clears time-stop. After
resuming, held flight/fire inputs must be released before they reach the
helicopter, preventing a held shot or thrust command from leaking through.
Native demo playback uses the separate timeline described below; it does not
acquire an original clock pause reference. The earlier 2026-11-03 time-stop
evidence excluded demo capture and playback and remains evidence only for that
build. See [the demo guide](DEMO-TOOLS.md) for current capture behavior.
Music and already-playing sound continue:
this control freezes the on-screen simulation, not the audio mixer.

### Native demo spectator camera

The live mouse can turn the view while a native demo plays, without changing
the recorded helicopter's heading, position or input. This works while attached
to a normal player view, including when free-camera detachment is disabled in
the INI. C cycles the original view choices and resets the look offset. F2
detaches into the existing free camera; WASD, Space, left Ctrl and Shift then
move it using host time, even while the demo timeline is paused. T and the
playback bar's K shortcut pause or resume that same timeline. F3 and numpad FOV
remain available. Holding Left Alt gives the playback bar control of the mouse;
the caller suspends camera input until the bar releases it.

Playback initially hides the gameplay HUD, crosshair, FPS display and cockpit.
The playback bar is independent: hiding it does not reveal the HUD. F3 can
temporarily reveal the HUD during a demo, and stopping playback restores the
visibility preference that was active before playback, even if F3 was used.
The cockpit remains hidden while detached or while an attached look offset is
active. C or returning from F2 resets that offset. Seeking through the original
mission restart path clears the detached pose and look offset; it does not
replace the saved pre-playback HUD preference. The transport restores its requested pause state after the restart.

The demo owner calls `gp_camera_tools_playback(1)` once when native playback
begins and `gp_camera_tools_playback(0)` when it ends. Repeated calls with the
same value do not recapture the HUD preference. Mission camera initialization
and teardown may independently call `gp_camera_tools_end`; these reset pose,
look and time-stop state without releasing playback's HUD ownership. The
transport sets `gp_camera_tools_playback_paused`, and both the transport and T
read the common `gp_camera_tools_timestopped` state. In this mode `sync_time`
does not acquire an original clock reference: the demo runner owns which
recorded timestamp is simulated. Entering playback releases any reference
previously owned by ordinary T time-stop, leaving an independent Escape pause
reference intact.

Attached look composes a local yaw/pitch rotation with the original submitted
camera matrix, preserving the original camera's bank. The adapter returns a
copy of the submitted position, orientation and velocity. Detached flight
uses the existing independently positioned camera and zero render velocity.
Neither path writes the aircraft transform or heading/pitch controls. The C
adapter follows the original `46623F`–`466349` choice order, including cockpit
variants, and calls the original `43EA78` view selector and `43EA44` recenter
routine. It also selects the original aircraft render model for that view;
this changes presentation rather than physics. Live input is consumed by the
camera adapter, while recorded aircraft actions remain owned by the demo
runner. The original simulation also consumes the preceding semantic render
camera, eye-camera position (`0x509464`), original view and spatial-visibility
decisions. Version-2 layout revision 5 records these inputs. The demo runner saves
the spectator camera/view, temporarily restores the recorded camera blocks and
view for an action or scan event, then restores the spectator state and associated
OEM camera configuration. The two camera blocks total 42 bytes; their recorded
inputs do not become a persistent spectator-camera override. Offset 188 captures
the view before an ordinary action, while offset 184 captures its result after
the callback and before simulation. Corresponding nine-word configuration blocks
are at offsets 192 and 228. Playback installs each view and complete block at its
boundary, then restores the spectator view, camera blocks and all nine spectator
configuration words. `0x531224` and `0x531228` retain their full fixed-point words.

This distinction matters during the opening: original `0x44a638` evolves camera
distance `0x531150` in simulation and switches view after four seconds when the
distance is below 250. A private candidate that only restored spectator values
discarded that evolution. Complete recorded simulation configuration is required
alongside the two view fields; it is not enough to protect spectator state from
the callback's writes.

Visibility is captured as the ordered result of reads at 54 original instruction
sites, scoped to action/simulation, scan and animation callbacks. The original 51
site numbers are preserved, with three animation/expiry sites appended. Each query is one byte
containing the stable site number and its visible bit. Type-2 records precede each
action/scan/animation event that made queries, holding up to 248 tokens per chunk and 65,536
queries per step. Playback checks exact site/order/count and substitutes only
the returned low bit, retaining other bits without overwriting object flags.
These are recorded simulation inputs, not a change to normal render culling or
a full world-state snapshot. The earlier whole-spatial-list bitmap experiment
was rejected because temporary rendering effects changed list correspondence.
Recorded scan
events and target identities similarly separate mission logic from the hidden
HUD. The integration guard `gp_camera_tools_hide_cockpit` keeps cockpit
drawing consistent with this HUD and spectator state.

The original outer-frame animation routine `0x402038` turns vehicle matrices that
later traffic AI reads; expiry can also invoke callbacks. Revision 5 journals
those ticks as type-3 records and suppresses live outer ticks during v2 playback.
Spectator frame cadence therefore does not select when the tick runs. Recorded
ticks remain frozen while playback is paused, and seeks replay their original
order alongside actions and scans. This mechanism addresses the earlier rewind
investigation; final runtime acceptance is separate.

The expanded adapter test verifies render-copy and aircraft-source separation,
copied attached velocity, view-cycle selection, HUD restoration, look with
detachment disabled, and independent timeline/clock ownership. The source
integration test verifies upgrading the previous cockpit guard and repeated
integration without further changes. Demo/visibility fixtures separately cover
simulation-only camera/view/configuration scoping, both complete configuration
blocks and full-word fixed-point preservation, query chunks, exact site
sequence/count, and preservation of other returned flag bits. A query mismatch
after an action has executed latches the
transport failure: K/T cannot resume by running that consumed action again, and
seeking first rebuilds the mission. Tests cover that ownership boundary and an
action callback overwriting its view before recorded simulation view restoration.
These component checks do not establish runtime or visual acceptance; current private gameplay evidence belongs to the demo
guide and its dated report. The earlier ordinary time-stop evidence below
remains unchanged.

### How the clock and update loop cooperate

The same keyboard snapshot used by free camera feeds the T edge into
`gp_camera_state_input` in [camera_tools_state.h](../src/camera_tools_state.h).
The adapter [camera_tools.c](../src/camera_tools.c) calls the original clock's
pause routine `4824F0` once on entry and its resume routine `482514` once on exit.
Those OEM routines maintain a pause-owner count at `525120`. Time-stop owns one
reference; Escape can acquire a second and release its own without advancing
the frozen clock. The original main loop calls resume at `45868B` on every
unpaused frame, even without a corresponding new pause. All 36 generated
copies of this call are guarded while time-stop owns the last reference;
a count above one may still drain the nested Escape pause. Resume resets the original clock's wall-time origin, so the
seconds spent stopped do not become a catch-up simulation step. These calls
preserve the emulated CPU through `hle_call_guest`. The state and clock owner
are released together on mission teardown and scripted-view transitions.

Stopping the clock alone is insufficient: a zero-duration update can still
apply input or dispatch an event that is already due. The checked source pass
[integrate_timestop.py](../scripts/integrate_timestop.py) therefore guards both
ordinary-flight callbacks through `5324A4` at `46868D` and `46873C`, and both
scheduled-event calls to `47A7DC` at `468698` and `468747`. It leaves input,
Escape handling and world rendering running. Skipped calls publish flags for
the generated caller's subsequent flag import, just like the existing camera
hooks. The pass validates all five expected sites (40 generated copies) and headers before writing,
is idempotent, and runs after the demo integration in `scripts/lift.sh`.

The simulation timestamp `509E90` and clock accumulator `52511C` stay fixed.
Time-based effects continue to render at that instant. Camera movement uses
`hle_ticks_ms()`, the independent host clock, so Space, Ctrl, WASD and mouse
look continue to work. Render copies and projection rebuilding remain the same
as ordinary free camera; aircraft transforms are not repositioned to simulate
freezing. The implementation adds no per-frame allocation and no second input
poll. It uses the existing portable guest-call boundary; Windows has not been
built or tested.

### Time-stop validation and recovery

The 2026-11-03 evidence is recorded in
[the time-stop report (reference)](HISTORICAL-REFERENCES.md#ref-e2471fdb5d32). Component tests cover
press/hold/release, attached and detached operation, Space/Ctrl movement while
frozen, HUD/FOV input, focus/pause transitions, recording exclusion, nested clock
ownership, mission cleanup and held-fire suppression. The integration test
checks complete/idempotent application and rejects an unknown seam/header
without modifying its fixture. The final build passed 103 CTests and the strict C11 camera-state check.

A private Mission 2 run used a copy of the normal 3200×2000 OpenGL configuration
(2× MSAA, 4× anisotropy, nearest sampling) and copied saves. The simulation clock
stayed at 13,960 milliseconds in nine observations from 31 through 47 seconds
of the probe, while the camera moved. The helicopter position, 25 observed
mission-object records, 97 mission-event records, ammunition counters and gates
were unchanged. These are read-only, non-atomic observations, not a claim to
have inspected every allocation. F2, Space, left Ctrl, mouse look, numpad 9 and
F3 were exercised through real private keyboard/mouse input. Captures visually
show vertical camera movement, the FOV change and complete HUD/crosshair/FPS
removal. Two stationary HUD-free 3200×2000 RGB captures, two seconds apart,
were pixel-identical, including visible traffic and a stopped impact effect.

After T resumed at 48 seconds, the clock advanced by 1,957 milliseconds by the
50-second observation; it did not catch up the frozen interval. A second freeze
followed by Escape/open, Escape/close and T/resume produced pause-owner counts
1, 2, 1 and 0. Game time remained fixed through the pause menu. All 28 actions
and 18 captures completed; the owned compositor and silent audio services
cleaned up with no native child remaining. Normal INI, CFG and campaign-save
hashes were unchanged. The ordinary shortcut resolves the tested executable.

The first probes exposed an important integration failure: T toggled, but the
main loop's unconditional resume drained its clock reference. The final
`45868B` guard fixes that path; an earlier hypothesis about `509E60` did not
explain the runtime failure. The failed runs remain local evidence, and no
per-input trace instrumentation remains in the final executable. Validation
is bounded to this Mission 2 scene. Other campaign effects, mission completion,
visible desktop hardware, full restart/save reload and Windows are not runtime
acceptance claims. Focus transitions and held-fire release have component
coverage.

The pre-change executable, settings and touched source files are retained under
`local/timestop-20261103/baseline/`. To compare an older build, use its preserved
executable with a private copy of its INI and saves; do not roll back the current
working tree wholesale because it also contains unrelated work. A source
rollback must remove this pass from `scripts/lift.sh`, remove its 40 wrappers
from a regenerated lift, and restore only this feature's camera/keyboard edits.
Normal INI and campaign saves are not rewritten by implementation or testing.

## Source and ownership

The preserved restoration sources are in the old project:
`g-police/mod/src/freecam/freecam.c`, `camera-math.h`, `hud.c`,
`watcom-freecam.S`, and `mod/src/display/display.c`. These remain read-only.

New files:

- `src/camera_tools_math.h`: original Q14 basis, yaw/pitch, normalized movement
  and exact C047 cotangent table.
- `src/camera_tools_state.h`: deterministic input/transition state without SDL,
  guest memory, allocation or polling.
- `src/camera_tools.c/.h`: explicit guest-memory adapter and public interface.
- `scripts/integrate_camera_tools.py`: checked, idempotent source integration
  for OEM SHA256 `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.

The camera owns one 44-byte guest render copy: position at +0, matrix at +12,
padding at +30, zero velocity at +32. Original position/matrix/velocity and
aircraft physics remain untouched. The process-owned copy is allocated once;
mission teardown drops all live pose validity. It does not retain pointers to
mission allocations. Q14 basis rows are right/up/forward, world Y is up, pitch
is bounded to ±89 degrees, coordinates to ±16777216, and elapsed movement to
100 ms per update. Diagonal movement has the same speed as single-axis movement.

## Main integration contract

All entry points run under the existing machine lock. Call configuration after
guest heap initialization:

```c
gp_camera_tools_configure(enabled, speed, sensitivity, invert_y,
                          hud_visible, fov_numpad);
```

In `gp_controls_apply`, after snapshot/generation handling and before aircraft
mouse-angle or strafe processing, pass the **same** sample and keyboard array:

```c
if (gp_camera_tools_input(&mask, keys, &sample, focused, generation)) {
    blocked = held;
    was_active = skip_ready = 0;
    remainder_x = remainder_y = 0;
    gp_wheel_reset(&wheel);
    gp_controls_strafe_menu();
    MEM32(output) = MEM32(0x50b028) = mask;
    sample.valid = 0;
    return;
}
```

Also call `gp_camera_tools_menu()` from the controls menu/focus reset path.
Do not call `gp_controls_menu()` from the suppression branch: it would rearm the
camera every flight sample. The adapter itself clears the original analog-input
scratch values and action mask when it owns input. The caller must skip its own
aircraft angle/strafe updates as shown. HUD and FOV tools work independently of
the imported mouse enable setting.

Add `src/camera_tools.c` to both the game and the controls test target. Run the
integrator after `integrate_controls.py` in the fresh-lift pipeline:

```sh
python3 scripts/integrate_camera_tools.py --exe "$exe"
```

The integrator verifies all expected aliases before writing any file. It
composes with the existing cockpit strafe wrapper rather than replacing it:

| Original call | Native insertion | Copies |
|---|---|---:|
| `43F6F3 -> 482318` | Substitute owned render-copy position/matrix/velocity while detached. | 1 |
| `458A85 -> 450400` | Skip the existing complete cockpit/strafe scope while detached. | 36 |
| `458B11`, `458B59`, `458BA8`, `458BC8 -> 44C7D8` | Optional HUD drawing, preserve pause navigation. | 144 |
| `458C2A -> 461B18` | Reset before mission teardown. | 36 |
| `469F62 -> 492610` | Reset after original camera initialization. | 6 |

The 223 substitutions touch current generated translation units 0039, 0050 and
0066. Skipped OEM calls explicitly publish local flags for the following
`RECOMP_FLAGS_IN()`; the inactive branches retain the original calls. Cockpit
return calls original `43EA78` with EAX=2, then `43EA44`; FOV writes the validated
camera focal field `541D28` and calls original `458E10` to rebuild projection.
These calls use `hle_call_guest`, preserving the full simulated CPU state.
Changing focal alone is insufficient: it changes culling without rebuilding
the projection matrix.

## Validation

The following passed on 2026-11-01 without running the game:

- `tests/camera_tools_state.c`, compiled with C11, `-Wall -Wextra -Werror`: 728
  Q14 pose round trips/orthogonal bases, normalized motion, yaw wrapping, pitch
  clamp/reversal, FOV integer rounding from 640 to 8192 pixels, detach/pause/
  focus/held-input/release/teardown state.
- The same test under AddressSanitizer and UndefinedBehaviorSanitizer. Leak
  checking was disabled because LeakSanitizer is unsupported in this sandbox;
  this pure test does not allocate memory.
- `tests/camera_tools.c`, linked against the existing real native HLE library:
  owned render copies; byte-identical aircraft input source; input consumption;
  HUD/pause guards; projection rebuild; cockpit-return ordering and EAX argument;
  release guard; teardown; full CPU/flags/x87/MMX/SSE preservation even when test
  callees deliberately clobber them. The three callees are test doubles, not
  the original game routines. SDL used dummy video/audio.
- `tests/test_camera_tools_integration.py`: complete/idempotent fixture; missing
  alias/header rejection without writes; disposable-copy integration of the
  actual existing lift with original files unchanged.
- C syntax check of all three disposable generated files after all 223
  substitutions, using the real generated function declarations.

The component test arrangement is: pure state target links `m` and includes `src`;
adapter target compiles its test plus `src/camera_tools.c`, includes `src` and
links `hle`; both use `-UNDEBUG`. Run the adapter with dummy SDL video/audio.
The Python integration test requires no runtime assets and never edits the
actual generated directory.

The bounded integration run above and later [hotkey checks](HOTKEYS-20261102.md)
cover detachment, movement, return, HUD/FPS and keypad FOV in the tested scenes.
Broader acceptance still includes F2 transitions while firing keys are held,
Q/E before and after camera use, F3 with all HUD layouts, focus reacquisition,
mission end/restart/save reload and progression across campaign scenarios.
Snapshot restoration of these new host-side tool variables
is not yet provided: saved snapshots remain tied to the executable/version and
camera tools should be reset or explicitly serialized by future snapshot work.

Windows remains documentation-only. This module uses portable fixed-width C
types and the shared input boundary; the current full native host's x87/compiler
and graphics requirements still govern any future Windows port.
