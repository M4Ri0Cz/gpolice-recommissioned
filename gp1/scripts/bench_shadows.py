#!/usr/bin/env python3
"""Logged GP1 vehicle-shadow flights for before/after frame-rate comparisons.

  run      one scripted Mission 1 flight on the hardware GPU, offscreen
  matrix   baseline, candidate, candidate, baseline for each mode and architecture
  summary  per-section frame rates and the candidate change, as JSON and Markdown;
           --after-load re-reads frames.csv and drops every frame before the
           mission start has finished (for flights on the route before 9 December 2026)

Each flight gets a fresh private HOME, XDG tree, empty saves, a private copy of
the tracked INI template and SDL's dummy audio. Video is SDL offscreen with the
NVIDIA EGL vendor, so the real GPU renders at an uncapped rate and no window
opens. The route is pushed through GP_BENCH_INPUT and every presented frame is
written by GP_FRAME_LOG. Nothing reads or writes build/GPoliceNative.ini.
See docs/SHADOW-BATCHING-20261208.md for the method and recorded results.
"""
from pathlib import Path
import argparse, configparser, csv, hashlib, json, os, re, statistics, subprocess, sys, time

ROOT = Path(__file__).resolve().parents[1]
WORKSPACE = ROOT.parent
SNAPSHOT = ROOT / 'local/original-v2.gpn'
DATA = ROOT / 'local/data-view-v2'
I386 = WORKSPACE / '.local/toolchain/sysroot/usr/lib/i386-linux-gnu'
NVIDIA_EGL = '/usr/share/glvnd/egl_vendor.d/10_nvidia.json'
ROUTE = ROOT / 'bench/shadow-mission1.txt'
WORLD_DRAWS = 100    # a game frame with fewer draw calls shows no city (route: until-world 100)
SETTLE_MS = 1000     # the route's until-world hold
LONG_MS = 1000       # a frame this long inside a timed section is a load, not drawing
UNTIMED = ('-', 'boot', 'intro', 'load', 'end')
MODES = {
    'off': {'Shadows.Setting': '0', 'Shadows.SoftnessPixels': '0'},
    'hard': {'Shadows.Setting': '5', 'Shadows.SoftnessPixels': '0'},
    # Soft shadows were retired on 10 December 2026; the hidden flag unlocks the
    # abandoned feather for comparison (docs/SHADOWS.md#retired-soft-shadows).
    'soft': {'Shadows.Setting': '5', 'Shadows.EnableAbandonedSoftShadows': 'true', 'Shadows.SoftnessPixels': '6'},
    # Graphics Setup tiers (docs/SHADOWS.md): Medium, the template's, casts from
    # mission vehicles only; High adds civilian traffic (9 December 2026).
    'medium': {'Shadows.Setting': '3', 'Shadows.SoftnessPixels': '0'},
    'high': {'Shadows.Setting': '4', 'Shadows.SoftnessPixels': '0'},
}


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def private_dir(path):
    path = Path(path).resolve()
    if not path.is_relative_to(ROOT / '.local'):
        raise SystemExit('Private flight output must be inside gp1/.local')
    return path


def write_ini(path, mode, size, extra):
    c = configparser.ConfigParser(interpolation=None)
    c.optionxform = str
    c.read(ROOT / 'config/GPoliceNative.ini')
    width, height = size.split('x')
    opts = {'Display.ResolutionMode': 'fixed', 'Display.Width': width, 'Display.Height': height,
            'Display.Fullscreen': 'false', 'Graphics.VSyncMode': 'off',
            # Blur pinned off: the template defaults to Remastered from 13 December
            # 2026, and flights stay comparable with earlier ones (use --ini to test it).
            'Graphics.BlurMode': 'off',
            'Shadows.DrawDistancePercent': '100', 'Shadows.OpacityPercent': '70',
            'Diagnostics.AttractLog': 'false', **MODES[mode], **extra}
    for key, value in opts.items():
        section, option = key.split('.')
        if section not in c:
            c.add_section(section)
        c[section][option] = value
    with path.open('w') as f:
        c.write(f)
    return opts


def reported_pace(text):
    # Accept the original and revised player diagnostics for baseline comparisons.
    match = re.search(r'^\[bench\] wall-clock pace: (?:each gameplay frame presented )?(\d+) ms\b', text, re.M)
    return int(match.group(1)) if match else 0


def check_pace(record):
    requested = record['environment'].get('GP_BENCH_PACE_MS')
    if not requested:
        return
    try:
        expected = int(requested)
    except ValueError:
        expected = None
    if not record['fixed_step_active'] or not record['pace_ms'] or record['pace_ms'] != expected:
        record['problems'].append(f'player did not confirm STEP and GP_BENCH_PACE_MS={requested}')


def paced(record):
    # Old records only stored the environment. Exclude unconfirmed requests too.
    return bool(record.get('pace_ms') or record.get('environment', {}).get('GP_BENCH_PACE_MS'))


def run(out, binary, bits, mode, label, size, route, parts, extra, timeout, trace=False, profiler=None, step_ms=None,
        cpus=None, game_env=None):
    out = private_dir(out)
    out.mkdir(parents=True, exist_ok=False)
    home = out / 'home'
    for d in (home / 'config', home / 'data', home / 'cache', out / 'saves'):
        d.mkdir(parents=True)
    ini = out / 'GPoliceNative.ini'
    opts = write_ini(ini, mode, size, extra)
    binary = Path(binary).resolve()
    env = {k: v for k, v in os.environ.items()
           if k not in ('DISPLAY', 'WAYLAND_DISPLAY', 'LD_LIBRARY_PATH', 'LD_PRELOAD', 'GP_NATIVE_CONFIG')
           and not k.startswith(('GP_', 'SDL_', '__GL', '__EGL'))}
    env.update(HOME=str(home), XDG_CONFIG_HOME=str(home / 'config'), XDG_DATA_HOME=str(home / 'data'),
               XDG_CACHE_HOME=str(home / 'cache'), SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy',
               __EGL_VENDOR_LIBRARY_FILENAMES=NVIDIA_EGL, __GL_SYNC_TO_VBLANK='0',
               GP_FRAME_LOG=str(out / 'frames.csv'), GP_BENCH_INPUT=str(Path(route).resolve()))
    if trace:
        env['GP_SHADOW_TRACE'] = '1'
    if step_ms:
        # Experimental fixed game-clock step (docs/BENCH-DETERMINISM-20261209.md).
        env['GP_BENCH_STEP_MS'] = str(step_ms)
    if parts:
        env['GP_FRAME_PARTS'] = 'cpu'
    if bits == '32':
        env['LD_LIBRARY_PATH'] = f'{I386}:{I386}/pulseaudio'
    # Developer switches for one flight, for example GP_OWNED_READS=0 to compare
    # a player with and without a rewrite (docs/FRAMERATE-REWRITES.md). Variables
    # this script sets itself cannot be overridden.
    for key, value in (game_env or {}).items():
        if key in env and key.startswith('GP_'):
            raise SystemExit(f'--env cannot override {key}, which the benchmark sets')
        env[key] = value
    if profiler:
        # Private sampling only (never used for FPS figures). ld.so splits
        # LD_PRELOAD at spaces, so the sampler must sit in a space-free path.
        if ' ' in str(profiler):
            raise SystemExit('--profiler path must not contain spaces')
        (out / 'profile').mkdir()
        env.update(LD_PRELOAD=str(profiler), GAP_PROFILE_PATH=str(out / 'profile'))
    cmd = [str(binary), str(SNAPSHOT), str(DATA), str(out / 'saves'), str(ini)]
    if cpus:
        # Keep the game and its driver threads on one set of cores (one L3
        # cache on the workstation's Ryzen); affects only this process.
        cmd = ['taskset', '-c', cpus] + cmd
    record = {'label': label, 'mode': mode, 'bits': bits, 'size': size, 'parts': parts, 'trace': trace, 'profiler': str(profiler or ''),
              'binary': str(binary), 'binary_sha256': sha256(binary), 'snapshot_sha256': sha256(SNAPSHOT),
              'ini_sha256': sha256(ini), 'route': str(Path(route).resolve()), 'route_sha256': sha256(route),
              'options': opts, 'command': cmd,
              'environment': {k: env[k] for k in sorted(env) if k.startswith(('GP_', 'SDL_', '__', 'LD_', 'XDG_', 'HOME'))},
              'started': time.strftime('%Y-%m-%dT%H:%M:%S%z')}
    started = time.monotonic()
    with (out / 'game.log').open('w') as log:
        p = subprocess.Popen(cmd, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            record['returncode'] = p.wait(timeout)
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, 9)
            p.wait()
            record['returncode'] = 'timeout'
    record['seconds'] = round(time.monotonic() - started, 1)
    text = (out / 'game.log').read_text(errors='replace')
    lines = text.splitlines()
    record['renderer'] = next((x for x in lines if '[graphics-context]' in x and 'actual=not-created' not in x), '')
    record['shadow_backend'] = next((x for x in lines if x.startswith('[native-shadow] backend=')), '')
    record['vehicle_shadow_samples'] = [x for x in lines if x.startswith(('[vehicle-shadows]', '[shadow-batch]'))][-40:]
    record['timed_out'] = '[bench] step' in text and 'timed out' in text
    record['step_ms'] = step_ms or 0
    record['cpus'] = cpus or ''
    record['fixed_step_active'] = '[bench] fixed time step:' in text
    record['pace_ms'] = reported_pace(text)
    record['sections'] = summarise_frames(out / 'frames.csv')
    record['problems'] = section_problems(record['sections'])
    check_pace(record)
    record['finished'] = time.strftime('%Y-%m-%dT%H:%M:%S%z')
    (out / 'result.json').write_text(json.dumps(record, indent=2) + '\n')
    timed = [k for k in record['sections'] if k not in UNTIMED]
    ok = record['returncode'] == 0 and not record['timed_out'] and bool(timed) and not record['problems']
    if step_ms and not record['fixed_step_active']:
        print(f'{out.name}: the player ignored GP_BENCH_STEP_MS (built before 9 December 2026?)', flush=True)
        ok = False
    for problem in record['problems']:
        print(f'{out.name}: {problem}', flush=True)
    if mode != 'off' and 'gpu-stencil' not in record['shadow_backend']:
        ok = False
    if paced(record):
        print(out.name, 'ok' if ok else 'FAILED', f"pace={record['pace_ms']} ms (not for timing)", flush=True)
        return ok
    print(out.name, 'ok' if ok else 'FAILED', ' '.join(
        f"{k}={v['fps']:.1f}" for k, v in record['sections'].items() if k in ('city-turn', 'city-ahead', 'ground', 'traffic')),
        flush=True)
    return ok


def percentile(values, q):
    v = sorted(values)
    if not v:
        return 0.0
    i = (len(v) - 1) * q
    lo = int(i)
    hi = min(lo + 1, len(v) - 1)
    return v[lo] + (v[hi] - v[lo]) * (i - lo)


def settled_index(rows):
    """Index of the first game frame after the mission start: the first frame
    at which the world has been drawn for SETTLE_MS after a frame without it,
    as the route's until-no-world and until-world steps wait. None if never."""
    seen_blank, start = False, None
    for i, r in enumerate(rows):
        if float(r['draws']) < WORLD_DRAWS:
            seen_blank, start = True, None
        elif seen_blank:
            start = i if start is None else start
            if float(r['present_ms']) - float(rows[start]['present_ms']) >= SETTLE_MS:
                return i
    return None


def section_problems(sections):
    """The mission start must be over before timing: no timed section may hold
    a load (a frame of LONG_MS or more), and the first timed section must not
    open with frames that draw no city. Later frames without the city are
    ordinary views (the sky, a wall) and are only counted."""
    problems = []
    timed = [name for name in sections if name not in UNTIMED]  # in flight order
    for name in timed:
        if sections[name]['longest_ms'] >= LONG_MS:
            problems.append(f"section {name} has a {sections[name]['longest_ms']:.0f} ms frame (a load)")
    if timed and sections[timed[0]]['leading_without_world']:
        problems.append(f"section {timed[0]} opens with {sections[timed[0]]['leading_without_world']} frames "
                        "that draw no city (the mission start was still running)")
    return problems


def summarise_frames(path, after_load=False):
    if not path.is_file():
        return {}
    rows = [r for r in csv.DictReader(path.open()) if r['phase'] == 'game']
    if after_load:
        start = settled_index(rows)
        rows = rows[start + 1:] if start is not None else []
    sections = {}
    for r in rows:
        sections.setdefault(r['section'], []).append(r)
    result = {}
    for name, rs in sections.items():
        rs = rs[1:]  # the first interval in a section straddles the previous one
        if len(rs) < 10:
            continue
        intervals = [float(r['interval_ms']) for r in rs]
        work = [float(r['work_ms']) for r in rs]
        total = sum(intervals)
        s = {'frames': len(rs), 'fps': 1000 * len(rs) / total, 'mean_ms': total / len(rs),
             'median_ms': statistics.median(intervals), 'p95_ms': percentile(intervals, .95),
             'p99_ms': percentile(intervals, .99), 'work_ms': statistics.fmean(work),
             'draws': statistics.fmean(float(r['draws']) for r in rs),
             'frames_without_world': sum(1 for r in rs if float(r['draws']) < WORLD_DRAWS),
             'leading_without_world': next((i for i, r in enumerate(rs) if float(r['draws']) >= WORLD_DRAWS), len(rs)),
             'longest_ms': max(intervals)}
        if rs[0].get('part_shadows_ms'):
            for part in ('begin', 'bridge', 'draw', 'shadows', 'overlay', 'engine'):
                s[f'part_{part}_ms'] = statistics.fmean(float(r[f'part_{part}_ms']) for r in rs)
        if rs[0].get('shadow_casters'):
            # Stage 3 frame logs: GPU stencil casters and screen-disjoint groups per frame.
            s['casters'] = statistics.fmean(float(r['shadow_casters']) for r in rs)
            s['groups'] = statistics.fmean(float(r['shadow_groups']) for r in rs)
        result[name] = s
    return result


def matrix(a):
    base = private_dir(a.output)
    base.mkdir(parents=True, exist_ok=True)
    order = [('baseline', a.baseline), ('candidate', a.candidate)]
    order = order + order[::-1]
    failures = 0
    for bits in a.bits:
        for mode in a.modes:
            for repeat in range(a.repeats):
                for n, (label, exe) in enumerate(order):
                    exe = Path(exe.replace('{bits}', 'build' if bits == '64' else 'build32'))
                    name = f'{bits}-{mode}-r{repeat + 1}-{n + 1}-{label}'
                    if (base / name / 'result.json').exists():
                        continue
                    game_env = a.baseline_env if label == 'baseline' else a.candidate_env
                    if not run(base / name, exe, bits, mode, label, a.size, a.route, a.parts, {}, a.timeout,
                               step_ms=a.step_ms, cpus=a.cpus, game_env=game_env):
                        failures += 1
    summary(base)
    return failures


def summary(base, after_load=False):
    base = Path(base)
    results = []
    for p in sorted(base.glob('*/result.json')):
        r = json.loads(p.read_text())
        if paced(r):
            print(f'{p.parent.name}: skipping paced flight in throughput summary')
            continue
        if after_load:
            r['sections'] = summarise_frames(p.parent / 'frames.csv', after_load=True)
        results.append(r)
    suffix = '-after-load' if after_load else ''
    table = {}
    for r in results:
        for section, s in r['sections'].items():
            table.setdefault((r['bits'], r['mode'], section, r['label']), []).append(s)
    out = []
    for (bits, mode, section, label), rows in sorted(table.items()):
        out.append({'bits': bits, 'mode': mode, 'section': section, 'label': label, 'flights': len(rows),
                    **{k: statistics.fmean(x[k] for x in rows) for k in rows[0] if isinstance(rows[0][k], float)},
                    'fps_each': [round(x['fps'], 2) for x in rows]})
    builds = sorted({(r['label'], r['bits'], r['binary_sha256']) for r in results})
    problems = {r['label'] + ' ' + Path(r['binary']).name: section_problems(r['sections']) for r in results}
    (base / f'summary{suffix}.json').write_text(json.dumps(
        {'builds': builds, 'after_load': after_load, 'rows': out,
         'problems': {k: v for k, v in problems.items() if v}}, indent=2) + '\n')
    md = ['| Arch | Mode | Section | Baseline FPS | Candidate FPS | Change | Baseline flights | Candidate flights | '
          'Baseline p95 ms | Candidate p95 ms | Baseline shadows ms | Candidate shadows ms | Casters per frame | Groups per frame |',
          '| --- | --- | --- | ---: | ---: | ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |']
    index = {(r['bits'], r['mode'], r['section'], r['label']): r for r in out}
    for bits, mode, section in sorted({(r['bits'], r['mode'], r['section']) for r in out}):
        b, c = index.get((bits, mode, section, 'baseline')), index.get((bits, mode, section, 'candidate'))
        if not b or not c:
            continue
        sh = lambda x: f"{x['part_shadows_ms']:.2f}" if 'part_shadows_ms' in x else '–'
        count = lambda k: f"{c[k]:.1f}" if k in c else '–'
        each = lambda x: ', '.join(f'{v:.0f}' for v in x['fps_each'])
        md.append(f"| {'x86-64' if bits == '64' else 'i686'} | {mode} | {section} | {b['fps']:.1f} | {c['fps']:.1f} | "
                  f"{100 * (c['fps'] / b['fps'] - 1):+.1f}% | {each(b)} | {each(c)} | "
                  f"{b['p95_ms']:.2f} | {c['p95_ms']:.2f} | {sh(b)} | {sh(c)} | {count('casters')} | {count('groups')} |")
    (base / f'summary{suffix}.md').write_text('\n'.join(md) + '\n')
    print('\n'.join(md))


def ini_settings(items):
    """--ini SECTION.KEY=VALUE overrides for the flight's private INI, applied
    after the shadow mode (for example Graphics.TrafficDensity=low). An option
    name may hold underscores, as the [Keyboard] section's do
    (Keyboard.Hover_Down=KEY_X)."""
    settings = {}
    for item in items:
        key, sep, value = item.partition('=')
        section, dot, option = key.partition('.')
        if not sep or not dot or not section.isalnum() or not option.replace('_', '').isalnum():
            raise SystemExit(f'expected SECTION.KEY=VALUE, got {item!r}')
        settings[key] = value
    return settings


def game_switches(items):
    switches = {}
    for item in items:
        key, sep, value = item.partition('=')
        if not sep or not key.startswith('GP_') or not key.replace('_', '').isalnum():
            raise SystemExit(f'expected GP_NAME=VALUE, got {item!r}')
        switches[key] = value
    return switches


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest='command', required=True)
    r = sub.add_parser('run')
    r.add_argument('output')
    r.add_argument('--binary', required=True)
    r.add_argument('--bits', choices=('64', '32'), required=True)
    r.add_argument('--mode', choices=sorted(MODES), required=True)
    r.add_argument('--label', default='run')
    r.add_argument('--trace', action='store_true', help='set GP_SHADOW_TRACE=1 (verbose; not for timing)')
    r.add_argument('--profiler', type=Path, help='private LD_PRELOAD stack sampler (not for timing)')
    r.add_argument('--env', action='append', default=[], metavar='GP_NAME=VALUE',
                   help='developer switch passed to the game (repeatable), e.g. GP_OWNED_READS=0')
    r.add_argument('--ini', action='append', default=[], metavar='SECTION.KEY=VALUE',
                   help='private INI setting (repeatable), e.g. Graphics.TrafficDensity=low')
    m = sub.add_parser('matrix')
    m.add_argument('output')
    m.add_argument('--baseline', required=True, help='player path; {bits} expands to build or build32')
    m.add_argument('--candidate', required=True, help='player path; {bits} expands to build or build32')
    m.add_argument('--bits', nargs='+', choices=('64', '32'), default=['64', '32'])
    m.add_argument('--modes', nargs='+', choices=sorted(MODES), default=['soft', 'hard', 'off'])
    m.add_argument('--repeats', type=int, default=1, help='ABBA blocks per mode')
    m.add_argument('--baseline-env', action='append', default=[], metavar='GP_NAME=VALUE',
                   help='developer switch for the baseline flights only (repeatable)')
    m.add_argument('--candidate-env', action='append', default=[], metavar='GP_NAME=VALUE',
                   help='developer switch for the candidate flights only (repeatable)')
    for q in (r, m):
        q.add_argument('--size', default='1920x1080')
        q.add_argument('--route', type=Path, default=ROUTE)
        q.add_argument('--parts', action='store_true', help='set GP_FRAME_PARTS=cpu (adds clock reads)')
        q.add_argument('--timeout', type=float, default=300)
        q.add_argument('--step-ms', type=int, help='experimental: GP_BENCH_STEP_MS, a fixed game-clock step per frame')
        q.add_argument('--cpus', help='run the game under taskset -c CPUS, e.g. 3-5,9-11')
    s = sub.add_parser('summary')
    s.add_argument('output')
    s.add_argument('--after-load', action='store_true',
                   help='drop frames before the mission start has finished (flights on the route before 9 December 2026)')
    a = p.parse_args()
    for name in ('env', 'baseline_env', 'candidate_env'):
        if hasattr(a, name):
            setattr(a, name, game_switches(getattr(a, name)))
    if a.command == 'run':
        sys.exit(0 if run(a.output, a.binary, a.bits, a.mode, a.label, a.size, a.route, a.parts, ini_settings(a.ini), a.timeout,
                          a.trace, a.profiler,
                          a.step_ms, a.cpus, a.env) else 1)
    if a.command == 'matrix':
        sys.exit(1 if matrix(a) else 0)
    summary(private_dir(a.output), a.after_load)


if __name__ == '__main__':
    main()
