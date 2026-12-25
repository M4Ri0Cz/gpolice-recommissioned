"""Move retained viewport frames by dragging their headers within the workspace."""

from PySide6.QtCore import QObject, QEvent, Qt, QRect
from PySide6.QtGui import QColor, QPainter, QPen
from PySide6.QtWidgets import QApplication, QWidget

from authoring import VIEWS


def grid_order(order, mode):
    """Pair always presents the original partners together, in current reading order."""
    if mode != "Pair":
        return order
    return tuple(sorted(order, key=lambda k: k in ("side", "front")))


class DropHint(QWidget):
    """A single mouse-transparent overlay. Never insert a child into a splitter."""
    def __init__(self, host):
        super().__init__(host.central)
        self.host = host
        self.setAttribute(Qt.WA_TransparentForMouseEvents)
        self.setAttribute(Qt.WA_NoSystemBackground)
        self.hide()

    def preview(self, source, target):
        frame = self.host.frames[target]
        self.setGeometry(QRect(frame.mapTo(self.parentWidget(), frame.rect().topLeft()), frame.size()))
        names = [VIEWS[k].split(" · ")[0] for k in (source, target)]
        self.caption = "Swap " + " ↔ ".join(names)
        self.raise_()
        self.show()
        self.update()

    def paintEvent(self, event):
        t = self.host.theme
        accent = QColor(t.pane_active)
        wash = QColor(accent)
        wash.setAlpha(42)
        with QPainter(self) as p:
            p.setRenderHint(QPainter.Antialiasing)
            p.setPen(QPen(accent, 3))
            p.setBrush(wash)
            p.drawRoundedRect(self.rect().adjusted(2, 2, -2, -2), 5, 5)
            fm = self.fontMetrics()
            h = fm.height()
            label = self.caption if fm.horizontalAdvance(self.caption) + 2*h <= self.width() else "Swap"
            box = QRect(0, 0, fm.horizontalAdvance(label) + h, 2*h)
            box.moveCenter(self.rect().center())
            if self.rect().adjusted(5, 5, -5, -5).contains(box):
                p.setPen(QPen(accent, 1))
                p.setBrush(QColor(t.selection))
                p.drawRoundedRect(box, 6, 6)
                p.setPen(QColor(t.selection_text))
                p.drawText(box, Qt.AlignCenter, label)


class PaneDrag(QObject):
    """Use Qt's ordinary press grab. Only watch application events during that press."""
    help = "Drag onto another viewport to swap positions. Esc cancels."

    def __init__(self, host):
        super().__init__(host)
        self.host = host
        self.handles = {}
        self.hint = DropHint(host)
        self.handle = None

    def watch(self, widget, key):
        self.handles[widget] = key
        widget.installEventFilter(self)
        widget.setAccessibleDescription(self.help)

    def refresh(self):
        enabled = self.host.mode != "Single" and not self.host.running
        for widget in self.handles:
            widget.setCursor(Qt.OpenHandCursor if enabled else Qt.ArrowCursor)

    def cancel(self):
        if self.handle is not None:
            QApplication.instance().removeEventFilter(self)
            self.hint.hide()
            self.handle = None
            self.refresh()

    def destination(self, pos):
        for key, frame in self.host.frames.items():
            if key != self.source and frame.isVisible() and frame.rect().contains(frame.mapFromGlobal(pos)):
                return key
        return None

    def eventFilter(self, obj, event):
        kind = event.type()
        if self.handle is None:
            if (kind not in (QEvent.MouseButtonPress, QEvent.MouseButtonDblClick)
                    or event.buttons() != Qt.LeftButton or self.host.mode == "Single"
                    or self.host.running or obj not in self.handles):
                return False
            self.handle = obj
            self.source = self.handles[obj]
            self.start = event.globalPosition().toPoint()
            self.dragging = False
            self.target = None
            QApplication.instance().installEventFilter(self)
            return True

        if kind in (QEvent.ShortcutOverride, QEvent.KeyPress) and event.key() == Qt.Key_Escape:
            event.accept()
            if kind == QEvent.KeyPress:
                self.cancel()
            return True
        if ((obj is self.handle and kind in (QEvent.UngrabMouse, QEvent.Hide))
                or kind in (QEvent.MouseButtonPress, QEvent.MouseButtonDblClick)):
            self.cancel()
            return False
        if kind not in (QEvent.MouseMove, QEvent.MouseButtonRelease):
            return False
        if kind == QEvent.MouseMove and not event.buttons() & Qt.LeftButton:
            self.cancel()
            return False
        pos = event.globalPosition().toPoint()
        if not self.dragging and (pos - self.start).manhattanLength() >= QApplication.startDragDistance():
            self.dragging = True
            self.handle.setCursor(Qt.ClosedHandCursor)
        target = self.destination(pos) if self.dragging else None
        if kind == QEvent.MouseButtonRelease:
            source, handle = self.source, self.handle
            self.cancel()
            if target:
                self.host.swap_panes(source, target)
            elif not self.dragging and handle.rect().contains(handle.mapFromGlobal(pos)):
                self.host.view_titles[source].click()
        elif target != self.target:
            self.target = target
            if target:
                self.hint.preview(self.source, target)
            else:
                self.hint.hide()
        return True
