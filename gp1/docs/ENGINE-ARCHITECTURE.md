# Engine architecture and ownership

The current Windows candidate takes the upstream three-unit projection guard,
shared read-only helpers, C++17 surface marks and presentation fallback while
preserving Windows host/guest and shutdown ownership.
[Windows integration data flow and validation](WINDOWS-UPSTREAM1002.md).

## Texture ownership · 14 December 2026

The game thread owns the [queue's unused texture names](RENDER-THREAD.md#texture-name-pool).
A synchronous reservation executes on the context owner. A successful delivery
transfers ownership to a render target, a native image or another renderer
resource. [Native handles](NATIVE-RENDERER.md#texture-name-checks) refer to
generations of image slots. The [flight shutter](FLIGHT-BLUR.md#shutter-allocation)
owns its temporary images directly. Releasing the shutter therefore does
not retire a slot in the game's texture registry. Queue shutdown returns
unused reservations with the context current.

## Ownership of high-density draw preparation — 8 November 2026

The linked-face bridge decodes the guest edge stream, validates the whole face and hands the renderer its counted vertex and index spans. The texture owner resolves a resident handle and revision before attempting a staged upload. The OpenGL stream can reuse equivalent state only between consecutive ordinary draws within one flush. The vehicle-shadow collector supplies rotated caster bounds in world coordinates. The stencil renderer projects them at the flat receiver's height to bound its clears and composites. For mixed heights the persistent high stencil bit represents coverage across batches. The fold pass updates that bit and clears the seven temporary winding bits together. [Render-path details](TRAFFIC-DENSITY-20261106.md) · [Shadow projection](SHADOWS.md)

## Archive-independent style refresh — 2026-11-07

Each uploaded engine texture owns a snapshot of its original descriptor, palette
and bitmap alongside its GPU identity. Completed-frame style changes rebuild
from that snapshot, without loading dormant mission archive handles. Normal
registration still leases the OEM resources and replaces the snapshot only on
successful upload. See [ownership and failure handling](GRAPHICS-REFRESH-20261107.md).

The [native graphics page](GRAPHICS-MENU.md) replaces graphics input/text inside
the original page lifecycle. Its renderer/resource transaction runs through the
completed-frame callback in `engine_bridge.c`; host pump presentations may occur
inside a frame and cannot own this transaction. Original configuration loading
is followed by a schema-2 projection of the agreed graphics values.


## Distance update — 2026-11-07

The [player-centred distance adapter](PLAYER-DISTANCE-20261107.md) snapshots
player and camera positions at the world boundary. Guarded original face branches
retain full lighting; the shared GPU distance/haze calculation owns final fading.
The [follow-up repair](RADIAL-DISTANCE-REPAIR-20261107.md) reads configured
`53DFE8/D4` radii before the city pitch allowance and reconstructs surface
distance from clip W, leaving the depth buffer responsible only for occlusion.

## Bounded resource-copy ownership — 2026-11-07

The native OEM resource owner may recycle unleased dependency copies when all 4,096 slots are occupied. A handle change always advances the content revision; original blocks, GPU images and registration tokens retain their separate owners. The engine publishes bounded crash context before signals through lock-free atomic storage. See [the detailed repair guide](MENU-RETURN-CRASH-20261107.md).

## Graphics capability and gamma flow — 2026-11-07

`native_session.c` supplies the original menu and mission selector with a 16 MiB
compatibility budget. Original palette setup still applies gamma before native
TEX decoding; `engine_texture.c` recognizes exact palette variants through a
generated, sorted signature catalogue tied to the original bloom masks/gains.
See [the complete flow and limits](GRAPHICS-OPTIONS.md).


## World-anchored dome haze — 2026-11-06

The world seam snapshots the resolved GRD scene, RGB/height, camera and active
fade range. Opaque submissions also supply frame-owned coverage copies. After
shadows, depth-equal replay and a once-per-sample stencil mask apply haze without
reading a depth texture. Deferred transparent effects then use their own depths,
followed by bloom and cockpit/UI. Guarded centre-cull hooks retain spanning
faces until the near portion reaches the same configured horizon. Frame reset
clears scene/coverage state; original horizon code still runs, with only its
pixels suppressed. See [data flow and lifetime rules](WORLD-HAZE-20261106.md).

The November 7 refinement starts collection before recursive dome/city drawing
at `4719AF` and keeps fade endpoints in the camera-projected depth domain.
Static sub-code-value dither reduces haze banding, using premultiplied colour
blending with no extra pass or image. Haze eligibility is part of material
batch compatibility. See the [building-top and banding correction](WORLD-HAZE-20261106.md#building-tops-and-colour-bands--2026-11-07).

## Interface emission ownership — 2026-11-06

Texture registration stores separate UI emission gains, while scoped/vector primitives carry an explicit material gain. The world completion boundary composites world emission, clears the reused attachment and starts UI emission; frame end composites it before AA/CRT. Frontend cache keys include the bloom state, and reused frames skip the extra composition. See [the complete flow](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06).

## Complete bloom coverage audit — 2026-11-06

The resolved-shape bracket supplies exact archive identity and resident payload to a nested material source scope. Catalogue-generated face offsets recover the original loader's remapped palette slots; both linked and indexed/clipped adapters retain those slots. Only reviewed faces in world depth layer 1 receive plain emission. Texture identity/mask ownership and world→bloom→cockpit ordering remain unchanged. See [implementation and validation](SELECTIVE-BLOOM.md#complete-source-and-draw-path-audit--2026-11-06) and [audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-7ef2742b6cbf).


## Bloom coverage correction — 2026-11-06

The bloom catalogue generator and runtime matcher share canonical low-end colour identity to account for runtime RGB6 palette adjustment. Texture pixels remain unchanged. Normalized duplicate catalogue entries must agree on gain and masks; source upload tracing reports raw image hash and assigned emission gain. See [cause, implementation and limits](SELECTIVE-BLOOM.md#coverage-correction-from-user-comparisons--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-112cc815df0f).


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

The runtime is a native Linux x86-64 executable built from C. The supported
OEM executable is an offline input to lifting and preparation; it is not
launched at runtime. The prepared `.gpn` supplies original initialized data and
address-space contents. Original assets stay in their original formats. No
Wine, Proton, DXVK or dgVoodoo process/library is required by this executable.

## Optional diffuse smoke routing

The native texture owner can tag the 26 catalogued original smoke/steam images
by their decoded image fingerprint. `native_render.c` then routes consecutive
eligible commands through `smoke_pass.inc` at their existing stream position.
The helper owns a full-resolution single-sample layer and an MSAA edge mask;
original MSAA draws preserve marked edge pixels. Default-off operation retains
the existing framebuffer/renderbuffer and ordered draw path. This experiment
failed its frame-time performance gate on Intel Iris Xe and was not installed
as the normal executable. The [smoke guide](SMOKE-PASS-20261102.md) explains
ownership, failure handling, measured limitations and reproduction.

## Active project and original data

This port is the active development base; the former mod is preserved as an
offline reference. `local/data-view-v2/` points to 39 hash-verified original
files in the port-owned `local/oem-v1.19.2-game-data/` directory. Menu artwork
and the prepared `.gpn` also reside here. Ordinary play has no old-mod path,
Wine-prefix, wrapper or conversion dependency. Private display/audio tooling
is test infrastructure, separate from the ordinary SDL/OpenGL launcher.

## Original logic and finite replacements

`generated/recomp_*.c` retains the original gameplay, collision, AI, mission
scripts, resource loader, menus and save logic. These routines preserve the
original 32-bit address arithmetic and Watcom register calling convention.
They call compiled C functions through the checked dispatch table; retained
instruction bytes are not executed as guest machine code. Handwritten source
is kept in `src/`, and guarded `scripts/integrate_*.py` edits are reproduced by
`scripts/lift.sh`. Do not hand-edit generated output as the only fix.

The pinned framework under `third_party/pcrecomp` provides the register/runtime
boundary and native implementations of the original OS-facing contracts.
Checked-in `patches/` record every local framework change. These contracts still
have original Win32/COM names where recompiled callers require them. They use
native host memory, threads, files and SDL services; removing those names is not
itself a portability or correctness improvement. Missing dispatch and unsupported
native renderer operations remain explicit errors, never success stubs.

## Native modules

Frontend output now has a separate [CRT composition stage](CRT-PRESENTATION.md).
`native_session.c` and `movie_frame.c` publish content mode; the renderer retains
the original high-resolution source, computes fixed-size optical blur and
composites the monitor environment using monotonic-time camera geometry.
The optional HLE point-transform hook maps absolute menu input through the
same optical function after HiDPI conversion. FPS is a final whole-output label.
These owners do not change the movie decoder, gameplay clock, source art,
frontend draw comparison, or gameplay/shadow framebuffers.

| Module | Responsibility and limit |
|---|---|
| `main.c`, `snapshot.c`, `compat.c` | Startup, supported snapshot loading, private asset/save mapping and finite host compatibility |
| `config*`, `config_schema.inc` | Strict directory INI, active/pending status and atomic comment-preserving updates |
| `dinput.c`, `controls*` | SDL keyboard/mouse/controller events, relative steering, buttons/wheel, optional controller rebinding and independent strafe movement/lean |
| `keyboard_config.c`, `mouse_menu.c` | Optional keyboard preset and restored original Mouse editor with native INI persistence |
| `camera_tools.c`, `projection.c`, `world_options.c` | Detached camera, HUD/FOV controls, original projection adjustment and bounded detail/range changes |
| `music.c`, `movie_kernel.c` | Original music control semantics and finite native implementations of the movie transform kernels |
| `crash.c`, `diagnostics.c` | Crash reports, real process memory readings, world/projection diagnostics |
| `render/native_render.c` | OpenGL 3.3 core drawing, textures, RGB8/depth24 targets, viewports and measured presentations |
| `render/native_session.c`, `engine_*` | Original scene/lifecycle/primitive data translated into direct native draws; incomplete operations fail visibly |
| `render/oem_*` | Checked reads, original resource leases and revision-aware native texture lifetime |
| `render/frontend_*`, `hud_text.c`, `map_text.c`, `bitmap_text.c`, `fps_overlay.c` | Original source images and selected restoration artwork, text/map primitives and presentation-count FPS |
| `render/movie_frame.c` | Original queued decoded movie planes submitted as native images; original decoder, audio and timing remain in use |
| `render/native_smaa.c`, `frontend_cache.c` | Native gameplay SMAA and bounded exact menu-command reuse; original highlight pulse retained |
| `loadout_spin.c` | Elapsed-time weapon and briefing model preview rotation without changing simulation timing |
| `resource_overrides*.c` | Optional closed-catalog same-size bitmap replacements after original resource loading |
| `render/shadows/` | Independent caster lifetimes, exact pose bounds, receiver ownership/indexing, GPU stencil coverage/occlusion and retained CPU reference; see [SHADOWS.md](SHADOWS.md). Since 9 December 2026 the lifetime registry, caster table and pose cache are found through hash indexes ([traffic density frame rates](TRAFFIC-PERFORMANCE-20261209.md#the-changes)) |

The original software renderer remains a selectable reference backend. The direct
OpenGL backend consumes engine polygons/resources, not Direct3D packets or a
rendered software world. `Renderer=opengl` now selects it through the ordinary
configuration path and is the active ordinary-launcher selection. The diagnostic
environment override remains for isolated development tests; historical activation
evidence is in [STAGE3-ACCEPTANCE.md](STAGE3-ACCEPTANCE.md).
All 45 guarded primitive entries are implemented. Unknown materials or invalid
resource contracts still fail explicitly rather than rendering guessed content.

## Rendering a gameplay frame

Before drawing, original outer-frame animation advances eligible offscreen
shadow vehicles within the selected distance. Three guarded visibility reads
use a native animation-interest decision without changing real visibility or
submitting hidden geometry. The ordinary animation tick still owns pose changes;
the shadow collector's later transform refresh only evaluates their result.
The demo journal records this decision and replays it independently of the
spectator camera. See [the pose flow](SHADOWS.md#source-identity-current-poses-and-offscreen-vehicles).

Original compiled logic prepares world geometry and resource/material state.
The native bridge decodes those packets, preserves their ordering and submits
them to the OpenGL backend. Opaque world faces write a common depth buffer;
blended effects test depth without writing it. This includes external aircraft
models, so their depth can be compared with buildings and ground correctly.
The six untextured polygon adapters also use the projected material entry point,
ensuring their opaque faces write depth and notify the receiver observer; see
[the adapter correction](NATIVE-POLYGON-VARIANTS.md#world-depth-and-shadow-occlusion--2026-11-05).

The shadow observer captures eligible opaque receiving faces during those draws.
At world completion it adds eligible offscreen vehicles and passes cached source
meshes, current poses and selected whole receiver triangles to the GPU. Shader
inputs distinguish complete vehicle meshes from debris polygons. The archive
catalogue retains immutable compact geometry for each original face; visible
fragment draws and offscreen model collection resolve the live face selector
and subtract its local pivot before submitting the pose. The original debris
renderer remains responsible for the visible piece. See
[the debris correction](SHADOW-DEBRIS-20261103.md) for the selector contract.
Shader
projection and stencil volumes determine coverage and remove areas below higher
collected surfaces; exactly horizontal receivers use a direct projection fast
path. Final compositing replays original receiver depth before cockpit/HUD layers.
Since 2026-11-03 the GPU also builds and filters a full-resolution R8 coverage
mask for an inward feather. `[Shadows] SoftnessPixels` passes through native
renderer options and accepts integer radii 0–512. Default 0 gives hard edges;
positive values are experimental/debug only. *(Retired 10 December 2026: `gp_config_shadow_softness`
passes the radius only with the hidden `EnableAbandonedSoftShadows` flag;
[retired soft shadows](SHADOWS.md#retired-soft-shadows).)* Six retains its composite filter;
other positive widths use a horizontal GPU pass into a reusable R16F
intermediate, then vertical filtering in the composite shader. Zero bypasses
feather storage and passes. Flat projection writes coverage in the existing draw;
volume rendering copies the final stencil union. Neither filtering path reads
pixels back to the CPU. The centre
keeps configured opacity; receiver depth and ownership still govern the draw.
The CPU retains collection, bounds, owner/distance checks and the spatial index.
It no longer builds projected shadow polygons on the default path. The former
CPU pipeline remains available with `GP_SHADOW_BACKEND=cpu`.

The GL implementation is included by `native_render.c` from
`shadows/native_shadow_stencil.inc`, sharing the renderer's private loader/context
without exposing GL entry points to the vehicle manager. A callback separates
selection from submission and permits CPU-only lifecycle tests. See
[SHADOWS.md](SHADOWS.md) for storage, failure behaviour and the unsubmitted-roof
limitation.

## Ownership and boundaries

SDL2 owns the window and input/audio platform interfaces. OpenGL procedures are
resolved through SDL; graphics calls stay on the owning video thread. Native
textures and leases are released before their resource owner/context. Movie
images are reusable decoded-source allocations, not serialized GPU handles.
The renderer records actual successful presentation counts and phase, so movie
and frontend frames do not inflate gameplay FPS.

The original guest address space is separate from host pointers. Resource reads
validate the complete owned span. Stable original resource handles survive arena
movement; native GPU handles use generations. Original assets are read-only;
saves, configuration and logs are separate. INI changes merge against the file
opened by the editor and reject conflicting or unsafe replacements.

Migration reads the preserved original preferences once, retains distinct
graphics profiles, backs up changes and records hashes. It preserves later user
edits. Selected high-resolution/AA values are verified against actual engine dimensions
and native framebuffer allocation; a large output window alone is insufficient.

## Current verification boundaries

Stage 2 accepted Mission 1 and its saved progression into Mission 2 briefing.
Stage 3 has bounded Mission 2 checks for camera, FOV, world range and controls,
plus source/original-code comparisons, resource tests and isolated GL pixel
tests. Those checks do not establish all-campaign or complete renderer parity.
See `STAGE-STATUS.md`, `CAMPAIGN-COMPATIBILITY.md`, `NATIVE-RENDERER.md` and the
feature reports for the exact evidence and remaining work.

Original simulation/physics/script timing has not been replaced wholesale or
decoupled from rendering without measurement. Persistent in-mission save states remain a separate proposal. Native controller
configuration is implemented; physical controller acceptance is a separate
manual check. Full campaign coverage and broader Linux driver acceptance are not
implied by the bounded current-host regressions. Windows implementation is
deferred; transferable assumptions go into `WINDOWS-PORT-NOTES.md`.

## Native campaign chooser and demo adapter — 2026-11-03

The level panel owns a pending choice only until New Mission. A campaign choice
then sets the original selected/continuation IDs and relinquishes ownership;
original results and save/load own persistence. The UI enable flag has no role in
that persistence. Special choices use a guarded temporary selection restored after
result processing. The weapons panel commits a checked ammunition transaction.

The version-2 demo adapter owns a temporary input journal for each ordinary
mission, plus any active recording or playback file. The journal starts at mission
entry and uses an exclusively created, immediately unlinked file; its open handle
owns its lifetime. R marks a clip's start and copies the preceding mission history
into a new recording so playback can reconstruct arbitrary in-flight starts.
Capture follows native input transformation and precedes original action dispatch;
complete records and comparison data are written after simulation. Stopping R or
closing, restarting or switching the mission finalizes the recording before
teardown. Recording never acquires the campaign guard or changes normal save and
progression rules. Memory use stays bounded to small streaming buffers; journal
and recording disk use grows with mission duration. The current layout uses
288-byte records for actions, scans, animation ticks and visibility-query chunks.
Disk growth depends on their combined event rates and any clip's required preceding
history. The validated revision-5 sample used 9,956,992 bytes for 106.699 seconds
of journal history, including a 91.012-second selected clip; this is not a fixed
rate for other missions or frame rates.

Native playback replaces the original input-runner entry at `0x4684a0`, polls live
spectator/transport input once per rendered frame, and dispatches the recorded
steps through the original action callback and event simulation. The mission
loader, restart/fixed-seed initialization and game simulation remain original.
Playback supplies a recorded clock while camera movement uses host time. Action
and scan records also preserve the preceding semantic render camera, eye-camera
position and original views consumed by action/simulation. Separate pre-action
and post-action/pre-simulation view fields and complete nine-word configuration
blocks cover changes made inside original callbacks. The runner installs each
view and block at its corresponding boundary, then restores the spectator
camera/view and all nine configuration words. Original simulation evolves the
opening-camera distance itself, so merely preserving spectator configuration
would discard a required simulation input. Full fixed-point fields are retained.
Visibility is captured at 54 stable original read sites: the original 51 retain
their IDs, with three animation/expiry sites appended. Capture is scoped to
action/simulation, recorded scan or animation execution. Type-2 chunks store up
to 248 one-byte site/result tokens each, with a bound of 65,536 queries per step.
Chunks precede their action/scan/animation
record and are absent for a zero-query step. Playback requires the exact site
sequence and count, substitutes only the returned low bit and never writes object
flags. The rejected whole-spatial-list bitmap experiment is not part of this
contract; rendering effects prevented stable list correspondence.
An executed query mismatch latches failure so K/T cannot run the consumed action
again; seeking from that failure requests a mission rebuild first.
Scan-completion events invoke the original mission triggers using resolved object
IDs, while live HUD scanning is suppressed. Timeline
ordering also includes type-3 animation ticks. Original `0x402038` runs once per
drawn frame and changes car orientation later consumed by traffic AI; expiry may
invoke callbacks. The adapter records its exact ordering, replays that tick from
the stream and suppresses the live outer-frame call during v2 playback. These
recorded animations remain stopped when the timeline is paused. Timeline
values and file offsets are 64-bit, with no fixed time/step cap. Forward seeking
advances the stream; backward seeking restarts and reconstructs earlier history,
with bounded work per rendered frame. This is input replay, not serialized
world-state snapshots or instant seeking. The final version-2 header declares
layout revision 5; earlier private development layouts are rejected. Published
version-1 native files remain readable;
shipped attract resources retain their separate original cutoff and checked
record boundary.

Playback alone saves campaign/options/ammunition state and holds the progression
guard through results cleanup. Intentional loading or rewind retains its reader;
real mission exit closes it, and frontend return restores saved campaign state.
`src/demo_bar.c` owns playback visibility, transport edges and its temporary Alt
pointer, using the existing input sample. `src/camera_tools.c` owns spectator
presentation and free-camera/time-stop state. The bar's renderer reads state only;
it does not poll input or access files. HUD, cockpit, FPS and the original DEMO
indicator are hidden by the playback presentation policy. The full format,
ownership transitions, provenance and validation limits are in
[DEMO-TOOLS.md](DEMO-TOOLS.md); campaign/weapon details remain in
[DEBUG-TOOLS.md](DEBUG-TOOLS.md).


## Loading artwork — 2026-11-03

Loading presentation uses an explicit scope around OEM `458EA4`. The frontend
owner retains the optional sixth master, the scaled-entry adapter suppresses only
its four original tiles, the session selects the frontend phase, and the existing
main overlay draws two cropped regions before end-of-frame. Scope ends at the
original return; the CPU master and GPU texture follow frontend-owner lifetime.
See [loading presentation](NATIVE-PRESENTATION.md#loading-replacement-and-frame-lifetime--2026-11-03).

## Cockpit completion ownership — 2026-11-03

`cockpit_extension.c` owns only the ten authored model-space fill faces. It
reads original pose/camera data and submits opaque cockpit-layer packets;
it does not create guest objects or alter world depth. The exact-source
integrator keeps the existing shadow scopes intact, chooses the original
complete cockpit submission in flight and pause, excludes the lower glass
sheet that caused pink joins, and submits four console closures after the
original bottom piece. The original instruments and lower access panel retain
their source renderer and textures. See [cockpit completion](COCKPIT-COMPLETION.md)
for source identities, ordering, diagnostic opt-out and validation limits.
*(9 December 2026: every drawn model passes through the hook, so it now tests
the model's location before reading `GP_COCKPIT_EXTENSION`; see
[traffic density frame rates](TRAFFIC-PERFORMANCE-20261209.md#4-cockpit-extension-tests-the-model-first).)*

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

## Native audio rate selection

The original two-rate effects mixer and CFG codec are retained after removal
of the temporary 44,100 Hz extension. Music independently retains its original
44,100 Hz stereo stream. See [audio settings](AUDIO-SETTINGS.md).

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

The offline bloom catalogue owns exact image selection and window/lamp masks. engine_texture.c registers the matched metadata; native_render.c owns mask/target lifetime and emission writes. The shadow/world-effects completion boundary runs bloom before cockpit depth advances. See [implementation and evidence](SELECTIVE-BLOOM.md).

## Scaled-source crash regression — 2026-11-06

Scaled-image ownership remains with the registered native texture and material adapter. The pure decoder now preserves bounded out-of-image source UVs; the existing GPU sampler handles their edge sampling. See [the normal-play crash repair](NATIVE-QUAD-FAMILY.md#signed-scaled-source-crash-repair--2026-11-06) for validation and arithmetic bounds.
