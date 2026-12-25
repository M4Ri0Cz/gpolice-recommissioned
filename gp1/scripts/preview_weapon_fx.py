#!/usr/bin/env python3
"""Offline contact sheet of the Remastered weapon-fire meshes (docs/WEAPON-EFFECTS.md).

Draws scripts/weapon_fx_model.py with the same shading rules as
src/render/weapon_fx.c (palette lookup by heat, facing term, additive blend),
in a small software rasteriser. No game, no Blender and no game data needed.

    python3 scripts/preview_weapon_fx.py OUTPUT.png [asset ...]
    python3 scripts/preview_weapon_fx.py --details [OUTPUT.png]

--details measures the detail versions (docs/WEAPON-EFFECTS.md#detail): each
layer that has a coarser version is drawn alone at the size where the game
changes from one to the other, with both, and the difference is printed in
8-bit steps. With OUTPUT.png the pairs are also saved, enlarged, side by side.
"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, str(Path(__file__).resolve().parent))
import weapon_fx_model as model

LUTS = {name: model.lut(stops).astype(float) for name, stops in model.PALETTE_STOPS.items()}


def shade(layer, pos, heat, normals, eye):
    if layer.shade == 'flat':
        eff = heat
    else:
        if layer.shade == 'orb':
            n = pos - layer.centre
        elif layer.shade == 'axis':
            n = (pos - layer.centre) * (1, 1, 0)
        else:
            n = normals
        n = n / np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]
        view = eye - pos
        view /= np.linalg.norm(view, axis=1)[:, None]
        facing = (n * view).sum(1)
        f = np.clip(facing, 0, 1)
        fall = (1 - np.sqrt(1 - f * f)) ** layer.power if layer.radial else layer.floor + (1 - layer.floor) * f ** layer.power
        fall = np.where(facing > 0, fall, 0)
        if layer.fade:
            return LUTS[layer.palette][np.clip(np.round(heat * 255), 0, 255).astype(int)] * (layer.gain * fall)[:, None]
        eff = heat * fall
    return LUTS[layer.palette][np.clip(np.round(eff * 255), 0, 255).astype(int)] * layer.gain


def sample(layer, progress, loop):
    frames = layer.pos.shape[0]
    x = progress * frames if loop else progress * (frames - 1)
    a = int(np.floor(x)) % frames if loop else min(int(x), frames - 1)
    b = (a + 1) % frames if loop else min(a + 1, frames - 1)
    t = x - np.floor(x) if a != b else 0.0
    mix = lambda arr: arr[a] * (1 - t) + arr[b] * t
    return mix(layer.pos), mix(layer.heat), (mix(layer.normals) if layer.normals is not None else None)


def draw(asset, progress, size, eye_dir, extent, palette_shift=None, snap=False, centre=(0, 0, 0)):
    image = np.zeros((size, size, 3))
    eye_dir = np.asarray(eye_dir, float) / np.linalg.norm(eye_dir)
    eye = eye_dir * extent * 40 + np.asarray(centre, float)
    basis = model.frame_of(-eye_dir)  # rows: right, up, forward
    for layer in asset.layers:
        if snap:
            frames = layer.pos.shape[0]
            index = min(int(progress * frames), frames - 1)
            pos, heat, normals = layer.pos[index], layer.heat[index], (layer.normals[index] if layer.normals is not None else None)
        else:
            pos, heat, normals = sample(layer, progress, asset.loop)
        if layer.shade == 'orb' or layer.billboard:
            pos = model.face(pos, layer.centre, eye)
        colours = shade(layer, pos, heat, normals, eye)
        if palette_shift and layer.palette.startswith('tracer'):
            pass
        cam = (pos - eye) @ basis.T
        scale = size / 2 / extent * (extent * 40) / cam[:, 2]
        xy = np.stack([size / 2 + cam[:, 0] * scale, size / 2 - cam[:, 1] * scale], 1)
        for tri in layer.tris:
            c = colours[tri]
            if not c.any():
                continue
            p = xy[tri]
            x0, y0 = np.floor(p.min(0)).astype(int)
            x1, y1 = np.ceil(p.max(0)).astype(int)
            x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, size - 1), min(y1, size - 1)
            if x1 < x0 or y1 < y0:
                continue
            area = (p[1, 0] - p[0, 0]) * (p[2, 1] - p[0, 1]) - (p[2, 0] - p[0, 0]) * (p[1, 1] - p[0, 1])
            if abs(area) < 1e-9:
                continue
            # Sample a hair off the pixel centre: a centre that lies exactly on an edge
            # two triangles share would otherwise be added twice.
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.50137, np.arange(y0, y1 + 1) + 0.50291)
            w0 = ((p[1, 0] - gx) * (p[2, 1] - gy) - (p[2, 0] - gx) * (p[1, 1] - gy)) / area
            w1 = ((p[2, 0] - gx) * (p[0, 1] - gy) - (p[0, 0] - gx) * (p[2, 1] - gy)) / area
            w2 = 1 - w0 - w1
            inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
            image[y0:y1 + 1, x0:x1 + 1] += inside[..., None] * (w0[..., None] * c[0] + w1[..., None] * c[1] + w2[..., None] * c[2])
    return np.clip(image, 0, 255).astype(np.uint8)


VIEWS = {  # eye direction, half-extent in mesh units, columns of progress
    'tracer': ((1, 0.25, 0.1), 9500, [0.0, 0.5]),
    'muzzle': ((0.7, 0.3, 0.6), 760, [0.0, 0.2, 0.4, 0.6, 0.8, 0.99]),
    'spike': ((1, 0.2, 0.45), 4200, [0, 0.2, 0.4, 0.6, 0.8, 1.0]),
    'impact_haze': ((1, 0.2, 0.45), 3200, [0]),
    'launch_puff': ((1, 0.3, 0.2), 3600, [0, 0.33, 0.66, 1.0]),
    'missile_flame': ((1, 0.25, 0.15), 8800, [0, 0.25, 0.5, 0.75]),
    'trail_glow': ((1, 0.3, 0.2), 3600, [0, 0.5, 1.0]),
    'flash': ((1, 0.3, 0.2), 10200, [0, 0.33, 0.66, 1.0]),
    'fireball': ((1, 0.3, 0.2), 6000, [0, 0.1, 0.2, 0.32, 0.45, 0.58, 0.7, 0.82, 0.92]),
    'firecloud': ((1, 0.3, 0.2), 6000, [0, 0.1, 0.2, 0.32, 0.45, 0.58, 0.7, 0.82, 0.92]),
    'shock': ((1, 0.2, 0.6), 2200, [0, 0.25, 0.5, 0.75]),
    'bolt': ((1, 0.2, 0.35), 9400, [0, 0.33, 0.66, 0.9]),
    'mote': ((0.3, 0.2, 1), 3800, [0, 0.33, 0.66, 1.0]),
}


# src/render/weapon_fx.c NEAR_PIXELS and MIDDLE_PIXELS: a layer whose radius on
# screen is below this many pixels is drawn from the next coarser version.
SWITCH_PIXELS = (96, 20)


def details(out=None):
    """Largest and mean difference between neighbouring details at the switch size."""
    built = [model.build(detail) for detail in range(model.DETAILS)]
    tiles, worst = [], 0
    for order, asset in enumerate(built[0]):
        eye = VIEWS[asset.name][0]
        for index, layer in enumerate(asset.layers):
            for detail, pixels in enumerate(SWITCH_PIXELS):
                fine, coarse = built[detail][order].layers[index], built[detail + 1][order].layers[index]
                if fine.pos.shape == coarse.pos.shape:
                    continue
                radius = float(np.linalg.norm(fine.pos - np.asarray(fine.centre), axis=2).max())
                size = int(pixels * 2.6) | 1
                extent = size / 2 / pixels * radius
                biggest, mean, over, pair = 0, 0.0, 0.0, None
                for progress in np.linspace(0, 0.9, 7):
                    a = draw(model.Asset(asset.name, asset.frames, asset.loop, [fine], ''), progress, size, eye, extent, centre=fine.centre).astype(int)
                    b = draw(model.Asset(asset.name, asset.frames, asset.loop, [coarse], ''), progress, size, eye, extent, centre=fine.centre).astype(int)
                    difference = np.abs(a - b)
                    lit = a.sum(2) + b.sum(2) > 0
                    if lit.any() and difference.max() >= biggest:
                        biggest, mean, pair = int(difference.max()), float(difference[lit].mean()), (a, b)
                        over = float((difference.max(2)[lit] > 4).mean())
                worst = max(worst, biggest)
                print(f'{asset.name:14} {layer.name:8} {("near to middle", "middle to far")[detail]:14} at {pixels:3} px radius: '
                      f'{fine.pos.shape[1]:4} to {coarse.pos.shape[1]:4} vertices, largest difference {biggest:3}, mean over lit pixels {mean:5.2f}, '
                      f'{over * 100:4.1f}% of them differ by more than 4')
                if out is not None:
                    zoom = max(1, 250 // size)
                    row = np.concatenate([pair[0], pair[1], np.clip(np.abs(pair[0] - pair[1]) * 8, 0, 255)], 1).astype(np.uint8)
                    tiles.append(np.kron(row, np.ones((zoom, zoom, 1), np.uint8))[:250, :750])
    if out is not None and tiles:
        sheet = Image.new('RGB', (750, 250 * len(tiles)))
        for i, tile in enumerate(tiles):
            sheet.paste(Image.fromarray(tile), (0, i * 250))
        sheet.save(out)
    print('largest difference', worst)


def main():
    if sys.argv[1] == '--details':
        details(Path(sys.argv[2]) if len(sys.argv) > 2 else None)
        return
    out = Path(sys.argv[1])
    wanted = sys.argv[2:]
    assets = [a for a in model.build() if not wanted or a.name in wanted]
    size = 220
    if wanted == ['tracer']:  # close-ups: head, middle, tail, end-on
        tracer = assets[0]
        tiles = [draw(tracer, 0.0, 360, (1, 0.25, 0.1), 900, centre=(0, 0, 8900)), draw(tracer, 0.5, 360, (1, 0.25, 0.1), 900, centre=(0, 0, 8900)),
                 draw(tracer, 0.0, 360, (1, 0.25, 0.1), 900, centre=(0, 0, 2000)), draw(tracer, 0.0, 360, (0.2, 0.1, 1), 900, centre=(0, 0, 8900))]
        sheet = Image.new('RGB', (360 * len(tiles), 360))
        for i, tile in enumerate(tiles):
            sheet.paste(Image.fromarray(tile), (i * 360, 0))
        sheet.save(out)
        return
    columns = max(len(VIEWS[a.name][2]) for a in assets)
    sheet = Image.new('RGB', (columns * size, len(assets) * (size + 14)), (0, 0, 0))
    pen = ImageDraw.Draw(sheet)
    for row, asset in enumerate(assets):
        eye, extent, steps = VIEWS[asset.name]
        for column, progress in enumerate(steps):
            tile = draw(asset, progress, size, eye, extent, snap=asset.name == 'muzzle')
            sheet.paste(Image.fromarray(tile), (column * size, row * (size + 14) + 14))
            pen.text((column * size + 3, row * (size + 14) + 1), f'{asset.name} {progress:.2f}', fill=(150, 150, 150))
    sheet.save(out)
    print(out, sheet.size)


if __name__ == '__main__':
    main()
