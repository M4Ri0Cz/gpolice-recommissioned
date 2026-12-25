# Selective bloom — updated 2026-11-07

**13 December 2026 · Glare for remastered effects.** With **Effects** at **Medium**, the hottest layers of a remastered weapon effect are written into the emission buffer with a gain of 3 (`GP_RENDER_FX_GLARE_GAIN`), and a second step of the bloom pass turns what lies above 1.25 into a wide, soft glare in the effect's own colour. The limit on a material's emission gain was raised from 1 to 8 (`GP_RENDER_EMISSION_MAX` in [native_render.h](../src/render/native_render.h)) for this; every other emitter still writes at most 1, and the ordinary bloom is composited exactly as before. `bloom_note()` records while the world is drawn that such a layer was drawn and where; `bloom_glare()` in [bloom_pass.inc](../src/render/bloom_pass.inc) then runs once after the ordinary composite, inside that rectangle plus the glare's reach: three blurs at the bloom radius, 2.4 times and 6 times it, at the bloom's half resolution, added at 0.4 times the Bloom Strength and capped at 0.32 per pixel with the hue kept. With Effects at Original or Low, or in a Medium frame without a hot layer on screen, the step does not run and the bloom is what it was; with Bloom off there is no glare. The legacy renderer has no bloom and Medium is greyed out there. Installed at 17:56 on 13 December 2026; not committed; not yet play-tested. [Glare](WEAPON-EFFECTS.md#glare) · [Record](DEVELOPMENT.md#effects-levels-20261213)

**10 December 2026 · Cockpit screens and lamps glow.** The Havoc and Venom cockpit's animated displays and indicator lamps now glow in the interface bloom, and they stay bright inside the new [cockpit shadows](SHADOWS.md#cockpit-shadows). Only their coloured texels glow: the text, graphs, symbols and lamps, not the dark glass or grey panels. [Selection and checks](#cockpit-screens-and-lamps--10-december-2026)

**Controls update, 8 November 2026.** The native game now uses [Mouse and keyboard and Gamepad setup](CONTROL-SETUP.md). Debug shortcuts start unassigned. Key names and menu instructions below describe the earlier bindings used for the recorded feature checks.

The native OpenGL renderer adds a restrained halo to selected original effect,
lamp, billboard, building-window and dome-grid sources, with a weaker separate
pass for selected HUD and menu elements. Selection happens before the image is
blurred: ordinary walls, vehicle paint, cockpit surfaces and menu backgrounds
do not become light sources. Reviewed plain-colour lamp faces participate too. The current implementation uses a softened, wider version of the compact filter, with a default
strength of 35. The earlier [assessment](SELECTIVE-BLOOM-ASSESSMENT-20261105.md)
remains a record of the proposal rather than current implementation instructions.

## Controls and coverage

`[Bloom] Enabled=true` and `Strength=35` are the parser defaults and template values. The user-selected live strength was 100 when checked on
2026-11-06 and was preserved. Strength accepts integer 0–100;
zero produces no glow. **Toggle bloom** switches world and interface bloom for the session. Assign it under **Debug controls** on either Control Setup tab. It works in focused gameplay, pause, demo playback and the original frontend menus. Graphics Setup and Control Setup suppress the shortcut while you edit.

Switching bloom back on uses the configured Strength. Restart restores the configured Enabled value. Original text entry still receives a bound keyboard key. **Toggle shadows** has its own binding. These settings apply to the native OpenGL renderer.

The catalogue contains 1,758 explicitly reviewed texture entries representing
1,741 distinct normalized images: 151 windows, 191 lights, 1,135 billboards,
277 effects and all four dome-grid images. Three additional resource names share
identical selected artwork. Sixteen plain-colour model families have 651 archive
locations across the mission tables, including both streetlamp designs, vehicle
lights and tracer/missile cores. This is the result of a complete review of the
3,682 decodable OEM texture entries, rather than a selection based on one mission.
Unknown artwork remains non-emissive. Existing effects and simulation stay active;
this does not restore the cancelled weapon-effects replacements.

*(13 December 2026: weapon fire has a new, separate replacement behind Graphics Setup → Effects; see the note at the top and [Remastered effects](WEAPON-EFFECTS.md). The sentence above describes 5 to 7 November.)*

Coverage is source-based throughout the game. It does not guarantee that every
possible luminous detail has been correctly interpreted or visually exercised in
every mission. The named private scenes and source/GPU checks below define the
actual acceptance scope; custom artwork needs its own reviewed selection.

## Asset selection and masks

`scripts/catalog_bloom.py` reads the owned RDA/RDT/RDI archives without modifying
them. Explicit reviewed texture IDs select window/lamp families; bounded names
select signs and effect families. Dimensions and a decoded RGBA fingerprint identify
those images at runtime. Base identity normalizes RGB values 0 and 4 to the same
lowest palette step. If that match fails, a second catalogue recognizes exact
original gamma-adjusted images for the 15 supported settings. Alpha, dimensions
and every other expected pixel remain significant; arbitrary colour changes do
not match. Neither lookup modifies uploaded colour artwork. The source archive and per-image SHA-256
values in `evidence/bloom-catalog-audit-20261106.json` record provenance separately from
the runtime fingerprint. Run the script with `--check` to reproduce the header
and evidence, or `--preview DIR` to inspect selected source/mask pairs.

Known window and lamp images have offline binary masks. These select luminous
pixels inside a known asset, rather than applying a brightness threshold to the
whole screen. The high-rise families select coloured room texels, including dim green, cyan
and amber windows, while rejecting neutral structure. Vehicle masks use reviewed
colour and spatial selections to include dim red tail lamps without selecting
red paint or logos. Later cruiser windows exclude the blue hull. The generated bitsets occupy
82,176 bytes; the runtime expands a matched mask into an R8 texture. Signs and
effects use their original image and coverage. The optional native raccoon
billboard receives its own explicit gain. HUD and menu font replacements are
excluded from world emission and registered separately for interface emission.

`engine_texture.c` registers the image gain and mask after decode. The renderer
owns this metadata with the texture handle. Replacing pixels clears selection;
releasing/reusing a handle cannot inherit the previous image's emission. Masks
are deleted on replacement, release and context shutdown. Classification is
content-specific: new artwork requires a deliberate catalogue update.

## Gamma-independent source selection — 2026-11-07

The graphics audit found that the original Gamma Correction control correctly
changes loaded palettes, but those changes invalidated the bloom image hashes.
Bloom could remain enabled while most textures lost their emission classification.
The current repair extends identity rather than changing strength, masks or the
palette itself. `engine_texture.c` tries `gp_bloom_match`, then
`gp_bloom_match_gamma` from the generated `bloom_gamma_catalog.h`.

`scripts/catalog_bloom_gamma.py` derives exact RGB6 palette variants from the
same reviewed archives at all 15 settings. It preserves original palette index
zero and alpha. The 25,907 sorted signatures point to existing gains and masks;
lookup uses binary search. Completely black aliases cannot emit because they
remain below the existing black-floor gate. Replacing the base catalogue requires
regenerating this second header. `native-bloom-gamma-catalog-integrity` checks
both catalogue hashes, sorted unique keys and bounded mask indices.

The original 2026-11-06 catalogue/audit evidence remains unchanged. The new
[variant evidence (reference)](HISTORICAL-REFERENCES.md#ref-21f5baa7cdfc) records 26,370
selected texture/setting cases. A full compiled-matcher audit covers all 3,682
decodable TEX resources at every setting (55,230 cases), retaining selection,
gains and masks for nonblack content and rejecting malformed colours. In live
Mission 4, 589 shared uploaded handles, including 188 emitters, keep identical
gains at -4, Normal and +10 gamma. These are bounded traces, not whole-campaign
acceptance. The [graphics guide](GRAPHICS-OPTIONS.md) explains the other settings,
private validation, preserved configuration and recovery. The user's current
bloom strength is 70 as checked on 7 November; prior strength snapshots above
remain historical records.

## Rendering and ordering

The 8 November rollback restored a single padded rectangle per emission layer. The HUD and menu work-region experiment saved GPU time but yielded no pooled flight FPS gain on High or Extreme. [4K measurements and rollback verification](BLOOM-PERFORMANCE-20261108.md#rollback-verification)

`native_render.c` writes ordinary colour and selected emission together using
multiple render targets. The separate emission attachment uses packed floating
RGB storage and the scene's exact multisample count. It shares scene depth and
coverage. Opaque non-emitting fragments overwrite emission with zero; ordinary
alpha smoke attenuates it; keyed fragments discard it; additive effects retain
their original blending. The emission gate examines the selected source texel before vertex tint or haze.
Its small black cutoff (smoothly rising from 0.016 to 0.12) suppresses the original
palette black floor without discarding dim red lamps or fading effects. Final
emission still multiplies the original tint, alpha/blend coverage and haze
visibility, so darkened lights fade continuously and fog colour never emits.

`native_shadow_live.c` opens the ordered world-effects queue when either GPU
shadows or bloom needs it. The world-complete boundary renders shadows, then
ordered effects, then bloom, and only then advances to the cockpit depth layer.
The shadow coverage/composite path draws to colour alone. HUD/cockpit rendering
therefore covers world halos normally. A fresh emission mask then accumulates
selected interface sources and is composited before final AA/CRT presentation.
Bloom does not depend on F4 being on.
The optional smoke batching optimization uses the ordinary ordered smoke path
while bloom is active, preserving emission attenuation.

`bloom_pass.inc` resolves emission, performs horizontal and vertical Gaussian
filtering at half resolution, then adds that filtered image back to world
colour. Horizontal filtering includes the downsample. Radius follows viewport
height relative to 1080 pixels, with a minimum half-pixel base scale; the current
radius multiplies that base by 1.4. Strength scales
the addition, which is capped at 0.20 per colour channel. Only the emission image
is sampled; world colour is never a source for the blur. The base image is not
blurred or tone-mapped.

A conservative screen rectangle enclosing selected geometry, expanded for the
filter footprint, limits blur shading and composition. Empty work textures are
cleared before filtering so stale light cannot persist. Frames with no eligible
geometry skip filtering. This reduces shading cost but does not remove the cost
of the full-size emission attachment or its multisample resolve.

Targets are recreated on drawable-size/sample changes and released at renderer
shutdown. Incomplete or unsupported bloom targets disable this optional pass
with a diagnostic while preserving scene rendering. A texture mask upload failure
uses the renderer's existing error path. Disabling bloom skips postprocess target
allocation; catalogue metadata/mask uploads may still occur.

## Earlier two variants and matched visual comparison

These comparisons describe the original compact filter. The softer-spread
adjustment below supersedes its radius, while retaining its source selection
and two-pass structure.

The earlier broad variant used a separate downsample, a compact horizontal /
vertical blur, then an additional horizontal / vertical blur at four times the
radius. Composition mixed 80% compact and 20% wide halo. The current compact
variant uses two filter passes and no wide tail. Both use strength 35 and the
same source selection. Broad spreads a little farther into surrounding masonry;
compact keeps the luminous window divisions more distinct.

The [comparison viewer (text)](design-reviews/bloom-comparison/comparison.txt) switches
between no bloom, broad and compact without changing the frame or exposure.
The [comparison sheet (reference)](HISTORICAL-REFERENCES.md#ref-ffb364562cf2) includes native
pixel-scale window crops. This is a Mission 2 world capture before cockpit/HUD,
not three independently timed screenshots. Floating emission was captured once
and replayed through the two GPU filters; compact replay and the live compact
capture were pixel-identical across all 6,400,000 pixels. Broad changed 111,461
pixels (1.74%); compact changed 87,051 (1.36%). Neither darkened any colour channel.
The scene demonstrates windows; it is not visual acceptance for every effect,
lamp or billboard family.

Private presentation-throughput samples on the Intel Iris Xe host, at 3200×2000
with exact 2× MSAA, were approximately 108–111 fps without bloom, 73–77 fps with
the broad variant, 85 fps for compact before bounds optimization, and 95 fps for
the final bounded compact pass. These are separate same-route Mission 2 runs,
not a deterministic benchmark: traffic counts, scheduling and capture timing
vary. Readback-affected intervals were excluded. They indicate meaningful cost,
not a guarantee for other views, devices or resolutions. Compact is the current
choice because its smaller visual spread matches the requested subtle effect
and it cost less in these observations.

## Initial implementation validation — 2026-11-05

All 114 ordinary CTests passed. The private GPU suite checked 0×/2×/4× MSAA and
SMAA; hidden light in both submission orders; alpha smoke attenuation; fog;
spatial masks; keyed additive emission including ONE/ONE with zero vertex alpha;
bright unknown geometry exclusion; texture mutation/release; cockpit-like
coverage; frontend transitions; and odd-size drawable recreation. HUD and
original keyed-effect GPU fixtures also passed. Bloom fixtures passed with the
optional smoke optimization requested, and with streaming/batching disabled.

Private Mission 2 launches used owned headless displays, hardware-free silent
audio and separate save directories. Flight, F3 visibility, F4 off/on and pause /
resume were exercised in the compact pre-bounds build; the final bounds build
received another Mission 2 capture/performance run plus the GPU suite. Tests do
not establish campaign-wide, Windows, all-driver or every-asset acceptance.

See [machine-readable evidence (reference)](HISTORICAL-REFERENCES.md#ref-9049ad25eb99).
Large captures, exact comparison replay source, binaries, settings and logs are
under `local/selective-bloom-20261105/`. The catalogue check and current build
completed successfully. Normal saves and all 39 owned original assets match the
recorded preservation manifests; the save manifest covers the later test phase.
Only the new Bloom section was added to the normal INI after the checks.

## Diagnostics, maintenance and recovery

`GP_BLOOM=0` disables the pass for a diagnostic launch. `GP_BLOOM_VIEW=1` shows
emission instead of the composite. `GP_BLOOM_TRACE=1` records matched image
classification and the first 64 selected plain-face draws with remapped palette
index, source location, gain, position and colour. `GP_BLOOM_CAPTURE_DIR` selects an existing output directory and
`GP_BLOOM_CAPTURE_FRAME` selects a positive world-frame count (default 600).
The capture writes before/emission/after PPM files plus floating emission PFM;
it causes readback stalls and must not be included in performance measurements.
It is inactive without the explicit environment variable.

To recover ordinary presentation, set Enabled=false and restart. For a binary
rollback, the pre-task executable/configuration and affected source snapshots
are retained under `local/selective-bloom-20261105/baseline/`. Preserve other
unrelated workspace changes rather than reverting the whole checkout.

The pass uses the existing OpenGL 3.3 loader and portable C ownership. Windows
context creation, packed-float multisample support and performance remain
untested; exact requested sample counts are checked rather than silently changed.


## G toggle — 2026-11-05

Historical flight-only routing below is superseded by the [global shortcut](#global-g-toggle--2026-11-06).

G (physical scan 0x22) was unassigned in the checked normal GPOLICE.CFG keyboard
controls, adjacent INI preset, strafe configuration and native shortcuts. The
optional INI keyboard validator now reserves it, including against strafe
bindings. Existing saved controls are not rewritten; avoid assigning G to a
second action in the original keyboard menu.

`controls.c` forwards G from its existing input snapshot using the same focused,
unpaused keyboard-flight gate as F4. The renderer stores session enablement
separately from configured strength and from GPU resources. Resize/reallocation
therefore preserves the switch. Main initialization now passes the actual
strength even when startup Enabled is false, then applies startup enablement.
No keyboard toggle writes the INI or original CFG. Menus, focus/generation changes
and demo playback disarm the edge detector; the key must be released in active
flight before it can toggle again. Holding G does not repeat. Demo playback itself
does not currently process this shortcut. The log reports ON/OFF and strength.

See [toggle validation (reference)](HISTORICAL-REFERENCES.md#ref-20716eb0bd19) for control-routing,
edge, configuration, GPU and private-flight checks. Intensity remains the existing
integer Strength setting, read on launch; 0 is none and 100 is maximum. Default
35 is unchanged. To use a different strength, edit the executable-adjacent INI
and restart. The pre-toggle binary and sources are retained in
`local/bloom-hotkey-20261105/baseline/` for narrow recovery.


The final toggle build passed all 114 CTests and all five private GPU suite runs.
A private Mission 2 flight captured ON / G OFF / G ON at 3200×2000 with 2× MSAA.
The fixed 424×424 window crop changed 40,486 pixels when switched off and was
pixel-identical to its initial ON capture after the second press. Logs recorded
exactly OFF then ON at strength 35. Owned audio/display cleanup passed; all seven
normal save/profile files in this run's manifest and all live INI values remained
unchanged. The normal INI received explanatory comments only.


## Coverage correction from user comparisons — 2026-11-06

The user's three frozen screenshot pairs showed working bloom on selected
windows but unchanged exhaust, several lights and other window groups. The two
later pairs had exactly zero changed pixels in the central exhaust region
(1300,1260)–(1900,1540); the first region also contains changed building pixels.
The live Strength was already 100. These are selection failures, not evidence
that the user needed a higher setting. The earlier catalogue counted effect
assets but did not prove that their runtime variants matched it.

Read-only comparison of archived and privately captured decoded textures found
that runtime palette setup can change a zero RGB6 channel to one. After the
existing decoder multiplies RGB6 by four, a 0 becomes 4. The old fingerprint
included this irrelevant low-end difference, so known engine glows, tracers,
blue light strips, some billboards and many windows were rejected. Draw traces
confirmed these effects reached the ordinary active world pass with depth test
and additive blending, but with emission gain zero. Removing depth/occlusion
checks would therefore have addressed the wrong problem.

The generator and runtime matcher now canonicalize decoded RGB 0 and 4 to zero
for identity only. They preserve dimensions, alpha, every other colour value and
every pixel position. There is no general brightness-based eligibility and no
colour alteration. The entire captured set of 361 textures maps back to original
art under this rule; bloom assignments increased from 21 to 51 in that set,
recovering 30 previously missed emitters. An all-original-image audit found no
new unlisted aliases: the four identical-image aliases already matched the old
catalogue. Duplicate normalized selected images must agree on category, gain
and mask before the generator accepts them.

The omitted b15/b18/b19 textures 9226, 9227, 9228, 9229, 9230 and 9232 were
reviewed individually against their source artwork. Their offline masks select
bright yellow-green windows and light bands, excluding the surrounding dark
grey structural grid. This is a content addition separate from the palette fix.
The current catalogue/evidence is dated 20261106; the 20261105 file remains the
historical raw-fingerprint record.

`tests/bloom_catalog.c` reproduces the original trac01 colour row and the runtime
palette variant. It fails with the previous header and passes with the fixed
matcher. Changing a visible colour by more than the tolerated lowest step,
changing alpha/dimensions, or replacing the image with unknown white still
rejects it. The GPU fixture now classifies that actual runtime-style tracer
through the catalogue before checking its halo at 0×/2×/4× MSAA and SMAA.
All 115 CTests and the five private GPU suite runs passed, including original
HUD/keyed-effect fixtures and smoke/direct submission variants.

A private Mission 2 run at 3200×2000, 2× MSAA and Strength=100 exercised G ON /
OFF / ON with a frozen external aircraft view. The exhaust-and-landing-strip
crop changed 16,269 pixels, with no darkening; restoring ON reproduced the first
ON image exactly. An ordinary wall crop remained pixel-identical. The isolated
upper exhaust also changes, independently of the blue strip underneath it.
See the [actual off/on comparison (reference)](HISTORICAL-REFERENCES.md#ref-1bc2e407df05)
and [detailed evidence (reference)](HISTORICAL-REFERENCES.md#ref-112cc815df0f). This confirms
visible exhaust/landing-light rendering and catalogue/GPU coverage of the
runtime tracer; it does not establish every weapon or campaign scene visually.
The six added window masks were inspected offline; the user's exact camera
positions were not recreated. Further unclassified luminous textures may remain.

The bounded `GP_BLOOM_TRACE` upload diagnostic now records the raw decoded image
hash and selected gain for all uploaded sources. Temporary raw texture dumps
and per-draw tracing used for diagnosis were removed from the final build.
Normal saves, owned source archives and the user's INI (including Strength=100)
were preserved. Private displays/audio cleaned up their owned processes. For
narrow recovery, pre-fix executable/source/catalogue snapshots are under
`local/bloom-coverage-20261106/baseline/`; do not overwrite the user's INI.


## Complete source and draw-path audit — 2026-11-06

The subsequent user comparisons exposed additional omissions: streetlamp bulbs,
some vehicle rear lights and dome barriers. There were three distinct causes.
The initial catalogue omitted many later city, vehicle and animation families;
the renderer had no emission path for plain-colour geometry; and the final-colour
brightness gate suppressed selected dim or tinted sources. Increasing Strength
could not correct any of these missing inputs.

The audit reviewed all 3,682 decodable OEM texture entries in 37 contact sheets,
then inspected source/mask pairs for mixed artwork. The separate legacy
`domestar` descriptor has no ordinary decodable bitmap and remains unselected;
it is distinct from the four force-grid textures. New selection rules live in
`scripts/bloom_selection.py`. Every frame of the reviewed city advertisement,
fire, shockwave, plasma and tower-core sequences is included, including dark/off
frames with empty masks. The four `iforce` textures are explicit barrier sources
at gain 0.35. Light, window and effect gains remain 0.65, 0.55 and 1.0; existing
large halos use 0.25. The compact filter and global 0–100 control are unchanged.

### Plain-face identity and colour remapping

The model audit found that both streetlamp designs use plain faces for their
bulbs. Selecting white screen pixels would also select signs, paint and ordinary
geometry, so the new route records the exact archive location, payload size and
reviewed bulb-face colour fields instead. `bloom_plain_catalog.h` contains all
651 original mission-table locations for the sixteen selected model families.
It is generated alongside the texture catalogue, with source hashes, selected
faces and byte offsets recorded in the evidence JSON.

The existing resolved-shape draw bracket in `native_shadow_live.c` supplies this
identity before rendering every queued/direct shape, independently of whether
shadows are enabled. `engine_live_material.c` maintains nested source scopes.
At scope entry it reads the selected face colour fields from the resident shape:
the original loader has already remapped local palette slots into the active
256-colour palette. This is essential: the first lamp's original bulb slot 0
became global slot 254 in the checked Mission 2 run. Using the original slot
silently selected black fragments and missed the visible white bulb.

All six indexed/clipped polygon adapters and both linked plain-face adapters
retain their palette selector and submit through the same explicit emission
helper. Only selected slots in a known model can receive a gain. Pole/casing
slots, unrelated nested shapes and frontend/cockpit layers receive zero. A
missing model match, invalid remapped index or unreadable source field fails
closed to no emission. The bounded 32-level scope stack aborts on mismatched
brackets, following the existing renderer invariant policy. Material batching
includes emission gain in its equality key, preventing a bulb and its casing
from being merged under the wrong emission state.

### Verification and reproducibility

`catalog_bloom.py --check` reproduces both generated headers and the catalogue
report. `audit_bloom_assets.py --output DIR` decodes the complete owned texture
set and tests the production C matcher against original and runtime-adjusted
palettes. It verifies 3,682 palette pairs, rejects deliberate colour mutations
for all 1,758 reviewed entries, and reports the three identical-artwork aliases
explicitly. It also exports fifteen original-artwork GPU fixtures with independent
positive/negative probes for tail lamps versus red paint, headlights versus
logos, dim rooms versus walls, cruiser windows versus hulls, all four grids and
representative animation sources.

The final build passes all 115 CTests. The plain-face tests exercise all six
polygon variants, remapped slot 254, nested source restoration and all three
depth layers. Linked-face decoding also checks palette preservation. The private
GPU suite covers original fixtures, dim tinted red emission, plain bulb emission,
opaque occlusion in both draw orders, smoke, haze, keyed additive coverage,
unknown sources, mask boundaries, texture lifetime, HUD/frontend exclusion,
0/2/4-sample MSAA and SMAA, with smoke optimization requested and with streaming/
batching disabled. All five private GPU runs passed, including 180 original-source comparisons
(15 images × four anti-aliasing modes × three batching/smoke configurations).
SMAA can redistribute individual edge pixels after bloom, so its source fixture
checks positive total addition; the no-AA/MSAA fixtures also require every
channel to be nondecreasing. An initial overstrict SMAA assertion is retained
as a superseded test attempt in the evidence.

Private 3200×2000, 2× MSAA, Strength 100 runs use isolated silent audio and separate
saves. Mission 2 checks streetlamp bulbs, parked police-car lights and windows;
Mission 12 checks the dome grid, streetlights and engine exhaust. Each uses frozen
G ON/OFF/ON captures. The exact repeat and untouched road/sky/cockpit regions are
recorded in [audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-7ef2742b6cbf). A late mission
also checks operation with shadows disabled. Missions 2 and 12 restore the
entire ON frame exactly after G is pressed twice. Their selected streetlamp
regions change 1,207 and 607 pixels respectively; the Mission 12 grid region
changes 193,815 pixels. The tested road, empty sky and cockpit regions do not
change. Mission 35 engine sprites continue animating during time-stop, so its
frames are a qualitative check, not a matched pixel oracle. Use the
[comparison viewer (text)](design-reviews/bloom-audit-20261106/comparison.txt) to inspect
the original captures. This is broad source coverage plus
focused gameplay validation, not a complete campaign playthrough, a new
performance benchmark or Windows/other-driver acceptance.

All original runtime assets, normal saves and the user's INI are preserved.
The rebuilt normal executable takes effect on the next launch. Working evidence,
source contact sheets, masks, logs and private captures are under
`local/bloom-audit-20261106/`; the pre-audit executable and affected bloom files
are retained in its `baseline/` directory. Earlier dated catalogue and acceptance
reports remain historical records and are not overwritten by this audit.

## Softer, wider spread — 2026-11-06

The user requested a slightly hazier halo. The compact Gaussian filter now
spreads its samples 40% farther from each source in both axes. Its normalized
weights, emission gain, strength mapping and 0.20 per-channel addition cap stay
the same. This redistributes the glow toward a softer outer edge rather than
raising the configured intensity. At a 1080-pixel-high viewport the kernel step
is now 1.4 pixels; at 2000 pixels high it is approximately 2.59 pixels. The
visible halo width also depends on source size, brightness and filtering.

`bloom_radius()` in `src/render/bloom_pass.inc` supplies both blur passes and
the conservative screen-bounds expansion. Keeping those consumers together
prevents the wider tail being clipped by the old smaller work rectangle. The
same two half-resolution targets and two filtering passes are used; no extra
render target or pass is added. Selection still uses reviewed emitters, so this
does not turn scene-wide brightness or fog into bloom. G and INI strength 0–100
retain their existing behaviour, and the user's live configuration is preserved.

The build and five focused CTests pass. All five private GPU suite runs pass,
covering 0×/2×/4× MSAA and SMAA, HUD exclusion, visibility/occlusion, original
source fixtures, keyed effects and alternate batching settings. A private Mission 2
run at 3200 × 2000 with 2× MSAA and strength 100 completed successfully. Its
frozen G on/off/on captures show a changed off image and an identical repeated
on image; owned audio/display cleanup passed, and 13 normal save/configuration
files remain byte-identical. The final frame was visually inspected. See
[soft-spread evidence (reference)](HISTORICAL-REFERENCES.md#ref-b03906f1d6fe) for the final
binary, private scene result and preservation checks. These checks establish
bounded rendering behaviour; the desired appearance remains a user preference,
and whole-campaign performance has not been remeasured. The pre-change shader
and crash-fixed binary are retained in
`local/bloom-soft-spread-20261106/baseline/` for a narrow rollback.

## HUD and menu selection — 2026-11-06

The added interface pass gives bright HUD markings and menu lettering a soft
outer halo while preserving their sharp source graphics. It uses the same
1.4× widened kernel and global `[Bloom]` controls as world bloom, at a reduced
source gain: 0.20 for reviewed HUD textures, scoped HUD primitives and vector
HUD text; 0.28 for the 99 reconstructed menu text/control textures and native
debug-menu text. Colour and original opacity still determine the result.
Disabled/dim labels are suppressed by a smooth brightness gate from 0.25 to
0.80, and texture coverage must rise from 0.55 to 0.95 before emission reaches
full strength. This avoids blooming the already soft, low-alpha phosphor halo.
Analytic HUD primitives emit their actual core coverage, not their added halo.

The 49 installed HUD replacements and menu font identities are recognized at
texture registration in `engine_texture.c`; `gp_render_texture_ui_emission`
records a separate gain in the native texture registry. Texture update, release
and slot reuse clear it. Dynamic HUD shapes use their existing audited scopes,
and `hud_text.c` explicitly tags its separate vector-text draws. Native debug
menu text is tagged in `debug_tools_draw.c`; its panel and selection backgrounds
remain ordinary graphics. Material identity includes the interface gain so
batching cannot transfer it to unrelated geometry.

The original low-resolution HUD/menu artwork is not newly classified when its
optional replacement pack is absent. Vector HUD messages still have their
explicit tags. Cockpit/instrument textures, target faction logos, menu artwork,
FMVs, the external FPS counter and unclassified graphics receive no new source
gain. *(10 December 2026: the reviewed cockpit screens and
lamps now glow; see [cockpit screens and lamps](#cockpit-screens-and-lamps--10-december-2026).)* Existing CRT scene glow and authored phosphor remain as previously
configured; Bloom strength zero removes this added halo, not those independent
effects. HUD visibility also prevents its source draws, so hidden elements
leave no glow. No bitmap masters, source archives or save formats change.

At the world-complete boundary the renderer resolves and composites world bloom
as before, then clears and reuses the emission attachment for the interface.
Cockpit and ordinary interface draws can occlude that mask but do not emit.
The interface halo is applied at frame end, before gameplay SMAA and before
menu CRT composition. Frontend frames start directly in interface mode.
The two half-resolution work targets are reused sequentially; gameplay adds
one additional horizontal/vertical filter pair and composite when eligible UI
is visible. This is additional GPU work, not a free extension of the world pass.

Frontend command caching includes bloom's enabled/strength state. A reused
menu already contains its final halo and skips composition; changed or shortened
streams replay the original draws before the new halo is applied. This prevents
glow accumulating on an idle menu or persisting after it is disabled. GPU tests
exercise repeat, off/on, dim/unknown/low-alpha exclusion, panel occlusion,
texture mutation and both textured and analytic HUD sources, alongside existing
world-source fixtures at 0×, 2× and 4× MSAA and SMAA. All five GPU suite variants
and 115 CTests pass. Final private scene evidence and limitations are recorded
in [the UI bloom evidence (reference)](HISTORICAL-REFERENCES.md#ref-9eb237dc4007).

Use the pre-change sources and crash-fixed/widened-bloom executable under
`local/ui-bloom-20261106/baseline/` for a scoped rollback. Keep normal configuration
and accepted artwork; no settings reset or source-media restoration is needed.
Windows, every campaign screen and a comparative performance benchmark remain
untested.

The private comparison at 3200 × 2000 and strength 100 checks Mission 2 HUD,
the main menu, Options and Control Setup. The HUD message, altitude and weapon
regions repeat identically when G returns to on; the FPS/radar animation means
the entire screenshot is not an exact-repeat oracle. The sampled cockpit region
is unchanged between on and off. Separate Control Setup captures show added
light around labels, with an unchanged sampled bezel region. Menu captures
precede the final dim-analytic-HUD cutoff only; their path is unchanged by that
last adjustment. The final HUD capture and GPU fixtures use the final binary.
See the [on/off viewer (text)](design-reviews/ui-bloom-20261106/comparison.txt). These are
bounded examples, not every menu or full-campaign visual acceptance.

<a id="cockpit-screens-and-lamps--10-december-2026"></a>

## Cockpit screens and lamps — 10 December 2026

Requested by the user on 10 December 2026, with the [cockpit shadows](SHADOWS.md#cockpit-shadows): the cockpit's screens and other lights should not darken, and they may glow. The sequel made the same change at the same time with the same rule ([WOJ bloom (reference)](HISTORICAL-REFERENCES.md#ref-56d7acdcd735)).

**What glows.** The Havoc and Venom share one interior ([cockpit completion](COCKPIT-COMPLETION.md)). Every texture beside its resources was reviewed from a contact sheet on 10 December 2026. These are selected:

| Images | TEX ids | What they show |
| --- | --- | --- |
| `cpmapx0`–`cpmapx7` | 6429–6436 | Animated map display |
| `cpmapz0`–`cpmapz6` | 6448–6454 | Animated text display |
| `ncpmap0`–`ncpmap5` | 6465–6470 | Button panel |
| `cpmapy0`–`cpmapy7` | 6480–6487 | Animated gauge display |
| `cpmap8`, `cpmap7` | 6423, 6425 | Panels with indicator lamps |

Left out: `cpmap9` (6394, a single white canopy glint), and `cpmap10` (6397) and `cpmap15` (6399), which have only three stray coloured texels each.

**Which texels.** A texel is lit when its brightest channel is at least 64 and at least 16 above its dimmest: the sequel's `chromatic` rule at threshold 64. The green text and graphs and the red, blue and magenta lamps pass. The dark screen backgrounds, grey bezels and panel greys do not. The same mask decides both what glows and what the [cockpit shadows](SHADOWS.md#cockpit-shadows) leave bright.

**Identity.** Each image is recognised as the runtime decodes it: the existing FNV-64 identity of the RGBA with RGB bytes 0–4 read as 0, for the raw palette and for each of the 15 original gamma palettes. That gives 465 identities, all sharing their reviewed image's mask. [catalog_cockpit_lit.py](../scripts/catalog_cockpit_lit.py) reads the original archives without changing them, and writes [cockpit_lit_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-ea6816ff5ea7) and the [evidence (reference)](HISTORICAL-REFERENCES.md#ref-a3fab9686354). `--check` compares instead of writing (`cockpit catalogue matches (465 identities)` on 10 December 2026).

**How it glows.** [engine_texture.c](../src/render/engine_texture.c) matches each newly registered texture, other than HUD art and fonts, against the catalogue. A match gets a texel mask, through `gp_render_texture_cockpit_lit`, and an interface gain of **0.35**, the sequel's gain for the same images. The world pass is unchanged: these images have no world gain, and the cockpit draws without depth test, so they belong to the interface pass. In the interface pass, `bloom_mask` in [bloom_pass.inc](../src/render/bloom_pass.inc) samples the lit mask, so only lit texels emit. Interface emitters without a lit mask stay unmasked as before. The interface pass's brightness and coverage gates and the `min(blur × Strength / 100, 0.20)` composite apply as for the HUD. Everything that switches interface bloom switches this: `[Bloom] Enabled`, `Strength` and **Toggle bloom**. The legacy renderer has no bloom; there, the mask only keeps the lit texels out of the cockpit shadows.

`GP_BLOOM_TRACE=1` prints `[cockpit-lit] handle=… gpu=… size=…` for each registration. A Mission 1 flight on 10 December 2026 registered 31 images; the installed player, `d6406c1e…`, registered none.

**Checks.** Mission 1 at 1920 × 1080, Strength 35, on the installed player and the new build. With anti-aliasing off, 15,898 pixels of the cockpit brighten and none darken. With the default SMAA, 36 edge pixels came out one or two levels darker: SMAA detects edges again around the new glow and blends them slightly differently. This is part of the added glow, not a change to the cockpit art. The commands and captures are in the [development record](DEVELOPMENT.md#cockpit-shadows).

## Global G toggle — 2026-11-06

G now changes the shared bloom switch whenever the native game window has focus:
menus, pause screens, gameplay, cutscenes and demo playback use the same route.
It no longer depends on the flight action mask, selected input device or modern
mouse configuration. A press in Control Setup therefore immediately changes the
menu halo, and that state carries through mission entry and back to the frontend.
The configured 0–100 intensity and session-only persistence are unchanged.

The renderer's existing SDL event watch observes physical G key-down events for
its own window, rejects operating-system repeats and ignores unfocused input.
It records pending presses atomically, without touching OpenGL or game memory
from SDL's event thread. At the start of the next frame the rendering thread
consumes their parity before building the bloom/cache state. Short taps between
frames are retained; two taps restore the previous state. Focus loss discards
unapplied presses. A held key's repeat events cannot toggle again after a screen
or focus transition. Resize preserves the switch. No event is consumed, so G
still reaches original text fields and any existing saved binding; typing G also
toggles bloom. The INI keyboard validator continues to reserve G against new
flight/strafe mappings.

The former calls from `controls.c` have been removed, including menu and demo
suspension. This leaves one input owner and prevents double toggles. Existing
frontend cache identity includes the enabled/strength state, so a static menu
is redrawn correctly when the shortcut changes it. Authored HUD phosphor and
CRT effects retain their independent controls; footage and ordinary artwork do
not gain new emission just because the toggle is available on their screen.

Validation uses real SDL events in the existing GPU fixture for both gameplay
and cached menu frames, including repeat, focus loss/gain, another window, two
quick taps, startup-off enablement and exact restoration. Private screen checks
and final build identity are recorded in [the global-key evidence (reference)](HISTORICAL-REFERENCES.md#ref-b91426d0a3a2).
Seven focused input/configuration CTests and all five GPU suite runs passed.
Private main-menu, Control Setup, Mission 2 pause and resumed-game checks each
recorded OFF then ON at strength 100, including held-key checks. All 14 normal
settings/save files retained their hashes. Demo playback, cutscenes and alternate
input devices use the shared route but were not separately exercised live;
Windows and individual text-entry dialogs remain untested. For narrow rollback, restore
the changed control/renderer sources and binary from
`local/bloom-global-key-20261106/baseline/`; keep user settings and saves.
