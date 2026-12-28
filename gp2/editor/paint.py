"""Stable face bindings on placed scenery. No disk paths in map payloads."""
from base64 import b64encode, b64decode
from copy import deepcopy
from functools import lru_cache
import struct

from assets import model, resolve
from project_storage import require, digest, read, local, META, encode, decode, MANIFEST
import stills


class Map(dict):
    """All tabs and history entries share a folder, even across a source replacement."""
    def __init__(self, data, folder=None):
        super().__init__(data)
        self.folder = folder
        self.frozen = {}

    def __deepcopy__(self, memo):
        other = Map(deepcopy(dict(self), memo), self.folder)
        other.frozen = self.frozen
        return other


def uses(p):
    for key,obj in p.get("props",{}).items():
        for face,binding in obj.get("paint",{}).items():
            yield key,face,binding[0]


def required(p):
    return sorted({key for _,_,key in uses(p)})


def revision(p):
    if not isinstance(p, Map) or not (keys:=required(p)):
        return ""
    if p.folder:
        return tuple((s["meta"]["id"], s["meta"]["sha256"], tuple(sorted(s["meta"]["settings"].items())))
                     for s in p.folder.doc["sources"] if s["meta"]["id"] in keys)
    return tuple((k,p.frozen[k][0]["meta"]["sha256"],tuple(sorted(p.frozen[k][0]["meta"]["settings"].items()))) for k in keys)


def original(p,key):
    if isinstance(p,Map) and p.folder:
        folder = p.folder
        folder.fresh()
        index = folder.index or folder.scan()
        index.walk([key], True)
        require(key in index.entries,"Missing project texture · restore its reference")
        item = index.entries[key]
        path = item["path"]
        require(decode(read(local(folder.root,path+META),65536))==item["meta"],
                f"{path} · metadata changed, refresh and relink")
        data = read(local(folder.root,path),stills.LIMIT)
    else:
        require(isinstance(p,Map) and key in p.frozen, "Open this map in its original project folder")
        item,data = p.frozen[key]
    require(digest(data)==item["meta"]["sha256"], "Source changed · refresh and reimport")
    return item,data


def products(p):
    out = {}
    total = 0
    for key in required(p):
        item,data = original(p,key)
        meta = item["meta"]
        *_,w,h,_ = stills.preflight(data,meta["settings"])
        total += w*h*8 + len(data)
        require(total <= stills.BUDGET,"Bound stills exceed 64 MiB · resize or remove an assignment")
        out[key] = stills.product(data,meta)
    return out


def private_data(p):
    payload = dict(p)
    if keys:=required(p):
        sources = payload["_stills"] = {}
        for key in keys:
            item,data = original(p,key)
            sources[key] = [item,b64encode(data).decode("ascii")]
    return payload


def thaw(data):
    from portable import identity, metadata, source_name
    frozen = data.pop("_stills")
    require(isinstance(frozen,dict) and len(frozen)<=256, "Invalid snapshot sources")
    p = Map(data)
    for key,pair in frozen.items():
        require(isinstance(pair,list) and len(pair)==2 and isinstance(pair[0],dict)
                and set(pair[0])=={"path","meta"} and isinstance(pair[1],str), "Malformed snapshot source")
        item,text = pair
        source_name(item["path"])
        require(metadata(item["meta"])["id"]==identity(key), "Snapshot texture ID differs")
        raw = b64decode(text,validate=True)
        require(len(raw)<=stills.LIMIT and digest(raw)==item["meta"]["sha256"], "Damaged snapshot texture")
        p.frozen[key] = item,raw
    return p


@lru_cache(maxsize=256)
def faces(asset):
    src,rid = resolve(asset,"SHP")
    return model(src,rid)[2]


def validate(obj,version):
    from portable import identity
    paints = obj.get("paint",{})
    require(isinstance(paints,dict) and len(paints)<=4096 and (version>=2 or "paint" not in obj),
            "Project stills need a combined City or Orbital map")
    if not paints:
        return
    source = faces(obj["asset"])
    for f,b in paints.items():
        require(isinstance(f,str) and f.isdecimal() and len(f)<=6 and f==str(int(f)) and
                int(f)<len(source) and source[int(f)][1] is not None,
                "Missing textured face · restore the original scenery model")
        require(isinstance(b,list) and len(b) in (7,8) and (len(b)==7 or b[7] in (0,1)) and all(type(v) is int for v in b[1:]) and
                0<=b[1]<=3 and b[2] in (0,1) and b[3] in (0,1) and 1<=b[4]<=800 and
                all(-800<=v<=800 for v in b[5:7]), "Invalid texture transform")
        identity(b[0])
        if len(b)==8 and b[7]:face_uv(obj["asset"],int(f),b)


def triangles(asset, mat):
    return [i for i,(vertices,m,*_) in enumerate(faces(asset)) if m==mat
            for _ in range(len(vertices)-2)]


def coordinates(uv, binding):
    _,turn,fx,fy,scale,dx,dy = binding[:7]
    if len(binding)==8 and binding[7]:
        uv=list(uv)
        for axis in (0,1):
            values=uv[axis::2]
            lo,hi=min(values),max(values)
            require(hi>lo,"Cannot fit a collapsed UV axis")
            uv[axis::2]=[(v-lo)/(hi-lo) for v in values]
    result = []
    for x,y in zip(uv[::2],uv[1::2]):
        if fx: x=1-x
        if fy: y=1-y
        for _ in range(turn):
            x,y = y,1-x
        result.extend((x*scale/100+dx/100, y*scale/100+dy/100))
    return result


def face_uv(asset, i, binding):
    src,_ = resolve(asset,"SHP")
    _,mat,uv,_ = faces(asset)[i]
    if src.game=="gp2":
        from assets import first_frame
        w,h,_ = src.texture(first_frame(src,mat))
        uv = [v+.5/(h if j%2 else w) for j,v in enumerate(uv)]
    return coordinates(uv,binding)


def install(bank,p):
    bank.stills = {}
    bank.face_uv = {}
    for key,t in products(p).items():
        pal = bank.write(bank.alloc("PAL"),"PAL",t.palette) if t.palette else 0
        bmp = bank.write(bank.alloc("BMP"),"BMP",t.bitmap)
        data = bytearray(t.descriptor)
        struct.pack_into("<II",data,16,pal,bmp)
        bank.stills[key] = bank.write(bank.alloc("TEX"),"TEX",data,(16,20) if pal else (20,))
    bank.changed.face_uv = bank.face_uv


def shapes(bank,obj):
    """Clone the already-linked SHP records. Preserve planes, normal tables and vertex order."""
    from world_assets import polygons
    asset = obj["asset"]
    original_ids = bank.shapes(asset)
    if not obj.get("paint"):
        return original_ids
    result = []
    offset = 0
    for rid in original_ids:
        if rid in bank.changed:
            raw,refs,_ = bank.changed[rid]
        else:
            raw,refs = bank.target.get(rid),bank.target.reloc(rid)
        data = bytearray(raw)
        overrides = {}
        records = polygons(data,set(refs))
        for i,(at,kind,_) in enumerate(records):
            number = offset+i
            binding = obj["paint"].get(str(number))
            if binding:
                require(kind in (2,6), "Scenery material changed · inspect the face again")
                struct.pack_into("<I",data,at+4,bank.stills[binding[0]])
                overrides[i] = face_uv(asset,number,binding)
        offset += len(records)
        if overrides:
            rid = bank.write(bank.alloc("SHP"),"SHP",data,refs)
            bank.face_uv[rid] = overrides
        result.append(rid)
    require(offset==len(faces(asset)), "Unsupported split mesh · face order differs")
    return result


def check_counts(bank):
    if not getattr(bank,"stills",None):
        return
    from assets import TYPES
    from collections import Counter
    counts = Counter(bank.target.kind(i) for i in bank.target.binding if i not in bank.changed)
    codes = Counter(info[2]>>16 for info in bank.changed.values())
    for k in ("SHP","TEX","ATX"):
        counts[k] += codes[TYPES[k]]
    require(counts["SHP"]<=8192 and counts["TEX"]+counts["ATX"]<=8192,
            "World needs over 8192 textures or models · remove a placement or texture")


def use_lines(folder,key,overrides=None):
    lines = []
    for m in folder.doc["missions"]:
        p = (overrides or {}).get(m["id"])
        if p is None:
            p = decode(read(local(folder.root,m["path"]),8<<20))
        for owner,face,k in uses(p):
            if k==key:
                lines.append(f'{m["path"]} · {owner} · face {face}')
    return lines


def batches(asset, bindings, source):
    """Preserve source grouping and triangle order. Overrides split only painted instances."""
    result = {}
    for mat,rows in source.items():
        if mat is None:
            result[mat] = rows
            continue
        start = 0
        for i in dict.fromkeys(triangles(asset,mat)):
            n = 3*(len(faces(asset)[i][0])-2)
            data = rows[start:start+n]
            start += n
            binding = bindings.get(str(i))
            if binding:
                uv = face_uv(asset,i,binding)
                data = data.copy()
                for j,corner in enumerate((0,1,2,0,2,3)[:n]):
                    data[j,3:5] = uv[corner*2:corner*2+2]
            result[mat,i,binding[0] if binding else None] = data
        require(start==len(rows), "Scenery draw and face list disagree")
    return result


def pick(p, hit):
    b = hit.batch
    require(b.kind=="shape" and b.owner in p["props"] and not b.locked and b.material is not None,
            "Aim at a textured polygon on an unlocked placed scenery object")
    obj = p["props"][b.owner]
    mesh,face = b.mesh if isinstance(b.mesh,tuple) else (b.mesh,None)
    require(resolve(obj["asset"],"SHP")== (b.library,mesh), "Model changed · inspect again")
    if face is None:
        face = triangles(obj["asset"],b.material)[hit.triangle]
    require(faces(obj["asset"])[face][1]==b.material, "Material changed · inspect again")
    return b.owner,face


def scope(p,owner,face,mode,selected=()):
    obj=p["props"][owner]
    asset=obj["asset"]
    material=faces(asset)[face][1]
    if mode==0:
        return [(owner,str(face))]
    result=[]
    for k,o in p["props"].items():
        if mode in (1,2) and k!=owner or mode==3 and k not in selected:
            continue
        if o["asset"].rsplit("/",1)[0]!=asset.rsplit("/",1)[0]:
            continue
        for i,(_,mat,*_) in enumerate(faces(o["asset"])):
            if mat is not None and (mode==2 or mat==material):
                result.append((k,str(i)))
    return result


def bind(p,targets,binding):
    for owner,f in targets:
        o=p["props"][owner]
        if binding:
            o.setdefault("paint",{})[f]=list(binding)
        elif "paint" in o:
            o["paint"].pop(f,None)
            if not o["paint"]: del o["paint"]


def snapshot_asset(folder,path):
    from project_storage import current
    return (folder.raw,{name:current(local(folder.root,name)) for name in (path,path+META)})


def restore_asset(folder,expected,desired):
    """Compare-and-swap one conversion, never a later mission or sidecar edit."""
    from project_storage import locked,commit
    from portable import validate
    require(folder.raw==expected[0], "Project changed since import · history stopped")
    with locked(folder.root):
        folder.fresh()
        doc=validate(decode(desired[0]))
        commit(folder.root,{**desired[1],MANIFEST:desired[0]},
               {**{n:digest(raw) for n,raw in expected[1].items()},MANIFEST:digest(expected[0])})
    folder.raw,folder.doc,folder.index=desired[0],doc,None


def validate_replacement(folder,revisions,key,raw,cfg):
    """Link the proposed source without touching the manifest or the current file."""
    from build import linked_assets
    from portable import Folder
    fresh=Folder(folder.root/MANIFEST)
    require(fresh.raw==folder.raw,"Project changed during conversion")
    entry=deepcopy(next(s for s in fresh.doc["sources"] if s["meta"]["id"]==key))
    entry["meta"].update(settings=cfg,sha256=digest(raw))
    for m in fresh.doc["missions"]:
        saved=fresh.load(m["id"])[0]
        pending=revisions.get(m["id"])
        for p in ([saved,pending] if pending and pending!=saved else [saved]):
            if key not in required(p):continue
            trial=Map(dict(p))
            trial.frozen={i:((entry,raw) if i==key else original(p,i)) for i in required(p)}
            linked_assets(trial)


def replacement_budget(folder,revisions,key,size,cfg,w,h):
    """Check saved uses as well as pending edits in every open project tab."""
    from portable import Folder
    fresh = Folder(folder.root/MANIFEST)
    require(fresh.raw==folder.raw, "Project changed during conversion")
    for m in folder.doc["missions"]:
        for p in (fresh.load(m["id"])[0], revisions.get(m["id"])):
            if p is None or key not in required(p):
                continue
            total = w*h*8 + size
            for other in required(p):
                if other!=key:
                    item,data=original(p,other)
                    *_,a,b,_=stills.preflight(data,item["meta"]["settings"])
                    total+=a*b*8+len(data)
            require(total<=stills.BUDGET,m["path"]+" · bound stills would exceed 64 MiB")
            check_budget(p,cfg["target"],w,h,key)


def check_budget(p,target,w,h,replacing=None):
    from project import source
    from build import linked_assets
    require(p["version"]>=2, "Use a combined City or Orbital project")
    k=source(p)
    if replacing:
        p=deepcopy(p)
        bind(p,[(o,f) for o,f,k in uses(p) if k==replacing],None)
    bank=linked_assets(p)
    slots=sum(i>=26000 for i in bank.claimed)
    left=65536-26000-slots
    require(left>=(3 if target=="Classic" else 2), "Insufficient free resource IDs for the new texture")
    count=sum(k.kind(i) in ("ATX","TEX") for i in k.binding)
    count+=sum(info[2]>>16 in (118,2273) for rid,info in bank.changed.items() if rid not in k.binding)
    require(count<8192, "No free world material slots")
    require(w*h*8<=stills.BUDGET,"Runtime image exceeds the still texture budget")
    return left,8192-count
