#!/usr/bin/env python3
"""Read the supported G-Police PC OEM disc into a new, private directory."""

import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile
import wave


EXE_SHA = "7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25"
BIN_SHA = "2bbc5f99e7ceff62a1450d5fae557af620b98e697179251af36440c2938b654b"
SECTOR = 2352
FILES = (
    "GPOLICE.EXE DATA.TAG DISK1.RDT DISK2.RDT GPDISK.BMP GPOLICE.CFG GPOLICE.HLP "
    "RES.RDA RES.RDI RES.RDR RES.RDT RES.RDX TITLE.BMP HORTA.MPG INTA.MPG INTH.MPG OUTA.MPG "
    "CAM1A.MPG CAM2A.MPG CAM3A.MPG CAM4A.MPG CAM5A.MPG CAM6A.MPG CAM7A.MPG "
    "STR1A.MPG STR2A.MPG STR3A.MPG STR4A.MPG STR5A.MPG STR6A.MPG"
).split()
# Track name, INDEX 01 sector in the verified single BIN, playable CD sectors.
# The game inserts the silence between tracks itself.
TRACKS = (
    ("MENU", 252464, 4497), ("NUMISUC", 257111, 2101), ("NUFAIL", 259362, 2892),
    ("SPACE", 262403, 9750), ("M1PAT", 272303, 9750), ("FIGHT", 282203, 9750),
    ("M1COM", 292103, 9751), ("WARPAT", 302004, 9750), ("STEALTH", 311904, 9750),
    ("STELTH2", 321804, 10501),
)


def read_data_files(iso_or_drive, output):
    for name in FILES:
        target = output / name
        with target.open("xb") as dest:
            subprocess.run(["isoinfo", "-i", iso_or_drive, "-x", f"/{name};1"],
                           stdout=dest, check=True)
        if not target.stat().st_size:
            raise ValueError(f"Missing disc file {name}. Check the PC edition and drive.")
        if name == "GPOLICE.EXE" and hashlib.sha256(target.read_bytes()).hexdigest() != EXE_SHA:
            raise ValueError("Unsupported GPOLICE.EXE. This beta needs PC OEM v1.19.2.")


def write_track(output, name, payload, sectors):
    if len(payload) != sectors * SECTOR:
        raise ValueError(f"Incomplete audio for {name}.")
    with wave.open(str(output / (name + ".DA")), "wb") as target:
        target.setparams((2, 2, 44100, 0, "NONE", "not compressed"))
        target.writeframes(payload)


def import_bin(binary, scratch, output):
    iso = scratch / "data.iso"
    with binary.open("rb") as disc:
        if hashlib.file_digest(disc, "sha256").hexdigest() != BIN_SHA:
            raise ValueError("Unrecognised single-BIN image. Try the original CD drive or a prepared game folder.")
        disc.seek(0)
        with iso.open("xb") as dest:
            # Mode 2 Form 1 stores 2048 data bytes after each 24-byte header.
            for _ in range(TRACKS[0][1]):
                dest.write(disc.read(SECTOR)[24:2072])
        read_data_files(iso, output)
        for name, start, sectors in TRACKS:
            disc.seek(start * SECTOR)
            write_track(output, name, disc.read(sectors * SECTOR), sectors)


def import_drive(drive, scratch, output):
    read_data_files(drive, output)
    for index, (name, start, sectors) in enumerate(TRACKS):
        number = index + 2
        print(f"Reading audio track {number} of 11 ({name})", flush=True)
        wav = scratch / f"track{number}.wav"
        subprocess.run(["cdparanoia", "-X", "-d", drive, "-w", str(number), wav], check=True)
        with wave.open(str(wav), "rb") as track:
            frames = sectors * SECTOR // 4
            # Drive tools can include the gap preceding the next track.
            span = TRACKS[index + 1][1] - start if index + 1 < len(TRACKS) else sectors
            if ((track.getnchannels(), track.getsampwidth(), track.getframerate()) != (2, 2, 44100)
                    or track.getnframes() not in (frames, span * SECTOR // 4)):
                raise ValueError(f"Audio track {number} has an unexpected format or length.")
            write_track(output, name, track.readframes(frames), sectors)
        wav.unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--bin", type=Path, help="verified single raw OEM disc image")
    source.add_argument("--drive", type=Path, help="optical device, e.g. /dev/sr0")
    parser.add_argument("--output", type=Path, default=Path("local/oem-disc"))
    args = parser.parse_args()
    if args.output.exists() or args.output.is_symlink():
        parser.error(f"{args.output} already exists. Use the existing import or choose a new output.")
    required = ["isoinfo", "cdparanoia"] if args.drive else ["isoinfo"]
    for tool in required:
        if not shutil.which(tool):
            parser.error(f"Missing {tool}. Install the dependencies listed in INSTALL.md.")
    try:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.output.parent, prefix=".disc-import-") as temp:
            scratch = Path(temp)
            output = scratch / "files"
            output.mkdir(mode=0o700)
            if args.bin:
                import_bin(args.bin, scratch, output)
            else:
                import_drive(args.drive, scratch, output)
            output.rename(args.output)
    except (OSError, ValueError, wave.Error, EOFError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Disc import failed: {error}\n")
    print(f"Imported GPOLICE.EXE and 39 runtime files into {args.output}")


if __name__ == "__main__":
    main()
