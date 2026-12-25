# G-Police Recommissioned · Linux 0.2.0 Beta 2

Download the Debian package and `install-beta-2.sh` into the same folder. The optional sound downloads are `gp1-remastered-sound.zip` and `gp2-remastered-sound.zip`. Keep either or both zipped alongside the installer. The same files can be reused by later builds that use these sound packs. If you have the earlier Beta 2 ZIPs, rename them to these names. Each game uses its original disc audio if its ZIP is absent.

Place your **G-Police PC OEM v1.19.2** complete single BIN or ISO in this folder. An ISO must contain the ten CD music tracks or have their named WAV or DA files beside it (or in an audio subfolder). Other PC editions have different executables. For **Weapons of Justice** also place the English European PAL **SCES-01625** single BIN here. Setup identifies both raw images and the supported PC ISO by their contents. The images can have any filename or extension. CUE sheets are optional for these complete single-file dumps, even if the sheets still name the original files. The PC resources supply the completed Havoc cockpit. G-Police can be installed with the PC disc alone.

From a terminal in the download folder run:

```sh
bash install-beta-2.sh
```

Use your normal desktop account. The script requests administrator access for APT to install the package, compilers and system dependencies, then imports and builds under your account. The build uses the bundled Python wheels. APT needs access to your distribution's repositories for missing packages. Allow several GB of free disk space and time for the first build. The package builds native code for amd64 or i386 on an x86 Debian-family system with Python 3.10 or newer and CMake 3.20 or newer. Use a distribution that provides these packages for your installed architecture. To use more compiler jobs pass, for example, `--jobs 4`. If an earlier install stopped in `hud_emblems.cpp` on FreeType 2.14, run this installer again with your discs. Package revision 1 includes the fix. If you installed the .deb in a graphical package manager, run `gpolice-setup .` in the download folder to import the discs.

Launch **G-Police: Recommissioned** with `gpolice-play` or **G-Police: Weapons of Justice** with `gpolice-woj`. Both games enable **GPed** (`gpolice-editor`). Use `--editor` to require both, or `--without-editor` for campaigns only. Rerun setup with both discs to change that choice.

For the development version, install the [Qt packages](../../docs/GPED.md#starting-the-development-editor) to use the Qt workspace. The editor also supports GTK 3.

In GPed choose **File → Custom maps… → Open and play**, or open a shared `.gped` file with Ctrl+O and press F5. Set **Settings → Graphics…** before launching. The library defaults to `~/.local/share/gpolice-recommissioned/Custom Maps`. The editor stores preferences under `~/.config/gped`. The installed user guide is in `current/gp2/docs/GPED.md` under the installation folder.

Use the games' Options menus for controls, graphics and sound. The twelve sequel artwork files, including the loading portraits and emblem, are in the main package.

Setup keeps its builds under `${XDG_DATA_HOME:-$HOME/.local/share}/gpolice-recommissioned`. The first game's settings and saves live in `GPoliceNative.ini` and `saves/` there. The sequel uses `~/.config/gpolice-woj/GPoliceWOJ.ini` by default and its normal per-user save directory. To carry a Beta 1 campaign forward, quit both games, back up your saves, then copy the contents of the old installation’s `local/play-saves/` into the new `saves/` before your first Beta 2 session. Keep the original copy. To reconfigure the optional sounds, place or remove the corresponding ZIP and rerun setup with your discs. A failed setup leaves the active installation available. Earlier build directories are retained so running players can finish. Remove an obsolete build only after exiting the games and checking where `current` points. APT removal leaves per-user games, settings and saves in place.

To verify downloaded files, use `sha256sum --ignore-missing -c SHA256SUMS` from the download folder and check for an OK line for every file you downloaded. This is an unofficial fan port. Supply your own supported retail discs.

For playtest reports, include 0.2.0 Beta 2, your distribution and architecture, GPU and driver, which game and optional sound pack you used, and the steps to reproduce the issue.
