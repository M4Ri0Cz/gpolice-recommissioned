"""Import original PAL title, menu text and Database gallery into a private cache.

No original disc-derived data is bundled with source. Artwork is kept in separate
files so native menus need upload only their current image, not all 90 pictures.
menu.txt uses UTF-8 quoted strings compatible with C++ std::quoted; menu.json is
the same catalogue plus source identity for investigation and verification.
"""
import array
import hashlib
import json
import mmap
import os
from pathlib import Path
import struct
import sys
import tempfile

from catalog import FRONT_HASH, briefing_catalog, cstring, word
from frontend_disc import FrontendDisc
from import_lock import lock_exclusive
from pal_disc import BOOT_HASH, BOOT_NAME, BOOT_SIZE, DEFAULT_CUE, checked_member, data_track, form1_data
from presentation_assets import briefing_source, decode_audio, iso_files, read_xa
from remaster_assets import write_pair, AudioPack, INDEX as AUDIO_INDEX
from frontend_assets import export_frontend
from menu_preview_assets import export_menu_previews

# Observed XA distributor banks/channels and the original Database mapping.
# -1 is the ordinary menu background track; 0..7 are Music 1..8.
MENU_TRACKS = {-1:(2,1),0:(1,2),1:(4,2),2:(1,0),3:(4,0),
               4:(2,0),5:(5,0),6:(6,2),7:(5,1),8:(2,2)}
MENU_SOUNDS = {'move':1228,'select':1235,'back':1210}

# These type-9 resource dimensions are established by the retail framebuffer
# comparisons and the earlier private art export. Native loaders validate sizes.
PICTURES = [(4, 7, 96, 48), (17, 18, 512, 336), (17, 19, 64, 16), (17, 20, 64, 16),
            *[(11, rid, 160, 176) for rid in range(12, 17)],
            *[(271, rid, 512, 256) for rid in (272, 273, 274)],
            *[(21, rid, 512, 240) for rid in range(22, 112)]]


def quoted(text):
    # std::quoted only escapes backslash and quote, not JSON's \u notation.
    if any(c in text for c in '\r\n\0'):
        raise ValueError('Unexpected control character in PAL menu text')
    return '"' + text.replace('\\', '\\\\').replace('"', '\\"') + '"'


def mission_loadout(disc, mission):
    """The briefing's weapon-information rows, including newly introduced flags."""
    raw=disc.resource(mission.briefing_group,mission.briefing_id)
    records={word(raw,word(raw,word(raw,4)+4*i)+4):word(raw,word(raw,word(raw,4)+4*i))
             for i in range(word(raw,0))}
    weapons,models=records[6],records[8]
    result=[]
    for row in range(word(raw,weapons)):
        index,new=struct.unpack_from('<HH',raw,weapons+4+row*4)
        model=word(raw,models+row*4)
        if index>=25 or new not in (0,1) or disc.resource_type(mission.briefing_group,model)!=282:
            raise ValueError('Unexpected PAL weapon-review record')
        result.append(dict(row=row,index=index,new=bool(new),model=model))
    craft=word(raw,records[2]+4)
    if disc.resource_type(mission.briefing_group,craft)!=282:
        raise ValueError('Unexpected PAL briefing craft model')
    return dict(category=mission.category,number=mission.number,group=mission.briefing_group,
                resource=mission.briefing_id,craft=craft,weapons=result)


def menu_catalog(disc):
    raw = disc.resource(112, 182)
    labels = [cstring(raw, word(raw, word(raw, word(raw, 4) + i*4) + 4))
              for i in range(word(raw, 0))]
    if len(labels) != 359 or labels[305:309] != ['NEW GAME','LOAD GAME','DATABASE','OPTIONS']:
        raise ValueError('Unexpected PAL menu string table')
    with disc.track.open('rb') as stream:
        front = checked_member(stream, disc.files, 'FRONT.BIN', 255084, FRONT_HASH)
        boot = checked_member(stream, disc.files, BOOT_NAME, BOOT_SIZE, BOOT_HASH)
    boot_base=word(boot,24)-2048
    intermissions=[]
    for i in range(8):
        _,story,selector,mood,_=struct.unpack_from('<I4B',boot,0x800402b0-boot_base+8*i)
        if selector!=43+i or mood!=19+i:raise ValueError('Unexpected PAL campaign intermission')
        intermissions.append(dict(after_story=story+1,movie=i+1,selector=selector,mood=mood))
    credits_raw=disc.resource(1149,1150)
    records={word(credits_raw,word(credits_raw,word(credits_raw,4)+4*i)+4):word(credits_raw,word(credits_raw,word(credits_raw,4)+4*i)) for i in range(word(credits_raw,0))}
    credits=[cstring(credits_raw,word(credits_raw,records[9]+4+i*4)) for i in range(word(credits_raw,records[9]))]
    if len(credits)!=83 or credits[0]!='Credits':raise ValueError('Unexpected PAL credits table')
    passwords = [cstring(front, word(front, 0x23ccc+i*4)-0x8005c20c) for i in range(31)]
    descriptions = word(raw, 8)
    if word(raw, descriptions)-descriptions != 25*4:
        raise ValueError('Unexpected PAL weapon-description table')
    weapons = [dict(index=i,label=labels[i if i<14 else 348+i-14],
                    description=cstring(raw,word(raw,descriptions+4*i))) for i in range(25)]
    routes = briefing_catalog(disc)
    return dict(format=1, disc='European PAL SCES-01625', boot_sha256=BOOT_HASH,
                front_sha256=FRONT_HASH, text_sha256=hashlib.sha256(raw).hexdigest(),
                labels=labels,
                weapons=weapons, credits=credits,
                intermissions=intermissions,
                loadouts=[mission_loadout(disc,m) for m in routes],
                story=[dict(number=m.number,selector=m.selector,label=m.title) for m in routes if m.category=='story'],
                bonus=[dict(number=m.number,selector=m.selector,label=m.title,description=m.database_name) for m in routes if m.category=='bonus'],
                movies=[dict(number=i,selector=(43+i-1 if 1<=i<=8 else -1),label=labels[171] if i==0 else labels[161+i],description=labels[171+i]) for i in range(10)],
                music=[dict(number=i,label=labels[181+i]) for i in range(8)],
                passwords=[dict(index=i,word=value) for i,value in enumerate(passwords)],
                cheat=dict(word='UTOPIA',database_masks=[0x3ff,0xff,0x7fff,*([0x3ffff]*5)]),
                initial_database_masks=[1,0,0,7,0,0,0,0],
                soundtrack=[dict(number=i,bank=bank,channel=channel,path=f'audio/music-{i}.pcm') for i,(bank,channel) in MENU_TRACKS.items()],
                sounds=[dict(name=name,group=1209,resource=rid,path=f'audio/{name}.pcm') for name,rid in MENU_SOUNDS.items()],
                galleries=[[22+18*gallery+i for i in range(18)] for gallery in range(5)],
                pictures=[dict(resource=rid,group=g,width=w,height=h,path=f'menu/{rid}.rgba') for g,rid,w,h in PICTURES])


def resident_rgba(raw, width, height):
    if raw[:2] != bytes((width, height)) or len(raw) != 36 + width * height // 2:
        raise ValueError('Unexpected PAL loading emblem')
    palette = []
    for value in struct.unpack_from('<16H', raw, 4):
        channels = [(value >> shift) & 31 for shift in (0, 5, 10)]
        palette.append(bytes([(c << 3) | (c >> 2) for c in channels] + [255]))
    return b''.join(palette[index] for packed in raw[36:] for index in (packed & 15, packed >> 4))


def prepare_emblem(cue, cache):
    # This small record can be drawn before importing the shared frontend or fonts.
    payload = struct.pack('<HH', 96, 48) + resident_rgba(FrontendDisc(cue).resource(4, 7), 96, 48)
    directory = cache / ('emblem-' + hashlib.sha256(payload).hexdigest()[:20])
    folder = directory / 'menu'
    folder.mkdir(parents=True, exist_ok=True)
    output = folder / '7.rgba'
    if not output.is_file() or output.read_bytes() != payload:
        with tempfile.TemporaryDirectory(dir=folder) as tmp:
            ready = Path(tmp) / '7.rgba'
            ready.write_bytes(payload)
            ready.replace(output)
    return directory


def prepare_pal_caption(cue, menu):
    output = menu / 'menu/5.rgba'
    payload = struct.pack('<HH', 104, 17) + resident_rgba(FrontendDisc(cue).resource(4, 5), 104, 17)
    if not output.is_file() or output.read_bytes() != payload:
        with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
            ready = Path(tmp) / '5.rgba'
            ready.write_bytes(payload)
            ready.replace(output)


def export_menu(disc, directory):
    pack = AudioPack()
    directory = Path(directory)
    folder = directory/'menu'; folder.mkdir(parents=True, exist_ok=True)
    metadata = menu_catalog(disc)
    metadata['previews']=export_menu_previews(disc,directory)
    colours = [bytes((((v & 31)<<3)|((v & 31)>>2), (((v>>5)&31)<<3)|(((v>>5)&31)>>2), (((v>>10)&31)<<3)|(((v>>10)&31)>>2), 255)) for v in range(65536)]
    for pic in metadata['pictures']:
        raw=disc.resource(pic['group'], pic['resource'])
        if pic['resource']==7:
            # Type6 boot emblem: byte dimensions, two padding bytes, 16 BGR555
            # colours and low-nibble-first packed pixels. It is not a type9 image.
            rgba=resident_rgba(raw, 96, 48)
        else:
            if len(raw) != pic['width']*pic['height']*2:
                raise ValueError(f"Unexpected PAL picture dimensions: {pic['resource']}")
            pixels=array.array('H');pixels.frombytes(raw)
            if sys.byteorder!='little':pixels.byteswap()
            rgba=b''.join(colours[v] for v in pixels)
            # Press START is overlaid on the title; its unused black pixels are clear.
            if pic['resource'] in (19,20):
                rgba=b''.join(b'\0\0\0\0' if v==0 else colours[v] for v in pixels)
        (directory/pic['path']).write_bytes(struct.pack('<HH',pic['width'],pic['height'])+rgba)
        pic['raw_sha256']=hashlib.sha256(raw).hexdigest()
    sounddir=directory/'audio';sounddir.mkdir()
    for item in metadata['sounds']:
        raw=disc.resource(item['group'],item['resource'])
        nbytes,rate=struct.unpack_from('>II',raw,12)
        if raw[:4]!=b'VAGp' or nbytes+48!=len(raw):raise ValueError('Invalid menu VAG')
        original=decode_audio(raw,'vag',rate,1,nbytes//16*28)
        write_pair(directory/item['path'], original, pack.effect(raw,original))
        item['raw_sha256']=hashlib.sha256(raw).hexdigest()
    with disc.track.open('rb') as stream,mmap.mmap(stream.fileno(),0,access=mmap.ACCESS_READ) as track:
        volume=form1_data(stream,16,2048)
        entries=form1_data(stream,word(volume,158),word(volume,166))
        files=dict(iso_files(stream,entries))
        briefs = directory / 'briefings'
        briefs.mkdir()
        for mission in briefing_catalog(disc):
            prefix = briefs / f'{mission.category}-{mission.number}'
            prefix.with_suffix('.txt').write_bytes(mission.briefing(disc).encode('latin1'))
            voice = briefing_source(disc, mission)
            if voice:
                filename, channel = voice
                prefix.with_suffix('.json').write_text(json.dumps([filename, channel, files[filename]]))
        for item in metadata['soundtrack']:
            item['file']=f"MUSICXA/GPMUS{item['bank']:02}.XA"
            pcm=read_xa(track,files[item['file']],item['channel'])
            (directory/item['path']).write_bytes(pcm)
            item['pcm_sha256']=hashlib.sha256(pcm).hexdigest()
    export_frontend(disc,directory)
    lines=['format 1']
    lines += [f'label {i} {quoted(s)}' for i,s in enumerate(metadata['labels'])]
    lines += [f"weapon {x['index']} {quoted(x['label'])} {quoted(x['description'])}" for x in metadata['weapons']]
    lines += [f"intermission {x['after_story']} {x['movie']} {x['mood']}" for x in metadata['intermissions']]
    for route in metadata['loadouts']:
        lines.append(f"briefing {quoted(route['category'])} {route['number']} {route['group']} {route['craft']}")
        lines += [f"loadout {quoted(route['category'])} {route['number']} {x['row']} {x['index']} {int(x['new'])} {route['group']} {x['model']}"
                  for x in route['weapons']]
    for kind in ['story','bonus','movies']:
        for row in metadata[kind]:
            lines.append(f"{kind.rstrip('s') if kind=='movies' else kind} {row['number']} {row['selector']} {quoted(row['label'])} {quoted(row.get('description',''))}")
    lines += [f"music {x['number']} {quoted(x['label'])}" for x in metadata['music']]
    lines += [f"password {x['index']} {quoted(x['word'])}" for x in metadata['passwords']]
    lines += [f'credit {i} {quoted(line)}' for i,line in enumerate(metadata['credits'])]
    lines += [f'gallery {g} {i} {rid}' for g,items in enumerate(metadata['galleries']) for i,rid in enumerate(items)]
    lines += [f"picture {x['resource']} {x['width']} {x['height']} {quoted(x['path'])}" for x in metadata['pictures']]
    lines += [f"track {x['number']} {quoted(x['path'])}" for x in metadata['soundtrack']]
    lines += [f"sound {quoted(x['name'])} {quoted(x['path'])}" for x in metadata['sounds']]
    (directory/'menu.txt').write_text('\n'.join(lines)+'\n', encoding='utf-8')
    (directory/'menu.json').write_text(json.dumps(metadata,indent=2)+'\n', encoding='utf-8')
    return metadata


def prepare_menu(cue=DEFAULT_CUE, cache=None):
    cue=Path(cue).resolve()
    if cache is None:cache=Path(__file__).resolve().parents[2]/'.local/native-menu'
    cache=Path(cache).resolve();track=data_track(cue).resolve();stat=track.stat()
    signature=hashlib.sha256(f'{track}:{stat.st_size}:{stat.st_mtime_ns}'.encode())
    signature.update(AUDIO_INDEX.read_bytes())
    signature.update(Path(__file__).with_name('remaster_assets.py').read_bytes())
    for source in [Path(__file__),Path(__file__).with_name('catalog.py'),Path(__file__).with_name('frontend_disc.py'),Path(__file__).with_name('frontend_assets.py'),Path(__file__).with_name('menu_preview_assets.py'),Path(__file__).with_name('world_assets.py'),Path(__file__).with_name('disc_assets.py'),Path(__file__).with_name('presentation_assets.py'),Path(__file__).resolve().parents[2]/'pal_disc.py']:
        signature.update(source.read_bytes())
    out=cache/signature.hexdigest()[:20];cache.mkdir(parents=True,exist_ok=True)
    with (cache/'import.lock').open('a') as lock:
        lock_exclusive(lock)
        if out.is_dir():return out
        disc=FrontendDisc(cue)
        with tempfile.TemporaryDirectory(dir=cache) as temporary:
            stage=Path(temporary)/'menu';stage.mkdir();export_menu(disc,stage);stage.rename(out)
    return out


if __name__=='__main__':
    import argparse
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--cue',type=Path,default=Path(os.environ.get('WOJ_CUE',DEFAULT_CUE)))
    ap.add_argument('--cache',type=Path)
    a=ap.parse_args();print(prepare_menu(a.cue,a.cache))
