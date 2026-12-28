"""Published native mission folders used by the Weapons of Justice launcher."""
import os
from pathlib import Path
import tempfile

if os.name != "nt":
    import fcntl

ROOT = Path(__file__).resolve().parents[2]


def maps_path():
    return Path(os.environ.get("GP2_CAMPAIGN_MAPS", ROOT / "maps"))


def pin_campaign():
    # Keep the generation alive across exec and during every deferred load.
    if os.name == "nt":
        os.environ.pop("WOJ_CAMPAIGN_REVISION", None)
        return
    maps = maps_path()
    if not (maps / ".current").exists():
        os.environ.pop("WOJ_CAMPAIGN_REVISION", None)
        return
    fd = os.open(maps / ".readers", os.O_RDONLY)
    fcntl.flock(fd, fcntl.LOCK_SH)
    os.set_inheritable(fd, True)
    os.environ["WOJ_CAMPAIGN_REVISION"] = str((maps / ".current").resolve(strict=True))


def revision():
    return Path(os.environ.get("WOJ_CAMPAIGN_REVISION", maps_path() / ".current"))


def prepare_world(cue, cache, kind, number, progress=None):
    from import_mission import prepare
    if os.name == "nt":
        return prepare(cue, cache, kind, number, progress=progress)
    route = revision() / ".native" / f"{kind}-{number}"
    if kind in ("story", "bonus") and route.is_dir():
        return route
    retail = prepare(cue, cache, kind, number, progress=progress)
    if kind not in ("story", "bonus") or not maps_path().is_dir() or os.environ.get("WOJ_MISSION_CACHE"):
        return retail
    # One named runtime entry per stock route, backed by the existing disc cache.
    directory = maps_path() / ".retail"
    directory.mkdir(exist_ok=True)
    alias = directory / f"{kind}-{number}"
    if alias.resolve() != retail.resolve():
        with tempfile.TemporaryDirectory(dir=directory) as tmp:
            link = Path(tmp) / "route"
            link.symlink_to(retail)
            link.replace(alias)
    return alias


def campaign_menu(menu):
    """Present saved briefing text through the same catalogue the SDL menu reads."""
    if os.name == "nt":
        return menu
    native = revision() / ".native"
    briefs = list(native.glob("*/.campaign-briefing"))
    if not briefs:
        return menu
    # One overlay per retail menu cache and revision. Voice imports still use
    # the ordinary menu cache, including remastered and retail audio pairs.
    overlay = native.parent / (".menu-" + menu.name)
    with (native.parent / ".menu.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if not overlay.exists():
            with tempfile.TemporaryDirectory(dir=native.parent) as temp:
                staged = Path(temp) / "menu"
                staged.mkdir()
                for item in menu.iterdir():
                    if item.name != "briefings":
                        (staged / item.name).symlink_to(item.resolve())
                (staged / ".base").symlink_to(menu.resolve())
                directory = staged / "briefings"
                directory.mkdir()
                overrides = {p.parent.name + ".txt": p for p in briefs}
                for item in (menu / "briefings").iterdir():
                    (directory / item.name).symlink_to(overrides.get(item.name, item).resolve())
                staged.rename(overlay)
    return overlay
