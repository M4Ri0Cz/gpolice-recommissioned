#!/usr/bin/env python3
"""Extract private initial guest state; executable is required only here.

No original file is modified. AUTO contains constants/tables mixed with code,
so raw section bytes are retained as non-executable DATA pending a proven
code/data partition. All instruction execution is from compiled C dispatch.
"""
import argparse, hashlib, json, pathlib, struct
import pefile

EXPECTED='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
ap=argparse.ArgumentParser()
ap.add_argument('exe',type=pathlib.Path)
ap.add_argument('output',type=pathlib.Path)
args=ap.parse_args()
raw=args.exe.read_bytes()
if hashlib.sha256(raw).hexdigest()!=EXPECTED:
    raise SystemExit('Unsupported original executable hash; expected OEM v1.19.2')
pe=pefile.PE(data=raw)
image=bytearray(pe.OPTIONAL_HEADER.SizeOfImage)
# Module/resource code may inspect headers; these remain data, never executable.
image[:pe.OPTIONAL_HEADER.SizeOfHeaders]=raw[:pe.OPTIONAL_HEADER.SizeOfHeaders]
for s in pe.sections:
    start=s.VirtualAddress
    # Watcom puts the BSS allocation size in SizeOfRawData while its file
    # pointer is zero. pefile.get_data() then returns bytes from the EXE header;
    # copying those would populate zero-initialized globals with machine code.
    if s.Characteristics & 0x80:  # IMAGE_SCN_CNT_UNINITIALIZED_DATA
        continue
    off=s.PointerToRawData
    size=s.SizeOfRawData
    if size and (not off or off+size>len(raw)):
        raise SystemExit('Invalid initialized section file range')
    content=raw[off:off+size]
    if start+len(content)>len(image): raise SystemExit('Section outside image')
    image[start:start+len(content)]=content
imports=[]
for dll in pe.DIRECTORY_ENTRY_IMPORT:
    for i in dll.imports:
        imports.append({'address':i.address,'name':i.name.decode() if i.name else dll.dll.decode().lower()+'#'+str(i.ordinal)})
rsrc=pe.OPTIONAL_HEADER.DATA_DIRECTORY[2]
header=struct.pack('<8s6I',b'GPNAT001',pe.OPTIONAL_HEADER.ImageBase,len(image),
    pe.OPTIONAL_HEADER.ImageBase+pe.OPTIONAL_HEADER.AddressOfEntryPoint,rsrc.VirtualAddress,rsrc.Size,len(imports))
body=bytearray(header)+image
for i in imports:
    name=i['name'].encode()
    body+=struct.pack('<IH',i['address'],len(name))+name
args.output.parent.mkdir(parents=True,exist_ok=True)
with args.output.open('xb') as f:f.write(body)
manifest={'source_sha256':EXPECTED,'snapshot_sha256':hashlib.sha256(body).hexdigest(),
 'format':'GPNAT001','bytes':len(body),'imports':imports,'note':'Private extracted image data; never redistribute. Original instruction bytes are not executed.'}
args.output.with_suffix('.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps({k:v for k,v in manifest.items() if k!='imports'},indent=2))
