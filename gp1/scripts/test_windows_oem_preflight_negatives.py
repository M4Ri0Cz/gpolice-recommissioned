#!/usr/bin/env python3
"""Exercise negative cases through private copies and the production snapshot binder."""
from __future__ import annotations

import argparse
import hashlib
import re
import struct
import subprocess
import tempfile
from pathlib import Path


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def snapshot_layout(raw: bytearray) -> tuple[int, int, int]:
    if raw[:8] != b"GPNAT001":
        raise ValueError("bad snapshot magic")
    base, size, _entry, _rr, _rs, count = struct.unpack_from("<6I", raw, 8)
    imports = 32 + size
    return base, count, imports


def records(raw: bytearray, offset: int, count: int):
    for _ in range(count):
        va = struct.unpack_from("<I", raw, offset)[0]
        length = struct.unpack_from("<H", raw, offset + 4)[0]
        name_at = offset + 6
        end = name_at + length
        yield offset, va, length, name_at, end
        offset = end


def expect_fatal(runner: Path, fixture: Path, needle: str, timeout: float) -> None:
    try:
        proc = subprocess.run([str(runner), "--bind-only", str(fixture)],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              text=True, timeout=timeout)
    except subprocess.TimeoutExpired as exc:
        raise RuntimeError(f"isolated negative binder timed out for {fixture.name}") from exc
    combined = proc.stdout + proc.stderr
    if proc.returncode == 0 or needle not in combined:
        raise RuntimeError(f"expected controlled failure {needle!r} for {fixture.name}; exit={proc.returncode}; output={combined[-1000:]}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runner", required=True, type=Path)
    parser.add_argument("--snapshot", required=True, type=Path)
    parser.add_argument("--oem-exe", required=True, type=Path)
    parser.add_argument("--work-dir", required=True, type=Path)
    args = parser.parse_args()
    before = {str(p.resolve()): digest(p) for p in (args.snapshot, args.oem_exe)}
    raw = bytearray(args.snapshot.read_bytes())
    base, count, import_offset = snapshot_layout(raw)
    import_records = list(records(raw, import_offset, count))
    if count != 144 or not import_records:
        raise SystemExit(f"unexpected snapshot import table: {count}")
    args.work_dir.mkdir(parents=True, exist_ok=True)
    results = []
    with tempfile.TemporaryDirectory(prefix="oem-preflight-negative-", dir=args.work_dir) as temp:
        tempdir = Path(temp)

        # Unknown named imports are still eagerly assigned a production trap;
        # they must not turn into a no-op or be mistaken for a real handler.
        off, _va, length, name_at, _end = import_records[0]
        unknown = bytearray(raw)
        unknown_name = b"Z" * length
        if len(unknown_name) != length:
            raise AssertionError("unknown fixture length mismatch")
        unknown[name_at:name_at + length] = unknown_name
        unknown_path = tempdir / "unknown-import.gpn"
        unknown_path.write_bytes(unknown)
        proc = subprocess.run([str(args.runner.resolve()), str(unknown_path)],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=20)
        first = next((line for line in proc.stdout.splitlines() if line.startswith("IMPORT\t")), "")
        if proc.returncode != 2 or "unresolved OEM imports" not in proc.stderr or "\ttrap\t" not in first or not first.endswith("\t" + unknown_name.decode("ascii")):
            raise RuntimeError(f"unknown import did not bind to the actual named trap: exit={proc.returncode}; {proc.stdout[-500:]}; {proc.stderr[-500:]}")
        results.append({"fixture": "unknown-name", "outcome": "bound to self-naming production trap; no false success"})

        for required in (b"MoveFileA", b"SetEnvironmentVariableW"):
            mutated = bytearray(raw)
            record = next(r for r in import_records if bytes(raw[r[3]:r[3] + r[2]]) == required)
            mutated[record[3]:record[3] + record[2]] = b"Z" * record[2]
            path = tempdir / (required.decode() + "-missing.gpn")
            path.write_bytes(mutated)
            proc = subprocess.run([str(args.runner.resolve()), str(path)], capture_output=True, text=True, timeout=20)
            if proc.returncode != 2 or "required OEM API missing: " + required.decode() not in proc.stderr:
                raise RuntimeError("required import negative did not fail: " + repr(proc))
            results.append({"fixture": required.decode() + "-missing", "outcome": "required original IAT contract rejected"})

        # A bad IAT VA is rejected by gp_load_snapshot before the corresponding
        # write. The failure runs in an isolated child process and private copy.
        invalid_iat = bytearray(raw)
        struct.pack_into("<I", invalid_iat, import_records[0][0], base + 0x445000 + 4)
        invalid_path = tempdir / "invalid-iat.gpn"
        invalid_path.write_bytes(invalid_iat)
        expect_fatal(args.runner.resolve(), invalid_path, "FATAL: Invalid import record", 10)
        results.append({"fixture": "out-of-range-iat", "outcome": "rejected by production snapshot binder before IAT store"})

        # Truncation inside import metadata fails closed in gp_load_snapshot.
        truncated_path = tempdir / "truncated-import.gpn"
        truncated_path.write_bytes(raw[:import_records[0][0] + 5])
        expect_fatal(args.runner.resolve(), truncated_path, "FATAL: Truncated state file", 10)
        results.append({"fixture": "truncated-import-metadata", "outcome": "rejected by production snapshot binder"})

        # Duplicate IAT targets are malformed and must be rejected before any
        # guest IAT is written. Exercise a private copy through the binder.
        duplicate_iat = bytearray(raw)
        struct.pack_into("<I", duplicate_iat, import_records[1][0], import_records[0][1])
        duplicate_path = tempdir / "duplicate-iat.gpn"
        duplicate_path.write_bytes(duplicate_iat)
        duplicate = subprocess.run([str(args.runner.resolve()), "--bind-only", str(duplicate_path)],
                                   stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, timeout=20)
        duplicate_text = duplicate.stdout + duplicate.stderr
        if duplicate.returncode == 0 or "FATAL: Duplicate import IAT target" not in duplicate_text:
            raise RuntimeError(f"duplicate IAT target was not rejected by the production binder: exit={duplicate.returncode}; {duplicate_text[-1000:]}")
        results.append({"fixture": "duplicate-iat-target", "outcome": "rejected before any import binding"})

    after = {str(p.resolve()): digest(p) for p in (args.snapshot, args.oem_exe)}
    if before != after:
        raise RuntimeError("OEM image or startup snapshot changed during negative tests")
    print({"results": results, "inputs_unchanged": True})
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
