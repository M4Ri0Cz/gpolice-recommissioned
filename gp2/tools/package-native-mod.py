#!/usr/bin/env python3
"""Bundle the Linux players, GPed, importers and prepared presentation assets."""
import argparse
import hashlib
import json
from pathlib import Path
import tempfile
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

ROOT = Path(__file__).resolve().parents[1]


def write_release_artwork(archive):
    manifest_name = "tools/release-ui.sha256"
    manifest = (ROOT / manifest_name).read_bytes()
    for entry in manifest.decode("utf-8").splitlines():
        expected, member = entry.split(maxsplit=1)
        archive.write(ROOT / member, member, compress_type=ZIP_DEFLATED)
        with archive.open(member) as packed:
            digest = hashlib.sha256()
            for chunk in iter(lambda: packed.read(1024 * 1024), b""):
                digest.update(chunk)
        if digest.hexdigest() != expected:
            raise ValueError(f"Release artwork failed verification: {member}")
    archive.writestr(manifest_name, manifest, compress_type=ZIP_DEFLATED)


def runtime_files():
    for build in ("build", "build32"):
        yield ROOT / build / "woj-native-mission"
        yield ROOT / build / "WOJMonitor.bin"
        yield ROOT / build / "libgped-preview.so"
    for relative in ("play", "pal_disc.py", "config/GPoliceWOJ.ini", "docs/AUDIO-REMASTER.md"):
        yield ROOT / relative
    for relative in ("GPed", "editor/style.css", "README.md", "docs/GPED.md", "docs/GPED-IMPLEMENTATION.md", "docs/GPED-COMMANDS.md",
                     "docs/DEVELOPMENT.md", "docs/HANDOFF.md", "docs/MISSION-LOADING.md", "tools/install-app-shortcut.py", "tools/package-native-mod.py",
                     "tools/bundle-first-game-cockpit.py", "tools/import-hud-police-mark.py", "tools/import-loading-art.py",
                     "tools/import-loading-emblem.py", "tools/import-menu-art.py"):
        yield ROOT / relative
    yield from sorted((ROOT / "editor").glob("*.py"))
    yield from sorted((ROOT / "examples/gped").glob("*.gped"))
    for check in ("language","command-matrix","iteration","display","workspace","package","custom-maps","graphics","map-library","gate-watch","orbital-demo"):
        yield ROOT / "verification" / f"gped-{check}.py"
    for evidence in sorted((ROOT / "verification/evidence").glob("*-gped*.json")):
        if not evidence.name.endswith("-release.json"):
            yield evidence
    for source in sorted((ROOT / "native/mission").glob("*.py")):
        if not source.name.endswith("_verify.py") and source.name != "bloom_catalog.py":
            yield source
    for directory in ("cockpit", "fonts", "icons"):
        yield from sorted(path for path in (ROOT / "assets" / directory).rglob("*") if path.is_file())
    index = ROOT / "assets/audio/index.json"
    yield index
    archives = json.loads(index.read_bytes())["archives"]
    if len(archives) != 120:
        raise ValueError("Expected the complete English speech and effects pack")
    for name, digest in sorted(archives.items()):
        path = index.parent / name
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Audio archive failed verification: {name}")
        yield path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    dest = parser.parse_args().output.resolve()
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        staged = Path(tmp) / dest.name
        with ZipFile(staged, "x") as archive:
            write_release_artwork(archive)
            for path in runtime_files():
                compression = ZIP_STORED if path.suffix == ".zip" else ZIP_DEFLATED
                archive.write(path, str(path.relative_to(ROOT)), compress_type=compression)
            archive.writestr("START-HERE.txt",
                "G-Police: Weapons of Justice — Linux native player\n\n"
                "Extract the entire archive, including the hidden .local/ui folder, in a writable directory. "
                "That folder supplies the remastered menu scenes, loading portraits, emblem and dispatch animation. "
                "Run sha256sum -c tools/release-ui.sha256 from the extracted directory to verify them. "
                "Install Python 3 with Pillow, FFmpeg, "
                "SDL2 and OpenGL for the architecture you use. Set WOJ_CUE to the absolute path of your "
                "English PAL SCES-01625 CUE. Keep its matching BIN beside it.\n\n"
                "Open a terminal in the extracted directory and run ./play --menu "
                "(or ./play --32 --menu for i686). Choose New Game for the remastered briefing. "
                "See docs/AUDIO-REMASTER.md for controls and coverage.\n\n"
                "Both games are required to open and play custom maps in ./GPed. See docs/GPED.md for GTK dependencies, "
                "setting game libraries and testing maps. Once the files are in their final location, run "
                "python3 tools/install-app-shortcut.py to add GPed and the sequel to Applications > Games. "
                "Rerun after moving the folder. Add only GPed with --app gped.\n")
        staged.replace(dest)


if __name__ == "__main__":
    main()
