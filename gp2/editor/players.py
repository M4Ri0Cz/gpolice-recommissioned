"""One routing policy. No executable, override or library path comes from a map."""
from dataclasses import dataclass
from functools import lru_cache
from hashlib import sha256
import json
import os
from pathlib import Path
import platform
import subprocess
import sys

from desktop_io import executable
import media

NAMES = {"gp1": "G-Police", "gp2": "Weapons of Justice", "custom": "GPed Custom Player"}
PROTOCOL = 1
CUSTOM = {"rules": 2, "graphics": 1, "terrain": 3, "seams": 1}
REPAIR = "Check Settings → Game libraries, install matching players and reopen GPed."


def target(p):
    """Safe at load time, including when a player is offline. Never launch during editing."""
    v = p.get("version") if isinstance(p, dict) else None
    if type(v) is not int or v not in (1, 2, 3) or p.get("format") != "GPed":
        raise ValueError("Expected a GPed version 1, 2 or 3 project. Update GPed or open an earlier copy.")
    if v == 1 and p.get("game") in ("gp1", "gp2"):
        return p["game"]
    if v >= 2 and (p.get("environment") == "City" or (v == 2 and p.get("environment") == "Orbital")):
        return "custom"
    raise ValueError("Check the game or environment. Format 3 requires a modular City.")


def binary(role):
    gp1 = executable(media.PC_ROOT, "gpolice-native")
    if os.name == "nt":
        gp1 = Path(os.environ.get("GPED_GP1_BINARY") or executable(media.PC_ROOT, "gpolice-native-windows"))
        if not gp1.is_absolute():
            raise ValueError("GPED_GP1_BINARY must be an absolute path")
    return {"gp1": gp1,
            "gp2": media.GP2_BINARY, "custom": media.CUSTOM_BINARY}[role]


def fingerprint(value):
    return sha256(json.dumps(value, ensure_ascii=False, separators=(",", ":")).encode()).hexdigest()


def stamp(path):
    return stat_identity(path.stat())


def stat_identity(s):
    return s.st_dev, s.st_ino, s.st_size, s.st_mtime_ns, s.st_ctime_ns


def architecture():
    machine = platform.machine().lower()
    if os.name == "nt" and machine in ("amd64", "x86_64"):
        machine = "x86_64"
    default = "i686" if machine in ("i386", "i486", "i586", "i686") or (
        machine == "x86_64" and sys.maxsize < 2**32) else machine
    return os.environ.get("GPED_TARGET_ARCH", default)


def check_machine(image, arch):
    header = image.read(64)
    if os.name == "nt":
        offset = int.from_bytes(header[60:64], "little")
        if len(header) != 64 or header[:2] != b"MZ" or not 64 <= offset <= 1 << 20:
            raise ValueError("Expected a native Windows x64 PE executable")
        image.seek(offset)
        pe = image.read(26)
        if (arch != "x86_64" or len(pe) != 26 or pe[:6] != b"PE\0\0\x64\x86"
                or pe[22] & 0x02 == 0 or pe[23] & 0x20 or pe[24:] != b"\x0b\x02"):
            raise ValueError("Expected a native Windows x64 PE executable")
        image.seek(0)
        return
    if sys.platform.startswith("linux"):
        elf = {("x86_64", 2, 62), ("i686", 1, 3), ("aarch64", 2, 183)}
        if (header[:4] != b"\x7fELF" or len(header) < 20 or header[5] != 1 or
                (arch, header[4], int.from_bytes(header[18:20], "little")) not in elf):
            raise ValueError(f"Expected a native {arch} executable")


def query(path, flag):
    try:
        result = subprocess.run([path, flag], capture_output=True, timeout=3, stdin=subprocess.DEVNULL)
    except subprocess.TimeoutExpired:
        raise ValueError(f"Player did not respond to {flag} within three seconds") from None
    if result.returncode or len(result.stdout) > 4096:
        raise ValueError(f"Missing or obsolete {flag} reply")
    return result.stdout.strip()


def check_reply(reply, role, arch):
    expected = {"protocol": PROTOCOL, "player": role, "arch": arch, **CUSTOM,
                "worlds": ["City", "Orbital"], "environments": 1}
    if not isinstance(reply, dict):
        raise ValueError("Invalid capability record")
    for key, value in expected.items():
        if type(reply.get(key)) is not type(value) or reply[key] != value:
            raise ValueError(f"Incompatible {key} capability. Expected {value}, got {reply.get(key)!r}")
    if type(reply.get("preview")) is not int or reply["preview"] < 0:
        raise ValueError("Missing preview protocol (0 means no live service)")


@dataclass(frozen=True)
class Build:
    path: Path
    identity: tuple
    arch: str
    protocol: int
    preview: int
    stills: int = 0

    @property
    def digest(self):
        return _digest(self.path, self.identity)


@lru_cache(maxsize=16)
def _digest(path, identity):
    # Only an actual session or report needs a content hash. GP1 can be large.
    h = sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024*1024), b""):
            h.update(block)
    if stamp(path) != identity:
        raise ValueError("Player changed. Reopen GPed and retry.")
    return h.hexdigest()


@lru_cache(maxsize=16)
def _probe(role, path, identity, arch):
    with path.open("rb") as f:
        check_machine(f, arch)
        data = f.read() if role == "gp2" else None
    protocol = preview = 0
    if role == "gp1":
        # Use the native configuration contract without launching a game or reading player settings.
        config = media.PC_ROOT / "config/GPoliceNative.ini"
        try:
            result = subprocess.run([path, "--check-config", config], capture_output=True,
                                    timeout=3, stdin=subprocess.DEVNULL)
        except subprocess.TimeoutExpired:
            raise ValueError("G-Police configuration query timed out") from None
        if result.returncode or b"[Native] ConfigVersion=2" not in result.stdout:
            raise ValueError("Expected G-Police with its version 2 configuration template")
    elif role == "gp2" and b"--gped-capabilities" not in data:
        # Only the format 1 compatibility path accepts a pre-protocol PAL player.
        if (query(path, "--custom-map-version") != b"2" or query(path, "--gped-graphics-version") != b"1"
                or b"--save-route" not in data):
            raise ValueError("Update the Weapons of Justice player for GPed graphics settings")
    else:
        try:
            reply = json.loads(query(path, "--gped-capabilities"))
        except json.JSONDecodeError:
            raise ValueError("Malformed player capability reply") from None
        check_reply(reply, role, arch)
        if os.name == "nt" and (reply["preview"] != 0 or
                type(reply.get("stills")) is not int or reply["stills"] != int(role=="custom")):
            raise ValueError("Incompatible Windows preview or stills capability")
        protocol, preview = reply["protocol"], reply["preview"]
    if stamp(path) != identity:
        raise ValueError("Player changed while checking it")
    stills = reply.get("stills", 0) if role == "custom" else 0
    return Build(path, identity, arch, protocol, preview, stills if type(stills) is int else 0)


def probe(role):
    path = binary(role)
    try:
        if not path.is_file() or not os.access(path, os.X_OK):
            raise FileNotFoundError(f"{NAMES[role]} player is missing or not executable ({path.name}). {REPAIR}")
        return _probe(role, path, stamp(path), architecture())
    except FileNotFoundError:
        raise
    except (OSError, ValueError) as exc:
        raise ValueError(f"{NAMES[role]} · {exc}. {REPAIR}") from exc


def origin(path):
    """Remember the opened revision. Never upgrade a loose file or stale revision by name."""
    import map_library as lib
    if not path:
        return None
    try:
        path = Path(path)
        slot = lib.slot(path)
        if not slot:
            return None
        game, entry, canonical = slot
        root = lib.maps_path(game).resolve(strict=True)
        current = (root / ".current").resolve(strict=True)
        if (current.parent != root / ".versions" or not current.name.startswith("rev-")
                or path.parent.resolve() not in (root, current)
                or path.name != canonical.name or canonical.resolve(strict=True) != current / path.name
                or path.resolve(strict=True) != current / path.name):
            return None
        return [game, entry[0], entry[1], current.name]
    except (OSError, RuntimeError, ValueError):
        return None


def verified(p, opened):
    import map_library as lib
    from project import load, validate
    if not isinstance(opened, list) or len(opened) != 4 or p["version"] != 1 or p["logic"] != "original":
        return False
    try:
        validate(p)
        game = p["game"]
        if opened[:3] != [game, p["category"], p["mission"]]:
            return False
        entry = next(e for e in lib.stock_entries(game) if list(e[:2]) == opened[1:3])
        path = lib.maps_path(game) / (entry[2]+".gped")
        if origin(path) != opened:
            return False
        edits = json.loads((path.resolve().parent / ".edited").read_text())
        if not isinstance(edits, list) or not all(isinstance(x, str) for x in edits) or path.name in edits:
            return False
        # The complete validated document, including ordered export inputs.
        return (fingerprint(p) == fingerprint(lib.retail_project(game, entry)) == fingerprint(load(path))
                and origin(path) == opened)
    except (OSError, ValueError, KeyError, StopIteration, TypeError, RuntimeError):
        return False


@dataclass(frozen=True)
class Route:
    role: str
    reason: str
    original: bool
    build: Build
    required: dict

    def pin(self):
        if not self.original:
            raise ValueError("Only the current unmodified campaign slot can be pinned")
        return [self.role, self.build.digest, list(self.build.identity)]


def select(p, opened=None, *, temporary=False, pin=None):
    role = target(p)
    original = not temporary and verified(p, opened)
    build = probe(role)
    if role == "custom":
        reason = f'{p["environment"]} · {p["vehicle"]}'
        required = {"protocol": PROTOCOL, **CUSTOM, "world": p["environment"], "id": "primary"}
    else:
        reason = ("Original" if original else "Format 1 compatibility") + f' · {p["category"]} {p["mission"]}'
        required = {"format": 1, "game": role}
    if any("paint" in o for o in p.get("props", {}).values()):
        if role != "custom" or build.stills != 1:
            raise ValueError("Project textures need Custom Player stills 1. Update GPed and its player together.")
        required["stills"] = 1
    route = Route(role, reason, original, build, required)
    if pin is not None and (not original or pin != [*route.pin(), opened]):
        raise ValueError("Diagnostic player or original revision changed. Pin cleared. Reopen the mission or use Automatic.")
    return route


def session(p, opened, temporary, pin):
    route = select(p, opened, temporary=temporary, pin=pin)
    return {"version": 1, "map": fingerprint(p), "opened": opened, "temporary": temporary,
            "pin": pin, "role": route.role, "build": route.build.digest, "arch": route.build.arch,
            "identity": list(route.build.identity), "original": route.original, "required": route.required}


def exec_player(record, cmd, env):
    if os.name == "nt":
        player = Path(cmd[0])
        if list(stamp(player)) != record["identity"]:
            raise ValueError("Player was replaced. Reopen GPed and retry.")
        # The Windows session worker and its player inherit the same owned job.
        raise SystemExit(subprocess.run(cmd, env=env, cwd=env['HOME'], stdin=subprocess.DEVNULL,
                                        creationflags=subprocess.CREATE_NO_WINDOW).returncode)
    # On Linux execute the same inode we checked even if the installation
    # selector or a development symlink switches just before exec.
    if os.execve in os.supports_fd:
        with open(cmd[0], "rb") as player:
            if list(stat_identity(os.fstat(player.fileno()))) != record["identity"]:
                raise ValueError("Player was replaced. Reopen GPed and retry.")
            os.execve(player.fileno(), cmd, env)
    if list(stamp(Path(cmd[0]))) != record["identity"]:
        raise ValueError("Player was replaced. Reopen GPed and retry.")
    os.execve(cmd[0], cmd, env)


def verify_session(p, folder):
    # Reconstruct from trusted library roots. A worker never accepts an executable path.
    record = json.loads((folder / "player.json").read_text())
    if (not isinstance(record, dict) or type(record.get("version")) is not int
            or type(record.get("original")) is not bool or type(record.get("temporary")) is not bool or
            record != session(p, record.get("opened"), record.get("temporary"), record.get("pin"))):
        raise ValueError("Map, original revision or player changed. Reopen the project and retry F5.")
    return record


class Diagnostic:
    """A transient choice owned by one editor. Nothing is stored in the document."""
    def __init__(self):
        self.pin = None

    def clear(self, *_):
        self.pin = None

    def choose(self, role, p, opened, draft=False):
        self.clear()
        if role:
            route = select(p, opened, temporary=draft)
            if route.role != role or not route.original:
                raise ValueError("Choose the matching player on a verified original mission")
            self.pin = [*route.pin(), opened]

    def choices(self, p, opened, blocked):
        role = target(p)
        available = not blocked and verified(p, opened)
        reason = "Only a verified original campaign mission can be pinned"
        if available:
            reason = "The original requires its own campaign player"
        elif blocked:
            reason = "Finish the draft or stop testing first"
        return [(None, "Automatic", True, "F5 selects the compatible player")] + [
            (key, title, available and key == role, "Next attempt only" if available and key == role else reason)
            for key, title in NAMES.items()]

    def take(self):
        pin = self.pin
        self.clear()
        return pin
