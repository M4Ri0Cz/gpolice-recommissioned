#!/usr/bin/env python3
"""native/mission/jet_art.inc: the pictures of the jets, the muzzle flash, the exhaust stars and the Raptor's flame
(jet_cards.hpp) with their places, from jetgen.py beside this file, which is the design's own code and holds no game data.
    build-jets.py            writes the file
    build-jets.py --check    fails when the file is not what jetgen.py gives
The block is 256 x 256 with its own smaller copies down to 16 x 16 (below that two pictures would share a texel), packed with zlib
and compared unpacked, so another zlib does not make a difference. Needs numpy; the game's build does not run it."""
import hashlib, re, sys, zlib
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE)); sys.dont_write_bytecode = True
import jetgen
OUT = HERE.parents[1] / 'native/mission/jet_art.inc'
LEVELS = 5
# What the design was judged with (its SHA256SUMS): level 0, and all nine levels.
SUMS = ('d4f0b8a536f694fc0cbc2ddb45d4d01ae04228dd38cc25812c4aae884198e096', 'ab3a2e3421863d48eb5d422f67806d9ea8efa76996409f360135ce3f69117b3a')
ORDER = 'tongue0 tongue1 tongue2 tongue3 star0 star1 exh_rose exh_white needle pod0 pod1 mid0 mid1 cap_pod cap_mid knots gout0 gout1 gout2 burst'.split()

def levels():
    a = jetgen.atlas(); every = [l.tobytes() for l in jetgen.levels(a)]
    assert hashlib.sha256(every[0]).hexdigest() == SUMS[0] and hashlib.sha256(b''.join(every)).hexdigest() == SUMS[1], 'not the pictures of the design'
    return b''.join(every[:LEVELS])

def text(s, packed):
    assert sorted(ORDER) == sorted(jetgen.CELLS)
    names = ','.join(n.upper() for n in ORDER); v = [str(b) for b in packed]
    rows = ',\n'.join(','.join(v[i:i + 40]) for i in range(0, len(v), 40))
    return ('// Made by tools/jets/build-jets.py: do not edit. Our own drawing, by formula; no game data.\n'
            f'constexpr Place places[CELLS]={{{",".join("{%d,%d,%d,%d}" % jetgen.CELLS[n] for n in ORDER)}}};   // {names}\n'
            f'constexpr unsigned ART_BYTES={len(s)},ART_PACKED={len(packed)};   // the block and its smaller copies, RGB, rows top to bottom\n'
            f'constexpr std::uint8_t art_packed[]={{\n{rows}}};\n')

if __name__ == '__main__':
    s = levels()
    if '--check' in sys.argv:
        have = OUT.read_text(); packed = bytes(int(v) for v in re.search(r'art_packed\[\]=\{\n(.*?)\};', have, re.S).group(1).replace('\n', '').split(','))
        same = zlib.decompress(packed) == s and text(s, packed) == have
        print('jet_art.inc', 'is what jetgen.py gives' if same else 'DIFFERS from what jetgen.py gives'); sys.exit(not same)
    packed = zlib.compress(s, 9); OUT.write_text(text(s, packed)); print(f'{OUT.name}: {len(s)} bytes, {len(packed)} packed')
