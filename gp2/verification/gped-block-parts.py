#!/usr/bin/python3
"""Resolve individual sub-block and pavement replacements, including unused slots."""
from pathlib import Path
import sys
from types import SimpleNamespace
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"editor"))
from block_library import counts,library,sources
from block_link import Tables,Linked
from construction import fresh,expand,roads
from assets import AssetBank
from custom_maps import CITY
from media import u32
from world_assets import placements
from preview_lighting import surfaces


def verify():
    totals=[0,0]
    errors=[]
    for lib in sources():
        bank=AssetBank(CITY)
        seen=set()
        for depth,count in enumerate(counts(library(lib))[1:]):
            for n in range(count):
                design=fresh("Flat/0")
                key=("m/0","f/0/0")[depth]
                ref=f"{lib}/{n}"
                design["patches"][key]=dict(source=ref,turn=n%4)
                try:
                    tables=Tables(bank)
                    tables.add(design)
                    g=tables.finish(bytearray(CITY.grid[:u32(CITY.grid,20)]))
                    linked=Linked(g,bank)
                    cells={}
                    reg=SimpleNamespace(x=0,z=0,columns=1,rows=1,cells=bytes(2))
                    for rid,_ in placements(g,region=reg,road_cells=cells):
                        if rid not in seen:
                            surfaces(linked,rid)
                            seen.add(rid)
                    assert cells==roads(expand(design)),"Road mismatch"
                    totals[depth]+=1
                except Exception as exc:
                    errors.append((key,ref,str(exc)))
                    if len(errors)<=12:print("Review",errors[-1],flush=True)
                    bank=AssetBank(CITY)
                    seen.clear()
        print(lib,totals,len(errors),flush=True)
    assert not errors and totals==[17952,10945]

if __name__=="__main__":verify()
