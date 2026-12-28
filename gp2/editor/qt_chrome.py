"""DPI-independent command faces for the Qt workspace."""
from string import Template

from qt_theme import DEFAULT_THEME, LIGHT, RECOMMISSIONED, UNREALED
from PySide6.QtCore import QObject, QEvent, Qt, QRect, QRectF, QPointF, QSize
from PySide6.QtGui import QColor, QIcon, QPainter, QPen, QPolygonF, QFont, QFontMetrics
from PySide6.QtGui import QTextLayout
from PySide6.QtWidgets import (
    QAbstractButton, QApplication, QDockWidget, QHBoxLayout, QLabel, QPushButton,
    QStyle, QStyleOptionButton, QTabBar, QToolButton, QWidget,
)


class FloatingTitle(QWidget):
    """Own the whole gesture so a window move never enters Qt's dock drag loop."""
    def __init__(self, dock, glyphs):
        super().__init__(dock)
        self.hide()
        self.dock = dock
        self.offset = None
        self.setObjectName("floatingTitle")
        self.setAttribute(Qt.WA_StyledBackground)
        self.setToolTip("Drag to move this window. Use Dock to attach it.")
        layout = QHBoxLayout(self)
        layout.setContentsMargins(8, 3, 4, 3)
        layout.setSpacing(4)
        label = QLabel(dock.windowTitle())
        label.setAttribute(Qt.WA_TransparentForMouseEvents)
        dock.windowTitleChanged.connect(label.setText)
        layout.addWidget(label, 1)
        self.attach = QToolButton()
        self.attach.setText("Dock")
        self.attach.setAccessibleName("Dock " + dock.windowTitle())
        self.attach.setToolTip("Return to the editor")
        self.attach.clicked.connect(lambda: dock.setFloating(False))
        layout.addWidget(self.attach)
        close = QToolButton()
        close.setText("×")
        close.setAccessibleName("Close " + dock.windowTitle())
        close.setToolTip("Close")
        close.clicked.connect(dock.close)
        glyphs.watch(close, "close")
        layout.addWidget(close)

    def mousePressEvent(self, event):
        event.accept()
        self.offset = None
        if event.buttons() != Qt.LeftButton:
            return
        # Wayland requires a compositor move initiated by the real press serial.
        # X11 also supports direct positioning, including without a window manager.
        handle = self.dock.windowHandle()
        if QApplication.platformName() != "xcb" and handle and handle.startSystemMove():
            return
        self.offset = event.globalPosition().toPoint() - self.dock.pos()

    def mouseMoveEvent(self, event):
        event.accept()
        if self.offset is not None and event.buttons() == Qt.LeftButton:
            self.dock.move(event.globalPosition().toPoint() - self.offset)

    def mouseReleaseEvent(self, event):
        event.accept()
        self.offset = None

    def mouseDoubleClickEvent(self, event):
        # A quick second grab must never toggle floating state.
        self.mousePressEvent(event)

    def event(self, event):
        if event.type() in (QEvent.Hide, QEvent.UngrabMouse, QEvent.WindowDeactivate):
            self.offset = None
        return super().event(event)


class PanelDock(QDockWidget):
    """Keep native layout controls while attached and move-only titles while floating."""
    def __init__(self, name, host):
        super().__init__(name, host)
        for kind in ("close", "float"):
            button = self.findChild(QAbstractButton, "qt_dockwidget_" + kind + "button")
            host.title_glyphs.watch(button, kind)
        self.attached_areas = self.allowedAreas()
        self.attached_features = self.features()
        self.move_bar = FloatingTitle(self, host.title_glyphs)
        self.topLevelChanged.connect(self.sync_title)

    def pop_out(self):
        """Give a newly detached panel a useful size independent of its dock slot."""
        self.setFloating(True)
        self.sync_title()
        bounds = self.parentWidget().screen().availableGeometry().adjusted(12, 20, -12, -20)
        name = self.objectName().removeprefix("panel-")
        wide = name in ("Problems", "Debugger", "Mission script")
        preferred = QSize(820, 440) if wide else QSize(440, 660)
        self.resize(preferred.expandedTo(self.minimumSizeHint()).boundedTo(bounds.size()))
        left = name in ("Scene", "Layers")
        x = bounds.left() if left else bounds.right() + 1 - self.width()
        y = bounds.bottom() + 1 - self.height() if wide else bounds.top()
        self.move(max(x, bounds.left()), max(y, bounds.top()))

    def closeEvent(self, event):
        super().closeEvent(event)
        # Closing ends an explicit docking choice. Temporarily hiding panels
        # with F6 or switching tabs must leave the active arrangement alone.
        if event.isAccepted() and not self.isFloating() and self.objectName().startswith("panel-"):
            self.hide()
            self.pop_out()

    def sync_title(self):
        floating = self.isFloating()
        self.setAllowedAreas(Qt.NoDockWidgetArea if floating else self.attached_areas)
        self.setFeatures(self.attached_features & ~QDockWidget.DockWidgetMovable
                         if floating else self.attached_features)
        title = self.move_bar if floating else None
        if self.titleBarWidget() is not title:
            self.setTitleBarWidget(title)
            self.move_bar.setVisible(floating)


class PaneTitle(QPushButton):
    """Tint just the existing axis letters, keeping the native text and size hint."""
    axes = None

    def paintEvent(self, event):
        text = self.text()
        if not self.axes or "/" not in text or not self.isEnabled():
            return super().paintEvent(event)
        option = QStyleOptionButton()
        self.initStyleOption(option)
        option.text = ""
        with QPainter(self) as painter:
            self.style().drawControl(QStyle.CE_PushButton, option, painter, self)
            painter.setPen(self.palette().buttonText().color())
            layout = QTextLayout(text, self.font())
            colours = []
            for i, letter in enumerate(text):
                if letter in "XYZ":
                    span = QTextLayout.FormatRange()
                    span.start, span.length = i, 1
                    span.format.setForeground(QColor(self.axes["XYZ".index(letter)]))
                    colours.append(span)
            layout.setFormats(colours)
            layout.beginLayout()
            line = layout.createLine()
            line.setLineWidth(self.width())
            layout.endLayout()
            layout.draw(painter, QPointF((self.width()-line.naturalTextWidth())/2,
                                         (self.height()-line.height())/2))


class CommandFace(QToolButton):
    """Keep the original QAction and menu, including keyboard accessibility.

    Text, icon, fold and pointer targets are all laid out in Qt logical units.
    Qt supplies the native resolution of the destination paint device.
    """
    def __init__(self, role, parent=None):
        super().__init__(parent)
        self.role = role
        self.theme = DEFAULT_THEME
        self.options = None
        self.setFocusPolicy(Qt.StrongFocus)
        if role == "selector":
            self.setToolButtonStyle(Qt.ToolButtonTextOnly)

    def unit(self, value):
        return round(value * max(.9, self.fontMetrics().height() / 18))

    def face_font(self):
        font = self.font()
        if self.role == "play":
            font.setWeight(QFont.DemiBold)
        return font

    def dimensions(self, style):
        fm = QFontMetrics(self.face_font(), self)
        icon = style != Qt.ToolButtonTextOnly
        text = style != Qt.ToolButtonIconOnly
        label = fm.horizontalAdvance(self.text()) if text else 0
        if self.role == "play":
            label = max(fm.horizontalAdvance(t) for t in ("Play", "Stop"))
        iw = self.iconSize().width() if icon else 0
        ih = self.iconSize().height() if icon else 0
        if self.role == "rail":
            if not text:
                return QSize(self.unit(40), self.unit(40))
            return QSize(max(iw + self.unit(28), label + self.unit(22)),
                         fm.height() + ih + self.unit(18))
        if self.role == "selector":
            return QSize(label + self.unit(32), fm.height() + self.unit(10))
        pad = self.unit(12 if self.role == "play" else 6)
        gap = self.unit(5) if text and icon else 0
        reserve = self.unit(10 if self.options else 14) if self.menu() else 0
        return QSize(iw + label + gap + pad*2 + reserve,
                     max(ih, fm.height()) + self.unit(16))

    def sizeHint(self):
        return self.dimensions(self.toolButtonStyle())

    def minimumSizeHint(self):
        return self.sizeHint()

    def set_options(self, menu):
        # Never attach a split subcontrol or long-press timer to a primary
        # action. The fold is paint only, including its exact corner pixels.
        self.options = menu
        self.setAccessibleDescription("Right-click for options, or press Menu or Shift+F10.")

    def menu(self):
        return self.options if self.options is not None else super().menu()

    def showMenu(self):
        if self.options is not None:
            self.options.exec(self.mapToGlobal(self.rect().bottomLeft()))
        else:
            super().showMenu()

    def contextMenuEvent(self, event):
        if self.options is not None:
            event.accept()
            self.options.exec(event.globalPos())
        else:
            super().contextMenuEvent(event)

    def keyPressEvent(self, event):
        if self.menu() and (event.key() == Qt.Key_Menu or
                            event.key() == Qt.Key_F10 and event.modifiers() & Qt.ShiftModifier):
            if not event.isAutoRepeat():
                self.showMenu()
            return
        super().keyPressEvent(event)

    def paintEvent(self, event):
        with QPainter(self) as p:
            p.setRenderHint(QPainter.Antialiasing)
            p.setFont(self.face_font())
            enabled = self.isEnabled()
            active = self.isChecked()
            hover = enabled and self.underMouse()
            play = self.role == "play"
            stopped = play and self.text() == "Stop"
            t = self.theme
            fg, accent = QColor(t.command), QColor(t.accent)
            bg = border = QColor(Qt.transparent)
            if self.role in ("rail", "selector"):
                bg, border = QColor(t.tile), QColor(t.tile_border)
            if play:
                action = t.stop if stopped else t.play
                fg, accent = QColor(action.text), QColor(action.icon)
                bg, border = QColor(action.background), QColor(action.border)
            if active:
                bg, fg = QColor(t.checked), QColor(t.active_text)
                accent = QColor(t.active_accent)
                border = QColor(t.checked_border) if t is UNREALED else accent
            if hover:
                if play or active:
                    bg = bg.darker(110) if t is LIGHT else bg.lighter(117)
                    border = accent
                else:
                    bg, border = QColor(t.tile_hover), QColor(t.hover_border)
            if self.isDown():
                bg = bg.darker(120) if bg.alpha() else QColor(t.field_border)
            if not enabled:
                fg, accent = QColor(t.inactive), QColor(t.inactive_icon)
                if self.role == "rail" or play:
                    bg, border = QColor(t.inactive_tile), QColor(t.inactive_border)
            radius = self.unit(5)
            p.setBrush(bg)
            p.setPen(QPen(border, 1))
            p.drawRoundedRect(QRectF(self.rect()).adjusted(.5,.5,-.5,-.5), radius, radius)
            if self.hasFocus() and self.testAttribute(Qt.WA_KeyboardFocusChange):
                p.setBrush(Qt.NoBrush)
                p.setPen(QPen(QColor(t.focus), 2))
                p.drawRoundedRect(QRectF(self.rect()).adjusted(1,1,-1,-1),radius,radius)
            self.draw_content(p, fg, accent, stopped)
            if self.options is not None:
                self.draw_fold(p, accent)
            elif self.menu():
                # Dropdowns have no primary command. The entire button opens
                # a menu, so distinguish them from the context-only folds.
                x, y = self.width() - self.unit(11), self.height()/2
                s = self.unit(3)
                p.setPen(QPen(fg, 1.5, Qt.SolidLine, Qt.RoundCap, Qt.RoundJoin))
                p.drawPolyline(QPolygonF([QPointF(x-s,y-1),QPointF(x,y+s-1),QPointF(x+s,y-1)]))

    def draw_content(self, p, fg, accent, stopped):
        fm = p.fontMetrics()
        box = self.rect()
        style = self.toolButtonStyle()
        text = self.text() if style != Qt.ToolButtonIconOnly else ""
        iw, ih = self.iconSize().toTuple()
        rail = self.role == "rail"
        if not rail and self.menu():
            box.adjust(0, 0, -self.unit(10 if self.options else 14), 0)
        if style == Qt.ToolButtonTextOnly:
            box.adjust(self.unit(6),0,-self.unit(6),0)
            text = fm.elidedText(text, Qt.ElideMiddle, box.width())
        else:
            if text and rail:
                top = (box.height()-ih-fm.height()-self.unit(4))//2 - self.unit(1)
                image = QRect((box.width()-iw)//2,top,iw,ih)
                box.setTop(top + ih + self.unit(4))
                box.setHeight(fm.height()+1)
            else:
                gap = self.unit(5) if text else 0
                x = (box.width()-iw-gap-fm.horizontalAdvance(text))//2
                image = QRect(x,(box.height()-ih)//2,iw,ih)
                box.setLeft(image.right()+1+gap)
            if self.role == "play":
                p.setBrush(accent)
                p.setPen(Qt.NoPen)
                x, y, s = image.left(), image.top(), image.width()
                if stopped:
                    p.drawRoundedRect(QRectF(x+s*.15,y+s*.15,s*.7,s*.7),1.5,1.5)
                else:
                    p.drawPolygon(QPolygonF([QPointF(x+s*.18,y+s*.08), QPointF(x+s*.91,y+s*.5),
                                            QPointF(x+s*.18,y+s*.92)]))
            else:
                mode = QIcon.Normal if self.isEnabled() else QIcon.Disabled
                p.save()
                if not self.isEnabled() and self.theme is RECOMMISSIONED:
                    p.setOpacity(.67)
                self.icon().paint(p, image, Qt.AlignCenter, mode, QIcon.On if self.isChecked() else QIcon.Off)
                p.restore()
        if text:
            p.setPen(fg)
            align = Qt.AlignLeft if style == Qt.ToolButtonTextBesideIcon else Qt.AlignHCenter
            p.drawText(box, Qt.AlignVCenter | align | Qt.TextSingleLine, text)

    def draw_fold(self, p, color):
        size = self.unit(9 if self.role == "rail" else 8)
        x, y = self.width()-self.unit(4), self.height()-self.unit(4)
        p.setPen(Qt.NoPen)
        # A folded tip and the thin shadow along its crease.
        p.setBrush(QColor(0,0,0,78))
        p.drawPolygon(QPolygonF([QPointF(x-size-1,y),QPointF(x,y-size-2),QPointF(x,y)]))
        p.setBrush(color)
        p.drawPolygon(QPolygonF([QPointF(x-size,y),QPointF(x,y-size),QPointF(x,y)]))


class CameraReadout(QLabel):
    """Recompute the visible portion whenever the pane divider moves."""
    detail = ""

    def describe(self, detail):
        self.detail = detail
        self.setText(self.fontMetrics().elidedText(detail, Qt.ElideRight, self.width()))

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self.describe(self.detail)

class PlayHints(QLabel):
    """Use one line when possible and reserve room for two short labels."""
    def __init__(self):
        super().__init__()
        self.setObjectName("playHints")
        self.setAlignment(Qt.AlignCenter)
        self.setTextFormat(Qt.PlainText)
        self.hide()

    def showEvent(self, event):
        super().showEvent(event)
        self.fit()

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self.fit()

    def fit(self):
        from play_hints import PLAY_HINTS

        self.setToolTip(PLAY_HINTS)
        self.setAccessibleName(PLAY_HINTS)
        metrics = self.fontMetrics()
        compact = "F8 Release\nShift+F5 Stop"
        self.setMinimumWidth(max(metrics.horizontalAdvance(line) for line in compact.splitlines()) + 2)
        width = self.contentsRect().width()
        for text in (PLAY_HINTS, "F8 Release  ·  Shift+F5 Stop",
                     "F8 Release mouse\nShift+F5 Stop Play", compact):
            if all(metrics.horizontalAdvance(line) <= width for line in text.splitlines()):
                break
        if self.text() != text:
            self.setText(text)


class ExpandButton(CommandFace):
    restore = False

    def __init__(self):
        super().__init__("expand")

    def draw_content(self, p, fg, accent, stopped):
        p.setPen(QPen(accent if self.underMouse() else fg, self.width()/18, Qt.SolidLine,
                      Qt.RoundCap, Qt.RoundJoin))
        p.setBrush(Qt.NoBrush)
        p.translate(self.width()/2, self.height()/2)
        scale = min(self.width(), self.height())/26
        p.scale(scale, scale)
        for _ in range(4):
            a, b = (3, 7) if self.restore else (6, 2)
            p.drawPolyline(QPolygonF([QPointF(a,b),QPointF(a,a),QPointF(b,a)]))
            p.rotate(90)


def workspace_style(theme):
    # Keep all geometry here. The substitutions supply colours only.
    css = """
        QWidget { color:$text; background:$surface; selection-background-color:$selection; selection-color:$selection_text; }
        QWidget:disabled { color:$disabled; }
        QToolBar,QMenuBar,QStatusBar,QDockWidget::title,QTabBar::tab,
        QWidget#floatingTitle { background:$chrome; }
        QWidget#floatingTitle QLabel { background:transparent; }
        QWidget#floatingTitle QToolButton { padding:2px 6px; }
        QMenuBar {padding: 1px 4px;}
        QMenuBar::item {padding: 4px 7px; background:transparent;}
        QMenu {border: 1px solid $menu_border; padding: 3px;}
        QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox {padding: 3px;}
        QSpinBox,QDoubleSpinBox {background:$field;}
        QLineEdit,QPlainTextEdit,QListView,QTreeView,QComboBox {
            background:$field; border:1px solid $field_border; border-radius:3px;
        }
        QLineEdit:focus,QComboBox:focus,QSpinBox:focus,QDoubleSpinBox:focus {border-color:$field_focus;}
        QTreeView#asset-list {alternate-background-color:$alternate;}
        QTreeView#asset-list::item {padding:2px;}
        QPushButton,QToolButton {border:1px solid $button_border; border-radius:4px; padding:4px; background:$button;}
        QTabBar::tab {padding: 5px 8px; border:1px solid $tab_border; border-radius:4px; margin-right: 3px;}
        QPushButton:hover,QToolButton:hover,QMenu::item:selected,QMenuBar::item:selected {background:$button_hover;}
        QTabBar::tab:selected,QToolButton:checked,QPushButton:checked {
            background:$checked; border-color:$checked_border; color:$checked_text;
        }
        QToolButton:focus,QPushButton:focus {border-color:$button_focus;}
        QPushButton#use-asset:enabled {background:$primary; color:$primary_text; padding:6px;}
        QSplitter::handle {background:$splitter;}
        QWidget#commandSpace,QSizeGrip {background:transparent;}
        QDockWidget::title {padding: 6px 8px;}
        QToolButton#qt_toolbar_ext_button {padding:0px; border:none;}
        QLabel#workshopTitle {font-weight:600; color:$workshop_title;}
        QLabel#workshopTarget {padding:8px; background:$target; border-radius:4px;}
        QToolBar#commands {spacing:3px; padding:5px 8px; border:none; background:$toolbar; border-bottom:1px solid $rule;}
        QToolBar#commands::separator {width:1px; margin:7px 2px; background:$separator;}
        QToolBar#viewSettings {spacing:3px; padding:4px;}
        QToolBar#viewSettings,QWidget#toolRail,QScrollArea#paletteRail {background:$rail;}
        QScrollArea#paletteRail {border:none;}
        QLabel#category {padding:5px 3px 3px; font-weight:600; background:transparent; color:$category;}
        QStatusBar {border-top:1px solid $rule; padding:1px 6px;}
        QStatusBar::item {border:none;}
        QStatusBar QLabel,QToolBar QLabel {background:transparent; color:$status;}
        QWidget#viewport {background:$pane; border:2px solid $pane_border; border-radius:3px;}
        QWidget#viewport[active="true"] {border-color:$pane_active;}
        QPushButton#paneTitle {padding:4px 6px; border:none; font-weight:600; background:transparent; color:$pane_text;}
        QPushButton#paneTitle:hover {background:$pane_hover;}
        QWidget#viewport[active="true"] QPushButton#paneTitle {color:$pane_label;}
        QLabel#playHints {font-weight:600; color:$pane_label; background:transparent;}
        QLabel#cameraReadout {padding-left:2px; color:$readout; background:transparent;}
    """
    if theme is not RECOMMISSIONED:
        # Qt normally derives placeholder ink at half opacity. Use a legible
        # colour on bright fields and keep menu text dark on a pale hover.
        css += """
            QLineEdit,QPlainTextEdit {placeholder-text-color:$disabled;}
            QMenu::item:selected:enabled,QMenuBar::item:selected {color:$text;}
            QMenu::item:disabled {color:$disabled;}
            QPlainTextEdit:focus {border-color:$field_focus;}
        """
    if theme is UNREALED:
        css += """
            QMenu::item:selected:enabled,QMenuBar::item:selected {
                background:$selection; color:$selection_text;
            }
        """
    return Template(css).substitute(vars(theme))


class TitleGlyphs(QObject):
    """Redraw only the artwork of the existing native title buttons."""
    theme = DEFAULT_THEME

    def watch(self, button, name):
        if button is not None:
            button.setProperty("titleSymbol", name)
            button.installEventFilter(self)

    def eventFilter(self, button, event):
        if event.type() == QEvent.Paint:
            close = button.property("titleSymbol") == "close"
            hovered = button.underMouse() and button.isEnabled()
            with QPainter(button) as p:
                p.setRenderHint(QPainter.Antialiasing)
                size = min(button.width(), button.height())
                p.translate(button.width()/2, button.height()/2)
                p.scale(size/18, size/18)
                if hovered:
                    p.setBrush(QColor(self.theme.close_hover if close else self.theme.float_hover))
                    p.setPen(Qt.NoPen)
                    p.drawRoundedRect(QRectF(-9,-9,18,18),4,4)
                p.setBrush(Qt.NoBrush)
                bar = button.parentWidget()
                selected = (isinstance(bar, QTabBar) and bar.currentIndex() >= 0 and
                            bar.tabAt(button.geometry().center()) == bar.currentIndex())
                ink = QColor("#ffffff" if hovered else
                             self.theme.checked_text if selected else self.theme.glyph)
                p.setPen(QPen(ink,1.55,Qt.SolidLine,Qt.RoundCap,Qt.RoundJoin))
                if close:
                    p.drawLine(-4,-4,4,4)
                    p.drawLine(-4,4,4,-4)
                else:
                    p.drawRect(-5,-2,7,7)
                    p.drawPolyline(QPolygonF([QPointF(-2,-4),QPointF(-2,-5),QPointF(5,-5),
                                              QPointF(5,2),QPointF(4,2)]))
            return True
        return False
