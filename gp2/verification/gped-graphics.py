#!/usr/bin/python3
"""Verify graphics profiles, preview and GPED-only map play with private XDG data."""
import argparse
import configparser
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "editor"), str(ROOT)]


def profiles(folder):
    import graphics
    from media import GP2_BINARY
    from build import launch_spec
    from project import load
    for key, value in (("Display.Width", 639), ("Bloom.Strength", 101), ("HUD.Visible", "yes"),
                       ("Camera.FOVDegrees", "91"), ("Graphics.BlurIntensity", False)):
        try:
            graphics.validate({key: value})
        except ValueError:
            pass
        else:
            raise AssertionError(key)
    for name in ("relay-gp1", "relay-gp2", "relay-shift"):
        p = load(ROOT / f"examples/gped/{name}.gped")
        stage = folder / name
        (stage / "mission").mkdir(parents=True)
        for tier in range(5):
            v = dict(graphics.DEFAULTS, **graphics.preset(tier))
            cmd, env = launch_spec(p, stage, profile=v)
            ini = Path(cmd[-1] if name == "relay-gp1" else cmd[2])
            assert ini.is_relative_to(stage)
            cfg = configparser.ConfigParser()
            cfg.read(ini)
            assert cfg["Graphics"]["AntiAliasing"] == v["Graphics.AntiAliasing"]
            if name == "relay-gp1":
                assert cfg["Native"]["ConfigVersion"] == "2"
                subprocess.run([cmd[0], "--check-config", ini], env=env, check=True, stdout=subprocess.DEVNULL)
                assert cfg["HUD"]["Style"] == ("hd" if tier else "original")
                if graphics.pc_effects_available():
                    # High and Extreme select High since 22 December 2026 (graphics.accepts_effects_high).
                    assert cfg["Graphics"]["Effects"] == ("original", "low", "medium", "high", "high")[tier]
                else:
                    assert "Effects" not in cfg["Graphics"]
                assert "FrameRate" not in cfg["Graphics"]
            else:
                subprocess.run([GP2_BINARY, "--check-config", ini], env=env, check=True, stdout=subprocess.DEVNULL)
                assert "Lensflare" not in cfg["Graphics"]
                if name == "relay-shift":
                    assert cfg["Graphics"]["Effects"] == v["Graphics.Effects"]
                else:
                    assert "Effects" not in cfg["Graphics"]
            if name == "relay-shift":
                assert (stage / "mission/custom-graphics.txt").read_text().split() == list(map(str, graphics.combined_effects(v)))
        from types import SimpleNamespace
        from preview_graphics import flight_range, flight_far_plane
        v = dict(graphics.DEFAULTS, **{"Camera.ViewDepth":"furthest", "Graphics.Haze":"atmospheric"})
        cmd, env = launch_spec(p, stage, profile=v)
        ini = Path(cmd[-1] if name == "relay-gp1" else cmd[2])
        assert "ViewDepth = furthest" in ini.read_text()
        subprocess.run([cmd[0], "--check-config", ini], env=env, check=True, stdout=subprocess.DEVNULL)
        if name == "relay-shift":
            assert (stage/"mission/custom-graphics.txt").read_text().split()[0] == "0"
        region = SimpleNamespace(columns=8, rows=8)
        start, end, radial = flight_range(v, name=="relay-gp1", name=="relay-shift", region)
        assert radial and round(start)==471653 and round(end)==628799
        assert flight_far_plane(end, 1048576, name=="relay-gp1")==648799
        assert flight_far_plane(235800, 393216, True)==296736
        v["Camera.UnlockedDrawDistance"]="true"
        assert flight_range(v, False, True, region)[1]==8388608
    for name, flag in (("GPed", "--maps"), ("GPed", "--player-session"), ("play", "--custom-maps")):
        result = subprocess.run([sys.executable, ROOT / name, flag], capture_output=True, timeout=10)
        assert result.returncode == 2 and b"unrecognized arguments" in result.stderr, result.stderr
    print("Validated 15 presets and 3 Furthest profiles and rejected three retired launch routes.", flush=True)


def interface(output, play):
    import gi
    gi.require_version("Gtk", "3.0")
    gi.require_version("Gdk", "3.0")
    from gi.repository import Gtk, GLib, Gdk
    import graphics
    from graphics_ui import GraphicsDialog
    from project import load
    from window import Studio

    def pump(seconds=.2):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            GLib.MainContext.default().iteration(False)
            time.sleep(.002)

    def snap(name):
        if output:
            subprocess.run(["import", "-window", "root", str(output / (name+".png"))], check=True)

    def respond(response):
        def action():
            for w in Gtk.Window.list_toplevels():
                if isinstance(w, Gtk.Dialog) and w.get_visible():
                    w.response(response)
                    return False
            return True
        GLib.timeout_add(150, action)

    css = Gtk.CssProvider()
    css.load_from_path(str(ROOT/"editor/style.css"))
    Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(),css,Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
    sample = ROOT / "examples/gped/relay-shift.gped"
    host = Studio(load(sample), sample)
    host.workspace.layout("Single")
    host.workspace.show_view("3d")
    host.show_all()
    pump(.7)
    cam = host.perspective
    assert not cam.get_error() and not cam.failure, (cam.get_error(), cam.failure)
    assert cam.preview.library and cam.preview.target
    cam.make_current()
    error = cam.gl.lib.glGetError
    assert error() == 0
    print("Exact MSAA counts", sorted(cam.preview.samples), "max AF", cam.preview.anisotropy, flush=True)
    draft = GraphicsDialog(host)
    draft.widgets["Native.OpenGLVersion"].set_active(1)
    assert not draft.widgets["Bloom.Enabled"].get_sensitive()
    assert not draft.widgets["Graphics.Lensflare"].get_sensitive()
    assert ("Graphics.AntiAliasing", "smaa") in draft.unavailable
    assert ("Camera.ViewDepth", "furthest") in draft.unavailable
    assert draft.widgets["Graphics.Effects"].get_sensitive() == graphics.pc_effects_available()
    assert ("Graphics.Effects", "medium") in draft.unavailable
    draft.widgets["Native.OpenGLVersion"].set_active(0)
    draft.preset.set_active(4)
    draft.d.show_all()
    pump()
    snap("graphics")
    for page in range(1,5):
        draft.tabs.set_current_page(page)
        pump(.12)
        snap("graphics-"+str(page))
    respond(Gtk.ResponseType.CANCEL)
    draft.run()
    assert not graphics.path().exists()
    before = host.p.copy()
    for preset in (0, 2, 4):
        draft = GraphicsDialog(host)
        draft.preset.set_active(preset)
        if preset == 4:
            draft.widgets["Camera.ViewDepth"].set_active(2)
            draft.widgets["Editor.FlightFog"].set_active(1)
        draft.widgets["Graphics.GammaCorrection"].set_active(6)
        draft.widgets["Display.AspectRatio"].set_active(1)
        draft.widgets["Editor.Window"].set_active(1)
        draft.widgets["Display.Width"].set_value(800)
        draft.widgets["Display.Height"].set_value(600)
        draft.widgets["Graphics.AnimatedTextures"].set_active(2)
        draft.widgets["Editor.Layout"].set_active(2)
        respond(Gtk.ResponseType.OK)
        draft.run()
        pump(.35)
        assert host.graphics == graphics.read() and host.p == before
        if preset == 4:
            assert host.graphics["Camera.ViewDepth"] == "furthest" and host.flight_fog.get_active()
        assert graphics.read()["Graphics.GammaCorrection"] == "+2"
        assert host.graphics["Editor.Layout"] == "GP2"
        assert cam.failure is None and cam.preview.target
        cam.make_current()
        assert error() == 0
        assert cam.geometry_at(0,0) is None
        x, y, *_ = next(row for row in cam.pick if row[2] == "player")
        assert cam.geometry_at(x, y) == "player"
        pump()
        snap("view-"+str(preset))
    respond(Gtk.ResponseType.OK)
    host.workspace.actions["Custom maps…"].activate()
    assert host.path == sample
    if play:
        host.error = lambda message: print("GPed error",message,flush=True)
        respond(Gtk.ResponseType.APPLY)
        host.workspace.actions["Custom maps…"].activate()
        assert host.path == sample and host.child
        running = host.child
        host.open()
        assert host.child == running and host.debug
        try:
            deadline = time.monotonic() + 100
            while time.monotonic() < deadline and host.child:
                pump(.15)
                if (host.run_dir / "mission-state.json").exists():
                    break
            assert host.child and (host.run_dir/"mission-state.json").exists()
            stage = host.run_dir/"run"
            assert (stage/"mission/custom-hud.txt").read_text()=="GP2"
            assert (stage/"mission/custom-graphics.txt").read_text().split()[-2:] == ["2","1"]
            ini = (stage/"home/config/GPoliceWOJ.ini").read_text()
            assert "Width = 800" in ini and "GammaCorrection = +2" in ini
            log = (host.run_dir/"play.log").read_text()
            assert "[graphics] GPed animation step 2, lens flare 1" in log
            assert "[graphics] View depth: furthest" in log and "using Further" not in log
            assert "Gamma metadata differs" not in log
            print("F5 worker reached the native mission with the saved profile.", flush=True)
        finally:
            if host.child:
                host.stop()
                pump(.55)
                assert not host.child and not host.run_dir.exists()
    host.destroy()
    print("GTK settings, Cancel, Apply, 3D targets, selection pass and map library passed.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gui", action="store_true", help="use an isolated Xvfb display supplied by the caller")
    parser.add_argument("--play", action="store_true")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.output:
        args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        os.environ.update(HOME=temp, SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy",
                          LIBGL_ALWAYS_SOFTWARE="1", GSETTINGS_BACKEND="memory", WOJ_CONFIG=str(folder/"private.ini"),
                          GPED_MAP_LIBRARY=str(folder/"maps"), GP1_CAMPAIGN_MAPS=str(folder/"maps/gp1"),
                          GP2_CAMPAIGN_MAPS=str(folder/"maps/gp2"))
        for key in ("CONFIG", "DATA", "STATE", "CACHE"):
            os.environ["XDG_"+key+"_HOME"] = str(folder/key.lower())
        for key in ("GPED_NO_SETTINGS", "WAYLAND_DISPLAY", "GPED_PLAYTEST_STATE"):
            os.environ.pop(key, None)
        profiles(folder)
        if args.gui:
            interface(args.output, args.play)


if __name__=="__main__":
    main()
