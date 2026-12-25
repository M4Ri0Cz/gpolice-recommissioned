#!/usr/bin/python3
"""Supply the runtime-local Qt and X11 libraries for this installation only."""
import os
from pathlib import Path
import sys

base = Path(__file__).resolve().parent
bundle = base / "gped-runtime"
for key, suffix in (("PATH", "bin"), ("PYTHONPATH", "lib/python3/dist-packages"),
                    ("LD_LIBRARY_PATH", "lib/x86_64-linux-gnu")):
    old = os.environ.get(key, "")
    directory = str(bundle / suffix)
    if directory not in old.split(os.pathsep):
        os.environ[key] = directory + (os.pathsep + old if old else "")
os.execv(sys.executable, [sys.executable, "-B", str(base / "GPed.py"), *sys.argv[1:]])

