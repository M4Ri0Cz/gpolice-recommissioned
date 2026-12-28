"""The pictures of the cards (shared/fx_card.h, src/render/fx_card_parts.h) and their places in the one atlas.

Our own drawings: fire_pictures.py, beacon_pictures.py and small_pictures.py work them out from seeded noise. The atlas is 2048 x 1024
texels, 16 x 8 places of 128 x 128. A place holds one picture, or 2 x 2 or 4 x 4 smaller ones ("parts"). PLACES is the
layout: name, first place, places, parts a side. A set without pictures yet keeps its places black. The beacon's stand
at the end with a free place all round them: their smaller levels reach the rim of their places (fx_card_parts.h),
and no fire may take light from there.

The pictures are kept in card_pictures.bin, packed by zlib, because the noise is not the same to the last bit with
every numpy: 1.26 makes the designs exactly, the 2.x inside Blender 5.2 does not. So:

    python3 scripts/card_pictures.py          makes every picture and writes card_pictures.bin
    python3 scripts/card_pictures.py --check  makes every picture and compares

Both, and load(), which scripts/weapon_fx_blender.py bakes from, check every set against SUMS, the designs' checksums.
"""
import hashlib
import sys
import zlib
from pathlib import Path

import numpy as np

PACKED = Path(__file__).resolve().with_name('card_pictures.bin')

PLACE, COLUMNS, ROWS = 128, 16, 8
PLACES = [('expla', 0, 13, 1), ('xo', 13, 10, 1), ('1klam', 23, 16, 1), ('2klam', 39, 16, 1), ('3klam', 55, 16, 1), ('4klam', 71, 16, 1),
          ('fbmb', 87, 16, 1),
          ('small_ember', 113, 1, 2),   # three knots of fire, and in the last quarter two stars, one over the other
          ('beacon_puff_green', 119, 2, 4), ('beacon_puff_blue', 121, 2, 4), ('beacon_puff_red', 123, 2, 4),
          ('beacon_heart_green', 125, 1, 2), ('beacon_heart_blue', 126, 1, 2), ('beacon_heart_red', 127, 1, 2)]
# The beacon's puff: four variants of eight moments, `at` in the original's frames, black at `end`; the original's quad
# is `fill` of the card. Its heart: a loop of four pictures. (beacon_pictures.py)
BEACON = dict(variants=4, at=(.5, 1., 1.5, 2., 2.5, 3.5, 4.5, 5.5), end=6., fill=.85, loop=4)
SUMS = {
    'expla': 'bce52587143f1e2dab3a3673f0e98af2dec82a6a285c1d29b292eac12ee16094',
    'xo': '5a92fe6492c97ac6bca56a41b751ae213d35856e777878048977c233d7c5f134',
    '1klam': '569035b678089f4dd89623c774fe7d0e2018191242970b1cde7ea0fe53d3e9f8',
    '2klam': '577b3dab2d64239e20838c809232d2103526e2e4267141f6333d2256998d9b77',
    '3klam': 'ef45fc3d9a0c6067739d18f331821328984d91f3fe133d3c328cd52b63e5f7ff',
    '4klam': '4ad56604b7f8e7c4510b06e96cd0d9d735ffe29447add33f2494ac3754b14dac',
    'fbmb': 'c3fb54d1ddbd34eff87f987c798db7d2d419b812849c3a29aec83d403fabac55',
    'small_ember': '63c97056d741d948d8fa7003f48ad8dd76d5ee440fb9f512476fae8d584b1913',
    'beacon_puff_green': '26d6f2e49c9aa94ca7a42656dd92ca483d5fcdc178aef5533addfe26ff033d33',
    'beacon_puff_blue': '2cf680496bfc852b1e2a77af15ef4e03974bcbd86da672079f6676b867bcb1c7',
    'beacon_puff_red': 'fc793325019ed14fa7783481cb147ae43dcafd23b2442818add7c0adb4e2ef87',
    'beacon_heart_green': 'ebcfdec0c101a55563796f2c18daab64579e3994f46ff428c41fdb4a832946ae',
    'beacon_heart_blue': '507c5882c2b2eca7bdde3522f380a72009b4241940f904a841ee86f51610a622',
    'beacon_heart_red': 'fe079e910c4eddfe4d25fe13e86d4d06c741eb09e798d4c94933670774608abe',
}


def pictures(name):
    """A set's places, uint8, places x 128 x 128 x 3."""
    if name.startswith('beacon_'):
        import beacon_pictures as b
        assert BEACON == dict(variants=b.VARIANTS, at=tuple(b.PUFF_AT), end=b.PUFF_END, fill=b.PUFF_FILL, loop=b.HEART_LOOP)
        kind, colour = name.split('_')[1:]
        return b.place(b.bake_puffs(colour), b.PUFF_CELL) if kind == 'puff' else b.place(b.bake_hearts(colour), b.HEART_CELL)
    if name == 'small_ember':
        import small_pictures
        return small_pictures.build()['ember'][None]
    import fire_pictures
    return fire_pictures.bake(name)


def sets():
    """The sets that have pictures: (name, first place, places, parts a side)."""
    used = set()
    for name, at, places, _ in PLACES:
        assert at + places <= COLUMNS * ROWS and not used & set(range(at, at + places)), name
        used |= set(range(at, at + places))
    return [row for row in PLACES if row[0] in SUMS]


def verify(name, texels, parts):
    digest = hashlib.sha256(texels.tobytes()).hexdigest()
    assert digest == SUMS[name], f'{name}: these pictures differ from the design ({digest})'
    # Nothing lies on the rim of a picture, so that a card never ends in a line of light.
    side = PLACE // parts
    rim = texels.reshape(-1, parts, side, parts, side, 3)
    assert not rim[:, :, (0, -1)].any() and not rim[:, :, :, :, (0, -1)].any(), name


def build():
    """Every set's texels, one place after the other, made anew."""
    texels = []
    for name, _, places, parts in sets():
        a = pictures(name)
        assert a.shape == (places, PLACE, PLACE, 3) and a.dtype == np.uint8, (name, a.shape)
        verify(name, a, parts)
        texels.append(a)
    return np.concatenate(texels)


def load():
    """The sets, their texels and the packed bytes, from card_pictures.bin."""
    packed = PACKED.read_bytes()
    texels = np.frombuffer(zlib.decompress(packed), np.uint8).reshape(-1, PLACE, PLACE, 3)
    at = 0
    for name, _, places, parts in sets():
        verify(name, texels[at:at + places], parts)
        at += places
    assert at == len(texels)
    return sets(), texels, packed


if __name__ == '__main__':
    made = build()
    if '--check' in sys.argv[1:]:
        assert np.array_equal(made, load()[1])
        print('card_pictures.bin holds what the generators make')
    else:
        PACKED.write_bytes(zlib.compress(made.tobytes(), 9))
        print('card_pictures.bin', PACKED.stat().st_size, 'bytes,', len(made), 'places')
