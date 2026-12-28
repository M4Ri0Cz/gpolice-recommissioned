# Native recording and playback

**26 December 2026 · Offline replay capture on Linux.** Normal playback needs no extra settings. On Windows, setting `GP_DEMO_FILM` fails immediately with a diagnostic about the Linux pipe and helper. The [film reader](../src/demo_film.c) accepts a `GPFILM 1` table through `GP_DEMO_FILM`. It validates the replay and the requested rows, writes emitted pictures to the named pipe `GP_DEMO_FILM_OUT` and requires a new file for `GP_DEMO_FILM_LOG`. `GP_DEMO_FILM_TRAFFIC=furthest` keeps an extended civilian population when the capture view changes. Unset these variables to resume ordinary play. The [synthetic fixture](../tests/demo_film.c) exercises both 1920 × 1080 and 3840 × 2160. Run `ctest --test-dir build -R native-demo-film --output-on-failure` after building the test target. Private journals, editing projects and finished recordings are excluded.

On Windows, the `windows-demo-journal-lifecycle` test uses the production
recorder, file storage and film implementation. Its synthetic camera
boundary fails if the ordinary journal lifecycle requests a film lens
change. The [I12-QA-01 handoff](WINDOWS-UPSTREAM-F9D396E.md#i12-qa-01--windows-journal-test-link)
records the build and verification.

**Controls update, 8 November 2026.** The native game now uses [Mouse and keyboard and Gamepad setup](CONTROL-SETUP.md). Debug shortcuts start unassigned. Key names and menu instructions below describe the earlier bindings used for the recorded feature checks.

Assign **Record demo** in the Debug controls section. Press the assigned input during flight to start recording from the current moment. Press it again to stop and save. Campaign objectives, advancement and saving continue normally. Closing, restarting or switching the mission finalizes the recording automatically.

<a id="recording-sign"></a>
**The recording sign, 17 December 2026.** Starting and stopping a recording now shows a small sign in the top left corner of the picture for two and a half seconds. Until then a start or stop in flight changed nothing on screen; only the pause screen and the terminal log said so.

| Sign | When |
| --- | --- |
| `RECORDING`, with a red mark | A recording has started |
| `SAVED RECORDING - 5.0 SECONDS` | It has stopped and the file is saved; the figure is the clip's length |
| `RECORDING STOPPED - NOTHING WAS RECORDED` | It was stopped before the game's clock moved on, for example started and stopped on the pause screen; no file is made |
| `WAIT FOR THIS MISSION TO START BEFORE RECORDING`, `CANNOT CREATE RECORDING FILE`, `CANNOT PRESERVE MISSION INPUT HISTORY` | The recording did not start |
| `RECORDING KEPT AS .PART AFTER STORAGE FAILURE` or another storage message | It stopped by itself because the disk failed or filled up |

The sign also shows on the pause screen and with the HUD hidden, and it disappears after the same time while paused or with time stopped. It marks the two moments only: while a recording runs on, flight shows nothing more, and the pause screen still says `RECORDING`. It never shows during playback, and it is not part of a recording, because a recording holds inputs and not pictures. There is no setting for it. A recording that ends with the mission is saved as before, but the game has usually left flight by then, so its sign may not be seen.

*How it works.* `sign()` in `src/demo_tools.c` sets the status text, as `status()` does, and notes the time. Only `gp_demo_tools_record_start` and `gp_demo_tools_record_close` call it, so every way a recording can start or end is covered by those two. `gp_demo_tools_sign(now)` returns the text for `GP_DEMO_SIGN_MS` (2,500 ms) and otherwise nothing; the clock is `hle_ticks_ms()`, the computer's own, which pause and time-stop do not hold. The time is noted after the file is written, so a slow disk does not shorten the sign. `recording_sign()` in `src/debug_tools_draw.c` draws it in the frame overlay, at the corner of the picture rather than of the centred 640 × 480 area, above the target display and clear of the FPS counter. It reads no game state and changes none. The strokes of the debug lettering, which the sign shares, are now never thinner than a pixel: at 640 × 480 parts of letters had fallen between pixels. From about 915 × 686 up nothing changes. Weapons of Justice already had its own: `REC 0:12` while recording, and a message at each end ([its guide (reference)](HISTORICAL-REFERENCES.md#ref-269989f00617)).

<a id="pause-replay-fault"></a>
**Repaired 17 December 2026: a recording made after a pause now plays.** You can pause as often as you like before and during a clip. The cause was in the recorder, which left out work the game still does around a pause; [what it was and how it is recorded now](#pauses-in-a-recording). A clip saved by an older build after a pause cannot be mended, because what it lacks was never written down: it can still stop with "Recording stopped: visibility input does not match simulation". Its other clips play as before.

*The note this replaces, from earlier that day:* a recording made after a pause may not play. If the mission was paused and resumed at any time before the clip, playback can stop with that message. In Mission 1 the build installed at 20:44 failed in two flights of two with a single pause before the clip; with a view change, the HUD hidden and shown, or a 20-second wait instead, it played to the end in two of two each. The sign did not cause it: that build has no sign. Until it is repaired, record in a mission you have not paused.

The old 80-second and 131,072-step limits have been removed. Files stream to disk;
there is no configured recording duration limit. Storage, filesystem capacity
and the original engine's own long-running limits still apply. “Unlimited” does
not mean that multi-day sessions have been tested. Pauses and T time-stop do not
add stationary wall-clock time to the recording.

This supersedes [the first restoration](DEMO-TOOLS-V1-20261103.md), whose restart
confirmation, recording isolation, file layout and bounded validation remain
historical evidence. The weapons editor and persistent campaign chooser are
covered by [DEBUG-TOOLS.md](DEBUG-TOOLS.md).

## Playing and navigating a recording

Start the recorded mission at its recorded difficulty and display size. Pause with Escape and use the assigned **Demo browser** input. Select a recording with Up/Down and press Enter. Opening the browser at the main menu shows the recordings and their mission numbers. Starting playback requires the matching mission to be loaded. Leaving playback returns through the original mission cleanup.

Playback initially hides the HUD, cockpit and FPS display, and removes the
original blinking DEMO label. It saves the prior HUD setting and restores it when
playback finishes. The small bottom bar is independent of HUD visibility.

| Control Setup action or input | Effect during playback |
| --- | --- |
| Demo play / pause or Time-stop | Pause or resume the recorded action while keeping the camera movable |
| Seek backward / Seek forward | Move five seconds |
| Seek to start / Seek to end | Go to the beginning or end of the clip |
| Hold Demo pointer | Give the mouse to the playback bar. Click a button, drag the timeline to scrub, or use the wheel to jog |
| Show demo bar | Show or hide the bar |
| Cycle demo view | Cycle the original camera views |
| Mouse movement | Look around independently of the recorded aircraft |
| Free camera, camera movement and Camera boost | Detach and move the spectator camera |
| Toggle HUD | Show or hide the HUD |
| Escape | Exit playback |

The pointer and camera share the same mouse sample. Release **Demo pointer** to return mouse look to the camera. Focus changes require releasing held inputs before using them again.

`[Demo] ShowControls=true` starts with the playback bar visible. **Show demo bar** and the bar’s close button change visibility for the session. Playback pauses on the final frame so the clip can be rewound. Rewinding rebuilds the mission, resets camera detachment and preserves the requested transport pause state.

Stop an active recording with **Record demo** before opening the weapons editor or playback browser. Playback transport bindings take effect during playback. [Binding contexts](CONTROL-SETUP.md)

## What was original and what is new

The OEM executable already contains hidden paused Record Demo and Play Demo
states, mission restart with a fixed random seed, timestamp/action records, an
input replay loop and five attract-mode demo resources. The original mission
loader, action dispatcher, physics/events and view functions remain in use.

The Linux recordings browser, continuous mission history, start/stop recording
without restarting, streaming version-2 format, 64-bit timeline, rewind/seek,
playback bar, spectator mouse controls, animation-tick journaling, semantic
camera/visibility-decision capture, HUD policy and safe file publication are
**new native-port work**.
They were not hidden finished interfaces recovered
from the original executable. The prior native Record confirmation has been
removed because recording no longer restarts. The new code replaces the old
`demo.rec` file assumptions and extends input capture for native mouse/strafe.
Raw OEM `demo.rec` files are not imported. Shipped attract demos retain their
original menu-idle path, time cutoff and separate bounded-resource reader.
Since 28 November 2026 they also retain the original civilian contact rules,
independently of the setting used by player recordings.
[Attract repair and verification (reference)](HISTORICAL-REFERENCES.md#ref-20f53402de77).
On 8 December 2026 that original path was found to depend on the host frame
rate and on the display settings, because it journals none of the render-side
inputs listed below. [Findings and options](ATTRACT-PLAYBACK-20261208.md#prior-work-the-ports-own-demo-player).

## World effects and replay timing, 4 December 2026

New recordings use version 2 layout revision 6 *(since 17 December 2026 [revision 7](#pauses-in-a-recording), which keeps everything described here)*. Choose **Record demo** during flight, stop it with the same control, then open the browser in the recorded mission at its original difficulty and display size. The selected saves directory still owns the `demos/` subdirectory. The repair adds no binding or INI option.

In Mission 8 the first live world draw added eleven map effects to the animation list. The second recorded animation tick queried 33 members. A fast seek on the old player queried only 22. In Mission 16 both linked shape effects and particle effects contributed to the list. The renderer first requests those effects in the original world walk at `0x47AD9C` and `0x47AEF2`. A seek can process many steps before the spectator draws the world again.

`scripts/integrate_demo_tools.py` brackets those two factory calls. The recorder saves their inputs in execution order. The player invokes the same original factories from the journal and skips their duplicate calls in the spectator draw. Simulation and animation visibility checks still consume every recorded site in order. The frame phase at `0x509EA0` also belongs to the recorded simulation. The attachment update at `0x44658C` uses it to decide whether to advance the visual random generator. The player restores the spectator phase after each event.

Mission 28 exposed a separate vehicle construction error. The call at `0x4097A9` builds mounted equipment before the parent initializes allegiance at `0x409973`. A fresh allocation produced class 5 with a 100 ms interval. Reusing the allocation produced class 24 with a 500 ms interval. The first turret was due at 521 ms in the original flight and at 921 ms during replay. The constructor now supplies the fresh-allocation value of zero for that early attachment choice. Its later assignment still uses the mission descriptor. An existing revision-5 Mission 28 clip and a newly recorded revision-6 clip both finished with zero state differences in the private 64-bit check.

Revision-5 files retain their original inputs. Playback derives their alternating frame phase from the recorded outer ticks. These files omit the recipes for effects created while drawing. A clip whose reconstruction needs an omitted effect can still stop at the visibility check. The browser reports the mismatch. A fresh recording with revision 6 includes those events. The preceding release accepts revision 5 for version-2 files and rejects revision 6 at its header check. Keep new recordings in their saves directory when rolling back and use the revision-6 player to open them. Version-1 recordings retain the earlier action protocol.

Twenty private recordings across Missions 1, 4, 8, 16 and 28 covered both architectures and both register conventions. Each recording ran on the repaired global-register control and the release for that architecture. All forty playbacks reached the final frame with zero state differences. Both independent captures from each player had identical RGB bytes within the corresponding comparison. Four older Mission 1 and Mission 4 recordings also matched the installed player’s final frames. [Per-recording diagnostics and RGB hashes (reference)](HISTORICAL-REFERENCES.md#ref-83eccd9a7b48) · [Builds, controls and verification (reference)](HISTORICAL-REFERENCES.md#ref-0666e0e633e1).

<a id="pauses-in-a-recording"></a>
## Pauses in a recording, 17 December 2026

Playback repeats a mission step by step from its start, so every step that changes anything must be in the journal. Until this change the recorder wrote nothing while the original's pause flag (`0x532494`) was set. That was right for the long stretch in which nothing moves, and wrong at both ends of it:

- **Entering.** The live runner (`0x4684A0`) reads the input, sees the pause key, sets the flag, and then still runs the action callback and the simulation for that step. Events run and traffic moves on; only the player's aircraft (`0x4460B0`) stands still, because it checks the flag. The recorder had captured the step but dropped it at the end, because by then the flag was set.
- **Resuming.** The pause menu (`0x465D70`) clears the flag in the middle of a step, after the recorder had looked at it. The rest of that step runs in flight and was not recorded, while the animation tick that follows it was. In both failing clips of 17 December that is the one tick in some seven thousand with no step at its time, at 12,373 ms and 12,388 ms.
- **In between.** A paused step repeats the one before it and changes nothing, with three exceptions: the clock may move on by a moment before it freezes, a key may change on the pause screen, and drawing may queue an event that is due. World effects and scans that complete while the pause screen is drawn were left out too.

One lost step leaves the gameplay random generator one draw behind, and traffic then decides differently. The first visibility question asked in another order stops playback, which is the message the player saw.

**What is recorded now.** The step that enters a pause, the step that resumes, and a paused step that falls under one of the three exceptions. Every other paused step is left out, so a pause adds a handful of steps however long it lasts: two, plus one for each key change. Each step says whether it was simulated paused, and playback sets the flag for exactly that step. The menu that ends a mission holds the same flag (with `0x532464` at 2); recordings still end before it. Animation ticks are not recorded while paused, because the original returns from them at once.

**The slide's timer.** Sliding sideways (the strafe keys) is this port's own addition and advances every 20 ms on a timer of its own, in `src/controls_strafe.c`. A pause clears it, and so do time-stop, a lost focus and the free camera. It starts when the opening sequence hands over control. Playback can reach that point one step later than the flight did (10,523 ms against 10,507 ms in a traced pair; why is not known). From then on the two timers were out of phase, and the first slide moved the aircraft differently. On the build of 21:46 that happened in two flights of two that slide **without any pause**, so this was a second, older fault. Every step now carries the timer, and playback uses the recorded one.

**Files.** This is layout revision 7: two bytes in each step, in space earlier revisions left at zero ([format](#format-persistence-and-errors)). The player reads revisions 5, 6 and 7 and plays the older two exactly as before. Builds older than this one refuse revision 7 at the header and do not list it, so keep new recordings if you go back to one.

**Where the code is.** `src/demo_tools.c`: `capture` and `mission_over` (what may be recorded), `step_due` and `gp_demo_tools_record_write` (which paused steps count), `gp_demo_tools_simulation_begin` (a step that enters or leaves the pause), and the step loop in `gp_demo_tools_frame`. `src/controls_strafe.c`: `gp_controls_strafe_record_timer` and `gp_controls_strafe_replay_timer`. The seams in the generated code are unchanged.

**Limits.** Time-stop is recorded as before: the game skips its steps, and nothing is written for them. A clip that an older build saved with a lost step or a slide out of phase stays as it is. Missions other than the first, a pad and a pause while time is stopped have not been flown with this change.

**Checks.** In Mission 1, 30 flights on x86-64 and 21 on i686, with up to several pauses before or during the clip, keys held into the pause, slides and time-stop, each played to the end with no state difference. Revision-6 clips from the player before this change also play. The [record](DEVELOPMENT.md#pause-replay-20261217) has the table, the builds and the commands.

## How an in-flight start is reconstructed

An input recording cannot safely begin at an arbitrary moment by storing only
future keys: all earlier events, vehicles and random state matter. Rather than
serializing process pointers or host resources, `src/demo_tools.c` keeps a
private temporary input journal from the start of each ordinary mission. R marks
the clip's starting time and copies the preceding journal into its new file.
Playback reconstructs that preceding history before presenting the chosen clip.
Stopping R marks its end; the background journal continues, allowing several
clips from the same flight. Ordinary recording never sets the OEM demo/cheat
flags, changes ammunition rules, or acquires the campaign progression guard.

The temporary journal is an exclusively created, immediately unlinked file in
the save overlay's `demos/` directory. Its open handle owns its lifetime; mission
cleanup or process exit releases it. It grows with mission duration even when
no recording is active. Each action, scan, animation tick or visibility-query
chunk costs 288 bytes. Actual growth depends on the combined input, animation and
query-event rates; the validated sample used about 9.96 MB for 106.699 seconds
of mission history. A saved clip also includes its required preceding history. Starting
a late clip copies that history synchronously and can briefly stall a very long
mission. RAM use is bounded to small buffers, rather than the length of the file.

The integrator captures after original input processing and before action
handling, then writes after simulation. The mission entry seam begins a new
journal; the common mission teardown finalizes recording before destroying its
state. A recording ending with no new journaled action/event creates no empty clip.
Since 17 December 2026 neither does one that holds steps but no time, which the
pause screen can produce.

## Streaming playback and ownership

The browser validates the file header and exact length before selection. The
reader enforces mission, difficulty and original render dimensions. Use the same
aircraft/loadout, assets and native control settings as the recording: the file
does not establish compatibility across all loadouts, builds or settings.

For native playback, `gp_demo_tools_frame` replaces the original input-runner
entry at `0x4684a0`. It polls physical input once per rendered frame for spectator
and transport controls, then dispatches recorded steps through the original
action callback and event simulation (`0x47a7dc`). Recorded heading/pitch,
strafe, ammunition, gameplay options and targeting state precede each simulation
step. Original traffic/simulation logic also consumes preceding render outputs:
the semantic camera position/matrix, eye-camera position, current view and
visibility decisions. Camera inputs are installed for each action or scan event.
The recorded camera blocks and view are scoped to simulation; the spectator's
camera/view globals and associated OEM camera configuration are saved and restored
around that work. Two view fields and two complete nine-word camera-configuration
blocks preserve the state before the action callback and its state afterward,
captured by `gp_demo_tools_simulation_begin` before simulation. Playback installs
each view and its configuration block at the corresponding boundary, including
automatic opening-sequence view changes. The original visual
random generator also feeds simulation, so its recorded pre-step state is restored.
The gameplay random generator remains unforced, and its result is checked. The
original clock accessor uses recorded time during playback; camera movement
uses the independent host clock. Catch-up work has a per-frame budget, keeping
input and drawing responsive during a seek. Reader offsets and timeline fields
are 64-bit. Backward seeking requests the original mission restart and rebuilds
from the start; forward seeking advances the same reader.

The configuration blocks are simulation inputs, not merely spectator values to
save and restore. Original routine `0x44a638` evolves camera distance `0x531150`
inside simulation and changes view once the opening has run for four seconds
and that distance falls below 250. An earlier private candidate restored the
spectator configuration without installing the recorded simulation configuration,
discarding this evolving state. The current layout carries both complete
configuration blocks, including the full fixed-point words at `0x531224` and
`0x531228`; preserving only their upper 16 bits is insufficient.

Original routine `0x402038` also runs once per drawn frame, outside the input/event
runner. It turns vehicle matrices that traffic AI reads later, and animation
expiry can invoke callbacks. Revision 5 records each of these ticks as a type-3
event and replays it in its original file order alongside actions and scans.
The live outer-frame tick is suppressed during version-2 playback, including
seeks, so a different spectator/render cadence cannot add ticks. Paused playback
does not advance these recorded animations. Preserving callback and same-time
event order is part of the replay contract, not merely animation presentation.

The old HUD also performs target acquisition and scan completion. Playback skips
that live scanning routine, even if F3 temporarily reveals the HUD, to prevent
spectator aiming from changing mission events. Capture records scan completions
as separate event records; replay resolves their mission-object IDs and invokes
the original mark-scanned and mission-trigger routines at the recorded time.
Normal action records restore the recorded target and flags. Objects without
mission IDs use a tagged, bounded scan-list ordinal; that fallback relies on
deterministic object-list ordering and is checked during resolution. A missing
target pauses with an error rather than guessing or loading a stored pointer.
Real-game scan objectives still need broader mission/device acceptance.

Visibility capture records the decisions actually read by original simulation,
through 54 original read sites in `integrate_demo_tools.py`. The original 51
address-sorted site numbers stay unchanged; revision 5 appends animation/expiry
sites `0x401f5a`, `0x40209a` and `0x402db6` as IDs 51–53.
`gp_demo_tools_visibility` is active only inside action/simulation, recorded
scan or animation callbacks. Each query records its site number and returned visibility bit;
rendering and HUD reads outside that scope remain untouched. Type-2 chunks precede
the corresponding action/scan/animation record, and no chunks are emitted if it made no
queries. The bound is 65,536 queries per action/simulation step, scan or animation event,
requiring at most 64 KB of tokens per sequence. This is a per-step safety bound,
not a recording duration limit.

Playback validates chunk completeness and the exact read-site sequence and query
count, then substitutes only the read result's low bit. Other returned flag bits
are preserved, and no object flags are overwritten. Unknown sites, missing/extra
queries or changed order pause playback with a diagnostic; they are not silently
accepted. If a mismatch is discovered after an action has executed, a failure
latch prevents K or T from replaying that already-consumed action. A subsequent
seek first rebuilds the original mission state; Escape can leave playback.
Site numbering is a file-format contract and must not be reordered.

The [shadow orientation correction](SHADOW-ORIENTATION-20261103.md) changes the
live decision at animation/expiry IDs 51–53 only. When enhanced shadows are on,
a catalogued vehicle within the selected render-camera distance can animate
despite its real visibility bit being clear. `gp_demo_tools_animation_visibility`
applies that policy before the existing journal captures the bit. Replay bypasses
the policy and its lazy-transform refresh, then consumes the recorded decision.
Changing the spectator view or F4 during playback therefore cannot choose a
different animation branch. No site IDs, record sizes or revision numbers change;
older revision-5 recordings retain their original decisions. Rendering visibility
flags and the other 51 simulation queries are untouched by this policy.
An earlier development experiment captured whole spatial-list bitmaps, but private
runtime checks found temporary rendering effects changed that list despite matching
gameplay random state. That rejected design is not the current capture contract.

Playback saves the campaign selection, continuation, relevant options and
ammunition, then owns the original progression guard through result cleanup.
Actual mission completion/failure during playback is routed to the original
state-12 demo cleanup. Intentional loading/rewind keeps the reader; a real mission
exit releases it. Frontend return restores the saved campaign state. That
isolation applies only to playback. Recording a real campaign flight preserves
its actual progress and saves, even with level selection subsequently disabled.

The file does not contain a video or complete world-state snapshot. Diagnostic
comparisons cover random-state words, aircraft heading/pitch and cached player
position. They do not prove every object or presentation effect is identical.
A `[demo] Replay state differs` message is a real validation failure to investigate,
not a reason to describe the replay as exact.

## Format, persistence and errors

Version 2 uses magic `GPNDEMO2`, a 256-byte header and 288-byte records, all integer
fields explicitly little-endian (camera bytes retain the original x86 layout).
The 32-bit header field at offset 28 was **layout revision 5** in the November build and **6** for new recordings from 4 December 2026. It is **7** for new recordings as of 17 December 2026. The header holds
mission/difficulty/render dimensions, 64-bit record count, clip start index/time,
end time, initial gameplay options, initial view and ammunition. The count includes
actions, scans, animation ticks, visibility chunks and, from revision 6, world-effect records.

Revision 7 adds two bytes to record types 0, 1 and 3. Any other value stops playback as an invalid record. In revisions 5 and 6 the bytes are not read. The header and record sizes are unchanged, and so is everything below.

| Byte | Holds | Values |
| --- | --- | --- |
| 265 | Whether the step was simulated with the pause flag set | 0, 1 |
| 266 | The slide's timer before the step, in milliseconds towards its next 20 ms update; only type 0 uses it | 0–19, or 255 when no slide state is left |

Revision 6 stores the recorded frame phase at byte 264 in each semantic record. Valid values are 0 and 1. Type-2 visibility chunks own their full payload and retain their earlier layout. The two world-effect record types use the preceding stream timestamp for ordering and carry the original factory clock separately at byte 76. A render can run between simulation steps.

| Field | Type 4, particle factory | Type 5, linked shape factory |
| --- | --- | --- |
| 40–51 | Original position, three signed coordinates | Original position |
| 52–63 | Emission position | Reserved |
| 64–75 | Packed effect descriptor, orientation axis and angle | Packed descriptor |
| 80–107 | Reserved | Two endpoints and the original scalar segment parameter |
| 108–115 | Reserved | OEM shape ID and rotation word |
| 264 | Recorded frame phase | Recorded frame phase |

The shape ID is checked against the pinned OEM resource index. The recorder resolves the live handle through the original reverse lookup at `0x471450` and verifies the round trip. Playback uses `0x4714B4` to obtain the handle in the current mission. Only coordinates, scalar parameters and the resource ID cross the file boundary. A missing shape stops playback. Reproduce the shape membership check with `python3 scripts/demo_shape_ids.py local/oem-v1.19.2-game-data/RES.RDI --check`.

Type 0 is an ordinary action, type 1 a scan-completion event and type 3 an original
`0x402038` animation tick. Their common
fields include the original 32-bit clock, action mask, heading/pitch, strafe
direction, random-state diagnostics, comparison hash, event type at offset 28,
extended 64-bit time, ammunition, gameplay options and target identity/flags.
The 30-byte semantic camera is at offset 128. The 12-byte eye-camera position
from `0x509464` is at offset 172. Offset 188 stores the pre-action view, and offset
184 stores the post-action/pre-simulation view. Playback sets 188 before the
original action callback, then 184 before simulation; both view fields accept
values 0–7. Offset 192 holds nine 32-bit pre-action camera-configuration words;
offset 228 holds nine post-action/pre-simulation words. Their order follows
`view_words` in `src/demo_tools.c`: `0x53116c`, `0x53117c`, `0x531150`, `0x509444`,
`0x509458`, `0x531240`, `0x531224`, `0x531228`, `0x50944c`. All are full words,
including the fixed-point fields. Playback installs each block alongside its
view and afterward restores the spectator view, camera blocks and all nine
spectator configuration words.

Type 2 carries visibility queries: starting query index at offset 8, total query
count at offset 12 and up to 248 one-byte tokens at offset 40. A token is
`(site << 1) | visible`, with site IDs 0–53 and visible 0 or 1. Successive chunks
belong only to the following action, scan or animation event; they are emitted for every
step that has queries. Chunk boundaries, total count, token sites and complete
ordering are checked before use. The simulation must consume exactly the recorded
site sequence and count. Visibility records retain the common timestamp fields.
Extended time carries 32-bit clock wrap; the reader requires its low word to match
the raw game clock.
Record timestamps must be monotonic and within the declared end. Invalid records
pause playback with a log message rather than reading outside the file or
repeatedly retrying on every rendered frame. Escape still exits.

Earlier private version-2 development layouts are rejected rather than interpreted
as one of the supported layouts. This includes the rejected spatial-bitmap layout and the
private layouts with incomplete camera/view-state capture.
Revision-4 recordings lack the animation-tick ordering required by revision 5.
Published version-1 native recordings remain readable with their original
initialization contract. Their smaller format cannot acquire the newer capture
fields. Native files are streamed and validated without imposing the previous time/count cap;
shipped archive streams still have their original 4,096-record boundary.

Files live under the active save overlay: normally `local/play-saves/demos/`.
Names contain mission, local date/time and a collision suffix. Recording creates
an exclusive `.gpd.part`, writes only complete records, updates the header,
flushes and synchronizes, then publishes a unique `.gpd` without replacing an
existing file. Normal mission close/restart/switch follows that same finalization.
A storage failure keeps recoverable data as `.part` where possible and logs the
reason; interrupted/partial files are not listed in the browser. A force-killed
process cannot promise automatic finalization. No assets or existing saves are
replaced and no recordings are uploaded.

The browser caches at most 256 validated names, newest filenames first, refreshing
when opened or after a successful save. This is a browser capacity, not a recording
duration limit. The implementation uses POSIX directory, exclusive-file,
unlinked-temporary-file, 64-bit seek, truncate, synchronization and hard-link
publication operations. A future Windows port needs equivalent checked lifecycle
and no-overwrite semantics; Linux testing does not establish Windows support.

## Validation and recovery

Current implementation validation is recorded in
[the transport evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53). The earlier
[campaign/demo report (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050) validates the first
restart-based version, not this streaming transport. Unit tests exercise long
streams, clips, wrap, malformed files, lifecycle, ownership, semantic camera/view
scoping, both complete view/configuration boundaries, visibility-query/chunk
validation, failure-latch recovery and transport input; private gameplay checks
must separately exercise the rendered user path. See [TESTING.md](TESTING.md) for
the procedure and honest boundaries.

The private revision-4 investigation replayed a 91-second recording on its first
pass but failed direct rewind. Tracing found a stopped car with a different
orientation at 32.620 seconds, seven extra gameplay random calls at 51.702 seconds and a later
visibility-query failure at 56.213 seconds. This led to journaling the outer
animation tick. That earlier failure remains in the evidence history.

The final revision-5 executable passed all 104 CTests and focused address/undefined
behavior sanitizer checks. A private Mission 2 run recorded a 91.012-second clip
while flying, stopped recording without pausing or restarting, and replayed through
the end without a comparison-hash or visibility-query failure. Its 106.699-second
journal, including 15.687 seconds of preroll, contains 34,572 records and occupies
9,956,992 bytes. This is a measured sample, not a fixed storage rate.

A second private run checked the bar's mouse pause and timeline drag, keyboard
play/pause, Home/End, backward seeks, and a direct five-second rewind from the end
followed by returning to the end. No replay difference was logged. While playback
was paused, the simulation clock and player position stayed identical as detached
camera movement and mouse look visibly changed the view. Inspected captures show
the HUD, cockpit, FPS and old DEMO label absent, and H hiding the bar independently.
Escape returned to the front end and restored the campaign guard. Exact build
identity, captures, observations and cleanup are recorded in
[the dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53).

A third run started recording during flight, then used the original Quit Mission
confirmation without stopping recording manually. Mission cleanup published the
6.042-second clip as a valid `.gpd`, left no `.part`, and returned to the front end
with normal campaign continuation. All three final runs cleaned up their owned
game/compositor/audio processes. Restart and switch use the same teardown seam
and have lifecycle test coverage; each menu route was not separately exercised
in the final private runtime checks.

These runs used a private offscreen 3200×2000 display, 2× MSAA, disposable copied
saves and hardware-free silent audio. The normal INI, saved keyboard controls and
campaign save remained unchanged. This is bounded Mission 2 runtime validation;
it does not establish every mission/objective, full world-state equality, real
controller capture, audible playback or Windows behavior. LeakSanitizer could
not run under the sandbox's process tracing restrictions; the address and
undefined-behavior checks passed with leak checking disabled.

The previous executable, settings/saves and adapter sources are preserved under
`local/demo-transport-20261103/baseline/`. Restore only the relevant executable or
reviewed source changes when comparing; retain newer player saves, settings and
recordings. The previous executable cannot read version-2 files. Regeneration
must run the guarded demo integrator from `scripts/lift.sh`; hand edits to lifted
source are not the maintained implementation.

## Required follow-ups

**When controller/joystick support improves, revisit capture behavior.** Check
analog axes, calibration, mode, dead zones, throttle, button mapping and timing;
verify every input reaches capture before simulation and compare real-device
record/replay. Do not assume this keyboard/mouse/strafe stream already captures
future controller behavior. A changed input contract requires a format revision.

**When menus improve, add a visible Demo Playback option.** It should browse
recordings and load the correct mission/difficulty/loadout directly, replacing
the current manual matching-mission/P workflow. These are documentation follow-ups,
not scheduled tasks or claims that those future features are already present.
