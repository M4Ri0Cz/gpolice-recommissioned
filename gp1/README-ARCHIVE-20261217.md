# G-Police: Recommissioned · earlier update notes, 8 to 18 December 2026

These notes were moved word for word from the top of the [player guide](README.md) on 18 December 2026, newest first as before, as the maintainers' source tidy did with their own guide's notes. Each describes the game and this repository on its own date; the [player guide](README.md), the [build guide](BUILDING.md) and the [documentation index](docs/README.md) describe the game now.

**Missile scorches, a recording sign, and recordings that survive a pause · 17–18 December 2026.** No new setting or key.
- **Missile scorches:** with **Effects** at **Low** or **Medium**, a missile or rocket that strikes a wall, a street or the landing pad leaves a scorch: the Rockets, the IR missile, the Firestreak, the hypervelocity missile and each of a Starburst's submunitions. It is smaller than a bomb's, a dark heart with blast rays about as wide as the first fireball, and the blast's glow lies just above it and cools into it. It stays two minutes, and up to eight are kept, apart from the bombs' scorches. A missile that hits a craft or a car leaves none. Bombs and missiles that burst on the landing pad now mark it, and the IR missile's blast is drawn as a missile's; until now, at Low and Medium, it was taken for a BMB-500's. **Original** is unchanged. A flat roof should be marked too; no flight has tried one. [More](docs/WEAPON-EFFECTS.md#missile-scorch)
- **A sign when recording starts and stops:** press your **Record demo** key in flight and a small `RECORDING` sign with a red mark shows at the top left for two and a half seconds. Press it again and `SAVED RECORDING - 5.0 SECONDS` shows the clip's length. If a recording cannot start, or stops by itself, the sign says why. It also shows with the HUD hidden and on the pause screen, and never during playback. **Record demo** is assigned in **Control Setup**, under the debug controls. [More](docs/DEMO-TOOLS.md#recording-sign)
- **Recordings made after a pause play:** pause the mission as often as you like, before or during a recording, and the clip plays to its end. Until now it could stop with "visibility input does not match simulation". A recording with a sideways slide (Q and E) could go wrong in the same way, even without a pause; that is repaired too. Earlier recordings still play. One that already stopped because of a pause or a slide will still stop: what it lacks was never saved. Recordings made from now on do not open in an older build. [More](docs/DEMO-TOOLS.md#pauses-in-a-recording)
- **Limits:** checked with tests and scripted flights in Mission 1 on both builds; **not yet play-tested**. The scorches have not been timed, and no recording was flown in another mission or with a gamepad.

[Record](docs/DEVELOPMENT.md#beta-3-20261218)

**Remastered effects for more weapons, and surface marks · 15–17 December 2026.** The same **Options → Graphics Setup → Effects** row (**Original**, **Low**, **Medium**) now covers more. No new setting or key; Original is still the game's own effects, exactly as before. When, where, how large and how long each effect appears is still the original game's.
- **Missiles in flight:** every missile leaves a thin thread in its own colour that lingers for about two and a half seconds, sheds sparks, has a wide soft halo around a flickering flame, and the hypervelocity and Starburst bolts carry an aura with a pulse. The Rockets' engine glow is a pink flame, and the lens flare discs of a launch are drawn smooth. At Medium the missile lights the walls and ground it passes once the game's own launch tint is over. A Starburst bursting close in front is no longer a solid white ball. [More](docs/WEAPON-EFFECTS.md#flight)
- **BOMBLETS, BMB-500 and BMB-1000:** a bomblet falls with a burning fuse and bursts into a blue-grey dome with sparks, embers, a ripple and small flames; a bomb is a light in its own colour that beats faster as it falls, and its blast throws debris and leaves a glowing scorch and a star of small fires. In the nose view they are held back to the original's brightness. [More](docs/WEAPON-EFFECTS.md#bombs)
- **FOAM:** it is in the [weapons editor](docs/DEBUG-TOOLS.md)'s list, but the game has no projectile for it and no mission issues it. **Do not fire FOAM after arming it with the weapons editor: the game stops.** That is the original game's fault and is unchanged. [What was found](docs/WEAPON-EFFECTS.md#foam)
- **The LASER:** a red-gold bolt with a hot head, a short afterimage and a flare at the gun; its hit is a soft red dome, a gold spike with a red pop, fourteen sparks and a scar that heats while the stream stays on one place and cools for about three seconds after the game's own haze has gone. [More](docs/WEAPON-EFFECTS.md#laser)
- **Bullet holes, laser burns and bomb scorches:** at Low and Medium the cannon leaves holes in walls and streets, the LASER a burn that grows while the stream stays on it, and the bombs a scorch. A fresh mark glows red-gold and cools to soot, stays for 45 seconds after the last hit, then dissolves texel by texel. Cannon and laser hits now stand on the surface where their mark lies, so a hit's glow cools into its mark; a hit waits two frames for its surface (about 33 ms at 60 frames a second). Rockets and missiles leave no marks, and a seam can show where a scorch crosses differently textured faces. The rules are the same as in Weapons of Justice, from the shared folder `shared/`. [More](docs/WEAPON-EFFECTS.md#marks)
- **How to try them:** the IR missile and the Rockets are carried in Mission 1. Add the others with the [weapons editor](docs/DEBUG-TOOLS.md). Drop the 1000 kg bomb from 40 m or higher: from 20 m its blast destroyed the craft that dropped it, which is the game's own blast damage.
- **Performance (1920 × 1080, every option at maximum, six-core desktop with a GeForce GTX 1660 SUPER):** Original costs nothing. While the later missiles fire, Low and Medium add about 0.4 ms to a 7.4 ms frame; while the bombs are dropped about 0.4 ms to a 3.5 ms frame, and four 500 kg bombs burning at once about 0.7 ms; while a laser stream is in the air about 0.3 to 0.4 ms. The marks have not been timed in this game.
- **Limits:** checked with tests and scripted flights in Mission 1 on both builds, at an OpenGL 3.0 ceiling and on the legacy renderer; **not yet play-tested**. Some light figures of the LASER are under their design targets and have not been judged by a player ([targets](docs/WEAPON-EFFECTS.md#laser-targets)).
- **Building from source:** code both games use now lives in the top-level `shared/` folder, and G-Police builds from `gp1/` and `shared/` alone. After updating, run `python3 ../tools/prepare-contributor-fonts.py /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf` again (it now writes `../shared/SettingsFont.bin` and `src/SettingsTitles.bin`) and `bash scripts/prepare-dev.sh` (the effects catalogue grew). [Shared folder](../shared/README.md) · [Build guide](BUILDING.md)

[How it works and how it was checked](docs/WEAPON-EFFECTS.md) · [Record](docs/DEVELOPMENT.md#beta-3-20261217)

**CRT on by default.** New native profiles use the animated headquarters monitor. [Prepare the artwork](BUILDING.md#menu-artwork-and-crt) before using the updated player. Existing profiles keep their settings.

**Queued texture allocation.** The renderer now refills only the free slots when a group of textures is requested. Flight blur keeps its usual settings. [How texture reservations work](docs/RENDER-THREAD.md#texture-name-pool) · [Contributor credit](../CREDITS.md#port-contributors).

**Object projection.** A guard on both projection axes keeps distant corners from wrapping across the screen at large focal scales. No camera or quality setting needs to change. [Range and rounding](docs/NATIVE-PROJECTION.md#object-projection) · [Contributor credit](../CREDITS.md#port-contributors).

**Benchmark pacing.** Paced benchmark runs now handle a late wake without wrapping the remaining wait. Ordinary play and STEP alone keep their existing timing. [How STEP and PACE interact](docs/BENCH-DETERMINISM-20261209.md#deadline-safe-pacing) · [Contributor credit](../CREDITS.md#port-contributors).

**14 December 2026 · Beta 3.** GPed can open and save the 35 campaign missions. Restart the game to pick up a published slot. See [campaign editing and restore](../gp2/docs/GPED.md#opening-an-original-game-map) and [launcher checks](docs/DEVELOPMENT.md#campaign-launcher).

**Remastered effects for six weapons · 13–14 December 2026.** **Options → Graphics Setup → Effects** chooses how weapon fire is drawn: **Original**, **Low** or **Medium**. When, where, how large and how long each effect appears is still decided by the original game, so sounds, damage and timing are unchanged, and the colours are the original's.
- **Original:** the game's own effects, exactly as before.
- **Low:** the fire of the Cannon, the Rockets and the IR, hypervelocity, Firestreak and Starburst missiles is drawn as animated 3D shapes. Cannon hits burst into sparks that fly off and fall, and leave a spot glowing on the surface. Rockets flash with rays and a star flare. Explosions open with a blast, throw embers and leave a faint afterglow. Missiles trail a ribbon of light.
- **Medium:** everything in Low, and the hottest part of each effect throws a wide, soft glare, and effects light the walls, ground and craft around them. Medium's glare is part of **Bloom**: with Bloom off, Medium is Low plus the cast light.
- **Settings:** saved as `[Graphics] Effects = original|low|medium`. A new settings file starts at Medium; the Original preset sets Original and the Low preset Low. The change applies as soon as you select **OK**, also in a mission.
- **Where it works:** Original and Low on every renderer. Medium needs the full renderer (OpenGL 3.0 or later); on the legacy renderer it is greyed out, and a settings file that says Medium runs as Low there.
- **How to try the three later missiles:** Mission 1 does not carry them. The [weapons editor](docs/DEBUG-TOOLS.md) adds them in any mission.
- **Performance (1920 × 1080, every option at maximum, six-core desktop with a GeForce GTX 1660 SUPER):** Original costs nothing, and no level costs anything while no weapon fires. Firing adds about 0.2 to 0.5 ms to a 7.5 ms frame at Low or Medium, and about 1 ms in the worst case found, a stream of missiles exploding close in front.
- **Limits:** other weapons, smoke and craft engine glows still use the original effects. Sparks, embers and cast light pass through walls. Checked with tests and scripted flights on both builds, at an OpenGL 3.0 ceiling and on the legacy renderer; not yet play-tested.
- **Building from source:** `scripts/prepare-dev.sh` now also generates `src/render/weapon_fx_catalog.h` from your game data. Run it again before building this update.

[How it works and how it was checked](docs/WEAPON-EFFECTS.md) · [Record](docs/DEVELOPMENT.md#missile-effects-20261213)

**Faster city drawing, a render thread and a GPU frame limit, all on by default · 11–13 December 2026.** The city costs the processor much less now, with the same pictures and game state, checked with captures and frame logs on the 64-bit and 32-bit builds. Each part was measured against the build before it, on the development workstation at Max and 1920 × 1080, in the busiest view ahead over the city on the 64-bit build:
- **Rewrite 3, finished for this round:** about 32 → 50 frames a second. City blocks draw through a native path, and every other face uses a native face routine. `GP_RESIDENT_WORLD=0` returns to the previous drawing. [Completion](docs/GPU-RESIDENT-GEOMETRY.md#rewrite-3-completion)
- **A render thread:** about 52 → 59. With two or more CPU threads the game's OpenGL calls run on a second thread, in the same order; with one, the game calls OpenGL itself as before. `GP_RENDER_THREAD=0` turns it off. [Render thread](docs/RENDER-THREAD.md)
- **Resident runs:** about 58 → 64. Faces that share a texture reach the renderer together. `GP_RESIDENT_RUNS=0` turns it off. [Resident runs](docs/GPU-RESIDENT-GEOMETRY.md#resident-runs)
- **Shadow receivers on a worker thread:** about 64 → 67, with three or more CPU threads. `GP_RECEIVER_THREAD=off` turns it off. [Receiver thread](docs/GPU-RESIDENT-GEOMETRY.md#receiver-thread)
- **A GPU frame limit:** after each frame the game lets the graphics card fall at most two frames behind (OpenGL 3.2 or `GL_ARB_sync`). In 4K test flights it removed stalls of up to 1.5 seconds when new textures appeared. `GP_GPU_FRAMES=0` turns it off. [GPU frame limit](docs/RENDER-THREAD.md#gpu-frame-limit)
- **Settings:** none in the menu; the game log names each choice.

**Remastered flight blur on by default · 13 December 2026.** **Options → Graphics Setup → Blur Mode** now starts at **Remastered (Beta)**, as in Weapons of Justice, for a new settings file or one without a `BlurMode` line. A file that names `BlurMode` keeps its choice. Below OpenGL 3.0 and on the legacy renderer the row stays greyed out and the game draws Off. [Graphics Setup](docs/GRAPHICS-MENU.md) · [Configuration](docs/NATIVE-CONFIG.md)

**City drawing on a new path, as a test switch · 11 December 2026.** Rewrite 3 is the first step towards keeping the city's geometry on the graphics card. Its first stages add `GP_RESIDENT_WORLD=1`, which draws the city blocks through a new native path instead of the translated original loop. The game's default is unchanged: off. *(12 December 2026: now on by default; see above.)*
- **What you see:** the same pictures, pixel for pixel, and the same game state. Captures, frame logs and memory comparisons were checked with the switch off and on, and two built-in checkers compare the new path with the original (`GP_RESIDENT_ORACLE=1`, `GP_MATERIAL_ORACLE=1`).
- **Speed:** on the development workstation, the switch cut the work of a busy Max city frame by about a quarter on the 64-bit build.
- **Settings:** none in the menu. Set the environment variable to try it.

[Plan, stages and checks](docs/GPU-RESIDENT-GEOMETRY.md)

**What costs frame rate · 11 December 2026 (measurements only).** The game was timed at 1920 × 1080 and 3840 × 2160, from every option at maximum down to the Original preset, beside Weapons of Justice. In the city the frame rate follows how many faces the original engine handles on the processor, not the resolution. The options that cost most are:
  - **Unlocked** draw distance;
  - **View Depth** (Further against Very Far nearly halves the city frame rate);
  - **Full Detail**;
  - `GroundDetail = full`.

[Measurements, causes and what could be made faster](docs/FRAMERATE-4K-1080P-20261211.md)

**Remastered flight blur grows with speed, with a Blur Intensity slider · 10–11 December 2026.** **Options → Graphics Setup → Blur Mode → Remastered (Beta)** now uses the speed-scaled flight blur shared with Weapons of Justice. The world blurs more the faster you fly, and the cockpit, HUD and your own craft stay sharp.
- **Blur Intensity**, directly below Blur Mode, sets the length of the trails from 10 % to 100 % (`[Graphics] BlurIntensity`, default 100). 100 % is twice the 10 December blur, which is now 50 %. Presets do not change it.
- **Which systems:** the modern renderer. The slider is greyed out on the legacy renderer and while Blur Mode is Off.

[Graphics Setup](docs/GRAPHICS-MENU.md) · [Configuration](docs/NATIVE-CONFIG.md)

**Shadows inside the cockpit · 10 December 2026.** At **Medium**, **High** and **Extreme** shadows (`[Shadows] Setting` 3–5), a craft or vehicle flying above you now shades the inside of your cockpit too. The cockpit's screens and lamps stay lit and glow in the interface bloom. On the legacy renderer, restart after raising Shadows to Medium or above from a lower setting.

[How it works and how it was checked](docs/SHADOWS.md#cockpit-shadows-10-december-2026) · [The screens' glow](docs/SELECTIVE-BLOOM.md#cockpit-screens-and-lamps--10-december-2026)

**Soft shadows retired · 10 December 2026.** Vehicle shadows always have hard edges now. The unfinished soft-edge option (`[Shadows] SoftnessPixels`) has been abandoned, because hard shadows suit G-Police's look and its technical limits better. It applies only with the hidden `EnableAbandonedSoftShadows = true`, and the configuration templates no longer list it.

[Retired soft shadows](docs/SHADOWS.md#retired-soft-shadows-10-december-2026)

**Lighter vehicle shadows · 10 December 2026.** With enhanced shadows (`[Shadows] Setting` 2–5), the game spends less processor time on vehicle shadows in busy city views.
- **What you see:** the same pictures, pixel for pixel. On the development workstation, city views with shadows ran about 3–5 % faster on 64-bit builds and 2–4 % faster on 32-bit builds. With shadows off nothing changes. The older laptop has not been measured yet.
- **Which systems:** finding the surfaces that receive shadows is cheaper on every renderer with enhanced shadows, including OpenGL 1.4–3.1. Drawing the shadows is cheaper on the full OpenGL 3.2 renderer.
- **Settings:** none.

[How it works and how it was checked](docs/SHADOW-GPU-20261210.md)

**Faster 32-bit build · 9 December 2026.** On 32-bit (i686) Linux, the game now copies small pieces of the original game's memory directly, instead of calling the system library each time. The native renderer reads that memory about 120,000 times in a city frame.
- **What you see:** the same game and identical pictures, because every read returns exactly the same bytes. On the development workstation the 32-bit build ran 4.6–6.4 % faster in every part of the benchmark flight, for example 98.6 → 103.8 FPS in the city turn. The older laptop has not been measured yet.
- **64-bit builds:** unchanged.
- **Settings:** none.

[How it works and how it was checked](docs/FRAMERATE-REWRITES.md#rewrite-1--inline-owner-copy-on-i686)

**Faster model transform · 9 December 2026.** Before a vehicle, building or other model is drawn, the game turns its corners into camera space. That step now runs as native code instead of the translated original, 1.5–2.5 times faster.
- **What you see:** nothing different. The game ends up in exactly the same state, and the pictures are identical. The step is a small part of each frame, so the frame rate is the same within measurement error; later native steps build on it.
- **Settings:** none to change. Developers can compare with `GP_NATIVE_TRANSFORM=0`.

[How it works and how it was checked](docs/FRAMERATE-REWRITES.md#rewrite-2--native-model-transform)

**Traffic density cost · 9 December 2026.** **Options → Graphics Setup → Traffic Density** (`[Graphics] TrafficDensity` = `low`, `medium` or `high` in `build/GPoliceNative.ini`) sets how many civilian vehicles fill the city. Every preset uses High.
- **Cost:** on the workstation at 1920 × 1080, High traffic makes a city frame 0.9–2.6 ms longer than Low, mostly because the extra vehicles are drawn.
- **What changed:** the game now finds vehicles for shadows faster, and Medium shadows skip civilian traffic before doing work for them.
- **Result:** frames are 1–2 % quicker in the city and up to 8.5 % quicker outside it, at every traffic density, and the pictures are identical. There is no new setting.

[Measurements and changes](docs/TRAFFIC-PERFORMANCE-20261209.md)

**Faster vehicle shadows · 8 December 2026.** With enhanced shadows (`[Shadows] Setting` 2–5) on the full OpenGL 3.2 renderer, the game now prepares all of a frame's vehicle shadows together instead of one vehicle at a time. Shadows look exactly as before, including where two vehicles' shadows overlap. The shadow work takes less time in busy city views; overall frame rate on a fast PC changes little because the original engine's work dominates there. *(Corrected 9 December 2026: the first measurements included the mission loading. Measured again from the same flights after the city had loaded, the busy city turn with soft shadows runs about 9 % faster on 64-bit builds; other settings change by less than the test flights vary. [Correction](docs/SHADOW-BATCHING-20261208.md#correction-9-december-2026))* There is no new setting. OpenGL 3.0/3.1 and the OpenGL 1.4–2.1 renderer, as on the ThinkPad T43, keep their existing shadows. [Shadow guide](docs/SHADOWS.md) · [Measurements](docs/SHADOW-BATCHING-20261208.md)
