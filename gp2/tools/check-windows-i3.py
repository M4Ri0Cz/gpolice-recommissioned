#!/usr/bin/env python3
"""Verify f9d396e inputs and the Windows native campaign graph without running GP2."""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import sys

GP2 = Path(__file__).resolve().parents[1]
ROOT = GP2.parent


def load(path):
    return json.loads(path.read_text(encoding="utf-8"))


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify_inputs(manifest):
    for name, expected in manifest["input_sha256"].items():
        require(sha(ROOT / name) == expected, f"Pinned input changed: {name}")
    importer = ast.parse((GP2 / "tools/bundle-first-game-cockpit.py").read_text(encoding="utf-8"))
    extension_pin = next(ast.literal_eval(node.value) for node in importer.body
                         if isinstance(node, ast.Assign)
                         and any(isinstance(t, ast.Name) and t.id == "EXTENSION_SHA256" for t in node.targets))
    require(manifest["input_sha256"]["gp1/assets/cockpit/extension.json"] == extension_pin,
            "Cockpit input differs from the original importer pin")


def source_identity(path, source_root):
    # File API uses paths relative to the CMake source directory for GP2
    # files and may use absolute paths for sources in the sibling shared tree.
    resolved = (source_root / path).resolve()
    if not resolved.is_relative_to(ROOT):
        raise ValueError(f"Native source is outside the checkout: {path}")
    return resolved.relative_to(ROOT).as_posix()


def verify_graph(build, manifest):
    cache = dict(re.findall(r"^([^/#\n][^:=\n]*):[^=\n]*=(.*)$",
                           (build / "CMakeCache.txt").read_text(encoding="utf-8"), re.M))
    for key in ("GP2_BUILD_REFERENCE", "GP2_BUILD_GPED_PREVIEW", "VCPKG_MANIFEST_INSTALL"):
        require(cache.get(key) == "OFF", f"{key} must be OFF")
    require(cache.get("BUILD_TESTING") == "ON", "Contract registration is missing")
    require(cache.get("CMAKE_CXX_COMPILER_TARGET") == "x86_64-w64-windows-gnu", "Wrong target toolchain")
    require(cache.get("VCPKG_TARGET_TRIPLET") == "x64-mingw-ucrt", "Wrong dependency triplet")
    require(Path(cache["VCPKG_MANIFEST_DIR"]).resolve() == GP2, "Wrong dependency manifest")
    reply = build / ".cmake/api/v1/reply"
    index = load(max(reply.glob("index-*.json"), key=lambda p: p.stat().st_mtime_ns))
    model = load(reply / index["reply"]["codemodel-v2"]["jsonFile"])
    source_root = Path(model["paths"]["source"]).resolve()
    require(source_root == GP2.resolve(), "File API belongs to another GP2 checkout")
    config = model["configurations"][0]
    targets = {entry["name"]: load(reply / entry["jsonFile"]) for entry in config["targets"]}
    require(not (targets.keys() & {"woj-recommissioned", "gped-preview", "gped-player", "gped-routes"}),
            "Reference or editor target present")
    links = {"woj-native-mission": "EXECUTABLE", "woj-mission": "STATIC_LIBRARY",
             "woj-monitor-pack": "UTILITY"}
    require(all(targets[name]["type"] == kind for name, kind in links.items()), "Wrong campaign target type")
    ids = {target["id"]: name for name, target in targets.items()}
    closure, pending = set(), ["woj-native-mission"]
    while pending:
        name = pending.pop()
        if name not in closure:
            closure.add(name)
            pending.extend(ids[edge["id"]] for edge in targets[name].get("dependencies", []))
    require(closure == links.keys(), f"Unexpected campaign closure: {sorted(closure)}")
    actual = {name: sorted(source_identity(source["path"], source_root) for source in targets[name]["sources"]
                           if "compileGroupIndex" in source)
              for name in manifest["sources"]}
    require(actual == manifest["sources"], "Native compile-source inventory differs from the I3 manifest")
    link = [entry["fragment"] for entry in targets["woj-native-mission"]["link"]["commandFragments"]]
    require(not re.search(r"\.so(?:[.\s\x22]|$)|beetle|psxrecomp|gped|qt6|gtk|--wrap|-z,defs",
                          " ".join(link), re.I), "Unsupported native link dependency")
    for item in ("libwoj-mission.a", "-lopengl32", "libSDL2", "libfreetype", "libz"):
        require(any(item in part for part in link), f"Missing campaign link input: {item}")
    ninja = (build / "build.ninja").read_text(encoding="utf-8")
    all_rule = next(line for line in ninja.splitlines() if line.startswith("build all: phony "))
    require(set(all_rule.split()[3:]) == {"libwoj-mission.a", "woj-native-mission.exe"},
            f"Unexpected ALL targets: {all_rule}")
    generated = ("settings/settings_font_data.h", "settings/subtitle_face.h",
                 "settings/fire_art_data.h", "generated/hud_faces.hpp",
                 "generated/config_template.hpp", "generated/crt_shaders.hpp")
    require(sha(build.parent / ".local/subtitles/gp2.en.gps") ==
            manifest["input_sha256"]["gp2/.local/subtitles/gp2.en.gps"], "Staged subtitle pack differs")
    return {"upstream": manifest["upstream"], "configuration": config["name"],
            "closure": sorted(closure), "compile_sources": actual, "link_fragments": link,
            "all_rule": all_rule, "generated_sha256": {name: sha(build / name) for name in generated}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--build", type=Path)
    mode.add_argument("--prepare", type=Path, help="Create File API query in the new build directory")
    args = parser.parse_args()
    manifest = load(GP2 / "cmake/i3-native-inputs.json")
    verify_inputs(manifest)
    if args.prepare:
        query = args.prepare / ".cmake/api/v1/query"
        query.mkdir(parents=True, exist_ok=True)
        (query / "codemodel-v2").touch(exist_ok=True)
        print(json.dumps({"upstream": manifest["upstream"], "input_sha256": manifest["input_sha256"]}, indent=2))
    else:
        print(json.dumps(verify_graph(args.build.resolve(), manifest), indent=2))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError) as error:
        sys.exit(str(error))
