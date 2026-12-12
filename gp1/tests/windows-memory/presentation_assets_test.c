/* Real readers/store with a recording render sink; no window, GPU or audio. */
#include "render/frontend_art.h"
#include "render/engine_texture.h"
#include "config_store.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
/* Exercise the unchanged production parser, not a second font decoder. */
#include "render/menu_fonts.inc"
static unsigned uploads, draws, releases;
uint32_t gp_render_texture_rgba(int w,int h,const uint8_t *pixels,size_t bytes,int nearest) {
    assert(w>=640&&h>=480&&pixels&&bytes==(size_t)w*h*4&&!nearest);
    return ++uploads;
}
int gp_render_texture_release(uint32_t id) {assert(id);++releases;return 1;}
const char *gp_render_error(void) {return "recording sink";}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *v,size_t count,const uint32_t *indices,size_t n) {
    assert(kind==GP_RENDER_UI&&texture&&v&&count==4&&indices&&n==6);
    assert(v[0].x>=0&&v[0].y>=0&&v[2].x<=1280&&v[2].y<=720);
    ++draws;return 1;
}
static void check_style(const GPConfig *config,const char *style) {
    assert(!strcmp(gp_config_string(config,"Frontend","Style"),style));
    assert(gp_config_int(config,"Frontend","Enabled")==!!strcmp(style,"original"));
    assert(gp_config_int(config,"CRT","Enabled")==!strcmp(style,"recommissioned"));
}
int main(int argc,char **argv) {
    assert(argc==4);char error[256];
    if(!strcmp(argv[1],"assets")) {
        gp_frontend_art *art=gp_frontend_art_load(argv[2],error,sizeof error);
        assert(art&&!error[0]);
        const unsigned ids[]={1422,1434,1454,6935,1464,2037};
        for(unsigned i=0;i<6;++i) {
            unsigned w,h;assert(gp_frontend_art_dimensions(art,ids[i],&w,&h));
            assert(w==(i==0?1447u:i==5?1536u:1448u));
            assert(h==(i==0?1087u:i==5?1024u:1086u));
            if(i<5){assert(gp_frontend_art_draw(art,ids[i])==1);assert(gp_frontend_art_draw(art,ids[i])==1);}
        }
        assert(!gp_frontend_art_draw(art,1430));
        assert(gp_frontend_art_loading_draw(art,0x51d2c4,1280,720,1280,720)==1);
        assert(uploads==6&&draws==11);gp_frontend_art_destroy(art);assert(releases==6);
        assert(gp_menu_fonts_configure(argv[3])&&menu_font_count==99);
        gp_engine_image unmatched={.width=129,.height=1};assert(!menu_font_match(&unmatched));
        assert(!gp_menu_fonts_configure(NULL)&&!menu_font_count);
        puts("PASS: six manifest-sized masters, native loading crop, upload cache/release, original fallback and 99 production font entries; recording sink only");
        return 0;
    }
    GPConfig config;gp_config_defaults(&config);
    assert(!gp_config_read(&config,argv[2],error,sizeof error));
    if(!strcmp(argv[1],"write-style")) {
        GPConfigChange change={"Frontend","Style",argv[3]};GPConfig merged;
        assert(!gp_config_store(argv[2],&config,&change,1,&merged,error,sizeof error));
        check_style(&merged,argv[3]);
    } else {assert(!strcmp(argv[1],"inspect-style"));check_style(&config,argv[3]);}
    printf("PASS: %s Frontend.Style=%s\n",argv[1],argv[3]);return 0;
}
