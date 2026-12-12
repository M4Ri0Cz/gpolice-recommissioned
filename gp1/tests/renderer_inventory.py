#!/usr/bin/env python3
"""Reproduce the OEM direct-code-store inventory from original executable bytes."""
import argparse,bisect,hashlib,json,pathlib,re,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
import integrate_renderer as integration
from capstone import CS_AC_WRITE
from capstone.x86 import X86_OP_MEM


def main():
    ap=argparse.ArgumentParser();ap.add_argument('--exe',required=True);ap.add_argument('--out',type=pathlib.Path,required=True);a=ap.parse_args();a.out.mkdir(parents=True,exist_ok=True)
    manifest=json.loads(integration.MANIFEST.read_text());raw=pathlib.Path(a.exe).read_bytes()
    assert hashlib.sha256(raw).hexdigest()==manifest['executable_sha256']
    info=integration.analyze_pe(a.exe);dis=integration.Disassembler(raw,info.image_base,info.sections)
    md=integration.Cs(integration.CS_ARCH_X86,integration.CS_MODE_32);md.detail=True
    addresses=sorted({int(va,16) for p in (ROOT/'generated').glob('recomp_*.c') for va in re.findall(r'/\* 0x([0-9A-F]{8}):',p.read_text())})
    def instruction(va):return next(md.disasm(dis.read_bytes(va,15),va,count=1))
    def targets(insn):
        return [o for o in insn.operands if o.type==X86_OP_MEM and o.access&CS_AC_WRITE and not o.mem.base and not o.mem.index and any(s.is_code and info.image_base+s.virtual_address<=o.mem.disp<info.image_base+s.va_end for s in info.sections)]
    writes=[]
    for va in addresses:
        insn=instruction(va)
        for operand in targets(insn):
            target=operand.mem.disp;cover=[]
            for start in addresses[bisect.bisect_left(addresses,target-14):bisect.bisect_right(addresses,target)]:
                candidate=instruction(start)
                if start+candidate.size>target:
                    cover.append([hex(start),candidate.mnemonic+' '+candidate.op_str,candidate.bytes.hex(),candidate.disp_offset,candidate.disp_size,candidate.imm_offset,candidate.imm_size])
            writes.append({'store':hex(va),'insn':insn.mnemonic+' '+insn.op_str,'bytes':insn.bytes.hex(),'target':hex(target),'size':operand.size,'cover':cover})
    # An independent linear sweep can find additional direct stores omitted by
    # the generated address catalog, although code/data ambiguity still limits
    # what any static sweep can establish. Unknown candidates fail this audit.
    known={int(w['store'],16) for w in writes};additional=[];linear_count=0;md.skipdata=True
    for section in info.sections:
        if not section.is_code:continue
        for insn in md.disasm(raw[section.raw_offset:section.raw_offset+section.raw_size],info.image_base+section.virtual_address):
            if not insn.id:continue
            linear_count+=1
            if insn.address not in known and targets(insn):additional.append({'address':hex(insn.address),'instruction':insn.mnemonic+' '+insn.op_str})
    # The maintained manifest intentionally stores only the immutable identity
    # of each write instruction. Decode-only fields above are derived evidence,
    # not part of the manifest schema.
    decoded_identity=[{'store':w['store'],'bytes':w['bytes']} for w in writes]
    manifest_identity=manifest['direct_code_stores']
    identity_matches=(len({w['store'] for w in decoded_identity})==len(decoded_identity)
                      and len({w['store'] for w in manifest_identity})==len(manifest_identity)
                      and decoded_identity==manifest_identity)
    report={'passed':identity_matches and not additional,'catalog_instruction_count':len(addresses),'linear_instruction_count':linear_count,'direct_store_count':len(writes),'unique_store_targets':len({w['target'] for w in writes}),'manifest_matches':identity_matches,'additional_linear_candidates':additional,'scope':'Static direct absolute memory writes, decoded from known original instruction addresses and independently from a linear executable-section sweep. Does not prove absence of indirect writes or dynamically produced code.'}
    (a.out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return not report['passed']


if __name__=='__main__':sys.exit(main())
