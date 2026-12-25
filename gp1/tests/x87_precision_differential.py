#!/usr/bin/env python3
"""Public synthetic x87 tests; exact byte/memory comparison against Unicorn.

This tests controlled arithmetic, rounding, conversions and stack destinations.
It is separate from exact game block tests and does not test full x87 state.
"""
import argparse, json, pathlib, struct, subprocess, sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'third_party/pcrecomp'))
from tools.lift import difftest as d
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn import x86_const as X

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--out',required=True);ap.add_argument('--optimization',choices=['0','2'],default='0');ap.add_argument('--cc',default='cc');a=ap.parse_args()
    out=pathlib.Path(a.out);out.mkdir(parents=True,exist_ok=True)
    def ext(m,e=0x3fff):return struct.pack('<QH',m,e)
    one=ext(0x8000000000000000)
    vectors=[(ext(0x8000000000000001),one),
             (ext(0x8000008000000001),one),
             (ext(0x8000000000000401),one),
             (ext(0x9123456789abcdef,0xbfff),ext(0x8123456789abcdef)),
             (ext(0x8000000000000001,0x47cf),one),
             (ext(0,0),one)]
    cases=[]
    def add(name,code,mem,cw):
        c=d.Case(name,bytes.fromhex(code),mem=mem);c.cw=cw;cases.append(c)
    for cw in (pc|rc for pc in (0x007f,0x027f,0x037f) for rc in (0,0x400,0x800,0xc00)):
        for op,code in [('add','dec1'),('sub','dee9'),('subr','dee1'),('mul','dec9'),('div','def9'),('divr','def1')]:
            for i,(x,y) in enumerate(vectors):add(f'{op}_{i}_cw{cw:04x}','db2e db6e10 '+code+' db3f',{d.SCRATCH:x,d.SCRATCH+16:y},cw)
        for op,code in [('sqrt','d9fa db3f'),('round','d9fc db3f'),('store32','d91f'),('store64','dd1f'),('integer16','df1f'),('integer32','db1f'),('integer64','df3f')]:
            for i,x in enumerate([ext(0x8000008000000001),ext(0xa000000000000000,0xc000),ext(0xc000000000000000),ext(0x8000000000000001,0x403e)]):
                if op=='sqrt' and i==1:continue # invalid/NaN payload convention is outside this test
                add(f'{op}_{i}_cw{cw:04x}','db2e '+code,{d.SCRATCH:x},cw)
        for x in (2**63-1,-2**63,2**53+1,-2**53-1):add(f'int64_roundtrip_{x}_cw{cw:04x}','df2e df3f',{d.SCRATCH:struct.pack('<q',x)},cw)
    source=d.build_c(cases)
    for i,c in enumerate(cases):source=source.replace(f'    case_{i}();',f'    g_fpu_cw=0x{c.cw:04x};\n    case_{i}();')
    src=out/'synthetic-generated.c';src.write_text(source);exe=out/'synthetic-native'
    cmd=[a.cc,'-O'+a.optimization,'-DRECOMP_X87_EXTENDED=1','-I',str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(src),'-o',str(exe),'-lm']
    compile=subprocess.run(cmd,capture_output=True,text=True);(out/'compile.log').write_text(compile.stdout+compile.stderr)
    if compile.returncode:return compile.returncode
    run=subprocess.run([str(exe)],capture_output=True,text=True);(out/'native-output.txt').write_text(run.stdout+run.stderr)
    if run.returncode:return run.returncode
    lifted=d.parse_output(run.stdout);results=[]
    for c,got in zip(cases,lifted):
        d.FPU_CONTROL_WORD=c.cw;real=d.run_unicorn(c);diff=d.diff(c,got,real)
        results.append(dict(name=c.name,code=c.code.hex(),cw=c.cw,passed=not diff,differences=diff))
    report=dict(scope='Synthetic bounded arithmetic and conversion tests; Unicorn reference, no game or full x87 proof.',compiler_command=cmd,case_count=len(cases),passed=sum(r['passed'] for r in results),failed=sum(not r['passed'] for r in results),results=results)
    (out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('case_count','passed','failed')},indent=2))
    for r in results:
        if not r['passed']:print(r['name'],r['differences'][:5])
    return bool(report['failed'])
if __name__=='__main__':sys.exit(main())
