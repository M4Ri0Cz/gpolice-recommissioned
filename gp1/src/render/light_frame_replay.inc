/* In-process replay of the exact recorded GL calls, not a second renderer.
 * Only a byte-identical baseline replay is eligible for draw ablation. */
typedef struct { unsigned ordinal;uint32_t texture;GLsizei indices;uintptr_t offset;
                 const q_args_gl_BufferData *upload; } light_gl_draw;
static light_gl_draw light_gl_draws[2048];static unsigned light_gl_count;
static int light_gl_covers(const light_gl_draw *d,float x,float y){
    if(!d->upload||!d->upload->a2||d->indices<3||d->offset+(uint64_t)d->indices*4>(uint64_t)d->upload->a1)return 1;
    const uint8_t *bytes=d->upload->a2;float x0=1e30f,y0=1e30f,x1=-1e30f,y1=-1e30f;
    for(int i=0;i<d->indices;i++){
        uint32_t ix;memcpy(&ix,bytes+d->offset+i*4,4);
        if((uint64_t)(ix+1)*sizeof(gp_render_vertex)>d->offset)return 1;
        gp_render_vertex v;memcpy(&v,bytes+(size_t)ix*sizeof v,sizeof v);
        x0=fminf(x0,v.x);x1=fmaxf(x1,v.x);y0=fminf(y0,v.y);y1=fmaxf(y1,v.y);
    }
    return x>=x0-4&&x<=x1+4&&y>=y0-4&&y<=y1+4;
}
static void light_gl_execute(int skip,int collect){
    int blend=0,depth=0;GLenum src=0,dst=0,unit=GL_TEXTURE0;GLuint program=0,texture=0;unsigned ordinal=0;
    const q_args_gl_BufferData *upload=NULL;
    if(collect)light_gl_count=0;
    for(size_t at=0;at<q_light.used;){
        q_header *h=(void *)(q_light.bytes+at);void *args=(uint8_t *)h+Q_HEADER;at+=h->size;
        if(h->exec==exec_check)continue;
        if(h->exec==exec_gl_Enable){GLenum v=((q_args_gl_Enable *)args)->a0;if(v==GL_BLEND)blend=1;if(v==GL_DEPTH_TEST)depth=1;}
        if(h->exec==exec_gl_Disable){GLenum v=((q_args_gl_Disable *)args)->a0;if(v==GL_BLEND)blend=0;if(v==GL_DEPTH_TEST)depth=0;}
        if(h->exec==exec_gl_BlendFunc){q_args_gl_BlendFunc *c=args;src=c->a0;dst=c->a1;}
        if(h->exec==exec_gl_UseProgram)program=((q_args_gl_UseProgram *)args)->a0;
        if(h->exec==exec_gl_ActiveTexture)unit=((q_args_gl_ActiveTexture *)args)->a0;
        if(h->exec==exec_gl_BindTexture){q_args_gl_BindTexture *c=args;if(c->a0==GL_TEXTURE_2D&&unit==GL_TEXTURE0)texture=c->a1;}
        if(h->exec==exec_gl_BufferData){q_args_gl_BufferData *c=args;if(c->a0==GL_ARRAY_BUFFER)upload=c;}
        if(h->exec==exec_gl_DrawElements){
            q_args_gl_DrawElements *c=args;unsigned id=ordinal++;
            if(collect&&blend&&dst==GL_ONE&&(src==GL_ONE||src==GL_SRC_ALPHA)&&light_gl_count<2048)
                light_gl_draws[light_gl_count++]=(light_gl_draw){id,texture,c->a1,(uintptr_t)c->a3,upload};
            if(id==(unsigned)skip)continue;
        }
        (void)program;h->exec(args);
    }
}
static int light_write_ppm(const char *dir,unsigned frame,const char *label,const uint8_t *rgb){
    char name[4096];snprintf(name,sizeof name,"%s/replay-%08u-%s.ppm",dir,frame,label);
    FILE *f=fopen(name,"wb");if(!f)return 0;size_t bytes=(size_t)r.info.drawable_width*r.info.drawable_height*3;
    fprintf(f,"P6\n%d %d\n255\n",r.info.drawable_width,r.info.drawable_height);
    size_t written=fwrite(rgb,1,bytes,f);int closed=fclose(f);return written==bytes&&!closed;
}

extern int gp_native_light_replay_correct(gp_render_vertex *) __attribute__((weak));
typedef struct {gp_render_vertex *address,before;} light_gl_edit;
static light_gl_edit light_gl_edits[4096];
static unsigned light_gl_apply_range(void){
    unsigned count=0;const q_args_gl_BufferData *upload=NULL;
    if(!gp_native_light_replay_correct)return 0;
    for(size_t at=0;at<q_light.used;){
        q_header *h=(void *)(q_light.bytes+at);void *args=(uint8_t *)h+Q_HEADER;at+=h->size;
        if(h->exec==exec_gl_BufferData){q_args_gl_BufferData *c=args;if(c->a0==GL_ARRAY_BUFFER)upload=c;}
        if(h->exec!=exec_gl_DrawElements||!upload||!upload->a2)continue;
        q_args_gl_DrawElements *d=args;uintptr_t offset=(uintptr_t)d->a3;
        if(d->a1<0||offset+(uint64_t)d->a1*4>(uint64_t)upload->a1)continue;
        for(int i=0;i<d->a1;i++){
            uint32_t ix;memcpy(&ix,(const uint8_t *)upload->a2+offset+i*4,4);
            if(((uint64_t)ix+1)*sizeof(gp_render_vertex)>offset)continue;
            gp_render_vertex *v=(void *)((uint8_t *)upload->a2+(size_t)ix*sizeof *v);unsigned seen=0;
            for(unsigned n=0;n<count;n++)seen|=light_gl_edits[n].address==v;
            if(seen||count==4096)continue;
            gp_render_vertex corrected=*v;
            if(gp_native_light_replay_correct(&corrected)){
                light_gl_edits[count++]=(light_gl_edit){v,*v};*v=corrected;
            }
        }
    }
    return count;
}
int gp_render_light_frame_control(const char *dir,unsigned frame,const uint8_t *original,size_t bytes,int axis,int x,int y,unsigned span){
    static unsigned attempts;if(attempts>=4||!q_light.on)return 0;attempts++;
    if(q_light.bad||!q_light.used){fprintf(stderr,"[light-replay] frame=%u rejected: non-self-contained GL stream (bad=%d bytes=%zu)\n",frame,q_light.bad,q_light.used);return 0;}
    uint8_t *replay=malloc(bytes),*line=malloc((size_t)span*3);if(!replay||!line)abort();
    queue_exclusive_begin();light_gl_execute(-1,1);
    int ok=read_rgb_now(replay,bytes);size_t changed=0;
    if(ok)for(size_t i=0;i<bytes;i++)changed+=original[i]!=replay[i];
    fprintf(stderr,"[light-replay] frame=%u baseline_changed_bytes=%zu candidates=%u bytes=%zu\n",frame,changed,light_gl_count,q_light.used);
    if(!ok||changed){light_write_ppm(dir,frame,"baseline-mismatch",replay);queue_exclusive_end();free(replay);free(line);return 0;}
    light_write_ppm(dir,frame,"baseline-identical",replay);
    int best=-1;unsigned best_erased=0;long best_score=0;
    for(unsigned c=0;c<light_gl_count;c++){
        if(!light_gl_covers(&light_gl_draws[c],axis?x:x-span/2,axis?y-span/2:y))continue;
        light_gl_execute((int)light_gl_draws[c].ordinal,0);
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.present_framebuffer);gl_PixelStorei(GL_PACK_ALIGNMENT,1);
        if(!axis)gl_ReadPixels(x-(int)span+1,r.info.drawable_height-y-1,span,1,GL_RGB,GL_UNSIGNED_BYTE,line);
        else gl_ReadPixels(x,r.info.drawable_height-y-1,1,span,GL_RGB,GL_UNSIGNED_BYTE,line);
        long score=0;unsigned erased=0;
        for(unsigned i=0;i<span;i++){
            int sx=axis?x:x-(int)span+1+(int)i,sy=axis?y-(int)i:y;
            size_t original_at=((size_t)sy*r.info.drawable_width+sx)*3;
            int drop=(int)original[original_at+2]-line[i*3+2];score+=drop;if(drop>=12)erased++;
        }
        if(score>best_score){best_score=score;best=(int)c;best_erased=erased;}
    }
    if(best>=0){
        light_gl_draw *d=&light_gl_draws[best];light_gl_execute((int)d->ordinal,0);read_rgb_now(replay,bytes);
        light_write_ppm(dir,frame,"without-draw",replay);
        char name[4096];snprintf(name,sizeof name,"%s/replay-%08u-draw.txt",dir,frame);FILE *f=fopen(name,"w");
        uint32_t native_texture=0;
        for(unsigned i=1;i<GP_RENDER_TEXTURE_CAPACITY;i++)if(r.textures[i].object==d->texture)native_texture=(uint32_t)r.textures[i].generation<<16|i;
        if(f){fprintf(f,"ordinal=%u texture_object=%u native_texture=%u index_count=%d index_offset=%llu upload_bytes=%lld erased=%u/%u score=%ld\n",
            d->ordinal,d->texture,native_texture,d->indices,(unsigned long long)d->offset,(long long)(d->upload?d->upload->a1:0),best_erased,span,best_score);fclose(f);}
        if(d->upload&&d->upload->a2&&d->upload->a1>0&&d->upload->a1<16*1024*1024){
            snprintf(name,sizeof name,"%s/replay-%08u-draw.vbo",dir,frame);f=fopen(name,"wb");
            if(f){fwrite(d->upload->a2,1,(size_t)d->upload->a1,f);fclose(f);}}
        fprintf(stderr,"[light-replay] frame=%u GL_draw=%u texture_object=%u erased=%u/%u score=%ld\n",frame,d->ordinal,d->texture,best_erased,span,best_score);
    }
    unsigned edits=light_gl_apply_range();
    if(edits){
        light_gl_execute(-1,0);read_rgb_now(replay,bytes);
        light_write_ppm(dir,frame,"range-corrected",replay);
        unsigned erased=0;size_t changed_range=0;
        for(size_t i=0;i<bytes;i++)changed_range+=original[i]!=replay[i];
        for(unsigned i=0;i<span;i++){
            size_t pos=((size_t)(y-(axis?(int)i:0))*r.info.drawable_width+x-(axis?0:(int)i))*3;
            if((int)original[pos+2]-replay[pos+2]>=12)erased++;
        }
        fprintf(stderr,"[light-replay] frame=%u range_corrected_vertices=%u erased=%u/%u changed_bytes=%zu\n",frame,edits,erased,span,changed_range);
        for(unsigned i=0;i<edits;i++)*light_gl_edits[i].address=light_gl_edits[i].before;
    }
    light_gl_execute(-1,0);read_rgb_now(replay,bytes);changed=0;
    for(size_t i=0;i<bytes;i++)changed+=original[i]!=replay[i];
    fprintf(stderr,"[light-replay] frame=%u restored_changed_bytes=%zu\n",frame,changed);
    queue_exclusive_end();free(replay);free(line);return best>=0&&best_erased*4>=span*3&&!changed;
}
