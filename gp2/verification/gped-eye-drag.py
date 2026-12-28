"""Private offscreen Qt input check. No map, media or player settings."""
import sys
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

import numpy as np
from PySide6.QtCore import QEvent, QPointF, Qt
from PySide6.QtGui import QMouseEvent
from PySide6.QtWidgets import QApplication, QWidget, QMenu

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "editor"))
from qt_camera import Camera, UNIT
from qt_camera_input import MapInput, L, R, eye_grip


class CameraMenu(QMenu):
    def exec(self, point):
        return next(action for action in self.actions() if action.text() == "Move camera here")


class Pane(MapInput, QWidget):
    sequence = None
    def watch_device(self, *args):
        pass

    grab_focus = update_indicator = watch_device

    def target(self):
        return 1

    def screen(self, a, b):
        return 100+a, 100-b

    def world(self, x, y):
        return x-100, 100-y

    def objects(self):
        return ()

    def ortho_hit(self, pt):
        return "tower"


app = QApplication(["test", "-platform", "offscreen"])
for key, axes in (("plan", [0, 2]), ("side", [2, 1]), ("front", [0, 1])):
    pane = Pane()
    pane.view_key = key
    cam = Camera.__new__(Camera)
    cam.show = True
    cam.follow = {key}
    cam.v = Mock(eye=np.zeros(3))
    cam.v.inspection.active = False
    cam.nav = Mock(profile="Balanced", speed=3, rate=1, distance=1, pivot=np.zeros(3))
    cam.nav.forward.return_value = np.array([1., 0., 1.])
    cam.snapshot = lambda: tuple(cam.v.eye)
    cam.selector = cam.info = cam.sync = Mock()
    pane.host = cam.h = SimpleNamespace(camera=cam, active="3d", process=None,
        running=False, scene={}, p={}, invoke=lambda callback: callback(),
        commands={name: name for name in ("Frame selection", "Camera Back", "Go to player", "Reset view")},
        tool="Select", scope="Objects", link=None, rapid=Mock(owner=None),
        activate=Mock(), current=0, documents=[{}], map=pane, elevations={},
        region=lambda: None, cancel_inputs=Mock())

    def send(kind, x, button=L, y=100):
        pos = QPointF(x, y)
        event = QMouseEvent(kind, pos, pos, Qt.NoButton if kind == QEvent.MouseMove else button,
                            Qt.NoButton if kind == QEvent.MouseButtonRelease else button, Qt.NoModifier)
        QApplication.sendEvent(pane, event)

    send(QEvent.MouseButtonPress, 103)
    send(QEvent.MouseButtonRelease, 103)
    assert not cam.doc and not cam.v.update.called
    send(QEvent.MouseButtonPress, 103)
    for x in (130, 150):
        send(QEvent.MouseMove, x, y=80)
        assert cam.v.eye[axes[1]]*UNIT == 20
        assert cam.v.eye[axes[0]]*UNIT == x-103
    assert cam.v.update.call_count == 2 and not cam.follow
    send(QEvent.MouseButtonRelease, 160)
    assert len(cam.doc["jumps"]) == 1 and cam.v.eye[axes[0]]*UNIT == 57
    send(QEvent.MouseButtonPress, 110, R, 80)
    assert pane.sequence.mode == "pan2"
    with patch("qt_camera_input.QMenu", CameraMenu):
        send(QEvent.MouseButtonRelease, 110, R, 80)
    expected = np.zeros(3)
    expected[axes] = [10, 20]
    np.testing.assert_allclose(cam.v.eye*UNIT, expected)
    assert len(cam.doc["jumps"]) == 2
    assert eye_grip(pane, QPointF(120, 70) if key == "plan" else QPointF(125, 85)) is not None
    cam.show = False
    send(QEvent.MouseButtonPress, 110, y=80)
    assert pane.sequence.mode == "object"
    print(key, "passed")
