#define _POSIX_C_SOURCE 200809L
#include "config.h"
#include "../../shared/opengl_version.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static void check_error(GPConfig *config,const char *text,const char *expected) {
    GPConfig original=*config;char name[]="/tmp/gp-config-XXXXXX",error[512];
    int fd=mkstemp(name);assert(fd>=0);FILE *f=fdopen(fd,"w");assert(f);
    fputs(text,f);assert(!fclose(f));assert(gp_config_read(config,name,error,sizeof error)<0);
    assert(strstr(error,expected));assert(!memcmp(config,&original,sizeof original));assert(!unlink(name));
}
static void hud_case(const char *options,int remastered,int intensity){
    char name[]="/tmp/gp-hud-config-XXXXXX",error[512];int fd=mkstemp(name);assert(fd>=0);
    FILE *f=fdopen(fd,"w");assert(f);fprintf(f,"[Native]\nConfigVersion=1\n[HUD]\n%s",options);assert(!fclose(f));
    GPConfig c;assert(!gp_config_read(&c,name,error,sizeof error));
    assert(gp_config_int(&c,"HUD","Remastered")==remastered&&gp_config_int(&c,"HUD","PhosphorIntensity")==intensity);assert(!unlink(name));
}
static void controller_file(const char *options,const char *profile,int enabled,int deadzone) {
    char path[]="/tmp/gp-controller-config-XXXXXX",error[256];
    int fd=mkstemp(path);assert(fd>=0);
    FILE *f=fdopen(fd,"w");assert(f);
    fprintf(f,"[Native]\nConfigVersion=2\n%s",options);
    assert(!fclose(f));
    GPConfig c;assert(!gp_config_read(&c,path,error,sizeof error));
    assert(!strcmp(gp_config_string(&c,"Controller","Profile"),profile));
    assert(gp_config_int(&c,"Controller","Enabled")==enabled);
    assert(gp_config_int(&c,"Controller","StickDeadzone")==deadzone);
    assert(!unlink(path));
}
int main(int argc,char **argv) {
    controller_file("","modern",1,5120);
    controller_file("[Controller]\nVibration=false\n","modern",1,5120);
    controller_file("[Controller]\nEnabled=false\nProfile=modern\n","modern",0,5120);
    controller_file("[Controller]\nEnabled=true\n[ControllerBindings]\nFire=y\n","custom",1,8000);
    controller_file("[Controller]\nEnabled=true\nProfile=weapons-of-justice\n","weapons-of-justice",1,5120);
    controller_file("[Controller]\nProfile=weapons-of-justice-analog2\nStickDeadzone=1234\n","weapons-of-justice-analog2",0,1234);
    {
        GPConfig c;char e[512];gp_config_defaults(&c);
        assert(!strcmp(gp_config_string(&c,"Native","OpenGLVersion"),"auto"));
        assert(gp_config_int(&c,"Graphics","GroundLighting")==1);
        assert(!gp_config_set(&c,"Graphics","GroundLighting","false",e,sizeof e));
        assert(gp_config_int(&c,"Graphics","GroundLighting")==0);
        assert(gp_config_set(&c,"Graphics","GroundLighting","smooth",e,sizeof e)<0);
        assert(!gp_config_set(&c,"Graphics","GroundLighting","true",e,sizeof e));
        const char* versions[]={"auto","1.4","1.5","2.0","2.1","3.0","3.1","3.2","3.3","4.0","4.1","4.2","4.3","4.4","4.5","4.6"};
        for(unsigned i=0;i<sizeof versions/sizeof *versions;i++) {
            assert(!gp_config_set(&c,"Native","OpenGLVersion",versions[i],e,sizeof e));
            const int v=gp_gl_version_parse(versions[i]);assert(gp_config_legacy_renderer(&c)==(v>0&&v<30));
        }
        const char* invalid[]={"1.3","2.2","3.4","4.7","5.0","3.20","3","vulkan"};
        for(unsigned i=0;i<sizeof invalid/sizeof *invalid;i++)assert(gp_config_set(&c,"Native","OpenGLVersion",invalid[i],e,sizeof e));
        check_error(&c,"[Native]\nConfigVersion=2\nRenderer=reference\nOpenGLVersion=2.1\n","requires Renderer");
        assert(!gp_config_set(&c,"Native","OpenGLVersion","1.4",e,sizeof e));
        assert(!gp_config_validate_opengl(&c,e,sizeof e));
    }
    assert(argc==2);GPConfig config;char error[512];gp_config_defaults(&config);
    assert(gp_config_int(&config,"Bloom","Enabled")==1&&gp_config_int(&config,"Bloom","Strength")==35);
    check_error(&config,"[Native]\nConfigVersion=1\n[Bloom]\nStrength=101\n","Strength");
    check_error(&config,"[Native]\nConfigVersion=1\n[Bloom]\nStrength=-1\n","Strength");
    check_error(&config,"[Native]\nConfigVersion=1\n[Bloom]\nEnabled=maybe\n","Enabled");
    assert(!gp_config_set(&config,"Bloom","Strength","0",error,sizeof error));
    assert(gp_config_int(&config,"Bloom","Strength")==0);
    assert(!gp_config_set(&config,"Bloom","Strength","100",error,sizeof error));
    assert(gp_config_int(&config,"Bloom","Strength")==100);
    assert(!gp_config_set(&config,"Bloom","Strength","35",error,sizeof error));
    assert(gp_config_int(&config,"HUD","Phosphor")==1);
    assert(gp_config_int(&config,"HUD","Remastered")==1&&gp_config_int(&config,"HUD","PhosphorIntensity")==75);
    hud_case("Phosphor=false\n",0,75);hud_case("Phosphor=true\n",1,75);
    hud_case("Phosphor=false\nRemastered=true\nPhosphorIntensity=0\n",1,0);
    hud_case("Remastered=true\nPhosphor=false\nPhosphorIntensity=100\n",1,100);
    hud_case("Phosphor=true\nRemastered=false\nPhosphorIntensity=50\n",0,50);
    check_error(&config,"[Native]\nConfigVersion=1\n[HUD]\nPhosphorIntensity=-1\n","PhosphorIntensity");
    check_error(&config,"[Native]\nConfigVersion=1\n[HUD]\nPhosphorIntensity=101\n","PhosphorIntensity");
    check_error(&config,"[Native]\nConfigVersion=1\n[HUD]\nPhosphorIntensity=50.5\n","PhosphorIntensity");
    assert(!gp_config_set(&config,"HUD","Phosphor","false",error,sizeof error));
    assert(gp_config_int(&config,"HUD","Phosphor")==0);
    assert(!gp_config_set(&config,"HUD","Phosphor","true",error,sizeof error));
    check_error(&config,"[Native]\nConfigVersion=1\n[HUD]\nPhosphor=maybe\n","Phosphor");
    assert(!gp_config_read(&config,argv[1],error,sizeof error));assert(config.loaded);
    assert(gp_config_string(&config,"Billboards","Racc")==NULL);
    check_error(&config,"[Native]\nConfigVersion=2\n[Billboards]\nRacc=1\n","unknown section");
    assert(gp_config_int(&config,"Display","OutputWidth")==3200);
    assert(gp_config_int(&config,"Graphics","VSync")==0);
    assert(gp_config_int(&config,"CRT","Enabled")==1);
    assert(!gp_config_set(&config,"CRT","Enabled","false",error,sizeof error));
    assert(gp_config_int(&config,"CRT","Enabled")==0);
    check_error(&config,"[Native]\nConfigVersion=1\n[CRT]\nEnabled=maybe\n","Enabled");
    assert(gp_config_int(&config,"FreeCamera","Speed")==30000);
    assert(gp_config_int(&config,"Shadows","SoftnessPixels")==0);
    assert(gp_config_int(&config,"Shadows","Setting")==3);
    assert(gp_config_int(&config,"Shadows","DrawDistancePercent")==75);
    for(int mode=0;mode<=5;mode++){
        char text[4];snprintf(text,sizeof text,"%d",mode);
        assert(!gp_config_set(&config,"Shadows","Setting",text,error,sizeof error));
    }
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nSetting=6\n","Setting");
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nSetting=-1\n","Setting");
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nDrawDistancePercent=101\n","DrawDistancePercent");
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nDrawDistancePercent=-1\n","DrawDistancePercent");
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nDrawDistancePercent=50.5\n","DrawDistancePercent");
    assert(!gp_config_set(&config,"Shadows","OpacityPercent","0",error,sizeof error));
    assert(!gp_config_set(&config,"Shadows","OpacityPercent","100",error,sizeof error));
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nOpacityPercent=101\n","OpacityPercent");
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nOpacityPercent=-1\n","OpacityPercent");
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nOpacityPercent=70.5\n","OpacityPercent");
    assert(!gp_config_int(&config,"Subtitles","Enabled"));
    assert(!strcmp(gp_config_string(&config,"Subtitles","Size"),"medium"));
    assert(gp_config_int(&config,"Subtitles","Background")==75);
    assert(gp_config_int(&config,"Subtitles","Speakers"));
    check_error(&config,"[Native]\nConfigVersion=2\n[Subtitles]\nEnabled=maybe\n","Enabled");
    check_error(&config,"[Native]\nConfigVersion=1\n[Subtitles]\nSize=huge\n","Size");
    check_error(&config,"[Native]\nConfigVersion=2\n[Subtitles]\nBackground=101\n","Background");
    check_error(&config,"[Native]\nConfigVersion=2\n[Subtitles]\nBackground=25\n","Background");
    check_error(&config,"[Native]\nConfigVersion=2\n[Subtitles]\nSpeakers=auto\n","Speakers");
    assert(gp_config_int(&config,"Gameplay","CivilianShipCollisions")==1);
    assert(!gp_config_set(&config,"Gameplay","CivilianShipCollisions","false",error,sizeof error));
    assert(!gp_config_int(&config,"Gameplay","CivilianShipCollisions"));
    assert(!gp_config_set(&config,"Gameplay","CivilianShipCollisions","true",error,sizeof error));
    check_error(&config,"[Native]\nConfigVersion=1\n[Gameplay]\nCivilianShipCollisions=maybe\n","CivilianShipCollisions");
    const char *widths[]={"0","1","6","12","17","24","48","511","512"};
    for(unsigned i=0;i<sizeof widths/sizeof *widths;i++){
        assert(!gp_config_set(&config,"Shadows","SoftnessPixels",widths[i],error,sizeof error));
        assert(gp_config_int(&config,"Shadows","SoftnessPixels")==atoi(widths[i]));
    }
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nSoftnessPixels=513\n","SoftnessPixels");
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nSoftnessPixels=-1\n","SoftnessPixels");
    check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nSoftnessPixels=12.5\n","SoftnessPixels");
    /* Soft shadows were retired on 10 December 2026. SoftnessPixels reaches the
     * renderer only with the hidden EnableAbandonedSoftShadows flag, and the
     * tracked template shows neither key. */
    {
        FILE *t=fopen(argv[1],"r");assert(t);char text[65536];size_t n=fread(text,1,sizeof text-1,t);text[n]=0;assert(!fclose(t));
        assert(!strstr(text,"SoftnessPixels")&&!strstr(text,"EnableAbandonedSoftShadows"));
        GPConfig soft;assert(!gp_config_read(&soft,argv[1],error,sizeof error));
        assert(gp_config_int(&soft,"Shadows","EnableAbandonedSoftShadows")==0&&gp_config_shadow_softness(&soft)==0);
        assert(!gp_config_set(&soft,"Shadows","SoftnessPixels","6",error,sizeof error));
        assert(gp_config_shadow_softness(&soft)==0); /* radius alone stays hard */
        assert(!gp_config_set(&soft,"Shadows","EnableAbandonedSoftShadows","true",error,sizeof error));
        assert(gp_config_shadow_softness(&soft)==6);
        assert(!gp_config_set(&soft,"Shadows","SoftnessPixels","0",error,sizeof error));
        assert(gp_config_shadow_softness(&soft)==0); /* flag alone stays hard */
        check_error(&config,"[Native]\nConfigVersion=1\n[Shadows]\nEnableAbandonedSoftShadows=maybe\n","EnableAbandonedSoftShadows");
        char path[]="/tmp/gp-soft-config-XXXXXX";int fd=mkstemp(path);assert(fd>=0);FILE *f=fdopen(fd,"w");assert(f);
        fputs("[Native]\nConfigVersion=1\n[Shadows]\nEnableAbandonedSoftShadows=true\nSoftnessPixels=17\n",f);assert(!fclose(f));
        assert(!gp_config_read(&soft,path,error,sizeof error));unlink(path);
        assert(gp_config_shadow_softness(&soft)==17);
    }
    check_error(&config,"[Native]\nConfigVersion=3\n","ConfigVersion");
    check_error(&config,"[Mouse]\nEnabled=true\n","ConfigVersion is required");
    check_error(&config,"[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=-1\n","SensitivityX");
    check_error(&config,"[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=101junk\n","SensitivityX");
    check_error(&config,"[Native]\nConfigVersion=1\n[Mouse]\nEnabled=maybe\n","Enabled");
    check_error(&config,"[Native]\nConfigVersion=1\n[Mouse]\nEnabled=true\nenabled=false\n","duplicate");
    check_error(&config,"[Native]\nConfigVersion=1\n[Graphics]\nRenderer=d7vk\n","unknown option");
    check_error(&config,"[Native]\nConfigVersion=1\n[Strafe]\nLeft=KEY_Q; comment\n[Unknown]\n","unknown section");
    check_error(&config,"[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=99999999999999999999999\n","SensitivityX");
    check_error(&config,"[Native]\nConfigVersion=1\nRenderer=opengl\n[Graphics]\nColourDepth=16\n","ColourDepth=32");
    check_error(&config,"[Native]\nConfigVersion=1\nRenderer=opengl\n[Display]\nAspectRatio=4:3\n","requires matching GameWidth:GameHeight");
    check_error(&config,"[Native]\nConfigVersion=1\nRenderer=opengl\n[Display]\nGameWidth=8193\n","GameWidth");
    check_error(&config,"[Native]\nConfigVersion=1\nRenderer=opengl\n[Graphics]\nMipmappedFiltering=false\n","requires MipmappedFiltering=true");
    char native_path[]="/tmp/gp-config-XXXXXX";int native_fd=mkstemp(native_path);assert(native_fd>=0);
    FILE *native_file=fdopen(native_fd,"w");assert(native_file);
    fputs("[Native]\nConfigVersion=1\nRenderer=opengl\n[Display]\nGameWidth=800\nGameHeight=600\nAspectRatio=4:3\n[Graphics]\nColourDepth=32\n",native_file);
    assert(!fclose(native_file));assert(!gp_config_read(&config,native_path,error,sizeof error));unlink(native_path);
    assert(!strcmp(gp_config_string(&config,"Native","Renderer"),"opengl"));
    assert(!strcmp(gp_config_string(&config,"Display","AspectRatio"),"4:3"));
    assert(gp_config_int(&config,"Shadows","SoftnessPixels")==0); /* Older INIs. */
    const char *legacy[]={"", "Enabled=false\n", "Enabled=true\n", "Enabled=false\nSetting=4\n", "Enabled=true\nSetting=0\n", "Setting=2\nDrawDistancePercent=0\n"};
    const int modes[]={1,1,5,4,0,2};
    for(unsigned i=0;i<6;i++){
        char temp[]="/tmp/gp-shadow-config-XXXXXX";int fd=mkstemp(temp);assert(fd>=0);
        FILE *f=fdopen(fd,"w");assert(f);fprintf(f,"[Native]\nConfigVersion=1\n[Shadows]\n%s",legacy[i]);assert(!fclose(f));
        assert(!gp_config_read(&config,temp,error,sizeof error));unlink(temp);
        assert(gp_config_int(&config,"Shadows","Setting")==modes[i]);
        assert(gp_config_int(&config,"Shadows","DrawDistancePercent")== (i==5?0:100));
    }
    const char *alphas[]={"", "Opacity=179\n", "Opacity=0\n", "Opacity=255\n", "Opacity=100\n", "Opacity=255\nOpacityPercent=40\n", "OpacityPercent=0\n", "OpacityPercent=100\n"};
    const int percentages[]={70,70,0,100,39,40,0,100};
    for(unsigned i=0;i<8;i++){
        char temp[]="/tmp/gp-shadow-alpha-XXXXXX";int fd=mkstemp(temp);assert(fd>=0);
        FILE *f=fdopen(fd,"w");assert(f);fprintf(f,"[Native]\nConfigVersion=1\n[Shadows]\n%s",alphas[i]);assert(!fclose(f));
        assert(!gp_config_read(&config,temp,error,sizeof error));unlink(temp);
        assert(gp_config_int(&config,"Shadows","OpacityPercent")==percentages[i]);
    }
    char path[]="/tmp/gp-config-XXXXXX";int fd=mkstemp(path);FILE *f=fdopen(fd,"w");assert(f);
    fputs("\xef\xbb\xbf [Native]\n ConfigVersion = 1 # comment\n[Mouse]\nSensitivityX=137\nInvertY=TRUE\n[Display]\nScalingFilter=LINEAR\n",f);fclose(f);
    assert(!gp_config_read(&config,path,error,sizeof error));unlink(path);
    assert(gp_config_int(&config,"Mouse","SensitivityX")==137);
    assert(gp_config_int(&config,"Mouse","InvertY")==1);
    assert(!strcmp(gp_config_string(&config,"Display","ScalingFilter"),"linear"));
    FILE *report=tmpfile();assert(report);gp_config_report(&config,report);rewind(report);
    /* WeaponEffects was the first name of Effects for a few hours on 13 December
     * 2026: it is reported as retired, never as an active setting. */
    char line[256];int retired=0,pending=0,old_effects=0,effects=0;
    while(fgets(line,sizeof line,report)){
        if(strstr(line,"retired [Graphics] TextureFiltering="))retired++;
        if(strstr(line,"retired [Graphics] WeaponEffects="))old_effects++;
        if(strstr(line,"active [Graphics] Effects="))effects++;
        if(strstr(line," pending "))pending++;
    }
    assert(!fclose(report));assert(retired==1&&old_effects==1&&effects==1&&!pending);
    puts("native config: migration values, atomic validation and manual overrides pass");
}
