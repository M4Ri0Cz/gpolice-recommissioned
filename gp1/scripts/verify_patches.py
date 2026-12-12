#!/usr/bin/env python3
"""Apply all portable source patches to pristine pinned files and compare them.

Uses only the existing local upstream Git objects; never resets the checkout.
Special patches are appended in dependency order after the filename-sorted set.
"""
from pathlib import Path
import argparse, json, os, subprocess, tempfile

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--apply',action='store_true',help='Upgrade files matching a known patch stage; refuse unrelated edits')
args=parser.parse_args()

root=Path(__file__).resolve().parents[1]
upstream=root/'third_party/pcrecomp'
pin=(root/'evidence/pcrecomp-commit.txt').read_text().strip()
patches=sorted((root/'patches').glob('*.patch'))
owner=root/'patches/pcrecomp-owner-reads.patch'
patches.remove(owner)
hidden=root/'patches/pcrecomp-windows-hidden-benchmark.patch'
patches.remove(hidden)
# Beta2 additions depend on the complete Beta1 portable/Windows stack.
beta2_names=['pcrecomp-window-access.patch','pcrecomp-z-i686-memory.patch','pcrecomp-z-i686-x87.patch','pcrecomp-zz-pinned-reads.patch','pcrecomp-zz-register-locals.patch']
beta2=[root/'patches'/name for name in beta2_names]
patches=[p for p in patches if p not in beta2]
last=root/'patches/pcrecomp-backedge-yield.patch'
patches.remove(last);patches.append(last)
memory=root/'patches/pcrecomp-windows-guest-memory.patch'
patches.remove(memory);patches.append(memory)
phase1c=root/'patches/pcrecomp-windows-kernel32-pe-loader.patch'
if phase1c in patches:patches.remove(phase1c)
patches.append(phase1c) if phase1c.exists() else None
phase1d=root/'patches/pcrecomp-windows-hle-host.patch'
if phase1d in patches:patches.remove(phase1d)
patches.append(phase1d) if phase1d.exists() else None
phase1e=root/'patches/pcrecomp-windows-kernel32-host-services.patch'
if phase1e in patches:patches.remove(phase1e)
patches.append(phase1e) if phase1e.exists() else None
phase1f=root/'patches/pcrecomp-windows-hle-path-layer.patch'
if phase1f in patches:patches.remove(phase1f)
patches.append(phase1f) if phase1f.exists() else None
phase1fr1=root/'patches/pcrecomp-windows-root-anchored-file-io.patch'
if phase1fr1 in patches:patches.remove(phase1fr1)
patches.append(phase1fr1) if phase1fr1.exists() else None
phase1fr2=root/'patches/pcrecomp-windows-file-io-r2.patch'
if phase1fr2 in patches:patches.remove(phase1fr2)
patches.append(phase1fr2) if phase1fr2.exists() else None
phase1g1=root/'patches/pcrecomp-windows-production-compile-closure.patch'
if phase1g1 in patches:patches.remove(phase1g1)
patches.append(phase1g1) if phase1g1.exists() else None
phase1g4c=root/'patches/pcrecomp-windows-guest-file-type.patch'
if phase1g4c in patches:patches.remove(phase1g4c)
patches.append(phase1g4c) if phase1g4c.exists() else None
phase1g4c_module=root/'patches/pcrecomp-windows-guest-module-filename.patch'
if phase1g4c_module in patches:patches.remove(phase1g4c_module)
patches.append(phase1g4c_module) if phase1g4c_module.exists() else None
phase1g4c_api=root/'patches/pcrecomp-windows-filesystem-joystick-closure.patch'
if phase1g4c_api in patches:patches.remove(phase1g4c_api)
patches.append(phase1g4c_api) if phase1g4c_api.exists() else None
phase1g5=root/'patches/pcrecomp-windows-first-guest-runtime.patch'
if phase1g5 in patches:patches.remove(phase1g5)
patches.append(phase1g5) if phase1g5.exists() else None
phase1g6=root/'patches/pcrecomp-windows-runtime-stall-diagnostics.patch'
if phase1g6 in patches:patches.remove(phase1g6)
patches.append(phase1g6) if phase1g6.exists() else None
read_cache=root/'patches/pcrecomp-windows-readable-region-cache.patch'
if read_cache in patches:patches.remove(read_cache)
patches.append(read_cache) if read_cache.exists() else None
save_time=root/'patches/pcrecomp-windows-save-local-time.patch'
if save_time in patches:patches.remove(save_time)
patches.append(save_time) if save_time.exists() else None
api_closure=root/'patches/pcrecomp-windows-move-environment.patch'
if api_closure in patches:patches.remove(api_closure)
patches.append(api_closure) if api_closure.exists() else None
patches.extend(beta2)
patches.append(owner)
patches.append(hidden)
paths=set()
for patch in patches:
    for line in patch.read_text().splitlines():
        if line.startswith(('--- a/','+++ b/')):paths.add(line[6:])
verification_tmp=root/'local/patch-verifier-temp'
verification_tmp.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='patch-replay-',dir=verification_tmp) as directory:
    target=Path(directory)
    subprocess.run(['git','init','-q',directory],check=True)
    for name in sorted(paths):
        old=subprocess.run(['git','-C',str(upstream),'show',pin+':'+name],capture_output=True)
        if old.returncode:
            # A file introduced by a patch has no object in the pristine tree.
            if not any('--- /dev/null\n+++ b/'+name+'\n' in p.read_text() for p in patches):
                raise RuntimeError(old.stderr.decode())
            continue
        path=target/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(old.stdout)
    def contents(base,name):
        path=base/name
        return path.read_bytes() if path.exists() else None
    def canonical(data):
        # Git's core.autocrlf can check out these C/header/Python sources with
        # CRLF on Windows. Patch output and upstream blobs are LF; line-ending
        # conversion alone must not make a pristine file look like user edits.
        return data.replace(b'\r\n',b'\n') if data is not None else None
    stages={name:{contents(target,name)} for name in paths}
    for patch in patches:
        command=['git','-C',directory,'apply']
        # These patches use zero-context hunks so the patch files themselves
        # have no whitespace-only context lines under git diff --check.
        if patch in (memory,phase1d,phase1e,phase1f,phase1fr1,phase1fr2,phase1g1,phase1g4c,phase1g4c_module,phase1g4c_api,phase1g5,phase1g6,read_cache,save_time,api_closure,hidden):command.append('--unidiff-zero')
        # A Windows checkout may convert patch files to CRLF too. Apply their
        # canonical bytes to the pristine LF Git blobs without editing either.
        data=patch.read_bytes().replace(b'\r\n',b'\n')
        subprocess.run(command+['--check','-'],input=data,check=True)
        subprocess.run(command+['-'],input=data,check=True)
        for name in paths:stages[name].add(contents(target,name))
    mismatches=[name for name in sorted(paths) if canonical(contents(target,name))!=canonical(contents(upstream,name))]
    if args.apply:
        unknown=[name for name in mismatches if canonical(contents(upstream,name)) not in {canonical(stage) for stage in stages[name]}]
        if unknown:raise RuntimeError('Refusing to overwrite unrecognized local edits: '+', '.join(unknown))
        # Validate every file before changing any of them. Atomic replacement
        # preserves unrelated checkout files and existing executable modes.
        for name in mismatches:
            data=contents(target,name);path=upstream/name
            if data is None:raise RuntimeError('Deletion patches require manual handling: '+name)
        for name in mismatches:
            path=upstream/name;path.parent.mkdir(parents=True,exist_ok=True)
            mode=path.stat().st_mode&0o777 if path.exists() else 0o644
            with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as stream:
                temporary=Path(stream.name);stream.write(contents(target,name))
            os.chmod(temporary,mode);os.replace(temporary,path)
    elif mismatches:raise RuntimeError('Patched tree differs from tested working tree: '+', '.join(mismatches))
print(json.dumps({'pin':pin,'patches':[p.name for p in patches],'files':len(paths),'updated':len(mismatches) if args.apply else 0,'passed':True},indent=2))
