"""Guard captured OEM 48EF80 and 487988 projection range comparisons.

Pinned source integration, atomic and idempotent. No generated-C hand edits.
The original half/shift/multiply/divide paths and their flags remain intact.
"""
import argparse,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/projection_range.h"\n'
SITES={'0048F184':'53E05A','0048F1C9':'53E05C',
       '00487ECF':'53E05A','00487F14':'53E05C'}
# Lifted entry aliases include the same OEM instruction. Every copy is required.
COUNTS={'0048F184':1,'0048F1C9':1,'00487ECF':17,'00487F14':18}
def block(pc,axis,new=False):
    operand=f'gp_light_projection_limit(MEM32(0x{axis}))' if new else '(uint32_t)(0x00632EA0u)'
    return (f'    /* cmp eax, 0x00632EA0u */ /* 0x{pc}: cmp eax, 0x632ea0 */\n'
            f'    _flag_a = (uint32_t)(eax); _flag_b = {operand};')
def integrate(exe,directory,check=False):
    if hashlib.sha256(Path(exe).read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported OEM executable')
    files={p:p.read_text() for p in sorted(Path(directory).glob('recomp_*.c'))}
    if not files:raise ValueError('No generated sources')
    cleaned={p:s.replace(INCLUDE,'') for p,s in files.items()}
    for pc,axis in SITES.items():
        cleaned={p:s.replace(block(pc,axis,True),block(pc,axis)) for p,s in cleaned.items()}
        count=sum(s.count(block(pc,axis)) for s in cleaned.values())
        markers=sum(s.count(f'/* 0x{pc}:') for s in cleaned.values())
        if count!=COUNTS[pc] or markers!=COUNTS[pc]:raise ValueError(f'Incomplete projection range aliases at {pc}: {count}/{markers}')
    if any('gp_light_projection_' in s for s in cleaned.values()):raise ValueError('Unknown projection range integration')
    updates={}
    for p,s in cleaned.items():
        touched=False
        for pc,axis in SITES.items():
            if block(pc,axis) in s:s=s.replace(block(pc,axis),block(pc,axis,True));touched=True
        if touched:
            header='#include "recomp_types.h"\n'
            if s.count(header)!=1:raise ValueError('Missing unique register header')
            updates[p]=s.replace(header,header+INCLUDE)
    changed=sum(files[p]!=s for p,s in updates.items())
    if not check:
        for p,s in updates.items():
            if files[p]!=s:p.write_text(s)
    return {'sites':SITES,'copies':sum(COUNTS.values()),'changed_files':changed,'check_only':check,'original_sha256':SHA}
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--exe',type=Path,required=True)
    p.add_argument('--generated',type=Path,default=ROOT/'generated');p.add_argument('--check',action='store_true')
    a=p.parse_args();print(json.dumps(integrate(a.exe,a.generated,a.check),indent=2))
