#include "../host_path_io.h"
/* C056 masters become direct native GPU textures. The original menu still
 * supplies all pulse colours, dynamic geometry, text, layout and input. */
#include "frontend_art.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const unsigned ids[6]={1422,1434,1454,6935,1464,2037};
static const uint32_t originals[5]={0x0db8f57d,0x341aa848,0xbf1cdcef,0xe8d39585,0xa5731774};
typedef struct {unsigned id,width,height;size_t bytes;uint8_t *pixels;uint32_t texture;} master;
struct gp_frontend_art {master images[6];char error[256];};
static uint32_t crc32(const uint8_t *p,size_t size) {
    uint32_t c=~0u;while(size--){c^=*p++;for(unsigned k=0;k<8;++k)c=(c>>1)^(0xedb88320u&(0u-(c&1)));}return ~c;
}
static unsigned word(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int index_of(unsigned id){for(unsigned i=0;i<6;++i)if(id==ids[i])return (int)i;return -1;}
static int fail(gp_frontend_art *art,const char *message){snprintf(art->error,sizeof art->error,"%s",message);return -1;}
gp_frontend_art *gp_frontend_art_load(const char *path,char *error,size_t size) {
    gp_frontend_art *art=calloc(1,sizeof *art);const char *failure="Cannot allocate native menu artwork";
    FILE *file=NULL;if(!art)goto bad;
    file=gp_host_fopen(path,"rb");failure="Cannot open native menu master pack";if(!file)goto bad;
    uint8_t header[12];failure="Invalid native menu master header";
    if(fread(header,1,sizeof header,file)!=sizeof header||memcmp(header,"GPMENU01",8)||(word(header+8)<4||word(header+8)>6))goto bad;
    for(unsigned i=0;i<word(header+8);++i) {
        uint8_t entry[20];failure="Invalid native menu master record";
        if(fread(entry,1,sizeof entry,file)!=sizeof entry)goto bad;
        master *m=&art->images[i];m->id=word(entry);m->width=word(entry+4);m->height=word(entry+8);m->bytes=word(entry+12);
        if(m->id!=ids[i]||m->width<640||m->width>4096||m->height<480||m->height>3072||m->bytes!=(size_t)m->width*m->height*4)goto bad;
        if(m->id==2037&&(m->width!=1536||m->height!=1024)){failure="Invalid loading artwork dimensions";goto bad;}
        m->pixels=malloc(m->bytes);failure="Cannot allocate native menu master pixels";if(!m->pixels)goto bad;
        failure="Truncated or corrupt native menu master pixels";
        if(fread(m->pixels,1,m->bytes,file)!=m->bytes||crc32(m->pixels,m->bytes)!=word(entry+16))goto bad;
        /* Pack stores canonical BGRA8; native upload takes canonical RGBA8.
         * This is channel order only: no downsampling or RGB565 intermediate. */
        for(size_t p=0;p<m->bytes;p+=4){uint8_t b=m->pixels[p];m->pixels[p]=m->pixels[p+2];m->pixels[p+2]=b;}
    }
    failure="Trailing data in native menu master pack";if(fgetc(file)!=EOF||ferror(file))goto bad;
    fclose(file);if(size)*error=0;return art;
bad:
    if(size)snprintf(error,size,"%s",failure);
    if(file)fclose(file);
    gp_frontend_art_destroy(art);return NULL;
}
int gp_frontend_art_dimensions(const gp_frontend_art *art,unsigned id,unsigned *width,unsigned *height) {
    int i=index_of(id);if(!art||i<0||!art->images[i].pixels||!width||!height)return 0;
    *width=art->images[i].width;*height=art->images[i].height;return 1;
}
int gp_frontend_art_draw(gp_frontend_art *art,unsigned id) {
    int i=index_of(id);if(!art||i<0||!art->images[i].pixels)return 0;master *m=&art->images[i];
    if(!m->texture){m->texture=gp_render_texture_rgba((int)m->width,(int)m->height,m->pixels,m->bytes,0);if(!m->texture)return fail(art,gp_render_error());}
    /* Fit the slightly taller1447x1087 B1 master without cropping/stretching.
     * The native backend independently maps this640x480 viewport to output. */
    float scale=640.f/m->width;if(480.f/m->height<scale)scale=480.f/m->height;
    float w=m->width*scale,h=m->height*scale,x=(640-w)*.5f,y=(480-h)*.5f;
    gp_render_vertex v[4]={{x,y,0,1,0,0,{255,255,255,255}},{x+w,y,0,1,1,0,{255,255,255,255}},
        {x+w,y+h,0,1,1,1,{255,255,255,255}},{x,y+h,0,1,0,1,{255,255,255,255}}};
    const uint32_t ix[]={0,1,2,0,2,3};
    if(!gp_render_draw(GP_RENDER_UI,m->texture,v,4,ix,6))return fail(art,gp_render_error());
    art->error[0]=0;return 1;
}
void gp_frontend_art_release_gpu(gp_frontend_art *art) {
    if(art)for(unsigned i=0;i<6;++i)if(art->images[i].texture){gp_render_texture_release(art->images[i].texture);art->images[i].texture=0;}
}
void gp_frontend_art_destroy(gp_frontend_art *art) {
    if(!art)return;
    gp_frontend_art_release_gpu(art);for(unsigned i=0;i<6;++i)free(art->images[i].pixels);free(art);
}
const char *gp_frontend_art_error(const gp_frontend_art *art){return art?art->error:"Missing native menu artwork";}
unsigned gp_frontend_original_id(const uint8_t *pixels,size_t bytes) {
    if(!pixels||bytes!=640*480*2)return 0;
    uint32_t crc=crc32(pixels,bytes);for(unsigned i=0;i<5;++i)if(crc==originals[i])return ids[i];return 0;
}

/* OEM 458EA4 draws loading1..4 through 46C158/49D0B4. The visible
 * original bounds are reconstructed from 127-source/128-destination tiles.
 * Keep the source pixels intact; crop with UVs, fit without distortion. */
int gp_frontend_art_loading_draw(gp_frontend_art *art,uint32_t handle,
    int logical_width,int logical_height,int physical_width,int physical_height) {
    if(handle!=0x51d2c4u&&handle!=0x51d2d0u&&handle!=0x51d2dcu&&handle!=0x51d2e8u)return 0;
    if(!art||!art->images[5].pixels)return 0;
    if(logical_width<=0||logical_height<=0||physical_width<=0||physical_height<=0)
        return fail(art,"Invalid loading artwork viewport");
    /* First tile draws the complete emblem. Remaining emblem tiles are
     * consumed only when the complete replacement is available. */
    if(handle==0x51d2d0u||handle==0x51d2dcu)return 1;
    master *m=&art->images[5];
    if(!m->texture){m->texture=gp_render_texture_rgba(m->width,m->height,m->pixels,m->bytes,0);if(!m->texture)return fail(art,gp_render_error());}
    int label=handle==0x51d2e8u;
    float sx=label?495:114,sy=label?768:85,sw=label?556:1279,sh=label?159:675;
    /* 640x480 anchors: tile1=(155,120), label=(278,280), source y=1.
     * Centre within the original visible bounds, retaining source aspect. */
    float bx=label?278+128.f/127:155+31*128.f/127;
    float by=label?280+128.f/127:120+3*128.f/127;
    float bw=(label?86:269)*128.f/127,bh=(label?24:124)*128.f/127;
    float fit=bw/sw;if(bh/sh<fit)fit=bh/sh;
    float w=sw*fit,h=sh*fit,x=bx+(bw-w)*.5f,y=by+(bh-h)*.5f;
    /* Some loading frames already use game dimensions while the renderer
     * still owns a frontend viewport. Convert through its actual pixel area
     * so both cases retain a centred 4:3 layout and square image pixels. */
    float scale=physical_width/640.f;if(physical_height/480.f<scale)scale=physical_height/480.f;
    x=((physical_width-640*scale)*.5f+x*scale)*logical_width/physical_width;
    y=((physical_height-480*scale)*.5f+y*scale)*logical_height/physical_height;
    w*=scale*logical_width/physical_width;h*=scale*logical_height/physical_height;
    float u=sx/m->width,v=sy/m->height,ur=(sx+sw)/m->width,vb=(sy+sh)/m->height;
    gp_render_vertex vertices[4]={{x,y,0,1,u,v,{255,255,255,255}},{x+w,y,0,1,ur,v,{255,255,255,255}},
        {x+w,y+h,0,1,ur,vb,{255,255,255,255}},{x,y+h,0,1,u,vb,{255,255,255,255}}};
    const uint32_t indices[]={0,1,2,0,2,3};
    if(!gp_render_draw(GP_RENDER_UI,m->texture,vertices,4,indices,6))return fail(art,gp_render_error());
    art->error[0]=0;return 1;
}
