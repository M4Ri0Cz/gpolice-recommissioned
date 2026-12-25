#!/usr/bin/env python3
"""Stage each populated recipe independently and compare decoded poses, roads and lights."""
from collections import Counter
import csv
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"editor"))
from block_link import mesh_ids, Tables, Linked, AssetBank, placements, SimpleNamespace
from block_library import sources, library
from construction import fresh
from custom_maps import CITY
from media import u32, u16
from preview_lighting import surfaces
from world_assets import COMPACT_LOD

def read(grid,n):
    roads,lights={},[]
    reg=SimpleNamespace(x=0,z=0,columns=1,rows=1,cells=bytes((n,0)))
    stamps=list(placements(grid,region=reg,road_cells=roads,lamps=lights))
    return stamps,roads,lights

def planes(k,rid):
    raw=k.get(rid)
    if k.game=="gp1":
        return raw[u32(raw,30):u32(raw,34)] if u16(raw,2)&64 else b""
    if not u16(raw,0)&64:return b""
    start=48 if u16(raw,0)&256 else 40
    return raw[start:start+12*u16(raw,start+6)]

def run(path):
    totals=Counter()
    split=solid=0
    with open(path,"w") as f:
        w=csv.writer(f,delimiter="\t",lineterminator="\n")
        w.writerow(["Source","Result","Detail"])
        for name in sources():
            k=library(name)
            bank=AssetBank(CITY)
            checked=set()
            for n in range(k.block_count):
                before=read(k.grid,n)
                if not before[0]:continue
                ref=f"{name}/{n}"
                try:
                    t=Tables(bank)
                    t.add(fresh(ref))
                    grid=t.finish(bytearray(CITY.grid[:u32(CITY.grid,20)]))
                    linked=Linked(grid,bank)
                    after=read(grid,0)
                    if before[1:]!=after[1:]:raise ValueError("Road or light mismatch")
                    # A large OEM mesh can require several co-located PAL shapes.
                    expected=[]
                    for src,pose in before[0]:
                        targets=mesh_ids(bank,k,src)
                        for dest in targets:
                            if dest not in checked:
                                if planes(k,src)!=planes(linked,dest):raise ValueError(f"Collider mismatch on {src}")
                                solid+=bool(planes(k,src))
                            expected.append((dest,pose))
                    if expected!=after[0]:raise ValueError("Placement or model order mismatch")
                    split+=len(before[0])!=len(expected)
                    for rid,pose in after[0]:
                        if rid not in checked:
                            if u16(linked.get(rid),0)==COMPACT_LOD:raise ValueError(f"Far-only model {rid}")
                            surfaces(linked,rid)
                            checked.add(rid)
                    status,detail="linked",""
                except Exception as exc:
                    status,detail="review",str(exc)
                    bank=AssetBank(CITY)
                    checked.clear()
                w.writerow([ref,status,detail])
                totals[status]+=1
            f.flush()
            print(name,dict(totals),flush=True)
    print("Blocks with split models",split,"solid plane comparisons",solid)
    assert totals=={"linked":10649},totals

if __name__=="__main__":run(sys.argv[1])
