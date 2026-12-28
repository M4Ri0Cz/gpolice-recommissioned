#!/usr/bin/env python3
"""Build, check, install or roll back one private S6 English pack on Linux."""
import argparse
from contextlib import contextmanager
import fcntl
from hashlib import sha256
import json
import os
from pathlib import Path
import tempfile

from subtitle_pack import compile_pack, require, unique_fields

# Freeze the combinations exercised in qualification. No subtitle text or audio here.
QUALIFIED = {
    "gp1": {
        "base_sha256": "52bdc4240f560aa68c06e9129f6cff952a8f370683e27ba36e71728f9ba142b8",
        "bytes": 124322,
        "cues": 1645,
        "players": {
            "gp1/build/gpolice-native": "20f45bfd660562e9b03dde1c8bc44f73dca808b4fef4224a3dee473d3a0f1138",
            "gp1/build32/gpolice-native": "ab1fe38b63564013ba69e57bc28c9902f0f8bd7dca763e72a3abf4efb83ef38b"
        },
        "sha256": "1843e58a191604dc7f4de8b978847d5fa7a2cc58a75ed969ac34e04c91c34e08",
        "takes": 682
    },
    "gp2": {
        "base_sha256": "833d7084d9ec43be8034be84cc3ee75b9f72f7d38201b57675bd34ef50a97e7e",
        "bytes": 132065,
        "cues": 1843,
        "players": {
            "gp2/build/woj-native-mission": "f21ba3300a8ff6da690350ad1695fff89433b863c67ac9f977714d9c2d5ce84e",
            "gp2/build32/woj-native-mission": "e7815ff331ce07e19d11223939adc71c68e2de4bc72d7e3726a0bab849380ae0"
        },
        "sha256": "326b249eaf336e658914818215c3bc38efa83fbd5c1d3d311415756dc16377ca",
        "takes": 723
    }
}

# These players render the complete spoken line alongside its speaker label.
# The pack and its original S6 manifest stay byte-identical for rollback.
FULL_LINE_PLAYERS = {
    "gp1": {
        "gp1/build/gpolice-native": "c1ade9de3d0cf99db263e84d3cc35492ccec6cb3bf80f4f3fb6b71c371e0bbfc",
        "gp1/build32/gpolice-native": "ce0102840e6bded2f457872e8e342a3bf2069f0b5a4720bb564d32a10da64670"
    },
    "gp2": {
        "gp2/build/woj-native-mission": "0479f123dc0871d8ab3c60c43d3d810dc546a6a92ac96c1cd1e585e04e743b45",
        "gp2/build32/woj-native-mission": "164968ada47428480e1a59db168fa881d2c6c56a2ba36f0c3f82fbc59ec14c80"
    }
}

ABSENT = b"S6 previous track was absent\n"


def filename(game):
    return f"{game}.en.gps"


def manifest(game):
    data = dict(game=game, locale="en", revision="S6", format="GPSB v1",
                private=True, track=filename(game), **QUALIFIED[game])
    return (json.dumps(data, indent=2, sort_keys=True) + "\n").encode()


def bounded(path, size=4 << 20):
    require(not path.is_symlink() and path.is_file(), "expected a regular file")
    with path.open("rb") as f:
        data = f.read(size + 1)
    require(len(data) <= size, "file exceeds size limit")
    return data


def check(game, data):
    require(sha256(data).hexdigest() == QUALIFIED[game]["sha256"],
            "track differs from the qualified English pack")
    return data


def read_package(game, package):
    require(bounded(package / "manifest.json", 8192) == manifest(game),
            "wrong game or package revision")
    return check(game, bounded(package / filename(game)))


def sync_dir(folder):
    fd = os.open(folder, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def write(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        temp = Path(f.name)
        try:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
            f.close()
            os.replace(temp, path)
            sync_dir(path.parent)
        finally:
            temp.unlink(missing_ok=True)


def build(game, source, package):
    raw = bounded(source, 32 << 20)
    track = check(game, compile_pack(json.loads(raw.decode(), object_pairs_hook=unique_fields)))
    if package.exists():
        read_package(game, package)
        return "already built"
    package.mkdir(mode=0o700)
    # The manifest is the completion marker. Never install a partial package.
    write(package / filename(game), track)
    write(package / "manifest.json", manifest(game))
    return "built"


def check_players(game, root):
    found = False
    original = QUALIFIED[game]["players"]
    compatible = [original, FULL_LINE_PLAYERS[game]]
    for rel in original:
        p = root / rel
        if not p.exists() and not p.is_symlink():
            continue
        require(p.resolve() == p and p.is_file() and os.access(p, os.X_OK),
                "expected an installed native player")
        digest = sha256()
        with p.open("rb") as f:
            for block in iter(lambda: f.read(262144), b""):
                digest.update(block)
        compatible = [version for version in compatible if version.get(rel) == digest.hexdigest()]
        require(compatible, "unqualified player revision or mixed architectures")
        found = True
    require(found, "no installed player for this game")


@contextmanager
def locked(folder):
    fd = os.open(folder, os.O_DIRECTORY | os.O_RDONLY | os.O_NOFOLLOW)
    try:
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        yield
    finally:
        os.close(fd)


def apply(action, game, root, package=None):
    candidate = read_package(game, package) if action == "install" else None
    root = root.resolve(strict=True)
    check_players(game, root)
    folder = root / game / ".local" / "subtitles"
    require(folder.resolve() == folder, "refusing redirected installation")
    if action == "install":
        folder.mkdir(parents=True, exist_ok=True, mode=0o700)
    with locked(folder):
        target = folder / filename(game)
        backup = folder / (filename(game) + ".pre-s6")
        require(not target.is_symlink() and not backup.is_symlink(), "refusing linked files")
        current = bounded(target) if target.exists() else None
        if action == "verify":
            check(game, current or b"")
            return "verified"
        # The previous track is pinned too. A distinct marker records absence.
        if action == "install":
            if current == candidate:
                return "already installed"
            prior = ABSENT if current is None else current
            if current is not None:
                require(sha256(current).hexdigest() == QUALIFIED[game]["base_sha256"],
                        "existing track is outside the supported upgrade path")
            if backup.exists():
                require(bounded(backup) == prior, "different recovery copy already present")
            else:
                write(backup, prior)
            write(target, candidate)
            return "installed"
        require(action == "rollback", "unknown operation")
        check(game, current or b"")
        prior = bounded(backup)
        if prior != ABSENT:
            require(sha256(prior).hexdigest() == QUALIFIED[game]["base_sha256"],
                    "unrecognised recovery track")
            write(target, prior)
        else:
            target.unlink()
            sync_dir(folder)
        return "restored"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    for action in ("build", "install", "verify", "rollback"):
        cmd = commands.add_parser(action)
        cmd.add_argument("game", choices=sorted(QUALIFIED))
        cmd.add_argument("source" if action == "build" else "root", type=Path)
        if action in ("build", "install"):
            cmd.add_argument("package", type=Path)
    args = parser.parse_args()
    try:
        if args.action == "build":
            result = build(args.game, args.source, args.package)
        else:
            result = apply(args.action, args.game, args.root, getattr(args, "package", None))
    except (OSError, ValueError, RecursionError) as exc:
        parser.error(str(exc))
    print(args.game, result)


if __name__ == "__main__":
    main()
