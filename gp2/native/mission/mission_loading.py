"""Prepare the selected preflight voice or world in a child of the live SDL player."""
import argparse
import json
import mmap
import os
from pathlib import Path
import signal
import tempfile

from import_lock import lock_exclusive
from disc_assets import ROOT
from campaign_storage import campaign_menu, prepare_world
from pal_disc import DEFAULT_CUE, data_track, validate_native_media
from presentation_assets import read_xa
from remaster_assets import write_pair, AudioPack


def mission_cache():
    location = Path(os.environ.get('WOJ_MISSION_CACHE', ROOT / '.local/native-mission'))
    if not location.is_absolute():
        raise ValueError('WOJ_MISSION_CACHE must be absolute')
    return location


def prepare_voice(cue, menu, kind, number):
    prefix = menu / 'briefings' / f'{kind}-{number}'
    if not prefix.with_suffix('.txt').is_file():
        raise ValueError('Missing briefing text for this route')
    if kind == 'bonus':
        return prefix.with_suffix('.txt')
    voice = prefix.with_suffix('.pcm')
    with prefix.with_suffix('.lock').open('a') as lock:
        lock_exclusive(lock)
        retail = voice.parent / "original" / voice.name
        if not voice.is_file() or not retail.is_file():
            filename, channel, extent = json.loads(prefix.with_suffix('.json').read_text())
            with data_track(cue).open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as track:
                original = read_xa(track, extent, channel)
                pcm = AudioPack().speech(filename, channel, original)
            with tempfile.TemporaryDirectory(dir=voice.parent) as tmp:
                ready = Path(tmp) / 'voice.pcm'
                write_pair(ready, original, pcm)
                retail.parent.mkdir(exist_ok=True)
                (ready.parent/"original"/ready.name).replace(retail)
                ready.replace(voice)
    return voice


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('phase', choices=('catalogue','briefing','world'))
    parser.add_argument('menu', type=Path)
    parser.add_argument('kind', choices=('story','bonus'))
    parser.add_argument('number', type=int)
    args = parser.parse_args()
    if not 1 <= args.number <= (30 if args.kind=='story' else 15):
        parser.error('mission outside the PAL catalogue')
    cue = Path(os.environ.get('WOJ_CUE', DEFAULT_CUE)).resolve()
    if os.name == 'nt':
        validate_native_media(cue)
    def cancel(*_):
        raise SystemExit(130)
    signal.signal(signal.SIGTERM, cancel)
    if args.phase == 'catalogue':
        from menu_assets import prepare_menu, prepare_pal_caption
        from font_assets import prepare_fonts
        out = prepare_menu(cue, args.menu.parent)
        prepare_pal_caption(cue, out)
        prepare_fonts(cue, out)
        out = campaign_menu(out)
    elif args.phase == 'briefing':
        base = args.menu / '.base'
        text = args.menu / 'briefings' / f'{args.kind}-{args.number}.txt'
        if os.name != 'nt' and base.exists() and text.resolve().name == '.campaign-briefing':
            out = text
        else:
            out = prepare_voice(cue, base.resolve() if os.name != 'nt' and base.exists() else args.menu, args.kind, args.number)
    else:
        from font_assets import prepare_fonts
        print('stage 0', flush=True)
        out = prepare_world(cue, mission_cache(), args.kind, args.number,
                      progress=lambda stage: print('stage', stage, flush=True))
        prepare_fonts(cue, out.resolve())
        print('stage 9', flush=True)
    print('ready', out, flush=True)


if __name__ == '__main__':
    try:
        main()
    except (OSError, RuntimeError, ValueError) as error:
        print("error", str(error).replace("\n", " "), flush=True)
        raise SystemExit(1)
