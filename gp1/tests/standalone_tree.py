#!/usr/bin/env python3
"""G-Police builds without Weapons of Justice (ROADMAP.md#shared-code-20261216).

Copies gp1's build files and sources, and the top-level shared/ folder, into a
new temporary tree that has no gp2/. The lifted code, when present, is linked
from this checkout; the framework checkout is passed by path. Then:

1. no CMake file of gp1/ or shared/ may name gp2 outside a comment;
2. no #include in gp1's sources and tests, or in shared/, may name gp2, and a
   quoted relative #include must stay inside gp1/ or shared/;
3. CMake must configure the copy, with the caller's compilers and toolchain;
4. no generated build file or compile command of the copy may name a gp2/ path.

Exit 0 when all hold. The copy is removed afterwards. See docs/TESTING.md.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

GP1 = Path(__file__).resolve().parents[1]
SHARED = GP1.parent / "shared"
COPIED = ("CMakeLists.txt", "cmake", "src", "tests", "scripts/prepare_hd_packs.py",
          "assets/hud/GPoliceHUD.bin.gz", "assets/fonts/GPoliceMenuFonts.bin.gz")
SOURCES = {".c", ".h", ".cpp", ".hpp", ".inc", ".in"}
INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^">]+)[">]')
GP2_WORD = re.compile(r"(?<![A-Za-z0-9_.-])gp2(?![A-Za-z0-9_-])")
# A path with a component that is exactly gp2: ../gp2/x, /abs/gp2/x, "gp2/x".
GP2_PATH = re.compile(r"(?:^|[/\\\"'\s;=])gp2(?:[/\\]|[\"'\s;]|$)")


def cmake_code(line):
    """The part of a CMake line before a comment (quotes respected)."""
    quoted = False
    for i, ch in enumerate(line):
        if ch == '"' and (i == 0 or line[i - 1] != "\\"):
            quoted = not quoted
        elif ch == "#" and not quoted:
            return line[:i]
    return line


def walk(base):
    """Regular files below base, without following links (the lifted code is one)."""
    for directory, dirs, files in os.walk(base, followlinks=False):
        dirs.sort()
        for name in sorted(files):
            path = Path(directory) / name
            if path.is_file() and not path.is_symlink():
                yield path


def cmake_files(root):
    for base in (root / "gp1", root / "shared"):
        for path in walk(base):
            if path.name == "CMakeLists.txt" or path.suffix == ".cmake":
                yield path


def source_files(root):
    for base in (root / "gp1/src", root / "gp1/tests", root / "shared"):
        for path in walk(base):
            if path.suffix in SOURCES:
                yield path


def check_sources(root):
    problems = []
    for path in cmake_files(root):
        for number, line in enumerate(path.read_text(errors="replace").splitlines(), 1):
            if GP2_WORD.search(cmake_code(line)):
                problems.append(f"{path.relative_to(root)}:{number}: CMake names gp2: {line.strip()}")
    inside = [(root / "gp1").resolve(), (root / "shared").resolve()]
    for path in source_files(root):
        for number, line in enumerate(path.read_text(errors="replace").splitlines(), 1):
            match = INCLUDE.match(line)
            if not match:
                continue
            kind, name = match.groups()
            where = f"{path.relative_to(root)}:{number}"
            if GP2_PATH.search(name) or name.startswith("gp2/"):
                problems.append(f"{where}: includes from gp2: {name}")
            elif kind == '"' and ".." in Path(name).parts:
                target = Path(os.path.normpath(path.parent.resolve() / name))
                if not any(target == base or base in target.parents for base in inside):
                    problems.append(f"{where}: relative include leaves gp1/ and shared/: {name}")
    return problems


def copy_tree(root, generated):
    (root / "gp1").mkdir()
    for name in COPIED:
        source = GP1 / name
        if source.is_dir():
            shutil.copytree(source, root / "gp1" / name, symlinks=True,
                            ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
        else:
            dest = root / "gp1" / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, dest)
    shutil.copytree(SHARED, root / "shared", symlinks=True, ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
    if generated and (GP1 / "generated").is_dir():
        (root / "gp1/generated").symlink_to(GP1 / "generated", target_is_directory=True)


def configure(root, args):
    command = [args.cmake, "-S", str(root / "gp1"), "-B", str(root / "build"), "-DCMAKE_BUILD_TYPE=Release",
               "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON", f"-DPCRECOMP={args.pcrecomp}"]
    if args.generator:
        command += ["-G", args.generator]
    if args.c_compiler:
        command.append(f"-DCMAKE_C_COMPILER={args.c_compiler}")
    if args.cxx_compiler:
        command.append(f"-DCMAKE_CXX_COMPILER={args.cxx_compiler}")
    if args.toolchain_file:
        toolchain = Path(args.toolchain_file).resolve()
        # A toolchain file of this game is taken from the copy.
        if GP1 in toolchain.parents:
            toolchain = root / "gp1" / toolchain.relative_to(GP1)
        command.append(f"-DCMAKE_TOOLCHAIN_FILE={toolchain}")
    env = {k: v for k, v in os.environ.items() if k not in ("CC", "CXX")}
    result = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    return result.returncode, result.stdout


def check_build_files(root):
    problems = []
    build = root / "build"
    names = [build / "compile_commands.json", build / "CMakeCache.txt", build / "build.ninja",
             build / "Makefile", build / "CMakeFiles/Makefile.cmake", build / "CTestTestfile.cmake"]
    names += sorted(build.glob("CMakeFiles/*.dir/flags.make"))
    for path in names:
        if not path.is_file():
            continue
        for number, line in enumerate(path.read_text(errors="replace").splitlines(), 1):
            if GP2_PATH.search(line):
                problems.append(f"{path.relative_to(root)}:{number}: names a gp2/ path: {line.strip()[:200]}")
    commands = build / "compile_commands.json"
    if commands.is_file():
        units = json.loads(commands.read_text())
        if not units:
            problems.append("compile_commands.json lists no translation units")
    else:
        problems.append("the configure wrote no compile_commands.json")
    return problems


def self_test():
    assert cmake_code('include("${X}/../gp2/a.cmake") # gp2') == 'include("${X}/../gp2/a.cmake") '
    assert cmake_code('# Weapons of Justice (gp2/)') == ''
    assert GP2_WORD.search(cmake_code('set(A "../gp2/x")'))
    assert not GP2_WORD.search("gp2-like gp21 mygp2")
    assert GP2_PATH.search('-I"/work/project/gp2/native"')
    assert GP2_PATH.search("../../gp2/native/common/settings_type.h")
    assert not GP2_PATH.search("/work/project/gp1/src/gp2_notes.h")
    with tempfile.TemporaryDirectory(prefix="gp1-standalone-self-") as temp:
        root = Path(temp)
        (root / "gp1/src/render").mkdir(parents=True)
        (root / "gp1/tests").mkdir()
        (root / "shared").mkdir()
        (root / "gp1/CMakeLists.txt").write_text("# gp2 in a comment is fine\nproject(x)\n")
        (root / "gp1/src/render/a.c").write_text('#include "../../../shared/x.h"\n#include "b.h"\n')
        assert check_sources(root) == []
        (root / "gp1/src/render/c.c").write_text('#include "../../../gp2/native/common/y.h"\n')
        (root / "gp1/src/d.c").write_text('#include "../../elsewhere/z.h"\n')
        (root / "gp1/CMakeLists.txt").write_text('include("${CMAKE_CURRENT_SOURCE_DIR}/../gp2/z.cmake")\n')
        found = check_sources(root)
        assert len(found) == 3, found
    print("PASS: self-test")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cmake", default="cmake")
    parser.add_argument("--generator", default="")
    parser.add_argument("--pcrecomp", default=str(GP1 / "third_party/pcrecomp"))
    parser.add_argument("--c-compiler", default="")
    parser.add_argument("--cxx-compiler", default="")
    parser.add_argument("--toolchain-file", default="")
    parser.add_argument("--no-generated", action="store_true", help="do not link the lifted code into the copy")
    parser.add_argument("--keep", type=Path, help="build the copy in this new folder and keep it")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    self_test()
    if args.self_test:
        return 0
    if not (Path(args.pcrecomp) / "runtime/win32hle").is_dir():
        print(f"SKIP: no framework checkout at {args.pcrecomp}")
        return 77
    with tempfile.TemporaryDirectory(prefix="gp1-standalone-") as temp:
        root = Path(temp) / "tree"
        if args.keep:
            root = args.keep.resolve()
            if root.exists():
                parser.error(f"{root} exists; choose a new folder")
        root.mkdir(parents=True)
        copy_tree(root, not args.no_generated)
        if (root / "gp2").exists():
            raise SystemExit("the copy unexpectedly holds gp2/")
        problems = check_sources(root)
        code, log = configure(root, args)
        if code:
            problems.append(f"CMake could not configure gp1/ and shared/ without gp2/ (exit {code}):\n{log[-4000:]}")
        else:
            problems += check_build_files(root)
        units = 0
        if (root / "build/compile_commands.json").is_file():
            units = len(json.loads((root / "build/compile_commands.json").read_text()))
        if problems:
            print("FAIL: G-Police's build depends on Weapons of Justice's folder:")
            for problem in problems:
                print("  " + problem)
            return 1
        print(f"PASS: gp1/ and shared/ configure without gp2/ ({units} compile commands, none naming gp2/; "
              f"{sum(1 for _ in source_files(root))} source files checked)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
