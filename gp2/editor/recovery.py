"""Keep the last committed unsaved edit per open window in the editor's state directory."""
from desktop_io import lock_file
from pathlib import Path
import tempfile

from libraries import xdg
from project import save


def directory():
    return xdg("XDG_STATE_HOME",".local/state")/"gped/recovery"


class Recovery:
    def __init__(self):
        self.folder=None
        self.lock=None

    def write(self,project):
        if self.folder is None:
            base=directory();base.mkdir(parents=True,exist_ok=True)
            folder = Path(tempfile.mkdtemp(prefix="window-", dir=base))
            try:
                lock = (folder/"lock").open("a")
                try:
                    lock_file(lock)
                    save(folder/"unsaved.gped", project, private=True)
                except Exception:
                    lock.close()
                    raise
            except Exception:
                (folder/"lock").unlink(missing_ok=True)
                folder.rmdir()
                raise
            self.folder, self.lock = folder, lock
            return
        save(self.folder/"unsaved.gped",project,private=True)

    def clear(self):
        if self.folder:
            (self.folder/"unsaved.gped").unlink(missing_ok=True)
            self.lock.close()
            try:
                (self.folder/"lock").unlink(missing_ok=True)
                self.folder.rmdir()
            except OSError:pass
            self.folder=None;self.lock=None

    @classmethod
    def claim(cls,snapshot):
        recovery=cls()
        lock=(snapshot.parent/"lock").open("r")
        try:lock_file(lock,blocking=False)
        except OSError:
            lock.close();raise
        recovery.lock=lock;recovery.folder=snapshot.parent
        return recovery


def available():
    result=[]
    for snapshot in directory().glob("window-*/unsaved.gped"):
        try:
            candidate=Recovery.claim(snapshot)
            result.append((snapshot.stat().st_mtime_ns,snapshot))
            candidate.lock.close()
        except OSError:continue
    return [p for _,p in sorted(result,reverse=True)]
