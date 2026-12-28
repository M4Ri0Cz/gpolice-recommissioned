import sys, os
from pathlib import Path
assert os.environ.get("GPED_PRIVATE_DISPLAY") == "1", "Use a private Xvfb display"
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"editor"))
from qt_camera_input import *
from qt_views import Input
from PySide6.QtGui import QMouseEvent
from PySide6.QtCore import QEvent,QPoint
app=QApplication(["GPed","-platform","xcb;wayland"])
assert app.platformName()=="xcb"
class View(MapInput,QWidget):
    cancel_input=Input.cancel_input
    def target(self):return 1
    def watch_device(self,*a):pass
    def unfocus(self):pass
    def content(self,p):return True
    def zoom_by(self,p,f):self.factor=f
v=View()
v.resize(400,300)
v.show()
app.processEvents()
moves=[]
v.host=SimpleNamespace(camera=SimpleNamespace(nav=SimpleNamespace(profile="Balanced",drag=lambda *a:moves.append(a)),changed=lambda:None,follow=set()),running=False,process=None,tool="Select",scope="Objects",p={},rapid=SimpleNamespace(owner=None),precision=SimpleNamespace(owner=None))
v.markers=v
v.placement=SimpleNamespace(reviewing=False,active=False)
v.zoom=1
def ev(kind,x,b,mask):
 p=QPoint(x,90)
 g=v.mapToGlobal(p)
 QCursor.setPos(g)
 return QMouseEvent(kind,QPointF(p),QPointF(g),b,mask,Qt.NoModifier)
N=Qt.NoButton
for key in ['plan','front','side','3d']:
 v.view_key=key
 for mode in (['look','drive','pan','strafe','orbit'] if key=='3d' else ['pan2','zoom']):
  for cancel in [False,True]:
   v.cx=v.cz=0
   v.centre=(0,0)
   v.begin(ev(QEvent.MouseButtonPress,60,R,R),mode,None)
   origin=QCursor.pos()
   v.mouseMoveEvent(ev(QEvent.MouseMove,61,N,R))
   assert not app.overrideCursor()
   v.mouseMoveEvent(ev(QEvent.MouseMove,100,N,R))
   assert app.overrideCursor().shape()==Qt.BlankCursor
   if key=='3d':assert moves[-1]==(mode,40,0)
   assert QCursor.pos()==origin and QWidget.mouseGrabber() is v
   # Real motion queued ahead of the acknowledgement remains incremental.
   v.mouseMoveEvent(ev(QEvent.MouseMove,108,N,R))
   if key=='3d':assert moves[-1]==(mode,8,0)
   count=len(moves)
   v.mouseMoveEvent(ev(QEvent.MouseMove,60,N,R))
   assert len(moves)==count and not v._warp_pending
   v.mouseMoveEvent(ev(QEvent.MouseMove,399,N,R))
   assert QCursor.pos()==origin
   if cancel:v.cancel_input()
   else:v.mouseReleaseEvent(ev(QEvent.MouseButtonRelease,200,R,N))
   assert QCursor.pos()==origin and not app.overrideCursor() and QWidget.mouseGrabber() is None
 print(key,'passed')
from qt_cursor import scaled_unlock_required, return_target
assert not scaled_unlock_required(app)
v.move(100,80)
top=v.mapToGlobal(QPoint())
origin=top+QPoint(116,144)
assert return_target(v,origin,False)==origin
if v.devicePixelRatioF()==2:
 assert return_target(v,origin,True)==top+QPoint(58,72)
v.begin(ev(QEvent.MouseButtonPress,60,R,R),"look",None)
v.mouseMoveEvent(ev(QEvent.MouseMove,113,N,R))
v.begin(ev(QEvent.MouseButtonPress,60,L,L|R),"pan",None,True)
v.mouseReleaseEvent(ev(QEvent.MouseButtonRelease,60,L,R))
assert QWidget.mouseGrabber() is v
v.mouseReleaseEvent(ev(QEvent.MouseButtonRelease,60,R,N))
assert QCursor.pos()==v.mapToGlobal(QPoint(60,90)) and QWidget.mouseGrabber() is None
v.begin(ev(QEvent.MouseButtonPress,60,R,R),"look",None)
v.mouseMoveEvent(ev(QEvent.MouseMove,113,N,R))
elsewhere=v.mapToGlobal(QPoint(172,135))
QCursor.setPos(elsewhere)
v.cancel_input(restore=False)
assert QCursor.pos()==elsewhere and QWidget.mouseGrabber() is None and not app.overrideCursor()
print('chord, focus loss and scale guards passed')
