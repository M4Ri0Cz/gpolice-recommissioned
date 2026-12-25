#!/usr/bin/python3
"""Repeated Front lamp edit. The isolated runner chooses frozen M2 or the candidate."""
import importlib.util
from copy import deepcopy
from pathlib import Path
from PySide6.QtCore import Qt, QEvent

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)

w = a.open_map("gate-watch")
w.regions_box.setCurrentIndex(1)
w.select("beacon")
w.show_views("Four", "front")
w.panel("Properties")
w.focus()
v = w.views["front"]
v.setFocus()
w.snaps.setCurrentIndex(0)
v.zoom = 1/128
candidate = "Move" in w.commands
if candidate:
    from qt_handles import Handles
    a.key(v, Qt.Key_2)
else:
    w.axis.setCurrentIndex(2)
a.pump(6)
original = deepcopy(w.p)
expected = deepcopy(original)
expected["lamps"]["beacon"]["y"] += 2048
swaps = []


def swap():
    swaps.append(a.clock())


w.perspective.frameSwapped.connect(swap)
target = v.indicator if candidate else v
target.view_key = "feedback" if candidate else "front"
trials = []
for i in range(3):
    a.pump()
    x, y = Handles(v).points["y"].toTuple() if candidate else v.screen(7377120, 13000)
    t = a.clock()
    a.mouse(v, QEvent.MouseButtonPress, (x, y), a.L, a.L)
    press = a.elapsed(t)
    samples = []
    for n in range(31):
        # End at exactly 16 logical pixels. All 30 warm moves change altitude.
        pos = (x, y-16-(n if n <= 15 else 30-n))
        t = a.clock()
        a.mouse(v, QEvent.MouseMove, pos, held=a.L)
        a.wait(lambda: a.paints.get(target, 0) >= t and swaps and swaps[-1] >= a.paints[target], 5)
        samples.append(round((next(s for s in swaps if s >= a.paints[target])-t)*1000, 3))
    assert w.p == original and not w.history
    t = a.clock()
    a.mouse(v, QEvent.MouseButtonRelease, pos, a.L)
    a.pump()
    commit = a.elapsed(t)
    assert w.p == expected and len(w.history) == 1
    a.key(v, Qt.Key_Z, Qt.ControlModifier)
    assert w.p == original and not w.history
    trials.append(dict(press=press, first=samples[0], warm=samples[1:], commit=commit))
w.perspective.frameSwapped.disconnect(swap)
summary = a.distribution([ms for row in trials for ms in row["warm"]])
a.dump("paired", dict(tool="Y handle" if candidate else "marker", trials=trials, summary=summary,
                      unintended=0, gestures=3, undo=3, finalY=15048))
print("Three lamp drags to 15,048, three Undo, zero unintended edits", summary)
w.close()
