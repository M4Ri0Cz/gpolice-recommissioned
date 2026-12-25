"""Present one private SDL/X11 playtest inside the editor's Wayland surface."""

import os
from pathlib import Path
import secrets
import select
import socket
import struct
import subprocess
import time

from Xlib import display, error


class PrivateDisplay:
    def connect_display(self):
        cookie = os.urandom(16)
        # Simultaneous private sessions can have separate abstract X socket
        # namespaces while sharing /tmp/.X11-unix. Avoid the low display
        # numbers that other servers allocate; the X server still owns its lock.
        requested = str(1000 + secrets.randbelow(28000))

        def authority(number, name):
            path = Path(self.temp.name) / name
            parts = (socket.gethostname().encode(), number.encode(), b"MIT-MAGIC-COOKIE-1", cookie)
            with path.open("wb") as f:
                f.write(struct.pack(">H", 256))
                for value in parts:
                    f.write(struct.pack(">H", len(value)) + value)
            return str(path)

        read, write = os.pipe()
        try:
            self.server = subprocess.Popen(
                [
                    "Xvfb",
                    ":" + requested,
                    "-displayfd",
                    str(write),
                    "-auth",
                    authority(requested, "server.auth"),
                    "-noreset",
                    "-nolisten",
                    "tcp",
                    "-screen",
                    "0",
                    "1024x768x24",
                ],
                pass_fds=(write,),
                stderr=subprocess.DEVNULL,
            )
            os.close(write)
            write = None
            if not select.select([read], [], [], 8)[0]:
                raise RuntimeError("Private playtest display timed out")
            number = os.read(read, 32).decode().strip()
            if number != requested:
                raise error.DisplayConnectionError(
                    ":" + requested, "Private playtest display did not start"
                )
        finally:
            os.close(read)
            if write is not None:
                os.close(write)
        auth = authority(number, "client.auth")
        self.env = dict(DISPLAY=":" + number, XAUTHORITY=auth, SDL_VIDEODRIVER="x11")
        # python-xlib reads the authority filename only while opening this connection.
        old = os.environ.get("XAUTHORITY")
        try:
            os.environ["XAUTHORITY"] = auth
            deadline = time.monotonic() + 2
            while True:
                try:
                    self.display = display.Display("unix" + self.env["DISPLAY"])
                    break
                except (error.DisplayConnectionError, error.ConnectionClosedError):
                    if self.server.poll() is not None or time.monotonic() >= deadline:
                        raise
                    time.sleep(0.05)
        finally:
            if old is None:
                os.environ.pop("XAUTHORITY", None)
            else:
                os.environ["XAUTHORITY"] = old

    def stop_server(self):
        if self.server:
            self.server.terminate()
            try:
                self.server.wait(3)
            except subprocess.TimeoutExpired:
                self.server.kill()
                self.server.wait()
            self.server = None
