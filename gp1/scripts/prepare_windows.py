"""Run the original GP1 generators with owned media, Git Bash and Windows Python."""
import argparse,hashlib,json,os,shutil,subprocess,sys,tempfile,wave
from pathlib import Path
from import_disc import FILES,TRACKS,EXE_SHA,SECTOR
ROOT=Path(__file__).resolve().parents[1]

def sha(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def prepare_snapshot(exe,output,temp,env):
    """Verify reuse against a fresh upstream extraction; never replace old bytes."""
    exe=exe.resolve();output=output.absolute();temp=temp.absolute()
    temp.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='snapshot-',dir=temp) as directory:
        candidate=Path(directory)/'original-v2.gpn'
        subprocess.run([sys.executable,str(ROOT/'scripts/prepare.py'),str(exe),str(candidate)],
                       cwd=ROOT,env=env,check=True)
        pairs=[(output,candidate),(output.with_suffix('.json'),candidate.with_suffix('.json'))]
        missing=[]
        for target,source in pairs:
            if target.is_symlink() or (target.exists() and
                    (not target.is_file() or getattr(target.lstat(),'st_file_attributes',0)&0x400)):
                raise ValueError('Plain snapshot file required: '+str(target))
            if target.exists():
                same=(json.loads(target.read_text(encoding='utf-8'))==json.loads(source.read_text(encoding='utf-8'))
                      if target.suffix=='.json' else target.read_bytes()==source.read_bytes())
                if not same:raise ValueError('Refusing to overwrite a different existing snapshot: '+str(target))
            else:missing.append((target,source))
        output.parent.mkdir(parents=True,exist_ok=True)
        for target,source in missing:
            with target.open('xb') as f:f.write(source.read_bytes())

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
    prepare_snapshot(media/'GPOLICE.EXE',ROOT/'local/original-v2.gpn',temp,env)
    subprocess.run([str(a.bash.resolve()),str(ROOT/'scripts/lift.sh'),(media/'GPOLICE.EXE').as_posix()],cwd=ROOT,env=env,check=True)
    run('export_vehicle_shadows.py','--source',media,'--output','src/render/shadows/vehicle_sources.c','--manifest','evidence/vehicle-shadow-sources.json')
    run('catalog_bloom.py','--data',media);run('catalog_bloom_gamma.py','--data',media)
    run('catalog_smoke.py','--data',media,'--header','src/render/smoke_catalog.h','--evidence','evidence/smoke-catalog.json')
    run('catalog_cockpit_lit.py','--data',media)
    run('catalog_weapon_fx.py','--data',media)
    surface=ROOT/'src/render/surface_catalog.h'
    if surface.is_symlink() or (surface.exists() and
            (not surface.is_file() or getattr(surface.lstat(),'st_file_attributes',0)&0x400)):
        raise ValueError('Plain surface catalogue required: '+str(surface))
    if not surface.exists():
        run('catalog_surfaces.py','--data',media)
    run('catalog_surfaces.py','--data',media,'--check')
    run('prepare_hd_packs.py')
    for line in (ROOT/'disc-tables.sha256').read_text().splitlines():
        digest,name=line.split(None,1)
        # Generators emit text; Windows CRLF is the same source input as LF.
        actual=hashlib.sha256((ROOT/name).read_bytes().replace(b'\r\n',b'\n')).hexdigest()
        if actual!=digest:raise ValueError('Generated table differs: '+name)
    print('Verified disc tables and generated C ready; original input media unchanged.')
if __name__=='__main__':main()
