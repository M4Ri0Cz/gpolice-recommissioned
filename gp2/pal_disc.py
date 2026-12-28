"""Read the European release's data track and identify its boot program."""
import hashlib
import os
from pathlib import Path
import re
import struct

LIBRARY = Path(__file__).resolve().parents[1] / ".local/media/ps1"
TITLE = "G-Police - Weapons of Justice (Europe)"
DEFAULT_CUE = LIBRARY / "PAL" / TITLE / (TITLE + ".cue")
BOOT_NAME = "SCES_016.25"
BOOT_SIZE = 260096
BOOT_HASH = "8c89fea443bb78b28a403a2a88b7eb02efab3804b760fb46f7a7bb26847256cb"
PAL_FIRMWARE = "1faaa18fa820a0225e488d9f086296b8e6c46df739666093987ff7d8fd352c09"


def data_track(cue):
    lines = cue.read_text(encoding="utf-8-sig").splitlines()
    layout = "\n".join(line.strip() for line in lines if not line.lstrip().upper().startswith("REM "))
    match = re.fullmatch(r'FILE\s+"([^"\n]+)"\s+BINARY\s+TRACK\s+01\s+MODE2/2352\s+INDEX\s+01\s+00:00:00',
                         layout.strip(), re.I)
    if not match:
        raise ValueError("Expected a single-track MODE2/2352 PAL CUE with index 01 at sector zero")
    return cue.parent / match[1]


def form1_data(disc, lba, size):
    disc.seek(lba * 2352)
    data = bytearray()
    while len(data) < size:
        sector = disc.read(2352)
        if len(sector) != 2352 or sector[15] != 2 or sector[18] & 0x20:
            raise ValueError(f"Expected a complete Mode 2 Form 1 sector at LBA {lba}")
        data.extend(sector[24:2072])
        lba += 1
    return data[:size]


def root_files(disc):
    volume = form1_data(disc, 16, 2048)
    if volume[:7] != b"\x01CD001\x01" or volume[40:72].rstrip(b" ") != b"GPOLICE_WOJ":
        raise ValueError("The disc volume must be GPOLICE_WOJ")
    sectors = int.from_bytes(volume[80:84], "little")
    if not sectors or os.fstat(disc.fileno()).st_size < sectors * 2352:
        raise ValueError("The disc image is shorter than the volume declared in its directory")
    root = int.from_bytes(volume[158:162], "little")
    length = int.from_bytes(volume[166:170], "little")
    if not 0 < length <= 65536:
        raise ValueError("Invalid root directory")
    entries = form1_data(disc, root, length)
    files = {}
    pos = 0
    while pos < length:
        size = entries[pos]
        if size == 0:
            pos = (pos // 2048 + 1) * 2048
            continue
        entry = entries[pos:pos + size]
        if len(entry) != size or size < 34 or entry[32] > size - 33:
            raise ValueError("Malformed disc directory record")
        if not entry[25] & 2:
            name = entry[33:33 + entry[32]].decode("ascii").split(";", 1)[0]
            files[name] = int.from_bytes(entry[2:6], "little"), int.from_bytes(entry[10:14], "little")
        pos += size
    return files


def checked_member(disc, files, name, size, digest):
    if name not in files or files[name][1] != size:
        raise ValueError(f"Missing or incorrect {name} in European SCES-01625 disc directory")
    data = form1_data(disc, files[name][0], size)
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"{name} does not match the supported SCES-01625 PAL release")
    return data


def validate_native_media(cue):
    with data_track(cue).open("rb") as disc:
        checked_member(disc, root_files(disc), BOOT_NAME, BOOT_SIZE, BOOT_HASH)


def validate_media(cue, bios):
    validate_native_media(cue)
    if hashlib.sha256((bios / "scph5502.bin").read_bytes()).hexdigest() != PAL_FIRMWARE:
        raise ValueError("Expected the SCPH-5502 PAL firmware in WOJ_BIOS_DIR")


def resource_index(table, archive):
    if table[:8] != b"RDA2   \x00":
        raise ValueError("Missing RDA2 signature")
    count, = struct.unpack_from("<I", table, 8)
    if len(table) != 16 + count * 4:
        raise ValueError("Invalid RDA2 table length")
    entries = {}
    for rid, (locator,) in enumerate(struct.iter_unpack("<I", table[16:])):
        if locator in (1, 257) or locator & 3 != 1:
            continue
        header = (locator & 0xffffffc0) >> 4
        if locator & 63 != 5 or header + 20 > len(archive):
            raise ValueError(f"Invalid locator for resource {rid}")
        stored, size, _, _, relocations = struct.unpack_from("<5I", archive, header)
        if stored != locator or header + 20 + size + 4 * relocations > len(archive):
            raise ValueError(f"Invalid record for resource {rid}")
        entries[rid] = (header, size)
    return entries
