"""Read-only join of the City browser with an exact media index."""
from collections import defaultdict
import struct
from block_library import library,digest

EMPTY = ("Empty slot",("Empty slots",),("Empty slots",),99,"",0,"empty")
UNKNOWN = ("Unclassified",("Unclassified",),("Special pieces",),99,"",0,"unclassified")
FLAT = ("Flat starter",("Foundations",),("Ground",),-1,"",0,"starter")
ALIASES = {
    "High-rise centre":"downtown city centre skyscrapers highrise towers",
    "Commercial strip":"shops business signs commercial advertising",
    "Housing districts":"residential apartments housing",
    "Open farmland":"fields farm agriculture",
    "Agricultural domes":"cloches farm agriculture",
    "Dome entrances":"portals gates approaches",
    "Ice works":"frozen water ice industrial",
    "Street network":"streets roads",
    "Power grid":"electricity energy power utilities",
    "Freight yards":"logistics warehouses containers",
    "Security posts":"military checkpoints radar",
    "Arming stations":"rearm service platform",
    "Rock canyons":"rock cliffs rocky",
    "Covered transit":"covered transit tunnel",
    "Quarries":"mining extraction",
}


class Catalogue:
    def __init__(self,index):
        self.failure = ""
        self.featured=set()
        try:
            import city_sets_v1
            DESIGNS=city_sets_v1.DESIGNS
            featured=getattr(city_sets_v1,"FEATURED",())
            if not isinstance(DESIGNS,dict):raise ValueError("Missing sets")
        except (AttributeError,ImportError,SyntaxError,ValueError,OSError):
            featured=()
            DESIGNS = {}
            self.failure="Set index unavailable · browse by source"
        self.cards={"Flat/0":FLAT}
        self.flat=digest(library("Flat"))
        self.regions=defaultdict(list)
        self.maps={}
        self.search={"Flat/0":"flat/0 flat starter ground foundation"}
        self.groups=defaultdict(list)
        self.sets=set()
        self.categories=set()
        for name in index.fingerprints:
            for i,r in enumerate(library(name).regions):
                field=(name,i+1)
                cells=list(struct.iter_unpack("<Bb",r.cells))
                self.maps[field]=(r.columns,r.rows,cells)
                for j,(slot,packed) in enumerate(cells):
                    self.regions[f"{name}/{slot}"].append((field,j,packed&3,packed>>2))
        self.order={}
        for ref,(key,n,num,lights,tags,sides) in index.rows.items():
            card=DESIGNS.get(key,UNKNOWN) if num else EMPTY
            try:
                title,sets,cats,rank,group,high,status=card
                if (not isinstance(title,str) or not sets or not cats or not isinstance(rank,int)
                        or not isinstance(high,int) or not all(isinstance(s,str) for s in (*sets,*cats,group,status))):
                    raise ValueError()
            except (ValueError,TypeError):
                self.failure="Damaged descriptions · browse by source"
                card=UNKNOWN
                title,sets,cats,rank,group,high,status=card
            if n and "Unused" in cats:
                cats=tuple(k for k in cats if k!="Unused") or ("Special pieces",)
                card=(title,sets,cats,rank,group,high,status)
            if key in featured and status=="confirmed":self.featured.add(ref)
            self.cards[ref]=card
            self.sets.update(sets)
            self.categories.update(cats)
            if group:self.groups[group].append(ref)
            self.order[ref]=(rank,sets[0],title,high,num,key,ref)
            self.search[ref]=" ".join([ref,title,*sets,*cats,status,tags,
                                      *(ALIASES.get(s,"") for s in sets)]).lower()
        self.sets.update(FLAT[1])
        self.categories.update(FLAT[2])

    def around(self,ref,occurrence):
        (name,number),j,turn,level=self.regions[ref][occurrence]
        cols,rows,cells=self.maps[name,number]
        x,z=j%cols,j//cols
        return [(a-x,b-z,f"{name}/{cells[b*cols+a][0]}",cells[b*cols+a][1]&3,cells[b*cols+a][1]>>2)
                for b in range(max(0,z-1),min(rows,z+2))
                for a in range(max(0,x-1),min(cols,x+2))]


def prepare(index):
    if index is not None:index.city=Catalogue(index)
    return index
