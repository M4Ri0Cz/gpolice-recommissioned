# Gameplay FPS counter

## Current behavior — 2026-11-07

**Graphics Setup → More → Display FPS** is Off / On and persists as
`[Overlay] ShowFPS=false|true`. The existing On preference is retained; presets
preserve this independent choice. OK applies it without restarting, and Cancel
leaves the previous preference unchanged.

The counter is absent from frontend menus, pause screens, movies and loading.
During gameplay it uses the existing white angular glyphs at the top-right of
the game viewport. Hiding the HUD also hides the counter. It has 24-pixel nominal
text cells and an 8-pixel inset measured in drawable pixels, so changing from
640×480 to 3200×2000 does not enlarge it. This is smaller than the former
60-pixel cells at 3200 pixels wide. Numeric text width varies with the number of
digits; glyph height and stroke width remain fixed. HiDPI uses physical pixels,
not desktop logical points; different monitor pixel densities can therefore
change its perceived physical size.

`src/main.c` passes only gameplay presentation events to the measurement owner
and explicitly clears the CRT screen-label path. It suppresses the draw while
paused or while the HUD is hidden. `src/render/fps_overlay.c` lays out fixed
physical cells, then converts vertices to the current logical viewport for
submission. That inverse scale cancels subsequent viewport scaling. The
counter no longer reads original font-size variables or chooses a bitmap atlas;
Original/HD HUD choices therefore cannot resize it. The root configures constant
100% stroke weight and vector glyphs, independently of HUD text preferences.

Measurement still uses successful renderer presentation counts and monotonic
timestamps, updates after at least 500 ms, and resets after a gap over 1500 ms,
a counter reset, a clock rollback or leaving gameplay. Submitted or duplicate
presentation attempts do not count. The counter reports application
presentations; it is not a scanout or input-latency measurement. Drawing it does
not present an extra frame or change V-Sync.

The unit test checks timing, overflow, menu/hidden/disabled states, failed draw
ownership and constant physical layout across eight output resolutions, each
with both native and differently scaled logical coordinates. The GPU fixture
checks actual pixel bounds, no menu pixels, real presentation metadata and
logical viewport changes. Dated final-build GPU and private game coverage is
recorded in [the implementation report](GRAPHICS-MENU-20261107.md).

## Historical implementation and evidence, superseded

The following records preserve the earlier counter, including its former menu
visibility and bitmap/size policy. They are not current setup instructions.

# Native menu and gameplay FPS display

As of 2026-11-03, `[Overlay] ShowFPS` also draws the counter in pre-game menus.
It sits at the top-right of the user's complete drawable, after the
[CRT compositor](CRT-PRESENTATION.md), with no curvature, scanlines, reflection
or glow on the text. It remains there with CRT disabled. The renderer draws
the existing angular glyph segments in physical output pixels; this label is
not recorded in the original frontend command cache. Changes to the label
invalidate final composition, allowing the counter to update on a static menu.
It is absent during FMVs/loading. Gameplay retains the original HUD visibility,
font and spacing policy described below.

`main.c` now observes successful presentation counts for both menus and gameplay,
excluding movies/loading. `gp_fps_overlay_presented` retains the historical
parameter name `gameplay`; root passes counting eligibility in that argument.
`gp_fps_overlay_draw` still receives the actual gameplay phase so the ordinary
HUD counter cannot be drawn inside the monitor too. Menus instead pass the
diagnostic label to `gp_render_screen_label` before the frame ends. The
gameplay-only root-integration example below records the earlier integration;
its rule excluding frontend from the observer is superseded by this paragraph.

`src/render/fps_overlay.c` implements the preserved `[Overlay] ShowFPS=true`
choice using real native renderer presentation counts and monotonic timestamps.
It draws the user's angular HUD glyphs as direct native line primitives when
the original vector conditions are met. Otherwise it submits the original
bitmap font through the native sprite owner. It does not intercept presentation,
alter VSync, copy a rendered image, create a replacement font texture, call the
old renderer or present an extra frame.

The behavior comes from the prior mod's `mod/src/overlay/fps.c` and
`watcom-overlay.S`: gameplay-only white text, `FPS --` while collecting a fresh
sample, one decimal place, a refresh after at least 500 ms, reset after a gap
greater than 1500 ms, six-scale character cells, and a margin of twice the scale
at the top and right. HUD visibility suppresses drawing but does not stop
counting successful presentations. The native implementation also handles
counter resets, a clock rollback, an initial timestamp of zero and unusually
large counters without arithmetic or string overflow.

Read-only source identities:

| Prior source | SHA-256 |
|---|---|
| `mod/src/overlay/fps.c` | `b693de3197bb877dba953dc691bec636948e40ba4932e95d537cccc190cee607` |
| `mod/src/overlay/watcom-overlay.S` | `12d09e6e53c5e39b61407b56f14381c8fcbc6f9602317ea10c8017fd22524f5b` |

## Root integration

The module reads original engine font dimensions and viewport state through the
active engine view's checked reader. It has no SDL dependency. Its calls must be
made on the native renderer's owning thread, inside the active engine frame.

```c
/* Before startup, using parsed user preferences. */
gp_fps_overlay_configure(show_fps, hud_text_stroke_percent, hud_vector_text);

/* At the end of a native gameplay frame, before gp_render_end(). */
gp_render_info info;
if (gp_render_get_info(&info)) {
    gp_fps_overlay_draw(&info, gameplay, hud_is_visible_here, 0);
}

/* Immediately after presentation: menus and gameplay count, FMVs/loading do not. */
if (gp_render_get_info(&info)) {
    gp_fps_overlay_presented(&info, counting_eligible);
}
```

The draw argument `gameplay` excludes frontend and movie frames. The observer's
`counting_eligible` includes frontend menus but excludes movies and loading,
which reset the current sample. Root supplies the pause-aware HUD visibility policy: hiding the
ordinary flight HUD should not accidentally hide readable pause controls.
`gp_fps_overlay_draw()` returns one when hidden or successfully drawn; zero
reports an unsupported layout or a renderer draw failure. Invalid stroke values
outside 50–300 reject configuration before changing preferences. The default is
enabled with stroke 150 and vector text selected. `gp_fps_overlay_reset()` discards an old timing interval
on a deliberate context/session boundary. Diagnostic counts are cumulative.

The native-render target must include `bitmap_text.c`. The focused unit target
links `tests/fps_overlay.c`, `fps_overlay.c` and `bitmap_text.c`; its checked
engine reader and sprite capture are test fixtures. The pixel target adds
`tests/fps_overlay_pixels.c`, `engine_sprite.c` and `native_render.c` in place of
the unit test, linking SDL2 and libm. Both use `src/render` for include paths.
`tests/fps_overlay_fixture.h` is shared fixture data, not a runtime dependency.

`gp_render_info.presented_frames` increments only after the native presentation
path submits a completed frame. `last_present_ns` is captured at that point from
SDL's monotonic 64-bit millisecond clock, represented in nanoseconds. Calling
present again without a new completed frame changes neither field. The overlay
uses their deltas, never render-loop attempts or `submitted_frames`. This is a
rate of successful window-system presentation submissions, not a measurement of
physical display scanout, GPU completion latency or simulation ticks.

## Placement and appearance

The draw call's final argument overrides vector font scale in actual drawable
pixels. Zero selects `current_game_viewport_width / 320`, matching the original width
scaling at `44ADC1..44ADD1`. Thus a 640-pixel viewport uses scale 2 and a
3200-pixel viewport uses scale 10. The original scale 1–32 and viewport bounds
320–8192 by 200–8192 remain checked.

Vector placement uses the current viewport origin and size from `gp_render_info` and
validates that rectangle against the actual drawable. The glyph geometry is
then mapped back to the renderer's current logical coordinates. A large window,
an inset viewport, or different logical and drawable dimensions therefore does
not anchor the label to an obsolete requested resolution. This handling does
not claim that the game's world viewport has acquired native high resolution.

The vector glyphs come directly from `hud_glyphs.h`, shared with the native HUD module
(since 18 December 2026 [shared/hud_glyphs.h](../../shared/hud_glyphs.h), which the sequel's counter uses too),
and retain the prior opaque stroke-weight formula. The nominal text cells and
margin match the prior overlay. At tiny scales or very heavy stroke weights,
ink may extend slightly outside its nominal cell while staying inside the
viewport. All text is white and opaque, matching the old overlay bridge's
255/255/255 and zero effect arguments.

Selection uses the original engine width at `531938`, height at `53193C` and
font scale at `509C74`. Vector text requires `[HUD]VectorText=true`, width at
least 960, height at least 480 and scale at least 3. The native engine frame
replaces the old renderer-callback identity check; the root gameplay decision
excludes frontend and movie frames. Upper bounds remain width/height 8192 and
scale 32, with the original overlay's general lower bounds 320 by 200. Missing
state, invalid dimensions, font scales or non-fitting labels fail explicitly.

All other eligible overlay cases use `gp_bitmap_text_draw()`. This helper reads
the original `509AB0` glyph-origin table and submits the original `514D98` 6×6
atlas at scale 1 or `514DF4` 12×12 atlas at larger scales. Bitmap layout retains
the original engine scale and six-scale cells, including when the presentation
viewport has a different size. Its margin and position are calculated in engine
logical units, and the native sprite path applies original viewport clipping
and origin. No synthetic guest call or replacement glyph image is involved.

`gp_fps_overlay_layout()` and diagnostic `layout` identify the selected path
with `bitmap`, provide the original helper input as `logical_x/logical_y` for
that path, and report the visible nominal cell rectangle in drawable pixels.
The scale field is the original engine scale for bitmap text and drawable scale
for vector text. This makes a low-resolution bitmap fallback visible in logs
instead of reporting an angular high-resolution font that was never drawn.

## Verification and remaining live evidence

`tests/fps_overlay.c` passes optimized and AddressSanitizer/UBSan builds with
warnings treated as errors. It covers exact 500 ms refresh and decimal rounding,
the 1500/1501 ms boundary, duplicate or merely submitted frames, hidden-HUD
counting, disabled configuration, frontend reset, counter and clock rollback,
overflow-safe counters, atomic invalid configuration, failed draw propagation,
offset/scaled viewport layout and 275 vector scale/stroke combinations. It also
checks the exact 959/960 width, 479/480 height and scale 2/3 selection boundaries,
explicit VectorText=false, both original atlas handles, bitmap placement and
original scale, missing data, inactive engine frames, and invalid origin bounds.
The real bitmap helper is linked; the test captures its native sprite outputs.

`tests/fps_overlay_pixels.c` uses the real native renderer, creates completed
frames, presents them on an owned private Xvfb display, and feeds the returned
counts and timestamps into the module. It verifies a measured non-placeholder
FPS label, white pixels confined to the expected top-right region, blank output
when the HUD is hidden or the overlay is disabled, and unchanged counters/time
for repeated presentation without a new frame. Its pacing delay controls the
fixture workload; no FPS result is supplied to the overlay. Both the actual
angular line path and native bitmap sprite path are exercised, including
VectorText=false and the scale 1/2 atlas choices. The bitmap fixture uses a
synthetic atlas, so it proves submission, selection and placement, not the
appearance of original glyph pixels. The bitmap module's separate hash-pinned
`44C184` oracle covers 16,384 original glyph/scale/alpha combinations; the native
resource decoder's original font asset checks are documented in
`NATIVE-PRESENTATION.md` and `NATIVE-RENDERER.md`.
The fixture also transitions game → frontend → game and checks the actual
`last_present_phase` field: beginning or submitting a new frame leaves it
unchanged, successful presentation records that frame's phase, and duplicate
presentation changes neither phase, count nor time. A frontend sample resets
the measurement; the next gameplay presentation starts a fresh interval.

The optimized and sanitized pixel fixtures pass at 0 and 4 samples on Mesa
llvmpipe. The driver explicitly rejects exact 2-sample allocation. Results are
in `local/native-fps-bitmap-vector-phase-pixels/results.json`; the private display was cleaned up.
LeakSanitizer is disabled for the sandbox's traced execution environment.
No game, audio device, user display or user save was used.

These isolated tests establish the module's timing, direct drawing and visibility
behaviour. The root session integration and bounded mission HUD transitions have
since been exercised; [HOTKEYS-20261102.md](HOTKEYS-20261102.md) records F3 hiding
and restoring the HUD including FPS. Broad campaign behaviour and hardware
performance remain separate acceptance questions. The fixture's measured FPS
is not a game performance result.

For a later Windows port, keep the renderer's successful-presentation count and
monotonic timestamp contract, the same native glyph geometry, and the existing
root visibility decision. No COM hooks, platform timer dependency or frame
interception is needed in this module.
