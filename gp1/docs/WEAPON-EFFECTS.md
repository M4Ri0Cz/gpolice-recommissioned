# Remastered effects

The Windows `windows-weapon-fx` regression compiles the production effect
code and links zlib for fire card atlas decompression. See the
[integration handoff](WINDOWS-UPSTREAM-F9D396E.md#i12-qa-02--windows-weapon-fixture-link)
for the fixture and its results.

**26 December 2026.** The [effect catalogue](../scripts/catalog_weapon_fx.py) recognises the stock resources from the imported OEM disc. The [card atlas](../scripts/card_pictures.py) supplies original drawings for the replacement fire, embers and beacon. [Fire cards](../src/render/fire_cards.inc) and [ring bands](../src/render/ring_bands.inc) use the baked [effect assets](../src/render/weapon_fx_assets.h). Both games now support four levels. See the [current player settings](../README.md) before using the earlier measurements below.

**16 December 2026, later · LASER.** The first of the remaining rows by what a player sees of it. At Low and Medium a laser bolt is the bolt mesh in the bolt texture's own red-gold, with a soft red glow at its head, a short afterimage behind it (a hot gold line inside a soft red band, never joined into a beam) and a flare at the gun as it leaves. Its hit is a dome in the haze texture's own colours, the cannon's gold spike with a red pop of light, fourteen sparks, and a scar on the surface that heats from dull red to gold while the stream stays on it, drips once hot, and cools for 3.4 s after the last hit, 1.8 s longer than the engine's haze. At Medium bolt, hit and scar light what is around them. Original is unchanged; no setting, key, menu row or mesh was added ([what it is and how it works](#laser)). **State: built for both architectures and checked with tests and scripted flights ([validation](#validation-laser)), with [light by phase](#laser-targets), [frame-time figures](#performance-laser) and a [sixth comparison video](#video-laser); **installed in both players at 13:36 on 16 December 2026** at the user's request ([record (reference)](HISTORICAL-REFERENCES.md#ref-fa47c1f2a370)) and committed that day; nobody has played it yet.** Below, "the installed version" and "the installed player" in the LASER's checks mean the bombs' players of 09:22, which were the installed ones when the checks ran, and passages that say "not installed" were written before the install. Two figures are under their targets and were accepted by the designer, not yet judged by the user: in flight from behind 1.31 (Low) and 1.34 (Medium) against 1.5 to 2.0, and the hits at a distance 1.02 and 1.08 against 1.2 to 1.4. From ahead, passing the camera at Medium, the same code gives 1.64 or 1.85 from flight to flight. One pixel of one capture of the nine finished weapons is three steps from the installed player, where the controls reach two. A laser hitting a moving craft was never seen, so the design's rule for it is untested. A full i686 build prints 2 warnings (5 more with the CTest targets) in unchanged third-party and test files, so the bombs' "no warning" below held for their incremental builds only. While a stream is in the air it costs about 0.15 to 0.2 ms a frame more than the installed players on the development desktop. In this work's passages "the installed player" means the bombs' players of 09:22 on 16 December.

**16 December 2026 · What falls: BOMBLETS, BMB-1000 and BMB-500; FOAM.** The next four rows of the weapons editor. Three of them are things that fall, and at Low and Medium each now has a life from its release to its last ember. A bomblet carries a small burning fuse and bursts into a blue-grey dome with sparks, embers and a ripple along the ground, and leaves an amber glow and small flames on the street. A bomb is a round light in its glow's own colour that beats faster as it falls, with a thread and sparks behind it; its blast throws debris and leaves a scorch, embers that rain back and a star of small fires along the lines its fire ran. At Medium the falling light and the scorch light what is around them. Eight rules keep the view from the nose camera at the original's light and free of hard shapes. FOAM turned out to be a name without a weapon: no mission issues it and firing it stops the game, so there is nothing to draw ([FOAM](#foam)). Original is unchanged, and no setting, key, menu row, mesh or palette was added ([what it is and how it works](#bombs); [light by phase](#bomb-targets)). **State:** built for both architectures and checked with tests and scripted flights ([validation](#validation-bombs)); **installed in both players at 09:22 on 16 December 2026** at the user's request ([record (reference)](HISTORICAL-REFERENCES.md#ref-59bdb789f9a0)) and committed that day; nobody has played it yet. Below, "the installed version" and "the installed player" in this work's checks mean the players of 15 December 2026 (missiles in flight), which were the installed ones when the checks ran, and passages that say "not installed" were written before the install. The three were armed with the [weapons editor](DEBUG-TOOLS.md) in Mission 1 for every check.

**15 December 2026 · Missiles in flight.** Between its launch and its hit a missile is now more than a small flame. At Low and Medium every missile the module knows (the IR missile, the Rockets, MIS-HYP, MIS-FIRE and MIS-STAR) leaves a thread along its path that lingers for 2.6 s, sheds sparks, throws a back-blast as its engine lights and carries a wide halo around a flame that flickers; the bolts have an aura with a pulse and a hot head; the engine's lens flare discs are drawn smooth; and at Medium the flame drives the glare and lights the walls and ground it passes. Two faults of the earlier version close to the camera were repaired: a bolt passing the lens and a Starburst bursting close in front. Original is unchanged and no setting, key or menu row was added ([what it is and how it works](#flight)). **State:** built for both architectures and checked with tests and scripted flights ([validation](#validation-flight)), with [frame-time figures](#performance-flight) and a [fourth comparison video](#video-flight); **installed in both players at 18:42 on 15 December 2026** at the user's request ([record (reference)](HISTORICAL-REFERENCES.md#ref-0e8b98e85556)) and committed that day; nobody has played it yet. While missiles fire it costs about 0.4 ms of a 7.4 ms frame on the development desktop, about 0.1 ms more than the version it replaced. Below, "the installed version" and "the installed player" in this work's checks mean the players of the texture reservation repair of 14 December 2026, which were the installed ones when the checks ran, and passages that say "not installed" were written before the install.

**13 December 2026 · MIS-HYP, MIS-FIRE and MIS-STAR.** The hypervelocity, Firestreak and Starburst missiles join the Cannon, the Rockets and the IR missile at Low and Medium: a green bolt behind the hypervelocity missile, a violet trail and thrown glowing bits for the Firestreak, blue bolts and blue-grey bursts for the Starburst, each missile's engine flame in its own colour. Original is unchanged. Mission 1 does not carry these three, so they were armed with the [weapons editor](DEBUG-TOOLS.md) for every check. **State:** built for both architectures, checked with tests and scripted flights ([validation](#validation-missiles)) and **installed in both players at 09:08 on 14 December 2026** at the user's request ([record (reference)](HISTORICAL-REFERENCES.md#ref-5b0d5d71788b)); committed on 14 December 2026; nobody has played it yet. The players it replaced, those of 17:56 on 13 December, draw these three missiles' own shapes as the original does; below, "the installed version" and "the installed player" in this work's checks mean those 17:56 players, which were the installed ones when the checks ran. Everything this work added is marked with this date and these weapons' names below; the rest of the guide is as written for the 17:56 players.

**13 December 2026 · Effects: Original, Low and Medium.** The fire of the Cannon, the Rockets and the IR missile is drawn as animated 3D meshes in the original colours, with sparks, embers and a missile trail of the game's own making, and at Medium with a wide glare and light cast on the surroundings. Graphics Setup's row is now **Effects**, with **Original**, **Low** and **Medium**. **State:** built for both architectures, checked with tests and scripted flights ([validation](#validation)) and **installed in both players at 17:56 on 13 December 2026** at the user's request; committed on 14 December 2026; nobody has played it yet.

This guide explains what is replaced, how the game recognises and replaces it, what each level adds, how the meshes are made, what was measured from the original, and what was checked. The file keeps its first name; the setting grew from weapon fire to effects in general on the day it was made ([history](#history)).

## What the player sees

The first request (mimic, 13 December 2026) was to recreate the effects of weapon fire for all weapons used in Mission 1, with 3D animated assets as close as possible to the original style and colours, in higher fidelity, looking great with a minimal effect on the frame rate. The first version matched the original closely in size, colour and brightness. The user's verdict the same day: "they look good, but its a subtle enhancement", with a request to make the effects more impressive without losing the original look. Five measures were proposed and all five were asked for, together with the new setting: "options will be "original" "low" and "medium", high will come later. for now, low effects has everything the legacy renderer is capable of, medium has the rest."

The original draws each effect as one or a few textured polygons: a three-sided needle for a tracer, two crossed quads for an impact, and a square sprite that always faces the camera for every glow, flash and explosion frame. At today's resolutions those textures show their 32 to 64 texel size as blocks, and a sprite is cut along a straight line where it meets a wall.

With **Effects** at **Low** or **Medium**, each of those shapes is drawn as a mesh instead. The engine still decides when an effect appears, where, how large and for how long, so timing, sounds, damage and the simulation are exactly the original's. Only the picture changes.

| Level | What it draws | Where it works |
| --- | --- | --- |
| **Original** | The original effects, untouched. The module draws nothing and holds nothing back, and the pictures are those of the build before this work ([checked](#validation)). | Everywhere |
| **Low** | The meshes of the table below, with their [stronger shapes](#stronger); the [aftermath](#aftermath) of a hit (sparks, embers, a hot spot on the surface, an afterglow); and the [ribbon](#ribbon) that joins a missile's trail. Since 15 December 2026 also a [missile's flight](#flight): a trail that lingers, shed sparks, a back-blast, halos, and the lens flare discs drawn smooth. Everything is shaded on the CPU and drawn as plain additive triangles. | Every renderer, down to the legacy renderer at an OpenGL 1.4 ceiling |
| **Medium** | Low, and two things done by the graphics card: the hot heart of each effect drives the bloom into a wide [glare](#glare), and each effect [casts light](#cast-light) on the walls, ground and craft around it. Since 15 December 2026 a missile in flight does both: its flame and its bolt's head carry the glare, and it [lights what it passes](#travelling-light). | The full renderer (OpenGL 3.0 or later). Greyed out on the legacy renderer, where a saved Medium runs as Low ([setting](#setting)) |

**High** is planned and does not exist yet.

| Weapon | Moment | Original shape | Replacement mesh | What it looks like at Low and Medium |
| --- | --- | --- | --- | --- |
| Cannon | Shot in flight | `GpTracer` (eight colour variants, used by the player and by other craft) | `tracer` | A round needle with a white-hot head, a soft halo and a shimmer that travels along it |
| Cannon | Firing | `MuzzleFlash` | `muzzle` | Five flame tongues, a forward jet, a hot core, thin streaks thrown forward and a soft glare around the muzzle; one of six shapes per shot, turned at random |
| Cannon | Hit | `GpSpike1`, `GpSpike2` | `spike` | A spike along the surface normal, a starburst on the surface and a pop of light, then nine sparks that fly off, arc and fall, and a spot that glows on the surface for most of a second |
| Cannon | Hit | `GpHazemaa` | `impact_haze` | A soft orange dome of light on the surface |
| Rockets | Launch | `GpHazeexp` | `launch_puff` | A boiling orange cloud with a bright ignition at its heart, shrinking away |
| Rockets | Hit | `GpFlashx` | `flash` | A white ball with a cyan edge, a wider soft burst, thin rays in every direction, a four-armed star flare, and fourteen fast sparks |
| Rockets, vehicles | Explosion | `GpKlm1` to `GpKlm4` (28 frames each), `GpExp2` | `fireball` | A blast flash and star flare in the first moments, then a ball of yellow billows with orange creases and secondary pops that cools unevenly to dark red; twelve embers arc out of it and a faint glow hangs where it was |
| IR missile | Engine | `GpGlowmaa` under the missile model | `missile_flame` | A red-gold glow with a white-hot nozzle and a long flickering plume |
| IR missile | Trail | `GpGlowmaa` standing alone | `trail_glow` and the ribbon | The glows the missile leaves along its path, cooling into lumpy embers, joined by a soft red ribbon from the missile back |
| IR missile | Explosion | `GpFbmbx` (25 frames), `GpExp01` | `firecloud` | A blast flash and star flare, then a ragged orange burst with long pointed tongues, embers and an afterglow |
| IR missile | Shockwave | `GpShockx` (10 frames) | `shock` | A grey ring with a bright leading edge and a fainter inner ring that widens and fades. Seen from its own plane it is a thin faint line, as the original's flat ring is ([since the missiles' work](#shock-edge)) |
| Rockets | Engine (15 December 2026) | `GpGlowmhy` under the rocket model `GpMisHypr` | `missile_flame`, in pink | The missile flame in the pink of the rocket's own glow, with its halo, where the original's small pink sprite was drawn until then |
| MIS-HYP | Engine | `GpGlowmfs` under the missile model `GpMisHypr` | `missile_flame`, in green | The missile flame in the green of this missile's own glow, with a white-hot nozzle and a flickering plume |
| MIS-HYP | Wake | `GpNewLaserGreen` standing alone: twelve lengths launched behind each missile | `bolt` | A string of round green glows with a white-yellow heart, on a thin bright filament that shimmers, inside a soft sheath that swells over each glow. Each length shrinks away as it flies |
| MIS-FIRE | Engine | `GpGlowmst` under `GpMisIr` | `missile_flame`, in blue | The missile flame in blue-white |
| MIS-FIRE | Trail | `GpGlowwp` standing alone, large | `mote` (its round layer) and the ribbon | White-violet glows dropped along the path, lumpier as they shrink, joined by a soft violet ribbon from the missile back |
| MIS-FIRE | The larger explosion | `GpGlowwp` (small), `GpGlowwyo` and `GpPart2` standing alone; `GpHazeexp` at several times its launch size | `mote` (round layer or star) with a tail; `launch_puff` without its ignition | Small white-violet and amber glows and four-pointed stars thrown outward and falling, each with a short tail while it moves, around a large boiling cloud. The flash, firecloud and shock ring of the same explosion are the IR missile's |
| MIS-STAR | Engines | `GpGlowmst` under each of the eight `GpMisIr` submunitions | `missile_flame`, in blue | Eight small blue flames spreading from the craft |
| MIS-STAR | Bolt | `GpNewLaserBlue` as a part of the submunition | `bolt`, in blue | The same bolt in blue, at one size, with the shimmer running back and forth along it |
| MIS-STAR | Burst | `GpHazebom` | `impact_haze`, in blue-grey | A soft blue-grey dome at each submunition's hit |
| All three | Launch, hit, explosion | `GpHazeexp`, `GpFlashx`, `GpHazemaa`, `GpKlm1` to `GpKlm4` | As for the Rockets | The launch puff, flash, impact dome and fireballs of the rows above |
| Every missile | In flight (15 December 2026) | The engine flame of the rows above | The flame's `halo` and `corona`; the lingering trail, shed sparks and back-blast, which are built each frame | A wide soft halo around the flame, which flickers; a thin thread in the missile's colour that stays along its path for 2.6 s, cooling and widening; a spark shed every so often; eight sparks thrown back as the engine lights. At Medium the flame lights the walls and ground it passes ([flight](#flight)) |
| MIS-HYP, MIS-STAR | Bolt (15 December 2026) | `GpNewLaserGreen`, `GpNewLaserBlue` | The bolt's `aura` and `head` | A soft aura of nearly twice the bolt's width with a pulse running along it, and a hot head. A small blue flash and six sparks where a Starburst submunition lights its bolt |
| BOMBLETS | Falling (16 December 2026) | The body `GpBmbClstr`, which the engine still draws | The `mote`'s round layer, star and halo as a fuse; thread and sparks built each frame | A small red-gold fuse that spits behind each bomblet, an orange thread that cools in under half a second, a spark shed now and then, and a few sparks thrown down out of the release puff. At Medium the fuse lights what it nears ([what falls](#bombs)) |
| BOMBLETS | Burst (16 December 2026) | `GpHazebom`, `GpKlm1` to `GpKlm4` | `impact_haze` in blue-grey, `fireball` | A blue-grey dome with the fire in it, sixteen sparks thrown along the ground and up, six embers, one blue-grey ripple along the surface for the cluster, the fire's amber glow on the street around the cluster for about a second as the haze fades, and a scorch on each spot that cools for 3 s with four small flames on it |
| BMB-500, BMB-1000 | Falling (16 December 2026) | `GpGlowmaa` at scale 128 or `GpGlowmst` at scale 212 under `GpMisIr` | The `mote`'s round layer and halo | A round light in the bomb's own colour, red-gold or blue-white, that beats faster the longer it falls, with a halo that throbs outward on each beat, a thread that cools in 1.1 s or 1.7 s, thin sparks thrown wide, and sparks thrown down out of the release puff. At Medium it lights what it nears |
| BMB-500, BMB-1000 | Blast (16 December 2026) | `GpHazemaa` from scale 1,100, `GpFbmbx`, `GpKlm1` to `GpKlm4`, `GpShockx` | `impact_haze`, `firecloud`, `fireball`, `shock` | The meshes of the rows above, and around them a fan of debris along the ground, debris lobbed up, embers that rain back for seconds, a scorch with hot patches, one glow over it, and small fires left burning along the lines the fire ran out on: a burning star, four-armed for the 500 kg bomb, eight-armed and twice as wide for the 1000 kg bomb. The 500 kg bomb also sends one ripple out. At Medium the scorch lights the ground and walls around it |
| LASER | Bolt in flight (16 December 2026; installed at 13:36) | `GpNewLaser` | `bolt`, in the engine glow's red-gold; a head glow, an afterimage and a gun flare built each frame | A red-gold bolt with a hot head and a soft red glow round it, a short gold-and-red afterimage behind it, and a brief red flare at the gun. At Medium it lights what it passes ([LASER](#laser)) |
| LASER | Hit (16 December 2026; installed at 13:36) | `GpHazemag`, `GpSpike1`, `GpPart2` | `impact_haze` in the haze's own colours, `spike`, the Firestreak's stars | A red dome, the gold spike with a red pop, fourteen sparks, and a scar that heats while the stream stays on it, drips, and cools for 3.4 s after the last hit. At Medium hit and scar light their surroundings |
| Any bright glow | Lens flare (15 December 2026) | The sprites `TEX lf1` to `lf4` | Ring fans built each frame | The row of translucent discs that crosses the screen as a missile leaves the rail, in the engine's place, size and brightness, smooth where the stretched images showed their texels ([lens flare](#flare)) |

Effects of the other weapons (the editor's rows after ROCKETS: BOMBLETS to SUPPLIES), smoke, engine glows of craft and scenery animations are not part of this version and draw as the original draws them. So do two things the original engine does itself around a launch, which are the same at every level: it tints the walls and ground near a rocket or missile launch (purple for rockets and for the Firestreak when its engine lights, red for the IR missile, green for a moment as a hypervelocity missile leaves, and a darker, bluer cast while a Starburst's bolts are lit), and it draws large translucent discs around a missile as it leaves the rail. *(Until the missiles were added on 13 December 2026 this paragraph read "weapons that Mission 1 does not use".)* *Since 15 December 2026 those discs, the engine's lens flare, are drawn smooth at Low and Medium ([lens flare](#flare)); the tint is still the engine's alone, and a missile's own [travelling light](#travelling-light) waits until it is over.* *Since 16 December 2026 the rows BOMBLETS, BMB-1000 and BMB-500 have their effects ([what falls](#bombs)), and FOAM has none to give ([FOAM](#foam)); the rows from BEACON to SUPPLIES still draw as the original draws them. Later the same day the LASER was built and checked, and installed at 13:36 ([LASER](#laser)). The white flash over the whole view at a 1000 kg bomb's impact is the engine's own at every level.*

*Later on 16 December 2026:* at Low and Medium the cannon, the LASER and the three falling weapons also leave **marks** on walls and streets: holes, burns and scorches that glow, cool and stay for 45 seconds, with the same rules as Weapons of Justice ([surface marks](#marks)). *Later still that day,* a cannon or laser hit on the city stands on the wall or street where its mark lies, as in Weapons of Justice, so its glow cools into its mark ([on the surface](#marks-surface)).

<a id="setting"></a>
## Setting

| | |
| --- | --- |
| Menu | **Options → Graphics Setup → Effects**, below Animated Textures. Left and Right choose **Original**, **Low** or **Medium**. Help line: “Low draws weapon fire as animated 3D shapes with sparks and trails. Medium adds glare and cast light.” |
| INI | `[Graphics] Effects = original`, `low` or `medium` |
| When it applies | At once when the Graphics Setup page is accepted, also during a mission. No restart and no mission reload. Sparks, embers and glows still in the air are dropped at that moment. |
| Presets | The Original preset sets `original`; the Low preset sets `low`; Medium, High and Extreme set `medium`, or `low` on the legacy renderer. Changing the row alone turns a named preset into Custom, as the other quality rows do. |
| Shipped templates | [GPoliceNative.ini](../config/GPoliceNative.ini) (the Medium preset) has `medium`; [GPoliceLegacy.ini](../config/GPoliceLegacy.ini) (the Original preset) has `original`. |
| The legacy renderer | **Medium is greyed out and skipped** there: Left and Right move between Original and Low only. This covers `Renderer = legacy`, any `OpenGLVersion` ceiling below 3.0, and the automatic fallback to the legacy renderer. A settings file that says `medium` is kept as written, shown in dim ink, and runs as **Low**; the game logs `[effects] Effects = medium needs the full renderer; the legacy renderer runs low` once. |
| Bloom off | Medium's glare is part of the bloom. With **Bloom** off, Medium is Low plus cast light. Nothing is greyed out for this: it is the player's own choice of two settings. |
| A settings file without the key | Written before this work. If it has the earlier key (next row), that is used. Otherwise, if it names `Preset = original` it reads as `original`, so a player on the Original preset keeps the original effects and the preset still shows as Original. Every other file reads as `medium`, or `low` on the legacy renderer. The file is not rewritten until the player next saves the page. |
| The earlier key | For a few hours on 13 December 2026 the setting was `WeaponEffects = original` or `remastered`, and the players installed at 14:08 wrote it. It is still read: `original` stays `original`, and `remastered` becomes `medium` (`low` on the legacy renderer). An `Effects` line in the same file wins. Nothing writes the old key any more, and the startup report lists it as `retired`. |

The setting is read in two places in [main.c](../src/main.c): once at startup beside the shadow settings, and in the live settings function that Graphics Setup calls on OK. Both go through `effects_level()`, which turns the value into the level the module runs at (0, 1 or 2), lowers 2 to 1 on the legacy renderer and logs why, and then call `gp_weapon_fx_configure(level)`. [graphics_settings.c](../src/graphics_settings.c) owns the row, its help line, the preset values and the rule that Medium is unavailable on the legacy renderer (`choice_available()`); [config_schema.inc](../src/config_schema.inc) owns the two keys and their allowed values; [config.c](../src/config.c) holds the rules for a file without the key and for the earlier key. [graphics_menu.c](../src/graphics_menu.c) lists the row under Advanced.

<a id="how-it-works"></a>
## How it works

The module is [weapon_fx.c](../src/render/weapon_fx.c), about 2,500 lines (about 1,040 before the missiles' flight was added on 15 December 2026, about 1,700 before the bombs on 16 December; 3,055 with the [LASER](#laser), installed at 13:36 the same day). Replacing a shape needs no effect state beyond a small timing table; the [aftermath](#aftermath) and, since 15 December 2026, a missile's [lingering trail](#lingering-trail) are the parts that live on their own for a second or two. For every frame the flow is:

1. The engine starts to draw a shape. The lifted engine code already reports every shape draw to [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) through `gp_native_shadow_live_draw_begin(record)` and `gp_native_shadow_live_draw_end()`, which the shadow and bloom systems use. Those two functions now also call `gp_weapon_fx_shape_begin(record)` and `gp_weapon_fx_shape_end()`. Shapes nest (a craft draws its guns, which draw their muzzle flash), so the module counts the depth.
2. `identify()` asks whether the shape is one of the catalogued effect shapes ([catalogue](#catalogue)).
3. `replace()` reads the shape's transform, works out which mesh and which moment of its animation to show ([timing](#timing)), places the mesh at the original's own position, orientation and scale ([placement](#placement)), shades it for the current viewer ([shading](#shading)) and submits it to the renderer as additive triangles.
4. Only if that succeeded, the module asks the renderer to hold back the packets the engine is about to submit for this shape (`gp_render_suppress_draws(1)`), and releases them when the same shape's draw ends. The original effect therefore disappears on exactly the frames, and only the frames, on which its replacement is in the picture.

5. For some kinds `replace()` also starts or feeds something beyond the mesh: a hit starts its [aftermath](#aftermath), a missile glow is noted for the [ribbon](#ribbon), a missile's flame feeds its [flight](#flight), and at Medium the effect names a [light](#cast-light).
6. Apart from shapes, the renderer hands the module every packet drawn with one of the four lens flare images, and the module redraws it ([lens flare](#flare)).

`gp_weapon_fx_frame_begin()` and `gp_weapon_fx_world_complete()` bound the work to the world pass of a game frame: nothing is replaced in menus, in the HUD or after the world has been drawn. `gp_weapon_fx_world_complete()` is also where the aftermath and the ribbon are drawn, after everything the engine drew in the world.

Because the replacement is submitted at the moment the engine would have drawn the original, it sits in the same place in the draw order, in front of and behind the same things.

<a id="catalogue"></a>
### Catalogue

The game's resources are loaded from archives, and one shape exists in many archives (each mission's file has its own copy). A loaded shape carries the archive location it came from in a small header in front of its data. [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) reads the original archives, finds every copy of the effect shapes by name and writes [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d): 1,401 entries (891 before the three missiles were added, 1,299 before the Rockets' glow on 15 December 2026, 1,350 before the bomblet's body on 16 December). *Since the LASER of 16 December 2026 (installed at 13:36) the header has 1,503: 102 more, of the kind `LASER`.* Each entry holds location, byte size, kind, variant, frame number and frame count, sorted by location. The header holds locations, sizes and names only, no original geometry or artwork. `gp_weapon_fx_match()` is a binary search over it; a shape must match in both location and size. *(14 December 2026: this checkout tracks the catalogue. The public repository does not carry it, because it is computed from the game's data: there `scripts/prepare-dev.sh` generates it, and the script reads `local/oem-disc` by default. [Record (reference)](HISTORICAL-REFERENCES.md#ref-bfa023de3a81))*

| Kind | Entries | Shapes |
| --- | --- | --- |
| `TRACER` | 408 | Eight colour variants |
| `SPIKE` | 102 | `GpSpike1` (pink-white), `GpSpike2` (gold) |
| `MUZZLE` | 52 | `MuzzleFlash` |
| `IMPACT_HAZE`, `EXHAUST_HAZE` | 51 each | `GpHazemaa`, `GpHazeexp` |
| `MISSILE_GLOW` | 204 | Variant 0 `GpGlowmaa` (IR missile), 1 `GpGlowmfs` (hypervelocity), 2 `GpGlowmst` (Firestreak and Starburst), 3 `GpGlowmhy` (Rockets, since 15 December 2026). *51 entries, variant 0 only, until the missiles' work; 153 until the Rockets' glow* |
| `FIREBALL` | 165 | Variants 0 to 3 `GpKlm1` to `GpKlm4`, 4 `GpFbmbx`, 5 `GpExp2`, 6 `GpExp01` |
| `SHOCK` | 10 | `GpShockx` frames |
| `FLASH` | 1 | `GpFlashx` |
| `BOLT` | 102 | Variant 0 `GpNewLaserGreen`, 1 `GpNewLaserBlue` |
| `GLOW` | 102 | Variant 0 `GpGlowwp` (white-violet), 1 `GpGlowwyo` (amber) |
| `PARTICLE` | 51 | `GpPart2` |
| `BURST_HAZE` | 51 | `GpHazebom` |
| `BOMBLET` | 51 | `GpBmbClstr`, a bomblet's body (16 December 2026). It is never replaced or held back: the entry lets the module follow the body as it falls ([what falls](#bombs)) |
| `LASER` | 102 | Variant 0 `GpNewLaser`, the laser's bolt; 1 `GpHazemag`, its hit haze (16 December 2026, installed at 13:36; [LASER](#laser)) |

The four kinds before the last and the two further glow variants were added for MIS-HYP, MIS-FIRE and MIS-STAR on 13 December 2026; `BOMBLET` is the only shape the bombs needed, because their other shapes were already there: the bombs carry missile glows, and all three end in hazes, fireballs and shock rings the catalogue held. Their shapes were found with trace level 4 ([diagnostics](#diagnostics)), which names every shape the engine draws that the catalogue does not hold; levels 2 and 3 only report catalogued shapes.

`python3 -B scripts/catalog_weapon_fx.py` rewrites the header from the prepared game data under `local/`; with `--check` it only compares.

The glow shape `GpGlowmaa` needs one more rule, because the game uses the same shape for three things. Drawn on its own (depth 1) it is a glow left behind by a missile and becomes `trail_glow`. Drawn as a part of the IR missile model (its parent model is resource 7214, `GpMisIr`) it is the missile's engine and becomes `missile_flame`. Drawn as a part of anything else it is a craft's engine glow, which is not weapon fire, and is left alone.

The shapes of the three later missiles follow the same kind of rule (`replace()`):

| Shape | Standing alone (depth 1) | As a part of another shape |
| --- | --- | --- |
| `GpGlowmfs`, `GpGlowmst` | A trail glow in that colour (not seen in the flights: these missiles drop other glows) | The engine of a missile whose model is resource 7214 (`GpMisIr`: IR missile, Firestreak, Starburst submunition) or 7211 (`GpMisHypr`); under anything else, left alone |
| `GpNewLaserGreen`, `GpNewLaserBlue` | A length of the hypervelocity missile's wake: animated by its shrinking scale | Carried by a Starburst submunition at one size: animated on the game clock |
| `GpGlowwp`, `GpGlowwyo` | A Firestreak's trail glow when it is white-violet and its first scale is 100 or more (`TRAIL_GLOW_SCALE`; the trail starts at 164, the thrown bits at 20 and 32); otherwise a thrown bit | Left alone |
| `GpPart2` | A thrown bit | Left alone |
| `GpHazebom` | The burst dome | The burst dome |
| `GpHazeexp` | The launch puff. When its first scale is above 300 (`EXPLOSION_HAZE_SCALE`; a launch starts at 124, the explosion's two at 1,100 and 764) it is the explosion's cloud and the puff's ignition layer is left out | The same |

`GpMisHypr` is also the Rockets' projectile. There it carries a pink glow, `GpGlowmhy`. *Until 15 December 2026 that glow was not in the catalogue and drew as the original's sprite at every level.* It is now variant 3 of `MISSILE_GLOW`: under `GpMisHypr` it is a rocket's engine and becomes `missile_flame` in the pink palette `glow_pink`, sampled from its texture `glo03`.

**The lens flare images (15 December 2026).** The same header also holds `gp_weapon_fx_flare()`, which recognises the four lens flare images `TEX lf1` to `lf4` by a 64-bit fingerprint of their decoded pixels, raw and under each Gamma Correction level. They are sprites, not shapes, and take another route into the module ([lens flare](#flare)). `--check` covers them with the entries.

<a id="timing"></a>
### Timing

The engine animates its effects in three ways, and the module follows each without keeping a clock of its own:

- **By scale.** Impacts, the launch puff, the flash, trail glows, the lengths of a hypervelocity wake and the thrown bits are one shape that the engine shrinks each frame. The module remembers the first scale it saw for that effect and uses `1 − scale / first scale` as the progress through the mesh's animation.
- **By frame.** Explosions and the shockwave are a sequence of shapes, one per frame of a flipbook. The progress is the frame number plus the part of the frame's duration that has passed, so the mesh moves smoothly between the original's steps. The duration starts at an estimate (32 ms for explosions, 110 ms for the shockwave) and is replaced by the measured time between the first two frames.
- **By the game clock.** The tracer shimmer and the missile plume loop on the game's millisecond clock, with a different phase per effect. So does the bolt a Starburst submunition carries, whose scale never changes: its animation runs forward and back between 0.25 and 0.85 of the mesh's, once every 600 ms.

The timing table has 160 entries keyed by the engine's model address and the kind. The engine reuses models, so an entry starts again when its animation runs backwards (a larger scale, an earlier frame) or after 400 ms without a draw. If the table is full the oldest entry is reused. A random seed per entry turns each explosion and flash differently; the muzzle flash picks its shape and roll from the shot's own tick.

<a id="placement"></a>
### Placement

A shape record points to a transform: a 3 × 3 rotation of 16-bit fractions, a position in world units and a scale where 256 is 1. Every mesh is authored in the units of the shape it replaces, with the same long axis, so the module uses that transform unchanged, multiplied by the per-effect random turn where one applies.

The camera is read from the engine's own values each time: the eye position, the world-to-camera matrix, the focal lengths and the screen centre. Two facts matter here and both were found by measurement:

- The engine's camera matrix carries the field of view: its X and Y columns are shorter than unit length (about 0.5625). It is therefore not a rotation and cannot be inverted by its transpose. The viewer's position in mesh coordinates, which the shading needs, is computed in world space from the eye position and the shape's transform instead.
- Depth is written to the renderer's 0 to 1 range from the view's near and far distances, exactly as the engine's own packets are, so the meshes are hidden by walls and craft like any other world geometry.

An effect entirely behind the camera, beyond the far distance or off the screen is skipped before any vertex is shaded. Triangles that cross the near plane are cut there, with their colours. The same placement gives the effect's size on screen, which chooses how finely its round parts are divided ([detail](#detail)).

<a id="shading"></a>
### Shading

The meshes have no textures. Each vertex carries a **heat** from 0 to 1 per animation frame, and each layer of a mesh names one of 22 **palettes** (16 before the missiles' work), 256 colours from black to the hottest colour, sampled from the original effect textures. The CPU turns heat into a colour per vertex and the GPU only interpolates and adds. A layer has one of four shading modes:

| Mode | Brightness of a vertex | Used for |
| --- | --- | --- |
| `flat` | Its heat alone | Cores, sparks, rays, tongues |
| `orb` | Heat times how directly the surface faces the viewer, measured from the layer's centre | Glows, hazes, flashes, the cores of explosions |
| `axis` | The same, measured from the layer's long axis | Tracer, jet and plume |
| `normal` | The same, with each vertex's own stored direction | The billows of an explosion, each its own small ball |

With the `radial` flag the facing value is reshaped to `1 − sqrt(1 − facing²)`, which is 1 at the centre of the visible disc and 0 at its edge and falls linearly with the on-screen distance from the centre. The glow palettes are the original textures' own brightness from edge to centre, so a radial orb of the sprite's size repeats the original sprite's falloff, pixel for pixel in the middle of the screen ([measured](#sizes)). The `fade` flag multiplies the colour instead of moving along the palette, for effects that dim without changing hue. Vertices that face away are black, and triangles whose three corners are black are not submitted.

Three further rules:

- **An orb turns its pole to the viewer.** An orb mesh has one vertex at its +Z pole and rings around it at chosen fractions of the radius, closer together near the pole. At draw time the layer is rotated so the pole points at the viewer. The brightest point of a glow is then always a vertex, with rings of equal brightness around it, and the picture is a smooth round gradient rather than a faceted one.
- **Inside a glow, both sides light.** When the camera is inside a layer's radius the far wall is lit as well, so flying through a glow washes the view with its colour as the original sprite did. A layer made of several closed pieces, or a long thin one, opts out with the `outside` flag (`inside=False` in the model, `GP_FX_LAYER_OUTSIDE` in the header): its radius spans the whole mesh, and a camera beside it would otherwise light every piece from both sides. The bolt's sheath is the one such layer (13 December 2026).
- **One mesh in several colours.** `replace()` can exchange one palette of a mesh for another of the same kind at draw time. The tracer and the spike already did this for their colour variants; the missile flame, the bolt, the mote and the burst dome now do it for each missile's colour.
- **Gamma Correction.** The original effect textures are brightened or darkened by the game's Gamma Correction setting through their palettes, each colour raised to `1 / (level × 0.1 + 0.01)`, where level 10 is Normal. The module reads the same level and applies the same curve to its palettes, so the replacements follow the setting as the originals do.

All layers are drawn additive, depth-tested, without writing depth, exactly like the original effect packets (blend `ONE, ONE`, [measured](#sizes)). Each layer has a bloom gain, taken from the gain the [selective bloom](SELECTIVE-BLOOM.md) catalogue gives the original texture: 1.0 for tracers, flashes, fire and sparks, 0.25 for the soft glows and hazes. Where bloom is off or unavailable the gain has no effect. At Medium a few layers are given a higher gain, which is what makes the [glare](#glare).

A layer can also carry the `billboard` flag: its +Z is turned to the viewer about its centre, as every orb is, so a flat shape authored in the XY plane always faces the screen. The star flares use it.

A sphere is not a sprite in one respect. Away from the centre of the screen a perspective camera draws a sphere slightly elongated towards the screen edge, by at most 1 / cos of its angle from the view axis; a camera-facing sprite stays square. The meshes are true 3D shapes, so glows near the edge of a wide view are a little wider than the original's. This is the same stretch every other object in the world has there.

<a id="detail"></a>
### Detail by size

A glow that covers a dozen pixels does not need the 410 vertices that keep it smooth when it fills a third of the screen, and the CPU shades every vertex ([cost](#cost)). Every round (`orb`) layer therefore exists in up to three versions of the same shape, and the game picks one per layer for each draw from that layer's radius on screen, in pixels of the resolution being rendered:

| Version | Used when the layer's radius on screen is | Rings × segments | A full orb, vertices / triangles |
| --- | --- | --- | --- |
| near | 96 pixels or more, or the effect reaches the camera's near plane | 15 × 24 | 410 / 816 |
| middle | 20 to 96 pixels | 9 × 16 | 178 / 352 |
| far | under 20 pixels | 6 × 12 | 98 / 192 |

The small orbs that are coarse to begin with (the tracer's head, the muzzle flash's core and the launch puff's heart, 110 to 146 vertices) have only a far version. The thresholds are `NEAR_PIXELS` and `MIDDLE_PIXELS` in [weapon_fx.c](../src/render/weapon_fx.c). The size is judged per layer, so a small round part of a long mesh is judged by its own size, and it follows the real resolution: at 3840 × 2160 the same glow has twice the radius in pixels and is drawn from a finer version than at 1920 × 1080.

Three things keep the versions looking the same:

- Every version has the same vertex at its pole, which is turned to the viewer, so the brightest point has the same colour and place.
- The rings of the middle version sit on the stops of the glow palettes (a ring's radius is one minus a stop's position). Between two rings the GPU blends two colours in a straight line, and between two stops the palette is a straight line too, so the middle version draws the same gradient with fewer rings wherever the heat is full.
- Only the round layers change. Needles, tongues, sparks, rays, rings and the billows of explosions are the same at every size. *Since 13 December 2026 the bolt's ten discs and its sheath, which are rounds seen along the bolt, have versions too ([below](#bolt-detail)).*

The billows have one version on purpose. A coarser billow (12 vertices instead of 42) has no vertex facing the viewer, and at the switch size it measured as a different picture: a mean difference of 27 of 255 over the lit pixels. That was tried on 13 December 2026 and dropped.

`python3 -B scripts/preview_weapon_fx.py --details` measures how close the versions are. It draws each layer that has a coarser version alone, at the size where the game changes over, with both versions, and prints the difference in 8-bit steps (add a file name to save the pairs side by side). On 13 December 2026:

| Change | At radius | Largest difference on any pixel | Mean over the lit pixels |
| --- | --- | --- | --- |
| near to middle | 96 pixels | 1 to 17 steps of 255, by layer | 0.11 to 1.19 |
| middle to far | 20 pixels | 1 to 19 | 0.07 to 2.67 |

The largest values are the launch puff (17 and 19, on a few pixels where its lumpy surface is sampled by fewer vertices) and the muzzle flash's core (16, mean 2.67, on a flash that is then under 20 pixels across and shown for one frame). The glows of missiles differ by at most 12, with a mean near 1. The differences in real frames are under [validation](#validation).

<a id="bolt-detail"></a>
**The bolt's versions (13 December 2026).** A disc of the bolt is 41 vertices near (five rings of eight), 25 in the middle distance (four rings of six) and 17 far off (four rings of four); the sheath is six-sided near, five-sided in the middle distance, and far off its swelling has two rings in place of three. Ten discs lie over one another from behind, so anything a coarser disc does differently shows ten times over, and the first coarse versions failed on exactly that: with rings left out, the colour between the remaining ones runs in a straight line where the palette bends, and a disc of two rings gave 1.7 times the red light of the near one (a mean difference of 12 of 255 at the switch size, 93 % of the lit pixels more than 4 apart). Three rules replaced them:

- The coarser discs keep every ring that carries the gradient. Only the innermost ring, whose colour is all but on the line between its neighbours, is left out.
- A disc with fewer sides covers less. Each coarser disc is widened (by 3.5 % and 13.9 %) until its colour summed over its area equals the near disc's; [weapon_fx_model.py](../scripts/weapon_fx_model.py) computes the factor from the palette.
- Every other disc is turned half a side, so a stack of hexagons or squares seen from behind is as round as the near stack of octagons.

The game judges these layers by the layer's radius, which for the bolt is its length and not a disc's radius, so the bolt changes to the middle version when its discs are about 17 pixels across and to the far one at about 3.5 pixels ([limits](#limits)). Measured with `--details` on the final asset: discs near to middle, largest difference 14, mean 1.48; middle to far, largest 19, mean 3.70; sheath 26 and 1.14, then 25 and 2.64. The middle-to-far figures are taken where a disc is under four pixels across, with one sample a pixel, and are mostly sampling: drawn with sixteen samples a pixel from behind, in the tool's view and from the side, the middle discs against the far ones differ by at most 6 with means of 0.3 to 0.8, and the sheaths by at most 7 with means up to 1.3. The mote's orb measures 10 and 0.95, then 16 and 3.04; its lumps are larger than the trail glow's, and it is under 40 pixels across at that point. These six rows are above the ranges of the table, which is the 17:56 players' and is kept as measured.

The versions live in the `.blend` as further collections, `NAME.mid` and `NAME.far`, and in the header as `gp_fx_assets[detail][asset]`. A layer that is the same at a coarser detail is stored once. `GP_WEAPON_FX_DETAIL=0`, `1` or `2` in the environment draws every layer from one version whatever its size, for comparisons ([diagnostics](#diagnostics)).

Detail follows size on screen and nothing else. There is no quality setting behind it and no different rule for older hardware, as [the optimisation rule](#optimisation-rule) requires.

<a id="cost"></a>
### Cost

The meshes are shaded on the CPU, one vertex at a time, because that is what lets one code path serve every renderer down to fixed-function OpenGL 1.4. The time therefore follows the number of vertices that are shaded and of triangles that are sent, and the module keeps both to what reaches the screen:

- An effect behind the camera, beyond the far distance or outside the screen is dropped before any vertex is touched.
- Round layers are drawn from the version that suits their size ([detail](#detail)).
- A vertex without heat is black wherever palette entry 0 is black (every palette but the tracers'), and a vertex that faces away is black. Both are recognised before the square root, the power and the palette lookup.
- A triangle with three black corners is dropped. About half of a closed shape faces away at any time.
- Only the vertices of the triangles that are kept are moved into camera space, projected (one division each) and sent. A packet holds no vertex that no triangle uses; the [unit test](../tests/weapon_fx.c) counts them.
- A layer is one untextured additive packet through the renderer's ordinary path. There is no texture, no shader of its own and no extra pass.

What this costs in a flight is under [performance](#performance).

<a id="stronger"></a>
### Stronger shapes

The first version reproduced each original effect's size, colours and brightness, and read as a cleaner original. Low and Medium keep those fitted layers exactly as they were and add further layers around them, in the same palettes, so an effect has the original's body and colours and a stronger first moment. The added layers are marked `extra` in [the model](../scripts/weapon_fx_model.py); the [fit](#fit) to the original frames leaves them out.

| Mesh | Added layers | What they do |
| --- | --- | --- |
| `muzzle` | `streaks`, `glare` | Thin streaks thrown forward of the barrel, and a soft glow 430 units wide around the muzzle |
| `spike` | `pop`; more `sparks` | A ball of light on the surface, 2,100 units at its widest, that fades over the first five keyframes. The spark layer has ten more sparks |
| `launch_puff` | `ignition` | A small white-hot heart in the first frames of the cloud |
| `missile_flame` | `nozzle`; longer `plume` | A white-hot point at the engine, and a plume twice as finely divided and longer |
| `flash` | `burst`, `star`; longer `rays` | A soft ball 1.3 sprite-widths wide that shrinks back, a four-armed star flare 2.3 sprite-widths long that faces the screen, and rays 1.25 times as long, every fourth one 1.75 times |
| `fireball` | `blast`, `star`, `pops` | A white-yellow blast in the first keyframes, a star flare, and small secondary bursts on the shell later in the explosion |
| `firecloud` | `blast`, `star`, `tongues` | The same blast and star, and long pointed tongues of flame |
| `shock` | `edge`, `inner` | A bright leading edge on the ring and a fainter ring inside it |
| `bolt` | `core`, `sheath` | A thin filament along the axis, 30 units in radius, that surges at the head and shimmers; and a soft outline around the discs with a waist between them, so the bolt reads as one object from the side, where the original's discs are slivers |

The `mote` has no added layer: its tail is drawn by the [aftermath](#tails).
Two limits were found by trying more and are kept on purpose. Rays 1.5 and 2.3 times as long made the rocket flash a white star that hid the orange explosion under it, so they were shortened. And a large white layer washes an effect's own colours out, which is why the added layers are small or soft and why only a few layers drive the glare.

<a id="shock-edge"></a>
### The shock ring seen from its own plane (13 December 2026)

This changes an effect of the 17:56 players, and was found while checking the Firestreak. The original `GpShockx` is a flat ring. From above it is a ring; from its own plane it is a thin, faint line. The `shock` mesh has depth (a tube 130 units either side of the plane) and three layers, and seen edge-on the near and far walls of all three lay over one another: a bright white bar across the explosion, where the original shows a line. At scale 1,360, level with the camera, the original's packets covered 644, 391 to 871, 398, seven pixels high; the mesh covered 387.0 to 401.8, fifteen, at full brightness. The larger explosion of a Firestreak happens level with the craft in the view from behind, which is how it showed. The IR missile's ring is the same shape, so the installed players draw that bar for it too.

`replace()` now measures how far the viewer is out of the ring's plane: the sine of the angle between the line of sight and the plane, divided by `SHOCK_GRAZE` (0.5). From 30 degrees above or below the plane and steeper this is 1 or more and nothing changes. Below that the mesh is flattened along its axis, down to `SHOCK_EDGE_DEPTH` (0.12) of its depth exactly edge-on, and its light is scaled down to `SHOCK_EDGE_LEVEL` (0.12), both in proportion. `emit()` takes that level as a factor on the layer's gain; it is 1 for every other effect. In the same frame as above the ring then covers 648.4, 390.6 to 862.5, 397.4 and reads as the original's line does. The [unit test](../tests/weapon_fx.c) holds both ends: facing the viewer the ring is drawn in full, and from its own plane it is under a fiftieth as high and under a fifth as bright.

<a id="aftermath"></a>
### Aftermath: sparks, embers, hot spots and afterglow

The original's effects end when their sprite does. At Low and Medium a hit leaves something behind for a second or two. These are the module's own: they start from an engine effect, move on the game's millisecond clock, and touch nothing in the game (no damage, no sound, no collision).

| Started by | What appears | Life |
| --- | --- | --- |
| A cannon hit (`spike`) | Nine sparks thrown off the surface in a cone around its normal, in the hit's own colour (pink-white or gold); they slow, arc and fall. One hot spot: an orange disc lying on the surface | Sparks 260 to 480 ms; hot spot 900 ms |
| A rocket's flash (`flash`) | Fourteen fast blue-white sparks in every direction | 300 to 600 ms |
| An explosion (`fireball`, `firecloud`) | Twelve embers thrown out of the shell, a little more up than down, flickering as they cool from yellow to red. One afterglow: a faint orange glow where the explosion was, which swells and fades | Embers 700 to 1,500 ms; afterglow 1,900 ms |

How it works, in [weapon_fx.c](../src/render/weapon_fx.c):

- **One aftermath per hit.** The engine draws several shapes for one impact (two crossed spikes, or four explosion sprites). `track()` marks the first draw of each effect, and `event_new()` then asks whether an aftermath of that kind already started near that place within the last moments (120 ms for a cannon hit, 300 ms for a flash, 400 ms for an explosion). Only the first one spawns. The last 24 events are remembered.
- **A fixed pool.** 384 particles (512 since 16 December 2026, when the bombs' debris, fires and scorches were added). If the pool is full, a new hit spawns nothing; nothing grows.
- **Motion.** Each frame a spark or ember is moved by the game time that passed since the last frame (at most 100 ms a step): its speed is reduced by drag, gravity is added downward, and its position advances. Down is towards smaller Y: in the game's world +Y is up. That was measured, not assumed: hovering over Mission 1's pad and firing down at it, the trace (`GP_WEAPON_FX_TRACE=2`) puts the craft's muzzle flash at Y 35,475 and the hits on the pad at Y 24,465, and the hits' surface normal is +Y. The first build of the aftermath had it the other way (sparks rose); the [unit test](../tests/weapon_fx.c) now holds the direction with a hit on a floor. Sizes and speeds scale with the size of the effect that started it. Because the clock is the game's, the aftermath stops when the game is paused and runs at the game's speed.
- **Drawing.** A spark or ember is a thin quad stretched along its direction of travel and turned to the camera, hot at the head and cooler at the tail. A hot spot is a disc of ten segments lying on the surface the hit struck, lifted off it by 16 units plus a two-thousandth of its distance so that it does not flicker against the wall, and seen only from in front of that surface. An afterglow is a disc of fourteen segments that faces the camera. Everything alive is collected into a few additive, depth-tested draws for the frame, submitted through the same untextured path as the meshes; a new draw starts only when the bloom gain changes (1.0 for sparks and embers, 0.25 for the soft discs and the ribbon) or 6,144 vertices are full.
- **Ending.** A particle ends at the end of its life. Everything is dropped when the setting is applied, and when the game clock goes backwards or jumps by more than 1.5 seconds (a new mission, a loaded game).

Sparks and embers do not collide with anything: one that is thrown at a wall passes into it and is hidden by the wall's depth.

<a id="tails"></a>
**Tails behind thrown bits (13 December 2026, with MIS-FIRE).** The larger explosion a Firestreak can end in throws about sixteen small sprites outward, which the engine itself moves and shrinks for up to a second and a half: white-violet and amber glows and star-shaped bits. Their place, flight and life stay the engine's. The module replaces each with the `mote` mesh and gives it a tail:

- `drift()` keeps, per tracked effect, where the engine drew it last and at which game tick, and takes the difference as its velocity in world units per millisecond. A step longer than 100 ms, or a clock that went back, gives no velocity. While the clock stands still (a paused game) the last velocity is kept, so the tail stays.
- Each frame every thrown bit is noted with its place, velocity, size, how far it has shrunk and its colour (up to 48). After the world is drawn, `aftermath()` draws one streak behind each bit that moves at 0.5 units a millisecond or more: against its direction of travel, as long as the distance it covers in 90 ms but at most eight times its size, 0.4 of its size wide, in the bit's own palette from bright at the head to dim at the end, through the same streak drawing the sparks use, at full bloom gain. The trace counts each tail under `ribbons`, with the ribbon's links.
- A bit has no tail on the first frame it is seen and none while it stands still. Nothing is remembered between frames beyond the last place and tick, and nothing is spawned: when the engine stops drawing a bit, its tail is gone with it.

<a id="ribbon"></a>
### Missile ribbon

The original marks a missile's path with separate glows, dropped about 9,375 units apart, each shrinking on its own. At Low and Medium a soft red ribbon joins them, from the missile's engine back through its glows, so the path reads as one trail.

The ribbon keeps no state. Each frame the module notes every trail glow and every missile flame that the engine draws (up to 96 and 12), with its place, size, how far it has cooled and the order in which it first appeared. After the world is drawn, `ribbon()` links each glow to the nearest older glow that is not linked yet and lies within 22,000 units, and each flame to the nearest glow that has no newer neighbour. A glow takes at most one older and one newer neighbour, so a trail never branches. Each link is drawn as a strip that faces the camera: glow colour along its centre line, black at its edges, a fifth of the glow's size wide, with a bloom gain of 0.25. When a glow ends, its links end with it.

**Since the missiles were added (13 December 2026)** each noted glow and flame also carries its own palette and a line number, and only glows and flames of one line are joined. Line 0 is the IR missile's trail, line 1 the hypervelocity missile's glow, line 2 the Firestreak's: its blue engine flame and the white-violet glows it drops, which are 5,469 units apart, shrink from scale 164 to 33 in about 540 ms and are replaced by the `mote`. A link takes the colour of the glow at each end, so the Firestreak's ribbon is violet. Two different missiles' trails side by side are no longer joined to each other; two missiles of the same kind still can be, and a Starburst submunition's flame is on the Firestreak's line because the two share the blue engine glow ([limits](#limits)). The hypervelocity missile has no ribbon: the lengths of its wake overlap.

<a id="flight"></a>
### Missiles in flight (15 December 2026)

With the three later missiles in place the user found the result good, but "outside of the explosions its a subtle enhancement", and asked how the effects could be more impressive without losing the original look. The answer named the stretch between launch and hit, where a missile was a small flame with glows behind it, and proposed five measures and two repairs. All were asked for on 15 December 2026. They apply to every missile the module knows: the IR missile, the Rockets, MIS-HYP, MIS-FIRE and MIS-STAR.

| Measure | Level | What it is |
| --- | --- | --- |
| A trail that lingers | Low | The path a missile has flown stays in the air as a thin thread in its own colour, cooling and widening for 2.6 s, with a spark shed from the flame every so often ([below](#lingering-trail)) |
| The launch | Low | The lens flare discs are drawn smooth ([below](#flare)); a back-blast of eight sparks leaves the launch puff as the engine lights; a small flash marks the moment a Starburst submunition lights its bolt ([below](#split)) |
| Stronger shapes in flight | Low | A wide halo around every missile flame and every glow left along a path, a flicker in the flame, and around the bolt an aura with a pulse running along it ([below](#stronger-flight)) |
| Wider glare | Medium | A hot corona in the flame and a hot head on the bolt, which drive the [glare](#glare) |
| A light that travels with the missile | Medium | The flame lights the walls and ground it passes, once the engine's own launch tint is over ([cast light](#travelling-light)) |
| Repair: the bolt close to the camera | Low | Where a bolt passes right by the camera its filament is widened and dimmed into a broad faint band, and nearer still its other added layers and the split flash fade too ([below](#filament)) |
| Repair: a Starburst bursting close in front | Low | Flashes and burst domes that are large on the screen keep a share of their light ([below](#crowd)) |

The engine still decides when a missile exists, where it is, how large its flame is and when it ends. Everything here is drawn from what the engine itself draws for that missile, on the game clock, so it stops when the game is paused. In a fixed-step run the path, the trail and every time repeat exactly. The small irregularities (when exactly a spark is shed, the phase of the flicker) are seeded from the address of the flame's model, which the engine does not always choose alike in two runs, so two flights of one route can differ by a few sparks ([validation](#validation-flight)).

**Following a missile.** One draw of a flame says where a missile is, not where it has been or how old it is. `missile_track()` in [weapon_fx.c](../src/render/weapon_fx.c) keeps a record for each engine flame, known by the address of the flame's model (up to 32 records): when it was first drawn, where and when it was last drawn, and its velocity in world units per millisecond of game clock, taken from two draws no more than 100 ms apart. The engine uses a model again for the next missile, so a record starts afresh when its flame was not drawn for 400 ms, when the clock went back, or when the flame is further from where the record's velocity puts it than a missile could have flown (3,000 units plus 0.6 of its speed for the time elapsed, or 1,200 units a millisecond while it has no velocity yet). The trace counts each record started under `missiles`.

`flight()` is then called with the record for every flame the engine draws. A missile counts as **burning** from its first draw, with one exception: the IR missile and the Firestreak appear with their flame at scale 8 and light it later, at scale 132 (the IR missile after about 0.65 s, the Firestreak after about a second). Nothing below starts for those two while the flame's scale is under 16. A Starburst's submunition burns from the start at scale 32, a rocket at 44.

<a id="lingering-trail"></a>
**The lingering trail** (Low and Medium, every renderer). The original marks a path with separate glows that shrink away in about half a second; the [ribbon](#ribbon) joins them while they last. The lingering trail is the path itself:

- The module keeps points of the path (448 in all, shared by every missile). A missile's newest point rides with it. A point is left behind every 70 ms, or sooner when the missile has covered 6,000 units since the last one: the hypervelocity missile flies about 530 units a millisecond and crosses the view in a tenth of a second. The first point is where the missile began to burn.
- Each point remembers the one before it and the missile it belongs to, so a trail never branches and two missiles' trails are never joined.
- After the world is drawn, `trail()` draws a strip between each point and the one before it, through the ribbon's strip drawing: colour along the centre line, black at the edges, facing the camera. A length starts at the middle of the glow's palette (heat 0.5, gain 0.5) and cools down the palette to nothing over 2.6 s (`WAKE_LIFE_MS`), following (1 − age)^1.3. Its width starts at 0.24 of the flame's size (which is taken as at least 450 units) and grows to 0.6 of it, so the thread spreads as it fades.
- The thread has the colour of what the missile leaves: its flame's palette, and for a lit Firestreak the white-violet of the glows it drops.
- The points live on their own once dropped. The thread therefore stays in the air after the missile has hit and the engine has stopped drawing it, as the [aftermath](#aftermath) does, and is forgotten when the setting changes, a mission restarts or the game clock jumps. The trace counts each length drawn under `ribbons`.

**Sparks shed in flight.** A burning missile sheds one spark for about every 9,000 units of path, between 45 and 130 ms apart with up to 40 ms of irregularity (`spawn_shed()`). The spark is the aftermath's spark in the flame's own palette: it starts half a flame's size behind the flame, carries on at a quarter of the missile's speed (at most 12 units a millisecond), is thrown a little sideways, falls slightly and is gone in 0.4 to 0.8 s.

**Back-blast.** When the engine starts a launch puff (`GpHazeexp` with a first scale of 300 or less), the module notes where and when (eight places, each for 450 ms). The first burning missile that is found within reach of such a place (4,500 units plus the distance it has flown since) throws eight sparks from it, once: in the launch puff's fire colours, back along the missile's path within a cone of half a radian, gone in 0.2 to 0.4 s (`spawn_backblast()`). The puff itself is unchanged.

<a id="stronger-flight"></a>
**Stronger shapes in flight.** New layers in [weapon_fx_model.py](../scripts/weapon_fx_model.py), all marked extra and all in the palette of the glow they belong to, so the light they add is the missile's own colour and never white:

| Mesh | New layer | What it is |
| --- | --- | --- |
| `missile_flame` | `halo` | An orb 1.9 times the glow's half-width, in the lower half of the glow's palette (heat 0.5) at a gain of 0.4. By the palettes' radial sums it adds about 0.45 of the light of the glow it surrounds |
| `missile_flame` | `corona` | A small hot orb (half the glow's half-width, heat 0.9, gain 0.55) at the flame's heart. It carries the `glare` flag |
| `trail_glow` | `halo` | The same halo around each glow the IR missile leaves |
| `mote` | `halo` | The same around each glow a Firestreak leaves. A thrown bit of an explosion does not draw it |
| `bolt` | `aura` | A soft tube around the whole bolt, 1.9 times the discs' half-width, heat 0.56, gain 0.7, lit by how squarely its side faces the viewer. A pulse runs along it from head to tail while the bolt lives: there the tube is 30 % wider and 55 % brighter |
| `bolt` | `head` | A small hot orb at the bolt's front (0.55 of the discs' half-width, heat 0.92, fading with the bolt). It carries the `glare` flag |

The flame's halo and corona breathe with the flame's own loop. On top of that the game multiplies the nozzle, the halo and the corona of each flame by an uneven flicker on the game clock: three sine waves of 11 %, 8 % and 5 % at unrelated rates, with a phase taken from the flame's model, so two missiles do not flicker together. A bolt carried by a Starburst's submunition stays one size, so its head is held hot (the layer is drawn at a fixed early moment of its animation) while the aura's pulse runs back and forth with the shimmer.

The aim was about one and a half times the original's light in flight, below the cannon tracer's 2.2 to 2.3 times ([limits](#limits)). What was measured is under [validation](#validation-flight) and with the [video](#video-flight).

<a id="split"></a>
**The split flash.** A Starburst's submunition flies for about a second and a half before it lights its bolt. On the frame the engine first draws the bolt the module throws six fast sparks from that place, and for 260 ms (`SPLIT_MS`) it draws a small flash there: the round heart and the rays of the impact flash mesh, in the bolt's own blue, at 0.8 of their light, starting at 0.2 of the bolt's scale and shrinking to nothing. The first version of it, at the impact flash's own size and in white, filled the screen with a star and was cut down to this.

<a id="filament"></a>
**The bolt's filament close to the camera.** The bolt's filament is a hard line 30 mesh units in radius. When a Starburst's bolt flew right past the outside camera it crossed the original's blue haze as a sharp white bar, the single picture that differed most from the original in the [third video](#video-missiles). `replace()` now finds the point of the bolt's axis nearest the camera and how wide the filament would be on screen there. Where its half-width would exceed 1/360 of the screen's height (1.5 pixels at 1080 lines), the filament is drawn with its radius multiplied by the square root of the excess, up to three times, and its light divided by the excess, down to a tenth. Further off than that nothing changes. Close by, the line becomes a broad faint band inside the glows.

That alone left a second fault, found in the stills of the remade video: on the one frame in which a submunition passed the camera, its bolt's hot head and its split flash, right in front of the lens, filled a corner of the picture with white where the original shows its blue haze (four times the original's full-white area on that frame). So from four times the filament's limit (`BOLT_NEAR`; the bolt's discs are then 0.3 of the screen's height across) the other layers the original does not have (the sheath, the aura and the head) and the split flash are multiplied by 4 divided by the excess, down to a tenth. The discs, which are the original's own construction, are never dimmed. On the route that flies a Starburst past the camera this took the light added on the frame of the pass from 1.95 times the original's to 1.19 times ([validation](#validation-flight)).

<a id="flare"></a>
**The lens flare.** The "large translucent discs" around a missile leaving the rail are the engine's lens flare: when a bright glow is in view it draws a row of discs across the screen, as four small images stretched over screen rectangles and added to the picture. `TEX lf1` to `lf3` are a faint disc with a brighter rim, 64, 32 and 16 texels across; `lf4` is a bright dot. Magnified to hundreds of pixels their texels show as blocks. They are sprites, not shapes, so the catalogue of shapes cannot hold them and they are found another way:

1. **Recognising the images.** [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) writes a 64-bit fingerprint (FNV-1a over the decoded pixels) of each of the four images, raw and under every Gamma Correction level, into [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d): fingerprints only, no pixels. When the game uploads a texture, [engine_texture.c](../src/render/engine_texture.c) asks `gp_weapon_fx_flare()` whether it is one of them and, if so, tags the renderer's texture with its number, 1 to 4 (`gp_render_texture_tag()`). A tag lasts until the texture's pixels are replaced or it is released.
2. **Taking over the draw.** The renderer hands every validated packet drawn with a tagged texture to one hook (`gp_render_tagged_draws()` in [native_render.h](../src/render/native_render.h)), which either draws the packet's replacement itself and says so, or declines, in which case the packet is drawn as it is. The module installs `flare_draw()` as that hook.
3. **Drawing the disc.** `flare_draw()` takes a packet only at Low or Medium, in a game frame (never in the menus), when it is a four-cornered upright rectangle drawn additively with one of the four images. It draws a fan of seven rings in the same rectangle, with the same tint, blend, depth and fog: the colour at each radius is the mean of the image's own colours around that ring (measured once and written into the module as eight stops per image, passed through the Gamma Correction curve when one is in force), the fan has 16 to 64 sides according to its size on screen, and the outermost ring fades to nothing just past the rectangle's edge (7 to 9 % of the radius) where the image is cut off square. Where the engine has cut a disc at the edge of the view and moved its texture corners to match, the fan is laid out for the whole disc and clipped to the rectangle.

The engine still decides where the discs are, how large, how bright and for how long. With Effects at Original the hook declines and the engine's own sprites are drawn. The trace counts each disc redrawn under `flares`.

<a id="flare-cost"></a>
**What a disc costs, and how it is built (15 December 2026).** The lens flare is the dearest thing in this work for its size on screen, because the engine draws it again every frame for as long as a bright glow is in view and a disc is many triangles: 13 for each side, so 208 at 16 sides and 832 at 64. On the IR missile's route one missile's flight redrew 1,395 discs with 738 triangles each on average, 1.03 million of the 1.83 million triangles the module drew on that route.

- **The first form** worked out the four corners of every piece of every band from eight sines and cosines (about 3,600 a disc at 64 sides) and gave each triangle three vertices of its own (2,496 a disc). The [frame-time comparison](#performance-flight) with the installed player showed the Firestreak's part of the timing route 0.56 ms a frame dearer at Low; flown again with Graphics Setup's Lensflare off, when the engine draws no disc and the module redraws none, 0.17 ms. So the discs were about 0.4 ms of each frame there.
- **Now** the unit circle at the rings' two phases is kept in a table for each number of sides (16 to 64, even: 25 tables of 65 points, 26 KB, each filled the first time a disc of that size is drawn), and a whole disc is eight rings of points shared by the triangles around them: 520 vertices at 64 sides for the same 832 triangles in the same order. A disc that the engine cut at the edge of the view still gives each clipped triangle its own vertices, from the same table.
- **The triangles are the same to the last bit.** The kit's `flare_same.sh` builds the test file with a second `main` that hands the hook 20,000 packets (all four images; small, large, off-square, and nearly a third of them cut on one to four sides) and writes every triangle drawn, vertex by vertex in draw order (position, depth, w and colour), once against the source before the change and once against the source after it, with the players' own compiler flags. The two files are byte for byte the same on x86-64 and on i686, and the same on both architectures: 11.2 million triangles, 672,227,080 bytes, SHA-256 `e3b26478a583ec32…`. The test adds the vertex and triangle counts of a whole disc ([testing guide](TESTING.md#weapon-fx-flight)).
- **What it saved, and what is left.** The Firestreak's part of the timing route went from 0.73 ms over Original to 0.53 ms at Low and from 0.71 to 0.53 ms at Medium ([tables](#performance-flight)). About 0.2 ms a frame of lens flare remains there. What is left is the triangles themselves on their way through the renderer's packet path, which every mesh of the module pays alike; fewer sides or fewer rings would change the picture, so nothing more was taken out ([limits](#limits)).

<a id="crowd"></a>
**Bursts close in front.** A Starburst's eight submunitions burst a short way apart within about half a second, each with a flash, a burst dome and fireballs. Far off, those meshes match the original closely. A short way in front of the camera they did not: the original's flat sprites stand in the ground and are cut off by it, and its dome is a thin ragged cloud, while the meshes stand whole and lie over one another as a solid white ball several hundred pixels across ([limits](#limits), [third video](#video-missiles)). Two rules now apply, both only while the effect is large on the screen: not at all while its half-width is under 5 % of the screen's height, in full from 18 %, and smoothly between (`crowd_weight()`). Bursts on a distant wall are therefore untouched.

- **A share among neighbours.** Each frame the module lists the flashes and burst domes it draws, with their place and reach (`hit`, up to 64, kept for one frame). A flash that stands within 0.8 of the summed reaches of other flashes, or a dome among other domes, keeps 1/n of its light where n is the number standing together, so a group gives what one alone would. The count comes from the frame before, so every member of a group gets the same share; on the frame a group appears it comes from those drawn before it in that frame. The layers a flash has beyond the original's (its soft burst and star flare) are multiplied by the share once more. A fireball standing among several flashes keeps the share on its added layers only (blast, star and pops or tongues); the billows fitted to the original are never dimmed.
- **A Starburst's burst keeps 0.35 of its flash and dome** on top of that share (`BURST_CLOSE`). A burst dome (`GpHazebom`) is always a Starburst's. Its flash is the same shape as a rocket's, so it is known by its company: the engine drew a submunition's blue bolt within 24,000 units of the place a frame before (`BOLT_REACH`; each carried blue bolt is listed for this), or a burst dome stands with it. A flash with neither, such as a rocket's or another missile's, is whole however close it is.

The figures behind 0.35: on the route that bursts a Starburst on the pad close in front, the earlier version gave 1.45 to 1.7 times the light the original adds over the capture before the bursts, with about twice as many pixels at full white; with the flashes and domes at a quarter, light and white area both came out near the original's or under it. 0.35 leaves the burst somewhat brighter than the original, as every other effect is ([validation](#validation-flight)). The first form of the share (n together giving what 1 + 1/2 + … + 1/n alone would) changed almost nothing, because the bursts arrive two to five at a time rather than eight at once and a single flash that close already fills its part of the screen with white.

<a id="bombs"></a>
### What falls: BOMBLETS, BMB-1000 and BMB-500 (16 December 2026)

The next rows of the weapons editor after ROCKETS are BOMBLETS, FOAM, BMB-1000 and BMB-500. The brief for them (mimic, 15 December 2026) asked for the pattern of the six finished weapons and, in so many words, that the result be striking at the first attempt: twice before, the first version had been "a subtle enhancement" and had to be strengthened afterwards. It set targets for the light each phase of an effect adds, measured against the original ([targets and results](#bomb-targets)), asked that the whole life of an effect be treated as the job (release, fall, impact and aftermath), and kept the rule that the engine decides when, where, how large and how long, in the original's own colours. [FOAM](#foam) turned out to be no weapon at all. The other three are things that fall, and they share most of their machinery.

**What the original shows.**

| Weapon | Falling | Impact |
| --- | --- | --- |
| BOMBLETS | A small dark body, `GpBmbClstr`, with no glow and no trail: between the puff at its release (`GpHazeexp`) and its burst the original shows a speck | A large blue-grey haze (`GpHazebom`, the Starburst's burst haze, from scale 1,100) with one fireball (`GpKlm`) in it. The haze is a flat quad the engine lays on the surface: over a street it is a bright blue-white disc with the fire inside it; on the landing pad and on flat roofs it is sorted behind the surface and only the fire shows ([finding](#bomblet-pad)) |
| BMB-500 | A missile's body (`GpMisIr`) at scale 128 with the IR missile's red-gold engine glow (`GpGlowmaa`) at scale 128, which never changes. A steady round red glow falling at 15.6 units a millisecond, with nothing behind it | The large impact haze (`GpHazemaa`, the cannon hit's dome, from scale 1,100, gone in 1.1 s), the growing fire cloud (`GpFbmbx`), four fireballs that run out along the ground from 1,000 to 7,360 units in 0.96 s, more that rise in a column, and one shock ring that rises |
| BMB-1000 | The same body at scale 196 with the Firestreak's blue glow (`GpGlowmst`) at scale 212. A steady round blue-white glow, falling at the same speed | The same haze (gone in 1.5 s), eight fireballs that run out from 1,835 to 14,680 units in 1.06 s, a column that rises 14,700 units, six shock rings stacked on one another, and a white flash over the whole view that the engine itself draws at every level |

A 500 kg bomb releases while Fire is held, about one every 400 ms; the 1000 kg bomb releases one for a press of Fire and no second one within 2.25 s (holding Fire for 3 s released one); bomblets leave in a stream, sixteen in 1.2 s. From 40 m a bomb lands about 1.4 s after its release.

**Following something that falls.** A bomblet is followed by its body's model and a bomb by its glow's model, in the record a [missile in flight](#flight) has (`missile_track()`), marked with what it is (`fall`: bomblet, 500 kg or 1000 kg). `fall()` in [weapon_fx.c](../src/render/weapon_fx.c) is then called every frame the engine draws it and does four things, with figures from one table (`falls[]`):

| | BOMBLETS | BMB-500 | BMB-1000 |
| --- | --- | --- | --- |
| **Thread**: the path stays behind it, through the [lingering trail](#lingering-trail)'s points, cooling for | 0.45 s, from orange (88 of 255 in the fire colours) | 1.1 s, from 185 of 255 of its glow's red-gold | 1.7 s, from 165 of 255 of its glow's blue |
| **Sparks shed**, one about every | 105 ms | 100 ms, thrown 2.6 times as far | 70 ms, thrown 2.6 times as far |
| **Sparks out of the release puff**, thrown down and outward once, as the charge that pushed it out (`spawn_eject()`) | 5 | 7 | 10 |
| **Light on the surroundings** (Medium, [cast light](#cast-light)): reach and strength | 8,500 units, 0.07, flickering | 15,000 units, 0.2, beating with the glow | 24,000 units, 0.25, beating with the glow |

A thread's points have a life and a starting heat of their own (`fall_point()`), where a missile's all share 2.6 s. The thread, the sparks and the light are in the falling thing's own colour.

**A bomblet's fuse.** The engine still draws the bomblet's body, which is never held back. Over it the module draws a small burning fuse (`bomblet_after()`): the round layer, the star and the halo of the `mote` mesh in the engine glow's red-gold, about 300 units in radius, 380 units behind the body on its path. The glow breathes and the star spits, unevenly, on the game clock. This is the one thing in this work that the original has no shape for; it is kept as small as a bomblet is, in the colour of the game's own engine glows, and is what makes a falling bomblet visible at all.

**A bomblet's burst.** The burst haze is the Starburst's, so it is known by its company, as the Starburst's flash is: a burst haze within 5,200 units of a bomblet that was seen a moment ago is a bomblet's (`bomb_near()`); any other is a Starburst's and is treated as [before](#crowd).

- **The dome** that stands for the haze keeps 1.25 of its light while it is small on the screen and 0.9 where it is large (`BOMBLET_DOME`, `BOMBLET_DOME_CLOSE`; from 12 % to 45 % of the screen's height, `bomblet_weight()`), and bursts that stand together share it by the [crowd rule](#crowd). A Starburst's dome close in keeps 0.35; a bomblet's keeps far more because the original's haze over a street is a bright disc.
- **The fireball**'s layers beyond the original's frames (its blast, star and pops) are whole at a distance and keep 0.3 close in; its cast light is half a rocket's, shared among the cluster.
- **Debris** (`spawn_bomblet()`): sixteen sparks, nine of them thrown low along the ground and seven up, and six embers lobbed up to fall back, all in the fire's colours.
- **A ripple**: the first burst of a cluster sends one ring out along the surface in the haze's own blue-grey, from 0.3 to 1.35 of the burst's radius in 0.6 s, with a soft band behind its edge. Large on the screen its edge is taken back by three quarters, so it does not draw a hard line across the view.
- **What is left**: each spot keeps one scorch, a disc on the surface that cools for 3 s, with four small flames on it that rise a little and gutter out over two to three and a half seconds. Bursts that land on one spot share one scorch.
- **The fire's glow on the surface** (`spawn_bomblet_glow()`): one for the cluster, as the ripple is. It starts 0.35 s after the first burst, comes up in amber as the blue haze fades, reaches 1.1 times a burst's radius and is gone 1.15 s later. This is where the original shows least: its haze simply shrinks away and the street is dark again. The glow is a disc lying on the surface, lifted off it as a hot spot is. Two earlier forms were dropped: a glow for every burst spot added up to one large yellow-white disc that outshone the burst, and a disc facing the viewer was cut by the street in a straight line. Large on the screen it is taken back with the dome (`bomblet_weight()`).

<a id="bomblet-pad"></a>
**The original's haze on the pad (a finding, not changed).** Dropped on Mission 1's landing pad, the original's bomblet bursts show only their fire: the blue-white haze is missing. Over the street beside the pad the same bursts show it in full. The haze is a flat quad lying on the surface, and on the pad and on flat roofs the engine sorts it behind the surface. That is the original's own behaviour at every level, seen with Effects at Original on the installed players. At Low and Medium the dome is a mesh and stands on the pad as it does on the street. The street is therefore the place to compare bomblets with the original, and the capture routes drop them there (`xs-…`); one route keeps the pad (`xb-side`).

**A bomb's light.** The engine draws a bomb's glow as it draws a missile's engine, and the installed version therefore drew a bomb as a missile: a jet with a plume, kite-shaped sparks, a strong travelling light and white-out under the nose camera ([figures](#validation-bombs)). A bomb is told from a missile by its glow's scale: no missile carries the red-gold glow at 128 or the blue one at 212 (theirs are 8, 32, 44, 96 and 132; `bomb_kind()`). It is drawn as what the original shows, a round light, from the `mote` mesh's round layer and halo in the glow's own colours, and given a life of its own:

- **It beats** (`bomb_beat()`): 2.6 times a second for the 500 kg bomb and 1.7 times for the 1000 kg bomb as it is released, and faster the longer it falls (twice as fast after 2.4 s). On the beat the glow is at the original's level and the halo at 1.3; between beats the glow sinks to 0.85 and the halo to 0.7. The glow is never brighter than the original's: the added light is the halo's, in the glow's own colour.
- **The throb**: on each beat a second halo leaves the light, grows to 2.6 times its size and fades from 0.65.
- **Thread, sparks, puff and light** as in the table above. The first version of the sparks was larger and read as flat blue kites close to the camera; they were made smaller and thrown further instead, and right at the camera they are held to a fine line ([close to the camera](#bomb-close)).
- The first idea for the beat, a star glint crossing the glow, looked like another game's effect and was taken out before anything was measured.

**A bomb's blast.** A missile's explosion begins with the same large haze as a bomb's, so the haze is followed from its first frame (`blast_seen()`): it shrinks evenly, by 1.375 of scale a millisecond for a missile, 1.0 for a 500 kg bomb and 0.733 for a 1000 kg bomb, and 40 ms after it appears how much is gone says whose it is. A missile's starts nothing new. A bomb's starts its blast (`spawn_bomb()`, with figures from `bombs[]`):

| | BMB-500 | BMB-1000 |
| --- | --- | --- |
| Reach: how far its fire runs along the ground | 7,400 units | 14,700 units |
| A fan of debris thrown low along the surface · debris lobbed up · embers thrown high that rain back for seconds | 32 · 10 · 12 | 44 · 14 · 18 |
| A scorch on the surface, cooling for | 3.0 s | 3.6 s |
| Hot patches around it · fires near the middle | 3 · 3 | 5 · 5 |
| One glow in the air over the scorch, fading in 1.7 s (large on the screen it lies on the surface: [close to the camera](#bomb-close)), as large as | the reach | half the reach |
| A ripple along the surface in the haze's blue-grey | One, from a quarter to one and a half times the reach in 0.65 s | None: its six shock rings already are that |

- **The fireballs belong to the blast.** A fireball within 17,000 units and 1.3 s of a bomb's haze is marked as that blast's (`blast_near()`). It starts no explosion of its own (the installed version gave every one of the twelve or more its own embers and afterglow, which lay over one another as an orange patch), the blast's fireballs share one light among them, and close in their added layers are taken back.
- **Fires along the ground.** This is where the original shows least: its fire runs out along the ground in four or eight lines and is gone, and a second later nothing marks the place. Each fireball of a blast that runs outward along the surface now leaves small fires burning behind it (`blast_fire()`): one about every 240 ms (130 to 350 ms apart, so that they do not stand in a regular row), a little to one side or the other, each a glow on the ground with a core and three tongues that flicker and lean, which burns down and gutters out in 1.3 to 3.1 s for the 500 kg bomb and 1.5 to 3.5 s for the 1000 kg bomb. The fires therefore stand along the lines the engine's own fire ran: a burning star around the crater, four-armed for the 500 kg bomb and eight-armed and twice as wide for the 1000 kg bomb. A fireball that rises in the column leaves none.
- **At Medium the scorch lights what is around it** in the fire's colour as it starts to cool (reach 1.1 times the blast's, fading over about a second), so the ground and the walls by the crater are lit after the flash has gone.
- **What tells the two bombs apart**, beyond size: the 500 kg bomb is red-gold, beats fast and ends in a four-armed star of fires with one ripple and a wide glow over it; the 1000 kg bomb is blue-white, beats slowly, leaves a longer thread, and ends in the engine's white flash and six rings with an eight-armed star twice as wide that burns longer.

<a id="bomb-close"></a>
**Close to the camera.** From the nose view a bomb is released right under the lens, and what is made to be seen from a distance fills the picture there. Eight rules keep the close view at the original's light and free of hard shapes, each only while the thing is large on the screen:

| Rule | What it does |
| --- | --- |
| **No halo, no throb** | A bomb's light that is large on the screen (from 5 % to 18 % of the screen's height, the [crowd rule](#crowd)'s measure) loses 0.9 of its halo (the 500 kg bomb 0.6: the original's red glow is a wide ball there) and a tenth of its glow, and has no throb |
| **The glow seen from inside** | The camera starts inside a bomb's glow and passes out through it. On the frames in which the near plane cut the glow's shell, one flat triangle with a hard edge crossed the picture. Until the camera is 1.3 radii from the glow's centre (`SHELL_CLEAR`) the glow is now drawn as a larger shell that keeps the camera at 0.7 of its radius (`SHELL_INSIDE`), and that shell is shaded as the glow of its true size: each point takes the colour the glow has along that line of sight, and where the line of sight misses the glow the shell is dark. The picture on the way out through the shell is the one from just outside it, with no step |
| **Threads, sparks and flames fade** | A thread, a spark shed by a bomb, and a flame on the ground are faded out as they come to cover 5 % to 18 % of the screen's height (`near_keep()`), where they would cross the view as flat hard-edged triangles |
| **Shed sparks stay thin** | A spark that a falling bomb sheds, or that its release puff throws, is never wider on the screen than 0.35 % of the screen's height to either side of its middle (3.8 pixels at 1,080 lines; `thin()`). Right under the nose camera such a spark was a flat blue or red kite tens of pixels across with hard edges; it is a fine line now. At a distance a spark is narrower than that already and nothing changes. A blast's debris is not thinned |
| **The release puff** | A launch puff that is larger than half the screen's height loses its ignition, 0.6 of its heart and a quarter of its cloud, from 20 % of the screen's height on (`puff_weight()`). Under that, which is every launch seen from outside the craft, nothing changes. Without it the puff of each release flooded the nose view with yellow-white where the original shows a thin orange cloud |
| **A blast's added layers** | The layers a blast's fireballs have beyond the original's frames keep a share that falls with their size on the screen and with how many stand together |
| **A blast's shock rings are soft** | Seen from the nose camera above a blast, its shock rings are hundreds of pixels across. The ring mesh's narrow bright edge and its fainter second ring, which are thin lines wherever a missile's ring is seen from, were thick hard white bands there, where the original's rings are soft translucent bands. A ring within 17,000 units and 2.6 s of a bomb's haze (`blast_near()`, `BLAST_RING_MS`) now loses 0.85 of its edge and of its second ring as its half-width grows from 8 % to 28 % of the screen's height (`ring_weight()`, `RING_EDGE_CLOSE`), and its soft band carries it instead, at 1.6 times its light (`RING_BAND_CLOSE`). A missile's ring, and a bomb's seen from further off, are unchanged |
| **A blast's glow lies on the street** | The glow a blast leaves in the air for 1.7 s is a disc that faces the viewer, so the ground cuts it through its middle. From a distance that cut is the ground's own line under a glow that stands on it. From the nose camera, looking down on a glow several hundred pixels across, it was a hard straight edge across the street with orange on one side and nothing on the other. As the glow's radius grows from 8 % to 28 % of the screen's height (`ring_weight()`, the rings' measure) it now changes into a disc that lies on the surface, lifted off it as a hot spot is, at 0.6 of its light because none of it is hidden there (`BLAST_GLOW_FLAT`; the particle's `soft` flag 2, in `aftermath()`). Small on the screen it stands as before. **A second glow needed the same rule.** A blast is only known 40 ms after its haze appears, and a fireball of it that the engine draws in that time has already started an explosion of its own, as a missile's hit does: twelve embers and a glow that faces the viewer. The embers are the blast's as well. The glow is handed to the blast when it becomes known (`blast_adopt()`: any such glow started within 17,000 units from 100 ms before the haze appeared), and from then on lies on the surface with the blast's own |

The glow rule is in `emit()`, which shades every layer; it applies to a bomb's glow only (`fx.wide_shell`). A camera passing through any other glow's shell can still show the triangle, a missile's shock ring that is large on the screen still has its hard edge, and the glow a missile's hit leaves still faces the viewer ([limits](#limits)).

Three of the eight were found in the stills of builds that had already passed their tests and flights, and each cost another round of checks: the kite-shaped sparks, then the hard rings, then the glow cut by the street ([builds](#validation-bombs)). The last of them took two rounds: the fifth build laid the blast's own glow on the street, and its stills, enlarged and brightened, still showed a fainter straight edge, which a build that coloured each kind of glow traced to the first fireball's. No light figure shows a hard edge; the stills from close in front do, looked at at full size. Each of the four finds now has a case in the [test](TESTING.md#weapon-fx-bombs).

<a id="bomb-targets"></a>
### Targets and results: light by phase (16 December 2026)

The brief set a target for each phase of an effect and asked for the result for each weapon, phase and view. The measure is the one the earlier weapons were judged by: the light a flight adds over a flight of the same route that drops nothing, summed over the captures of a phase and divided by what Original adds there (`phases.py` in the kit; captures are 100 ms apart). Full white is the area of pixels with every channel at 250 or more, added over the no-fire flight.

| Phase | Target |
| --- | --- |
| Falling or in flight | 1.5 to 2.0 times the original's light; under 1.4 is unfinished; stay under the cannon tracer's 2.2 |
| Impact and explosion at a distance | 1.2 to 1.4 times, gained from structure (debris, sparks, shock, tongues, afterglow), not from more white |
| Close in front | No more than 1.3 times the light and no more than 1.5 times the original's full-white area; many bursts together judged as a group |
| Aftermath | No ratio: clearly visible for one to three seconds and then gone |

**Results**, from the final build's flights at 1920 × 1080 ([validation](#validation-bombs)). The installed version, which draws these weapons with the six earlier weapons' rules, is given beside them: it is the plain replacement this work started from.

| Weapon, view | Phase | Original adds | Low | Medium | Installed version, Low / Medium | Full white: Original, then Low / Medium | Installed |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **BMB-1000, from behind** | Falling (1.4 s) | 64.2 M | 1.51 | 1.61 | 2.15 / 3.39 | 4,466 px; 1.66× / 1.67× | 4.90× / 5.68× |
|  | Blast (1.4 s) | 6,544.8 M | 1.01 | 1.01 | 1.01 / 1.02 | 1,339,093 px; 1.03× / 1.05× | 1.01× / 1.05× |
|  | Blast dying (0.6 s) | 93.0 M | 1.57 | 1.68 | 1.50 / 1.52 | 3,466 px; 0.87× / 1.09× | 0.81× / 0.82× |
|  | Aftermath (2.8 s) | 52.6 M | 2.31 | 3.02 | 1.75 / 1.75 | 767 px; 767 / 785 px | 767 / 767 px |
| **BMB-1000, from the side** | Falling (1.4 s) | 17.1 M | 1.76 | 1.87 | 1.82 / 3.74 | 1,444 px; 2,074 / 2,096 px | 6,229 / 7,231 px |
|  | Blast (1.4 s) | 6,974.7 M | 1.01 | 1.01 | 1.00 / 1.01 | 2,424,708 px; 1.01× / 1.02× | 1.00× / 1.02× |
|  | Blast dying (0.6 s) | 136.3 M | 1.21 | 1.23 | 1.14 / 1.14 | 1,164 px; 1,671 / 1,812 px | 1,247 / 1,245 px |
|  | Aftermath (2.8 s) | 447.8 M | 1.06 | 1.07 | 1.02 / 1.02 | 23 px; 157 / 311 px | 337 / 337 px |
| **BMB-1000, nose view** | Falling (1.4 s) | 2,894.3 M | 1.15 | 1.16 | 1.40 / 1.49 | 48,384 px; 0.29× / 0.30× | 17.93× / 18.94× |
|  | Blast (1.4 s) | 8,085.9 M | 1.04 | 1.05 | 1.04 / 1.06 | 2,828,811 px; 0.96× / 1.04× | 0.92× / 1.14× |
|  | Its rings (0.8 s) | 2,180.5 M | 1.11 | 1.12 | 1.09 / 1.11 | 572,672 px; 0.79× / 0.82× | 0.76× / 0.83× |
|  | Blast dying (0.6 s) | 479.4 M | 1.59 | 1.61 | 1.48 / 1.48 | 19,137 px; 0.10× / 0.10× | 0.99× / 0.99× |
|  | Aftermath (2.8 s) | 96.6 M | 5.35 | 5.44 | 2.81 / 2.81 | 8 px; 29 / 30 px | 8 / 8 px |
| **BMB-500, from behind** | Falling (1.4 s) | 29.4 M | 1.68 | 1.71 | 1.72 / 2.54 | 8,384 px; 1.53× / 1.55× | 1.74× / 1.98× |
|  | Blast (2.0 s) | 898.3 M | 1.17 | 1.26 | 1.31 / 1.66 | 501,430 px; 0.99× / 1.05× | 1.09× / 1.20× |
|  | Aftermath (2.7 s) | 195.5 M | 1.15 | 1.15 | 1.37 / 1.37 | 1,459 px; 1,331 / 1,331 px | 3,397 / 3,397 px |
| **BMB-500, from the side** | Falling (1.4 s) | 12.6 M | 1.51 | 1.53 | 1.47 / 2.33 | 1,162 px; 1,865 / 1,888 px | 2,350 / 2,708 px |
|  | Blast (2.0 s) | 661.9 M | 1.18 | 1.23 | 1.18 / 1.45 | 178,644 px; 1.23× / 1.30× | 1.16× / 1.29× |
|  | Aftermath (2.7 s) | 678.5 M | 1.08 | 1.08 | 1.11 / 1.11 | 6,016 px; 0.08× / 0.12× | 0.09× / 0.12× |
| **BMB-500, nose view** | Falling (1.4 s) | 871.6 M | 1.10 | 1.10 | 1.51 / 1.60 | 2 px; 2,695 / 2,369 px | 44,379 / 60,177 px |
|  | Blast (2.0 s) | 3,104.3 M | 1.10 | 1.16 | 1.27 / 1.45 | 1,633,701 px; 0.81× / 0.90× | 0.94× / 1.03× |
|  | Its rings (1.0 s) | 1,890.8 M | 1.01 | 1.06 | 1.16 / 1.26 | 974,046 px; 0.64× / 0.74× | 0.80× / 0.86× |
|  | Aftermath (2.7 s) | 183.6 M | 1.57 | 1.48 | 1.95 / 1.95 | 9 px; 17 / 51 px | 9 / 9 px |
| **BOMBLETS, from behind** | Release (0.4 s) | 2.4 M | 0.88 | 1.12 | 0.87 / 0.97 | 563 px; 588 / 708 px | 340 / 399 px |
|  | Falling (0.2 s) | 0.1 M | 1.29 | 12.58 | 1.00 / 1.00 | 38 px; 147 / 193 px | 38 / 38 px |
|  | Bursts (1.1 s) | 475.3 M | 1.08 | 1.16 | 0.86 / 1.12 | 579,989 px; 0.97× / 0.99× | 0.47× / 0.57× |
|  | Bursts dying (0.6 s) | 173.4 M | 0.96 | 1.02 | 1.04 / 1.24 | 210,806 px; 0.95× / 0.97× | 0.41× / 0.48× |
|  | Aftermath (1.4 s) | 161.7 M | 1.08 | 1.08 | 1.25 / 1.25 | −591 px; −587 / −587 px | 1,669 / 1,669 px |
| **BOMBLETS, from the side** | Release (0.4 s) | 0.7 M | 2.34 | 2.72 | 2.11 / 2.40 | −2 px; 71 / 86 px | −2 / 2 px |
|  | Falling (0.2 s) | 0.1 M | 2.79 | 4.84 | 1.00 / 1.00 | −32 px; 112 / 183 px | −32 / −32 px |
|  | Bursts (1.1 s) | 190.1 M | 1.33 | 1.41 | 0.85 / 1.14 | 129,352 px; 1.14× / 1.18× | 0.92× / 0.99× |
|  | Bursts dying (0.6 s) | 76.3 M | 1.57 | 1.63 | 1.06 / 1.36 | 63,129 px; 1.11× / 1.11× | 1.09× / 1.13× |
|  | Aftermath (1.4 s) | 64.3 M | 1.49 | 1.47 | 1.09 / 1.09 | 383 px; 4,173 / 3,995 px | 1,215 / 1,228 px |
| **BOMBLETS, close in front, from 10 m** | Release and bursts as one group (1.7 s) | 1,886.4 M | 1.25 | 1.30 | 0.99 / 1.16 | 1,077,599 px; 1.08× / 1.13× | 0.42× / 0.49× |
|  | Aftermath (1.4 s) | 94.5 M | 1.08 | 1.08 | 1.06 / 1.06 | 498 px; 2,536 / 2,536 px | 874 / 874 px |
| **BOMBLETS on the pad, from the side** | Release (0.4 s) | 1.4 M | 1.55 | 1.73 | 1.18 / 1.33 | 268 px; 413 / 486 px | 277 / 350 px |
|  | Bursts (1.1 s) | 85.0 M | 3.70 | 3.81 | 2.66 / 3.05 | 44,257 px; 5.41× / 5.47× | 3.79× / 4.01× |
|  | Aftermath (1.4 s) | 82.5 M | 1.22 | 1.18 | 1.28 / 1.29 | 140 px; 7,424 / 6,408 px | 8,653 / 8,738 px |

A negative area means the effect covers white that the no-fire picture has (the craft's own engine glows).

**Read against the targets:**

- **Falling.** Both bombs are inside the band from behind and from the side: 1.51 to 1.87 times. The installed version reaches 1.5 to 3.7 times, because it draws a bomb as a missile's engine with a missile's travelling light; the figure here comes from the beat, the halo, the thread and the sparks. A bomblet falls for 0.2 s from 20 m and the original adds next to nothing there (0.1 million against hundreds for a burst), so its ratio means little; what matters is that the fuse makes it visible at all.
- **Falling, from the nose camera.** 1.15 and 1.10 times the light. The 1000 kg bomb shows 0.3 of the original's full-white area there, where the installed version shows 18 times it; the 500 kg bomb about 2,400 to 2,700 white pixels (0.13 % of the picture) where the installed version shows 44,000 to 60,000 and the original 2.
- **A 500 kg bomb's blast at a distance:** 1.17 to 1.18 times at Low and 1.23 to 1.26 at Medium. Medium is inside the band; **Low sits just under its lower edge.** The gain is the debris fan, the embers, the ripple and the fires, with the full-white area at 0.99 to 1.30 of the original's. Low was left there: what Medium has over it is the glare and the scorch's cast light, which Low cannot have, and raising the fireballs' own light instead would add the white the brief asked not to add.
- **A 1000 kg bomb's blast: 1.01 times, and it cannot be more.** For nine captures the engine's own flash fills the view with white at every level. As it clears, the dying blast is at 1.57 to 1.68 times from behind and 1.21 to 1.23 from the side.
- **Bomblets' bursts** from the side: 1.33 times at Low and 1.41 at Medium, at or just over the band's upper edge, with the full-white area at 1.14 to 1.18; while the bursts die away, 1.57 to 1.63, which is the amber glow where the original's haze simply shrinks. **From behind they measure 1.08 and 1.16**, under the band: dropped from 20 m they burst right under the camera, half hidden by the craft and cut by the screen's lower edge, so the dome is held to the original's light as a close view is (full white 0.97 to 0.99).
- **Close in front.** Every blast and burst is within the limits: a 1000 kg blast from the nose camera 1.04 to 1.05 times the light and 0.96 to 1.04 of the full-white area, its rings 1.11 to 1.12 and 0.79 to 0.82; a 500 kg blast 1.10 to 1.16 and 0.81 to 0.90; a stream of bomblets bursting 10 m below the craft, as a group, 1.25 times at Low and 1.30 at Medium with 1.08 to 1.13 of the full-white area. Medium is at the limit there.
- **Aftermath.** Measured as the captures in which Low still adds clearly more than Original: a 1000 kg bomb's fires, embers and scorch show for 1.5 to 2 s after the original's explosion has ended and are gone 3.8 s after the hit; a 500 kg bomb's for about 1.6 s; a bomblet cluster's glow and flames for 1.0 to 1.3 s after the bursts. The ratios in the table are large where the original shows nothing (5.4 times from the nose camera over a 1000 kg bomb's crater) and are not a target.
- **On the pad** the bursts add 3.7 to 3.8 times the original's light, because the original's haze is [hidden there](#bomblet-pad). That is the original's fault and was not chased.
- **A single flight's aftermath figure moves with the engine.** From behind, the 1000 kg bomb's aftermath reads 2.31 at Low and 3.02 at Medium. That is not the levels: where the engine's fireballs ran in that flight put a line of fires nearer the camera. The fourth build's flights gave 2.32 and 2.35.

**Side by side, in stills.** Before each weapon was called done, Original, the installed version and this work were set side by side from behind, from the side and close in front, at the fall, the hit, the dying blast and a second later (`sheets/final3-…` in the kit). The question the brief asked was whether the difference to Original would be called subtle. It would not: a falling bomb is a beating light with a thread where the original shows a steady glow, a bomblet has a fuse where the original shows a speck, every hit throws sparks and embers, and a second after each hit there are fires on the ground where the original's street is dark again. Close in front the picture stays at the original's brightness, which is the one place where the difference is meant to be small.

<a id="foam"></a>
### FOAM: nothing to draw (15 December 2026)

FOAM is the editor's row between BOMBLETS and BMB-1000, and the brief for this work asked what the game means it to look like before anything was made brighter. What was found is that the game never draws it: FOAM is a name left in the program, without a projectile, and firing it stops the game. There is therefore no FOAM effect at any level, and nothing was built.

- **No mission issues it.** In each of the campaign's 35 missions the level chooser was used to start the mission, the weapons editor was opened and FOAM was given eight rounds. In every one the row then showed 8, so each starts with none. *(Until later on 16 December 2026 this read "in the 34 missions that started" and said that Mission 21 did not start. It does start: it opens in the air under fire with no launch sequence, and an idle craft is destroyed about twenty seconds in, shield 100 to 5 in the first nine. The scan's route was waiting for a launch sequence the whole time. A route that pauses at once, `routes/foam3-m21.txt`, showed the editor there: Mission 21 carries the Cannon, the four missiles, a beacon, the laser and a wingman, and FOAM 0.)*
- **Firing it ends the game.** In all 34 missions where it was fired the flight stopped with a segmentation fault as FOAM was fired. In Mission 21 the craft was destroyed before the selection reached FOAM, so it was not fired there. The fault is in the engine routine that places a fired projectile's model (`sub_00479EAC`), called with no model: the routine that creates a projectile (`sub_0046DBD0`) builds the model from a resource handle in the weapon's parameters, and FOAM's is never loaded. Every other row that was fired in the same flights (the weapons that mission issues, on the way to FOAM in the selection order) fired normally.
- **What the data holds.** The name `FOAM` in the short weapon names the HUD shows (`CANNON`, `MIS-IR`, … `BOMBLETS`, `FOAM`, `BMB-1000`, …), with no entry among the long names (`INFRA RED`, `HYPER VELOCITY`, `FIRESTREAK`, `STARBURST`, `1000KG BOMB`, `500KG BOMB`, `BEACON`, …); and two sounds, `FOAMHITS` and `FOAMRLES`, one copy each. Both are ordinary sounds in the effects table (`RDA SFX`, entries `WAV FOAMRLES` and `WAV FOAMHITS`): 22,050 Hz, mono, 16 bits, 0.24 s for the release and 0.95 s for the hit. The `VAG` entries beside them are 16-byte stubs with no sound of their own. On 16 December 2026 mimic asked for them: the kit's `foam_sounds.py` writes both as they are stored, with the project's own readers ([audit_campaign.py](../scripts/audit_campaign.py)) and without changing the game data, into `foam-sounds/` in the kit, and copies are kept outside the repository, outside the repository. They are the disc's data and are not published. Nobody has described here what they sound like; no program in the checks plays them. No shape in any archive has "foam" in its name, and trace level 4 in the flights named no shape for it, because none is drawn before the fault.
- **Outside the game.** A search of what is written about the game (the walkthroughs' weapon lists and the encyclopedia entry; two detailed guides could not be opened) found the weapons this guide knows and no mention of a foam weapon.

So FOAM reads as a weapon that was planned (a name, a release sound and a hit sound) and never finished. Its name and sounds suggest something sprayed or dropped that is not fire; nothing in the data says what it would have looked like, and inventing a look for it would not be the original's.

How it was checked, in the kit: `scan_foam2.sh PLAYER MISSION…` writes a route for each mission with `mkbomb.py … level=N select=0`, arms FOAM, then taps Weapon_Select_Up seven times, with a capture of the selected weapon, 0.6 s of fire and another capture after each tap, and prints whether the flight survived and at which step it stopped (`foam2-scan.txt`, `foam2b-scan.txt`, `foam2c-scan.txt`). The weapon selection runs backwards from the last armed row of the editor's list, so the number of taps that reaches FOAM differs from mission to mission; firing after every tap covers them all. In Mission 25 the 1000 kg bomb destroyed the craft before FOAM was reached, so it was flown again with five taps and no fire before them. The flights used the installed x86-64 player at Original, each with a private home, settings file and saves.

**Not this work's, and not changed:** the weapons editor arms FOAM like any other row, and the game then ends as soon as it is selected and fired. A guard in the editor (the row greyed out) or in the launch path would be a small follow-up ([limits](#limits)).

<a id="laser"></a>
### LASER (16 December 2026; installed at 13:36)

The LASER is the editor's row after PLASMA and the first of the [remaining rows](#remaining-rows) by what a player sees of it: a main gun of later missions (Mission 21 carries 99). Its look was designed on one model and every value was decided there; the build, the checks, the frame time, the video and this section were done afterwards on another, without changing a value ([handoff (reference)](HISTORICAL-REFERENCES.md#ref-7322db77ba7d)). **State on 16 December 2026: built for both architectures and checked with tests and scripted flights; not installed, not committed, and nobody has played it** *(installed at 13:36 the same day and committed: [record (reference)](HISTORICAL-REFERENCES.md#ref-fa47c1f2a370))*.

**What the original shows.** Measured from Original flights with the level-2 trace (the kit's `laser_trace.py`):

| Part | Shape | What the engine does with it |
| --- | --- | --- |
| Bolt | `GpNewLaser` (1,683 bytes, 51 archive copies, texture `glo01`): ten discs, the same geometry as the hypervelocity and Starburst bolts | One bolt every 105 ms (9.5 a second) from two guns in turn, 2,705 units apart, straight at 273.4 units a millisecond. Drawn on its own at scale 256 with its Z axis along its flight. It first appears centred on its gun, about 1,800 units ahead of the craft's engine glows; the original draws nothing at the gun |
| Hit haze | `GpHazemag` (211 bytes, 51 copies, texture `lasglow`): a flat quad on the surface | Scale 1,100 (half-width 8,478 units), shrinking evenly to 47 over 1,596 ms |
| Impact spike | `GpSpike1`, the cannon's pink-white spike | Scale 400 to 27 in 294 ms at the haze's origin, drawn after the haze in the same frame |
| Thrown bits | Four `GpPart2`, the Firestreak's thrown bits | Scale 96 to 21 in 595 ms, starting 12 to 82 units from the haze |

Fired on the pad right at the start of a mission the stream stops after 7 bolts; after 5 s a 1.2 s hold gives all 12. Until this work the bolt and the haze drew as the original's sprites at every level, and the spike and the bits by the rules written for the cannon and the Firestreak ([what the probe found](#remaining-rows)).

**How a laser is recognised.** The bolt and the haze are one new catalogue kind, `LASER` (variant 0 the bolt, variant 1 the haze); only the laser draws them, and nothing else about a bolt is tested, so a laser fired by any craft is taken. The spike and the bits are shared with other weapons: they are the laser's only when a laser haze stands within 1,500 units of them (`LASER_COMPANY`) in the same or the previous frame. Otherwise they are drawn exactly as before. The cannon's spike is the other variant, `GpSpike2`, and has no haze, so the rule leaves it alone. Original draws none of what follows.

**The bolt in flight (Low and Medium).**

- **The mesh** is the existing `bolt` mesh in the engine glow's red-gold palette (`GP_FX_PALETTE_GLOW`, which is the bolt's own texture). No mesh was made or baked. Its layers against the bake: discs 1.0 (the original's), filament 1.5, sheath 1.8, aura 2.5, head 3.2 (`LASER_DISCS` to `LASER_HEAD`); the filament, aura and head flicker by up to 16 %. A shimmer runs out and back along it once every 300 ms over the first 35 % of the mesh's cooling (`LASER_SHIMMER_MS`, `LASER_COOL`).
- **The head glow**: one soft round disc facing the camera, radius 2,000 units, centred 8,100 units ahead of the bolt's centre, at 0.64 of the glow palette (red) with a gain of 2.0 (`LASER_ORB`, `LASER_ORB_AT`, `LASER_ORB_HEAT`, `LASER_ORB_GAIN`).
- **The afterimage** (`laser_threads()`): behind the tail, the stretch the bolt flew in the last 50 ms (13,650 units; the bolt is 16,356 long and the bolts of one gun follow 57,400 apart), as two ribbons: a hot line (half-width 220 units, starting at 0.9 of the palette, gold, gain 0.9) inside a soft band (half-width 700, starting at 0.68, red, gain 0.4). It runs on for 50 ms after the bolt strikes and never joins bolts into a beam (`LASER_THREAD_MS`, `LASER_LINE_*`, `LASER_GLOW_*`). A bolt slower than 60 units a millisecond leaves none.
- **The gun flare** (`spawn_muzzle()`): where a bolt is first seen, a soft disc of radius 1,400 units with an inner hot disc of 32 % of that, for 70 ms, gain 1.2, in the haze's palette (a particle of the new kind `P_GLINT`). Only for a bolt first seen inside the central 88 % of the screen (`LASER_FLARE_FRAME`), so a bolt that flies into view from the edge has none. There are no sparks at the gun: from the nose camera they read as stray red scratches.
- **At Medium** a light travels with each bolt: reach 10,000 units, level 0.6, red (`LASER_LIGHT_REACH`, `LASER_LIGHT_LEVEL`).
- **Close to the camera** the bolt follows the existing bolt rule (`bolt_close()`, the former arithmetic of the `BOLT` case moved into a function), the head glow and the afterimage fade by `near_keep()` and the afterimage is held to thin lines by `thin()`, the rules of [what falls](#bomb-close).
- Each bolt is followed in a record of its own (`laser_track()`, 64 records, `fx.lasers`): a model seen again on its line within 2,500 units (`LASER_SLACK`) is the same bolt; a reused model further off is a new one.

**The hit (Low and Medium)** (`spawn_laser_hit()`, and the `LASER` and `SPIKE` cases of `replace()`):

- **The haze** is the impact dome at the size of the engine's quad, in the haze texture's own colours, level 1.15 (`LASER_HAZE`). Those colours are a palette of the module's own, `PALETTE_LASER`, built at start by `own_palette()` from ten stops measured from `lasglow` (from black at the edge through dark and full red to (166, 43, 33), (204, 128, 57), (234, 200, 127) and (248, 232, 176) at the centre), with its copy for each Gamma Correction level built in `gamma_update()`.
- **The spike** is the cannon's gold spike mesh, its own four layers at 1.7 (`LASER_SPIKE`); its pop of light is drawn again in `PALETTE_LASER` at 1.0 (`LASER_POP`). Among n hits whose pops overlap (within 4,160 units) each keeps 1/n to the power 0.5, and a pop loses 70 % where it is large on the screen (`LASER_POP_SHARE`, `LASER_POP_CLOSE`).
- **Sparks**: 14 for each hit in `PALETTE_LASER`, half-width 0.06 of the hit's size (244 units), twice the cannon's speed, living 380 to 760 ms, thin and fading near the camera (`P_SPARK` particles; `LASER_SPARKS`, `LASER_SPARK_*`).
- **The scar**: one for each place struck; a hit within 1,300 units of a scar heats that scar instead (`LASER_SCAR_REACH`). Radius 0.55 of the hit's size (2,230 units), growing by 60 % at full heat; heat 0.8 after one hit and 0.07 more for each further hit, up to 1, so a stream held on one place turns it from dull red to gold; gain 2.5; three soft discs and five flickering embers. It cools for 3.4 s after its last hit, 1.8 s longer than the engine's haze lasts, and loses half its light where it is large on the screen (`LASER_SCAR*`, `LASER_EMBERS`; a `P_HOTSPOT` particle with `soft` 3). A scar stays where its first hit landed.
- **Drips**: two for each hit on a scar at heat 0.84 or more, which is from the second hit on one place on (`LASER_DRIPS`, `LASER_DRIP_HEAT`).
- **At Medium** the hit casts red light, reach 9,000 units for each unit of the spike's first size (14,060 units), level 1.5, shared as the pop is; a scar at full heat casts a light of reach 8,120 units and level 0.6 (`LASER_HIT_REACH`, `LASER_HIT_LIGHT`, `LASER_SCAR_LIGHT`, `LASER_SCAR_LIGHT_REACH`).
- **The thrown star bits** of a laser hit are the Firestreak's stars, with one more rule: the star loses 65 % where it is large on the screen, and the tail fades and stays thin near the camera (`LASER_BIT_CLOSE`).
- **No ripple.** A ring running out along the surface from each hit was tried in a tuning round. Its rings were hard thin circles at every distance, so it is not part of the design and its code is not in the source.

**What was added to the source.** [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) gained `GpNewLaser` and `GpHazemag` as the kind `LASER`; [weapon_fx_catalog.h (reference)](HISTORICAL-REFERENCES.md#ref-2656f52f7b4d) was regenerated with 1,503 entries, 102 of them `LASER`. [weapon_fx.c](../src/render/weapon_fx.c) (3,055 lines, 2,605 before) gained the 57 `LASER_*` constants with the design comment above them, the `laser` record and `fx.lasers[64]`, the particle kind `P_GLINT` (the gun flare), the scar flag (`soft` 3), `PALETTE_LASER` and its stops, the hit-list key `HIT_LASER_POP`, and the functions `own_palette()`, `laser_threads()`, `bolt_close()`, `laser_track()`, `spawn_muzzle()` and `spawn_laser_hit()`; `flight_reset()`, `gp_weapon_fx_configure()`, `gamma_update()`, `aftermath()`, `emit()` (which now reads its palette through `palette_table()`, moved above it) and `replace()` were extended. The `weapon-fx` test ([tests/weapon_fx.c](../tests/weapon_fx.c), 1,172 lines, 1,041 before) gained a laser block ([testing guide](TESTING.md#weapon-fx-laser)). No mesh, setting, key or menu row was added; the trace's by-kind list has a fifteenth column, `LASER`.

**What the nine finished weapons run through that changed.** `emit()` reads the same palette through `palette_table()`; the `BOLT` case calls `bolt_close()`, which is its former arithmetic moved; the `SPIKE` case makes one more test, false without a laser haze; a mote carries one more field, zero; the aftermath's early-return test has one more term, zero without a laser. Flown beside the installed build, these weapons drew the same shapes kind for kind with the same counters ([validation](#validation-laser)).

<a id="laser-targets"></a>
### LASER: targets and results, light by phase (16 December 2026)

The targets are those of [what falls](#bomb-targets): falling or in flight 1.5 to 2.0 times the original's light, under the cannon tracer's 2.2; an impact at a distance 1.2 to 1.4 times; close in front at most 1.3 times the light and 1.5 times the full-white area; an aftermath clearly visible and then gone. The measure is the same (`phases.py`: the light a flight adds over the same route flown without firing, summed over a phase's captures and divided by what Original adds there). The figures are the final x86-64 player's flights (`players/laser-64`, `3a54f283…`), 1920 × 1080, 36 captures 119 ms apart, which slide against the 105 ms firing cycle and so show every part of it.

| Route, view | Phase (captures) | Low | Medium | Full white Low / Medium | Target |
| --- | --- | --- | --- | --- | --- |
| `laser-b2`, from behind, the hit 98,600 units ahead | Flight (f00–f01) | **1.31** | **1.34** | | 1.5 to 2.0: **under it, accepted by the designer** |
|  | The far bolts alone (f00, f01, f02, a window round them) | 1.71, 1.47, 1.30 | 1.74, 1.50, 1.36 | | |
|  | Stream: the hits (f03–f12) | **1.02** | **1.08** | 0.88 / 0.96 | 1.2 to 1.4: **under it, accepted by the designer** |
|  | Dying (f13–f25) | 1.00 | 1.01 | 1.03 / 1.05 | |
|  | After (f26–f33) | 1.02 | 1.02 | | Visible, then gone |
|  | Gone (f35) | 1.01 | 1.01 | | |
| `laser-a2`, from ahead (the external camera) | Far (f01–f03) | 1.84 | 1.89 | | 1.5 to 2.0 |
|  | Passing the camera (f04–f08) | 1.59 | **1.64 or 1.85** | | Under 2.2 |
|  | Far again (f09) | 2.08 | 2.16 | | Under 2.2 |
| `laser-n2`, the nose camera on the pad | Flight (f00–f01) | 0.97 | 1.01 | | Close: at most 1.3 |
|  | Stream (f03–f12) | 0.92 | 0.97 | 0.83 / 0.91 | At most 1.3 and 1.5 |
| `laser-wb2`, from behind, the hit 47,200 units ahead | Stream (f00–f09) | 1.00 | 1.05 | 0.90 / 0.98 | |
|  | After (f23–f30) | 1.07 | 1.07 | | |
| `laser-x4`, the nose camera, a wall about 28,600 units ahead | Stream (f00–f09) | 0.95 | 1.01 | 0.85 / 0.91 | At most 1.3 and 1.5 |
|  | Dying (f10–f22) | 1.00 | 1.03 | 1.04 / 1.07 | |
|  | After (f23–f30) | 1.15 | 1.16 | | |
| `laser-x6`, the nose camera, a wall about 9,500 units ahead | Stream (f00–f09) | 1.23 | 1.26 | 0.95 / 0.99 | At most 1.3 and 1.5 |
|  | Dying (f10–f22) | 1.19 | 1.21 | 1.14 / 1.16 | |
|  | After (f23–f30) | 3.44 | 3.67 | | Clearly visible, then gone |

**Read against the targets:**

- **In flight from behind: 1.31 at Low and 1.34 at Medium, under the band's 1.5.** The designer accepted this, and the user has not judged it yet. That picture is dominated by the bolt right beside the craft, where the close-range rules hold the added light back; the far bolts alone measure 1.30 to 1.74. A stronger head glow (gain 2.4, head 4) reached 1.40 from behind but 2.24 from ahead, over the 2.2 limit.
- **The hits at a distance: 1.02 at Low and 1.08 at Medium, under the band's 1.2.** Also accepted by the designer and not yet judged by the user. The engine's own haze is large and saturated, so light added inside it does not show; the one thing that reached 1.25, the ripple, looked wrong. What the hit gains is in structure (sparks, the scar, embers, drips) and in time: the scar is still plainly red when the engine's haze has gone.
- **From ahead the flight is in the band** (1.84 and 1.89 far, 2.08 and 2.16 as the far bolts of the next pair come), under the 2.2 limit throughout. **Passing the camera at Medium the same code gives 1.64 or 1.85 from flight to flight.** The design note's figure is 1.85; the final player gave 1.64 in three flights, and the tuning player with the same values gave 1.85 once and 1.64 once. Low gave 1.59 in every flight on x86-64. The two states differ in the Medium cast light on the building beside the craft around f04 and f05. On i686 the same route gave 1.79 at Low and 1.91 at Medium. Why the engine gives two states there was not looked into; both are under 2.2.
- **Close in front, every phase is inside the limits**: the nose camera on the pad 0.92 to 1.01, the wall 28,600 units ahead 0.95 to 1.03, the wall 9,500 units ahead 1.19 to 1.26 with 0.95 to 1.16 of the full-white area.
- **Aftermath.** The engine's haze ends 1.6 s after the last hit. The scar is then plainly red and is gone 3.4 s after the last hit; its last 0.4 s is too dim to see, so it reads as gone about 3 s after the last hit. With the wall right in front the after-phase measures 3.44 and 3.67 times, where the original shows almost nothing.

**Seen in the stills** (`sheets/laser-*.png` in the kit, Original, Low and Medium side by side, and four close-ups enlarged twice and brightened): the head glows and the thin afterimage line; the flare at the gun; the haze and spike with thin spark streaks; the four-pointed star bits; the red scar with embers after the haze has gone. Looked for and not seen: hard rings, flat kite-shaped sparks, a glow cut by a surface in a straight line, white-out beyond the original's own. Known weaknesses seen there: with the wall right in front the stream is a fuller, more even red than the original's (within the limits, with no hard edge); about 9,500 units from the camera the thrown star bits are 60 to 100 pixels across, flatter and fatter than the original's thin sparkles; from ahead a bolt that has passed the camera leaves its afterimage as a hairline across part of the picture for up to 50 ms.

<a id="glare"></a>
### Glare (Medium)

At Low an effect's bloom is what the [selective bloom](SELECTIVE-BLOOM.md) gives any bright emitter: a halo a few pixels wide. At Medium the hottest part of an effect also throws a much wider, softer light around itself, in the effect's own colour.

- **Which layers.** Eight layers carry the `glare` flag (`GP_FX_LAYER_GLARE`): the tracer's core, the muzzle flash's jet core and core, the spike's core, the launch puff's ignition, the missile's nozzle, the flash's rays, and the core of each explosion. They are small on purpose ([stronger shapes](#stronger)). Two more since 13 December 2026: the bolt's filament and the mote's star. Two more since 15 December 2026, both in the missile's own colour: the missile flame's corona and the bolt's head ([stronger shapes in flight](#stronger-flight)).
- **How a layer asks for it.** At level 2 `emit()` submits those layers with an emission gain of 3 (`GP_RENDER_FX_GLARE_GAIN`) in place of their ordinary bloom gain. The renderer's limit on a material's emission gain was raised from 1 to 8 (`GP_RENDER_EMISSION_MAX`) for this. Every other emitter still writes at most 1.
- **What the renderer does**, in [bloom_pass.inc](../src/render/bloom_pass.inc). While the world is drawn, `bloom_note()` records that a layer with a gain above 1 was drawn and where on screen. After the ordinary bloom has been composited exactly as before, `bloom_glare()` runs once: it takes only the emission above 1.25, keeping its hue; blurs it three times with growing reach (the bloom radius, 2.4 times and 6 times that), at the bloom's half resolution, inside the hot layers' own rectangle plus a margin that holds the whole reach; and adds the result to the picture, scaled by 0.4 times the Bloom Strength and capped at 0.32 per pixel with the hue kept.
- **When nothing is hot.** With Effects at Original or Low, or in a Medium frame without a hot layer on screen, none of this runs and the bloom is what it was.
- **Bloom off.** Glare is part of the bloom pass. With Bloom off there is no glare.

<a id="cast-light"></a>
### Cast light (Medium)

At Medium an effect lights what is around it: a cannon hit brightens the wall it strikes, the muzzle flash catches the craft, an explosion lights the ground and the buildings beside it.

**Which effects cast light.** `light_add()` in [weapon_fx.c](../src/render/weapon_fx.c) is called from `replace()` with a place, a reach in world units and a colour from the effect's own palette:

| Effect | Reach | Strength |
| --- | --- | --- |
| Tracer, at its head | 3,600 × scale | 0.3 |
| Muzzle flash | 4,200 × scale | 0.9 |
| Cannon hit, 1,400 units off the surface | 6,500 × first scale | 0.9, fading with the hit |
| Rocket flash | 2 sprite-widths | 1.6, fading |
| Explosion | 3 sprite-widths, growing with it up to twice its first size | 1.5, fading and reddening |
| A missile in flight (15 December 2026) | 20,000 units plus 60 for each unit of its flame's scale | 1.3, or 0.78 for a flame under scale 64; from the moment the engine's own launch tint is over ([below](#travelling-light)) |

The launch puff casts none, and a missile's flame casts none while it is leaving. **The original engine already lights the surroundings of a launch itself**: the walls and ground near the craft turn purple when a rocket leaves and red when a missile does, at every level including Original. A second light on top of that was tried and looked wrong. *(Until 15 December 2026 this paragraph began "The launch puff and the missile's flame cast none"; the flame now casts the travelling light below once that tint is over.)*

The three later missiles add no light of their own for the same reason (13 December 2026). The Original captures of the far route show the engine doing it, measured on the floor beside the craft against the capture before the launch, in steps of 255 for red, green and blue: +10, −5, +7 (purple) for about 0.45 s from 0.9 s after a Firestreak is launched, which is when its engine lights; −1, +11, −1 (green) in one capture, 0.75 s after the trigger, as a hypervelocity missile leaves; and −16, −16, −7 (darker and bluer) from 1.5 to 1.95 s after a Starburst is launched, while its submunitions' bolts are lit. A light for the bolt was written and removed after those captures were seen. The glows, thrown bits and burst dome cast none either. The hits and explosions of these missiles are flashes and fireballs, which cast their light as before. *Since 15 December 2026 each of these missiles' flames casts the travelling light, starting after the tint measured here.*

Lights of one hit that stand in the same place are merged. Up to 48 are gathered in a frame; the 16 that are brightest and largest on screen are used.

<a id="travelling-light"></a>
**The travelling light (15 December 2026).** A burning missile's flame lights what it passes, in its own colour: `flight()` calls `light_add()` for it on every frame ([missiles in flight](#flight)).

- **Reach and strength.** The reach is 20,000 world units plus 60 for each unit of the flame's scale: 27,920 for a lit IR missile or Firestreak (scale 132), 25,760 for a hypervelocity missile (96), 22,640 for a rocket (44) and 21,920 for a Starburst's submunition (32). For comparison, the craft hovers about 11,000 units above Mission 1's pad. The strength is 1.3, or 0.78 for a flame under scale 64, wavering between 0.8 and 1.0 of that, and the colour is the flame's palette at heat 0.72: red-gold, green, blue or pink. Like every cast light it multiplies the colour a surface already has, so a blue flame brightens a grey wall towards blue and can do little to a yellow window.
- **When it starts.** The engine's own tint comes first, and the light rises over 0.4 s (`LIGHT_RISE_MS`) only after it:

  | Missile | The light starts | The engine's own tint, measured at Original against a flight that does not fire |
  | --- | --- | --- |
  | IR missile | 0.8 s after its engine lights | The engine lights 0.65 to 0.7 s after the trigger. The surroundings are then tinted by about −3, −10, −9 of 255 (red, green, blue) for about 0.8 s, and after that warmed by the hit |
  | Rockets | 0.6 s after the rocket appears | Tinted by 3 to 20 of 255 per channel for about 0.6 s from the launch, then lit by the hit |
  | MIS-FIRE | 0.5 s after its engine lights | Purple for about 0.45 s from the moment the engine lights ([above](#cast-light)) |
  | MIS-HYP | 1.25 s after the missile appears | Green for a moment, 0.75 s after the trigger |
  | MIS-STAR, each submunition | 2 s after it appears | Darker and bluer from 1.5 to 1.95 s after the launch, while the bolts are lit |

  The IR missile's and the Rockets' rows were measured for this work, on world pixels away from the effect in captures 100 ms apart; the other three are the measurements of 13 December.
- **Among the frame's lights.** It is one more of the lights gathered in a frame and takes its chance among the 16 that are used. Lights are merged only when they stand within three tenths of the reach of one another, so a Starburst's eight submunitions carry eight lights as they spread.
- **How strong it is.** The first reach tried (9,000 units plus 40 for each unit of scale) changed the picture by three to five steps of 255 in a small patch around the missile, which nobody would notice. What the present values do is under [validation](#validation-flight).
- A rocket is in the air for well under a second on Mission 1's routes, so its light is rarely seen there; a missile fired down a long street shows it best.

**How the light is drawn**, in [fx_light_pass.inc](../src/render/fx_light_pass.inc). The original engine lights its world by brightening vertex colours, with no lamps and no shadows from them. The pass extends that look: it multiplies the colour already in the picture, `result = colour × (1 + light)`, so textures, haze and black stay what they are and nothing can be lit into a colour it does not have.

1. It runs once per frame, after the opaque world and its haze are complete and before any blended effect is drawn, so effects, smoke and glass are not lit twice. [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) calls `gp_weapon_fx_lights_apply()` at that point, and holds the frame's blended draws back until then in the same way the shadow system already does.
2. It draws one triangle over the lights' rectangle on screen. For each pixel it reads the depth buffer, rebuilds where that surface is in front of the camera, and for each light takes `(1 − d²/r²)²` of the light's colour, where `d` is the distance to the light and `r` its reach.
3. The surface's slope is estimated from the neighbouring pixels' depth (on each axis the neighbour that is closer in depth, so an edge does not borrow the slope of what stands behind it), and a surface facing away from the light gets half or less: the factor is `0.5 + 0.5 × cos` of the angle, between 0 and 1.
4. The sum is capped at 1.0, so a pixel can at most double. The sky (depth at the far limit) is skipped.

The depth it reads is the world's own. Without multisampling the world's depth is a texture (the renderer now asks for one when Effects is Medium, as it already did for Remastered blur). With multisampling the lit rectangle's depth is first copied into a texture of the pass's own. The pass writes through a framebuffer that holds only the world's colour, so the depth being read is never bound for writing.

**No shadows.** A light passes through walls: a surface behind a building is lit if it is within reach. The reaches are short and the lights brief, and G-Police has no light sources or cast shadows of its own to be consistent with.

**If it cannot run.** If the shader does not build or a framebuffer is incomplete, the renderer logs `[effects] Cast light is off: REASON` once, releases what it made and draws no cast light for the rest of the session. Glare and everything at Low carry on.

<a id="marks"></a>
## Surface marks: bullet holes and burn marks (16 December 2026)

*Ported on 16 December 2026 from Weapons of Justice ([its design (reference)](HISTORICAL-REFERENCES.md#ref-951f8f9c1b61)), so that both games leave the same marks. Built and checked in the private kit, **not installed and not committed** at the time of writing; the [handoff (reference)](HISTORICAL-REFERENCES.md#ref-a4ddf9319228) has the state. *(17 December 2026: installed at 00:24 on both players together with [hits on the surface](#marks-surface), [record (reference)](HISTORICAL-REFERENCES.md#ref-aad8269b182b); committed.)**

**What the player sees.** With **Effects** at **Low** or **Medium**, weapons leave marks on the city's walls and streets. A cannon round leaves a small hole; more rounds into the same place deepen it. A laser stream leaves a burn that grows while the stream stays on it. A BMB-500 or BMB-1000 leaves a wide scorch, with darker patches where its fires burned, and each burst of BOMBLETS leaves a small one. A fresh mark glows: its hottest texels are red-gold for a moment and cool to soot. A mark stays for 45 seconds after the last round that touched it, then dissolves texel by texel over 3 seconds. Marks follow the texture's own texels, so they look like part of the 1997 surface, not a smooth decal laid over it. Rockets and missiles leave none, as in the sequel. *(Until 17 December 2026: since then a missile or rocket that strikes a wall, street, roof or the pad leaves a smaller [missile scorch](#missile-scorch), as in the sequel.)* *Later on 16 December 2026:* a cannon or laser hit on the city now stands on the surface, at the point where its mark lies: its spike, dome, sparks and hot spot (and a laser's scar, pop and thrown bits) start there, so the hot spot cools into its mark instead of hanging in front of it ([on the surface](#marks-surface)). **Original** draws none and its pictures are unchanged. There is no new setting or key: the [Effects](#setting) row decides, and the legacy renderer draws marks too, because they need nothing beyond the Low path.

| Weapon | Mark | Kind and size |
| --- | --- | --- |
| Cannon | A hole | `BULLET`; another round within half a round's width deepens it |
| LASER | A burn | `LASER`; a hit within the scar's reach (`LASER_SCAR_REACH` × the laser's size) grows the burn |
| BMB-500, BMB-1000 | A scorch | `SCORCH` with the blast's own hot patches and fires (`cooling::scorch_layout`, the same layout `spawn_bomb` draws), and a darker texel under every ground fire `blast_fire` starts |
| BOMBLETS | A small scorch | `SCORCH` whose reach is the burst's scorch disc ÷ 0.55, with its four flames as the char |
| Rockets, missiles | ~~None~~ *(until 17 December 2026)* A missile scorch | `MISSILE`, reaching 0.75 of the size of the explosion its blast starts (4,332 units for the Rockets, Firestreak, hypervelocity missile and Starburst; 3,115 for the IR missile), where it struck a wall or the ground ([missile scorch](#missile-scorch)) |

<a id="marks-shared"></a>
**The rules are shared with Weapons of Justice.** What each texel of a mark looks like (its pattern, dithering, ember heat, cooling and dissolve) comes from two headers both games compile: `shared/mark_patterns.hpp` and `shared/weapon_cooling.hpp`, in the top-level `shared/` folder. `gp1/src/render/surface_marks.hpp` includes `../../../shared/mark_patterns.hpp`, and the sequel's sources include the same files, so neither game's includes name the other's folder. *(17 December 2026: until then `gp1/src/render/mark_patterns.hpp` and `weapon_cooling.hpp`, and the sequel's copies in `gp2/native/mission/`, were relative links to these files; the links were replaced by these relative includes when the rest of the [shared folder](../../shared/README.md) was completed.)* `shared/marks-golden.txt` holds the nine reference masks both games' checks compare against texel for texel (eleven since 17 December 2026: two [missile scorches](#missile-scorch) were added); it is written by the sequel's `tools/marks-design-figures.py --golden` from synthetic inputs only. `shared/` was the first part of the roadmap's [shared folder (reference)](HISTORICAL-REFERENCES.md#ref-a2693c7dbcdc), so that G-Police builds without Weapons of Justice; the rest followed on 17 December 2026. Only the rules are shared; finding surfaces and drawing are each game's own, because the engines differ.

<a id="marks-how"></a>
### How a mark is found and drawn

The sequel knows its city's triangles. This game's world is drawn by the recompiled 1997 engine, which hands the renderer screen-space triangles, so the marks find their surfaces in what the engine draws.

1. **The hit** (`weapon_fx.c`). When the remastered effects see a cannon hit (`spawn_impact`), a laser hit (`spawn_laser_hit`), a bomb blast (`spawn_bomb`) or a bomblet burst (`spawn_bomblet`), they pass its position, surface normal and seed to `gp_surface_marks_hit` (`surface_marks.h`). A bomb's ground fires are passed as they start (`gp_surface_marks_fire`). *Later on 16 December 2026:* a cannon or laser hit is now registered by `stand()` before it is drawn, and its own layers wait for the surface the mark finds ([on the surface](#marks-surface)).
2. **One frame later the faces are copied.** On the next frame every opaque, depth-written world triangle the engine draws is offered to the marks (`gp_native_material_marks_observer` in `engine_live_material.c`). Only triangles whose screen box overlaps a waiting hit's region or a kept mark's region are copied, using a 64 × 36 tile mask, into a fixed pool of 8,192. Triangles of a weapon effect are skipped (`gp_weapon_fx_in_effect`): a hit's own spike and haze stand between it and the wall. A triangle is marked as **moving** when a shape bracket around it belongs to a model owned by an actor with a class of its own, such as a craft, a car or the player (`native_shadow_live.c` reads the owner as the vehicle shadows do; the city's buildings are owned by the plain world-object class `4FF554` or by nothing). This test runs only on frames that copy faces.
3. **Laying**, when the opaque world is complete (`gp_surface_marks_soot`). The copied triangles are carried back into the world from their screen corners and depth, and the sequel's `marks::lay` is followed (`surface_marks.cpp`): the nearest static surface along the hit's normal, between 48 units in front of the hit and 600 behind it, takes the mark *(since 17 December 2026 a bomb's or missile's blast looks 600 units in front as well, and the face nearest it either way takes the mark: [why](#marks-blast-front))*. If something moving lies more than 64 units in front of that surface (`MOVING_CLEAR`), the round struck it and no mark is laid; a moving face closer to the surface than that is something lying on it. The faces in the mark's slab are clipped to its square and grouped by texture grid, at most eight groups for a scorch and four for a hole or a burn (`groups_for`; until later on 16 December 2026 four for every mark, `MAX_GROUPS`, see [why eight](#marks-groups)); further grids are drawn through the first group's map. The surface point found is reported to the weapon effects for the hit's own layers (`gp_weapon_fx_hit_surface`). Each group's mask is filled from `mark_patterns.hpp` and stored in an atlas cell.
4. **Drawing, every frame while the mark is kept.** The same faces are drawn again from this frame's copy, with atlas coordinates taken from each face's own texture coordinates, moved by whole texture periods onto the mark's grid. So a mark follows the texture exactly, including where the texture repeats. Soot is drawn first in `gp_weapon_fx_world_complete`, with a new blend mode, **modulate 2×** (`GP_BLEND_MODULATE2X`: source × destination × 2, neutral at 128), as a surface decal. The embers are drawn additively after the aftermath, fogged to black, with the glare's gain at Medium.
5. **Cooling and dissolve** happen in the atlas, not in a shader: when a mark's ember or dissolve step changes, its cell is uploaded again from the CPU (`gp_render_atlas_update`). A texel is cut out when its alpha is under one half; a one-texel ring of neutral soot round the live texels gives the sequel's soft edge.

<a id="marks-precision"></a>
**Precision.** The engine's screen corners are whole pixels at the logical resolution and its depth comes in steps of 16 world units, so a face carried back into the world is a few units, at worst about 20, from where it really is. Each group's texel map is therefore fitted by least squares to every corner its faces give, in its plane's axes about the hit, rather than taken from one face. Two faces are the same grid when their maps agree within 10 % (`MAP_SLACK`; the sequel uses 1 % on exact triangles) and their texel coordinates differ by whole periods of the texture, within half a texel or 12 % of the period, whichever is larger. The largest residual of a fit is written to the trace. In flight the fits were within 0.01 texels on walls and pads seen up close, and within 0.9 texels on the wide street faces under a bomb.

**The one-frame delay.** A mark appears on the frame after its hit, about 17 ms at 60 frames a second, while the hit's flash still covers it. A hit whose next frame does not draw the city round it waits one more frame and is then dropped with a trace line.

**How far hits are from their surface.** The `[marks-depth]` trace line measures how far behind the effect's position the surface lies. Over the stills flights on 16 December 2026: cannon hits on a wall 344 to 404 units (mean 364, 8 hits), on the pad and street 143 to 192 (mean 163, 5); laser hits on a wall 166 to 192 (mean 178, 12); a BMB-500 199, a BMB-1000 209, bomblet bursts 196 to 214. The mark itself is laid on the surface whatever the distance. The sequel moves a cannon or laser hit's own spike, sparks and hot spot onto that surface at Low and Medium ([its record (reference)](HISTORICAL-REFERENCES.md#ref-1647dbd306f3)). This game does not, yet: its surface is known only a frame after the hit, so the move would have to shift effects already started, which changes the finished effects' pictures. That is left for the user's decision ([limits](#limits)). *(Superseded later on 16 December 2026: the user decided, and hits now wait for their surface and stand on it, [below](#marks-surface). The measurements in this paragraph stand.)*

<a id="marks-surface"></a>
### Cannon and laser hits stand on the surface (later on 16 December 2026)

*Built and checked later on 16 December 2026 to match the sequel, where the user had said "make it work as well as possible. do on the surface" (the user asked for the games to be matched). Installed on both players at 00:24 on 17 December 2026 ([record (reference)](HISTORICAL-REFERENCES.md#ref-aad8269b182b)) and committed.*

**Why.** The engine puts a cannon hit 140 to 400 units in front of the wall or street it struck, and a laser hit about 180 ([measured above](#marks-precision)). The mark lies on the surface, so the hit's glow hung in front of its own mark: seen from the side the hot spot sat beside its ember (the cannon-wall stills, 16 December 2026). The sequel stands its hits on the surface ([its rule (reference)](HISTORICAL-REFERENCES.md#ref-5d3125084c02)); this game now does the same.

**What moves, at Low and Medium.** A cannon or laser world hit stands at the point where its mark lies, the mark's centre (the surface found behind the hit along its normal). Moved there: the remastered spike and its haze dome; the hot spot and the sparks; a laser hit's haze dome, scar, pop, sparks and drips, and its four thrown bits, which keep their own flight and start from the surface; and Medium's light of the hit. **Not moved:** bomb blasts and bomblet bursts (the sequel does not move them either), hits whose surface is not found (they stand where the original put them), the laser's bolts, and everything at **Original**, which never runs this code.

**The wait.** The surface is known a frame after the hit: the faces round it are copied on the next frame and the mark is laid when that frame's opaque world is complete ([how](#marks-how)). So the hit waits. In the frame it is first seen, and the next, the original's packets are held back as usual and nothing is drawn for it; from the third frame its layers are drawn at the surface point, and only there. Nothing is drawn at the original's place first, so nothing jumps. The engine animates these effects by their scale and frame, so a hit that waits two frames loses only the first two frames of its peak and keeps its timing; its aftermath is started when it is first drawn, born at the hit's own moment, so the sparks and hot spot also keep their timing. At the flights' fixed step of 7 ms that is 14 ms; at 60 frames a second about 33 ms; at lower frame rates two frames are longer.

- **No surface.** A hit whose surface is not found (off the screen, on a craft, nothing behind it) is told so when its mark would have been laid, and from then stands where the original put it. A hit that hears nothing in four frames (`ANCHOR_FRAMES`) gives up and does the same. A laser haze whose spike did not come with it in its first frame does not wait.
- **On a mark already laid, no wait.** A cannon round into a hole, or a laser hit within the scar's reach of a burn, stands at once on that mark's plane, at its own point along its normal (`gp_surface_marks_on_mark`, the same rule that deepens the mark). So a laser stream's later hits on one place, and a burst into one hole, do not wait.
- **One hit, several shapes.** A hit's spike, its dome and a laser's bits find the hit by where the original put it: the spike and dome share that point exactly, and a laser's bits are the nearest laser hit within 1,500 units made in that frame (`LASER_COMPANY`). A second spike of one hit (the engine's, within the cannon's one-aftermath rule) takes the first one's answer.
- **Marks off.** If the marks are off (Original, or after `[marks] Marks are off`), nothing waits and every hit stands where the original put it (`gp_surface_marks_taking`).
- **Trace.** With `GP_WEAPON_FX_TRACE=1` each hit writes one line: `[weapon-fx] cannon hit N stands on the surface at X Y Z, D units from the original's place` (with `of the mark it falls on` when it took a mark's plane at once), or `… finds no surface …; it stands where the original put it, at X Y Z`. `laser hit` for a laser's.

**How it works.** `weapon_fx.c` keeps up to 64 anchors, one per hit, at the place the original put it (`anchor`, `stand()`, `anchor_hit()`, `anchor_now()`). The first time a cannon or laser hit's spike is seen, `anchor_hit()` asks for its mark through `mark_hit()` and makes its anchor wait. `surface_marks.cpp` answers through `gp_weapon_fx_hit_surface(seed, kind, found, point)` from `lay_pending()`, with the mark's centre, or, for a hit that deepens a mark, its own point on that mark. Each layer's draw (`replace()`) calls `stand()` before it places the mesh: while the anchor waits the layer is held back and nothing is drawn; once answered the layer is drawn moved by the answer (point less the original's place). A spike or thrown bit keeps its answer in its own record (`instance.shift`, `stood`), so it never moves again; the aftermath waits in the spike's record (`waits`, `hit_tick`) and starts when the spike is first drawn at its place. Anchors not used for 240 frames are freed (`ANCHOR_KEEP`).

**Checked** ([validation](#validation-stand)): the hits stood 143 to 367 units behind the original's place, two frames of nothing, then the spike, dome and hot spot centred on the mark's ember in every following frame, at Low and Medium on the wall and the pad, and for the laser on a wall; the second round into a hole and the third laser hit on a burn stood at once.

**The optimisation and graphics-feature rule.** Original is unchanged: `stand()` runs only for a replaced effect, which Original never draws ([validation](#validation-stand)). Low and Medium change where the cannon and laser hits are drawn, on purpose, at the user's word, as the sequel's did; one path does it on every system and renderer, the legacy one included, with nothing greyed out because nothing needs a feature a system may lack.

<a id="marks-groups"></a>
**Eight groups for a scorch** (later on 16 December 2026). A mark is laid on at most a few texel grids, one atlas cell each; faces on further grids are drawn through the first group's map, where most of them are off its grid and are not drawn. The first game's streets are made of many small tiles, often each with its own grid, and with four groups a BMB-1000's scorch was cut off in straight lines: at the kerb line above the bomb and below the second road marking (the stills of 16 December 2026). A scorch may now take eight groups; holes and burns keep four (`groups_for` in `surface_marks.hpp`). With eight the same BMB-1000 laid eight groups and its scorch runs on past both lines to its own ragged edge; the bomblet scorch needed three and is unchanged ([validation](#validation-stand)). It still found more grids than eight, so far parts of a very wide scorch on a patchwork of tiles can still be missing. The atlas has 128 cells of 64 texels for burns and scorches; at most three BMB-1000 scorches are kept at once (its ring is 6, a BMB-1000 counting 2), 24 cells. If cells run out, the oldest mark of that size is released to make room (`take_cell`). **Seams between grids are expected:** each group follows its own tiles' texels, so where two grids meet the mark's texels need not line up. That is inherent to marks made of whole texels and is left as it is.

<a id="marks-legacy"></a>
**On the legacy renderer** the same path runs: the atlas has its mipmap levels made on the CPU, and modulate 2× is the fixed-function blend `GL_DST_COLOR, GL_SRC_COLOR`. A flight there drew the BMB-1000's scorch and the cannon's holes with no OpenGL error ([validation](#validation-marks)).

**Limits and fixed sizes.** 160 marks (since 17 December 2026 at most eight of them missile scorches, a ring of their own), 48 missile domes and explosions being paired (`STRIKES`), 32 waiting hits, 8,192 copied faces a frame, 16,384 drawn triangles a frame, 24 ground fires a scorch, eight texel grids a scorch and four a hole or burn (later on 16 December 2026; four for every mark before), 64 hits standing on the surface at once, and an atlas of 1,024 × 1,024 with three levels: 512 cells of 32 texels for holes and 128 of 64 for burns and scorches. When a pool is full the newest is dropped (the face pool says so once a frame in the trace). A mark is cleared when the game's clock goes back or jumps by more than 1.5 s (a new mission or a load), as the aftermath is.

**Failure behaviour.** If the atlas cannot be made or a draw is refused, the marks turn themselves off for the session with one line, `[marks] Marks are off: reason`, and nothing else changes. A hit with no static surface behind it lays nothing and says why in the trace. Original never registers the face observer, so it copies nothing.

**Diagnostics.** With `GP_WEAPON_FX_TRACE=1` each cannon or laser hit also writes where it stands (later on 16 December 2026; [on the surface](#marks-surface)), and each hit writes one line, `[marks] bullet mark hit at X Y Z (normal …) lays a mark: surface D in along the normal, G group(s), F face(s), hits N; k K WxH, …, residual R`, or `deepens its mark`, or `leaves no mark: reason (counts of the faces near it)`; a `[marks-depth]` line for the measurement above; and every 600 frames a summary of marks, faces copied, triangles drawn, faces on and off a grid, the worst residual, uploads and full pools. Level 2 adds, for each hit, how many static and moving faces the frame copied and how many lay over the hit's box. *Since 17 December 2026:* a surface found in front of a blast reads `surface D in front along the normal`; a hit with no surface says where the nearest face on its line lies, if any (`; the nearest on its line lies D in front`); and the [missile scorch](#missile-scorch-trace) adds its own lines.

**Optimisation rule.** Original's pictures are those of the installed player (largest step 1, as two flights of the same player differ; [validation](#validation-marks)). One path draws the marks on every system and renderer; nothing is reduced for older hardware. The marks are new pictures, not a rewrite of old ones, so there is nothing to grey out; the frame time they cost was not measured in this work.

**Source files.** `src/render/surface_marks.h` (the C interface), `surface_marks.hpp` and `surface_marks.cpp` (laying, the atlas, the draws, and since later on 16 December 2026 the surface point reported for each hit, `gp_surface_marks_on_mark` and `gp_surface_marks_taking`), the shared rules above, `weapon_fx.c` (the hits, the camera and the ember colours, and the anchors and `stand()` that put cannon and laser hits on the surface), `engine_live_material.c` (the face observer and moving brackets), `shadows/native_shadow_live.c` (the owner test, and deferring blended effects while marks are live), `native_render.c` and `legacy_render.inc` (modulate 2× and the atlas), and `tests/surface_marks.cpp`. *Since 17 December 2026* also `weapon_fx.c`'s missile strikes (`strike_*`, `missile_arrived`, [below](#missile-scorch)) and the blast's search in front of it (`BLAST_FRONT`, `front_for` in `surface_marks.hpp`). The first game's source is now C11 with C++17 for this one file, so the player links the C++ runtime, as the sequel's does.

<a id="missile-scorch"></a>
### Missile scorch (17 December 2026)

*Built and checked on 17 December 2026. The user asked: "implement missile scorch effects to both games as planned". The plan and the shared design are the sequel's ([missile scorch (reference)](HISTORICAL-REFERENCES.md#ref-d0dbc1d6277a)).*

**What the player sees.** At **Low** and **Medium**, a missile that strikes a wall, a street or the landing pad leaves a scorch (a flat roof should too; no flight has struck one): the Rockets, the IR missile, the Firestreak (MIS-FIRE), the hypervelocity missile (MIS-HYP) and each of a Starburst's (MIS-STAR) submunitions. It is smaller than a bomb's: a dark heart and blot with blast rays and no fire char, about as wide as the blast's first fireball, laid in the surface's own texels like every mark. The glow the explosion leaves now lies just above the scorch and cools into it; the fireballs, the original's dome and its haze are where they always were. The scorch keeps two minutes and dissolves like the other marks. Up to eight are kept at once, apart from the bombs' scorches, so a salvo never wipes out a bomb's. A missile that hits a craft or a car leaves none. **Original** is unchanged.

**How a strike is recognised.** The engine reports no hit, so a strike is put together from what it draws ([sizes](#sizes-missiles)):

1. **The dome.** A missile's blast draws the large impact haze from scale 1,100 (the hypervelocity missile's from 1,300), which `blast_seen` already follows for the bombs ([bombs](#bombs)). 40 ms after it appears (`BLAST_DECIDE_MS`) it is a missile's when it started above 1,100, when it shrinks faster than 1.22 of scale a ms (`BLAST_MISSILE`), or when a missile has just arrived there (`missile_arrived`, [the IR missile](#missile-scorch-ir)); otherwise it is a bomb's, as before. Measured in the flights of 17 December 2026: Rockets 1.45 to 1.55 a ms, Firestreak 1.43, hypervelocity 1.69 from 1,300, IR missile 1.12, BMB-500 1.10, BMB-1000 0.81. A Starburst submunition's burst haze (`GpHazebom`, from 1,200) is a dome too. The cannon's dome starts below 1,100 and is never followed: the cannon routes traced no blast.
2. **The explosion.** A fireball's first frame starts the remastered explosion (`spawn_explosion`) of size *S* = 1.25 × the fireball's half-width: 5,776 units for `GpKlm` at scale 356, 4,154 for the IR missile's smaller one.
3. **The pair** (`strike_dome`, `strike_explosion`, `strike_sweep`). A dome and an explosion within 300 ms (`STRIKE_MS`) and within the explosion's size (at least 2,000 units) of each other are one strike. A dome comes about 100 ms before its own explosion, so an explosion takes the nearest dome still waiting, and a dome takes only an explosion still waiting. A dome that has waited 300 ms without an explosion of its own shares the nearest one; it leaves its scorch and the glow stays the first dome's. In the flights the engine drew one explosion for a salvo of three Rockets, and each of the three left its scorch. A dome that finds no explosion at all leaves none.
4. **The scorch.** `gp_surface_marks_hit` with kind `GP_MARK_MISSILE` at the dome, reaching *R* = 0.75 *S* (`GP_MARK_MISSILE_SCORCH`): 4,332 units, 3,115 for the IR missile. Its pattern is the shared `marks::missile_scorch`; it takes large atlas cells and up to eight texel grids, never merges with another mark, and keeps its own ring of eight. Its embers cool over 0.8 × 1,900 ms = 1,520 ms, with the scorch's flicker ([cooling (reference)](HISTORICAL-REFERENCES.md#ref-d0dbc1d6277a)).
5. **The glow.** When the scorch's surface is found (`gp_weapon_fx_hit_surface`), the explosion's afterglow moves to the scorch's centre, lifted 0.012 *S* off the surface (`GP_MARK_EXPLOSION_LIFT`, 69 units; 50 for the IR missile), and takes the surface's normal; like a bomb's, it lies flat on the surface where it is large on the screen. Without a surface it stays where it started. Its life is 1,900 ms (`GP_MARK_EXPLOSION_GLOW_MS`), as before.

The figures 0.75, 0.012 and 1,900 are the shared `cooling::MISSILE_SCORCH`, `EXPLOSION_LIFT` and `EXPLOSION_GLOW_MS`; `surface_marks.cpp` asserts at compile time that the C header's copies equal them.

<a id="marks-blast-front"></a>
**A blast's surface can lie in front of it.** On Mission 1's landing pad the original sets a blast's dome *under* the surface it draws: 24 to 359 units under in these flights. The bomblets' haze is hidden on the pad and on flat roofs, probably for the same reason ([that finding](#bomblet-pad)); no flight has struck a flat roof with a missile yet. The search looked only 48 units in front of a hit (`SURFACE_FRONT`), so a missile on the pad found no surface. A bomb there found none either: in a flight of 16 December 2026 an IR missile's blast, then taken for a bomb's ([below](#missile-scorch-ir)), was refused with "no surface behind the hit". Since 17 December 2026 a blast's surface, a bomb's or a missile's, is looked for 600 units in front as well as 600 behind (`BLAST_FRONT`), and the face nearest the blast either way takes it (`front_for`, `blast` in `surface_marks.hpp`; `meet` in `surface_marks.cpp`). Cannon and laser hits keep 48 in front. On the street a blast stands 172 to 209 units above the surface and nothing else lies on its line, so bombs there lay the same scorches as before (199, 204 and 209 units in, as on 16 December).

<a id="missile-scorch-ir"></a>
**The IR missile was taken for a BMB-500.** Its blast's haze shrinks at 1.12 of scale a ms and a BMB-500's at 1.10, so the haze's speed cannot tell them apart. Until 17 December 2026 the IR missile's blast on the pad was therefore drawn as a BMB-500's at Low and Medium (`spawn_bomb`: the fan of debris, the embers, the ripple, and fires behind its fireballs; [bombs](#bombs)), and it asked for a bomb's scorch, which found no surface on the pad (the trace of the 16 December flights on `fx-close2-chase`). Once blasts looked in front of them, the same blast laid a BMB-500's scorch on the pad (the second round's `ir-close` flight, 17 December 2026), which is how this was found. Now a blast is a missile's when a tracked missile, not a bomb, was last seen at most 160 ms before the haze's first frame and not since, and its last place carried on at its measured speed lies within 4,000 units of the blast (`missile_arrived`, `ARRIVE_MS`, `ARRIVE_REACH`). The IR missile's blast is now its own explosion with a missile scorch. Bombs are still bombs in every bomb flight.

<a id="missile-scorch-trace"></a>
**Trace.** With `GP_WEAPON_FX_TRACE=1`: `[weapon-fx] blast haze N at X Y Z from scale F, G a ms gone after A ms: a missile's` (or `a 500 kg bomb's`, `a 1000 kg bomb's`, `neither`) for each followed haze; `[weapon-fx] missile strike at X Y Z (normal …), ±T ms from its explosion of size S, whose glow it keeps` (or `shared`) `: scorch reach R`; `[marks] missile scorch hit at …` as for every mark; then `[weapon-fx] missile strike's glow stands over its scorch at X Y Z, D units from where it started`, or `… finds no surface; its glow stays where it started`; and `[weapon-fx] missile dome at X Y Z has no explosion: it leaves no scorch`.

**Limits.** 48 domes and explosions at once (`STRIKES`), a ring of eight missile scorches. A dome and an explosion more than 300 ms apart, or farther apart than the explosion's size, are not paired. A strike where nothing on the screen lies on its line leaves no scorch: in the flights, Starburst submunitions at the pad's edge (one on `star-close`, two on `mis-all-close`). A missile that hits a craft standing on a street should be refused by the moving faces, as a round is (`MOVING_CLEAR`); no flight has tried it.

**Checked** ([validation](#validation-missile-scorch)): the five missiles on the pad and the Starburst on the pad and the street at Low and Medium, the three bombs, the cannon, and Original against the installed player.

**The optimisation and graphics-feature rule.** Original is unchanged: the blasts' verdicts, the strikes and the marks run only for the remastered effects, which Original never draws, and four routes at Original gave the installed player's pictures within one step (6 to 16 differing pixels, as two flights of one player differ; [validation](#validation-missile-scorch)). Low and Medium gain a new mark, and the IR missile's blast is drawn as a missile's, not a bomb's, on purpose; one path on every system and renderer, nothing greyed out, because nothing needs a feature a system may lack.

<a id="assets"></a>
## The assets

| File | Role |
| --- | --- |
| [weapon_fx_model.py](../scripts/weapon_fx_model.py) | The definition of every mesh, layer, palette and animation, in numpy. Sizes are measurements of the original shapes; colour stops are samples of the original textures. No original geometry or pixels are copied. |
| [weapon_fx_blender.py](../scripts/weapon_fx_blender.py) | Run inside Blender: builds one collection per mesh (and one more per coarser [detail](#detail) version), one object per layer with a shape key per animation frame and heat in point attributes, saves [weapon-fx.blend](../assets/effects/weapon-fx.blend), then reopens that file and bakes the game's header from what was saved. |
| [weapon-fx.blend](../assets/effects/weapon-fx.blend) | The authored asset. It can be opened and edited in Blender; a bake with `--export-only` writes the header from the file as it stands. |
| [weapon_fx_assets.h](../src/render/weapon_fx_assets.h) | Generated: palettes, and per layer and detail version the positions (16-bit, per frame), heat (8-bit, per frame), optional directions, triangle indices and flags (`GP_FX_LAYER_RADIAL`, `FADE`, `BILLBOARD`, `GLARE`, and since the missiles' work `OUTSIDE`). 3.27 MB of source text (2.7 MB before the missiles, 3.05 MB before their flight layers of 15 December 2026). |
| [preview_weapon_fx.py](../scripts/preview_weapon_fx.py) | Draws the meshes offline with the game's shading rules, for looking at a change without a flight: `python3 -B scripts/preview_weapon_fx.py OUTPUT.png [mesh …]`. With `--details` it measures the [detail versions](#detail) against each other. |
| [fit_weapon_fx.py](../scripts/fit_weapon_fx.py) | Fits the growth and cooling of the two explosion meshes to the original frames ([below](#fit)). |

To rebuild everything from the definitions, from `gp1`, with Blender 5.2 (5.2.3 LTS was used) on the path and a private home directory for Blender:

```bash
HOME="$TMPDIR/blender-home" XDG_CONFIG_HOME="$TMPDIR/blender-home/.config" blender --background --python scripts/weapon_fx_blender.py
```

Add `-- --export-only` to bake from an edited `.blend` without rebuilding the scene, or `-- --check` to bake in memory and compare with the header. The bake refuses a layer larger than the runtime's limits (2048 vertices, 6144 indices; `GP_WEAPON_FX_MAX_VERTICES` and `GP_WEAPON_FX_MAX_INDICES` in [weapon_fx.h](../src/render/weapon_fx.h)).

| Mesh | Animation frames | Layers of the near version (vertices / triangles); *italic* layers are the [stronger shapes](#stronger) |
| --- | --- | --- |
| `tracer` | 8, looping | core 86 / 168, halo 114 / 224, head 110 / 216 |
| `muzzle` | 6 shapes, one per shot | petals 50 / 80, jet 34 / 64, jet core 12 / 20, core 110 / 216, *streaks 25 / 30*, *glare 110 / 216* |
| `spike` | 12 | cone 26 / 48, core 12 / 20, sparks 100 / 120, base 49 / 80, *pop 110 / 216* |
| `impact_haze` | 1 | dome 410 / 816 |
| `launch_puff` | 6 | puff 410 / 816, heart 146 / 288, *ignition 146 / 288* |
| `missile_flame` | 8, looping | orb 410 / 816, plume 66 / 128, *nozzle 110 / 216*, *halo 146 / 288*, *corona 110 / 216* (the last two since 15 December 2026) |
| `trail_glow` | 6 | orb 410 / 816, *halo 146 / 288* (15 December 2026) |
| `flash` | 8 | orb 410 / 816, rays 180 / 288, *burst 410 / 816*, *star 25 / 16* |
| `fireball` | 10 | billows 1050 / 2000, core 274 / 544, fringe 274 / 544, *blast 274 / 544*, *star 25 / 16*, *pops 294 / 560* |
| `firecloud` | 10 | billows 588 / 1120, core 274 / 544, fringe 274 / 544, *blast 274 / 544*, *star 25 / 16*, *tongues 400 / 768* |
| `shock` | 10 | ring 240 / 480, *edge 160 / 320*, *inner 160 / 320* |
| `bolt` (13 December 2026) | 6 | discs 410 / 720 (middle 250 / 420, far 170 / 280), *core 42 / 80*, *sheath 248 / 492* (middle 207 / 410, far 157 / 310), and since 15 December 2026 *aura 106 / 208* (middle 80 / 156, far 47 / 90) and *head 110 / 216* |
| `mote` (13 December 2026) | 6 | orb 410 / 816 (middle 178 / 352, far 98 / 192), star 13 / 12, and since 15 December 2026 *halo 146 / 288*. A draw uses the orb or the star, never both; the halo goes with the orb of a trail glow only |

With the flight layers of 15 December 2026 the near versions total 10,554 vertices and 20,326 triangles, and the header holds 16,229 and 31,368. With the bolt and the mote, before those layers, the near versions totalled 9,790 vertices and 18,822 triangles, and the header held 14,848 and 28,658. Before them: the near versions total 8,667 vertices and 16,702 triangles; with the middle and far versions of the round layers the header holds 12,665 and 24,574. (The first version of 13 December 2026 had 6,057 and 11,716 near, 8,835 and 17,188 in all.) The game interpolates between animation frames, so ten keyframes give a smooth explosion. The sparks, embers, discs and ribbon of the [aftermath](#aftermath) are not assets: the module builds them each frame. So are a missile's lingering trail and the lens flare's ring fans ([flight](#flight)).

**The bolt** follows the original shape's own construction. `GpNewLaserGreen` and `GpNewLaserBlue` are ten flat quads standing across the flight axis, each showing a round glow texture and added to the picture at full strength, so from behind ten glows lie over one another and from the side each is a sliver. The `discs` layer is ten flat discs in those places and of that size, flat-shaded, with rings on the stops of the glow's palette, so the stack adds up as the original's does: the width of the beam and of its white heart matched the original's in rows of pixels taken from behind. A first design with ten balls in place of the discs read thinner and greener from behind and was dropped. The filament and the sheath are the added layers; the first filament (95 units in radius, near the top of the palette) made the side view a white laser beam rather than the original's string of green glows, and was thinned to 30 units and dimmed.

**The mote** is two shapes in one asset. Its `orb` is the standard radial orb, with lumps that grow as it shrinks, in the white-violet palette of `GpGlowwp` or the amber one of `GpGlowwyo`. Its `star` is the four-pointed star of the `GpPart2` texture, 13 vertices, in that texture's red-to-cream palette, turned to the screen and kept upright as the sprite is.

**Six palettes** were sampled for these missiles from the original textures: `glow_green` (`glo05`), `glow_blue` (`glo04`), `glow_violet` (`ngl16`), `glow_amber` (`ngl10`), `mote` (`part2`) and `haze_blue` (`hazbgy`). A seventh, `glow_pink` (`glo03`: pale pink through magenta to nothing), was added on 15 December 2026 for the Rockets' engine glow. Bloom gains follow the [selective bloom](SELECTIVE-BLOOM.md) catalogue as before: 0.25 for the `glo` and `haz` halos (the bolt's discs and sheath, the burst dome), 1.0 for the `ngl` and `part` effects (the mote).

<a id="colour-key"></a>
**A difference that was left on purpose: the blue fringe.** The original glow textures are colour-keyed: their corners are a pure blue (4, 4, 252) that the engine treats as transparent. The port filters those textures bilinearly, and where a glow fades into the key the filter mixes a little of that blue into the rim. In the Original picture the hypervelocity bolt therefore has a blue-cyan fringe and a whiter, mintier body than its texture's own green. The meshes use the texture's own colours without the key, so the Remastered bolt is green with a white-yellow heart and no blue fringe. The fringe is an artefact of filtering a keyed texture, not a colour of the effect, so it was not reproduced; the difference is visible side by side and is listed under [limits](#limits).

<a id="fit"></a>
### Fitting the explosions

An explosion mesh is a cluster of small balls (billows) on a shell, with a core and a faint fringe. Three numbers per keyframe decide how it reads: the shell radius (`spread`), the billows' palette position (`heat`) and the share of that heat kept by the billows inside the shell and by the core (`centre`). [fit_weapon_fx.py](../scripts/fit_weapon_fx.py) finds them. For each keyframe it reads the original frames the game would be showing (the four `GpKlm` variants, or `GpFbmbx`), and measures three things in them: how much of the sprite is lit (brightest channel above 48), how much is hot (green above 140, that is yellow or whiter), and how bright the middle is (mean green and blue within a fifth of the half-width of the centre). It then searches, one number at a time for three rounds, for the values that give the mesh the same three measures when drawn with the game's shading from two directions. The values are pasted into `FIREBALL` and `FIRECLOUD` in the model script.

The fit covers the layers that reproduce the original (billows, core, fringe). The [stronger shapes](#stronger) added later are left out of it, so the fitted values still describe the original's growth and cooling.

`python3 -B scripts/fit_weapon_fx.py` takes about four and a half minutes. `--check` compares the current values and fails when a lit or hot area differs by more than 0.08 of the half-width, or the middle by more than 0.12 of full brightness. On 13 December 2026 the largest differences were 0.02 (lit), 0.07 (hot) and 0.10 (middle). The 0.10 is the middle of the firecloud's first three keyframes, which stays brighter than the original's: its billows overlap there, and the fit cannot take away more than all of their heat. The original archives are only read, and nothing from them is written out.

<a id="sizes"></a>
## Measurements of the original

These were taken in game with the measurement trace ([diagnostics](#diagnostics)), which reports the packets the engine submits for a shape while its replacement is shown. Disc: English PC OEM v1.19.2, Mission 1.

- **Sprite size.** A shape whose header flag word has bit `0x20` set is a camera-facing sprite: `GpHazeexp`, `GpGlowmaa`, `GpFlashx` and every explosion frame. Each is a quad of raw ±3323 units, and the engine draws it at that raw size times the transform's scale / 256. It does not apply the shape's own header scale, which it does apply to ordinary shapes (the tracer, the muzzle flash, the spikes, `GpHazemaa`, the shock ring). Measured half-sizes: sprites 3303 to 3330; muzzle flash 196; spike 3846 at its largest; impact haze 3012; shock ring 2014. `SPRITE = 3323` in the model script is this value.
- **Blend and colour.** Every effect packet is additive (source one, destination one) with vertex colour 255, 255, 255 and alpha 127.
- **Fog.** Every effect packet has visibility 1.000: the original does not fog its weapon effects, so the replacements are not fogged either.
- **Scales over an effect's life.** Tracer 364 (constant). Spike 128 → 0. Impact haze 164 → 0. Launch puff 124 → 4. Flash 768 → 10. `GpKlm` 28 frames, scale 356 → 555. `GpFbmbx` 25 frames, 256 → 983. Missile engine glow 8 → 132. Trail glows 144 → 33, dropped about 9,375 units apart. Shock ring 10 frames, 20 → 1361.
- **A like-for-like row of pixels**, trail glow, original against replacement, centre outward: (217, 91, 45), (255, 192, 93), (161, 12, 7) against (219, 100, 50), (255, 191, 93), (159, 20, 10).

<a id="sizes-missiles"></a>
**The three later missiles (13 December 2026).** Same disc, Mission 1, each missile armed with the weapons editor; trace levels 2, 3 and 4.

- **MIS-HYP.** One launch puff. The missile is `GpMisHypr` with the green glow `GpGlowmfs` as a part, at scale 96 throughout. Behind it the engine launches twelve `GpNewLaserGreen` shapes standing alone, one every 21 ms, each at scale 220 and shrinking to nothing over up to about 1,150 ms while flying at the missile's speed, about 528 units a millisecond, so they follow one another about 11,070 units apart. The shape is ten quads of raw half-width 465 at raw z −3,722 to +4,653, with a header scale of 450 / 256: half-width 817, 1,635 apart, 14,722 long. Packets: ten per shape, additive, colour 255, 255, 255, alpha 127. At the end a flash, an impact dome (to scale 1,300) and fireballs.
- **MIS-FIRE.** One launch puff. The missile is `GpMisIr` with the blue glow `GpGlowmst`, at scale 8 for about 980 ms and 132 once the engine lights. From then on it drops a `GpGlowwp` about every 100 ms, 5,469 units apart, each shrinking from 164 to 33 in about 540 ms. Flown into a wall or the pad it ends as a hit: flash to 768, impact dome to 1,100, fireballs. In one route it ended 2.03 s after launch in a larger explosion: flash to 1,024, `GpFbmbx` and `GpKlm` frames, the shock ring (20 to 1,495), `GpHazeexp` twice (1,100 shrinking to 7 over 1,300 ms, and 764 to 13 in 300 ms), and 200 ms later six `GpPart2` (scale 20 to 5 over 1,500 ms), five `GpGlowwyo` (32 to 5 over 1,400 ms) and five small `GpGlowwp` (20 to 5 over 890 ms), thrown outward and falling at about 15 units a millisecond, with flat untextured debris that is not in the catalogue. **What decides between the two endings was not established.** A lead, not tested: the larger explosion may belong to something the missile struck rather than to the missile. In these flights the thrown glows and stars were drawn by the Firestreak's explosion only ([limits](#limits)).
- **MIS-STAR.** Eight `GpMisIr` submunitions, each with `GpGlowmst` at scale 32 and its own launch puff. From about 1.5 s after launch each draws `GpNewLaserBlue` as a part of itself at scale 550, unchanging. Each ends in `GpHazebom` (1,200 shrinking to 7), a flash and `GpKlm` fireballs.
- **Sizes against the meshes**, screen boxes from trace level 3, original then replacement:

  | Shape | Scale | Original's packets | Replacement |
  | --- | --- | --- | --- |
  | `GpNewLaserGreen` | 220 | 857, 454 to 941, 583 | 857.8, 453.7 to 940.8, 583.1 |
  | `GpNewLaserBlue`, carried | 550 | 663, 470 to 930, 863 | 672.1, 469.9 to 929.4, 861.7 |
  | `GpGlowwp`, trail | 164 | 810, 413 to 993, 596 | 809.6, 412.2 to 992.5, 594.8 |
  | `GpGlowwyo` | 32 | 878, 377 to 887, 386 | 878.1, 376.5 to 886.8, 385.4 |
  | `GpPart2` | 20 | 896, 385 to 902, 390 | 896.4, 384.7 to 901.4, 389.9 |
  | `GpHazebom` | 1,200 | 857, 350 to 1007, 499 | 858.8, 350.0 to 1006.8, 499.3 |

  `GpHazebom` is a quad of half-width 2,001 where the impact dome stands for one of 3,012, so the dome is drawn at 0.664 of its size for it (`BURST_HAZE_SIZE`). `GpGlowwp`, `GpGlowwyo` and `GpPart2` are camera-facing sprites of the standard ±3,323. All of these packets are additive with colour 255, 255, 255 and alpha 127, unfogged.

<a id="muzzle-flash"></a>
## Muzzle flash

While this was built the question came up whether the player's craft is meant to have a muzzle flash at all, since none is seen from the cockpit. It is: the original draws `MuzzleFlash` as a part of the gun, inside the craft's own draw, for one frame per shot, on the player's craft as on others. In the cockpit view the craft model is not drawn, so its parts are not either; in the external views the flash is there. Nothing was missing or broken in the original, so there is no separate fix.

What the module guarantees instead is that it never removes the original flash without showing its own. The original's packets are held back only after the replacement's triangles have been accepted by the renderer for that same draw. With the setting on Original, with a renderer failure, or if the mesh could not be placed, the original flash draws exactly as before. The [unit test](../tests/weapon_fx.c) checks each of those cases, and the [captures](#validation) show the flash frame with the setting both ways.

<a id="diagnostics"></a>
## Diagnostics

`GP_WEAPON_FX_TRACE` in the environment, read when the setting is applied:

| Value | Output on standard error |
| --- | --- |
| unset or 0 | Only a renderer failure: `[weapon-fx] NAME: reason`, `[weapon-fx] aftermath: reason` or `[weapon-fx] cast light: reason` |
| 1 | Also a running total every 2,000 effects (every 250 at level 2 and above, since 15 December 2026, so that a short flight ends on a recent total): `[weapon-fx] replaced=… triangles=… cpu=… us each by-kind … layers-by-detail … particles=… ribbons=… lights=… missiles=… flares=… level=…`. `cpu` is the mean time spent per replaced effect, shading and submitting included (the clock is read only while tracing); the kinds are in catalogue order (fourteen since 16 December 2026; the last, `BOMBLET`, counts the frames on which a bomblet's body was followed and given its fuse, and since the body itself is never replaced these are not in `replaced`); the three numbers after `layers-by-detail` are the layers drawn from the near, middle and far versions; `particles` counts the sparks, embers and discs started (the sparks a missile sheds and its back-blast among them), `ribbons` the ribbon links, tails and lengths of lingering trail drawn, `lights` the lights handed to the renderer, `missiles` the missiles followed in flight and `flares` the lens flare discs redrawn (both since 15 December 2026), and `level` is 1 for Low and 2 for Medium. The lens flare is not a shape, so it is not in `replaced` or in the kinds. Also a line when the palettes follow a Gamma Correction level. **The line is a running total, not a closing one:** it is printed when that many more effects have been replaced, so a flight's last line stops short of the flight's end by up to that many effects. The totals quoted in the validation tables are last lines; those written before 15 December 2026 came from the 2,000 interval and are lower bounds, which is why they cannot be set beside the later ones (found on 15 December 2026, when the same route seemed to replace more bolts than before; the draw trace of level 2 gave the same 3,166 bolt draws for both players) |
| 2 | Also one `[weapon-fx-draw]` line per catalogued shape draw: tick, kind, variant, frame, depth, model, scale, position and rotation. This works with the setting on Original too, for studying the original's timing. |
| 3 | Also one `[weapon-fx-seen]` line per replaced shape: the screen box, texture coordinates, colour, blend, visibility and fog of the packets the engine submitted for it, beside the replacement's own box. This is how the sizes above were measured. |
| 4 | Also `[weapon-fx-shape]` lines for shapes that are **not** in the catalogue: one the first time such a shape is drawn (`new`) and one when it is drawn again after a pause (`again`), with the game tick, the shape's archive location and byte size, the depth, flags, scale, the resource number of the model it is a part of, how often it has been drawn, and its position. Added on 13 December 2026 to find the shapes of weapons that have no replacement yet; it is how the three later missiles' shapes were found. The location and size are what [catalog_weapon_fx.py](../scripts/catalog_weapon_fx.py) lists by name, so a line leads to a shape name |

Level 3 uses a small hook added to the renderer for this purpose, `gp_render_observe_suppressed()` in [native_render.h](../src/render/native_render.h): it shows each packet that is being held back to one observer. It draws nothing and is not installed below level 3.

`GP_WEAPON_FX_DETAIL=0`, `1` or `2`, read at the same moment, draws every layer from the near, middle or far [version](#detail) whatever its size. Any other value, or none, chooses by size. It exists to compare the versions in real frames.

Three lines are written without any switch, each once:

| Line | Meaning |
| --- | --- |
| `[effects] Effects = medium needs the full renderer; the legacy renderer runs low` | A saved Medium on the legacy renderer ([setting](#setting)) |
| `[effects] Cast light WIDTHxHEIGHT samples=N, up to 16 lights a frame` | The cast-light pass was set up, the first time an effect cast light at Medium |
| `[effects] Cast light is off: REASON` | The pass could not be set up and stays off for the session ([cast light](#cast-light)) |

<a id="video-laser"></a>
### Comparison video: the LASER (16 December 2026)

A sixth private video in the style of the [bombs' video](#video-bombs): **ORIGINAL** on the left, Medium of the final LASER build on the right under the name **RECOMMISSIONED**, each chapter first as the game draws it and then as the effects alone (each frame minus the same view flown without firing). It is made from the disc's pictures, so it stays in the ignored kit, is not published and was copied nowhere: `gp1/.local/weapon-fx-20261213/video/effects-comparison-laser.mp4` (1920 × 1080, 30 frames a second, 45.2 seconds, 1,356 frames, 46 MB, H.264, no sound).

- **What it shows.** Four chapters at 0.9 times the game's speed (captures 30 game milliseconds apart, from the press of Fire: the 1.2 s stream, the hits, the haze and the scar to its end):

  | From | Chapter | Frames, each half |
  | --- | --- | --- |
  | 0:00 | LASER, from behind (on the pad, the hits 98,600 units ahead) | 208 |
  | 0:14 | LASER, seen from ahead (the external camera; wide view at half size) | 54: the chapter ends 12 frames after the last frame in which either side adds light, because from there the hits are off the picture |
  | 0:17 | LASER, from the nose (the nose camera on the pad) | 208 |
  | 0:31 | LASER, a wall in front (the nose camera, a wall about 9,500 units ahead) | 208 |

- **Where the pictures come from.** Twelve passes, four each without firing, at Original and at Medium, on routes the kit's `video/mkroutes_laser.sh` writes from the check routes `laser-b2`, `laser-a2`, `laser-n2` and `laser-x6`, with 208 captures 30 game milliseconds apart. The no-fire and Original passes were flown on the installed x86-64 player `db89f990…`, whose Original is this build's within one step ([validation](#validation-laser)); the Medium passes on the final LASER player `3a54f283…`. Every option at its maximum. The views from behind, from the nose and at the wall are flown at 1920 × 1080 and show the middle 960 columns at their own pixels; the external camera is flown at 3840 × 2160 and shows the middle half of the picture at half size, so that the whole path of the bolts from the craft to the lower corner is in it. All twelve passes wrote their captures with no error line.
- **How it is made**, with the scripts in the kit's `video/` folder: `mkroutes_laser.sh` writes the eight routes; `fly_video_laser.sh VIEW idle|original|medium` flies one pass and keeps the chapter's window, deflated, under `video/windows-laser/`, and `fly_all_laser.sh PASS…` flies every pass that has none yet, refusing to fly with less than 40 GB free; `python3 -B video/video_laser.py build OUT.mp4` labels and encodes; `video_laser.py sheet OUT.png CHAPTER FRAME…` writes stills; `python3 -B video/light_laser.py` prints the figures below.
- **Measured in these frames** (the light each side adds over the no-fire pass, summed over the chapter's window and span, Medium divided by Original; in brackets the full-white pixels added, Medium against Original): from behind 1.03 (69,225 against 71,240); seen from ahead 1.61 (5,297 against 2,822); from the nose 0.99 (87,219 against 93,296); a wall in front 1.09 (7,164,502 against 6,979,637). Each figure is a whole chapter, flight, hits and aftermath together, so it says less about a phase than the [table by phase](#laser-targets) does.
- **Seen in the stills** taken from the finished file (21 frames, as drawn and as effects alone; `sheets/video-laser/` in the kit):
  - **From behind** the stream and the hit look much the same on both sides at this size: a red streak to the building and a red-white glow where it strikes, with a few sparks on the right. Three seconds in, the original's building is dark again and the right side still shows a small red scar where the stream struck; a second later both are dark.
  - **Seen from ahead** the difference is plainest: the original's bolts are strings of large soft red blobs; here they are smaller red glows strung on a thin gold line inside a soft red halo, with a hot glow at the front.
  - **From the nose** the bolts are alike; at the hit the original's core is white-hot and here it is red and gold with spark streaks, and three seconds in a small red scar is left on the building where the original shows nothing.
  - **At the wall in front** the original's haze shows its texture's square texels as bands and thin cross-shaped sparkles; here the red is smoother, the core white with rays of sparks, and the thrown bits are larger flat four-pointed stars (the [known weakness](#laser-targets)). Three seconds in, two dim red scars remain on the wall; at 4.8 s both sides are dark.
  - **In the effects-alone half** faint outlines of buildings show on both sides in the later frames, as in the bombs' video: the no-fire pass is not quite the same picture. At the wall the Medium side's red has dark cut-out shapes in the effects-alone half that the drawn frame does not have; they come from the subtraction's repair of clipped channels, not from the game's picture.
- **Nobody has watched it through**, so nothing in it was judged in motion. The windows are kept under `video/windows-laser/` (12 files, 1.5 GB); delete the folder when it is no longer wanted.

<a id="video-bombs"></a>
### Comparison video: BOMBLETS, BMB-1000 and BMB-500 (16 December 2026)

The brief asked for one comparison video in the style of the [last one](#video-flight), with chapters for the weapons from behind, from the side and close in front. A fifth private video does that for the three weapons that have an effect: **ORIGINAL** on the left, and the Medium level of this work on the right under the name **RECOMMISSIONED**. **FOAM has no chapter**, because the game cannot fire it ([FOAM](#foam)). The video is made from the disc's pictures, so it stays in the ignored kit and is not published: `gp1/.local/weapon-fx-20261213/video/effects-comparison-bombs.mp4` (1920 × 1080, 30 frames a second, 124.8 seconds, 3,744 frames, 198 MB, H.264, no sound). A copy is kept outside the repository, outside the repository, beside the earlier videos' copies.

- **What it shows.** Nine chapters of 13.9 seconds. Each is played twice: 208 frames as the game draws them, then the same 208 as the effects alone on black (each frame minus the same view flown without firing).

  | From | Chapter | Speed |
  | --- | --- | --- |
  | 0:00 | BOMBLETS, from behind | 0.6× |
  | 0:14 | BOMBLETS, seen from ahead | 0.6× |
  | 0:28 | BOMBLETS, close in front | 0.6× |
  | 0:42 | BMB-1000, from behind | 1.0× |
  | 0:55 | BMB-1000, seen from ahead | 1.0× |
  | 1:09 | BMB-1000, close in front | 1.0× |
  | 1:23 | BMB-500, from behind | 1.0× |
  | 1:37 | BMB-500, seen from ahead (wide view at half size) | 1.0× |
  | 1:51 | BMB-500, close in front | 1.0× |

  The bombs' chapters run at the game's own speed and hold the whole seven seconds from the release to the last fire going out. The bomblets' chapters are slowed to 0.6 times: their fall takes a fifth of a second.
- **The three views.** "From behind" is the outside view from behind the craft. "Seen from ahead" is the game's external camera, which stands ahead of and above the craft and looks back at it; it is the view the [check routes](#validation-bombs) call the side view, and the label is the earlier videos'. The game has no camera that stands level beside the craft. "Close in front" is the nose camera pitched down at the street for the two bombs, so the blast fills the picture, and for the bomblets the view from behind with the craft 10 m over the street, so the bursts fill its lower half.
- **Where the pictures come from.** Twenty-seven passes, nine each without firing, at Original and at Medium, on routes the kit's `video/mkroutes_bomb.sh` writes from the routes the effects were measured on, with 208 captures 20 game milliseconds apart for the bomblets and 33 for the bombs. The no-fire and Original passes were flown on the installed x86-64 player `ae23a209…`, whose Original is this work's by pixels ([validation](#validation-bombs)); the Medium passes on the sixth build's player `db89f990…`. The views from behind and close in front are flown at 1920 × 1080 and show the middle 960 columns at their own pixels. The external camera is flown at 3840 × 2160 and shows a 960 × 1080 window at its own pixels, or for the 500 kg bombs, whose four blasts land along the whole height of the picture, the middle half at half size. Every option is at its maximum.
- **How it is made**, with the scripts in the kit's `video/` folder:
  1. `video/mkroutes_bomb.sh` writes the eighteen routes (`routes/vb-VIEW-WEAPON.txt` and their no-fire twins).
  2. `[FINAL=players/DIR] video/fly_video_bomb.sh VIEW WEAPON idle|original|medium` flies one pass and keeps the chapter's window, deflated, under `video/windows-bomb/`; `video/fly_all_bomb.sh PASS…` flies every pass that has no windows yet, and refuses to fly with less than 9 GB free.
  3. `python3 -B video/video_bomb.py build OUT.mp4` labels and encodes; `video_bomb.py sheet OUT.png CHAPTER FRAME…` writes stills.
  4. `python3 -B video/light_bomb.py` prints the measurements below.
- **Flights.** All 27 passes ended normally with their 208 captures and no error line. **The video was built twice.** The first was made from the fifth build's Medium passes; when the sixth build replaced the fifth, its nine Medium passes were flown again and the file was built again from them, so what the video shows is the final build.
- **Measured in these frames** (the light each side adds over the no-fire pass, summed over the chapter's window and all 208 frames, Medium divided by Original):

  | Weapon | From behind | Seen from ahead | Close in front |
  | --- | --- | --- | --- |
  | BOMBLETS | 1.12 (full white 1.03) | 1.54 (1.17) | 1.27 (1.11) |
  | BMB-1000 | 1.05 (1.06) | 1.10 (1.10) | 1.16 (1.05) |
  | BMB-500 | 1.31 (1.06) | 1.25 (1.25) | 1.20 (1.03) |

  In brackets, the full-white pixels added over the no-fire pass, Medium divided by Original. The three chapters close in front are inside the brief's limits for that view, 1.3 times the light and 1.5 times the full-white area.

  Each figure is a whole chapter: release, fall, hit and aftermath together, in the chapter's window and not the whole picture. The hit carries most of the light, so these say less about a phase than the [table by phase](#bomb-targets) does, and they differ from it because the routes, the window and the span are other ones. As before, the measure counts light on top of the no-fire picture and cannot count past full white.
- **Seen in the stills** from the finished file, as drawn and as effects alone:
  - **BOMBLETS.** From the external camera the original's burst is a blue haze around a flat white patch with a straight lower edge; here it is a round blue dome with a white heart, a short flare of sparks and a ring. As it fades the original shows a small patch of fire on a dark street, and here a wide amber glow lies on the street under it. From behind and close in front the dome throws sparks and embers where the original has none.
  - **BMB-1000.** Falling, both sides show the blue light, here with a halo and, from the external camera, a thread behind it. In the blast the game's white flash fills both sides alike; the original's fire is flat sprites with straight cut edges and bands, and here it is one round burning mass with sparks at its rim. A few seconds later the original's street is dark and here a ring of small fires burns on it.
  - **BMB-500.** Falling, red lights with a halo and a thread. From the nose camera the original's shock ring is a broad band with a hard white edge and here a softer grey one, with embers inside it. After the blasts a line of small fires marks where the four bombs fell; the original's side is dark.
  - **The effects alone** make the aftermath plain: in the last third of each bomb chapter the left half is black and the right half shows the fires.
  - **In the external camera's chapters the effects-alone half shows faint outlines of buildings and their windows** on both sides. The pass without firing is not quite the same picture there; why was not looked into. It is in the subtraction and not in the game's picture.
- **The checks did not include watching it through**, so they judged nothing in it in motion; stills were taken from the finished file and from the chapters' windows. The windows are kept under `video/windows-bomb/` (27 files, 2.2 GB); delete the folder when it is no longer wanted.

<a id="video-flight"></a>
### Comparison video: missiles in flight (15 December 2026)

The user asked for "the same video as before that again shows original vs new effects". A fourth private video repeats the [third](#video-missiles) chapter for chapter, with the same views, routes, speeds and labels: **ORIGINAL** on the left, and the Medium level of this work on the right under the name **RECOMMISSIONED**. It is made from the disc's pictures, so it stays in the ignored kit and is not published: `gp1/.local/weapon-fx-20261213/video/effects-comparison-missiles-flight.mp4` (1920 × 1080, 30 frames a second, 139.5 seconds, 4,184 frames, 125 MB, H.264, no sound). A copy is kept outside the repository, outside the repository, beside the copy of the third video, which is kept.

- **What it shows.** The third video's ten chapters, and two added at the end for the IR missile and the Rockets, which gained the same trail, sparks, halo and light. Each chapter is played twice: first as the game draws it, then the effects alone on black.

  | From | Chapter | Speed |
  | --- | --- | --- |
  | 0:00 | MIS-HYP, from behind | 0.2× |
  | 0:13 | MIS-HYP, seen from ahead (wide view at half size) | 0.2× |
  | 0:21 | MIS-HYP, hit close in front | 0.2× |
  | 0:34 | MIS-FIRE, launch and trail | 0.5× |
  | 0:47 | MIS-FIRE, seen from ahead (wide view at half size) | 0.5× |
  | 0:54 | MIS-FIRE, the larger explosion | 0.4× |
  | 1:08 | MIS-FIRE, hit close in front | 0.5× |
  | 1:18 | MIS-STAR, from behind | 0.5× |
  | 1:32 | MIS-STAR, seen from ahead (wide view at half size) | 0.5× |
  | 1:39 | MIS-STAR, hits close in front (wide view at half size) | 0.5× |
  | 1:51 | IR missile, from behind (added) | 0.4× |
  | 2:07 | Rockets, from behind (added) | 0.4× |

  The chapters run a second longer in all than the third video's, because a chapter ends when its effects have gone and the lingering trail keeps some of them going longer.
- **Where the pictures come from.** The right side is the x86-64 player of the second build, `9ede7772…`, at Medium, at 3840 × 2160 with every option at maximum, flown on the third video's routes; the two added chapters use the first video's routes for the IR missile and the Rockets (`routes/video-chase-missiles-…`, `video-chase-rockets-…`: Mission 1's own weapons, no weapons editor, 240 captures 14 game milliseconds apart). The left side and the no-fire pictures of the ten chapters are the third video's own windows, kept since then: Original is unchanged, which was checked for this video by flying one of those Original passes again on this work's player (3,637 differing pixels in 103 of the 200 windows, largest step 1). The no-fire and Original passes of the two added chapters were flown on the first complete build of this work, `9ad5ff6d…`, whose Original is the same.
- **How it is made**, with three more scripts in the kit's `video/` folder:
  1. `video/fly_video_mis2.sh VIEW WEAPON idle|original|medium [keep]` flies one pass and keeps the chapter's window under `video/windows-mis2/`; `WEAPON` may also be `missiles` or `rockets`. `video/fly_all_mis2.sh` flies the twelve Medium passes and whatever no-fire and Original passes of the two added chapters are not kept yet.
  2. `python3 -B video/video_mis2.py build OUT.mp4` labels and encodes; `video_mis2.py sheet OUT.png CHAPTER FRAME…` writes stills.
  3. `python3 -B video/light_mis2.py` prints the measurements below.
- **Flights.** Sixteen for the final file: the twelve Medium passes on the second build's player, and the no-fire and Original passes of the two added chapters. All ended normally with their 200 or 240 captures. The twelve Medium passes had been flown once before, on the first complete build; its stills showed the fault described under [the filament](#filament), the code was changed, and all twelve were flown again.
- **The video was not made again for the final build.** The final players differ from the second build's in one thing, how the lens flare's discs are put together, and that draws the same triangles to the last bit ([proof](#flare-cost)). The pictures are therefore the same, and the flights of the final build agree with the second build's ([validation](#validation-flight)).
- **Measured in these frames** (the light each side adds over the no-fire pass, summed over the chapter's window and frames, Medium divided by Original; in brackets the same figure of the third video):

  | Chapter | Medium ÷ Original |
  | --- | --- |
  | MIS-HYP from behind · from ahead · close in front | 1.21 (1.18) · 1.37 (1.19) · 2.66 (2.66) |
  | MIS-FIRE launch and trail · from ahead · larger explosion · close in front | 1.36 (1.16) · 1.76 (1.06) · 1.22 (1.15) · 2.33 (2.24) |
  | MIS-STAR from behind · from ahead · close in front | 1.36 (1.27) · 1.11 (1.12) · 1.66 (1.85) |
  | IR missile from behind · Rockets from behind | 1.22 · 1.39 |

  Each figure is a whole chapter, launch, flight and hit together, and the hit carries most of the light, so the flight's own gain is larger than these show; it is measured on its own under [validation](#validation-flight). The chapters that show a flight from the side gained most (the Firestreak from 1.06 to 1.76). A Starburst bursting close in front fell from 1.85 to 1.66, which is the [crowd](#crowd) rule. The Starburst seen from ahead is all but unchanged at 1.11 because three frames of the original's own haze, as a bolt passes the lens, carry most of that chapter's light. Close hits of the hypervelocity missile and the Firestreak are as bright as before: their flashes are not a Starburst's and are not dimmed. As before, the measure counts light on top of the no-fire picture and cannot count past full white.
- **Seen in the stills.**
  - **In flight** each missile now has a thread behind it in its own colour, which is still in the air after the hit, with a few sparks beside it; the flame has a halo; from the side the Firestreak's violet trail is one continuous band with its glows on it. With the effects alone on black, the Rockets' pink threads and the IR missile's red one show where the original has nothing between its glows.
  - **The lens flare** discs are smooth rings where the original's are visibly made of square texels (the IR missile's chapter, effects alone).
  - **A Starburst bolt passing the camera** (from ahead, frames 83 to 85 of that chapter) is the original's wide blue haze with a broad pale band through it, no hard white line and no white flare. Full-white pixels on those three frames: 12,695, 15,908 and 15,523 in the original, 18,075, 21,619 and 25,760 here; the first build of this work had 59,399 on the last.
  - **A Starburst bursting close in front** is a blue-white haze with separate sparks and streaks, no longer one solid white ball.
  - **The travelling light** is faint beside the flame in these views. It was looked at in the 1080p captures instead, as Medium minus Low: the building face ahead takes a red-gold cast as the IR missile nears it ([validation](#validation-flight)). After a hit the orange afterglow stays on the wall or the pad as before.
- Stills from the finished file were checked at sixteen times, and stills of chapters' windows before the build (among them the frames of the pass above). **The checks did not include watching it through**, so they judged nothing in it in motion. mimic's remark on 15 December, after the copy was in place: "looking very nice". That is a first impression of the video, not a play test. The windows are kept under `video/windows-mis2/` (36 files; the 20 no-fire and Original windows of the ten chapters are hard links to the third video's, so the folder adds about 10 GB to that video's 18 GB); delete it, and `video/windows-mis/`, when they are no longer wanted. *(16 December 2026: in the cleanup mimic asked for, the windows of this video and of the other missile video were deflated in place without loss by the kit's `video/deflate_windows.py`, each packed copy read back and compared before the plain one was removed: 29.4 GB became 6.9 GB in the two folders together. A window is now `WINDOW.npz` with the array `w`, as the bomb video keeps its own, so `video_mis.py` and `video_mis2.py` need the loader of `video_bomb.py` before they can build again.)*

<a id="video-missiles"></a>
### Comparison video: MIS-HYP, MIS-FIRE and MIS-STAR (13 December 2026)

A third private video shows the three later missiles, made the same way as the [one below](#video) and with the same labels: **ORIGINAL** on the left, and the Medium level on the right under the name **RECOMMISSIONED**. It is made from the disc's pictures, so it stays in the ignored kit and is not published: `gp1/.local/weapon-fx-20261213/video/effects-comparison-missiles.mp4` (1920 × 1080, 30 frames a second, 110.8 seconds, 3,324 frames, 101 MB, H.264, no sound). The kit is under a hidden folder, which file managers do not show by default; on 14 December 2026 the user asked for a copy where it is easy to find, and one is kept outside the repository, outside the repository.

- **What it shows.** Ten chapters, each played twice: first as the game draws it, then the effects alone on black.

  | From | Chapter | Speed |
  | --- | --- | --- |
  | 0:00 | MIS-HYP, from behind | 0.2× |
  | 0:13 | MIS-HYP, seen from ahead (wide view at half size) | 0.2× |
  | 0:21 | MIS-HYP, hit close in front | 0.2× |
  | 0:34 | MIS-FIRE, launch and trail | 0.5× |
  | 0:47 | MIS-FIRE, seen from ahead (wide view at half size) | 0.5× |
  | 0:54 | MIS-FIRE, the larger explosion | 0.4× |
  | 1:07 | MIS-FIRE, hit close in front | 0.5× |
  | 1:18 | MIS-STAR, from behind | 0.5× |
  | 1:31 | MIS-STAR, seen from ahead (wide view at half size) | 0.5× |
  | 1:38 | MIS-STAR, hits close in front (wide view at half size) | 0.5× |

- **Where the pictures come from.** Frames of the final x86-64 player `27e821f7…` at 3840 × 2160 with every option at maximum, in the same three views as before (from the side, from behind, and "near" with the nose pitched down for 230 ms). Each side is a 960 × 1080 window of the frame at its own pixels, or twice that window with every four pixels averaged into one where the table says half size. The captures are 7 game milliseconds apart for MIS-HYP, 16 for MIS-FIRE and MIS-STAR and 14 for the larger explosion.
- **How it is made**, with the kit's `video/` scripts for these weapons, which reuse `video.py`:
  1. `python3 -B video/mkroutes_mis.py` writes one route per view, weapon and pass under `routes/video-mis-…`: Mission 1's start, the view, the [weapons editor](DEBUG-TOOLS.md) on key B arming three rounds of the missile, two taps of Weapon Select, Fire held for 150 ms (one launch), and 200 captures. The route for the larger explosion is `fire-burst.txt` with its captures taken from 1.9 s after Fire went down.
  2. `video/fly_video_mis.sh VIEW WEAPON idle|original|medium [keep]` flies one pass with `[DebugKey] Weapons = 48` in its private settings file and keeps only the chapter's window; `video/fly_all_mis.sh` flies all thirty. `VIEW` is `chase`, `side` or `near`; `WEAPON` is `hyp`, `fire`, `star` or `fire-burst` (`chase` only).
  3. `python3 -B video/video_mis.py build OUT.mp4` labels and encodes; `video_mis.py sheet OUT.png CHAPTER FRAME…` writes stills; `python3 -B video/light_mis.py` prints the measurements below.
- **Flights.** Thirty: a no-fire, an Original and a Medium pass of ten routes, each with a private home, settings file and saves and silent audio. All ended normally with their 200 captures.
- **Measured in these frames** (the light each level adds over the no-fire pass, summed over the chapter's window and frames, Medium divided by Original):

  | Chapter | Medium ÷ Original |
  | --- | --- |
  | MIS-HYP from behind · from ahead · close in front | 1.18 · 1.19 · 2.66 |
  | MIS-FIRE launch and trail · from ahead · larger explosion · close in front | 1.16 · 1.06 · 1.15 · 2.24 |
  | MIS-STAR from behind · from ahead · close in front | 1.27 · 1.12 · 1.85 |

  At a distance and from the side the new effects add about a fifth more light than the original's. **Close in front they add about twice as much**, as the Rockets and the IR missile do in the earlier video (their hit and explosion shapes are the same ones). The measure counts light on top of the no-fire picture, and where the picture is already at full white nothing more can be counted, so these ratios understate the brightest frames.
- **Seen in the stills.**
  - **A Starburst bolt passing the camera** (from ahead, two or three frames at a time): the original floods the view with a wide blue haze; Recommissioned shows the same haze with a sharp white line through it, the bolt's filament at close range. It is the most different single picture in the video.
  - **A Starburst bursting close in front** is a white ball with blue streaks where the original is a wispier haze ([validation](#validation-missiles)).
  - After a hit on the far wall an orange afterglow stays on the wall at Medium, as it does for the Rockets.
- Stills from the finished file were checked at six times, and stills of every chapter's windows before the build; nobody has watched it through. The windows (18 GB under `video/windows-mis/`) are kept this time, so that the video can be built again with other wording or other chapters without flying again; delete that folder when it is no longer wanted. *(16 December 2026: in the cleanup mimic asked for, the windows of this video and of the other missile video were deflated in place without loss by the kit's `video/deflate_windows.py`, each packed copy read back and compared before the plain one was removed: 29.4 GB became 6.9 GB in the two folders together. A window is now `WINDOW.npz` with the array `w`, as the bomb video keeps its own, so `video_mis.py` and `video_mis2.py` need the loader of `video_bomb.py` before they can build again.)*

<a id="video"></a>
### Comparison video

A private video puts the levels side by side. It was made on 13 December 2026 when the user asked, while this version was being built, to "recreate the video showing new effects vs original". It is made from the disc's pictures, so it stays in the ignored kit and is not published: `gp1/.local/weapon-fx-20261213/video/effects-comparison-recommissioned.mp4` (1920 × 1080, 30 frames a second, 111.4 seconds, 3,342 frames, 86 MB, H.264, no sound). The [first video](#video-first) is beside it.

**In the video the Medium level is called "Recommissioned".** After seeing the first build of it the user asked to "just edit the video so instead of medium it says "recommissioned"". The labels read ORIGINAL and RECOMMISSIONED, and LOW and RECOMMISSIONED in the closing chapters, whose captions read "Low against Recommissioned". Only the video's wording changed: the setting's value is still **Medium**, and below "Medium" means what the video labels Recommissioned. The build as first made, labelled MEDIUM, is kept beside it as `effects-comparison-medium.mp4` (93 MB).

- **What it shows.** Twelve chapters.
  - Nine with **Original on the left and Medium on the right**, each played twice: first as the game draws it, then the effects alone on black. The Cannon seen from ahead, its tracers passing the camera, its hits on the far wall, and its hits close in front; the Rockets at the far wall and close in front; the IR missile's launch, its burst, and the missile close in front.
  - Three with **Low on the left and Medium on the right**, as the game draws it: the Cannon, the Rockets and the IR missile close in front. The last two are a wide view at half size, so that the pad and the walls that Medium lights are in the picture.
- **Where the pictures come from.** Frames of the final x86-64 player `13ff99f0…` at 3840 × 2160 with every option at maximum. Three views: from the side, from behind, and "near", which is the view from behind with the nose pitched down for 230 ms so that shots strike the pad a short way in front. Each side of the picture is a 960 × 1080 window of the frame at its own pixels; where the caption says so it is half that window with every pixel doubled, or twice that window with every four pixels averaged into one. The captures are 7 game milliseconds apart for the Cannon and 14 for the other two weapons, so the video runs at 0.2 and 0.4 of the game's speed.
- **How it is made**, with three scripts in the kit's `video/`:
  1. `python3 -B video/mkroutes.py` writes one route per view, weapon and pass under `routes/video-…`: Mission 1's start, the view and the weapon chosen with key taps, Fire held for about half a second, and 240 captures. A route holds at most 512 steps, which is why there are 240.
  2. `video/fly_video.sh VIEW WEAPON idle|original|low|medium` flies one pass with `fly.py`, then keeps only the windows the chapters show (`video.py crop`, as arrays under `video/windows/`) and deletes the pass's 240 frames, which are 6 GB. `idle` is the same route without Fire. `VIEW` is `side`, `chase` or `near`; `WEAPON` is `cannon`, `rockets`, `missiles` or `missiles-burst`. A last argument `keep` leaves the frames in place, for choosing a window.
  3. `python3 -B video/video.py build OUT.mp4` labels the windows and encodes with `ffmpeg`. `video.py sheet OUT.png CHAPTER FRAME…` writes still frames instead. The name a level is shown under is in the script's `SHOWN` table, which now maps `medium` to Recommissioned.
  4. The delivered file was not built again for the new wording, because the windows had been deleted. `python3 -B video/relabel.py IN.mp4 OUT.mp4` decodes the finished video, draws every label and caption again as a solid black box over the old translucent one, in the same place and type, and encodes with the same settings. Compared with its source on ten frames, the picture outside the labels differs by a mean of at most 1.1 of 255 (the second encoding), and the label strips at the chapter boundaries were read: no "Medium" remains.
- **Flights.** Twenty-seven, each with a private home, settings file and saves: a no-fire, an Original and a Medium pass of five far routes, and a no-fire, an Original, a Low and a Medium pass of the three near routes. All ended normally with their 240 captures.
- **"The effects alone"** is each frame minus the frame of the same route flown without firing. Weapon light is added to the picture, so the difference is the light the fire adds; at Medium that includes the glare and the light cast on the surroundings, as it should. It is close, not exact, for the reasons given for the [first video](#video-first): it also holds the light the original engine itself puts on the world at a launch or an explosion, which is the same at every level; where the picture is at full brightness the added light cannot be measured; and the passes of one route start the mission up to a second of game clock apart, so traffic leaves faint traces and the two sides are not at exactly the same moment of an effect. The Low against Medium chapters have no such pass.
- **Measured in these frames** (the light each level adds over the no-fire pass, summed over the chapter's window and frames, Medium divided by Original):

  | Chapter | Medium ÷ Original |
  | --- | --- |
  | Cannon from ahead, tracers passing, hits on the far wall | 2.31, 2.23, 2.17 |
  | Cannon, hits close in front | 1.44 |
  | Rockets, far wall; close in front | 1.26; 2.38 |
  | IR missile launch; burst; close in front | 0.96; 1.39; 1.71 |

  The first version measured 1.55 to 1.62 and 1.28 for the Cannon, 1.02 for the Rockets and 0.94 to 0.95 for the missile, so this version adds clearly more light everywhere but at the missile's launch. **The Cannon's tracer at Medium adds more than twice the original's light**; whether that is still the original look is for a play test to say ([limits](#limits)). Medium against Low, measured against each pixel's darkest frame for want of a no-fire comparison at the same window, adds 1.07 times Low's light for the Cannon, 1.01 for the Rockets and 1.04 for the missile: glare and cast light are local, and small in the sum.
- Stills from the finished file were checked in six chapters; nobody has watched it through. The windows (20 GB) were deleted after the build. Steps 1 to 3 recreate them, and a video built that way carries the new wording with translucent label boxes, as before.

<a id="video-first"></a>
### The first comparison video (13 December 2026, the first version)

Kept as written; the script and routes have since changed as described [above](#video), so the commands in this passage are the first version's. A private video puts Original and Remastered side by side, made on 13 December 2026 when the user asked for "a simple comparison video of the effects isolated that clearly shows the differences". It is made from the disc's pictures, so it stays in the ignored kit and is not published: `gp1/.local/weapon-fx-20261213/video/weapon-effects-comparison.mp4` (1920 × 1080, 30 frames a second, 49.8 seconds, 32 MB, no sound).

- **What it shows.** Six chapters: the Cannon seen from ahead, its tracers passing the camera, and its hits on the wall; the Rockets; the IR missile's launch, and its burst. Each chapter plays twice with Original on the left and Remastered on the right: first as the game draws it, then the effects alone on black.
- **Where the pictures come from.** Frames of the x86-64 player `aa71814d…` at 3840 × 2160 with every option at maximum, from the side view for the first two chapters and the view from behind for the others. Each side shows a 960 × 1080 window of the frame at its own pixels; the hits chapter shows half that window with every pixel doubled. The captures are 7 game milliseconds apart for the Cannon and 14 for the other two weapons, so the video runs at 0.2 and 0.4 of the game's speed.
- **How it is made**, with three scripts in the kit's `video/`:
  1. `python3 -B video/mkroutes.py` writes one route per view, weapon and pass under `routes/video-…`: Mission 1's start, the view and the weapon chosen with key taps, Fire held for about half a second, and 240 captures. A route holds at most 512 steps, which is why there are 240.
  2. `video/fly_video.sh VIEW WEAPON idle|original|remastered` flies one pass with `fly.py` and writes its frames to `captures/v-VIEW-WEAPON-PASS/`. `idle` is the same route without Fire. `VIEW` is `side` or `chase`; `WEAPON` is `cannon`, `rockets`, `missiles` or `missiles-burst`.
  3. `python3 -B video/video.py build OUT.mp4` cuts the windows, labels them and encodes with `ffmpeg` (H.264). `video.py sheet OUT.png CHAPTER FRAME…` writes still frames instead.
- **"The effects alone"** is each frame minus the frame of the same route flown without firing. Weapon light is added to the picture, so the difference is the light the fire adds. It is close, not exact:
  - It also holds the light that the game's own explosions cast on the buildings and the ground, which is the same with both settings.
  - Where the picture reaches full brightness the added light cannot be measured. The white core of an explosion is shown white, and a bright sign or lit window behind a glow takes the light measured around it (`isolate()` in `video.py`), so a faint trace of the background's shape can remain.
  - The three passes do not start the mission at the same game clock (up to 2.2 s apart here), so moving traffic leaves faint traces.

  An exact view would need a diagnostic that draws only the effect shapes. There is none.
- **The flight tool marks six of these fifteen flights as failed.** Writing a 25 MB frame makes some frames longer than its timing check allows. The flights themselves completed: each wrote its 240 captures and the game exited normally.
- **Measured in these frames** (the light each setting adds over the no-fire pass, summed over the chapter's window and frames, Remastered divided by Original): Rockets 1.02, the missile's launch 0.94 and its burst 0.95, but the Cannon 1.55 to 1.62 in the side view and 1.28 from behind. The Remastered tracer is wider and brighter than the original, most of all in its red tail. That is a difference to tune, recorded under [limits](#limits). Seen in the stills and not measured: the missile burst's shock ring is a thin bright shell in the original and a thicker, dimmer ring in Remastered.
- The 4K captures (84 GB from the fifteen flights) were deleted after the build. The three steps above recreate them.

## Failure behaviour

- A shape that is not in the catalogue, or whose transform cannot be read, is not touched.
- If the engine's camera values are unreadable or not finite, the effect is not replaced and the original draws.
- If the renderer refuses a layer, the reason is logged. If nothing of the mesh was accepted the original draws; if part was, the original is held back so the two are not drawn over each other.
- A layer larger than the runtime's limits is skipped. The bake and the unit test both prevent one from being shipped.
- Any vertex that is not finite stops that layer before submission.
- The aftermath and the ribbon are drawn only while the engine's camera values are readable; a full particle pool starts nothing new; if the renderer refuses one of their draws the reason is logged once (`[weapon-fx] aftermath: reason`). None of this holds any original effect back: the aftermath replaces nothing.
- Cast light that cannot be set up is turned off for the session with one log line, and only it ([cast light](#cast-light)). A frame in which Medium was just chosen without multisampling has no readable depth yet and is not lit; the next one is.
- On the legacy renderer Medium runs as Low and says so ([setting](#setting)).
- **Surface marks (16 December 2026).** An atlas that cannot be made or a refused draw turns the marks off for the session with one line, `[marks] Marks are off: reason`; a hit with no static surface behind it lays nothing; full pools drop the newest ([surface marks](#marks)). *Later that day:* a cannon or laser hit whose surface is not found, or not answered in four frames, stands where the original put it; with the marks off nothing waits ([on the surface](#marks-surface)).
- **A missile's flight (15 December 2026).** A flame whose record cannot be kept (all 32 in use) takes the record that was drawn longest ago. A trail point that is needed while all 448 are alive takes the oldest one's place, which shortens that trail by a length. A missile with no velocity yet (its first draw, or after a gap) leaves no point, sheds nothing and throws no back-blast on that frame. None of this holds any original effect back.
- **The lens flare.** `flare_draw()` declines a packet it does not fully understand: any blend but additive, anything but four corners forming an upright rectangle, a size or texture layout that is not finite and sane. The engine's own sprite is then drawn, as it is at Original. If the renderer refuses the fan, the sprite is drawn too. An image that is not one of the four fingerprints (a modified data file, for example) is never tagged, and its discs stay the engine's. If tagging a texture fails at upload, the texture load fails with the renderer's own error, as it does for any other upload error.

<a id="performance"></a>
## Performance

<a id="performance-laser"></a>
### LASER (16 December 2026; measured before the install of 13:36)

**In short** (1920 × 1080, every option at maximum, the development desktop): Original costs nothing. While a laser stream is in the air, Low adds **0.36 ms to a 7.41 ms frame (4.9 %)** and Medium 0.28 ms (3.7 %): 135 frames a second become 129 and 130. The installed build, flown alternately in the same sitting, adds 0.17 ms and 0.13 ms on the same route, because it already redraws the spike and the thrown bits. **So one laser stream costs about 0.15 to 0.2 ms a frame more than the installed build does**, which is at the edge of what can be told here: with nothing fired, the levels read −0.12 to +0.11 ms from Original. Over the stream and the 5.4 s after it together (haze, scar, recharge) the LASER build adds 0.18 and 0.09 ms, the installed build 0.06 and −0.01 ms.

**How it was measured.** As [the bombs](#performance-bombs): the same machine, 1920 × 1080 offscreen, every option at its maximum, a fixed 7 ms game step, no frame limit, no captures and no trace, nothing else running (the load was checked first, and nothing but document editing ran during the sitting). The route is `laser-time.txt` (written by the kit's `mklasertime.py`): Mission 1 from behind on the pad, the LASER armed in the weapons editor as on the check routes; 2.5 s of waiting and 2.5 s of idle; then three times a stream, Fire held 1.2 s and 0.4 s more while the last bolts reach the building 98,600 units ahead (part "stream"), and 5.4 s for the haze, the scar and the recharge (part "after"). Its twin with captures, flown once at Original with the level-2 trace, drew 36 bolts and 36 hazes: three full streams of twelve. The final LASER player (`3a54f283…`) and the installed player (`db89f990…`, the same bytes as `build/gpolice-native`) were flown **alternately in one sitting**, four flights with each level for each, 24 flights, all ended normally (`time_laser_all.sh`, which runs the bombs' `time_bomb.sh`; `timing_laser.py tlzfin` and `tlzinst` print the tables).

| Part of the route | Frames | Original | Low | Medium | Installed build: Low | Installed build: Medium |
| --- | --- | --- | --- | --- | --- | --- |
| Idle | 358 | 7.29 ms | 7.39 ms (+0.11 ms) | 7.28 ms (−0.00 ms) | −0.01 ms | −0.12 ms |
| Stream | 690 | 7.41 ms (135 frames a second) | 7.78 ms (129), +0.36 ms, 4.9 % | 7.69 ms (130), +0.28 ms, 3.7 % | +0.17 ms (2.4 %) | +0.13 ms (1.8 %) |
| After | 2,316 | 7.30 ms | 7.43 ms (+0.13 ms) | 7.34 ms (+0.04 ms) | +0.03 ms | −0.05 ms |
| Stream and after | 3,006 | 7.33 ms | 7.51 ms, +0.18 ms, 2.5 % | 7.42 ms, +0.09 ms, 1.3 % | +0.06 ms (0.8 %) | −0.01 ms (−0.1 %) |

The installed build's columns are differences from its own Original flights of the same sitting (7.30 ms in the stream, 137 frames a second; 134 at Low and 134 at Medium).

**Reading it.**

- **Original costs nothing.** The two players' Original flights are 7.41 and 7.30 ms in the stream, 7.33 and 7.29 ms over stream and after, inside the spread of single flights (7.22 to 7.52 ms in the stream).
- **Idle is the measure of the scatter**: −0.12 to +0.11 ms with nothing fired.
- **The stream is where the cost is.** Single flights of the LASER build in the stream: Low 7.63 to 7.92 ms, Medium 7.65 to 7.76 ms, against 7.33 to 7.55 and 7.32 to 7.60 ms for the installed build. The difference of about 0.15 to 0.2 ms holds across those ranges but not by much.
- **Medium is not dearer than Low here**, as before: the cast light of bolts, hits and scars does not show in the frame time.
- **In the module's own clock** (the trace's `cpu` figure, a mean per replaced effect that includes shading and submitting): 17.2 µs at Medium and 14.4 µs at Low in the final player's `laser-b2` flights (the tuning player's gave 14.6 and 15.1, so the figure moves by a few microseconds between flights). A 12-bolt stream replaces 6,086 effects, so one bolt over its whole life is about 507 replaced draws, about 7 to 9 ms of CPU in all spread over its frames, and starts about 17 particles. In a sustained stream about 92 of the 512 particles are alive, about 4 of the 64 bolt records are in use, and at Medium about 8 of the 16 lights a frame.
- The frame is twice as long as on the bombs' route, because this route looks along the city from the pad, as the missiles' did.

**Not measured:** the i686 player, the legacy renderer, any other machine, and a longer stream than 1.2 s (in the check flights a longer hold of Fire ended when the laser's charge ran out, about 1.2 s in). The ThinkPad T43 waits for the release preparation, as before.

<a id="performance-bombs"></a>
### What falls: BOMBLETS, BMB-1000 and BMB-500 (16 December 2026; measured before the install of 09:22)

**In short** (1920 × 1080, every option at maximum, the development desktop): Original still costs nothing. While the three weapons are dropped in turn, Low adds **0.44 ms to a 3.50 ms frame (12.6 %)** and Medium 0.42 ms (12.0 %): 286 frames a second become 254 and 255. The installed version, flown alternately in the same sitting, adds 0.33 ms and 0.36 ms on the same route. **So this work costs between nothing and 0.1 ms a frame more than the installed version.** This sitting gave 0.11 ms more at Low and 0.06 ms more at Medium; the sitting of the fifth build, whose code differs by one loop that runs once for each blast, gave 0.02 ms more and 0.01 ms less. Single flights of one player at one level differ by 0.1 to 0.2 ms over the three weapons, so no more can be told than that. The percentage is larger than the missiles' 5 % because the frame is half as long: the route looks down at a street, not along the city.

**How it was measured.** As [the missiles in flight](#performance-flight): the same machine, 1920 × 1080 offscreen, every option at its maximum, a fixed 7 ms game step, no frame limit, no captures and no trace, nothing else running. The route is `bomb-time.txt` (written by the kit's `mkbombtime.py`): Mission 1 from behind; the weapons editor arms BOMBLETS (24 rounds), BMB-1000 and BMB-500 (8 each); the craft stops over the street, sinks, pitches down and waits 2.5 s; then for each weapon in turn, BMB-500, BMB-1000, BOMBLETS, Fire is held (1.2 s for the 500 kg bombs and the bomblets, 0.2 s for the one 1000 kg bomb) and the rest of seven seconds is flown. The sixth build's player (`db89f990…`) and the installed version's player (`ae23a209…`, the same bytes as the installed `build/gpolice-native`) were flown **alternately in one sitting**, four flights with each level for each, 24 flights, so that drift over the sitting falls on both (`time_bomb_all.sh`; `timing_bomb.py tbfin` and `tbinst` print the tables). All 24 flights ended normally.

| Part of the route | Frames | Original | Low | Medium | Installed version: Low | Installed version: Medium |
| --- | --- | --- | --- | --- | --- | --- |
| Idle | 358 | 4.59 ms | 4.47 ms (−0.12 ms) | 4.58 ms (−0.01 ms) | −0.01 ms | +0.05 ms |
| BMB-500 | 1,003 | 3.76 ms | 4.43 ms (+0.67 ms, 17.8 %) | 4.42 ms (+0.66 ms, 17.5 %) | +0.51 ms (13.6 %) | +0.64 ms (17.1 %) |
| BMB-1000 | 1,003 | 3.57 ms | 3.91 ms (+0.34 ms, 9.4 %) | 3.81 ms (+0.24 ms, 6.6 %) | +0.24 ms (6.8 %) | +0.17 ms (4.8 %) |
| BOMBLETS | 1,003 | 3.17 ms | 3.48 ms (+0.32 ms, 10.1 %) | 3.53 ms (+0.37 ms, 11.6 %) | +0.25 ms (7.9 %) | +0.28 ms (8.9 %) |
| All three | 3,009 | 3.50 ms (286 frames per second) | 3.94 ms (254), +0.44 ms, 12.6 % | 3.92 ms (255), +0.42 ms, 12.0 % | +0.33 ms (9.6 %) | +0.36 ms (10.4 %) |

The installed version's columns are differences from its own Original flights of the same sitting (3.46 ms over the three parts, 289 frames a second; 264 at Low and 262 at Medium).

**Reading it.**

- **Original costs nothing.** The two players' Original flights are 3.50 and 3.46 ms over the three parts, inside the spread of single flights (3.38 to 3.57 ms).
- **Idle is the measure of the scatter.** Nothing is fired there, yet the levels read −0.12 to +0.05 ms from Original. A difference of that size in the other rows says nothing.
- **Most of the cost is the explosion, which both versions replace.** The 500 kg bombs are the dearest part, 0.66 to 0.67 ms a frame while several blasts burn at once, and the installed version's Medium costs 0.64 ms there: it already redraws every fireball of a blast as a mesh. On the check route with four 500 kg bombs both versions replace the same 8,049 shapes, 5,962 of them fireballs ([counters](#validation-bombs)). What this work adds on top, the fall, the debris, the scorch and the fires, is the 0.0 to 0.1 ms above.
- **Medium is not measurably dearer than Low.** Medium reads 0.10 ms under Low for the 1000 kg bomb and 0.05 ms over it for the bomblets, which is the scatter; the glare and the cast light of a falling bomb and of a scorch do not show in these figures.
- **The worst single flight** of this work was 4.52 ms a frame over the 500 kg bombs' part (221 frames a second) against 3.62 to 3.91 ms for Original.

**The fifth build's sitting**, for comparison (same route, same method, the day's earlier sitting; its player `9e2d7f19…`): Original 3.50 ms; Low +0.42 ms (12.1 %), Medium +0.38 ms (10.7 %); the installed version +0.40 ms (11.6 %) and +0.39 ms (11.5 %) over its own Original of 3.41 ms. By part, this work against the installed version at Low and Medium: BMB-500 +0.63 and +0.64 against +0.62 and +0.65 ms; BMB-1000 +0.33 and +0.17 against +0.27 and +0.30 ms; BOMBLETS +0.30 and +0.31 against +0.30 and +0.23 ms.

**Not measured:** the i686 player, the legacy renderer and any other machine. The frame is drawn the same way there, so the cost should be of the same kind, but no figure stands behind that. The ThinkPad T43 waits for the release preparation, as the earlier work's measurements do.

<a id="performance-flight"></a>
### Missiles in flight (15 December 2026; installed that day at 18:42)

**In short** (1920 × 1080, every option at maximum, the development desktop): Original still costs nothing. While the three later missiles fire in turn at a distance, Low adds **0.41 ms to a 7.44 ms frame (5.5 %)** and Medium 0.40 ms (5.4 %): 134 frames a second become 128. The installed version, flown alternately in the same sitting, adds 0.29 ms and 0.34 ms there. **So this work costs about 0.1 ms a frame more than the installed version over the three missiles.** One part stands clear of the scatter: the Firestreak's, 0.3 to 0.4 ms dearer than the installed version's, about half of it the redrawn lens flare. The IR missile's flight, which has the lens flare in view from start to end, costs 0.9 to 1.0 ms a frame where the installed version's costs 0.75 ms. Fired at something close, the two versions cannot be told apart.

These are the figures of the final build. The second build cost more (0.52 and 0.56 ms over the three missiles, 1.3 ms for the IR missile); the difference is the lens flare, which was found by this measurement and [made cheaper](#flare-cost) without changing a triangle.

**How it was measured.** As [the earlier work](#performance-missiles): the same machine, 1920 × 1080 offscreen, every option at its maximum, a fixed 7 ms game step, no frame limit, no captures and no trace, nothing else running, and the same route `mis-time.txt` (two seconds idle, 1.2 s of fire with the Cannon and with the Rockets, then Fire held for three seconds with MIS-STAR, MIS-FIRE and MIS-HYP in turn at the far wall, each followed by 2.5 s). What is new is the pairing: the player of this work and the installed version's player (`0ae9a397…`, the same bytes as the installed `build/gpolice-native`) were flown **alternately in one sitting**, four flights with each level for each, so that drift over the sitting falls on both (`time_mis3a.sh`; `timing_mis.py t3new` and `t3head` print the tables). The final x86-64 player is `ae23a209…`.

| Part of the route | Frames | Original | Low | Medium | Installed version: Low | Installed version: Medium |
| --- | --- | --- | --- | --- | --- | --- |
| Idle | 286 | 7.26 ms | 7.33 ms (+0.07) | 7.25 ms (−0.01) | −0.06 ms | +0.01 ms |
| Cannon | 387 | 7.35 ms | 7.47 ms (+0.12 ms, 1.6 %) | 7.60 ms (+0.25 ms, 3.4 %) | +0.17 ms (2.3 %) | +0.17 ms (2.3 %) |
| Rockets | 474 | 7.41 ms | 7.70 ms (+0.29 ms, 3.9 %) | 7.86 ms (+0.45 ms, 6.1 %) | +0.47 ms (6.4 %) | +0.29 ms (4.0 %) |
| MIS-STAR | 874 | 7.50 ms | 8.04 ms (+0.54 ms, 7.2 %) | 8.00 ms (+0.50 ms, 6.7 %) | +0.50 ms (6.7 %) | +0.43 ms (5.7 %) |
| MIS-FIRE | 874 | 7.38 ms | 7.91 ms (+0.53 ms, 7.2 %) | 7.91 ms (+0.53 ms, 7.2 %) | +0.11 ms (1.5 %) | +0.26 ms (3.5 %) |
| MIS-HYP | 874 | 7.43 ms | 7.58 ms (+0.15 ms, 2.0 %) | 7.61 ms (+0.17 ms, 2.3 %) | +0.25 ms (3.4 %) | +0.34 ms (4.6 %) |
| All three | 2,622 | 7.44 ms (134 frames per second) | 7.84 ms (128), +0.41 ms, 5.5 % | 7.84 ms (128), +0.40 ms, 5.4 % | +0.29 ms (3.9 %) | +0.34 ms (4.6 %) |

The installed version's columns are differences from its own Original flights of the same sitting (7.34 ms over the three missile parts).

**The weapons Mission 1 carries** (`fx-time.txt`, the route of the [levels' measurements](#performance-levels): the Cannon, the Rockets and the IR missile at the far wall; two flights with each level for each player, alternately; `time_mis3b.sh`, `timing_levels.py t3fnew` and `t3fhead`):

| Part | Frames | Original | Low | Medium | Installed version: Low | Installed version: Medium |
| --- | --- | --- | --- | --- | --- | --- |
| Cannon | 572 | 7.30 ms | 7.43 ms (+0.13 ms, 1.8 %) | 7.43 ms (+0.13 ms, 1.8 %) | +0.18 ms (2.4 %) | +0.21 ms (2.9 %) |
| Rockets | 731 | 7.36 ms | 7.73 ms (+0.37 ms, 5.0 %) | 7.81 ms (+0.45 ms, 6.1 %) | +0.26 ms (3.4 %) | +0.29 ms (3.9 %) |
| IR missile | 874 | 7.60 ms | 8.49 ms (+0.89 ms, 11.7 %) | 8.60 ms (+0.99 ms, 13.1 %) | +0.74 ms (10.0 %) | +0.75 ms (10.1 %) |
| All firing | 2,177 | 7.44 ms (134 frames per second) | 7.96 ms (126), +0.52 ms, 6.9 % | 8.03 ms (125), +0.58 ms, 7.8 % | +0.43 ms (5.8 %) | +0.45 ms (6.1 %) |

**Fired at something close** (`mis-time-close.txt`; two flights with each level for each player, alternately):

| Part | Original | Low | Medium | Installed version: Low | Installed version: Medium |
| --- | --- | --- | --- | --- | --- |
| MIS-STAR | 6.56 ms | 7.27 ms (+0.71 ms, 10.9 %) | 7.13 ms (+0.57 ms, 8.7 %) | +0.40 ms (6.1 %) | +0.59 ms (9.0 %) |
| MIS-FIRE | 6.60 ms | 6.83 ms (+0.22 ms, 3.4 %) | 6.72 ms (+0.12 ms, 1.8 %) | −0.01 ms | +0.21 ms (3.2 %) |
| MIS-HYP | 6.44 ms | 6.87 ms (+0.44 ms, 6.8 %) | 6.79 ms (+0.36 ms, 5.6 %) | +0.20 ms (3.0 %) | +0.20 ms (3.1 %) |
| All three | 6.53 ms (153 frames per second) | 6.99 ms (143), +0.46 ms, 7.0 % | 6.88 ms (145), +0.35 ms, 5.3 % | +0.20 ms (3.0 %) | +0.34 ms (5.1 %) |

**How far to trust it.** Single flights of one level differ by 0.2 to 0.4 ms in a part. Within one sitting the two players' Original flights, which draw the same pictures, differ by up to 0.2 ms in a part (MIS-HYP on the far route: 7.43 and 7.23 ms), and the idle part differs by up to 0.07 ms between levels with four flights and by 0.3 ms with two. So with four flights a difference under about 0.15 ms means nothing, and with two flights one under 0.3 ms. By that measure:

- **The Firestreak's part at a distance is dearer than the installed version's**, by 0.3 to 0.4 ms. It was in both sittings.
- **The IR missile's part is probably dearer**, by 0.15 to 0.25 ms, with two flights.
- **Nothing else can be told apart**: not the Starburst's and the hypervelocity missile's parts, not the Cannon's and the Rockets', not the close route (0.46 against 0.20 ms at Low, 0.35 against 0.34 ms at Medium, with two flights; the second build's sitting gave 0.34 against 0.39 and 0.37 against 0.33).

**The second build, and how the lens flare was found.** The second build (`9ede7772…`) was measured the same way first (`time_mis2a.sh`, `time_mis2b.sh`):

| Part of the far route | Original | Low | Medium | Installed version: Low | Installed version: Medium |
| --- | --- | --- | --- | --- | --- |
| Cannon | 7.32 ms | +0.24 ms (3.3 %) | +0.27 ms (3.7 %) | −0.04 ms | +0.14 ms |
| Rockets | 7.50 ms | +0.33 ms (4.4 %) | +0.38 ms (5.0 %) | +0.12 ms | +0.09 ms |
| MIS-STAR | 7.54 ms | +0.58 ms (7.7 %) | +0.64 ms (8.5 %) | +0.40 ms (5.4 %) | +0.38 ms (5.1 %) |
| MIS-FIRE | 7.41 ms | +0.73 ms (9.8 %) | +0.71 ms (9.6 %) | +0.21 ms (2.8 %) | +0.12 ms (1.6 %) |
| MIS-HYP | 7.36 ms | +0.25 ms (3.4 %) | +0.34 ms (4.6 %) | +0.24 ms (3.4 %) | +0.27 ms (3.8 %) |
| All three | 7.44 ms | +0.52 ms (7.0 %) | +0.56 ms (7.6 %) | +0.28 ms (3.8 %) | +0.26 ms (3.5 %) |

On the route of Mission 1's weapons the second build's IR missile cost +1.32 ms (17.8 %) at Low and +1.24 ms (16.7 %) at Medium against the installed version's +0.69 and +0.58 ms, and all firing +0.78 and +0.73 ms against +0.39 and +0.37 ms.

The Firestreak and the IR missile are the two missiles with a lens flare in view while they fly away from the camera. To test that, both players were flown at Low with Graphics Setup's **Lensflare** off, four flights each, alternately (`flare_mis2.sh`); the engine then draws no disc and the module redraws none (the IR missile's route with the option off counts `flares=0` where it counts 1,395 with it on, and every other counter but the triangles is the same). Frame times at Low, in milliseconds:

| Part of the far route | Lensflare on: second build | Lensflare on: installed version | Lensflare off: second build | Lensflare off: installed version |
| --- | --- | --- | --- | --- |
| Cannon | 7.57 | 7.31 | 7.46 | 7.46 |
| Rockets | 7.82 | 7.65 | 7.78 | 7.74 |
| MIS-STAR | 8.12 | 7.83 | 8.09 | 7.86 |
| MIS-FIRE | 8.14 | 7.58 | 7.73 | 7.55 |
| MIS-HYP | 7.61 | 7.48 | 7.68 | 7.59 |

With the lens flare the Firestreak's part differed by 0.56 ms between the two players, without it by 0.17 ms; no other part moved by more than the scatter. The lens flare's disc building was then rewritten ([how](#flare-cost)), which took the Firestreak's part from 0.73 to 0.53 ms over Original at Low and the IR missile's from 1.32 to 0.89 ms.

**Where it goes.** Not profiled: the machine does not allow the profiler to an ordinary user, so this is from the measurements above and the module's counters.

- **The lens flare**, about 0.2 ms a frame of the Firestreak's part and probably a like amount of the IR missile's, after the rewrite. It is the discs' triangles on their way through the renderer's packet path: on the IR missile's capture route the discs are 1.03 million of the module's 1.83 million triangles.
- **The layers a missile has gained** (the halo around every flame and trail glow, the bolt's aura and head, the flame's corona) and the lingering trail's lengths: about 0.2 ms in the Firestreak's part with the lens flare off, and within the scatter for the Starburst and the hypervelocity missile. On the far capture route the module's last counter line shows 13.8 million triangles where the installed version's shows 8.7 million, and its own time for each effect, with captures and trace on, 42 µs where the installed version's shows 33 µs.
- **The travelling light** does not show: Medium costs what Low costs, within the scatter, on every route.

**Not measured.** As before: no old hardware, nothing at 3840 × 2160, no separate GPU time, no frame-time flight of the i686 player or of the legacy renderer. On a slow processor the lens flare's triangles and the added layers will weigh more than here; the ThinkPad T43's turn comes with the Beta 3 release preparation.

<a id="performance-missiles"></a>
### MIS-HYP, MIS-FIRE and MIS-STAR (13 December 2026; installed on 14 December at 09:08)

**In short** (1920 × 1080, every option at maximum, the development desktop): Original still costs nothing. While the three missiles fire in turn, Low adds **0.25 ms to a 7.46 ms frame (3.4 %)** and Medium 0.22 ms (3.0 %): 134 frames a second become 130. The version installed at 17:56 on 13 December, flown on the same route, already costs 0.23 ms and 0.19 ms there, because these missiles' launch puffs, hits and explosions were replaced before this work. **So the further cost of this work is within the noise for the Firestreak and the Starburst, and about 0.1 to 0.2 ms for the hypervelocity missile**, whose wake is the one new shape drawn in large numbers.

**How it was measured.** As [below](#performance-levels): the same machine, 1920 × 1080 offscreen, every option at its maximum, a fixed 7 ms game step, no frame limit, no captures and no trace, nothing else running. The final x86-64 player `27e821f7…`. The route (`mis-time.txt`, written by the kit's `mkall.py`) starts Mission 1, takes the chase view, arms eight rounds of each missile with the [weapons editor](DEBUG-TOOLS.md) and hovers: two seconds idle, 1.2 s of fire with the Cannon and with the Rockets, then Fire held for three seconds with MIS-STAR, MIS-FIRE and MIS-HYP in turn at the far wall, each followed by 2.5 s for its effects to finish. In three seconds the craft launches two Starbursts (sixteen submunitions), four Firestreaks and four hypervelocity missiles. Four flights with each level, in the orders O L M M L O and M L O O L M (`time_mis.sh`, `timing_mis.py`). The installed player `13ff99f0…` was then flown the same way, four flights with each level, for the last two columns.

| Part of the route | Frames | Original | Low | Medium | Installed version: Low | Installed version: Medium |
| --- | --- | --- | --- | --- | --- | --- |
| Idle | 286 | 7.28 ms | 7.24 ms (−0.04) | 7.21 ms (−0.07) | +0.03 ms | +0.02 ms |
| MIS-STAR | 874 | 7.58 ms | 7.88 ms (+0.30 ms, 3.9 %) | 7.90 ms (+0.32 ms, 4.2 %) | +0.33 ms (4.4 %) | +0.32 ms (4.4 %) |
| MIS-FIRE | 874 | 7.49 ms | 7.64 ms (+0.15 ms, 2.0 %) | 7.64 ms (+0.15 ms, 2.0 %) | +0.26 ms (3.5 %) | +0.14 ms (2.0 %) |
| MIS-HYP | 874 | 7.32 ms | 7.64 ms (+0.32 ms, 4.3 %) | 7.52 ms (+0.20 ms, 2.7 %) | +0.10 ms (1.4 %) | +0.11 ms (1.5 %) |
| All three | 2,622 | 7.46 ms (134 frames per second) | 7.72 ms (130), +0.25 ms, 3.4 % | 7.69 ms (130), +0.22 ms, 3.0 % | +0.23 ms (3.1 %) | +0.19 ms (2.6 %) |

The installed version's columns are differences from its own Original flights (7.28 ms over the three missile parts). The Cannon's and the Rockets' short bursts on this route gave +0.08 and +0.25 ms at Low and +0.03 and +0.00 ms at Medium; their own measurements are [below](#performance-levels).

**How far to trust it.** Single flights of one level differ by 0.2 to 0.4 ms in a part, and the idle part, where nothing is replaced, differs by up to 0.07 ms between levels. Differences under about 0.15 ms mean nothing: Low and Medium cannot be told apart, and neither can this version and the installed one for MIS-STAR and MIS-FIRE. Only MIS-HYP's increase, from 0.1 ms to 0.2 or 0.3 ms, is larger than that.

**Where it goes.** The module's own time on this route, from its trace in a separate flight at Low: 26,131 effects replaced at a mean of 34.8 µs each, of which about 23,000 fall in the three missile parts; that is about 0.3 ms a frame there. By kind over the route: 5,691 bolts (nearly all of them the hypervelocity wake's; about 550 are the Starburst's), 5,028 Firestreak glows, 5,034 missile flames (3,440 of them the Starburst submunitions') and 1,840 burst domes. The other 8,500 or so are the Cannon's and Rockets' shots and the launch puffs, flashes, impact domes and fireballs that the installed version already drew. The new shapes are small on screen and most are drawn from their coarser versions, which is why they add little; the hypervelocity wake costs the most because each missile drops ten or so bolts of ten discs, a filament and a sheath, and every one is redrawn each frame while it shrinks.

**Fired at something close** (`mis-time-close.txt`, the same route with the nose pitched down for 230 ms so that the missiles strike the pad a short way in front; two flights per level):

| Part | Original | Low | Medium |
| --- | --- | --- | --- |
| MIS-STAR | 6.65 ms | 7.23 ms (+0.58 ms, 8.7 %) | 7.20 ms (+0.54 ms, 8.1 %) |
| MIS-FIRE | 6.64 ms | 6.80 ms (+0.16 ms, 2.4 %) | 6.74 ms (+0.10 ms, 1.5 %) |
| MIS-HYP | 6.58 ms | 6.96 ms (+0.38 ms, 5.8 %) | 6.88 ms (+0.30 ms, 4.6 %) |
| All three | 6.62 ms (151 frames per second) | 7.00 ms (143), +0.37 ms, 5.7 % | 6.94 ms (144), +0.32 ms, 4.8 % |

With two flights per level these are good to about ±0.3 ms. The Starburst is the dearest there: eight bursts at once, close and large, each a flash, a dome and fireballs from their finest versions. The installed version was not flown on this route.

**Not measured.** The same things as below: no old hardware, nothing at 3840 × 2160, no separate GPU time, no frame-time flight of the i686 player or the legacy renderer. The module's time per effect on the capture routes, with captures and trace on and other work on the machine, was 23 to 41 µs on x86-64 and 44 to 52 µs on i686.

<a id="performance-levels"></a>
### The Effects levels' measurements (13 December 2026, the players installed at 17:56)

Kept as written.

The first request asked for a minimal effect on the frame rate, and when this version was asked for the user added: "note if these have any further impacts on framerate". They do, a little, and only while weapons fire.

**In short** (1920 × 1080, every option at maximum, the development desktop): Original costs nothing. Firing all three weapons in turn, Low and Medium both add about **0.5 ms to a 7.4 ms frame (7 %)**, where the first version added 0.4 ms (5.4 %). The stronger shapes, aftermath and ribbon are therefore about 0.1 ms of further cost. **Medium costs the same as Low here**: glare and cast light did not show in the frame time.

**How it was measured.** The development desktop (AMD Ryzen 5 3600, NVIDIA GeForce GTX 1660 SUPER with the proprietary driver), the final x86-64 player `13ff99f0…`, 1920 × 1080 offscreen, every option at its maximum (MSAA 4×, anisotropic 4×, bloom, atmospheric haze, Extreme shadows, Remastered blur, unlocked draw distance, full detail). The game clock advanced a fixed 7 ms per frame and nothing limited the frame rate, so the interval between frames is the full cost of a frame. No captures and no trace. The route (`fx-time.txt`, the first version's) starts Mission 1, takes the chase view and hovers: two seconds idle, then three seconds of continuous fire with the Cannon, the Rockets and the IR missiles in turn at the far wall, each followed by the time for its effects to finish. Four flights with each level, in the orders O L M M L O and M L O O L M, with nothing else running.

| Part of the route | Frames | Original | Low | Medium | First version, for comparison |
| --- | --- | --- | --- | --- | --- |
| Idle | 286 | 7.37 ms | 7.22 ms (−0.14) | 7.47 ms (+0.10) | +0.10 ms. Nothing is replaced here: this is the noise between flights |
| Cannon | 572 | 7.41 ms | 7.59 ms (+0.18 ms, 2.4 %) | 7.58 ms (+0.17 ms, 2.3 %) | +0.23 ms (3.2 %) |
| Rockets | 731 | 7.45 ms | 7.83 ms (+0.37 ms, 5.0 %) | 7.80 ms (+0.35 ms, 4.6 %) | +0.27 ms (3.7 %) |
| IR missiles | 874 | 7.40 ms | 8.25 ms (+0.86 ms, 11.6 %) | 8.27 ms (+0.87 ms, 11.8 %) | +0.62 ms (8.4 %) |
| All three | 2,177 | 7.42 ms (135 frames per second) | 7.94 ms (126), +0.52 ms, 7.0 % | 7.93 ms (126), +0.51 ms, 6.9 % | +0.40 ms (5.4 %) |

Single flights differ from one another by ±0.1 to ±0.2 ms in every part, so differences below about 0.15 ms mean nothing: the cannon figures are at that limit, and Low and Medium cannot be told apart. The same route on the build of an hour earlier, which differs only in the direction of gravity, gave +0.55 ms at Low and +0.53 ms at Medium.

**Where the further cost goes.** The module's own time, from its trace on the same route (flown with the build of an hour earlier): 20,114 effects were replaced in those 2,177 frames at a mean of 37.1 µs each at Low and 37.3 µs at Medium, which is 0.34 ms per frame. The first version, measured again the same day, takes 28.7 µs each, 0.27 ms per frame. That time includes the aftermath and the ribbon (386 particles started and 5,850 ribbon links drawn on the route). So about 0.08 ms of the further 0.12 ms is the module shading more layers and drawing sparks and ribbon; the rest is the renderer taking the additional triangles. The missile salvo carries most of it because its explosions gained the most layers (blast, star and tongues) and are the most numerous effect.

**Why Medium costs no more than Low here.** Glare is three blurs at half resolution inside the hot layers' rectangle, and cast light is one triangle over the lights' rectangle with at most sixteen lights; both run only in frames that have a hot layer or a light (3,190 lights were handed over on the route). On this graphics card the frame is limited by the CPU, and both passes fit in time the card had to spare. A slower graphics card, or 3840 × 2160, could show a difference; neither was measured.

**Fired at something close.** A second route (`fx-time-close.txt`) pitches the nose down so that every shot hits the pad a short way in front, where effects are large on screen and drawn from their finest versions. Two flights per level:

| Part | Original | Low | Medium |
| --- | --- | --- | --- |
| IR missiles | 6.69 ms | 7.71 ms (+1.02 ms, 15.2 %) | 7.55 ms (+0.86 ms, 12.8 %) |
| All three | 6.59 ms (152 frames per second) | 7.21 ms (139), +0.62 ms, 9.5 % | 7.18 ms (139), +0.59 ms, 9.0 % |

With two flights per level the idle part of this route differs by up to 0.4 ms between levels, so these figures are good to about ±0.3 ms. They say that close-up fire costs somewhat more than fire at a distance, about a millisecond in a continuous missile salvo, and again that Medium does not cost more than Low.

**The worst case is still a salvo of explosions**, as in the first version: holding the trigger with missiles selected sends a stream of them into a wall, the engine draws several explosion sprites per impact, and each becomes a cluster of billows. Ordinary play, with bursts of fire and explosions at a distance, sits well below the tables.

**Other builds.** On the close capture route, with captures and trace on (so only the module's own time is comparable): the x86-64 player takes 61 to 67 µs per effect and the i686 player 85 µs; the legacy renderer under software OpenGL at 640 × 480 takes 78 to 82 µs. These are higher than the timing route's 37 µs because nearly every effect on that route is close and large, and they are rough: those flights ran while other checks used the machine. The shading does not depend on the renderer.

**Not measured.** No run on the ThinkPad T43 or other old hardware (that testing is deferred to release preparation), none at 3840 × 2160, no separate GPU time, and no frame-time flight of the i686 player or the legacy renderer. The cheapest further gain is still a far version of the explosion billows that faces the viewer ([next work](#limits)).

<a id="performance-first"></a>
### The first version's measurements (13 December 2026, the players installed at 14:08)

Kept as written. "Remastered" is the first version: the eleven fitted meshes without the stronger layers, aftermath, ribbon, glare or cast light.

**How it was measured.** The development desktop (AMD Ryzen 5 3600, NVIDIA GPU with its proprietary driver), the x86-64 player of the [validation](#validation) section, 1920 × 1080 offscreen, every option at its maximum (MSAA 4×, anisotropic 4×, bloom, atmospheric haze, Extreme shadows, Remastered blur, unlocked draw distance, full detail). The game clock advanced a fixed 7 ms per frame and nothing limited the frame rate, so the interval between frames is the full cost of a frame. The route starts Mission 1, takes the chase view and hovers: two seconds idle, then three seconds of continuous fire with the Cannon, the Rockets and the IR missiles in turn, each followed by the time for its effects to finish. Four flights with each setting, in the orders A B B A and B A A B.

| Part of the route | Frames | Original, mean frame | Remastered, mean frame | Difference |
| --- | --- | --- | --- | --- |
| Idle | 286 | 7.27 ms | 7.37 ms | +0.10 ms. Nothing is replaced here, so this is the noise between flights |
| Cannon | 572 | 7.34 ms | 7.57 ms | +0.23 ms (3.2 %) |
| Rockets | 731 | 7.51 ms | 7.78 ms | +0.27 ms (3.7 %) |
| IR missiles | 874 | 7.43 ms | 8.05 ms | +0.62 ms (8.4 %) |
| All three | 2,177 | 7.43 ms (135 frames per second) | 7.84 ms (128) | +0.40 ms (5.4 %) |

Single flights differ from one another by about ±0.2 ms in every part, so the cannon and rocket figures are near the limit of what this method resolves. The module's own time is known exactly from its trace: 20,114 effects were replaced in those 2,177 frames at a mean of 29.5 µs each, 0.27 ms per frame. Most of the measured difference is therefore the shading itself, not the GPU.

**The worst case is a salvo of explosions.** Holding the trigger with missiles selected sends a stream of them into a wall a short way ahead. The engine draws several explosion sprites for every impact, and each becomes a cluster of 25 billows: in the 916 frames that had explosions there were 6.8 at once on average and 19 at most. Explosions were 5,729 of the 20,114 effects but about four fifths of the time, roughly 85 µs each, against 3 to 10 µs for a glow at its middle or far detail. Ordinary play, with bursts of fire and explosions at a distance, sits well below the table.

**Before and after the two cost measures.** The first complete version drew every round layer from its finest mesh and transformed every vertex. On the same route it took 49.4 µs per effect, and the missile part cost +1.09 ms over two flights of each setting. [Detail by size](#detail) and the leaner shading brought that to 29.5 µs and +0.62 ms. On the capture route the same player takes 37.4 µs per effect with the finest detail forced and 24.1 µs choosing by size.

**Other builds.** The i686 player takes 31.3 µs per effect on the capture route where the x86-64 player takes 24.1. The legacy renderer under software OpenGL, at 640 × 480, takes 29.3 µs: the shading does not depend on the renderer.

**Not measured.** No run on the ThinkPad T43 or other old hardware (that testing is deferred to release preparation), none at 3840 × 2160 (more layers use the near version there; the forced-finest figure above is the upper bound for the shading), and no separate GPU time. The cheapest further gain would be a far version of the explosion billows that faces the viewer ([next work](#limits)).

<a id="optimisation-rule"></a>
## How the change meets the optimisation and graphics-feature rule

The [rule of 6 December 2026](DEVELOPMENT.md#optimisation-rule) asks that pictures stay the same, that one path serves every system, and that an effect a system cannot draw is greyed out there rather than substituted.

- **Existing pictures are unchanged.** This is a new, optional effect. With **Original** the player's frames equal those of the player from before this work: 32 differing pixels in 22 captures against the installed player, largest step 1, with identical draw, triangle, packet and shadow counts on every compared frame. Two flights of one player differ by as much (31 pixels of step 1), so nothing beyond the noise between flights was found ([validation](#validation)). The bloom pass and the world's draw order were touched for Medium; with Original or Low none of the new code runs in them, which that comparison covers.
- **Low is one path for every system.** The meshes, the aftermath and the ribbon are shaded on the CPU and sent as untextured additive triangles through the same packet path the original effects use. There is no shader, extension or framebuffer feature to miss, so the full renderer and the legacy renderer down to an OpenGL 1.4 ceiling draw the same thing. That was checked on each ([validation](#validation)).
- **Medium is greyed out where it cannot be drawn.** Glare is part of the selective bloom and cast light is a shader pass over the depth buffer; both need the full renderer. On the legacy renderer the Medium choice is greyed out and skipped in Graphics Setup, a saved Medium falls back at run time to Low, which is the setting the player would get there, and the game logs why. Nothing is substituted: Low on the legacy renderer is the same Low as on the full renderer. The legacy renderer never compiles or runs the cast-light program.
- **Surface marks (16 December 2026).** Original's pictures stay those of the installed player (largest step 1 on six routes, as two flights of one player differ); the marks are drawn by one path on every renderer, the legacy one included, with no reduced version; there is nothing to grey out ([surface marks](#marks), [validation](#validation-marks)). *Later that day,* standing cannon and laser hits on the surface and eight groups for a scorch changed Low and Medium on purpose, at the user's word, by one path for every system; Original was checked again against the installed player ([validation](#validation-stand)).
- **A failure in the full renderer turns the affected part off, with a log line**, and never shows something different in its place ([cast light](#cast-light)).
- **No reduced path for older hardware.** [Detail by size](#detail) is one rule for every system: it depends only on how large a layer is on screen. The Legacy template ships `original` because it is the Original preset, not because of the hardware; a player there can choose Low and gets the same meshes.
- **The two rewrites made for the first version were compared by pixels.** The leaner shading against the shading before it, finest detail forced: 414 pixels in 22 captures, largest step 2 of 255 (rounding in the projection). Detail by size against the finest detail: largest step 19, on a few pixels; the cause is the coarser rings, the mean is about one step where a glow is lit, and zoomed crops side by side show no difference ([detail](#detail), [validation](#validation)). That is more than the rule's one-step bound for a rewrite, and it is accepted here because it replaces nothing a player had before and is far below what the eye separates in a glow.
- **Low and Medium are meant to look different from the first version.** The stronger shapes, aftermath, ribbon, glare and cast light are new features asked for by the user, not rewrites of an existing picture, so there is no pixel bound for them against the first version.

**The three later missiles (13 December 2026)** follow the same reasoning, with nothing new in kind:

- **Original is unchanged.** With Original the final player's frames equal the installed player's on four routes that fire these missiles: 30 to 306 differing pixels a route, largest step 1, and identical frame counts ([validation](#validation-missiles)). The module still draws nothing at Original; the new rules run only at Low and Medium.
- **One path for every system.** The new meshes, the tails and the ribbon lines go through the same CPU-shaded additive path as before: flown on the full renderer, at an OpenGL 3.0 ceiling, and on the legacy renderer at its default and at a 1.4 ceiling, with the same effects replaced on each. No shader, texture or extension was added.
- **Levels and settings are untouched.** Nothing was added to Graphics Setup, no key was added, and what is greyed out on the legacy renderer is as it was.
- **The detail versions of the bolt** are one rule for every system, like the others. Their measured difference at the switch size is within the range the first version's versions were accepted at, apart from two figures taken where the discs are under four pixels across ([figures](#bolt-detail)).
- **One picture of the installed version changed on purpose:** the shock ring seen from its own plane, at Low and Medium only ([what and why](#shock-edge)). It is a correction towards the original's picture, not an optimisation, and it does not touch Original.

**Missiles in flight (15 December 2026)** add features to Low and Medium and no new path:

- **Original is unchanged.** With Original this work's frames equal the installed players' on seven routes on x86-64 (24 to 308 differing pixels a route, largest step 1 everywhere, with identical draw, triangle, packet and shadow counts on every compared frame) and on the far route on i686 (113 pixels, step 1) ([validation](#validation-flight)). At Original the module draws nothing, keeps no flight record, and its lens flare hook declines every packet, so the engine's own discs are drawn.
- **One path for every system.** The trail, the sparks, the back-blast, the halos, the aura, the head, the split flash and the lens flare's rings are CPU-shaded additive triangles through the packet path both renderers share. The legacy renderer drew them with the same counts at its default tier and at an OpenGL 1.4 ceiling. No shader, texture or extension was added.
- **Medium's additions live where Medium does.** The travelling light is one more source for the cast-light pass, and the corona and the bolt's head are two more glare layers; both passes exist only on the full renderer. On the legacy renderer Medium is greyed out as before, a saved Medium runs as Low and logs why, and that Low is the same Low as on the full renderer.
- **Levels, settings and what is greyed out are untouched.** Nothing was added to Graphics Setup and no key was added.
- **The renderer's new hook is not a second path.** A packet whose texture has no tag, which is every packet but a lens flare disc's, pays one test of the tag in `draw_packet()` and is drawn as before. The fingerprint is taken once when a square world texture of 16, 32 or 64 texels is uploaded, never per frame ([renderer guide](NATIVE-RENDERER.md#texture-tags)).
- **Pictures of the installed version that changed on purpose, at Low and Medium only:** a Starburst bursting close in front and a bolt passing the camera (both towards the original's picture), the lens flare discs (the engine's place, size, tint and blend; smooth rings for magnified texels), and everything else this work adds. These are features the user asked for, not rewrites, so no pixel bound against the installed version applies to them.
- **One rewrite for speed, under point 1 of the rule.** After the frame-time comparison the lens flare's disc building was rewritten: a kept table of the unit circle for the 3,600 sines and cosines a disc, and shared vertices for copies ([what a disc costs](#flare-cost)).
  - *The same pictures:* every triangle the hook draws for 20,000 test packets is the same to the last bit before and after, in the same order, on x86-64 and on i686 (`flare_same.sh`). No pixel can differ, so no pixel comparison was needed beyond that; the flights of the final build are in the [validation](#validation-flight).
  - *Every system:* it is the one code path, on both renderers and both architectures. There is no other.
  - *A general gain:* less arithmetic and fewer vertices for each disc on any processor, with no setting and nothing chosen for one machine. Measured on the development desktop: 0.2 ms a frame in the Firestreak's part of the timing route and 0.4 ms in the IR missile's ([performance](#performance-flight)).
- **The cost is general, not tuned to one machine:** the same code runs on every system, and its measured frame time is under [performance](#performance-flight).

**What falls: BOMBLETS, BMB-1000 and BMB-500 (16 December 2026)** add features to Low and Medium and no new path:

- **Original is unchanged.** With Original this work's frames equal the installed players' on ten routes on x86-64 (1 to 118 differing pixels a route, largest step 1 everywhere) and on three routes on i686 (23 to 35 pixels, step 1) ([validation](#validation-bombs)). At Original the module draws nothing and keeps no record of anything that falls.
- **One path for every system.** The fuse, the thread, the sparks, a bomb's beating light and halo, the debris, the embers, the fires and the glow on the street are CPU-shaded additive triangles through the packet path both renderers share. They were flown on the full renderer, at an OpenGL 3.0 ceiling with and without multisampling, and on the legacy renderer at its default tier and at an OpenGL 1.4 ceiling, with the same effects replaced on each. No shader, texture, extension, mesh or palette was added.
- **Medium's additions live where Medium does.** A falling bomb's light and a scorch's light are more sources for the cast-light pass, and the glare has the layers it had. On the legacy renderer Medium is greyed out as before, a saved Medium runs as Low and logs why, and that Low is the same Low as on the full renderer.
- **Levels, settings and what is greyed out are untouched.** Nothing was added to Graphics Setup and no key was added.
- **The close-range rules are one rule for every system.** Each depends only on how large a thing is on the screen or how near it is to the camera ([the eight rules](#bomb-close)); none asks what the hardware is.
- **Pictures of the installed version that changed on purpose, at Low and Medium only:** everything these three weapons show. The installed version drew a falling bomb as a missile's jet and a bomb's blast as so many separate explosions; these are features the user asked for, not rewrites, so no pixel bound against the installed version applies to them.
- **The six earlier weapons: one difference beyond the noise between flights, and it is explained.** Nothing in this work was a rewrite for speed. One change does reach the earlier weapons' pictures: the particle pool grew from 384 to 512, which changes the order overlapping glows are added in. Flown beside the installed build, five of seven route and level pairs differ from it by no more than two flights of the installed build differ from each other (501 to 2,215 pixels a route against 1,117 to 3,291). The route on which eighteen missiles strike within seconds differs by about 6,800 pixels in 94 captures, twice its control: one step of 255 on up to 567 pixels of a capture, 15 to 17 pixels of the route at a step of 2 where the control has 7, and one pixel at 3. With the pool set back the figure is the control's ([how it was found](#validation-bombs)). One step is the rule's expected bound. The pixels at 2 are of the kind two flights of one build already show; the one at 3 is where the most glows overlap, and is the same rounding added up once more.
- **The cost is general, not tuned to one machine:** the same code runs on every system, and its measured frame time is under [performance](#performance-bombs).

**The LASER (16 December 2026; built and checked, not installed)** adds a feature to Low and Medium and no new path:

- **Original is unchanged.** With Original this work's frames equal the installed players' on six routes on x86-64 (1 to 110 differing pixels a route in 38 captures, largest step 1 everywhere) and on three routes on i686 (1 to 75 pixels, step 1) ([validation](#validation-laser)). At Original the module draws nothing and keeps no record of a bolt.
- **One path for every system.** The bolt's layers, the head glow, the afterimage, the gun flare, the haze, the spike and its pop, the sparks, the scar, its embers and the drips are CPU-shaded additive triangles through the packet path both renderers share. They were flown on the full renderer, at an OpenGL 3.0 ceiling with and without multisampling, and on the legacy renderer at its default tier and at an OpenGL 1.4 ceiling, with the same effects replaced on each. The one new palette, `PALETTE_LASER`, is a table built on the CPU at start from ten stops, as the baked palettes are tables; no shader, texture, extension or mesh was added.
- **Medium's additions live where Medium does.** The light travelling with a bolt, the hit's light and the scar's light are more sources for the cast-light pass. On the legacy renderer Medium is greyed out as before, a saved Medium runs as Low and logs why (checked in the legacy flights), and that Low is the same Low as on the full renderer.
- **Levels, settings and what is greyed out are untouched.** Nothing was added to Graphics Setup and no key was added.
- **The close-range rules are one rule for every system.** They depend only on how large a thing is on the screen or how near it is to the camera, never on the hardware.
- **Pictures of the installed version that changed on purpose, at Low and Medium only:** the laser's bolt, hit, spike and bits. The installed version drew the bolt and haze as the original's sprites and the spike and bits by other weapons' rules; these are features the user asked for, not rewrites, so no pixel bound against the installed version applies to them.
- **The nine finished weapons: within the noise between flights except one pixel.** Nothing was rewritten for speed. The code the nine run through changed only by a moved function (`bolt_close()`), a palette read through `palette_table()` and tests that are false or zero without a laser. Flown beside the installed build, twelve of thirteen route and level pairs differ from it by no more than two flights of the installed build differ (largest step 2 where the control also has 2, or 1). On the three later missiles' route at Medium one pixel of one capture differs by 3 of 255 on its blue channel, where three controls reach 2 ([figures](#validation-laser)). One step is the rule's expected bound; this pixel is over it by two steps on one channel. Its cause was not found; it is recorded here and in the [record](DEVELOPMENT.md#laser-effects-20261216), and the user has not yet ruled on it.
- **The cost is general, not tuned to one machine:** the same code runs on every system, and its measured frame time is under [performance](#performance-laser).

<a id="validation"></a>
## Validation

<a id="validation-marks"></a>
### Surface marks (16 December 2026)

Players built in the private kit `gp1/.local/marks-20261216/` with the offline build environment, from the `beta-3` working tree on top of commit `39bf57b`: x86-64 `players/marks-64` `83240e5f…`, i686 `players/marks-32` `18a9ece0…`. The installed players they were compared with are the LASER players, `3a54f283…` and `a90a5fc5…`, used from their byte-identical copies in the weapon-effects kit (`players/laser-64`, `laser-32`), so no installed file was run. Flights: Mission 1, the English PC OEM disc (v1.19.2), every option at its maximum, a fixed 7 ms step, an offscreen 1920 × 1080 surface, a private home, settings file and saves, silent audio, as for the [LASER](#validation-laser).

| Question | Check | Result |
| --- | --- | --- |
| Laying and grouping on known faces | `surface-marks` (CTest, built with assertions on): a wall, a floor whose texture repeats every tile, a texture offset by a third of its period, a corner, no face, a floor out of reach, a hit on a moving model above the street and one below it, a bomb over more than four grids, and faces moved by up to 6 units as screen corners would; then the whole module through a stand-in renderer: nothing at Original, the one-frame delay, soot and embers drawn round the hit, embers gone after a second, a second round deepening the hole, the dissolve, a clock going back, a hit on a model | 1,184 of 1,184 checks pass |
| The shared rules give the sequel's bytes | The same test with `--golden shared/marks-golden.txt` | 9 of 9 reference masks byte for byte; the file was written again from the sequel's script and is identical |
| Other tests | Every CTest of both players | 139 of 147 on x86-64 and i686; the eight that fail are those the LASER round lists (optional packs or a display); `weapon-fx`, `native-shadow-live`, `native-configuration` and `native-graphics-settings` pass |
| Original still equals the installed player | Six routes at Original, candidate against installed: the cannon at a wall (`mk-cannon-wall`, new), the cannon at the pad (`fx-close2-chase`), the LASER at a wall (`laser-x6`), four BMB-500 (`d5-close`), one BMB-1000 (`d1-close`), BOMBLETS (`xs-close`) | 2, 23, 2, 38, 49 and 1 differing pixels, largest step 1 on every route; flown again with the final player on the pad and BMB-1000 routes: 16 and 67, largest step 1 |
| The same on i686 | `fx-close2-chase` at Original | 17 differing pixels, largest step 1 |
| Marks at Low and Medium | The six routes at both levels, the trace on | Every flight ended with every capture and no error line. Holes on the wall and the pad, a growing laser burn, a scorch for one BMB-500 and for the BMB-1000, and one for a bomblet burst. One BMB-500 blast found no surface behind it and laid nothing, with its trace line |
| i686 at Low | `fx-close2-chase` | The same five holes laid or deepened as on x86-64 |
| The legacy renderer | `legacy_fx.py` under `xvfb-run`, Mesa's software OpenGL, 640 × 480, Low: `d1-close` and `fx-close2-chase` | Both ended normally with every capture and no error line; the scorch and the holes laid as on the full renderer and drawn in the copied display pictures |

Close-up sheets (crops enlarged twice and brightened, Original, Low and Medium side by side) are in the kit's `sheets/`: `cannon-wall.png`, `cannon-street.png`, `laser-wall.png`, `laser-wall-late.png` (the same route with 7 s more captures), `bmb500.png`, `bmb1000.png`, `bomblets.png` and `legacy-bmb1000.png`. They are disc-derived and stay in the kit.

**What the first flights found and what was changed.** In the first flight every hit was refused as lying "on a moving model": the city's buildings are drawn inside the same shape brackets as craft and cars, and a hit's own spike and haze stood in front of the wall. Faces of weapon effects are now skipped and moving models are told apart by their owner's class (see [how](#marks-how)). The first bomblet flight was then refused by a moving face 36 units above the street, something lying on it; a moving face within 64 units of the static surface no longer refuses the hit (`MOVING_CLEAR`). The first stills round (the cannon, laser and BMB-1000 routes) was flown with the player from just before this last change, which only affects hits with a moving face behind them; the bomblet, BMB-500 and longer laser routes, the legacy and i686 flights and two Original routes were flown with the final player. A pending hit was also laid in its own frame, before any face had been copied, when that frame drew no world after the hit; a hit now waits for the next frame by rule.

**To reproduce**, from the kit with the sandbox off for builds and flights: `./build.sh 64 players/marks-64 all` and `./build.sh 32 players/marks-32 all` (into the kit, not `gp1/build`); `./sbx.sh 64 players/marks-64 -- ctest -j6` and, for i686, `./sbx.sh 32 players/marks-32 LD_LIBRARY_PATH=/work/.local/toolchain/sysroot/usr/lib/i386-linux-gnu:/work/.local/toolchain/sysroot/usr/lib/i386-linux-gnu/pulseaudio -- ctest --test-dir /work/.local/build32 -j4`; `./round.sh jobs-stills.txt` and `./round.sh jobs-orig.txt` fly the stills and Original rounds four at a time (`fly_fx.sh`, or `fly_bomb.sh` for routes that use the weapons editor); `python3 caps_bomb.py A B brief` compares two flights; `python3 sheet_marks.py OUT X Y W H CAPS FLIGHT…` makes a sheet. Not done: frame time, flights at the OpenGL 3.0 ceiling, a comparison video, and a check on a real graphics driver.

<a id="validation-stand"></a>
### Hits on the surface and eight scorch groups (later on 16 December 2026)

Final players built in the kit `gp1/.local/marks-20261216/` as above, from the `beta-3` working tree over `39bf57b`: x86-64 `players/surface-64` `0777244e0aea8364558348ef4bb8e1ffcbe9362fd7f662e4f8c2c0ffa2569764`, i686 `players/surface-32` `c5985e7163126f3ebb86dde892f83daf980632cac784db5e1e6becce39c6128c`. The stills were flown with `players/stand-64` `c47fb23e…`, built from the same source before the anchors' expiry (`ANCHOR_KEEP`) was added; it frees an anchor no layer has used for 240 frames and changes nothing in these routes. The installed players compared with are the LASER players through their kit copies, as above. Flights as above: Mission 1, the English PC OEM disc (v1.19.2), every option at its maximum, a fixed 7 ms step, offscreen 1920 × 1080, a private home, settings file and saves, silent audio, `GP_WEAPON_FX_TRACE=1`.

New routes for frame-by-frame stills, `routes/mk-cannon-wall-ff.txt`, `fx-close2-ff.txt` and `laser-x6-ff.txt`: the earlier routes up to the trigger, then a capture every 7 ms (one frame) for 40 frames, `c00` to `c39`, and five later ones at 400, 600, 900, 1,300 and 1,800 ms, `l00` to `l04`.

| Question | Check | Result |
| --- | --- | --- |
| The new rules on known inputs | `surface-marks` and `weapon-fx` ([what they check](TESTING.md#surface-stand-test)) | `surface-marks` 1,192 of 1,192; `weapon-fx` passes. A cannon hit is held two frames with nothing drawn and nothing started, then drawn at the surface point at the size the engine's own shapes have at that depth (44.6 against 44.6 pixels; 53.5 at the original's place in the test's view) |
| Other tests | Every CTest of both final players | 139 of 147 on x86-64 and on i686, the usual eight failing for optional packs or a display; no warning in a changed file (the builds print only the known ones in unchanged third-party files and `tests/save_overlay.c`) |
| Where hits stand | The three frame-by-frame routes at Low and Medium | Cannon at the wall 358 units behind the original's place, the second round into the hole 367 at once; cannon at the pad 143, the second 227 at once; laser at the wall 183 and 184, the third hit on a burn 196 at once. The same at both levels |
| No jump | The same flights, frame by frame (`stand-cannon-wall.png`, `stand-cannon-street.png`, `stand-laser-wall.png`) | On each first hit: one frame with nothing, one with only the mark's fresh ember, then the spike and dome drawn over the ember and staying there in every later frame. At the wall the flash's bright centre is at 976, 606 in every frame from the first it is drawn to the eighth, 13 pixels below the ember's centre (980, 593) inside a flash about 96 pixels across, because the dome bulges towards the camera; at the pad the hit's core lies on the ember within 3 pixels. Nothing was drawn at the original's place in any frame |
| The hot spot on its ember | `stand-cannon-wall-before-after.png`: the stills of the first port at f12 and f13 beside the new l00 to l02 | Before, the hot spot sat to the left of its ember; now it lies in the middle of it at 600 ms and the ember fades under it |
| Bombs not moved | `d1-close` and `xs-close` at Low and Medium | No bomb wrote a "stands" line; their blasts are drawn where they were |
| Eight scorch groups | The same bomb flights against the first port's (`stand-bmb1000.png`) | The BMB-1000 laid eight groups (four before) on 113 faces. With four its scorch ended in straight lines at the kerb line above the bomb and below the second road marking; with eight it runs past both to its own ragged edge. It still had more than eight grids. The bomblet scorch laid three groups, as before |
| Original still equals the installed player | Final x86-64 player at Original on `mk-cannon-wall` and `fx-close2-chase` | 0 and 14 differing pixels, largest step 1; the stills player gave 2 and 24 |
| The same on i686 | The final i686 player at Original on `fx-close2-chase` | 17 differing pixels against the installed i686 player, largest step 1 |
| i686 at Low | The final i686 player at Low on `mk-cannon-wall-ff` (`stand-cannon-wall-final.png`, third row) | The two hits stood at the same points as on x86-64, 358 and 367 units from the original's place; the same frames: nothing, the ember, then the flash on it, and the hot spot in its ember at 600 ms |
| The legacy renderer | `legacy_fx.py`, Mesa's software OpenGL, an 800 × 600 window, Low, `mk-cannon-wall-ff` (`stand-cannon-wall-legacy.png`, from the window's captures, `*.x`) | Ended normally with all 46 captures and no error line; the two hits stood on the surface 338 and 347 units from the original's place. The same frames as on the full renderer: nothing at c04, the ember alone at c05, then the flash on the ember, its white centre at 407, 329 to 331 from c06 to c14, and the hot spot on the ember at 600 ms |
| The builds draw the same pictures | Both players on `mk-cannon-wall-ff` at Low with `GP_WEAPON_FX_TRACE=2` | The engine handed both the same 1,714 effect records (tick, model, scale, place and axes); the pictures differ by 294 pixels of step 1 |

**Flights of one route differ at Low.** The final player flown twice on `mk-cannon-wall-ff` at Low (`sf2-cw-low`, `sf4-cw-low`) differed by up to 245 steps, from the first frame after the trigger, before any hit, where the frame's triangle count already differed; the hits still stood at the same points in both, and the frames went the same way (`stand-cannon-wall-final.png`, first two rows). The stills player flown twice happened to match within step 1 (`sf-cw-low`, `sf3-cw-low`). The cause was not traced; the LASER's checks saw a light figure change from flight to flight with the same code too ([above](#validation-laser)). Given the same records from the engine the two builds draw the same pictures: with `GP_WEAPON_FX_TRACE=2` both were handed the same 1,714 effect records and differed by 294 pixels of step 1. The Original comparisons, where the remastered effects do not run, stayed within one step.

**To reproduce**, from the kit with the sandbox off: `./build.sh 64 players/surface-64 all`, `./build.sh 32 players/surface-32 all`; `./sbx.sh 64 players/surface-64 -- ctest -j6` and the i686 line above with `players/surface-32`; `./round.sh jobs-stand.txt` (the stills at Low and Medium, with `players/stand-64`), `./round.sh jobs-final2.txt` (the final player at Original and two stills routes), `jobs-control.txt`, `jobs-control2.txt` and `jobs-t2b.txt` (the repeat flights above); on i686 `./fly_fx.sh i2-cs-cand players/surface-32/gpolice-native fx-close2-chase.txt 1920x1080 Graphics.Effects=original bits=32` and `./fly_fx.sh i2-cw-low players/surface-32/gpolice-native mk-cannon-wall-ff.txt 1920x1080 Graphics.Effects=low bits=32`; the legacy flight as above, named `lg2-cw-low`, with `routes/mk-cannon-wall-ff.txt` and `FX_PLAYER=players/surface-64/gpolice-native`; `python3 caps_bomb.py A B brief`; the sheets with `sheet_marks.py`: `stand-cannon-wall.png` 890 530 160 140, `stand-cannon-street.png` 880 380 200 180, `stand-laser-wall.png` 700 460 260 240, `stand-bmb1000.png` 560 500 760 520, `stand-cannon-wall-final.png` 890 530 160 140 (`sf2-cw-low sf4-cw-low i2-cw-low`), `stand-cannon-wall-legacy.png` 347 268 120 120 with the captures `c03.x` and so on. Not done: frame time, the OpenGL 3.0 ceiling, a real graphics driver, a comparison video, a hit on a flying craft.

<a id="validation-missile-scorch"></a>
### Missile scorch (17 December 2026)

Player built in the private kit `gp1/.local/marks-20261216/` with the offline build environment, from the `beta-3` working tree over `4e26a34`: x86-64 `players/missile-64` `61ff421542ef189567e91060d0dff27d76fcab07aa6d3c0a9e2c16fe1e4abb6b`. No i686 player was built. *(Later that day: i686 `players/missile-32` `753e09a3…`, checked on four routes and installed with the x86-64 player, [record (reference)](HISTORICAL-REFERENCES.md#ref-baf9ded4bac5).)* The installed player compared with is `surface-64` `0777244e…`, the installed x86-64 player's byte-identical copy in the kit, so no installed file was run. Flights as for [hits on the surface](#validation-stand): Mission 1, the English PC OEM disc (v1.19.2), every option at its maximum, a fixed 7 ms step, offscreen 1920 × 1080, a private home, settings file and saves, silent audio, `GP_WEAPON_FX_TRACE=2`.

New routes `routes/ir-close.txt` and `rk-close.txt`: `ir-far` and `rk-far` with the nose pitched down for 230 ms before Fire, as `mkmis.py close` does, so the IR missile and the Rockets strike the pad; their `side` routes fire past everything.

| Question | Check | Result |
| --- | --- | --- |
| The rules on known inputs | `surface-marks` with `--golden ../shared/marks-golden.txt` | 2,888 of 2,888: the two missile reference masks byte for byte; a missile's scorch takes eight groups over sixteen textures; a missile hit with no reach is refused and one with reach 4,332 is laid through the module; a blast 120 units under a surface lies on it, and a round there lays nothing and says where the surface is; a blast 200 over a street and 300 under a roof takes the street; a surface 700 in front of a blast is out of reach |
| Other tests | Every CTest | 149 of 149, `standalone-gp1-tree` included |
| Which blasts are a missile's | The five missiles on the pad (`fire-close`, `hyp-close`, `ir-close`, `rk-close`, `star-close`), the cannon, Rockets and IR missile on the pad (`fx-close2-chase`), and the bombs (`d5-close`, `d1-close`, `xs-close`), at Low | Every missile's dome a missile's: Firestreak 1.43 a ms, hypervelocity 1.69 from 1,300, Rockets 1.45 to 1.55, IR missile 1.12 by its arrival. BMB-500 1.10 and BMB-1000 0.81 still bombs, their scorches at the same depths as on 16 December (199, 209; the bomblets' 204). The cannon's dome never followed |
| Strikes and scorches | The same flights | Each strike paired with its explosion 98 to 105 ms after its dome (the IR missile's in the same frame); the second and third Rockets shared the first one's explosion after 300 ms, each leaving its scorch. On the pad the surface lay 24 to 256 units in front of the dome (once 64 behind it; 24 to 359 in front with `mis-all-close` below), and each strike there laid a scorch: one group of four faces for the five missiles, two groups for the Starburst's. On the street 172 and 187 units in, six groups. One Starburst submunition, at the pad's edge, found no face on its line and laid none. No dome went without an explosion |
| The glow over the scorch | The same flights | Moved 6 to 325 units onto the scorch, lifted 69 units (50 for the IR missile), at Low and Medium |
| Every missile in turn | `mis-all-close`, at Low | Ten hazes followed, all a missile's; 18 strikes, 16 scorches (the surface 32 to 359 units in front of the dome on the pad, 94 and 273 behind it), and two Starburst submunitions at the pad's edge that found no face on their line and laid none |
| Walls | `fire-burst` (two bursts of Rockets at the tower ahead; the route's Firestreak then struck nothing the trace shows), and the `side` routes of the Firestreak, hypervelocity missile and Starburst | Six Rocket strikes on the tower's wall, its normal facing the craft: each laid a scorch of one group of two faces, the wall 88 to 185 units behind the dome, and the two explosions' glows moved onto theirs (112 and 38 units). In the still 2 s later a dark scorch lies on the wall under the red glow. The `side` routes struck nothing |
| Medium | `ir-close` and `star-close` at Medium | The same strikes, scorches and glows as at Low; no OpenGL error and no `Marks are off` line |
| Original still equals the installed player | `fire-close`, `star-close`, `fx-close2-chase`, `ir-close` at Original, candidate against installed | 6, 13, 16 and 13 differing pixels, largest step 1 |
| The stills | Close-up crops of the pad at 0.1 to 2.4 s after the hit (`fire-close` from the second round, whose strikes and scorch are the same as the third's; `rk-close`, `ir-close`), and the Starburst's last frame at Low and Medium | The fireball, then the glow lying on the pad and cooling into a dark ragged heart with rays between the pad's lights. The three Rockets' scorches run into one dark band. The Starburst's scorches show on the pad and on the street beyond it |

**What the flights found and what was changed.** The first round laid no scorch on the pad: the dome lay under the drawn surface, so blasts now look in front of them ([why](#marks-blast-front)). The second round showed the IR missile taken for a BMB-500, now laying a bomb's scorch on the pad, so a blast is now tied to a missile that has just arrived ([the IR missile](#missile-scorch-ir)); and the Rockets' second and third domes paired with the first Rocket's explosion, which had already taken its own dome, so an explosion now takes one dome and a dome only an explosion still waiting, with a shared one after 300 ms. The third round is the one in the table.

**To reproduce**, from the kit with the sandbox off: `./build-3jobs.sh 64 missile64 all` (the kit's `build.sh` with three jobs), copy the build into `players/missile-64` without `CMakeFiles` and `Testing` (the player finds its assets beside its own folder), `./ctest.sh 64 missile64` (brings the build up to date and runs CTest in the build environment); `./round.sh jobs-missile-t3.txt`, `jobs-missile-orig.txt` and `jobs-missile-t4.txt`; `python3 caps_bomb.py A B brief`. Not done: the i686 player, the legacy renderer, frame time, flat roofs, and a missile on a craft standing on a street.

<a id="validation-laser"></a>
### LASER (16 December 2026; checked before the install of 13:36)

**In short.** Both architectures build, and pass the 138 of 146 tests that passed before, with `weapon-fx` passing. Original equals the installed players' Original by pixels on six routes on x86-64 and three on i686, with a largest step of 1. Low and Medium were flown on the full renderer on both architectures, at an OpenGL 3.0 ceiling with and without multisampling, and on the legacy renderer at its default tier and at a 1.4 ceiling: 63 check flights, no error line in any. The nine finished weapons, flown beside the installed build, drew the same shapes with the same counters, and their pictures differ from it by what two flights of the installed build differ by, **except one pixel of one capture, three steps from the installed player where the control reaches two**. **Nobody has played it, nothing was seen in motion, and a laser hitting a moving craft was never seen.** Everything below was judged from logs, counters and stills 119 ms apart, and from the video's frames.

**Builds.** The kit's `build.sh`, with the toolchain of the earlier work, from `weapon_fx.c` SHA-256 `8a7077e02b6b6b3408b33c3b9f8c88be9f37cef925a19f3cfd0a03fcca05937f` and `tests/weapon_fx.c` `28031a0f2a4921927e799a4dd3e4bd99ab84676a5cea4d4cf747bba5bb40efb6`. The players are x86-64 `players/laser-64` `3a54f283af287b203f2a627171c50669c1bb9065389a9b8e13262448ed8c3f04` and i686 `players/laser-32` `a90a5fc57e73ffb61608dfbd2f7cea50f8d7a1ca34040986b81d5c5181ca2c2b`; the installed players they were compared with are `players/final-64` `db89f990…` and `final-32` `c6fe9c6f…`, the same bytes as `build/gpolice-native` and `build32/gpolice-native`. Neither build has an error or a warning in a file under `gp1/src/` or `gp1/tests/`. **The i686 build was a full build into a new folder and printed 2 warnings** in third-party code this work does not touch (`third_party/pcrecomp/runtime/win32hle/module.c:68`, `-Wformat-truncation`; `win32hle/storage.c:194` and `:254` through `string_fortified.h`, `-Wstringop-overflow`), **and 5 more when every CTest target was built** (`win32hle/hle_path_selftest.c:92` and `:33`, and `gp1/tests/save_overlay.c:34` three times; all unchanged in the working tree). The bombs' builds, reported with no warning, were incremental builds into existing folders that never recompiled those files; earlier full builds in the kit show the same warnings. The x86-64 build went into an existing folder and printed none. Building the i686 folder with every CTest target left the player's bytes as they were.

**CTest**, 146 tests: 138 pass on x86-64 and on i686, and the same eight fail on both as before (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). `weapon-fx` passes on both ([what it checks](TESTING.md#weapon-fx-laser)).

**Generated files**, run from `gp1` with a private home, each ending with return code 0:

| Check | Result |
| --- | --- |
| `python3 -B scripts/catalog_weapon_fx.py --check` | 1,503 entries; the 102 new ones are the kind `LASER` |
| `python3 -B scripts/fit_weapon_fx.py --check` | Passes, with the same largest differences as before (0.02, 0.07, 0.10) |
| `python3 -B scripts/preview_weapon_fx.py --details` | Largest difference between neighbouring detail versions 40 of 255, as before |
| The Blender 5.2.3 bake with `-- --check` | “weapon_fx_assets.h matches the .blend”; 3,272,334 bytes, 16,229 vertices, 31,368 triangles, as before: no mesh was added |

**Flights.** The same disc (the English PC OEM release, v1.19.2), flight tool and settings as [the bombs'](#validation-bombs): Mission 1, a fixed 7 ms game step, a private home, settings file and saves, silent audio, an offscreen 1920 × 1080 surface with every option at its maximum, the weapons editor on a key of the flight's own (`[DebugKey] Weapons = 48`), and 36 captures 119 ms apart from the press of Fire, plus one of the editor and one before Fire. The routes are written by the kit's `mkbomb.py NAME 11 VIEW 0 0 1200 GAPS [options]`: the eleventh row below MIS-IR armed with eight taps of Right, one tap of Weapon_Select_Up, Fire held 1.2 s (twelve bolts).

| Route | View | Where |
| --- | --- | --- |
| `laser-b2` | From behind | On the pad, 5 s after the editor; the hits 98,600 units ahead |
| `laser-a2` | The external camera, ahead of the craft | The same; the hits are off the picture |
| `laser-n2` | The nose camera | The same |
| `laser-wb2` | From behind | Flown forward and braked (3.7 s each); the hits 47,200 units ahead |
| `laser-x4`, `laser-x6` | The nose camera | Flown forward 3.3 s and braked 2.3 s or 0.9 s: a wall about 28,600 or 9,500 units ahead |

Each route has a no-fire twin (`idle-…`). `laser_final.sh fly` and `measure` fly and measure the three levels, `laser_round.sh` flies the rest of the round and `laser_report.sh` reads it into `report-laser.txt`.

| Question | Flights | Result |
| --- | --- | --- |
| Does **Original** still equal the installed player's? | Six routes at Original on x86-64: this work's player against the installed one | Differing pixels in 38 captures, largest step 1 on every route: `laser-b2` 59, `-a2` 110, `-n2` 3, `-wb2` 35, `-x4` 1, `-x6` 10 |
| The same on **i686** | `laser-b2`, `-a2`, `-x6` | 69, 75 and 1 pixels, largest step 1 |
| Did every flight start in its scene? | All 63, against the installed player's Original flight of the route | Yes. The three flights without anti-aliasing are flagged for 106,763 to 122,240 pixels of edges against an anti-aliased reference; their counters are the anti-aliased flights' |
| Low and Medium on the full renderer | Six routes at each level | No error line; every capture written. `laser-b2` (a 12-bolt stream): 6,086 effects replaced, 202 particles, 4,856 lengths of afterimage, and at Medium 775 lights; `laser-x6`: 6,057, 202, 3,503 and 269 |
| **i686** | `laser-b2`, `-a2`, `-x6` at Original, Low and Medium | No error line. The same counters and by-kind lists as x86-64. Light by phase within 0.01 of x86-64 on `laser-b2` and `laser-x6`; on `laser-a2` passing the camera 1.79 and 1.91 against 1.59 and 1.64, the two-state spread [above](#laser-targets) |
| **Low and Medium at `OpenGLVersion = 3.0`**, Medium also with `AntiAliasing = off` | `laser-b2`, `-a2`, `-x6` | The same counters exactly; cast light set up with `samples=4` and `samples=0`; light by phase within 0.01 of the flights without the ceiling. The flight tool prints `FAILED` for these nine because it expects the stencil shadow backend, which that ceiling does not offer; the game ended normally, as in the earlier work |
| **Legacy renderer** (640 × 480, Mesa software OpenGL, on a private virtual display) | `laser-b2`, `-a2`, `-x6` at Original, Low and Medium at the default tier, and Low at `OpenGLVersion = 1.4` | All twelve ended with return code 0 and every capture. `laser-b2` Low, Medium and Low at 1.4: 6,086 effects, 202 particles, 4,856 lengths, no light, as on the full renderer. `laser-x6`: 6,074, 155 and 3,812 against 6,057, 202 and 3,503: with the wall filling the view the engine draws a different set at 640 × 480, as the bombs' round found; equal across the three legacy flights. Medium logs “Effects = medium needs the full renderer; the legacy renderer runs low” and has Low's counters |
| From ahead | `laser-a2` on every renderer | No counter line: the hits are off the picture, fewer than 250 effects are replaced, and the line comes every 250. Compared by light figures only |
| Tuning player against the final build | Every route at Low and Medium | The final build reproduces the tuning player's figures within 0.08 everywhere but `laser-a2` passing at Medium (above). Original of the final build equals the tuning player's within one step (`laser-a2`: 79 pixels) |

**The nine finished weapons, beside the installed build.** `laser_same.sh` flies the installed player and the final LASER player side by side, each pair again until the kind and model address of every catalogued shape drawn agree (at most five tries), and compares capture by capture; `laser_same.sh ctl` flies the installed player twice the same way as the control, and `laser_steps.py` counts the pixels at each step. In every pair the draws by kind and the last counter line (effects, layers by detail, particles, lengths, lights, missiles, flares) are identical.

| Route, level | Final against installed: pixels (at step 1 / 2 / 3), largest step | Control |
| --- | --- | --- |
| IR missile (`ir-far`), Low | 1,090 (1,090 / 0 / 0), 1 | 1,074 (1,073 / 1 / 0), 2 |
| IR missile, Medium | 1,083 (1,081 / 2 / 0), 2 | 970, 1 |
| Rockets (`rk-far`), Medium | 452, 1 | 507, 1 |
| Cannon, Rockets and IR missile (`fx-all-chase`), Medium | 646, 1 | 620, 1 |
| The three later missiles (`mis-all-far`), Low | 3,440 (3,421 / 19 / 0), 2 | 3,489 (3,477 / 12 / 0), 2 |
| The same, Medium | 3,220 (3,204 / 15 / **1**), **3** | 3,332 (3,320 / 12 / 0), 2; flown twice more: 3,395 and 3,118, largest step 2 |
| The Firestreak's larger explosion (`fire-burst`), Medium | 2,272 (2,267 / 5 / 0), 2 | 2,148 (2,141 / 7 / 0), 2 |
| One 1000 kg bomb (`d1-chase`), Low | 2,088 (2,087 / 1 / 0), 2 | 2,215 (2,212 / 3 / 0), 2 |
| The same, Medium | 2,033 (2,031 / 2 / 0), 2 | 2,012 (2,010 / 2 / 0), 2 |
| Four 500 kg bombs (`d5-chase`), Low | 3,865 (3,860 / 5 / 0), 2 | 3,839 (3,835 / 4 / 0), 2 |
| The same, Medium | 3,600 (3,597 / 3 / 0), 2 | 4,212 (4,209 / 3 / 0), 2 |
| Bomblets (`xs-chase`), Low | 58, 1 | 53, 1 |
| The same, Medium | 51, 1 | 43, 1 |

On twelve of the thirteen pairs the final build differs from the installed one by what two flights of the installed build differ by. **On `mis-all-far` at Medium one pixel is three steps from the installed player**: capture `m3-01`, pixel (923, 497), RGB (198, 255, 45) installed and (197, 255, 42) here, a green-yellow glow with green saturated, the blue channel 3 apart. In three control pairs of that route the largest step is 2. The bombs' round had one pixel at 3 on the same route. This was not investigated further: the paths the nine weapons run through are arithmetic-neutral as described [above](#laser), but a different instruction order in a moved function could round one channel differently. That is an inference, not a finding. It is recorded under the [rule](#optimisation-rule).

**Stills.** The eleven sheets of the final player's flights (`sheets/laser-*.png`) were compared by eye with the designer's sheets of the tuning player (`sheets/lz-designer/`), the four close-ups enlarged twice and brightened among them. They show the same things; the differences are of placement (sparks, stars and embers are seeded from model addresses), and one in kind: in `laser-ahead-close-2x.png` at f05 Medium, the designer's flight lights the building beside the craft more than the final flight does, which is the `laser-a2` two-state spread. The legacy and 3.0-ceiling stills were not looked at by eye.

**A hit on a moving target: not seen, so the design's rule for it is untested.** The design keeps a scar where its first hit landed and leaves one conditional rule: if the engine moves a laser's haze with a moving target, scars near the haze's first origin are to be freed once the haze has moved more than 300 units. No flight showed a haze that moves: `laser_trace.py` gives 0 moving hazes of 7 or 12 on every Original flight with the level-2 trace, and three routes that held Left, Right or the nose up while firing (`lz-mv1` to `lz-mv3`) struck the same building with 0 of 19 moving, because the craft did not turn on the pad and the laser's charge ran out about 1.2 s into the hold. The rule was neither needed nor ruled out, and no source was changed for it.

**Not checked:**

- Play. No one has fired it by hand, and nothing was seen moving.
- A laser fired by another craft; a hit on a moving target; a hit on the ground, at a grazing angle or seen from above; bolts flown to their full range without striking.
- Any mission but the first, and the cockpit.
- Gamma Correction levels other than the default, and resolutions other than 1920 × 1080 (and the legacy renderer's 640 × 480).
- The legacy and 3.0-ceiling stills by eye.
- Why `laser-a2` at Medium gives two states.
- Real older hardware; the ThinkPad T43 is [deferred](#limits) as before.

<a id="validation-bombs"></a>
### What falls: BOMBLETS, BMB-1000 and BMB-500 (16 December 2026; checked before the install of 09:22)

**In short.** Both architectures build without a warning and pass the 138 of 146 tests that passed before. Original equals the installed players' Original by pixels on ten routes, with a largest step of 1. Low and Medium were flown on the full renderer on both architectures and at an OpenGL 3.0 ceiling with and without multisampling, and Low on the legacy renderer at its default tier and at a 1.4 ceiling, with no error line in any flight. The six earlier weapons, flown beside the installed build, differ from it by what two flights of the installed build differ by, with one route over that for a reason that was found. **Nobody has played it, and nothing was seen in motion:** everything below was judged from logs, counters and stills 100 ms apart.

**Builds.** The kit's `build.sh 64` and `build.sh 32`, with the toolchain of the earlier work. The final players are x86-64 `db89f990a1e9602d32726c08298506913aa56d6b9fe7c8071beed493621d36f8` and i686 `c6fe9c6f64fc2f73e2ce17714126bcd8dc443cc8da7fd2891a2013588ca97332`, with no warning and no error on either. They are the sixth pair that was meant to be final. *(16 December 2026, the LASER's round: those were incremental builds into existing folders. A full i686 build of the same tree prints 2 warnings in unchanged third-party code, and 5 more with every CTest target, none in this work's files ([LASER](#validation-laser)).)* The pairs:

| Build | x86-64, i686 | Why it was not the last |
| --- | --- | --- |
| First | Not kept | Its stills showed a falling bomb's sparks as flat kites under the nose camera |
| Second | Not kept | Its figures showed bomblet bursts that added too little at a distance |
| Third | `05ee0a6406f0…`, `739530fb8269…` | Passed a complete round; its stills then showed a blast's shock rings as hard white bands from the nose camera |
| Fourth | `e6c35cef8a74a2d20c341e70963c6a4c367ab5e633d01bcc38e1dab5e9882205`, `2d8647211f580af189ecf347bd3ffa6ce2603a961e3b510c21b5477cd164fe53` | Passed the round again; its stills at full size showed the blast's glow cut by the street in a straight line |
| Fifth | `9e2d7f1928664e02b8430f64b9cc24da373f13cf59e9d0bdc01a2954bd44e323`, `94ea433d3013af939449e9e44cf91be74e7aa22877c0014782d8bf1d7d95c94e` | Passed the round a third time; its stills from the nose camera, enlarged and brightened, still showed a fainter straight edge: the glow a blast's first fireball starts before the blast is known |
| Sixth, final | `db89f990…`, `c6fe9c6f…` | Every check below was run again on it |

The fourth, the fifth and the sixth differ in one rule, [a blast's glow lies on the street](#bomb-close), and its test: the fifth applies it to the blast's own glow and the sixth also to the first fireball's. The fifth build's round gave the figures of the sixth's to within what two flights differ by; they are kept in the kit (`report-bomb-fifth.txt`, `same-bomb-fifth.log`, `timing-bomb-final-fifth.txt`).

**CTest**, 146 tests: 138 pass on x86-64 and on i686, and the same eight fail on both as before this work, for want of optional packs or a display in the build environment (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). `weapon-fx` passes on both; [what it checks now](TESTING.md#weapon-fx-bombs).

**Generated files**, run from `gp1` on the final tree, each ending with return code 0:

| Check | Result |
| --- | --- |
| `python3 -B scripts/catalog_weapon_fx.py --check` | 1,401 entries; the 51 new ones are the kind `BOMBLET` |
| The Blender 5.2.3 bake with `-- --check` | “weapon_fx_assets.h matches the .blend”; 3,272,334 bytes, 16,229 vertices, 31,368 triangles, as before: no mesh was added |
| `python3 -B scripts/fit_weapon_fx.py --check` | Passes, with the same largest differences as before (0.02, 0.07, 0.10) |
| `python3 -B scripts/preview_weapon_fx.py --details` | Largest difference between neighbouring detail versions 40 of 255, as before |

**Flights.** The same disc (the English PC OEM release, v1.19.2), flight tool and settings as [the earlier work's](#validation-flight): a fixed 7 ms game step, a private home, settings file and saves, silent audio, an offscreen 1920 × 1080 surface with every option at its maximum, and a capture every 100 ms. All in Mission 1, with the weapons editor on a key of the flight's own (`[DebugKey] Weapons = 48`) arming the weapon, and Hover_Down bound to X in the private settings because the route language cannot name its default key. The routes are written by the kit's `mkbomb.py`:

| Routes | What they fly | Captures |
| --- | --- | --- |
| `d1-chase`, `d1-side`, `d1-close` | One 1000 kg bomb dropped on the street from between 30 and 40 m: from behind, from the external side view, and from the nose camera pitched down at the street | 80 |
| `d5-chase`, `d5-side`, `d5-close` | Four 500 kg bombs, Fire held for 1.2 s, the same three views | 80 |
| `xs-chase`, `xs-side` | A stream of bomblets, Fire held for 0.4 s, on the street from 20 m: from behind and from the side | 42 |
| `xs-close` | The same from 10 m, from behind: the bursts fill the lower half of the picture | 42 |
| `xb-side` | The same on the landing pad, where the original's haze is [hidden](#bomblet-pad) | 42 |

Each route has a no-fire twin (`idle-…`), flown once on the installed player. `final_bomb.sh` flies the 63 check flights of a build and `report_bomb.sh` reads them into one file; `phases.py` and `table_bomb.py` make the [table of light by phase](#bomb-targets); `scene_same.py` finds a flight that started in [another scene](TESTING.md#weapon-fx-bombs).

**How to read the counts.** As [before](#validation-flight), a counter line is a running total printed every 250 effects, so a flight's last line is within 250 effects of its end. A stream of bomblets replaces fewer than 2,000 effects, and at the trace level these flights use the line is printed every 2,000: **the bomblet flights have no counter line**, and their renderers were compared in stills instead.

| Question | Flights | Result |
| --- | --- | --- |
| Does **Original** still equal the installed player's? | Ten routes at Original on x86-64: this work's player against the installed one | Differing pixels, largest step 1 on every route: 1000 kg bomb 66, 43 and 56 in 80 captures (behind, side, nose); 500 kg bomb 109, 23 and 35; bomblets 9, 16 and 1 in 42; on the pad 118 |
| The same on **i686** | The three side routes: this work's i686 player against the installed i686 player | 35, 32 and 23 pixels, largest step 1 |
| Did every flight start in its scene? | All 63, against the installed player's Original flight of the route, before anything is fired | Yes. The three flights without anti-aliasing differ from an anti-aliased reference by about 116,000 pixels of edges and are flagged by the script for that; their scenes are the same |
| Low and Medium on the full renderer | Ten routes at each level | No error line; every capture written. 1000 kg bomb from behind: 4,011 effects replaced, about 150 particles, 5,527 lengths of thread, 1 falling bomb followed, and at Medium 1,103 lights handed over. 500 kg bombs from behind: 8,093 effects, about 417 particles, 10,985 lengths, 4 bombs followed, 2,217 lights |
| **i686** | The three side routes at Low and Medium | No error line. The same counts as x86-64: 4,022 effects, 147 to 149 particles, 5,304 lengths and 1,147 lights for the 1000 kg bomb; 8,049 effects, 14,242 lengths and 2,494 lights for the 500 kg bombs (particles 420 to 425). Light by phase within 0.01 of the x86-64 figures |
| **Medium and Low at `OpenGLVersion = 3.0`**, Medium also with `AntiAliasing = off` | The three routes from behind | Cast light set up with `samples=4` and `samples=0`; the same effects, lengths and lights as without the ceiling (4,011 and 1,103; 8,093 and 2,217); no error line; every capture written. The flight tool prints `FAILED` for these nine because it expects the stencil shadow backend, which that ceiling does not offer; the game ended normally, as in the [earlier work](#validation-flight) |
| **Legacy renderer** (640 × 480, software OpenGL, on a private virtual display) | The three routes from behind: Original, Low and Medium at the default tier, Low at `OpenGLVersion = 1.4` | All twelve ended with return code 0, every capture and no error line. 1000 kg bomb: 4,013 effects, 146 particles, 5,527 lengths, the same at the 1.4 ceiling. 500 kg bombs: 8,083 effects, 417 particles, 10,976 lengths. The engine draws a few glows more or fewer at 640 × 480, as the earlier work found. Medium logs “Effects = medium needs the full renderer; the legacy renderer runs low” and has Low's counters, with no light |
| Bomblets on the other renderers | Stills of the same captures at the 3.0 ceiling and on the legacy renderer | The fuse, the dome, the sparks, the amber glow and the flames are there at Low on each. On the legacy renderer the original's own blue haze is far dimmer than on the full renderer, at Original too: that is the [known difference](#limits) of that renderer's glow sprites and not this work's |
| Particles differ by a few between flights | The counters above | Up to five between two flights of one route (420 to 425), as before: where the engine places a model seeds the sparks |

**The six earlier weapons, beside the installed build.** This work touches code they run through, so they were flown again: `same_bomb.sh` flies the final and the installed player side by side on their routes and compares capture by capture. Two flights can only be compared that way when the engine placed every model at the same address in both ([why](TESTING.md#weapon-fx-bombs)), so a pair is flown again until it did; one of the seven pairs needed a third flight. `same_ctl.sh` is the control: the installed player flown twice the same way.

| Route, level | Final against installed | Installed against installed (control) |
| --- | --- | --- |
| IR missile (`ir-far`), Low | 1,026 pixels; largest step 1 | 1,117; 3 at step 2 |
| IR missile, Medium | 1,098; 1 at step 2 | |
| Rockets (`rk-far`), Medium | 501; largest step 1 | |
| Cannon, Rockets and IR missile (`fx-all-chase`), Medium | 616; largest step 1 | |
| The Firestreak's larger explosion (`fire-burst`), Medium | 2,215; largest step 1 | 2,383; 7 at step 2 |
| The three later missiles (`mis-all-far`), Low | 6,867; 17 at step 2 | |
| The same, Medium | 6,636; 15 at step 2 and one pixel at 3 | 3,291; 7 at step 2 |

Every pair drew the same shapes kind for kind, and no flight had an error line. One pixel of all these captures differs by 3 of 255, and no other by more than 2. Five of the seven are at or under the control's figures. **The three later missiles' route is about twice the control**, and the reason is the particle pool: this work raised it from 384 to 512 particles (a 1000 kg bomb alone starts about 150). The pool is a ring, so on that route, where eighteen missiles strike within seconds, the same particles come to lie in other slots and are drawn in another order, and where their glows overlap the sum rounds differently. A build with the pool set back to 384 and nothing else changed gives 3,375 pixels there at Low, the control's level (it was made from the fourth build's source, which differs from the final one only in the bombs' glow rule). So the difference is real, it is the pool, and it is one step of 255 on up to 567 pixels of a capture, about 6,800 pixels in 94 captures of 1920 × 1080. Of those, 15 to 17 pixels of the route are at a step of 2 (the control has 7) and one is at 3: that pixel lies in the saturated heart of an explosion, with red and green at 255 and blue at 63 in three flights of the installed build and 66 here, where the most glows are added over one another. (The fifth build's pair gave 6,822 and 6,689 pixels with 25 and 21 at step 2 and none above.) It is recorded under the [rule](#optimisation-rule).

**Stills.** Looked at for the final build: every weapon from behind, from the side and close in front at four moments, Original, installed and this work in three columns (`sheets/final3-…`); the nose view of both bombs at 0.8 of full size, and enlarged and brightened where the hard rings and the cut glow had been found (`sheets/final6-…`), with no straight edge left; and the 3.0 ceiling and the legacy renderer. What they show is described under [targets and results](#bomb-targets) and [the close view](#bomb-close).

**Not checked:**

- Play. No one has flown it by hand, and nothing was seen moving.
- Any mission but the first, any surface but Mission 1's street and landing pad, and any target that moves.
- Bombs dropped from higher than 40 m or while flying fast; bomblets from higher than 20 m.
- The legacy renderer and the 3.0 ceiling from the side and from the nose camera (flown from behind only), and i686 from behind and from the nose camera (flown from the side only).
- Real older hardware. The ThinkPad T43 is [deferred](#limits) as before.
- FOAM, beyond finding that there is [nothing to draw](#foam).

<a id="validation-flight"></a>
### Missiles in flight (15 December 2026; installed that day at 18:42)

Run on 15 December 2026 from the uncommitted working tree on `beta-3` (last commit `039988d`). **When the checks ran nothing was installed or committed, and nobody has played it:** every check is a build, a test or a scripted flight with captured frames. *(Installed at 18:42 that day, after these checks, and then committed; each installed player was flown once more from its installed place: [record (reference)](HISTORICAL-REFERENCES.md#ref-0e8b98e85556).)*

**Builds**, in the project's offline build environment, every target, with no error and no warning on either architecture:

| Player | SHA-256 | In the kit |
| --- | --- | --- |
| x86-64 | `ae23a209b35482d3c4e151df2a648558447e80befed018644c80cf26b0bee49e` | `players/new-64` |
| i686 | `8378be6deba6f6047ce3e5fd9155a6803924e12c7a4a78d1bca100333bc2e439` | `players/new-32` |

These are the third complete build, from `weapon_fx.c` of 1,749 lines and `tests/weapon_fx.c` of 804.

- **The first** (`9ad5ff6d…` and `0c280858…`, kept as `players/pre-close-64` and `pre-close-32`) passed CTest and the flights of the table below as far as they had been flown, and its video passes were made; the stills then showed the fault at a bolt's close pass ([the filament](#filament)).
- **The second** (`9ede7772…` and `6c7a0fce…`, kept as `players/second-64` and `second-32`) has the rule for the close pass. It passed CTest, the whole matrix and the single routes, and the [video](#video-flight) is made from it. Its [frame-time comparison](#performance-flight) with the installed player then showed what the lens flare cost.
- **The third** differs from the second in one function, the lens flare's disc building, which was shown to draw the same triangles to the last bit ([what a disc costs](#flare-cost)). CTest, the generator checks, the whole matrix, the single routes and the frame-time comparison were all run again on it. **Every result below is from this final build unless it names another.**

The unchanged players they are compared with are `players/head-64` `0ae9a397…` and `head-32` `527846fe…`, built from commit `039988d` and the same bytes as the installed `gp1/build/gpolice-native` and `gp1/build32/gpolice-native`.

**CTest**, 146 tests: 138 pass on x86-64 and on i686, and the same eight fail on both as before this work, for want of optional packs or a display in the build environment (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). `weapon-fx` passes on both; what it gained is listed in the [testing guide](TESTING.md#weapon-fx-flight). The kit's `ctest_mis2.sh` runs both.

**Generated files**, run from `gp1` on the final tree, each ending with return code 0:

| Check | Result |
| --- | --- |
| `python3 -B scripts/catalog_weapon_fx.py --check` | 1,350 entries: `BOLT` 102, `BURST_HAZE` 51, `EXHAUST_HAZE` 51, `FIREBALL` 165, `FLASH` 1, `GLOW` 102, `IMPACT_HAZE` 51, `MISSILE_GLOW` 204, `MUZZLE` 52, `PARTICLE` 51, `SHOCK` 10, `SPIKE` 102, `TRACER` 408; the header, with the four lens flare fingerprints, is current |
| The Blender 5.2.3 bake with `-- --check` | “weapon_fx_assets.h matches the .blend”; 3,272,334 bytes, 16,229 vertices, 31,368 triangles |
| `python3 -B scripts/fit_weapon_fx.py --check` | Passes, with the same largest differences as before (0.02, 0.07, 0.10): the fitted explosions did not change, and the added layers are left out of the fit |
| `python3 -B scripts/preview_weapon_fx.py --details` | Largest difference between neighbouring detail versions 40 of 255 (26 before), at the bolt aura's change from the near to the middle version ([limits](#limits)) |

**Flights.** Same disc (the English PC OEM release, v1.19.2), Mission 1, same flight tool and settings as [the earlier work's](#validation-missiles): a fixed 7 ms game step, a private home, settings file and saves, silent audio, an offscreen 1920 × 1080 surface, every option at maximum, `[DebugKey] Weapons = 48` and the [weapons editor](DEBUG-TOOLS.md) where a route needs the later missiles. The player's own settings file was not read or changed. The routes:

- **The combined routes** `mis-all-far.txt`, `mis-all-close.txt`, `mis-all-side.txt` and the burst route `fire-burst.txt`, as [before](#validation-missiles).
- **Two new routes for the weapons Mission 1 carries**, written by the kit's `mkstd.py`: `ir-far.txt` fires one IR missile and `rk-far.txt` a short burst of Rockets from behind at the far wall, each with a capture every 100 ms (27 captures) and a no-fire twin (`idle-ir-far.txt`, `idle-rk-far.txt`).
- **The first three weapons' route** `fx-all-chase.txt` (Cannon, Rockets, IR missile; 22 captures), to see that the earlier weapons are as they were.
- **One route per later missile and view** (`hyp-`, `fire-`, `star-` with `far`, `side`, `close`), each with a no-fire twin for the far and side views, for the light figures.

`matrix_mis2.sh` flies the whole matrix (50 flights) and `report_mis2.py`, `frames_mis2.py` and `caps_mis2.py` read it; `final_mis2.sh` flies the single routes at Medium and `added_mis2.py` measures them; `control_mis2.sh` flies the controls named below. The matrix and the single routes were flown on the second build and again on the final build (the second build's logs and summary are kept as `matrix-mis2-second.log`, `final-mis2-second.log` and `report-mis2-second.txt`).

**How to read the counts.** The module's counter line is a running total printed every 250 effects ([diagnostics](#diagnostics)), so a flight's last line is within 250 effects of its end, not its end. The figures called *counters* below are last lines. Where an exact count matters, the draw trace is counted instead: one line for each catalogued shape the engine draws, replaced or not.

| Question | Flights | Result |
| --- | --- | --- |
| Does **Original** still equal the installed player's? | Seven routes at Original on x86-64: this work's player against the unchanged one | Differing pixels: far 150 in 94 captures, close 24, side 308, burst 30 in 36, IR missile 32 in 27, Rockets 43 in 27, first three weapons 29 in 22. Largest step 1 everywhere, the noise between two flights. Draws, triangles, packets and shadow counts identical on every compared frame (5,023, 5,112, 5,023, 2,273, 390, 402 and 1,933 frames). The second build gave 133, 39, 289, 68, 43, 35 and 38 pixels, also of step 1 |
| The same on **i686** | Far and burst routes: this work's i686 player against the unchanged i686 player | Far: 113 pixels in 94 captures, largest step 1; counts identical on 5,022 frames. Burst: at most 6 pixels of step 1 in each capture before the explosion; in the twelve captures of the explosion the flat debris lies differently (145 to 408 pixels a capture), as it does between any two i686 flights ([earlier finding](#validation-missiles)); counts identical on all 2,265 compared frames |
| Does the engine still draw the same things? | Far route at Low with the draw trace: the unchanged player and this work's | The same draws kind for kind (376 tracers, 8 muzzle flashes, 680 spikes, 1,485 impact domes, 324 launch puffs, 771 flashes, 2,310 fireball frames, 3,166 bolts, 2,514 glows, 920 burst domes), apart from the missile glows: 15,215 against 14,507, which is the 708 draws of the Rockets' glow, now in the catalogue. This work's Medium, i686 and OpenGL 3.0 flights have the same counts |
| Low and Medium, fired at a distance | Far route | No error line. Counters: 15,581 effects replaced, about 710 particles, 124,167 ribbon links, tails and trail lengths, 18 missiles followed, 2,425 lens flare discs redrawn; Medium handed over 2,309 lights |
| Close in front | Close route | No error line. 12,212 effects, about 650 particles, 80,153 lengths, 18 missiles, 540 discs; 1,753 lights at Medium, the installed version's figure: the missiles strike before their travelling light starts |
| From the side | Side route | No error line. 4,790 effects, about 275 particles, 83,565 lengths, 18 missiles, 635 discs; 120 lights, the installed version's figure: the missiles leave the view before their travelling light starts |
| The Firestreak's larger explosion | Burst route | No error line. 10,035 effects, about 335 particles, 43,623 lengths, 8 missiles, 1,830 discs; 1,636 lights at Medium |
| The IR missile and the Rockets | `ir-far`, `rk-far` at Low and Medium | No error line. IR missile: 1,516 effects, 13 particles, 5,134 lengths, 1 missile, 1,395 discs, 163 lights. Rockets: 1,255 effects, 74 particles, 9,315 lengths, 3 missiles, no disc (a rocket draws no lens flare), 231 lights |
| The first three weapons together | `fx-all-chase` at Low and Medium | No error line. 8,120 effects, 300 particles, 43,319 lengths, 7 missiles, 1,460 discs; 1,769 lights |
| **i686** | Far and burst routes at Low and Medium; `ir-far` and `rk-far` at Medium | No error line. The same counts as x86-64 on every route (15,581 and 10,035 effects, 2,309 and 1,636 lights, 2,425 and 1,830 discs; 1,516 and 1,255 effects on the two single routes) |
| **Medium at `OpenGLVersion = 3.0`**, with 4× multisampling and with `AntiAliasing = off` | Far and burst routes | Cast light set up with `samples=4` and `samples=0`; the same counts, lights and discs; no error line; every capture written. The flight tool prints FAILED for these four, because it expects the GPU shadow backend and at this ceiling the shadows run on the CPU, as in every earlier version's flights |
| **Legacy renderer** (640 × 480, Mesa software OpenGL, on a private virtual display) | Far route: Original, Low and Medium at the default (support tier 2.1), Low and Medium at `OpenGLVersion = 1.4`. Burst route: Low at both. `ir-far`: Low | All eight ended with return code 0, with every capture and no error line. Low's counters at both ceilings: 15,287 effects, 712 particles, 124,505 lengths, 18 missiles, 2,425 discs. Medium logged `[effects] Effects = medium needs the full renderer; the legacy renderer runs low` and ran at level 1 with the same counters at both ceilings. Burst route: 6,867 effects, 284 particles, 42,050 lengths, 8 missiles, 2,145 discs at both; as in the earlier work no Firestreak ended in the larger explosion there. IR missile: 1,516 effects, 13 particles, 5,134 lengths, 1 missile, 1,395 discs, the full renderer's figures |
| Why fewer effects on the legacy renderer's far route? | The draw traces of the legacy flights, and a control: the unchanged player on the legacy renderer at Low | The engine itself draws fewer lengths of the hypervelocity wake at 640 × 480: 2,731 bolt draws against the full renderer's 3,166; every other kind is within four draws. The unchanged player draws the same 2,731 there, so it is not this work's doing. Why the engine does so was not looked into |
| Particles differ by a few between flights | The counters above | Two flights of one route and level differ by up to six particles (far route: 708 to 712; side route: 274 to 280 over both builds). The sparks' irregularities are seeded from the address of the flame's model, which the engine does not always choose alike; the draw traces of two such flights differ only in those addresses, with the same clock ticks and places. Effects, lengths, lights, missiles and discs are the same in every flight of a route |

**The final build against the second build.** Every counter of the table above is the same in the second build's matrix and the final build's, apart from the few particles. Picture for picture the two can only be compared where the flame's model address, which seeds the flicker and the sparks, came out the same in both flights:

| Flights | Result |
| --- | --- |
| Firestreak and Starburst from the side at Medium (`fin-fire-side`, `fin-star-side`), second build against final | 336 differing pixels in 29 captures and 658 in 32; largest step 1 |
| The IR missile's route, the one with the most lens flare, flown one at a time until the address matched (`same_mis3.sh`, `same_mis3b.sh`) | Low: 1,032 differing pixels in 27 captures, largest step 1 except on 34 pixels of one capture, which differ by 2. Medium: 1,022 pixels, largest step 1 |
| Control: the final build flown twice at Low with the same address | 970 differing pixels, largest step 1 except on 32 pixels of that same capture, which differ by 2 |

So the final build's pictures differ from the second build's by what two flights of one build differ by. The step of 2 is in the control as well: on that capture the missile's glows, halo and lens flare lie over one another, and one-step differences of two additive layers add up. Flights whose address differs are not comparable at all (the IR missile's route: 285,000 pixels with steps up to 79, all of it the flicker's phase and the sparks), which is why the matrix's own flights were not used for this.

**The light a missile adds in flight**, at Medium, over the no-fire flight of the same route, summed over the captures between launch and hit and divided by what Original adds there (`added_mis2.py`; the last column is the version before this work, measured the same way on its own captures; the second build and the final build give the same figures to the last digit shown):

| Missile, view and stretch | Captures | Medium ÷ Original | Before this work |
| --- | --- | --- | --- |
| MIS-STAR from behind, the eight flames in flight | f03 to f09 | 1.53 | 1.02 |
| MIS-STAR from the side, the flames in flight | f03 to f09 | 1.59 | 1.11 |
| MIS-FIRE from the side, lit and passing | f06 to f12 | 1.53 | 1.08 |
| MIS-FIRE from behind, from lighting to the hit | f06 to f16 | 1.18, rising from 1.08 to 2.26 as the missile recedes | 1.00 |
| MIS-HYP from the side | f00 to f13 | 1.28 | 1.14 |
| MIS-HYP from behind | f01 to f03 | 0.90 | 0.83 |
| Rockets from behind, in flight | f03 to f06 | 1.42 (Low 1.39) | 1.00 |
| IR missile from behind, from lighting to the hit | f07 to f24 | 1.10 (Low 1.08) | 0.96 |

These are sums over the whole picture, so they include what the engine itself adds at every level: its lens flare, which is large and whose brightness is unchanged, and its launch tint. That is why the two missiles seen from behind with a lens flare in the picture, the IR missile and the Firestreak, show the least, and why the Firestreak's figure rises as the missile and its flare recede. Where the flames themselves carry the picture (the Starburst before its bolts light, the Rockets, the views from the side) the gain is 1.4 to 1.6 times, about the one and a half that was aimed at. **The hypervelocity wake seen from behind still adds less light than the original's** (0.90; 0.83 before this work): the original's sprites all face the camera and add up along the line of sight, while the mesh bolt is seen end-on and its aura, lit by its side, adds nothing there ([limits](#limits)). After a hit the original adds nothing more, while the thread of the trail stays for up to 2.6 s.

**The travelling light** was looked at as Medium minus Low on `ir-far`, where nothing else differs between the two levels away from the effects themselves: from about 2.2 s after the trigger the building face ahead is lit red-gold, first on 12,000 pixels by a mean of 4 of 255 in red, then on 24,000 to 35,000 pixels by a mean of 8 to 13 and at most 45 to 98, growing as the missile nears it (the second build's flights: 11,000 pixels by 4.5, then 24,000 to 33,000 by 8 to 12, at most 71 to 85). On the close and side routes the light counters equal the installed version's (1,753 and 120), which suggests that no travelling light was handed over there: a missile's light starts half a second to two seconds after its launch, according to the missile ([table](#travelling-light)), and by then those missiles have struck or left the view.

**A bolt passing the camera** (`star-side`, the capture in which a submunition passes the lens): over the no-fire capture, Original adds 12.9 million (the sum of 8-bit steps over the picture) and 141 full-white pixels. The installed version adds 1.28 times that light and 2,302 full-white pixels; the first build of this work, with its hot head and split flash at the lens, 1.95 times and 5,019; the second and the final build 1.19 times and 1,429. Of the other captures only the one in which the bolts light changed between the first build and the later two, from 1.20 to 1.04 times the original's light: the split flashes of the nearest submunitions are close to the lens there too.

**A Starburst bursting close in front** (`star-close`, the captures of the bursts): over the capture before the bursts, summed over the eight captures of the bursts, the installed version adds 1.48 times the original's light at Medium and 1.46 at Low, with 2.68 and 2.59 times as many full-white pixels (those of the eight captures less those already white in the capture before); this work adds 1.31 and 1.28 times the light, with 1.67 and 1.51 times the full-white pixels. The second build's flights gave the same light and 1.70 and 1.53 for the white, counted slightly differently (2.65 and 2.57 for the installed version). Still brighter than the original, as intended, and no longer a solid ball ([crowd](#crowd)).

**What the captures show**, Original beside Low and Medium:

- **Every missile** has a thread behind it in its own colour that is still there after the hit, a few sparks beside its path, and a halo around its flame. The IR missile's red glows now sit on one continuous red line; the Rockets leave pink threads where the original leaves nothing between launch and hit.
- **The lens flare** discs are smooth rings in the original's place, size and tint.
- **The earlier weapons' effects** (Cannon, launch puff, flashes, fireballs, shock ring) look as they did.
- **The legacy renderer** at Low draws the flames, glows, bolts and threads in full colour at both ceilings; at Original it draws the original glows very dimly, the known [legacy glow item (reference)](HISTORICAL-REFERENCES.md#ref-8d754bd6628b).

**One flight that did not repeat.** In the first build's matrix, one flight of the *unchanged* i686 player on the burst route showed a different scene from its very first capture, before anything is fired: the traffic stood elsewhere (281,200 differing pixels in the capture of the weapons editor). It did not happen again: the first build's flight of that route, both flights of the second build's run and of the final build's run (one of each pair the unchanged player again) and two more flights of the unchanged player flown as a control all show one and the same scene, within 8 pixels of step 1 a capture before the explosion. It is the unchanged player, so it is not this work's doing; it is recorded because a comparison against such a flight would be worthless. Four captures of it are kept in the kit under `anomaly-i686-burst/`.

**Not checked.** No play test, and nothing watched in motion: the trail's fading, the flicker, the pulse and the travelling light have only been seen as stills 100 to 150 ms apart and as video frames. The missiles were only fired in Mission 1, at its walls and pad, from the player's craft in the outside views; not in the cockpit view, not by other craft, not in the missions that issue the later three. Medium was run at an OpenGL 3.0 ceiling on a driver that offers more, not on a driver that stops there; the legacy pictures are from software OpenGL; no real old hardware. More than 448 trail points or more than 16 lights at once were not provoked. Whether another weapon draws the lens flare or the bolt shapes was not looked at.

<a id="validation-missiles"></a>
### MIS-HYP, MIS-FIRE and MIS-STAR (13 December 2026; installed on 14 December at 09:08)

Run on 13 December 2026 from the uncommitted working tree on `beta-3` (last commit `e4cc9ac`), on top of the installed version's source. **Nothing had been installed or committed when these checks ran, and nobody has played it:** every check is a build, a test or a scripted flight with captured frames. The two players below were installed at 09:08 on 14 December 2026, when the user answered the report of these checks with "yes install"; each then flew the far route at Medium from its installed place with the same counts as in the table ([record (reference)](HISTORICAL-REFERENCES.md#ref-5b0d5d71788b)).

**Builds**, in the project's offline build environment, with no error and no warning on either architecture:

| Player | SHA-256 | In the kit |
| --- | --- | --- |
| x86-64 | `27e821f7476e0fb22d033fdfea88ab2df830e15057bf2d59787c8833b7e70dbe` | `players/wip-64` |
| i686 | `4ffb31274de3512f0d87ef75d5a800bd2e34e82bdeb545d8344c68af289b79f4` | `players/wip-32` |

Each weapon was first checked on earlier builds of this work; the last of those were `750084a4…` (x86-64) and `1e6edd92…` (i686). The coarser versions of the bolt were then redone ([why](#bolt-detail)), both players rebuilt, and every flight in the table below was flown again on the players above.

**CTest**, 141 tests: 133 pass on x86-64 and on i686, and the same eight fail on both as before this work, for want of optional packs or a display (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). `weapon-fx` passes on both; what it gained is listed in the [testing guide](TESTING.md).

**Generated files**, run from `gp1` on the final tree, each ending with return code 0:

| Check | Result |
| --- | --- |
| `python3 -B scripts/catalog_weapon_fx.py --check` | 1,299 entries: `BOLT` 102, `BURST_HAZE` 51, `EXHAUST_HAZE` 51, `FIREBALL` 165, `FLASH` 1, `GLOW` 102, `IMPACT_HAZE` 51, `MISSILE_GLOW` 153, `MUZZLE` 52, `PARTICLE` 51, `SHOCK` 10, `SPIKE` 102, `TRACER` 408 |
| The Blender 5.2.3 bake with `-- --check` | “weapon_fx_assets.h matches the .blend”; 3,050,127 bytes, 14,848 vertices, 28,658 triangles |
| `python3 -B scripts/fit_weapon_fx.py --check` | Passes, with the same largest differences as before (0.02, 0.07, 0.10): the fitted explosions did not change |
| `python3 -B scripts/preview_weapon_fx.py --details` | Largest difference between neighbouring detail versions 26 of 255 (the bolt's sheath, on a few pixels), where it was 19 before these meshes ([figures](#bolt-detail)) |

**Flights.** Same disc, Mission 1, same flight tool and settings as [below](#validation-levels): a fixed 7 ms game step, a private home, settings file and saves, silent audio, an offscreen 1920 × 1080 surface, every option at maximum. Each settings file also holds `[DebugKey] Weapons = 48`, and each route opens the [weapons editor](DEBUG-TOOLS.md) and arms the missiles before it fires. The routes, written by the kit's `mkall.py` and `mkmis.py`:

- **The combined routes** `mis-all-far.txt`, `mis-all-close.txt` and `mis-all-side.txt` arm eight rounds of each missile, fire the Cannon and the Rockets briefly, then hold Fire for 1.2 s with MIS-STAR, MIS-FIRE and MIS-HYP in turn (the order Weapon Select gives them), with a capture every 150 ms: 94 captures. Far is the view from behind, firing at the wall ahead; close is that view with the nose pitched down for 230 ms, so the missiles strike the pad a short way in front; side is the outside view from ahead of the craft.
- **The burst route** `fire-burst.txt` fires Firestreaks from behind until one ends in the [larger explosion](#sizes-missiles): 36 captures.
- **One route per weapon and view** (`hyp-`, `fire-`, `star-` with `far`, `side`, `close`), used while each weapon was built.

| Question | Flights | Result |
| --- | --- | --- |
| Are the missiles armed, selected and fired? | Every route | The first capture shows the editor with the rounds set. In the following captures the HUD names MIS-STAR, MIS-FIRE and MIS-HYP in turn and each count falls from 8 as the weapon fires |
| Does **Original** still equal the installed player's? | The four routes at Original: the installed x86-64 player `13ff99f0…` against the final one | Far: 147 differing pixels in 94 captures. Close: 30. Side: 306. Burst: 44 in 36 captures. Largest step 1 everywhere, which is the noise between two flights. Draws, triangles, packets and shadow counts are identical on every compared frame (5,027, 5,120, 5,040 and 2,263) |
| The same on **i686** | Far route: the final i686 player against the installed x86-64 player. Burst route: against the installed i686 player `c993d788…`, and the final player a second time | Far: 169 pixels, largest step 1. Burst: 37 pixels of step 1 in the captures before the explosion. In the twelve captures of the explosion the flat debris lies differently in any two i686 flights (2,749 pixels between two flights of the same build), so those cannot be compared by pixels; the frame counts are identical on all 2,276 frames |
| Low and Medium, fired at a distance | Far route: Low, Medium | No error line. 14,053 effects replaced, 377 particles, 2,381 ribbon links and tails; Medium handed over 1,806 lights |
| Close in front | Close route: Low, Medium | No error line. 12,029 effects, 377 particles, 403 links; 1,753 lights at Medium |
| From the side | Side route: Low, Medium | No error line. 4,004 effects, 633 links; 120 lights at Medium |
| The Firestreak's larger explosion | Burst route: Low, Medium | No error line. 8,039 effects, among them 85 draws of the shock ring, 594 of thrown stars and 2,478 of glows; 214 particles; 2,979 links and tails; 1,206 lights at Medium |
| **i686** | Far and burst routes at Original, Low and Medium | No error line. The same counts as x86-64 (14,053 and 8,039 effects, 1,806 and 1,206 lights). Crops of Low and Medium look the same as x86-64's |
| **Medium at `OpenGLVersion = 3.0`**, with 4× multisampling and with `AntiAliasing = off` | Far and burst routes | Cast light set up with `samples=4` and `samples=0`; the same counts and lights; no error line; every capture written; pictures as at the full version. The flight tool prints FAILED for these, because it expects the GPU shadow backend and at this ceiling the shadows run on the CPU, as in the earlier version's flights |
| **Legacy renderer** (640 × 480, Mesa software OpenGL, on a private virtual display) | Far route: Original, Low and Medium at the default (support tier 2.1), Low and Medium at `OpenGLVersion = 1.4`. Burst route: Low at both | All seven ended with return code 0, every capture and no error line. Low replaced 14,050 effects with 377 particles and 2,381 links at both ceilings. Medium logged `[effects] Effects = medium needs the full renderer; the legacy renderer runs low` and ran at level 1 with the same totals. In the burst route's legacy flights no Firestreak ended in the larger explosion (no ring, no thrown bits; 6,015 effects) |
| Is the IR missile's burst the same explosion? | The earlier capture route `fx-all-chase.txt` at Low with the draw trace | It draws the firecloud and the shock ring, and none of the thrown glows or stars or the large cloud in the 987 ms the route records after it |

**What the captures show**, Original beside Low and Medium:

- **MIS-HYP.** From behind, the beam has the original's width and length with a white-yellow heart; it is greener than the original, which has a blue fringe ([why](#colour-key)). From the side it is a string of round green glows on a thin bright line, where the original is the string of glows alone. The hit is the Rockets' flash and fireballs. No change of detail version is visible along the beam.
- **MIS-FIRE.** The launch puff, the engine's own purple tint and the blue flame are as the original's. The violet glows match in size and colour and are joined by a soft violet ribbon. In the larger explosion the thrown bits are dots and stars with short tails, the big cloud boils, and the shock ring is a thin line seen from the craft's height.
- **MIS-STAR.** Eight blue flames spread and each grows a blue bolt of the original's length; from the side each bolt has the thin bright line through its glows. On the far wall the bursts look like the original's: a white ball with blue streaks, then fireballs.
- **The weakest picture is a Starburst bursting on the pad close in front.** Eight flashes, eight domes and their fireballs lie over one another, and at Low and Medium they add up to a solid white ball several hundred pixels across, where the original, whose flat sprites are cut off by the pad, shows a wispy blue-white haze. Summed over the eight captures of the bursts on that route, Low adds about 1.7 times the light the original adds (a low figure, because full white hides the rest), and three to five times as many pixels reach full white. The same holds for any effect close in front, as the first three weapons showed, but eight at once make it plain.
- **The legacy renderer** at Low draws all three missiles' effects in full colour. At Original it draws the original glows very dimly, as it does for the IR missile: the known [legacy glow item (reference)](HISTORICAL-REFERENCES.md#ref-8d754bd6628b).

**Not checked.** No play test, and nothing watched in motion. These missiles were only fired in Mission 1, at its walls and pad, from the player's craft; not at the targets of the missions that issue them and not by other craft. Not the cockpit view. Sizes were compared with the original's packets on the earlier builds of this work ([table](#sizes-missiles)) and by eye on the final ones. Medium was run at an OpenGL 3.0 ceiling on a driver that offers more, not on a driver that stops there; the legacy pictures are from software OpenGL; no real old hardware. What decides a Firestreak's larger explosion was not established. Whether another weapon draws the bolt shapes was not checked.

<a id="validation-levels"></a>
### The Effects levels' checks (13 December 2026, the players installed at 17:56)

Kept as written.

All of this was run on 13 December 2026 from the uncommitted working tree on `beta-3` (last commit `e4cc9ac`). **Nobody has played it yet:** every check below is a build, a test or a scripted flight with captured frames, and build success is not visual acceptance. These players were installed at 17:56 the same day, when the user answered the report of these checks with "install" ([record (reference)](HISTORICAL-REFERENCES.md#ref-70b55974cae9)).

**Builds.** Both players were built in the project's offline build environment, with no error and no warning on either architecture.

| Player | SHA-256 |
| --- | --- |
| x86-64, final (in the kit as `players/fx2-64`) | `13ff99f0bff8d141317875535952b4206ed3bb6ac7ce8be0173e2e24f145b16d` |
| i686, final (`players/fx2-32`) | `c993d78851cfc6fa389ec3a12ae9e8a0d2ad40ff7ee2e6b2989d4d39570d67f9` |
| x86-64, an hour earlier: the same source with gravity the wrong way ([aftermath](#aftermath)) | `c8caf300298e87027592fb9f2e9920fb485dfeb959d7d66c9decb39177a29224` |
| x86-64, the first version, installed at 14:08 (`players/fx-64`) | `aa71814d7147949d772bb006706c1f14c0f40675cba35153da2d10adcb002181` |
| i686, the first version, installed at 14:08 | `27eb81e90e4fa9df7e58268ebdee85ec85ad06dd1c8e8d19683886dbdadb2a25` |

A rebuild of unchanged source reproduced both final players byte for byte.

**Tests.** CTest on the final source, both architectures: 133 of 141 pass. The eight that do not are the same eight as without this work; they need optional packs or a display (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). Four tests cover this work:

- `weapon-fx` ([tests/weapon_fx.c](../tests/weapon_fx.c)), with a stand-in renderer, engine view and guest memory. Beyond the first version's cases ([below](#validation-first)) it now checks:
  - **Levels.** Low draws with the ordinary bloom gains, asks the renderer for nothing and hands it no light; Medium draws a hot layer with the raised gain and switches the renderer's glare and cast light on; a level above 2 is Medium; Original switches both off and draws nothing of any of it, also with an aftermath still alive.
  - **Cast light.** An effect's light stands where the effect does, in a warm colour, and is handed over once per frame after the world; effects in one place share a light; more lights than the renderer takes are cut to its sixteen; a renderer whose pass failed is handed nothing.
  - **Aftermath.** A cannon hit starts ten particles once however often the engine draws the hit, and again when the same place is hit later; an explosion's shapes start one set of thirteen; a rocket's flash fourteen. Sparks fly outward, end, and leave the hot spot; a paused clock holds everything still; a clock that jumps or goes back clears everything; the frontend draws none; a refused draw is skipped.
  - **Gravity.** A hit on a floor, with the transform Mission 1's pad gives it, throws its sparks up, and after a quarter of a second some have fallen past the floor. Built with the sign reversed, this case fails.
  - **Ribbon.** One glow is no trail; four glows one drop apart make three links with a bloom gain below 1; a glow too far away is not joined.
- `native-graphics-settings` ([tests/graphics_settings.c](../tests/graphics_settings.c)): the Effects row and its three values, the preset values, a file without the key, the earlier key and its mapping, an explicit `Effects` beside the earlier key, a value that does not exist, and the legacy renderer: defaults and presets give Low there, Medium cannot be stepped to, and a saved Medium is kept, shown as unavailable and steps down to Low.
- `native-configuration` ([tests/config.c](../tests/config.c)): the startup report lists `Effects` as active and the earlier key as retired, once each.
- `native-shadow-live` ([tests/native_shadow_live.c](../tests/native_shadow_live.c)) links the world-complete step that now also applies the cast light.

**Generated files**, run from `gp1`:

| Check | Result |
| --- | --- |
| `python3 -B scripts/catalog_weapon_fx.py --check` | 891 entries, unchanged |
| The Blender bake with `-- --check` | “weapon_fx_assets.h matches the .blend” |
| `python3 -B scripts/fit_weapon_fx.py --check` | Passes. Largest differences from the original frames: lit area 0.02 and hot area 0.07 of the half-width (limit 0.08), middle 0.10 of full brightness (limit 0.12). The added layers are left out of the fit ([stronger shapes](#stronger)) |
| `python3 -B scripts/preview_weapon_fx.py --details` | Largest difference between neighbouring detail versions 19 of 255, as in the first version |

**Flights.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…`, Mission 1. Each flight is `scripts/bench_shadows.py run … --step-ms 7` with a private home, settings file and saves, silent audio and an offscreen 1920 × 1080 surface, driven by a key route, with every option at its maximum unless a row says otherwise. The wrappers, routes, captures and comparison scripts are in the ignored `gp1/.local/weapon-fx-20261213/`. All flights are of the final players except where a row names another.

The **close route** (`fx-close2-chase.txt`) was written for this version: Mission 1's start, the view from behind, the nose pitched down for 230 ms so that the pad lies a short way in front, then each weapon fired at it with ten captures apiece. The **capture route** is the first version's, firing at the far wall.

| Question | Flights | Result |
| --- | --- | --- |
| Does **Original** still equal the player before? | Capture route, 22 captures: the installed 14:08 player with `WeaponEffects = original` against the final player with `Effects = original`, and the final player against itself | 32 differing pixels in all, largest step 1; draws, triangles, packets and shadow counts identical on all 1,939 compared frames. Two flights of the final player differ by 31 pixels of step 1, so that is the noise between flights. The 14:08 player's Original was compared with the player before all of this work in the same way ([below](#validation-first)) |
| Do Low and Medium look right close up? | Close route: Original, Low, Medium | No error line. Medium replaced 4,012 effects and started 130 particles, 158 ribbon links and 667 lights. In the crops: a cannon hit is a pink-white pop with sparks flying off it where the original shows a white starburst; the rocket's flash has rays and a star flare over an orange fireball; explosions have billows, embers around them and a shock ring; at Medium the pad around a hit or an explosion is lit in the effect's colour. Colours are the original's |
| Is the missile's trail one trail? | Side-view route, Low and Medium | The glows are joined by a red ribbon from the missile back. The ribbon was softened after the first pictures of it, where it read as a solid bar |
| Views | Capture route in the chase view at Low and Medium, and in the cockpit view at Medium | 6,014 effects replaced in the chase view (177 particles, 1,414 ribbon links, 1,155 lights at Medium and none at Low), 6,008 in the cockpit view; no failure |
| Medium at an **OpenGL 3.0 ceiling** | Close route with `OpenGLVersion = 3.0`, with 4× multisampling and with anti-aliasing off | `feature_level=3.0`; `[effects] Cast light 1920x1080 samples=4` and `samples=0`; 667 lights; no error line; the pad is lit as in the unrestricted flight. The flight tool prints FAILED for both, for a reason that has nothing to do with effects: at that ceiling the shadows run on the CPU, and the tool expects the GPU shadows at these settings |
| Medium with **Bloom off** | Close route, an earlier build of this version (before the last tuning of the cannon hit) | The meshes, the aftermath and the cast light draw; there is no glare |
| **Legacy renderer** | Close route in a 640 × 480 window on a private virtual display with Mesa's software OpenGL: Original, Low and Medium at the default (`support_tier=2.1`), Low and Medium at `OpenGLVersion = 1.4` (`support_tier=1.4`) | Every flight ended normally with its 31 captures and no error line. Low replaced 4,015 effects with 130 particles and 165 ribbon links. With Medium the game logged `[effects] Effects = medium needs the full renderer; the legacy renderer runs low` once and the run has the same totals at level 1, with no light; its pictures equal Low's. Pop, sparks, rays, embers and shock ring draw as on the full renderer |
| **i686** player | Close route at Medium | 4,012 effects replaced, 130 particles, 158 links, 667 lights, no error line; the pictures match the x86-64 player's by eye |
| Which way is down? | Close route at Low with `GP_WEAPON_FX_TRACE=2` | Muzzle flash at Y 35,475 to 35,797; hits on the pad at Y 24,465 to 24,575 with the normal +Y. So +Y is up ([aftermath](#aftermath)) |
| What does it cost? | Timing routes, four flights per level | [Performance](#performance) |
| Do the installed players run it? | After the install: the capture route at Medium with each installed player, started from its installed place (`inst2-64`, `inst2-32`) | 6,014 effects replaced on each, 177 particles, 1,414 ribbon links, 1,155 lights, no error line, the same layers by detail as the kit's flight (1,982 near, 8,533 middle, 7,569 far) |

**Limits of these checks.**

- No play test in a real window and no judgement by a person in motion. The look was judged from still captures; how the sparks and embers move was not watched, only where they are in stills and what the unit test says of their direction.
- Medium was run at an OpenGL 3.0 ceiling on a driver that offers 4.6. No driver that stops at 3.0 or 3.1 was used, and no AMD or Intel driver.
- No real old hardware. The legacy pictures come from software OpenGL, which is slow but exact.
- Two flights of the same route do not always start the mission at the same game clock (here up to 3.4 s apart), and moving things then sit in different places. Sparks and embers are also seeded from the game clock. Pixel comparisons were therefore made only for Original, on a still scene; Low and Medium were compared by eye.
- The legacy pictures are taken from the virtual display's framebuffer, not from the game ([first version](#validation-first)), so they are not frame-exact.

<a id="validation-first"></a>
### The first version's checks (13 December 2026, the players installed at 14:08)

Kept as written for the first version, **Weapon Effects: Original or Remastered**. "Remastered" there is the eleven fitted meshes without the stronger layers, aftermath, ribbon, glare or cast light; "the installed player" is the one from before all of this work, `a31b28f0…`; "the final player" is the first version's, `aa71814d…`.

**Builds.** Both players were built in the project's offline build environment.

| Player | SHA-256 |
| --- | --- |
| x86-64, final | `aa71814d7147949d772bb006706c1f14c0f40675cba35153da2d10adcb002181` |
| i686, final | `27eb81e90e4fa9df7e58268ebdee85ec85ad06dd1c8e8d19683886dbdadb2a25` |
| x86-64, earlier the same day (finest detail only, before the leaner shading) | `8a6795475d30d4f57268b6fbd61953bec0a0e5993cdc21a65e868c6c76001276` |
| x86-64, the installed player from before this change | `a31b28f06897f518aa0a0e60656f53247d2080d0f19b21da0aabacc1d4e5ab7d` |

No warning comes from the new or changed files on either architecture.

**Tests.** CTest on both architectures: 133 of 141 pass. The eight that do not are the same eight as without this change; they need optional packs or a display (`optional-resource-overrides`, `native-mouse-menu-integration`, `native-mouse-original-hit-testing`, `verified-oem-callback-integration`, `menu-fonts-pack`, `hud-phosphor-art`, `native-haze-pixels`, `native-graphics-capabilities-original`). Two tests cover this change:

- `weapon-fx` ([tests/weapon_fx.c](../tests/weapon_fx.c)) is new. With a stand-in renderer, engine view and guest memory it checks the generated tables (catalogue sorted and matchable, palettes, every detail version the same effect within the runtime's limits) and the rules: Original draws nothing and holds nothing; Remastered draws additive, depth-tested triangles without depth writes and then holds the original; an unknown shape, a menu frame and a draw after the world are left alone; a renderer failure leaves the original to draw; nested parts stay held; the three uses of the glow shape; size and place on and off the view axis; behind the camera; the near-plane cut; Gamma Correction; detail by size and `GP_WEAPON_FX_DETAIL`; no unused vertices; and switching back to Original.
- `native-graphics-settings` ([tests/graphics_settings.c](../tests/graphics_settings.c)) now also checks the preset values, the rule for a file without the key, that an explicit value wins, that stepping the row makes the preset Custom, and that the row is never disabled.

**Generated files.** `python3 -B scripts/catalog_weapon_fx.py --check` (891 entries), the Blender bake with `-- --check` (“weapon_fx_assets.h matches the .blend”) and `python3 -B scripts/fit_weapon_fx.py --check` all pass.

**Flights.** Disc: English PC OEM v1.19.2 prepared image `26102bf8…`, Mission 1. Each flight is `scripts/bench_shadows.py run … --step-ms 7` with a private home, settings file and saves, silent audio and an offscreen 1920 × 1080 surface, driven by a key route; the wrapper, routes, captures and comparison scripts are in the ignored `gp1/.local/weapon-fx-20261213/`. The settings are those of the [performance](#performance) section unless a row says otherwise. Captures are compared outside the frame-rate counter.

| Question | Flights | Result |
| --- | --- | --- |
| Does **Original** equal the player before the change? | Capture route in the chase view (22 captures of all three weapons), installed player against the final player with `WeaponEffects = original` | 34 differing pixels, largest step 1. Draws, triangles, packets and shadow counts identical on all 1,943 compared frames. With the earlier build on the side-view route: 62 pixels of step 1 in 24 captures, 101 frames identical |
| Is the muzzle flash kept either way? | Side-view route, one capture per frame around a shot | The capture on the flash frame shows the original flash in the installed player and with Original, and the 3D flash with Remastered; the frames before and after show none |
| Do the meshes look right? | Chase, side, cockpit and missile side-view routes, earlier build | Crops reviewed against the installed player's: tracers, flash, impacts, launch puff, rocket flash, fireballs, missile flame, trail, firecloud and shock ring match the original's size, place and colour, with smooth shapes where the original shows texels. Fireball centres measure (255, 255, 154) and (255, 255, 105) where the original's are (255, 244, 218) and (255, 255, 200): slightly yellower |
| Does flying through a glow work? | Cockpit-view route, final player | 6,008 effects replaced, no failure. The missile's launch glow washes over the view and is cut at the near plane without stray triangles |
| Do the installed players run it? | Chase route with each installed player, started from its installed place (`inst-64`, `inst-32`) | 6,014 effects replaced on each, no failure, the same layers by detail as the kit's flight |
| Is the leaner shading the same picture? | Capture route, earlier build against the final player with `GP_WEAPON_FX_DETAIL=0` | 414 differing pixels in 22 captures, largest step 2 |
| What does detail by size change? | Final player, `GP_WEAPON_FX_DETAIL=0` against detail by size, capture route and side-view route | Chase: 106,083 of 45.6 million pixels differ, largest step 19; in the most affected capture 20,726 differ, 2,921 by more than 4 steps and 19 by more than 8. Side view: 8,908 pixels, largest step 16. Zoomed crops side by side show no visible difference. 1,231 layers were drawn near, 5,223 middle and 6,377 far |
| Lower Animated Textures tier | `AnimatedTextures = low` | 6,014 effects replaced, no failure. That tier draws no flash or shock-ring shapes and more explosion shapes; all were replaced |
| Gamma Correction | `GammaCorrection = +4` | No failure; the palettes follow the level |
| Original preset values (no bloom, no anti-aliasing, nearest filtering) | Original against Remastered, earlier build | The glows match closely without bloom as well |
| i686 player | Capture route | 6,014 effects replaced, no failure; the pictures match the x86-64 player's by eye (the two flights' clocks differ, see below) |
| Legacy renderer, OpenGL 1.4 ceiling | Final player in a 640 × 480 window on a private X display with Mesa's software OpenGL (`feature_level=1.4`) | 6,008 effects replaced, no failure. Tracer, explosions and glows draw additive, depth-tested and smooth. With the earlier build the measurement trace showed the original's packets held back and the same screen box for both (281,187 to 324,231 against 281.0,186.6 to 324.3,231.1) |
| Legacy renderer on the NVIDIA driver | Earlier build, offscreen | 6,008 effects replaced without error. No pictures: the capture step cannot read a legacy frame offscreen |

**Limits of these checks.**

- No play test in a real window and no judgement by a person in motion; the look was judged from still captures.
- No real old hardware. The legacy pictures come from software OpenGL, which is slow but exact.
- Two flights of the same route do not always start the mission at the same game clock (the loading phase differs by up to a few hundred milliseconds of game time), and moving things then sit in different places. Pixel comparisons were made only between flights whose clocks coincide or on still scenes; where they did not coincide (the i686 flight, and the side-view route across the two builds) the comparison is by eye.
- The capture step of the flight tool cannot read frames from the legacy renderer offscreen (`gp_render_read_rgb` fails with OpenGL error 0x502). The legacy pictures were taken from the virtual display's framebuffer instead, which is not frame-exact. The tool now logs the reason when a capture fails ([bench_input.c](../src/bench_input.c)).

<a id="limits"></a>
## Limits and next work

- **Surface marks (16 December 2026): open points.** (1) Cannon and laser hits are drawn 140 to 400 units in front of the surface their mark lies on; the sequel moves its hits onto the surface, this game does not yet, because the surface is known a frame late ([why](#marks-precision)); it changes finished pictures and waits for the user's decision. *(Done later on 16 December 2026 at the user's word: the hits wait two frames and stand on the surface, [on the surface](#marks-surface). What remains: the two-frame wait, longer in milliseconds at low frame rates; hits on craft wait two frames too, then stand where the original put them; a flying craft was still never struck in a check.)* (2) Where a scorch crosses faces of different texture grids, especially beyond the fourth group, a seam can show at the face edge (seen on the BMB-1000 and bomblet sheets, on both renderers). *(Later on 16 December 2026 a scorch takes eight groups, which removed the BMB-1000's straight cuts; seams between grids remain and are inherent to whole-texel marks, [why](#marks-groups).)* (3) Only blasts and bursts the remastered effects recognise leave a mark: in the BMB-500 route two of the four bombs were recognised and one of those found no surface; a stream of bomblets left one or two scorches. (4) Frame time, the OpenGL 3.0 ceiling and real drivers were not measured. (5) Hits on moving craft were refused as designed, but no route struck a flying craft to show it.
- **Nine weapons so far, and the LASER built** (16 December 2026: BOMBLETS, BMB-1000 and BMB-500 joined the six; FOAM has no effect to give, see [FOAM](#foam). Later that day the [LASER](#laser) was built and checked as a tenth, and installed at 13:36 *(until then this read "it is not installed and not committed, so the installed players still draw it as the probe found")*. *Until that day this item read "Six weapons so far" and listed BOMBLETS to BMB-500 among the remaining rows; until 13 December 2026 it read "Mission 1's weapons only".*) The first six are the Cannon, MIS-IR, MIS-HYP, MIS-FIRE, MIS-STAR and the Rockets. The editor's remaining rows (BEACON, PLASMA, EPP, WINGMEN, DROPBOMB, SUPPLIES), smoke trails, the engine glows of craft and scenery animations still draw as the original draws them. Where those are used the two styles will be seen together until their effects are added to the catalogue and given meshes. The setting is named Effects because it is meant to grow to all of them.
- **The three later missiles were only ever fired in Mission 1**, armed with the weapons editor, at its walls and its pad. They were not seen in the missions that issue them, against the targets they are meant for, or fired by other craft.
- **The hypervelocity bolt has no blue fringe.** Original shows one, from the glow texture's blue colour key being filtered into its rim; the mesh uses the texture's own green ([why](#colour-key)). Side by side the Original bolt is mintier with a blue edge and the Remastered one greener with a white-yellow heart. The same holds, less visibly, for the blue bolt and the violet glows.
- **Close in front, a Starburst's eight bursts add up to a white ball.** Each burst is a flash, a dome and fireballs; eight of them a short way ahead overlap into a solid white ball several hundred pixels across at Low and Medium, where the original's flat sprites, cut off by the ground, show a wispier blue-white haze ([validation](#validation-missiles), [video](#video-missiles)). At a distance the bursts match the original closely. Dimming the flash where several lie together would be the cure; it waits for a play test. *(15 December 2026: done, for the flash and the dome, see [bursts close in front](#crowd). What is left of the difference is in the items below.)*
- **A bolt passing right by the camera shows its filament.** When a Starburst submunition flies past the outside camera, the original floods the view with blue haze for two or three frames; Low and Medium show the same haze with a sharp white line across it. It is in the original's colours and the engine's place and time, and it is the single picture that differs most from the original ([video](#video-missiles)). *(15 December 2026: repaired; close to the camera the filament is now a broad faint band and the bolt's other added layers fade, see [the filament](#filament). What is left is in the items below.)*
- **The bolt shapes may be used by another weapon.** `GpNewLaserGreen` and `GpNewLaserBlue` are named after a laser. If the LASER weapon, or a craft's weapon, draws them, it is drawn as the bolt mesh too, by the same two rules (standing alone: shrinking; as a part: on the game clock). Not checked.
- **The Firestreak's larger explosion is understood only as far as it was seen**: in one route, and not in the others ([measurements](#sizes-missiles)). If the thrown glows and stars belong to the explosion of whatever is hit, other weapons will throw them too, and they get the same motes and tails. That would be right, but it was not looked at.
- **The Rockets' own engine glow is still the original sprite**: `GpGlowmhy`, pink, under `GpMisHypr`. Found with trace level 4 while cataloguing the hypervelocity missile, which uses the same model; the Rockets' work of the first version did not include it. It is the next shape to add. *(15 December 2026: added; a rocket's glow is now the missile flame in pink, see the [catalogue](#catalogue).)*
- **The bolt changes detail late.** Its discs and sheath are judged by the bolt's length, not a disc's radius, so a bolt whose discs are 30 pixels across is still drawn from the finest version. This costs time, not looks ([performance](#performance-missiles)). A per-layer size for the detail choice would fix it.
- **The coarser bolt and mote differ more from the finer ones than the earlier meshes do** in the `--details` measure (means up to 3.7 of 255 where the earlier ones stay under 2.7; [the figures](#bolt-detail)). At those sizes the bolt's discs are under four pixels across. No change of version was visible in the flights' captures; nobody has looked for it in motion.
- **A thrown bit has no tail on its first frame**, and the tail follows the engine's motion one frame behind.
- **No High level yet.** The user plans one; nothing is reserved for it in the code beyond the level number.
- **Two things around a launch are the original's at every level:** the purple or red tint the engine puts on nearby walls, and the large translucent discs around a missile leaving the rail. The discs have hard, blocky edges next to the new meshes. They are a shape the catalogue does not hold yet. *(15 December 2026: the discs are the engine's lens flare and are now drawn smooth at Low and Medium, see [lens flare](#flare). The tint is still the engine's at every level.)*
- **Missiles in flight (15 December 2026):**
  - **A Starburst's flash is known by its company**, not by itself: a blue bolt drawn within 24,000 units a frame before, or a burst dome standing with it. A rocket's or another missile's flash that happens to burst where a Starburst's submunitions are flying is dimmed with them; a Starburst's flash whose submunition the engine did not draw on the frame before, and whose dome is not in view, stays whole. Neither was seen in the flights.
  - **Close in front, a Starburst's bursts are still brighter than the original's**, by design of the 0.35, and they are rounder: the meshes stand whole where the original's sprites are cut off by the ground ([figures](#validation-flight)). The fireballs' billows are not dimmed at all.
  - **A bolt passing right by the camera is still somewhat whiter than the original's** on the frames of the pass: in the 4K frames of the [video](#video-flight), 1.4 to 1.7 times the original's full-white area on those three frames, where the first build of this work gave nearly four times on one of them. The light added on those frames is within 4 % of the original's.
  - **The hypervelocity wake seen from behind adds less light than the original's**: 0.90 of it over the three captures of its flight (0.83 in the installed version; [figures](#validation-flight)). The original's sprites all face the camera and add up along the line of sight; the mesh bolt is seen end-on there, and its aura, which is lit by its side, adds nothing. From the side the same wake adds 1.28 times the original's light. A layer at the bolt's tail that faces the viewer would close the gap; it was left for after a play test, because it would also change the bolt seen from every other side.
  - **The lens flare is the dearest part of this work for what it shows**: after its [rewrite](#flare-cost), still about 0.2 ms of each frame on the development desktop while a missile with a flare in view flies away, because the engine draws several discs every frame and a disc is 208 to 832 triangles. Fewer sides or rings would change the picture. On a slow processor it will weigh more; that was not measured ([performance](#performance-flight)).
  - **A group's share comes a frame late.** On the frame a group of bursts appears, the members drawn first are brighter than those drawn after them; from the next frame all have the same share.
  - **The trail holds 448 points for all missiles together.** A point lasts 2.6 s and a missile leaves one every 70 ms or 6,000 units, so one missile holds about 40 and a Starburst's eight submunitions about 300. With more in the air than that, the oldest lengths go early. Not reached in the flights.
  - **Trail, shed sparks and travelling light ignore walls**, like the aftermath and the cast light. The thread stays where the missile flew whatever stands there, and the light reaches a surface behind a building if it is within reach.
  - **At most 16 lights a frame** are used, the brightest and largest on screen. A Starburst volley carries eight travelling lights; with hits and explosions lit at the same time some of them are left out for those frames.
  - **A rocket shows little of this on Mission 1's routes**: it flies for well under a second, so its light has barely risen when it hits, and its thread is short.
  - **The bolt's aura differs more between its detail versions than any other layer** in the `--details` measure: largest difference 40 of 255 from the near to the middle version, mean 0.5, on 1 % of lit pixels ([the figures](#bolt-detail)). No change of version was seen in the captures; nobody has looked for it in motion.
  - **The lens flare is redrawn from rings**, each in the mean colour of the image around that radius. The four images are round, so nothing visible is lost, but any detail that is not round would be. Images that do not match the fingerprints (a changed data file) keep the engine's sprites.
  - **Only fired in Mission 1**, from the player's craft, in the outside views: not in the cockpit, not by other craft, not in the missions that issue these missiles.
- **What falls (16 December 2026):**
  - **Only dropped in Mission 1**, armed with the weapons editor, from the player's craft, on its streets and its landing pad, in the outside views and the nose view. Not in the missions that issue these weapons, not on a target, not from the cockpit, not by another craft.
  - **A 1000 kg bomb's blast adds almost nothing to the original's light, and cannot.** For nine captures the engine's own white flash covers the whole view at every level, and the blast phase comes out at 1.01 to 1.05 times the original. What this work adds is before it (the fall) and after it (the fires, embers and scorch), which the figures show ([targets and results](#bomb-targets)).
  - **Bomblets dropped from 20 m burst under the camera in the view from behind**, half hidden by the craft and cut by the screen's lower edge. That view is a close one: the dome keeps to the original's light there and the amber glow is taken back, so the burst measures 1.08 to 1.16 times the original, under the band meant for a burst at a distance. From the side the same bursts are in it.
  - **On the landing pad and on flat roofs a bomblet's burst is far brighter than the original's**, because the original's haze is [hidden there](#bomblet-pad) and the dome is not: 3.7 to 3.8 times the light on the pad route.
  - **Where a blast's fires stand follows the engine's fireballs**, which run differently on every drop. Two drops of the same bomb on the same spot leave different stars, and one whose fire happened to run towards the camera reads larger and brighter than another. The aftermath figures of single flights differ accordingly.
  - **A bomb is known by its glow's scale**, a bomblet's burst by a bomblet having just fallen within 5,200 units, a blast by how fast its haze has shrunk 40 ms after it appeared, and a blast's fireballs and rings by standing within 17,000 units of that haze. Anything else that met one of these descriptions would be drawn the same way; a blast whose haze is first drawn more than 0.4 s late (the camera turned to it afterwards) is not recognised, and its fireballs then each start their own explosion as before this work. Neither was seen.
  - **A missile's shock ring that is large on the screen still has its hard bright edge**, a camera passing through any glow's shell other than a bomb's can still show a flat triangle for a frame, and the glow a missile's hit leaves is still a disc facing the viewer, which a surface seen from steeply above cuts in a straight line. The rules that cure these apply to the bombs only, so that the six finished weapons stay as they are; widening them is a change to those weapons and waits for a play test.
  - **The six earlier weapons are not the same to the pixel as in the installed players.** The particle pool grew from 384 to 512, which changes the order in which overlapping glows are added and with it their rounding: one 8-bit step in up to about 570 pixels of a capture, in the seconds after one missile's hit on the three-missile route, with a handful of pixels at two steps and one at three ([how it was found](#validation-bombs)). Nothing else differs beyond what two flights of one build differ by.
  - **The particle pool holds 512 for everything in the air.** A 1000 kg bomb starts about 150 from its release to its last fire; a stream of sixteen bomblets starts 27 a burst where the bursts fall apart, and one glow. When the pool is full a new spark is simply not started. Whether a long stream reaches that was not measured.
  - **Thread, sparks, fires and the scorch's light ignore walls**, like every other part of the aftermath.
  - **FOAM still ends the game when it is armed with the weapons editor and fired.** That is the original's fault and no guard was added ([FOAM](#foam)).
- **LASER (16 December 2026; installed at 13:36, not play-tested):**
  - **Two light figures are under their targets, accepted by the designer and not yet judged by the user:** the flight from behind measures 1.31 at Low and 1.34 at Medium against 1.5 to 2.0, and the hits at a distance 1.02 and 1.08 against 1.2 to 1.4 ([why](#laser-targets)). Whether that is enough is the user's to say after seeing it.
  - **One figure has two states with the same code:** from ahead, passing the camera at Medium, 1.64 or 1.85 from flight to flight (i686 1.79 at Low and 1.91 at Medium). Both are under the 2.2 limit. Why the engine gives two states was not looked into.
  - **One pixel of one capture of the nine finished weapons is three steps from the installed player** (`mis-all-far` at Medium), where three controls reach two. Not investigated further ([validation](#validation-laser)).
  - **A laser hitting a moving craft was never seen.** A scar stays where its first hit landed. The design holds a conditional rule for a haze that moves with its target; no flight showed one, so the rule is untested and not in the source.
  - **Only fired in Mission 1**, from the player's craft, on the pad and at walls ahead of it, from behind, from the external camera and from the nose camera. Not by another craft, not at the ground, at a grazing angle or seen from above, not flown to full range, not in the cockpit, not in the missions that issue it.
  - **With a wall right in front the stream is a fuller, more even red than the original's** (1.26 times the light, within the close limits, no hard edge).
  - **The thrown star bits are the Firestreak's**: about 9,500 units from the camera they are 60 to 100 pixels across, flatter and fatter than the original's thin sparkles, below the size where their close rule starts.
  - **From ahead, a bolt that has passed the camera leaves its afterimage as a hairline** across part of the picture for up to 50 ms.
  - **The scar's last 0.4 s is too dim to see**; it reads as gone about 3 s after the last hit.
  - **Sparks, drips and cast light ignore walls**, like every other part of the aftermath.
<a id="remaining-rows"></a>
- **The remaining rows, probed on 16 December 2026.** One flight for each of the seven rows below BMB-500, on the installed x86-64 player `db89f990…` in Mission 1 at Original, 1280 × 720, with the level-4 trace: the row armed with the weapons editor, selected with Weapon_Select_Up, Fire held for 0.6 s (PLASMA 2.5 s and 4 s), seen from behind; LASER, EPP, BEACON and PLASMA again at Medium. No flight faulted. What each draws:

  | Row | What the original shows | What the catalogue already takes | At Low and Medium today |
  | --- | --- | --- | --- |
  | BEACON | Green rings that grow around the nose (one 211-byte shape at scales 32 to 173), then a green star that flies ahead. The editor holds at most 3. | Nothing | The original's sprites |
  | PLASMA | Charges while Fire is held (the HUD bar is orange after 0.3 s and full after 1 s) and fires on release: a broad magenta lance with pink rings along its path (a 683-byte shape at scales 64 to 112) | `FLASH`, 42 draws | The original's sprites; the pictures match Original |
  | LASER | A stream of red bolts with a heat bar on the HUD; a red glow where they hit | `PARTICLE` (2,064 draws in the flight) and `SPIKE` (258) | Drawn by the rules written for thrown bits and the cannon's impact. Nobody designed that; it reads as a red streak and a red hit glow. *Later on 16 December 2026: designed, built and checked, not installed ([LASER](#laser)); the bolt and haze are the new kind `LASER`, and a spike or bit is the laser's only beside its haze. This row describes the players installed before 13:36 that day.* |
  | EPP | A magenta burst at the nose, then a violet bolt that flies ahead and ends as two small blue points on the wall | `BURST_HAZE` (100) and `FLASH` (43) | Its launch burst is drawn with the Starburst's dome by the same accident |
  | WINGMEN | Weapon_Select_Up passes over the row; the flight fired a rocket instead | – | Not a weapon. Nothing to draw |
  | DROPBOMB | "-BOMB ATTACHED-" and `8 DROPBOMB` on the HUD; Fire releases it, the engine's white flash fills the view well under a second later, and a later capture shows a large fireball from another camera position. The cannon is selected afterwards | `FIREBALL` (5,788), with the cannon's own shapes from the rest of the held Fire | The fireballs' rules of the earlier weapons, each fireball its own explosion; not looked at |
  | SUPPLIES | After Fire the HUD is on the cannon and the cannon fires; nothing else in seven captures. Five shapes the catalogue does not hold were first drawn after Fire | – | Not looked at further |

  Routes `routes/probe-*.txt` (written by `mkbomb.py` with 9 to 15 rows below MIS-IR), flights `probe-*`, `probem-*` (Medium) and `idle-probe-dropbomb`, sheets `sheets/probe-a.png` to `probe-e.png`, all in the kit. **Order by what a player would see of it:** LASER (a main gun of later missions: Mission 21 carries 99), PLASMA (the showiest original effect and all sprites today), EPP, DROPBOMB, BEACON. Only Mission 1, only the view from behind, only single captures: sizes, times and colours are not measured yet.
- **Sparks, embers and cast light ignore walls.** A spark thrown at a wall disappears into it; a light reaches a surface behind a building if it is within its reach ([aftermath](#aftermath), [cast light](#cast-light)).
- **The ribbon joins neighbours by distance.** Glows of two missiles that fly closer together than their glows are spaced (about 9,375 units) can be joined across the two trails. Not seen in the flights, which fire one missile or two well apart; not tested further. *Since 13 December 2026 this can only happen between missiles of one kind: each kind's trail is its own line ([ribbon](#ribbon)).*
- **No muzzle flash from the cockpit**, as in the original: the craft model is not drawn there ([muzzle flash](#muzzle-flash)).
- **Spheres stretch towards the screen edge** by at most 1 / cos of the angle from the view axis, where the original sprites stay square ([shading](#shading)).
- **The cannon tracer is wider and much brighter than the original.** Measured in the [first comparison video](#video-first)'s 4K frames on 13 December 2026, the first version's tracer added 1.55 to 1.62 times the original's light in the side view and 1.28 times from behind, most visibly in the red tail. The tracer's size was matched by its screen box ([measurements](#sizes)), not by its light. Its mesh was left as it is when the effects were made stronger; with Medium's glare on its core it now adds 2.2 to 2.3 times the original's light ([second video](#video)). It is the effect furthest from the original's look and the first candidate for tuning after a play test.
- **The firecloud's first frames are brighter in the middle** than the original's ([fit](#fit)), and fireball centres are slightly yellower.
- **Explosions carry most of the cost** ([performance](#performance)). Their billows have one detail version. A far version in which each billow is a small fan turned to the viewer, as the orbs are, would cut distant explosions to about a quarter; it needs per-billow centres in the baked data and in `emit()`.
- **Seen on the way, not part of this change and not investigated:** on the legacy renderer the original glow sprite `GpGlowmaa` draws much dimmer than on the full renderer (Original-setting captures at an OpenGL 1.4 ceiling under software OpenGL). The new glows there have the full renderer's brightness. Since 13 December 2026 this is a [roadmap item (reference)](HISTORICAL-REFERENCES.md#ref-8d754bd6628b).
- **Next, by gain** *(16 December 2026: BOMBLETS, BMB-1000 and BMB-500 are done; the next row is BEACON, then PLASMA, LASER, EPP, WINGMEN, DROPBOMB and SUPPLIES. A guard against firing FOAM would be small. Later that day the rows were [probed](#remaining-rows) and put in order of gain: LASER, PLASMA, EPP, DROPBOMB, BEACON; WINGMEN is not a weapon. Later still the [LASER](#laser) was built and checked; next are the user's verdict on it and its install, then PLASMA, EPP, DROPBOMB and BEACON, each designed before it is built. *At about 14:00 the same day, after the LASER's install, the user stopped the work: nothing further is queued, and the rows start again only when the user decides ([handoff (reference)](HISTORICAL-REFERENCES.md#ref-9b522e6515bf)).*)*: a play test by the user of Low and Medium in motion; tuning from that; the remaining weapons in the editor's order, BOMBLETS next (find the shapes with `GP_WEAPON_FX_TRACE=4`, add them to the catalogue, measure them with level 3, author the meshes), the Rockets' engine glow and the launch discs *(both done on 15 December 2026)*; a High level; the far billows; smoke. *(Before the missiles' work this read: the remaining weapons mission by mission, catalogued with level 2.)*

<a id="history"></a>
## History

- **5 November 2026.** A first replacement of the weapon effects was built and withdrawn the same day at the user's request; the [rollback record](WEAPON-EFFECTS-REVERT-20261105.md) and the [source study of the original effects](EFFECTS-STUDY-20261105.md) from that day remain as they were written. That attempt added replacement emitters with their own renderer and engine hooks, a shortcut key and settings. The present work shares nothing with it: it replaces the picture of each original shape at the moment the engine draws it and leaves the engine's own effect logic alone.
- **13 December 2026, first version.** **Weapon Effects: Original or Remastered** (`[Graphics] WeaponEffects`): eleven meshes fitted to the original's size, colour and brightness, on every renderer. Installed in both players at 14:08. A [comparison video](#video-first) was made from it.
- **13 December 2026, this version.** The user found the first version "a subtle enhancement" and asked how it could be more impressive without losing the original look. Five measures were proposed in order of gain (stronger shapes, glare, light on the surroundings, aftermath, missile ribbon) and all five were asked for, with the setting renamed **Effects** and given the levels Original, Low and Medium. Low holds everything the legacy renderer can draw; Medium holds the rest. Built for both architectures and checked with tests and scripted flights the same day, with a [second comparison video](#video) and new [frame-time figures](#performance); not installed and not committed when this was written. Installed in both players at 17:56 the same day at the user's request.
- **13 December 2026, MIS-HYP, MIS-FIRE and MIS-STAR.** The user asked for the effects of the next three weapons in the weapons editor's order, in the pattern of the first three, each finished and checked before the next. Added: four catalogue kinds and two glow variants (1,299 entries), the `bolt` and `mote` meshes and six palettes, each missile's flame in its own colour, tails behind thrown bits, a ribbon per kind of trail, the burst dome, trace level 4, and the `outside` layer flag. No new setting and no change to the levels. One effect of the earlier work changed: the [shock ring seen edge-on](#shock-edge). Built for both architectures and checked with tests and scripted flights, with [frame-time figures](#performance-missiles) and a [third comparison video](#video-missiles); not installed and not committed when this was written. Installed in both players at 09:08 on 14 December 2026 at the user's request ([record (reference)](HISTORICAL-REFERENCES.md#ref-5b0d5d71788b)).
- **15 December 2026, missiles in flight.** With the three later missiles installed, the user found them good "but outside of the explosions its a subtle enhancement" and asked how they could be more impressive without losing the original look. The answer proposed five measures for the stretch between launch and hit (a light that travels with the missile, a trail that lingers, the launch, stronger shapes in flight, wider glare) and two repairs (the bolt's filament close to the camera, a Starburst's bursts close in front). The user asked for all of them and for the same video again. Added: the Rockets' engine glow (1,350 catalogue entries), the palette `glow_pink`, halo, corona, aura and head layers, the [flight](#flight) record of each missile with its trail, shed sparks, back-blast, flicker, split flash and travelling light, the [lens flare](#flare) redrawn through a new renderer hook, and the [crowd](#crowd) rule. No new setting and no change to the levels; Original is unchanged. It took three complete builds: the stills of the first build's video showed a white flare where a bolt passes the camera, which the second repaired; the second build's frame-time comparison with the installed player showed what the redrawn lens flare cost, and the third builds its discs more cheaply with the same triangles. Built for both architectures and checked with tests and scripted flights, with [frame-time figures](#performance-flight) and a [fourth comparison video](#video-flight); not installed and not committed when this was written. *(Installed at 18:42 on 15 December 2026 at the user's request, and committed that day.)*
- **16 December 2026, what falls: BOMBLETS, BMB-1000 and BMB-500; FOAM.** The user asked for the next four rows of the weapons editor in the pattern of the six, each finished before the next, and for the effects to be striking at the first attempt, with targets for the light of each phase of an effect and the instruction to repair what looks wrong close to the camera instead of listing it. FOAM was looked at first for what the game means it to be, and turned out to be a name without a weapon ([FOAM](#foam)). Added for the other three: the catalogue kind `BOMBLET` (1,401 entries), the record of something that falls with its thread, sparks and light, a bomblet's fuse and burst, a bomb's beating round light, a bomb's blast with debris, embers, scorch and the fires left along the lines its fire ran, and eight rules for the view from close by ([what falls](#bombs)). No new mesh, palette, setting, key or menu row; Original is unchanged. It took six builds for both architectures: the stills of the first showed a falling bomb's sparks as flat kites under the nose camera; the second held them to a fine line, and its figures showed bomblet bursts that added too little at a distance; the third added the fire's glow on the street and passed a complete round of checks, and its stills then showed a blast's shock rings as hard white bands from the nose camera; the fourth draws those rings soft and passed the round again, and its stills at full size showed the blast's glow cut by the street in a straight line; the fifth lays that glow on the street and passed the round a third time, and its stills, enlarged and brightened, still showed a fainter straight edge, from the glow a blast's first fireball starts before the blast is known; the sixth hands that glow to the blast, and every check was run once more on it ([builds](#validation-bombs)). Built for both architectures and checked with tests and scripted flights, with [light figures by phase](#bomb-targets), [frame-time figures](#performance-bombs) and a [fifth comparison video](#video-bombs); not installed and not committed when this was written. *(Installed at 09:22 on 16 December 2026 at the user's request, and committed that day.)*
- **16 December 2026, the LASER.** After the bombs were installed the user asked what of the remaining rows could still be remastered, and set a rule for the two models: designs are made on one model only, and the other does only the implementation, checks, video and documents of a design whose every decision is written down ([handoff (reference)](HISTORICAL-REFERENCES.md#ref-7322db77ba7d)). The seven rows below BMB-500 were [probed](#remaining-rows) and put in order of gain, LASER first. The LASER was designed with a tuning player whose values were read from the environment, over three tuning rounds; a ripple along the surface was tried and dropped because its rings were hard thin circles at every distance; two light targets were left under their bands and accepted, with reasons. Added: the catalogue kind `LASER` (1,503 entries), the palette `PALETTE_LASER` from the haze texture's own colours, the bolt's red-gold layers, head glow, afterimage and gun flare, and the hit's haze, spike, pop, sparks, scar, embers and drips, with Medium's light on bolt, hit and scar ([LASER](#laser)). No mesh, setting, key or menu row; Original is unchanged. The final build was made from the design's source and checked with tests and scripted flights on both architectures and every renderer tier ([validation](#validation-laser)), with [light figures by phase](#laser-targets), [frame-time figures](#performance-laser) and a [sixth comparison video](#video-laser). **Not installed and not committed** when this was written; nobody has played it. *(Installed at 13:36 on 16 December 2026 at the user's request, and committed that day.)*
- **16 December 2026, surface marks.** The user asked for the sequel's new effects to be ported so the games match. Bullet holes, laser burns and scorches were ported from Weapons of Justice with the rules shared in the top-level `shared/` folder, found on the faces the engine draws ([surface marks](#marks)). Built and checked in a private kit; not installed.
- **Later on 16 December 2026, hits on the surface and eight scorch groups.** Hits were made to stand on the surface as in the sequel, where the user had said "make it work as well as possible. do on the surface", to match the games. Cannon and laser world hits now wait the two frames their surface takes to find, then stand where their mark lies; a scorch may take eight texel grids ([on the surface](#marks-surface), [eight groups](#marks-groups)). Installed on both players at 00:24 on 17 December 2026 ([record (reference)](HISTORICAL-REFERENCES.md#ref-aad8269b182b)).
