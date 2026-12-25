#!/usr/bin/env python3
"""Differential ordered OEM command/cache oracle for three UI callbacks."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import native_textured_variants_original as geometry

ROOT=Path(__file__).resolve().parents[1]
ENTRIES=(0x49c2d4,0x49c778,0x49e480)
PREFIX=geometry.PREFIX+'\n#include "engine_ui_material.h"\n'+r'''
static unsigned pins,unpins;
void sub_0047F8B8(void){eax=MEM32(eax)&~3u;++MEM16(eax-6);++pins;esp+=4;}
void sub_0047F888(void){--MEM16((MEM32(eax)&~3u)-6);++unpins;esp+=4;}
static void real_float(uint32_t a,float f){memcpy(hle_ptr(a),&f,4);}
'''
MAIN=r'''
static uint32_t random_state=0x49c778;
static uint32_t next(void){random_state=random_state*1664525u+1013904223u;return random_state;}
static const uint32_t entries[]={0x49c2d4,0x49c778,0x49e480};
static void (*const bodies[])(void)={sub_0049C2D4,sub_0049C778,sub_0049E480};
int main(void){
 void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
 unsigned cases=0,events=0,empty=0;
 for(unsigned family=0;family<3;family++)for(unsigned trial=0;trial<8192;trial++){
  uint32_t cache=next()&0x00ff00ffu,binding=0x1234,prior=trial%4?binding:0x5678;
  unsigned flags=trial%512,resource_flags=trial%8,enabled=(trial/3)%2;
  unsigned alpha=(trial%5==0)?255:(trial%5==1)?0:(trial%5==2)?128:next()%256;
  if(trial%37==0)alpha=0x100;
  if(trial%37==1)alpha=0x1ff;
  int empty_quad=family!=0&&trial%23==0;
  MEM32(0x53e0b8)=0x601000;MEM32(0x60100c)=0x602000;
  MEM32(0x602008)=0;MEM32(0x60200c)=0;
  MEM32(0x602018)=320;MEM32(0x60201c)=240;
  MEM32(0x600000)=0x610000;MEM16(0x610000)=64;MEM16(0x610002)=64;
  MEM16(0x610004)=0;MEM8(0x610006)=resource_flags;MEM16(0x60fffa)=0;
  memset(hle_ptr(0x5429e0),0,72);MEM32(0x5429e0+0x44)=0;
  real_float(0x5429e0+0x1c,64.f);real_float(0x5429e0+0x20,64.f);
  real_float(0x5429e0+0x24,0.f);real_float(0x5429e0+0x28,0.f);
  real_float(0x5694d0+0x10,128.f);real_float(0x5694d0+0x14,128.f);
  MEM32(0x5694d0+8)=binding;
  MEM32(0x579604)=enabled;MEM32(0x5796a0)=trial%2;MEM32(0x5429c8)=trial%13?27:33;
  MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
  MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
  MEM32(0x579684)=0;MEM32(0x579688)=0;MEM32(0x579640)=prior;
  MEM32(0x57963c)=cache;MEM32(0x579644)=next();g_fp_top=0;g_fpu_cw=0x037f;
  gp_engine_ui_material_input in={0};in.entry=entries[family];in.emits_quad=!empty_quad;
  in.cache_word=cache;in.bound_texture=prior;in.texture_binding=binding;
  in.resource_flags6=resource_flags;in.opacity_enabled=enabled;in.alpha=alpha;
  in.sprite_flags=flags;in.alpha_capability=MEM32(0x5796a0);
  in.alpha_state_id=MEM32(0x5429c8);
  gp_engine_ui_material_result native;char error[256];
  assert(gp_engine_ui_material_events(&in,&native,error,sizeof error));
  eax=0x600000;edx=0;ebx=0;ecx=16;
  esi=0x1234;edi=0x5678;ebp=0x9abc;esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
  MEM32(esp+4)=16;MEM32(esp+8)=empty_quad?400:16;MEM32(esp+12)=16;
  if(family==0)MEM32(esp+16)=alpha;
  if(family==1)MEM32(esp+16)=flags;
  if(family==2){MEM32(esp+16)=10;MEM32(esp+20)=20;MEM32(esp+24)=30;MEM32(esp+28)=alpha;}
  bodies[family]();
  assert(esp==0x700000+(family==2?32:20));
  assert(esi==0x1234&&edi==0x5678&&ebp==0x9abc&&g_fp_top==0);
  if(MEM32(0x579640)!=native.bound_texture){
   fprintf(stderr,"binding family%u trial%u flags%x resource%x empty%d original%x native%x vertices%u\n",
    family,trial,flags,resource_flags,empty_quad,MEM32(0x579640),native.bound_texture,MEM32(0x579684));abort();}
  if(MEM32(0x57963c)!=native.cache_word){
   fprintf(stderr,"cache family%u trial%u flags%x resource%x enabled%u alpha%u original%x native%x\n",
    family,trial,flags,resource_flags,enabled,alpha,MEM32(0x57963c),native.cache_word);abort();
  }
  if(empty_quad){assert(MEM32(0x579684)==0);empty++;}
  else{
   assert(MEM32(0x579684)==4);
   uint32_t packet=0x660000;assert(MEM8(packet)==8&&MEM8(packet+1)==8);
   unsigned n=MEM16(packet+2);if(n!=native.event_count){
    fprintf(stderr,"count family%u trial%u original%u native%zu\n",family,trial,n,native.event_count);abort();}
   for(unsigned i=0;i<n;i++){
    uint32_t id=MEM32(packet+4+i*8),value=MEM32(packet+8+i*8);
    if(id!=native.events[i].id||value!=native.events[i].value){
     fprintf(stderr,"event family%u trial%u i%u original(%u,%u) native(%u,%u)\n",
      family,trial,i,id,value,native.events[i].id,native.events[i].value);abort();
    }
   }
   events+=n;
  }
  cases++;
 }
 printf("PASS UI material: %u OEM cases, %u ordered events, %u clipped no-draws, cache/binding parity\n",cases,events,empty);
 free(arena);return 0;
}
'''
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--sanitize',action='store_true');p.add_argument('--report',type=Path);a=p.parse_args()
 manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
 found={}
 pat=re.compile(r'^void sub_([0-9A-F]+)\(void\) \{.*?^\}',re.M|re.S)
 for path in (ROOT/'generated').glob('recomp_*.c'):
  for match in pat.finditer(path.read_text()):
   address=int(match[1],16)
   if address in ENTRIES:
    if address in found:raise ValueError(f'Duplicate original {address:08x}')
    body=match[0]
    body=body.replace(f'    gp_native_session_require_frame(0x{address:08X}u);\n','')
    body=body.replace(f'    gp_native_engine_require_primitive(0x{address:08X}u);\n','')
    body=re.sub(r'    if \(gp_native_[^\n]+\) \{ esp \+= \d+; RECOMP_RETURN\(\); \}\n','',body,count=1)
    expected=manifest['primitive_entry_source_sha256'].get(f'0x{address:08X}')
    if expected and hashlib.sha256(body.encode()).hexdigest()!=expected:raise ValueError(f'Original body changed {address:08x}')
    found[address]=body
 if set(found)!=set(ENTRIES):raise ValueError('Missing original UI body')
 with tempfile.TemporaryDirectory(prefix='gp-ui-material-') as directory:
  d=Path(directory);source=d/'oracle.c';native=d/'native.o';binary=d/'oracle'
  source.write_text(PREFIX+'\n'.join(found[e] for e in ENTRIES)+MAIN)
  flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if a.sanitize else []
  subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-O1','-UNDEBUG',
   '-I'+str(ROOT/'src/render'),'-c',str(ROOT/'src/render/engine_ui_material.c'),'-o',str(native)]+flags,check=True)
  subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
   '-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
   '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
   '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(native),'-lm','-o',str(binary)]
   +flags+(['-fno-sanitize=alignment'] if a.sanitize else []),check=True)
  env=os.environ.copy()
  if a.sanitize:
   env['ASAN_OPTIONS']='detect_leaks=0:halt_on_error=1'
   env['UBSAN_OPTIONS']='halt_on_error=1:print_stacktrace=1'
  subprocess.run([str(binary)],check=True,env=env)
 if a.report:a.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],'cases':24576,
  'sanitized':a.sanitize,'passed':True,'scope':'Ordered original UI render-state commands/cache/binding and clipped no-draw; no GL/game parity.'},indent=2)+'\n')
if __name__=='__main__':main()
