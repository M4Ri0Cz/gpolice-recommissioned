"""Independent links, invalidation, rollback and live marker checks on a private Workshop."""
from copy import deepcopy
import importlib.util
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
import block_link
from build import linked_assets
from construction import prefab
from media import asset_ref
from project import validate, load
from graphics import ANIMATION
from perspective import block_centre, PerspectiveView

w = a.open_map("motorway-workshop")
w.show_views("Four","plan")
w.select("player")
w.focus()
v = w.perspective
v.timer.stop()
v.clock_at = lambda now: 11100
w.place_y = w.scene["player"]["y"]
w.set_tool("Waypoint")
w.map.setFocus()
a.pump(8)
base = deepcopy(w.p)
cache = w.rapid.terrain
out = []


def same(p):
    validate(p)
    left, right = linked_assets(p, terrain_cache=cache), linked_assets(p)
    assert left.changed == right.changed and left.claimed == right.claimed and left.next == right.next
    assert left.capacity == right.capacity and left.extended == right.extended
    assert left.serial == right.serial
    for rid in left.changed:
        assert getattr(left.changed[rid][0], "ext", None) == getattr(right.changed[rid][0], "ext", None)


def invalid(p):
    for kw in ({}, {"terrain_cache":cache}):
        try:
            validate(p)
            linked_assets(p, **kw)
        except (ValueError, OSError, KeyError):
            continue
        raise AssertionError("Accepted invalid input")


# A visible recipe and an edited export recipe must never share an
# expansion unless their full snapshots agree. Force both cache paths.
from construction import snapshot, visible_recipe
block_link._placement_records.cache_clear()
block_link.preview.cache_clear()
design = deepcopy(base["blocks"]["0/35"]["recipe"])
block_link.preview(snapshot(design))
hits = block_link._placement_records.cache_info().hits
same(base)
assert block_link._placement_records.cache_info().hits > hits
hidden = deepcopy(base)
design = hidden["blocks"]["0/35"]["recipe"]
design["patches"].setdefault("m/8/part/0", {})["hidden"] = True
assert snapshot(visible_recipe(design)) != snapshot(design)
block_link.preview(snapshot(visible_recipe(design)))
same(hidden)
same(base)
out.append("Matching preview reuse and separate hidden geometry agree with fresh links")
x,y = a.centre(w.map)
with patch.object(block_link, "rebuild", side_effect=AssertionError("Unchanged grid rebuilt")), \
     patch.object(v, "paintGL", side_effect=AssertionError("Waypoint forced a mesh repaint")):
    for i in range(3):
        a.click(w.map, (x+25+i*5,y))
        a.pump(4)
        assert len(w.history) == i+1 and load(w.recovery.folder/"unsaved.gped") == w.p
        assert any(item[2] == w.selected for item in v.pick), (v.pick, w.scene[w.selected])
        assert cache.bank.changed.keys() == linked_assets(w.p,terrain_cache=cache).changed.keys()-{w.k.script_id,w.k.grid_id,w.k.objective_id}
projected = v.pick.copy()
v.update()
a.pump(5)
assert projected == v.pick
same(w.p)
out.append("Three marker additions match the full projection and a fresh link")
before = deepcopy(w.p)
for target in ("recovery.save", "placement.validate", "placement.linked_assets"):
    with patch(target,side_effect=ValueError("failed")):
        a.click(w.map,(x+50,y))
        assert w.p == before and len(w.history)==3 and not w.future
        assert load(w.recovery.folder/"unsaved.gped") == before
with patch("recovery.save",side_effect=OSError("failed")):
    w.history_action(False)
    assert w.p == before and len(w.history) == 3 and not w.future
    assert load(w.recovery.folder/"unsaved.gped") == before
for i in range(3):
    w.history_action(False)
assert w.p==base and not w.history and w.recovery.folder is None
for i in range(3):
    w.history_action(True)
assert w.p==before and not w.future
for i in range(3):
    w.history_action(False)
out.append("Warm-cache failure injection and history round trip")
p = deepcopy(base)
p["script"] += "  InvalidCommand\n"
invalid(p)
p = deepcopy(base)
p["cells"]["0/27"][1] = (p["cells"]["0/27"][1]+1)%4
same(p)
p["blocks"]["0/27"]["recipe"]["patches"]["add/test"] = dict(kind="light", x=128, y=0, z=0, colour=300, radius=1024)
same(p)
p["blocks"]["0/27"]["recipe"]["patches"]["add/test"]["y"] = 65
invalid(p)
p = deepcopy(base)
p["blocks"]["0/35"]["recipe"]["source"] = "W-M99999/2"
invalid(p)
p = deepcopy(base)
record = p["blocks"]["0/35"]
record["link"] = prefab(record["recipe"], "test")
same(p)
with patch.object(block_link, "check_prefab", side_effect=ValueError("dependency changed")):
    invalid(p)
out.append("Changed turn, local edit, packed range, script, donor and pinned revision")
p = deepcopy(base)
cx,cz = block_centre(w.region(), 27)
p["lamps"] = {"lamp1":dict(kind="lamp", name="test",x=cx,y=2048,z=cz,yaw=0,radius=16384,colour=32767)}
same(p)
p["lamps"]["lamp1"]["x"]+=1
invalid(p)
p = deepcopy(base)
for i in (1,6):
    p["props"]["p"+str(i)] = dict(asset=f"gp1/story/{i}/7936", name="test", x=cx+i*128,y=0,z=cz,yaw=0)
    same(p)
p["props"] = dict(reversed(p["props"].items()))
same(p)
out.append("Packed lamps and order-sensitive qualified prop allocations")

# New root records shift the offsets of subsequent child definitions. Compare
# the complete bank (including extension tables) during repeat, move and removal.
p["lamps"] = {}
same(p)
layout = cache.layout
for i, cell in enumerate((0, 27, 35, 19, 21, 27, 30, 63)):
    x0, z0 = block_centre(w.region(), cell)
    p["props"][f"step{i}"] = dict(p["props"]["p6"], x=x0, z=z0, yaw=65535-i)
    p["lamps"][f"bulb{i}"] = dict(kind="lamp", name="test", x=x0, z=z0, y=i*128,
                                   yaw=0, colour=i*4096, radius=65535-i)
    same(p)
    assert cache.layout is layout
p["props"]["step0"]["y"] += 123
p["lamps"]["bulb3"]["colour"] = 32767
same(p)
for i in reversed(range(8)):
    del p["lamps"][f"bulb{i}"], p["props"][f"step{i}"]
    same(p)
    assert cache.layout is layout
p["props"] = dict(reversed(p["props"].items()))
same(p)
assert cache.layout is not layout
out.append("Mixed root insertions, moves, removals, light edits and first-use reordering match fresh links")

# Exercise failure after a warm replay has begun. A refused root must leave
# the preceding plan reusable and the original allocation state untouched.
x0, z0 = block_centre(w.region(), 0)
for table, item in (("props", dict(p["props"]["p1"], x=x0, z=z0)),
                    ("lamps", dict(kind="lamp", name="limit", x=x0, z=z0, y=128,
                                   colour=32767, radius=16384, yaw=0))):
    limit = deepcopy(base)
    limit[table] = {f"node{i}":dict(item) for i in range(255)}
    same(limit)
    layout = cache.layout
    limit[table]["overflow"] = dict(item)
    validate(limit)
    for kw in ({}, {"terrain_cache":cache}):
        try:
            linked_assets(limit, **kw)
        except ValueError as exc:
            assert "exceeds native limits" in str(exc), str(exc)
        else:
            raise AssertionError("Unrepresentable block accepted")
    del limit[table]["overflow"]
    limit[table]["node1"]["x"] += 128
    same(limit)
    assert cache.layout is layout
out.append("255 accepted and 256 refused for each packed root table, followed by successful reuse")

for tool in ("Scenery", "Lamp"):
    if tool == "Scenery":
        w.rapid.pick(tool, "gp1/story/1/7936")
    else:
        w.set_tool(tool)
    w.place_y = 2048
    w.inspector()
    w.map.setFocus()
    a.pump(5)
    form = w.props.widget()
    for n in range(2):
        a.click(w.map, (x+26+6*n,y))
        a.pump(3)
        assert len(w.history) == n+1 and w.rapid.valid() and w.props.widget() is form
        assert all(w.rapid.number(axis) == w.scene[w.selected][axis] for axis in "xyz")
        assert w.rapid.preview is None and w.rapid.info.text() == w.rapid.hint
    after = deepcopy(w.p)
    selection = w.selection
    # Inject the packing failure before a recovery failure can leave a
    # completed (but unpublished) grid for the exact same candidate.
    for target in ("block_link.Tables.intern", "placement.validate", "recovery.save"):
        with patch(target, side_effect=ValueError("injected")) as failure:
            a.click(w.map, (x+48,y))
            assert failure.called, (tool, target, w.statusBar().currentMessage())
        assert w.p == after and len(w.history) == 2 and w.selection == selection and not w.future
        assert load(w.recovery.folder/"unsaved.gped") == after
    w.history_action(False)
    w.history_action(True)
    assert w.p == after and w.selection == selection
    for _ in range(2):
        w.history_action(False)
    assert w.p == base and not w.history and not w.recovery.folder
out.append("Repeat form coordinates, refusal, recovery, selection and Undo/Redo for Scenery and Lamp")
w.set_tool("Select")
w.map.setFocus()
a.pump(4)
slots = [i for i in w.k.binding if w.k.kind(i)=="TEX"]
assert len(slots)>1
with patch.object(v, "apply_graphics", wraps=v.apply_graphics) as reload:
    assert w.change(lambda p:p["textures"].update({str(slots[0]):asset_ref(w.k,slots[1])}))
    same(w.p)
    changed = deepcopy(w.p)
    w.history_action(False)
    assert w.p==base
    w.history_action(True)
    assert w.p==changed
    w.history_action(False)
    assert w.p==base and reload.call_count==4
out.append("Material overrides still reset on edit, Undo, Redo and Undo")
# Verify every slot against an independent step-by-step walk, including
# truncated quality steps, a held frame across wrap and a constant timeline.
fake = SimpleNamespace(host=SimpleNamespace(k=w.k,p={"version":3,"textures":{}},graphics={}),
                       tex={(w.k,i):i for i in (10,11,12,13)})
samples = 0
for frames in ((10,), (10,)*11, (10,10,11,12,13,10), (11,10,10,10,11,11,12,12,11)):
    with patch("perspective.sequence",return_value=(7,frames)):
        for quality,step in ANIMATION.items():
            fake.host.graphics["Graphics.AnimatedTextures"] = quality
            slots = [frames[i-i%step if step else 0] for i in range(len(frames))]
            for i in range(2*len(frames)):
                fake.material_clock = i*7+3
                fake.next_material_change = None
                shown = slots[i%len(slots)]
                assert PerspectiveView.texture(fake,w.k,1)==shown
                expected = next((j*7 for j in range(i+1,i+1+len(slots)) if slots[j%len(slots)]!=shown), None)
                assert fake.next_material_change==expected
                samples += 1
out.append(f"{samples} animation samples over all quality steps, including wrap and holds")
w.close()
a.dump("preflight",out)
print(out)
