#!/usr/bin/env python3
"""Our own drawn beacon flare: the generator of its pictures (25 December 2026).

No disc art is read here. Every picture is worked out from seeded noise by the fire's method (fire_pictures.py, whose
noise this file uses). The pictures are RGB on black, to be added to the scene. card_pictures.py lays them out in the
atlas and holds their checksums; scripts/weapon_fx_blender.py bakes that into src/render/weapon_fx_assets.h.

PUFF (puff_heat): a burning clump that breaks up. It is one number a point, the heat, turned into colour by one
ramp a colour (green, blue, red-gold): so the three colours are the same picture.
  * tau is the time in the original's six frames (frame i lasts from i-1 to i). The engine's scale gives it.
  * The clump is made of plates (Worley cells, two sizes). A plate is there or not: fewer toward a lumpy outline,
    a few beyond it, so the outline is torn and has holes. The gaps between plates widen with tau, so the clump
    comes apart into specks; plates go out one by one, each at its own time, most of them at the very end.
  * Heat: the frame's mean heat, hotter in the middle and in one or two patches off the middle, different from
    plate to plate and more so with tau (some cool fast, some glow on). White-hot first, the colour last.
  * Everything sits in material coordinates q = p / grow(tau) with a slow warp: a speck moves less than half a
    texel from one baked picture to the next, so a blend of two shows no double image.
  * Sparks are thrown out of the clump in its first frames; each is drawn as long as its way since the picture
    before, so two pictures blended show one streak.
HEART (heart_heat): the lamp. A white-hot core with flame tongues that lengthen and shorten, a skirt of glow that
  falls off as the original lamp's disc does and ends a little beyond it, and sparks thrown outward. It is a loop:
  every tongue and spark is periodic over the HEART_LOOP pictures.

Memory: one picture at a time, a few MB. Deterministic: seeds below.
"""
import sys
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from fire_pictures import _hash, vnoise, fbm, sstep, F32  # the fire's noise, unchanged

SS = 8                      # master texels a baked texel, each way
PUFF_CELL, HEART_CELL = 32, 64
VARIANTS = 4
PUFF_AT = [.5, 1., 1.5, 2., 2.5, 3.5, 4.5, 5.5]   # the moments of the baked puff pictures, in the original's frames
PUFF_END = 6.0                                      # black from here
PUFF_FILL = .85             # the original's quad takes this much of our card (the rest: room for sparks)
HEART_LOOP = 4              # pictures in the heart's loop
HEART_FILL = 1.             # the heart's card is as wide as the original lamp's sprite
COLOURS = ('green', 'blue', 'red')

# Heat to colour. The puffs' ramps follow the sixteen steps the original's three puff palettes have (measured
# colours, not pictures); above them the heat runs on to a cream white.
_K = [.07 * i for i in range(1, 14)] + [.955, 1.0, 1.3]
RAMP = {
    'green': [(0, 26, 0), (0, 48, 0), (8, 68, 0), (20, 88, 4), (32, 108, 8), (52, 124, 20), (80, 140, 32), (108, 160, 48), (136, 176, 68),
              (164, 192, 92), (192, 212, 116), (220, 228, 144), (248, 248, 176), (250, 250, 204), (252, 252, 226), (255, 255, 244)],
    'blue': [(0, 0, 26), (0, 0, 38), (4, 4, 48), (8, 8, 64), (20, 20, 80), (32, 32, 96), (44, 44, 112), (64, 64, 132), (80, 80, 148),
             (104, 104, 164), (128, 128, 180), (152, 152, 196), (180, 180, 212), (214, 214, 230), (246, 246, 250), (255, 255, 255)],
    'red': [(26, 0, 0), (48, 0, 0), (72, 0, 0), (104, 4, 0), (132, 8, 0), (160, 16, 4), (192, 28, 4), (204, 44, 20), (220, 68, 40),
            (232, 88, 64), (248, 116, 92), (248, 148, 128), (248, 180, 168), (250, 214, 208), (252, 246, 238), (255, 252, 246)],
}
# The heart's ramps: white-hot, then the lamp's own colours (the original lamp discs' measured middle and skirt).
_HK = [.07, .11, .15, .22, .30, .38, .50, .62, .74, .84, .93, 1.0, 1.3]
HEART_RAMP = {
    'green': [(0, 16, 0), (0, 24, 0), (0, 32, 0), (8, 50, 0), (24, 74, 0), (48, 100, 8), (88, 136, 24), (150, 180, 52), (208, 216, 84),
              (240, 236, 130), (250, 250, 190), (253, 253, 228), (255, 255, 246)],
    'blue': [(0, 0, 24), (0, 0, 32), (0, 0, 48), (16, 16, 80), (32, 32, 110), (48, 48, 128), (88, 88, 168), (130, 130, 204), (168, 168, 230),
             (200, 200, 246), (228, 228, 252), (246, 246, 254), (255, 255, 255)],
    'red': [(16, 0, 0), (24, 0, 0), (40, 0, 0), (72, 0, 0), (120, 4, 0), (152, 24, 12), (176, 64, 24), (212, 140, 60), (236, 196, 88),
            (248, 232, 124), (252, 246, 184), (254, 252, 226), (255, 254, 246)],
}

def colour(heat, ramp, knots, steps=14, stepped=.45, floor=.028):
    h = np.clip(heat, 0, 1.3)
    if floor > 0: h = np.where(h > floor, np.maximum(h, knots[0]), 0)    # nothing dimmer than the first step, as in the original's palettes
    if stepped > 0: h = h + stepped * ((np.floor(h * steps) + .5) / steps - h) * (h > .02)
    xs = [0.] + knots
    return np.stack([np.interp(h, xs, [0] + [c[k] for c in ramp]).astype(F32) for k in range(3)], -1) / 255

def grid(cell, ss=SS):
    n = cell * ss; c = (np.arange(n, dtype=F32) + .5) / n * 2 - 1
    return np.meshgrid(c, -c)            # x right, y up, -1..1 over the card

def down(a, ss=SS):
    n = a.shape[0] // ss; return a.reshape(n, ss, n, ss, -1).mean((1, 3))

def worley(x, y, seed, jitter=.9):
    """Plates: distance to the nearest point and the second, the nearest plate's own number and its middle."""
    xi = np.floor(x).astype(np.int64); yi = np.floor(y).astype(np.int64)
    d1 = np.full(x.shape, 9., F32); d2 = np.full(x.shape, 9., F32); ident = np.zeros(x.shape, F32); cx_ = np.zeros(x.shape, F32); cy_ = np.zeros(x.shape, F32)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            cx = xi + dx; cy = yi + dy
            px = cx + .5 + (_hash(cx, cy, seed) - .5) * jitter; py = cy + .5 + (_hash(cx, cy, seed + 1) - .5) * jitter
            d = np.hypot(px - x, py - y).astype(F32); r = _hash(cx, cy, seed + 2); near = d < d1
            d2 = np.where(near, d1, np.minimum(d2, d)); ident = np.where(near, r, ident)
            cx_ = np.where(near, px, cx_); cy_ = np.where(near, py, cy_); d1 = np.where(near, d, d1)
    return d1, d2, ident, cx_, cy_

def rnd(ident, k):
    """A further random number for the same plate."""
    return np.modf(ident * (917.13 + 71.7 * k) + .137 * k)[0].astype(F32)

def capsule(X, Y, ax, ay, bx, by, w):
    dx, dy = bx - ax, by - ay; L2 = dx * dx + dy * dy + 1e-9
    t = np.clip(((X - ax) * dx + (Y - ay) * dy) / L2, 0, 1)
    return 1 - sstep(w * .55, w, np.hypot(X - ax - t * dx, Y - ay - t * dy)), t

# ---------------------------------------------------------------- the puff
# One value for each of the original's six frames (at tau = .5, 1.5, ... 5.5): the mean heat that gives each frame of
# each colour `light` times the light of that frame of the original's puff. These sums are all that comes from the
# disc: no frame is copied, traced, filtered or used as a base.
FIT = {'green': [1.1929, 1.1438, .8872, .4136, .222, .0905], 'blue': [1.1856, 1.1198, .8612, .3864, .1609, .0531],
       'red': [1.2163, 1.1252, .8695, .3916, .1572, .0531]}
PUFF = dict(
    light=[.97, .97, 1.20, 1.28, 1.25, 1.25],
    contrast=[.26, .32, .42, .50, .50, .45],
    gap=[.0, .02, .05, .08, .07, .06],        # half-width of the dark between plates, in plate sizes
    holes=[.03, .10, .15, .20, .14, .58],      # share of plates that are out
    plates=2.6, grit=6.2, plate_out=.2, floor=[.62, .56, .38, .25, .2, .3], bay=[.27, .41, .38, .37, .33, .40], cap=[.985, .95, .9, .9, .9, .9], bay_f=3.6, lump=.24, radius=.88, rim=.14, grow=(.94, .016), warp=.03,
    patch=.26, dome=.46,
    sparks=dict(n=6, start=(-.3, 1.6), speed=(.16, .30), drag=.55, life=(1.5, 2.6), width=.045, heat=(1.05, .40)),
)

def _tab(v, tau): return float(np.interp(tau, np.arange(len(v)) + .5, v))

RED = dict(cap=[.955, .84, .86, .9, .9, .9], floor=[.66, .70, .50, .25, .2, .3], bay=[.27, .395, .37, .37, .33, .40], holes=[.03, .08, .13, .20, .14, .58])   # red-gold: its palette is at full red from the middle up
def puff_heat(variant, tau, hbar, cell=PUFF_CELL, ss=SS, prev=None, own=None):
    """Heat picture (0..1.3) of puff `variant` at tau, on the master grid. prev: the tau of the picture before."""
    P = dict(PUFF, **own) if own else PUFF; seed = 7100 + 131 * variant
    X, Y = grid(cell, ss); X = X / PUFF_FILL; Y = Y / PUFF_FILL          # now 1 = the original quad's half-width
    g = P['grow'][0] + P['grow'][1] * tau
    wx = fbm(X * 1.7 + 3.1 + .11 * tau, Y * 1.7 - 1.3, seed + 5, 3) - .5; wy = fbm(X * 1.7 - 7.7, Y * 1.7 + 4.2 - .11 * tau, seed + 6, 3) - .5
    qx = X / g + P['warp'] * wx * (1 + .5 * tau); qy = Y / g + P['warp'] * wy * (1 + .5 * tau)
    r = (np.abs(qx) ** 3 + np.abs(qy) ** 3) ** (1 / 3); th = np.arctan2(qy, qx)
    # the lumpy outline
    R = P['radius'] * (1 + P['lump'] * 2 * (fbm(np.cos(th) * 1.6 + 9, np.sin(th) * 1.6 - 4, seed + 9, 3) - .5) + .05 * np.sin(3 * th + seed))
    holes = _tab(P['holes'], tau); gap = _tab(P['gap'], tau); con = _tab(P['contrast'], tau); hb = _tab(hbar, tau)
    # plates: groups that cool together, and late in its life go out together
    _, _, pid, pcx, pcy = worley(qx * P['plates'] + 31.7, qy * P['plates'] - 12.9, seed + 20)
    cool = 1 + con * 1.2 * (rnd(pid, 2) - .5) - con * .8 * sstep(.75, 1., rnd(pid, 3)) * min(1., tau / 2)
    gone = (rnd(pid, 4) < P['plate_out'] * sstep(2.5, 5., tau)).astype(F32)
    # specks: each is there or not, more of them out toward the lumpy outline and nearly all beyond it
    d1, d2, ident, cx, cy = worley(qx * P['grit'] + 31.7, qy * P['grit'] - 12.9, seed + 40)
    rc = (np.abs(cx - 31.7) ** 3 + np.abs(cy + 12.9) ** 3) ** (1 / 3) / P['grit']; thc = np.arctan2(cy + 12.9, cx - 31.7)
    Rc = P['radius'] * (1 + P['lump'] * 2 * (fbm(np.cos(thc) * 1.6 + 9, np.sin(thc) * 1.6 - 4, seed + 9, 3) - .5) + .05 * np.sin(3 * thc + seed))
    out = holes * (.55 + .9 * sstep(.2, 1., rc / Rc)) + (1 - holes) * sstep(1 - P['rim'], 1.14, rc / Rc) * .97
    bay = fbm(cx / P['grit'] * P['bay_f'] + 2.2, cy / P['grit'] * P['bay_f'] - 6.1, seed + 45, 2)     # holes and bays a few specks wide
    there = ((rnd(ident, 1) > out) & (bay > _tab(P['bay'], tau) - .07 * (1 - sstep(.25, .8, rc / Rc)))).astype(F32) * (1 - gone)
    edge = sstep(gap, gap + .07, d2 - d1)
    heat = there * edge * np.clip(cool + con * 2.2 * (rnd(ident, 2) - .5), _tab(P['floor'], tau), 2)
    patch = fbm(qx * 1.25 + 5.5, qy * 1.25 + 2.5, seed + 60, 2)
    body = (1 - P['dome'] * np.clip(r / R, 0, 1.3) ** 2) * (1 + P['patch'] * 2 * (patch - .5) * (1 + .25 * tau))
    grain = 1 + .10 * (fbm(X * 9, Y * 9, seed + 70, 2) - .5)
    heat = hb * heat * np.clip(body, .05, 2) * grain
    cap = _tab(P['cap'], tau); knee = .78 * cap; heat = np.where(heat < knee, heat, knee + (cap - knee) * np.tanh((heat - knee) / (cap - knee)))           # the hottest part is a plateau, not a peak
    # sparks
    S = P['sparks']; rs = np.random.default_rng(seed + 80)
    for k in range(S['n']):
        t0 = rs.uniform(*S['start']); ang = rs.uniform(0, 2 * np.pi); v = rs.uniform(*S['speed']); life = rs.uniform(*S['life']); r0 = rs.uniform(.15, .45); bend = rs.uniform(-.25, .25)
        def at(t):
            a = max(t - t0, 0.); d = r0 + v * (1 - np.exp(-S['drag'] * a)) / S['drag'] * 1.9; an = ang + bend * a * .3
            return d * np.cos(an), d * np.sin(an)
        age = tau - t0
        if age <= 0 or age >= life: continue
        back = tau - (.6 if prev is None else max(tau - prev, .3))
        ax, ay = at(max(back, t0)); bx, by = at(tau)
        m, t = capsule(X, Y, ax, ay, bx, by, S['width'] * (1 - .4 * age / life))
        h = (S['heat'][0] + (S['heat'][1] - S['heat'][0]) * age / life) * (1 - sstep(.75, 1., age / life)) * min(1., hb / .35 + .35)
        heat = np.maximum(heat, m * h * (.55 + .45 * t))
    # nothing in the outermost part of the card
    e = np.maximum(np.abs(X), np.abs(Y)) * PUFF_FILL
    return heat * (1 - sstep(.86, .94, e))

def puff(variant, tau, colour_name, cell=PUFF_CELL, ss=SS, prev=None, hbar=None):
    # A texel is lit or not, as each of the original's is: one that the clump covers by half or more takes the mean
    # heat of its covered part, another is black. So the outline is a staircase of hard texels (the sharpest this cell
    # size can show once the card filters between texels), and every texel's colour lies on the ramp: a speck's edge
    # is cooler, never greyer.
    H = puff_heat(variant, tau, FIT[colour_name] if hbar is None else hbar, cell, ss, prev, RED if colour_name == 'red' else None)
    cov = down((H > .02).astype(F32)[:, :, None], ss)[:, :, 0]; mean = down(H[:, :, None], ss)[:, :, 0] / np.maximum(cov, 1e-3)
    return colour(mean * sstep(.30, .46, cov), RAMP[colour_name], _K)

# ---------------------------------------------------------------- the heart
HEART = dict(
    core=.165, core_heat=1.22, embers=8.5, ember_reach=(.2, .58),
    skirt=[(0, .80), (.125, .70), (.25, .47), (.375, .34), (.5, .23), (.6, .13), (.7, .055), (.8, 0.)],
    skirt_gain=1.0, rays=.55, tongues=9, reach=(.11, .27), width=(.34, .7), jag=.55, tongue_heat=(1.02, .42),
    sparks=dict(n=7, speed=(.55, .95), life=(.22, .40), width=.022, heat=(1.1, .5)),
)

def heart_heat(phase, cell=HEART_CELL, ss=SS, seed=4201):
    """Heat picture of the heart at loop phase 0..1. 1 on the card = 1 / HEART_FILL of the lamp sprite's half-width."""
    H = HEART; X, Y = grid(cell, ss); X = X / HEART_FILL; Y = Y / HEART_FILL
    s = np.hypot(X, Y); th = np.arctan2(Y, X); rs = np.random.default_rng(seed)
    sk = np.interp(s, [p[0] for p in H['skirt']], [p[1] for p in H['skirt']]).astype(F32) * H['skirt_gain']
    # the glow is not even: rays and gaps that turn slowly, stronger outward (periodic in the phase)
    def ray(p): return fbm(np.cos(th) * 5.5 + 11 + .6 * np.sin(6.2832 * p), np.sin(th) * 5.5 - 3 + .6 * np.cos(6.2832 * p), seed + 21, 3) + .35 * fbm(X * 7 + 1, Y * 7 + 2, seed + 22, 2) - .675
    sk = sk * np.clip(1 + H['rays'] * 2 * ray(phase) * sstep(.12, .5, s), .25, 1.9)
    # the tongues' reach round the core
    reach = np.full_like(s, H['core'])
    for k in range(H['tongues']):
        a0 = (k + rs.uniform(-.35, .35)) / H['tongues'] * 2 * np.pi; L = rs.uniform(*H['reach']); w = rs.uniform(*H['width']); ph = rs.uniform(); m = rs.choice([1, 1, 2]); sway = rs.uniform(-.12, .12)
        pulse = .25 + .75 * np.sin(np.pi * ((phase * m + ph) % 1.)) ** 2
        d = np.angle(np.exp(1j * (th - a0 - sway * np.sin(2 * np.pi * (phase + ph)))))
        reach = np.maximum(reach, H['core'] + L * pulse * np.exp(-(d / w) ** 2 * 2.2))
    # ragged, and moving outward: a noise that is periodic in the phase
    def jag(p): return fbm(np.cos(th) * 4.2 + 4 + s * 3, np.sin(th) * 4.2 + s * 7 - p * 2.6, seed + 3, 3) - .5
    j = (1 - phase) * jag(phase) + phase * jag(phase - 1)
    reach = reach * (1 + H['jag'] * 2 * j)
    u = s / np.maximum(reach, 1e-3)
    flame = (H['tongue_heat'][0] + (H['tongue_heat'][1] - H['tongue_heat'][0]) * np.clip(u, 0, 1) ** 2.2) * (1 - sstep(.86, 1.0, u))
    core = H['core_heat'] * (1 - sstep(H['core'] * .55, H['core'] * 1.25, s))
    heat = np.maximum(np.maximum(sk, flame), core)
    # embers round the knot: specks that light up and go out, each once or twice a loop
    d1, d2, ident, cx, cy = worley(X * H['embers'] + 17.3, Y * H['embers'] - 8.4, seed + 11)
    sc = np.hypot(cx - 17.3, cy + 8.4) / H['embers']; far = sstep(H['ember_reach'][0], H['ember_reach'][1], sc)
    lit = np.sin(np.pi * ((phase * np.where(rnd(ident, 3) > .6, 2, 1) + rnd(ident, 2)) % 1.)) ** 2
    ember = (rnd(ident, 1) > .52 + .46 * far) * (sc < .6) * sstep(.10, .30, d2 - d1) * (.92 - .5 * far) * (.35 + .65 * lit) * (sc > H['core'] * .8)
    heat = np.maximum(heat, ember)
    S = H['sparks']
    for k in range(S['n']):
        ang = rs.uniform(0, 2 * np.pi); v = rs.uniform(*S['speed']); life = rs.uniform(*S['life']); ph = rs.uniform()
        age = (phase - ph) % 1.
        if age >= life: continue
        d1 = .16 + v * age * (1 - .5 * age / life); a0 = max(age - 1. / HEART_LOOP, 0.); d0 = .16 + v * a0 * (1 - .5 * a0 / life)
        m, t = capsule(X, Y, d0 * np.cos(ang), d0 * np.sin(ang), d1 * np.cos(ang), d1 * np.sin(ang), S['width'])
        heat = np.maximum(heat, m * (S['heat'][0] + (S['heat'][1] - S['heat'][0]) * age / life) * (.5 + .5 * t))
    e = np.maximum(np.abs(X), np.abs(Y)) * HEART_FILL
    return heat * (1 - sstep(.90, .955, e))

def heart(phase, colour_name, cell=HEART_CELL, ss=SS):
    return down(colour(heart_heat(phase, cell, ss), HEART_RAMP[colour_name], _HK, steps=18, stepped=.25, floor=-1), ss)

# ---------------------------------------------------------------- baking
def u8(a): return np.round(np.clip(a, 0, 1) * 255).astype(np.uint8)

def bake_puffs(colour_name):
    """VARIANTS x len(PUFF_AT) pictures, variant by variant."""
    out = []
    for v in range(VARIANTS):
        for k, t in enumerate(PUFF_AT): out.append(u8(puff(v, t, colour_name, prev=PUFF_AT[k - 1] if k else None)))
    return np.stack(out)

def bake_hearts(colour_name): return np.stack([u8(heart(k / HEART_LOOP, colour_name)) for k in range(HEART_LOOP)])

def place(pics, cell):
    """Lay sub-pictures out in 128-texel places of the fire's atlas, row by row: 16 of 32 or 4 of 64 a place."""
    per = 128 // cell; n = -(-len(pics) // (per * per)); out = np.zeros((n, 128, 128, 3), np.uint8)
    for i, p in enumerate(pics):
        j = i % (per * per); out[i // (per * per), j // per * cell:(j // per + 1) * cell, j % per * cell:(j % per + 1) * cell] = p
    return out
