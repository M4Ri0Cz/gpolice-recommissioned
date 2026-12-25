/* Start-up check of the HD presentation packs (docs/GRAPHICS-MENU.md#hd-presentation).
 * The formats are the loaders' own: render/hud_art.inc (GPHUD004),
 * render/frontend_art.c (GPMENU01), render/menu_fonts.inc (GPFONT01) and
 * render/crt_renderer.inc (GPCRT01). */
#include "presentation_packs.h"
#include "config.h"
#include "../../shared/readonly_file.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int seek(FILE *f,uint64_t at){
#ifdef _WIN32
    return at<=INT64_MAX&&!_fseeki64(f,(__int64)at,SEEK_SET);
#else
    return at<=INT64_MAX&&!fseeko(f,(off_t)at,SEEK_SET);
#endif
}

/* Walk records without reading pixels. Each format ends exactly at the file's end. */
static int hud_valid(FILE *f,uint64_t length){
    uint8_t h[12],e[48];
    if(length<12||length>256u*1024*1024||fread(h,1,12,f)!=12||memcmp(h,"GPHUD004",8))return 0;
    uint32_t count=le32(h+8);uint64_t at=12;
    if(!count||count>64)return 0;
    for(uint32_t i=0;i<count;i++){
        if(!seek(f,at)||length-at<48||fread(e,1,48,f)!=48)return 0;
        uint64_t bytes=le32(e+40),glyphs=le32(e+44),w=le32(e+12),h2=le32(e+16),hw=le32(e+24),hh=le32(e+28);
        if(!w||!h2||w>128||h2>128||glyphs>64||!hw||!hh||hw>4096||hh>4096||bytes!=hw*hh*4)return 0;
        at+=48+glyphs*48+bytes*2;
        if(at>length)return 0;
    }
    return at==length;
}
static int menus_valid(FILE *f,uint64_t length){
    static const uint32_t ids[]={1422,1434,1454,6935,1464,2037};
    uint8_t h[12],e[20];
    if(fread(h,1,12,f)!=12||memcmp(h,"GPMENU01",8))return 0;
    uint32_t count=le32(h+8);uint64_t at=12;
    if(count<4||count>6)return 0;
    for(uint32_t i=0;i<count;i++){
        if(!seek(f,at)||length-at<20||fread(e,1,20,f)!=20)return 0;
        uint64_t w=le32(e+4),h2=le32(e+8),bytes=le32(e+12);
        if(le32(e)!=ids[i]||w<640||w>4096||h2<480||h2>3072||bytes!=w*h2*4||(ids[i]==2037&&(w!=1536||h2!=1024)))return 0;
        at+=20+bytes;
        if(at>length)return 0;
    }
    return at==length;
}
static int fonts_valid(FILE *f,uint64_t length){
    uint8_t h[12],e[28];
    if(length<12||length>64u*1024*1024||fread(h,1,12,f)!=12||memcmp(h,"GPFONT01",8))return 0;
    uint32_t count=le32(h+8);uint64_t at=12;
    if(!count||count>128)return 0;
    for(uint32_t i=0;i<count;i++){
        if(!seek(f,at)||length-at<28||fread(e,1,28,f)!=28)return 0;
        uint64_t w=le32(e+8),h2=le32(e+12),hw=le32(e+16),hh=le32(e+20),bytes=le32(e+24);
        if(!w||!h2||w>128||h2>128||hw<w||hh<h2||hw>2048||hh>2048||bytes!=hw*hh*4)return 0;
        at+=28+bytes;
        if(at>length)return 0;
    }
    return at==length;
}
static int monitor_valid(FILE *f,uint64_t length){
    uint8_t h[20];
    return length==20+2773ull*1191*3&&fread(h,1,20,f)==20&&!memcmp(h,"GPCRT01\0",8)&&
           le32(h+8)==2773&&le32(h+12)==1191&&le32(h+16)==0xa31cd9b1u;
}
int gp_presentation_probe(int pack,const char *path){
    if(pack==GP_PACK_HUD){const char *off=getenv("GP_HUD_PHOSPHOR");if(off&&!strcmp(off,"0"))return GP_PACK_OFF;}
    if(!path||!*path)return GP_PACK_MISSING;
    FILE *f=gp_readonly_stream(path);
    if(!f)return errno==ENOENT||errno==ENOTDIR?GP_PACK_MISSING:GP_PACK_DAMAGED;
#ifdef _WIN32
    struct _stat64 st;
    int bad=_fstat64(_fileno(f),&st)||(st.st_mode&_S_IFMT)!=_S_IFREG;
#else
    struct stat st;
    int bad=fstat(fileno(f),&st)||!S_ISREG(st.st_mode);
#endif
    if(bad||st.st_size<0){fclose(f);return GP_PACK_DAMAGED;}
    const uint64_t length=(uint64_t)st.st_size;
    int ok=pack==GP_PACK_HUD?hud_valid(f,length):pack==GP_PACK_MENUS?menus_valid(f,length):
           pack==GP_PACK_FONTS?fonts_valid(f,length):pack==GP_PACK_MONITOR?monitor_valid(f,length):0;
    fclose(f);
    return ok?GP_PACK_PRESENT:GP_PACK_DAMAGED;
}
