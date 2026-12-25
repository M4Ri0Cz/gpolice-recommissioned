#include "session.hpp"
#include "impact_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=3)return 2;
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private cannon effect check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 SDL_GL_CreateContext(window);
 auto assets=std::filesystem::path(argv[1]);auto output=std::filesystem::path(argv[2]);std::filesystem::create_directories(output);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session session(world,assets,audio,false);
 for(int n=0;n<700;++n)session.field(0);
 auto view=session.scenario.scriptedView();if(!view)throw std::runtime_error("Expected scripted movie view");
 for(auto& actor:session.scenario.actors)actor.model=0;session.scenario.civilians.slots.clear();
 for(auto& region:world.regions){region.geometry={};region.force_field={};region.replacements.clear();}
 session.panel.radio.clear();session.panel.screen=Screen::flight;
 Renderer renderer(window,world,assets/"hud.bin");
 auto snapshot=[&]{renderer.frame(session.scenario,session.flight,session.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 auto empty=snapshot();const auto b=view->basis;const auto eye=view->eye;
 FlightImpact impact;impact.weapon=FlightWeapon::cannon;impact.type=0;impact.actor_id=-1;
 impact.position={eye.x+b[6]*5000./16384,eye.y+b[7]*5000./16384,eye.z+b[8]*5000./16384};
 impact.normal={-b[6]/16384.,-b[7]/16384.,-b[8]/16384.};
 cannon_contact_effects(session.panel.effects,impact,pal_clock(session.panel.elapsed_fields),true);
 if(session.panel.effects.size()!=2)throw std::runtime_error("Missing cannon world layers");
 session.panel.elapsed_fields+=5;auto first=snapshot();renderer.capture(output/"world-104ticks.ppm");
 session.flight.yaw+=1;session.flight.pitch+=.5;session.flight.roll+=1;
 if(first!=snapshot())throw std::runtime_error("cannon effects depend on unrelated craft attitude");
 unsigned changed=0;for(size_t i=0;i<first.size();i+=3)changed+=first[i]!=empty[i]||first[i+1]!=empty[i+1]||first[i+2]!=empty[i+2];
 if(changed<20)throw std::runtime_error("cannon contact layers invisible");
 session.panel.effects.clear();impact.actor_id=7;impact.velocity={b[6]*10.,b[7]*10.,b[8]*10.};impact.normal={};cannon_contact_effects(session.panel.effects,impact,pal_clock(session.panel.elapsed_fields),true);
 if(session.panel.effects.size()!=2)throw std::runtime_error("Missing cannon actor layers");
 session.panel.elapsed_fields+=5;snapshot();renderer.capture(output/"actor-104ticks.ppm");
 update_mesh_effects(session.panel.effects,pal_clock(session.panel.elapsed_fields)+700);
 if(!session.panel.effects.empty())throw std::runtime_error("cannon effects did not expire");
 impact.expired=true;cannon_contact_effects(session.panel.effects,impact,0,true);
 if(!session.panel.effects.empty())throw std::runtime_error("cannon expiry emitted contact layers");
 FlightProjectile tracer{};tracer.weapon=FlightWeapon::cannon;tracer.type=7;
 tracer.position=impact.position;tracer.velocity={b[0]*10.,b[1]*10.,b[2]*10.};
 session.flight.projectiles.push_back(tracer);auto projectile=snapshot();renderer.capture(output/"tracer.ppm");
 unsigned tracer_pixels=0;for(size_t i=0;i<projectile.size();i+=3)
  tracer_pixels+=projectile[i]!=empty[i]||projectile[i+1]!=empty[i+1]||projectile[i+2]!=empty[i+2];
 if(tracer_pixels<20)throw std::runtime_error("Original cannon tracer mesh invisible");
 std::cout<<"cannon_world_layers 2 cannon_actor_layers 2 visible_pixels "<<changed
          <<" tracer_pixels "<<tracer_pixels<<" attitude_changes 0 expiry_silent 1\n";return 0;
} catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
