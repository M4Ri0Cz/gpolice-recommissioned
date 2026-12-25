#!/usr/bin/env python3
"""Embed the pinned official SMAA shader as a C string literal, for both games.

The source is smaa/SMAA.hlsl (iryoku/smaa commit
71c806a838bdd7d517df19192a20f0c61b3ca29d, MIT; licence in smaa/LICENSE.txt).
The output, smaa_shader.inc, holds only the string literal, so each game keeps
its own variable: G-Police's native_smaa.c and Weapons of Justice's
graphics.cpp include it as the initialiser of their shader string. Neither
game reads a shader file at run time. Run with --check to confirm the embedded
copy still matches the source. See README.md in this folder.
"""
import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SOURCE = ROOT / "smaa/SMAA.hlsl"
TARGET = ROOT / "smaa_shader.inc"


def generated() -> str:
    # The two high bytes occur in comments. ASCII substitution leaves shader
    # code unchanged and keeps the include portable across source encodings.
    source = SOURCE.read_bytes().decode("latin1").replace("\r\n", "\n")
    source = source.encode("ascii", "replace").decode("ascii")
    lines = ["/* Embedded from shared/smaa/SMAA.hlsl (MIT) by shared/embed-smaa.py; do not edit.",
             " * Only the string literal: each game includes it as its shader's initialiser. */"]
    lines += ["    " + json.dumps(line) for line in source.splitlines(keepends=True)]
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail if the embedded copy differs")
    args = parser.parse_args()
    output = generated()
    if args.check:
        if not TARGET.exists() or TARGET.read_text() != output:
            raise SystemExit("shared/smaa_shader.inc differs from shared/smaa/SMAA.hlsl; run shared/embed-smaa.py")
        print("smaa_shader.inc matches smaa/SMAA.hlsl")
    else:
        TARGET.write_text(output)
        print(f"wrote {TARGET.name}")
