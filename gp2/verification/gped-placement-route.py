"""Synthetic Relay shift route, use with the isolated runner."""
import importlib.util
from pathlib import Path
from PySide6.QtCore import QEvent
spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)

w = a.open_map("relay-shift")
w.show_views("Four", "plan")
w.select("relay")
w.focus()
w.map.setFocus()
a.pump(6)
rows = []
for i in range(6):
    assert w.selected == "relay" and not w.history
    t = a.clock()
    if hasattr(w, "rapid"):
        w.commands["Sample existing"].trigger()
    else:
        b = w.browse("SHP")
        a.pump(6)
        b.query.setText("gp1/story/1/7936")
        a.pump(6)
        a.click(b.use)
        w.close_browsers()
        w.activateWindow()
        w.place_y = 0
    a.pump(6)
    source = a.elapsed(t)
    assert w.asset == "gp1/story/1/7936" and w.tool == "Scenery"
    v = w.map
    v.setFocus()
    a.pump()
    x, y = a.centre(v)
    pt = x+25, y
    t = a.clock()
    a.mouse(v, QEvent.MouseMove, pt)
    a.pump()
    hover = a.elapsed(t)
    t = a.clock()
    a.click(v, pt)
    a.pump(6)
    assert len(w.history) == 1 and w.p["props"][w.selected]["asset"] == w.asset and w.scene[w.selected]["y"] == 0
    rows.append(dict(source=source, hover=hover, place=a.elapsed(t)))
    w.set_tool("Select")
    w.undo(False)
    w.select("relay")
    a.pump()
    assert w.p == w.saved and not w.history
a.dump("route",dict(rows=rows,unintended=0,wrongSource=0))
print(rows)
w.close()
