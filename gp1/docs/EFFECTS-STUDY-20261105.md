# Original effects and a faithful native replacement — 2026-11-05

**Status, 13 December 2026:** this study is kept as written. Its replacement proposal has been superseded for the weapons of Mission 1 by [Remastered effects](WEAPON-EFFECTS.md), which replaces the picture of each original effect shape when the engine draws it and measures the originals in game ([measurements](WEAPON-EFFECTS.md#sizes)). The study's descriptions of the original assets still apply.

Follow-up, 7 November: the [Animated Textures assessment](ANIMATED-TEXTURES-20261107.md)
now maps EXPLPC choices to the original detail tiers and identifies a native
capability mismatch that forces Low selection. The earlier unassigned-tier
statement below records the limits of this original study.



The original effects can be upgraded within the native Linux port without
replacing its gameplay engine. The recommended design is a hybrid: retain
original event timing, attachment transforms, projectile motion and damage;
replace the visible fire, smoke, glow, trails and rings with higher-resolution
animation and modest procedural motion. Keep original vehicle fragments.

This is an investigation and proposed design, not an installed enhancement.
No game was launched, rebuilt or modified for this study. Saves, INI files,
original archives and the retired Wine/DLL runtime were not changed. Effort
estimates below are planning judgments, not measured delivery times.

## What was inspected

The study used the port's owned OEM archives, current native renderer and
generated original C, plus focused Ghidra/REA analysis of the preserved OEM
executable. Its SHA-256 is
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
The [local asset inventory (reference)](HISTORICAL-REFERENCES.md#ref-8302fbea75ab)
records archive hashes, individual resource identities, shape topology,
texture dimensions, palette/bitmap sharing and parse exceptions. The
[contact sheet (reference)](HISTORICAL-REFERENCES.md#ref-8dc07c0fa6ee)
shows representative original images, not proposed replacement art.

The bounded catalogue includes 282 candidate shape resources and 281 decoded
textures. Polygon topology was decoded for 277 shapes; five physical missile
or bomb shapes use an unsupported face flag and are not counted as decoded.
The candidate set includes related physical parts; it is not a claim of 282
distinct gameplay effects or an exhaustive inventory of every mission.

The contact sheet shows raw decoded palette colours and physical image storage
orientation. Live additive blending, tint, scale, orientation and atmosphere
change their final appearance. It cannot establish animation speed, emitter
attachment or the exact weapon using an image. Archive hashes were checked
unchanged after extraction.

## How the existing system produces effects

Original gameplay, resource loading, model animation and lifetime logic remain
in `generated/recomp_*.c`. Original SHP shapes reference TEX descriptors, which
link indexed BMP images and PAL palettes. The native texture owner decodes these
to GPU images; original model/primitive code supplies geometry, tint and material
state. The OpenGL renderer draws the ordered result with transparency, additive
blending, colour-key rejection, fog and depth.

Effects are already rendered in real time, but much of their internal fire or
smoke motion is painted into short image sequences. They are a mixture of flat
textured faces, crossed faces, shaped meshes and actual debris. Replacing every
effect with camera-facing smoke particles would lose meaningful differences.

| Family | Verified original construction | Faithful replacement proposal |
| --- | --- | --- |
| Cannon muzzle flash | `MuzzleFlash` SHP 6293 has 8 vertices/4 faces using 32×16 `flash2` and 32×32 `flash1`: a side jet and lobed front flash. | Keep the gun attachment, direction, silhouette and firing pulse. Use sharper side/front textures with a restrained animated core. Preserve crossed geometry where it supplies the front/side distinction. |
| Tracers, missiles and weapon trails | Eight coloured tracer shapes 7202–7209 share one 16×16 bitmap through different palettes. Missile-flame SHP 7201 uses 32×16 `muzf01`. | Render smooth streaks or narrow ribbons along the original projectile path; retain each weapon's colour, width and apparent travel. Add distance-spaced exhaust particles only after the original trail behaviour is mapped. |
| Large fireballs | Four `GpKlm` families each contain 28 distinct 128×128 images on quads. `GpFbmbx01..25` supplies another 25-frame 128×128 burst. | Author higher-resolution animated textures matching the original bright core, orange lobes, expansion and darkening; layer a few moving particles for depth. Interpolate animation carefully to avoid double-image ghosting. |
| Smaller explosions | `xo01..13` and `expla1..15` are 64×64 sequences. Some late states reuse a bitmap with a different palette. | Reconstruct the whole brightness/colour sequence, not just unique bitmap files. Keep small weapon impacts distinct from vehicle destruction. |
| Shockwaves | Large `GpShockx` meshes have 16 vertices/8 faces and 64×64 images; small shock rings use 32×32 palette variants. | Use smoother ring geometry and a clean radial shader, retaining original radius, duration and colour. Screen distortion would be an optional later interpretation. |
| Engine exhaust | `GpEngineThrust1` 6364 has 4 vertices/2 faces with 64×64 `gcruise1`: a white/yellow core and orange edge. `GpGloweng` uses a blue 64×64 halo. | Keep original nozzle placement and palette; use a compact layered plume or tapered mesh with restrained flow. The mapping from throttle/vehicle state to emission still needs observation. |
| Coloured smoke | 18 TEX states in green, blue and red, each only 16×16, using six shared bitmap silhouettes. | Higher-resolution soft particles with the same palette and broad shape progression; limited rotation, drift and growth within the reference envelope. |
| Steam and diffuse puffs | Eight 64×64 `rsteam` texture states share one bitmap and vary its palette. | Preserve density/fade curves while adding subtle internal movement. Fade gently where particles intersect geometry once a sampled scene-depth path exists. |
| Sparks and impact flashes | Animated `sparks1` explicitly references six 16×16 palette states on one bitmap. `GpSpike` uses 14 vertices/7 faces and 64×64 spike/flash images. | Preserve short directional bursts, using narrow streaks and crisp transient flashes. Optional collision only for selected particles; avoid expensive collision on every smoke puff. |
| Plasma and laser fire | Plasma bolt 7222 has 18 vertices/36 faces; `GpNewLaser` variants have 40 vertices/20 faces. | Keep their recognisable geometric core and colour coding; improve glow and edge continuity with a dedicated material. Do not replace all weapons with one luminous sphere. |
| Destruction debris | Existing original logic selects individual polygons from a vehicle shape with a local pivot. | Retain the fragments, trajectories and current per-fragment shadows; attach small ember/smoke effects where the original event calls for them. A new fracture/physics system is separate work. |

`GpThrustl` and `GpThrustr` (6513/6514) are physical Venom engine components
using hull textures, not exhaust images. Names alone are insufficient evidence
for replacement classification.

The archive includes four explosion reference tables: `EXPLPC0` has 28 SHP
references, `EXPLPC1` 64, `EXPLPC2` 148 and `EXPLPC3` 15. These establish grouped
resource sequences, including an alternate-frame subset. They do not by
themselves establish which rendering/detail mode selects each table. This study
does not assign those modes or claim exact frame durations.

## Where a replacement can connect

There are two useful integration levels. The first replaces GPU images while
keeping original geometry, timing and UV coordinates. Current
[`engine_texture.c`](../src/render/engine_texture.c) already separates original
logical texture dimensions from larger HUD/font GPU images. That is a useful
precedent for effect artwork, although an effect-specific catalogue, materials,
filtering policy and fallback still have to be written. The older generic
resource-override pack is a closed, same-size five-bitmap interface; it is not a
drop-in arbitrary HD effects loader.

The original descriptor-driven visual-object constructor is `4011B8` in
[`recomp_0000.c` (reference)](HISTORICAL-REFERENCES.md#ref-27950c4abca1). It consumes a shape/sequence
reference at descriptor offset `36` hexadecimal, configures transform/model
objects, and links the result into the animation list. A conditional descriptor
flag enables a 300-object category limit. It also changes sequence pointers and
counts according to global `509E70`: 28- and 25-state sequences, a random choice
between four sequence pointers in one branch, and 8-/7-state alternatives in
another. These counts correspond suggestively to the catalogued fire families;
the exact resource binding and UI setting were not established here.

`401E3C` schedules `401E58`, which can dispatch a per-object callback or perform
timed state changes before unlinking (`401FFC`), teardown (`401D44`) and freeing
(`4704E0`). `402038` supplies per-object animation processing. The
[retained lifecycle excerpts (reference)](HISTORICAL-REFERENCES.md#ref-fad2df09e57a)
and [fresh REA evidence (reference)](HISTORICAL-REFERENCES.md#ref-713b5b6de415)
identify these boundaries. Evidence IDs are
`ev_5fb308a797e591e99cdc67094e4c06eebb919c4fc43825cb8edee55941721430`
and `ev_d121a053fbab3d16a19a6e54417ddfac0cc6f21b7331a52a12f298aaec8c58c2`.
The Watcom register convention confuses some recovered allocator/object expressions;
the generated instruction-level source remains necessary before implementation.

The second integration level observes semantic effect creation/update/destruction and maintains a
native visual instance for each original instance. An event should carry the
effect family and variant, original owner/lifetime identity, world position,
orientation, scale, colour, simulation birth time and, where relevant, velocity
or attachment transform. This is a proposed interface, not one currently
available as a complete effects API.

Existing model lifecycle and queued-draw hooks in
[`integrate_native_shadows.py`](../scripts/integrate_native_shadows.py) and
[`native_shadow_live.c`](../src/render/shadows/native_shadow_live.c) demonstrate
access to model identity, resolved source geometry and exact draw transforms.
They also demonstrate suppressing only a matched original visual at consumption,
while leaving original setup/unlock and lifetime work intact. Effects need their
own observer and suppression scope; adding particles to the shadow manager would
couple unrelated responsibilities.

Do not treat a low-level sprite draw as an effect-spawn event. Fresh REA callers
of `46C1C0` include HUD code and lensflare routine `457600`. That routine projects
source positions and fades/places multiple sprites. This confirms a drawing
boundary, not a weapon emission interface. Its evidence is retained in
[`rea-evidence.json` (reference)](HISTORICAL-REFERENCES.md#ref-e1e069a8624a), including
Evidence IDs `ev_99e86f89c6cc2d3aed5ea1d8e113e839702f81d5c20708e99eebb6f67f987208`
and `ev_5543791cc4835a22b8a6211247829a3c9a0010500e09314f46a74e90bbfbbd6d`.

The generated original debris constructor `423EC4` checks a 30-record limit,
retires a prior record at the limit, constructs transform/model state, assigns
the source shape and optionally sets its fragment pivot and polygon selector
through `47A360`/`47A390`. Its cleanup callback is `424140`. See
[`recomp_0021.c` (reference)](HISTORICAL-REFERENCES.md#ref-7d276c648279) and the retained
[instruction excerpt (reference)](HISTORICAL-REFERENCES.md#ref-b8038c8015f5).
This is a limit of that original debris path, not a universal particle limit.
The breakup emitter `424540` supplies callback `424290` to a geometry traversal;
that callback limits its emitted count to 20, derives randomized trajectories
and calls the visual-object constructor. Fragment update `42415C` subtracts
elapsed time from lifetime, removes expired pieces, updates motion and schedules
the next step through `424274`. These are distinct emission/lifetime limits.
A new visual particle pool can live independently of them while preserving the
original events, rather than enlarging original object pools indiscriminately.
Ghidra did not recover this function in the current session; those conclusions
use the lifted instruction comments and existing debris investigation, not
invented decompiler output. The full weapon/explosion/thruster semantic hook map
remains a prototype deliverable.

## Keeping the style

Treat each original effect as a measured animation: position, silhouette,
screen-space footprint, dominant colours, bright-core area, expansion rate,
opacity/brightness over time and disappearance. Preserve sound and damage
timing. Author whole sequences with temporal consistency; independently created
frames can flicker even when each still looks good.

For fire, retain the concentrated white/yellow centre, orange-red edges and
rapid darkening visible in the source art. Retain coloured smoke and the
weapon-specific palettes rather than making everything grey or orange. Keep
tracers readable at ordinary combat distance. Avoid a global bloom/exposure
change that also alters the city, cockpit and HUD. More particles, longer smoke
and larger flashes are not automatically higher quality or more faithful.

A practical first art target is 256–512-pixel fire frames and 64–128-pixel small
puffs, chosen after checking actual on-screen size. These are proposed ranges,
not requirements. As an uncompressed upper illustration, 112 RGBA frames at
512×512 occupy 112 MiB before mipmaps (roughly 149 MiB with a full mip chain),
versus 28 MiB at 256×256. Shared families, compression and selective loading need
consideration before promising a huge universal atlas.

## Engineering barriers and costs

**Identity and lifetime.** Resource addresses are reused and palettes are shared.
Match stable resource identities and revisions plus a semantic instance, not
just raw pointers, names or bitmap hashes. Shared textures can appear in
different contexts. Suppressing an original model at creation could also remove
callbacks or gameplay work; suppress only its visual output after a replacement
is ready. Unknown effects retain original rendering.

**Geometry and depth.** Ordinary native draws arrive as projected coordinates,
depth and reciprocal depth. A world-space particle system needs the original
camera transform, fixed-point scale, near/far mapping and cockpit/world layer
rules. The normal scene depth attachment is a renderbuffer, not an ordinary
sampleable texture. Soft intersections therefore need a depth-copy or attachment
change with explicit 0/2/4 MSAA and SMAA handling. They are feasible, but not a
one-line alpha adjustment. See
[`native_render.c`](../src/render/native_render.c) and
[`engine_geometry.c`](../src/render/engine_geometry.c).

**Transparency and atmosphere.** Preserve the relationship between additive
fire/glows, alpha smoke, keyed cutouts, fog and original ordered geometry.
Appending every effect at the end of the frame is not automatically correct.
Smoother fractional coverage needs an effect material that does not discard all
edge alpha at the original 0.5 keyed threshold. Blend conventions must be
explicit: ONE/ONE ignores source alpha unless colour is weighted separately.
This was the cause of the earlier keyed blue rectangles, not bad source art.
See [combat material evidence](COMBAT-EFFECTS-PERFORMANCE-20261102.md).

**Replay and simulation.** The original visual random generator also influences
simulation, and original animation expiry can invoke callbacks. A replacement
must use its own deterministic visual random stream and the game/demo clock,
freeze during pause/time-stop, rebuild on seek, and clear at mission transitions.
Do not bypass the original logic merely because its images are hidden. The
[demo guide](DEMO-TOOLS.md) documents these existing dependencies.

**Lighting.** The present world shader principally combines texture, vertex tint
and fog; it is not a general dynamic-light/material system with surface normals
at this boundary. Local explosion illumination would need extra geometry data
or another carefully bounded technique. Heat haze needs scene-colour sampling.
Both are additional features, with leak/ordering costs, rather than necessities
for the first faithful version.

**Performance.** Many overlapping translucent pixels can cost more than their
small polygon counts suggest. Batch compatible particles, keep tight bounds and
measure actual combat frames at the user's resolution and AA settings. A CPU
particle update with instanced GPU drawing is a reasonable first implementation;
OpenGL 3.3 already supports instancing. Compute shaders or a new engine are not
required for this scope. The
[Khronos 3.3 specification](https://registry.khronos.org/OpenGL/specs/gl/glspec33.core.pdf)
and [NVIDIA particle chapter](https://developer.nvidia.com/gpugems/gpugems3/part-iv-image-effects/chapter-23-high-speed-screen-particles)
support these general rendering mechanisms, not project-specific performance
predictions.

The earlier [smoke/AA optimization](SMOKE-PASS-20261102.md) was specifically an
attempt to reduce antialiasing cost through smoke while preserving its existing
appearance. It was not a smoke-quality upgrade. Its separate single-sample path
remains default-off after a synthetic workload regressed. That result cautions
against assuming an extra offscreen pass is cheaper; it neither evaluates new
effect artwork nor rules out a different native particle implementation.

## Proposed delivery and effort

Assume one engineer familiar with this port doing integration and some art work,
with timely visual review. A focused working day means roughly 6–8 hours; these
ranges include iteration and are not elapsed promises for an agent session.

| Milestone | Estimate | Deliverable and boundary |
| --- | --- | --- |
| Capture references and map one end-to-end effect | 2–4 days | Repeatable cannon impact or one explosion; record event/lifetime, pose, frames, blends and timings. |
| Shared native visual path and first working prototype | Another 3–6 days | Identity/lifetime adapter, independent clock/randomness, replacement/fallback, renderer/material integration and one convincing effect. Total first prototype about 5–10 days. |
| Faithful core suite | Another 15–25 days | Weapon flashes/tracers, engine/missile exhaust, impact/explosion families, smoke, sparks and shockwaves; art authoring and repeated comparisons included. |
| Integration and performance review | Another 5–15 days | Crowded combat, close intersections, pause/time-stop, demo seeking, mission changes, alternate craft/weapons and AA modes; fixes and documentation. |

The combined planning range is **25–50 focused person-days, roughly 5–10 working
weeks**, for a polished core replacement in the native Linux port. Use **6–10
weeks** as the safer expectation while the complete hook map and art workload
remain unmeasured. Several contributors can overlap art and engineering, but
acceptance and integration remain sequential dependencies. An artwork-only
pass on a few chosen effects could be about **3–7 days**, retaining more of the
original geometry and stepping; that is a smaller product than the full suite.

The core estimate excludes a fluid/volumetric simulation, a general dynamic
lighting system, new destructible geometry, Windows implementation and exhaustive
35-mission acceptance. Those can make this a multi-month project. Artist-led
sequence reconstruction or difficult mission-specific hooks can also extend the
range. No FPS improvement is promised: better effects consume a budget that
must be measured.

Start with **one cannon impact and one engine exhaust**, using original and
enhanced toggles and identical captured conditions. Together they exercise
short-lived and continuously attached effects without requiring a new physics
system. Agree on palette, timing and restrained detail before scaling to the
large explosion families. Keep each family independently reversible.

## Validation still required before implementation acceptance

Static resource decoding establishes dimensions, sharing and geometry. It does
not establish every live emission path, duration, collision response or mission
use. Future work needs private silent native captures with copied settings/saves,
including front/side/rear exhaust, representative weapons, repeated destruction,
fog, overlaps, close walls, wide FOV, and the chosen resolution/AA modes.

Use original/replacement frame sequences at matched simulation times, verify
projectile/damage/sound behaviour is unchanged, and test pause/time-stop/replay
seek and level teardown. Measure full-frame CPU/GPU time in confirmed effect-heavy
scenes rather than inferring improvement from a pixel fixture. This study ran
asset/source/fact checks only; it makes no new runtime, performance, full-campaign
or Windows acceptance claim.
