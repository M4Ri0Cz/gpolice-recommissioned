/* Included in native_render.c. Full-resolution, ordered smoke groups use an
 * RGB8 single-sample target seeded with the current scene colour/depth. This
 * keeps the original per-layer rounding, saturation and blend equations.
 * MSAA sample disagreements, primitive edges and depth intersections replay
 * on the original target. The two pixel regions are disjoint. */
static struct {
    target layer;
    GLuint mask,mask_fbo,classify,edges,intersections,composite,stencil_mask,vao,buffer;
    float *edge_vertices;size_t capacity;
    int enabled;
} smoke={.enabled=-1};
static GLuint smoke_program(const char *vs,const char *fs){
    GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs),p=0;
    if(v&&f){
        p=gl_CreateProgram();gl_AttachShader(p,v);gl_AttachShader(p,f);link_program(p);
        GLint ok=0;gl_GetProgramiv(p,GL_LINK_STATUS,&ok);
        if(!ok){char log[1024];gl_GetProgramInfoLog(p,sizeof log,NULL,log);
            fail("Smoke shader link: %s",log);gl_DeleteProgram(p);p=0;}
    }
    if(v)gl_DeleteShader(v);if(f)gl_DeleteShader(f);return p;
}
static void smoke_close(void){
    drop_target(&smoke.layer);
    if(smoke.mask)gl_DeleteTextures(1,&smoke.mask);
    if(smoke.mask_fbo)gl_DeleteFramebuffers(1,&smoke.mask_fbo);
    if(smoke.classify)gl_DeleteProgram(smoke.classify);
    if(smoke.edges)gl_DeleteProgram(smoke.edges);
    if(smoke.intersections)gl_DeleteProgram(smoke.intersections);
    if(smoke.composite)gl_DeleteProgram(smoke.composite);
    if(smoke.stencil_mask)gl_DeleteProgram(smoke.stencil_mask);
    if(smoke.vao)gl_DeleteVertexArrays(1,&smoke.vao);
    if(smoke.buffer)gl_DeleteBuffers(1,&smoke.buffer);
    free(smoke.edge_vertices);memset(&smoke,0,sizeof smoke);smoke.enabled=-1;
}
static void smoke_restore(void){
    gl_BindFramebuffer(GL_FRAMEBUFFER,r.info.samples?r.multisample.framebuffer:r.resolved.framebuffer);
    gl_Viewport(r.info.x,r.info.drawable_height-r.info.y-r.info.height,r.info.width,r.info.height);
    gl_Disable(GL_SCISSOR_TEST);gl_Disable(GL_STENCIL_TEST);gl_StencilMask(0xff);
    gl_UseProgram(r.program);
    gl_BindVertexArray(r.vao);gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);
    gl_ActiveTexture(GL_TEXTURE0);
}
static int smoke_prepare(void){
    int w=r.info.drawable_width,h=r.info.drawable_height,allocated=0;
    if(smoke.layer.width!=w||smoke.layer.height!=h){
        allocated=1;
        if(!make_target(&smoke.layer,w,h,0,1,0))return 0;
        if(smoke.mask)gl_DeleteTextures(1,&smoke.mask);
        if(smoke.mask_fbo)gl_DeleteFramebuffers(1,&smoke.mask_fbo);
        smoke.mask_fbo=0;
        if(!new_texture_name(&smoke.mask,"smoke mask"))return 0;
        gl_ActiveTexture(GL_TEXTURE1);gl_BindTexture(GL_TEXTURE_2D,smoke.mask);
        gl_TexImage2D(GL_TEXTURE_2D,0,GL_R8,w,h,0,GL_RED,GL_UNSIGNED_BYTE,NULL);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        gl_GenFramebuffers(1,&smoke.mask_fbo);gl_BindFramebuffer(GL_FRAMEBUFFER,smoke.mask_fbo);
        gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,smoke.mask,0);
        if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return fail("Smoke edge mask framebuffer incomplete");
    }
    if(!smoke.classify){
        allocated=1;
        const char *full="#version 150 core\nvoid main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.0-1.0,0,1);}";
        const char *classification="#version 150 core\nuniform sampler2DMS scene_colour,scene_depth;uniform int samples;out float mask;"
            "void main(){ivec2 p=ivec2(gl_FragCoord.xy);vec4 c=texelFetch(scene_colour,p,0);float d=texelFetch(scene_depth,p,0).r;mask=0;"
            "for(int i=1;i<samples;i++){if(any(notEqual(c,texelFetch(scene_colour,p,i)))||d!=texelFetch(scene_depth,p,i).r){mask=1;break;}}}";
        const char *edge_vertex="#version 150 core\nin vec2 point;uniform vec2 size;void main(){gl_Position=vec4(point/size*2.0-1.0,0,1);}";
        const char *edge_fragment="#version 150 core\nout float mask;void main(){mask=1;}";
        /* Identical projected position arithmetic to the ordinary vertex shader. */
        const char *depth_vertex="#version 150 core\ninvariant gl_Position;in vec4 position;uniform vec2 logical_size;"
            "void main(){float w=1.0/position.w;vec2 ndc=vec2(position.x/logical_size.x*2.0-1.0,1.0-position.y/logical_size.y*2.0);gl_Position=vec4(ndc*w,(position.z*2.0-1.0)*w,w);}";
        const char *depth_fragment="#version 150 core\nuniform sampler2DMS scene_depth;out float mask;void main(){"
            "float z=gl_FragCoord.z;float delta=abs(dFdx(z))+abs(dFdy(z))+2.0/16777215.0;"
            "if(abs(z-texelFetch(scene_depth,ivec2(gl_FragCoord.xy),0).r)>delta)discard;mask=1;}";
        const char *composite="#version 150 core\nuniform sampler2D image;out vec4 colour;void main(){ivec2 p=ivec2(gl_FragCoord.xy);"
            "colour=texelFetch(image,p,0);}";
        const char *stencil_mask="#version 150 core\nuniform sampler2D edge_mask;out vec4 colour;void main(){if(texelFetch(edge_mask,ivec2(gl_FragCoord.xy),0).r<0.5)discard;colour=vec4(0);}";
        smoke.classify=smoke_program(full,classification);smoke.edges=smoke_program(edge_vertex,edge_fragment);
        smoke.intersections=smoke_program(depth_vertex,depth_fragment);smoke.composite=smoke_program(full,composite);
        smoke.stencil_mask=smoke_program(full,stencil_mask);
        if(!smoke.classify||!smoke.edges||!smoke.intersections||!smoke.composite||!smoke.stencil_mask)return 0;
        gl_GenVertexArrays(1,&smoke.vao);gl_GenBuffers(1,&smoke.buffer);gl_BindVertexArray(smoke.vao);
        gl_BindBuffer(GL_ARRAY_BUFFER,smoke.buffer);gl_EnableVertexAttribArray(0);
        gl_VertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,2*sizeof(float),0);
    }
    return allocated?check_gl_now("smoke target preparation"):check_gl("smoke target preparation");
}
/* Material state does not own stencil. Shadow passes initialize it afresh;
 * use it here for early rejection rather than shading the whole smoke twice. */
static void smoke_stencil(GLuint framebuffer){
    gl_BindFramebuffer(GL_FRAMEBUFFER,framebuffer);
    gl_Viewport(0,0,r.info.drawable_width,r.info.drawable_height);
    gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);gl_Disable(GL_BLEND);
    gl_Enable(GL_STENCIL_TEST);gl_StencilMask(0xff);gl_ClearStencil(0);gl_Clear(GL_STENCIL_BUFFER_BIT);
    gl_StencilFunc(GL_ALWAYS,1,0xff);gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_REPLACE);
    gl_ColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    gl_UseProgram(smoke.stencil_mask);gl_Uniform1i(gl_GetUniformLocation(smoke.stencil_mask,"edge_mask"),1);
    gl_ActiveTexture(GL_TEXTURE1);gl_BindTexture(GL_TEXTURE_2D,smoke.mask);gl_BindVertexArray(smoke.vao);
    gl_DrawArrays(GL_TRIANGLES,0,3);
    gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    gl_StencilMask(0);gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_KEEP);
    gl_StencilFunc(GL_EQUAL,0,0xff);
    gl_ActiveTexture(GL_TEXTURE0);
}
static int smoke_eligible(const stream_command *c){
    if(gp_render_bloom_active())return 0; /* Preserve emission attenuation in the ordered path. */
    if(smoke.enabled<0)smoke.enabled=smoke_requested();
    return smoke.enabled&&r.frame_phase==GP_RENDER_GAME&&c->primitive==GL_TRIANGLES&&
        c->texture&&texture_object(c->texture)&&r.textures[c->texture&65535].diffuse_smoke&&
        c->material.blend!=GP_BLEND_OFF&&!c->material.depth_write&&!c->material.surface_decal;
}
static int smoke_commands(const stream_command *commands,size_t count,size_t vertex_bytes,int edge){
    for(size_t i=0;i<count;i++){
        const stream_command *c=commands+i;
        if(!apply_draw_state(&c->material,c->texture,c->visibility,c->fog,i?&commands[i-1]:NULL))return 0;
        gl_DrawElements(c->primitive,(GLsizei)c->index_count,GL_UNSIGNED_INT,
            (const void *)(uintptr_t)(vertex_bytes+c->first_index*sizeof(uint32_t)));
        r.info.draw_calls++;if(edge)r.info.smoke_edge_replays++;
    }
    return check_gl("smoke ordered draws");
}
static void smoke_xy(const gp_render_vertex *v,double *x,double *y){
    *x=r.info.x+(double)v->x*r.info.width/r.info.logical_width;
    *y=r.info.drawable_height-r.info.y-(double)v->y*r.info.height/r.info.logical_height;
}
static int smoke_run(const stream_command *commands,size_t count,const gp_render_vertex *vertices,
    size_t vertex_count,const uint32_t *indices,size_t vertex_bytes){
    (void)vertex_count;
    static unsigned traces;
    if(getenv("GP_SMOKE_TRACE")&&traces++<64)fprintf(stderr,"[smoke-run] commands=%zu first_indices=%zu blend=%d depth_test=%d samples=%u\n",
        count,commands[0].index_count,commands[0].material.blend,commands[0].material.depth_test,r.info.samples);
    double lo[2]={r.info.drawable_width,r.info.drawable_height},hi[2]={0,0};
    size_t ni=0;
    for(size_t c=0;c<count;c++){
        ni+=commands[c].index_count;
        for(size_t j=0;j<commands[c].index_count;j++){
            double x,y;smoke_xy(vertices+indices[commands[c].first_index+j],&x,&y);
            lo[0]=fmin(lo[0],x);lo[1]=fmin(lo[1],y);hi[0]=fmax(hi[0],x);hi[1]=fmax(hi[1],y);
        }
    }
    int x0=(int)fmax(r.info.x,fmin(r.info.x+r.info.width,floor(lo[0]-2)));
    int y0=(int)fmax(r.info.drawable_height-r.info.y-r.info.height,fmin(r.info.drawable_height-r.info.y, floor(lo[1]-2)));
    int x1=(int)fmax(x0,fmin(r.info.x+r.info.width,ceil(hi[0]+2)));
    int y1=(int)fmax(y0,fmin(r.info.drawable_height-r.info.y,ceil(hi[1]+2)));
    if(x1<=x0||y1<=y0)return 1;
    /* Six vec2 vertices per conservative edge strip, one edge per triangle
     * index. Bounds match the existing checked upload/index capacities. */
    if(r.info.samples&&ni>smoke.capacity){
        if(ni>SIZE_MAX/(12*sizeof(float)))goto fallback;
        float *p=realloc(smoke.edge_vertices,ni*12*sizeof(float));if(!p)goto fallback;
        smoke.edge_vertices=p;smoke.capacity=ni;
    }

    if(!smoke_prepare())goto fallback;

    GLuint scene=r.info.samples?r.multisample.framebuffer:r.resolved.framebuffer;
    gl_Enable(GL_SCISSOR_TEST);gl_Scissor(x0,y0,x1-x0,y1-y0);
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,scene);gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,smoke.layer.framebuffer);
    gl_BlitFramebuffer(x0,y0,x1,y1,x0,y0,x1,y1,GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT,GL_NEAREST);

    if(r.info.samples){
        /* Classify all disagreement pixels before any smoke changes the scene.
         * A colour disagreement also catches earlier AA lines/UI without Z. */
        gl_BindFramebuffer(GL_FRAMEBUFFER,smoke.mask_fbo);
        gl_Viewport(0,0,r.info.drawable_width,r.info.drawable_height);
        gl_Disable(GL_SCISSOR_TEST);gl_ClearColor(0,0,0,0);gl_Clear(GL_COLOR_BUFFER_BIT);
        gl_Enable(GL_SCISSOR_TEST);gl_Scissor(x0,y0,x1-x0,y1-y0);
        gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);gl_Disable(GL_BLEND);
        gl_Disable(GL_POLYGON_OFFSET_FILL);
        gl_UseProgram(smoke.classify);gl_BindVertexArray(smoke.vao);
        gl_ActiveTexture(GL_TEXTURE2);gl_BindTexture(GL_TEXTURE_2D_MULTISAMPLE,r.multisample.colour);
        gl_ActiveTexture(GL_TEXTURE3);gl_BindTexture(GL_TEXTURE_2D_MULTISAMPLE,r.multisample.depth);
        gl_Uniform1i(gl_GetUniformLocation(smoke.classify,"scene_colour"),2);
        gl_Uniform1i(gl_GetUniformLocation(smoke.classify,"scene_depth"),3);
        gl_Uniform1i(gl_GetUniformLocation(smoke.classify,"samples"),(int)r.info.samples);
        gl_DrawArrays(GL_TRIANGLES,0,3);
        size_t n=0;
        for(size_t c=0;c<count;c++)for(size_t j=0;j<commands[c].index_count;j+=3){
            const uint32_t *t=indices+commands[c].first_index+j;
            for(unsigned k=0;k<3;k++){
                double ax,ay,bx,by;smoke_xy(vertices+t[k],&ax,&ay);smoke_xy(vertices+t[(k+1)%3],&bx,&by);
                double dx=bx-ax,dy=by-ay,len=hypot(dx,dy),nx=0,ny=2;
                if(len>0){nx=-2*dy/len;ny=2*dx/len;dx=2*dx/len;dy=2*dy/len;}
                ax-=dx;ay-=dy;bx+=dx;by+=dy;
                const double q[4][2]={{ax+nx,ay+ny},{bx+nx,by+ny},{bx-nx,by-ny},{ax-nx,ay-ny}};
                const unsigned order[6]={0,1,2,0,2,3};
                for(unsigned v=0;v<6;v++){smoke.edge_vertices[n++]=(float)q[order[v]][0];smoke.edge_vertices[n++]=(float)q[order[v]][1];}
            }
        }
        gl_UseProgram(smoke.edges);gl_Uniform2f(gl_GetUniformLocation(smoke.edges,"size"),r.info.drawable_width,r.info.drawable_height);
        gl_BindBuffer(GL_ARRAY_BUFFER,smoke.buffer);gl_BufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(n*sizeof(float)),smoke.edge_vertices,GL_STREAM_DRAW);
        gl_DrawArrays(GL_TRIANGLES,0,(GLsizei)(n/2));
        /* Depth can cross a flat foreground inside a sloped smoke triangle,
         * even when all scene samples have the same depth. Preserve that seam. */
        gl_UseProgram(smoke.intersections);gl_BindVertexArray(r.vao);
        gl_Viewport(r.info.x,r.info.drawable_height-r.info.y-r.info.height,r.info.width,r.info.height);
        gl_Uniform2f(gl_GetUniformLocation(smoke.intersections,"logical_size"),r.info.logical_width,r.info.logical_height);
        gl_Uniform1i(gl_GetUniformLocation(smoke.intersections,"scene_depth"),3);
        for(size_t c=0;c<count;c++)if(commands[c].material.depth_test){
            const uint32_t *index=indices+commands[c].first_index;
            float depth=vertices[index[0]].depth;int varying=0;
            for(size_t j=1;j<commands[c].index_count;j++)if(vertices[index[j]].depth!=depth){varying=1;break;}
            if(varying)gl_DrawElements(GL_TRIANGLES,(GLsizei)commands[c].index_count,GL_UNSIGNED_INT,
                (const void *)(uintptr_t)(vertex_bytes+commands[c].first_index*sizeof(uint32_t)));
        }
        smoke_stencil(smoke.layer.framebuffer);

    }
    gl_BindFramebuffer(GL_FRAMEBUFFER,smoke.layer.framebuffer);
    gl_Viewport(r.info.x,r.info.drawable_height-r.info.y-r.info.height,r.info.width,r.info.height);
    gl_UseProgram(r.program);gl_BindVertexArray(r.vao);
    gl_ActiveTexture(GL_TEXTURE1);gl_BindTexture(GL_TEXTURE_2D,smoke.mask);
    gl_ActiveTexture(GL_TEXTURE0);
    if(!smoke_commands(commands,count,vertex_bytes,0)){smoke_restore();return 0;}

    if(r.info.samples){
        smoke_stencil(scene);
        gl_BindFramebuffer(GL_FRAMEBUFFER,scene);gl_Viewport(0,0,r.info.drawable_width,r.info.drawable_height);
        gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);gl_Disable(GL_BLEND);gl_Disable(GL_POLYGON_OFFSET_FILL);
        gl_UseProgram(smoke.composite);gl_BindVertexArray(smoke.vao);
        gl_BindTexture(GL_TEXTURE_2D,smoke.layer.colour);
        gl_Uniform1i(gl_GetUniformLocation(smoke.composite,"image"),0);
        gl_DrawArrays(GL_TRIANGLES,0,3);
        gl_UseProgram(r.program);gl_StencilFunc(GL_EQUAL,1,0xff);gl_BindVertexArray(r.vao);
        gl_Viewport(r.info.x,r.info.drawable_height-r.info.y-r.info.height,r.info.width,r.info.height);

        if(!smoke_commands(commands,count,vertex_bytes,1)){smoke_restore();return 0;}
    }else{
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,smoke.layer.framebuffer);gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,scene);
        gl_BlitFramebuffer(x0,y0,x1,y1,x0,y0,x1,y1,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    }

    smoke_restore();r.info.smoke_runs++;r.info.smoke_draws+=count;
    return check_gl("smoke group composite");
fallback:
    /* No scene pixels have changed before preparation succeeds. Keep the
     * original ordered path if optional storage/program allocation fails. */
    fprintf(stderr,"[native-smoke] Separate target unavailable; using original draws until context reopen: %s\n",r.error);
    while(gl_GetError()!=GL_NO_ERROR){}
    smoke.enabled=0;smoke_restore();return smoke_commands(commands,count,vertex_bytes,0);
}
