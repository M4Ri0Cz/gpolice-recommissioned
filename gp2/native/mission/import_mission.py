#!/usr/bin/env python3
"""Build the private native Mission 1 asset directory from the owner's PAL disc."""
import argparse
import hashlib
import os
from pathlib import Path
import tempfile

from import_lock import lock_exclusive
from disc_assets import MissionDisc, ROOT, form1_data
from collision_assets import authored_substitutions, export_collision
from steering_assets import export_steering
from ambient_traffic_assets import export_ambient
from catalog import catalog, movie_catalog
from pal_disc import DEFAULT_CUE, data_track
from presentation_assets import export_presentation
from remaster_assets import INDEX as AUDIO_INDEX
from frontend_assets import export_frontend
from attract_assets import attract_catalog, export_attract_marker
from map_light_assets import export_world
from gamma_assets import export_gamma
from hierarchy_assets import export_hierarchies
from cockpit_assets import BUNDLE as COCKPIT_BUNDLE, CORSAIR as CORSAIR_COCKPIT, RAPTOR as RAPTOR_COCKPIT, RHINO as RHINO_COCKPIT, export_cockpit_completion

def export_program(disc,mission,stage):
    profiles = [rid for rid in disc.group(mission.group) if disc.resource_type(mission.group,rid)==1733]
    shapes={old for old,_,_,_,_ in authored_substitutions(disc,mission.group)}
    for rid in (mission.script_id,mission.objective_id,*profiles,*sorted(shapes)):
        (stage/f"{rid}.bin").write_bytes(disc.resource(mission.group,rid))
    title = mission.title if mission.title==mission.database_name else f"{mission.title} — {mission.database_name}"
    (stage/"mission.txt").write_text(f"{title}\n{mission.script_id} {mission.objective_id}\n")
    if mission.category == "movie":
        (stage/"cinematic").write_text(f"{18+mission.number}\n")
    if mission.grid_id is None:
        # Private source bytes for the PAL loader/allocator's untouched orbital
        # drawable depth. No RAM capture or actor-specific values enter assets.
        with disc.track.open('rb') as image:
            (stage/'orbital-residue.bin').write_bytes(form1_data(image,*disc.files['MAING.BIN']))


def prepare(cue, cache, category="story", number=1, progress=None):
    track = data_track(cue).resolve()
    stat = track.stat()
    signature = hashlib.sha256(f"{track}:{stat.st_size}:{stat.st_mtime_ns}:{category}:{number}".encode())
    modules = ("import_mission.py", "attract_assets.py", "frontend_assets.py", "gamma_assets.py", "disc_assets.py", "world_assets.py", "presentation_assets.py", "music_assets.py",
               "catalog.py", "debrief_assets.py", "urban_regions.py", "space_assets.py", "collision_assets.py", "steering_assets.py", "vehicle_assets.py", "ambient_traffic_assets.py", "hierarchy_assets.py", "fragment_assets.py", "cockpit_assets.py",
               "map_light_assets.py")
    sources = [Path(__file__).resolve().with_name(name) for name in (*modules, "remaster_assets.py")]
    sources.append(AUDIO_INDEX)
    for source in [*sources, ROOT / "pal_disc.py", COCKPIT_BUNDLE, CORSAIR_COCKPIT, RAPTOR_COCKPIT, RHINO_COCKPIT]:
        signature.update(source.read_bytes())
    out = cache / signature.hexdigest()[:20]
    # Complete directories are published by a single rename. A warm F5 can
    # therefore use this exact revision while a different kit is importing.
    # A miss still waits for the writer and checks again under its lock.
    if out.is_dir():
        if progress: progress(8)
        return out
    cache.mkdir(parents=True, exist_ok=True)
    with (cache / "import.lock").open("a") as lock:
        lock_exclusive(lock)
        if out.is_dir():
            if progress: progress(8)
            return out
        disc = MissionDisc(cue)
        choices = attract_catalog(disc) if category == "attract" else movie_catalog(disc) if category == "movie" else catalog(disc)
        mission = next((m for m in choices if m.category==category and m.number==number),None)
        if mission is None:
            raise ValueError("Unknown PAL mission selection")
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            stage = Path(tmp) / "mission"
            stage.mkdir()
            export_program(disc,mission,stage)
            if progress: progress(1)
            if category=="attract":export_attract_marker(disc,mission,stage)
            export_presentation(disc, stage, mission)
            if progress: progress(2)
            export_frontend(disc, stage)
            if progress: progress(3)
            export_world(disc, stage / "world.bin", mission)
            if progress: progress(4)
            export_hierarchies(disc, mission.group, stage / "hierarchy.bin")
            if progress: progress(5)
            export_collision(disc, mission.group, mission.grid_id, stage / "collision.bin")
            if progress: progress(6)
            export_steering(disc, stage, mission)
            export_ambient(disc, stage, mission)
            if progress: progress(7)
            # The first game's completed Havoc cockpit, bundled in the repository, and
            # the authored Corsair completion with its hull from this mission's SHP 953,
            # and the authored Raptor and Rhino completions.
            export_cockpit_completion(stage / "cockpit-completion.bin", disc=disc, group=mission.group)
            export_gamma(disc, mission.group, stage / "gamma.bin")
            stage.rename(out)
            if progress: progress(8)
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cue", type=Path, default=Path(os.environ.get("WOJ_CUE", DEFAULT_CUE)))
    parser.add_argument("--cache", type=Path, default=ROOT / ".local/native-mission")
    route=parser.add_mutually_exclusive_group()
    route.add_argument("--mission", type=int, choices=range(1,31), metavar="1..30")
    route.add_argument("--bonus", type=int, choices=range(1,16), metavar="1..15")
    route.add_argument("--movie", type=int, choices=range(1,9), metavar="1..8")
    route.add_argument("--attract", type=int, choices=range(1,5), metavar="1..4")
    args = parser.parse_args()
    print(prepare(args.cue, args.cache, "attract" if args.attract else "movie" if args.movie else "bonus" if args.bonus else "story", args.attract or args.movie or args.bonus or args.mission or 1))
