#!/usr/bin/python3
"""Integrated construction checks against installed media under an isolated profile."""
from copy import deepcopy
import os
import json
from pathlib import Path
import runpy
import sys
import tempfile
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"editor"))
from construction import *
from block_checks import compare,draw,constraints
from block_library import Index,edges
from block_link import Tables,Linked,preview
from custom_maps import CITY,new_map
from project import load,save,validate
from build import linked_assets,compile_project,OverlayDisc
from world_assets import placements,read_regions
from collision_assets import sector_data
from recovery import Recovery
from assets import AssetBank
from terrain import block_preview

def rejects(fn,reason):
    try:fn()
    except ValueError as e:
        assert reason in str(e),e
        return
    raise AssertionError(reason)

def oracle(index,ref,side,turn=0,level=0):
    """Reference search over every slot, rotation and legal base without the profile index."""
    from collections import defaultdict
    from block_library import opposite
    floor,lanes=opposite(index.rows[ref][-1][(side-turn)%4])
    found=defaultdict(set)
    for dest,row in index.rows.items():
        if not row[2]:continue
        for r in range(4):
            f,l=row[-1][(side+2-r)%4]
            for y in range(-32,32):
                dy=y-level
                if f[0][2]+dy==floor[0][2] and all(
                        a==p and b==q and h+dy==z and c==s and d==t and (not c or k+dy==j)
                        for (a,b,h,c,d,k),(p,q,z,s,t,j) in zip(f,floor)):
                    found[dest,r,y].add("floor")
                if lanes and l and l[0][2]+dy==lanes[0][2] and len(l)==len(lanes) and all(
                        x==u and d==v and h+dy==z for (x,d,h),(u,v,z) in zip(l,lanes)):
                    found[dest,r,y].add("lanes")
    for (dest,r,delta),n in index.original[ref,(side-turn)%4].items():
        if -32<=level+delta<=31 and index.rows[dest][2]:
            found[dest,(turn+r)%4,level+delta].add("original")
    return found


def profiles():
    idx=Index().build()
    assert not idx.errors
    for side in range(4):
        constraints=[("W-M1/36",side,0,0,None)]
        m=idx.candidates(constraints)
        assert m==idx.candidates(constraints,exhaustive=True)
        assert m==oracle(idx,"W-M1/36",side)
        if side==1:
            for r,t in (("W-M1/37",0),("W-M1/8",0),("W-M1/6",1),("P-M1/22",1)):
                assert {"floor","lanes"}<=m[r,t,0]
        if side==0:assert "lanes" in m["W-M1/28",0,16]
    for tag,t,level in (("corner",2,0),("gate-code",1,31),("ramp",3,-32),("void",1,0),("two-level",2,4)):
        ref=next(k for k,v in idx.rows.items() if tag in v[4] and v[2])
        assert idx.candidates([(ref,1,t,level,None)])==oracle(idx,ref,1,t,level)
    print("9 independent searches across 4 turns and all 64 base heights passed")
    def side_of(n,i):return idx.rows[f"W-M1/{n}"][-1][i]
    assert compare(side_of(36,1),side_of(40,3),0)[1]==[2,5,6,8]
    assert "aligned" in compare(side_of(39,1),side_of(40,3),0)[0]
    assert "lanes" in idx.candidates([("W-M1/44",2,0,0,None)])["W-M1/52",0,16]
    c=[("W-M1/"+str(n),d,0,h,None) for d,(n,h) in enumerate(((44,0),(35,0),(28,16),(37,0)))]
    assert ("W-M1/36",0,0) in idx.candidates(c)
    for lock in (None,-32,0,31):
        assert idx.candidates(c,lock)==idx.candidates(c,lock,True)
    print("Four sides, intersected infill, locks, worked placements and lane exceptions passed")

def ownership(tmp):
    p=new_map()
    d=fresh("W-M1/44")
    for key in ("0/7","0/8"):write(p,key,d)
    v=expand(d)
    halves=[k for k,a in v.items() if a.get("source")=="W-M1/5832"]
    assert len(halves)==2 and {v[k.rsplit("/",2)[0]]["source"] for k in halves}=={"W-M1/108","W-M1/107"}
    changes=edit(p,"0/7")["patches"]
    for path in halves:changes[path]=dict(deleted=True)
    changes["add/lamp"]=dict(kind="light",x=0,y=8192,z=0,colour=31744,radius=16384)
    before=deepcopy(p)
    keys=["0/7","0/8"]
    for n in range(4):keys=turn_group(p,keys,1,(2,2))
    assert p==before and recipe(p,"0/8")==d
    rejects(lambda:turn_group(p,keys,1),"Half-cell")
    tile=preview(snapshot(recipe(p,"0/7")))
    r,instances=block_preview(tile,0)
    assert r==roads(v) and not any(rid==5832 for rid,_ in instances)
    lamps=[]
    from types import SimpleNamespace
    list(placements(tile.grid,region=SimpleNamespace(x=0,z=0,columns=1,rows=1,cells=b"\0\0"),lamps=lamps))
    assert (65536,8192,65536,31744,16384) in [v[2] for v in lamps]
    f=tmp/"tower.gpedprefab"
    a=prefab(d,"Tower")
    publish(f,a)
    assert check_prefab(json.loads(f.read_text()))==a
    write(p,"0/18",d,link=a)
    record=p["blocks"]["0/18"]
    record["recipe"]["patches"][halves[0]]=dict(x=128)
    other=deepcopy(d)
    other["patches"][halves[0]]=dict(x=256)
    rejects(lambda:update(record,prefab(other,"Tower")),"Conflicting")
    assert record["link"]==a
    other["patches"]={halves[1]:dict(y=32768)}
    update(record,prefab(other,"Tower"))
    assert record["recipe"]["patches"][halves[0]]["x"]==128
    group=assembly(p,["0/7","0/8"],"0/7","Pair")
    publish(f,group)
    assert check_shelf(json.loads(f.read_text()))==group
    places=footprint(p,"0/14",group,1,0)
    assert list(places)==["0/14","0/20"]
    rejects(lambda:footprint(p,"0/5",group,0,0),"outside")
    rejects(lambda:check_shelf(dict(group,base=8)),"checksum")
    d2=deepcopy(d)
    d2["patches"][halves[0]]=dict(hidden=True)
    assert halves[0] in expand(d2) and halves[0] not in expand(visible_recipe(d2))
    malformed=deepcopy(p)
    edit(malformed,"0/8")["patches"]["add/missing"]=dict(kind="part")
    rejects(lambda:validate(malformed),"Incomplete")
    bad=deepcopy(p)
    bad["blocks"]["0/18"]["recipe"]["source"]="W-M999/1"
    save(tmp/"missing.gped",bad)
    assert load(tmp/"missing.gped")==bad
    rejects(lambda:linked_assets(bad),"outside")
    save(tmp/"test.gped",p)
    assert p==load(tmp/"test.gped")
    recovery=Recovery()
    recovery.write(p)
    assert load(recovery.folder/"unsaved.gped")==p
    recovery.clear()
    # Atomic staging must leave the previous package in place.
    with patch("build.compile_gp2",side_effect=InterruptedError()):
        try:compile_project(p,tmp/"interrupted")
        except InterruptedError:pass
        else:raise AssertionError("Expected interruption")
        assert not (tmp/"interrupted").exists()
    print("Tower isolation, packed lighting, pivot, prefabs, missing donor, save/reopen, recovery and interruption passed")

def wide():
    p=new_map(width=17,depth=16)
    for i in range(257):
        d=fresh("Flat/0")
        d["patches"]["f/0/0/part/0"]=dict(yaw=(i+1)*4)
        write(p,f"0/{i}",d)
        if i in (253,254,255,256):
            bank=linked_assets(p)
            grid=bank.changed[CITY.grid_id][0]
            assert bank.capacity==(i+2,)*3,bank.capacity
            r=read_regions(grid)[0]
            cells={}
            poses=list(placements(grid,region=r,road_cells=cells))
            assert all(q[0]==50 for q in cells.values())
            assert {t for _,(_,_,_,t) in poses}>={4*(j+1) for j in range(i+1)}
            print("Decoded",bank.capacity,"with explicit road codes")
    return p

def mesh_height():
    p=new_map()
    d=fresh("W-M1/44")
    d["patches"]["m/8/part/0"]=dict(mesh=dict(ops=[["surface",0,-1,0,0,-1,1,0,True],["triangulate",0]]))
    d["patches"]["f/1/1"]=dict(floor=2560)
    write(p,"0/14",d)
    bank=linked_assets(p)
    assert bank.extended
    disc=OverlayDisc(CITY,bank.changed)
    grid=disc.resource(CITY.group,CITY.grid_id)
    r=read_regions(grid)[0]
    actual={}
    instances=list(placements(grid,region=r,ground_cells=actual))
    floors=[(x,z) for (x,z),(_,y,_) in actual.items() if y%2048==512]
    assert len(floors)==1
    sectors,_=sector_data(disc,CITY.group,CITY.grid_id)
    assert any((x,z)==floors[0] and half==8192 and cy+hy==actual[x,z][1] for _,x,cy,z,half,hy,*_ in sectors[0])
    east=draw(fresh("Flat/0"),[(1,3),(6,3)],"Road")
    cross=draw(east,[(4,0),(4,6)],"Road")
    assert roads(expand(cross))[4,4][0]==7
    for op in ("Road","T junction","Junction","Raise","Flatten","Terrace"):
        q=draw(fresh("Flat/0"),[(0,2),(2,2),(2,4)],op,128)
        assert len(q["patches"])==5
        preview(snapshot(q))
    print("Local UV, triangulation, independent fine ground collision and strokes passed")
    from block_checks import structure, native_probes
    for mode in ("Supported bridge","Deck","Overpass","Ramp"):
        q=structure(fresh("Flat/0"),[(0,2),(7,2)],mode)
        row=[v for (x,y),v in roads(expand(q)).items() if y==5]
        if mode=="Ramp":assert [v[5] for v in row]==list(range(2048,32768,4096))
        else:assert all(v[3]==52 and v[5]==32768 for v in row)
        preview(snapshot(q))
    base=new_map()
    write(base,"0/7",fresh("W-M1/36"),1,8)
    assert classic(base)["cells"]["0/7"]==[36,1,8]
    q=load(ROOT/"examples/gped/motorway-workshop.gped")
    note=edit(q,"0/27")["patches"]
    note["closure/E"]=dict(reason="Construction")
    validate(q)
    result=native_probes(q,["0/27"])
    assert len(result)==24 and all(r=="clear" for k,r in result)
    from collections import Counter
    for ref,turn,expected in (
        ("W-M1/37",0,{"clear":6}),
        ("P-M1/22",1,{"clear":6}),
        ("W-M1/8",0,{"clear":6}),
        ("W-M1/6",1,{"junction or no straight lane":3,"lane change needs review":3}),
        ("W-M1/40",0,{"junction or no straight lane":3,"lane ends":3}),
    ):
        variant=deepcopy(q)
        write(variant,"0/28",fresh(ref),turn,replace=True)
        counts=Counter(r for k,r in native_probes(variant,["0/27"]) if k.startswith("0/27 E "))
        assert counts==expected,(ref,turn,counts)
    print("PAL to rotated PC, two PAL straights, junction review and lane ends passed")
    for i in range(4):
        edit(q,"0/27")["patches"][f"add/wall{i}"]=dict(kind="part",source="W-M1/5832",x=-24576,z=-4096-8192*i,y=8192,yaw=0)
    result=native_probes(q,["0/27"])
    assert sum(r=="blocked" for k,r in result)==6 and all(r=="clear" for k,r in result if "+16" in k)
    print("Bridge, ramp, classic export, 24 native lane traversals and six blocked lower samples passed")
    return p

if __name__=="__main__":
    with tempfile.TemporaryDirectory(dir=ROOT/".local") as t:
        tmp=Path(t)
        profiles()
        ownership(tmp)
        p=mesh_height()
        q=wide()
        if "--flight" in sys.argv:
            os.environ.update(SDL_VIDEODRIVER="offscreen",SDL_AUDIODRIVER="dummy",LIBGL_ALWAYS_SOFTWARE="1")
            replay=runpy.run_path(str(ROOT/"verification/gped-custom-maps.py"))["replay"]
            for name,value in (("workshop",load(ROOT/"examples/gped/motorway-workshop.gped")),("edited",p),("wide",q)):
                report=replay(tmp/name,value)
                assert "screen 1" in report["last"]
                print(name,report["last"][:100])
