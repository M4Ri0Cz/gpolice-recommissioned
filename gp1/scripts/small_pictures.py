#!/usr/bin/env python3
"""Our own small pictures for the last parts that were still the original's (25 December 2026).

  smallgen.py     writes baked/small-ring.rgb   (128 x 128, the sequel: ring 4902 and the rays 5092)
                         baked/small-ember.rgb  (128 x 128, both games: glow / puff knots and the crate's sparks)
                         the same with .mips (levels 128, 64, 32, 16, 8, largest first), baked/SHA256SUMS and
                         atlas.png (4x, for looking only)

No disc art is read here. Every picture is worked out from seeded noise; RGB on black, to be added to the scene.
CELLS gives each picture's place (x, y, width, height) inside its block, all on multiples of 16.

  ring_in     the ring's band from .44 to .84 of its radius, four tooth sectors of 32 rows one below the other
  ring_out    its rim and teeth from .84 to 1.06, the same four sectors
              (u across the band, 2 black texels at both ends; a texel holds what the ring has at the place it lands
              on when the 12-degree quad is drawn as two triangles cut from its second inner to its first outer corner)
  thin0-1, med0-1, fan0-1   one light ray, grey: u from the root to the tip, the wedge drawn inside a rectangle
  knot0-2     a ragged orange knot of fire (glow SHP 4978, puff GpHazeexp)
  spark0-1    a four-pointed star with its tail (GpPart2): the star's middle at texel (46, 16), the tail towards u = 0
"""
import hashlib, sys
from pathlib import Path
import numpy as np

F32 = np.float32
SS = 4
HERE = Path(__file__).resolve().parent

# ---------------------------------------------------------------- noise
def _hash(ix, iy, seed):
    with np.errstate(over='ignore'):
        x = ix.astype(np.uint32) * np.uint32(0x9E3779B1) ^ iy.astype(np.uint32) * np.uint32(0x85EBCA77) ^ np.uint32((seed * 0xC2B2AE3D + 0x27D4EB2F) & 0xFFFFFFFF)
        x ^= x >> np.uint32(15); x *= np.uint32(0x2C1B3C6D); x ^= x >> np.uint32(12); x *= np.uint32(0x297A2D39); x ^= x >> np.uint32(15)
    return x.astype(F32) * F32(1 / 4294967296)
def vnoise(x, y, seed):
    xi = np.floor(x); yi = np.floor(y); fx = (x - xi).astype(F32); fy = (y - yi).astype(F32)
    xi = xi.astype(np.int64); yi = yi.astype(np.int64)
    u = fx * fx * (3 - 2 * fx); v = fy * fy * (3 - 2 * fy)
    a = _hash(xi, yi, seed); b = _hash(xi + 1, yi, seed); c = _hash(xi, yi + 1, seed); d = _hash(xi + 1, yi + 1, seed)
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v
def fbm(x, y, seed, octaves=3, gain=.5):
    out = np.zeros(np.broadcast(x, y).shape, F32); amp = 1.; total = 0.
    for o in range(octaves):
        out += amp * vnoise(x, y, seed + 101 * o); total += amp; amp *= gain
        x, y = (x * .8 - y * .6) * 2.03 + 17.3, (x * .6 + y * .8) * 2.03 - 9.1
    return out / total
def sfbm(x, y, seed, octaves=3, gain=.55):
    out = np.zeros(np.broadcast(x, y).shape, F32); amp = 1.; total = 0.
    for o in range(octaves):
        out += amp * vnoise(x * 2 ** o + 31.7 * o, y * 2 ** o - 12.9 * o, seed + 71 * o); total += amp; amp *= gain
    return out / total
def rnd(seed, n=1):
    r = _hash(np.arange(n), np.full(n, 7919), seed)
    return float(r[0]) if n == 1 else r
def sm(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def gauss(x, w): return np.exp(-(x / w) ** 2)
def ramp(h, stops):
    """stops: (heat, (r, g, b)) rising; straight lines between."""
    hs = np.array([s[0] for s in stops], F32); cs = np.array([s[1] for s in stops], F32)
    return np.stack([np.interp(h, hs, cs[:, k]) for k in range(3)], -1).astype(F32)
def down(a, k=SS): h, w = a.shape[:2]; return a.reshape(h // k, k, w // k, k, -1).mean((1, 3))
def grid(w, h):
    """Texel coordinates of the sub-samples: x in 0..w, y in 0..h."""
    y, x = np.mgrid[0:h * SS, 0:w * SS]; return (x + .5) / SS, (y + .5) / SS

# ---------------------------------------------------------------- the ring (SHP 4902)
RING = dict(
    inner=.44, join=.84, outer=1.06,       # the band's three circles of corners, in ring radii (1 = 1,670 units at scale 256)
    sectors=30, cut_u=(2., 30.),           # corners stand on these texels of a 32-texel strip
    rim=.9236, band_from=.0605,            # the original's rim circle and where its band starts
    band_gain=1.10, teeth_gain=1.12,
)
BAND = [(0, (0, 0, 0)), (.06, (0, 1, 5)), (.19, (0, 7, 25)), (.31, (0, 16, 45)), (.44, (0, 29, 72)), (.56, (5, 61, 113)), (.69, (22, 107, 160)),
        (.81, (53, 164, 205)), (.94, (155, 232, 249)), (1.15, (225, 248, 255))]
TEETH = [(0, (0, 0, 0)), (.03, (4, 4, 9)), (.30, (74, 74, 123)), (.62, (160, 160, 219)), (.92, (252, 252, 255)), (2, (255, 255, 255))]
def ring_colour(rho, p, v):
    """The ring at radius rho (in ring radii) and place p (0 to 1 along one tooth sector, the tooth's head at 1), variant v."""
    Q = RING; s = 400 + 17 * v
    q = np.clip((rho - Q['band_from']) / (Q['rim'] - Q['band_from']), 0, 1.02)
    lobe = np.sin(np.pi * np.clip(p, 0, 1)) ** .7                                  # one tongue a tooth: zero where sectors meet
    under = .93 + .07 * np.sin(np.pi * np.clip(p, 0, 1)) ** 1.5                                             # more light under the tooth's head
    reach = .53 - .11 * lobe * (.75 + .5 * rnd(s + 1)) + .05 * (sfbm(p * 3, rho * 2, s + 2) - .5) * lobe
    fade = sm(reach - .05, reach + .10, rho)
    streak = sfbm(p * 7 + rho * 1.5 * (rnd(s + 3) - .5), rho * 3.5, s + 4, 3)       # fibres running to the middle
    streak = 1 + lobe * (1 - sm(.70, .93, rho)) * (.32 * (streak - .5) + .06 * np.sin(np.pi * p) ** 6)
    band = ramp(np.clip(q * (.90 + .10 * under), 0, 1.15), BAND) * (fade * streak * (.72 + .28 * under) * Q['band_gain'])[..., None]
    band = band * (rho < Q['rim'] + .004)[..., None]
    ripple = gauss(rho - (.80 - .03 * rnd(s + 5)), .007) * sm(.52, .62, sfbm(p * 2.5 + 3, rho * 0, s + 6, 2)) * lobe
    band += np.array([40, 150, 200], F32) * (.55 * ripple)[..., None]
    broken = sm(.42, .62, sfbm(p * 4.5 + 1.7 * v, rho * 0, s + 13, 2)) * (.25 + .75 * sm(.2, .8, p))     # the rim line, in pieces
    rimline = gauss(rho - Q['rim'] + .004 * (sfbm(p * 6, rho * 0, s + 14, 2) - .5), .0060) * broken
    band += np.array([150, 215, 255], F32) * (.62 * rimline)[..., None]
    # the mark: a pulse of light along the rim, white-hot at its leading end, trailing through lavender into the dark gap;
    # no edge anywhere: it is soft across, swells towards its head and bleeds into the band
    pc = np.clip(p, 0, 1); start = .14 + .16 * rnd(s + 7); tall = .80 + .40 * rnd(s + 8)
    rc = Q['rim'] + .036 + .006 * (rnd(s + 9) - .5) + .006 * (sfbm(p * 3, rho * 0, s + 15, 2) - .5)
    wide = (.014 + .030 * pc ** 1.2) * tall
    along = sm(start, start + .30, pc) * (.18 + .82 * pc ** 1.7) * (1 - sm(.84, .995, pc) ** 1.3)
    across = np.exp(-np.abs((rho - rc) / wide) ** 1.7)
    fibre = .90 + .20 * sfbm(p * 3.5, rho * 120, s + 8, 2)
    heat = along * across * fibre * 1.55
    heat += .70 * gauss(pc - .85, .075) * gauss(rho - rc, .017 * tall)                          # the white-hot leading end
    heat += .26 * sm(.4, .85, pc) * (1 - sm(.84, .995, pc)) * gauss(rho - (rc - .036), .020)     # its light on the band below
    if v % 2 == 0:                                                                  # every second variant: a faint arc across the gap
        wave = rc + .008 * np.sin(2 * np.pi * (p / .30) * 1.4 + 6.283 * rnd(s + 11)) + .010 * (sfbm(p * 14, rho * 0, s + 12, 2) - .5)
        heat += .20 * gauss(rho - wave, .0045) * sm(-.02, .05, p) * (1 - sm(start, start + .12, p))
    heat *= 1 - sm(1.030, 1.052, rho)
    return band + ramp(heat * Q['teeth_gain'], TEETH)
def band_point(s, t, r0, r1, step):
    """Where texture point (s across, t along) lands when the quad between radii r0 and r1 over `step` radians is drawn as
    triangles (A, B, D) and (B, C, D): A = (r0, 0), B = (r0, step), C = (r1, step), D = (r1, 0)."""
    A = np.array([r0, 0.]); B = np.array([r0 * np.cos(step), r0 * np.sin(step)]); C = np.array([r1 * np.cos(step), r1 * np.sin(step)]); D = np.array([r1, 0.])
    first = (s + t) <= 1
    px = np.where(first, A[0] + t * (B[0] - A[0]) + s * (D[0] - A[0]), C[0] + (1 - t) * (D[0] - C[0]) + (1 - s) * (B[0] - C[0]))
    py = np.where(first, A[1] + t * (B[1] - A[1]) + s * (D[1] - A[1]), C[1] + (1 - t) * (D[1] - C[1]) + (1 - s) * (B[1] - C[1]))
    return np.hypot(px, py), np.arctan2(py, px) / step
def ring_strip(which):
    Q = RING; r0, r1 = (Q['inner'], Q['join']) if which == 'in' else (Q['join'], Q['outer']); out = np.zeros((128, 32, 3), F32)
    x, y = grid(32, 32); s = (x - Q['cut_u'][0]) / (Q['cut_u'][1] - Q['cut_u'][0]); t = (y - .5) / 31.
    for v in range(4):
        rho, p = band_point(s, np.clip(t, 0, 1), r0, r1, 2 * np.pi / Q['sectors'])
        c = down(ring_colour(rho, p, v)); c[:, 0] = 0; c[:, -1] = 0
        out[32 * v:32 * v + 32] = c
    return out

# ---------------------------------------------------------------- the rays (SHP 5092)
RAY = dict(root=.14, light=dict(thin=1.0, med=1.0, fan=1.0))
def ray(kind, seed):
    """Grey, 0 to 1. u = 0 at .8 of the root's radius, u = 1 at 1.08 of the tip's; v = +-1 at the rectangle's sides."""
    h = 32 if kind == 'fan' else 16; x, y = grid(64, h); u = (x - 1) / 62.; w = (y - h / 2) / (h / 2 - 1.5)
    rr = RAY['root'] + (1 - RAY['root']) * u                                       # radius as a part of the far end's
    root = sm(.155, .26, rr)                                                        # the empty middle keeps a soft rim
    def strand(centre, width, length, level, k):
        """One filament: it follows the wedge, thins to a point at `length` of the way and shimmers."""
        run = np.clip((rr - .17) / (length - .17), 0, 1)
        thin = np.clip(1 - sm(.55, 1., run), 0, 1)
        wd = width * rr * (.35 + .65 * thin) + .012
        shim = .80 + .40 * sfbm(u * 5 + 3 * k, u * 0, seed + 31 * k, 2)
        along = (1 - run) ** 1.05 * (run < 1)
        d = w - centre * rr
        return level * along * shim * (.52 * gauss(d, wd * .42) + .50 * np.clip(1 - np.abs(d) / (wd * 1.5), 0, 1) ** 1.6)
    if kind == 'thin':
        a = strand(.0, .40, .97, 1.25, 0) + strand(.10 * (rnd(seed) - .5), .16, .70 + .2 * rnd(seed + 1), .55, 1)
    elif kind == 'med':
        a = strand(-.30 + .1 * rnd(seed), .30, .80 + .17 * rnd(seed + 1), .90, 0) + strand(.28 + .1 * rnd(seed + 2), .26, .97 - .2 * rnd(seed + 3), .85, 1) \
            + strand(.02, .14, .62, .55, 2)
        sheet = np.clip(1 - np.abs(w) / (.66 * rr), 0, 1) ** .8 * (1 - np.clip((rr - .17) / .80, 0, 1)) ** 1.3
        a += .30 * sheet
    else:
        a = 0; n = 7; c = np.linspace(-.68, .68, n) + .10 * (rnd(seed, n) - .5); ln = .52 + .46 * rnd(seed + 5, n); lv = .55 + .5 * rnd(seed + 6, n)
        ln[int(rnd(seed + 7) * n) % n] = .98; ln[(int(rnd(seed + 7) * n) + 3) % n] = .93
        for j in range(n): a = a + strand(c[j], .105, ln[j], lv[j], j)
        edge = .76 + .05 * (sfbm(u * 4, u * 0, seed + 9, 2) - .5)
        sheet = np.clip(1 - np.abs(w) / (edge * rr), 0, 1) ** .7 * (1 - np.clip((rr - .17) / (.74 - .17), 0, 1)) ** 1.2
        a += .58 * sheet * (.7 + .6 * sfbm(w / np.maximum(rr, .05) * 3, u * 2, seed + 10, 2))
    a = a * root * (np.abs(w) < 1.02) * RAY['light'][kind]
    a = down(a[..., None])[..., 0]; a[0] = a[-1] = 0; a[:, 0] = a[:, -1] = 0
    return np.repeat(np.clip(a, 0, 1)[..., None], 3, 2) * 255

# ---------------------------------------------------------------- knots (SHP 4978, GpHazeexp)
EMBER = [(0, (0, 0, 0)), (.12, (11, 0, 0)), (.30, (42, 8, 0)), (.50, (72, 22, 0)), (.70, (100, 48, 0)), (.88, (122, 70, 0)), (1.05, (158, 96, 6)), (1.3, (216, 150, 36))]
KNOT_LIGHT = 56.0      # mean of red + green + blue over the cell's 4,096 texels
def knot(seed):
    """A soft, lobed red skirt (the original's glow, no longer round) under a ragged body with broad licks and a few scraps."""
    n = 64; x, y = grid(n, n); x = x / 32 - 1; y = y / 32 - 1
    wx = x + .20 * (fbm(x * 1.7 + 5, y * 1.7, seed) - .5) * 2; wy = y + .20 * (fbm(x * 1.7, y * 1.7 + 9, seed + 1) - .5) * 2
    r = np.hypot(wx, wy); phi = np.arctan2(wy, wx); r0 = np.hypot(x, y); phi0 = np.arctan2(y, x)
    k = 3 + seed % 2; lob = .58 + .15 * np.sin(k * phi + 6.283 * rnd(seed + 2)) + .09 * np.sin((k + 2) * phi + 6.283 * rnd(seed + 3))
    wide = .96 + .13 * np.sin(k * phi + 6.283 * rnd(seed + 2) + .6) + .07 * np.sin((k + 2) * phi + 6.283 * rnd(seed + 7))
    skirt = np.clip(1 - r / wide, 0, 1) ** .88
    body = np.clip(1 - r / lob, 0, 1) ** .8
    cells = fbm(wx * 3.5, wy * 3.5, seed + 4, 3); tex = .25 + 1.25 * sm(.30, .70, cells)
    heat = .66 * skirt + .42 * body * tex
    for j in range(6):                                                              # licks that leave the body on a curve
        a0 = 6.283 * (j + rnd(seed + 10 + j)) / 6; ln = .58 + .30 * rnd(seed + 20 + j); bend = 1.6 * (rnd(seed + 30 + j) - .5)
        t = np.clip(r0 / ln, 0, 1); ang = a0 + bend * t
        d = r0 * np.sin(phi0 - ang); ahead = np.cos(phi0 - ang) > 0
        heat += .30 * gauss(d, .040 + .050 * (1 - t)) * sm(0, .25, t) * (1 - t) ** .8 * ahead * (.6 + .6 * rnd(seed + 40 + j))
    for j in range(6):                                                              # torn flecks and threads, some joined to the body
        a0 = 6.283 * rnd(seed + 50 + j); d0 = (.30 if j < 3 else .56) + .22 * rnd(seed + 60 + j); ln = .10 + .16 * rnd(seed + 65 + j)
        lean = a0 + 1.5 * (rnd(seed + 75 + j) - .5); ox, oy = d0 * np.cos(a0), d0 * np.sin(a0); dx, dy = np.cos(lean), np.sin(lean)
        t = (x - ox) * dx + (y - oy) * dy; side = -(x - ox) * dy + (y - oy) * dx + .035 * np.sin(t / ln * 4.2 + 6.283 * rnd(seed + 85 + j))
        tt = np.clip(t / ln, 0, 1); torn = .35 + 1.0 * sm(.30, .65, sfbm(t * 26 + 7 * j, side * 30, seed + 90 + j, 2))
        heat += (.34 + .30 * rnd(seed + 70 + j)) * gauss(side, .011 + .020 * (1 - tt) ** 1.5) * (1 - tt) ** .7 * sm(0, .12, tt) * (t > 0) * (t < ln) * torn
    heat *= 1 - sm(.86, .97, r0)
    lo, hi = .2, 4.
    for _ in range(18):                                                             # one gain, so that the cell holds KNOT_LIGHT
        g = (lo + hi) / 2; c = down(ramp(np.clip(heat * g, 0, 1.3), EMBER))
        if c.sum() / n / n > KNOT_LIGHT: hi = g
        else: lo = g
    knot.gain = g
    return c

# ---------------------------------------------------------------- sparks (GpPart2)
STAR = [(0, (0, 0, 0)), (.10, (24, 0, 0)), (.25, (72, 0, 0)), (.42, (108, 2, 0)), (.58, (148, 42, 8)), (.72, (176, 92, 18)), (.88, (222, 198, 124)), (1.0, (255, 252, 226)), (2, (255, 255, 240))]
SPARK = dict(centre=(46., 16.), arm=14., tail=42., gain=1.0)
def spark(seed):
    x, y = grid(64, 32); x = x - SPARK['centre'][0]; y = y - SPARK['centre'][1]; A = SPARK['arm']
    def arm(a, b, length, width):
        """A spike along +a from the middle: thick at the root, running out to a point."""
        t = np.clip(a / length, 0, 1); wd = width * (1 - t) ** 1.2 + .28
        return (1 - t) ** .9 * gauss(b, wd) * (a >= 0) * (a < length)
    l = A * (.86 + .14 * rnd(seed, 4))
    arms = np.maximum(np.maximum(arm(x, y, l[0], .80), arm(y, x, l[1], .75)), np.maximum(arm(-y, x, l[2], .75), arm(-x, y, l[3], .80)))
    star = np.clip(1 - (np.abs(x) ** .68 + np.abs(y) ** .68) ** (1 / .68) / (A * .74), 0, 1)      # a star with hollow flanks, not a diamond
    heat = np.maximum(.92 * arms, .90 * star ** .62) + .22 * gauss(np.hypot(x, y), 2.2)
    t = np.clip(-x / SPARK['tail'], 0, 1)
    tail = (1 - t) ** 1.7 * gauss(y, .55 + 1.25 * (1 - t)) * (x < 0) * (.82 + .36 * sfbm(x * .22, x * 0, seed + 5, 2))
    heat = np.maximum(heat, 0) * SPARK['gain'] + .42 * tail
    c = down(ramp(np.clip(heat, 0, 2), STAR)); c[0] = c[-1] = 0; c[:, 0] = c[:, -1] = 0
    return c

# ---------------------------------------------------------------- blocks
CELLS = {  # block, x, y, width, height
    'ring_in': ('ring', 0, 0, 32, 128), 'ring_out': ('ring', 32, 0, 32, 128),
    'thin0': ('ring', 64, 0, 64, 16), 'thin1': ('ring', 64, 16, 64, 16), 'med0': ('ring', 64, 32, 64, 16), 'med1': ('ring', 64, 48, 64, 16),
    'fan0': ('ring', 64, 64, 64, 32), 'fan1': ('ring', 64, 96, 64, 32),
    'knot0': ('ember', 0, 0, 64, 64), 'knot1': ('ember', 64, 0, 64, 64), 'knot2': ('ember', 0, 64, 64, 64),
    'spark0': ('ember', 64, 64, 64, 32), 'spark1': ('ember', 64, 96, 64, 32),
}
def build():
    pics = {'ring_in': ring_strip('in'), 'ring_out': ring_strip('out'), 'thin0': ray('thin', 11), 'thin1': ray('thin', 12), 'med0': ray('med', 21), 'med1': ray('med', 23),
            'fan0': ray('fan', 31), 'fan1': ray('fan', 34), 'knot0': knot(52), 'knot1': knot(61), 'knot2': knot(73), 'spark0': spark(81), 'spark1': spark(82)}
    blocks = {'ring': np.zeros((128, 128, 3), F32), 'ember': np.zeros((128, 128, 3), F32)}
    for n, (b, x, y, w, h) in CELLS.items(): blocks[b][y:y + h, x:x + w] = pics[n]
    return {b: np.clip(np.round(a), 0, 255).astype(np.uint8) for b, a in blocks.items()}
def levels(a):
    out = [a]; f = a.astype(F32)
    while f.shape[0] > 8:
        f = f.reshape(f.shape[0] // 2, 2, f.shape[1] // 2, 2, 3).mean((1, 3)); out.append(np.clip(np.round(f), 0, 255).astype(np.uint8))
    return out
def load(name, blocks=None):
    b, x, y, w, h = CELLS[name]
    a = blocks[b] if blocks else np.frombuffer((HERE / f'baked/small-{b}.rgb').read_bytes(), np.uint8).reshape(128, 128, 3)
    return a[y:y + h, x:x + w]
if __name__ == '__main__':
    from PIL import Image
    blocks = build(); (HERE / 'baked').mkdir(exist_ok=True); names = []
    for b, a in blocks.items():
        (HERE / f'baked/small-{b}.rgb').write_bytes(a.tobytes()); (HERE / f'baked/small-{b}.mips').write_bytes(b''.join(l.tobytes() for l in levels(a)))
        names += [f'small-{b}.rgb', f'small-{b}.mips']
    with open(HERE / 'baked/SHA256SUMS', 'w') as f:
        for n in names: f.write(hashlib.sha256((HERE / 'baked' / n).read_bytes()).hexdigest() + '  ' + n + '\n')
    both = np.concatenate([blocks['ring'], blocks['ember']], 1)
    Image.fromarray(both).resize((both.shape[1] * 4, both.shape[0] * 4), Image.NEAREST).save(HERE / 'atlas.png')
    print(open(HERE / 'baked/SHA256SUMS').read())
