"""Targeted read-only reachability audit of the two formerly missing OEM imports; no generated edits."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import struct


def main():
    p=argparse.ArgumentParser();p.add_argument('--exe',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
    repo=Path(__file__).resolve().parents[1]
    spec=importlib.util.spec_from_file_location('oem_inventory',repo/'scripts/audit_oem_imports.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
    pe=m.parse_pe(a.exe);graph=m.generated_reachability(pe['imports'],pe['entry_point_va'])
    data=a.exe.read_bytes();at=struct.unpack_from('<I',data,60)[0];n=struct.unpack_from('<H',data,at+6)[0];opt=at+24;start=opt+struct.unpack_from('<H',data,at+20)[0]
    sections=[]
    for i in range(n):
        s=start+i*40;name=data[s:s+8].rstrip(b'\0').decode('ascii');vs,va,size,raw=struct.unpack_from('<IIII',data,s+8);flags=struct.unpack_from('<I',data,s+36)[0]
        sections.append((name,va,raw,size,flags))
    targets={'MoveFileA':0x4e7f4c,'SetEnvironmentVariableW':0x4f5e13};results=[]
    for name,entry in targets.items():
        item=next(i for i in pe['imports'] if i['name']==name)
        sites=graph['import_callsites'].get(hex(item['iat_va']),[])
        patterns=[];rel=[]
        for section,va,raw,size,flags in sections:
            content=data[raw:raw+size];needle=struct.pack('<I',entry);cursor=0
            while True:
                offset=content.find(needle,cursor)
                if offset<0:break
                patterns.append({'section':section,'va':hex(pe['image_base']+va+offset),'file_offset':raw+offset});cursor=offset+1
            if flags&0x20000000:
                for offset in range(max(0,len(content)-4)):
                    if content[offset] in (0xe8,0xe9):
                        dest=pe['image_base']+va+offset+5+struct.unpack_from('<i',content,offset+1)[0]
                        if dest==entry:rel.append({'section':section,'va':hex(pe['image_base']+va+offset),'opcode':hex(content[offset])})
        references=[]
        pattern=re.compile(r'\bsub_'+f'{entry:08X}'+r'\b|0x0*'+f'{entry:X}'+r'\b',re.I)
        for source in sorted((repo/'generated').glob('*.[ch]')):
            for number,line in enumerate(source.read_text(encoding='utf-8').splitlines(),1):
                if pattern.search(line):references.append({'file':str(source.relative_to(repo)),'line':number,'text':line.strip()})
        results.append({'name':name,'iat_va':hex(item['iat_va']),'wrapper':hex(entry),'generated_import_callsites':sites,'pointer_pattern_candidates':patterns,'relative_call_jump_candidates':rel,'generated_references':references})
    report={'exe_sha256':hashlib.sha256(data).hexdigest(),'generated_functions':graph['generated_function_count'],'directly_reached_functions':graph['directly_reached_function_count'],'imports':results,'method_limits':['Direct graph omits indirect/computed branches and hand-written hooks','Byte-pattern pointer/relative-branch scans are candidates, not instruction-boundary disassembly','Absence of static references and a successful bounded M2 run cannot prove campaign-wide unreachability'],'action':'Windows checked MoveFileA and shared guest SetEnvironmentVariableW are implemented; static reachability remains a separate observation'}
    a.out.parent.mkdir(parents=True,exist_ok=True);a.out.write_text(json.dumps(report,indent=2),encoding='utf-8')
    print(json.dumps({'imports':[{k:r[k] for k in ('name','iat_va','wrapper','pointer_pattern_candidates','relative_call_jump_candidates')} for r in results],'output':str(a.out)},indent=2))


if __name__=='__main__':main()
