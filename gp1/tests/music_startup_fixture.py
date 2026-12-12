"""Extract hash-pinned OEM music init/pause/resume functions; never edit generated/."""
import argparse
import hashlib
import json
from pathlib import Path
import re
from lifted_fixture_abi import archived_body_from_current

ROOT = Path(__file__).resolve().parents[1]
EXE_SHA = '7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
SOURCES = {
    '004126D0': ('0010', '91301b3994f8809f9027c857055403a2778f1338a129b3028d933cc3bbb743b2'),
    '0041276C': ('0010', 'a3f98e4d7774003f1a6c4392609829ffe61b8e45860db2bcba43fa416dd1f406'),
    '00412858': ('0010', '7c7f65898affd5db42f81618cce78d198f5ab31827223c8b31d7fff355b867a0'),
    '00412894': ('0010', '3e680456be542c2359183f51669748a8aaf0c305a7382323be4736d3a5fcf7f5'),
    '004128B0': ('0011', 'cdf95a87a2e4586ed0483a54adacc058ab73af12561f0ca077cc54f4e4ff19d9'),
    '00412B74': ('0011', '91620d5340f05f8980534cc44bb36fe1ebf35547fd1d3921d6a4ad66aee1b047'),
    '00412C08': ('0011', '9a2ff8a926d78512686f53ce8682d82c742e3e5306d993fba34909d0e1f0f289'),
    '00412F94': ('0011', 'e0138c289db3bff4762548bd7deeda79ea0d5e4487aab084c1586967cbf29e61'),
    '00482371': ('0082', 'cde9fb207c5f9f696141cfe030642f896fed6420fa13874dd018ecd02975ae54'),
    '00482396': ('0082', '6ec144f2f0e05998538c17ef1e3ec51365477a5f9a62d9a0e78a95cce43eeff1'),
    '004C3430': ('0135', 'cc7ce2514cb262dd94752935b001d3daf6d2e1980b22fafafd88109f43b136ce'),
    '004C3467': ('0135', '009017308e6adc8f8aa02b759f92badbbfd10a23286b20a73b316d6dd691e0aa'),
}


def fixture(exe, generated):
    if hashlib.sha256(exe.read_bytes()).hexdigest() != EXE_SHA:
        raise ValueError('Unsupported OEM executable')
    files = {}; bodies = []
    for address, (unit, expected) in sorted(SOURCES.items()):
        if unit not in files:
            files[unit] = (generated / ('recomp_' + unit + '.c')).read_text(encoding='utf-8')
        matches = list(re.finditer(r'^void sub_' + address + r'\(void\) \{.*?^\}', files[unit], re.M | re.S))
        if len(matches) != 1 or hashlib.sha256(archived_body_from_current(matches[0][0],int(address,16)).encode()).hexdigest() != expected:
            raise ValueError('Unrecognized OEM function sub_' + address)
        match = matches[0]
        if any(call[4:] not in SOURCES for call in re.findall(r'RECOMP_CALL\((\w+)\)', match[0])):
            raise ValueError('Unexpected original function dependency')
        bodies.append(match[0])
    declarations = '\n'.join('void sub_' + address + '(void);' for address in sorted(SOURCES))
    return ('#define RECOMP_GENERATED_CODE\n#include "recomp_types.h"\n' + declarations + '\n' +
            '\n\n'.join(bodies) + '\n'
            'static void init_entry(void){g_eax=123;g_edx=0;sub_004126D0();}\n'
            'const recomp_dispatch_entry_t recomp_dispatch_table[]={\n'
            '{0x004126D0u,init_entry},{0x00412894u,sub_00412894},{0x004128B0u,sub_004128B0}};\n'
            'const uint32_t recomp_dispatch_count=3;\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, required=True)
    parser.add_argument('--generated', type=Path, default=ROOT / 'generated')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    source = fixture(args.exe, args.generated)  # Validate every input before writing.
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if not args.output.exists() or args.output.read_text(encoding='utf-8') != source:
        args.output.write_text(source, encoding='utf-8', newline='\n')
    args.output.with_suffix('.json').write_text(json.dumps({'oem_exe_sha256': EXE_SHA,
        'original_function_hashes': SOURCES, 'production_guest_entry_executed': False}, indent=2), encoding='utf-8')


if __name__ == '__main__':
    main()
