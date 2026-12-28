"""Multi-block City roads. Plan on a detached map, prove the complete linked draft."""
import gc
import numpy as np
from copy import deepcopy
from functools import lru_cache
from pathlib import Path
import os
import subprocess
import tempfile
from time import monotonic

from block_checks import stroke, structure
from block_library import edges, opposite, SIDES, STEP
from city_workshop import frame
from construction import (by_square, expand, fresh, grid_key, neighbour, occupied,
                          position, recipe, roads, snapshot, write)
from media import ROOT, CUSTOM_BINARY, resolve
from project import validate
from world_assets import rotate

CHECKER = CUSTOM_BINARY.with_name("gped-routes.exe") if os.name == "nt" else ROOT / "build/gped-routes"
MODES = ("Street", "Motorway", "Raised crossing", "Upper deck")
MAX_CELLS = 24


def checker_stamp():
    st=CHECKER.stat()
    return st.st_dev,st.st_ino,st.st_size,st.st_mtime_ns,st.st_ctime_ns


def adjacent(p, key, side):
    try:
        return neighbour(p, key, side)
    except ValueError:
        return None


def gates(p,region):
    for i,pair in enumerate(p["districts"][region]["portals"]):
        yield p["gates"].get(f"{region}/gate/{i}",pair[0])


def approach(p,key):
    """Stop on the near side. A gate facing is a pilot cue only."""
    region,col,row=position(p,key)
    x,_,z,_=frame(p,key)
    choices=[]
    for gate in gates(p,region):
        if gate[5]%16384:
            continue
        dx,dy=STEP[gate[5]//16384]
        forward=(gate[0]-x)*dx-(gate[2]-z)*dy
        offset=abs((gate[0]-x)*dy+(gate[2]-z)*dx)
        if offset<=65536 and forward>65536:
            steps=(forward-65537)//131072
            last=grid_key(p,region,col+dx*steps,row+dy*steps)
            choices.append((last,tuple(gate)))
    if len(choices)!=1:
        raise ValueError("Pin a row or column leading to one gate · check Map → Domes and gates")
    return choices[0]


def elbow(p,pins,vertical=False):
    if len(pins)==2:
        region,x,y=position(p,pins[0])
        _,a,b=position(p,pins[1])
        if a!=x and b!=y:
            return [pins[0],grid_key(p,region,x,b) if vertical else grid_key(p,region,a,y),pins[1]]
    return list(pins)


def footprint(p, pins, mode):
    """Each pin is an endpoint or bend. Retrace to an earlier point to branch."""
    graph = {}
    if not pins:
        return graph
    region = position(p, pins[0])[0]
    coords = []
    for key in pins:
        r, x, z = position(p, key)
        if r != region or grid_key(p, r, x, z) != key:
            raise ValueError("Stay inside one dome")
        coords.append((x, z))
    if len(coords)==2 and mode=="Street":
        coords=[position(p,k)[1:] for k in elbow(p,pins)]
    points = stroke(coords)
    for a,b in zip(points, points[1:]):
        side = STEP.index((b[0]-a[0], b[1]-a[1]))
        src, dest = (grid_key(p, region, *pt) for pt in (a,b))
        if dest in graph and side not in graph.get(src, ()):
            raise ValueError("Loop · retrace a leg to branch or remove the last pin")
        graph.setdefault(src,set()).add(side)
        graph.setdefault(dest,set()).add((side+2)%4)
    if mode == "Raised crossing" and graph:
        if len(graph)<5 or len(graph)%2==0 or len(graph)!=len(points) or len(set.union(*graph.values()))!=2:
            raise ValueError("Pin one straight run of 5, 7, 9… blocks · leave both sides of the middle free")
        keys=list(graph)
        mid=keys[len(keys)//2]
        for side in sorted(set(range(4))-graph[mid]):
            graph[neighbour(p,mid,side)]={(side+2)%4}
            graph[mid].add(side)
    if len(graph)>MAX_CELLS:
        raise ValueError(f"Split this route into runs of at most {MAX_CELLS} blocks")
    return graph


@lru_cache(32)
def street(links, lane):
    """Use the existing pavement templates in a new flat, editable recipe."""
    design=fresh("Flat/0")
    cells=by_square(expand(design))
    centre=(lane,lane)
    def patch(pt, exits):
        for code,sides in ((2,{0,2}),(5,{1,2}),(6,{0,1,2}),(7,{0,1,2,3})):
            for turn in range(4):
                if {(s+turn)%4 for s in sides}==set(exits):
                    design["patches"][cells[pt]]=dict(source=f"W-M1/{code}",turn=turn)
                    return
        raise ValueError("Unsupported road end")
    for side in links:
        x,z=centre
        dx,dz=STEP[side]
        while (x+dx,z+dz) in cells:
            x,z=x+dx,z+dz
            patch((x,z),{side,(side+2)%4})
    patch(centre,links)
    return design


def profile(p,key):
    _,turn,level=p["cells"].get(key,(0,0,0))
    local=edges(roads(expand(recipe(p,key))))
    result=[]
    for i in range(4):
        floor,lanes=local[(i-turn)%4]
        result.append((tuple((a,r,h+level,b,t,y+level if b else 0) for a,r,h,b,t,y in floor),
                       tuple((x,d,h+level) for x,d,h in lanes)))
    return tuple(result)


def entire(p, key):
    return (occupied(p,key) or key in p.get("blocks",{}) or key in p.get("details",{}))


def network(p,pins,mode,*,extend=None):
    if len(pins)>64 or len({position(p,key)[0] for key in pins})!=1:
        raise ValueError("Keep the pins inside one dome")
    graph=footprint(p,pins,mode)
    if not graph:
        raise ValueError("Click a second block in the same row or column")
    for name,lamp in p.get("lamps",{}).items():
        if p["version"]==2 and any(lamp[axis]%128 for axis in "xyz"):
            raise ValueError(f"{name} off grid · align lights to 128 units on a copy first")
    # A drag can add arms to positively identified Street templates. Other
    # occupied cells remain read-only leaves, as do all ordinary pinned joins.
    for key in list(graph):
        if extend is not None and key in extend:
            graph[key].update(extend[key])
        elif entire(p,key):
            if len(graph[key])!=1 or mode=="Raised crossing":
                raise ValueError(key+" occupied · bend around it or end on its open side")
            del graph[key]
    if not graph:
        raise ValueError("No free blocks · existing roads are never replaced")
    neighbours={}
    for key,links in graph.items():
        x,_,z,_=frame(p,key)
        region=position(p,key)[0]
        protected=list(gates(p,region))
        for i,district in enumerate(p["districts"]):
            for j,(entry,exit_) in enumerate(district["portals"]):
                endpoint=p["gates"].get(f"{i}/exit/{j}",exit_)
                if endpoint[4]==region:
                    protected.append(endpoint)
        for portal in protected:
            if abs(portal[0]-x)<=65536 and abs(portal[2]-z)<=65536:
                raise ValueError(key+" protects a gate · end one block earlier and fly the gap")
        for side in range(4):
            other=adjacent(p,key,side)
            if not other or other in graph or not entire(p,other):
                continue
            if other not in neighbours:
                patches=recipe(p,other)["patches"]
                if any(k.startswith("closure/") or v.get("locked") or v.get("hidden")
                       for k,v in patches.items()):
                    raise ValueError(other+" has closed, locked or hidden parts · inspect Contents")
                neighbours[other]=profile(p,other)
            floor,lanes=neighbours[other][(side+2)%4]
            if any(a in (33,34) or b in (33,34) for a,_,_,b,_,_ in floor):
                raise ValueError(other+" gate road · leave an approach gap")
            if lanes:
                links.add(side)
            elif side in links:
                raise ValueError(other+" has no facing lanes · use another side")
        if len(links)==1:
            links.add((next(iter(links))+2)%4)
    for key,links in graph.items():
        for side in links:
            other=adjacent(p,key,side)
            if other in graph and (side+2)%4 not in graph[other]:
                raise ValueError(key+" · unpinned junction · leave a gap or pin the branch")
    return graph,neighbours


def motorway(links,variant):
    # Pair straight alternatives with a common world offset. Refuse unmatched
    # openings later using the fully expanded, oriented pavement records.
    if len(links)==2 and (links[0]+2)%4==links[1]:
        ref,turn=(("W-M1/8",0),("P-M1/22",1),("W-M1/14",1))[variant%3]
        return fresh(ref),(turn+links[0]-1+2*(variant//3))%4
    raise ValueError("Six-lane turns need individual lane changes · try Street for bends and junctions")


def deck(side, flip, ramp=False):
    row=2 if flip else 4
    design=structure(fresh("Flat/0"),[(0,row),(7,row)],"Ramp" if ramp else "Supported bridge")
    if ramp:
        # Last sub-block of the stroke tool has a separate lower carriageway.
        # Select its single-road sibling for an isolated approach.
        design["patches"][f"m/{row*2+3}"]["source"]="W-M1/46"
    return design,(side-1)%4


def assemble(p,graph,mode,variant,*,reverse=False):
    keys=list(graph)
    draft=deepcopy(p)
    main=len(keys)-2
    for i,key in enumerate(keys):
        links=tuple(sorted(graph[key]))
        if mode=="Street":
            # Half-turning the opposite strip preserves the physical lane
            # coordinates. Never rotate the cached recipe or a retained cell.
            d,t=street(links,3+(variant%2 ^ int(reverse))),2 if reverse else 0
        elif mode=="Motorway":
            d,t=motorway(links,variant)
        elif mode=="Upper deck":
            if len(links)!=2 or links[1]-links[0]!=2:
                raise ValueError("Deck needs a straight run · use a raised crossing for ramps")
            d,t=deck(links[0],bool(variant))
        elif mode=="Raised crossing":
            direction=next(iter(graph[keys[0]])) if len(graph[keys[0]])==1 else next(
                s for s in range(4) if adjacent(p,keys[0],s)==keys[1])
            if i==main//2:
                d,t=fresh("W-M1/36"),direction
            elif i in (1,main-2):
                back=i!=1
                d,t=deck((direction+2*back)%4,back,True)
            elif 1<i<main-2:
                d,t=deck(direction,False)
            else:
                d,t=motorway((1,3),variant)
                t=(t+direction-1+(1 if i>=main else 0))%4
        else:
            raise ValueError("Unknown road mode")
        write(draft,key,d,t)
    validate(draft)
    return draft


def fits(a,b,grade=False):
    f,l=opposite(a)
    g,m=b
    if l!=m or len(set(l))!=len(l):
        return False
    if f==g:
        return True
    # Only named ramp transitions may change the road surface type. All
    # adjacent floor strips, road widths, endpoint heights and directions match.
    if not grade or len(l)!=6 or len({h for x,d,h in l})!=1:
        return False
    for j,(u,v) in enumerate(zip(f,g)):
        if u==v:
            continue
        ramp,end=(u,v) if u[3] in (57,58) else (v,u)
        if (ramp[3] not in (57,58) or ramp[0]!=1 or ramp[2]!=0 or
            not any(x//4==j for x,d,h in l)):
            return False
        if not ((ramp[5]==1 and end[0]==18 and end[2]==0 and not end[3]) or
                (ramp[5]==15 and end[0]==1 and not end[2] and end[3]==52 and end[5]==16)):
            return False
    return True


def check_edges(p, graph, neighbours, mode):
    profiles={**neighbours,**{k:profile(p,k) for k in graph}}
    for key,links in graph.items():
        for side,edge in enumerate(profiles[key]):
            other=adjacent(p,key,side)
            floor,lanes=edge
            if bool(lanes)!=(side in links) or lanes and {d for x,d,h in lanes}!={0,2}:
                raise ValueError(f"{key} {SIDES[side]} · missing or extra exit")
            if other in profiles and not fits(edge,profiles[other][(side+2)%4],mode=="Raised crossing"):
                facing=profiles[other][(side+2)%4][1]
                if mode=="Street" and facing and lanes:
                    prefix=f"{key} {SIDES[side]} ↔ {other} · "
                    expected,ports=opposite(edge)
                    if ports==facing:
                        if any(a[2]!=b[2] for a,b in zip(expected,profiles[other][(side+2)%4][0])):
                            raise ValueError(prefix+"pavement heights differ · inspect Seams")
                        raise ValueError(prefix+"lanes aligned, pavement differs · inspect Seams")
                    if [(x,d) for x,d,h in ports]==[(x,d) for x,d,h in facing]:
                        raise ValueError(prefix+"lane heights differ · inspect Seams")
                    if len(facing)==2:
                        raise ValueError(prefix+"lane positions or directions differ · inspect Seams")
                hint=""
                if len(facing)==6:
                    hint=" · try Upper deck" if facing[0][2]==16 else " · try Motorway"
                elif len(facing)==2:
                    hint=" · try Street"
                if hint.endswith(mode):
                    hint=" · try another side"
                raise ValueError(f"{key} {SIDES[side]} ↔ {other} · pavement, lane or level mismatch"+hint)
    return profiles


def journeys(p,graph,profiles,mode):
    """Enumerate all ordered terminal pairs in the tree, keeping decks apart."""
    def port(key,side,incoming,offset):
        x,_,z,_=frame(p,key)
        floor, lanes = profiles[key][side]
        # The driver advances one half step per 4096 on a grade. The
        # last lane centre is still inside the ramp, before the level seam.
        ramp = any(f[3] in (57,58) for f in floor)
        result=[]
        for lane,d,h in lanes:
            if d!=(2 if incoming else 0):
                continue
            u,v=rotate(lane*4096+2048-65536,65536-offset,side*16384)
            y=int(h*2048)
            if ramp:
                y+=1024 if not h else -1024
            result.append((x+u,y,z+v,(side+d)%4))
        return result
    def walk(key,entry,route):
        if any(cell==key for cell,_ in route):
            raise ValueError(key+" · loop through adjoining cells · leave a gap")
        for side in sorted(graph[key]-{entry}):
            if mode=="Raised crossing" and side!=(entry+2)%4:
                continue
            other=adjacent(p,key,side)
            final=other not in graph
            offset=-18432 if other in profiles and final else 2048
            stops=port(key,side,False,offset)
            leg=route+[(key,stops)]
            if final:
                yield leg
            else:
                yield from walk(other,(side+2)%4,leg)
    for key,links in graph.items():
        for side in sorted(links):
            other=adjacent(p,key,side)
            if other in graph:
                continue
            starts=port(key,side,True,-18432 if other in profiles else 2048)
            for legs in walk(key,side,[]):
                for start in starts:
                    points=[start]
                    for cell,stops in legs:
                        # Preserve physical lateral coordinates along straights.
                        h=points[-1][3]
                        if not stops:
                            raise ValueError(cell+" · missing lane")
                        axis=2 if h%2 else 0
                        points.append(min(stops,key=lambda v:abs(v[axis]-points[-1][axis])))
                    yield points


def drive(p, requests, stop):
    from build import linked_assets, OverlayDisc
    from custom_maps import CITY
    from collision_assets import export_collision
    from steering_assets import export_steering
    from players import select, check_machine
    route = select(p)
    if route.role != "custom":
        raise ValueError("Road checks require a custom City")
    if not requests or len(requests)>256:
        raise ValueError("Too many branches or no through route · split at a straight")
    with tempfile.TemporaryDirectory(prefix="gped-route-") as temp:
        out=Path(temp)
        disc=OverlayDisc(CITY,linked_assets(p).changed)
        export_steering(disc,out,CITY.route)
        export_collision(disc,CITY.group,CITY.grid_id,out/"collision.bin")
        raw="".join(" ".join(map(str,(i,reg,len(points)-1,*(n for pt in points for n in pt))))+"\n"
                    for i,(reg,points) in enumerate(requests))
        if not CHECKER.is_file():
            raise RuntimeError("Route driver unavailable · install gped-routes or use Within one block (8 × 8)")
        with CHECKER.open("rb") as driver:
            check_machine(driver, route.build.arch)
        deadline=monotonic()+8
        with subprocess.Popen([CHECKER,out],text=True,stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE,stderr=subprocess.PIPE) as proc:
            try:
                while not stop.is_set() and monotonic()<deadline:
                    try:
                        output,err=proc.communicate(raw,timeout=.1)
                        break
                    except subprocess.TimeoutExpired:
                        raw=None
                else:
                    raise RuntimeError("Route check cancelled or timed out")
                if proc.returncode or err:
                    raise RuntimeError("Native route check failed")
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.communicate()
    lines=output.splitlines()
    if len(lines)!=len(requests):
        raise RuntimeError("Incomplete native route check")
    traces=[]
    for i,line in enumerate(lines):
        index,result,n,*data=line.split()
        if index!=str(i) or len(data)!=int(n)*3:
            raise RuntimeError("Out-of-order or malformed route check")
        trace=list(zip(*[iter(map(int,data))]*3))
        if result!="clear":
            region,points=requests[i]
            x,y,z=trace[-1] if trace else points[0][:3]
            district=p["districts"][region]
            col=(x-district["x"])//131072
            row=district["rows"]-1-(z-district["z"])//131072
            key=grid_key(p,region,col,row)
            hint={"collision":"leave room at walls and supports",
                  "support":"inspect the pavement below this lane",
                  "level":"check deck height","lane":"check the exit offset",
                  "steering":"try a different lane or a shorter leg"}.get(result,"check the connection")
            raise ValueError(f"{key} near Y {y:,} · drive {i+1} {result} after {len(trace)} samples · {hint}")
        points=requests[i][1]
        if len(trace)<2 or trace[0]!=points[0][:3] or any(abs(x-y)>256 for x,y in zip(trace[-1],points[-1])):
            raise RuntimeError("Unconfirmed native endpoints")
        if len(trace)>1+80*(len(points)-1):
            raise RuntimeError("Unexpected native trace length")
        cursor=1
        for goal in points[1:]:
            for j in range(cursor,len(trace)):
                dx,dy,dz=(abs(x-y) for x,y in zip(trace[j],trace[j-1]))
                if max(dx,dz)>4352 or dy>1152 or not dx+dz:
                    raise RuntimeError("Discontinuous native route")
                if all(abs(x-y)<=256 for x,y in zip(trace[j],goal)):
                    cursor=j+1
                    break
            else:
                raise RuntimeError("Missing native checkpoint")
        traces.append(trace)
    return traces


@lru_cache(32)
def mesh(token, turn):
    from block_link import preview
    from perspective import UNIT, block_contents, block_mesh, placed_part
    k=preview(token)
    pts=[data[:,:3] for rid,pose in block_contents(k,0,())[0]
         for data in placed_part(k,rid,pose,()).values() if len(data)]
    if not pts or not block_mesh(k,(0,(),turn,())):
        raise ValueError("Missing road geometry")
    xyz=np.concatenate(pts).astype(float)*UNIT
    x,z=rotate(xyz[:,0],xyz[:,2],turn*16384)
    xyz[:,0],xyz[:,2]=x.copy(),z.copy()
    if not np.isfinite(xyz).all():
        raise ValueError("Invalid road geometry")
    return xyz.reshape(-1,3,3)


def geometry(p,region):
    from perspective import batches, UNIT
    for key in dict.fromkeys([*p["cells"],*p.get("details",{})]):
        if position(p,key)[0]!=region:
            continue
        x,y,z,yaw=frame(p,key)
        yield key,mesh(snapshot(recipe(p,key)),yaw//16384)+(x,y,z)
    for key,item in p["props"].items():
        lib,rid=resolve(item["asset"],"SHP")
        xyz=np.concatenate([buf[:,:3] for buf in batches(lib,rid).values()]).astype(float)*UNIT
        angle=item["yaw"]*np.pi/32768
        c,s=np.cos(angle),np.sin(angle)
        xyz[:,0],xyz[:,2]=xyz[:,0]*c+xyz[:,2]*s,xyz[:,2]*c-xyz[:,0]*s
        yield key,xyz.reshape(-1,3,3)+tuple(item[a] for a in "xyz")


def clearance(p,region,graph,traces,stop):
    """Conservatively test swept lane volumes, including diagonal overhangs.
    Shear each sloped segment to level and expand the box to cover its corners.
    Native collision checks the body and contact. Also require visible pavement.
    """
    ceiling=p["districts"][region]["ceiling"]
    if p["districts"][region]["block"]:
        raise ValueError("Use an empty base district for automatic roads")
    segments=np.concatenate([np.stack((t[:-1],t[1:]),axis=1) for t in traces])
    # Also require visible support at the final point of every trip.
    last=np.array([[t[-1],t[-2]] for t in traces])
    segments=np.unique(np.concatenate((segments,last)),axis=0)
    start,end=segments[:,0],segments[:,1]
    for name,item in p["objects"].items():
        if item.get("kind")=="actor":
            point=np.array([item[a] for a in "xyz"])
            if (abs(start-point)<[4096,4096,4096]).all(1).any():
                raise ValueError(name+" starts on this road · move it clear and recheck")
    if np.max(segments[:,:,1])+3072>ceiling:
        raise ValueError("Not enough headroom below the dome ceiling")
    # Bucket by world block for large maps. Any intersecting triangle counts,
    # regardless of the block which owns it or how far it overhangs its cell.
    lower=np.minimum(start,end)-[900,3072,900]
    upper=np.maximum(start,end)+[900,3072,900]
    support=np.zeros(len(start),bool)
    for key,tris in geometry(p,region):
        if stop.is_set():
            raise RuntimeError("Cancelled")
        low,high=tris.min(1),tris.max(1)
        if key in graph and high[:,1].max()>ceiling:
            raise ValueError(key+" exceeds the dome ceiling")
        relevant=np.flatnonzero(((upper>=low.min(0)) & (lower<=high.max(0))).all(1))
        for base in range(0,len(relevant),128):
            ids=relevant[base:base+128]
            # Broad phase first, then test pavement under each lane centre.
            i,j=np.nonzero((lower[ids,0,None]<=high[:,0]) & (upper[ids,0,None]>=low[:,0]) &
                           (lower[ids,2,None]<=high[:,2]) & (upper[ids,2,None]>=low[:,2]) &
                           (lower[ids,1,None]<=high[:,1]) & (upper[ids,1,None]>=low[:,1]))
            if not len(i):
                continue
            sel=ids[i]
            tri=tris[j]-start[sel,None,:]
            a,b,c=tri.transpose(1,0,2)
            u,v=b-a,c-a
            det=u[:,0]*v[:,2]-u[:,2]*v[:,0]
            div=np.where(abs(det)>.01,det,1.)
            s=(a[:,2]*v[:,0]-a[:,0]*v[:,2])/div
            t=(a[:,0]*u[:,2]-a[:,2]*u[:,0])/div
            inside=(s>=-1e-6)&(t>=-1e-6)&(s+t<=1.000001)&(abs(det)>.01)
            height=a[:,1]+s*u[:,1]+t*v[:,1]
            support[sel[inside & (abs(height)<=768)]]=True
            delta=end[sel]-start[sel]
            run=delta[:,0]**2+delta[:,2]**2
            if (run==0).any():
                raise ValueError("Stationary road sample")
            grade=delta[:,1]/run
            pad=900*abs(grade)*(abs(delta[:,0])+abs(delta[:,2]))
            yy=tri[:,:,1]-grade[:,None]*(tri[:,:,0]*delta[:,None,0]+tri[:,:,2]*delta[:,None,2])
            if ((yy.max(1)>1024-pad) & (yy.min(1)<3072+pad)).any():
                raise ValueError(key+" · wall, support or overhang in the route")
    if not support.all():
        raise ValueError(f"Missing visible pavement at {int((~support).sum())} lane samples")
    return len(start)


def candidate(p, graph, neighbours, mode, variant):
    """Try an exact reverse facing only for a single straight Street axis."""
    draft=assemble(p,graph,mode,variant)
    try:
        return draft,check_edges(draft,graph,neighbours,mode)
    except ValueError:
        axes=set.union(*graph.values())
        if (mode!="Street" or axes not in ({0,2},{1,3})
                or any(links!=axes for links in graph.values())):
            raise
    draft=assemble(p,graph,mode,variant,reverse=True)
    return draft,check_edges(draft,graph,neighbours,mode)


def failure_priority(message):
    if "lane positions or directions" in message:
        return 0
    if "↔" in message:
        return 1
    return 2


def prove(p,pins,mode,variant,stop):
    if mode=="Street":
        pins=elbow(p,pins,variant>=2)
    graph,neighbours=network(p,pins,mode)
    draft,profiles=candidate(p,graph,neighbours,mode,variant)
    return verify_route(draft,graph,neighbours,profiles,mode,variant,stop)


def verify_route(draft,graph,neighbours,profiles,mode,variant,stop):
    """Shared final checks for pin layouts and fitted Street drags."""
    region=position(draft,next(iter(graph)))[0]
    requests=[(region,points) for points in journeys(draft,graph,profiles,mode)]
    if stop.is_set():
        raise RuntimeError("Cancelled")
    begin=monotonic()
    traces=drive(draft,requests,stop)
    native=round(1000*(monotonic()-begin),2)
    samples=clearance(draft,region,graph,traces,stop)
    poses={k:(*draft["cells"][k],snapshot(recipe(draft,k))) for k in graph}
    labels={k:" ".join(SIDES[s]+str(int(row[1][0][2]*2048)) for s,row in enumerate(v) if row[1])
            for k,v in profiles.items()}
    return dict(poses=poses,existing=tuple(neighbours),levels=labels,variant=variant,
                drives=len(traces),samples=samples,native=native,requests=requests)


def solve(p,pins,mode,stop,mail,*,fitted=False):
    enabled=gc.isenabled()
    gc.disable()
    try:
        if fitted and mode=="Street":
            from street_fit import fit
            try:
                mail.put(("route",fit(p,pins,stop)))
            except ValueError as exc:
                mail.put(("refused",str(exc)))
            return
        bends=mode=="Street" and len(elbow(p,pins))>len(pins)
        for variant in range({"Street":4 if bends else 2,"Motorway":6,"Raised crossing":3,"Upper deck":2}[mode]):
            if stop.is_set():
                break
            try:
                result=prove(p,pins,mode,variant,stop)
            except ValueError as exc:
                mail.put(("refused",str(exc)))
            else:
                mail.put(("route",result))
    except Exception as exc:
        mail.put(("error",str(exc) or type(exc).__name__))
    finally:
        if enabled:
            gc.enable()
        mail.put(("done",None))
