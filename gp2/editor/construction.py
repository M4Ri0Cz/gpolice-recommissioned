"""Portable, local-space block recipes. The city owns poses, never donor tables."""
from copy import deepcopy
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import struct
import tempfile
from uuid import uuid4

from block_library import donor, digest, library, STEP
from media import u16,u32
from world_assets import rotate


def fresh(ref):
    return dict(source=ref, patches={})


def recipe(p,key):
    if key in p.get("blocks",{}):
        return p["blocks"][key]["recipe"]
    region=int(key.split("/")[0])
    tile=p["cells"][key][0] if key in p["cells"] else p["districts"][region]["block"]
    result=fresh(f"W-M1/{tile}" if tile else "Flat/0")
    for path,(n,r,h,*extras) in p.get("details",{}).get(key,{}).items():
        edit=dict(source=f"W-M1/{n}",turn=r,height=h)
        if extras:edit.update(upper=extras[0],direction=extras[1])
        result["patches"][path]=edit
    return result


def occupied(p,key):
    return key in p["cells"] or bool(p.get("details",{}).get(key)) or bool(
        p["districts"][int(key.split("/")[0])]["block"])


def write(p,key,design,turn=0,level=0,*,replace=False,link=None,identity=None):
    if p.get("environment")!="City":raise ValueError("Use a combined City for construction")
    if occupied(p,key) and not replace:raise ValueError(f"{key} is occupied. Choose Replace explicitly.")
    p["version"]=3
    p.setdefault("blocks",{})[key]=dict(id=identity or uuid4().hex,recipe=deepcopy(design),link=deepcopy(link))
    p["cells"][key]=[0,turn,level]
    p.get("details",{}).pop(key,None)


def edit(p,key):
    if key not in p.get("blocks",{}):
        write(p,key,recipe(p,key),*p["cells"].get(key,[0,0,0])[1:],replace=True)
    return p["blocks"][key]["recipe"]


def erase(p,key):
    for name in ("cells","details","blocks"):
        p.get(name,{}).pop(key,None)


def grid_key(p,reg,x,y):
    d=p["districts"][reg]
    if 0<=x<d["columns"] and 0<=y<d["rows"]:
        return f'{reg}/{y*d["columns"]+x}'
    raise ValueError("The target is outside this dome")


def position(p,key):
    reg,n=map(int,key.split("/"))
    w=p["districts"][reg]["columns"]
    return reg,n%w,n//w


def neighbour(p,key,side):
    r,x,y=position(p,key)
    dx,dy=STEP[side]
    return grid_key(p,r,x+dx,y+dy)


def turn_group(p,keys,steps,pivot=None,offset=(0,0),copy=False):
    # Doubled coordinates admit half-cell pivots without rounding the result.
    poses=[position(p,k) for k in keys]
    if pivot is None:
        pivot=tuple(min(a)+max(a) for a in list(zip(*poses))[1:])
    pending={}
    for key,(reg,x,y) in zip(keys,poses):
        dx,dz=rotate(2*x-pivot[0],pivot[1]-2*y,steps*16384)
        a,b=pivot[0]+dx,pivot[1]-dz
        if a%2 or b%2:raise ValueError("Half-cell offset. Pick a grid centre or grid corner as pivot.")
        dest=grid_key(p,reg,a//2+offset[0],b//2+offset[1])
        if (copy or dest not in keys) and occupied(p,dest):
            raise ValueError(f"{dest} is occupied. Move or clear it first.")
        record={field:deepcopy(p[field][key]) for field in ("cells","details","blocks") if key in p.get(field,{})}
        record.setdefault("cells",[p["districts"][reg]["block"],0,0])
        record["cells"][1]=(record["cells"][1]+steps)%4
        if copy and "blocks" in record:record["blocks"]["id"]=uuid4().hex
        pending[dest]=record
    if not copy:
        for key in keys:erase(p,key)
    for dest,record in pending.items():
        for field,value in record.items():p.setdefault(field,{})[dest]=value
    return list(pending)


def snapshot(design):
    return json.dumps(design,sort_keys=True,separators=(",",":"),allow_nan=False)


def prefab(design,name):
    refs={design["source"].split("/")[0]}
    refs.update(v["source"].split("/")[0] for v in design["patches"].values() if "source" in v)
    payload=dict(format="GPedPrefab",version=1,name=name,recipe=deepcopy(design),
                 libraries={r:digest(library(r)) for r in refs})
    return dict(payload,revision=sha256(snapshot(payload).encode()).hexdigest())


def publish(path,data):
    path=Path(path)
    if path.suffix!=".gpedprefab":raise ValueError("Use a .gpedprefab filename")
    check_shelf(data)
    if len(snapshot(data).encode())>8*1024*1024:raise ValueError("Prefab exceeds 8 MiB")
    path.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile("w",dir=path.parent,delete=False) as f:
        f.write(snapshot(data))
        f.flush()
        os.fsync(f.fileno())
    os.replace(f.name,path)


def check_prefab(data,dependencies=True):
    if not isinstance(data,dict) or data.keys()!={"format","version","name","recipe","revision","libraries"}:
        raise ValueError("Expected a single block prefab")
    if data["format"]!="GPedPrefab" or data["version"]!=1 or not isinstance(data["name"],str):
        raise ValueError("Unsupported prefab version")
    payload={k:v for k,v in data.items() if k!="revision"}
    if sha256(snapshot(payload).encode()).hexdigest()!=data["revision"]:raise ValueError("Prefab checksum mismatch")
    validate_recipe(data["recipe"])
    if dependencies and prefab(data["recipe"],data["name"])["libraries"]!=data["libraries"]:
        raise ValueError("Donor revision mismatch. Restore the original libraries or detach.")
    return data


def update(record,new):
    old=record["link"]
    if not old:raise ValueError("Unlinked instance")
    check_prefab(new)
    merged=deepcopy(new["recipe"])
    if old["recipe"]["source"]!=merged["source"] and old["recipe"]!=record["recipe"]:
        raise ValueError("Changed parent with local overrides. Unlink or revert first.")
    a,b,c=[r["patches"] for r in (old["recipe"],record["recipe"],merged)]
    for key in a.keys()|b.keys():
        if a.get(key)==b.get(key):continue
        if c.get(key) not in (a.get(key),b.get(key)):
            raise ValueError(f"Conflicting local change at {key}. Old revision retained.")
        if key in b:c[key]=deepcopy(b[key])
        else:c.pop(key,None)
    expand(merged)
    record.update(recipe=merged,link=deepcopy(new))


def validate_recipe(d):
    if not isinstance(d,dict) or set(d)!={"source","patches"} or not isinstance(d["patches"],dict):
        raise ValueError("Invalid block recipe")
    def reference(ref):
        if not isinstance(ref,str) or not re.fullmatch(r"(?:Flat|[PW]-[A-Z]{1,3}\d{1,5})/\d{1,5}",ref):
            raise ValueError("Invalid source reference")
    reference(d["source"])
    for key,v in d["patches"].items():
        if not isinstance(v,dict) or len(key)>96:raise ValueError("Invalid component edit")
        common={"hidden","locked","group"}
        if re.fullmatch(r"closure/[NESW]",key):
            if set(v)!={"reason"}:raise ValueError("Closure needs a reason")
            allowed={"reason"}
        elif re.fullmatch(r"m/\d+",key):allowed=common|{"source","turn","height"}
        elif re.fullmatch(r"f/\d+/\d+",key):allowed=common|{"source","turn","height","upper","direction","floor"}
        else:
            if key.startswith("add/") and len(key)>4:
                kind=v.get("kind")
                required={"x","y","z","kind"}|({"source","yaw"} if kind=="part" else {"colour","radius"})
                if kind not in ("part","light") or not required<=v.keys():raise ValueError(f"Incomplete component {key}")
                common.add("kind")
            else:
                match=re.fullmatch(r"(?:block|m/\d+|f/\d+/\d+)/(part|light)/\d+",key)
                if not match:raise ValueError(f"Invalid component identity {key}")
                kind=match[1]
            allowed=common|{"x","y","z","deleted"}|({"source","yaw","mesh","flags"} if kind=="part" else {"colour","radius"})
        if set(v)-allowed:raise ValueError(f"Unsupported edit at {key}")
        for field,value in v.items():
            if field=="source":reference(value)
            elif field in ("hidden","locked","deleted","solid"):
                if type(value)!=bool:raise ValueError(field)
            elif field in ("group","kind","reason"):
                if not isinstance(value,str) or len(value)>160:raise ValueError(field)
            elif field=="mesh":
                if not isinstance(value,dict) or set(value)-{"ops","solid"} or type(value.get("solid",True))!=bool:
                    raise ValueError("Invalid mesh edits")
                if not isinstance(value.get("ops"),list) or any(not isinstance(op,list) or not op or not isinstance(op[0],str) for op in value["ops"]):
                    raise ValueError("Expected a list of mesh operations")
            elif field in ("turn","height","upper","direction","x","y","z","yaw","colour","radius","floor","flags"):
                ranges={"yaw":(0,65535),"colour":(0,32767),"radius":(1,65535),"turn":(0,3),"direction":(0,3),
                        "height":(0,63) if key.startswith("f/") else (-32,31),"floor":(-65536,65536),"upper":(0,8),"flags":(0,4294967295)}
                lo,hi=ranges.get(field,(-8388607,8388607))
                if type(value)!=int or not lo<=value<=hi:raise ValueError(f"{key} {field} outside {lo}..{hi}")
            else:raise ValueError(f"Unsupported component field {field}")


def validate_blocks(p):
    if p.get("environment")!="City" or not isinstance(p.get("blocks"),dict):raise ValueError("Expected City block data")
    ids=set()
    for key,record in p["blocks"].items():
        if key not in p["cells"] or key in p.get("details",{}) or p["cells"][key][0]!=0:
            raise ValueError(f"Conflicting terrain ownership at {key}")
        if not isinstance(record,dict) or set(record)!={"id","recipe","link"}:raise ValueError("Invalid instance")
        uid=record["id"]
        if not isinstance(uid,str) or not uid or uid in ids:raise ValueError("Duplicate block identity")
        ids.add(uid)
        validate_recipe(record["recipe"])
        if record["link"] is not None:check_prefab(record["link"],False)


def compose(parent,x,y,z,yaw):
    px,py,pz,t=parent
    dx,dz=rotate(x,z,t)
    return px+dx,py+y,pz+dz,(yaw+t)%65536


def expand(design):
    """Resolve nodes by owner and ordinal, including coincident instances."""
    edits=design["patches"]
    result={}
    seen=set()
    def patch(key,base):
        seen.add(key)
        v={**base,**edits.get(key,{})}
        if not v.get("deleted"):result[key]=v
        return v

    def visit(path,depth,ref,pose):
        k,n=donor(ref,depth)
        g=k.grid
        lib="W-M1" if ref=="Flat/0" else ref.split("/")[0]
        p=lambda i:u32(g,i)
        at=p((64,68,76)[depth])+n*(4,4,2)[depth]
        flags=u16(g,at+2) if depth<2 else 0
        result[path].update(pose=pose,flags=flags)
        first=u16(g,at)
        for i in range(g[p((48,52,60)[depth])+n]):
            pos=p(104)+(first+i)*20
            x,y,z,yaw,slot,mask=struct.unpack_from("<3iHHI",g,pos)
            rid,alt,distance=struct.unpack_from("<3I",g,p(136)+12*slot)
            key=f"{path}/part/{i}"
            entry=patch(key,dict(kind="part",source=f"{lib}/{rid}",x=x,y=y,z=z,yaw=yaw,flags=mask))
            if entry["source"]==f"{lib}/{rid}":entry.update(alt=alt,distance=distance)
            entry["pose"]=compose(pose,*(entry[a] for a in ("x","y","z","yaw")))
        if depth==2:return
        start=u16(g,p(120+depth*4)+2*n)
        for i in range(g[p(108+depth*4)+n]):
            xyz,c,r=struct.unpack_from("<IHH",g,p(132)+8*(start+i))
            lamp=patch(f"{path}/light/{i}",dict(kind="light",x=((xyz>>22^512)-512)*128,
                y=(((xyz>>10&4095)^2048)-2048)*128,z=(((xyz&1023)^512)-512)*128,colour=c,radius=r))
            lamp["pose"]=compose(pose,lamp["x"],lamp["y"],lamp["z"],0)
        width=4 if depth==0 else 2
        side=32768 if depth==0 else 16384
        for i in range(width*width):
            base=p((24,32)[depth])+(n*width*width+i)*2
            idx,b=g[base:base+2]
            key=f"m/{i}" if depth==0 else f"f/{path[2:]}/{i}"
            entry=dict(kind="medium" if depth==0 else "fine",source=f"{lib}/{idx}",turn=b&3,height=b>>2)
            if depth:
                upper=g[p(44)+n*4+i]
                entry.update(upper=upper>>2,direction=upper&3,floor=0)
            elif b>=128:entry["height"]-=64
            v=patch(key,entry)
            if v.get("deleted"):raise ValueError(f"{key} needs a replacement or void")
            x=(2*(i%width)+1-width)*side//2
            z=(width-1-2*(i//width))*side//2
            y=v["floor"] if depth else v["height"]*2048
            visit(key,depth+1,v["source"],compose(pose,x,y,z,v["turn"]*16384))
    result["block"]=dict(kind="block",source=design["source"])
    visit("block",0,design["source"],(0,0,0,0))
    for path in sorted(edits.keys()-seen):
        v=edits[path]
        if path in {"closure/"+side for side in "NESW"} and set(v)=={"reason"}:continue
        if not path.startswith("add/") or v.get("kind") not in ("light","part"):
            raise ValueError(f"Missing parent for {path}. Revert this edit or restore its source.")
        if v.get("deleted"):continue
        result[path]=dict(v,pose=(v["x"],v["y"],v["z"],v.get("yaw",0)))
    return result


def roads(parts):
    out={}
    for path,v in parts.items():
        if v["kind"]!="fine":continue
        x,y,z,t=v["pose"]
        n=int(v["source"].split("/")[1])
        m=parts["m/"+path.split("/")[1]]
        out[(x+65536)//16384,(z+65536)//16384]=(
            (n-1)%50+1 if n else 0,t//16384,y,50+v["upper"] if v["upper"] or v["direction"] else 0,
            (m["pose"][3]//16384+v["direction"])%4,m["pose"][1]+v["height"]*2048)
    return out


def by_square(parts):
    return {((v["pose"][0]+65536)//16384,(65535-v["pose"][2])//16384):k
            for k,v in parts.items() if v["kind"]=="fine"}


def classic(p):
    """Export a standalone v2 document only when all City data has a v2 representation."""
    if p["version"]!=3:raise ValueError("Choose a v3 City")
    result=deepcopy(p)
    result["version"]=2
    def local(ref):
        name,n=ref.split("/")
        if name!="W-M1":raise ValueError(f"{ref} needs the combined terrain linker")
        return int(n)
    for key,record in result.pop("blocks").items():
        design=record["recipe"]
        if record["link"]:raise ValueError(f"Unlink {key} first")
        if design["source"]!="Flat/0":
            n=local(design["source"])
            if not n:raise ValueError("Original void is distinct from the flat starter")
            result["cells"][key][0]=n
        parts=expand(design)
        for path,patch in design["patches"].items():
            if path not in parts or parts[path]["kind"] not in ("medium","fine") or set(patch)-{"source","height","turn","upper","direction"}:
                raise ValueError(f"{key} · {path} requires v3")
            d=parts[path]
            val=[local(d["source"]),d["turn"],d["height"]]
            if d["kind"]=="fine":val.extend([d["upper"],d["direction"]])
            result.setdefault("details",{}).setdefault(key,{})[path]=val
    from project import validate
    from build import linked_assets
    validate(result)
    linked_assets(result)
    return result


def assembly(p,keys,anchor,name):
    """Build an atomic shelf file. Each placed member pins its own local recipe."""
    reg,x,y=position(p,anchor)
    base=p["cells"].get(anchor,[0,0,0])[2]
    members=[]
    for key in [anchor,*sorted(set(keys)-{anchor})]:
        r,a,b=position(p,key)
        if r!=reg:raise ValueError("Select blocks in a single dome")
        _,turn,level=p["cells"].get(key,[0,0,0])
        members.append([a-x,b-y,turn,level-base,prefab(recipe(p,key),f"{name} [{a-x},{b-y}]")])
    result=dict(format="GPedPrefab",version=2,name=name,members=members,base=base)
    return dict(result,revision=sha256(snapshot(result).encode()).hexdigest())


def check_shelf(data):
    if not isinstance(data,dict) or data.get("version")!=2:return check_prefab(data)
    if set(data)!={"format","version","name","members","base","revision"} or data["format"]!="GPedPrefab":
        raise ValueError("Invalid prefab assembly")
    if not isinstance(data["name"],str) or type(data["base"])!=int or not -32<=data["base"]<=31:
        raise ValueError("Invalid prefab pivot")
    if sha256(snapshot({k:v for k,v in data.items() if k!="revision"}).encode()).hexdigest()!=data["revision"]:
        raise ValueError("Assembly checksum mismatch")
    members=data["members"]
    if (not isinstance(members,list) or not 1<=len(members)<=1024 or
        any(not isinstance(v,list) or len(v)!=5 for v in members) or members[0][:2]!=[0,0]):
        raise ValueError("Invalid assembly footprint")
    seen=set()
    for a,b,t,h,item in members:
        if any(type(v)!=int for v in (a,b,t,h)) or abs(a)>31 or abs(b)>31 or not 0<=t<4 or not -32<=h+data["base"]<=31:
            raise ValueError("Invalid assembly pose")
        if (a,b) in seen:raise ValueError("Overlapping prefab members")
        seen.add((a,b))
        check_prefab(item)
    return data


def footprint(p,key,data,turn,height):
    """Return all target cells or raise before applying any change."""
    reg,x,y=position(p,key)
    delta=(turn-data["members"][0][2])%4
    result={}
    for a,b,t,h,item in data["members"]:
        u,v=rotate(a,-b,delta*16384)
        dest=grid_key(p,reg,x+u,y-v)
        if not -32<=height+h<=31:raise ValueError(f"{dest} outside the height range")
        result[dest]=(item,(t+delta)%4,height+h)
    return result


def visible_recipe(design):
    """Apply editor-only visibility without changing compiled output."""
    hidden=[k for k,v in design["patches"].items() if v.get("hidden")]
    if not hidden:return design
    result=deepcopy(design)
    for k,v in expand(design).items():
        if v["kind"] not in ("part","light"):continue
        if any(k==path or k.startswith(path+"/") or
               path.startswith("m/") and k.startswith("f/"+path[2:]+"/") for path in hidden):
            result["patches"].setdefault(k,{})["deleted"]=True
    return result
