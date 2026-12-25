"""Verify official Beta2 compact faces; no window, audio or user profile."""
from pathlib import Path
import argparse,hashlib,json
p=argparse.ArgumentParser();p.add_argument('--common',type=Path,required=True);p.add_argument('--titles',type=Path);p.add_argument('--manifest',type=Path,required=True);a=p.parse_args()
m=json.loads(a.manifest.read_text(encoding='utf-8'))
for name,digest in m['files'].items():
 data=(a.titles if name=='SettingsTitles.bin' and a.titles else a.common/name).read_bytes();assert hashlib.sha256(data).hexdigest()==digest,name
 if name=='SettingsFont.bin':
  assert data[:8]==b'GPUIF002' and len(data)==104+1024*432
  assert all(0<x<=32 for x in data[8:104]);assert any(data[104:])
 else:
  assert data[:8]==b'GPTITLE1' and len(data)==8+26+1024*384*2
  assert all(0<x<=128 for x in data[8:34]);assert any(data[34:])
 print('PASS:',name,digest)
