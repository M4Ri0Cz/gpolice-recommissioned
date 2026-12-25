"""Projected handles, hit regions and feedback outside the GL object-ID pass."""
from math import atan2, cos, degrees, hypot, radians, sin

from PySide6.QtCore import QPointF, QRectF, Qt
from PySide6.QtGui import QColor, QPainter, QPen, QPolygonF
from PySide6.QtWidgets import QApplication

from navigation import UNIT
from precision import EDIT, PLANES, rotate, solve_screen
from qt_precision import position

INK = "#122030"
BLUE = "#71caff"
AXES = {"x": "#ff907f", "y": "#8bdd95", "z": "#73bcff"}
END_ON = "End-on handle · use Front, Side or numeric entry."


def length(p):
    return hypot(p.x(), p.y())


def project(v, xyz):
    if v.view_key != "3d":
        a, b = PLANES[v.view_key]
        return QPointF(*v.screen(xyz["xyz".index(a)], xyz["xyz".index(b)]))
    if v.failure or not hasattr(v, "matrix"):
        return None
    x, y, w, h = v.view_bounds
    u, t, z, d = v.matrix @ [*(n / UNIT for n in xyz), 1.]
    if d <= 0 or abs(z) > d:
        return None
    return QPointF(x+(u/d+1)*w/2, v.height()-y-h+(1-t/d)*h/2)


def basis(v, t):
    # Logical pixels per native unit at the captured depth, including letterboxing.
    local = t.local and v.view_key in ("3d", "plan")
    yaw = t.poses[t.primary]["yaw"] if local else 0
    x, z = rotate(1, 0, yaw)
    if v.view_key != "3d":
        if v.view_key == "plan":
            return {"x": QPointF(x, -z)*v.zoom, "z": QPointF(-z, -x)*v.zoom}, v.zoom
        return {v.axis: QPointF(v.zoom, 0), "y": QPointF(0, -v.zoom)}, v.zoom
    m = v.matrix
    _, _, w, h = v.view_bounds
    u, r, _, d = m @ [*(n/UNIT for n in t.pivot), 1.]
    def vector(axis):
        a, b, _, e = m @ [*axis, 0]
        return QPointF((a-u*e/d)*w, (r*e/d-b)*h) / (2*d*UNIT)
    vectors = {"x": vector((x, 0, z)), "z": vector((-z, 0, x)), "y": vector((0, 1, 0))}
    scale = length(vector((cos(v.yaw), 0, -sin(v.yaw))))
    return vectors, scale


class Handles:
    """Frozen projection. The drag origin never follows its moving preview."""
    def __init__(self, view):
        self.v = view
        self.points = {}
        self.weak = set()
        self.t = view.host.precision.base
        if not self.t or view.host.scope != "Objects" or view.host.running:
            return
        t = self.t
        self.c = project(view, t.pivot)
        if self.c is None or not view.content(self.c):
            return
        if view.view_key in ("front", "side"):
            if t.primary not in dict(view.objects()):
                return
        self.vectors, self.scale = basis(view, t)
        self.radius = max(24, min(64, (min(view.width(), view.height())-32)/2))
        if t.tool == "Rotate":
            self.points["turn"] = self.c + QPointF(self.radius, 0)
        elif t.tool == "Resize":
            self.points["radius"] = self.grip(t.poses[t.primary]["radius"] * self.scale)
        else:
            self.points["centre"] = self.c
            dirs = {}
            for a, vec in self.vectors.items():
                if length(vec) < self.scale*.12:
                    self.weak.add(a)
                    continue
                dirs[a] = vec / length(vec)
                self.points[a] = self.c + dirs[a] * min(76, self.radius+12)
            for axes in ("xz", "xy", "zy"):
                if all(a in dirs for a in axes):
                    u, v = (dirs[a] for a in axes)
                    if abs(u.x()*v.y()-v.x()*u.y()) > .22:
                        self.points[axes] = self.c + (u+v)*25

    def grip(self, size):
        distance = max(18, size)
        end = self.c + QPointF(distance, 0)
        # A clipped rim still has a tethered horizontal grip in the pane.
        if self.v.view_key == "3d":
            x, _, w, _ = self.v.view_bounds
            right = x+w
        else:
            right = self.v.width()
        reserve = min(68, max(14, (right-self.c.x())*.32))
        return QPointF(min(right-reserve, end.x()), end.y())

    def hit(self, pos):
        if not self.points or not self.v.content(pos):
            return None
        if "turn" in self.points:
            return "turn" if abs(length(pos-self.c)-self.radius) <= 12 else None
        dist, name = min((length(pos-p), a) for a, p in self.points.items())
        if dist <= 12:
            return name
        for axis, end in self.points.items():
            if axis in AXES:
                u = end-self.c
                n = QPointF.dotProduct(pos-self.c, u) / max(1, length(u)**2)
                if .2 < n < 1 and length(pos-self.c-u*n) <= 8:
                    return axis
        return None

    def capture(self, handle, pos):
        self.handle = handle
        self.start = pos
        self.last_angle = atan2(pos.y()-self.c.y(), pos.x()-self.c.x())
        self.sweep = 0
        self.axes = handle
        if handle == "centre":
            self.axes = PLANES[self.v.view_key]
            mode = self.v.host.axis_mode
            if mode:
                self.axes = self.axes[mode-1]
        return self

    def drag(self, pos):
        p = self.v.host.precision
        dx, dy = (pos-self.start).toTuple()
        if self.handle == "turn":
            if length(pos-self.c) < 8:
                return p.preview({}, error="Drag along the ring.")
            angle = atan2(pos.y()-self.c.y(), pos.x()-self.c.x())
            self.sweep += (degrees(angle-self.last_angle)+180) % 360 - 180
            self.last_angle = angle
            values = {"yaw": self.sweep}
        elif self.handle == "radius":
            values = {"radius": dx/self.scale}
        else:
            if self.weak.intersection(self.axes):
                return p.preview({}, error=END_ON)
            try:
                amount = solve_screen((self.vectors[a].toTuple() for a in self.axes), dx, dy)
            except ValueError as exc:
                return p.preview({}, error=str(exc))
            # Fitting a point can make one step smaller than Qt's drag latch.
            # Keep the first detent reachable without bypassing click protection.
            if self.t.step:
                threshold = max(4, QApplication.startDragDistance())
                amount = tuple(n * min(1, self.t.step * length(self.vectors[a])/threshold)
                               for a, n in zip(self.axes, amount))
            values = dict(zip(self.axes, amount))
        return p.preview(values, drag=True, world=self.v.view_key in ("front", "side"))


def caption(draw, centre, text, colour="#eff3f7"):
    fm = draw.fontMetrics()
    w = fm.horizontalAdvance(text)+8
    h = fm.height()+4
    r = QRectF(centre.x()-w/2, centre.y()-h/2, w, h)
    draw.fillRect(r, QColor(INK))
    draw.setPen(QColor(colour))
    draw.drawText(r, Qt.AlignCenter, text)


def diamond(draw, c, size=7):
    draw.drawPolygon(QPolygonF([c+QPointF(x, y) for x, y in
                                 ((0, -size), (size, 0), (0, size), (-size, 0))]))


def draw_handles(v, draw):
    h = v.host
    p = h.precision
    if h.running or h.scope != "Objects" or h.tool not in EDIT or not h.selection:
        return
    draw.save()
    draw.setRenderHint(QPainter.Antialiasing)
    handles = Handles(v)
    t = handles.t
    status = "#ff938e" if p.failure else BLUE
    visible = dict(v.objects()) if v.view_key in ("front", "side") else h.scene
    for key in h.selection:
        if key not in visible or not h.shown(h.scene[key]):
            continue
        obj = h.scene[key]
        old = project(v, position(obj))
        if old is None:
            continue
        new = dict(obj, **p.changes.get(key, {}))
        dest = project(v, position(new))
        primary = key == h.selected
        draw.setPen(QPen(QColor(INK), 4))
        draw.drawEllipse(old, 11, 11)
        draw.setPen(QPen(QColor("#f1f5ff"), 2, Qt.SolidLine if primary and not p.operation else Qt.DashLine))
        draw.drawEllipse(old, 11, 11)
        if dest is None or not t:
            continue
        if p.operation:
            draw.setPen(QPen(QColor("#eff3f7"), 2, Qt.DotLine))
            draw.drawLine(old, dest)
            draw.setPen(QPen(QColor(status), 2, Qt.SolidLine if primary else Qt.DashLine))
            draw.setBrush(Qt.NoBrush)
            draw.drawEllipse(dest, 14, 14)
            if p.failure:
                for sign in (-1, 1):
                    line = QPointF(10, sign*10)
                    draw.drawLine(dest-line, dest+line)
        if p.operation and t.tool in ("Move", "Rotate") and not p.failure:
            # Show projected bounds without moving linked assets or changing picking.
            from camera_bounds import object_box
            for pose, colour, style in ((obj, "#b7c0cb", Qt.DashLine), (new, status, Qt.SolidLine)):
                box = object_box(h, pose)
                if len(box) == 8:
                    pixels = [project(v, corner) for corner in box]
                    draw.setPen(QPen(QColor(colour), 1.5, style))
                    for i, start in enumerate(pixels):
                        for bit in (1, 2, 4):
                            end = pixels[i ^ bit]
                            if not i & bit and start is not None and end is not None:
                                draw.drawLine(start, end)
        if t.tool == "Rotate":
            for point, pose, colour in ((old, obj, "#e1e6ec"), (dest, new, status)):
                a = pose["yaw"]*360/65536
                draw.setPen(QPen(QColor(colour), 2))
                draw.drawLine(point, point+QPointF(sin(radians(a)), -cos(radians(a)))*22)
        if t.tool == "Resize":
            if v.view_key == "3d":
                w = (v.matrix @ [*(n/UNIT for n in position(obj)), 1.])[3]
                scale = abs(v.matrix[1,:3] @ v.matrix[1,:3])**.5 * v.view_bounds[3]/(2*w*UNIT)
            else:
                scale = v.zoom
            for r, colour, style in ((obj["radius"], "#eff3f7", Qt.DashLine),
                                     (new["radius"], status, Qt.SolidLine)):
                draw.setPen(QPen(QColor(colour), 2, style))
                if r > 0:
                    draw.drawEllipse(old, r*scale, r*scale)
    if handles.points:
        c = handles.c
        hot = p.hover[1] if p.hover and p.hover[0] is v else None
        if t.tool == "Move":
            for key, end in handles.points.items():
                if key not in AXES:
                    continue
                vec = (end-c)/length(end-c)
                normal = QPointF(-vec.y(), vec.x())
                for colour, weight in (("#ffffff", 8), (INK, 6), (AXES[key], 4 if hot == key else 2)):
                    draw.setPen(QPen(QColor(colour), weight))
                    draw.drawLine(c, end)
                    draw.drawPolyline(QPolygonF([end-vec*22+normal*6, end-vec*14, end-vec*22-normal*6]))
                caption(draw, end, key.upper(), AXES[key])
            for i, axis in enumerate(sorted(handles.weak)):
                caption(draw, c+QPointF(-36-i*30, 26), axis.upper()+" ×", "#bac3cb")
            for key, end in handles.points.items():
                if key not in AXES:
                    caption(draw, end, "✥" if key == "centre" else key.upper(),
                            "#ffdc81" if hot == key else BLUE)
        elif t.tool == "Rotate":
            r = handles.radius
            rect = QRectF(c.x()-r, c.y()-r, r*2, r*2)
            draw.setPen(QPen(QColor(INK), 7))
            draw.drawEllipse(rect)
            draw.setPen(QPen(QColor(BLUE), 4 if hot else 2))
            draw.drawEllipse(rect)
            diamond(draw, c)
            draw.setBrush(QColor(90, 192, 255, 75))
            seq = getattr(p.owner, "sequence", None)
            start = -degrees(seq.hit.last_angle)+seq.hit.sweep if seq and seq.mode == "handle" else 90
            draw.drawPie(rect, round(start*16), round(max(-360, min(360, -p.angle))*16))
            caption(draw, c-QPointF(0, r), "Y ↻" if p.angle >= 0 else "Y ↺")
        else:
            r = p.changes.get(t.primary, {}).get("radius", t.poses[t.primary]["radius"])
            grip = handles.grip(r*handles.scale)
            draw.setPen(QPen(QColor(status), 3 if hot else 2))
            draw.drawLine(c, grip)
            draw.setBrush(QColor(INK))
            draw.drawRect(QRectF(grip.x()-8, grip.y()-8, 16, 16))
            draw.setBrush(Qt.NoBrush)
            caption(draw, c-QPointF(0, 31), f"Radius {r}", status)
    if t or len(h.selection) > 1:
        text = p.message or (f"{h.tool} ×{len(h.selection)} · {h.selected}")
        if not p.message and t:
            text += " · " + p.hint
            if handles.weak:
                text = "".join(sorted(handles.weak)).upper() + " end-on · use Front/Side · " + text
        fm = draw.fontMetrics()
        rect = draw.clipBoundingRect() if draw.hasClipping() else QRectF(v.rect())
        width = int(rect.width())-16
        if width > 30:
            # Wrap live numeric results first. Properties retains the complete text.
            lines = [""]
            for part in text.split(" · "):
                joined = (lines[-1] + " · " if lines[-1] else "") + part
                if lines[-1] and fm.horizontalAdvance(joined) > width:
                    lines.append(part)
                else:
                    lines[-1] = joined
            count = max(1, min(3 if p.message else 1, int(rect.height()/(fm.height()+4)/3)))
            for i, line in enumerate(reversed(lines[:count])):
                caption(draw, QPointF(rect.center().x(), rect.bottom()-(fm.height()+4)*(i+.5)-2),
                        fm.elidedText(line, Qt.ElideRight, width), status)
    draw.restore()
