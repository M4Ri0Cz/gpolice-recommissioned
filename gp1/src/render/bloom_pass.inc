/* Input state is separate from GPU targets: resize preserves the switch.
 * SDL may invoke the event watch off-thread. Only the frame owner changes the
 * renderer; atomic pending presses also retain taps between rendered frames. */
static int bloom_enabled=1;
static SDL_atomic_t menu_controls;
void gp_render_menu_controls(int blocked){SDL_AtomicSet(&menu_controls,blocked);}
static SDL_atomic_t bloom_key_pending,bloom_key_focused;
static int bloom_scan=-1,bloom_extra_held;
static int (*bloom_extra)(void);
void gp_render_bloom_shortcut(int scancode,int (*extra)(void)) {
    bloom_scan=scancode;bloom_extra=extra;bloom_extra_held=extra && extra();
    SDL_AtomicSet(&bloom_key_pending,0);
}
static unsigned bloom_cache_key(void){
    const char *off=getenv("GP_BLOOM");
    return bloom_enabled&&!(off&&!strcmp(off,"0"))?r.options.bloom_strength:0;
}
static void bloom_controls_reset(void){
    bloom_enabled=1;SDL_AtomicSet(&bloom_key_pending,0);SDL_AtomicSet(&bloom_key_focused,0);
}
void gp_render_bloom_set_enabled(int enabled){bloom_enabled=!!enabled;}
static void bloom_input_open(void){
    SDL_AtomicSet(&bloom_key_pending,0);
    SDL_AtomicSet(&bloom_key_focused,!!(SDL_GetWindowFlags(r.window)&SDL_WINDOW_INPUT_FOCUS));
}
static void bloom_input_event(const SDL_Event *event){
    if(event->type==SDL_WINDOWEVENT&&event->window.windowID==r.window_id){
        if(event->window.event==SDL_WINDOWEVENT_FOCUS_GAINED)SDL_AtomicSet(&bloom_key_focused,1);
        else if(event->window.event==SDL_WINDOWEVENT_FOCUS_LOST){
            SDL_AtomicSet(&bloom_key_focused,0);SDL_AtomicSet(&bloom_key_pending,0);
        }
    }
    if(event->type==SDL_KEYDOWN&&event->key.windowID==r.window_id&&
       (int)event->key.keysym.scancode==bloom_scan&&!event->key.repeat&&
       SDL_AtomicGet(&bloom_key_focused)&&!SDL_AtomicGet(&menu_controls))SDL_AtomicAdd(&bloom_key_pending,1);
}
static void bloom_input_frame(void){
    int extra=bloom_extra && bloom_extra();
    int edge=extra && !bloom_extra_held && SDL_AtomicGet(&bloom_key_focused) && !SDL_AtomicGet(&menu_controls);
    bloom_extra_held=extra;
    if(!((SDL_AtomicSet(&bloom_key_pending,0)+edge)&1))return;
    bloom_enabled=!bloom_enabled;
    fprintf(stderr,"[bloom] selective bloom %s (strength=%u, session only)\n",
        bloom_enabled?"ON":"OFF",r.options.bloom_strength);
}
/* Selective world emission. Ordinary fragments overwrite/attenuate the mask
 * with the same depth, coverage and blending as colour; blur never reads colour. */
static struct {
    GLuint emission,ms,resolve,work[2],fbo[2],program,vao;
    GLint step,mode,gain,bounds,cut;
    int width,height,samples,active,failed,view,ui;
    uint64_t scene_generation;
    unsigned frames;
    int sources,rect[4];float minx,miny,maxx,maxy;
    /* Sources that drive the bloom past its ordinary range (glare, below): the weapons' hot layers, and
     * apart from them (21 December 2026) the craft engine jets' hot layers (material.glare_engine). */
    int glare;float glare_minx,glare_miny,glare_maxx,glare_maxy;
    int engine_glare;float engine_minx,engine_miny,engine_maxx,engine_maxy;
} bloom;
/* Medium effects (docs/WEAPON-EFFECTS.md#glare). Ordinary emitters write at
 * most 1 a channel. A hot effect layer writes GP_RENDER_FX_GLARE_GAIN times
 * its colour; what stands above the threshold feeds a second halo, blurred
 * much wider than the standard one and added after it. Off, or with no such
 * layer in the frame, the bloom is exactly what it was. */
static int fx_glare_enabled;
static const float glare_threshold=1.25f,glare_gain=.4f,glare_cap=.32f;
void gp_render_fx_glare_enable(int enabled){fx_glare_enabled=!!enabled;}
/* The engine jets' own pass thresholds at its own cut (21 December 2026, verdict 3); until weapon_fx.c sets it,
 * the weapons' threshold. */
static float engine_glare_cut=1.25f;
void gp_render_fx_engine_glare_cut(float cut){engine_glare_cut=cut>0?cut:glare_threshold;}
static void bloom_close(void){
    if(gl_DeleteTextures){gl_DeleteTextures(1,&bloom.emission);gl_DeleteTextures(2,bloom.work);}
    if(gl_DeleteRenderbuffers)gl_DeleteRenderbuffers(1,&bloom.ms);
    if(gl_DeleteFramebuffers){gl_DeleteFramebuffers(1,&bloom.resolve);gl_DeleteFramebuffers(2,bloom.fbo);}
    if(gl_DeleteProgram&&bloom.program)gl_DeleteProgram(bloom.program);
    if(gl_DeleteVertexArrays&&bloom.vao)gl_DeleteVertexArrays(1,&bloom.vao);
    memset(&bloom,0,sizeof bloom);
}
int gp_render_bloom_active(void){return bloom.active&&!bloom.ui;}
static float bloom_source_gain(const gp_render_material *m,const image *im){
    if(!bloom.active||m->surface_decal)return 0;
    if(bloom.ui)return !m->depth_test?(im?im->ui_emission_gain:m->ui_emission_gain):0;
    return m->depth_test&&!m->hud_width?(im&&im->atlas!=2?(im->hud_w?0:im->emission_gain):m->emission_gain):0; /* 2: a fire atlas (fx_art.inc) */
}
/* World emitters use their emission mask. In the interface pass a cockpit
 * screen or lamp image glows only in its lit texels (docs/SELECTIVE-BLOOM.md);
 * other interface emitters have no lit mask and stay unmasked. */
static GLuint bloom_mask(const image *im,float gain){
    if(!gain||!im)return r.white;
    if(bloom.ui)return im->lit_mask?im->lit_mask:r.white;
    return im->emission_mask?im->emission_mask:r.white;
}
static void bloom_draw_state(const gp_render_material *m,uint32_t texture,const stream_command *previous){
    if(!previous || (bloom.active && m->surface_decal!=previous->material.surface_decal)){
        const GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
        gl_DrawBuffers(bloom.active&&!m->surface_decal?2:1,buffers);
    }
    if(!previous)gl_Uniform1i(ui_emission_uniform,bloom.ui);
    const image *im=texture?&r.textures[texture&65535]:NULL;
    float gain=bloom_source_gain(m,im);
    const image *old=previous&&previous->texture?&r.textures[previous->texture&65535]:NULL;
    float old_gain=previous?bloom_source_gain(&previous->material,old):0;
    if(!previous || gain!=old_gain)gl_Uniform1f(emission_uniform,gain);
    GLuint mask=bloom_mask(im,gain);
    if(!previous || mask!=bloom_mask(old,old_gain)){
        gl_ActiveTexture(GL_TEXTURE1);gl_BindTexture(GL_TEXTURE_2D,mask);
        gl_ActiveTexture(GL_TEXTURE0);
    }
}
/* Conservative screen bounds of selected geometry. Empty/background pixels
 * outside these bounds need neither blur shading nor a colour-target blend. */
static void bloom_note(const gp_render_material *m,uint32_t texture,const gp_render_vertex *v,size_t n,float visibility){
    if(visibility<=0)return;
    const image *im=texture?&r.textures[texture&65535]:NULL;
    const int ours=!im||im->atlas==2; /* our own shapes, plain or with a fire atlas */
    if(bloom_source_gain(m,im)<=0)return;
    unsigned peak=0,alpha=0;
    for(size_t i=0;i<n;i++){for(unsigned c=0;c<3;c++)if(v[i].rgba[c]>peak)peak=v[i].rgba[c];if(v[i].rgba[3]>alpha)alpha=v[i].rgba[3];}
    if(!peak||(!alpha&&m->blend!=GP_BLEND_ONE_ONE&&m->blend!=GP_BLEND_OFF))return;
    bloom.sources=1;
    for(size_t i=0;i<n;i++){bloom.minx=fminf(bloom.minx,v[i].x);bloom.maxx=fmaxf(bloom.maxx,v[i].x);bloom.miny=fminf(bloom.miny,v[i].y);bloom.maxy=fmaxf(bloom.maxy,v[i].y);}
    if(fx_glare_enabled&&!bloom.ui&&ours&&m->emission_gain>1&&m->glare_engine){
        bloom.engine_glare=1;
        for(size_t i=0;i<n;i++){
            bloom.engine_minx=fminf(bloom.engine_minx,v[i].x);bloom.engine_maxx=fmaxf(bloom.engine_maxx,v[i].x);
            bloom.engine_miny=fminf(bloom.engine_miny,v[i].y);bloom.engine_maxy=fmaxf(bloom.engine_maxy,v[i].y);
        }
    }else if(fx_glare_enabled&&!bloom.ui&&ours&&m->emission_gain>1){
        bloom.glare=1;
        for(size_t i=0;i<n;i++){
            bloom.glare_minx=fminf(bloom.glare_minx,v[i].x);bloom.glare_maxx=fmaxf(bloom.glare_maxx,v[i].x);
            bloom.glare_miny=fminf(bloom.glare_miny,v[i].y);bloom.glare_maxy=fmaxf(bloom.glare_maxy,v[i].y);
        }
    }
}
static int bloom_texture(GLuint *texture,int w,int h){
    if(!new_texture_name(texture,"bloom target"))return 0;
    gl_BindTexture(GL_TEXTURE_2D,*texture);
    /* RGB floating storage: source alpha still supplies blend factors. */
    gl_TexImage2D(GL_TEXTURE_2D,0,GL_R11F_G11F_B10F,w,h,0,GL_RGB,GL_FLOAT,NULL);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return 1;
}
/* Keep the filter and conservative scissor on the same footprint. */
static float bloom_radius(void){return 1.4f*fmaxf(.5f,r.info.height/1080.f);}
static int bloom_prepare(void){
    int w=r.info.drawable_width,h=r.info.drawable_height,s=r.info.samples;
    if(bloom.program&&w==bloom.width&&h==bloom.height&&s==bloom.samples)return 1;
    bloom_close();
    const char *vs="#version 130\nout vec2 uv;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=p;gl_Position=vec4(p*2.-1.,0,1);}";
    const char *fs="#version 130\nin vec2 uv;out vec4 colour;uniform sampler2D source,near_image;uniform vec2 step_size;uniform vec4 bounds,cut;uniform int mode;uniform float gain,near_limit;"
      "vec3 tap(vec2 p){return texture(source,clamp(p,bounds.xy,bounds.zw)).rgb;}"
      /* Glare: the part of an emission above `gain`, in its own hue, taken only inside `bounds` and outside
       * `cut`. The weapons' glare passes the whole picture and an empty cut, so it reads the emission as it
       * always has; the engine jets' glare passes their hot layers' own extent and the weapons' rectangle
       * (21 December 2026). */
      "vec3 hot(vec2 p){if(any(lessThan(p,bounds.xy))||any(greaterThan(p,bounds.zw))||(all(greaterThan(p,cut.xy))&&all(lessThan(p,cut.zw))))return vec3(0.);vec3 e=tap(p);float k=max(e.r,max(e.g,e.b));return e*max(1.-gain/max(k,1e-4),0.);}"
      "void main(){vec3 c;"
      "if(mode==0){c=(tap(uv+vec2(-step_size.x,-step_size.y))+tap(uv+vec2(step_size.x,-step_size.y))+tap(uv+vec2(-step_size.x,step_size.y))+tap(uv+step_size))*.25;}"
      "else if(mode==1){c=tap(uv)*.227027;c+=(tap(uv+step_size*1.384615)+tap(uv-step_size*1.384615))*.316216;c+=(tap(uv+step_size*3.230769)+tap(uv-step_size*3.230769))*.070270;}"
      "else if(mode==2){c=min(tap(uv)*gain,vec3(.20));}"
      "else if(mode==4){c=tap(uv)*gain;float k=max(c.r,max(c.g,c.b));if(k>near_limit)c*=near_limit/k;}"
      "else if(mode==5){c=hot(uv)*.227027;c+=(hot(uv+step_size*1.384615)+hot(uv-step_size*1.384615))*.316216;c+=(hot(uv+step_size*3.230769)+hot(uv-step_size*3.230769))*.070270;}"
      "else c=tap(uv);colour=vec4(c,1);}";
    GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);
    if(!v||!f){if(v)gl_DeleteShader(v);if(f)gl_DeleteShader(f);return 0;}
    bloom.program=gl_CreateProgram();gl_AttachShader(bloom.program,v);gl_AttachShader(bloom.program,f);link_program(bloom.program);
    gl_DeleteShader(v);gl_DeleteShader(f);GLint linked=0;gl_GetProgramiv(bloom.program,GL_LINK_STATUS,&linked);if(!linked)return fail("Bloom shader link failed");
    gl_UseProgram(bloom.program);gl_Uniform1i(gl_GetUniformLocation(bloom.program,"source"),0);gl_Uniform1i(gl_GetUniformLocation(bloom.program,"near_image"),1);
    bloom.step=gl_GetUniformLocation(bloom.program,"step_size");bloom.mode=gl_GetUniformLocation(bloom.program,"mode");bloom.gain=gl_GetUniformLocation(bloom.program,"gain");bloom.bounds=gl_GetUniformLocation(bloom.program,"bounds");bloom.cut=gl_GetUniformLocation(bloom.program,"cut");
    gl_Uniform1f(gl_GetUniformLocation(bloom.program,"near_limit"),glare_cap);
    gl_GenVertexArrays(1,&bloom.vao);
    gl_ActiveTexture(GL_TEXTURE0);
    if(!bloom_texture(&bloom.emission,w,h))return 0;
    gl_GenFramebuffers(1,&bloom.resolve);gl_BindFramebuffer(GL_FRAMEBUFFER,bloom.resolve);
    gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,bloom.emission,0);
    if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return fail("Bloom resolve unavailable");
    gl_GenFramebuffers(2,bloom.fbo);
    for(int i=0;i<2;i++){
        if(!bloom_texture(&bloom.work[i],(w+1)/2,(h+1)/2))return 0;
        gl_BindFramebuffer(GL_FRAMEBUFFER,bloom.fbo[i]);
        gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,bloom.work[i],0);
        if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return fail("Bloom blur target unavailable");
    }
    if(s){
        gl_GenRenderbuffers(1,&bloom.ms);gl_BindRenderbuffer(GL_RENDERBUFFER,bloom.ms);
        gl_RenderbufferStorageMultisample(GL_RENDERBUFFER,s,GL_R11F_G11F_B10F,w,h);
        GLint actual=0;gl_GetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&actual);
        if(actual!=s)return fail("Bloom format cannot preserve requested samples");
    }
    bloom.width=w;bloom.height=h;bloom.samples=s;
    fprintf(stderr,"[bloom] Selective world bloom strength=%u; %dx%d samples=%d, soft widened half-resolution halo\n",r.options.bloom_strength,w,h,s);
    return check_gl_now("bloom allocation");
}
static int bloom_begin_mode(int ui){
    bloom.active=0;
    const char *override=getenv("GP_BLOOM");
    bloom.ui=ui;
    if(legacy_mode||!bloom_enabled||!r.options.bloom_strength||bloom.failed||(override&&!strcmp(override,"0")))return 1;
    target *scene=r.info.samples?&r.multisample:&r.resolved;
    int ok=bloom_prepare();
    bloom.ui=ui; /* allocation resets the target state */
    gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);
    if(ok && bloom.scene_generation!=scene->generation){
        if(r.info.samples)gl_FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_RENDERBUFFER,bloom.ms);
        else gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,bloom.emission,0);
        ok=gl_CheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        if(ok)bloom.scene_generation=scene->generation;
    }
    if(!ok){
        fprintf(stderr,"[bloom] Disabled: %s\n",r.error[0]?r.error:"incomplete world target");
        gl_FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_RENDERBUFFER,0);
        bloom_close();bloom.failed=1;while(gl_GetError()!=GL_NO_ERROR){}r.error[0]=0;
    }else{
        /* Clear emission alone. Scene colour/depth were already cleared. */
        const GLenum emission=GL_COLOR_ATTACHMENT1;gl_DrawBuffers(1,&emission);
        gl_ClearColor(0,0,0,0);gl_Clear(GL_COLOR_BUFFER_BIT);
        bloom.sources=0;bloom.minx=r.info.logical_width;bloom.miny=r.info.logical_height;bloom.maxx=bloom.maxy=0;
        bloom.glare=0;bloom.glare_minx=r.info.logical_width;bloom.glare_miny=r.info.logical_height;bloom.glare_maxx=bloom.glare_maxy=0;
        bloom.engine_glare=0;bloom.engine_minx=r.info.logical_width;bloom.engine_miny=r.info.logical_height;bloom.engine_maxx=bloom.engine_maxy=0;
        bloom.active=1;bloom.view=!ui&&getenv("GP_BLOOM_VIEW")&&!strcmp(getenv("GP_BLOOM_VIEW"),"1");
    }
    const GLenum colour=GL_COLOR_ATTACHMENT0;gl_DrawBuffers(1,&colour);
    gl_Viewport(r.info.x,r.info.drawable_height-r.info.y-r.info.height,r.info.width,r.info.height);
    gl_UseProgram(r.program);gl_BindVertexArray(r.vao);gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);gl_ActiveTexture(GL_TEXTURE0);
    return 1;
}
static int bloom_begin(void){return bloom_begin_mode(r.frame_phase==GP_RENDER_FRONTEND);}
static void bloom_pass(GLuint destination,GLuint source,int mode,float dx,float dy,int full){
    gl_BindFramebuffer(GL_FRAMEBUFFER,destination);const GLenum colour=GL_COLOR_ATTACHMENT0;gl_DrawBuffers(1,&colour);
    gl_Viewport(0,0,full?bloom.width:(bloom.width+1)/2,full?bloom.height:(bloom.height+1)/2);
    if(!full){
        gl_Enable(GL_SCISSOR_TEST);
        int x0=bloom.rect[0]/2,y0=bloom.rect[1]/2,x1=(bloom.rect[2]+1)/2,y1=(bloom.rect[3]+1)/2;
        /* The separable kernel only reads neighbours of this rectangle.
         * Clear its guard as well so that a preceding larger halo cannot leak. */
        int guard=(int)ceilf(3.231f*bloom_radius())+3;
        gl_Scissor(x0-guard,y0-guard,x1-x0+2*guard,y1-y0+2*guard);
        gl_ClearColor(0,0,0,0);gl_Clear(GL_COLOR_BUFFER_BIT);
        gl_Scissor(x0,y0,x1-x0,y1-y0);
    }
    gl_ActiveTexture(GL_TEXTURE0);gl_BindTexture(GL_TEXTURE_2D,source);
    gl_Uniform1i(bloom.mode,mode);gl_Uniform2f(bloom.step,dx,dy);gl_DrawArrays(GL_TRIANGLES,0,3);
}
/* Explicit developer capture: one matched world frame, outside normal operation.
 * Resolve/readback is deliberately excluded from performance measurements. */
static void bloom_capture(const char *name,GLuint framebuffer){
    const char *dir=getenv("GP_BLOOM_CAPTURE_DIR");if(!dir)return;
    unsigned frame=600;const char *selected=getenv("GP_BLOOM_CAPTURE_FRAME");
    if(selected){char *end=NULL;unsigned long n=strtoul(selected,&end,10);if(!*selected||*end||!n||n>1000000)return;frame=(unsigned)n;}
    if(bloom.frames!=frame)return;
    char path[4096];if(snprintf(path,sizeof path,"%s/%s.ppm",dir,name)>=(int)sizeof path)return;
    size_t row=(size_t)bloom.width*3;uint8_t *pixels=malloc(row*bloom.height);if(!pixels)return;
    if(framebuffer!=bloom.resolve&&r.info.samples){
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,framebuffer);gl_ReadBuffer(GL_COLOR_ATTACHMENT0);
        gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,r.resolved.framebuffer);const GLenum colour=GL_COLOR_ATTACHMENT0;gl_DrawBuffers(1,&colour);
        gl_BlitFramebuffer(0,0,bloom.width,bloom.height,0,0,bloom.width,bloom.height,GL_COLOR_BUFFER_BIT,GL_NEAREST);framebuffer=r.resolved.framebuffer;
    }
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,framebuffer);gl_ReadBuffer(GL_COLOR_ATTACHMENT0);gl_PixelStorei(GL_PACK_ALIGNMENT,1);
    gl_ReadPixels(0,0,bloom.width,bloom.height,GL_RGB,GL_UNSIGNED_BYTE,pixels);
    FILE *file=fopen(path,"wb");if(file){fprintf(file,"P6\n%d %d\n255\n",bloom.width,bloom.height);for(int y=bloom.height-1;y>=0;y--)fwrite(pixels+y*row,1,row,file);fclose(file);fprintf(stderr,"[bloom-capture] %s frame=%u\n",name,bloom.frames);}
    free(pixels);
    /* Preserve floating emission for exact same-frame shader comparisons. */
    if(!strcmp(name,"emission")){
        float *linear=malloc(row*bloom.height*sizeof(float));
        if(linear){
            gl_ReadPixels(0,0,bloom.width,bloom.height,GL_RGB,GL_FLOAT,linear);
            if(snprintf(path,sizeof path,"%s/emission.pfm",dir)<(int)sizeof path){
                file=fopen(path,"wb");if(file){unsigned short endian=1;fprintf(file,"PF\n%d %d\n%s1.0\n",bloom.width,bloom.height,*(unsigned char*)&endian?"-":"");fwrite(linear,sizeof(float),row*bloom.height,file);fclose(file);}
            }
            free(linear);
        }
    }
}
/* The wide glare of the medium effects: three blurs of growing reach over the
 * emission above the threshold, at half resolution inside the hot layers'
 * own rectangle, then one added composite. The margin holds the whole reach,
 * so the blur is zero at the rectangle's edge and a tap clamped there adds
 * nothing.
 *
 * Two kinds of source, each with its own rectangle and pass (21 December 2026).
 * The weapons' glare (engine==0) thresholds the whole emission inside its
 * rectangle exactly as it always has, so a finished weapon's pixels do not
 * change. Where other sources there add up past the threshold close to the
 * rectangle's edge, that glare is cut at the edge in a straight line: a fault
 * of the finished weapons, recorded and left as it is. The engine jets' glare
 * (engine==1) thresholds only their hot layers' own extent (one pixel wider),
 * which lies a whole margin inside its rectangle, so nothing it blurs can reach
 * the edge, and it leaves out the weapons' rectangle when the frame has one,
 * so no pixel feeds both passes. Its rectangle out[4] is returned for that. */
static void bloom_glare(target *scene,int engine,float minx,float miny,float maxx,float maxy,const int *cut,int out[4]){
    const float radius=bloom_radius(),steps[]={radius,radius*2.4f,radius*6.f};
    float reach=4.f;
    for(int i=0;i<3;i++)reach+=3.231f*steps[i];
    const int margin=(int)ceilf(reach),bottom=r.info.drawable_height-r.info.y-r.info.height;
    const float sx=(float)r.info.width/r.info.logical_width,sy=(float)r.info.height/r.info.logical_height;
    int rect[4],standard[4];
    rect[0]=(int)fmaxf(r.info.x,floorf(r.info.x+minx*sx)-margin);
    rect[2]=(int)fminf(r.info.x+r.info.width,ceilf(r.info.x+maxx*sx)+margin);
    rect[1]=(int)fmaxf(bottom,floorf(r.info.drawable_height-r.info.y-maxy*sy)-margin);
    rect[3]=(int)fminf(bottom+r.info.height,ceilf(r.info.drawable_height-r.info.y-miny*sy)+margin);
    if(rect[2]-rect[0]<4||rect[3]-rect[1]<4)return;
    if(out)memcpy(out,rect,sizeof rect);
    memcpy(standard,bloom.rect,sizeof standard);memcpy(bloom.rect,rect,sizeof rect);
    gl_Disable(GL_BLEND);
    /* The emission is whole; the work targets hold this frame only inside the rectangle. */
    if(!engine)gl_Uniform4f(bloom.bounds,0,0,1,1);
    else{
        const float inner[4]={floorf(r.info.x+minx*sx)-1.f,floorf(r.info.drawable_height-r.info.y-maxy*sy)-1.f,
                              ceilf(r.info.x+maxx*sx)+1.f,ceilf(r.info.drawable_height-r.info.y-miny*sy)+1.f};
        gl_Uniform4f(bloom.bounds,inner[0]/bloom.width,inner[1]/bloom.height,inner[2]/bloom.width,inner[3]/bloom.height);
    }
    /* The cut, in the half-resolution pixels the threshold pass writes (bloom_pass's scissor). */
    const float hw=(float)((bloom.width+1)/2),hh=(float)((bloom.height+1)/2);
    if(cut)gl_Uniform4f(bloom.cut,(cut[0]/2)/hw,(cut[1]/2)/hh,((cut[2]+1)/2)/hw,((cut[3]+1)/2)/hh);
    else gl_Uniform4f(bloom.cut,2.f,2.f,-1.f,-1.f);
    gl_Uniform1f(bloom.gain,engine?engine_glare_cut:glare_threshold);
    bloom_pass(bloom.fbo[0],bloom.emission,5,steps[0]/bloom.width,0,0);
    gl_Uniform4f(bloom.bounds,(rect[0]+1.f)/bloom.width,(rect[1]+1.f)/bloom.height,(rect[2]-1.f)/bloom.width,(rect[3]-1.f)/bloom.height);
    bloom_pass(bloom.fbo[1],bloom.work[0],1,0,steps[0]/bloom.height,0);
    for(int i=1;i<3;i++){
        bloom_pass(bloom.fbo[0],bloom.work[1],1,steps[i]/bloom.width,0,0);
        bloom_pass(bloom.fbo[1],bloom.work[0],1,0,steps[i]/bloom.height,0);
    }
    gl_Enable(GL_BLEND);gl_BlendFunc(GL_ONE,GL_ONE);
    gl_Enable(GL_SCISSOR_TEST);gl_Scissor(rect[0],rect[1],rect[2]-rect[0],rect[3]-rect[1]);
    gl_Uniform1f(bloom.gain,glare_gain*r.options.bloom_strength/100.f);
    bloom_pass(scene->framebuffer,bloom.work[1],4,0,0,1);
    memcpy(bloom.rect,standard,sizeof standard);
}
static int bloom_composite(void){
    if(!bloom.active)return 1;
    if(!owner()||!flush_draws())return 0;
    bloom.active=0;if(!bloom.ui)bloom.frames++;
    target *scene=r.info.samples?&r.multisample:&r.resolved;
    float sx=(float)r.info.width/r.info.logical_width,sy=(float)r.info.height/r.info.logical_height;
    int margin=(int)ceilf(4.f*bloom_radius()+4.f);
    bloom.rect[0]=(int)fmaxf(r.info.x,floorf(r.info.x+bloom.minx*sx)-margin);
    bloom.rect[2]=(int)fminf(r.info.x+r.info.width,ceilf(r.info.x+bloom.maxx*sx)+margin);
    int bottom=r.info.drawable_height-r.info.y-r.info.height;
    bloom.rect[1]=(int)fmaxf(bottom,floorf(r.info.drawable_height-r.info.y-bloom.maxy*sy)-margin);
    bloom.rect[3]=(int)fminf(bottom+r.info.height,ceilf(r.info.drawable_height-r.info.y-bloom.miny*sy)+margin);
    if((!bloom.sources||bloom.rect[2]<=bloom.rect[0]||bloom.rect[3]<=bloom.rect[1])&&!bloom.view){
        const GLenum colour=GL_COLOR_ATTACHMENT0;gl_DrawBuffers(1,&colour);return 1;
    }
    if(r.info.samples){
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,scene->framebuffer);gl_ReadBuffer(GL_COLOR_ATTACHMENT1);
        gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,bloom.resolve);
        gl_BlitFramebuffer(0,0,bloom.width,bloom.height,0,0,bloom.width,bloom.height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        gl_ReadBuffer(GL_COLOR_ATTACHMENT0);
    }
    if(!bloom.ui){bloom_capture("world-before",scene->framebuffer);bloom_capture("emission",bloom.resolve);}
    gl_UseProgram(bloom.program);gl_BindVertexArray(bloom.vao);
    gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);gl_Disable(GL_BLEND);gl_Disable(GL_STENCIL_TEST);gl_Disable(GL_SCISSOR_TEST);gl_Disable(GL_POLYGON_OFFSET_FILL);
    gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    gl_Uniform4f(bloom.bounds,0,0,1,1);
    if(!bloom.view){
        /* The first linear sample already averages a 2x2 source footprint
         * at half resolution. Spread the normalized kernel 40% farther for a
         * softer halo, keeping its energy and the two-pass budget unchanged. */
        float radius=bloom_radius();
        bloom_pass(bloom.fbo[0],bloom.emission,1,radius/bloom.width,0,0);
        bloom_pass(bloom.fbo[1],bloom.work[0],1,0,radius/bloom.height,0);
        gl_Enable(GL_BLEND);gl_BlendFunc(GL_ONE,GL_ONE);
    }
    gl_Enable(GL_SCISSOR_TEST);
    if(bloom.view)gl_Scissor(r.info.x,r.info.drawable_height-r.info.y-r.info.height,r.info.width,r.info.height);
    else gl_Scissor(bloom.rect[0],bloom.rect[1],bloom.rect[2]-bloom.rect[0],bloom.rect[3]-bloom.rect[1]);
    /* Existing HUD phosphor and CRT glow remain the tight inner treatment. */
    gl_Uniform1f(bloom.gain,r.options.bloom_strength/100.f);
    bloom_pass(scene->framebuffer,bloom.view?bloom.emission:bloom.work[1],bloom.view?3:2,0,0,1);
    if(!bloom.ui&&!bloom.view){
        int weapons[4],have=0;
        if(bloom.glare){weapons[0]=-1;bloom_glare(scene,0,bloom.glare_minx,bloom.glare_miny,bloom.glare_maxx,bloom.glare_maxy,NULL,weapons);have=weapons[0]!=-1;}
        if(bloom.engine_glare)bloom_glare(scene,1,bloom.engine_minx,bloom.engine_miny,bloom.engine_maxx,bloom.engine_maxy,have?weapons:NULL,NULL);
    }
    if(!bloom.ui)bloom_capture("world-after",scene->framebuffer);
    gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);
    gl_Disable(GL_SCISSOR_TEST);gl_Viewport(r.info.x,r.info.drawable_height-r.info.y-r.info.height,r.info.width,r.info.height);
    gl_UseProgram(r.program);gl_BindVertexArray(r.vao);gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);gl_ActiveTexture(GL_TEXTURE0);gl_DepthMask(GL_TRUE);
    return check_gl("bloom world composite");
}
int gp_render_bloom_world_end(void){
    surface_world_end(); /* surface shading's world/HUD boundary (surface_pass.inc) */
    if(bloom.ui)return 1;
    if(!timer_world_end())return 0; /* GP_SURFACE_TIMERS: the world's drawing ends here */
    if(!bloom_composite())return 0;
    /* The existing optional world-frame capture can bracket this exposure
     * on exactly the same simulation tick, including the same bloom and AA. */
    int capture=shutter.pending && bloom.width && getenv("GP_BLOOM_CAPTURE_DIR");
    GLuint scene=r.info.samples?r.multisample.framebuffer:r.resolved.framebuffer;
    if(capture)bloom_capture("shutter-sharp",scene);
    if(!shutter_composite())return 0;
    if(capture)bloom_capture("shutter-exposed",scene);
    return bloom_begin_mode(1);
}
static int bloom_frame_end(int reused){
    /* A cached menu already includes its halo; never add it again. */
    if(reused){bloom.active=0;return 1;}
    return bloom_composite();
}
int gp_render_texture_ui_emission(uint32_t handle,float gain){
    if(!owner()||!texture_object(handle)||!isfinite(gain)||gain<0||gain>1)return fail("Invalid UI emission source");
    if(!flush_draws()||!frontend_invalidate())return 0;
    r.textures[handle&65535].ui_emission_gain=gain;return 1;
}
int gp_render_texture_emission(uint32_t handle,float gain,const uint8_t *mask,size_t bytes){
    if(legacy_mode)return 1;
    if(!owner()||world_effects_uses_texture(handle)||!flush_draws())return 0;
    if(!texture_object(handle)||!isfinite(gain)||gain<0||gain>2)return fail("Invalid emission classification");
    image *im=&r.textures[handle&65535];
    if((mask&&bytes!=(size_t)im->width*im->height)||(!mask&&bytes))return fail("Invalid emission mask dimensions");
    GLuint object=0;
    if(mask){
        gl_ActiveTexture(GL_TEXTURE0);
        if(!new_texture_name(&object,"emission mask"))return 0;
        gl_BindTexture(GL_TEXTURE_2D,object);gl_PixelStorei(GL_UNPACK_ALIGNMENT,1);
        gl_TexImage2D(GL_TEXTURE_2D,0,GL_R8,im->width,im->height,0,GL_RED,GL_UNSIGNED_BYTE,mask);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        if(!check_gl("emission mask")){gl_DeleteTextures(1,&object);return 0;}
    }
    if(im->emission_mask)gl_DeleteTextures(1,&im->emission_mask);im->emission_mask=object;im->emission_gain=gain;
    return 1;
}
