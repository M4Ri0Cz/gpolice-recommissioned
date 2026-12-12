# Install G-Police: Recommissioned on Linux

**Windows fork:** see [Windows installation/running status](../INSTALL.md). The installers and platform instructions below are for Linux.

These steps cover **Ubuntu and Linux Mint on x86-64 Intel or AMD PCs**. The port previously ran on Ubuntu 26.04.1 LTS. The current beta has been tested on Linux Mint 22.2, and a fresh Ubuntu playtest of this revision is welcome.

You need Python 3.11 or later, a graphics driver with OpenGL 3.3 core support, access to system packages if dependencies are missing, and your own **G-Police PC OEM v1.19.2** disc or supported disc image. Allow several GB of free disk space and time for a one-time compilation. The PlayStation discs, *Weapons of Justice*, and other PC executable revisions are outside its supported inputs.

## Install the release

1. Open **Releases** on the GitHub project page. Under **Assets**, download the named **Linux installer ZIP** and its `SHA256SUMS` if provided. Extract the ZIP to a folder you can write to. Keep `install-linux.sh` and `GPoliceRecommissioned.data` together.
2. Place your PC game disc image in that folder or insert the original CD. Open a terminal in the folder containing the script and run this command.

```sh
bash install-linux.sh
```

3. Setup checks the required tools. On Ubuntu and Mint it shows the exact package commands and asks before installing missing dependencies. **Step 1 of 2** searches the folder and optical drives for your game and prints the selected source. You can also enter a path yourself.
4. **Step 2 of 2** offers **/Games/G-Police**. Press **Enter** to accept, **C** for a custom folder, or **Q** to cancel. A custom path such as `~/Games/G-Police` works under your account. If the default directory needs creating under `/`, sudo may ask for your password. Run the script as your regular user.
5. Leave the terminal open while the game is compiled locally. The installer prints the setup log location and checks the finished installation. Once installed, start **G-Police: Recommissioned** from the Games menu or run **Play-G-Police.sh** in the installation folder. Use **New Mission** to start and **Options → Control Setup** for bindings.

For a dependency check only, run `bash install-linux.sh --check`. To check the physical CD tools as well, run `bash install-linux.sh --check --source /dev/sr0`. Both commands leave system packages alone. Setup checks Python 3.11+ with working venv/pip, CMake 3.20+, the native C toolchain, SDL2 and SDL2_ttf, the OpenGL library, and the disc and shell utilities. The Python libraries for rebuilding the game come in the download. The game tests your graphics driver and audio device when you launch it.

To specify both paths and skip the two selection prompts, use:

```sh
bash install-linux.sh --source "/path/to/your/G-Police.cue" --target "$HOME/Games/G-Police"
```

## Which disc files work?

- **BIN/CUE or raw BIN.** Keep the CUE and its referenced BIN together. This beta recognises the supported single raw image by SHA-256 (`2bbc5f99e7ceff62a1450d5fae557af620b98e697179251af36440c2938b654b`). It extracts the data and the ten original CD music tracks automatically.
- **Physical PC CD.** Leave it in the drive during import. You can specify `--source /dev/sr0`. Physical drive compatibility still needs playtester confirmation.
- **ISO or extracted CD folder.** Include the ten original stereo 44,100 Hz, 16-bit PCM tracks of the original lengths. Put the named WAV files beside the ISO, inside the extracted folder, or in an `audio` subfolder there. The tracks in order are MENU, NUMISUC, NUFAIL, SPACE, M1PAT, FIGHT, M1COM, WARPAT, STEALTH and STELTH2. Existing PCM WAVs with the original `.DA` names also work. A data-only ISO by itself lacks the CD music.
- The supported `GPOLICE.EXE` has SHA-256 `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`. An unsupported edition is skipped during discovery.

## Playing again or uninstalling

From a terminal in the installed game directory:

```sh
./Play-G-Police.sh
```

The launcher lets SDL select the display backend. If the window fails to open, try `./Play-G-Police.sh --video wayland` in a Wayland session or `./Play-G-Police.sh --video x11` with X11 or XWayland. To uninstall, run `bash uninstall-gpolice.sh` there. Confirm removal and press Enter at the separate save-deletion prompt to keep your saves and settings.

## Saves, updates and bug reports

- **Back up progress.** With the game closed, copy the entire `local/play-saves/` folder, including hidden files. Your native graphics and control settings are in `GPoliceNative.ini` in the installation folder. Keep both before updating or removing the game. You can reinstall into the same recognised game folder after closing the game. The installer keeps your INI and campaign.
- **Missing assets or music.** Check that all original resources, campaign movies and extracted audio are present. The launcher's `--check` tests a subset of filenames. It cannot verify the contents of every movie or music track.
- **Failure during installation.** Open **Issues → New issue → Playtest bug report**. Give the tag from Releases, the step number and the last error lines. During compilation, the full log is in `.gpolice/setup.log` under the target folder. For a rejected edition, the executable hash is sufficient.
- **Compiler killed for lack of memory.** Run `GP_BUILD_JOBS=1 bash install-linux.sh` and select the same folder. This compiles one file at a time. If temporary storage fills up, point `TMPDIR` at an existing writable folder with several GB free.
- **Crash during play.** Open the most recent folder in `local/play-runs/`. Start with `crash-summary.txt` if present. `run.log`, `crash.txt` and `result.json` can identify the build and the failure. Review excerpts for usernames and personal paths. Include those excerpts, your Linux distribution and version, GPU, driver, mission and steps in the report. Keep disc files and memory dumps private.
