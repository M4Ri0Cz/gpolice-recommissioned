"""Host file locks for native import transactions. The caller owns the stream."""
import errno
import os
import time

if os.name == "nt":
    import msvcrt
else:
    import fcntl


def lock_exclusive(stream):
    """Wait for the writer lock; closing this stream releases it on either host."""
    if os.name != "nt":
        fcntl.flock(stream, fcntl.LOCK_EX)
        return
    stream.seek(0)
    while True:
        try:
            # The byte may be beyond EOF, so existing empty lock files work.
            msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)
            return
        except OSError as error:
            if error.errno != errno.EACCES or getattr(error, "winerror", 33) not in (None, 33):
                raise
            time.sleep(0.05)
