#!/usr/bin/python3
"""Check the GTK workspace on a private display with the PC and PAL libraries configured."""
import argparse
import json
import os
from pathlib import Path
import statistics
import sys
import time
import tempfile

import gi
gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
from gi.repository import Gdk, GLib, Gtk
import cairo
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "editor"), str(ROOT)]
from elevation import oriented_edges, shape_for
from project import load
from window import Studio
import display_style as ui


def pump(delay=.18):
    until = time.monotonic() + delay
    while time.monotonic() < until:
        GLib.MainContext.default().iteration(False)
        time.sleep(.002)


def coords(host, key):
    return tuple(host.scene[key][axis] for axis in "xyz")


def drag(host, view, start, end, cancel=False):
    for kind, xy in ((Gdk.EventType.BUTTON_PRESS, start), (Gdk.EventType.MOTION_NOTIFY, end),
                     (Gdk.EventType.BUTTON_RELEASE, end)):
        event = Gdk.Event.new(kind)
        event.window = view.get_window()
        event.set_device(view.get_display().get_default_seat().get_pointer())
        event.x, event.y = xy
        if kind != Gdk.EventType.MOTION_NOTIFY:
            event.button = 1
        if cancel and kind == Gdk.EventType.BUTTON_RELEASE:
            escape = Gdk.Event.new(Gdk.EventType.KEY_PRESS)
            escape.keyval = Gdk.KEY_Escape
            host.key(host, escape)
        view.event(event)


def run(out):
    first = ROOT / "examples/gped/gate-watch.gped"
    h = Studio(load(first), first)
    ws = h.workspace
    errors = []
    h.error = lambda exc: errors.append(str(exc))
    h.show_all()
    ui.apply("100%")
    h.resize(1366, 720)
    pump(.7)

    def picture(name):
        pump(.4)
        win = h.get_window()
        image = Gdk.pixbuf_get_from_window(win, 0, 0, win.get_width(), win.get_height())
        if image:
            image.savev(str(out / (name + ".png")), "png", [], [])

    header = h.get_titlebar()
    title = h.map_title
    assert header.get_custom_title() == title and title.get_text() == h.p["title"]
    for width in (840, 1366):
        h.resize(width, 720)
        pump(.4)
        x, _ = title.translate_coordinates(header, 0, 0)
        assert abs(2 * x + title.get_allocated_width() - header.get_allocated_width()) <= 2

    h.region_choice.set_active(1)
    h.select("beacon")
    assert ws.mode=="Four" and ws.active=="plan"
    pump(.7)
    h.focus()
    ws.activate("front", True)
    pump()
    assert all(v.get_mapped() for v in ws.views.values())
    for row in ws.rows:
        assert .45 <= row.get_child1().get_allocated_width()/row.get_allocated_width() <= .55
    assert h.selection == ("beacon",) and h.p == h.saved and not h.history
    picture("gate-watch-four")
    front, side = h.elevations["front"], h.elevations["side"]
    mast, lamp = coords(h, "relay"), coords(h, "beacon")
    assert (mast[0], mast[2]) == (lamp[0], lamp[2]) and lamp[1] - mast[1] == 13000
    lib, rid = shape_for(h.k, h.scene["relay"])
    edges = oriented_edges(lib, rid, False, 16384, 0, 0)
    unrotated = oriented_edges(lib, rid, False, 0, 0, 0)
    assert np.allclose(edges[:,:,0], unrotated[:,:,2]) and np.allclose(edges[:,:,2], -unrotated[:,:,0])
    report = {"mast_edges":len(edges), "initial_lamp":lamp}
    h.axis.set_active(2)
    at = front.screen(lamp[0], lamp[1])
    target = front.screen(lamp[0]+8192, 16384)
    drag(h, front, at, target)
    assert coords(h, "beacon") == (lamp[0], 16384, lamp[2]) and len(h.history) == 1
    assert title.get_text() == h.p["title"] + "  •"
    report["front_y_only"] = coords(h, "beacon")
    h.undo(False)
    assert coords(h, "beacon") == lamp
    h.undo(True)
    assert coords(h, "beacon")[1] == 16384
    h.undo(False)

    ws.activate("side", True)
    h.select_many(["relay", "beacon"])
    at = side.screen(lamp[2], lamp[1])
    target = side.screen(2453504, 18432)
    drag(h, side, at, target)
    after = coords(h, "beacon")
    assert after == (lamp[0], 18432, 2453504), after
    assert coords(h, "relay") == (mast[0], mast[1]+after[1]-lamp[1], mast[2]+after[2]-lamp[2])
    assert len(h.history) == 1 and h.selection == ("relay", "beacon")
    report["side_group"] = {k:coords(h,k) for k in h.selection}
    h.path = out / "edited.gped"
    assert h.save()
    assert title.get_text() == h.p["title"]
    assert tuple(load(h.path)["lamps"]["beacon"][axis] for axis in "xyz") == after
    h.undo(False)
    assert coords(h, "relay") == mast and coords(h, "beacon") == lamp
    h.select("beacon")
    h.snap = 0
    drag(h, side, at, (at[0]+18, at[1]-12), cancel=True)
    assert coords(h, "beacon") == lamp and not h.history
    drag(h, side, at, side.screen(lamp[2]+1234,lamp[1]+567))
    assert coords(h,"beacon") == (lamp[0],lamp[1]+567,lamp[2]+1234)
    h.undo(False)
    h.layer_toggle("Lamps", True, True)
    drag(h, side, at, (at[0]+24, at[1]-12))
    assert coords(h, "beacon") == lamp and not h.history
    h.layer_eye["Lamps"].set_active(False)
    assert "beacon" not in dict(side.objects())
    h.layer_eye["Lamps"].set_active(True)
    h.layer_toggle("Lamps", False, True)
    h.select("beacon")
    all_depths = len(front.objects())
    ws.controls["front"].set_active(1)
    assert 0 < len(front.objects()) < all_depths
    ws.controls["front"].set_active(0)
    camera = (side.centre, side.zoom)
    ws.maximise("side")
    pump()
    assert side.get_mapped() and not front.get_mapped()
    ws.maximise()
    pump()
    assert (side.centre, side.zoom) == camera
    ws.panel("Properties")
    pump()
    ws.toggle_pin()
    pump()
    assert ws.dock.get_visible() and ws.props.get_allocated_height()>=ws.dock.get_allocated_height()-1
    h.resize(1000,660)
    pump(.7)
    assert not ws.dock.get_visible() and ws.panels["Properties"].get_visible(), h.get_size()
    ws.hide_panel(ws.panels["Properties"])
    ws.layout("Pair")
    pump()
    assert set(k for k,v in ws.views.items() if v.get_mapped()) == {"side","front"}
    h.resize(1366,720)
    ws.layout("Four")
    for filename, key in (("relay-gp1", "survey"), ("orbital-formation", "sector1_part3")):
        p = ROOT / f"examples/gped/{filename}.gped"
        h.install(load(p),p)
        h.select(key)
        h.focus()
        pump(.6)
        assert not h.perspective.failure and not h.perspective.get_error()
        obj=h.scene[key]
        assert key in dict(front.objects()) and front.screen(obj["x"],obj["y"]) == (front.get_allocated_width()/2,front.get_allocated_height()/2)
        if filename == "orbital-formation":
            shapes=oriented_edges(h.k,obj["resource"],True,obj["yaw"],obj["pitch"],obj["roll"])
            assert len(shapes)>0 and np.isfinite(shapes).all()
            report["compound_edges"]=len(shapes)
            assert not h.tools["Paint"].get_sensitive()
        picture(filename)
    timings = {}
    for name,v in h.elevations.items():
        target=cairo.ImageSurface(cairo.FORMAT_RGB24,v.get_allocated_width(),v.get_allocated_height())
        cr=cairo.Context(target)
        samples=[]
        for _ in range(9):
            before=time.perf_counter()
            v.draw(v,cr)
            samples.append(1000*(time.perf_counter()-before))
        timings[name]=round(statistics.median(samples[1:]),2)
    report["warm_cpu_draw_ms_orbital"]=timings
    assert not errors, errors
    ws.save()
    # Close and reopen normal windows with the same private profile.
    ws.layout("Pair")
    ws.show_view("side")
    pump()
    row=ws.rows[1]
    row.set_position(round(row.get_allocated_width()*.62))
    ws.remember_split(row)
    ws.maximise("side")
    GLib.timeout_add(10,h.close)
    Gtk.main()
    reopened=Studio(load(first),first)
    reopened.show_all()
    pump()
    restored=reopened.workspace
    assert (restored.mode,restored.active)==("Single","side")
    restored.maximise()
    pump()
    assert restored.mode=="Pair"
    row=restored.rows[1]
    assert abs(row.get_position()/row.get_allocated_width()-.62)<.01
    GLib.timeout_add(10,reopened.close)
    Gtk.main()
    again=Studio(load(first),first)
    assert (again.workspace.mode,again.workspace.active)==("Pair","side")
    report["restored_layout"]="Single/Side, then Pair/Side at 62%"

    report["backend"]=Gdk.Display.get_default().__class__.__name__
    (out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report),flush=True)


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    dest=parser.parse_args().output.resolve()
    dest.mkdir(parents=True,exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="gped-workspace-") as private:
        for name in ("CONFIG","STATE","CACHE","DATA"):
            os.environ["XDG_"+name+"_HOME"]=str(Path(private)/name.lower())
        run(dest)
