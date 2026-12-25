#!/usr/bin/python3
"""Compare one completed private benchmark with the frozen GPed Milestone 0 routes."""
from argparse import ArgumentParser
import json
from math import ceil, isfinite
from pathlib import Path
from statistics import median
import sys

BASE = Path(__file__).resolve().parent / 'evidence/gped-tools-20261215/benchmark.json'
STEPS = ('scene filter pick hideScene frame front axis drag undoMove numeric apply '
         'undoNumeric waypoint place select undoPlace fit reframe check').split()
PANES = ('3d', 'plan', 'side', 'front')


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def summary(values):
    ordered = sorted(values)
    require(all(isfinite(x) and x >= 0 for x in ordered), 'invalid sample')
    return median(ordered), ordered[ceil(.95 * len(ordered)) - 1], ordered[-1]


def measurements(label, routes):
    print(label, '    clicks drags other    route ms    embedded ms    live ms    return ms    warm median / p95 / max ms')
    combined = []
    for name, row in routes.items():
        steps = STEPS + (['region'] if name.endswith('/gate-watch') else [])
        elapsed, clicks, drags, other = map(sum, zip(*(row[s] for s in steps), strict=True))
        require(row['restored'] is True, name + ' failed to restore the editor')
        require(0 < row['embed'] <= row['live'] and row['return'] > 0, name + ' invalid Play sequence')
        require(set(row['motion']) == set(PANES), name + ' missing pane')
        samples = []
        for pane in PANES:
            trace = row['motion'][pane]
            require(len(trace['warm']) == 30, name + ' wrong sample count')
            require(list(summary(trace['warm'])) == trace['summary'], name + ' inconsistent summary')
            samples.extend(trace['warm'])
        combined.extend(samples)
        print(f"{name:26} {clicks:2} {drags:2} {other:2}  {elapsed:9.1f} {row['embed']:12.1f}"
              f" {row['live']:10.1f} {row['return']:10.1f}   " + ' / '.join(f'{x:.1f}' for x in summary(samples)))
    print(len(combined), 'warm samples', ' / '.join(f'{x:.1f}' for x in summary(combined)), 'ms')


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('trial', type=Path, nargs='?', help='benchmark.json from another run')
    args = parser.parse_args()
    reference = json.loads(BASE.read_bytes())
    require(set(reference) == {p + '/' + m for p in ('fresh', 'reused') for m in
                               ('gate-watch', 'relay-shift', 'outer-beacon', 'motorway-workshop')},
            'incomplete reference')
    measurements('Frozen routes through F7', reference)
    if not args.trial:
        return
    trial = json.loads(args.trial.read_bytes())
    require(trial.keys() == reference.keys(), 'route set changed')
    measurements('Trial routes through F7 ', trial)
    # Surface changes for review. Improved snapping, input counts or scrolling may be intended.
    changes = 0
    for name, old in reference.items():
        new = trial[name]
        for key in ('inspect', 'moved', 'fitZoom', 'frameZoom', 'play'):
            if old[key] != new[key]:
                print(name, 'review', key)
                changes += 1
        for pane in PANES:
            for key in ('displacement', 'wheel'):
                if old['motion'][pane][key] != new['motion'][pane][key]:
                    print(name, 'review', pane, key)
                    changes += 1
        for key in STEPS + (['region'] if 'region' in old else []):
            if old[key][1:] != new[key][1:]:
                print(name, 'review input count', key)
                changes += 1
    print(changes, 'differences to review outside timings')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError) as error:
        sys.exit(f'Cannot compare trials ({error})')
