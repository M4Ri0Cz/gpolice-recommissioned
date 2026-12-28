"""Qt map pointer ownership. Only a matching release may dispatch an edit."""

import math
from types import SimpleNamespace

from PySide6.QtCore import Qt, QPointF
from PySide6.QtGui import QCursor, QColor, QPainter, QPen, QPolygonF
from PySide6.QtWidgets import QApplication, QMenu, QWidget

import view_units as units
from qt_cursor import return_target
from navigation import drag_action, UNIT
from precision import EDIT
from placement import RAPID
from qt_handles import Handles, draw_handles
from preview_graphics import view_rect

L, M, R = Qt.LeftButton, Qt.MiddleButton, Qt.RightButton


def pointer(event):
    modifiers = event.modifiers()
    flags = sum(flag for mod, flag in (
        (Qt.ShiftModifier, units.SHIFT), (Qt.ControlModifier, units.CONTROL),
        (Qt.AltModifier, units.ALT)) if modifiers & mod)
    button = {L: 1, M: 2, R: 3}.get(event.button() if hasattr(event, "button") else None, 0)
    return SimpleNamespace(x=event.position().x(), y=event.position().y(), state=flags, button=button)


def projected(view, coords):
    a, b = {"plan": (0, 2), "front": (0, 1), "side": (2, 1)}[view.view_key]
    return QPointF(*view.screen(coords[a]*UNIT, coords[b]*UNIT))


def eye_marker(view):
    eye = view.camera.v.eye
    centre = projected(view, eye)
    delta = projected(view, eye + view.camera.nav.forward()) - centre
    length = math.hypot(delta.x(), delta.y())
    return centre, delta/length if length > 1e-6 else None


def eye_grip(view, pos):
    centre, axis = eye_marker(view)
    offset = pos - centre
    if math.hypot(offset.x(), offset.y()) <= 9:
        return offset
    if axis is not None:
        along = QPointF.dotProduct(offset, axis)
        across = abs(offset.x()*axis.y() - offset.y()*axis.x())
        if 5 <= along <= 21 and across <= (along-5)*7/13 + 3:
            return offset
    return None


class Indicator(QWidget):
    """A transparent sibling of the map drawing pass. Never part of picking."""
    def __init__(self, pane):
        super().__init__(pane)
        self.setAttribute(Qt.WA_TransparentForMouseEvents)
        self.setStyleSheet("background:transparent")
        self.pane = pane

    def paintEvent(self, event):
        view = self.pane
        camera = view.host.camera
        if hasattr(view.host, "selection"):
            with QPainter(self) as draw:
                draw_handles(view, draw)
                view.host.rapid.draw(view, draw)
                if view.host.world_preview:
                    view.host.world_preview.overlay(view,draw)
                if view.host.link:
                    view.host.link.draw(view,draw)
                if view.host.construction:
                    view.host.construction.overlay_guides(view, draw)
        if not camera.show:
            return
        p, axis = eye_marker(view)
        target = projected(view, camera.nav.pivot)
        with QPainter(self) as draw:
            draw.setRenderHint(QPainter.Antialiasing)
            # Keyline the amber guide on light paper. Dash lengths are in
            # pen-width units, so both passes must share the same endpoints.
            light = view.view_key != "plan" or view.colours.light
            passes = (("#182234", 1.6), ("#ffcf73", 0)) if light else (("#ffcf73", 0),)
            for ink, edge in passes:
                pen = QPen(QColor(ink), 1+edge, Qt.SolidLine, Qt.FlatCap)
                pen.setDashPattern([4/(1+edge), 3/(1+edge)])
                draw.setPen(pen)
                draw.drawLine(p, target)
                draw.setPen(QPen(QColor(ink), 1.6+edge, Qt.SolidLine, Qt.RoundCap, Qt.RoundJoin))
                draw.drawEllipse(p, 5, 5)
                if axis is not None:
                    side = QPointF(-axis.y(), axis.x())*7
                    draw.drawPolyline(QPolygonF([p+axis*18+side, p+axis*5, p+axis*18-side]))


def cross(painter, point):
    painter.setPen(QPen(QColor("#ffcf73"), 1.5))
    for axis in (QPointF(1, 0), QPointF(0, 1)):
        for sign in (-1, 1):
            painter.drawLine(point+axis*(3*sign), point+axis*(9*sign))


class MapInput:
    @property
    def camera(self):
        return self.host.camera

    def content(self, pos):
        if not (0 <= pos.x() < self.width() and 0 <= pos.y() < self.height()):
            return False
        if self.view_key != "3d":
            return True
        x, y, w, h = view_rect(self.host.graphics, self.width(), self.height())
        return x <= pos.x() < x+w and self.height()-y-h <= pos.y() < self.height()-y

    def ortho_hit(self, pt):
        h = self.host
        hits = []
        for key, o in (h.scene.items() if self.view_key == "plan" else self.objects()):
            if h.shown(o) and not h.locked[h.layer(o)]:
                plan = self.view_key == "plan"
                x, y = self.screen(o["x"], o["z"]) if plan else self.screen(o[self.axis], o["y"])
                distance = math.hypot(pt.x-x, pt.y-y)
                if distance <= units.size(12):
                    hits.append((distance, not plan and key != h.selected,
                                 0 if plan else abs(o[self.depth]-self.depth_origin()), key))
        return min(hits)[-1] if hits else None

    def hit_at(self, pt):
        if self.view_key != "3d":
            return self.ortho_hit(pt)
        key, _, markers = self.sample(pt.x, pt.y)
        closest = markers[0] if markers else None
        if closest and (closest[0] <= units.size(6) or key is None):
            return closest[1]
        return key

    def mousePressEvent(self, event):
        h = self.host
        n = self.camera.nav
        pos, pt = event.position(), pointer(event)
        mask = event.buttons()
        three = self.view_key == "3d"
        if h.process or h.running or not pt.button:
            self.cancel_input()
            return
        old = self.sequence
        if old or mask != event.button():
            if (not old or old.mode in ("handle", "eye") or mask != L|R or old.button == event.button() or old.chord
                    or old.spent or old.target != self.target() or n.controls.no_chord
                    or (old.moved and old.mode in ("cell", "heading", "transform", "parts", "box", "object", "select"))):
                self.cancel_input()
                return
            # A chord supersedes a pending click, never a running transform.
            self.drag = self.movement = None
            mode = (drag_action(n.profile, n.mode, 0, False, False, True, False, True)
                    if three else "zoom" if n.profile == "Classic" else "pan2")
            self.begin(event, mode, None, True)
            return
        self.last_edit = False
        activating = self.view_key != h.active or getattr(self, "activating", False)
        self.activating = False
        if three and self.placement.active and event.button() == L and not activating:
            self.placement.press(pos)
        else:
            h.rapid.cancel()
        h.activate(self.view_key)
        self.grab_focus()
        if not self.content(pos):
            self.cancel_input()
            return
        hit = None
        mode = "consume"
        left = event.button() == L
        selecting = h.scope == "Objects" and h.tool == "Select"
        ctrl, alt = bool(pt.state & units.CONTROL), bool(pt.state & units.ALT)
        precision = h.scope == "Objects" and h.tool in EDIT[1:]
        if (left and not three and selecting and not pt.state and not h.link
                and self.camera.show):
            grip = eye_grip(self, pos)
            if grip is not None:
                self.begin(event, "eye", grip)
                return
        if left and h.link:
            grip = h.link.handle(self,pos) if not h.link.picking else None
            if grip or h.link.picking:
                self.begin(event,"link",(h.link,grip,self.hit_at(pt) if not grip else None,h.link.picking))
                return
        if left and h.tool in RAPID:
            if activating or (three and (self.keys or n.look)):
                h.notice("Pane active · click again to place")
                self.begin(event, "consume", None)
                self.sequence.spent = True
                return
            if h.tool == "Actor" and (not three or pt.state & units.SHIFT) and not alt:
                self.begin(event, "heading", None)
                return
        if precision and left and not (three and alt and n.profile == "Modern"):
            if three and (self.keys or n.look):
                self.cancel_input()
                h.notice("Finish camera movement before editing.")
                return
            handles = Handles(self)
            handle = handles.hit(pos)
            if handle and not pt.state & units.SHIFT:
                if h.precision.arm(self):
                    self.begin(event, "handle", handles.capture(handle, pos))
                return
            hit = self.hit_at(pt)
            if not three:
                self.begin(event, "pick", hit)
                return
        if three:
            if not left and pt.button == 3:
                # Freeze the ray and scene identity. Look drags need no GPU read.
                # Resolve both endpoints in a single ID pass only on a valid click.
                hit = n.snapshot()
            if left and h.scope != "Objects":
                hit = self.cell_hit(pos)
            elif left and selecting:
                hit = self.hit_at(pt)
            if left and selecting and (ctrl or (alt and n.profile != "Modern")):
                self.press(self, pt)
            if self.movement:
                mode = "transform"
            else:
                background = (not isinstance(hit, str) or (n.profile == "Classic" and hit not in h.selection)
                              or (n.controls.no_chord and n.mode != "Fly"))
                mode = drag_action(n.profile, n.mode, pt.button, bool(pt.state & units.SHIFT),
                                   alt, background, selecting)
        elif not left:
            mode = "pan2"
            if self.view_key == "plan" and event.button() == R and h.scope == "Cells":
                hit = self.cell_hit(pos)
        elif h.scope != "Objects":
            if self.view_key == "plan":
                mode = ("box" if alt else "parts") if h.scope == "Contents" and ctrl else "cell"
                hit = self.cell_hit(pos)
            elif n.profile == "Classic":
                mode = "pan2"
        elif selecting:
            hit = self.ortho_hit(pt)
            if hit:
                mode = "object"
            elif n.profile == "Classic" and not self.camera.marquee:
                mode = "pan2"
            else:
                mode = "select"
        elif self.view_key == "plan":
            mode = "place"
        self.begin(event, mode, hit)

    def begin(self, event, mode, hit, chord=False):
        pos = event.position()
        self.watch_device(event.pointingDevice(), "pointer")
        self.sequence = SimpleNamespace(button=event.button(), mask=event.buttons(), start=pos,
            origin=self.sequence.origin if chord else event.globalPosition().toPoint(),
            last=pos, target=self.target(), mode=mode, hit=hit, moved=False, point=pointer(event),
            plane=self.host.rapid.frame(self) if self.host.tool in RAPID else None,
            chord=chord, spent=False, started=False, peak=0., pane=self.view_key, device=event.pointingDevice())

    def excursion(self, seq, pos):
        seq.peak = max(seq.peak, (pos-seq.start).manhattanLength())
        seq.moved = seq.peak >= max(4, QApplication.startDragDistance())

    def finish_camera_drag(self, restore=True):
        origin = getattr(self, "_camera_origin", None)
        if origin is None:
            return
        self._camera_origin = None
        self._warp_pending = False
        grabbed = QWidget.mouseGrabber() is self
        try:
            if restore and QApplication.platformName() == "xcb":
                adjust = grabbed and getattr(QApplication.instance(), "gped_scaled_unlock", False)
                QCursor.setPos(return_target(self, origin, adjust))
        finally:
            if grabbed:
                self.releaseMouse()
            QApplication.restoreOverrideCursor()
            QApplication.setAttribute(Qt.AA_CompressHighFrequencyEvents, self._compress_motion)

    def camera_motion(self, seq, pos):
        x11 = QApplication.platformName() == "xcb"
        if getattr(self, "_camera_origin", None) is None:
            self._camera_origin = seq.origin
            self._warp_pending = False
            self._compress_motion = QApplication.testAttribute(Qt.AA_CompressHighFrequencyEvents)
            QApplication.setOverrideCursor(Qt.BlankCursor)
            if x11:
                # Acknowledge each recenter in order, including under fast input.
                QApplication.setAttribute(Qt.AA_CompressHighFrequencyEvents, False)
                self.grabMouse(QCursor(Qt.BlankCursor))
        delta = pos - seq.last
        if x11 and QWidget.mouseGrabber() is self:
            anchor = QPointF(self.mapFromGlobal(self._camera_origin))
            if self._warp_pending and (pos-anchor).manhattanLength() < 1:
                self._warp_pending = False
                return 0., 0., pos
            if not self._warp_pending and pos != anchor:
                self._warp_pending = True
                QCursor.setPos(self._camera_origin)
            # Events queued before the warp still use the previous real point.
        return delta.x(), delta.y(), pos

    def mouseMoveEvent(self, event):
        seq = self.sequence
        pt = pointer(event)
        if not seq:
            ui = self.host.construction
            if ui and self.view_key=="plan" and ui.street.routes.active:
                hit=self.cell_hit(event.position())
                key=hit[0] if hit else None
                if ui.street.routes.hover!=key:
                    ui.street.routes.hover=key
                    self.update()
            if ui and self.view_key=="plan" and self.host.scope=="Cells" and ui.tabs.currentIndex()==2:
                ui.pointer(self, event.position())
            if self.host.tool in RAPID and not event.buttons() and not (getattr(self, "keys", None) or self.camera.nav.look):
                self.host.rapid.motion(self, event.position())
                return
            p = self.host.precision
            if p.base:
                handle = Handles(self).hit(event.position())
                hover = (self, handle) if handle else None
                if hover != p.hover:
                    p.hover = hover
                    p.repaint()
            if self.view_key != "3d":
                self.motion(self, pt)
            return
        if (event.buttons() != seq.mask or event.pointingDevice() != seq.device or
                seq.target != self.target() or self.host.running):
            self.cancel_input()
            return
        self.excursion(seq, event.position())
        if not seq.moved:
            if self.view_key != "3d" or not self.placement.active:
                self.update()
            return
        pos = event.position()
        if seq.mode in ("look", "drive", "pan", "strafe", "orbit", "pan2", "zoom"):
            dx, dy, pos = self.camera_motion(seq, pos)
            if not dx and not dy:
                seq.last = pos
                return
        else:
            # Edit tools keep absolute coordinates and a visible pointer.
            pos = QPointF(max(0., min(self.width()-1., pt.x)), max(0., min(self.height()-1., pt.y)))
        first = not seq.started
        seq.started = True
        seq.last = pos
        mode = seq.mode
        if mode == "eye":
            self.drag_eye(seq, pos, first)
        elif mode=="cell":
            from qt_city_drag import Gesture
            if first:
                seq.city=Gesture.begin(self,seq)
            if seq.city:
                hit=self.cell_hit(pos) if self.content(pos) else None
                seq.city.update(hit[0] if hit else None)
        elif mode == "heading":
            self.host.rapid.motion(self, pos, seq.start)
        elif mode == "handle":
            seq.hit.drag(pos)
        elif mode in ("look", "drive", "pan", "strafe", "orbit"):
            self.camera.nav.drag(mode, dx, dy)
            self.camera.changed()
        elif mode in ("pan2", "zoom"):
            self.camera.follow.discard(self.view_key)
            if mode == "zoom":
                self.zoom_by(seq.point, dy/50)
                return
            factor = 1.
            if self.camera.nav.profile == "Classic":
                factor = .5 if seq.button == L else 2 if seq.button == R else 1
            if self.view_key == "plan":
                self.cx -= dx*factor/self.zoom
                self.cz += dy*factor/self.zoom
            else:
                u, y = self.centre
                self.centre = (u-dx*factor/self.zoom, y+dy*factor/self.zoom)
            self.update()
        elif mode in ("object", "select"):
            if first and not self.drag:
                self.press(self, seq.point)
                seq.target = self.target()
            self.motion(self, pt)
        elif mode == "marquee":
            self.markers.update()

    def drag_eye(self, seq, pos, first):
        if first:
            # Keep the source projection fixed while other panes follow.
            self.camera.record_jump()
            self.camera.follow.discard(self.view_key)
        self.camera.move_eye(self, pos - seq.hit, dragging=True)

    def mouseReleaseEvent(self, event):
        if (self.sequence and self.sequence.chord and event.buttons()
                and getattr(self, "_camera_origin", None) is not None):
            self.sequence.mask = event.buttons()
            return
        self.finish_camera_drag()
        seq, self.sequence = self.sequence, None
        h = self.host
        if (not seq or seq.chord or event.button() != seq.button or event.buttons() or
                event.pointingDevice() != seq.device or h.running or h.process or
                seq.target != self.target() or not self.content(event.position())):
            if getattr(seq,"city",None):
                seq.city.clear()
                h.notice("Drag cancelled")
            self.cancel_input()
            return
        self.excursion(seq, event.position())
        if seq.mode == "eye":
            if seq.moved:
                self.drag_eye(seq, event.position(), not seq.started)
            return
        pt = pointer(event)
        pt.state = seq.point.state
        before = h.p
        waypoint = h.scope == "Objects" and h.tool == "Waypoint" and seq.button == L
        try:
            if seq.mode == "link":
                link,grip,key,mode = seq.hit
                if link is h.link and mode == link.picking:
                    if grip and seq.moved:
                        link.drag(grip,self,event.position()-seq.start)
                    elif not seq.moved and not grip and key == self.hit_at(pointer(event)):
                        link.picked(key)
            elif seq.mode == "heading" and seq.moved:
                if (not seq.spent and seq.plane == h.rapid.frame(self) and
                        (event.position()-seq.start).manhattanLength() >= max(4, QApplication.startDragDistance())):
                    h.rapid.motion(self, event.position(), seq.start, release=True)
                else:
                    h.rapid.cancel()
            elif seq.mode == "handle":
                if seq.moved and (event.position()-seq.start).manhattanLength() >= max(4, QApplication.startDragDistance()):
                    seq.hit.drag(event.position())
                    h.precision.commit()
                else:
                    h.precision.cancel()
            elif seq.moved:
                if seq.mode=="cell":
                    from qt_city_drag import Gesture
                    city=seq.city if hasattr(seq,"city") else Gesture.begin(self,seq)
                    if city:
                        hit=self.cell_hit(event.position())
                        try:
                            h.invoke(lambda:city.release(hit[0] if hit else None))
                        finally:
                            city.clear()
                elif seq.mode in ("parts", "box") and h.construction.key:
                    if (event.position()-seq.start).manhattanLength() >= max(4, QApplication.startDragDistance()):
                        self.parts_drag(seq.start, event.position(), seq.mode == "box")
                elif seq.mode in ("transform", "object", "select") and self.drag:
                    if (event.position()-seq.start).manhattanLength() >= max(4, QApplication.startDragDistance()):
                        self.release(self, pt)
                elif seq.mode == "marquee":
                    self.marquee(seq, event.position())
            elif not seq.spent:
                self.click_release(seq, event)
        finally:
            if self.view_key == "3d":
                self.placement.pressed = None
            self.last_edit = before is not h.p
            self.drag = self.movement = None
            if self.view_key == "3d":
                if self.camera.nav.profile == "Modern" and not self.camera.nav.latch and seq.button == R:
                    self.unfocus()
                self.markers.update()
            # A successful placement already requested exactly the views it
            # changed. Do not enqueue another GL frame for a marker-only edit.
            if not (self.view_key == "3d" and waypoint and self.last_edit):
                self.update()

    def click_release(self, seq, event):
        h = self.host
        pt = seq.point
        pos = event.position()
        if seq.button == R:
            if self.view_key == "plan" and seq.hit:
                if self.cell_hit(pos) == seq.hit:
                    from qt_blocks import context
                    h.invoke(lambda: context(h.construction, self, event, seq.hit[0]))
            else:
                self.context_menu(seq, event)
            return
        if seq.button != L:
            return
        extend = bool(pt.state & units.SHIFT or
                      (self.camera.nav.profile == "Classic" and pt.state & units.CONTROL))
        if seq.mode == "enter" or h.scope != "Objects":
            if not seq.hit or self.cell_hit(pos) != seq.hit:
                return
            if seq.mode == "enter":
                h.invoke(lambda: h.block_hit(*seq.hit, enter=True))
            elif self.view_key == "plan":
                from qt_blocks import point
                h.invoke(lambda: point(h.construction, self, event, extend))
            else:
                h.invoke(lambda: h.block_hit(*seq.hit, extend=extend))
        elif h.tool in EDIT[1:]:
            if self.hit_at(pointer(event)) == seq.hit and isinstance(seq.hit, str):
                h.pick_object(seq.hit, extend)
        elif h.tool in RAPID:
            if seq.plane == h.rapid.frame(self) and not (self.view_key == "3d" and
                    (self.keys or self.camera.nav.look or (self.camera.nav.profile == "Modern" and pt.state & units.ALT))):
                if self.view_key == "3d" and self.placement.active and self.placement.presented:
                    frame = self.placement.presented
                    try:
                        changed = frame.pixel(*event.position().toTuple()) != frame.pixel(*seq.start.toTuple())
                    except ValueError:
                        changed = True
                    if changed:
                        h.rapid.cancel()
                        h.notice("Pointer moved · aim again")
                        return
                h.rapid.motion(self, seq.start, release=True)
        elif h.tool != "Select":
            if self.view_key == "plan":
                h.place(*self.world(pt.x, pt.y))
            elif self.view_key == "3d":
                hit = self.ray_plane(pt.x, pt.y, h.place_y if h.tool != "Paint" else 0)
                if hit:
                    h.place(*hit)
                else:
                    h.notice("Aim toward the placement altitude.")
        elif self.hit_at(pointer(event)) == seq.hit:
            if self.view_key == "3d":
                if isinstance(seq.hit, tuple):
                    h.invoke(lambda: h.block_hit(*seq.hit, extend=extend))
                elif seq.mode != "transform" or self.camera.nav.profile == "Classic":
                    h.pick_object(seq.hit, extend)
            else:
                if extend:
                    pt.state |= units.SHIFT
                self.press(self, pt)
                if self.drag and self.drag[0] == "box":
                    self.release(self, pt)

    def context_menu(self, seq, event):
        menu = QMenu(self)
        h = self.host
        actions = {}
        h.rapid.context(self, seq.start, menu, actions)
        if self.view_key == "3d":
            if seq.hit != self.camera.nav.snapshot():
                menu.deleteLater()
                return
            key, point, markers = self.sample(seq.point.x, seq.point.y, event.position())
            if key is False:
                menu.deleteLater()
                return
            if point is not None:
                def aim():
                    self.camera.remember()
                    self.camera.nav.aim(point, "Surface")
                    self.camera.changed()
                actions[menu.addAction("Set orbit point here")] = aim
            if h.scope == "Objects":
                choices = list(dict.fromkeys([k for _, k in markers]+([key] if isinstance(key, str) else [])))
                if choices:
                    picks = menu.addMenu("Pick list")
                    for k in choices:
                        actions[picks.addAction(f"{h.scene[k]['name']} · {k}")] = lambda key=k: h.select(key)
        else:
            if self.view_key == "plan" and h.tool == "Rotate" and len(h.selection) > 1:
                coords = self.world(*seq.start.toTuple())
                actions[menu.addAction("Set rotation pivot here")] = lambda: h.precision.pick(*coords)
            if h.scope == "Objects":
                choices = []
                for key, o in (h.scene.items() if self.view_key == "plan" else self.objects()):
                    if not h.shown(o) or h.locked[h.layer(o)]:
                        continue
                    x, y = (self.screen(o["x"], o["z"]) if self.view_key == "plan"
                            else self.screen(o[self.axis], o["y"]))
                    if math.hypot(x-seq.point.x, y-seq.point.y) <= units.size(12):
                        depth = "y" if self.view_key == "plan" else self.depth
                        choices.append((o[depth], key))
                if choices:
                    picks = menu.addMenu("Pick list")
                    for value, key in sorted(choices):
                        item = picks.addAction(f"{h.scene[key]['name']} · {key} · {depth.upper()} {value}")
                        actions[item] = lambda k=key: h.select(k)
            actions[menu.addAction("Move camera here")] = lambda: self.camera.move_eye(self, seq.start)
        for name in ("Frame selection", "Camera Back", "Go to player", "Reset view"):
            menu.addAction(h.commands[name])
        chosen = menu.exec(event.globalPosition().toPoint())
        if chosen in actions and seq.target == self.target():
            h.invoke(actions[chosen])
        menu.deleteLater()

    def wheelEvent(self, event):
        event.accept()
        if self.host.running or not self.content(event.position()):
            return
        self.host.rapid.cancel()
        ticks = event.angleDelta().y()/120 or event.pixelDelta().y()/60
        seq = self.sequence
        if self.view_key == "3d" and seq and seq.mask == R:
            seq.spent = True
            self.camera.nav.change_speed(ticks)
            self.camera.changed(False)
        elif seq or event.buttons():
            self.cancel_input()
        elif self.view_key == "3d":
            self.camera.dolly(ticks)
        else:
            self.camera.follow.discard(self.view_key)
            self.zoom_by(pointer(event), -ticks)
