"""Run the original GP1 generators with owned media, Git Bash and Windows Python."""
import argparse,hashlib,os,shutil,subprocess,sys,wave
from pathlib import Path
from import_disc import FILES,TRACKS,EXE_SHA,SECTOR
ROOT=Path(__file__).resolve().parents[1]

def sha(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--media',type=Path,required=True)
    p.add_argument('--bash',type=Path,required=True,help='Git for Windows bin/bash.exe');a=p.parse_args()
    if not shutil.which('cc'):p.error('Put the documented LLVM/MinGW bin directory on this process PATH before generation')
    source=a.media.resolve();media=ROOT/'local/oem-disc';names=list(FILES)+[n+'.DA' for n,_,_ in TRACKS]
    if sha(source/'GPOLICE.EXE')!=EXE_SHA:raise ValueError('Unsupported OEM executable')
    for name in names:
        if not (source/name).is_file() or (source/name).is_symlink():raise ValueError('Missing/plain-file input required: '+name)
    for name,_,sectors in TRACKS:
        with wave.open(str(source/(name+'.DA')),'rb') as track:
            if (track.getnchannels(),track.getsampwidth(),track.getframerate(),track.getnframes())!=(2,2,44100,sectors*SECTOR//4):
                raise ValueError('Unsupported CD audio: '+name)
    media.mkdir(parents=True,exist_ok=True)
    if source!=media.resolve():
        for name in names:
            target=media/name;digest=sha(source/name)
            if target.exists():
                if sha(target)!=digest:raise ValueError('Refusing to overwrite a different existing import: '+name)
            else:
                shutil.copy2(source/name,target)
                if sha(target)!=digest:raise ValueError('Media copy changed: '+name)
    env=os.environ.copy();env['GPOLICE_PYTHON']=Path(sys.executable).as_posix()
    temp=ROOT/'local/generator-temp';temp.mkdir(parents=True,exist_ok=True)
    env.update(TEMP=str(temp),TMP=str(temp))
    def run(script,*args):subprocess.run([sys.executable,str(ROOT/'scripts'/script),*[str(x) for x in args]],cwd=ROOT,env=env,check=True)
    run('verify_patches.py');run('demo_shape_ids.py',media/'RES.RDI');run('dev_disc_inputs.py',media)
    run('prepare.py',media/'GPOLICE.EXE',ROOT/'local/original-v2.gpn')
    subprocess.run([str(a.bash.resolve()),str(ROOT/'scripts/lift.sh'),(media/'GPOLICE.EXE').as_posix()],cwd=ROOT,env=env,check=True)
    run('export_vehicle_shadows.py','--source',media,'--output','src/render/shadows/vehicle_sources.c','--manifest','evidence/vehicle-shadow-sources.json')
    run('catalog_bloom.py','--data',media);run('catalog_bloom_gamma.py','--data',media)
    run('catalog_smoke.py','--data',media,'--header','src/render/smoke_catalog.h','--evidence','evidence/smoke-catalog.json')
    run('catalog_cockpit_lit.py','--data',media)
    for line in (ROOT/'disc-tables.sha256').read_text().splitlines():
        digest,name=line.split(None,1)
        # Generators emit text; Windows CRLF is the same source input as LF.
        actual=hashlib.sha256((ROOT/name).read_bytes().replace(b'\r\n',b'\n')).hexdigest()
        if actual!=digest:raise ValueError('Generated table differs: '+name)
    print('Verified disc tables and generated C ready; original input media unchanged.')
if __name__=='__main__':main()
