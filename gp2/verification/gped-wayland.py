#!/usr/bin/python3
"""Qualify the Wayland GTK play surface and both native players under a nested compositor."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import time
import tempfile

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--output",type=Path,required=True)
parser.add_argument("--inside",action="store_true",help=argparse.SUPPRESS)
args=parser.parse_args()
out=args.output.resolve()

def wait(test,seconds=70):
    until=time.monotonic()+seconds
    while time.monotonic()<until:
        if args.inside and "GLib" in globals():
            for _ in range(10):GLib.MainContext.default().iteration(False)
        value=test()
        if value:return value
        time.sleep(.02)
    raise RuntimeError("Timed out waiting for "+str(test))

if not args.inside:
    out.mkdir(parents=True,exist_ok=False)
    home=out/"home";cfg=home/"config";cfg.mkdir(parents=True)
    # sockaddr_un paths must fit in 108 bytes, even in a long checkout path.
    temp=tempfile.TemporaryDirectory(prefix="gped-wl-",dir="/tmp")
    runtime=Path(temp.name)
    env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(cfg),WOJ_CONFIG=str(cfg/"private.ini"),
             XDG_RUNTIME_DIR=str(runtime),GPED_NO_SETTINGS="1",LIBGL_ALWAYS_SOFTWARE="1",SDL_AUDIODRIVER="dummy")
    for name in ("DISPLAY","WAYLAND_DISPLAY","DBUS_SESSION_BUS_ADDRESS","SESSION_MANAGER"):env.pop(name,None)
    env.update(NO_AT_BRIDGE="1",GTK_USE_PORTAL="0",GIO_USE_VFS="local",PULSE_SERVER="unix:"+str(runtime/"no-audio"))
    subprocess.run(["xvfb-run","-a","-s","-screen 0 1600x1000x24 -nolisten tcp","dbus-run-session","--",
                    sys.executable,__file__,"--inside","--output",str(out)],env=env,check=True)
    temp.cleanup()
    sys.exit()

with (out/"compositor.log").open("w") as log:
    compositor=subprocess.Popen(["muffin","--wayland","--nested","--no-x11","--sm-disable"],stdout=log,stderr=subprocess.STDOUT)
try:
    def socket_ready():
        if compositor.poll() is not None:raise RuntimeError((out/"compositor.log").read_text())
        return next((p.name for p in Path(os.environ["XDG_RUNTIME_DIR"]).glob("wayland-*") if p.is_socket()),None)
    os.environ.update(WAYLAND_DISPLAY=wait(socket_ready,20),GDK_BACKEND="wayland")
    import gi
    gi.require_version("Gtk","3.0")
    from gi.repository import Gtk,Gdk,GLib
    sys.path[:0]=[str(ROOT/"editor"),str(ROOT)]
    from window import Studio
    from project import load
    backend=Gdk.Display.get_default().__class__.__name__
    assert backend.endswith("WaylandDisplay"),backend
    results={}
    for game in ("gp2","gp1"):
        path=ROOT/f"examples/gped/relay-{game}.gped"
        host=Studio(load(path),path);host.show_all()
        def report_error(err):
            raise RuntimeError(str(err))
        host.error=report_error
        print("Playing",game,flush=True)
        host.play()
        # Build progress stays on the editor page until the game window exists.
        building=host.root_stack.get_visible_child_name()
        assert building=="editor",building
        wait(lambda:host.playview.bridge and host.playview.bridge.frame)
        bridge=host.playview.bridge
        assert host.root_stack.get_visible_child_name()=="test"
        first=host.child.pid
        # The game launcher and its SDL successor share one PID.
        assert int(bridge.window.get_full_property(bridge.display.intern_atom("_NET_WM_PID"),0).value[0])==first
        # A real compositor key event must reach the isolated player's keyboard.
        from Xlib import XK
        code=bridge.display.keysym_to_keycode(XK.string_to_keysym("w"))
        def down():
            state=bridge.display.query_keymap()
            return bool(state[code//8]&(1<<(code%8)))
        subprocess.run(["xdotool","keydown","w"],check=True)
        wait(down,4)
        subprocess.run(["xdotool","keyup","w"],check=True)
        wait(lambda:not down(),4)
        # Navigation keys differ between keysym lookup and physical codes.
        up=bridge.display.keysym_to_keycode(XK.string_to_keysym("Up"))
        def up_down():
            state=bridge.display.query_keymap()
            return bool(state[up//8]&(1<<(up%8)))
        subprocess.run(["xdotool","keydown","Up"],check=True);wait(up_down,4)
        subprocess.run(["xdotool","keyup","Up"],check=True);wait(lambda:not up_down(),4)
        assert not bridge.held,bridge.held
        # The first frame can be the player's black loading screen.
        def detailed():
            data=bytes(bridge.frame.get_data())
            return len(set(data[i:i+4] for i in range(0,len(data),4*97)))>8
        wait(detailed,40)
        bridge.frame.write_to_png(str(out/f"{game}-player.png"))
        subprocess.run(["import","-window","root",str(out/f"{game}-wayland.png")],check=True)
        host.restart();wait(lambda:host.child and host.child.pid!=first and host.playview.bridge and host.playview.bridge.frame)
        second=host.child.pid
        subprocess.run(["xdotool","key","shift+F5"],check=True)
        wait(lambda:host.child is None,10)
        assert host.root_stack.get_visible_child_name()=="editor"
        host.play();wait(lambda:host.playview.bridge and host.playview.bridge.frame)
        host.stop();wait(lambda:host.child is None,10)
        assert host.root_stack.get_visible_child_name()=="editor"
        # Without Xvfb, Play still starts the game in its own window.
        notices=[];shown=host.notice;host.notice=lambda text:(notices.append(text),shown(text))
        start=host.playview.start;path_before=os.environ["PATH"]
        def without_xvfb():
            os.environ["PATH"]=str(out)
            try:start()
            finally:os.environ["PATH"]=path_before
        host.playview.start=without_xvfb
        host.play()
        assert host.child and host.playview.bridge is None and host.root_stack.get_visible_child_name()=="editor"
        assert any("own window" in text and "Xvfb" in text for text in notices),notices
        # Worker progress replaces the status line. The reason must remain.
        try:wait(lambda:any(text.startswith("GPed ") for text in notices),30)
        except RuntimeError:
            log=host.run_dir/"play.log"
            raise RuntimeError(f"No worker status without Xvfb: {notices}, child {host.child and host.child.poll()}, "
                               f"log {log.read_text()[:400] if log.exists() else None!r}")
        assert "own window" in notices[-1] and "Xvfb" in notices[-1],notices
        host.stop();wait(lambda:host.child is None,10)
        host.playview.start=start;host.notice=shown
        results[game]=dict(embedded_pid=first,restart_pid=second,keyboard_return=True,
                           forwarded_key="w and Up press and release",stop=True,
                           editor_visible_while_building=True,missing_xvfb_notice=notices[0],
                           worker_status_with_reason=next(t for t in notices if t.startswith("GPed ")))
        host.hide();host.destroy()
    (out/"report.json").write_text(json.dumps(dict(backend=backend,compositor=subprocess.check_output(["muffin","--version"],text=True).strip(),results=results),indent=2))
finally:
    if "host" in globals() and host.child:
        host.stop();host.poll()
    compositor.terminate()
    try:compositor.wait(5)
    except subprocess.TimeoutExpired:compositor.kill();compositor.wait()
