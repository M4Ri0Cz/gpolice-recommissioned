#!/usr/bin/env python3
"""Assemble the Debian source installer from the reviewed public export and approved runtime artwork."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
from zipfile import ZipFile, ZIP_STORED, ZIP_DEFLATED

HERE = Path(__file__).resolve().parent
GP2 = HERE.parents[1]
GP1 = GP2.parent / "gp1"
SHARED = GP2.parent / "shared"
PUBLIC = "7e4b016ae1d584af90a57e71b8d98b9707380bde"
PACKAGE = "gpolice-recommissioned_0.2.0-beta.2-1_all.deb"


def digest(path):
    with path.open("rb") as src:
        return hashlib.file_digest(src, "sha256").hexdigest()


def copy(source, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    if source.is_dir():
        shutil.copytree(source, dest, dirs_exist_ok=True, ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
    else:
        shutil.copy2(source, dest)


def export(repo, dest, temp):
    """Extract the package's source paths from the public commit; True if it has shared/."""
    # Since 17 December 2026 both games take their common code, SMAA included,
    # from the top-level shared/ folder, and G-Police builds from gp1/ and
    # shared/ alone. The pinned Beta 2 commit predates it: there SMAA is in each
    # game's third_party/ and the settings faces are in gp2/native/common.
    shared = subprocess.run(["git", "-C", repo, "cat-file", "-e", f"{PUBLIC}:shared"],
                            stderr=subprocess.DEVNULL).returncode == 0
    paths = ["gp1/" + name for name in ("CMakeLists.txt", "cmake", "disc-tables.sha256", "requirements.txt", "config",
             "scripts", "src", "tests", "evidence", "notices", "NOTICES.md", "assets/cockpit")]
    paths += ["gp2/" + name for name in ("CMakeLists.txt", "cmake", "host", "native", "verification",
              "play", "GPed", "pal_disc.py", "editor", "examples", "tools", "config")]
    paths += ["shared"] if shared else ["gp1/third_party/smaa", "gp2/third_party"]
    subprocess.run(["git", "-C", repo, "archive", "-o", temp, PUBLIC, *paths], check=True)
    with tarfile.open(temp) as tar:
        tar.extractall(dest, filter="data")
    return shared


def overlay_custom_maps(second):
    # The archived Beta 2 tree predates the combined map format. Stage the
    # matched editor, player and native display dependencies before applying
    # the existing Python 3.10 compatibility patch. Never package local caches.
    copy(GP1 / "scripts/play_native.py", second.parent / "gp1/scripts/play_native.py")
    for name in ("GPed", "play", "editor/style.css", "tools/install-app-shortcut.py",
                 "verification/gped-model-view.py", "verification/gped-qt.py", "verification/gped-map-library.py", "verification/gped-graphics.py", "config/GPoliceWOJ.ini", "examples/gped/relay-shift.gped", "examples/gped/blackout-run.gped",
                 "examples/gped/motorway-workshop.gped", "examples/gped/outer-beacon.gped", "verification/gped-custom-maps.py",
                 "verification/gped-blocks.py", "verification/gped-block-catalogue.py", "verification/gped-block-transfer.py",
                 "verification/gped-block-render.py", "verification/gped-block-parts.py",
                 "verification/gped-block-qt.py", "verification/gped-motorway.cpp", "verification/gped-block-cities.py",
                 "verification/evidence/gped-block-transfer-20261214.tsv",
                 "docs/GPED-BLOCKS.md", "docs/GPED.md", "docs/GPED-IMPLEMENTATION.md", "docs/GPED-COMMANDS.md"):
        copy(GP2 / name, second / name)
    modules = """
        actors asset_browser asset_thumbnails assets authoring build canvas catalogue condition_operands custom_browser custom_maps custom_ui
        desktop_io display_style districts elevation graphics graphics_ui gtk_assets gtk_views libraries map_library media
        block_library block_link block_mesh block_checks construction qt_blocks city_actions city_workshop qt_city
        model_view mission opcodes operands orbital pal_action_operands perspective play_debug playview preview_graphics
        preview_lighting private_display project qt_assets qt_common qt_dialogs qt_panels qt_play qt_studio qt_views
        qt_workspace qt_world qt_links qt_results qt_panes qt_commands qt_chrome qt_theme navigation camera_bounds qt_camera qt_camera_input precision qt_precision qt_handles placement qt_placement recovery script_tools shared_action_operands stock_events terrain tool_icons view_units view_colours
        wayland_play widgets window workspace
    """
    for module in modules.split():
        name = f"editor/{module}.py"
        copy(GP2 / name, second / name)
    with (second / "CMakeLists.txt").open("a") as cmake:
        cmake.write("\ninclude(native/mission/gped_preview.cmake)\n")
    sources = """
        mission_files.cpp mission_files.hpp scenario.cpp scenario.hpp session.cpp session.hpp
        campaign_storage.py mission_loading.py world_assets.py collision_assets.py gped_connections.hpp steering_assets.py main.cpp hud.cpp urban_hud.cpp render.hpp render.cpp
        bloom_catalog.cpp bloom_catalog.hpp bloom_catalog.inc bloom_catalog.py
        display_config.cpp display_config.hpp flight_motion.hpp frame_interpolation.cpp
        frame_interpolation.hpp frame_pacing.cpp frame_pacing.hpp frontend_blur.cpp
        frontend_blur.hpp graphics.cpp graphics.hpp gamma_assets.py gped_preview.cpp gped_preview.cmake graphics_menu.cpp graphics_menu.hpp
        graphics_page.cpp projected_shadow.hpp shadows.cpp shadows.hpp shutter_shader.hpp
        tests/display_config.cpp
    """
    for name in sources.split():
        copy(GP2 / "native/mission" / name, second / "native/mission" / name)


def copy_pc_profile(first):
    # The pinned source installer can have an older GP1 configuration reader.
    # Keep its template consistent with that reader and GPed's feature check.
    target = first / "config/GPoliceNative.ini"
    copy(GP1 / "config/GPoliceNative.ini", target)
    if '"Graphics","Effects"' not in (first / "src/config_schema.inc").read_text():
        lines = target.read_text().splitlines(keepends=True)
        for i, line in enumerate(lines):
            if line.partition("=")[0].strip() == "Effects":
                start = i
                while start and lines[start-1].startswith(";"):
                    start -= 1
                del lines[start:i+1]
                target.write_text("".join(lines))
                break


def build(args):
    out = args.output.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    if out.exists():
        raise ValueError("Choose a new release output folder")
    with tempfile.TemporaryDirectory(dir=out.parent) as scratch:
        work = Path(scratch)
        upload = work / "upload"
        upload.mkdir()
        deb = work / "deb"
        lib = deb / "usr/share/gpolice-recommissioned"
        tree = lib / "source"
        tree.mkdir(parents=True)
        exported_shared = export(args.public, tree, work / "public.tar")
        if not exported_shared:
            # The overlaid sequel sources below include the shared headers.
            copy(SHARED, tree / "shared")
        overlay_custom_maps(tree / "gp2")
        subprocess.run(["patch", "--batch", "--fuzz=0", "-s", "-p1", "-d", tree, "-i", HERE / "python310.patch"], check=True)
        first, second = tree / "gp1", tree / "gp2"
        for location in (lib, first / "scripts", second / "editor"):
            copy(HERE / "stream_hash.py", location / "stream_hash.py")
        for name in ("tools", "templates", "runtime/recomp32", "runtime/win32hle", "LICENSES", "LICENSE", "NOTICE"):
            copy(GP1 / "third_party/pcrecomp" / name, first / "third_party/pcrecomp" / name)
        history = GP1.parent / ".local/history/Beta publishing/installer"
        copy(history / "disc_source.py", lib / "disc_source.py")
        for name in ("assets/controllers", "assets/fonts/GPoliceMenuFonts.bin", "assets/fonts/ui", "assets/hud/GPoliceHUD.bin",
                     "assets/menus/GPoliceMenus.bin", "assets/monitor/GPoliceMonitor.bin", "assets/monitor/GPoliceMonitor.motion",
                     "assets/icons/gpolice-recomp.png", "assets/icons/gpolice-recomp.bmp"):
            copy(GP1 / name, first / name)
        copy_pc_profile(first)
        # The development checkout supplies the approved settings faces, where
        # the exported build reads them.
        faces = second / "native/common" if not exported_shared else None
        copy(SHARED / "SettingsFont.bin", (faces or tree / "shared") / "SettingsFont.bin")
        copy(GP1 / "src/SettingsTitles.bin", (faces or first / "src") / "SettingsTitles.bin")
        for name in ("native/mission/remaster_assets.py",
                     "native/mission/hud_emblems.cpp", "native/mission/main.cpp",
                     "assets/fonts", "assets/icons", "tools/release-ui.sha256"):
            copy(GP2 / name, second / name)
        copy(GP2 / "build/WOJMonitor.bin", lib / "WOJMonitor.bin")
        for line in (GP2 / "tools/release-ui.sha256").read_text().splitlines():
            expected, name = line.split()
            copy(GP2 / name, second / name)
            if digest(second / name) != expected:
                raise ValueError(f"Artwork checksum mismatch for {name}")
        for line in (HERE / "wheels.sha256").read_text().splitlines():
            expected, name = line.split()
            path = args.wheels / name
            if not path.exists():
                path = GP1.parent / ".local/toolchain/python-wheels" / name
            if digest(path) != expected:
                raise ValueError(f"Wheel checksum mismatch for {name}")
            copy(path, lib / "wheels" / name)
        # An empty bank list explicitly selects sound from the verified disc.
        (second / "assets/audio").mkdir()
        (second / "assets/audio/index.json").write_text('{"format":1,"disc":"SCES-01625","archives":{}}\n')
        pin_lines = (HERE.parent / "remastered-sound.sha256").read_text().splitlines()
        pins = {name: checksum for checksum, name in map(str.split, pin_lines)}
        sounds = {}
        for game, root in (("gp1", GP1), ("gp2", GP2)):
            filename = f"{game}-remastered-sound.zip"
            archive = upload / filename
            if args.sound_packs:
                copy(args.sound_packs / filename, archive)
            else:
                folder = root / "assets/audio"
                if game == "gp1":
                    names = [f"GP1Audio{i}.bin" for i in range(8)]
                else:
                    banks = json.loads((folder / "index.json").read_bytes())["archives"]
                    if len(banks) != 120 or any(digest(folder / n) != h for n, h in banks.items()):
                        raise ValueError("Incomplete sequel audio")
                    names = ["index.json", *sorted(banks)]
                with ZipFile(archive, "x") as z:
                    for name in names:
                        z.write(folder / name, name, compress_type=ZIP_STORED if name.endswith(".zip") else ZIP_DEFLATED)
            if digest(archive) != pins[filename]:
                raise ValueError(f"{filename} differs from the approved sound pack. Supply the original ZIPs with --sound-packs.")
            with ZipFile(archive) as z:
                sounds[game] = dict(file=filename, sha256=pins[filename], members=z.namelist())
        (lib / "sounds.json").write_text(json.dumps(sounds, indent=2))
        copy(HERE / "setup.py", lib / "setup.py")
        for name in ("gpolice-setup", "gpolice-play", "gpolice-woj", "gpolice-editor"):
            copy(HERE / "launcher", deb / "usr/bin" / name)
        for command,title,icon in (("gpolice-play","G-Police: Recommissioned","gp1/assets/icons/gpolice-recomp.png"),
                              ("gpolice-woj","G-Police: Weapons of Justice",None)):
            desktop = deb / "usr/share/applications" / (command + ".desktop")
            desktop.parent.mkdir(parents=True, exist_ok=True)
            desktop.write_text(f"[Desktop Entry]\nType=Application\nName={title}\nExec={command}\nIcon=" +
                               ("/usr/share/gpolice-recommissioned/source/" + icon if icon else "applications-games") +
                               "\nCategories=Game;\nTerminal=false\n")
        copy(HERE / "control", deb / "DEBIAN/control")
        copy(HERE / "INSTALL.md", deb / "usr/share/doc/gpolice-recommissioned/README.md")
        copy(first / "NOTICES.md", deb / "usr/share/doc/gpolice-recommissioned/copyright")
        for path in deb.rglob("*"):
            if not path.is_symlink():
                mode = path.stat().st_mode
                path.chmod(0o755 if path.is_dir() or mode & 0o111 else 0o644)
        subprocess.run(["dpkg-deb", "--root-owner-group", "-Zgzip", "-z4", "--build", deb, upload / PACKAGE], check=True)
        for name in ("install-beta-2.sh", "INSTALL.md"):
            copy(HERE / name, upload / name)
        files = sorted(upload.iterdir())
        (upload / "SHA256SUMS").write_text("".join(f"{digest(p)}  {p.name}\n" for p in files))
        upload.rename(out)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--public", required=True, type=Path)
    parser.add_argument("--wheels", required=True, type=Path)
    parser.add_argument("--sound-packs", type=Path, help="reuse the approved, version-independent sound ZIPs from this folder")
    parser.add_argument("output", type=Path)
    build(parser.parse_args())
