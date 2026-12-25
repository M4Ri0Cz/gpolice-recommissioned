"""Immutable drawing inks for the shared Cairo views. No Qt dependency."""

from dataclasses import dataclass


@dataclass(frozen=True)
class PlanColours:
    background: str
    grid: str
    bounds: str
    legend: str
    lettering: str
    link: str
    ground: str
    road: str
    lane: str
    bridge: str
    building: str
    outline: str
    # A light drawing needs a dark selection ring and dark guide text.
    ink: str = "#10191c"
    light: bool = False
    selection: str | None = None


@dataclass(frozen=True)
class ElevationColours:
    background: str
    minor: str
    major: str
    bounds: str
    terrain: str
    mesh: str
    selected: str
    link: str
    legend: str
    lettering: str
    axis: str | None = None


# Preserve the unthemed GTK view and the asset catalogue thumbnails.
ORIGINAL_PLAN = PlanColours(
    "#101b21", "#74929e", "#689395", "#122027", "#a3b6b8", "#91c6c1",
    "#19272c", "#101e24", "#576568", "#38b1d6", "#304042", "#526361",
)
ORIGINAL_ELEVATION = ElevationColours(
    "#a3a3a3", "#919191", "#808080", "#536966", "#405362",
    "#455f6c", "#233c40", "#416668", "#172631", "#14252d",
)
