#!/usr/bin/env python3
"""Check the integrated hit test, cursor decision and original label arithmetic.

This isolated data/geometry oracle does not launch the game or submit graphics.
"""
import argparse
import ast
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]

def check_hash(label,text,expected):
    actual=hashlib.sha256(text.encode()).hexdigest()
    if actual!=expected:
        raise AssertionError(f'{label} changed: expected {expected}, got {actual}')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bits',type=int,choices=(32,64),default=8*struct.calcsize('P'))
    bits=parser.parse_args().bits
    s=(ROOT/'generated/recomp_0027.c').read_text()
    hit=re.search(r'^void sub_0042D008\(void\) \{.*?^\}',s,re.M|re.S)[0]
    check_hash('Gamepad-aware hit test',hit,'763da33da7b07e6e5970df961cc5c5e7acdcc0d6129ed2ac7ddee1144abdc192')
    # Only the input count changes. Keep the original arithmetic pinned too.
    original=hit.replace('gp_menu_uses_gamepad() ? 0 : LO8(edx)','LO8(edx)',1)
    check_hash('Original hit test',original,'b59e47ab403808e91a917c4b1e46947a13fe5b63502b9eb754c9d77b039c8cc1')
    cursor=s[s.index('L_0042CF73:'):s.index('L_0042CF83:')]
    s=(ROOT/'generated/recomp_0032.c').read_text()
    draw=s[s.index('L_004362A0:'):s.index('    /* cmp MEM32(ebp + 0x46), 1 */')]
    check_hash('Original label drawing',draw,'ef52509718675099c7997005489a0089cdcafb0af0812bb6e18130fd917842fd')
    tree=ast.parse((ROOT/'tests/native_render_line_original.py').read_text())
    prefix=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='PREFIX' for t in n.targets))
    source=prefix+r'''
#include "mouse_menu_layout.h"
#ifdef RECOMP_FLAT_MEMORY
#include <sys/mman.h>
#endif
_Static_assert(sizeof(void *) * 8 == GP_MOUSE_TEST_BITS, "wrong test architecture");
static int gamepad;
int gp_menu_uses_gamepad(void){return gamepad;}
static int draw_cursor(unsigned visible){
    uint32_t _flag_a=0,_flag_b=0,_cf=0,_flag_k=0;
    MEM32(0x5052E4)=visible;
'''+cursor+r'''
    return 1; /* Fall through to drawing. */
L_0042CFC6:
    return 0;
}
static unsigned drawn,positions[3][3];
void sub_00425F48(void){assert(drawn<3);positions[drawn][0]=g_eax;positions[drawn][1]=g_edx;positions[drawn++][2]=g_ebx;g_esp+=12;}
static void draw_bottom(void){uint32_t _flag_a=0,_flag_b=0,_cf=0,_flag_k=0;
'''+draw+'\n}\n'+hit+r'''
static unsigned select_at(unsigned x,unsigned y){
    g_esp=0x700000;g_eax=0x506234;g_edx=17;g_esi=0x1234;g_ebp=0x5678;g_ecx=0x9abc;g_ebx=0xdef0;
    MEM32(0x5052ec)=x-16;MEM32(0x5052f0)=y-16;sub_0042D008();
    assert(g_esp==0x700004&&g_esi==0x1234&&g_ebp==0x5678&&g_ecx==0x9abc&&g_ebx==0xdef0);return g_eax;
}
int main(void){
#ifdef RECOMP_FLAT_MEMORY
    /* i686 uses guest addresses directly. Never overwrite an existing mapping. */
    void *base=(void *)(uintptr_t)0x400000;
    void *arena=mmap(base,0x400000,PROT_READ|PROT_WRITE,
                     MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
    assert(arena==base);
    g_mem_base=0;
#else
    void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
#endif
    assert(!draw_cursor(0)&&draw_cursor(1));
    gamepad=1;
    assert(!draw_cursor(0)&&!draw_cursor(1));
    gamepad=0;
    assert(!draw_cursor(0)&&draw_cursor(1));
    const uint32_t original[17][4]={{120,157,230,170},{120,177,230,190},{120,197,230,210},{120,214,230,216},
      {120,220,230,232},{120,236,230,248},{120,252,230,264},{120,268,230,280},{120,284,230,296},
      {120,300,230,312},{120,316,230,328},{120,332,230,344},{120,348,230,360},{120,364,230,376},
      {490,398,510,410},{116,398,166,410},{241,146,396,158}};
    memcpy(hle_ptr(0x506234),original,sizeof original);
    assert(select_at(498,425)==128); /* Original visible OK is unreachable. */
    g_esp=0x700000;g_ebp=0x710000;g_edi=380;g_ebx=18;MEM32(g_ebp+0x72)=90;
    MEM8(g_ebp+0x7a)=4;MEM8(0x506953)=128;MEM32(g_ebp-0x42)=0x4fb4c8;MEM32(g_ebp-0x3e)=0x4fb4cc;
    draw_bottom();assert(drawn==3&&g_esp==0x700000);
    const unsigned expected[3][3]={{0x4fbf18,116,388},{0x4fb4c8,490,418},{0x4fb4cc,115,418}};
    assert(!memcmp(positions,expected,sizeof expected));
    memcpy(hle_ptr(0x506314),gp_mouse_bottom_rectangles,sizeof gp_mouse_bottom_rectangles);
    for(unsigned y=16;y<480;y++)for(unsigned x=16;x<640;x++){
        unsigned want=128;
        for(unsigned row=0;row<17;row++){
            const uint32_t *r=row<14?original[row]:gp_mouse_bottom_rectangles[row-14];
            if(x>=r[0]&&x<=r[2]&&y>=r[1]&&y<=r[3]){want=row;break;}
        }
        assert(select_at(x,y)==want);
        gamepad=1;
        assert(select_at(x,y)==128); /* No pointer selection during pad navigation. */
        gamepad=0;
        assert(select_at(x,y)==want);
    }
    assert(select_at(498,425)==15&&select_at(140,425)==16&&select_at(220,395)==14);
    for(unsigned i=0;i<3;i++)assert(select_at(positions[i][1],positions[i][2])==14+i);
#ifdef RECOMP_FLAT_MEMORY
    assert(munmap(arena,0x400000)==0);
#else
    free(arena);
#endif
    printf("PASS: %d-bit, 289536 mouse/gamepad/mouse positions, cursor decision, labels, hotspot and registers\n",GP_MOUSE_TEST_BITS);
}
'''
    with tempfile.TemporaryDirectory(prefix='gp-mouse-hit-') as d:
        d=Path(d);(d/'oracle.c').write_text(source)
        target=[f'-m{bits}',f'-DGP_MOUSE_TEST_BITS={bits}']
        if bits==32:target.extend(['-DRECOMP_FLAT_MEMORY','-no-pie'])
        subprocess.run(['cc',*target,'-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
          '-I'+str(ROOT/'src'),'-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
          '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),
          str(d/'oracle.c'),'-lm','-o',str(d/'oracle')],check=True)
        subprocess.run([str(d/'oracle')],check=True)
if __name__=='__main__':main()
