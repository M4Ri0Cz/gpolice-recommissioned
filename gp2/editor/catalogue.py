"""Source-qualified resource references across both local libraries."""
from functools import lru_cache
from media import asset_ref, kit, media_key, routes, u32


def libraries():
    for i in range(1,36):
        yield kit("gp1", i)
    for route in routes():
        if route.category in ("story","bonus"):
            yield kit("gp2", route.number, route.category)


@lru_cache(maxsize=8)
def entries(kind, target):
    # Use the backing archive entry as well as the visible ID. Two games
    # can reuse an ID and two missions can bind it to different data.
    rows = []
    seen = set()
    for k in (target, *libraries()):
        prefix = media_key(k)
        if kind == "actor":
            for key, obj in k.entities.items():
                if obj["kind"] != "actor":
                    continue
                i = obj["template"]
                off = k.records[i]
                role = k.script[off+9]
                local = k.game == target.game and k.group == target.group
                if role in (0,14) or (not local and role != 1):
                    continue
                rid = u32(k.script, off+12)
                binding = k.binding.get(rid)
                signature = (k.game, role, rid, binding, k.script[off+8:off+28],
                             k.binding.get(u32(k.script,off+16)), k.binding.get(u32(k.script,off+20)))
                if signature in seen:
                    continue
                seen.add(signature)
                ref = str(i) if local else prefix+"/"+key
                rows.append((ref, f"{obj['name']}  ·  {prefix}  ·  {key}", k, rid))
        else:
            for rid, location in k.binding.items():
                signature = (k.game,rid,location)
                if signature in seen or k.kind(rid) != kind:
                    continue
                seen.add(signature)
                ref = asset_ref(k,rid)
                rows.append((ref,f"{k.label(rid)}  ·  {ref}",k,rid))
    return rows
