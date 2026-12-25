"""Create authored domes and paired wall gates from the same urban kit."""
import struct
from media import CELL
from terrain import districts,cell_value


def own_layout(p,k):
    if "districts" in p:return
    result=[];cells={}
    for i,r in enumerate(k.regions):
        ins=list(struct.iter_unpack("<3iBBH",r.gate_records));outs=list(struct.iter_unpack("<3iBBH",r.link_records))
        if len(ins)!=len(outs):raise ValueError("This source layout has unpaired gate lists. Start with a cleared city to change its dome count.")
        result.append(dict(name=f"Dome {i+1}",x=r.x,z=r.z,columns=r.columns,rows=r.rows,ceiling=r.ceiling,
                           sky=list(r.sky),kit=i,block=0,portals=[[list(a),list(b)] for a,b in zip(ins,outs)]))
        for j in range(r.columns*r.rows):
            v=cell_value(k,p,i,j,k.regions)
            if v!=[0,0,0]:cells[f"{i}/{j}"]=v
    p.update(districts=result,cells=cells,fill=None)


def add_dome(p,k,name,width,height,block,ceiling,source=0,wall=1):
    if wall not in range(4):
        raise ValueError("Choose a wall from North to West")
    own_layout(p,k);used=p["districts"];r=used[source]
    gap=CELL if k.game=="gp1" else 0
    x=r["x"]+((r["columns"]-width)//2)*CELL
    z=r["z"]+((r["rows"]-height)//2)*CELL
    if wall==0:z=r["z"]+r["rows"]*CELL+gap
    elif wall==1:x=r["x"]+r["columns"]*CELL+gap
    elif wall==2:z=r["z"]-height*CELL-gap
    else:x=r["x"]-width*CELL-gap
    if min(x,z)<0 or max(x+width*CELL,z+height*CELL)>8192000:
        raise ValueError("This dome would extend beyond the map. Choose another wall or smaller dimensions.")
    if any(x<d["x"]+d["columns"]*CELL and d["x"]<x+width*CELL and
           z<d["z"]+d["rows"]*CELL and d["z"]<z+height*CELL for d in used):
        raise ValueError("Another dome occupies this site. Choose another wall.")
    used.append(dict(name=name,x=x,z=z,columns=width,rows=height,ceiling=ceiling,block=block,
                     kit=r["kit"],sky=list(r["sky"]),portals=[]))


def endpoint(r,wall,height,target):
    # Original gates stand 1.25 coarse cells inside the district boundary.
    # The wall collider uses the neighbouring location when constructing its opening.
    margin=CELL+CELL//4
    cx=r["x"]+r["columns"]*CELL//2;cz=r["z"]+r["rows"]*CELL//2
    if wall==0:cz=r["z"]+r["rows"]*CELL-margin
    elif wall==1:cx=r["x"]+r["columns"]*CELL-margin
    elif wall==2:cz=r["z"]+margin
    else:cx=r["x"]+margin
    return [cx,height,cz,1,target,wall*16384]


def connect(p,k,source,dest,wall,height,width=1):
    from copy import deepcopy
    draft=deepcopy(p)
    _connect(draft,k,source,dest,wall,height,width)
    p.update(draft)


def _connect(p,k,source,dest,wall,height,width):
    if wall not in range(4) or not 0<=width<=127:
        raise ValueError("Choose a wall and a width code from 0 to 127")
    if source==dest:raise ValueError("Choose a different destination dome")
    own_layout(p,k);ds=p["districts"]
    # The game switches collision domains while preserving world coordinates.
    # Both ends must face each other across the same passage.
    if min(source,dest)<0 or max(source,dest)>=len(ds):
        raise ValueError("Unknown dome")
    r,t=ds[source],ds[dest];axis="x" if wall%2 else "z";extent="columns" if wall%2 else "rows"
    delta=t[axis]-r[axis]-r[extent]*CELL if wall in (0,1) else r[axis]-t[axis]-t[extent]*CELL
    if delta!=(CELL if k.game=="gp1" else 0):raise ValueError("Choose adjoining domes and the wall facing the destination")
    tangent,span=("z","rows") if wall%2 else ("x","columns")
    low=max(r[tangent],t[tangent]);high=min(r[tangent]+r[span]*CELL,t[tangent]+t[span]*CELL)
    if high-low<2*CELL:raise ValueError("The facing walls need at least two shared blocks of frontage")
    midpoint=(low+high)//2
    for a,b,side in ((source,dest,wall),(dest,source,(wall+2)%4)):
        if not 0 <= height < ds[a]["ceiling"]:
            raise ValueError(f"Gate altitude must be below dome {a+1} ceiling {ds[a]['ceiling']}")
        if len(ds[a]["portals"])>=48:
            raise ValueError(f"Dome {a+1} already has 48 portals")
        entrance=endpoint(ds[a],side,height,a if k.game=="gp1" else b)
        exit=endpoint(ds[b],(side+2)%4,height,b);exit[5]=side*16384
        entrance[2 if wall%2 else 0]=exit[2 if wall%2 else 0]=midpoint
        entrance[3]=exit[3]=width
        existing=(p["gates"].get(f"{a}/gate/{i}",g[0]) for i,g in enumerate(ds[a]["portals"]))
        if any(abs(g[0]-entrance[0])<65536 and abs(g[2]-entrance[2])<65536 for g in existing):
            raise ValueError("This wall already has a gate at its midpoint")
        ds[a]["portals"].append([entrance,exit])
