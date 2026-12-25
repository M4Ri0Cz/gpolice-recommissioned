"""Media-derived city catalogue. All edge coordinates face north before comparison."""
from collections import Counter, defaultdict
from functools import lru_cache
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import struct
import tempfile

from media import Kit, kit, pc, pal, u16, u32

SIDES = "NESW"
STEP = ((0,-1),(1,0),(0,1),(-1,0))
EXTRA = (9910,9918,9925,9927,9929,9932,9935,9943,9976,9978,9981)


class GridKit(Kit):
    @property
    def group(self):
        return self.number if self.game == "gp2" else pc().ids[f"RDA {self.category}{self.number}"]

    @property
    def grid_id(self):
        return 4872 if self.game == "gp2" else pc().ids["GRD Dome"]


@lru_cache(None)
def library(name):
    if name == "Flat":
        from custom_maps import CITY
        return CITY
    m = re.fullmatch(r"([PW])-(M|REC|S|T|B|G)([1-9][0-9]{0,4})", name)
    if not m:
        raise ValueError(f"Unknown terrain library {name}")
    game, tag, n = m.groups()
    n = int(n)
    if tag == "M":
        return kit("gp1" if game=="P" else "gp2", n)
    if game == "W" and tag == "B":
        return kit("gp2", n, "bonus")
    if game=="W" and tag=="G" and n in EXTRA:
        return GridKit("gp2", n, tag)
    if game=="P" and tag in ("S","T","REC") and f"RDA {tag}{n}" in pc().ids:
        return GridKit("gp1", n, tag)
    raise ValueError(f"Unknown terrain source {name}")


def sources():
    for name in pc().names:
        if re.fullmatch(r"RDA (M|S|T|REC)[1-9][0-9]*",name):
            key="P-"+name[4:]
            k=library(key)
            if pc().root[k.group]>257 and k.grid:
                yield key
    from media import routes
    for route in routes():
        if route.grid_id is not None:
            yield "W-"+("M" if route.category=="story" else "B")+str(route.number)
    for g in EXTRA:
        yield f"W-G{g}"


def counts(k):
    return tuple(n or 256 for n in k.grid[16:20:1])[:2]+(k.grid[19] or 256,)


def donor(ref, depth=0):
    name, slot=ref.split("/")
    k=library(name)
    slot=int(slot)
    if not k.grid or not 0<=slot<counts(k)[depth] or (name=="Flat" and slot):
        raise ValueError(f"Unavailable terrain {ref}")
    return k,slot


@lru_cache(None)
def rules():
    from pal_disc import checked_member
    d=pal()
    with d.track.open("rb") as f:
        b=checked_member(f,d.files,"GP3DGR.BIN",340240,
            "d5e6880c4e152b67cc5db4f6be32eaf2cb06217f6e6a7c2867c68643c58932ec")
    return [b[0x488a8+i*52:0x488a8+(i+1)*52] for i in range(114)]


def manoeuvres(code,turn,x,z):
    for _ in range(turn):
        x,z=3-z,x
    start=(x*4+z)*3
    return tuple((d&207)|((d+16*turn)&48) for d in rules()[code][start:start+3] if d&15)


@lru_cache(16384)
def stripe(row):
    floor=[]
    lanes=set()
    for i,(a,r,h,b,t,y) in enumerate(row):
        floor.append((a if 2<=a<=40 else int(bool(a)), r if 2<=a<=40 else 0,h,b,t if b else 0,y if b else 0))
        for code,turn,level in ((a,r,h),(b,t,y)):
            if not code:continue
            for x in range(4):
                for d in manoeuvres(code,turn,x,3):
                    if d&16:continue
                    grade=0
                    if code in (56,57,58):
                        grade=1 if code==58 or (code==56 and turn==d>>4&3) else -1
                        if d&32:grade=-grade
                    lanes.add((4*i+x,(d>>4)&3,level+grade))
    return tuple(floor),tuple(sorted(lanes))


def edges(roads):
    result=[]
    for side in range(4):
        row=[]
        for i in range(8):
            x,z=((i,7),(7,7-i),(7-i,0),(0,i))[side]
            a,r,h,b,t,y=roads[x,z]
            row.append((a,(r-side)%4,h//2048 if h%2048==0 else h/2048,b,(t-side)%4,y//2048))
        result.append(stripe(tuple(row)))
    return tuple(result)


def opposite(edge):
    floor,lanes=edge
    return (tuple((a,(r+2)%4 if 2<=a<=40 else 0,h,b,(t+2)%4 if b else 0,y)
                  for a,r,h,b,t,y in reversed(floor)),
            tuple(sorted((31-i,(d+2)%4,h) for i,d,h in lanes)))


@lru_cache(8192)
def normalise(edge,kind):
    data=edge[kind]
    if not data:return (),0
    height=min(v[2] for v in data)
    if kind:return tuple((x,d,h-height) for x,d,h in data),height
    return tuple((a,r,h-height,b,t,y-height if b else 0) for a,r,h,b,t,y in data),height


def contacts(k):
    pairs=Counter()
    for reg in k.regions:
        cells=list(struct.iter_unpack("<Bb",reg.cells))
        for j,(a,r) in enumerate(cells):
            for side,index in ((1,j+1),(2,j+reg.columns)):
                if index>=len(cells) or side==1 and index%reg.columns==0:continue
                b,t=cells[index]
                delta=(t>>2)-(r>>2)
                pairs[a,(side-r)%4,b,(t-r)%4,delta]+=1
                pairs[b,(side+2-t)%4,a,(r-t)%4,-delta]+=1
    return pairs


@lru_cache(512)
def digest(k):
    # Binding locations alone cannot distinguish revisions of external media.
    h=sha256(k.grid)
    for rid in sorted(k.binding):
        h.update(struct.pack("<I",rid))
        h.update(k.get(rid))
    return h.hexdigest()


def signatures(k):
    """Hash referenced hierarchy, raw flags, placements, lamps and recursive resources."""
    g=k.grid
    addr = {p:u32(g,p) for p in range(4,140,4)}.__getitem__
    kind = lru_cache(None)(k.kind)
    @lru_cache(None)
    def leaf(rid):
        return sha256(k.get(rid)).digest()

    @lru_cache(None)
    def resource(rid):
        raw=k.get(rid)
        h=sha256(raw)
        for at in k.reloc(rid):
            dep=u32(raw,at)
            if dep and dep in k.binding and kind(dep) in ("TEX","ATX","SHP","BMP","PAL"):
                if dep!=rid:h.update(resource(dep))
            elif dep in k.binding:
                h.update(leaf(dep))
        return h.digest()

    @lru_cache(None)
    def node(depth,n):
        h=sha256(bytes([depth]))
        if depth<2:
            start=addr((24,32)[depth])+n*(32,8)[depth]
            for idx,turn in struct.iter_unpack("<BB",g[start:start+(32,8)[depth]]):
                h.update(bytes([turn])+node(depth+1,idx))
            for p,stride in (((36,10),) if not depth else ((28,32),(40,10),(44,4))):
                h.update(g[addr(p)+stride*n:addr(p)+stride*(n+1)])
            lamp=addr(132)+8*u16(g,addr(120+depth*4)+n*2)
            h.update(g[lamp:lamp+8*g[addr(108+depth*4)+n]])
        else:
            h.update(bytes([(n-1)%50+1 if n else 0]))
        p=addr((64,68,76)[depth])+n*(4,4,2)[depth]
        if depth<2:h.update(g[p+2:p+4])
        start=addr(104)+u16(g,p)*20
        for i in range(g[addr((48,52,60)[depth])+n]):
            a=start+i*20
            h.update(g[a:a+14]+g[a+16:a+20])
            index=u16(g,a+14)
            if index>=addr(12):
                raise ValueError(f"GRD model slot {index} exceeds table bounds")
            slot=addr(136)+12*index
            u32(g,slot+8)  # a complete model binding must be present
            h.update(g[slot:slot+12])
            for rid in struct.unpack_from("<2I",g,slot):
                if rid in k.binding and rid:h.update(resource(rid))
        return h.digest()

    def release():
        node.cache_clear()
        resource.cache_clear()
        leaf.cache_clear()
        kind.cache_clear()
    node.release = release
    return node


def block_summaries(g):
    """Count models and nonzero lamps without building any world-space mesh poses.

    Only stock libraries enter this path. Reuse each oriented 2x2 pavement
    pattern across the 4x4 sub-blocks. Keep road heights in native units.
    """
    ptr = {i: u32(g,i) for i in range(4,140,4)}

    def lights(depth, tile):
        start = ptr[132] + 8*u16(g, ptr[120+4*depth] + 2*tile)
        return sum(bool(u16(g,start+8*i+6)) for i in range(g[ptr[108+4*depth]+tile]))

    @lru_cache(None)
    def medium(tile, turn):
        models = g[ptr[52]+tile]
        cells = []
        for i in range(4):
            fine, packed = struct.unpack_from("<BB",g,ptr[32]+8*tile+2*i)
            models += g[ptr[60]+fine]
            deck = g[ptr[44]+4*tile+i]
            x,z = i%2, 1-i//2
            for _ in range(turn):
                x,z = z,1-x
            cells.append((x,z, (fine-1)%50+1 if fine else 0, (turn+packed)&3,
                          50+(deck>>2) if deck else 0, (turn+deck)&3, (packed>>2)*2048))
        return models, lights(1,tile), cells

    def summary(n):
        models, lamps, roads = g[ptr[48]+n], lights(0,n), {}
        for i,(tile,packed) in enumerate(struct.iter_unpack("<Bb",g[ptr[24]+32*n:ptr[24]+32*n+32])):
            count, lit, cells = medium(tile, packed&3)
            models += count
            lamps += lit
            x,z,y = 2*(i%4), 6-2*(i//4), (packed>>2)*2048
            for dx,dz,f,r,b,t,rise in cells:
                roads[x+dx,z+dz] = (f,r,y,b,t,y+rise)
        return models, lamps, roads
    return summary


def scan(name):
    k=library(name)
    node=signatures(k)
    summary=block_summaries(k.grid)
    uses=Counter(b for reg in k.regions for b in reg.cells[::2])
    rows=[]
    for n in range(k.block_count):
        models,lamps,roads=summary(n)
        e=edges(roads)
        upper={v[3] for v in roads.values() if v[3]}
        exits=sum(bool(l) for f,l in e)
        tags=["open ground","end","straight" if (bool(e[0][1])==bool(e[2][1])) else "corner","junction","crossing"][exits]
        if any(v[0] in (33,34) for v in roads.values()):tags+=" gate-code"
        if any(not v[0] for v in roads.values()):tags+=" void"
        if any(v[3] and 2<=v[0]<=40 for v in roads.values()):tags+=" two-level"
        if len({v[2] for v in roads.values()})>1:tags+=" steps"
        if upper:tags+=" bridge elevated"
        if upper&{56,57,58}:tags+=" ramp"
        if not uses[n]:tags+=" unused"
        if lamps:tags+=" lights"
        if not models:tags+=" empty void"
        rows.append([node(0,n).hex(),uses[n],models,lamps,tags,e])
    result = dict(rows=rows,original=[[*a,count] for a,count in contacts(k).items()],
                parts=[[node(d,n).hex() for n in range(counts(k)[d])] for d in (1,2)],
                fingerprint=digest(k))
    node.release()
    return result


def freeze(value):
    return tuple(map(freeze,value)) if isinstance(value,list) else value


class Index:
    def __init__(self):
        self.rows={}
        self.groups=defaultdict(list)
        self.by_profile=defaultdict(list)
        self.original=defaultdict(dict)
        self.parts=[{},{}]
        self.fingerprints={}
        self.errors={}
        self.cache_errors={}

    def add(self,name,data):
        self.fingerprints[name]=data["fingerprint"]
        for d,values in enumerate(data["parts"]):
            self.parts[d].update((f"{name}/{i}",v) for i,v in enumerate(values))
        for n,(key,uses,models,lights,tags,sides) in enumerate(data["rows"]):
            ref=f"{name}/{n}"
            sides=freeze(sides)
            self.rows[ref]=(key,uses,models,lights,tags,sides)
            self.groups[key].append(ref)
            if not models:continue
            for side,edge in enumerate(sides):
                for kind in (0,1):
                    pattern,height=normalise(edge,kind)
                    if pattern:self.by_profile[kind,pattern].append((ref,side,height))
        for a,side,b,turn,h,count in data["original"]:
            self.original[f"{name}/{a}",side][f"{name}/{b}",turn,h]=count

    def build(self,progress=lambda *a:None,cancel=lambda:False,cache=True):
        folder=Path(os.environ.get("XDG_CACHE_HOME",Path.home()/".cache"))/"gped"/"blocks-5"
        names=list(sources())
        for number,name in enumerate(names):
            if cancel():return
            progress(number,len(names),name)
            try:
                fingerprint = digest(library(name))
                path = folder/(fingerprint+".json")
                data = None
                if cache and path.is_file():
                    try:
                        raw = path.read_bytes()
                        # Older clients ignore the extra top-level field.
                        # A missing or damaged checksum costs one fresh scan.
                        body, _, tail = raw.rpartition(b',"checksum":"')
                        if body and tail == sha256(body).hexdigest().encode()+b'"}':
                            entry = json.loads(raw)
                            if entry.get("fingerprint") == fingerprint:
                                data = entry
                    except (ValueError,OSError):
                        pass
                if data is None:
                    data = scan(name)
                    if cache:
                        temp = None
                        try:
                            folder.mkdir(parents=True,exist_ok=True)
                            body = json.dumps(data,separators=(",",":")).encode()[:-1]
                            with tempfile.NamedTemporaryFile("wb",dir=folder,delete=False) as f:
                                temp = Path(f.name)
                                f.write(body+b',"checksum":"'+sha256(body).hexdigest().encode()+b'"}')
                            os.replace(temp,path)
                        except OSError as exc:
                            # Cache storage is optional. The validated library is still usable.
                            self.cache_errors[name] = str(exc)
                        finally:
                            if temp is not None:
                                try:
                                    temp.unlink(missing_ok=True)
                                except OSError as exc:
                                    self.cache_errors[name] = str(exc)
                self.add(name,data)
            except (OSError,KeyError,ValueError,IndexError,struct.error) as exc:
                self.errors[name]=str(exc)
        return self

    def candidates(self,constraints,lock=None,exhaustive=False):
        """Each anchor gives source, world side, turn, base and optional edited edges."""
        common=None
        for ref,side,turn,base,edited in constraints:
            local=(side-turn)%4
            edge=opposite((edited or self.rows[ref][-1])[local])
            hits=defaultdict(set)
            for kind in (0,1):
                pattern,h=normalise(edge,kind)
                if not pattern:continue
                if exhaustive:
                    pool=((r,j,y) for r,v in self.rows.items() if v[2] for j,e in enumerate(v[-1])
                          for s,y in [normalise(e,kind)] if s==pattern)
                else:pool=self.by_profile[kind,pattern]
                for r,j,y in pool:
                    level=base+h-y
                    if level==int(level) and -32<=level<=31 and lock in (None,level):
                        hits[r,(side+2-j)%4,int(level)].add(("floor","lanes")[kind])
            if not edited:
                for (r,angle,delta),count in self.original[ref,local].items():
                    level=base+delta
                    if self.rows[r][2] and -32<=level<=31 and lock in (None,level):
                        hits[r,(turn+angle)%4,level].add("original")
            if common is None:common=hits
            else:common={p:common[p]|hits[p] for p in common.keys() & hits.keys()}
        return common or {}
