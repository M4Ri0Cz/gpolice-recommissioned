#include "../host_path_io.h"
/* High-resolution text replaces only exact original decoded atlas identities.
 * Logical dimensions stay in engine_texture; only native GPU pixels grow. */
typedef struct {uint64_t hash;unsigned w,h,hw,hh,bytes;const uint8_t *pixels;} gp_menu_font;
static gp_menu_font menu_fonts[128];
static unsigned menu_font_count;
static uint8_t *menu_font_data;
static void menu_fonts_free(void){free(menu_font_data);menu_font_data=NULL;menu_font_count=0;}
int gp_menu_fonts_configure(const char *path){
    menu_fonts_free();
    FILE *f=path?gp_host_fopen(path,"rb"):NULL;if(!f)return 0;
    if(fseek(f,0,SEEK_END)){fclose(f);return 0;}
    long length=ftell(f);rewind(f);
    if(length<12||length>64*1024*1024){fclose(f);return 0;}
    uint8_t *data=malloc((size_t)length);
    if(!data){fclose(f);return 0;}
    size_t got=fread(data,1,(size_t)length,f);fclose(f);
    if(got!=(size_t)length||memcmp(data,"GPFONT01",8)){free(data);return 0;}
    unsigned count=le32(data+8);size_t at=12;
    if(!count||count>128){free(data);return 0;}
    for(unsigned i=0;i<count;i++){
        if(at>(size_t)length||28>(size_t)length-at)goto invalid;
        const uint8_t *p=data+at;
        gp_menu_font e={(uint64_t)le32(p)|((uint64_t)le32(p+4)<<32),
            le32(p+8),le32(p+12),le32(p+16),le32(p+20),le32(p+24),NULL};
        at+=28;
        if(!e.w||!e.h||e.w>128||e.h>128||e.hw<e.w||e.hh<e.h||
           e.hw>2048||e.hh>2048||e.bytes!=(size_t)e.hw*e.hh*4||
           e.bytes>(size_t)length-at)goto invalid;
        e.pixels=data+at;at+=e.bytes;menu_fonts[i]=e;
    }
    if(at!=(size_t)length)goto invalid;
    menu_font_data=data;menu_font_count=count;
    static int cleanup_registered;
    if(!cleanup_registered){atexit(menu_fonts_free);cleanup_registered=1;}
    fprintf(stderr,"[menu-fonts] Loaded %u high-resolution text textures\n",count);
    return 1;
invalid:free(data);return 0;
}
static const gp_menu_font *menu_font_match(const gp_engine_image *image){
    if(!menu_font_count||image->width>128||image->height>128)return NULL;
    uint64_t hash=UINT64_C(0xcbf29ce484222325);
    for(size_t i=0;i<image->bytes;i++)hash=(hash^image->rgba[i])*UINT64_C(0x100000001b3);
    for(unsigned i=0;i<menu_font_count;i++)
        if(menu_fonts[i].hash==hash&&menu_fonts[i].w==image->width&&menu_fonts[i].h==image->height)
            return &menu_fonts[i];
    return NULL;
}
