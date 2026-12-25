// Private continuous-render catalogue fixture. Never reads player configuration.
#include "session.hpp"
#include "../../shared/opengl_version.h"
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace woj::mission;
namespace fs=std::filesystem;
static double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
int main(int argc,char**argv)try{
 if(argc!=7)throw std::runtime_error("assets output config fields width height");
 const fs::path assets=fs::absolute(argv[1]),out=fs::absolute(argv[2]),config=fs::absolute(argv[3]);
 fs::create_directories(out);std::ifstream input(config);if(!input)throw std::runtime_error("private config missing");
 std::ostringstream text;text<<input.rdbuf();auto parsed=woj::display::parse(text.str());if(!parsed.problems.empty())throw std::runtime_error("invalid private config");
 const auto settings=parsed.settings;const int count=std::stoi(argv[4]),width=std::stoi(argv[5]),height=std::stoi(argv[6]);
 if(count<1)throw std::runtime_error("positive field count required");
 select_opengl_version(settings.opengl_version);if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
 request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,8);
 auto* win=SDL_CreateWindow("Private renderer verification",0,0,width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 if(!win||!SDL_GL_CreateContext(win))throw std::runtime_error(SDL_GetError());validate_opengl_context();SDL_GL_SetSwapInterval(0);prepare_colour_output();
 const auto caps=query_caps();std::cout<<"driver "<<caps.renderer<<" actual "<<caps.version<<" tier "<<gp_gl_tier_name(caps.major*10+caps.minor)<<" scene "<<caps.scene_shaders<<" crisp "<<caps.crisp_sampling<<" fbo "<<caps.framebuffers<<'\n';
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,true,civilian_range(view_range(settings),settings.extend_civilian_range),view_range(settings).fade,settings.traffic_density);
 Renderer renderer(win,world,assets/"hud.bin",settings.gamma);
 renderer.set_presentation({settings.aspect==woj::display::AspectRatio::automatic,settings.hud_lines==woj::display::HudLines::scaled,settings.cockpit==woj::display::Cockpit::completed,settings.fov_degrees,settings.full_detail});
 renderer.set_graphics(settings.antialiasing,settings.filtering,view_range(settings),settings.haze,settings.bloom,settings.bloom_strength);renderer.set_shadows(settings);
 for(auto& note:renderer.graphics_notes())std::cerr<<"[graphics] "<<note<<'\n';
 renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(out/"briefing.ppm");
 std::ofstream pad(out/"route.pad");unsigned last=0;int fields=0;std::vector<double> times;
 auto frame=[&](int n){
  // Acknowledge briefing/tutorial, then sweep the view, accelerate and fire.
  unsigned mask=s.panel.screen==Screen::briefing||s.panel.screen==Screen::training?(last&1?0:1):((n%200<100?64:128)|(n%160<40?1:0)|(n%120<30?2:0));last=mask;
  pad<<"run 1 "<<std::hex<<mask<<std::dec<<'\n';s.set_presentation_extent(renderer.layout_for(s.scenario.cinematic).extend);s.field(mask);
  renderer.frame(s.scenario,s.flight,s.panel);SDL_GL_SwapWindow(win);glFinish();++fields;
 };
 for(int n=0;n<100;++n)frame(n);renderer.capture(out/"warm.ppm");
 for(int n=0;n<count;++n){const double start=now();frame(n+100);times.push_back(now()-start);if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("OpenGL error during continuous rendering");}
 renderer.capture(out/"finish.ppm");s.report(std::cout);
 double total=0;for(double t:times)total+=t;std::sort(times.begin(),times.end());
 std::cout<<"measurement frames "<<count<<" seconds "<<total<<" fps "<<count/total<<" median_ms "<<times[times.size()/2]*1000<<" p95_ms "<<times[size_t((times.size()-1)*.95)]*1000<<" fields "<<fields<<'\n';
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
