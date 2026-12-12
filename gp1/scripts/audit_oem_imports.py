#!/usr/bin/env python3
"""Inventory OEM PE32 imports and compare names with the pinned HLE registries.

The JSON contains import metadata and source/registration evidence only. It does
not copy executable bytes. Example:
  python scripts/audit_oem_imports.py --exe local/oem-disc/GPOLICE.EXE \
    --out local/import-audit/oem-import-inventory.json \
    --compile-log local/import-audit/production-compile.log
"""
from __future__ import annotations

import argparse
import collections
import hashlib
import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RUNTIME = ROOT / "third_party/pcrecomp/runtime/win32hle"

TESTED_GUEST_APIS = {
    "CreateFileA", "ReadFile", "WriteFile", "CloseHandle",
    "SetFilePointer", "FlushFileBuffers",
    "VirtualAlloc", "VirtualFree", "VirtualProtect", "VirtualQuery",
}

DEPENDENCIES = {
    "win32hle_kernel32": ["UCRT", "Win32 process/thread/memory APIs"],
    "win32hle_kernel32_memory": ["Win32 virtual-memory APIs"],
    "win32hle_kernel32_file_win32": ["Win32 file APIs", "root-relative NT file APIs"],
    "win32hle_kernel32_ext": ["POSIX file descriptors", "libc", "statvfs"],
    "win32hle_kernel32_crt": ["UCRT", "Win32 console/process APIs"],
    "win32hle_module": ["Win32 module/path APIs", "HLE module registry"],
    "win32hle_gdidc": ["SDL2_ttf", "SDL2"],
    "win32hle_gdi32": ["Win32 GDI types", "HLE software surfaces"],
    "win32hle_user32": ["SDL2", "Win32 message/window compatibility layer"],
    "win32hle_winmm": ["Win32 multimedia timing", "SDL2 audio"],
    "win32hle_lz32": ["internal LZ decoder"],
    "win32hle_wsock32": ["Winsock2", "poll-compatible event backend"],
    "win32hle_ole32": ["internal COM object registry", "UCRT"],
    "win32hle_storage": ["internal structured storage", "POSIX file helpers in current source"],
    "win32hle_advapi32": ["in-memory registry", "optional persistence path"],
    "win32hle_dsound": ["SDL2 audio"],
    "win32hle_ddraw": ["software DirectDraw", "SDL2 presentation"],
    "win32hle_bink": ["optional FFmpeg/libav path", "file access"],
    "win32hle_mss": ["optional FFmpeg/libav path", "file access"],
}


def u16(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 2 > len(data):
        raise ValueError(f"truncated PE field at file offset {offset:#x}")
    return struct.unpack_from("<H", data, offset)[0]


def u32(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise ValueError(f"truncated PE field at file offset {offset:#x}")
    return struct.unpack_from("<I", data, offset)[0]


def pe_string(data: bytes, offset: int) -> str:
    if offset < 0 or offset >= len(data):
        raise ValueError(f"invalid PE string offset {offset:#x}")
    end = data.find(b"\0", offset)
    if end < 0:
        raise ValueError(f"unterminated PE string at {offset:#x}")
    return data[offset:end].decode("ascii", errors="strict")


def parse_pe(path: Path) -> dict:
    data = path.read_bytes()
    if data[:2] != b"MZ":
        raise ValueError("input has no MZ signature")
    pe = u32(data, 0x3C)
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("input has no PE signature")
    machine = u16(data, pe + 4)
    section_count = u16(data, pe + 6)
    optional_size = u16(data, pe + 20)
    optional = pe + 24
    magic = u16(data, optional)
    if magic == 0x10B:
        directory_offset = optional + 96
        image_base = u32(data, optional + 28)
        entry_rva = u32(data, optional + 16)
        pointer_size = 4
    elif magic == 0x20B:
        directory_offset = optional + 112
        image_base = struct.unpack_from("<Q", data, optional + 24)[0]
        entry_rva = u32(data, optional + 16)
        pointer_size = 8
    else:
        raise ValueError(f"unsupported optional header magic {magic:#x}")

    sections = []
    section_table = optional + optional_size
    for i in range(section_count):
        at = section_table + 40 * i
        name = data[at:at + 8].split(b"\0", 1)[0].decode("ascii", errors="replace")
        virtual_size, virtual_address, raw_size, raw_offset = struct.unpack_from("<IIII", data, at + 8)
        sections.append((virtual_address, max(virtual_size, raw_size), raw_offset, raw_size, name))

    def rva_offset(rva: int) -> int:
        for va, size, raw, raw_size, _ in sections:
            if va <= rva < va + size:
                delta = rva - va
                if delta >= raw_size:
                    raise ValueError(f"RVA {rva:#x} points into an unbacked section tail")
                return raw + delta
        raise ValueError(f"RVA {rva:#x} is outside all sections")

    import_rva, import_size = struct.unpack_from("<II", data, directory_offset + 8)
    imports = []
    if import_rva:
        descriptor = rva_offset(import_rva)
        descriptor_limit = min(len(data), descriptor + import_size)
        while descriptor + 20 <= descriptor_limit:
            original_thunk, _timestamp, _forwarder, name_rva, first_thunk = struct.unpack_from("<IIIII", data, descriptor)
            if not any((original_thunk, _timestamp, _forwarder, name_rva, first_thunk)):
                break
            dll = pe_string(data, rva_offset(name_rva))
            lookup_rva = original_thunk or first_thunk
            index = 0
            while True:
                lookup_at = rva_offset(lookup_rva + pointer_size * index)
                if pointer_size == 4:
                    thunk = u32(data, lookup_at)
                else:
                    thunk = struct.unpack_from("<Q", data, lookup_at)[0]
                if not thunk:
                    break
                ordinal_mask = 1 << (pointer_size * 8 - 1)
                if thunk & ordinal_mask:
                    ordinal = thunk & 0xFFFF
                    name, hint = None, None
                    symbol = f"#{ordinal}"
                else:
                    import_name_rva = thunk & (ordinal_mask - 1)
                    hint_name = rva_offset(import_name_rva)
                    hint = u16(data, hint_name)
                    name = pe_string(data, hint_name + 2)
                    ordinal = None
                    symbol = name
                iat_rva = first_thunk + pointer_size * index
                imports.append({
                    "dll": dll,
                    "name": name,
                    "ordinal": ordinal,
                    "symbol": symbol,
                    "hint": hint,
                    "lookup_thunk_rva": lookup_rva + pointer_size * index,
                    "iat_rva": iat_rva,
                    "iat_va": image_base + iat_rva,
                })
                index += 1
            descriptor += 20

    return {
        "path": str(path.resolve()),
        "sha256": hashlib.sha256(data).hexdigest(),
        "bytes": len(data),
        "machine": machine,
        "optional_header_magic": magic,
        "image_base": image_base,
        "entry_point_rva": entry_rva,
        "entry_point_va": image_base + entry_rva,
        "pointer_size": pointer_size,
        "section_count": section_count,
        "import_directory_rva": import_rva,
        "import_directory_size": import_size,
        "imports": imports,
    }


def generated_reachability(imports: list[dict], entry_va: int) -> dict:
    """Find direct generated-C calls to imported IAT slots and direct call paths.

    This is intentionally conservative: it does not model indirect game callbacks,
    computed jumps, hand-written hooks, or runtime state-dependent branches.
    """
    functions: dict[str, dict] = {}
    function_re = re.compile(r"(?m)^void\s+(sub_[0-9A-Fa-f]+)\s*\(void\)\s*\{")
    direct_re = re.compile(r"RECOMP_CALL\((sub_[0-9A-Fa-f]+)\)")
    iat_re = re.compile(r"RECOMP_I(?:CALL|TAIL)\(MEM32\((0x[0-9A-Fa-f]+)\)\)")
    for source in sorted((ROOT / "generated").glob("recomp_*.c")):
        if source.name in {"recomp_dispatch.c", "recomp_callbacks.c"}:
            continue
        text = source.read_text(encoding="utf-8", errors="replace")
        matches = list(function_re.finditer(text))
        for index, match in enumerate(matches):
            current = match.group(1)
            end = matches[index + 1].start() if index + 1 < len(matches) else len(text)
            body = text[match.start():end]
            functions.setdefault(current, {"calls": set(), "imports": []})
            functions[current]["calls"].update(direct_re.findall(body))
            for iat_match in iat_re.finditer(body):
                absolute_offset = match.start() + iat_match.start()
                functions[current]["imports"].append({
                    "iat_va": int(iat_match.group(1), 16),
                    "file": source.relative_to(ROOT).as_posix(),
                    "line": text.count("\n", 0, absolute_offset) + 1,
                    "source_line": text[absolute_offset:text.find("\n", absolute_offset)].strip(),
                })

    by_iat = {item["iat_va"]: item for item in imports}
    for function in functions.values():
        for call in function["imports"]:
            imported = by_iat.get(call["iat_va"])
            call["dll"] = imported["dll"] if imported else None
            call["name"] = imported["name"] if imported else None

    root = f"sub_{entry_va:08X}"
    reached: set[str] = set()
    pending = [root] if root in functions else []
    while pending:
        caller = pending.pop()
        if caller in reached:
            continue
        reached.add(caller)
        pending.extend(target for target in functions[caller]["calls"]
                       if target in functions and target not in reached)

    callsites_by_iat: dict[int, list[dict]] = collections.defaultdict(list)
    reached_iats: set[int] = set()
    for name, function in functions.items():
        for call in function["imports"]:
            call["function"] = name
            call["direct_callgraph_reachable_from_entry"] = name in reached
            callsites_by_iat[call["iat_va"]].append(call)
            if name in reached:
                reached_iats.add(call["iat_va"])
    return {
        "entry_function": root,
        "entry_function_present": root in functions,
        "generated_function_count": len(functions),
        "directly_reached_function_count": len(reached),
        "method_limit": "direct RECOMP_CALL graph only; does not prove runtime execution and omits indirect dispatch, callbacks, computed jumps and data-driven references",
        "import_callsites": {
            hex(iat): sorted(sites, key=lambda site: (site["file"], site["line"]))
            for iat, sites in sorted(callsites_by_iat.items())
        },
        "directly_reached_iat_vas": sorted(hex(iat) for iat in reached_iats),
    }


def registry_tables() -> tuple[dict[str, dict], list[str]]:
    tables: dict[str, dict] = {}
    pattern = re.compile(
        r"const\s+win32hle_shim\s+(win32hle_\w+)\s*\[\s*\]\s*=\s*\{(.*?)\};",
        re.S,
    )
    for source in RUNTIME.glob("*.c"):
        if source.name.endswith("_selftest.c"):
            continue
        text = source.read_text(encoding="utf-8", errors="replace")
        for table, body in pattern.findall(text):
            entries = re.findall(r"\{\s*\"([^\"]+)\"\s*,\s*([A-Za-z_]\w*)", body)
            tables[table] = {
                "source": source.relative_to(ROOT).as_posix(),
                "names": [name for name, _handler in entries],
                "entries": entries,
            }

    host = (RUNTIME / "host.c").read_text(encoding="utf-8")
    windows_registered = re.findall(r"win32hle_register\((win32hle_\w+)\)", host)
    # kernel32_ext is selected only in the #else branch of host.c.
    windows_registered = [t for t in windows_registered if t != "win32hle_kernel32_ext"]
    return tables, windows_registered


def compile_status(source: str | None, log_path: Path | None) -> str:
    if not source or not log_path or not log_path.exists():
        return "not included in compile probe"
    name = Path(source).name
    log = log_path.read_text(encoding="utf-8", errors="replace")
    if re.search(rf"FAILED: .*[/\\]{re.escape(name)}\.obj\s", log):
        return "compile failed in production probe"
    if re.search(rf"Building C object .*[/\\]{re.escape(name)}\.obj", log):
        return "compiled in production probe"
    return "not reached in production probe"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=ROOT / "local/oem-disc/GPOLICE.EXE")
    parser.add_argument("--out", type=Path, default=ROOT / "local/import-audit/oem-import-inventory.json")
    parser.add_argument("--compile-log", type=Path)
    args = parser.parse_args()
    parsed = parse_pe(args.exe)
    if parsed["machine"] != 0x14C or parsed["optional_header_magic"] != 0x10B:
        raise SystemExit("expected original PE32 i386 executable")

    tables, registered = registry_tables()
    reachability = generated_reachability(parsed["imports"], parsed["entry_point_va"])
    parsed["generated_reachability"] = reachability
    calls_by_iat = reachability["import_callsites"]
    all_names: dict[str, list[str]] = collections.defaultdict(list)
    windows_names: dict[str, list[str]] = collections.defaultdict(list)
    for table, spec in tables.items():
        for name in spec["names"]:
            all_names[name].append(table)
            if table in registered:
                windows_names[name].append(table)

    duplicate_names: dict[str, list[str]] = {}
    registered_shim_owners: dict[str, list[dict]] = collections.defaultdict(list)
    for table in registered:
        for name, handler in tables.get(table, {}).get("entries", []):
            registered_shim_owners[name].append({
                "table": table,
                "handler": handler,
                "source": tables[table]["source"],
            })
    dlls_by_name: dict[str, set[str]] = collections.defaultdict(set)
    for item in parsed["imports"]:
        if item["name"]:
            dlls_by_name[item["name"]].add(item["dll"])
    for name, dlls in dlls_by_name.items():
        if len(dlls) > 1:
            duplicate_names[name] = sorted(dlls)

    for item in parsed["imports"]:
        name = item["name"]
        item["aliases"] = duplicate_names.get(name, []) if name else []
        item["all_hle_tables"] = all_names.get(name, []) if name else []
        item["windows_registered_tables"] = windows_names.get(name, []) if name else []
        item["posix_only_tables"] = [t for t in item["all_hle_tables"] if t not in registered] if name else []
        source = None
        if item["windows_registered_tables"]:
            source = tables[item["windows_registered_tables"][0]]["source"]
        elif item["posix_only_tables"]:
            source = tables[item["posix_only_tables"][0]]["source"]
        item["implementation_source"] = source
        item["compile_status"] = compile_status(source, args.compile_log)
        sites = calls_by_iat.get(hex(item["iat_va"]), [])
        item["generated_direct_callsites"] = sites
        item["direct_callgraph_reachable_from_entry"] = any(
            site["direct_callgraph_reachable_from_entry"] for site in sites)
        if item["windows_registered_tables"]:
            item["category"] = "A" if name in TESTED_GUEST_APIS else "B"
        elif item["posix_only_tables"]:
            item["category"] = "C"
        else:
            item["category"] = "D"
        item["category_reason"] = {
            "A": "Windows-registered shim has guest-dispatched component-runtime coverage.",
            "B": "Windows-registered source handler exists; no end-to-end Windows runtime acceptance.",
            "C": "Handler appears only in a registry not selected by the Windows host.",
            "D": "No matching pcrecomp shim name was found in parsed tables.",
        }[item["category"]]
        item["host_dependencies"] = sorted({
            dependency
            for table in item["windows_registered_tables"] or item["posix_only_tables"]
            for dependency in DEPENDENCIES.get(table, [])
        })
        item["full_game_link_status"] = "not attempted; Windows game target remains disabled"

    summary = {
        category: sum(1 for item in parsed["imports"] if item["category"] == category)
        for category in "ABCDE"
    }
    parsed["inventory_method"] = "PE import descriptor/thunk parse; exact-name match against NULL-terminated HLE shim tables and the Windows host registration list; generated-C direct IAT callsites plus a RECOMP_CALL-only graph from the PE entrypoint. Neither static evidence layer establishes runtime execution."
    parsed["registered_windows_tables"] = registered
    parsed["duplicate_registered_shim_names"] = {
        name: owners for name, owners in sorted(registered_shim_owners.items())
        if len(owners) > 1
    }
    parsed["registered_windows_shim_count"] = sum(
        len(spec["entries"]) for table, spec in tables.items() if table in registered)
    parsed["table_count_parsed"] = len(tables)
    parsed["category_legend"] = {
        "A": "Windows-registered and guest-dispatched component-runtime tested",
        "B": "Windows-registered implementation exists, but integrated Windows runtime use is not accepted",
        "C": "Only a non-Windows/POSIX-selected implementation was found",
        "D": "No matching HLE table entry was found",
        "E": "No new HLE shim required by a verified contract (none assigned by this static scanner)",
    }
    parsed["category_counts"] = summary
    parsed["reachability_warning"] = "Direct generated-C IAT callsites and the direct-call graph from the PE entrypoint omit callbacks and indirect dispatch; they do not prove runtime execution. No game was launched for this inventory."
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(parsed, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"out": str(args.out), "imports": len(parsed["imports"]), "categories": summary}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
