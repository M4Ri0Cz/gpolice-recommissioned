# Vehicle shadows — 2026-11-02

**Historical implementation checkpoint.** This report preserves the behaviour, limits, controls, hashes and tests of its named change. Later work supersedes some of those details; use [SHADOWS.md](SHADOWS.md) for the current implementation and [SHADOW-RECEIVERS-20261102.md](SHADOW-RECEIVERS-20261102.md) for the latest receiver evidence.

The native shadow option now covers rendered allied, enemy and civilian vehicles.
F4 toggles the entire vehicle-shadow effect for the current session. The existing
player silhouette and original-flat-shadow suppression remain in place. All
shadows remain hard, near-black (current opacity 250), and project straight down.
No user INI, keyboard profile, CFG or campaign save is changed by this update.

## Sources and rendering

The resolved original model draw supplies its world pose before deferred shadow
submission. Model+0x0c identifies its owner; player-owned components are excluded
from the new pass to avoid duplicating the established player silhouette.
Transform+0x00 is the Q14 basis, +0x16 the world position and +0x4a the Q8 scale.
These match the original 47A59C model refresh and 487988 draw path. No allegiance
filter or player-only distance window determines NPC eligibility.

Resource handles can alias different assets across missions. Identification uses
the resident resource's archive location and payload size, not arithmetic on its
handle. The catalogue covers 63 vehicle skins, their solid parts, all fifteen
standard city-traffic bodies, and twelve additional named vehicle bodies. The
result contains 105 resource IDs, 102 distinct source meshes and 1,588 archive
locations. Repeated archive copies share geometry. Engine-light sprites, missiles,
crates and fixed gun installations are excluded. Mobile artillery, droids and
gunboats are included. Source identity and hashes are in
`evidence/vehicle-shadow-sources.json`.

The generator is reproducible from the owned native OEM data and the preserved
resource reader:

```
python3 scripts/export_vehicle_shadows.py \
  --source local/oem-v1.19.2-game-data \
  --export-tools ../outputs/g-police-player-ships-v1/export-tools \
  --output src/render/shadows/vehicle_sources.c \
  --manifest evidence/vehicle-shadow-sources.json
```

*Note of 18 December 2026: the exporter in this repository has no
`--export-tools` option. It reads the archives with
[bloom_resources.py](../scripts/bloom_resources.py), and also writes the two
player shadow meshes, `src/render/shadows/models.h`, through
[player_models.py](../scripts/player_models.py). Run it as
`python3 scripts/export_vehicle_shadows.py --source local/oem-disc --output src/render/shadows/vehicle_sources.c --manifest evidence/vehicle-shadow-sources.json`.*

It cross-checks SHP polygon corners against independently stored edge endpoints.
Source scale is applied during export; the live component scale and orientation
are applied when building its continuous XZ silhouette. Translation reuses the
outline. Geometry is not rasterized, so this does not reintroduce the rejected
coarse shadow pixels. Animated parts use their own live model transforms.

One scene collector retains up to 32,768 opaque, nonvertical receiving triangles.
It reads the camera once per frame and excludes recognized vehicle hulls as
receivers, preventing self-projection. Each silhouette is clipped to nearby
receiver triangles and its height ceiling. Contact vehicles allow ground up to
their pivot, including models with wheels below the road. Shadows submit at the
world-complete seam, using existing depth testing and surface offset, before
cockpit and HUD layers. No extra original collision calls run per NPC.

The cache holds at most 256 model components, with bounded silhouette pieces and
shared build/project scratch. Repeated consumption of one model is deduplicated;
only entries observed in the current frame can draw. Unseen entries are eligible
for eviction, and detach frees every allocation. Capacity or geometry failure
omits the affected NPC enhancement rather than emitting partial geometry.

## Validation and limits

All 94 CTests pass. The new fixture checks every distinct source with identity
and tilted poses, archive aliases, independent casters separated by 60,000 world
units, road contact, duplicate draws, translation, rescaling and disappearance.
The live seam fixture separately checks civilian records, a non-player Havoc,
player-owner exclusion, duplicate suppression, frame expiry and F4 off behavior.
Address/undefined-behavior sanitizer checks pass with leak detection disabled;
LeakSanitizer could not run in the tool's ptrace environment.

Private Intel OpenGL flights use 3200×2000, the user's copied MSAA2/AF4 profile,
isolated silent audio and copied saves. They include on/off/on F4 captures and
source-labelled submissions from ground cars, bikes, trucks and flying traffic.
One intermediate run sampled 28 additional submissions in a single frame with
zero geometry/capacity failures. Exact final executable and cleanup evidence are
recorded in `evidence/vehicle-shadows-20261102.json`; private artifacts remain
under `local/vehicle-shadow-20261102/`.

Eligibility follows the game's resolved visible model draws: offscreen or
distance-culled vehicles do not independently cast into the view. This is not
city-wide shadow mapping. As with the existing player pass, visible receivers
are not a top-down first-hit map, so stacked overhang occlusion is still limited.
Perfectly vertical walls have zero area under straight-down projection; slopes,
bevels and roofs remain eligible. Vehicle hulls do not receive NPC shadows.
The catalogue describes original OEM models; replacement geometry requires a
corresponding catalogue update. Private traffic checks and source/pose fixtures
do not establish every ally/enemy type in every mission, broad performance,
the user's exact close views, or Windows acceptance.

Rollback binary: `local/vehicle-shadow-20261102/baseline/gpolice-native`
(the prior F2/F3/F4 build). Preserve current user settings when restoring it.
