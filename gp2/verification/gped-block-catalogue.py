#!/usr/bin/env python3
"""Compare the local analysis TSVs with a freshly decoded installation."""
from collections import Counter, defaultdict
import csv
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"editor"))
from block_library import edges, Index, counts, library, donor, opposite, normalise, SIDES

def rows(name,skip):
    with (Path(sys.argv[1])/(name+".txt")).open() as f:
        for _ in range(skip):next(f)
        yield from csv.reader(f,delimiter="\t")

def expand(text):
    for chunk in text.split(","):
        a,_,b=chunk.partition("-")
        yield from range(int(a),int(b or a)+1)

def verify():
    idx=Index().build()
    print(len(idx.rows), len(idx.groups),idx.errors,flush=True)
    assert not idx.errors
    sources=list(rows("Sources",2))
    assert {a[0] for a in sources}==set(idx.fingerprints)
    for name,*data in sources:
        k=library(name)
        n,m,f=counts(k)
        v=[idx.rows[f"{name}/{i}"] for i in range(n)]
        assert [len(k.regions),n,sum(bool(r[2]) for r in v),sum(bool(r[1]) for r in v),
                sum(r[1] for r in v),m,f]==list(map(int,data[:7])),name
        assert {i for i,r in enumerate(v) if not r[2]}==set(expand(data[-1]))
    assert sum(r[2]>0 for r in idx.rows.values())==10649
    assert sum(r[2]>0 and not r[1] for r in idx.rows.values())==75
    print("99 grids, 10649 populated, 75 unused, parts",list(map(len,idx.parts)),flush=True)
    from types import SimpleNamespace
    from world_assets import placements
    turns_checked=0
    for ref,(_,uses,models,lights,tags,sides) in idx.rows.items():
        k,n=donor(ref)
        for t in range(1,4):
            r=SimpleNamespace(x=0,z=0,columns=1,rows=1,cells=bytes([n,t]))
            roads={}
            list(placements(k.grid,region=r,road_cells=roads))
            assert edges(roads)==sides[-t:]+sides[:-t],(ref,t)
            turns_checked+=1
    print("Rotated perimeter comparisons",turns_checked,flush=True)
    profiles=defaultdict(set)
    wrong=Counter()
    checked_counts={}
    for ref,side,f,h,pc,w,l,y,pl,wl,uses,models,lights,tags in rows("Block-edges",3):
        row=idx.rows[ref]
        assert tuple(map(int,(uses,models,lights)))==row[1:4],ref
        edge=row[-1][SIDES.index(side)]
        for kind,prof,level in [(0,f,h),(1,l,y)]:
            pattern,height=normalise(opposite(edge),kind)
            if (not pattern)!=(prof=="-") or level!="-" and height!=int(level):wrong[prof[0]+" height"]+=1
            if prof!="-":
                profiles[prof].add(pattern)
                key=(kind,pattern,height)
                if key not in checked_counts:
                    refs={r for r,j,base in idx.by_profile[kind,pattern] if -32<=height-base<=31}
                    checked_counts[key]=[sum(r.startswith(game) for r in refs) for game in "PW"]
                pair=(pl,wl) if kind else (pc,w)
                if checked_counts[key]!=list(map(int,pair)):wrong["count"]+=1
    print("profiles",len(profiles),Counter((p[0],len(v)) for p,v in profiles.items()),wrong,flush=True)
    observed=set(profiles)
    total=0
    for prof,name,slots,*turns,height,flag in rows("Fit-groups",3):
        if flag=="no facing match":continue
        rot=int(turns[0])
        assert [int(v) for v in turns]==[(rot+s)%4 for s in range(4)]
        for n in expand(slots):
            ref=f"{name}/{n}"
            pattern,level=normalise(idx.rows[ref][-1][(2-rot)%4],int(prof[0]=="L"))
            if prof not in observed and not profiles[prof]:profiles[prof].add(pattern)
            if pattern not in profiles[prof] or level!=int(height):wrong[prof[0]+" fit"]+=1
            total+=1
    print("expanded",total,wrong,flush=True)
    count=exceptions=0
    for ref,s,b,t,h,n,evidence in rows("Original-neighbours",2):
        t,h,n=map(int,(t,h,n));side=SIDES.index(s)
        assert idx.original[ref,side][b,t,h]==n
        assert idx.original[b,(side+2-t)%4][ref,(-t)%4,-h]==n
        a=opposite(idx.rows[ref][-1][side])
        dest=idx.rows[b][-1][(side+2-t)%4]
        flags=""
        for i in (0,1):
            x,y=normalise(a,i);p,q=normalise(dest,i)
            if x and x==p and y==q+h:flags+="FL"[i]
        if (flags or "review")!=evidence:wrong["evidence"]+=1
        if (a[1] or dest[1]) and "L" not in flags:exceptions+=n
        count+=n
    print("shared",count//2,"review",exceptions//2,wrong)
    for side in (0,1):
        constraints=[("W-M1/36",side,0,0,None)]
        result=idx.candidates(constraints,0)
        print(SIDES[side],len({r for (r,_,_),v in result.items() if "floor" in v}))
        assert result==idx.candidates(constraints,0,True)
    assert not wrong and count==80060 and exceptions==734

if __name__=="__main__":verify()
