"""Qt bindings, session-only camera history and the map viewport header."""

from dataclasses import asdict
from pathlib import Path
import math

import numpy as np
from PySide6.QtCore import Qt
from PySide6.QtGui import QKeySequence
from PySide6.QtWidgets import QCheckBox, QSizePolicy, QToolButton

import camera_bounds as bounds
from navigation import Controls, Navigation, PROFILES, UNIT
from qt_common import Form, button, combo, label, spin
from terrain import location
from qt_chrome import CommandFace, CameraReadout, PlayHints


GUIDE = {
    "Balanced": "Left on empty space drives level. Right looks. Both or middle strafe and lift.",
    "GPed Legacy": "Drag to look. Wheel moves a fixed 16,384 units. Try Balanced for level drive and distance-aware zoom.",
    "Classic": "Left drives over empty space and unselected geometry. Ctrl-click toggles. In 2D left pans slowly, right quickly, both zoom.",
    "Modern": "Left boxes visible objects. Alt-left or Shift-middle orbits. Middle tracks. Hold right or latch keyboard flight.",
}
SCALE = ("⅛", "¼", "½", "1", "2", "4", "8", "16")


class Camera:
    def __init__(self, host, head):
        self.h = host
        self.v = host.perspective
        prefs = host.prefs
        old_layout = Path(prefs.fileName()).with_name("workspace.json")
        previous = "GPed Legacy" if prefs.allKeys() or old_layout.is_file() else "Balanced"
        profile = prefs.value("camera/profile", previous)
        if profile not in PROFILES:
            profile = previous
        prefs.setValue("camera/profile", profile)
        self.nav = Navigation(self.v, profile, self.read(profile))
        self.show = prefs.value("camera/show", True, type=bool)
        self.follow = set()
        self.marquee = False
        self.conflicts = []
        self.selector = CommandFace("selector")
        self.selector.setPopupMode(QToolButton.InstantPopup)
        self.selector.setFocusPolicy(Qt.StrongFocus)
        self.selector.setAccessibleName("Camera mode, speed and recovery")
        head.addWidget(self.selector)
        self.info = CameraReadout()
        self.info.setObjectName("cameraReadout")
        self.info.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        head.addWidget(self.info, 1)
        self.play_hints = PlayHints()
        self.play_hints.setSizePolicy(QSizePolicy.Ignored, QSizePolicy.Preferred)
        head.addWidget(self.play_hints, 1)

    def show_play_hints(self, playing):
        self.selector.setVisible(not playing)
        self.info.setVisible(not playing)
        self.play_hints.setVisible(playing)

    def read(self, profile):
        prefs = self.h.prefs
        values = {}
        for key, default in asdict(Controls()).items():
            try:
                values[key] = prefs.value(f"camera/{profile}/{key}", default, type=type(default))
            except (TypeError, ValueError):
                values[key] = default
        if not 10 <= values["sensitivity"] <= 400:
            values["sensitivity"] = 100
        return Controls(**values)

    def configure(self, profile, controls):
        self.h.cancel_inputs()
        self.h.prefs.setValue("camera/profile", profile)
        for key, value in asdict(controls).items():
            self.h.prefs.setValue(f"camera/{profile}/{key}", value)
        self.nav.profile, self.nav.controls = profile, controls
        self.nav.mode = "Fly"
        self.nav.latch = self.marquee = False
        self.nav.speed, self.nav.fine = 3, False
        self.changed(False)

    def settings(self):
        d = Form(self.h, "Viewport controls", 570, 570)
        profiles = d.add("Profile", combo(PROFILES, PROFILES.index(self.nav.profile)))
        help_text = d.add("", label(""))
        sensitivity = d.add("Look sensitivity (%)", spin(100, 10, 400))
        checks = [d.add("", QCheckBox(text)) for text in (
            "Invert pitch", "Reduced motion · half speed, turn and dolly",
            "No chords · use Fly, Orbit or Pan with left drag")]
        def fill(c):
            sensitivity.setValue(c.sensitivity)
            for box, flag in zip(checks, (c.invert, c.reduced, c.no_chord)):
                box.setChecked(flag)
        def load(name):
            fill(self.read(name))
            help_text.setText(GUIDE[name])
        profiles.currentTextChanged.connect(load)
        load(profiles.currentText())
        d.add("", button("Reset this profile", lambda: fill(Controls())))
        d.add("", label("3D · WASD or arrows, Q down, E up, Shift boosts. Right-wheel changes speed. "
                        "Shift-middle orbits. Ctrl-left moves in XZ. Alt-left changes height outside Modern. "
                        "For keyboard Look use arrows, +/− and Esc. F frames. Home fits. Back restores a jump. "
                        "Right-click for a pivot or use Move camera here in 2D. F5 plays, F8 releases the mouse and Shift+F5 stops Play."))
        if self.conflicts:
            d.add("", label("Kept existing keys. Use the Camera menu or Keyboard shortcuts. " +
                            " · ".join(self.conflicts)))
        if d.exec():
            self.configure(profiles.currentText(), Controls(sensitivity.value(),
                           *(box.isChecked() for box in checks)))

    def menus(self, menus):
        h = self.h
        root = menus["View"].addMenu("Camera")
        self.selector.setMenu(root)
        self.checks = []
        def add(uid, name, fn, check=None, menu=root, key=""):
            action = h.register(menu, "camera."+uid, name, fn, key, local=True)
            if check:
                action.setCheckable(True)
                self.checks.append((action, check))
            return action
        n = self.nav
        for mode in ("Fly", "Orbit", "Pan"):
            add(mode.lower(), mode, lambda m=mode: self.mode(m), lambda m=mode: n.mode == m)
        add("look", "Keyboard Look", self.keyboard_look, lambda: n.look)
        add("latch", "Latch keyboard flight", lambda: self.toggle("latch"), lambda: n.latch)
        speed = root.addMenu("Flight speed")
        for i, scale in enumerate(SCALE):
            add("speed."+str(i), scale+"×", lambda s=i: self.speed(s),
                lambda s=i: n.speed == s, speed)
        add("fine", "Fine control", lambda: self.toggle("fine"), lambda: n.fine)
        add("in", "Dolly in", lambda: self.dolly(1))
        add("out", "Dolly out", lambda: self.dolly(-1))
        root.addSeparator()
        add("level", "Level view", self.level)
        add("back", "Camera Back", self.back)
        add("player", "Go to player", self.player)
        add("reset", "Reset view", lambda: self.player(True))
        add("plan", "Plan overview", self.overview)
        slots = root.addMenu("Session bookmarks")
        for store in (False, True):
            for i in range(1, 5):
                verb = "Store" if store else "Recall"
                add(verb.lower()+str(i), f"{verb} camera {i}",
                    lambda s=store, j=i: self.slot(j, s), menu=slots,
                    key=("Ctrl+" if store else "Alt+")+str(i))
        guides = root.addMenu("Orthographic views")
        add("show", "Show 3D camera", self.overlay, lambda: self.show, guides)
        for key in ("plan", "front", "side"):
            add("follow."+key, "Follow 3D in "+key.title(), lambda k=key: self.link(k),
                lambda k=key: k in self.follow, guides)
        add("marquee", "Marquee in Plan", self.box, lambda: self.marquee, guides)
        settings = h.register(menus["Settings"], "settings.camera", "Viewport controls…", self.settings)
        root.addAction(settings)
        root.aboutToShow.connect(self.sync)
        # Existing menu and construction assignments win, including multi-stroke prefixes.
        for a in tuple(slots.actions()):
            seq = a.shortcut()
            if seq.count() and any(other != a and other.shortcut().count() and
                                   other.shortcut()[0] == seq[0] for other in h.commands.values()):
                self.conflicts.append(seq.toString()+" · "+a.text())
                a.setShortcut(QKeySequence())

    def sync(self):
        for action, check in self.checks:
            action.setChecked(check())

    def mode(self, mode):
        self.h.cancel_inputs()
        self.nav.mode = mode
        self.changed()
        self.h.show_views(self.h.mode, "3d")

    def keyboard_look(self):
        self.h.cancel_inputs()
        self.h.show_views(self.h.mode, "3d")
        self.nav.look = True
        self.h.notice("Look · arrows turn, +/− dolly, Esc ends Look")
        self.changed()

    def toggle(self, key):
        setattr(self.nav, key, not getattr(self.nav, key))
        self.changed()

    def speed(self, step):
        self.nav.speed = step
        self.nav.scroll = 0.
        self.changed(False)

    def dolly(self, ticks):
        self.nav.dolly(ticks, bounds.limits(self.h)[0])
        self.changed()

    def overlay(self):
        self.show = not self.show
        self.h.prefs.setValue("camera/show", self.show)
        self.h.redraw()

    def link(self, key):
        self.follow.symmetric_difference_update({key})
        self.changed()

    def box(self):
        self.h.set_tool("Select")
        self.h.show_views(self.h.mode, "plan")
        self.marquee = not self.marquee

    def changed(self, follow=True):
        if self.h.rapid.owner is not None:
            self.h.rapid.cancel()
        h, n, v = self.h, self.nav, self.v
        if v.inspection.active:
            v.inspection.invalidate()
        x, y, z = v.eye*UNIT
        if follow:
            for key in self.follow:
                pane = h.views[key]
                pane.pending_fit = False
                if key == "plan":
                    pane.cx, pane.cz = x, z
                else:
                    pane.centre = (x if key == "front" else z, y)
        v.update()
        if self.show or self.follow:
            for pane in (h.map, *h.elevations.values()):
                if pane.view_key in self.follow:
                    pane.update()
                elif self.show:
                    pane.update_indicator()
        mode = "Look" if n.look else n.mode
        self.selector.setText(mode)
        self.sync()
        speed = f"{SCALE[n.speed]}×" + (" Fine" if n.fine else "")
        rate = f"{n.rate/8:g} block/s" if h.region() else f"{n.rate*UNIT:,.0f} units/s"
        distance = f"{n.distance*UNIT:,.0f}"
        pivot = ", ".join(f"{a:,.0f}" for a in n.pivot*UNIT)
        hint = f"{n.profile} · {speed} · {rate}\n{n.source} ({pivot}) · Distance {distance}\n{GUIDE[n.profile]}"
        self.selector.setToolTip(hint)
        self.selector.setAccessibleDescription(hint)
        self.info.setToolTip(hint)
        self.info.setAccessibleName(hint)
        self.info.describe(f"{speed}   ·   {rate}   ·   {n.source} {distance}   ·   {n.profile}")

    def snapshot(self):
        m = self.h.map
        return (self.nav.snapshot(), self.h.region_id, (m.cx, m.cz, m.zoom, m.pending_fit),
                tuple((v.centre, v.zoom, v.pending_fit) for v in self.h.elevations.values()),
                frozenset(self.follow))

    def restore(self, value):
        state, area, plan, elevations, links = value
        h = self.h
        h.cancel_inputs()
        if area != h.region_id and area < len(h.regions):
            h.regions_box.setCurrentIndex(area)
        self.nav.restore(state)
        self.follow = set(links)
        h.map.cx, h.map.cz, h.map.zoom, h.map.pending_fit = plan
        for v, row in zip(h.elevations.values(), elevations):
            v.centre, v.zoom, v.pending_fit = row
        self.changed(False)
        h.redraw()

    @property
    def doc(self):
        return self.h.documents[self.h.current]

    def open(self, doc):
        self.marquee = False
        if "camera" in doc:
            self.restore(doc["camera"])
        else:
            self.follow.clear()
            self.start()
            self.changed(False)

    def start(self):
        n, v = self.nav, self.v
        self.h.map.pending_fit = True
        for pane in self.h.elevations.values():
            pane.pending_fit = True
        n.mode, n.speed, n.fine, n.latch = "Fly", 3, False, False
        v.frame("player")
        n.aim(bounds.xyz(self.h.scene["player"])/UNIT, "Player")

    def remember(self):
        self.h.cancel_inputs()
        return self.record_jump()

    def record_jump(self):
        stack = self.doc.setdefault("jumps", [])
        pose = self.snapshot()
        if not stack or stack[-1] != pose:
            stack.append(pose)
            del stack[:-32]
        return pose

    def back(self):
        stack = self.doc.get("jumps")
        if stack:
            self.restore(stack.pop())
            self.h.notice("Previous camera restored")
        else:
            self.h.notice("No earlier camera jump in this map")

    def slot(self, index, store):
        slots = self.doc.setdefault("bookmarks", {})
        if store:
            slots[index] = self.snapshot()
            self.h.notice(f"Stored camera {index} for this tab")
        elif index in slots:
            self.remember()
            self.restore(slots[index])
            self.h.notice(f"Recalled camera {index}")
        else:
            self.h.notice(f"Camera {index} is empty in this tab")

    def level(self):
        self.remember()
        self.v.pitch = 0.
        self.changed()

    def overview(self):
        self.remember()
        self.h.show_views("Single", "plan")
        self.follow.discard("plan")
        self.h.map.fit()

    def player(self, reset=False):
        h = self.h
        self.remember()
        o = h.scene["player"]
        district = location(h.regions, o["x"], o["z"])
        if district and district[0] != h.region_id:
            h.regions_box.setCurrentIndex(district[0])
        if reset:
            self.follow.clear()
            self.start()
            self.changed(False)
            h.redraw()
        else:
            self.frame([bounds.object_box(h, o)], "Player")

    def focus(self):
        h = self.h
        boxes = bounds.selection(h)
        if not boxes:
            h.notice("No visible unlocked target · Camera → Go to player")
            return
        pose = self.remember()
        if h.scope != "Objects":
            h.construction.return_view = pose
        if self.nav.profile == "GPed Legacy":
            h.legacy_focus()
            self.legacy_pivot()
            return
        count = len(h.construction.keys) if h.scope == "Cells" else len(boxes)
        label = {"Objects":"object", "Contents":"part", "Cells":"cell"}[h.scope]
        self.frame(boxes, f"{count} {label}" + ("s" if count > 1 else ""))

    def legacy_pivot(self):
        self.nav.aim(self.v.eye+self.v.forward()*math.hypot(7.8, 7.8), "Ahead")
        self.changed(False)

    def fit(self):
        self.remember()
        if self.h.active != "3d":
            self.follow.discard(self.h.active)
            self.h.views[self.h.active].fit()
        elif self.nav.profile == "GPed Legacy":
            self.v.frame(self.h.selected)
            self.legacy_pivot()
        else:
            self.frame([bounds.area_box(self.h)], "Area", False)

    def frame(self, boxes, label, all_views=True):
        h = self.h
        centre, extent, radius, distance = bounds.fit(h, np.concatenate(boxes))
        far, fog = bounds.limits(h)
        if self.v.isVisible() and (distance-radius >= far or (
                h.region() and distance-radius >= 48 and not h.flight_fog.get_active())):
            # Preserve a usable eye when even the nearest bound is beyond the far plane.
            h.show_views("Single", "plan")
            self.follow.discard("plan")
            h.map.fit()
            h.notice("Beyond 3D clipping range · showing Plan overview · Camera Back restores the pose")
            return
        self.nav.frame(centre/UNIT, distance, label)
        self.doc.pop("pending_frame", None)
        if not self.v.isVisible():
            # A hidden pane may still have its creation size. Retain geometry by
            # value, and re-evaluate only the eye distance on the first real layout.
            self.doc["pending_frame"] = self.nav.snapshot(), np.concatenate(boxes).copy(), label
        if all_views:
            for pane, a, b in ((h.map, 0, 2), (h.elevations["front"], 0, 1), (h.elevations["side"], 2, 1)):
                pane.pending_fit = False
                if pane == h.map:
                    pane.cx, pane.cz = centre[a], centre[b]
                else:
                    pane.centre = (centre[a], centre[b])
                pane.zoom = min(.07, .86*pane.width()/max(1, extent[a]),
                                .86*pane.height()/max(1, extent[b]), max(.003, pane.zoom))
            h.redraw()
        self.changed(False)
        warning = ("Clipping" if distance+radius >= far else
                   "Fog" if distance+radius >= fog else "")
        h.notice("Frame · "+label+(" · "+warning+" may hide detail · Camera → Plan overview" if warning else ""))

    def resolve_hidden_frame(self):
        if self.h.current < 0 or self.h.running or not self.v.isVisible():
            return
        pending = self.doc.pop("pending_frame", None)
        if pending and self.nav.snapshot() == pending[0]:
            self.frame([pending[1]], pending[2], False)

    def move_eye(self, pane, pos, *, dragging=False):
        a, b = pane.world(pos.x(), pos.y())
        if not dragging:
            self.remember()
        axes = {"plan":[0, 2], "front":[0, 1], "side":[2, 1]}[pane.view_key]
        self.v.eye[axes] = np.array((a, b))/UNIT
        self.changed()
