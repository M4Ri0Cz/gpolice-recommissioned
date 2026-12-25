#!/usr/bin/env python3
"""Guard the object projection branches in all three lifted setup paths."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import tempfile

from integrate_projection import ROOT, SHA, verify

INCLUDE = '#include "../src/projection_range.h"\n'
HEADER = '#include "recomp_types.h"\n'
# This earlier pass supplies a stable anchor even when later hooks insert
# declarations immediately after recomp_types.h.
ANCHOR = '#include "../src/world_options.h"\n'
HOOK = 'gp_object_projection_safe'
PENDING = '.projection-range.pending'
# The X entry and the separate Y-only entry are distinct guest call targets.
NORMAL = "487988 487B41 487B4A 487BAB 487BE8 487C1C 487C50 487C88 487CFD 487D9D 487DCD 487DFD 487E27 487E37 487E4D 487E5A 487EC5"
DEBRIS = "48E6C4 48EBB2 48EC08 48EC42 48EC81 48ED47"
TAIL = "48ED68 48ED89 48EE04 48EE5F"
# Compare PC, focal word, containing unit and entry points, SHA-256 of the
# original generated block from its loop label through the signed multiply.
SITES = {
    0x487ECF: (0x53E05C, {86: NORMAL}, "5770da84900f1a0e38cc7d574df13df2a47d8a37db7a488f3dddca40cde24d81"),
    0x487F14: (0x53E05E, {86: NORMAL + " 487F0A"}, "dd947652b34f811d8ad94d0754ccb3181c149b0416f0196b49cc8d7f47aef25d"),
    0x48EE69: (0x53E05C, {89: DEBRIS, 90: TAIL}, "9cf0a5b60a92bc83d58f7dfb65d70a07a64bd53ec6b4dda7c28f1d78c3051cd8"),
    0x48EEAE: (0x53E05E, {89: DEBRIS, 90: TAIL + " 48EEA4"}, "1909693d2595ef1849075826b07a98a9d6743fe7b09014743ba9044025b449d2"),
    0x48F184: (0x53E05C, {90: "48EF80"}, "4c0d1b0bf2bc3bbf721b049ab9eb31f33a0d9190cff5a5f632a5c67479810329"),
    0x48F1C9: (0x53E05E, {90: "48EF80"}, "291781cc567685a9bdc740a0108f3c4a2153001e460c05fefd07611958b8c64d"),
}
UNITS = {f'recomp_{unit:04d}.c' for _, owners, _ in SITES.values() for unit in owners}
OLD = 'CMP_LE(_flag_a, _flag_b)'
ENTRY = re.compile(r'^void sub_00([0-9A-F]{6})\(void\) \{', re.M)


def plan_unit(name, source):
    """Accept only the exact original unit sites or the complete guarded form."""
    unit = int(name[7:11])
    expected = Counter((pc, owner) for pc, (_, owners, _) in SITES.items()
                       for owner in owners.get(unit, '').split())
    found = Counter()
    edits = []
    entries = list(ENTRY.finditer(source))
    for index, entry in enumerate(entries):
        end = entries[index + 1].start() if index + 1 < len(entries) else len(source)
        for pc, (focal, _, digest) in SITES.items():
            marker = f'/* 0x{pc:08X}: cmp eax, 0x632ea0 */'
            at = source.find(marker, entry.end(), end)
            if at < 0:
                continue
            found[pc, entry[1]] += 1
            start = source.rfind(f'\nL_{pc-10:08X}:', entry.end(), at)
            mul = source.find(': imul ', at, end)
            stop = source.find('\n', mul, end)
            guarded = f'{HOOK}(_flag_a, MEM16(0x{focal:X}))'
            block = source[start + 1:stop].replace(guarded, OLD)
            if start < 0 or mul < 0 or stop < 0 or hashlib.sha256(block.encode()).hexdigest() != digest:
                raise ValueError(f'{name} {entry[1]}: unexpected projection loop at {pc:06X}')
            edits.append((start + 1, stop, block.replace(OLD, guarded)))
    if (found != expected or source.count('0x00632EA0u') != 2 * len(edits)
            or source.count(HEADER) != 1 or source.count(ANCHOR) != 1):
        raise ValueError(f'{name}: unexpected projection aliases or register header')
    result = source
    for start, end, replacement in sorted(edits, reverse=True):
        result = result[:start] + replacement + result[end:]
    if HOOK not in source and 'projection_range.h' not in source:
        result = result.replace(ANCHOR, INCLUDE + ANCHOR)
    elif (result != source or source.count(HOOK) != len(edits)
          or source.count(INCLUDE) != 1 or source.count('projection_range.h') != 1
          or INCLUDE + ANCHOR not in source or source.index(INCLUDE) > entries[0].start()):
        raise ValueError(f'{name}: partial or unknown projection guard')
    return result


def publish(directory, updates):
    # A killed process leaves the marker in place so builds fail closed.
    marker = directory / PENDING
    marker.mkdir()
    with tempfile.TemporaryDirectory(dir=marker) as stage:
        for path, (before, after) in updates.items():
            (Path(stage) / path.name).write_text(after)
            (Path(stage) / (path.name + '.old')).write_text(before)
        written = []
        try:
            for path in updates:
                (Path(stage) / path.name).replace(path)
                written.append(path)
        except OSError:
            for path in reversed(written):
                (Path(stage) / (path.name + '.old')).replace(path)
            raise
    marker.rmdir()


def integrate(directory, *, check=False, require_applied=False, build=False):
    if (directory / PENDING).exists():
        raise ValueError('Interrupted projection update. Regenerate into a clean directory.')
    paths = {directory / name for name in UNITS}
    if not build:
        for path in directory.glob('recomp_*.c'):
            if path not in paths and re.search(rb'0x00632EA0u|gp_object_projection_|projection_range\.h', path.read_bytes()):
                raise ValueError(f'{path.name}: unexpected projection site')
    updates = {}
    for path in sorted(paths):
        source = path.read_text()
        result = plan_unit(path.name, source)
        if source != result:
            updates[path] = source, result
    if updates and (len(updates) != len(paths) or require_applied or build):
        raise ValueError('Missing or mixed projection guards. Run scripts/lift.sh on a clean tree.')
    if updates and not check:
        publish(directory, updates)
    return {'original_sha256': SHA, 'copies': {f'{pc:08X}': sum(len(v.split()) for v in owners.values())
            for pc, (_, owners, _) in SITES.items()}, 'changed_files': len(updates), 'check_only': check}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generated', type=Path, default=ROOT / 'generated')
    parser.add_argument('--exe', type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--check', action='store_true', help='dry run')
    mode.add_argument('--verify', action='store_true', help='require every guard, without writing')
    mode.add_argument('--build', action='store_true', help='verify the three affected units without disc input')
    args = parser.parse_args()
    if args.exe:
        verify(args.exe)
    elif not (args.build or args.verify):
        parser.error('--exe is required to plan or apply a change')
    print(json.dumps(integrate(args.generated, check=args.check or args.verify or args.build,
                               require_applied=args.verify, build=args.build), indent=2))
