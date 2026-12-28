"""Read-only Qt 3D inspection. No project, selection or command-history writes."""
from PySide6.QtCore import QEvent, QObject, QPoint, QPointF, Qt
from PySide6.QtWidgets import QFrame, QHBoxLayout, QLabel, QToolButton
import numpy as np

from surface_pick import Target, Unavailable, WAIT, STALE, require


class Inspector(QObject):
    def __init__(self, view):
        super().__init__(view)
        self.v = view
        self.active = False
        self.pending = self.presented = self.hit = self.target = None
        self.serial = 0
        self.reason = ""
        self.panel = None
        self.aiming = False
        view.aboutToCompose.connect(self.composing)
        view.frameSwapped.connect(self.swapped)

    def make_panel(self):
        self.panel = QFrame(self.v.host)
        self.panel.setAutoFillBackground(True)
        self.panel.setFrameShape(QFrame.StyledPanel)
        layout = QHBoxLayout(self.panel)
        layout.setContentsMargins(8, 4, 8, 4)
        self.text = QLabel()
        self.text.setTextFormat(Qt.PlainText)
        self.text.setAccessibleName("Visible 3D surface in native units")
        layout.addWidget(self.text)
        close = QToolButton()
        close.setText("Exit")
        close.setAccessibleName("Exit surface inspection")
        close.setToolTip("Return to editing (Esc)")
        close.setFocusPolicy(Qt.NoFocus)
        close.clicked.connect(self.stop)
        layout.addWidget(close)

    def show(self, reason="", hit=None):
        self.hit, self.reason = hit, reason
        if not self.active:
            return
        lines = hit.lines() if hit else ("Inspect surface", reason)
        if hit and hit.batch.owner in self.v.host.p["props"] and hit.batch.material is not None:
            from paint import pick
            try:
                owner,face=pick(self.v.host.p,hit)
                binding=self.v.host.p["props"][owner].get("paint",{}).get(str(face))
                source=""
                if binding:
                    from pathlib import Path
                    folder=getattr(self.v.host.p,"folder",None)
                    source=next((Path(s["path"]).name for s in folder.doc["sources"] if s["meta"]["id"]==binding[0]),binding[0]) if folder else binding[0]
                lines=(*lines,f"Face {face} · {source} · T to assign")
            except (ValueError,IndexError):
                pass
        self.display(lines, hit)

    def display(self, lines, hit=None):
        v, h = self.v, self.v.host
        msg = "\n".join(lines)
        short = hit and max(map(self.text.fontMetrics().horizontalAdvance, lines)) > h.width()-110
        if short:
            x,y,z = hit.xyz
            lock = " · locked" if hit.batch.locked else ""
            self.text.setText(f"{hit.batch.owner}{lock} · mat {hit.batch.material} · tri {hit.triangle}\n"
                              f"X {x:.1f}   Y {y:.1f}\nZ {z:.1f} · frame {hit.serial}\n"
                              f"Depth {hit.depth:.8f}"+("\n"+lines[-1] if len(lines)>3 else ""))
        else:
            self.text.setText(msg)
        self.text.setAccessibleDescription(msg)
        self.panel.setToolTip(msg+"\nMove or click · arrows aim · Enter reads · Esc exits")
        self.text.setWordWrap(False)
        self.text.setMaximumWidth(max(120, h.width()-105))
        if self.text.sizeHint().width() >= self.text.maximumWidth():
            self.text.setWordWrap(True)
        self.panel.adjustSize()
        p = v.mapTo(h, self.point.toPoint())
        # Leave the sampled pixel clear. Prefer the bottom edge, keeping
        # the command strip and Play button uncovered whenever possible.
        bottom = h.height()-self.panel.height()
        top = h.central.mapTo(h, QPoint()).y()
        x = (h.width()-self.panel.width())//2
        y = bottom if p.y()+8 < bottom else min(top,p.y()-self.panel.height()-8)
        if y < 0:
            # A very small desktop can fit the panel on just one side.
            y = 0 if p.y() >= h.height()/2 else bottom
        self.panel.move(max(0,x), max(0,y))
        self.panel.show()
        self.panel.raise_()

    def toggle(self):
        if self.active:
            return self.stop()
        v, h = self.v, self.v.host
        action = h.commands["Inspect surface"]
        if (h.process or h.running or h.link or h.world_preview or h.precision.owner is not None
                or any(p.sequence for p in h.views.values()) or
                h.construction and h.construction.pending):
            action.setChecked(False)
            return h.notice("Finish or cancel the pending operation before inspection")
        h.rapid.cancel()
        v.placement.invalidate("")
        h.show_views(h.mode, "3d")
        v.unfocus()
        v.setFocus()
        if self.panel is None:
            self.make_panel()
        self.active = True
        action.setChecked(True)
        self.aiming = True
        self.point = QPointF(v.width()/2, v.height()/2)
        v.setCursor(Qt.CrossCursor)
        v.installEventFilter(self)
        self.invalidate(WAIT if v.isValid() and not v.failure else "OpenGL 3.2 view unavailable")
        v.update()

    def release(self):
        if self.target:
            if not self.v.get_error():
                self.v.make_current()
                self.target.close()
            self.target = None

    def stop(self):
        if not self.active:
            return
        self.active = False
        v = self.v
        v.removeEventFilter(self)
        self.invalidate("")
        self.release()
        self.panel.hide()
        v.unsetCursor()
        v.host.commands["Inspect surface"].setChecked(False)
        v.update()

    def invalidate(self, reason=STALE):
        self.presented = self.pending = self.composite = self.hit = None
        if self.active:
            self.show(reason)

    def state(self):
        v, h = self.v, self.v.host
        return (h.current, id(h.documents[h.current]), id(h.p), id(h.scene), h.region_id,
                h.script.document().revision(), h.rapid.frame(v), tuple(h.visible.items()),
                tuple(h.locked.items()), h.include_donors, h.mode, tuple(h.pane_order),
                v.mapTo(h, QPoint()), v.defaultFramebufferObject(), id(v.gl), h.scope,
                h.tool, h.running, bool(h.process), h.switching, id(v.live.frame))

    def begin(self, destination):
        v, h = self.v, self.v.host
        self.pending = self.presented = self.composite = self.hit = None
        try:
            aa = h.graphics["Graphics.AntiAliasing"]
            require(aa in ("off", "smaa"), "MSAA · no single sample depth")
            require(v.preview.library and v.preview.target, "Native preview unavailable")
            require(destination >= 0 or (aa == "off" and h.graphics["Bloom.Enabled"] == "false"
                    and (h.p["version"] < 2 or h.graphics["Graphics.Lensflare"] == "false")),
                    "Configured scene target unavailable")
            require(not (h.construction and h.construction.ghosts and h.scope == "Cells"
                        and h.construction.ghost), "Construction preview · finish or cancel first")
            if self.target is None:
                self.target = Target(v)
            self.serial = self.serial % 500000 + 1
            self.before = self.state()
            self.target.begin(self.serial)
        except Exception as exc:
            self.show(str(exc) if isinstance(exc, Unavailable) else "Inspection shader unavailable")

    def finish(self, rect):
        if self.v.surface_pass:
            try:
                self.pending = self.target.finish(self.before, rect)
            except Unavailable as exc:
                self.show(str(exc))

    def current(self, frame):
        v = self.v
        return (self.active and frame is self.presented and v.isVisible()
                and (v.live.frame is None or v.live.valid())
                and not v.failure and not v.get_error() and frame.state == self.state()
                and frame.tick == v.material_clock
                and frame.viewport == tuple(round(n*v.devicePixelRatioF()) for n in v.view_bounds)
                and np.array_equal(frame.matrix, v.matrix.astype("f4")))

    def composing(self):
        if self.active and self.pending is not None:
            self.composite, self.pending = self.pending, None

    def swapped(self):
        # Qt can also swap after a label-only paint. Promote a scene once.
        if not self.active or self.composite is None:
            return
        self.presented, self.composite = self.composite, None
        if self.aiming:
            self.sample()

    def sample(self):
        self.aiming = True
        frame = self.presented
        v = self.v
        if frame is None:
            if self.pending or self.composite:
                self.show(WAIT)
            return
        try:
            require(self.current(frame), STALE)
            pixel = frame.pixel(*self.point.toTuple())
            v.make_current()
            hit = self.target.read(frame, pixel)
            require(self.current(frame) and hit.serial == frame.serial and hit.pixel == pixel, STALE)
            self.show(hit=hit)
        except (ValueError, RuntimeError, np.linalg.LinAlgError) as exc:
            self.show(str(exc) if isinstance(exc, Unavailable) else "Depth readback unavailable")

    def assign(self):
        from paint import pick
        from qt_stills import assign
        self.sample()
        require(self.hit and self.current(self.presented),self.reason or STALE)
        owner,face=pick(self.v.host.p,self.hit)
        self.stop()
        assign(self.v.host,owner,face)

    def aim(self, point):
        self.point = point
        self.sample()
        self.v.markers.update()

    def eventFilter(self, view, event):
        kind = event.type()
        if kind in (QEvent.Hide, QEvent.WindowDeactivate) or (
                kind == QEvent.FocusOut and event.reason() != Qt.PopupFocusReason):
            self.stop()
        elif kind in (QEvent.Resize, QEvent.Move, QEvent.DevicePixelRatioChange):
            self.invalidate()
            view.update()
        elif kind == QEvent.Leave and self.presented:
            self.aiming = False
            self.show("Point in 3D or use the arrow keys")
        elif kind in (QEvent.MouseMove, QEvent.MouseButtonPress, QEvent.MouseButtonDblClick,
                      QEvent.MouseButtonRelease):
            self.aim(event.position())
            return True
        elif kind in (QEvent.ShortcutOverride, QEvent.KeyPress):
            key = event.key()
            arrows = {Qt.Key_Left:(-1,0), Qt.Key_Right:(1,0), Qt.Key_Up:(0,-1), Qt.Key_Down:(0,1)}
            if key in (*arrows, Qt.Key_Return, Qt.Key_Enter, Qt.Key_Escape, Qt.Key_T):
                event.accept()
                if kind == QEvent.KeyPress:
                    if key == Qt.Key_Escape:
                        self.stop()
                    elif key == Qt.Key_T and not event.isAutoRepeat():
                        self.v.host.invoke(self.assign)
                    elif key in arrows:
                        step = 10 if event.modifiers() & Qt.ShiftModifier else 1
                        p = self.point + QPointF(*arrows[key])*step
                        self.aim(QPointF(min(view.width()-1,max(0,p.x())),
                                         min(view.height()-1,max(0,p.y()))))
                    else:
                        self.sample()
                return True
        return False
