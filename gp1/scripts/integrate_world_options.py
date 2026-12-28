#!/usr/bin/env python3
"""Guarded native world choices for the pinned OEM lift; no binary detours.

Original mode retains the complete original generated paths. Extended mode
widens the proven render arithmetic and enumerates only the current dome. Each
instruction expansion is regenerated with the pinned lifter, checked across
every overlapping alias, then all writes are planned before any file changes.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys

ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/world_options.h"\n'
sys.path.insert(0,str(ROOT/'third_party/pcrecomp'))
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from tools.lift.lift32 import Lifter
from tools.disasm.disasm32 import Disassembler, Instruction
from tools.pe.pe_analyze import analyze_pe

def replacements(exe):
    raw=Path(exe).read_bytes()
    if hashlib.sha256(raw).hexdigest()!=SHA:raise ValueError('Unsupported OEM executable')
    info=analyze_pe(str(exe));dis=Disassembler(raw,info.image_base,info.sections)
    md=Cs(CS_ARCH_X86,CS_MODE_32);md.detail=True
    rows=[]
    def original(start,end):
        instructions=list(md.disasm(dis.read_bytes(start,end-start),start))
        if not instructions or instructions[-1].address+instructions[-1].size!=end:
            raise ValueError(f'Incomplete original instruction range {start:08x}')
        lifter=Lifter();lines=[]
        for i in instructions:
            lines.extend(lifter.lift_instruction(Instruction(i.address,i.size,i.mnemonic,i.op_str,bytes(i.bytes),i.operands)))
        return '\n'.join('    '+s for s in lines)
    def add(start,end,count,code,kind='wide'):
        old=original(start,end)
        if kind=='wide':new='    if (gp_world_extended()) {\n'+code+'\n    } else {\n'+old+'\n    }'
        elif kind=='before':new=code+'\n'+old
        elif kind=='after':new=old+'\n'+code
        elif kind=='edit':new=code(old)
        else:raise ValueError(kind)
        rows.append((start,old,new,count))
    # The original two mesh-selection decisions, with all clipping unchanged.
    old='    if (CMP_LE(_flag_a, _flag_b)) goto L_00476BAB; /* 0x00476B5A: jle 0x476bab */'
    # Full detail and GroundDetail (3 December 2026) decide in gp_world_ground_near.
    rows.append((0x476b5a,old,old.replace('CMP_LE(_flag_a, _flag_b)','gp_world_ground_near(_flag_a, _flag_b)'),1))
    add(0x48fb3f,0x48fb42,7,lambda s:s.replace('MEM32(eax + 0x4E)','gp_world_full_detail() ? 0 : MEM32(eax + 0x4E)'),'edit')
    # Modify the camera's stack arguments after the shared simulation-distance
    # store. The camera tool integrator may independently append its end hook.
    old='    RECOMP_CALL(sub_00492610); /* 0x00469F62: call 0x492610 */'
    rows.append((0x469f62,old,'    ecx=gp_world_camera(esp,ecx);\n'+old,6))
    for start,end,save in [(0x4aa55d,0x4aa577,'MEM32(0x53dff0)=MEM32(0x53dfe8);'),
                           (0x4aa580,0x4aa598,'MEM32(0x53dff8)=eax<<2;')]:
        add(start,end,1,'      '+save+'\n'
            '      int64_t gp_product=(int64_t)(int32_t)edx*(int32_t)ebx;\n'
            '      eax=(uint32_t)(gp_product/16384); edx=gp_product<0?0xffffc000u:0;\n'
            '      _cf=(uint32_t)(((uint64_t)(gp_product+(gp_product<0?16383:0))>>13)&1);\n'
            '      _flag_a=recomp_flags_pack(eax,_cf,0,0); _flag_b=0; _flag_k=FK_EFLAGS;')
    for start,end,source,divisor,count in [
        (0x4881e8,0x4881f8,'edx','ebx',4),(0x488596,0x4885a6,'edx','ecx',7),
        (0x48899c,0x4889ac,'eax','edi',19),(0x4893fa,0x48940a,'eax','ecx',5)]:
        add(start,end,count,f'      GPWorldDivision gp_div=gp_world_fade((int32_t){source});\n'
            f'      {divisor}=MEM32(0x53dfec); eax=gp_div.quotient; edx=gp_div.remainder;')
    for start,end,factor,before in [(0x471df5,0x471dff,'ebx',''),(0x471e07,0x471e13,'esi','ebx=eax; ')]:
        add(start,end,1,'      '+before+f'GPWorldDivision gp_div=gp_world_divide((int64_t)(int32_t)edx*(int32_t){factor},(int32_t)ecx,0);\n'
            '      eax=gp_div.quotient; edx=gp_div.remainder;')
    add(0x475bd3,0x475bde,1,lambda old:
        '    if (gp_world_extended() && (int32_t)edx>=0) {\n'
        '      uint64_t gp_product=(uint64_t)eax*edx; eax=(uint32_t)(gp_product>>11);\n'
        '      _cf=(uint32_t)((gp_product>>10)&1); _flag_a=recomp_flags_pack(eax,_cf,0,0); _flag_b=0; _flag_k=FK_EFLAGS;\n'
        '      MEM32(0x5351c0)=eax;\n    } else {\n'+old+'\n    }','edit')
    add(0x4778ca,0x477927,1,
        '      eax=gp_world_object_frame(eax,ebp); ebx=ebp-8; edx=0x53dea4;\n'
        '      _cf=(eax>>28)&1; _flag_a=recomp_flags_pack(eax<<4,_cf,0,0); _flag_b=0; _flag_k=FK_EFLAGS;')
    ratios=[(0x476777,0x47678e,'edi','edi&65535',1),
        (0x487c8a,0x487ca1,'ecx','MEM16(ebp-0x34)',8),
        # 0x48DAC4 is present in the OEM, but absent from this lift's function
        # inventory. Explicit zero coverage is guarded, never claimed executed.
        (0x48dac4,0x48dade,'ecx','MEM16(0x53ddba)',0),
        (0x48e8c9,0x48e8e0,'ecx','MEM16(ebp+4)',1),
        (0x48f0b7,0x48f0ce,'ebx','MEM16(ebp-6)',1)]
    for start,end,register,value,count in ratios:
        add(start,end,count,f'      {register}={value}; GPWorldDivision gp_div=gp_world_ratio((int32_t)edx,{register});\n'
            '      eax=gp_div.quotient; edx=gp_div.remainder;')
    for start,end,offset,count in [(0x476f84,0x476f90,'0x60',6),(0x476fa2,0x476fae,'0x60',6),
                                   (0x4773d7,0x4773e3,'0x3c',6),(0x4773f5,0x477401,'0x3c',6)]:
        add(start,end,count,'      GPWorldDivision gp_div=gp_world_projection((int32_t)eax,(int32_t)edx,'
            f'(int32_t)MEM32(ebp+ebx-{offset})); eax=gp_div.quotient; edx=gp_div.remainder;')
    add(0x47194f,0x471954,1,'    gp_world_tiles_frame(ecx,ebp);','before')
    old='    RECOMP_ENTER(0x00476248u);\n    RECOMP_REGS_LOCALS'
    rows.append((0x476248,old,old+'\n    if (gp_world_extended()) { gp_world_grid_frame((int32_t)eax); RECOMP_FLAGS_OUT(); esp+=4; RECOMP_RETURN(); }',1))
    # Haze-Matched (19 December 2026): the per-frame range routine derives every
    # cull and fade value from 0x53DFD4/0x53DFE8; set them first (docs/DOME-REVEAL-20261219.md).
    old='    RECOMP_ENTER(0x0049279Cu);\n    RECOMP_REGS_LOCALS'
    rows.append((0x49279c,old,old+'\n    gp_world_range_frame();',1))
    add(0x471a34,0x471a37,3,
        '    { int gp_pass=gp_world_tile_pass(ebx,(int32_t)edx,(int32_t)ecx);\n'
        '      if(gp_pass==1)goto L_00471AFC; if(gp_pass==0)goto L_00471BC0; }','before')
    add(0x4aa5ec,0x4aa5f4,1,
        '    { unsigned gp_faces=gp_world_dome_begin();\n'
        '      if(gp_faces) {\n'
        '        if(gp_faces&1) { eax=0; RECOMP_CALL(sub_004AA9F8); RECOMP_FLAGS_IN(); }\n'
        '        if(gp_faces&4) { eax=2; RECOMP_CALL(sub_004AA9F8); RECOMP_FLAGS_IN(); }\n'
        '        if(gp_faces&2) { eax=1; RECOMP_CALL(sub_004AAF34); RECOMP_FLAGS_IN(); }\n'
        '        if(gp_faces&8) { eax=3; RECOMP_CALL(sub_004AAF34); RECOMP_FLAGS_IN(); }\n'
        '        if(!(gp_faces&16))goto L_004AA987;\n'
        '        eax=ebp-0xbe; MEM32(0x57e5be)=eax; goto L_004AA768;\n'
        '      }\n    }','after')
    for start,end,count,plane in [(0x4aa826,0x4aa82c,2,'4'),(0x4aab1d,0x4aab21,1,'MEM32(ebp+0x62)'),
                                  (0x4ab03d,0x4ab040,1,'esi')]:
        add(start,end,count,f'    edi=gp_world_dome_list(ebp,{plane},edi);','before')
    add(0x4aa987,0x4aa98f,3,'    gp_world_dome_end();','before')
    # Native permutation byte domain: radius<=127, width<=255, sentinel=255.
    for start,end,count in [(0x4142c9,0x4142cf,4),(0x4142eb,0x4142f1,4),
        (0x414ce1,0x414ce7,1),(0x414d19,0x414d20,1),(0x414d36,0x414d3c,1)]:
        add(start,end,count,lambda s:s.replace('0x50084C','gp_world_traffic_table()'),'edit')
    for start,end,search in [(0x414c76,0x414c7b,0),(0x414c7b,0x414c81,1),(0x414cbf,0x414cc4,0)]:
        add(start,end,1,lambda s,search=search:s.replace('MEM32(0x50A780)',f'gp_world_traffic_far({search})'),'edit')
    for start,end in [(0x414ca3,0x414ca6),(0x414ca8,0x414cb2)]:
        add(start,end,1,lambda s:s.replace('0xEu','gp_world_traffic_cap()'),'edit')
    return rows

def integrate(exe,directory,check=False):
    rows=replacements(exe);files={p:p.read_text() for p in sorted(Path(directory).glob('recomp_*.c'))}
    if not files:raise ValueError('No generated sources')
    # Collapse only complete, owned transformations before validation. Partial
    # or edited integrations must fail, even if they retain an original branch.
    for _,old,new,_ in reversed(rows):
        files={p:s.replace(new,old) for p,s in files.items()}
    if any('gp_world_' in s.replace(INCLUDE,'') for s in files.values()):
        raise ValueError('Unrecognized or partial native world integration')
    report=[]
    for pc,old,new,count in rows:
        actual=sum(s.count(old) for s in files.values())
        if actual!=count:raise ValueError(f'World seam {pc:08x}: expected {count} complete expansions, found {actual}')
        files={p:s.replace(old,new) for p,s in files.items()}
        report.append({'address':f'0x{pc:08x}','copies':actual,'status':'integrated' if actual else 'absent_from_lift'})
    prepared={}
    for p,s in files.items():
        if 'gp_world_' not in s:continue
        s=s.replace(INCLUDE,'');header='#include "recomp_types.h"\n'
        if s.count(header)!=1:raise ValueError(f'Missing unique register header: {p.name}')
        prepared[p]=s.replace(header,header+INCLUDE)
    changed=sum(p.read_text()!=s for p,s in prepared.items())
    if not check:
        for p,s in prepared.items():
            if s!=p.read_text():p.write_text(s)
    return {'original_sha256':SHA,'hooks':report,'changed_files':changed,'check_only':check}

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated');ap.add_argument('--check',action='store_true')
    ap.add_argument('--report',type=Path);a=ap.parse_args()
    result=integrate(a.exe,a.generated,a.check)
    if a.report:a.report.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
