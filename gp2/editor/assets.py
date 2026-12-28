"""Local model/texture linking and static SHP conversion for both native targets."""
from collections import defaultdict
from functools import lru_cache
import importlib.util
import json
import math
import struct
from media import ROOT, asset_ref, media_key, pc, pal, resolve, u16, u32
from world_assets import polygons, COMPACT_GROUND, COMPACT_LOD

spec=importlib.util.spec_from_file_location("gp_pc_shapes",ROOT/"tools/bundle-first-game-cockpit.py")
pc_reader=importlib.util.module_from_spec(spec)
spec.loader.exec_module(pc_reader)
COLOURS=json.loads((ROOT/"assets/cockpit/havoc-completion.json").read_text())["pc_colour_to_pal_rgb"]
TYPES={"TEX":118,"BMP":114,"PAL":116,"SHP":282,"ATX":2273}


@lru_cache(maxsize=256)
def model(k,rid):
    """Keep source-space vertices and polygon winding. UVs are normalized."""
    s=k.get(rid)
    faces=[]
    if k.game=="gp1":
        shp=pc_reader.pc_shape(s)
        vertices=shp["vertices"]; scale=shp["scale"]
        for f in shp["faces"]:
            kind=f["flags"]&7
            if kind not in (1,2,4):raise ValueError(f"{k.label(rid)} uses unsupported PC face type {kind}")
            ids=f["vertices"];mat=f.get("texture")
            if len(ids)<3:continue
            colour=COLOURS.get(str(f.get("colour")), [32,32,32])
            uv=[n/256 for n in f["uv"]] if mat else [0.]*(2*len(ids))
            if len(ids)<=4:
                faces.append((ids,mat,uv,colour))
            else:
                # OEM BSP faces are convex. Triangles share the donor corner UVs.
                for j in range(1,len(ids)-1):
                    corners=(0,j,j+1)
                    faces.append(([ids[i] for i in corners],mat,[v for i in corners for v in uv[i*2:i*2+2]],colour))
    else:
        if u16(s,0) in (COMPACT_GROUND,COMPACT_LOD):
            raise ValueError("Place pavement through its terrain block")
        scale=u16(s,2)
        vertices=[struct.unpack_from("<3h",s,u16(s,16)+8*i) for i in range(s[8])]
        for p,kind,indices in polygons(s,set(k.reloc(rid))):
            mat=u32(s,p+4) if kind in (2,6) else None
            colour=list(s[p+8:p+11]) if mat is None else [63]*3
            uv=[0.]*(2*len(indices))
            if mat is not None:
                tex=first_frame(k,mat); w,h=k.texture(tex)[:2]
                uv=[v/(h if i%2 else w) for i,v in enumerate(s[p+12:p+12+len(uv)])]
            faces.append((indices,mat,uv,colour))
    if not vertices or not faces:raise ValueError("Empty model")
    return vertices,scale,faces


def first_frame(k,rid):
    if k.kind(rid)=="ATX":
        s=k.get(rid);return u32(s,u32(s,0))
    return rid


@lru_cache(maxsize=16)
def shape_owners(k):
    actors=defaultdict(set)
    for entity in k.entities.values():
        if entity["kind"] in ("actor","player"):
            index=entity["template"]
            actors[u32(k.script,k.records[index]+12)].add(index)
    skins=defaultdict(set)
    for rid in k.binding:
        if k.kind(rid) in ("SKN","SRT"):
            data=k.get(rid)
            for at in k.reloc(rid):
                if at%20==12 and at+4<=len(data):
                    skins[u32(data,at)].add(rid)
    return actors,skins


@lru_cache(maxsize=64)
def placement_summary(source, rid, target, kind, destination_slot=False):
    """Preflight the same conversion as the compiler before enabling placement."""
    ref=asset_ref(source,rid)
    lines=[f"{ref}  →  {media_key(target)}"]
    if kind=="SHP":
        try:
            verts,_,faces=model(source,rid)
        except (ValueError,IndexError,KeyError,struct.error) as exc:
            if media_key(source)!=media_key(target) or (source.game=="gp2" and u16(source.get(rid),0) in (COMPACT_GROUND,COMPACT_LOD)):
                raise
            return "\n".join([*lines,"Existing target mesh",f"Preview unavailable · {exc}"])
        materials={mat for _,mat,_,_ in faces if mat is not None}
        lines.append(f"Static scenery  ·  {len(verts)} vertices  ·  {len(faces)} faces")
    else:
        materials={rid}
        width,height,_=source.texture(rid)
        lines.append(f"Texture  ·  {width} × {height} pixels")

    textures=set()
    for mat in sorted(materials):
        if source.kind(mat)=="ATX":
            record=source.get(mat)
            at,count,period=struct.unpack_from("<IHH",record)
            frames=[u32(record,at+8*i) for i in range(count)]
            textures.update(frames)
            unit="ms" if target.game=="gp1" else "PAL clocks"
            lines.append(f"ATX {mat}  ·  {count} frames  ·  {period} {unit} per frame")
        else:
            textures.add(mat)
    palettes=set()
    bitmaps=set()
    for tex in textures:
        data=source.get(tex)
        palettes.add(u32(data,16))
        bitmaps.add(u32(data,20))
    lines.append(f"Textures {len(textures)}  ·  palettes {len(palettes)}  ·  bitmaps {len(bitmaps)}")
    if destination_slot:
        lines.append("Existing target material slot")
    elif kind=="TEX":
        bank=AssetBank(target)
        slot=next((i for i in target.binding if target.kind(i)=="TEX"),None)
        if slot is None:
            raise ValueError("The target kit has no texture slot to replace.")
        bank.texture(source,rid,replace=slot)
        lines.append("Material replacement available")
    elif media_key(source)!=media_key(target):
        bank=AssetBank(target)
        parts=bank.shapes(ref)
        lines.append(f"Builds {len(parts)} target mesh"+("es" if len(parts)!=1 else ""))
    if kind=="SHP":
        actors,skins=shape_owners(source)
        if rid in skins or rid in actors:
            lines.append(f"Donor uses  ·  actor templates {len(actors.get(rid,()))}  ·  skin bindings {len(skins.get(rid,()))}")
        lines.append("Use the Actor tool for movement and AI. The controller supplies sound.")
    return "\n".join(lines)


def normal(points):
    a,b,c=points[:3]
    u=[b[i]-a[i] for i in range(3)];v=[c[i]-a[i] for i in range(3)]
    n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]]
    length=math.hypot(*n) or 1
    return tuple(round(16384*x/length) for x in n)


def bounds(vertices):
    axes=list(zip(*vertices))
    return [min(a) for a in axes]+[max(a) for a in axes]


class Resources(dict):
    """Optional normalised project UVs, keyed by compiled shape then polygon."""


class AssetBank:
    def __init__(self,target):
        self.target=target
        self.changed=Resources()
        self.claimed=set(target.binding)
        self.next=26000
        self.serial={}
        self.pc_flags={}
        if target.game=="gp1":
            self.pc_flags={kind:pc().ids[kind+" "]<<16 for kind in (*TYPES,"SKL","SKN")}
            pending=set(self.pc_flags)
            for i in target.binding:
                kind=target.kind(i)
                if kind in pending:
                    self.pc_flags[kind]=pc().record(target.binding[i])[2][1];pending.remove(kind)
                if not pending:break

    def alloc(self,kind):
        if self.target.game=="gp1":
            # Type descriptors themselves occupy named RDI slots such as "BMP ".
            # Allocate concrete, mission-local resources, preferring later catalogue entries.
            archive=pc()
            result=next((i for i in range(len(archive.names)-1,0,-1)
                         if archive.names[i].startswith(kind+" ") and archive.names[i][4:].strip()
                         and archive.root[i] in (0,1,257) and i not in self.claimed),None)
            if result is None:raise ValueError(f"PC catalogue has no free {kind} slot")
        else:
            while self.next in self.claimed:self.next+=1
            result=self.next;self.next+=1
            if result>65535:raise ValueError("PAL resource ID limit reached")
        self.claimed.add(result)
        return result

    def write(self,rid,kind,data,relocations=()):
        flags=({**TYPES,"HRC":2263,"SRT":2264}[kind])<<16 if self.target.game=="gp2" else self.pc_flags[kind]
        self.changed[rid]=(bytes(data),tuple(relocations),flags)
        return rid

    def texture(self,k,rid,replace=None):
        if replace is None and media_key(k)==media_key(self.target):return rid
        key=(k,rid,"texture")
        if replace is None and key in self.serial:return self.serial[key]
        src=bytearray(k.get(rid))
        if k.kind(rid)=="ATX":
            at,count,period=struct.unpack_from("<IHH",src)
            if replace is not None or not count or not period or at+8*count>len(src):
                raise ValueError("Invalid animated texture sequence")
            offsets=tuple(at+8*i for i in range(count))
            for index in offsets:
                frame=u32(src,index)
                if k.kind(frame)!="TEX":raise ValueError("Animated material has an unbound texture frame")
                struct.pack_into("<I",src,index,self.texture(k,frame))
            self.serial[key]=self.write(self.alloc("ATX"),"ATX",src,offsets)
            return self.serial[key]
        w,h,rgba=k.texture(rid)
        if w>256 or h>256:raise ValueError("Transferred texture exceeds 256 texels per axis")
        for offset,kind in ((16,"PAL"),(20,"BMP")):
            source=u32(src,offset); dep=(k,source,kind)
            if dep not in self.serial:
                self.serial[dep]=self.write(self.alloc(kind),kind,k.get(source))
            struct.pack_into("<I",src,offset,self.serial[dep])
        out=self.write(self.alloc("TEX") if replace is None else replace,"TEX",src,(16,20))
        if replace is None:self.serial[key]=out
        return out

    def solid(self,colour):
        key=("rgb",*colour)
        if key not in self.serial:
            p=self.write(self.alloc("PAL"),"PAL",struct.pack("<2H3B",1,1,*[min(63,c) for c in colour]))
            b=self.write(self.alloc("BMP"),"BMP",struct.pack("<6H",1,8,8,1,9,2)+bytes(32))
            desc=struct.pack("<4H6I",8,8,0,4,0xffffff,1,p,b,0,0)
            self.serial[key]=self.write(self.alloc("TEX"),"TEX",desc,(16,20))
        return self.serial[key]

    def placed(self,obj):
        if obj.get("paint"):
            from paint import shapes
            return shapes(self,obj)
        return self.shapes(obj["asset"])

    def shapes(self,ref):
        k,rid=resolve(ref,"SHP")
        if media_key(k)==media_key(self.target):return [rid]
        key=(k,rid,"mesh")
        if key in self.serial:return self.serial[key]
        vertices,scale,faces=model(k,rid)
        # Splitting at face boundaries preserves exact positions; PAL uses byte indices.
        ids=[];batch=[];used=set()
        for face in faces:
            if len(used.union(face[0]))>250 or len(batch)>=240:
                ids.append(self.mesh(k,vertices,scale,batch));batch=[];used=set()
            batch.append(face);used.update(face[0])
        if batch:ids.append(self.mesh(k,vertices,scale,batch))
        self.serial[key]=ids
        return ids

    def mesh(self,k,vertices,scale,faces):
        original=sorted({i for f in faces for i in f[0]})
        remap={v:i for i,v in enumerate(original)}
        verts=[vertices[i] for i in original]
        records=[];animated=set()
        for indices,mat,uv,col in faces:
            local=[remap[i] for i in indices]
            if mat is not None:
                tex=first_frame(k,mat);w,h=k.texture(tex)[:2];out=self.texture(k,mat)
                if k.kind(mat)=="ATX":animated.add(out)
            else:w=h=8;out=None
            records.append((local,out,uv,col,w,h))
        if self.target.game=="gp2":
            data,reloc=pal_mesh(verts,scale,records)
        else:
            data,reloc=pc_mesh(verts,scale,records,self.solid,animated)
        return self.write(self.alloc("SHP"),"SHP",data,reloc)


def pal_mesh(verts,scale,faces):
    out=bytearray(40);rels=[]
    struct.pack_into("<HH",out,0,0x8281,scale)
    out[8:12]=bytes((len(verts),len(faces),len(faces),0))
    limits=bounds(verts)
    struct.pack_into("<6h",out,28,*limits)
    for axis in range(3):
        for sign in (-1,1):
            n=[0,0,0];n[axis]=sign*16384
            distance=round(sign*limits[axis+(3 if sign==1 else 0)]*scale/256)
            out.extend(struct.pack("<4hi",*n,6,distance))
    verts_at=len(out)
    for v in verts:out.extend(struct.pack("<4h",*v,0))
    faces_at=len(out)
    for ids,mat,uv,col,w,h in faces:
        if mat is None:
            out.extend(struct.pack("<HH4s3BB",1,len(ids),bytes(ids),*col,0))
        else:
            rels.append(len(out)+4)
            pixels=bytes(max(0,min(255,round(x*(h if i%2 else w)))) for i,x in enumerate(uv))
            out.extend(struct.pack("<HHI4s8s",0x82,len(ids),mat,bytes(ids),pixels))
    normals_at=len(out)
    for ids,*_ in faces:out.extend(struct.pack("<4h",*normal([verts[i] for i in ids]),0))
    struct.pack_into("<5H",out,16,verts_at,faces_at,normals_at,len(out),len(out))
    return out,rels


def pc_mesh(verts,scale,faces,solid,animated):
    # OEM axis-indexed SHP, one BSP leaf containing the polygon list.
    out=bytearray(86);rels=[];edges={};polys=[]
    for ids,mat,uv,col,w,h in faces:
        refs=[]
        for a,b in zip(ids,ids[1:]+ids[:1]):
            forward=(a,b);reverse=(b,a)
            if reverse in edges:refs.append(edges[reverse]|0x4000)
            else:refs.append(edges.setdefault(forward,len(edges)))
        polys.append((ids,refs,mat if mat is not None else solid(col),uv))
    struct.pack_into("<11H",out,0,0,2,2,1,scale,len(verts),len(edges),len(faces),len(faces),0,4)
    struct.pack_into("<I",out,22,4700)
    struct.pack_into("<6h",out,66,*bounds(verts))
    offsets=[len(out),len(out)]
    axes=[sorted(set(v[i] for v in verts)) for i in range(3)]
    out.extend(struct.pack("<3H",*[len(a) for a in axes]))
    for a in axes:out.extend(struct.pack(f"<{len(a)}h",*a))
    for v in verts:out.extend(struct.pack("<3H",*[axes[i].index(x) for i,x in enumerate(v)]))
    offsets.append(len(out))
    for a,b in edges:out.extend(struct.pack("<2H",a,b))
    offsets.append(len(out));pointers=[]
    for ids,refs,mat,uv in polys:
        n=len(ids);pointers.append(len(out))
        # The OEM polygon renderer dispatches ATX through its clocked frame selector.
        flags=0x1082 if mat in animated else 0x82
        out.extend(struct.pack(f"<2H{n}H{n}H",flags,n,*refs,*ids))
        rels.append(len(out))
        out.extend(struct.pack(f"<IH{2*n}H",mat,10,*[max(0,min(255,round(256*x))) for x in uv]))
    offsets.append(len(out))
    for ids,*_ in polys:
        norm=normal([verts[i] for i in ids])
        distance=-sum(n*x for n,x in zip(norm,verts[ids[0]]))
        out.extend(struct.pack("<3hi",*norm,max(-2147483648,min(2147483647,distance))))
    offsets.extend((len(out),len(out)))
    out.extend(struct.pack(f"<{len(faces)}I",*pointers));offsets.append(len(out))
    out.extend(struct.pack(f"<IIH{len(faces)}H",0,0,len(faces),*range(len(faces))))
    offsets.append(len(out));out.extend(bytes((1,0,0x25,0x3f,0)))
    struct.pack_into("<9I",out,30,*offsets)
    return out,rels
