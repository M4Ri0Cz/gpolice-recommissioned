"""Portable, versioned GPed projects and validation at the media boundary."""
from copy import deepcopy
import json
import os
from pathlib import Path
import stat
import tempfile
from media import kit, CELL, resolve
from mission import identifier, parse
from operands import special_entities
from orbital import compounds, scene as orbital_scene, sector_at, validate_layout
from terrain import location,districts

SCRIPT='''objective 1 "Reach the survey marker."
Startup
  ObjectiveAvailable 1
  Move player survey
  ActivateEvent arrival

when arrival Proximity player survey 9000 12000 9000
  Objective Done 1
  MissionAcomplished
'''


def create(game=None,number=1,category="story",original=False,blank=False):
    if game is None:
        from custom_maps import new_map
        return new_map()
    # Explicit retail sources remain available to the original-program tools.
    k=kit(game,number,category)
    player=k.entities["player"]
    x,y,z=(player[a] for a in "xyz")
    where=location(k.regions,x,z)
    if where:
        r=k.regions[where[0]]
        # Put the first destination in the interior even near a dome wall.
        x=min(max(x,r.x+CELL+12000),r.x+(r.columns-1)*CELL-12000)
        z=min(max(z+40000,r.z+CELL+12000),r.z+(r.rows-1)*CELL-12000)
    else:z+=40000
    project=dict(format="GPed",version=1,title="Untitled patrol",game=game,mission=number,category=category,
                logic="original" if original else "custom",fill=0 if blank and k.grid else None,
                briefing="Proceed to the survey marker.",objects={} if original else {
                    "survey":dict(kind="point",name="Survey marker",x=x,y=y,z=z,yaw=0)},
                props={},cells={},skies={},gates={},textures={},script=SCRIPT)
    if blank and k.regions:
        region=where[0] if where else 0
        cx=max(0,min(56,x//CELL-3))*CELL;cz=max(0,min(56,z//CELL-3))*CELL
        project["districts"]=[dict(name="Central dome",kit=region,x=cx,z=cz,columns=6,rows=6,ceiling=196608,
                                    block=0,sky=list(k.regions[region].sky),portals=[])]
        project["fill"]=None
        project["objects"]["player"]=dict(x=cx+3*CELL,y=16384,z=cz+3*CELL,yaw=0)
        project["objects"]["survey"].update(x=cx+3*CELL,y=16384,z=cz+3*CELL+40000)
    return project


def source(p):
    if p["version"] >= 2:
        from custom_maps import resource_library
        return resource_library(p)
    return kit(p["game"], p["mission"], p["category"])


def entities(p):
    library = source(p)
    if p["version"] >= 2:
        out = {"player": dict(library.entities["player"], name=p["vehicle"])}
    else:
        out = deepcopy(library.entities)
    for key,values in p["objects"].items():
        out[key]={**out.get(key,{}),**values}
    return out


def integer(x,lo,hi,label):
    if type(x)!=int or not lo<=x<=hi:raise ValueError(f"{label} must be an integer from {lo} to {hi}")
    return x


def validate(p):
    from players import target
    target(p)
    required={"format","version","game","mission","category","title","logic","fill","briefing","script",
              "objects","props","cells","skies","gates","textures"}
    unified = p["version"] >= 2
    if unified:
        required -= {"game", "mission", "category"}
        required |= {"vehicle", "environment", "loadout", "debrief"}
    if p["version"]==3:required.add("blocks")
    if set(p)-{"districts","details","lamps","orbitals","sectors","event_edits","placement_groups"}!=required:raise ValueError("Unexpected or missing project fields: "+", ".join(sorted(required^p.keys())))
    if unified:
        from custom_maps import validate_mission
        validate_mission(p)
    if p["logic"] not in ("original","custom"):raise ValueError("Unknown mission logic mode")
    for name,limit in (("title",100),("briefing",4096),("script",131072)):
        v=p[name]
        if not isinstance(v,str) or len(v)>limit or "\0" in v:raise ValueError(f"Invalid {name}")
    if not p["title"].strip() or len(p["title"].splitlines())!=1:raise ValueError("Give the mission a single-line title")
    k=source(p)
    if k.game=="gp1":
        try:(p["title"]+p["briefing"]).encode("latin1")
        except UnicodeEncodeError:raise ValueError("The PC briefing uses Latin-1 characters") from None
    if "districts" in p:
        ds=p["districts"]
        if not isinstance(ds,list) or not 1<=len(ds)<=32 or not k.regions:raise ValueError("Use 1..32 urban domes")
        boxes=[]
        for i,d in enumerate(ds):
            if not isinstance(d,dict) or d.keys()!={"name","kit","x","z","columns","rows","ceiling","block","sky","portals"}:raise ValueError(f"Invalid dome {i+1}")
            if not isinstance(d["name"],str) or not 1<=len(d["name"])<=100:raise ValueError("Give each dome a name")
            integer(d["kit"],0,len(k.regions)-1,"Dome kit")
            integer(d["block"],0,k.block_count-1,"Initial terrain block")
            integer(d["ceiling"],8192,500000,"Ceiling")
            for axis,n in (("x","columns"),("z","rows")):
                integer(d[n],3,32,n);integer(d[axis],0,8192000-d[n]*CELL,"Dome origin")
                if d[axis]%CELL:raise ValueError("Snap dome origins to 131072 units")
            x,z=d["x"],d["z"];right=x+CELL*d["columns"];top=z+CELL*d["rows"]
            if any(x<b and right>a and z<t and top>c for a,c,b,t in boxes):raise ValueError("Dome bounds overlap")
            boxes.append((x,z,right,top))
            if not isinstance(d["sky"],list) or len(d["sky"])!=3:raise ValueError("Invalid sky")
            for c in d["sky"]:integer(c,0,255,"Sky")
            if not isinstance(d["portals"],list) or len(d["portals"])>48:raise ValueError("Use at most 48 portals per dome")
            for pair in d["portals"]:
                if not isinstance(pair,list) or len(pair)!=2:raise ValueError("Gate needs entrance and exit")
                for gate in pair:
                    if not isinstance(gate,list) or len(gate)!=6:raise ValueError("Invalid gate endpoint")
                    for v in gate[:3]:integer(v,-8388607,8388607,"Gate coordinate")
                    integer(gate[3],0,127,"Width");integer(gate[4],0,len(ds)-1,"Gate dome")
                    if gate[5] not in (0,16384,32768,49152):raise ValueError("Gate must face a wall")
                if k.game=="gp1" and pair[0][4]!=i:raise ValueError("Gate entrance belongs to another dome")
        if sum(d["columns"]*d["rows"] for d in ds)>2048:raise ValueError("Map exceeds 2048 coarse cells")
    regions=districts(k,p)
    for key,limit in (("objects",4096),("props",4096),("cells",65536),("gates",4096),("textures",1024),("skies",256)):
        if not isinstance(p[key],dict) or len(p[key])>limit:raise ValueError(f"Invalid {key} collection")
    for key,o in p["objects"].items():
        identifier(key)
        if not isinstance(o,dict):raise ValueError(f"Invalid object {key}")
        if set(o)-{"name","x","y","z","yaw","kind","template","donor_actor"}:raise ValueError(f"Unknown property on {key}")
        if unified and key != "player" and key in k.entities:
            raise ValueError(f"{key} is reserved by the source library. Give the placement a new ID.")
        if "donor_actor" in o:
            from actors import mapping
            if (key in k.entities or o.get("kind") != "actor" or not isinstance(o["donor_actor"],str)
                    or mapping(k,o["donor_actor"]) != o.get("template")):
                raise ValueError("A donor actor requires a new placement with its mapped target template")
        if key in k.entities:
            for field in ("kind","template"):
                if field in o and o[field]!=k.entities[key][field]:raise ValueError(f"{key} has a different source identity")
        elif o.get("kind") not in ("actor","point"):raise ValueError(f"{key} needs an actor or point type")
        elif o["kind"]=="actor":
            idx=integer(o.get("template"),0,len(k.records)-1,"actor template")
            if unified and k.script[k.records[idx]+9] in (0,14):
                raise ValueError("Use Transfer with a city vehicle and a waypoint for a player vehicle")
            if not any(v["template"]==idx and v["kind"]=="actor" for v in k.entities.values()):
                raise ValueError(f"{key} needs a placeable donor actor")
    all_objects=entities(p)
    lamps=p.get("lamps",{})
    if not isinstance(lamps,dict) or len(lamps)>4096:raise ValueError("Invalid lamp collection")
    for key,o in lamps.items():
        if key in all_objects or key in p["props"]:raise ValueError("Lamp and scene IDs overlap")
        if not isinstance(o,dict) or set(o)!={"kind","name","x","y","z","yaw","colour","radius"} or o["kind"]!="lamp":raise ValueError(f"Invalid lamp {key}")
        integer(o["colour"],0,32767,"Lamp RGB555");integer(o["radius"],1,65535,"Lamp radius")
    for key,o in {**all_objects,**p["props"],**lamps}.items():
        identifier(key)
        if not isinstance(o,dict) or not isinstance(o.get("name"),str) or not 1<=len(o["name"])<=100:
            raise ValueError(f"{key} needs a name of 1..100 characters")
        for axis in "xyz":
            if key not in k.entities or axis in p["objects"].get(key,{}):
                integer(o.get(axis),-8388607,8388607,f"{key} {axis}")
        integer(o.get("yaw"),0,65535,f"{key} heading")
    if set(all_objects)&set(p["props"]):raise ValueError("Object and scenery IDs overlap")
    edits=p.get("orbitals",{})
    if not isinstance(edits,dict):raise ValueError("Invalid orbital placement edits")
    for key,pose in edits.items():
        if key not in compounds(k) or not isinstance(pose,dict) or set(pose)-{"name","x","y","z","yaw","pitch","roll"}:raise ValueError("Unknown orbital compound or pose")
        for axis,value in pose.items():
            if axis=="name":
                if not isinstance(value,str) or not 1<=len(value)<=100:raise ValueError("Invalid compound name")
            elif axis in ("yaw","pitch","roll"):integer(value,0,65535,axis)
            else:integer(value,-8388607,8388607,axis)
    if set(compounds(k)) & (set(all_objects)|set(p["props"])|set(lamps)):raise ValueError("Orbital and scene IDs overlap")
    if "sectors" in p:
        validate_layout(k, p, integer, all_objects["player"])
    placement_groups=p.get("placement_groups",{})
    if not isinstance(placement_groups,dict) or len(placement_groups)>512:raise ValueError("Invalid placement groups")
    scene_keys=set(all_objects)|set(p["props"])|set(lamps)|set(orbital_scene(k,p))
    for name,members in placement_groups.items():
        if not isinstance(name,str) or not name.strip() or len(name)>80:raise ValueError("Give the placement group a name of 1..80 characters")
        if (not isinstance(members,list) or not members or any(not isinstance(m,str) or m not in scene_keys for m in members)
            or len(set(members))!=len(members)):raise ValueError(f"Unknown or repeated member in placement group {name!r}")
    for key,o in p["props"].items():
        if set(o)-{"paint"}!={"name","x","y","z","yaw","asset"}:raise ValueError(f"Invalid scenery properties on {key}")
        resolve(o["asset"],"SHP")
        if "paint" in o:
            import paint
            paint.validate(o,p["version"])
        if location(regions,o["x"],o["z"]) is None and sector_at(k,o,p) is None:raise ValueError(f"{key} lies outside the map")
    for key,o in lamps.items():
        if location(regions,o["x"],o["z"]) is None and sector_at(k,o,p) is None:raise ValueError(f"{key} lies outside the map")
    if regions and location(regions,all_objects["player"]["x"],all_objects["player"]["z"]) is None:
        raise ValueError("Player start lies outside the domes")
    if p["fill"] is not None:integer(p["fill"],0,k.block_count-1,"Fill block")
    for key,val in p["cells"].items():
        try:
            a,b=map(int,key.split("/"))
            if not 0<=a<len(regions) or not 0<=b<len(regions[a].cells)//2 or key!=f"{a}/{b}":raise ValueError()
            tile,turn,level=val
        except (TypeError,ValueError):raise ValueError(f"Invalid cell {key}") from None
        integer(tile,0,k.block_count-1,"Block");integer(turn,0,3,"Rotation");integer(level,-32,31,"Elevation")
    if p["version"]==3:
        from construction import validate_blocks
        validate_blocks(p)
    details=p.get("details",{})
    if not isinstance(details,dict) or len(details)>2048:raise ValueError("Invalid terrain detail collection")
    for key,edits in details.items():
        try:reg,cell=map(int,key.split("/"))
        except (ValueError,AttributeError):raise ValueError("Invalid detail cell") from None
        if not 0<=reg<len(regions) or not 0<=cell<regions[reg].columns*regions[reg].rows or key!=f"{reg}/{cell}":
            raise ValueError("Detail outside the dome")
        if not isinstance(edits,dict) or len(edits)>80:raise ValueError("Invalid detail brush records")
        for slot,values in edits.items():
            fields=slot.split("/")
            if len(fields) not in (2,3) or fields[1] not in map(str,range(16)):raise ValueError("Invalid subtile index")
            medium=fields[0]=="m" and len(fields)==2
            fine=fields[0]=="f" and len(fields)==3 and fields[2] in ("0","1","2","3")
            if not (medium or fine) or not isinstance(values,list) or len(values)!=(3 if medium else 5):raise ValueError("Invalid detail brush")
            integer(values[0],0,(k.grid[17 if medium else 19] or 256)-1,"Tile")
            integer(values[1],0,3,"Rotation")
            integer(values[2],-32 if medium else 0,31 if medium else 63,"Height")
            if fine:
                integer(values[3],0,63,"Road overlay");integer(values[4],0,3,"Overlay turn")
    for key,col in p["skies"].items():
        if k.game!="gp2":raise ValueError("Sky colour overrides require a Weapons of Justice kit")
        if key not in map(str,range(len(regions))) or not isinstance(col,list) or len(col)!=3:raise ValueError("Invalid dome sky")
        for c in col:integer(c,0,255,"Sky colour")
    for key,g in p["gates"].items():
        try:a,kind,b=key.split("/");a=int(a);b=int(b)
        except ValueError:raise ValueError(f"Invalid gate {key}") from None
        if not 0<=a<len(regions) or kind not in ("gate","exit") or key!=f"{a}/{kind}/{b}":raise ValueError(f"Invalid gate {key}")
        r=regions[a]
        if not 0<=b<len(r.gate_records if kind=="gate" else r.link_records)//16 or not isinstance(g,list) or len(g)!=6:raise ValueError(f"Invalid gate {key}")
        for c in g[:3]:integer(c,-8388607,8388607,"Gate position")
        integer(g[3],0,255,"Gate width");integer(g[4],0,len(regions)-1,"Destination dome")
        if g[5] not in (0,16384,32768,49152):raise ValueError("Gate heading must be a quarter turn")
    for key,ref in p["textures"].items():
        if not key.isdigit() or str(int(key))!=key or int(key) not in k.binding or k.kind(int(key))!="TEX":
            raise ValueError(f"Missing destination texture {key}")
        resolve(ref,"TEX")
    if "event_edits" in p:
        from stock_events import apply
        apply(k,p["event_edits"])
    if p["logic"] == "custom":
        events, _, _, _ = parse(p["script"], all_objects, len(regions), k.game,
                                special_entities(k), unified=unified)
        if unified:
            if p["loadout"] and len(events[1].actions) >= 255:
                raise ValueError("Leave one Startup action free for the starting loadout")
            if regions:
                starts = ["player"] + [args[1] for event in events for code,args in event.actions if code == "transfer"]
                for key in starts:
                    o = all_objects[key]
                    where = location(regions, o["x"], o["z"])
                    if where is None or not 0 < o["y"] < p["districts"][where[0]]["ceiling"]:
                        raise ValueError(f"Place {key} inside a dome, above the floor and below the ceiling")


LOOSE_LIMIT = 8 << 20
PRIVATE_LIMIT = 100 << 20


def load(path):
    path=Path(path)
    from project_storage import MANIFEST,decode,read
    private = path.name in ("unsaved.gped","snapshot.gped")
    limit = PRIVATE_LIMIT if private else LOOSE_LIMIT
    if path.parent.name=="Maps" and (path.parent.parent/MANIFEST).is_file():
        from portable import Folder
        folder=Folder(path.parent.parent/MANIFEST)
        for m in folder.doc["missions"]:
            if (folder.root/m["path"])==path.absolute():
                return folder.load(m["id"])[0]
    if os.name == "nt":
        value=decode(read(path.absolute(),limit))
    else:
        if path.stat().st_size>limit:raise ValueError("Project exceeds size limit")
        value=decode(path.read_bytes())
    if private and isinstance(value,dict) and "_stills" in value:
        import paint
        value=paint.thaw(value)
    validate(value)
    return value


def default_mode():
    """Permissions an ordinary new file receives under the current umask."""
    mask=os.umask(0o022);os.umask(mask)
    return 0o666&~mask


def save(path,p,private=False):
    """Atomically replace PATH. Keep an existing file's permissions; private copies are owner-only."""
    validate(p)
    path=Path(path).absolute() if os.name == "nt" else Path(path).resolve()
    if path.suffix.lower()!=".gped":raise ValueError("Projects use the .gped extension")
    if any(o.get("paint") for o in p["props"].values()):
        if not private:raise ValueError("Use Save a copy as project to include project textures")
        import paint
        p=paint.private_data(p)
    data=json.dumps(p,indent=2,ensure_ascii=False)+"\n"
    limit = PRIVATE_LIMIT if private else LOOSE_LIMIT
    if len(data.encode("utf-8"))>limit:raise ValueError("Project exceeds size limit")
    if os.name == "nt":
        from project_storage import locked, read, relative, replace
        relative(path.name)
        with locked(path.parent):
            try:
                read(path, limit)
            except FileNotFoundError:
                pass
            replace(path,data.encode("utf-8"))
        return
    try:mode=stat.S_IMODE(path.stat().st_mode)
    except FileNotFoundError:mode=0o600 if private else default_mode()
    with tempfile.NamedTemporaryFile("w",dir=path.parent,prefix=".gped-",delete=False,encoding="utf-8") as f:
        tmp=Path(f.name)
        try:
            f.write(data)
            f.flush()
            if hasattr(os,"fchmod"):os.fchmod(f.fileno(),mode)
            os.fsync(f.fileno())
            f.close();os.replace(tmp,path)
        finally:tmp.unlink(missing_ok=True)
