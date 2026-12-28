#!/usr/bin/env python3
"""Our own drawn fire: the generator of the fire cards' pictures (25 December 2026).

No disc art is read here. Every picture is worked out from seeded noise; a type of fire is one set of
parameters in TYPES. The pictures are RGB on black, to be added to the scene.

  firegen.py bake TYPE [CELL]      writes baked/TYPE-CELL.rgb (pictures one after the other, CELL x CELL x 3 bytes)
  firegen.py all                   bakes every type marked 'bake' at its own cell size and writes baked/SHA256SUMS

How a picture comes about (render()):
  * tau is the time in the original's frames (frame i of the original is shown from i-1 to i; our picture for it
    is the state at tau = i - .5). Everything is a continuous function of tau, so a picture can be made for any
    moment, and the true picture between two baked ones can be set beside their blend.
  * The body lives in "material" coordinates q = p / grow(tau): crust plates, seams, cracks and lumps are carried
    outward by the growth and bent by a slow turbulent warp. Nothing jumps from one picture to the next.
  * Heat is one number a point: the frame's mean heat, minus its contrast times the pattern (plates, small plates,
    roughness, minus the seams), minus dull patches, a dark rim and folds; cracks and holes multiply it down. That gives
    white and pale plates first, a dull crust with brighter seams after, dark cracks and holes last. The outline is a
    hard threshold of a lumpy radius, eaten away later.
  * Fragments and streaks fly on fixed paths r(tau); each is drawn as long as its way since the picture before,
    so two pictures blended show one streak and not two pieces.
  * Heat goes through one colour ramp (white, yellow, orange, deep red, black), with part of it in steps.

Memory: one picture at a time, about 60 MB at a 512 master. Deterministic: the seeds are in TYPES.
"""
import hashlib, sys
from pathlib import Path
import numpy as np

F32 = np.float32
import os
SS = int(os.environ.get('FIRE_SS', '4'))   # master texels a baked texel, each way
HERE = Path(__file__).resolve().parent

# ---------------------------------------------------------------- noise
def _hash(ix, iy, seed):
    with np.errstate(over='ignore'):
        x = ix.astype(np.uint32) * np.uint32(0x9E3779B1) ^ iy.astype(np.uint32) * np.uint32(0x85EBCA77) ^ np.uint32((seed * 0xC2B2AE3D + 0x27D4EB2F) & 0xFFFFFFFF)
        x ^= x >> np.uint32(15); x *= np.uint32(0x2C1B3C6D); x ^= x >> np.uint32(12); x *= np.uint32(0x297A2D39); x ^= x >> np.uint32(15)
    return x.astype(F32) * F32(1 / 4294967296)

def vnoise(x, y, seed):
    """Value noise, 0..1, one lattice cell a unit."""
    xi = np.floor(x); yi = np.floor(y); fx = (x - xi).astype(F32); fy = (y - yi).astype(F32)
    xi = xi.astype(np.int64); yi = yi.astype(np.int64)
    u = fx * fx * fx * (fx * (fx * 6 - 15) + 10); v = fy * fy * fy * (fy * (fy * 6 - 15) + 10)
    a = _hash(xi, yi, seed); b = _hash(xi + 1, yi, seed); c = _hash(xi, yi + 1, seed); d = _hash(xi + 1, yi + 1, seed)
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v

def fbm(x, y, seed, octaves=4, gain=.5, lac=2.03):
    """Summed value noise, 0..1; each octave turned so that the lattice does not show."""
    out = np.zeros(np.broadcast(x, y).shape, F32); amp = 1.; total = 0.
    for o in range(octaves):
        out += amp * vnoise(x, y, seed + 101 * o); total += amp; amp *= gain
        x, y = (x * .8 - y * .6) * lac + 17.3, (x * .6 + y * .8) * lac - 9.1
    return out / total

def ridge(x, y, seed, octaves=3):
    """Thin bright lines, 0..1."""
    out = np.zeros(np.broadcast(x, y).shape, F32); amp = 1.; total = 0.
    for o in range(octaves):
        out += amp * (1 - np.abs(2 * vnoise(x, y, seed + 57 * o) - 1)); total += amp; amp *= .5
        x, y = (x * .8 - y * .6) * 2.1 + 3.7, (x * .6 + y * .8) * 2.1 + 11.9
    return out / total

def worley(x, y, seed, jitter=.95):
    """Plates: distance to the nearest point, to the second, and a random number for the nearest plate."""
    xi = np.floor(x).astype(np.int64); yi = np.floor(y).astype(np.int64)
    d1 = np.full(x.shape, 9., F32); d2 = np.full(x.shape, 9., F32); ident = np.zeros(x.shape, F32)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            cx = xi + dx; cy = yi + dy
            px = cx + .5 + (_hash(cx, cy, seed) - .5) * jitter; py = cy + .5 + (_hash(cx, cy, seed + 1) - .5) * jitter
            d = np.hypot(px - x, py - y).astype(F32); r = _hash(cx, cy, seed + 2)
            near = d < d1
            d2 = np.where(near, d1, np.minimum(d2, d)); ident = np.where(near, r, ident); d1 = np.where(near, d, d1)
    return d1, d2, ident

def sstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def table(points, x):
    xs, ys = zip(*points); return np.interp(x, xs, ys)

# ---------------------------------------------------------------- colour
# Heat to colour, as a fire's palette goes: red fills first, then green (yellow), then blue (white). Each type
# has its own path: 'expla' goes through red and orange, 'xo' through a browner orange.
RAMPS = {
    'red': [(0., (0, 0, 0)), (.08, (28, 8, 3)), (.16, (58, 16, 4)), (.24, (100, 28, 6)), (.32, (148, 40, 10)), (.40, (198, 54, 14)),
            (.48, (232, 76, 24)), (.56, (252, 112, 36)), (.64, (252, 160, 48)), (.72, (252, 208, 44)), (.80, (252, 250, 60)),
            (.88, (252, 252, 130)), (.94, (252, 252, 184)), (1., (255, 255, 250)), (1.5, (255, 255, 255))],
    'brown': [(0., (0, 0, 0)), (.08, (28, 12, 2)), (.16, (52, 24, 6)), (.24, (84, 38, 10)), (.32, (116, 54, 16)), (.40, (156, 72, 20)),
              (.48, (196, 92, 26)), (.56, (236, 124, 40)), (.64, (252, 160, 48)), (.72, (252, 212, 70)), (.80, (252, 250, 96)),
              (.90, (252, 252, 150)), (1., (255, 255, 250)), (1.5, (255, 255, 255))],
}

def _mix(a, b, t):   # a ramp between two others, on the points of the first
    xb = [p[0] for p in b]
    return [(x, tuple(round(c[k] + t * (float(np.interp(x, xb, [p[1][k] for p in b])) - c[k])) for k in range(3))) for x, c in a]
RAMPS['amber'] = _mix(RAMPS['red'], RAMPS['brown'], .6)    # the klam types: an orange between the two
RAMPS['gold'] = [(x, (c[0], min(252, round(c[1] * (1 + .06 * float(np.clip((x - .3) / .15, 0, 1) * np.clip((.8 - x) / .2, 0, 1))))), c[2])) for x, c in RAMPS['brown']]   # fbmb: yellower in the middle of the ramp
RAMPS['ember'] = _mix(RAMPS['red'], RAMPS['brown'], .3)    # the hollow ones: nearer to red

def colour(heat, P, stepped=None):
    """Part of the heat goes in steps, so that plates of one colour meet in hard lines."""
    h = np.clip(heat, 0, 1.5); stepped = P['stepped'] if stepped is None else stepped; ramp = RAMPS[P['ramp']]
    if stepped > 0: h = h + stepped * ((np.floor(h * P['steps']) + .5) / P['steps'] - h)
    xs = [p[0] for p in ramp]
    return np.stack([np.interp(h, xs, [p[1][k] for p in ramp]).astype(F32) for k in range(3)], -1) / 255

# ---------------------------------------------------------------- the types
# All lengths are in sprite units: 1 is the half-width of the original's quad. 'fill' is how much of our cell that
# quad takes (the rest is room for fragments): the card is drawn 1 / fill times as wide as the original's quad.
# 'at' are the moments of the baked pictures, in the original's frames; 'end' is when the last has faded to black.
# The lists 'grow', 'hbar', 'contrast' and 'white' hold one value for each of the original's frames (at tau = .5, 1.5, ...):
# the body's size, its mean heat, how far crust and seams stand apart, and the share of white. fit.py sets them from
# the measured area, light, fine detail and white area of that type's frames; nothing else is taken from the disc.
KAT = [.5, 1., 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 8.5, 9.5, 11.5, 14.5, 17.5, 20.5, 23.5]   # the moments of the 16 pictures of a 28-frame type
TYPES = {
    # GpExp2 / SHP 4942-4956: a solid lump, yellow with white veins and patches and orange plates, a hard blocky
    # outline; it turns orange, cracks dark on one flank and ends as a dull red crust with a few holes.
    'expla': dict(
        kind='solid', ramp='red', seed=4942, cell=128, fill=.8, bake=True,
        at=[.5, 1., 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 8.5, 9.5, 10.5, 11.5], end=12.5,
        grow=[0.6338, 0.6843, 0.7146, 0.7366, 0.7614, 0.7863, 0.8128, 0.8553, 0.9057, 0.9331, 0.9405, 0.9438, 0.9449],
        hbar=[0.9413, 0.985, 0.9335, 0.9057, 0.8395, 0.7448, 0.6122, 0.5605, 0.4004, 0.3541, 0.2915, 0.1031, 0.0],
        contrast=[0.2698, 0.3062, 0.2034, 0.1727, 0.1093, 0.0765, 0.0842, 0.0245, 0.005, 0.0072, 0.0397, 0.03, 0.0],
        white=[0.3945, 0.1336, 0.0541, 0.0907, 0.0803, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0],
        centre=(.0, -.03), squash=(1.0, .88), lobe=.30, lobe_f=1.25, lump=.12, lump_f=3.3, jag=.050, jag_f=11., jag_late=.02,
        warp=(.05, .16, 6.), warp_f=1.6, drift=.012, wobble=.55, dome=.5, rough=.35,
        cells=4.6, seam_w=.16, seam_hot=.9, plate=.40, cells2=11.5, seam2_w=.18, seam2_hot=.35, plate2=.45, plate2_first=2.,
        blotch=.27, blotch_f=1.9, blotch_share=.30, flank=.16, flank_dir=(-.8, -.6), white_f=2.4, white_grit=.16, rim=[(0, .22), (5, .18), (8, .10), (12, .10)], rim_w=[(0, .10), (5, .12), (9, .30), (12, .35)],
        crack=.75, crack_k=[(0, 1), (7, 1), (8.5, .4), (12, .3)], crack_flank=.5, crack_f=2.6, crack_from=4.6, holes=.03, hole_from=7.5, span=(.42, .10), cap=.95, mottle=[(0, 0), (5, 0), (7, .06), (8.5, .05), (10, .045), (12.5, .04)], mottle_f=2.2, erode=[(0, 0), (7, 0), (10, .22), (12.5, .5)], erode_f=3.4,
        grain=(.035, .24, 1.3), grain_f=34., steps=12, stepped=.4, edge=.012,
        frags=dict(n=11, seed=7, start=(.0, 2.2), speed=(.35, .75), stop=3.4, life=(4.5, 7.5), size=(.06, .11), heat=(.95, .45), above=.12, curve=.25),
        streaks=dict(n=14, seed=11, start=(.0, 1.2), speed=(.55, 1.0), stop=2.2, life=(2.2, 4.5), size=(.016, .026), heat=(1.0, .62), above=.2, curve=.1)),
    # GpExp01_2 / SHP 4957-4969: a burst. A ragged, squarish splash of flame tongues that run outward from a hot
    # spot, orange from the start, with small pieces coming off the tips; it fades where it stands.
    'xo': dict(
        kind='burst', ramp='brown', seed=4957, cell=128, fill=.8, bake=True,
        at=[.5, 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 8.5, 9.5], end=10.5,
        grow=[0.7078, 0.7567, 0.8121, 0.8594, 0.8825, 0.8977, 0.9279, 0.9659, 1.0001, 1.0305, 1.0585],
        hbar=[0.7741, 0.6078, 0.549, 0.4846, 0.4271, 0.3591, 0.29, 0.2886, 0.1547, 0.11, 0.0],
        contrast=[0.3696, 0.2284, 0.1978, 0.1709, 0.1739, 0.164, 0.1719, 0.1909, 0.2831, 0.04, 0.0],
        white=[0] * 11,
        centre=(.0, .0), squash=(1.06, .88), arms=9, arm_len=(.58, 1.10), arm_pow=1.4, lump=.17, lump_f=3.2, jag=.09, jag_f=10., jag_late=.03,
        warp=(.03, .08, 6.), warp_f=1.8, drift=.01, wobble=.3,
        fibres=10., fibre_r=3.0, flow=.10, fibre=.75, cells=5.0, seam_w=.14, seam_hot=.4, plate=.3, blotch=1.3, blotch_f=3.0,
        tip=.7, core=.21, core_hot=.27, cap=.90, mottle=[(0, .05), (4, .09), (10.5, .10)], mottle_f=2.6, rim=[(0, .05), (10, .05)], rim_w=[(0, .2), (10, .2)],
        crack=.6, crack_k=[(0, 1), (12, 1)], crack_flank=.45, crack_f=3., crack_from=3.5, holes=.03, hole_from=5., erode=[(0, 0), (1.5, .04), (5, .22), (6.5, .26), (8, .30), (10.5, .5)], erode_f=4.4,
        grain=(.04, .08, 2.), grain_f=34., steps=12, stepped=.5, edge=.012,
        frags=dict(n=9, seed=3, start=(.0, 2.5), speed=(.25, .6), stop=3.6, life=(4., 7.5), size=(.03, .05), heat=(.58, .30), above=.06, curve=.2),
        streaks=dict(n=16, seed=5, start=(.0, 1.), speed=(.5, .95), stop=2.4, life=(2., 4.), size=(.015, .024), heat=(.86, .5), above=.3, curve=.08)),
    # ---- The five types of G-Police's own explosions (25 December 2026). 128 texels, fill .9, 16 pictures each.
    # GpKlm1 / 1klam: the big full one. A heavy mass of crust cells with a white-hot net of seams between them and a
    # dull orange pit low on the left; a knob goes up, the net turns yellow on orange, then it sags in tongues downward.
    '1klam': dict(
        kind='solid', ramp='amber', seed=1101, cell=128, fill=.9, bake=True,
        at=list(KAT), end=25.5,
        grow=[0.365, 0.4814, 0.5579, 0.6049, 0.6415, 0.672, 0.6987, 0.7221, 0.7419, 0.7594, 0.7746, 0.7883, 0.8021, 0.8126, 0.816, 0.8172, 0.8201, 0.8226, 0.8263, 0.8333, 0.8394, 0.8421, 0.843, 0.8432, 0.8433, 0.8433],
        hbar=[1.0533, 1.1, 0.8165, 0.7736, 0.6906, 0.6522, 0.6212, 0.579, 0.542, 0.4932, 0.4453, 0.3955, 0.3555, 0.3632, 0.4037, 0.4319, 0.4437, 0.447, 0.4024, 0.3227, 0.2615, 0.2156, 0.166, 0.0857, 0.0163, 0.0],
        contrast=[0.5, 0.3, 0.24, 0.23, 0.22, 0.21, 0.2, 0.1967, 0.1933, 0.19, 0.175, 0.16, 0.145, 0.13, 0.1075, 0.085, 0.0625, 0.04, 0.0375, 0.035, 0.0325, 0.03, 0.0275, 0.025, 0.0225, 0.02],
        white=[0.0302, 0.1204, 0.157, 0.1012, 0.0928, 0.0618, 0.0292, 0.0272, 0.0089, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0],
        centre=(.0, .04), squash=(1.0, 1.0), lobe=.2, lobe_f=1.3, lump=.2, lump_f=4.4, jag=.07, jag_f=11., jag_late=.03,
        warp=(.04, .14, 8.), warp_f=1.6, drift=.008, wobble=.8, dome=.9, rough=.08,
        cells=3.6, seam_w=.6, seam_hot=.9, plate=.9, cells2=10., seam2_w=.2, seam2_hot=0., plate2=0., plate2_first=1.,
        blotch=0., blotch_f=1.9, blotch_share=.25, flank=.2, flank_dir=(-.7, -.6), white_f=1.6, white_grit=.08, rim=[(0, .22), (10, .18), (16, .10), (20, .14), (23, .25), (25, .3)], rim_w=[(0, .16), (10, .16), (18, .30), (25, .45)],
        crack=.25, crack_k=[(0, 1), (14, 1), (17, .5), (25, .3)], crack_flank=.5, crack_f=2.8, crack_from=8., holes=.03, hole_from=14., span=(.42, .10), cap=.95, mottle=[(0, 0), (30, 0)], mottle_f=2.2,
        erode=[(0, 0), (12, 0), (18, .25), (21, .5), (25.5, .9)], erode_f=3.2, erode_dir=(-.12, -.2),
        spikes=[(80, [(0, 0), (3, 0), (8, .28), (25, .34)], 16), (-100, [(0, 0), (11, 0), (18, .30), (25, .40)], 20), (-60, [(0, 0), (12, 0), (19, .22), (25, .30)], 14)],
        white_seam=.35, blotch_in=1.6, shade=(1.3, -.6, -.5, 1.1), white_soft=.3, plate_soft=.45, relief=[(.5, .5), (1.5, .3), (2.5, .24), (6.5, .2), (9.5, .19), (13.5, .13), (17.5, .04), (25.5, .02)], seam_break=.5, white_heart=(.15, .12, .5), grain=(.006, .5, .8), grain_f=14., steps=12, stepped=.15, edge=.012,
        frags=dict(n=8, seed=7, start=(.2, 2.5), speed=(.2, .42), stop=3.2, life=(5., 9.), size=(.05, .09), heat=(.95, .45), above=.12, curve=.25, r0=(.3, .5)),
        streaks=dict(n=12, seed=11, start=(.0, .6), speed=(.3, .5), stop=1.2, life=(1., 1.7), size=(.014, .022), heat=(1.0, .7), above=.2, curve=.05, even=True, r0=(.3, .5))),
    # GpKlm2 / 2klam: the whitest. A tight ball of small white-hot cobbles that throws one long tongue down to the
    # left and shorter ones right and up, becomes a lopsided star and ends as one narrow upright flame.
    '2klam': dict(
        kind='solid', ramp='ember', seed=2202, cell=128, fill=.9, bake=True,
        at=list(KAT), end=25.5,
        grow=[0.3833, 0.4479, 0.4986, 0.5361, 0.5659, 0.5894, 0.6061, 0.615, 0.6174, 0.6174, 0.6174, 0.6198, 0.627, 0.6373, 0.6493, 0.6671, 0.6926, 0.7151, 0.7253, 0.7272, 0.7272, 0.7273, 0.7273, 0.7273, 0.7273],
        hbar=[0.7934, 0.9291, 0.7774, 0.8084, 0.7279, 0.6837, 0.6741, 0.629, 0.6024, 0.5634, 0.5301, 0.4986, 0.4575, 0.4482, 0.4523, 0.4378, 0.3986, 0.368, 0.3321, 0.2862, 0.2241, 0.1586, 0.1132, 0.0512, 0.0],
        contrast=[0.5, 0.3, 0.24, 0.23, 0.22, 0.21, 0.2, 0.1967, 0.1933, 0.19, 0.175, 0.16, 0.145, 0.13, 0.1225, 0.115, 0.1075, 0.1, 0.095, 0.09, 0.085, 0.08, 0.075, 0.07, 0.065],
        white=[0.0001, 0.1416, 0.2898, 0.2752, 0.2361, 0.2027, 0.1287, 0.1046, 0.0522, 0.0135, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0],
        centre=(.02, .09), squash=(1.0, 1.0), squash_t=[(0, 1., 1.), (12, 1., 1.), (22, .78, 1.08)], lobe=.16, lobe_f=1.3, lump=.16, lump_f=4.2, jag=.07, jag_f=12., jag_late=.03,
        warp=(.04, .14, 8.), warp_f=1.6, drift=.008, wobble=.8, dome=.9, rough=.08,
        cells=4.6, seam_w=.6, seam_hot=.9, plate=.9, cells2=14., seam2_w=.2, seam2_hot=0., plate2=0., plate2_first=2.,
        blotch=0., blotch_f=2.2, blotch_share=.18, flank=.12, flank_dir=(.6, -.7), white_f=1.6, white_grit=.25, rim=[(0, .22), (10, .18), (16, .10), (20, .14), (23, .25), (25, .3)], rim_w=[(0, .16), (10, .16), (18, .30), (25, .45)],
        crack=.25, crack_k=[(0, 1), (14, 1), (17, .5), (25, .3)], crack_flank=.5, crack_f=3., crack_from=9., holes=0., hole_from=13., span=(.42, .10), cap=.95, mottle=[(0, 0), (30, 0)], mottle_f=2.4,
        erode=[(0, 0), (11, 0), (16, .12), (20, .2), (25.5, .35)], erode_f=3.6,
        spikes=[(-118, [(0, 0), (5, 0), (9, .45), (14, .55), (25, .50)], 15), (8, [(0, 0), (6, 0), (10, .30), (25, .30)], 14), (95, [(0, 0), (7, 0), (11, .28), (25, .45)], 14), (150, [(0, 0), (9, 0), (13, .2), (25, .2)], 14)],
        hearts=[dict(c=[(0, 0, 0), (14, .02, -.05), (18, .08, .22), (21, .12, .42), (25, .12, .5)], r=[(0, .6), (14, .62), (18, .52), (21, .45), (25, .30)], amp=[(0, 0), (8, 0), (12, .17), (15, .32), (21, .32), (24, .2), (25.5, .1)], sq=(.95, 1.15), rag=.25)], heart_cap=.8,
        dusk=[(0, 0), (10, 0), (14, .3), (18, .5), (25.5, .55)], dusk_w=[(0, .3), (14, .35), (20, .55), (25.5, .7)], dusk_rag=.22, dusk_f=4.5,
        white_soft=.3, plate_soft=.45, relief=[(.5, .5), (1.5, .3), (2.5, .24), (6.5, .2), (9.5, .19), (13.5, .13), (17.5, .10), (25.5, .06)], blotch_in=1.6, shade=(.8, .5, -.6, 1.3), seam_break=.5, white_heart=(.0, .0, .4), grain=(.006, .5, .8), grain_f=14., steps=12, stepped=.15, edge=.012,
        frags=dict(n=8, seed=9, start=(.2, 2.5), speed=(.2, .42), stop=3.2, life=(5., 9.), size=(.045, .08), heat=(.95, .45), above=.12, curve=.25, r0=(.3, .5)),
        streaks=dict(n=14, seed=13, start=(.0, .6), speed=(.3, .5), stop=1.2, life=(1., 1.7), size=(.014, .022), heat=(1.0, .7), above=.2, curve=.05, even=True, r0=(.3, .5))),
    # GpKlm3 / 3klam: the hollow one. The crust tears open right of the middle from the fourth frame; a horseshoe of
    # shell stays, bright on the left and below, deep red on the right, a knob is thrown out of the top, shards fly.
    '3klam': dict(
        kind='hollow', ramp='ember', seed=3303, cell=128, fill=.9, bake=True,
        at=list(KAT), end=25.5,
        grow=[0.3614, 0.4544, 0.5261, 0.5689, 0.5943, 0.6175, 0.6456, 0.6798, 0.7183, 0.7552, 0.7848, 0.8094, 0.8284, 0.8354, 0.8373, 0.8474, 0.8692, 0.8969, 0.923, 0.9438, 0.9588, 0.9696, 0.9778, 0.984, 0.9893],
        hbar=[0.9261, 0.8531, 0.5566, 0.4631, 0.3705, 0.3541, 0.3604, 0.3187, 0.2912, 0.2463, 0.2096, 0.181, 0.1839, 0.2255, 0.2639, 0.2944, 0.3067, 0.296, 0.2535, 0.2421, 0.2243, 0.198, 0.1607, 0.0961, 0.0051],
        contrast=[0.5, 0.3, 0.24, 0.23, 0.22, 0.21, 0.2, 0.1967, 0.1933, 0.19, 0.175, 0.16, 0.145, 0.13, 0.1225, 0.115, 0.1075, 0.1, 0.095, 0.09, 0.085, 0.08, 0.075, 0.07, 0.065],
        white=[0.0, 0.0484, 0.0854, 0.0354, 0.019, 0.0164, 0.0081, 0.0084, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0],
        centre=(.0, .04), squash=(1.0, 1.0), lobe=.20, lobe_f=1.3, lump=.16, lump_f=3.8, jag=.07, jag_f=11., jag_late=.03,
        warp=(.04, .14, 8.), warp_f=1.6, drift=.008, wobble=.8, dome=.9, rough=.08,
        cells=4.0, seam_w=.6, seam_hot=.9, plate=.9, cells2=12.5, seam2_w=.2, seam2_hot=0., plate2=0., plate2_first=2.,
        blotch=0., blotch_f=1.9, blotch_share=.30, flank=.25, flank_dir=(.8, .2), white_f=1.6, white_grit=.2, rim=[(0, .22), (10, .18), (16, .10), (20, .14), (23, .25), (25, .3)], rim_w=[(0, .16), (10, .16), (18, .30), (25, .45)],
        crack=.25, crack_k=[(0, 1), (14, 1), (17, .5), (25, .3)], crack_flank=.5, crack_f=2.8, crack_from=7., holes=0., hole_from=12., span=(.42, .10), cap=.95, mottle=[(0, 0), (30, 0)], mottle_f=2.2,
        erode=[(0, 0), (11, 0), (17, .12), (21, .2), (25.5, .35)], erode_f=3.2,
        hole=[(0, 0), (2.6, 0), (3.5, .14), (5.5, .26), (8.5, .32), (12.5, .36), (18, .40), (25, .42)], hole_c=[(0, -.1, -.03), (25, -.1, -.03)], hole_sq=(.9, 1.1),
        pits=[(-.36, .02, 3.0, .26), (-.12, -.30, 3.4, .26), (-.20, .30, 3.9, .17), (-.02, .05, 4.8, .20), (-.30, -.36, 6.0, .18)], pit_grow=.15, pit_f=4.0, pit_lob=.20, pit_plate=.2, pit_soft=.07, pit_depth=[(0, .55), (4, .6), (7, 1.), (25, 1.)],
        tears=7., tear_thr=.72, tear_len=.4, hole_f=2.6, hole_lob=.3, hole_jag=.05, hole_jag_f=9., gaps=[(-100, [(0, 0), (12, 0), (18, .15), (25, .3)], 22)],
        lip_w=.12, lip_hot=.10, lip_side=1., lip_dir=215., back=.75, deep_w=.22,
        spikes=[(78, [(0, 0), (2.5, 0), (5, .40), (14, .40), (20, .2), (25, .15)], 9)], glow_at=[(78, .9, 12, .8)],
        hearts=[dict(c=[(0, -.45, -.45), (25, -.45, -.45)], r=[(0, .32), (25, .32)], amp=[(0, 0), (12, 0), (15, .35), (20, .35), (23, .15), (25, 0)], sq=(1., 1.), rag=.35),
                dict(c=[(0, .5, .35), (25, .5, .35)], r=[(0, .24), (25, .24)], amp=[(0, 0), (13, 0), (16, .28), (20, .25), (23, 0)], sq=(.7, 1.2), rag=.35)], heart_cap=.78,
        dusk=[(0, 0), (11, 0), (15, .25), (19, .4), (25.5, .5)], dusk_w=[(0, .3), (14, .35), (20, .55), (25.5, .7)], dusk_rag=.22, dusk_f=4.5,
        white_soft=.3, plate_soft=.45, relief=[(.5, .5), (1.5, .3), (2.5, .24), (6.5, .2), (9.5, .19), (13.5, .13), (17.5, .10), (25.5, .06)], blotch_in=1.6, shade=(1.8, .8, .3, 1.1), seam_break=.5, white_heart=(-.3, -.1, .4), hole_soft=.12, grain=(.006, .5, .8), grain_f=14., steps=12, stepped=.15, edge=.012,
        frags=dict(n=12, seed=3, shard=True, start=(2.2, 5.), speed=(.15, .40), stop=3.5, life=(5., 9.), size=(.05, .085), heat=(.9, .4), above=.1, curve=.2, r0=(.35, .55)),
        streaks=dict(n=10, seed=17, start=(.0, .6), speed=(.3, .5), stop=1.2, life=(1., 1.7), size=(.014, .022), heat=(1.0, .7), above=.2, curve=.05, even=True, r0=(.3, .5))),
    # GpKlm4 / 4klam: the small lopsided hollow one. It opens low and late, keeps a bright crescent above on the left
    # and along the bottom, throws its pieces out to the right and drifts off to the left as it reddens.
    '4klam': dict(
        kind='hollow', ramp='ember', seed=4404, cell=128, fill=.9, bake=True,
        at=list(KAT), end=25.5,
        grow=[0.3323, 0.4133, 0.4628, 0.4845, 0.4936, 0.5009, 0.5111, 0.527, 0.5491, 0.573, 0.5931, 0.6108, 0.6327, 0.6591, 0.6826, 0.7039, 0.7362, 0.7707, 0.7842, 0.7842, 0.7842, 0.7842, 0.7842, 0.7842, 0.7842],
        hbar=[0.9629, 1.0471, 0.7678, 0.716, 0.6477, 0.6219, 0.5672, 0.5555, 0.5138, 0.4752, 0.4429, 0.4132, 0.3802, 0.3856, 0.3988, 0.4047, 0.3893, 0.3309, 0.2768, 0.2415, 0.2155, 0.1843, 0.1364, 0.0703, 0.0],
        contrast=[0.5, 0.3, 0.24, 0.23, 0.22, 0.21, 0.2, 0.1967, 0.1933, 0.19, 0.175, 0.16, 0.145, 0.13, 0.1225, 0.115, 0.1075, 0.1, 0.095, 0.09, 0.085, 0.08, 0.075, 0.07, 0.065],
        white=[0.0061, 0.1216, 0.1432, 0.098, 0.0478, 0.0392, 0.0178, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0],
        centre=(.03, .03), squash=(1.0, .92), path=[(0, 0, 0), (7, 0, 0), (22, -.22, -.08)], lobe=.26, lobe_f=1.4, lump=.16, lump_f=3.8, jag=.07, jag_f=11., jag_late=.03,
        warp=(.04, .14, 8.), warp_f=1.6, drift=.008, wobble=.8, dome=.9, rough=.08,
        cells=3.8, seam_w=.6, seam_hot=.9, plate=.9, cells2=11.5, seam2_w=.2, seam2_hot=0., plate2=0., plate2_first=2.,
        blotch=0., blotch_f=1.9, blotch_share=.15, flank=.22, flank_dir=(.6, -.5), white_f=1.6, white_grit=.2, rim=[(0, .22), (10, .18), (16, .10), (20, .14), (23, .25), (25, .3)], rim_w=[(0, .16), (10, .16), (18, .30), (25, .45)],
        crack=.25, crack_k=[(0, 1), (14, 1), (17, .5), (25, .3)], crack_flank=.5, crack_f=2.8, crack_from=7., holes=0., hole_from=12., span=(.42, .10), cap=.95, mottle=[(0, 0), (30, 0)], mottle_f=2.2,
        erode=[(0, 0), (11, 0), (17, .12), (21, .2), (25.5, .35)], erode_f=3.2,
        hole=[(0, 0), (4.6, 0), (6.5, .14), (9.5, .24), (13, .30), (25, .36)], hole_c=[(0, -.12, -.2), (25, -.12, -.2)], hole_sq=(1.1, .9),
        pits=[(-.22, -.24, 5.2, .28), (.06, -.34, 5.8, .22), (-.44, -.06, 6.6, .20), (-.12, .0, 6.4, .27)], pit_grow=.4, pit_f=3.8, pit_lob=.20, pit_plate=.2, pit_soft=.07, pit_depth=[(0, .55), (6, .6), (9, 1.), (14, 1.), (19, .6), (25, .5)],
        tears=6., tear_thr=.72, tear_len=.4, hole_f=2.6, hole_lob=.3, hole_jag=.05, hole_jag_f=9., gaps=[(-20, [(0, 0), (10, 0), (16, .12), (25, .25)], 25)],
        lip_w=.12, lip_hot=.10, lip_side=1., lip_dir=125., back=.75, deep_w=.22,
        spikes=[(115, [(0, 0), (3, 0), (7, .25), (25, .40)], 12), (-95, [(0, 0), (12, 0), (18, .2), (25, .2)], 14)],
        hearts=[dict(c=[(0, -.3, -.5), (25, -.3, -.5)], r=[(0, .36), (25, .36)], amp=[(0, 0), (11, 0), (14, .55), (19, .55), (22, .2), (25, 0)], sq=(1., 1.), rag=.25),
                dict(c=[(0, .3, .4), (25, .3, .4)], r=[(0, .28), (25, .28)], amp=[(0, 0), (11, 0), (14, .42), (18, .35), (21, 0)], sq=(.7, 1.2), rag=.25)], heart_cap=.78,
        dusk=[(0, 0), (11, 0), (15, .25), (19, .4), (25.5, .5)], dusk_w=[(0, .3), (14, .35), (20, .55), (25.5, .7)], dusk_rag=.22, dusk_f=4.5,
        white_soft=.3, plate_soft=.45, relief=[(.5, .5), (1.5, .3), (2.5, .24), (6.5, .2), (9.5, .19), (13.5, .13), (17.5, .10), (25.5, .06)], blotch_in=.8, shade=(.8, .6, -.5, 1.1), seam_break=.5, white_heart=(-.2, .25, .4), hole_soft=.12, grain=(.006, .5, .8), grain_f=14., steps=12, stepped=.15, edge=.012,
        frags=dict(n=12, seed=5, shard=True, arc=(-22, 50), start=(1.5, 7.), speed=(.25, .5), stop=3.5, life=(6., 10.), size=(.06, .10), heat=(.9, .4), above=.1, curve=.2, r0=(.35, .5)),
        streaks=dict(n=10, seed=19, start=(.0, .6), speed=(.3, .5), stop=1.2, life=(1., 1.7), size=(.014, .022), heat=(1.0, .7), above=.2, curve=.05, even=True, r0=(.3, .5))),
    # GpFbmb / fbmb: the long burst. A squarish splash with one long tongue up to the left and shorter ones to the
    # other corners, a white-hot point right of the middle, veined, no white elsewhere; it stands and dims for 21
    # frames while clumps come off low on the right.
    'fbmb': dict(
        kind='burst', ramp='ember', seed=5001, cell=128, fill=.9, bake=True,
        at=[.5, 1., 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 9.5, 11.5, 13.5, 15.5, 17.5, 19.5, 22.5], end=25.5,
        grow=[0.8477, 0.862, 0.8799, 0.899, 0.9181, 0.9348, 0.9487, 0.9614, 0.9725, 0.9966, 1.043, 1.0898, 1.1211, 1.1391, 1.148, 1.1516, 1.1529, 1.1532, 1.1533, 1.1533, 1.1533, 1.1533, 1.1533, 1.1533, 1.1533],
        hbar=[0.6715, 0.6458, 0.633, 0.6172, 0.5949, 0.5651, 0.535, 0.4945, 0.4512, 0.395, 0.3322, 0.2811, 0.2455, 0.2101, 0.1853, 0.1644, 0.1421, 0.1207, 0.1018, 0.0843, 0.0674, 0.0491, 0.0317, 0.0154, 0.0],
        contrast=[0.24, 0.236, 0.232, 0.228, 0.224, 0.22, 0.216, 0.212, 0.208, 0.204, 0.2, 0.1913, 0.1827, 0.174, 0.1653, 0.1567, 0.148, 0.1393, 0.1307, 0.122, 0.1133, 0.1047, 0.096, 0.0873, 0.0787],
        white=[0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0],
        centre=(-.03, .11), squash=(1.06, .90), arms=8, arm_len=(.50, .72), arm_pow=1.4, square=.5, tongues=[(142, .42, 9), (48, .26, 11), (-35, .30, 9), (-58, .28, 6), (-128, .16, 12)], lump=.2, lump_f=3.2, jag=.10, jag_f=14., jag_late=.03,
        warp=(.03, .08, 12.), warp_f=1.8, drift=.005, wobble=.3,
        fibres=9., fibre_r=3.0, flow=.05, fibre=.5, cells=5.5, seam_w=.14, seam_hot=.0, plate=.1, blotch=.4, blotch_f=3.0,
        tip=.7, core=.05, core_hot=.36, core_pow=.6, core_c=(.10, .0), core_fall=(.45, .28), veins=(1.1, 3.2, .45, .34), cap=.985, mottle=[(0, .03), (9, .05), (25.5, .05)], mottle_f=2.6, rim=[(0, .2), (12, .16), (25, .06)], rim_w=[(0, .35), (25, .35)],
        crack=.25, crack_k=[(0, 1), (30, 1)], crack_flank=.45, crack_f=3., crack_from=7., holes=0., hole_from=10., erode=[(0, .03), (8, .06), (14, .12), (19, .25), (25.5, .5)], erode_f=4.4, erode_dir=(.3, -.3),
        relief=[(.5, .24), (10.5, .2), (25.5, .07)], grain=(.04, .08, 4.), grain_f=40., steps=12, stepped=.2, edge=.012,
        frags=dict(n=8, seed=3, arc=(-40, 35), start=(5., 12.), speed=(.10, .25), stop=4., life=(6., 10.), size=(.03, .05), heat=(.5, .25), above=.05, curve=.2, r0=(.5, .7)),
        streaks=dict(n=14, seed=5, start=(.0, .6), speed=(.3, .5), stop=1.2, life=(1., 1.7), size=(.013, .02), heat=(.86, .55), above=.3, curve=.05, even=True, r0=(.35, .55))),
}

def per_frame(values, tau):
    return float(np.interp(tau, np.arange(len(values)) + .5, values))

# ---------------------------------------------------------------- drawing
def _grid(cell, ss, fill):
    n = cell * ss; c = ((np.arange(n, dtype=F32) + .5) / n * 2 - 1)
    X, Y = np.meshgrid(c, -c)             # x right, y up, the cell from -1 to 1
    return X, Y, X / fill, Y / fill       # and in sprite units

def _centre(P, tau):
    if not P.get('path'): return P['centre']
    t = [p[0] for p in P['path']]; return (P['centre'][0] + float(np.interp(tau, t, [p[1] for p in P['path']])), P['centre'][1] + float(np.interp(tau, t, [p[2] for p in P['path']])))

def _squash(P, tau):
    if not P.get('squash_t'): return P['squash']
    t = [p[0] for p in P['squash_t']]; return (float(np.interp(tau, t, [p[1] for p in P['squash_t']])), float(np.interp(tau, t, [p[2] for p in P['squash_t']])))

def _bump(th, deg, wid):
    d = np.angle(np.exp(1j * (th - np.radians(deg)))); return np.exp(-(d / np.radians(wid)) ** 2).astype(F32)

def _material(P, px, py, tau):
    g = per_frame(P['grow'], tau); S = P['seed']
    if P.get('path') or P.get('squash_t'):   # the newer types: a body that drifts and changes its proportions, slowly
        cx, cy = _centre(P, tau); sx, sy = _squash(P, tau)
        qx = (px - cx) / (g * sx); qy = (py - cy) / (g * sy)
    else:
        qx = (px - P['centre'][0]) / (g * P['squash'][0]); qy = (py - P['centre'][1]) / (g * P['squash'][1])
    w0, w1, wt = P['warp']; A = w0 + w1 * (1 - np.exp(-tau / wt)); f = P['warp_f']; d = P['drift'] * tau
    wx = fbm(qx * f + 31.7 + d, qy * f + 4.1, S + 1, 3) - .5; wy = fbm(qx * f - 12.3, qy * f + 55.5 - d, S + 2, 3) - .5
    return qx + 2 * A * wx, qy + 2 * A * wy

def _finish(P, heat, inside, qx, qy, tau):
    """Common end: the dark rim, cracks, holes, grain, the outline and the colour."""
    S = P['seed']
    er = table(P['erode'], tau)
    if er > 0:   # the body is eaten away: bites out of the outline, gaps and loose clumps
        ef = fbm(qx * P['erode_f'] + 21.3, qy * P['erode_f'] - 17.9, S + 25, 3, .55)
        if P.get('erode_dir'): ef = ef + P['erode_dir'][0] * qx + P['erode_dir'][1] * qy
        inside = inside - er * sstep(.38, .72, ef)
    heat = heat - table(P['rim'], tau) * sstep(table(P['rim_w'], tau), 0, inside)
    mo = table(P['mottle'], tau)
    if mo > 0:   # folds between lumps and dull patches, at a scale between the plates and the whole body
        f = P['mottle_f']; fold = 1 - np.abs(2 * fbm(qx * f + 61.3, qy * f + 27.9, S + 26, 3, .5) - 1)
        heat = heat - mo * (sstep(.72, .97, fold) + .8 * sstep(.45, .65, fbm(qx * f * .8 - 33.1, qy * f * .8 + 71.7, S + 27, 3, .55)) - .4)
    dark = np.zeros_like(heat)
    if P['crack'] > 0:   # thin lines that open with time, first in the regions that cool early
        r = ridge(qx * P['crack_f'] + 7.7, qy * P['crack_f'] - 3.3, S + 20, 3)
        open_ = np.clip((tau - P['crack_from']) / 4., 0, 1)
        flank = fbm(qx * 1.3 + 9, qy * 1.3 + 2, S + 21, 2); where = sstep(0, 1.5, tau - P['crack_from'] + 4.5 * (flank - .5)) * sstep(P['crack_flank'] - .05, P['crack_flank'] + .05, flank)
        dark = P['crack'] * table(P['crack_k'], tau) * sstep(.82 - .10 * open_, .92, r) * where
    if P['holes'] > 0:
        d1, d2, ident = worley(qx * 7.3 + 1.9, qy * 7.3 + 8.4, S + 22)
        late = _hash(np.floor(ident * 977).astype(np.int64), np.zeros(ident.shape, np.int64), S + 23)
        dark = np.maximum(dark, (ident < P['holes']) * sstep(.40, .28, d1 + .1 * (fbm(qx * 15, qy * 15, S + 24, 2) - .5)) * sstep(0, 2.5, tau - P['hole_from'] + 4 * (late - .5)))
    g0, g1, gt = P['grain']; amp = g0 + g1 * np.exp(-tau / gt); f = P['grain_f']
    grain = .6 * vnoise(qx * f + 3.1, qy * f + 1.7, S + 30) + .4 * vnoise(qx * f * 2.3 - 8.8, qy * f * 2.3 + 5.5, S + 31) - .5
    heat = heat * (1 + 2 * amp * grain) * (1 - dark)
    mask = sstep(-P['edge'], P['edge'], inside)
    return colour(heat, P) * mask[..., None]

def _solid(P, px, py, tau):
    heat, inside, qx, qy = _solid_core(P, px, py, tau)
    return _finish(P, heat.astype(F32), inside, qx, qy, tau)

def _solid_core(P, px, py, tau):
    S = P['seed']; qx, qy = _material(P, px, py, tau)
    r = np.hypot(qx, qy)
    lob = P['lobe'] * 2 * (fbm(qx * P['lobe_f'] + 2.2, qy * P['lobe_f'] + 9.4, S + 3, 3) - .5) + P['lump'] * 2 * (fbm(qx * P['lump_f'] - 6.1, qy * P['lump_f'] + 3.3, S + 4, 2) - .5)
    if P.get('spikes'):   # tongues the body throws out, each in its own direction and at its own time
        th = np.arctan2(qy, qx); rag = .55 + .9 * fbm(qx * 2.3 + 41.1, qy * 2.3 - 13.7, S + 60, 3, .6)
        for deg, tab, wid in P['spikes']:
            a = table(tab, tau)
            if a != 0: lob = lob + a * _bump(th, deg, wid) * rag
    inside = 1 - r / (1 + lob)
    late = np.clip(tau / 10., 0, 1)
    inside = inside + (P['jag'] + P['jag_late'] * late) * 2 * (fbm(qx * P['jag_f'] + 5.5, qy * P['jag_f'] - 7.7, S + 5, 3, .6) - .5)
    # Plates with bent edges, seams of uneven width.
    wob = P['wobble']; bx = wob * (fbm(qx * 3.3 + 8.1, qy * 3.3 - 1.4, S + 14, 4, .62) - .5); by = wob * (fbm(qx * 3.3 - 5.2, qy * 3.3 + 7.9, S + 15, 4, .62) - .5)
    d1, d2, ident = worley((qx + bx) * P['cells'] + 3.3, (qy + by) * P['cells'] + 6.6, S + 6)
    wide = .45 + 1.1 * fbm(qx * 3.1 + 4.4, qy * 3.1 + 2.2, S + 16, 2)
    seam = 1 - sstep(0, P['seam_w'] * wide, d2 - d1)
    if P.get('seam_break'):   # seams that break off: a seam glows only where a slow field lets it, so the plates do not stand in a closed net
        seam = seam * sstep(P['seam_break'] - .08, P['seam_break'] + .08, fbm(qx * 2.1 + 51.7, qy * 2.1 - 30.3, S + 19, 2))
    e1, e2, ident2 = worley((qx + bx * .7) * P['cells2'] - 4.4, (qy + by * .7) * P['cells2'] + 1.1, S + 9)
    seam2 = 1 - sstep(0, P['seam2_w'] * wide, e2 - e1)
    # Dull plates in large patches, more of them on one flank and towards the rim.
    bf = fbm(qx * P['blotch_f'] + 13.1, qy * P['blotch_f'] - 2.9, S + 12, 3, .55) + .12 * (ident - .5) + P['flank'] * (qx * P['flank_dir'][0] + qy * P['flank_dir'][1]) + .10 * r
    bt = np.quantile(bf[inside > 0][::7], 1 - P['blotch_share']); blot = sstep(bt - .02, bt + .02, bf)
    crust = fbm(qx * 6.1 + 1.2, qy * 6.1 + 3.4, S + 17, 3, .6) - .5
    if P.get('plate_soft'):   # the 128-texel types: a plate's own shade runs out towards its seam over a few texels, so plates meet in a glowing line and not in a step
        A = P['plate'] * 2 * (ident - .5) * sstep(0, P['plate_soft'], d2 - d1) + P['plate2'] * (1 + P['plate2_first'] * np.exp(-tau / 1.5)) * 2 * (ident2 - .5) * sstep(0, P['plate_soft'], e2 - e1) + P['dome'] * (sstep(.55, .05, d1) - .5) \
            + P['rough'] * 2 * crust - (P['seam_hot'] * seam + P['seam2_hot'] * seam2 * (1 - seam)) * (1 - .7 * blot)
    else:
        A = P['plate'] * 2 * (ident - .5) + P['plate2'] * (1 + P['plate2_first'] * np.exp(-tau / 1.5)) * 2 * (ident2 - .5) + P['dome'] * (sstep(.55, .05, d1) - .5) \
            + P['rough'] * 2 * crust - (P['seam_hot'] * seam + P['seam2_hot'] * seam2 * (1 - seam)) * (1 - .7 * blot)
    if P.get('shade'):   # one flank duller than the other, in large soft fields: relief that costs no fine detail
        amount, dx, dy, f = P['shade']; A = A + amount * (dx * qx + dy * qy + 1.2 * 2 * (fbm(qx * f + 71.3, qy * f - 22.9, S + 18, 2) - .5))
    if P.get('blotch_in'): A = A + P['blotch_in'] * (blot - .5)   # the dull patches as part of the pattern, so that one number sets all of a frame's relief
    hb = per_frame(P['hbar'], tau); heat = np.maximum(hb - per_frame(P['contrast'], tau) * (A + .1) - P['blotch'] * float(np.clip((hb - .45) / .35, 0, 1)) * blot, hb - P['span'][0])
    knee = P['cap'] - P['span'][1]; heat = np.where(heat > knee, knee + P['span'][1] * np.tanh((heat - knee) / P['span'][1]), heat)   # the hottest plates are pressed together under the cap, not cut off
    if P.get('hearts'):   # hot hearts: lopsided fields of heat that move and shrink, their edge torn by noise; everything else can then be dim
        hn = 2 * (fbm(qx * P.get('heart_f', 3.4) + 83.1, qy * P.get('heart_f', 3.4) - 47.3, S + 70, 3, .6) - .5); glow = np.zeros_like(heat)
        for H in P['hearts']:
            a = table(H['amp'], tau)
            if a <= 0: continue
            t = [p[0] for p in H['c']]; hx = float(np.interp(tau, t, [p[1] for p in H['c']])); hy = float(np.interp(tau, t, [p[2] for p in H['c']]))
            d = np.hypot((qx - hx) / H['sq'][0], (qy - hy) / H['sq'][1]) / table(H['r'], tau) + H['rag'] * hn
            glow = np.maximum(glow, a * sstep(1., .1, d))
        heat = np.minimum(heat + glow, np.maximum(heat, P.get('heart_cap', P['cap'])))
    if P.get('dusk'):     # the outskirts burn down: heat falls towards the outline along a torn front, so the edge goes through deep red into black
        dk = table(P['dusk'], tau)
        if dk > 0:
            dn = 2 * (fbm(qx * P['dusk_f'] - 19.7, qy * P['dusk_f'] + 66.1, S + 71, 4, .62) - .5)
            heat = heat - dk * sstep(table(P['dusk_w'], tau), 0, inside + P['dusk_rag'] * dn)
    for deg, amount, wid, r0 in P.get('glow_at', ()):   # a place on the outline that stays hot (a thrown knob)
        heat = np.minimum(heat + amount * min(1., hb / .45) * _bump(np.arctan2(qy, qx), deg, wid) * sstep(r0 - .25, r0, r), np.maximum(heat, P['cap']))
    wh = per_frame(P['white'], tau)
    if wh > 0:      # white patches and veins: the hottest places of the first frames
        w = fbm(qx * P['white_f'] - 1.7, qy * P['white_f'] + 4.9, S + 13, 5, .72) + P.get('white_seam', .10) * seam + P['white_grit'] * (ident2 - .5)
        if P.get('white_heart'):   # the white gathers in one heart instead of lying in patches all over
            hx, hy, k = P['white_heart']; w = w + k * (1 - np.hypot(qx - hx, qy - hy))
        thr = np.quantile(w[inside > 0][::7], 1 - min(wh, .95))
        if P.get('white_soft'): heat = np.maximum(heat, 1.04 * sstep(thr - P['white_soft'], thr + .006, w) ** 1.5)   # white with a pale shoulder round it
        else: heat = np.maximum(heat, 1.04 * sstep(thr - .012, thr + .006, w))
    return heat, inside, qx, qy

def _hollow(P, px, py, tau):
    """A shell that tears open: the solid body's crust, a hole torn into it with rents running outward, the far
    side seen dimly through it and nothing in the middle (black is added to the scene: one looks through), a hot
    lip where the shell is seen edge-on."""
    heat, inside, qx, qy = _solid_core(P, px, py, tau); S = P['seed']; h = table(P['hole'], tau)
    if P.get('pits'):
        # The shell burns open from several places that run together into one broad, uneven pit. Each place is
        # (x, y, the frame it starts, its final radius) in body radii. No rents, no closed rim: the pit's edge is
        # lumpy at the size of the plates and soft, its floor goes from dull red to nothing.
        t = [p[0] for p in P['hole_c']]; cx = float(np.interp(tau, t, [p[1] for p in P['hole_c']])); cy = float(np.interp(tau, t, [p[2] for p in P['hole_c']]))
        th = np.arctan2(qy - cy, qx - cx); open_ = np.full(heat.shape, -9., F32)
        for x, y, t0, rm in P['pits']:
            a = tau - t0
            if a <= 0: continue
            rr = rm * float(sstep(0, 4, a)) * (1 + P['pit_grow'] * min(a / 20., 1.))
            open_ = np.maximum(open_, rr - np.hypot((qx - x) / P['hole_sq'][0], (qy - y) / P['hole_sq'][1]) - .06 * (1 - float(sstep(0, 2, a))))
        if open_.max() > -1:
            d1, d2, ident = worley(qx * P['pit_f'] + 5.7, qy * P['pit_f'] - 2.3, S + 55)
            open_ = open_ + P['pit_lob'] * 2 * (fbm(qx * P['hole_f'] + 3.1, qy * P['hole_f'] - 8.2, S + 51, 3) - .5) + P['pit_plate'] * (ident - .5) * sstep(0, .25, d2 - d1) \
                + P['hole_jag'] * 2 * (fbm(qx * P['hole_jag_f'] + 9.9, qy * P['hole_jag_f'] + 4.4, S + 52, 3, .6) - .5)
            for deg, tab, wid in P.get('gaps', ()): open_ = open_ + table(tab, tau) * _bump(th, deg, wid)
            hb = per_frame(P['hbar'], tau)
            side = 1 - P['lip_side'] * (.5 - .5 * np.cos(th - np.radians(P['lip_dir'])))
            lip = sstep(-P['lip_w'], 0, open_) * side * (.45 + 1.1 * fbm(qx * 7.1 - 2.2, qy * 7.1 + 6.6, S + 53, 3, .6))
            heat = np.minimum(heat + P['lip_hot'] * min(1., hb / .45) * lip, np.maximum(heat, P['cap']))
            back = hb * P['back'] * sstep(P['deep_w'], 0, open_) * (.6 + .8 * fbm(qx * 4.3 + 15.5, qy * 4.3 - 6.1, S + 54, 3, .6))
            m = sstep(-P['pit_soft'], P['pit_soft'], open_) * table(P['pit_depth'], tau)
            heat = heat * (1 - m) + np.minimum(back, heat) * m
    elif h > 0:
        t = [p[0] for p in P['hole_c']]; cx = float(np.interp(tau, t, [p[1] for p in P['hole_c']])); cy = float(np.interp(tau, t, [p[2] for p in P['hole_c']]))
        ux = (qx - cx) / P['hole_sq'][0]; uy = (qy - cy) / P['hole_sq'][1]; d = np.hypot(ux, uy); th = np.arctan2(uy, ux)
        k = P['tears'] / 2.; rent = sstep(P['tear_thr'], 1., ridge(np.cos(th) * k + 13.3, np.sin(th) * k + 7.1, S + 50, 2)) ** 1.5
        lobn = 2 * (fbm(qx * P['hole_f'] + 3.1, qy * P['hole_f'] - 8.2, S + 51, 3) - .5)
        reach = h * (1 + P['hole_lob'] * lobn + P['tear_len'] * rent)
        for deg, tab, wid in P.get('gaps', ()):   # where the hole breaks through the outline: the ring becomes a horseshoe
            reach = reach + table(tab, tau) * _bump(th, deg, wid)
        open_ = 1 - d / np.maximum(reach, 1e-3) + P['hole_jag'] * 2 * (fbm(qx * P['hole_jag_f'] + 9.9, qy * P['hole_jag_f'] + 4.4, S + 52, 3, .6) - .5)
        hb = per_frame(P['hbar'], tau)
        side = 1 - P['lip_side'] * (.5 - .5 * np.cos(th - np.radians(P['lip_dir'])))
        lip = sstep(-P['lip_w'], 0, open_) * side * (.45 + 1.1 * fbm(qx * 7.1 - 2.2, qy * 7.1 + 6.6, S + 53, 3, .6))
        heat = np.minimum(heat + P['lip_hot'] * min(1., hb / .45) * lip, np.maximum(heat, P['cap']))
        back = hb * P['back'] * sstep(P['deep_w'], 0, 1 - d / np.maximum(h * (1 + P['hole_lob'] * lobn), 1e-3)) * (.75 + .5 * fbm(qx * 3.1 + 15.5, qy * 3.1 - 6.1, S + 54, 2, .5))
        e = .02 + P.get('hole_soft', 0.) * float(np.clip((tau - 10.) / 10., 0, 1))   # the torn edge turns soft as the fire turns to smoke
        m = sstep(-e, e, open_)
        heat = heat * (1 - m) + back * m
    return _finish(P, heat.astype(F32), inside, qx, qy, tau)

def _burst(P, px, py, tau):
    S = P['seed']; qx, qy = _material(P, px, py, tau)
    r = np.hypot(qx, qy); th = np.arctan2(qy, qx)
    # Tongues: uneven arms round the middle. The angle is taken on a circle so that the noise closes.
    k = P['arms'] / (2 * np.pi); cx = np.cos(th) * k * 3.14159; cy = np.sin(th) * k * 3.14159
    arm = fbm(cx + 40.5, cy + 20.5, S + 3, 2, .45)
    arm = ((arm - arm.min()) / (arm.max() - arm.min())) ** P['arm_pow']
    reach = P['arm_len'][0] + (P['arm_len'][1] - P['arm_len'][0]) * arm
    if P.get('square'): reach = reach / np.maximum(np.abs(np.cos(th)), np.abs(np.sin(th))) ** P['square']   # a squarish body: longer towards the corners
    for deg, amount, wid in P.get('tongues', ()): reach = reach + amount * _bump(th, deg, wid)
    lr = np.log(r + .06); fx = np.cos(th) * P['fibres'] / 2; fy = np.sin(th) * P['fibres'] / 2
    fib = fbm(fx + 11.1 + .35 * lr, fy + lr * P['fibre_r'] - P['flow'] * tau + 3.3, S + 4, 3, .55)
    inside = 1 - r / reach + P['lump'] * 2 * (fbm(qx * P['lump_f'] - 6.1, qy * P['lump_f'] + 3.3, S + 5, 2) - .5) + .20 * (fib - .5) * sstep(.15, .7, r)
    late = np.clip(tau / 8., 0, 1)
    inside = inside + (P['jag'] + P['jag_late'] * late) * 2 * (fbm(qx * P['jag_f'] + 5.5, qy * P['jag_f'] - 7.7, S + 6, 3, .6) - .5)
    wob = P['wobble']; bx = wob * (fbm(qx * 2.3 + 8.1, qy * 2.3 - 1.4, S + 14, 2) - .5); by = wob * (fbm(qx * 2.3 - 5.2, qy * 2.3 + 7.9, S + 15, 2) - .5)
    # Plates drawn out along the radius: they are sampled closer together across it than along it.
    sx = (qx + bx) / (r + .25) ** .45; sy = (qy + by) / (r + .25) ** .45
    d1, d2, ident = worley(sx * P['cells'] + 3.3, sy * P['cells'] + 6.6 - P['flow'] * tau * .3, S + 7)
    seam = 1 - sstep(0, P['seam_w'] * (.5 + fbm(qx * 3.1 + 4.4, qy * 3.1 + 2.2, S + 16, 2)), d2 - d1)
    blot = sstep(.46, .56, fbm(qx * P['blotch_f'] + 13.1, qy * P['blotch_f'] - 2.9, S + 12, 3, .55))
    A = P['plate'] * 2 * (ident - .5) + P['fibre'] * (1 - .65 * late) * 2 * (fib - .5) + P['blotch'] * (.7 + .5 * late) * blot + P['tip'] * sstep(.15, 1., r / reach) - P['seam_hot'] * seam
    if P.get('veins'):   # veins: a net of brighter, bent threads between duller lumps, broken off in stretches
        amount, f, w0, brk = P['veins']
        v = ridge((qx + bx) * f + 23.9, (qy + by) * f - 41.2, S + 70, 2)
        v = sstep(w0, .96, v) * sstep(brk - .1, brk + .1, fbm(qx * 1.9 + 77.7, qy * 1.9 - 12.1, S + 71, 2))
        A = A - amount * (v - .25)
    hb = per_frame(P['hbar'], tau); k = P['core_hot'] * min(1., hb / .3) ** P.get('core_pow', 1.5)
    rc = np.hypot(qx - P['core_c'][0], qy - P['core_c'][1]) if P.get('core_c') else r
    heat = np.minimum(hb - per_frame(P['contrast'], tau) * (A - .5) + k * np.exp(-(rc / P['core']) ** 2) + .45 * k * np.exp(-(rc / (P['core'] * 2.8)) ** 2), P['cap'])
    if P.get('core_fall'):   # the hot point: small and hard, its light falling off outward without a flat patch
        amount, far = P['core_fall']
        heat = np.minimum(hb - per_frame(P['contrast'], tau) * (A - .5) + k * np.exp(-(rc / P['core']) ** 2) + amount * k * np.exp(-rc / far), P['cap'])
    return _finish(P, heat.astype(F32), inside, qx, qy, tau)

def _pieces(P, spec, px, py, tau, shutter, out, thin):
    """Fragments (torn, burning) or thin streaks on fixed paths; each as long as its way since tau - shutter."""
    rng = np.random.default_rng(P['seed'] * 1000 + spec['seed']); n = spec['n']
    ang = (np.arange(n) + rng.uniform(-.42, .42, n)) / n * 2 * np.pi + rng.uniform(0, 6.28)
    start = rng.uniform(*spec['start'], n); speed = rng.uniform(*spec['speed'], n); life = rng.uniform(*spec['life'], n)
    size = rng.uniform(*spec['size'], n); curve = rng.uniform(-spec['curve'], spec['curve'], n); r0 = rng.uniform(.25, .5, n); tex = rng.integers(0, 9999, n)
    if spec.get('arc'):   # thrown to one side: (middle of the fan in degrees, its half-width)
        ang = np.radians(spec['arc'][0]) + ((np.arange(n) + rng.uniform(.1, .9, n)) / n - .5) * 2 * np.radians(spec['arc'][1])
    if spec.get('r0'): r0 = spec['r0'][0] + (r0 - .25) / .25 * (spec['r0'][1] - spec['r0'][0])
    if spec.get('shard'): turn = rng.uniform(0, 6.28, n); spin = rng.uniform(-.35, .35, n); faces = rng.uniform(.55, 1.25, (n, 5)); skew = rng.uniform(-.5, .5, (n, 5))
    def place(i, t):
        a = max(t - start[i], 0.); r = r0[i] + speed[i] * (1 - np.exp(-a / spec['stop'])); th = ang[i] + curve[i] * (1 - np.exp(-a / spec['stop']))
        return np.array([r * np.cos(th), r * np.sin(th)])
    for i in range(n):
        a = tau - start[i]
        if a <= 0 or a >= life[i]: continue
        u = a / life[i]; head = place(i, tau); back = place(i, max(tau - shutter, start[i]))
        way = head - back; L = float(np.hypot(*way)); d = way / L if L > 1e-5 else np.array([np.cos(ang[i]), np.sin(ang[i])])
        s = size[i] * (1 - .55 * u); tail = L + (2.5 if thin else 2.2) * s * (1 - u) + s
        reach = tail + 3 * s
        x0 = int(np.searchsorted(px[0], min(head[0], back[0]) - reach)); x1 = int(np.searchsorted(px[0], max(head[0], back[0]) + reach))
        y1 = px.shape[0] - int(np.searchsorted(py[::-1, 0], min(head[1], back[1]) - reach)); y0 = px.shape[0] - int(np.searchsorted(py[::-1, 0], max(head[1], back[1]) + reach))
        if x1 <= x0 or y1 <= y0: continue
        X = px[y0:y1, x0:x1] - head[0]; Y = py[y0:y1, x0:x1] - head[1]
        al = X * d[0] + Y * d[1]; ac = -X * d[1] + Y * d[0]
        nz = fbm(al / s * (.5 if thin else .9) + tex[i], ac / s * .9 + 3.1 * tex[i], P['seed'] + 40, 2, .6) - .5
        if thin and spec.get('even'):
            # A line exactly as long as the way since the picture before and equally bright along it: two pictures
            # half each then show one line, never two heads.
            tail = L + s
            body = sstep(1, .35, np.abs(ac) / s) * sstep(-tail, -tail + s, al) * sstep(s, 0, al) * (.8 + .4 * sstep(-.2, .2, nz))
            heat = (spec['heat'][0] + (spec['heat'][1] - spec['heat'][0]) * u) * np.ones_like(al)
        elif spec.get('shard') and not thin:
            # A torn piece of the shell: a plate with straight broken sides that turns slowly, a short burning tail.
            c, sn = np.cos(turn[i] + spin[i] * a), np.sin(turn[i] + spin[i] * a); plate = np.full(al.shape, 9., F32)
            for f in range(5):
                phi = (f + skew[i, f]) * 2 * np.pi / 5; plate = np.minimum(plate, 1 - ((al * c + ac * sn) * np.cos(phi) + (ac * c - al * sn) * np.sin(phi)) / (s * faces[i, f]))
            wt = .55 * s * np.clip(1 + al / tail, 0, 1) ** .8 + 1e-6
            body = np.maximum(sstep(0, .12, plate + .35 * nz), .8 * sstep(0, .3, 1 - np.abs(ac) / wt + .9 * nz) * sstep(-tail, -tail * .3, al) * (al < 0))
            heat = (spec['heat'][0] + (spec['heat'][1] - spec['heat'][0]) * u) * (.62 + .38 * sstep(.25, .0, plate)) * (1 + .45 * nz)
        elif thin:
            w = s * np.clip(1 + al / tail, 0, 1) ** .6 + 1e-6
            body = sstep(1, .35, np.abs(ac) / w) * sstep(-tail, -tail * .15, al) * sstep(s, 0, al) * (.55 + .9 * sstep(-.2, .2, nz))
            heat = (spec['heat'][0] + (spec['heat'][1] - spec['heat'][0]) * u) * (.55 + .45 * np.clip(1 + al / tail, 0, 1))
        else:
            # A torn piece: a lump with a broken outline, then a burning tail that thins.
            w = s * (1 + .9 * nz) * np.where(al > 0, 1, np.clip(1 + al / tail, 0, 1) ** .8) + 1e-6
            lump = 1 - np.hypot(np.maximum(al, 0) / (s * 1.15), ac / w) + .9 * nz
            body = sstep(0, .3, np.where(al > 0, lump, 1 - np.abs(ac) / w + .9 * nz)) * sstep(-tail, -tail * .3, al)
            heat = (spec['heat'][0] + (spec['heat'][1] - spec['heat'][0]) * u) * (.5 + .5 * np.clip(1 + al / (tail * .8), 0, 1)) * (1 + .5 * nz)
        fade = sstep(1, .75, u); heat = np.minimum(heat, per_frame(P['hbar'], tau) + spec['above'])
        out[y0:y1, x0:x1] += colour(heat.astype(F32) * fade, P, 0) * (body * sstep(0, .25, a))[..., None].astype(F32)

def render(name, tau, cell=None, ss=SS, shutter=1., parts=('body', 'frags', 'streaks'), P=None):
    """One picture, float RGB 0..1, cell x cell."""
    P = P or TYPES[name]; cell = cell or P['cell']
    X, Y, px, py = _grid(cell, ss, P['fill'])
    out = np.zeros(X.shape + (3,), F32)
    if 'body' in parts: out += {'solid': _solid, 'burst': _burst, 'hollow': _hollow}[P['kind']](P, px, py, tau)
    if 'frags' in parts and P.get('frags'): _pieces(P, P['frags'], px, py, tau, shutter, out, False)
    if 'streaks' in parts and P.get('streaks'): _pieces(P, P['streaks'], px, py, tau, shutter, out, True)
    # Light stays inside the middle 15/16 of the cell; the outermost texel is black.
    lim = 1 - 1 / 16
    out *= (sstep(lim, lim - .05, np.abs(X)) * sstep(lim, lim - .05, np.abs(Y)))[..., None]
    out = np.clip(out, 0, 1).reshape(cell, ss, cell, ss, 3).mean((1, 3))
    out[0] = out[-1] = 0; out[:, 0] = out[:, -1] = 0
    return out

def shutters(P):
    at = P['at']; return [at[0]] + [b - a for a, b in zip(at, at[1:])]

def bake(name, cell=None, ss=SS):
    P = TYPES[name]
    return np.stack([np.round(render(name, t, cell, ss, s) * 255).astype(np.uint8) for t, s in zip(P['at'], shutters(P))])

if __name__ == '__main__':
    out = HERE / 'baked'; out.mkdir(exist_ok=True)
    if sys.argv[1] == 'bake':
        n = sys.argv[2]; c = int(sys.argv[3]) if len(sys.argv) > 3 else TYPES[n]['cell']
        a = bake(n, c); (out / f'{n}-{c}.rgb').write_bytes(a.tobytes()); print(n, a.shape, hashlib.sha256(a.tobytes()).hexdigest())
    elif sys.argv[1] == 'all':
        lines = []
        for n, P in TYPES.items():
            if not P.get('bake'): continue
            if len(sys.argv) > 2 and n not in sys.argv[2:]: continue
            a = bake(n); f = f"{n}-{P['cell']}.rgb"; (out / f).write_bytes(a.tobytes()); lines.append(f"{hashlib.sha256(a.tobytes()).hexdigest()}  {f}")
            print(lines[-1], a.shape)
        if len(sys.argv) == 2: (out / 'SHA256SUMS').write_text('\n'.join(lines) + '\n')
