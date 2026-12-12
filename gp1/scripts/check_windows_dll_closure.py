#!/usr/bin/env python3
"""Recursively classify static imports for one Windows production PE.

This is a static import-table check. It never starts the image. Windows API-set
contracts and System32 images are OS-owned; app-local DLLs are hashed and
checked recursively. Any unresolved non-system import makes the command fail.
"""
from __future__ import annotations

import argparse
import collections
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


def pe_identity(path: Path, readobj: Path) -> tuple[str, str, int, int, int]:
    raw = path.read_bytes()
    if raw[:2] != b"MZ" or len(raw) < 0x40:
        raise ValueError(f"not a PE file: {path}")
    peoff = int.from_bytes(raw[0x3C:0x40], "little")
    if peoff + 24 > len(raw) or raw[peoff:peoff + 4] != b"PE\0\0":
        raise ValueError(f"bad PE header: {path}")
    machine = int.from_bytes(raw[peoff + 4:peoff + 6], "little")
    opt = peoff + 24
    magic = int.from_bytes(raw[opt:opt + 2], "little")
    if magic == 0x20B:
        number_at, dirs_at = opt + 108, opt + 112
    elif magic == 0x10B:
        number_at, dirs_at = opt + 92, opt + 96
    else:
        raise ValueError(f"unsupported PE optional-header magic {magic:#x}: {path}")
    count = int.from_bytes(raw[number_at:number_at + 4], "little")
    delay_rva = delay_size = 0
    if count > 13:
        delay_rva = int.from_bytes(raw[dirs_at + 13 * 8:dirs_at + 13 * 8 + 4], "little")
        delay_size = int.from_bytes(raw[dirs_at + 13 * 8 + 4:dirs_at + 13 * 8 + 8], "little")
    proc = subprocess.run([str(readobj), "--file-headers", str(path)], check=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    fmt = re.search(r"(?m)^Format: (.+)$", proc.stdout)
    arch = re.search(r"(?m)^Arch: (.+)$", proc.stdout)
    if not fmt or not arch:
        raise ValueError(f"llvm-readobj did not report architecture for {path}")
    return fmt.group(1), arch.group(1), machine, magic, delay_rva | (delay_size << 32)


def imports(path: Path, readobj: Path) -> list[str]:
    proc = subprocess.run([str(readobj), "--coff-imports", str(path)], check=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    names = re.findall(r"(?ms)^Import \{\s*Name: ([^\r\n]+).*?^\}", proc.stdout)
    return [name.strip() for name in names]


def matching_files(folder: Path, wanted: str) -> list[Path]:
    if not folder.is_dir():
        return []
    return [p for p in folder.iterdir() if p.is_file() and p.name.casefold() == wanted.casefold()]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--llvm-readobj", required=True, type=Path)
    parser.add_argument("--system-dir", type=Path,
                        default=Path(os.environ.get("WINDIR", r"C:\Windows")) / "System32")
    parser.add_argument("--toolchain-dir", required=True, type=Path,
                        help="selected x86_64-w64-mingw32/bin directory; lookup only, never accepted as app-local")
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    exe = args.exe.resolve()
    local_dir = exe.parent
    queued = collections.deque([exe])
    visited: set[str] = set()
    module_info: dict[str, dict] = {}
    edges: list[dict] = []
    unresolved: list[dict] = []
    delay_directories: dict[str, dict[str, int]] = {}

    while queued:
        importer = queued.popleft().resolve()
        key = str(importer).casefold()
        if key in visited:
            continue
        visited.add(key)
        fmt, arch, machine, magic, delay = pe_identity(importer, args.llvm_readobj)
        if machine != 0x8664 or magic != 0x20B or arch != "x86_64":
            raise SystemExit(f"wrong architecture in closure: {importer}: {fmt}/{arch}/{machine:#x}/{magic:#x}")
        delay_directories[str(importer)] = {"rva": delay & 0xFFFFFFFF, "size": delay >> 32}
        module_info[str(importer)] = {
            "name": importer.name,
            "path": str(importer),
            "role": "production-executable" if importer == exe else "app-local-runtime",
            "machine": f"0x{machine:04X}",
            "optional_header_magic": f"0x{magic:04X}",
            "format": fmt,
            "architecture": arch,
            "bytes": importer.stat().st_size,
            "sha256": hashlib.sha256(importer.read_bytes()).hexdigest(),
        }
        for dll in imports(importer, args.llvm_readobj):
            folded = dll.casefold()
            edge = {"importer": importer.name, "importer_path": str(importer), "dll": dll}
            if folded.startswith(("api-ms-win-", "ext-ms-win-")):
                edge.update(category="Windows API-set contract", status="Resolved by Windows system",
                            found_location="API-set contract (virtual; no standalone DLL expected)",
                            expected_location="Windows API-set resolution", architecture="Windows x64 contract")
                edges.append(edge)
                continue
            local_matches = matching_files(local_dir, dll)
            if len(local_matches) > 1:
                edge.update(category="app-local", status="Ambiguous", candidates=[str(p) for p in local_matches])
                edges.append(edge); unresolved.append(edge); continue
            if local_matches:
                found = local_matches[0].resolve()
                child_fmt, child_arch, child_machine, child_magic, _ = pe_identity(found, args.llvm_readobj)
                edge.update(category=("MinGW compiler/runtime" if folded.startswith(("libwin", "libgcc", "libstdc++"))
                                      else "SDL/package runtime"),
                            status="Resolved app-local", found_location=str(found),
                            expected_location=str(local_dir / dll), architecture=child_arch,
                            machine=f"0x{child_machine:04X}", optional_header_magic=f"0x{child_magic:04X}",
                            sha256=hashlib.sha256(found.read_bytes()).hexdigest())
                edges.append(edge)
                if child_machine != 0x8664 or child_magic != 0x20B or child_arch != "x86_64":
                    raise SystemExit(f"wrong architecture in app-local dependency: {found}")
                queued.append(found)
                continue
            system_matches = matching_files(args.system_dir, dll)
            if len(system_matches) > 1:
                edge.update(category="Windows system", status="Ambiguous", candidates=[str(p) for p in system_matches])
                edges.append(edge); unresolved.append(edge); continue
            if system_matches:
                found = system_matches[0].resolve()
                _, sys_arch, sys_machine, sys_magic, _ = pe_identity(found, args.llvm_readobj)
                edge.update(category=("UCRT runtime" if folded in {"ucrtbase.dll", "api-ms-win-crt-runtime-l1-1-0.dll"}
                                      else "Windows system"),
                            status="Resolved by Windows system", found_location=str(found),
                            expected_location=str(args.system_dir / dll), architecture=sys_arch,
                            machine=f"0x{sys_machine:04X}", optional_header_magic=f"0x{sys_magic:04X}")
                edges.append(edge)
                if sys_machine != 0x8664 or sys_magic != 0x20B or sys_arch != "x86_64":
                    raise SystemExit(f"wrong architecture in Windows system dependency: {found}")
                continue
            tool_matches = matching_files(args.toolchain_dir, dll)
            if len(tool_matches) == 1:
                found = tool_matches[0].resolve()
                edge.update(category="MinGW compiler/runtime", status="Toolchain-runtime dependency",
                            found_location=str(found), expected_location=str(local_dir / dll),
                            architecture=pe_identity(found, args.llvm_readobj)[1],
                            sha256=hashlib.sha256(found.read_bytes()).hexdigest())
            elif len(tool_matches) > 1:
                edge.update(category="MinGW compiler/runtime", status="Ambiguous",
                            candidates=[str(p) for p in tool_matches])
            else:
                edge.update(category="unknown", status="Missing", found_location=None,
                            expected_location=str(local_dir / dll))
            edges.append(edge); unresolved.append(edge)

    statuses = collections.Counter(edge["status"] for edge in edges)
    report = {
        "exe": str(exe),
        "exe_sha256": module_info[str(exe)]["sha256"],
        "llvm_readobj": str(args.llvm_readobj.resolve()),
        "system_dir": str(args.system_dir.resolve()),
        "toolchain_lookup_dir": str(args.toolchain_dir.resolve()),
        "method": "Recursive llvm-readobj static import-table traversal; app-local PE modules are architecture-checked, SHA-256 hashed and recursively scanned; Windows System32 and API-set contracts are classified as OS-owned.",
        "modules": list(module_info.values()),
        "edges": edges,
        "delay_import_directories": delay_directories,
        "unresolved_edges": unresolved,
        "status_counts": dict(statuses),
        "static_closure_complete_for_import_tables": not unresolved and all(
            not item["rva"] and not item["size"] for item in delay_directories.values()),
    }
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"out": str(args.out), "modules": len(module_info),
                      "edges": len(edges), "status_counts": dict(statuses),
                      "complete": report["static_closure_complete_for_import_tables"]}, indent=2))
    return 0 if report["static_closure_complete_for_import_tables"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
