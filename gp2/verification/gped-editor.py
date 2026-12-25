#!/usr/bin/python3
"""Exercise GPed and the owned native game window on an isolated Xvfb display."""
import argparse
from contextlib import ExitStack
import json
import os
from pathlib import Path
import shutil
import subprocess
import struct
import sys
import tempfile
import time

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"editor"))


def main():
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument("map",type=Path)
    arg.add_argument("--output",type=Path,required=True)
    arg.add_argument("--pc-outcome",choices=("success","failure"),default="success")
    arg.add_argument("--pc-objective-mask",type=lambda text:int(text,0),default=1)
    arg.add_argument("--pc-orders",type=int,nargs="+",help="sample OEM MOB orders and lap registers for these identities")
    arg.add_argument("--pc-attachment",type=int,help="sample the class-1 engine attachment of this OEM mission identity")
    arg.add_argument("--pc-result",action="store_true",help="wait for the PC engine's success or failure end state")
    arg.add_argument("--pc-frontend",action="store_true",help="continue through end of flight into the original PC frontend")
    arg.add_argument("--pc-failed-label",help="verify this complete objective label in the displayed PC failure report")
    arg.add_argument("--debug-counter",help="sample a named PC Count in flight and photograph its debugger")
    arg.add_argument("--debug-event",help="capture a fired named event in the editor after the PC flight")
    arg.add_argument("--move-object",nargs=3,metavar=("ID","X","Z"),
                     help="move the selected object on the private copy before saving")
    arg.add_argument("--libraries",type=Path,help="use only these recipient library preferences in the private home")
    arg.add_argument("--exact-map",action="store_true",help="undo the temporary waypoint before saving and flying")
    args=arg.parse_args()
    base=args.output.resolve()
    base.mkdir(parents=True,exist_ok=False)
    home=base/"home";config=home/"config";config.mkdir(parents=True)
    if args.libraries:
        (config/"gped").mkdir()
        shutil.copyfile(args.libraries,config/"gped/libraries.json")
        for key in ("GPED_GP1_ROOT","GPED_GP1_DATA","WOJ_CUE","WOJ_NATIVE_BINARY","GPED_NO_SETTINGS"):
            os.environ.pop(key,None)
    else:
        from media import PC_ROOT
        os.environ["GPED_GP1_ROOT"]=str(PC_ROOT)
    runtime=base/"runtime";runtime.mkdir(mode=0o700)
    with ExitStack() as pool:
        display=pool.enter_context(tempfile.TemporaryFile())
        server=subprocess.Popen(["Xvfb","-displayfd",str(display.fileno()),"-screen","0","1400x900x24",
                                 "-nolisten","tcp"],pass_fds=(display.fileno(),))
        def end_display():
            server.terminate();server.wait(timeout=8)
        pool.callback(end_display)
        deadline=time.monotonic()+8
        while display.tell()==0:
            if time.monotonic()>deadline or server.poll() is not None:raise RuntimeError("Private X display failed")
            time.sleep(.04)
        display.seek(0)
        os.environ.update(HOME=str(home),XDG_CONFIG_HOME=str(config),XDG_RUNTIME_DIR=str(runtime),
                          XDG_CACHE_HOME=str(home/"cache"),XDG_DATA_HOME=str(home/"data"),XDG_STATE_HOME=str(home/"state"),
                          DISPLAY=":"+display.read().decode().strip(),GDK_BACKEND="x11",SDL_VIDEODRIVER="x11",
                          LIBGL_ALWAYS_SOFTWARE="1",NO_AT_BRIDGE="1",SDL_AUDIODRIVER="dummy")
        os.environ.pop("WAYLAND_DISPLAY",None)
        from media import PC_ROOT
        from project import load
        p=load(args.map)
        if p["game"]=="gp1":
            sys.path.insert(0,str(PC_ROOT/"scripts"))
            from private_audio import PrivateAudio
            audio=pool.enter_context(PrivateAudio(base/"audio"))
            for key in ("PULSE_SERVER","XDG_RUNTIME_DIR","PIPEWIRE_REMOTE","PULSE_COOKIE","PULSE_SINK","PULSE_SOURCE","ALSA_CONFIG_PATH"):
                if key in audio.env:os.environ[key]=audio.env[key]
            os.environ["SDL_AUDIODRIVER"]="pulseaudio"
        import gi
        gi.require_version("Gtk","3.0")
        gi.require_version("Gdk","3.0")
        from gi.repository import Gdk,Gtk,GLib
        from window import Studio
        css=Gtk.CssProvider();css.load_from_path(str(ROOT/"editor/style.css"))
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(),css,Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
        host=Studio(p,args.map.resolve());host.show_all()
        def pump(sec=.05):
            until=time.monotonic()+sec
            while time.monotonic()<until:
                GLib.MainContext.default().iteration(False);time.sleep(.006)
        def until(test,seconds=100):
            limit=time.monotonic()+seconds
            while not test():
                if time.monotonic()>limit:raise RuntimeError("Timed out waiting for editor or native player")
                pump(.1)
        def shot(name):
            subprocess.run(["import","-window","root",str(base/(name+".png"))],check=True)
        def key(*args):subprocess.run(["xdotool",*args],check=True)
        def capture_debug(event_id, name):
            def widgets(widget):
                yield widget
                if isinstance(widget, Gtk.Container):
                    for child in widget.get_children():
                        yield from widgets(child)

            def select_event():
                dlg = next(w for w in Gtk.Window.list_toplevels()
                           if w.get_visible() and w.get_title() == "Mission debugger")
                picker = next(w for w in widgets(dlg) if isinstance(w, Gtk.ComboBoxText))
                picker.set_active_id(str(event_id))
                def capture():
                    labels = [w.get_text() for w in widgets(dlg) if isinstance(w, Gtk.Label)]
                    (base / (name + ".txt")).write_text("\n".join(labels))
                    shot(name)
                    dlg.response(Gtk.ResponseType.CANCEL)
                    return False
                GLib.timeout_add(550, capture)
                return False
            GLib.timeout_add(150, select_event)
            host.debugger()

        errors=[]
        def error(message):
            errors.append(str(message))
            raise RuntimeError(str(message))
        host.error=error
        try:
            host.workspace.layout("Single");host.workspace.show_view("plan")
            pump(1);shot("plan");host.switch_view();pump(2)
            if host.perspective.failure or host.perspective.get_error():raise RuntimeError("3D renderer failed")
            shot("perspective");host.switch_view()
            if args.move_object:
                name,x,z=args.move_object
                host.select(name);host.move_selected(int(x),int(z))
                assert (host.scene[name]["x"],host.scene[name]["z"])==(int(x),int(z))
                host.focus();pump(.1);shot("revision")
            # Place a waypoint, round trip history, save, reopen and compile using the visible controls.
            host.set_tool("Waypoint");player=host.scene["player"]
            host.place(player["x"]+8192,player["z"]+8192)
            marker=host.selected
            assert marker in host.p["objects"]
            host.undo(False);assert marker not in host.p["objects"]
            host.undo(True);assert marker in host.p["objects"]
            if args.exact_map:host.undo(False)
            host.path=base/"edited.gped";assert host.save();host.install(load(host.path),host.path)
            assert (marker in host.scene)==(not args.exact_map)
            host.check();assert host.status.get_text().startswith("Check passed")
            host.play_btn.clicked();until(lambda:host.playview.window is not None)
            until(lambda:host.playview.window.get_geometry().width>=640,10)
            game=host.playview.window
            tree=subprocess.check_output(["xwininfo","-tree","-id",str(host.get_window().get_xid())],text=True)
            (base/"embedded.txt").write_text(tree)
            assert hex(game.id) in tree
            key("windowfocus",str(game.id))
            if p["game"]=="gp1":
                from observe_native import NativeObserver
                observer=NativeObserver(host.child.pid,PC_ROOT/"build/gpolice-native")
                def guest_bytes(address,length):
                    base_ptr=int.from_bytes(os.pread(observer.fd,8,observer.pointer_address),"little")
                    return os.pread(observer.fd,length,base_ptr+address)
                try:
                    if p["mission"]!=1:
                        # Observe our own child's selector. Use normal keyboard input to
                        # choose a kit before the original New Mission / briefing flow.
                        executable=PC_ROOT/"build/gpolice-native"
                        symbols=[s.split() for s in subprocess.check_output(
                            ["nm","-S","--defined-only",str(executable)],text=True).splitlines()]
                        local, = [int(s[0],16) for s in symbols if len(s)==4 and s[3]=="s" and int(s[1],16)==460]
                        base_symbol, = [int(s[0],16) for s in symbols if len(s)==4 and s[3]=="g_mem_base"]
                        address=observer.pointer_address-base_symbol+local
                        def debug_words():
                            return struct.unpack("<12I",os.pread(observer.fd,48,address))
                        def tap(name):
                            key("keydown",name);pump(.15);key("keyup",name);pump(.2)
                        deadline=time.monotonic()+30
                        while time.monotonic()<deadline:
                            pump(.2)
                            if debug_words()[11]:
                                tap("l")
                                if debug_words()[0]==2:break
                            menu=guest_bytes(0x506c1c,4)
                            tap("Return" if int.from_bytes(menu,"little")==0x506b7a else "Escape")
                        else:raise RuntimeError("OEM level selector did not open")
                        tens,units=divmod(p["mission"]-1,10)
                        for name in ["Right"]*tens+["Down"]*units+["Return","Return"]:tap(name)
                    start=time.monotonic();last=start-2;flying=False;brief=False;state={}
                    mask=args.pc_objective_mask
                    field="objectives_completed_5321b8" if args.pc_outcome=="success" else "objectives_failed_5321ac"
                    expected_result=4 if args.pc_outcome=="success" else 5
                    counter_id = next((i for i, (_, name) in host.debug.lines.items()
                                       if name == args.debug_counter), None)
                    if args.debug_counter and counter_id is None:
                        raise ValueError(f"Unknown Count event {args.debug_counter}")
                    orders = []
                    poses = []
                    samples = []
                    while time.monotonic()-start<80:
                        pump(.12)
                        if not host.child or host.child.poll() is not None:raise RuntimeError("PC player exited")
                        state=observer.read() or {}
                        if args.pc_orders and state.get("mission_objects"):
                            word=lambda addr:int.from_bytes(guest_bytes(addr,4),"little")
                            actors=[]
                            for a in state["mission_objects"]:
                                if a["id"] not in args.pc_orders:continue
                                rec=int(a["record"],16)
                                actors.append(dict(id=a["id"],category=a["category"],live=a["present"],xyz=a.get("position"),
                                                   order=guest_bytes(rec+0x2a,1)[0],target=word(rec+0x2c)))
                            if actors:orders.append(dict(clock=state["simulation_time_509e90"],special=word(0x532258),
                                lap=word(0x531630),last=word(0x531634),timed=word(0x531638),actors=actors))
                        if args.pc_attachment is not None:
                            # OEM 409c1e and 416c4f supply distinct class controller arrays.
                            # 40131f stores the owner, 401914..1922 the scale bounds.
                            for actor in state.get("mission_objects",[]):
                                if actor["id"]!=args.pc_attachment or not actor.get("object"):continue
                                owner=int(actor["object"],16)
                                try:
                                    for offset in (0x78,0x94):
                                        effect=int.from_bytes(guest_bytes(owner+offset,4),"little")
                                        if not effect or int.from_bytes(guest_bytes(effect+0x6c,4),"little")!=owner:continue
                                        low,high=struct.unpack("<2H",guest_bytes(effect+0xd8,4))
                                        scale=int.from_bytes(guest_bytes(effect+0xe0,2),"little")
                                        if low<=scale<=high and low<high:
                                            poses.append(dict(clock=state["simulation_time_509e90"],slot=offset,scale=scale,low=low,high=high))
                                except (OSError,struct.error):pass
                        if counter_id is not None and "flags" in host.debug.data:
                            data = host.debug.data
                            remaining = data["counts"].get(str(counter_id))
                            value = dict(flags=data["flags"], remaining=remaining)
                            if not samples or value != samples[-1]:
                                samples.append(value)
                                (base / "counter-trace.json").write_text(json.dumps(samples, indent=2))
                            if remaining is not None and not (base / "counter.png").exists():
                                capture_debug(counter_id, "counter")
                                key("windowfocus", str(game.id))
                        if int(state.get("objectives_defined_531fcc","0"),16)&mask==mask and state.get("simulation_time_509e90",0)>1000:
                            if not flying:
                                shot("flight");key("keydown","w");flying=True
                            if int(state.get(field,"0"),16)&mask==mask:
                                if not args.pc_result:break
                                # OEM 461d0a consumes the request and selects end mode 4 or 5.
                                state["mission_end_mode_507008"]=int.from_bytes(guest_bytes(0x507008,4),"little")
                                if state["mission_end_mode_507008"]==expected_result:break
                                key("keyup","w")
                        elif time.monotonic()-last>=1.15:
                            if not brief and time.monotonic()-start>5.5:shot("briefing");brief=True
                            key("key","Escape" if p["mission"]==1 and time.monotonic()-start<4 else "Return");last=time.monotonic()
                    key("keyup","w")
                    if int(state.get(field,"0"),16)&mask!=mask:
                        raise RuntimeError(f"PC objective mask {mask:#x} did not reach {args.pc_outcome}")
                    if args.pc_result and state.get("mission_end_mode_507008")!=expected_result:
                        raise RuntimeError(f"PC engine did not enter mission end state {expected_result}")
                    if args.pc_orders:(base/"orders.json").write_text(json.dumps(orders,indent=2))
                    if args.pc_attachment is not None:
                        (base/"attachment.json").write_text(json.dumps(poses,indent=2))
                        assert len({p["scale"] for p in poses})>1,"No changing attached scale on this aircraft"
                    (base/"flight.json").write_text(json.dumps(state,indent=2))
                    pump(2);shot("result")
                    if args.pc_frontend:
                        def returned_to_frontend():
                            if not host.child or host.child.poll() is not None:
                                raise RuntimeError("PC player exited during the debrief transition")
                            log=(host.run_dir/"play.log").read_text(errors="replace")
                            return "transition=return-to-menu" in log
                        until(returned_to_frontend,55)
                        pump(3)
                        frontend=observer.read()
                        assert frontend["player_pointer_531314"]=="0x0",frontend["player_pointer_531314"]
                        (base/"frontend.json").write_text(json.dumps(frontend,indent=2))
                        if args.pc_failed_label:
                            rows=guest_bytes(0x52c778,32*60)
                            labels=[rows[n:n+60].split(b"\0",1)[0].decode("latin1") for n in range(0,len(rows),60)]
                            assert args.pc_failed_label in labels,labels
                            (base/"failed-label.txt").write_text(args.pc_failed_label+"\n")
                            pump(13)
                        shot("debrief");key("key","Return");pump(2);shot("continue")
                        key("key","Return");pump(3);shot("menu")
                finally:observer.close()
            else:
                from PIL import Image,ImageChops,ImageStat
                baseline=Image.open(base/"plan.png").convert("RGB").crop((340,140,1000,690)).resize((50,40))
                def native_frame():
                    shot("flight")
                    pixels=Image.open(base/"flight.png").convert("RGB").crop((340,140,1000,690)).resize((50,40))
                    return max(ImageStat.Stat(ImageChops.difference(baseline,pixels)).mean)>16
                pump(2);key("keydown","w");pump(1.6);key("keyup","w")
                until(native_frame,45)
            (base/"native.log").write_bytes((host.run_dir/"play.log").read_bytes())
            if not host.child or host.child.poll() is not None:raise RuntimeError("PC or PAL player exited before returning to the editor")
            key("key","ctrl+Escape");until(lambda:host.child is None,10)
            assert host.root_stack.get_visible_child_name()=="editor" and (marker in host.scene)==(not args.exact_map)
            pump(.7);shot("return")
            if args.debug_event:
                trace=host.debug
                idx=next(i for i,(line,name) in trace.lines.items() if name==args.debug_event)
                assert idx in trace.data.get("latched",[]),trace.data
                (base/"debug.json").write_text(json.dumps(trace.data,indent=2))
                capture_debug(idx, "debugger")
            host.play_btn.clicked();until(lambda:host.playview.window is not None)
            pid=host.child.pid;host.playview.header.get_children()[1].clicked()
            until(lambda:host.child and host.child.pid!=pid and host.playview.window is not None)
            host.playview.header.get_children()[2].clicked();until(lambda:host.child is None)
            assert host.p==load(host.path)
            if errors:raise RuntimeError(errors[-1])
            print("Passed: plan, perspective, placement, undo, redo, save, reopen, check, embedded native flight, keyboard return, restart and stop.")
        finally:
            host.restart_requested=False
            if host.child:host.stop();host.poll()
            host.hide()


if __name__=="__main__":main()
