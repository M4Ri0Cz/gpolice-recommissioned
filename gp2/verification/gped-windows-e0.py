"""Exercise the existing GPed preview C API in a Qt-owned desktop GL context."""

import argparse
import ctypes as C
import json
from pathlib import Path
import struct
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qt", type=Path, required=True)
    parser.add_argument("--dll", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    assert struct.calcsize("P") == 8
    sys.path.insert(0, str(args.qt.resolve()))
    import PySide6
    from PySide6.QtCore import Qt
    from PySide6.QtGui import QImage, QOpenGLContext, QSurfaceFormat
    from PySide6.QtOpenGLWidgets import QOpenGLWidget
    from PySide6.QtWidgets import QApplication, QDockWidget, QMainWindow
    from shiboken6 import delete

    assert Path(PySide6.__file__).is_relative_to(args.qt.resolve())
    fmt = QSurfaceFormat()
    fmt.setRenderableType(QSurfaceFormat.RenderableType.OpenGL)
    fmt.setVersion(3, 2)
    fmt.setProfile(QSurfaceFormat.OpenGLContextProfile.CoreProfile)
    QSurfaceFormat.setDefaultFormat(fmt)
    QApplication.setAttribute(Qt.ApplicationAttribute.AA_UseDesktopOpenGL)
    app = QApplication([])
    app.setQuitOnLastWindowClosed(False)
    lib = C.CDLL(str(args.dll.resolve()))
    integer, ptr = C.c_int, C.c_void_p
    for name, result, signature in (
        ("open", ptr, [integer, integer, integer]),
        ("close", None, [ptr]),
        ("begin", integer, [ptr, integer, integer]),
        ("finish", None, [ptr, integer, integer, integer, integer, integer]),
        ("material", None, [integer, integer, integer, ptr, ptr, integer]),
        ("samples", integer, [integer]),
    ):
        fn = getattr(lib, "gped_" + name)
        fn.restype, fn.argtypes = result, signature

    assert not lib.gped_open(1, 0, 0), "No-context negative case must be refused"
    assert lib.gped_begin(None, 16, 16) == -1
    rgba = (C.c_ubyte * 4)(12, 100, 200, 255)
    emission = (C.c_ubyte * 1)()
    lib.gped_material(-1, 1, 1, rgba, emission, 0)
    assert list(rgba) == [12, 100, 200, 255] and list(emission) == [0]

    gl = C.WinDLL("opengl32.dll")
    gl.glGetIntegerv.argtypes = [C.c_uint, C.POINTER(integer)]
    gl.glClearColor.argtypes = [C.c_float] * 4
    gl.glClear.argtypes = [C.c_uint]
    gl.glReadPixels.argtypes = [integer, integer, integer, integer, C.c_uint, C.c_uint, ptr]
    gl.glGetError.restype = C.c_uint
    gl.glGetString.argtypes = [C.c_uint]
    gl.glGetString.restype = C.c_char_p
    gl.wglGetCurrentContext.restype = ptr

    records = []
    ownership = {"open": 0, "close": 0, "destroyed": 0}
    errors = []

    def binding(which):
        value = integer()
        gl.glGetIntegerv(which, C.byref(value))
        return value.value

    class Preview(QOpenGLWidget):
        def __init__(self):
            super().__init__()
            self.target = None
            self.owner = None
            self.mode = None

        def initializeGL(self):
            self.context().aboutToBeDestroyed.connect(self.release, Qt.ConnectionType.DirectConnection)

        def release(self):
            if self.target is None:
                return
            self.makeCurrent()
            if gl.wglGetCurrentContext() != self.owner:
                errors.append("Native preview owner context changed before cleanup")
                return
            lib.gped_close(self.target)
            self.target = None
            self.owner = None
            self.doneCurrent()
            ownership["close"] += 1

        def verify_image(self, tag):
            self.makeCurrent()
            try:
                assert QOpenGLContext.currentContext() == self.context()
                owner = gl.wglGetCurrentContext()
                assert owner
                actual = self.context().format()
                assert (actual.majorVersion(), actual.minorVersion()) >= (3, 2)
                assert actual.profile() == QSurfaceFormat.OpenGLContextProfile.CoreProfile
                if self.target is None:
                    aa = 2 if len(records) % 2 and lib.gped_samples(2) else 1
                    self.mode = "MSAA 2x" if aa == 2 else "SMAA"
                    self.target = lib.gped_open(aa, 0, 0)
                    assert self.target, "Preview target creation failed"
                    self.owner = owner
                    ownership["open"] += 1
                assert owner == self.owner
                w = round(self.width() * self.devicePixelRatioF())
                h = round(self.height() * self.devicePixelRatioF())
                fbo = self.defaultFramebufferObject()
                assert fbo and fbo == binding(0x8CA6)
                destination = lib.gped_begin(self.target, w, h)
                assert destination == fbo and binding(0x8CA6) != fbo
                colour = (0.25, 0.5, 0.75, 1.0) if len(records) % 2 == 0 else (0.75, 0.25, 0.5, 1.0)
                gl.glClearColor(*colour)
                gl.glClear(0x4000 | 0x0100)
                lib.gped_finish(self.target, destination, 0, 0, w, h)
                assert binding(0x8CA6) == fbo
                # Resolve and inspect an entire real Qt destination framebuffer.
                pixels = (C.c_ubyte * (w * h * 4))()
                gl.glReadPixels(0, 0, w, h, 0x1908, 0x1401, pixels)
                code = gl.glGetError()
                assert code == 0, hex(code)
                offset = 4 * ((h // 2) * w + w // 2)
                centre = list(pixels[offset:offset + 4])
                expected = [round(channel * 255) for channel in colour]
                assert all(abs(a - b) <= 2 for a, b in zip(centre, expected)), centre
                if not records:
                    image = QImage(bytes(pixels), w, h, w * 4, QImage.Format.Format_RGBA8888)
                    assert image.save(str(args.output / "qt-framebuffer.png"))
                records.append({"step": tag, "size": [w, h], "sample": centre,
                                "fbo": fbo, "context": owner, "mode": self.mode, "gl": gl.glGetString(0x1F02).decode(),
                                "renderer": gl.glGetString(0x1F01).decode()})
            finally:
                self.doneCurrent()

    host = QMainWindow()
    host.setAttribute(Qt.WidgetAttribute.WA_DontShowOnScreen)
    host.resize(400, 280)
    dock = QDockWidget("GPed E0")
    dock.setAttribute(Qt.WidgetAttribute.WA_DontShowOnScreen)
    host.addDockWidget(Qt.DockWidgetArea.LeftDockWidgetArea, dock)
    host.show()

    def attach():
        widget = Preview()
        widget.destroyed.connect(lambda: ownership.__setitem__("destroyed", ownership["destroyed"] + 1))
        dock.setWidget(widget)
        dock.show()
        widget.show()
        app.processEvents()
        assert widget.isValid(), "Qt did not create an OpenGL widget context"
        return widget

    preview = attach()
    for iteration in range(20):
        dock.setFloating(True)
        dock.resize(248 + iteration * 2, 180 + iteration)
        app.processEvents()
        preview.verify_image(f"undock-{iteration}")
        dock.setFloating(False)
        host.resize(380 + iteration * 3, 250 + iteration * 2)
        app.processEvents()
        preview.verify_image(f"dock-{iteration}")
        dock.close()
        preview.release()
        preview.close()
        delete(preview)
        app.processEvents()
        assert not errors, errors
        preview = attach()
        preview.verify_image(f"reopen-{iteration}")
    preview.release()
    delete(preview)
    host.close()
    delete(host)
    app.processEvents()
    assert not errors and ownership["open"] == ownership["close"]
    assert ownership["destroyed"] == 21 and not gl.wglGetCurrentContext()
    assert not lib.gped_open(1, 0, 0)
    (args.output / "result.json").write_text(json.dumps({
        "qt": PySide6.__version__, "dll": str(args.dll.resolve()), "frames": records,
        "ownership": ownership, "negative": "no context rejected before and after runs",
    }, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
