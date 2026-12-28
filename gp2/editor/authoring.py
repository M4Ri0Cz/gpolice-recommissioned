"""Shared map, scene, selection, history and placement operations. No GUI imports."""

from copy import deepcopy
import struct
from media import resolve
from project import entities, source, validate
from terrain import location, districts, detail_index
from orbital import scene as space_scene, compounds
from mission import statement

VIEWS = {"3d": "3D", "plan": "Plan · X/Z", "side": "Side · Z/Y", "front": "Front · X/Y"}
TOOLS = ("Select", "Paint", "Scenery", "Actor", "Waypoint", "Lamp")
LAYERS = ("Terrain", "Actors", "Waypoints", "Scenery", "Lamps", "Gates", "Links")


class Authoring:
    """Front ends supply refresh, persistence feedback, tools and selection display."""

    def choose_player(self, role):
        from players import NAMES
        try:
            self.diagnostic.choose(role, self.p, self.opened,
                                   bool(getattr(self,"process",None) or getattr(self,"child",None)
                                        or (hasattr(self,"script") and self.script.document().isModified())))
            self.notice(("Next F5 only · " + NAMES[role]) if role else "Test player · Automatic")
        except (OSError, ValueError) as exc:
            self.error(exc)

    def region(self):
        regs = self.regions
        return regs[self.region_id] if regs else None

    @staticmethod
    def layer(o):
        return {
            "player": "Actors",
            "actor": "Actors",
            "point": "Waypoints",
            "prop": "Scenery",
            "gate": "Gates",
            "lamp": "Lamps",
            "compound": "Scenery",
        }[o.get("kind", "prop")]

    def shown(self, o):
        if not self.visible[self.layer(o)]:
            return False
        where = location(self.regions, o["x"], o["z"])
        if where and where[0] != self.region_id:
            return False
        return True

    def pick_object(self, key, extend=False):
        if extend and key:
            self.select_many(
                [k for k in self.selection if k != key]
                if key in self.selection
                else [*self.selection, key]
            )
        elif not extend:
            self.select(key)

    def change(self, fn):
        new = deepcopy(self.p)
        try:
            fn(new)
            validate(new)
        except (ValueError, KeyError, IndexError, TypeError, OSError, struct.error) as exc:
            self.error(exc)
            return False
        if new != self.p and not self.record_change(new):
            return False
        self.refresh()
        return True

    def record_change(self, new):
        """Publish a validated candidate only after the front end accepts it."""
        if not self.prepare_change(new):
            return False
        self.history.append(self.p)
        self.history = self.history[-80:]
        self.p = new
        self.future.clear()
        self.backup()
        return True

    def prepare_change(self, candidate):
        return True

    def step_history(self, redo):
        """Stage recovery before moving either stack. The caller refreshes the UI."""
        a, b = (self.future, self.history) if redo else (self.history, self.future)
        if a and self.prepare_change(a[-1]):
            b.append(self.p)
            self.p = a.pop()
            return True
        return False

    def undo(self, redo):
        if self.step_history(redo):
            self.sync_regions(self.region_id)
            self.refresh()
            self.backup()

    def backup(self):
        try:
            if self.p == self.saved:
                self.recovery.clear()
            else:
                self.recovery.write(self.p)
        except OSError as exc:
            self.notice(f"Unsaved recovery copy unavailable: {exc}")

    def snapped(self, x, z):
        s = self.snap
        return (int(round(x / s) * s), int(round(z / s) * s)) if s else (x, z)

    def next_id(self, p, prefix):
        used = {*entities(p), *p["props"], *p.get("lamps", {})}
        i = 1
        while prefix + str(i) in used:
            i += 1
        return prefix + str(i)

    def place(self, x, z):
        layer = {
            "Paint": "Terrain",
            "Scenery": "Scenery",
            "Actor": "Actors",
            "Waypoint": "Waypoints",
            "Lamp": "Lamps",
        }[self.tool]
        if self.locked[layer] or not self.visible[layer]:
            self.notice(f"Show and unlock {layer} to place here.")
            return
        if self.tool == "Paint":
            hit = location(self.regions, x, z)
            if hit and hit[0] == self.region_id:
                reg, cell = hit
                key = f"{reg}/{cell}"
                scale = getattr(self, "paint_scale", 0)

                def stamp(p):
                    if key in p.get("blocks",{}):
                        raise ValueError("Use the construction browser to edit or replace this block.")
                    if scale == 0:
                        p["cells"][key] = [self.brush, self.turn, self.rise]
                        p.get("details", {}).pop(key, None)
                    else:
                        m, f = detail_index(self.k, p, reg, cell, x, z, self.regions)
                        changes = p.setdefault("details", {}).setdefault(key, {})
                        if scale == 1:
                            for i in range(4):
                                changes.pop(f"f/{m}/{i}", None)
                            changes[f"m/{m}"] = [self.medium, self.turn, self.rise]
                        else:
                            changes[f"f/{m}/{f}"] = [
                                self.fine,
                                self.turn,
                                self.over_height,
                                self.over,
                                self.over_turn,
                            ]

                self.change(stamp)
            return
        x, z = self.snapped(x, z)
        if self.tool == "Scenery" and not self.asset:
            self.choose_asset()
            return
        if self.tool == "Actor" and self.actor is None:
            self.choose_actor()
            return
        prefix = {"Scenery": "prop", "Actor": "actor", "Waypoint": "point", "Lamp": "lamp"}[self.tool]
        key = self.next_id(self.p, prefix)
        o = dict(name=key, x=x, y=getattr(self, "place_y", 0), z=z, yaw=0)

        def add(p):
            if self.tool == "Scenery":
                k, rid = resolve(self.asset, "SHP")
                p["props"][key] = {**o, "asset": self.asset, "name": k.label(rid)}
            elif self.tool == "Lamp":
                p.setdefault("lamps", {})[key] = {**o, "kind": "lamp", "colour": 32767, "radius": 16384}
            elif self.tool == "Actor":
                p["objects"][key] = {**o, "kind": "actor", "template": self.actor}
                if self.actor_ref:
                    p["objects"][key].update(donor_actor=self.actor_ref, name=self.actor_ref)
                if p["logic"] == "custom":
                    p["script"] = self.at_start(p["script"], f"Appear {key}")
            else:
                p["objects"][key] = {**o, "kind": "point"}

        if self.change(add):
            self.select(key)
            self.notice(f"Placed {key}. Select to inspect or move it.")

    @staticmethod
    def at_start(script, action):
        lines = script.splitlines()
        for i, line in enumerate(lines):
            if statement(line) == ["start"]:
                lines.insert(i + 1, "  " + action)
                break
        return "\n".join(lines) + "\n"

    def edit_object(self, p, key, values):
        if key.startswith("@"):
            o = dict(self.scene[key], **values)
            p["gates"][key[1:]] = [o[f] for f in ("x", "y", "z", "width", "dest", "yaw")]
        elif key in compounds(self.k):
            p.setdefault("orbitals", {}).setdefault(key, {}).update(values)
        elif key in p.get("lamps", {}):
            p["lamps"][key].update(values)
        elif key in p["props"]:
            p["props"][key].update(values)
        else:
            p["objects"].setdefault(key, {}).update(values)

    def move_selected(self, x, z):
        key = self.selected
        if key in self.scene:
            obj = self.scene[key]
            axis = self.axis_mode
            self.translate(0 if axis == 2 else x - obj["x"], 0, 0 if axis == 1 else z - obj["z"])

    def translate(self, dx, dy, dz):
        if not self.selection or any(self.locked[self.layer(self.scene[k])] for k in self.selection):
            self.notice("Unlock all selected layers to move this selection.")
            return

        def apply(p):
            for key in self.selection:
                obj = self.scene[key]
                self.edit_object(p, key, {a: obj[a] + d for a, d in zip("xyz", (dx, dy, dz)) if d})

        if dx or dy or dz:
            self.change(apply)

    def duplicate(self):
        keys = list(self.selection)
        copies = []
        if not keys:
            return
        if any(
            self.locked[self.layer(self.scene[k])]
            or self.scene[k].get("kind") in ("gate", "player", "compound")
            for k in keys
        ):
            self.notice("Choose unlocked actors, points, scenery or lamps to duplicate.")
            return

        def apply(p):
            for key in keys:
                o = self.scene[key]
                new = self.next_id(p, "copy")
                copies.append(new)
                target = (
                    "lamps" if key in p.get("lamps", {}) else "props" if key in p["props"] else "objects"
                )
                values = dict(o, x=o["x"] + (self.snap or 2048), name=o["name"][:95] + " copy")
                p[target][new] = values
                if values.get("kind") == "actor" and p["logic"] == "custom":
                    p["script"] = self.at_start(p["script"], f"Appear {new}")

        if self.change(apply):
            self.select_many(copies)

    def place_group(self, donor, name):
        members = donor["placement_groups"][name]
        records = {**entities(donor), **donor["props"], **donor.get("lamps", {})}
        target = self.scene.get(self.selected) or entities(self.p)["player"]
        copies = []

        def apply(p):
            if any(k not in records or records[k].get("kind") == "player" for k in members):
                raise ValueError(
                    "Import groups of scenery, lamps, actors or waypoints. Leave out player starts and orbital compounds."
                )
            first = records[members[0]]
            for key in members:
                item = records[key]
                kind = item.get("kind")
                layer = self.layer(item)
                if self.locked[layer] or not self.visible[layer]:
                    raise ValueError(f"Show and unlock {layer} before importing.")
                if kind == "actor" and source(donor) != source(p):
                    raise ValueError("Actors need a compatible map environment.")
                if kind == "lamp" and not self.k.grid:
                    raise ValueError("Place lamps in a city.")
                table = "props" if key in donor["props"] else "lamps" if kind == "lamp" else "objects"
                new = self.next_id(p, "copy")
                copies.append(new)
                values = {**item, **{a: target[a] + item[a] - first[a] for a in "xyz"}}
                if kind == "point":
                    values.pop("template", None)
                p.setdefault(table, {})[new] = values
                if kind == "actor" and p["logic"] == "custom":
                    p["script"] = self.at_start(p["script"], f"Appear {new}")
            groups = p.setdefault("placement_groups", {})
            new_name = name
            number = 2
            while new_name in groups:
                suffix = f" ({number})"
                new_name = name[: 80 - len(suffix)] + suffix
                number += 1
            groups[new_name] = copies

        if self.change(apply):
            self.select_many(copies)
            self.focus()

    def delete(self):
        keys = set(self.selection)
        if not keys or any(self.locked[self.layer(self.scene[k])] for k in keys):
            return
        if any(k in self.k.entities or k in compounds(self.k) or k.startswith("@") for k in keys):
            self.notice("The selection includes a player start or another protected map object.")
            return

        def remove(p):
            for key in keys:
                table = (
                    p["lamps"]
                    if key in p.get("lamps", {})
                    else p["props"]
                    if key in p["props"]
                    else p["objects"]
                )
                del table[key]
            for name, members in list(p.get("placement_groups", {}).items()):
                rest = [k for k in members if k not in keys]
                if rest:
                    p["placement_groups"][name] = rest
                else:
                    del p["placement_groups"][name]

            def retained(line):
                words = statement(line)
                return not (len(words) == 2 and words[0] == "deploy" and words[1] in keys)

            p["script"] = "\n".join(line for line in p["script"].splitlines() if retained(line)) + "\n"

        if self.change(remove):
            self.select(None)

    def rebuild_scene(self):
        self.regions = districts(self.k, self.p)
        all_objects = entities(self.p)
        self.links = []
        if self.p["logic"] == "custom":
            used = {"player", *self.p["objects"]}
            for row in self.p["script"].splitlines():
                try:
                    w = statement(row)
                except ValueError:
                    continue
                refs = [t for t in w if t in all_objects]
                used.update(refs)
                if len(refs) >= 2:
                    self.links.append(tuple(refs[:2]))
            if not self.include_donors:
                all_objects = {i: o for i, o in all_objects.items() if i in used}
        self.scene = {
            **space_scene(self.k, self.p),
            **all_objects,
            **self.p["props"],
            **self.p.get("lamps", {}),
        }
        for i, r in enumerate(self.regions):
            for kind, raw in (("gate", r.gate_records), ("exit", r.link_records)):
                for j, values in enumerate(struct.iter_unpack("<3iBBH", raw)):
                    key = f"{i}/{kind}/{j}"
                    x, y, z, width, dest, yaw = self.p["gates"].get(key, values)
                    self.scene["@" + key] = dict(
                        kind="gate",
                        name=f"{'Entrance' if kind == 'gate' else 'Exit'} {j + 1}",
                        x=x,
                        y=y,
                        z=z,
                        yaw=yaw,
                        width=width,
                        dest=dest,
                    )
