# Public source handoff

The [Windows S3 handoff](WINDOWS-S3.md) records the local PAL import and Win64 startup candidate for independent QA.

The local [Windows S2 handoff](WINDOWS-S2.md) records the Win64 player build, dependencies and independent QA scope.

The local [Windows I3 handoff](WINDOWS-I3-F9D396E.md) records the current GP2 campaign graph and the remaining Windows link gates.

<a id="presentation-20261226"></a>
**26 December 2026 · Presentation.** Both development branches include the artwork. Use the existing Beta 2 sound options. [Build and prepare](../README.md#build-the-native-player), check [the manifests](../../shared/PRESENTATION.md), then run `./GPed --check-install`. The old missing-artwork notes describe earlier revisions. [Checks](DEVELOPMENT.md#presentation-20261226). Further testing should cover other GPU drivers, audio devices and upgrades from user-modified installations.

<a id="source-20261226"></a>
**26 December 2026 · Combined editor and games.** Both `gped` and `beta-3` now contain the [tested source](DEVELOPMENT.md#source-20261226). Prepare [both game libraries](../README.md#prepare-your-game-libraries) and follow the [editor setup](GPED.md). Keep the two players, route checker and preview library from the same build. Repeat `./GPed --check-install` before testing Motorway workshop. Next check panel docking on a real desktop and F5 entry and return with both keyboard and controller.

**26 December 2026 — GP2-S1-QA-01 delta candidate.** The original S1 QA verdict
was FAIL for Unicode crash-log basename construction. The narrow correction
preserves the native config path and tests the actual production helper/backend
in Debug/Release, including exact ASCII/Unicode filenames and stderr fallback.
[Delta design and results](WINDOWS-PLATFORM.md#gp2-s1-qa-01--diagnostic-filename-correction).
Independent delta acceptance is pending; no S2 work or publication is authorized.

**26 December 2026 — Local Windows S1 candidate.** Platform contracts extend
QA-passed S0 in the same private worktree. See [Windows platform services](WINDOWS-PLATFORM.md)
for real tests, ownership and the S2 boundary. No native game executable or
campaign kit has been accepted; no publication is authorized.

**26 December 2026 — Historical local Windows S0 candidate.** Native-only x64 configure,
generated-input and graph checks are separate from a functioning Windows game.
See [current Windows preparation](WINDOWS.md); GPed, reference and S1 runtime
services are not ported. Nothing is published by this local handoff.

**18 December 2026, later · HD presentation with a fallback, the disc folder and a source tidy.** Build from the [source guide](../README.md#build-the-native-player) as before ([entry](DEVELOPMENT.md#beta-3-20261218b)). The new check `woj-presentation-check` needs no media: build it and run `build/woj-presentation-check` from `gp2/`; it reports 82 checks. A build from this repository has no `WOJMonitor.bin`, so **Menus → Recommissioned** is greyed out and the log has one `[presentation]` line saying so; that is expected. Check programs are now declared with `woj_check(NAME SOURCE)` in `CMakeLists.txt`. GPed reads G-Police's disc from `gp1/local/oem-disc` and falls back to the older checkout folder. Next: a person's look at the greyed rows in Graphics Setup, and the GPed reviews listed below.

**18 December 2026 · Missile scorches and GPed's tools.** Build from the [source guide](../README.md#build-the-native-player) as before ([entry](DEVELOPMENT.md#beta-3-20261218)). To check a change to the marks without media, build `woj-surface-marks-check` and run it with `--golden ../shared/marks-golden.txt` from `gp2/`; the golden file now has two missile masks. GPed's new tools are in the [handbook](GPED.md) and the [technical guide](GPED-IMPLEMENTATION.md), each under its date; `./GPed --check-install` and `./GPed --check MAP` check an installation and a map without opening a window. Next: a person's review of each GPed tool, a missile on a wall in flight, and the missile scorch timed.

**17 December 2026 · Shared folder, effects and marks.** Build from the [source guide](../README.md#build-the-native-player); the build now reads `../shared` as well as `../gp1` ([entry](DEVELOPMENT.md#shared-folder-20261217)). `[Graphics] Effects` defaults to Medium. To check a change to the effects or marks without media, build `woj-remaster-effects-check` and `woj-surface-marks-check` and run the second with `--golden ../shared/marks-golden.txt` from `gp2/`; regenerate the reference masks with `python3 tools/marks-design-figures.py --golden` only when the rules change on purpose. GPed's browsers are checked with [gped-model-view.py](../verification/gped-model-view.py). Next: play by a person at each level, Medium timed, and Medium on a driver that greys it out.

**14 December 2026 · GPed and Beta 3.** Build from the [source guide](../README.md#gped). The editor now owns **File → Custom maps…** and F5 starts embedded play. Update the [handbook](GPED.md) and [technical guide](GPED-IMPLEMENTATION.md) with each editor, installer or map change. Run the [Qt and GTK checks](GPED-IMPLEMENTATION.md#qt-regression) using your own media. The next release still needs a fresh installation and upgrade check, controller coverage and longer play on real displays.

**7 December 2026 · Debian release.** Build the package in the prepared release workspace using the pinned public source revision and approved runtime assets. Keep local disc images in the playtest folder. For the next build, exercise the installed desktop shortcut and first-use movie playback during the fresh-profile mission check. [Build procedure and release checks](../tools/beta2/README.md)

Build from the [contributor guide](../README.md) with your own European PAL disc. The settings body face and the code both games use live in the top-level `shared/` folder *(until 17 December 2026 the settings atlases were in `native/common/`)*; the first game keeps its title face in `gp1/src/`. Run the repository's font preparation once before configuring either game. Keep `gp1/`, `gp2/` and `shared/` together so the shared source and GPed library paths resolve.

To check a change to settings, build `woj-display-check` and run it with an absolute scratch directory, a private home and configuration. To check a map, use `./GPed --check` as described in the guide. Use your own prepared media for flight checks. The [development entry](DEVELOPMENT.md) records the scope of the public source verification.

The Beta 2 Linux package rehearsal passed on x86-64 and i686. For the release build, run the packager in the prepared release workspace and verify the extracted [package artwork](../README.md#beta-2-package-artwork).
The [installed-package check](../verification/gped-package.py) validates ZIP integrity, the artwork file list and hashes, GPed projects and the desktop launcher. Run it against the distribution ZIP with an unused absolute directory for `--output`.
