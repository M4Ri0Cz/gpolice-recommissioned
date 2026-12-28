#!/usr/bin/env python3
"""Materialize the public source and its pinned local inputs in a new build tree."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
GIT_ENV = {**os.environ, "GIT_NO_LAZY_FETCH": "1", "GIT_TERMINAL_PROMPT": "0",
           "GIT_NO_REPLACE_OBJECTS": "1"}


def git(repo, *args):
    return subprocess.check_output(["git", "-C", str(repo), *args], env=GIT_ENV)


def paths(repo, commit):
    entries = {}
    for item in git(repo, "ls-tree", "-r", "-l", "-z", commit).split(b"\0"):
        if not item:
            continue
        meta, name = item.split(b"\t", 1)
        mode, kind, oid, size = meta.decode("ascii").split()
        if kind != "blob" or mode not in {"100644", "100755"}:
            raise ValueError(f"Unsupported Git entry: {name!r}")
        entries[name.decode("utf-8")] = (mode, oid, int(size))
    return entries


def output_file(root, name):
    rel = PurePosixPath(name)
    if (rel.is_absolute() or rel.as_posix() != name or "\\" in name or ":" in name or
            any(part in {"..", ".git"} or part.rstrip(" .") != part for part in rel.parts)):
        raise ValueError(f"Unsafe input path: {name}")
    return root.joinpath(*rel.parts)


def write(root, name, data, expected):
    mode, oid, size = expected
    blob = hashlib.sha1(f"blob {len(data)}\0".encode("ascii") + data).hexdigest()
    if len(data) != size or blob != oid:
        raise ValueError(f"Git blob differs: {name}")
    path = output_file(root, name)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("xb") as stream:
        stream.write(data)
    if mode == "100755":
        path.chmod(0o755)
    return hashlib.sha256(data).hexdigest()


def assemble(upstream_repo, output):
    upstream_repo, output = upstream_repo.resolve(), output.resolve()
    for checkout in (ROOT, upstream_repo):
        if output.is_relative_to(checkout) or checkout.is_relative_to(output):
            raise ValueError("The build tree must be separate from both checkouts")
    if output.exists():
        raise ValueError("Choose a new build directory")
    if git(ROOT, "status", "--porcelain").strip():
        raise ValueError("Commit or move local source edits before making the build tree")
    source = git(ROOT, "rev-parse", "HEAD").decode("ascii").strip()
    source_files = paths(ROOT, source)
    spec = json.loads((ROOT / "tools/windows-local-inputs.json").read_text(encoding="utf-8"))
    upstream = spec["upstream"]
    upstream_files = paths(upstream_repo, upstream)
    inputs = {x["path"]: (x["mode"], x["oid"], x["bytes"]) for x in spec["files"]}
    if len(inputs) != len(spec["files"]) or set(inputs) & source_files.keys():
        raise ValueError("Local inputs repeat or overlap tracked public source")
    for name, descriptor in inputs.items():
        if upstream_files.get(name) != descriptor:
            raise ValueError(f"Expected pinned local upstream input: {name}")
    with tempfile.TemporaryDirectory(prefix="windows-source-", dir=output.parent) as temp:
        stage = Path(temp) / "tree"
        stage.mkdir()
        # Checkout filters and Git archive may apply host line-ending conversion.
        # Read the stored bytes in one batch so the build tree matches its blobs.
        with tempfile.TemporaryFile() as requests:
            requests.write("".join(oid + "\n" for _, oid, _ in source_files.values()).encode("ascii"))
            requests.seek(0)
            with subprocess.Popen(["git", "-C", str(ROOT), "cat-file", "--batch"],
                                  env=GIT_ENV, stdin=requests, stdout=subprocess.PIPE) as blobs:
                try:
                    for name, descriptor in source_files.items():
                        _, oid, size = descriptor
                        if blobs.stdout.readline() != f"{oid} blob {size}\n".encode("ascii"):
                            raise ValueError(f"Unexpected Git blob: {name}")
                        write(stage, name, blobs.stdout.read(size), descriptor)
                        if blobs.stdout.read(1) != b"\n":
                            raise ValueError(f"Truncated Git blob: {name}")
                    if blobs.wait():
                        raise ValueError("Git source materialization failed")
                finally:
                    if blobs.poll() is None:
                        blobs.terminate()
        hashes = {}
        for name, descriptor in inputs.items():
            hashes[name] = write(stage, name, git(upstream_repo, "cat-file", "blob", descriptor[1]), descriptor)
        (stage / "windows-source-inputs.json").write_text(json.dumps(
            {"source_commit": source, "upstream_commit": upstream, "source_files": len(source_files),
             "local_inputs_sha256": hashes}, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        stage.rename(output)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--upstream", type=Path, required=True, help="Local Git repository holding the pinned commit")
    cli.add_argument("--output", type=Path, required=True, help="New directory outside both repositories")
    args = cli.parse_args()
    assemble(args.upstream, args.output)
