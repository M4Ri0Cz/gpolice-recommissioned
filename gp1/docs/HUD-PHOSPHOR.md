# Installed phosphor HUD

**Missing or damaged pack — 18 December 2026:** with `[HUD] Style = hd`, the game now checks `assets/hud/GPoliceHUD.bin` at start-up. When it is missing, damaged, rejected by the loader or switched off by `GP_HUD_PHOSPHOR=0`, Graphics Setup greys out HUD → HD with a line saying why, the flight shows the wholly original HUD, and the log reads `[presentation] [HUD] Style = hd shows the original HUD: …`. Before, the original HUD was drawn with the C033 vector lettering of `[HUD] VectorText` over it. In schema-2 profiles `VectorText` no longer pairs with the original artwork; schema-1 profiles keep their own switch, as the `Remastered=false` row of the table under "Digit weight and independent intensity" describes. [HD presentation](GRAPHICS-MENU.md#hd-presentation)

When an idle demo returns to the original menu, a final HUD glyph can enter the native frontend draw cache. That cache now replays the prepared HD cell directly. The fix covers both packed font atlases. [Frontend drawing and verification](NATIVE-FRONTEND-CACHE.md)

The user's 2026-11-04 instruction to replace the vanilla HUD authorizes installation of the previously reviewed artwork, including the smoothed aradar02 fill. The native OpenGL game now loads `assets/hud/GPoliceHUD.bin`. Restart the game to use it. The cockpit, its instrument displays and geometry, and the G-Police, Krakov, Nanosoft and Civilian target symbols remain unchanged.

The [original investigation and review](HUD-PHOSPHOR-REVIEW-20261104.md) preserves the source inventory and reconstruction decisions. Its earlier “not installed” statements describe the review checkpoint. The installed source of truth is the reviewed SVG artwork plus the documented segmented-digit weight recipe in the builder, including the later aradar02 correction; the game does not alter those masters or the original resource archives.

## What changes

The pack contains 49 texture replacements: radar lines/fills, curved ladder frames/fills, all eleven shield states in both original sizes, the altitude tape, and the two Maz atlases containing HUD lettering and segmented numerals. Original animation, crop selection, shield state, text strings and alpha arguments remain controlled by the game. The 2026-11-05 layout pass repositions only the marked groups after their original geometry is generated. The four excluded symbols have neither pack entries nor permitted loader handles.

The two reviewed dynamic owners—the aiming reticle at original 45570C and weapon/ammunition bar at 4534FC—receive a local phosphor treatment while retaining their live coordinates, colours and values. Other moving brackets and lines retain their existing drawing. The effect does not add screen-wide scanlines or process the cockpit/world image.

The former C033 angular HUD text path is bypassed while the pack is loaded, allowing the original text code to select the reviewed Maz atlas. The user's `VectorText` setting is preserved and becomes effective again when the pack is disabled. *(18 December 2026: in schema-2 profiles only through `[HUD] Style`; see the note at the top.)* Map scaling, outer FPS lettering and menu fonts retain their previous paths.

## Artwork and resource ownership

[scripts/build_hud_art.py](../scripts/build_hud_art.py) reads the review's reconstruction manifest, scope exclusions, original extracts and phosphor SVGs. It renders those vectors at eight times each original texture dimension, with the same four-source-pixel margin on each side. For example, the 128×32 aradar02 source becomes a 1088×320 runtime texture. The larger 2176×640 review PNG remains available; no original bitmap is enlarged to manufacture the artwork. The current runtime pack stores about 181.4 MiB on disk for its phosphor and clean planes. The loader compacts this to about 90.7 MiB of retained CPU pixels after selecting intensity (the initial shared-atlas pack used 77.5 MiB); only used textures are uploaded to the GPU, on first use.

The current pack's `GPHUD004` format has a bounded entry count and 48-byte entry headers: a 64-bit FNV-1a fingerprint, original owner handle, width, height, TEX flags, output dimensions, padding, atlas flag, pixel byte count and glyph count. Font entries then contain 48-byte glyph records (eight little-endian unsigned integers for source rectangle and export tile, followed by four IEEE-754 floats for core bounds), followed by two equal-sized RGBA8 planes: authored phosphor, then unfiltered core. The pixel byte count describes one plane. Gauge entries have zero glyph records. The former `GPHUD002` and `GPHUD003` layouts are historical and are rejected by the new loader. The builder checks the original bitmap's SHA-256 against the source manifest before recording its packed pixel payload fingerprint. It writes [GPoliceHUD.json (reference)](HISTORICAL-REFERENCES.md#ref-0b5a40e0f97b) with source and reviewed-SVG hashes and the complete pack hash.

[src/render/hud_art.inc](../src/render/hud_art.inc), included by the texture owner, validates the entire pack before enabling it. Matching requires the exact original HUD owner handle, dimensions, flags and packed BMP pixel payload. The first candidate matched decoded RGBA instead; private flight exposed different runtime colour-resolved hashes for the gauges, although their descriptor identities matched. The final matcher uses the indexed artwork identity so runtime palette preparation cannot prevent loading the approved source-coloured artwork. It does not match by appearance, dimensions alone or a broad range of texture IDs. The two font owners and 47 gauge owners are explicitly bounded; cockpit and excluded target-symbol owners are rejected.

Registration keeps original logical dimensions, source flags, resource leases, revisions and cache handles. Only the uploaded GPU image changes. Existing cache eviction, address-reuse checks, suspend/rebuild and texture release remain responsible for lifetime. Missing, malformed or incompatible packs leave the prior HUD path active. An individual bitmap mismatch retains that original texture and is reported when `GP_HUD_TRACE=1` is set.

## Placement, crops and sampling

The reviewed transparent margin must not shrink the artwork. [hud_geometry.h](../src/render/hud_geometry.h) recovers the affine mapping from the submitted quad's original UV corners, maps those UVs into the padded image, and extends only whole-texture boundaries into the margin. This works after original rotation, reflection and altitude storage transposition. Internal gauge crop boundaries remain fixed. Font cells now map to independently padded tiles as described below; their original advances are retained. Thus source anchor `(0,0)` stays at the same point within its layout group, and the altitude's moving crop remains driven by its original code.

The texture is sampled linearly without mipmaps, independently of the user's scenery filtering choice. Coverage alpha preserves the antialiased edge and glow; a binary colour-key cutoff would discard them. Original additive overlays remain additive: ONE/ONE becomes ALPHA/ONE for fractional edge coverage, while existing ALPHA/ONE and ordinary ALPHA modes are preserved. The original ONE/ONE mode ignores vertex alpha, so that ignored alpha is reset to 255 before using the new texture coverage; existing source brightness is retained. Opaque keyed draws use ordinary alpha. This avoids darkening the scene with a formerly additive radar fill. This override belongs only to tagged replacement draws and does not modify the original material-state tracker. The renderer clears the classification on upload/update and releases it with its image, preventing reused GPU slots from inheriting HUD treatment.

The authored SVG filter uses the reviewed 1.10 core colour gain, near Gaussian sigma 0.168 source pixels at 0.36 opacity and broad sigma 0.6 source pixels at 0.30 opacity. The segmented digit recipe below uses a tighter halo. The startup intensity blend and extra high-end emission then control final strength. These are local texture-space effects. Actual displayed brightness also depends on the original draw's colour/alpha and the scene beneath it.

## Dynamic reticle and weapon bar

[scripts/integrate_hud_phosphor.py](../scripts/integrate_hud_phosphor.py) checks the supported original executable hash and wraps exactly two calls from the original HUD owner. It sets a renderer scope before each original function and clears it immediately afterwards. The same idempotent integration runs from `scripts/lift.sh`; it also wraps the five layout groups described below. No original executable bytes or game state are patched at runtime.

Inside that scope, untextured line pairs and rectangular quads become small triangle quads with a three-logical-pixel margin. A fragment shader calculates the rectangle coverage and the two Gaussian edge contributions analytically. Lines retain their live endpoints, direction, one-logical-pixel core and endpoint colour gradient. The original callers still determine target colour, ammunition fill, opacity and visibility. Shader parameters are part of the queued material, so delayed draws cannot inherit a later scope value; adjacent ordinary draws use zero phosphor extent. There is no framebuffer readback or whole-screen blur.

### Crosshair correction — 2026-11-05

The user reported that the crosshair disappeared with phosphor enabled. The
initial conversion assumed every four-vertex untextured polygon in the scope
was a positive, axis-aligned rectangle. The original thick-line decoder in
`src/render/engine_lines.c` instead offsets each endpoint toward the viewport
centre. Vertical, reversed and skewed crosshair quads can therefore produce a
zero or negative inferred width/height; the conversion returned without drawing
them. The earlier line fixture exercised two-vertex lines and a regular weapon
bar rectangle, so it did not detect this case.

`gp_hud_rectangle` in `src/render/hud_geometry.h` now checks all four edges and
positive dimensions before selecting the rectangle shader. Unsupported quads
continue through the original renderer with their exact geometry, colour and
blend state. They are neither discarded nor forced into a rectangle. This
restores the original thick crosshair strokes; those irregular strokes retain
their original appearance, while eligible lines, the weapon bar and the texture
pack keep their phosphor treatment. Radar transparency and the INI switch are
unchanged. The recovery executable is under
`local/hud-crosshair-20261105/baseline/build/`; settings need no migration.

The GPU regression renders vertical, skewed and reversed thick-line quads
with phosphor scope off and on and requires identical complete images, with
80 lit pixels. The existing core/glow and additive background checks also
pass. See [crosshair evidence (reference)](HISTORICAL-REFERENCES.md#ref-456a647935d9) for the
exact executable, private flight captures and bounded validation scope. Three
focused CTests and both GPU fixtures passed. Private Mission 2 flight at
3200×2000 confirms the crosshair is visible before and after pause/resume,
with radar transparency retained. All owned children and private audio were
cleaned up. Alternate weapon reticles, other craft and Windows remain untested.

## Marked layout changes — 2026-11-05

The user's annotated screenshot requested a smaller radar with an unchanged
red arrow, slightly smaller centred shield digits, and more symmetrical corner
placement for the shield, altitude and weapon displays. The installed phosphor
path now uses these presentation rules:

| Group | Placement |
| --- | --- |
| Radar body and contacts | 80% of the original width and height, around the original group centre |
| Red and green heading markers | Each two-line marker moves to the smaller radar but retains its original size and shape |
| Shield ring | Equal top and right margins, each 4% of logical viewport height |
| Shield digits | 85% of their original size; their collective visible core bounds are centred on the ring |
| Altitude group | Equal left and bottom margins of 4% of viewport height |
| Weapon names, bar and ammunition | Equal right and bottom margins of 4% of viewport height |

At 3200×2000 the margin is 80 logical pixels. It is measured against submitted
group geometry before phosphor padding. Health numbers are the exception: the later text correction measures their visible core rather than transparent character boxes. Other corner groups retain their submitted bounds. Existing texture
padding and the original logical-to-output viewport mapping remain in place.
The cockpit, outer segmented arcs, crosshair, target panel, excluded symbols
and FPS overlay retain their previous positions. The changes follow
`[HUD] Remastered`; setting it false restores the prior layout too. Phosphor intensity zero retains this layout.

### Ownership and rendering flow

`src/render/hud_layout.inc`, included by the native renderer, buffers copies of
validated draw packets between audited original call boundaries. The owner
mapping is radar `44CC70`, heading markers `45321C`, shield `452F14`, the combined
weapon functions `4538CC`/`4534FC`, and combined altitude functions
`454B9C`/`454F6C`. The existing hash-guarded integration script validates each
boundary and regenerates these wrappers on every lift. Grouping whole owners
keeps live labels, fills and contact geometry together; it does not change game
state, radar range, aiming coordinates, shield values or altitude values.

At a group end, the renderer computes bounds and transforms only copied X/Y
coordinates. It then replays the packets in original order through the existing
renderer. Materials, texture IDs, indices, depth, UVs, colours, fog and each
packet's phosphor scope are retained. Replayed packets cannot be captured again.
The two original number calls (`453066` and `45320E`) explicitly mark numeric
packets, so a changing digit count remains centred. Atlas identity alone is
insufficient: the low-shield `CRITICAL` warning uses the same font atlas. It
retains its original size and vertical offset below the ring; its complete
text group is shifted horizontally if needed to stay inside the corner margin. The heading owner emits two independent pairs: moving their
shared bounds would leave the red marker too far out, so each pair gets its own
translation toward the radar centre. Neither pair is scaled.

The retained storage holds at most 4096 packets, 65536 vertices and 131072
indices. It is reused between groups without per-frame heap allocation. If a
group exceeds a limit, all captured packets are replayed at their original
positions and subsequent packets pass through, preserving complete original
rendering rather than dropping part of a display. The transform is inactive
outside the audited groups, outside gameplay, or when the remastered HUD is disabled.

### Validation and recovery

The GPU fixture checks the 80% radar dimensions, fixed-size markers on both
sides, equal corner margins, centred 85% digits with an independently preserved low-shield warning, following-draw isolation and
disabled-layout fallback. It retains the crosshair and additive transparency
regressions. Four focused CTests, both GPU fixtures and integration idempotence /
unknown-boundary refusal passed. Final private flight confirms the marked
layout and crosshair through pause/resume, with owned process/audio cleanup.
See [layout evidence (reference)](HISTORICAL-REFERENCES.md#ref-a55aef1626fc) for
build identities, focused checks and private gameplay captures. An independent subagent review identified the shared-atlas low-shield warning
case; explicit number scopes and a ring/number/wider-warning regression correct
it. The subagent reviewed the correction and found no further actionable issue.
The warning branch is covered by that GPU fixture, not a live low-health flight. The first
fixture used an invalid synthetic atlas size and was corrected to the actual
pack contract; that failed fixture is retained as diagnostic history.

The initial layout flight showed that the heading owner contained two markers;
the final build positions each independently. Runtime coverage is bounded to
Mission 2, Linux OpenGL, 3200×2000 and pause/resume. Alternate craft, other
weapon sets, all resolutions, Windows and performance are not certified by
this check. At that layout checkpoint the artwork pack and INI were unchanged; the text correction below subsequently repacks the two font entries. Recovery copies
of the previous executable and edited sources are under
`local/hud-layout-20261105/baseline/`. Set `Remastered = false` and restart for the
previous HUD and layout, or restore the snapshot executable to retain the
previous phosphor HUD layout.

## Text isolation and visible health centring — 2026-11-05

The user supplied close-ups showing disconnected lines below letters and beside
the altitude unit, plus a health number that remained off-centre. The previous
font export applied one phosphor filter to an entire densely packed atlas.
Neighbouring characters therefore contributed glow inside one another's cells;
linear sampling could also cross a shared edge. Insetting texture coordinates
alone would leave the already baked contamination. Separately, the layout pass
centred invisible character rectangles. The segmented `1` occupies only the
right side of its original cell, so `100` has asymmetric empty margins.

The builder now reads the original cell table and associates each nonempty cell
with its exact element from the reviewed SVG. It renders that element alone,
with the same phosphor parameters and four source pixels of padding on every
side. All 60 cells—including the original placeholder and the segmented digit
and percent cells—receive distinct export tiles. No character outline, wording,
advance or original source file is replaced. Both atlases remain eight-times
source resolution: the small export is 1024×1408 and the large export is
1536×2304. Their extra padding increases pack storage by about 13.2 MiB. The
other 47 texture pixel payloads are byte-identical to the preceding pack.

A second, unfiltered render measures each character's core bounds at alpha
128/255, excluding its glow. Bounds are expressed in source units relative to
the original character cell. These measurements and both source/export
rectangles travel in the pack. The loader checks their finite, ordered bounds,
source containment, exact padded tile dimensions, tile containment and overlap,
and rejects invalid packs before enabling replacements. The renderer copies the
metadata into the GPU texture's lifetime and frees it on update, release, slot
reuse or shutdown; it does not retain pointers into temporary loader storage.

For each audited four-vertex font draw, `hud_geometry.h` matches the original
UV rectangle and maps it to the isolated tile. The affine screen mapping extends
the character's quad only to accommodate its own halo; original character
advances remain controlled by the game. Reflection and transposition use the
same mapping. This is a complete-cell contract: arbitrary cropped or non-quad
atlas draws are unsupported. Unknown cell rectangles fail explicitly instead
of sampling unrelated repacked pixels. The audited OEM string and number paths
use the complete cells covered by the table; private flight and pause reached
no unknown-cell failure.

For health numbers, `hud_layout.inc` projects each character's measured core
bounds through that same mapping, unions the visible boxes, then centres that
union on the shield ring at the existing 85% scale. It recomputes this for every
number draw, including changes in digit count. The explicit number scopes still
separate the `CRITICAL` warning, which retains its size and placement below the
ring. The cockpit, excluded target symbols, radar transparency, crosshair,
corner margins, original blue weapon-bar outline and INI settings are unchanged.

### Checks and recovery

The earlier opaque-rectangle fixture could not expose asymmetric glyph margins
or shared-atlas glow. The updated GPU fixture loads the actual pack, renders
`100`, `99`, `5`, `1` and `0` from both font sizes, and measures each visible
centre against the ring. Maximum measured error was 0.34 pixel horizontally and
0.16 vertically, below one-pixel raster precision. It also checks the actual
same-atlas `CRITICAL` warning beneath the ring and clear margins below the
reported letter families. The pack fixture inspects all 120 isolated glyph
margins. Existing crosshair, additive transparency, layout and disabled-path
checks continue to pass, along with the keyed-effect GPU fixture and eight
focused CTests.

Private Mission 2 flight at 3200×2000 with 2× MSAA confirms clean pause, altitude
and weapon lettering and centred health `100`, through freeze/pause/resume.
The independent subagent reviewed both implementation and actual capture crops,
with no remaining actionable issue. Copied settings/saves, hardware-free audio
and owned-process cleanup were verified. Low-health centring/warning cases are
GPU fixtures rather than live low-health flight; other craft, all resolutions,
Windows and performance are not certified. See the [text correction evidence (reference)](HISTORICAL-REFERENCES.md#ref-98081c0d9997)
for exact hashes, captures and preservation checks.

Restart the game to load the updated executable and pack. `[HUD] Remastered=false`
restores the prior HUD path; legacy `Phosphor=false` remains a file-read compatibility alias when Remastered is absent. To restore the immediately preceding
phosphor version, restore **both** `build/gpolice-native` and
`assets/hud/GPoliceHUD.bin`/`.json` from
`local/hud-text-fix-20261105/baseline/`; its older executable expects the older
pack format. Preserve the current INI and saves. Review masters remain unchanged.

## Digit weight and independent intensity — 2026-11-05

The user requested more defined, chunkier segmented digits, followed by a
stronger adjustable phosphor effect with a separate remastered-HUD switch.
The installed settings are:

```ini
[HUD]
Remastered = true
PhosphorIntensity = 75
```

| Setting | Result after restart |
| --- | --- |
| `Remastered=false` | Previous HUD artwork, layout and configured VectorText path |
| `Remastered=true`, intensity `0` | Remastered artwork and layout with clean antialiased strokes, no phosphor halo or gain |
| Intensity `50` | Prior authored glow/brightness, with the newly tightened digit style |
| Intensity `75` (default) | 1.5× authored glow contribution and up to 25% extra emitted light |
| Intensity `100` | 2× authored glow contribution and up to 50% extra emitted light |

The integer range is inclusive 0–100; out-of-range and fractional values are
rejected. Bright channels can saturate, so the extra-light figures are ceilings.
The old boolean `Phosphor` is retained only as a retired file-read compatibility
alias: it supplies `Remastered` when the new key is absent. Explicit Remastered
wins regardless of line order. Runtime uses the new master alone; intensity
zero never disables the remastered pack or its layout. The ordinary profile
and template use the two new keys. Other configuration values and saves are
preserved. There is no live INI reload.

### Sharper, heavier numerals

For segmented digits 0–9, the builder adds a four-design-unit vector stroke
with miter joins and a miter limit of two, then clips it to the original ink
envelope. The outer size, spacing and measured centre therefore stay stable
while strokes become fuller and counters slightly smaller. Their broad halo
uses sigma 0.30 source pixels at 0.18 opacity; the near halo uses sigma 0.10 at
0.24 opacity. This gives these numerals a more defined core even at high overall
intensity. The core measurement is regenerated from the adjusted vector.

This is the shared segmented numeral face: it also affects original target
numeric displays using those cells. Ordinary Maz lettering/text digits, the
percent symbol, gauge shapes, cockpit and excluded target symbols retain their
artwork. The builder copies the source definitions; review masters and original
archives are read-only. These numeric weight changes supersede the earlier
text-isolation statement that every exported outline was identical to its
reviewed master.

### How zero and intensity are implemented

GPHUD004 stores independent unfiltered and phosphor RGBA planes with matching
cell metadata. A clean image cannot be recovered reliably by fading a completed
glow image: that would also fade its character core. At startup, `hud_art.inc`
blends the two planes in premultiplied colour space, using `intensity/50` as the
glow contribution. Alpha and emitted colour are clamped before returning to
straight-alpha pixels for the existing renderer. Zero copies every exact clean
pixel, including antialiasing. Fifty selects the authored phosphor result;
higher values strengthen its contribution. This happens once, before uploads.

The loader checks a 256 MiB file limit, each plane span, all prior entry and glyph
bounds, and complete file consumption. It writes blended pixels forward into
already-consumed storage, copies metadata before reuse, then shrinks the buffer
and assigns final pointers. Retained CPU/GPU pixel storage remains one plane;
startup temporarily reads the approximately 181.4 MiB dual-plane file. There is
no second texture sample or framebuffer glow pass. Above 50, the renderer boosts
only copied tagged-HUD vertex colours; ordinary draws remain unaffected.

Eligible dynamic reticle/bar primitives use the same intensity and extra-light
gain in their analytic shader. At zero they take their original unglowed geometry
path. Irregular crosshair polygons keep their existing fallback. The master
switch still controls texture substitution and layout independently; radar
additive transparency is preserved throughout.

### Validation and rollback

Configuration checks cover legacy true/false, explicit-new-key precedence in
both orders, zero/default/maximum intensity and rejected invalid values. The
pack fixture compares every one of the 49 clean outputs byte-for-byte with its
stored core plane at zero. Real font GPU cases now include `96` as well as
`100`, `99`, `5`, `1` and `0` in both sizes, with the warning separate. At maximum,
the analytic test's core/halo samples increase from the former 110/6 to 180/18;
at zero they are 100/0. A tagged texture's dim tint rises from 100 to 150 at
maximum, while a following ordinary draw remains 100. The existing clean glyph
margins, additive radar, crosshair and layout regressions remain in place.

The [weight/intensity evidence (reference)](HISTORICAL-REFERENCES.md#ref-5413066c1450)
records the exact executable and pack, test results and final private Mission 2
captures at 0, 75 and 100. Flight and pause/resume use copied saves/settings,
hardware-free silent audio and owned cleanup. Independent source review found
no actionable issue. Other craft, every mission/resolution, Windows and
performance are not certified. Low-health values are exercised in GPU fixtures;
live flight shows health 100.

To revert this change, restore the GPHUD003 pack and builder from
`local/hud-digit-weight-20261105/baseline/` together with the preceding executable
from `local/hud-text-fix-20261105/candidate/bin/gpolice-native`. Restore only the
old HUD setting names if using that preceding executable, preserving unrelated
later settings. Prefer the new master switch for a temporary return to the prior
HUD. Legacy `GP_HUD_PHOSPHOR=0` still disables the complete replacement at startup;
it is an older master override, not the intensity setting.

## Operation and recovery

Edit `[HUD] Remastered` and `PhosphorIntensity` in the ordinary adjacent INI and
restart. The schema defaults are true and 75. The master is independent of HUD
visibility, map scaling and outer FPS text. Missing or invalid packs keep the
previous HUD path active. Normal enabled startup reports 49 reviewed HUD
textures. Keep the matching executable and GPHUD004 pack together when restoring
or packaging this build.

The pre-change executable and configuration snapshots are in `local/hud-phosphor-install-20261104/baseline/`. Restoring its `build/gpolice-native` also restores the former rendering code. Do not copy old settings over subsequent user edits. The review source files, cockpit assets, original archives, installed menu font pack and all pre-existing configuration values are preserved; the later weight/intensity change migrates only the HUD master key and adds its intensity control.

Rebuild the pack with system Python plus Pillow and an available Node/Sharp runtime:

```sh
python3 scripts/build_hud_art.py --output assets/hud/GPoliceHUD.bin \
  --node /path/to/node --sharp /path/to/node_modules/sharp
cmake --build build --target gpolice-native hud-art-test hud-pixels-test
ctest --test-dir build --output-on-failure -R '^hud-phosphor-art$'
```

Use a separate output path when reviewing new art. Changing the pack requires a restart. Native Windows packaging, installers, alternate asset revisions and the software-reference renderer are not implemented by this change; the latter retains its existing artwork.

## Verification

The [installation evidence (reference)](HISTORICAL-REFERENCES.md#ref-c1b47a373532) records final executable/pack identity, focused checks, private capture paths and preservation hashes. All eight focused CTests passed. The pack test checks allowed/excluded owners, modified bitmap rejection, malformed/missing/disabled pack fallback, all quarter-turn/reflection combinations, fixed anchors and internal crop boundaries. The GPU fixture measured an ordinary green line at 100, a phosphor core at 110 and an adjacent glow pixel at 6; a following ordinary draw returned to 100 with a zero neighbour. The transparency regression draws green 100 with original vertex alpha 128 over RGB (20,30,40): the final pixel is (20,140,40), retaining the background and the 110 phosphor contribution. The existing keyed-texture fixture also passed, preserving colour, fog and depth behavior outside the HUD.

Private gameplay uses copied saves/settings, a headless display, a hardware-free silent audio service and cleanup of owned processes. The final installed executable reached Mission 2 (runtime selector 1) at 3200×2000, entered time-stop, paused, resumed and then resumed simulation. The radar remained transparent before and after pause; buildings and cockpit braces are visible through its fill. Seven visible texture owners matched, with no bitmap mismatch reported. The disabled INI path was separately verified in flight on the preceding build; the final change after that check only restores ignored vertex alpha inside enabled phosphor draws. Both runs completed owned-process and audio cleanup. A fire input was delivered, but ammunition counters did not change, so this record does not claim a verified firing result.

The initial ordinary-alpha candidate obscured the radar background and was corrected after the user's report. Early candidates and navigation-only runs remain diagnostic history. The records identify the exact build for each run; cleanup of a bounded private process is not evidence of a normal in-game exit. This does not certify every mission, every shield state in gameplay, alternate craft, Windows or performance; visual preference remains the user's judgment.

## Selective interface bloom — 2026-11-06

Selective bloom now adds a weaker outer halo to the installed HUD textures, scoped primitives and vector messages. Existing PhosphorIntensity still controls the authored inner treatment. The new pass selects high-coverage cores and leaves cockpit textures unclassified. See [UI bloom](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06) for controls and limits.
