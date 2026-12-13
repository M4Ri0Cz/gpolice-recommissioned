/* Opt-in, bounded GP1-008 observation. Never changes a draw or its ordering. */
#include <math.h>
#ifdef _WIN32
#include <windows.h>
#endif
static struct {
    const char *dir; unsigned initialized,frame,draw,events,captures,pending,game;
} light_probe;
static uint32_t light_entry,light_address;
#include "light_image_probe.inc"
void gp_native_light_probe_source(uint32_t entry,uint32_t address){light_entry=entry;light_address=address;}
static void light_dump(uint32_t address,size_t bytes){
    uint8_t b[256];if(!address||bytes>sizeof b||!memory.read||!memory.read(memory.context,address,b,bytes))return;
    fprintf(stderr,"[light-probe] raw %08x ",address);
    for(size_t i=0;i<bytes;i++)fprintf(stderr,"%02x",b[i]);fputc('\n',stderr);
}
void gp_native_light_probe_begin(int game){
    if(!light_probe.initialized){light_probe.dir=getenv("GP_LIGHT_PROBE_DIR");light_probe.initialized=1;
        if(light_probe.dir&&!*light_probe.dir)light_probe.dir=NULL;
        if(light_probe.dir)fprintf(stderr,"[light-probe] enabled: 128 events, 16 RGB captures; individual bridge draw ordinals, not GL call ordinals\n");}
    light_probe.game=game;light_probe.frame++;light_probe.draw=0;light_probe.pending=0;
    light_image_begin(game);
    light_entry=light_address=0;
}
static void light_probe_draw(const gp_render_material *m,uint32_t texture,
                            const gp_render_vertex *v,size_t n,int projected){
    light_image_draw(m,texture,v,n,projected);
    if(light_image.on)return;
    if(!light_probe.dir||!light_probe.game||light_probe.events>=128)return;
    unsigned draw=++light_probe.draw;
    if(!texture||m->blend==GP_BLEND_OFF||n<3||n>8)return;
    float x0=v[0].x,x1=x0,y0=v[0].y,y1=y0;
    for(size_t i=1;i<n;i++){
        x0=fminf(x0,v[i].x);x1=fmaxf(x1,v[i].x);
        y0=fminf(y0,v[i].y);y1=fmaxf(y1,v[i].y);
    }
    gp_render_info info;if(!gp_render_get_info(&info))return;
    float w=x1-x0,h=y1-y0;
    if(x1<0||y1<0||x0>=info.logical_width||y0>=info.logical_height)return;
    /* A large engine glow intersecting the viewport may legitimately leave
     * a thin edge strip. Keep the screen interior as the diagnostic scope. */
    if((h<=3&&(y0<4||y1>info.logical_height-4))||
       (w<=3&&(x0<4||x1>info.logical_width-4)))return;
    if(!((w>info.logical_width*.25f&&h<=3&&w>64*fmaxf(h,.01f))||
         (h>info.logical_height*.25f&&w<=3&&h>64*fmaxf(w,.01f))))return;
    light_probe.events++;light_probe.pending=1;
#ifdef _WIN32
    if(light_probe.events<=4){void *trace[32];USHORT count=CaptureStackBackTrace(0,32,trace,NULL);
        fprintf(stderr,"[light-probe] stack base=%p",GetModuleHandleW(NULL));
        for(USHORT i=0;i<count;i++)fprintf(stderr," %p",trace[i]);fputc('\n',stderr);}
#endif
    fprintf(stderr,"[light-probe] source entry=%08x address=%08x\n",light_entry,light_address);
    light_dump(light_address,32);light_dump(0x53e000,144);light_dump(0x53dfb0,80);
    uint32_t polygon=0,base=0;
    if(memory.read&&memory.read(memory.context,0x53e000,&polygon,4)&&memory.read(memory.context,0x53e020,&base,4)){
        uint16_t corners=0;
        if(polygon&&memory.read(memory.context,polygon,&corners,2)&&corners<=8){
            light_dump(polygon,8+corners*8);
            for(unsigned i=0;i<corners;i++){
                uint16_t index=0;
                if(memory.read(memory.context,polygon+2+corners*2+i*2,&index,2)&&base&&base<=UINT32_MAX-index*32u-32u)
                    light_dump(base+index*32u,32);
            }
        }
    }
    fprintf(stderr,"[light-probe] frame=%u draw=%u texture=%u blend=%d projected=%d layer=%u n=%zu bbox=%g,%g,%g,%g packet=%llu\n",
        light_probe.frame,draw,texture,m->blend,projected,depth_layer,n,x0,y0,x1,y1,
        (unsigned long long)(info.submitted_packets+1));
    for(size_t i=0;i<n;i++)fprintf(stderr,"[light-probe] v%zu xy=%g,%g z=%g rhw=%g uv=%g,%g rgba=%u,%u,%u,%u\n",
        i,v[i].x,v[i].y,v[i].depth,v[i].reciprocal_w,v[i].u,v[i].v,
        v[i].rgba[0],v[i].rgba[1],v[i].rgba[2],v[i].rgba[3]);
}
void gp_native_light_probe_end(void){
    if(light_image.on){light_image_end();return;}
    if(!light_probe.dir||!light_probe.pending||light_probe.captures>=16)return;
    gp_render_info info;if(!gp_render_get_info(&info)||info.drawable_width<1||info.drawable_height<1)return;
    size_t bytes=(size_t)info.drawable_width*info.drawable_height*3;
    uint8_t *pixels=malloc(bytes);char name[4096];
    if(!pixels)return;
    if(gp_render_read_rgb(pixels,bytes)){
        snprintf(name,sizeof name,"%s/light-%08u.ppm",light_probe.dir,light_probe.frame);
        FILE *f=fopen(name,"wb");if(f){int header=fprintf(f,"P6\n%d %d\n255\n",info.drawable_width,info.drawable_height);
            size_t written=fwrite(pixels,1,bytes,f);int closed=fclose(f);
            if(header>0&&written==bytes&&!closed)light_probe.captures++;
            else fprintf(stderr,"[light-probe] incomplete capture: %s\n",name);
        }else fprintf(stderr,"[light-probe] cannot open capture: %s\n",name);
    }
    free(pixels);
}
