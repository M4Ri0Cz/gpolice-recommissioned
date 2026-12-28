"""Qt surfaces for the shared projection, terrain, mesh, picking and camera code."""

import math
from snap_grid import projected_grid
import numpy as np
import perspective
from navigation import UNIT
from qt_handles import draw_handles
from placement import RAPID
from qt_camera_input import MapInput, Indicator, pointer, cross

import cairo
from PySide6.QtCore import QLineF, Qt, QPointF, QRectF, QTimer, QEvent
from PySide6.QtGui import QColor, QImage, QPainter, QPen, QSurfaceFormat
from PySide6.QtOpenGLWidgets import QOpenGLWidget
from PySide6.QtWidgets import QWidget

import view_units as units
from canvas import PlanView, PALETTE
from elevation import ElevationView
from perspective import PerspectiveView
from model_view import ModelView


class Input(MapInput):
    def bind(self, key):
        self.view_key = key
        self.sequence = None
        self.last_edit = False
        self.input_devices = {}
        self.movement = None
        self.setFocusPolicy(Qt.StrongFocus)
        self.setMouseTracking(True)
        self.setMinimumSize(48, 44)
        self.setAccessibleName(key.title() + " viewport")

    def get_allocated_width(self):
        return self.width()

    def get_allocated_height(self):
        return self.height()

    def get_mapped(self):
        return self.isVisible()

    def grab_focus(self):
        self.setFocus()

    def queue_draw(self):
        self.update()

    def queue_render(self):
        self.update()

    def focusInEvent(self, event):
        self.activating = event.reason() == Qt.MouseFocusReason and self.host.active != self.view_key
        self.host.activate(self.view_key)
        super().focusInEvent(event)

    def watch_device(self, device, kind):
        if device is not None and self.input_devices.get(kind) is not device:
            self.input_devices[kind] = device
            device.destroyed.connect(self.cancel_input, Qt.UniqueConnection)

    def cancel_input(self, *_, restore=True):
        gesture=getattr(self.sequence,"city",None)
        if gesture:
            gesture.clear()
            self.host.notice("Drag cancelled")
        self.finish_camera_drag(restore)
        if self.view_key == "3d" and self.placement.reviewing:
            self.unfocus()
            self.sequence = None
            return
        if self.host.rapid.owner is self:
            self.host.rapid.cancel()
        if self.host.precision.owner is self:
            self.host.precision.cancel()
        self.sequence = None
        self.drag = None
        self.movement = None
        if self.view_key == "3d":
            self.unfocus()
        self.update()

    def focusOutEvent(self, event):
        self.cancel_input(restore=False)
        super().focusOutEvent(event)

    def hideEvent(self, event):
        self.cancel_input(restore=False)
        if self.view_key == "3d":
            self.unfocus()
        super().hideEvent(event)

    def event(self, event):
        if event.type() == QEvent.ShortcutOverride and (getattr(self,"sequence",None) or
                (hasattr(self, "host") and hasattr(self.host, "commands") and
                 any(self.host.commands.get(name) and self.host.commands[name].shortcut().count() and
                     self.host.commands[name].shortcut()[0] == event.keyCombination()
                     for name in ("Select", "Move", "Rotate", "Resize")) and
                 (getattr(self, "keys", None) or (hasattr(self, "host") and hasattr(self.host, "camera")
                  and self.host.camera.nav.look))) or
                (event.key() == Qt.Key_Escape and getattr(self, "keys", None)) or
                (event.key() == Qt.Key_Escape and hasattr(self, "host") and
                 hasattr(self.host, "camera") and self.host.camera.nav.look)):
            event.accept()
            return True
        if hasattr(self, "sequence") and event.type() in (
                QEvent.UngrabMouse, QEvent.UngrabKeyboard, QEvent.WindowDeactivate,
                QEvent.TouchCancel, QEvent.TabletLeaveProximity, QEvent.DevicePixelRatioChange):
            self.cancel_input(restore=False)
        return super().event(event)

    def keyPressEvent(self, event):
        if self.host.tool in RAPID and event.key() in (Qt.Key_Return, Qt.Key_Enter):
            if not event.isAutoRepeat() and not self.sequence:
                r = self.host.rapid
                if self.view_key == "3d" and self.placement.active:
                    if self.placement.ready and r.preview:
                        r.commit(r.preview, r.args)
                    elif not r.preview:
                        self.placement.motion(QPointF(self.width()/2, self.height()/2))
                elif r.preview and not self.host.perspective.placement.ticket:
                    r.commit(r.preview, r.args)
                elif r.fields:
                    self.host.notice("Preview a position or use Placement values first.")
            return
        gesture=getattr(self.sequence,"city",None)
        if gesture and event.key()==Qt.Key_R and event.modifiers() in (Qt.NoModifier,Qt.ShiftModifier):
            if not event.isAutoRepeat():
                gesture.rotate(-1 if event.modifiers()==Qt.ShiftModifier else 1)
            return
        if event.key() == Qt.Key_Escape:
            if self.host.link:
                self.cancel_input()
                self.host.link.reject()
                return
            if self.host.precision.owner == "numeric":
                self.host.precision.discard()
                return
            if self.sequence:
                self.cancel_input()
                return
            if self.host.scope == "Objects" and self.host.tool != "Select":
                self.host.set_tool("Select")
                return
        if self.sequence:
            return
        from qt_blocks import key_event
        if not key_event(self,event):
            super().keyPressEvent(event)

    def target(self):
        h = self.host
        ui = h.construction
        cell = None if h.scope=="Objects" or not ui else (
            tuple(ui.keys), tuple(ui.selected()), ui.pending, id(ui.design),ui.tabs.currentIndex(),
            ui.stroke.currentIndex(), ui.amount.value(), tuple(ui.path), ui.turn.currentIndex(), ui.height.value(),
            ui.street.active, ui.street.pose, tuple(ui.street.routes.pins) if ui.street.routes.active else None,
            None if ui.street.routes.active else (id(ui.gesture.before[1] if ui.gesture else ui.ghost), ui.street.accept.isEnabled()))
        if h.tool=="Paint":
            cell = (h.paint_scale,h.brush,h.medium,h.fine,h.turn,h.rise,h.over_height,h.over,h.over_turn)
        return (h.current, id(h.p), h.region_id, h.scope, h.tool, h.selection, cell,
                h.snap, h.axis_mode, h.asset, h.actor_ref, h.place_y, self.size(), h.perspective.placement.active,
                tuple(h.visible.values()), tuple(h.locked.values()))

    def cell_hit(self, pos):
        h = self.host
        if not h.visible["Terrain"] or h.locked["Terrain"]:
            return None
        if self.view_key == "plan":
            from terrain import location
            spot = location(h.regions,*self.world(pos.x(),pos.y()))
            if spot and spot[0]==h.region_id:
                return ("%d/%d" % spot,None)
        elif self.view_key == "3d":
            hit = self.geometry_at(pos.x(),pos.y())
            if isinstance(hit,tuple):
                return hit
        return None

    def leaveEvent(self,event):
        ui=self.host.construction
        if self.view_key=="plan" and ui and ui.street.routes.active:
            ui.street.routes.hover=None
            self.update()
        if self.view_key=="plan" and ui and ui.hover_square is not None:
            ui.pointer(self,None)
        super().leaveEvent(event)

    def mouseDoubleClickEvent(self,event):
        h = self.host
        self.cancel_input()
        # The first release already owns a placement. Only unmodified Select
        # or cell inspection may promote a second press to Contents.
        if (h.link or h.running or not self.content(event.position()) or event.buttons() != Qt.LeftButton
                or event.modifiers() != Qt.NoModifier
                or h.tool!="Select" or h.p.get("environment")!="City"
                or h.scope=="Contents" or self.last_edit):
            return
        hit = self.cell_hit(event.position())
        if hit:
            self.begin(event, "enter", hit)

    def parts_drag(self,start,end,box):
        ui=self.host.construction
        import world_assets
        x,z=self.world(start.x(),start.y())
        a,b=self.world(end.x(),end.y())
        if box:
            from perspective import block_centre
            cx,cz=block_centre(self.host.region(),int(ui.key.split("/")[1]))
            chosen=set()
            for path,v in ui.records.items():
                dx,_,dz,_=v["pose"]
                u,w=world_assets.rotate(dx,dz,ui.turn.currentIndex()*16384)
                if min(x,a)<=cx+u<=max(x,a) and min(z,b)<=cz+w<=max(z,b):
                    chosen.add(path)
            ui.mark(chosen)
        else:
            dx,dz=self.host.snapped(a-x,b-z)
            self.host.invoke(lambda:ui.shift(round(dx),0,round(dz),axes="World"))


def raster(width, height, scale, draw):
    """Draw directly into the Qt image. Cairo ARGB32 and QImage share native byte order."""
    image = QImage(width * scale, height * scale, QImage.Format_ARGB32_Premultiplied)
    image.setDevicePixelRatio(scale)
    image.fill(Qt.transparent)
    surface = cairo.ImageSurface.create_for_data(
        image.bits(), cairo.FORMAT_ARGB32, image.width(), image.height(), image.bytesPerLine()
    )
    surface.set_device_scale(scale, scale)
    draw(cairo.Context(surface))
    surface.flush()
    surface.finish()
    return image


class Orthographic(Input, QWidget):
    def bind(self, key):
        super().bind(key)
        self.indicator = Indicator(self)
        self.background = None
        self.guide_only = False

    def update(self, *args):
        # A normal map invalidation always wins over a coalesced guide repaint.
        self.background = None
        super().update(*args)

    def update_indicator(self):
        if self.isVisible():
            self.guide_only = True
            self.indicator.update()

    def hideEvent(self, event):
        self.background = None
        super().hideEvent(event)

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self.background = None
        self.indicator.setGeometry(self.rect())

    def get_scale_factor(self):
        return max(1, math.ceil(self.devicePixelRatioF()))

    def paintEvent(self, event):
        if not self.width() or not self.height():
            return
        # Qt asks the parent to repaint beneath a transparent child. Only the
        # indicator moves on a camera-only tick with Follow off. Present the
        # identical premultiplied raster once more, at the original device scale.
        scale = self.get_scale_factor()
        image = self.background if self.guide_only and not self.pending_fit else None
        self.guide_only = False
        try:
            if (image is None or image.devicePixelRatio() != scale or
                    image.width() != self.width()*scale or image.height() != self.height()*scale):
                self.background = None
                image = raster(self.width(), self.height(), scale, lambda cr: self.draw(self, cr))
                self.background = image
        except Exception as exc:
            detail = f"{self.view_key} view failed · {exc}"
            self.host.notice(detail)
            with QPainter(self) as painter:
                painter.fillRect(self.rect(), QColor("#18232d"))
                painter.setPen(QColor("#ffd78c"))
                painter.drawText(self.rect(), Qt.TextWordWrap, detail)
            self.drawing_error = detail
            return
        self.drawing_error = None
        with QPainter(self) as painter:
            painter.drawImage(0, 0, image)


from qt_city_drag import PlanDrop


class Plan(PlanDrop, PlanView, Orthographic):
    def __init__(self, host):
        super().__init__()
        self.init_plan(host)
        self.bind("plan")
        self.setAcceptDrops(True)


class Elevation(ElevationView, Orthographic):
    def __init__(self, host, key):
        super().__init__()
        self.init_elevation(host, "x" if key == "front" else "z")
        self.bind(key)


class Markers(QWidget):
    """Keep marker text out of the GL material and object-ID passes."""

    def __init__(self, view):
        super().__init__(view)
        self.view = view
        self.setAttribute(Qt.WA_TransparentForMouseEvents)

    def paintEvent(self, event):
        view = self.view
        host = view.host
        with QPainter(self) as painter:
            badge = view.live.status
            width = min(self.width(),painter.fontMetrics().horizontalAdvance(badge)+14)
            painter.fillRect(0,0,width,21,QColor(14,27,38,220))
            painter.setPen(QColor("#84ecd2" if view.live.frame else "#e2eaf1"))
            painter.drawText(6,15,painter.fontMetrics().elidedText(badge,Qt.ElideRight,width-9))
            if view.failure:
                painter.setPen(QColor("#ffd78c"))
                painter.drawText(self.rect(), Qt.AlignCenter | Qt.TextWordWrap, view.failure)
                return
            painter.setRenderHint(QPainter.Antialiasing)
            if view.inspection.active:
                if view.inspection.aiming:
                    cross(painter, view.inspection.point)
                return
            if hasattr(view, "view_bounds"):
                x, y, w, h = view.view_bounds
                painter.setClipRect(x, view.height()-y-h, w, h)
                if host.ground_grid.isChecked() and hasattr(view, "matrix"):
                    plane = 0 if host.tool == "Paint" else getattr(host, "place_y", 0)
                    painter.save()
                    painter.translate(x, view.height()-y-h)
                    for major, lines in projected_grid(view.matrix, w, h, plane, host.snap):
                        if len(lines):
                            painter.setPen(QPen(QColor(163, 219, 239, 88 if major else 45), 1))
                            painter.drawLines([QLineF(*line) for line in lines])
                    painter.restore()
                nav = host.camera.nav
                if nav.mode == "Orbit" or nav.source == "Surface":
                    cp = view.matrix @ [*nav.pivot, 1.]
                    if cp[3] > 0 and abs(cp[2]) <= cp[3]:
                        cross(painter, QPointF(x+(cp[0]/cp[3]+1)*w/2,
                              view.height()-y-h+(1-cp[1]/cp[3])*h/2))
                seq = view.sequence
                if seq and seq.moved and seq.mode == "marquee":
                    painter.setPen(QPen(QColor("#68b9ff"), 1.5))
                    painter.drawRect(QRectF(seq.start, seq.last).normalized())
            occupied = []
            for x, y, key, depth in sorted(
                getattr(view, "pick", ()), key=lambda pt: pt[2] not in host.selection
            ):
                if key not in host.scene or not self.rect().contains(round(x), round(y)):
                    continue
                obj = host.scene[key]
                selected = key in host.selection
                colour = QColor(PALETTE[obj.get("kind", "prop")])
                painter.setPen(QPen(colour, 1.6))
                radius = units.size(7 if selected else 3)
                painter.drawEllipse(QPointF(x, y), radius, radius)
                if not selected and not (
                    host.labels_on
                    and any(key in host.p.get(t, {}) for t in ("objects", "props", "lamps", "orbitals"))
                ):
                    continue
                metrics = painter.fontMetrics()
                name = metrics.elidedText(obj["name"], Qt.ElideRight, max(1, self.width() - 12))
                width = metrics.horizontalAdvance(name) + 10
                rect = QRectF(
                    max(0, min(x + 10, self.width() - width)),
                    max(0, min(y - 12, self.height() - metrics.height() - 4)),
                    width,
                    metrics.height() + 4,
                )
                if not selected and any(rect.intersects(r) for r in occupied):
                    continue
                occupied.append(rect)
                painter.fillRect(rect, QColor(19, 33, 44, 228))
                painter.drawText(rect, Qt.AlignCenter, name)
            if view.placement.active and view.placement.cursor is not None:
                cross(painter, view.placement.cursor)
            draw_handles(view, painter)
            host.rapid.draw(view, painter)
            if host.world_preview:
                host.world_preview.overlay(view,painter)
            if host.link:
                host.link.draw(view,painter)
            if host.construction:
                host.construction.overlay_guides(view, painter)


class GLSurface(QOpenGLWidget):
    def __init__(self):
        super().__init__()
        fmt = QSurfaceFormat()
        fmt.setRenderableType(QSurfaceFormat.OpenGL)
        fmt.setVersion(3, 2)
        fmt.setProfile(QSurfaceFormat.CoreProfile)
        fmt.setDepthBufferSize(24)
        self.setFormat(fmt)

    def lookup(self, name):
        return self.context().getProcAddress(name)

    def make_current(self):
        self.makeCurrent()

    def get_error(self):
        return None if self.context() and self.context().isValid() else "OpenGL 3.2 required"

    def get_scale_factor(self):
        return self.devicePixelRatioF()

    def attach_buffers(self):
        # Qt owns a nonzero framebuffer and replaces it when the pane resizes.
        self.context().functions().glBindFramebuffer(0x8D40, self.defaultFramebufferObject())

    def initializeGL(self):
        self.setup()
        self.context().aboutToBeDestroyed.connect(self.cleanup)

class ModelPreview(ModelView, GLSurface):
    def __init__(self, host, report):
        super().__init__()
        self.setMinimumSize(140, 150)
        self.setFocusPolicy(Qt.ClickFocus)
        self.setAccessibleName("3D model preview")
        self.init_model(host, report)

    def get_allocated_width(self):
        return self.width()

    def get_allocated_height(self):
        return self.height()

    def queue_render(self):
        self.update()

    def paintGL(self):
        self.render()

    def mousePressEvent(self, event):
        point = pointer(event)
        if point.button in (1, 3):
            self.drag = point.button, point.x, point.y

    def mouseMoveEvent(self, event):
        self.move_pointer(event.position().x(), event.position().y())

    def mouseReleaseEvent(self, event):
        self.drag = None

    def mouseDoubleClickEvent(self, event):
        self.reset_view()

    def wheelEvent(self, event):
        self.magnify(event.angleDelta().y() / 120 or event.pixelDelta().y() / 60)
        event.accept()

    def keyPressEvent(self, event):
        arrows = {Qt.Key_Left: "left", Qt.Key_Right: "right", Qt.Key_Up: "up", Qt.Key_Down: "down"}
        if not self.control(arrows.get(event.key(), event.text().lower())):
            super().keyPressEvent(event)


class Perspective(PerspectiveView, Input, GLSurface):
    def __init__(self, host):
        super().__init__()
        self.init_camera(host)
        self.bind("3d")
        from qt_surface import Inspector
        self.aboutToCompose.connect(self.live.composing)
        self.frameSwapped.connect(self.live.swapped)
        self.inspection = Inspector(self)
        from qt_surface_placement import SurfacePlacement
        self.placement = SurfacePlacement(self)
        self.markers = Markers(self)
        self.timer = QTimer(self)
        self.timer.timeout.connect(self.tick)
        self.timer.setInterval(24)
        self.clock_idle = True

    def cleanup(self, *_):
        self.inspection.stop()
        self.placement.stop()
        super().cleanup()

    def sync_clock(self):
        # Hidden and static panes need no polling. Keep the original cadence
        # for held movement and visible textures. Animation uses absolute time.
        needed = (self.isVisible() and not self.window().isMinimized() and
                  (self.keys or (not self.failure and self.next_material_change is not None)))
        if needed and self.clock_idle:
            self.clock_idle = False
            self.timer.start()
        elif not needed and self.timer.isActive():
            self.timer.stop()
            self.clock_idle = True

    def hideEvent(self, event):
        super().hideEvent(event)
        self.sync_clock()

    def showEvent(self, event):
        super().showEvent(event)
        self.sync_clock()
        # The bottom splitter is laid out after the top row becomes visible.
        # Wait for the queued layout and require a stable content size.
        if self.host.current >= 0 and "pending_frame" in self.camera.doc:
            self.defer_frame()

    def defer_frame(self):
        size = self.size()
        def settled():
            if self.isVisible() and self.size() != size:
                self.defer_frame()
            else:
                self.camera.resolve_hidden_frame()
        QTimer.singleShot(0, self, lambda: QTimer.singleShot(0, self, settled))

    def resizeGL(self, width, height):
        self.markers.setGeometry(self.rect())
        if hasattr(self.host, "camera") and self.host.current >= 0:
            self.host.camera.changed(False)

    def refresh_markers(self):
        if (not self.isVisible() or self.failure or not hasattr(self, "marker_limit")
                or getattr(self, "plane_frame", None) != self.host.rapid.frame(self)):
            return False
        if self.live.frame and not self.live.valid():
            return False
        self.project_objects(markers_only=True)
        self.markers.update()
        return True

    def paintGL(self):
        self.render(self, self.context())
        if self.failure and self.placement.active:
            self.placement.invalidate("3D rendering unavailable")
        if self.failure and self.inspection.active:
            self.inspection.invalidate("3D rendering unavailable")
        self.plane_frame = self.host.rapid.frame(self)
        self.markers.update()
        self.sync_clock()

    def focusOutEvent(self, event):
        self.unfocus()
        super().focusOutEvent(event)

    def tick(self):
        self.sync_clock()
        if self.clock_idle:
            return True
        now = perspective.time.monotonic()
        elapsed = now-self.last
        self.last = now
        if self.get_mapped():
            if (self.next_material_change is not None and self.clock_at(now) >= self.next_material_change
                    and not self.placement.reviewing and not self.placement.pressed
                    and not (self.placement.active and self.sequence and self.sequence.mode == "heading")):
                self.update()
            if self.keys and not self.host.running and self.camera.nav.fly(self.keys, elapsed):
                if self.sequence:
                    self.sequence.spent = True
                self.camera.changed()
        return True

    def unfocus(self, *_):
        self.keys.clear()
        self.drag = None
        self.last = perspective.time.monotonic()
        if hasattr(self.host, "camera"):
            if self.camera.nav.look:
                self.camera.selector.setText(self.camera.nav.mode)
            self.camera.nav.look = False
            self.camera.nav.scroll = 0.
        return False

    def keyPressEvent(self, event):
        n = self.camera.nav
        key = event.key()
        if key == Qt.Key_Escape and (n.look or self.keys or self.sequence):
            self.cancel_input()
            self.camera.changed(False)
            return
        if self.sequence and self.sequence.mode == "handle":
            return
        if not event.modifiers() & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier):
            if key in (Qt.Key_Plus, Qt.Key_Equal, Qt.Key_Minus):
                if not event.isAutoRepeat():
                    self.camera.dolly(-1 if key == Qt.Key_Minus else 1)
                return
            if n.look and key in (Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down):
                if not event.isAutoRepeat():
                    n.drag("look", 15*((key == Qt.Key_Right)-(key == Qt.Key_Left)),
                           15*((key == Qt.Key_Down)-(key == Qt.Key_Up)))
                    self.camera.changed()
                return
            if self.movement_key(event, True):
                return
        super().keyPressEvent(event)

    def keyReleaseEvent(self, event):
        if not self.movement_key(event, False):
            super().keyReleaseEvent(event)

    def movement_key(self, event, down):
        names = {Qt.Key_Shift: "shift_l", Qt.Key_Up: "up", Qt.Key_Down: "down",
                 Qt.Key_Left: "left", Qt.Key_Right: "right"}
        key = names.get(event.key(), chr(event.key()).lower() if 65 <= event.key() <= 90 else "")
        if key not in ("w", "a", "s", "d", "q", "e", *names.values()):
            return False
        if event.isAutoRepeat():
            return True
        n = self.camera.nav
        if down:
            if self.host.running or not self.hasFocus():
                return True
            if n.profile == "Modern" and not n.latch and not (self.sequence and self.sequence.mask == Qt.RightButton):
                return True
            if not self.keys:
                self.last = perspective.time.monotonic()
            self.watch_device(event.device(), "keyboard")
            if self.sequence and key != "shift_l":
                self.sequence.spent = True
            self.keys.add(key)
        else:
            self.keys.discard(key)
        self.sync_clock()
        return True

    def read_region(self, left, top, right, bottom):
        """Read one independent alpha-tested ID/depth pass in framebuffer coordinates."""
        if self.inspection.active or (self.live.frame and not self.live.valid()):
            return None
        if self.placement.active:
            self.placement.invalidate("")
            self.host.rapid.cancel()
            self.update()
        if not self.gl or self.failure:
            return None
        self.make_current()
        if self.get_error():
            return None
        self.attach_buffers()
        g = self.gl
        scale = self.devicePixelRatioF()
        height = round(self.height()*scale)
        x, y = int(left*scale), int(top*scale)
        w = max(1, min(round(self.width()*scale), math.ceil(right*scale))-x)
        h = max(1, min(height, math.ceil(bottom*scale))-y)
        ids = []
        pixels = np.empty((h, w, 4), dtype=np.uint8)
        depth = np.empty((h, w), dtype=np.float32)
        enabled = [cap for cap in (0x8db9, 0xbd0, 0xbe2) if g.IsEnabled(cap)]
        for cap in enabled:
            g.Disable(cap)
        try:
            self.paint(ids)
            g.ReadPixels(x, height-y-h, w, h, 0x1908, 0x1401, pixels.ctypes.data)
            g.ReadPixels(x, height-y-h, w, h, 0x1902, 0x1406, depth.ctypes.data)
        finally:
            for cap in enabled:
                g.Enable(cap)
            self.update()
        codes = pixels[::-1].view(np.uint32).reshape(h, w) & 0xffffff
        if self.live.frame:
            from native_view import matches
            z = self.live.frame.depth[::-1][y:y+h,x:x+w]
            if z.shape != codes.shape or not self.live.valid():
                return None
            codes[~matches(z,depth[::-1],self.live.session.depth_coefficients)] = 0
            return ids, codes, z, x, y
        return ids, codes, depth[::-1], x, y

    def visible_keys(self, region):
        ids, codes, depth, left, top = region
        scale = self.devicePixelRatioF()
        for x, y, key, _ in self.pick:
            i, j = int(y*scale)-top, int(x*scale)-left
            if not (0 <= i < depth.shape[0] and 0 <= j < depth.shape[1]):
                continue
            obj = self.host.scene[key]
            if self.host.locked[self.host.layer(obj)]:
                continue
            cp = self.matrix @ [*(obj[a]/UNIT for a in "xyz"), 1.]
            z = (cp[2]/cp[3]+1)/2
            code = codes[i, j]
            if 0 <= z <= 1 and (z <= depth[i, j]+1e-6 or (0 < code <= len(ids) and ids[code-1] == key)):
                yield x, y, key

    def sample(self, x, y, release=None):
        pad = max(units.size(14), 1+math.ceil(abs(release.x()-x)+abs(release.y()-y)) if release else 0)
        region = self.read_region(max(0, x-pad), max(0, y-pad), x+pad+1, y+pad+1)
        if not region:
            return None, None, []
        ids, codes, depth, left, top = region
        scale = self.devicePixelRatioF()
        px, py = int(x*scale), int(y*scale)
        code = codes[py-top, px-left]
        key = ids[code-1] if 0 < code <= len(ids) else None
        if release is not None:
            i = int(release.y()*scale)-top
            j = int(release.x()*scale)-left
            if codes[i, j] != code:
                return False, None, []
        z = depth[py-top, px-left]
        point = None
        if z < 1:
            x0, y0, w, h = (round(a*scale) for a in self.view_bounds)
            ndc = (2*(px+.5-x0)/w-1, 2*(round(self.height()*scale)-py-.5-y0)/h-1, 2*z-1, 1)
            p = np.linalg.solve(self.matrix, ndc)
            if abs(p[3]) > 1e-9:
                point = p[:3]/p[3]
        hits = sorted((math.hypot(u-x, v-y), k) for u, v, k in self.visible_keys(region)
                      if math.hypot(u-x, v-y) <= pad)
        return key, point, hits

    def marquee(self, seq, end):
        rect = QRectF(seq.start, end).normalized()
        if rect.width() < 1 or rect.height() < 1:
            return
        region = self.read_region(rect.left(), rect.top(), rect.right(), rect.bottom())
        if region:
            ids, codes = region[:2]
            visible = {ids[i-1] for i in np.unique(codes) if 0 < i <= len(ids)}
            visible.update(k for _, _, k in self.visible_keys(region))
            keep = self.host.selection if seq.point.state & units.SHIFT else ()
            self.host.select_many([*keep, *(k for k in self.host.scene if k in visible)])
