"""Small, shared Qt authoring controls."""

from PySide6.QtCore import Qt
from PySide6.QtWidgets import (
    QWidget,
    QFormLayout,
    QVBoxLayout,
    QHBoxLayout,
    QPushButton,
    QLabel,
    QSpinBox,
    QDoubleSpinBox,
    QComboBox,
    QDialog,
    QDialogButtonBox,
    QScrollArea,
    QSizePolicy,
)


def column():
    panel = QWidget()
    layout = QVBoxLayout(panel)
    layout.setContentsMargins(6, 6, 6, 6)
    layout.setSpacing(5)
    return panel, layout


def row(*widgets):
    panel = QWidget()
    layout = QHBoxLayout(panel)
    layout.setContentsMargins(0, 0, 0, 0)
    layout.setSpacing(4)
    for w in widgets:
        layout.addWidget(w)
    return panel


def scroll(widget):
    pane = QScrollArea()
    pane.setWidgetResizable(True)
    pane.setWidget(widget)
    return pane


def button(text, callback):
    btn = QPushButton(text)
    btn.clicked.connect(lambda: callback())
    btn.setAutoDefault(False)
    return btn


def label(text):
    field = QLabel(text)
    field.setTextFormat(Qt.PlainText)
    field.setWordWrap(True)
    return field


def spin(value, low=-8388607, high=8388607, step=1):
    box = QDoubleSpinBox() if isinstance(step, float) else QSpinBox()
    box.setRange(low, high)
    box.setSingleStep(step)
    box.setValue(value)
    box.setKeyboardTracking(False)
    return box


def combo(items, index=0):
    box = QComboBox()
    box.addItems(list(items))
    box.setCurrentIndex(index)
    box.setSizeAdjustPolicy(QComboBox.AdjustToMinimumContentsLengthWithIcon)
    box.setMinimumContentsLength(6)
    box.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
    return box


class Form(QDialog):
    def __init__(self, host, title, width=510, height=430):
        super().__init__(host)
        self.setWindowTitle(title)
        self.layout_box = QVBoxLayout(self)
        panel = QWidget()
        self.fields = QFormLayout(panel)
        self.fields.setRowWrapPolicy(QFormLayout.WrapLongRows)
        self.layout_box.addWidget(scroll(panel))
        self.buttons = QDialogButtonBox(QDialogButtonBox.Ok | QDialogButtonBox.Cancel)
        self.buttons.accepted.connect(self.accept)
        self.buttons.rejected.connect(self.reject)
        self.layout_box.addWidget(self.buttons)
        screen = self.screen().availableGeometry()
        self.resize(min(width, screen.width() - 40), min(height, screen.height() - 60))

    def add(self, caption, widget):
        if caption:
            self.fields.addRow(caption, widget)
            widget.setAccessibleName(caption)
        else:
            self.fields.addRow(widget)
        return widget
