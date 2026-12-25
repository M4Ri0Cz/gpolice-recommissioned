#!/usr/bin/python3
"""Render the three demo camera positions with a private software GL context."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--output",type=Path,required=True)
parser.add_argument("--inside",action="store_true",help=argparse.SUPPRESS)
args=parser.parse_args()
out=args.output.resolve()

if not args.inside:
    out.mkdir(parents=True,exist_ok=False)
    home=out/"home";cfg=home/"config";cfg.mkdir(parents=True)
    run=out/"runtime";run.mkdir(mode=0o700)
    env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(cfg),XDG_RUNTIME_DIR=str(run),WOJ_CONFIG=str(cfg/"private.ini"),
             GPED_NO_SETTINGS="1",LIBGL_ALWAYS_SOFTWARE="1",GDK_BACKEND="x11",SDL_AUDIODRIVER="dummy",NO_AT_BRIDGE="1")
    for key in ("WAYLAND_DISPLAY","DBUS_SESSION_BUS_ADDRESS","DISPLAY"):env.pop(key,None)
    subprocess.run(["xvfb-run","-a","-s","-screen 0 1400x900x24 -nolisten tcp",sys.executable,__file__,"--inside","--output",str(out)],check=True,env=env)
    sys.exit()

sys.path[:0]=[str(ROOT/"editor"),str(ROOT)]
import gi
gi.require_version("Gtk","3.0")
gi.require_version("Gdk","3.0")
from gi.repository import Gtk,GLib
from window import Studio
from project import load
from perspective import sky_batches,block_mesh
from preview_lighting import sequence,orbital_level,detail_chain
from orbital import sky_scene
from PIL import Image
import numpy as np

def pump(seconds):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        GLib.MainContext.default().iteration(False);time.sleep(.005)

def descendants_of(parent):
    for child in parent.get_children():
        yield child
        if isinstance(child,Gtk.Container):yield from descendants_of(child)

def operate_dialog(open_dialog,operate):
    errors=[]
    def callback():
        dialog=next(w for w in Gtk.Window.list_toplevels() if isinstance(w,Gtk.Dialog) and w.get_visible())
        def descendants(parent):
            for child in parent.get_children():
                yield child
                if isinstance(child,Gtk.Container):yield from descendants(child)
        widgets=list(descendants(dialog.get_content_area()))
        try:response=operate(dialog,widgets)
        except Exception as exc:
            errors.append(exc);response=Gtk.ResponseType.CANCEL
        dialog.response(response)
        return False
    def timeout():
        for dialog in Gtk.Window.list_toplevels():
            if isinstance(dialog,Gtk.Dialog) and dialog.get_visible():
                errors.append(RuntimeError("Dialog did not accept the edited fields"))
                dialog.response(Gtk.ResponseType.CANCEL)
        return False
    timer=GLib.timeout_add_seconds(8,timeout)
    GLib.timeout_add(200,callback)
    open_dialog()
    if not errors:GLib.source_remove(timer)
    if errors:raise errors[0]

results={}
for name in ("urban-clearance","gate-watch","orbital-formation"):
    path=ROOT/"examples/gped"/(name+".gped")
    host=Studio(load(path),path);host.workspace.layout("Single");host.workspace.show_view("3d");host.show_all()
    cam=host.perspective;player=host.scene["player"];k=host.k
    cam.eye=np.array([player[a] for a in "xyz"])/16384
    cam.yaw=player["yaw"]*np.pi/32768;cam.pitch=0
    row=results[name]={}
    for mode in ("editor","flight") if k.grid else ("editor",):
        host.flight_fog.set_active(mode=="flight")
        cam.queue_render();pump(1)
        assert cam.get_error() is None and cam.failure is None,(cam.get_error(),cam.failure)
        subprocess.run(["import","-window","root",str(out/f"{name}-{mode}.png")],check=True)
    if k.grid:
        pics=[np.array(Image.open(out/f"{name}-{mode}.png").convert("RGB")) for mode in ("editor","flight")]
        row["fog_pixel_difference"]=int(np.any(pics[0]!=pics[1],axis=2).sum())
        assert row["fog_pixel_difference"]>200
        if name=="gate-watch":
            tile=next(iter(host.p["cells"].values()))[0] if host.p["cells"] else 0
            original=block_mesh(k,(tile,(),0,()))
            lamp=((65536,16384,65536,0x7c00,65535),)
            lit=block_mesh(k,(tile,(),0,lamp))
            row["lamp_changed_vertices"]=sum(int(np.any(buf[:,5:]!=lit[m][:,5:],axis=1).sum()) for m,buf in original.items())
            if not row["lamp_changed_vertices"]:
                for tile in range(k.block_count):
                    original=block_mesh(k,(tile,(),0,()))
                    lit=block_mesh(k,(tile,(),0,lamp))
                    row["lamp_changed_vertices"]=sum(int(np.any(buf[:,5:]!=lit[m][:,5:],axis=1).sum()) for m,buf in original.items())
                    if row["lamp_changed_vertices"]:break
            assert row["lamp_changed_vertices"]>0
    else:
        row["sky_vertices"]=[sum(len(v) for v in sky_batches(k,layer).values()) for layer in ("stars",1,0)]
        assert row["sky_vertices"][0]==371 and all(row["sky_vertices"])
        for part in sky_scene(k).objects:
            chain=detail_chain(k,part.model)
            if len(chain)>1:
                limit=chain[0][1]
                assert orbital_level(chain,(limit,0,0))==0 and orbital_level(chain,(limit+1,0,0))==1
                row["lod_boundary"]=[part.model,limit,chain[1][0]]
                break
    cam.make_current()
    for material in k.binding:
        seq=sequence(k,material)
        if seq and len(set(seq[1]))>1:
            step,frames=seq
            cam.material_clock=0;first=cam.texture(k,material)
            idx=next(i for i,v in enumerate(frames) if v!=frames[0])
            cam.material_clock=step*idx
            assert cam.texture(k,material)!=first
            cam.material_clock=step*len(frames)
            assert cam.texture(k,material)==first
            row["animated_material"]=[material,step,len(frames),idx]
            break
    if name=="orbital-formation":
        from orbital import layout
        def edit_sector(action):
            def edit(dialog,widgets):
                choice,sky,stars=[w for w in widgets if isinstance(w,Gtk.ComboBox)]
                x,y,z,radius=[w for w in widgets if isinstance(w,Gtk.SpinButton)]
                if action=="resize":
                    radius.set_value(2000000)
                elif action=="refuse":
                    # Strand the player, read the refusal, then change row.
                    x.set_value(8388607)
                    def refusal():
                        return [w.get_text() for w in descendants_of(dialog) if isinstance(w,Gtk.Label) and "outside" in w.get_text()]
                    def follow():
                        shown=refusal()
                        choice.set_active(len(layout(k,host.p)));pump(.05)
                        row["sector_refusal"]=[shown,refusal()]
                        dialog.response(Gtk.ResponseType.CANCEL);return False
                    GLib.timeout_add(300,follow)
                elif action=="add":
                    choice.set_active(len(layout(k,host.p)))
                    radius.set_value(180000);x.set_value(850000);y.set_value(85000);z.set_value(495000)
                    sky.set_active(3);stars.set_active(6)
                    pump(.1)
                    subprocess.run(["import","-window","root",str(out/"sector-dialog.png")],check=True)
                else:
                    choice.set_active(1);return 2
                return Gtk.ResponseType.OK
            operate_dialog(host.orbital_sectors,edit)
        for action,count in (("resize",1),("refuse",1),("add",2),("remove",1)):
            edit_sector(action)
            rows=host.p["sectors"]
            assert len(rows)==count and rows[0]["radius"]==2000000
            if action=="refuse":
                shown,cleared=row["sector_refusal"]
                assert len(shown)==1 and not cleared,row["sector_refusal"]
                assert rows[0]["x"]!=8388607
            if action=="add":assert rows[1]==dict(source=None,x=850000,y=85000,z=495000,radius=180000,
                                                background="gp2/story/28",stars="gp2/bonus/14")
        row["sector_dialog"]=["resize","refuse","add","remove"]
    host.hide();host.destroy()
path=ROOT/"examples/gped/relay-gp2.gped"
host=Studio(load(path),path);host.show_all()
def choose(dialog,widgets):
    combos=[w for w in widgets if isinstance(w,Gtk.ComboBox)]
    tree=next(w for w in widgets if isinstance(w,Gtk.TreeView))
    number=next(w for w in widgets if isinstance(w,Gtk.SpinButton))
    # A clamped kit number must not list the target's actors twice.
    actors=sum(o["kind"]=="actor" for o in host.k.entities.values())
    combos[0].set_active(1);number.set_value(33);pump(.15)
    combos[0].set_active(0);pump(.15)
    assert number.get_value_as_int()==30 and len(tree.get_model())==actors,(number.get_value_as_int(),len(tree.get_model()),actors)
    results["actor_chooser_clamp"]={"listed":len(tree.get_model()),"actors":actors}
    combos[0].set_active(1);number.set_value(1);pump(.15)
    use=dialog.get_widget_for_response(Gtk.ResponseType.OK)
    for key,enabled in (("obj5",False),("obj30",True)):
        item=next(r for r in tree.get_model() if r[0]=="gp1/story/1/"+key)
        tree.get_selection().select_path(item.path);pump(.15)
        assert use.get_sensitive()==enabled
        expected="sound bank" if enabled else "Class 4"
        assert any(expected in w.get_text() for w in widgets if isinstance(w,Gtk.Label))
        subprocess.run(["import","-window","root",str(out/("actor-compatible.png" if enabled else "actor-refused.png"))],check=True)
    return Gtk.ResponseType.OK
operate_dialog(host.campaign_actor,choose)
assert host.actor_ref=="gp1/story/1/obj30"
results["actor_chooser"]={"accepted":host.actor_ref,"refused":"gp1/story/1/obj5"}
host.hide();host.destroy()
# Story 25 has single-detail pieces as well as terminal distance cutoffs.
assert any("animated_material" in row for row in results.values())
(out/"report.json").write_text(json.dumps(results,indent=2))
