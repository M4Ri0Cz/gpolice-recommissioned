"""Rebuild linked grid tables while preserving original blocks, roads and lighting."""
from collections import defaultdict
from functools import lru_cache
from types import SimpleNamespace
import struct
from media import CELL, u16, u32
from world_assets import rotate, placements
from urban_regions import Dome

COARSE_TABLES={0x18:32,0x24:10,0x30:1,0x40:4,0x50:2,0x6c:1,0x78:2}


def location(regions,x,z):
    for i,r in enumerate(regions):
        ix=(x-r.x)//CELL; iz=(z-r.z)//CELL
        if 0<=ix<r.columns and 0<=iz<r.rows:return i,(r.rows-1-iz)*r.columns+ix
    return None


def districts(k,p):
    if "districts" not in p:return k.regions
    result=[]
    for d in p["districts"]:
        def records(index):
            return b"".join(struct.pack("<3iBBH",*gate[index]) for gate in d["portals"])
        r=k.regions[d["kit"]]
        result.append(Dome(d["x"],d["z"],d["ceiling"],d["columns"],d["rows"],r.force_field,
                           bytes((d["block"],0))*(d["columns"]*d["rows"]),
                           records(0),records(1),tuple(d["sky"])))
    return result


def district_prefix(k,p,regs):
    raw=k.grid
    if "districts" not in p:
        header=bytearray(raw[:u32(raw,20)])
        return header,[off for off in k.reloc(k.grid_id) if off<len(header)]
    header=bytearray(raw[:140])+bytearray(4*len(regs))
    struct.pack_into("<HI",header,2,len(regs),140)
    rel=[]
    for i,(d,r) in enumerate(zip(p["districts"],regs)):
        off=len(header);struct.pack_into("<I",header,140+4*i,off)
        source=u32(raw,u32(raw,4)+4*d["kit"])
        entry=bytearray(raw[source:source+28])
        struct.pack_into("<3i4B",entry,0,r.x,r.z,r.ceiling,r.columns,r.rows,len(d["portals"]),len(d["portals"]))
        if k.game=="gp2":entry[16:19]=bytes(r.sky)
        header.extend(entry+r.gate_records+r.link_records+r.cells)
        header.extend(bytes((-len(header))%4));rel.append(off+20)
    return header,rel


def cell_value(k,p,region,index,regions=None):
    r=(regions if regions is not None else districts(k,p))[region]
    raw=r.cells[2*index:2*index+2]
    packed=int.from_bytes(raw[1:],"little",signed=True)
    seed=p.get("fill")
    default=[raw[0],packed&3,packed>>2] if seed is None else [seed,0,0]
    return p["cells"].get(f"{region}/{index}",default)


MEDIUM_TABLES={0x1c:32,0x20:8,0x28:10,0x2c:4,0x34:1,0x44:4,0x54:2,0x70:1,0x7c:2}


def split_grid(raw):
    return {p:bytearray(raw[u32(raw,p):u32(raw,p+4) if p<136 else len(raw)])
            for p in range(20,140,4)}


def encode_parts(header,parts):
    starts={}
    for p,part in parts.items():
        starts[p]=len(header);struct.pack_into("<I",header,p,len(header));header.extend(part)
    return starts


def clone_tables(parts,tables,source,target):
    for table,stride in tables.items():
        part=parts[table]
        part[target*stride:(target+1)*stride]=part[source*stride:(source+1)*stride]


def detail_key(p,reg,cell):
    if f"{reg}/{cell}" in p.get("blocks",{}):
        from construction import snapshot
        return snapshot(p["blocks"][f"{reg}/{cell}"]["recipe"])
    edits=p.get("details",{}).get(f"{reg}/{cell}",{})
    return tuple(sorted((key,tuple(v)) for key,v in edits.items()))


def detail_index(k,project,reg,cell,x,z,regions):
    r=regions[reg];tile,turn,_=cell_value(k,project,reg,cell,regions)
    cx=r.x+(cell%r.columns+.5)*CELL;cz=r.z+(r.rows-cell//r.columns-.5)*CELL
    x,z=rotate(x-cx,z-cz,-turn*16384)
    def which(x,z,n,step):
        return (min(n-1,max(0,int((n*step/2-z)//step)))*n+
                min(n-1,max(0,int((x+n*step/2)//step))))
    m=which(x,z,4,32768)
    override=project.get("details",{}).get(f"{reg}/{cell}",{}).get(f"m/{m}")
    yaw=override[1] if override else k.grid[u32(k.grid,0x18)+32*tile+2*m+1]&3
    x,z=rotate(x-(m%4-1.5)*32768,z-(1.5-m//4)*32768,-yaw*16384)
    return m,which(x,z,2,16384)


def write_details(parts,coarse,edits,cache):
    subtiles=defaultdict(dict)
    for key,data in edits:
        fields=key.split("/");idx=int(fields[1]);at=32*coarse+2*idx
        if fields[0]=="m":
            block,turn,height=data
            struct.pack_into("<Bb",parts[0x18],at,block,height*4+turn)
        else:subtiles[idx][int(fields[2])]=data
    for idx,changes in subtiles.items():
        at=32*coarse+2*idx;medium=parts[0x18][at]
        key=medium,tuple(sorted(changes.items()))
        if key not in cache:
            new=len(parts[0x34])
            if new>=256:raise ValueError("All 256 medium terrain variants are in use")
            clone_tables(parts,MEDIUM_TABLES,medium,new)
            for slot,(fine,turn,rise,upper,upperturn) in changes.items():
                struct.pack_into("<BB",parts[0x20],new*8+slot*2,fine,rise*4+turn)
                parts[0x2c][4*new+slot]=(upper*4+upperturn) if upper else 0
            cache[key]=new
        parts[0x18][at]=cache[key]
    # Uniform height is an optimization used by both collision compilers.
    if any(key.startswith("m/") for key,_ in edits):
        pos=4*coarse+2
        struct.pack_into("<H",parts[0x40],pos,u16(parts[0x40],pos)&~0x20)


@lru_cache(maxsize=64)
def preview_grid(k,tile,detail):
    if not detail:return k.grid
    parts=split_grid(k.grid);write_details(parts,tile,detail,{})
    header=bytearray(k.grid[:u32(k.grid,20)]);header[17]=len(parts[0x34])%256
    encode_parts(header,parts)
    return bytes(header)


def block_preview(k,tile,detail=()):
    grid=preview_grid(k,tile,detail)
    dummy=SimpleNamespace(x=0,z=0,columns=1,rows=1,cells=bytes((tile,0)))
    roads={}; stamps=list(placements(grid,region=dummy,road_cells=roads))
    return roads,stamps


def rebuild(k,project,bank):
    if not k.grid:return None
    raw=k.grid
    parts=split_grid(raw)
    regions=districts(k,project)
    header,rel=district_prefix(k,project,regions)
    cells=[]
    for i,r in enumerate(regions):
        off=u32(header,u32(header,4)+4*i)
        start=off+28+len(r.gate_records)+len(r.link_records)
        cells.append(start)
        for j in range(r.columns*r.rows):
            tile,rot,elev=cell_value(k,project,i,j,regions)
            header[start+2*j:start+2*j+2]=struct.pack("<Bb",tile,elev*4+rot)
        if str(i) in project["skies"]:
            sky=project["skies"][str(i)]
            header[off+16:off+19]=bytes(sky)
        for which,src in (("gate",off+28),("exit",off+28+len(r.gate_records))):
            for j in range(len(r.gate_records if which=="gate" else r.link_records)//16):
                change=project["gates"].get(f"{i}/{which}/{j}")
                if change:struct.pack_into("<3iBBH",header,src+16*j,*change)
    slots={u32(parts[136],i*12):i for i in range(u32(raw,12))}
    extras=defaultdict(list)
    for o in project["props"].values():
        reg,cell=location(regions,o["x"],o["z"])
        r=regions[reg];tile,turn,height=cell_value(k,project,reg,cell,regions)
        cx=r.x+(cell%r.columns)*CELL+CELL//2
        cz=r.z+(r.rows-cell//r.columns)*CELL-CELL//2
        x,z=rotate(o["x"]-cx,o["z"]-cz,-turn*16384)
        for model in bank.shapes(o["asset"]):
            if model not in slots:
                slot=len(parts[136])//12
                parts[136].extend(struct.pack("<3I",model,0,0))
                slots[model]=slot
            extras[reg,cell].append(struct.pack("<3iHHI",round(x),o["y"]-height*2048,round(z),
                                               (o["yaw"]-turn*16384)%65536,slots[model],0))
    lights=defaultdict(list)
    for lamp in project.get("lamps",{}).values():
        reg,cell=location(regions,lamp["x"],lamp["z"])
        r=regions[reg];_,turn,level=cell_value(k,project,reg,cell,regions)
        cx=r.x+(cell%r.columns+.5)*CELL;cz=r.z+(r.rows-cell//r.columns-.5)*CELL
        x,z=rotate(lamp["x"]-cx,lamp["z"]-cz,-turn*16384)
        y=round((lamp["y"]-level*2048)/128)
        if not -2048<=y<=2047:raise ValueError("Lamp altitude exceeds the packed block range")
        x=min(511,max(-512,round(x/128)));z=min(511,max(-512,round(z/128)))
        packed=((x&1023)<<22)|((y&4095)<<10)|(z&1023)
        lights[reg,cell].append(struct.pack("<IHH",packed,lamp["colour"],lamp["radius"]))
        extras[reg,cell]
    # Unreferenced templates can be reused once the byte index space fills.
    used={header[start+2*j] for start,r in zip(cells,regions) for j in range(r.columns*r.rows)}
    available=[i for i in range(k.block_count) if i not in used]
    clones={};medium_cache={}
    for key in project.get("details",{}):
        reg,cell=map(int,key.split("/"));extras[reg,cell]
    for (reg,cell),objects in extras.items():
        at=cells[reg]+2*cell
        detail=detail_key(project,reg,cell)
        tile=header[at];lamps=lights[reg,cell];key=(tile,tuple(objects),detail,tuple(lamps))
        if key in clones:header[at]=clones[key];continue
        new=len(parts[0x30])
        if new>=256:
            if not available:raise ValueError("All terrain block variants are in use")
            new=available.pop()
        clone_tables(parts,COARSE_TABLES,tile,new)
        write_details(parts,new,detail,medium_cache)
        if lamps:
            count=parts[0x6c][tile];source=u16(parts[0x78],2*tile);first=len(parts[0x84])//8
            if count+len(lamps)>255 or first+count+len(lamps)>65535:raise ValueError("Block lamp table exceeds native limits")
            parts[0x84].extend(parts[0x84][8*source:8*(source+count)]+b"".join(lamps))
            struct.pack_into("<H",parts[0x78],2*new,first);parts[0x6c][new]=count+len(lamps)
        cnt=parts[0x30][tile];source=u16(parts[0x40],4*tile)
        first=len(parts[0x68])//20
        if cnt+len(objects)>255 or first+cnt+len(objects)>65535:
            raise ValueError("Block placement table exceeds native limits")
        parts[0x68].extend(parts[0x68][source*20:(source+cnt)*20]+b"".join(objects))
        struct.pack_into("<H",parts[0x40],4*new,first)
        parts[0x30][new]=cnt+len(objects);header[at]=new;clones[key]=new
    # A full 256-slot catalogue occupies the zero count byte (PC 29, PAL 11).
    header[16:18]=bytes((len(parts[0x30])%256,len(parts[0x34])%256))
    struct.pack_into("<I",header,12,len(parts[136])//12)
    newstarts=encode_parts(header,parts)
    # Native PC fixups are resource handles only; offsets in the header stay relative.
    old_start=u32(raw,20)
    for off in k.reloc(k.grid_id):
        if off<old_start:continue
        p=max(p for p in parts if u32(raw,p)<=off)
        rel.append(newstarts[p]+off-u32(raw,p))
    for i in range(u32(raw,12),len(parts[136])//12):rel.append(newstarts[136]+12*i)
    return bytes(header),rel


def view_cell(h,j):
    """Use a transient preview pose without changing history, scripts or the save."""
    ui=getattr(h,"construction",None)
    key=f"{h.region_id}/{j}"
    if ui and h.scope=="Cells" and ui.ghost and key in ui.ghosts:return ui.ghosts[key]
    if key in h.p.get("blocks",{}):
        from construction import visible_recipe,snapshot
        d=h.p["blocks"][key]["recipe"]
        try:return (*h.p["cells"][key],snapshot(visible_recipe(d)))
        except (KeyError,ValueError,IndexError,OSError):pass
    return (*cell_value(h.k,h.p,h.region_id,j,h.regions),detail_key(h.p,h.region_id,j))


def display_cell(k,tile,detail):
    if isinstance(detail,str):
        from block_link import display
        try:return display(k,tile,detail)
        except (ValueError,KeyError,IndexError,struct.error,TypeError,OSError):
            # A missing dependency remains an editable, unbuildable recipe.
            from block_library import library
            return library("W-M1"),0,()
    return k,tile,detail
