#!/usr/bin/env python3
"""Generate the weapon-fire shape catalogue (docs/WEAPON-EFFECTS.md).

Lists every archive copy of the original effect shapes that Remastered weapon
fire replaces, so the game can recognise one at draw time by its archive
location and size. The original archives are read-only. The catalogue holds
locations, sizes and names only: no original geometry or artwork.

Since 15 December 2026 it also holds the identities of the four lens flare
images (TEX lf1 to lf4), as a 64-bit fingerprint of each decoded image, raw and
under every Gamma Correction level, so the game can recognise one when it is
loaded (docs/WEAPON-EFFECTS.md#flare). Fingerprints only: no pixels.
"""
import argparse,math,re,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from bloom_resources import Resources

# kind, variant, frame, frames: see gp_weapon_fx_kind in src/render/weapon_fx.c.
TRACERS=['GpTracer','GpTracerBlue','GpTracerGreyBlue','GpTracerGreen','GpTracerPinkBlue',
         'GpTracerPurpleBlue','GpTracerPurple','GpTracerRed']
SINGLE={'MuzzleFlash':('MUZZLE',0),'GpSpike1':('SPIKE',0),'GpSpike2':('SPIKE',1),
        'GpHazemaa':('IMPACT_HAZE',0),'GpHazeexp':('EXHAUST_HAZE',0),
        # Missile engine and trail glows: IR (red-gold), hypervelocity (green), Firestreak and Starburst (blue),
        # Rockets (pink; added 15 December 2026).
        'GpGlowmaa':('MISSILE_GLOW',0),'GpGlowmfs':('MISSILE_GLOW',1),'GpGlowmst':('MISSILE_GLOW',2),'GpGlowmhy':('MISSILE_GLOW',3),
        'GpFlashx':('FLASH',0),
        # The bolt of the hypervelocity missile (green) and of the Starburst's submunitions (blue).
        'GpNewLaserGreen':('BOLT',0),'GpNewLaserBlue':('BOLT',1),
        # Glow sprites, particles and the large haze that the Firestreak and the Starburst draw.
        'GpGlowwp':('GLOW',0),'GpGlowwyo':('GLOW',1),'GpPart2':('PARTICLE',0),'GpHazebom':('BURST_HAZE',0),
        # The body of a bomblet (15 December 2026). It is not replaced: the game follows it as it falls
        # (docs/WEAPON-EFFECTS.md#bombs). Its burst is GpHazebom and one GpKlm fireball.
        'GpBmbClstr':('BOMBLET',0),
        # The LASER (16 December 2026): variant 0 its bolt, GpNewLaser, the red one of the three bolt shapes (its
        # discs are the engine glow's texture, glo01), and variant 1 the red haze where it hits, GpHazemag (lasglow).
        # Only the laser draws these two. Its hit also draws GpSpike1 and four GpPart2, which other weapons share:
        # the game knows those by the haze they stand with (docs/WEAPON-EFFECTS.md).
        'GpNewLaser':('LASER',0),'GpHazemag':('LASER',1),
        # Craft engine glows (21 December 2026; docs/WEAPON-EFFECTS.md): glow shapes that only craft carry, as parts
        # of their models. The engine glows that use GpGlowmaa, GpGlowmst, GpGlowmfs or GpGlowwp keep those shapes'
        # kinds above; the game tells a craft's from a missile's or a trail by the model it is a part of.
        'GpGlowwbp':('ENGINE',0),'GpGlowwyo2':('ENGINE',1),'GpGpGlowib':('ENGINE',2),
        # The body of the DROPBOMB (23 December 2026). It is not replaced: the game follows it as it falls, and knows
        # by it that the blast it ends in is a DROPBOMB's and not a BMB-1000's (docs/WEAPON-EFFECTS.md).
        'GpBomb01':('DROPBOMB',0),
        # The dark violet haze that grows and shrinks inside the EPP's hit (23 December 2026). The PLASMA weapon draws it
        # as well, so the kind is that weapon's and the number leaves room for its other shapes: the game replaces it
        # only where an EPP has just struck (docs/WEAPON-EFFECTS.md) and leaves it to the original anywhere else.
        'GpHazemhy':('PLASMA',5),
        # The PLASMA's own shapes (23 December 2026): variants 0 to 4 the pink ring that stands round each glow of the
        # lance and grows in five steps, one shape a step, and 6 the blue-white points thrown from its hit. The EPP's
        # hit throws those points as well: the game knows the PLASMA's by the haze they start beside.
        'GpPlashock1':('PLASMA',0),'GpPlashock2':('PLASMA',1),'GpPlashock3':('PLASMA',2),'GpPlashock4':('PLASMA',3),
        'GpPlashock5':('PLASMA',4),'GpEpbal5':('PLASMA',6),
        # The SUPPLIES crate and its parachute (23 December 2026). Neither is replaced: the green glow that the crate
        # carries is a lamp that blinks and not an engine, and the game knows it by the crate it is a part of.
        'GpCrate01':('CRATE',0),'GpChute01':('CRATE',1)}
# The rings of the BEACON (23 December 2026): six steps for each of its three colours, green, blue and red-gold.
# They are not replaced: the game knows a BEACON by them (docs/WEAPON-EFFECTS.md).
SINGLE.update({f'Gp{letter}smoke{step+1}':('BEACON_RING',6*colour+step) for colour,letter in enumerate('FBR') for step in range(6)})
KINDS=['TRACER','MUZZLE','SPIKE','IMPACT_HAZE','EXHAUST_HAZE','MISSILE_GLOW','FLASH','FIREBALL','SHOCK',
       'BOLT','GLOW','PARTICLE','BURST_HAZE','BOMBLET','LASER','ENGINE','DROPBOMB','PLASMA',
       'BEACON_RING','CRATE']   # appended only: the trace prints these numbers
SEQUENCES=[(re.compile(r'GpKlm([1-4])x(\d\d)$'),'FIREBALL',lambda m:(int(m[1])-1,int(m[2])-1,28)),
           (re.compile(r'GpFbmbx(\d\d)$'),'FIREBALL',lambda m:(4,int(m[1])-1,25)),
           (re.compile(r'GpExp2_(\d+)$'),'FIREBALL',lambda m:(5,int(m[1])-1,15)),
           (re.compile(r'GpExp(\d\d)_2$'),'FIREBALL',lambda m:(6,int(m[1])-1,13)),
           (re.compile(r'GpShockx(\d+)$'),'SHOCK',lambda m:(0,int(m[1])-1,10))]

def classify(name):
    if not name.startswith('SHP '):return None
    name=name[4:]
    if name in TRACERS:return 'TRACER',TRACERS.index(name),0,1
    if name in SINGLE:return (*SINGLE[name],0,1)
    for pattern,kind,fields in SEQUENCES:
        m=pattern.match(name)
        if m:return (kind,*fields(m))
    return None

# The lens flare images, in the order of gp_weapon_fx_flare()'s result (1 to 4).
FLARES=['TEX lf1','TEX lf2','TEX lf3','TEX lf4']
def f32(value):return struct.unpack('<f',struct.pack('<f',value))[0]
def gamma_table(level):
    # As scripts/catalog_bloom_gamma.py: the original loader's palette curve.
    gamma=f32(level*f32(.1)+.01)
    return [math.floor(65535*math.pow(i/256,1/gamma)) for i in range(256)]
def fnv(data):
    h=0xcbf29ce484222325
    for b in data:h=((h^b)*0x100000001b3)&0xffffffffffffffff
    return h
def flares(r):
    """(fingerprint, width, height, flare number) for each image, raw and at each gamma level."""
    ids={name:rid for rid,name in r.names.items() if name in FLARES}
    assert len(ids)==len(FLARES),ids
    out={}
    for number,name in enumerate(FLARES,1):
        tex,_=r.get(ids[name]);w,h,_,flags=struct.unpack_from('<4H',tex);_,pid,bid=struct.unpack_from('<3I',tex,12)
        pal,_=r.get(pid);bmp,_=r.get(bid)
        pixels=[(bmp[12+i//2]>>(4*(i%2)))&15 if flags&4 else bmp[12+i] for i in range(w*h)]
        count=(len(pal)-4)//3
        for level in [None,*range(6,21)]:
            table=gamma_table(level) if level else None;colours=[]
            for i in range(count):
                rgb=pal[4+3*i:7+3*i]
                # The original starts at palette index 1; index 0 stays raw.
                rgb=bytes(max(1,table[c*4]>>10)*4 for c in rgb) if table and i else bytes(c*4 for c in rgb)
                colours.append(rgb+bytes([0 if flags&1 and i==0 else 255]))
            key=(fnv(b''.join(colours[i] for i in pixels)),w,h)
            assert out.setdefault(key,number)==number,(name,level)
    return sorted((h,w,y,n) for (h,w,y),n in out.items())

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--data',type=Path,default=ROOT/'local/oem-disc')
    p.add_argument('--check',action='store_true',help='compare with the committed header instead of writing it')
    a=p.parse_args();r=Resources(a.data);rows=[]
    for (rid,location),row in r.rows.items():
        c=classify(row['name'])
        if c:rows.append((location,row['size'],*c,rid,row['name']))
    rows.sort()
    assert len({x[0] for x in rows})==len(rows)
    kinds=sorted({x[2] for x in rows})
    assert kinds==sorted(KINDS),kinds
    out='''/* Generated by scripts/catalog_weapon_fx.py from the OEM resource archives.
 * Locations, sizes and names only (docs/WEAPON-EFFECTS.md#catalogue). */
#ifndef GP_WEAPON_FX_CATALOG_H
#define GP_WEAPON_FX_CATALOG_H
#include <stddef.h>
#include <stdint.h>
typedef enum { ENUM, GP_FX_KINDS } gp_weapon_fx_kind;
#ifndef GP_WEAPON_FX_FLARE_ONLY
typedef struct {uint32_t location;uint16_t size;uint8_t kind,variant,frame,frames;} gp_weapon_fx_source;
static const gp_weapon_fx_source gp_weapon_fx_sources[]={
'''
    out=out.replace('ENUM',', '.join('GP_FX_'+k for k in KINDS))
    for location,size,kind,variant,frame,frames,rid,name in rows:
        out+=f'{{0x{location:08x}u,{size},GP_FX_{kind},{variant},{frame},{frames}}}, /* {rid} {name[4:]} */\n'
    out+='''};
static const gp_weapon_fx_source *gp_weapon_fx_match(uint32_t location,size_t bytes){
    size_t lo=0,hi=sizeof gp_weapon_fx_sources/sizeof *gp_weapon_fx_sources;
    while(lo<hi){size_t mid=lo+(hi-lo)/2;const gp_weapon_fx_source *s=&gp_weapon_fx_sources[mid];
        if(s->location<location)lo=mid+1;else if(s->location>location)hi=mid;else return s->size==bytes?s:NULL;
    }
    return NULL;
}
#endif
/* The lens flare images (TEX lf1 to lf4): 1 to 4 for a loaded image that is
 * one of them, raw or under a Gamma Correction level; 0 for any other. */
static inline unsigned gp_weapon_fx_flare(unsigned w,unsigned h,const uint8_t *rgba,size_t bytes){
    if(!rgba||w!=h||(w!=16&&w!=32&&w!=64)||bytes!=(size_t)w*h*4)return 0;
    uint64_t hash=UINT64_C(0xcbf29ce484222325);
    for(size_t i=0;i<bytes;i++)hash=(hash^rgba[i])*UINT64_C(0x100000001b3);
    switch(hash){
FLARES    default:return 0;
    }
}
#endif
'''
    out=out.replace('FLARES',''.join(f'    case UINT64_C(0x{h:016x}):return w=={w}?{n}u:0; /* lf{n} */\n' for h,w,y,n in flares(r)))
    path=ROOT/'src/render/weapon_fx_catalog.h'
    if a.check:
        assert path.read_text()==out,'weapon_fx_catalog.h is stale'
    else:path.write_text(out)
    print({k:sum(x[2]==k for x in rows) for k in kinds},'entries',len(rows))
if __name__=='__main__':main()
