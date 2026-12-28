# G-Police: Recommissioned

<a id="presentation-20261226"></a>
**26 December 2026 · HD artwork included.** After [preparing your disc and building](BUILDING.md), start `python3 scripts/play_native.py`. New profiles use **Options → Graphics Setup → HUD → HD** and **Menus → Recommissioned**. The separate [Beta 2 sound pack](../gp2/tools/beta2/INSTALL.md) remains optional. Without it the game plays the original disc sounds. Your existing settings stay in `build/GPoliceNative.ini` unless you pass `--config`. [Verify the files](BUILDING.md#menu-artwork-and-crt). The 18 December account below describes the earlier public checkout.

## 26 December 2026 · Graphics and subtitles

In **Graphics Setup**, choose **Furthest** to fade the skyline at a distance scaled to each dome. **Further** is still the default. Disable **Unlocked Draw Distance** to use the selected view depth. In the INI these are `[Camera] ViewDepth = furthest` and `UnlockedDrawDistance = false`.

**Effects** now offers Original, Low, Medium and High. Original keeps the original presentation. Low adds remastered weapon and engine effects and lights streets and walls from nearby lamps. Medium, the default, also casts light from weapon effects. High softens smoke against surfaces and adds the moving dome pulse. Medium and High require OpenGL 3.0. Unsupported choices are greyed out and use Low. Try Medium first if dense smoke is slow at high resolutions.

The [English track](.local/subtitles/gp1.en.gps) is included. Turn it on in **Options → Game Setup → English subtitles**. The `[Subtitles]` defaults are `Enabled = false`, `Size = medium`, `Background = 75` and `Speakers = true`. Sizes are small, medium and large. Background opacity accepts 0, 50, 75 and 100 percent. See the [pack format](../shared/SUBTITLE-PACK.md).

Launch with `python3 scripts/play_native.py` from `gp1`. The default settings file is `GPoliceNative.ini` beside the player. Pass `--config /absolute/path/to/file.ini` to use a separate one.

**Updating an existing checkout on 26 December 2026.** Run `bash scripts/prepare-dev.sh` again from `gp1` with the imported OEM disc in `local/oem-disc`. This refreshes the native world hooks and the weapon catalogue. It also runs [catalog_surfaces.py](scripts/catalog_surfaces.py) to create `src/render/surface_catalog.h`. The table is local. Run `python3 scripts/catalog_surfaces.py --check` to compare it with your media and the [reviewed classes](scripts/surface_classes.txt). Rebuild the player after preparation. Keep the top-level `shared` directory beside `gp1`.

**HD presentation by default, greyed out where it cannot be shown · 18 December 2026.** The HD HUD, the CRT monitor and the recommissioned menu pictures are the defaults in **Options → Graphics Setup** (**HUD → HD**, **Menus → Recommissioned**), in the shipped settings template and in every preset except Original. Each needs files: HD needs `assets/hud/GPoliceHUD.bin`; HD 4:3 needs `assets/menus/GPoliceMenus.bin` and `assets/fonts/GPoliceMenuFonts.bin`; Recommissioned needs those, `assets/monitor/GPoliceMonitor.bin` and the OpenGL 3.0+ renderer. When one is missing or damaged, that choice is greyed out, a line at the foot of the page says which file while the row is highlighted, and the game shows the next lower style instead (the original HUD, HD 4:3 menus without the monitor, or the original menus), with one `[presentation]` line in the log. Your saved choice stays in `GPoliceNative.ini` and returns once the file is back. A missing monitor or menu file no longer stops the game, and a missing HUD file no longer draws thin lettering over the original HUD.
- **Public build on 18 December 2026:** `scripts/prepare-dev.sh` makes the menu and monitor packs, but the HUD pack and the menu font pack are made from the game's own artwork and are not included. So **HUD** and **Menus** are greyed out and the game shows the original HUD and menus. Until now a new profile here showed the CRT room with the HD pictures and the original lettering in the monitor. [Packs and build steps](BUILDING.md#menu-artwork-and-crt)
- **Limits:** checked with a new test and pictures before and after, on both builds; **not yet play-tested**. [What each choice needs](docs/GRAPHICS-MENU.md#hd-presentation) · [Record](docs/DEVELOPMENT.md#beta-3-20261218b)

**Earlier update notes, 8 to 18 December 2026.** The dated notes that stood here (missile scorches, the recording sign and recordings that survive a pause, the remastered weapon effects and surface marks, the CRT default and the contributors' texture, projection and benchmark fixes, campaign editing, faster city drawing and the render thread, flight blur, shadows, the 32-bit build, the model transform and traffic density) are now in the [update archive](README-ARCHIVE-20261217.md), word for word.

**0.2.0 Beta 2 Debian installer.** Run `bash install-beta-2.sh` with the package and your complete PC OEM v1.19.2 image in the same folder. Add `gp1-remastered-sound.zip` for the optional remastered audio. After setup, launch the first game with `gpolice-play`. [Installer, settings and Beta 1 save migration](../gp2/tools/beta2/INSTALL.md)

An unofficial native Linux port of the 1997 PC game. The beta is for players who own the **PC OEM v1.19.2** edition and can test on a 64-bit Intel or AMD Linux desktop. The first installation builds the port from your copy of the game. After setup, playing takes one command.

The Beta 2 source now builds beside the [sequel](../gp2/README.md). The download instructions below apply to the packaged playtest.

## Work on the port

Start with the [contributor build guide](BUILDING.md) for dependencies, disc import, compilation and regression tests. The [documentation index](docs/README.md) covers the renderer, audio, controls, campaign, design and Windows portability. The [development ledger](docs/DEVELOPMENT.md) records feature changes and their validation. See [contribution instructions](../CONTRIBUTING.md) and [third-party notices](NOTICES.md).

## Get the beta

Open **Releases** on this repository. Choose the newest Linux playtest marked **Pre-release** and download the named **Linux installer ZIP** under **Assets**. For the Ubuntu and Linux Mint setup steps, required game edition and launch instructions, follow the [player installation guide](INSTALL.md).

## What to playtest

A short first session is enough to help. Start **New Mission**, check that the briefing and music play, try turning, firing and changing weapons, then pause and resume. Try your preferred bindings in **Options → Control Setup**. If you play further, reports about saving, continuing and transitions between missions are particularly welcome. The full campaign and the range of Linux hardware are still being tested.

## Report a bug

Sign in to GitHub and open **Issues → New issue → Playtest bug report**. Search for the same symptom first. Include the release tag, mission or menu, what you did, what you expected and what happened. For install failures, paste the failing command and its error. For a crash, the launcher prints a log location. Review the newest folder under `local/play-runs/` and remove personal paths before sharing excerpts. Keep original game files, disc images, prepared snapshots and core dumps off the issue tracker.

## Contribute

**Attract diagnostic log, 8 December.** A demo that ends in Mission Failed, or
does not return to the menu, can now be recorded. Fresh installs
already have `AttractLog = false` under `[Diagnostics]` in
`build/GPoliceNative.ini`; older files need the line added. Close the game,
change it to `AttractLog = true`, launch
normally and leave the menu idle until it happens again. Each demo writes an
`attract-…-demoN.log` (1–3 MB) beside `run.log` in the newest
`local/play-runs/` directory. Set the key back to `false` afterwards.
[What the log records and how to read it (reference)](docs/HISTORICAL-REFERENCES.md#ref-da981d3e2ca0)

You can confirm an issue on your hardware, improve the installation guide, or propose a fix for code in the repository. The [contribution guide](../CONTRIBUTING.md) explains how to choose a task, test a change and open a pull request.
