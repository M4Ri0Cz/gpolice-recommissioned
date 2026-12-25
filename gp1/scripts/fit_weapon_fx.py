#!/usr/bin/env python3
"""Fit the explosion meshes' growth and cooling to the original sprite frames
(docs/WEAPON-EFFECTS.md#sizes).

For each keyframe of the fireball and firecloud meshes this reads the original
frame the game would be showing (GpKlm 1 to 4, GpFbmbx), measures how much of
the sprite is lit, how much is hot and how bright its middle is, and searches
for the shell radius, the heat and the share of that heat kept by the middle
that give the mesh the same three measures when drawn with the game's shading.
It prints the values to paste into FIREBALL and FIRECLOUD in
scripts/weapon_fx_model.py, or with --check only compares the current values.
The original archives are read-only and nothing from them is written out.
"""
import argparse,copy,sys
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from bloom_resources import Resources,decode_texture
import weapon_fx_model as model
import preview_weapon_fx as preview

LIT,HOT=48,140           # lit: brightest channel above LIT; hot: green above HOT (yellow or whiter)
MIDDLE=0.2               # the middle: within this fraction of the half-width of the centre
SIZE=96                  # pixels across the sprite
VIEWS=((1,0.3,0.2),(-0.2,1,0.4))
SOURCES={'fireball':(['%dklam%%02d'%k for k in (1,2,3,4)],28),'firecloud':(['fbmb%02d'],25)}

def areas(rgb):
    """Radius of a disc with the lit area, and with the hot area, as fractions of the
    half-width; and the middle's level: mean green and blue within MIDDLE of the centre, 0 to 1."""
    half=rgb.shape[1]/2;y,x=np.mgrid[0:rgb.shape[0],0:rgb.shape[1]]
    middle=np.hypot(x-rgb.shape[1]/2+.5,y-rgb.shape[0]/2+.5)<MIDDLE*half
    return np.array([((rgb.max(2)>LIT).sum()/np.pi)**.5/half,((rgb[:,:,1]>HOT).sum()/np.pi)**.5/half,
                     rgb[middle][:,1:3].astype(float).mean()/255])

def originals(resources,name):
    patterns,frames=SOURCES[name];by_name={n:i for i,n in resources.names.items()}
    out=[]
    for f in range(frames):
        rows=[]
        for pattern in patterns:
            w,h,rgba=decode_texture(resources,by_name['TEX '+pattern%(f+1)])
            pixels=np.frombuffer(bytes(rgba),np.uint8).reshape(h,w,4)[:,:,:3].copy()
            key=(pixels[:,:,2]>200)&(pixels[:,:,0]<40)&(pixels[:,:,1]<40)   # the cutout key colour
            pixels[key]=0;rows.append(areas(pixels))
        out.append(np.mean(rows,0))
    return np.array(out)

def target(frames_measured,progress):
    """The measurement the game shows at this progress: frame f covers [f, f+1) / frames."""
    count=len(frames_measured);x=np.clip(progress*count-0.5,0,count-1)
    a=int(np.floor(x));b=min(a+1,count-1);t=x-a
    return frames_measured[a]*(1-t)+frames_measured[b]*t

def measure(name,spec,keyframe):
    # The fit sees only the layers that recreate the original frames, not the
    # stronger parts added on 13 December 2026 (model.fire_extras).
    asset=getattr(model,name)(spec,extras=False);progress=keyframe/(len(spec['spread'])-1)
    return np.mean([areas(preview.draw(asset,progress,SIZE,eye,model.SPRITE)) for eye in VIEWS],0)

def bisect(evaluate,low,high,wanted,steps=6):
    for _ in range(steps):
        middle=(low+high)/2
        if evaluate(middle)<wanted:low=middle
        else:high=middle
    return (low+high)/2

def fit(name,spec,measured):
    spec=copy.deepcopy(spec);count=len(spec['spread'])
    for k in range(count):
        want=target(measured,k/(count-1))
        if k==count-1 or want[0]<0.02:
            spec['heat'][k]=0.0;spec['centre'][k]=spec['centre'][k-1] if k else 1.0
            spec['spread'][k]=spec['spread'][k-1] if k else spec['spread'][k];continue
        def with_values(spread,heat,centre):
            spec['spread'][k],spec['heat'][k],spec['centre'][k]=spread,heat,centre;return measure(name,spec,k)
        spread,heat,centre=spec['spread'][k],max(spec['heat'][k],0.3),spec['centre'][k]
        for _ in range(3):
            if want[1]>0.02:
                spread=bisect(lambda s:with_values(s,heat,centre)[0],0.08,0.75,want[0])
                heat=bisect(lambda h:with_values(spread,h,centre)[1],0.05,1.0,want[1])
            else:   # nothing hot is left: the cloud keeps its size and only cools
                spread=spec['spread'][k-1] if k else spread
                heat=bisect(lambda h:with_values(spread,h,centre)[0],0.02,0.9,want[0])
            centre=bisect(lambda c:with_values(spread,heat,c)[2],0.0,1.2,want[2])
        spec['spread'][k],spec['heat'][k],spec['centre'][k]=round(float(spread),3),round(float(heat),3),round(float(centre),3)
        print(f'  {name} keyframe {k}: original lit {want[0]:.2f} hot {want[1]:.2f} middle {want[2]:.2f}; mesh {np.round(measure(name,spec,k),2)}',flush=True)
    return spec

AREA_LIMIT,MIDDLE_LIMIT=0.08,0.12   # what --check accepts

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--data',type=Path,default=ROOT/'local/oem-disc')
    p.add_argument('--check',action='store_true',help='report the current values against the original frames; fit nothing')
    a=p.parse_args();resources=Resources(a.data);worst=np.zeros(3)
    for name,current in (('fireball',model.FIREBALL),('firecloud',model.FIRECLOUD)):
        measured=originals(resources,name)
        if a.check:
            count=len(current['spread'])
            for k in range(count):
                want,got=target(measured,k/(count-1)),measure(name,current,k)
                worst=np.maximum(worst,np.abs(want-got))
                print(f'{name} keyframe {k}: original lit {want[0]:.2f} hot {want[1]:.2f} middle {want[2]:.2f}; mesh lit {got[0]:.2f} hot {got[1]:.2f} middle {got[2]:.2f}')
            continue
        spec=fit(name,current,measured)
        print(f"{name.upper()}: spread={spec['spread']},\n    heat={spec['heat']},\n    centre={spec['centre']}")
    if a.check:
        # The middle of the firecloud's first frames stays brighter than the original's:
        # its billows overlap there and the fit cannot take away more than all their heat.
        print(f'largest differences: lit area {worst[0]:.2f}, hot area {worst[1]:.2f} (of the half-width; limit {AREA_LIMIT}); '
              f'middle {worst[2]:.2f} (of full brightness; limit {MIDDLE_LIMIT})')
        return 0 if worst[0]<=AREA_LIMIT and worst[1]<=AREA_LIMIT and worst[2]<=MIDDLE_LIMIT else 1
    return 0

if __name__=='__main__':
    sys.exit(main())
