#include "../../../shared/opengl_version.h"
/* OpenGL 1.4 baseline with optional GLSL 1.10 haze/HUD on GL 2.0+.
 * No FBO, VAO or VBO dependency.
 * Reuses the validated engine packets, texture registry and adjacent batching.
 * See docs/LEGACY-HARDWARE.md. */
static int legacy_mode,legacy_glsl,legacy_effects,legacy_hud,requested_version;
/* Cockpit shadows need a stencil buffer (docs/SHADOWS.md#cockpit-shadows). */
static int legacy_stencil_requested,legacy_stencil_bits;
/* Atmospheric haze and the radial fade need about 320 native fragment
 * instructions (R500, Mesa 22.3). Drivers link longer programs and substitute
 * a dummy shader without reporting it, so the native limit decides. */
#define GP_FULL_SHADER_ALU 512
static int legacy_full_shaders;
static GLuint legacy_hud_program,legacy_bound_program;static int legacy_hud_cached;
/* The scene program owns these uniforms across consecutive legacy packets. */
static int legacy_scene_bound,legacy_material_valid;
static float legacy_visibility;
static uint8_t legacy_fog[3];
static void (*version_reporter)(const char*);
void gp_render_version_reporter(void (*report)(const char*)){version_reporter=report;}
static void version_report(const char *actual,const char *vendor,const char *gpu){
    char text[640],request[16];
    if(requested_version)snprintf(request,sizeof request,"%d.%d",requested_version/10,requested_version%10);
    else snprintf(request,sizeof request,"auto");
    int major=0,minor=0;sscanf(actual,"%d.%d",&major,&minor);
    int effective=major*10+minor;if(requested_version && effective>requested_version)effective=requested_version;
    char level[24];if(effective)snprintf(level,sizeof level,"%d.%d",effective/10,effective%10);else snprintf(level,sizeof level,"not-created");
    snprintf(text,sizeof text,"renderer=%s OpenGLVersion=%s actual=%s feature_level=%s support_tier=%s",legacy_mode?"legacy":"opengl",request,actual,level,effective?gp_gl_tier_name(legacy_mode && effective>=32?21:effective):"not-created");
    size_t used=strlen(text);
    SDL_version sdl;SDL_GetVersion(&sdl);
    const char *video=SDL_GetCurrentVideoDriver(),*audio=SDL_GetCurrentAudioDriver();
    snprintf(text+used,sizeof text-used," gpu_vendor=%s gpu_renderer=%s SDL=%u.%u.%u video=%s audio=%s",
             vendor?vendor:"unknown",gpu?gpu:"unknown",sdl.major,sdl.minor,sdl.patch,
             video?video:"uninitialized",audio?audio:"uninitialized");
    if(version_reporter)version_reporter(text);
    fprintf(stderr,"[graphics-context] %s\n",text);
}
void gp_render_version_configure(int version){requested_version=version;version_report("not-created",NULL,NULL);}
void gp_render_legacy_effects_configure(int enabled){legacy_effects=!!enabled;}
void gp_render_legacy_stencil_configure(int enabled){legacy_stencil_requested=!!enabled;}
int gp_render_legacy_effects_available(void){return legacy_mode&&legacy_glsl&&legacy_full_shaders&&legacy_effects;}
int gp_render_is_legacy(void){return legacy_mode;}
void gp_render_legacy_configure(int enabled){legacy_mode=!!enabled;}
#define LEGACY_FUNCTIONS(X) \
 X(void,Begin,(GLenum)) X(void,End,(void)) X(void,Vertex4f,(GLfloat,GLfloat,GLfloat,GLfloat)) \
 X(void,Color4ubv,(const GLubyte *)) X(void,TexCoord4f,(GLfloat,GLfloat,GLfloat,GLfloat)) \
 X(void,MatrixMode,(GLenum)) X(void,LoadIdentity,(void)) X(void,TexEnvi,(GLenum,GLenum,GLint)) \
 X(void,AlphaFunc,(GLenum,GLclampf)) X(void,Fogi,(GLenum,GLint)) X(void,Fogf,(GLenum,GLfloat)) \
 X(void,Fogfv,(GLenum,const GLfloat *)) X(void,FogCoordf,(GLfloat)) X(void,ShadeModel,(GLenum)) \
 X(void,StencilOp,(GLenum,GLenum,GLenum))
#define DECLARE(result,name,args) static result (APIENTRY *legacy_##name) args;
LEGACY_FUNCTIONS(DECLARE)
#undef DECLARE
/* Bounded staging retains triangle/line order and every original float operation.
 * Client arrays and 16-bit range drawing are core before the GL 1.4 minimum. */
enum { LEGACY_ARRAY_VERTICES=4092 }; /* divisible by both 2 and 3 */
typedef struct { GLfloat position[4],uv[4];GLubyte colour[4]; } legacy_array_vertex;
static legacy_array_vertex *legacy_array;
static GLushort legacy_indices[LEGACY_ARRAY_VERTICES];
#define LEGACY_ARRAY_FUNCTIONS(X) \
 X(void,EnableClientState,(GLenum)) \
 X(void,VertexPointer,(GLint,GLenum,GLsizei,const void *)) \
 X(void,TexCoordPointer,(GLint,GLenum,GLsizei,const void *)) \
 X(void,ColorPointer,(GLint,GLenum,GLsizei,const void *)) \
 X(void,DrawRangeElements,(GLenum,GLuint,GLuint,GLsizei,GLenum,const void *))
#define DECLARE(result,name,args) static result (APIENTRY *legacy_##name) args;
LEGACY_ARRAY_FUNCTIONS(DECLARE)
#undef DECLARE
static void legacy_arrays_open(void){
    int available=1;
#define LOAD(result,name,args) do { *(void **)(&legacy_##name)=SDL_GL_GetProcAddress("gl" #name);if(!legacy_##name)available=0; } while(0);
    LEGACY_ARRAY_FUNCTIONS(LOAD)
#undef LOAD
    /* Bounded indexed client arrays are the default on every driver: faster on
     * NVIDIA (28 November), on the T43's Radeon X300 under r300 and on current
     * llvmpipe (5 December, docs/T43-BENCHMARK.md). Immediate mode remains the
     * fallback when an entry point or the staging allocation is missing.
     * GP_LEGACY_SUBMISSION=immediate|indexed overrides the default for a
     * matched comparison or to work around a driver fault; auto or unset
     * keeps it (docs/LEGACY-SUBMISSION-20261128.md). */
    int indexed=1;
    const char *reason="default",*choice=getenv("GP_LEGACY_SUBMISSION");
    if(choice&&*choice&&strcmp(choice,"auto")){
        if(!strcmp(choice,"indexed")){indexed=1;reason="GP_LEGACY_SUBMISSION";}
        else if(!strcmp(choice,"immediate")){indexed=0;reason="GP_LEGACY_SUBMISSION";}
        else fprintf(stderr,"[native-render] GP_LEGACY_SUBMISSION accepts auto, immediate or indexed; using the default\n");
    }
    if(indexed && !available)reason="indexed entry points unavailable";
    if(available && indexed)legacy_array=malloc(LEGACY_ARRAY_VERTICES*sizeof *legacy_array);
    if(indexed && available && !legacy_array)reason="staging allocation failed";
    if(legacy_array){
        for(unsigned i=0;i<LEGACY_ARRAY_VERTICES;i++)legacy_indices[i]=(GLushort)i;
        legacy_VertexPointer(4,GL_FLOAT,sizeof *legacy_array,legacy_array[0].position);
        legacy_TexCoordPointer(4,GL_FLOAT,sizeof *legacy_array,legacy_array[0].uv);
        legacy_ColorPointer(4,GL_UNSIGNED_BYTE,sizeof *legacy_array,legacy_array[0].colour);
        legacy_EnableClientState(GL_VERTEX_ARRAY);legacy_EnableClientState(GL_TEXTURE_COORD_ARRAY);legacy_EnableClientState(GL_COLOR_ARRAY);
    }
    fprintf(stderr,"[native-render] Legacy submission: %s (%s; %s, %s)\n",legacy_array?"bounded indexed client arrays":"immediate mode",
            reason,r.info.vendor,r.info.renderer);
}
/* Redundant state filter for the compatibility renderer (docs/LEGACY-HARDWARE.md#state-filter).
 * legacy_draw sends its whole material before every packet: about a dozen
 * calls, most of which repeat the previous packet's state. Every enable,
 * 2D texture binding, depth, blend and polygon-offset change made in this
 * renderer goes through the gl_ pointers below, so wrapping them tracks the
 * context's state exactly. A call that would leave the state as it already is
 * returns before the driver; OpenGL defines such calls as having no effect, so
 * pictures are unchanged. Unknown state (after opening, or for a texture unit
 * other than 0) always passes through. GP_LEGACY_STATE_FILTER=0 disables it. */
enum { FILTER_UNITS=8 };
static struct {
    void (APIENTRY *Enable)(GLenum);void (APIENTRY *Disable)(GLenum);
    void (APIENTRY *BindTexture)(GLenum,GLuint);void (APIENTRY *ActiveTexture)(GLenum);
    void (APIENTRY *DeleteTextures)(GLsizei,const GLuint *);
    void (APIENTRY *DepthMask)(GLboolean);void (APIENTRY *DepthFunc)(GLenum);
    void (APIENTRY *BlendFunc)(GLenum,GLenum);void (APIENTRY *PolygonOffset)(GLfloat,GLfloat);
    unsigned known,on,bound_known;GLuint bound[FILTER_UNITS];GLenum unit;
    int mask_known,func_known,blend_known,offset_known;
    GLboolean mask;GLenum func,source,destination;GLfloat factor,units;
} filter;
static int filter_cap(GLenum cap){
    switch(cap){
    case GL_DEPTH_TEST:return 0;case GL_BLEND:return 1;case GL_ALPHA_TEST:return 2;
    case GL_POLYGON_OFFSET_FILL:return 3;case GL_FOG:return 4;
    case GL_TEXTURE_2D:return filter.unit==GL_TEXTURE0?5:-1; /* per unit; track unit 0 only */
    default:return -1;
    }
}
static void APIENTRY filter_Enable(GLenum cap){
    int i=filter_cap(cap);
    if(i>=0&&(filter.known>>i&1u)&&(filter.on>>i&1u))return;
    filter.Enable(cap);if(i>=0){filter.known|=1u<<i;filter.on|=1u<<i;}
}
static void APIENTRY filter_Disable(GLenum cap){
    int i=filter_cap(cap);
    if(i>=0&&(filter.known>>i&1u)&&!(filter.on>>i&1u))return;
    filter.Disable(cap);if(i>=0){filter.known|=1u<<i;filter.on&=~(1u<<i);}
}
static void APIENTRY filter_ActiveTexture(GLenum unit){filter.ActiveTexture(unit);filter.unit=unit;}
static void APIENTRY filter_BindTexture(GLenum target,GLuint object){
    unsigned u=(unsigned)(filter.unit-GL_TEXTURE0);
    if(target!=GL_TEXTURE_2D||u>=FILTER_UNITS){filter.BindTexture(target,object);return;}
    if((filter.bound_known>>u&1u)&&filter.bound[u]==object)return;
    filter.BindTexture(target,object);filter.bound[u]=object;filter.bound_known|=1u<<u;
}
static void APIENTRY filter_DeleteTextures(GLsizei count,const GLuint *objects){
    filter.DeleteTextures(count,objects);
    /* Deleting a bound texture reverts that unit's binding to 0. */
    for(GLsizei i=0;i<count;i++)for(unsigned u=0;u<FILTER_UNITS;u++)
        if((filter.bound_known>>u&1u)&&filter.bound[u]==objects[i])filter.bound[u]=0;
}
static void APIENTRY filter_DepthMask(GLboolean flag){
    if(filter.mask_known&&filter.mask==flag)return;
    filter.DepthMask(flag);filter.mask=flag;filter.mask_known=1;
}
static void APIENTRY filter_DepthFunc(GLenum func){
    if(filter.func_known&&filter.func==func)return;
    filter.DepthFunc(func);filter.func=func;filter.func_known=1;
}
static void APIENTRY filter_BlendFunc(GLenum source,GLenum destination){
    if(filter.blend_known&&filter.source==source&&filter.destination==destination)return;
    filter.BlendFunc(source,destination);filter.source=source;filter.destination=destination;filter.blend_known=1;
}
static void APIENTRY filter_PolygonOffset(GLfloat factor,GLfloat units){
    if(filter.offset_known&&filter.factor==factor&&filter.units==units)return;
    filter.PolygonOffset(factor,units);filter.factor=factor;filter.units=units;filter.offset_known=1;
}
/* After the shared table is loaded for a new context: nothing is known yet. */
static int filter_installed,filter_unit_wrapped;
static void legacy_state_filter_rewrap(void){
    if(!filter_installed)return;
#define WRAP(name) do { filter.name=gl_##name;gl_##name=filter_##name; } while(0)
    WRAP(Enable);WRAP(Disable);WRAP(BindTexture);WRAP(DeleteTextures);
    WRAP(DepthMask);WRAP(DepthFunc);WRAP(BlendFunc);WRAP(PolygonOffset);
    if(filter_unit_wrapped)WRAP(ActiveTexture);
#undef WRAP
}
/* The render thread (render_queue.inc) changes the pointers underneath the
 * filter: unwrap, switch, rewrap. What the filter knows of the context's
 * state stays true, because the same calls reach the same context. */
static void legacy_state_filter_unwrap(void){
    if(!filter_installed)return;
#define UNWRAP(name) gl_##name=filter.name
    UNWRAP(Enable);UNWRAP(Disable);UNWRAP(BindTexture);UNWRAP(DeleteTextures);
    UNWRAP(DepthMask);UNWRAP(DepthFunc);UNWRAP(BlendFunc);UNWRAP(PolygonOffset);
    if(filter_unit_wrapped)UNWRAP(ActiveTexture);
#undef UNWRAP
}
static void legacy_state_filter_install(void){
    memset(&filter,0,sizeof filter);filter.unit=GL_TEXTURE0;filter_installed=filter_unit_wrapped=0;
    const char *option=getenv("GP_LEGACY_STATE_FILTER");
    if(option&&!strcmp(option,"0")){fprintf(stderr,"[native-render] Legacy state filter: off (GP_LEGACY_STATE_FILTER=0)\n");return;}
    filter_installed=1;filter_unit_wrapped=gl_ActiveTexture!=NULL;
    legacy_state_filter_rewrap();
}
static int legacy_open(void){
#define LOAD(result,name,args) do { *(void **)(&legacy_##name)=SDL_GL_GetProcAddress("gl" #name);if(!legacy_##name)return fail("Legacy GL function missing: gl" #name); } while(0);
    LEGACY_FUNCTIONS(LOAD)
#undef LOAD
    /* Only this subset of the shared function table is used by this path. */
#define REQUIRE(name) if(!gl_##name)return fail("Legacy GL function missing: gl" #name)
    REQUIRE(GetString);REQUIRE(GetIntegerv);REQUIRE(GetError);REQUIRE(GenTextures);
    REQUIRE(BindTexture);REQUIRE(TexImage2D);REQUIRE(TexSubImage2D);REQUIRE(TexParameteri);
    REQUIRE(DeleteTextures);REQUIRE(PixelStorei);REQUIRE(ReadPixels);REQUIRE(ReadBuffer);
    REQUIRE(Enable);REQUIRE(Disable);REQUIRE(DepthMask);REQUIRE(DepthFunc);REQUIRE(PolygonOffset);
    REQUIRE(BlendFunc);REQUIRE(Viewport);REQUIRE(ClearColor);REQUIRE(ClearDepth);REQUIRE(Clear);
#undef REQUIRE
    legacy_state_filter_install();
    while(gl_GetError()!=GL_NO_ERROR){} /* SDL may probe newer version enums. */
    snprintf(r.info.vendor,sizeof r.info.vendor,"%s",gl_GetString(GL_VENDOR));
    snprintf(r.info.renderer,sizeof r.info.renderer,"%s",gl_GetString(GL_RENDERER));
    snprintf(r.info.version,sizeof r.info.version,"%s",gl_GetString(GL_VERSION));
    int major=0,minor=0;sscanf(r.info.version,"%d.%d",&major,&minor);
    if(major<1||(major==1&&minor<4))return fail("Legacy renderer needs OpenGL 1.4");
    if(major>=3){
        GLint flags=0;gl_GetIntegerv(GL_CONTEXT_FLAGS,&flags);
        if(flags&GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT)return fail("Legacy renderer needs deprecated compatibility functions; received a forward-compatible context");
        if(major>3 || minor>=2){
            GLint profile=0;gl_GetIntegerv(GL_CONTEXT_PROFILE_MASK,&profile);
            if(!(profile&GL_CONTEXT_COMPATIBILITY_PROFILE_BIT))return fail("Legacy renderer requires a compatibility context; select OpenGLVersion=auto, 3.0 or 3.2+ on this driver");
        }else if(minor==1 && !SDL_GL_ExtensionSupported("GL_ARB_compatibility"))return fail("OpenGL 3.1 requires GL_ARB_compatibility for the legacy renderer; select auto, 3.0 or 3.2+");
    }
    legacy_glsl=major>=2 && (!requested_version || requested_version>=20);
    legacy_full_shaders=0;
    if(legacy_glsl){
        GLint alu=0;
        if(SDL_GL_ExtensionSupported("GL_ARB_fragment_program")){
            void (APIENTRY *program_iv)(GLenum,GLenum,GLint *)=NULL;
            *(void **)(&program_iv)=SDL_GL_GetProcAddress("glGetProgramivARB");
            if(program_iv)program_iv(0x8804 /* GL_FRAGMENT_PROGRAM_ARB */,0x880E /* native ALU instructions */,&alu);
            while(gl_GetError()!=GL_NO_ERROR){}
        }
        legacy_full_shaders=alu<=0||alu>=GP_FULL_SHADER_ALU; /* 0: not reported */
        fprintf(stderr,"[native-render] Fragment shader limit: %d native ALU instructions; atmospheric haze and radial fade %s\n",
            alu,legacy_full_shaders?"available":"unavailable (needs 512)");
        if(legacy_effects&&!legacy_full_shaders)fprintf(stderr,"[native-render] Using original haze/depth fade\n");
    }
    if(legacy_effects&&!legacy_glsl)fprintf(stderr,"[native-render] Atmospheric haze/radial fade unavailable: OpenGL 2.0 required; using original haze/depth fade\n");
    r.max_anisotropy=1;r.has_anisotropy=SDL_GL_ExtensionSupported("GL_EXT_texture_filter_anisotropic");stream.enabled=0;
    if(r.has_anisotropy)gl_GetFloatv(0x84ff,&r.max_anisotropy);
    if(r.options.anisotropy>r.max_anisotropy){
        fprintf(stderr,"[native-render] Requested anisotropy unavailable; using trilinear\n");r.options.anisotropy=1;
    }
    {GLint bits=0;gl_GetIntegerv(GL_STENCIL_BITS,&bits);legacy_stencil_bits=bits>0?bits:0;}
    GLint samples=0;gl_GetIntegerv(GL_SAMPLES,&samples);r.info.samples=samples;
    if(r.options.msaa && samples!=(int)r.options.msaa)return fail("Requested legacy MSAA %u, driver supplied %d; select AA off or another supported count",r.options.msaa,samples);
    if(samples)gl_Enable(GL_MULTISAMPLE);
    if(SDL_GL_SetSwapInterval(r.options.vsync?1:0)&&r.options.vsync)
        return fail("Requested legacy V-Sync unavailable: %s",SDL_GetError());
    legacy_MatrixMode(GL_PROJECTION);legacy_LoadIdentity();
    legacy_MatrixMode(GL_MODELVIEW);legacy_LoadIdentity();
    legacy_TexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    legacy_AlphaFunc(GL_GEQUAL,.5f);legacy_ShadeModel(GL_SMOOTH);
    legacy_Fogi(GL_FOG_MODE,GL_LINEAR);legacy_Fogf(GL_FOG_START,0);legacy_Fogf(GL_FOG_END,1);
    legacy_Fogi(GL_FOG_COORDINATE_SOURCE,GL_FOG_COORDINATE);
    gl_Disable(GL_DITHER);gl_Disable(GL_CULL_FACE);
    const uint8_t white[]={255,255,255,255};if(!new_texture_name(&r.white,"legacy white fallback"))return 0;
    gl_BindTexture(GL_TEXTURE_2D,r.white);
    gl_TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,white);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    fprintf(stderr,"[native-render] Legacy fixed-function OpenGL %s; %s; direct backbuffer, optional fixed-function enhancements\n",r.info.version,r.info.renderer);
    legacy_scene_bound=legacy_material_valid=0;
    legacy_arrays_open();
    return check_gl("legacy initialization");
}
static int legacy_begin(gp_render_phase phase,int lw,int lh,const float clear[3]){
    if(!owner()||r.frame_open||lw<=0||lh<=0||!clear)return fail("Invalid legacy frame boundary");
    SDL_GL_GetDrawableSize(r.window,&r.info.drawable_width,&r.info.drawable_height);
    int w=r.info.drawable_width,h=r.info.drawable_height;
    if(w<=0||h<=0)return fail("Legacy drawable is empty");
    r.info.logical_width=lw;r.info.logical_height=lh;
    gp_render_fit_view(w,h,phase,&r.info.x,&r.info.y,&r.info.width,&r.info.height);
    gl_Disable(GL_SCISSOR_TEST);gl_DepthMask(GL_TRUE);gl_ClearDepth(1);
    gl_Viewport(0,0,w,h);gl_ClearColor(clear[0],clear[1],clear[2],1);
    gl_Clear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    gl_Viewport(r.info.x,h-r.info.y-r.info.height,r.info.width,r.info.height);
    r.frame_phase=phase;r.frame_open=1;r.ready=0;return check_gl("legacy begin");
}
static GLuint texture_object(uint32_t handle);
static int legacy_draw(GLenum primitive,const gp_render_material *m,uint32_t texture,
    const gp_render_vertex *vertices,const uint32_t *indices,size_t count,float visibility,const uint8_t fog[3]){
    if(m->depth_test){gl_Enable(GL_DEPTH_TEST);gl_DepthFunc(GL_LEQUAL);}else gl_Disable(GL_DEPTH_TEST);
    gl_DepthMask(m->depth_write?GL_TRUE:GL_FALSE);
    if(m->surface_decal){gl_Enable(GL_POLYGON_OFFSET_FILL);gl_PolygonOffset(0,-1);}else gl_Disable(GL_POLYGON_OFFSET_FILL);
    if(m->blend==GP_BLEND_OFF)gl_Disable(GL_BLEND);else{
        gl_Enable(GL_BLEND);
        if(m->blend==GP_BLEND_MODULATE2X)gl_BlendFunc(GL_DST_COLOR,GL_SRC_COLOR);
        else gl_BlendFunc(m->blend==GP_BLEND_ONE_ONE?GL_ONE:GL_SRC_ALPHA,m->blend==GP_BLEND_ALPHA?GL_ONE_MINUS_SRC_ALPHA:GL_ONE);
    }
    if(m->cutout)gl_Enable(GL_ALPHA_TEST);else gl_Disable(GL_ALPHA_TEST);
    gl_Enable(GL_TEXTURE_2D);gl_BindTexture(GL_TEXTURE_2D,texture?texture_object(texture):r.white);
    const GLfloat fog_colour[]={fog[0]/255.f,fog[1]/255.f,fog[2]/255.f,1};
    if(visibility<1){gl_Enable(GL_FOG);legacy_Fogfv(GL_FOG_COLOR,fog_colour);legacy_FogCoordf(1-visibility);}else gl_Disable(GL_FOG);
    if(!legacy_shader_draw(m,visibility,fog))return 0;
    float us=1,vs=1;
    if(texture){image *im=&r.textures[texture&65535];us=im->legacy_us;vs=im->legacy_vs;}
    const size_t group=primitive==GL_LINES?2:3;
    if(!legacy_array)legacy_Begin(primitive);
    for(size_t i=0;i<count;i++){
        const gp_render_vertex *v=&vertices[indices[i]];
        const gp_render_vertex *colour=m->flat_shading?&vertices[indices[i-i%group]]:v;
        float w=1/v->reciprocal_w;
        if(!legacy_array)legacy_Color4ubv(colour->rgba);
        /* Homogeneous texture q cancels perspective for authored affine UVs. */
        float q=m->affine_texture?w:1;
        if(legacy_array){
            const size_t slot=i%LEGACY_ARRAY_VERTICES;
            legacy_array_vertex *a=&legacy_array[slot];
            a->uv[0]=v->u*us*q;a->uv[1]=v->v*vs*q;a->uv[2]=0;a->uv[3]=q;
            a->position[0]=(v->x/r.info.logical_width*2-1)*w;
            a->position[1]=(1-v->y/r.info.logical_height*2)*w;
            a->position[2]=(v->depth*2-1)*w;a->position[3]=w;
            memcpy(a->colour,colour->rgba,4);
            if(slot+1==LEGACY_ARRAY_VERTICES || i+1==count){
                legacy_DrawRangeElements(primitive,0,(GLuint)slot,(GLsizei)(slot+1),GL_UNSIGNED_SHORT,legacy_indices);
                r.info.draw_calls++;
            }
        }else{
            legacy_TexCoord4f(v->u*us*q,v->v*vs*q,0,q);
            legacy_Vertex4f((v->x/r.info.logical_width*2-1)*w,(1-v->y/r.info.logical_height*2)*w,(v->depth*2-1)*w,w);
        }
    }
    if(!legacy_array){legacy_End();r.info.draw_calls++;}
    return check_gl("legacy draw");
}
static int legacy_texture(int width,int height,const uint8_t *pixels){
    int w=1,h=1;while(w<width)w*=2;while(h<height)h*=2;
    GLint limit=0;gl_GetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    if(w>limit||h>limit)return fail("Legacy padded texture exceeds driver limit");
    if(w==width&&h==height){gl_TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);return 1;}
    uint8_t *p=calloc((size_t)w*h,4);if(!p)return fail("Cannot pad legacy texture");
    for(int y=0;y<h;y++)for(int x=0;x<w;x++)
        memcpy(p+((size_t)y*w+x)*4,pixels+((size_t)(y<height?y:height-1)*width+(x<width?x:width-1))*4,4);
    gl_TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,p);free(p);return 1;
}
