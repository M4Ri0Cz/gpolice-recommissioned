"""Rebuild the embedded English coverage table. Only the maintainer needs Pillow."""
from pathlib import Path
from hashlib import sha256
import sys
import zlib
from PIL import Image, ImageFilter, ImageDraw, ImageFont

font_path = Path(sys.argv[1])
print('Input SHA-256', sha256(font_path.read_bytes()).hexdigest())
font = ImageFont.truetype(str(font_path), 48, layout_engine=ImageFont.Layout.BASIC)
fill = Image.new('L', (1024,512))
draw = ImageDraw.Draw(fill)
advances = bytearray()
for n in range(95):
    char = chr(n+32)
    x, y = (n%16)*64, (n//16)*80
    left, top, right, bottom = font.getbbox(char,anchor='ls')
    assert 7+left >= 3 and 7+right <= 61 and 53+top >= 3 and 53+bottom <= 77
    draw.text((x+7,y+53), char, font=font, anchor='ls', fill=255)
    advances.append(round(font.getlength(char)*4))
# Separate alpha masks let legacy GL sample the same outline as the shaders.
edge = fill.filter(ImageFilter.MaxFilter(5))
draw.rectangle((0,484,1023,511), fill=255)
data = zlib.compress(fill.tobytes()+edge.tobytes(),9)
out = Path(__file__).resolve().parent
(out/'SubtitleFace.bin').write_bytes(bytes(advances)+data)
print('Output SHA-256', sha256(bytes(advances)+data).hexdigest())
