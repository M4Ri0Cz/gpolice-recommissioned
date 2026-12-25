# The render thread (Variant A), 12 December 2026

<a id="texture-name-pool"></a>
## Queued texture names · 14 December 2026

[Issue #3](../../CREDITS.md#port-contributors) exposed a capacity error shared
by both ways of recording commands. Keep the normal auto setting. There is no
new player control. This repair changes how the renderer obtains texture
identifiers. All rendering modes still use the same images and effects.

### Why a grouped request matters

An OpenGL texture name is an unsigned identifier reserved by the driver.
The game needs the number before it can record commands that bind the texture
and allocate image storage. Waiting for a reply on every upload would stop
the game thread repeatedly. Instead,
[the recorder](../src/render/render_queue.inc) reserves names in advance.
The game thread alone owns the unused names. In threaded mode the render
thread runs the driver call and returns its results synchronously. In
`inplace` the game thread drains preceding commands and runs that same call.
With `off` the real driver receives each request directly.

Most requests use one name. [Flight blur](FLIGHT-BLUR.md#shutter-allocation)
asks for five together. With three still held, the previous code appended
64 more to a 64-entry array before handing five out. That requires 67 entries.
This also explains why testing an empty pool or only single uploads misses
the defect. Timing can change which requests meet. No concurrent writes
are required for this error.

### Capacity and ownership

[texture_name_pool.h](../src/render/texture_name_pool.h) defines the capacity
once. If the pool holds H names, its last H slots are live, oldest first.
For a request of N names from 1 through 64, enough stock costs one copy and
a count reduction. Otherwise the recorder reserves exactly 64 − H names
in a zeroed temporary array with one synchronous call. It checks the entire
result, moves the H retained names to the front with an overlap-safe copy,
appends the new names and hands out the first N. The remaining 64 − N are
again a suffix. In the example the refill requests 61 and leaves 59. The
caller takes ownership of each delivered name exactly once. Requests above
capacity and nonpositive counts still go to the OpenGL entry point with
their original arguments.

The recorder relies on the driver's guarantee that generated names are
distinct. A zero in a refill causes the recorder to queue deletion of the
fresh batch, including any valid entries. OpenGL ignores zeros. The delete
command copies its arguments before the temporary array goes out of scope.
The held suffix stays intact. The recorder clears the output and logs the
request, stock and capacity. It also refuses an impossible stock count.
At shutdown `queue_stop` drains the queue, restores direct calls with the
context current and deletes just the unused suffix. The owners of delivered
names still release them, even during partial setup or a change of size.

A name alone says nothing about whether storage or a complete framebuffer
exists. [Native uploads](NATIVE-RENDERER.md#texture-name-checks) check for
zero before binding and registration. Each effect keeps its existing
allocation checks and fallback policy. There is no new per-draw query,
lock, shader, frame limit or setting specific to one device. A refill can
cover fewer future calls when some reservations remain. See the
[tests](TESTING.md#texture-name-pool) and
[validation scope](DEVELOPMENT.md#texture-name-pool-20261215).

## Original implementation and measurements

**Status.** Built on `beta-3` on top of the finished Rewrite 3, uncommitted, and on by default on any computer with at least two logical CPUs. `GP_RENDER_THREAD=0` turns it off. The installed players were not replaced; see [the handoff (reference)](HISTORICAL-REFERENCES.md#ref-711bab18dc01) for how to install. Measurements are in [results](#results). *(Later on 12 December 2026: committed and installed. A [GPU frame limit](#gpu-frame-limit), which removes the 4K test flights' long frames, was then added on top, uncommitted and not installed.)* *(13 December 2026: the GPU frame limit is committed, installed and kept on by default, on the user's instruction that implemented features be on by default unless the system cannot support them.)*

**Request.** On 11 December 2026 the user asked: "once finished [Rewrite 3], work on variant A in a new thread. work in the beta 3 branch", and later "work autonomously and make reasonable decisions without my input throughout this task, remember our main goals and decisions should be in line with them". Variant A is the first option of the [render-thread assessment](FRAMERATE-4K-1080P-20261211.md#a-render-thread-now-and-after-a-gpu-resident-world): a second thread that owns the OpenGL context, so that the game thread no longer makes OpenGL calls itself. The roadmap item is [Move G-Police's OpenGL work to a render thread (reference)](HISTORICAL-REFERENCES.md#ref-8c49fefb6a4d).

## Contents

- [What the player sees](#what-the-player-sees)
- [How it works](#how-it-works)
- [Why the OpenGL calls, not the 79 renderer functions](#why-the-opengl-calls-not-the-79-renderer-functions)
- [Synchronisation points](#synchronisation-points)
- [Frames ahead and latency](#latency)
- [Errors](#errors)
- [Switches](#switches)
- [Source files](#source-files)
- [Checks](#checks)
- [Results](#results)
- [How the optimisation rule is met](#how-the-optimisation-rule-is-met)
- [Limits and next steps](#limits-and-next-steps)
- [The GPU frame limit, 12 December 2026](#gpu-frame-limit)

## What the player sees

Nothing changes in the picture. On a computer with two or more logical CPUs the game draws the same frames faster in busy scenes, because the OpenGL driver's work runs beside the game instead of inside it. The game log (`run.log`) gains one line at start:

```
[render-thread] thread (auto; 12 logical CPUs; frames ahead auto): the render thread owns the OpenGL context
```

On a one-CPU computer, such as the ThinkPad T43's Pentium M, the line reads `[render-thread] off (auto, one CPU; 1 logical CPUs): the game thread calls OpenGL`, and the game calls OpenGL itself, exactly as before. There is no menu setting; the environment switches are in [Switches](#switches).

## How it works

Before this change one host thread ran the game, turned its faces into draws, made every OpenGL call and presented each frame ([how a frame runs](FRAMERATE-4K-1080P-20261211.md#how-a-gp1-frame-runs-today)). The renderer already kept every OpenGL entry point in one table of function pointers: `gl_*` in [native_render.c](../src/render/native_render.c) and `legacy_*` in [legacy_render.inc](../src/render/legacy_render.inc), 105 functions in all (85 and 20). Every OpenGL call the game makes passes through that table; [native_smaa.c](../src/render/native_smaa.c) keeps a smaller table of its own.

With the render thread:

1. **The game thread keeps all of the renderer's own logic**: validation, batching, the draw stream, the shadow passes' preparation, bloom, haze, blur and SMAA bookkeeping. Only the driver calls move.
2. **Each pointer in the table leads to a recording stub.** The stub writes the call's arguments into a ring buffer (32 MiB) and returns. A call whose input is an array, such as a vertex upload or a texture's pixels, copies the array into the ring, so the caller may reuse its memory at once.
3. **The render thread owns the OpenGL context.** It reads the ring in order and calls the real driver entry point for each command, so the driver receives the same calls, with the same arguments, in the same order, on the same context, from one thread.
4. **Presenting** records the swap; the render thread calls `SDL_GL_SwapWindow`.

The game thread publishes what it has recorded every 16 KiB, and at every synchronisation point. The render thread spins briefly when it has caught up and then sleeps on a semaphore; the game thread wakes it when it publishes.

**The stubs are generated.** [generate_render_queue.py](../scripts/generate_render_queue.py) reads the four function lists (`GL_FUNCTIONS`, `GL32_FUNCTIONS`, `LEGACY_FUNCTIONS`, `LEGACY_ARRAY_FUNCTIONS`) and writes [render_queue_gl.inc](../src/render/render_queue_gl.inc). It gives each function one of three policies, and refuses a new function with pointer arguments that has none:

| Policy | Functions | What the stub does |
| --- | ---: | --- |
| async | 64 | Records the arguments and returns. Pointer arguments here are offsets into a bound buffer (`VertexAttribPointer`, `DrawElements`). |
| copy | 12 | Copies one input array (`BufferData`, `TexImage2D`, `TexSubImage2D`, `UniformMatrix3fv`, `DrawBuffers`, the five `Delete*`, `Color4ubv`, `Fogfv`). An array larger than 4 MiB, or of a pixel format the stub cannot size, runs as a sync call instead. |
| sync | 29 | Returns a value or fills an array (`Get*`, `Gen*`, `Create*`, `CheckFramebufferStatus`, `ReadPixels`, shader compilation). The game thread publishes everything recorded, the render thread runs the call with the caller's own arguments, and the game thread waits for it. |

A CTest, `render-queue-generated`, fails when the committed file differs from what the script generates.

**Hot queries are answered on the game thread** ([render_queue.inc](../src/render/render_queue.inc)), because a sync call in the middle of a frame stalls both threads:

- context constants (`GL_MAX_TEXTURE_SIZE`, `GL_MAX_SAMPLES`, and the legacy window's `GL_STENCIL_BITS`) are asked once and cached;
- the scissor enable and the unpack alignment are tracked from the recorded calls;
- the game thread holds up to 64 [unused texture names](#texture-name-pool) at a time.
- uniform locations are cached per program and name, and forgotten when the program is linked again or deleted.

In the city flights these leave about 0.00–0.05 sync calls a frame, nearly all of them while loading.

**The legacy renderer's client arrays** (OpenGL 1.4–2.1) are read by the driver at draw time from the game's staging array, `legacy_array`. The render thread therefore keeps its own array of the same size, the driver's array pointers point at it, and each recorded `DrawRangeElements` carries a copy of the vertices it draws, written into that array just before the draw. The legacy renderer's [state filter (reference)](HISTORICAL-REFERENCES.md#ref-fe35ee0d8531) wraps a few pointers; it is unwrapped while the table is switched and wrapped again afterwards, and what it knows of the context stays true because the same calls reach the same context.

## Why the OpenGL calls, not the 79 renderer functions

The roadmap's design recorded commands at the renderer's 79 `gp_render_*` functions. This was changed, as a reasonable decision under the user's instruction to work autonomously:

- **The game reads the renderer back.** Many `gp_render_*` functions return values the game uses at once (texture handles, success, `gp_render_get_info`, `gp_render_haze_active`, `gp_render_bloom_active`, `gp_render_shutter_enabled`, `gp_render_suppressed_draws` and others). Recording them would need either a wait on every such call or a second copy of the renderer's state kept on the game thread, which is where a picture could quietly change.
- **The OpenGL table is already the single boundary.** Every OpenGL call passes through it, so recording there is mechanical and the pictures are identical by construction.
- **The gain is close.** In the A2 profile (x86-64, Max, 1,920 × 1,080, `city-ahead`, 20.06 ms of game-thread CPU a frame) 6.76 ms lies under the renderer's entry points, of which 3.42 ms is inside the driver. Recording at the `gp_render_*` level could move up to about 3.3 ms more (`draw_packet` and the stream bookkeeping) but would add the copy of 24,470 packets a frame back. The OpenGL level moves the driver time, which the assessment's 15–20 % estimate was mostly made of.

## Synchronisation points

| Event | What happens |
| --- | --- |
| Opening the renderer | As before, on the game thread with direct calls (context creation, shaders, targets). At the end, `queue_start()` releases the context and the render thread takes it. |
| Every frame | Recording only. The game thread waits only for a sync call or at presentation ([latency](#latency)). |
| A sync call (`Get*`, `Gen*`, shader compilation, framebuffer checks) | Publish, the render thread runs the call, the game thread waits. Lazy allocations (bloom, blur, smoke, CRT, shadow targets) do this on first use. |
| Benchmark captures and screenshots (`gp_render_read_rgb`), pixel diagnostics (`gp_render_debug_*`), the multisample probe (`gp_render_msaa_supported`), graphics settings (`gp_render_update`) | **Exclusive**: everything recorded runs, the render thread releases the context, the game thread takes it and makes direct calls exactly as without the thread, then hands it back. |
| Texture uploads and movie frames | Recorded with a copy of the pixels (up to 4 MiB; larger ones as sync calls). |
| Menus, the frontend cache and the CRT presentation | Unchanged renderer logic on the game thread; their calls are recorded like any others. |
| Window events and resizing | The event watch touches only atomics, as before. The drawable size is read on the game thread; framebuffer re-allocation uses sync calls. |
| Shadow passes | Built on the game thread; their OpenGL calls are recorded in order. Shadow traces that read pixels are exclusive. |
| `GP_FRAME_PARTS=finish` | `glFinish` is a sync call, so the GPU part also contains the wait for the render thread to catch up. |
| Closing | `queue_stop()` runs everything recorded, stops the thread, and the game thread takes the context back to delete everything with direct calls. |

Two places outside the renderer assumed the game thread holds the context: the benchmark input's window identifier ([bench_input.c](../src/bench_input.c)) and the graphics menu's capability check ([graphics_menu.c](../src/graphics_menu.c)). Both now ask `gp_render_window()`.

<a id="latency"></a>
## Frames ahead and latency

The game thread may present frame N and start frame N+1 before the render thread has swapped frame N. `GP_RENDER_THREAD_AHEAD` bounds this:

- `0` waits after each presentation until that frame's swap has returned.
- `1` waits only for the previous frame's swap.
- `auto`, the default, behaves as `1` while the render thread keeps up (the previous swap is already done when the game thread presents) and as `0` otherwise. A frame therefore never waits in the ring behind a render thread, or a graphics card, that is the slow side. This keeps the decision the roadmap leaves to the user (allowing up to one extra frame of input delay) unmade: `auto` adds no queued frame.

*Later on 12 December 2026: in the first play test in a real window (4K, vertical sync off, streamed over Moonlight), the user found the controls subtly laggy with `auto`. In a real window the driver may hold finished frames in its own queue after the swap call returns, so `auto` may let the game run a frame ahead of the screen. The figures below cannot show that, because they stop at the swap call in an offscreen window. Not resolved; the [roadmap (reference)](HISTORICAL-REFERENCES.md#ref-8c49fefb6a4d) has the check and the two candidate fixes.*

The frame log ([bench_input.c](../src/bench_input.c), `GP_FRAME_LOG`) has a new last column, `shown_ms`: the time from the frame being ready on the game thread (`ready`) to its swap returning on the thread that swapped it. Without the render thread it is the throttle and swap time. A row stays open until the next presentation supplies the value; the last row's is empty or missing ([columns (reference)](HISTORICAL-REFERENCES.md#ref-9d9646df8738)). The input-to-window delay of a frame is about `work_ms` + `shown_ms`.

## Errors

Without the thread, `check_gl()` reads `glGetError` at once and a failure stops the operation that caused it. While recording, the check is itself a recorded command; the render thread notes the first error and its place, and the game thread reports it at the next synchronisation point: at the latest at the frame's presentation with no frame ahead, or at the next presentation when it runs one ahead. The report reads `OpenGL error 0x… at <place> (found by the render thread)` and, like a failed draw before, makes the next `gp_render_begin` fail. Normal play raises no OpenGL errors.

The checks whose failure selects a fallback are not deferred. `check_gl_now()` in [native_render.c](../src/render/native_render.c) reads `glGetError` at once, as a sync call while the thread runs. It is used where the frame targets, bloom, the Remastered flight blur and the smoke target are allocated, so a driver that cannot allocate one falls back exactly as it would without the thread. The CRT effect's allocation ([crt_motion.inc](../src/render/crt_motion.inc)) already reads `glGetError` directly, which is a sync call too. The one difference left: a texture upload or update that fails inside the driver (out of memory) is reported at the next presentation instead of failing that upload. `gp_render_debug_inject_gl_error()` lets a fixture raise an error through the renderer's own table.

## Switches

| Variable | Values | Default | Effect |
| --- | --- | --- | --- |
| `GP_RENDER_THREAD` | `auto`, `on`/`1`, `off`/`0`, `inplace` | `auto` | `auto` runs the thread with two or more logical CPUs (`SDL_GetCPUCount`) and calls OpenGL directly otherwise. `inplace` records every call and runs it on the game thread, to measure the recording cost. Any other value is reported and means `auto`. |
| `GP_RENDER_THREAD_AHEAD` | `auto`, `0`, `1` | `auto` | Frames the game thread may run ahead of the swaps ([latency](#latency)). |
| `GP_RENDER_THREAD_STATS` | `1` | off | Every 10 seconds of presenting, logs a `[render-thread] window` line: frames, frames run ahead, commands, KiB and sync calls a frame (with the sync calls by name), the game thread's waits and the render thread's busy time. A `close` line follows when the renderer closes; the game normally leaves through `ExitProcess`, which skips that, so the last few seconds are not logged. |
| `GP_GPU_FRAMES` | `auto`, `1`, `2`, `3`, `0`/`off` | `auto` (2) | Swapped frames that may stay unfinished on the GPU ([GPU frame limit](#gpu-frame-limit), added 12 December 2026). It applies with the render thread on or off. |
| `GP_GPU_FRAMES_STATS` | `1` | off | Every 10 seconds of presenting, logs a `[gpu-frames] window` line with the deepest GPU backlog and the time spent waiting for it ([GPU frame limit](#gpu-frame-limit)). |

If the ring cannot be allocated, or the context cannot move to the new thread, the game logs why and calls OpenGL directly.

## Source files

- [render_queue.inc](../src/render/render_queue.inc): the ring, the thread, sync calls, deferred checks, the game-thread answers, the legacy arrays, exclusive operations, presentation and statistics. Included by [native_render.c](../src/render/native_render.c) after `legacy_render.inc`.
- [render_queue_gl.inc](../src/render/render_queue_gl.inc), generated by [generate_render_queue.py](../scripts/generate_render_queue.py).
- [native_render.c](../src/render/native_render.c): `check_gl`, `check_gl_now` (used by `make_target` and by the allocations in [bloom_pass.inc](../src/render/bloom_pass.inc), [flight_shutter.inc](../src/render/flight_shutter.inc) and [smoke_pass.inc](../src/render/smoke_pass.inc)), `queue_start()` at the end of `gp_render_open` (both renderers), `queue_stop()` in `gp_render_close`, `queue_swap()` for the three swaps, the exclusive wrappers, `gp_render_debug_inject_gl_error`, and `shown_previous` in the present sample ([native_render.h](../src/render/native_render.h)).
- [legacy_render.inc](../src/render/legacy_render.inc): `legacy_state_filter_unwrap` and `_rewrap`.
- [native_smaa.c](../src/render/native_smaa.c): `gp_smaa_dispatch()`; SMAA's per-frame error check becomes a recorded check.
- [haze_pass.inc](../src/render/haze_pass.inc): the haze composite's error check uses `check_gl`, so it no longer stalls each frame.
- [bench_input.c](../src/bench_input.c), [graphics_menu.c](../src/graphics_menu.c): no longer assume a current context on the game thread; `shown_ms`.
- Tests: [native_batch_pixels.c](../tests/native_batch_pixels.c) injects its error through the hook and accepts the report at presentation; [native_movie_pixels.c](../tests/native_movie_pixels.c) runs with no frame ahead; [CMakeLists.txt](../CMakeLists.txt) adds `legacy-render-pixels-thread-{off,inplace,on}`, `native-batch-pixels-thread-{off,inplace,on}` and `render-queue-generated`.
- The GPU frame limit (12 December 2026, [below](#gpu-frame-limit)): `gpu_frames_open`, `gpu_frames_after_swap`, `gpu_frames_close` and the statistics in [render_queue.inc](../src/render/render_queue.inc), called from `exec_swap`, `queue_swap`, `gp_render_open` and `gp_render_close`; tests `native-batch-pixels-gpu-frames` and `legacy-render-pixels-gpu-frames` in [CMakeLists.txt](../CMakeLists.txt).

## Checks

Builds, hashes, commands and disc are in [the development record](DEVELOPMENT.md#render-thread). In short:

- **Flights.** The players `390854f8…` (x86-64) and `5982472c…` (i686) flew the city route (`t43-city.txt`, or `t43-city-cap.txt` with five captures) at Max, 1,920 × 1,080 unless stated, with the 7 ms fixed game clock, a private HOME, settings and saves, an offscreen window and silent audio, pinned to six logical CPUs. Development PC: Ryzen 5 3600, GTX 1660 SUPER, NVIDIA 580.196.07. `GP_RENDER_THREAD=off` against `on` with the same player, so the only difference is the thread.
- **Final players.** `1b687e3a…` and `bd6b354b…` add only the synchronous allocation checks ([errors](#errors)). They were re-checked with CTest, the GPU pixel fixtures, an MSAA 4× picture pair and a timing pair on each build and a legacy pair, with the same results.
- **Pictures.** Five captures a flight, compared pixel by pixel, and the frame logs (draws, triangles and packets of every frame) compared row by row.
- **CTest.** Both builds, including the new `legacy-render-pixels-thread-*` and `native-batch-pixels-thread-*` fixtures (software OpenGL, the legacy one at OpenGL 1.4), which read pixels back in each mode.
- **Pixel fixtures on the graphics card.** The eight test programs that open the renderer and check its pixels (`native-batch-pixels`, `legacy-render`, `haze-pixels`, `native-textured-clip-pixels`, `native-smaa-renderer`, `native-polygon-pixels`, `native-effect-key-pixels`, `native-aspect-pixels`) pass on the NVIDIA driver with `GP_RENDER_THREAD=off`, `on` and `inplace`, on both builds. So do twelve more renderer-side programs that do not open a window.

## Results

### Pictures

| Build | Anti-aliasing | Captures, thread off against on | Frame logs |
| --- | --- | --- | --- |
| x86-64 | MSAA 4× | 3 identical; 2 differ by 3 and 13 pixels, one step, in the HUD-ring band | identical (2,858 frames) |
| x86-64 | MSAA 2× | 4 identical; 1 differs by 1 pixel, one step, in the band | identical (2,836) |
| x86-64 | SMAA | all 5 identical | identical (2,841) |
| x86-64 | off | all 5 identical | identical (2,838) |
| i686 | MSAA 4× | 3 identical; 2 differ by 15 and 1 pixels, one step, in the band | identical (2,830) |
| i686 | MSAA 2× | 4 identical; 1 differs by 1 pixel, one step, in the band | identical (2,848) |
| i686 | SMAA | all 5 identical | identical (2,835) |
| i686 | off | all 5 identical | identical (2,830) |
| x86-64, legacy renderer (OpenGL 2.1) | Max settings | not read back (the legacy renderer has no capture readback) | identical (2,833) |
| x86-64 | MSAA 4×, 3,840 × 2,160 | not captured | identical (2,838) |

The band is x 746–1,156, y 144–228 at 1,920 × 1,080, part of the HUD's rings. One-step differences there appear between any two flights, including two of the same player with the thread off: a second thread-off MSAA 4× flight of the x86-64 player differs from the first by 3 and 12 pixels in the same two captures, one step, in the same band ([Rewrite 3's checks](GPU-RESIDENT-GEOMETRY.md#completion-checks) found the same). No world pixel differs. The legacy renderer's pictures are checked by `legacy-render-pixels-thread-{off,inplace,on}`, which pass.

### Frame rate and work, 1,920 × 1,080

Two flights a side, alternating; FPS is the mean presented interval, work is the game thread's time from the previous presentation to the frame being ready.

| Build | Section | FPS off → on | Work off → on (ms) |
| --- | --- | --- | --- |
| x86-64 | `city-turn` | 95.0 → 108.5 (+14 %) | 10.49 → 9.22 (−12 %) |
| x86-64 | `city-ahead` | 51.9 → 58.6 (+13 %) | 19.24 → 17.07 (−11 %) |
| i686 | `city-turn` | 64.1 → 83.7 (+30 %) | 15.55 → 11.94 (−23 %) |
| i686 | `city-ahead` | 34.6 → 45.5 (+32 %) | 28.87 → 21.97 (−24 %) |
| x86-64, legacy renderer, one flight a side | `city-turn` | 53.1 → 54.7 (+3 %) | 15.78 → 14.96 (−5 %) |
| x86-64, legacy renderer, one flight a side | `city-ahead` | 42.1 → 46.0 (+9 %) | 23.71 → 21.69 (−9 %) |

The picture flights, one a side per anti-aliasing mode, agree: x86-64 +10 to +15 % and i686 +28 to +33 % in both sections.

- **Where the time went.** In `city-ahead` the render thread was busy 5.8 ms a frame on x86-64 and 11.0 ms on i686, running about 18,400 commands and 6 MB a frame, with no sync call. The game thread saved 2.2 ms and 6.9 ms. The rest of the render thread's time is the driver's own work plus reading the ring; it overlaps the game thread. The i686 driver path costs more, so i686 gains more.
- **The legacy renderer** gains less. Its `city-turn` is held by the renderer's 16 ms minimum presentation interval (`throttle_ms` about 3 ms a frame), and it records about 160,000 smaller commands and 10 MB a frame, because each indexed draw carries its vertices.

### The cost of recording

`GP_RENDER_THREAD=inplace` records every call and runs it at once on the game thread, which measures the recording alone (one flight):

| Build | `city-turn` work | `city-ahead` work |
| --- | --- | --- |
| x86-64 | 10.49 → 10.79 ms (+0.30, +2.9 %) | 19.24 → 19.83 ms (+0.59, +3.1 %) |
| i686 | 15.55 → 15.83 ms (+0.28, +1.8 %) | 28.87 → 29.47 ms (+0.60, +2.1 %) |

This is what a one-CPU computer would lose if it used the thread, which is why `auto` calls the driver directly there.

<a id="latency-results"></a>
### Latency

Without a queued frame, a frame's input-to-window delay is about `work_ms` + `shown_ms` (from the start of its work to its swap returning):

| Build | Section | Off: work + shown (ms) | On, `auto`: work + shown (ms) |
| --- | --- | --- | --- |
| x86-64 | `city-turn` | 10.49 + 0.04 = 10.53 | 9.22 + 0.76 = 9.98 |
| x86-64 | `city-ahead` | 19.24 + 0.04 = 19.28 | 17.07 + 1.15 = 18.22 |
| i686 | `city-turn` | 15.55 + 0.05 = 15.60 | 11.94 + 2.39 = 14.33 |
| i686 | `city-ahead` | 28.87 + 0.04 = 28.91 | 21.97 + 3.65 = 25.62 |

A frame reaches the window 1–4 ms after it is ready, because the render thread finishes it, but it is ready 1–7 ms sooner, so the delay is slightly shorter than without the thread. With `auto` the game thread ran ahead in every city frame (`ahead=572` of 572 frames in a 10-second window) and never waited (`wait_ms/frame` 0.002); the render thread had always finished the previous frame. `GP_RENDER_THREAD_AHEAD=0` gives the same delay (17.13 + 1.12 ms in `city-ahead`) but waits for each swap, at 98.4 and 54.8 FPS instead of 108.9 and 58.8 with `1`.

<a id="4k"></a>
### 3,840 × 2,160 and the GPU backlog

Three flights a side, alternating, x86-64, Max:

| Section | FPS off → on | Work off → on (ms) |
| --- | --- | --- |
| `city-turn` | 82.0 → 86.6 (+6 %) | 12.15 → 9.37 |
| `city-ahead` | 50.3 → 56.0 (+11 %) | 19.85 → 17.26 |

The frame logs are identical. The gain is smaller than at 1080p, as the assessment expected, because at 4K the graphics card is often the slow side.

**Longer hitches in the test window.** Every 4K flight, with the thread on or off, has 13–17 frames of 40 ms to 1 s in the city sections, and none at 1080p. With the thread off they add up to 3.06–3.20 s a flight, the longest 583–596 ms; with it on, 4.25–4.48 s, the longest 990–1,033 ms. The FPS above includes them. They fall on the same game frames either way. What was found:

- A diagnostic build that timed every recorded command named the call: `glGenerateMipmap`, after a texture update in the engine bridge (with the thread off, `GP_FRAME_PARTS=cpu` puts the time in the bridge part). The calling thread spins at full CPU meanwhile, which is how the NVIDIA driver waits for the GPU by default.
- With `GP_FRAME_PARTS=finish`, which waits for the GPU before every presentation, neither mode has a single long frame.
- The flights draw into SDL's offscreen window, whose swap does not wait for the GPU. At 4K the GPU is slower than the game, so unfinished GPU work piles up for seconds, and the mipmap call waits for all of it. The thread lets the game submit faster, so more piles up between drains. Recording without the thread (`inplace`, 2.73 s, longest 545 ms) is as short as off; no frame ahead (`GP_RENDER_THREAD_AHEAD=0`, 3.38 s, longest 680 ms) is in between.
- Video memory peaked near 3 GB of the card's 6 GB in both modes, so it is not paging.

*Later on 12 December 2026: playing the installed player at 4K in a real window, the user noticed no hitching.*

The [4K/1080p study](FRAMERATE-4K-1080P-20261211.md#the-low-presets-slow-start-at-4k) saw the same backlog end in one long frame after loading. In a real window the driver's swap holds the game back to a few frames ahead of the GPU, so the backlog, and these hitches, should stay short in both modes. That is derived, not observed: the automated flights must use a private, offscreen display. The user's test in play at 4K is the check. *(Later on 12 December 2026: the [GPU frame limit](#gpu-frame-limit) now holds the game to two unfinished frames in any window, the offscreen one included, and the hitches are gone from the test flights.)*

## How the optimisation rule is met

1. **Pictures.** The driver receives the same calls in the same order on the same context, so the pictures are identical by construction; the captures confirm it ([results](#results)).
2. **Every system.** One renderer for x86-64 and i686 and for both the OpenGL 3 and the legacy 1.4–2.1 renderers. With one CPU the same renderer calls the driver directly, which is the same sequence of calls; nothing is reduced.
3. **General gain.** It moves the driver's own work, which every system and driver has, off the game thread. A computer with one CPU keeps its present speed, because the recording is not used there.

## Limits and next steps

- The T43 is not measured; its testing stays deferred. With its single CPU it takes the direct path.
- When the render thread or the graphics card is the slow side (4K, heavy effects), the thread helps less: +6 to +11 % at 4K here. In the offscreen test window it also lengthens the GPU-backlog hitches ([4K](#4k)); in a real window that is expected not to matter, but it is not yet observed. *(Later on 12 December 2026: the [GPU frame limit](#gpu-frame-limit) removes those hitches.)*
- The renderer's own work (`draw_packet`, the stream, shadow preparation) stays on the game thread. Moving it is the separate roadmap item on worker threads, or Variant B.
- GPU buffers (Rewrite 3's deferred step) can now be added as new recorded commands. *(12 December 2026: not built in that form. Resident runs, which hand the renderer a run of faces through the existing calls and add no recorded command, were built instead; the generated file is unchanged ([resident runs](GPU-RESIDENT-GEOMETRY.md#resident-runs)).)*

<a id="gpu-frame-limit"></a>
## The GPU frame limit, 12 December 2026

**Request.** The user asked: "look into the 4k freeze but keep tests minimal, then prep for stage a3 and do some initial investigation". The 4K flights had a long frame at `city-turn` frame 828: 1.15–1.19 s on x86-64 with the render thread on, which the bench script flags. Shorter ones followed every few seconds. This section explains them and the change that removes them. It extends [3,840 × 2,160 and the GPU backlog](#4k), which had already named the call that waits. Stage A3 is prepared in [its own section](GPU-RESIDENT-GEOMETRY.md#stage-a3-preparation).

**Status.** Built on `beta-3` at `def6086`, uncommitted and not installed. On by default; `GP_GPU_FRAMES=0` turns it off. Whether to keep it on by default is the user's decision ([effect](#gpu-frame-limit-rule)). *(13 December 2026: decided, kept on by default; committed and installed. [Record](DEVELOPMENT.md#defaults-on-20261213))*

### What the long frames are

There is no slow job at that moment. The game hands the GPU frames faster than the GPU can draw them, and nothing stops it:

- **The GPU is the slower side at 4K.** At 4K the GPU needs about 11–14 ms for a city frame, because multisampling, bloom, haze, blur and the resolve all scale with the number of pixels. Since Rewrite 3, the render thread, resident runs and the receiver thread, the game thread needs less than that in light views: 4–7 ms in the lighter stretches of `city-turn`. At 1080p the GPU keeps up in the city: the deepest backlog measured there is two frames ([results](#gpu-frame-limit-results)).
- **The test window never waits.** The flights draw into SDL's offscreen window, an EGL pbuffer. Its swap returns at once, so it never makes the game wait for the GPU.
- **So unfinished frames pile up in the driver.** The diagnostic flights (`GP_GPU_FRAMES=0` with `GP_GPU_FRAMES_STATS=1`) counted, at each swap, the frames swapped but not yet finished on the GPU. In a ten-second city window that reached 131 on x86-64 and 63 on i686. In the menus and while loading it filled the counter's ring of 256.
- **A new texture waits for all of them.** When the bridge creates a texture for a newly seen city texture, `glGenerateMipmap` waits until the GPU has worked through the whole backlog. The earlier diagnostic build named this call ([above](#4k)). That wait is the long frame.

**Why its length follows the CPU, not the screen.** If the stall were a job of its own, a slower CPU would make it longer. Instead it is longest where the game runs furthest ahead of the GPU:

| Build | Render thread on | Render thread off |
| --- | --- | --- |
| x86-64 | 1.15–1.19 s | 0.66–0.75 s |
| i686 | 0.66–0.81 s | 0.34–0.35 s |

It also grew, from 0.92–0.97 s to 1.15–1.19 s on 12 December, when the receiver thread made the game thread faster. Between stalls, x86-64 ran about 2.5 ms a frame ahead of the GPU for about 270 frames, which is about the length of the next stall.

**Elsewhere in play.** The same thing happens wherever the GPU is the slower side and the swap does not wait:
- any open view at 4K;
- the Very Far view depth at 4K (10 such frames in the 11 December study's flight);
- the Low preset's start at 4K ([study](FRAMERATE-4K-1080P-20261211.md#the-low-presets-slow-start-at-4k)).

In a real window, most drivers make the swap wait once two or three frames are queued. That is probably why the user saw no hitching in play at 4K. It is the driver's choice, not the game's, and it has not been measured here.

### What the limit does

After each swap, the thread that owns the OpenGL context inserts a fence (`glFenceSync`). The GPU signals the fence once it has finished everything before it. The thread then waits (`glClientWaitSync`) for the fence of the frame two swaps earlier. So at most two swapped frames are ever unfinished on the GPU, as a driver's own swap throttle would allow, and a texture creation waits for at most those two frames.

- **Where.** In [render_queue.inc](../src/render/render_queue.inc), `gpu_frames_after_swap()` runs right after `SDL_GL_SwapWindow` in all three places the game swaps:
  - on the render thread (`exec_swap`);
  - on the game thread when it owns the context: render thread off, in place, or during an exclusive operation.

  With the render thread on, the game thread is held back through the existing swap count, because the render thread finishes the wait before it counts the swap. `gpu_frames_open()` runs in `gp_render_open` before the render thread starts, for both renderers. `gpu_frames_close()` deletes the remaining fences in `gp_render_close`, after the thread has stopped.
- **Every renderer.** Fences need OpenGL 3.2 or `GL_ARB_sync`. Mesa offers them on the 1.4 legacy context too (checked by CTest), and the NVIDIA driver offers them at the OpenGL 3.2 context the flights use. Without them the limit is off, the log says why, and the game runs as before. If a fence fails, or does not complete within 5 seconds, the limit turns off for the rest of the run, with a log line.
- **Pictures.** No drawing call changes; the game only waits after a swap. So the pictures cannot change.
- **Log.** One line at start, for example `[gpu-frames] at most 2 frames on the GPU after a swap (auto)`.

| Variable | Values | Default | Effect |
| --- | --- | --- | --- |
| `GP_GPU_FRAMES` | `auto`, `1`, `2`, `3`, `0`/`off` | `auto` (2) | Swapped frames that may remain unfinished on the GPU. `0` inserts no fence, as before this change. Any other value is reported and means `auto`. |
| `GP_GPU_FRAMES_STATS` | `1` | off | Also inserts fences with the limit off. Every ten seconds of presenting it logs `[gpu-frames] window swaps=… deepest=… waited_ms/frame=… longest_wait_ms=…`: the deepest backlog seen at a swap, counting the frame just swapped, and the time spent waiting on fences. A `close` line follows when the renderer closes, which the game's own exit skips. |

<a id="gpu-frame-limit-results"></a>
### Results

One flight per case, as the user asked for minimal tests. Setup:
- Max (MSAA 4×), the T43 city route, fixed 7 ms game clock;
- a private HOME, settings and saves, an offscreen window and silent audio, CPUs 3–5 and 9–11;
- players x86-64 `f1a0bdca…` and i686 `b0f0219b…`.

"Installed" rows are the installed players' acceptance flights from earlier the same day (`g64-*`, `g32-*`, same settings). "Limit off" is the new player with `GP_GPU_FRAMES=0` and the statistics on, flown in the same session. A media transcoder was running on the workstation during this session's flights. "Long" counts the frames over 40 ms in the two city sections.

**3,840 × 2,160:**

| Build, render thread | Player and setting | `city-turn` FPS | `city-ahead` FPS | Long frames | Longest city frame |
| --- | --- | ---: | ---: | ---: | ---: |
| x86-64, on | installed (two flights) | 90.0, 92.9 | 61.2, 64.8 | 18, 20 | 1,154, 1,186 ms |
| | limit off | 87.0 | 61.3 | 22 | 1,475 ms |
| | **limit (auto)** | **80.5** | **65.3** | **6** | **56 ms** |
| x86-64, off | installed (two flights) | 85.9, 87.5 | 54.0, 56.5 | 15, 17 | 663, 747 ms |
| | **limit (auto)** | **78.2** | **57.0** | **1** | **41 ms** |
| i686, on | installed (two flights) | 76.4, 80.0 | 47.4, 48.6 | 13, 13 | 663, 806 ms |
| | limit off | 78.5 | 48.8 | 16 | 732 ms |
| | **limit (auto)** | **74.3** | **50.9** | **2** | **42 ms** |
| i686, off | installed (two flights) | 64.1, 66.1 | 36.2, 37.4 | 7, 7 | 349, 339 ms |
| | **limit (auto)** | **61.9** | **37.2** | **0** | **38 ms** |

The capture pair below, which flies a slightly heavier route with five captures, gave the same picture: installed 85.1 and 60.6 FPS with a 1,002 ms frame, limit 81.7 and 64.6 with at most 67 ms.

- **The freeze is gone.** At 4K the longest city frame is 38–56 ms, against 0.34–1.48 s, and the bench script no longer flags any flight.
- **`city-ahead` is as fast or faster** (−1 to +7 %). It no longer pays for a backlog built up in `city-turn`.
- **`city-turn` at 4K averages fewer frames:** 4–8 % fewer than the same session's flights without the limit, 3–13 % fewer than the earlier ones. Its light stretches now run at the GPU's pace, 11–14 ms a frame, instead of the game's 4–7 ms. Before, the game ran ahead there and the GPU caught up later, in the heavier stretches and in the long frames, with up to a second of finished frames waiting to be drawn. The higher average came from that queue: the picture on screen was up to a second old, and then it froze. A real window that bounds the queue, as most drivers do, should already give the lower figure; that is derived, not measured.
- **Latency.** With the render thread on, `shown_ms` in `city-turn` at 4K falls from 5.6–7.0 ms to 2.7 ms on x86-64, and from 5.6–6.3 ms to 3.5 ms on i686. `shown_ms` runs from a frame being ready to its swap returning. The frames queued on the GPU behind the swap, which `shown_ms` cannot see, fall from up to 131 to at most 2. With the thread off, `shown_ms` now includes the limit's wait, so it is not comparable.
- **1,920 × 1,080.** The GPU keeps up in the city. With the limit and its statistics on (`f64-hd-on-stats`), the deepest backlog in every city window was 1–2 frames, and the wait was 0.000 ms a frame. So in the city at 1080p the limit adds three driver calls a frame and never waits. x86-64 `city-turn` and `city-ahead` FPS:

  | Player and setting | Flights | `city-turn` FPS | `city-ahead` FPS |
  | --- | ---: | --- | --- |
  | new player, limit (auto) | 3 | 118.9, 119.5, 121.2 | 64.6–66.2 |
  | new player, statistics only | 1 | 121.7 | 65.0 |
  | new player, no fences at all | 1 | 121.3 | 67.6 |
  | A3 counting player: the limit plus counting code ([A3](GPU-RESIDENT-GEOMETRY.md#stage-a3-preparation)) | 1 | 122.6 | 66.7 |
  | installed player, this session | 2 | 123.1, 123.6 | 66.5, 68.2 |
  | installed player, earlier acceptance flights | 4 | 122.7–125.8 | 65.8–68.1 |

  `city-ahead` overlaps throughout. In `city-turn` the new player sits 1–3 % below the installed one even with no fences at all, so that gap belongs to the build (code layout) or to the spread between flights, not to the limit's waiting; this few flights cannot separate the two. The counting player, built from the same source with the limit on, ran level with the installed player.

  i686: the limit ran 89.0 and 89.4 FPS in `city-turn` and 49.6 and 50.4 in `city-ahead` (the second flight with statistics), the installed player 90.8 and 50.5 in the same session and 92.1–94.6 and 51.2–52.6 in its earlier acceptance flights. Here too the deepest backlog in the city windows was 1–2 frames and the limit never waited.
- **Pictures.** One 4K capture pair on x86-64: the installed player against the limit, render thread on.
  - Three of the five captures are identical.
  - `ahead-a` and `ahead-b` differ in 5 and 8 pixels, by one step in the green channel only. The pixels are HUD green on row 456, which is the bottom row (228) of the known HUD-ring band at 1080p, scaled to 4K. This is the known one-step HUD-ring noise ([completion checks](GPU-RESIDENT-GEOMETRY.md#completion-checks)). No world pixel differs.
  - The frame logs are identical, compared over 2,844 frames.
  - The frame logs (draws, triangles and packets of every frame) of every other new flight are identical to the installed player's on the same route and size (`g64-uhd-tauto-1`, `g32-uhd-tauto-1`, `g64-rt-1-1`, `b64-hd`), and between the builds.
- **CTest.** Both builds: 132 of 140, the known eight failures. The two new fixtures pass: `native-batch-pixels-gpu-frames` on core sync objects and `legacy-render-pixels-gpu-frames` on `GL_ARB_sync` at OpenGL 1.4, each with the render thread on, a limit of one frame and the statistics.

<a id="gpu-frame-limit-rule"></a>
### How the optimisation rule applies

This is a pacing change rather than an optimisation, but it is held to the [rule](DEVELOPMENT.md#optimisation-rule):
1. **Pictures.** The same drawing calls in the same order. The 4K capture pair and the frame logs confirm it.
2. **Every system.** One path for both builds and both renderers. A driver without sync objects keeps today's behaviour, logged; nothing looks different.
3. **Effect.** It removes the freezes and bounds the GPU queue wherever the GPU is the slower side, on any system and driver. Where the CPU is the slower side (1080p here) it never waits. At 4K in `city-turn` it lowers the offscreen average by 4–13 %, because that average relied on an unbounded queue. Whether to keep it on by default is the user's decision; `GP_GPU_FRAMES=0` restores the old behaviour. *(13 December 2026: the user decided that implemented features are on by default unless the system cannot support them, so it stays on. Without OpenGL 3.2 or `GL_ARB_sync` it stays off and logs why.)*

### Limits

- One flight per case. Run-to-run spread at 4K is a few FPS.
- **Not measured in a real window.** There the driver's own swap throttle may already bound the queue, and the limit should change little: at most it shortens the queue from the driver's depth to two frames. Measuring this would also answer part of the [roadmap's latency item (reference)](HISTORICAL-REFERENCES.md#ref-8c49fefb6a4d).
- **The remaining 40–67 ms frames at 4K** are texture creations that still wait for up to two frames. Avoiding that wait altogether, for example by creating the mipmaps on a texture the GPU is not using, was not attempted.
- **The T43 is not measured.** With its single CPU the limit runs on the game thread. Whether its driver offers `GL_ARB_sync` is not known; without it the limit is off.
