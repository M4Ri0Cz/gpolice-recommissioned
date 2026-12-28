"""One private GL context per active City browser. One line in flight at a time."""
import base64
from collections import OrderedDict
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import sys
import tempfile

from PySide6.QtCore import QProcess, QTimer, Qt, QSize, QEvent, QObject, QRect
from PySide6.QtGui import QPixmap, QColor, QPen
from PySide6.QtWidgets import QListWidget, QListView, QStyledItemDelegate, QStyle


def render():
    from types import SimpleNamespace
    from PySide6.QtCore import QBuffer, QIODevice
    from PySide6.QtWidgets import QApplication
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from qt_views import ModelPreview
    from block_link import preview
    from construction import fresh, snapshot
    from block_library import digest, library

    os.environ["QT_SCALE_FACTOR"]="1"
    app = QApplication(["GPed images"])
    view = ModelPreview(SimpleNamespace(notice=lambda *_: None), lambda *_: None)
    view.setFixedSize(224, 176)
    for line in sys.stdin:
        try:
            ref, turn, overhead, fingerprint = json.loads(line)
            if digest(library(ref.split('/')[0])) != fingerprint:
                raise ValueError("Library changed · reopen GPed")
            view.yaw, view.pitch = (0., -math.pi/2) if overhead else (-.72, -.52)
            view.set_blocks([(preview(snapshot(fresh(ref))), turn, (0,0,0))])
            image = view.grabFramebuffer()
            buf = QBuffer()
            buf.open(QIODevice.WriteOnly)
            if (image.isNull() or view.failure or not view.subject or not view.gpu
                    or not image.save(buf, "PNG")):
                raise ValueError("3D unavailable · check the source or renderer")
            print(base64.b64encode(buf.data().data()).decode(), flush=True)
        except Exception as exc:
            print("!" + str(exc).replace("\n", " ")[:180], flush=True)
    view.cleanup()


if __name__ == "__main__":
    render()
    sys.exit()


class Cards(QStyledItemDelegate):
    def sizeHint(self,option,index):
        return self.parent().gridSize()

    def paint(self, painter, option, index):
        g = self.parent()
        ui = g.ui
        theme = ui.h.theme
        active = bool(option.state & QStyle.State_Selected)
        hover = bool(option.state & QStyle.State_MouseOver)
        painter.save()
        r = option.rect.adjusted(2, 2, -2, -2)
        painter.setClipRect(r)
        painter.fillRect(r, QColor(theme.checked if active else theme.field))
        compact = g.compact
        h = option.fontMetrics.height()
        target = QRect(r.left()+3,r.top()+3, g.side if compact else r.width()-6,
                       r.height()-6 if compact else r.height()-h*3-12)
        ref, turn, level = index.data(Qt.UserRole)
        request = g.request(index)
        image = g.memory.get(request)
        if image:
            size = image.size().scaled(target.size(), Qt.KeepAspectRatio)
            bounds = QRect(target.topLeft(),size)
            bounds.moveCenter(target.center())
            painter.setRenderHint(painter.RenderHint.SmoothPixmapTransform)
            painter.drawPixmap(bounds, image)
        else:
            painter.setPen(QColor(theme.status))
            state = g.failures.get(request, "Loading…" if request else "—")
            painter.drawText(target, Qt.AlignCenter, state)
        painter.setPen(QColor(theme.checked_text if active else theme.text))
        text = r.adjusted(g.side+10 if compact else 5,0,-5,0)
        text.setTop(r.center().y()-h if compact else target.bottom()+3)
        text.setHeight(h if compact else h*2+3)
        align = Qt.AlignLeft if compact else Qt.AlignHCenter
        style=align|Qt.AlignVCenter|Qt.TextWordWrap
        name=index.data()
        if compact or option.fontMetrics.boundingRect(text,style,name).height()>text.height()+2:
            name=option.fontMetrics.elidedText(name,Qt.ElideRight,text.width())
        painter.drawText(text,style,name)
        text.translate(0,text.height())
        text.setHeight(h)
        painter.setPen(QColor(theme.checked_text if active else theme.status))
        meta = ref + (f" ×{index.data(Qt.UserRole+1)}" if index.data(Qt.UserRole+1)>1 else "")
        if turn or level:meta+=f"  {turn*90}° {level:+d}"
        painter.drawText(text,align|Qt.AlignVCenter,option.fontMetrics.elidedText(meta,Qt.ElideRight,text.width()))
        if ref in ui.starred:
            painter.setPen(QColor(theme.warning))
            painter.drawText(target,Qt.AlignRight|Qt.AlignTop,"★")
        painter.setPen(QPen(QColor(theme.active_accent if active else theme.hover_border if hover else theme.rule),2 if active else 1))
        painter.drawRect(r.adjusted(1,1,-1,-1))
        if option.state & QStyle.State_HasFocus:
            painter.setPen(QPen(QColor(theme.focus),1,Qt.DotLine))
            painter.drawRect(r.adjusted(4,4,-4,-4))
        painter.restore()


class Gallery(QListWidget):
    def __init__(self, ui):
        super().__init__()
        self.ui = ui
        self.setAccessibleName("City designs · arrows preview, drag to Plan")
        self.setViewMode(QListView.IconMode)
        self.setMovement(QListView.Static)
        self.setResizeMode(QListView.Adjust)
        self.setVerticalScrollMode(QListView.ScrollPerPixel)
        self.setMouseTracking(True)
        self.setDragEnabled(True)
        self.setUniformItemSizes(True)
        self.setItemDelegate(Cards(self))
        self.setMinimumSize(110,100)
        self.side, self.compact = 125, False
        self.memory = OrderedDict()
        self.failures = {}
        self.task = None
        self.ticket = 0
        self.proc = None
        self.disk=None
        self.folder = Path(os.getenv("XDG_CACHE_HOME",Path.home()/".cache"))/"gped/city-views-v1"
        self.pulse = QTimer(self)
        self.pulse.setSingleShot(True)
        self.pulse.timeout.connect(self.fetch)
        self.watch = QTimer(self)
        self.watch.setSingleShot(True)
        self.watch.timeout.connect(self.timeout)
        self.verticalScrollBar().valueChanged.connect(self.schedule)
        self.currentRowChanged.connect(self.choose)
        self.itemActivated.connect(lambda *_:ui.h.invoke(ui.apply))
        self.reflow()

    def choose(self, n):
        if n>=0:
            item=self.ui.tree.topLevelItem(n)
            if item and item.data(0,Qt.UserRole)[0]!=self.item(n).data(Qt.UserRole)[0]:
                for j in range(item.childCount()):
                    if item.child(j).data(0,Qt.UserRole)[0]==self.item(n).data(Qt.UserRole)[0]:
                        item=item.child(j)
                        break
            if item:self.ui.tree.setCurrentItem(item)

    def startDrag(self, actions):
        self.ui.h.invoke(self.ui.tree.drag_block)

    def reflow(self):
        w = max(100,self.viewport().width()-3)
        h = self.fontMetrics().height()
        self.setGridSize(QSize(w if self.compact else w//max(1,w//self.side),
                               max(2*h+12,self.side//2) if self.compact else int(self.side*.69)+3*h+12))
        self.schedule()

    def resizeEvent(self, event):
        super().resizeEvent(event)
        if hasattr(self, "pulse"):
            self.reflow()
            if self.currentItem():self.scrollToItem(self.currentItem())

    def showEvent(self, event):
        super().showEvent(event)
        self.schedule()

    def schedule(self,*_):
        self.pulse.start(25)

    def request(self,index):
        ref,t,_=index.data(Qt.UserRole)
        if ref=="Flat/0":return (ref,t,self.ui.display.currentIndex()==1,self.ui.index.city.flat,"flat")
        row=self.ui.index.rows.get(ref)
        if not row or not row[2] or self.ui.scale.currentIndex():return None
        return (ref,t,self.ui.display.currentIndex()==1,self.ui.index.fingerprints[ref.split('/')[0]],row[0])

    def path(self, request):
        return self.folder/(sha256(json.dumps(request).encode()).hexdigest()+".png")

    def fetch(self):
        if self.task or not self.isVisible() or not self.count() or self.ui.scale.currentIndex():return
        visible=self.viewport().rect()
        near=visible.adjusted(0,-self.gridSize().height(),0,self.gridSize().height())
        needed=[]
        for n in range(self.count()):
            idx=self.model().index(n,0)
            rect=self.visualRect(idx)
            if not near.intersects(rect):continue
            request=self.request(idx)
            if request in self.memory:
                self.memory.move_to_end(request)
            elif request and request not in self.failures:
                needed.append((not visible.intersects(rect),n!=self.currentRow(),n,request))
        for _,_,_,request in sorted(needed)[:5]:
            path=self.path(request)
            pix=QPixmap()
            try:
                if path.is_file() and path.stat().st_size<512*1024 and pix.loadFromData(path.read_bytes(),"PNG"):
                    self.remember(request,pix)
                    continue
            except OSError:
                pass
            if self.proc is None:
                self.proc=QProcess(self)
                self.proc.readyReadStandardOutput.connect(self.receive)
                self.proc.errorOccurred.connect(self.failed)
                self.proc.setStandardErrorFile(QProcess.nullDevice())
            if self.proc.state()==QProcess.NotRunning:
                self.proc.start(sys.executable,["-B",str(Path(__file__).resolve())])
            self.task=(self.ticket,request)
            self.proc.write((json.dumps(request[:4])+"\n").encode())
            self.watch.start(15000)
            return
        if needed:self.schedule()

    def timeout(self):
        if self.proc:self.proc.kill()
        self.failed()

    def failed(self,*_):
        self.watch.stop()
        if self.task:
            self.failures[self.task[1]]="Unavailable"
            self.task=None
            self.viewport().update()
            self.schedule()

    def remember(self,key,pix):
        self.memory[key]=pix
        while len(self.memory)>160:self.memory.popitem(last=False)
        self.viewport().update()

    def receive(self):
        if not self.proc or not self.proc.canReadLine():return
        line=self.proc.readLine().data().strip()
        self.watch.stop()
        if not self.task:return
        ticket,key=self.task
        self.task=None
        if ticket==self.ticket and self.isVisible():
            pix=QPixmap()
            try:raw=b"" if line.startswith(b"!") else base64.b64decode(line,validate=True)
            except ValueError:raw=b""
            if raw and pix.loadFromData(raw,"PNG"):
                self.remember(key,pix)
                try:
                    self.folder.mkdir(parents=True,exist_ok=True)
                    with tempfile.NamedTemporaryFile(dir=self.folder,delete=False) as tmp:
                        tmp.write(raw)
                    os.replace(tmp.name,self.path(key))
                    # Limit to 512 preview files, each at most 224 x 176 on a 1x display.
                    if self.disk is None:
                        entries=sorted(self.folder.glob("*.png"),key=lambda p:p.stat().st_mtime)
                        self.disk=OrderedDict.fromkeys(entries)
                    self.disk[self.path(key)]=None
                    while len(self.disk)>512:self.disk.popitem(last=False)[0].unlink(missing_ok=True)
                except OSError:
                    pass
            else:
                self.failures[key]="Unavailable"
                self.setToolTip("Preview unavailable · switch to Technical, then retry with Reset filters")
                self.viewport().update()
        self.pulse.start(0)

    def stop(self):
        self.ticket+=1
        self.disk=None
        self.pulse.stop()
        self.watch.stop()
        self.task=None
        if self.proc and self.proc.state()!=QProcess.NotRunning:
            self.proc.kill()
            self.proc.waitForFinished(500)
