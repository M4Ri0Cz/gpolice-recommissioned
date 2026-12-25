#!/usr/bin/python3
"""Rebuild PAL terrain on the original district headers, then compare native consumers."""
from pathlib import Path
import sys
import struct
from dataclasses import replace
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"editor"))
from block_library import sources,library
from construction import fresh
from block_link import Tables
from assets import AssetBank
from build import OverlayDisc
from media import u32,pal
from urban_regions import read_regions
from world_assets import placements
from collision_assets import sector_data


def check(name):
    k=library(name)
    tables=Tables(AssetBank(k))
    header=bytearray(k.grid[:u32(k.grid,20)])
    for i,r in enumerate(k.regions):
        start=u32(header,u32(header,4)+4*i)+28+len(r.gate_records)+len(r.link_records)
        for j,source in enumerate(r.cells[::2]):
            n=tables.add(fresh(f"{name}/{source}"))
            if n>255:tables.refs[0][r.x,r.z,j]=n
            header[start+2*j]=n&255
    grid=tables.finish(header)
    counts=[len(k.regions),0,0,0,0,0]
    for a,b in zip(k.regions,read_regions(grid),strict=True):
        assert replace(a,cells=b.cells)==b and a.cells[1::2]==b.cells[1::2],name
        counts[1]+=len(a.gate_records)//16
        def expand(raw,region):
            roads,lamps={},[]
            stamps=list(placements(raw,region=region,perimeter=True,road_cells=roads,lamps=lamps))
            return stamps,roads,lamps
        expected=expand(k.grid,a)
        actual=expand(grid,b)
        for j,(x,y) in enumerate(zip(expected,actual)):
            assert x==y,(name,["model poses","roads","lights"][j])
            counts[2+j]+=len(x)
    disc=OverlayDisc(k,{k.grid_id:(grid,(),0)})
    def sectors(source):
        gates=[]
        cells,planes=sector_data(source,k.group,k.grid_id,gate_records=gates)
        return cells,planes,gates
    before=sectors(pal())
    after=sectors(disc)
    assert before==after,(name,"collision or gates")
    counts[5]=sum(map(len,before[0]))
    return counts


if __name__=="__main__":
    total=[0]*6
    num=0
    for name in sources():
        if name.startswith("W-"):
            values=check(name)
            total=[a+b for a,b in zip(total,values)]
            num+=1
            print(name,*values,flush=True)
    print("Grids, regions, gates, poses, roads, lights, sector records",num,*total)
