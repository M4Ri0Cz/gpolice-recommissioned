#!/usr/bin/python3
"""Benchmark GPed elevation interactions and compare frames against a previous editor."""
import argparse
from copy import deepcopy
import ctypes
import json
import os
from pathlib import Path
import statistics
import sys
import tempfile
import time
from types import SimpleNamespace
from unittest.mock import patch

import cairo
import gi
import numpy as np
from PIL import Image

gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
from gi.repository import Gdk, GLib

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--output", type=Path, required=True)
parser.add_argument("--reference", type=Path, help="output from running this script against the baseline")
parser.add_argument("--editor-root", type=Path, default=Path(__file__).resolve().parents[1],
                    help="gp2 directory containing the editor to run")
args = parser.parse_args()
root = args.editor_root.resolve()
out = args.output.resolve()
out.mkdir(parents=True, exist_ok=False)
sys.path[:0] = [str(root / "editor"), str(root)]
from project import load
import perspective
from window import Studio


def pump(seconds):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        GLib.MainContext.default().iteration(False)
        time.sleep(.001)


def wheel(view, direction):
    event = Gdk.Event.new(Gdk.EventType.SCROLL)
    event.window = view.get_window()
    event.set_device(view.get_display().get_default_seat().get_pointer())
    event.x = view.get_allocated_width() * .57
    event.y = view.get_allocated_height() * .45
    event.direction = direction
    view.event(event)


def scroll_latency(view):
    """Wait for the specific elevation to draw, then for GTK to finish painting."""
    clock = view.get_frame_clock()
    state = {"drawn": False, "painted": False}
    def drawn(*_):
        state["drawn"] = True
        return False
    def painted(*_):
        state["painted"] = state["drawn"]
    draw_id = view.connect_after("draw", drawn)
    paint_id = clock.connect("after-paint", painted)
    samples = []
    try:
        for direction in (Gdk.ScrollDirection.UP, Gdk.ScrollDirection.UP, Gdk.ScrollDirection.UP,
                          Gdk.ScrollDirection.DOWN, Gdk.ScrollDirection.DOWN, Gdk.ScrollDirection.DOWN):
            state.update(drawn=False, painted=False)
            start = time.monotonic()
            wheel(view, direction)
            while not state["painted"]:
                assert time.monotonic() - start < 10, "No elevation paint after scrolling"
                GLib.MainContext.default().iteration(True)
            samples.append(round((time.monotonic() - start)*1000, 3))
    finally:
        view.disconnect(draw_id)
        clock.disconnect(paint_id)
    return samples


def check():
    timings, frames, idle = {}, {}, {}

    def record(name, image):
        image.save(out / name)
        if args.reference:
            with Image.open(args.reference / name) as previous:
                a = np.asarray(image.convert("RGB"), dtype=np.int16)
                b = np.asarray(previous.convert("RGB"), dtype=np.int16)
                assert a.shape == b.shape, (name, a.shape, b.shape)
                delta = int(np.abs(a - b).max())
                assert delta <= 1, (name, delta)
                frames[name] = delta

    for example in ("relay-gp2", "relay-gp1", "orbital-formation"):
        path = root / "examples/gped" / (example + ".gped")
        if example == "relay-gp2":
            h = Studio(load(path), path)
            h.show_all()
            h.resize(1440, 900)
            h.workspace.layout("Four")
        else:
            h.install(load(path), path)
        pump(.4)
        cam = h.perspective
        assert not cam.failure and not cam.get_error()
        count = 0
        paint = cam.paint
        def counted(*args):
            nonlocal count
            count += 1
            return paint(*args)
        with patch.object(cam, "paint", counted):
            pump(1.5)
        idle[example] = count
        # The same material clocks must produce the same textured image after
        # reducing unattended 3D redraws in the four-pane workspace.
        cam.make_current()
        cam.attach_buffers()
        w = cam.get_allocated_width() * cam.get_scale_factor()
        hgt = cam.get_allocated_height() * cam.get_scale_factor()
        for i, elapsed in enumerate((.02, .10, .31, .56)):
            with patch.object(perspective, "time", SimpleNamespace(monotonic=lambda: cam.started + elapsed)):
                cam.paint()
            rgba = np.empty((hgt, w, 4), dtype=np.uint8)
            cam.gl.ReadPixels(0, 0, w, hgt, 0x1908, 0x1401, ctypes.c_void_p(rgba.ctypes.data))
            record(f"{example}-3d-{i}.png", Image.fromarray(rgba[::-1]))

        for label, view in h.elevations.items():
            view.fit()
            centre, zoom = view.centre, view.zoom
            width, height, scale = view.get_allocated_width(), view.get_allocated_height(), view.get_scale_factor()
            surface = cairo.ImageSurface(cairo.FORMAT_RGB24, width*scale, height*scale)
            surface.set_device_scale(scale, scale)
            cr = cairo.Context(surface)
            index = 0
            def frame(action, shift=0, factor=1., band=0):
                nonlocal index
                view.centre = (centre[0]+shift/zoom, centre[1]+shift*.125/zoom)
                view.zoom = zoom * factor
                view.slice_width = band
                start = time.perf_counter()
                view.draw(view, cr)
                surface.flush()
                timings.setdefault(f"{example}/{label}/{action}", []).append(round((time.perf_counter()-start)*1000, 3))
                image = Image.frombytes("RGB", (surface.get_width(), surface.get_height()),
                                        bytes(surface.get_data()), "raw", "BGRX" if sys.byteorder == "little" else "XRGB",
                                        surface.get_stride())
                record(f"{example}-{label}-{index:02}.png", image)
                index += 1
            for _ in range(3):
                frame("warm")
            for shift in (32, 64, 96, 160, 192, 240, 384, 0):
                frame("pan", shift)
            for shift in (.25, 2.75, 11.5, 23.25):
                frame("fractional pan", shift)
            for power in (1, 2, 3, 4, 3, 2, 1, 0):
                frame("zoom", 11.5, 1.23**power)
            for band in (8192, 32768, 131072, 0, 8192, 0):
                frame("slice", 11.5, band=band)
            for index_edit in range(3):
                h.p = deepcopy(h.p)
                h.p["briefing"] = f"Test edit {index_edit}"
                frame("non-terrain edit", 11.5)
            view.fit()
            pump(.1)
            timings[f"{example}/{label}/GTK scroll to paint"] = scroll_latency(view)
    report = {"milliseconds": timings, "3d_paints_in_1.5s": idle, "max_channel_delta": frames}
    (out / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Median ms", {k: round(statistics.median(v), 1) for k, v in timings.items()}, flush=True)
    print("Idle 3D paints", idle, "compared frames", len(frames), "largest difference", max(frames.values(), default=None))


with tempfile.TemporaryDirectory(prefix="gped-benchmark-") as private:
    for key in ("CONFIG", "STATE", "CACHE", "DATA"):
        os.environ["XDG_" + key + "_HOME"] = str(Path(private) / key.lower())
    check()
