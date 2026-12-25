"""Independent, depth-tested source model inspection for both asset browsers."""

import math

import numpy as np

from assets import first_frame
from media import u16
from perspective import PerspectiveView, batches
from world_assets import COMPACT_GROUND, COMPACT_LOD


HINT = "Drag to orbit · Wheel to zoom · Right-drag to pan"
HELP = HINT + "\nArrow keys rotate · + / − zoom · R or double-click resets"


class ModelView(PerspectiveView):
    """Reuse the map mesh pipeline with a private camera and source materials."""

    # Lift dark surfaces for inspection, independently of world lighting and gamma.
    fragment = """#version 150
uniform sampler2D material;
in vec2 texCoord;
in vec3 color;
out vec4 pixel;
void main() {
    vec4 tex = texture(material, texCoord);
    if (tex.a < 0.45) discard;
    pixel = vec4(sqrt(clamp(tex.rgb * color, 0.0, 1.0)), 1.0);
}
"""

    def init_model(self, host, report):
        self.init_camera(host)
        self.block_uploads = None
        self.report = report
        self.subject = None
        self.model_error = ""
        self.reset_view()

    def setup(self, *_):
        super().setup()
        if self.failure:
            self.report("3D unavailable · " + self.failure)
            return
        # No scene effects target. Inspect the original first material frame.
        self.preview.gamma = 0
        self.preview.af = 1
        self.preview.filter = "trilinear"

    def set_model(self, kit=None, rid=None):
        self.subject = None
        self.model_error = ""
        if kit is not None:
            try:
                if rid not in kit.binding or kit.kind(rid) != "SHP":
                    raise ValueError("This entry has no model")
                if kit.game == "gp2" and u16(kit.get(rid), 0) in (COMPACT_GROUND, COMPACT_LOD):
                    raise ValueError("Inspect pavement in its terrain block")
                groups = batches(kit, rid)
                if not groups:
                    raise ValueError("No drawable faces")
                points = np.concatenate([data[:, :3] for data in groups.values()]).astype(float)
                self.centre = (points.min(axis=0) + points.max(axis=0)) / 2
                points -= self.centre
                self.radius = np.linalg.norm(points, axis=1).max()
                if not math.isfinite(self.radius) or self.radius <= 0:
                    raise ValueError("Invalid model extent")
                self.points = points / self.radius
                self.subject = kit, rid
            except Exception as exc:
                self.model_error = str(exc)
        error = self.failure or self.model_error
        hint = HINT if self.subject else ""
        self.report("3D unavailable · " + error if error else hint)
        self.reset_view()

    def set_blocks(self,pieces):
        from perspective import block_mesh
        if self.subject == ('blocks', tuple(pieces)):
            return
        self.scene_blocks=pieces
        points=[]
        for kit,turn,pos in pieces:
            a=turn*math.pi/2
            for data in block_mesh(kit,(0,(),turn,())).values():
                v=data[:,:3].copy()
                v[:,0],v[:,2]=v[:,0]*math.cos(a)+v[:,2]*math.sin(a),v[:,2]*math.cos(a)-v[:,0]*math.sin(a)
                points.append(v+pos)
        self.subject=None
        if points:
            p=np.concatenate(points)
            self.centre=(p.max(0)+p.min(0))/2
            self.radius=max(1.,np.linalg.norm(p-self.centre,axis=1).max())
            self.points=(p-self.centre)/self.radius
            self.subject=("blocks",tuple(pieces))
        self.queue_render()

    def reset_view(self):
        self.yaw, self.pitch = -0.64, -0.42
        self.zoom = 1.0
        self.pan = np.zeros(2)
        self.drag = None
        self.queue_render()

    def orbit(self, dx, dy):
        self.yaw = (self.yaw + dx) % math.tau
        self.pitch = max(-math.pi / 2, min(math.pi / 2, self.pitch + dy))
        self.queue_render()

    def move_pointer(self, x, y):
        if not self.drag:
            return
        button, px, py = self.drag
        self.drag = button, x, y
        if button == 1:
            self.orbit((x - px) * .012, (y - py) * .012)
        else:
            self.pan += (x - px, y - py)
            self.queue_render()

    def magnify(self, steps):
        self.zoom = max(.25, min(8., self.zoom * 1.2 ** max(-20, min(20, steps))))
        self.queue_render()

    def control(self, key):
        turns = {"left": (-1, 0), "right": (1, 0), "up": (0, -1), "down": (0, 1)}
        if key in turns:
            x, y = turns[key]
            self.orbit(x * math.pi / 12, y * math.pi / 12)
        elif key in ("+", "=", "-"):
            self.magnify(-1 if key == "-" else 1)
        elif key == "r":
            self.reset_view()
        else:
            return False
        return True

    def matrix_for(self, width, height):
        # Orbit the bounds centre. With a unit radius every point lies between
        # depths 2.5 and 4.5. Fit the projected silhouette even for long, flat parts.
        front = self.forward()
        right = np.array([math.cos(self.yaw), 0, -math.sin(self.yaw)])
        axes = np.array([right, np.cross(front, right), -front])
        view = np.eye(4)
        view[:3, :3] = axes / self.radius
        view[:3, 3] = -view[:3, :3] @ self.centre
        view[2, 3] -= 3.5
        rotated = self.points @ axes.T
        xy = rotated[:, :2] / (3.5 - rotated[:, 2:])
        half = np.array([width, height]) / 2
        fit = .88 / max(1e-8, np.max(np.abs(xy) / half))
        sx, sy = fit * self.zoom / half
        dx, dy = self.pan / half
        # Perspective projection with near and far planes at 1 and 6.
        return np.array([[sx, 0, -dx, 0], [0, sy, dy, 0],
                         [0, 0, -1.4, -2.4], [0, 0, -1, 0]]) @ view

    def texture(self, kit, mat):
        if (kit,mat) not in self.tex:
            w, h, rgba = (1, 1, b"\xff" * 4) if mat is None else kit.texture(first_frame(kit, mat))
            # Neighbour blocks can be independent linked kits with identical
            # materials. Only share within one draw in this GL context, with
            # exact inputs including the material ID used by gped_material.
            batch = self.block_uploads
            if batch is None:
                textures = self.preview.upload(mat, w, h, rgba, None)
            else:
                key = mat, w, h, bytes(rgba)
                if key not in batch:
                    batch[key] = self.preview.upload(mat, w, h, rgba, None)
                textures = batch[key]
            self.tex[kit,mat] = textures
        return self.tex[kit,mat]

    def texture_names(self):
        # Each shared pair has a single owner in this preview context.
        return list(dict.fromkeys(super().texture_names()))

    def render(self, *_):
        g = self.gl
        if not g or self.failure:
            return True
        width, height = max(1, self.get_allocated_width()), max(1, self.get_allocated_height())
        scale = self.get_scale_factor()
        g.Viewport(0, 0, round(width * scale), round(height * scale))
        g.Disable(0x0C11)  # scissor
        g.ClearColor(.076, .117, .16, 1)
        g.Clear(0x4100)
        previous = getattr(self, "rendered_subject", None)
        if self.subject != previous:
            # Inspecting a seam from its other side often reuses the same
            # immutable kits. Keep only a small overlapping set in this GL
            # context. Ordinary model changes still release all old resources.
            reuse = False
            if self.gpu and self.subject and previous and self.subject[0] == previous[0] == "blocks":
                wanted = {(lib, turn) for lib, turn, _ in self.subject[1]}
                loaded = {(lib, rid[2]) for lib, _, rid in self.gpu}
                reuse = (len(self.buffers) <= 512 and len(self.tex) <= 512
                         and len(wanted | loaded) <= 10 and not wanted.isdisjoint(loaded))
            if self.gpu and not reuse:
                self.release_meshes()
            # Record even the first frame. A second paint should not re-upload it.
            self.rendered_subject = self.subject
        if not self.subject:
            return True
        try:
            g.Enable(0x0B71)  # depth test
            g.Disable(0x0B44)  # two-sided
            g.UseProgram(self.program)
            self.camera_matrix(self.matrix_for(width, height))
            kit, rid = self.subject
            if kit=="blocks":
                self.block_uploads = {}
                for lib,t,pos in rid:self.draw_mesh(lib,"block",(0,(),t,()),pos,t*math.pi/2)
            else:self.draw_mesh(kit, "shape", rid, (0, 0, 0), 0)
        except Exception as exc:
            g.Clear(0x4100)
            self.release_meshes()
            self.subject = None
            self.model_error = str(exc)
            self.report("3D unavailable · " + self.model_error)
        finally:
            self.block_uploads = None
            g.BindVertexArray(0)
            g.UseProgram(0)
        return True
