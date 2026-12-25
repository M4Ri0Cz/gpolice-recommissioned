"""Editor filesystem policy. Keep player paths and permissions out of the widgets."""

from contextlib import contextmanager
import os
from pathlib import Path
import shutil
import sys

PREVIEW_LIBRARY = {"win32": "gped-preview.dll", "darwin": "libgped-preview.dylib"}.get(
    sys.platform, "libgped-preview.so"
)


def executable(folder, name):
    return folder / "build" / (name + (".exe" if os.name == "nt" else ""))


def user_directory(variable, fallback):
    explicit = Path(os.environ.get(variable, ""))
    if explicit.is_absolute():
        return explicit
    if sys.platform == "darwin":
        return (
            Path.home()
            / "Library"
            / ("Caches" if variable == "XDG_CACHE_HOME" else "Application Support")
        )
    if os.name == "nt":
        return Path(os.environ.get("LOCALAPPDATA", Path.home() / "AppData" / "Local"))
    return Path.home() / fallback


def lock_file(stream, blocking=True):
    """The lock belongs to this open handle and is released by close."""
    if os.name == "nt":
        import msvcrt

        stream.seek(0)
        try:
            msvcrt.locking(stream.fileno(), msvcrt.LK_LOCK if blocking else msvcrt.LK_NBLCK, 1)
        except OSError as exc:
            if not blocking:
                raise BlockingIOError("Map is in use") from exc
            raise
    else:
        import fcntl

        fcntl.flock(stream, fcntl.LOCK_EX | (0 if blocking else fcntl.LOCK_NB))


@contextmanager
def campaign_writer(folder):
    if os.name == "nt":
        # The installed campaign protocol also needs native symlinks and player-side reader locks.
        raise OSError("Campaign publishing needs a supported native campaign installation.")
    fd = os.open(folder, os.O_RDONLY | os.O_DIRECTORY)
    try:
        lock_file(fd)
        yield
    finally:
        os.close(fd)


def clone_file(src, dst):
    """Always give exporters an independent writable file. Never hard-link media."""
    if sys.platform.startswith("linux"):
        import fcntl

        if hasattr(fcntl, "FICLONE"):
            with open(src, "rb") as original, open(dst, "wb") as target:
                try:
                    fcntl.ioctl(target, fcntl.FICLONE, original.fileno())
                    return dst
                except OSError:
                    pass
    return shutil.copyfile(src, dst)
