"""Regression for private Windows snapshot replacement and size boundaries."""
from hashlib import file_digest
from pathlib import Path
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "editor"))
import project
import project_storage as storage


def sha(path):
    with path.open("rb") as stream:
        return file_digest(stream, "sha256").hexdigest()


def padded(path, model, size):
    data = storage.encode(model)
    with path.open("xb") as stream:
        stream.write(data)
        remaining = size - len(data)
        while remaining:
            count = min(remaining, 1 << 20)
            stream.write(b" " * count)
            remaining -= count


def reject(path, action, kib):
    before = sha(path)
    try:
        action()
    except ValueError as exc:
        assert f"exceeds {kib} KiB" in str(exc), exc
    else:
        raise AssertionError(f"Accepted oversized input: {path}")
    assert sha(path) == before


def main():
    scratch = Path(sys.argv[1]).absolute()
    scratch.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="Snapshot-\u017e-\u97f3-", dir=scratch))
    model = project.load(root / "examples/gped/relay-gp2.gped")
    changed = dict(model, title="GE1-QA-01 corrected snapshot")
    snapshot = folder / "snapshot.gped"
    padded(snapshot, model, 70 << 20)
    assert project.load(snapshot) == model
    project.save(snapshot, changed, private=True)
    assert project.load(snapshot) == changed
    for name, size, kib, private in (("normal.gped", (8 << 20)+1, 8192, False),
                                     ("unsaved.gped", (100 << 20)+1, 102400, True)):
        path = folder / name
        padded(path, model, size)
        reject(path, lambda: project.load(path), kib)
        reject(path, lambda: project.save(path, changed, private=private), kib)
    for name, limit in (("resource.bin", storage.LIMIT), ("project.gpedproject", 1 << 20),
                        ("restore.json", 1 << 20), ("asset.gpedmeta", 64 << 10)):
        path = folder / name
        padded(path, model, limit+1)
        reject(path, lambda: storage.read(path, limit), limit//1024)
    print("70 MiB load/save/reopen PASS; 8/100 MiB caller and resource/journal/metadata boundaries PASS")


if __name__ == "__main__":
    main()
