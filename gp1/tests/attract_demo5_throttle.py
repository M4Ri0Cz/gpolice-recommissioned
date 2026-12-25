#!/usr/bin/env python3
"""Independently execute OEM throttle bytes for shipped demo 5, without rendering.

Requires the checkout's optional Unicorn environment and privately owned media.
No game files, settings or running processes are changed. This verifies throttle
intent, not the complete route or collision solver.
"""
import argparse,bisect,hashlib,json,struct,sys
from pathlib import Path
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EAX,UC_X86_REG_EBX,UC_X86_REG_ECX,UC_X86_REG_EDX,UC_X86_REG_EBP,UC_X86_REG_EIP
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from bloom_resources import Resources
SNAPSHOT_SHA='26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64'

def main():
 ap=argparse.ArgumentParser(description=__doc__)
 ap.add_argument('--snapshot',type=Path,default=ROOT/'local/original-v2.gpn')
 ap.add_argument('--data',type=Path,default=ROOT/'local/oem-disc')
 ap.add_argument('--samples',type=Path)
 ap.add_argument('--report',type=Path)
 a=ap.parse_args();raw=a.snapshot.read_bytes()
 if hashlib.sha256(raw).hexdigest()!=SNAPSHOT_SHA:raise ValueError('Unsupported OEM startup snapshot')
 data,_=Resources(a.data).get(12380)
 if len(data)!=32770:raise ValueError('Unexpected Demo5 resource size')
 u=Uc(UC_ARCH_X86,UC_MODE_32);u.mem_map(0x400000,0x400000)
 u.mem_write(0x400000,raw[32:32+0x110000])
 # OEM player initialization 440554..44056D: zero demand, state 7, mode 3.
 u.mem_write(0x60017f,bytes([7,3]));u.mem_write(0x5324bc,bytes(4))
 records=list(struct.iter_unpack('<II',data[:32768]));states={}
 for t,mask in records:
  assert 0<t<=75000 and (not states or t>next(reversed(states)))
  for reg,val in [(UC_X86_REG_EAX,0x600000),(UC_X86_REG_ECX,0x600000),(UC_X86_REG_EDX,mask),(UC_X86_REG_EBX,t),(UC_X86_REG_EBP,0x700000)]:u.reg_write(reg,val)
  # Caller 440B46..440B8C: exactly one hover direction enables vertical flight.
  u.mem_write(0x531230,struct.pack('<I',int((mask&0x48) in (8,0x40))))
  u.mem_write(0x700076,struct.pack('<II',mask,t))
  u.emu_start(0x4422b1,0x442683,count=1000)
  assert u.reg_read(UC_X86_REG_EIP)==0x442683
  states[t]=[struct.unpack('<h',u.mem_read(0x60017b,2))[0],u.mem_read(0x600180,1)[0]]
  # Caller 440EF0..440EF3 commits the previous action mask after flight.
  u.mem_write(0x600159,struct.pack('<I',mask))
 assert len(states)==4096 and next(reversed(states))==74576
 assert states[65257]==[0,3] and all(v==[0,3] for t,v in states.items() if t>=65257)
 result={'scope':'Original x86 throttle block, Demo5 input stream; not full physics/route equivalence',
         'snapshot_sha256':SNAPSHOT_SHA,'resource_id':12380,'resource_sha256':hashlib.sha256(data).hexdigest(),
         'block_start':'0x4422b1','block_end_exclusive':'0x442683',
         'block_sha256':hashlib.sha256(raw[32+0x422b1:32+0x42683]).hexdigest(),
         'record_count':len(states),'final_neutral_interval_ms':[65257,74576]}
 if a.samples:
  times=list(states);exact=adjacent=late=0;failures=[]
  for line in a.samples.read_text().splitlines():
   s=json.loads(line)['state'];t=s['simulation_time_509e90']
   if not s.get('replay_flag') or s.get('attract_index')!=5 or t not in states:continue
   if 'throttle_demand_i16' in s:actual=[s['throttle_demand_i16'],s['throttle_mode']]
   elif 'thrust' in s:actual=[s['thrust'][0],s['thrust'][-1]]
   else:continue
   if actual==states[t]:exact+=1
   else:
    i=bisect.bisect_left(times,t)
    # The observer reads time, then aircraft state, then cursor. Bracket only
    # records consumed between those reads, plus the preceding in-flight step.
    end=max(i+1,(s.get('cursor',8*(i+1))+7)//8)
    if end-i<=8 and actual in [states[v] for v in times[max(0,i-1):end]]:adjacent+=1
    else:failures.append({'time':t,'observed':actual,'expected':states[t]})
   if t>=66000:
    assert actual==[0,3];late+=1
  assert exact+adjacent>=300 and late>=30,'Incomplete sampled playback'
  result.update(native_samples_exact=exact,native_samples_bracketed=adjacent,late_neutral_samples=late,failures=failures)
  assert not failures,failures
 result['passed']=True
 if a.report:a.report.write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps(result,indent=2))
if __name__=='__main__':main()
