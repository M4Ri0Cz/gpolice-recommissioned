# CRT monitor presentation — 2026-11-03

**Missing or damaged monitor pack — 18 December 2026:** Recommissioned now needs `assets/monitor/GPoliceMonitor.bin` to pass a start-up check (size, signature, dimensions and recorded checksum) as well as the OpenGL 3.0+ renderer. Without it, Graphics Setup skips Recommissioned with the line "Monitor pack missing: assets/monitor/GPoliceMonitor.bin" (or "damaged"), the game shows HD 4:3 and logs `[presentation] [Frontend] Style = recommissioned shows HD 4:3 menus: …`. A pack that passes the check but fails its pixel checksum when the renderer opens it turns the CRT off at that moment instead of stopping the game. The saved `[Frontend] Style` is kept. [HD presentation](GRAPHICS-MENU.md#hd-presentation)

Pre-game menus now appear inside the supplied monitor, including mission
information, loadout and the ordinary loading screen. At the main menu, the room image fills the
output height, stays centred, and crops horizontally as the user's aspect ratio
changes. Other pre-game pages zoom closer with equal bezel visible above and
below the glass. Returning to the main menu restores the wider composition. At widths beyond the supplied image, its outer edges fade into black.
The high-resolution menu masters and text remain high resolution beneath a
480-line VGA-style CRT treatment. The FPS counter is drawn at the top-right of
the user's complete output, after composition, outside the monitor image.

New native profiles select `Style = recommissioned` under `[Frontend]`.
This enables the replacement menu backgrounds and animated monitor. Select
`hd-4x3` for the same backgrounds without the CRT, or `original` for disc
menus. Schema 2 derives `CRT.Enabled` from that choice. See the
[artwork build](../BUILDING.md#menu-artwork-and-crt) for the required source
files and steps to update an existing checkout. `[Overlay] ShowFPS` controls
the counter independently. With CRT off,
movies again obey the existing `[Movies] ScaleToHeight` setting. The reference
software renderer is unchanged; this feature belongs to native OpenGL.

## Presentation sequence

| Content or transition | Result |
| --- | --- |
| First launch FMV | A centred 4:3 display fills the output height, with the CRT treatment and black sides; no room, bezel or reflections. |
| FMV ends into a menu | The camera pulls back over one second and the environment and reflections fade in. The original menu continues drawing during the transition. A skipped FMV uses a shorter 250 ms return. |
| Main menu → Options or another pre-game page | A one-second zoom centres the glass vertically, retaining the room, bezel, reflections and glow at full strength. Nested pages stay at this distance. |
| Return to main menu | A one-second pullback restores the original whole-monitor view. |
| Later FMV begins | The same screen expands over one second while its surroundings disappear; the video remains 4:3. |
| Loading immediately after an FMV | Retains the enlarged CRT view rather than pulling back. |
| Loading from a menu | Uses the closer monitor view, with the environment present. |
| Gameplay, including pause/options over the world | All CRT composition is bypassed; the normal world/HUD/AA path is used. |
| Return from gameplay | The monitor presentation is restored. |

On an output narrower than 4:3 the full-screen movie fits its width to avoid
stretching or cutting off the video. The room and close menu still follow the requested height rule, so
portrait outputs necessarily crop the physical monitor and possibly the menu
sides. Landscape 4:3, 5:4, 16:10, 16:9 and ultrawide outputs retain the
full menu opening. Portrait outputs preserve vertical framing but crop sides. No display mode, refresh rate, HDR mode or VSync preference is
changed by this feature.

## Submenu framing update — 2026-11-03

The user's marked reference requests a closer view on every pre-game page except
the main menu, with symmetrical visible bezel above and below. The new close
anchor crops an 888-pixel-high span of the original room, centred at the glass
centre (1388, 500). Its 816-pixel-high glass therefore occupies 91.89% of the
output height, leaving exactly 36 source pixels, or 4.05% of output height, at
each vertical edge. At 3200×2000 this is about 81 pixels of bezel at both top
and bottom. The close-view scale is always output height divided by 888, independent
of output width. It remains 91.89% of output height at every resolution and
aspect ratio. On outputs narrower than the 4:3 opening, the sides crop instead
of shrinking the glass; the bezel above and below remains equal.
The main-menu anchor still uses the original 1191-pixel room height.

`frontend_background.c` records the identity of the full-screen original image
when it is drawn, regardless of whether replacement artwork is enabled. The
root menu requires general-menu image 1422, descriptor 0x506BE7 at 0x506C18
and no active panel at 0x506C1C. Opening Load Mission or Training retains
0x506BE7 but sets the active panel to that descriptor; Options instead uses
0x506B6E. This three-part check prevents those submenus and a stale root
descriptor during briefing or loadout from being classified as the main menu.
`main.c` chooses wide or close framing in the overlay callback after those
image draws; native debug subpages also select close framing. The session
begin hook only selects gameplay/loading, avoiding competing camera changes
within one frame. Movie frames keep their existing independent owner.

`crt_presentation.h` now has three geometric anchors: main menu, submenu and
standalone movie. It interpolates the camera and environment opacity separately.
Main-menu/submenu movement holds environment opacity at one; movie transitions
fade it to zero. An interrupted transition starts from both current values,
so cancelling a movie or quickly backing out of Options does not jump the
camera or reflections. The composition cache and idle animation checks include
both values. No new shader pass, image readback or per-frame allocation was
introduced. The FPS label remains in physical output coordinates. The existing
`[CRT] Enabled=false` switch disables this zoom along with the whole effect.

The later [Training and Load Mission correction (reference)](HISTORICAL-REFERENCES.md#ref-e80a156ffb0b)
uses the original active-panel pointer at 0x506C1C. Private 3200×2000 captures
show both screens at the same close anchor as Options, with symmetrical bezel,
retained reflections and the outer-screen FPS counter. In both cases Cancel
returns to the wide main-menu view. This also works while replacement artwork
is disabled because the classifier reads the original full-screen image identity.
The actual original-artwork display path was not separately captured in this
follow-up. The user INI remains byte-identical.

Validation and build identities for this follow-up are recorded separately in
[submenu zoom evidence (reference)](HISTORICAL-REFERENCES.md#ref-a9b63218f94b). The follow-up passes all 112 native CTests, 92,007 deterministic timing/geometry
checks and all eleven existing GPU matrix resolutions. Added pixel checks retain
neutral lamp reflections at the close anchor and verify the enlarged input
bounds. Private captures at 3200×2000/120 Hz show main → Options → Sound Setup
→ main, with the wide framing restored. At 1920×1080/60 Hz they show Mission 2
briefing, loadout and transition into unprocessed gameplay. All owned native
children and silent-audio resources were cleaned up. These are private display
checks, not physical-panel or full-campaign acceptance. The live INI was preserved
byte-for-byte. The original implementation measurements below remain historical
evidence for their original build. Recovery for this follow-up is the matching executable under
`local/crt-submenu-zoom-20261103/baseline/build/`; the live INI is not changed.
Do not restore unrelated source or settings from the earlier CRT baseline.

## Height consistency across screen shapes — 2026-11-03

The close anchor originally reduced its scale on sufficiently narrow screens
to keep the whole 4:3 opening visible. That made its vertical size depend on
aspect ratio. The close anchor now always uses output height divided by 888,
so the glass is 816/888, or 91.89%, of output height at 640×480, 3200×2000
and portrait resolutions alike. The scene origin still centres glass at half
the output height, keeping 36/888, or 4.05%, of height as bezel at both edges.
The wide main menu already used output height divided by 1191 and is unchanged.
Movie framing retains its separate 4:3 fit rule.

When the screen is narrower than the close opening's 1088/888 aspect ratio,
there is no way to display its full width at that fixed height without
stretching. The compositor clips equal amounts at the sides; pointer positions
outside the visible output remain unreachable. The original 4:3 menu remains
fully visible on normal landscape shapes, including 4:3 and 5:4. This change
adds no GPU work. The updated pure test passed 108,369 timing, geometry and pointer checks
at ten simulated refresh rates and thirteen output shapes, including 1:1,
3:4 and 9:16. Four focused native CTests passed. A private 1200×1600/60 Hz
Sound Setup capture shows the expected equal top/bottom bezel, symmetric side
crop, readable central controls and physical top-right FPS label; its owned
native and audio processes cleaned up. This does not validate the physical
panel or every game path. Results and limits are in [height consistency evidence (reference)](HISTORICAL-REFERENCES.md#ref-a91f25983cca).

## Choice of CRT model

The supplied research document was read as supporting research, separately
from the user's instructions. The design takes useful principles from
[CRT-Royale](https://docs.libretro.com/shader/crt_royale/) (beam width, phosphor
structure, linear-light spread),
[CRT-Easymode](https://github.com/libretro/slang-shaders/blob/master/crt/shaders/crt-easymode.slang)
(a compact image reconstruction),
[Guest Advanced HD](https://github.com/libretro/slang-shaders/blob/master/crt/crt-guest-advanced-hd.slangp)
(high-resolution input under CRT treatment), and
[Mega Bezel](https://github.com/HyperspaceMadness/Mega_Bezel)
(content-dependent bezel illumination). All shipped GLSL is an original,
small implementation; these projects are references, not imported dependencies.

A clean progressive RGB PC display suits this art better than composite video
noise, interlacing or exaggerated chromatic distortion. Temporal rolling-beam
and long-persistence effects such as
[CRT Beam Simulator](https://github.com/blurbusters/crt-beam-simulator) depend
on output refresh and scanout behaviour. They are deliberately omitted from
this SDR, arbitrary-refresh design. There is no black-frame insertion,
refresh-locked flicker, animated interference or frame-history ghosting.

`crt_composite.glsl` reconstructs three horizontally adjacent samples with a
small 0.24/640 source-coordinate offset. It does not resize the master to
640×480. The vertical beam is the first harmonic of an energy-normalized
Gaussian line comb at 480 lines. Its width increases with brightness, from
0.29 to 0.46 line spacings. A restrained RGB dot pattern uses 550 triads across
the glass. Both structures are integrated or faded when the output pixel
footprint cannot resolve them, preventing strong moiré at smaller resolutions.
The optical coordinates follow the glass through a zoom, rather than crawling
independently over screen-space pixels.

The shader decodes approximate SDR gamma 2.2, combines light in linear space,
then encodes to RGB8 output. A narrow beam core contributes 96.5% and a spatially
blurred image 3.5%; black input stays black away from reflections. Two separable
blur passes use fixed 320×240 RGBA16F targets, with five bilinear taps each.
The same small blurred image drives local coloured light around the bezel.
It follows the nearby content instead of painting a constant blue halo. This
is an efficient optical approximation, not a measured physical monitor model
or a colour-calibrated simulation of a named CRT.

The supplied screen tint is excluded completely. Two elongated neutral lamp
cores and wider diffusion halos are recreated procedurally at the positions
in the source image. They are added after the beam and phosphor calculations,
so they behave as glass reflections rather than being scanlined. Their
brightness stays independent of the displayed video and fades only with the
environment; bright content can naturally reduce their visible contrast.

## Geometry, input and ownership

The preserved source image is 2773×1191. The measured 4:3 opening starts at
(844,92), with width 1088 and height 816. `crt_presentation.h` owns the pure
geometry and monotonic-time state machine. *(Since 17 December 2026 it is
[`shared/crt_presentation.h`](../../shared/crt_presentation.h), one copy for both games; before then each
game kept a byte-identical copy.)* The resting environment scale is
output height/1191. Full-screen scale fits the opening to the output while
preserving its aspect ratio. Camera motion interpolates the environment
origin and scale with a one-second smoothstep; interruptions continue from
the current position. Timing never advances by a fixed amount per frame.

A 0.018 cross-axis barrel term and a 1.018 safe-border scale give mild curvature
without losing the menu corners. The same inverse mapping converts absolute
physical coordinates back to logical coordinates for HLE/User32 consumers. The HLE
screen adapter performs its existing HiDPI conversion first, then invokes the
optional native point transform. Points outside the glass return (-1,-1)
rather than activating an edge button. The original game menus use DirectInput
relative movement, not User32 cursor positions: their accumulated logical
cursor and controls are drawn together through the same CRT mapping. Those
deltas, sensitivity, capture and keyboard navigation are unchanged. An absolute
jump by a test helper is therefore not a valid way to place the original menu
cursor; use relative motion and a button-only click. See
[the original input contract](INPUT-ADAPTER.md#original-menu-relative-motion-check).
The checked-in `pcrecomp-screen-transform.patch` reproduces the HLE seam; no
host pointers or platform-specific input access enter the geometry code.

`native_session.c` selects loading or gameplay from the explicit native
phase/loading owners; the overlay in `main.c` selects the current menu framing
after original image draws; `movie_frame.c` selects video. The decoder, movie queue,
audio clock, skip handling and original game loop keep their ownership.
The renderer owns GL programs, the lossless room texture, a full-output RGB8
composition target and the two small glow targets. It opens and frees them
with the GL context and recreates output storage when drawable size changes.
Framebuffers and shader compile/link errors are reported explicitly. With CRT
disabled the monitor package is not opened and no CRT shaders/glow targets
are created. A missing or damaged enabled package fails visibly at startup,
instead of silently accepting an incomplete presentation. *(18 December 2026:
superseded. It now greys out Recommissioned and shows HD 4:3 with a log line;
see the note at the top.)*

The ordinary native frontend first draws at output resolution into its own
retained 4:3 source target. CRT never writes into that target. Its full-output
composition is selected only after the original draw and AA resolve, so
gameplay, textures, shadow passes and source command comparison remain intact.
Original menu colour changes and highlight pulses still invalidate that
comparison. Identical source frames reuse the small glow texture. Identical
final composition also reuses the output unless camera position, environment,
dimensions or the external FPS label changed. A changed composition must be
presented even when the source command stream was identical.

The SDL event watch only publishes an atomic movie-skip hint. It does not
mutate GL state or the camera state from the input thread. Idle movie/menu
camera updates can redraw a retained source between decoder frames, paced
using SDL's reported display refresh (60 Hz fallback when unavailable).
The game and video remain on their existing timing paths. The FPS observer
counts actual successful native presentation calls; that is not a physical
panel scanout or a guarantee of display refresh matching. An entirely static
menu can therefore show 1–2 FPS while its retained image remains visible.
This is the idle presentation rate, not the GPU's maximum rendering capacity.
Original highlight animation and cursor movement continue to produce frames.

## Reproduction and verification

`scripts/build_monitor_pack.py --check` verifies the unmodified source PNG,
research ODT and lossless RGB package. `scripts/build_crt_shaders.py --check`
verifies that the C shader strings exactly reproduce the readable GLSL files.
After a shader edit run the latter script without `--check` before building.
Future packages must include `assets/monitor/GPoliceMonitor.bin` beside the
existing asset tree; see the [asset notes](../assets/monitor/README.md).

The original implementation's pure C test covered 90,999 timing/geometry/input checks, including interrupted
transitions, direct movie-to-loading, gameplay bypass, eleven output shapes
and time sampling at 24, 30, 50, 60, 75, 90, 120, 144, 165 and 240 Hz.
These are deterministic timing simulations, not hardware refresh tests.

The private Intel Iris Xe/Mesa 26.0.8 GPU matrix passes at 640×480, 800×600,
1280×720, 1280×1024, 1920×1080, 1920×1200, 2560×1440, 3200×2000,
3440×1440, 3840×2160 and 5120×1440. Pixel checks cover neutral reflections,
black preservation, content-coloured spill, height-fitted video, FPS above the
glass, curved input mapping, unchanged-source camera animation and settled
frame reuse. They also require every gameplay test pixel and disabled-CRT
frontend pixel to match the unprocessed source. The disabled test deliberately
supplies a nonexistent monitor package to verify that it is not accessed.

The GPU fixture's forty changing full-screen colour frames measure complete
draw/CRT completion using `glFinish`, excluding image readback. The matrix
recorded 0.807–3.939 ms per frame, including 3.939 ms at 3200×2000 and 3.591 ms
at 3840×2160. These are bounded fixture timings, not the incremental CRT cost,
whole-game FPS, VSync behaviour or a promise for other GPUs. The user's actual
panel was read as 3200×2000 at 119.97 Hz; private displays do not validate its
physical motion, brightness or subpixel arrangement.

Detailed runtime evidence and final build identities are recorded in
[the evidence file (reference)](HISTORICAL-REFERENCES.md#ref-bb3336e1f2f7). The initial small-size
GPU run exposed an overly strict integer-coordinate test tolerance at 800×600;
the corrected bound accounts for physical-to-logical pixel rounding. A source
review also caught static-frame presentation suppressing a moving camera;
the final GPU fixture exercises that regression explicitly.

The full native suite passed 106 tests, and the subsequently added monitor
source/package CTest passed separately (107 covered targets in total). The
90,999 state checks also passed AddressSanitizer/UndefinedBehaviorSanitizer;
leak detection was disabled because the execution sandbox prevents LeakSanitizer's
process inspection. The framework patch stack replayed exactly with no live
framework files changed by verification.

Private actual-game checks covered 3200×2000 at 120 Hz, 1920×1080 at 60 Hz,
and Wayland menu input at 3200×2000/144 Hz. Captures show the main menu,
Mission 2 briefing, rotating loadout model, active flight, pause and return to
menus. Later CAM1A video is enlarged without reflections. A 162-second natural
intro run completed the first decoded INTA stream and continued into the
original INTH sequence; it is not evidence that all startup videos reached the
final menu naturally. The skipped-intro path reached the menu repeatedly.
The CRT-disabled actual-game check at 3440×1440/144 Hz shows the ordinary
4:3 menu with the FPS counter in the outer top-right corner.

The original menu's single-event activity timer made an absolute pointer test
invalid and a one-shot relative test unreliable. Sustained relative movement
then placed the original cursor hotspot at logical (320,320), and a button-only
click opened the visible Options screen. No input behaviour was changed to make
the test pass. All final private sessions report no surviving native child and
complete owned audio cleanup. Runs end by scoped harness termination, not a
claimed ordinary Quit Game acceptance. Direct FMV-to-loading view retention is
covered by state and GPU tests; every campaign transition is not runtime-tested.

## Limits and recovery

This implementation targets SDR and OpenGL 3.3. Smaller outputs intentionally
show less visible scanline/phosphor structure to protect legibility. Extreme
portrait cropping follows the selected height rule. The source room remains
a two-dimensional image: the camera scales it rather than inventing parallax.
Glow is a local image-driven approximation; there is no traced room lighting.
Only the two supplied lamp reflections are simulated. Physical display tuning,
subjective appearance, every campaign/debrief sequence and other GPU/Windows
drivers remain separate acceptance work.

Turn `[CRT] Enabled=false` off first for comparison. The implementation baseline
is preserved under `local/crt-monitor-20261103/baseline/`, including the previous
executable, live INI, source, guides and HLE files. A complete binary rollback
must also remove the new CRT section from the old parser's INI, or restore its
matching saved INI while preserving any later user edits. Do not revert the
whole repository: unrelated in-progress native work predates this change.
Private checks use copied saves, an owned headless display and hardware-free
silent audio; the user's ordinary saves and desktop session are preserved.

## Selective interface bloom — 2026-11-06

Selected menu lettering/control textures and native debug-menu text now receive a restrained halo before CRT composition. This selection excludes background artwork, films and the external FPS label. CRT.Enabled retains its independent behaviour; turning it off retains the new selective menu halo when Bloom is enabled. See [the UI pass](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06).
