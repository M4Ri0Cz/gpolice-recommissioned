#!/usr/bin/python3
"""Exercise GTK and native X11 coordinates on a new private virtual display."""
import argparse
from pathlib import Path
import json
import os
import subprocess
import sys
import time
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/"editor"),str(ROOT)]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--screen",default="1366x768")
    parser.add_argument("--gtk-scale",choices=(1,2),type=int,default=1)
    parser.add_argument("--editor-scale",default="Auto")
    parser.add_argument("--authoring",action="store_true",help="Exercise selection, grouping and crash recovery")
    parser.add_argument("--inner",action="store_true",help=argparse.SUPPRESS)
    args=parser.parse_args()
    dest=args.output.resolve()
    if not args.inner:
        dest.mkdir(parents=True,exist_ok=False)
        home=dest/"home";cfg=home/"config";runtime=home/"runtime"
        cfg.mkdir(parents=True);runtime.mkdir(mode=0o700)
        from media import PC_ROOT
        env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(cfg),XDG_CACHE_HOME=str(home/"cache"),
                 XDG_DATA_HOME=str(home/"data"),XDG_STATE_HOME=str(home/"state"),XDG_RUNTIME_DIR=str(runtime),
                 GPED_GP1_ROOT=str(PC_ROOT),SDL_AUDIODRIVER="dummy",LIBGL_ALWAYS_SOFTWARE="1",NO_AT_BRIDGE="1",
                 GDK_BACKEND="x11",GDK_SCALE=str(args.gtk_scale),WOJ_CONFIG=str(cfg/"private.ini"))
        for key in ("DISPLAY","WAYLAND_DISPLAY","DBUS_SESSION_BUS_ADDRESS","SESSION_MANAGER"):env.pop(key,None)
        subprocess.run(["xvfb-run","-a","-s",f"-screen 0 {args.screen}x24 -nolisten tcp",
                        sys.executable,__file__,*sys.argv[1:],"--inner"],check=True,env=env)
        return
    import gi
    gi.require_version("Gtk","3.0");gi.require_version("Gdk","3.0")
    from gi.repository import GLib,Gtk
    from window import Studio
    from project import load
    from widgets import script_dialog
    import display_style as ui
    def pump(sec=.12):
        until=time.monotonic()+sec
        while time.monotonic()<until:
            GLib.MainContext.default().iteration(False);time.sleep(.002)
    def wait(predicate,seconds):
        end=time.monotonic()+seconds
        while not predicate():
            if time.monotonic()>end:raise RuntimeError("Display verification timed out")
            pump()
    def xdo(*opts):
        subprocess.run(["xdotool",*map(str,opts)],check=True)
        pump()
    def shot(name):
        subprocess.run(["import","-window","root",str(dest/(name+".png"))],check=True)
    def point(widget,xy):
        offset=widget.translate_coordinates(host,0,0)
        _,x,y=host.get_window().get_origin();s=host.get_scale_factor()
        return tuple(round((a+b+c)*s) for a,b,c in zip((x,y),offset,xy))
    def move(widget,xy):
        xdo("mousemove",*point(widget,xy))
    def drag(widget,start,end,modifier=None):
        move(widget,start)
        if modifier:xdo("keydown",modifier)
        xdo("mousedown",1);move(widget,end);xdo("mouseup",1)
        if modifier:xdo("keyup",modifier)
    def project(point):
        cam=host.perspective
        x,y,_,w=cam.matrix@[*[v/16384 for v in point],1.]
        return (x/w+1)*cam.get_allocated_width()/2,(1-y/w)*cam.get_allocated_height()/2
    def pose():
        return tuple(host.scene["survey"][k] for k in "xyz")
    ui.install()
    if args.editor_scale!="Auto":
        ui.save(args.editor_scale)
        assert ui.read()==args.editor_scale
    mapfile=ROOT/"examples/gped/relay-gp2.gped"
    host=Studio(load(mapfile),mapfile)
    def error(msg):raise RuntimeError(str(msg))
    host.error=error;host.workspace.layout("Single");host.show_all();pump(.8);host.map.fit();pump(.3);shot("plan")
    report={"screen":args.screen,"window":list(host.get_size()),"gtk_scale":host.get_scale_factor(),
            "ui_setting":ui.setting,"ui_factor":ui.factor}
    def capture_dialog():
        d=next(win for win in Gtk.Window.list_toplevels() if win.get_title()=="Mission script" and win.get_visible())
        shot("dialog")
        apply=d.get_widget_for_response(Gtk.ResponseType.OK);p=apply.translate_coordinates(d,0,0)
        report["dialog_action"]=[*p,apply.get_allocated_width(),apply.get_allocated_height()]
        report["dialog_size"]=list(d.get_size())
        d.response(Gtk.ResponseType.CANCEL)
        return False
    GLib.timeout_add(400,capture_dialog);script_dialog(host);pump()
    w,h=ui.area(host).width,ui.area(host).height
    assert host.get_size()[0]<=w and host.get_size()[1]<=h,report
    assert report["dialog_size"][0]<=w and report["dialog_size"][1]<=h,report
    x,y,bw,bh=report["dialog_action"]
    assert x>=0 and y>=0 and x+bw<=report["dialog_size"][0] and y+bh<=report["dialog_size"][1],report
    host.select("survey");host.focus();host.select(None);pump()
    x,y,z=pose();start=host.map.screen(x,z)
    move(host.map,start);xdo("click",1);assert host.selected=="survey"
    target=host.snapped(x+8192,z+12288)
    drag(host.map,start,host.map.screen(*target));assert pose()==(target[0],y,target[1]),pose()
    report["plan_pose"]=pose()
    host.switch_view();pump(.8);host.select(None);pump()
    cam=host.perspective
    start=project(pose());move(cam,start);xdo("click",1)
    if host.selected!="survey":
        shot("pick-failed")
        raise AssertionError((start,point(cam,start),host.selected,cam.pick,cam.get_allocation(),host.tool))
    x,y,z=pose();target=(x+8192,y,z+8192)
    drag(cam,start,project(target),"ctrl");assert pose()==target,(pose(),target)
    start=project(pose());drag(cam,start,(start[0],start[1]-26),"alt")
    assert pose()[1]>y and pose()[1]%host.snap==0
    report["perspective_pose"]=pose();shot("perspective")
    host.path=dest/"edited.gped";assert host.save()
    assert tuple(load(host.path)["objects"]["survey"][a] for a in "xyz")==pose()
    host.play_btn.clicked()
    try:
        wait(lambda:host.playview.window is not None,90)
        def geometry():
            surface=host.playview.surface;g=host.playview.window.get_geometry();s=surface.get_scale_factor()
            return (g.width,g.height),(surface.get_allocated_width()*s,surface.get_allocated_height()*s)
        wait(lambda:geometry()[0]==geometry()[1],5)
        report["embed_before"]=geometry()[0]
        cw,ch=host.get_size();host.resize(cw-96,ch-70);pump(.5)
        wait(lambda:geometry()[0]==geometry()[1] and geometry()[0]!=report["embed_before"],8)
        report["embed_after"]=geometry()[0]
        xdo("windowfocus",host.playview.window.id);xdo("key","ctrl+Escape")
        wait(lambda:host.child is None,8)
        assert host.get_focus() is cam and host.root_stack.get_visible_child_name()=="editor"
        host.select(None);pump();move(cam,project(pose()));xdo("click",1);assert host.selected=="survey"
        report["return_pick"]=host.selected
    finally:
        if host.child:host.stop();host.poll()
    if args.authoring:
        from perspective import batches,UNIT
        from media import resolve
        import recovery
        def control(widget,cls,predicate):
            if isinstance(widget,cls) and predicate(widget):return widget
            for child in widget.get_children() if isinstance(widget,Gtk.Container) else []:
                found=control(child,cls,predicate)
                if found:return found
        def button(name):
            control(host.ins,Gtk.Button,lambda w:w.get_label()==name).clicked();pump()
        host.switch_view();host.select("survey");host.focus();pump()
        def spot(key):
            o=host.scene[key];return host.map.screen(o["x"],o["z"])
        move(host.map,spot("relay"));xdo("keydown","Shift_L","click",1,"keyup","Shift_L")
        assert set(host.selection)=={"relay","survey"},host.selection
        host.select(None);pump()
        a,b=spot("relay"),spot("survey")
        drag(host.map,(min(a[0],b[0])-20,min(a[1],b[1])-20),(max(a[0],b[0])+20,max(a[1],b[1])+20))
        assert {"relay","survey"}<=set(host.selection),host.selection
        report["box_selection"]=host.selection
        host.select_many(["relay","survey"]);pump()
        before={k:[host.scene[k][a] for a in "xyz"] for k in host.selection}
        host.axis.set_active(1);start=spot("survey")
        drag(host.map,start,(start[0]+42,start[1]-35))
        dx=pose()[0]-before["survey"][0]
        assert dx and all([host.scene[k][a] for a in "xyz"]==[x+dx,y,z] for k,(x,y,z) in before.items())
        host.undo(False);assert all([host.scene[k][a] for a in "xyz"]==v for k,v in before.items())
        control(host.ins,Gtk.Entry,lambda w:w.get_placeholder_text()=="Placement group name").set_text("Survey pair")
        button("Save placement group");host.path=dest/"group.gped";assert host.save()
        host.install(load(host.path),host.path);host.workspace.group_button.clicked();assert set(host.selection)==set(before)
        host.duplicate();assert len(host.selection)==2 and set(host.selection).isdisjoint(before)
        copies=list(host.selection);host.delete();assert set(copies).isdisjoint(host.scene)
        host.undo(False);assert set(copies)<=host.scene.keys()
        host.undo(False);assert set(copies).isdisjoint(host.scene)
        report["group"]={"axis_x_delta":dx,"saved":before,"duplicated":copies}
        # Import through the same choose/confirm path a designer uses, into the other game.
        saved_group=host.path
        host.install(load(ROOT/"examples/gped/relay-gp1.gped"),None)
        prior=host.choose_file;host.choose_file=lambda _:saved_group
        def place_import():
            d=next(w for w in Gtk.Window.list_toplevels() if w.get_title()=="Import placement group")
            d.response(Gtk.ResponseType.OK);return False
        host.select("survey");anchor=dict(host.scene["survey"])
        GLib.timeout_add(250,place_import);host.workspace.actions["Import placement group…"].activate()
        host.choose_file=prior
        imported=host.p["placement_groups"]["Survey pair"]
        assert list(host.selection)==imported
        assert all(host.scene[imported[0]][a]==anchor[a] for a in "xyz")
        assert host.scene[imported[0]]["asset"]==load(saved_group)["props"]["relay"]["asset"]
        host.path=dest/"imported.gped";assert host.save()
        assert load(host.path)["placement_groups"]["Survey pair"]==imported
        host.undo(False);assert "placement_groups" not in host.p
        report["group"]["imported_into_pc"]=imported
        from project import entities
        donor=load(saved_group)
        donor_actor=next(k for k,o in entities(donor).items() if o.get("kind")=="actor")
        donor["placement_groups"]["Crew"]=[donor_actor,"survey"]
        try:host.place_group(donor,"Crew")
        except RuntimeError as exc:assert "same game and mission kit" in str(exc)
        else:raise AssertionError("Foreign actor template imported")
        assert "placement_groups" not in host.p
        host.install(load(saved_group),saved_group)
        host.select("survey");host.place_group(donor,"Crew")
        actor_id=host.p["placement_groups"]["Crew"][0]
        assert host.p["objects"][actor_id]["template"]==entities(donor)[donor_actor]["template"]
        assert f"Appear {actor_id}" in host.p["script"]
        host.undo(False);assert "Crew" not in host.p["placement_groups"]
        report["group"]["actor_template"]="same-kit deployment and foreign-kit rejection checked"
        host.select("relay");host.translate(0,196608,0);host.switch_view();host.focus();pump()
        obj=host.scene["relay"];centre=np.array([obj[a] for a in "xyz"])
        cam.eye=centre/UNIT+(cam.eye-centre/UNIT)*.40;cam.queue_render();host.select(None);pump(.4)
        material=batches(*resolve(obj["asset"],"SHP"))
        points=[project(centre+tri.mean(axis=0)*UNIT) for vertices in material.values()
                for tri in vertices[:,:3].reshape(-1,3,3)]
        for spot_xy in points:
            if not(1<spot_xy[0]<cam.get_allocated_width()-1 and 1<spot_xy[1]<cam.get_allocated_height()-1):continue
            distance=min(np.hypot(x-spot_xy[0],y-spot_xy[1]) for x,y,_,_ in cam.pick)
            if distance>ui.size(14) and cam.geometry_at(*spot_xy)=="relay":break
        else:raise AssertionError("No visible tower face away from the marker")
        move(cam,spot_xy);xdo("click",1);assert host.selected=="relay"
        report["surface_pick"]={"id":host.selected,"logical_xy":spot_xy,"closest_marker_px":distance};shot("surface-pick")
        # Move an identical mesh along the camera ray so both surfaces project onto this face.
        eye=cam.eye*UNIT
        hit_ray=np.linalg.inv(cam.matrix)@np.array([2*spot_xy[0]/cam.get_allocated_width()-1,
                              1-2*spot_xy[1]/cam.get_allocated_height(),0,1])
        ray=hit_ray[:3]/hit_ray[3]*UNIT-eye
        delta=np.rint(-ray/np.linalg.norm(ray)*18000).astype(int)
        host.duplicate();front=host.selected
        host.translate(*(int(d)+int(old)-host.scene[front][a] for a,d,old in zip("xyz",delta,centre)))
        host.select(None);pump()
        assert cam.geometry_at(*spot_xy)==front
        move(cam,spot_xy);xdo("click",1);assert host.selected==front
        host.delete();pump()
        assert cam.geometry_at(*spot_xy)=="relay"
        move(cam,spot_xy);xdo("click",1);assert host.selected=="relay"
        report["surface_pick"]["overlap_order"]=[front,"relay"]
        if ui.setting=="Auto":
            prefs=Gtk.Settings.get_default();old=prefs.get_property("gtk-xft-dpi");previous=ui.factor
            prefs.set_property("gtk-xft-dpi",120*1024);pump(.4);assert previous!=ui.factor
            report["live_desktop_font_dpi"]=[previous,ui.factor]
            host.select(None);pump();move(cam,project(centre));xdo("click",1);assert host.selected=="relay"
            prefs.set_property("gtk-xft-dpi",old);pump()
        assert not recovery.available()
        code="import os,sys;from recovery import Recovery;from project import load;p=load(sys.argv[1]);p['title']='Recovered private map';r=Recovery();r.write(p);os._exit(7)"
        result=subprocess.run([sys.executable,"-c",code,str(host.path)],env=dict(os.environ,PYTHONPATH=str(ROOT/"editor")+os.pathsep+str(ROOT)))
        assert result.returncode==7 and len(recovery.available())==1
        assert host.save();original=host.path
        def accept():
            d=next(w for w in Gtk.Window.list_toplevels() if w.get_title()=="Recover unsaved map")
            d.response(Gtk.ResponseType.OK);return False
        GLib.timeout_add(250,accept);host.recover()
        assert host.p["title"]=="Recovered private map" and host.path is None and not recovery.available()
        assert load(original)["title"]!=host.p["title"]
        host.path=dest/"recovered.gped";assert host.save()
        report["recovery"]={"crash_status":7,"title":load(host.path)["title"],"source_title":load(original)["title"]}
    (dest/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(report,flush=True)


if __name__=="__main__":main()
