#include "mission_files.hpp"
#include "world.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=3)return 2;
 for(int arg=1;arg<3;++arg) {
  auto files=load_mission_files(argv[arg]);auto script=files.script;auto program=decode_program(script);
  const int table=mission_word(script,16),count=mission_half(script,4);
  for(int i=1;i<count;++i){int e=mission_word(script,table+i*4);script[e+2]=0;script[e+3]=0;}
  auto tables=load_steering_tables(std::filesystem::path(argv[arg])/"steering.bin");auto data=load_world(std::filesystem::path(argv[arg])/"world.bin");
  FlightWorld world;world.retail=&data.collision;world.ground_height=[&](double x,double z){return data.regions[0].ground_at(x,z);};for(auto& r:data.regions)world.dome_domains.push_back(r.domain);
  Scenario game(script,files.objectives,files.profiles,&world);game.cinematic=true;game.setSteeringTables(tables);
  for(auto& a:game.actors)a.active=false;
  const int event=arg==1?5:9;const auto& actions=program.events.at(event).actions;
  for(const auto& instruction:actions)if(instruction.code==4) {
   int subject=instruction.args[0],target=instruction.args[1];std::vector<int> ids;
   const int off=program.objects[subject];
   if(mission_word(script,off+4)==-1){for(int k=0;k<mission_word(script,off+8);++k){int ptr=mission_word(script,off+12+k*4);auto it=std::find(program.objects.begin(),program.objects.end(),ptr);ids.push_back(it-program.objects.begin());}}
   else ids.push_back(subject);
   for(int id:ids)if(game.actors[id].actor_class==4){auto& a=game.actors[id];a.active=true;a.hull=a.max_hull;a.order=4;a.target=target;}
  }
  std::vector<int> vehicles;for(auto& a:game.actors)if(a.active)vehicles.push_back(a.id);
  for(int f=0;f<100;++f)game.tick(.02,{},&world);
  for(int id:vehicles){const auto& a=game.actors[id];std::cout<<"Movie"<<(arg==1?4:7)<<" actor"<<id<<" road="<<a.steering.road.active<<" unhandled="<<a.steering.road.unhandled<<" pos="<<a.position.x<<","<<a.position.y<<","<<a.position.z<<"\n";if(!a.steering.road.active)throw std::runtime_error("authored vehicle did not use native road controller");}
  if(!vehicles.empty()) {
    auto& a=game.actors[vehicles.front()];a.position={0,0,0};a.steering.road={};a.steering.active=false;a.ground_mode=0;
    for(int f=0;f<2;++f)game.tick(.02,{},&world);
    if(a.ground_mode!=3 || a.velocity.x!=0 || a.velocity.z!=0)throw std::runtime_error("off-lane constructor did not stop");
    std::cout<<"Off-lane ordinary ground order holds without generic steering\n";
  }
 }
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
