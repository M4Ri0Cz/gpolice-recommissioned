"""A private compiled world and a bounded two-slot, read-only frame consumer."""
from dataclasses import dataclass
import json
import mmap
import os
from pathlib import Path
import select
import subprocess
import sys
import tempfile
from time import monotonic

import numpy as np

import graphics
import media
import players


@dataclass(eq=False)
class Frame:
    key: tuple
    serial: int
    tick: int
    matrix: np.ndarray
    colour: np.ndarray
    depth: np.ndarray
    timings: tuple


class Session:
    """Only one outstanding write. No slot is reused while it is on screen."""
    def __init__(self, p, snapshot):
        self.player = players.probe("custom")
        if self.player.preview != 1:
            raise ValueError("Install the matching Custom Player with preview 1")
        base = media.ROOT/".local/gped/sessions"
        base.mkdir(parents=True, exist_ok=True)
        self.temp = tempfile.TemporaryDirectory(dir=base, prefix="view-")
        self.folder = Path(self.temp.name).resolve()
        self.stage = self.folder/"world"
        self.child = self.compiler = self.mapping = self.frame = None
        self.config = self.pending = self.rect = None
        self.resizing = None
        self.log = (self.folder/"preview.log").open("wb")
        self.started = monotonic()
        self.world = p["environment"]
        self.assets = world_key(p)
        self.player_pose = player_pose(p)
        try:
            source = self.folder/"snapshot.gped"
            from project import save
            save(source,p,private=True)
            env = dict(os.environ, GPED_GP1_ROOT=str(media.PC_ROOT), GPED_GP1_DATA=str(media.PC_DATA),
                       WOJ_CUE=str(media.CUE), GPED_PLAYER=str(self.player.path),
                       WOJ_NATIVE_BINARY=str(media.GP2_BINARY), HOME=str(self.folder),
                       XDG_CONFIG_HOME=str(self.folder/"config"), XDG_DATA_HOME=str(self.folder/"data"),
                       XDG_STATE_HOME=str(self.folder/"state"), XDG_CACHE_HOME=str(self.folder/"cache"),
                       SDL_AUDIODRIVER="dummy")
            self.env = env
            self.compiler = subprocess.Popen([sys.executable, media.ROOT/"GPed", "--build", self.stage, source],
                env=env, stdin=subprocess.DEVNULL, stdout=self.log, stderr=self.log)
        except Exception:
            self.close()
            raise

    def refresh(self,p,assets):
        # The assignment, geometry and allocation order must all be unchanged.
        # Moving between indexed and RGBA changes the PAL/TEX slot layout.
        def layout(value):
            return tuple((key,dict(recipe)["target"]) for key,_,recipe in value)
        if (self.compiler or not self.assets[1] or assets[0]!=self.assets[0]
                or layout(assets[1])!=layout(self.assets[1])):
            return False
        from project import save,validate
        validate(p)
        self.pause()
        self.started = monotonic()
        self.assets = assets
        self.player_pose = player_pose(p)
        save(self.folder/"snapshot.gped",p,private=True)
        self.compiler = subprocess.Popen([sys.executable, Path(__file__).with_name("refresh_stills.py"), self.folder],
            env=self.env, stdin=subprocess.DEVNULL, stdout=self.log, stderr=self.log)
        return True

    def failure(self):
        with (self.folder/"preview.log").open("rb") as stream:
            stream.seek(max(0, os.fstat(stream.fileno()).st_size-2048))
            lines = stream.read().decode(errors="replace").splitlines()
        if self.child is not None and self.child.poll() is None:
            try:
                self.child.wait(.02)
            except subprocess.TimeoutExpired:
                pass
        if self.child is not None and self.child.poll() is not None and self.child.returncode<0:
            raise RuntimeError(f"Preview process stopped (signal {-self.child.returncode})")
        raise RuntimeError(lines[-1][:200] if lines else "Preview stopped unexpectedly")

    @staticmethod
    def reap(proc):
        if proc is None:
            return
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(.12)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
        if proc.stdin:
            proc.stdin.close()
            proc.stdout.close()

    def pause(self):
        self.reap(self.child)
        self.child = self.frame = self.mapping = self.pending = self.config = self.rect = None

    def close(self):
        self.pause()
        self.reap(self.compiler)
        self.compiler = None
        self.log.close()
        self.temp.cleanup()

    def start(self, p, values, size, editing):
        from build import launch_spec
        w, h = size
        if min(size) < 4 or max(size) > 8192 or w*h > 10000000:
            raise ValueError("Resize 3D to between 4 pixels and 10 megapixels")
        cmd, env = launch_spec(p, self.stage, profile=values)
        for key in ("DISPLAY", "WAYLAND_DISPLAY", "GPED_PLAYTEST_STATE", "SDL_WINDOWID"):
            env.pop(key, None)
        env.update(SDL_VIDEODRIVER="offscreen", EGL_PLATFORM="surfaceless", SDL_AUDIODRIVER="dummy")
        self.started = monotonic()
        self.serial = 0
        self.buffer = b""
        fd = os.memfd_create("gped-preview")
        try:
            os.ftruncate(fd, w*h*16)
            self.mapping = mmap.mmap(fd, w*h*16, access=mmap.ACCESS_READ)
            with self.player.path.open("rb") as exe:
                if players.stat_identity(os.fstat(exe.fileno())) != self.player.identity:
                    raise ValueError("Custom Player changed. Reopen GPed")
                args = [cmd[0], "--gped-preview", "1", cmd[3], cmd[2], str(fd), str(w), str(h), str(int(editing))]
                self.child = subprocess.Popen(args, executable=f"/proc/self/fd/{exe.fileno()}",
                    cwd=self.folder, env=env, bufsize=0, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                    stderr=self.log, pass_fds=(fd,exe.fileno()))
                os.set_blocking(self.child.stdout.fileno(), False)
        finally:
            os.close(fd)

    def line(self, wait=0):
        if self.child.poll() is not None:
            self.failure()
        if b"\n" not in self.buffer and select.select([self.child.stdout], [], [], wait)[0]:
            chunk = os.read(self.child.stdout.fileno(), 8192)
            if not chunk:
                self.failure()
            self.buffer += chunk
        if len(self.buffer)>8192:
            raise ValueError("Overlong preview reply")
        if b"\n" not in self.buffer:
            return None
        row, self.buffer = self.buffer.split(b"\n", 1)
        return row.decode().split()

    def ready(self, p, values, size, editing):
        if self.compiler:
            if self.compiler.poll() is None:
                if monotonic()-self.started > 90:
                    raise TimeoutError("World preparation timed out")
                return False
            if self.compiler.returncode:
                self.failure()
            self.compile_ms = (monotonic()-self.started)*1000
            self.compiler = None
        config = size, editing, tuple((k,values[k]) for k in sorted(graphics.SHARED))
        if self.config and size != self.config[0]:
            # Do not churn compatibility contexts during a splitter drag.
            if not self.resizing or self.resizing[0] != size:
                self.resizing = size, monotonic()
            if monotonic()-self.resizing[1] < .10:
                return False
        self.resizing = None
        if self.config != config:
            self.pause()
            self.start(p, values, size, editing)
            self.config = config
        if self.rect is None:
            row = self.line()
            if row is None:
                if monotonic()-self.started > 25:
                    raise TimeoutError("Native renderer did not start")
                return False
            if row[:4] != ["READY", "1", self.world, "primary"] or len(row)<23:
                raise ValueError("Incompatible preview handshake")
            x,y,w,h = map(int,row[4:8])
            if min(x,y)<0 or min(w,h)<1 or x+w>size[0] or y+h>size[1]:
                raise ValueError("Invalid preview viewport")
            self.rect = x,y,w,h
            self.load_ms,self.start_ms = map(float,row[8:10])
            self.effective = row[10:17]
            self.caps = values["Native.OpenGLVersion"], bool(int(row[17])), bool(int(row[18])), float(row[19])
            self.caps += (frozenset(n for n,ok in zip((2,4),row[20:22]) if int(ok)),)
            self.device = " ".join(row[22:])
        return True

    def request(self, key, pose, region, tick, wait=.016, actors=True):
        if not self.pending:
            self.serial += 1
            self.pending = key, tick, monotonic()
            message = " ".join(map(str,(self.serial,tick,region,int(actors),*pose,*self.player_pose)))+"\n"
            try:
                self.child.stdin.write(message.encode("ascii"))
            except BrokenPipeError:
                self.failure()
        issued, field, sent = self.pending
        reply = self.line(wait)
        if not reply:
            if monotonic()-sent > 4:
                raise TimeoutError("Frame timed out")
        else:
            self.pending = None
            if len(reply)!=38 or reply[:3]!=["FRAME", str(self.serial), str(field)]:
                raise ValueError("Unexpected frame sequence")
            if issued == key:
                projection, view = np.array(reply[6:],float).reshape(2,4,4)
                # Match GL's single-precision composition. Combining the native
                # matrices in double first can move the winning depth by tens
                # of steps near a distant City origin.
                self.depth_coefficients = (1-projection[2,2])/2, -projection[3,2]/2
                projection[3,2] /= 16384.
                view[3,:3] /= 16384.
                matrix = (projection.T.astype("f4") @ view.T.astype("f4")).astype(float)
                if not np.isfinite(matrix).all() or not np.any(matrix[3,:3]):
                    raise ValueError("Invalid camera transform")
                w,h = self.config[0]
                offset = (self.serial%2)*w*h*8
                pixels = np.ndarray((h,w,4),"u1",self.mapping,offset)
                depth = np.ndarray((h,w),"f4",self.mapping,offset+w*h*4)
                timing = (*map(float,reply[3:6]),1000*(monotonic()-sent))
                self.frame = Frame(key,self.serial,field,matrix,pixels,depth,timing)
            else:
                self.frame = None
                # A delayed reply belongs to another pose. Submit the current
                # one now, within the same bounded UI wait budget.
                return self.request(key,pose,region,tick,0,actors)
        return self.frame if self.frame and self.frame.key == key else None


# The worker already resolved the scene. A one-to-one texel fetch bypasses
# the editor's post-processing and does not interpolate the two pictures.
VERTEX = """#version 150
void main() {
    gl_Position=vec4(gl_VertexID==1?3.0:-1.0,gl_VertexID==2?3.0:-1.0,0,1);
}
"""
FRAGMENT = """#version 150
uniform sampler2D image;
out vec4 pixel;
void main(){pixel=vec4(texelFetch(image,ivec2(gl_FragCoord.xy),0).rgb,1.0);}
"""


class Presenter:
    def __init__(self, g):
        self.gl = g
        self.program = g.program(FRAGMENT, vertex=VERTEX)
        self.vao = g.name("VertexArrays")
        self.tex = g.name("Textures")
        self.size = None

    def draw(self, frame):
        g = self.gl
        h,w = frame.depth.shape
        g.Viewport(0,0,w,h)
        g.ActiveTexture(0x84c0)
        g.BindTexture(3553,self.tex)
        g.Disable(0xc11)
        g.Disable(0xb71)
        g.Disable(0xbe2)
        g.Disable(0xb44)
        if self.size != (w,h):
            g.TexParameteri(3553,0x2801,0x2600)
            g.TexParameteri(3553,0x2800,0x2600)
            g.TexImage2D(3553,0,0x8058,w,h,0,0x1908,0x1401,None)
            self.size = w,h
        g.TexSubImage2D(3553,0,0,0,w,h,0x1908,0x1401,frame.colour.ctypes.data)
        g.UseProgram(self.program)
        g.BindVertexArray(self.vao)
        g.DrawArrays(4,0,3)
        g.BindVertexArray(0)
        g.UseProgram(0)
        if g.GetError():
            raise RuntimeError("Could not display the native frame")

    def close(self):
        import ctypes as C
        self.gl.DeleteTextures(1,C.byref(C.c_uint(self.tex)))
        self.gl.DeleteVertexArrays(1,C.byref(C.c_uint(self.vao)))
        self.gl.DeleteProgram(self.program)


def snapshot(p):
    from paint import revision
    textures = revision(p)
    return json.dumps([p,textures] if textures else p,ensure_ascii=False,separators=(",",":")).encode()


def player_pose(p):
    from project import entities
    player = entities(p)["player"]
    return tuple(player[k] for k in ("x","y","z","yaw"))


def world_key(p):
    # Non-rendering records and the private player's explicit transform
    # have no effect on exported terrain, textures or model IDs.
    d = {k:v for k,v in p.items() if k not in ("title","briefing","debrief","script")}
    d["objects"] = {k:({a:b for a,b in o.items() if a not in ("x","y","z","yaw")} if k=="player" else o)
                    for k,o in p["objects"].items() if o.get("kind")!="point"}
    from paint import revision
    return snapshot(d), revision(p)


def geometry_key(v):
    h = v.host
    scale = v.get_scale_factor()
    return (v.live.generation, getattr(h,"current",0), id(h.p), id(h.scene), h.region_id, tuple(v.eye), v.yaw, v.pitch,
            v.get_allocated_width(), v.get_allocated_height(), scale, tuple(h.graphics.items()),
            h.flight_fog.get_active(), tuple(h.visible.items()), tuple(h.locked.items()))


def playing(h):
    return bool(getattr(h,"process",None) or getattr(h,"child",None) or getattr(h,"running",False))


class Live:
    """One active document. The previous worker can never write a successor's slots."""
    def __init__(self, view):
        self.v = view
        self.enabled = False
        self.review = None
        self.session = self.presenter = self.revision = self.error = None
        self.frame = self.presented = self.composite = None
        self.status = "Editor"
        self.info = ""
        self.delay = self.generation = 0

    def composing(self):
        self.composite = self.frame

    def swapped(self):
        self.presented = self.composite

    def valid(self):
        v = self.v
        return (self.frame is not None and self.presented is self.frame and self.session is not None
                and self.session.child is not None and self.session.child.poll() is None
                and self.frame.key == geometry_key(v) and self.revision == snapshot(v.host.p)
                and not playing(v.host))

    def retire(self):
        self.frame = self.composite = self.presented = None
        for inspector in (getattr(self.v,"inspection",None), getattr(self.v,"placement",None)):
            if inspector and inspector.active:
                inspector.invalidate()

    def pause(self):
        self.retire()
        if self.session:
            if self.session.compiler:
                self.close()
            else:
                self.session.pause()

    def close(self):
        self.retire()
        if self.session:
            self.session.close()
        self.session = self.revision = None

    def review_action(self):
        if self.review is not None:
            return "Restore previous renderer and range"
        return "Check flight appearance"

    def can_review(self):
        h = self.v.host
        return not playing(h) and (self.review is not None or h.p.get("version", 1) >= 2)

    def toggle_review(self):
        if not self.can_review():
            return
        if self.review is not None:
            self.choose(self.review[0])
            return
        fog = self.v.host.flight_fog
        self.review = self.enabled, fog.get_active()
        fog.set_active(True)
        if not self.enabled or self.error:
            self.retry()

    def fog_changed(self, active):
        # Clearing the toolbar control explicitly resumes manual Native use.
        if not active:
            self.review = None

    def editing_fog(self):
        # Opening Graphics during a check must not turn its temporary range
        # into a preference when applying an unrelated setting.
        return self.review[1] if self.review is not None else self.v.host.flight_fog.get_active()

    def apply_fog(self, active):
        if self.review is not None:
            self.review = self.review[0], active
        else:
            self.v.host.flight_fog.set_active(active)

    def choose(self, enabled):
        if self.review is not None:
            _, fog = self.review
            self.review = None
            self.v.host.flight_fog.set_active(fog)
            if self.enabled == enabled and not self.error:
                return
        self._select(enabled)

    def retry(self):
        self._select(True)

    def _select(self, enabled):
        self.close()
        self.enabled = enabled
        self.error = None
        self.info = ""
        self.status = "Editor · preparing native…" if enabled else "Editor"
        self.v.queue_render()

    def fail(self, exc):
        self.close()
        self.error = str(exc) or type(exc).__name__
        self.info = self.error
        self.status = "Editor · native failed · Retry in Settings"
        self.v.host.notice(self.status+" · "+self.error)

    def poll(self):
        v,h = self.v,self.v.host
        if not self.enabled or self.error:
            return None
        if playing(h):
            self.status = "Editor · preview paused"
            return None
        if h.p.get("version",1) < 2:
            self.close()
            self.status = "Editor · legacy map"
            return None
        tool = getattr(h,"construction",None)
        if (not all(h.visible.get(k,True) for k in ("Terrain","Scenery","Gates","Lamps"))
                or tool and (tool.inside or tool.ghost and tool.ghosts and h.scope=="Cells")
                or getattr(h,"world_preview",None) or getattr(getattr(h,"precision",None),"owner",None)):
            self.status = "Editor · filtered or temporary geometry"
            return None
        now = monotonic()
        data = snapshot(h.p)
        if data != self.revision:
            self.generation += 1
            if self.session:
                assets = world_key(h.p)
                if self.session.assets == assets:
                    from project import validate
                    validate(h.p)
                    self.session.player_pose = player_pose(h.p)
                    self.session.frame = None
                elif not self.session.refresh(h.p,assets):
                    self.close()
                    self.delay = now+.15
            self.revision = data
            self.info = ""
        if not self.session and now >= self.delay:
            self.session = Session(h.p,data)
        s = self.session
        scale = v.get_scale_factor()
        size = round(v.get_allocated_width()*scale),round(v.get_allocated_height()*scale)
        editing = not h.flight_fog.get_active() and h.p["environment"]=="City"
        if not s or not s.ready(h.p,h.graphics,size,editing):
            self.status = "Editor · preparing native…"
            return None
        v.preview.native_caps = s.caps
        aa, filtering, haze, bloom, distance, step, flare = s.effective
        strength = h.graphics["Bloom.Strength"] if h.graphics["Bloom.Enabled"] == "true" and bloom=="1" else 0
        self.info = (f"{s.device} · {aa} · {filtering} · haze {haze} · bloom {strength}% · "
                     f"gamma {h.graphics['Graphics.GammaCorrection']} · range {distance} · "
                     f"animation step {step} · flare {int(flare=='1' and bloom=='1')}")
        if s.world=="Orbital":
            self.info += " · City haze and distance inactive"
        key = geometry_key(v)
        pose = [*map(float,v.eye*16384),float(v.yaw),float(v.pitch)]
        # A visible-surface ticket spans the overlay paint and its next
        # swap. Hold that exact colour/depth pair until it is used or lost.
        placement = getattr(v, "placement", None)
        if (placement and placement.ticket and self.valid()
                and placement.current(placement.ticket.frame)
                and placement.stamp() == placement.ticket.stamp):
            return self.frame
        tick = max(0,int((now-v.started)*50)) % 4320000
        frame = s.request(key,pose,h.region_id or 0,tick,actors=h.visible["Actors"])
        if frame is None:
            self.status = "Editor · waiting for native frame"
            return None
        self.status = "Native · "+("Editing range" if editing else "Flight range")+" · "+aa
        if (aa != h.graphics["Graphics.AntiAliasing"] or filtering != h.graphics["Graphics.TextureFilteringMode"]
                or haze != h.graphics["Graphics.Haze"] or (bloom=="0" and
                (flare=="1" or h.graphics["Bloom.Enabled"]=="true"))):
            self.status += " · adjusted"
        if not self.presenter:
            self.presenter = Presenter(v.gl)
        return frame

    def paint(self, ids):
        v = self.v
        if ids is not None:
            if self.frame is not None:
                if self.valid():
                    v.scene_pass(ids, self.session.rect)
                return True
            return False
        try:
            frame = self.poll()
            if frame is None:
                if self.frame is not None:
                    self.retire()
                return False
            held = frame is self.frame
            self.frame = frame
            scale = v.get_scale_factor()
            rect = self.session.rect
            v.view_bounds = tuple(x/scale for x in rect)
            v.matrix = frame.matrix
            v.marker_limit = 20000000/16384
            v.material_clock = 11100 + frame.tick*1040//50
            inspector = getattr(v,"inspection",None)
            if inspector and not inspector.active:
                inspector = v.placement
            if inspector and inspector.active and not (held and inspector is v.placement
                                                       and inspector.ticket and inspector.current(inspector.ticket.frame)):
                # Preserve the existing per-triangle provenance target. It is
                # sampled only where it agrees with the native depth plane.
                dest = v.preview.begin(*self.session.config[0])
                try:
                    inspector.begin(dest)
                    if v.surface_pass:
                        v.scene_pass(None,rect)
                finally:
                    inspector.finish(rect)
                    v.preview.finish(dest,rect)
            v.project_objects(markers_only=True)
            self.presenter.draw(frame)
            if hasattr(v.host,"overlay"):
                self.presented = frame
                v.host.overlay.queue_draw()
            return True
        except Exception as exc:
            self.fail(exc)
            return False

    def check_depth(self, x, y, value):
        if self.frame is None:
            return True
        h,w = self.frame.depth.shape
        return (0<=x<w and 0<=y<h and self.valid()
                and matches(self.frame.depth[y,x],value,self.session.depth_coefficients))

    def marker(self, cp, x, y):
        if self.frame is None:
            return True
        z = (cp[2]/cp[3]+1)/2
        scale = self.v.get_scale_factor()
        plane = self.frame.depth
        i,j = int(x*scale), plane.shape[0]-1-int(y*scale)
        return (0<=i<plane.shape[1] and 0<=j<plane.shape[0] and 0<=z<1 and z<=plane[j,i]+2/16777215)


def matches(z, candidate, coefficients):
    # Mesa software and hardware can round the same projected triangle
    # differently at large world coordinates. Bound both the depth24 error
    # and the corresponding distance along the view (16 native units).
    a,b = coefficients
    delta = np.abs(z-candidate)
    return ((z>=0) & (candidate>=0) & (z<1) & (candidate<1)
            & (delta <= 80/16777215) & (delta*b <= 16*(a-z)*(a-candidate)))
