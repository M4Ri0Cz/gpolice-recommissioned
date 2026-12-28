#include "host_path_io.h"
#include "win32hle.h"
#include "bench_input.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>

enum { GP_SNAPSHOT_IMPORT_CAPACITY = 144, GP_SNAPSHOT_IMPORT_NAME_CAPACITY = 256 };
typedef struct gp_snapshot_import {
    uint32_t iat_va;
    char name[GP_SNAPSHOT_IMPORT_NAME_CAPACITY];
} gp_snapshot_import;

static uint32_t read_le(FILE *f, unsigned n) {
    uint32_t v=0;
    for(unsigned i=0;i<n;i++){int c=fgetc(f); if(c==EOF) hle_fatal("Truncated state file"); v|=(uint32_t)c<<(8*i);}
    return v;
}
uint32_t gp_load_snapshot(const char *path) {
    FILE *f=gp_host_fopen(path,"rb");
    if(!f) {perror(path); return 0;}
    char magic[8];
    if(fread(magic,1,8,f)!=8 || memcmp(magic,"GPNAT001",8)) hle_fatal("Invalid state format");
    uint32_t base=read_le(f,4),size=read_le(f,4),entry=read_le(f,4);
    uint32_t rr=read_le(f,4),rs=read_le(f,4),n=read_le(f,4);
    if(base!=0x400000 || size!=0x445000 || entry!=0x4beb4c || rr>size || rs>size-rr || n!=GP_SNAPSHOT_IMPORT_CAPACITY)
        hle_fatal("Unexpected OEM image layout");
    if(hle_vm_reserve(base,size)!=base) hle_fatal("Cannot reserve guest state");
    if(fread(hle_ptr(base),1,size,f)!=size) hle_fatal("Truncated guest state");
    /* Reject the earlier invalid extraction even when launched directly. The
     * original OEM BSS must be zero before its CRT initializers run. */
    for(uint32_t rva=0x12c000;rva<0x403600;rva++)
        if(MEM8(base+rva)) hle_fatal("Invalid nonzero OEM BSS; regenerate prepared state");
    gp_snapshot_import imports[GP_SNAPSHOT_IMPORT_CAPACITY];
    for(uint32_t i=0;i<n;i++) {
        uint32_t va=read_le(f,4),len=read_le(f,2);
        if(va<base || va>base+size-4 || !len || len>=GP_SNAPSHOT_IMPORT_NAME_CAPACITY)
            hle_fatal("Invalid import record");
        for(uint32_t previous=0;previous<i;previous++)
            if(imports[previous].iat_va==va) hle_fatal("Duplicate import IAT target");
        imports[i].iat_va=va;
        if(fread(imports[i].name,1,len,f)!=len) hle_fatal("Truncated import");
        if(memchr(imports[i].name,0,len)) hle_fatal("Invalid import name");
        imports[i].name[len]=0;
    }
    if(fgetc(f)!=EOF) hle_fatal("Unexpected trailing state bytes");
    fclose(f);
    /* Validate the complete metadata table before changing any guest IAT. */
    hle_module_add("C:\\gpolice.exe",base,rr,rs,1);
    hle_vm_pin(base,size);
    for(uint32_t i=0;i<n;i++) {
        const char *name=imports[i].name;
        if (!hle_resolve(name)) fprintf(stderr,"[gpolice] Missing import: %s\n",name);
        /* Unknown-shim diagnostics retain the string for the process lifetime. */
        uint32_t bench=gp_bench_import(name);
        MEM32(imports[i].iat_va)=bench?bench:hle_resolve_or_stub(strdup(name));
    }
    fprintf(stderr,"[gpolice] Prepared data loaded; %u imports, no PE execution\n",n);
    return entry;
}
