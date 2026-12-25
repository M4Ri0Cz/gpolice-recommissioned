#!/usr/bin/env python3
"""Verify the upload directory, Debian payload and optional sound ZIPs without installing on the host."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def checksum(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()



def check_map_install(setup, work):
    # No media, builds or real menu changes are needed for the choice matrix.
    require(not setup.editor_enabled(None, None), "PC-only default")
    require(not setup.editor_enabled(None, False), "PC-only without editor")
    require(setup.editor_enabled(True, None), "Both games default")
    require(setup.editor_enabled(True, True), "Explicit editor with both games")
    require(not setup.editor_enabled(True, False), "Both games without map tools")
    try:
        setup.editor_enabled(None, True)
    except ValueError as exc:
        require("both games" in str(exc), "Explain the missing prerequisite")
    else:
        raise ValueError("Accepted GPed with the sequel missing")
    destination = work / "private-data/gpolice-recommissioned"
    apps = destination.parent / "applications"
    source = destination / "current/gp2/assets/icons/gped.png"
    source.parent.mkdir(parents=True)
    source.write_bytes((Path(__file__).resolve().parents[1] / "assets/icons/gped.png").read_bytes())
    icon = destination.parent / "icons/hicolor/256x256/apps/gped.png"
    apps.mkdir(parents=True, exist_ok=True)
    old = apps / "gpolice-maps.desktop"
    old.write_text("[Desktop Entry]\nX-GPolice-Setup=true\n")
    for editor in (True, False):
        setup.register_editor(destination, editor)
        require(not old.exists(), "Standalone map shortcut survived setup")
        entry = apps / "gpolice-editor.desktop"
        require(entry.is_file()==editor, "Incorrect registration for GPed")
        if editor:
            lines = entry.read_text().splitlines()
            require("Exec=gpolice-editor %f" in lines, "Incorrect editor command")
            require("Icon="+str(icon) in lines and "StartupWMClass=gped" in lines, "GPed launcher icon")
            require(icon.read_bytes()==source.read_bytes(), "GPed desktop and window icons differ")
    custom = apps / "gpolice-editor.desktop"
    custom.write_text("Existing custom shortcut")
    setup.register_editor(destination, False)
    require(custom.read_text()=="Existing custom shortcut", "User shortcut changed")


def check_installer(lib, upload, media, work):
    spec = importlib.util.spec_from_file_location("beta_setup", lib / "setup.py")
    setup = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(setup)
    check_map_install(setup, work)
    source_pc, source_pal = setup.identify(media)
    require(source_pal and not setup.iso_image(source_pc), "Media test needs both complete raw discs")
    inputs = work / "Folder with spaces"
    inputs.mkdir()
    pc, pal = inputs / "first disc", inputs / "second disc.Iso"
    pc.symlink_to(source_pc)
    pal.symlink_to(source_pal)
    expected = (pc, pal)
    require(setup.identify(inputs) == expected, "Renamed raw images with no CUE")
    for cue in media.glob("*"):
        if cue.suffix.lower() == ".cue":
            (inputs / f"sheet {len(list(inputs.iterdir()))}.CUE").symlink_to(cue)
    require(setup.identify(inputs) == expected, "Renamed CUEs referring to stale filenames")
    def rejects(reason):
        try:
            setup.identify(inputs)
        except ValueError as error:
            require(reason in str(error), str(error))
        else:
            raise ValueError(f"Missing expected error: {reason}")
    pal.unlink()
    rejects("Missing matching European")
    for cue in inputs.glob("*.CUE"):
        cue.unlink()
    require(setup.identify(inputs) == (pc, None), "PC alone")
    duplicate = inputs / "copy"
    duplicate.symlink_to(source_pc)
    rejects("exactly one supported")
    duplicate.unlink()
    with source_pal.open("rb") as stream:
        duplicate.write_bytes(stream.read(4096))
    rejects("Unrecognised raw disc")
    duplicate.unlink()
    scratch = work / "scratch"
    scratch.mkdir()
    original = work / "PC data"
    setup.import_pc(pc, scratch, original)
    pc.unlink()
    iso = inputs / "archive with misleading suffix.BIN"
    subprocess.run(["genisoimage", "-quiet", "-iso-level", "3", "-o", iso, original], check=True)
    require(setup.identify(inputs) == (iso, None), "PC ISO with a BIN suffix")
    imported = work / "ISO data"
    setup.import_pc(iso, scratch, imported)
    require({p.name: checksum(p) for p in original.iterdir()} ==
            {p.name: checksum(p) for p in imported.iterdir()}, "Raw and ISO imports differ")
    manifest = json.loads((lib / "sounds.json").read_text())
    for games in ((), ("gp1",), ("gp2",), ("gp1", "gp2")):
        for game, item in manifest.items():
            pack = inputs / item["file"]
            pack.unlink(missing_ok=True)
            if game in games:
                pack.symlink_to(upload / pack.name)
        with tempfile.TemporaryDirectory(dir=work) as temp:
            version = Path(temp)
            require(setup.sound_packs(inputs, version) == {g: g in games for g in manifest}, "Pack selection")
            for game, item in manifest.items():
                installed = version / game / "assets/audio"
                expected_names = set(item["members"]) if game in games else set()
                require({p.name for p in installed.glob("*")} == expected_names, "Installed audio inventory")
    bad = inputs / manifest["gp1"]["file"]
    bad.unlink()
    bad.write_bytes(b"damaged archive")
    try:
        setup.sound_packs(inputs, work)
    except ValueError as error:
        require("Incorrect SHA-256" in str(error), str(error))
    else:
        raise ValueError("Accepted damaged sound pack")
    print("Renamed raw images, stale CUEs, ISO import, invalid media, four sound combinations and corrupt ZIP passed")


def verify(upload, media=None):
    package, = upload.glob("*.deb")
    expected = {"INSTALL.md", "SHA256SUMS", package.name, "install-beta-2.sh",
                "gp1-remastered-sound.zip", "gp2-remastered-sound.zip"}
    require({p.name for p in upload.iterdir()} == expected, "Unexpected or missing release file")
    sums = (upload / "SHA256SUMS").read_text().splitlines()
    require({line.split(maxsplit=1)[1] for line in sums} == expected - {"SHA256SUMS"}, "Incomplete checksums")
    subprocess.run(["sha256sum", "-c", "SHA256SUMS"], cwd=upload, check=True)
    for key, value in (("Package", "gpolice-recommissioned"), ("Version", "0.2.0~beta.2-1"), ("Architecture", "all")):
        actual = subprocess.check_output(["dpkg-deb", "-f", package, key], text=True).strip()
        require(actual == value, f"Incorrect Debian {key}")
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        subprocess.run(["dpkg-deb", "-x", package, root], check=True)
        lib = root / "usr/share/gpolice-recommissioned"
        version = subprocess.check_output([sys.executable, "-B", lib / "setup.py", "--version"], text=True).strip()
        require(version == "0.2.0-beta.2", "Setup version")
        require(package.name == f"gpolice-recommissioned_{version}-1_all.deb", "Release filename")
        require(package.name in (upload / "install-beta-2.sh").read_text(), "Script package selection")
        source = lib / "source"
        second = source / "gp2"
        expected_icon = Path(__file__).resolve().parents[1] / "assets/icons/gped.png"
        require(checksum(second/"assets/icons/gped.png")==checksum(expected_icon), "Stale GPed icon in package")
        require(not (root/"usr/bin/gpolice-maps").exists(), "Retired map launcher")
        require(not (root/"usr/share/applications/gpolice-maps.desktop").exists(), "Retired shortcut")
        for name in ("gpolice-editor",):
            require((root/"usr/bin"/name).is_file(), f"Missing {name}")
            require(not (root/"usr/share/applications"/(name+".desktop")).exists(),
                    "Map shortcuts must follow per-user setup")
        for name in ("native/mission/gped_preview.cpp", "native/mission/gped_preview.cmake",
                     "editor/graphics.py", "editor/graphics_ui.py", "editor/preview_graphics.py", "editor/custom_maps.py", "editor/custom_browser.py", "editor/custom_ui.py",
                     "editor/catalogue.py", "examples/gped/relay-shift.gped", "examples/gped/outer-beacon.gped"):
            require((second/name).is_file(), f"Missing map component {name}")
        entries = [p for p in root.rglob("*") if p.is_file()]
        for p in entries:
            require(not (set(p.parts) & {".git", "__pycache__", "play-saves", "play-runs", "oem-disc", "data-view-v2"}), str(p))
            require(p.suffix.lower() not in {".iso", ".cue", ".exe", ".rdt", ".rdi", ".mpg", ".gpn", ".sav", ".wojsave"}, str(p))
            require(p.name not in ("woj-native-mission", "gpolice-native") and not p.name.startswith("recomp_00"), str(p))
        ui = second / "tools/release-ui.sha256"
        artwork = {line.split(maxsplit=1)[1] for line in ui.read_text().splitlines()}
        require({str(p.relative_to(second)) for p in (second / ".local").rglob("*") if p.is_file()} == artwork and len(artwork) == 12, "Artwork inventory")
        subprocess.run(["sha256sum", "-c", ui], cwd=second, check=True)
        require(not (source / "gp1/assets/audio").exists(), "GP1 sound in main package")
        require(json.loads((second / "assets/audio/index.json").read_bytes())["archives"] == {}, "Default sound selection")
        require(not list((second / "assets/audio").glob("*.zip")), "GP2 sound in main package")
        sounds = json.loads((lib / "sounds.json").read_text())
        require(set(sounds) == {"gp1", "gp2"}, "Both optional ZIPs must be declared")
        for game, item in sounds.items():
            require(item["file"] == f"{game}-remastered-sound.zip", f"{game} sound filename")
            archive = upload / item["file"]
            require(checksum(archive) == item["sha256"], f"{game} installer sound checksum")
            with ZipFile(archive) as z:
                require(sorted(z.namelist()) == sorted(item["members"]), f"{game} sound inventory")
                require(z.testzip() is None, f"{game} sound CRC")
        if media:
            check_installer(lib, upload, media, root)
        print(f"{len(entries)} Debian payload files, 12 artwork hashes, both optional sound archives and upload inventory passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upload", type=Path)
    parser.add_argument("--media", type=Path, help="exercise setup with the two original raw discs and their CUE sheets")
    args = parser.parse_args()
    verify(args.upload.resolve(), args.media.resolve() if args.media else None)
