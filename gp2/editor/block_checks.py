"""Oriented seam diagnostics, physical probes and construction strokes."""
from copy import deepcopy

from block_library import edges, opposite, SIDES, STEP, manoeuvres
from construction import expand, recipe, snapshot, roads, by_square, neighbour, occupied, position
from world_assets import rotate


def constraints(p,key,index):
    result=[]
    for side in range(4):
        try:other=neighbour(p,key,(side+2)%4)
        except ValueError:continue
        if not occupied(p,other):continue
        d=recipe(p,other)
        ref=d["source"]
        _,turn,level=p["cells"].get(other,[0,0,0])
        edited=edges(roads(expand(d))) if d["patches"] or ref not in index.rows else None
        result.append((ref,side,turn,level,edited))
    return result


def compare(a,b,delta):
    f,l=opposite(a)
    g,m=b
    # Use the source's clockwise edge order for row labels in Plan.
    gap=[8-i for i,(u,v) in enumerate(zip(f,g)) if u[2]!=v[2]+delta]
    mismatch=[8-i for i,(u,v) in enumerate(zip(f,g)) if u[:2]!=v[:2] or u[3:5]!=v[3:5]
              or u[3] and u[5]!=v[5]+delta]
    different=set(l)^{(x,d,h+delta) for x,d,h in m}
    rows=sorted({8-x//4 for x,d,h in different})
    msg=[]
    if different:msg.append("Lane ends at "+", ".join(map(str,rows)))
    elif l:msg.append("Lanes aligned")
    if gap:msg.append("Step at "+", ".join(map(str,sorted(gap))))
    if mismatch:msg.append("Pavement changes at "+", ".join(map(str,sorted(mismatch))))
    if not msg:msg.append("Floor aligned")
    return " · ".join(msg),rows


def explain(index,anchors,design,turn,level):
    sides=edges(roads(expand(design)))
    for ref,side,r,h,edited in anchors:
        a=(edited or index.rows[ref][-1])[(side-r)%4]
        b=sides[(side+2-turn)%4]
        msg,rows=compare(a,b,level-h)
        yield side,ref+" "+SIDES[side]+" · "+msg,rows


def trace(design,x,y,upper=False):
    a,r,h,b,t,j=roads(expand(design))[x,7-y]
    code,angle,height=(b,t,j) if upper else (a,r,h)
    rows=[f"Template {code}   {angle*90}°   Y {height}"]
    for z in range(3,-1,-1):
        cells=[]
        for col in range(4):
            v=manoeuvres(code,angle,col,z)
            cells.append("/".join(SIDES[d>>4&3]+str(d&15) for d in v) or "–")
        rows.append("     ".join(cells))
    return "\n".join(rows)


def stroke(points):
    if not points:raise ValueError("Pick one or more pavement positions")
    result=[points[0]]
    for x,y in points[1:]:
        a,b=result[-1]
        if a!=x and b!=y:raise ValueError("Pin each corner of an orthogonal stroke")
        while (a,b)!=(x,y):
            a+=(x>a)-(x<a)
            b+=(y>b)-(y<b)
            result.append((a,b))
    return result


def draw(design,points,tool,value=0):
    result=deepcopy(design)
    records=expand(result)
    grid=by_square(records)
    line=stroke(points)
    if len(set(line)) != len(line):
        raise ValueError("A stroke cannot revisit a pavement square")
    for i,pt in enumerate(line):
        if pt not in grid:raise ValueError("Stroke leaves this block")
        path=grid[pt]
        owner = "m/"+path.split("/")[1]
        if records[owner].get("locked"):raise ValueError(f"{owner} is locked")
        if records[path].get("locked"):raise ValueError(f"{path} is locked")
        patch=result["patches"].setdefault(path,{})
        if tool in ("Raise","Flatten","Terrace"):
            old=records[path]["floor"]
            patch["floor"]=old+value if tool=="Raise" else value*(i if tool=="Terrace" else 1)
            continue
        # Retain the medium transform and stock road template orientation.
        parent=records["m/"+path.split("/")[1]]["pose"][3]//16384
        neighbours=[q for j,q in enumerate(line) if abs(i-j)==1]
        wanted={STEP.index((x-pt[0],y-pt[1])) for x,y in neighbours}
        if len(wanted)==1:wanted.add((next(iter(wanted))+2)%4)
        # Crossing an existing road must keep its other exits.
        if tool in ("Road","T junction") and len(wanted)>=2:
            old=records[path]
            code=int(old["source"].split("/")[1])
            prior={2:(0,2),5:(1,2),6:(0,1,2),7:(0,1,2,3)}.get((code-1)%50+1,())
            wanted.update((side+old["pose"][3]//16384)%4 for side in prior)
        if tool=="T junction":wanted={0,1,2}
        if tool=="Junction":wanted={0,1,2,3}
        turns=next(((n,r) for n,s in [(2,{0,2}),(5,{1,2}),(6,{0,1,2}),(7,{0,1,2,3})]
                    for r in range(4) if {(a+r)%4 for a in s}==wanted),None)
        if turns is None:raise ValueError("Pick two different road endpoints")
        n,r=turns
        if records[path]["source"]!=f"W-M1/{n}" and any(k.startswith(path+"/") for k in result["patches"]):
            raise ValueError(f"Revert edited children of {path} before laying a road here")
        patch.update(source=f"W-M1/{n}",turn=(r-parent)%4)
    return result


def clearance(design,ceiling=196608,body=3072,radius=900):
    """Sample each travel lane against transformed visible triangles in block space."""
    import numpy as np
    from block_link import preview
    from perspective import block_contents,batches,UNIT
    k=preview(snapshot(design))
    triangles=[]
    for rid,(x,y,z,yaw) in block_contents(k,0,())[0]:
        for data in batches(k,rid).values():
            pts=data[:,:3].astype(float)*UNIT
            a,b=rotate(pts[:,0],pts[:,2],yaw)
            pts[:,0]=a+x
            pts[:,1]+=y
            pts[:,2]=b+z
            triangles.append(pts.reshape(-1,3,3))
    if not triangles:return ["No physical surfaces"]
    tri=np.concatenate(triangles)
    low,high=tri.min(1),tri.max(1)
    issues=set()
    if high[:,1].max()>ceiling:issues.add("Geometry above ceiling")
    for (x,z),(code,r,h,deck,t,y) in roads(expand(design)).items():
        for layer,(n,turn,height) in enumerate(((code,r,h),(deck,t,y))):
            if not n:continue
            for i in range(4):
                for j in range(4):
                    ds=manoeuvres(n,turn,i,j)
                    if not ds:continue
                    pos=np.array([x*16384+4096*i+2048,z*16384+4096*j+2048])
                    name=f"{x},{7-z} "+("upper" if layer else "lower")
                    if height+body>ceiling:issues.add(name+" · ceiling")
                    nearby=np.flatnonzero((low[:,0]<=pos[0]+radius)&(high[:,0]>=pos[0]-radius)&
                        (low[:,2]<=pos[1]+radius)&(high[:,2]>=pos[1]-radius))
                    a,b,c=tri[nearby].transpose(1,0,2)
                    u=b-a
                    v=c-a
                    det=u[:,0]*v[:,2]-u[:,2]*v[:,0]
                    safe=np.where(abs(det)<.01,1,det)
                    for dx,dz in ((0,0),(-radius,0),(radius,0),(0,-radius),(0,radius)):
                        px=pos[0]+dx-a[:,0];pz=pos[1]+dz-a[:,2]
                        s=(px*v[:,2]-pz*v[:,0])/safe
                        q=(pz*u[:,0]-px*u[:,2])/safe
                        inside=(s>=-1e-6)&(q>=-1e-6)&(s+q<=1.000001)&(abs(det)>.01)
                        diff=(a[:,1]+s*u[:,1]+q*v[:,1])[inside]-height
                        if not np.any(abs(diff)<(2304 if n in (56,57,58) else 512)):
                            issues.add(name+" · check missing surface")
                        if np.any((diff>512)&(diff<body)):issues.add(name+" · check headroom")
                    if any(low[a,1]<height+body and high[a,1]>height+512 for a in nearby[abs(det)<.01]):
                        issues.add(name+" · possible wall or pier")
    return sorted(issues)


def structure(design,points,tool):
    """Lay complete original modules with paired decks, inheriting their traffic and collision."""
    result=deepcopy(design)
    records=expand(result)
    if len(points)!=2:raise ValueError("Pin two endpoints along one row or column")
    if any(not (0<=x<8 and 0<=y<8) for x,y in points):
        raise ValueError("Stroke leaves this block")
    a,b=[(x//2,y//2) for x,y in points]
    cells=stroke([a,b])
    if len(cells)<2:raise ValueError("Pick different sub-blocks")
    dx,dy=cells[1][0]-a[0],cells[1][1]-a[1]
    t=(STEP.index((dx,dy))-1)%4
    if tool=="Ramp":
        if len(cells)!=4:raise ValueError("A full +16 approach needs four sub-blocks")
        slots=[31,32,47,54]
    elif tool=="Supported bridge":
        slots=[45]+[48]*(len(cells)-2)+[45]
    elif tool=="Overpass":
        slots=[49]*len(cells)
    else:slots=[48]*len(cells)
    for i,((x,y),n) in enumerate(zip(cells,slots)):
        path=f"m/{4*y+x}"
        if records[path].get("locked"):raise ValueError(f"{path} is locked")
        if any(k.startswith((path+"/",f"f/{4*y+x}/")) for k in design["patches"]):
            raise ValueError(f"Revert local children of {path} before replacing this assembly")
        turn=(t+2)%4 if n==45 and i==len(cells)-1 else t
        result["patches"][path]=dict(source=f"W-M1/{n}",turn=turn,height=0)
    return result


def probe_requests(p, keys, side_filter=None):
    """Test both directions and both road levels across internal seams on a private build."""
    requests={}
    for key in keys:
        reg,x,y=position(p,key)
        dome=p["districts"][reg]
        cx=dome["x"]+131072*x+65536
        cz=dome["z"]+131072*(dome["rows"]-1-y)+65536
        _,turn,level=p["cells"].get(key,[0,0,0])
        for local,(_,lanes) in enumerate(edges(roads(expand(recipe(p,key))))):
            side=(local+turn)%4
            if side_filter is not None and side != side_filter:continue
            try:dest=neighbour(p,key,side)
            except ValueError:continue
            if not occupied(p,dest):continue
            for lane,heading,height in lanes:
                angle=(side+heading)%4
                # Start twelve 4096-unit cells upstream on the same physical route.
                a,b=rotate(lane*4096+2048-65536,65536,side*16384)
                dx,dy=STEP[angle]
                row=(reg,cx+a-dx*47104,int((height+level)*2048),cz+b+dy*47104,angle,24)
                requests[row]=f"{key} {SIDES[side]} · {SIDES[angle]} lane {lane+1} at {height+level:+g}"
    return requests


def native_probes(p, keys, *, side=None, selected=None, cancel=None):
    """Only submit rows regenerated from the current map."""
    from build import linked_assets, OverlayDisc
    from custom_maps import CITY
    from collision_assets import export_collision
    from steering_assets import export_steering
    from players import select
    player = select(p).build.path
    from pathlib import Path
    import subprocess
    import tempfile
    requests = probe_requests(p, keys, side)
    if selected is not None:
        if not selected or not set(selected) <= requests.keys():
            raise ValueError("Choose current straight samples first")
        requests = {r:v for r,v in requests.items() if r in selected}
    if not requests:return []
    with tempfile.TemporaryDirectory(prefix="gped-probe-") as tmp:
        out=Path(tmp)
        disc=OverlayDisc(CITY,linked_assets(p).changed)
        export_steering(disc,out,CITY.route)
        export_collision(disc,CITY.group,CITY.grid_id,out/"collision.bin")
        raw="".join(" ".join(map(str,row))+"\n" for row in requests)
        if cancel is None:
            result=subprocess.run([player,"--gped-probe-seams",out],input=raw,text=True,
                                  capture_output=True,timeout=90)
        else:
            result = checked_player(player, out, raw, cancel)
        lines=result.stdout.splitlines()
        if result.returncode or len(lines)!=len(requests):
            raise ValueError("Road probes require the matching v3 native player. "+result.stderr[-240:])
        if cancel is not None:
            known = {"clear", "junction or no straight lane", "start height mismatch",
                     "lane ends", "turn needs review", "blocked", "missing support",
                     "step", "lane change needs review"}
            if any(line not in known for line in lines):
                raise RuntimeError("Unrecognised native road result")
        return list(zip(requests.values(),lines))


def checked_player(binary, folder, raw, cancel):
    """Bound the interactive job and reap its private child on every exit."""
    import subprocess
    from time import monotonic
    raw_rows = raw.splitlines()
    deadline = monotonic() + 6
    with subprocess.Popen([binary, "--gped-probe-seams", folder], text=True,
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE) as proc:
        try:
            while not cancel.is_set() and monotonic() < deadline:
                try:
                    stdout, stderr = proc.communicate(raw, timeout=0.1)
                except subprocess.TimeoutExpired:
                    raw = None
                    continue
                if proc.returncode or stderr or len(stdout.splitlines()) != len(raw_rows):
                    raise RuntimeError("Native seam checker failed or returned incomplete data")
                return subprocess.CompletedProcess(proc.args, proc.returncode, stdout, stderr)
            raise RuntimeError("Native seam check interrupted or timed out")
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.communicate()
