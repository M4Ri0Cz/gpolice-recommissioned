"""Map camera in preview units. No widget, renderer or document dependencies."""

from dataclasses import dataclass
import math

import numpy as np

UNIT = 16384.
PROFILES = ("Balanced", "GPed Legacy", "Classic", "Modern")
SPEEDS = (.125, .25, .5, 1, 2, 4, 8, 16)
NEAR = .025
DEFAULT_RANGE = 8.
UP = np.array((0., 1., 0.))


@dataclass
class Controls:
    sensitivity: int = 100
    invert: bool = False
    reduced: bool = False
    no_chord: bool = False

    @property
    def gain(self):
        return .5 if self.reduced else 1.


def direction(yaw, pitch=0.):
    c = math.cos(pitch)
    return np.array([math.sin(yaw)*c, math.sin(pitch), math.cos(yaw)*c])


def frame_distance(radius, cot, width, height):
    tangent = min(1., width / height) / cot
    return max(radius + NEAR, 1.15 * radius / math.sin(math.atan(tangent)))


def clamp_pitch(angle):
    return max(-1.45, min(1.45, angle))


class Navigation:
    """pose exposes eye, yaw and pitch, shared with the existing GL projection."""

    def __init__(self, pose, profile="Balanced", controls=None):
        self.pose = pose
        self.profile = profile
        self.controls = controls or Controls()
        self.mode = "Fly"
        self.speed = 3
        self.fine = self.latch = self.look = False
        self.scroll = 0.
        self.pivot = pose.eye + DEFAULT_RANGE * self.forward()
        self.source = "Ahead"

    def snapshot(self):
        v = self.pose
        return (tuple(v.eye), v.yaw, v.pitch, tuple(self.pivot), self.source,
                self.speed, self.fine, self.mode, self.latch)

    def restore(self, value):
        v = self.pose
        (eye, v.yaw, v.pitch, pivot, self.source, self.speed,
         self.fine, self.mode, self.latch) = value
        v.eye, self.pivot = np.array(eye), np.array(pivot)
        self.scroll = 0.
        self.look = False

    @property
    def distance(self):
        return float(np.linalg.norm(self.pivot - self.pose.eye))

    @property
    def rate(self):
        return 4 * SPEEDS[self.speed] * (.125 if self.fine else 1) * self.controls.gain

    def change_speed(self, ticks):
        self.scroll += ticks
        steps = math.trunc(self.scroll + math.copysign(1e-9, self.scroll))
        self.scroll -= steps
        self.speed = max(0, min(len(SPEEDS)-1, self.speed + steps))

    def forward(self):
        return direction(self.pose.yaw, self.pose.pitch)

    def right(self):
        return direction(self.pose.yaw + math.pi/2)

    def fly(self, keys, elapsed):
        f = bool(keys & {"w", "up"}) - bool(keys & {"s", "down"})
        r = bool(keys & {"d", "right"}) - bool(keys & {"a", "left"})
        y = ("e" in keys) - ("q" in keys)
        delta = self.forward()*f + self.right()*r + UP*y
        length = np.linalg.norm(delta)
        if length <= 1e-12:
            return False
        boost = 3.25 if keys & {"shift_l", "shift_r"} else 1.
        self.pose.eye += delta * (self.rate*boost*min(.08, max(0., elapsed))/length)
        return True

    def aim(self, point, source):
        if np.linalg.norm(point - self.pose.eye) < NEAR:
            return False
        self.pivot = np.array(point, dtype=float)
        self.source = source
        return True

    def frame(self, centre, distance, source):
        self.source = source
        self.pivot = np.array(centre, dtype=float)
        self.pose.eye = self.pivot - distance*self.forward()

    def drag(self, action, dx, dy):
        v = self.pose
        gain = self.controls.gain * self.controls.sensitivity * .00006
        if action == "orbit":
            diff = self.pivot - v.eye
            radius = self.distance
            if radius < NEAR:
                self.aim(v.eye + DEFAULT_RANGE*self.forward(), "Ahead")
                radius = DEFAULT_RANGE
            else:
                v.yaw = math.atan2(diff[0], diff[2])
                v.pitch = math.asin(np.clip(diff[1]/radius, -1., 1.))
        if action in ("drive", "look", "orbit"):
            v.yaw += dx*gain
            if action == "drive":
                v.eye -= direction(v.yaw)*dy*self.rate/400
            else:
                v.pitch = clamp_pitch(v.pitch + dy*gain*(1 if self.controls.invert else -1))
                if action == "orbit":
                    v.eye = self.pivot - radius*self.forward()
            return
        right = self.right()
        vertical = np.cross(self.forward(), right) if action == "pan" else UP
        delta = (dx*right - dy*vertical)*self.rate/400
        v.eye += delta
        if action == "pan":
            self.pivot += delta

    def dolly(self, ticks, far):
        if not ticks:
            return
        v = self.pose
        ticks *= self.controls.gain * (.125 if self.fine else 1.)
        if self.profile == "GPed Legacy":
            v.eye += ticks*self.forward()
            return
        d = self.distance
        if d < NEAR:
            self.aim(v.eye + DEFAULT_RANGE*self.forward(), "Ahead")
            d = self.distance
        # A world pivot can already be beyond the draw limit after free flight.
        # Do not teleport to the limit when scrolling away from it.
        target = max(NEAR*2, d * 1.2**(-max(-100, min(100, ticks))))
        if target > d:
            target = min(target, max(d, far-NEAR))
        axis = (self.pivot-v.eye)/d if self.mode == "Orbit" else self.forward()
        v.eye += axis * (d-target)


def drag_action(profile, mode, button, shift, alt, background, selecting, chord=False):
    """Resolve an unclaimed 3D press. Existing transforms are claimed first."""
    if shift and button == 2 and not chord:
        return "orbit"
    if chord or button == 2:
        if profile == "GPed Legacy":
            return "look" if not chord else "consume"
        return "pan" if profile == "Modern" else "strafe"
    if button == 3:
        return "look"
    if profile == "Modern" and alt:
        return "orbit"
    if mode != "Fly" and (background or not selecting):
        return mode.lower()
    if profile == "GPed Legacy":
        return "look"
    if profile == "Modern":
        return "marquee" if selecting and background else "consume"
    if background or not selecting or profile == "Classic":
        return "drive"
    return "consume"
