"""Instrument the slow Waypoint click separately from input-to-swap traces."""
import importlib.util
from pathlib import Path

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)


def instrument(obj, name):
    original = getattr(obj, name)

    def measured(*args, **kwargs):
        start = a.clock()
        result = original(*args, **kwargs)
        row[name] = round(row.get(name, 0) + a.elapsed(start), 3)
        return result
    setattr(obj, name, measured)


w = a.open_map("motorway-workshop")
w.show_views("Four", "plan")
w.select("player")
w.focus()
a.pump(6)
row = {}
if hasattr(w, "rapid"):
    from placement import Proposal
    instrument(Proposal, "candidate")
for name in ("record_change", "refresh", "rebuild_scene", "inspector", "backup"):
    instrument(w, name)
rows = []
for _ in range(10):
    a.click(w.tools["Waypoint"])
    a.pump(4)
    x, y = a.centre(w.map)
    row = {}
    t = a.clock()
    a.click(w.map, (x + 26, y))
    row["click"] = a.elapsed(t)
    a.pump(4)
    row["total"] = a.elapsed(t)
    assert len(w.history) == 1 and len(w.p["objects"]) == len(w.saved["objects"]) + 1
    rows.append(row.copy())
    w.set_tool("Select")
    w.undo(False)
    a.pump(6)
    assert w.p == w.saved and not w.history and not w.dirty()
a.dump("profile", rows)
w.close()
