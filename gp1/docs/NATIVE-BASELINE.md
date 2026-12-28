# G-Police: Recommissioned — active native baseline

**26 December 2026 · Local Windows I1–I2.** [The f9d396e integration guide](WINDOWS-UPSTREAM-F9D396E.md) records the current development branch and its validation scope. The accepted Windows install and Unicode installer remain separate checkpoints.

<a id="presentation-20261226"></a>
**26 December 2026 · Presentation.** Rebuild with the supplied fonts and HD artwork using [the current instructions](../BUILDING.md#menu-artwork-and-crt). [Source checks](DEVELOPMENT.md#presentation-20261226). Compare custom profiles separately from the stock template.

**26 December 2026.** Use the [current player settings](../README.md) for Furthest, the four Effects levels and optional subtitles. Follow the [updated contributor steps](../BUILDING.md) for the generated tables. [Offline capture](DEMO-TOOLS.md) uses a separate replay table. Ordinary playback requires no capture variables.

**26 December 2026 · Unicode runtime candidate.** The owner approved the narrow
runtime changes needed for Czech installation destinations. A separate Windows
`wmain`/UTF-8 file adapter candidate is being validated in Debug/Release, retaining
the accepted binary and reference installation. Its new identity and independent
acceptance are separate from the older upstream-1002 reference.
[Current implementation](../../BUILDING.md).

**26 December 2026 · Private installer candidate.** A separate installation
workflow reuses the accepted upstream-1002 executable without changing gameplay.
It imports owned original media, keeps tools/temp on the selected drive, preserves
profiles on managed updates and provides standalone native launchers.
[Design, checks and limits](../../BUILDING.md). This adds no public installer
or independent installer/gameplay acceptance.

Independent installer QA subsequently returned FAIL for frontend error exits
and unsupported Czech destinations. A focused frontend correction is prepared;
Unicode destination support remains open pending scope approval. The accepted
game binary/reference are unchanged. [Current correction](../../BUILDING.md).

**Windows upstream-1002 update.** Accepted GP1 code includes shared sources,
C++17 and upstream GP1-008/010/011 corrections. Independent technical, gameplay
and performance QA passed within scope; Mario confirmed manual acceptance.
[Current results and limits](WINDOWS-UPSTREAM1002.md). Mission-entry coverage is
not full campaign completion.

## Windows fork status

The Windows fork uses the public upstream Beta 3 renderer with preserved guest safety/ABI and separate Windows build adapters. [Current Windows notes](WINDOWS.md) and the [root README](../../README.md) distinguish preceding technical QA/performance evidence from new source-build and full-campaign gameplay acceptance. Graphical artifacts remain open; there is no public Windows installer or GP2/GPed port. Earlier platform-specific results below retain their original scope.

**15 December 2026 · Mouse regression tests.** Both Linux builds pass the [four mouse tests](TESTING.md#mouse-gamepad), including [gamepad suppression and mouse restoration](MOUSE-MENU.md#gamepad-handoff). The tests simulate the active input device. Player controls are unchanged.

**15 December 2026 · Queued texture allocation.** The renderer now refills only the free slots when a group of textures is requested. Flight blur keeps its usual settings. [Implementation](RENDER-THREAD.md#texture-name-pool) · [Checks](TESTING.md#texture-name-pool).

**15 December 2026 · Object projection.** A guard on both projection axes keeps distant corners from wrapping across the screen at large focal scales. No camera or quality setting needs to change. [Implementation](NATIVE-PROJECTION.md#object-projection) · [Checks](TESTING.md#object-projection).

**15 December 2026 · Benchmark pacing.** Paced benchmark runs now handle a late wake without wrapping the remaining wait. Ordinary play and STEP alone keep their existing timing. [Implementation](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing) · [Checks](TESTING.md#bench-pace).

The Linux launcher loads a published campaign revision when available. Each new process selects the active revision. An explicit `--data` keeps the supplied folder. [Campaign workflow](../../gp2/docs/GPED.md#opening-an-original-game-map).

**13 December 2026 · Effects for MIS-HYP, MIS-FIRE and MIS-STAR: installed at 09:08 on 14 December 2026.** `gp1/build/gpolice-native` is `27e821f7…` and `gp1/build32/gpolice-native` is `4ffb3127…`, installed at the user's request. They replace the 17:56 players of the paragraph below, which draw these three missiles as the original does and are kept in the kit as `players/fx2-64` and `players/fx2-32`. Committed on `beta-3` on 14 December 2026, on top of the 17:56 version's source: at **Low** and **Medium** the hypervelocity missile's wake, the Firestreak's trail and thrown bits, and the Starburst's bolts and bursts are drawn as meshes, on every renderer as before; **Original** equals the 17:56 players' Original on four routes that fire them (largest step 1). No setting changed. The IR missile's shock ring is now a thin line seen from its own plane. The same bytes are in the kit as `players/wip-64` and `players/wip-32`; CTest 133 of 141 on both, the usual eight failing. Flown on the full renderer, at an OpenGL 3.0 ceiling and on the legacy renderer at its default and a 1.4 ceiling; not yet play-tested. [Guide](WEAPON-EFFECTS.md) · [Record](DEVELOPMENT.md#missile-effects-20261213)

**13 December 2026 · Effects: Original, Low and Medium.** Installed in both players at 17:56 and committed on 14 December 2026 on `beta-3`: Graphics Setup's Weapon Effects row is now **Effects**. **Low** draws the fire of Mission 1's weapons as stronger 3D meshes with sparks, embers, hot spots and a missile ribbon, on every renderer down to the legacy renderer at an OpenGL 1.4 ceiling. **Medium** adds a wide glare and light cast on the surroundings; it needs the full renderer (OpenGL 3.0 or later) and is greyed out on the legacy renderer, where a saved Medium runs as Low with a log line. **Original** is the game's own picture, compared by pixels with the installed player (largest step 1, equal to the noise between two flights). Built and tested on both architectures (CTest 133 of 141, the usual eight failing) and flown in scripted flights on the full renderer, at an OpenGL 3.0 ceiling and on the legacy renderer; not yet play-tested. The installed players (`13ff99f0…` x86-64, `c993d788…` i686) replace the 14:08 ones of the paragraph below. [Guide](WEAPON-EFFECTS.md) · [Record](DEVELOPMENT.md#effects-levels-20261213)

**13 December 2026 · Remastered weapon effects.** Installed in both players at 14:08 and committed on 14 December 2026 on `beta-3`: the fire of Mission 1's weapons (Cannon, Rockets, IR missile) can be drawn as animated 3D meshes in the original colours, chosen with **Graphics Setup → Weapon Effects**. Original keeps the game's own sprites and was compared by pixels with the installed player. Built and tested on both architectures and flown in scripted flights on the full and legacy renderers; not yet play-tested. [Guide](WEAPON-EFFECTS.md) · [Record](DEVELOPMENT.md#weapon-effects-20261213)

**9 December 2026 · Traffic density lookups.** On `performance-rewrite`, the installed players (`4d0c0d17…` x86-64, `236e5354…` i686) find shadow-casting vehicles through hash indexes, keep 512 shadow footprints instead of 128, and let the Medium shadow tier skip civilian traffic before reading it. Pictures are byte-identical to the previous players (`1cdfc3b0…`, `06d8f7a2…`). At 1920 × 1080 frames are up to 0.2 ms shorter. `GP_CASTER_INDEX=0` restores the old lookups for comparison. [Report](TRAFFIC-PERFORMANCE-20261209.md) · [Record](DEVELOPMENT.md#traffic-performance)

**8 December 2026.** The exemption and all five routes were verified again on
software Mesa and a GPU. On the user's machine demo 4 once ended in Mission
Failed, which no logged run has repeated. Original playback was found to depend
on the host frame rate and the display settings.
[Diagnostic log (reference)](HISTORICAL-REFERENCES.md#ref-da981d3e2ca0) ·
[Findings and fix options](ATTRACT-PLAYBACK-20261208.md).

For this source distribution, see [building and testing from your own disc](../BUILDING.md). Historical results below describe their recorded checkpoints.

## Unified controls — 8 November 2026

The native OpenGL game has a scrolling keyboard and mouse editor and a separate Gamepad tab with device selection and positional mapping. Both tabs display the original Control Setup title and a separate Debug controls section. Debug actions start unassigned. The installed build passed all 124 registered tests. [Controls guide](CONTROL-SETUP.md) · [Final build and layout verification (public measurements)](measurements/control-setup-layout-20261108.json)

## Mint bloom rollback — 8 November 2026

Before the controls update, the Applications → Games launcher used the restored traffic and shadow release. The executable rebuilt after revert `6f901f7` matched the saved pre-experiment binary byte for byte. The restored renderer uses one padded rectangle for each world, HUD or menu emission layer. All 123 registered tests passed in 32.60 seconds. [Rollback verification and experiment history](BLOOM-PERFORMANCE-20261108.md#rollback-verification)

## Mint traffic, vehicle shadows and 4K performance — 8 November 2026

The traffic/shadow checkpoint ELF had SHA-256 `f51e704fdc2c1b1e4737c08e8e8ae3c3a4166d446e35c10d62adf2f41678df53`. It uses the existing high-density vehicle budgets, avoids repeated CPU and OpenGL work for their faces, bounds flat shadow rendering to the projected caster, and resets mixed-height stencil counts within the existing coverage pass. On the 4K Mission 4 flight the saved Custom profile measured 98.95 FPS against 83.50 on the preceding executable. [Before/after results, haze timings, validation and rollback](TRAFFIC-SHADOW-4K-20261108.md)

## Modern gamepads and Weapons of Justice strafe — 2026-11-07

The current Xbox 360 and generic SDL default is the modern layout. The optional Weapons of Justice layouts retain their original buttons. The active gunship uses the sequel’s strafe response on bumper, keyboard and mapped mouse input. See the [flight implementation](WOJ-STRAFE.md) and [PAL mission trace](WOJ-STRAFE-20261107.md). See [current controls and setup](NATIVE-CONTROLLER.md), [PAL disc evidence](WEAPONS-OF-JUSTICE-CONTROLS-20261107.md) and [native verification (reference)](HISTORICAL-REFERENCES.md#ref-acf9deebc77f).

The 7 November modern-profile ELF had SHA-256 `46841de8c7ee2727fcdc6e9e4eacf7a512f418447a32124a940c2fd2faa8fd7d`. That build passed 123/123 registered regressions in 32.65 seconds using headless NVIDIA EGL and private audio. The current Mission 4 controller/strafe run exited normally with 13 live save hashes preserved. Its independent renderer trials measured all five named presets at 3840×2160. [Native flight evidence (reference)](HISTORICAL-REFERENCES.md#ref-521f9b8b3382) · [Graphics measurements](GRAPHICS-PRESET-PERFORMANCE-20261107.md)

## Mint XFCE on the Mint host — 2026-11-07

The active native checkout and normal launcher now use the shared ext4 SSD. The imported Custom INI and complete campaign state are the baseline on this host. See the [Mint installation, validation and recovery guide](MINT-XFCE-20261107.md).

## Distance culling follow-up — 2026-11-07

The radial fade now reads the configured range before the original pitch
allowance, keeping dome culling behind the fully faded boundary. Surface
distance uses clip W to avoid depth-buffer precision jumps. All 123 regression
tests pass. See [the repair, visual coverage and performance](RADIAL-DISTANCE-REPAIR-20261107.md).

## Weapon-wheel bindings — 2026-11-07

Restored the current INI’s weapon-wheel bindings to 9/10. Mouse Setup defaults
now restore them too, matching the native defaults; Cancel and custom choices
remain supported. See [Mouse Setup](MOUSE-MENU.md).

## Graphics style refresh repair — 2026-11-07

Changing menu/HUD styles after a mission now rebuilds uploaded textures from
retained source copies. It no longer calls the original archive loader while
that loader is unprepared, which caused the reported “TEX resource unavailable”
notice and damaged subsequent mission loading. See
[the repair and bounded validation](GRAPHICS-REFRESH-20261107.md).

## Graphics controls follow-up — 2026-11-07

Graphics Setup now has a neutral black 50%-opacity panel, clickable/draggable
numeric sliders and the original menu mouse movement policy. FOV defaults to
80, is capped at 90, and displays without a suffix. Original and Atmospheric
haze remain distinct in the Mission 4 comparison; the reported mismatch awaits
the user's retest. See [implementation and validation](GRAPHICS-FIXES-20261107.md).


## Graphics menu refinement — 2026-11-07

The [current menu](GRAPHICS-MENU.md) leaves the original title visible, uses a
narrower, more transparent panel with nine rows, centred values and section
headings, and the earlier recreated interface font. It restores
the original target cursor. Hover highlights rows/buttons, arrows stop at bounds,
and one click saves or cancels. Original background colours now follow the
original BGR555 channel routing. Current user settings are preserved. See
[the refinement report](GRAPHICS-MENU-REFINEMENT-20261107.md).

## Expanded Graphics Setup — 2026-11-07

[Graphics Setup](GRAPHICS-MENU.md) now exposes twenty controls in a wider, taller
scrolling panel. The initial schema-2 installation used Medium, with 90° FOV at a 4:3
reference; later user changes are preserved. Presets preserve personal display/FPS preferences, and HUD/menu switches
use an in-process resource refresh. V-Sync is Off/On. The optional Racc replacement is removed. Display FPS is
gameplay-only with fixed 24-pixel text cells. See [the bounded validation record](GRAPHICS-MENU-20261107.md).


## Project name — 2026-11-07

The native port is named **G-Police: Recommissioned**. The game window, launcher
and installed application shortcut use the name. Existing executable, settings,
save and desktop-entry paths remain compatible. See [naming and validation](PROJECT-NAME.md).
Earlier results below retain their original build identities and scope.

## Distance update — 2026-11-07

The native OpenGL renderer now uses [player-centred radial distance](PLAYER-DISTANCE-20261107.md)
for visible world fading and haze. Fixed-world GPU tests cover yaw/pitch/bank,
projection scale and Haze on/off; all 120 regression tests pass. The linked
report records bounded private gameplay and frame-rate comparisons.

## Extreme menu-return repair and richer crash reports — 2026-11-07

A reproduced return-to-menu failure exhausted the 4,096 native resource-copy
entries while only one was leased. Safe reuse now protects active leases and
recycles unused dependency copies within the same bound. Crash reports include recent
screen transitions, effective graphics/mission state and detailed resource
failures. Extreme's original billboard replacements omit the sumo family, so
those boards cannot display the raccoon. See [implementation and validation](MENU-RETURN-CRASH-20261107.md).

## Extreme animation and graphics audit — 2026-11-07

Extreme now reaches the original Very High asset tier through a corrected native
capability report. All four presets load in private Mission 4 checks; Extreme
also loads in Mission 35. The audit additionally repairs gamma changes silently
removing bloom texture selection. All 15 gamma levels are covered by exact
catalogue identities, 55,230 archive checks and live dark/normal/bright probes.
The final 120-test suite passes. Existing saved settings remain unchanged;
full campaign, long-session, Windows and performance acceptance remain open.
See [effective options, causes and validation](GRAPHICS-OPTIONS.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-9fdce45d365a).

## Traffic density assessment — 2026-11-06

The saved native traffic choice is already High. A [source-backed assessment](TRAFFIC-DENSITY-20261106.md)
links its 120-per-family budgets to 400 shared collision slots and proves an
unsafe exhaustion path in isolated original-code probes. Higher density is not
implemented or gameplay-validated; capacity handling and private measurements
are required before endorsing an increase. Runtime behavior remains unchanged.

## World-anchored dome haze — 2026-11-06

Haze follows world height and distance using the loaded dome's original RGB,
with the same 40%–80% layer for all missions. The November 7 coverage refinement
corrects projected-distance units, includes early recursive dome/city surfaces
and reduces colour banding. The later optimisation retains that shader and
stores exact compact positions, trims only off-scissor replay primitives and
uses one position/index upload. Paired dense-scene tests show a modest 2%–3%
median haze-pass reduction; private Mission 4 total FPS was essentially unchanged.
All 120 tests pass. The final and frozen renderers match exactly across 162
test frames at 0×/2×/4× AA. See [implementation and bounded validation](WORLD-HAZE-20261106.md) and
[current evidence (reference)](HISTORICAL-REFERENCES.md#ref-617c7e512edf). Earlier benchmark and
flight results remain historical evidence for their named builds; exact user-route,
full campaign, Windows and other-driver acceptance remain open.

## Global bloom shortcut — 2026-11-06

G now works throughout the focused native window, including menus, pause screens and demo playback. One shared input route preserves strength and suppresses key repeat. See [behaviour, validation and limits](SELECTIVE-BLOOM.md#global-g-toggle--2026-11-06).

## Selective HUD/menu bloom — 2026-11-06

A weaker separate halo now selects reviewed HUD graphics, vector HUD messages, menu lettering/control textures and native debug-menu text. It uses the existing G/global INI state and preserves authored phosphor/CRT controls. See [ownership, exclusions and validation](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06).

## Map-anchored haze study — 2026-11-06

The [completed approach report](HAZE-MAP-APPROACH-20261106.md) confirms stored
red, olive and cyan region RGB values in original Missions 1, 2 and 4, explains
player-region selection, and proposes height-dependent atmosphere followed by
bounded regional volumes. A full map editor is not required. This is source and
asset analysis only; no renderer or settings changed. See [extraction evidence (reference)](HISTORICAL-REFERENCES.md#ref-8d6a0c0d943f).

## Softer selective bloom — 2026-11-06

Bloom now uses a 1.4× filter radius for a slightly wider, softer halo, with shared conservative bounds and unchanged intensity controls. See [implementation and validation](SELECTIVE-BLOOM.md#softer-wider-spread--2026-11-06).

## Scaled-image crash repair — 2026-11-06

A normal-play abort on source rectangle `(0, -4, 127, 131)` is repaired. Both scaled-image callbacks now preserve valid signed texture coordinates, with bounded arithmetic and existing edge sampling. Original-code comparisons, exact adapter replay, GPU checks and 115 CTests pass. See the [current explanation](NATIVE-QUAD-FAMILY.md#signed-scaled-source-crash-repair--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-7b2c434108bc).

## Mission 4 traffic distribution — 2026-11-06

The [distribution follow-up](TRAFFIC-DISTRIBUTION-20261106.md) identifies
persistent absolute steering targets, road-family preferences, restricted spawn
tiles and different region population allowances. Original-byte probes confirm
classification, placement and route selection; an exhaustive synthetic generator
census shows a strong decreasing-Z preference at the first gate's coordinates.
This explains source mechanisms, not measured live road counts or a reproduced
queue. No traffic behaviour was changed. See [evidence (reference)](HISTORICAL-REFERENCES.md#ref-673236b07673).

## Map authoring and AI visualisation study — 2026-11-06

The [map and editor investigation](MAP-AUTHORING-AND-AI-VISUALISATION-20261106.md)
extracts Mission 1/2 regions, gates, authored objects and script points. A bounded
original-code tile lookup completes 27,776 calls and identifies tiles with
traffic rules. Debug machinery survives, but a usable map editor was not found.
A static interactive atlas and a staged plan for traffic/combat decision traces
are available; no live inspector, editor or AI change is installed. Browser
visual acceptance remains open. See [evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fde1f5d7445).

## Complete bloom coverage audit — 2026-11-06

Selective bloom now covers all four dome grids, reviewed later city/vehicle/animation textures, and plain streetlamp/vehicle light faces. Model colour remapping and a dim-source gate correction address missing lights. The catalogue has 1,758 explicit textures plus three artwork aliases and 651 plain-model archive locations. See the current guide for measured scene coverage and remaining limits. See [implementation and validation](SELECTIVE-BLOOM.md#complete-source-and-draw-path-audit--2026-11-06) and [audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-7ef2742b6cbf).


## NPC AI assessment — 2026-11-06

A [source and isolated-execution study](NPC-AI-STUDY-20261106.md) maps mission
orders, combat targeting/firing and civilian traffic. It confirms one-sided aim
perturbation and traces the dependency between animation and traffic sensing;
28 dispatcher, 163 target-selector and nine original-byte spread cases pass.
This is an assessment only: no AI behaviour changed and no live encounter or
campaign improvement was demonstrated.
The [expanded traffic/SetMood report](TRAFFIC-AND-SETMOOD-REPORT-20261106.md)
adds 22 original-byte traffic arithmetic cases and 12 SetMood dispatch cases.
Traffic intervals are in milliseconds and also participate in route timing;
SetMood's authored 0/1/2 scalar is unread by the supported command path. Its
original purpose remains unresolved, with no new behaviour installed.


## Bloom coverage correction — 2026-11-06

Fixed bloom selection rejecting runtime palette variants. Thirty missing emitters were recovered in a 361-texture capture, and six reviewed high-rise window textures were added. Private G off/on verifies exhaust and landing lights; 115 CTests and focused GPU checks pass. The live strength of 100 is preserved; full campaign/asset visual coverage remains open. See [cause, implementation and limits](SELECTIVE-BLOOM.md#coverage-correction-from-user-comparisons--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-112cc815df0f).


## Bloom keyboard toggle — 2026-11-05

The flight-only input scope below is historical; see the [global shortcut](SELECTIVE-BLOOM.md#global-g-toggle--2026-11-06).

G now toggles selective world bloom in focused keyboard flight. Bloom.Strength remains adjustable from 0–100 in the INI; the session switch preserves that intensity and restart restores Bloom.Enabled. See [guide](SELECTIVE-BLOOM.md#g-toggle--2026-11-05) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-20716eb0bd19).


## Untextured facade shadow occlusion — 2026-11-05

Six untextured polygon families now use world depth and receiver collection,
closing a path that allowed background shadows through opaque facades. All 114
CTests and six GPU configurations pass, including a regression that fails with
the old adapter. Mission 4 motel rendering/toggles were checked; the exact
reported silhouette was not reproduced in those runtime samples. See
[cause, checks and limits](NATIVE-POLYGON-VARIANTS.md#world-depth-and-shadow-occlusion--2026-11-05).

## Selective world bloom — 2026-11-05

[Selective bloom](SELECTIVE-BLOOM.md) now adds compact halos to explicitly
classified effects, lights, billboards and masked windows, before cockpit/HUD.
Default strength is 35; unknown bright surfaces do not emit. All 114 CTests and
focused GPU checks pass. A same-frame comparison and private Mission 2 timings
are recorded; all-campaign, all-asset and Windows acceptance remain open.

## Stencil shadows before effects — 2026-11-05

The native GPU path now draws solid geometry, stencil shadows, then blended
world effects, keeping explosions, smoke and exhaust above shadows while
retaining solid occlusion. See [ordering, validation and recovery](SHADOWS.md#shadows-before-world-effects--2026-11-05).

## Effects investigation — 2026-11-05

A static [effects source study](EFFECTS-STUDY-20261105.md) catalogues original
weapon, explosion, exhaust, smoke and shockwave assets, traces visual-object and
debris lifetimes, and proposes style-matched native replacements with effort and
validation boundaries. That report records an assessment only. The later weapon-effects implementation
was cancelled and reverted on 2026-11-05; original effects remain active. See
[rollback verification](WEAPON-EFFECTS-REVERT-20261105.md). The earlier smoke work was an
AA-cost optimization preserving appearance, separate from this quality proposal.

*(13 December 2026: a new implementation replaces the picture of each original effect shape at the
moment the engine draws it, for the weapons of Mission 1, behind a Graphics Setup choice whose
Original setting keeps the original effects. See [Remastered effects](WEAPON-EFFECTS.md). Later the
same day the choice became Effects: Original, Low or Medium. The paragraph above describes 5 November.)*

## Phosphor HUD — 2026-11-04

The latest [digit weight and intensity update](HUD-PHOSPHOR.md#digit-weight-and-independent-intensity--2026-11-05)
adds fuller, sharper segmented numerals and independent `Remastered` /
`PhosphorIntensity` controls. Default intensity is 75; zero retains the clean
remaster, and 100 strengthens glow and emitted light. The old boolean is a
compatibility alias. Private Mission 2 checks cover 0/75/100.


The later 2026-11-05 [text correction](HUD-PHOSPHOR.md#text-isolation-and-visible-health-centring--2026-11-05)
isolates each font glyph's glow and centres health values by visible core
bounds. Real-font GPU cases and private Mission 2 pause/flight pass; independent
source and capture review found no actionable issue. Low-health flight itself
remains untested; those values and warning placement have GPU coverage.


The marked 2026-11-05 layout update uses an 80% radar, original-size heading
markers, centred 85% shield digits and equal corner margins. It follows the
Remastered INI master (formerly Phosphor); cockpit and crosshair positions are preserved.
See [layout ownership and limits](HUD-PHOSPHOR.md#marked-layout-changes--2026-11-05).

The 2026-11-05 [crosshair correction](HUD-PHOSPHOR.md#crosshair-correction--2026-11-05)
preserves original thick-line polygons that the initial rectangle conversion
discarded. Irregular crosshair strokes use their original rendering; the
phosphor texture pack and transparent radar remain active.

The user authorized replacement after reviewing the source-based artwork. The native OpenGL build loads 49 reviewed HUD textures, including smoothed aradar02, plus a scoped phosphor treatment for the original reticle and weapon bar. The cockpit and all four target symbols remain unchanged. See [implementation, private checks and recovery](HUD-PHOSPHOR.md); the [review report](HUD-PHOSPHOR-REVIEW-20261104.md) retains the earlier offline checkpoint.

## Reconstructed menu lettering — 2026-11-04

Native menu words and the four active character atlases and the separate mission-number/Training textures now use the reviewed high-resolution font reconstructions beneath the CRT pass. Original wording, layout and input remain in the game. Interface v4 adds uniform source strokes, correct shared punctuation and mission-digit cells, and baseline/texture-margin fixes including lowercase d. See [font integration and limits](FONT-RECONSTRUCTIONS.md).


## Audio and briefing timing — 2026-11-04

The effects/speech maximum and default is restored to 22,050 Hz; the faulty
44,100 Hz option is removed. CD music continues at its existing 44,100 Hz
stereo rate. Fresh-launch Mission 1 narration matches the original sample rate;
briefing models now rotate using elapsed time. See [audio evidence and limits](AUDIO-SETTINGS.md)
and [preview rotation](LOADOUT-SPIN.md).


## Combat polygon correction — 2026-11-03

The linked textured decoder now follows the original endpoint and texture-coordinate
selection for disconnected or repeated edge endpoints, addressing the reported
Mission 4 first-shot polygon rejection. Memory, cycle and capacity guards remain.
See the [implementation and validation](NATIVE-TEXTURED-VARIANTS.md#combat-edge-stream-correction--2026-11-03)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fb1b92fd497), including the exact-encounter
reproduction limit. Haze and Lensflare remain enabled.

`native-recomp/` is the sole active development baseline. The former Wine/DLL
restoration remains a read-only behavioral and asset reference; it is not the
active launcher or a runtime dependency. Preserve its normal C058/bundle035
installation and isolated C059/C060 experiments. Do not delete or deploy those
experiments as part of native work. The native port has its own original-data
copy at `local/oem-v1.19.2-game-data/`: 39 source assets, 681,809,699 bytes,
checked against the native asset manifest. The launcher uses a local asset view
of those owned files, plus `local/original-v2.gpn` startup state; it does not
execute the Windows EXE at runtime. Offline build documents may still cite the
former restoration's original source path as provenance. See [README](../README.md),
[configuration](NATIVE-CONFIG.md), and [Stage 3 evidence](STAGE3-ACCEPTANCE.md).

## Civilian ship collisions — 2026-11-03

`[Gameplay] CivilianShipCollisions=true` enables normal player contact with all
ambient traffic classes, using original ship deflection and matched contact
health effects. Set false and restart to restore original behaviour. Filter and
health branch tests pass; private flight passes, while visible civilian impact
acceptance remains open. See [implementation and evidence](SHIP-COLLISIONS.md).

## Cockpit completion — 2026-11-03

The normal build completes the six regions in the user's marked FOV 100 / 16:10
reference. Havoc and Venom share the interior resources. The original opaque
pieces now draw during flight and pause, preserving the preferred lower access
panel. The lower glass sheet responsible for pink joins is omitted; the small
console fills draw after the original bottom lip. The two brace joins now slightly overlap beneath the original centre frame
to close the banked-view hairline, and no rejected side wings are added. Settings, saves
and launcher are unchanged. See the [implementation and limits](COCKPIT-COMPLETION.md)
and [live evidence (reference)](HISTORICAL-REFERENCES.md#ref-239c394d08d5). All 109 CTests pass;
private native gameplay covers Havoc, with Venom established from shared resources.
The later [brace-gap repair (reference)](HISTORICAL-REFERENCES.md#ref-3e5809fa4476) reruns
the two focused checks and adds banked-view/pause proof; the 109-test result
above remains the previous live/pause build checkpoint.

## Monitor and CRT presentation — 2026-11-03

The native frontend now composites the supplied monitor environment around
high-resolution menus, with mild glass curvature, a 480-line VGA treatment,
neutral lamp reflections and content-dependent bezel light. Height determines
room scale; aspect ratio determines horizontal crop. Movies use a height-fitted
4:3 CRT view and timed camera transitions. The main menu retains the wide room
view; Options, Load Mission, Training and other pre-game pages zoom in with
equal top/bottom bezel at every output height. Narrow and portrait screens
crop the sides rather than changing the close view's height.
Menu loading uses that closer view; loading directly after an FMV stays enlarged;
gameplay and its pause overlays bypass the CRT. At the 2026-11-03 checkpoint, the FPS counter appeared in
menus at the top-right of the complete output, outside the monitor. Disable all
CRT presentation with `[CRT] Enabled=false` on restart. See the
[current implementation and test limits](CRT-PRESENTATION.md) and
[original evidence (reference)](HISTORICAL-REFERENCES.md#ref-bb3336e1f2f7) and
[submenu zoom evidence (reference)](HISTORICAL-REFERENCES.md#ref-a9b63218f94b) and
[Training/Load Mission evidence (reference)](HISTORICAL-REFERENCES.md#ref-e80a156ffb0b),
and [height consistency evidence (reference)](HISTORICAL-REFERENCES.md#ref-a91f25983cca). Earlier unprocessed-frontend
measurements below remain historical records for their named builds.

## Restored weapons editor and level selection — updated 2026-11-03

The normal native build includes **B while paused** for the ammunition editor
and **L at the main menu** for level selection. These replace F5/F6. The editor
has visible rows, bounded changes and explicit Apply/Cancel. The chooser stages a
choice until New Mission. Campaign missions 1–35 then become the real campaign
position and use original completion/Save/Continue, independently of whether
`[Debug] LevelSelection` remains enabled. Training/secret choices retain isolation.
See [the feature guide](DEBUG-TOOLS.md) for provenance and ownership.

R starts or stops native recording during flight without pausing or restarting.
There is no fixed duration limit; mission exit, restart or switch finalizes the
active recording. P in pause opens the browser; playback still requires the
matching mission, difficulty and display size. The new playback bar provides
play/pause, five-second jumps and timeline scrubbing. K controls play/pause;
H hides the bar, whose starting visibility is `[Demo] ShowControls = true`.
Playback permits changing view, free look, free camera and time-stop. It
initially hides the HUD, cockpit and FPS display, restores the previous HUD
preference on exit, and omits the original on-screen DEMO label. The bottom bar
has its own visibility setting. The [current demo guide](DEMO-TOOLS.md)
distinguishes original machinery from the new recording, transport and spectator
code, gives the validation limits, and retains the controller/joystick capture
and future menu-entry follow-ups.

The final transport build passes 104 CTests. Private Mission 2 checks recorded
and replayed 91 seconds beyond the old limit, exercised mouse scrubbing and late
rewinds, moved the camera while playback was paused, verified automatic HUD
hiding and manual bar hiding, and preserved a recording when the mission was closed. The
[transport evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53) records the build,
earlier failed candidates, captures, scope and completed owned-process cleanup.

The earlier [campaign/demo evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050)
records campaign progression and the first, restart-based demo implementation;
its 80-second recording limit and pause-only recording flow are historical.
Full objective completion, device coverage and Windows remain unverified. Earlier
[99-test key-change evidence (reference)](HISTORICAL-REFERENCES.md#ref-a808874d0cf3) is historical.
User settings and saves remain preserved.

## Loading artwork — 2026-11-03

The supplied high-resolution GP/LOADING artwork is installed as the sixth native
art master. Separate crops preserve the original logo/label placement and gap,
with aspect-preserving centred 4:3 rendering at the output resolution. An explicit
loading scope keeps the artwork visible while the original progress bar advances;
menu AA bypass and gameplay transitions retain their existing controls. See the
[presentation guide](NATIVE-PRESENTATION.md#loading-replacement-and-frame-lifetime--2026-11-03)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-6bd3b49e448c). Other artwork,
user settings and saves are preserved.

## Loadout artwork — 2026-11-02

The native port now uses the supplied weapon-loadout composite as its fifth
menu master. Original text, controls, rotating model and pulse remain active;
full-resolution centred 4:3 presentation and menu AA bypass are retained.
Private 3200×2000 Mission 2 loadout and weapon switching passed. See
[the current presentation guide](NATIVE-PRESENTATION.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-90ff97a45933). Settings, saves and prior
artwork are preserved; other missions and Windows were not newly verified.

## Smoke experiment status — 2026-11-02

A separate full-resolution smoke layer is available in source behind the
developer switch `GP_RENDER_SMOKE=1`, for all four AA modes. It remains off by
default and the previous normal executable is preserved: controlled complete
GPU frames were slower on the current Intel GPU. Pixel fixtures are exact, but
real campaign smoke performance and visual acceptance remain unverified. See
[the implementation and evidence](SMOKE-PASS-20261102.md). This is not a new
performance improvement or a change to the user's settings.

## Current state

The native OpenGL renderer is active. The current profile and starting template
select 2× MSAA, 4× anisotropy, nearest texture sampling and enabled vehicle
shadows. These are the checked 2026-11-02 choices, not instructions to overwrite
later user edits. Parser fallbacks can differ; see
[NATIVE-CONFIG.md](NATIVE-CONFIG.md).

[SHADOWS.md](SHADOWS.md) describes the default GPU stencil shadow path. The player,
allies, enemies and civilians cast dark silhouettes straight down, with F4
controlling the selected mode. `[Shadows] Setting=0..5` and
`DrawDistancePercent=0..100` now select coverage and relative distance; the checked
live file/template use 5/100. `OpacityPercent=0..100` controls shadow darkness,
currently 70 (the same internal 179/255). Shorter ranges fade in the last 15% without softening
the hard outline. The [settings report](SHADOW-SETTINGS-20261103.md) records
mode, fade, GPU and gameplay checks. The CPU handles lifetime, ownership, current poses,
distance and receiver selection. The GPU determines coverage, blocks portions
beneath higher collected surfaces and composites at original receiver depth.
Exactly horizontal receivers use a direct GPU projection fast path. Offscreen
coverage and selected draw distance remain intact; no detail, resolution or
antialiasing setting was reduced. `GP_SHADOW_BACKEND=cpu` retains the former path.
Unsubmitted roofs and keyed cutouts remain outside both receiver models.

The [2026-11-03 feather update](SHADOW-FEATHER-20261103.md) adds a six-pixel inward
edge feather processed entirely by the GPU. Its mask stays at full drawable
resolution, preserving the interior's configured opacity (currently 179/255).
The later [custom-width update](SHADOW-WIDTHS-20261103.md) exposes
`[Shadows] SoftnessPixels`: any whole number 0–512, with 0 selecting hard edges.
Hard edges are now the chosen appearance: parser, template and checked live
file use 0. Positive widths remain experimental/debug only. *(10 December 2026:
soft shadows are retired. `SoftnessPixels` applies only with the hidden
`EnableAbandonedSoftShadows=true`, and the templates no longer list it.
[Retired soft shadows](SHADOWS.md#retired-soft-shadows).)*
Restart to apply. `GP_SHADOW_FEATHER=0` also forces hard GPU edges. Mask resolution,
normal AA, opacity and draw distance remain unchanged. Widths other than 6 use
separable full-resolution GPU filtering. Correctness was checked without new
rendering-cost measurements, as requested.

The [GPU report](SHADOW-GPU-20261102.md) records its 97-test suite checkpoint,
0/2/4-sample GPU regressions, sanitizer checks, complete shadow-work benchmarks
and private traffic validation. The earlier receiver build and 65.4% CPU-only
optimization result remain historical measurements of their own fixtures.
Exact supplied camera angles, all vehicle overlaps, broad campaign behaviour,
custom meshes and Windows remain open.

The later [offscreen orientation correction](SHADOW-ORIENTATION-20261103.md)
removes the original animation visibility gate for eligible shadow vehicles
within the selected range, without drawing their hidden meshes. Refreshing a
cached transform alone did not advance the underlying heading. Original animation
timing remains in use, and demo recording captures the effective decision.

The [debris correction](SHADOW-DEBRIS-20261103.md) makes each fragment use its
original polygon and local pivot in both visible and offscreen shadow paths.
Previously every piece reused the complete vehicle mesh. Catalogue, integration,
collector and GPU image checks pass. The final private gameplay run exercised
19 debris models, each using a one- or two-triangle fragment in the sampled
draw path. Full visual acceptance of tumbling shadows and unseen debris remains
user-led; the offscreen selection path is covered by component tests.

The original Graphics Options screen now exposes [Haze and Lensflare](HAZE-LENSFLARE.md),
including the original coloured horizon. Filtering and Anti-Aliasing remain
Unavailable in the menu and work through the native INI. The
[screen-edge correction](EDGE-RENDERING-20261102.md) removed native corner clamps
and affine world texture mapping. City performance remains scene-dependent,
with no all-scenes 120 FPS guarantee. Windows is deferred and full-campaign
validation is user-led.

| Capability from former restoration | Native status | Evidence and boundary |
| --- | --- | --- |
| OEM assets, movies, local music, saves | Implemented; bounded campaign acceptance | `local/oem-v1.19.2-game-data/`, `src/music.c`, `src/movie_kernel.c`, `src/render/movie_frame.c`; Stage 2 completed Mission 1 and loaded the Mission 2 briefing. Later missions and subjective audio are not established by that pass. |
| Modern keyboard, relative mouse, wheel/buttons, scripted Fire, Q/E strafe and lean | Implemented | `src/controls.c`, `src/dinput.c`, `src/controls_strafe.c`; original keyboard edits persist. The [gamepad checkpoint](NATIVE-CONTROLLER.md) covers a connected Xbox 360 and virtual device input. Other physical models and extra mouse buttons still require their own devices. |
| Demo recording and playback | Implemented with limits | [DEMO-TOOLS.md](DEMO-TOOLS.md); **Record demo** starts/stops from the current flight, automatic finalization on mission exit/switch, no fixed duration cap, seekable/hideable transport and spectator camera. **Demo browser** playback requires the matching mission; controller capture follow-up remains required. |
| Weapons editor and campaign level selection | Implemented | [DEBUG-TOOLS.md](DEBUG-TOOLS.md); **Weapons editor** opens from pause and **Mission selection** opens from the main menu. Explicit commit/cancel, original campaign saving and isolated special missions; full mission objectives remain outside the bounded checks. |
| Control Setup, free camera, time-stop, HUD/crosshair and FOV bindings | Implemented | Assign the optional actions in [Control Setup](CONTROL-SETUP.md). [Camera behaviour](CAMERA-TOOLS.md) · [Projection](NATIVE-PROJECTION.md) |
| 3200×2000, 16:10 Hor+, full detail, extended distance, dome and civilian visibility | Implemented with selected profile gates | `src/world_options.c`, `src/render/native_render.c`, `NATIVE-WORLD-OPTIONS.md`; the original V_FAR choice still gates extended distance. This is a finite current-region extension, not infinite visibility. |
| Native RGB8 world, original indexed TEX assets, fog/materials, VSync | Implemented; active OpenGL backend | `src/render/native_render.c`, `src/render/engine_texture.c`, `src/render/engine_material_resolve.c`; the software reference remains selectable. The current user profile selects 2× MSAA, 4× AF and nearest sampling. |
| AA, AF and texture filtering choices | Implemented in INI; old menu incomplete | `config/GPoliceNative.ini`, `src/config.c`, `src/render/native_render.c`. `ModernAA=msaa`, `MSAASamples=2`, `Anisotropy=4`, `TextureFilterMode=nearest` are the current saved choices. Haze/Lensflare availability is restored; Filtering and Anti-Aliasing remain INI-controlled. |
| Supplied menu art, centered frontend/movies, pulse and repeated-frame reuse | Implemented; bounded tests | `src/render/frontend_art.c`, `src/render/frontend_cache.c`, `src/render/movie_frame.c`; see `NATIVE-FRONTEND-CACHE.md`. Full campaign debriefing presentation is not established by menu fixtures. |
| High-resolution HUD/map text, pause View correction, FPS | Implemented | `src/render/map_text.c`, `src/render/hud_text.c`, `src/render/fps_overlay.c`, `scripts/integrate_presentation.py`. The FPS count is a presentation measure, not scanout timing. |
| Optional resource overrides and controller bindings | Implemented, disabled by default | `src/resource_overrides.c`, `src/dinput.c`; feature-specific reports retain hardware and pack limits. |
| C059 basic live shadow prototype | Historical isolated reference | Former mod `docs/SHADOWS-C059.txt`; it was not part of the normal C058 installation. The native integration uses the later C060 geometry and its own source-backed lifecycle. |
| Native player and other-vehicle shadows | **Implemented and enabled by request** | [SHADOWS.md](SHADOWS.md), `src/render/shadows/` and `scripts/integrate_native_shadows.py`; owner-aware receiving, offscreen lifetime tracking and GPU coverage/first-hit blocking are implemented with the limits above. The old fixed-address arena patch is not a native requirement. |
| Native Windows executable/installer and broad campaign/device parity | Deferred or unverified | `STAGE4-PREPARATION.md`, `WINDOWS-PORT-NOTES.md`, `CAMPAIGN-COMPATIBILITY.md`; Linux engineering acceptance does not imply these passes. |

“Implemented” here means a native source path exists and has its stated focused
checks. It does not promote private component tests to a user-visible, all-mission
acceptance claim. The large [restoration port matrix](RESTORATION-PORT-MATRIX.md)
retains its 2026-11-01 starting labels and plans as historical context; use
this page and the latest development entries for current status. The latest
tested demo behavior, binary identity and feature evidence are linked from the
[current demo guide](DEMO-TOOLS.md). The earlier
[campaign/demo record (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050) and dated
[Stage 3 sign-off](STAGE3-ACCEPTANCE.md) retain their earlier identities.


### Historical time-stop verification — 2026-11-03

T freezes ordinary gameplay independently of F2, with camera movement, keypad
FOV and F3 HUD/crosshair removal still active. The private Mission 2 check held
the clock/player/observed world records fixed and produced pixel-identical
HUD-free captures two seconds apart. Escape retained the freeze; T resumed
without catch-up. All 103 CTests passed. See [Camera tools](CAMERA-TOOLS.md#time-stop)
and [the evidence report (reference)](HISTORICAL-REFERENCES.md#ref-e2471fdb5d32) for exact build,
controls, the then-current recording/playback exclusion and bounded acceptance.
The later [demo transport implementation](DEMO-TOOLS.md) enables time-stop during
native playback. Normal settings and campaign saves were preserved in the
historical check.

### Billboard source study — 2026-11-03

A read-only [billboard investigation](BILLBOARDS-20261103.md) identifies the
original screenshot artwork, shared animation frames, segmented mesh mapping
and level-specific resource/geometry references. This is source/archive evidence;
it changes no runtime behaviour and adds no campaign visual acceptance claim.

## Historical extra billboard implementation — removed 2026-11-07

The following 2026-11-03 records describe the removed feature, not current controls.
The game now uses original billboard images only.

### Original implementation — 2026-11-03

The native GPU renderer now alternates matching sumo panels between their
original animation and the supplied raccoon on complete physical rotations.
Selection changes only while all eight strips show the emblem face. Original archives, settings and saves are preserved. See the
[implementation and validation limits](RACCOON-BILLBOARD.md). The palette-matching and image-orientation correction is visually verified on
Mission 4's billboard to the right of the closed gate. Restart to use the new
build. Other missions and user visual acceptance remain unverified; the
software-reference renderer remains original.

The extra raccoon billboard now has a persistent `[Billboards] Racc=0|1`
setting, defaulting to `1`. Set it to `0` to retain the original pictures and
restart the game. See [the billboard guide](RACCOON-BILLBOARD.md).


The user-video defect from the former six-second schedule is corrected by
observing the original eight strip angles and changing pictures only when the
sumo face is hidden. The base texture used by Mission 4 is included. All 112
CTests pass; private Mission 4 captures verify alternating complete appearances
and time-stop/resume. See [the billboard guide](RACCOON-BILLBOARD.md) and
[rotation evidence (reference)](HISTORICAL-REFERENCES.md#ref-c602b4a0f66f) for runtime scope.
