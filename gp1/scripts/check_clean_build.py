#!/usr/bin/env python3
"""Audit or perform an isolated source-clean regeneration and native build.

Default is a read-only plan. --prepare-only creates a new private source/tool
fixture without lifting or compiling. --execute additionally regenerates,
prepares the private snapshot, builds and runs the project's component tests.
The live generated/, build/, framework checkout and game installation are never
modified. This is a same-host source-clean experiment, not a fresh-machine or
cross-toolchain bit-reproducibility claim.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import signal
import stat
import subprocess
import sys
import tempfile
import time

ROOT=Path(__file__).resolve().parents[1]
# Code both games share (17 December 2026). The fixture places it beside the
# copied project, where gp1/CMakeLists.txt and the sources look for ../shared.
SHARED=ROOT.parent/'shared'
EXE_SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
SNAPSHOT_SHA='26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64'
DIRECTORIES=('src','scripts','tests','config','patches','assets')
FILES=('CMakeLists.txt','requirements.txt','evidence/pcrecomp-commit.txt',
       'evidence/renderer-operand-manifest.json')
ENV_REMOVE=('PYTHONPATH','PYTHONHOME','CC','CXX','CFLAGS','CXXFLAGS','CPPFLAGS',
            'LDFLAGS','CPATH','C_INCLUDE_PATH','CPLUS_INCLUDE_PATH','LIBRARY_PATH',
            'CMAKE_PREFIX_PATH','DISPLAY','WAYLAND_DISPLAY','PULSE_SERVER')


def digest(path):
    h=hashlib.sha256()
    with path.open('rb') as stream:
        for part in iter(lambda:stream.read(1024*1024),b''):h.update(part)
    return h.hexdigest()


def entry(path):
    info=path.lstat()
    if stat.S_ISLNK(info.st_mode):return {'link':os.readlink(path)}
    if not stat.S_ISREG(info.st_mode):raise ValueError('Not a regular input: '+str(path))
    return {'bytes':info.st_size,'mode':stat.S_IMODE(info.st_mode),'sha256':digest(path)}


def tree(base):
    result={}
    for directory,dirs,files in os.walk(base,followlinks=False):
        dirs[:]=sorted(d for d in dirs if d not in ('.git','__pycache__'))
        for name in sorted(files+list(dirs)):
            path=Path(directory)/name
            if path.is_dir() and not path.is_symlink():continue
            if path.suffix in ('.pyc','.pyo'):continue
            result[path.relative_to(base).as_posix()]=entry(path)
    return result


def differences(first,second):
    return [name for name in sorted(first.keys()|second.keys()) if first.get(name)!=second.get(name)]


def source_paths(root,extra):
    paths=set(FILES)
    for directory in DIRECTORIES:
        for name in tree(root/directory):paths.add(directory+'/'+name)
    for name in extra:
        relative=Path(name)
        if relative.is_absolute() or '..' in relative.parts:raise ValueError('Extra inputs must stay inside the source tree')
        paths.add(relative.as_posix())
    for name in sorted(paths):
        path=root/name
        if path.is_symlink() or root not in path.resolve().parents:
            raise ValueError('Source inputs must be regular files inside the project: '+name)
        if not path.is_file():raise ValueError('Missing source input: '+name)
    return sorted(paths)


def sources(root,extra):
    return {name:entry(root/name) for name in source_paths(root,extra)}


def write_json(path,value):
    temporary=path.with_suffix(path.suffix+'.tmp')
    temporary.write_text(json.dumps(value,indent=2,sort_keys=True)+'\n')
    os.replace(temporary,path)


def output_path(root,path):
    local=(root/'local').resolve()
    result=path.absolute()
    if result.exists() or result.is_symlink():raise ValueError('Refusing existing output: '+str(result))
    if local not in result.resolve().parents:raise ValueError('Output must be a new directory below this project local/')
    return result


def read_command(command,cwd=None):
    return subprocess.check_output(command,cwd=cwd,text=True,stderr=subprocess.STDOUT).strip()


def requirements(python,path):
    requested={}
    for line in path.read_text().splitlines():
        if not line.strip() or line.startswith('#'):continue
        match=re.fullmatch(r'([A-Za-z0-9_.-]+)==([A-Za-z0-9_.+-]+)',line.strip())
        if not match:raise ValueError('Clean check requires exact Python dependency versions: '+line)
        requested[match[1]]=match[2]
    code='import importlib.metadata,json,sys; print(json.dumps({n:importlib.metadata.version(n) for n in sys.argv[1:]}))'
    installed=json.loads(read_command([str(python),'-c',code,*requested]))
    if installed!=requested:raise ValueError('Python dependencies differ from requirements.txt')
    return installed


def framework_tree(path):
    # Include unrecorded source edits, not just the paths touched by our patches.
    names=read_command(['git','-C',str(path),'ls-files','--cached','--others','--exclude-standard','-z']).split('\0')
    result={}
    for name in sorted(set(names)):
        if not name:continue
        item=entry(path/name) if (path/name).exists() or (path/name).is_symlink() else None
        # Git records executable versus non-executable, not the user's umask
        # or group-write policy. Neither difference changes source contents.
        if item and 'mode' in item:item['mode']=0o755 if item['mode']&0o111 else 0o644
        result[name]=item
    return result


def tool_info(command):
    path=Path(shutil.which(command) or command).resolve()
    lines=read_command([str(path),'--version']).splitlines()
    return {'path':str(path),'sha256':digest(path),'version':lines[0] if lines else None}


def self_test():
    with tempfile.TemporaryDirectory(prefix='gp-clean-check-test-') as temporary:
        root=Path(temporary);(root/'local').mkdir();(root/'src').mkdir()
        p=root/'src/a.c';p.write_text('first\n');before=tree(root/'src')
        p.write_text('second\n');assert differences(before,tree(root/'src'))==['a.c']
        assert output_path(root,root/'local/new')==root/'local/new'
        for bad in (root/'src',root/'elsewhere'):
            try:output_path(root,bad)
            except ValueError:pass
            else:raise AssertionError('Unsafe/existing output accepted')
        (root/'local/outside').symlink_to(root/'src',target_is_directory=True)
        try:output_path(root,root/'local/outside/new')
        except ValueError:pass
        else:raise AssertionError('Symlink escape accepted')
        (root/'src/link').symlink_to('a.c')
        assert tree(root/'src')['link']=={'link':'a.c'}
        assert differences({'old':{}},{'new':{}})==['new','old']
    print('PASS: manifests detect changes/additions/removals; new output and symlink boundaries enforced')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path)
    parser.add_argument('--output',type=Path)
    modes=parser.add_mutually_exclusive_group()
    modes.add_argument('--prepare-only',action='store_true')
    modes.add_argument('--execute',action='store_true')
    modes.add_argument('--self-test',action='store_true')
    parser.add_argument('--extra-input',action='append',default=[],help='Additional source file relative to the project')
    parser.add_argument('--jobs',type=int,default=2)
    parser.add_argument('--stage-timeout',type=int,default=3600)
    args=parser.parse_args()
    if args.self_test:self_test();return 0
    if not args.exe or not args.output:parser.error('--exe and --output are required')
    if not 1<=args.jobs<=16 or args.stage_timeout<30:parser.error('Use 1..16 jobs and a stage timeout of at least 30 seconds')
    exe=args.exe.resolve();out=output_path(ROOT,args.output)
    if digest(exe)!=EXE_SHA:raise ValueError('Unsupported original executable hash')
    if platform.machine()!='x86_64' or sys.platform!='linux':raise ValueError('The accepted runtime currently requires Linux x86-64')
    before=sources(ROOT,args.extra_input);shared_before=tree(SHARED)
    upstream=ROOT/'third_party/pcrecomp';pin=(ROOT/'evidence/pcrecomp-commit.txt').read_text().strip()
    if read_command(['git','-C',str(upstream),'rev-parse','HEAD'])!=pin:raise ValueError('Live framework HEAD is not the pinned commit')
    python=ROOT/'.venv/bin/python';python_packages=requirements(python,ROOT/'requirements.txt')
    debs=[]
    for package in ('libsdl2-dev','libsdl2-ttf-dev'):
        found=sorted((ROOT/'local/debs').glob(package+'_*.deb'))
        if len(found)!=1:raise ValueError('Expected exactly one archived SDK package: '+package)
        name,version,architecture=read_command(['dpkg-deb','-f',str(found[0]),'Package','Version','Architecture']).splitlines()
        metadata=dict(line.split(': ',1) for line in (name,version,architecture))
        if metadata['Package']!=package or metadata['Architecture']!='amd64':raise ValueError('Unexpected SDK archive identity')
        debs.append((found[0],{**entry(found[0]),**metadata}))
    plan={'scope':'Same-host isolated source-clean regeneration/build; no game launch, no fresh-machine or bit-identical ELF claim',
          'mode':'execute' if args.execute else 'prepare-only' if args.prepare_only else 'plan',
          'output':str(out),'original_sha256':EXE_SHA,'framework_pin':pin,
          'source_files':len(before),'shared_files':len(shared_before),'python_packages':python_packages,
          'sdk_archives':{p.name:v for p,v in debs},'jobs':args.jobs,
          'stages':['freeze source/tool inputs','clone pinned framework and replay patches twice','compare complete live framework and SDK',
                    'regenerate from empty generated/','prepare snapshot from original EXE','build from empty build/ and run CTest',
                    'compare regenerated C with accepted source tree','record output identities and source drift']}
    print(json.dumps(plan,indent=2),flush=True)
    if not args.execute and not args.prepare_only:return 0
    out.mkdir(parents=True,exist_ok=False);work=out/'project';work.mkdir();logs=out/'logs';logs.mkdir()
    report={**plan,'status':'preparing','passed':False,'commands':[],'started_unix':time.time()}
    report_path=out/'result.json'
    env=os.environ.copy()
    for key in list(env):
        if key in ENV_REMOVE or key.startswith('GP_'):env.pop(key,None)
    env.update(LC_ALL='C',TZ='UTC',PYTHONHASHSEED='0',PYTHONDONTWRITEBYTECODE='1',
               GP_BUILD_JOBS=str(args.jobs),GP_ORIGINAL_EXE=str(exe),
               SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')

    def run(label,command,cwd=work):
        record={'stage':label,'command':[str(x) for x in command],'cwd':str(cwd),'started_unix':time.time()}
        report['commands'].append(record);report['status']=label;write_json(report_path,report)
        log=logs/(label+'.log');print('Starting '+label,flush=True)
        with log.open('w') as stream:
            process=subprocess.Popen(record['command'],cwd=cwd,env=env,stdout=stream,stderr=subprocess.STDOUT,
                                     stdin=subprocess.DEVNULL,start_new_session=True)
            try:
                while True:
                    try:code=process.wait(timeout=30);break
                    except subprocess.TimeoutExpired:
                        elapsed=time.time()-record['started_unix'];print(f'{label}: {elapsed:.0f}s; log {log}',flush=True)
                        if elapsed>args.stage_timeout:raise TimeoutError(label+' exceeded stage timeout')
            except BaseException:
                if process.poll() is None:
                    os.killpg(process.pid,signal.SIGTERM)
                    try:process.wait(timeout=5)
                    except subprocess.TimeoutExpired:os.killpg(process.pid,signal.SIGKILL);process.wait()
                raise
        record.update(returncode=code,seconds=time.time()-record['started_unix'],log=log.relative_to(out).as_posix())
        write_json(report_path,report)
        if code:raise RuntimeError(f'{label} failed with exit {code}; see {log}')

    try:
        write_json(out/'source-inputs.json',before);write_json(out/'shared-inputs.json',shared_before)
        shutil.copytree(SHARED,out/'shared',symlinks=True,ignore=shutil.ignore_patterns('__pycache__','*.pyc','*.pyo'))
        if differences(shared_before,tree(out/'shared')):raise RuntimeError('Shared copy does not match frozen inputs')
        for name in before:
            target=work/name;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(ROOT/name,target)
        if differences(before,sources(work,args.extra_input)):raise RuntimeError('Source copy does not match frozen inputs')
        if differences(before,sources(ROOT,args.extra_input)):raise RuntimeError('Live source changed during preparation')
        report['source_commit']=read_command(['git','-C',str(ROOT),'rev-parse','HEAD'])
        report['source_status']=read_command(['git','-C',str(ROOT),'status','--short'])
        report['tools']={name:tool_info(name) for name in ('cc','cmake','git','ctest','dpkg-deb')}
        report['tools']['python']=tool_info(str(python))
        for name in ('cc1','as','ld'):
            executable=read_command(['cc','-print-prog-name='+name])
            report['tools'][name]=tool_info(executable)
        report['python_version']=read_command([str(python),'--version'])
        report['system_packages']=read_command(['dpkg-query','-W','-f=${binary:Package}\t${Version}\n',
            'gcc-15','libc6:amd64','libc6-dev:amd64','linux-libc-dev','libsdl2-2.0-0:amd64','libsdl2-ttf-2.0-0:amd64'])
        report['host']=platform.platform()
        # Copy installed tools, never the old generated sources or build outputs.
        python_before=tree(ROOT/'.venv');write_json(out/'python-inputs.json',python_before)
        shutil.copytree(ROOT/'.venv',work/'.venv',symlinks=True,ignore=shutil.ignore_patterns('__pycache__','*.pyc','*.pyo'))
        if differences(python_before,tree(work/'.venv')):raise RuntimeError('Python tool copy differs')
        copied_python=work/'.venv/bin/python'
        prefix=read_command([str(copied_python),'-c','import sys;print(sys.prefix)'])
        if Path(prefix).resolve()!=work/'.venv':raise RuntimeError('Copied Python is using a foreign environment')
        requirements(copied_python,work/'requirements.txt')
        (work/'third_party').mkdir(exist_ok=True)
        run('framework-clone',['git','clone','--no-local','--no-checkout',upstream,work/'third_party/pcrecomp'])
        run('framework-checkout',['git','-C',work/'third_party/pcrecomp','checkout','--detach',pin])
        for label,extra in (('patch-apply',['--apply']),('patch-idempotent',['--apply']),('patch-compare',[])):
            run(label,[copied_python,work/'scripts/verify_patches.py',*extra])
        if json.loads((logs/'patch-idempotent.log').read_text())['updated']:
            raise RuntimeError('Second patch application changed files')
        patched=framework_tree(work/'third_party/pcrecomp');write_json(out/'framework-inputs.json',patched)
        framework_diff=differences(patched,framework_tree(upstream));report['framework_differences']=framework_diff
        if framework_diff:raise RuntimeError('Live framework has unrecorded differences: '+', '.join(framework_diff))
        (work/'local/debs').mkdir(parents=True)
        for index,(path,metadata) in enumerate(debs):
            target=work/'local/debs'/path.name;shutil.copy2(path,target)
            if entry(target)!={k:v for k,v in metadata.items() if k in ('bytes','mode','sha256')}:
                raise RuntimeError('SDK archive changed during copy')
            run('sdk-extract-'+str(index),['dpkg-deb','-x',target,work/'local/sdk'])
        sdk=tree(work/'local/sdk');write_json(out/'sdk-inputs.json',sdk)
        report['sdk_differences']=differences(sdk,tree(ROOT/'local/sdk'))
        if report['sdk_differences']:raise RuntimeError('Existing SDK differs from archived packages')
        report['input_manifest_sha256']=digest(out/'source-inputs.json')
        report['framework_manifest_sha256']=digest(out/'framework-inputs.json')
        report['python_manifest_sha256']=digest(out/'python-inputs.json')
        report['sdk_manifest_sha256']=digest(out/'sdk-inputs.json')
        if differences(before,sources(ROOT,args.extra_input)):
            raise RuntimeError('Live source changed during setup; start a new fixture after edits finish')
        if differences(shared_before,tree(SHARED)):
            raise RuntimeError('Live shared/ changed during setup; start a new fixture after edits finish')
        if args.prepare_only:
            report['status']='prepared';report['preparation_verified']=True;report['passed']=False
            report['limitation']='Generation, compilation and CTest were deliberately not started.'
        else:
            # Refuse a previously populated output even if a future setup edit
            # accidentally starts copying those directories.
            if (work/'generated').exists() or (work/'build').exists():raise RuntimeError('Fixture is not source-clean')
            reference_generated=tree(ROOT/'generated');write_json(out/'reference-generated.json',reference_generated)
            run('lift',['sh',work/'scripts/lift.sh',exe])
            generated=tree(work/'generated');write_json(out/'generated-manifest.json',generated)
            if not generated or 'recomp_funcs.h' not in generated or 'recomp_dispatch.c' not in generated:
                raise RuntimeError('Generation did not produce the expected core files')
            report['generated_differences']=differences(reference_generated,generated)
            if report['generated_differences']:
                raise RuntimeError('Regenerated C differs from the accepted tree; inspect generated_differences before compiling')
            run('prepare-snapshot',[copied_python,work/'scripts/prepare.py',exe,work/'local/original-v2.gpn'])
            report['snapshot_sha256']=digest(work/'local/original-v2.gpn')
            if report['snapshot_sha256']!=SNAPSHOT_SHA:raise RuntimeError('Prepared snapshot differs from accepted corrected state')
            run('build-and-ctest',['sh',work/'scripts/build.sh'])
            run('ctest-inventory',['ctest','--test-dir',work/'build','--show-only=json-v1'])
            inventory=json.loads((logs/'ctest-inventory.log').read_text())
            report['ctest_names']=[row['name'] for row in inventory['tests']]
            if not report['ctest_names']:raise RuntimeError('Build registered no tests')
            shutil.copy2(work/'build/Testing/Temporary/LastTest.log',out/'ctest-last-test.log')
            binary=work/'build/gpolice-native'
            with binary.open('rb') as stream:header=stream.read(20)
            if header[:6]!=b'\x7fELF\x02\x01' or header[18:20]!=b'\x3e\x00':
                raise RuntimeError('Build did not produce a 64-bit little-endian x86 ELF executable')
            report['native_binary']=entry(binary)
            run('native-linked-libraries',['ldd',binary])
            linked={}
            for line in (logs/'native-linked-libraries.log').read_text().splitlines():
                match=re.search(r'(?:=>\s+)?(/\S+)\s+\(',line)
                if match:
                    library=Path(match[1]).resolve();linked[str(library)]=entry(library)
            report['linked_library_files']=linked
            write_json(out/'build-manifest.json',tree(work/'build'))
            write_json(out/'generated-evidence.json',tree(work/'evidence'))
            report['reference_generated_changed']=differences(reference_generated,tree(ROOT/'generated'))
            report['live_source_drift']=differences(before,sources(ROOT,args.extra_input))
            report['isolated_source_drift']=differences(before,sources(work,args.extra_input))
            report['live_framework_drift']=differences(patched,framework_tree(upstream))
            report['isolated_framework_drift']=differences(patched,framework_tree(work/'third_party/pcrecomp'))
            if digest(exe)!=EXE_SHA:raise RuntimeError('Original executable changed during the experiment')
            for name in ('generated_differences','reference_generated_changed','live_source_drift','isolated_source_drift',
                         'live_framework_drift','isolated_framework_drift'):
                if report[name]:raise RuntimeError('Clean build completed but handoff comparison failed: '+name)
            report['status']='passed';report['passed']=True
    except BaseException as error:
        report['status']='interrupted' if isinstance(error,KeyboardInterrupt) else 'failed'
        report['error']=str(error);report['passed']=False
        raise
    finally:
        report['finished_unix']=time.time();report['seconds']=report['finished_unix']-report['started_unix']
        write_json(report_path,report)
        print('Clean-build result: '+str(report_path),flush=True)
    return 0


if __name__=='__main__':
    signal.signal(signal.SIGTERM,lambda *_:(_ for _ in ()).throw(KeyboardInterrupt()))
    try:raise SystemExit(main())
    except (ValueError,RuntimeError,FileNotFoundError,subprocess.CalledProcessError) as error:
        print('Clean-build check: '+str(error),file=sys.stderr);raise SystemExit(1)
