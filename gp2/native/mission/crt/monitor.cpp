// Native Linux compatibility OpenGL. The post-processing tier (3.0+) supplies the required entry points.
#define GL_GLEXT_PROTOTYPES
#include "monitor.hpp"
#include "../windows_platform.hpp"
#include "room_motion.hpp"
#include "crt_shaders.hpp"
#include "graphics.hpp"
#include "../presentation.hpp"
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "../windows_gl.hpp"

namespace woj::mission {
namespace {
double now_seconds() {
    using Clock=std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}
constexpr char handoff[]="WOJ_CRT_HANDOFF";
constexpr int room_width=5546,room_height=2382;
constexpr char vertex[]=R"(#version 130
out vec2 coord;
void main(){
    coord=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(coord*2-1,0,1);
})";

GLuint program(const char* fragment) {
    const GLuint id=glCreateProgram();
    try {
        for(const GLenum type:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}) {
            const char* source=type==GL_VERTEX_SHADER?vertex:fragment;
            GLuint shader=glCreateShader(type);
            glShaderSource(shader,1,&source,nullptr);
            glCompileShader(shader);
            GLint ok=0;
            glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
            if(!ok) {
                char log[2048]{};
                glGetShaderInfoLog(shader,sizeof log,nullptr,log);
                glDeleteShader(shader);
                throw std::runtime_error(std::string("CRT shader compile: ")+log);
            }
            glAttachShader(id,shader);
            glDeleteShader(shader);
        }
        glLinkProgram(id);
        GLint ok=0;
        glGetProgramiv(id,GL_LINK_STATUS,&ok);
        if(!ok) {
            char log[2048]{};
            glGetProgramInfoLog(id,sizeof log,nullptr,log);
            throw std::runtime_error(std::string("CRT shader link: ")+log);
        }
        return id;
    } catch(...) {
        glDeleteProgram(id);
        throw;
    }
}
void texture(GLuint id,int w,int h,GLint format,const void* pixels=nullptr) {
    glBindTexture(GL_TEXTURE_2D,id);
    glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,pixels);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}
void upload_room(GLuint id) {
    std::unique_ptr<char,decltype(&SDL_free)> base(SDL_GetBasePath(),SDL_free);
    if(!base)throw std::runtime_error(SDL_GetError());
    const auto path=std::filesystem::u8path(base.get())/"WOJMonitor.bin";
    std::ifstream in(path,std::ios::binary);
    std::array<Uint32,5> header{};
    std::vector<Uint8> rgb(room_width*room_height*3);
    if(!in.read(reinterpret_cast<char*>(header.data()),sizeof header) ||
       std::memcmp(header.data(),"GPCRT01",8) ||
       SDL_SwapLE32(header[2])!=room_width || SDL_SwapLE32(header[3])!=room_height ||
       SDL_SwapLE32(header[4])!=0x5d4bd498 ||
       !in.read(reinterpret_cast<char*>(rgb.data()),rgb.size()) || in.peek()!=EOF ||
       SDL_crc32(0,rgb.data(),rgb.size())!=0x5d4bd498)
        throw std::runtime_error("Missing or damaged CRT artwork: "+path.u8string()+" (rebuild the monitor pack or set [CRT] Enabled=false)");
    int w=room_width,h=room_height;
    GLint limit=0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    // An older full-tier GPU can accept the original GP1-size level only.
    while(w>limit || h>limit) {
        const int next_w=w/2,next_h=h/2;
        for(int y=0;y<next_h;++y)for(int x=0;x<next_w;++x)for(int c=0;c<3;++c) {
            const auto i=(2*y*w+2*x)*3+c;
            rgb[(y*next_w+x)*3+c]=Uint8((rgb[i]+rgb[i+3]+rgb[i+3*w]+rgb[i+3*w+3]+2)/4);
        }
        w=next_w;h=next_h;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    texture(id,w,h,GL_RGB8,rgb.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
}
struct RestoreGL {
    GLint program=0,vao=0,draw=0,read=0,unpack=4;
    RestoreGL() {
        glGetIntegerv(GL_CURRENT_PROGRAM,&program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&unpack);
        glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_VIEWPORT_BIT|GL_TEXTURE_BIT);
        glActiveTexture(GL_TEXTURE0);
    }
    ~RestoreGL() {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,read);
        glBindVertexArray(vao);
        glUseProgram(program);
        glPixelStorei(GL_UNPACK_ALIGNMENT,unpack);
        glPopAttrib();
    }
};
}

void MonitorCamera::restore(double now) {
    const char* text=std::getenv(handoff);
    if(!text)return;
    std::istringstream in(text);
#ifdef _WIN32
    platform::environment(handoff,nullptr);
#else
    unsetenv(handoff);
#endif
    int mode;
    double elapsed;
    gp_crt_state saved{};
    bool skipped=false;
    if(in>>mode>>saved.seen_movie>>saved.from>>saved.to>>saved.environment_from
         >>saved.environment_to>>saved.duration>>elapsed>>skipped &&
       mode>=GP_CRT_MENU && mode<=GP_CRT_GAME && saved.duration>=0 && saved.duration<=1 &&
       elapsed>=0 && elapsed<=1 && saved.from>=0 && saved.from<=1 && saved.to>=0 && saved.to<=1 &&
       saved.environment_from>=0 && saved.environment_from<=1 && saved.environment_to>=0 && saved.environment_to<=1) {
        saved.mode=static_cast<gp_crt_mode>(mode);
        saved.initialized=1;saved.started=now-elapsed;
        state_=saved;skipped_=skipped;
    }
}
gp_crt_view MonitorCamera::frame(gp_crt_mode mode,int w,int h) {
    const double now=now_seconds();
    // Account for a blocking cold import or exec between the last visible menu
    // frame and the first decoded frame, including an interrupted menu zoom.
    if(state_.initialized && mode!=state_.mode)state_.started+=now-last_time_;
    last_time_=now;
    if(!state_.initialized)restore(last_time_);
    if(!state_.initialized || mode!=state_.mode) {
        // --menu skips the startup films. A movie chosen from Database is a later film.
        if(mode==GP_CRT_MOVIE && state_.initialized && state_.mode!=GP_CRT_LOADING)state_.seen_movie=1;
        gp_crt_select(&state_,mode,last_time_);
        if(skipped_ && (mode==GP_CRT_MENU || mode==GP_CRT_DETAIL))state_.duration=.25;
        skipped_=false;
        static constexpr const char* names[]={"root","detail","movie","loading","game"};
        std::cerr<<"[crt] "<<names[mode]<<" zoom "<<state_.from<<" -> "<<state_.to
                 <<" environment "<<state_.environment_from<<" -> "<<state_.environment_to
                 <<" duration "<<state_.duration<<" s\n";
    }
    auto view=gp_crt_geometry(w,h,gp_crt_position(&state_,last_time_));
    view.environment=gp_crt_environment(&state_,last_time_);
    return view;
}
bool MonitorCamera::animating() const {return gp_crt_animating(&state_,last_time_);}
void MonitorCamera::pass_to_next_route(bool skipped) const {
    if(!state_.initialized){
#ifdef _WIN32
    platform::environment(handoff,nullptr);
#else
    unsetenv(handoff);
#endif
return;}
    std::ostringstream out;
    out<<std::setprecision(12)<<int(state_.mode)<<' '<<state_.seen_movie<<' '<<state_.from<<' '<<state_.to
       <<' '<<state_.environment_from<<' '<<state_.environment_to<<' '<<state_.duration
       <<' '<<std::clamp(last_time_-state_.started,0.,state_.duration)<<' '<<skipped;
#ifdef _WIN32
    platform::environment(handoff,out.str().c_str());
#else
    setenv(handoff,out.str().c_str(),1);
#endif
}

struct Monitor::Resources {
    GLuint composite=0,blur=0,vao=0,source=0,room=0,glow[2]{},fbo[2]{};
    RoomMotion motion;
    GLint has_motion=-1;
    GLint screen_rect=-1,scene_rect=-1,output_size=-1,environment=-1,direction=-1,extract=-1;
    int width=0,height=0;
    void open() {
        RestoreGL restore;
        glGenTextures(1,&room);upload_room(room);
        glGenTextures(1,&source);glGenTextures(2,glow);glGenFramebuffers(2,fbo);
        for(int i=0;i<2;++i) {
            texture(glow[i],320,240,GL_RGBA16F);
            glBindFramebuffer(GL_FRAMEBUFFER,fbo[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,glow[i],0);
            if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("Cannot allocate CRT glow framebuffer");
        }
        glGenVertexArrays(1,&vao);
        composite=program(crt_shader::composite);blur=program(crt_shader::glow);
        for(auto p:{blur,composite}) {
            glUseProgram(p);
            glUniform1i(glGetUniformLocation(p,"source_image"),0);
            glUniform4f(glGetUniformLocation(p,"source_rect"),0,0,1,1);
        }
        glUniform1i(glGetUniformLocation(composite,"room_image"),1);
        glUniform1i(glGetUniformLocation(composite,"glow_image"),2);
        glUniform1i(glGetUniformLocation(composite,"room_motion"),3);
        has_motion=glGetUniformLocation(composite,"has_motion");
        screen_rect=glGetUniformLocation(composite,"screen_rect");
        scene_rect=glGetUniformLocation(composite,"scene_rect");
        output_size=glGetUniformLocation(composite,"output_size");
        environment=glGetUniformLocation(composite,"environment");
        direction=glGetUniformLocation(blur,"direction");
        extract=glGetUniformLocation(blur,"extract");
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("CRT monitor initialization failed");
    }
    ~Resources() {
        glDeleteTextures(1,&source);glDeleteTextures(1,&room);glDeleteTextures(2,glow);
        glDeleteFramebuffers(2,fbo);glDeleteVertexArrays(1,&vao);
        glDeleteProgram(composite);glDeleteProgram(blur);
    }
};
Monitor::Monitor(MonitorCamera& camera,bool requested):camera_(camera) {set_enabled(requested);}
void Monitor::set_enabled(bool requested) {
    // The game settles [CRT] Enabled with presentation::shown first; the movie
    // process and any direct caller still fall back here (docs/GRAPHICS-SETUP.md#hd-presentation).
    const auto& pack=presentation::monitor_problem();
    enabled_=requested && query_caps().post_processing && glbinding::crt_available() && pack.empty();
    if(requested && !query_caps().post_processing)std::cerr<<"[crt] OpenGL 3.0 / GLSL 1.30 required, using the original presentation\n";
    else if(requested && !glbinding::crt_available())std::cerr<<"[crt] Required GL entry points missing; using the original presentation\n";
    else if(requested && !enabled_)std::cerr<<"[crt] "<<pack<<", using the original presentation\n";
}
Monitor::~Monitor()=default;
void Monitor::prepare_resources() {
    if(gpu_)return;
    auto candidate=std::make_unique<Resources>();
    candidate->open();
    gpu_=std::move(candidate);
}
void Monitor::begin(gp_crt_mode mode,int w,int h) {
    const bool was_active=active_;
    active_=enabled_ && mode!=GP_CRT_GAME && w>0 && h>0;
    if(!enabled_)return;
    if(mode==GP_CRT_GAME && !was_active)return;
    if(active_) {
        // A pack that passed the start-up check but fails to load (a pixel
        // checksum, or a file changed since) turns the CRT off; it is not fatal.
        try {prepare_resources();}
        catch(const std::exception& e) {
            std::cerr<<"[crt] "<<e.what()<<"; turning the CRT off\n";
            presentation::monitor_failed("Monitor pack damaged: WOJMonitor.bin");
            enabled_=active_=false;return;
        }
    }
    width_=w;height_=h;source_=fit_4_3(w,h);
    view_=camera_.frame(mode,w,h);
}
std::array<double,2> Monitor::source_point(double x,double y) const {
    if(!active_)return {x,y};
    int px,py;
    if(!gp_crt_map_point(&view_,float(x),float(y),source_.w,source_.h,&px,&py))return {-1,-1};
    return {source_.x+px+.5,height_-source_.y-source_.h+py+.5};
}
void Monitor::compose(bool new_source) {
    if(!active_ || !source_.w || !source_.h)return;
    auto& g=*gpu_;
    RestoreGL restore;
    glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_STENCIL_TEST);
    glDisable(GL_BLEND);glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);
    glDisable(GL_FRAMEBUFFER_SRGB);glDepthMask(GL_FALSE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glBindVertexArray(g.vao);
    if(g.width!=source_.w || g.height!=source_.h) {
        g.width=source_.w;g.height=source_.h;
        texture(g.source,g.width,g.height,GL_RGB8);
        new_source=true;
    }
    if(new_source) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER,0);
        glBindTexture(GL_TEXTURE_2D,g.source);
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,source_.x,source_.y,g.width,g.height);
        glUseProgram(g.blur);
        glViewport(0,0,320,240);
        for(int i=0;i<2;++i) {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER,g.fbo[i]);
            glBindTexture(GL_TEXTURE_2D,i?g.glow[0]:g.source);
            glUniform2f(g.direction,i?0:1.f/320,i?1.f/240:0);
            glUniform1i(g.extract,i==0);
            glDrawArrays(GL_TRIANGLES,0,3);
        }
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
    glViewport(0,0,width_,height_);
    glUseProgram(g.composite);
    glBindTexture(GL_TEXTURE_2D,g.source);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,g.room);
    glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,g.glow[1]);
    glActiveTexture(GL_TEXTURE3);
    glUniform1i(g.has_motion,view_.environment>0 && g.motion.bind_frame(now_seconds()));
    glUniform4f(g.screen_rect,view_.x,view_.y,view_.width,view_.height);
    // The approved master doubles both GP1 canvas dimensions and aperture coordinates.
    glUniform4f(g.scene_rect,view_.scene_x,view_.scene_y,2773*view_.scale,1191*view_.scale);
    glUniform2f(g.output_size,float(width_),float(height_));
    glUniform1f(g.environment,view_.environment);
    glDrawArrays(GL_TRIANGLES,0,3);
}
}
