# Scope of the contributor repository

The source tree includes the native implementation, full developer CMake targets, regression sources, disc importer, recompilation integrations, framework patches, maintained launcher, Linux installer tools and third-party notices. The contributor build uses the [animated CRT and replacement menus](../BUILDING.md#menu-artwork-and-crt) with the original HUD. The player installer is a separate release download.

The [documentation index](README.md), [native baseline](NATIVE-BASELINE.md), [development history](DEVELOPMENT.md), [historical project README](../PORT-HISTORY.md), art guides under `assets/` and [Windows notes](WINDOWS-PORT-NOTES.md) are included. The monitor research document retains its original layout under `assets/monitor/`. The [font-design directory](font-design/) contains the text notes from the eight font source archives. The [design reviews](design-reviews/) preserve the written captions and review material from the HTML galleries. The [menu masters and layers](../assets/menus/README.md) and [monitor still and video loop](../assets/monitor/README.md) are project artwork. Gallery screenshots and optional font binaries remain separate.

Historical hardware measurements and commands describe the named port revisions and machines. Private filesystem and network-share identifiers were replaced in the public copies. The [reference inventory](HISTORICAL-REFERENCES.md) identifies separately held attachments and historical machine evidence. Its public measurement extracts retain selected test and performance fields. Raw user sessions, saves, captures, transcribed chats, original game files, and the development repository’s Git history remain with the maintainer.

A developer regenerates the original-derived C, startup snapshot, mesh and lighting tables, operand bytes, test textures and startup configuration from a verified local disc. These files are ignored by Git. Keep generated presentation packs, optional HD font and HUD packs and historical captures outside commits. New changes to the code you control should follow the [contribution guide](../../CONTRIBUTING.md) and [documentation policy](DOCUMENTATION.md).

## Verification on 8 November 2026

On x86-64 Linux Mint 22.2, two fresh build directories imported the supported OEM BIN and rebuilt the native executable. The bootstrap used a local copy of the pinned upstream Git revision and a cache of the three pinned Python wheels. Local disc generation reproduced the startup configuration, both texture fixtures and all renderer operand bytes used by the integration. All six compiled graphics tables matched the development hashes.

The quick CTest group in BUILDING.md passed with GCC 13.3 in RelWithDebInfo and Debug. Four control/settings migration checks and nine installer checks also passed. The developer project registered 124 CTests, including six marked disabled on this original-art checkout. The rest of the CTest suite and a campaign playthrough were outside this packaging check.

Both native builds reached the front end on a private X11 display using the original menu and HUD settings. Both produced samples on an isolated audio sink. The source checkout also produced a player installer ZIP. A fresh Git staging check included all 770 distributed files and excluded the local disc, generated headers, executable, saves and build tree.
