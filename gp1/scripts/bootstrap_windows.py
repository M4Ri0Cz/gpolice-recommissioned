"""Prepare project-local Python and the pinned framework; never change system tools."""
import argparse,os,subprocess,sys,tempfile,venv
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def run(args):subprocess.run([str(x) for x in args],check=True,cwd=ROOT)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--font',type=Path,help='Optional custom faces for a checkout without supplied fonts');a=p.parse_args()
    if a.font and not a.font.is_file():p.error('Supply a TrueType font that you have permission to use locally')
    temp=ROOT/'local/bootstrap-temp';temp.mkdir(parents=True,exist_ok=True)
    os.environ.update(TEMP=str(temp),TMP=str(temp),TMPDIR=str(temp));tempfile.tempdir=str(temp)
    pin=(ROOT/'evidence/pcrecomp-commit.txt').read_text().strip();framework=ROOT/'third_party/pcrecomp'
    if not framework.exists():run(['git','clone','--no-checkout','https://github.com/sp00nznet/pcrecomp.git',framework])
    current=subprocess.run(['git','-C',str(framework),'rev-parse','HEAD'],capture_output=True,text=True)
    if current.returncode or current.stdout.strip()!=pin:
        dirty=subprocess.check_output(['git','-C',str(framework),'status','--porcelain'],text=True).strip()
        # A fresh --no-checkout clone has an empty worktree/index, not edits.
        if dirty and any(p.name!='.git' for p in framework.iterdir()):
            raise RuntimeError('Refusing to replace changes in an existing framework checkout')
        run(['git','-C',framework,'checkout','--detach',pin])
    run([sys.executable,ROOT/'scripts/verify_patches.py','--apply'])
    env=ROOT/'.venv'
    if not (env/'Scripts/python.exe').exists():venv.EnvBuilder(with_pip=True).create(env)
    python=env/'Scripts/python.exe'
    run([python,'-m','pip','install','-r',ROOT/'requirements.txt','Pillow==11.3.0'])
    if a.font:
        run([python,ROOT.parent/'tools/prepare-contributor-fonts.py',a.font.resolve(),'--gp1-only'])
    print('Local preparation ready. Run prepare_windows.py with this .venv interpreter.')
if __name__=='__main__':main()
