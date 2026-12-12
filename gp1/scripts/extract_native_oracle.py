"""Copy exact lifted routines used by the upstream native geometry harnesses."""
from pathlib import Path
import argparse,re,hashlib,json
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);a=p.parse_args()
root=Path(__file__).resolve().parents[1];a.out.mkdir(parents=True,exist_ok=True)
needed=['004875B8','004C2414','00482180','0047F888','004707BC','00471174','00489434'];bodies={};records={}
for src in sorted((root/'generated').glob('recomp_*.c')):
 text=src.read_text()
 for address in needed:
  m=re.search(r'^void sub_'+address+r'\(void\) \{\n.*?^}',text,re.M|re.S)
  if m:
   if address in bodies:raise RuntimeError('Duplicate lifted body '+address)
   bodies[address]=m[0];records[address]={'source':src.name,'body_sha256':hashlib.sha256(m[0].encode()).hexdigest()}
if set(bodies)!=set(needed):raise RuntimeError('Missing lifted oracle bodies')
header='#define RECOMP_GENERATED_CODE\n#include "recomp_types.h"\nint gp_model_oracle_enter(uint32_t,void (*)(void));\n#ifdef RECOMP_LOCAL_REGS\n#define gp_model_oracle_enter(...) (RECOMP_REGS_OUT(), (gp_model_oracle_enter)(__VA_ARGS__))\n#endif\n'
for address in ['004875B8','00489434']:
 selected=[address] if address=='004875B8' else needed[1:]
 prototypes=''.join('void sub_'+n+'(void);\n' for n in needed+['0048F2DC','0047F8B8','004D4988'])
 (a.out/(address+'.c')).write_text(header+prototypes+'\n'.join(bodies[n] for n in selected)+'\n',encoding='utf-8')
(a.out/'source-identity.json').write_text(json.dumps(records,indent=2)+'\n')
