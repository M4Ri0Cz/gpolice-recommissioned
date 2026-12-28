"""Portable project v1. Stock map payloads stay in project.py's v1–3 formats."""
from copy import deepcopy
import os
from pathlib import Path
import re
from uuid import uuid4

from project_storage import (MANIFEST, META, PENDING, commit, decode, digest, encode,
                             linked, local, locked, name_key, read, relative, require, replace, safe_windows_path)

TYPES = ("Textures", "Sounds", "Music", "Meshes", "Other")
CAPABILITIES = ("gp1", "gp2", "combined", "modular-city", "stills-1")


def uid():
    return uuid4().hex


def identity(value):
    require(isinstance(value, str) and re.fullmatch("[a-f0-9]{32}", value), "Invalid project ID or reference")
    return value


def ids(values):
    require(isinstance(values, list), "Expected a list of resource IDs")
    require(len({identity(v) for v in values}) == len(values), "Duplicate reference")


def text(value, length=160, empty=False):
    require(isinstance(value, str) and (empty or value.strip()) and len(value) <= length
            and not re.search(r"[\x00-\x1f]", value), "Use short single-line project text")
    value.encode("utf-8")


def fields(obj, names):
    require(isinstance(obj, dict) and obj.keys() == set(names.split()), f"Expected fields · {names}")


def source_name(name):
    relative(name)
    require("/" in name and name.split("/")[0].casefold() != "maps"
            and not name.lower().endswith((META, ".gped", ".gpedproject")),
            "Choose a resource folder and file outside Maps")
    relative(name + META)
    return name


def metadata(meta):
    fields(meta, "version id type sha256 dependencies settings credits")
    require(type(meta["version"]) is int and meta["version"] == 1, "Unsupported metadata version")
    identity(meta["id"])
    require(meta["type"] in TYPES, "Unknown source type")
    require(isinstance(meta["sha256"], str) and re.fullmatch("[0-9a-f]{64}", meta["sha256"]),
            "Damaged source checksum")
    ids(meta["dependencies"])
    text(meta["credits"], 1024, True)
    require(isinstance(meta["settings"], dict), "Expected import settings")
    for key, value in meta["settings"].items():
        text(key)
        if isinstance(value, str):
            text(value, 256, True)
            require(not re.search(r"[/\\]|^[A-Za-z]:", value), "Settings cannot link external files")
        else:
            require(type(value) in (int, bool), "Use simple text, integer or boolean settings")
    if "stills" in meta["settings"]:
        import stills
        require(meta["type"]=="Textures" and not meta["dependencies"],"Stills are standalone textures")
        stills.recipe(meta["settings"])
    encode(meta, 65536)
    return meta


def validate(doc):
    require(isinstance(doc, dict) and doc.get("format") == "GPedProject"
            and type(doc.get("version")) is int and doc["version"] == 1,
            "Expected GPedProject version 1 · use a compatible editor or restore the manifest")
    fields(doc, "format version id title release libraries capabilities start missions sources")
    identity(doc["id"])
    text(doc["title"])
    text(doc["release"], 48)
    for key, options in (("libraries", ("gp1", "gp2")), ("capabilities", CAPABILITIES)):
        items = doc[key]
        require(isinstance(items, list) and items and all(i in options for i in items)
                and len(set(items)) == len(items), f"Unknown or missing {key} · check player compatibility")
    require(set(doc["libraries"]) == {"gp1", "gp2"}, "GPed requires both installed game libraries")
    require(isinstance(doc["missions"], list) and doc["missions"], "A project needs a mission")
    names, keys = set(), set()
    for m in doc["missions"]:
        fields(m, "id path resources")
        path = relative(m["path"])
        require(path.startswith("Maps/") and path.count("/") == 1 and path.lower().endswith(".gped"), "Use Maps/name.gped")
        require(name_key(path) not in names and identity(m["id"]) not in keys, "Duplicate mission or path")
        names.add(name_key(path))
        keys.add(m["id"])
        ids(m["resources"])
    require(identity(doc["start"]) in keys, "Choose a listed starting map")
    require(isinstance(doc["sources"], list), "Expected a source list")
    for item in doc["sources"]:
        fields(item, "path meta")
        name = name_key(source_name(item["path"]))
        key = metadata(item["meta"])["id"]
        require(name not in names and key not in keys, "Duplicate resource identity or path in manifest")
        names.add(name)
        keys.add(key)
    return doc


def capability(p):
    from players import target
    role = target(p)
    return role if role != "custom" else ("combined" if p["version"] == 2 else "modular-city")


def map_data(p):
    from project import validate as check
    check(p)
    return encode(p, 8 << 20)


def files(root, missing=None):
    def failed(exc):
        raise exc
    for folder, dirs, names in os.walk(root, onerror=failed):
        dirs[:] = [d for d in dirs if not d.startswith(".")]
        seen = set()
        for name in dirs + names:
            if name.startswith("."):
                continue
            path = Path(folder) / name
            key = name_key(name)
            require(key not in seen, f"Case or Unicode collision · {name}")
            seen.add(key)
            require(not linked(path), f"Remove project link · {name}")
            if missing is not None and name in names and not name.endswith(META) and name+META not in names:
                missing.append(path)
            if name in names and name.endswith(META):
                yield path.relative_to(root).as_posix()


def dependencies(entries, keys, errors):
    """Depth-first postorder. Stop at cycles, even in an untrusted deep graph."""
    result, visiting = set(), set()
    stack = [(key, False) for key in keys]
    while stack:
        key, done = stack.pop()
        if key in result:
            continue
        if done:
            visiting.remove(key)
            result.add(key)
            continue
        require(key not in visiting, f"Circular dependency · {key}")
        if key in errors:
            raise ValueError(f"{entries.get(key, {}).get('path', key)} · {errors[key]}")
        visiting.add(key)
        stack.append((key, True))
        if key in entries:
            stack.extend((dep, False) for dep in entries[key]["meta"]["dependencies"])
    return result


class Index:
    """Disposable index. Metadata is identified independently of its last known path."""
    def __init__(self, root, doc):
        self.entries = {s["meta"]["id"]: deepcopy(s) for s in doc["sources"]}
        self.errors = {}
        self.extra = {}
        self.hashes = {}
        found = {}
        unpaired = []
        for path in files(root, unpaired):
            name = source_name(path[:-len(META)])
            raw = read(local(root, path))
            self.hashes[path] = digest(raw)
            try:
                require(len(raw) <= 65536, "Oversized metadata")
                meta = metadata(decode(raw))
            except ValueError as exc:
                self.extra[name] = str(exc)
                continue
            found.setdefault(meta["id"], []).append((name, meta))
        for key, entry in self.entries.items():
            pairs = found.pop(key, [])
            expected = entry["path"]
            if not pairs:
                # A moved file may have lost its sidecar too. Match only a
                # unique orphan, with the original name AND identical bytes.
                if not local(root, expected).exists():
                    matches = [p for p in unpaired if p.name == Path(expected).name
                               and p.parent != root and p.relative_to(root).parts[0] != "Maps"
                               and digest(read(p)) == entry["meta"]["sha256"]]
                    if len(matches) == 1:
                        expected = entry["path"] = source_name(matches[0].relative_to(root).as_posix())
                reason = self.extra.get(expected, "Missing metadata")
                # A pasted sidecar can both duplicate one ID and erase another.
                # Leave the conflicting path available to Resolve duplicate ID.
                if not reason.startswith("Duplicate "):
                    self.extra.pop(expected, None)
                self.errors[key] = reason + " · Relink to restore"
            elif len(pairs) > 1:
                self.errors[key] = "Duplicate ID · keep one pair and give the other a new ID"
                for name, meta in pairs:
                    self.extra[name] = f"Duplicate {key}"
            else:
                name, meta = pairs[0]
                entry["path"] = name
                if meta != entry["meta"]:
                    self.errors[key] = "Metadata differs from the saved revision · review and Relink"
            path = entry["path"]
            try:
                self.hashes[path] = digest(read(local(root, path)))
                if self.hashes[path] != entry["meta"]["sha256"]:
                    self.errors.setdefault(key, "Changed source · Relink to accept or restore")
            except FileNotFoundError:
                self.errors.setdefault(key, "Missing source · Relink a copy")
        for pairs in found.values():
            for name, meta in pairs:
                self.extra[name] = "Unregistered metadata · check the ID"
        for m in doc["missions"]:
            for key in m["resources"]:
                if key not in self.entries:
                    self.errors[key] = "Missing resource ID · Relink a copy"
        for entry in self.entries.values():
            for key in entry["meta"]["dependencies"]:
                if key not in self.entries:
                    self.errors[key] = "Missing dependency · Relink a copy"

    def walk(self, keys, check=False):
        return dependencies(self.entries, keys, self.errors if check else {})

    def uses(self, doc, key):
        return [m["path"] for m in doc["missions"] if key in self.walk(m["resources"])]

    def search(self, query="", mission=None):
        allowed = self.walk(mission["resources"]) if mission else None
        return [k for k in dict.fromkeys([*self.entries, *self.errors])
                if (allowed is None or k in allowed) and query.casefold() in
                str((k, self.entries.get(k), self.errors.get(k))).casefold()]


class Folder:
    @classmethod
    def create(cls, root, title, p, filename="01.gped", release="1.0"):
        root = Path(root).absolute()
        relative(root.name)
        require(not any((parent / MANIFEST).is_file() for parent in root.parents),
                "Choose a folder outside another project")
        key = uid()
        m = dict(id=key, path="Maps/" + filename, resources=[])
        doc = validate(dict(format="GPedProject", version=1, id=uid(), title=title,
                            release=release, libraries=["gp1", "gp2"], capabilities=[capability(p)],
                            start=key, missions=[m], sources=[]))
        import paint
        data = map_data(p)
        originals = {}
        for asset in paint.required(p):
            item,raw = paint.original(p,asset)
            doc["sources"].append(deepcopy(item))
            m["resources"].append(asset)
            originals[item["path"]] = raw
            originals[item["path"]+META] = encode(item["meta"])
        if originals:
            paint.products(p)
            doc["capabilities"].append("stills-1")
            validate(doc)
        if os.name == "nt":
            safe_windows_path(root)
        root.mkdir(exist_ok=False)
        try:
            with locked(root):
                commit(root, {**originals,m["path"]: data, MANIFEST: encode(doc)}, {})
        except Exception:
            for path in (root / "Maps", root):
                try:
                    path.rmdir()
                except OSError:
                    pass
            raise
        return cls(root / MANIFEST)

    def __init__(self, manifest):
        path = Path(manifest).absolute()
        require(path.name == MANIFEST, "Open project.gpedproject in the project folder")
        self.root = path.parent
        require(not os.path.lexists(self.root / PENDING), "Interrupted project save · reopen the manifest to recover")
        self.raw = read(local(self.root, MANIFEST), 1 << 20)
        self.doc = validate(decode(self.raw))
        self.index = None

    def scan(self):
        self.index = Index(self.root, self.doc)
        return self.index

    def mission(self, key=None):
        key = key or self.doc["start"]
        for m in self.doc["missions"]:
            if m["id"] == key:
                return m
        raise ValueError("Mission no longer listed · reopen the project")

    def load(self, key=None):
        import project
        m = self.mission(key)
        path = local(self.root, m["path"])
        p = decode(read(path, 8 << 20))
        project.validate(p)
        require(capability(p) in self.doc["capabilities"], f"Missing player capability · {capability(p)}")
        from paint import Map,required
        require(set(required(p))<=set(m["resources"]), "Missing texture dependency · restore the manifest")
        require(not required(p) or "stills-1" in self.doc["capabilities"], "Missing stills-1 capability")
        return Map(p,self), path

    def check(self, key=None):
        self.fresh()
        index = self.scan()
        missions = self.doc["missions"] if key is None else [self.mission(key)]
        for m in missions:
            try:
                p,_ = self.load(m["id"])
                if any(o.get("paint") for o in p["props"].values()):
                    import paint
                    paint.products(p)
                index.walk(m["resources"], True)
            except (OSError, ValueError) as exc:
                raise ValueError(f"{m['path']} · {exc}") from exc
        if key is None:
            index.walk(index.entries, True)
            require(not index.extra, f"Inspect extra metadata · {', '.join(index.extra)}")
        self.fresh()

    def fresh(self):
        require(not os.path.lexists(self.root / PENDING)
                and read(local(self.root, MANIFEST), 1 << 20) == self.raw,
                "Project changed · refresh the Project panel before saving")

    def update(self, doc, changes=None, expected=None):
        data = encode(validate(doc))
        with locked(self.root):
            self.fresh()
            commit(self.root, {**(changes or {}), MANIFEST: data},
                   {**(expected or {}), MANIFEST: digest(self.raw)})
        self.raw, self.doc, self.index = data, doc, None

    def add_map(self, filename, p):
        import paint
        require(not paint.required(p), "Use Save a copy as project for textured maps")
        key = uid()
        doc = deepcopy(self.doc)
        require(all(name_key(f.name) != name_key(filename) for f in local(self.root, "Maps").iterdir()),
                "Map file already exists · choose another name")
        m = dict(id=key, path="Maps/" + filename, resources=[])
        doc["missions"].append(m)
        if capability(p) not in doc["capabilities"]:
            doc["capabilities"].append(capability(p))
        self.update(doc, {m["path"]: map_data(p)})
        return key

    def save_map(self, key, p, saved):
        m = self.mission(key)
        path = m["path"]
        require(capability(p) in self.doc["capabilities"], "Use Add map for a different format")
        data = map_data(p)
        import paint
        keys = paint.required(p)
        if keys:
            self.scan().walk(keys,True)
            paint.products(p)
            require("stills-1" in self.doc["capabilities"],"Reimport project textures first")
        # Journal new dependencies with the map. Existing explicit uses remain until unassigned.
        with locked(self.root):
            self.fresh()
            target = local(self.root, path)
            previous = read(target, 8 << 20)
            require(decode(previous) == saved, "Map changed on disk · save a separate copy and reopen")
            require(os.access(target, os.W_OK), "Read-only map · save a separate copy")
            if set(keys)-set(m["resources"]):
                doc = deepcopy(self.doc)
                refs = next(t["resources"] for t in doc["missions"] if t["id"]==key)
                refs.extend(k for k in keys if k not in refs)
                raw = encode(validate(doc))
                commit(self.root,{path:data,MANIFEST:raw},{path:digest(previous),MANIFEST:digest(self.raw)})
                self.raw,self.doc = raw,doc
            else:
                replace(target, data)

    def order(self, key, delta=0, start=False):
        doc = deepcopy(self.doc)
        rows = doc["missions"]
        i = rows.index(self.mission(key))
        require(0 <= i+delta < len(rows), "Mission already at the end of this direction")
        rows.insert(i+delta, rows.pop(i))
        if start:
            doc["start"] = key
        self.update(doc)

    def assign(self, key, missions):
        doc = deepcopy(self.doc)
        for m in doc["missions"]:
            refs = m["resources"]
            if m["id"] in missions and key not in refs:
                refs.append(key)
            elif m["id"] not in missions and key in refs:
                from paint import required
                require(key not in required(self.load(m["id"])[0]), "Reset the bound faces and save first")
                refs.remove(key)
        self.update(doc)

    def resource(self, operation, key=None, *, name=None, source=None, kind="Other",
                 credits=None, settings=None, deps=None, missions=(), only=None, approved=None):
        """All source writes copy bytes. No native bindings or external path storage."""
        require(operation in ("add", "duplicate", "move", "delete", "relink", "edit", "split"),
                "Unknown resource action")
        previous = self.index
        index = Index(self.root, self.doc)
        if previous:
            require((previous.hashes, previous.errors, previous.extra) ==
                    (index.hashes, index.errors, index.extra), "Resources changed · refresh and review Find uses")
        doc = deepcopy(self.doc)
        items = deepcopy(index.entries)
        changes = {}
        expected = {}
        new = operation in ("add", "duplicate", "split")
        key_copy = None
        if operation == "split":
            # An accidental file-manager copy has the same ID. Only the selected
            # extra sidecar changes. The original keeps all existing references.
            require(name in index.extra and index.extra[name].startswith("Duplicate "), "Choose a duplicate pair")
            sidecar = name + META
            meta = metadata(decode(read(local(self.root, sidecar), 65536)))
            original = meta["id"]
            require(items[original]["path"] != name, "Choose the extra pair, leaving the original at its saved path")
            expected[sidecar] = index.hashes[sidecar]
            for existing, entry in items.items():
                if entry["path"] == name:
                    require(digest(read(local(self.root, name))) == entry["meta"]["sha256"],
                            "Conflicting source · separate the pair before resolving")
                    # A pasted sidecar overwrote another known ID. Restore that
                    # source's own membership, settings and credits.
                    self.update(doc, {sidecar: encode(entry["meta"])}, expected)
                    return existing
            require(digest(read(local(self.root, name))) == meta["sha256"], "Restore the copied source first")
        elif operation == "add" or (operation == "relink" and key not in items):
            require(new or key in index.errors, "Unknown reference")
            meta = dict(version=1, type=kind, settings={}, credits="", dependencies=[])
        else:
            require(key in items, "Select a registered project source")
            old = items[key]["path"]
            meta = deepcopy(items[key]["meta"])
            if operation != "relink":
                require(key not in index.errors, index.errors.get(key, "Repair the resource first"))
            else:
                require("Duplicate" not in index.errors.get(key, ""), "Resolve the duplicate identity first")
                require(old not in index.extra and all(k == key or v["path"] != old for k, v in items.items()),
                        "Conflicting identity · move the unexpected pair aside and refresh")
            if operation in ("move", "delete", "duplicate"):
                for path in (old, old + META):
                    if operation != "duplicate":
                        changes[path] = None
                        expected[path] = index.hashes[path]
                if operation != "delete":
                    changes[source_name(name)] = read(local(self.root, old))
                    require(digest(changes[name]) == meta["sha256"], "Source changed · refresh first")
                if operation == "duplicate" and only:
                    refs = doc["missions"][doc["missions"].index(self.mission(only))]["resources"]
                    require(key in refs, "Choose a mission with a direct use of this source")
                    from paint import required
                    require(key not in required(self.load(only)[0]), "Duplicate without replacement, then assign faces")
                    refs[refs.index(key)] = key_copy = uid()
            else:
                name = old
                for path in (name, name + META):
                    if path in index.hashes:
                        expected[path] = index.hashes[path]

        if operation == "delete":
            require(not index.uses(doc, key) and not any(key in s["meta"]["dependencies"]
                    for s in items.values()), "Still used · unassign the maps and dependencies first")
            del items[key]
        else:
            source_name(name)
            if new:
                key = key_copy or uid()
                for mission in doc["missions"]:
                    if mission["id"] in missions:
                        mission["resources"].append(key)
            if operation in ("add", "relink"):
                data = read(Path(source))
                if approved is not None:
                    require(digest(data)==approved,"Image changed after preview · inspect again")
                elif "stills" in meta["settings"]:
                    require(digest(data)==meta["sha256"], "Wrong image · choose the original or use Reimport")
                meta["sha256"] = digest(data)
                changes[name] = data
            meta["id"] = key
            for field, value in (("credits", credits), ("dependencies", deps), ("settings", settings)):
                if value is not None:
                    meta[field] = value
            prior = items.get(key,{}).get("meta",{}).get("settings",{})
            if ("stills" in prior or "stills" in meta["settings"]) and operation=="edit":
                require(meta["settings"]==prior,"Change texture settings using Reimport")
            if "stills" in meta["settings"]:
                import stills
                if operation in ("add","relink","edit"):
                    image = changes.get(name) or read(local(self.root,name),stills.LIMIT)
                    stills.product(image,meta)
                if "stills-1" not in doc["capabilities"]:
                    doc["capabilities"].append("stills-1")
            if deps is not None:
                require(all(dep in items for dep in deps), "Choose registered dependencies")
            items[key] = dict(path=name, meta=metadata(meta))
            changes[name + META] = encode(meta)
        # Check the proposed graph before touching disk, including indirect cycles.
        dependencies(items, items, {})
        doc["sources"] = list(items.values())
        for path in changes.keys() - expected.keys():
            parent = self.root
            for part in relative(path).split("/"):
                if parent.is_dir():
                    require(not any(other.name != part and name_key(other.name) == name_key(part)
                                    for other in parent.iterdir()), f"Case collision · {part}")
                parent = parent / part
        self.update(doc, changes, expected)
        return key
