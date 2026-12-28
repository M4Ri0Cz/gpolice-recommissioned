"""Decode original PAL intro/outro STR streams into a private streaming cache."""
import hashlib,json,os,struct,subprocess,tempfile
from pathlib import Path
from import_lock import lock_exclusive
from disc_assets import ROOT
from pal_disc import data_track,form1_data,checked_member,BOOT_NAME,BOOT_SIZE,BOOT_HASH
from presentation_assets import ffmpeg_executable, iso_files


def prepare_video(cue,cache,number):
    names={0:'INTA.STR',9:'OUTA.STR',10:'PSYGLOGO.STR',11:'DOLBYS.STR',12:'LOGO.STR'}
    dimensions={0:(320,192),9:(320,192),10:(320,208),11:(320,192),12:(240,240)}
    name=names[number]
    track=data_track(cue).resolve();stat=track.stat()
    signature=hashlib.sha256(f'{track}:{stat.st_size}:{stat.st_mtime_ns}:{name}'.encode())
    for file in (Path(__file__),ROOT/'pal_disc.py'):
        signature.update(file.read_bytes())
    cache.mkdir(parents=True,exist_ok=True);dest=cache/signature.hexdigest()[:20]
    with (cache/'import.lock').open('a') as lock:
        lock_exclusive(lock)
        if dest.is_dir():return dest
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            stage=Path(tmp)/'movie';stage.mkdir()
            rawpath=Path(tmp)/'source.str'
            with track.open('rb') as disc:
                volume=form1_data(disc,16,2048)
                root=form1_data(disc,struct.unpack_from('<I',volume,158)[0],struct.unpack_from('<I',volume,166)[0])
                files=dict(iso_files(disc,root))
                checked_member(disc,files,BOOT_NAME,BOOT_SIZE,BOOT_HASH)
                lba,size=files[name]
                expected=(size+2047)//2048*2352
                disc.seek(lba*2352);raw=disc.read(expected)
            if len(raw)!=expected:raise ValueError('Incomplete original STR extent')
            rawpath.write_bytes(raw)
            frames={};audio=0
            for start in range(0,len(raw),2352):
                sector=raw[start:start+2352]
                if sector[16:20]!=sector[20:24]:raise ValueError('Invalid STR sector header')
                if sector[18]&4:
                    if sector[19]!=1:raise ValueError('Unexpected PAL STR audio coding')
                    audio+=2016
                elif sector[24:28]==b'\x60\x01\x01\x80':
                    chunk,chunks,index=struct.unpack_from('<HHI',sector,28)
                    width,height=struct.unpack_from('<HH',sector,40)
                    if (width,height)!=dimensions[number]:raise ValueError('Unexpected PAL STR dimensions')
                    count,seen=frames.setdefault(index,(chunks,set()))
                    if count!=chunks or chunk in seen:raise ValueError('Invalid STR video chunk sequence')
                    seen.add(chunk)
            if not frames or sorted(frames)!=list(range(1,max(frames)+1)) or any(seen!=set(range(n)) for n,seen in frames.values()):
                raise ValueError('Incomplete STR video frames')
            command=[ffmpeg_executable(),'-nostdin','-v','error','-f','psxstr','-i',str(rawpath),
                     '-map','0:v:0','-pix_fmt','rgb24','-f','rawvideo',str(stage/'video.rgb')]
            if audio:
                command+=['-map','0:a:0','-c:a','pcm_s16le','-f','s16le',str(stage/'audio.pcm')]
            result=subprocess.run(command,capture_output=True,text=True)
            width,height=dimensions[number]
            if (stage/'video.rgb').stat().st_size!=len(frames)*width*height*3 or (audio and (stage/'audio.pcm').stat().st_size!=audio*4):
                raise ValueError('Incomplete decoded STR: '+result.stderr[-1000:])
            # FFmpeg's generic STR demuxer advertises15fps. These PAL movies
            # contain25 pictures/second, independently aligned to their XA samples.
            if number in (0,9) and abs(len(frames)/25-audio/37800)>1:
                raise ValueError('PAL video/XA duration mismatch')
            # Original callers supply the playback count, not the number of
            # decodable STR frames (FRONT 5ebc8 startup / 5f238 ending). Intro
            # and ending contain one unused tail frame; Wheelhouse has three.
            # CD sound ends with playback too. Pad short/silent streams and
            # trim surplus XA samples so they cannot hold the last image open.
            shown_frames={0:5641,9:7039,10:230,11:135,12:147}[number]
            if shown_frames>len(frames):raise ValueError('Incomplete original movie')
            with (stage/'video.rgb').open('r+b') as video:video.truncate(shown_frames*width*height*3)
            decoded_audio=audio
            audio=shown_frames*37800//25
            with (stage/'audio.pcm').open('a+b') as sound:sound.truncate(audio*4)
            (stage/'video.txt').write_text(f'{width} {height} 25 {shown_frames} 37800 {audio}\n')
            (stage/'source.json').write_text(json.dumps(dict(disc='SCES-01625',file=name,raw_sha256=hashlib.sha256(raw).hexdigest(),
                frames=len(frames),displayed_frames=shown_frames,decoded_audio_frames=decoded_audio,
                audio_frames=audio,decoder_returncode=result.returncode),indent=2)+'\n')
            stage.rename(dest)
    return dest


def prepare_boot_videos(cue,cache):
    """Original game-owned startup films in observed PAL order (no BIOS)."""
    return [prepare_video(cue,cache,number) for number in (10,11,12,0)]
