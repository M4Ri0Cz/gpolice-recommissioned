"""Pack the fire's drawn pictures into FireArt.bin. Only the maintainer needs it.
  fire_art.py FOLDER     FOLDER holds TYPE-128.rgb for each of TYPES, and SHA256SUMS
The pictures go in as they are: each file is checked against SHA256SUMS, and what was packed is unpacked and compared."""
from hashlib import sha256
from pathlib import Path
import sys
import zlib

TYPES = (('expla', 13), ('xo', 10), ('2klam', 16), ('4klam', 16))   # what the sequel draws of fire_types (fire_art.h), in PACKED's order (fire_cards.cpp)
CELL = 128
folder = Path(sys.argv[1])
sums = dict(reversed(line.split()) for line in (folder/'SHA256SUMS').read_text().splitlines())
data = b''
for name, pictures in TYPES:
    file = f'{name}-{CELL}.rgb'
    part = (folder/file).read_bytes()
    assert sha256(part).hexdigest() == sums[file], f'{file} is not the one in SHA256SUMS'
    assert len(part) == pictures*CELL*CELL*3, f'{file} has another number of pictures'
    data += part
packed = zlib.compress(data, 9)
out = Path(__file__).resolve().parent/'FireArt.bin'
out.write_bytes(packed)
assert zlib.decompress(out.read_bytes()) == data
print(f'{out.name}: {len(data)//(CELL*CELL*3)} pictures, {len(packed)} bytes, SHA-256', sha256(packed).hexdigest())
