#!/usr/bin/env python3
"""Launch G-Police: Recommissioned with the native port's saved progress.

This opens a visible window and uses normal system audio by default. Automated
background testing uses probe_native.py or probe_wayland.py instead.
"""
from pathlib import Path
import argparse
import contextlib
import datetime
import fcntl
import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

ROOT=Path(__file__).resolve().parents[1]
SNAPSHOT_SHA256='26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64'
MUSIC=('MENU','NUMISUC','NUFAIL','SPACE','M1PAT','FIGHT','M1COM','WARPAT','STEALTH','STELTH2')


def timestamp():return datetime.datetime.now(datetime.timezone.utc).isoformat()


def save_report(output,report):
    temporary=output/'result.json.tmp'
    temporary.write_text(json.dumps(report,indent=2)+'\n')
    temporary.replace(output/'result.json')


def termination(returncode):
    if returncode is None:return {'kind':'not_started'}
    if returncode<0:
        number=-returncode
        try:name=signal.Signals(number).name
        except ValueError:name='UNKNOWN'
        return {'kind':'signal','number':number,'name':name}
    return {'kind':'exit','code':returncode}


def failure_summary(report,output):
    """Keep the useful original fatal diagnostic, without loading a large log."""
    reason=report.get('error')
    try:
        with (output/'run.log').open('rb') as log:
            log.seek(0,os.SEEK_END);log.seek(max(0,log.tell()-16384))
            lines=log.read(16384).decode('utf-8','replace').splitlines()
        fatal=[line for line in lines if re.search(r'(?:ICALL:|ITAIL:|FATAL:|UNIMPLEMENTED|Assertion .*failed|\[native-render\].*(?:no legacy fallback|refusing legacy graphics fallback))',line)]
        if fatal:reason=fatal[-1][:500]
    except OSError:pass
    context=[]
    try:
        # Bounded native report; never search arbitrary filesystem content.
        with (output/'crash.txt').open('r') as crash:
            detail=crash.read(16384)
        transitions=[line for line in detail.splitlines() if 'transition=' in line]
        if transitions:context.append(transitions[-1][:300])
        resources=[line for line in detail.splitlines() if line.startswith('fatal engine=')]
        if resources:context.append(resources[-1][:700])
    except OSError:pass
    end=report['termination'];status=end.get('name',str(end.get('code','startup error')))
    return ('G-Police: Recommissioned stopped unexpectedly ('+status+').\n\n'+
            ((reason+'\n\n') if reason else '')+
            (('\n'.join(context)+'\n\n') if context else '')+
            ('Crash details and the complete game log were saved here:\n' if (output/'run.log').exists() else 'Startup diagnostic details were saved here:\n')+str(output)+
            '\n\nBuild: '+report.get('binary_sha256','not started')+'\n')


def show_failure(message,output=None):
    """Persisted evidence comes first; the ordinary desktop gets a visible error."""
    print(message,file=sys.stderr,flush=True)
    if not (os.environ.get('DISPLAY') or os.environ.get('WAYLAND_DISPLAY')):
        return {'shown':False,'reason':'no desktop display'}
    zenity=shutil.which('zenity');notify=shutil.which('notify-send')
    command=([zenity,'--error','--no-markup','--window-icon='+str(ROOT/'assets/icons/gpolice-recomp.png'),'--title=G-Police: Recommissioned stopped','--width=620','--text='+message]
             if zenity else [notify,'--urgency=critical','--icon='+str(ROOT/'assets/icons/gpolice-recomp.png'),'--app-name=G-Police: Recommissioned','G-Police: Recommissioned stopped',message] if notify else None)
    if command is None:return {'shown':False,'reason':'no desktop notification program'}
    try:
        with ((output/'notification.log').open('a') if output else open(os.devnull,'w')) as log:
            process=subprocess.Popen(command,stdin=subprocess.DEVNULL,stdout=log,stderr=log,start_new_session=True)
        return {'requested':True,'method':Path(command[0]).name,'pid':process.pid}
    except OSError as error:return {'shown':False,'reason':str(error)}


def crash_log_excerpt(path):
    """Read the last game messages before the bounded native report."""
    with path.open('rb') as stream:
        stream.seek(0,os.SEEK_END)
        stream.seek(max(0,stream.tell()-32768))
        tail=stream.read(32768)
    for marker in (b'\n[gpolice-crash-v1]',b'[gpolice-exit] status='):
        tail=tail.split(marker,1)[0]
    return tail.rstrip()[-2048:].decode('utf-8','replace')


def run_game(command,env,output,report):
    """Pin the ELF identity, preserve diagnostics, and reap only this child."""
    game=None
    with open(command[0],'rb') as binary, (output/'run.log').open('x') as log, (output/'crash.txt').open('x') as crash:
        os.chmod(output/'run.log',0o600);os.chmod(output/'crash.txt',0o600)
        digest=hashlib.sha256()
        while chunk:=binary.read(1024*1024):digest.update(chunk)
        info=os.fstat(binary.fileno())
        report.update(binary_sha256=digest.hexdigest(),binary_device=info.st_dev,binary_inode=info.st_ino,
                      status='starting',started_at_utc=timestamp())
        save_report(output,report)
        child_env=dict(env,GP_BUILD_SHA256=report['binary_sha256'],GP_CRASH_FD=str(crash.fileno()))
        log.write('[launcher] build_sha256='+report['binary_sha256']+'\n')
        log.write('[launcher] started_at_utc='+report['started_at_utc']+'\n');log.flush()
        start=time.monotonic()
        # The game runs in its own session, so a signal that ends this launcher
        # (timeout, a closed terminal) would not reach it. Turn SIGTERM and SIGHUP
        # into an interruption so the cleanup below stops the game's process group.
        def interrupted_by(signum,frame):
            report['signal']=signal.Signals(signum).name
            raise KeyboardInterrupt
        for stop in (signal.SIGTERM,signal.SIGHUP):signal.signal(stop,interrupted_by)
        try:
            game=subprocess.Popen(command,executable=f'/proc/self/fd/{binary.fileno()}',pass_fds=(binary.fileno(),crash.fileno()),env=child_env,
                                  stdout=log,stderr=log,start_new_session=True)
            report.update(pid=game.pid,status='running');save_report(output,report)
            report['returncode']=game.wait()
        except KeyboardInterrupt:
            report['interrupted']=True
            raise
        finally:
            if game is not None and game.poll() is None:
                with contextlib.suppress(ProcessLookupError):os.killpg(game.pid,signal.SIGTERM)
                try:game.wait(3)
                except subprocess.TimeoutExpired:
                    with contextlib.suppress(ProcessLookupError):os.killpg(game.pid,signal.SIGKILL)
                    game.wait()
            if game is not None:report['returncode']=game.returncode
            report['elapsed_seconds']=time.monotonic()-start
            report['termination']=termination(report.get('returncode'))
            report['finished_at_utc']=timestamp()
            report['status']='interrupted' if report.get('interrupted') else 'exited' if report.get('returncode')==0 else 'failed'
            if report['status']=='failed':
                excerpt=crash_log_excerpt(output/'run.log')
                supplement=('[launcher] termination='+json.dumps(report['termination'])+' build_sha256='+report['binary_sha256']+
                            '\n[preceding game log]\n'+excerpt+'\n[end preceding game log]\n')
                crash.write(supplement)
                log.write(supplement)
            log.write('[launcher] termination='+json.dumps(report['termination'])+'\n');log.flush()
            save_report(output,report)
    return report['returncode']


def preflight(snapshot,data,saves,binary):
    snapshot=snapshot.resolve(strict=True);data=data.resolve(strict=True)
    saves=saves.resolve();binary=binary.resolve(strict=True)
    if not snapshot.is_file() or hashlib.sha256(snapshot.read_bytes()).hexdigest()!=SNAPSHOT_SHA256:
        raise ValueError('Prepared state does not match the supported OEM v1.19.2 input')
    if not data.is_dir():raise ValueError('Game-data path must be a directory')
    if data==saves or data in saves.parents or saves in data.parents:
        raise ValueError('Save directory and original assets must be separate, without nesting')
    if saves.exists() and not saves.is_dir():raise ValueError('Save path must be a directory')
    names={p.name.upper() for p in data.iterdir() if p.is_file()}
    required={'RES.RDA','RES.RDR','RES.RDT','RES.RDX','DISK1.RDT','DISK2.RDT','INTA.MPG','CAM1A.MPG'}|{n+'.DA' for n in MUSIC}
    missing=sorted(required-names)
    if missing:raise ValueError('Missing original assets: '+', '.join(missing))
    if not binary.is_file() or not os.access(binary,os.X_OK):raise ValueError('Native build is not executable')
    return {'snapshot':str(snapshot),'snapshot_sha256':SNAPSHOT_SHA256,'data':str(data),
            'saves':str(saves),'binary':str(binary),'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest()}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--snapshot',type=Path,default=ROOT/'local/original-v2.gpn')
    parser.add_argument('--data',type=Path,help="Use an explicit game-data directory instead of the installed campaign")
    parser.add_argument('--saves',type=Path,default=ROOT/'local/play-saves')
    parser.add_argument('--video',choices=['auto','wayland','x11'],default='auto')
    parser.add_argument('--audio',choices=['system','isolated'],default='system')
    parser.add_argument('--skip-startup',action='store_true',help='Send the original startup Play button command')
    parser.add_argument('--setup',action='store_true',help='Show the original setup dialog even when the INI skips it')
    parser.add_argument('--config',type=Path,help='Native INI; defaults to GPoliceNative.ini beside the executable')
    parser.add_argument('--controls',type=Path,default=ROOT/'config/mod-controls.json',help='Saved mod controls imported once per native save directory')
    parser.add_argument('--check',action='store_true',help='Validate inputs and print paths without launching or creating saves')
    parser.add_argument('--notification',choices=['auto','none'],default='auto',help='Show a desktop error on failure; none is for private automated tests')
    parser.add_argument('--32', dest='bits32', action='store_true', help='use the separate build32 executable')
    parser.add_argument('--legacy', action='store_true', help='use a separate GPoliceLegacy.ini for OpenGL 1.4 hardware')
    args=parser.parse_args()
    # An optional application-local i386 bundle belongs to the 32-bit player only.
    if args.bits32:
        libraries = ROOT / "build32/local-libs/lib/i386-linux-gnu"
        if libraries.is_dir():
            previous = os.environ.get("LD_LIBRARY_PATH")
            os.environ["LD_LIBRARY_PATH"] = str(libraries) + (os.pathsep + previous if previous else "")
    if args.data is None:
        args.data = ROOT / 'local/data-view-v2'
        maps = Path(os.environ.get('GP1_CAMPAIGN_MAPS', ROOT / 'maps'))
        if (maps / '.current').is_dir():
            # Remain pinned while the child reads and streams this campaign.
            readers = (maps / '.readers').open('rb')
            fcntl.flock(readers, fcntl.LOCK_SH)
            native = (maps / '.current').resolve(strict=True) / '.native/data'
            if native.is_dir():
                args.data = native
    try:report=preflight(args.snapshot,args.data,args.saves,ROOT/('build32/gpolice-native' if args.bits32 else 'build/gpolice-native'))
    except (OSError,ValueError) as error:
        if not args.check and args.notification=='auto':show_failure('G-Police: Recommissioned could not start.\n\n'+str(error))
        parser.error(str(error))
    profile='GPoliceLegacy.ini' if args.legacy else 'GPoliceNative.ini'
    config=(args.config or ROOT/'build'/profile).resolve()
    if not config.exists() and args.config:parser.error('Native configuration does not exist: '+str(config))
    report.update(video=args.video,audio=args.audio,check_only=args.check,config=str(config))
    if config.exists():
        checked=subprocess.run([report['binary'],'--check-config',str(config)],capture_output=True,text=True)
        if checked.returncode:parser.error(checked.stderr.strip() or 'Invalid native configuration')
        report['config_sha256']=hashlib.sha256(config.read_bytes()).hexdigest()
    if args.check:
        print(json.dumps(report,indent=2));return 0
    runs=Path(os.environ.get('GP_RUN_DIR') or ROOT/'local/play-runs').resolve()
    runs.mkdir(parents=True,exist_ok=True)
    output=Path(tempfile.mkdtemp(prefix=time.strftime('%Y%m%d-%H%M%S-'),dir=runs))
    report.update(run_directory=str(output),created_at_utc=timestamp(),status='preparing',returncode=None,
                  log_files={name:str(output/name) for name in ('run.log','crash.txt','crash-summary.txt')})
    save_report(output,report)
    audio=None;exit_code=1
    try:
        Path(report['saves']).mkdir(parents=True,exist_ok=True)
        if not config.exists():
            try:
                config.parent.mkdir(parents=True,exist_ok=True)
                with config.open('xb') as stream:stream.write((ROOT/'config'/profile).read_bytes())
            except FileExistsError:pass # A simultaneous launch already installed it.
        report['config_sha256']=hashlib.sha256(config.read_bytes()).hexdigest()
        if args.controls.exists():
            from import_mod_controls import install
            report['controls_import']=install(args.controls,Path(report['data']),Path(report['saves']))
        from import_mod_settings import install as install_settings
        report['settings_import']=install_settings(ROOT/'config/mod-settings.json',Path(report['saves']))
        env=os.environ.copy()
        if args.audio=='isolated':
            from private_audio import PrivateAudio
            pending=PrivateAudio(output/'audio');pending.__enter__();audio=pending;env=audio.env
        for key in ('GP_HEADLESS','GP_AUTOPLAY','GP_SETUP','GP_NATIVE_CONFIG','GP_NATIVE_RENDER_DIAGNOSTIC','GP_TRACE','HLE_MSGTRACE','HLE_FILETRACE'):
            env.pop(key,None)
        if args.skip_startup and not args.setup:env['GP_AUTOPLAY']='1'
        # [Diagnostics] AttractLog writes beside run.log (docs/ATTRACT-DEMOS.md#diagnostic-log).
        env['GP_ATTRACT_LOG_DIR']=str(output)
        if args.setup:env['GP_SETUP']='1'
        if args.video=='auto':env.pop('SDL_VIDEODRIVER',None)
        else:env['SDL_VIDEODRIVER']=args.video
        env.pop('SDL_RENDER_DRIVER',None)
        if audio:env['SDL_AUDIODRIVER']='pulseaudio'
        else:env.pop('SDL_AUDIODRIVER',None)
        print('Launching G-Police: Recommissioned. Private saves:',report['saves'],flush=True)
        print('Log:',output/'run.log',flush=True)
        code=run_game([report[k] for k in ('binary','snapshot','data','saves','config')],env,output,report)
        exit_code=code if code>=0 else 128-code
    except KeyboardInterrupt:
        report.update(interrupted=True,status='interrupted');exit_code=130
    except Exception as error:
        report.update(error=str(error),error_type=type(error).__name__,status='failed')
    finally:
        if audio:
            try:audio.__exit__(None,None,None);report['audio_summary']=audio.summary
            except Exception as error:
                report.update(cleanup_error=str(error),status='failed');exit_code=exit_code or 1
        report['termination']=termination(report.get('returncode'))
        report['finished_at_utc']=timestamp()
        save_report(output,report)
        if exit_code and not report.get('interrupted'):
            message=failure_summary(report,output)
            (output/'crash-summary.txt').write_text(message)
            report['notification']=show_failure(message,output) if args.notification=='auto' else {'shown':False,'reason':'disabled for test'}
            save_report(output,report)
    return exit_code


if __name__=='__main__':sys.exit(main())
