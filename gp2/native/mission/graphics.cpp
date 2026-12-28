#include "platform/gl_proc.hpp"
#include "shutter_shader.hpp"
#define GL_GLEXT_PROTOTYPES
#include "graphics.hpp"
#include "windows_gl.hpp"
#include "crash_log.hpp"
#include "../../../shared/opengl_version.h"
#include "surface.hpp" // first route to shared/surface_shading.h (WOJ_SURFACE_MAP_LIGHT)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <stdexcept>

// Official SMAA 1x (iryoku/smaa 71c806a, MIT; the top-level shared/smaa, which
// the first game's native_smaa.c uses too): colour edge detection, blending
// weights and neighbourhood blending with the High preset.
#include "../../../shared/smaa/AreaTex.h"
#include "../../../shared/smaa/SearchTex.h"
// The string literal shared/embed-smaa.py generates from SMAA.hlsl.
static const char smaa_shader_source[] =
#include "../../../shared/smaa_shader.inc"
    ;

#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

namespace woj::mission {
using display::AntiAliasing;
using display::TextureFiltering;

Sampling sampling_for(TextureFiltering f) {
    switch(f) {
    case TextureFiltering::nearest: return {GL_NEAREST,GL_NEAREST,false,1};
    case TextureFiltering::bilinear_original: return {GL_LINEAR,GL_LINEAR,false,1};
    case TextureFiltering::bilinear_sharp: return {GL_LINEAR,GL_NEAREST,false,1};
    case TextureFiltering::trilinear: return {GL_LINEAR_MIPMAP_LINEAR,GL_NEAREST,true,1};
    case TextureFiltering::anisotropic2: return {GL_LINEAR_MIPMAP_LINEAR,GL_NEAREST,true,2};
    case TextureFiltering::anisotropic4: return {GL_LINEAR_MIPMAP_LINEAR,GL_NEAREST,true,4};
    }
    return {};
}

#ifndef GPED_QT_WGL
int set_vsync(bool on) {
    const int failed=SDL_GL_SetSwapInterval(on?1:0);
    const int interval=SDL_GL_GetSwapInterval();
    if(failed && on)
        std::fprintf(stderr,"[graphics] V-Sync: on was requested but is unavailable (%s); running with V-Sync off\n",SDL_GetError());
    else std::fprintf(stderr,"[graphics] V-Sync: %s (swap interval %d)\n",on?"on":"off",interval);
    return failed?0:interval;
}

void request_colour_depth() {
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,8);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE,8);SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE,8);SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE,8);
}

ColourDepth prepare_colour_output() {
    glDisable(GL_DITHER);
    ColourDepth c;
    SDL_GL_GetAttribute(SDL_GL_RED_SIZE,&c.red);SDL_GL_GetAttribute(SDL_GL_GREEN_SIZE,&c.green);
    SDL_GL_GetAttribute(SDL_GL_BLUE_SIZE,&c.blue);SDL_GL_GetAttribute(SDL_GL_ALPHA_SIZE,&c.alpha);
    std::fprintf(stderr,"[graphics] Colour: %d/%d/%d bits per channel%s, alpha %d; textures 8 bits per channel; dithering off\n",
                 c.red,c.green,c.blue,c.full()?" (32-bit)":" (below the 8 bits requested)",c.alpha);
    return c;
}

namespace {
bool has_extension(const char* name) {
    GLint count=0;glGetIntegerv(GL_NUM_EXTENSIONS,&count);
    auto get_stringi=reinterpret_cast<PFNGLGETSTRINGIPROC>(gp::gl_proc("glGetStringi"));
    if(get_stringi && count>0) {
        for(GLint i=0;i<count;++i)
            if(const auto* e=reinterpret_cast<const char*>(get_stringi(GL_EXTENSIONS,GLuint(i))); e && !std::strcmp(e,name))return true;
        return false;
    }
    while(glGetError()!=GL_NO_ERROR) {}
    return SDL_GL_ExtensionSupported(name);
}
}

namespace { int requested_gl_version=0; }
void select_opengl_version(int version) {
    requested_gl_version=version;
    graphics_diagnostic("renderer=opengl OpenGLVersion="+(version?std::to_string(version/10)+"."+std::to_string(version%10):"auto")+" actual=not-created feature_level=not-created");
}
void request_opengl_context() {
    const int v=requested_gl_version?requested_gl_version:14;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,v/10);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,v%10);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,v>=32?SDL_GL_CONTEXT_PROFILE_COMPATIBILITY:0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,0);
}
SDL_GLContext create_opengl_context(SDL_Window* window) {
    int w=0,h=0;SDL_GetWindowSize(window,&w,&h);
    const char* driver=SDL_GetCurrentVideoDriver();
    crash_window(std::to_string(w)+"x"+std::to_string(h)+" video="+(driver?driver:"uninitialized"));
    auto create=[&]() {
        auto context=SDL_GL_CreateContext(window);
        if(!context)throw std::runtime_error(std::string("Requested OpenGL context unavailable: ")+SDL_GetError()+"; choose OpenGLVersion=auto or a supported version");
        return context;
    };
    auto context=create();
    // A legacy (pre-profile) request can return a modern core-only context.
    // Ask that same driver version explicitly for compatibility before any
    // renderer resources exist. Keep the selected feature ceiling unchanged.
    const auto* text=reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major=0,minor=0;if(text)std::sscanf(text,"%d.%d",&major,&minor);
    if(requested_gl_version<32 && major*10+minor>=32) {
        GLint profile=0,flags=0;
        glGetIntegerv(GL_CONTEXT_PROFILE_MASK,&profile);glGetIntegerv(GL_CONTEXT_FLAGS,&flags);
        if(!(profile&GL_CONTEXT_COMPATIBILITY_PROFILE_BIT) || (flags&GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT)) {
            std::fprintf(stderr,"[graphics-context] Legacy request returned OpenGL %d.%d profile mask 0x%x flags 0x%x; retrying explicit compatibility\n",major,minor,unsigned(profile),unsigned(flags));
            SDL_GL_DeleteContext(context);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,major);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,minor);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,0);
            context=create();
        }
    }
    try {validate_opengl_context();}
    catch(...) {SDL_GL_DeleteContext(context);throw;}
    return context;
}
void validate_opengl_context() {
    const auto* v=reinterpret_cast<const char*>(glGetString(GL_VERSION));int major=0,minor=0;
    if(v)std::sscanf(v,"%d.%d",&major,&minor);
    const int actual=major*10+minor,effective=requested_gl_version?std::min(actual,requested_gl_version):actual;
    const auto* vendor=reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const auto* gpu=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const auto* video=SDL_GetCurrentVideoDriver();
    const auto* audio=SDL_GetCurrentAudioDriver();
    SDL_version sdl;SDL_GetVersion(&sdl);
    graphics_diagnostic("renderer=opengl OpenGLVersion="+(requested_gl_version?std::to_string(requested_gl_version/10)+"."+std::to_string(requested_gl_version%10):"auto")+" actual="+(v?v:"unknown")+" feature_level="+std::to_string(effective/10)+"."+std::to_string(effective%10)+" support_tier="+gp_gl_tier_name(effective)
        +" gpu_vendor="+(vendor?vendor:"unknown")+" gpu_renderer="+(gpu?gpu:"unknown")+" SDL="+std::to_string(sdl.major)+"."+std::to_string(sdl.minor)+"."+std::to_string(sdl.patch)
        +" video="+(video?video:"uninitialized")+" audio="+(audio?audio:"uninitialized"));
    if(actual<(requested_gl_version?requested_gl_version:14))throw std::runtime_error("Driver did not supply the requested OpenGL version; choose OpenGLVersion=auto or a supported version");
    if(actual>=30) {
        GLint flags=0;glGetIntegerv(GL_CONTEXT_FLAGS,&flags);
        if(flags&GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT)throw std::runtime_error("This renderer requires deprecated compatibility functions; received a forward-compatible context");
        if(actual>=32) {
            GLint profile=0;glGetIntegerv(GL_CONTEXT_PROFILE_MASK,&profile);
            if(!(profile&GL_CONTEXT_COMPATIBILITY_PROFILE_BIT))throw std::runtime_error("A compatibility context is required; select OpenGLVersion=auto, 3.0 or 3.2+ on this driver");
        } else if(actual==31 && !SDL_GL_ExtensionSupported("GL_ARB_compatibility"))throw std::runtime_error("OpenGL 3.1 requires GL_ARB_compatibility; select auto, 3.0 or 3.2+");
    }
}
GraphicsCaps query_caps() {
    GraphicsCaps c;
    while(glGetError()!=GL_NO_ERROR) {}
    if(const auto* v=reinterpret_cast<const char*>(glGetString(GL_VERSION))) {
        c.version=v;std::sscanf(v,"%d.%d",&c.major,&c.minor);
    }
    if(const auto* r=reinterpret_cast<const char*>(glGetString(GL_RENDERER)))c.renderer=r;
    int effective=c.major*10+c.minor;
    if(requested_gl_version)effective=std::min(effective,requested_gl_version);
    c.major=effective/10;c.minor=effective%10;
    if(effective==20) {
        // GLSL 1.10 is core in GL 2.0. Some drivers compile it correctly but
        // cannot report a language string at precisely this feature level.
        c.glsl_major=1;c.glsl_minor=10;
    } else if(effective>20) {
        if(const auto* s=reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION)))
            std::sscanf(s,"%d.%d",&c.glsl_major,&c.glsl_minor);
    }
    if(requested_gl_version) {
        const int glsl=std::min(c.glsl_major*100+c.glsl_minor,gp_gl_version_glsl(effective));
        c.glsl_major=glsl/100;c.glsl_minor=glsl%100;
    }
    glGetIntegerv(GL_STENCIL_BITS,&c.stencil_bits);
    c.scene_shaders=c.major>=2 && c.glsl_major*100+c.glsl_minor>=110;
    c.crisp_sampling=c.scene_shaders && c.glsl_major*100+c.glsl_minor>=130;
    // Atmospheric haze needs about 170 native fragment instructions (R500,
    // Mesa 22.3). Drivers link longer programs and substitute a dummy shader
    // without reporting it (R300/R400 allow 64), so the native limit decides
    // (docs/GRAPHICS-SETUP.md#shader-limits).
    if(c.scene_shaders && has_extension("GL_ARB_fragment_program")) {
        using ProgramIv=void (APIENTRY*)(GLenum,GLenum,GLint*);
        if(const auto program_iv=reinterpret_cast<ProgramIv>(gp::gl_proc("glGetProgramivARB")))
            program_iv(0x8804 /* GL_FRAGMENT_PROGRAM_ARB */,0x880E /* native ALU instructions */,&c.fragment_alu);
        while(glGetError()!=GL_NO_ERROR) {}
    }
    c.atmosphere_shaders=c.scene_shaders && (c.fragment_alu<=0 || c.fragment_alu>=512);
    const bool gl30=c.major>=3;
    c.framebuffers=gl30 || (!requested_gl_version && has_extension("GL_ARB_framebuffer_object"));
    c.post_processing=gl30 && c.crisp_sampling;
    c.geometry_shaders=(c.major>3 || (c.major==3 && c.minor>=2)) && (c.glsl_major>1 || (c.glsl_major==1 && c.glsl_minor>=50));
    if(c.framebuffers) {glGetIntegerv(GL_MAX_SAMPLES,&c.max_samples);}
    if(has_extension("GL_EXT_texture_filter_anisotropic") || has_extension("GL_ARB_texture_filter_anisotropic"))
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT,&c.max_anisotropy);
    while(glGetError()!=GL_NO_ERROR) {}
    return c;
}

#endif

#define WOJ_GL_FUNCTIONS(X) \
    X(PFNGLGENFRAMEBUFFERSPROC,GenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC,BindFramebuffer) \
    X(PFNGLDELETEFRAMEBUFFERSPROC,DeleteFramebuffers) X(PFNGLFRAMEBUFFERTEXTURE2DPROC,FramebufferTexture2D) \
    X(PFNGLFRAMEBUFFERRENDERBUFFERPROC,FramebufferRenderbuffer) X(PFNGLCHECKFRAMEBUFFERSTATUSPROC,CheckFramebufferStatus) \
    X(PFNGLGENRENDERBUFFERSPROC,GenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC,BindRenderbuffer) \
    X(PFNGLDELETERENDERBUFFERSPROC,DeleteRenderbuffers) X(PFNGLRENDERBUFFERSTORAGEPROC,RenderbufferStorage) \
    X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC,RenderbufferStorageMultisample) \
    X(PFNGLGETRENDERBUFFERPARAMETERIVPROC,GetRenderbufferParameteriv) X(PFNGLBLITFRAMEBUFFERPROC,BlitFramebuffer) \
    X(PFNGLACTIVETEXTUREPROC,ActiveTexture)
#define WOJ_SHADER_FUNCTIONS(X) \
    X(PFNGLCREATESHADERPROC,CreateShader) X(PFNGLSHADERSOURCEPROC,ShaderSource) X(PFNGLCOMPILESHADERPROC,CompileShader) \
    X(PFNGLGETSHADERIVPROC,GetShaderiv) X(PFNGLGETSHADERINFOLOGPROC,GetShaderInfoLog) X(PFNGLDELETESHADERPROC,DeleteShader) \
    X(PFNGLCREATEPROGRAMPROC,CreateProgram) X(PFNGLATTACHSHADERPROC,AttachShader) X(PFNGLLINKPROGRAMPROC,LinkProgram) \
    X(PFNGLGETPROGRAMIVPROC,GetProgramiv) X(PFNGLGETPROGRAMINFOLOGPROC,GetProgramInfoLog) X(PFNGLUSEPROGRAMPROC,UseProgram) \
    X(PFNGLDELETEPROGRAMPROC,DeleteProgram) X(PFNGLGETUNIFORMLOCATIONPROC,GetUniformLocation) \
    X(PFNGLUNIFORM1IPROC,Uniform1i) X(PFNGLUNIFORM4FPROC,Uniform4f)
#define WOJ_SMAA_FUNCTIONS(X) WOJ_SHADER_FUNCTIONS(X) \
    X(PFNGLGENVERTEXARRAYSPROC,GenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC,BindVertexArray) \
    X(PFNGLDELETEVERTEXARRAYSPROC,DeleteVertexArrays)
#define WOJ_BLOOM_FUNCTIONS(X) \
    X(PFNGLDRAWBUFFERSPROC,DrawBuffers) X(PFNGLUNIFORM1FPROC,Uniform1f) X(PFNGLUNIFORM2FPROC,Uniform2f)

struct SceneTarget::Impl {
#define DECLARE(type,name) type name=nullptr;
    WOJ_GL_FUNCTIONS(DECLARE)
    WOJ_SMAA_FUNCTIONS(DECLARE)
    WOJ_BLOOM_FUNCTIONS(DECLARE)
#undef DECLARE
    // A framebuffer with a colour texture (single-sample) or renderbuffer
    // (multisample) and, when the scene is drawn into it, a depth renderbuffer.
    struct Target {
        GLuint framebuffer=0, colour_texture=0, colour_buffer=0, depth=0, motion_attachment=0;
        int w=0, h=0, samples=0;
    };
    Target scene, resolved, edges, weights, velocity, block_max, tile_max, neighbour_max;
    // Flight blur (docs/FRONTEND-BLUR.md): the first reduction takes 8 x 8
    // pixel blocks, the second `tile_block` x `tile_block` blocks.
    static constexpr int block=8;
    GLuint shutter=0,maximum=0,velocity_ms=0;
    bool recording_motion=false;
    int motion_w=0,motion_h=0,tile_block=1;
    float longest=0;   // the longest trail, in pixels
    GLint shutter_metrics=-1,scene_rect=-1,gather_pixels=-1,gather_longest=-1,tile_size=-1;
    GLint reduction_stage=-1,reduction_block=-1,viewport_pixels=-1,reduction_longest=-1;
    GLuint program[3]{}, vao=0, area=0, search=0;
    GLint metrics[3]{};
    int width=0, height=0;
    bool smaa=false;

    // Bloom (docs/BLOOM.md): the emission attachment (a multisample
    // renderbuffer with MSAA, else a texture on the resolved target), its
    // single-sample copy, two half-resolution work textures and the program.
    GLuint emission_ms=0, emission=0, emission_fbo=0, work[2]{}, work_fbo[2]{}, blur=0;
    GLint blur_step=-1, blur_mode=-1, blur_gain=-1;
    int bloom_w=0, bloom_h=0, bloom_samples=-1;
    bool bloom_on=false;   // the emission attachment is in use this frame
    int interface_region[4]{};   // the interface pass's region, x0 y0 x1 y1
    // [Graphics] Effects = medium (docs/WEAPON-EFFECTS.md#medium): the glare's
    // tap bounds, and the cast-light program with its copy of the scene depth.
    GLint blur_bounds=-1,blur_cut=-1;
    PFNGLUNIFORM4FVPROC Uniform4fv=nullptr;
    PFNGLUNIFORM3FVPROC Uniform3fv=nullptr;
    GLuint light=0, light_depth=0, light_depth_fbo=0;
    int light_w=0, light_h=0;
    bool depth_texture(int w,int h,GLuint back);
    GLint light_lens=-1, light_planes=-1, light_viewport=-1, light_count=-1, light_limit=-1, light_position=-1, light_colour=-1;

    bool load(bool with_shaders) {
        bool ok=true;
#if defined(GPED_CORE) && !defined(GPED_QT_WGL)
#define LOAD(type,name) name=&gl##name;
#else
#define LOAD(type,name) name=reinterpret_cast<type>(gp::gl_proc("gl" #name));ok=ok && name;
#endif
        WOJ_GL_FUNCTIONS(LOAD)
        if(with_shaders) {WOJ_SMAA_FUNCTIONS(LOAD) WOJ_BLOOM_FUNCTIONS(LOAD)}
#undef LOAD
        return ok;
    }
    void drop(Target& t) {
        if(t.framebuffer)DeleteFramebuffers(1,&t.framebuffer);
        if(t.colour_texture)glDeleteTextures(1,&t.colour_texture);
        if(t.colour_buffer)DeleteRenderbuffers(1,&t.colour_buffer);
        if(t.depth)DeleteRenderbuffers(1,&t.depth);
        t=Target{};
    }
    // Allocates exactly `samples` samples or reports what the driver gave instead.
    std::string make(Target& t,int w,int h,int samples,bool depth,GLenum format=GL_RGBA8) {
        if(t.framebuffer && t.w==w && t.h==h && t.samples==samples)return {};
        drop(t);
        GenFramebuffers(1,&t.framebuffer);BindFramebuffer(GL_FRAMEBUFFER,t.framebuffer);
        auto storage=[&](GLuint& buffer,GLenum format) {
            GenRenderbuffers(1,&buffer);BindRenderbuffer(GL_RENDERBUFFER,buffer);
            if(samples)RenderbufferStorageMultisample(GL_RENDERBUFFER,samples,format,w,h);
            else RenderbufferStorage(GL_RENDERBUFFER,format,w,h);
            GLint actual=0;GetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&actual);
            return int(actual);
        };
        int got=samples;
        if(samples) {
            got=storage(t.colour_buffer,GL_RGBA8);
            FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,t.colour_buffer);
        } else {
            glGenTextures(1,&t.colour_texture);glBindTexture(GL_TEXTURE_2D,t.colour_texture);
            const bool normalized=format==GL_RGBA8 || format==GL_RG8;
            const GLint filter=normalized?GL_LINEAR:GL_NEAREST;
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,format==GL_RG8?GL_RG:GL_RGBA,normalized?GL_UNSIGNED_BYTE:GL_FLOAT,nullptr);
            glBindTexture(GL_TEXTURE_2D,0);
            FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t.colour_texture,0);
        }
        if(depth) {
            const int d=storage(t.depth,GL_DEPTH24_STENCIL8);
            if(samples && d!=got)got=-1;
            FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,t.depth);
        }
        BindRenderbuffer(GL_RENDERBUFFER,0);
        const GLenum status=CheckFramebufferStatus(GL_FRAMEBUFFER);
        BindFramebuffer(GL_FRAMEBUFFER,0);
        if(got!=samples) {
            drop(t);
            return got<0 ? "the driver gave the colour and depth buffers different sample counts"
                         : "the driver allocated "+std::to_string(got)+" samples when "+std::to_string(samples)+" were requested";
        }
        if(status!=GL_FRAMEBUFFER_COMPLETE) {
            drop(t);
            char text[32];std::snprintf(text,sizeof text,"0x%04x",status);
            return std::string("the offscreen framebuffer is incomplete (status ")+text+")";
        }
        t.w=w;t.h=h;t.samples=samples;
        return {};
    }
    GLuint compile(GLenum type,const std::vector<const char*>& parts,std::string& error) {
        const GLuint shader=CreateShader(type);
        ShaderSource(shader,GLsizei(parts.size()),parts.data(),nullptr);CompileShader(shader);
        GLint ok=0;GetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(!ok) {
            char log[1024]={};GetShaderInfoLog(shader,sizeof log,nullptr,log);
            error=std::string("SMAA shader: ")+log;DeleteShader(shader);return 0;
        }
        return shader;
    }
    GLuint link(const char* fragment,std::string& error,bool include_smaa=true) {
        // A full-drawable triangle from gl_VertexID; no vertex arrays are read.
        static const char* vertex="#version 130\nout vec2 texcoord;\n"
            "void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);texcoord=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n";
        static const char* prefix="#define SMAA_GLSL_3 1\n#define SMAA_PRESET_HIGH 1\n"
            "#define SMAA_RT_METRICS metrics\nuniform vec4 metrics;\nin vec2 texcoord;\n";
        const GLuint vs=compile(GL_VERTEX_SHADER,{vertex},error);
        const char* version="#version 130\n";
        const GLuint fs=!vs?0:include_smaa?compile(GL_FRAGMENT_SHADER,{version,prefix,smaa_shader_source,fragment},error):
            compile(GL_FRAGMENT_SHADER,{version,fragment},error);
        if(!vs || !fs) {if(vs)DeleteShader(vs);if(fs)DeleteShader(fs);return 0;}
        const GLuint p=CreateProgram();AttachShader(p,vs);AttachShader(p,fs);LinkProgram(p);
        DeleteShader(vs);DeleteShader(fs);
        GLint ok=0;GetProgramiv(p,GL_LINK_STATUS,&ok);
        if(!ok) {
            char log[1024]={};GetProgramInfoLog(p,sizeof log,nullptr,log);
            error=std::string("SMAA program: ")+log;DeleteProgram(p);return 0;
        }
        return p;
    }
    static void lookup(GLuint& id,GLenum internal,int w,int h,GLenum format,const void* data,bool linear) {
        glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,linear?GL_LINEAR:GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,linear?GL_LINEAR:GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,internal,w,h,0,format,GL_UNSIGNED_BYTE,data);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);
        glBindTexture(GL_TEXTURE_2D,0);
    }
    std::string open_smaa() {
        static const char* fragment[]={
            "uniform sampler2D colorTex;out vec4 outColor;void main(){vec4 o[3];SMAAEdgeDetectionVS(texcoord,o);"
            "outColor=vec4(SMAAColorEdgeDetectionPS(texcoord,o,colorTex),0.0,0.0);}\n",
            "uniform sampler2D edgesTex;uniform sampler2D areaTex;uniform sampler2D searchTex;out vec4 outColor;"
            "void main(){vec2 p;vec4 o[3];SMAABlendingWeightCalculationVS(texcoord,p,o);"
            "outColor=SMAABlendingWeightCalculationPS(texcoord,p,o,edgesTex,areaTex,searchTex,vec4(0.0));}\n",
            "uniform sampler2D colorTex;uniform sampler2D blendTex;out vec4 outColor;void main(){vec4 o;"
            "SMAANeighborhoodBlendingVS(texcoord,o);outColor=SMAANeighborhoodBlendingPS(texcoord,o,colorTex,blendTex);}\n"};
        static const char* samplers[3][3]={{"colorTex",nullptr,nullptr},{"edgesTex","areaTex","searchTex"},{"colorTex","blendTex",nullptr}};
        std::string error;
        for(int i=0;i<3;++i) {
            if(!(program[i]=link(fragment[i],error)))return error;
            UseProgram(program[i]);
            for(int s=0;s<3;++s)if(samplers[i][s])Uniform1i(GetUniformLocation(program[i],samplers[i][s]),s);
            metrics[i]=GetUniformLocation(program[i],"metrics");
        }
        UseProgram(0);
        if(!vao)GenVertexArrays(1,&vao);
        lookup(area,GL_RG8,AREATEX_WIDTH,AREATEX_HEIGHT,GL_RG,areaTexBytes,true);
        lookup(search,GL_R8,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT,GL_RED,searchTexBytes,false);
        if(const GLenum e=glGetError();e!=GL_NO_ERROR) {
            char text[48];std::snprintf(text,sizeof text,"SMAA lookup textures failed (0x%04x)",e);return text;
        }
        smaa=true;
        return {};
    }
    static void float_texture(GLuint& id,int w,int h) {
        glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
        // RGB floating storage, as the first game: source alpha still supplies blend factors.
        glTexImage2D(GL_TEXTURE_2D,0,GL_R11F_G11F_B10F,w,h,0,GL_RGB,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D,0);
    }
    void drop_bloom_targets() {
        if(emission_ms)DeleteRenderbuffers(1,&emission_ms);
        if(emission)glDeleteTextures(1,&emission);
        if(emission_fbo)DeleteFramebuffers(1,&emission_fbo);
        for(int i=0;i<2;++i) {if(work[i])glDeleteTextures(1,&work[i]);if(work_fbo[i])DeleteFramebuffers(1,&work_fbo[i]);work[i]=work_fbo[i]=0;}
        emission_ms=emission=emission_fbo=0;bloom_w=bloom_h=0;bloom_samples=-1;
    }
    // The first game's blur program (bloom_pass.inc): mode 1 is one axis of a
    // 5-tap linear-sampled Gaussian, mode 2 the capped composite.
    std::string open_bloom() {
        static const char* vertex="#version 130\nout vec2 uv;\n"
            "void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n";
        // bounds: (0, 0, 1, 1) except in the glare's blurs (bloom_glare), which
        // read only inside the hot layers' rectangle. Modes 4 and 5 are the
        // glare's composite and threshold blur (Effects = medium).
        static const char* fragment="#version 130\nin vec2 uv;out vec4 colour;uniform sampler2D source;"
            "uniform vec2 step_size;uniform int mode;uniform float gain,near_limit;uniform vec4 bounds,cut;\n"
            "vec3 tap(vec2 p){return texture(source,clamp(p,bounds.xy,bounds.zw)).rgb;}\n"
            "vec3 hot(vec2 p){vec3 e=tap(p);float k=max(e.r,max(e.g,e.b));return e*max(1.0-gain/max(k,1e-4),0.0);}\n"
            "vec3 hot6(vec2 p){if(any(lessThan(p,bounds.xy))||any(greaterThan(p,bounds.zw))||(all(greaterThan(p,cut.xy))&&all(lessThan(p,cut.zw))))return vec3(0.0);return hot(p);}\n"
            "void main(){vec3 c;\n"
            " if(mode==1){c=tap(uv)*0.227027;c+=(tap(uv+step_size*1.384615)+tap(uv-step_size*1.384615))*0.316216;"
            "c+=(tap(uv+step_size*3.230769)+tap(uv-step_size*3.230769))*0.070270;}\n"
            " else if(mode==4){c=tap(uv)*gain;float k=max(c.r,max(c.g,c.b));if(k>near_limit)c*=near_limit/k;}\n"
            " else if(mode==5){c=hot(uv)*0.227027;c+=(hot(uv+step_size*1.384615)+hot(uv-step_size*1.384615))*0.316216;"
            "c+=(hot(uv+step_size*3.230769)+hot(uv-step_size*3.230769))*0.070270;}\n"
            // Mode 6: the engine jets' threshold blur (21 December 2026): only inside their hot layers'
            // own extent (bounds), leaving out the weapons' glare rectangle (cut) when the frame has one.
            " else if(mode==6){c=hot6(uv)*0.227027;c+=(hot6(uv+step_size*1.384615)+hot6(uv-step_size*1.384615))*0.316216;"
            "c+=(hot6(uv+step_size*3.230769)+hot6(uv-step_size*3.230769))*0.070270;}\n"
            // Reflections across the optical centre, sourced only from visible
            // emissive world texels. The separate HUD composite never uses mode 3.
            " else if(mode==3){vec2 r=uv-0.5;"
            " vec3 a=tap(0.5-r*0.84)*vec3(0.09,0.14,0.18);"
            " vec3 b=tap(0.5-r*0.52)*vec3(0.14,0.075,0.04);"
            " c=min(vec3(0.13),max(vec3(0.0),a+b-0.008)*smoothstep(0.0,0.12,length(r)));}\n"
            " else c=min(tap(uv)*gain,vec3(0.20));\n"
            " colour=vec4(c,1.0);}\n";
        auto compile=[&](GLenum type,const char* source,std::string& error)->GLuint {
            const GLuint shader=CreateShader(type);ShaderSource(shader,1,&source,nullptr);CompileShader(shader);
            GLint ok=0;GetShaderiv(shader,GL_COMPILE_STATUS,&ok);
            if(!ok) {char log[1024]={};GetShaderInfoLog(shader,sizeof log,nullptr,log);error=std::string("bloom shader: ")+log;DeleteShader(shader);return 0;}
            return shader;
        };
        std::string error;
        const GLuint vs=compile(GL_VERTEX_SHADER,vertex,error);
        const GLuint fs=vs?compile(GL_FRAGMENT_SHADER,fragment,error):0;
        if(!vs || !fs) {if(vs)DeleteShader(vs);return error;}
        blur=CreateProgram();AttachShader(blur,vs);AttachShader(blur,fs);LinkProgram(blur);
        DeleteShader(vs);DeleteShader(fs);
        GLint ok=0;GetProgramiv(blur,GL_LINK_STATUS,&ok);
        if(!ok) {char log[1024]={};GetProgramInfoLog(blur,sizeof log,nullptr,log);return std::string("bloom program: ")+log;}
        UseProgram(blur);Uniform1i(GetUniformLocation(blur,"source"),0);
        blur_step=GetUniformLocation(blur,"step_size");blur_mode=GetUniformLocation(blur,"mode");blur_gain=GetUniformLocation(blur,"gain");
        blur_bounds=GetUniformLocation(blur,"bounds");Uniform4f(blur_bounds,0,0,1,1);
        blur_cut=GetUniformLocation(blur,"cut");Uniform4f(blur_cut,2.f,2.f,-1.f,-1.f);
        Uniform1f(GetUniformLocation(blur,"near_limit"),glare_cap);
        UseProgram(0);
        if(!vao)GenVertexArrays(1,&vao);
        return {};
    }
    // Allocates the emission storage for a w x h scene with `samples` and
    // attaches it to the framebuffer the scene is drawn into.
    std::string bloom_targets(int w,int h,int samples,GLuint scene_framebuffer) {
        if(bloom_w!=w || bloom_h!=h || bloom_samples!=samples) {
            drop_bloom_targets();
            float_texture(emission,w,h);
            GenFramebuffers(1,&emission_fbo);BindFramebuffer(GL_FRAMEBUFFER,emission_fbo);
            FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,emission,0);
            if(CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return "the emission target is incomplete";
            for(int i=0;i<2;++i) {
                float_texture(work[i],(w+1)/2,(h+1)/2);
                GenFramebuffers(1,&work_fbo[i]);BindFramebuffer(GL_FRAMEBUFFER,work_fbo[i]);
                FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,work[i],0);
                if(CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return "the blur target is incomplete";
            }
            if(samples) {
                GenRenderbuffers(1,&emission_ms);BindRenderbuffer(GL_RENDERBUFFER,emission_ms);
                RenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_R11F_G11F_B10F,w,h);
                GLint actual=0;GetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&actual);
                BindRenderbuffer(GL_RENDERBUFFER,0);
                if(actual!=samples)return "the emission target cannot have the scene's "+std::to_string(samples)+" samples";
            }
            bloom_w=w;bloom_h=h;bloom_samples=samples;
        }
        BindFramebuffer(GL_FRAMEBUFFER,scene_framebuffer);
        if(samples)FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_RENDERBUFFER,emission_ms);
        else FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,emission,0);
        if(CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)return "the scene target with emission is incomplete";
        return {};
    }
    void blur_pass(GLuint target,GLuint source,int mode,float dx,float dy,int w,int h) {
        BindFramebuffer(GL_FRAMEBUFFER,target);
        glViewport(0,0,w,h);
        ActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,source);
        Uniform1i(blur_mode,mode);Uniform2f(blur_step,dx,dy);
        glDrawArrays(GL_TRIANGLES,0,3);
    }
    // Resolves the emission, blurs it at half resolution and adds the capped
    // halo to the resolved scene colour (the first game's bloom_composite).
    void bloom_composite(int strength,bool flare,const int* rect,const int* glare_rect=nullptr,const int* engine_rect=nullptr,float engine_cut=1.25f) {
        const int w=width,h=height;
        if(samples_of_scene()) {
            BindFramebuffer(GL_READ_FRAMEBUFFER,scene.framebuffer);glReadBuffer(GL_COLOR_ATTACHMENT1);
            BindFramebuffer(GL_DRAW_FRAMEBUFFER,emission_fbo);
            BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
            BindFramebuffer(GL_READ_FRAMEBUFFER,scene.framebuffer);glReadBuffer(GL_COLOR_ATTACHMENT0);
        }
        blur_and_add(resolved.framebuffer,strength);
        if(flare) {
            UseProgram(blur);BindVertexArray(vao);
            if(rect) {glEnable(GL_SCISSOR_TEST);glScissor(rect[0],rect[1],rect[2],rect[3]);}
            blur_pass(resolved.framebuffer,work[1],3,0,0,w,h);
            if(rect)glDisable(GL_SCISSOR_TEST);
            glBindTexture(GL_TEXTURE_2D,0);UseProgram(0);BindVertexArray(0);
        }
        // The weapons' pass makes exactly the calls it made before the engine jets; the jets' own pass leaves
        // out the weapons' rectangle when the frame has one, so no pixel feeds both passes.
        int weapons[4]{-1,-1,-1,-1};bool have=false;
        if(glare_rect && strength>0)have=glare(strength,rect,glare_rect,weapons);
        if(engine_rect && strength>0)glare(strength,rect,engine_rect,nullptr,true,engine_cut,have?weapons:nullptr);
        glDisable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    }
    // Effects = medium: the first game's glare (bloom_pass.inc bloom_glare()).
    // What of the emission stands above glare_threshold (only a hot effect
    // layer's, written at three times its colour, reaches it) is blurred three
    // times, at 1, 2.4 and 6 times the bloom's radius, at half resolution
    // inside the hot layers' rectangle, and added at glare_gain of the bloom
    // strength, each pixel capped at glare_cap. The margin holds the whole
    // reach, so the blur is zero at the rectangle's edge. scene: x, y, w, h
    // of the 3D view; hot: x0, y0, x1, y1 of the hot layers, in drawable pixels.
    //
    // The craft engine jets have a pass of their own (engine, 21 December 2026; the first game's bloom_glare()
    // with engine==1): its threshold is their own cut, and it reads only their hot layers' own extent (hot, one
    // pixel wider), which lies a whole margin inside its rectangle, and it leaves out the weapons' rectangle
    // (cut, drawable pixels) when the frame has one, so no pixel feeds both passes. The weapons' pass is
    // run exactly as before the jets in every frame; a jet inside a weapon's rectangle gets less glare,
    // which is accepted (verdict 6, 21 December 2026). Returns whether it ran, with its rectangle in out.
    static constexpr float glare_threshold=1.25f,glare_gain=.4f,glare_cap=.32f;
    bool glare(int strength,const int* scene,const int* hot,int out[4],bool engine=false,float engine_cut=1.25f,const int* cut=nullptr) {
        const int w=width,h=height,hw=(w+1)/2,hh=(h+1)/2;
        const float radius=1.4f*std::max(.5f,h/1080.f),steps[3]={radius,radius*2.4f,radius*6.f};
        float reach=4.f;for(float s:steps)reach+=3.231f*s;
        const int margin=int(std::ceil(reach));
        const int view[4]={scene?scene[0]:0,scene?scene[1]:0,scene?scene[0]+scene[2]:w,scene?scene[1]+scene[3]:h};
        const int r[4]={std::max(std::max(0,view[0]),hot[0]-margin),std::max(std::max(0,view[1]),hot[1]-margin),
                        std::min(std::min(w,view[2]),hot[2]+margin),std::min(std::min(h,view[3]),hot[3]+margin)};
        if(r[2]-r[0]<4 || r[3]-r[1]<4)return false;
        if(out)for(int i=0;i<4;++i)out[i]=r[i];
        GLfloat clear[4];glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
        UseProgram(blur);BindVertexArray(vao);glDisable(GL_BLEND);
        const int x0=r[0]/2,y0=r[1]/2,x1=(r[2]+1)/2,y1=(r[3]+1)/2;
        const int guard=int(std::ceil(3.231f*radius))+3;
        auto pass=[&](GLuint target,GLuint source,int mode,float dx,float dy) {
            BindFramebuffer(GL_FRAMEBUFFER,target);glViewport(0,0,hw,hh);
            // Clear the guard around the rectangle too, so that a larger
            // halo of the standard bloom left there cannot leak in.
            glEnable(GL_SCISSOR_TEST);glScissor(x0-guard,y0-guard,x1-x0+2*guard,y1-y0+2*guard);
            glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
            glScissor(x0,y0,x1-x0,y1-y0);
            ActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,source);
            Uniform1i(blur_mode,mode);Uniform2f(blur_step,dx,dy);glDrawArrays(GL_TRIANGLES,0,3);
        };
        // The emission is whole; the work targets hold this frame only inside the rectangle.
        if(!engine) {
            Uniform1f(blur_gain,glare_threshold);
            pass(work_fbo[0],emission,5,steps[0]/w,0);
        } else {
            Uniform4f(blur_bounds,(hot[0]-1.f)/w,(hot[1]-1.f)/h,(hot[2]+1.f)/w,(hot[3]+1.f)/h);
            // The cut, in the half-resolution pixels the threshold pass writes (pass()'s scissor).
            if(cut)Uniform4f(blur_cut,float(cut[0]/2)/hw,float(cut[1]/2)/hh,float((cut[2]+1)/2)/hw,float((cut[3]+1)/2)/hh);
            Uniform1f(blur_gain,engine_cut);
            pass(work_fbo[0],emission,6,steps[0]/w,0);
            if(cut)Uniform4f(blur_cut,2.f,2.f,-1.f,-1.f);
        }
        Uniform4f(blur_bounds,(r[0]+1.f)/w,(r[1]+1.f)/h,(r[2]-1.f)/w,(r[3]-1.f)/h);
        pass(work_fbo[1],work[0],1,0,steps[0]/h);
        for(int i=1;i<3;++i){pass(work_fbo[0],work[1],1,steps[i]/w,0);pass(work_fbo[1],work[0],1,0,steps[i]/h);}
        BindFramebuffer(GL_FRAMEBUFFER,resolved.framebuffer);
        {const GLenum colour=GL_COLOR_ATTACHMENT0;DrawBuffers(1,&colour);}
        glViewport(0,0,w,h);
        glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
        glScissor(r[0],r[1],r[2]-r[0],r[3]-r[1]);
        Uniform1f(blur_gain,glare_gain*strength/100.f);
        ActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,work[1]);
        Uniform1i(blur_mode,4);Uniform2f(blur_step,0,0);glDrawArrays(GL_TRIANGLES,0,3);
        Uniform4f(blur_bounds,0,0,1,1);
        glDisable(GL_SCISSOR_TEST);glClearColor(clear[0],clear[1],clear[2],clear[3]);
        glBindTexture(GL_TEXTURE_2D,0);UseProgram(0);BindVertexArray(0);
        return true;
    }
    // Blurs the single-sample emission texture at half resolution and adds
    // min(blur x strength / 100, 0.20) to `destination` (0: the window).
    // region (interface pass): x0, y0, x1, y1 in full-resolution pixels; each
    // pass is scissored to what the next one reads, so the result inside it
    // is the unbounded result and nothing outside it is touched.
    void blur_and_add(GLuint destination,int strength,const int* region=nullptr) {
        const int w=width,h=height;
        const float radius=1.4f*std::max(.5f,h/1080.f);
        // Farthest a tap reaches, in full-resolution pixels, with the
        // bilinear footprint of the half-resolution texels.
        const int reach=int(std::ceil(3.231f*radius))+4;
        const int hw=(w+1)/2,hh=(h+1)/2;
        auto scissor=[&](int x0,int y0,int x1,int y1,int sw,int sh) {
            x0=std::clamp(x0,0,sw);y0=std::clamp(y0,0,sh);x1=std::clamp(x1,0,sw);y1=std::clamp(y1,0,sh);
            glEnable(GL_SCISSOR_TEST);glScissor(x0,y0,std::max(0,x1-x0),std::max(0,y1-y0));
        };
        UseProgram(blur);BindVertexArray(vao);
        // Radius in drawable pixels: 1.4 times the height over 1080, at least 0.7.
        if(region)scissor((region[0])/2-2,(region[1]-reach)/2-2,(region[2]+1)/2+2,(region[3]+reach+1)/2+2,hw,hh);
        blur_pass(work_fbo[0],emission,1,radius/w,0,hw,hh);
        if(region)scissor(region[0]/2-2,region[1]/2-2,(region[2]+1)/2+2,(region[3]+1)/2+2,hw,hh);
        blur_pass(work_fbo[1],work[0],1,0,radius/h,hw,hh);
        BindFramebuffer(GL_FRAMEBUFFER,destination);
        if(destination) {const GLenum colour=GL_COLOR_ATTACHMENT0;DrawBuffers(1,&colour);}
        glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
        Uniform1f(blur_gain,strength/100.f);
        if(region)scissor(region[0],region[1],region[2],region[3],w,h);
        blur_pass(destination,work[1],2,0,0,w,h);
        if(region)glDisable(GL_SCISSOR_TEST);
        ActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,0);
        UseProgram(0);BindVertexArray(0);
    }
    int samples_of_scene() const {return scene.framebuffer?scene.samples:0;}
    void close() {
        if(BindFramebuffer)BindFramebuffer(GL_FRAMEBUFFER,0);
        if(DeleteFramebuffers) {drop_bloom_targets();if(blur && DeleteProgram)DeleteProgram(blur);blur=0;}
        if(light_depth)glDeleteTextures(1,&light_depth);
        if(light_depth_fbo && DeleteFramebuffers)DeleteFramebuffers(1,&light_depth_fbo);
        if(light && DeleteProgram)DeleteProgram(light);
        light=light_depth=light_depth_fbo=0;light_w=light_h=0;
        if(DeleteFramebuffers) {
            drop(velocity);drop(block_max);drop(tile_max);drop(neighbour_max);
            if(maximum)DeleteProgram(maximum);
            maximum=0;
            if(velocity_ms)DeleteRenderbuffers(1,&velocity_ms);
            if(shutter)DeleteProgram(shutter);
            velocity_ms=shutter=0;motion_w=motion_h=0;recording_motion=false;
            drop(scene);drop(resolved);drop(edges);drop(weights);}
        for(auto& p:program)if(p && DeleteProgram)DeleteProgram(p),p=0;
        if(vao && DeleteVertexArrays)DeleteVertexArrays(1,&vao);
        if(area)glDeleteTextures(1,&area);
        if(search)glDeleteTextures(1,&search);
        vao=area=search=0;
    }
    void smaa_pass(int i,GLuint target,std::initializer_list<GLuint> inputs) {
        BindFramebuffer(GL_FRAMEBUFFER,target);
        if(target && i==0) {glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);}
        UseProgram(program[i]);
        Uniform4f(metrics[i],1.f/width,1.f/height,float(width),float(height));
        // Bind only this pass's inputs; never the texture attached to the target.
        GLenum unit=GL_TEXTURE0;
        for(const GLuint texture:inputs) {ActiveTexture(unit++);glBindTexture(GL_TEXTURE_2D,texture);}
        glDrawArrays(GL_TRIANGLES,0,3);
    }
};

// --- Scene shader: crisp anisotropic sampling and radial distance ----------
namespace {
SceneShader* active_scene=nullptr;
enum class PhosphorPass { none, mask, legacy };
PhosphorPass phosphor_pass=PhosphorPass::none;
const char* scene_vertex=
    "#version 130\n"
    "out vec3 eye_position;\n"
    "void main(){gl_Position=ftransform();gl_FrontColor=gl_Color;"
    "gl_TexCoord[0]=gl_TextureMatrix[0]*gl_MultiTexCoord0;"
    "vec4 e=gl_ModelViewMatrix*gl_Vertex;eye_position=e.xyz;"
    "gl_FogFragCoord=abs(e.z);}\n";
// The scene program without haze: exactly the source used before haze
// existed, so crisp sampling and the radial view depth draw the same pixels.
const char* scene_fragment=
    "#version 130\n"
    "uniform sampler2D image;uniform int textured;uniform float rgb_scale;uniform int fog;uniform ivec2 clamp_uv;\n"
    "uniform int crisp;uniform int radial;uniform vec3 anchor;\n"
    "in vec3 eye_position;\n"
    "float address(float c,int edge){return edge!=0?clamp(c,0.0,1.0):fract(c);}\n"
    "void main(){\n"
    " vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;\n"
    " vec2 dx=dFdx(uv),dy=dFdy(uv);\n"
    " if(textured!=0){\n"
    "  vec4 t;\n"
    "  if(crisp!=0){\n"
    "   ivec2 size=textureSize(image,0);vec2 sx=dx*vec2(size),sy=dy*vec2(size);\n"
    "   float a=dot(sx,sx),b=dot(sy,sy),k=dot(sx,sy);\n"
    "   float major=0.5*(a+b+sqrt((a-b)*(a-b)+4.0*k*k));\n"
    "   if(major<=1.0){ivec2 p=ivec2(floor(vec2(address(uv.x,clamp_uv.x),address(uv.y,clamp_uv.y))*vec2(size)));\n"
    "    t=texelFetch(image,clamp(p,ivec2(0),size-1),0);}\n"
    "   else t=textureGrad(image,uv,dx,dy);\n"
    "  } else t=texture(image,uv);\n"
    "  c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);\n"
    " }\n"
    " if(fog!=0){float d=radial!=0?length(eye_position-anchor):gl_FogFragCoord;\n"
    "  float f=clamp((gl_Fog.end-d)*gl_Fog.scale,0.0,1.0);c.rgb=mix(gl_Fog.color.rgb,c.rgb,f);}\n"
    " gl_FragColor=c;\n"
    "}\n";
// [Graphics] Haze = atmospheric: the same program plus the world haze.
const char* scene_fragment_haze=
    "#version 130\n"
    "uniform sampler2D image;uniform int textured;uniform float rgb_scale;uniform int fog;uniform ivec2 clamp_uv;\n"
    "uniform int crisp;uniform int radial;uniform vec3 anchor;\n"
    "uniform int haze;uniform int sky;uniform int additive;uniform vec3 haze_colour;uniform vec3 haze_up;\n"
    "uniform float haze_camera_y;uniform float haze_base;uniform float haze_span;uniform float haze_density;uniform float haze_radius;\n"
    "#ifdef FURTHEST\n"
    "uniform vec3 axis_x,axis_z,reveal; uniform vec4 walls; uniform float roof,veil;\n"
    "float plane_exit(float gap,float d){return gap>0.0?gap/max(d,1e-6):1e30;}\n"
    "vec3 world_vector(vec3 v){return vec3(dot(axis_x,v),dot(haze_up,v),dot(axis_z,v));}\n"
    "float dome_exit(vec3 d){vec3 w=world_vector(d);\n"
    " return min(min(plane_exit(w.x<0.0?-walls.x:walls.y,abs(w.x)),plane_exit(w.z<0.0?-walls.z:walls.w,abs(w.z))),\n"
    "            w.y>0.0?plane_exit(roof,w.y):1e30);}\n"
    "#endif\n"
    "in vec3 eye_position;\n"
    "float address(float c,int edge){return edge!=0?clamp(c,0.0,1.0):fract(c);}\n"
    // Integral of the height profile clamp((y-base)/span,0,1).
    "float profile(float y){float t=y-haze_base;if(t<=0.0)return 0.0;if(t<haze_span)return t*t/(2.0*haze_span);return 0.5*haze_span+t-haze_span;}\n"
    // Optical depth from the camera along unit direction d for length len.
    "float optical(vec3 d,float len){float y0=haze_camera_y,y1=y0+dot(haze_up,d)*len,dy=y1-y0;\n"
    " float mean=abs(dy)<1.0?clamp((y0-haze_base)/haze_span,0.0,1.0):(profile(y1)-profile(y0))/dy;\n"
    "#ifdef FURTHEST\n"
    " float u=veil*len;return haze_density*len*clamp(mean,0.0,1.0)+u*u;}\n"
    "#else\n"
    " return haze_density*len*mean;}\n"
    "#endif\n"
    // Where the ray leaves the sphere of the view range around the anchor.
    "float horizon(vec3 d){float b=dot(d,anchor),c=dot(anchor,anchor)-haze_radius*haze_radius,q=b*b-c;\n"
    " float h=q<0.0?0.0:max(0.0,b+sqrt(q));\n"
    "#ifdef FURTHEST\n"
    " return min(h,dome_exit(d));}\n"
    "#else\n"
    " return h;}\n"
    "#endif\n"
    // Static sub-code-value dither against RGB8 banding (as the first game).
    "float dither(){return (fract(sin(dot(gl_FragCoord.xy,vec2(12.9898,78.233)))*43758.5453)-0.5)/255.0;}\n"
    "void main(){\n"
    " if(sky!=0){vec3 d=normalize(eye_position);\n"
    "  gl_FragColor=vec4(haze_colour*(1.0-exp(-optical(d,horizon(d))))+dither(),1.0);return;}\n"
    " vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;\n"
    // Derivatives first, in uniform control flow (as C046 does).
    " vec2 dx=dFdx(uv),dy=dFdy(uv);\n"
    " if(textured!=0){\n"
    "  vec4 t;\n"
    "  if(crisp!=0){\n"
    "   ivec2 size=textureSize(image,0);vec2 sx=dx*vec2(size),sy=dy*vec2(size);\n"
    "   float a=dot(sx,sx),b=dot(sy,sy),k=dot(sx,sy);\n"
    // Largest singular value squared of the footprint: also catches oblique
    // minification when both screen-axis derivatives are below one texel.
    "   float major=0.5*(a+b+sqrt((a-b)*(a-b)+4.0*k*k));\n"
    "   if(major<=1.0){ivec2 p=ivec2(floor(vec2(address(uv.x,clamp_uv.x),address(uv.y,clamp_uv.y))*vec2(size)));\n"
    "    t=texelFetch(image,clamp(p,ivec2(0),size-1),0);}\n"
    "   else t=textureGrad(image,uv,dx,dy);\n"
    "  } else t=texture(image,uv);\n"
    "  c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);\n"
    " }\n"
    // Radial: straight-line distance from the anchor (the player's craft).
    " if(fog!=0){float d=radial!=0?length(eye_position-anchor):gl_FogFragCoord;\n"
    "  float f=clamp((gl_Fog.end-d)*gl_Fog.scale,0.0,1.0);\n"
    "#ifdef FURTHEST\n"
    "  f=1.0-smoothstep(gl_Fog.start,gl_Fog.end,d);\n"
    "  if(reveal.x>0.0){vec3 delta=world_vector(eye_position-anchor);delta.y*=reveal.z;\n"
    "   f=min(f,1.0-smoothstep(0.0,1.0,length(delta)*reveal.x+reveal.y));}\n"
    "#endif\n"
    "  if(haze!=0){float len=length(eye_position);vec3 r=eye_position/max(len,0.001);\n"
    "#ifdef FURTHEST\n"
    "   float end_ray=horizon(r);float t=exp(-optical(r,min(len,end_ray))),back=1.0-exp(-optical(r,end_ray));\n"
    "#else\n"
    "   float t=exp(-optical(r,len)),back=1.0-exp(-optical(r,max(len,horizon(r))));\n"
    "#endif\n"
    "   vec3 seen=additive!=0?c.rgb*t:c.rgb*t+haze_colour*(1.0-t);\n"
    "   c.rgb=mix(additive!=0?vec3(0.0):haze_colour*back,seen,f)+dither();}\n"
    "  else c.rgb=mix(gl_Fog.color.rgb,c.rgb,f);}\n"
    " gl_FragColor=c;\n"
    "}\n";
}
// [Bloom] Enabled: the haze program with a second output, the emission
// (docs/BLOOM.md). Built from the haze source so both stay in step; with haze
// off its colour output is the haze program's with haze = 0.
static std::string bloom_fragment() {
    std::string text=scene_fragment_haze;
    auto rep=[&](const std::string& a,const std::string& b) {
        const auto at=text.find(a);
        if(at==std::string::npos || text.find(a,at+1)!=std::string::npos)throw std::logic_error("bloom shader source: "+a);
        text.replace(at,a.size(),b);
    };
    rep("uniform float haze_radius;\n",
        "uniform float haze_radius;\nuniform float emission_gain;uniform int emission_masked;uniform sampler2D emission_mask;uniform int ui_emission;\n");
    rep("  gl_FragColor=vec4(haze_colour*(1.0-exp(-optical(d,horizon(d))))+dither(),1.0);return;}\n",
        "  gl_FragData[0]=vec4(haze_colour*(1.0-exp(-optical(d,horizon(d))))+dither(),1.0);gl_FragData[1]=vec4(0.0,0.0,0.0,1.0);return;}\n");
    rep(" vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;\n"," vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;float peak=1.0,texel_alpha=1.0;\n");
    rep("  c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);\n",
        "  peak=max(t.r,max(t.g,t.b));texel_alpha=t.a;c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);\n");
    // The lit colour before fog; visibility through the fog and haze.
    rep(" if(fog!=0){float d=radial"," vec3 lit=c.rgb;float visible=1.0;\n if(fog!=0){float d=radial");
    rep("   vec3 seen=additive","   visible=f*t;vec3 seen=additive");
    rep("  else c.rgb=mix(gl_Fog.color.rgb,c.rgb,f);}\n","  else {c.rgb=mix(gl_Fog.color.rgb,c.rgb,f);visible=f;}}\n");
    // The first game's emission: gate the texel's black floor (0.016..0.12),
    // then lit colour x gain x mask x visibility; alpha for the blending.
    rep(" gl_FragColor=c;\n}\n"," gl_FragData[0]=c;\n vec3 e=vec3(0.0);\n"
        // Interface pass: the first game's ui_emission gate on the shaded
        // colour's brightness and the texel's coverage.
        " if(emission_gain>0.0 && ui_emission!=0)e=lit*smoothstep(0.25,0.8,max(lit.r,max(lit.g,lit.b)))*smoothstep(0.55,0.95,texel_alpha)*emission_gain;\n"
        " else if(emission_gain>0.0){e=lit*smoothstep(0.016,0.12,peak)*visible*emission_gain;if(emission_masked!=0)e*=texture(emission_mask,uv).r;}\n"
        " gl_FragData[1]=vec4(e,c.a);\n}\n");
    return text;
}
// Soft smoke edges (stage 5, 22 December 2026): an additive smoke draw
// fades with its distance in front of the opaque scene (SceneTarget::
// copy_depth). The colour is scaled, not the alpha: the sum is the same,
// and the alpha test (0.2) would cut a faded alpha off with a step.
static const char* const surface_soft=
    " if(surface_fade>0.0){float behind=1.0/mix(surface_planes.x,surface_planes.y,texelFetch(surface_depth,ivec2(gl_FragCoord.xy),0).r);"
    "c.rgb*=clamp((behind+eye_position.z)/surface_fade,0.0,1.0);}\n";
// Surface shading (docs/SURFACE-SHADING.md#program): the GLSL 1.30 scene
// source with the surface stage, by checked insertions as the bloom program is
// built from the haze source. Every point must occur exactly once in each of
// the three sources, or the program is not built (std::logic_error).
//  1. After the version line: the uniforms and the shared view and hold
//     functions (GP_SURFACE_VIEW_GLSL, GP_SURFACE_HOLD_GLSL).
//  2. Before main: the values the stage reads and surface_stage() itself.
//  3. At the start of main, in uniform control flow before any discard or
//     return: the derivatives of the sampling coordinate and of the tint
//     (stage 2's hold), then the layer views draw nothing outside the world.
//  4. The texel in a variable (white for untextured draws), and the stage on
//     the lit colour before fog and haze; the bloom emission keeps today's
//     colour from before the stage, as G-Police's does.
//  5. Before the colour is written: the views, on the finished colour.
// The stage (stage 2, 22 December 2026): with the hold element, a matte,
// metal or panes texel's tint is moved to the texel's centre and stepped
// (surface_hold); where the tint does not vary across the face, or under
// Bilinear (Original) (surface_stepped 0), the colour is left exactly as it
// was. The light view (4) shows the tint that multiplies the texel, before fog,
// as t/(t+1) per channel: a neutral light (x1, the texel unchanged) is mid grey
// (0.5), the sequel's brightest light (x2, vertex colour 1 times rgb_scale 2)
// is 0.67, so its over-bright range stays visible instead of clipping to white.
// Stage 3 (22 December 2026): metal texels gain a glint and a faint edge light
// (GP_SURFACE_METAL_GLSL, shared with G-Police), added after hold and before
// fog and haze, never where the texture's bloom mask marks a lit texel.
// surface_metal holds the elements this draw takes (sync()), surface_from the
// direction the light comes from in eye space: straight above, or the sun in
// orbit (Renderer::surface_from).
// This is the general program: the views and WOJ_SURFACE=none. The elements
// themselves draw through surface_set_fragment's programs.
static std::string surface_fragment(std::string text,bool bloom) {
    auto rep=[&](const std::string& a,const std::string& b) {
        const auto at=text.find(a);
        if(at==std::string::npos || text.find(a,at+1)!=std::string::npos)throw std::logic_error("surface shader source: "+a);
        text.replace(at,a.size(),b);
    };
    rep("#version 130\n","#version 130\nuniform int surface_class;uniform int surface_view;uniform int surface_elements;uniform int surface_stepped;\n"
        "uniform sampler2D surface_depth;uniform vec4 surface_planes;uniform float surface_fade;\n"
        "uniform int surface_metal;uniform int surface_lit;uniform sampler2D surface_lit_mask;uniform vec3 surface_from;\n"
        GP_SURFACE_VIEW_GLSL GP_SURFACE_HOLD_GLSL GP_SURFACE_METAL_GLSL);
    rep("void main(){\n",
        "vec2 surface_uv,surface_udx,surface_udy;vec3 surface_tdx,surface_tdy,surface_light,surface_pdx,surface_pdy;\n"
        "vec3 surface_stage(vec3 lit,vec4 texel,float scale,int textured_draw){\n"
        " surface_light=gl_Color.rgb*scale;\n"
        " if((surface_elements&2)!=0&&textured_draw!=0&&surface_class>=1&&surface_class<=3){\n"
        "  vec3 held=surface_hold(surface_light,surface_tdx*scale,surface_tdy*scale,surface_uv,surface_udx,surface_udy,vec2(textureSize(image,0)),surface_stepped);\n"
        "  if(held!=surface_light){surface_light=held;lit=clamp(texel.rgb*held,0.0,1.0);}}\n"
        " if(surface_metal!=0&&(surface_lit==0||texture(surface_lit_mask,surface_uv).r==0.0)){\n"
        "  float near;vec2 at=texel_step(surface_uv,surface_udx,surface_udy,vec2(textureSize(image,0)),near);\n"
        "  vec3 sn=surface_normal(surface_pdx,surface_pdy,eye_position),sv=-normalize(eye_position+surface_pdx*at.x+surface_pdy*at.y);\n"
        "  if((surface_metal&4)!=0)lit+=surface_glint(texel.rgb,sn,sv,surface_from);\n"
        "  if((surface_metal&8)!=0)lit+=surface_edge(sn,sv,.0175);}\n"
        " return lit;}\n"
        "void main(){\n"
        " surface_uv=gl_TexCoord[0].xy;surface_udx=dFdx(surface_uv);surface_udy=dFdy(surface_uv);\n"
        " surface_tdx=dFdx(gl_Color.rgb);surface_tdy=dFdy(gl_Color.rgb);surface_light=gl_Color.rgb;\n"
        " surface_pdx=dFdx(eye_position);surface_pdy=dFdy(eye_position);\n"
        " if(surface_view>=2&&surface_class<0)discard;\n");
    rep("vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;","vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;vec4 texel=vec4(1.0);");
    rep("c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);","c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);texel=t;");
    rep(" if(fog!=0){float d=radial"," c.rgb=surface_stage(c.rgb,texel,textured!=0?rgb_scale:1.0,textured);\n if(fog!=0){float d=radial");
    // Layer views keep the fragment's alpha, so the fixed-function alpha test
    // still rejects cut-out texels and only drawn fragments are counted.
    const char* views=" if(surface_view!=0&&surface_class>=0){if(surface_view==1)c.rgb=surface_class_view(surface_class,texel.rgb);"
                      "else if(surface_view==4)c.rgb=surface_light/(surface_light+1.0);"
                      "else c=vec4(surface_layer_view(surface_class,surface_view==3),c.a);}\n";
    if(bloom)rep(" gl_FragData[0]=c;\n vec3 e=vec3(0.0);\n",std::string(surface_soft)+views+" gl_FragData[0]=c;\n vec3 e=vec3(0.0);\n");
    else rep(" gl_FragColor=c;\n}\n",std::string(surface_soft)+views+" gl_FragColor=c;\n}\n");
    return text;
}
// The scene source for one set of elements (22 December 2026): the same stage
// with only that set's code, derivatives and uniforms, so an absent element
// costs nothing. The arithmetic is surface_fragment's, line for line, and the
// pictures are the same. main() already takes the derivatives of the sampling
// coordinate in uniform flow (dx, dy); those of the tint and of the position are
// taken before any branch that differs between pixels, in branches on a
// uniform. Nothing here discards.
static std::string surface_set_fragment(std::string text,bool bloom,unsigned elements) {
    auto rep=[&](const std::string& a,const std::string& b) {
        const auto at=text.find(a);
        if(at==std::string::npos || text.find(a,at+1)!=std::string::npos)throw std::logic_error("surface shader source: "+a);
        text.replace(at,a.size(),b);
    };
    const bool hold=elements&SURFACE_HOLD,smoke=elements&SURFACE_SMOKE;
    const unsigned metal=elements&(SURFACE_METAL|SURFACE_EDGE);
    std::string head="#version 130\n",stage;
    if(hold)head+="uniform int surface_class;\n";
    if(metal)head+="uniform int surface_metal;uniform int surface_lit;uniform sampler2D surface_lit_mask;uniform vec3 surface_from;\n";
    if(smoke)head+="uniform sampler2D surface_depth;uniform vec4 surface_planes;uniform float surface_fade;\n";
    if(hold || metal)head+=GP_SURFACE_HOLD_GLSL;
    if(metal)head+=GP_SURFACE_METAL_GLSL;
    rep("#version 130\n",head);
    if(hold || metal) {
        rep("vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;","vec4 c=gl_Color;vec2 uv=gl_TexCoord[0].xy;vec4 texel=vec4(1.0);");
        rep("c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);","c=vec4(clamp(c.rgb*t.rgb*rgb_scale,0.0,1.0),c.a*t.a);texel=t;");
    }
    // sync() writes a class above 0 only for a textured world draw that holds.
    // A pixel whose tint is flat, or that holds to the same tint, keeps the bits
    // it had.
    if(hold)stage+=" if(surface_class>0){vec3 tint_dx=dFdx(gl_Color.rgb),tint_dy=dFdy(gl_Color.rgb);\n"
                   "  if(any(notEqual(tint_dx,vec3(0)))||any(notEqual(tint_dy,vec3(0)))){\n"
                   "   vec3 tint=gl_Color.rgb*rgb_scale,held=surface_hold(tint,tint_dx*rgb_scale,tint_dy*rgb_scale,uv,dx,dy,vec2(textureSize(image,0)),1);\n"
                   "   if(held!=tint)c.rgb=clamp(texel.rgb*held,0.0,1.0);}}\n";
    if(metal) {
        stage+=" if(surface_metal!=0){vec3 px=dFdx(eye_position),py=dFdy(eye_position);\n"
               "  if(surface_lit==0||texture(surface_lit_mask,uv).r==0.0){\n"
               "   float near;vec2 at=texel_step(uv,dx,dy,vec2(textureSize(image,0)),near);\n"
               "   vec3 sn=surface_normal(px,py,eye_position),sv=-normalize(eye_position+px*at.x+py*at.y);\n";
        if(metal&SURFACE_METAL)stage+="   c.rgb+=surface_glint(texel.rgb,sn,sv,surface_from);\n";
        if(metal&SURFACE_EDGE)stage+="   c.rgb+=surface_edge(sn,sv,.0175);\n";
        stage+="  }}\n";
    }
    if(!stage.empty())rep(" if(fog!=0){float d=radial",stage+" if(fog!=0){float d=radial");
    if(smoke) {
        const std::string at=bloom?" gl_FragData[0]=c;\n vec3 e=vec3(0.0);\n":" gl_FragColor=c;\n}\n";
        rep(at,std::string(surface_soft)+at);
    }
    return text;
}
// The scene depth copy for soft smoke edges; 0 is the image, 1 the bloom mask.
static constexpr int SURFACE_DEPTH_UNIT=4;
struct SceneShader::Impl {
#define DECLARE(type,name) type name=nullptr;
    WOJ_SMAA_FUNCTIONS(DECLARE)
#undef DECLARE
    PFNGLACTIVETEXTUREPROC ActiveTexture=nullptr;
    PFNGLUNIFORM1FPROC Uniform1f=nullptr;
    PFNGLUNIFORM2IPROC Uniform2i=nullptr;
    PFNGLUNIFORM3FPROC Uniform3f=nullptr;
    PFNGLUNIFORMMATRIX4FVPROC UniformMatrix4fv=nullptr;
    PFNGLDISABLEIPROC Disablei=nullptr;
    GLint motion_matrix=-1,motion_mode=-1,sky_projection=-1;
    int motion=0;
    std::array<float,16> last_motion{};
    GLuint program=0;
    GLint textured=-1, scale=-1, fog=-1, clamp_uv=-1, anchor=-1, additive=-1;
    GLint axis_x=-1,axis_z=-1,walls=-1,roof=-1,veil=-1,reveal=-1;
    GLint haze=-1, sky=-1, haze_colour=-1, haze_up=-1, haze_camera_y=-1, haze_base=-1, haze_span=-1, haze_density=-1, haze_radius=-1;
    GLint emission_gain=-1, emission_masked=-1, ui_emission=-1;
    bool ui=false, ui_emitted=false; float ui_gain=0;   // interface bloom pass
    // By GL texture name. A record made only for a surface class keeps the
    // bloom rule for unregistered textures (glows=false).
    struct Emission { float gain=0; GLuint mask=0; bool glows=false; int surface_class=SURFACE_CLASS_NONE; };
    std::map<GLuint,Emission> emission;
    float emission_override=-1;
    GLint crisp=-1;bool smooth=false;   // smooth_sampling()
    GLint surface_class=-1;   // uniform locations, with Features::surface
    int surface_view=SURFACE_VIEW_NONE;
    bool surface_world=true;
    int surface_written=-2;   // the class last written to the uniform
    GLint surface_metal=-1,surface_lit=-1,surface_from=-1;
    int metal_elements=0;     // SURFACE_METAL | SURFACE_EDGE of the drawn elements
    int metal_written=-1,lit_written=-1;
    GLint surface_fade=-1,surface_planes=-1;
    bool depth_bound=false;   // the scene depth copy is on its unit
    struct State {int textured=-1, fog=-1, clamp_s=-1, clamp_t=-1, additive=-1, crisp=-1; float scale=-1, gain=-1; GLuint mask=0, unit1=0;
        bool operator==(const State& o) const {return textured==o.textured && fog==o.fog && clamp_s==o.clamp_s && clamp_t==o.clamp_t &&
                                                      additive==o.additive && crisp==o.crisp && scale==o.scale && gain==o.gain && mask==o.mask && unit1==o.unit1;}};
    State state;
};
SceneShader::SceneShader() : impl_(std::make_unique<Impl>()) {}
SceneShader::~SceneShader() {
    if(active_scene==this)end();
    if(impl_->program && impl_->DeleteProgram)impl_->DeleteProgram(impl_->program);
}
// Keep haze/radial equations shared. GLSL 1.10 uses the driver's sampler;
// integer texel fetches for exact crisp magnification need the 1.30 path.
static std::string scene_legacy_glsl(const char* source) {
    std::string s(source);
    auto replace=[&](const std::string& a,const std::string& b){
        for(size_t p=0;(p=s.find(a,p))!=std::string::npos;p+=b.size())s.replace(p,a.size(),b);
    };
    replace("#version 130","#version 110");
    replace("out vec3 eye_position;","varying vec3 eye_position;");
    replace("in vec3 eye_position;","varying vec3 eye_position;");
    const auto start=s.find("  if(crisp!=0){");
    if(start!=std::string::npos){
        const std::string end="  } else t=texture(image,uv);";const auto last=s.find(end,start);
        if(last==std::string::npos)throw std::logic_error("GLSL 1.10 sampling block changed");
        s.replace(start,last+end.size()-start,"  t=texture2D(image,uv);");
    }
    return s;
}
std::unique_ptr<SceneShader> SceneShader::create(const GraphicsCaps& caps,Features features,std::string& why) {
    if(!caps.scene_shaders) {
        why="the scene shader needs GLSL 1.10; this context is "+caps.version;return nullptr;
    }
    std::unique_ptr<SceneShader> s(new SceneShader);
    s->features_=features;
    auto& m=*s->impl_;
    bool ok=true;
#define LOAD(type,name) m.name=reinterpret_cast<type>(gp::gl_proc("gl" #name));ok=ok && m.name;
    WOJ_SHADER_FUNCTIONS(LOAD)
    LOAD(PFNGLUNIFORM1FPROC,Uniform1f)
    LOAD(PFNGLUNIFORM2IPROC,Uniform2i)
    LOAD(PFNGLUNIFORM3FPROC,Uniform3f)
    LOAD(PFNGLACTIVETEXTUREPROC,ActiveTexture)
#undef LOAD
    if(!ok) {why="a required OpenGL shader function is missing";return nullptr;}
    auto compile=[&](GLenum type,const char* source)->GLuint {
        const GLuint shader=m.CreateShader(type);m.ShaderSource(shader,1,&source,nullptr);m.CompileShader(shader);
        GLint good=0;m.GetShaderiv(shader,GL_COMPILE_STATUS,&good);
        if(!good) {char log[1024]={};m.GetShaderInfoLog(shader,sizeof log,nullptr,log);why=std::string("scene shader: ")+log;m.DeleteShader(shader);return 0;}
        return shader;
    };
    const bool gl120=!caps.crisp_sampling;
    std::string vertex_source=gl120?scene_legacy_glsl(scene_vertex):scene_vertex;
    std::string fragment_source=SceneShader::fragment_source(features,gl120,why);
    if(fragment_source.empty())return nullptr;
    if(features.motion) {
        m.UniformMatrix4fv=reinterpret_cast<PFNGLUNIFORMMATRIX4FVPROC>(gp::gl_proc("glUniformMatrix4fv"));
        m.Disablei=reinterpret_cast<PFNGLDISABLEIPROC>(gp::gl_proc("glDisablei"));
        if(!m.UniformMatrix4fv || !m.Disablei){why="motion vector functions unavailable";return nullptr;}
        vertex_source.insert(vertex_source.find("void main"),"uniform mat4 pastEye;uniform vec4 skyFrustum;uniform int motionMode;out vec3 currentClip,pastClip;\n");
        vertex_source.insert(vertex_source.rfind('}'),R"GLSL(
           currentClip=gl_Position.xyw;pastClip=currentClip;
           if(motionMode==1){pastClip=(gl_ProjectionMatrix*(pastEye*e)).xyw;}
           if(motionMode==3){
               vec3 ray=vec3((currentClip.xy/currentClip.z+skyFrustum.zw)/skyFrustum.xy,-1.0);
               vec3 past=mat3(pastEye)*ray;
               pastClip=vec3(skyFrustum.xy*past.xy+skyFrustum.zw*past.z,-past.z);
           }
        )GLSL");
    }
    const GLuint vs=compile(GL_VERTEX_SHADER,vertex_source.c_str());
    const GLuint fs=vs?compile(GL_FRAGMENT_SHADER,fragment_source.c_str()):0;
    if(!vs || !fs) {if(vs)m.DeleteShader(vs);return nullptr;}
    m.program=m.CreateProgram();m.AttachShader(m.program,vs);m.AttachShader(m.program,fs);m.LinkProgram(m.program);
    m.DeleteShader(vs);m.DeleteShader(fs);
    GLint linked=0;m.GetProgramiv(m.program,GL_LINK_STATUS,&linked);
    if(!linked) {char log[1024]={};m.GetProgramInfoLog(m.program,sizeof log,nullptr,log);why=std::string("scene program: ")+log;return nullptr;}
    m.UseProgram(m.program);
    if(features.motion) {
        m.motion_matrix=m.GetUniformLocation(m.program,"pastEye");
        m.motion_mode=m.GetUniformLocation(m.program,"motionMode");
        m.sky_projection=m.GetUniformLocation(m.program,"skyFrustum");
    }
    m.Uniform1i(m.GetUniformLocation(m.program,"image"),0);
    m.crisp=m.GetUniformLocation(m.program,"crisp");m.Uniform1i(m.crisp,features.crisp?1:0);
    m.Uniform1i(m.GetUniformLocation(m.program,"radial"),features.radial?1:0);
    m.textured=m.GetUniformLocation(m.program,"textured");m.scale=m.GetUniformLocation(m.program,"rgb_scale");
    m.fog=m.GetUniformLocation(m.program,"fog");m.clamp_uv=m.GetUniformLocation(m.program,"clamp_uv");
    m.anchor=m.GetUniformLocation(m.program,"anchor");
    m.Uniform3f(m.anchor,0,0,0);
    m.additive=m.GetUniformLocation(m.program,"additive");
#define FIND(name) m.name=m.GetUniformLocation(m.program,#name);
    FIND(axis_x) FIND(axis_z) FIND(walls) FIND(roof) FIND(veil) FIND(reveal)
    FIND(haze) FIND(sky) FIND(haze_colour) FIND(haze_up) FIND(haze_camera_y) FIND(haze_base) FIND(haze_span) FIND(haze_density) FIND(haze_radius)
#undef FIND
    m.Uniform1i(m.haze,0);m.Uniform1i(m.sky,0);
    m.emission_gain=m.GetUniformLocation(m.program,"emission_gain");m.emission_masked=m.GetUniformLocation(m.program,"emission_masked");
    m.Uniform1i(m.GetUniformLocation(m.program,"emission_mask"),1);
    m.ui_emission=m.GetUniformLocation(m.program,"ui_emission");
    if(features.bloom)m.Uniform1i(m.ui_emission,0);
    if(features.surface) {
        m.surface_class=m.GetUniformLocation(m.program,"surface_class");
        m.Uniform1i(m.surface_class,-1);m.surface_written=-1;
        m.Uniform1i(m.GetUniformLocation(m.program,"surface_view"),SURFACE_VIEW_NONE);
        m.Uniform1i(m.GetUniformLocation(m.program,"surface_elements"),0);
        m.Uniform1i(m.GetUniformLocation(m.program,"surface_stepped"),1);
        m.surface_metal=m.GetUniformLocation(m.program,"surface_metal");m.surface_lit=m.GetUniformLocation(m.program,"surface_lit");
        m.surface_from=m.GetUniformLocation(m.program,"surface_from");
        m.Uniform1i(m.surface_metal,0);m.Uniform1i(m.surface_lit,0);m.metal_written=m.lit_written=0;
        m.Uniform1i(m.GetUniformLocation(m.program,"surface_lit_mask"),1);   // the bloom mask's unit
        m.Uniform3f(m.surface_from,0,1,0);
        m.surface_fade=m.GetUniformLocation(m.program,"surface_fade");m.surface_planes=m.GetUniformLocation(m.program,"surface_planes");
        m.Uniform1f(m.surface_fade,0);m.Uniform1i(m.GetUniformLocation(m.program,"surface_depth"),SURFACE_DEPTH_UNIT);
    }
    m.UseProgram(0);
    if(glGetError()!=GL_NO_ERROR) {why="scene shader setup raised an OpenGL error";return nullptr;}
    return s;
}
// Today's fragment source for these features; with Features::surface the
// GLSL 1.30 source gains the surface stage first, then the same FURTHEST and
// motion insertions follow as without it.
std::string SceneShader::fragment_source(Features features,bool gl120,std::string& why) {
    const std::string bloom_source=features.bloom?bloom_fragment():std::string();
    const char* fragment=features.bloom?bloom_source.c_str():(features.haze||features.furthest)?scene_fragment_haze:scene_fragment;
    std::string fragment_source;
    if(features.surface) {
        if(gl120) {why="the surface stage needs GLSL 1.30";return {};}
        try {fragment_source=features.surface_elements?surface_set_fragment(fragment,features.bloom,features.surface_elements):surface_fragment(fragment,features.bloom);}
        catch(const std::logic_error& e) {why=std::string("the scene source no longer has the expected insertion points (")+e.what()+")";return {};}
    } else fragment_source=gl120?scene_legacy_glsl(fragment):fragment;
    if(features.furthest)fragment_source.insert(fragment_source.find('\n')+1,"#define FURTHEST\n");
    if(features.motion) {
        fragment_source.insert(fragment_source.find("void main"),"uniform int motionMode;in vec3 currentClip,pastClip;\n");
        if(!features.bloom)for(size_t i=0;(i=fragment_source.find("gl_FragColor",i))!=std::string::npos;)
            fragment_source.replace(i,12,"gl_FragData[0]");
        fragment_source.insert(fragment_source.find('{',fragment_source.find("void main"))+1,R"GLSL(
            vec2 velocity=vec2(0);
            if((motionMode==1 || motionMode==3) && pastClip.z>0.01 && currentClip.z>0.01)
                velocity=clamp(0.5*(currentClip.xy/currentClip.z-pastClip.xy/pastClip.z),vec2(-0.5),vec2(0.5));
            gl_FragData[2]=vec4(velocity,motionMode==1?log2(max(2.0,currentClip.z)):32.0,motionMode==2?0.0:1.0);
        )GLSL");
    }
    return fragment_source;
}
void SceneShader::begin(bool interface) {
    impl_->UseProgram(impl_->program);
    impl_->state=Impl::State{};
    if(features_.surface)impl_->surface_world=!interface;
    active_scene=this;
    if(features_.haze || features_.bloom) {impl_->Uniform1i(impl_->haze,0);impl_->Uniform1i(impl_->sky,0);}
    impl_->emission_override=-1;
    impl_->ui=interface && features_.bloom;impl_->ui_gain=0;impl_->ui_emitted=false;
    if(features_.bloom)impl_->Uniform1i(impl_->ui_emission,impl_->ui?1:0);
    sync();
}
void SceneShader::end() {
    if(active_scene!=this)return;
    if(impl_->motion)motion_view(nullptr,0);
    if(impl_->depth_bound) {
        impl_->ActiveTexture(GL_TEXTURE0+SURFACE_DEPTH_UNIT);glBindTexture(GL_TEXTURE_2D,0);impl_->ActiveTexture(GL_TEXTURE0);
        impl_->depth_bound=false;
    }
    if(impl_->state.unit1) {
        impl_->ActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,0);impl_->ActiveTexture(GL_TEXTURE0);
    }
    if(features_.bloom && impl_->ui) {impl_->Uniform1i(impl_->ui_emission,0);impl_->ui=false;}
    impl_->UseProgram(0);
    active_scene=nullptr;
}
void SceneShader::motion_view(const float* matrix,int mode) {
    auto& m=*impl_;
    if(!features_.motion || active_scene!=this)return;
    if(matrix && !std::equal(m.last_motion.begin(),m.last_motion.end(),matrix)) {
        std::copy_n(matrix,16,m.last_motion.begin());m.UniformMatrix4fv(m.motion_matrix,1,GL_FALSE,matrix);
    }
    if(m.motion!=mode){
        if(!m.motion && mode)m.Disablei(GL_BLEND,2);
        m.motion=mode;m.Uniform1i(m.motion_mode,mode);
    }
}
void SceneShader::motion_sky(const float* matrix,const float* p) {
    motion_view(matrix,3);
    impl_->Uniform4f(impl_->sky_projection,p[0],p[5],p[8],p[9]);
}
void SceneShader::motion_blending() {
    if(impl_->motion)impl_->Disablei(GL_BLEND,2);
}
void SceneShader::anchor(const double eye[3]) {
    if(active_scene==this && (features_.radial || features_.haze))impl_->Uniform3f(impl_->anchor,float(eye[0]),float(eye[1]),float(eye[2]));
}
void SceneShader::haze(const Haze* h) {
    auto& m=*impl_;
    if(active_scene!=this || !features_.haze)return;
    m.Uniform1i(m.haze,h?1:0);
    if(!h)return;
    m.Uniform3f(m.haze_colour,h->colour[0],h->colour[1],h->colour[2]);
    m.Uniform3f(m.haze_up,h->up[0],h->up[1],h->up[2]);
    m.Uniform1f(m.haze_camera_y,h->camera_y);m.Uniform1f(m.haze_base,h->base);m.Uniform1f(m.haze_span,h->span);
    m.Uniform1f(m.haze_density,h->density);m.Uniform1f(m.haze_radius,h->radius);
}
void SceneShader::dome(const double view[16],const float walls[4],float roof,float veil) {
    if(active_scene!=this || !features_.furthest)return;
    auto& m=*impl_;
    m.Uniform3f(m.axis_x,view[0],view[1],view[2]);
    m.Uniform3f(m.haze_up,view[4],view[5],view[6]);
    m.Uniform3f(m.axis_z,view[8],view[9],view[10]);
    m.Uniform4f(m.walls,walls[0],walls[1],walls[2],walls[3]);
    m.Uniform1f(m.roof,roof);m.Uniform1f(m.veil,veil);
}
void SceneShader::lattice(const float reveal[3]) {
    if(active_scene==this && features_.furthest)
        impl_->Uniform3f(impl_->reveal,reveal[0],reveal[1],reveal[2]);
}
void SceneShader::sky(bool on) {
    if(active_scene==this && features_.haze)impl_->Uniform1i(impl_->sky,on?1:0);
}
void SceneShader::emission(GLuint texture,float gain,GLuint mask) {
    auto& e=impl_->emission[texture];e.gain=gain;e.mask=mask;e.glows=true;
}
void SceneShader::surface_class(GLuint texture,int surface_class) {
    if(features_.surface && surface_class>=0 && surface_class<SURFACE_CLASS_COUNT)impl_->emission[texture].surface_class=surface_class;
}
void SceneShader::surface_world(bool world) {
    if(!features_.surface || impl_->surface_world==world)return;
    impl_->surface_world=world;
    if(active_scene==this)sync();
}
void SceneShader::surface_setup(int view,unsigned elements,bool stepped) {
    auto& m=*impl_;
    if(!features_.surface)return;
    m.surface_view=view>=SURFACE_VIEW_NONE && view<=surface::view_light?view:SURFACE_VIEW_NONE;
    m.UseProgram(m.program);
    m.Uniform1i(m.GetUniformLocation(m.program,"surface_view"),m.surface_view);
    m.Uniform1i(m.GetUniformLocation(m.program,"surface_elements"),GLint(elements));
    m.Uniform1i(m.GetUniformLocation(m.program,"surface_stepped"),stepped?1:0);
    m.metal_elements=int(elements&(SURFACE_METAL|SURFACE_EDGE));
    m.UseProgram(active_scene?active_scene->impl_->program:0);
}
void SceneShader::surface_depth(GLuint depth,const float planes[2]) {
    auto& m=*impl_;
    if(active_scene!=this || !features_.surface)return;
    m.ActiveTexture(GL_TEXTURE0+SURFACE_DEPTH_UNIT);glBindTexture(GL_TEXTURE_2D,depth);m.ActiveTexture(GL_TEXTURE0);
    m.depth_bound=true;
    m.Uniform4f(m.surface_planes,1.f/planes[0],1.f/planes[1],0,0);
}
void SceneShader::surface_fade(float distance) {
    auto& m=*impl_;
    if(active_scene==this && features_.surface)m.Uniform1f(m.surface_fade,m.depth_bound?distance:0.f);
}
void SceneShader::surface_from(const float direction[3]) {
    auto& m=*impl_;
    if(!features_.surface || !m.metal_elements)return;
    if(active_scene!=this)m.UseProgram(m.program);
    m.Uniform3f(m.surface_from,direction[0],direction[1],direction[2]);
    if(active_scene!=this)m.UseProgram(active_scene?active_scene->impl_->program:0);
}
int SceneShader::surface_view() const {return features_.surface?impl_->surface_view:SURFACE_VIEW_NONE;}
void SceneShader::invalidate() {
    auto& m=*impl_;
    m.state=Impl::State{};
    m.last_motion.fill(std::numeric_limits<float>::quiet_NaN());
    if(features_.surface)m.surface_written=-2,m.metal_written=m.lit_written=-1;
}
void SceneShader::clear_emission() {impl_->emission.clear();}
void SceneShader::emission_override(float gain) {
    if(impl_->emission_override==gain)return;
    impl_->emission_override=gain;
    if(active_scene==this)sync();
}
void SceneShader::interface_emission(float gain) {
    if(impl_->ui_gain==gain)return;
    impl_->ui_gain=gain;
    if(active_scene==this && impl_->ui)sync();
}
void SceneShader::smooth_sampling(bool on) {
    if(impl_->smooth==on)return;
    impl_->smooth=on;
    if(active_scene==this)sync();
}
bool SceneShader::interface_emitted() const {return impl_->ui_emitted;}
void SceneShader::sync() {
    auto& m=*impl_;
    Impl::State s;
    s.textured=glIsEnabled(GL_TEXTURE_2D)?1:0;
    s.fog=glIsEnabled(GL_FOG)?1:0;
    GLint mode=GL_MODULATE;glGetTexEnviv(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,&mode);
    s.scale=1;
    if(mode==GL_COMBINE)glGetTexEnvfv(GL_TEXTURE_ENV,GL_RGB_SCALE,&s.scale);
    GLint bound=0;
    if(s.textured && (features_.crisp || features_.bloom || features_.surface))glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);
    s.clamp_s=s.clamp_t=0;s.crisp=features_.crisp && !m.smooth?1:0;
    if(features_.crisp && bound) {
        GLint wrap=GL_REPEAT;
        glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,&wrap);s.clamp_s=wrap!=GL_REPEAT;
        glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,&wrap);s.clamp_t=wrap!=GL_REPEAT;
    }
    s.additive=0;
    if((features_.haze || features_.bloom) && glIsEnabled(GL_BLEND)) {
        GLint destination=GL_ZERO;glGetIntegerv(GL_BLEND_DST,&destination);
        s.additive=destination==GL_ONE?1:0;
    }
    s.gain=0;s.mask=0;
    if(features_.bloom) {
        // The catalogue's gain for the bound texture; otherwise additive
        // (light-adding) draws glow at the lamp gain, everything else not at all.
        const auto found=s.textured && bound ? m.emission.find(GLuint(bound)) : m.emission.end();
        if(m.ui) {s.gain=m.ui_gain;if(s.gain>0)m.ui_emitted=true;}
        else if(m.emission_override>=0)s.gain=m.emission_override;
        else if(found!=m.emission.end() && found->second.glows) {s.gain=found->second.gain;s.mask=found->second.mask;}
        else if(s.additive)s.gain=additive_gain;
    }
    if(features_.surface) {
        // The class of this draw: -1 outside the world (the cockpit and the
        // interface pass), the texture's class, 0 untextured or unlisted.
        int k=-1;
        if(m.surface_world && !m.ui) {
            const auto found=s.textured && bound ? m.emission.find(GLuint(bound)) : m.emission.end();
            k=found!=m.emission.end()?found->second.surface_class:SURFACE_CLASS_NONE;
        }
        // The metal rows wait for the user: without metal or edge named, and
        // outside the views, they are class 0, so hold leaves craft alone.
        if(k==SURFACE_CLASS_METAL && !m.metal_elements && m.surface_view==SURFACE_VIEW_NONE)k=SURFACE_CLASS_NONE;
        if(k!=m.surface_written) {if(m.surface_class>=0)m.Uniform1i(m.surface_class,k);m.surface_written=k;}
        if(m.metal_elements) {
            // Painted metal: opaque draws only, and not a texture that glows as
            // a whole. Its bloom mask goes to the bloom mask's unit.
            int metal=0;
            if(k==SURFACE_CLASS_METAL && !glIsEnabled(GL_BLEND)) {
                const auto& record=m.emission.at(GLuint(bound));
                if(!record.glows || record.gain<=0 || record.mask) {metal=m.metal_elements;s.unit1=record.mask;}
            }
            const int lit=metal && s.unit1?1:0;
            if(metal!=m.metal_written) {m.Uniform1i(m.surface_metal,metal);m.metal_written=metal;}
            if(lit!=m.lit_written) {m.Uniform1i(m.surface_lit,lit);m.lit_written=lit;}
        }
        // Layer views count fragments: every one adds, whatever its material.
        if(m.surface_view>=SURFACE_VIEW_LAYERS) {glEnable(GL_BLEND);if(m.motion)m.Disablei(GL_BLEND,2);glBlendFunc(GL_ONE,GL_ONE);}
    }
    if(s.mask)s.unit1=s.mask;
    if(s==m.state)return;
    if((features_.bloom || m.metal_elements) && (s.unit1!=m.state.unit1 || m.state.gain<0)) {
        m.ActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,s.unit1);m.ActiveTexture(GL_TEXTURE0);
    }
    if(features_.bloom && (s.gain!=m.state.gain || s.mask!=m.state.mask)) {
        m.Uniform1f(m.emission_gain,s.gain);m.Uniform1i(m.emission_masked,s.mask?1:0);
    }
    if(s.additive!=m.state.additive)m.Uniform1i(m.additive,s.additive);
    if(features_.crisp && s.crisp!=m.state.crisp)m.Uniform1i(m.crisp,s.crisp);
    if(s.textured!=m.state.textured)m.Uniform1i(m.textured,s.textured);
    if(s.fog!=m.state.fog)m.Uniform1i(m.fog,s.fog);
    if(s.scale!=m.state.scale)m.Uniform1f(m.scale,s.scale);
    if(features_.crisp && (s.clamp_s!=m.state.clamp_s || s.clamp_t!=m.state.clamp_t))
        m.Uniform2i(m.clamp_uv,s.clamp_s,s.clamp_t);
    m.state=s;
}
namespace scene_gl {
void enable(GLenum cap) {glEnable(cap);if(active_scene){if(cap==GL_BLEND)active_scene->motion_blending();active_scene->sync();}}
void disable(GLenum cap) {glDisable(cap);if(active_scene)active_scene->sync();}
void tex_env(GLenum target,GLenum name,GLint value) {glTexEnvi(target,name,value);if(active_scene)active_scene->sync();}
void tex_envf(GLenum target,GLenum name,GLfloat value) {glTexEnvf(target,name,value);if(active_scene)active_scene->sync();}
void bind_texture(GLenum target,GLuint texture) {glBindTexture(target,texture);if(active_scene)active_scene->sync();}
void bind_hud_texture(GLuint colour,GLuint phosphor_ink) {
    bind_texture(GL_TEXTURE_2D,phosphor_pass!=PhosphorPass::none && phosphor_ink?phosphor_ink:colour);
}
void fog_anchor(const double eye[3]) {if(active_scene)active_scene->anchor(eye);}
void blend_func(GLenum source,GLenum destination) {
    if(phosphor_pass==PhosphorPass::mask)
        glBlendFuncSeparate(source,destination,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    else glBlendFunc(source,phosphor_pass==PhosphorPass::legacy?GL_ONE:destination);
    if(active_scene)active_scene->sync();
}
void haze(const SceneShader::Haze* h) {if(active_scene)active_scene->haze(h);}
void haze_sky(bool on) {if(active_scene)active_scene->sky(on);}
void surface_world(bool world) {if(active_scene)active_scene->surface_world(world);}
void emission_override(float gain) {if(active_scene)active_scene->emission_override(gain);}
void smooth_sampling(bool on) {if(active_scene)active_scene->smooth_sampling(on);}
void interface_emission(float gain) {
    interface_emission(gain,gain==SceneShader::hud_gain);
}
void interface_emission(float bloom_gain,bool phosphor_ink) {
    if(active_scene)active_scene->interface_emission(bloom_gain);
    if(phosphor_pass!=PhosphorPass::none) {
        const GLboolean ink=phosphor_ink;
        glColorMask(ink,ink,ink,phosphor_pass==PhosphorPass::mask && ink);
        if(phosphor_pass==PhosphorPass::legacy)glStencilMask(ink?1:0);
    }
}

void draw_phosphor_mask(const std::function<void()>& ink) {
    struct Reset { ~Reset() {phosphor_pass=PhosphorPass::none;} } reset;
    phosphor_pass=PhosphorPass::mask;
    interface_emission(0);
    blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    ink();
}
void legacy_hud_phosphor(GLuint& list,GLuint white,int intensity,const std::function<void()>& draw) {
    if(!list)list=glGenLists(1);
    if(!list)return; // The clean HUD has already drawn.
    // Capture this layer's material, geometry and colour once. In particular,
    // keep the source alpha of a glyph or a translucent radar contact. Never
    // sample scenery, the cockpit or a lower-resolution picture of the HUD.
    glNewList(list,GL_COMPILE);
    phosphor_pass=PhosphorPass::legacy;
    glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    glStencilMask(0);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    glDisable(GL_TEXTURE_2D);
    glColor4f(1,1,1,1);
    try {draw();}
    catch(...) {phosphor_pass=PhosphorPass::none;glEndList();throw;}
    phosphor_pass=PhosphorPass::none;
    glEndList();

    glPushAttrib(GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_LINE_BIT|GL_STENCIL_BUFFER_BIT|GL_SCISSOR_BIT);
    glActiveTexture(GL_TEXTURE1);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,white);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
    glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE0_RGB,GL_PREVIOUS);
    glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE1_RGB,GL_CONSTANT);
    glTexEnvi(GL_TEXTURE_ENV,GL_OPERAND0_RGB,GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV,GL_OPERAND1_RGB,GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV,GL_RGB_SCALE,1);
    glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_ALPHA,GL_REPLACE);
    glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE0_ALPHA,GL_PREVIOUS);
    glTexEnvi(GL_TEXTURE_ENV,GL_OPERAND0_ALPHA,GL_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV,GL_ALPHA_SCALE,1);
    auto weight=[&](float w) {
        glActiveTexture(GL_TEXTURE1);
        const GLfloat rgba[]={w,w,w,1};
        glTexEnvfv(GL_TEXTURE_ENV,GL_TEXTURE_ENV_COLOR,rgba);
        glActiveTexture(GL_TEXTURE0);
    };
    auto tap=[&](float dx,float dy) {
        glPushMatrix();
        glTranslatef(dx,dy,0);
        glCallList(list);
        glPopMatrix();
    };
    // GP1's 1.10 authored core and its extra high-end light. Two symmetric
    // rings approximate its narrow and broad Gaussians. On a ring of radius
    // sqrt(2)*sigma the x and y variances are both sigma squared. Offsets are
    // in the original HUD canvas, before any orbital or glyph transform.
    const float amount=std::clamp(intensity,0,100)/50.f;
    // The scene, including its shadows, has already finished. Mark covered
    // ink in bit zero while adding the core, then keep the halo outside it.
    // This prevents a broad bar or opaque letter from receiving its full glow
    // again at every tap. Colour-key holes remain open to adjacent light.
    GLint stencil=0;
    glGetIntegerv(GL_STENCIL_BITS,&stencil);
    if(stencil>0) {
        GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
        glEnable(GL_SCISSOR_TEST);glScissor(viewport[0],viewport[1],viewport[2],viewport[3]);
        glEnable(GL_STENCIL_TEST);glClearStencil(0);glStencilMask(1);glClear(GL_STENCIL_BUFFER_BIT);
        glStencilFunc(GL_ALWAYS,1,1);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
        glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.05f);
    }
    weight(.10f*amount+std::max(0.f,(amount-1.f)*.5f));
    tap(0,0);
    if(stencil>0) {
        glStencilFunc(GL_EQUAL,0,1);glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
        glDisable(GL_ALPHA_TEST);
    }
    constexpr float diagonal=.70710678f;
    auto ring=[&](float sigma,float opacity,bool diagonals) {
        const float r=1.41421356f*sigma;
        weight(opacity*amount/(diagonals?8.f:4.f));
        tap(-r,0);tap(r,0);tap(0,-r);tap(0,r);
        if(diagonals) {
            const float d=r*diagonal;
            tap(-d,-d);tap(d,-d);tap(-d,d);tap(d,d);
        }
    };
    if(stencil>0) {
        ring(.168f,.36f,false);
        ring(.6f,.30f,true);
    }
    glPopAttrib();
}
}

SceneTarget::SceneTarget(AntiAliasing requested,const GraphicsCaps& caps,bool bloom) : impl_(std::make_unique<Impl>()) {
    motion_capable_=caps.post_processing && caps.framebuffers && impl_->load(true);
    if(!motion_capable_)motion_unavailable_=caps.post_processing && caps.framebuffers?"motion vector functions are missing":
        "it needs OpenGL 3.0 and GLSL 1.30; this context is "+caps.version;
    if(bloom) {
        // Bloom first: it needs the same framebuffers and GLSL 1.30 programs.
        auto no_bloom=[&](const std::string& why) {notes_.push_back("bloom is unavailable: "+why+"; the game runs without it");};
        if(!caps.framebuffers || !caps.post_processing)no_bloom("it needs OpenGL 3.0 and GLSL 1.30; this context is "+caps.version);
        else if(!impl_->load(true))no_bloom("a required OpenGL function is missing");
        else if(const auto why=impl_->open_bloom();!why.empty())no_bloom(why);
        else bloom_=true;
        while(glGetError()!=GL_NO_ERROR) {}
    }
    if(requested==AntiAliasing::off)return;
    const char* name=requested==AntiAliasing::smaa?"SMAA":requested==AntiAliasing::msaa2?"MSAA 2x":"MSAA 4x";
    auto refuse=[&](const std::string& why) {
        notes_.push_back(std::string(name)+" is unavailable: "+why+"; anti-aliasing is off");
        const bool keep=bloom_;
        impl_->close();mode_=AntiAliasing::off;samples_=0;
        // Bloom keeps the plain offscreen target; its program must be rebuilt.
        bloom_=keep && impl_->open_bloom().empty();
    };
    const bool smaa=requested==AntiAliasing::smaa;
    const int samples=requested==AntiAliasing::msaa2?2:requested==AntiAliasing::msaa4?4:0;
    if(!caps.framebuffers) {refuse("OpenGL "+caps.version+" has no framebuffer objects");return;}
    if(smaa && !caps.post_processing) {refuse("SMAA needs OpenGL 3.0 and GLSL 1.30; this context is "+caps.version);return;}
    if(samples>caps.max_samples) {refuse("the driver supports at most "+std::to_string(caps.max_samples)+" samples");return;}
    if(!impl_->load(smaa || bloom_)) {refuse("a required OpenGL function is missing");return;}
    while(glGetError()!=GL_NO_ERROR) {}
    mode_=requested;samples_=samples;
    // The first game first tests an actual allocation and refuses a driver that
    // substitutes another sample count instead of silently changing the mode.
    if(samples) {
        Impl::Target probe;
        const auto why=impl_->make(probe,64,64,samples,true);
        impl_->drop(probe);
        if(!why.empty()) {refuse(why);return;}
    }
    if(smaa)
        if(const auto why=impl_->open_smaa();!why.empty()) {refuse(why);return;}
    if(const GLenum e=glGetError();e!=GL_NO_ERROR) {
        char text[48];std::snprintf(text,sizeof text,"OpenGL error 0x%04x during setup",e);refuse(text);return;
    }
}
SceneTarget::~SceneTarget() {if(impl_)impl_->close();}

bool SceneTarget::prepare_motion(int w,int h) {
    if(!motion_capable_) {
        // Graphics Setup greys Remastered out here; a settings file that still
        // asks for it draws as Off, and the log says why once.
        if(!motion_reported_)std::fprintf(stderr,"[graphics] Remastered flight blur is unavailable (%s); flight is drawn without blur\n",
                                          motion_unavailable_.c_str());
        motion_reported_=true;
        return false;
    }
    if(w<=0 || h<=0)return false;
    auto& m=*impl_;
    if(m.shutter && m.motion_w==w && m.motion_h==h)return true;
    std::string error;
    if(!m.shutter) {
        m.shutter=m.link(shutter_shader::gather,error,m.smaa);
        if(m.shutter)m.maximum=m.link(shutter_shader::maximum,error,false);
        if(m.maximum) {
            m.UseProgram(m.maximum);m.Uniform1i(m.GetUniformLocation(m.maximum,"vectors"),0);
            m.reduction_stage=m.GetUniformLocation(m.maximum,"stage");
            m.reduction_block=m.GetUniformLocation(m.maximum,"block");
            m.viewport_pixels=m.GetUniformLocation(m.maximum,"viewportPixels");
            m.reduction_longest=m.GetUniformLocation(m.maximum,"maximumLength");
            m.UseProgram(m.shutter);
            m.Uniform1i(m.GetUniformLocation(m.shutter,"sceneImage"),0);
            m.Uniform1i(m.GetUniformLocation(m.shutter,"motionImage"),1);
            m.Uniform1i(m.GetUniformLocation(m.shutter,"tileImage"),2);
            if(m.smaa){
                m.Uniform1i(m.GetUniformLocation(m.shutter,"blendWeights"),3);
                m.shutter_metrics=m.GetUniformLocation(m.shutter,"metrics");
            }
            m.scene_rect=m.GetUniformLocation(m.shutter,"sceneRect");
            m.gather_pixels=m.GetUniformLocation(m.shutter,"viewportPixels");
            m.gather_longest=m.GetUniformLocation(m.shutter,"maximumLength");
            m.tile_size=m.GetUniformLocation(m.shutter,"tileSize");
            m.UseProgram(0);
            if(!m.vao)m.GenVertexArrays(1,&m.vao);
        }
    }
    // The longest trail is a fixed share of the drawable height, so the blur
    // looks the same at every resolution. A tile is at least as long as the
    // trail at full intensity: the 3 x 3 tiles around a pixel hold every
    // surface whose trail can reach it, at any Blur Intensity.
    m.longest=std::max(4.f,shutter_shader::longest_trail*h);
    m.tile_block=std::max(1,int(std::ceil(m.longest/Impl::block)));
    const int tile=Impl::block*m.tile_block;
    if(error.empty())error=m.make(m.velocity,w,h,0,false,GL_RGBA16F);
    if(error.empty())error=m.make(m.block_max,(w+Impl::block-1)/Impl::block,(h+Impl::block-1)/Impl::block,0,false,GL_RGBA16F);
    if(error.empty())error=m.make(m.tile_max,(w+tile-1)/tile,(h+tile-1)/tile,0,false,GL_RGBA16F);
    if(error.empty())error=m.make(m.neighbour_max,(w+tile-1)/tile,(h+tile-1)/tile,0,false,GL_RGBA16F);
    if(error.empty() && samples_) {
        if(!m.velocity_ms)m.GenRenderbuffers(1,&m.velocity_ms);
        m.BindRenderbuffer(GL_RENDERBUFFER,m.velocity_ms);
        m.RenderbufferStorageMultisample(GL_RENDERBUFFER,samples_,GL_RGBA16F,w,h);
        m.BindRenderbuffer(GL_RENDERBUFFER,0);
    }
    if(error.empty() && begin(w,h,true)){
        m.BindFramebuffer(GL_FRAMEBUFFER,0);m.motion_w=w;m.motion_h=h;
        std::fprintf(stderr,"[graphics] Remastered flight blur: motion vectors %dx%d, trails up to %.0f px at full intensity, %d px tiles\n",
                     w,h,double(m.longest),tile);
        return true;
    }
    motion_capable_=false;motion_reported_=true;
    if(error.empty())error="the motion-vector attachment is incomplete";
    std::fprintf(stderr,"[graphics] Remastered flight blur is unavailable (%s); flight is drawn without blur\n",error.c_str());
    return false;
}

bool SceneTarget::begin(int w,int h,bool motion) {
    if(!active() && !motion)return false;
    auto& m=*impl_;
    std::string why;
    if(samples_)why=m.make(m.scene,w,h,samples_,true);
    // SMAA reads the scene as a texture: draw straight into it without MSAA.
    if(why.empty())why=m.make(m.resolved,w,h,0,!samples_);
    if(why.empty() && m.smaa) {
        why=m.make(m.edges,w,h,0,false,GL_RG8);
        if(why.empty())why=m.make(m.weights,w,h,0,false);
    }
    if(!why.empty()) {
        // A resize the driver cannot back (for example out of memory) turns
        // anti-aliasing and bloom off for the rest of the session rather than stopping.
        notes_.push_back("anti-aliasing and bloom turned off at "+std::to_string(w)+"x"+std::to_string(h)+": "+why);
        std::fprintf(stderr,"[graphics] %s\n",notes_.back().c_str());
        m.close();mode_=AntiAliasing::off;samples_=0;bloom_=false;cast_light_=false;
        return false;
    }
    m.width=w;m.height=h;
    const GLuint scene=samples_?m.scene.framebuffer:m.resolved.framebuffer;
    m.bloom_on=false;
    if(bloom_ && (bloom_strength_>0 || lens_flare_)) {
        if(const auto failed=m.bloom_targets(w,h,samples_,scene);!failed.empty()) {
            notes_.push_back("bloom turned off at "+std::to_string(w)+"x"+std::to_string(h)+": "+failed);
            std::fprintf(stderr,"[graphics] %s\n",notes_.back().c_str());
            m.BindFramebuffer(GL_FRAMEBUFFER,scene);
            m.FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,0,0);
            m.drop_bloom_targets();bloom_=false;
            while(glGetError()!=GL_NO_ERROR) {}
        } else m.bloom_on=true;
    }
    m.BindFramebuffer(GL_FRAMEBUFFER,scene);
    m.recording_motion=motion;
    if(motion) {
        auto& target=samples_?m.scene:m.resolved;
        const auto attachment=samples_?m.velocity_ms:m.velocity.colour_texture;
        if(target.motion_attachment!=attachment) {
            if(samples_)m.FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT2,GL_RENDERBUFFER,attachment);
            else m.FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT2,GL_TEXTURE_2D,attachment,0);
            if(m.CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
                m.FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT2,GL_RENDERBUFFER,0);
                m.BindFramebuffer(GL_FRAMEBUFFER,0);m.recording_motion=false;return false;
            }
            target.motion_attachment=attachment;
        }
        const GLenum buffers[]={GL_COLOR_ATTACHMENT0,m.bloom_on?GLenum(GL_COLOR_ATTACHMENT1):GLenum(GL_NONE),GL_COLOR_ATTACHMENT2};
        m.DrawBuffers(3,buffers);
    } else if(m.DrawBuffers) {
        // Colour and emission while bloom is on; colour alone otherwise, so
        // the scene clear and draws leave the emission attachment untouched.
        const GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
        m.DrawBuffers(m.bloom_on?2:1,buffers);
    }
    return true;
}

void SceneTarget::finish(const int* rect,const int* scene_rect,GLuint output) {
    auto& m=*impl_;
    const int w=m.width, h=m.height;
    if(!m.resolved.framebuffer)return;
    const bool expose=m.recording_motion && rect;
    if(m.recording_motion) {
        if(samples_) {
            m.BindFramebuffer(GL_READ_FRAMEBUFFER,m.scene.framebuffer);glReadBuffer(GL_COLOR_ATTACHMENT2);
            m.BindFramebuffer(GL_DRAW_FRAMEBUFFER,m.velocity.framebuffer);
            m.BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        }
        m.BindFramebuffer(GL_FRAMEBUFFER,samples_?m.scene.framebuffer:m.resolved.framebuffer);
        const GLenum colour=GL_COLOR_ATTACHMENT0;m.DrawBuffers(1,&colour);glReadBuffer(colour);
        m.recording_motion=false;
    }
    glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);if(!output)glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    if(samples_) {
        m.BindFramebuffer(GL_READ_FRAMEBUFFER,m.scene.framebuffer);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        m.BindFramebuffer(GL_DRAW_FRAMEBUFFER,m.resolved.framebuffer);
        if(m.DrawBuffers) {const GLenum colour=GL_COLOR_ATTACHMENT0;m.DrawBuffers(1,&colour);}
        m.BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    }
    // Submit the world while the CPU prepares the postprocess and instruments.
    if(expose)glFlush();
    if(m.bloom_on) {m.bloom_composite(bloom_strength_,lens_flare_,scene_rect,glare_on_?glare_:nullptr,engine_glare_on_?engine_glare_:nullptr,engine_cut_);glViewport(0,0,w,h);}
    glare_on_=false;engine_glare_on_=false;
    if(m.smaa) {
        glViewport(0,0,w,h);
        m.BindVertexArray(m.vao);
        m.smaa_pass(0,m.edges.framebuffer,{m.resolved.colour_texture});
        m.smaa_pass(1,m.weights.framebuffer,{m.edges.colour_texture,m.area,m.search});
        // With the flight blur the gather applies the neighbourhood blend.
        if(!expose)m.smaa_pass(2,output,{m.resolved.colour_texture,m.weights.colour_texture});
        // Clear units 2, 1 and 0 and leave unit 0 active for the fixed-function HUD.
        for(int unit=2;unit>=0;--unit) {m.ActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,0);}
        m.UseProgram(0);m.BindVertexArray(0);
    } else if(!expose) {
        m.BindFramebuffer(GL_READ_FRAMEBUFFER,m.resolved.framebuffer);
        m.BindFramebuffer(GL_DRAW_FRAMEBUFFER,output);
        m.BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    }
    m.BindFramebuffer(GL_FRAMEBUFFER,output);
    if(expose) {
        // Reduce the motion field to the fastest and second motions of each
        // 8 x 8 block, then of each tile, then of each tile's neighbourhood.
        // Blur Intensity scales every displacement and the longest trail.
        const float gain=shutter_shader::full_intensity_gain*blur_share_,longest=m.longest*blur_share_;
        m.BindVertexArray(m.vao);m.UseProgram(m.maximum);
        m.Uniform2f(m.viewport_pixels,gain*rect[2],gain*rect[3]);
        m.Uniform1f(m.reduction_longest,longest);
        m.ActiveTexture(GL_TEXTURE0);
        auto reduce=[&](const Impl::Target& source,const Impl::Target& dest,int stage,int block) {
            m.Uniform1i(m.reduction_stage,stage);m.Uniform1i(m.reduction_block,block);
            m.BindFramebuffer(GL_FRAMEBUFFER,dest.framebuffer);
            glViewport(0,0,dest.w,dest.h);glBindTexture(GL_TEXTURE_2D,source.colour_texture);
            glDrawArrays(GL_TRIANGLES,0,3);
        };
        reduce(m.velocity,m.block_max,0,Impl::block);
        reduce(m.block_max,m.tile_max,1,m.tile_block);
        reduce(m.tile_max,m.neighbour_max,2,3);
        m.BindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,w,h);m.UseProgram(m.shutter);
        m.Uniform2f(m.gather_pixels,gain*rect[2],gain*rect[3]);
        m.Uniform1f(m.gather_longest,longest);
        m.Uniform1i(m.tile_size,Impl::block*m.tile_block);
        if(m.smaa) {
            m.Uniform4f(m.shutter_metrics,1.f/w,1.f/h,float(w),float(h));
            m.ActiveTexture(GL_TEXTURE3);glBindTexture(GL_TEXTURE_2D,m.weights.colour_texture);
        }
        m.ActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,m.neighbour_max.colour_texture);
        // Screen Adjust can shift part of the viewport outside the drawable.
        // Integer reads must stay inside the allocated colour image.
        m.Uniform4f(m.scene_rect,(std::max(0,rect[0])+.5f)/w,(std::max(0,rect[1])+.5f)/h,
                    (std::min(w,rect[0]+rect[2])-.5f)/w,(std::min(h,rect[1]+rect[3])-.5f)/h);
        m.ActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,m.velocity.colour_texture);
        m.ActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,m.resolved.colour_texture);
        glDrawArrays(GL_TRIANGLES,0,3);
        for(int i=m.smaa?3:2;i>=0;--i){m.ActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,0);}
        m.UseProgram(0);m.BindVertexArray(0);
    }
}

// [Graphics] Effects = medium: the first game's cast light (fx_light_pass.inc,
// docs/WEAPON-EFFECTS.md#cast-light). For each pixel it rebuilds the
// surface's eye-space position from the depth, measures its distance and
// slope to each light and multiplies the colour already there:
// result = colour * (1 + light), capped at limit. Multiplying keeps
// textures, haze and black as they are. The depth is read from a copy, so
// the scene's own is never read while it is bound for drawing.
static const char* cast_light_fragment=
    "out vec4 colour;\n"
    "uniform sampler2D depthImage;\n"
    "uniform vec4 lens;\n"       // projection [0], [5], [8], [9]
    "uniform vec2 planes;\n"     // 1/near and 1/far
    "uniform vec4 viewport;\n"   // the scene's x, y, width and height in drawable pixels
    "uniform int count;\n"
    "uniform float limit;\n"
    "uniform vec4 lightPosition[16];\n"   // eye space, radius squared
    "uniform vec3 lightColour[16];\n"
    "vec3 surface(ivec2 p){\n"
    "    float depth=texelFetch(depthImage,clamp(p,ivec2(0),textureSize(depthImage,0)-1),0).r;\n"
    "    vec2 ndc=(vec2(p)+.5-viewport.xy)/viewport.zw*2.-1.;\n"
    "    float ahead=1./mix(planes.x,planes.y,depth);\n"
    "    return vec3((ndc+lens.zw)/lens.xy*ahead,-ahead);\n"
    "}\n"
    "void main(){\n"
    "    ivec2 p=ivec2(gl_FragCoord.xy);\n"
    "    if(texelFetch(depthImage,p,0).r>=1.)discard;\n"   // sky
    "    vec3 P=surface(p),l=surface(p-ivec2(1,0)),r=surface(p+ivec2(1,0)),d=surface(p-ivec2(0,1)),u=surface(p+ivec2(0,1));\n"
    // The nearer neighbour on each axis gives the surface's own slope, not
    // the step to whatever stands behind its edge.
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
// A copy of the scene's depth to read while the scene is drawn: the cast light
// and the soft smoke edges share it. False when the driver refuses it.
bool SceneTarget::Impl::depth_texture(int w,int h,GLuint back) {
    auto& m=*this;
    if(m.light_w==w && m.light_h==h)return true;
    if(m.light_depth)glDeleteTextures(1,&m.light_depth);
    if(m.light_depth_fbo)m.DeleteFramebuffers(1,&m.light_depth_fbo);
    m.light_depth=m.light_depth_fbo=0;m.light_w=m.light_h=0;
    glGenTextures(1,&m.light_depth);glBindTexture(GL_TEXTURE_2D,m.light_depth);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH24_STENCIL8,w,h,0,GL_DEPTH_STENCIL,GL_UNSIGNED_INT_24_8,nullptr);
    glBindTexture(GL_TEXTURE_2D,0);
    m.GenFramebuffers(1,&m.light_depth_fbo);m.BindFramebuffer(GL_FRAMEBUFFER,m.light_depth_fbo);
    m.FramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,m.light_depth,0);
    // Depth alone: a framebuffer with no colour draws and reads nothing.
    const GLenum none=GL_NONE;m.DrawBuffers(1,&none);glReadBuffer(GL_NONE);
    const bool complete=m.CheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    m.BindFramebuffer(GL_FRAMEBUFFER,back);
    if(!complete || glGetError()!=GL_NO_ERROR)return false;
    m.light_w=w;m.light_h=h;
    return true;
}
std::string SceneTarget::set_cast_light(bool on) {
    if(!on) {cast_light_=false;return {};}
    auto& m=*impl_;
    if(!m.load(true))return "a required OpenGL function is missing";
#if defined(GPED_CORE) && !defined(GPED_QT_WGL)
    m.Uniform4fv=&glUniform4fv;m.Uniform3fv=&glUniform3fv;
#else
    m.Uniform4fv=reinterpret_cast<PFNGLUNIFORM4FVPROC>(gp::gl_proc("glUniform4fv"));
    m.Uniform3fv=reinterpret_cast<PFNGLUNIFORM3FVPROC>(gp::gl_proc("glUniform3fv"));
#endif
    if(!m.Uniform4fv || !m.Uniform3fv)return "a required OpenGL function is missing";
    if(!m.light) {
        std::string error;
        m.light=m.link(cast_light_fragment,error,false);
        if(!m.light) {
            while(glGetError()!=GL_NO_ERROR) {}
            const auto at=error.find(": ");
            return "its program does not build ("+(at==std::string::npos?error:error.substr(at+2))+")";
        }
        m.UseProgram(m.light);m.Uniform1i(m.GetUniformLocation(m.light,"depthImage"),0);
        m.light_lens=m.GetUniformLocation(m.light,"lens");m.light_planes=m.GetUniformLocation(m.light,"planes");
        m.light_viewport=m.GetUniformLocation(m.light,"viewport");m.light_count=m.GetUniformLocation(m.light,"count");
        m.light_limit=m.GetUniformLocation(m.light,"limit");
        m.light_position=m.GetUniformLocation(m.light,"lightPosition[0]");m.light_colour=m.GetUniformLocation(m.light,"lightColour[0]");
        m.Uniform1f(m.light_limit,1.f);   // the most one pixel can gain: its colour times 2
        m.UseProgram(0);
        if(!m.vao)m.GenVertexArrays(1,&m.vao);
        std::fprintf(stderr,"[effects] Cast light: up to 16 lights a frame\n");
    }
    cast_light_=true;
    return {};
}
GLuint SceneTarget::copy_depth(const int rect[4]) {
    auto& m=*impl_;
    const GLuint scene=samples_?m.scene.framebuffer:m.resolved.framebuffer;
    GLint bound=0,read=0,active=0,texture=0;glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&bound);
    if(depth_refused_ || !m.resolved.framebuffer || GLuint(bound)!=scene || !m.BlitFramebuffer)return 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
    m.ActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    const GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST);
    const bool ready=m.depth_texture(m.width,m.height,scene);
    if(ready) {
        const int x0=std::max(0,rect[0]),y0=std::max(0,rect[1]),x1=std::min(m.width,rect[2]),y1=std::min(m.height,rect[3]);
        glDisable(GL_SCISSOR_TEST);
        m.BindFramebuffer(GL_READ_FRAMEBUFFER,scene);m.BindFramebuffer(GL_DRAW_FRAMEBUFFER,m.light_depth_fbo);
        m.BlitFramebuffer(x0,y0,x1,y1,x0,y0,x1,y1,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        if(scissor)glEnable(GL_SCISSOR_TEST);
    }
    m.BindFramebuffer(GL_DRAW_FRAMEBUFFER,scene);m.BindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(read));
    glBindTexture(GL_TEXTURE_2D,GLuint(texture));m.ActiveTexture(GLenum(active));
    if(const GLenum e=glGetError();!ready || e!=GL_NO_ERROR) {
        std::fprintf(stderr,"[effects] Smoke edges are off: the scene's depth cannot be copied (%dx%d, %d samples, OpenGL error 0x%04x)\n",m.width,m.height,samples_,e);
        depth_refused_=true;return 0;
    }
    if(!depth_reported_) {depth_reported_=true;std::fprintf(stderr,"[effects] Smoke edges: depth copy %dx%d samples=%d\n",m.width,m.height,samples_);}
    return m.light_depth;
}
void SceneTarget::cast_light(const float lens[4],const float planes[2],const GLint viewport[4],const int rect[4],
                             const float (*position)[4],const float (*colour)[3],unsigned n) {
    auto& m=*impl_;
    if(!cast_light_ || !m.light || !n || n>16 || !m.resolved.framebuffer)return;
    const int w=m.width,h=m.height;
    const GLuint scene=samples_?m.scene.framebuffer:m.resolved.framebuffer;
    GLint bound=0;glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&bound);
    if(GLuint(bound)!=scene)return;    // the scene is not drawn offscreen this frame
    const int x0=std::max({rect[0],int(viewport[0]),0}),y0=std::max({rect[1],int(viewport[1]),0});
    const int x1=std::min({rect[2],int(viewport[0]+viewport[2]),w}),y1=std::min({rect[3],int(viewport[1]+viewport[3]),h});
    if(x1<=x0 || y1<=y0 || !(planes[0]>0) || !(planes[1]>planes[0]))return;
    auto fail=[&](const std::string& why) {
        std::fprintf(stderr,"[effects] Cast light is off: %s; the glare stays\n",why.c_str());
        notes_.push_back("cast light is off: "+why);
        cast_light_=false;
        while(glGetError()!=GL_NO_ERROR) {}
    };
    if(!m.depth_texture(w,h,scene)) {fail("its depth copy is incomplete at "+std::to_string(w)+"x"+std::to_string(h));return;}
    // Everything the scene's draws rely on is put back afterwards.
    GLint program=0,read=0,active=0,texture=0,vao=0,box[4],port[4],buffers[3],src_rgb=0,dst_rgb=0;
    glGetIntegerv(GL_CURRENT_PROGRAM,&program);glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
    glGetIntegerv(GL_ACTIVE_TEXTURE,&active);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
    glGetIntegerv(GL_SCISSOR_BOX,box);glGetIntegerv(GL_VIEWPORT,port);
    for(int i=0;i<3;++i)glGetIntegerv(GL_DRAW_BUFFER0+i,&buffers[i]);
    glGetIntegerv(GL_BLEND_SRC_RGB,&src_rgb);glGetIntegerv(GL_BLEND_DST_RGB,&dst_rgb);
    const GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST),blend=glIsEnabled(GL_BLEND),depth=glIsEnabled(GL_DEPTH_TEST);
    const GLboolean stencil=glIsEnabled(GL_STENCIL_TEST),cull=glIsEnabled(GL_CULL_FACE),offset=glIsEnabled(GL_POLYGON_OFFSET_FILL);
    GLboolean mask=GL_TRUE,colours[4];glGetBooleanv(GL_DEPTH_WRITEMASK,&mask);glGetBooleanv(GL_COLOR_WRITEMASK,colours);
    m.ActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    // One pixel more than the lit rectangle: the slope reads neighbours.
    glDisable(GL_SCISSOR_TEST);
    const int bx0=std::max(0,x0-1),by0=std::max(0,y0-1),bx1=std::min(w,x1+1),by1=std::min(h,y1+1);
    m.BindFramebuffer(GL_READ_FRAMEBUFFER,scene);m.BindFramebuffer(GL_DRAW_FRAMEBUFFER,m.light_depth_fbo);
    m.BlitFramebuffer(bx0,by0,bx1,by1,bx0,by0,bx1,by1,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    m.BindFramebuffer(GL_FRAMEBUFFER,scene);
    {const GLenum c=GL_COLOR_ATTACHMENT0;m.DrawBuffers(1,&c);}
    glViewport(0,0,w,h);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_STENCIL_TEST);glDisable(GL_CULL_FACE);glDisable(GL_POLYGON_OFFSET_FILL);
    // The colour's alpha is left as it is.
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
    glEnable(GL_SCISSOR_TEST);glScissor(x0,y0,x1-x0,y1-y0);
    glEnable(GL_BLEND);glBlendFunc(GL_DST_COLOR,GL_ONE);
    m.UseProgram(m.light);m.BindVertexArray(m.vao);
    glBindTexture(GL_TEXTURE_2D,m.light_depth);
    m.Uniform4f(m.light_lens,lens[0],lens[1],lens[2],lens[3]);
    m.Uniform2f(m.light_planes,1.f/planes[0],1.f/planes[1]);
    m.Uniform4f(m.light_viewport,float(viewport[0]),float(viewport[1]),float(viewport[2]),float(viewport[3]));
    m.Uniform1i(m.light_count,GLint(n));
    float squared[16][4];
    for(unsigned i=0;i<n;++i){std::memcpy(squared[i],position[i],sizeof squared[i]);squared[i][3]=position[i][3]*position[i][3];}
    m.Uniform4fv(m.light_position,GLsizei(n),&squared[0][0]);
    m.Uniform3fv(m.light_colour,GLsizei(n),&colour[0][0]);
    glDrawArrays(GL_TRIANGLES,0,3);
    // Put the scene's state back.
    glBindTexture(GL_TEXTURE_2D,GLuint(texture));
    m.BindVertexArray(GLuint(vao));m.UseProgram(GLuint(program));
    m.BindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(read));
    {const GLenum restore[3]={GLenum(buffers[0]),GLenum(buffers[1]),GLenum(buffers[2])};
     m.DrawBuffers(buffers[2]!=GL_NONE?3:buffers[1]!=GL_NONE?2:1,restore);}
    glViewport(port[0],port[1],port[2],port[3]);glScissor(box[0],box[1],box[2],box[3]);
    if(!scissor)glDisable(GL_SCISSOR_TEST);
    if(!blend)glDisable(GL_BLEND);
    glBlendFunc(GLenum(src_rgb),GLenum(dst_rgb));   // the scene sets one function for colour and alpha
    if(depth)glEnable(GL_DEPTH_TEST);
    glDepthMask(mask);
    if(stencil)glEnable(GL_STENCIL_TEST);
    if(cull)glEnable(GL_CULL_FACE);
    if(offset)glEnable(GL_POLYGON_OFFSET_FILL);
    glColorMask(colours[0],colours[1],colours[2],colours[3]);
    m.ActiveTexture(GLenum(active));
    if(const GLenum e=glGetError();e!=GL_NO_ERROR) {
        char text[48];std::snprintf(text,sizeof text,"OpenGL error 0x%04x in its pass",e);fail(text);
    }
}

bool SceneTarget::begin_interface(int x,int y,int w,int h) {
    if(!active() || !impl_->bloom_on || bloom_strength_<=0)return false;
    auto& m=*impl_;
    // The HUD frame plus the halo's spread (the blur reach and a few pixels
    // for wide HUD lines at the frame's edge): the composite's region.
    const float radius=1.4f*std::max(.5f,m.height/1080.f);
    const int margin=int(std::ceil(4*radius))+12;
    m.interface_region[0]=std::max(0,x-margin);m.interface_region[1]=std::max(0,y-margin);
    m.interface_region[2]=std::min(m.width,x+w+margin);m.interface_region[3]=std::min(m.height,y+h+margin);
    const int* r=m.interface_region;
    const int reach=2*(int(std::ceil(3.231f*radius))+4)+4;
    // Fragment output 1 (the emission) goes to the emission texture; the
    // colour output is discarded. The texture was consumed by finish().
    m.BindFramebuffer(GL_FRAMEBUFFER,m.emission_fbo);
    const GLenum buffers[]={GL_NONE,GL_COLOR_ATTACHMENT0};
    m.DrawBuffers(2,buffers);
    glViewport(0,0,m.width,m.height);
    // Clear what the blur passes read: the region and twice the tap reach.
    glEnable(GL_SCISSOR_TEST);
    glScissor(std::max(0,r[0]-reach),std::max(0,r[1]-reach),
              std::min(m.width,r[2]+reach)-std::max(0,r[0]-reach),std::min(m.height,r[3]+reach)-std::max(0,r[1]-reach));
    glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    return true;
}

void SceneTarget::finish_interface(bool emitted) {
    auto& m=*impl_;
    const GLenum colour=GL_COLOR_ATTACHMENT0;m.DrawBuffers(1,&colour);
    if(!emitted) {m.BindFramebuffer(GL_FRAMEBUFFER,0);return;}
    const GLboolean blend=glIsEnabled(GL_BLEND);
    GLint source=GL_SRC_ALPHA,destination=GL_ONE_MINUS_SRC_ALPHA;
    glGetIntegerv(GL_BLEND_SRC,&source);glGetIntegerv(GL_BLEND_DST,&destination);
    m.blur_and_add(0,bloom_strength_,m.interface_region);
    glBlendFunc(GLenum(source),GLenum(destination));
    if(!blend)glDisable(GL_BLEND);
    m.BindFramebuffer(GL_FRAMEBUFFER,0);
}

} // namespace woj::mission
