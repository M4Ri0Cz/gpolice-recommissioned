"""Frozen GL colour, ID and depth comparisons across Workshop poses and animation."""
from hashlib import sha256
import importlib.util
import math
import sys
from pathlib import Path

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from perspective import UNIT, block_centre

option = next((s for s in sys.argv if s in ("--light", "--dark", "--recommissioned", "--unrealed")), None)
if option:
    from qt_theme import LIGHT, DARK, RECOMMISSIONED, UNREALED
    chosen = {"--light": LIGHT, "--dark": DARK, "--recommissioned": RECOMMISSIONED, "--unrealed": UNREALED}[option]
    from qt_workspace import workspace_settings
    # Adding a preference to an otherwise clean profile selects Legacy.
    # Pin the same camera profile as the clean control before comparing pixels.
    prefs = workspace_settings()
    prefs.setValue("camera/profile", "Balanced")
    prefs.setValue("appearance", chosen.name)
w = a.open_map("motorway-workshop")
assert not option or w.theme is chosen
w.show_views("Four", "plan")
if "--fixed" in sys.argv:
    # Hold both the camera viewport and the input coordinate system constant
    # when comparing two builds with different toolbar and dock dimensions.
    for pane in (w.perspective, w.map):
        pane.setFixedSize(460, 260)
    a.pump(6)
w.select("player")
w.focus()
v = w.perspective
v.timer.stop()
a.pump(5)
origin = v.eye.copy(), v.pitch, v.yaw
count = [0, 0]
draw = v.gl.DrawArrays


def counted(mode, start, length):
    count[0] += 1
    count[1] += length
    draw(mode, start, length)


v.gl.DrawArrays = counted
out = {}


def sample(name, tick):
    v.clock_at = lambda now: tick
    count[:] = [0,0]
    image = v.grabFramebuffer()
    assert not image.isNull() and not v.failure
    colour = sha256(bytes(image.constBits())).hexdigest()
    calls = count.copy()
    ids, codes, depth, _, _ = v.read_region(0,0,v.width(),v.height())
    out[name] = dict(colour=colour, codes=sha256(codes.tobytes()).hexdigest(),
                     depth=sha256(depth.tobytes()).hexdigest(), ids=sha256(repr(ids).encode()).hexdigest(),
                     calls=calls[0], vertices=calls[1])


for tick in range(11100, 11300, 25):
    sample("animated-"+str(tick), tick)
assert len({r["colour"] for r in out.values()}) > 1
for cell in (27,35):
    x,z = block_centre(w.region(),cell)
    for i in range(8):
        v.eye[:] = a.np.array([x+4096,[85000,16384,36000,110000][i%4],z+4096])/UNIT
        v.yaw = i*math.pi/4
        v.pitch = (-1.57079,-1.57079,.15,-.52)[i%4]
        sample(f"cell-{cell}-{i}", 11200+i*25)
v.eye[:],v.pitch,v.yaw = origin
w.flight_fog.setChecked(True)
sample("fog", 11100)
w.graphics["Display.AspectRatio"] = "4:3"
sample("letterbox", 11300)
assert not w.history and not w.dirty()
if hasattr(w, "rapid"):
    w.flight_fog.setChecked(False)
    w.place_y = 2048
    for tool in ("Scenery", "Lamp"):
        if tool == "Scenery":
            w.rapid.pick(tool, "gp1/story/1/7936")
        else:
            w.set_tool(tool)
        w.map.setFocus()
        a.pump(4)
        x, y = a.centre(w.map)
        for i in range(6):
            a.click(w.map, (x+26+i*3, y-(i%3)*4))
            a.pump(3)
            assert len(w.history) == (0 if tool == "Scenery" else 6)+i+1
            sample(tool+str(i), 11100)
    # Force a visible change at the same tick, then recover the exact old image.
    w.rapid.fields["colour"].setText("31744")
    w.rapid.fields["radius"].setText("65535")
    a.click(w.map, (x-26, y))
    assert len(w.history) == 13
    sample("red", 11100)
    assert out["red"]["colour"] != out["Lamp5"]["colour"]
    for redo, target in ((False, "Lamp5"), (True, "red")):
        w.map.setFocus()
        w.history_action(redo)
        sample("history-"+target, 11100)
        assert out["history-"+target] == out[target]
    for _ in range(13):
        w.undo(False)
    assert not w.history and not w.dirty()
w.close()
a.dump("scenes",out)
print(len(out),"frames including material changes, both road levels, tower, fog and letterbox")
