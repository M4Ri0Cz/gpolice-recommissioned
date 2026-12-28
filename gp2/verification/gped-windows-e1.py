"""Exercise Windows storage through the production loose and portable APIs."""
from copy import deepcopy
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "editor"))
import project_storage as s
from portable import Folder, files
from project import load, save


def reject(call):
    try:
        call()
    except (ValueError, OSError):
        return
    raise AssertionError("Unsafe operation accepted")


def worker(root, mode):
    if mode == "locked":
        reject(lambda: try_lock(root))
        return
    with s.locked(root):
        if mode == "foreign":
            (root / "Textures/kit.bin").write_bytes(b"foreign")
            return
        original = s.move
        def stop(src, dst, overwrite=False):
            if (mode == "before-journal" and dst.name == s.PENDING or
                    mode == "after-journal" and dst.name == "kit.bin" and src.parent == dst.parent or
                    mode == "mid-files" and dst.name == "kit.bin.gpedmeta" or
                    mode == "before-manifest" and dst.name == s.MANIFEST):
                os._exit(79)
            original(src, dst, overwrite)
        s.move = stop
        sidecar = "Textures/kit.bin.gpedmeta"
        changes = {"Textures/kit.bin": b"next", sidecar: s.read(root/sidecar)+b" ",
                   s.MANIFEST: s.read(root/s.MANIFEST)+b" "}
        s.commit(root, changes, {name: s.digest(s.read(root/name)) for name in changes})


def try_lock(root):
    with s.locked(root):
        pass


def main():
    scratch=Path(sys.argv[1]).absolute()
    scratch.mkdir(parents=True, exist_ok=True)
    root=Path(tempfile.mkdtemp(prefix="Projekt-\u97f3-",dir=scratch))
    sample=Path(__file__).resolve().parents[1]/"examples/gped/relay-gp2.gped"
    model=load(sample)
    changed=deepcopy(model)
    changed["title"]="Changed patrol"
    loose=root/"Voln\u00fd-\u97f3.gped"
    save(loose,model)
    save(loose,changed)
    assert load(loose)==changed
    save(loose,model)
    assert load(loose)==model
    loose.chmod(stat.S_IREAD)
    try:
        reject(lambda: save(loose,changed))
        assert load(loose)==model
    finally:
        loose.chmod(stat.S_IREAD|stat.S_IWRITE)
    folder=Folder.create(root/"\u017dlu\u0165ou\u010dk\u00fd", "Project \u97f3", model, "Mise-\u97f3.gped")
    original=root/"t.bin"
    original.write_bytes(b"sample texture source")
    folder.resource("add",name="Textures/kit.bin",source=original,kind="Textures")
    folder.save_map(folder.doc["start"],changed,model)
    assert Folder(folder.root/s.MANIFEST).load()[0]==changed
    folder.save_map(folder.doc["start"],model,changed)
    assert Folder(folder.root/s.MANIFEST).load()[0]==model
    expected={f.relative_to(folder.root).as_posix():s.read(f) for f in folder.root.rglob("*")
              if f.is_file() and not f.name.startswith(".")}
    command=[sys.executable,"-B","-X","utf8",__file__,str(folder.root)]
    with s.locked(folder.root):
        subprocess.run(command+["locked"],check=True)
    for mode in ("before-journal","after-journal","mid-files","before-manifest"):
        assert subprocess.run(command+[mode]).returncode==79
        if mode!="before-journal":
            reject(lambda: Folder(folder.root/s.MANIFEST))
            s.recover(folder.root)
        assert not (folder.root/s.PENDING).exists()
        assert all(s.read(folder.root/k)==v for k,v in expected.items())
        print(mode,"PASS")
    assert subprocess.run(command+["before-manifest"]).returncode==79
    subprocess.run(command+["foreign"],check=True)
    reject(lambda: s.recover(folder.root))
    assert s.read(folder.root/"Textures/kit.bin")==b"foreign"
    for name in ("../escape","Textures/NUL.bin","Textures/Bad:stream"):
        reject(lambda: s.local(folder.root,name))
    if os.name == "nt":
        junction=folder.root/"Textures"/"Junction"
        subprocess.run(["cmd.exe","/d","/c","mklink","/J",str(junction),str(root)],
                       check=True,capture_output=True)
        reject(lambda: s.local(folder.root,"Textures/Junction/t.bin"))
        reject(lambda: list(files(folder.root)))
    reject(lambda: s.decode(b'{"x":1,"x":2}'))
    reject(lambda: s.read(loose,1))
    print("Loose and portable Unicode, sidecar/texture preservation, exclusive writer, crash rollback, foreign edit and guards PASS", root)


if len(sys.argv)==3:
    worker(Path(sys.argv[1]),sys.argv[2])
else:
    main()
