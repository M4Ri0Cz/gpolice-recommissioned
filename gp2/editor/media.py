"""Read the two supported personal media libraries. All IDs are scoped to a mission."""
from dataclasses import dataclass
from functools import cached_property, lru_cache
import hashlib
import mmap
import os
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "native/mission"))
from disc_assets import MissionDisc
from pal_disc import DEFAULT_CUE
from catalog import catalog
from urban_regions import read_regions
from world_assets import u16, u32
from presentation_assets import decode_texture

from libraries import read as library_settings
from desktop_io import executable

installed=(ROOT.parent / "installed.json").is_file()
if installed:
    DEFAULT_CUE=ROOT.parent / "media/Weapons of Justice.cue"
prefs={} if installed else library_settings()
DEFAULT_PC_ROOT=ROOT.parent / "gp1"

def default_pc_data(root):
    """G-Police's disc folder: local/oem-disc, which packages and contributor checkouts use,
    else the older checkout folder local/oem-v1.19.2-game-data (18 December 2026)."""
    disc=root/"local/oem-disc"
    older=root/"local/oem-v1.19.2-game-data"
    return older if not disc.is_dir() and older.is_dir() else disc

PC_ROOT=Path(os.environ.get("GPED_GP1_ROOT") or prefs.get("gp1_root") or DEFAULT_PC_ROOT).resolve()
PC_DATA=Path(os.environ.get("GPED_GP1_DATA") or prefs.get("gp1_data") or default_pc_data(PC_ROOT)).resolve()
CUE=Path(os.environ.get("WOJ_CUE") or prefs.get("gp2_cue") or DEFAULT_CUE).resolve()
GP2_BINARY=Path(os.environ.get("WOJ_NATIVE_BINARY") or prefs.get("gp2_binary") or executable(ROOT,"woj-native-mission")).resolve()
CUSTOM_BINARY=Path(os.environ.get("GPED_PLAYER") or prefs.get("custom_binary") or executable(ROOT,"gped-player")).absolute()
def pc_snapshot():
    if os.name == "nt" and (value := os.environ.get("GPED_GP1_SNAPSHOT")):
        path = Path(value)
        if not path.is_absolute():
            raise ValueError("GPED_GP1_SNAPSHOT must be absolute")
        return path
    return PC_ROOT / "local/original-v2.gpn"


CELL = 131072


class PcArchive:
    containers = ("RES.RDT", "DISK1.RDT", "DISK2.RDT")

    def __init__(self, folder):
        self.folder = folder
        index = (folder / "RES.RDI").read_bytes()
        if index[:8] != b"RDI2   \0":
            raise ValueError("Expected the PC OEM RES.RDI catalogue")
        self.names = [index[24+i*49:69+i*49].split(b"\0")[0].decode("ascii")
                      for i in range(u32(index, 8))]
        self.ids = {name: i for i, name in enumerate(self.names)}
        self.files = []
        for name in self.containers:
            with (folder / name).open("rb") as src:
                self.files.append(mmap.mmap(src.fileno(), 0, access=mmap.ACCESS_READ))
        self.root = self.table((folder / "RES.RDA").read_bytes())

    @staticmethod
    def table(data):
        if data[:8] != b"RDA2   \0" or len(data) != 16+4*u32(data, 8):
            raise ValueError("Invalid PC RDA2 binding table")
        return struct.unpack_from(f"<{u32(data, 8)}I", data, 16)

    def record(self, loc):
        index = ((loc & 60) >> 2) - 1
        if loc <= 257 or loc & 3 != 1 or not 0 <= index < 3:
            raise ValueError("Unbound PC asset")
        buf = self.files[index]
        pos = (loc & 0xffffffc0) >> 4
        stored, size, reserved, flags, count = struct.unpack_from("<5I", buf, pos)
        if stored != loc or pos+20+size+4*count > len(buf):
            raise ValueError("Invalid PC resource bounds")
        start = pos+20
        return buf[start:start+size], struct.unpack_from(f"<{count}I", buf, start+size), (reserved,flags)

    @lru_cache(maxsize=8)
    def group(self, group):
        return self.table(self.record(self.root[group])[0])


@lru_cache(maxsize=1)
def pc():
    try:
        return PcArchive(PC_DATA)
    except FileNotFoundError as exc:
        raise FileNotFoundError(f"Missing G-Police PC library file {exc.filename}. "
                                "Open Game libraries and set G-Police PC data folder to the OEM data directory.") from exc


@lru_cache(maxsize=1)
def pal():
    try:
        return MissionDisc(CUE)
    except FileNotFoundError as exc:
        raise FileNotFoundError(f"Missing Weapons of Justice library file {exc.filename}. "
                                "Open Game libraries and choose the European CUE with its matching BIN.") from exc


@lru_cache(maxsize=1)
def routes():
    return catalog(pal())


@dataclass(frozen=True)
class Kit:
    game: str
    number: int
    category: str = "story"

    @cached_property
    def route(self):
        return next(m for m in routes() if m.number == self.number and m.category == self.category)

    @cached_property
    def group(self):
        return self.route.group if self.game == "gp2" else pc().ids[f"RDA M{self.number}"]

    @cached_property
    def binding(self):
        if self.game == "gp2":
            return pal().group(self.group)
        return {i: loc for i, loc in enumerate(pc().group(self.group)) if loc > 257 and loc & 3 == 1}

    def get(self, rid):
        if self.game == "gp2":
            return pal().resource(self.group, rid)
        return pc().record(self.binding[rid])[0]

    def reloc(self, rid):
        if self.game == "gp2":
            return pal().relocations(self.group, rid)
        return pc().record(self.binding[rid])[1]

    def kind(self, rid):
        if self.game == "gp1":
            return pc().names[rid].partition(" ")[0]
        return {118:"TEX", 282:"SHP", 2263:"HRC", 2264:"SRT", 2273:"ATX"}.get(pal().resource_type(self.group, rid), "")

    def label(self, rid):
        return pc().names[rid] if self.game == "gp1" else f"{self.kind(rid)} {rid}"

    @cached_property
    def grid_id(self):
        return self.route.grid_id if self.game == "gp2" else pc().ids["GRD Dome"]

    @cached_property
    def grid(self):
        return self.get(self.grid_id) if self.grid_id in self.binding else None

    @cached_property
    def regions(self):
        return read_regions(self.grid) if self.grid else []

    @cached_property
    def script_id(self):
        return self.route.script_id if self.game == "gp2" else pc().ids["MOB Mission"]

    @cached_property
    def script(self):
        return self.get(self.script_id)

    @cached_property
    def objective_id(self):
        return self.route.objective_id if self.game == "gp2" else pc().ids[f"MOT Mission{self.number}"]

    @cached_property
    def records(self):
        p = u32(self.script, 8)
        result = []
        for _ in range(u16(self.script, 0)):
            result.append(p)
            p = u32(self.script, p)
        if p or len(set(result)) != len(result):
            raise ValueError("Invalid mission object chain")
        return result

    @cached_property
    def player(self):
        s = self.script
        event = u32(s, u32(s, 16))
        actions = u32(s, event+8)
        for j in range(s[event+3]):
            a = u32(s, actions+4*j)
            if u32(s,a) == 5:
                return self.records.index(u32(s, a+4))
        raise ValueError("No player deployment in this kit")

    @cached_property
    def entities(self):
        result = {}
        for i,p in enumerate(self.records):
            ident = struct.unpack_from("<i", self.script, p+4)[0]
            if ident == -2:
                kind, xyz, yaw = "point", struct.unpack_from("<3i",self.script,p+12), 0
                name = f"Waypoint {i}"
            elif ident >= 0 and (self.script[p+9] in (0,1,3,4,5,6,13,14,15) or
                                 self.game=="gp2" and self.script[p+9]==12):
                kind = "player" if i == self.player else "actor"
                xyz = struct.unpack_from("<3i",self.script,p+28)
                yaw = u16(self.script,p+40)
                model = u32(self.script,p+12)
                name = "Player start" if kind == "player" else self.label(model) if model in self.binding else f"Actor {i}"
                if self.game=="gp2" and self.script[p+9]==12:name=f"Camera {i}"
            else:
                continue
            key = "player" if i == self.player else f"obj{i}"
            result[key] = dict(kind=kind, name=name, x=xyz[0], y=xyz[1], z=xyz[2], yaw=yaw, template=i)
        return result

    @cached_property
    def block_count(self):
        return u32(self.grid,0x34)-u32(self.grid,0x30) if self.grid else 0

    @lru_cache(maxsize=48)
    def texture(self,rid):
        if self.kind(rid) != "TEX":
            raise ValueError(f"{rid} is not a bound texture")
        return decode_texture(self, rid, self.group)

    def resource(self, group, rid):
        return self.get(rid)


@lru_cache(maxsize=80)
def kit(game, number=1, category="story"):
    if game not in ("gp1","gp2") or type(number) != int or category not in ("story","bonus"):
        raise ValueError("Invalid game, mission or category")
    limit = 35 if game == "gp1" else 30 if category == "story" else 15
    if not 1 <= number <= limit or (game == "gp1" and category != "story"):
        raise ValueError("Mission outside the supported catalogue")
    return Kit(game,number,category)


def media_key(k):
    return f"{k.game}/{k.category}/{k.number}"


def asset_ref(k,rid):
    return f"{media_key(k)}/{rid}"


def resolve(ref, kind):
    try:
        game, category, number, rid = ref.split("/")
        k = kit(game,int(number),category)
        rid = int(rid)
    except (KeyError, TypeError, AttributeError, ValueError):
        raise ValueError(f"Invalid {kind} reference {ref!r}. Expected game/category/mission/resource.") from None
    try:
        bound=rid in k.binding
    except FileNotFoundError as exc:
        raise FileNotFoundError(f"{kind} reference {ref!r} needs the source library. {exc}") from exc
    if not bound or k.kind(rid)!=kind:
        raise ValueError(f"Missing {kind} asset {ref!r}. Choose a {kind} in {media_key(k)} or select its donor kit in the library.")
    return k,rid


def file_digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f,"sha256").hexdigest()
