"""Confined project paths and recoverable file-set changes."""
from contextlib import contextmanager
import errno
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import stat
import tempfile
import unicodedata

if os.name == "nt":
    import project_storage_windows as windows
else:
    import fcntl
    windows = None

MANIFEST = "project.gpedproject"
META = ".gpedmeta"
PENDING = ".gped-pending"
LIMIT = 64 << 20


def require(test, message):
    if not test:
        raise ValueError(message)


def name_key(name):
    return unicodedata.normalize("NFC", name).casefold()


def relative(name):
    require(isinstance(name, str) and 0 < len(name) <= 512, "Use a project-relative file name")
    for part in name.split("/"):
        require(part and not part.startswith((".", " ")) and not part.endswith((" ", "."))
                and len(part.encode()) <= 255 and not re.search(r'[\\:*?"<>|\x00-\x1f]', part)
                and not re.fullmatch(r"(?i)(con|prn|aux|nul|com\d|lpt\d)(\..*)?", part),
                f"Unsafe or non-portable path {name!r} · choose an ordinary relative name")
    return name


def linked(path):
    try:
        st = path.lstat()
    except FileNotFoundError:
        return False
    return stat.S_ISLNK(st.st_mode) or bool(getattr(st, "st_file_attributes", 0) & 0x400)


def safe_windows_path(path):
    for part in (path, *path.parents):
        require(not linked(part), f"Links and reparse points are unsafe · {part}")
    return path


def move(source, target, overwrite=False):
    if windows:
        windows.move(safe_windows_path(source), safe_windows_path(target), overwrite)
    elif overwrite:
        os.replace(source, target)
    else:
        os.rename(source, target)


def local(root, name):
    path = safe_windows_path(root) if windows else root
    require(root.is_dir() and not root.is_symlink(), "Reopen the original project folder")
    for part in relative(name).split("/"):
        path = path / part
        require(not linked(path), f"Links outside or within the project are unsafe · {name}")
    return path


def read(path, limit=LIMIT):
    fd = (windows.read_fd(safe_windows_path(path)) if windows else
          os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK))
    with os.fdopen(fd, "rb") as f:
        st = os.fstat(f.fileno())
        require(stat.S_ISREG(st.st_mode) and st.st_nlink <= 1, f"Use a regular, unlinked file · {path.name}")
        require(st.st_size <= limit, f"{path.name} exceeds {limit // 1024} KiB")
        data = f.read(limit + 1)
        require(len(data) <= limit, f"{path.name} changed during reading")
        return data


def encode(obj, limit=1 << 20):
    data = (json.dumps(obj, indent=2, ensure_ascii=False, allow_nan=False) + "\n").encode()
    require(len(data) <= limit, f"Document exceeds {limit // 1024} KiB")
    return data


def decode(data):
    def unique(fields):
        result = dict(fields)
        require(len(result) == len(fields), "Duplicate JSON field")
        return result
    try:
        return json.loads(data.decode(), object_pairs_hook=unique,
                          parse_constant=lambda n: require(False, "Invalid number"))
    except (UnicodeError, RecursionError, json.JSONDecodeError) as exc:
        raise ValueError(f"Damaged UTF-8 JSON · {exc}") from exc


def digest(data):
    return sha256(data).hexdigest() if data is not None else None


def sync(path):
    if windows:
        return  # Windows publication uses MoveFileExW with WRITE_THROUGH.
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
    try:
        try:
            os.fsync(fd)
        except OSError as exc:
            if exc.errno not in (errno.EINVAL, errno.ENOTSUP, errno.ENOSYS):
                raise
    finally:
        os.close(fd)


@contextmanager
def locked(root):
    if windows:
        with windows.lock(safe_windows_path(root)):
            yield
        return
    fd = os.open(root, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise ValueError("Another project save is running · retry after it finishes") from None
        except OSError as exc:
            if exc.errno not in (errno.ENOSYS, errno.ENOTSUP):
                raise
        yield
    finally:
        os.close(fd)


def replace(path, data):
    if windows:
        safe_windows_path(path)
    if data is None:
        path.unlink(missing_ok=True)
    else:
        if not path.parent.is_dir():
            path.parent.mkdir(parents=True, exist_ok=True)
            sync(path.parent.parent)
        with tempfile.NamedTemporaryFile(dir=path.parent, prefix=".gped-", delete=False) as f:
            tmp = Path(f.name)
            try:
                f.write(data)
                if path.exists() and hasattr(os, "fchmod"):
                    try:
                        os.fchmod(f.fileno(), stat.S_IMODE(path.stat().st_mode) & 0o666)
                    except OSError as exc:
                        if exc.errno not in (errno.ENOTSUP, errno.ENOSYS):
                            raise
                f.flush()
                os.fsync(f.fileno())
                f.close()
                move(tmp, path, overwrite=True)
            finally:
                tmp.unlink(missing_ok=True)
    sync(path.parent)


def current(path):
    try:
        return read(path)
    except FileNotFoundError:
        return None


def finish(root):
    # A rename retires the complete journal before any backups are removed.
    target = Path(tempfile.mkdtemp(dir=root, prefix=".gped-done-"))
    target.rmdir()
    move(root / PENDING, target)
    sync(root)
    shutil.rmtree(target, ignore_errors=True)


def rollback(root):
    journal = root / PENDING
    require(journal.is_dir() and not linked(journal), "Invalid project recovery directory")
    entries = decode(read(journal / "restore.json", 1 << 20))
    require(isinstance(entries, dict) and MANIFEST in entries, "Invalid recovery journal")
    restore = []
    for i, (name, hashes) in enumerate(entries.items()):
        path = local(root, name)
        require(isinstance(hashes, list) and len(hashes) == 2, "Damaged recovery entry")
        old, new = hashes
        data = None if old is None else read(journal / str(i))
        require(digest(data) == old, f"Damaged backup · {name}")
        actual = digest(current(path))
        require(actual in (old, new), f"{name} was edited after interruption · preserve both copies before repair")
        if actual != old:
            restore.append((path, data))
    for path, data in restore:
        replace(path, data)
    finish(root)


def recover(root):
    with locked(root):
        rollback(root)


def commit(root, changes, expected):
    """Caller holds the folder lock. Publish the manifest last, rolling back only touched files."""
    require(not os.path.lexists(root / PENDING), "Interrupted save · reopen the manifest to recover")
    with tempfile.TemporaryDirectory(dir=root, prefix=".gped-stage-") as folder:
        stage = Path(folder)
        entries = {}
        for i, (name, data) in enumerate(changes.items()):
            path = local(root, name)
            before = current(path)
            require(digest(before) == expected.get(name), f"{name} changed or already exists · refresh first")
            require(before is None or os.access(path, os.W_OK), f"Read-only file · {name}")
            if before is not None:
                replace(stage / str(i), before)
            entries[name] = [digest(before), digest(data)]
        replace(stage / "restore.json", encode(entries))
        move(stage, root / PENDING)
        sync(root)
        try:
            for name, data in changes.items():
                path = local(root, name)
                require(digest(current(path)) == entries[name][0],
                        f"{name} changed during save · preserve both copies before repair")
                if entries[name][0] != entries[name][1]:
                    replace(path, data)
            finish(root)
        except Exception:
            if (root / PENDING).exists():
                rollback(root)
            raise
