# Installing and running on Windows

There is **no public Windows installer or binary release** for this checkpoint.
Source archives do not contain a playable game. Follow [BUILDING](BUILDING.md)
with your own supported PC OEM v1.19.2 disc. Existing Linux installers and
GP2/GPed commands are not Windows tools.

After preparation/build, run from the repository root:

```powershell
& gp1/.venv/Scripts/python.exe gp1/scripts/play_windows.py
```

The helper uses `gp1/local/windows-profile`, with an independent INI, original
CFG and save overlay. It creates defaults only when missing, refuses a concurrently
locked profile and never imports saves from another installation. For another
campaign use `--profile gp1/local/another-profile`. Do not point it at your only
existing profile. Quit normally before backing up the entire profile; keep its
INI and overlay when rebuilding. Original game media is not the save destination.

New source profiles disable optional input-history/diagnostic recording and
remastered sound. Existing profiles are not rewritten. These are local first-run
choices; the upstream Linux template is preserved.

The source build requires its generated data and app-local DLLs; copying only the
EXE is insufficient. Original game art/sound and locally generated settings faces
are the source defaults. Optional remastered packs are not supplied. Source
launching needs Python; a separately prepared private native campaign package
is different and does not establish a public installer.

Use ASCII paths while the native non-codepage command-line limitation remains.
Report failures with source/build identity, hardware/driver and actual graphics
settings through this fork's compatibility template. Redact personal paths and
do not attach original data, translated code or saves. This is a beta with known
graphical artifacts. The accepted private build passed scoped campaign-entry,
gameplay and manual checks; all-mission completion and a broad hardware matrix
remain unverified. Contributor fonts differ from the accepted private binary.
See [validation](gp1/docs/WINDOWS-UPSTREAM1002.md).
