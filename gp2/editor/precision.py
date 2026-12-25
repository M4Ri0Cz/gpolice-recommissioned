"""Native-unit scene operations. No UI, renderer, project mutations or I/O."""
from dataclasses import dataclass
import math

EDIT = ("Select", "Move", "Rotate", "Resize")
ANGLES = (0, 1, 5, 15, 45, 90)
PIVOTS = ("Bounds centre", "Primary", "Picked", "Individual")
PLANES = {"plan": "xz", "front": "xy", "side": "zy", "3d": "xz"}
TURN = 65536


def eligible(tool, keys, scene, layer, visible, locked, city):
    good, errors, seen = [], [], set()
    for key in keys:
        o = scene.get(key)
        if key in seen:
            why = "duplicate ID"
        elif o is None:
            why = "missing"
        elif locked[layer(o)]:
            why = layer(o) + " locked"
        elif not visible(o):
            why = "hidden or outside this area"
        elif o.get("kind") == "gate":
            why = "use the gate controls"
        elif tool == "Resize" and (o.get("kind") != "lamp" or not city):
            why = "fixed size · Resize requires a City map lamp"
        elif tool == "Rotate" and o.get("kind") == "lamp":
            why = "a lamp has no heading"
        else:
            good.append(key)
            seen.add(key)
            continue
        errors.append(f"{key} · {why}")
        seen.add(key)
    return tuple(good), " / ".join(errors) if keys else "Select an object first."


def rotate(x, z, yaw):
    if yaw % 16384 == 0:
        return ((x, z), (z, -x), (-x, -z), (-z, x))[(yaw // 16384) % 4]
    angle = math.tau * yaw / TURN
    c, s = math.cos(angle), math.sin(angle)
    return c*x + s*z, c*z - s*x


def nearest(value):
    return int(math.copysign(math.floor(abs(value) + .5), value))


def displacement(start, amount, step, grid):
    if not step:
        return nearest(amount)
    steps = nearest(amount / step)
    if not steps or not grid:
        return steps * step
    # First increment reaches the next line in the direction of travel.
    base = math.floor(start / step) if steps > 0 else math.ceil(start / step)
    return (base + steps) * step - start


def degrees(yaw):
    return yaw * 360 / TURN


@dataclass(frozen=True)
class Transform:
    tool: str
    poses: dict
    primary: str
    pivot: tuple
    individual: bool = False
    step: int = 2048
    grid: bool = False
    angle: int = 15
    local: bool = False

    def solve(self, values, *, absolute=False, drag=False, world=False):
        """Absolute fields set only supplied axes. Group position is primary-relative.
        Typed amounts are exact. Drag quantisation happens once in the captured frame.
        """
        pivot_x, _, pivot_z = self.pivot
        base = self.poses[self.primary]
        delta = {}
        result = {}
        if self.tool == "Move":
            for axis, value in values.items():
                amount = value - base[axis] if absolute else value
                delta[axis] = displacement(base[axis], amount, self.step if drag else 0, self.grid)
            if self.local and not absolute and not world:
                dx, dz = rotate(delta.get("x", 0), delta.get("z", 0), base["yaw"])
                delta.update(x=nearest(dx), z=nearest(dz))
        elif self.tool == "Rotate":
            angle = values["yaw"]
            if not math.isfinite(angle) or abs(angle) > 360000:
                raise ValueError("Enter a finite angle within ±360,000°.")
            if drag and self.angle:
                angle = nearest(angle / self.angle) * self.angle
            turn = nearest(angle * TURN / 360)
            if absolute:
                turn = (turn - base["yaw"] + TURN//2) % TURN - TURN//2
            delta["yaw"] = turn
        else:
            delta["radius"] = nearest(values["radius"]) - (base["radius"] if absolute else 0)
        for key, old in self.poses.items():
            if self.tool == "Rotate":
                change = {"yaw": (old["yaw"] + turn) % TURN}
                if not self.individual and len(self.poses) > 1 and turn % TURN:
                    x, z = rotate(old["x"]-pivot_x, old["z"]-pivot_z, turn)
                    change.update(x=nearest(x+pivot_x), z=nearest(z+pivot_z))
            elif self.tool == "Resize" and absolute:
                change = {"radius": values["radius"]}
            else:
                change = {a: old[a] + d for a, d in delta.items()}
            result[key] = {a: v for a, v in change.items() if old[a] != v}
        return result, delta


def check_ranges(changes):
    for key, fields in changes.items():
        for field, value in fields.items():
            low, high = {"yaw": (0, 65535), "radius": (1, 65535)}.get(field, (-8388607, 8388607))
            if type(value) is not int or not low <= value <= high:
                raise ValueError(f"{key} · {field} {value} outside {low}…{high}")


def solve_screen(vectors, dx, dy):
    """Least squares on one projected axis or invert a projected two-axis basis."""
    vectors = list(vectors)
    u, v = vectors[0]
    parallel = "End-on handle · use Front, Side or numeric entry."
    if math.hypot(u, v) < 1e-10:
        raise ValueError(parallel)
    if len(vectors) == 1:
        return ((dx*u + dy*v) / (u*u + v*v),)
    a, b = vectors[1]
    det = u*b - a*v
    if abs(det) <= .12 * math.hypot(u, v) * math.hypot(a, b):
        raise ValueError(parallel)
    return ((dx*b - dy*a)/det, (dy*u - dx*v)/det)
