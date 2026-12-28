// OpenGL 3.0 draws two triangles per tile. From 3.1, instanced strips
// share the corner vertices. Both paths use identical emission and kernels.
#define GL_GLEXT_PROTOTYPES
#include "hud_phosphor.hpp"
#include "graphics.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

#include "windows_gl.hpp"

namespace woj::mission {
namespace {
constexpr char fullscreen[]=R"(
void main(){
    vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(p*2.0-1.0,0,1);
})";
// A binary occupancy map, used only to skip empty work. Every source texel
// enters a bilinear sample; odd final rows/columns clamp to the edge. Colour
// filtering below always samples the original drawable-resolution planes.
constexpr char occupancy[]=R"(
uniform sampler2D core;
out vec4 first;
void main(){
    vec2 size=vec2(textureSize(core,0));
    vec2 origin=vec2(ivec2(gl_FragCoord.xy)*32);
    float filled=0.0;
    for(int y=1;y<32 && filled==0.0;y+=2)for(int x=1;x<32;x+=2){
        if(texture(core,(origin+vec2(x,y))/size).a>0.0){filled=1.0;break;}
    }
    first=vec4(filled);
})";
// Each instance draws one 32x32 native-pixel tile if the source contains ink
// within the filter's entire footprint. Thus both passes see the same tile
// admission, including the neighbouring horizontal samples needed vertically.
constexpr char tiles[]=R"(
uniform sampler2D occupied;
uniform vec2 dimensions;
uniform ivec2 reach;
out vec2 uv;
void main(){
    ivec2 count=textureSize(occupied,0);
#if __VERSION__ >= 140
    int index=gl_InstanceID,vertex=gl_VertexID;
#else
    const int corners[6]=int[6](0,1,2,2,1,3);
    int index=gl_VertexID/6,vertex=corners[gl_VertexID%6];
#endif
    ivec2 tile=ivec2(index%count.x,index/count.x);
    bool activeTile=false;
    for(int y=max(0,tile.y-reach.y);y<=min(count.y-1,tile.y+reach.y) && !activeTile;++y)
        for(int x=max(0,tile.x-reach.x);x<=min(count.x-1,tile.x+reach.x);++x)
            if(texelFetch(occupied,ivec2(x,y),0).r>0.0){activeTile=true;break;}
    vec2 corner=vec2(vertex&1,vertex>>1);
    uv=min((vec2(tile)+corner)*32.0,dimensions)/dimensions;
    gl_Position=activeTile?vec4(uv*2.0-1.0,0,1):vec4(2,2,0,1);
})";
constexpr char gaussian[]=R"(
uniform sampler2D narrowPlane,widePlane,core;
uniform vec2 axis,centre;
uniform vec4 taps[64];
uniform ivec2 counts;
uniform float amount;
uniform bool composite;
in vec2 uv;
out vec4 first,second;
void main(){
    vec3 nearInk=texture(narrowPlane,uv).rgb*centre.x;
    vec3 farInk=texture(widePlane,uv).rgb*centre.y;
    for(int i=0;i<counts.x;++i){
        vec2 offset=axis*taps[i].x;
        nearInk+=(texture(narrowPlane,uv-offset).rgb+texture(narrowPlane,uv+offset).rgb)*taps[i].y;
    }
    for(int i=0;i<counts.y;++i){
        vec2 offset=axis*taps[i].z;
        farInk+=(texture(widePlane,uv-offset).rgb+texture(widePlane,uv+offset).rgb)*taps[i].w;
    }
    if(composite){
        vec4 ink=texture(core,uv);
        float outside=1.0-smoothstep(0.0,0.20,ink.a);
        float gain=0.10*amount+max(0.0,(amount-1.0)*0.5);
        first=vec4(ink.rgb*gain+outside*amount*(0.36*nearInk+0.30*farInk),0);
    }else first=vec4(nearInk,1);
    second=vec4(farInk,1);
})";

GLuint make_program(const char* vs,const char* fs,bool instanced) {
    const GLuint program=glCreateProgram();
    try {
        for(auto type:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}) {
            const char* source=type==GL_VERTEX_SHADER?vs:fs;
            GLuint shader=glCreateShader(type);
            const char* parts[]={instanced?"#version 140\n":"#version 130\n",source};
            glShaderSource(shader,2,parts,nullptr);
            glCompileShader(shader);
            GLint ok=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
            if(!ok) {
                char log[1024]={};glGetShaderInfoLog(shader,sizeof log,nullptr,log);glDeleteShader(shader);
                throw std::runtime_error(log);
            }
            glAttachShader(program,shader);glDeleteShader(shader);
        }
        glBindFragDataLocation(program,0,"first");glBindFragDataLocation(program,1,"second");
        glLinkProgram(program);
        GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok) {
            char log[1024]={};glGetProgramInfoLog(program,sizeof log,nullptr,log);throw std::runtime_error(log);
        }
        return program;
    } catch(...) {glDeleteProgram(program);throw;}
}
struct State {
    GLint draw=0,read=0,program=0,vao=0,viewport[4]{},buffer=GL_BACK;
    GLboolean scissor=GL_FALSE;
    State() {
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
        glGetIntegerv(GL_CURRENT_PROGRAM,&program);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
        glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_DRAW_BUFFER0,&buffer);
        scissor=glIsEnabled(GL_SCISSOR_TEST);
        glPushAttrib(GL_ALL_ATTRIB_BITS);glActiveTexture(GL_TEXTURE0);
    }
    ~State() {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);glBindFramebuffer(GL_READ_FRAMEBUFFER,read);
        glPopAttrib();glUseProgram(program);glBindVertexArray(vao);
    }
};
struct Kernel {
    int counts[2]{};
    GLfloat centre[2]{};
    std::array<std::array<GLfloat,4>,64> taps{};
    explicit Kernel(double pixel_scale=1) {
        for(int k=0;k<2;++k) {
            const double sigma=pixel_scale*(k==0?.168:.6);
            const int radius=std::min(128,int(std::ceil(3*sigma)));
            auto sample=[&](int d){return std::exp(-.5*d*d/(sigma*sigma));};
            double sum=1;
            for(int d=1;d<=radius;++d)sum+=2*sample(d);
            centre[k]=1/sum;
            for(int d=1;d<=radius;d+=2) {
                const double a=sample(d),b=d<radius?sample(d+1):0;
                if(a+b<1e-12)break;
                auto& tap=taps[counts[k]++];
                tap[k*2]=d+b/(a+b);tap[k*2+1]=(a+b)/sum;
            }
        }
    }
};
}

struct HudPhosphor::Impl {
    GLuint occupancy_program=0,filter=0,vao=0,fb[3]{},tex[4]{};
    int width=0,height=0,tiles_x=0,tiles_y=0;
    bool instanced;
    explicit Impl(bool instanced_tiles):instanced(instanced_tiles){}
    Kernel kernel_x,kernel_y;
    GLint axis=-1,counts=-1,taps=-1,centre=-1,composite=-1,amount=-1;
    ~Impl() {
        if(occupancy_program)glDeleteProgram(occupancy_program);
        if(filter)glDeleteProgram(filter);
        glDeleteFramebuffers(3,fb);glDeleteTextures(4,tex);
        if(vao)glDeleteVertexArrays(1,&vao);
    }
    void open() {
        occupancy_program=make_program(fullscreen,occupancy,instanced);filter=make_program(tiles,gaussian,instanced);
        glUseProgram(occupancy_program);glUniform1i(glGetUniformLocation(occupancy_program,"core"),0);
        glUseProgram(filter);
        auto loc=[&](const char* name){return glGetUniformLocation(filter,name);};
        glUniform1i(loc("narrowPlane"),0);glUniform1i(loc("widePlane"),1);
        glUniform1i(loc("core"),2);glUniform1i(loc("occupied"),3);
        axis=loc("axis");counts=loc("counts");taps=loc("taps");centre=loc("centre");
        composite=loc("composite");amount=loc("amount");
        glGenFramebuffers(3,fb);glGenTextures(4,tex);glGenVertexArrays(1,&vao);
        std::fprintf(stderr,"[hud] Native-resolution Gaussian phosphor active\n");
    }
    void resize(int w,int h) {
        width=w;height=h;tiles_x=(w+31)/32;tiles_y=(h+31)/32;
        kernel_x=Kernel(w/320.);kernel_y=Kernel(h/252.);
        constexpr GLenum attachments[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
        for(int i=0;i<4;++i) {
            const bool occupancy_map=i==3;
            glBindTexture(GL_TEXTURE_2D,tex[i]);
            glTexImage2D(GL_TEXTURE_2D,0,i==0?GL_RGBA8:occupancy_map?GL_R8:GL_R11F_G11F_B10F,
                         occupancy_map?tiles_x:w,occupancy_map?tiles_y:h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
            GLint storage_w=0,storage_h=0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&storage_w);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&storage_h);
            if(storage_w!=(occupancy_map?tiles_x:w) || storage_h!=(occupancy_map?tiles_y:h))
                throw std::runtime_error("could not allocate the native-size emission planes");
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glBindFramebuffer(GL_FRAMEBUFFER,fb[i==0?0:occupancy_map?2:1]);
            glFramebufferTexture2D(GL_FRAMEBUFFER,attachments[i==2],GL_TEXTURE_2D,tex[i],0);
            glDrawBuffers(i==2?2:1,attachments);
            if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("incomplete drawable-resolution emission framebuffer");
        }
        glUseProgram(filter);glUniform2f(glGetUniformLocation(filter,"dimensions"),w,h);
        auto reach=[](int count){return (2*count+31)/32;};
        glUniform2i(glGetUniformLocation(filter,"reach"),reach(kernel_x.counts[1]),reach(kernel_y.counts[1]));
    }
    void apply(const State& state,int intensity,const std::function<void()>& ink) {
        const int w=state.viewport[2],h=state.viewport[3];
        if(w<=0 || h<=0)return;
        glUseProgram(0);glBindFramebuffer(GL_FRAMEBUFFER,fb[0]);glViewport(0,0,w,h);
        glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
        // Only the first fixed-function texture unit belongs to the HUD.
        GLint units=1;glGetIntegerv(GL_MAX_TEXTURE_UNITS,&units);
        for(int i=units-1;i>=0;--i) {glActiveTexture(GL_TEXTURE0+i);glDisable(GL_TEXTURE_2D);}
        glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glColor4f(1,1,1,1);
        scene_gl::draw_phosphor_mask(ink);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDisable(GL_BLEND);
        glBindVertexArray(vao);
        auto bind=[&](int unit,int texture){glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,tex[texture]);};
        glBindFramebuffer(GL_FRAMEBUFFER,fb[2]);glViewport(0,0,tiles_x,tiles_y);
        glUseProgram(occupancy_program);bind(0,0);glDrawArrays(GL_TRIANGLES,0,3);
        glBindFramebuffer(GL_FRAMEBUFFER,fb[1]);glViewport(0,0,w,h);glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(filter);bind(1,0);bind(2,0);bind(3,3);
        auto pass=[&](const Kernel& kernel,float dx,float dy,bool final) {
            glUniform2f(axis,dx,dy);glUniform2iv(counts,1,kernel.counts);glUniform2fv(centre,1,kernel.centre);
            glUniform4fv(taps,std::max(kernel.counts[0],kernel.counts[1]),kernel.taps.front().data());
            glUniform1i(composite,final);
            if(instanced)glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,tiles_x*tiles_y);
            else glDrawArrays(GL_TRIANGLES,0,6*tiles_x*tiles_y);
        };
        glUniform1f(amount,intensity/50.f);pass(kernel_x,1.f/w,0,false);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,state.draw);glViewport(state.viewport[0],state.viewport[1],w,h);
        glDrawBuffer(state.buffer);
        if(state.scissor)glEnable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
        bind(0,1);bind(1,2);pass(kernel_y,0,1.f/h,true);
    }
};

HudPhosphor::HudPhosphor()=default;
HudPhosphor::~HudPhosphor() {if(legacy_list_)glDeleteLists(legacy_list_,1);}
void HudPhosphor::draw(GLuint white,int intensity,const std::function<void()>& ink) {
    if(intensity<=0)return;
    if(!checked_) {
        checked_=true;
        const auto caps=query_caps();
        if(caps.post_processing && glbinding::hud_available())impl_=std::make_unique<Impl>(
            caps.major*10+caps.minor>=31 && caps.glsl_major*100+caps.glsl_minor>=140 && glbinding::instancing_available());
    }
    if(impl_) {
        State restore;
        const int w=restore.viewport[2],h=restore.viewport[3];
        if(w<=0 || h<=0)return;
        try {
            if(!impl_->vao)impl_->open();
            if(impl_->width!=w || impl_->height!=h)impl_->resize(w,h);
        } catch(const std::runtime_error& error) {
            impl_.reset();
            while(glGetError()!=GL_NO_ERROR) {}
            std::fprintf(stderr,"[hud] Gaussian phosphor unavailable: %s; using the compatibility effect\n",error.what());
        }
        if(impl_) {
            impl_->apply(restore,intensity,ink);
            return;
        }
    }
    scene_gl::legacy_hud_phosphor(legacy_list_,white,intensity,ink);
}
}
