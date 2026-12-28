"""An optional consumer of M7.1's presented frames for the Qt placement tools."""
from dataclasses import dataclass
from math import atan2, tau

from PySide6.QtCore import QEvent, QPointF, Qt
from PySide6.QtWidgets import QApplication, QToolButton
import numpy as np

from placement import propose, source_key
from precision import nearest
from qt_surface import Inspector
from surface_pick import STALE, WAIT, require
from surface_placement import support


@dataclass(frozen=True, eq=False)
class Preview:
    frame: object
    stamp: tuple
    support: object
    heading: object
    plan: object
    args: tuple


class SurfacePlacement(Inspector):
    """A scene swap retires the ticket. A later overlay swap makes its successor actionable."""

    def __init__(self, view):
        super().__init__(view)
        self.rapid = view.host.rapid
        self.reviewing = False
        QApplication.instance().applicationStateChanged.connect(self.application_state)
        self.ticket = self.painted = self.ready = self.pressed = None
        self.point = self.cursor = None
        self.centre_pending = False

    def application_state(self, state):
        if self.active and state != Qt.ApplicationActive:
            self.rapid.cancel()

    def start(self):
        if self.panel is None:
            self.make_panel()
            # The pointer must be able to pass through the readout. The
            # persistent Cancel tool button stays in the Properties dock.
            self.panel.findChild(QToolButton).hide()
            self.panel.setAttribute(Qt.WA_TransparentForMouseEvents)
            self.text.setAccessibleName("Visible surface placement in native units")
        self.v.installEventFilter(self)
        self.active = True
        self.invalidate(WAIT)
        self.v.update()

    def stop(self):
        if self.active:
            self.active = False
            self.v.removeEventFilter(self)
            self.clear()
            self.invalidate("")
            self.release()
            self.v.update()

    def clear(self):
        self.centre_pending = False
        self.cursor = self.point = self.ticket = self.painted = self.ready = self.pressed = None
        self.aiming = False
        if self.panel:
            self.panel.hide()

    def show(self, reason="", hit=None):
        self.reason = reason
        if self.active and reason and not self.v.inspection.active:
            self.rapid.cancel()
            self.rapid.status(reason+" · aim again or choose Plane Y")

    def begin(self, destination):
        # Only continue following a stationary pointer across ordinary animation.
        if self.ticket:
            if self.ticket.frame.state != self.state() or self.ticket.stamp != self.stamp():
                self.rapid.cancel()
            else:
                self.rapid.preview = self.ticket = self.painted = self.ready = None
                self.panel.hide()
        super().begin(destination)

    def swapped(self):
        if not self.active:
            return
        if self.composite is not None:
            self.presented, self.composite = self.composite, None
            if self.centre_pending and not self.v.sequence:
                self.motion(QPointF(self.v.width()/2, self.v.height()/2))
            elif self.aiming and self.point is not None and not self.v.sequence and not self.reviewing:
                self.motion(self.point)
        elif self.ticket and self.ticket is self.painted and self.panel.isVisible():
            self.ready = self.ticket

    def stamp(self):
        r = self.rapid
        return (r.stamp(), tuple(r.input.items()), r.settings.repeat, r.offset.text(),
                tuple((key, w.text()) for key, w in r.fields.items()),
                r.target.currentIndex(), self.v.host.active)

    def read(self, frame, pixel):
        v, h = self.v, self.v.host
        require(self.active and not v.inspection.active and self.current(frame)
                and not h.world_preview and not h.link and h.scope == "Objects"
                and not h.process and not h.running and not h.switching, STALE)
        v.make_current()
        hit = self.target.read(frame, pixel)
        require(self.current(frame) and hit.serial == frame.serial and hit.tick == frame.tick
                and hit.pixel == pixel and 1 <= hit.draw <= len(frame.batches)
                and hit.batch is frame.batches[hit.draw-1], STALE)
        return hit

    def solve(self, frame, point):
        try:
            offset = int(self.rapid.offset.text().strip())
        except ValueError:
            raise ValueError("Use a whole Y offset in native units") from None
        hit = self.read(frame, frame.pixel(*point.toTuple()))
        return support(self.v.host, frame, hit, offset, self.read)

    def motion(self, pos, anchor=None):
        r, v, frame = self.rapid, self.v, self.presented
        h = v.host
        self.centre_pending = False
        self.ticket = self.painted = self.ready = None
        r.preview = None
        if not frame:
            r.cancel()
            if not self.pending and not self.composite:
                v.update()
            return r.status(self.reason or WAIT)
        try:
            self.cursor = point = QPointF(anchor if anchor is not None else pos)
            require(r.valid() and r.target.currentIndex() == 1, "Tool changed · reselect it")
            stamp = self.stamp()
            base = self.solve(frame, point)
            yaw = None
            if anchor is not None:
                x, y, z = base.point
                end = r.point(v, pos, y)
                require(end[0] != x or end[2] != z, "Drag farther to set heading")
                yaw = nearest(atan2(end[0]-x, end[2]-z)*65536/tau)%65536
            args = r.values(base.point, yaw)
            plan = propose(h, h.tool, *args)
            require(self.current(frame) and stamp == self.stamp(), STALE)
            key, o = next(iter(plan.rows.items()))
            face = base.hit
            x, y, z = face.xyz
            source = source_key(h.k, o) or h.tool
            direction = "up" if base.offset > 0 else "down" if base.offset < 0 else "on face"
            lines = [f"{face.batch.owner} · draw {face.draw} tri {face.triangle} · frame {frame.serial}",
                     f"Hit {x:.1f}  {y:.1f}  {z:.1f}",
                     f"Y {base.base[1]:.2f} · {base.offset:+d} units {direction}",
                     f"Origin {base.point[0]}  {base.point[1]}  {base.point[2]}",
                     f"{key} · {source} · heading {o['yaw']}"]
            if plan.deployments:
                lines.append("Review Startup + Appear "+key)
            self.point, self.aiming, self.reason = point, True, ""
            self.ticket = Preview(frame, stamp, base, yaw, plan, args)
            r.owner, r.preview, r.args = v, plan, args
            display = lines
            if max(map(self.text.fontMetrics().horizontalAdvance,lines)) > h.width()-105:
                display = [f"{face.batch.owner} · tri {face.triangle} · #{frame.serial}",
                           f"Hit {x:.0f} {y:.0f} {z:.0f}",
                           f"Y {base.base[1]:.1f} · {base.offset:+d} {direction}",
                           "→ "+" ".join(map(str,base.point)),
                           f"{key} · yaw {o['yaw']}"]
            # At large text sizes leave the pointed part of a short view
            # clear. Properties and accessibility keep the full precision.
            if self.text.fontMetrics().lineSpacing()*len(display)+12 > h.height()*.43:
                display = [f"{face.batch.owner} · tri {face.triangle} · Y {base.offset:+d}",
                           f"Hit {x:.0f} {y:.0f} {z:.0f}",
                           "→ "+" ".join(map(str,base.point))]
            self.display(display)
            self.text.setAccessibleDescription("\n".join(lines))
            self.panel.setToolTip("\n".join(lines)+"\nClick or Enter to place · Esc cancels")
            r.status("\n".join(lines))
        except (ValueError, RuntimeError, KeyError, IndexError, OSError, np.linalg.LinAlgError) as exc:
            self.show(str(exc) or "Surface unavailable")
            self.cursor = point
            v.markers.update()

    def verify(self, ticket):
        r = self.rapid
        require(ticket is not None and ticket is self.ticket and ticket is self.ready
                and ticket.frame is self.presented and ticket.plan is r.preview
                and r.owner is self.v and r.valid() and r.args == ticket.args
                and self.stamp() == ticket.stamp and self.panel.isVisible(), "Preview expired · aim again")
        require(self.solve(ticket.frame, self.point) == ticket.support
                and r.values(ticket.support.point, ticket.heading) == ticket.args
                and self.ticket is ticket and self.ready is ticket
                and self.current(ticket.frame) and self.stamp() == ticket.stamp,
                "Surface changed · aim again")

    def press(self, pos):
        self.pressed = None
        if self.ticket and self.ready is self.ticket and self.ticket.frame is self.presented:
            try:
                if self.presented.pixel(*pos.toTuple()) == self.ticket.support.hit.pixel:
                    self.pressed = self.ticket
            except ValueError:
                pass

    def accept(self, pos, anchor):
        ticket = self.ticket
        if not ticket or not self.ready or (anchor is None and ticket is not self.pressed):
            self.motion(pos, anchor)
            if self.ticket:
                self.v.host.notice("Check the fresh preview · click again or press Enter")
            return
        if anchor is not None:
            end = self.rapid.point(self.v, pos, ticket.support.point[1])
            x, _, z = ticket.support.point
            yaw = nearest(atan2(end[0]-x, end[2]-z)*65536/tau)%65536
            if ticket.heading != yaw or (x,z) == (end[0],end[2]):
                self.motion(pos, anchor)
                return
        self.rapid.commit(ticket.plan, ticket.args)

    def eventFilter(self, view, event):
        if not self.active or view.inspection.active:
            return False
        kind = event.type()
        if kind in (QEvent.Resize, QEvent.Move, QEvent.DevicePixelRatioChange, QEvent.Hide):
            self.rapid.cancel()
            self.invalidate("")
            view.update()
        elif kind in (QEvent.Leave, QEvent.FocusOut, QEvent.WindowDeactivate):
            if not self.reviewing and (self.rapid.owner is view or self.cursor is not None):
                self.rapid.cancel()
        elif kind in (QEvent.ShortcutOverride, QEvent.KeyPress) and not view.sequence:
            arrows = {Qt.Key_Left:(-1,0), Qt.Key_Right:(1,0), Qt.Key_Up:(0,-1), Qt.Key_Down:(0,1)}
            mods = event.modifiers()
            if event.key() in arrows and mods in (Qt.AltModifier, Qt.AltModifier | Qt.ShiftModifier):
                event.accept()
                if kind == QEvent.KeyPress:
                    step = 10 if mods & Qt.ShiftModifier else 1
                    p = self.cursor if self.cursor is not None else QPointF(view.width()/2,view.height()/2)
                    p = p + QPointF(*arrows[event.key()])*step
                    self.motion(QPointF(min(view.width()-1,max(0,p.x())), min(view.height()-1,max(0,p.y()))))
                return True
        return False
