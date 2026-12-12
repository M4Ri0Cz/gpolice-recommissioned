/* Exercise the production loader without creating a window or GPU context. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "../src/render/native_render.h"
static struct {char font[4096];} s;
#include "../src/settings_font.inc"
#include <assert.h>
static unsigned uploads;
static int fail_upload;
uint32_t gp_render_texture_rgba(int w,int h,const uint8_t *pixels,size_t bytes,int nearest){
 assert(w==4096&&h==1728&&bytes==4096u*1728u*4&&nearest==1);
 assert(pixels&&pixels[0]==255&&pixels[1]==255&&pixels[2]==255);
 ++uploads;return fail_upload?0:42;
}
int main(int argc,char **argv){
 assert(argc==4);snprintf(s.font,sizeof s.font,"%s",argv[1]);
 int expected=atoi(argv[2]);fail_upload=atoi(argv[3]);
 assert(atlas(0)==expected);
 assert(atlas(0)==expected); /* A failure is latched; success reuses the texture. */
 if(expected){assert(uploads==1);assert(atlas(1)==1);assert(uploads==2);}
 else {assert(font_failed==1);assert(atlas(1)==0);assert(uploads==(unsigned)fail_upload);}
 return 0;
}
