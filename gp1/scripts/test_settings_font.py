"""Exercise the real font reader and hash-checked Windows staging without a GPU."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess


def main():
    p = argparse.ArgumentParser()
    for name in ("loader", "cmake", "source", "manifest", "work-dir"):
        p.add_argument("--" + name, required=True, type=Path)
    a = p.parse_args()
    a.work_dir.mkdir(parents=True, exist_ok=True)
    data = a.source.read_bytes()
    expected = json.loads(a.manifest.read_text(encoding="utf-8"))["sha256"]
    assert hashlib.sha256(data).hexdigest() == expected
    cases = [
        ("valid", data, 1, 0, "loaded"),
        ("missing", None, 0, 0, "cannot open font"),
        ("header", b"BADFONT!" + data[8:104], 0, 0, "invalid GPUIF001 signature"),
        ("advance", data[:8] + bytes([0]) + data[9:104], 0, 0, "invalid glyph advance"),
        ("truncated", data[:105], 0, 0, "invalid atlas length"),
        ("trailing", data + b"x", 0, 0, "invalid atlas length"),
        ("upload", data, 0, 1, "GPU font texture upload failed"),
    ]
    results = []
    for name, contents, success, upload, diagnostic in cases:
        path = a.work_dir / (name + ".bin")
        if contents is not None:
            path.write_bytes(contents)
        else:
            path.unlink(missing_ok=True)
        r = subprocess.run([str(a.loader.resolve()), str(path.resolve()), str(success), str(upload)], capture_output=True, text=True)
        assert r.returncode == 0, (name, r.returncode, r.stderr)
        assert diagnostic in r.stderr and str(path.resolve()) in r.stderr, (name, r.stderr)
        assert r.stderr.count("[settings-font] ERROR") == (0 if success else 1), r.stderr
        results.append({"case": name, "returncode": r.returncode, "stderr": r.stderr})
    destination = a.work_dir / "staged/GraphicsInterface.bin"
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(b"preserve-existing-destination")
    stage = Path(__file__).resolve().parents[1] / "cmake/StageWindowsUIFont.cmake"
    for name in ("missing", "header", "valid"):
        before = destination.read_bytes()
        source = a.work_dir / (name + ".bin")
        r = subprocess.run([str(a.cmake), "-DSOURCE=" + str(source.resolve()),
                            "-DMANIFEST=" + str(a.manifest.resolve()),
                            "-DDESTINATION=" + str(destination.resolve()), "-P", str(stage)], capture_output=True, text=True)
        assert (r.returncode == 0) == (name == "valid"), r.stderr
        assert destination.read_bytes() == (data if name == "valid" else before)
        results.append({"case": "stage-" + name, "returncode": r.returncode, "stdout": r.stdout, "stderr": r.stderr})
    (a.work_dir / "results.json").write_text(json.dumps({"font_sha256": expected, "checks": results}, indent=2), encoding="utf-8")
    print("7 production-loader cases and 3 staging cases passed")


if __name__ == "__main__":
    main()
