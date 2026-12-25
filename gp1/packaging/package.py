#!/usr/bin/env python3
"""Assemble the local Linux installer pair from a checked-out native beta."""
import argparse
from configparser import ConfigParser
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("checkout", type=Path)
parser.add_argument("wheels", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--zip", dest="zip_path", type=Path, help="Write the player ZIP and SHA256SUMS in a release directory")
parser.add_argument("--remastered-assets", type=Path, help="Directory of separately supplied, approved presentation packs")
args = parser.parse_args()
root = args.checkout.resolve()
output = args.output.resolve()
output.mkdir(parents=True, exist_ok=True)
tables = ["src/render/shadows/models.h", "src/render/shadows/vehicle_sources.c",
          "src/render/bloom_catalog.h", "src/render/bloom_plain_catalog.h",
          "src/render/bloom_gamma_catalog.h", "src/render/smoke_catalog.h"]
assets = ["controllers/LICENSE", "controllers/gamecontrollerdb.txt", "menus/GPoliceMenus.bin",
          "hud/GPoliceHUD.bin", "fonts/GPoliceMenuFonts.bin", "monitor/GPoliceMonitor.bin",
          "fonts/ui/GraphicsInterface.bin", "fonts/ui/GPoliceMenuReconstruction-Regular.ttf",
          "fonts/ui/GPInterfaceCondensed-Regular.ttf"]

with tempfile.TemporaryDirectory(prefix="gpolice-package-") as temp:
    stage = Path(temp) / "source"
    def copy(source, dest):
        target = stage / dest
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)

    files = subprocess.check_output(["git", "-C", root, "ls-files", "-z", "--", "src", "config", "third_party/smaa", "patches"]).decode().split("\0")
    for name in filter(None, files):
        if name not in tables:
            copy(root / name, name)
    copy(root / "disc-tables.sha256", "disc-tables.sha256")
    copy(HERE / "runtime-CMakeLists.txt", "CMakeLists.txt")
    # System SDL headers on both supported distributions.
    cmake = stage / "CMakeLists.txt"
    s = cmake.read_text().replace('"${CMAKE_CURRENT_SOURCE_DIR}/local/sdk/usr/include/SDL2"', '"/usr/include/SDL2"')
    cmake.write_text(s)
    for name in ["requirements.txt", "evidence/pcrecomp-commit.txt"]:
        copy(root / name, name)
    scripts = {"dev_disc_inputs.py", "player_models.py", "import_disc.py", "lift.sh", "play_native.py", "prepare.py", "import_mod_controls.py", "import_mod_settings.py",
               "private_audio.py", "silent-pipewire.conf", "export_vehicle_shadows.py", "bloom_resources.py", "bloom_selection.py",
               "catalog_bloom.py", "catalog_bloom_gamma.py", "catalog_smoke.py"}
    scripts.update(re.findall(r'scripts/([\w.-]+\.py)', (root / "scripts/lift.sh").read_text()))
    for script in scripts:
        copy(root / "scripts" / script, "scripts/" + script)
    for name in assets[:2]:
        copy(root / "assets" / name, "assets/" + name)
    if args.remastered_assets:
        for name in assets[2:]:
            copy(args.remastered_assets / name, "assets/" + name)
        ini = stage / "config/GPoliceNative.ini"
        text = ini.read_text()
        settings = ConfigParser(interpolation=None)
        settings.optionxform = str
        settings.read_string(text)
        settings.set("Frontend", "Style", "recommissioned")
        settings.set("HUD", "Style", "hd")
        with ini.open("w") as output_ini:
            settings.write(output_ini)
    for script in ("build_game.sh", "linux_install.py", "disc_source.py"):
        copy(HERE / script, "scripts/" + script)
    upstream = root / "third_party/pcrecomp"
    pin = (root / "evidence/pcrecomp-commit.txt").read_text().strip()
    if subprocess.check_output(["git", "-C", upstream, "rev-parse", "HEAD"], text=True).strip() != pin:
        raise ValueError("Incorrect framework revision")
    subprocess.run(["python3", root / "scripts/verify_patches.py"], check=True, stdout=subprocess.DEVNULL)
    for folder in ("tools", "templates", "runtime/recomp32", "runtime/win32hle", "LICENSES"):
        for file in sorted((upstream / folder).rglob("*")):
            if file.is_file() and "__pycache__" not in file.parts:
                copy(file, file.relative_to(root))
    for name in ("LICENSE", "NOTICE"):
        copy(upstream / name, (upstream / name).relative_to(root))
    for spec in (root / "requirements.txt").read_text().splitlines():
        name, version = spec.split("==")
        wheel, = args.wheels.glob(f"{name}-{version}-*.whl")
        copy(wheel, "wheels/" + wheel.name)
    # Only the selected port files are archived. Disc imports, translated C,
    # compiled game, .git, saves, logs and developer configurations stay local.
    archive = Path(temp) / "GPoliceRecommissioned.data"
    subprocess.run(["tar", "--sort=name", "--mtime=@0", "--owner=0", "--group=0", "--numeric-owner",
                    "-czf", archive, "-C", stage, "."], check=True)
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    wrapper = (HERE / "install-linux.sh.in").read_text()
    assert wrapper.count("@PAYLOAD_SHA256@") == 1
    for name in ("GPoliceRecommissioned.data", "install-linux.sh"):
        with tempfile.NamedTemporaryFile(dir=output, delete=False) as tmp:
            path = Path(tmp.name)
            if name.endswith(".data"):
                with archive.open("rb") as f:
                    shutil.copyfileobj(f, tmp)
            else:
                tmp.write(wrapper.replace("@PAYLOAD_SHA256@", digest).encode())
        path.chmod(0o644 if name.endswith(".data") else 0o755)
        path.replace(output / name)
    print(f"{output} ({archive.stat().st_size:,} payload bytes, SHA-256 {digest})")
    shutil.copyfile(HERE / "README.txt", output / "README.txt")
    if args.zip_path:
        destination = args.zip_path.resolve()
        destination.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=destination.parent) as work:
            zipped = Path(work) / destination.name
            with zipfile.ZipFile(zipped, "w") as player_zip:
                for name, mode in (("README.txt", 0o644), ("install-linux.sh", 0o755), ("GPoliceRecommissioned.data", 0o644)):
                    info = zipfile.ZipInfo(name)
                    info.create_system = 3
                    info.external_attr = (0o100000 | mode) << 16
                    player_zip.writestr(info, (output / name).read_bytes())
            checksum = hashlib.sha256(zipped.read_bytes()).hexdigest()
            sums = Path(work) / "SHA256SUMS"
            sums.write_text(f"{checksum}  {destination.name}\n")
            zipped.replace(destination)
            sums.replace(destination.parent / "SHA256SUMS")
        print(f"{destination} (SHA-256 {checksum})")
