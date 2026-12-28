#include "loading_art.hpp"
#include "ui_art_pack.hpp"
#include "display_layout.hpp"
#include "frontend_gl_state.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace woj::mission {
namespace {
constexpr char pack[] = "loading-v1-e725877a0cfd46a7";
constexpr char emblem_pack[] = "loading-emblem-v1";
constexpr int last_level = 6;
int power_of_two(int n) {
    int size=1;
    while(size<n)size*=2;
    return size;
}

// Draw on the window even when interrupted world setup has an offscreen draw
// target bound. Preserve its FBO independently from the fixed-function state.
struct WindowTarget {
    using Bind=void (APIENTRY*)(GLenum,GLuint);
    Bind bind=nullptr;
    GLenum target=GL_DRAW_FRAMEBUFFER;
    GLint previous=0;
    WindowTarget() {
        const auto* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if((version && version[0]>='3') || SDL_GL_ExtensionSupported("GL_ARB_framebuffer_object")) {
            bind=reinterpret_cast<Bind>(gp::gl_proc("glBindFramebuffer"));
            if(bind)glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&previous);
        } else if(SDL_GL_ExtensionSupported("GL_EXT_framebuffer_object")) {
            bind=reinterpret_cast<Bind>(gp::gl_proc("glBindFramebufferEXT"));
            target=GL_FRAMEBUFFER_EXT;
            if(bind)glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT,&previous);
        }
        if(bind && previous)bind(target,0);
    }
    ~WindowTarget() {if(bind && previous)bind(target,GLuint(previous));}
};
// A null image pointer is an offset when the calling renderer has a PBO
// bound. Unbind it for both allocation and upload, then restore the caller.
struct ClientPixels {
    PFNGLBINDBUFFERPROC bind=nullptr;
    GLint previous=0;
    ClientPixels() {
        const auto* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if((version && (version[0]>'2' || (version[0]=='2' && version[2]>='1'))) ||
           SDL_GL_ExtensionSupported("GL_ARB_pixel_buffer_object")) {
            bind=reinterpret_cast<PFNGLBINDBUFFERPROC>(gp::gl_proc("glBindBuffer"));
            if(bind)glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&previous);
            if(previous)bind(GL_PIXEL_UNPACK_BUFFER,0);
        }
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
    }
    ~ClientPixels() {
        glPopClientAttrib();
        if(bind && previous)bind(GL_PIXEL_UNPACK_BUFFER,GLuint(previous));
    }
};
struct Bar {float left_top,left_bottom,span,top,bottom;};
Bar loading_bar(bool hd) {
    if(!hd)return {37.5f/160,36.5f/160,64.5f/160,153.25f/176,157.75f/176};
    // Extend into the middle of the master's solid ink. This covers the
    // filtered inner rim at full load without touching its outer silhouette.
    constexpr float w=2560,h=2816,slant=w*.009f,bar_h=h*.034f,edge=h*.0063f/2;
    const float dx=edge*std::hypot(1.f,slant/bar_h);
    return {(.112f*w+dx+slant*(1-edge/bar_h))/w,
            (.112f*w+dx+slant*edge/bar_h)/w, .438f-2*dx/w,
            .900f+edge/h,.934f-edge/h};
}
}

LoadingArt::LoadingArt(const std::filesystem::path& assets,int picture,bool orbital,bool hd_emblem)
    :original_(assets/"menu"/(std::to_string(picture)+".rgba")),picture_(picture),orbital_(orbital),started_(SDL_GetTicks64()) {
    if(picture!=5 && picture!=7 && (picture<12 || picture>16))throw std::invalid_argument("Unknown loading picture");
    if(picture>=12 || (picture==7 && hd_emblem)) {
        const auto directory=ui_art::installed_pack(assets,picture==7?emblem_pack:pack);
        if(!directory.empty()) {
            const auto candidate=directory/(std::to_string(picture)+".bin");
            std::error_code ec;
            if(std::filesystem::is_regular_file(candidate,ec))master_=candidate;
        }
    }
}
LoadingArt::~LoadingArt() {if(texture_)glDeleteTextures(1,&texture_);}

bool LoadingArt::upload(const unsigned char* pixels,int width,int height,bool rgba,bool filtered) {
    const int tw=power_of_two(width),th=power_of_two(height);
    GLuint next=0;
    glGenTextures(1,&next);
    if(!next)return false;
    glBindTexture(GL_TEXTURE_2D,next);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filtered?GL_LINEAR:GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filtered?GL_LINEAR:GL_NEAREST);
    ClientPixels unpack;
    const auto format=rgba?GL_RGBA:GL_RGB;
    glTexImage2D(GL_TEXTURE_2D,0,rgba?GL_RGBA8:GL_RGB8,tw,th,0,format,GL_UNSIGNED_BYTE,nullptr);
    GLint allocated=0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&allocated);
    if(allocated!=tw) {glDeleteTextures(1,&next);return false;}
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,width,height,format,GL_UNSIGNED_BYTE,pixels);
    if(texture_)glDeleteTextures(1,&texture_);
    texture_=next;
    const float inset=filtered?.5f:0.f;
    u0_=inset/tw;v0_=inset/th;
    u1_=(width-inset)/tw;v1_=(height-inset)/th;
    return true;
}

void LoadingArt::load(int display_height) {
    if(master_.empty() && texture_)return;
    if(!master_.empty()) {
        const bool emblem=picture_==7;
        const int base_width=emblem?28:40,base_height=emblem?14:44;
        // The emblem occupies only part of the screen; select for its actual
        // height rather than loading a full-screen portrait-sized texture.
        const int target_height=emblem?(display_height*48+251)/252:display_height;
        int wanted=0;
        while(wanted<last_level && (base_height<<wanted)<target_height)++wanted;
        GLint maximum=0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);
        while(wanted>0 && power_of_two(std::max(base_width,base_height)<<wanted)>maximum)--wanted;
        if(level_==wanted)return;
        for(int i=wanted;i>=0;--i) {
            const auto pixels=ui_art::read_plane(master_,picture_,i,base_width,base_height,emblem?"WOJEMBL1":"WOJLOAD1");
            if(pixels.empty()) {
                std::cerr<<"[loading] Damaged HD picture "<<picture_<<"; using PAL import\n";
                break;
            }
            if(upload(pixels.data(),base_width<<i,base_height<<i,false,true)) {
                // Record the requested level too if memory pressure selected a
                // smaller texture. Another attempt is appropriate after resizing.
                level_=wanted;
                high_resolution_=true;
                return;
            }
        }
        master_.clear();
    }
    const int w=picture_==5?104:picture_==7?96:160,h=picture_==5?17:picture_==7?48:176;
    std::ifstream in(original_,std::ios::binary);
    std::array<unsigned char,4> header{};
    std::vector<unsigned char> pixels(std::size_t(w)*h*4);
    if(!in.read(reinterpret_cast<char*>(header.data()),4) || header[0]+256*header[1]!=w ||
       header[2]+256*header[3]!=h || !in.read(reinterpret_cast<char*>(pixels.data()),std::streamsize(pixels.size())) ||
       in.peek()!=EOF)throw std::runtime_error("Missing or invalid PAL loading picture: "+original_.u8string());
    if(!upload(pixels.data(),w,h,true,false))throw std::runtime_error("Unable to upload PAL loading picture");
    high_resolution_=false;
}

void LoadingArt::draw(SDL_Window* window,float progress,int screen_x,int screen_y) {
    int w=0,h=0;
    SDL_GL_GetDrawableSize(window,&w,&h);
    if(w<=0 || h<=0)return;
    WindowTarget target;
    frontend::FixedFunctionOverlay restore;
    const auto frame=screen_adjusted(original_layout(w,h),screen_x,screen_y).frame;
    const float portrait_w=frame.h*(10.f/11);
    const float left=picture_==5?(orbital_?27.f:30.f)/320:picture_==7?115.f/320:(frame.w-portrait_w)/(2*frame.w);
    const float top=picture_==5?11.f/252:picture_==7?83.f/252:0;
    const float width=picture_==5?104.f/320:picture_==7?96.f/320:portrait_w/frame.w;
    const float height=picture_==5?17.f/252:picture_==7?48.f/252:1;
    load(frame.h);
    glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);
    glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);
    glDisable(GL_FOG);glDisable(GL_BLEND);glDisable(GL_COLOR_LOGIC_OP);
    for(int i=0;i<6;++i)glDisable(GL_CLIP_PLANE0+i);
    glDisable(GL_SAMPLE_COVERAGE);glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    if(SDL_GL_ExtensionSupported("GL_ARB_framebuffer_sRGB") ||
       SDL_GL_ExtensionSupported("GL_EXT_framebuffer_sRGB"))glDisable(GL_FRAMEBUFFER_SRGB);
    GLboolean double_buffer=GL_FALSE;glGetBooleanv(GL_DOUBLEBUFFER,&double_buffer);
    glDrawBuffer(double_buffer?GL_BACK:GL_FRONT);
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    glViewport(frame.x,frame.y,frame.w,frame.h);
    glMatrixMode(GL_MODELVIEW);glTranslatef(left,1-top,0);glScalef(width,-height,1);
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,texture_);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    glBegin(GL_QUADS);
    glTexCoord2f(u0_,v0_);glVertex2f(0,0);
    glTexCoord2f(u1_,v0_);glVertex2f(1,0);
    glTexCoord2f(u1_,v1_);glVertex2f(1,1);
    glTexCoord2f(u0_,v1_);glVertex2f(0,1);
    glEnd();
    if(picture_==5) {
        // Resident 8001eea8. The GPU shades each eight-pixel strip toward black.
        // Its free-running clock is independent of the resource byte counter.
        const unsigned clock=unsigned((SDL_GetTicks64()-started_)*1040/1000);
        glDisable(GL_TEXTURE_2D);glLoadIdentity();
        glTranslatef(0,1,0);glScalef(1.f/320,-1.f/252,1);
        glBegin(GL_QUADS);
        for(unsigned i=1;i<104;++i) {
            const int x=310-int((clock*3/(i%29+1))%310);
            const int y=40+int((0x39e6ab/i)%168);
            const bool bright=(i&15)==11;
            for(int col=0;col<8;++col) {
                const auto shade=[&](int value){return GLubyte(value*(8-col)/16 & ~7);};
                glColor3ub(shade(bright?100:45),shade(bright?160:80),shade(200));
                glVertex2i(x+col,y);glVertex2i(x+col+1,y);
                glVertex2i(x+col+1,y+8);glVertex2i(x+col,y+8);
            }
        }
        glEnd();return;
    }
    if(picture_==7 || !(progress>0))return;
    const auto bar=loading_bar(high_resolution_);
    const float filled=bar.span*std::min(progress,1.f);
    glDisable(GL_TEXTURE_2D);glColor3ub(246,248,249);
    // A one-drawable-pixel coverage ramp follows the moving slanted face,
    // including when multisampling is off. Keep the PAL fallback pixel-hard.
    const float feather=high_resolution_?std::min(1.f/portrait_w,2*filled):0;
    const float solid=filled-feather*.5f;
    glBegin(GL_QUADS);
    glVertex2f(bar.left_top,bar.top);glVertex2f(bar.left_top+solid,bar.top);
    glVertex2f(bar.left_bottom+solid,bar.bottom);glVertex2f(bar.left_bottom,bar.bottom);
    glEnd();
    if(feather>0) {
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        if(auto equation=reinterpret_cast<PFNGLBLENDEQUATIONPROC>(gp::gl_proc("glBlendEquation")))equation(GL_FUNC_ADD);
        glShadeModel(GL_SMOOTH);
        glBegin(GL_QUADS);
        glColor4ub(246,248,249,255);glVertex2f(bar.left_top+solid,bar.top);
        glColor4ub(246,248,249,0);glVertex2f(bar.left_top+solid+feather,bar.top);
        glVertex2f(bar.left_bottom+solid+feather,bar.bottom);
        glColor4ub(246,248,249,255);glVertex2f(bar.left_bottom+solid,bar.bottom);
        glEnd();
    }
}
} // namespace woj::mission
