"""Editable overview and pane guides for one uncommitted world revision."""
from copy import deepcopy
from itertools import product

from PySide6.QtCore import Qt, QPointF, QRectF
from PySide6.QtGui import QPainter, QColor, QPen
from PySide6.QtWidgets import QCheckBox, QComboBox, QLineEdit, QSpinBox, QPlainTextEdit, QDialogButtonBox, QWidget

from districts import add_dome, connect
from media import CELL
import orbital
from project import validate, entities
from qt_common import Form, combo, spin, label
from qt_handles import project
from qt_links import Revision, ready
from space_assets import orbital_radius

WALLS = ["North","East","South","West"]


def review(h, space):
    if not ready(h):
        return
    if h.link:
        h.link.reject()
    d = World(h,space)
    h.world_preview = d
    h.redraw(markers_only=True)
    try:
        d.exec()
    finally:
        h.world_preview = None
        h.redraw()
        d.deleteLater()


def owners(k,p):
    """Report retained stock identity separately from its physical destination."""
    items=entities(p)
    items={key:o for key,o in items.items() if key=="player" or key in p["objects"]}
    items.update(p["props"])
    items.update(orbital.scene(k,p))
    result={}
    for key,o in items.items():
        if "sectors" not in p and o.get("kind")=="compound":
            index=o["sector"]
        else:
            index=orbital.sector_at(k,o,p)
        result[key]="outside" if index is None else f"S{index+1}"
    return result


def geometry(space,r):
    if space:
        return tuple(r[a] for a in "xyz"),(r["radius"],)*3
    size=(CELL*r["columns"]//2,r["ceiling"]//2,CELL*r["rows"]//2)
    return (r["x"]+size[0],size[1],r["z"]+size[2]),size


class Overview(QWidget):
    def __init__(self,d):
        super().__init__()
        self.d=d
        self.setMinimumSize(230,176)
        self.setAccessibleName("World plan · drag the square or use the numeric fields")
        self.grip=self.drag=None

    def paintEvent(self,event):
        d=self.d
        self.grip=None
        with QPainter(self) as p:
            p.fillRect(self.rect(),QColor("#142236"))
            if not d.rows:
                return
            boxes=[geometry(d.space,r) for r in d.rows]
            bounds=[]
            for i in (0,2):
                low=min(c[i]-s[i]*2 for c,s in boxes)
                high=max(c[i]+s[i]*2 for c,s in boxes)
                bounds.append(((low+high)/2,high-low))
            self.scale=min((self.width()-30)/bounds[0][1],(self.height()-26)/bounds[1][1])
            def xy(x,z):
                return QPointF(self.width()/2+(x-bounds[0][0])*self.scale,
                               self.height()/2-(z-bounds[1][0])*self.scale)
            for i,((x,y,z),(w,h,l)) in enumerate(boxes):
                ink=QColor("#ffcf73" if i==d.active else "#99c4e8")
                p.setPen(QPen(ink,2 if i==d.active else 1))
                rect=QRectF(xy(x-w,z+l),xy(x+w,z-l))
                p.drawRect(rect)
                p.drawText(rect,Qt.AlignCenter,("S" if d.space else "D")+str(i+1))
                if d.space:
                    p.setPen(QPen(ink,1,Qt.DashLine))
                    radius=orbital_radius(w)*self.scale
                    p.drawEllipse(xy(x,z),radius,radius)
                if i==d.active and d.resizable():
                    self.grip=rect.topRight()
                    p.fillRect(QRectF(self.grip-QPointF(5,5),self.grip+QPointF(5,5)),ink)
            for a,b in d.pairs:
                p.setPen(QPen(QColor("#7af2cc"),2))
                p.drawLine(xy(a[0],a[2]),xy(b[0],b[2]))
                p.drawEllipse(xy(a[0],a[2]),4,4)

    def event(self,e):
        from PySide6.QtCore import QEvent
        if e.type() in (QEvent.WindowDeactivate, QEvent.UngrabMouse, QEvent.Hide):
            self.drag=None
        return super().event(e)

    def mousePressEvent(self,e):
        self.drag=None
        if e.button()==Qt.LeftButton and self.grip and (e.position()-self.grip).manhattanLength()<16:
            self.drag=(e.position(),self.scale,[w.value() for w in self.d.dimensions])

    def mouseReleaseEvent(self,e):
        drag,self.drag=self.drag,None
        if not drag or e.button()!=Qt.LeftButton or not self.rect().contains(e.position().toPoint()):
            return
        start,scale,values=drag
        delta=(e.position()-start)/scale
        if self.d.space:
            self.d.dimensions[0].setValue(round(values[0]+(delta.x()-delta.y())/2))
        else:
            for widget,value,amount in zip(self.d.dimensions,values,(delta.x(),-delta.y())):
                widget.setValue(value+round(amount/CELL))


class World(Form):
    def __init__(self,h,space):
        super().__init__(h,"Orbital sectors" if space else "Domes and gates",660,800)
        self.h,self.space,self.guard=h,space,Revision(h)
        self.loading=True
        self.rows,self.pairs=[],[]
        self.overview=self.add("",Overview(self))
        self.tip=self.add("",label("Drag the square to resize the proposal. Dashed circle = flight sphere."
                                   if space else "Drag the square to size a new dome in blocks. Green line = paired gates."))
        if space:
            self.original=orbital.layout(h.k,h.p)
            self.before=owners(h.k,h.p)
            self.donors=list(orbital.sky_kits())
            self.choice=self.add("Sector",combo([f"S{i+1}" for i in range(len(self.original))]+["New sector…"]))
            self.coords={a:self.add(a.upper(),spin(0)) for a in "xyz"}
            self.size=self.add("Linked half-extent",spin(100000,1,8388607))
            self.dimensions=[self.size]
            names=[f"{key} · {k.route.title}" for key,k in orbital.sky_kits().items()]
            self.sky=self.add("Background",combo(names))
            self.stars=self.add("Stars",combo(names))
            self.remove=self.add("",QCheckBox("Remove sector"))
            self.choice.currentIndexChanged.connect(self.populate)
            self.populate(0)
        else:
            n=len(h.regions)
            self.mode=self.add("Action",combo(["Add dome"]+(["Connect domes"] if n>1 else [])))
            self.wall=self.add("Wall",combo(WALLS,1))
            self.name=self.add("Name",QLineEdit(f"Dome {n+1}"))
            self.dimensions=[self.add(title,spin(6,3,32)) for title in ("Columns","Rows")]
            self.block=self.add("Initial block",spin(0,0,h.k.block_count-1))
            self.ceiling=self.add("Ceiling",spin(196608,8192,500000,2048))
            self.dest=self.add("Destination",combo([f"Dome {i+1}" for i in range(n)],(h.region_id+1)%n))
            self.alt=self.add("Altitude",spin(10240,0,196608,2048))
            self.width_code=self.add("Width code",spin(1,0,127))
        self.details=self.add("Review",QPlainTextEdit())
        self.details.setReadOnly(True)
        self.details.setMinimumHeight(110)
        self.status=self.add("",label(""))
        self.ok=self.buttons.button(QDialogButtonBox.Ok)
        self.ok.setText("Apply")
        for w in vars(self).copy().values():
            if space and w is self.choice:
                continue
            if isinstance(w,(QCheckBox,QLineEdit)):
                (w.toggled if isinstance(w,QCheckBox) else w.textChanged).connect(self.preview)
            elif isinstance(w,QSpinBox) and w not in self.dimensions:
                w.valueChanged.connect(self.preview)
            elif isinstance(w,QComboBox):
                w.currentIndexChanged.connect(self.preview)
        for w in self.dimensions+list(getattr(self,"coords",{}).values()):
            w.valueChanged.connect(self.preview)
        self.loading=False
        self.preview()

    def resizable(self):
        return not self.remove.isChecked() if self.space else not self.mode.currentIndex()

    def populate(self,i):
        loading,self.loading=self.loading,True
        exists=i<len(self.original)
        r=self.original[i] if exists else dict(self.original[0],**{a:self.h.scene["player"][a] for a in "xyz"},radius=100000)
        for a,w in self.coords.items():
            w.setValue(r[a])
        self.size.setValue(r["radius"])
        self.sky.setCurrentIndex(self.donors.index(r["background"]))
        self.stars.setCurrentIndex(self.donors.index(r["stars"]))
        self.remove.setChecked(False)
        self.remove.setEnabled(exists and len(self.original)>1)
        self.loading=loading
        self.preview()

    def orbital(self,p,report):
        i=self.choice.currentIndex()
        self.rows=p["sectors"]=deepcopy(self.original)
        self.active=i
        if self.remove.isChecked():
            del self.rows[i]
            self.active=-1
        else:
            s=dict(source=self.original[i]["source"] if i<len(self.original) else None,
                   radius=self.size.value(),background=self.donors[self.sky.currentIndex()],
                   stars=self.donors[self.stars.currentIndex()],**{a:w.value() for a,w in self.coords.items()})
            self.rows[i:i+1]=[s]
            report.append(f"S{i+1} · source {s['source']} · flight radius {orbital_radius(s['radius'])} · XYZ ±{s['radius']}")
        after=owners(self.h.k,p)
        report.append(f"{len(self.rows)} sectors · {len(after)} placements · last lattice match wins")
        for key in sorted(self.before.keys()|after.keys()):
            report.append(f"{key} · {self.before.get(key,'absent')} → {after.get(key,'removed')}")
        for key in p.get("orbitals",{}):
            if key not in after and set(p["orbitals"][key]).intersection("xyz"):
                raise ValueError(f"{key} would be stranded · retain or reposition it first")
        for key,value in after.items():
            if value=="outside":
                raise ValueError(f"{key} lies outside the proposed flight spheres")

    def city(self,p,report):
        h=self.h
        src,wall=h.region_id,self.wall.currentIndex()
        adding=self.resizable()
        for widget in (self.name,*self.dimensions,self.block,self.ceiling):
            widget.setEnabled(adding)
        for widget in (self.dest,self.alt,self.width_code):
            widget.setEnabled(not adding)
        if adding:
            self.active=len(h.regions)
            add_dome(p,h.k,self.name.text(),*(w.value() for w in self.dimensions),
                     self.block.value(),self.ceiling.value(),src,wall)
        else:
            self.active=self.dest.currentIndex()
            connect(p,h.k,src,self.active,wall,self.alt.value(),self.width_code.value())
            for a,b in ((src,self.active),(self.active,src)):
                portals=p["districts"][a]["portals"]
                start,end=portals[-1]
                self.pairs.append((start,end))
                report.append(f"D{a+1} → D{b+1} · {a}/gate/{len(portals)-1} · {WALLS[start[5]//16384]} · XYZ/code/owner/yaw {start} → {end}")
        self.rows=p["districts"]
        count=sum(d["columns"]*d["rows"] for d in self.rows)
        report.append(f"{len(self.rows)}/32 domes · {count}/2048 cells · source D{src+1}")
        for i,r in enumerate(self.rows):
            report.append(f"D{i+1} · kit {r['kit']} · X {r['x']}…{r['x']+CELL*r['columns']} · Z {r['z']}…{r['z']+CELL*r['rows']} · ceiling {r['ceiling']} · {len(r['portals'])}/48 gates")

    def preview(self):
        if self.loading:
            return
        self.candidate=None
        self.rows,self.pairs=[],[]
        self.active=-1
        report=[]
        try:
            p=deepcopy(self.guard.base)
            (self.orbital if self.space else self.city)(p,report)
            validate(p)
            for layer in (["Terrain","Gates"] if self.pairs else ["Terrain"]):
                if self.h.locked[layer]:
                    raise ValueError("Unlock "+layer+" before changing the world")
            if not self.guard.current():
                raise ValueError("Stale preview · reopen the form")
            if p==self.guard.base:
                raise ValueError("No changes")
            self.candidate=p
            self.status.setText("Valid proposal · review ownership before Apply")
        except (ValueError,KeyError,IndexError,OSError) as exc:
            self.status.setText(str(exc))
        self.ok.setEnabled(self.candidate is not None)
        self.details.setPlainText("\n".join(report))
        self.overview.update()
        if self.h.world_preview is self:
            self.h.redraw(markers_only=True)

    def accept(self):
        if not self.candidate:
            return
        try:
            name="Edit sectors" if self.space else "Connect domes" if self.pairs else "Add dome"
            self.guard.publish(self.candidate,name,self.h.region_id)
            if name=="Add dome":
                self.h.regions_box.setCurrentIndex(self.active)
        except (ValueError,OSError,KeyError) as exc:
            self.status.setText(str(exc))
            return
        super().accept()

    def overlay(self,v,p):
        p.save()
        for i,r in enumerate(self.rows):
            if i!=self.active and not self.space and i!=self.h.region_id:
                continue
            c,size=geometry(self.space,r)
            ink=QColor("#ffcf73" if i==self.active else "#99c4e8")
            p.setPen(QPen(ink,2))
            corners={s:project(v,[x+n*d for x,n,d in zip(c,s,size)]) for s in product((-1,1),repeat=3)}
            for s,q in corners.items():
                for j in range(3):
                    other=corners[s[:j]+(1,)+s[j+1:]]
                    if s[j]<0 and q is not None and other is not None:
                        p.drawLine(q,other)
            mid=project(v,c)
            if mid is not None:
                p.drawText(mid,("S" if self.space else "D")+str(i+1))
                if self.space and v.view_key!="3d":
                    radius=orbital_radius(r["radius"])*v.zoom
                    p.setPen(QPen(ink,1,Qt.DashLine))
                    p.drawEllipse(mid,radius,radius)
        for start,end in self.pairs:
            a,b=project(v,start[:3]),project(v,end[:3])
            if a is not None and b is not None:
                p.setPen(QPen(QColor("#7af2cc"),2))
                p.drawLine(a,b)
                p.drawText(a,WALLS[start[5]//16384]+f" · code {start[3]}")
        p.restore()
