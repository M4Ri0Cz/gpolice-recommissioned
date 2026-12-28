"""Black-box native launcher contracts with a synthetic child, no game/audio/GPU."""
import argparse,ctypes,json,os,pathlib,shutil,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('--launcher',type=pathlib.Path,required=True);p.add_argument('--child',type=pathlib.Path,required=True);p.add_argument('--work',type=pathlib.Path,required=True);p.add_argument('--versioned',action='store_true');a=p.parse_args()
a.work.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='campaign-launcher-',dir=a.work) as t:
 root=pathlib.Path(t);version=root
 if a.versioned:
  version=root/'.gpolice/versions'/('c'*32);version.mkdir(parents=True)
  (root/'.gpolice/current.txt').write_bytes(b'c'*32+b'\n');(root/'.gpolice/runtime.guard').touch()
 (version/'app').mkdir();(root/'data/game').mkdir(parents=True);(version/'data').mkdir(exist_ok=True)
 shutil.copy2(a.launcher,root/'GPolice.exe');shutil.copy2(a.launcher,root/'GPolice-New.exe');shutil.copy2(a.child,version/'app/gpolice-native-windows.exe')
 (version/'data/original-v2.gpn').write_bytes(b'fixture');(version/'build-id.txt').write_text('a'*64+'\n'+'b'*40+'\n')
 for profile in ('earned','new'):
  r=root/'profiles'/profile
  for folder in ('overlay','logs','temp'):(r/folder).mkdir(parents=True)
  (r/'GPoliceNative.ini').write_text('private settings')
 (root/'profiles/earned/overlay/gpolice.sav').write_bytes(b'earned save preserved')
 env=os.environ.copy();env.update(GP_HEADLESS='1',SDL_AUDIODRIVER='dummy')
 def run(name,*args):return subprocess.run([str(root/name),*args],cwd=a.work,env=env,timeout=20).returncode
 assert run('GPolice.exe','--check')==0
 assert not list((root/'profiles/earned/logs').iterdir())
 assert run('GPolice.exe')==0
 earned=root/'profiles/earned';assert (earned/'overlay/child.marker').is_file()
 assert (earned/'overlay/gpolice.sav').read_bytes()==(earned/'overlay/gpolice.sav.backup1').read_bytes()==b'earned save preserved'
 logs=list((earned/'logs').glob('*.log'));assert len(logs)<=4 and all(x.stat().st_size<=1024*1024 for x in logs)
 assert b'fixture-end' in (earned/'logs/runtime.log').read_bytes()
 assert b'process exit=0' in (earned/'logs/runtime.log').read_bytes()
 assert run('GPolice-New.exe')==0 and (root/'profiles/new/overlay/child.marker').is_file()
 assert not (root/'profiles/new/overlay/gpolice.sav').exists()
 # A second profile instance cannot acquire the owned lock; check-only never spawns.
 import msvcrt
 with (earned/'runtime.lock').open('r+b') as lock:
  msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1)
  assert run('GPolice.exe','--check')==250
  msvcrt.locking(lock.fileno(),msvcrt.LK_UNLCK,1)
 if a.versioned:
  import sys
  sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'scripts'))
  from windows_install import lease
  with lease(root/'.gpolice/runtime.guard'):
   assert run('GPolice.exe','--check')==250
  assert run('GPolice.exe','--check')==0
  for bad in (b'../outside\n',b'd'*32+b'\n',b'c'*32,b'c'*32+b'\nextra'):
   (root/'.gpolice/current.txt').write_bytes(bad);assert run('GPolice.exe','--check')==250
  (root/'.gpolice/current.txt').write_bytes(b'c'*32+b'\n')
 (version/'data/original-v2.gpn').unlink();assert run('GPolice.exe','--check')==250
print('Native campaign bootstrap: unrelated cwd, sanitized environment, independent profiles, preserved save/backups, bounded rotation, lock and missing-data contracts passed')
