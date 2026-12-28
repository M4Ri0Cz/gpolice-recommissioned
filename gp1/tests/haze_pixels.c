#include "native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Optional full-frame oracle stream for frozen-renderer comparisons. */
static int read_pixels(unsigned char *out,size_t size){
 int ok=gp_render_read_rgb(out,size);const char *path=getenv("GP_HAZE_PIXEL_DUMP");
 if(ok&&path){static FILE *file;if(!file){file=fopen(path,"wb");assert(file);}assert(fwrite(out,1,size,file)==size);assert(!fflush(file));}
 return ok;
}
static unsigned char pixels[320*240*3];
static float clip_far=32768;
static uint32_t box_texture;
static int box_decal;
static float depth(float raw){float z=raw/16;return clip_far/(clip_far-1)*(1-1/z);}
static void box(float x,float y,float w,float h,float raw,unsigned rgb,gp_render_blend_mode blend,int alpha,int world){
 float z=depth(raw);gp_render_vertex v[4]={{x,y,z,16/raw,0,0,{0}},{x+w,y,z,16/raw,1,0,{0}},{x+w,y+h,z,16/raw,1,1,{0}},{x,y+h,z,16/raw,0,1,{0}}};
 for(int i=0;i<4;i++){v[i].rgba[0]=rgb>>16;v[i].rgba[1]=rgb>>8;v[i].rgba[2]=rgb;v[i].rgba[3]=alpha;}
 gp_render_material m={.blend=blend,.depth_test=world,.depth_write=world&&blend==GP_BLEND_OFF,.world_haze=world&&blend!=GP_BLEND_OFF,.cutout=!!box_texture,.surface_decal=box_decal};
 uint32_t idx[]={0,1,2,0,2,3};uint8_t fog[3]={0};assert(gp_render_draw_material(&m,box_texture,v,4,idx,6,1,fog));
}
static gp_haze_frame profile(void){gp_haze_frame f={.colour={64/255.f,0,0},.camera_y=12000,.origin_x=160,.origin_y=120,.focal_x=320,.focal_y=320,.near_depth=1,.far_depth=32768,.ceiling=65536,.density=1.f/262144};f.inverse[0]=f.inverse[4]=f.inverse[8]=1;return f;}
static void check(unsigned samples){
 gp_render_options opt={.msaa=samples,.filter=GP_RENDER_NEAREST,.anisotropy=1};assert(gp_render_configure(&opt)&&gp_render_prepare_window());
 SDL_Window *w=SDL_CreateWindow("Private world haze fixture",0,0,320,240,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w&&gp_render_open(w));
 /* A driver that cannot allocate exactly this many samples (software Mesa gives
  * 4 for 2) has the setting greyed out in the game, which never renders with it;
  * skip that count the same way rather than fail (17 December 2026). */
 if(samples&&!gp_render_msaa_supported((int)samples)){
  gp_render_close();SDL_DestroyWindow(w);printf("SKIP haze pixels samples=%u: the driver cannot allocate exactly %u samples\n",samples,samples);return;
 }
 float black[3]={0};gp_haze_frame f=profile();
 for(int region=0;region<3;region++){
  f.colour[0]=region==0?64/255.f:region==1?51/255.f:0;f.colour[1]=region?51/255.f:0;f.colour[2]=region==2?51/255.f:0;
  assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&!gp_render_haze_active()&&gp_render_haze_set(&f));
  box(0,0,320,240,200000,0xffffff,GP_BLEND_OFF,255,1);
  assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end());
  box(0,0,20,20,1000,0xffffff,GP_BLEND_OFF,255,0); /* HUD/cockpit analogue */
  assert(gp_render_end()&&read_pixels(pixels,sizeof pixels));
  assert(pixels[(5*320+5)*3]==255);
  assert(pixels[(30*320+160)*3+1]<pixels[(210*320+160)*3+1]); /* Denser above, never flipped. */
  double dy=(120-120.5)*2*200000/320;
  double dist=sqrt(200000.*200000+dy*dy+625.*625);
  double t=gp_haze_transmittance(12000,dy,dist,65536,1./262144);
  for(int k=0;k<3;k++){int got=pixels[(120*320+160)*3+k];double want=255*(t+(1-t)*f.colour[k]);assert(fabs(got-want)<3);}
 }
 /* Silhouette samples must retain separate near/far depths. Measure actual
  * hardware coverage first rather than assume an MSAA sample pattern. */
 f=profile();double cover=0;
 for(int on=0;on<2;on++){
  assert(gp_render_begin(GP_RENDER_GAME,320,240,black));if(on)assert(gp_render_haze_set(&f));
  box(0,0,320,240,300000,0x00ff00,GP_BLEND_OFF,255,1);box(0,0,160.5f,240,10000,0xff0000,GP_BLEND_OFF,255,1);
  assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
  int at=(120*320+160)*3;
  if(!on)cover=pixels[at]/255.;
  else{double tn=gp_haze_transmittance(12000,-31.25,10000,65536,1./262144),tf=gp_haze_transmittance(12000,-937.5,300000,65536,1./262144);
   double red=cover*(255*tn+64*(1-tn))+(1-cover)*64*(1-tf);double green=(1-cover)*255*tf;
   assert(fabs(pixels[at]-red)<3&&fabs(pixels[at+1]-green)<3);
  }
 }
 /* Coverage replay: duplicate coplanar submissions fog once, hidden faces
  * cannot tint the front surface, and a masked texture's holes keep the back
  * depth. Scene targets retain the renderer's selected AA storage. */
 f=profile();unsigned char reference[sizeof pixels];
 for(int duplicate=0;duplicate<2;duplicate++){
  assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
  box(0,0,320,240,100000,0xffffff,GP_BLEND_OFF,255,1);
  if(duplicate){box(0,0,320,240,300000,0x00ff00,GP_BLEND_OFF,255,1);box(0,0,320,240,100000,0xffffff,GP_BLEND_OFF,255,1);}
  assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
  if(!duplicate)memcpy(reference,pixels,sizeof pixels);else assert(!memcmp(reference,pixels,sizeof pixels));
 }
 const uint8_t keyed[]={255,255,255,255,255,255,255,0};
 uint32_t mask=gp_render_texture_rgba(2,1,keyed,sizeof keyed,0);assert(mask);
 assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
 box(0,0,320,240,300000,0x00ff00,GP_BLEND_OFF,255,1);box_texture=mask;
 box(0,0,320,240,20000,0xffffff,GP_BLEND_OFF,255,1);box_texture=0;
 assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
 assert(pixels[(120*320+80)*3]>230&&pixels[(120*320+240)*3]<35&&pixels[(120*320+240)*3+1]>140);
 assert(gp_render_texture_release(mask));
 /* A sloping plane must reproduce the original depth exactly under GL_EQUAL.
  * Independent analytic colour checks expose holes from mismatched transforms. */
 assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
 gp_render_vertex slope[4]={{0,0,depth(60000),16.f/60000,0,0,{255,255,255,255}},
  {320,0,depth(240000),16.f/240000,0,0,{255,255,255,255}},
  {320,240,depth(240000),16.f/240000,0,0,{255,255,255,255}},
  {0,240,depth(60000),16.f/60000,0,0,{255,255,255,255}}};
 const uint32_t si[]={0,1,2,0,2,3};const uint8_t fog0[]={0,0,0};gp_render_material solid={.depth_test=1,.depth_write=1};
 assert(gp_render_draw_material(&solid,0,slope,4,si,6,1,fog0));
 assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
 for(int y=30;y<230;y+=31)for(int x=20;x<310;x+=29){
  double z=1/((1-(x+.5)/320)/60000+(x+.5)/320/240000),dy=(120-y-.5)*2*z/320,dx=(x+.5-160)*2*z/320;
  double t=gp_haze_transmittance(12000,dy,sqrt(z*z+dx*dx+dy*dy),65536,1./262144);
  assert(fabs(pixels[(y*320+x)*3+1]-255*t)<3);
 }
 /* Preserve the original horizon's state execution while suppressing only
  * its draw, then allow the later white transition overlay unchanged. */
 assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));box(0,0,320,240,200000,0,GP_BLEND_OFF,255,1);
 assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end());gp_render_haze_legacy_overlay(1);box(0,0,320,240,1000,0xff0000,GP_BLEND_OFF,255,0);gp_render_haze_legacy_overlay(0);
 assert(gp_render_end()&&read_pixels(pixels,sizeof pixels));assert(pixels[(120*320+160)*3]<64);
 /* Original colour overlay is independently selectable while radial haze is active. */
 gp_render_haze_original(1);
 assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
 box(0,0,320,240,200000,0,GP_BLEND_OFF,255,1);assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end());
 gp_render_haze_legacy_overlay(1);box(0,0,320,240,1000,0xff0000,GP_BLEND_OFF,255,0);gp_render_haze_legacy_overlay(0);
 assert(gp_render_end()&&read_pixels(pixels,sizeof pixels));assert(pixels[(120*320+160)*3]==255);gp_render_haze_original(0);

 assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end());
 box(0,0,320,240,1000,0xffffff,GP_BLEND_OFF,255,0);assert(gp_render_end()&&read_pixels(pixels,sizeof pixels));for(unsigned i=0;i<sizeof pixels;i++)assert(pixels[i]==255);
 /* A disappearing opaque patch must match the empty finite horizon. Test
  * short, extended and very long settings; no stale range between frames. */
 clip_far=2147483648.f;
 for(int range=0;range<3;range++){
  f=profile();f.far_depth=clip_far;f.camera_y=180000;f.base_height=100000;
  f.fade_end=range==0?195000:range==1?296736:3000000;f.fade_start=f.fade_end*.85f;
  unsigned char background[3];
  for(int patch=0;patch<3;patch++){
   assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
   if(patch)box(100,80,120,80,f.fade_end*(patch==1?.999f:1.02f),0x102030,GP_BLEND_OFF,255,1);
   assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
   for(int k=0;k<3;k++){unsigned char got=pixels[(120*320+160)*3+k];if(!patch)background[k]=got;else assert(abs(got-background[k])<=1);}
  }
 }
 clip_far=32768;f=profile();f.base_height=196608;f.camera_y=30000;
 assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));box(0,0,320,240,200000,0xffffff,GP_BLEND_OFF,255,1);
 assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));assert(pixels[(120*320+160)*3+1]==255);
 f.camera_y=300000;
 assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));box(0,0,320,240,200000,0xffffff,GP_BLEND_OFF,255,1);
 assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));assert(pixels[(120*320+160)*3+1]<200);
 /* Dither distributes fractional RGB8 values without changing authored
  * hue, raising a zero channel, or animating a stationary view. A constant
  * optical path of 12.25/255 must contain both 12 and 13, averaging 12.25. */
 f=profile();f.colour[0]=f.colour[1]=51/255.f;f.colour[2]=0;
 f.camera_y=1000000;f.focal_x=f.focal_y=1e12f;
 float dither_depth=-262144.f*logf(1-12.25f/51);
 for(int repeat=0;repeat<2;repeat++){
  assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
  box(0,0,320,240,dither_depth,0,GP_BLEND_OFF,255,1);
  assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
  double sum=0;unsigned lo=0,hi=0;
  for(unsigned j=0;j<320*240;j++){unsigned v=pixels[j*3];assert(v==12||v==13);lo+=v==12;hi+=v==13;
   assert(v==pixels[j*3+1]&&pixels[j*3+2]==0);sum+=v;}
  assert(lo&&hi&&fabs(sum/(320*240)-12.25)<.05);
  if(!repeat)memcpy(reference,pixels,sizeof pixels);else assert(!memcmp(reference,pixels,sizeof pixels));
 }
 /* Live projection scales the camera Z axis by ~0.521. Geometry at the
  * selected black point must match the empty sky across the building top,
  * including scaled/banked camera rays, instead of waiting for raw map far. */
 clip_far=2147483648.f;f=profile();f.far_depth=clip_far;
 f.camera_y=193217;f.base_height=157286.4f;f.ceiling=78643.2f;
 f.inverse[0]=1.600313f;f.inverse[8]=1.918052f;
 f.fade_start=248353.f/1.918052f;f.fade_end=276736.f/1.918052f;
 for(int patch=0;patch<2;patch++){
  assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
  if(patch)box(80,30,160,130,f.fade_end*1.01f,0,GP_BLEND_OFF,255,1);
  assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
  if(!patch)memcpy(reference,pixels,sizeof pixels);
  else for(int y=32;y<158;y++)for(int x=82;x<238;x++)for(int k=0;k<3;k++)assert(abs(pixels[(y*320+x)*3+k]-reference[(y*320+x)*3+k])<=1);
 }
 clip_far=32768;
 /* Player-centred distance: a fixed world patch retains its brightness as
  * yaw/pitch/bank and nonuniform projection change. Compare actual GPU pixels
  * with an independent world-distance/optical reference, with haze ON/OFF.
  * Real 2^31 depth range, including the 8 Mi-unit range with a 20,000-unit
  * fade band, exercises precision lost by recovering distance from depth24.
  * Opaque, alpha and additive surfaces must all use the same precise W. */
 clip_far=2147483648.f;
 for(int range=0;range<2;range++)for(int fog=0;fog<2;fog++)for(int blend=0;blend<3;blend++)for(int pose=0;pose<9;pose++){
  f=profile();f.far_depth=clip_far;f.radial=1;f.fade_start=range?8368608:248352;f.fade_end=range?8388608:276736;
  f.camera_y=300000;f.base_height=100000;f.density=fog?1.f/262144:0;
  double yaw=(pose%3-1)*.45,pitch=(pose/3-1)*.25,roll=(pose-4)*.07;
  double cy=cos(yaw),sy=sin(yaw),cp=cos(pitch),sp=sin(pitch),cr=cos(roll),sr=sin(roll);
  /* World-from-camera columns: yaw * pitch * roll, then inverse scale. */
  double q[3][3]={{cy*cr+sy*sp*sr,-cy*sr+sy*sp*cr,sy*cp},
                 {cp*sr,cp*cr,-sp},
                 {-sy*cr+cy*sp*sr,sy*sr+cy*sp*cr,cy*cp}};
  const double scale[3]={.625,.75,.5213623};
  for(int j=0;j<3;j++)for(int i=0;i<3;i++)f.inverse[j*3+i]=q[i][j]/scale[j];
  /* Camera moves independently for three poses; the anchor stays the player. */
  f.camera_from_player[0]=(pose/3-1)*12000;
  f.camera_from_player[2]=(pose%3-1)*7000;
  double p[3]={-f.camera_from_player[0],0,(f.fade_start+f.fade_end)*.5-f.camera_from_player[2]},v[3]={0};
  for(int i=0;i<3;i++)for(int j=0;j<3;j++)v[i]+=q[j][i]*p[j]*scale[i];
  double x=160+160*v[0]/v[2],y=120-160*v[1]/v[2];
  assert(x>10&&x<310&&y>10&&y<230);
  assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
  box(x-5,y-5,10,10,v[2],0xffffff,(gp_render_blend_mode)blend,255,1);
  assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
  /* Pixel-centre ray removes subpixel projection differences from the oracle. */
  int px=(int)x,py=(int)y;double ray[3]={0},cv[3]={(px+.5-160)/160,(120-py-.5)/160,1};
  double d2=0,r2=0;
  for(int i=0;i<3;i++){for(int j=0;j<3;j++)ray[i]+=f.inverse[j*3+i]*cv[j]*v[2];d2+=ray[i]*ray[i];double a=ray[i]+f.camera_from_player[i];r2+=a*a;}
  double t=fog?exp(-sqrt(d2)/262144):1;
  double k=fmax(0,fmin(1,(sqrt(r2)-f.fade_start)/(f.fade_end-f.fade_start)));k=k*k*(3-2*k);
  double want=255*t*(1-k);int got=pixels[(py*320+px)*3+1];
  if(fabs(got-want)>=4)fprintf(stderr,"radial range=%d pose=%d fog=%d blend=%d got=%d want=%f\n",range,pose,fog,blend,got,want);
  assert(fabs(got-want)<4);
 }
 clip_far=32768;
 /* At the radial boundary an opaque face and empty sky must agree across
  * the entire screen, including clear air and detached-camera origins. */
 for(int fog=0;fog<2;fog++)for(int offset=0;offset<2;offset++){
  f=profile();f.radial=1;f.fade_start=248352;f.fade_end=276736;
  f.base_height=100000;f.camera_y=200000;f.density=fog?1.f/262144:0;
  f.camera_from_player[0]=offset*40000;f.camera_from_player[2]=offset*30000;
  for(int patch=0;patch<2;patch++){
   assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
   if(patch)box(0,0,320,240,350000,0xffffff,GP_BLEND_OFF,255,1);
   assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
   if(!patch)memcpy(reference,pixels,sizeof pixels);
   else for(unsigned i=0;i<sizeof pixels;i++)assert(abs(pixels[i]-reference[i])<=1);
  }
 }
 /* Long-range dome model (19 December 2026): a radial profile at Unlocked
  * range with the dome bound and the squared veil. Surfaces nearer than the
  * walls take the medium over their own distance, surfaces beyond a wall and
  * the empty sky take it to the dome exit (roof only for rising rays). GPU
  * against the CPU reference gp_haze_medium/gp_haze_dome_exit, red = A and
  * green = T. Under GP_TEST_LEGACY this checks the GLSL 1.10 program too. */
 clip_far=2147483648.f;
 for(int case_=0;case_<2;case_++){
  f=profile();f.far_depth=clip_far;f.radial=1;f.fade_start=8368608;f.fade_end=8388608;
  f.colour[0]=1;f.colour[1]=f.colour[2]=0;f.base_height=100000;f.ceiling=65536;f.camera_y=case_?130000:300000;
  f.density=2.f/786432;f.veil=sqrtf(2.5f)/786432;f.bounded=1;
  const float dome[5]={-300000,250000,-100000,600000,case_?60000:150000};memcpy(f.dome,dome,sizeof dome);
  const float far_[8]={50000,150000,300000,450000,580000,700000,900000,0};
  assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
  for(int c=0;c<7;c++)box(c*40.f,60,40,120,far_[c],0x00ff00,GP_BLEND_OFF,255,1);
  assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
  for(int c=0;c<8;c++)for(int r=0;r<5;r++){
   const int rows[5]={10,40,70,170,225};int px=c*40+20,py=rows[r],surface=c<7&&py>=60&&py<180;
   double ray[3]={(px+.5-160)/160,(120-py-.5)/160,1},n=sqrt(ray[0]*ray[0]+ray[1]*ray[1]+1),d[3]={ray[0]/n,ray[1]/n,1/n};
   double horizon=fmin(f.fade_end,gp_haze_dome_exit(f.dome,d)),m[2],back[2];
   gp_haze_medium(f.camera_y-f.base_height,f.ceiling,f.density,f.veil,d,horizon,back);
   double t=0,a=back[1];
   if(surface){gp_haze_medium(f.camera_y-f.base_height,f.ceiling,f.density,f.veil,d,fmin(far_[c]*n,horizon),m);t=m[0];a=m[1];}
   int red=pixels[(py*320+px)*3],green=pixels[(py*320+px)*3+1];
   if(fabs(red-255*a)>=4||fabs(green-255*t)>=4)fprintf(stderr,"dome case=%d c=%d y=%d got=%d,%d want=%f,%f\n",case_,c,py,red,green,255*a,255*t);
   assert(fabs(red-255*a)<4&&fabs(green-255*t)<4);
  }
 }
 /* Unbounded frames ignore stale planes: today's sphere-only result. */
 f=profile();f.far_depth=clip_far;f.radial=1;f.fade_start=248352;f.fade_end=276736;f.base_height=100000;f.camera_y=300000;
 f.colour[0]=1;f.colour[1]=f.colour[2]=0;
 for(int stale=0;stale<2;stale++){
  if(stale){const float dome[5]={-1000,1000,-1000,1000,1000};memcpy(f.dome,dome,sizeof dome);}
  assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));box(100,60,120,120,150000,0x00ff00,GP_BLEND_OFF,255,1);
  assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
  if(!stale)memcpy(reference,pixels,sizeof pixels);else assert(!memcmp(reference,pixels,sizeof pixels));
 }
 clip_far=32768;
 /* Below the layer, a downward-facing camera sees no fog; orientation affects
  * density in world space, not a fixed screen-half gradient. */
 f=profile();f.camera_y=-10000;f.inverse[4]=0;f.inverse[8]=0;f.inverse[7]=-1;f.inverse[5]=1;
 assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));box(0,0,320,240,200000,0xffffff,GP_BLEND_OFF,255,1);
 assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));assert(pixels[(120*320+160)*3]==255);
 /* Alpha effects add haze once; additive light only attenuates. Deferred
  * effects must be replayed after the opaque atmosphere composite. */
 f=profile();assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
 box(0,0,320,240,400000,0,GP_BLEND_OFF,255,1);
 box(0,0,160,240,200000,0xffffff,GP_BLEND_ALPHA,128,1);box(160,0,160,240,200000,0xffffff,GP_BLEND_ONE_ONE,255,1);
 assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
 assert(pixels[(120*320+80)*3+1]>30&&pixels[(120*320+240)*3+1]>60);
 /* Adjacent transparent draws with otherwise identical material state
  * must not batch across the haze eligibility flag. */
 f=profile();assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
 assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end());
 gp_render_material alpha_material={.blend=GP_BLEND_ALPHA,.depth_test=1,.world_haze=1};
 gp_render_vertex halves[4]={{0,0,depth(200000),16.f/200000,0,0,{255,255,255,255}},
  {160,0,depth(200000),16.f/200000,0,0,{255,255,255,255}},
  {160,240,depth(200000),16.f/200000,0,0,{255,255,255,255}},
  {0,240,depth(200000),16.f/200000,0,0,{255,255,255,255}}};
 assert(gp_render_draw_material(&alpha_material,0,halves,4,si,6,1,fog0));
 for(int i=0;i<4;i++)halves[i].x+=160;
 alpha_material.world_haze=0;assert(gp_render_draw_material(&alpha_material,0,halves,4,si,6,1,fog0));
 assert(gp_render_end()&&read_pixels(pixels,sizeof pixels));
 assert(pixels[(120*320+80)*3+1]<240&&pixels[(120*320+240)*3+1]==255);
 /* Current 40%-80% profile: varied altitude, bank, range and fractional
  * edges, including a profile refresh after submissions. Full frames become
  * a frozen-renderer oracle when GP_HAZE_PIXEL_DUMP is supplied. */
 for(int scene=0;scene<24;scene++){
  f=profile();f.base_height=262144*.4f;f.ceiling=262144*.4f;
  f.camera_y=(scene%6)*50000;f.fade_end=195000*(1+scene%3);f.fade_start=f.fade_end*.85f;
  float angle=scene*.37f;f.inverse[0]=f.inverse[4]=cosf(angle);f.inverse[1]=sinf(angle);f.inverse[3]=-sinf(angle);
  assert(gp_render_begin(GP_RENDER_GAME,320,240,black)&&gp_render_haze_set(&f));
  for(int j=0;j<100;j++){
   box_decal=j%7==0;
   box((j*37%370)-25.25f,(j*53%290)-25.75f,27.5f,23.5f,20000+j*3900,(j*7919)&0xffffff,GP_BLEND_OFF,255,1);
  }
  box_decal=0;
  /* Long lines and a triangle spanning both sides of the haze boundary
   * must survive, even when endpoints/vertices are outside the scissor. */
  gp_render_material line={.depth_test=1,.depth_write=1};
  gp_render_vertex lv[4]={{-20,scene*10+.25f,depth(130000),16.f/130000,0,0,{255,255,255,255}},
   {340,230-scene*10+.25f,depth(130000),16.f/130000,0,0,{255,255,255,255}},
   {scene*13+.25f,-20,depth(120000),16.f/120000,0,0,{255,255,0,255}},
   {scene*13+.25f,260,depth(120000),16.f/120000,0,0,{255,255,0,255}}};
  assert(gp_render_lines_material(&line,lv,4));
  const uint32_t cross_indices[]={0,1,2};
  assert(gp_render_draw_material(&line,0,lv,3,cross_indices,3,1,fog0));
  if(scene%4==0){f.camera_y+=90000;assert(gp_render_haze_set(&f));}
  box(40,50,120,110,150000,0xffffff,GP_BLEND_ALPHA,128,1);
  box(200,40,100,170,180000,0xff8040,GP_BLEND_ALPHA_ONE,100,1);
  assert(gp_render_haze_opaque_end()&&gp_render_world_effects_end()&&gp_render_end()&&read_pixels(pixels,sizeof pixels));
 }
 assert(gp_render_begin(GP_RENDER_FRONTEND,320,240,black)&&!gp_render_haze_active());box(0,0,320,240,1000,0xffffff,GP_BLEND_OFF,255,0);
 assert(gp_render_end()&&read_pixels(pixels,sizeof pixels)&&pixels[0]==255);
 gp_render_close();SDL_DestroyWindow(w);printf("PASS haze pixels samples=%u: RGB regions, analytic reference, pitch/altitude, transparent replay, UI isolation, dome bound and veil\n",samples);
}
int main(void){
 if(getenv("GP_TEST_LEGACY")){gp_render_legacy_configure(1);gp_render_legacy_effects_configure(1);}
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 const char *samples=getenv("GP_TEST_SAMPLES");
 if(samples)check((unsigned)atoi(samples));else {check(0);check(2);check(4);}
 SDL_Quit();
}
