"""Per-document Check and Play evidence. Only an observed native state proves play."""
from hashlib import sha256
import json
from time import monotonic

from PySide6.QtCore import QTimer

from libraries import config_path
from media import PC_ROOT, PC_DATA, GP2_BINARY, CUE, ROOT, PcArchive
from pal_disc import data_track
from qt_common import label


def digest(value):
    # Order matters to exported IDs and ownership.
    return sha256(json.dumps(value,ensure_ascii=False,separators=(",",":")).encode()).hexdigest()


def dependencies():
    paths=[config_path(), CUE, GP2_BINARY, ROOT/"build/WOJMonitor.bin",
           PC_ROOT/"build/gpolice-native", PC_ROOT/"local/original-v2.gpn"]
    paths.extend(PC_DATA/name for name in ("RES.RDI","RES.RDA",*PcArchive.containers))
    try:
        paths.append(data_track(CUE))
    except (ValueError,OSError):
        pass
    stamps=[]
    for path in paths:
        try:
            st=path.stat()
            stamps.append((str(path),st.st_dev,st.st_ino,st.st_size,st.st_mtime_ns,st.st_ctime_ns))
        except OSError:
            stamps.append((str(path),None))
    return digest(stamps)


class Result:
    stages=("Project","Dependencies","Build","Launch","Play")

    def __init__(self,h,serial,playing):
        self.base=h.p
        self.serial=serial
        self.playing=playing
        self.temporary=playing is not None and playing is not h.p
        self.prefix="Temporary · triggers may be skipped · " if self.temporary else ""
        self.kind="Play" if playing is not None else "Check"
        self.rev=digest(playing if playing is not None else h.p)
        self.deps=dependencies()
        self.settings=digest(h.graphics)
        self.values=["—"]*5
        self.count=0
        self.started=monotonic()
        self.ms={}
        self.closed=False

    def advance(self,n):
        if self.closed:
            return
        while self.count<n:
            self.values[self.count]="OK"
            self.ms[self.stages[self.count]]=round(1000*(monotonic()-self.started),2)
            self.count+=1

    def end(self,reason):
        if not self.closed and self.count<5:
            self.values[self.count]=reason
        self.closed=True

    def current(self,h,stamp=None):
        return (h.p is self.base and not h.script.document().isModified() and
                (stamp if stamp is not None else dependencies())==self.deps and (self.playing is None or self.settings==digest(h.graphics)))

    def describe(self,h,stamp=None):
        state="" if self.current(h,stamp) else "Historical · "
        fields=" · ".join(f"{name} {v}" for name,v in zip(self.stages,self.values))
        return f"{state}{self.prefix}{self.kind} #{self.serial} · {self.rev[:10]} · {fields}"


class Results:
    def __init__(self,h):
        self.h=h
        self.serial=0
        self.initial_deps=dependencies()
        self.summary=label("F7 checks the map. F5 tests a private snapshot.")
        self.summary.setAccessibleName("Validation and play results")
        h.script.textChanged.connect(self.refresh)
        self.timer=QTimer(h)
        self.timer.timeout.connect(self.refresh)
        self.timer.setInterval(1000)
        self.showing=False

    def require_current_libraries(self):
        if dependencies()!=self.initial_deps:
            raise ValueError("Game files or library settings changed · reopen GPed before Check or Play")

    def location(self):
        h=self.h
        return f"{id(h.documents[h.current])}/{id(h.p)}/{h.script.document().revision()}/{dependencies()}"

    def start(self,playing=None):
        self.serial+=1
        run=Result(self.h,self.serial,playing)
        self.h.documents[self.h.current][run.kind]=run
        self.refresh()
        return run

    def checked(self,run):
        run.closed=True
        self.refresh()
        # Problems also records the completed Check until the next Check.
        self.h.problems.addItem("Recorded · "+run.describe(self.h))

    def failed_draft(self):
        run=self.start()
        run.rev=digest(self.h.script.toPlainText())
        run.end("invalid draft")
        self.checked(run)

    def can_jump(self,serial):
        run=self.h.documents[self.h.current].get("Play")
        return bool(run and run.serial==serial and run.current(self.h))

    def observe(self,run):
        h=self.h
        if h.documents[h.current].get("Play") is not run or run.closed:
            return
        if run.count<2 and (h.run_dir/"linked").is_file():
            run.advance(2)
        if run.count<3 and (h.run_dir/"built").is_file():
            run.advance(3)
        if h.surface.window_id:
            run.advance(4)
        if h.debug.data:
            run.advance(5)
            result=h.debug.data.get("result")
            run.values[4]={0:"live",1:"success",2:"failure"}.get(result,"observed")

    def refresh(self):
        h=self.h
        if h.current<0 or h.current>=len(h.documents):
            return
        doc=h.documents[h.current]
        if "Check" not in doc and "Play" not in doc and not self.showing:
            return
        runs=[doc[key] for key in ("Check","Play") if key in doc]
        self.showing=bool(runs)
        # A changed project or a pending draft is already historical.
        # Recheck files on returning to the tested input and on every jump.
        watch=any(r.base is h.p for r in runs) and not h.script.document().isModified()
        if watch != self.timer.isActive():
            self.timer.start() if watch else self.timer.stop()
        stamp=dependencies() if watch else None
        text="\n".join(run.describe(h,stamp) for run in runs) or "F7 checks the map. F5 tests a private snapshot."
        if text!=self.summary.text():
            self.summary.setText(text)
