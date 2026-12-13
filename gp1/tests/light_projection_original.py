"""Replay the owned OEM range setup and projection instructions in Unicorn.

No renderer, files written by the guest, or game process. The changed CMP
immediates exist only in the emulator's private memory. They stand for the
native range helper; all shift/multiply/divide/store instructions stay OEM.
"""
import argparse,hashlib,struct
import pefile
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX,UC_X86_REG_EBX,UC_X86_REG_ECX,UC_X86_REG_EBP
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
def signed(v):return (v+2**31)%2**32-2**31
def machine(raw):
    pe=pefile.PE(data=raw);u=Uc(UC_ARCH_X86,UC_MODE_32);u.mem_map(0x400000,0x600000)
    for s in pe.sections:
        if s.SizeOfRawData:u.mem_write(pe.OPTIONAL_HEADER.ImageBase+s.VirtualAddress,s.get_data())
    u.mem_map(0x10000000,0x10000);u.reg_write(UC_X86_REG_EBP,0x10008000)
    return u
def w(u,a,v):u.mem_write(a,struct.pack('<I',v&0xffffffff))
def r(u,a):return struct.unpack('<I',u.mem_read(a,4))[0]
def limit(f):return min(6500000,(2**31-1)//abs(f)-32768) if f else 6500000
def setup(raw,focal,x,y,corrected,model=False):
    u=machine(raw)
    w(u,0x53dfd8,x);w(u,0x53dfc8,y)
    if model:
        u.mem_write(0x53e06a,b'\0\0');u.mem_write(0x53e062,b'\0\0')
    u.mem_write(0x53e05c,struct.pack('<hh',focal,focal))
    if corrected:
        for pc in ((0x487ecf,0x487f14) if model else (0x48f184,0x48f1c9)):
            assert bytes(u.mem_read(pc,5))==b'\x3d'+struct.pack('<I',6500000)
            u.mem_write(pc+1,struct.pack('<I',limit(focal)))
    u.emu_start(0x487ec5 if model else 0x48f16a,0x487f70 if model else 0x48f225,count=10000)
    return u
def project(u,x,y,depth):
    record=0x900000
    u.mem_write(record,b'\0'*32);u.mem_write(record+24,struct.pack('<hhh',x,y,0))
    w(u,0x53e010,depth);w(u,0x53e018,0x901000);w(u,0x53e030,0x901100)
    u.mem_write(0x90104a,struct.pack('<H',4096))
    u.reg_write(UC_X86_REG_EAX,0);u.reg_write(UC_X86_REG_EBX,record);u.reg_write(UC_X86_REG_ECX,record)
    u.emu_start(0x4892ce,0x48937e,count=1000)
    return struct.unpack('<hh',u.mem_read(record,4))
def main(exe):
    raw=exe.read_bytes();assert hashlib.sha256(raw).hexdigest()==SHA
    # Exact first captured translation recovered uniquely from the odd focal
    # product modulo 2^32, then replayed through its original instructions.
    original=setup(raw,1919,1119671,0,False)
    assert signed(r(original,0x53dfd8))==-2146318647
    a,b=project(original,-1869,0,2242926),project(original,1868,0,2242926)
    assert (a[0],b[0])==(478,-478),(a,b)
    fixed=setup(raw,1919,1119671,0,True)
    a,b=project(fixed,-1869,0,2242926),project(fixed,1868,0,2242926)
    assert abs(a[0]-b[0])<=1,(a,b)
    cases=0
    for focal in (319,1919,3839,8191):
        for sign in (-1,1):
            for axis in (0,1):
                t=[0,0];t[axis]=sign*1119671
                u=setup(raw,focal,*t,True)
                a,b=project(u,-1869,-1869,2242926),project(u,1868,1868,2242926)
                assert abs(a[axis]-b[axis])<16,(focal,sign,axis,a,b)
                if focal==319:
                    old=setup(raw,focal,*t,False)
                    assert project(old,-1869,-1869,2242926)==a
                    assert project(old,1868,1868,2242926)==b
                cases+=1
    replay_followup(exe)
    print(f'OEM instruction replay passed: captured overflow, corrected 1-pixel extent, {cases} axis/sign/focal cases')

def replay_followup(exe):
    raw=exe.read_bytes();assert hashlib.sha256(raw).hexdigest()==SHA
    locals=[(-2077,661),(901,661),(1815,958),(-1163,958)]
    old=setup(raw,3839,-557919,0,False,model=True)
    assert signed(r(old,0x53dfd8))==-2141851041
    before=[project(old,x,0,645195+z)[0] for x,z in locals]
    assert before==[1660,-1655,-1652,-1661],before
    corrected=setup(raw,3839,-557919,0,True,model=True)
    after=[project(corrected,x,0,645195+z)[0] for x,z in locals]
    assert after==[-1664,-1655,-1652,-1661],after
    overflow=setup(raw,3839,-559395,0,False,model=True)
    assert signed(r(overflow,0x53dfd8))==2147449891
    assert project(overflow,-2140,0,584348+520)[0]==1828
    safe=setup(raw,3839,-559395,0,True,model=True)
    assert project(safe,-2140,0,584348+520)[0]==-1843
    print('Follow-up frame 12707 / packet 1012: OEM 487988 + 4892CE before',before,'after',after,'; frame 10190 product-wrap case also passed')
    return before,after

if __name__=='__main__':
    from pathlib import Path
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--exe',type=Path,required=True)
    p.add_argument('--followup-only',action='store_true')
    args=p.parse_args()
    if args.followup_only:replay_followup(args.exe)
    else:main(args.exe)
