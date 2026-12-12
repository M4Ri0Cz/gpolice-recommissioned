#!/usr/bin/env python3
"""Execute pinned OEM campaign result, save-record field and Continue regions.

This is a bounded source oracle, not a complete game/save-file emulator. The
original generated instructions are extracted unchanged and SHA-256 pinned,
including every alias of each selected region. Result/load callbacks 43c674/43a024/401054
are observed no-ops; their presentation/resource work is outside this fixture.
By default save/load covers the original completed-mission record field only.
The optional Windows transport uses real HLE file I/O between fresh oracle
processes with synthetic 919-byte files. Neither mode executes the full original
serializer, statistics semantics or save/load UI. Selector
configuration independence is tested separately in native-debug-tools: these
OEM regions have no native selector state or configuration dependency.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
# name, source file, first instruction/label, exclusive end, alias count, digest
REGIONS = [
    ('result', 25, '    esi = 4; /* 0x004290A2:', 'L_0042917E:', 2,
     'dc418a63c3b695a42ad3c11684ebf508bccdb5d1c3e29752f057e510a4c0a9e5'),
    ('snapshot', 29, 'L_00430A92:', '    SET_LO16(eax, MEM16(0x531A44));', 1,
     '3171f2ced230d0e1b38de4bfce93a381fb42e78efd8431ca9f28c76ded2f984e'),
    ('save_field', 32, 'L_00437066:', '    esi = MEM32(eax); /* 0x00437076:', 16,
     '95738f4652cf589fc86400288d84b1523c962641316755a46c5dd6e3097ab524'),
    ('read_field', 33, '    SET_LO8(edx, MEM8(eax + 0x3C)); /* 0x004380E7:',
     '    SET_LO8(eax, MEM8(eax + 0x32));', 1,
     '8ee3714598c4d8631e520a4a6090af6b4a8198b816272471fba5838169a63b50'),
    ('load_progress', 33, '    SET_LO8(eax, LO8(edx)); /* 0x0043815B:',
     '    eax = 0x00514B1Cu; /* 0x00438175:', 1,
     '5ef5c6b6587b29d224ff387517191c83d2169c09b4bbd9199e8297d05a473500'),
    ('load_end_state', 33, 'L_00437DAF:', 'L_00437DF7:', 1,
     'c018c9ccbcfae95e7c53b2203f5754f854c9b2b31b5732825d2e148008185d92'),
    ('continue_game', 36, '    SET_LO8(eax, MEM8(0x50506F)); /* 0x0043B910:',
     '    eax = 0x0042AD24u; /* 0x0043B91C:', 3,
     'bf994e04c415c65bb4bbc75fb89ab6ab516a985ba7813860e0046e646b5f094e'),
]
PREFIX = r'''
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <assert.h>
uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp;
ptrdiff_t g_mem_base;
static unsigned result_callback,normal_load_callback;
static void callback(const char *name) {
    assert(!strcmp(name,"sub_0043C674") || !strcmp(name,"sub_0043A024") || !strcmp(name,"sub_00401054"));
    if(!strcmp(name,"sub_00401054")) { assert(eax==0x42a1fc); normal_load_callback++; }
    if(!strcmp(name,"sub_0043A024")) { assert(eax==2); result_callback++; }
}
#undef RECOMP_CALL
#define RECOMP_CALL(fn) callback(#fn)
#undef RECOMP_FLAGS_IN
#define RECOMP_FLAGS_IN() ((void)0)
'''
LOCALS = 'uint32_t _cf=0,_flag_a=0,_flag_b=0,_flag_k=FK_NONE;\n'
MAIN = r'''
static unsigned char *arena;
static void initial(unsigned id) {
    memset(arena,0,0x600000);
    eax=ebx=ecx=edx=edi=esi=ebp=esp=0;
    MEM8(0x509e88)=id; MEM8(0x50506f)=id;
    MEM8(0x509e89)=0xa5; MEM8(0x505070)=0x5a;
    result_callback=normal_load_callback=0;
}
int main(void) {
    arena=calloc(1,0x600000); assert(arena); g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    unsigned successful=0,rejected=0,roundtrips=0;
    const unsigned guards[]={0x531a10,0x531a14,0x531a0c,0x5052b0,0x531a30};
    for(unsigned id=1;id<=35;id++) {
        initial(id);
        assert(original_result()==1);
        assert(MEM8(0x509e88)==id+1 && MEM8(0x50506f)==id+1);
        assert(MEM32(0x505354)==1 && MEM32(0x505368)==1 && !MEM32(0x52d008));
        assert(MEM32(0x5052c0)==id && result_callback==1);
        assert(MEM8(0x509e89)==0xa5 && MEM8(0x505070)==0x5a);
        successful++;
        original_snapshot(); assert(MEM8(0x52d873)==id);
        MEM32(0x52d3d0)=0x580000; MEM32(0x580000)=0x581000;
        original_save_field(); assert(MEM8(0x58103c)==id);
        /* Simulate a fresh load into unrelated existing progress. The OEM
         * record, rather than a native selector/session object, owns the ID. */
        MEM8(0x509e88)=2; MEM8(0x50506f)=2; MEM8(0x52d873)=0;
        eax=0x581000; original_read_field(); original_load_progress();
        assert(MEM8(0x509e88)==id+1 && MEM8(0x50506f)==id+1);
        assert(MEM8(0x52d873)==id);
        MEM8(0x509e88)=1; original_continue_game();
        assert(MEM8(0x509e88)==id+1 && MEM8(0x50506f)==id+1);
        original_load_end_state();
        assert(MEM8(0x50506f)==id+1);
        assert(MEM32(0x5052c8)==(id==35?3:0));
        assert(normal_load_callback==(id==35?0:1));
        roundtrips++;
        for(unsigned guard=0;guard<sizeof guards/sizeof guards[0];guard++) {
            initial(id); MEM32(guards[guard])=1;
            assert(original_result()==0);
            assert(MEM8(0x509e88)==id && MEM8(0x50506f)==id);
            assert(!MEM32(0x505354) && !MEM32(0x505368) && !result_callback);
            rejected++;
        }
    }
    for(unsigned id=36;id<=47;id++) {
        initial(id); assert(original_result()==0);
        assert(MEM8(0x509e88)==id && MEM8(0x50506f)==id);
        assert(!MEM32(0x505354) && !MEM32(0x505368) && !result_callback);
    }
    printf("PASS OEM campaign: %u success/Save gates, %u rejected guards, %u save-field/load/Continue roundtrips, 12 noncampaign IDs\n",successful,rejected,roundtrips);
    free(arena); return 0;
}
'''


def extract(generated):
    result = {}
    for name, number, start, end, count, digest in REGIONS:
        source = (generated/f'recomp_{number:04d}.c').read_text(encoding='utf-8')
        copies = [start+part[:part.index(end)] for part in source.split(start)[1:]]
        if len(copies) != count or any(hashlib.sha256(s.encode()).hexdigest()!=digest for s in copies):
            raise ValueError(f'Changed OEM campaign region/alias count: {name}')
        result[name] = copies[0]
    return result


def persistence_main():
    """Optional export/import harness: separate oracle processes around real HLE I/O."""
    main = MAIN.replace('int main(void) {', """int main(int argc, char **argv) {
    assert(argc==3);
    FILE *records=fopen(argv[2], argv[1][0]=='w'?"wb":"rb"); assert(records);""")
    marker = 'original_save_field(); assert(MEM8(0x58103c)==id);'
    main = main.replace(marker, 'memset(arena+0x581000, id+64, 61); ' + marker + """
        if(argv[1][0]=='w') assert(fwrite(arena+0x581000,1,61,records)==61);
        else {
            memset(arena+0x581000,0xcc,61);
            assert(fread(arena+0x581000,1,61,records)==61);
            assert(MEM8(0x58103c)==id);
        }""")
    return main.replace('free(arena); return 0;', 'assert(fclose(records)==0); free(arena); return 0;')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generated', type=Path, default=ROOT/'generated')
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--windows-file-io-test', type=Path, help='Optional real HLE transport of synthetic records between fresh oracle processes')
    parser.add_argument('--work-root', type=Path, help='Project-private temporary root')
    parser.add_argument('--cc', default='cc')
    args = parser.parse_args()
    bodies = []
    for name, body in extract(args.generated).items():
        suffix = '\nL_004291C0: return 1;\nL_0042917E: return 0;\n' if name=='result' else '\nreturn 0;\n'
        if name=='load_end_state': suffix = '\nL_00437DF7: return 0;\n'
        bodies.append('static int original_'+name+'(void) {\n'+LOCALS+body+suffix+'}\n')
    with tempfile.TemporaryDirectory(prefix='gp-campaign-original-', dir=args.work_root) as directory:
        temp = Path(directory); source = temp/'oracle.c'; binary = temp/'oracle'
        source.write_text(PREFIX+'\n'.join(bodies)+(persistence_main() if args.windows_file_io_test else MAIN), encoding='utf-8')
        command = [args.cc,'-std=gnu11','-O1','-UNDEBUG','-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),'-o',str(binary)]
        if args.sanitize: command += ['-fsanitize=address,undefined','-fno-omit-frame-pointer']
        env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0", TMP=str(temp.resolve()), TEMP=str(temp.resolve()), TMPDIR=str(temp.resolve()))
        subprocess.run(command, check=True, env=env)
        executable = binary.with_suffix('.exe') if os.name=='nt' else binary
        if args.windows_file_io_test:
            original, restored = temp/'original.records', temp/'restored.records'
            subprocess.run([str(executable), 'w', str(original)], check=True, timeout=20, env=env)
            subprocess.run([str(args.windows_file_io_test.resolve()), '--campaign-transport', str(original), str(restored)], check=True, timeout=30, env=env)
            assert original.read_bytes()==restored.read_bytes(), 'HLE changed original record bytes'
            subprocess.run([str(executable), 'r', str(restored)], check=True, timeout=20, env=env)
        else:
            subprocess.run([str(executable)],check=True,timeout=20,env=env)
    report = {'passed':True,'sanitized':args.sanitize,'windows_hle_persistence':bool(args.windows_file_io_test),'synthetic_fixture':bool(args.windows_file_io_test),
              'transport_sha256':hashlib.sha256(args.windows_file_io_test.read_bytes()).hexdigest() if args.windows_file_io_test else None,
              'compiler':args.cc, 'file_size_bytes':919 if args.windows_file_io_test else None,
              'slots_exercised':list(range(15)) if args.windows_file_io_test else [],'campaign_ids':list(range(1,36)),
              'success_and_save_gates':35,'guard_refusals':175,'save_field_load_continue_roundtrips':35,
              'noncampaign_refusals':12,'loaded_end_marker_checks':1,'regions':{r[0]:{'source':f'recomp_{r[1]:04d}.c','aliases':r[4],'sha256':r[5],'start':r[2].strip(),'end_exclusive':r[3].strip()} for r in REGIONS},
              'limits':['Bounded extracted OEM regions; callbacks 43c674, 43a024 and 401054 observed as no-ops.',
                        ('Real Windows HLE transports synthetic 919-byte files; original mission field is consumed in a fresh oracle process. Original full serializer, statistics semantics and menu UI are not executed.' if args.windows_file_io_test else 'Save record mission field only; no filesystem I/O, checksum, full statistics or UI claim.'),
                        'Native selector enable/disable ownership is covered by native-debug-tools separately.',
                        'Mission 35 advances to OEM end marker 36; no mission 36 is invented.']}
    if args.report: args.report.write_text(json.dumps(report,indent=2)+'\n', encoding='utf-8')
    print(json.dumps(report,indent=2))

if __name__=='__main__': main()
