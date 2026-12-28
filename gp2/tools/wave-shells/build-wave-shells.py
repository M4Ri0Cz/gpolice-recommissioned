#!/usr/bin/env python3
"""native/mission/wave_shell_assets.inc: the streak sheet and the six meshes of the spherical wave (SHP 3506, the
Harbinger's, and SHP 3653, the Mortar's) with the numbers of its look, from shell_sheet.py, shell_mips.py (the sheet's
own smaller copies) and shell_geom.py beside this file, which are the design's own code and hold no game data. Every number in the .inc comes from there.
    build-wave-shells.py            writes the file
    build-wave-shells.py --check    fails when the file is not what these scripts give
The sheet's levels are packed with zlib and compared unpacked, so another zlib does not make a difference. The eight strips of a
shell have the same triangles, so one strip's are stored. Needs numpy; the game's build does not run it."""
import re, sys, zlib
from pathlib import Path
import numpy as np
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE)); sys.dont_write_bytecode = True
import shell_sheet as ss, shell_mips as sm, shell_geom as sg
OUT = HERE.parents[1] / 'native/mission/wave_shell_assets.inc'
UNIT, U_ONE = 8, 32768          # position steps a mesh unit (2,805 x 8 = 22,440 fits 16 bits); u and v steps a whole sheet

def numbers(a, per=24):
    a = [str(int(v)) for v in np.asarray(a).ravel()]
    return ',\n'.join(','.join(a[i:i + per]) for i in range(0, len(a), per))
def floats(a): return ','.join(repr(float(v)) + 'f' for v in a)
def pack(s): return zlib.compress(s, 9)
def levels():
    """The sheet and its smaller copies, one after the other, rows top to bottom."""
    a = sm.levels(); assert a[0].shape == (128, 1024) and all(m.dtype == np.uint8 for m in a) and (a[0] == ss.sheet()).all()
    return b''.join(m.tobytes() for m in a), len(a)

def text(packed):
    s, count = levels()
    p = np.frombuffer(packed, np.uint8)
    out = ['// Made by tools/wave-shells/build-wave-shells.py: do not edit. Our own drawing, by formula; no game data.',
           f'constexpr int SHEET_W={ss.SHEET_W},SHEET_H={ss.SHEET_H},FRAMES={sg.FRAMES},STRIPS={sg.GEOM["sectors"]};',
           f'constexpr float RADIUS={sg.RADIUS!r}f,POSITION_UNIT={UNIT}.f,UV_ONE={U_ONE}.f;',
           f'constexpr float RISE[2][FRAMES]={{{{{floats(sg.RISE["sphere"])}}},{{{floats(sg.RISE["dome"])}}}}},UV_SHIFT[3]={{{floats(sg.UV_SHIFT)}}};   // sphere, dome',
           f'constexpr bool UV_FLIP[3]={{{",".join(str(v).lower() for v in sg.UV_FLIP)}}};',
           f'constexpr float LEVEL_HARBINGER={sg.LEVEL["harbinger"]!r}f,LEVEL_MORTAR={sg.LEVEL["mortar"]!r}f,SURFACE_SPAN={sg.SURFACE_SPAN!r}f;',
           f'constexpr float NEAR_FROM={sg.NEAR_FROM!r}f,FAR_BELOW={sg.FAR_BELOW!r}f;',
           f'constexpr unsigned SHEET_COPIES={count},SHEET_BYTES={len(s)},SHEET_PACKED={len(p)};   // the sheet and its smaller copies', f'constexpr std::uint8_t sheet_packed[]={{\n{numbers(p, 40)}}};']
    rows, most, total = [], [0, 0], [0, 0]
    for kind in ('sphere', 'dome'):
        for detail in range(3):
            g = sg.shell(kind, detail); n, t = g['pos'].shape[1] // 8, len(g['tris']) // 8
            tris = g['tris'].reshape(8, t, 3) - np.arange(8)[:, None, None] * n
            assert (tris == tris[0]).all() and (g['strip'] == np.repeat(np.arange(8), n)).all()
            pos = np.round(g['pos'] * UNIT); uv = np.round(g['uv'] * U_ONE); u, v = uv[..., 0], uv[..., 1]; fade = np.round(g['fade'] * 255)
            assert abs(pos).max() <= 32767 and uv.min() >= 0 and uv.max() <= 65535 and 0 <= fade.min() and fade.max() <= 255
            drawn = not (v == v[0]).all(); assert (u == u[0]).all() and drawn == (kind == 'dome')   # only the dome's strands draw back
            name = f'{kind}{detail}'; most = [max(most[0], n), max(most[1], t)]; total = [total[0] + 8 * n, total[1] + 8 * t]
            out += [f'constexpr std::int16_t {name}_position[]={{\n{numbers(pos)}}};', f'constexpr std::uint8_t {name}_fade[]={{\n{numbers(fade, 40)}}};',
                    f'constexpr std::uint16_t {name}_u[]={{\n{numbers(u[0])}}};', f'constexpr std::uint16_t {name}_v[]={{\n{numbers(v if drawn else v[0])}}};', f'constexpr std::uint8_t {name}_index[]={{{numbers(tris[0], 48)}}};']
            rows.append(f'{{{n},{t},{name}_position,{name}_fade,{name}_u,{name}_v,{str(drawn).lower()},{name}_index}}')
    out += ['// Corners and triangles of one strip; positions, fades: [frame][strip][corner]; u: [strip][corner]; v the same, or with drawn one for each frame.',
            'struct Mesh {unsigned corners,triangles;const std::int16_t* position;const std::uint8_t* fade;const std::uint16_t *u,*v;bool drawn;const std::uint8_t* index;};',
            f'constexpr Mesh meshes[2][3]={{{{{",".join(rows[:3])}}},{{{",".join(rows[3:])}}}}};   // sphere, dome; near, middle, far',
            f'constexpr unsigned STRIP_CORNERS={most[0]},STRIP_TRIANGLES={most[1]};']
    return '\n'.join(out) + '\n', s, total

if __name__ == '__main__':
    s, _ = levels()
    if '--check' in sys.argv:
        have = OUT.read_text(); body = re.search(r'sheet_packed\[\]=\{\n(.*?)\};', have, re.S).group(1)
        packed = bytes(int(v) for v in body.replace('\n', '').split(','))
        same = zlib.decompress(packed) == s and text(packed)[0] == have
        print('wave_shell_assets.inc', 'is what the scripts give' if same else 'DIFFERS from what the scripts give'); sys.exit(not same)
    packed = pack(s); t, _, total = text(packed); OUT.write_text(t)
    print(f'{OUT.name}: sheet and copies {len(s)} texels, {len(packed)} bytes packed; {total[0]} corners, {total[1]} triangles; {len(t)} characters')
    for kind in ('sphere', 'dome'):
        for d in range(3): g = sg.shell(kind, d); print(f'  {kind} {d}: {len(g["tris"])} triangles, {g["pos"].shape[1]} corners')
