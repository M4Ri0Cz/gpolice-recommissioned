#include "hud_geometry.h"
#include "../host_path_io.h"
/* Approved HUD pack. GPU replacement never changes OEM resource bytes/metadata. */
typedef struct {
    uint64_t hash;
    uint32_t handle,w,h,flags,hw,hh,pad,atlas,bytes,glyph_count;
    gp_hud_glyph glyph[64];
    const uint8_t *pixels;
} gp_hud_art;
static gp_hud_art hud_art[64];
static unsigned hud_art_count;
static unsigned hud_art_intensity=50;
void gp_hud_art_set_intensity(unsigned percent){hud_art_intensity=percent>100?100:percent;}
/* Blend premultiplied light, then return straight-alpha pixels for the existing
 * sampler. At zero retain the exact antialiased core; 50 is authored glow. */
static void hud_art_mix(uint8_t *out,const uint8_t *glow,const uint8_t *core,size_t bytes){
    for(size_t i=0;i<bytes;i+=4){
        if(!hud_art_intensity){memmove(out+i,core+i,4);continue;}
        int ca=core[i+3],ga=glow[i+3];
        int alpha=ca*50+(ga-ca)*(int)hud_art_intensity;
        if(alpha<0)alpha=0;if(alpha>12750)alpha=12750;
        for(unsigned k=0;k<3;k++){
            int light=core[i+k]*ca*50+(glow[i+k]*ga-core[i+k]*ca)*(int)hud_art_intensity;
            int value=alpha?(light+alpha/2)/alpha:0;
            out[i+k]=(uint8_t)(value<0?0:value>255?255:value);
        }
        out[i+3]=(uint8_t)((alpha+25)/50);
    }
}
static uint8_t *hud_art_data;
static void hud_art_free(void){free(hud_art_data);hud_art_data=NULL;hud_art_count=0;}
int gp_hud_art_enabled(void){return hud_art_count!=0;}
static int hud_handle_allowed(uint32_t handle){
    if(handle<0x514d50u||handle>0x514e38u||(handle&3))return 0;
    unsigned id=7064+(handle-0x514d50u)/4;
    return id!=7065&&id!=7104&&!(id>=7085&&id<=7088)&&!(id>=7108&&id<=7111);
}
int gp_hud_art_configure(const char *path){
    hud_art_free();
    const char *off=getenv("GP_HUD_PHOSPHOR");if(off&&!strcmp(off,"0"))return 0;
    FILE *f=path?gp_host_fopen(path,"rb"):NULL;if(!f)return 0;
    if(fseek(f,0,SEEK_END)){fclose(f);return 0;}
    long length=ftell(f);rewind(f);
    if(length<12||length>256*1024*1024){fclose(f);return 0;}
    uint8_t *data=malloc((size_t)length);if(!data){fclose(f);return 0;}
    size_t got=fread(data,1,(size_t)length,f);fclose(f);
    if(got!=(size_t)length||memcmp(data,"GPHUD004",8)){free(data);return 0;}
    unsigned count=le32(data+8);size_t at=12,compact=0,offsets[64];
    if(!count||count>64)goto invalid;
    for(unsigned i=0;i<count;i++){
        if(at>(size_t)length||48>(size_t)length-at)goto invalid;
        const uint8_t *p=data+at;
        gp_hud_art e={.hash=(uint64_t)le32(p)|((uint64_t)le32(p+4)<<32),
            .handle=le32(p+8),.w=le32(p+12),.h=le32(p+16),.flags=le32(p+20),
            .hw=le32(p+24),.hh=le32(p+28),.pad=le32(p+32),.atlas=le32(p+36),.bytes=le32(p+40),.glyph_count=le32(p+44)};
        at+=48;
        if(!hud_handle_allowed(e.handle)||!e.w||!e.h||e.w>128||e.h>128||
           e.pad!=4||e.atlas>1||!e.hw||!e.hh||e.hw>4096||e.hh>4096||
           (!e.atlas&&(e.hw!=(e.w+8)*8||e.hh!=(e.h+8)*8))||
           e.glyph_count>64||((e.glyph_count!=0)!=(e.atlas!=0))||
           e.bytes!=(size_t)e.hw*e.hh*4||e.bytes>(size_t)length-at)goto invalid;
        for(unsigned j=0;j<i;j++)if(hud_art[j].handle==e.handle)goto invalid;
        if((size_t)e.glyph_count*48>(size_t)length-at)goto invalid;
        for(unsigned g=0;g<e.glyph_count;g++){
            const uint8_t *q=data+at;gp_hud_glyph *c=&e.glyph[g];
            *c=(gp_hud_glyph){le32(q),le32(q+4),le32(q+8),le32(q+12),le32(q+16),le32(q+20),le32(q+24),le32(q+28),{0}};
            for(unsigned k=0;k<4;k++){uint32_t bits=le32(q+32+4*k);memcpy(&c->ink[k],&bits,4);}
            if(!gp_hud_glyph_valid(c,e.w,e.h,e.hw,e.hh))goto invalid;
            for(unsigned k=0;k<g;k++){
                gp_hud_glyph *b=&e.glyph[k];
                if((c->sx==b->sx&&c->sy==b->sy&&c->sw==b->sw&&c->sh==b->sh)||
                   (c->x<b->x+b->w&&b->x<c->x+c->w&&c->y<b->y+b->h&&b->y<c->y+c->h))goto invalid;
            }
            at+=48;
        }
        if((size_t)e.bytes*2>(size_t)length-at)goto invalid;
        offsets[i]=compact;
        hud_art_mix(data+compact,data+at,data+at+e.bytes,e.bytes);
        compact+=e.bytes;at+=(size_t)e.bytes*2;hud_art[i]=e;
    }
    if(at!=(size_t)length)goto invalid;
    /* Metadata is already copied. Discard the second plane after startup blend;
     * retain only the same single RGBA plane used by existing GPU uploads. */
    uint8_t *small=realloc(data,compact);if(small)data=small;
    for(unsigned i=0;i<count;i++)hud_art[i].pixels=data+offsets[i];
    hud_art_data=data;hud_art_count=count;
    static int registered;if(!registered){atexit(hud_art_free);registered=1;}
    fprintf(stderr,"[hud-phosphor] Loaded %u reviewed HUD textures; cockpit and target symbols excluded\n",count);
    return 1;
invalid:free(data);return 0;
}
static const gp_hud_art *hud_art_match(uint32_t handle,const gp_engine_image *im,const gp_engine_blob *bitmap){
    if(!bitmap||!bitmap->data||bitmap->size<12)return NULL;
    for(unsigned i=0;i<hud_art_count;i++){
        const gp_hud_art *e=&hud_art[i];
        if(e->handle!=handle)continue;
        uint64_t hash=UINT64_C(0xcbf29ce484222325);
        for(size_t j=12;j<bitmap->size;j++)hash=(hash^bitmap->data[j])*UINT64_C(0x100000001b3);
        int match=e->w==im->width&&e->h==im->height&&e->flags==im->flags&&hash==e->hash;
        if(!match&&getenv("GP_HUD_TRACE"))fprintf(stderr,"[hud-mismatch] handle=%08x source=%ux%u flags=%x expected=%ux%u flags=%x hash=%016llx expected=%016llx\n",handle,im->width,im->height,im->flags,e->w,e->h,e->flags,(unsigned long long)hash,(unsigned long long)e->hash);
        return match?e:NULL;
    }
    return NULL;
}
