"""An owned player and its private run directory. The 3D pane stays in its splitter."""

import json
from pathlib import Path
import os
import sys
import tempfile
import time

from PySide6.QtCore import Qt, QEvent, QProcess, QProcessEnvironment, QTimer, QRect
from PySide6.QtGui import QImage, QPainter
from PySide6.QtWidgets import QApplication, QWidget, QMessageBox

from media import ROOT
from project import save, validate
from play_debug import PlayDebug
import players


class GameSurface(QWidget):
    def __init__(self, host):
        super().__init__()
        self.host = host
        self.connection = self.window_id = self.bridge = self.frame = None
        self.held = set()
        self.mouse = self.xinput = None
        self.hidden_cursor = False
        self.setFocusPolicy(Qt.StrongFocus)
        self.setMouseTracking(True)
        self.setMinimumSize(48, 44)

    def prepare(self, env):
        if QApplication.platformName() not in ("xcb", "wayland", "wayland-egl"):
            raise RuntimeError("No embedded game backend on this platform")
        from Xlib import display

        if QApplication.platformName() == "xcb":
            self.connection = display.Display()
            env.insert("SDL_VIDEODRIVER", "x11")
        else:
            from private_display import PrivateDisplay

            self.bridge = PrivateDisplay()
            self.bridge.temp = tempfile.TemporaryDirectory(prefix="gped-display-")
            self.bridge.server = None
            self.bridge.connect_display()
            self.connection = self.bridge.display
            for key, value in self.bridge.env.items():
                env.insert(key, value)

    def attach(self, pid):
        if not self.connection or not pid:
            return
        from Xlib import X, error

        if self.window_id:
            if self.bridge:
                self.capture()
            else:
                self.xinput.poll()
            return
        # Only adopt a mapped client with the PID of the session worker after exec.
        root = self.connection.screen().root
        atom = self.connection.intern_atom("_NET_WM_PID")
        pending = [(root, 0)]
        while pending:
            parent, depth = pending.pop()
            try:
                children = parent.query_tree().children
            except error.XError:
                continue
            for win in children:
                try:
                    prop = win.get_full_property(atom, X.AnyPropertyType)
                    if (
                        prop is not None
                        and list(prop.value) == [pid]
                        and win.get_attributes().map_state == X.IsViewable
                    ):
                        size = win.get_geometry()
                        if size.width < 200 or size.height < 150:
                            continue
                        self.window_id = win
                        self.host.game_stack.setCurrentWidget(self)
                        if self.bridge:
                            win.configure(x=0, y=0, width=1024, height=768)
                        else:
                            container = self.connection.create_resource_object(
                                "window", int(self.winId())
                            )
                            # XReparentWindow briefly unmaps a mapped SDL client.
                            # X may then clear its focus and Qt may already have
                            # seen the editor deactivate in favour of that client.
                            owned_focus = self.connection.get_input_focus().focus == win
                            win.change_save_set(X.SetModeInsert)
                            win.reparent(container, 0, 0)
                            win.map()
                            self.fit_client()
                            from play_capture import X11PlayerInput
                            parent = self.connection.create_resource_object("window", int(self.host.winId()))
                            self.xinput = X11PlayerInput(self.connection, win, parent, self.notice, self.host.stop)
                        self.connection.sync()
                        self.setFocus()
                        give_focus = bool(self.bridge)
                        if not self.bridge:
                            current = self.connection.get_input_focus().focus
                            owner = getattr(current, "id", current)
                            vacant = owner in (X.NONE, X.PointerRoot, root.id)
                            give_focus = (owner == int(self.host.winId()) or
                                          (vacant and (owned_focus or self.host.isActiveWindow())))
                        if give_focus:
                            win.set_input_focus(X.RevertToParent, X.CurrentTime)
                        self.connection.flush()
                        if self.bridge:
                            from play_capture import EmbeddedMouse
                            from wayland_pointer import qt_handles
                            self.mouse = EmbeddedMouse(self.bridge, lambda: qt_handles(self), self.show_mouse)
                            if self.hasFocus() and self.host.isActiveWindow():
                                self.mouse.start()
                            else:
                                self.mouse.release()
                        return
                    if depth < 1:
                        pending.append((win, depth + 1))
                except error.XError:
                    continue

    def notice(self, text):
        self.host.notice(self.host.test.prefix + text)

    def show_mouse(self, locked, text):
        if self.hidden_cursor != locked:
            self.hidden_cursor = locked
            if locked:
                QApplication.setOverrideCursor(Qt.BlankCursor)
                QApplication.instance().installEventFilter(self)
            else:
                QApplication.instance().removeEventFilter(self)
                QApplication.restoreOverrideCursor()
        self.notice(text)

    def eventFilter(self, obj, event):
        # Wayland locks the top-level surface wherever the mouse was at
        # launch. Route buttons to Play even if it was over the toolbar.
        if self.hidden_cursor and isinstance(obj, QWidget) and obj.window() == self.window():
            kind = event.type()
            if kind in (QEvent.MouseButtonPress, QEvent.MouseButtonDblClick, QEvent.MouseButtonRelease):
                self.button(event, kind != QEvent.MouseButtonRelease)
                return True
            if kind == QEvent.Wheel:
                self.wheelEvent(event)
                return True
            if kind == QEvent.MouseMove:
                return True
        return super().eventFilter(obj, event)

    def fit_client(self):
        if self.window_id and not self.bridge:
            scale = self.devicePixelRatioF()
            self.window_id.configure(
                width=max(1, round(self.width() * scale)), height=max(1, round(self.height() * scale))
            )
            self.connection.flush()

    def resizeEvent(self, event):
        self.reset_pointer()
        self.fit_client()

    def capture(self):
        from Xlib import X, error

        try:
            geo = self.window_id.get_geometry()
            data = self.window_id.get_image(0, 0, geo.width, geo.height, X.ZPixmap, 0xFFFFFF)
            if data and len(data.data) == 4 * geo.width * geo.height:
                self.frame = QImage(
                    data.data, geo.width, geo.height, 4 * geo.width, QImage.Format_RGB32
                ).copy()
                self.update()
        except error.XError:
            pass

    def target(self):
        size = self.frame.size().scaled(self.size(), Qt.KeepAspectRatio)
        return QRect(
            (self.width() - size.width()) // 2,
            (self.height() - size.height()) // 2,
            size.width(),
            size.height(),
        )

    def paintEvent(self, event):
        with QPainter(self) as painter:
            painter.fillRect(self.rect(), Qt.black)
            if self.frame:
                painter.drawImage(self.target(), self.frame)

    def event(self, event):
        if event.type() == QEvent.ShortcutOverride and self.mouse and (
                (event.key() == Qt.Key_F8 and not event.modifiers()) or
                (event.key() == Qt.Key_F5 and event.modifiers() == Qt.ShiftModifier)):
            event.accept()
            return True
        return super().event(event)

    def key(self, event, down):
        if self.mouse and event.key() == Qt.Key_F5 and event.modifiers() == Qt.ShiftModifier:
            if down and not event.isAutoRepeat():
                self.host.stop()
            return
        if self.mouse and event.key() == Qt.Key_F8 and not event.modifiers():
            if down and not event.isAutoRepeat():
                self.mouse.release()
            return
        if self.bridge and self.window_id:
            from Xlib import X
            from Xlib.ext import xtest

            code = event.nativeScanCode() or self.connection.keysym_to_keycode(event.nativeVirtualKey())
            if 8 <= code <= 255 and not event.isAutoRepeat():
                xtest.fake_input(self.connection, X.KeyPress if down else X.KeyRelease, code)
                (self.held.add if down else self.held.discard)(code)
                self.connection.flush()

    def keyPressEvent(self, event):
        self.key(event, True)

    def keyReleaseEvent(self, event):
        self.key(event, False)

    def reset_pointer(self):
        if self.bridge:
            self.bridge.last_pointer = None

    def leaveEvent(self, event):
        self.reset_pointer()
        super().leaveEvent(event)

    def focusOutEvent(self, event):
        self.reset_pointer()
        if self.mouse:
            self.mouse.release()
        if self.held and self.connection:
            from Xlib import X
            from Xlib.ext import xtest

            for code in self.held:
                xtest.fake_input(self.connection, X.KeyRelease, code)
            self.connection.flush()
        self.held.clear()

    def mouseMoveEvent(self, event):
        if not self.frame or not self.mouse or self.mouse.released or self.mouse.captured:
            return
        target = self.target()
        point = event.position().toPoint()
        if not target.contains(point):
            self.reset_pointer()
            return
        pixel = ((point.x() - target.x()) * self.frame.width() // target.width(),
                 (point.y() - target.y()) * self.frame.height() // target.height())
        self.bridge.move_pointer(self.window_id, point.toTuple(), pixel)

    def button(self, event, down, code=None):
        if not self.frame or not self.mouse:
            return
        if self.mouse.released:
            if (down and code is None and event.button() == Qt.LeftButton
                    and self.target().contains(event.position().toPoint())):
                self.setFocus()
                self.mouse.start()
            return
        if not self.mouse.captured:
            self.mouseMoveEvent(event)
        if code is None:
            code = {Qt.LeftButton: 1, Qt.MiddleButton: 2, Qt.RightButton: 3}.get(event.button())
        self.mouse.button(code, down)

    def mousePressEvent(self, event):
        self.button(event, True)

    def mouseReleaseEvent(self, event):
        self.button(event, False)

    def wheelEvent(self, event):
        for down in (True, False):
            self.button(event, down, 4 if event.angleDelta().y() > 0 else 5)

    def detach(self):
        if self.mouse:
            self.mouse.release()
        self.mouse = self.xinput = None
        self.window_id = self.frame = None
        self.held.clear()
        if self.connection:
            self.connection.close()
            self.connection = None
        if self.bridge:
            self.bridge.stop_server()
            self.bridge.temp.cleanup()
            self.bridge = None


class Player:
    def init_player(self):
        self.process = self.session = self.debug = None
        self.external = False
        self.play_cache = None
        self.surface = GameSurface(self)
        self.game_stack.addWidget(self.surface)
        self.poller = QTimer(self)
        self.poller.timeout.connect(self.poll)
        self.retry = self.stopping = self.closing = False

    def play(self,draft=None):
        self.cancel_inputs()
        if self.process:
            self.stop()
            return
        pin = self.diagnostic.take()
        if draft is not None:
            if self.script.document().isModified():
                return self.notice("Apply or revert the script draft before a temporary start")
            original=self.p
            if QMessageBox.question(self,"Temporary start",
                    "Play from this cell? This can skip triggers and cannot verify the full mission.",
                    QMessageBox.Yes | QMessageBox.Cancel,QMessageBox.Cancel)!=QMessageBox.Yes:
                return
            if self.p is not original or self.script.document().isModified():
                return self.notice("Map changed · choose the temporary start again")
        elif not self.commit_script():
            self.results.failed_draft()
            return
        playing=self.p if draft is None else draft
        self.test=self.results.start(playing)
        self.debug=PlayDebug(playing)
        self.debug.serial=self.test.serial
        self.trace.setProperty("sample","")
        self.update_debug()
        try:
            validate(playing)
            self.projects.check()
            self.test.advance(1)
            self.results.require_current_libraries()
            from custom_maps import require_games

            require_games(editor=True, project=playing)
            record = players.session(playing, self.opened, draft is not None, pin)
            self.test.player = players.select(playing, self.opened, temporary=draft is not None)
            self.test.player_id = record["build"][:12]
            self.test.pinned = pin is not None
            self.test.opened = self.opened
            self.session = tempfile.TemporaryDirectory(prefix="gped-play-")
            self.run_dir = folder = Path(self.session.name).resolve()
            save(folder / "snapshot.gped", playing, private=True)
            (folder/"player.json").write_text(json.dumps(record))
            (folder / "graphics.json").write_text(json.dumps(self.graphics), encoding="utf-8")
            env = QProcessEnvironment.systemEnvironment()
            # Let the graphics driver reuse its compiled programs between F5
            # runs in this window. Never reuse the run home, stage or INI.
            env.remove("GPED_SESSION_CACHE")
            if self.debug.game == "gp2":
                if self.play_cache is None:
                    self.play_cache = tempfile.TemporaryDirectory(prefix="gped-driver-")
                env.insert("GPED_SESSION_CACHE", self.play_cache.name)
            env.insert("GPED_PLAYTEST_STATE", str(folder / "mission-state.json"))
            self.before_play = self.layout_spec()
            self.perspective.unfocus()
            self.external = os.name == "nt" or self.graphics["Editor.Window"] != "embedded"
            if not self.external:
                try:
                    self.surface.prepare(env)
                except (ImportError, OSError, RuntimeError) as err:
                    raise RuntimeError(
                        f"Embedded preview unavailable ({err}). Check python-xlib and Xvfb or choose Windowed under Graphics."
                    ) from err
                self.show_views(self.mode if "3d" in self.visible_keys() else "Single", "3d")
            self.timeout_noted = False
            self.logfile = folder / "play.log"
            proc = self.process = QProcess(self)
            proc.setProcessEnvironment(env)
            proc.setProcessChannelMode(QProcess.MergedChannels)
            proc.setStandardOutputFile(str(self.logfile))
            proc.finished.connect(lambda code,status: self.finished(code,status) if self.process is proc else None)
            proc.errorOccurred.connect(lambda err: self.process_error(err) if self.process is proc else None)
            self.run_started = time.monotonic()
            self.set_playing(True)
            self.notice(self.test.prefix+"Building a private playtest…")
            if os.name == "nt":
                from media import CUSTOM_BINARY
                worker = CUSTOM_BINARY.with_name("gped-owned-worker.exe")
                with worker.open("rb") as image:
                    players.check_machine(image, players.architecture())
                proc.setWorkingDirectory(str(folder))
                proc.start(str(worker), [sys.executable, str(ROOT / "GPed"),
                                         str(folder / "snapshot.gped")])
            else:
                proc.start(sys.executable, [str(ROOT / "GPed"), "--session", str(folder / "snapshot.gped")])
            self.poller.start(50 if self.surface.bridge else 150)
        except Exception as exc:
            self.test.end("failed")
            self.finish_session()
            self.error(exc)

    def process_error(self, error):
        if self.process and error == QProcess.FailedToStart:
            message = self.process.errorString()
            self.test.end("worker failed")
            self.finish_session()
            self.error(message)

    def poll(self):
        if not self.process:
            return
        pid = self.process.processId()
        if not pid:
            return
        self.debug.sample(pid, self.run_dir)
        if not self.external and (self.debug.observed or not sys.platform.startswith("linux")):
            try:
                self.surface.attach(pid)
                if (
                    not self.surface.window_id
                    and time.monotonic() - self.run_started > 45
                    and not self.timeout_noted
                ):
                    self.timeout_noted = True
                    self.notice("Waiting for the native player window. Shift+F5 stops the build or playtest.")
            except Exception as exc:
                self.stop()
                self.error(f"Could not embed the player · {exc}")
                return
        # attach() can stop the session on Shift+F5. Record a newly attached
        # window in this poll, never a later session or a queued launch.
        if self.process and self.process.processId() == pid:
            self.results.observe(self.test)
            self.update_debug()

    def stop(self):
        proc = self.process
        if proc:
            if self.surface.mouse:
                self.surface.mouse.release()
            self.stopping = True
            if os.name == "nt":
                # Ask the owner to terminate its job before hard-kill fallback.
                try:
                    (self.run_dir / "stop").touch()
                except OSError:
                    proc.kill()
            else:
                proc.terminate()
            if not proc.waitForFinished(1800) and self.process is proc:
                proc.kill()
                if not proc.waitForFinished(2000) and self.process is proc:
                    self.notice("Still waiting for the player to exit · editing remains locked")

    def restart(self):
        if self.process:
            self.retry = True
            self.stop()

    def finished(self, code, status):
        if self.debug and self.debug.game == "gp2":
            self.debug.sample(0, self.run_dir)
        problem = ""
        if not self.stopping and (code or status == QProcess.CrashExit):
            if self.logfile.exists():
                with self.logfile.open("rb") as stream:
                    stream.seek(max(0, self.logfile.stat().st_size - 4096))
                    problem = stream.read().decode(errors="replace").strip()
            problem = problem or f"Player exited with code {code}"
        self.results.observe(self.test)
        if problem and (self.run_dir/"preflight").exists() and not (self.run_dir/"linking").exists():
            self.test.values[2]="failed preflight"
            self.test.closed=True
        self.test.end("failed" if problem else "stopped" if self.stopping else "unobserved")
        self.update_debug()
        self.finish_session()
        if problem:
            self.error(problem.splitlines()[-1]+"\n"+problem if "\n" in problem else problem)
        elif not self.test.temporary and self.debug and self.debug.data.get("result") == 1 and self.p["version"] >= 2:
            self.notice("Mission complete · " + self.p["debrief"])
        else:
            self.notice(self.test.prefix + "Playtest ended · Ready to edit")
        if self.retry:
            self.retry = False
            run=self.test
            def retry():
                if self.closing or self.process or self.test is not run:
                    return
                if self.results.can_jump(run.serial):
                    self.play(run.playing if run.temporary else None)
                else:
                    self.notice("Restart cancelled · tested revision changed")
            QTimer.singleShot(0, self, retry)

    def finish_session(self):
        self.poller.stop()
        self.results.refresh()
        self.game_stack.setCurrentWidget(self.perspective)
        self.surface.detach()
        if self.debug:
            self.debug.close()
        if self.process:
            self.process.deleteLater()
            self.process = None
        self.stopping = False
        if self.session:
            session, self.session = self.session, None
            deadline=time.monotonic()+2
            while True:
                try:
                    session.cleanup()
                    break
                except OSError as exc:
                    if os.name!="nt" or getattr(exc,"winerror",None) not in (5,32) or time.monotonic()>=deadline:
                        self.notice(f"Private playtest files retained at {session.name}: {exc}")
                        break
                    # Job termination can finish before the last Windows file handle closes.
                    time.sleep(.025)
        self.set_playing(False)
        if hasattr(self, "before_play"):
            self.apply_spec(self.before_play)
            del self.before_play
        self.views[self.active].setFocus()
