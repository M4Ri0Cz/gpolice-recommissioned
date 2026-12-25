"""Small in-memory catalogue swatches. Call only for visible grid cells."""
from functools import lru_cache

import cairo
import numpy as np

from assets import first_frame
from canvas import tile_image
from perspective import batches

WIDTH, HEIGHT = 112, 84


def shape(cr, lib, rid):
    # One representative material sample per triangle. The interactive view
    # handles the full texture coordinates, depth buffer and movable camera.
    triangles = []
    colors = []
    for material, data in batches(lib, rid).items():
        faces = data.reshape(-1, 3, 8)
        triangles.append(faces[:, :, :3])
        means = faces[:, :, 3:].mean(axis=1)
        color = means[:, 2:].copy()
        if material is not None:
            w, h, rgba = lib.texture(first_frame(lib, material))
            uv = (means[:, :2] * (w, h)).astype(int) % (w, h)
            pixels = np.frombuffer(rgba, dtype="u1").reshape(h, w, 4)
            color *= pixels[uv[:, 1], uv[:, 0], :3] / 255.
        colors.append(np.sqrt(np.clip(color, 0, 1)))
    if not triangles:
        raise ValueError("No model")
    points = np.concatenate(triangles) @ np.array([[.8, .25, -.54], [0, -.91, -.41], [.6, -.33, .73]])
    colors = np.concatenate(colors)
    xy = points[:, :, :2]
    low, high = xy.min(axis=(0, 1)), xy.max(axis=(0, 1))
    xy -= (low + high) / 2
    xy *= min(np.array([WIDTH - 10, HEIGHT - 10]) / np.maximum(high - low, 1e-9))
    xy += (WIDTH / 2, HEIGHT / 2)
    cr.set_line_width(.5)
    for i in points[:, :, 2].mean(axis=1).argsort()[::-1]:
        a, b, c = xy[i]
        cr.set_source_rgb(*colors[i])
        cr.move_to(*a)
        cr.line_to(*b)
        cr.line_to(*c)
        cr.close_path()
        cr.fill_preserve()
        cr.stroke()


@lru_cache(maxsize=192)
def thumbnail(kind, lib, rid):
    surface = cairo.ImageSurface(cairo.FORMAT_RGB24, WIDTH, HEIGHT)
    cr = cairo.Context(surface)
    cr.set_source_rgb(.076, .117, .16)
    cr.paint()
    try:
        if kind == "Block":
            cr.translate((WIDTH - HEIGHT) / 2, 0)
            cr.scale(HEIGHT / 256, HEIGHT / 256)
            cr.set_source_surface(tile_image(lib, rid))
            cr.paint()
        elif kind in ("TEX", "Target"):
            w, h, rgba = lib.texture(rid)
            rgb = np.frombuffer(rgba, dtype="u1").reshape(h, w, 4)
            scale = min(WIDTH / w, HEIGHT / h)
            sx, sy = max(1, int(w * scale)), max(1, int(h * scale))
            dest = np.frombuffer(surface.get_data(), dtype="u1").reshape(HEIGHT, WIDTH, 4)
            x, y = (WIDTH - sx) // 2, (HEIGHT - sy) // 2
            dest[y:y + sy, x:x + sx, :3] = rgb[np.arange(sy)[:, None] * h // sy,
                                                np.arange(sx) * w // sx, 2::-1]
            surface.mark_dirty()
        else:
            shape(cr, lib, rid)
    except Exception:
        # Missing resources stay selectable for the full preflight diagnostic.
        cr.set_source_rgb(.6, .7, .8)
        cr.set_font_size(20)
        cr.move_to(WIDTH / 2 - 6, HEIGHT / 2 + 7)
        cr.show_text("?")
    pixels = np.frombuffer(surface.get_data(), dtype="u1").reshape(-1, 4)
    return pixels[:, 2::-1].tobytes()
