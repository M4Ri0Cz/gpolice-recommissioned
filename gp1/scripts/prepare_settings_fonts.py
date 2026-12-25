"""Prepare the existing GP1 interface and metallic menu faces for both native players.

Writes the settings body face both games embed, shared/SettingsFont.bin, and
G-Police's metallic titles, gp1/src/SettingsTitles.bin. Both builds read them
at configure time (shared/settings_font.cmake). With --check, compare instead
and write nothing. The results depend on the installed Pillow's resampling.
"""
import sys
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile
from PIL import Image, ImageDraw

gp1 = Path(__file__).resolve().parents[1]
fonts = gp1 / "assets" / "fonts"
targets = {"SettingsFont.bin": gp1.parent / "shared" / "SettingsFont.bin",
           "SettingsTitles.bin": gp1 / "src" / "SettingsTitles.bin"}
check = sys.argv[1:] == ["--check"]
if sys.argv[1:] and not check:
    raise SystemExit("usage: prepare_settings_fonts.py [--check]")
results = {}

body = (fonts / "ui" / "GraphicsInterface.bin").read_bytes()
assert body[:8] == b"GPUIF001" and len(body) == 104 + 4096 * 1728
alpha = Image.frombytes("L", (4096, 1728), body[104:]).resize((1024, 432), Image.Resampling.LANCZOS)
advances = bytearray(body[8:104])
# These navigation marks have no printable slot in GP1's original body face.
for mark, points in [("<", [(35, 12), (11, 34), (35, 55)]), (">", [(11, 12), (35, 34), (11, 55)]),
                     ("^", [(5, 43), (23, 20), (41, 43)])]:
    i = ord(mark) - 32
    cell = Image.new("L", (64, 72))
    ImageDraw.Draw(cell).line(points, fill=255, width=7)
    alpha.paste(cell, (i % 16 * 64, i // 16 * 72))
    advances[i] = 12
results["SettingsFont.bin"] = b"GPUIF002" + advances + alpha.tobytes()

cell_w, cell_h = 128, 96
atlas = Image.new("LA", (8 * cell_w, 4 * cell_h))
widths = bytearray()
with ZipFile(fonts / "g-police-menu-font-v3.zip") as archive:
    for i in range(26):
        path = f"g-police-menu-font-v3/glyphs/{chr(65+i)}.png"
        glyph = Image.open(BytesIO(archive.read(path))).convert("RGBA")
        glyph = glyph.crop(glyph.getbbox())
        width = min(cell_w - 4, round(88 * glyph.width / glyph.height))
        glyph = glyph.resize((width, 88), Image.Resampling.LANCZOS).convert("LA")
        atlas.paste(glyph, (i % 8 * cell_w + 2, i // 8 * cell_h + 2))
        widths.append(width)
results["SettingsTitles.bin"] = b"GPTITLE1" + widths + atlas.tobytes()
for name, data in results.items():
    target = targets[name]
    if check:
        same = target.is_file() and target.read_bytes() == data
        print(f"{target.relative_to(gp1.parent)}: {'matches' if same else 'DIFFERS'}")
        if not same:
            sys.exit(1)
    else:
        target.write_bytes(data)
        print(f"wrote {target.relative_to(gp1.parent)}")
