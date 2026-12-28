#!/usr/bin/env python3
"""Compile an English subtitle source to GPSB v1. See SUBTITLE-PACK.md."""
import argparse
import json
import os
from pathlib import Path
import re
import struct
import tempfile
import zlib


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def fields(record, names):
    require(type(record) is dict and record.keys() == set(names.split()),
            f"expected exactly these fields: {names}")


def integer(n, low, high, name):
    require(type(n) is int and low <= n <= high, f"{name} outside {low}..{high}")
    return n


def array(values, low, high, name):
    require(type(values) is list and low <= len(values) <= high,
            f"{name} needs {low}..{high} entries")
    return values


def identifier(s):
    require(type(s) is str and re.fullmatch(r"[A-Za-z0-9_.:-]{1,96}", s), "invalid ID")
    return s


def digest(s):
    require(type(s) is str and re.fullmatch(r"[0-9a-f]{64}", s) and int(s, 16),
            "invalid source SHA-256")
    return bytes.fromhex(s)


def string(s, limit, breaks=False):
    require(type(s) is str and 0 < len(s) <= limit and s.isascii() and s.isprintable(),
            f"expected 1..{limit} printable ASCII characters")
    require(s.count("|") <= int(breaks) and
            all(t and t.strip() == t for t in s.split("|")), "invalid line break or spacing")
    return bytes([len(s)]) + s.encode("ascii")


def tick(frame, rate):
    return (frame * 1000 + rate - 1) // rate


def validate_uses(uses, keys):
    ids, used = set(), set()
    for use in array(uses, 1, 32768, "uses"):
        fields(use, "id parts script_sha256 sites")
        uid = identifier(use["id"])
        require(uid not in ids, "duplicate use ID")
        ids.add(uid)
        for key in array(use["parts"], 1, 16, "ordered parts"):
            require(identifier(key) in keys, f"{uid} references a missing recording")
            used.add(key)
        if use["script_sha256"] is not None:
            digest(use["script_sha256"])
        for site in array(use["sites"], 0, 4096, "sites"):
            for n in array(site, 3, 3, "event, action, opcode"):
                integer(n, 0, 0xffffffff, "site index")
    require(used == keys, "unreferenced recording")


def compile_pack(doc):
    fields(doc, "version game locale source recordings uses")
    integer(doc["version"], 1, 1, "version")
    require(doc["game"] in ("gp1", "gp2") and doc["locale"] == "en", "unknown game or locale")
    identifier(doc["source"])
    recordings = array(doc["recordings"], 1, 2048, "recordings")
    keys, ids = set(), set()
    for take in recordings:
        fields(take, "key rate frames sha256 kind cues")
        key = take["key"]
        require(type(key) is str and re.fullmatch(r"[A-Za-z0-9_-]{1,31}", key),
                "invalid recording key")
        require(key not in keys, "duplicate recording key")
        keys.add(key)
    validate_uses(doc["uses"], keys)
    data = bytearray(struct.pack("<4sBB2sII", b"GPSB", 1, int(doc["game"][-1]),
                                 b"en", 0, len(recordings)))
    for take in sorted(recordings, key=lambda t: t["key"]):
        key = take["key"]
        rate = integer(take["rate"], 8000, 192000, "rate")
        frames = integer(take["frames"], 1, 0xffffffff, "frames")
        require(tick(frames, rate) < 1 << 24, f"{key} exceeds source clock")
        require(take["kind"] in ("radio", "narration", "film"), f"{key} has unknown kind")
        cues = array(take["cues"], 1, 2048, "cues")
        require(len(ids) + len(cues) <= 32768, "too many cues")
        data += string(key, 31)
        data += struct.pack("<IIH", rate, frames, len(cues)) + digest(take["sha256"])
        last = 0
        for cue in cues:
            fields(cue, "id start end speaker text priority")
            cid = identifier(cue["id"])
            require(cid not in ids, f"duplicate cue ID {cid}")
            ids.add(cid)
            start = integer(cue["start"], last, frames - 1, cid + " start")
            end = integer(cue["end"], start + 1, frames, cid + " end")
            require(tick(start, rate) < tick(end, rate), f"{cid} has no display tick")
            priority = integer(cue["priority"], 0, 3, cid + " priority")
            data += struct.pack("<IIB", start, end, priority)
            data += string(cue["speaker"], 31) + string(cue["text"], 127, True)
            last = end
        require(len(data) + 4 <= 4 << 20, "pack exceeds 4 MiB")
    struct.pack_into("<I", data, 8, len(data) + 4)
    data += struct.pack("<I", zlib.crc32(data))
    return bytes(data)


def unique_fields(pairs):
    obj = dict(pairs)
    require(len(obj) == len(pairs), "duplicate JSON field")
    return obj


def compile_file(source, target):
    require(source.resolve() != target.resolve(), "source and destination must differ")
    with source.open("rb") as f:
        raw = f.read((32 << 20) + 1)
    require(len(raw) <= 32 << 20, "source exceeds 32 MiB")
    doc = json.loads(raw.decode("utf-8"), object_pairs_hook=unique_fields)
    data = compile_pack(doc)
    # Do not truncate the previous playable track on a write or validation failure.
    with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as f:
        temp = Path(f.name)
        try:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
            f.close()
            os.replace(temp, target)
        finally:
            temp.unlink(missing_ok=True)
    return len(data)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("target", type=Path)
    args = cli.parse_args()
    try:
        size = compile_file(args.source, args.target)
    except (OSError, ValueError, RecursionError) as exc:
        cli.error(str(exc))
    print(f"GPSB v1, {size} bytes")


if __name__ == "__main__":
    main()
