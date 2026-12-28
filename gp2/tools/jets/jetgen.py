#!/usr/bin/env python3
"""Our own drawn jets and flames: the generator of one 256 x 256 atlas for five parts (25 December 2026).

  jetgen.py            writes baked/jets-256.rgb (level 0), baked/jets-256.mips (all nine levels, largest first),
                       baked/SHA256SUMS and atlas.png (4x, for looking only)

No disc art is read here. Every picture is worked out from seeded noise; RGB on black, to be added to the scene.
CELLS gives each picture's place (x, y, width, height), all on multiples of 16 so that mip levels 0 to 4 never mix
two cells; every cell's outermost texel is black.

Pictures (u runs along the flame from its root, v across it):
  tongue0-3   muzzle flash from the side: a white-hot spear with torn orange flanks and a dark red forked tip
  star0-1     muzzle flash across the barrel: five uneven flame petals round a dark middle
  pod0-1      the player's pod plume: a hard white lance in a streaked blue sheath, standing shock knots
  mid0-1      the Venom's middle plume: the same build, white in steel blue, shorter and fuller
  knots       travelling shock knots, white-blue; tiles every 16 texels along u (the draw slides a window over it)
  cap_pod, cap_mid   the plumes seen along their axis: a ragged white heart with short streaks
  exh_rose, exh_white   the exhaust star's heart: hard white core, tight glow, eight uneven rays
  needle      the star's long spike, a thin white line (drawn as a thin quad of its own, so it stays thin)
  gout0-2     the Raptor's cannon flame from the side: a white ball at the muzzle, a torn orange body, licks, scraps
  burst       the same flame seen along the barrel: a ragged ball with tongues

Memory: a few MB. Deterministic: the seeds are in the calls at the bottom.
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
    u = fx * fx * fx * (fx * (fx * 6 - 15) + 10); v = fy * fy * fy * (fy * (fy * 6 - 15) + 10)
    a = _hash(xi, yi, seed); b = _hash(xi + 1, yi, seed); c = _hash(xi, yi + 1, seed); d = _hash(xi + 1, yi + 1, seed)
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v

def fbm(x, y, seed, octaves=4, gain=.5, lac=2.03):
    out = np.zeros(np.broadcast(x, y).shape, F32); amp = 1.; total = 0.
    for o in range(octaves):
        out += amp * vnoise(x, y, seed + 101 * o); total += amp; amp *= gain
        x, y = (x * .8 - y * .6) * lac + 17.3, (x * .6 + y * .8) * lac - 9.1
    return out / total

def sfbm(x, y, seed, octaves=3, gain=.55):
    """Summed noise that keeps its axes (no turn between octaves): for fibres stretched along x."""
    out = np.zeros(np.broadcast(x, y).shape, F32); amp = 1.; total = 0.
    for o in range(octaves):
        out += amp * vnoise(x * 2 ** o + 31.7 * o, y * 2 ** o - 12.9 * o, seed + 71 * o); total += amp; amp *= gain
    return out / total

def sstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def table(points, x):
    xs, ys = zip(*points); return np.interp(x, xs, ys).astype(F32)

def rnd(seed, k):
    return float(_hash(np.array([k]), np.array([seed]), 977)[0])

# ---------------------------------------------------------------- colour
RAMPS = {
    # muzzle flash: white, pale gold, orange, rust, dark red
    'flash': [(0, (0, 0, 0)), (.08, (40, 0, 0)), (.18, (112, 16, 0)), (.30, (178, 50, 0)), (.42, (228, 94, 8)), (.54, (250, 142, 22)),
              (.66, (255, 192, 52)), (.78, (255, 230, 112)), (.9, (255, 248, 200)), (1, (255, 255, 255)), (2, (255, 255, 255))],
    # the Raptor's flame: saturated; it stays orange and yellow, white only in the heart, a deep red rim
    'raptor': [(0, (0, 0, 0)), (.07, (60, 6, 0)), (.15, (132, 22, 2)), (.25, (206, 70, 10)), (.36, (246, 124, 26)), (.48, (252, 170, 50)),
               (.60, (254, 208, 70)), (.72, (255, 234, 96)), (.84, (255, 250, 140)), (1, (255, 255, 196)), (1.15, (255, 255, 236)), (2, (255, 255, 255))],
    # pod plume: the blue of SHP 4985 added up until it is white
    'pod': [(0, (0, 0, 0)), (.06, (0, 0, 22)), (.14, (4, 10, 78)), (.24, (14, 34, 150)), (.36, (30, 64, 214)), (.48, (54, 98, 242)),
            (.60, (94, 148, 252)), (.72, (158, 204, 255)), (.84, (228, 244, 255)), (.94, (250, 253, 255)), (1, (255, 255, 255)), (2, (255, 255, 255))],
    # middle plume: SHP 4989, white in steel blue with a cyan flank
    'mid': [(0, (0, 0, 0)), (.06, (0, 6, 14)), (.14, (2, 26, 48)), (.24, (14, 62, 100)), (.36, (40, 110, 160)), (.48, (80, 160, 210)),
            (.60, (130, 204, 240)), (.72, (190, 232, 250)), (.84, (232, 246, 253)), (.94, (250, 253, 255)), (1, (255, 255, 255)), (2, (255, 255, 255))],
    'rose': [(0, (0, 0, 0)), (.05, (8, 2, 4)), (.12, (26, 9, 15)), (.24, (60, 24, 38)), (.38, (120, 50, 76)), (.52, (190, 88, 128)),
             (.66, (236, 140, 180)), (.8, (252, 200, 226)), (.92, (255, 238, 250)), (1, (255, 252, 255)), (2, (255, 255, 255))],
    'white': [(0, (0, 0, 0)), (.05, (8, 8, 8)), (.12, (26, 26, 26)), (.24, (72, 72, 72)), (.38, (140, 140, 140)), (.52, (172, 172, 172)),
              (.66, (204, 204, 204)), (.8, (238, 238, 238)), (.92, (252, 252, 252)), (1, (255, 255, 255)), (2, (255, 255, 255))],
}

def colour(heat, ramp, steps=0, stepped=0.):
    """Part of the heat goes in steps, so that zones of one colour meet in hard lines."""
    h = np.clip(heat, 0, 2)
    if stepped > 0: h = (h + stepped * ((np.floor(h * steps) + .5) / steps - h)) * sstep(0, .6 / steps, h)
    r = RAMPS[ramp]; xs = [p[0] for p in r]
    return np.stack([np.interp(h, xs, [p[1][k] for p in r]).astype(F32) for k in range(3)], -1) / 255

def grid(w, h):
    """x along (0 .. 2 w / h), y across (-1 .. 1), in half-heights; u = 0 .. 1 along."""
    W, H = w * SS, h * SS
    yy, xx = np.mgrid[0:H, 0:W].astype(F32)
    x = (xx + .5) / H * 2; y = (yy + .5) / H * 2 - 1
    return x, y, (xx + .5) / W

def finish(rgb, w, h):
    """Master to cell: box filter, black outermost texel, 8 bits."""
    a = rgb.reshape(h, SS, w, SS, 3).mean((1, 3))
    a[0] = a[-1] = 0; a[:, 0] = a[:, -1] = 0
    return np.round(np.clip(a, 0, 1) * 255).astype(np.uint8)

# ---------------------------------------------------------------- a flame seen from the side
def flame(w, h, seed, P):
    """A torn flame along x. The outline is a hard threshold of a lumpy, barbed radius; inside, plates of unlike heat
    meet in hard lines round a hot heart; spikes shoot off the flanks; notches and holes eat the far end."""
    x, y, u = grid(w, h); A = 2 * w / h
    wx = (fbm(x * P['warp_f'], y * P['warp_f'], seed + 1) - .5); wy = (fbm(x * P['warp_f'] + 40, y * P['warp_f'], seed + 2) - .5)
    k = P['warp'] * (.4 + u)
    xw = x + k * wx; yw = y + k * wy
    uw = np.clip(xw / A, 0, 1)
    half = table(P['width'], uw)                     # the envelope's half-width
    mid = table(P['mid'], uw) + P['meander'] * (vnoise(xw * .9, 0 * xw, seed + 3) - .5) * uw
    xs = xw + P['lean'] * np.abs(yw - mid)           # barbs: the outline's lumps lean back with the flow
    side = np.sign(yw - mid)
    lump = (fbm(xs * P['lump_f'], side * 3.1 + yw * .6, seed + 4, 3) - .5) * 2
    jag = (fbm(xs * P['jag_f'], yw * P['jag_f'] * .7, seed + 5, 3) - .5) * 2
    edge = half * (1 + P['lump'] * lump * (.5 + uw) + P['jag'] * jag)
    r = np.abs(yw - mid) / np.maximum(edge, 1e-4)
    plate = np.clip((fbm(xw * P['plate_f'], yw * P['plate_f'] * 1.3, seed + 7, 2) - .5) * 3.2 + .5, 0, 1)
    fib = sfbm(xw * P['fib_x'], yw * P['fib_y'], seed + 6) - .5
    hot = table(P['hot'], uw)
    heat = hot * (1 - np.clip(r, 0, 1) ** P['fall']) ** P['pow'] * (1 - P['plate'] * (1 - plate)) + P['fibre'] * fib
    core = table(P['core'], uw)                      # the heart: a harder, narrower body inside
    rc = np.abs(yw - mid) / np.maximum(half * core * (1 + .5 * lump + .35 * jag), 1e-4)
    heat = np.maximum(heat, P['core_heat'] * (1 - P['core_plate'] * (1 - plate)) * sstep(1.1, .7, rc) * (core > 0))
    heat = np.maximum(heat, 0) + P['floor'] * hot
    er = fbm(xs * P['erode_f'], yw * P['erode_f'], seed + 8, 3)      # notches and holes towards the tip
    eat = table(P['erode'], uw)
    body = sstep(1 + P['aa'], 1 - P['aa'], r) * sstep(eat - .04, eat + .04, er + .25 * (1 - np.clip(r, 0, 1)))
    heat = heat * body
    for i in range(P['spikes']):                     # spikes off the flanks: most lean with the flow, the first ones lick back
        ui = P['spike_u'][0] + (P['spike_u'][1] - P['spike_u'][0]) * (i + rnd(seed + 30, i)) / P['spikes']
        sg = 1 if rnd(seed + 31, i) < .5 else -1
        hw = float(table(P['width'], ui)); bx = A * ui; by = float(table(P['mid'], ui)) + sg * hw * .45
        ang = np.radians(P['spike_a'][0] + (P['spike_a'][1] - P['spike_a'][0]) * rnd(seed + 32, i))
        if ui < P['lick_u'] and rnd(seed + 33, i) < .6: ang = np.pi - ang * 1.2
        ln = P['spike_len'] * (.5 + rnd(seed + 34, i)) * (.55 + hw); wd = P['spike_w'] * (.6 + .8 * rnd(seed + 35, i)) * (.4 + hw)
        dx = xw - bx; dy = (yw - by) * sg
        t = (dx * np.cos(ang) + dy * np.sin(ang)) / ln; q = (-dx * np.sin(ang) + dy * np.cos(ang)) + .12 * jag * ln
        tc = np.clip(t, 0, 1)
        sp = sstep(1, .55, np.abs(q) / (wd * (1 - tc) + 1e-4)) * (t > -.1) * (t < 1) * (1 - .55 * tc)
        heat = np.maximum(heat, sp * P['spike_heat'] * (.7 + .5 * rnd(seed + 36, i)) * (1 - P['plate'] * .6 * (1 - plate)))
    for i in range(P['scraps']):                     # scraps thrown ahead: small torn pieces
        cx = A * (P['scrap_u'][0] + (P['scrap_u'][1] - P['scrap_u'][0]) * rnd(seed + 20, i)); cy = (rnd(seed + 21, i) - .5) * 2 * P['scrap_v']
        rad = P['scrap_r'] * (.6 + .8 * rnd(seed + 22, i))
        d = np.hypot((x - cx) / (1.6 + rnd(seed + 23, i)), y - cy - (x - cx) * (rnd(seed + 24, i) - .5)) / (rad * (1 + .6 * jag))
        heat = np.maximum(heat, sstep(1, .7, d) * P['scrap_heat'] * (.6 + .5 * rnd(seed + 25, i)))
    grain = (fbm(x * P['grain_f'], y * P['grain_f'], seed + 9, 2) - .5) * P['grain']
    heat = heat * (1 + grain) * (heat > .02)
    return finish(colour(heat, P['ramp'], P['steps'], P['stepped']), w, h)

TONGUE = dict(ramp='flash', steps=7, stepped=.9, warp=.07, warp_f=1.5, meander=.2, lean=1.2, lump=.26, lump_f=2.2, jag=.12, jag_f=6.,
              width=[(0, 0), (.05, 0), (.06, .30), (.09, .44), (.2, .56), (.36, .54), (.53, .44), (.68, .30), (.80, .16), (.90, .05), (1, 0)],
              mid=[(0, 0), (1, 0)], hot=[(0, .78), (.1, .86), (.4, .80), (.6, .66), (.75, .48), (.9, .28), (1, .14)],
              core=[(0, 0), (.06, .36), (.1, .5), (.3, .46), (.45, .32), (.56, .14), (.62, 0), (1, 0)], core_heat=1.06, core_plate=.15,
              fall=2.2, pow=.9, fibre=.12, fib_x=1.3, fib_y=7., plate=.34, plate_f=2.6, floor=.08,
              erode=[(0, 0), (.6, .0), (.75, .12), (.9, .24), (1, .3)], erode_f=3.2, aa=.02,
              spikes=9, spike_u=(.08, .8), spike_a=(10, 34), lick_u=.14, spike_len=.7, spike_w=.13, spike_heat=.5,
              scraps=0, scrap_u=(.82, .97), scrap_v=.4, scrap_r=.035, scrap_heat=.55, grain=.16, grain_f=14.)
GOUT = dict(ramp='raptor', steps=9, stepped=.7, warp=.22, warp_f=1.1, meander=.5, lean=1.3, lump=.55, lump_f=1.5, jag=.24, jag_f=5.,
            width=[(0, 0), (.07, 0), (.08, .2), (.10, .52), (.16, .78), (.24, .80), (.34, .62), (.5, .52), (.66, .42), (.8, .30), (.92, .15), (1, 0)],
            mid=[(0, 0), (.3, .04), (1, -.06)], hot=[(0, .84), (.15, .9), (.4, .8), (.6, .72), (.8, .6), (1, .42)],
            core=[(0, 0), (.08, .3), (.12, .55), (.2, .6), (.32, .42), (.45, .3), (.6, .2), (.72, 0), (1, 0)], core_heat=1.0, core_plate=.3,
            fall=1.6, pow=.8, fibre=.25, fib_x=.9, fib_y=4.4, plate=.78, plate_f=3.0, floor=.08,
            erode=[(0, 0), (.25, .0), (.4, .26), (.7, .40), (1, .5)], erode_f=2.6, aa=.035,
            spikes=14, spike_u=(.09, .9), spike_a=(15, 60), lick_u=.2, spike_len=.9, spike_w=.26, spike_heat=.62,
            scraps=5, scrap_u=(.6, .97), scrap_v=.6, scrap_r=.06, scrap_heat=.6, grain=.14, grain_f=11.)

# ---------------------------------------------------------------- flames seen along their axis
def polar(n):
    N = n * SS; yy, xx = np.mgrid[0:N, 0:N].astype(F32)
    x = (xx + .5) / N * 2 - 1; y = (yy + .5) / N * 2 - 1
    return x, y, np.hypot(x, y), np.arctan2(y, x)

def petals(n, seed, P):
    """Flame petals round a middle: each a small torn tongue of its own length, width and lean."""
    x, y, r, th = polar(n); heat = np.zeros_like(x)
    wob = (fbm(x * 2.2, y * 2.2, seed + 1) - .5) * P['warp']
    xw = x + wob; yw = y + (fbm(x * 2.2 + 9, y * 2.2, seed + 2) - .5) * P['warp']
    jag = (fbm(xw * P['jag_f'], yw * P['jag_f'], seed + 3, 3) - .5) * 2
    fib_n = fbm(xw * 5, yw * 5, seed + 4, 3) - .5
    plate = 1 - P['plate'] * (1 - np.clip((fbm(xw * P['plate_f'], yw * P['plate_f'], seed + 10, 2) - .5) * 3.2 + .5, 0, 1))
    for k in range(P['n']):
        a = (k + P['turn'] + (rnd(seed + 5, k) - .5) * P['spread']) * 2 * np.pi / P['n']
        ln = P['len'][0] + (P['len'][1] - P['len'][0]) * rnd(seed + 6, k); wd = P['wide'] * (.75 + .5 * rnd(seed + 7, k))
        bend = (rnd(seed + 8, k) - .5) * P['bend']
        t = (xw * np.cos(a) + yw * np.sin(a)); s = (-xw * np.sin(a) + yw * np.cos(a)) - bend * t * t
        tt = (t - P['hole']) / (ln - P['hole'])
        half = wd * table(P['shape'], tt) * (1 + P['jag'] * jag * (.4 + tt))
        rr = np.abs(s) / np.maximum(half, 1e-4)
        h = table(P['hot'], tt) * (1 - np.clip(rr, 0, 1) ** 1.6) ** .8 * plate + P['fibre'] * fib_n
        h = np.maximum(h, P['core_heat'] * sstep(1.1, .7, np.abs(s) / np.maximum(wd * table(P['core'], tt), 1e-4)) * (tt > 0) * (tt < P['core'][-2][0]))
        h = h * sstep(1.03, .97, rr) * (tt > 0) * (tt < 1)
        heat = np.maximum(heat, h)
    heat = np.maximum(heat, P['heart'] * (.4 + .6 * plate) * sstep(P['heart_r'] * (1 + .5 * jag), P['heart_r'] * .5, r))
    grain = (fbm(x * 12, y * 12, seed + 9, 2) - .5) * P['grain']
    heat = heat * (1 + grain) * (heat > .03)
    return finish(colour(heat, P['ramp'], P['steps'], P['stepped']), n, n)

STAR = dict(ramp='flash', steps=8, stepped=.8, n=5, turn=.25, spread=.6, len=(.66, .98), wide=.20, bend=.7, hole=.12, warp=.12, jag=.9, jag_f=6., plate=.5, plate_f=4.,
            shape=[(0, .25), (.15, .8), (.4, 1), (.65, .78), (.85, .42), (1, 0)], hot=[(0, .56), (.2, .86), (.5, .78), (.8, .5), (1, .24)],
            core=[(0, 0), (.14, .24), (.3, .26), (.42, .12), (.48, 0), (1, 0)], core_heat=1.05, fibre=.3, heart=0., heart_r=.1, grain=.16)
BURST = dict(ramp='raptor', steps=9, stepped=.7, plate=.85, plate_f=4., n=7, turn=.1, spread=.9, len=(.55, .96), wide=.30, bend=.7, hole=-.25, warp=.22, jag=.55, jag_f=4.5,
             shape=[(0, 1), (.3, 1), (.55, .8), (.8, .45), (1, 0)], hot=[(0, .9), (.3, .8), (.6, .62), (.85, .42), (1, .25)],
             core=[(0, .8), (.3, .6), (.45, .3), (.55, 0), (1, 0)], core_heat=.9, fibre=.5, heart=.9, heart_r=.3, grain=.14)

def heart(n, seed, ramp, P):
    """A jet or a star seen end-on: a hard, lumpy white core, a tight glow and short uneven rays."""
    x, y, r, th = polar(n)
    lump = (fbm(np.cos(th) * 2.2 + 5, np.sin(th) * 2.2 + 5, seed + 1, 3) - .5) * 2
    rc = r / (P['core'] * (1 + P['core_lump'] * lump))
    heat = table(P['prof'], r / (1 + P['glow_lump'] * lump))
    for k in range(P['rays']):
        a = (k + rnd(seed + 2, k) * P['ray_spread']) * 2 * np.pi / P['rays'] + P['ray_turn']
        ln = P['ray_len'][0] + (P['ray_len'][1] - P['ray_len'][0]) * rnd(seed + 3, k); wd = P['ray_w'] * (.6 + .8 * rnd(seed + 4, k))
        t = x * np.cos(a) + y * np.sin(a); s = -x * np.sin(a) + y * np.cos(a)
        tt = np.clip(t / ln, 0, 1)
        heat = heat + P['ray'] * (.6 + .6 * rnd(seed + 5, k)) * sstep(1, .2, np.abs(s) / (wd * (1 - .8 * tt) + 1e-4)) * (1 - tt) ** 1.3 * (t > 0)
    heat = np.maximum(heat, P['core_heat'] * sstep(1.15, .8, rc))
    grain = (fbm(x * 10, y * 10, seed + 6, 2) - .5) * P['grain']
    heat = heat * (1 + grain * (heat < .9))
    return finish(colour(heat, ramp, P.get('steps', 0), P.get('stepped', 0)), n, n)

EXH = dict(core=.045, core_lump=.22, core_heat=1.05, glow_lump=.18, prof=[(0, .9), (.07, .7), (.12, .52), (.16, .44), (.22, .36), (.28, .30), (.33, .15), (.44, .09), (.62, .035), (.84, 0), (2, 0)], rays=8, ray_spread=.7, ray_turn=.3,
           ray_len=(.45, .95), ray_w=.034, ray=.44, grain=.22, steps=14, stepped=.35)
EXH_ROSE_RAY = .3   # the rose star's rays are weaker than the white one's
CAP = dict(core=.22, core_lump=.3, core_heat=1.05, glow_lump=.2, prof=[(0, 1), (.34, .8), (.5, .5), (.62, .36), (.72, .2), (.85, .07), (.95, 0), (2, 0)], rays=11, ray_spread=.8, ray_turn=.1,
           ray_len=(.5, .95), ray_w=.05, ray=.4, grain=.25, steps=10, stepped=.4)

def needle(w, h):
    """The long spike: a white line with a bright middle, thinning to both ends. Tinted by the corner colour."""
    x, y, u = grid(w, h); t = np.abs(u * 2 - 1)
    heat = sstep(1, .0, np.abs(y) / (.34 * (1 - .75 * t) + 1e-4)) ** 1.5 * (1 - t) ** .8 * (.75 + .25 * vnoise(u * 30, 0 * u, 5))
    return finish(colour(heat * .95, 'white'), w, h)

# ---------------------------------------------------------------- the engine plumes
def plume(w, h, seed, P):
    """A jet from the side: a hard white lance pinched into a chain of shock diamonds, splitting into filaments at its
    end; round it a sheath of bright and dark streaks that run with the flow; a thin rim of barbs that lean back."""
    x, y, u = grid(w, h); A = 2 * w / h
    yw = y + (fbm(x * 1.4, y * 1.4, seed + 1) - .5) * P['warp'] * u
    half = table(P['width'], u)
    xs = x + P['lean'] * np.abs(yw)
    rag = (fbm(xs * P['rag_f'], np.sign(yw) * 2.3 + yw * .5, seed + 2, 3) - .5) * 2
    edge = half * (1 + P['rag'] * rag)
    r = np.abs(yw) / np.maximum(edge, 1e-4)
    n = P['diamonds'] * (u / P['lance_end']) ** P['squeeze']            # the diamonds get shorter towards the end
    pinch = 1 - P['pinch'] * (1 - np.abs(np.cos(np.pi * n))) * sstep(.02, .12, u)
    lance = table(P['lance'], u) * pinch                               # the lance's share of the envelope's half-width
    rr = np.clip(r, 0, 1)
    rs = np.clip((rr - lance) / np.maximum(1 - lance, 1e-4), 0, 1)     # 0 on the lance, 1 on the rim
    sn = sfbm(x * P['streak_x'], yw / np.maximum(half, .05) * P['streak_y'], seed + 3)
    streak = P['streak'] * (sstep(.56, .68, sn) - .8 * sstep(.46, .34, sn))
    heat = table(P['prof'], rs) * table(P['hot'], u) * (1 + streak * sstep(0, .25, rs))
    for i in range(P['fils']):                                         # the lance's end splits into filaments
        fy = (i - (P['fils'] - 1) / 2) * P['fil_gap'] + .03 * np.sin(x * 2.1 + i * 2.)
        t = np.clip((u - P['lance_end'] * .8) / (P['fil_len'] * (.7 + .5 * rnd(seed + 6, i))), 0, 1)
        heat = np.maximum(heat, P['fil_heat'] * sstep(1, .3, np.abs(yw - fy * (1 + 2 * t)) / (P['fil_w'] * (1 - .7 * t))) * (1 - t) * (u > P['lance_end'] * .8))
    heat = np.maximum(heat, P['lance_heat'] * sstep(1.12, .9, rr / np.maximum(lance, 1e-4)) * (lance > 0))
    heat = heat * sstep(1 + P['aa'], 1 - P['aa'], r)
    grain = (fbm(x * 12, y * 12, seed + 4, 2) - .5) * P['grain']
    heat = heat * (1 + grain * (heat < .95)) * (heat > .02)
    return finish(colour(heat, P['ramp'], P['steps'], P['stepped']), w, h)

POD = dict(ramp='pod', steps=10, stepped=.4, warp=.10, lean=1.1, rag=.14, rag_f=2.6, streak_x=.6, streak_y=3.6, streak=.2,
           width=[(0, 0), (.02, .25), (.05, .42), (.1, .58), (.18, .74), (.28, .84), (.4, .88), (.55, .84), (.7, .70), (.82, .50), (.92, .28), (.98, .1), (1, 0)],
           hot=[(0, 1), (.5, 1), (.8, .9), (1, .75)], prof=[(0, .8), (.18, .68), (.34, .52), (.48, .34), (.65, .22), (.85, .15), (1, .10)],
           lance=[(0, 0), (.03, .08), (.07, .2), (.14, .24), (.3, .22), (.5, .17), (.66, .11), (.78, 0), (1, 0)], lance_end=.78, lance_heat=1.06,
           diamonds=4, squeeze=.8, pinch=.3, fils=3, fil_gap=.07, fil_len=.2, fil_w=.035, fil_heat=.7, aa=.10, grain=.06)
MID = dict(POD, ramp='mid',
           width=[(0, 0), (.015, .3), (.04, .52), (.08, .7), (.14, .82), (.24, .88), (.38, .88), (.55, .8), (.7, .64), (.84, .42), (.94, .2), (1, 0)],
           lance=[(0, 0), (.03, .1), (.07, .26), (.14, .32), (.35, .28), (.55, .2), (.7, .12), (.8, 0), (1, 0)], lance_end=.8, diamonds=3)

def knots(w, h, period=16):
    """Travelling knots: bright lozenges with a crossed wake, one every `period` texels; the strip tiles along u."""
    x, y, u = grid(w, h); px = u * w
    ph = (px % period) / period
    d = np.abs(ph - .5) * 2
    loz = sstep(1, .15, d * 1.5 + np.abs(y) / .55)
    cross = sstep(.2, 0, np.abs(np.abs(y) - (1 - d) * .8)) * (1 - d) * .35
    heat = (.72 * loz + cross) * sstep(1, .6, np.abs(y))
    a = finish(colour(heat, 'mid'), w, h)
    a[:, 0] = a[:, 1]; a[:, -1] = a[:, -2]          # it tiles along u: only its long sides are black
    return a

# ---------------------------------------------------------------- the atlas
CELLS = {
    'tongue0': (0, 0, 64, 32), 'tongue1': (0, 32, 64, 32), 'tongue2': (0, 64, 64, 32), 'tongue3': (0, 96, 64, 32),
    'star0': (64, 0, 48, 48), 'star1': (64, 48, 48, 48), 'exh_rose': (64, 96, 48, 48), 'needle': (0, 128, 64, 16),
    'pod0': (0, 144, 64, 32), 'pod1': (64, 144, 64, 32), 'mid0': (0, 176, 64, 32), 'mid1': (64, 176, 64, 32),
    'cap_pod': (0, 208, 32, 32), 'cap_mid': (32, 208, 32, 32), 'knots': (64, 208, 64, 16),
    'gout0': (128, 0, 128, 64), 'gout1': (128, 64, 128, 64), 'gout2': (128, 128, 128, 64),
    'burst': (128, 192, 64, 64), 'exh_white': (192, 192, 48, 48),
}

def pictures():
    p = {}
    for k in range(4): p[f'tongue{k}'] = flame(64, 32, 2972 + 13 * k, TONGUE)
    for k in range(2): p[f'star{k}'] = petals(48, 2973 + 7 * k, STAR)
    for k in range(2): p[f'pod{k}'] = plume(64, 32, 4985 + 5 * k, POD)
    for k in range(2): p[f'mid{k}'] = plume(64, 32, 4989 + 5 * k, MID)
    p['knots'] = knots(64, 16)
    p['cap_pod'] = heart(32, 85, 'pod', CAP); p['cap_mid'] = heart(32, 89, 'mid', CAP)
    p['exh_rose'] = heart(48, 4905, 'rose', dict(EXH, ray=EXH_ROSE_RAY)); p['exh_white'] = heart(48, 4905, 'white', EXH)
    p['needle'] = needle(64, 16)
    for k in range(3): p[f'gout{k}'] = flame(128, 64, 4957 + 11 * k, GOUT)
    p['burst'] = petals(64, 4942, BURST)
    return p

def atlas(p=None):
    p = p or pictures(); a = np.zeros((256, 256, 3), np.uint8)
    for name, (x, y, w, h) in CELLS.items():
        assert x % 16 == 0 and y % 16 == 0 and w % 16 == 0 and h % 16 == 0 and p[name].shape == (h, w, 3), name
        assert not a[y:y + h, x:x + w].any(), name
        a[y:y + h, x:x + w] = p[name]
    return a

def levels(a):
    """Nine levels, 2 x 2 box reductions of the exact picture: upload these, never let the driver make them."""
    out = [a]; f = a.astype(np.float64)
    while f.shape[0] > 1:
        f = f.reshape(f.shape[0] // 2, 2, f.shape[1] // 2, 2, 3).mean((1, 3)); out.append(np.round(f).astype(np.uint8))
    return out

def load(name, a=None):
    if a is None: a = np.frombuffer((HERE / 'baked/jets-256.rgb').read_bytes(), np.uint8).reshape(256, 256, 3)
    x, y, w, h = CELLS[name]; return a[y:y + h, x:x + w]

if __name__ == '__main__':
    from PIL import Image
    a = atlas(); (HERE / 'baked').mkdir(exist_ok=True)
    (HERE / 'baked/jets-256.rgb').write_bytes(a.tobytes())
    (HERE / 'baked/jets-256.mips').write_bytes(b''.join(l.tobytes() for l in levels(a)))
    with open(HERE / 'baked/SHA256SUMS', 'w') as f:
        for n in ('jets-256.rgb', 'jets-256.mips'): f.write(hashlib.sha256((HERE / 'baked' / n).read_bytes()).hexdigest() + '  ' + n + '\n')
    Image.fromarray(a).resize((1024, 1024), Image.NEAREST).save(HERE / 'atlas.png', optimize=True)
    print(open(HERE / 'baked/SHA256SUMS').read())
