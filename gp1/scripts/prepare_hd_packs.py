"""Restore the two large GP1 artwork files for a source build."""
import gzip
import hashlib
import os
from pathlib import Path
import tempfile
import zlib

ASSETS = Path(__file__).resolve().parents[1] / "assets"
PACKS = (
    ("hud/GPoliceHUD.bin", 190226364, "e4d173ebfe558ae5d310551eaf0ef96f07727912d76d738669393d4e295c203d"),
    ("fonts/GPoliceMenuFonts.bin", 61344480, "7fdb746118c928ec65c5482e981924db0232a2b7fff52ce82ba06c00bcffe4db"),
)


def restore(target, size, checksum):
    archive = target.with_suffix(".bin.gz")
    if target.is_file():
        with target.open("rb") as stream:
            if hashlib.file_digest(stream, "sha256").hexdigest() == checksum:
                return
        raise SystemExit(f"{target} differs from the supplied pack. Move it aside and retry.")
    if target.is_symlink():
        raise SystemExit(f"Refusing to replace a broken link at {target}")
    # A partial file must never become visible to the player or a parallel build.
    with tempfile.TemporaryDirectory(dir=target.parent) as scratch:
        staged = Path(scratch) / target.name
        digest = hashlib.sha256()
        remaining = size
        with gzip.open(archive, "rb") as source, staged.open("xb") as output:
            while chunk := source.read(min(1024 * 1024, remaining + 1)):
                remaining -= len(chunk)
                if remaining < 0:
                    raise SystemExit(f"Too much data in {archive}")
                output.write(chunk)
                digest.update(chunk)
        if remaining or digest.hexdigest() != checksum:
            raise SystemExit(f"Damaged artwork in {archive}. Restore the archive and retry.")
        try:
            os.link(staged, target)
        except FileExistsError:
            # Another builder finished first. Verify its output before proceeding.
            with target.open("rb") as stream:
                if hashlib.file_digest(stream, "sha256").hexdigest() != checksum:
                    raise SystemExit(f"Another process created a different file at {target}")


if __name__ == "__main__":
    try:
        for name, size, checksum in PACKS:
            restore(ASSETS / name, size, checksum)
    except (OSError, EOFError, zlib.error) as exc:
        raise SystemExit(f"Cannot prepare the HD artwork: {exc}") from exc
