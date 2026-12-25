#!/usr/bin/env python3
"""Draw the figures of docs/MARKS-DESIGN.md (bullet holes and burn marks).

Design proposal, 16 December 2026; implemented the same day. Nothing here is
game code. The pattern functions below are the reference form of the rules in
shared/mark_patterns.hpp (at the top of the checkout), and --golden writes the reference masks
both games' mark checks compare theirs with, texel for texel (shared/marks-golden.txt).
Missile scorches were added on 17 December 2026.

Every surface, colour and glow drawn here is synthetic. No disc data is read
and no disc-derived pixel is written, so the figures may live in docs/images.

    python3 -B tools/marks-design-figures.py            # writes docs/images/marks-*.png
    python3 -B tools/marks-design-figures.py --out DIR  # somewhere else
    python3 -B tools/marks-design-figures.py --golden FILE   # reference masks only
"""
import argparse
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]

# ---------------------------------------------------------------- the rules
# The reference form of shared/mark_patterns.hpp: the same rules in
# the same order, evaluated in float64, so woj-surface-marks-check can compare
# the game's masks with these texel for texel (--golden).
#
# Soot levels, as the factor the surface is multiplied by. Stored in the mask
# as factor / 2 so that modulate-2x blending (dst * src * 2) can also
# brighten: 128 is neutral.
L1, L2, L3, L4, HOLE = 0.82, 0.62, 0.42, 0.24, 0.10
CHIP, GLAZE = 1.30, 1.10
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 + 1 / 32.0
MASK_MAX = 64          # mask texels across, at most (the figures; the game fits its atlas cells)


def f32(v):
    """A float constant of weapon_cooling.hpp, as the game holds it."""
    return float(np.float32(v))


# Sizes in world units, from the remastered effects (weapon_cooling.hpp, docs/WEAPON-EFFECTS.md).
ROUND = 220.0                                  # a cannon round's width (SHP 5080)
HOT_SPOT = f32(0.15) * f32(3600) * f32(128 / 256)   # spawn_impact(): 0.15 x 3600 x the spike's first size = 270
LASER_SIZE = f32(2600) * f32(400 / 256)        # spawn_laser_hit(): LASER_HIT_SIZE x the cone's first size = 4062.5
LASER_SCAR, LASER_SCAR_GROW, LASER_SCAR_HEAT, LASER_SCAR_STEP = f32(0.55), f32(0.6), f32(0.8), f32(0.07)
BMB500, BMB1000 = 7400.0, 14700.0
# cooling::BOMBS: reach, fires, patches, scorch_ms, fire_ms, spread
BOMBS = [dict(reach=7400.0, fires=3, patches=3, scorch_ms=3000.0, fire_ms=2400.0, spread=6.6),
         dict(reach=14700.0, fires=5, patches=5, scorch_ms=3600.0, fire_ms=2700.0, spread=12.2)]

LIFE = {"bullet": 45_000, "laser": 60_000, "scorch": 120_000, "missile": 120_000}   # ms kept, then dissolved
GLOW = {"bullet": 900, "laser": 3400, "scorch": 3000, "missile": 1900}             # the cooling light's own life (ms)
# A missile's explosion (spawn_explosion) and its scorch (weapon_cooling.hpp,
# 17 December 2026): the scorch reaches MISSILE_SCORCH of the explosion's size.
MISSILE_SCORCH = f32(0.75)
DISSOLVE_MS = 3000


def hashf(seed, i, j, salt=0):
    """A stable value in [0, 1) per texel: the same seed gives the same mark."""
    with np.errstate(over="ignore"):
        h = (np.uint64(seed) * np.uint64(0x9E3779B1) + np.asarray(i, np.uint64) * np.uint64(0x85EBCA77)
             + np.asarray(j, np.uint64) * np.uint64(0xC2B2AE3D) + np.uint64(salt) * np.uint64(0x27D4EB2F))
        h ^= h >> np.uint64(15)
        h *= np.uint64(0x2C1B3C6D)
        h ^= h >> np.uint64(12)
    return (h & np.uint64(0xFFFFFF)).astype(np.float64) / float(0x1000000)


def cool_hash(x):
    """weapon_cooling.hpp hash(): the remastered effects' 32-bit hash."""
    x &= 0xFFFFFFFF
    x ^= x >> 16
    x = (x * 0x7FEB352D) & 0xFFFFFFFF
    x ^= x >> 15
    x = (x * 0x846CA68B) & 0xFFFFFFFF
    x ^= x >> 16
    return x


def cool_unit(x):
    return np.float32(cool_hash(x) >> 8) / np.float32(16777216)


def scorch_layout(spec, seed):
    """cooling::scorch_patch and scorch_fire, in float32 as the game computes them:
    the patches' char (0.75 of their glow) and the middle fires' (1.2 of the flame)."""
    b = BOMBS[spec]
    reach, tau = np.float32(b["reach"]), np.float32(6.2831853)
    patches, fires = [], []
    for k in range(b["patches"]):
        r = seed + 1200 + k * 61
        out = reach * (np.float32(0.3) + np.float32(0.45) * cool_unit(r))
        turn = tau * (np.float32(k) + np.float32(0.7) * cool_unit(r + 1)) / np.float32(b["patches"])
        size = reach * (np.float32(0.1) + np.float32(0.08) * cool_unit(r + 2))
        patches.append((float(out) * math.cos(float(turn)), float(out) * math.sin(float(turn)), 0.75 * float(size)))
    for k in range(b["fires"]):
        r = seed + 1600 + k * 59
        out = reach * (np.float32(0.06) + np.float32(0.26) * cool_unit(r))
        turn = tau * cool_unit(r + 1)
        size = reach * (np.float32(0.035) + np.float32(0.03) * cool_unit(r + 4))
        fires.append((float(out) * math.cos(float(turn)), float(out) * math.sin(float(turn)), 1.2 * float(size)))
    return patches, fires


def ground_fires(seed, reach, count):
    """Illustrative fires left by a blast's fireballs running outward (blast_fire()
    places them where the fireballs run; the figures need some)."""
    out = []
    for q in range(count):
        o = reach * (0.2 + 0.6 * float(hashf(seed, q, 0, 14)))
        a = 2 * math.pi * float(hashf(seed, q, 0, 15))
        size = reach * (0.026 + 0.054 * float(hashf(seed, q, 0, 16)) * float(hashf(seed, q, 0, 17)))
        out.append((o * math.cos(a), o * math.sin(a), 1.2 * size))
    return out


def wobble(seed, theta, amount):
    """Smooth angular unevenness of an outline: 1 +- amount."""
    ph = [2 * math.pi * float(hashf(seed, k, 0, 11)) for k in range(5)]
    return 1 + amount * (0.45 * np.sin(2 * theta + ph[0]) + 0.25 * np.sin(3 * theta + ph[1]) + 0.15 * np.sin(5 * theta + ph[2])
                         + 0.1 * np.sin(7 * theta + ph[3]) + 0.05 * np.sin(11 * theta + ph[4]))


def dither(level_hi, level_lo, f, i, j):
    """Between two soot levels: the darker where f beats the 4x4 ordered threshold."""
    return np.where(f > BAYER[j % 4, i % 4], level_lo, level_hi)


def mask_grid(radius, texel):
    """Mask texel size k*texel (k a whole number) so the mark fits MASK_MAX texels."""
    k = max(1, math.ceil(2 * radius / (MASK_MAX * texel)))
    n = int(math.ceil(2 * radius / (k * texel))) + 2
    return k, n


def bullet_mask(seed, texel, phase=(0.37, 0.61), hits=1):
    """A cannon round's mark: hole the round's width, chips, a soot lip the hot spot's size.
    Each further round into the hole widens the lip a little and redraws the chips."""
    r_hole, r_chip, r_soot = ROUND / 2, 1.7 * ROUND / 2, HOT_SPOT * (1 + 0.1 * min(hits - 1, 3))
    r_out = 1.15 * r_soot
    k, n = mask_grid(r_out, texel)
    m = k * texel
    j, i = np.mgrid[0:n, 0:n]
    # The hit point lies at phase (fractions of a texel) inside the centre texel.
    cx, cy = (n // 2 + phase[0]) * m, (n // 2 + phase[1]) * m
    x, y = (i + 0.5) * m - cx, (j + 0.5) * m - cy
    d = np.hypot(x, y) / wobble(seed, np.arctan2(y, x), 0.12)
    f = np.ones((n, n))
    lip = (d > r_chip) & (d <= r_soot)
    f[lip] = dither(L1, L2, 1 - (d[lip] - r_chip) / (r_soot - r_chip), i[lip], j[lip])
    out = (d > r_soot) & (d <= r_out)
    f[out] = np.where((1 - (d[out] - r_soot) / (r_out - r_soot)) > BAYER[j[out] % 4, i[out] % 4], L1, 1.0)
    chip = (d > r_hole) & (d <= r_chip)
    f[chip] = np.where(hashf(seed, i[chip], j[chip], 1 + 16 * (hits - 1)) < 0.3, CHIP, L3)
    f[d <= r_hole] = HOLE
    f[n // 2, n // 2] = HOLE                     # the hit's own texel is always marked
    # Ember weight per texel: hottest in the hole, the rim going out first.
    e = np.clip(1 - d / r_chip, 0, 1) ** 0.7 * (0.6 + 0.4 * hashf(seed, i, j, 2))
    ember = np.where(e > 0.15, e, 0.0)
    ember[n // 2, n // 2] = 1
    return {"kind": "bullet", "k": k, "n": n, "factor": f, "ember": ember, "centre": (cx, cy), "seed": seed,
            "hits": hits, "texel": texel}


def laser_heat(hits):
    return min(1.0, LASER_SCAR_HEAT + LASER_SCAR_STEP * (hits - 1))


def laser_mask(seed, texel, hits=1, phase=(0.5, 0.5)):
    """The burn under a laser's scar. The scar grows hotter, and so larger, with each hit of a stream."""
    heat = laser_heat(hits)
    s = LASER_SIZE * LASER_SCAR * (1 + LASER_SCAR_GROW * (heat - LASER_SCAR_HEAT) / (1 - LASER_SCAR_HEAT))
    r_core, r_scorch, r_halo = 0.22 * s, 0.5 * s, 0.62 * s
    core = max(0.16, L4 - 0.04 * ((hits - 1) // 3))
    k, n = mask_grid(r_halo, texel)
    m = k * texel
    j, i = np.mgrid[0:n, 0:n]
    cx, cy = (n // 2 + phase[0]) * m, (n // 2 + phase[1]) * m
    x, y = (i + 0.5) * m - cx, (j + 0.5) * m - cy
    d = np.hypot(x, y) / wobble(seed, np.arctan2(y, x), 0.08)
    f = np.ones((n, n))
    halo = (d > r_scorch) & (d <= r_halo)
    f[halo] = np.where(0.5 * (1 - (d[halo] - r_scorch) / (r_halo - r_scorch)) > BAYER[j[halo] % 4, i[halo] % 4], L1, 1.0)
    sc = (d > r_core) & (d <= r_scorch)
    f[sc] = dither(L2, L3, 1 - (d[sc] - r_core) / (r_scorch - r_core), i[sc], j[sc])
    f[d <= r_core] = core
    rim = (d <= r_core) & (d > r_core - m) & (hashf(seed, i, j, 6) < 0.45)
    f[rim] = GLAZE                                # glazed in places, never a whole ring
    e = np.clip(1 - d / r_scorch, 0, 1) ** 0.8 * (0.5 + 0.5 * hashf(seed, i, j, 3))
    ember = np.where((e > 0.2) & (hashf(seed, i, j, 7) < 0.35), e, 0.0)
    return {"kind": "laser", "k": k, "n": n, "factor": f, "ember": ember, "centre": (cx, cy), "seed": seed, "scar": s,
            "hits": hits, "texel": texel}


def scorch_mask(seed, texel, spec=0, extra_fires=6, reach=None):
    """A bomb's scorch: heart, a soot blot, blast rays past it, and the char of its hot
    patches and fires (where the remastered effects lay them for this seed).
    With `reach`, a missile's scorch: the same rules at that reach, with no
    patches and no fires (missile_scorch in mark_patterns.hpp)."""
    if reach is None:
        reach = BOMBS[spec]["reach"]
        patches, fires = scorch_layout(spec, seed)
        fires = fires + ground_fires(seed, reach, extra_fires)
    else:
        patches, fires = [], []
    r_out = 1.05 * reach
    k, n = mask_grid(r_out, texel)
    m = k * texel
    j, i = np.mgrid[0:n, 0:n]
    cx = cy = n / 2 * m
    x, y = (i + 0.5) * m - cx, (j + 0.5) * m - cy
    th = np.arctan2(y, x)
    # ragged edges: each texel's distance jittered by up to 9 %, so no outline runs straight
    d = np.hypot(x, y) * (1 + 0.18 * (hashf(seed, i, j, 9) - 0.5))
    f = np.ones((n, n))
    # the blot: light soot thickening inward
    r_b = 0.5 * reach * wobble(seed, th, 0.18)
    blot = d <= r_b
    f[blot] = dither(L1, L2, np.clip(1.6 * (1 - d[blot] / r_b[blot]), 0, 1), i[blot], j[blot])
    inner = d <= 0.32 * reach * wobble(seed + 2, th, 0.15)
    f[inner] = dither(L2, L3, np.clip(1.8 * (1 - d[inner] / (0.32 * reach)), 0, 1), i[inner], j[inner])
    # blast rays, running out past the blot, darkest at the root
    for r in range(11 + seed % 5):
        a = 2 * math.pi * float(hashf(seed, r, 0, 12))
        length = reach * (0.65 + 0.4 * float(hashf(seed, r, 0, 13)))
        along = x * math.cos(a) + y * math.sin(a)
        across = np.abs(-x * math.sin(a) + y * math.cos(a))
        w = max(m, 0.035 * reach) * np.clip(1 - along / length, 0.15, 1)
        on = (along > 0.12 * reach) & (along < length) & (across <= np.maximum(w, 0.5 * m))
        t = along / length
        level = np.where(t < 0.45, L3, np.where(t < 0.8, L2, L1))
        put = on & (np.clip(1.2 - t, 0, 1) > BAYER[j % 4, i % 4])
        f[put] = np.minimum(f[put], level[put])
    hot = np.zeros((n, n), bool)
    for p, (px, py, r) in enumerate(patches):
        dd = np.hypot(x - px, y - py) / wobble(seed + 3 + p, np.arctan2(y - py, x - px), 0.2)
        sel = dd <= r
        f[sel] = np.minimum(f[sel], dither(L2, L3, np.clip(1.5 * (1 - dd[sel] / r), 0, 1), i[sel], j[sel]))
        hot |= np.hypot(x - px, y - py) <= 0.6 * r
    for q, (qx, qy, r) in enumerate(fires):
        r = max(r, 2 * m)
        dd = np.hypot(x - qx, y - qy) / wobble(seed + 7 + q, np.arctan2(y - qy, x - qx), 0.25)
        sel = dd <= r
        f[sel] = np.minimum(f[sel], dither(L1, L2, np.clip(2 * (1 - dd[sel] / r), 0, 1), i[sel], j[sel]))
    heart = d <= 0.18 * reach * wobble(seed + 1, th, 0.12)
    f[heart] = L4
    hot |= heart
    e = (0.5 + 0.5 * hashf(seed, i, j, 8)) * np.clip(1 - d / (0.2 * reach), 0.35, 1)
    ember = np.where(hot & (hashf(seed, i, j, 4) < 0.16), e, 0.0)
    return {"kind": "scorch", "k": k, "n": n, "factor": f, "ember": ember, "centre": (cx, cy), "seed": seed,
            "spec": spec, "reach": reach, "patches": patches, "fires": fires, "texel": texel, "hits": 1}


def missile_mask(seed, texel, size):
    """A missile's scorch: the scorch's rules at MISSILE_SCORCH of its explosion's
    size (spawn_explosion's: 1.25 times the fireball's first half-width)."""
    mask = scorch_mask(seed, texel, reach=float(MISSILE_SCORCH) * size)
    mask.update(kind="missile", spec=0, size=size)
    return mask


def dissolve_rank(mask):
    """Order in which texels go when the mark is old: light soot first, the hole last."""
    f = mask["factor"]
    j, i = np.mgrid[0:mask["n"], 0:mask["n"]]
    darkness = np.clip(1 - np.minimum(f, 1), 0, 1) / (1 - HOLE)
    return 0.6 * darkness + 0.4 * hashf(mask["seed"], i, j, 5)


def write_golden(path):
    """Reference masks for woj-surface-marks-check: each case's inputs, then its
    stored bytes (factor / 2 and ember weight) row by row."""
    cases = [bullet_mask(3, 131.0), bullet_mask(5, 26.0, phase=(0.1, 0.9)), bullet_mask(7, 59.0, hits=3),
             laser_mask(11, 131.0), laser_mask(12, 26.0, hits=4, phase=(0.3, 0.2)), laser_mask(13, 59.0, hits=8),
             scorch_mask(21, 131.0), scorch_mask(22, 290.0, spec=1, extra_fires=3), scorch_mask(23, 26.0, extra_fires=0),
             # 17 December 2026: missile scorches, at the two games' explosion sizes (Weapons of
             # Justice's Seeker, 2,973 x 1.25; G-Police's fireball at scale 356, 3,323 x 356 / 256 x 1.25)
             missile_mask(31, 131.0, 3716.25), missile_mask(32, 26.0, 5776.30859375)]
    rows = []
    for c in cases:
        cx, cy = c["centre"]
        row = (f"case {c['kind']} {c['seed']} {c['hits']} {c['texel']!r} {c['k']} {c['n']} {cx!r} {cy!r} "
               f"{c.get('spec', 0)} {len(c.get('patches', []))} {len(c.get('fires', []))}")
        if c["kind"] == "missile":
            row += f" {c['reach']!r}"          # a missile's scorch: its reach follows the line
        rows.append(row)
        for name, label in (("patches", "patch"), ("fires", "fire")):
            for x, y, r in c.get(name, []):
                rows.append(f"{label} {x!r} {y!r} {r!r}")
        fb = np.clip(np.floor(c["factor"] * 127.5 + 0.5), 0, 255).astype(int)
        eb = np.clip(np.floor(c["ember"] * 255 + 0.5), 0, 255).astype(int)
        rows.append("factor " + " ".join(map(str, fb.ravel())))
        rows.append("ember " + " ".join(map(str, eb.ravel())))
    Path(path).write_text("\n".join(rows) + "\n")
    print(f"{path}: {len(cases)} cases")


# ---------------------------------------------------------------- surfaces
# Synthetic 4-bit-looking surfaces: a concrete wall panel and a road tile.
WALL = [(26, 31, 33), (38, 45, 47), (50, 58, 60), (60, 69, 70), (70, 79, 80), (80, 89, 89),
        (90, 99, 98), (101, 109, 107), (113, 120, 117), (126, 132, 128), (140, 145, 140), (156, 160, 154)]
ROAD = [(52, 54, 54), (64, 66, 66), (76, 78, 77), (88, 90, 88), (99, 101, 98), (110, 112, 108),
        (121, 122, 118), (132, 133, 128), (176, 168, 120), (198, 190, 138)]


def wall_tile(seed=3):
    r = np.random.default_rng(seed)
    n = 32
    base = 6 + np.round(r.normal(0, 0.9, (n, n))).astype(int)
    base[:, 0] = 2
    base[0, :] = 2
    base[:, 1] = 9
    base[1, :] = 9
    base[15, 2:] = 3
    base[16, 2:] = 8
    for (a, b) in ((5, 5), (5, 26), (26, 5), (26, 26)):
        base[a, b] = 10
        base[a + 1, b + 1] = 2
        base[a, b + 1] = base[a + 1, b] = 4
    return np.clip(base, 0, len(WALL) - 1)


def road_tile(seed=5):
    r = np.random.default_rng(seed)
    n = 32
    base = 3 + np.round(r.normal(0, 0.8, (n, n))).astype(int)
    base = np.clip(base, 0, 7)
    base[:, 15:17] = np.where(r.uniform(size=(n, 2)) < 0.85, 9, 8)
    return base


def surface(tile, palette, tw, th):
    idx = np.tile(tile, (th // 32 + 1, tw // 32 + 1))[:th, :tw]
    return np.array(palette, float)[idx]


def apply(surf, mask, at, texel_k=None):
    """Multiply a surface (texels) by a mask whose texel is k surface texels, placed at texel 'at'."""
    k = mask["k"]
    f = np.repeat(np.repeat(mask["factor"], k, 0), k, 1)
    h, w = f.shape
    y0, x0 = at[1] - h // 2, at[0] - w // 2
    ys, xs = slice(max(0, y0), min(surf.shape[0], y0 + h)), slice(max(0, x0), min(surf.shape[1], x0 + w))
    sub = f[ys.start - y0:ys.stop - y0, xs.start - x0:xs.stop - x0]
    surf[ys, xs] = np.clip(surf[ys, xs] * sub[..., None], 0, 255)
    return surf


def big(arr, s):
    return Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)).resize((arr.shape[1] * s, arr.shape[0] * s), Image.NEAREST)


# ---------------------------------------------------------------- drawing helpers
def fonts():
    base = "/usr/share/fonts/truetype/dejavu/"
    try:
        return (ImageFont.truetype(base + "DejaVuSans.ttf", 15), ImageFont.truetype(base + "DejaVuSans-Bold.ttf", 20),
                ImageFont.truetype(base + "DejaVuSans.ttf", 13))
    except OSError:
        f = ImageFont.load_default()
        return f, f, f


FONT, TITLE, SMALL = fonts()
INK, MUTED, PAPER = (24, 28, 32), (92, 100, 108), (250, 249, 246)


def canvas(w, h, title, sub=None):
    img = Image.new("RGB", (w, h), PAPER)
    d = ImageDraw.Draw(img)
    d.text((24, 18), title, font=TITLE, fill=INK)
    if sub:
        d.text((24, 46), sub, font=FONT, fill=MUTED)
    return img, d


def ruler(d, x, y, px, label):
    d.line((x, y, x + px, y), fill=INK, width=2)
    d.line((x, y - 5, x, y + 5), fill=INK, width=2)
    d.line((x + px, y - 5, x + px, y + 5), fill=INK, width=2)
    d.text((x + px + 8, y - 8), label, font=SMALL, fill=MUTED)


# ---------------------------------------------------------------- figure 1: the marks, cold
def figure_marks(out):
    img, d = canvas(1290, 880, "Figure 1 · Bullet marks and burn marks, cold, on the surface's own texel grid",
                    "Synthetic surfaces at the city's median 131 units a texel (fine wall: 26 units). Enlarged with nearest sampling.")
    left, top, gap = 24, 92, 36

    def caption(x, y, lines, rule=None):
        d.multiline_text((x, y), "\n".join(lines), font=FONT, fill=INK, spacing=4)
        if rule:
            ruler(d, x, y + 22 * len(lines) + 10, *rule)

    # A: cannon rounds on a median wall
    wall = surface(wall_tile(), WALL, 40, 28)
    for n_, at in enumerate([(8, 9), (24, 8), (26, 11), (29, 9), (14, 20)]):
        apply(wall, bullet_mask(11 + n_, 131.0, phase=((0.2 + 0.3 * n_) % 1, (0.7 - 0.2 * n_) % 1)), at)
    a = big(wall, 8)
    img.paste(a, (left, top))
    caption(left, top + a.height + 10, ["A · Cannon rounds on a wall, 131 units a texel.",
                                        "Five hits, three of them one burst."], (8 * 220 / 131, "220 units: one round"))
    # B: the same rounds on a fine surface
    fine = surface(wall_tile(9), WALL, 40, 28)
    for n_, at in enumerate([(12, 13), (28, 14)]):
        apply(fine, bullet_mask(21 + n_, 26.0), at)
    b = big(fine, 8)
    bx = left + a.width + gap
    img.paste(b, (bx, top))
    caption(bx, top + b.height + 10, ["B · The same rounds, 26 units a texel: hole,",
                                      "bright chips, a soot lip the hot spot's size."], (8 * 220 / 26, "220 units"))
    # C: laser burns
    cy = top + a.height + 130
    lw = surface(wall_tile(4), WALL, 80, 40)
    apply(lw, laser_mask(31, 131.0, hits=1), (18, 20))
    apply(lw, laser_mask(32, 131.0, hits=7), (56, 20))
    c = big(lw, 8)
    img.paste(c, (left, cy))
    caption(left, cy + c.height + 10, ["C · Laser burns: one hit (left), a stream of seven (right). The burn follows",
                                       "the scar's size: char core, glazed in places, scorch, a sparse halo."],
            (8 * 1000 / 131, "1,000 units"))
    # D: a bomb's scorch on a road
    road = surface(road_tile(), ROAD, 120, 120)
    apply(road, scorch_mask(41, 131.0), (60, 60))
    dd = big(road, 4)
    dx = max(bx + b.width, left + c.width) + gap
    img.paste(dd, (dx, top))
    caption(dx, top + dd.height + 10, ["D · A BMB-500 scorch on a concrete road, 131 units",
                                       "a texel: heart, uneven blot, rays, hot patches",
                                       "and the char of its ground fires. Its mask texel",
                                       "is two road texels (the 64-texel cap)."], (4 * 2000 / 131, "2,000 units"))
    img.save(out / "marks-gallery.png", optimize=True)


# ---------------------------------------------------------------- figure 2: the light cools into the mark
FIRE = [(0, (0, 0, 0)), (0.25, (120, 20, 0)), (0.5, (230, 90, 10)), (0.75, (255, 190, 60)), (1.0, (255, 250, 220))]


def fire(h):
    h = np.clip(h, 0, 1)
    out = np.zeros(np.shape(h) + (3,))
    for (a, ca), (b, cb) in zip(FIRE, FIRE[1:]):
        t = np.clip((h - a) / (b - a), 0, 1)[..., None]
        sel = ((h >= a) & (h <= b))[..., None]
        out = np.where(sel, np.array(ca) + t * (np.array(cb) - np.array(ca)), out)
    return out


def frame(kind, t, texel, w, s, seed):
    tile, pal = (road_tile(), ROAD) if kind == "scorch" else (wall_tile(), WALL)
    surf = surface(tile, pal, w, w)
    mk = {"bullet": lambda: bullet_mask(seed, texel), "laser": lambda: laser_mask(seed, texel, hits=1),
          "scorch": lambda: scorch_mask(seed, texel)}[kind]()
    life, glow = LIFE[kind], GLOW[kind]
    # the soot is there from the hit; dissolving at the end of its life
    m = dict(mk)
    if t > life:
        theta = min(1.0, (t - life) / DISSOLVE_MS)
        m["factor"] = np.where(dissolve_rank(mk) < theta, 1.0, mk["factor"])
    apply(surf, m, (w // 2, w // 2))
    pic = np.repeat(np.repeat(surf, s, 0), s, 1)
    # the remastered light above it (illustrative colours): a disc that cools
    k = mk["k"]
    unit = texel / s        # world units per screen pixel
    yy, xx = np.mgrid[0:pic.shape[0], 0:pic.shape[1]]
    cx = cy = (w // 2) * s
    if t < glow:
        age = t / glow
        if kind == "bullet":
            r, heat = HOT_SPOT * (1 - 0.25 * age), 0.55 * (1 - age) ** 1.5
        elif kind == "laser":
            r, heat = mk["scar"], 0.8 * (1 - age) ** 1.4
        else:
            r, heat = 0.55 * BMB500, 0.85 * (1 - age) ** 1.5
        dd = np.hypot(xx - cx, yy - cy) * unit / r
        prof = np.clip(1 - dd, 0, 1) ** 1.6
        add = fire(heat * (0.4 + 0.6 * prof)) * prof[..., None] * 0.9
        if kind == "laser":
            add += fire(heat * np.clip(1 - dd / 0.22, 0, 1)) * 0.8
        if kind == "scorch":
            add += fire(0.95 * (1 - age * 1.25) ** 1.5 * np.clip(1 - dd / 0.36, 0, 1)) * 0.7
        pic = pic + add
    # ember texels: on the mask's grid, going out a little before the disc
    ember_life = 0.8 * glow
    if t < ember_life:
        e = np.repeat(np.repeat(np.repeat(np.repeat(mk["ember"], k, 0), k, 1), s, 0), s, 1)
        h, wv = e.shape
        y0, x0 = cy - h // 2 // s * s, cx - wv // 2 // s * s
        e_full = np.zeros(pic.shape[:2])
        ys, xs = slice(max(0, y0), min(pic.shape[0], y0 + h)), slice(max(0, x0), min(pic.shape[1], x0 + wv))
        e_full[ys, xs] = e[ys.start - y0:ys.stop - y0, xs.start - x0:xs.stop - x0]
        e_heat = e_full
        heat = (1 - t / ember_life) ** 1.5
        twinkle = 0.75 + 0.25 * np.sin(0.02 * t + (xx // (k * s)) * 1.7 + (yy // (k * s)) * 2.3)
        lit = np.clip(e_heat * 1.25 - (1 - heat), 0, 1)   # the coolest texels go out first
        pic = pic + (lit > 0)[..., None] * fire(np.clip(lit, 0, 1) * twinkle * 0.95 + 0.05 * (lit > 0))
    return np.clip(pic, 0, 255)


def figure_lifecycle(out):
    rows = [("bullet", 26.0, 36, 8, 12, "Cannon round · hot spot 900 ms",
             [0, 225, 450, 900, 10_000, 45_000 + 1500]),
            ("laser", 131.0, 40, 6, 31, "Laser hit · scar 3.4 s",
             [0, 850, 1700, 3400, 20_000, 60_000 + 1500]),
            ("scorch", 131.0, 112, 2, 41, "BMB-500 blast · scorch 3 s",
             [0, 750, 1500, 3000, 30_000, 120_000 + 1500])]
    cols = ["at the hit", "a quarter", "half", "light gone", "later", "dissolving"]
    tile = 236
    img, d = canvas(24 + 160 + 6 * (tile + 12) + 12, 110 + 3 * (tile + 46),
                    "Figure 2 · The light cools into the mark",
                    "Soot is laid at the hit. The remastered glow covers it, cools, and leaves ember texels on the mask's grid going out last. Colours illustrative.")
    for c, name in enumerate(cols):
        d.text((24 + 160 + c * (tile + 12), 78), name, font=FONT, fill=MUTED)
    for r, (kind, texel, w, s, seed, label, times) in enumerate(rows):
        y = 104 + r * (tile + 46)
        d.multiline_text((24, y + 8), label.replace(" · ", "\n"), font=FONT, fill=INK)
        d.text((24, y + 52), f"{texel:g} units a texel", font=SMALL, fill=MUTED)
        for c, t in enumerate(times):
            pic = frame(kind, t, texel, w, s, seed)
            im = Image.fromarray(pic.astype(np.uint8))
            cx = im.width // 2
            half = min(im.width, im.height) // 2
            im = im.crop((cx - half, cx - half, cx + half, cx + half)).resize((tile, tile), Image.NEAREST)
            x = 24 + 160 + c * (tile + 12)
            img.paste(im, (x, y))
            d.text((x, y + tile + 6), f"{t / 1000:g} s", font=SMALL, fill=MUTED)
    img.save(out / "marks-lifecycle.png", optimize=True)


# ---------------------------------------------------------------- figure 3: why the texel grid
def figure_grid(out):
    img, d = canvas(1500, 560, "Figure 3 · Smooth decal against the texel grid",
                    "The same laser burn on the same wall. Left: a smooth round decal. Middle: the design, whole surface texels. Right: the grid rule.")
    s = 7
    base = surface(wall_tile(4), WALL, 40, 40)
    mk = laser_mask(31, 131.0)
    # smooth: evaluate the same radii per screen pixel, no dither
    pic = np.repeat(np.repeat(base, s, 0), s, 1)
    yy, xx = np.mgrid[0:pic.shape[0], 0:pic.shape[1]]
    unit = 131.0 / s
    dd = np.hypot(xx - 20 * s, yy - 20 * s) * unit
    sc = mk["scar"]
    f = np.ones(dd.shape)
    f = np.where(dd < 0.62 * sc, 1 - 0.18 * np.clip((0.62 * sc - dd) / (0.12 * sc), 0, 1), f)
    f = np.where(dd < 0.5 * sc, L2 + (L3 - L2) * np.clip((0.5 * sc - dd) / (0.28 * sc), 0, 1), f)
    f = np.where(dd < 0.22 * sc, L4, f)
    smooth = Image.fromarray(np.clip(pic * f[..., None], 0, 255).astype(np.uint8))
    img.paste(smooth, (24, 84))
    grid = base.copy()
    apply(grid, mk, (20, 20))
    gim = big(grid, s)
    img.paste(gim, (24 + 280 + 24, 84))
    for im_x, label in ((24, "smooth decal: reads as pasted on"), (24 + 304, "the design: whole texels, dithered")):
        d.text((im_x, 84 + 280 + 8), label, font=FONT, fill=INK)
    # the rule diagram
    x0, y0 = 24 + 2 * 304 + 30, 92
    cell = 22
    for gx in range(0, 17):
        d.line((x0 + gx * cell, y0, x0 + gx * cell, y0 + 16 * cell), fill=(200, 200, 196), width=1)
    for gy in range(0, 17):
        d.line((x0, y0 + gy * cell, x0 + 16 * cell, y0 + gy * cell), fill=(200, 200, 196), width=1)
    for gx in range(0, 17, 2):
        d.line((x0 + gx * cell, y0, x0 + gx * cell, y0 + 16 * cell), fill=(80, 140, 200), width=2)
    for gy in range(0, 17, 2):
        d.line((x0, y0 + gy * cell, x0 + 16 * cell, y0 + gy * cell), fill=(80, 140, 200), width=2)
    hx, hy = x0 + 7.4 * cell, y0 + 8.6 * cell
    d.ellipse((hx - 5, hy - 5, hx + 5, hy + 5), fill=(210, 60, 40))
    d.text((x0 + 16 * cell + 16, y0), "grey: the surface's texels (UV x texture size)", font=FONT, fill=INK)
    d.text((x0 + 16 * cell + 16, y0 + 24), "blue: mask texels, k = 2 surface texels", font=FONT, fill=(60, 110, 170))
    d.text((x0 + 16 * cell + 16, y0 + 48), "red: the hit point, anywhere inside a texel", font=FONT, fill=(170, 50, 30))
    d.multiline_text((x0 + 16 * cell + 16, y0 + 90),
                     "k is the smallest whole number that keeps\n"
                     "the mark within 64 mask texels across.\n\n"
                     "Each mask texel's value is the rule evaluated\n"
                     "at its centre, then dithered against a 4x4\n"
                     "ordered threshold fixed to the surface grid.\n\n"
                     "The mask is drawn with the surface's own UVs,\n"
                     "so its edges fall on the surface's edges and\n"
                     "Texture Filtering treats both alike.", font=FONT, fill=INK)
    img.save(out / "marks-grid.png", optimize=True)


# ---------------------------------------------------------------- figure 4: where it fits in the frame
def box(d, xy, text, fill, outline=(60, 70, 80), font=None):
    d.rounded_rectangle(xy, radius=8, fill=fill, outline=outline, width=2)
    x0, y0, x1, y1 = xy
    d.multiline_text(((x0 + x1) / 2, (y0 + y1) / 2), text, font=font or FONT, fill=INK, anchor="mm", align="center")


def arrow(d, a, b, colour=(70, 80, 90)):
    d.line((*a, *b), fill=colour, width=3)
    ang = math.atan2(b[1] - a[1], b[0] - a[0])
    for s in (-1, 1):
        d.line((*b, b[0] - 12 * math.cos(ang + s * 0.45), b[1] - 12 * math.sin(ang + s * 0.45)), fill=colour, width=3)


def figure_flow(out):
    img, d = canvas(1500, 900, "Figure 4 · How marks work alongside the remastered effects",
                    "New parts in amber. Existing parts in grey. Everything runs on the game clock, so marks pause with the game and repeat in a replay.")
    NEW, OLD, GL = (255, 226, 170), (226, 230, 234), (205, 228, 214)
    # top row: game step
    box(d, (24, 100, 300, 190), "Flight and scenario\nFlightImpact: position, normal,\nweapon, type, actor (-1 = world)", OLD)
    box(d, (360, 100, 680, 190), "session.cpp\nweapon builders tag effects\n(WeaponFx, fx_serial, bomb_blast)", OLD)
    box(d, (740, 100, 1080, 190), "session.cpp, new\nMarkHit for each world contact: cannon\n(under its scattered spike), laser, bomb", NEW)
    box(d, (1140, 100, 1470, 190), "Presentation panel\npanel.effects  +  panel.marks", OLD)
    arrow(d, (300, 145), (360, 145))
    arrow(d, (680, 145), (740, 145))
    arrow(d, (1080, 145), (1140, 145))
    # middle: SurfaceMarks
    box(d, (24, 260, 470, 400), "SurfaceMarks::update() and add()\nmerge with a mark it falls in (a burst, a laser stream)\nor take a slot from its class ring\n(96 bullets · 24 laser burns · 6 scorches)", NEW)
    box(d, (530, 260, 960, 400), "marks::lay(), once per mark\nfind the surface behind the contact along\nthe round's path; keep opaque faces that\nface the normal; clip the mark's square", NEW)
    box(d, (1020, 260, 1470, 400), "mark_patterns.hpp (pure, tested)\nper texel group: k, the rule at each mask\ntexel's centre, ordered dither, embers,\ndissolve rank  ->  atlas slot (glTexSubImage2D)", NEW)
    arrow(d, (1300, 190), (250, 260))
    arrow(d, (470, 330), (530, 330))
    arrow(d, (960, 330), (1020, 330))
    box(d, (530, 430, 960, 500), "WorldRegion::geometry · placed_ranges · removed\n(a removed or replaced placement drops its marks)", OLD)
    arrow(d, (745, 430), (745, 400))
    # bottom: the frame
    y = 560
    d.text((24, y - 30), "The frame, in drawing order", font=TITLE, fill=INK)
    steps = [("Opaque city\nand replacements", OLD), ("Marks: soot\nmodulate-2x, offset,\nfog to grey", NEW),
             ("Vehicles,\nfragments", OLD), ("Stencil\nshadows", OLD), ("Medium:\ncast light\n(lights the marks)", GL),
             ("Blended world\ndraws", OLD), ("Effects and\naftermath", OLD), ("Marks: ember\ntexels, additive", NEW),
             ("Bloom, glare,\nSMAA, HUD", OLD)]
    w = (1500 - 48 - 8 * 14) / 9
    for k, (t, c) in enumerate(steps):
        x = 24 + k * (w + 14)
        box(d, (x, y, x + w, y + 120), t, c, font=SMALL)
        if k:
            arrow(d, (x - 14, y + 60), (x, y + 60))
    d.multiline_text((24, y + 150),
                     "Shared with RemasterEffects: the cooling times (hot spot 900 ms, scar 3.4 s, scorch 3 s / 3.6 s), the laser stream's merge reach and heat step,\n"
                     "the scar's size rule, the bombs' patch and fire layout, the clock (pal_clock less the interpolation lag) and reset(). Each blast and ground fire\n"
                     "hands a note to the marks, so a scorch lies under the patches and fires that burned. Ember texels are drawn after the aftermath, additive, with\n"
                     "bloom weight 1, so at Medium they glare a little; the soot pass writes the scene colour only, never the bloom emission, as shadows do.\n\n"
                     "Marks are part of Effects: Low and Medium draw them, Original draws none. Medium falls back to Low without OpenGL 3.0, and the marks stay.",
                     font=FONT, fill=INK)
    img.save(out / "marks-flow.png", optimize=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=Path, default=ROOT / "docs/images")
    ap.add_argument("--golden", type=Path, help="write only the reference masks for woj-surface-marks-check")
    a = ap.parse_args()
    if a.golden:
        write_golden(a.golden)
        return
    a.out.mkdir(parents=True, exist_ok=True)
    figure_marks(a.out)
    figure_lifecycle(a.out)
    figure_grid(a.out)
    figure_flow(a.out)
    for k, (fn, args) in {"bullet, 131": (bullet_mask, (1, 131.0)), "bullet, 26": (bullet_mask, (1, 26.0)),
                          "laser 1 hit, 131": (laser_mask, (1, 131.0)), "laser 7 hits, 131": (laser_mask, (1, 131.0, 7)),
                          "BMB-500, 131": (scorch_mask, (1, 131.0)), "BMB-1000, 131": (scorch_mask, (1, 131.0, 1, 9)),
                          "BMB-500, 26": (scorch_mask, (1, 26.0))}.items():
        m = fn(*args)
        print(f"{k:>18}: k={m['k']}, mask {m['n']}x{m['n']}, marked {(m['factor'] != 1).sum()} mask texels, "
              f"ember {int(m['ember'].sum())}")


if __name__ == "__main__":
    main()
