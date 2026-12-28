"""Project stills, non-destructive conversion review and scoped face assignment."""
from threading import Lock
from pathlib import Path
from PySide6.QtCore import Qt, Signal, QThreadPool, QTimer
from PySide6.QtGui import QImage, QPixmap, QColor, QPainter, QBrush
from PySide6.QtWidgets import (QDialog, QDialogButtonBox, QCheckBox, QLabel, QLineEdit,
                               QFileDialog,QVBoxLayout,QScrollArea,QPlainTextEdit,QProgressBar)
from qt_common import label,button,row,combo,spin,Form,scroll
from project_storage import digest,require,read,local
import players,paint,stills

_conversion = Lock()

FILTER = "Still images (*.png *.jpg *.jpeg *.bmp *.tga *.PNG *.JPG *.JPEG *.BMP *.TGA);;All files (*)"


def image(w,h,data):
    return QImage(data,w,h,w*4,QImage.Format_RGBA8888).copy()


class Comparison(QLabel):
    def __init__(self):
        super().__init__()
        self.setAlignment(Qt.AlignCenter)
        tile=QPixmap(24,24)
        tile.fill(QColor("#43474c"))
        painter=QPainter(tile)
        painter.fillRect(0,0,12,12,QColor("#62666b"))
        painter.fillRect(12,12,12,12,QColor("#62666b"))
        painter.end()
        palette=self.palette()
        palette.setBrush(self.backgroundRole(),QBrush(tile))
        self.setPalette(palette)
        self.setAutoFillBackground(True)
        self.area=QScrollArea()
        self.area.setWidget(self)
        self.area.setAlignment(Qt.AlignCenter)
        self.area.setMinimumSize(140,155)
        self.data=None

    def zoom(self,level):
        if self.data is None:return
        # Paint enlarged pixels on demand, without allocating an enlarged bitmap.
        size=self.data.size()*(2**(level-1)) if level else self.data.size().scaled(self.area.viewport().size(),Qt.KeepAspectRatio)
        self.resize(size)
        self.update()

    def paintEvent(self,event):
        if self.data is not None:
            painter=QPainter(self)
            painter.drawImage(self.rect(),self.data)
            painter.end()


class Review(QDialog):
    done_work=Signal(int,object)

    def __init__(self,panel,path,key=None):
        super().__init__(panel.h)
        self.panel,self.path,self.key=panel,Path(path),key
        self.folder=panel.folder
        self.before=self.folder.raw
        self.mapping=panel.h.p
        self.revisions=dict(panel.revisions())
        self.missions={m["path"]:digest(read(local(self.folder.root,m["path"]),8<<20)) for m in self.folder.doc["missions"]}
        self.version=0
        self.result=None
        idx=self.folder.scan()
        self.affected=panel.uses_text(key) if key else ''
        item=idx.entries[key] if key else {}
        meta=item.get("meta",{})
        cfg=meta.get("settings",{})
        if not cfg.get("stills"):cfg=stills.DEFAULT
        self.setWindowTitle("Reimport project texture" if key else "Import project texture")
        self.resize(min(870,self.screen().availableGeometry().width()-40),min(680,self.screen().availableGeometry().height()-40))
        layout=QVBoxLayout(self)
        self.name=QLineEdit(item.get("path","Textures/Shared/"+path.name))
        self.name.setReadOnly(bool(key))
        layout.addWidget(row(label("Destination"),self.name))
        self.credit=QLineEdit(meta.get("credits",""))
        self.credit.setPlaceholderText("Author and licence (optional)")
        layout.addWidget(self.credit)
        self.target=combo(stills.TARGETS,list(stills.TARGETS).index(cfg["target"]))
        self.width=spin(cfg["width"],0,2048)
        self.height=spin(cfg["height"],0,2048)
        for box in (self.width,self.height):box.setSpecialValueText("Original")
        self.proportional=QCheckBox("Keep aspect")
        self.proportional.setChecked(not cfg["width"])
        self.source_size=None
        layout.addWidget(row(label("Target"),self.target,label("Width"),self.width,label("Height"),self.height,self.proportional))
        self.colours=combo(("16","256"),int(cfg["colours"]==256))
        self.dither=QCheckBox("Dither")
        self.dither.setChecked(cfg["dither"])
        self.threshold=spin(cfg["threshold"],0,255)
        self.threshold.setSpecialValueText("Keep alpha")
        self.scale=combo(("Fit","1×","2×","4×","8×","16×"))
        layout.addWidget(row(label("Colours"),self.colours,self.dither,label("Alpha threshold"),self.threshold,label("Zoom"),self.scale))
        self.source,self.output=Comparison(),Comparison()
        self.source.area.setAccessibleName("Original artwork")
        self.output.area.setAccessibleName("Converted artwork")
        layout.addWidget(row(label("Original"),label("Converted · before in-game lighting")))
        layout.addWidget(row(self.source.area,self.output.area),1)
        self.summary=label("")
        layout.addWidget(self.summary)
        self.impact=QPlainTextEdit()
        self.impact.setReadOnly(True)
        self.impact.setMaximumHeight(84)
        layout.addWidget(self.impact)
        self.progress=QProgressBar()
        self.progress.setRange(0,0)
        self.progress.setFixedHeight(6)
        layout.addWidget(self.progress)
        buttons=QDialogButtonBox(QDialogButtonBox.Cancel)
        self.commit=buttons.addButton("Replace shared source" if key else "Import",QDialogButtonBox.AcceptRole)
        buttons.accepted.connect(self.accept)
        buttons.rejected.connect(self.reject)
        layout.addWidget(buttons)
        self.timer=QTimer(self)
        self.timer.setSingleShot(True)
        self.timer.timeout.connect(self.start)
        self.done_work.connect(self.finished_work)
        self.scale.currentIndexChanged.connect(self.zoom)
        self.width.valueChanged.connect(lambda:self.changed(0))
        self.height.valueChanged.connect(lambda:self.changed(1))
        for signal in (self.target.currentIndexChanged,self.dither.toggled,self.colours.currentIndexChanged,
                       self.threshold.valueChanged,self.proportional.toggled):
            signal.connect(lambda *_: self.changed(0))
        self.name.textChanged.connect(self.describe)
        self.changed(0)

    def zoom(self,*_):
        for side in (self.source,self.output):
            side.zoom(self.scale.currentIndex())

    def resizeEvent(self,event):
        super().resizeEvent(event)
        if hasattr(self,"scale"):QTimer.singleShot(0,self.zoom)

    def changed(self,axis):
        self.version+=1
        self.result=None
        self.output.data=None
        self.output.update()
        self.commit.setEnabled(False)
        self.progress.show()
        self.impact.clear()
        self.summary.setText("Inspecting the source and checking player limits…")
        for w in (self.colours,self.dither):w.setEnabled(self.target.currentText()=="Classic")
        if self.proportional.isChecked() and self.source_size:
            box=(self.height,self.width)[axis]
            v=(self.width,self.height)[axis].value()
            box.blockSignals(True)
            box.setValue(max(1,round(v*self.source_size[1-axis]/self.source_size[axis])) if v else 0)
            box.blockSignals(False)
        self.timer.start(160)

    def start(self):
        serial=self.version
        classic=self.target.currentText()=="Classic"
        cfg=dict(stills=1,target=self.target.currentText(),width=self.width.value(),height=self.height.value(),
                 colours=int(self.colours.currentText()) if classic else 256,
                 dither=classic and self.dither.isChecked(),threshold=self.threshold.value())
        root=self.folder.root
        def work():
            # At most one large decoder working set, even after cancelling a dialog.
            with _conversion:
                if serial==self.version:
                    review()
        def review():
            dims=None
            try:
                require(players.probe("custom").stills==1,"Update GPed and the Custom Player for stills 1")
                raw=read(self.path,stills.LIMIT)
                dims=stills.inspect(raw)[2:4]
                info=stills.preflight(raw,cfg,root)
                if serial!=self.version:return
                budget=paint.check_budget(self.mapping,cfg["target"],*info[4:6],self.key)
                if self.key:
                    paint.replacement_budget(self.folder,self.revisions,self.key,len(raw),cfg,*info[4:6])
                if serial!=self.version:return
                info,src,t=stills.convert(raw,cfg,root)
                if serial!=self.version:return
                stills.remember(raw,cfg,t)
                if self.key:
                    paint.validate_replacement(self.folder,self.revisions,self.key,raw,cfg)
                result=(raw,cfg,info,src,t,budget)
            except Exception as exc:
                result=exc
            try:self.done_work.emit(serial,(dims,result))
            except RuntimeError:pass
        QThreadPool.globalInstance().start(work)

    def finished_work(self,serial,payload):
        if serial!=self.version:return
        self.progress.hide()
        self.source_size,result=payload
        if isinstance(result,Exception):
            self.summary.setText(str(result))
            return
        self.result=result
        raw,cfg,(fmt,mode,w,h,a,b,work),src,t,(slots,materials)=result
        self.source.data=image(w,h,src.tobytes())
        self.output.data=image(*t.pixels[:3])
        self.zoom()
        loss=(f'{cfg["colours"]} colours · RGB6' if t.palette else "RGBA8")
        alpha="opaque" if src.getextrema()[3][0]==255 else "alpha"
        self.summary.setText(f"{fmt} {mode} · {w} × {h} {alpha} · {len(raw):,} B → {a} × {b} · {loss} · "
             f"{len(t.bitmap)+len(t.palette)+32:,} B records · {a*b*4:,} B RGBA before mipmaps · "
             f"{work/(1<<20):.1f} MiB work · {slots} free IDs · {materials} free materials. "
             "Flight uses cut-outs and the graphics filter. " + ("Threshold discards partial alpha." if cfg["threshold"] else ""))
        self.describe()

    def describe(self,*_):
        if not self.result:return
        from project_storage import name_key
        from portable import source_name
        try:
            path=source_name(self.name.text())
            require(path.startswith("Textures/") or self.key,"Choose a path in Textures/")
            others=[i for k,i in self.folder.index.entries.items() if k!=self.key]
            require(all(name_key(i["path"])!=name_key(path) for i in others) and
                    (self.key or not local(self.folder.root,path).exists()),"Name in use · rename or Reimport the existing texture")
            same=[i["path"] for i in others if i["meta"]["sha256"]==digest(self.result[0])]
            text=self.affected if self.key else "New independent texture · no assignments"
            if same:text+="\nSame bytes · "+", ".join(same)
            self.impact.setPlainText(text)
            self.commit.setEnabled(True)
        except Exception as e:
            self.commit.setEnabled(False)
            self.impact.setPlainText(str(e))

    def done(self,code):
        self.timer.stop()
        self.version+=1
        super().done(code)

    def publish(self):
        require(players.probe("custom").stills==1,"Update GPed and the Custom Player for stills 1")
        require(self.commit.isEnabled() and self.result and self.folder is self.panel.folder and
                self.folder.raw==self.before and self.panel.h.p is self.mapping,"Project changed · inspect again")
        require(all(digest(read(local(self.folder.root,name),8<<20))==value for name,value in self.missions.items()),
                "A dependent mission changed during review · reopen and inspect uses")
        raw,cfg,*_=self.result
        if self.proportional.isChecked() and cfg["width"]:
            w,h=self.source_size
            require(abs(cfg["height"]*w-cfg["width"]*h)<=max(w,h),"Locked proportions exceed the target · choose a smaller size")
        path=self.name.text()
        before=paint.snapshot_asset(self.folder,path)
        key=self.folder.resource("relink" if self.key else "add",self.key,name=path,kind="Textures",
            settings=cfg,source=self.path,credits=self.credit.text(),approved=digest(raw))
        self.folder.texture_edit=(key,before,paint.snapshot_asset(self.folder,path),False)
        self.panel.art_changed(key)


def assign(host,owner,face):
    panel=host.projects
    folder=panel.folder
    require(folder and host.p["version"]>=2,"Save a copy as project first")
    revision=host.p,folder.raw
    obj=host.p["props"][owner]
    index=folder.scan()
    items=[(k,s["path"]) for k,s in index.entries.items() if k not in index.errors and "stills" in s["meta"]["settings"]]
    prior=obj.get("paint",{}).get(str(face))
    require(items or prior,"Use Window → Assets → Project textures to import a still first")
    mat=paint.faces(obj["asset"])[face][1]
    dlg=Form(host,"Assign project texture",640,565)
    dlg.add("Surface",label(f'{owner} · {obj["asset"]} · polygon {face} · material {mat}'))
    items.append((None,"Restore original mapping"))
    chosen=prior[0] if prior else (panel.selected_source() if panel.sources.currentRow()>=0 else None)
    selected=next((i for i,(key,_) in enumerate(items) if chosen and key==chosen),0)
    tex=dlg.add("Texture",combo([n for _,n in items],selected))
    scope=dlg.add("Apply to",combo(("This polygon","This material on this object","All textured faces on this object",
                  "This material on selected scenery","This material on all placed scenery")))
    current=prior or [None,0,0,0,100,0,0]
    turn=combo(("0°","90°","180°","270°"),current[1])
    fx,fy=QCheckBox("Flip U"),QCheckBox("Flip V")
    fx.setChecked(bool(current[2]))
    fy.setChecked(bool(current[3]))
    fit=QCheckBox("Fit full image")
    fit.setChecked(len(current)==8 and bool(current[7]))
    dlg.add("Orientation",row(turn,fx,fy,fit))
    scale=spin(current[4],1,800)
    x,y=[spin(v,-800,800) for v in current[5:7]]
    dlg.add("Mapping (%)",row(label("Tile"),scale,label("U"),x,label("V"),y))
    def reset():
        turn.setCurrentIndex(0)
        fit.setChecked(False)
        fx.setChecked(False)
        fy.setChecked(False)
        scale.setValue(100)
        x.setValue(0)
        y.setValue(0)
    dlg.add("",button("Reset transform",reset))
    summary=dlg.add("Affected faces",QPlainTextEdit())
    summary.setReadOnly(True)
    summary.setMaximumHeight(95)
    preview=Comparison()
    dlg.add("UV extent",preview.area)
    def choices():
        targets=paint.scope(host.p,owner,face,scope.currentIndex(),host.selection)
        key=items[tex.currentIndex()][0]
        return targets, [key,turn.currentIndex(),int(fx.isChecked()),int(fy.isChecked()),scale.value(),x.value(),y.value(),int(fit.isChecked())] if key else None
    all_uses=paint.scope(host.p,owner,face,4)
    def update(*_):
        try:
            render()
        except (OSError,ValueError,KeyError) as exc:
            dlg.buttons.button(QDialogButtonBox.Ok).setEnabled(False)
            summary.setPlainText(str(exc))
            preview.data=None
            preview.update()
    def render():
        targets,b=choices()
        summary.setPlainText(f"{len(targets)} polygons · original material also occurs on {len(all_uses)} placed faces\n"+
                             ", ".join(f"{o} / {f}" for o,f in targets))
        dlg.buttons.button(QDialogButtonBox.Ok).setEnabled(bool(targets))
        if b and b[7]:
            for obj_id,number in targets:
                paint.face_uv(host.p["props"][obj_id]["asset"],int(number),b)
        if b:
            item,data=paint.original(host.p,b[0])
            import numpy as np
            w,h,rgba,_=stills.product(data,item["meta"]).pixels
            # Show the face's UV extent including flips and tiling without editing the scene.
            uv=paint.face_uv(obj["asset"],face,[None,0,0,0,100,0,0])
            u,v=uv[::2],uv[1::2]
            q,r=np.meshgrid(np.linspace(min(u),max(u),320,endpoint=False),
                            np.linspace(min(v),max(v),180,endpoint=False))
            if b[7]:
                q,r=np.meshgrid(np.arange(320)/320,np.arange(180)/180)
            if b[2]:q=1-q
            if b[3]:r=1-r
            for _ in range(b[1]):q,r=r,1-q
            ix=((q*b[4]+b[5])%100*w/100).astype(int)%w
            iy=((r*b[4]+b[6])%100*h/100).astype(int)%h
            sample=np.frombuffer(rgba,dtype="u1").reshape(h,w,4)[iy,ix]
            preview.data=image(320,180,sample.tobytes())
            preview.zoom(0)
        else:
            preview.data=None
            preview.update()
    tex.currentIndexChanged.connect(update)
    scope.currentIndexChanged.connect(update)
    for sig in (turn.currentIndexChanged,fx.toggled,fy.toggled,fit.toggled,scale.valueChanged,x.valueChanged,y.valueChanged):
        sig.connect(update)
    update()
    if not dlg.exec():return
    require(host.p is revision[0] and folder.raw==revision[1] and not host.process and
            not host.locked["Scenery"],"Selection changed or locked · inspect again")
    folder.fresh()
    targets,b=choices()
    def change(p):
        from build import linked_assets
        paint.bind(p,targets,b)
        linked_assets(p)
    host.change(change)
