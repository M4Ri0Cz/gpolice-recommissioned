#!/usr/bin/python3
"""Read-only application audit via isolated Qt trials. Invoke through gped-tools-private.sh."""
from copy import deepcopy
import json
import math
import os
from pathlib import Path
from statistics import median
import sys
from time import perf_counter as clock, sleep

home = Path.home()
if (home.parent.name != ".local" or not home.name.startswith("tools.")
        or not (os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"))
        or os.getenv("SDL_AUDIODRIVER") != "dummy"
        or Path(os.environ["XDG_CONFIG_HOME"]).parent != home
        or Path(os.environ["WOJ_CONFIG"]).parent.parent != home):
    sys.exit("Use the isolated runner")
from PySide6 import __version__
from PySide6.QtCore import Qt, QPoint, QPointF, QEvent, QTimer, qVersion
from PySide6.QtGui import QMouseEvent, QWheelEvent, QAccessible
from PySide6.QtWidgets import (QApplication, QToolBar, QToolButton, QAbstractButton,
                               QSpinBox, QDialogButtonBox, QMenu)
from media import ROOT
assert ROOT == home / "gp2"
from qt_studio import Studio
from project import load
from qt_blocks import BINDINGS
from recovery import available
import numpy as np

def fatal(*args):
    import traceback
    traceback.print_exception(*args)
    os._exit(2)

sys.excepthook = fatal
paints = {}
class Audit(QApplication):
    def notify(self, obj, event):
        result = super().notify(obj,event)
        if event.type() == QEvent.Paint and hasattr(obj,"view_key"):
            paints[obj] = clock()
        return result

app = Audit(["GPed"])
app.setQuitOnLastWindowClosed(False)
maps = ROOT / "examples/gped"
cases = {"gate-watch":"beacon", "relay-shift":"approach",
         "outer-beacon":"beacon", "motorway-workshop":"player"}

def dump(name, obj):
    s = json.dumps(obj, ensure_ascii=False, indent=2, default=lambda x: x.item())
    assert str(home) not in s and "/home/" not in s
    (home / (name + ".json")).write_text(s + "\n", encoding="utf-8")

def pump(n=3):
    for _ in range(n):
        app.processEvents()

def wait(predicate, timeout=90):
    end = clock() + timeout
    while not predicate():
        assert clock() < end, "Timed out"
        pump(1)
        sleep(.002)

def elapsed(t):
    return round((clock()-t)*1000, 3)

def open_map(name, width=1366, height=768):
    path = maps / (name + ".gped")
    window = Studio(load(path),path)
    window.resize(width, height)
    window.show()
    window.activateWindow()
    pump(8)
    if window.perspective.isVisible():
        assert window.perspective.isValid() and window.perspective.preview and not window.perspective.failure
    assert all(not window.views[k].drawing_error for k in ("plan","front","side") if window.views[k].isVisible())
    return window

def screenshot(widget, name):
    assert widget.grab().save(str(home / (name + ".png")))

def size(widget):
    return [widget.width(), widget.height()]

def short(widget):
    return not widget.isVisible() or not widget.visibleRegion().contains(widget.rect().center())

def layout():
    w = open_map("relay-shift")
    print(__version__,qVersion(),w.devicePixelRatioF(),size(w.screen().availableGeometry()))
    lower = next(b for b in w.central.findChildren(QToolBar))
    rows = []
    for theme in ("Graphite", "System"):
        for scale in ("Auto","100","125","150","175","200"):
            w.prefs.setValue("appearance",theme)
            w.prefs.setValue("scale",scale)
            w.apply_style()
            for x,y in ((520,375),(1024,700),(1366,768),(1920,1080)):
                w.resize(x,y)
                w.default_layout()
                pump(5)
                for mode,k in (("Four","plan"),("Pair","front"),("Pair","plan"),("Single","plan"),("Single","3d")):
                    w.show_views(mode,k)
                    pump(4)
                    keys = w.visible_keys()
                    assert set(keys)=={k for k,v in w.views.items() if v.isVisible()}
                    def overflow(bar):
                        return [a.text() or getattr(bar.widgetForAction(a),"accessibleName",lambda:"")()
                                or getattr(bar.widgetForAction(a),"text",lambda:"")()
                                for a in bar.actions() if not a.isSeparator() and short(bar.widgetForAction(a))]
                    def clipped(b):
                        return b.fontMetrics().horizontalAdvance(b.text()) > b.width()-6
                    row = dict(theme=theme,scale=scale,request=[x,y],actual=size(w),mode=mode,active=k,
                               panes={k:size(w.views[k]) for k in keys},rail=w.rail.width(),
                               properties=w.props.width() if w.props.isVisible() else 0,
                               top=overflow(w.toolbar),lower=overflow(lower),
                               railScroll=w.rail.verticalScrollBar().maximum(),
                               railX=w.rail.horizontalScrollBar().maximum(),
                               labels=[b.text() for b in [*w.faces.values(),*(w.view_titles[k] for k in keys)]
                                       if (not isinstance(b,QToolButton) or b.toolButtonStyle()!=Qt.ToolButtonIconOnly) and clipped(b)],
                               header=[k for k in keys if short(w.full_buttons[list(w.views).index(k)])],
                               menu=[a.text() for a in w.menuBar().actions() if not w.menuBar().rect().contains(w.menuBar().actionGeometry(a))],
                               value=[b.accessibleName() for b in (w.axis,w.snaps,*w.depths.values()) if not short(b)
                                      and b.fontMetrics().horizontalAdvance(b.currentText())>b.width()-22])
                    row["playDirect"] = not short(w.toolbar.widgetForAction(w.play_action))
                    row["faces"] = [name for name,b in w.toolbar.faces.items() if not short(b)]
                    row["more"] = [a.text() for a in w.toolbar.more.actions()]
                    if "3d" in keys:
                        row["camera"] = [not short(w.camera.selector), w.camera.info.width(),
                                         w.camera.selector.accessibleName()]
                        assert row["camera"][0] and row["camera"][2], row
                    assert row["playDirect"], row
                    for name in ("New","Open…","Save","Undo","Redo","Fit active view",
                                 "Frame selection","Mission script","Check"):
                        if name not in row["faces"]:
                            assert "More" in row["faces"] and w.commands[name] in w.toolbar.more.actions(),row
                    for title,group in (("Layout",("Single","Pair","Four")),
                                        ("Panels",("Scene","Layers","Properties"))):
                        for name in group:
                            if name not in row["faces"] and title not in row["faces"]:
                                assert "More" in row["faces"] and w.commands[name] in w.toolbar.more.actions(),row
                    if "Browse" not in row["faces"]:
                        assert "More" in row["faces"] and w.commands["Terrain blocks"] in w.toolbar.more.actions(),row
                    if w.menuBar().isHidden():
                        assert w.toolbar.menubar.menuAction() in w.toolbar.more.actions()
                    rows.append(row)
                    if (theme=="Graphite" and mode=="Four" and scale in ("100","200")) or (
                            theme=="System" and x==1024 and mode=="Pair" and k=="front" and scale=="150"):
                        screenshot(w, f"{theme}-{scale}-{x}-{mode}")
                    if mode=="Four" and x==520 and theme=="Graphite":
                        print(scale, row)
                dump("layout",rows)
    assert not w.dirty()
    w.close()
    print("layout rows",len(rows))

def menu_state(w):
    def walk(menu):
        return {a.text().lstrip("&"): walk(a.menu()) if a.menu() else
                [a.shortcut().toString(),a.isEnabled(),a.isChecked() if a.isCheckable() else None]
                for a in menu.actions() if not a.isSeparator()}
    return dict(menu=walk(w.menuBar()),registered=list(w.commands),
                toolbar=[b.text() for b in w.toolbar.faces.values() if not short(b)],
                overflow=[a.text() for a in w.toolbar.more.actions()],
                blocks={name:w.commands[name].shortcut().toString() for name in BINDINGS},
                ids={a.objectName():[a.text(),a.shortcutContext().name,a.property("reason")] for a in w.commands.values()},
                rail={k:[v.isEnabled(),v.isChecked()] for k,v in w.faces.items()},
                axes=w.axis.currentText(), mode=w.mode, active=w.active,
                lower={k:getattr(w,k).isEnabled() for k in ("snaps","axis","grid","labels","flight_fog")},
                docks={k:[v.isVisible(),v.widget().isEnabled()] for k,v in w.docks.items()})

def inventory():
    import map_library
    w=open_map("relay-shift")
    data={"fresh":menu_state(w)}
    assert not map_library.prepare()
    paths=list(sorted(maps.glob("*.gped")))
    for game in ("gp1","gp2"):
        for item in map_library.stock_entries(game):
            paths.append(map_library.maps_path(game)/(item[2]+".gped"))
    print(len(paths),"projects")
    groups={}
    for i,path in enumerate(paths):
        sample=load(path)
        kind=(str(sample["version"])+" "+str(sample.get("environment",sample.get("game","")))
              +" "+sample["logic"]+" "+("campaign" if i>=10 else "example"))
        w.add_document(sample,path)
        kind+=" "+w.k.game+(" urban" if w.regions else " orbital")
        state=menu_state(w)
        entry=groups.setdefault(kind,{"count":0,"state":state})
        entry["count"]+=1
        if entry["state"]!=state: print("state variation", kind, i)
        if w.current: w.close_document(w.current)
    data["projects"]=groups
    print([(k,v["count"]) for k,v in groups.items()])
    for key in ("plan","side","front","3d"):
        w.show_views("Four",key)
        data[key]=menu_state(w)
    data["names"]=[]
    for b in [*w.faces.values(),*w.view_titles.values(),*w.depths.values(),*w.full_buttons,
              w.axis,w.snaps,w.grid,w.labels,w.flight_fog,w.scope_button,w.camera.selector,*w.toolbar.faces.values()]:
        interface=QAccessible.queryAccessibleInterface(b)
        data["names"].append([interface.text(QAccessible.Name) if interface else "",b.toolTip(),
                              b.focusPolicy().name,size(b)])
    dump("inventory",data)
    w.close()
    print("Inventory complete")


from PySide6.QtGui import QKeyEvent
L,M,R = Qt.LeftButton,Qt.MiddleButton,Qt.RightButton
def mouse(v,kind,pos,button=Qt.NoButton,held=Qt.NoButton,mod=Qt.NoModifier):
    p=QPointF(*pos)
    app.sendEvent(v,QMouseEvent(kind,p,v.mapToGlobal(p),button,held,mod))

def click(v,pos=None):
    if pos is None: pos=v.rect().center().toTuple()
    mouse(v,QEvent.MouseButtonPress,pos,L,L)
    mouse(v,QEvent.MouseButtonRelease,pos,L)

def key(v,code,mod=Qt.NoModifier):
    for kind in (QEvent.KeyPress,QEvent.KeyRelease):
        app.sendEvent(v,QKeyEvent(kind,code,mod))

def wheel(v,p,ticks=120,pixels=0):
    pos=QPointF(*p)
    app.sendEvent(v,QWheelEvent(pos,v.mapToGlobal(pos),QPoint(0,pixels),QPoint(0,ticks),
                  Qt.NoButton,Qt.NoModifier,Qt.ScrollUpdate,False))

def centre(v):
    return v.rect().center().toTuple()

def btn(w,name):
    return next(b for b in w.findChildren(QAbstractButton) if b.text()==name and b.isVisible())

def state(w):
    c=w.perspective
    return [w.mode,w.active,w.selected,*c.eye,c.yaw,c.pitch,w.map.cx,w.map.cz,w.map.zoom,
            *[(tuple(v.centre),v.zoom) for v in w.elevations.values()]]

def age(w):
    # Exercise persisted state in a synthetic profile, leaving a reproducible starting layout.
    for i in range(12):
        w.show_views("Pair","side")
        w.panel("Scene")
        w.docks["Scene"].setFloating(True)
        w.save_layout("layouts/Session"+str(i))
        w.default_layout()
        w.restore_layout("layouts/Session"+str(i))
        assert w.docks["Scene"].isFloating() and w.mode=="Pair"
        w.default_layout()
    w.show_views("Four","plan")
    w.rows[0].setSizes([420,580])
    w.rows[1].setSizes([570,430])
    w.save_layout("layouts/Benchmark")
    w.prefs.setValue("shortcuts/Next viewport","Ctrl+Tab")
    w.save_layout("last")
    w.close()
    pump()

def distribution(a):
    return [median(a),sorted(a)[math.ceil(.95*len(a))-1],max(a)]

def motion(w, active=False):
    # Mark completion of the target paint, then wait for the composite swap in Four.
    paints.clear()
    swaps=[]
    c=w.perspective
    def swapped(): swaps.append(clock())
    c.frameSwapped.connect(swapped)
    out={}
    try:
        for name,v in w.views.items():
            w.show_views("Four",name)
            w.focus()
            pump(6)
            print("trace",name)
            p=centre(v)
            series=[]
            lead = max(4, QApplication.startDragDistance()) if active else 0
            t = clock()
            mouse(v,QEvent.MouseButtonPress,p,R,R)
            press_ms = elapsed(t)
            start=c.yaw if name=="3d" else v.world(*p)
            for i in range(31):
                point=(p[0]+i+1+lead,p[1]+(i+1)//2)
                t=clock()
                mouse(v,QEvent.MouseMove,point,held=R)
                wait(lambda: paints.get(v,0)>=t and swaps and swaps[-1]>=paints[v],4)
                series.append(round((next(x for x in swaps if x>=paints[v])-t)*1000,3))
            mouse(v,QEvent.MouseButtonRelease,point,R)
            if name=="3d":
                delta=round(c.yaw-start,6)
                assert abs(delta-.006*(31+lead))<1e-6
                prior=c.eye.copy()
            else:
                delta=[a-b for a,b in zip(v.world(*p),start)]
                prior=v.zoom
            t=clock()
            wheel(v,p)
            wait(lambda: paints.get(v,0)>=t and swaps and swaps[-1]>=paints[v],4)
            cold=round((next(x for x in swaps if x>=paints[v])-t)*1000,3)
            factor=round(float(np.linalg.norm(c.eye-prior)*16384 if name=="3d" else v.zoom/prior),6)
            if active and name == "3d":
                assert abs(factor-np.linalg.norm(w.camera.nav.pivot-prior)*16384/6) < .001
            else:
                assert factor==(16384 if name=="3d" else 1.23)
            out[name]=dict(press_ms=press_ms,first=series[0],warm=series[1:],summary=distribution(series[1:]),
                           displacement=delta,wheel=factor,wheel_ms=cold)
    finally:
        print("painted", [k.view_key for k in paints], len(swaps))
        c.frameSwapped.disconnect(swapped)
    return out

def workshop():
    """Profile warm Legacy look with and without camera guides, reversing order."""
    import qt_views
    original = qt_views.raster
    draws = 0
    def counted(*args):
        nonlocal draws
        draws += 1
        return original(*args)
    qt_views.raster = counted
    try:
        profile_guides(lambda: draws)
    finally:
        qt_views.raster = original


def profile_guides(count):
    w = open_map("motorway-workshop")
    w.camera.configure("GPed Legacy", w.camera.read("GPed Legacy"))
    w.show_views("Four", "3d")
    c = w.perspective
    swaps = []
    def swapped():
        swaps.append(clock())
    c.frameSwapped.connect(swapped)
    rows = []
    for show in (True, False, False, True):
        w.camera.show = show
        w.focus()
        pump(6)
        p = centre(c)
        mouse(c, QEvent.MouseButtonPress, p, R, R)
        samples = []
        repaints = []
        rasters = []
        for i in range(61):
            start = count()
            q = (p[0]+i+12, p[1]+i//2)
            t = clock()
            mouse(c, QEvent.MouseMove, q, held=R)
            wait(lambda: paints.get(c, 0) >= t and swaps and swaps[-1] >= paints[c], 5)
            samples.append(round((next(s for s in swaps if s >= paints[c])-t)*1000, 3))
            rasters.append(count()-start)
            repaints.append(sum(paints.get(pane, 0) >= t for pane in (w.map, *w.elevations.values())))
        mouse(c, QEvent.MouseButtonRelease, q, R)
        rows.append(dict(guides=show, first=samples[0], warm=samples[1:],
                         summary=distribution(samples[1:]), orthographicPaints=sum(repaints[1:]),
                         mapRasters=sum(rasters[1:])))
        print(show, rows[-1]["summary"], sum(repaints[1:]), sum(rasters[1:]))
    c.frameSwapped.disconnect(swapped)
    assert not w.history and not w.dirty()
    dump("workshop", rows)
    w.close()


def pixels():
    """Freeze material time and capture the real GL surface after the same look drag."""
    from hashlib import sha256
    out = {}
    for name in cases:
        w = open_map(name)
        c = w.perspective
        c.timer.stop()
        c.clock_at = lambda now: 11100
        if name == "gate-watch":
            w.regions_box.setCurrentIndex(1)
        w.select(cases[name])
        w.focus()
        pump(6)
        p = centre(c)
        q = p[0]+31, p[1]+15
        mouse(c, QEvent.MouseButtonPress, p, R, R)
        mouse(c, QEvent.MouseMove, q, held=R)
        mouse(c, QEvent.MouseButtonRelease, q, R)
        pump(6)
        assert not c.failure and not w.history
        image = c.grabFramebuffer()
        assert not image.isNull() and image.save(str(home/(name+".png")))
        out[name] = [image.width(), image.height(), sha256(bytes(image.constBits())).hexdigest()]
        for pane in (w.map, *w.elevations.values()):
            # Capture the composed guide and background from the backing store.
            screen = w.screen()
            origin = pane.mapTo(w, QPoint(0, 0))
            capture = screen.grabWindow(w.winId(), origin.x(), origin.y(),
                                        pane.width(), pane.height()).toImage()
            assert not capture.isNull()
            key = name + "-" + pane.view_key
            assert capture.save(str(home/(key+".png")))
            out[key] = [capture.width(), capture.height(), sha256(bytes(capture.constBits())).hexdigest()]
        w.close()
        pump()
    dump("pixels", out)
    print(out)


def feedback():
    """Start each trace at the Qt threshold. All 30 warm moves change the pose."""
    results = {}
    for profile in ("fresh", "reused"):
        for name in cases:
            cfg = home/"config/gped"
            if cfg.exists():
                cfg.rename(home/(profile+"-"+name+"-prior"))
            if profile == "reused":
                age(open_map(name))
            t = clock()
            w = open_map(name)
            row = {"open": elapsed(t)}
            assert w.camera.nav.profile == "Balanced"
            if name == "gate-watch":
                w.regions_box.setCurrentIndex(1)
            w.select(cases[name])
            row["motion"] = motion(w, True)
            assert not w.history and not w.dirty() and w.recovery.folder is None
            results[profile+"/"+name] = row
            dump("feedback", results)
            w.close()
            pump(5)
    print("Eight Balanced traces passed")


def route(w,name):
    baseline=deepcopy(w.p)
    target=cases[name]
    results={}
    def step(label,fn,clicks=0,drags=0,commands=0):
        t=clock()
        fn()
        pump(4)
        results[label]=[elapsed(t),clicks,drags,commands]
    # Interaction counts below exclude fixture setup, including numeric inputs counted as one command.
    step("scene",lambda:click(w.toolbar.widgetForAction(w.docks["Scene"].toggleViewAction())),1)
    assert w.docks["Scene"].isVisible()
    if name=="gate-watch":
        step("region",lambda:w.regions_box.setCurrentIndex(1),commands=1)
    step("filter",lambda:w.search.setText(target),commands=1)
    row=next(w.scene_list.item(i) for i in range(w.scene_list.count()) if w.scene_list.item(i).data(Qt.UserRole)==target)
    step("pick",lambda:click(w.scene_list.viewport(),w.scene_list.visualItemRect(row).center().toTuple()),1)
    assert w.selected==target
    step("hideScene",lambda:click(w.toolbar.widgetForAction(w.docks["Scene"].toggleViewAction())),1)
    w.map.setFocus()
    step("frame",lambda:key(w.map,Qt.Key_F),commands=1)
    assert w.map.cx==w.scene[target]["x"] and w.map.cz==w.scene[target]["z"]
    assert w.props.isVisible()
    results["inspect"]={b.accessibleName():b.value() for b in w.props.widget().findChildren(QSpinBox)}
    v=w.elevations["front"]
    step("front",lambda:click(w.view_titles["front"]),1)
    step("axis",lambda:w.axis.setCurrentIndex(2),commands=1)
    p=centre(v)
    # A one-grid edit has to clear the platform click boundary. Keep the native
    # displacement and restore the old optical scale before measuring pan.
    old_zoom = v.zoom
    original_pixels = max(5, round(v.zoom*2048))
    pixels = max(original_pixels, QApplication.startDragDistance())
    v.zoom *= pixels/original_pixels
    results["dragScale"] = [old_zoom, v.zoom]
    end=(p[0],p[1]-pixels)
    def move():
        mouse(v,QEvent.MouseButtonPress,p,L,L)
        mouse(v,QEvent.MouseMove,end,held=L)
        pump()
        mouse(v,QEvent.MouseButtonRelease,end,L)
    step("drag",move,drags=1)
    v.zoom=old_zoom
    o=w.scene[target]
    results["moved"]=[o[k] for k in "xyz"]
    assert len(w.history)==1 and o["y"]!=results["inspect"]["Altitude"],(name,w.statusBar().currentMessage(),w.selected,p,end)
    step("undoMove",lambda:key(v,Qt.Key_Z,Qt.ControlModifier),commands=1)
    assert baseline==w.p and not w.history
    field=next(b for b in w.props.widget().findChildren(QSpinBox) if b.accessibleName()=="Altitude")
    desired=field.value()+2048
    step("numeric",lambda:field.setValue(desired),commands=1)
    step("apply",lambda:click(btn(w.props,"Apply properties")),1)
    assert w.scene[target]["y"]==desired and len(w.history)==1
    step("undoNumeric",lambda:click(w.toolbar.widgetForAction(w.undo_action)),1)
    assert w.p==baseline
    step("waypoint",lambda:click(w.tools["Waypoint"]),1)
    v=w.map
    p=centre(v)
    step("place",lambda:click(v,(p[0]+26,p[1])),1)
    assert len(w.p["objects"])==len(baseline["objects"])+1,w.statusBar().currentMessage()
    step("select",lambda:click(w.tools["Select"]),1)
    step("undoPlace",lambda:click(w.toolbar.widgetForAction(w.undo_action)),1)
    assert baseline==w.p and not w.dirty() and not w.history
    w.select(target)
    w.show_views("Four","plan")
    step("fit",lambda:key(w.map,Qt.Key_Home),commands=1)
    results["fitZoom"]=w.map.zoom
    step("reframe",lambda:key(w.map,Qt.Key_F),commands=1)
    results["frameZoom"]=w.map.zoom
    screenshot(w,name+"-frame")
    results["motion"]=motion(w)
    assert w.p==baseline and not w.dirty() and not w.history and not available()
    w.show_views("Four","plan")
    step("check",lambda:key(w.map,Qt.Key_F7),commands=1)
    assert w.statusBar().currentMessage().startswith("Check passed"),w.statusBar().currentMessage()
    before=state(w)
    pose=w.camera.snapshot()
    t=clock()
    key(w.map,Qt.Key_F5)
    assert w.process,w.statusBar().currentMessage()
    try:
        wait(lambda:not w.process or w.surface.window_id)
        results["embed"]=elapsed(t)
        wait(lambda:not w.process or w.debug.data)
        assert w.process and w.debug.data,w.statusBar().currentMessage()
        results["live"]=elapsed(t)
        results["play"]=menu_state(w)
        folder=w.run_dir
        assert (folder/"run/home/config/GPoliceWOJ.ini").is_file() and folder.is_relative_to(home)
        # XTest exercises the embedded client's grab on our private Xvfb.
        from Xlib import X,XK
        from Xlib.ext import xtest
        con=w.surface.connection
        win=w.surface.window_id
        win.set_input_focus(X.RevertToParent,X.CurrentTime)
        t=clock()
        for ev,sym in ((X.KeyPress,"Control_L"),(X.KeyPress,"Escape"),(X.KeyRelease,"Escape"),(X.KeyRelease,"Control_L")):
            xtest.fake_input(con,ev,con.keysym_to_keycode(XK.string_to_keysym(sym)))
        con.sync()
        wait(lambda:not w.process,8)
        pump(5)
        results["return"]=elapsed(t)
        results["restored"]=before==state(w) and pose==w.camera.snapshot()
        assert not w.perspective.keys and all(v.sequence is None for v in w.views.values())
        assert results["restored"] and not folder.exists() and w.p==baseline and not w.dirty() and not w.history
    finally:
        w.stop()
    return results

def benchmark():
    data={}
    for profile in ("fresh","reused"):
        for name in cases:
            cfg=home/"config/gped"
            if cfg.exists():cfg.rename(home/(profile+"-"+name+"-prior"))
            if profile=="reused":
                age(open_map(name))
            t=clock()
            w=open_map(name)
            ms=elapsed(t)
            # Compare the old fixed wheel and framing like-for-like. The independent
            # camera route exercises the actual fresh defaults and transformed bounds.
            assert w.camera.nav.profile == "Balanced"
            w.camera.configure("GPed Legacy", w.camera.read("GPed Legacy"))
            print(profile,name,w.layout_spec(),ms)
            row=route(w,name)
            row["open"]=ms
            print(row["embed"],row["live"],row["return"],row["restored"],row["moved"])
            data[profile+"/"+name]=row
            dump("benchmark",data)
            w.close()
            pump(6)
    print("All eight trials completed")


def gestures():
    from unittest.mock import patch
    import perspective
    w=open_map("relay-shift")
    baseline=deepcopy(w.p)
    c=w.perspective
    w.show_views("Four","3d")
    c.timer.stop()
    out={"injected":{},"risk":{}}
    for rate in (30,60,144):
        for label,buttons in (("W","w"),("WD","wd"),("E","e"),("boost","w"),("up",["up"])):
            c.eye[:]=0
            c.pitch=c.yaw=0
            c.keys=set(buttons)
            if label=="boost":c.keys.add("shift_l")
            c.last=0
            with patch.object(perspective,"time") as fake:
                for i in range(2*rate):
                    fake.monotonic.return_value=(i+1)/rate
                    c.tick()
            out["injected"][f"{rate}-{label}"]=round(float(np.linalg.norm(c.eye)*16384),5)
        assert abs(out["injected"][f"{rate}-W"]-131072)<1
    c.eye[:]=0
    c.last=0
    with patch.object(perspective,"time") as fake:
        fake.monotonic.return_value=.5
        c.tick()
    out["halfSecondStall"]=float(np.linalg.norm(c.eye)*16384)
    c.unfocus()
    c.timer.start(24)
    w.select("relay")
    w.focus()
    pump()
    out["frame"]=[c.yaw,c.pitch,float(np.linalg.norm(c.eye*16384-[w.scene["relay"][a] for a in "xyz"]))]
    p=centre(c)
    for button in (L,M,R):
        w.focus()
        start=(c.yaw,c.pitch)
        mouse(c,QEvent.MouseButtonPress,p,button,button)
        q=(p[0]+100,p[1]-50)
        mouse(c,QEvent.MouseMove,q,held=button)
        mouse(c,QEvent.MouseButtonRelease,q,button)
        out[button.name]=[c.yaw-start[0],c.pitch-start[1]]
    before=c.eye.copy()
    wheel(c,p,0,30)
    out["pixel30"]=float(np.linalg.norm(c.eye-before)*16384)
    before=c.eye.copy()
    wheel(c,p,120,30)
    out["both"]=float(np.linalg.norm(c.eye-before)*16384)
    w.focus()
    app.sendEvent(c,QKeyEvent(QEvent.KeyPress,Qt.Key_W,Qt.NoModifier))
    assert c.keys=={"w"}
    w.map.setFocus()
    pump()
    out["focusClears"]=not c.keys
    assert not w.dirty() and not w.history and not available()
    def risk(label,fn):
        w.show_views("Four","3d")
        w.select("relay")
        w.focus()
        pump(6)
        fn()
        pump()
        out["risk"][label]=[len(w.history),w.selected,len(w.p["objects"])-len(baseline["objects"]),w.dirty()]
        while w.history:w.undo(False)
        assert w.p==baseline and not w.dirty()
    def travel(dx):
        mouse(c,QEvent.MouseButtonPress,p,L,L)
        mouse(c,QEvent.MouseMove,(p[0]+60,p[1]),held=L)
        mouse(c,QEvent.MouseMove,(p[0]+dx,p[1]),held=L)
        mouse(c,QEvent.MouseButtonRelease,(p[0]+dx,p[1]),L)
    w.set_tool("Waypoint")
    for dx in (0,3,4,5):risk("return"+str(dx),lambda:travel(dx))
    def chord(a,b,first,second):
        mouse(c,QEvent.MouseButtonPress,p,a,a)
        mouse(c,QEvent.MouseButtonPress,p,b,a|b)
        mouse(c,QEvent.MouseButtonRelease,p,first,second)
        mouse(c,QEvent.MouseButtonRelease,p,second)
    for a,b in ((L,R),(R,L)):
        for f,s in ((L,R),(R,L)):
            risk("press"+a.name+" release"+f.name,lambda:chord(a,b,f,s))
    def plan_press():
        v=w.map
        point=centre(v)
        mouse(v,QEvent.MouseButtonPress,point,L,L)
        out["historyOnPress"]=len(w.history)
        mouse(v,QEvent.MouseMove,(point[0]+50,point[1]),held=L)
        key(v,Qt.Key_Escape)
        mouse(v,QEvent.MouseButtonRelease,(point[0]+50,point[1]),L)
    risk("planPlaceEscape",plan_press)
    w.set_tool("Select")
    def cancel(v):
        p=centre(v)
        q=(p[0]+18,p[1]-12)
        mod=Qt.AltModifier if v is c else Qt.NoModifier
        mouse(v,QEvent.MouseButtonPress,p,L,L,mod)
        mouse(v,QEvent.MouseMove,q,held=L,mod=mod)
        key(v,Qt.Key_Escape)
        mouse(v,QEvent.MouseButtonRelease,q,L,mod=mod)
    for n,v in w.views.items():risk("Escape "+n,lambda:cancel(v))
    w.close()
    assert not out["historyOnPress"] and out["focusClears"]
    assert len(out["risk"])==13 and all(not r[0] and not r[2] and not r[3] for r in out["risk"].values())
    print(out)
    dump("gestures",out)

def extras():
    import graphics
    w=open_map("relay-shift")
    out={}
    out["graphics"]=graphics.PAGES
    out["capabilities"]={k:v for k,v in graphics.capabilities(w.graphics,w.perspective.preview,w.p)[0].items()}
    w.set_tool("Waypoint")
    for kind in ("SHP","actor"):
        t=clock()
        b=w.browse(kind)
        pump(6)
        out[kind]=[elapsed(t),w.tool,size(b),b.use.isEnabled()]
        assert not w.dirty() and w.tool=="Waypoint"
    a,b=w.browsers["SHP"],w.browsers["actor"]
    assert a is not b and a.isVisible() and b.isVisible()
    for x in (a,b):click(x.pin);pump(6)
    assert a.dock and b.dock
    out["bothDocked"]=size(w.map)
    screenshot(w,"docked")
    for x in (b,a):click(x.pin);pump(6)
    assert not a.dock and not b.dock
    t=clock()
    a.query.setText("gp1/story/6/7936")
    pump(6)
    out["filter"]=[elapsed(t),a.current.ref,a.use.isEnabled()]
    click(a.use)
    assert w.tool=="Scenery" and w.asset=="gp1/story/6/7936"
    w.close_browsers()
    w.activateWindow()
    pump(8)
    w.show_views("Four","plan")
    w.select("relay")
    w.focus()
    pump()
    t=clock()
    click(w.map,(w.map.width()//2+21,w.map.height()//2))
    pump()
    out["donorPlacement"]=elapsed(t)
    assert len(w.history)==1 and w.p["props"][w.selected]["asset"]=="gp1/story/6/7936"
    assert w.p["props"]["relay"]["asset"]=="gp1/story/1/7936"
    w.undo(False)
    w.set_tool("Select")
    w.select("relay")
    w.focus()
    w.map.setFocus()
    pump(4)
    print("Space",w.isActiveWindow(),w.mode,w.map.hasFocus())
    key(w.map,Qt.Key_Space)
    pump()
    out["max"]=w.mode
    pump(4)
    print("Space",w.isActiveWindow(),w.mode,w.map.hasFocus())
    key(w.map,Qt.Key_Space)
    pump()
    out["unmax"]=w.mode
    assert out["max"]=="Single" and w.mode=="Four"
    w.depths["side"].setCurrentIndex(1)
    w.show_views("Pair","front")
    w.panel("Scene")
    w.docks["Scene"].setFloating(True)
    w.docks["Scene"].move(300,200)
    pump()
    w.save_layout("layouts/Placement")
    w.default_layout()
    w.restore_layout("layouts/Placement")
    pump()
    out["named"]=[w.mode,w.active,w.docks["Scene"].isFloating(),w.docks["Scene"].isVisible()]
    w.default_layout()
    w.show_views("Four","plan")
    w.focus()
    pump()
    pose=state(w)
    w.add_document(load(maps/"outer-beacon.gped"))
    w.depths["side"].setCurrentIndex(3)
    w.select("beacon")
    w.focus()
    pump()
    w.tabs.setCurrentIndex(0)
    pump()
    out["tab"]=[state(w)==pose,w.depths["side"].currentText()]
    assert not w.dirty()
    w.close()
    print({k:v for k,v in out.items() if k not in ("graphics","capabilities")})
    dump("extras",out)
    w=open_map("motorway-workshop")
    w.set_tool("Waypoint")
    baseline=deepcopy(w.p)
    t=clock()
    click(w.city_button)
    ui=w.construction
    wait(lambda:ui.index is not None,150)
    pump(5)
    out["blocks"]=[elapsed(t),w.tool,len(ui.index.rows)]
    assert w.tool=="Select" and baseline==w.p
    w.activateWindow()
    w.map.setFocus()
    pump()
    from perspective import block_centre
    def at(i):
        return w.map.screen(*block_centre(w.region(),i))
    t=clock()
    click(w.map,at(35))
    pump(4)
    out["pickCell"]=[elapsed(t),ui.key]
    assert ui.key=="0/35"
    t=clock()
    key(w.map,Qt.Key_Return)
    ui.filter.setText("5832")
    pump(5)
    out["enterFilter"]=[elapsed(t),ui.parts.topLevelItemCount()]
    assert ui.inside and ui.parts.topLevelItemCount()==2
    ui.activateWindow()
    item=next(ui.parts.topLevelItem(i) for i in range(2) if "m/8" in ui.parts.topLevelItem(i).text(0))
    click(ui.parts.viewport(),ui.parts.visualItemRect(item).center().toTuple())
    assert ui.selected()==["m/8/part/0"]
    screenshot(ui,"owners")
    def move():
        dlg=app.activeModalWidget()
        dlg.findChildren(QSpinBox)[0].setValue(128)
        click(dlg.buttons.button(QDialogButtonBox.Ok))
    t=clock()
    QTimer.singleShot(30,move)
    click(btn(ui,"Move…"))
    pump(6)
    patches=w.p["blocks"]["0/35"]["recipe"]["patches"]
    out["movePart"]=[elapsed(t),patches]
    assert list(patches)==["m/8/part/0"] and len(w.history)==1
    w.undo(False)
    assert baseline==w.p
    ui.tabs.setCurrentIndex(0)
    ui.pick("0/27")
    pump()
    def context():
        menu=app.activePopupWidget()
        assert isinstance(menu,QMenu)
        out["context"]=[[a.text(),a.isEnabled()] for a in menu.actions()]
        menu.close()
    QTimer.singleShot(40,context)
    mouse(w.map,QEvent.MouseButtonPress,at(30),R,R)
    mouse(w.map,QEvent.MouseButtonRelease,at(30),R)
    states=dict(out["context"])
    assert not states["Paste here"] and not states["Replace…"]
    out["rightClick30"]=ui.key
    w.select("player")
    w.activateWindow()
    w.map.setFocus()
    pump()
    key(w.map,Qt.Key_Delete)
    out["Delete"]=[w.selected,ui.key,"0/27" in w.p["blocks"],len(w.history)]
    if w.history:w.undo(False)
    assert baseline==w.p
    ui.hide()
    pump()
    w.select("player")
    key(w.map,Qt.Key_Delete)
    assert out["rightClick30"]=="0/30" and out["Delete"]==["player","0/30",True,0]
    out["hiddenDelete"]=len(w.history)
    assert out["hiddenDelete"]==0
    assert w.p==baseline
    print({k:v for k,v in out.items() if k not in ("graphics","capabilities")})
    dump("extras",out)
    w.close()


def screen():
    import subprocess
    renderer = subprocess.check_output(["glxinfo","-B"],text=True)
    w=open_map("relay-shift")
    rect=w.screen().availableGeometry()
    dpr=w.devicePixelRatioF()
    w.resize(rect.size())
    w.default_layout()
    pump(8)
    data=dict(renderer=next(line for line in renderer.splitlines() if "renderer string" in line),
              dpr=dpr,logical=size(rect),actual=size(w),modes={})
    for mode in ("Single","Pair","Four"):
        w.show_views(mode,"plan")
        pump(5)
        data["modes"][mode]={k:size(w.views[k]) for k in w.visible_keys()}
        for v in (w.map,*w.elevations.values()):
            assert not v.drawing_error
        assert not w.perspective.failure
    w.show_views("Four","front")
    w.depths["front"].setCurrentIndex(3)
    pump(5)
    screenshot(w,"desktop")
    def overflow(bar):
        more=bar.findChild(QToolButton,"qt_toolbar_ext_button")
        if not more or not more.isVisible():return None
        result=[]
        def read():
            p=app.activePopupWidget()
            if isinstance(p,QMenu):
                result.extend(a.text() for a in p.actions() if not a.isSeparator())
                p.close()
        QTimer.singleShot(70,read)
        click(more)
        until=clock()+.13
        wait(lambda:clock()>until)
        return [result,[b.text() for b in bar.findChildren(QToolButton) if b.isVisible()]]
    data["more"]=[a.text() for a in w.toolbar.more.actions()]
    data["direct"]=[b.text() for b in w.toolbar.faces.values() if not short(b)]
    assert "Play" in data["direct"]
    data["bottomMore"]=overflow(w.central.findChild(QToolBar))
    w.panel("Properties")
    pump(5)
    data["properties"]=[size(w),size(w.props),size(w.map)]
    w.panel("Scene")
    pump(5)
    data["both"]=[size(w),size(w.map)]
    w.show_views("Pair","side")
    w.docks["Scene"].setFloating(True)
    w.docks["Scene"].move(6000,6000)
    pump(5)
    w.save_layout("layouts/Away")
    w.default_layout()
    w.restore_layout("layouts/Away")
    pump(4)
    data["away"]=[w.docks["Scene"].isFloating(),w.docks["Scene"].isVisible(),w.mode]
    w.default_layout()
    w.show_views("Four","plan")
    b=w.browse("SHP")
    pump(5)
    data["browser"]=[size(b),short(b.use)]
    if hasattr(w,"play_cache"):
        from PySide6.QtCore import QPoint
        for mode in ("SHP","actor"):
            window=w.browse(mode)
            pump(4)
            assert window.width()<=rect.width() and window.height()<=rect.height(),size(window)
            assert window.use.isVisible() and not short(window.use)
            assert window.rect().contains(window.use.mapTo(window,QPoint(0,window.use.height()-1)))
            window.query.setFocus()
            pump(2)
            assert window.query.hasFocus()
            window.hide()
    w.close_browsers()
    w.activateWindow()
    pump()
    w.show_views("Single","plan")
    key(w.map,Qt.Key_Tab,Qt.ControlModifier)
    pump()
    data["cycle"]=w.active
    w.show_views("Four","plan")
    key(w.map,Qt.Key_F6)
    pump()
    data["f6"]=[k for k,v in w.docks.items() if v.isVisible()]
    assert not w.dirty()
    print(data)
    dump("screen",data)
    w.close()


def focus():
    from PySide6.QtGui import QKeySequence
    from PySide6.QtWidgets import QKeySequenceEdit
    out={"sessions":[]}
    # Seed a multi-session workspace, including an explicit key override.
    w=open_map("relay-shift")
    def change_key():
        dialog=app.activeModalWidget()
        field=next(e for e in dialog.findChildren(QKeySequenceEdit) if e.accessibleName()=="Next viewport")
        field.setKeySequence(QKeySequence("Ctrl+Alt+J"))
        dialog.accept()
    QTimer.singleShot(100,change_key)
    w.shortcut_editor()
    print(w.statusBar().currentMessage(),w.commands["Next viewport"].shortcut().toString())
    for i in range(16):
        mode,view=(("Pair","side"),("Four","3d"),("Single","front"),("Four","plan"))[i%4]
        w.show_views(mode,view)
        w.save_layout("layouts/Work"+str(i))
        w.close()
        pump()
        t=clock()
        w=open_map("relay-shift")
        item=[i,w.mode,w.active,w.commands["Next viewport"].shortcut().toString(),elapsed(t)]
        out["sessions"].append(item)
        assert w.mode==mode and w.active==view and not w.dirty(),item
    w.default_layout()
    w.select("relay")
    w.focus()
    w.map.setFocus()
    key(w.map,Qt.Key_J,Qt.ControlModifier|Qt.AltModifier)
    pump()
    out["remap"]=w.active
    w.show_views("Four","plan")
    w.show_script()
    w.script.moveCursor(w.script.textCursor().MoveOperation.End)
    w.script.insertPlainText("\n# private draft")
    before=w.script.toPlainText()
    key(w.script,Qt.Key_D,Qt.ControlModifier)
    pump()
    out["draftDuplicate"]=[len(w.history),w.p["script"]==before,w.selected,
                            len(w.p["props"]),w.script.document().isModified()]
    while w.history:w.undo(False)
    w.set_script()
    w.default_layout()
    w.select("relay")
    w.focus()
    w.map.setFocus()
    w.change(lambda p:p["props"]["relay"].update(yaw=1))
    w.select("relay")
    pump(4)
    click(btn(w.props,"Apply properties"))
    out["yaw"]=[1,w.p["props"]["relay"]["yaw"],len(w.history)]
    while w.history:w.undo(False)
    w.set_tool("Waypoint")
    w.show_views("Four","plan")
    w.map.setFocus()
    v=w.map
    pt=centre(v)
    click(v)
    mouse(v,QEvent.MouseButtonDblClick,pt,L,L)
    mouse(v,QEvent.MouseButtonRelease,pt,L)
    pump(4)
    ui=getattr(w,"construction",None)
    out["double"]=[w.tool,len(w.history),bool(ui and ui.isVisible()),bool(ui and ui.inside)]
    w.close_browsers()
    while w.history:w.undo(False)
    w.default_layout()
    w.activateWindow()
    w.select("relay")
    w.set_tool("Select")
    pump(6)
    w.focus()
    w.map.setFocus()
    w.select_many(["relay","approach"])
    w.locked["Scenery"]=True
    w.translate(0,2048,0)
    out["lockedGroup"]=len(w.history)
    assert not w.history
    w.locked["Scenery"]=False
    w.select("relay")
    w.focus()
    w.map.setFocus()
    w.show_views("Single","plan")
    w.resize(520,375)
    w.default_layout()
    w.show_views("Single","plan")
    pump(6)
    before=state(w)
    key(w.map,Qt.Key_F5)
    wait(lambda: not w.process or (w.surface.window_id and w.debug.data))
    try:
        assert w.process
        out["compactPlay"]=[w.mode,w.active,short(w.toolbar.widgetForAction(w.play_action)),
                            w.play_action.text(),w.commands["Stop and edit"].isEnabled(),size(w.surface)]
        screenshot(w,"compact-play")
        w.activateWindow()
        pump()
        key(w.surface,Qt.Key_F5)
        wait(lambda:not w.process,8)
        pump(6)
        out["compactStop"]=[before==state(w),w.mode,w.active,w.dirty()]
    finally:
        w.stop()
    print(out)
    assert out["draftDuplicate"]==[0,False,"relay",1,True]
    assert out["double"]==["Waypoint",1,False,False]
    assert out["compactPlay"][2:5]==[False,"Stop test",True]
    assert out["compactStop"]==[True,"Single","plan",False]
    dump("focus",out)
    w.close()


def commands():
    """Milestone 1 exit route. Keep the Milestone 0 fixtures immutable."""
    from perspective import block_centre
    from qt_commands import GROUPS
    output = {}
    def focus(w):
        w.activateWindow()
        w.map.setFocus()
        pump(6)
    def invoke(w,code,mod=Qt.NoModifier):
        key(w.map,code,mod)
        pump(4)
    def check_registry(w):
        assert len(w.registry)==len(w.commands)==len(set(w.commands.values()))
        for uid,a in w.registry.items():
            assert a.objectName()==uid and not a.icon().isNull()
            assert a.isEnabled()==(not a.property("reason")), uid
        for name,dock in w.docks.items():
            assert dock.toggleViewAction() in w.registry.values()
        for group in GROUPS:
            for name in group:
                if name != "Browse":
                    assert w.toolbar.faces[name].defaultAction() is w.commands[name]
        assert set(w.toolbar.faces["Browse"].menu().actions())=={
            w.commands[k] for k in ("Scenery browser","Actor browser","Terrain blocks","Materials")}
        assert sum(w.commands[mode].isChecked() for mode in ("Single","Pair","Four"))==1
        output["actions"] = len(w.registry)

    p=load(maps/"relay-shift.gped")
    p["props"]["other"]=dict(p["props"]["relay"],x=p["props"]["relay"]["x"]+65536,name="Other")
    w=Studio(deepcopy(p))
    w.show()
    w.resize(1366,768)
    focus(w)
    check_registry(w)
    from PySide6.QtWidgets import QDialog, QLineEdit, QListWidget
    w.docks["Layers"].hide()
    def choose_layer_panel():
        dialog=app.activeModalWidget()
        dialog.findChild(QLineEdit).setText("Layers")
        listing=dialog.findChild(QListWidget)
        assert listing.currentItem().text().startswith("Layers")
        dialog.accept()
    QTimer.singleShot(40,choose_layer_panel)
    w.commands["Command palette…"].trigger()
    pump()
    assert w.docks["Layers"].isVisible()
    w.docks["Layers"].hide()
    w.set_tool("Waypoint")
    focus(w)
    pt=centre(w.map)
    mouse(w.map,QEvent.MouseButtonPress,pt,L,L)
    assert w.map.sequence
    dialog=QDialog(w)
    QTimer.singleShot(50,dialog.reject)
    dialog.exec()
    focus(w)
    assert w.map.sequence is None
    mouse(w.map,QEvent.MouseButtonRelease,pt,L)
    assert not w.history and not w.dirty()
    output["paletteDock"]=output["modalCancel"]=True
    w.select("relay")
    w.focus()
    w.set_tool("Waypoint")
    w.commands["Terrain blocks"].trigger()
    ui=w.construction
    pump(6)
    assert w.tool=="Waypoint" and w.scope=="Objects" and not w.dirty()
    if ui.index is None:
        first=ui.scan
        ui.hide()
        pump()
        assert first.stop.is_set()
        w.browse("Block")
        assert first.stop.is_set() and (ui.index or ui.scan is not first)
        assert w.scope=="Objects" and w.tool=="Waypoint" and not w.dirty()
        output["scanRestart"]=True
    ui.pick("0/0")
    w.set_tool("Select")
    focus(w)
    for hidden in (False,True):
        if hidden:
            ui.hide()
        else:
            w.browse("Block")
        focus(w)
        w.select("relay")
        w.focus()
        obj=p["props"]["other"]
        click(w.map,w.map.screen(obj["x"],obj["z"]))
        assert w.selected=="other" and w.scope=="Objects" and not w.dirty()
        invoke(w,Qt.Key_D,Qt.ControlModifier)
        result=w.selected
        assert result.startswith("copy") and len(w.history)==1
        invoke(w,Qt.Key_F)
        assert w.map.cx==w.p["props"][result]["x"]
        invoke(w,Qt.Key_Delete)
        assert result not in w.p["props"] and len(w.history)==2 and w.p==p
        invoke(w,Qt.Key_Z,Qt.ControlModifier)
        assert len(w.history)==1 and result in w.p["props"]
        invoke(w,Qt.Key_Z,Qt.ControlModifier)
        assert not w.history and w.p==p
    output["objectRoutes"]=2
    w.set_tool("Select")
    w.select("relay")
    w.focus()
    focus(w)
    pt=centre(w.map)
    click(w.map,pt)
    mouse(w.map,QEvent.MouseButtonDblClick,pt,L,L)
    mouse(w.map,QEvent.MouseButtonRelease,pt,L)
    assert w.scope=="Contents" and ui.key and not w.history
    w.set_tool("Select")
    assert not w.dirty()
    w.close()
    print("Object targets and City double-click passed")

    w=open_map("motorway-workshop")
    w.camera.configure("GPed Legacy", w.camera.read("GPed Legacy"))
    baseline=deepcopy(w.p)
    click(w.city_button)
    ui=w.construction
    wait(lambda:ui.index is not None)
    for hidden in (False,True):
        w.enter_scope("Cells")
        if hidden:
            ui.hide()
        focus(w)
        w.map.fit()
        pump(4)
        click(w.map,w.map.screen(*block_centre(w.region(),27)))
        assert ui.key=="0/27" and w.scope=="Cells" and not w.dirty()
        invoke(w,Qt.Key_D,Qt.ControlModifier)
        assert w.city_clip and not w.history
        invoke(w,Qt.Key_F)
        assert (w.map.cx,w.map.cz)==block_centre(w.region(),27)
        invoke(w,Qt.Key_Delete)
        assert len(w.history)==1 and "0/27" not in w.p["blocks"]
        invoke(w,Qt.Key_Z,Qt.ControlModifier)
        assert w.p==baseline and not w.history
        ui.pick("0/35",inside=True)
        ui.filter.clear()
        ui.mark({"m/8/part/0"})
        focus(w)
        assert ui.isVisible()!=hidden
        assert w.scope=="Contents" and ui.selected()==["m/8/part/0"]
        invoke(w,Qt.Key_R)
        assert w.p==baseline
        invoke(w,Qt.Key_D,Qt.ControlModifier)
        assert len(w.history)==1 and len(ui.selected())==1, w.statusBar().currentMessage()
        owner=ui.selected()[0]
        assert owner.startswith("add/") and owner in ui.records
        invoke(w,Qt.Key_F)
        assert (w.map.cx,w.map.cz)!=block_centre(w.region(),35)
        invoke(w,Qt.Key_Delete)
        assert len(w.history)==2 and owner not in ui.records
        invoke(w,Qt.Key_Z,Qt.ControlModifier)
        assert owner in ui.records and len(w.history)==1
        invoke(w,Qt.Key_Z,Qt.ControlModifier)
        assert not w.history and w.p==baseline
    import gc
    assert gc.isenabled()
    output["cellRoutes"]=output["partRoutes"]=2
    ui.mark({"m/8/part/0"})
    w.depths["side"].setCurrentIndex(2)
    w.add_document(load(maps/"outer-beacon.gped"))
    assert w.scope=="Objects" and w.depths["side"].currentIndex()==0
    w.tabs.setCurrentIndex(0)
    assert w.scope=="Contents" and w.construction.key=="0/35"
    assert w.construction.selected()==["m/8/part/0"] and not w.construction.isVisible()
    assert w.depths["side"].currentIndex()==2
    output["tabScope"]=True
    w.set_tool("Select")
    w.select("player")
    w.map.fit()
    focus(w)
    assert not w.dirty() and not available()
    w.close()
    print("Cell and component targets passed with the browser open and hidden")

    w=open_map("outer-beacon")
    for n in ("Paint","Lamp","Terrain blocks","Block","Contents"):
        a=w.commands[n]
        assert not a.isEnabled() and a.property("reason")
    w.close()
    w=open_map("gate-watch")
    w.commands["Block"].trigger()
    assert w.browsers["Block"] and w.scope=="Objects" and not w.dirty()
    w.close()
    output["classicAndOrbit"]=True
    dump("commands",output)
    print(output)



def replay():
    """Check pre-change settings without ever opening a live settings file."""
    import shutil
    fixture=Path(__file__).resolve().parent/"evidence/gped-tools-20261215"
    target=home/"config/gped/qt-workspace.ini"
    target.parent.mkdir(exist_ok=True)
    shutil.copyfile(fixture/"saved.ini",target)
    w=open_map("relay-shift")
    assert w.camera.nav.profile == "GPed Legacy"
    assert w.mode=="Single" and w.active=="plan"
    assert w.commands["Next viewport"].shortcut().toString()=="Ctrl+Alt+J"
    w.restore_layout("layouts/Work0")
    pump(6)
    assert w.mode=="Pair" and w.active=="side"
    w.restore_layout("layouts/Work15")
    pump(6)
    assert w.mode=="Four" and w.active=="plan"
    assert not w.dirty() and not w.history
    print("Frozen shortcut and Single, Pair and Four workspace restored")
    w.close()

if __name__ == "__main__":
    checks = (layout, inventory, gestures, benchmark, feedback, pixels, workshop, extras, screen, focus, replay, commands)
    {fn.__name__: fn for fn in checks}[sys.argv[1]]()
