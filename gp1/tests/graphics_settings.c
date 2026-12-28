#define _POSIX_C_SOURCE 200809L
#include "graphics_settings.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static void set(GPConfig *c,const char *s,const char *k,const char *v){char e[256];assert(!gp_config_set(c,s,k,v,e,sizeof e));}
int main(void){
 GPConfig c;gp_config_defaults(&c);assert(gp_config_int(&c,"Camera","FOVDegrees")==80);set(&c,"Native","ConfigVersion","2");gp_config_resolve(&c);
 char blur_label[32];
 set(&c,"Graphics","BlurMode","remastered");
 gp_graphics_label(&c,GP_GRAPHICS_BLUR,blur_label,sizeof blur_label);
 assert(!strcmp(blur_label,"Remastered (Beta)"));
 /* Blur Intensity: 10..100 %, 100 the strongest and the default. It sets
  * Remastered's trails only, so Off greys it out and keeps the value. */
 assert(gp_config_int(&c,"Graphics","BlurIntensity")==100&&!gp_graphics_disabled(&c,GP_GRAPHICS_BLUR_INTENSITY));
 gp_graphics_label(&c,GP_GRAPHICS_BLUR_INTENSITY,blur_label,sizeof blur_label);assert(!strcmp(blur_label,"100%"));
 assert(!gp_graphics_can_step(&c,GP_GRAPHICS_BLUR_INTENSITY,1)&&gp_graphics_step(&c,GP_GRAPHICS_BLUR_INTENSITY,-1));
 assert(gp_config_int(&c,"Graphics","BlurIntensity")==99);
 set(&c,"Graphics","BlurIntensity","10");assert(!gp_graphics_can_step(&c,GP_GRAPHICS_BLUR_INTENSITY,-1));
 {char e[256];assert(gp_config_set(&c,"Graphics","BlurIntensity","9",e,sizeof e)&&gp_config_set(&c,"Graphics","BlurIntensity","101",e,sizeof e));}
 assert(gp_config_int(&c,"Graphics","BlurIntensity")==10);
 set(&c,"Graphics","BlurMode","off");
 {GPConfig old=c;assert(gp_graphics_disabled(&c,GP_GRAPHICS_BLUR_INTENSITY)&&!gp_graphics_step(&c,GP_GRAPHICS_BLUR_INTENSITY,1));assert(!memcmp(&old,&c,sizeof c));}
 set(&c,"Graphics","BlurMode","remastered");set(&c,"Graphics","BlurIntensity","100");
 const char *sections[]={"Display","Camera","Graphics","Graphics","Bloom","Shadows"};
 const char *keys[]={"Width","FOVDegrees","VSyncMode","GammaCorrection","Strength","OpacityPercent"};
 const char *values[]={"1920","83","on","+6","41","37"};
 for(int i=0;i<6;i++)set(&c,sections[i],keys[i],values[i]);
 for(int from=0;from<5;from++)for(int to=0;to<5;to++){
  assert(gp_graphics_preset(&c,from));assert(gp_graphics_preset(&c,to));assert(gp_graphics_identify(&c)==to);
  for(int i=0;i<6;i++)assert(!strcmp(gp_config_string(&c,sections[i],keys[i]),values[i]));
  assert(gp_config_int(&c,"HUD","Remastered")==!!to);assert(gp_config_int(&c,"CRT","Enabled")==!!to);
  assert(!strcmp(gp_config_string(&c,"Graphics","AnimatedTextures"),"extreme"));
  assert(!strcmp(gp_config_string(&c,"Graphics","Effects"),!to?"original":to==1?"low":to==2?"medium":"high"));
  assert(!strcmp(gp_config_string(&c,"Graphics","TrafficDensity"),"high"));
  assert(gp_config_int(&c,"Overlay","ShowFPS"));
 }
 for(int p=0;p<5;p++)for(int row=GP_GRAPHICS_WINDOW_MODE;row<GP_GRAPHICS_COUNT;row++){
  if(row==GP_GRAPHICS_RESOLUTION)continue;
  gp_graphics_preset(&c,p);GPConfig old=c;
  if(gp_graphics_disabled(&c,row)){assert(!gp_graphics_step(&c,row,1));assert(!memcmp(&c,&old,sizeof c));continue;}
  int direction=gp_graphics_can_step(&c,row,1)?1:-1;
  assert(gp_graphics_step(&c,row,direction));
  if(row==GP_GRAPHICS_WINDOW_MODE||row==GP_GRAPHICS_BLUR||row==GP_GRAPHICS_BLUR_INTENSITY||row==GP_GRAPHICS_FOV||row==GP_GRAPHICS_VSYNC||row==GP_GRAPHICS_GAMMA||row==GP_GRAPHICS_BLOOM_STRENGTH||row==GP_GRAPHICS_SHADOW_OPACITY||row==GP_GRAPHICS_FPS)assert(gp_graphics_identify(&c)==p);else assert(gp_graphics_identify(&c)==-1);
 }
 /* Every finite control stops at both ends without wrapping or changing bytes. */
 for(int row=0;row<GP_GRAPHICS_COUNT;row++){
  if(row==GP_GRAPHICS_RESOLUTION)continue;
  gp_graphics_preset(&c,2);
  for(int direction=-1;direction<=1;direction+=2){
   int steps=0;while(gp_graphics_can_step(&c,row,direction)){assert(gp_graphics_step(&c,row,direction));assert(++steps<150);}
   GPConfig before=c;assert(!gp_graphics_step(&c,row,direction));assert(!memcmp(&before,&c,sizeof c));
  }
 }
 gp_graphics_preset(&c,2);set(&c,"Camera","UnlockedDrawDistance","true");assert(gp_graphics_disabled(&c,GP_GRAPHICS_VIEW));
 assert(!gp_graphics_step(&c,GP_GRAPHICS_VIEW,-1));assert(!strcmp(gp_config_string(&c,"Camera","ViewDepth"),"further"));
 set(&c,"Camera","UnlockedDrawDistance","false");assert(!gp_graphics_disabled(&c,GP_GRAPHICS_VIEW));
 gp_graphics_capabilities(4,1,1,1,1);
 set(&c,"Camera","UnlockedDistanceUnits","1048576");
 assert(gp_graphics_step(&c,GP_GRAPHICS_VIEW,1)&&!gp_graphics_can_step(&c,GP_GRAPHICS_VIEW,1));
 {char label[32];gp_graphics_label(&c,GP_GRAPHICS_VIEW,label,sizeof label);assert(!strcmp(label,"Furthest"));}
 assert(!strcmp(gp_config_string(&c,"Camera","DrawDistanceMode"),"unlimited"));
 assert(gp_config_int(&c,"Camera","DrawDistanceUnits")==8388608&&!gp_config_int(&c,"Camera","UnlockedDrawDistance"));
 assert(gp_graphics_step(&c,GP_GRAPHICS_UNLOCKED,1)&&gp_graphics_disabled(&c,GP_GRAPHICS_VIEW));
 assert(gp_config_int(&c,"Camera","DrawDistanceUnits")==1048576);
 assert(gp_graphics_step(&c,GP_GRAPHICS_UNLOCKED,-1)&&!strcmp(gp_config_string(&c,"Camera","ViewDepth"),"furthest"));
 gp_graphics_capabilities(4,1,1,1,0);
 assert(!gp_graphics_value_available(&c,GP_GRAPHICS_VIEW)&&gp_graphics_step(&c,GP_GRAPHICS_VIEW,-1));
 assert(!strcmp(gp_config_string(&c,"Camera","DrawDistanceMode"),"atmosphere")&&!gp_graphics_step(&c,GP_GRAPHICS_VIEW,1));
 gp_graphics_capabilities(16,1,1,-1,-1);
 {char e[256];assert(gp_config_set(&c,"Camera","ViewDepth","endless",e,sizeof e));}
 const char *filters[]={"nearest","bilinear-original","bilinear-sharp","trilinear","anisotropic2","anisotropic4"};
 for(int i=0;i<6;i++){set(&c,"Graphics","TextureFilteringMode",filters[i]);gp_config_resolve(&c);assert(gp_config_int(&c,"Graphics","MipmappedFiltering")== (i>=3));assert(gp_config_int(&c,"Graphics","Anisotropy")== (i==5?4:i==4?2:1));char e[256];assert(!gp_config_validate_opengl(&c,e,sizeof e));}
 set(&c,"Camera","FOVDegrees","70");gp_graphics_step(&c,GP_GRAPHICS_FOV,-1);assert(gp_config_int(&c,"Camera","FOVDegrees")==70);
 set(&c,"Camera","FOVDegrees","90");gp_graphics_step(&c,GP_GRAPHICS_FOV,1);assert(gp_config_int(&c,"Camera","FOVDegrees")==90);
 char name[4096];const char *private_temp=getenv("TMPDIR");int temporary_n=snprintf(name,sizeof name,"%s/gp-graphics-settings-XXXXXX",private_temp?private_temp:".");assert(temporary_n>0&&(size_t)temporary_n<sizeof name);char error[512];int fd=mkstemp(name);assert(fd>=0);
 FILE *file=fdopen(fd,"w");fputs("; preserve this comment\n[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=123\n",file);fclose(file);
 GPConfig old;assert(!gp_config_read(&old,name,error,sizeof error));c=old;gp_graphics_upgrade(&c);gp_graphics_preset(&c,2);
 GPConfigChange changes[32];size_t count=gp_graphics_changes(&c,changes,32);assert(count<32);GPConfig out;
 assert(!gp_config_store(name,&old,changes,count,&out,error,sizeof error));assert(gp_graphics_identify(&out)==2);assert(gp_config_int(&out,"Mouse","SensitivityX")==123);
 GPConfig reread;assert(!gp_config_read(&reread,name,error,sizeof error));assert(!memcmp(out.values,reread.values,sizeof out.values));
 for(int from=0;from<5;from++)for(int to=0;to<5;to++){
  c=out;gp_graphics_preset(&c,from);count=gp_graphics_changes(&c,changes,32);
  assert(!gp_config_store(name,&out,changes,count,&reread,error,sizeof error));out=reread;
  c=out;gp_graphics_preset(&c,to);count=gp_graphics_changes(&c,changes,32);
  assert(!gp_config_store(name,&out,changes,count,&reread,error,sizeof error));out=reread;
  assert(gp_graphics_identify(&out)==to);
 }
 set(&reread,"Bloom","Strength","12");GPConfigChange external={"Bloom","Strength","12"};assert(!gp_config_store(name,&out,&external,1,&reread,error,sizeof error));
 GPConfig before=out;assert(gp_config_store(name,&out,changes,count,&out,error,sizeof error));assert(!memcmp(&out,&before,sizeof out));
 unlink(name);
 assert(gp_graphics_first_run(name,&c,error,sizeof error));assert(gp_graphics_identify(&c)==2);assert(gp_config_int(&c,"Bloom","Strength")==70);
 assert(!gp_config_read(&reread,name,error,sizeof error));assert(gp_graphics_identify(&reread)==2);
 assert(gp_config_int(&c,"Gameplay","CivilianShipCollisions") && gp_config_int(&reread,"Gameplay","CivilianShipCollisions"));
 assert(gp_config_int(&c,"Controller","Enabled") && gp_config_int(&reread,"Controller","Enabled"));
 assert(!strcmp(gp_config_string(&reread,"Controller","Profile"),"modern"));
 assert(gp_config_int(&reread,"Controller","StickDeadzone")==5120);
 /* The attract diagnostic key is written explicitly, switched off. */
 {char text[4096];file=fopen(name,"r");assert(file);size_t got=fread(text,1,sizeof text-1,file);fclose(file);text[got]=0;
  assert(strstr(text,"[Diagnostics]\n")&&strstr(text,"\nAttractLog = false\n"));}
 assert(!gp_config_int(&c,"Diagnostics","AttractLog") && !gp_config_int(&reread,"Diagnostics","AttractLog"));
 assert(!gp_graphics_first_run(name,&c,error,sizeof error));unlink(name);
 for(int degrees=91;degrees<=100;degrees++){
  file=fopen(name,"w");assert(file);fprintf(file,"[Native]\nConfigVersion=2\n[Camera]\nFOVDegrees=%d\n",degrees);fclose(file);
  assert(!gp_config_read(&reread,name,error,sizeof error));assert(gp_config_int(&reread,"Camera","FOVDegrees")==90);
 }
 /* Effects is newer than saved presets: an INI without the key keeps the
  * original effects only when it names the Original preset. Its first name,
  * WeaponEffects = original | remastered, still loads and is mapped; an
  * explicit Effects wins over it. */
 {const char *const presets[]={"original","medium","custom"};
  for(int i=0;i<3;i++){
   file=fopen(name,"w");assert(file);fprintf(file,"[Native]\nConfigVersion=2\n[Graphics]\nPreset=%s\n",presets[i]);fclose(file);
   assert(!gp_config_read(&reread,name,error,sizeof error));
   assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),i?"medium":"original"));
  }
  const char *const old[][2]={{"Remastered","medium"},{"original","original"}};
  for(int i=0;i<2;i++){
   file=fopen(name,"w");assert(file);fprintf(file,"[Native]\nConfigVersion=2\n[Graphics]\nPreset=%s\nWeaponEffects=%s\n",i?"medium":"original",old[i][0]);fclose(file);
   assert(!gp_config_read(&reread,name,error,sizeof error));
   assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),old[i][1]));
  }
  file=fopen(name,"w");assert(file);fputs("[Native]\nConfigVersion=2\n[Graphics]\nWeaponEffects=remastered\nEffects=Low\n",file);fclose(file);
  assert(!gp_config_read(&reread,name,error,sizeof error));
  assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),"low"));
  file=fopen(name,"w");assert(file);fputs("[Native]\nConfigVersion=2\n[Graphics]\nEffects=high\n",file);fclose(file);
  assert(!gp_config_read(&reread,name,error,sizeof error));  /* High, from 22 December 2026 */
  assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),"high"));
  file=fopen(name,"w");assert(file);fputs("[Native]\nConfigVersion=2\n[Graphics]\nEffects=extreme\n",file);fclose(file);
  assert(gp_config_read(&reread,name,error,sizeof error));
  /* A file saved by the High or Extreme preset before High existed holds that
   * preset's medium: it reads as high, so the preset keeps its name. Any
   * other preset, and the legacy renderer, keep what the file says. */
  for(int preset=2;preset<5;preset++)for(int legacy=0;legacy<2;legacy++){
   file=fopen(name,"w");assert(file);fprintf(file,"[Native]\nConfigVersion=2\nRenderer=%s\n[Graphics]\nPreset=%s\nEffects=medium\n",legacy?"legacy":"opengl",gp_graphics_presets[preset]);fclose(file);
   assert(!gp_config_read(&reread,name,error,sizeof error));
   assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),preset>2&&!legacy?"high":"medium"));
  }
  /* Medium needs the full renderer. On the legacy renderer a default is low,
   * the presets above Low set low, and Medium cannot be stepped to; a saved
   * medium is kept as written and shown as unavailable. */
  file=fopen(name,"w");assert(file);fputs("[Native]\nConfigVersion=2\nRenderer=legacy\n[Graphics]\nPreset=custom\nWeaponEffects=remastered\n",file);fclose(file);
  assert(!gp_config_read(&reread,name,error,sizeof error));
  assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),"low"));
  assert(gp_graphics_value_available(&reread,GP_GRAPHICS_EFFECTS));
  assert(!gp_graphics_can_step(&reread,GP_GRAPHICS_EFFECTS,1)&&gp_graphics_can_step(&reread,GP_GRAPHICS_EFFECTS,-1));
  {char why[96];assert(gp_graphics_hint(&reread,GP_GRAPHICS_EFFECTS,why,sizeof why)&&!strcmp(why,"Medium and High need OpenGL 3.0."));}
  for(int preset=0;preset<5;preset++){
   assert(gp_graphics_preset(&reread,preset));
   assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),preset?"low":"original"));
   assert(gp_graphics_identify(&reread)==preset);
  }
  for(int high=0;high<2;high++){
  file=fopen(name,"w");assert(file);fprintf(file,"[Native]\nConfigVersion=2\nRenderer=legacy\n[Graphics]\nEffects=%s\n",high?"high":"medium");fclose(file);
  assert(!gp_config_read(&reread,name,error,sizeof error));
  assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),high?"high":"medium"));
  assert(!gp_graphics_value_available(&reread,GP_GRAPHICS_EFFECTS)&&!gp_graphics_disabled(&reread,GP_GRAPHICS_EFFECTS));
  assert(gp_graphics_step(&reread,GP_GRAPHICS_EFFECTS,-1));
  assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),"low"));}
  /* On the full renderer every level can be chosen and a change leaves the preset. */
  file=fopen(name,"w");assert(file);fputs("[Native]\nConfigVersion=2\n[Graphics]\nPreset=original\n",file);fclose(file);
  assert(!gp_config_read(&reread,name,error,sizeof error));
  gp_graphics_preset(&reread,0);assert(gp_graphics_identify(&reread)==0);
  assert(gp_graphics_step(&reread,GP_GRAPHICS_EFFECTS,1));assert(gp_graphics_identify(&reread)==-1);
  assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),"low"));
  assert(gp_graphics_step(&reread,GP_GRAPHICS_EFFECTS,1));
  assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),"medium"));
  {char why[96];assert(!gp_graphics_hint(&reread,GP_GRAPHICS_EFFECTS,why,sizeof why));}
  assert(gp_graphics_step(&reread,GP_GRAPHICS_EFFECTS,1));
  assert(!strcmp(gp_config_string(&reread,"Graphics","Effects"),"high"));
  assert(!gp_graphics_can_step(&reread,GP_GRAPHICS_EFFECTS,1));
  assert(!gp_graphics_disabled(&reread,GP_GRAPHICS_EFFECTS));}
 assert(gp_config_set(&c,"Camera","FOVDegrees","91",error,sizeof error));unlink(name);
 /* A newer profile can be opened under an older ceiling. Unrelated edits
  * preserve its preferences and the available window formats can have holes. */
 gp_config_defaults(&c);
 set(&c,"Native","OpenGLVersion","1.4");
 set(&c,"Graphics","AntiAliasing","smaa");
 set(&c,"Graphics","Haze","atmospheric");
 gp_graphics_capabilities(1,0,1,0,1);
 assert(gp_graphics_disabled(&c,GP_GRAPHICS_BLOOM));
 assert(gp_graphics_disabled(&c,GP_GRAPHICS_BLUR));
 set(&c,"Graphics","BlurMode","remastered");assert(gp_graphics_disabled(&c,GP_GRAPHICS_BLUR_INTENSITY));
 assert(!gp_graphics_value_available(&c,GP_GRAPHICS_AA));
 assert(!gp_graphics_value_available(&c,GP_GRAPHICS_HAZE));
 assert(gp_graphics_step(&c,GP_GRAPHICS_AA,1));
 assert(!strcmp(gp_config_string(&c,"Graphics","AntiAliasing"),"msaa4"));
 assert(gp_graphics_step(&c,GP_GRAPHICS_AA,-1));
 assert(!strcmp(gp_config_string(&c,"Graphics","AntiAliasing"),"off"));
 gp_graphics_capabilities(1,0,0,0,1);
 assert(gp_graphics_disabled(&c,GP_GRAPHICS_AA));
 set(&c,"Native","OpenGLVersion","3.0");
 gp_graphics_capabilities(4,1,1,1,1);
 assert(!gp_graphics_disabled(&c,GP_GRAPHICS_BLOOM));
 assert(!gp_graphics_disabled(&c,GP_GRAPHICS_BLUR));
 assert(!gp_graphics_disabled(&c,GP_GRAPHICS_BLUR_INTENSITY));
 /* OpenGL 2.1 whose fragment limit cannot hold the haze program (R300/R400):
  * Atmospheric is unavailable and the Extreme preset keeps original haze. */
 set(&c,"Native","OpenGLVersion","2.1");set(&c,"Graphics","Haze","original");
 gp_graphics_capabilities(4,1,1,1,0);
 assert(!gp_graphics_step(&c,GP_GRAPHICS_HAZE,1)||strcmp(gp_config_string(&c,"Graphics","Haze"),"atmospheric"));
 assert(gp_graphics_preset(&c,4));assert(!strcmp(gp_config_string(&c,"Graphics","Haze"),"original"));
 gp_graphics_capabilities(4,1,1,1,1);
 assert(gp_graphics_preset(&c,4));assert(!strcmp(gp_config_string(&c,"Graphics","Haze"),"atmospheric"));
 puts("graphics settings: 25 preset transitions, all controls, Furthest, filtering, bounds, migration, conflict rollback and the shader-limit haze fallback passed");return 0;
}
