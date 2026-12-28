/* After opaque receivers and shadows, replay their coverage against exact
 * scene depth. Stencil admits each sample once; empty sky uses depth=1.
 * No depth sampling, depth copy or sample-frequency fullscreen shader. */
typedef struct {float x,y,depth,reciprocal_w;} haze_position;
typedef struct {GLenum primitive;int decal;size_t first,count;} haze_coverage_run;
static struct {
    struct haze_locations {
        GLuint program;
        GLint projection,viewport,model,depth,range,anchor,inverse,colour,walls,veil,logical_size,background;
    } uniforms[3]; /* the scene's program, the haze's own, the smoke edges' */
    GLuint soft_program;int soft_set; /* the smoke edges' program has this world pass's values */
    gp_haze_frame frame;
    int active,composited,legacy,last_mode,reveal_set;
    GLuint program,sky_vao,coverage_vao,vertex_buffer;
    haze_position *vertices;uint32_t *indices;uint8_t *clip_codes;
    size_t clip_capacity;
    size_t vertex_count,index_count,vertex_capacity,index_capacity;
    haze_coverage_run *runs;size_t run_count,run_capacity;
} haze;
static int original_haze;
void gp_render_haze_original(int enabled){original_haze=!!enabled;}
static void haze_reset(void){haze.active=haze.composited=haze.legacy=0;haze.last_mode=-1;haze.vertex_count=haze.index_count=haze.run_count=0;memset(&haze.frame,0,sizeof haze.frame);}
static void haze_close(void){
    if(haze.program&&gl_DeleteProgram)gl_DeleteProgram(haze.program);
    if(haze.sky_vao&&gl_DeleteVertexArrays)gl_DeleteVertexArrays(1,&haze.sky_vao);
    if(haze.coverage_vao&&gl_DeleteVertexArrays)gl_DeleteVertexArrays(1,&haze.coverage_vao);
    if(haze.vertex_buffer&&gl_DeleteBuffers)gl_DeleteBuffers(1,&haze.vertex_buffer);
    free(haze.vertices);free(haze.indices);free(haze.runs);free(haze.clip_codes);
    memset(&haze,0,sizeof haze);
}
int gp_render_haze_active(void){return haze.active;}
int gp_render_haze_world_pending(void){return haze.active&&!haze.composited;}
void gp_render_haze_legacy_overlay(int active){haze.legacy=!!active;}
static struct haze_locations *haze_locations_for(GLuint program){
    struct haze_locations *u=&haze.uniforms[program==haze.program?1:program==haze.soft_program?2:0];
    if(u->program!=program){
        u->program=program;
        u->projection=gl_GetUniformLocation(program,"haze_projection");
        u->viewport=gl_GetUniformLocation(program,"haze_viewport");
        u->model=gl_GetUniformLocation(program,"haze_model");
        u->depth=gl_GetUniformLocation(program,"haze_depth");
        u->range=gl_GetUniformLocation(program,"haze_range");
        u->anchor=gl_GetUniformLocation(program,"haze_anchor");
        u->inverse=gl_GetUniformLocation(program,"haze_inverse");
        u->colour=gl_GetUniformLocation(program,"haze_colour");
        u->walls=gl_GetUniformLocation(program,"haze_walls");
        u->veil=gl_GetUniformLocation(program,"haze_veil");
        u->logical_size=gl_GetUniformLocation(program,"logical_size");
        u->background=gl_GetUniformLocation(program,"background");
    }
    return u;
}
static void haze_uniforms(GLuint program){
    struct haze_locations *u=haze_locations_for(program);
    const gp_haze_frame *f=&haze.frame;
    gl_Uniform4f(u->projection,f->origin_x,f->origin_y,f->focal_x,f->focal_y);
    gl_Uniform4f(u->viewport,r.info.x,r.info.drawable_height-r.info.y,
        (float)r.info.logical_width/r.info.width,-(float)r.info.logical_height/r.info.height);
    gl_Uniform4f(u->model,f->camera_y,f->ceiling,f->density,f->base_height);
    gl_Uniform2f(u->depth,f->near_depth,f->far_depth);
    gl_Uniform2f(u->range,f->fade_start,f->fade_end);
    /* w: the background sphere's radius, which also marks a radial profile
     * (it is positive). Without a separate horizon it is fade_end, the value
     * the fade band ends at, so existing modes are bit-identical. */
    gl_Uniform4f(u->anchor,f->camera_from_player[0],f->camera_from_player[1],f->camera_from_player[2],
        f->radial?(f->horizon>0?f->horizon:f->fade_end):0.f);
    gl_UniformMatrix3fv(u->inverse,1,GL_FALSE,f->inverse);
    gl_Uniform3f(u->colour,f->colour[0],f->colour[1],f->colour[2]);
    /* Unbounded: planes so far away that the visibility sphere always wins. */
    const float distant=1e20f;
    if(f->bounded)gl_Uniform4f(u->walls,f->dome[0],f->dome[1],f->dome[2],f->dome[3]);
    else gl_Uniform4f(u->walls,-distant,distant,-distant,distant);
    gl_Uniform2f(u->veil,f->veil,f->bounded?f->dome[4]:distant);
    /* The lattice reveal is per draw (haze_draw_state); start each pass off. */
    if(program==r.program&&haze_reveal_uniform>=0){gl_Uniform3f(haze_reveal_uniform,0,0,0);haze.reveal_set=0;}
}
static void haze_draw_state(const gp_render_material *material){
    int enabled=haze.active&&material->world_haze&&r.frame_phase==GP_RENDER_GAME;
    int mode=enabled?(material->blend==GP_BLEND_ONE_ONE||material->blend==GP_BLEND_ALPHA_ONE?2:1):0;
    if(mode!=haze.last_mode){gl_Uniform1i(haze_mode_uniform,mode);haze.last_mode=mode;}
    /* Dome lattice reveal (docs/DOME-REVEAL-20261219.md): additive lattice
     * draws only, while the frame carries reveal coefficients. */
    int reveal=mode==2&&material->dome_lattice&&haze.frame.reveal[0]>0;
    if(reveal!=haze.reveal_set&&haze_reveal_uniform>=0){
        if(reveal)gl_Uniform3f(haze_reveal_uniform,haze.frame.reveal[0],haze.frame.reveal[1],haze.frame.reveal[2]);
        else gl_Uniform3f(haze_reveal_uniform,0,0,0);
        haze.reveal_set=reveal;
    }
}
int gp_render_haze_set(const gp_haze_frame *f){
    if(!owner()||!r.frame_open||r.frame_phase!=GP_RENDER_GAME||haze.composited)return fail("Haze outside world phase");
    if(!f||!isfinite(f->camera_y)||f->focal_x<=0||f->focal_y<=0||f->near_depth<=0||f->far_depth<=f->near_depth||f->ceiling<=0||f->density<0)return fail("Invalid world haze profile");
    const float scalars[]={f->camera_y,f->origin_x,f->origin_y,f->focal_x,f->focal_y,f->near_depth,f->far_depth,f->ceiling,f->density,f->base_height,f->fade_start,f->fade_end};
    for(unsigned i=0;i<sizeof scalars/sizeof *scalars;i++)if(!isfinite(scalars[i]))return fail("Nonfinite haze profile");
    for(unsigned i=0;i<3;i++)if(!isfinite(f->colour[i])||f->colour[i]<0||f->colour[i]>1)return fail("Invalid haze RGB");
    for(unsigned i=0;i<3;i++)if(!isfinite(f->camera_from_player[i]))return fail("Invalid distance anchor");
    if(!isfinite(f->veil)||f->veil<0)return fail("Invalid haze veil");
    for(unsigned i=0;i<5;i++)if(f->bounded&&!isfinite(f->dome[i]))return fail("Invalid haze dome bound");
    if(!isfinite(f->horizon)||f->horizon<0||(f->horizon>0&&f->horizon<f->fade_end))return fail("Invalid haze horizon");
    if(!isfinite(f->reveal[0])||!isfinite(f->reveal[1])||!isfinite(f->reveal[2])||f->reveal[0]<0||f->reveal[2]<0)return fail("Invalid lattice reveal");
    if(f->radial&&f->fade_end<=0)return fail("Missing radial distance");
    for(unsigned i=0;i<9;i++)if(!isfinite(f->inverse[i]))return fail("Invalid haze camera");
    if(f->fade_end<0||f->fade_start<0||(f->fade_end>0&&f->fade_start>=f->fade_end))return fail("Invalid haze draw-distance range");
    if(!flush_draws())return 0;
    haze.frame=*f;haze.active=1;haze.soft_set=0;
    /* Snapshot uniforms once per world pass; deferred packets use the same
     * immutable state. UI/cockpit draw flags remain excluded after the pass. */
    if(legacy_mode){if(!legacy_haze_set())return 0;}
    else {gl_UseProgram(r.program);haze_uniforms(r.program);}
    if(!world_effects.active&&!gp_render_world_effects_begin())return 0;
    return 1;
}
static int haze_reserve_vertices(size_t nv){
    if(nv>haze.vertex_capacity){
        size_t cap=haze.vertex_capacity?haze.vertex_capacity:4096;while(cap<nv)cap*=2;
        if(cap>SIZE_MAX/sizeof *haze.vertices)return fail("Haze vertex storage overflow");
        haze_position *p=realloc(haze.vertices,cap*sizeof *p);if(!p)return fail("Cannot allocate haze coverage vertices");
        haze.vertices=p;haze.vertex_capacity=cap;
    }
    return 1;
}
/* The submitted vertices are immutable copies. Capture before batching so
 * textures/material groups never create extra atmosphere draws. */
static int haze_capture(GLenum primitive,const gp_render_material *m,const gp_render_vertex *v,size_t n,const uint32_t *ix,size_t ni){
    if(!haze.active||haze.composited||!m->depth_test||!m->depth_write)return 1;
    if(n>UINT32_MAX-haze.vertex_count||ni>INT_MAX-haze.index_count)return fail("Haze coverage exceeds bounded index range");
    size_t nv=haze.vertex_count+n,nn=haze.index_count+ni;
    if(!haze_reserve_vertices(nv))return 0;
    if(nn>haze.index_capacity){
        size_t cap=haze.index_capacity?haze.index_capacity:8192;while(cap<nn)cap*=2;
        if(cap>SIZE_MAX/sizeof *haze.indices)return fail("Haze index storage overflow");
        uint32_t *p=realloc(haze.indices,cap*sizeof *p);if(!p)return fail("Cannot allocate haze coverage indices");
        haze.indices=p;haze.index_capacity=cap;
    }
    haze_coverage_run *last=haze.run_count?&haze.runs[haze.run_count-1]:NULL;
    if(last&&last->primitive==primitive&&last->decal==m->surface_decal)last->count+=ni;
    else{
        if(haze.run_count==haze.run_capacity){
            size_t cap=haze.run_capacity?haze.run_capacity*2:16;
            if(cap>SIZE_MAX/sizeof *haze.runs)return fail("Haze run storage overflow");
            haze_coverage_run *p=realloc(haze.runs,cap*sizeof *p);if(!p)return fail("Cannot allocate haze coverage runs");
            haze.runs=p;haze.run_capacity=cap;
        }
        haze.runs[haze.run_count++]=(haze_coverage_run){primitive,m->surface_decal,haze.index_count,ni};
    }
    /* No UV, tint or texture is read by the depth-equal replay. Preserve all
     * four position floats exactly, without quantization or reconstruction. */
    for(size_t i=0;i<n;i++)haze.vertices[haze.vertex_count+i]=(haze_position){v[i].x,v[i].y,v[i].depth,v[i].reciprocal_w};
    for(size_t i=0;i<ni;i++)haze.indices[haze.index_count+i]=ix[i]+(uint32_t)haze.vertex_count;
    haze.vertex_count=nv;haze.index_count=nn;return 1;
}
/* Reject only replay primitives wholly outside the actual scissor. Positive
 * clip W was validated on submission, so a shared screen half-space is safe.
 * Two physical pixels pad rasterization/MSAA/line coverage. Do this at world
 * completion: a second scene snapshot may have changed the final profile. */
static int haze_trim_coverage(float left,float top,float right,float bottom){
    if(!haze.index_count)return 1;
    if(haze.vertex_count>haze.clip_capacity){
        uint8_t *p=realloc(haze.clip_codes,haze.vertex_count);
        if(!p)return fail("Cannot allocate haze coverage clip codes");
        haze.clip_codes=p;haze.clip_capacity=haze.vertex_count;
    }
    for(size_t i=0;i<haze.vertex_count;i++){
        const haze_position *v=&haze.vertices[i];
        haze.clip_codes[i]=(v->x<left?1:0)|(v->x>right?2:0)|(v->y<top?4:0)|(v->y>bottom?8:0);
    }
    size_t out=0;
    for(size_t i=0;i<haze.run_count;i++){
        haze_coverage_run *run=&haze.runs[i];size_t end=run->first+run->count,start=out;
        size_t step=run->primitive==GL_LINES?2:3;
        for(size_t j=run->first;j<end;j+=step){
            unsigned mask=haze.clip_codes[haze.indices[j]]&haze.clip_codes[haze.indices[j+1]];
            if(step==3)mask&=haze.clip_codes[haze.indices[j+2]];
            if(!mask){for(size_t k=0;k<step;k++)haze.indices[out++]=haze.indices[j+k];}
        }
        run->first=start;run->count=out-start;
    }
    haze.index_count=out;return 1;
}
static int haze_program(void){
    if(haze.program)return 1;
    /* Keep the geometry expression identical to the invariant main vertex
     * shader: GL_EQUAL must reproduce the depth of every covered MSAA sample. */
    const char *vs="#version 130\ninvariant gl_Position;in vec4 position;uniform vec2 logical_size;uniform int background;void main(){if(background!=0){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.0-1.0,1,1);}else{float w=1.0/position.w;vec2 ndc=vec2(position.x/logical_size.x*2.0-1.0,1.0-position.y/logical_size.y*2.0);gl_Position=vec4(ndc*w,(position.z*2.0-1.0)*w,w);}}";
    const char *fs="#version 130\n" GP_HAZE_GLSL
        "uniform int background;out vec4 colour;out vec4 emission;"
        "void main(){vec2 h=haze_factors(gl_FragCoord.xy,background!=0?0.0:gl_FragCoord.w);float alpha=1.0-h.x;"
        "colour=vec4(haze_added(gl_FragCoord.xy,h.y),alpha);emission=vec4(0,0,0,alpha);}";
    GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);
    if(!v||!f){if(v)gl_DeleteShader(v);if(f)gl_DeleteShader(f);return 0;}
    haze.program=gl_CreateProgram();gl_AttachShader(haze.program,v);gl_AttachShader(haze.program,f);link_program(haze.program);gl_DeleteShader(v);gl_DeleteShader(f);
    GLint ok=0;gl_GetProgramiv(haze.program,GL_LINK_STATUS,&ok);if(!ok)return fail("Haze coverage shader link failed");
    gl_GenVertexArrays(1,&haze.sky_vao);
    gl_GenVertexArrays(1,&haze.coverage_vao);gl_BindVertexArray(haze.coverage_vao);
    gl_GenBuffers(1,&haze.vertex_buffer);gl_BindBuffer(GL_ARRAY_BUFFER,haze.vertex_buffer);
    gl_EnableVertexAttribArray(0);gl_VertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,sizeof(haze_position),0);
    gl_BindBuffer(GL_ELEMENT_ARRAY_BUFFER,haze.vertex_buffer);
    gl_BindVertexArray(r.vao);return 1;
}
int gp_render_haze_opaque_end(void){
    if(!haze.active||haze.composited)return 1;
    if(!owner()||!r.frame_open||!flush_draws())return 0;
    float bounds[4];
    if(!gp_haze_screen_bounds(&haze.frame,r.info.logical_width,r.info.logical_height,bounds)){haze.composited=1;return 1;}
    float sx=(float)r.info.width/r.info.logical_width,sy=(float)r.info.height/r.info.logical_height;
    int x0=(int)floorf(bounds[0]*sx),y0=(int)floorf(bounds[1]*sy),x1=(int)ceilf(bounds[2]*sx),y1=(int)ceilf(bounds[3]*sy);
    if(!haze_trim_coverage((x0-2)/sx,(y0-2)/sy,(x1+2)/sx,(y1+2)/sy))return 0;
    if(legacy_mode)return legacy_haze_end(r.info.x+x0,r.info.drawable_height-r.info.y-y1,x1-x0,y1-y0);
    if(!haze_program())return 0;
    target *scene=r.info.samples?&r.multisample:&r.resolved;
    gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);
    const GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};gl_DrawBuffers(bloom.active?2:1,buffers);
    if(haze.index_count){
        if(haze.vertex_count>PTRDIFF_MAX/sizeof *haze.vertices||haze.index_count>PTRDIFF_MAX/sizeof *haze.indices)
            return fail("Haze coverage exceeds GL buffer size");
        size_t vb=haze.vertex_count*sizeof *haze.vertices,ib=haze.index_count*sizeof *haze.indices;
        if(vb>PTRDIFF_MAX-ib)return fail("Haze packet exceeds GL buffer size");
        size_t bytes=vb+ib;
        /* Append the compacted indices to the position allocation. Positions
         * are already contiguous: one upload, no second vertex copy, and no
         * separate driver allocation/synchronization for an index buffer. */
        if(!haze_reserve_vertices((bytes+sizeof *haze.vertices-1)/sizeof *haze.vertices))return 0;
        memcpy((uint8_t *)haze.vertices+vb,haze.indices,ib);
        gl_BindVertexArray(haze.coverage_vao);
        gl_BindBuffer(GL_ARRAY_BUFFER,haze.vertex_buffer);
        gl_BufferData(GL_ARRAY_BUFFER,(GLsizeiptr)bytes,haze.vertices,GL_STREAM_DRAW);
    }
    gl_UseProgram(haze.program);gl_BindVertexArray(r.vao);haze_uniforms(haze.program);
    gl_Uniform2f(haze_locations_for(haze.program)->logical_size,r.info.logical_width,r.info.logical_height);
    gl_Enable(GL_DEPTH_TEST);gl_DepthFunc(GL_EQUAL);gl_DepthMask(GL_FALSE);gl_Disable(GL_POLYGON_OFFSET_FILL);
    /* Premultiplied added haze: dither is expressed in final RGB8 units,
     * independent of optical opacity. Emission still attenuates by 1-alpha. */
    gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);gl_Enable(GL_BLEND);gl_BlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    gl_Viewport(r.info.x,r.info.drawable_height-r.info.y-r.info.height,r.info.width,r.info.height);
    gl_Enable(GL_SCISSOR_TEST);gl_Scissor(r.info.x+x0,r.info.drawable_height-r.info.y-y1,x1-x0,y1-y0);
    /* Shadows are complete. Reuse stencil without touching scene depth. This
     * prevents coplanar/duplicate faces and shared edges from fogging twice. */
    gl_StencilMask(0xff);gl_ClearStencil(0);gl_Clear(GL_STENCIL_BUFFER_BIT);
    gl_Enable(GL_STENCIL_TEST);gl_StencilFunc(GL_EQUAL,0,0xff);gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_INCR);
    gl_BindVertexArray(haze.sky_vao);gl_Uniform1i(haze_locations_for(haze.program)->background,1);gl_DrawArrays(GL_TRIANGLES,0,3);
    if(haze.index_count){
        gl_Uniform1i(haze_locations_for(haze.program)->background,0);
        gl_BindVertexArray(haze.coverage_vao);
        for(size_t i=0;i<haze.run_count;i++){
            const haze_coverage_run *run=&haze.runs[i];
            if(!run->count)continue;
            if(run->decal){gl_Enable(GL_POLYGON_OFFSET_FILL);gl_PolygonOffset(0.f,-1.f);}else gl_Disable(GL_POLYGON_OFFSET_FILL);
            gl_DrawElements(run->primitive,(GLsizei)run->count,GL_UNSIGNED_INT,(const void *)(uintptr_t)(haze.vertex_count*sizeof *haze.vertices+run->first*sizeof *haze.indices));
        }
    }
    gl_Disable(GL_POLYGON_OFFSET_FILL);gl_Disable(GL_SCISSOR_TEST);gl_Disable(GL_STENCIL_TEST);gl_StencilMask(0xff);gl_DepthFunc(GL_LEQUAL);
    gl_UseProgram(r.program);gl_BindVertexArray(r.vao);haze.composited=1;
    if(!check_gl("world haze coverage composite"))return fail("World haze coverage composite failed");
    return 1;
}
