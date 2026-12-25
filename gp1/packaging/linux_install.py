#!/usr/bin/env python3
"""Install the native Linux beta using the player's original PC disc."""
import argparse
import contextlib
import fcntl
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import tempfile

from disc_source import choose_source

DEFAULT = Path("/Games/G-Police")
TITLE = "G-Police: Recommissioned"
MARKER = "G-Police: Recommissioned Linux installation v1\n"
BUNDLE = Path(__file__).resolve().parents[1]
PLAY = '''#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
exec 9<"$root"
flock -sn 9 || { echo 'Setup is in progress.' >&2; exit 1; }
exec python3 "$root/.gpolice/current/scripts/play_native.py" --config "$root/GPoliceNative.ini" --saves "$root/local/play-saves" "$@"
'''
UNINSTALL = '''#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
exec python3 "$root/.gpolice/current/scripts/linux_install.py" uninstall "$root"
'''


def entered_path(text):
    value = text.strip()
    if len(value) >= 2 and value[0] == value[-1] and value[0] in "\"'":
        value = value[1:-1]
    if not value or any(ord(c) < 32 for c in value):
        raise ValueError("Enter a directory or file path.")
    path = Path(value).expanduser()
    if "\\" in value and not path.exists():
        words = shlex.split(value)
        if len(words) == 1:
            path = Path(words[0]).expanduser()
    return Path(os.path.abspath(path))


def inspect_target(path):
    if path == Path("/") or path == Path.home():
        raise ValueError("Choose a game folder inside that location.")
    if path.resolve() != path:
        raise ValueError("Choose a destination without symbolic links.")
    if path.exists():
        if not path.is_dir():
            raise ValueError("Choose a destination folder, not the disc image.")
        if any(path.iterdir()):
            state = path / ".gpolice"
            marker = state / "identity"
            if state.is_symlink() or marker.is_symlink() or not marker.is_file() or marker.read_text() != MARKER:
                raise ValueError("That folder contains other files. Choose a new or empty game folder, or an existing G-Police installation.")
        if not os.access(path, os.W_OK):
            raise ValueError("Choose a folder your account can write to.")
    return path


def choose_target(value):
    if value is not None:
        return inspect_target(entered_path(value))
    print("\nStep 2 of 2: choose where to INSTALL the game (a destination folder).")
    print("The original disc has already been selected. Do not enter the disc filename here.")
    while True:
        print("\nInstall or update " + TITLE + " at: " + str(DEFAULT))
        answer = input("Press Enter to continue here, C for a custom folder, or Q to cancel: ").strip()
        if answer.lower() in ("c", "custom"):
            answer = input("Game installation folder, for example ~/Games/G-Police (Q to cancel): ").strip()
        if answer.lower() in ("q", "n", "no"):
            raise SystemExit("Installation cancelled.")
        path = None
        try:
            path = entered_path(answer) if answer.lower() not in ("", "yes", "y") else DEFAULT
            return inspect_target(path)
        except (OSError, ValueError) as error:
            print(error)
            if path and path.is_dir() and path.resolve() == path and not (path / ".gpolice").exists():
                child = path / "G-Police"
                print("Use a separate game folder inside it: " + str(child))
                choice = input("Press Enter to use this subfolder, C to choose another folder, or Q to cancel: ").strip().lower()
                if choice == "q":
                    raise SystemExit("Installation cancelled.")
                if not choice:
                    try:
                        return inspect_target(child)
                    except (OSError, ValueError) as error:
                        print(error)


def create_destination(path):
    if path.is_dir():
        return
    try:
        path.mkdir(parents=True, mode=0o700)
        return
    except PermissionError:
        if path != DEFAULT:
            raise ValueError("Your account cannot create that folder. Choose a writable custom destination.")
    # Only the exact default may need elevated creation. Never change ownership
    # of an existing directory or grant write access to /Games itself.
    games = DEFAULT.parent
    print("Administrator access is needed to create /Games/G-Police for your account.")
    if not shutil.which("sudo"):
        raise ValueError("Choose a writable custom path or ask your administrator to create the default folder.")
    if games.is_symlink() or (games.exists() and (not games.is_dir() or games.stat().st_uid or games.stat().st_mode & 0o022)):
        raise ValueError("Choose a writable custom path or have your administrator prepare /Games/G-Police.")
    if not games.exists():
        subprocess.run(["sudo", "mkdir", "-m", "755", "--", games], check=True)
    subprocess.run(["sudo", "mkdir", "-m", "700", "--", DEFAULT], check=True)
    subprocess.run(["sudo", "chown", "--", f"{os.getuid()}:{os.getgid()}", DEFAULT], check=True)


@contextlib.contextmanager
def exclusive(root):
    fd = os.open(root, os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise ValueError("Close the game or other installer for this folder and try again.") from None
        yield
    finally:
        os.close(fd)


def desktop(root):
    launcher = str(root / "Play-G-Police.sh")
    escaped = "".join("\\" + c if c in '\\"$`' else c for c in launcher)
    escaped = escaped.replace("\\", "\\\\").replace("%", "%%")
    text = (f"[Desktop Entry]\nType=Application\nName={TITLE}\n"
            f'Exec="{escaped}"\nIcon=applications-games\nTerminal=false\nCategories=Game;\n')
    directory = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share") / "applications"
    return directory / "gpolice-recommissioned-beta.desktop", text


def ensure_text(path, contents, mode):
    if path.is_symlink():
        raise ValueError("Unexpected symbolic link: " + str(path))
    if path.exists():
        if path.read_text() != contents:
            raise ValueError("Existing file belongs to another installation or was modified: " + str(path))
        return
    with path.open("x") as stream:
        stream.write(contents)
    path.chmod(mode)


def active_release(state):
    link = state / "current"
    if not link.is_symlink():
        if link.exists():
            raise ValueError("Unrecognised installed runtime.")
        return None
    name = os.readlink(link)
    if not re.fullmatch(r"runtime-[a-zA-Z0-9_-]+", name):
        raise ValueError("Unrecognised installed runtime link.")
    release = state / name
    if release.is_symlink() or not release.is_dir():
        raise ValueError("Missing installed runtime.")
    return release


def install(args):
    # The shell verifies and unpacks the source bundle into a private directory.
    scratch = BUNDLE.parent
    choose_source(args.source, args.media_dir, scratch, entered_path)
    media = scratch / "disc"
    root = choose_target(args.target)
    create_destination(root)
    with exclusive(root):
        inspect_target(root)
        state = root / ".gpolice"
        state.mkdir(mode=0o700, exist_ok=True)
        ensure_text(state / "identity", MARKER, 0o600)
        old = active_release(state)
        for path in (root / "local", root / "local/play-saves", root / "local/play-runs",
                     root / "GPoliceNative.ini", state / "setup.log"):
            if path.is_symlink():
                raise ValueError("Unexpected symbolic link: " + str(path))
        print(("Updating " if old else "Installing ") + TITLE + " in " + str(root), flush=True)
        logpath = state / "setup.log"
        print("Building from your disc. This can take a while. Progress: " + str(logpath), flush=True)
        with logpath.open("w") as log:
            build = subprocess.run(["bash", BUNDLE / "scripts/build_game.sh", media], cwd=BUNDLE,
                                   stdout=log, stderr=subprocess.STDOUT)
        if build.returncode:
            raise ValueError("Build failed. See " + str(logpath))
        release = Path(tempfile.mkdtemp(prefix="runtime-", dir=state))
        try:
            (release / "build").mkdir()
            (release / "local").mkdir()
            (release / "scripts").mkdir()
            shutil.copy2(BUNDLE / "build/gpolice-native", release / "build/gpolice-native")
            shutil.copytree(BUNDLE / "assets", release / "assets")
            shutil.copytree(BUNDLE / "config", release / "config")
            shutil.copy2(BUNDLE / "local/original-v2.gpn", release / "local/original-v2.gpn")
            for script in ("play_native.py", "import_mod_controls.py", "import_mod_settings.py", "private_audio.py", "silent-pipewire.conf",
                           "linux_install.py", "disc_source.py", "import_disc.py"):
                shutil.copy2(BUNDLE / "scripts" / script, release / "scripts" / script)
            shutil.copytree(media, release / "local/data-view-v2", ignore=shutil.ignore_patterns("GPOLICE.EXE"))
            for name in ("play-saves", "play-runs"):
                directory = root / "local" / name
                directory.mkdir(parents=True, exist_ok=True)
                (release / "local" / name).symlink_to(directory, target_is_directory=True)
            ini = root / "GPoliceNative.ini"
            if not ini.exists():
                with ini.open("xb") as dest:
                    dest.write((release / "config/GPoliceNative.ini").read_bytes())
            with logpath.open("a") as log:
                subprocess.run(["python3", release / "scripts/play_native.py", "--check", "--config", ini,
                                "--saves", root / "local/play-saves"], check=True, stdout=log, stderr=log)
            ensure_text(root / "Play-G-Police.sh", PLAY, 0o755)
            ensure_text(root / "uninstall-gpolice.sh", UNINSTALL, 0o755)
            with tempfile.TemporaryDirectory(dir=state) as temp:
                link = Path(temp) / "current"
                link.symlink_to(release.name)
                link.replace(state / "current")
        finally:
            if active_release(state) != release:
                shutil.rmtree(release)
        if old:
            shutil.rmtree(old)
        print("\n" + TITLE + " is installed.\nPlay: " + str(root / "Play-G-Police.sh"))
        print("Uninstall: bash " + shlex.quote(str(root / "uninstall-gpolice.sh")))
        entry, contents = desktop(root)
        try:
            entry.parent.mkdir(parents=True, exist_ok=True)
            ensure_text(entry, contents, 0o644)
            print("An application-menu entry was added.")
        except (OSError, ValueError):
            print("Use the Play script above. The application-menu entry could not be added.")


def uninstall(root):
    inspect_target(root)
    state = root / ".gpolice"
    with exclusive(root):
        current = active_release(state)
        if current is None or current != BUNDLE:
            raise ValueError("Run the uninstaller in the installed game folder.")
        if input(f"Uninstall {TITLE} from {root}? [y/N] ").strip().lower() not in ("y", "yes"):
            raise SystemExit("Cancelled.")
        erase = input("Delete saved games and your settings too? [y/N] ").strip().lower() in ("y", "yes")
        entry, contents = desktop(root)
        if not entry.is_symlink() and entry.is_file() and entry.read_text() == contents:
            entry.unlink()
        for name, contents in (("Play-G-Police.sh", PLAY), ("uninstall-gpolice.sh", UNINSTALL)):
            path = root / name
            if not path.is_symlink() and path.is_file() and path.read_text() == contents:
                path.unlink()
        (state / "current").unlink()
        shutil.rmtree(current)
        (state / "setup.log").unlink(missing_ok=True)
        local = root / "local"
        if not local.is_symlink():
            for directory in (["play-runs", "play-saves"] if erase else ["play-runs"]):
                path = local / directory
                if path.is_dir() and not path.is_symlink():
                    shutil.rmtree(path)
        if erase:
            (root / "GPoliceNative.ini").unlink(missing_ok=True)
            (state / "identity").unlink()
            for path in (local, state, root):
                if path.is_dir() and not path.is_symlink() and not any(path.iterdir()) and os.access(path.parent, os.W_OK):
                    path.rmdir()
        else:
            print("Saved games and settings kept in " + str(root))
        print("Uninstall complete. System packages were not removed.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    setup = commands.add_parser("install")
    setup.add_argument("--source")
    setup.add_argument("--target")
    setup.add_argument("--media-dir", type=Path, required=True)
    commands.add_parser("uninstall").add_argument("root", type=Path)
    args = parser.parse_args()
    try:
        if os.geteuid() == 0:
            raise ValueError("Run this as your normal user.")
        if args.action == "install":
            install(args)
        else:
            uninstall(args.root)
    except (EOFError, KeyboardInterrupt):
        sys.exit("\nCancelled.")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit("ERROR: " + str(error))
