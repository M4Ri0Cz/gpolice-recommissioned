"""Regression for PlayHints in Qt without X11 or GTK."""
from pathlib import Path
import sys
import traceback

root=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(Path(sys.argv[1]).resolve()),str(root/"editor")]
from PySide6.QtCore import QSize, Qt
from PySide6.QtGui import QResizeEvent
from PySide6.QtWidgets import QApplication
from play_hints import PLAY_HINTS
from qt_chrome import PlayHints

app=QApplication([])
assert app.platformName()=="windows"
errors=[]
sys.excepthook=lambda *exc: errors.append("".join(traceback.format_exception(*exc)))
hint=PlayHints()
hint.setAttribute(Qt.WidgetAttribute.WA_DontShowOnScreen)
hint.resize(480,48)
hint.show()
app.processEvents()
assert hint.text()==PLAY_HINTS
hint.resize(hint.minimumWidth(),60)
app.sendEvent(hint,QResizeEvent(hint.size(),QSize(480,48)))
assert "\n" in hint.text()
assert hint.toolTip()==hint.accessibleName()==PLAY_HINTS
assert not hint.grab().isNull()
hint.hide()
hint.show()
app.processEvents()
hint.close()
assert not errors,errors
assert not any(name.split(".")[0] in {"Xlib","gi","play_capture"} for name in sys.modules)
print("Windows Qt PlayHints show/resize/wrap/grab/tooltip PASS; no X11 or GTK imports")
