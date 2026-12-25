"""Publish an editor project and its native campaign data in one change."""
from desktop_io import campaign_writer as write_lock, lock_file
import json
import os
from pathlib import Path
import shutil
import struct
import tempfile
import uuid

from media import ROOT, PC_ROOT, PcArchive, routes
from project import create, load, save, source


def library_root():
    install = ROOT.parent
    base = install.parent if (install / "installed.json").is_file() else install
    return Path(os.environ.get("GPED_MAP_LIBRARY", base / "Campaign Maps"))


def maps_path(game):
    return Path(os.environ.get(game.upper() + "_CAMPAIGN_MAPS", (PC_ROOT if game == "gp1" else ROOT) / "maps"))


def stock_entries(game):
    if game == "gp1":
        for number in range(1, 36):
            name = f"Mission {number}"
            yield "story", number, name, name
    else:
        for route in routes():
            title = route.database_name if route.category == "bonus" else route.title
            name = f"{route.category.title()} {route.number:02d} - {title.replace('/', '-')}"
            yield route.category, route.number, name, title


def retail_project(game, entry):
    category, number, _, title = entry
    p = create(game, number, category, original=True)
    p.update(title=title, briefing="", script="")
    return p


def slot(path):
    if path is None:
        return None
    path = Path(path)
    if path.is_symlink() and path.parent.resolve() not in (maps_path("gp1").resolve(), maps_path("gp2").resolve()):
        path = path.resolve()
    for game in ("gp1", "gp2"):
        maps = maps_path(game).resolve()
        parent = path.parent.resolve()
        if parent == maps or parent.parent == maps / ".versions":
            for entry in stock_entries(game):
                if path.name == entry[2] + ".gped":
                    return game, entry, maps_path(game) / path.name
            raise ValueError("This campaign folder accepts its named retail missions only.")
        if parent.is_relative_to(maps):
            raise ValueError("Choose a retail mission from the top of its maps folder.")
    return None


def point(link, target):
    try:
        link.symlink_to(target)
    except FileExistsError:
        if not link.is_symlink() or link.resolve() != (link.parent / target).resolve():
            raise ValueError(f"An existing file occupies {link}")


def activate(folder, version):
    link = folder / (".publish-" + uuid.uuid4().hex)
    try:
        link.symlink_to(version.relative_to(folder))
        link.replace(folder / ".current")
    finally:
        link.unlink(missing_ok=True)


def prepare_game(game):
    folder = maps_path(game)
    hub = library_root()
    hub.mkdir(parents=True, exist_ok=True)
    installed = (ROOT.parent / "installed.json").is_file()
    if installed and game.upper() + "_CAMPAIGN_MAPS" not in os.environ and not folder.exists():
        shared = hub / game
        shared.mkdir(exist_ok=True, parents=True)
        point(folder, shared)
    folder.mkdir(parents=True, exist_ok=True)
    if (hub / game).resolve() != folder.resolve():
        point(hub / game, folder.absolute())
    versions = folder / ".versions"
    with write_lock(folder):
        versions.mkdir(exist_ok=True)
        (folder / ".readers").touch(exist_ok=True)
        current = folder / ".current"
        entries = list(stock_entries(game))
        if not current.exists():
            with tempfile.TemporaryDirectory(dir=versions) as tmp:
                stage = Path(tmp) / "stage"
                stage.mkdir()
                for entry in entries:
                    save(stage / (entry[2] + ".gped"), retail_project(game, entry))
                (stage / ".edited").write_text("[]")
                (stage / ".native").mkdir()
                if game == "gp1":
                    link_stock_pc(stage)
                version = versions / ("rev-" + uuid.uuid4().hex)
                stage.rename(version)
                activate(folder, version)
        for entry in entries:
            name = entry[2] + ".gped"
            point(folder / name, Path(".current") / name)


def prepare():
    hub = library_root()
    (hub / "Custom").mkdir(parents=True, exist_ok=True)
    issues = []
    for game in ("gp1", "gp2"):
        try:
            prepare_game(game)
        except (OSError, ValueError, KeyError, struct.error) as exc:
            issues.append(f"{game.upper()}: {exc}")
    return issues


def link_stock_pc(stage):
    from media import PC_DATA
    data = PC_ROOT / "local/data-view-v2"
    target = data if data.is_dir() else PC_DATA
    (stage / ".native/data").symlink_to(stable_media(target))


def stable_media(target):
    install = PC_ROOT.parent
    current = install.parent / "current"
    if (install / "installed.json").is_file() and target.is_relative_to(install):
        return current / target.relative_to(install)
    return target


def build_pc(stage, edited):
    from build import prepare_gp1_data, patch_gp1_mission, linked_assets
    if not edited:
        link_stock_pc(stage)
        return
    data = prepare_gp1_data(stage / ".native")
    for file in data.iterdir():
        if file.is_symlink():
            original = file.resolve()
            stable = stable_media(original)
            if stable != original:
                file.unlink()
                file.symlink_to(stable)
    for filename in sorted(edited):
        project = load(stage / filename)
        kit = source(project)
        changes = linked_assets(project).changed
        patch_gp1_mission(kit, project, changes, data, campaign=True)
        archive = PcArchive(data)
        try:
            binding = archive.table(archive.record(archive.root[kit.group])[0])
            for rid, (expected, refs, flags) in changes.items():
                actual, reloc, meta = archive.record(binding[rid])
                if (actual, reloc, meta[1]) != (expected, tuple(refs), flags):
                    raise ValueError(f"Mission {kit.number}: native resource {rid} failed read-back")
        finally:
            for mapping in archive.files:
                mapping.close()


def build_pal(stage, previous, project, edited):
    from build import compile_gp2, linked_assets
    kit = source(project)
    name = f"{kit.category}-{kit.number}"
    for item in (previous / ".native").iterdir():
        if item.name != name:
            shutil.copytree(item, stage / ".native" / item.name, symlinks=True, copy_function=os.link)
    if not edited:
        return
    bank = linked_assets(project)
    out = compile_gp2(kit, project, bank.changed, stage, getattr(bank, "sector_skies", None))
    if (out / "mission.txt").read_text().splitlines()[-1] != f"{kit.script_id} {kit.objective_id}":
        raise ValueError("Published mission program has the wrong native IDs")
    for rid in (kit.script_id, kit.objective_id):
        expected = bank.changed[rid][0] if rid in bank.changed else kit.get(rid)
        if (out / f"{rid}.bin").read_bytes() != expected:
            raise ValueError(f"Native mission resource {rid} failed read-back")
    for filename in ("world.bin", "collision.bin"):
        if (out / filename).stat().st_size < 8:
            raise ValueError(f"Incomplete native asset {filename}")
    if project["logic"] == "custom" or project["briefing"]:
        try:
            text = project["briefing"].encode("latin1")
        except UnicodeEncodeError:
            raise ValueError("The native PAL briefing uses Latin-1 characters.") from None
        (out / ".campaign-briefing").write_bytes(text)
        (out / "briefing.txt").write_text(project["briefing"], encoding="utf-8")
    out.rename(stage / ".native" / name)


def collect(folder, current):
    # A running player may still stream assets from its original generation.
    with (folder / ".readers").open("rb") as readers:
        try:
            lock_file(readers,blocking=False)
        except BlockingIOError:
            return
        for old in (folder / ".versions").glob("rev-*"):
            if old != current and not old.is_symlink() and (old / ".edited").is_file():
                shutil.rmtree(old, ignore_errors=True)


def publish(path, project, expected, restore=False):
    game, entry, path = slot(path)
    folder = path.parent
    stock = retail_project(game, entry)
    if restore:
        project = stock
    if (project["game"], project["category"], project["mission"]) != (game, entry[0], entry[1]):
        raise ValueError("The project belongs to a different campaign mission")
    with write_lock(folder):
        previous = (folder / ".current").resolve(strict=True)
        stored = load(previous / path.name)
        if stored != expected:
            raise ValueError("This mission changed on disk. Reopen it or save your edits with Save As.")
        if project == stored:
            return project
        edited = set(json.loads((previous / ".edited").read_text()))
        if project == stock:
            edited.discard(path.name)
        else:
            edited.add(path.name)
        versions = folder / ".versions"
        with tempfile.TemporaryDirectory(dir=versions) as tmp:
            stage = Path(tmp) / "stage"
            stage.mkdir()
            (stage / ".native").mkdir()
            for document in previous.glob("*.gped"):
                if document.name != path.name:
                    os.link(document, stage / document.name)
            save(stage / path.name, project)
            (stage / ".edited").write_text(json.dumps(sorted(edited)))
            if game == "gp1":
                build_pc(stage, edited)
            else:
                build_pal(stage, previous, project, path.name in edited)
            version = versions / ("rev-" + uuid.uuid4().hex)
            stage.rename(version)
            activate(folder, version)
        try:
            collect(folder, version)
        except OSError:
            # Publication is complete. A later save can reclaim old generations.
            pass
    return project
