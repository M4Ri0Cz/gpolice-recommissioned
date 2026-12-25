"""Map-local terrain interning for the native world, sector and lane exporters."""
from collections import defaultdict
from functools import lru_cache
import json
import struct
from types import SimpleNamespace

from assets import AssetBank, model, TYPES
from block_library import library
from construction import expand, recipe, snapshot, check_prefab
from media import CELL, u16, u32, decode_texture
from terrain import districts, district_prefix, encode_parts, location
from world_assets import rotate, placements


class Grid(bytes):
    """Private compilation IR. Extension indices refer to parents, never global slots."""
    def __new__(cls,raw,ext):
        grid=super().__new__(cls,raw)
        grid.ext=ext
        return grid


class Linked:
    game="gp2"
    group=0
    def __init__(self,grid,bank):
        self.grid=grid
        self.target=bank.target
        self.changed=bank.changed
        self.binding=bank.claimed

    def get(self,rid):
        return self.changed[rid][0] if rid in self.changed else self.target.get(rid)

    def reloc(self,rid):
        return self.changed[rid][1] if rid in self.changed else self.target.reloc(rid)

    def kind(self,rid):
        if rid not in self.changed:return self.target.kind(rid)
        return next(k for k,v in TYPES.items() if v==self.changed[rid][2]>>16)

    def resource(self,group,rid):
        return self.get(rid)

    @lru_cache(256)
    def texture(self,rid):
        return decode_texture(self,rid,0)


def mesh_ids(bank,k,rid,mesh=None):
    if rid not in k.binding or k.kind(rid)!="SHP":raise ValueError(f"Unavailable SHP {rid}")
    if not mesh and k.game=="gp2" and k.group==bank.target.group:return [rid]
    key=("terrain",k,rid,snapshot(mesh))
    if key in bank.serial:return bank.serial[key]
    raw=k.get(rid)
    if not mesh and k.game=="gp2":
        # Keep native compact pavement, plane lists, vertex lighting and detail links.
        data=bytearray(raw)
        out=bank.alloc("SHP")
        bank.serial[key]=[out]
        for at in k.reloc(rid):
            dep=u32(raw,at)
            if not dep:continue
            if k.kind(dep)=="SHP":replacement,=mesh_ids(bank,k,dep)
            elif k.kind(dep) in ("TEX","ATX"):replacement=bank.texture(k,dep)
            else:raise ValueError(f"SHP {rid} has unsupported dependency {dep}")
            struct.pack_into("<I",data,at,replacement)
        bank.write(out,"SHP",data,k.reloc(rid))
        return [out]
    if mesh:
        from block_mesh import bake
        vertices,scale,faces=bake(k,rid,mesh)
    else:vertices,scale,faces=model(k,rid)
    # An OEM shape's plane distances are fixed point with eight fractional bits.
    # Only the collision bit controls plane use. Keep custom geometry policy explicit.
    out=[]
    batch=[]
    used=set()
    def flush():
        dest=bank.mesh(k,vertices,scale,batch)
        data,refs,flags=bank.changed[dest]
        data=bytearray(data)
        if mesh and "solid" in mesh:
            if mesh["solid"]:
                struct.pack_into("<H",data,0,0x82c1)
                bounds=struct.unpack_from("<6h",data,28)
                for i in range(6):
                    axis=i//2
                    limit=bounds[axis+3] if i%2 else -bounds[axis]
                    struct.pack_into("<i",data,48+12*i,limit*scale)
        else:
            if k.game=="gp1":
                start,end=u32(raw,30),u32(raw,34)
                solid=u16(raw,2)&64
                planes=bytearray(raw[start:end])
            else:
                start=48 if u16(raw,0)&256 else 40
                solid=u16(raw,0)&64
                planes=raw[start:start+12*u16(raw,start+6)] if solid else b""
            if solid:
                if not planes or len(planes)!=12*u16(planes,6):raise ValueError(f"Unknown collider {rid}")
                struct.pack_into("<H",data,0,0x82c1)
                data[40:112]=planes
                shift=len(planes)-72
                for pos in (16,18,20,22,24):struct.pack_into("<H",data,pos,u16(data,pos)+shift)
                refs=tuple(off+shift for off in refs)
                lo=66 if k.game=="gp1" else 28
                data[28:40]=raw[lo:lo+12]
        bank.write(dest,"SHP",data,refs)
        out.append(dest)
        used.clear()
        batch.clear()
    for face in faces:
        if len(used.union(face[0]))>250 or len(batch)>=240:flush()
        batch.append(face)
        used.update(face[0])
    if batch:flush()
    if not out:raise ValueError(f"No geometry on {rid}")
    bank.serial[key]=out
    return out


def pack_light(l):
    x,y,z=[l[a] for a in "xyz"]
    if any(n%128 for n in (x,y,z)) or not (-65536<=x<65536 and -65536<=z<65536 and -262144<=y<262144):
        raise ValueError("Block lights require 128-unit steps within the packed range")
    return struct.pack("<IHH",((x//128&1023)<<22)|((y//128&4095)<<10)|(z//128&1023),l["colour"],l["radius"])


@lru_cache(maxsize=32)
def _placement_records(token):
    # Private, read-only input to Tables.add. Decode from the snapshot so
    # nested edits cannot alias a live project, or an entry in its history.
    return expand(json.loads(token))


class PlacementLayout:
    """Static cell inputs for one ordered set of resources, private to preflight."""
    def __init__(self):
        self.cells = {}
        self.slots = {}
        self.slot_bytes = b""


class Tables:
    def __init__(self,bank, *, layout=None):
        self.layout = layout
        self.recording = layout is not None and not layout.cells
        self.pending = []
        self.part_slots = {}
        self.bank=bank
        self.slots={}
        self.nodes=[{}, {}, {}]
        self.parts={p:bytearray() for p in range(20,140,4)}
        self.refs=[{}, {}, {}]
        self.floor={}
        self.lower={}
        self.memo={}
        if layout is not None and not self.recording:
            self.slots = layout.slots.copy()
            self.parts[136].extend(layout.slot_bytes)

    def slot(self,a,b=0,distance=0):
        key=(a,b,distance)
        if key not in self.slots:
            self.slots[key]=len(self.slots)
            self.parts[136].extend(struct.pack("<3I",*key))
        return self.slots[key]

    def intern(self,depth,children,objects,lights,flags,lower=None):
        parts=self.parts
        pool=self.nodes[depth]
        key=tuple(children),tuple(objects),tuple(lights),flags,lower
        if key in pool:return pool[key]
        if depth and self.recording:
            # Only first insertions consume offsets. Record their order relative
            # to each cell root, including fine nodes with sparse indices.
            self.pending.append((depth, *key))
        n=len(pool)
        # Keep byte indices semantic for the fine level, filling gaps on demand.
        if depth==2:
            n=lower
            if n==0 and n in self.lower:n=256
            while n in self.lower:n+=50
            self.lower[n]=lower
        if n>65535:raise ValueError(f"Terrain table {depth} exceeds 65536 definitions")
        pool[key]=n
        cnt=(48,52,60)[depth]
        offsets=(64,68,76)[depth]
        if len(objects)>255 or len(lights)>255 or len(parts[104])//20+len(objects)>65535 or len(parts[132])//8+len(lights)>65535:
            raise ValueError("Block placement or lamp table exceeds native limits")
        if depth==2:
            need=n+1-len(parts[cnt])
            if need>0:
                parts[cnt].extend(bytes(need))
                parts[offsets].extend(bytes(2*need))
            parts[cnt][n]=len(objects)
            struct.pack_into("<H",parts[offsets],n*2,len(parts[104])//20)
        else:
            parts[cnt].append(len(objects))
            parts[offsets].extend(struct.pack("<HH",len(parts[104])//20,flags))
            parts[108+depth*4].append(len(lights))
            parts[120+depth*4].extend(struct.pack("<H",len(parts[132])//8))
            parts[132].extend(b"".join(lights))
            for i,(child,b,overlay,dy) in enumerate(children):
                if child>255:self.refs[depth+1][n,i]=child
                parts[(24,32)[depth]].extend((child&255,b&255))
                if depth:
                    parts[44].append(overlay)
                    if dy:self.floor[n,i]=dy
        parts[104].extend(b"".join(objects))
        return n

    def cell(self, key, design, extras, lamps):
        if self.layout is None:
            return self.add(design, extras, lamps)
        if self.recording:
            root = self.add(design)
            self.layout.cells[key] = (tuple(self.pending), root)
            self.pending.clear()
        else:
            children, root = self.layout.cells[key]
            for args in children:
                self.intern(*args)
        # Map props and lamps extend only depth zero. Deduplication may
        # change at *any* root, shifting even the later child offsets. Pack
        # the entire stream in order and enforce the same native limits.
        children, objects, lights, flags = root
        return self.intern(0, children, objects + tuple(extras), lights + tuple(lamps), flags)

    def resolve_part(self, v):
        # The bank and slot numbering belong to this Tables instance. Reuse
        # only unmodified sources with the same alternate and switch distance.
        alt, distance = v.get("alt", 0), v.get("distance", 0)
        key = v["source"], alt, distance
        reuse = self.recording and v.get("mesh") is None
        if reuse and key in self.part_slots:
            return self.part_slots[key]
        name, rid = v["source"].split("/")
        k = library(name)
        if alt:
            alt, = mesh_ids(self.bank, k, alt)
        slots = tuple(self.slot(dest, alt, distance)
                      for dest in mesh_ids(self.bank, k, int(rid), v.get("mesh")))
        if reuse:
            self.part_slots[key] = slots
        return slots

    def add(self,design,extras=(),lamps=(), *, preview=False):
        cache=snapshot(design),tuple(extras),tuple(lamps)
        if cache in self.memo:return self.memo[cache]
        # Preview already expands visible recipes. Share only exact snapshots
        # with preflight, never a display grid or a hidden-part substitution.
        share = (self.recording or preview) and len(cache[0]) <= 32768
        records = _placement_records(cache[0]) if share else expand(design)
        objs=defaultdict(list)
        bulbs=defaultdict(list)
        for path,v in records.items():
            owner="block" if path.startswith("add/") else path.rsplit("/",2)[0]
            if v["kind"]=="light":bulbs[owner].append(pack_light(v))
            if v["kind"]!="part":continue
            try:
                for slot in self.resolve_part(v):
                    objs[owner].append(struct.pack("<3iHHI",v["x"],v["y"],v["z"],v["yaw"],slot,v.get("flags",0)))
            except (KeyError,IndexError,ValueError,struct.error) as e:
                raise ValueError(f"{design['source']} · {path} · {v['source']} · {e}") from e
        objs["block"].extend(extras)
        bulbs["block"].extend(lamps)
        def node(depth,path,children=(),lower=None):
            flags=records[path]["flags"]
            if depth==0 and any(k.startswith(("m/","f/")) for k in design["patches"]):flags&=~32
            if depth==1 and objs[path] and any(k.startswith(path+"/part/") for k in design["patches"]):flags&=~2
            if depth == 0 and self.recording:
                return tuple(children), tuple(objs[path]), tuple(bulbs[path]), flags
            return self.intern(depth,children,objs[path],bulbs[path],flags,lower)
        children=[]
        for i in range(16):
            fine=[]
            for j in range(4):
                path=f"f/{i}/{j}"
                part=records[path]
                src=int(part["source"].split("/")[1])
                lower=(src-1)%50+1 if src else 0
                n=node(2,path,lower=lower)
                if not 0<=part["height"]<=63 or not 0<=part["turn"]<4 or not 0<=part["direction"]<4 or not 0<=part["upper"]<=8:
                    raise ValueError(f"{path} unsupported pavement or road heading")
                fine.append((n,part["height"]*4+part["turn"],part["upper"]*4+part["direction"],part["floor"]))
            path=f"m/{i}"
            m=records[path]
            if not -32<=m["height"]<=31 or not 0<=m["turn"]<4:raise ValueError(f"{path} sub-block elevation or turn out of range")
            children.append((node(1,path,fine),m["height"]*4+m["turn"],0,0))
        result=node(0,"block",children)
        self.memo[cache]=result
        return result

    def finish(self,header):
        if self.recording:
            self.layout.slots = self.slots
            self.layout.slot_bytes = bytes(self.parts[136])
        struct.pack_into("<I",header,12,len(self.slots))
        header[16:20]=bytes(len(self.parts[t])%256 for t in (48,52,56,60))
        encode_parts(header,self.parts)
        self.bank.capacity=tuple(map(len,self.nodes))
        self.bank.extended=bool(any(self.refs) or self.floor)
        if not self.bank.extended:return bytes(header)
        return Grid(header,(*self.refs,self.floor,self.lower))


def rebuild(k,p,bank, *, layout=None):
    regions=districts(k,p)
    header,rel=district_prefix(k,p,regions)
    tables=Tables(bank, layout=layout)
    extra=defaultdict(list)
    lamps=defaultdict(list)
    for kind in ("props","lamps"):
        for o in p.get(kind,{}).values():
            i,j=location(regions,o["x"],o["z"])
            r=regions[i]
            key=f"{i}/{j}"
            _,turn,level=p["cells"].get(key,[0,0,0])
            x,z=rotate(o["x"]-r.x-(j%r.columns)*CELL-65536,o["z"]-r.z-(r.rows-j//r.columns)*CELL+65536,-turn*16384)
            y=o["y"]-2048*level
            if kind=="lamps":
                lamps[key].append(pack_light(dict(o,x=x,y=y,z=z)))
            else:
                for rid in bank.shapes(o["asset"]):
                    extra[key].append(struct.pack("<3iHHI",x,y,z,(o["yaw"]-turn*16384)%65536,tables.slot(rid),0))
    for i,r in enumerate(regions):
        a=u32(header,u32(header,4)+4*i)
        start=a+28+len(r.gate_records)+len(r.link_records)
        if str(i) in p["skies"]:header[a+16:a+19]=bytes(p["skies"][str(i)])
        for which,at in (("gate",a+28),("exit",a+28+len(r.gate_records))):
            for j in range(len(r.gate_records)//16):
                v=p["gates"].get(f"{i}/{which}/{j}")
                if v:struct.pack_into("<3iBBH",header,at+j*16,*v)
        for j in range(r.columns*r.rows):
            key=f"{i}/{j}"
            _,turn,level=p["cells"].get(key,[0,0,0])
            link=p["blocks"].get(key,{}).get("link")
            if link:check_prefab(link)
            n=tables.cell(key,recipe(p,key),extra[key],lamps[key])
            if n>255:tables.refs[0][r.x,r.z,j]=n
            struct.pack_into("<Bb",header,start+2*j,n&255,level*4+turn)
    return tables.finish(header),rel


@lru_cache(100)
def preview(token):
    from custom_maps import CITY
    bank=AssetBank(CITY)
    tables=Tables(bank)
    tables.add(json.loads(token), preview=True)
    return Linked(tables.finish(bytearray(CITY.grid[:u32(CITY.grid,20)])),bank)


def display(k,tile,detail):
    if isinstance(detail,str):return preview(detail),0,()
    return k,tile,detail
