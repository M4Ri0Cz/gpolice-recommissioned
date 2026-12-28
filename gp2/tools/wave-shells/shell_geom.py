#!/usr/bin/env python3
"""Geometry, texture coordinates and corner rules of the spherical wave drawn with the streak sheet
(shell_sheet.py). Numpy only, no game data: the sizes are measurements of the original shapes, the colours the
engine's own fade colours. Copy every value unchanged.

A shell is eight strips, one for each bundle of the sheet (which goes twice round), on the original's sphere of
radius 2,805 with the pole on +Z. A strip is strip_half degrees of longitude to either side of its sector's
middle and runs from latitude -84 to +84; between strips nothing is drawn (the sheet is black there). The
Mortar's dome is the upper half, with a row at FOOT degrees over which it rises out of its own ground.
Texture coordinates: u = (M + x strip_half cos B) / 180 for a corner at latitude B on the strip's trailing
(x = -1), middle (0) or leading (+1) line, M the sector's middle; v = (B + 90) / 180. The sphere's do not
change over the life: the sheet rides on the strip. The dome's v has four keyframes (verdict 1, GEOM 'draw').

This is verdict 1's file (notes/SHELLS-verdict-1.md) and replaces ../shells2/shell_geom.py: no stretch of a strip goes
dark, the trailing side thins less, the dome's strands draw back, LEVEL and RISE are new, RISE is one for each kind,
the eye fade is off. shell() also returns 'uv' as (FRAMES, N, 2) and 'rise'; sample() returns position, fade x rise, uv.
Four keyframes (progress 0, 1/3, 2/3, 1 of the engine's life) hold positions and a fade for each corner: the
strips' ends hang back against the turn (the sweep), the trailing half stretches a little and goes dark first
(thinning), and stretches of a strip go dark early (breaking apart). Growth, turn, colour and fade are the
engine's. Made for a turn that carries +X towards +Y; +u on the sheet is the leading side.

    python3 -B shell_geom.py      prints the counts of the three versions of both kinds
"""
import numpy as np

RADIUS = 2805.0
FRAMES = 4
# The version of all three shells is chosen once, when the effect starts, by the radius the OUTER shell will have on
# the screen at the end of its life, as a share of the screen's height: near from NEAR_FROM (302 pixels at 1080p),
# far below FAR_BELOW (59 pixels); and near whenever the eye is within 1.5 end radii of the centre. It may be raised
# during the life (the eye comes nearer), never lowered.
NEAR_FROM, FAR_BELOW = 0.28, 0.055
FOOT = 9.0                    # degrees; sin(9 degrees) = .156 of the radius: the span of the surface fade
SURFACE_SPAN = 0.156
EYE_NEAR, EYE_FAR = 0.0, 0.0     # verdict 1: no eye fade (0 0 = off; was .20, .50). Only outward faces are drawn, so nothing is left to protect the eye from
COLOURS = ((70, 70, 70), (110, 80, 15), (200, 120, 50))     # the engine's: outer, middle, inner shell
LEVEL = {'harbinger': 1.27, 'mortar': 1.25}                # times the engine's fade (verdict 1: the Harbinger's was 1.22)
# Times that, by keyframe: makes up the light the thinning takes. Verdict 1: one for each kind (was 1.04, 1.1, 1.4, 1.9 for both).
RISE = {'sphere': (1.04, 1.1, 1.5, 1.5), 'dome': (1.04, 1.1, 1.4, 1.5)}
# Texture coordinates of shell k: u + UV_SHIFT[k], and v mirrored (1 - v) where UV_FLIP[k]: three different pictures from one sheet.
UV_SHIFT = (0.0, 0.25, 0.5)
UV_FLIP = (False, True, False)

GEOM = dict(
    seed=3653,
    sectors=8,
    strip_half=17.0,          # degrees of longitude; the other 11 of each 45 are not drawn
    top=84.0,                 # the strips end here; the sheet is black beyond
    # Latitudes of the rows above the equator, by detail (near, middle, far). The sphere is mirrored below; the dome
    # has the row at FOOT degrees, over which it rises out of its own ground.
    rows=dict(sphere=((7.0, 14.0, 21.0, 28.0, 35.0, 42.0, 49.0, 56.0, 63.0, 70.0, 77.0, 84.0), (14.0, 28.0, 42.0, 56.0, 70.0, 84.0), (21.0, 42.0, 63.0, 84.0)),
              dome=((9.0, 16.5, 24.0, 31.5, 39.0, 46.5, 54.0, 61.5, 69.0, 76.5, 84.0), (9.0, 21.5, 34.0, 46.5, 59.0, 71.5, 84.0), (9.0, 34.0, 59.0, 84.0))),
    # Up to this latitude a strip is two quads across (so that the widest part of the shell is round), above it one; by detail.
    wide_to=dict(sphere=(42.0, 14.0, -1.0), dome=(39.0, 9.0, -1.0)),
    bow=(2.0, 6.0, 10.5, 15.0),          # degrees of longitude the ends hang back behind the middle at latitude 80, by keyframe
    stretch=(1.0, 1.04, 1.08, 1.12),     # the trailing half's width, by keyframe
    trail=(0.90, 0.80, 0.60, 0.40),      # fade of the trailing edge's corners, by keyframe (the leading edge is 1); verdict 1: was .90, .80, .55, .30
    broken=(0.0, 0.0, 0.0, 0.0),         # verdict 1: no row of a strip goes dark any more (was 0, 0, .22, .40: it read as bundles switched off)
    # Verdict 1, the strands draw back: over the life the sheet is drawn in towards the equator along each strip, so each
    # strand's own pointed end leaves the pole at its own time and the bundle closes to a point. A corner at latitude B
    # shows the sheet's latitude B x (1 + (draw - 1) x the strip's own share); u does not change.
    draw=dict(sphere=(1.0, 1.0, 1.0, 1.0), dome=(1.0, 1.0, 1.07, 1.17)),      # by keyframe
    draw_vary=0.5,                       # each strip's share is 1 +- this, fixed by draw_seed
    draw_seed=3654,
)


def _smooth(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


def shell(kind, detail=0, spec=GEOM):
    """kind 'sphere' (Harbinger) or 'dome' (Mortar). Returns dict: pos (FRAMES, N, 3), uv (N, 2), fade (FRAMES, N),
    tris (T, 3) int, strip (N,) the strip of each corner."""
    up = list(spec['rows'][kind][detail])
    lats = np.array(([0.0] + up) if kind == 'dome' else ([-a for a in reversed(up)] + [0.0] + up))
    limit = spec['wide_to'][kind][detail]
    rng = np.random.default_rng(spec['seed'])
    # Which stretches go dark, and when: decided on a fixed ladder of 12-degree steps so that every detail and both kinds agree.
    order = rng.random((spec['sectors'], 15))
    order[:, 6:9] = 0.6 + 0.4 * order[:, 6:9]            # the middle of a strip lasts longest
    share = 1 + spec['draw_vary'] * np.random.default_rng(spec['draw_seed']).uniform(-1, 1, spec['sectors'])
    pos, uv, fade, tris, strip = [[] for _ in range(FRAMES)], [[] for _ in range(FRAMES)], [[] for _ in range(FRAMES)], [], []
    base = 0
    half = spec['strip_half']
    for s in range(spec['sectors']):
        mid = 360.0 / spec['sectors'] * (s + 0.5)
        index = {}
        for r, lat in enumerate(lats):
            n = 2 if abs(lat) <= limit + 1e-6 else 1
            for c in range(n + 1):
                x = -1 + 2 * c / n                      # -1 trailing edge .. +1 leading edge
                index[r, c, n] = base + len(index)
                strip.append(s)
                la = np.radians(lat)
                # the ladder's mean over the stretch this row stands for (half a row to either side)
                reach = 0.5 * min(abs(lats[min(r + 1, len(lats) - 1)] - lat) or 99, abs(lat - lats[max(r - 1, 0)]) or 99)
                rank = np.mean(np.interp((lat + reach * np.linspace(-1, 1, 9) + 90) / 12.0, np.arange(15) + 0.5, order[s]))
                for f in range(FRAMES):
                    lon = mid + x * half * (spec['stretch'][f] if x < 0 else 1.0) - spec['bow'][f] * (lat / 80.0) ** 2
                    lo = np.radians(lon)
                    pos[f].append((RADIUS * np.cos(la) * np.cos(lo), RADIUS * np.cos(la) * np.sin(lo), RADIUS * np.sin(la)))
                    sheet_lat = lat * (1 + (spec['draw'][kind][f] - 1) * share[s])
                    # u: arc from the sector's middle meridian, the same in every keyframe; v: the sheet's latitude, -0.13 to 1.13 (clamped when sampled)
                    uv[f].append(((mid + x * half * np.cos(la)) / 180.0, (sheet_lat + 90.0) / 180.0))
                    across = spec['trail'][f] + (1 - spec['trail'][f]) * (x + 1) / 2
                    gone = 1 - _smooth((spec['broken'][f] - rank) / 0.12 + 0.5) if spec['broken'][f] > 0 else 1.0
                    fade[f].append(across * gone)
        for r in range(len(lats) - 1):
            na = 2 if abs(lats[r]) <= limit + 1e-6 else 1
            nb = 2 if abs(lats[r + 1]) <= limit + 1e-6 else 1
            if na == nb:
                for c in range(na):
                    a, b, c2, d = index[r, c, na], index[r, c + 1, na], index[r + 1, c + 1, nb], index[r + 1, c, nb]
                    tris += [(a, b, c2), (a, c2, d)]
            else:       # two quads below meet one above (or the other way): three triangles
                wide, narrow, rw, rn = (na, nb, r, r + 1) if na > nb else (nb, na, r + 1, r)
                l, m, h = index[rw, 0, wide], index[rw, 1, wide], index[rw, 2, wide]
                p, q = index[rn, 0, narrow], index[rn, 1, narrow]
                tris += [(l, m, p), (m, q, p), (m, h, q)]
        base += len(index)
    return dict(pos=np.array(pos), uv=np.array(uv), fade=np.array(fade), tris=np.array(tris), strip=np.array(strip), lats=lats, rise=RISE[kind])


def sample(g, progress):
    x = min(max(progress, 0), 1) * (FRAMES - 1)
    a = min(int(x), FRAMES - 2)
    f = x - a
    rise = g['rise']
    return (g['pos'][a] * (1 - f) + g['pos'][a + 1] * f, (g['fade'][a] * (1 - f) + g['fade'][a + 1] * f) * (rise[a] * (1 - f) + rise[a + 1] * f),
            g['uv'][a] * (1 - f) + g['uv'][a + 1] * f)


def eye_keep(world, eye, radius):
    return _smooth((np.linalg.norm(world - eye, axis=1) / radius - EYE_NEAR) / (EYE_FAR - EYE_NEAR))


if __name__ == '__main__':
    for kind in ('sphere', 'dome'):
        for detail in range(3):
            g = shell(kind, detail)
            print(kind, 'detail', detail, 'triangles', len(g['tris']), 'corners', g['pos'].shape[1], 'rows', len(g['lats']),
                  'keyframe bytes', g['pos'].shape[1] * FRAMES * 7 + g['pos'].shape[1] * 4)
