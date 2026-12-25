/* HD presentation defaults, availability and fallback (docs/GRAPHICS-MENU.md#hd-presentation).
 * Arguments: the shipped config/GPoliceNative.ini and config/GPoliceLegacy.ini.
 * Builds small packs in a private temporary folder: headers and record tables
 * are written, and the pixel areas are left as holes, which the start-up check
 * never reads. */
#define _POSIX_C_SOURCE 200809L
#include "config_store.h"
#include "graphics_settings.h"
#include "presentation_packs.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#include <direct.h>
#define fseeko _fseeki64
#define ftruncate(fd,length) _chsize_s((fd),(length))
#define mkdir(path,mode) _mkdir(path)
#define unlink _unlink
#define rmdir _rmdir
#define unsetenv(name) _putenv_s((name),"")
static int setenv(const char *name,const char *value,int overwrite){return !overwrite&&getenv(name)?0:_putenv_s(name,value);}
#else
#include <unistd.h>
#endif

static char dir[256];
static void set(GPConfig *c,const char *s,const char *k,const char *v){char e[256];assert(!gp_config_set(c,s,k,v,e,sizeof e));}
static int is(const GPConfig *c,const char *s,const char *k,const char *v){return !strcmp(gp_config_string(c,s,k),v);}
static void put32(uint8_t *p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static const char *path(const char *name){static char out[4][320];static int next;char *p=out[next++&3];snprintf(p,320,"%s/%s",dir,name);return p;}
/* Write the given blocks at their offsets, then size the file. */
static void pack(const char *name,uint64_t length,const uint8_t *const *blocks,const size_t *sizes,const uint64_t *at,int count){
    FILE *f=fopen(path(name),"wb");assert(f);
    for(int i=0;i<count;i++){assert(!fseeko(f,(off_t)at[i],SEEK_SET));assert(fwrite(blocks[i],1,sizes[i],f)==sizes[i]);}
    assert(!fflush(f));assert(!ftruncate(fileno(f),(off_t)length));fclose(f);
}
static void make_hud(const char *name,uint64_t extra){
    uint8_t h[12]="GPHUD004",e[48]={0};put32(h+8,1);
    put32(e+12,16);put32(e+16,8);put32(e+24,192);put32(e+28,128);put32(e+32,4);put32(e+40,192*128*4);
    const uint8_t *b[]={h,e};size_t s[]={12,48};uint64_t at[]={0,12};
    pack(name,12+48+2ull*192*128*4+extra,b,s,at,2);
}
static void make_menus(const char *name,unsigned count,uint64_t extra){
    static const uint32_t ids[]={1422,1434,1454,6935,1464,2037};
    uint8_t h[12]="GPMENU01",e[6][20];const uint8_t *b[7]={h};size_t s[7]={12};uint64_t at[7]={0},where=12;
    put32(h+8,count);
    for(unsigned i=0;i<count;i++){
        const uint32_t w=ids[i]==2037?1536:640,hh=ids[i]==2037?1024:480;
        memset(e[i],0,20);put32(e[i],ids[i]);put32(e[i]+4,w);put32(e[i]+8,hh);put32(e[i]+12,w*hh*4);
        b[i+1]=e[i];s[i+1]=20;at[i+1]=where;where+=20+(uint64_t)w*hh*4;
    }
    pack(name,where+extra,b,s,at,(int)count+1);
}
static void make_fonts(const char *name,uint64_t extra){
    uint8_t h[12]="GPFONT01",e[28]={0};put32(h+8,1);
    put32(e+8,12);put32(e+12,16);put32(e+16,48);put32(e+20,64);put32(e+24,48*64*4);
    const uint8_t *b[]={h,e};size_t s[]={12,28};uint64_t at[]={0,12};
    pack(name,12+28+48*64*4+extra,b,s,at,2);
}
static void make_monitor(const char *name,uint32_t crc,uint64_t extra){
    uint8_t h[20]="GPCRT01";put32(h+8,2773);put32(h+12,1191);put32(h+16,crc);
    const uint8_t *b[]={h};size_t s[]={20};uint64_t at[]={0};
    pack(name,20+2773ull*1191*3+extra,b,s,at,1);
}
static void all_present(void){for(int i=0;i<GP_PACK_COUNT;i++)gp_config_set_pack(i,GP_PACK_PRESENT);}
static void hint(const GPConfig *c,int row,const char *want){
    char got[96];int greyed=gp_graphics_hint(c,row,got,sizeof got);
    if(strcmp(got,want)){fprintf(stderr,"hint row %d: got \"%s\", want \"%s\"\n",row,got,want);abort();}
    assert(greyed==!!*want);
}
/* The derived runtime fields for a HUD and Menus choice that this system shows. */
static void shows(const GPConfig *c,int hud,int menus){
    assert(gp_config_hud_shown(c)==hud&&gp_config_menus_shown(c)==menus);
    assert(gp_config_int(c,"HUD","Remastered")==hud);
    assert(gp_config_int(c,"Frontend","Enabled")==(menus>0)&&gp_config_int(c,"CRT","Enabled")==(menus==2));
}
static GPConfig medium(void){GPConfig c;gp_config_defaults(&c);set(&c,"Native","ConfigVersion","2");assert(gp_graphics_preset(&c,2));return c;}

int main(int argc,char **argv){
    assert(argc==3);
    const char *base=getenv("TMPDIR");snprintf(dir,sizeof dir,"%s/gp-hd-presentation-XXXXXX",base&&*base?base:"/tmp");assert(mkdtemp(dir));
    unsetenv("GP_HUD_PHOSPHOR");

    /* 1. The start-up check: present, missing, damaged and switched off. */
    make_hud("hud.bin",0);make_hud("hud-long.bin",1);
    make_menus("menus.bin",6,0);make_menus("menus4.bin",4,0);make_menus("menus-short.bin",6,(uint64_t)-1);
    make_fonts("fonts.bin",0);make_fonts("fonts-long.bin",4);
    make_monitor("monitor.bin",0xa31cd9b1u,0);make_monitor("monitor-crc.bin",0x12345678u,0);make_monitor("monitor-long.bin",0xa31cd9b1u,1);
    {FILE *f=fopen(path("empty.bin"),"wb");assert(f);fclose(f);}
    assert(!mkdir(path("folder.bin"),0700));
    assert(gp_presentation_probe(GP_PACK_HUD,path("hud.bin"))==GP_PACK_PRESENT);
    assert(gp_presentation_probe(GP_PACK_MENUS,path("menus.bin"))==GP_PACK_PRESENT);
    assert(gp_presentation_probe(GP_PACK_MENUS,path("menus4.bin"))==GP_PACK_PRESENT);
    assert(gp_presentation_probe(GP_PACK_FONTS,path("fonts.bin"))==GP_PACK_PRESENT);
    assert(gp_presentation_probe(GP_PACK_MONITOR,path("monitor.bin"))==GP_PACK_PRESENT);
    for(int p=0;p<GP_PACK_COUNT;p++){
        assert(gp_presentation_probe(p,path("absent.bin"))==GP_PACK_MISSING);
        assert(gp_presentation_probe(p,path("absent/inside.bin"))==GP_PACK_MISSING);
        assert(gp_presentation_probe(p,"")==GP_PACK_MISSING&&gp_presentation_probe(p,NULL)==GP_PACK_MISSING);
        assert(gp_presentation_probe(p,path("empty.bin"))==GP_PACK_DAMAGED);
        assert(gp_presentation_probe(p,path("folder.bin"))==GP_PACK_DAMAGED);
    }
    assert(gp_presentation_probe(GP_PACK_HUD,path("hud-long.bin"))==GP_PACK_DAMAGED);
    assert(gp_presentation_probe(GP_PACK_HUD,path("fonts.bin"))==GP_PACK_DAMAGED);
    assert(gp_presentation_probe(GP_PACK_MENUS,path("menus-short.bin"))==GP_PACK_DAMAGED);
    assert(gp_presentation_probe(GP_PACK_FONTS,path("fonts-long.bin"))==GP_PACK_DAMAGED);
    assert(gp_presentation_probe(GP_PACK_MONITOR,path("monitor-crc.bin"))==GP_PACK_DAMAGED);
    assert(gp_presentation_probe(GP_PACK_MONITOR,path("monitor-long.bin"))==GP_PACK_DAMAGED);
    setenv("GP_HUD_PHOSPHOR","0",1);
    assert(gp_presentation_probe(GP_PACK_HUD,path("hud.bin"))==GP_PACK_OFF);
    assert(gp_presentation_probe(GP_PACK_MENUS,path("menus.bin"))==GP_PACK_PRESENT);
    unsetenv("GP_HUD_PHOSPHOR");
    assert(!strcmp(gp_config_pack_path(GP_PACK_HUD),"assets/hud/GPoliceHUD.bin"));
    assert(!strcmp(gp_config_pack_path(GP_PACK_MENUS),"assets/menus/GPoliceMenus.bin"));
    assert(!strcmp(gp_config_pack_path(GP_PACK_FONTS),"assets/fonts/GPoliceMenuFonts.bin"));
    assert(!strcmp(gp_config_pack_path(GP_PACK_MONITOR),"assets/monitor/GPoliceMonitor.bin"));

    /* 2. Defaults: the shipped template, first run and every preset but Original. */
    all_present();
    GPConfig c;char e[256];
    assert(!gp_config_read(&c,argv[1],e,sizeof e));
    assert(is(&c,"HUD","Style","hd")&&is(&c,"Frontend","Style","recommissioned"));shows(&c,1,2);
    assert(!gp_config_read(&c,argv[2],e,sizeof e)); /* The deliberate original look. */
    assert(is(&c,"HUD","Style","original")&&is(&c,"Frontend","Style","original"));shows(&c,0,0);
    gp_config_defaults(&c);set(&c,"Native","ConfigVersion","2");gp_config_resolve(&c);shows(&c,1,2);
    {const char *ini=path("first-run.ini");GPConfig first;assert(gp_graphics_first_run(ini,&first,e,sizeof e));
     assert(!gp_config_read(&first,ini,e,sizeof e)&&is(&first,"HUD","Style","hd")&&is(&first,"Frontend","Style","recommissioned"));shows(&first,1,2);}
    for(int p=0;p<5;p++){
        c=medium();assert(gp_graphics_preset(&c,p));
        assert(is(&c,"HUD","Style",p?"hd":"original")&&is(&c,"Frontend","Style",p?"recommissioned":"original"));shows(&c,!!p,p?2:0);
        set(&c,"Native","Renderer","legacy");assert(gp_graphics_preset(&c,p));
        assert(is(&c,"HUD","Style",p?"hd":"original")&&is(&c,"Frontend","Style",p?"hd-4x3":"original"));shows(&c,!!p,!!p);
    }
    c=medium();
    for(int row=GP_GRAPHICS_HUD;row<=GP_GRAPHICS_MENUS;row++){hint(&c,row,"");assert(!gp_graphics_disabled(&c,row)&&gp_graphics_value_available(&c,row));}

    /* 3. HUD: HD chosen with no pack, and Original chosen with the pack. */
    gp_config_set_pack(GP_PACK_HUD,GP_PACK_MISSING);gp_config_resolve(&c);
    assert(is(&c,"HUD","Style","hd"));shows(&c,0,2);
    hint(&c,GP_GRAPHICS_HUD,"HUD pack missing: assets/hud/GPoliceHUD.bin");
    assert(gp_graphics_disabled(&c,GP_GRAPHICS_HUD)&&!gp_graphics_value_available(&c,GP_GRAPHICS_HUD));
    {GPConfig old=c;assert(!gp_graphics_step(&c,GP_GRAPHICS_HUD,-1)&&!gp_graphics_step(&c,GP_GRAPHICS_HUD,1));assert(!memcmp(&old,&c,sizeof c));}
    hint(&c,GP_GRAPHICS_MENUS,"");
    /* The saved choice is never rewritten: presets and saving keep HD. */
    assert(gp_graphics_preset(&c,3)&&is(&c,"HUD","Style","hd")&&!gp_config_int(&c,"HUD","Remastered"));
    {GPConfigChange changes[64];size_t n=gp_graphics_changes(&c,changes,64);assert(n<=64);
     for(size_t i=0;i<n;i++){
         assert(strcmp(changes[i].key,"Remastered")&&!(!strcmp(changes[i].section,"Frontend")&&!strcmp(changes[i].key,"Enabled"))&&
                !(!strcmp(changes[i].section,"CRT")&&!strcmp(changes[i].key,"Enabled")));
         if(!strcmp(changes[i].section,"HUD")&&!strcmp(changes[i].key,"Style"))assert(!strcmp(changes[i].value,"hd"));
     }
     const char *ini=path("saved.ini");FILE *f=fopen(ini,"w");assert(f);fputs("[Native]\nConfigVersion = 2\n",f);fclose(f);
     GPConfig saved;assert(!gp_config_store(ini,NULL,changes,n,&saved,e,sizeof e));
     assert(is(&saved,"HUD","Style","hd")&&!gp_config_int(&saved,"HUD","Remastered"));
     /* The choice returns with the pack. */
     gp_config_set_pack(GP_PACK_HUD,GP_PACK_PRESENT);assert(!gp_config_read(&saved,ini,e,sizeof e));shows(&saved,1,2);
     f=fopen(ini,"r");assert(f);char line[128];int remastered=0;while(fgets(line,sizeof line,f))remastered|=!!strstr(line,"Remastered");fclose(f);assert(!remastered);}
    c=medium();set(&c,"HUD","Style","original");gp_config_resolve(&c);shows(&c,0,2);
    hint(&c,GP_GRAPHICS_HUD,"");assert(gp_graphics_can_step(&c,GP_GRAPHICS_HUD,1)&&gp_graphics_step(&c,GP_GRAPHICS_HUD,1));shows(&c,1,2);
    gp_config_set_pack(GP_PACK_HUD,GP_PACK_DAMAGED);set(&c,"HUD","Style","original");gp_config_resolve(&c);shows(&c,0,2);
    hint(&c,GP_GRAPHICS_HUD,"HUD pack damaged: assets/hud/GPoliceHUD.bin");assert(!gp_graphics_can_step(&c,GP_GRAPHICS_HUD,1));
    gp_config_set_pack(GP_PACK_HUD,GP_PACK_OFF);hint(&c,GP_GRAPHICS_HUD,"HUD pack switched off by GP_HUD_PHOSPHOR=0");

    /* 4. Menus: each pack, and Original chosen with every pack. */
    all_present();c=medium();
    gp_config_set_pack(GP_PACK_MONITOR,GP_PACK_MISSING);gp_config_resolve(&c);
    assert(is(&c,"Frontend","Style","recommissioned"));shows(&c,1,1);
    hint(&c,GP_GRAPHICS_MENUS,"Monitor pack missing: assets/monitor/GPoliceMonitor.bin");
    assert(!gp_graphics_disabled(&c,GP_GRAPHICS_MENUS)&&!gp_graphics_value_available(&c,GP_GRAPHICS_MENUS));
    assert(!gp_graphics_can_step(&c,GP_GRAPHICS_MENUS,1)&&gp_graphics_step(&c,GP_GRAPHICS_MENUS,-1)&&is(&c,"Frontend","Style","hd-4x3"));
    assert(gp_graphics_value_available(&c,GP_GRAPHICS_MENUS)&&!gp_graphics_can_step(&c,GP_GRAPHICS_MENUS,1));shows(&c,1,1);
    for(int missing=GP_PACK_MENUS;missing<=GP_PACK_FONTS;missing++){
        all_present();c=medium();gp_config_set_pack(missing,missing==GP_PACK_MENUS?GP_PACK_MISSING:GP_PACK_DAMAGED);gp_config_resolve(&c);
        assert(is(&c,"Frontend","Style","recommissioned"));shows(&c,1,0);
        hint(&c,GP_GRAPHICS_MENUS,missing==GP_PACK_MENUS?"Menu pack missing: assets/menus/GPoliceMenus.bin":"Menu font pack damaged: assets/fonts/GPoliceMenuFonts.bin");
        assert(gp_graphics_disabled(&c,GP_GRAPHICS_MENUS)&&!gp_graphics_can_step(&c,GP_GRAPHICS_MENUS,-1));
        set(&c,"Frontend","Style","hd-4x3");gp_config_resolve(&c);shows(&c,1,0);
    }
    all_present();c=medium();set(&c,"Frontend","Style","original");gp_config_resolve(&c);shows(&c,1,0);hint(&c,GP_GRAPHICS_MENUS,"");
    assert(gp_graphics_step(&c,GP_GRAPHICS_MENUS,1)&&is(&c,"Frontend","Style","hd-4x3"));shows(&c,1,1);
    assert(gp_graphics_step(&c,GP_GRAPHICS_MENUS,1)&&is(&c,"Frontend","Style","recommissioned"));shows(&c,1,2);

    /* 5. The legacy renderer and OpenGL below 3.0: HD 4:3, never the CRT. */
    for(int route=0;route<3;route++){
        all_present();c=medium();
        if(route==0)set(&c,"Native","Renderer","legacy");
        else if(route==1)set(&c,"Native","OpenGLVersion","2.1");
        else gp_config_set_legacy_fallback(1);
        set(&c,"Frontend","Style","recommissioned");gp_config_resolve(&c);shows(&c,1,1);
        hint(&c,GP_GRAPHICS_MENUS,"Recommissioned needs the OpenGL 3.0+ renderer");hint(&c,GP_GRAPHICS_HUD,"");
        assert(!gp_graphics_disabled(&c,GP_GRAPHICS_MENUS)&&!gp_graphics_value_available(&c,GP_GRAPHICS_MENUS));
        /* A missing pack is named before the renderer. */
        gp_config_set_pack(GP_PACK_MONITOR,GP_PACK_MISSING);hint(&c,GP_GRAPHICS_MENUS,"Monitor pack missing: assets/monitor/GPoliceMonitor.bin");
        gp_config_set_legacy_fallback(0);
    }

    /* 6. Schema 1 keeps its own switches; settle turns off only what cannot be shown. */
    all_present();gp_config_defaults(&c);set(&c,"Native","ConfigVersion","1");
    set(&c,"HUD","Remastered","true");set(&c,"Frontend","Enabled","true");set(&c,"CRT","Enabled","true");
    gp_config_settle_presentation(&c);
    assert(gp_config_int(&c,"HUD","Remastered")&&gp_config_int(&c,"Frontend","Enabled")&&gp_config_int(&c,"CRT","Enabled"));
    gp_config_set_pack(GP_PACK_MONITOR,GP_PACK_MISSING);gp_config_settle_presentation(&c);
    assert(gp_config_int(&c,"HUD","Remastered")&&gp_config_int(&c,"Frontend","Enabled")&&!gp_config_int(&c,"CRT","Enabled"));
    all_present();set(&c,"CRT","Enabled","true");gp_config_set_pack(GP_PACK_FONTS,GP_PACK_MISSING);gp_config_set_pack(GP_PACK_HUD,GP_PACK_MISSING);
    gp_config_settle_presentation(&c);
    assert(!gp_config_int(&c,"HUD","Remastered")&&!gp_config_int(&c,"Frontend","Enabled")&&!gp_config_int(&c,"CRT","Enabled"));

    const char *names[]={"hud.bin","hud-long.bin","menus.bin","menus4.bin","menus-short.bin","fonts.bin","fonts-long.bin","monitor.bin",
                         "monitor-crc.bin","monitor-long.bin","empty.bin","first-run.ini","saved.ini"};
    for(size_t i=0;i<sizeof names/sizeof *names;i++)assert(!unlink(path(names[i])));
#ifdef _WIN32
    /* The Windows transaction lock is persistent and belongs to this fixture. */
    assert(!unlink(path("saved.ini.lock")));
#endif
    assert(!rmdir(path("folder.bin"))&&!rmdir(dir));
    puts("hd presentation: probe, defaults, grey-out, hints and fallback passed");
    return 0;
}
