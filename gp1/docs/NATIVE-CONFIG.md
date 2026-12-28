# G-Police: Recommissioned directory settings

**26 December 2026.** Use the [current player settings](../README.md) for Furthest, the four Effects levels and optional subtitles. Follow the [updated contributor steps](../BUILDING.md) for the generated tables. [Offline capture](DEMO-TOOLS.md) uses a separate replay table. Ordinary playback requires no capture variables.

**13 December 2026 · Effects:** `[Graphics] Effects = original|low|medium` chooses how weapon fire is
drawn. `low` draws it as animated 3D shapes with sparks, embers and a missile trail, on every renderer;
`medium` adds glare and cast light and needs the full renderer. The default is `medium`; the Legacy
template, which is the Original preset, has `original`. On the legacy renderer (`Renderer = legacy`, an
`OpenGLVersion` below 3.0, or the automatic fallback) a saved `medium` is kept in the file, runs as
`low`, and the game logs `[effects] Effects = medium needs the full renderer; the legacy renderer runs
low`. A settings file without the key reads the earlier `WeaponEffects` key if it has one (`original`
stays `original`, `remastered` becomes `medium`); otherwise it reads as `original` if it names
`Preset = original` and as `medium` if not; in both cases `medium` becomes `low` on the legacy
renderer. The file is not rewritten until Graphics Setup is next saved, and `WeaponEffects` is never
written again: the startup report lists it as `retired`. The choice applies at once from Graphics
Setup. Two environment variables exist for diagnosis only and write no setting:
`GP_WEAPON_FX_TRACE=1|2|3` and `GP_WEAPON_FX_DETAIL=0|1|2`. Since the work on MIS-HYP, MIS-FIRE and
MIS-STAR of 13 December 2026 (installed on 14 December 2026) the trace also takes `4`, which names the shapes
the effect catalogue does not hold. That work adds no setting and no key.
The work on missiles in flight of 15 December 2026 (trail, travelling light, lens flare)
adds none either; the trace's total gained `missiles=` and
`flares=` and is printed every 250 effects at level 2 and above.
[Effects](WEAPON-EFFECTS.md#setting) · [Diagnostics](WEAPON-EFFECTS.md#diagnostics)

**13 December 2026 · Weapon Effects** *(the key's first name, written by the players installed at
14:08; replaced the same day by `Effects`, above, and still read)***:** `[Graphics] WeaponEffects = original|remastered` chooses how
weapon fire is drawn. The default is `remastered`; the Legacy template, which is the Original preset,
has `original`. A settings file written before the key existed reads as `original` if it names
`Preset = original` and as `remastered` otherwise, and is not rewritten until Graphics Setup is next
saved. The choice applies at once from Graphics Setup. Two environment variables exist for diagnosis
only and write no setting: `GP_WEAPON_FX_TRACE=1|2|3` and `GP_WEAPON_FX_DETAIL=0|1|2`.
[Weapon effects](WEAPON-EFFECTS.md#setting) · [Diagnostics](WEAPON-EFFECTS.md#diagnostics)

**9 December 2026 · benchmark only:** `GP_BENCH_STEP_MS` (unset by default; a whole number of
milliseconds from 1 to 100) gives the game a fixed clock for repeatable benchmark flights. It has
no INI key, writes no setting and is experimental; leave it unset for play. The route commands
`until-no-world` and `until-world` wait for the mission start. [Benchmark settings (reference)](HISTORICAL-REFERENCES.md#ref-7be603d867d6)
· [Fixed clock](BENCH-DETERMINISM-20261209.md#fixed-clock)
With a fixed game clock, `GP_BENCH_PACE_MS` targets a nominal presentation
interval of 1–1,000 whole milliseconds. It defaults to off and has no INI
key. A late wake can shorten the next interval. Use it only for
[benchmark state comparisons](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing).

The [Control Setup guide](CONTROL-SETUP.md) describes the active binding sections, existing CFG import, atomic saves and current defaults. The earlier shortcut assignments in this document are historical.

The [controller guide](NATIVE-CONTROLLER.md) describes `[Controller]` profile selection, signed pitch, sensitivity and device mappings. The the Mint host INI uses `Profile=modern`. Its other settings were preserved when changing the pad profile.

Weapon cycling uses `MouseBindings.WeaponSelectUp=9` (wheel up) and
`WeaponSelectDown=10` (wheel down). Mouse Setup Restore Defaults now restores
these native defaults on OK; zero explicitly disables a binding. See
[Mouse Setup behavior](MOUSE-MENU.md).

FOV uses a 4:3 horizontal baseline, defaults to 80°, and accepts 70–90°. Older
91–100° INI values are clamped to 90° on load; they are written back only on an
explicit save. Other out-of-range inputs still fail validation. Graphics Setup
supports click-and-drag numeric sliders; see [the current guide](GRAPHICS-MENU.md).

## Current graphics schema — 7 November 2026

Use [Graphics Setup](GRAPHICS-MENU.md) and `ConfigVersion=2` for current graphics
settings. The installed profile and starting template are Medium, with Desktop
resolution, 80° FOV, SMAA and Trilinear filtering. The semantic controls derive
old renderer fields; avoid editing old sampler/AA aliases in schema 2. HUD,
menu presentation apply in-game without restarting. Gamma, traffic and
animated-texture selection apply on the next mission load. The six agreed personal
preferences and Display FPS remain independent of presets. The modern flight shutter
reads `[Graphics] BlurMode = off|remastered` and defaults to Off. *(13 December 2026: it defaults to
Remastered, on the user's instruction that implemented features be on by default
where the system supports them. Below OpenGL 3.0 and on the legacy renderer the
row is greyed out and the game draws Off; the legacy profile template keeps `off`.
A settings file that already names `BlurMode` keeps its value.)* *(11 December 2026:
`[Graphics] BlurIntensity = 10..100`, default 100, sets the length of Remastered's
trails. Blur Mode and Blur Intensity are independent of presets too.)*
[Flight blur configuration (reference)](HISTORICAL-REFERENCES.md#ref-dcbc540f5793). Display FPS uses
`Overlay.ShowFPS`, appears only during gameplay, and keeps a fixed 24-pixel
cell height. V-Sync is `VSyncMode=off|on`. Racc and its INI section are removed. Schema-1 descriptions below remain
compatibility/reference information; their former live graphics values are
superseded by this update.


The renamed port retains `GPoliceNative.ini`, `gpolice-native` and the existing
save directory. The rename changes the INI header comment only; saved values
are preserved. See [project naming](PROJECT-NAME.md).

## Distance update — 2026-11-07

[Player-centred draw distance](PLAYER-DISTANCE-20261107.md) uses the existing
draw-distance settings without a new INI key. Haze off removes atmospheric
colour while retaining the radial fade to black.

## Historical graphics audit before the expanded menu — 2026-11-07

The saved `GFX1_AnimTextures=V_HIGH` choice now takes effect as **Extreme** after
restart. A corrected capability report permits all original tiers. Original
`GFX1_GammaCorrect` changes also retain selective bloom through exact palette
variant identities. No saved user settings were changed. See
[effective graphics options](GRAPHICS-OPTIONS.md) for the current profile,
validation, native/legacy precedence and remaining limits. In particular,
`TextureFilterMode=nearest` uses the base-level nearest sampler even when
`MipmappedFiltering=true`; mipmapped sampling applies to bilinear/crisp modes.
At that earlier audit the output was 3200×2000, 2× MSAA and 4× AF. The new
menu and Medium profile supersede those settings and old unavailable labels.


## Audio rate in the original Sound Setup menu

The effects/speech maximum and default is **22,050 Hz**, stored as
`FX_SampleRate = 22,050Khz` in `GPOLICE.CFG`, independently of the native INI.
Sound Setup also offers 11,025 Hz; accept OK and restart to apply reliably.
Music remains 44,100 Hz stereo. The extra 44,100 Hz effects option was removed
on 2026-11-04. See [audio settings](AUDIO-SETTINGS.md).


`build/GPoliceNative.ini` is the live native settings file beside
`gpolice-native`. The tracked starting template is
`config/GPoliceNative.ini`. The desktop launcher installs the template only if
that live file is absent. Builds and subsequent launches never overwrite edits.
Restart the game to apply manually edited values. The in-game Mouse screen applies accepted controls immediately. The old installation is not modified.

The ELF itself reads the file, including when started without the Python
launcher. An explicit fourth argument, or `GP_NATIVE_CONFIG`, selects a different
INI. `gpolice-native --check-config PATH` validates it without starting SDL,
opening assets or touching saves. Invalid values, duplicate keys, misspelled
options and unsupported versions produce a line-numbered error. A failed read
cannot partially apply settings. An executable with no adjacent INI creates a Medium schema-2 configuration.
An explicitly requested missing INI remains an error.

The template was recreated from the actual current mod INI, SHA-256
`cb18d7b464f06949904d3db8511dbd9c0cdc4831d265d0253d7f71e1ddd0bbd5`,
with the source preserved in the restoration inventory. The imported starting settings included
3200×2000 fullscreen, atmosphere scale 1, full detail, MSAA 2× and crisp
anisotropic 2× filtering. Subsequent user changes supersede those historical
values. The tracked template selects Medium. The [restored Mint live profile](MINT-XFCE-20261107.md) selects Custom with SMAA, bilinear-sharp filtering, Low shadows and V-Sync Off. Startup logs mark active and retired
options. Active renderer-dependent settings apply when OpenGL is selected.

## Removed billboard replacement

Racc has been removed from the game, menu and INI. Original billboards retain
their source artwork and animation. Remove the obsolete `[Billboards]` section
when importing a historical profile; it is no longer a recognised section.

## Template, parser fallback and live user choices

These are different sources of configuration. The tracked template is copied
only when the live file is missing. The parser supplies fallback values for
absent options; it does not overwrite an existing user file. The historical values below were checked on 2026-11-03, including the requested
70% shadow opacity and hard edges:

| Setting | Parser fallback | Starting template | Checked live file |
| --- | --- | --- | --- |
| `Shadows.Setting` | `1` (legacy Enabled migrates on read) | `5` | `5` |
| `Shadows.DrawDistancePercent` | `100` | `100` | `100` |
| `Shadows.OpacityPercent` | `70` | `70` | `70` |
| `Shadows.SoftnessPixels` | `0` | absent since 10 December 2026 (was `0`) | `0` |
| `Shadows.EnableAbandonedSoftShadows` | `false` | absent (hidden) | absent |
| `Graphics.TextureFilterMode` | `crisp-anisotropic` | `nearest` | `nearest` |
| `Graphics.Anisotropy` | `2` | `4` | `4` |
| `Graphics.MSAASamples` | `2` | `2` | `2` |
| `CRT.Enabled` | `true` | `true` | `true` (2026-11-03 CRT activation) |

The schema is [src/config_schema.inc](../src/config_schema.inc); the starting
file is [config/GPoliceNative.ini](../config/GPoliceNative.ini). Recheck the
user's live INI before changing settings. This table records the audit snapshot,
not permission to restore its values over later edits.

## Monitor/CRT and gameplay FPS

`[CRT] Enabled=true` activates the complete monitor presentation: height-scaled
room, curved glass, 480-line treatment, neutral reflections, content-dependent
glow and menu/movie camera transitions. Schema 2 derives this switch from
`Frontend.Style`: Original and HD 4:3 disable CRT; Recommissioned enables it.
The menu switches styles without a restart. FPS is independent and appears
only during gameplay, with fixed physical text size; menus, pause, movies and
loading do not show it. CRT is SDR and applies only to native OpenGL.
When enabled it selects height-fitted 4:3 movies; with it disabled,
`[Movies] ScaleToHeight` retains its previous meaning. See
[the feature guide](CRT-PRESENTATION.md) for transitions, input and limitations.

## Smoke developer comparison switch

`GP_RENDER_SMOKE=1` opts into the experimental single-sample diffuse-smoke layer
before the process opens its GL context. Omission, `0` or other values retain
the existing ordered renderer. There is no new INI setting. The feature failed
its measured frame-time gate on this Intel GPU and remains disabled by default;
the normal executable was preserved. See the [smoke guide](SMOKE-PASS-20261102.md)
for all-AA behaviour, diagnostics and limitations.

## Current implementation boundary

The native parser directly controls the SDL window size, desktop fullscreen,
VSync, presentation sampling/black borders, startup Play selection, relative
mouse sensitivity/inversion/buttons/wheel and optional hidden-cursor capture, Q/E strafe, F2 free camera, F3 HUD/crosshair visibility, keypad FOV, native baseline FOV scaling, demo-bar starting visibility and ten-second memory logging. T time-stop is a session control with no INI option. These settings
are implemented in native C, not a launcher-generated compatibility wrapper.
Mouse binding values retain the old meaning: 0 keyboard-only, 1–8 buttons,
9 wheel up, 10 wheel down. A duplicate physical input is assigned to its first
action and later duplicates are logged and suppressed.

`Renderer=opengl` is the Stage3 source/template default and selects the direct
native backend through the ordinary INI path. Existing INI files are preserved;
the user's live choice was migrated to `opengl` after final checks on 2026-11-02.
All other choices and saves were preserved at that activation. The later
2026-11-02 request explicitly enables enhanced shadows in the live profile and
starting template; the parser fallback retains the vanilla projection when no configuration exists. The previous binary/INI are in `local/stage3/pre-native-activation/`;
see STAGE3-ACCEPTANCE.md. Full campaign testing is reserved for the user.
`Renderer=reference` retains the original software renderer for comparisons and
recovery; its window size is independent of original640×480 world resolution.
`GP_NATIVE_RENDER_DIAGNOSTIC=1` still forces the native backend for controlled
comparisons when the INI says `reference`.

`OutputWidth` and `OutputHeight` select SDL window size in both modes.
`GameWidth` and `GameHeight` select native engine logical gameplay resolution
in OpenGL mode, up to 8192×8192; the reference renderer keeps its original
resolution. `AspectRatio` centers the OpenGL gameplay viewport within output,
with black bars when needed; `auto` fills the drawable. Explicit 4:3, 16:10 or
16:9 must match `GameWidth:GameHeight` so gameplay is not stretched. Frontend
menus and movies stay centered 4:3. The saved 3200×2000, 16:10 choice fills
its output exactly.

OpenGL renders to RGB8/depth24 targets for the selected 32-bit colour path.
`ColourDepth=16` is a retained legacy alternative without native 16-bit output;
with `Renderer=opengl` it produces an actionable config error.
The OEM hardware description and CPU lock path were RGB565; the prior mod's
32-bit enhancement promoted only eligible high-resolution hardware rendering
to X8R8G8B8 while leaving original texture and movie formats alone. Native
OpenGL renders source-derived geometry directly into RGB8, with no legacy
backbuffer conversion. See the preserved `COLOUR-DEPTH-C038.md` provenance.

Gameplay AA supports `ModernAA=off|msaa|smaa`; menus remain single-sampled. `MSAASamples=2|4`
applies only to `msaa`, and exact allocation is checked. `TextureFilterMode`,
`MipmappedFiltering` and `Anisotropy` control native texture sampling. The old
`TextureFiltering` is retained only to read the old INI; it is retired in favour
of `TextureFilterMode` and the config report labels it `retired`.
`ScalingFilter` controls reference presentation; OpenGL draws at its drawable
resolution and does not use that software scaling filter.

For schema 2, choose `AntiAliasing=off` and `TextureFilteringMode=nearest`
to disable AA and world filtering. Use the six filtering choices in the menu;
old `ModernAA`, `Anisotropy` and sampler aliases are derived, not independent
controls. UI resources that explicitly require nearest sampling retain it.
Manual INI edits are read on the next launch; the menu applies changes in-process.

Graphics Setup exposes Haze and Lensflare, including
world-anchored atmosphere using each active dome's original colour. Its elevated
layer uses dome height, while the distant fade follows the active draw-distance
range, including the earlier fully-black boundary in Camera atmosphere mode.
Spanning polygons remain until their near portions pass that range; no new
setting or reduced AA is used. Both options use the original CFG settings;
accept changes with OK. See [Haze and Lensflare](HAZE-LENSFLARE.md). Filtering
and Anti-Aliasing remain Unavailable in that menu and use the native INI
settings above. Their menu labels do not report the native INI values.

Native movies, supplied frontend art, FPS overlay, map/vector text and stroke
settings are wired in OpenGL mode. `[Resources] Enabled=true` optionally loads
`GPoliceOverrides.bin` beside the INI. Missing or invalid packs leave original
assets in use. `[Shadows] Setting=0..5` selects off, vanilla player projection,
player stencil, player/allies/enemies without debris, all vehicles without debris,
or all vehicles with debris, respectively. The template uses 5; the current user
profile checked on 7 November uses 4.
`DrawDistancePercent=0..100` in that same section limits shadows to that percentage
of the selected overall range, default 100. Below 100, the final 15% fades smoothly;
zero hides them. These keys are separate from the Camera section's overall draw
range. See [SHADOWS.md](SHADOWS.md#ini-coverage-and-distance) for the mode table,
source-backed classification and fade behavior. `OpacityPercent=0..100` controls all shadow modes and defaults to 70
(the same 179/255 enhanced coverage as before) and `SoftnessPixels=0` keeps hard edges. Positive widths remain debug
experiments *(retired 10 December 2026: they apply only with the hidden `EnableAbandonedSoftShadows=true`;
[retired soft shadows](SHADOWS.md#retired-soft-shadows))*. An old Enabled=true/false maps to Setting=5/1 only when Setting is
absent; an explicit Setting always wins. With neither key, parser fallback 1
preserves the original projection. Renderer
selection does not change keyboard, mouse or controller settings.

**F4** is the session-only vehicle-shadow debug toggle in focused, unpaused
flight/free camera. Off hides the enhanced shadow and the original flat fallback;
press again to restore the selected mode. Setting 1 toggles vanilla; from Setting 0, the first press enables mode 5 temporarily. It writes no settings and restart uses the INI again.
Projection stays straight down; see [SHADOWS.md](SHADOWS.md).

The prior controls profile is still imported once into the private save overlay.
Later original in-game keyboard edits are preserved. `ApplyKeyboard=false` is the
user's saved policy. With `ApplyKeyboard=true`, the native loader resolves all fourteen INI bindings against the original token table and applies them once after the original CFG read. Invalid or conflicting mappings fail before changing any binding. The original Mouse setup screen now saves native INI changes through a comment-preserving writer, with Cancel/Defaults, keyboard preservation and external-edit conflict checks; see MOUSE-MENU.md.
The original `GPOLICE.CFG` continues to hold in-game audio, original graphics
profiles and keyboard bindings, and `gpolice.sav` holds campaign progression.
The INI does not overwrite either file. A separate one-time installation migration, `scripts/import_mod_settings.py`, upgrades unchanged Stage 2 defaults using the recovered selected Hardware1 preferences. It backs up the previous CFG, records source profiles/hashes and decisions, and leaves later native edits intact. The software reference retains its render resolution; the requested 3200×2000 is used by the direct OpenGL backend. Camera speed is bounded to the preserved 1000–240000 range. Hardware device profiles 1 and 2 remain separate original profiles; native renderer selection does not overwrite either.

HorPlus and FOVScalePercent adjust the original camera at setup using its actual render viewport. A 640×480 reference output retains its 4:3 projection at 100%; making the window wider alone does not make the game widescreen. See NATIVE-PROJECTION.md.

The native world module consumes full-detail and atmosphere/percent/unlimited/original selections. Extended range retains the original `V_FAR` prerequisite; lower native ViewDepth menu choices intentionally use the original range. See NATIVE-WORLD-OPTIONS.md.

The launcher records the native INI path and hash alongside each run's binary
identity and crash logs. `--setup` explicitly exposes the original startup dialog;
`--skip-startup` selects its real Play control. The INI normally requests direct
startup. Fullscreen uses the desktop's existing mode; it does not change desktop
resolution, scaling or an OBS capture source.

## Retired directory dependencies

There is no native equivalent to copying `GPMOD.dll`, a DirectDraw replacement,
d7vk/DXVK DLLs, Wine-prefix registry files, virtual desktop settings or the old
wrapper's composition toggles. Their platform work belongs to the native window,
renderer and input modules. The native runtime reads original game resources and
recordings directly. Restored artwork remains original supplied material, with
provenance in `RESTORATION-PORT-MATRIX.md`; it is not replaced with newly invented
artwork. Resource overrides are disabled in the saved profile.

## Validation

`native-configuration` checks recovered values, non-default manual overrides,
UTF-8 BOM/comments, boolean case normalization, range/overflow handling, duplicate
and unknown keys, mandatory schema version, transactional failure, OpenGL colour
depth, aspect consistency and crisp-mipmap requirements. `native-aspect-viewport`
checks centered 4:3, 16:10, 16:9 and auto gameplay, with fixed 4:3 frontend. The
hidden real-GPU `native-aspect-pixels` test confirms black 16:9 gameplay bars
and a full 4:3 menu image in the same output window; its result is retained in
`local/stage3/aspect-pixels-host.txt`. The
existing controls suite continues to verify real movement, wheel throttling,
focus/pause suppression and unbound-key persistence. Gameplay validation must
still accompany new option consumers; parser tests are not visual acceptance.

## Windows notes

The parser and option schema use ordinary C file I/O and have no Wine or PE
loader dependency. POSIX `strcasecmp`/`strncasecmp` and executable-path discovery
need portable equivalents for a future Windows host build. SDL owns window and
input coordinates; native renderer viewport mapping distinguishes window points
from drawable pixels. No Windows binaries or installers are being built now.

Eligible offscreen vehicles also cast within the configured percentage of the selected world draw distance.
`[Shadows] DrawDistancePercent` controls this separately, with a fade when reduced. Owner-aware receivers
include other vehicle hulls; first-hit clipping is limited to collected opaque
surfaces. F4 controls the player and additional-vehicle passes together. See the
[current implementation guide](SHADOWS.md) for these limits and CPU/GPU ownership.

## Shadow backend diagnostics — 2026-11-02

The default native shadow implementation is GPU stencil coverage. The current
`[Shadows] Setting`, `DrawDistancePercent` and `OpacityPercent` keys control coverage,
range and darkness. F4 is temporary and projection remains vertical. Legacy
Enabled is accepted with the migration rules above. Legacy Opacity=0..255 also
remains readable when OpacityPercent is absent, rounded to the nearest whole
percentage; OpacityPercent takes precedence when both exist.
For a diagnostic launch, `GP_SHADOW_BACKEND=cpu` selects the retained CPU path;
`stencil` explicitly selects the normal path. Other values fail configuration.
This environment choice is not persisted. See [SHADOWS.md](SHADOWS.md) for the
complete implementation, receiver limits and recovery route.

**Retired 10 December 2026.** Soft shadows were abandoned, because hard shadows suit
G-Police's look and its technical limits better. `SoftnessPixels` and the new hidden
boolean `EnableAbandonedSoftShadows` (default `false`) are both schema keys with
status 2, so the configuration report labels them `retired`. Neither is in the
templates. `gp_config_shadow_softness` passes `SoftnessPixels` to the renderer only
when the flag is `true`, and passes 0 otherwise. To try the abandoned feather, add
`EnableAbandonedSoftShadows = true` and `SoftnessPixels = 6` to `[Shadows]`. Players
built before this change reject the flag as an unknown option. [Retired soft
shadows](SHADOWS.md#retired-soft-shadows) explains the reasoning and the messages.
The rest of this passage describes the feather itself, which is unchanged.

Since 2026-11-03 GPU shadows have an adjustable inward feather. The current file,
template and parser fallback use `OpacityPercent = 70`, converted internally to 179/255
on the 0–255 scale. This shared setting governs both hard and soft interiors,
including the CPU comparison path. `[Shadows] SoftnessPixels` accepts any whole
number from 0 to 512: 0 means hard edges; 12, 24 and 48 are examples, not an
exclusive preset list. The parser, template and checked live INI use 0. Positive values are retained
for experimental/debug softening only; custom values such as 17 or 37 are valid.
Fractions, negative numbers and values above 512 are rejected. Restart after
editing; there is no live reload or menu control. The width is a physical-pixel
radius per axis, not a texture resolution, and only affects the GPU backend.

`GP_SHADOW_FEATHER=0` forces hard GPU edges; unset or `1` respects the INI width
(including zero), and other values fail initialization. This is read once per GL
context, does not affect the CPU reference path, and writes no setting.
*(8 December 2026)* `GP_SHADOW_BATCH=0` draws each GPU shadow caster in its own
group, for comparison with the normal grouping; pictures are identical. Unset or
`1` is normal; other values fail initialization. [Batched shadows](SHADOW-BATCHING-20261208.md#settings-and-diagnostics) Both
stencil and mask use the full drawable resolution. Large widths can soften an
entire small shadow, making its centre lighter while global opacity stays 70% (internal alpha 179).
See [custom-width implementation and checks](SHADOW-WIDTHS-20261103.md).

## Restored developer screens — updated 2026-11-03

B opens the ammunition editor while paused with a player present. L opens
campaign-level selection at the main menu. These shortcuts are scoped to their
menus, so they do not require new flight-key reservations.
`[Debug] LevelSelection = true` (also the parser fallback) enables the L chooser.
Setting it false hides access without reverting selected campaign progress or
changing saves. B/L replace the earlier F5/F6 shortcuts; the checked preset and saved
keyboard controls leave B and L unassigned. Arrows navigate/edit, Enter
applies/selects, and Escape cancels. See
[the full controls and implementation guide](DEBUG-TOOLS.md) for bounds,
negative-value handling, campaign progression and the original New Mission path.

T time-stop is a temporary keyboard toggle with no INI setting; it leaves the
camera, enabled FOV presets and HUD/crosshair toggle usable. See
[Camera tools](CAMERA-TOOLS.md#time-stop) for operation and
[demo playback](DEMO-TOOLS.md) for its spectator behavior.

## Demo recording and playback controls

`[Demo] ShowControls = true` sets the initial visibility of the native playback
bar. Both the parser fallback and tracked template default to true, so an
existing INI need not be rewritten to enable it. Set false and restart to begin
with the bar hidden. H toggles visibility for the current session and the bar's
close button hides it; neither rewrites the INI. Transport keys remain usable
while the bar is hidden. K plays/pauses, Left/Right seek five seconds and Home/End
seek the endpoints. Hold Left Alt to operate the bar with the mouse, including
dragging its timeline or using the wheel to seek. The existing relative input
sample supplies this pointer; it does not change the capture setting.

R starts or stops recording during flight, with no pause or mission restart and
no fixed time limit. Closing, restarting or switching the mission finalizes the
recording. R also works from the ordinary pause screen. P opens the recordings
browser in pause or at the main menu; playback currently starts from the matching
loaded mission. The optional keyboard override reserves R because it now acts
during flight. See [keyboard conflicts](KEYBOARD-CONFIG.md) and the
[demo guide](DEMO-TOOLS.md) for playback requirements, storage and validation.

## Cockpit completion diagnostic — 2026-11-03

Marked cockpit completion is enabled by default in the native executable and
has no INI setting or new key. A developer launch with `GP_COCKPIT_EXTENSION=0`
disables its ten fill faces and restores the original view-dependent piece
selection and lower glass. Unset or `1` enables the corrected opaque interior
in flight and pause. The [cockpit guide](COCKPIT-COMPLETION.md) describes scope,
validation and executable recovery. User configuration files are unchanged.

## Civilian ship collisions

`[Gameplay] CivilianShipCollisions = true` enables normal player collisions
with ambient civilian vehicles. Set `false` and restart to restore original
behaviour. The missing-key default is true. See [ship collision behaviour,
health rules and validation limits](SHIP-COLLISIONS.md).

## Attract diagnostic log — 8 December 2026

`[Diagnostics] AttractLog = false` is the default in the parser fallback, the
tracked template and the legacy template. Every fresh install writes the key,
set to `false`, with a one-line comment. The launcher, the Debian package's
setup and the T43 USB launcher copy the template. A direct launch with no INI
writes the line itself (`gp_graphics_first_run` in `src/graphics_settings.c`).
An existing INI is not changed: without the key it is off, and you add the line
to turn it on. Set `true` and restart to write one
text log for each menu-idle attract demo, and for any other replay. The parser
accepts `true`, `false`, `1` or `0` in any letter case. Any other value stops
the launch with exit status 64 and `[config] … invalid value for [Diagnostics]
AttractLog` in `run.log`. No menu row controls the key. Settings saved from the
menus keep its value. When the game is launched from the Applications entry or
`scripts/play_native.py`, each log goes in that launch's
`local/play-runs/<time>-…/` directory beside `run.log`. A direct launch writes
to `attract-logs` beside the INI in use, and `GP_ATTRACT_LOG_DIR` overrides both.
Each demo writes 1–3 MB at a fast GPU's frame rate, and less at lower rates. Set the key back to `false` once the logs have
been collected. See [the log's contents and use (reference)](HISTORICAL-REFERENCES.md#ref-da981d3e2ca0).

<a id="trace-switches"></a>
## Diagnostic trace switches — 18 December 2026

Four environment variables make the native player write extra diagnostics: `GP_CONTROLS_LOG`, `GP_HUD_LAYOUT_TRACE`, `GP_MENU_FONT_TRACE` and `GP_RESOURCE_TRACE`. None of them changes what the game does, draws or saves. Each only adds text to a file or to the game's error output. They have no INI key and no menu row, and they are for a developer following one subsystem.

The switches were already in the source and nothing documented them. The 18 December 2026 tidy audit found them (finding G1S-07, [record](DEVELOPMENT.md#trace-switches-20261218)). They were kept and documented, not removed, because they are the only tracing these four subsystems have. This section was written from the source. No flight was run for it, so the line formats below are those of the `fprintf` calls and were not compared with captured output.

**Turning them on and off.** The two kinds of switch behave differently.

- `GP_CONTROLS_LOG` takes a file path and needs a non-empty value.
- The other three are on whenever the variable exists in the game's environment, whatever its value. `GP_RESOURCE_TRACE=1`, `GP_RESOURCE_TRACE=0` and an empty value all turn the trace on. To turn one off, remove the variable (`unset GP_RESOURCE_TRACE`, or start the game with `env -u GP_RESOURCE_TRACE`). This differs from switches such as `GP_COCKPIT_EXTENSION`, where `0` means off.

**Where the output goes.** `scripts/play_native.py`, and so the Applications entry, passes these variables to the game and writes the game's error output to `run.log` in that launch's `local/play-runs/<time>-…/` directory. A direct launch of the player prints it on the terminal. `scripts/bench_shadows.py` removes every `GP_` variable of the calling shell, so pass a switch to a benchmark flight with `--env` ([how](TESTING.md#developer-switches-in-benchmark-flights--9-december-2026)).

For example, on a prepared checkout:

```bash
GP_RESOURCE_TRACE=1 GP_MENU_FONT_TRACE=1 python3 scripts/play_native.py
grep -E '\[resource-trace\]|OEM acquire failed|\[menu-font-match\]' local/play-runs/<time>-…/run.log
```

### `GP_CONTROLS_LOG=/absolute/file`: camera and input samples

`gp_controls_init` in `src/controls.c` reads this variable once, at startup, and opens the file for appending, so earlier lines are kept. If the file cannot be opened, no log is written and nothing reports it.

**It only works with an imported controls profile.** The function reads the variable after it has loaded `.native-controls.ini` from the native save folder, the profile that `scripts/import_mod_controls.py` writes ([mod controls](MOD-CONTROLS.md)). When the save folder has no such file, the function returns before it reaches the variable and the switch does nothing. An installation that takes its mouse settings only from the INI therefore gets no controls log.

`gp_controls_apply` writes two kinds of line and flushes the file after each:

- `camera t=… active=… hud=… speed=… fov=… position=x,y,z heading=… pitch=…` is written each time the [camera tools](CAMERA-TOOLS.md) take the input of a control sample. `t` is the game's clock in milliseconds. `heading` and `pitch` are the original game's 16-bit view angles.
- `input t=… active=… skip=… valid=… raw=dx,dy buttons=… wheel=… mask=… step=yaw,pitch heading=… pitch=…` is written for a control sample that has mouse motion, a wheel step, a pressed mouse button or any of the low fourteen control bits set. It is also written for every sample while the adapter's `active` flag is 0. `raw` is the mouse movement of that sample, `mask` the control bits in hexadecimal, and `step` the yaw and pitch change applied.

The file grows with every such sample. Remove the variable when the log has been collected.

### `GP_HUD_LAYOUT_TRACE`: where each HUD group was placed

`hud_layout_finish` in `src/render/hud_layout.inc` checks this variable each time a HUD group finishes its layout. If the group drew anything, it prints one line:

`[hud-layout] group=N bounds=x0,y0,x1,y1 scale=… shift=dx,dy digits=scale,dx,dy packets=N`

- `group` is the group's number in `gp_hud_layout_group` (`src/render/native_render.h`): 1 radar, 2 heading, 3 shield, 4 altitude, 5 weapons.
- `bounds` is the box around everything the group drew, before the layout moves it.
- `scale` and `shift` are what the layout applies to the group.
- `digits` is the separate scale and shift of the shield group's number.
- `packets` is the number of draw calls captured for the group.

A line is printed for every group on every layout, so the output is large. Use it for a short run.

### `GP_MENU_FONT_TRACE`: which small textures got a replacement menu face

`gp_engine_texture_register` in `src/render/engine_texture.c` checks this variable after it has decoded a texture of 64 × 64 pixels or smaller, and prints:

`[menu-font-match] handle=N dims=WxH replacement=0|1`

`replacement=1` means the decoded image matched one of the replacement menu font faces (`menu_font_match`), and `0` that it did not. A texture that is already current in the cache is not decoded again and prints nothing, so a line appears when a texture is first registered or has changed.

### `GP_RESOURCE_TRACE`: texture registrations, resets and mode changes

This switch prints from four places. Three use the prefix `[resource-trace]` and the fourth uses `[native-render]`, so search for both.

- `[resource-trace] registered handle=… index=…`: after each successful texture registration (`gp_native_session_register_texture` in `src/render/native_session.c`). `index` is the registration owner's last index after the registration.
- `[resource-trace] reset count=… evict_images=…`: at each resource reset (`reset_resources` in the same file), with the registration owner's last index before the reset and whether images are evicted.
- `[resource-trace] mode event=… game=… pending=…`: at each display mode event (`gp_native_session_mode_event`). `event` is the address of the original call that asked for the mode: `00457e33` on mission entry and `0042848e` on return to the menu. `game` says whether game dimensions are selected, and `pending` whether a game image reset is waiting.
- `[native-render] OEM acquire failed: handle=… cell=… result=… loader_pin=…`: when the original game's loader does not return a resident block for a resource (`acquire` in `src/render/oem_resources.c`). The failure is recorded either way, as `OEM resource loader did not return a resident block`; the switch adds the handle and the loader's result.

**Limits.** No test covers these switches. Each `getenv` call is made where the line would be printed, so the three always-checked switches cost one environment lookup per layout, decode, registration, reset or mode event, whether they are set or not. That was already so before this section was written.

## Phosphor HUD

The marked 2026-11-05 radar, shield and corner-placement changes follow this
same switch; disabling it also restores the previous layout.

`[HUD] Remastered=true` selects the reconstructed artwork and marked layout.
`PhosphorIntensity=75` is the default, accepting integers 0–100. Zero retains the
remastered HUD without glow; 100 gives intense phosphors. Both are startup
settings. The retired boolean `Phosphor` supplies Remastered only when the new
key is absent; explicit Remastered wins. The shipped/ordinary INI use the new
keys and preserve unrelated values. See [strength, migration, validation and
recovery](HUD-PHOSPHOR.md#digit-weight-and-independent-intensity--2026-11-05).

## Selective bloom — 2026-11-05

`[Bloom] Enabled=true` and `Strength=35` default to selective world bloom with a weaker HUD/menu halo. Strength is an integer 0–100 (0 means no glow). G toggles bloom when the game window has focus, except while Graphics Setup owns input and restores this strength when enabled again. Enabled sets startup state; the toggle is session-only. Use the graphics intensity arrows (the track shows its value), or edit the INI for the next launch. The legacy parser fallback is 35; the Medium first-run file, current template and installed profile use 70. The older 100-strength audit is historical. F4 remains independent. The same control applies to reviewed effects, street/vehicle lights, billboards, windows, all four dome grids and selected HUD/menu graphics. G remains available to original text fields, where typing it also toggles bloom. HUD.PhosphorIntensity and CRT.Enabled retain their independent existing effects. See [implementation and evidence](SELECTIVE-BLOOM.md).
