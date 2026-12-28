#include "host_path_io.h"
/* Native C036 port: no patches, relocated pointers or borrowed allocations. */
#include "resource_overrides.h"
#include <stdio.h>
#include <string.h>
struct Spec {uint32_t id,size,crc; uint8_t header[12]; const uint32_t *loc; unsigned count;};
#include "resource_override_catalog.h"
#define COUNT (sizeof(specs)/sizeof(specs[0]))
#define PACK_LIMIT (12u+COUNT*(16u+8204u))
static uint8_t replacement[COUNT][8204],present[COUNT];
int gp_resource_overrides_active(void){for(unsigned i=0;i<COUNT;i++)if(present[i])return 1;return 0;}
static uint32_t word(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t crc32(const uint8_t *p,size_t n){
    uint32_t c=~0u;while(n--){c^=*p++;for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&(0u-(c&1)));}return ~c;
}
int gp_resource_overrides_load(const void *data,size_t size){
    memset(present,0,sizeof present);
    if(!data||size<12||size>PACK_LIMIT)return 0;
    const uint8_t *p=data;uint32_t count=word(p+8);
    if(memcmp(p,"GPBMP001",8)||!count||count>COUNT)return 0;
    size_t offset=12;uint8_t staged[COUNT]={0};
    for(unsigned k=0;k<count;k++){
        if(size-offset<16)return 0;
        uint32_t id=word(p+offset),length=word(p+offset+4),original_crc=word(p+offset+8),new_crc=word(p+offset+12);offset+=16;
        unsigned i;for(i=0;i<COUNT&&specs[i].id!=id;i++){}
        if(i==COUNT||staged[i]||length!=specs[i].size||original_crc!=specs[i].crc||length>size-offset)return 0;
        if(memcmp(p+offset,specs[i].header,12)||crc32(p+offset,length)!=new_crc)return 0;
        memcpy(replacement[i],p+offset,length);staged[i]=1;offset+=length;
    }
    if(offset!=size)return 0;
    memcpy(present,staged,sizeof present);return 1;
}
int gp_resource_overrides_configure(int enabled,const char *path){
    memset(present,0,sizeof present);if(!enabled)return 1;
    FILE *f=path?gp_host_fopen(path,"rb"):NULL;
    if(!f){fprintf(stderr,"[resources] Optional override pack unavailable; using original resources\n");return 0;}
    uint8_t bytes[PACK_LIMIT+1];size_t size=fread(bytes,1,sizeof bytes,f);int valid=!ferror(f)&&size<=PACK_LIMIT;
    if(fclose(f))valid=0;
    if(!valid||!gp_resource_overrides_load(bytes,size)){
        fprintf(stderr,"[resources] Invalid optional override pack; using original resources\n");return 0;
    }
    fprintf(stderr,"[resources] Validated optional same-size font bitmap pack\n");return 1;
}
int gp_resource_overrides_apply(const uint32_t h[5],void *payload,size_t size){
    if(!h||!payload||h[4]||h[1]!=size)return 0;
    for(unsigned i=0;i<COUNT;i++)if(present[i]&&specs[i].size==size){
        const struct Spec *s=&specs[i];
        for(unsigned j=0;j<s->count;j++)if(h[0]==s->loc[j]){
            if(memcmp(payload,s->header,12)||crc32(payload,size)!=s->crc)return 0;
            memcpy(payload,replacement[i],size);return 1;
        }
    }
    return 0;
}
