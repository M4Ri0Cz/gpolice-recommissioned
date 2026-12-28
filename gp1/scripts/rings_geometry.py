#!/usr/bin/env python3
"""The rings' geometry: flat bands of one quad a segment, textured from the ring atlas (rings_atlas.py).

The note is ../../notes/RINGS.md. Every function returns one piece as (pos, uv, colour, triangles):
positions in the units of the original shape at scale 256 in the XY plane (+Z the ring's axis), texture
coordinates in texels of the atlas' level 0 (divide by 256), corner colours 0 to 1, corner indices.
All pieces of one effect go into one draw: one texture, added to the picture, texel times corner colour.
numpy only. Nothing here depends on the view but two things of the wall's ring: its arcs have 16 segments
in place of 32 below 96 px of line radius, and its filaments are left out below 20 px.
"""
import numpy as np
import rings_atlas as atlas

TAU = 2 * np.pi

# Levels of the shockwave's two strips at progress 0, .1, ... 1: printed by rings_atlas.py.
SHOCK_YOUNG_LEVEL = (1.0, 0.9892, 0.9287, 0.8626, 0.8007, 0.736, 0.663, 0.5898, 0.5117, 0.436, 0.3587, 0.2864, 0.2168, 0.1549, 0.0996, 0.0542, 0.0198, 0.0, 0.0, 0.0, 0.0)
SHOCK_OLD_LEVEL = (0.0, 0.0147, 0.0427, 0.0782, 0.1197, 0.165, 0.2107, 0.2566, 0.2984, 0.3368, 0.3659, 0.3881, 0.3965, 0.3943, 0.3729, 0.3334, 0.2647, 0.1804, 0.1061, 0.0235, 0.0)
# Brightness of the line of a PLASMA ring of each age (progress 0, 1/31, ... 1) over the first: printed by rings_atlas.py.
LANCE_LIGHT = (1.0, 0.9756, 0.9499, 0.9198, 0.8903, 0.8608, 0.8314, 0.8062, 0.7968, 0.7882, 0.7789, 0.7693, 0.7598, 0.7501, 0.7412, 0.7325, 0.7233, 0.6808, 0.6314, 0.5842, 0.5445, 0.4845, 0.424, 0.4245, 0.4265, 0.3937, 0.3695, 0.3335, 0.294, 0.2549, 0.2244, 0.1869)
WASH_SEGMENTS = 16
ARC_SEGMENTS = 32
FILAMENTS = 7
FILAMENT_STEP_MS = 53.0     # a filament takes a new shape and brightness this often
SKIP = 1.0 / 510            # a piece whose level is below this is not drawn


def band(inner, outer, segments, turn, cell, v0, v1, level, each=False):
    """A band of 'segments' quads between corners on the circles 'inner' and 'outer', the first at the angle
    'turn'. u runs from the inner corners to the outer ones over the content of 'cell'. v runs round the
    ring from v0 to v1 (texels within the cell); with each=True it runs from v0 to v1 over one segment and
    back over the next, and every second quad is cut along its other diagonal, so that all segments show
    the cell alike. A quad is cut from its second inner corner to its first outer one."""
    x, y, w, h = atlas.CELLS[cell]
    a = turn + TAU * np.arange(segments + 1) / segments
    ring = np.stack([np.cos(a), np.sin(a), np.zeros_like(a)], -1)
    pos = np.concatenate([ring * inner, ring * outer])
    if each:
        v = y + np.where(np.arange(segments + 1) % 2 == 0, v0, v1)
    else:
        v = y + v0 + (v1 - v0) * np.arange(segments + 1) / segments
    left, right = x + atlas.GUTTER, x + w - atlas.GUTTER
    uv = np.concatenate([np.stack([np.full(segments + 1, float(left)), v], -1), np.stack([np.full(segments + 1, float(right)), v], -1)])
    n = segments + 1
    tris = []
    for i in range(segments):
        if each and i % 2:
            tris += [(i, i + 1, n + i + 1), (i, n + i + 1, n + i)]
        else:
            tris += [(i, i + 1, n + i), (i + 1, n + i + 1, n + i)]
    colour = np.ones((2 * n, 3)) * np.asarray(level, float)
    return pos, uv, colour, np.array(tris, int)


def join(pieces):
    pos, uv, colour, tris, base = [], [], [], [], 0
    for p, t, c, i in pieces:
        pos.append(p); uv.append(t); colour.append(c); tris.append(i + base)
        base += len(p)
    if not pos:
        return np.zeros((0, 3)), np.zeros((0, 2)), np.zeros((0, 3)), np.zeros((0, 3), int)
    return np.concatenate(pos), np.concatenate(uv), np.concatenate(colour), np.concatenate(tris)


# --------------------------------------------------------------- shockwave --
def shock_ring(progress, pixels=0.0, seed_turn=0.0):
    """One wave: two bands of 16 quads, the young strip and the old one, each on its own corners (SHOCK_BAND), at every size.
    progress = (frame + part) / 10 as the engine counts it; seed_turn = the ring's own turn (radians, from
    its seed, fixed for its life). Scale the positions by the engine's scale / 256. A strip whose level is
    under SKIP is left out."""
    turn = seed_turn + atlas.SHOCK_DRIFT * progress       # the front's clouds drift: the whole ring turns
    k = float(np.clip(progress, 0, 1)) * 20
    first = min(int(k), 19)
    pieces = []
    for cell, table in (('shock_young', SHOCK_YOUNG_LEVEL), ('shock_old', SHOCK_OLD_LEVEL)):
        level = table[first] * (1 - (k - first)) + table[first + 1] * (k - first)
        if level >= SKIP:
            pieces.append(band(atlas.SHOCK_BAND[cell][0] * atlas.SHOCK_UNIT, atlas.SHOCK_BAND[cell][1] * atlas.SHOCK_UNIT, atlas.SHOCK_SEGMENTS, turn, cell,
                               atlas.SHOCK_PAD + 0.5, atlas.SHOCK_PAD + 0.5 + atlas.SHOCK_PERIOD, level))
    return join(pieces)


# ------------------------------------------------------------- PLASMA ring --
def plasma_line(progress, turn=0.0):
    """Line and ember of a PLASMA ring of any age, on the lance and at the wall: one band of 12 quads at
    every size. progress = (variant + time in this shape / the shape's duration) / 5. The ring shows the
    age it has last reached (the cell of that age), dimmed to the brightness its line has between that age
    and the next (LANCE_LIGHT), so that it fades evenly."""
    stops = atlas.LANCE_STOPS
    p = float(np.clip(progress, 0, 1))
    age = max([i for i in range(atlas.LANCE_AGES - 1) if stops[i] <= p] or [0])       # the last cell reached; the last stop is never shown, only faded towards
    part = min(1.0, max(0.0, (p - stops[age]) / (stops[age + 1] - stops[age])))
    level = min(1.0, (LANCE_LIGHT[age] * (1 - part) + LANCE_LIGHT[age + 1] * part) / LANCE_LIGHT[age])
    if level < SKIP:
        return join([])
    top = age % atlas.LANCE_COLUMN * atlas.LANCE_ROWS + 0.5        # the middle of the cell's first row
    return band(atlas.PLASMA_BAND[0] * atlas.PLASMA_LINE, atlas.PLASMA_BAND[1] * atlas.PLASMA_LINE, atlas.PLASMA_SEGMENTS, turn,
                ('lance', 'lance_b')[age // atlas.LANCE_COLUMN], top, top + atlas.LANCE_ROWS - 1, level, each=True)


def lance_ring(progress, pixels=0.0):
    """One of the seventeen: the line's band and nothing else, no turn."""
    return plasma_line(progress)


def hashed(*keys):
    """An even number in 0 to 1 from whole numbers (the same on every system)."""
    h = 2166136261
    for k in keys:
        h = ((h ^ (int(k) & 0xffffffff)) * 16777619) & 0xffffffff
        h ^= h >> 15
    h = (h * 2246822519) & 0xffffffff
    h ^= h >> 13
    return h / 4294967296.0


def filament_table():
    """Each filament's place round the ring (radians), reach (line radii), lean, birth and death (progress):
    the accepted mesh's seven."""
    rng = np.random.default_rng(8231)
    rows = []
    for k in range(FILAMENTS):
        rows.append((TAU * (k + rng.uniform(-0.3, 0.3)) / FILAMENTS, rng.uniform(0.22, 0.52), rng.uniform(-0.5, 0.5),
                     rng.uniform(0.0, 0.1), rng.uniform(0.28, 0.42)))
        rng.uniform(-1, 1, (16, 6))        # the mesh's own draws for this filament, passed over
    return rows


FILAMENT_TABLE = tuple(tuple(round(float(v), 4) for v in row) for row in filament_table())


def wall_ring(progress, pixels, seed_turn=0.0, time_ms=0.0, flicker=1.0, seed=0):
    """The ring at the wall: line and ember, wash, two sets of arcs, filaments. time_ms = time since the
    ring began; flicker = the toolbox's flicker for this frame (arcs and filaments); seed = the hit's seed."""
    p = float(np.clip(progress, 0, 1))
    L = atlas.PLASMA_LINE
    pieces = []
    if p < 13 / 15:
        level = (1 - p) ** 1.2
        if level >= SKIP:
            pieces.append(band(atlas.PLASMA_WASH[0][0] * L, atlas.PLASMA_WASH[-1][0] * L, WASH_SEGMENTS, seed_turn, 'wash',
                               atlas.WASH_PAD + 0.5, atlas.WASH_PAD + 0.5 + atlas.WASH_PERIOD, level))
    half = float(atlas.by_age(atlas.PLASMA_ARC_HALF, p))
    level = (1 - p) ** 1.3 * min(1.0, 0.35 + p * 6) * flicker
    if level >= SKIP:
        for cell, (_, run) in zip(('arcs_a', 'arcs_b'), atlas.PLASMA_ARCS):
            pieces.append(band((1 - half) * L, (1 + half) * L, ARC_SEGMENTS if pixels >= 96 else ARC_SEGMENTS // 2, seed_turn + run * p, cell,
                               atlas.SHOCK_PAD + 0.5, atlas.SHOCK_PAD + 0.5 + atlas.SHOCK_PERIOD, level))
    pieces.append(plasma_line(p, seed_turn))
    if p < 6 / 15 and pixels >= 20:
        step = int(time_ms // FILAMENT_STEP_MS)
        for k, (start, reach, lean, born, dies) in enumerate(FILAMENT_TABLE):
            life = float(np.clip((p - born) / 0.06, 0, 1) * np.clip((dies - p) / 0.1, 0, 1))
            level = life * (0.55 + 0.45 * hashed(seed, k, step, 1)) * flicker
            if level < SKIP:
                continue
            shape = int(hashed(seed, k, step, 2) * 4)
            x, y, w, h = atlas.CELLS['filament%d' % (shape % 2)]
            a0 = seed_turn + start
            a1 = a0 + lean * reach
            root = np.array([np.cos(a0), np.sin(a0), 0.0]) * L
            tip = np.array([np.cos(a1), np.sin(a1), 0.0]) * L * (1 + reach * (0.75 + 0.25 * min(1.0, p / 0.2)))
            along = tip - root
            side = np.array([-along[1], along[0], 0.0]) / np.linalg.norm(along) * atlas.FILAMENT_HALF * L
            left, right = (x, x + w) if shape < 2 else (x + w, x)
            pos = np.array([root - side, root + side, tip - side, tip + side])
            uv = np.array([(left, y + atlas.GUTTER), (right, y + atlas.GUTTER), (left, y + h - atlas.GUTTER), (right, y + h - atlas.GUTTER)], float)
            pieces.append((pos, uv, np.ones((4, 3)) * level, np.array([(0, 1, 2), (1, 3, 2)])))
    return join(pieces)


if __name__ == '__main__':
    print('FILAMENT_TABLE =', FILAMENT_TABLE)
    print('shock ring, triangles at progress .05, .5, .95:', [len(shock_ring(p, 100)[3]) for p in (0.05, 0.5, 0.95)])
    for px in (300, 60, 30, 15):
        print('line radius', px, 'px: lance ring', len(lance_ring(0.33, px)[3]), 'triangles; wall ring', [len(wall_ring(p, px)[3]) for p in (0.13, 0.53, 0.93)])
