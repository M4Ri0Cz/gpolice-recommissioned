"""The map light's import step (surface shading stage 2, docs/SURFACE-SHADING.md#lamps-cache).

export_world() is world_assets.export_world, also writing city-lamps.bin
(WOJCLT3) beside city-lights.bin, which stays WOJCLT2 byte for byte. The
mission importer (import_mission.prepare) and GPed's map build
(editor/build.py) call it, and this module's bytes are part of a cache
folder's name, so a change here imports every mission once more.

While it runs, world_assets.city_light_selector and flatten_world are
versions that also name the lamps behind each placement's two lamp slots.
Everything world_assets writes is unchanged (checked: Story 1 imports
byte-identical apart from the added file).

city-lamps.bin: b"WOJCLT3\\0", u32 regions; per region u32 lamp count, each
<3iHH2h> (x, y, z, colour, radius with the flicker channel in its low byte,
owner coarse cell x, z); then for the region mesh and each replacement, in
city-lights.bin's order: u32 group count, per group <BH> kind and n, then n
i32 lamp indices (kind 0 none, 1 ground: every lamp of the corner pools that
reaches one of its corners, 2 piece: the lamps behind its two slots, -1 for an
empty slot); after the region mesh's groups, u32 replacement count.
"""
from array import array
from collections import defaultdict
from functools import lru_cache
import math
from pathlib import Path
import struct

import world_assets as wa

_regions = []        # per region: [select, region mesh lists, [replacement lists]]


def instance_lamp_choice(sources, x, y, z, pavement, flat):
    """world_assets.instance_lamps (GP3DGR 800efd24), also giving the position in
    `sources` of the lamp behind each slot (-1 for an empty slot)."""
    slots = [(0,0,0,0,0,0)]*2
    picks = [-1,-1]
    for index, source in enumerate(sources):
        chosen = wa.instance_lamps([source], x, y, z, pavement, flat)[0]
        strength = chosen[0]
        if not strength:
            continue
        slot = 1 if slots[1][0] < slots[0][0] else 0
        if strength <= slots[slot][0]:
            continue
        slots[slot] = chosen
        picks[slot] = index
    return tuple(slots), tuple(picks)


def city_light_selector(lamps):
    """world_assets.city_light_selector with lamps named by their place in the
    region's table, so that the lamps behind each choice can be written."""
    buckets = defaultdict(list)
    for index, (owner, level, source) in enumerate(lamps):
        buckets[owner, level].append(index)

    @lru_cache(None)
    def candidates(owner):
        cx, cz = owner
        sources = list(buckets[owner, 0x6c])
        # 800eee3c: own coarse lamps, the eight neighbours, then own subcells (world_assets).
        for dx, dz in ((-1,0),(1,0),(0,1),(0,-1),(-1,1),(1,1),(1,-1),(-1,-1)):
            neighbour = cx+dx, cz+dz
            sources.extend(buckets[neighbour, 0x6c])
            sources.extend(buckets[neighbour, 0x70])
        sources.extend(buckets[owner, 0x70])
        return tuple(sources)

    @lru_cache(None)
    def choice(owner, x, y, z, pavement, flat):
        indices = candidates(owner)
        slots, picks = instance_lamp_choice([lamps[i][2] for i in indices], x, y, z, pavement, flat)
        return slots, tuple(indices[p] if p >= 0 else -1 for p in picks)

    def select(owner, x, y, z, pavement, flat):
        return choice(owner, x, y, z, pavement, flat)[0]
    select.pick = lambda owner, x, y, z, pavement, flat: choice(owner, x, y, z, pavement, flat)[1]
    select.lamps = lamps
    return select


# The map light (docs/SURFACE-SHADING.md#lamps): a ground corner is measured at
# the 4,096-unit lattice point within 128 units of it (otherwise at its own
# rounded position), its height rounded to 64, so that every tile sharing the
# corner measures the same point. The renderer's surface_lamps.hpp applies the
# same rule to the same single-precision vertex.
def lamp_corner(x, y, z):
    def lattice(c):
        r = math.floor(c/4096+.5)*4096
        return int(r) if abs(c-r) <= 128 else math.floor(c+.5)
    return lattice(x), int(math.floor(y/64+.5)*64), lattice(z)


def lamp_pool_owners(px, pz):
    """The coarse cells whose lamps a ground corner may choose from: the 3 x 3
    block of candidates() around each coarse cell that the corner touches (one,
    two or four)."""
    xs = {px >> 17} | ({(px >> 17) - 1} if px % 131072 == 0 else set())
    zs = {pz >> 17} | ({(pz >> 17) - 1} if pz % 131072 == 0 else set())
    return {(cx+dx, cz+dz) for cx in xs for cz in zs for dx in (-1,0,1) for dz in (-1,0,1)}


def light_distance(dx, dy, dz):
    """GP3DGR800fbf18, as model_lighting.hpp's light_distance."""
    x,y,z = abs(dx),abs(dy),abs(dz)
    xy = max(x,y)+(min(x,y)>>1)
    return max(xy,z)+(min(xy,z)>>1)


def corner_lamp_lists(geometry, light_groups, select, lamp_groups):
    """For city-lamps.bin: per light group, (kind, lamp indices). Ground (kind 1):
    every lamp of the corner pools that reaches one of the group's corners, by
    the pavement rule (limit R). A placed piece (kind 2): the lamps behind its
    two WOJCLT2 slots (-1 empty)."""
    lamps = select.lamps
    by_owner = defaultdict(list)
    for index,(owner,_,_) in enumerate(lamps):
        by_owner[owner].append(index)
    flat = array("f")
    for _,vertices in sorted(geometry.items()):
        flat.extend(vertices)
    reach = {}
    def reaching(corner):
        if corner not in reach:
            px,py,pz = corner
            found = []
            for owner in lamp_pool_owners(px,pz):
                for index in by_owner.get(owner,()):
                    lx,ly,lz,_,radius = lamps[index][2]
                    if light_distance(lx-px,ly-py,lz-pz) < radius:
                        found.append(index)
            reach[corner] = found
        return reach[corner]
    out = []
    for (x,y,z,first,count,spec),(pavement,pick) in zip(light_groups,lamp_groups):
        if pavement:
            found = set()
            for i in range(first,first+count):
                found.update(reaching(lamp_corner(flat[8*i],flat[8*i+1],flat[8*i+2])))
            out.append((1,sorted(found)))
        else:
            out.append((2,list(pick)))
    return out


def flatten_world(instances, models, surfaces, compact, mutable_keys, normal_batches=None, light_groups=None, light_setup=None, model_flags=None, flag_batches=None, lamp_groups=None):
    """world_assets.flatten_world, also recording (pavement, the lamps behind its two
    slots) per light group; with a light selector from city_light_selector it
    records the group lists for city-lamps.bin."""
    if light_groups is not None and light_setup and lamp_groups is None:
        lamp_groups = []
        start = len(light_groups)
        result = flatten_world(instances, models, surfaces, compact, mutable_keys, normal_batches, light_groups, light_setup,
                               model_flags, flag_batches, lamp_groups)
        _record(light_setup[0], corner_lamp_lists(result[0], light_groups[start:], light_setup[0], lamp_groups))
        return result
    geometry = defaultdict(lambda: array("f"))
    solids = []
    spans = defaultdict(list)
    lights = defaultdict(list)
    # Per light group, for city-lamps.bin: (pavement, the lamps behind its two slots).
    lamp_picks = defaultdict(list)

    @lru_cache(None)
    def oriented_normals(rid,heading):
        return wa.vertex_normals(surfaces[rid],heading)

    @lru_cache(None)
    def oriented(rid, heading):
        groups = {}
        points = []
        for material, vertices in models[rid].items():
            transformed = []
            factors = [(tuple(wa.outdoor_light(n,heading) for n in s) if isinstance(s,list)
                        else (wa.outdoor_light(s,heading),)*3) for s in surfaces[rid][material]]
            for i, (x, y, z, u, v, r, g, b) in enumerate(vertices):
                rx, rz = wa.rotate(x, z, heading)
                points.append((rx, y, rz))
                light = factors[i // 3][i % 3]
                transformed.append((rx, y, rz, u, v, r * light, g * light, b * light))
            groups[material] = transformed
        if not points:
            return groups, None
        axes = list(zip(*points))
        return groups, tuple(min(a) for a in axes) + tuple(max(a) for a in axes)

    for rid, (x, y, z, heading) in instances:
        if light_setup:
            select,levels,scales = light_setup
            level,owner = levels.get((rid,(x,y,z,heading)),(0x34,(int(x)>>17,int(z)>>17)))
            pavement = rid in compact
            flat = not pavement and level==0x30 and scales[rid]>=2000
            lighting = (int(flat),*select(owner,int(x),int(y),int(z),pavement,flat))
            pick = (pavement,select.pick(owner,int(x),int(y),int(z),pavement,flat)) if lamp_groups is not None else None
        else:
            lighting = (0,(0,)*6,(0,)*6)
            pick = (False,(-1,-1))
        groups, box = oriented(rid, heading)
        key=(int(x)>>7,int(z)>>7)
        removable=rid not in compact and (key in mutable_keys or 1670<=rid<=1672)
        for material, vertices in groups.items():
            if flag_batches is not None:
                flag_batches[material].extend(model_flags[rid][material])
            if normal_batches is not None:
                normal_batches[material].extend(oriented_normals(rid,heading)[material])
            batch = geometry[material]
            if light_groups is not None and vertices:
                lights[material].append((round(x),round(y),round(z),len(batch)//8,len(vertices),lighting))
                lamp_picks[material].append(pick)
            if removable and vertices:
                spans[material].append((*key,len(batch)//8,len(vertices)))
            for vx, vy, vz, tu, tv, r, g, b in vertices:
                batch.extend((vx + x, vy + y, vz + z, tu, tv, r, g, b))
        if rid not in compact and box and box[4] - box[1] >= 2048:
            solids.append((box[0] + x, box[1] + y, box[2] + z, box[3] + x, box[4] + y, box[5] + z))
    ranges=[]
    first=0
    for material,vertices in sorted(geometry.items()):
        ranges.extend((x,z,first+offset,n) for x,z,offset,n in spans[material])
        if light_groups is not None:
            light_groups.extend((x,y,z,first+offset,n,spec) for x,y,z,offset,n,spec in lights[material])
            if lamp_groups is not None:
                lamp_groups.extend(lamp_picks[material])
        first+=len(vertices)//8
    return geometry, solids, ranges

def _record(select, lists):
    if _regions and _regions[-1][0] is select:
        _regions[-1][2].append(lists)
    else:
        _regions.append([select, lists, []])


def write_city_lamps(path):
    """city-lamps.bin from the regions recorded by the last export_world."""
    with Path(path).open("wb") as out:
        out.write(b"WOJCLT3\0"); out.write(struct.pack("<I", len(_regions)))
        for select, groups, variants in _regions:
            out.write(struct.pack("<I", len(select.lamps)))
            for (cx, cz), _, (x, y, z, colour, radius) in select.lamps:
                out.write(struct.pack("<3iHH2h", x, y, z, colour, radius, cx, cz))
            for lists in [groups, *variants]:
                out.write(struct.pack("<I", len(lists)))
                for kind, indices in lists:
                    out.write(struct.pack("<BH", kind, len(indices)))
                    out.write(struct.pack(f"<{len(indices)}i", *indices))
                if lists is groups:
                    out.write(struct.pack("<I", len(variants)))


def export_world(disc, output_path, mission=None, **options):
    """world_assets.export_world, also writing city-lamps.bin. A world without
    city light groups has none; one left from another world is removed."""
    path = Path(output_path).with_name("city-lamps.bin")
    kept = wa.city_light_selector, wa.flatten_world
    _regions.clear()
    try:
        wa.city_light_selector, wa.flatten_world = city_light_selector, flatten_world
        report = wa.export_world(disc, output_path, mission, **options)
        path.unlink(missing_ok=True)
        if _regions:
            write_city_lamps(path)
    finally:
        wa.city_light_selector, wa.flatten_world = kept
        _regions.clear()
    return report
