# Direct native renderer

The current Windows upstream-1002 integration and its validation scope are
[documented here](WINDOWS-UPSTREAM1002.md). Earlier Windows correction records
retain their named checkpoint; use the upstream helper contract for new lifts.


The [projection range correction](LIGHT-STREAKS.md) prevents malformed source
coordinates before GL submission; it does not filter suspect geometry in the
renderer. Optional image/draw replay is compiled out unless explicitly enabled
with `GPOLICE_LIGHT_PROBE`. Captured images and diagnostic runs are not FPS
benchmarks or proof that all graphical artifacts are absent.


<a id="texture-tags"></a>
## Texture tags and the tagged-draw hook · 15 December 2026

*Built and checked with the [missiles' flight effects](WEAPON-EFFECTS.md#flare).*

[native_render.h](../src/render/native_render.h) gained two calls, used so far only for the lens flare of the remastered effects:

- `gp_render_texture_tag(texture, tag)` stores a small number (1 to 255; 0 clears it) with a texture's image. It flushes pending draws first, fails with `Invalid texture tag` for a number above 255 or a texture that does not exist, and the tag lasts until the texture's pixels are replaced or the texture is released.
- `gp_render_tagged_draws(hook)` installs one hook; `NULL` removes it. In `draw_packet()` in [native_render.c](../src/render/native_render.c), after a packet's vertices and indices have been validated and after scoped draw suppression, a packet whose texture carries a tag is offered to the hook with the tag, the material, the vertices, the visibility and the fog colour. A hook that returns nonzero has drawn the packet's replacement itself and the packet is dropped; a hook that returns 0 leaves the packet to be drawn as it is. The hook's own draws must be untextured or use untagged textures, so that they are not offered to it again. Stored frontend commands that are replayed are not offered.

The call sits in the packet path that the full and the legacy renderer share, so a hook works on both. With no hook installed, or no tagged texture, the path is as before: one test of a pointer for each textured packet. [engine_texture.c](../src/render/engine_texture.c) sets the tag when it uploads one of the four lens flare images, which it knows by fingerprint (`gp_weapon_fx_flare()` in the generated [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d)); HUD and font images are never asked. If setting the tag fails, the upload fails with the renderer's error like any other upload error.

<a id="texture-name-checks"></a>
## Texture registration and diagnostics · 14 December 2026

In [native_render.c](../src/render/native_render.c), `new_texture_name`
clears the destination, requests one name and reports the purpose if the
result is zero. Scene attachments, fallback images, masks, bloom, effects,
headquarters and CRT targets use that check. [SMAA](../src/render/native_smaa.c)
checks its own dispatch table's result. The [flight shutter](FLIGHT-BLUR.md#shutter-allocation)
also checks a group of five. Both recorded modes use the same
[reservations](RENDER-THREAD.md#texture-name-pool). Direct calls check their
results too.

An RGBA upload publishes its native handle only after obtaining a name and
passing the existing upload checks. The low 16 bits select a nonzero image
slot. The high 16 bits identify that slot's generation. A zero draw handle
requests the white fallback. Failed draw lookups now distinguish a bad slot,
a generation mismatch, a missing GL object and a missing white texture. An
invalid index is rejected before indexing the registry. These checks do
not add a synchronous driver query to every draw. A queued driver error may
still surface at a later synchronisation point.

## Ordered draw submission and vehicle shadows — 8 November 2026

Each stream flush applies the full state to the first ordinary draw. Consecutive draws reuse matching material uniforms, texture bindings, emission buffers and depth/blend settings. The smoke pass owns its bindings and ends this reuse. World geometry and vehicle faces keep their submission order. The mixed-height shadow pass resets its stencil winding counters as it folds each batch into the union. The flat shadow pass uses a tighter scissor rectangle when all receiving heights agree and a conservative caster projection is available. [Traffic render path](TRAFFIC-DENSITY-20261106.md) · [Shadow bounds and fallback](SHADOWS.md) · [4K performance and haze timing](TRAFFIC-SHADOW-4K-20261108.md)

## Graphics style refresh after mission return — 2026-11-07

HUD/menu switches rebuild existing GPU images from retained indexed texture
sources, rather than suspending them and reopening original mission resources.
This keeps the original archive loader untouched while outside its load phase.
See [the error mechanism and validation](GRAPHICS-REFRESH-20261107.md).

The [expanded Graphics Setup menu](GRAPHICS-MENU.md) applies validated AA and
sampler changes between completed frames. It refreshes HUD/menu texture owners
without restarting, selects Original versus Atmospheric haze independently of
radial fading, and supports the six documented filtering choices. Triple-buffered
presentation remains unavailable; SDL swap interval alone does not establish it.


## Distance update — 2026-11-07

[Player-centred radial distance](PLAYER-DISTANCE-20261107.md) supersedes the
forward-depth world fade. The existing atmosphere coverage pass owns distance
even in clear air or with Haze off; cockpit/interface layers stay excluded.
The [follow-up repair](RADIAL-DISTANCE-REPAIR-20261107.md) keeps those radii
independent of the original city pitch allowance. Opaque replay and transparent
shaders both use interpolated clip W instead of recovering distance from depth24.

## Extreme frontend-return lifetime — 2026-11-07

Frontend return retains uploaded images and registration references. The resource-copy cache now reuses unleased dependency metadata instead of failing after accumulating 4,096 distinct handles. This repairs the reproduced Extreme menu-return abort without changing texture capacity or image ownership. See [the detailed repair guide](MENU-RETURN-CRASH-20261107.md).

## Graphics capability and palette identity repair — 2026-11-07

The native callback now advertises the 16 MiB legacy selection threshold, allowing
Extreme/V_HIGH assets. The native texture owner also recognizes exact original
gamma variants before assigning existing bloom masks/gains. See
[effective options and validation](GRAPHICS-OPTIONS.md) and
[selective bloom](SELECTIVE-BLOOM.md#gamma-independent-source-selection--2026-11-07).


## World-anchored dome haze — 2026-11-06

Haze uses the active dome's stored colour, starting at 40% of its height and
reaching full density at 80%. Its horizon follows the active draw-distance fade.
After shadows, captured opaque geometry replays against exact scene depth;
stencil admits each covered sample once, and a depth-1 triangle handles sky.
The November 7 optimisation stores exact 16-byte positions, trims replay-only
primitives wholly outside the padded haze scissor, and uploads one compact
position/index buffer. The atmosphere shader and 40%–80% profile are unchanged.
This replaces multisampled depth fetching, preserves AA coverage and allocates
no haze image. Spanning faces survive the original centre-depth rejection until
their nearest vertices pass the configured boundary. Transparent effects use
their own depth before bloom; cockpit/UI remain separate. See [the current guide](WORLD-HAZE-20261106.md)
for ownership, original-mode comparison, validation and remaining coverage.

The November 7 refinement starts collection before recursive dome/city drawing
at `4719AF` and keeps fade endpoints in the camera-projected depth domain.
Static sub-code-value dither reduces haze banding, using premultiplied colour
blending with no extra pass or image. Haze eligibility is part of material
batch compatibility. See the [building-top and banding correction](WORLD-HAZE-20261106.md#building-tops-and-colour-bands--2026-11-07).

## Selective interface bloom — 2026-11-06

HUD/menu emission uses explicit source metadata and reduced gain in a separate post-world pass. Generic UI, cockpit and background artwork remain unclassified. The pass reuses targets and runs before SMAA/CRT; cached menu frames never re-add their halo. See [implementation and limits](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06).

## Complete bloom coverage audit — 2026-11-06

Selected plain world faces now carry an explicit emission gain through both linked adapters and all six polygon variants. Batch identity includes the gain. The source gate precedes vertex tint, preserving dim red/fading emitters. All four dome-grid textures and the reviewed animation/window/vehicle families participate in the existing emission attachment and compact filter. See [implementation and validation](SELECTIVE-BLOOM.md#complete-source-and-draw-path-audit--2026-11-06) and [audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-7ef2742b6cbf).


## Bloom coverage correction — 2026-11-06

Bloom texture identity now tolerates only the observed lowest palette-step change: decoded RGB 0/4 canonicalize to 0 for hashing, while alpha/dimensions/other colours remain exact. This leaves drawing and depth/blend policy unchanged and restores missing runtime effects/lights/windows. Six b15/b18/b19 masks extend explicit content coverage. See [cause, implementation and limits](SELECTIVE-BLOOM.md#coverage-correction-from-user-comparisons--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-112cc815df0f).


## Combat polygon correction — 2026-11-03

The linked textured decoder now follows the original endpoint and texture-coordinate
selection for disconnected or repeated edge endpoints, addressing the reported
Mission 4 first-shot polygon rejection. Memory, cycle and capacity guards remain.
See the [implementation and validation](NATIVE-TEXTURED-VARIANTS.md#combat-edge-stream-correction--2026-11-03)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fb1b92fd497), including the exact-encounter
reproduction limit. Haze and Lensflare remain enabled.

## Haze and Lensflare restoration — 2026-11-03

[Haze and Lensflare](HAZE-LENSFLARE.md) explains the native capability correction,
original region-coloured horizon and flare paths, CFG ownership, verification
and remaining visual limits.

This renderer consumes the engine's prepared polygons, original TEX/PAL/BMP
resources and scene material data directly. It owns SDL's OpenGL context,
shaders, GPU images and RGB8/depth24 framebuffers. It does not consume D3D
execute buffers, convert Direct3D calls, load a graphics DLL, patch executable
memory, or upload a software-rendered world as its native gameplay output.

The active backend renders actual 3200×2000 RGB8 gameplay on Intel Iris Xe.
The user's current profile is nearest filtering, 2× MSAA, 4× AF, enhanced
shadows on and VSync off;
resolution, detail, distance and FOV are preserved by the later performance and
edge fixes. The 45 guarded primitive entries and native resource/material
ownership are implemented. The existing G-Police: Recommissioned shortcut selects this
backend through the native INI. See NATIVE-BASELINE.md for the current feature
matrix and the latest DEVELOPMENT.md entries for binary/test identities.

The earlier Stage 3 executable `182e31e1` passed 85/85 host checks and 14 Intel
GPU fixtures at exact 2× MSAA, including repeated mission/menu lifecycle on
X11 and Wayland. Its optional C060 shadow crop had 4,595 darkened pixels and none
brightened; enhanced shadows were disabled in that historical user profile.
Those are historical settings/results, not the active binary or AA setting.
Full campaign progression and physical controller testing retain their separate
user/device acceptance boundaries.

`local/stage3/native-wayland-highres-msaa-03/` contains the first verified
selected-resolution flight: live engine dimensions and projection are3200×2000,
not just the compositor dimensions. Full-colour RGB8 output retains the original
indexed source artwork; it is not an8-bit indexed framebuffer. The captured
frame22 contains more than256 colours. Original low-resolution texture detail
is intentionally preserved rather than replaced with invented artwork.

## Frontend CRT output

The [CRT compositor](CRT-PRESENTATION.md) is a separate frontend-only output
stage after the ordinary retained frontend target. It uses original GLSL 3.3,
one full-output RGB8 target and two 320×240 RGBA16F glow targets. Gameplay
bypasses it, including pause overlays and selected MSAA/SMAA. Source-frame reuse
remains authoritative for original draws; camera/label changes independently
invalidate final composition. The menu FPS counter is drawn after that stage
in whole-output coordinates. Resource creation, resize, error and teardown
ownership remain on the native GL context thread.

## Single-sample diffuse smoke experiment

The native source includes an opt-in, full-resolution smoke layer for AA off,
2×/4× MSAA and SMAA. It preserves consecutive draw order and replays MSAA edge
pixels on the original target. **It is disabled by default:** whole-frame GPU
measurements regressed on the current Intel GPU, despite pixel-exact fixture
results. The previous normal executable remains installed. See the
[smoke implementation and measurements](SMOKE-PASS-20261102.md) for classification,
resource ownership, compositing, test scope and the developer-only switch.

## Current world layers and shadows

The current material adapter gives projected world geometry a common depth
policy and effective scale. Opaque world surfaces, including external vehicle
hulls, test and write depth. Blended effects test without writing. Cockpit
geometry switches to its explicit foreground layer after world completion;
the HUD follows. This avoids using unrelated per-model depth scales to compare
buildings and the player ship. All six untextured indexed/clipped adapters now
use this projected path as well; their former bypass left visible facade colour
without depth. See the [facade correction](NATIVE-POLYGON-VARIANTS.md#world-depth-and-shadow-occlusion--2026-11-05).

The default GPU stencil shadow path observes eligible opaque world draws,
reconstructs receiver bounds and preserves their original screen/depth vertices.
Debris uses a compact mesh for its selected original polygon, with the same local
pivot as the visible piece. Both ordinary and fragment draw paths supply poses
and receiver ownership; registry collection covers unseen pieces. Immutable
fragment arrays keep GPU source caching distinct from the parent hull. See the
[debris report](SHADOW-DEBRIS-20261103.md) for validation and remaining limits.
The CPU selects vehicles and nearby whole receiving triangles. GPU shaders
receive poses whose original animations continue within shadow draw range even
when their meshes are out of view. The animation check runs before the drawing
pass and does not mark models visible; [the shadow guide](SHADOWS.md) explains
its conservative range and recording semantics. GPU shaders
transform/project source meshes, build downward volumes where needed, and use
stencil counts to combine coverage and remove projection below higher surfaces.
Exactly horizontal receiving sets avoid volumes through direct GPU projection.
The packed framebuffer uses RGB8 colour and depth24/stencil8 with the exact
selected MSAA count.

The 2026-11-03 edge feather uses a reusable full-resolution R8 GPU coverage mask,
sharing the scene depth/stencil attachment. Flat projection writes the mask in
its existing draw; volume coverage adds one stencil-tested mask draw. MSAA
coverage resolves at the same resolution. `[Shadows] SoftnessPixels` now selects
any whole-number radius from 0 to 512. Hard edges (0) are the parser/template
default and checked live value; positive widths are experimental/debug only.
*(10 December 2026: retired. `main.c` passes a radius only when the hidden
`EnableAbandonedSoftShadows` flag is set; [retired soft shadows](SHADOWS.md#retired-soft-shadows).)*
Six pixels retains the original 49-fetch shader. Other positive
widths use a horizontal GPU filter into R16F and a vertical filter during receiver
replay. Both remain full resolution and preserve exact depth/stencil protection.
Interior opacity is 179/255; very broad filtering can make small shadows lighter
throughout. See [the custom-width report](SHADOW-WIDTHS-20261103.md) for implementation
and correctness checks. No rendering-cost tests were run for that update.

Final compositing uses original receiver vertices with `GL_EQUAL`, configured opacity,
no depth writes and no polygon offset or receiver lift. Blocker caps use those
original depth coordinates too, with an inward precision allowance; the
[implementation guide](SHADOWS.md) explains why. The previous CPU path remains
selectable with `GP_SHADOW_BACKEND=cpu`, including its constant `0/-1` decal
bias and two-world-unit receiver lift. Those are CPU fallback details, not
settings used by the new GPU composite.

Vehicle receiving excludes only the casting owner and its attachments. It does
not exclude all vehicles or use a size threshold. First-hit occlusion is limited
to collected opaque surfaces, so camera-culled/back-facing roofs and keyed
cutouts remain a known boundary. The complete architecture, caches, bounds,
failure paths and source map are in [SHADOWS.md](SHADOWS.md). The latest
[receiver report](SHADOW-RECEIVERS-20261102.md) records 97 CTests and bounded
GPU/private-gameplay checks; the Stage 3 counts below remain historical.

## Implemented source

| Source | Responsibility |
|---|---|
| `src/render/native_render.c` | SDL GL 3.3 core context, direct triangles, perspective UVs, RGB8/depth24, classified opacity, scene fog, viewport, texture ownership, exact MSAA selection and presentation |
| `src/render/engine_geometry.c` | Checked original projected edge/vertex topology, RGB6 flat faces, normalized original UV domain, per-face tint, depth mapping and bounded fan triangulation |
| `src/render/engine_texture.c` | Strict original indexed resource decoder and native GPU cache; resource leases, generations, palette changes and removal |
| `src/render/engine_sprite.c` | Source image/destination rectangle cropping with original integer truncation and direct normalized image UVs |
| `src/render/engine_lines.c`, `engine_line_variants.c` | Six original line callbacks: native GL lines or original prepared quads, original palette/gradient/opacity semantics |
| `src/render/oem_resources.c`, `oem_runtime.c` | Actual original allocator headers, balanced resource pins, checked host reads, canonical immutable leases and revisions |
| `src/render/movie_frame.c` | Original queued Y/Cb/Cr movie frames, byte-exact RGB8 conversion, native image ownership and presentation; codec/audio/timers stay original |
| `src/render/frontend_background.c`, `frontend_art.c` | Original image registration and direct BGR555 image textures, chosen master artwork and original background callback semantics |
| `src/render/native_session.c` | Explicit native backend selection, native logical surface initialization, material state, phase, frames, clear/present, cache reset/suspend/prepare |
| `src/render/engine_bridge.c` | Explicit native frame/resource attachment and supported original primitive entries; unsupported active paths abort with a diagnostic |
| `scripts/integrate_native_render.py` | Original executable and complete generated-function hash guards; source-only, repeatable integration |

OpenGL is resolved through `SDL_GL_GetProcAddress`. The module requires no GL
import library or platform graphics wrapper. SDL owns the window; the module
owns its context. Calls must remain on its video thread. Screen open expects
zero on success, while `gp_render_open` returns one: the screen adapter must
return `gp_render_open(window) ? 0 : -1`.

`gp_render_configure` only stores options. Call `gp_render_prepare_window`
after SDL video initialization and before window creation; it checks each
requested attribute. `gp_render_open` validates that the actual context is
OpenGL 3.3 or newer with a core profile and rejects a compatibility profile.
The screen prepare adapter returns `gp_render_prepare_window() ? 0 : -1`.
The screen's native open/present/close hooks serve an explicitly selected
native renderer. They publish the drawable-pixel viewport
through `hle_screen_native_view` to preserve pointer mapping on HiDPI windows.
The native screen path has no reference 15 ms limiter; the module presents
only a completed dirty frame. `presented_frames` and `last_present_ns` advance
only after submitting that frame with `SDL_GL_SwapWindow`; the timestamp uses
monotonic SDL ticks at millisecond resolution. These are window-system
submissions, not measured physical scanout. Source/close ownership must release resource
caches before destroying the context. Context replacement requires rebuilding
the cache; GPU handles are never serialized into a save.

## Image and material semantics

* World output uses RGB8 colour and a depth24 attachment. Opaque/cutout
  geometry tests and writes depth. Blended/additive effects test depth without
  writing it; UI disables depth. This is explicit per draw, not forced global Z.
* Cutouts discard alpha below 0.5. Transparent source pixels preserve their
  palette RGB; filtering tests remain necessary for edge quality.
* Native textures are RGBA8. Nearest, bilinear and crisp filtering are native
  sampler choices. Crisp uses nearest magnification and trilinear mipmapped
  minification with configured anisotropy. Per-resource nearest exceptions
  suppress mipmaps and anisotropy, including staged font textures whose
  nearest-only policy survives deferred upload.
* Gameplay MSAA accepts 0, 2 or 4 samples only when the driver allocates that
  exact count. Frontend output remains single sampled. The test Mesa driver
  allocates four samples for a two-sample request; that request is explicitly
  rejected rather than mislabeled as2×. Exact2× allocation and material
  pixels pass separately on the actual Intel GPU. Native SMAA is also available;
  see NATIVE-SMAA.md. MSAA and SMAA are mutually exclusive.
* Frontend logical coordinates remain 640x480 with exact centered 4:3 fit:
  3200x2000 yields 2664x1998 at (268,1). World drawables are independent of that
  frontend layout. Renderer fit tests do not prove the game camera's FOV.
* Gameplay draws are queued in bounded, adjacent runs when primitive, texture,
  complete material, fog colour and visibility match exactly. Vertex and index
  order are preserved, including transparent primitives; batches flush before
  texture changes, readbacks, shadow suppression transitions and frame end.
  Frontend command reuse is unchanged. `GP_RENDER_BATCH=0` disables this native
  grouping for diagnostic pixel comparisons. `submitted_packets` counts logical
  packets and `draw_calls` counts actual GL submissions; `GP_RENDER_PERF=1`
  reports both and compatible run lengths. Batching can defer GL errors until
  a flush; that failure propagates and prevents further draw submissions.

The original `4A3DF2..4A3E33` upload loop establishes low nibble first for TEX
flag `0x4`; otherwise indices are eight-bit. The palette header is four bytes,
RGB6 entries follow, and bitmap pixels start at byte 12. Each RGB6 channel is
multiplied by four, matching the original, not expanded to full 255. TEX bit0
becomes the original index0 colour key; opaque black stays opaque. Dimensions,
header version, palette counts, spans and indices are checked before output.

Actual asset evidence: `tests/native_render_assets.py` validated **2,251 of
2,252 distinct TEX/PAL/BMP sets**, totaling 4,512,384 pixels, byte-exact against
an independent indexed-palette reference. These include all five named font
sheets. There are 2,217 packed4 sets and 34 indexed8 sets. `TEX domestar`
(ID7054) remains explicitly unsupported: its descriptor says indexed8 but its
140-byte 16x16 BMP has packed4 length. A runtime descriptor mutation or a
different original decoding branch must be established before changing that
classification. Source archives were read only; no original images were
published.

The cache receives stable resource handles and revision-bearing leases from
the engine resource owner. Registration stages TEX metadata and identity; first use acquires TEX/PAL/BMP,
decodes canonical pixels, creates native GPU storage, then releases every lease.
Repeated unchanged use reuses the image. Palette/bitmap/descriptor replacement
rebuilds it atomically; a failed load retains the previous valid image. The
resource owner copies pinned original blocks and advances its revision only on
exact payload changes. A moved, unchanged descriptor updates its lookup address.
The runtime adapter now uses `hle_vm_read`, the real allocator pin field and
compiled original loader/release entries. When the original allocator reuses a
descriptor address, a read-only ownership check must prove the previous owner
has been replaced without an active lease before clearing that historical CPU
address mapping. The existing handle/GPU image remains independently owned;
unknown or live aliasing still fails. This correction passes copied slot2 M3
entry and bounded flight. Repeated mission/menu lifecycle checks subsequently
passed on X11 and Wayland with candidate9827d94a. See
`evidence/stage3-mission3-entry.json` and
`evidence/stage3-native-lifecycle-final.json`.

## Original geometry and callback evidence

Source SHA256 pinned throughout:
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.

The `493D28` initializer contains 81 assignments to 78 callback slots. The
three line slots each have two capability branches. Exact assignments and
direct generated callers are recorded in
[`native-render-callbacks.json` (reference)](HISTORICAL-REFERENCES.md#ref-1ecafc9c69c6).
These are static callers, not measured mission hit counts. Zero listed callers
does **not** mean a callback can safely be discarded.

`48D660` is the main prepared-world-face dispatcher. It uses material flags
`53E048/53E049`, the prepared polygon at `53E014`, and resolved TEX descriptor
data at `53DF88` to select:

| Slots | Original entries | Current direct support |
|---|---|---|
| `52565C / 52568C` | `496C30 / 496FC4` | Both opaque and alpha entries |
| `525660 / 525690` | `497BAC / 497FD4` | Source variants implemented and covered by direct tests; later-campaign exercise remains open |
| `525668 / 525698` | `498430 / 498440` | Both tinted entries, bounded opaque/keyed material flags |
| `525664 / 525694` | `49A668 / 49A678` | Both fullbright entries, bounded opaque/keyed material flags |

The opaque texture wrappers originally set opacity255 before shared
implementations `4988E0 / 49ADE0`; the native alpha variants read the original
opacity enable/value fields and keep transparent depth writes disabled. Edge records provide per-endpoint UV
records at +12/+16; continuation deliberately carries the preceding edge's
endpoint UV, preserving seams. Original constants `4FD51C / 4FD534` contain
float `1/65535`; the original upload scale is width/(255*atlas_width). Dedicated
native textures remove atlas placement and normalize directly by 65535*255.
No D3D vertex, atlas page or execute-buffer record is used as input.

Projected positions and depth remain produced by the original engine.
Coordinates apply the original screen origin. The GPU decoder variants preserve
offscreen positions so hardware clipping can interpolate vertex attributes;
the exact OEM decoder APIs retain the original clamps for differential tests.
A caller-supplied
near/far domain gives monotonic perspective depth; selected-resolution Intel
flight and bounded depth pixel tests pass, while broad campaign occlusion parity
remains untested. Tinted faces
retain original RGB globals and the original fog visibility calculation;
fog-enabled submission requires an explicit native scene fog colour.

`48D880` is a separate original projection/preparation routine containing
`48DAC4`. It is absent from the current lift. A read-only scan found no literal
absolute pointer to `48D880` in the original file and no linear-disassembled
direct call/jump to that address in executable sections. This does not exclude
computed dispatch. The missing ratio site remains a documented coverage limit;
it has not been classified as software-only or stubbed.

## Native engine session and lifecycle

The selected native session is a source reconstruction of engine ownership. It does not
change the saved original CFG renderer or turn a legacy API into OpenGL calls.
`469EB8` selects the existing prepared-geometry callback family by executing the
hash-pinned `493D28` installer. Native scene setup replaces `494068`, original
material fields are reconstructed from `494A18`, and `494D84/494DC0` own frames.
`4AFB94/4AFDBC` bind the already-owned SDL window and logical dimensions without
creating DirectDraw surfaces; the legacy adapter enumeration contains no D3D
devices. Both original DirectDraw import trampolines are guarded to stop if an
uncovered path reaches them. `49C2B8` is retained as the verified single `RET`
that it was in the original, rather than classified as a missing drawing path.

`4A1E10` mirrors the original active-record owner/count reset. Frontend return
retains uploaded images and slot metadata. A one-shot game-entry request at
`457E33` makes the next reset evict the prior image set. CPU descriptor-address
reuse is separate from GPU image lifetime: a verified original owner change
invalidates only the stale address mapping. `4A1E50` releases GPU
images while retaining registered source identities. `4A202C` leaves those
identities staged; first use reacquires source data, checks exact revisions and
recreates native images. This is native
cache ownership, without legacy atlas allocation, texture-size reductions or
execute-buffer commands. `4B02A4` presents the completed native target;
`4B03BC` preserves that target instead of copying an old front surface into a
separate back surface. Repeated X11/Wayland mission/menu transitions passed on
candidate9827d94a.

Call `gp_native_session_attach` only after the snapshot has been loaded and the
native GL context opened. The memory binding is `gp_oem_runtime_memory()`. The
session's close must precede `gp_render_close()`. `game_width/game_height` zero
retains original logical requests. Positive game dimensions are applied at the
source-owned mission setup calls before the original camera is constructed;
frontend remains logical640×480. The original game/frontend mode requests
`457E33`/`42848E` own the phase. The frame classifier also checks `5324AC` bit0
for initial game readiness, but that bit alone is insufficient because it can
remain set after returning to the campaign menu. Return-menu visual and
lifecycle checks passed on X11 and Wayland; later campaign progression remains
the user's acceptance boundary.

The near/far values passed to the session describe **prepared-depth bounds**.
Tests use1..32767; these are not claims of recovered original clipping planes.
The source geometry decoder retains original projected depth, reads current
view origins and per-face depth bias, and maps that domain to the native depth
buffer. Actual3200×2000/MSAA2 flight has been inspected on Intel through both
SDL X11 and Wayland. Later campaign scenes and broad occlusion parity remain
testing boundaries; optional C060 receiver projection has separate checks.

Root integration requires `native_render`, `engine_geometry`, `engine_sprite`,
`engine_texture`, `engine_bridge`, `oem_resources`, `oem_runtime`, `native_session`,
`engine_lines`, `engine_line_variants`, `movie_frame`, `frontend_background` and
`frontend_art` C sources, existing SDL2 and libm. No
GL import library is required. The root screen adapter converts open success1
to success0 and publishes `gp_render_get_info()` coordinates to
`hle_screen_native_view`. The native backend is selectable through the ordinary
INI and is active following Stage3 sign-off. The movie video boundary
is now source-owned; startup GDI dialog presentation
and general raw-pixel engine paths remain explicit boundaries. See
[NATIVE-MOVIES.md](NATIVE-MOVIES.md) for the original decoder preservation and
[the presentation modules](NATIVE-PRESENTATION.md) for artwork/image ownership.

## Historical development trace (superseded by the current checkpoint)

The guarded integration covers78 source bodies:45 primitive/image entries,
one registration entry,24 session/setup bodies,5 movie bodies and3 inlined
tail aliases. Every generated label is scanned: unrecognized inline copies fail
before mutation. The known aliases are469EE4→4B0868,46A03C→4B0184 and4ACE84→4B03BC.
The first real diagnostic boot failed in the previously unguarded469EE4 alias.
Boot2 passed that boundary and verified a core graphics context, then stopped
explicitly at original movie DirectDraw setup. Boot3 passed movie setup/skip and
stopped at frontend sprite49C778. That source decoder is now implemented and
matches67,584 original-code cases, including stored orientation, clipping, caller orientation precedence,
UV mirrors and half opacity. Actual GPU checks preserve keyed pixels and the
original opacity-enable override. Boot11 used26 implemented entries. Paused
build13 integrated six more polygon variants. The resumed build17 integrates
three additional source-backed UI primitives: `49EFC8`, `4A00CC`, and
`49C2D4`. It has35 implemented entries (including the intentional empty
entry) and10 explicit boundaries; build26 passes65 CTests. The build19 private launch
reached the same next unsupported textured callback `499138` as build14,
after the polygon callbacks. This is a diagnosed stop, not a mission render or
progression result. The native material translator rejects unknown inherited
state, and isolated original-code event models cover21 of22 hooked cache
writers plus the cached path of the remaining image hook. They are not wired
to live hooks. A mixed line → UI → textured sequence passes512 triples and detects
a stale cache in every case. Scaled sprite geometry now includes the original
bottom-clipping calculation and has its own differential material decoder;
neither scaled callback is hooked. See NATIVE-AUX-PRIMITIVES.md,
NATIVE-QUAD-FAMILY.md, NATIVE-MATERIAL-TRACKER.md,
NATIVE-MATERIAL-SEQUENCE.md and NATIVE-TEXTURED-OWNERS.md.
Rectangle49FD04 now matches65,536 original-code cases and native GL pixels.
Boot8 exposed a flagged font-sprite dimension case. The original TEX bit1
marks physical32x16 storage used as logical16x32; native49C778 now composes
that original turn/flip behavior. Boot9 passes it and stops at49E480.
Tinted49E480 now passes16,384 original cases and private GL pixels; boot11
reaches the supplied main-menu and Mission1 briefing artwork, then stops at
496530. An initially suspected font reflection was not confirmed against the
software reference: shared title silhouettes strongly favor unchanged
orientation. This is orientation evidence, not complete image parity. See
NATIVE-TINTED-SPRITE.md.
The separate no-skip probe showed changing native INTA frames while alive for
22 seconds; cleanup after its SIGTERM caused a fault in original483398. Movie
shutdown fault was subsequently traced to recycled input owners and premature
engine teardown. The guarded ownership/cancellation repair now exits0 after an
actual movie window-close in both reference and native renderers; see
MOVIE-CLOSE.md. Natural movie completion and the next frontend transition still
need acceptance.
The following was the unresolved work list at the early build26 checkpoint.
Current status and remaining acceptance boundaries are described above and in
[STAGE3-ACCEPTANCE.md](STAGE3-ACCEPTANCE.md).

1. Validate actual native movies and image/background transitions, then finish
   startup GDI presentation and original menu quad/fill families. Sprite49E9F0 and all six line callbacks are implemented, but their
   presence does not prove a complete frontend. Native masters/pulse/map/text
   work is being developed separately.
2. Connect the `499138/499608` and `49B5E4/49B5F4` geometry decoders only
   after original inherited blend, colour key, stipple and depth state can be
   tracked across draws. The decoder passes8,192 original-function cases but
   remains intentionally unhooked. See NATIVE-TEXTURED-VARIANTS.md and
   NATIVE-MATERIAL.md. Validate additive effects, lighting interpolation and fog.
3. Connect the original-tested scaled sprites49D0B4/49DA44 after resolving
   their inherited material state, then horizon49F330 and auxiliary49FA10
   plus4D54A0/4D54F4. The unscaled49C2D4 and UI49EFC8/4A00CC are hooked;
   49FA10 remains unsupported because its texture/material state is inherited.
   The4A62E0..4A7168 image family has native source ownership.
4. Validate actual texture replacement, resource arena compaction, mission
   transitions, original font nearest filtering and the unresolved domestar
   asset. Context replacement must recreate images; GPU handles never belong
   in serialized saves.
5. Run menus, briefing, mission entry/combat/warp/completion/reload with actual
   input and hardware GL. Campaign progression testing belongs to the user;
   engineering will supply builds and bounded diagnostic checks. Until then,
   fixture results remain bounded checks, and the native reference path remains
   the normal launcher.

## Verification and portability

`tests/native_render_geometry.c` checks original edge topology, UV orientation
and seam continuity, colour/depth and malformed inputs. `native_render_texture.c`
checks both index encodings, colour key, strict bounds and failure atomicity.
`native_render.c` exercises actual GL pixels including projected/textured engine
faces, palette replacement, cache leases/removal, tint/fog, RGB8, depth, alpha,
frontend fit, stale handles, suspension/rebuild and invalid packets.
`native_render_oem.c` verifies allocator headers, pins, exact revisions and
movement. `native_render_session.c` runs the real GL frame/cache lifecycle with
a bounded mock memory and original-installer call; it does not boot the game.
The six line routines additionally match24,576 actual original lifted-code oracle
cases and have independent GL pixel tests. The guarded integrator checks
dry-run, idempotence, all three inlined aliases, preserved movie codec body,
resource lifecycle outside frames and rejection before mutation.
The core-profile fixture also verifies that preparing before SDL video init or
after opening the context is rejected and that a duplicate present leaves the
presentation count and timestamp unchanged.
`tests/native_sprite_original.py` additionally compares49C778 against the
hash-pinned original body across32,768 clipped/oriented cases with varied source
dimensions, all low-nine-bit flag combinations and opacity-enable states. This
oracle and the native sprite GPU checks pass optimized and ASan+UBSan.

At an earlier isolated software-driver checkpoint, the GL fixtures passed optimized
and ASan+UBSan at samples0/4
on private Xvfb Mesa4.5 core26.0.8 llvmpipe LLVM21.1.8. The driver rejects exact2x.
No game or audio was launched for these tests; the owned display is cleaned up.
LeakSanitizer cannot operate inside this host's traced sandbox; ASan+UBSan runs
use `detect_leaks=0`, and explicit resource/texture ownership checks still run.
These were software-driver pixel checks, not hardware performance evidence.
**Historical Stage 3 sign-off:** candidate9827d94a subsequently passed84/84 optimized host checks and14 hidden
Intel GPU checks, plus repeated X11/Wayland high-resolution mission/menu
lifecycle and normal Wayland UI Quit. Optional C060 shadow pixels at3200×2000
with exact2× MSAA showed4,595 darkened and zero brightened pixels; shadows
were off in that profile. Final182e31e1 passed85/85 tests and14 GPU fixtures; the
source-clean build, ordinary-launcher flight/menu/normal Quit and exact loadout
regression passed. The live INI was activated at that milestone. See STAGE3-ACCEPTANCE.md and
`evidence/stage3-{renderer-component,normal-launcher,clean-build}-final.json`.

Windows is future documentation only: retain SDL's context/procedure loader,
avoid linking platform GL extension symbols, retain `APIENTRY` on function
pointers, keep resource parsing little-endian, and ensure context teardown and
resize remain on the owning video thread. No Windows binary has been tested.

Primary API references: [SDL drawable size](https://wiki.libsdl.org/SDL2/SDL_GL_GetDrawableSize),
[SDL window creation](https://wiki.libsdl.org/SDL2/SDL_CreateWindow),
[OpenGL multisample storage](https://wikis.khronos.org/opengl/GLAPI/glRenderbufferStorageMultisample),
and [OpenGL framebuffer blits](https://wikis.khronos.org/opengl/GlBlitFramebuffer).

## Dense-scene diagnostics

`GP_ENGINE_PERF=1` adds coarse timing around indexed geometry decoding, texture
lookup, material updates and native draw submission. It performs no clock calls
when disabled. Its `passes` count refers to engine begin/end pairs; the original
engine may execute multiple passes per presented frame. Use `GP_RENDER_PERF=1`
for presented-frame intervals, and do not add the overlapping timers together.
`probe_wayland.py --sample-functions --sample-after 30` can also poll the
read-only published guest entry. Those samples locate an active callback and
include its native work; they are not a native stack profile or self-time.

The texture resource cache indexes stable handles, retaining revision and
address-reuse validation. The GPU indexed decoder groups checked contiguous
reads and writes only its counted geometry spans; unused array capacity is not
part of a packet. The exact OEM decoder remains available for differential
validation. See the dated DEVELOPMENT entry and dense-city evidence.

## Combat transparency and ordered upload follow-up (2026-11-02)

Source TEX bit0 now accompanies the owned native texture through material
resolution. Keyed ONE/ONE additive materials use the existing texture-alpha
cutout before fog/depth: the previous path added palette index0's blue RGB
because ONE/ONE ignores alpha. Source palette and upload pixels stay exact;
ordinary blue pixels are not removed. The original material tracker retains its
source state independently of this native transparency translation.

Gameplay now shares geometry uploads across ordered commands as well as batching
adjacent compatible draws. The bounded stream retains individual texture,
material, fog and primitive state; it never sorts. All externally observable
mutation/readback/frame boundaries flush both queues. `GP_RENDER_STREAM=0`
disables this second optimization for developer comparisons. Four-way batch/
stream pixel equality and capacity/error tests cover it. Full evidence and
limits are in COMBAT-EFFECTS-PERFORMANCE-20261102.md.

## Current edge and material verification — 2026-11-02

Native GPU flat/Gouraud, linked/indexed textured and general polygon paths now
retain offscreen XY. Original decoder APIs retain OEM clamping for differential
tests. Projected 3D texture draws choose perspective-correct UVs through an
explicit material adapter, while preserving the logical OEM state and ordinary
UI/sprite behavior. Full live-owner pixel fixtures, source comparisons and the
private camera sweep are documented in `EDGE-RENDERING-20261102.md`. That report
and `NATIVE-BASELINE.md` identify the current binary, user profile and limits.


## Loading artwork — 2026-11-03

The 2026-11-03 loading replacement uses source-sized RGBA artwork and two UV
crops, fitted independently into original visible bounds. Loading scope selects
the frontend phase even after logical game dimensions are active, so AA remains
off and the actual output viewport stays centred in 4:3. The progress bar remains
original; artwork is resubmitted for each complete loading frame and cached with
that frame. See [presentation](NATIVE-PRESENTATION.md#loading-replacement-and-frame-lifetime--2026-11-03).

## Marked cockpit completion — 2026-11-03

The [cockpit supplement](COCKPIT-COMPLETION.md) transforms ten plain model-space
faces through the original pose and camera. Six brace/sill faces draw before
the original centre; four console closures draw after the original bottom lip.
The original opaque pieces use the complete submission path in flight and
pause. The lower translucent sheet that leaked pink at the joins is excluded.
These draws use the opaque cockpit layer and leave scene depth untouched.
Completion is enabled in the normal build; `GP_COCKPIT_EXTENSION=0` restores
the original behavior for developer comparison. The guide records both shared
ship interiors, source seams, validation, recovery and rejected-panel history.

### Original billboard preservation

The optional replacement portrait was removed on 2026-11-07. The texture cache
now uploads and returns the original billboard images without an extra image
or rotation-dependent substitution. The regression fixture checks five original
slots against all five original palettes and repeated cache refreshes. See
[the graphics update](GRAPHICS-MENU-20261107.md).

The 2026-11-03 [submenu framing update](CRT-PRESENTATION.md#submenu-framing-update--2026-11-03)
selects wide framing only for the original main-menu image and descriptor.
Options, briefing, loadout and native menu subpages use a centred close view
with equal top/bottom bezel. Camera scale and environment opacity are independent,
so this zoom retains reflections and room lighting; FMVs still fade them out.

## Reconstructed menu fonts — 2026-11-04

The optional GPoliceMenuFonts.bin pack supplies high-resolution lettering while retaining original logical texture coordinates. See [font rendering, build commands, ownership and validation](FONT-RECONSTRUCTIONS.md). The focused menu-fonts-pack test accompanies existing texture, bitmap-text and CRT tests; private menu captures are recorded in the linked evidence.

## Reviewed phosphor HUD — 2026-11-04

The [HUD guide](HUD-PHOSPHOR.md) describes the approved 49-texture pack, source identity checks, padded UV mapping, isolated font cells and visible-ink health centring, scoped dynamic reticle/bar shader, focused validation and recovery. `scripts/build_hud_art.py` builds the portable derived art pack; `scripts/integrate_hud_phosphor.py` adds the two hash-guarded original caller scopes during source lifting. Original data, cockpit assets and existing settings retain ownership.

The 2026-11-05 [HUD layout pass](HUD-PHOSPHOR.md#marked-layout-changes--2026-11-05)
captures only five audited HUD owners, transforms copied screen coordinates,
and replays them with original materials and per-packet phosphor scope. Bounded
storage falls back to original placement on overflow. Game state and world or
cockpit rendering do not participate.

The [HUD text correction](HUD-PHOSPHOR.md#text-isolation-and-visible-health-centring--2026-11-05)
originally used GPHUD003 per-cell source/export rectangles and core bounds. The renderer
owns a copy of font metadata with each texture, remaps complete original glyph
quads to isolated padded tiles, and measures the number's core for centring.
Only the two font payloads change; gauge artwork and cockpit ownership remain
unchanged. Arbitrary atlas crops are outside the audited draw contract.

The [independent intensity update](HUD-PHOSPHOR.md#digit-weight-and-independent-intensity--2026-11-05)
uses GPHUD004 clean/phosphor planes, blended once at startup and compacted to
one retained pixel plane. Remastered owns artwork/layout; intensity0–100 owns
glow and high-end emission. Tagged copied vertex colours and the analytic
primitive shader receive the emission boost; ordinary draws remain unchanged.


## Selective bloom — 2026-11-05

The world colour pass now writes selected emission into a packed floating attachment sharing exact scene samples/depth. A bounded half-resolution two-pass filter composites before cockpit/HUD. Ordinary bright geometry is excluded; ordered smoke attenuates emission. See [implementation and evidence](SELECTIVE-BLOOM.md).

## Scaled-source crash regression — 2026-11-06

The scaled-image callbacks accept bounded signed source coordinates outside the physical image. A normal-play negative-source abort was corrected on 2026-11-06; see [the source bounds, original-code oracle and sampler behaviour](NATIVE-QUAD-FAMILY.md#signed-scaled-source-crash-repair--2026-11-06).

## Softer selective bloom — 2026-11-06

The 2026-11-06 [softer bloom adjustment](SELECTIVE-BLOOM.md#softer-wider-spread--2026-11-06) widens the compact filter step by 1.4× and expands its work bounds with the same radius, retaining the two half-resolution passes.
