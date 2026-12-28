#!/usr/bin/env python3
"""Rehearse the PC mixer integration and optionally verify a private S4 pack."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'scripts'), str(ROOT.parent / 'shared')]
import integrate_audio_remaster as audio
from subtitle_pack import compile_pack, unique_fields


def require(value, reason):
    if not value:
        raise ValueError(reason)


def read(path):
    return json.loads(path.read_text(encoding='utf-8'), object_pairs_hook=unique_fields)


def integration():
    """Undo just the three rate hooks and one load hook on disposable copies."""
    with tempfile.TemporaryDirectory() as work:
        scratch = Path(work)
        checked, original = {}, {}
        for number, count in ((108, 2), (109, 1), (111, 1)):
            name = f'recomp_{number:04d}.c'
            text = (ROOT / 'generated' / name).read_text()
            old = audio.LOAD if number == 111 else audio.RATE
            patched = (old.replace('sub_004A7E6C', 'gp_audio_remaster_load') if number == 111
                       else old.replace('= esi;', '= gp_audio_remaster_rate(esi);'))
            require(text.count(audio.INCLUDE) == 1 and text.count(patched) == count, name)
            checked[name] = text
            original[name] = text.replace(audio.INCLUDE, '').replace(patched, old)
            (scratch / name).write_text(original[name])
        for _ in range(2):
            audio.integrate(scratch)
            require(all((scratch / n).read_text() == t for n, t in checked.items()),
                    'non-reproducible mixer integration')
        for broken in original:
            expected = dict(original)
            old = audio.LOAD if '0111' in broken else audio.RATE
            expected[broken] = expected[broken].replace(old, 'UNRECOGNISED', 1)
            for name, text in expected.items():
                (scratch / name).write_text(text)
            try:
                audio.integrate(scratch)
            except ValueError:
                require(all((scratch / n).read_text() == t for n, t in expected.items()),
                        'partial writes on unrecognised input')
            else:
                raise ValueError(f'accepted a missing hook in {broken}')
    print('Mixer integration reproduces all four hooks twice and rejects three changed inputs')


def verify(directory):
    inventory = read(directory / 'pc.json')
    master = read(directory / 'pack/gp1.en.json')
    binary = (directory / 'pack/gp1.en.gps').read_bytes()
    pilot = read(directory / 'gp1.en.json')
    require(master['game'] == pilot['game'] == 'gp1' and
            master['source'] == pilot['source'] == 'OEM-v1.19.2', 'wrong edition')
    require(compile_pack(master) == binary, 'binary differs from the edited source')
    waves = {str(c['resource']): c for c in inventory['clips'].values() if c['kind'] == 'speech'}
    radio = {k for k, c in waves.items() if c['bank'] == 'RadSpch'}
    routes = read(directory / 'narration/routes.json')
    require(len(waves) == 702 and len(radio) == 630 and set(routes) == waves.keys() - radio,
            'unexpected speech inventory')
    inputs = {r['id']: r for r in inventory['uses']}
    for key, route in routes.items():
        source = inputs[route['route']]
        require(source['script_sha256'] == route['script_sha256'] and
                route['sha256'] == waves[key]['sha256'] and
                source['section'] == route['section'] and
                route['runtime'] == (source['section'] == 5), 'incorrect narration mapping ' + key)
    debriefs = {k for k, route in routes.items() if route['runtime']}
    require(len(debriefs) == 35, 'expected 35 debriefs')
    require({int(r['mission']) for r in routes.values() if r['part'] == 2} == {20, 21},
            'incorrect briefing continuation')
    reviewed = {}
    for kind, keys in [('radio', radio), ('narration', debriefs)]:
        rows = read(directory / kind / 'recordings.json')
        require({r['key'] for r in rows} == keys and len(rows) == len(keys), kind + ' selection')
        for take in rows:
            k = take['key']
            require(take['kind'] == kind and
                    all(take[a] == waves[k][a] for a in ('frames', 'rate', 'sha256')),
                    'incorrect take ' + k)
            reviewed[k] = take
    uses = {}
    for uid, row in inputs.items():
        if row['kind'] == 'control' or row.get('section') == 1 or not row['parts']:
            continue
        uses[uid] = dict(id=uid, parts=[str(inventory['clips'][k]['resource']) for k in row['parts']],
                         sites=row.get('sites', []), script_sha256=row['script_sha256'])
    require(len(uses) == 1136 and sum(len(u['parts']) == 2 for u in uses.values()) == 638,
            'missing or extra speech contexts')
    for tag in ('M12.3', 'M12.6', 'S5.0'):
        require(uses[tag]['parts'] == ['279', '1109'], 'duplicate table entry ' + tag)
    spare = radio - {key for row in uses.values() for key in row['parts']}
    require(len(spare) == 103, 'unexpected number of assets outside messages')
    for key in spare:
        uid = 'RadSpch.asset.' + key
        uses[uid] = dict(id=uid, parts=[key], sites=[], script_sha256=None)
    for old in pilot['recordings']:
        key = old['key']
        if old['kind'] == 'film':
            reviewed[key] = old
        elif key in reviewed:
            require(all(c in reviewed[key]['cues'] for c in old['cues']), 'lost S2 decision ' + key)
    for row in pilot['uses']:
        if row['id'].startswith('pc-film-'):
            uses[row['id']] = row
    require({u['id']: u for u in master['uses']} == uses, 'wrong references or order of parts')
    require({t['key']: t for t in master['recordings']} == reviewed, 'wrong playback selection')
    counts = Counter(t['kind'] for t in reviewed.values() for _ in t['cues'])
    print(len(reviewed), 'takes,', len(uses), 'references,', dict(counts), 'cues')
    print('GPSB SHA-256', hashlib.sha256(binary).hexdigest())


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--private', type=Path, help='private audit directory with inventory and pack')
    args = cli.parse_args()
    integration()
    if args.private:
        verify(args.private)
