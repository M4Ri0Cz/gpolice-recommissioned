// Private, world-only GPed service. One staged world, one compatibility
// context, one outstanding request. No Session, input, audio or script tick.
#define GL_GLEXT_PROTOTYPES
#include "render.hpp"
#include "mission_files.hpp"
#include "gped_profile.hpp"
#include "gped_session.hpp"
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace woj::mission {
namespace {
using Clock=std::chrono::steady_clock;
double ms(Clock::time_point start) {
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
struct Mapping {
    void* base;
    size_t size;
    Mapping(int fd,size_t bytes):size(bytes) {
        struct stat info{};
        if(fd<3 || fstat(fd,&info) || !S_ISREG(info.st_mode) || info.st_size!=off_t(size))
            throw std::runtime_error("Invalid preview buffer");
        base=mmap(nullptr,size,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
        if(base==MAP_FAILED)throw std::runtime_error("Cannot map preview buffer");
        close(fd);
    }
    ~Mapping(){munmap(base,size);}
};

// MSAA must be resolved before CPU readback. Keep the original scene and
// colour attachments intact for the normal post-processing pass.
struct Depth {
    GLuint fb=0,rb=0;
    ~Depth(){
        if(fb)glDeleteFramebuffers(1,&fb);
        if(rb)glDeleteRenderbuffers(1,&rb);
    }
    void read(int w,int h,void* pixels,bool multisampled) {
        GLint src=0;
        if(multisampled) {
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&src);
            if(!fb) {
                glGenFramebuffers(1,&fb);
                glBindFramebuffer(GL_FRAMEBUFFER,fb);
                glGenRenderbuffers(1,&rb);
                glBindRenderbuffer(GL_RENDERBUFFER,rb);
                glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,w,h);
                glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,rb);
                glDrawBuffer(GL_NONE);
                glReadBuffer(GL_NONE);
                if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
                    throw std::runtime_error("Cannot resolve preview depth");
            }
            glBindFramebuffer(GL_READ_FRAMEBUFFER,src);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER,fb);
            glBlitFramebuffer(0,0,w,h,0,0,w,h,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER,fb);
        }
        glReadPixels(0,0,w,h,GL_DEPTH_COMPONENT,GL_FLOAT,pixels);
        if(multisampled)glBindFramebuffer(GL_FRAMEBUFFER,src);
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Preview depth unavailable");
    }
};
}

int live_preview(int argc,char** argv) {
    // --gped-preview 1 mission config fd width height editing-range
    if(argc!=9 || std::string_view(argv[2])!="1")
        throw std::runtime_error("Use GPed preview protocol 1");
    const auto start=Clock::now();
    const std::filesystem::path assets=argv[3],ini=argv[4];
    const auto kind=check_gped_session(assets,ini);
    const int w=std::stoi(argv[6]),h=std::stoi(argv[7]),editing=std::stoi(argv[8]);
    if(w<4 || h<4 || w>8192 || h>8192 || w*h>10000000 || (editing!=0 && editing!=1))
        throw std::runtime_error("Unsupported preview dimensions or range");
    const size_t plane=size_t(w)*h*4;
    Mapping mapping(std::stoi(argv[5]),4*plane);
    const auto settings=display::load(ini,true).settings;
    auto profile=map_profile(assets,settings);
    if(editing && kind=="City" && profile.range.black<48*16384)
        profile.range={20*16384,48*16384,56*16384,false,false};
    select_opengl_version(settings.opengl_version);
    SDL_setenv("SDL_VIDEODRIVER","offscreen",1);
    if(SDL_Init(SDL_INIT_VIDEO)!=0)throw std::runtime_error(SDL_GetError());
    struct Quit {~Quit(){SDL_Quit();}} quit;
    request_opengl_context();
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    request_colour_depth();
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("GPed preview",0,0,w,h,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
    if(!window)throw std::runtime_error(SDL_GetError());
    std::unique_ptr<void,decltype(&SDL_GL_DeleteContext)> context(create_opengl_context(window.get()),SDL_GL_DeleteContext);
    prepare_colour_output();
    int dw,dh;
    SDL_GL_GetDrawableSize(window.get(),&dw,&dh);
    if(dw!=w || dh!=h)throw std::runtime_error("Preview drawable size mismatch");
    const auto caps=query_caps();
    const auto load=Clock::now();
    const auto world=load_world(assets/"world.bin");
    const auto files=load_mission_files(assets);
    if(files.custom_required<0 || files.cinematic || (kind=="City")!=world.sky.stars.empty())
        throw std::runtime_error("Invalid custom preview world");
    Scenario scene(files.script,files.objectives,files.profiles,nullptr,false,nullptr,1,false,files.custom_required,true);
    Flight flight;
    flight.position=scene.actors.at(scene.player_id).position;
    flight.yaw=scene.actors.at(scene.player_id).yaw;
    Panel panel;
    panel.editor_view=true;
    panel.collision=&world.collision;
    const double loaded=ms(load);
    Renderer renderer(window.get(),world,assets/"hud.bin",settings.gamma,settings.hd_hud_fonts);
    renderer.set_presentation({settings.aspect==display::AspectRatio::automatic,false,false,
                               settings.fov_degrees,settings.full_detail,false,0});
    renderer.set_graphics(settings.antialiasing,settings.filtering,profile.range,settings.haze,
                          settings.bloom || profile.flare,settings.bloom?settings.bloom_strength:0,{},settings.effects);
    renderer.set_map_effects(profile.step,profile.flare!=0);
    renderer.set_haze_strength(settings.haze_strength);
    const auto rect=renderer.layout_for(false).scene;
    auto samples=[&](display::AntiAliasing mode,int count) {
        return caps.framebuffers && SceneTarget(mode,caps).samples()==count;
    };
    const bool two=samples(display::AntiAliasing::msaa2,2),four=samples(display::AntiAliasing::msaa4,4);
    for(const auto& note:renderer.graphics_notes())std::cerr<<"[preview] "<<note<<'\n';
    std::cout<<std::setprecision(17)<<"READY 1 "<<kind<<" primary "<<rect.x<<" "<<rect.y<<" "<<rect.w<<" "<<rect.h
             <<" "<<loaded<<" "<<ms(start)<<" "<<display::to_string(renderer.antialiasing())
             <<" "<<display::to_string(renderer.filtering())<<" "<<display::to_string(renderer.haze())
             <<" "<<renderer.bloom()<<" "<<renderer.view_range().black<<" "<<profile.step<<" "<<profile.flare
             <<" "<<caps.post_processing<<" "<<caps.atmosphere_shaders<<" "<<caps.max_anisotropy
             <<" "<<two<<" "<<four<<" "<<caps.version<<" / "<<caps.renderer<<std::endl;
    Depth depth;
    unsigned serial=0;
    std::string line;
    while(std::getline(std::cin,line)) {
        if(line=="QUIT")break;
        std::istringstream request(line);
        SceneView pose{};
        int x,y,z,heading;
        auto& eye=pose.eye;
        unsigned seq,tick,region,actors;
        std::string extra;
        if(line.size()>512 || !(request>>seq>>tick>>region>>actors>>eye.x>>eye.y>>eye.z>>pose.yaw>>pose.pitch>>x>>y>>z>>heading)
           || request>>extra || actors>1 || seq!=++serial || tick>4320000 || (kind=="City" && region>=world.regions.size())
           || std::max({std::abs(eye.x),std::abs(eye.y),std::abs(eye.z)})>100000000
           || std::abs(pose.pitch)>1.58 || std::abs(pose.yaw)>1000000)
            throw std::runtime_error("Invalid preview request");
        const auto t=Clock::now();
        panel.world_region=region;
        panel.camera=pose;
        // The only incremental mesh transform is the authored player pose.
        // World geometry and material edits always get a fresh validated world.
        auto& player=scene.actors.at(scene.player_id);
        player.position=player.spawn=flight.position={double(x),double(y),double(z)};
        player.yaw=flight.yaw=heading*6.283185307179586/65536;
        // The four leading records are mission references and camera helpers.
        for(auto& actor:scene.actors)actor.active=actors && actor.id>=4 && actor.model!=0;
        if(tick<panel.elapsed_fields){panel.elapsed_fields=0;panel.city_lamps={};}
        if(kind=="City")for(unsigned i=panel.elapsed_fields/2+1;i<=tick/2;++i)
            panel.city_lamps.advance(pal_clock(2*i));
        panel.elapsed_fields=tick;
        auto* pixels=static_cast<unsigned char*>(mapping.base)+(seq%2)*2*plane;
        double depth_ms=0;
        WorldReadback readback;
        readback.read_depth=[&]{
            const auto begin=Clock::now();
            depth.read(w,h,pixels+plane,renderer.antialiasing_samples()>0);
            depth_ms=ms(begin);
        };
        renderer.frame(scene,flight,panel,nullptr,&readback);
        const auto colour=Clock::now();
        glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Preview colour unavailable");
        std::cout<<"FRAME "<<seq<<" "<<tick<<" "<<ms(t)<<" "<<depth_ms<<" "<<ms(colour);
        for(double v:readback.projection)std::cout<<" "<<v;
        for(double v:readback.view)std::cout<<" "<<v;
        std::cout<<std::endl;
    }
    return 0;
}
}
