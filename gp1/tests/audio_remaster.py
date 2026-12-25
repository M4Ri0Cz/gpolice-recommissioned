#!/usr/bin/env python3
"""Compare both native sample modes and rates with the approved English PC pack."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zlib

import numpy as np


def prepare_inputs(original, assets, manifest, inventory, levels, output):
    index = {}
    for bank in sorted(assets.glob('GP1Audio*.bin')):
        data = bank.read_bytes()
        assert hashlib.sha256(data).hexdigest() == manifest['packs'][bank.name]
        magic, count, index_crc, body_crc = struct.unpack_from('<8sIII', data)
        assert magic == b'GPSND003'
        rows = data[20:20+32*count]
        body = memoryview(data)[20+32*count:]
        assert (zlib.crc32(rows), zlib.crc32(body)) == (index_crc, body_crc)
        for size, crc, a, n, hi, b, m, lo in struct.iter_unpack('<8I', rows):
            assert (size, crc) not in index
            index[size, crc] = [(body[a:a+n], hi), (body[b:b+m], lo)]
    assert len(index) == 773
    with output.open('wb') as stream:
        for row, authored in zip(inventory['effects'], manifest['resources'], strict=True):
            with (original/row['container']).open('rb') as archive:
                archive.seek(row['record_offset']+20)
                source = archive.read(row['payload_bytes'])
            assert hashlib.sha256(source).hexdigest() == authored['source_sha256'] == row['payload_sha256']
            if source[:6] == b'SFXSTR':
                anchor = np.frombuffer(source, 'u1', offset=20)
                payload = source
            else:
                payload = source[:44+row['frames']*2]
                anchor = np.frombuffer(payload, 'u1')[45::2] ^ 128
            checks = [0]*8
            lengths = []
            for i, ((patch, crc), render) in enumerate(zip(index[len(payload), zlib.crc32(payload)], authored['renders'], strict=True)):
                rate = render['rate']
                n = (row['frames']*rate + row['rate_hz']-1)//row['rate_hz']
                lengths.append(n)
                codes = np.frombuffer(patch, 'u1') ^ anchor[np.arange(n)*row['rate_hz']//rate]
                assert zlib.crc32(codes) == crc and hashlib.sha256(codes).hexdigest() == render['code_sha256']
                checks[i] = crc
                checks[i+2] = zlib.crc32(((levels[codes]+32768)//256).astype('u1'))
                gain = {52032965: 0.158, 52099781: 0.188}.get(row['locator'])
                if gain:
                    scaled = np.sign(levels) * np.floor(abs(levels) * gain + 0.5)
                    nearest = abs(scaled[:, None] - levels[None, :]).argmin(axis=1)
                    codes = nearest[codes].astype('u1')
                checks[i+4] = zlib.crc32(codes)
                checks[i+6] = zlib.crc32(((levels[codes]+32768)//256).astype('u1'))
            stream.write(struct.pack('<11I', len(source), *lengths, *checks))
            stream.write(source)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    here = Path(__file__).resolve().parents[1]
    p.add_argument('--baseline', type=Path, default=here, help='Port tree with generated OEM code, snapshot and built libhle.a')
    p.add_argument('--manifest', type=Path, required=True, help='Report from the offline author')
    args = p.parse_args()
    base = args.baseline.resolve()
    funcs = ['sub_004A9F00','sub_004D6AE4','sub_004A7E6C','sub_004D801E','sub_004D8050','sub_004D80C0','sub_004D8104','sub_004D813C','sub_004D8178']
    bodies = {}
    for path in (base/'generated').glob('recomp_*.c'):
        source = path.read_text()
        for func in set(funcs)-bodies.keys():
            match = re.search(r'^void '+func+r'\(void\) \{.*?^\}', source, re.S|re.M)
            if match:
                bodies[func] = match[0]
    assert len(bodies) == len(funcs)
    with tempfile.TemporaryDirectory(prefix='gp1-take-three-') as tmp:
        scratch = Path(tmp)
        includes = [base/'third_party/pcrecomp/runtime/win32hle',base/'third_party/pcrecomp/runtime/recomp32',here/'src',Path('/usr/include/SDL2')]
        guest = scratch/'loader.c'
        guest.write_text('#define RECOMP_GENERATED_CODE\n#include "recomp_types.h"\n#include "win32hle.h"\n' +
                         '\n'.join('void '+f+'(void);' for f in funcs+['sub_004AA0D7'])+'\n'+'\n'.join(bodies[f] for f in funcs))
        exe = scratch/'fixture'
        subprocess.run(['cc','-std=gnu11','-O2','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
                        *['-I'+str(path) for path in includes],str(guest),str(here/'tests/audio_remaster_fixture.c'),
                        str(here/'src/audio_remaster.c'),str(base/'src/snapshot.c'),str(base/'build/libhle.a'),
                        '-l:libSDL2-2.0.so.0','-l:libSDL2_ttf-2.0.so.0','-lpthread','-lm','-lz','-o',str(exe)],check=True)
        levels = np.array([int(v) for v in re.findall(r'-?\d+', (here/'src/audio_levels.inc').read_text().split('*/')[1])])
        fixture = scratch/'cases.bin'
        prepare_inputs(base/'local/oem-disc',here/'assets/audio',json.loads(args.manifest.read_text()),
                       json.loads((base/'evidence/audio-source-inventory-20261103.json').read_text()),levels,fixture)
        env = dict(os.environ,HOME=str(scratch),XDG_CONFIG_HOME=str(scratch/'config'),SDL_AUDIODRIVER='dummy',SDL_VIDEODRIVER='dummy')
        for candidate, present in [(here/'build/gpolice-native',True),(exe,False)]:
            subprocess.run([str(exe),str(candidate),str(base/'local/original-v2.gpn'),str(fixture),str(int(present))],check=True,env=env)
        # Exercise a broken final shard after the other seven pass validation.
        audio = scratch/'assets/audio'
        audio.mkdir(parents=True)
        fake = scratch/'build/gpolice-native'
        fake.parent.mkdir()
        fake.touch()
        for bank in (here/'assets/audio').glob('GP1Audio*.bin'):
            if bank.name == 'GP1Audio7.bin':
                (audio/bank.name).write_bytes(bank.read_bytes()[:512])
            else:
                (audio/bank.name).symlink_to(bank)
        subprocess.run([str(exe),str(fake),str(base/'local/original-v2.gpn'),str(fixture),'0'],check=True,env=env)

if __name__ == '__main__':
    main()
