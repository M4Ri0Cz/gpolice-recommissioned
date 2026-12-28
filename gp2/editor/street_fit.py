"""Fit one Plan drag to plain ground and exact two-lane Street recipes."""
from copy import deepcopy
from functools import lru_cache
import json

from block_library import STEP, opposite
from construction import by_square, expand, fresh, grid_key, position, recipe, snapshot, write
from project import validate
import road_routes as roads


def snap(p, pins):
    """The dome walls occupy the outer ring. Keep the pointer's bend and direction."""
    region=position(p,pins[0])[0]
    d=p["districts"][region]
    points=[position(p,k)[1:] for k in pins]
    def inward(axis,limit):
        values=[pt[axis] for pt in points]
        result=[max(1,min(n,limit-2)) for n in values]
        if len(set(values))>1 and len(set(result))==1:
            # A short leg would vanish. Keep it one cell long, just inside.
            result=[n+1 if min(values)==0 else n-1 for n in values]
        if min(result)<1 or max(result)>limit-2:
            raise ValueError("No room for this stroke inside the dome walls")
        return result
    xs,ys=inward(0,d["columns"]),inward(1,d["rows"])
    fitted=[grid_key(p,region,x,y) for x,y in zip(xs,ys)]
    if fitted!=pins:
        old=roads.footprint(p,pins,"Street")
        new=roads.footprint(p,fitted,"Street")
        for key in sorted(old.keys() ^ new.keys()):
            if roads.entire(p,key):
                raise ValueError(key+" · dome wall snap would move a connection · start inside the wall")
        for start,end in zip(pins,fitted):
            if start!=end and roads.entire(p,start):
                raise ValueError(start+" · start or finish one cell inside the wall")
    return fitted


@lru_cache(4)
def squares(turn):
    grid={}
    for (x,y),name in by_square(expand(fresh("Flat/0"))).items():
        for _ in range(turn):
            x,y=7-y,x
        grid[x,y]=name
    return grid


def template(links,axes,turn):
    """Use independent north/south and east/west strips in world coordinates."""
    (cx,vertical),(cy,horizontal)=axes
    shape=fresh("Flat/0")
    grid=squares(turn)
    def tile(x,y,code,angle):
        shape["patches"][grid[x,y]]=dict(source=f"W-M1/{code}",turn=(angle-turn)%4)
    for side in sorted(links):
        dx,dy=STEP[side]
        x,y=cx+dx,cy+dy
        while (x,y) in grid:
            tile(x,y,2,horizontal if dx else vertical)
            x,y=x+dx,y+dy
    for code,exits in ((2,(0,2)),(5,(1,2)),(6,(0,1,2)),(7,(0,1,2,3))):
        for t in range(4):
            if {(i+t)%4 for i in exits}==links:
                tile(cx,cy,code,t if code!=2 else (horizontal if t else vertical))
                return shape
    raise ValueError("This street needs two connected sides")


def strip(edge,side,key):
    floor,lanes=edge
    tiles=[i for i,part in enumerate(floor) if part[0]==2]
    if len(tiles)!=1 or len(lanes)!=2 or any(v[2] for v in lanes):
        raise ValueError(f"{key} · need two level ground lanes · inspect Seams")
    i=tiles[0]
    offset=i if side<2 else 7-i
    facing=(floor[i][1]+side)%4
    if not 1<=offset<=6 or facing%2!=side%2:
        raise ValueError(f"{key} · unsupported lane position · inspect Seams")
    return offset,facing


def editable(p,key):
    """A blank rotated starter is still ground. Reconstruct every patch before editing."""
    if not roads.entire(p,key):
        return None
    cell=p["cells"].get(key)
    record=p.get("blocks",{}).get(key)
    if (not cell or cell[0] or cell[2] or key in p.get("details",{})
            or record and record.get("link") is not None):
        return None
    d=recipe(p,key)
    if d==fresh("Flat/0"):
        return set()
    if d["source"]!="Flat/0":
        return None
    faces=roads.profile(p,key)
    links={i for i,edge in enumerate(faces) if edge[1]}
    axes=[(3,0),(3,1)]
    try:
        for i in links:
            axes[i%2]=strip(faces[i],i,key)
        if template(links,axes,cell[1])==d:
            return links
    except ValueError:
        pass
    return None


def prepare(p,pins):
    pins=list(pins)
    raw=roads.footprint(p,pins,"Street")
    # Complete a straight tip when the next square already holds a standard
    # perpendicular street. Never insert an extra block beyond the drawn run.
    for i in (0,-1):
        key=pins[i]
        if len(raw[key])!=1 or roads.entire(p,key) and editable(p,key)!=set():
            continue
        side=(next(iter(raw[key]))+2)%4
        other=roads.adjacent(p,key,side)
        if not other or other in raw:
            continue
        links=editable(p,other)
        if links=={(side+1)%4,(side+3)%4}:
            pins.insert(0 if not i else len(pins),other)
    raw=roads.footprint(p,pins,"Street")
    change={}
    for key,links in raw.items():
        old=editable(p,key)
        if old is not None and (len(links)>1 or not links<=old):
            change[key]=old
    graph,neighbours=roads.network(p,pins,"Street",extend=change)
    # Each straight leg shares a pavement direction as well as a lane offset.
    # Turns can join different offsets on the two axes.
    fixed={}
    for key,links in graph.items():
        _,x,y=position(p,key)
        for side in sorted(links):
            other=roads.adjacent(p,key,side)
            constraints=[]
            if side in change.get(key,()):
                constraints.append(roads.profile(p,key)[side])
            if other in neighbours:
                edge=neighbours[other][(side+2)%4]
                if not edge[1]:
                    raise ValueError(other+" has no open street on that side · choose another end")
                constraints.append(opposite(edge))
            for edge in constraints:
                axis=side%2
                pair=strip(edge,side,key)
                line=axis,(x,y)[axis]
                if fixed.setdefault(line,pair)!=pair:
                    raise ValueError(f"{key} · the two street ends need different lanes · inspect Seams")
    return graph,neighbours,change,fixed


def place(draft,key,pose,updated):
    """Install one checked pose without replacing an authored cell or its identity."""
    _,turn,level,token=pose
    d=json.loads(token)
    if key in updated:
        old=editable(draft,key)
        if old is None or draft["cells"][key]!=[0,turn,level]:
            raise ValueError(key+" changed · drag again")
        if key in draft.get("blocks",{}):
            draft["blocks"][key]["recipe"]=d
        else:
            write(draft,key,d,turn,level,replace=True)
    else:
        if roads.entire(draft,key):
            raise ValueError(key+" occupied · drag again")
        write(draft,key,d,turn,level)


def fit(p,pins,stop):
    graph,neighbours,change,fixed=prepare(p,pins)
    reasons=[]
    seen=set()
    for xstrip,ystrip in ((3,3),(4,4),(3,4),(4,3)):
        if stop.is_set():
            raise RuntimeError("Cancelled")
        poses={}
        lines={}
        for key,links in graph.items():
            _,x,y=position(p,key)
            axes=(fixed.get((0,x),(xstrip,0)),fixed.get((1,y),(ystrip,1)))
            lines[key]=(tuple(sorted(links)),axes[0][0],axes[1][0])
            turn=p["cells"][key][1] if key in change else 0
            if key not in change and links in ({0,2},{1,3}):
                turn=2 if axes[int(1 in links)][1]>=2 else 0
            design=template(links,axes,turn)
            if key not in change or design!=recipe(p,key):
                poses[key]=(0,turn,0,snapshot(design))
        if not poses:
            raise ValueError("Already connected · drag beyond the existing street")
        stamp=tuple(poses.items())
        if stamp in seen:
            continue
        seen.add(stamp)
        draft=deepcopy(p)
        updated=tuple(k for k in poses if k in change)
        try:
            for key,pose in poses.items():
                place(draft,key,pose,updated)
            validate(draft)
            profiles=roads.check_edges(draft,graph,neighbours,"Street")
            result=roads.verify_route(draft,graph,neighbours,profiles,"Street",xstrip-3,stop)
        except ValueError as exc:
            reasons.append(str(exc))
            continue
        joins=tuple(k for k in updated if change[k])
        result.update(poses=poses,updated=updated,joined=joins,lines=lines,
                      existing=tuple(k for k in profiles if k not in poses))
        return result
    raise ValueError(max(reasons,key=roads.failure_priority))
