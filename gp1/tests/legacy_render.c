#include "native_render.h"
#include "../../shared/opengl_version.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static const uint32_t idx[]={0,1,2,0,2,3};
static void quad(uint32_t tex,float z,unsigned r,unsigned g,unsigned b,float visibility){
 gp_render_vertex v[]={{0,0,z,1,0,0,{r,g,b,255}},{64,0,z,1,1,0,{r,g,b,255}},
 {64,64,z,1,1,1,{r,g,b,255}},{0,64,z,1,0,1,{r,g,b,255}}};
 const uint8_t fog[]={0,0,255};assert(gp_render_draw_fog(GP_RENDER_OPAQUE,tex,v,4,idx,6,visibility,fog));
}
static void check(gp_render_filter filter,int mipmaps,unsigned anisotropy){
 gp_render_legacy_configure(1);
 gp_render_options o={.filter=filter,.mipmaps=mipmaps,.anisotropy=anisotropy};
 assert(gp_render_configure(&o));assert(SDL_Init(SDL_INIT_VIDEO)==0);assert(gp_render_prepare_window());
 SDL_Window *w=SDL_CreateWindow("legacy fixture",0,0,64,64,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w);assert(gp_render_open(w));
 const float clear[]={0,0,0};uint8_t p[64*64*3];
 assert(gp_render_begin(GP_RENDER_GAME,64,64,clear));
 quad(0,.2f,255,0,0,.5f);quad(0,.8f,0,255,0,1);
 assert(gp_render_end());assert(gp_render_read_rgb(p,sizeof p));
 size_t at=(32*64+32)*3;assert(abs(p[at]-128)<=1&&p[at+1]==0&&abs(p[at+2]-128)<=1);
 /* Non-power-of-two upload, scaling and update work without NPOT extensions. */
 const uint8_t tex[]={255,0,0,255,0,255,0,255,0,0,255,255};
 uint32_t t=gp_render_texture_rgba(3,1,tex,sizeof tex,1);assert(t);
 for(int pass=0;pass<2;pass++){
  assert(gp_render_begin(GP_RENDER_FRONTEND,64,64,clear));quad(t,.5f,255,255,255,1);
  assert(gp_render_end());assert(gp_render_read_rgb(p,sizeof p));
  assert(p[(32*64+8)*3]==255&&p[(32*64+32)*3+1]==255&&p[(32*64+55)*3+2]==255);
  gp_render_present();assert(gp_render_texture_update_rgba(t,3,1,tex,sizeof tex));
 }
 assert(gp_render_texture_release(t));
 uint8_t checker[256*256*4];
 for(int y=0;y<256;y++)for(int x=0;x<256;x++){size_t at=(y*256+x)*4;checker[at]=checker[at+1]=checker[at+2]=((x+y)&1)?255:0;checker[at+3]=255;}
 t=gp_render_texture_rgba(256,256,checker,sizeof checker,0);assert(t);
 assert(gp_render_begin(GP_RENDER_GAME,64,64,clear));quad(t,.5f,255,255,255,1);
 assert(gp_render_end()&&gp_render_read_rgb(p,sizeof p));
 if(mipmaps)assert(abs(p[(32*64+32)*3]-128)<=2);
 for(size_t i=0;i<sizeof checker;i++)checker[i]=255;
 assert(gp_render_texture_update_rgba(t,256,256,checker,sizeof checker));
 assert(gp_render_begin(GP_RENDER_GAME,64,64,clear));quad(t,.5f,255,255,255,1);
 assert(gp_render_end()&&gp_render_read_rgb(p,sizeof p));assert(p[(32*64+32)*3]==255);
 assert(gp_render_texture_release(t));gp_render_close();SDL_DestroyWindow(w);
 puts("legacy depth, fog, NPOT texture, update, repeated frontend and presentation passed");
}

int main(void){
 const char* version=getenv("GP_TEST_GL_VERSION");
 if(version){const int v=gp_gl_version_parse(version);assert(v>=0);gp_render_version_configure(v);}
 assert(SDL_Init(SDL_INIT_VIDEO)==0);
 check(GP_RENDER_NEAREST,0,1);check(GP_RENDER_BILINEAR,0,1);check(GP_RENDER_SHARP_BILINEAR,0,1);
 check(GP_RENDER_CRISP,1,1);check(GP_RENDER_CRISP,1,4);SDL_Quit();
 puts("All legacy filters, mipmap minification/update and nearest HUD isolation passed");
}
