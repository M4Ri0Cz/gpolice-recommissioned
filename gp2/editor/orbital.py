"""Resolve and rebuild the sequel's authored GP3DSP sectors and compound placements."""
from functools import lru_cache
import struct
from dataclasses import replace
from media import kit, media_key, pal, routes, u32
from space_assets import SpaceRegion, read_space_scene


@lru_cache(maxsize=12)
def sectors(k):
    if k.game!="gp2" or k.grid or 8727 not in k.binding:return ()
    raw=k.get(8727)
    return tuple((u32(raw,8+4*i),) + struct.unpack_from("<4i",raw,u32(raw,8+4*i)+4)
                 for i in range(u32(raw,4)))


@lru_cache(maxsize=12)
def compounds(k):
    result={}
    raw=k.get(8727) if sectors(k) else b""
    for i,(header,*_) in enumerate(sectors(k)):
        for j in range(u32(raw,header+24)):
            base=header+52+236*j
            rid,x,y,z=struct.unpack_from("<I3i",raw,base+4)
            yaw,pitch,roll=struct.unpack_from("<3H",raw,base+38)
            result[f"sector{i+1}_part{j+1}"]=dict(name=f"Sector {i+1} · compound {rid} ({j+1})",
                kind="compound",resource=rid,sector=i,index=j,x=x,y=y,z=z,yaw=yaw,pitch=pitch,roll=roll)
    return result


@lru_cache(maxsize=1)
def sky_kits():
    return {media_key(k): k for r in routes() if r.grid_id is None
            for k in [kit("gp2", r.number, r.category)]}


@lru_cache(maxsize=8)
def sky_scene(k):
    return read_space_scene(pal(), k.group)


def layout(k, p):
    if "sectors" in p:
        return p["sectors"]
    return [dict(source=i, x=x, y=y, z=z, radius=r, background=media_key(k), stars=media_key(k))
            for i, (_, x, y, z, r) in enumerate(sectors(k))]


def sector_at(k, o, p=None):
    if p is not None and "sectors" in p:
        # GP3DSP tests all three signed deltas on a 4096-unit lattice.
        # CollisionData::orbital_region gives the last match precedence.
        for index in reversed(range(len(p["sectors"]))):
            row=p["sectors"][index]
            volume=SpaceRegion(tuple(row[a] for a in "xyz"),row["radius"])
            if volume.contains(tuple(o[a] for a in "xyz")):
                return index
        return None
    choices = []
    for i, row in enumerate(layout(k, p or {})):
        delta = [o[a] - row[a] for a in "xyz"]
        if max(map(abs, delta)) <= row["radius"]:
            choices.append((sum(v*v for v in delta), i))
    return min(choices)[1] if choices else None


def scene(k, p):
    retained = {row["source"] for row in layout(k, p)}
    result = {}
    for key, original in compounds(k).items():
        edit = p.get("orbitals", {}).get(key, {})
        obj = {**original, **edit}
        if original["sector"] in retained or (edit.keys() & set("xyz") and sector_at(k, obj, p) is not None):
            result[key] = obj
    return result


def validate_layout(k, p, integer, player):
    rows = p["sectors"]
    if not sectors(k) or not isinstance(rows, list) or not 1 <= len(rows) <= 128:
        raise ValueError("An orbital kit needs 1 to 128 sectors")
    used = set()
    for row in rows:
        if not isinstance(row, dict) or row.keys() != {"source","x","y","z","radius","background","stars"}:
            raise ValueError("Invalid orbital sector fields")
        if row["source"] is not None:
            src = integer(row["source"], 0, len(sectors(k))-1, "Original sector")
            if src in used:
                raise ValueError("An original sector may appear only once")
            used.add(src)
        for a in "xyz":
            integer(row[a], -8388607, 8388607, "Sector centre")
        integer(row["radius"], 1, 8388607, "Sector radius")
        for field in ("background","stars"):
            if not isinstance(row[field], str) or row[field] not in sky_kits():
                raise ValueError(f"Choose an orbital kit for {field}")
    if sector_at(k, player, p) is None:
        raise ValueError("Player start lies outside the authored sectors")
    for key, obj in scene(k, p).items():
        if sector_at(k, obj, p) is None:
            raise ValueError(f"{key} lies outside the authored sectors")


def link_backgrounds(k, p, bank):
    """Keep the original PAL sky mesh and remap its mission-local TEX bindings."""
    layers = []
    for row in layout(k, p):
        donor = sky_kits()[row["background"]]
        parts = []
        for obj in sky_scene(donor).background:
            rid = obj.model
            if donor != k:
                key = (donor, rid, "sky")
                if key not in bank.serial:
                    data = bytearray(donor.get(rid))
                    offsets = donor.reloc(rid)
                    for off in offsets:
                        material = u32(data, off)
                        if donor.kind(material) != "TEX":
                            raise ValueError(f"Unsupported sky dependency {material} in {media_key(donor)}")
                        struct.pack_into("<I", data, off, bank.texture(donor, material))
                    bank.serial[key] = bank.write(bank.alloc("SHP"), "SHP", data, offsets)
                rid = bank.serial[key]
            parts.append(replace(obj, model=rid))
        layers.append(tuple(parts))
    return layers


def rebuild_space(k, p, bank):
    raw = k.get(8727)
    old = sectors(k)
    rows = layout(k, p)
    groups = [[] for row in rows]
    for key, obj in scene(k, p).items():
        src = old[obj["sector"]][0] + 52 + 236*obj["index"]
        record = bytearray(raw[src:src+236])
        struct.pack_into("<3i", record, 8, *(obj[a] for a in "xyz"))
        struct.pack_into("<3H", record, 38, *(obj[a] for a in ("yaw","pitch","roll")))
        # Old projects retain their original owner, including out-of-sector edits.
        owner = sector_at(k, obj, p) if "sectors" in p else obj["sector"]
        groups[owner].append(record)
    for obj in p["props"].values():
        owner = sector_at(k, obj, p)
        if owner is None:
            raise ValueError(f'{obj["name"]} lies outside the orbital sectors')
        shapes = bank.placed(obj)
        for start in range(0, len(shapes), 16):
            batch = shapes[start:start+16]
            compound = bytearray(struct.pack("<II", 0, len(batch)))
            for shape in batch:
                compound.extend(struct.pack("<II3iI", shape, 0, 0, 0, 0, 0))
            rid = bank.alloc("compound")
            bank.changed[rid] = (bytes(compound), tuple(range(8,len(compound),24)), 4308<<16)
            record = bytearray(236)
            struct.pack_into("<I3i", record, 4, rid, *(obj[a] for a in "xyz"))
            struct.pack_into("<H", record, 38, obj["yaw"])
            groups[owner].append(record)
    result = bytearray(raw[:4] + struct.pack("<I", len(rows)) + bytes(4*len(rows)))
    refs = []
    for i, (row, records) in enumerate(zip(rows, groups)):
        if len(records) > 4096:
            raise ValueError("Native player supports up to 4096 compounds per sector")
        struct.pack_into("<I", result, 8+4*i, len(result))
        if row["source"] is None:
            header = bytearray(52)
        else:
            start = old[row["source"]][0]
            header = bytearray(raw[start:start+52])
        struct.pack_into("<4i", header, 4, *(row[a] for a in "xyz"), row["radius"])
        struct.pack_into("<I", header, 24, len(records))
        result.extend(header)
        for record in records:
            refs.append(len(result)+4)
            result.extend(record)
    return bytes(result), refs
