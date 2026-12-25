"""Per-tab precision tools. Preview and commit share one native-unit operation."""
from copy import deepcopy
from dataclasses import dataclass, field
import struct

import numpy as np
from PySide6.QtCore import Qt, QTimer
from PySide6.QtWidgets import QLineEdit

import camera_bounds
from orbital import sector_at
from precision import ANGLES, EDIT, PIVOTS, Transform, check_ranges, degrees, eligible
from project import validate
from qt_common import combo, label, spin
from terrain import location


@dataclass
class Options:
    grid: bool = False
    local: bool = False
    angle: int = 15
    pivot: str = PIVOTS[0]
    picked: tuple = ()
    selection: tuple = ()
    absolute: dict = field(default_factory=lambda: {"Resize": True})
    history: dict = field(default_factory=dict)


class Number(QLineEdit):
    def __init__(self, owner):
        super().__init__()
        self.owner = owner
        self.setMaxLength(20)
        # Reserve the full signed coordinate even in a wrapped, large-text form.
        self.setMinimumWidth(max(95, self.fontMetrics().horizontalAdvance("-8388607")+20))

    def focusInEvent(self, event):
        super().focusInEvent(event)
        # The dock may still be laying out a wrapped form at large text sizes.
        QTimer.singleShot(0, self, self.reveal)

    def reveal(self):
        if self.hasFocus():
            self.owner.h.props.ensureWidgetVisible(self, 0, 4)

    def keyPressEvent(self, event):
        if event.key() == Qt.Key_Escape:
            self.owner.discard()
        else:
            super().keyPressEvent(event)


def access(h, tool):
    return eligible(tool, h.selection, h.scene, h.layer, h.shown, h.locked, bool(h.regions))


def position(o):
    return tuple(o[a] for a in "xyz")


def describe(t, changes, delta):
    old = t.poses[t.primary]
    new = dict(old, **changes[t.primary])
    def change(a):
        if a == "yaw":
            return (f"Y {degrees(old[a]):.5f}° → {degrees(new[a]):.5f}° "
                    f"({delta[a]*360/65536:+.5f}°) · native {new[a]}")
        return f"{a.upper()} {old[a]} → {new[a]} ({new[a]-old[a]:+})"
    return " · ".join(change(a) for a in delta if delta[a] or len(delta) == 1) or "No change"


class Precision:
    def __init__(self, host):
        self.h = host
        self.operation = self.owner = self.info = self.base = None
        self.fields = {}
        self.changes = {}
        self.message = self.failure = ""
        self.angle = 0
        self.hover = None

    @property
    def options(self):
        return self.h.documents[self.h.current]["precision"]

    def refresh(self):
        self.cancel()
        self.info = self.base = None
        self.fields = {}
        h = self.h
        opt = self.options
        if opt.selection != (h.scope, h.selection):
            opt.selection = h.scope, h.selection
            opt.picked = ()
            if opt.pivot == "Picked":
                opt.pivot = PIVOTS[0]
        if h.tool not in EDIT[1:] or h.scope != "Objects" or access(h, h.tool)[1]:
            return
        poses = {k: dict(h.scene[k]) for k in h.selection}
        primary = h.selection[-1]
        pivot = position(poses[primary])
        if h.tool == "Rotate" and len(poses) > 1:
            if opt.pivot == "Picked" and opt.picked:
                pivot = opt.picked
            elif opt.pivot == "Bounds centre":
                boxes = np.concatenate(camera_bounds.selection(h))
                pivot = tuple(float(n) for n in (boxes.min(0)+boxes.max(0)) * 0.5)
        local = h.tool == "Move" and opt.local and poses[primary].get("kind") != "lamp"
        self.base = Transform(h.tool, poses, primary, pivot, opt.pivot == "Individual",
                              h.snap, opt.grid and not local, opt.angle, local)
        self.stamp = self.identity()

    def identity(self):
        h = self.h
        return (h.current, id(h.p), h.scope, h.selection, h.region_id, h.tool, h.snap,
                tuple(h.visible.values()), tuple(h.locked.values()))

    def current(self):
        h, t = self.h, self.base
        return (t and not h.process and not h.running and self.stamp == self.identity()
                and all(h.scene.get(k) == o for k, o in t.poses.items())
                and not access(h, t.tool)[1])

    def arm(self, owner):
        if not self.current():
            self.h.notice("Selection changed · choose the tool again.")
            return False
        self.cancel()
        self.operation, self.owner = self.base, owner
        return True

    def repaint(self):
        h = self.h
        for v in h.views.values():
            if v.view_key == "3d":
                v.markers.update()
            else:
                v.update_indicator()

    def cancel(self):
        self.hover = None
        if self.operation is None:
            return
        self.operation = self.owner = None
        self.changes = {}
        self.angle = 0
        self.message = self.failure = ""
        if self.info is not None:
            self.info.setText(self.hint)
            self.info.setAccessibleDescription(self.hint)
        self.h.notice("Preview cancelled")
        self.repaint()

    def discard(self):
        self.cancel()
        self.h.inspector()
        self.h.views[self.h.active].setFocus()

    def preview(self, values, *, absolute=False, drag=False, world=False, error=""):
        t = self.operation
        if not t or t is not self.base or not self.current():
            self.cancel()
            return False
        self.changes = {}
        self.angle = 0
        self.failure = ""
        detail = ""
        try:
            if error:
                raise ValueError(error)
            self.changes, delta = t.solve(values, absolute=absolute, drag=drag, world=world)
            detail = describe(t, self.changes, delta)
            self.angle = degrees(delta.get("yaw", 0))
            check_ranges(self.changes)
            for key, fields in self.changes.items():
                if fields.keys() & set("xyz"):
                    o = dict(t.poses[key], **fields)
                    h = self.h
                    if h.regions:
                        where = location(h.regions, o["x"], o["z"])
                        if where is None or where[0] != h.region_id:
                            raise ValueError(key + " · outside this dome")
                    elif sector_at(h.k, o, h.p) is None:
                        raise ValueError(key + " · outside orbital sectors")
            if any(self.changes.values()):
                self.candidate()
        except (ValueError, OverflowError, KeyError, TypeError, OSError, IndexError, struct.error) as exc:
            self.failure = str(exc) or "Invalid transform"
        status = "✕ Stop · " + self.failure if self.failure else (
            "✓ Valid" if any(self.changes.values()) else "— No change")
        self.message = " · ".join(filter(None, [status, f"{t.tool} ×{len(t.poses)}", t.primary, detail]))
        self.info.setText(self.message)
        self.info.setAccessibleDescription(self.message)
        self.h.notice(self.message)
        self.repaint()
        return not self.failure

    def candidate(self):
        candidate = deepcopy(self.h.p)
        for key, fields in self.changes.items():
            if fields:
                self.h.edit_object(candidate, key, fields)
        validate(candidate)
        return candidate

    def commit(self):
        h, t = self.h, self.operation
        failure = self.failure
        if t and not self.current():
            failure = "Target changed · preview discarded."
        if failure or not t or not any(self.changes.values()):
            self.cancel()
            h.notice(failure or "No change")
            if self.info is not None:
                self.info.setText(failure or self.hint)
            return False
        try:
            candidate = self.candidate()
            name = f"{t.tool} · {len(t.poses)} object" + ("s" if len(t.poses) > 1 else "")
            if not h.record_change(candidate):
                # record_change reports the failure before publishing any state.
                message = h.statusBar().currentMessage()
                self.cancel()
                h.notice(message)
                self.info.setText(message)
                return False
        except Exception as exc:
            self.cancel()
            h.notice(f"Edit rejected · {exc}")
            return False
        self.options.history[id(candidate)] = (name, tuple(t.poses), h.region_id)
        self.cancel()
        h.refresh()
        h.notice(name + " · committed")
        return True

    def typed(self):
        if self.owner != "numeric" and not self.arm("numeric"):
            return
        values = {}
        try:
            for a, w in self.fields.items():
                raw = w.text().strip()
                if raw:
                    values[a] = float(raw) if a == "yaw" else int(raw)
        except ValueError:
            self.preview({}, error="Enter degrees or whole native units.")
            return
        if values:
            self.preview(values, absolute=self.options.absolute.get(self.base.tool, False))
        else:
            self.cancel()

    def apply(self):
        self.typed()
        if self.owner == "numeric":
            self.commit()

    def pick(self, x, z):
        if self.current() and self.base.tool == "Rotate" and len(self.base.poses) > 1:
            self.options.picked = (round(x), self.base.pivot[1], round(z))
            self.options.pivot = "Picked"
            self.h.inspector()
            self.h.redraw()

    def panel(self, form, box, add, command):
        h, t, opt = self.h, self.base, self.options
        good, why = access(h, h.tool)
        if not t:
            box.addWidget(label(why))
            if good:
                command("Select eligible only", lambda: h.select_many(good))
            return
        primary = t.poses[t.primary]
        form.addRow(label(f"{h.layer(primary)} · {t.primary} · {len(t.poses)} selected"))
        if primary.get("asset") or primary.get("donor_actor"):
            form.addRow(label(primary.get("asset") or primary["donor_actor"]))

        def option(name, items, current, key):
            field = add(name, combo(items, current))
            def choose(i):
                if key == "absolute":
                    opt.absolute[t.tool] = bool(i)
                else:
                    setattr(opt, key, {"grid": bool(i), "local": bool(i), "angle": ANGLES[i],
                                       "pivot": items[i]}[key])
                h.inspector()
                h.redraw()
            field.activated.connect(choose)

        absolute = opt.absolute.get(t.tool, False)
        option("Entry", ["Delta", "Absolute"], int(absolute), "absolute")
        if t.tool == "Move":
            if primary.get("kind") != "lamp":
                option("Drag axes", ["World", "Local"], int(t.local), "local")
            if not t.local:
                option("Drag snap", ["Delta", "Grid"], int(t.grid), "grid")
            fields = "xyz"
            self.hint = (("Local Δ in Plan/3D · world elevation and absolute" if t.local else "World · primary position") +
                         " · " + ("Grid" if t.grid else "Delta") + " " + (str(t.step) if t.step else "Free"))
        elif t.tool == "Rotate":
            option("Drag step", ["Free"] + [f"{n}°" for n in ANGLES[1:]], ANGLES.index(t.angle), "angle")
            if len(t.poses) > 1:
                pivots = [p for p in PIVOTS if p != "Picked" or opt.picked]
                option("Pivot", pivots, pivots.index(opt.pivot), "pivot")
                form.addRow(label("Right-click Plan → Set rotation pivot here"))
                px = add("Pivot X", spin(round(t.pivot[0])))
                pz = add("Pivot Z", spin(round(t.pivot[2])))
                command("Set world pivot", lambda: self.pick(px.value(), pz.value()))
            fields = ("yaw",)
            self.hint = f"World Y · native {primary['yaw']} · absolute sets primary heading"
        else:
            fields = ("radius",)
            self.hint = "Map lamp radius · 1…65,535 · absolute sets every radius"
        for a in fields:
            mixed = len({o[a] for o in t.poses.values()}) > 1
            value = f"{degrees(primary[a]):.6f}" if a == "yaw" else str(primary[a])
            title = {"yaw":"Heading °", "radius":"Radius"}.get(a, a.upper())
            w = self.fields[a] = add(("" if absolute else "Δ ") + title, Number(self))
            w.setPlaceholderText(("Mixed · " if mixed else "") + ("" if absolute else "From ") + value)
            w.setToolTip(f"{title} · primary {value} · blank leaves this field unchanged")
            w.setAccessibleDescription("Current primary " + value + (", mixed" if mixed else ""))
            w.textEdited.connect(self.typed)
            w.returnPressed.connect(self.apply)
        self.info = label(self.hint)
        self.info.setAccessibleName("Transform preview")
        box.addWidget(self.info)
        command("Apply " + t.tool, self.apply)
        command("Cancel preview", self.discard)
