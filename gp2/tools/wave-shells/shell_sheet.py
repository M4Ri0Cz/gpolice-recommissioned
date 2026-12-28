#!/usr/bin/env python3
"""The streak sheet of the spherical wave (Harbinger SHP 3506, Mortar SHP 3653): our own drawing, by formula.

One grey picture, white on black, SHEET_W x SHEET_H texels (1,024 x 128; 171 KB with its mips as one channel).
Across (u) it is 180 degrees of arc along the equator and wraps without a seam, so it goes twice round a shell;
down (v) it is the latitude from -90 (v = 0) to +90 (v = 1) and is clamped. A point of the shell at longitude L
and latitude B, in the sector whose middle is M, is at u = (M + (L - M) cos B) / 180: its distance from the
sector's middle meridian measured along the sphere. One straight mapping then serves a whole strip of the
shell, and no strand bends where two triangles meet; on the sheet a bundle is lens-shaped, closing in on the
poles as meridians do.

It holds four bundles of streaks, one to each 45 degrees as the original has (the original: eight 32 x 16
pictures, one to a sector, about 20 of the 32 texels lit). A bundle is one bright core strand, five main
strands and ten or so hairs, each a smooth line from end to end with its own width, wander and brightness,
pointed torn ends, and here and there a fork or a break; fine dark fibre lines along the meridians split the
strands into threads. The leading side of a strand (towards +u, the way the shell turns) is crisp, the
trailing side soft; strands on the leading side of a bundle are hotter. Between the bundles the sheet is
exactly 0, and so are its first and last columns and rows.

Deterministic, numpy only, no game data.   python3 -B shell_sheet.py [out.png]   writes the sheet and prints
its figures. Copy sheet(), mips() and SHEET unchanged. sheet(height=64) is the same drawing at half the rows
(for a path that can only take four channels: 341 KB with mips)."""
import numpy as np

SHEET_W, SHEET_H = 1024, 128
SPAN = 180.0                # degrees of arc along the equator across the sheet
SECTOR = 45.0               # one bundle to each

SHEET = dict(
    seed=3506,
    lit=13.0,               # half-width of the zone a bundle's strands stand in, degrees; outside it only the satellite hair
    core=dict(n=1, w=(2.5, 3.1), heat=(1.0, 1.0)),      # half-width in degrees, heat
    main=dict(n=5, w=(1.7, 2.7), heat=(0.70, 0.98)),
    hair=dict(n=10, w=(0.40, 0.80), heat=(0.40, 0.75)),
    main_in=0.80,           # main strands keep to this share of the lit zone: the bundle's sides are hairs
    lead_sharp=0.25,        # the leading side of a strand is this share of its half-width; the trailing side 1.75
    lead_gain=0.18,         # strands on the leading side of a bundle are this much hotter, on the trailing side cooler
    slant=1.6,              # degrees of longitude a strand leans from pole to pole, either way
    wander=0.9,             # degrees it wanders
    top=(62.0, 84.0),       # latitude at which a strand ends (each end its own)
    short=0.30,             # share of hairs that are short pieces
    tip=(10.0, 22.0),       # degrees of latitude over which an end narrows to its point
    tone=0.78,              # the finished sheet is raised to this power: fuller strands, black stays black
    fibre=0.66,             # how dark the fibre lines are (1 = black)
    fibre_pitch=5.5,        # fibre bands across the lit zone, coarsest of four octaves
    fork=0.5,               # share of main strands that fork towards one end
    fork_open=(1.6, 3.0),   # degrees a fork opens
    breaks=0.45,            # share of strands with a break
    break_len=(4.0, 9.0),   # degrees of latitude a break is dark
    floor=0.08,             # faint light between the strands inside a bundle, as a share of the core (the original's weave); 0 at the bundle's edges
    satellite=(13.6, 14.4), # distance of the one loose hair from the bundle's middle
    edge=16.5,              # beyond this distance from a sector's exact middle the sheet is black (the shell's strips are 17 wide)
)


def _smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def _noise(rng, terms, base):
    freq = base * rng.uniform(0.7, 1.4, terms) * (1 + np.arange(terms))
    phase = rng.uniform(0, 2 * np.pi, terms)
    amp = 0.6 ** np.arange(terms)
    return lambda s: (amp * np.sin(np.multiply.outer(s, freq) * 2 * np.pi + phase)).sum(-1) / amp.sum()


def _strand(lon, lat, mid, off, w, heat, lo, hi, rng, spec, fork=None, gap=None):
    """Light of one strand on the grid (lon, lat in degrees). mid: the bundle's middle; off: the strand's distance from it at the equator."""
    s = lat / 90.0
    line = off + rng.uniform(-1, 1) * spec['slant'] * s + spec['wander'] * _noise(rng, 2, 0.8)(s)
    if fork is not None:        # (latitude where it leaves its parent, how far it opens, which way)
        at, opened, side = fork
        line = line + side * opened * _smooth((lat - at) / 40.0 * np.sign(hi - at))
    squeeze = np.cos(np.radians(lat))                   # meridians: the strands of a bundle close in on the poles
    line = mid + line * squeeze
    w = w * (0.45 + 0.55 * squeeze)
    tip_lo, tip_hi = rng.uniform(*spec['tip'], 2)
    body = _smooth((lat - lo) / tip_lo) * _smooth((hi - lat) / tip_hi)          # 0 at the ends
    width = w * (0.35 + 0.65 * body) * (1 + 0.12 * _noise(rng, 2, 0.6)(s))
    glow = heat * body ** 0.6 * (0.80 + 0.20 * _noise(rng, 2, 0.9)(s))
    if gap is not None:         # a break: the strand narrows to two points and is dark between
        at, length = gap
        open_ = _smooth((np.abs(lat - at) - length / 2) / 9.0)
        width, glow = width * (0.3 + 0.7 * open_), glow * open_
    d = (lon - line + SPAN / 2) % SPAN - SPAN / 2
    half = np.where(d > 0, spec['lead_sharp'], 2.0 - spec['lead_sharp']) * np.maximum(width, 1e-3)
    x = np.clip(np.abs(d) / half, 0, 1)
    return glow * np.where(d > 0, 1 - x ** 6, (1 - x * x) ** 1.5) * (lat >= lo) * (lat <= hi)


def sheet(spec=SHEET, width=SHEET_W, height=SHEET_H):
    """The sheet as uint8 (height, width). Row 0 is latitude -90."""
    rng = np.random.default_rng(spec['seed'])
    over = 2                                             # drawn at twice the size and averaged: no stairs on leaning strands
    lon = (np.arange(width * over) + 0.5) * SPAN / (width * over)
    lat = (np.arange(height * over) + 0.5) * 180.0 / (height * over) - 90.0
    lon, lat = np.meshgrid(lon, lat)
    dark = np.ones_like(lon)                             # 1 - light, strands joined as on a screen: no white-out where they cross
    floor = np.zeros_like(lon)
    for b in range(int(SPAN / SECTOR)):
        mid = SECTOR * (b + 0.5) + rng.uniform(-1.5, 1.5)
        lit = spec['lit']
        strands = []
        core_at = rng.uniform(0.15, 0.55) * lit          # the core stands on the leading half
        for kind, n in (('core', 1), ('main', spec['main']['n']), ('hair', spec['hair']['n'] + int(rng.integers(0, 3)))):
            k = spec[kind]
            slots = (np.arange(n) + rng.uniform(0.2, 0.8, n)) / n * 2 - 1      # spread over the lit zone
            for j in range(n):
                off = core_at if kind == 'core' else slots[j] * (lit - 1.0) * (spec['main_in'] if kind == 'main' else 1.0)
                if kind == 'main' and abs(off - core_at) < 3.0:
                    off += 4.2 * (1 if off < core_at else -1) * -1
                    off = float(np.clip(off, -lit + 1.5, lit - 1.5))
                heat = rng.uniform(*k['heat']) * (1 + spec['lead_gain'] * off / lit)
                lo, hi = -rng.uniform(*spec['top']), rng.uniform(*spec['top'])
                if kind == 'hair' and rng.random() < spec['short']:
                    a = rng.uniform(-70, 30)
                    lo, hi = a, min(a + rng.uniform(35, 70), 82.0)
                gap = (rng.uniform(lo + 25, hi - 25), rng.uniform(*spec['break_len'])) if rng.random() < spec['breaks'] and hi - lo > 70 else None
                w = rng.uniform(*k['w'])
                strands.append((off, w, heat, lo, hi, None, gap))
                if kind == 'main' and rng.random() < spec['fork']:
                    end = 1 if rng.random() < 0.5 else -1
                    at = end * rng.uniform(5, 35)
                    strands.append((off, w * 0.55, heat * 0.7, at if end > 0 else lo + rng.uniform(4, 14), hi - rng.uniform(4, 14) if end > 0 else at,
                                    (at, rng.uniform(*spec['fork_open']), 1 if rng.random() < 0.5 else -1), None))
        sat = rng.uniform(*spec['satellite']) * (1 if rng.random() < 0.5 else -1)
        a = rng.uniform(-60, 0)
        strands.append((sat, 0.36, 0.30, a, a + rng.uniform(45, 80), None, None))
        for off, w, heat, lo, hi, fork, gap in strands:
            dark *= 1 - np.clip(_strand(lon, lat, mid, off, w, heat, lo, hi, rng, spec, fork, gap), 0, 1)
        d = (lon - mid + SPAN / 2) % SPAN - SPAN / 2
        d = d / np.maximum(np.cos(np.radians(lat)), 0.05)
        near = np.abs(d) < SECTOR / 2
        # Fibres: fine dark lines along the meridians that split every strand of the bundle into threads.
        grain = _noise(rng, 4, spec['fibre_pitch'])(d / lit + 0.03 * _noise(rng, 2, 0.7)(lat / 90.0))
        fibre = 1 - spec['fibre'] * (1 - _smooth((grain + 0.22) / 0.24))
        dark = np.where(near, 1 - (1 - dark) * fibre, dark)
        across = np.clip(1 - (d / (lit * 0.82)) ** 2, 0, 1) ** 2
        weave = 0.5 + 0.5 * _noise(rng, 3, 2.6)(d / lit + 0.15 * _noise(rng, 2, 0.7)(lat / 90.0))   # fine bands along the strands
        floor += spec['floor'] * across * weave * _smooth((78 - np.abs(lat)) / 22.0) * (0.75 + 0.25 * _noise(rng, 2, 0.9)(lat / 90.0))
    light = 1 - dark * (1 - np.clip(floor, 0, 1))
    # Nothing reaches the edge of a strip of the shell (EDGE degrees of arc from the sector's exact middle at the equator, closing in on the poles).
    d = np.abs(lon % SECTOR - SECTOR / 2) / np.maximum(np.cos(np.radians(lat)), 1e-3)
    light *= _smooth((spec['edge'] - d) / 1.5)
    light = light.reshape(height, over, width, over).mean((1, 3))
    light = (light / light.max()) ** spec['tone']
    return np.clip(np.round(light * 255), 0, 255).astype(np.uint8)


def mips(top):
    """The mip chain as the game's loader makes it (2 x 2 mean, each side halved down to 1): list of float arrays."""
    out = [top.astype(float)]
    while out[-1].shape[0] > 1 or out[-1].shape[1] > 1:
        a = out[-1]
        if a.shape[0] > 1:
            a = (a[0::2] + a[1::2]) / 2
        if a.shape[1] > 1:
            a = (a[:, 0::2] + a[:, 1::2]) / 2
        out.append(a)
    return out


if __name__ == '__main__':
    import sys
    s = sheet()
    chain = mips(s)
    texels = sum(m.size for m in chain)
    print('sheet', s.shape[::-1], 'mean', round(s.mean() / 255, 4), 'share exactly 0:', round(float((s == 0).mean()), 3), 'share under 4:',
          round(float((s < 4).mean()), 3), 'max', s.max())
    print('memory with mips: one channel', round(texels / 1024, 1), 'KB; RGBA', round(texels * 4 / 1024, 1), 'KB; levels', len(chain))
    row = s[SHEET_H // 2]
    print('equator: lit share', round(float((row > 8).mean()), 3), 'mean', round(row.mean() / 255, 3))
    if len(sys.argv) > 1:
        from PIL import Image
        Image.fromarray(s).save(sys.argv[1])
