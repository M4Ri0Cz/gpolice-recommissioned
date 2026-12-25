#!/usr/bin/env python3
"""Prepare local development UI atlases from a TrueType font supplied by the builder."""
import argparse
from pathlib import Path
import shutil

from PIL import Image, ImageDraw, ImageFont

root = Path(__file__).resolve().parents[1]
# Since 17 December 2026 both games read the settings body face from the
# top-level shared/ folder and G-Police keeps its titles in gp1/src.
shared = root / "shared"
titles_dir = root / "gp1/src"
fonts = root / "gp2/assets/fonts"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("font", type=Path, help="TrueType font to use for missing faces")
parser.add_argument("--gp1-only", action="store_true", help="Prepare shared settings and GP1 titles without writing GP2 fonts")
args = parser.parse_args()
face = ImageFont.truetype(str(args.font), 48)
body = shared / "SettingsFont.bin"
if not body.exists():
    atlas = Image.new("L", (1024, 432))
    draw = ImageDraw.Draw(atlas)
    widths = bytearray()
    for index in range(96):
        char = chr(32 + index)
        x, y = (index % 16) * 64, (index // 16) * 72
        draw.text((x, y + 52), char, font=face, fill=255, anchor="ls")
        widths.append(min(16, max(1, round(face.getlength(char) / 4))))
    body.write_bytes(b"GPUIF002" + widths + atlas.tobytes())

titles = titles_dir / "SettingsTitles.bin"
if not titles.exists():
    face = ImageFont.truetype(str(args.font), 88)
    atlas = Image.new("LA", (1024, 384))
    widths = bytearray()
    for index in range(26):
        glyph = Image.new("L", (160, 128))
        ImageDraw.Draw(glyph).text((0, 0), chr(65 + index), font=face, fill=255, anchor="lt")
        glyph = glyph.crop(glyph.getbbox())
        width = min(124, max(1, round(88 * glyph.width / glyph.height)))
        alpha = glyph.resize((width, 88), Image.Resampling.LANCZOS)
        atlas.paste(Image.merge("LA", (Image.new("L", alpha.size, 255), alpha)),
                    (index % 8 * 128 + 2, index // 8 * 96 + 2))
        widths.append(width)
    titles.write_bytes(b"GPTITLE1" + widths + atlas.tobytes())

if not args.gp1_only:
    for name in ("GPMapKim", "GPHudMaz", "GPHUDSegmentDigits", "GPBriefingWide",
                 "GPInterfaceCondensed", "GPAngularTest", "GPMissionHeading"):
        target = fonts / (name + ".ttf")
        if not target.exists():
            shutil.copyfile(args.font, target)
