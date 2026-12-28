#!/usr/bin/env python3
"""native/mission/hit_part_art.inc: the pictures of the ring, the light rays and the knots of fire (hit_parts.hpp) with
their places, from smallgen.py beside this file, which is the design's own code and holds no game data.
    build-hit-parts.py            writes the file
    build-hit-parts.py --check    fails when the file is not what smallgen.py gives
Two blocks of 128 x 128 side by side (the knots on the left, the ring and the rays on the right) with their own smaller
copies down to 8 x 8, packed with zlib and compared unpacked, so another zlib does not make a difference. The two sparks on
the left block are the first game's. Needs numpy; the game's build does not run it."""
import hashlib, re, sys, zlib
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE)); sys.dont_write_bytecode = True
import smallgen
OUT = HERE.parents[1] / 'native/mission/hit_part_art.inc'
# What the design was judged with (its SHA256SUMS): each block with its five levels.
SUMS = dict(ember='c9963a6127fbceba02502309d08fc38196d11376f956df7147e620e164c883b7', ring='0f235a3e443bc91fe68f760e24a0c4ba76f526f464ed8fdef89d06ecda791d8a')
LEFT = dict(ember=0, ring=128)
ORDER = 'ring_in ring_out thin0 thin1 med0 med1 fan0 fan1 knot0 knot1 knot2'.split()

def levels():
    blocks = smallgen.build(); every = {n: smallgen.levels(blocks[n]) for n in LEFT}
    for n, sum_ in SUMS.items():
        assert hashlib.sha256(b''.join(l.tobytes() for l in every[n])).hexdigest() == sum_, f'{n}: not the picture of the design'
    return b''.join(np.concatenate(pair, 1).tobytes() for pair in zip(every['ember'], every['ring']))

def place(n): b, x, y, w, h = smallgen.CELLS[n]; return '{%d,%d,%d,%d}' % (x + LEFT[b], y, w, h)
def text(s, packed):
    v = [str(b) for b in packed]; rows = ',\n'.join(','.join(v[i:i + 40]) for i in range(0, len(v), 40))
    return ('// Made by tools/hit-parts/build-hit-parts.py: do not edit. Our own drawing, by formula; no game data.\n'
            f'constexpr jets::Place places[CELLS]={{{",".join(place(n) for n in ORDER)}}};   // {",".join(n.upper() for n in ORDER)}\n'
            f'constexpr unsigned ART_BYTES={len(s)},ART_PACKED={len(packed)};   // both blocks and their smaller copies, RGB, rows top to bottom\n'
            f'constexpr std::uint8_t art_packed[]={{\n{rows}}};\n')

if __name__ == '__main__':
    s = levels()
    if '--check' in sys.argv:
        have = OUT.read_text(); packed = bytes(int(v) for v in re.search(r'art_packed\[\]=\{\n(.*?)\};', have, re.S).group(1).replace('\n', '').split(','))
        same = zlib.decompress(packed) == s and text(s, packed) == have
        print('hit_part_art.inc', 'is what smallgen.py gives' if same else 'DIFFERS from what smallgen.py gives'); sys.exit(not same)
    packed = zlib.compress(s, 9); OUT.write_text(text(s, packed)); print(f'{OUT.name}: {len(s)} bytes, {len(packed)} packed')
