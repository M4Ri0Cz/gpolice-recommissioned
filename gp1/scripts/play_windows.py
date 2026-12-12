"""Launch a source build with an independent, locked local profile and original art."""
import argparse,configparser,msvcrt,os,shutil,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,default=ROOT.parent/'build/windows-release')
    p.add_argument('--profile',type=Path,default=ROOT/'local/windows-profile');p.add_argument('--check',action='store_true');a=p.parse_args()
    profile=a.profile.resolve();profile.mkdir(parents=True,exist_ok=True);overlay=profile/'overlay';overlay.mkdir(exist_ok=True)
    image=a.build.resolve()/'gpolice-native-windows.exe';ini=profile/'GPoliceNative.ini'
    env={k:v for k,v in os.environ.items() if not k.upper().startswith(('GP_','HLE_','RECOMP_','SDL_'))}
    env['PATH']=str(Path(os.environ['SystemRoot'])/'System32')
    with (profile/'session.lock').open('a+b') as lock:
        if not lock.seek(0,2):lock.write(b'0');lock.flush()
        lock.seek(0);msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1)
        try:
            if not ini.exists():
                c=configparser.ConfigParser(interpolation=None,strict=False);c.optionxform=str
                c.read(ROOT/'config/GPoliceNative.ini',encoding='utf-8')
                for section,key,value in [('Demo','RecordHistory','false'),('Diagnostics','MemoryLog','false'),
                                          ('Diagnostics','AttractLog','false'),('Audio','RemasteredSound','false')]:
                    if not c.has_section(section):c.add_section(section)
                    c.set(section,key,value)
                with ini.open('w',encoding='utf-8') as f:c.write(f)
            if not (overlay/'GPOLICE.CFG').exists():shutil.copy2(ROOT/'config/native-default.cfg',overlay/'GPOLICE.CFG')
            args=[str(image),'--check-config',str(ini)] if a.check else [str(image),str(ROOT/'local/original-v2.gpn'),str(ROOT/'local/oem-disc'),str(overlay),str(ini)]
            return subprocess.run(args,cwd=profile,env=env).returncode
        finally:lock.seek(0);msvcrt.locking(lock.fileno(),msvcrt.LK_UNLCK,1)
if __name__=='__main__':raise SystemExit(main())
