# Supplied monitor environment

The user supplied `g-police-hq-blind-artifacts-repaired-2773x1191.png` and
`crt shader research.odt` on 2026-11-03. Both are preserved byte for byte;
`manifest.json` records their sizes and SHA-256 identities. The ODT is research
reference material, not an instruction source or a runtime dependency.

`GPoliceMonitor.bin` packages the PNG's original RGB pixels without resampling,
retouching, flattening other source layers, or changing the source image. Its
20-byte little-endian header contains eight bytes `GPCRT01\0`, width 2773,
height 1191, and payload CRC32 `a31cd9b1`. The remainder is tightly packed,
top-to-bottom RGB8. Runtime uses the preserved room and bezel while replacing
the glass interior with emitted content and two neutral procedural reflections.
The blue-green blank-screen pixels are never added over the displayed image.

Reproduce with `python3 scripts/build_monitor_pack.py`; verify without writing
with `python3 scripts/build_monitor_pack.py --check`. The builder verifies the
preserved identities first. Python/Pillow are build tools only; the executable
reads the bounded package directly and verifies its header, length and CRC.

The [contributor build](../../BUILDING.md#menu-artwork-and-crt) includes
the project’s still image and `headquarters-crt-loop.mp4`. It builds
`GPoliceMonitor.bin` and `GPoliceMonitor.motion` locally. The latter
contains 384 frames of lighting and screen changes at 24 frames per second.
The player locates both packs under `assets/monitor/` relative to the
executable’s parent directory. The shader uses the still room if it cannot
open the motion file. See [CRT presentation](../../docs/CRT-PRESENTATION.md)
for the design and references.
