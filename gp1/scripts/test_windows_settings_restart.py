"""Fresh-process Windows settings persistence through production store/OEM validation."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess


def main():
    p=argparse.ArgumentParser()
    for name in ("runner","snapshot","template","work-dir"):
        p.add_argument("--"+name,type=Path,required=True)
    a=p.parse_args();a.work_dir.mkdir(parents=True,exist_ok=True)
    ini=a.work_dir/"GPoliceNative.ini"
    shutil.copy2(a.template,ini)
    with ini.open("a",encoding="utf-8") as f:f.write("\n; private restart regression marker\n")
    results=[]
    def run(mode,expected):
        r=subprocess.run([str(a.runner.resolve()),mode,str(a.snapshot.resolve()),str(ini.resolve())],capture_output=True,text=True,timeout=30)
        assert r.returncode==0,(mode,r.returncode,r.stderr)
        assert expected in r.stdout,(mode,r.stdout,r.stderr)
        results.append({"mode":mode,"stdout":r.stdout,"stderr":r.stderr,"exit_code":r.returncode})
    run("--settings-write-graphics","SETTINGS aa=off fire=KEY_F apply=1 guest_fire=33")
    run("--settings-inspect","SETTINGS aa=off fire=KEY_F apply=1 guest_fire=33")
    run("--settings-write-controls","SETTINGS aa=off fire=KEY_G apply=1 guest_fire=34")
    run("--settings-inspect","SETTINGS aa=off fire=KEY_G apply=1 guest_fire=34")
    saved=ini.read_bytes()
    run("--settings-reject-controls","SETTINGS rejected reserved binding:")
    assert ini.read_bytes()==saved,"Rejected key changed the INI"
    run("--settings-inspect","SETTINGS aa=off fire=KEY_G apply=1 guest_fire=34")
    assert b"; private restart regression marker" in saved
    assert not list(a.work_dir.glob("*.tmp*"))
    (a.work_dir/"results.json").write_text(json.dumps({"checks":results,"ini_sha256":hashlib.sha256(saved).hexdigest(),"scope":"actual production persistence/OEM keyboard application in six processes; no menu input or GPU"},indent=2),encoding="utf-8")
    print("Six fresh-process settings checks passed; reserved key rejected without changing INI")


if __name__=="__main__":main()
