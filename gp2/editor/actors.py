"""Bind a donor aircraft's pose and surfaces to a compatible target controller."""
from functools import lru_cache
import struct

from media import asset_ref, kit, u32
from hierarchy_assets import hierarchy_nodes


def donor_actor(ref):
    try:
        game, category, number, actor_id = ref.split("/")
        donor = kit(game, int(number), category)
        actor = donor.entities[actor_id]
    except (AttributeError, ValueError, KeyError):
        raise ValueError(f"Invalid donor actor {ref!r}") from None
    if actor["kind"] != "actor":
        raise ValueError("Choose a deployed actor template")
    return donor, actor["template"]


@lru_cache(maxsize=256)
def rig(k, index):
    offset = k.records[index]
    category = k.script[offset+9]
    if category != 1:
        raise ValueError(f"Class {category} has no qualified cross-game controller")
    root, skeleton, skin = struct.unpack_from("<3I", k.script, offset+12)
    expected = ("SHP","SKL","SKN") if k.game=="gp1" else ("SHP","HRC","SRT")
    if any(r not in k.binding or k.kind(r)!=kind for r,kind in zip((root,skeleton,skin),expected)):
        raise ValueError("Aircraft lacks a bound body, skeleton or skin")
    nodes = hierarchy_nodes(k.get(skeleton))
    names = [n[0] for n in nodes]
    rows = tuple(struct.iter_unpack("<5I",k.get(skin)))
    if not rows or rows[0][3]!=root or any(r[2] not in names for r in rows):
        raise ValueError("Skin contains a missing joint or body")
    # A skin controller is selected by its role in the recipient engine. Keep
    # its local name and selector, and carry across the matching donor pose.
    signature = (tuple(n[1] for n in nodes),
                 tuple((r[1], names.index(r[2]), bool(r[4])) for r in rows))
    return skeleton, rows, signature


@lru_cache(maxsize=512)
def mapping(target, ref):
    donor, index = donor_actor(ref)
    if donor.game == target.game and donor.group == target.group:
        raise ValueError("Choose the local actor directly")
    signature = rig(donor,index)[2]
    for actor in target.entities.values():
        if actor["kind"] != "actor":
            continue
        idx = actor["template"]
        try:
            other = rig(target,idx)[2]
        except ValueError:
            continue
        if signature == other:
            return idx
    raise ValueError("No target aircraft has the donor's joint tree and skin controller slots")


def link_actor(bank, ref, template):
    key = ("actor",ref,template)
    if key in bank.serial:
        return bank.serial[key]
    target = bank.target
    if mapping(target,ref) != template:
        raise ValueError("Actor template does not match the donor's target controller")
    donor, index = donor_actor(ref)
    skeleton, rows, _ = rig(donor,index)
    local_skeleton, local_rows, _ = rig(target,template)
    tree = bytearray(donor.get(skeleton))
    local_tree = target.get(local_skeleton)
    for off in range(0,len(tree),40):
        tree[off:off+4] = local_tree[off:off+4]
    skin = bytearray()
    for (_,_,_,shape,_), (name,children,node,local_shape,controller) in zip(rows,local_rows):
        if not shape:
            linked = 0
        elif controller:
            # The destination controller resolves its own effect/skin binding.
            linked = local_shape
        else:
            shapes = bank.shapes(asset_ref(donor,shape))
            if len(shapes)!=1:
                raise ValueError("This joint needs multiple meshes in one native skin slot")
            linked = shapes[0]
        skin.extend(struct.pack("<5I",name,children,node,linked,controller))
    skl, skn = ("SKL","SKN") if target.game=="gp1" else ("HRC","SRT")
    result = (u32(skin,12),bank.write(bank.alloc(skl),skl,tree),
              bank.write(bank.alloc(skn),skn,skin,[i for i in range(12,len(skin),20) if u32(skin,i)]))
    bank.serial[key] = result
    return result
