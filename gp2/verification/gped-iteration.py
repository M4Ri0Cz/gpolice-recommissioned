#!/usr/bin/python3
"""Measure editor operations against the largest PC/PAL actor lists on private X11."""
import argparse
from pathlib import Path
import json
import os
import statistics
import subprocess
import sys
import time


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--root",type=Path,default=Path(__file__).resolve().parents[1])
    ap.add_argument("--output",type=Path,required=True);ap.add_argument("--inner",action="store_true")
    a=ap.parse_args();root=a.root.resolve();out=a.output.resolve()
    sys.path[:0]=[str(root/"editor"),str(root)]
    if not a.inner:
        from media import PC_ROOT,GP2_BINARY,CUE
        out.mkdir(parents=True,exist_ok=False);home=out/"home";cfg=home/"config";cfg.mkdir(parents=True)
        runtime=home/"runtime";runtime.mkdir(mode=0o700)
        env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(cfg),XDG_RUNTIME_DIR=str(runtime),
                 XDG_CACHE_HOME=str(home/"cache"),XDG_DATA_HOME=str(home/"data"),XDG_STATE_HOME=str(home/"state"),
                 GPED_GP1_ROOT=str(PC_ROOT),WOJ_NATIVE_BINARY=str(GP2_BINARY),WOJ_CUE=str(CUE),WOJ_CONFIG=str(cfg/"game.ini"),
                 SDL_AUDIODRIVER="dummy",GDK_BACKEND="x11",LIBGL_ALWAYS_SOFTWARE="1",NO_AT_BRIDGE="1")
        subprocess.run(["xvfb-run","-a","-s","-screen 0 1920x1080x24 -nolisten tcp",
                        sys.executable,__file__,*sys.argv[1:],"--inner"],env=env,check=True)
        return
    import gi
    gi.require_version("Gtk","3.0");gi.require_version("Gdk","3.0")
    from gi.repository import Gtk,GLib
    from project import create,load,save,validate
    from window import Studio
    from build import compile_project
    def pump():
        while GLib.MainContext.default().iteration(False):pass
    def wait(test):
        limit=time.monotonic()+90
        while not test():
            if time.monotonic()>limit:raise RuntimeError("Timed out during native launch")
            pump();time.sleep(.01)
    def ms(fn):
        start=time.perf_counter();fn();return round((time.perf_counter()-start)*1000,2)
    result={}
    for game,kit in (("gp1",29),("gp2",21),("gp2",11)):
        project=create(game,kit,original=True);path=out/f"{game}-{kit}.gped";save(path,project)
        entry=result[path.stem]={}
        entry["open_file_ms"]=ms(lambda:load(path))
        start=time.perf_counter();host=Studio(load(path),path);host.workspace.layout("Single");host.show_all();pump()
        entry["open_window_ms"]=round((time.perf_counter()-start)*1000,2)
        entry["records"]=len(host.k.records)
        keys=list(host.scene)[:30]
        entry["selection_median_ms"]=statistics.median(ms(lambda k=k:host.select(k)) for k in keys)
        host.switch_view();pump();cam=host.perspective;cam.make_current()
        if not cam.gl or cam.failure:raise RuntimeError(cam.failure or "No GL")
        cam.attach_buffers()
        def render():
            cam.yaw+=.025;cam.paint();cam.gl.lib.glFinish()
        entry["navigation_median_ms"]=statistics.median(ms(render) for _ in range(12))
        entry["validation_ms"]=ms(lambda:validate(project))
        try:entry["compile_ms"]=ms(lambda:compile_project(project,out/(path.stem+"-build")))
        except ValueError as exc:entry["compile_error"]=str(exc)
        if game=="gp2" and "compile_ms" in entry:
            start=time.perf_counter();host.play();wait(lambda:host.playview.window is not None)
            entry["play_to_embed_ms"]=round((time.perf_counter()-start)*1000,2)
            pid=host.child.pid;start=time.perf_counter();host.restart()
            wait(lambda:host.child and host.child.pid!=pid and host.playview.window is not None)
            entry["restart_to_embed_ms"]=round((time.perf_counter()-start)*1000,2)
            host.stop();wait(lambda:host.child is None)
            host.play();folder=host.run_dir;host.stop();wait(lambda:host.child is None)
            entry["canceled_build_removed"]=not folder.exists()
        host.hide()
        (out/"timings.json").write_text(json.dumps(result,indent=2)+"\n")
        print(path.stem,entry,flush=True)


if __name__=="__main__":main()
