"""Validate the approved HQ animation without graphics, audio or game state."""
from pathlib import Path
import argparse,hashlib,json,struct,zlib
p=argparse.ArgumentParser();p.add_argument('--source',type=Path,required=True);p.add_argument('--manifest',type=Path,required=True);a=p.parse_args()
m=json.loads(a.manifest.read_text(encoding='utf-8'));data=a.source.read_bytes()
assert len(data)==m['bytes'] and hashlib.sha256(data).hexdigest()==m['sha256']
assert data[:8]==b'GPHQANI2';w,h,rate,frames=struct.unpack_from('<4I',data,8)
assert (w,h,rate,frames)==(1280,550,24,384)
sizes=struct.unpack_from('<'+str(frames)+'I',data,24);offset=24+4*frames
for size in sizes:
 assert size>0 and offset+size<=len(data)
 decoded=zlib.decompress(data[offset:offset+size]);assert len(decoded)==4+w*h*3;offset+=size
assert offset==len(data)
print('PASS: official HQ motion hash, header, index and all 384 compressed frames')
