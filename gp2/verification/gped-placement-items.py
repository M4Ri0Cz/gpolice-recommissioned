"""Fresh Workshop and mixed placements. Profile separately from the latency control."""
from copy import deepcopy
import importlib.util
from pathlib import Path

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)

from build import linked_assets
from project import load, save
from PySide6.QtCore import QEvent

w = a.open_map("motorway-workshop")
w.show_views("Four", "plan")
w.select("player")
w.focus()
v, plan = w.perspective, w.map
w.place_y = 2048
plan.setFocus()
a.pump(6)
base = deepcopy(w.p)
swaps = []
v.frameSwapped.connect(lambda: swaps.append(a.clock()))
row = {}


def watch(obj, key):
    call = getattr(obj, key)

    def measure(*args, **kw):
        start = a.clock()
        result = call(*args, **kw)
        row[key] = round(row.get(key, 0) + a.elapsed(start), 3)
        return result

    setattr(obj, key, measure)


if hasattr(w, "rapid"):
    from placement import Proposal
    watch(Proposal, "candidate")
for key in ("prepare_change", "refresh"):
    watch(w, key)
watch(v, "paintGL")
watch(v.preview, "upload")
rows = []
states = [base]
for tool, amount in (("Scenery", 12), ("Lamp", 12), *(("Scenery", 1), ("Lamp", 1))*4):
    if tool == "Scenery" and hasattr(w, "rapid"):
        w.rapid.pick(tool, "gp1/story/1/7936")
    else:
        if tool == "Scenery":
            w.asset = "gp1/story/1/7936"
        w.set_tool(tool)
    plan.setFocus()
    a.pump(5)
    x, y = a.centre(plan)
    for i in range(amount):
        pos = x+26+(len(rows)%8)*4, y-(len(rows)%5)*4
        a.mouse(plan, QEvent.MouseMove, pos)
        a.pump(3)
        row = dict(tool=tool)
        start = a.clock()
        a.click(plan, pos)
        row["handler"] = a.elapsed(start)
        a.wait(lambda: a.paints.get(plan, 0) >= start and swaps and swaps[-1] >= a.paints[plan], 5)
        end = next(t for t in swaps if t >= a.paints[plan])
        row["visible"] = round(1000*(end-start), 3)
        assert w.tool == tool and len(w.history) == len(rows)+1 and not v.failure
        table = "props" if tool == "Scenery" else "lamps"
        obj = w.p[table][w.selected]
        assert obj["y"] == 2048
        if tool == "Scenery":
            assert obj["asset"] == "gp1/story/1/7936"
        else:
            assert obj["radius"] == 16384 and obj["colour"] == 32767
        row["pose"] = [obj[k] for k in "xyz"]
        assert load(w.recovery.folder/"unsaved.gped") == w.p
        states.append(deepcopy(w.p))
        rows.append(row.copy())
print("First Scenery", rows[0], "first Lamp", rows[12])
assert len(w.p["props"]) == len(w.p["lamps"]) == 16
linked_assets(w.p)
dest = a.home / "mixed.gped"
save(dest, w.p)
assert load(dest) == w.p
for redo, seq in ((False,states[-2::-1]), (True,states[1:]), (False,states[-2::-1])):
    plan.setFocus()
    for expected in seq:
        w.history_action(redo)
        assert w.p == expected
        if w.history:
            assert load(w.recovery.folder/"unsaved.gped") == expected
assert w.p == base and not w.dirty() and not w.recovery.folder
w.close()
a.dump("items", rows)
