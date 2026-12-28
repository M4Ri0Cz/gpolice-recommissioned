"""Transient Qt tools. The portable project changes only after final preflight."""
from copy import deepcopy
from dataclasses import dataclass, field
from math import atan2, tau, sin, cos

from PySide6.QtCore import Qt, QPointF
from PySide6.QtGui import QColor, QPen
from PySide6.QtWidgets import QCheckBox, QMenu, QMessageBox

from asset_browser import BrowserIndex, controller, read_lists
from build import PlacementTerrain
from camera_bounds import object_box
from elevation import shape_for
from placement import (COPY, KIND, MODES, PLACE, check_source, defaults, destination,
                       measure, propose, reason, source_key, xyz)
from precision import nearest
from surface_placement import unavailable
from qt_common import combo, label
from qt_handles import project
from qt_chrome import CommandFace
from qt_precision import Number


@dataclass
class Settings:
    sources: dict = field(default_factory=dict)
    last: tuple = ()
    previous: str = "Select"
    repeat: bool = True
    gap: tuple = (2048, 0, 0)
    surfaces: set = field(default_factory=set)
    offsets: dict = field(default_factory=dict)


class Split(CommandFace):
    def __init__(self, host, name):
        super().__init__("rail")
        menu = QMenu(self)
        self.set_options(menu)
        if name in PLACE:
            menu.aboutToShow.connect(lambda: host.rapid.variants(name, menu))
        else:
            from city_actions import variants
            menu.aboutToShow.connect(lambda: variants(host, name, menu))


class Entry(Number):
    def keyPressEvent(self, event):
        if event.isAutoRepeat() and event.key() in (Qt.Key_Return, Qt.Key_Enter, Qt.Key_Escape):
            return
        super().keyPressEvent(event)


def kind_of(o):
    return next(tool for tool, kind in KIND.items() if kind == o.get("kind", "prop"))


def description(h, o):
    ref = source_key(h.k, o)
    if o.get("kind") == "actor":
        shape = shape_for(h.k, o)
        return f"{ref} · body {shape[1] if shape else 'unavailable'} · controller {o['template']}"
    if o.get("kind") == "lamp":
        return f"Lamp · RGB555 {o['colour']} · radius {o['radius']}"
    return ref or "Waypoint"


class Rapid:
    def __init__(self, host):
        self.h = host
        self.terrain = PlacementTerrain()
        self.info = self.owner = self.preview = self.measurement = None
        self.fields = {}
        self.mode = MODES[0]
        self.awaiting_end = False

    @property
    def settings(self):
        return self.h.documents[self.h.current]["rapid"]

    def register(self, action):
        for key, name in (("duplicate", COPY), ("align", "Align"), ("measure", "Measure")):
            a = action("Tools", "tool."+key, name, lambda name=name: self.h.set_tool(name))
            a.setCheckable(True)
            if name == COPY:
                a.setIconText("Duplicate")
        action("Tools", "place.sample", "Sample existing", self.sample)
        action("Tools", "place.repeat", "Repeat", self.toggle).setCheckable(True)
        action("Tools", "place.numeric", "Placement values", self.numeric)
        action("Tools", "place.replace", "Replace selected model…", lambda: self.h.browse("Replace"))
        for name in ("Scenery", "Actor"):
            for scope in ("Recent", "Favourites"):
                action("Tools", "place."+name.lower()+"."+scope.lower(), name+" · "+scope,
                       lambda n=name, s=scope:self.browser(n, s))

    def disabled(self, name):
        h = self.h
        if name == "Placement values" and (h.scope != "Objects" or not self.fields):
            return "Choose a placement, Duplicate, Align or Measure first."
        if name == "Replace selected model…" and (h.scope != "Objects" or h.selected not in h.p["props"]
                or h.locked["Scenery"] or not h.visible["Scenery"]):
            return "Select an unlocked, visible scenery placement."
        return reason(h, name)

    def toggle(self):
        if self.h.perspective.placement.active:
            self.cancel()
        self.settings.repeat = not self.settings.repeat
        if self.h.tool in (*PLACE, COPY) and self.fields:
            self.repeat.setChecked(self.settings.repeat)
        self.h.update_commands()

    def numeric(self):
        self.h.panel("Properties")
        field = self.offset if self.h.perspective.placement.active else next(iter(self.fields.values()))
        field.setFocus()

    def variants(self, tool, menu):
        h = self.h
        menu.clear()
        menu.setToolTipsVisible(True)
        if tool in PLACE[:2]:
            menu.addAction(h.commands[tool+" browser"])
            kind = "SHP" if tool == "Scenery" else "actor"
            lists = read_lists()
            for scope in ("Recent", "Favourites"):
                menu.addAction(h.commands[tool+" · "+scope])
                for ref in lists.get(kind+"/"+scope, [])[:5]:
                    item = menu.addAction("    "+ref)
                    item.triggered.connect(lambda checked=False, r=ref: h.invoke(lambda:self.pick(tool, r)))
            if tool == "Scenery":
                menu.addAction(h.commands["Replace selected model…"])
        else:
            menu.addAction(h.commands[tool])
        menu.addSeparator()
        for key in ("Sample existing", "Repeat", "Placement values"):
            menu.addAction(h.commands[key])

    def browser(self, tool, scope="All", hit=None):
        if self.h.perspective.placement.active:
            self.cancel()
        b = self.h.browse("SHP" if tool == "Scenery" else "actor")
        b.game.setCurrentIndex(0)
        b.mission.setCurrentIndex(0)
        b.query.clear()
        b.scope.setCurrentText(scope)
        b.pending_hit = hit

    def pick(self, tool, ref):
        h = self.h
        kind = "SHP" if tool == "Scenery" else "actor"
        b = h.browsers.get(kind)
        index = b.index if b and b.index.target == h.k else BrowserIndex(kind, h.k)
        row = next((r for r in index.rows if r.ref == ref), None)
        if not row:
            raise ValueError(ref+" · exact source unavailable. Reopen the browser.")
        self.use(row, kind)
        index.remember(row, "Recent")

    def use(self, row, kind, hit=None):
        h = self.h
        if kind == "actor":
            tool = "Actor"
            template, donor = controller(h.k, row)
            o = dict(kind="actor", template=template, yaw=0, name=row.name[:100])
            if donor:
                o["donor_actor"] = donor
        else:
            tool = "Scenery"
            o = dict(asset=row.key, name=row.lib.label(row.rid)[:100], yaw=0)
        check_source(h, o)
        if hit is not None:
            return self.here(hit, tool, o)
        self.settings.sources[tool] = o
        self.arm(tool)

    def sample(self):
        h = self.h
        why = reason(h, "Sample existing")
        if why:
            raise ValueError(why)
        o = h.scene[h.selected]
        check_source(h, o)
        tool = kind_of(o)
        self.settings.sources[tool] = defaults(o)
        h.place_y = o["y"]
        self.arm(tool)
        h.notice(f"Sampled {h.selected} · {description(h,o)} · Y {o['y']} · heading {o['yaw']}")

    def source(self, tool):
        if tool in self.settings.sources:
            return dict(self.settings.sources[tool])
        if tool == "Lamp":
            return dict(kind="lamp", yaw=0, colour=32767, radius=16384)
        if tool == "Waypoint":
            return dict(kind="point", yaw=0)
        raise ValueError("Choose an exact source")

    def arm(self, tool):
        if tool in PLACE[:2]:
            try:
                check_source(self.h, self.source(tool))
            except (ValueError, KeyError, OSError, IndexError):
                self.browser(tool, "Matching rig" if tool == "Actor" else "All")
                return
        self.h.set_tool(tool)

    def stamp(self):
        h = self.h
        return (h.current, id(h.p), h.scope, h.region_id, h.tool, h.selection,
                h.snap, h.place_y, h.actor, h.actor_ref, h.asset, tuple(h.visible.values()),
                tuple(h.locked.values()), h.script.document().revision(), self.mode,
                deepcopy(self.settings.sources), h.process is not None, h.running)

    def clear(self):
        self.cancel()
        self.h.perspective.placement.stop()
        self.fields = {}
        self.info = None
        self.awaiting_end = False

    def cancel(self):
        surface = self.h.perspective.placement
        if surface.active:
            if surface.cursor is not None:
                surface.v.markers.update()
            surface.clear()
            if self.info is not None and self.h.statusBar().currentMessage() == self.info.text().replace("\n"," · "):
                self.h.statusBar().clearMessage()
        if self.preview or self.measurement or self.owner:
            self.preview = self.measurement = self.owner = None
            if self.info is not None:
                self.info.setText(self.hint)
                self.info.setAccessibleDescription(self.hint)
            self.h.precision.repaint()

    def discard(self):
        self.cancel()
        self.h.set_tool("Select")
        self.h.notice("Placement cancelled")
        self.h.views[self.h.active].setFocus()

    def panel(self, form, box, add, command):
        h, tool = self.h, self.h.tool
        self.panel_tool = tool
        self.mode = MODES[0]
        if h.fontMetrics().height() > 22:
            form.setRowWrapPolicy(type(form).WrapAllRows)
        self.before = {k:dict(h.scene[k]) for k in h.selection if k in h.scene}
        if tool in (COPY, "Align") and reason(h, tool):
            box.addWidget(label(reason(h, tool)))
            return
        self.input = self.source(tool) if tool in PLACE else {}
        o = self.input
        if tool in PLACE:
            form.addRow(label(description(h, o)))
            self.target = add("3D target", combo(("Plane Y", "Visible surface"), int(tool in self.settings.surfaces)))
            self.target.setMinimumContentsLength(15)
            why = unavailable(h)
            self.target.setToolTip(why or "Plane Y by default · Visible surface uses the object origin")
            self.target.model().item(1).setEnabled(not why)
            if why:
                form.addRow(label(why))
            self.offset = add("Offset Y", Entry(self))
            self.offset.setText(self.settings.offsets.get(tool, "0"))
            self.offset.setToolTip("Native units · + up, − down · zero puts the origin on the face")
            self.offset.textEdited.connect(self.offset_changed)
            self.offset.returnPressed.connect(self.aim)
            self.target.currentIndexChanged.connect(self.target_changed)
            if tool == "Lamp":
                form.addRow(label("128-unit local steps · "+("exact in v3" if h.p["version"]==3 else "rounded on export")))
        if tool in (*PLACE, COPY):
            self.repeat = QCheckBox("Repeat")
            self.repeat.setChecked(self.settings.repeat)
            self.repeat.clicked.connect(self.toggle)
            form.addRow(self.repeat)
        def entry(key, title, value):
            w = self.fields[key] = add(title, Entry(self))
            w.setText(str(value))
            w.setToolTip(title+" · "+str(value))
            w.textEdited.connect(self.typed)
            w.returnPressed.connect(self.apply)
        if tool == "Align":
            form.addRow(label(f"Fixed · {h.selected}   /   {len(h.selection)-1} other origins"))
            choice = add("Operation", combo(MODES))
            choice.currentTextChanged.connect(self.choose)
            self.hint = "Choose an axis. Space keeps both ends fixed. Bounds and floor levels are unverified."
        elif tool == COPY:
            form.addRow(label(f"Primary {h.selected} · {len(h.selection)} per copy"))
            for a, n in zip("xyz", self.settings.gap):
                entry(a, "Gap Δ"+a.upper(), n)
            entry("count", "Copies", 1)
            entry("turn", "Turn step °", 0)
            self.hint = "Move in Plan or 3D · exact signed gaps · Enter to review. Repeat uses the last gap."
        else:
            anchor = self.before.get(h.selected, h.scene["player"])
            entry("y", "Plane Y", h.place_y)
            if tool == "Measure":
                for prefix, point in (("a", next(iter(self.before.values()), anchor)), ("b", anchor)):
                    for a in "xyz":
                        entry(prefix+a, prefix.upper()+" · "+a.upper(), point[a])
                self.hint = "Pick A then B on the Y plane, or enter both XYZ points. Select two objects first for exact origins."
            else:
                for a in "xz":
                    entry(a, a.upper(), anchor[a])
                if tool == "Lamp":
                    entry("colour", "RGB555", o["colour"])
                    entry("radius", "Radius", o["radius"])
                else:
                    entry("yaw", "Heading", o["yaw"])
                    self.fields["yaw"].setToolTip("Native heading · 0…65535")
                if tool == "Waypoint":
                    entry("name", "Name", o.get("name",""))
                    self.fields["name"].setMaxLength(100)
                    self.fields["name"].setPlaceholderText("Use new ID")
                self.hint = "Plan or 3D · X/Z snap · exact typed XYZ. Enter to apply."
                if tool == "Actor":
                    self.hint += " Drag in Plan or Shift-drag in 3D to aim."
        self.info = label(self.hint)
        self.info.setAccessibleName(tool+" preview")
        box.addWidget(self.info)
        self.apply_button = command({"Align":"Apply alignment", COPY:"Review copies", "Measure":"Measure"}.get(tool, "Apply placement"), self.apply)
        command("Cancel tool", self.discard)
        if tool in PLACE[:2]:
            command("Browse…", lambda:self.browser(tool))
            if tool == "Scenery":
                from media import resolve
                command("View in 3D…", lambda:h.view_model(*resolve(o["asset"], "SHP")))
        if tool in PLACE:
            self.plane_hint = self.hint
            self.target_changed(self.target.currentIndex(), initial=True)
        else:
            box.addWidget(label("Explicit plane only · no group or floor snap. Front and Side lack depth."))
        self.origin = self.stamp()
        if tool in ("Align", "Measure", COPY):
            self.typed()
        elif h.tool in PLACE:
            self.info.setAccessibleDescription(self.hint)

    def target_changed(self, index, initial=False):
        h, surface = self.h, self.h.perspective.placement
        self.cancel()
        if index:
            h.perspective.inspection.stop()
            self.settings.surfaces.add(h.tool)
            self.hint = ("3D · origin on face at 0 · + up, − down in native units. "
                         "Point or Alt+arrows, then click or Enter. Plan uses Plane Y. "
                         "Front and Side lack depth. Bounds do not prove contact.")
            if h.tool == "Actor":
                self.hint += " Shift-drag to aim."
            surface.start()
        else:
            self.settings.surfaces.discard(h.tool)
            self.hint = self.plane_hint
            surface.stop()
        self.offset.setEnabled(bool(index))
        for key in "xz":
            self.fields[key].setEnabled(not index)
        self.apply_button.setText("Aim in 3D" if index else "Apply placement")
        self.info.setText(self.hint)
        self.info.setAccessibleDescription(self.hint)
        if not initial:
            h.notice(self.hint)
            if index:
                self.aim()

    def offset_changed(self, text):
        self.settings.offsets[self.h.tool] = text
        self.cancel()

    def aim(self):
        h = self.h
        h.show_views(h.mode, "3d")
        v = h.perspective
        v.setFocus()
        if v.placement.presented:
            v.placement.motion(QPointF(v.width()/2, v.height()/2))
        else:
            v.placement.centre_pending = True
            v.update()
            h.notice("Point in 3D or press Enter to preview at centre")

    def can_reanchor(self):
        # History restores a selection, not the user's current placement
        # source. Reuse only a live form for that exact tool and source.
        tool = self.h.tool
        return (tool in ("Waypoint", "Scenery", "Lamp") and bool(self.fields) and self.info is not None
                and self.panel_tool == tool and self.input == self.settings.sources.get(tool)
                and self.settings.repeat == self.repeat.isChecked())

    def repeat_panel(self):
        """Re-anchor the unchanged placement form after a viewport repeat."""
        h = self.h
        self.before = {k:dict(h.scene[k]) for k in h.selection}
        anchor = self.before.get(h.selected, h.scene["player"])
        for key, field in self.fields.items():
            if key == "y":
                value = h.place_y
            elif key in ("x", "z"):
                value = anchor[key]
            else:
                value = self.input.get("name", "") if key == "name" else self.input[key]
            field.setText(str(value))
            if key != "yaw":
                field.setToolTip(field.accessibleName()+" · "+str(value))
        self.info.setText(self.hint)
        self.info.setAccessibleDescription(self.hint)
        self.origin = self.stamp()
        if h.perspective.placement.active:
            h.perspective.update()

    def choose(self, mode):
        if not self.valid():
            self.cancel()
            return
        self.mode = mode
        self.origin = self.stamp()
        self.typed()

    def number(self, key):
        try:
            return int(self.fields[key].text().strip())
        except ValueError:
            raise ValueError("Enter whole native units for "+self.fields[key].accessibleName()) from None

    def values(self, point=None, yaw=None):
        tool = self.h.tool
        source = dict(self.input)
        if tool in PLACE:
            if tool == "Lamp":
                source.update(colour=self.number("colour"), radius=self.number("radius"))
                if not 0 <= source["colour"] <= 32767 or not 1 <= source["radius"] <= 65535:
                    raise ValueError("RGB555 0…32767 · radius 1…65535")
            else:
                source["yaw"] = self.number("yaw") if yaw is None else yaw
                if not 0 <= source["yaw"] <= 65535:
                    raise ValueError("Heading must be 0…65535")
            if tool == "Waypoint":
                source["name"] = self.fields["name"].text().strip()
                if len(source["name"]) > 100:
                    raise ValueError("Use a name of at most 100 characters")
        count, turn = 1, 0
        if tool == COPY:
            count = self.number("count")
            try:
                turn = nearest(float(self.fields["turn"].text())*65536/360)
            except (ValueError, OverflowError):
                raise ValueError("Enter a finite turn in degrees") from None
        if tool != "Align" and point is None:
            point = tuple(self.number(a) for a in "xyz")
        return source, point, count, turn, self.mode

    def valid(self):
        h = self.h
        return (self.origin == self.stamp() and not h.running and not h.process
                and all(h.scene.get(k) == o for k,o in self.before.items()))

    def status(self, text):
        if self.info is not None:
            self.info.setText(text)
            self.info.setAccessibleDescription(text)
        self.h.notice(text.replace("\n", " · "))
        self.h.precision.repaint()

    def typed(self):
        if self.h.perspective.placement.active:
            self.cancel()
            try:
                y = self.number("y")
                if abs(y) > 8388607:
                    raise ValueError("Plane Y outside native range")
                if self.valid():
                    self.h.place_y = y
                    self.origin = self.stamp()
                self.status(self.hint)
            except ValueError as exc:
                self.status(str(exc))
            return
        self.update(None)

    def update(self, owner, point=None, yaw=None):
        self.preview = self.measurement = None
        self.owner = owner
        h = self.h
        try:
            if self.info is None:
                return
            if "y" in self.fields and h.tool != COPY:
                plane = self.number("y")
                if abs(plane)>8388607:
                    raise ValueError("Plane Y outside native range")
                if h.place_y != plane and self.valid():
                    h.place_y = plane
                    self.origin = self.stamp()
            if not self.valid():
                raise ValueError("Target changed · reselect the tool")
            if h.tool == "Measure":
                ends = [tuple(self.number(k+a) for a in "xyz") for k in "ab"]
                if point is not None:
                    ends[int(self.awaiting_end)] = point
                if any(abs(n)>8388607 for end in ends for n in end):
                    raise ValueError("Endpoint outside native range")
                self.measurement = ends
                self.status(("Pick B · " if self.awaiting_end else "Pick A · ")+measure(*ends))
                return
            args = self.values(point, yaw)
            plan = propose(h, h.tool, *args)
            if point is not None:
                for a,n in zip("xyz",point):
                    if a != "y":
                        self.fields[a].setText(str(n))
            self.preview = plan
            self.args = args
            key = next(iter(plan.rows))
            obj = plan.rows[key]
            detail = f"{key} · {obj['name']} · {xyz(obj)} · heading {obj['yaw']}"
            if h.tool == "Lamp":
                detail += "\n"+description(h,obj)
            if h.tool == "Align":
                detail = "\n".join(plan.summary().splitlines()[:6])
            if plan.deployments:
                detail += f"\nStartup + Appear {plan.deployments[0]} · {len(plan.deployments)} deployment(s)"
            elif h.tool == "Actor":
                detail += "\nOriginal logic · no event"
            self.status(f"Position checked · {plan.area} · {plan.detail}\n{detail}")
        except Exception as exc:
            self.status("Stop · "+str(exc))

    def apply(self):
        if self.h.perspective.placement.active:
            return self.aim()
        self.typed()
        if self.preview:
            self.commit(self.preview, self.args)

    def confirm(self, plan):
        lines = "\n".join("  Appear "+key for key in plan.deployments)
        if lines:
            lines = "\nInsert immediately after Startup\n"+lines
        dialog = QMessageBox(self.h)
        dialog.setWindowTitle("Review "+plan.tool)
        dialog.setTextFormat(Qt.PlainText)
        dialog.setText(f"{plan.area} · {plan.detail}\n{len(plan.rows)} placements · {len(plan.deployments)} script additions")
        dialog.setInformativeText(lines if len(lines)<420 else "See Details for every Startup line.")
        dialog.setDetailedText(plan.summary()+lines)
        dialog.setStandardButtons(QMessageBox.Apply | QMessageBox.Cancel)
        dialog.setDefaultButton(QMessageBox.Cancel)
        return dialog.exec() == QMessageBox.Apply

    def commit(self, plan, args, hit=None):
        h = self.h
        stamp = self.stamp()
        surface = h.perspective.placement
        ticket = surface.ticket if not hit and self.owner is h.perspective else None
        before = h.selection
        tool = plan.tool
        try:
            if hit:
                self.check_hit(hit)
            elif not self.valid() or self.preview is not plan or plan != propose(h, tool, *args):
                raise ValueError("Stale placement · aim again or reselect the tool")
            if not hit and self.owner is h.perspective and tool in self.settings.surfaces:
                surface.verify(ticket)
            candidate = plan.candidate(h)
            if plan.deployments or tool in (COPY, "Align"):
                surface.reviewing = ticket is not None
                # Qt repaints a GL child when its parent becomes modal. Keep
                # exactly the displayed frame until the synchronous recheck.
                if ticket:
                    surface.v.setUpdatesEnabled(False)
                try:
                    confirmed = self.confirm(plan)
                finally:
                    if ticket:
                        surface.v.setUpdatesEnabled(True)
                    surface.reviewing = False
                if not confirmed:
                    self.cancel()
                    h.notice("Review cancelled")
                    return False
                if hit:
                    self.check_hit(hit)
                if self.stamp() != stamp or (not hit and not self.valid()):
                    raise ValueError("Review expired · target or script changed")
                repeated = propose(h, tool, *args)
                verified = repeated.candidate(h)
                if repeated != plan or verified != candidate:
                    raise ValueError("Review expired · preview again")
                candidate = verified
            if ticket:
                surface.verify(ticket)
            previous = h.p
            if not h.record_change(candidate):
                self.cancel()
                return False
        except Exception as exc:
            self.cancel()
            self.status("Refused · "+str(exc))
            return False
        keep_panel = (not hit and self.owner is not None and self.settings.repeat
                      and tool in ("Scenery", "Lamp", "Waypoint") and h.tool == tool
                      and self.input == args[0])
        self.cancel()
        name = f"{tool} · {len(plan.rows)}"
        keys = tuple(plan.rows)
        if tool == COPY:
            self.settings.gap = args[1]
            keys = keys[-len(before):]
        if tool in PLACE:
            self.settings.sources[tool] = dict(args[0])
            self.settings.last = tool, dict(args[0])
            if tool == "Scenery":
                h.asset = args[0]["asset"]
            if tool == "Actor":
                h.actor, h.actor_ref = args[0]["template"], args[0].get("donor_actor")
        h.precision.options.history[id(candidate)] = (name, keys, h.region_id, before)
        h.selection = keys
        if not hit and tool != "Align" and not self.settings.repeat:
            h.tool = self.settings.previous
        # Waypoints have no mesh, lighting or script side effects. Reproject
        # their markers without invalidating a current textured scene.
        h.refresh(markers_only=tool == "Waypoint", repeat_panel=keep_panel, previous=previous)
        h.notice(name+" · committed")
        return True

    def point(self, view, pos, y):
        h = self.h
        if not view.content(pos):
            raise ValueError("Outside the viewport")
        if view.view_key == "plan":
            x, z = view.world(*pos.toTuple())
        elif view.view_key == "3d":
            if view.failure or getattr(view, "plane_frame", None) != self.frame(view):
                raise ValueError("Wait for the current 3D view")
            hit = view.ray_plane(*pos.toTuple(), y)
            if not hit:
                raise ValueError("Plane parallel, behind the camera or clipped")
            x, z = hit
            if project(view, (x,y,z)) is None:
                raise ValueError("Plane clipped by the 3D view")
        else:
            raise ValueError("Missing depth · use Plan, 3D or typed coordinates")
        return x, y, z

    def frame(self, view):
        if view.view_key == "3d":
            return (view.camera.nav.snapshot(), view.size(), view.devicePixelRatioF(),
                    view.host.region_id, tuple(view.host.graphics.items()), view.host.flight_fog.get_active())
        if view.view_key == "plan":
            return view.cx, view.cz, view.zoom, view.size(), view.devicePixelRatioF()

    def motion(self, view, pos, anchor=None, release=False):
        h = self.h
        if h.tool == "Align" or not self.fields or h.running or h.process or h.scope != "Objects":
            return
        try:
            surface = h.perspective.placement
            if view is h.perspective and h.tool in self.settings.surfaces and not surface.active:
                raise ValueError("Visible surface unavailable · reselect the tool or choose Plane Y")
            if surface.active and view is h.perspective:
                if release:
                    surface.accept(pos, anchor)
                else:
                    surface.motion(pos, anchor)
                return
            if surface.active:
                self.cancel()
            y = self.number("y")
            if h.tool == COPY:
                y += self.before[h.selected]["y"]
            raw = self.point(view, pos, y)
            if h.tool == "Measure":
                point = raw
                destination(h, point)
                if release:
                    prefix = "b" if self.awaiting_end else "a"
                    for a,n in zip("xyz",point):
                        self.fields[prefix+a].setText(str(n))
                    self.awaiting_end = not self.awaiting_end
                    self.update(None)
                elif self.awaiting_end:
                    self.update(view, point)
                return
            heading = None
            if anchor is not None:
                x, _, z = self.point(view, anchor, y)
                if x == raw[0] and z == raw[2]:
                    raise ValueError("Heading needs a direction")
                heading = nearest(atan2(raw[0]-x, raw[2]-z)*65536/tau)%65536
            else:
                x, _, z = raw
            if h.tool == COPY:
                ox, oy, oz = xyz(self.before[h.selected])
                x, y, z = x-ox, y-oy, z-oz
            x,z = h.snapped(x,z)
            self.update(view, (x,y,z), heading)
            if release and self.preview:
                self.commit(self.preview, self.args)
        except Exception as exc:
            self.cancel()
            self.status("Stop · "+str(exc))

    def check_hit(self, hit):
        view, pos, point, stamp, frame = hit
        if view.view_key == "3d" and self.h.perspective.placement.active:
            raise ValueError("Add here requires Plane Y · aim in 3D for Visible surface")
        if (view.view_key != self.h.active or self.stamp() != stamp or not view.isVisible() or self.frame(view) != frame
                or self.point(view, pos, self.h.place_y) != point or self.h.scope != "Objects"
                or self.h.running or self.h.process):
            raise ValueError("Location expired · right-click again")

    def here(self, hit, tool, source=None):
        self.check_hit(hit)
        if source is None:
            if tool in PLACE[:2] and tool not in self.settings.sources:
                self.browser(tool, "Matching rig" if tool == "Actor" else "All", hit)
                return
            source = self.source(tool)
        check_source(self.h, source)
        x, y, z = hit[2]
        x, z = self.h.snapped(x,z)
        args = (source, (x,y,z))
        plan = propose(self.h, tool, *args)
        return self.commit(plan, args, hit)

    def context(self, view, pos, menu, actions):
        h = self.h
        menu.setToolTipsVisible(True)
        if h.scope != "Objects":
            menu.addSection(h.scope+" · local selection")
            for name in ("Duplicate","Delete"):
                menu.addAction(h.commands[name])
            menu.addAction("Add to map · choose Objects first").setEnabled(False)
            return
        if view.view_key == "3d" and h.perspective.placement.active:
            menu.addAction("Add here uses Plane Y · aim and click for Visible surface").setEnabled(False)
            return
        try:
            if h.tool in PLACE and self.fields and self.number("y") != h.place_y:
                raise ValueError("Enter a valid Plane Y first")
            point = self.point(view, pos, h.place_y)
            x, z = h.snapped(point[0],point[2])
            area = destination(h, (x, point[1], z))
        except Exception as exc:
            menu.addAction("Add here · "+str(exc)).setEnabled(False)
            return
        hit = (view, pos, point, self.stamp(), self.frame(view))
        menu.addSection(f"{view.view_key.title()} · {area} · plane Y {h.place_y}")
        def item(title, tool, source=None):
            act = menu.addAction(title)
            why = reason(h, tool) if tool else "Place an object first"
            act.setEnabled(not why)
            act.setToolTip(why or f"Add once at {x}, {point[1]}, {z}")
            actions[act] = lambda:self.here(hit, tool, source)
        last, source = self.settings.last or ("", None)
        item("Add last here"+(" · "+description(h, source) if last else ""), last, source)
        for tool in PLACE:
            item(tool+("…" if tool in PLACE[:2] and tool not in self.settings.sources else ""), tool)
        menu.addSeparator()
        menu.addAction(h.commands["Sample existing"])
        menu.addAction(h.commands["Delete"])
        menu.addSeparator()

    def draw(self, v, painter):
        if self.h.running or self.h.scope != "Objects" or not (self.preview or self.measurement):
            return
        def line(p, q):
            if p is not None and q is not None:
                painter.drawLine(p, q)
        def marker(pos):
            p = project(v, pos)
            if p is not None:
                painter.drawEllipse(p, 5, 5)
                line(p-QPointF(9,0),p+QPointF(9,0))
                line(p-QPointF(0,9),p+QPointF(0,9))
            return p
        painter.save()
        if v.view_key == "3d" and hasattr(v, "view_bounds"):
            left, bottom, width, height = v.view_bounds
            painter.setClipRect(left, v.height()-bottom-height, width, height)
        pen = QPen(QColor("#74f5e1"), 1.6, Qt.DashLine)
        painter.setPen(pen)
        if self.measurement:
            line(*(marker(end) for end in self.measurement))
        ticket = self.h.perspective.placement.ticket
        if ticket and v.view_key == "3d" and self.preview is ticket.plan:
            pts = [project(v, xyz) for xyz in ticket.support.corners]
            for colour, width in (("#18202a", 3.5), ("#ffdb93", 1.5)):
                painter.setPen(QPen(QColor(colour), width))
                for a,b in zip(pts, pts[1:]+pts[:1]):
                    line(a,b)
            marker(ticket.support.hit.xyz)
            line(project(v, ticket.support.base), project(v, ticket.support.point))
            v.placement.painted = ticket
        if self.preview:
            for key, o in self.preview.rows.items():
                x, y, z = xyz(o)
                painter.setPen(pen)
                p = marker((x,y,z))
                if p is None:
                    continue
                if self.preview.tool == "Align":
                    painter.setPen(QPen(QColor("#ffdb93"), 2, Qt.DotLine))
                    line(p, project(v, xyz(self.before[key])))
                elif not ticket:
                    line(p, project(v, (x,0,z)))
                painter.setPen(pen)
                if o.get("kind") == "lamp":
                    rgb = o["colour"]
                    colour = QColor(*[round(255*((rgb >> n)&31)/31) for n in (10,5,0)])
                    painter.fillRect(int(p.x()+6),int(p.y()+6),10,10,colour)
                    r = o["radius"]
                    prev = None
                    for i in range(33):
                        a = tau*i/32
                        dx, dz = r*cos(a), r*sin(a)
                        offset = {"front":(dx,dz,0), "side":(0,dz,dx)}.get(v.view_key,(dx,0,dz))
                        q = project(v, tuple(n+d for n,d in zip((x,y,z),offset)))
                        line(prev,q)
                        prev = q
                else:
                    points = [project(v, row) for row in object_box(self.h, o)]
                    if len(points) == 8:
                        for i, a in enumerate(points):
                            for bit in (1,2,4):
                                if not i & bit:
                                    line(a, points[i+bit])
                    angle = tau*o["yaw"]/65536
                    painter.setPen(QPen(QColor("#ffdb93"), 2))
                    line(p, project(v,(x+16384*sin(angle),y,z+16384*cos(angle))))
                if len(self.preview.rows) <= 12:
                    painter.drawText(p+QPointF(10,-8),f"{key} · Y {y}")
        painter.restore()

