# G-Police: Recommissioned documentation index

- [Windows f9d396e integration and QA handoff](WINDOWS-UPSTREAM-F9D396E.md)

[Private Windows installer](../../BUILDING.md): destination/media selection,
selected-drive setup cache, standalone native launching and profile-preserving
updates. Developer-validated candidate; independent installer QA remains separate.

The accepted Windows upstream-1002 integration and its validation scope are
[documented here](WINDOWS-UPSTREAM1002.md). Earlier Windows correction records
retain their named checkpoint; use the upstream helper contract for new lifts.


[Deadline-safe benchmark pacing](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing--13-december-2026):
accepted unsigned-overshoot correction, nine scripted-clock cases and unchanged
STEP/PACE Off behaviour.


[Current upstream projection contract](BUILD-REPRODUCIBILITY.md) and
[historical Windows correction evidence](LIGHT-STREAKS.md). The current Windows integration
uses six guarded sites across three translated units; the older four-site repair
is preserved as historical evidence, not the current generation procedure.


## Windows fork

[Current Windows development](WINDOWS.md), [Windows build](../../BUILDING.md) and [installation/running status](../../INSTALL.md). Existing Linux feature guides below remain available; their installer and GP2/GPed support claims do not apply to Windows.

**17 December 2026 · Shared folder.** Code both games use lives once in the top-level [`shared/`](../../shared/README.md) folder, and G-Police builds from `gp1/` and `shared/` alone; nothing changes for players. [Test without `gp2/`](TESTING.md#standalone-tree) · [Record](DEVELOPMENT.md#shared-folder-20261217) · [Handoff (reference)](HISTORICAL-REFERENCES.md#ref-f26b3d401963).

**Mouse and gamepad selection.** [Menu behaviour](MOUSE-MENU.md#gamepad-handoff) · [Both Linux test builds](TESTING.md#mouse-gamepad) · [Validation record](DEVELOPMENT.md#mouse-gamepad-20261215).

**Queued texture allocation.** [How texture reservations work](RENDER-THREAD.md#texture-name-pool) · [Regression checks](TESTING.md#texture-name-pool) · [Development record](DEVELOPMENT.md#texture-name-pool-20261215).

**Object projection.** [Range and rounding](NATIVE-PROJECTION.md#object-projection) · [Regression checks](TESTING.md#object-projection) · [Development record](DEVELOPMENT.md#object-projection-20261215).

**Benchmark pacing.** [How STEP and PACE interact](BENCH-DETERMINISM-20261209.md#deadline-safe-pacing) · [Regression checks](TESTING.md#bench-pace) · [Development record](DEVELOPMENT.md#bench-pace-20261215).

For installed campaign changes see the [GPed handbook](../../gp2/docs/GPED.md#opening-an-original-game-map) and [launcher notes](DEVELOPMENT.md#campaign-launcher).

**16 December 2026 · Effects for the LASER.** [Guide](WEAPON-EFFECTS.md#laser): at Low and Medium a laser bolt is a red-gold shape with a glowing head, a short afterimage and a flare at the gun; its hit is a dome in the haze's own colours, the gold spike with a red pop, sparks, and a scar that heats while the stream stays on it and cools for 3.4 s after the last hit; at Medium bolt, hit and scar light their surroundings. Two light figures are under their targets and were accepted by the designer, not yet by the user ([targets](WEAPON-EFFECTS.md#laser-targets)). Original is unchanged; no new setting. Built and checked in scripted flights on both architectures and every renderer tier ([validation](WEAPON-EFFECTS.md#validation-laser), [reproduce](TESTING.md#weapon-fx-laser)); not play-tested. [Record](DEVELOPMENT.md#laser-effects-20261216) · [Handoff (reference)](HISTORICAL-REFERENCES.md#ref-7322db77ba7d)

**16 December 2026 · Effects for BOMBLETS, BMB-1000 and BMB-500; FOAM.** [Guide](WEAPON-EFFECTS.md#bombs): at Low and Medium a bomblet falls with a small burning fuse and bursts into a blue-grey dome with sparks, embers, a ripple, and an amber glow and small flames left on the street; a bomb is a round light in its own colour that beats faster as it falls, with a thread and sparks behind it, and its blast throws debris and leaves a scorch, embers and a star of small fires; at Medium the falling light and the scorch light their surroundings. Eight rules keep the nose view at the original's light and free of hard shapes. FOAM is a name without a weapon and has no effect ([finding](WEAPON-EFFECTS.md#foam); firing it stops the game, see the [debug tools](DEBUG-TOOLS.md)). Original is unchanged; no new setting. Built and checked in scripted flights on both architectures and every renderer tier; not yet play-tested. [Record](DEVELOPMENT.md#bomb-effects-20261216)

**15 December 2026 · Effects: missiles in flight.** [Guide](WEAPON-EFFECTS.md#flight): at Low and Medium every missile now has a trail that lingers, shed sparks, a back-blast, halos and a flickering flame, a pulse along its bolt and a flash where a Starburst splits; the lens flare discs are drawn smooth; at Medium the missile lights what it passes and its flame and bolt head carry the glare. Two repairs: the bolt's filament close to the camera, and a Starburst bursting close in front. Original is unchanged; no new setting. Built and checked in scripted flights on both architectures and every renderer tier; not play-tested. [Record](DEVELOPMENT.md#missile-flight-20261215)

**13 December 2026 · Effects for MIS-HYP, MIS-FIRE and MIS-STAR.** [Guide](WEAPON-EFFECTS.md): at Low and Medium the hypervelocity, Firestreak and Starburst missiles are drawn as meshes (a green bolt, a violet trail with thrown bits, blue bolts and burst domes), armed for every check with the [weapons editor](DEBUG-TOOLS.md). Original is unchanged; no new setting. Built and checked in scripted flights on both architectures and every renderer tier; not yet play-tested. [Record](DEVELOPMENT.md#missile-effects-20261213)

**13 December 2026 · Effects: Original, Low and Medium.** [Guide](WEAPON-EFFECTS.md): the Weapon Effects row became **Effects**. Low draws Mission 1's weapon fire as stronger 3D meshes with sparks, embers, hot spots and a missile ribbon on every renderer; Medium adds glare and cast light on the full renderer and is greyed out on the legacy renderer. Built and checked in scripted flights; not yet play-tested. [Record](DEVELOPMENT.md#effects-levels-20261213)

**13 December 2026 · Remastered weapon effects.** [Guide](WEAPON-EFFECTS.md): Mission 1's weapon fire as animated 3D meshes in the original colours, the Weapon Effects row, how the original shapes are recognised and replaced, the Blender assets, detail by size, cost and checks. Not yet play-tested. [Record](DEVELOPMENT.md#weapon-effects-20261213)

**13 December 2026.** [Implemented features on by default](DEVELOPMENT.md#defaults-on-20261213): every optimisation already was; [Remastered flight blur (reference)](HISTORICAL-REFERENCES.md#ref-352266561480) now is too, and the [GPU frame limit](RENDER-THREAD.md#gpu-frame-limit) stays on.

**12 December 2026, late.** [Resident runs](GPU-RESIDENT-GEOMETRY.md#resident-runs), [shadow receivers on a worker thread](GPU-RESIDENT-GEOMETRY.md#receiver-thread), the [GPU frame limit](RENDER-THREAD.md#gpu-frame-limit) that removes the 4K test flights' freezes, and the [stage A3 preparation](GPU-RESIDENT-GEOMETRY.md#stage-a3-preparation).

**12 December 2026.** [The render thread](RENDER-THREAD.md) (Variant A): the renderer's OpenGL calls are recorded on the game thread and run in order on a second thread that owns the context. Same pictures; Max 1080p busy city frames run 13–14 % faster on x86-64 and 30–32 % faster on i686. On by default with two or more logical CPUs; one CPU calls OpenGL directly as before.

**12 December 2026.** [Rewrite 3 completion](GPU-RESIDENT-GEOMETRY.md#rewrite-3-completion): the resident path is on by default, and stage A2 gives every other face a native face routine `489434` with a direct hand-off to the bridge. Same pictures; busy Max city frames take 36 % less work on x86-64 and 30 % less on i686. The resident buffers step was measured and not kept; GPU buffers, A3, A4 and Phase B were not built.

**11 December 2026.** [GPU-resident world geometry](GPU-RESIDENT-GEOMETRY.md) (Rewrite 3): the plan, the [stage A0 results](GPU-RESIDENT-GEOMETRY.md#stage-a0-results-11-december-2026) and [stage A1 progress](GPU-RESIDENT-GEOMETRY.md#stage-a1-progress-11-december-2026). About 69 % of the busiest Max city frame's faces can take the resident path. Its computation for city cells matches the current drawing exactly on every face checked, but nothing draws through it yet. *(Later on 11 December 2026: behind `GP_RESIDENT_WORLD`, off by default, [the resident path](GPU-RESIDENT-GEOMETRY.md#stage-a1-resident-path-11-december-2026) draws every city cell without the lifted loop, with byte-identical pictures and about a fifth less work per busy city frame.)* *(Later again: it now leaves [the guest stack](GPU-RESIDENT-GEOMETRY.md#the-stack-the-loop-leaves) as the lifted loop does, which removed the last guest-dump difference, and it was [checked on Extreme, i686 and the full route](GPU-RESIDENT-GEOMETRY.md#the-switch-on-extreme-and-the-full-route).)* *(Later still: [a material memo](GPU-RESIDENT-GEOMETRY.md#the-material-memo) for resident faces, checked hit by hit, pays for the stack work; the switch now saves 23 to 26 % of a busy Max city frame's work.)* The [frame rate at 1080p and 4K](FRAMERATE-4K-1080P-20261211.md) guide has the measurements that led to it.

**10 December 2026, later.** [Fewer OpenGL calls for vehicle shadows](SHADOW-GPU-20261210.md): within each group of vehicles the stencil renderer runs one phase at a time, and receiver capture unprojects two vertices at a time. Pictures are byte-identical, and city frames with shadows run 2–5 % faster. An OpenGL 4 submission was built and measured, was slower, and was rejected. The [shadow CPU profile](DEVELOPMENT.md#shadow-cpu-split) and the [resolution measurement](DEVELOPMENT.md#shadow-resolution-cost) that led to it are in the development record.

**10 December 2026.** [native face processing](FRAMERATE-REWRITES.md#rewrite-2--native-face-processing-measured-not-kept) (Rewrite 2, step 4): the face routine `489434` was written as native code, with textured faces going straight to the native bridge. It was exact on random input and 1.3–1.6 times faster per textured face. In the city, though, it would save only about 0.15–0.23 ms of an 8.24 ms frame, because the bridge's own decoding stays. That is under the step's bar, so it was not kept and not flown. No game code or setting changed.

**9 December 2026, late evening.** [Inline owner copy on i686](FRAMERATE-REWRITES.md#rewrite-1--inline-owner-copy-on-i686): 32-bit builds now copy the original game's memory inline for small reads instead of calling the C library. The bytes are identical, and the i686 player was 4.6–6.4 % faster in every section on the workstation. The 64-bit build is unchanged. [Rewrite 2 is closed](FRAMERATE-REWRITES.md#rewrite-2--closed): it leaves the exact native model transform and the oracle, and its step 4 (a native `489434`) continues as separate work. The evening entry below is corrected: in play, the copy's effect on x86-64 is unresolved.

**9 December 2026, evening.** [Why the inline owner copy helped i686 and hurt x86-64](FRAMERATE-REWRITES.md#why-i686-gained-and-x86-64-lost): the copy is faster on both, by 2.4–6.8 ns a read on i686 and 0.7 ns on x86-64. The x86-64 loss came from where unrelated runtime code landed. With that code moved a whole page instead, the same copy was 1.3–2.3 % faster on x86-64. Comparisons between different x86-64 binaries can move by a few per cent from placement alone. No game code changed. *(Corrected later on 9 December 2026: the x86-64 loss was not shown to be placement alone; in play the copy's x86-64 effect is unresolved.)*

**9 December 2026, later still.** [Native corner projection measured and not kept](FRAMERATE-REWRITES.md#rewrite-2--native-corner-projection-measured-not-kept) (Rewrite 2): the projection loop of the face routine was written natively and was exact, but slower than the translated original, so it was taken out. A new [city profile](FRAMERATE-REWRITES.md#city-profile-after-the-transform) shows where a frame's time goes now, and an [inline copy for guest-memory reads](FRAMERATE-REWRITES.md#inline-owner-copy) was measured: 5 % faster on i686 and up to 2.2 % slower in the x86-64 city, so not kept. No game code or setting changed.

**9 December 2026, later.** [Native model transform](FRAMERATE-REWRITES.md#rewrite-2--native-model-transform) (Rewrite 2): the routine that turns each model's vertices into camera space now runs as native code, 1.5–2.5 times faster than the lifted routine, and leaves exactly the same guest state. The oracle and a random-input harness found no difference. The guide also [explains the attract sprite](FRAMERATE-REWRITES.md#the-picture-check) whose phase seemed to depend on the build: it depends on the run, through the order of a clock reset and a loading-screen frame. No setting was added; `GP_NATIVE_TRANSFORM=0` turns the native routine off for comparisons.

**9 December 2026.** [Frame-rate rewrites started](FRAMERATE-REWRITES.md): the first exact pieces of Rewrite 1 (lock-free reads of the original game's memory on the engine thread, a memo of each face's texture identity, an unused per-vertex scan removed), the Rewrite 2 oracle that replays the model transform `4875B8` and compares every byte it writes, and an opt-in Rewrite 3 survey of the geometry a GPU-resident world would hold. Players see no change *(later the same day: apart from a higher frame rate)*: no setting was added, and the same player draws identical pixels with the rewrites switched off (`GP_OWNED_READS=0`, `GP_TEXTURE_MEMO=0`). Across builds one effect sprite in attract demo 1 changes phase even without the rewrites; that dependence on the build is open. In-order draw merging on OpenGL 1.4–2.1 turned out to exist already. Nothing has been timed; the user has not yet permitted frame-rate testing. *(Measured later the same day: the city runs about 6 % faster on x86-64 and 10–13 % faster on i686, with identical work in every frame; [measurements](FRAMERATE-REWRITES.md#measurements). The T43 is still to be measured.)*

**9 December 2026.** [Frame-rate gap with Weapons of Justice](FRAMERATE-GAP-ASSESSMENT-20261209.md) explains why GP1 is 3–8 times slower only in the city, where its frame goes, and what would have to be rewritten. It sets out three rewrites with savings, effort and how each meets the optimisation rule, and it corrects two stage 4 figures. It also covers the research tools update to REA 7.0.0. Assessment only; nothing in the game changed.

**9 December 2026.** [Repeatable benchmark flights](BENCH-DETERMINISM-20261209.md): the Mission 1 routes wait for the city before timing, the experimental `GP_BENCH_STEP_MS` fixed clock, CPU pinning, where time enters the simulation, and the corrected stage 3 frame rates.

**9 December 2026.** [Native model drawing path assessment](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md): where the model path's time goes on both architectures, the traced integer path and guest-memory effects, a prototype comparison design, and the recommendation to proceed partially. Assessment only; nothing in the game changed.

For a fresh checkout, start with the [contributor build guide](../BUILDING.md). The [Mint checkpoint](MINT-XFCE-20261107.md) records an earlier installation on the maintainer’s machine.

Start here for the active native Linux port. The retired Wine/DLL restoration
and synced source files remain read-only references. The ordinary launcher uses
the native OpenGL backend. Current feature descriptions and historical evidence
serve different purposes; a dated report's test count or old shortcut does not
override a current guide.

See the [source distribution inventory](SOURCE-DISTRIBUTION.md) for archived documentation, design research and historical evidence.

## Find the answer

| Question | Start with |
| --- | --- |
| Where do I change mouse, keyboard, debug or gamepad bindings and select a device? | [Control Setup](CONTROL-SETUP.md) |
| How do I use an Xbox or another modern pad and switch between modern and PS1 layouts? | [Controller profiles and setup](NATIVE-CONTROLLER.md), [Weapons of Justice PAL investigation](WEAPONS-OF-JUSTICE-CONTROLS-20261107.md) |
| How does the gunship strafe and bank? | [Flight implementation and rollback](WOJ-STRAFE.md), [PAL executable and mission measurements](WOJ-STRAFE-20261107.md) |
| What do the five graphics presets cost on the GTX 1660 SUPER at 4K? | [Current before/after and haze measurements](TRAFFIC-SHADOW-4K-20261108.md), [7 November reference](GRAPHICS-PRESET-PERFORMANCE-20261107.md) |
| How do I use the expanded graphics menu, presets and schema-2 INI? | [Graphics Setup](GRAPHICS-MENU.md), [implementation evidence](GRAPHICS-MENU-20261107.md), [layout, pointer and colour fixes](GRAPHICS-MENU-REFINEMENT-20261107.md), [slider, FOV and black-panel follow-up](GRAPHICS-FIXES-20261107.md), [post-mission style refresh repair](GRAPHICS-REFRESH-20261107.md), [approved design](GRAPHICS-MENU-PLAN-20261107.md) |
| What is the port called, and why do some filenames still use native/recomp? | [Project naming and compatibility](PROJECT-NAME.md) |
| How are the remaining angle-dependent dome cutoffs and distance precision handled? | [Distance repair and performance](RADIAL-DISTANCE-REPAIR-20261107.md), [player-centred distance and haze](PLAYER-DISTANCE-20261107.md) |
| Why did returning from Extreme gameplay crash, and where did the raccoon go? | [Menu return, resource reuse and expanded crash evidence](MENU-RETURN-CRASH-20261107.md) |
| Why did a scaled image abort during gameplay? | [Signed source-coordinate repair](NATIVE-QUAD-FAMILY.md#signed-scaled-source-crash-repair--2026-11-06) |
| What do Animated Textures levels change, and does Very High work? | [Effective options, Extreme restoration and gamma/bloom repair](GRAPHICS-OPTIONS.md) |
| What does traffic density control, and can it exceed High safely? | [Density budgets, collision capacity and increase assessment](TRAFFIC-DENSITY-20261106.md) |
| How much frame rate does each traffic density cost, and what made it cheaper? | [Traffic density frame rates, 9 December 2026](TRAFFIC-PERFORMANCE-20261209.md) |
| Why is Mission 4 traffic heavier near the first gate and some roads? | [Traffic distribution, steering bias and spawn rules](TRAFFIC-DISTRIBUTION-20261106.md) |
| How were maps assembled, what editor code survives, and how could NPC behaviour be visualised? | [Map authoring, editor residue and AI visualisation study](MAP-AUTHORING-AND-AI-VISUALISATION-20261106.md) |
| How does traffic work, and what does SetMood actually do? | [Expanded traffic and SetMood report](TRAFFIC-AND-SETMOOD-REPORT-20261106.md) |
| How does NPC AI work, and which improvements are supported by probes? | [NPC AI investigation and ranked improvements](NPC-AI-STUDY-20261106.md) |
| How does selective bloom work, and how do the variants compare? | [Implementation, settings and comparisons](SELECTIVE-BLOOM.md), [Reverted 4K High/Extreme experiment and rollback verification](BLOOM-PERFORMANCE-20261108.md), [the November 6 G shortcut test](SELECTIVE-BLOOM.md#global-g-toggle--2026-11-06), [HUD/menu selection](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06), the [softer spread](SELECTIVE-BLOOM.md#softer-wider-spread--2026-11-06), the [complete source audit](SELECTIVE-BLOOM.md#complete-source-and-draw-path-audit--2026-11-06) and earlier [runtime coverage correction](SELECTIVE-BLOOM.md#coverage-correction-from-user-comparisons--2026-11-06) |
| How are weapon, explosion, exhaust and smoke effects built, and how is weapon fire replaced? | [Remastered effects](WEAPON-EFFECTS.md) (13 December 2026: the current implementation, with the Effects levels Original, Low and Medium; six weapons since that day, [missiles in flight](WEAPON-EFFECTS.md#flight) since 15 December 2026, and [what falls](WEAPON-EFFECTS.md#bombs), BOMBLETS, BMB-1000 and BMB-500, since 16 December 2026; the [LASER](WEAPON-EFFECTS.md#laser) the same day), [Effects source study and replacement assessment](EFFECTS-STUDY-20261105.md) (5 November 2026) |
| How do remastered HUD artwork, chunkier digits and adjustable phosphor intensity work? | [Installed phosphor HUD](HUD-PHOSPHOR.md), [source study and review](HUD-PHOSPHOR-REVIEW-20261104.md) |
| How does world haze avoid building-top steps, reduce banding and cut replay overhead without changing pixels? | [Current haze implementation and measured comparison](WORLD-HAZE-20261106.md) |
| Can haze be anchored to maps, and are its colours random? | [Implementation approach, colour evidence and difficulty](HAZE-MAP-APPROACH-20261106.md) |
| What works now, and what remains open? | [Native baseline](NATIVE-BASELINE.md) |
| How do the monitor, submenu/video zooms, CRT effects and menu FPS work? | [CRT presentation](CRT-PRESENTATION.md), [FPS display](NATIVE-FPS.md) |
| How are reconstructed fonts applied to native menus? | [Native menu font rendering and preserved source archives](FONT-RECONSTRUCTIONS.md) |
| What audio rates and source channels are available, and was briefing speed checked? | [Audio settings and source inventory](AUDIO-SETTINGS.md) |
| Why do briefing and weapon models rotate at a fixed speed? | [Menu preview rotation](LOADOUT-SPIN.md) |
| How is the engine organized? | [Architecture and ownership](ENGINE-ARCHITECTURE.md) |
| How are the marked widescreen cockpit gaps completed? | [Cockpit completion, brace seams and pause consistency](COCKPIT-COMPLETION.md) |
| How do shadows work, including INI modes, distance fading, offscreen vehicles and roofs? | [Current shadow implementation](SHADOWS.md) |
| How do I freeze action and move the camera? | [Assign the camera controls](CONTROL-SETUP.md), [camera behaviour](CAMERA-TOOLS.md#time-stop) |
| Why do the shipped demos replay differently from one machine to another, and what could fix it? | [Demo playback findings and options — 2026-12-08](ATTRACT-PLAYBACK-20261208.md) |

| How do I record or play a demo? | [Play Demo and Record Demo](DEMO-TOOLS.md) |
| How do I edit ammunition or choose a campaign mission? | [Weapons editor and level selection](DEBUG-TOOLS.md) |
| Which settings and debug keys should I use? | [Native configuration](NATIVE-CONFIG.md), [camera controls](CAMERA-TOOLS.md), [diagnostic trace switches](NATIVE-CONFIG.md#trace-switches) |
| How do I build, reproduce or test a change? | [Repository README](../README.md), [clean builds](BUILD-REPRODUCIBILITY.md), [testing](TESTING.md) |
| Why could shadows show through untextured facades? | [World-depth correction and regression coverage](NATIVE-POLYGON-VARIANTS.md#world-depth-and-shadow-occlusion--2026-11-05) |
| What evidence supports the current shadow renderer? | [Phase-ordered submission and receiver capture](SHADOW-GPU-20261210.md), [Batched drawing and stage 2 comparison](SHADOW-BATCHING-20261208.md), [INI coverage and distance](SHADOW-SETTINGS-20261103.md), [Offscreen orientation correction](SHADOW-ORIENTATION-20261103.md), [custom GPU widths](SHADOW-WIDTHS-20261103.md), [GPU edge feather](SHADOW-FEATHER-20261103.md), [GPU stencil implementation and measurements](SHADOW-GPU-20261102.md), [earlier receiver correction](SHADOW-RECEIVERS-20261102.md) |
| Why were soft shadows retired, and how can I still try them? | [Retired soft shadows — 2026-12-10](SHADOWS.md#retired-soft-shadows), [Weapons of Justice review (reference)](HISTORICAL-REFERENCES.md#ref-a93294690852) |
| What happened to the separate smoke-buffer optimization? | [Smoke anti-aliasing optimization, measurements and default-off decision](SMOKE-PASS-20261102.md) |
| What documentation must accompany development? | [Project rules](../AGENTS.md), [documentation policy](DOCUMENTATION.md) |
| What did the documentation audit find? | [Audit report](DOCUMENTATION-AUDIT-20261102.md) |
| What happened earlier? | [Development ledger](DEVELOPMENT.md), [conversation archive](conversations/README.md) |

## Reading the catalogue

The first groups contain operating guides and feature explanations. Many also
retain dated validation sections: read the current status first, then use a
recorded result only for the build and scope it identifies. Renderer source
studies retain useful OEM contracts and exact comparisons, but older statements
about unwired hooks belong to their investigation stage. Native integration is
summarized in [NATIVE-RENDERER.md](NATIVE-RENDERER.md).

Dated change reports, milestone acceptance and archives preserve history. Do
not restore their old settings, use superseded debug keys, or resume deferred
work merely because an old report describes a next step. The documentation
policy requires these links and status notices to be maintained with changes.

## Current guidance and project rules

- [Documentation policy](DOCUMENTATION.md)
- [Current recording/playback transport](DEMO-TOOLS.md) and [transport evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53)
- [Historical first demo restoration](DEMO-TOOLS-V1-20261103.md)
- [Shipped demo playback: frame-rate dependence and future work — 2026-12-08](ATTRACT-PLAYBACK-20261208.md)
- [Documentation audit — 2026-11-02](DOCUMENTATION-AUDIT-20261102.md)
- [Active native baseline and restoration comparison — 2026-11-02](NATIVE-BASELINE.md)
- [Engine architecture and ownership](ENGINE-ARCHITECTURE.md)
- [Native directory settings](NATIVE-CONFIG.md)
- [World-anchored dome atmosphere](WORLD-HAZE-20261106.md)
- [Haze and Lensflare capability restoration](HAZE-LENSFLARE.md)
- [Combat polygon correction and original edge ordering](NATIVE-TEXTURED-VARIANTS.md#combat-edge-stream-correction--2026-11-03)
- [Direct native renderer](NATIVE-RENDERER.md)
- [Native vehicle shadows](SHADOWS.md)
- [Native testing and manual handover](TESTING.md)
- [Source-clean build and handoff](BUILD-REPRODUCIBILITY.md)

## Controls, camera, configuration and world behaviour

- [Player and civilian ship collisions](SHIP-COLLISIONS.md)

- [Imported mod controls](MOD-CONTROLS.md)
- [Native weapons editor and level selection](DEBUG-TOOLS.md)
- [Native camera tools](CAMERA-TOOLS.md)
- [Native debug controls — 2026-11-02](HOTKEYS-20261102.md)
- [Native optional keyboard override](KEYBOARD-CONFIG.md)
- [Native Mouse control setup](MOUSE-MENU.md)
- [Original UI configuration persistence — 2026-11-01](CONFIG-PERSISTENCE.md)
- [Native SDL controller bridge](NATIVE-CONTROLLER.md)
- [Native Hor+ and baseline FOV](NATIVE-PROJECTION.md)
- [Native world distance and original mesh detail](NATIVE-WORLD-OPTIONS.md)
- [Native input adapter review](INPUT-ADAPTER.md)
- [Original input ownership across movies](INPUT-LIFETIME.md)

## Presentation, media, diagnostics and host behaviour

- [Historical Racc implementation, removed 2026-11-07](RACCOON-BILLBOARD.md)
- [Billboard artwork, animation and level selection — 2026-11-03](BILLBOARDS-20261103.md)

- [Native presentation, loadout and loading replacements](NATIVE-PRESENTATION.md)
- [CRT monitor, video transitions and glass reflections](CRT-PRESENTATION.md)
- [Native gameplay FPS display](NATIVE-FPS.md)
- [Native menu command reuse](NATIVE-FRONTEND-CACHE.md)
- [Native SMAA option](NATIVE-SMAA.md)
- [Native original sprite storage orientation](NATIVE-SPRITE-STORAGE.md)
- [Native presentation of original movies](NATIVE-MOVIES.md)
- [Original movie kernels in native C](MOVIE-KERNELS.md)
- [Movie cancellation before engine shutdown](MOVIE-CLOSE.md)
- [Native CD music adapter](MUSIC-ADAPTER.md)
- [Loadout weapon rotation](LOADOUT-SPIN.md)
- [Optional native resource overrides](NATIVE-RESOURCE-OVERRIDES.md)
- [Native crash reporting](CRASH-REPORTING.md)
- [Native startup dialog rendering](DIALOG-PAINTING.md)
- [Isolated native audio capture](PRIVATE-AUDIO.md)
- [Read-only native state observation](NATIVE-OBSERVATION.md)
- [Native Wayland capability check — 2026-11-01](NATIVE-WAYLAND.md)
- [Cooperative guest thread scheduling](THREAD-YIELD.md)
- [Original-file preservation for native saves](OVERLAY-MUTATIONS.md)

## Dated shadow and renderer changes

- [Repeatable benchmark flights: mission start, game clock and CPU placement — 2026-12-09](BENCH-DETERMINISM-20261209.md)

- [Fewer OpenGL calls for vehicle shadows — 2026-12-10](SHADOW-GPU-20261210.md)

- [Batched vehicle shadows (stage 3) — 2026-12-08](SHADOW-BATCHING-20261208.md) *(frame rates corrected 9 December 2026)*

- [Individual debris shadows — 2026-11-03](SHADOW-DEBRIS-20261103.md)

- [INI-selectable GPU shadow widths — 2026-11-03](SHADOW-WIDTHS-20261103.md)

- [GPU stencil shadows and optimization — 2026-11-02](SHADOW-GPU-20261102.md)

- [Native C060 player shadow port](NATIVE-SHADOWS-C060.md)
- [Native player-shadow overlap and appearance correction](SHADOW-APPEARANCE-20261102.md)
- [Native shadow depth, surface receivers and tighter feather — 2026-11-02](SHADOW-DEPTH-20261102.md)
- [Hard downward shadows, continuous silhouette and F10 — 2026-11-02](SHADOW-HARD-20261102.md)
- [Vehicle shadows — 2026-11-02](VEHICLE-SHADOWS-20261102.md)
- [Exact-output shadow optimization — 2026-11-02](SHADOW-OPTIMIZATION-20261102.md)
- [Offscreen vehicle shadows — 2026-11-02](SHADOW-OFFSCREEN-20261102.md)
- [Shadow receiver and occlusion correction — 2026-11-02](SHADOW-RECEIVERS-20261102.md)
- [Video review and native city performance — 2026-11-02](VIDEO-AND-PERFORMANCE-20261102.md)
- [Combat effects and city performance — 2026-11-02](COMBAT-EFFECTS-PERFORMANCE-20261102.md)
- [Screen-edge geometry and texture correction — 2026-11-02](EDGE-RENDERING-20261102.md)

## Renderer source studies and component contracts

- [Native GPU material boundary](NATIVE-MATERIAL.md)
- [Original `494068` material-mode selection](NATIVE-MATERIAL-MODE.md)
- [Original `4A09D0` material initializer](NATIVE-MATERIAL-INITIAL.md)
- [OEM logical material state: source trace and integration plan](NATIVE-MATERIAL-STATE-TRACE.md)
- [Native logical material-state tracker and session owner](NATIVE-MATERIAL-TRACKER.md)
- [Original `494A18` scene material transition](NATIVE-MATERIAL-SCENE.md)
- [Mixed material-cache handoff oracle](NATIVE-MATERIAL-SEQUENCE.md)
- [Native material translation boundary](NATIVE-MATERIAL-RESOLVE.md)
- [Depth-write ownership at the `499138` diagnostic stop](NATIVE-DEPTH-OWNER.md)
- [Native texture registration owner](NATIVE-REGISTRATION-OWNER.md)
- [OEM texture registration record at `4A1CB4`](NATIVE-TEXTURE-REGISTRATION.md)
- [Registration-to-upload slot ownership](NATIVE-TEXTURE-SLOT.md)
- [What owns the inherited state at `499138`](NATIVE-TEXTURED-OWNERS.md)
- [OEM textured polygon material events](NATIVE-TEXTURED-MATERIAL.md)
- [OEM textured polygon variants: geometry and material boundary](NATIVE-TEXTURED-VARIANTS.md)
- [Native original nontextured polygon variants](NATIVE-POLYGON-VARIANTS.md)
- [Native original line families](NATIVE-LINES.md)
- [OEM sprite/quad callback investigation](NATIVE-QUAD-FAMILY.md)
- [Live native scaled-image callback adapter](NATIVE-SCALED-ENTRY.md)
- [Scaled-image material packet and cache projection](NATIVE-SCALED-MATERIAL.md)
- [Native tinted sprite submission](NATIVE-TINTED-SPRITE.md)
- [UI material command slice](NATIVE-UI-MATERIAL.md)
- [Native original rectangle primitive](NATIVE-RECTANGLE.md)
- [Native auxiliary UI primitives](NATIVE-AUX-PRIMITIVES.md)
- [`49FA10` auxiliary triangle: native inherited-material adapter](NATIVE-AUX-TEXTURED.md)
- [Remaining native primitive boundary audit](NATIVE-PRIMITIVE-TAIL.md)
- [Mutable renderer operands](RENDERER-OPERANDS.md)

## Acceptance, history and deferred work

- [Native recompilation stage status — 2026-11-02](STAGE-STATUS.md)
- [Stage 3 Linux engineering acceptance — signed off 2026-11-02](STAGE3-ACCEPTANCE.md)
- [Engineering plan after the playable prototype](STAGE3-PLAN.md)
- [Stage 4 preparation](STAGE4-PREPARATION.md)
- [Mission 1 acceptance evidence](MISSION1-ACCEPTANCE.md)
- [Original campaign compatibility matrix](CAMPAIGN-COMPATIBILITY.md)
- [Stage 3 completed engineering handoff — 2026-11-02](MODEL-SWITCH-HANDOFF.md)
- [Restoration port matrix — Stage 3 starting inventory](RESTORATION-PORT-MATRIX.md)
- [Original prototype controls](PROTOTYPE-CONTROLS.md)
- [Deferred Windows port: findings only](WINDOWS-PORT-NOTES.md)
- [Historical audio rates and source channels — 2026-11-03](AUDIO-SETTINGS-20261103.md) (superseded by [current audio settings](AUDIO-SETTINGS.md))
- [Selective world bloom assessment — 2026-11-05](SELECTIVE-BLOOM-ASSESSMENT-20261105.md) (implemented in [selective bloom](SELECTIVE-BLOOM.md))
- [Weapon-effects rollback — 2026-11-05](WEAPON-EFFECTS-REVERT-20261105.md) (the current effects are in [remastered effects](WEAPON-EFFECTS.md))
- [Animated Textures options and the native capability mismatch — 2026-11-07](ANIMATED-TEXTURES-20261107.md) (repaired; see [graphics options](GRAPHICS-OPTIONS.md))
- [Language decision: retain generated C, allow Rust at explicit interfaces](LANGUAGE.md)
- [Native G-Police development record](DEVELOPMENT.md)
- [G-Police Stage 3 — paused handoff, 2026-11-01](history/model-switch-renderer-checkpoint.md)
- [G-Police conversation archives](conversations/README.md)
- [G-Police development conversation — anonymised text transcript (private transcript)](conversations/README.md)
- [G-Police native port: anonymised conversation and decision record (private transcript)](conversations/README.md)
