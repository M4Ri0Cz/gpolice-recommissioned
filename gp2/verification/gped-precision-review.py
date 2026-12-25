#!/usr/bin/python3
"""Release A. Run with gped-tools-private.sh review."""
from pathlib import Path
from copy import deepcopy
import os
import subprocess
import importlib.util

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from PySide6.QtCore import Qt, QPointF, QEvent
from qt_handles import Handles
from precision import EDIT
from qt_common import QComboBox
from libraries import save

variables = {"gp1_root":"GPED_GP1_ROOT","gp1_data":"GPED_GP1_DATA","gp2_cue":"WOJ_CUE",
             "gp2_binary":"WOJ_NATIVE_BINARY"}
save({k:os.environ[v] for k, v in variables.items()})
saved = {k:v for k,v in os.environ.items() if k not in variables.values()}
subprocess.run([a.ROOT/"GPed", "--check-install"], env=saved, check=True)
for item in ("relay-gp1", "relay-gp2", "outer-beacon"):
    subprocess.run([a.ROOT/"GPed", "--check", a.maps/(item+".gped")], env=saved, check=True)

w = a.open_map("gate-watch")
w.regions_box.setCurrentIndex(1)
w.select("beacon")
w.focus()
baseline = deepcopy(w.p)
rows = []
for theme in ("Graphite", "System"):
    for scale in ("Auto", "100", "125", "150", "175", "200"):
        w.prefs.setValue("appearance", theme)
        w.prefs.setValue("scale", scale)
        w.apply_style()
        for width, height in ((520, 375), (1024, 700), (1366, 768), (1920, 1080)):
            w.resize(width, height)
            w.default_layout()
            for mode in ("Single", "Pair", "Four"):
                w.show_views(mode, "front")
                for i, name in enumerate(EDIT):
                    b = w.faces[name]
                    assert b.defaultAction() == w.registry["tool."+name.lower()]
                    assert b.accessibleName() == name and b.toolTip()
                    if name == "Rotate":
                        assert "lamp" in b.toolTip()
                        continue
                    w.commands[name].trigger()
                    a.pump(2)
                    assert w.tool == name
                    if name != "Select":
                        w.commands["Numeric transform"].trigger()
                        a.pump(2)
                        ctrl = next(iter(w.precision.fields.values()))
                        assert ctrl.hasFocus() and ctrl.accessibleName()
                        if not ctrl.visibleRegion().contains(ctrl.rect().center()):
                            a.screenshot(w, "field")
                            raise AssertionError((theme, scale, width, mode, name, w.size(), ctrl.rect(),
                                                  ctrl.visibleRegion(), w.props.viewport().size()))
                        assert w.precision.base and w.precision.info
                rows.append([theme, scale, width, mode, w.width(), w.height(),
                             w.rail.verticalScrollBar().maximum(), w.props.horizontalScrollBar().maximum()])
                assert w.p == baseline and not w.history
    print(theme, len(rows))
a.dump("review", rows)
w.prefs.setValue("scale", "100")
w.apply_style()
w.resize(1366, 768)
w.default_layout()
w.show_views("Four", "front")
w.set_tool("Move")
w.focus()
a.pump(5)
v = w.views["front"]
v.zoom = 1/128
v.setFocus()
entry, snap = w.props.widget().findChildren(QComboBox)
for index, y in ((1,14336), (0,15048)):
    snap = next(box for box in w.props.widget().findChildren(QComboBox) if box.accessibleName()=="Drag snap")
    snap.setCurrentIndex(index)
    snap.activated.emit(index)
    a.pump()
    handles = Handles(v)
    pos = handles.points["xy"]
    a.mouse(v, QEvent.MouseButtonPress, pos.toTuple(), a.L, a.L)
    end = (pos+QPointF(0,-16)).toTuple()
    a.mouse(v, QEvent.MouseMove, end, held=a.L)
    assert w.precision.changes["beacon"] == {"y": y}
    a.key(v, Qt.Key_Escape)
    a.mouse(v, QEvent.MouseButtonRelease, end, a.L)
assert w.p == baseline and not w.history
w.commands["Numeric transform"].trigger()
w.precision.fields["y"].insert("+2048")
a.key(w.precision.fields["y"], Qt.Key_Return)
assert w.p["lamps"]["beacon"]["y"] == 15048
w.undo(False)
assert w.p == baseline
w.close()
print("144 precision layouts, saved libraries, keyboard entry, XY plane, snap mode and cancellation passed")
