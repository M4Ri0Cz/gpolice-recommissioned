/* Included by native_render.c: shares its context, GL loader and error path.
 * Public inputs and ownership are declared in native_shadow_stencil.h. */
#include "native_shadow_stencil.h"
#include <stddef.h>

typedef struct {
    const double (*vertices)[3];const uint16_t (*triangles)[3];
    unsigned nv,nt;GLuint buffer;
} stencil_source;
typedef struct {GLint basis,camera,origin,eye,ceiling,projection,depth,mode;} stencil_uniforms;
/* One caster of a batch, with everything its draws need precomputed. The
 * rectangle is in drawable pixels relative to the game viewport, including
 * the feather margin; it is the caster's scissor for every operation. */
typedef struct {
    GLuint buffer;GLint first;size_t triangles,count;unsigned opacity;
    float basis[9],origin[3],ceiling;
    int flat,blockers,x0,x1,y0,y1;
    unsigned level; /* group index: see gp_render_shadow_stencil */
} stencil_job;
static struct {
    GLuint volume,flat,fold,composite,mask_program,blur_program,vao,receivers;
    stencil_uniforms uniforms[2];
    GLint logical_size,receiver_size,tone,mask_bounds,feather_uniform;
    GLuint mask_fbo,resolve_fbo,mask_texture,mask_samples,blur_fbo,blur_texture;
    GLint blur_bounds;
    int width,height,samples,feather,radius,separable,grouping;
    uint64_t scene_generation;
    stencil_source *sources;size_t count,capacity;
    stencil_job *jobs,*ordered;size_t job_capacity;
} stencil;

static GLuint stencil_program(const char *vs,const char *gs,const char *fs){
    GLuint stages[3]={shader(GL_VERTEX_SHADER,vs),0,shader(GL_FRAGMENT_SHADER,fs)};
    if(gs)stages[1]=shader(GL_GEOMETRY_SHADER,gs);
    GLuint p=0;
    if(stages[0]&&stages[2]&&(!gs||stages[1])){
        p=gl_CreateProgram();for(unsigned i=0;i<3;i++)if(stages[i])gl_AttachShader(p,stages[i]);
        link_program(p);GLint ok=0;gl_GetProgramiv(p,GL_LINK_STATUS,&ok);
        if(!ok){char log[1024];gl_GetProgramInfoLog(p,sizeof log,NULL,log);fail("Stencil link: %s",log);gl_DeleteProgram(p);p=0;}
    }
    for(unsigned i=0;i<3;i++)if(stages[i])gl_DeleteShader(stages[i]);
    return p;
}
static void stencil_drop_mask(void){
    if(stencil.mask_fbo)gl_DeleteFramebuffers(1,&stencil.mask_fbo);
    if(stencil.resolve_fbo)gl_DeleteFramebuffers(1,&stencil.resolve_fbo);
    if(stencil.mask_texture)gl_DeleteTextures(1,&stencil.mask_texture);
    if(stencil.mask_samples)gl_DeleteRenderbuffers(1,&stencil.mask_samples);
    if(stencil.blur_fbo)gl_DeleteFramebuffers(1,&stencil.blur_fbo);
    if(stencil.blur_texture)gl_DeleteTextures(1,&stencil.blur_texture);
    stencil.mask_fbo=stencil.resolve_fbo=stencil.mask_texture=stencil.mask_samples=0;
    stencil.blur_fbo=stencil.blur_texture=0;
    stencil.width=stencil.height=stencil.samples=0;stencil.scene_generation=0;
}
static void stencil_close(void){
    stencil_drop_mask();
    for(size_t i=0;i<stencil.count;i++)gl_DeleteBuffers(1,&stencil.sources[i].buffer);
    free(stencil.sources);free(stencil.jobs);free(stencil.ordered);
    if(stencil.volume)gl_DeleteProgram(stencil.volume);
    if(stencil.fold)gl_DeleteProgram(stencil.fold);
    if(stencil.flat)gl_DeleteProgram(stencil.flat);
    if(stencil.composite)gl_DeleteProgram(stencil.composite);
    if(stencil.mask_program)gl_DeleteProgram(stencil.mask_program);
    if(stencil.blur_program)gl_DeleteProgram(stencil.blur_program);
    if(stencil.vao)gl_DeleteVertexArrays(1,&stencil.vao);
    if(stencil.receivers)gl_DeleteBuffers(1,&stencil.receivers);
    memset(&stencil,0,sizeof stencil);
}
/* Prepare only filter coefficients on the CPU, once per GL context. Every
 * coverage/filter pixel stays on the GPU. Pair adjacent positive taps into a
 * bilinear lookup, mirror them, and handle an odd final radius as a single tap.
 * The normalized Gaussian has support [-radius,+radius] and sigma=radius/3. */
static void stencil_filter_uniforms(GLuint program,int horizontal){
    double weights[513],sum=0,sigma=stencil.radius/3.;
    for(int i=0;i<=stencil.radius;i++){
        weights[i]=exp(-.5*i*i/(sigma*sigma));sum+=weights[i]*(i?2:1);
    }
    gl_UseProgram(program);
    gl_Uniform1i(gl_GetUniformLocation(program,"shadowMask"),1);
    gl_Uniform1i(gl_GetUniformLocation(program,"horizontal"),horizontal);
    gl_Uniform1f(gl_GetUniformLocation(program,"centreWeight"),(float)(weights[0]/sum));
    for(int i=1,j=0;i<=stencil.radius;i+=2,j++){
        double a=weights[i],b=i<stencil.radius?weights[i+1]:0;
        char name[32];snprintf(name,sizeof name,"taps[%d]",j);
        gl_Uniform2f(gl_GetUniformLocation(program,name),(float)(i+b/(a+b)),(float)((a+b)/sum));
    }
}
static int stencil_open(void){
    if(stencil.volume)return 1;
    const char *feather=getenv("GP_SHADOW_FEATHER");
    if(feather&&strcmp(feather,"0")&&strcmp(feather,"1"))return fail("GP_SHADOW_FEATHER must be 0 or 1");
    /* Diagnostic: 0 draws every caster as its own group (same pixels, more
     * framebuffer and state changes). Unset or 1 groups screen-disjoint casters. */
    const char *batch=getenv("GP_SHADOW_BATCH");
    if(batch&&strcmp(batch,"0")&&strcmp(batch,"1"))return fail("GP_SHADOW_BATCH must be 0 or 1");
    stencil.grouping=!batch||strcmp(batch,"0");
    stencil.radius=(int)r.options.shadow_softness;
    stencil.feather=stencil.radius>0&&(!feather||strcmp(feather,"0"));
    stencil.separable=stencil.feather&&stencil.radius!=6;
    const char *vs="#version 150 core\n"
        "in vec3 position;in vec4 screen;\n"
        "uniform mat3 basis;uniform vec3 origin;uniform int mode;uniform vec2 logicalSize;out vec4 receiverClip;\n"
        "void main(){gl_Position=vec4(mode==0?basis*position+origin:position,1);receiverClip=vec4(0);\n"
        "if(mode==1){float w=1.0/screen.w;vec2 ndc=vec2(screen.x/logicalSize.x*2.0-1.0,1.0-screen.y/logicalSize.y*2.0);\n"
        "receiverClip=vec4(ndc*w,(screen.z*2.0-1.0)*w,w);}}\n";
    const char *gs="#version 150 core\n"
        "layout(triangles) in;layout(triangle_strip,max_vertices=48) out;invariant gl_Position;\n"
        "in vec4 receiverClip[];uniform mat3 camera;uniform vec3 eye;uniform vec4 projection;uniform vec2 depth;\n"
        "uniform float ceiling;uniform int mode;\n"
        "vec4 project(vec3 p){vec3 q=camera*(p-eye);return vec4(\n"
        "projection.x*q.x+projection.z*q.z,projection.y*q.y+projection.w*q.z,\n"
        "depth.x*q.z+depth.y,q.z)/16.0;}\n"
        "void tri(vec4 a,vec4 b,vec4 c){gl_Position=a;EmitVertex();gl_Position=b;EmitVertex();gl_Position=c;EmitVertex();EndPrimitive();}\n"
        "void prism(vec3 a,vec3 b,vec3 c,vec4 ac,vec4 bc,vec4 cc){\n"
        "float area=cross(b-a,c-a).y;if(abs(area)<0.0001)return;\n"
        "if(area<0){vec3 t=b;b=c;c=t;vec4 tc=bc;bc=cc;cc=tc;}\n"
        /* Inset only blocker caps by roughly one depth24 step. The camera's
         * side of the plane selects the direction, including underside views.
         * The final colour replay is unbiased and still requires exact depth. */
        "if(mode==1){float inset=dot(cross(b-a,c-a),eye-a)>=0?1.0:-1.0;\n"
        "ac.z+=inset*ac.w/8388608.0;bc.z+=inset*bc.w/8388608.0;cc.z+=inset*cc.w/8388608.0;}\n"
        "vec4 d=project(vec3(a.x,-16777216.0,a.z)),e=project(vec3(b.x,-16777216.0,b.z)),f=project(vec3(c.x,-16777216.0,c.z));\n"
        "tri(ac,bc,cc);tri(d,f,e);tri(ac,d,bc);tri(bc,d,e);tri(bc,e,cc);tri(cc,e,f);tri(cc,f,ac);tri(ac,f,d);}\n"
        "void main(){vec3 p[4];vec4 clip[4];int n=0;\n"
        "if(mode==0){for(int i=0;i<3;i++){p[i]=gl_in[i].gl_Position.xyz;p[i].y=ceiling;}\n"
        "prism(p[0],p[1],p[2],project(p[0]),project(p[1]),project(p[2]));return;}\n"
        /* Preserve the actual receiver cap depth. Reprojecting its world
         * reconstruction can differ by a depth24 unit and erase sloped shadows. */
        "for(int i=0;i<3;i++){int j=(i+1)%3;vec3 a=gl_in[i].gl_Position.xyz,b=gl_in[j].gl_Position.xyz;\n"
        "bool ia=a.y<ceiling,ib=b.y<ceiling;if(ia){p[n]=a;clip[n++]=receiverClip[i];}\n"
        "if(ia!=ib){float t=(ceiling-a.y)/(b.y-a.y);p[n]=mix(a,b,t);clip[n++]=mix(receiverClip[i],receiverClip[j],t);}}\n"
        "for(int i=1;i+1<n;i++)prism(p[0],p[i],p[i+1],clip[0],clip[i],clip[i+1]);}\n";
    const char *fs="#version 150 core\nout vec4 colour;uniform vec4 tone;void main(){colour=tone;}\n";
    const char *full="#version 150 core\nvoid main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.0-1.0,0,1);}\n";
    /* Keep arithmetic identical to the normal renderer: GL_EQUAL must replay
     * the actual depth sample, including original engine projection rounding. */
    const char *screen="#version 150 core\ninvariant gl_Position;in vec4 screen;uniform vec2 logicalSize;\n"
        "void main(){float w=1.0/screen.w;vec2 ndc=vec2(screen.x/logicalSize.x*2.0-1.0,1.0-screen.y/logicalSize.y*2.0);\n"
        "gl_Position=vec4(ndc*w,(screen.z*2.0-1.0)*w,w);}\n";
    const char *flat="#version 150 core\nin vec3 position;\n"
        "uniform mat3 basis,camera;uniform vec3 origin,eye;uniform vec4 projection;uniform vec2 depth;uniform float ceiling;\n"
        "void main(){vec3 p=basis*position+origin;p.y=ceiling;vec3 q=camera*(p-eye);\n"
        "gl_Position=vec4(projection.x*q.x+projection.z*q.z,projection.y*q.y+projection.w*q.z,depth.x*q.z+depth.y,q.z)/16.0;}\n";
    const char *mask="#version 150 core\nout float coverage;void main(){coverage=1.0;}\n";
    /* A thirteen-by-thirteen Gaussian filter (sigma 2 pixels), grouped into
     * forty-nine bilinear fetches. Radius is six physical pixels per axis.
     * Only the original covered depth samples are composited: the narrow
     * feather is inward, never a halo over another owner or a nearer surface.
     * Bounds prevent stale texels from the previous caster entering the filter. */
    const char *soft="#version 150 core\nuniform sampler2D shadowMask;uniform vec4 maskBounds,tone;uniform int feather;out vec4 colour;\n"
        "float coverage(vec2 p){if(any(lessThan(p,maskBounds.xy))||any(greaterThanEqual(p,maskBounds.zw)))return 0.0;\n"
        "return texture(shadowMask,clamp(p,maskBounds.xy+0.5,maskBounds.zw-0.5)/vec2(textureSize(shadowMask,0))).r;}\n"
        "void main(){float a=1.0;if(feather!=0){a=0.0;\n"
        "const float offsets[7]=float[7](-5.2018132223,-3.2942149722,-1.4073334000,0.0000000000,1.4073334000,3.2942149722,5.2018132223);\n"
        "const float weights[7]=float[7](0.0109913306,0.0918483427,0.2973225129,0.1996756275,0.2973225129,0.0918483427,0.0109913306);\n"
        "for(int y=0;y<7;y++)for(int x=0;x<7;x++)\n"
        "a+=weights[x]*weights[y]*coverage(gl_FragCoord.xy+vec2(offsets[x],offsets[y]));}\n"
        "colour=vec4(tone.rgb,tone.a*a);}\n";
    /* Retain the established six-pixel shader exactly. Other widths use two
     * separable passes instead of scaling sparse taps or a quadratic kernel.
     * The horizontal pass writes R16F; the vertical pass is the existing exact
     * receiver composite, still restricted by original stencil/depth. */
    char adjustable[2048];
    if(stencil.separable){
        snprintf(adjustable,sizeof adjustable,
            "#version 150 core\n#define PAIRS %d\n"
            "uniform sampler2D shadowMask;uniform vec4 maskBounds,tone;uniform int horizontal;\n"
            "uniform float centreWeight;uniform vec2 taps[PAIRS];out vec4 colour;\n"
            "float coverage(vec2 p){if(any(lessThan(p,maskBounds.xy))||any(greaterThanEqual(p,maskBounds.zw)))return 0.0;\n"
            "return texture(shadowMask,clamp(p,maskBounds.xy+0.5,maskBounds.zw-0.5)/vec2(textureSize(shadowMask,0))).r;}\n"
            "void main(){vec2 axis=horizontal!=0?vec2(1,0):vec2(0,1);\n"
            "float a=centreWeight*coverage(gl_FragCoord.xy);for(int i=0;i<PAIRS;i++){vec2 d=axis*taps[i].x;\n"
            "a+=taps[i].y*(coverage(gl_FragCoord.xy+d)+coverage(gl_FragCoord.xy-d));}\n"
            "colour=horizontal!=0?vec4(a,0,0,1):vec4(tone.rgb,tone.a*clamp(a,0.0,1.0));}\n",
            (stencil.radius+1)/2);
        soft=adjustable;
        stencil.blur_program=stencil_program(full,NULL,soft);
        if(!stencil.blur_program){stencil_close();return 0;}
        stencil.blur_bounds=gl_GetUniformLocation(stencil.blur_program,"maskBounds");
        stencil_filter_uniforms(stencil.blur_program,1);
    }
    stencil.volume=stencil_program(vs,gs,fs);
    stencil.flat=stencil_program(flat,NULL,mask);
    stencil.fold=stencil_program(full,NULL,fs);
    stencil.composite=stencil_program(screen,NULL,soft);
    stencil.mask_program=stencil_program(full,NULL,mask);
    if(!stencil.volume||!stencil.flat||!stencil.fold||!stencil.composite||!stencil.mask_program){stencil_close();return 0;}
    for(unsigned i=0;i<2;i++){
        GLuint p=i?stencil.flat:stencil.volume;stencil_uniforms *u=&stencil.uniforms[i];
        u->basis=gl_GetUniformLocation(p,"basis");u->camera=gl_GetUniformLocation(p,"camera");
        u->origin=gl_GetUniformLocation(p,"origin");u->eye=gl_GetUniformLocation(p,"eye");
        u->ceiling=gl_GetUniformLocation(p,"ceiling");u->projection=gl_GetUniformLocation(p,"projection");
        u->depth=gl_GetUniformLocation(p,"depth");u->mode=gl_GetUniformLocation(p,"mode");
    }
    stencil.receiver_size=gl_GetUniformLocation(stencil.volume,"logicalSize");
    stencil.logical_size=gl_GetUniformLocation(stencil.composite,"logicalSize");
    stencil.tone=gl_GetUniformLocation(stencil.composite,"tone");
    stencil.mask_bounds=gl_GetUniformLocation(stencil.composite,"maskBounds");
    stencil.feather_uniform=gl_GetUniformLocation(stencil.composite,"feather");
    gl_UseProgram(stencil.composite);
    gl_Uniform1i(gl_GetUniformLocation(stencil.composite,"shadowMask"),1);
    if(stencil.separable)stencil_filter_uniforms(stencil.composite,0);
    gl_UseProgram(r.program);
    gl_GenVertexArrays(1,&stencil.vao);gl_GenBuffers(1,&stencil.receivers);
    return check_gl("stencil initialization");
}
/* Reuse full-resolution R8 coverage storage, sharing the scene's exact depth
 * and stencil samples. No depth copy, CPU pixels, downsampling or extra depth
 * allocation. Use the target generation because resize, frontend transitions or
 * sample changes can recycle a GL name while a mask still holds the old target. */
static int stencil_prepare_mask(const target *scene){
    if(stencil.scene_generation==scene->generation && stencil.mask_fbo)return 1;
    if(stencil.width!=scene->width||stencil.height!=scene->height||stencil.samples!=scene->samples){
        stencil_drop_mask();
        if(!new_texture_name(&stencil.mask_texture,"shadow mask"))return 0;
        gl_ActiveTexture(GL_TEXTURE1);
        gl_BindTexture(GL_TEXTURE_2D,stencil.mask_texture);
        gl_TexImage2D(GL_TEXTURE_2D,0,GL_R8,scene->width,scene->height,0,GL_RED,GL_UNSIGNED_BYTE,NULL);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        gl_GenFramebuffers(1,&stencil.mask_fbo);gl_BindFramebuffer(GL_FRAMEBUFFER,stencil.mask_fbo);
        if(scene->samples){
            gl_GenRenderbuffers(1,&stencil.mask_samples);gl_BindRenderbuffer(GL_RENDERBUFFER,stencil.mask_samples);
            gl_RenderbufferStorageMultisample(GL_RENDERBUFFER,scene->samples,GL_R8,scene->width,scene->height);
            GLint actual=0;gl_GetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&actual);
            if(actual!=scene->samples)return fail("Shadow feather samples differ from scene: %d != %d",actual,scene->samples);
            gl_FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,stencil.mask_samples);
            gl_GenFramebuffers(1,&stencil.resolve_fbo);gl_BindFramebuffer(GL_FRAMEBUFFER,stencil.resolve_fbo);
        }
        gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,stencil.mask_texture,0);
        if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return fail("Shadow feather resolve target incomplete");
        if(stencil.separable){
            if(!new_texture_name(&stencil.blur_texture,"shadow filter"))return 0;
            gl_BindTexture(GL_TEXTURE_2D,stencil.blur_texture);
            gl_TexImage2D(GL_TEXTURE_2D,0,GL_R16F,scene->width,scene->height,0,GL_RED,GL_FLOAT,NULL);
            gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            gl_GenFramebuffers(1,&stencil.blur_fbo);gl_BindFramebuffer(GL_FRAMEBUFFER,stencil.blur_fbo);
            gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,stencil.blur_texture,0);
            if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return fail("Shadow horizontal filter target incomplete");
        }
        stencil.width=scene->width;stencil.height=scene->height;stencil.samples=scene->samples;
    }
    gl_BindFramebuffer(GL_FRAMEBUFFER,stencil.mask_fbo);
    if(scene->depth_texture)gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,
        scene->samples?GL_TEXTURE_2D_MULTISAMPLE:GL_TEXTURE_2D,scene->depth,0);
    else gl_FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,scene->depth);
    if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return fail("Shadow feather coverage target incomplete");
    gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);gl_ActiveTexture(GL_TEXTURE0);
    if(!check_gl("shadow feather target preparation"))return 0;
    stencil.scene_generation=scene->generation;return 1;
}
int gp_render_shadow_stencil_available(void){return r.context!=NULL&&!legacy_mode&&full_gl32;}
static GLuint stencil_mesh(const gp_vehicle_source *source){
    for(size_t i=0;i<stencil.count;i++){
        const stencil_source *c=&stencil.sources[i];
        if(c->vertices==source->vertices&&c->triangles==source->triangles&&c->nv==source->nv&&c->nt==source->nt)return c->buffer;
    }
    if(!source->nv||!source->nt||source->nt>INT_MAX/3)return 0;
    float *p=malloc((size_t)source->nt*9*sizeof *p);if(!p){fail("Stencil source allocation failed");return 0;}
    for(unsigned i=0;i<source->nt;i++)for(unsigned j=0;j<3;j++){
        unsigned v=source->triangles[i][j];if(v>=source->nv){free(p);fail("Invalid stencil source index");return 0;}
        for(unsigned k=0;k<3;k++)p[i*9+j*3+k]=(float)source->vertices[v][k];
    }
    if(stencil.count==stencil.capacity){
        size_t next=stencil.capacity?stencil.capacity*2:128;
        stencil_source *c=realloc(stencil.sources,next*sizeof *c);
        if(!c){free(p);fail("Stencil source cache allocation failed");return 0;}
        stencil.sources=c;stencil.capacity=next;
    }
    GLuint buffer;gl_GenBuffers(1,&buffer);gl_BindBuffer(GL_ARRAY_BUFFER,buffer);
    gl_BufferData(GL_ARRAY_BUFFER,(GLsizeiptr)((size_t)source->nt*9*sizeof *p),p,GL_STATIC_DRAW);free(p);
    stencil.sources[stencil.count++]=(stencil_source){source->vertices,source->triangles,source->nv,source->nt,buffer};
    return buffer;
}
/* Seven count bits, one persistent union bit. Each closed prism contributes
 * at most one winding at a depth sample. Bounded batches cannot wrap to zero,
 * even for duplicate faces or models with more than 255 overlapping faces. */
static void stencil_count_state(GLuint program,int subtract){
    /* The per-caster clear initializes the seven winding bits. Each fold
     * resets every nonzero count as it updates the union, so the next
     * mesh or blocker batch starts with zero counts across the scissor. */
    gl_StencilMask(0x7f);
    gl_UseProgram(program);gl_Enable(GL_DEPTH_TEST);gl_Enable(GL_DEPTH_CLAMP);
    /* Equal quantized depth is outside a blocker; counting it as
     * inside would erase the receiver's own distant shadow. */
    gl_DepthFunc(subtract?GL_LESS:GL_LEQUAL);gl_StencilFunc(GL_ALWAYS,0,0xff);
    gl_StencilOpSeparate(GL_FRONT,GL_KEEP,GL_DECR_WRAP,GL_KEEP);
    gl_StencilOpSeparate(GL_BACK,GL_KEEP,GL_INCR_WRAP,GL_KEEP);
}
static void stencil_fold_state(GLuint program,int subtract){
    gl_Disable(GL_DEPTH_CLAMP);gl_Disable(GL_DEPTH_TEST);gl_UseProgram(program);
    gl_StencilMask(0xff);gl_StencilFunc(GL_NOTEQUAL,0x80,0x7f);
    gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,subtract?GL_ZERO:GL_REPLACE);
}
/* Mesh rounds hold 127 triangles and blocker rounds 63: height clipping can
 * create two prisms from one blocker. */
static size_t stencil_rounds(size_t triangles,size_t size){return (triangles+size-1)/size;}
static size_t stencil_round_count(size_t triangles,size_t size,size_t round){
    size_t first=round*size;return triangles<=first?0:triangles-first<size?triangles-first:size;
}
/* On a horizontal receiver all contributing samples lie inside the projected
 * caster footprint. A whole floor triangle can span the entire viewport.
 * Bound the shader projection in camera coordinates before perspective divide.
 * The world-space and camera-space slack covers FP32 rounding in the bounded
 * OEM coordinate range; uncertain or near-plane projections keep the old box. */
static void flat_shadow_bounds(const gp_native_shadow_camera *cam,const int32_t origin[3],
    const double footprint[4],float height,float *minx,float *maxx,float *miny,float *maxy){
    double low[3]={origin[0]+footprint[0]-8,height-8.,origin[2]+footprint[2]-8};
    double high[3]={origin[0]+footprint[1]+8,height+8.,origin[2]+footprint[3]+8};
    double u0=INFINITY,u1=-INFINITY,v0=INFINITY,v1=-INFINITY;
    for(int a=0;a<3;a++)
        if(fabs(low[a])>0x800000 || fabs(high[a])>0x800000 ||
           fabs((double)cam->position[a])>0x800000)return;
    for(unsigned corner=0;corner<8;corner++){
        double q[3]={0};
        for(unsigned a=0;a<3;a++){
            double delta=((corner & (1u<<a))?high[a]:low[a])-cam->position[a];
            for(unsigned j=0;j<3;j++)q[j]+=delta*cam->matrix[a*3+j]/16384.;
        }
        if(q[2]<=32)return;
        /* Bound each numerator and denominator, including rounding of the
         * shader matrix product. The min/max ratio occurs at a box corner. */
        for(int side=-1;side<=1;side+=2){
            double z=q[2]+side*16;
            u0=fmin(u0,(q[0]-16)/z);u1=fmax(u1,(q[0]+16)/z);
            v0=fmin(v0,(q[1]-16)/z);v1=fmax(v1,(q[1]+16)/z);
        }
    }
    double sx=(double)r.info.logical_width/cam->view.width;
    double sy=(double)r.info.logical_height/cam->view.height;
    *minx=fmax(*minx,sx*(cam->view.origin_x+.5*cam->focal_x*u0)-2);
    *maxx=fmin(*maxx,sx*(cam->view.origin_x+.5*cam->focal_x*u1)+2);
    *miny=fmax(*miny,sy*(cam->view.origin_y-.5*cam->focal_y*v1)-2);
    *maxy=fmin(*maxy,sy*(cam->view.origin_y-.5*cam->focal_y*v0)+2);
}
/* Per-caster values derived exactly as one-at-a-time submission derived them:
 * the same receiver bounds, flat test, flat projection bounds, scissor and
 * uniform conversions. Returns 0 for a caster that draws nothing. */
static int stencil_job_prepare(const gp_native_shadow_camera *camera,const gp_shadow_stencil_caster *c,
    const gp_shadow_stencil_receiver *receivers,stencil_job *job){
    const gp_shadow_stencil_receiver *own=receivers+c->first;
    float minx=r.info.logical_width,maxx=0,miny=r.info.logical_height,maxy=0;
    float min_height=INFINITY,max_height=-INFINITY;
    for(size_t i=0;i<c->count;i++)for(unsigned j=0;j<3;j++){
        const float y=own[i].v[j].world[1];
        if(y<min_height)min_height=y;
        if(y>max_height)max_height=y;
        const float *p=own[i].v[j].screen;
        if(p[0]<minx)minx=p[0];
        if(p[0]>maxx)maxx=p[0];
        if(p[1]<miny)miny=p[1];
        if(p[1]>maxy)maxy=p[1];
    }
    if(min_height==max_height){
        flat_shadow_bounds(camera,c->origin,c->footprint,min_height,&minx,&maxx,&miny,&maxy);
        if(minx>maxx || miny>maxy)return 0;
    }
    float sx=(float)r.info.width/r.info.logical_width,sy=(float)r.info.height/r.info.logical_height;
    int margin=stencil.feather?stencil.radius:0;
    job->x0=(int)fmaxf(0,floorf(minx*sx)-margin);job->x1=(int)fminf(r.info.width,ceilf(maxx*sx)+margin);
    job->y0=(int)fmaxf(0,floorf(miny*sy)-margin);job->y1=(int)fminf(r.info.height,ceilf(maxy*sy)+margin);
    if(job->x1<=job->x0||job->y1<=job->y0)return 0;
    job->flat=min_height==max_height;job->blockers=max_height-min_height>1.f;
    for(unsigned i=0;i<9;i++)job->basis[i]=(float)(c->basis[i]*(c->scale/256.)/16384.);
    for(unsigned i=0;i<3;i++)job->origin[i]=c->origin[i];
    job->ceiling=job->flat?min_height:(float)c->ceiling;
    job->triangles=c->source->nt;job->first=(GLint)(c->first*3);job->count=c->count;job->opacity=c->opacity;
    return 1;
}
static void stencil_scissor(const stencil_job *j){
    gl_Scissor(r.info.x+j->x0,r.info.drawable_height-r.info.y-j->y1,j->x1-j->x0,j->y1-j->y0);
}
static void stencil_bounds(GLint location,const stencil_job *j){
    gl_Uniform4f(location,r.info.x+j->x0,r.info.drawable_height-r.info.y-j->y1,r.info.x+j->x1,r.info.drawable_height-r.info.y-j->y0);
}
static void stencil_receiver_attributes(void){
    gl_BindBuffer(GL_ARRAY_BUFFER,stencil.receivers);
    gl_VertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(gp_shadow_stencil_vertex),NULL);
    gl_EnableVertexAttribArray(1);
    gl_VertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(gp_shadow_stencil_vertex),(void*)offsetof(gp_shadow_stencil_vertex,screen));
}
static void stencil_caster_mesh(const stencil_uniforms *u,const stencil_job *j){
    gl_UniformMatrix3fv(u->basis,1,GL_FALSE,j->basis);
    gl_Uniform3f(u->origin,j->origin[0],j->origin[1],j->origin[2]);
    gl_Uniform1f(u->ceiling,j->ceiling);
    gl_BindBuffer(GL_ARRAY_BUFFER,j->buffer);
    gl_VertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),NULL);
}
/* Resolve each caster's coverage and filter it, one phase for the group. */
static void stencil_resolve(const target *scene,const stencil_job *group,size_t n){
    if(scene->samples){
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,stencil.mask_fbo);gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,stencil.resolve_fbo);
        /* A blit writes only its destination rectangle, here the scissor. */
        for(size_t i=0;i<n;i++){
            const stencil_job *j=group+i;stencil_scissor(j);
            int left=r.info.x+j->x0,right=r.info.x+j->x1,bottom=r.info.drawable_height-r.info.y-j->y1,top=r.info.drawable_height-r.info.y-j->y0;
            gl_BlitFramebuffer(left,bottom,right,top,left,bottom,right,top,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        }
    }
    gl_ActiveTexture(GL_TEXTURE1);gl_BindTexture(GL_TEXTURE_2D,stencil.mask_texture);
    if(stencil.separable){
        gl_BindFramebuffer(GL_FRAMEBUFFER,stencil.blur_fbo);
        gl_Disable(GL_DEPTH_TEST);gl_Disable(GL_STENCIL_TEST);
        gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        gl_UseProgram(stencil.blur_program);
        for(size_t i=0;i<n;i++){
            const stencil_job *j=group+i;stencil_scissor(j);stencil_bounds(stencil.blur_bounds,j);
            gl_DrawArrays(GL_TRIANGLES,0,3);r.info.draw_calls++;
        }
        gl_BindTexture(GL_TEXTURE_2D,stencil.blur_texture);
        gl_Enable(GL_STENCIL_TEST);
    }
    gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);gl_ActiveTexture(GL_TEXTURE0);
}
/* Replay each caster's own receivers at their original depth. */
static void stencil_composite_state(GLuint program){
    gl_UseProgram(program);stencil_receiver_attributes();
    gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);gl_Enable(GL_DEPTH_TEST);gl_DepthFunc(GL_EQUAL);
    gl_Enable(GL_BLEND);gl_BlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    gl_StencilMask(0x80);gl_StencilFunc(GL_EQUAL,0x80,0x80);
    gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_ZERO);
}
/* A group's scissor rectangles are pairwise disjoint, and every operation of
 * a caster (clears, coverage, blockers, mask copy, resolve, filter, composite)
 * reads and writes only inside its own rectangle. Running each phase for the
 * whole group therefore produces exactly the per-caster results, while the
 * mask, filter and scene framebuffers are each bound once per group.
 * Since 10 December 2026 each phase also sets its program and fixed-function
 * state once: only the scissor, the caster's own values and its draws remain
 * per caster. A caster's own operations keep their order, which is all its
 * stencil counts depend on; mesh and blocker rounds run in lockstep. */
static void stencil_group(const target *scene,const stencil_job *group,size_t n){
    size_t flats=0,mesh_rounds=0,blocker_rounds=0;
    for(size_t i=0;i<n;i++){
        const stencil_job *j=group+i;size_t m;
        if(j->flat){flats++;continue;}
        if((m=stencil_rounds(j->triangles,127))>mesh_rounds)mesh_rounds=m;
        if(j->blockers&&(m=stencil_rounds(j->count,63))>blocker_rounds)blocker_rounds=m;
    }
    if(stencil.feather)gl_BindFramebuffer(GL_FRAMEBUFFER,stencil.mask_fbo);
    gl_Disable(GL_BLEND);gl_StencilMask(0xff);
    /* The mask framebuffer shares the scene's depth/stencil attachment. */
    if(stencil.feather)gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    for(size_t i=0;i<n;i++){
        stencil_scissor(group+i);
        gl_Clear(stencil.feather?GL_STENCIL_BUFFER_BIT|GL_COLOR_BUFFER_BIT:GL_STENCIL_BUFFER_BIT);
    }
    gl_ColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    gl_DisableVertexAttribArray(1);
    if(flats){
        /* Exact horizontal receivers need only a projected coverage mask. This
         * mathematically identical specialization avoids all volume/count
         * passes. Flat coverage writes its GPU mask in the same draw that sets
         * the shared stencil bit. Final receiver replay still enforces ownership. */
        gl_UseProgram(stencil.flat);
        gl_Disable(GL_DEPTH_TEST);gl_StencilMask(0x80);gl_StencilFunc(GL_ALWAYS,0x80,0x80);
        gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_REPLACE);
        if(stencil.feather)gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        for(size_t i=0;i<n;i++){
            const stencil_job *j=group+i;if(!j->flat)continue;
            stencil_scissor(j);stencil_caster_mesh(&stencil.uniforms[1],j);
            gl_DrawArrays(GL_TRIANGLES,0,(GLsizei)(j->triangles*3));r.info.draw_calls++;
        }
        if(stencil.feather)gl_ColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    }
    const stencil_uniforms *u=&stencil.uniforms[0];
    if(mesh_rounds){gl_UseProgram(stencil.volume);gl_Uniform1i(u->mode,0);}
    for(size_t round=0;round<mesh_rounds;round++){
        stencil_count_state(stencil.volume,0);
        for(size_t i=0;i<n;i++){
            const stencil_job *j=group+i;size_t count=stencil_round_count(j->triangles,127,round);
            if(j->flat||!count)continue;
            stencil_scissor(j);stencil_caster_mesh(u,j);
            gl_DrawArrays(GL_TRIANGLES,(GLint)(round*127*3),(GLsizei)(count*3));
        }
        stencil_fold_state(stencil.fold,0);
        for(size_t i=0;i<n;i++){
            const stencil_job *j=group+i;
            if(j->flat||!stencil_round_count(j->triangles,127,round))continue;
            stencil_scissor(j);gl_DrawArrays(GL_TRIANGLES,0,3);r.info.draw_calls+=2;
        }
    }
    if(blocker_rounds){stencil_receiver_attributes();gl_UseProgram(stencil.volume);gl_Uniform1i(u->mode,1);}
    for(size_t round=0;round<blocker_rounds;round++){
        stencil_count_state(stencil.volume,1);
        for(size_t i=0;i<n;i++){
            const stencil_job *j=group+i;size_t count=stencil_round_count(j->count,63,round);
            if(j->flat||!j->blockers||!count)continue;
            stencil_scissor(j);gl_Uniform1f(u->ceiling,j->ceiling);
            gl_DrawArrays(GL_TRIANGLES,j->first+(GLint)(round*63*3),(GLsizei)(count*3));
        }
        stencil_fold_state(stencil.fold,1);
        for(size_t i=0;i<n;i++){
            const stencil_job *j=group+i;
            if(j->flat||!j->blockers||!stencil_round_count(j->count,63,round))continue;
            stencil_scissor(j);gl_DrawArrays(GL_TRIANGLES,0,3);r.info.draw_calls+=2;
        }
    }
    if(stencil.feather&&flats<n){
        /* Copy the finished stencil union, not each source triangle, so
         * internal seams cannot become feather edges. Ownership and exact
         * receiver depth remain enforced by the final colour replay. */
        gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        gl_UseProgram(stencil.mask_program);gl_Disable(GL_DEPTH_TEST);
        gl_StencilMask(0);gl_StencilFunc(GL_EQUAL,0x80,0x80);
        gl_StencilOpSeparate(GL_FRONT_AND_BACK,GL_KEEP,GL_KEEP,GL_KEEP);
        for(size_t i=0;i<n;i++){
            const stencil_job *j=group+i;if(j->flat)continue;
            stencil_scissor(j);gl_DrawArrays(GL_TRIANGLES,0,3);r.info.draw_calls++;
        }
        gl_ColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    }
    if(stencil.feather)stencil_resolve(scene,group,n);
    stencil_composite_state(stencil.composite);
    for(size_t i=0;i<n;i++){
        const stencil_job *j=group+i;stencil_scissor(j);
        if(stencil.feather)stencil_bounds(stencil.mask_bounds,j);
        gl_Uniform4f(stencil.tone,0,0,0,j->opacity/255.f);
        gl_DrawArrays(GL_TRIANGLES,j->first,(GLsizei)(j->count*3));r.info.draw_calls++;
    }
}
static int stencil_disjoint(const stencil_job *a,const stencil_job *b){
    return a->x1<=b->x0||b->x1<=a->x0||a->y1<=b->y0||b->y1<=a->y0;
}
int gp_render_shadow_stencil(const gp_native_shadow_camera *camera,const gp_shadow_stencil_caster *casters,size_t n,
    const gp_shadow_stencil_receiver *receivers,size_t total){
    size_t live=0;
    for(size_t i=0;i<n;i++)if(casters&&casters[i].count&&casters[i].opacity)live++;
    if(!live)return 1;
    if(!owner()||!r.frame_open||!camera||!receivers)return fail("Invalid stencil submission");
    for(size_t i=0;i<n;i++){
        const gp_shadow_stencil_caster *c=casters+i;
        if(c->count&&c->opacity&&(!c->source||c->count>32768||c->opacity>255||
           c->first>total||c->count>total-c->first))return fail("Invalid stencil submission");
    }
    if(!flush_draws()||!stencil_open())return 0;
    if(stencil.job_capacity<live){
        stencil_job *p=realloc(stencil.jobs,live*sizeof *p);
        if(!p)return fail("Stencil batch allocation failed");
        stencil.jobs=p;
        p=realloc(stencil.ordered,live*sizeof *p);
        if(!p)return fail("Stencil batch allocation failed");
        stencil.ordered=p;stencil.job_capacity=live;
    }
    size_t jobs=0;
    for(size_t i=0;i<n;i++){
        const gp_shadow_stencil_caster *c=casters+i;
        if(!c->count||!c->opacity)continue;
        GLuint buffer=stencil_mesh(c->source);if(!buffer)return 0;
        if(stencil_job_prepare(camera,c,receivers,stencil.jobs+jobs))stencil.jobs[jobs++].buffer=buffer;
    }
    if(!jobs){gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);return check_gl("stencil shadow sources");}
    const target *scene=r.info.samples?&r.multisample:&r.resolved;
    if(stencil.feather&&!stencil_prepare_mask(scene))return 0;
    /* One upload of every receiver in the batch; each caster draws its range. */
    gl_BindBuffer(GL_ARRAY_BUFFER,stencil.receivers);
    gl_BufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(total*sizeof *receivers),receivers,GL_STREAM_DRAW);
    /* Camera, projection and depth are shared by every caster in the batch. */
    float c[9];for(unsigned i=0;i<9;i++)c[i]=camera->matrix[i]/16384.f;
    const gp_engine_view *v=&camera->view;
    double d=v->far_depth/(v->far_depth-v->near_depth);
    for(unsigned i=0;i<2;i++){
        const stencil_uniforms *u=&stencil.uniforms[i];gl_UseProgram(i?stencil.flat:stencil.volume);
        gl_UniformMatrix3fv(u->camera,1,GL_FALSE,c);
        gl_Uniform3f(u->eye,camera->position[0],camera->position[1],camera->position[2]);
        gl_Uniform4f(u->projection,(float)camera->focal_x/v->width,
            (float)camera->focal_y/v->height,2.f*v->origin_x/v->width-1.f,1.f-2.f*v->origin_y/v->height);
        gl_Uniform2f(u->depth,(float)(2*d-1),(float)(-32*d*v->near_depth));
        if(!i)gl_Uniform2f(stencil.receiver_size,r.info.logical_width,r.info.logical_height);
    }
    gl_UseProgram(stencil.composite);
    gl_Uniform1i(stencil.feather_uniform,stencil.feather);
    gl_Uniform2f(stencil.logical_size,r.info.logical_width,r.info.logical_height);
    const GLenum colour_only=GL_COLOR_ATTACHMENT0;gl_DrawBuffers(1,&colour_only);
    gl_Enable(GL_SCISSOR_TEST);gl_Enable(GL_STENCIL_TEST);gl_ClearStencil(0);
    if(stencil.feather)gl_ClearColor(0,0,0,0);
    gl_DepthMask(GL_FALSE);gl_Disable(GL_CULL_FACE);gl_Disable(GL_POLYGON_OFFSET_FILL);
    gl_BindVertexArray(stencil.vao);gl_EnableVertexAttribArray(0);
    /* Each caster joins the first group after the groups of every earlier
     * caster whose rectangle overlaps its own. Overlapping casters therefore
     * draw in submission order, and the casters of one group are pairwise
     * disjoint. Within a group, casters keep submission order. */
    size_t groups=0;
    for(size_t i=0;i<jobs;i++){
        stencil_job *j=stencil.jobs+i;j->level=stencil.grouping?0:(unsigned)i;
        if(stencil.grouping)for(size_t k=0;k<i;k++){
            const stencil_job *earlier=stencil.jobs+k;
            if(earlier->level>=j->level&&!stencil_disjoint(earlier,j))j->level=earlier->level+1;
        }
        if(j->level>=groups)groups=j->level+1;
    }
    for(size_t level=0,placed=0;level<groups;level++){
        size_t start=placed;
        for(size_t i=0;i<jobs;i++)if(stencil.jobs[i].level==level)stencil.ordered[placed++]=stencil.jobs[i];
        stencil_group(scene,stencil.ordered+start,placed-start);
    }
    r.info.shadow_casters+=jobs;r.info.shadow_groups+=groups;r.info.shadow_batches++;
    /* Leave the scissor box where one-caster-at-a-time drawing left it: the
     * last submitted caster's rectangle. Groups may finish with another. */
    stencil_scissor(stencil.jobs+jobs-1);
    gl_Disable(GL_STENCIL_TEST);gl_Disable(GL_SCISSOR_TEST);gl_Disable(GL_DEPTH_CLAMP);
    gl_StencilMask(0xff);gl_DepthFunc(GL_LEQUAL);gl_DepthMask(GL_TRUE);
    gl_UseProgram(r.program);gl_BindVertexArray(r.vao);gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);
    return check_gl("stencil shadows");
}
