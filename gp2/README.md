# G-Police: Weapons of Justice

For Windows GP2 and GPed see the [Windows build guide](../BUILDING.md#windows-gp2-and-gped).

The [Windows S3 import and startup guide](docs/WINDOWS-S3.md) covers owned PAL media and local native menu startup.

The [Windows S2 native build guide](docs/WINDOWS-S2.md) covers the local
x64 player, diagnostics and qualification boundaries.

The local [Windows I3 guide](docs/WINDOWS-I3-F9D396E.md) describes the
f9d396e campaign graph and its current validation limits.

<a id="presentation-20261226"></a>
**26 December 2026 · HD artwork included.** [Build the native player](#build-the-native-player), [prepare your libraries](#prepare-your-game-libraries) and start `./play --menu`. The shipped settings select **Graphics Setup → HUD → HD** and **Menus → Recommissioned**. Existing choices stay in effect. The source now carries all five menu backgrounds, five loading portraits, blue emblem, dispatch-room artwork and motion, seven typefaces and application icons. Remastered sound remains a separate option as in [Beta 2](tools/beta2/INSTALL.md). The 18 December description of absent artwork below applies to the earlier checkout. [Check file versions and recover a missing file](../shared/PRESENTATION.md).

## 26 December 2026 · Graphics and subtitles

In **Graphics Setup**, choose **Furthest** to fade the skyline at a distance scaled to each dome. **Further** is still the default. Disable **Unlocked Draw Distance** to use the selected view depth. In the INI these are `[Camera] ViewDepth = furthest` and `UnlockedDrawDistance = false`.

**Effects** now offers Original, Low, Medium and High. Original keeps the original presentation. Low adds remastered weapon and engine effects and lights streets and walls from nearby lamps. Medium, the default, also casts light from weapon effects. High softens smoke against surfaces and holds lamp light to individual texels. Medium and High require OpenGL 3.0. Unsupported choices are greyed out and use Low. Try Medium first if dense smoke is slow at high resolutions.

The [English track](.local/subtitles/gp2.en.gps) is included. Turn it on in **Options → Game Setup → Subtitles → Show subtitles**. The `[Subtitles]` defaults are `Enabled = false`, `Size = medium`, `Background = 75` and `Speakers = true`. Sizes are small, medium and large. Background opacity accepts 0, 50, 75 and 100 percent. See the [pack format](../shared/SUBTITLE-PACK.md).

Run `./play --native` from `gp2`. Settings live in `~/.config/gpolice-woj/GPoliceWOJ.ini` unless you choose `WOJ_CONFIG` or pass `--config /absolute/path/to/file.ini`, which takes precedence.

**GPed.** Rebuild with `./build.sh --native`, then run `./GPed --check-install`. Start `./GPed --ui qt` to use the [City library](docs/GPED.md#city-library-grid), [street fitting](docs/GPED.md#street-fit), [project folders](docs/GPED.md#p1) and [still textures](docs/GPED.md#stills). The [native preview](docs/GPED.md#live-6b) shares the Custom Player renderer. F5 selects the appropriate player for the map.

**Private Windows preparation — S0/S1.** Separate x64 presets configure the
native graph without GPed/reference. Windows platform contracts now cover paths,
atomic persistence, owned helpers, diagnostics and GL lookup. Full native player
compilation/linking and gameplay are not accepted; no kit is provided.
[Build graph](docs/WINDOWS.md) · [Platform contracts and limits](docs/WINDOWS-PLATFORM.md).
The Linux workflow below retains its original defaults; new Linux execution
has not been validated.

**HD presentation that never appears half loaded · 18 December 2026.** HD instruments and lettering, the remastered menu pictures and the dispatch-console monitor stay the defaults (**Options → Graphics Setup → HUD → HD** and **Menus → Recommissioned**, and every preset but Original). Each needs files: the HD HUD needs `fonts.bin`, which `./play` prepares; HD 4:3 menus need it and the five menu pictures in `.local/ui/menu-scenes-v1`; Recommissioned needs those, `WOJMonitor.bin` beside the player and OpenGL 3.0. When one is missing or damaged, or OpenGL 3.0 is missing, the choice that needs it is greyed out with a line saying why, the game shows the next lower style and logs one `[presentation]` line. A missing monitor pack no longer stops the game. Your saved choice stays in `GPoliceWOJ.ini` and returns with the file. In a build from this repository the monitor pack, whose master picture is private artwork, is absent, so **Menus** shows HD 4:3 when the menu pictures are present and the original menus when they are not. [What each choice needs](docs/DEVELOPMENT.md#hd-presentation-default-20261218)

**Missile scorches · 17 December 2026.** With **Options → Graphics Setup → Effects** at Low or Medium, a missile or seeker that hits a wall or street leaves a scorch: smaller and plainer than a bomb's, a dark heart with rays, about as wide as its fireball first is. The blast's glow hangs just above the scorch and cools into it. It stays two minutes, and up to eight are kept at once, apart from the bombs' six, so a salvo never wipes out a bomb's scorch. Missiles that hit craft leave none, nor does one that hits before it has armed. There is no separate setting, and Original draws none. Checked with unit checks and still pictures; no flight has yet put a missile on a wall. The rules are in [`shared/`](../shared/README.md), and the first game follows them too.

**GPed: building cities, precise editing and mission tools · 14–17 December 2026.** The Qt editor gained a run of tools. Each is in the [handbook](docs/GPED.md) with a worked example, and each was checked with the programs in `verification/`; **none has had its hands-on review yet**, so treat them as work in progress and keep copies of your maps.
- **City construction and the City workshop:** open the example **motorway-workshop**, click **Blocks** to extend a road with matching blocks, paint cells, lay roads, bridges and ramps, save a group as a prefab, and edit a block's own contents. Seams and lanes can be inspected at both heights. [Construction](docs/GPED.md#modular-construction) · [City workshop](docs/GPED.md#m5)
- **A command strip and an explicit target:** Single, Pair, Four, Fit and Frame beside Undo and Redo, **Browse → Blocks**, and a scope button that says whether you are editing objects, cells or a block's contents. Ctrl+Shift+P searches every command. [Which target am I editing?](docs/GPED.md#m1)
- **Map camera:** four control profiles under **Settings → Viewport controls…**, orbit, pan, fly with adjustable speed, frame the selection with F, and session views on Ctrl+1 and Alt+1. [Navigating a map](docs/GPED.md#m2)
- **Precision editing:** Select, Move, Rotate and Resize handles with snapping, numeric entry and a preview that shows what will change before it does. [Precision editing](docs/GPED.md#m3)
- **Rapid placement:** sample an existing object and repeat it, duplicate as a copy or an array, align, space and measure. [Rapid placement](docs/GPED.md#m4)
- **Mission and world tools:** review a link before changing it, add a neighbouring dome and connect it, review orbital ownership, choose a sky, and read each test's result beside the revision it tested. The example **blackout-run** is new. [Mission and world tools](docs/GPED.md#m6)
- **The workspace:** five themes under **Settings → Editor display…**, display scaling, folded-corner buttons whose right-click opens their options, floating windows that drag by their title, and viewports that swap places by dragging a header. [Themes](docs/GPED.md#themes) · [Buttons and scaling](docs/GPED.md#interface) · [Floating windows](docs/GPED.md#floating-windows) · [Viewports](docs/GPED.md#pane-order)
- **Returning to work:** what the editor keeps when a check, a save or a play is interrupted, and how to carry on. [Editing and returning to work](docs/GPED.md#m65)

**Weapon effects and surface marks · 16 December 2026.** **Options → Graphics Setup → Effects**, after Haze, chooses how the weapon effects this game shares with the first G-Police are drawn. It is saved as `[Graphics] Effects = original|low|medium`; `./play --set-display --effects low` sets it from the command line and `--effects` tries it for one launch.
- **Original:** the PlayStation's flat shapes, exactly as before.
- **Low:** the first game's remastered effects. Cannon and laser hits become a spike in a soft dome with sparks and a glowing spot, laser hits leave a simmering scar, missile and bomb blasts a lit fireball with embers and an afterglow, missiles a flickering jet and a lingering thread, and a falling Vanguard Mk II or Cluster Bomb a light that beats faster as it falls, then debris, a ripple, a glowing scorch and small fires. Cannon rounds, lasers and the orbital enemy cannon's rounds keep their shapes and colours with a soft glow.
- **Medium (the default):** Low, plus a wider glare on the hottest parts and light cast on the streets, walls and craft around hits, blasts, flames and falling bombs. It needs OpenGL 3.0; without it Graphics Setup greys Medium out and a saved `medium` runs as Low, with a line in the log saying why. With Bloom off, Medium casts light but draws no glare.
- **Bullet holes and burn marks:** at Low and Medium cannon rounds leave small chipped holes, laser hits a burn and the two bombs a scorch, in the texels of the wall or street they hit. A hit's glow cools into its mark, and cannon and laser hits now stand on the surface where their mark lies. Holes last 45 seconds, burns a minute and scorches two, then crumble away. Craft, traffic, space and a few surfaces drawn as separate models are not marked. There is no separate setting: Original draws no marks.
- **Applies** at the next mission. Gameplay, timing and sound are unchanged, and replays use Original. The presets: Original selects Original, Low selects Low, and Medium, High and Extreme select Medium.
- **Cost** on a GeForce GTX 1660 SUPER at 1920 × 1080: Low about 0.1 ms a frame over a whole mission and up to about 0.25 ms in a heavy firefight, measured before the bomb blasts and the marks were added; the marks nothing measurable over a mission and about 0.06 ms a frame while rounds land close by. Medium has not been timed. Checked with unit checks and scripted flights; not play-tested.

**Building from source · 17 December 2026.** The build reads two folders beside `gp2/`: `../gp1`, for the first game's weapon-effect meshes, and `../shared`, the code both games share, such as the SMAA shader, the OpenGL version tiers and the settings layout ([shared folder](../shared/README.md)). Keep `gp1/`, `gp2/` and `shared/` together; a copy of `gp2/` alone stops when CMake configures. Run the font step below again after updating: it now writes the settings face to `../shared/`.

**Installed Beta 2 player.** The Games menu shortcut opens the main menu. Run `gpolice-woj --menu-page boot` for the three startup logos and intro, or `gpolice-woj --movie 0` for *The Aftermath*. The game decodes the films and their soundtracks from the installed PAL image on first use. The Debian package includes the remastered menu scenes, five loading portraits and loading emblem. [Installation](tools/beta2/INSTALL.md) · [Startup behavior](tools/beta2/README.md#startup-films)

The native Linux player imports its maps, mission data and audio from your English European PAL disc (SCES-01625). Keep the CUE and its matching BIN together. The completed Havoc cockpit also uses the first game's PC OEM v1.19.2 data. Prepare that data using the [PC disc importer](../gp1/BUILDING.md). GPed can use the same libraries.

## Build the native player

Run these commands from `gp2/` on a Linux development machine with the adjacent `shared` and `gp1` folders. The package names cover Debian and Ubuntu on x86-64. The build embeds the settings typeface and makes `WOJMonitor.bin` beside the player from the included console image.

```sh
sudo apt-get install build-essential cmake libsdl2-dev libgl-dev libfreetype-dev zlib1g-dev python3-pil python3-numpy ffmpeg
./build.sh --native
```

For an i686 build, install the multilib compiler and 32-bit SDL2, OpenGL, FreeType and zlib development libraries, then use `./build.sh --32` and launch with `./play --32 --menu`.

## Prepare your game libraries

From `gp2/`, substitute the absolute path to your CUE. The following tools generate four cockpit descriptions locally. The first command uses the PC data directory created by the contributor importer.

```sh
export WOJ_CUE="/absolute/path/to/G-Police - Weapons of Justice (Europe).cue"
python3 tools/bundle-first-game-cockpit.py ../gp1/local/oem-disc ../gp1/assets/cockpit/extension.json --cue "$WOJ_CUE"
python3 tools/author-corsair-cockpit.py --cue "$WOJ_CUE"
python3 tools/author-raptor-cockpit.py --cue "$WOJ_CUE"
python3 tools/author-rhino-cockpit.py --cue "$WOJ_CUE"
python3 tools/import-menu-cursor.py ../gp1/local/oem-disc
python3 tools/import-hud-police-mark.py ../gp1/local/oem-disc
sha256sum -c presentation.sha256
```

These steps also prepare the cursor and police emblem from the supported PC data. Keep the generated files and the supplied artwork together in `.local/ui`. Both architectures use the same [artwork](presentation.sha256).

**Sound in a source checkout.** The [Beta 2 installer](tools/beta2/INSTALL.md) handles its optional sound ZIPs as before. For a manual build without remastered sound, use the existing Beta 2 empty index for disc audio. The following commands preserve a prepared pack. Run them from `gp2` before first launch or testing GPed.

```sh
mkdir -p assets/audio
if [ ! -e assets/audio/index.json ]; then
    printf '%s\n' '{"format":1,"disc":"SCES-01625","archives":{}}' > assets/audio/index.json
fi
```

If you already have a complete prepared sound pack, keep its index and all banks together under `assets/audio/`. For offline authoring, [the existing tool](tools/build-audio-remaster.py) needs FFmpeg with libsoxr and `arnndn`, NumPy and the pinned `cb.rnnn` model. Give it a new output directory.

## Play

With `WOJ_CUE` set, run `./play --menu` for the main menu or `./play --native --first-mission` for Back on Patrol. The first import builds private caches under `.local/`. Open **Options** to change graphics and controls. The template selects fullscreen at desktop resolution with automatic OpenGL selection. The launcher reads `~/.config/gpolice-woj/GPoliceWOJ.ini` by default. Pass `--config /absolute/path/to/file.ini` for a separate profile. The [configuration template](config/GPoliceWOJ.ini) lists settings and accepted values.

## Beta 2 package artwork

The Linux release packager includes five remastered menu scenes, five vehicle loading portraits, the blue GP loading emblem and the dispatch-room animation. Both player architectures use the same twelve files. When installing the packaged version, extract the entire ZIP, including the hidden `.local/ui/` directory beside `play`. To verify the artwork, run this from the extracted game directory. Each file should report `OK`.

```sh
sha256sum -c tools/release-ui.sha256
```

If a file fails verification, re-extract the ZIP. The [maintainer packager](tools/package-native-mod.py) checks the [artwork manifest](tools/release-ui.sha256) before replacing its output. Building a distribution ZIP requires the prepared release workspace, including both player builds, approved artwork and audio, and the release documentation and verification files. For a contributor build from this checkout, use the build steps above.

## GPed

Build the player and matching preview library above, then prepare both game libraries. Install the [Qt 6 dependencies](docs/GPED.md#starting-the-development-editor) for the system Python. Run these commands from `gp2/`.

```sh
./GPed --libraries
./GPed --check-install
./GPed --check examples/gped/relay-shift.gped
./GPed --ui qt examples/gped/relay-shift.gped
```

`./GPed` prefers Qt and falls back to GTK 3 when the Qt imports are missing. Use `--ui gtk` for the earlier workspace. Both open the same maps. See [Setup and configuration](docs/GPED.md#installation-libraries-and-configuration).

Keep the four views or enlarge one. Use **Settings → Graphics…** for your local profile. Press F7 to check the draft and F5 to fly in the 3D pane. Shift+F5 returns to editing. For another mission choose **File → Custom maps… → Open and play**. Try [Relay shift](examples/gped/relay-shift.gped) for a vehicle handover or [Outer beacon](examples/gped/outer-beacon.gped) for an orbital flight.

Ctrl+O opens an existing project or a [campaign slot](docs/GPED.md#opening-an-original-game-map). Saving an installed slot changes what the next game process loads. Use **Save as…** for a separate copy or **Restore retail mission** to revert a slot.

**Scenery and actor browsers · 14 December 2026.** In Qt choose **Window → Assets → Scenery browser** or **Actor browser**; in GTK the two commands are directly under **Window**. Each opens as a separate window. Click **Dock** to attach it on the right or **Pop out** to detach it. Expand a model to compare the missions it comes from, star a favourite or switch to thumbnails. **View in 3D…** opens a larger viewer: drag to turn the model, scroll to zoom, right-drag to pan and press R to reset. Favourites and recent choices are kept in `~/.config/gped/asset-browser.json`. [Browse scenery and actors](docs/GPED.md#browse-scenery-and-actors) · [Inspect a model](docs/GPED.md#inspect-a-model-in-3d)

[Handbook](docs/GPED.md) · [Command reference](docs/GPED-COMMANDS.md) · [Architecture and verification](docs/GPED-IMPLEMENTATION.md) · [Test results](docs/DEVELOPMENT.md#gped-qt-20261214)
