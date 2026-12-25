"""Shared catalogue presentation and source selection. No toolkit dependencies."""

from dataclasses import dataclass
from functools import lru_cache
import json
import os
import tempfile

from actors import link_actor, mapping
from assets import AssetBank, placement_summary, shape_owners
from catalogue import entries
from libraries import xdg
from media import asset_ref, media_key, u16
from world_assets import COMPACT_GROUND, COMPACT_LOD

PAGE = 300
TITLES = {"SHP": "Scenery", "Replace": "Replace model", "actor": "Actors",
          "Block": "Terrain blocks", "Target": "Choose current material", "TEX": "Replacement materials"}
SORTS = ("Catalogue", "Name", "Game", "ID", "Sources")
GAMES = ("Both games", "GP1", "GP2")


@dataclass(frozen=True, slots=True)
class Choice:
    key: str        # placement value, including bare template numbers for local actors
    ref: str        # stable source-qualified identity, including local actors
    name: str
    lib: object
    rid: int
    mission: str
    search: str

    @property
    def game(self):
        return self.lib.game.upper()

    @property
    def source(self):
        return f"{self.game} · {self.mission} · {self.ref.rsplit('/', 1)[-1]}"

    @property
    def terrain(self):
        return self.lib.game == "gp2" and u16(self.lib.get(self.rid), 0) in (COMPACT_GROUND, COMPACT_LOD)


def choices(kind, target):
    if kind == "Block":
        rows = [(str(i), f"Block {i}", target, i) for i in range(target.block_count)]
    elif kind == "Target":
        rows = [(asset_ref(target, i), target.label(i), target, i)
                for i in target.binding if target.kind(i) == "TEX"]
    else:
        rows = entries(kind, target)
    for key, title, lib, rid in rows:
        ref = media_key(lib) + "/obj" + key if kind == "actor" and key.isdigit() else key
        mission = f"{lib.category.title()} {lib.number}"
        name = title.split("  ·  ", 1)[0].removeprefix("SHP ").removeprefix("TEX ")
        if name.isdigit():
            name = ("Texture " if kind in ("TEX", "Target") else "Shape ") + name
        yield Choice(key, ref, name, lib, rid, mission, f"{title} {ref} {name} {mission} {rid}".casefold())


def used_refs(kind, project, target):
    if kind == "SHP":
        return {prop["asset"] for prop in project["props"].values()}
    if kind == "actor":
        return {o.get("donor_actor") or f'{media_key(target)}/obj{o["template"]}'
                for o in project["objects"].values() if o.get("kind") == "actor" and "template" in o}
    if kind == "TEX":
        return set(project["textures"].values())
    return set()


def preferences():
    return xdg("XDG_CONFIG_HOME", ".config") / "gped/asset-browser.json"


def read_lists():
    if os.environ.get("GPED_NO_SETTINGS") == "1":
        return {}
    try:
        data = json.loads(preferences().read_text(encoding="utf-8"))
        if isinstance(data, dict):
            return {key: value for key, value in data.items()
                    if isinstance(value, list) and all(isinstance(ref, str) for ref in value)}
    except (OSError, ValueError):
        pass
    return {}


def save_lists(data):
    if os.environ.get("GPED_NO_SETTINGS") == "1":
        return
    path = preferences()
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", dir=path.parent, delete=False, encoding="utf-8") as stream:
        try:
            json.dump(data, stream, indent=2)
            stream.close()
            os.replace(stream.name, path)
        finally:
            if os.path.exists(stream.name):
                os.unlink(stream.name)


def controller(target, row):
    if row.key.isdigit():
        return int(row.key), None
    template = mapping(target, row.key)
    link_actor(AssetBank(target), row.key, template)
    return template, row.key


def check(kind, row, target):
    if kind == "actor":
        template, donor = controller(target, row)
        return f"Controller {template} · " + ("Linked aircraft" if donor else "Local template")
    if kind == "Block":
        return row.name
    if kind == "SHP" and row.terrain:
        raise ValueError("Terrain part · Use Paint → Browse blocks… to place pavement.")
    return placement_summary(row.lib, row.rid, target, "SHP" if kind == "SHP" else "TEX", kind == "Target")


@lru_cache(maxsize=1024)
def matches_controller(target, key):
    if key.isdigit():
        return True
    try:
        mapping(target, key)
        return True
    except (KeyError, IndexError, OSError, ValueError):
        return False


class BrowserIndex:
    def __init__(self, mode, target):
        self.kind = "SHP" if mode == "Replace" else mode
        self.target = target
        self.rows = list(choices(self.kind, target))
        self.refs = {r.ref for r in self.rows}
        missions = sorted({(r.lib.category != "story", r.lib.number, r.mission) for r in self.rows})
        self.missions = ["All missions", *(title for _, _, title in missions)]
        self.scopes = ["All"]
        self.personal = self.kind in ("SHP", "actor", "TEX")
        if self.personal:
            self.scopes += ["Current kit", "Used in map", "Favourites", "Recent"]
        if self.kind == "SHP":
            self.scopes += ["Actor bodies", "Skin parts", "Terrain parts"]
        if self.kind == "actor":
            self.scopes += ["Matching rig"]
        self.lists = read_lists()
        self.groups = []
        self.matches = 0
        self.missing = []

    @property
    def sorts(self):
        return (*SORTS[:-1], "Template") if self.kind == "actor" else SORTS

    def saved(self, scope):
        return self.lists.get(self.kind + "/" + scope, [])

    def remember(self, row, scope):
        if not self.personal:
            return
        if os.environ.get("GPED_NO_SETTINGS") != "1":
            self.lists = read_lists()
        refs = self.saved(scope)
        if scope == "Favourites" and row.ref in refs:
            updated = [ref for ref in refs if ref != row.ref]
        else:
            updated = [row.ref] + [ref for ref in refs if ref != row.ref]
        self.lists[self.kind + "/" + scope] = updated[:24] if scope == "Recent" else updated
        save_lists(self.lists)

    def filter(self, project, query="", game="", mission="", scope="All", sort=0, reverse=False):
        query = query.strip().casefold()
        exact = query in self.refs
        allowed = None
        self.missing = []
        if scope == "Used in map":
            allowed = used_refs(self.kind, project, self.target)
        elif scope in ("Favourites", "Recent"):
            allowed = {ref: i for i, ref in enumerate(self.saved(scope))}
            self.missing = [ref for ref in allowed if ref not in self.refs]
        groups = {}
        count = 0
        for r in self.rows:
            if game in GAMES[1:] and game != r.game:
                continue
            if mission and mission != self.missions[0] and r.mission != mission:
                continue
            if allowed is not None and r.ref not in allowed:
                continue
            if scope == "Current kit" and r.lib != self.target:
                continue
            if query and (r.ref != query if exact else query not in r.search):
                continue
            if scope == "Terrain parts" and not r.terrain:
                continue
            if scope in ("Actor bodies", "Skin parts"):
                owners = shape_owners(r.lib)
                if r.rid not in owners[int(scope == "Skin parts")]:
                    continue
            if scope == "Matching rig" and not matches_controller(self.target, r.key):
                continue
            # Never collapse actor templates or destination slots by visual shape.
            key = (r.lib.game, r.rid) if self.kind in ("SHP", "TEX") else r.ref
            groups.setdefault(key, []).append(r)
            count += 1
        result = list(groups.values())
        if scope == "Recent" and not sort:
            for group in result:
                group.sort(key=lambda r: allowed[r.ref])
            result.sort(key=lambda g: allowed[g[0].ref])
        elif sort:
            def sort_key(group):
                row = group[0]
                if sort == 1:
                    return row.name.casefold()
                if sort == 2:
                    return row.game
                if sort == 3:
                    return row.rid
                if self.kind == "actor":
                    return row.lib.category, row.lib.number, int(row.ref.rsplit("obj", 1)[1])
                return len(group)
            result.sort(key=sort_key)
        if reverse:
            result.reverse()
        self.matches = count
        self.groups = result

    def page(self, offset, keep=None):
        if keep:
            for i, group in enumerate(self.groups):
                if any(r.ref == keep for r in group):
                    offset = i // PAGE * PAGE
                    break
        count = len(self.groups)
        self.offset = min(max(0, offset), max(0, count - 1) // PAGE * PAGE)
        self.visible = self.groups[self.offset:self.offset + PAGE]
        self.status = (f"{self.offset + 1:,}–{self.offset + len(self.visible):,} of {count:,}"
                       if count else "No results")
        if self.matches != count:
            self.status += f" · {self.matches:,} sources"
        if self.missing:
            self.status += f" · {len(self.missing)} unavailable"
