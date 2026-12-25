/* Cast light of the remastered effects (docs/WEAPON-EFFECTS.md#cast-light),
 * the medium level of [Graphics] Effects.
 *
 * One scissored screen pass after the opaque world and its haze are complete
 * and before any blended effect is drawn. For each pixel it rebuilds the
 * surface's place in front of the camera from the depth buffer, measures its
 * distance and slope to each light and multiplies the colour already there:
 * result = colour * (1 + light). Multiplying keeps textures, haze and black as
 * they are: it is the vertex-lit look of the original engine, extended to the
 * light an effect gives off. Nothing is drawn where no light reaches.
 *
 * The pass writes through a framebuffer that holds only the world's colour, so
 * the depth it reads is never bound for writing. With multisampling the depth
 * of the lit rectangle is first resolved into a texture of its own. */
static const char fx_light_glsl[] =
"#version 130\n"
"out vec4 colour;\n"
"uniform sampler2D depthImage;\n"
"uniform vec4 projection;\n" /* centre and focal lengths in drawable pixels */
"uniform vec2 planes;\n"     /* 1/near and 1/far */
"uniform vec3 axis;\n"       /* camera units to world units */
"uniform int count;\n"
"uniform float limit;\n"
"uniform vec4 lightPosition[16];\n" /* world-scaled camera position, radius squared */
"uniform vec3 lightColour[16];\n"
"vec3 surface(ivec2 p){\n"
"    float depth=texelFetch(depthImage,clamp(p,ivec2(0),textureSize(depthImage,0)-1),0).r;\n"
"    return vec3((vec2(p)+.5-projection.xy)/projection.zw,1.)*(axis/mix(planes.x,planes.y,depth));\n"
"}\n"
"void main(){\n"
"    ivec2 p=ivec2(gl_FragCoord.xy);\n"
"    if(texelFetch(depthImage,p,0).r>=1.)discard;\n" /* sky */
"    vec3 P=surface(p),l=surface(p-ivec2(1,0)),r=surface(p+ivec2(1,0)),d=surface(p-ivec2(0,1)),u=surface(p+ivec2(0,1));\n"
"    // The nearer neighbour on each axis gives the surface's own slope, not\n"
"    // the step to whatever stands behind its edge.\n"
"    vec3 dx=abs(l.z-P.z)<abs(r.z-P.z)?P-l:r-P,dy=abs(d.z-P.z)<abs(u.z-P.z)?P-d:u-P;\n"
"    vec3 n=cross(dx,dy);float len=length(n);\n"
"    n=len>0.?n/len:vec3(0);\n"
"    if(dot(n,P)>0.)n=-n;\n"
"    vec3 sum=vec3(0);\n"
"    for(int i=0;i<16;i++){\n"
"        if(i>=count)break;\n"
"        vec3 L=lightPosition[i].xyz-P;\n"
"        float d2=dot(L,L),r2=lightPosition[i].w;\n"
"        if(d2<r2){\n"
"            float a=1.-d2/r2;\n"
"            float facing=dot(n,L)*inversesqrt(max(d2,1.));\n"
"            sum+=lightColour[i]*(a*a*clamp(.5+.5*facing,0.,1.));\n"
"        }\n"
"    }\n"
"    colour=vec4(min(sum,vec3(limit)),1.);\n"
"}\n";
/* The most one pixel can gain: its colour times 1 + this. */
static const float fx_light_limit=1.f;
static int fx_lights_enabled;
static struct {
    GLuint program,fbo,depth,depth_fbo;
    GLint projection,planes,axis,count,limit,position[GP_RENDER_FX_LIGHTS],colour[GP_RENDER_FX_LIGHTS];
    int width,height,samples,failed;
    uint64_t scene_generation;
} fx_light;
void gp_render_fx_lights_enable(int enabled){
    if(fx_lights_enabled!=!!enabled)fx_light.failed=0;
    fx_lights_enabled=!!enabled;
}
int gp_render_fx_lights_available(void){return fx_lights_enabled&&!legacy_mode&&!fx_light.failed;}
static void fx_light_close(void){
    if(gl_DeleteTextures&&fx_light.depth)gl_DeleteTextures(1,&fx_light.depth);
    if(gl_DeleteFramebuffers){
        if(fx_light.fbo)gl_DeleteFramebuffers(1,&fx_light.fbo);
        if(fx_light.depth_fbo)gl_DeleteFramebuffers(1,&fx_light.depth_fbo);
    }
    if(gl_DeleteProgram&&fx_light.program)gl_DeleteProgram(fx_light.program);
    memset(&fx_light,0,sizeof fx_light);
}
static int fx_light_allocate(int w,int h){
    static const char vs[]="#version 130\nvoid main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.-1.,0,1);}";
    GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fx_light_glsl);
    if(!v||!f){if(v)gl_DeleteShader(v);if(f)gl_DeleteShader(f);return 0;}
    GLuint p=fx_light.program=gl_CreateProgram();
    gl_AttachShader(p,v);gl_AttachShader(p,f);gl_LinkProgram(p);gl_DeleteShader(v);gl_DeleteShader(f);
    GLint linked=0;gl_GetProgramiv(p,GL_LINK_STATUS,&linked);
    if(!linked){char log[1024];gl_GetProgramInfoLog(p,sizeof log,NULL,log);return fail("Effect light link: %s",log);}
    gl_UseProgram(p);gl_Uniform1i(gl_GetUniformLocation(p,"depthImage"),0);
    fx_light.projection=gl_GetUniformLocation(p,"projection");fx_light.planes=gl_GetUniformLocation(p,"planes");
    fx_light.axis=gl_GetUniformLocation(p,"axis");fx_light.count=gl_GetUniformLocation(p,"count");
    fx_light.limit=gl_GetUniformLocation(p,"limit");
    for(int i=0;i<GP_RENDER_FX_LIGHTS;i++){
        char name[32];
        snprintf(name,sizeof name,"lightPosition[%d]",i);fx_light.position[i]=gl_GetUniformLocation(p,name);
        snprintf(name,sizeof name,"lightColour[%d]",i);fx_light.colour[i]=gl_GetUniformLocation(p,name);
    }
    gl_GenFramebuffers(1,&fx_light.fbo);
    if(r.info.samples){
        /* Depth alone: a framebuffer with no colour draws and reads nothing. */
        gl_ActiveTexture(GL_TEXTURE0);
        if(!new_texture_name(&fx_light.depth,"effect light depth"))return 0;
        shutter_texture(fx_light.depth,GL_DEPTH24_STENCIL8,w,h);
        gl_GenFramebuffers(1,&fx_light.depth_fbo);gl_BindFramebuffer(GL_FRAMEBUFFER,fx_light.depth_fbo);
        gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,fx_light.depth,0);
        const GLenum none=GL_NONE;gl_DrawBuffers(1,&none);gl_ReadBuffer(GL_NONE);
        if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return fail("Effect light depth target incomplete");
    }
    fx_light.width=w;fx_light.height=h;fx_light.samples=r.info.samples;
    fprintf(stderr,"[effects] Cast light %dx%d samples=%d, up to %d lights a frame\n",w,h,r.info.samples,GP_RENDER_FX_LIGHTS);
    return check_gl_now("effect light allocation");
}
int gp_render_fx_lights(const gp_render_fx_view *view,const gp_render_fx_light *lights,unsigned count){
    if(!gp_render_fx_lights_available()||!count)return 1;
    if(!view||!lights||count>GP_RENDER_FX_LIGHTS||!(view->focal_x>0)||!(view->focal_y>0)||!(view->near_z>0)||
       !(view->far_z>view->near_z)||!(view->axis[0]>0)||!(view->axis[1]>0)||!(view->axis[2]>0)||
       !isfinite(view->origin_x)||!isfinite(view->origin_y)||!isfinite(view->focal_x)||!isfinite(view->focal_y)||
       !isfinite(view->far_z)||!isfinite(view->axis[0])||!isfinite(view->axis[1])||!isfinite(view->axis[2]))
        return fail("Invalid effect lights");
    if(!owner()||!r.frame_open||r.frame_phase!=GP_RENDER_GAME)return fail("Effect lights outside a world frame");
    target *scene=r.info.samples?&r.multisample:&r.resolved;
    /* Enabled during this frame: its target has no readable depth until the next. */
    if(!r.info.samples&&!scene->depth_texture)return 1;
    const int w=r.info.drawable_width,h=r.info.drawable_height;
    const float sx=(float)r.info.width/r.info.logical_width,sy=(float)r.info.height/r.info.logical_height;
    /* The lights' screen rectangle, in the engine's logical coordinates. */
    float low[2]={1e30f,1e30f},high[2]={-1e30f,-1e30f};
    const gp_render_fx_light *used[GP_RENDER_FX_LIGHTS];unsigned n=0;
    for(unsigned i=0;i<count;i++){
        const gp_render_fx_light *l=&lights[i];
        if(!isfinite(l->position[0])||!isfinite(l->position[1])||!isfinite(l->position[2])||!isfinite(l->radius)||!(l->radius>0)||
           !isfinite(l->rgb[0])||!isfinite(l->rgb[1])||!isfinite(l->rgb[2])||l->rgb[0]<0||l->rgb[1]<0||l->rgb[2]<0)
            return fail("Invalid effect light");
        const float reach[3]={l->radius/view->axis[0],l->radius/view->axis[1],l->radius/view->axis[2]};
        float z0=l->position[2]-reach[2];const float z1=l->position[2]+reach[2];
        if(z1<=view->near_z)continue;
        if(z0<view->near_z)z0=view->near_z;
        for(int corner=0;corner<4;corner++){
            const float z=corner&1?z1:z0,side=corner&2?1.f:-1.f;
            const float x=view->origin_x+view->focal_x*.5f*(l->position[0]+side*reach[0])/z;
            const float y=view->origin_y-view->focal_y*.5f*(l->position[1]+side*reach[1])/z;
            low[0]=fminf(low[0],x);high[0]=fmaxf(high[0],x);low[1]=fminf(low[1],y);high[1]=fmaxf(high[1],y);
        }
        used[n++]=l;
    }
    if(!n)return 1;
    const int bottom=h-r.info.y-r.info.height;
    const int x0=(int)fmaxf((float)r.info.x,floorf(r.info.x+fmaxf(low[0],-1e6f)*sx));
    const int x1=(int)fminf((float)(r.info.x+r.info.width),ceilf(r.info.x+fminf(high[0],1e6f)*sx));
    const int y0=(int)fmaxf((float)bottom,floorf(h-r.info.y-fminf(high[1],1e6f)*sy));
    const int y1=(int)fminf((float)(bottom+r.info.height),ceilf(h-r.info.y-fmaxf(low[1],-1e6f)*sy));
    if(x1<=x0||y1<=y0)return 1;
    if(!flush_draws())return 0;
    int ok=1;
    if(!fx_light.program||w!=fx_light.width||h!=fx_light.height||r.info.samples!=fx_light.samples){
        fx_light_close();
        ok=fx_light_allocate(w,h);
    }
    if(ok&&fx_light.scene_generation!=scene->generation){
        gl_BindFramebuffer(GL_FRAMEBUFFER,fx_light.fbo);
        if(scene->colour_texture)
            gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,scene->samples?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D,scene->colour,0);
        else gl_FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,scene->colour);
        if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)ok=fail("Effect light target incomplete");
        else fx_light.scene_generation=scene->generation;
    }
    if(!ok){
        /* Glare, the other half of the medium level, does not depend on this. */
        fprintf(stderr,"[effects] Cast light is off: %s\n",r.error[0]?r.error:"unavailable");
        fx_light_close();fx_light.failed=1;r.error[0]=0;
        while(gl_GetError()!=GL_NO_ERROR){}
        goto restore;
    }
    gl_Disable(GL_SCISSOR_TEST);
    if(r.info.samples){
        /* One pixel more than the lit rectangle: the slope reads neighbours. */
        const int bx0=x0>0?x0-1:0,by0=y0>0?y0-1:0,bx1=x1<w?x1+1:w,by1=y1<h?y1+1:h;
        gl_DepthMask(GL_TRUE);
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,scene->framebuffer);gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,fx_light.depth_fbo);
        gl_BlitFramebuffer(bx0,by0,bx1,by1,bx0,by0,bx1,by1,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    }
    {
        const GLenum colour=GL_COLOR_ATTACHMENT0;
        gl_BindFramebuffer(GL_FRAMEBUFFER,fx_light.fbo);gl_DrawBuffers(1,&colour);
        gl_Viewport(0,0,w,h);
        gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);gl_Disable(GL_STENCIL_TEST);gl_Disable(GL_CULL_FACE);gl_Disable(GL_POLYGON_OFFSET_FILL);
        gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        gl_Enable(GL_SCISSOR_TEST);gl_Scissor(x0,y0,x1-x0,y1-y0);
        gl_Enable(GL_BLEND);gl_BlendFunc(GL_DST_COLOR,GL_ONE);
        gl_UseProgram(fx_light.program);gl_BindVertexArray(r.vao);
        gl_ActiveTexture(GL_TEXTURE0);gl_BindTexture(GL_TEXTURE_2D,r.info.samples?fx_light.depth:scene->depth);
        gl_Uniform4f(fx_light.projection,r.info.x+view->origin_x*sx,(float)(bottom+r.info.height)-view->origin_y*sy,
                     view->focal_x*.5f*sx,view->focal_y*.5f*sy);
        gl_Uniform2f(fx_light.planes,1.f/view->near_z,1.f/view->far_z);
        gl_Uniform3f(fx_light.axis,view->axis[0],view->axis[1],view->axis[2]);
        gl_Uniform1i(fx_light.count,(GLint)n);gl_Uniform1f(fx_light.limit,fx_light_limit);
        for(unsigned i=0;i<n;i++){
            const gp_render_fx_light *l=used[i];
            gl_Uniform4f(fx_light.position[i],l->position[0]*view->axis[0],l->position[1]*view->axis[1],
                         l->position[2]*view->axis[2],l->radius*l->radius);
            gl_Uniform3f(fx_light.colour[i],l->rgb[0],l->rgb[1],l->rgb[2]);
        }
        gl_DrawArrays(GL_TRIANGLES,0,3);
    }
restore:
    gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);
    gl_Disable(GL_SCISSOR_TEST);gl_ActiveTexture(GL_TEXTURE0);
    gl_Viewport(r.info.x,h-r.info.y-r.info.height,r.info.width,r.info.height);
    gl_UseProgram(r.program);gl_BindVertexArray(r.vao);gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);
    gl_DepthMask(GL_TRUE);
    return check_gl("effect lights");
}
