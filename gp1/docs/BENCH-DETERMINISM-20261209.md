# Repeatable benchmark flights: mission start, game clock and CPU placement · 9 December 2026

**Status.** This is an investigation report. It also records three changes to the benchmark tools, which take effect only when their environment variables or commands are used. Ordinary play is unchanged.

* The routes now start timing only after Mission 1 has finished starting.
* The shadow benchmark script checks for that, and can re-analyse flights recorded on the old routes.
* An experimental fixed game clock, `GP_BENCH_STEP_MS`, makes two flights of the same player draw the same world frame for frame.

No new before/after series has been run with these changes; the user asked for that to wait. Builds, commands and inputs are in the [development record](DEVELOPMENT.md#bench-determinism). The general benchmark formats are in [T43-BENCHMARK.md (reference)](HISTORICAL-REFERENCES.md#ref-f7ac1a803736).

Each finding is labelled by how it is known:

* **Observed:** measured in a game run, with the run named.
* **Static:** read from the lifted code in `generated/` without running it.
* **Lead:** a plausible explanation that no experiment has tested.

## Deadline-safe pacing — 13 December 2026

The benchmark-only `GP_BENCH_PACE_MS` wait now checks whether a newly sampled
performance counter has reached its deadline before subtracting unsigned
values. A 1 ms sleep can wake after the deadline; the old subtraction could
wrap and keep sleeping. This correction retains the final sub-2-ms spin, first
and late-frame handling and nominal deadline update. `GP_BENCH_STEP_MS`, the
simulation clock and environment validation are unchanged. PACE still requires
STEP. With PACE Off or a non-game frame, no pacing counter is read and no wait
is introduced; ordinary STEP Off / PACE Off play is unchanged.

The small production `pace()` implementation is included from `src/bench_pace.inc`
so `tests/bench_pace.c` exercises the same function with scripted clock values.
Nine cases cover a sleep overshoot, before/exactly-at/after deadline, final short
spin, first/late/exact-next entry and disabled/non-game paths. The original loop
fails the same negative control by trying to sleep again after the deadline.
Use the configured Windows builds from the root [build guide](../../BUILDING.md):

```powershell
cmake --build build/windows-debug --target windows-bench-pace --parallel 1
ctest --test-dir build/windows-debug -R "^windows-bench-pace$" --output-on-failure --parallel 1
cmake --build build/windows-release --target windows-bench-pace --parallel 1
ctest --test-dir build/windows-release -R "^windows-bench-pace$" --output-on-failure --parallel 1
```

Windows technical and gameplay acceptance of this implementation was reported
by the project owner. Its focused Debug/Release tests passed, and a prior private
STEP 14 ms / PACE 14 ms mission 9 route completed with all 128 captures and normal
shutdown. Readbacks/file I/O can exceed the nominal frame budget: PACE does not
guarantee real-time simulation under every load. These are functionality checks,
not completed-GPU throughput measurements. No gameplay was repeated for public
integration preparation, no Linux runtime validation is claimed, and this fix
does not resolve unrelated renderer stability findings. The earlier experiments
below keep their original dates and scope.

## Summary

The stage 3 shadow flights of 8 December varied by up to 38 % in the city-turn section between flights of the same player. Three separate causes were found.

1. **The routes timed the mission start.** The `city-turn` section began while Mission 1 was still starting. In every flight its first part was roughly 900–1,900 frames that drew no city, then a single frame of 3.5–4.9 seconds while the city loaded. Only the last 6–7 seconds were flight. The length of that one frame alone made flights "slow" or "fast". The routes now wait for the city (below), and the 8 December flights were re-analysed from the end of the load ([corrected results](SHADOW-BATCHING-20261208.md#correction-9-december-2026)).
2. **Each flight simulates a different world.** The game advances its simulation from the real clock, one step per drawn frame, and draws random numbers in per-frame work. A different frame rate gives different traffic, so later sections draw different amounts of city. With `GP_BENCH_STEP_MS`, the game clock advances by a fixed amount at every presented frame. Two flights of one player then drew identical work on every frame of the route, on both architectures.
3. **Where the process runs on the CPU.** With identical work, two unpinned flights still differed by a steady 3–8 % (i686) or about 4 % (x86-64 city-turn). Pinned to one of the workstation CPU's two core clusters, matching flights agreed within 0.0–0.8 % in the city sections and 0.9–2.2 % in the ground view.

<a id="mission-start"></a>

## 1. The mission start inside timed sections

**Observed**, all 48 matrix flights of 8 December (`.local/shadow-batch-20261208/matrix`) and the frame logs of the T43 field runs of 6 December.

From the first gameplay frame, Mission 1 shows its start view with the city drawn for about 6 seconds. Then about 4 seconds of frames follow that draw no city: 22–30 renderer draws each, at about 1,900–2,500 frames a second on the workstation. On the full OpenGL 3.2 renderer one frame of 3.5–4.9 seconds follows, the first full city frame. Flight frames of 1,000–2,000 draws follow. Between the start view and the flight, the game's resident memory grew by about 540 MB.

The old routes slept 9 seconds after the first gameplay frames and then started `city-turn`. That section therefore held the empty frames, the long frame and the start of flight. The frames-over-time figure counted all of them, so `city-turn` FPS depended mostly on how long the load took. The load took about 3.5–3.8 seconds in some flights and 4.7–4.9 seconds in others, regardless of player.

On the T43, the 6 December field runs show no frame over a second, but `city-turn` opened with 66–70 frames that drew no city. In run 01 (`gp1-01-base`), leaving those frames out lowers `city-turn` from 29.01 to 25.74 FPS. Comparisons inside one T43 run set were like for like, but the absolute `city-turn` figures from before 9 December are high by roughly that amount. The T43 summary script ([bench-summary.py (reference)](HISTORICAL-REFERENCES.md#ref-972919effdf1)) still averages whole sections. The rerouted `city-turn` sections it reads from future runs need no change.

**The fix.** Two new route commands in [bench_input.c](../src/bench_input.c):

| Command | Finishes when | Default timeout |
| --- | --- | --- |
| `until-no-world DRAWS [TIMEOUT_MS]` | a gameplay frame issues fewer than DRAWS renderer draws | 120,000 ms |
| `until-world DRAWS [HOLD_MS [TIMEOUT_MS]]` | consecutive gameplay frames have each issued at least DRAWS draws for HOLD_MS (default 1,000) | 120,000 ms |

The hold starts at the first such frame, so a long load frame only starts the count. A timeout logs `[bench] step N timed out` and closes the game, as the other wait commands do. The draw count is read from the renderer's own counters whether or not a frame log is written.

Both [shadow-mission1.txt](../bench/shadow-mission1.txt) and [t43-mission1.txt](../bench/t43-mission1.txt) now replace `sleep 9000` with:

```
section intro          # original mission-start view: about 6 s with the city drawn
until-no-world 100 60000
section load           # frames without the city, then the city loads
until-world 100 1000 120000
section city-turn
```

The threshold of 100 draws sits between the empty frames and the city view where the flight starts. The empty frames drew at most 30 draws on the workstation and 21 in the T43 field logs. The T43's `city-turn` frames after them drew at least 234, and the workstation's at least 1,000. Later views can fall below 100 (the T43's sky view drew 84), which is why the waits are used only at the mission start. The turn now starts after the load, so every flight turns for the same 12 seconds of flight. Before, part of the turn was spent loading.

**Checks in the shadow benchmark script.** [bench_shadows.py](../scripts/bench_shadows.py) records, for every section, the frames that draw fewer than 100 draws and the longest frame. A flight now fails if any timed section holds a frame of a second or more, or if the first timed section opens with frames that draw no city. Later frames without the city are counted but allowed, because some views face the sky or a wall: the T43 route's `forward` section drew 800 such frames on the workstation.

`bench_shadows.py summary DIR --after-load` re-reads each flight's frame log and drops every frame up to the point where the world has been drawn for one second after the empty frames. This is the same point the new routes wait for. It writes `summary-after-load.json` and `.md` beside the original summary. The summary tables now also list every flight's FPS.

<a id="time-sources"></a>

## 2. Where time enters the simulation

**Static**, from `generated/recomp_0082.c`, `recomp_0065.c` and `recomp_0050.c`, with import names read from the prepared image's import records.

| Source | Where | What it drives |
| --- | --- | --- |
| `timeGetTime` | Four calls, all in the timer module `0x4823B0`–`0x482540` | The game clock |
| `timeSetEvent`, 10 ms | `0x482440`, callback `0x482610` on a host timer thread | One software timer: a countdown at `0x53B8E4` |
| `GetTickCount` | `0x45898B`, `0x4589E3` in the main loop; `0x4D8BEB`, `0x4D8F1A` | The original FPS counter (below); the last two were not traced |
| `timeSetEvent` elsewhere, `CreateThread` | `0x4DB836`, `0x4EAD5E`; `0x4A7612`, `0x4A7B70`, `0x4F5230` | Not traced; outside the game's own timer module |

**The game clock**, `0x482540`, is called from 29 places. If the pause count at `0x525120` is zero, it adds the time since its last `timeGetTime` reading (kept at `0x53B8E8`) to an accumulator at `0x52511C`, and returns the accumulator. `0x4823B0` starts the module, `0x4824D0` resets the clock to zero, and `0x482514` ends a pause. The port's own demo recordings already replace this clock through the `gp_demo_tools_clock` seam.

**The scheduler.** Once per drawn frame, `0x4684A0` sets the target time `0x50AFE0` to the game clock. In ordinary play (`0x468657`), while the simulation clock `0x509E90` is at least 32 ms behind the target, it advances it by 16 ms and runs a step: input `[0x5324A0]`, step `[0x5324A4]`, then `0x47A7DC`. It then runs one final step that sets the simulation clock to the target exactly. At 150 frames a second that is one step of about 6.7 ms per drawn frame, so the length of every step follows the host's frame time. The animation tick `0x402038` and other per-frame work draw from the gameplay random generator once per drawn frame ([playback findings](ATTRACT-PLAYBACK-20261208.md#where-the-frame-rate-enters)). Both make the world depend on the frame rate.

**The 10 ms timer thread** walks a list of software timers at `0x52512C`. Only one is registered, by `0x4826FC` (called from `0x457C73`): 100 ticks a second, counting down `0x53B8E4`. That countdown is set at `0x4518A1` and `0x45877A` together with state `0x532464 = 2`. When it reaches zero in that state, the main loop at `0x45880C` ends the mission with exit code 6. `0x467394` formats it for display. **Lead:** a mission time limit or a timed mission ending. It runs on real time even with the fixed clock below. Mission 1's route did not reach it.

**The original FPS counter.** At `0x458985`–`0x4589EA` the main loop counts its own iterations (`0x509EA8`) and adds the `GetTickCount` time since its last reading (`0x53194C`) to `0x509EAC`. Once that reaches 1,000 ms, it stores frames × a constant ÷ elapsed milliseconds as a float at `0x509EA4` and starts again. The only reader is `0x44C8DF`, which formats the value into text when the debug flag `0x509638` is set. The counter does not affect gameplay.

| | Original counter | Port FPS overlay ([fps_overlay.c](../src/render/fps_overlay.c)) | Frame log ([bench_input.c](../src/bench_input.c)) |
| --- | --- | --- | --- |
| Clock | `GetTickCount`: whole milliseconds. Windows usually advances it every 10–16 ms; the port reads `CLOCK_MONOTONIC` to the millisecond. | The renderer's present timestamps, nanoseconds | SDL's performance counter, at every swap |
| Counts | Main-loop passes | Presented gameplay frames | Every presented frame, one row each |
| Window | At least 1,000 ms, then restarts | At least 500 ms; restarts after a 1.5 s gap and outside gameplay | None: each frame's interval, work, throttle and swap time |
| Excludes menus, films, loading, pause | No | Yes | Labels them (`phase`, `movie`, `section`) |
| Shown | Only with a debug flag | **Options → Graphics Setup → More → Display FPS** (`[Overlay] ShowFPS`) | Written to a file for analysis |

The original counter offers nothing that the port's measurements lack. On Windows its 10–16 ms tick could misjudge a one-second window by up to about 1.6 %, and it counts main-loop passes rather than presented frames. All three measure real time, so the fixed clock below does not change any of them.

<a id="fixed-clock"></a>

## 3. The fixed game clock (`GP_BENCH_STEP_MS`, experimental)

| Variable | Accepted values | Effect |
| --- | --- | --- |
| `GP_BENCH_STEP_MS` | Unset (default): the real clock. A whole number of milliseconds from 1 to 100. | The game's `timeGetTime` returns a virtual time that advances by that many milliseconds at every presented frame. Anything else prints `GP_BENCH_STEP_MS must be a whole number of milliseconds from 1 to 100` and the game exits with status 2. |
| `GP_BENCH_PACE_MS` | Unset by default. Use a whole number of milliseconds from 1 to 1,000 with STEP. | Sets a [nominal gameplay interval](#deadline-safe-pacing) for state comparisons. Invalid nonempty values or missing STEP cause exit status 2. |

**Data flow.** [main.c](../src/main.c) calls `gp_bench_configure` before it loads the prepared image. With the variable set, [bench_input.c](../src/bench_input.c) registers a shim named `GPBench.timeGetTime`. While [snapshot.c](../src/snapshot.c) binds the image's imports, `gp_bench_import` substitutes that shim for `timeGetTime` only. The other time imports keep their real clocks. The virtual time starts at 1,048,576 ms and the presentation hook adds the step at every presented frame, menus included. The game logs `[bench] fixed time step: N ms of game time per presented frame (experimental)`.

**Frame-exact input.** Keys pushed from the route thread at wall-clock times would reach a different frame in each run. With the variable set, every step after the first `until-game` runs in the presentation hook on the main thread instead, once that frame's log row is written. `sleep` and `tap` count game milliseconds. `until-world` counts its hold in game milliseconds. Timeouts stay on the wall clock and only stop a stuck run. `menu` and `until-game` cannot run after the hand-over; such a step fails the run. Each hook step logs `[bench] game clock N ms: step K`. The pushed key events reach the game's input state at once (SDL calls the event watch from `SDL_PushEvent`), so the next frame's input poll sees them.

**A loop that waits for time.** If the game read the clock 4,096 times without presenting a frame, the virtual time advances by 1 ms, and a message is logged once. This is a safeguard; no such loop was met in these flights.

**Choosing the step.** Below 32 ms, the scheduler runs exactly one simulation step of the chosen length per drawn frame. These experiments used 7 ms, about 143 frames a second, the order of the workstation's city frame rates. The step decides the world the route sees, so flights compare only at the same step. The fixed-step world is also not the normal-play world. With 7 ms, x86-64 `city-ahead` ran at about 95 FPS against about 150 on the real clock, because the view and traffic there differ.

### Experiments

**Observed.** The installed players `3f0396ed…` (x86-64) and `a0a174be…` (i686), except the first pair, which used an earlier build `4a99baad…` without frame-exact input. Soft shadows, private HOME and saves, NVIDIA EGL offscreen, 1920 × 1080, from 9 December. "Identical" compares the per-frame `draws`, `triangles`, `packets`, `shadow_casters` and `shadow_groups` columns.

| Flights | Route | Clock | CPUs | Frame comparison | FPS by section (run 1 / run 2) |
| --- | --- | --- | --- | --- | --- |
| `real-1`, `real-2` (x86-64) | `hover.txt`: no input after the start | real | any | Differ from the second gameplay frame | hover 116.2 / 120.2; casters 21.4 / 16.6 a frame |
| `fixed-1`, `fixed-2` (x86-64) | `hover.txt` | 7 ms | any | Identical, 3,855 frames | hover 114.8 / 113.9 |
| `route-fixed-1`, `-2` (x86-64) | `shadow-mission1.txt` | 7 ms | any | Identical, 8,340 frames; every timed section the same length | city-turn 116.9 / 121.6, city-ahead 94.5 / 95.2, ground 519.1 / 521.1 |
| `route32-fixed-1`, `-2` (i686) | `shadow-mission1.txt` | 7 ms | any | Identical except the first gameplay frame (5 packets), 8,354 frames | city-turn 82.7 / 85.6, city-ahead 63.7 / 67.2, ground 350.4 / 377.9 |
| `route-pinned-1`, `-2` (x86-64) | `shadow-mission1.txt` | 7 ms | 3–5, 9–11 | Identical after the first 7 frames, with numbering shifted by one | city-turn 123.3 / 123.3, city-ahead 97.3 / 96.5, ground 524.6 / 519.8 |
| `route32-pinned-1`, `-2` (i686) | `shadow-mission1.txt` | 7 ms | 3–5, 9–11 | Identical except the first frame | city-turn 85.3 / 85.3, city-ahead 67.9 / 68.0, ground 373.8 / 381.9 |

Further observations:

* x86-64 and i686 simulate different worlds under the same clock: 5,236 of 8,340 frames differ between them. Compare only within one architecture.
* The first few gameplay frames, at the switch from the menu, can differ and can shift the numbering by one. Align runs by their first matching frame or by section.
* In both unpinned fixed-clock pairs the faster run was faster throughout: the i686 pair by 3–8 % in every quarter of every section, the x86-64 pair by about 6 % over the last two thirds of `city-turn`. With identical work, that difference is the machine, not the game.
* The audio and library threads ran in real time throughout. In these Mission 1 flights they changed nothing that the frame columns show.

<a id="deadline-safe-pacing"></a>
### Wall-clock pacing

`GP_BENCH_STEP_MS` advances the game clock by a fixed amount per frame.
Audio, speech and the timer still follow real time. For example, STEP 7 and
PACE 50 advance the game by seven milliseconds per frame while targeting a
50 ms presentation interval. This reduces timing differences when comparing
guest state across builds. Thread order and the starting frame can still vary.
Leave both variables unset for ordinary play.

Suppose the last target was 1,000 ticks and the next is 1,014. A one-millisecond
sleep can return at 1,015. Subtracting that sample from 1,014 as an unsigned
integer used to produce a huge remaining wait. The route could stop advancing.
In [bench_input.c](../src/bench_input.c) the presentation hook advances STEP
and then calls [pace](../src/bench_pace.inc). This wait applies to gameplay
outside startup and movies. The first call establishes the clock. An early
call now tests the same counter sample it subtracts, stops waiting at or
past the deadline and sleeps for one millisecond at a time while at least
two milliseconds remain. It spins through the final fraction.

An early call retains its target on a late wake. In this example the next
target is 1,028, only 13 ticks after waking. A call that enters at or past
its target resets the schedule from the current reading. This is a nominal
interval. It assumes a running SDL counter and representable tick arithmetic.
Use an outer process timeout because a stalled hook cannot advance a route
timeout. The spin costs CPU, especially at very short intervals.

[bench_shadows.py](../scripts/bench_shadows.py) records `pace_ms` and accepts
both the previous and current clock messages. For a requested pace it checks
that STEP is active and the player reports the requested interval. It omits
paced flights from throughput summaries, including older records that only
contain the environment setting. The wait contributes to the following
frame's work time. [Examples and checks](TESTING.md#bench-pace).

## 4. CPU placement

**Observed** on the workstation: AMD Ryzen 5 3600, `performance` governor and performance preference, boost on, read from `/sys` and not changed. Its six cores form two clusters with separate L3 caches: CPUs 0–2 with 6–8, and 3–5 with 9–11. With `--cpus 3-5,9-11`, `bench_shadows.py` runs the game under `taskset -c`, which affects only that process. The pinned pairs above agreed within 0.0–0.8 % in the city sections and 0.9–2.2 % in the very short ground frames. The unpinned pairs differed by 0.4–4.0 % (x86-64) and 3.5–7.8 % (i686) in the same sections. **Lead:** the game's main thread and the driver's threads landing on different clusters, or on cores with different boost clocks, from run to run. Two pairs are not enough to show the size of the effect on its own; they show that pinning helped here.

<a id="recommended-method"></a>

## Recommended method for the next before/after series

1. Use the new routes, which wait for the city.
2. Use `--step-ms 7 --cpus 3-5,9-11` for every flight of the series. The before player must also understand `GP_BENCH_STEP_MS`: build the stage 2 baseline from its private tree with this `bench_input.c`, `bench_input.h` and `snapshot.c`. Without them the run fails with "the player ignored GP_BENCH_STEP_MS".
3. Check that both players draw identical frame columns where their work should match: always with shadows off, and draws, triangles and packets with shadows on.
4. Keep the baseline, candidate, candidate, baseline order. Compare sections, and pair frames where finer detail is needed.

Fixed-clock FPS are not comparable with real-clock FPS. Report them as their own series.

## Limitations

* The fixed clock is experimental and benchmark-only. It makes the game run faster or slower than real time, so it is not a player setting.
* The 10 ms countdown and the untraced library threads stay on real time. A mission whose timed events depend on them would not repeat exactly.
* It has not been tried on the OpenGL 1.4–2.1 renderer or on the T43.
* **Lead:** a fixed clock might also make shipped demo playback independent of the frame rate, since the playback routine takes its target time from the same clock. Settings that change the world walk would still matter. Untested ([demo playback findings](ATTRACT-PLAYBACK-20261208.md#options-for-a-fix)).

## How this was checked

* Both players were built with the bundled offline compiler. Private builds had the same hashes as the installed players.
* The 48 matrix flights and 12 parts flights of 8 December were re-analysed with `--after-load`. No flight reported a problem.
* The updated T43 route ran once on the workstation (`t43-route-smoke`, shadows off): both waits finished, and every section ran.
* The final load check reports no problem for it. The run's own `result.json` records an earlier, stricter version of the check, which failed it on the `forward` section's sky frames.
* The fixed-clock experiments are in the table above.

## Evidence kept on this workstation

Private, under `gp1/.local/`:

* `bench-determinism-20261209/`: every experiment above, the `hover.txt` route and the prototype player copies in `proto/`;
* `shadow-batch-20261208/matrix/summary-after-load.*` and `parts/summary-after-load.*`: the re-analysis;
* the T43 field logs in `gp2/.local/t43-v4/field/20261206-153406/`.
