"""Modeless relationship review. The modal world forms share the revision guard."""
from itertools import product

from PySide6.QtCore import QPointF, QRectF, Qt, QSignalBlocker
from PySide6.QtGui import QColor, QPen, QPolygonF
from PySide6.QtWidgets import (QComboBox, QDialogButtonBox, QLineEdit, QListWidget,
                               QMessageBox, QPlainTextEdit)

from project import validate, entities
from script_tools import occurrences
from qt_common import Form, combo, button, label, row
from qt_handles import project, length


def ready(h):
    if h.process:
        return False
    if not h.script.document().isModified():
        return True
    ask = QMessageBox(h)
    ask.setWindowTitle("Pending mission draft")
    ask.setText("Apply this draft as a separate revision before reviewing the map?")
    apply = ask.addButton("Apply draft", QMessageBox.AcceptRole)
    back = ask.addButton("Return to draft", QMessageBox.ActionRole)
    ask.addButton(QMessageBox.Cancel)
    ask.exec()
    if ask.clickedButton() == back:
        h.show_script()
    return ask.clickedButton() == apply and h.commit_script()


class Revision:
    def __init__(self, h):
        self.h, self.base, self.document = h, h.p, h.documents[h.current]
        self.state = self.stamp()

    def stamp(self):
        h = self.h
        return (h.scope, h.region_id, h.tool, h.selection, h.script.document().revision(),
                tuple(h.visible.values()), tuple(h.locked.values()), h.path)

    def current(self):
        h = self.h
        return (not h.process and not h.running and h.p is self.base and
                h.current >= 0 and h.documents[h.current] is self.document and
                not h.script.document().isModified() and self.stamp() == self.state)

    def publish(self, candidate, name, region=None):
        h = self.h
        if not self.current() or candidate == h.p:
            raise ValueError("Unchanged or stale preview · reopen for the current map")
        validate(candidate)
        if not h.record_change(candidate):
            raise ValueError("Recovery failed · no change applied")
        keys = h.selection
        h.precision.options.history[id(candidate)] = (name, keys, h.region_id)
        if region is not None:
            h.sync_regions(region)
        h.refresh(previous=self.base, script_edit=region is None and
                  candidate["script"] != self.base["script"])
        h.notice(name + " · committed")


def open_links(h, key=None, navigation=False):
    if not ready(h):
        return
    if h.link:
        h.link.reject()
    if h.p["logic"] == "original":
        return h.stock_events('uses:'+key if key else '')
    if h.scope != "Objects":
        return h.notice("Choose Select before tracing mission objects.")
    if h.tool != "Select":
        h.set_tool("Select")
    else:
        h.cancel_inputs()
    h.link = Links(h, key, navigation)
    h.link.show()
    h.link.search.setFocus()


class Links(Form):
    def __init__(self, h, key, navigation):
        super().__init__(h, f"Link · {h.k.game.upper()} · v{h.p['version']} · custom", 610, 555)
        self.h, self.guard = h, Revision(h)
        self.source = h.p["script"]
        self.objects = entities(h.p)
        self.use = self.candidate = self.picking = None
        self.targets = {}
        self.search = self.add("Find uses", QLineEdit(key or ""))
        self.search.setPlaceholderText("ID, event, command or objective")
        self.listing = self.add("References", QListWidget())
        self.listing.setMinimumHeight(112)
        self.hint = self.add("",label(""))
        self.hint.setAccessibleName("Selected relationship")
        self.value = self.add("New operand",combo([]))
        self.value.setEditable(True)
        self.value.setInsertPolicy(QComboBox.NoInsert)
        self.diff = self.add("Preview",QPlainTextEdit())
        self.diff.setReadOnly(True)
        self.diff.setMaximumHeight(90)
        self.pick = button("Pick target",lambda:self.arm("target"))
        self.add("",row(button("Pick source",lambda:self.arm("source")),self.pick,
                        button("Go to source",self.jump)))
        self.apply = self.buttons.button(QDialogButtonBox.Ok)
        self.apply.setText("Apply link")
        # Return in the filter or operand box must never approve a change.
        for btn in self.buttons.buttons():
            btn.setAutoDefault(False)
            btn.setDefault(False)
        self.listing.currentRowChanged.connect(self.choose)
        self.value.currentTextChanged.connect(self.preview)
        self.search.textChanged.connect(self.filter)
        self.scan(key, navigation)

    def scan(self,key,navigation=False):
        actor = key if self.objects.get(key,{}).get("kind") in ("player","actor") else None
        self.rows = occurrences(self.source,self.h.k.game,self.objects,actor)
        self.objectives = {}
        for r in self.rows:
            if r.role=="objective":
                self.objectives.setdefault(r.event,set()).add(r.value)
        self.filter()
        if navigation:
            for i,r in enumerate(self.filtered):
                if r.edit in ("target","insert") and r.event=="Startup" and r.args[0]==key:
                    self.listing.setCurrentRow(i)
                    break

    def describe(self,r):
        objectives = ", ".join(sorted(self.objectives.get(r.event,())))
        owner = (r.event or "Declarations") + (" · objective "+objectives if objectives else "")
        text = " ".join(r.args) if r.edit!="insert" else r.args[0]+" → new destination"
        return f"L{r.line} · {owner} · {r.command} {text} · {r.role} {r.operand or ''} → {r.value}"

    def filter(self):
        self.picking = None
        query = self.search.text().strip().casefold()
        with QSignalBlocker(self.listing):
            self.listing.clear()
            self.filtered = []
            for r in self.rows:
                text=self.describe(r)
                if query in text.casefold():
                    self.filtered.append(r)
                    self.listing.addItem(text)
        self.listing.setCurrentRow(0)
        if not self.filtered:
            self.choose(-1)

    def choose(self,i):
        self.picking = None
        r=self.use=self.filtered[i] if i>=0 else None
        editable=bool(r and r.edit)
        self.value.setEnabled(editable)
        self.pick.setEnabled(bool(r and r.edit in ("target","insert")))
        with QSignalBlocker(self.value):
            self.value.clear()
            if editable:
                if r.edit!="extent":
                    self.value.addItems(sorted(k for k in self.objects if k!=r.args[0]))
                self.value.setCurrentText(r.value)
        self.preview()

    def repaint_maps(self):
        for v in self.h.views.values():
            if v.view_key == "3d":
                v.markers.update()
            else:
                v.update_indicator()

    def preview(self):
        r, value = self.use, self.value.currentText().strip()
        self.apply.setEnabled(False)
        self.candidate = None
        self.diff.clear()
        self.repaint_maps()
        if not r or not r.edit:
            self.hint.setText(r.reason if r else "No uses · clear the filter or pick a source")
            return
        if r.edit=="extent":
            self.hint.setText(f"{r.event} · {r.role} at {r.args[1]} · drag the square or type 0–8000000 native units, inclusive")
        else:
            self.hint.setText(f"{r.args[0]} → {value or 'choose a target'} · review before Apply")
        try:
            if not self.guard.current():
                raise ValueError("Map or draft changed · reopen Link")
            if self.h.locked["Links"]:
                raise ValueError("Unlock Links before editing")
            if r.edit!="extent" and (value not in self.objects or value == r.args[0]):
                raise ValueError("Choose another named destination")
            for key in (*r.args[:2],value):
                if key in self.objects and self.h.locked[self.h.layer(self.objects[key])]:
                    raise ValueError(f"Unlock the layer for {key}")
            after = r.replace(self.source,value)
            if after==self.source:
                return
            before = self.source.splitlines()[r.line-1]
            self.diff.setPlainText(("+ " + after.splitlines()[r.line]) if r.edit=="insert" else
                                   "- " + before + "\n+ " + after.splitlines()[r.line-1])
            self.candidate = dict(self.guard.base,script=after)
            self.apply.setEnabled(True)
        except (ValueError,KeyError) as exc:
            self.hint.setText(str(exc))

    def arm(self,mode):
        self.picking=mode
        self.hint.setText("Click a visible, unlocked map object · Esc cancels Link")
        self.h.notice("Link · pick "+mode+" in a map pane")

    def picked(self,key):
        if not self.guard.current() or key not in self.objects:
            return self.h.notice("Choose a mission object in the current revision")
        obj = self.objects[key]
        layer = self.h.layer(obj)
        if not self.h.visible[layer] or self.h.locked[layer]:
            return self.h.notice(f"Show and unlock {layer} before picking a mission object")
        mode,self.picking=self.picking,None
        if mode=="source":
            with QSignalBlocker(self.search):
                self.search.setText(key)
            self.scan(key)
        else:
            self.value.setCurrentText(key)
            self.preview()
        self.raise_()

    def jump(self):
        if self.use and self.guard.current():
            self.reject()
            self.h.goto_line(self.use.line)
        else:
            self.hint.setText("No matching current line · reopen Link")

    def keyPressEvent(self,event):
        # QDialogButtonBox can restore the first default button when shown.
        # Let the focused control handle Return, but never bubble it to Apply.
        if event.key() in (Qt.Key_Return,Qt.Key_Enter):
            event.accept()
            return
        super().keyPressEvent(event)

    def accept(self):
        if not self.candidate:
            return
        try:
            self.guard.publish(self.candidate,"Link "+self.use.event+" · "+self.use.command)
        except (ValueError,OSError,KeyError) as exc:
            self.hint.setText(str(exc))
            return
        super().accept()

    def done(self,code):
        if self.h.link is self:
            self.h.link=None
            self.repaint_maps()
        super().done(code)
        self.deleteLater()

    def handle(self,v,pos):
        if self.use and self.use.edit=="extent" and v.view_key!="3d" and self.guard.current():
            grip=self.targets.get(v)
            if grip and length(pos-grip)<11 and (self.candidate or self.value.currentText()==self.use.value):
                return (self.use,int(self.value.currentText()),v.zoom)

    def drag(self,capture,v,delta):
        r,start,zoom=capture
        if self.use is r and self.guard.current() and v.zoom==zoom:
            horizontal="x" if v.view_key!="side" else "z"
            amount=delta.x() if "xyz"[r.operand-3]==horizontal else -delta.y()
            self.value.setCurrentText(str(round(start+amount/zoom)))

    def draw(self,v,p):
        self.targets.pop(v,None)
        r=self.use
        if not self.h.visible["Links"] or not r or not self.guard.current() or len(r.args)<2 or r.role=="declaration":
            return
        def point(k):
            o=self.objects.get(k)
            if o and self.h.visible[self.h.layer(o)]:
                return tuple(o[a] for a in "xyz")
        src=point(r.args[0])
        val=self.value.currentText().strip()
        dst=point(val if r.edit in ("target","insert") else r.args[1])
        if not src or not dst:
            return
        a,b=project(v,src),project(v,dst)
        if b is None:
            return
        caption=r.event+" · "+r.command
        p.save()
        ink=QColor("#ffd075")
        if r.command.casefold() in ("within","proximity") and len(r.args)==5:
            if self.h.k.game!="gp2":
                p.restore()
                return
            size=list(map(int,r.args[2:]))
            if r.edit=="extent" and self.candidate:
                size[r.operand-3]=int(val)
            p.setPen(QPen(ink,2,Qt.DashLine))
            vertices={s:project(v,[x+n*d for x,n,d in zip(dst,s,size)]) for s in product((-1,1),repeat=3)}
            for s,q in vertices.items():
                for i in range(3):
                    other=vertices[s[:i]+(1,)+s[i+1:]]
                    if s[i]<0 and q is not None and other is not None:
                        p.drawLine(q,other)
            if r.edit=="extent" and v.view_key!="3d" and (self.candidate or val==r.value):
                i=r.operand-3
                if "xyz"[i] in {"plan":"xz","side":"zy","front":"xy"}[v.view_key]:
                    grip=project(v,[x+(size[j] if i==j else 0) for j,x in enumerate(dst)])
                    self.targets[v]=grip
                    p.fillRect(QRectF(grip-QPointF(5,5),grip+QPointF(5,5)),ink)
            caption+=" · region"
        elif a is not None and (r.edit in ("target","insert") or r.command.casefold() in ("move","navigate","attack","escort")):
            p.setPen(QPen(ink,2))
            p.drawLine(a,b)
            if length(b-a)>1:
                u=(b-a)/length(b-a)
                side=QPointF(-u.y(),u.x())*6
                p.drawPolyline(QPolygonF([b-u*14+side,b,b-u*14-side]))
            caption+=" → "+(val if r.edit else r.args[1])
        else:
            p.restore()
            return
        rect=QRectF(b+QPointF(6,12),b+QPointF(18+p.fontMetrics().horizontalAdvance(caption),38))
        p.fillRect(rect,QColor("#122030"))
        p.setPen(ink)
        p.drawText(rect,Qt.AlignCenter,caption)
        p.restore()
