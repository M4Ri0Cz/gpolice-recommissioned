#!/usr/bin/python3
"""Check that real PC and PAL city models reach both GTK elevation panes."""
import argparse
import json
import os
from pathlib import Path
import statistics
import sys
import tempfile
import time

import cairo
import gi
import numpy as np

gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
from gi.repository import Gdk, GLib

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "editor"), str(ROOT)]
from elevation import clip_edges
from perspective import block_centre
from project import load
from terrain import cell_value, detail_index, location
from media import u32
from window import Studio


def pump():
    end = time.monotonic() + .35
    while time.monotonic() < end:
        GLib.MainContext.default().iteration(False)
        time.sleep(.002)


def pixels(view):
    surface = cairo.ImageSurface(cairo.FORMAT_RGB24, view.get_allocated_width(), view.get_allocated_height())
    view.draw(view, cairo.Context(surface))
    return np.frombuffer(surface.get_data(), np.uint8).reshape(surface.get_height(), -1, 4).copy()


def terrain_pixels(view):
    w, h = view.get_allocated_width(), view.get_allocated_height()
    image = cairo.ImageSurface(cairo.FORMAT_A8, w, h)
    left, top = view.world(0, 0)
    right, bottom = view.world(w, h)
    origin = view.depth_origin()
    band = (origin - view.slice_width, origin + view.slice_width) if view.slice_width else None
    view.draw_city(cairo.Context(image), (left, right, bottom, top), band)
    return np.frombuffer(image.get_data(), np.uint8).reshape(h, -1)[:, :w].copy()


def check(output):
    # Cross both planes, cross in reverse, lie on one plane, miss on the far side.
    edges = np.array([[(0, 0, z), (10, 20, end)]
                      for z, end in ((-10, 10), (10, -10), (5, 5), (9, 7))], dtype=float)
    expected = [[(2.5, 5, -5), (7.5, 15, 5)], [(2.5, 5, 5), (7.5, 15, -5)],
                [(0, 0, 5), (10, 20, 5)]]
    np.testing.assert_allclose(clip_edges(edges, 2, -5, 5), expected)

    path = ROOT / "examples/gped/relay-gp2.gped"
    h = Studio(load(path), path)
    h.show_all()
    h.resize(1440, 900)
    h.workspace.layout("Four")
    pump()
    report = {}
    for game in ("gp2", "gp1"):
        if game == "gp1":
            path = ROOT / "examples/gped/relay-gp1.gped"
            h.install(load(path), path)
            pump()
        assert not h.perspective.get_error() and not h.perspective.failure
        h.select("relay")
        views = h.elevations
        for view in views.values():
            view.fit()
            assert view.get_mapped() and view.zoom < .001
        pump()
        win = h.get_window()
        shot = Gdk.pixbuf_get_from_window(win, 0, 0, win.get_width(), win.get_height())
        shot.savev(str(output / f"relay-{game}-four.png"), "png", [], [])
        stats = {}
        for name, view in views.items():
            whole = terrain_pixels(view)
            with_terrain = pixels(view)
            h.layer_eye["Terrain"].set_active(False)
            without = pixels(view)
            h.layer_eye["Terrain"].set_active(True)
            changed = np.any(with_terrain != without, axis=2)
            assert np.count_nonzero(changed & (whole > 64)) > 1000, (name, game)
            assert np.count_nonzero((whole > 64).any(axis=1)) > 12
            samples = []
            for _ in range(5):
                before = time.perf_counter()
                pixels(view)
                samples.append((time.perf_counter() - before) * 1000)
            original = view.centre
            view.centre = (original[0] + 13 / view.zoom, original[1] - 7 / view.zoom)
            moved = terrain_pixels(view)
            view.terrain_images.clear()
            rebuilt = terrain_pixels(view)
            # Cairo may quantise a viewport-edge join differently by one step.
            assert np.abs(moved.astype(int) - rebuilt).max() <= 1
            view.centre = original
            h.workspace.controls[name].set_active(1)
            sliced = terrain_pixels(view)
            assert 0 < np.count_nonzero(sliced) < np.count_nonzero(whole)
            h.workspace.controls[name].set_active(0)
            assert np.array_equal(whole, terrain_pixels(view))
            stats[name] = {"all_pixels": int(np.count_nonzero(whole)),
                           "sliced_pixels": int(np.count_nonzero(sliced)),
                           "warm_ms": round(statistics.median(samples), 2)}
        report[game] = stats

        relay = h.scene["relay"]
        reg, index = location(h.regions, relay["x"], relay["z"])
        assert reg == h.region_id
        cx, cz = block_centre(h.region(), index)
        tile, turn, level = cell_value(h.k, h.p, reg, index, h.regions)
        h.paint_scale = 0
        h.set_tool("Paint")
        for name, view in views.items():
            h.workspace.controls[name].set_active(1)
            view.frame(relay)
        baseline = {name: terrain_pixels(v) for name, v in views.items()}
        h.brush, h.turn, h.rise = tile, (turn + 1) % 4, min(level + 4, 31)
        h.place(cx, cz)
        assert len(h.history) == 1
        for name, v in views.items():
            assert np.count_nonzero(baseline[name] != terrain_pixels(v)) > 100, (name, game, "paint")
        h.undo(False)
        for name, v in views.items():
            assert np.array_equal(baseline[name], terrain_pixels(v)), (name, game, "undo")
        # Repaint the medium block under the tower with its original model raised.
        x, z = relay["x"], relay["z"]
        m, _ = detail_index(h.k, h.p, reg, index, x, z, h.regions)
        offset = u32(h.k.grid, 0x18) + 32 * tile + 2 * m
        h.paint_scale, h.medium = 1, h.k.grid[offset]
        h.turn, h.rise = h.k.grid[offset + 1] & 3, 12
        h.place(x, z)
        assert len(h.history) == 1 and f"m/{m}" in h.p["details"][f"{reg}/{index}"]
        for name, v in views.items():
            assert np.count_nonzero(baseline[name] != terrain_pixels(v)) > 10, (name, game, "detail")
        h.undo(False)
        for name, v in views.items():
            assert np.array_equal(baseline[name], terrain_pixels(v)), (name, game, "detail undo")
            h.workspace.controls[name].set_active(0)
        h.set_tool("Select")
    print(json.dumps(report), flush=True)
    (output / "geometry.json").write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    dest = parser.parse_args().output.resolve()
    dest.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="gped-world-") as private:
        for key in ("CONFIG", "STATE", "CACHE", "DATA"):
            os.environ["XDG_" + key + "_HOME"] = str(Path(private) / key.lower())
        check(dest)
