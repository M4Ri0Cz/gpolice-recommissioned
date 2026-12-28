"""One exact City extension. No widgets, selection or live map in the worker."""
from collections import Counter
from copy import deepcopy
from functools import lru_cache
from queue import SimpleQueue
from threading import Event
import gc
import time

from block_checks import native_probes, probe_requests
from block_library import SIDES, STEP, edges, normalise, opposite
from city_workshop import frame
from construction import expand, fresh, neighbour, occupied, recipe, roads, snapshot, write
from project import validate

VERSION = 1
PAGE = 6
LIMIT = 24


def touching(p, target):
    """World sides point from the existing neighbour into the target."""
    if occupied(p, target):
        raise ValueError("Occupied · use Library and Replace…")
    result = []
    for side in range(4):
        try:
            key = neighbour(p, target, (side + 2) % 4)
        except ValueError:
            continue
        if not occupied(p, key):
            continue
        design = recipe(p, key)
        _, turn, level = p["cells"].get(key, (0, 0, 0))
        patches = design["patches"]
        if any(v.get("locked") or v.get("hidden") for v in patches.values()):
            raise ValueError(key + " has locked or hidden parts · inspect Contents")
        if "closure/" + SIDES[(side-turn) % 4] in patches:
            raise ValueError(key + " has a closed edge")
        result.append((design["source"], side, turn, level, edges(roads(expand(design)))))
    if not result:
        raise ValueError("Choose an occupied starting block")
    return result


def match(anchors):
    def absolute(edge, level):
        floor, lanes = edge
        return (tuple((a,r,h+level,b,t,y+level if b else 0) for a,r,h,b,t,y in floor),
                tuple((x,d,h+level) for x,d,h in lanes))
    tests = [(side+2, absolute(opposite(sides[(side-turn)%4]),base))
             for _,side,turn,base,sides in anchors]
    return lambda sides,t,h: all(absolute(sides[(side-t)%4],h)==wanted for side,wanted in tests)


def inventory(index, anchors):
    """Intersect oriented, absolute profiles, keeping each donor separate."""
    common = None
    counts = {}
    for anchor in anchors:
        ref, side, turn, level, sides = anchor
        edge = sides[(side-turn) % 4]
        pattern, h = normalise(opposite(edge), 1)
        fits = match([anchor])
        valid = set()
        for dest, local, y in index.by_profile.get((1, pattern), ()):
            base = level + h - y
            angle = (side+2-local) % 4
            if (base == int(base) and -32 <= base <= 31 and
                    fits(index.rows[dest][-1], angle, base)):
                valid.add((dest, angle, int(base)))
        counts[SIDES[(side+2) % 4] + " · " + ref] = len(valid)
        common = valid if common is None else common & valid
    return common or set(), counts


def rank(index, pose):
    ref, turn, level = pose
    tags = index.rows[ref][4].split()
    name, n = ref.split("/")
    return ("straight" not in tags, "unused" in tags, "ramp" in tags,
            abs(level), name[2] != "M", len(name), name, int(n), turn)


def varied(index, poses):
    # Do not spend the entire first page driving several visually identical
    # library occurrences. Every original pose is still reachable by paging.
    primary, others, seen = [], [], set()
    for pose in sorted(poses,key=lambda p:rank(index,p)):
        ref,t,h = pose
        tags = index.rows[ref][4].split()
        group = (tags[0], "two-level" in tags, "lights" in tags, "bridge" in tags)
        (others if group in seen else primary).append(pose)
        seen.add(group)
    return primary + others


@lru_cache(12)
def candidates(index, anchors):
    # Only the immutable stock catalogue and world-facing profiles enter
    # this shortlist. Every new draft still runs the complete native proof.
    common, counts = inventory(index, anchors)
    return varied(index, common), counts


def coverage(p, target, anchors):
    expected = {}
    for ref, side, r, base, sides in anchors:
        floor, lanes = sides[(side-r) % 4]
        if not lanes or any(a in (33,34) or b in (33,34) for a,_,_,b,_,_ in floor):
            raise ValueError("Gate or non-road side · no straight proof")
        # The library normalises lower pavement codes for discovery. Never
        # rely on that normalisation to prove travel over a ramp or gate.
        for cell, facing in ((target,(side+2)%4),(neighbour(p,target,(side+2)%4),side)):
            local = (facing-p["cells"].get(cell,(0,0,0))[1])%4
            grid = roads(expand(recipe(p,cell)))
            for i in range(8):
                a,_,_,b,_,_ = grid[((i,7),(7,7-i),(7-i,0),(0,i))[local]]
                if a in (33,34,56,57,58) or b in (33,34,56,57,58):
                    raise ValueError("Gate or grade on seam · needs its own proof")
        for height in {h for x, d, h in lanes}:
            if {d for x, d, h in lanes if h == height} != {0, 2}:
                raise ValueError("Both directions are required on each deck")
        key = neighbour(p, target, (side+2) % 4)
        rows = probe_requests(p, [key], side)
        back = probe_requests(p, [target], (side+2) % 4)
        if len(rows) != len(lanes) or rows.keys() != back.keys() or rows.keys() & expected.keys():
            raise ValueError("Incomplete or ambiguous lane coverage")
        expected.update(rows)
    return expected


@lru_cache(24)
def bounds(token, turn):
    """Triangle bounds in oriented block space, including overhanging parts."""
    import numpy as np
    from block_link import preview
    from perspective import UNIT, block_contents, placed_part
    from world_assets import rotate
    k = preview(token)
    parts = []
    for rid, pose in block_contents(k, 0, ())[0]:
        for data in placed_part(k, rid, pose, ()).values():
            if len(data):
                parts.append(data[:, :3])
    if not parts:
        raise ValueError("No pavement geometry")
    points = np.concatenate(parts).astype(float) * UNIT
    x, z = rotate(points[:, 0], points[:, 2], turn*16384)
    points[:, 0], points[:, 2] = x.copy(), z.copy()
    if not np.isfinite(points).all():
        raise ValueError("Invalid geometry")
    points = points.reshape(-1, 3, 3)
    return points.min(1), points.max(1)


def clearance(p, target, anchors, rows):
    """Check the straight travel envelope against both sides and lateral neighbours.

    Native collision separately tests support and sweeps the car at each step.
    A conservative box overlap can withhold a sloping or angled surface.
    """
    import numpy as np
    ceiling = p["districts"][int(target.split("/")[0])]["ceiling"]
    keys = [target] + [neighbour(p, target, (side+2) % 4) for _,side,*_ in anchors]
    for key in keys:
        x, y, z, yaw = frame(p, key)
        low, high = bounds(snapshot(recipe(p, key)), yaw//16384)
        if high[:, 1].max()+y > ceiling:
            raise ValueError(key + " exceeds the dome ceiling")
        for _, sx, sy, sz, heading, steps in rows:
            dx, dz = STEP[heading]
            ex, ez = sx + 4096*steps*dx, sz - 4096*steps*dz
            left, right = sorted((sx-x, ex-x))
            near, far = sorted((sz-z, ez-z))
            if sy + 3072 > ceiling or np.any(
                    (high[:,0] >= left-900) & (low[:,0] <= right+900) &
                    (high[:,2] >= near-900) & (low[:,2] <= far+900) &
                    (high[:,1] > sy-y+512) & (low[:,1] < sy-y+3072)):
                raise ValueError(key + " · wall, support or overhang in the travel envelope")


def prove(p, index, target, anchors, pose, stop):
    ref, turn, level = pose
    design = fresh(ref)
    sides = edges(roads(expand(design)))
    if sides != index.rows[ref][-1] or not match(anchors)(sides,turn,level):
        raise ValueError("Pavement, lane or deck mismatch")
    draft = deepcopy(p)
    write(draft, target, design, turn, level)
    validate(draft)
    rows = coverage(draft, target, anchors)
    if not rows or stop.is_set():
        raise ValueError("No current samples")
    # Use a single export of this exact draft. Generate from the target only,
    # restricting a second time to the requests proved on both seam faces.
    generated = probe_requests(draft, [target])
    if generated.keys() != rows.keys():
        raise ValueError("Unexpected draft requests")
    replies = native_probes(draft, [target], selected=rows, cancel=stop)
    if not replies or [name for name, _ in replies] != list(generated.values()):
        raise RuntimeError("Incomplete native response")
    failed = Counter(reason for _, reason in replies if reason != "clear")
    if failed:
        raise ValueError(" · ".join(f"{n} × {why}" for why,n in failed.items()))
    clearance(draft, target, anchors, rows)
    from block_link import preview
    from perspective import block_mesh
    for key in [target] + [neighbour(p,target,(a[1]+2)%4) for a in anchors]:
        kit = preview(snapshot(recipe(draft,key)))
        if not block_mesh(kit,(0,(),draft["cells"].get(key,(0,0,0))[1],())):
            raise ValueError("Geometry missing")
    return tuple(generated)


class Search:
    """Cooperative, bounded job. Retiring a job also retires its mailbox."""
    def __init__(self, p, index, target, offset=0, exact=None):
        self.map = deepcopy(p)
        self.index = index
        self.target = target
        self.offset = offset
        self.exact = exact
        self.stop = Event()
        self.mail = SimpleQueue()

    def run(self):
        # The catalogue executor is serial. As in CatalogueScan, allow only
        # the GUI to collect PySide cycles during the worker's allocations.
        enabled = gc.isenabled()
        gc.disable()
        try:
            self.search()
        except Exception as exc:
            self.mail.put(("error", str(exc) or type(exc).__name__))
        finally:
            if enabled:
                gc.enable()

    def search(self):
        if self.map["version"] == 2:
            for name, lamp in self.map.get("lamps", {}).items():
                if any(lamp[axis]%128 for axis in "xyz"):
                    raise RuntimeError(f"{name} is off the 128-unit grid · align lamps on a copy before v3 construction")
        anchors = touching(self.map, self.target)
        if self.exact:
            poses = [self.exact]
        else:
            poses, counts = candidates(self.index, tuple(anchors))
            self.mail.put(("counts", (counts, len(poses))))
        cursor = self.offset
        found = 0
        while cursor < len(poses) and cursor-self.offset < LIMIT and found < PAGE:
            if self.stop.is_set():
                return
            pose = poses[cursor]
            cursor += 1
            start = time.perf_counter()
            try:
                rows = prove(self.map, self.index, self.target, anchors, pose, self.stop)
            except ValueError as exc:
                if str(exc).startswith("Block lights require"):
                    raise RuntimeError(str(exc)) from exc
                self.mail.put(("refused", (pose, str(exc))))
            else:
                self.mail.put(("checked", (pose, rows, round(1000*(time.perf_counter()-start), 2))))
                found += 1
        self.mail.put(("done", cursor if cursor < len(poses) else None))
