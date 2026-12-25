"""Projection and surface eligibility audit. No surface data is ever used for an edit."""
import importlib.util
from pathlib import Path
from unittest.mock import patch
import numpy as np
from PySide6.QtCore import QPointF, Qt, QEvent
from PySide6.QtWidgets import QMenu

spec = importlib.util.spec_from_file_location("audit", Path(__file__).with_name("gped-tools.py"))
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
from navigation import UNIT
from perspective import block_centre
from placement import propose

w = a.open_map("motorway-workshop")
w.show_views("Four","3d")
v = w.perspective
v.timer.stop()
w.set_tool("Waypoint")
x,z = block_centre(w.region(), 27)
out = {"scale":v.devicePixelRatioF(),"queries":{}}
original = w.p
r = w.rapid
# Material time is re-evaluated by each pass. Mark successive calls deterministically.
ticks = iter(range(11200,900000,100))
v.clock_at = lambda now:next(ticks)
for name,alt,pitch in (("above",85000,-1.57079),("below",16384,-1.57079),("sky",85000,1.57079)):
    v.eye[:] = np.array([x+4096,alt,z+4096])/UNIT
    v.pitch = pitch
    v.yaw = 0
    v.update()
    a.pump(6)
    pt = QPointF(v.width()/2,v.height()/2)
    shown = v.material_clock
    target, p, _ = v.sample(*pt.toTuple())
    read = v.material_clock
    assert shown != read
    row = out["queries"][name] = dict(visibleTick=shown, idTick=read, target=target,
                 y=round(p[1]*UNIT) if p is not None else None)
    if name == "sky":
        assert p is None
        r.motion(v,pt)
        assert not r.preview
    else:
        row["planes"] = [r.point(v,pt,y) for y in (0,32768) if alt>y]
        assert all(abs(q[0]-(x+4096))<10 and abs(q[2]-(z+4096))<10 for q in row["planes"])
    print(name,row)
assert w.p is original and not w.history
assert out["queries"]["above"]["target"] == out["queries"]["below"]["target"]
v.eye[:] = np.array([x+4096,85000,z+4096])/UNIT
v.pitch = 0
v.update()
a.pump(6)
r.motion(v, pt)
assert not r.preview
# A displaced view must not use the old matrix even when the new ray is valid.
v.pitch = -1.0
r.motion(v,pt)
assert not r.preview
w.graphics["Display.AspectRatio"]="4:3"
v.update()
a.pump(6)
left,bottom,width,height=v.view_bounds
bar=QPointF(0,pt.y()) if left else QPointF(pt.x(),0)
assert not v.content(bar)
r.motion(v,bar)
assert not r.preview
out["refused"]=["blank sky","parallel","camera changed before repaint","letterbox"]
# Packed lamps on modular cells cannot be silently rounded.
w.set_tool("Lamp")
for axis,val in dict(x=x+4096,y=13000,z=z+4096).items():
    r.fields[axis].setText(str(val))
r.apply()
assert not w.history
r.fields["y"].setText("16384")
r.apply()
assert len(w.history)==1 and w.p["version"]==3 and w.p["blocks"]==original["blocks"]
w.undo(False)
assert w.p==original
out["v3Lamp"]="refused 13000, accepted 16384 and restored overrides"
w.close()

w=a.open_map("relay-shift")
w.select("relay")
w.focus()
v=w.perspective
v.timer.stop()
v.clock_at=lambda now:11100
a.pump(6)
# Paired alpha test on the actual textured relay model. Force opacity in
# an isolated control pass only to count pixels where a hole changes the hit.
def read():
    ids,codes,depth,*_=v.read_region(0,0,v.width(),v.height())
    return codes == ids.index("relay")+1
normal=read()
v.make_current()
v.release_meshes()
upload=v.preview.upload
def opaque(mat,width,height,rgba,indices):
    data=bytearray(rgba)
    data[3::4]=bytes([255])*(len(data)//4)
    return upload(mat,width,height,bytes(data),indices)
with patch.object(v.preview,"upload",opaque):
    full=read()
out["cutout"] = dict(normal=int(normal.sum()), opaque=int(full.sum()), holes=int((full & ~normal).sum()))
v.make_current()
v.release_meshes()
def cutout(mat,width,height,rgba,indices):
    data=bytearray(rgba)
    # Deliberate transparent stripes as a controlled glass/cutout fixture.
    if mat is not None:
        data[3::8] = bytes(len(data[3::8]))
    return upload(mat,width,height,bytes(data),indices)
with patch.object(v.preview,"upload",cutout):
    stripes=read()
out["cutout"]["syntheticHoles"] = int((normal & ~stripes).sum())
assert out["cutout"]["syntheticHoles"] > 0
print(out["cutout"])
assert normal.any() and not w.history
w.close()
out["surfaceEnabled"]=False
a.dump("surface",out)

