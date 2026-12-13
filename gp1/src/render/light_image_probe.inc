/* Pixel-triggered follow-up. Every sampled game frame is read independently
 * of geometry classification. Bounded RAM packet journal, disk only on hits. */
#include <SDL2/SDL.h>
extern const char *gp_bench_section(void) __attribute__((weak));
extern int gp_render_light_frame_control(const char *,unsigned,const uint8_t *,size_t,int,int,int,unsigned);
enum { LIGHT_IMAGE_PACKETS=16384 };
typedef struct {
    uint32_t entry,address,texture,layer,projected,count;
    gp_render_material material;
    gp_render_vertex vertices[8];
    uint8_t scene[144],projection[80],raw[256];
    uint32_t polygon,base;uint16_t indices[8];
    uint64_t trace[16];uint32_t trace_count;
} light_image_packet;
static struct {
    int configured,on;unsigned game_frames,sampled,limit,captures,last_capture,count,overflow;
    uint8_t *pixels,*previous;size_t bytes;unsigned *columns;
    light_image_packet *packets;
    unsigned traces;uint8_t before[64];
} light_image;
static void light_image_state(uint8_t out[64]){
    memset(out,0,64);if(!memory.read)return;
    memory.read(memory.context,0x50b030,out,8);memory.read(memory.context,0x509e88,out+8,4);
    memory.read(memory.context,0x509e90,out+12,4);uint32_t eye=0;
    if(memory.read(memory.context,0x541d60,&eye,4)&&eye&&eye<=UINT32_MAX-0x22)memory.read(memory.context,eye+0x16,out+16,12);
    memory.read(memory.context,0x53dea4,out+28,18);
}
static void light_image_begin(int game){
    if(!light_image.configured){
        const char *v=getenv("GP_LIGHT_IMAGE_SCAN");light_image.on=v&&!strcmp(v,"1");
        light_image.configured=1;light_image.limit=6000;
        if(light_image.on){light_image.packets=calloc(LIGHT_IMAGE_PACKETS,sizeof *light_image.packets);
            if(!light_image.packets)abort();
            fprintf(stderr,"[light-image] all-frame pixel scan enabled; max 6000 frames, 8 captures; no geometry trigger\n");}
    }
    light_image.count=light_image.overflow=light_image.traces=0;if(game)light_image.game_frames++;
    if(light_image.on&&game)light_image_state(light_image.before);
}
static void light_image_draw(const gp_render_material *m,uint32_t texture,const gp_render_vertex *v,size_t n,int projected){
    if(!light_image.on||!light_probe.game||n<3||n>8||light_image.sampled>=light_image.limit)return;
    if(light_image.count==LIGHT_IMAGE_PACKETS){light_image.overflow++;return;}
    light_image_packet *p=&light_image.packets[light_image.count++];
    memset(p,0,sizeof *p);p->entry=light_entry;p->address=light_address;p->texture=texture;
    p->layer=depth_layer;p->projected=projected;p->count=(uint32_t)n;p->material=*m;
    memcpy(p->vertices,v,n*sizeof *v);
#ifdef _WIN32
    if(m->blend!=GP_BLEND_OFF&&n==4&&light_image.traces<32){
        float w=fabsf(v[1].x-v[0].x)+fabsf(v[2].x-v[0].x),h=fabsf(v[1].y-v[0].y)+fabsf(v[2].y-v[0].y);
        if(w>400||h>300){void *trace[16];p->trace_count=CaptureStackBackTrace(0,16,trace,NULL);
            for(unsigned i=0;i<p->trace_count;i++)p->trace[i]=(uintptr_t)trace[i];light_image.traces++;}
    }
#endif
    if(m->blend!=GP_BLEND_OFF&&memory.read){
        memory.read(memory.context,0x53e000,p->scene,sizeof p->scene);
        memory.read(memory.context,0x53dfb0,p->projection,sizeof p->projection);
        memcpy(&p->polygon,p->scene,4);memcpy(&p->base,p->scene+32,4);
        uint16_t count=0;
        if(p->polygon&&memory.read(memory.context,p->polygon,&count,2)&&count==n){
            memory.read(memory.context,p->polygon+2+count*2,p->indices,count*2);
            for(unsigned i=0;i<count;i++)if(p->base&&p->base<=UINT32_MAX-p->indices[i]*32u-32u)
                memory.read(memory.context,p->base+p->indices[i]*32u,p->raw+i*32,32);
        }
    }
}

/* Diagnostic counterfactual only: reconstruct range reduction from each
 * captured source record. A mapping is eligible only when OEM arithmetic
 * reproduces its stored projected coordinate exactly. No live draw changes. */
#include "../projection_range.h"
static struct { gp_render_vertex before,after; } light_range_map[4096];
static unsigned light_range_maps;
static int32_t light_i32(const void *p){int32_t v;memcpy(&v,p,4);return v;}
static int16_t light_i16(const void *p){int16_t v;memcpy(&v,p,2);return v;}
static void light_range_prepare(void){
    light_range_maps=0;
    for(unsigned k=0;k<light_image.count;k++){
        light_image_packet *p=&light_image.packets[k];if(!p->polygon||!p->base)continue;
        for(unsigned i=0;i<p->count;i++){
            gp_render_vertex after=p->vertices[i];int valid=1,change=0;
            const uint8_t *raw=p->raw+i*32;
            for(unsigned axis=0;axis<2;axis++){
                int32_t focal=light_i16(p->scene+(axis?0x5e:0x5c));
                int32_t product=light_i32(p->projection+(axis?0x18:0x28));
                unsigned shift=(unsigned)light_i16(p->scene+(axis?0x60:0x64))&31;
                if(!(focal&1)){valid=0;break;}
                /* Odd focal coefficients have a unique inverse modulo 2^32,
                 * including captures where the translation IMUL wrapped. */
                uint32_t inverse=(uint32_t)focal;
                for(unsigned n=0;n<5;n++)inverse*=2u-(uint32_t)focal*inverse;
                int32_t translation=(int32_t)((uint32_t)product*inverse);
                if(llabs((long long)translation)>6500000){valid=0;break;}
                int64_t local=(int64_t)light_i16(raw+24+axis*2)*focal;
                int64_t depth=(int64_t)light_i32(p->scene+0x10)+light_i16(raw+28);
                int64_t denominator=depth>>shift;if(!denominator){valid=0;break;}
                int32_t old_sum=(int32_t)((local>>shift)+product);
                int old=(int16_t)(((int64_t)old_sum/denominator)>>1);
                if(old!=light_i16(raw+axis*2)){valid=0;break;}
                uint32_t packed=(uint32_t)(uint16_t)focal<<16;
                uint32_t limit=gp_light_projection_limit(packed);unsigned extra=0;
                while(llabs((long long)translation)>limit&&shift+extra<30){translation>>=1;extra++;}
                if(!extra)continue;
                denominator=depth>>(shift+extra);if(!denominator){valid=0;break;}
                int64_t sum=(local>>(shift+extra))+(int64_t)translation*focal;
                if(sum<INT32_MIN||sum>INT32_MAX){valid=0;break;}
                int corrected=(int16_t)((sum/denominator)>>1);
                if(axis)after.y+=(float)(old-corrected);else after.x+=(float)(corrected-old);
                change|=corrected!=old;
            }
            if(valid&&change&&light_range_maps<4096){light_range_map[light_range_maps].before=p->vertices[i];
                light_range_map[light_range_maps++].after=after;}
        }
    }
    fprintf(stderr,"[light-replay] validated source-coordinate mappings=%u\n",light_range_maps);
}
int gp_native_light_replay_correct(gp_render_vertex *v){
    for(unsigned i=0;i<light_range_maps;i++)if(!memcmp(v,&light_range_map[i].before,sizeof *v)){
        *v=light_range_map[i].after;return 1;}
    return 0;
}
static void light_image_end(void){
    if(!light_image.on||!light_probe.game||!light_probe.dir||light_image.sampled>=light_image.limit)return;
    if(gp_bench_section&&strcmp(gp_bench_section(),"fly"))return;
    gp_render_info info;if(!gp_render_get_info(&info)||info.drawable_width<8||info.drawable_height<8)return;
    int w=info.drawable_width,h=info.drawable_height;size_t bytes=(size_t)w*h*3;
    if(bytes!=light_image.bytes){
        free(light_image.pixels);free(light_image.previous);free(light_image.columns);
        light_image.pixels=malloc(bytes);light_image.previous=calloc(1,bytes);light_image.columns=calloc(w,sizeof(unsigned));
        if(!light_image.pixels||!light_image.previous||!light_image.columns)abort();light_image.bytes=bytes;
    }
    if(!gp_render_read_rgb(light_image.pixels,bytes))abort();
    light_image.sampled++;memset(light_image.columns,0,w*sizeof(unsigned));
    unsigned best=0;int bx=0,by=0,axis=0;uint8_t *p=light_image.pixels;
    for(int y=8;y<h*4/5;y++){
        unsigned row=0;
        for(int x=3;x<w-3;x++){
            size_t at=((size_t)y*w+x)*3;int blue=p[at+2],red=p[at];
            if(blue<24||blue-red<20||blue*5<p[at+1]*4){row=0;light_image.columns[x]=0;continue;}
            int up=p[at-w*9+2],down=p[at+w*9+2],left=p[at-9+2],right=p[at+9+2];
            row=blue-(up>down?up:down)>=12?row+1:0;
            light_image.columns[x]=blue-(left>right?left:right)>=12?light_image.columns[x]+1:0;
            if(row>best){best=row;bx=x;by=y;axis=0;}
            if(light_image.columns[x]>best){best=light_image.columns[x];bx=x;by=y;axis=1;}
        }
    }
    if(best>=192&&light_image.captures<8&&light_image.game_frames-light_image.last_capture>=120){
        unsigned changed=0;
        for(unsigned i=0;i<best;i++){
            size_t at=((size_t)(by-(axis?(int)i:0))*w+bx-(axis?0:(int)i))*3;
            if(abs((int)p[at+2]-light_image.previous[at+2])>=12)changed++;
        }
        if(changed>=best/2){
            char name[4096];snprintf(name,sizeof name,"%s/image-%08u.ppm",light_probe.dir,light_probe.frame);
            FILE *f=fopen(name,"wb");if(!f)abort();fprintf(f,"P6\n%d %d\n255\n",w,h);
            if(fwrite(p,1,bytes,f)!=bytes||fclose(f))abort();
            snprintf(name,sizeof name,"%s/image-%08u.packets",light_probe.dir,light_probe.frame);
            f=fopen(name,"wb");if(!f)abort();uint32_t header[]={0x4c494d47,sizeof(light_image_packet),light_image.count,light_image.overflow};
            fwrite(header,sizeof header,1,f);fwrite(light_image.packets,sizeof *light_image.packets,light_image.count,f);fclose(f);
            snprintf(name,sizeof name,"%s/image-%08u.state",light_probe.dir,light_probe.frame);f=fopen(name,"wb");
            if(f){uint8_t after[64];light_image_state(after);fwrite(light_image.before,1,64,f);fwrite(after,1,64,f);
#ifdef _WIN32
                uint64_t module=(uintptr_t)GetModuleHandleW(NULL);fwrite(&module,8,1,f);
#endif
                fclose(f);}
            fprintf(stderr,"[light-image] frame=%u game_frame=%u sampled=%u axis=%d end=%d,%d run=%u changed=%u packets=%u overflow=%u\n",
                light_probe.frame,light_image.game_frames,light_image.sampled,axis,bx,by,best,changed,light_image.count,light_image.overflow);
            light_image.captures++;light_image.last_capture=light_image.game_frames;
            light_range_prepare();
            gp_render_light_frame_control(light_probe.dir,light_probe.frame,p,bytes,axis,bx,by,best);
        }
    }
    memcpy(light_image.previous,p,bytes);
    SDL_Delay(25); /* Bound only this observer's load; no spin/absolute deadline. */
    if(!(light_image.sampled%1000))fprintf(stderr,"[light-image] sampled=%u captures=%u\n",light_image.sampled,light_image.captures);
}
