"""Optional fragment provenance for the existing 3D colour pass (GL 3.2)."""
import ctypes as C
from dataclasses import dataclass
import math

import numpy as np

from perspective import FRAG, UNIT

# Use a second link of the same sources. No extra shader or attachment on the
# normal path. The original alpha test, transforms and depth test still decide
# the winning fragment. In particular gl_PrimitiveID resets on each DrawArrays.
INSPECT = FRAG.replace("#version 150", "#version 150\n#define SURFACE", 1)

DRAW, READ, RB = 0x8CA9, 0x8CA8, 0x8D41
COLOUR, DEPTH, COMPLETE = 0x8CE0, 0x8D00, 0x8CD5
EXTRA = COLOUR + 2
WAIT = "Waiting for a presented 3D frame"
STALE = "View changed · wait for the next frame"


class Unavailable(ValueError):
    pass


def require(ok, reason):
    if not ok:
        raise Unavailable(reason)


@dataclass(frozen=True)
class Batch:
    owner: str
    library: object
    kind: str
    mesh: object
    material: object
    count: int
    locked: bool


@dataclass(frozen=True)
class Frame:
    serial: int
    state: tuple
    tick: int
    viewport: tuple
    size: tuple
    scale: float
    matrix: np.ndarray
    batches: tuple
    smaa: bool

    def pixel(self, x, y):
        width, height = self.size
        px, py = math.floor(x*self.scale), height-1-math.floor(y*self.scale)
        l, b, w, h = self.viewport
        require(0 <= px < width and 0 <= py < height and
                l <= px < l+w and b <= py < b+h, "Outside the picture · letterbox or edge")
        return px, py

    def resolve(self, pixel, samples, depth):
        # Match all fields before indexing the table or attempting an inverse.
        require(np.isfinite(samples).all() and math.isfinite(depth), "Missing depth or ID")
        row = samples[len(samples)//2]
        draw, face, z, stamp = map(float, row)
        require(draw != 0 and depth < 1, "Sky, empty space or clipped geometry")
        require(stamp != -1, "Partial alpha or glass · no single opaque face")
        require(stamp != -2, "Hidden by distance fog")
        i, j = int(draw), int(face)
        require(draw == i and 1 <= i <= len(self.batches), "Invalid draw ID")
        batch = self.batches[i-1]
        require(face == j and 1 <= j <= batch.count, "Invalid primitive ID")
        require(stamp == 1 + ((self.serial*4099 ^ i*257 ^ j) & 8388607), "Frame or ID mismatch")
        require(0 <= depth < 1 and abs(z-depth) <= 2/16777215, "Depth mismatch")
        if self.smaa:
            require(len(samples) == 9 and (samples[:, (0, 1, 3)] == row[[0, 1, 3]]).all(),
                    "Mixed edge · point farther inside the face")
        x, y = pixel
        l, b, w, h = self.viewport
        ndc = (2*(x+.5-l)/w-1, 2*(y+.5-b)/h-1, 2*depth-1, 1)
        p = np.linalg.solve(self.matrix, ndc)
        require(np.isfinite(p).all() and p[3] > 1e-9, "Projection unavailable")
        return Hit(self.serial, self.tick, pixel, batch, i, j-1, depth, tuple(p[:3]*UNIT/p[3]))


@dataclass(frozen=True)
class Hit:
    serial: int
    tick: int
    pixel: tuple
    batch: Batch
    draw: int
    triangle: int
    depth: float
    xyz: tuple

    def lines(self):
        batch = self.batch
        locked = " · locked" if batch.locked else ""
        part = "flat" if batch.material is None else str(batch.material)
        x, y, z = self.xyz
        return (f"{batch.owner}{locked} · mat {part} · draw {self.draw} · tri {self.triangle}",
                f"X {x:.1f}   Y {y:.1f}   Z {z:.1f}", f"Depth {self.depth:.8f} · frame {self.serial}")


def functions(view):
    # Optional entry points are deliberately outside the normal GL loader.
    u, i, ptr = C.c_uint, C.c_int, C.c_void_p
    g = view.gl
    for name, result, args in (
        ("GenRenderbuffers", None, (i, ptr)), ("DeleteRenderbuffers", None, (i, ptr)),
        ("BindRenderbuffer", None, (u, u)), ("RenderbufferStorage", None, (u, u, i, i)),
        ("GetRenderbufferParameteriv", None, (u, u, ptr)),
        ("GenFramebuffers", None, (i, ptr)), ("DeleteFramebuffers", None, (i, ptr)),
        ("BindFramebuffer", None, (u, u)), ("CheckFramebufferStatus", u, (u,)),
        ("FramebufferRenderbuffer", None, (u, u, u, u)),
        ("GetFramebufferAttachmentParameteriv", None, (u, u, u, ptr)),
        ("Disablei", None, (u, u)), ("Enablei", None, (u, u)), ("IsEnabledi", C.c_ubyte, (u, u)),
        ("DrawBuffers", None, (i, ptr)), ("GetError", u, ())):
        addr = view.lookup(("gl"+name).encode())
        require(addr, "Inspection requires framebuffer readback")
        setattr(g, name, C.CFUNCTYPE(result, *args)(int(addr)))


def integer(fn, *args):
    result = C.c_int()
    fn(*args, C.byref(result))
    return result.value


class Target:
    """A single-sample attachment plus a read-only view of the actual scene depth."""

    def __init__(self, view):
        self.v = view
        functions(view)
        self.g = g = view.gl
        self.size = self.serial = None
        self.buffer = self.reader = 0
        self.program = g.program(INSPECT, surface=True)
        try:
            attributes = ("position", "uv", "tint")
            for name in attributes:
                require(g.GetAttribLocation(self.program, name.encode()) == view.shader[name],
                        "Incompatible mesh attributes")
            self.shader = {n:g.GetUniformLocation(self.program, n.encode())
                           for n in (*view.shader, "drawNumber", "frameNumber")}
            for name in attributes:
                self.shader[name] = view.shader[name]
            require(self.shader["drawNumber"] >= 0 and self.shader["frameNumber"] >= 0,
                    "No primitive output")
            self.reader = g.name("Framebuffers")
            self.buffer = g.name("Renderbuffers")
            require(self.reader and self.buffer, "Cannot allocate inspection buffer")
        except Exception:
            self.close()
            raise

    def close(self):
        g = self.g
        if self.reader:
            g.DeleteFramebuffers(1, C.byref(C.c_uint(self.reader)))
        if self.buffer:
            g.DeleteRenderbuffers(1, C.byref(C.c_uint(self.buffer)))
        g.DeleteProgram(self.program)

    def begin(self, serial):
        v, g = self.v, self.g
        # Qt enables ordinary source-over blending on entry. The viewport
        # writes alpha 1, so that combination is a replacement. Disable blend
        # on attachment 2 only, preserving colour and emission exactly.
        if g.IsEnabled(0x0BE2):
            factors = tuple(integer(g.GetIntegerv,p) for p in (0x8009,0x80C9,0x80C8))
            require(factors[0] == 0x8006 and factors[1] in (1,0x302) and factors[2] in (0,0x303),
                    "Blended layer · no unique visible surface")
        require(not integer(g.GetIntegerv, 0x80A9), "Multisampled scene · no unique depth")
        require(integer(g.GetIntegerv, 0x8CA6), "No scene framebuffer")
        attachment = g.GetFramebufferAttachmentParameteriv
        require(not integer(attachment, DRAW, EXTRA, 0x8CD0), "Inspection attachment busy")
        require(integer(attachment, DRAW, DEPTH, 0x8CD0) == RB, "Missing scene depth buffer")
        depth = integer(attachment, DRAW, DEPTH, 0x8CD1)
        self.dest = (C.c_uint*3)(*(integer(g.GetIntegerv, 0x8825+i) for i in range(3)))
        require(self.dest[0] == COLOUR and not self.dest[2], "Unknown draw targets")
        previous = integer(g.GetIntegerv, 0x8CA7)
        read = integer(g.GetIntegerv, 0x8CAA)
        try:
            g.BindRenderbuffer(RB, depth)
            size = tuple(integer(g.GetRenderbufferParameteriv, RB, p) for p in (0x8D42, 0x8D43))
            require(integer(g.GetRenderbufferParameteriv, RB, 0x8D54) >= 24, "Depth below 24 bits")
            scale = v.get_scale_factor()
            require(all(n > 0 and abs(n-logical*scale) <= .51 for n,logical in
                        zip(size, (v.width(), v.height()))), "Framebuffer size changed")
            if size != self.size:
                g.BindRenderbuffer(RB, self.buffer)
                g.RenderbufferStorage(RB, 0x8814, *size)  # RGBA32F
                require(not g.GetError(), "Cannot allocate surface pixels")
                self.size = size
            g.BindFramebuffer(READ, self.reader)
            g.FramebufferRenderbuffer(READ, COLOUR, RB, self.buffer)
            g.FramebufferRenderbuffer(READ, DEPTH, RB, depth)
            require(g.CheckFramebufferStatus(READ) == COMPLETE, "Depth readback unavailable")
        finally:
            g.BindRenderbuffer(RB, previous)
            g.BindFramebuffer(READ, read)
        g.FramebufferRenderbuffer(DRAW, EXTRA, RB, self.buffer)
        try:
            g.DrawBuffers(3, (C.c_uint*3)(self.dest[0], self.dest[1], EXTRA))
            require(g.CheckFramebufferStatus(DRAW) == COMPLETE and not g.GetError(),
                    "Surface attachment unavailable")
        except Exception:
            self.detach()
            raise
        self.blend = g.IsEnabledi(0x0BE2, 2)
        g.Disablei(0x0BE2, 2)
        self.serial = serial
        self.batches = []
        self.original = v.program, v.shader
        v.program, v.shader = self.program, self.shader
        g.UseProgram(self.program)
        g.Uniform1i(g.GetUniformLocation(self.program, b"emissionMask"), 1)
        g.Uniform1i(self.shader["frameNumber"], serial)
        v.surface_pass = self

    def submit(self, owner, k, kind, mesh, mat, n):
        if kind == "sky":
            return
        key, locked = owner
        self.batches.append(Batch(key, k, kind, mesh, mat, n//3, locked))
        self.g.Uniform1i(self.shader["drawNumber"], len(self.batches))

    def detach(self):
        self.g.DrawBuffers(3, self.dest)
        self.g.FramebufferRenderbuffer(DRAW, EXTRA, RB, 0)

    def finish(self, state, rect):
        v = self.v
        v.surface_pass = None
        if self.blend:
            self.g.Enablei(0x0BE2, 2)
        v.program, v.shader = self.original
        self.detach()
        require(not self.g.GetError(), "Scene or depth write failed")
        matrix = v.matrix.astype("f4").astype(float)
        matrix.flags.writeable = False
        return Frame(self.serial, state, v.material_clock, rect, self.size,
                     v.get_scale_factor(), matrix, tuple(self.batches),
                     v.host.graphics["Graphics.AntiAliasing"] == "smaa")

    def read(self, frame, pixel):
        require(frame.serial == self.serial and frame.size == self.size, STALE)
        x, y = pixel
        g = self.g
        pad = int(frame.smaa)
        n = 1+pad*2
        require(pad <= x < frame.size[0]-pad and pad <= y < frame.size[1]-pad,
                "Mixed edge at picture boundary")
        data = np.full((n*n, 4), np.nan, dtype="f4")
        depth = C.c_float(math.nan)
        previous = integer(g.GetIntegerv, 0x8CAA)
        try:
            require(not integer(g.GetIntegerv, 0x88ED) and
                    all(integer(g.GetIntegerv,p)==0 for p in (0x0D02, 0x0D03, 0x0D04, 0x0D00)),
                    "Unsupported pixel readback state")
            g.BindFramebuffer(READ, self.reader)
            g.ReadPixels(x-pad, y-pad, n, n, 0x1908, 0x1406, data.ctypes.data)
            g.ReadPixels(x, y, 1, 1, 0x1902, 0x1406, C.byref(depth))
            require(not g.GetError(), "Readback failed")
        finally:
            g.BindFramebuffer(READ, previous)
        hit = frame.resolve(pixel, data, depth.value)
        require(self.v.live.check_depth(x,y,depth.value), "Native depth differs · aim inside a visible face")
        return hit
