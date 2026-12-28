#include "config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
    assert(argc==2);GPConfig c;char error[512];
    assert(!gp_config_read(&c,argv[1],error,sizeof error));
    assert(!strcmp(gp_config_string(&c,"Native","Renderer"),"legacy"));
    assert(gp_config_int(&c,"Display","OutputWidth")==1024);
    assert(gp_config_int(&c,"Display","OutputHeight")==768);
    assert(!strcmp(gp_config_string(&c,"Display","ResolutionMode"),"desktop"));
    assert(!gp_config_int(&c,"CRT","Enabled"));
    const char *allowed[][3]={{"Graphics","AntiAliasing","msaa2"},{"Shadows","Setting","2"},
        {"HUD","Style","hd"},{"Frontend","Style","hd-4x3"},
        {"Graphics","TextureFilteringMode","bilinear-original"},{"Camera","UnlockedDrawDistance","true"},
        {"Camera","UnlockedRange","haze"},{"Camera","ViewDepth","furthest"}};
    for(unsigned i=0;i<sizeof allowed/sizeof *allowed;i++){
        GPConfig good=c;assert(!gp_config_set(&good,allowed[i][0],allowed[i][1],allowed[i][2],error,sizeof error));
        assert(!gp_config_validate_opengl(&good,error,sizeof error));
    }
    /* A saved profile can be used with several OpenGL ceilings. The
     * renderer selects the effective effects after context creation. */
    const char *requested[][3]={{"Graphics","AntiAliasing","smaa"},{"Bloom","Enabled","true"},{"Frontend","Style","recommissioned"}};
    for(unsigned i=0;i<sizeof requested/sizeof *requested;i++){
        GPConfig saved=c;
        assert(!gp_config_set(&saved,requested[i][0],requested[i][1],requested[i][2],error,sizeof error));
        assert(!gp_config_validate_opengl(&saved,error,sizeof error));
        assert(!strcmp(gp_config_string(&saved,requested[i][0],requested[i][1]),requested[i][2]));
    }
    GPConfig bad=c;
    assert(!gp_config_set(&bad,"Graphics","ColourDepth","16",error,sizeof error));
    assert(gp_config_validate_opengl(&bad,error,sizeof error)<0);
    assert(strstr(error,"ColourDepth=32"));
    puts("Legacy desktop profile preserves effect preferences and enforces OpenGL colour depth");
}
