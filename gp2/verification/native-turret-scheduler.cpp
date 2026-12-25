#include "mission_files.hpp"
#include "world.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try{
 auto assets=std::filesystem::path(argv[1]);auto files=load_mission_files(assets);auto script=files.script;
 for(int i=1,n=mission_half(script,4),table=mission_word(script,16);i<n;++i){int e=mission_word(script,table+4*i);script[e+2]=script[e+3]=0;}
 auto tables=load_steering_tables(assets/"steering.bin");auto data=load_world(assets/"world.bin");FlightWorld world;world.retail=&data.collision;world.math_tables=&tables;world.ground_height=[](double,double){return 0.;};for(auto&r:data.regions)world.dome_domains.push_back(r.domain);
 unsigned seed;int mixed;while(std::cin>>seed>>mixed){
  Scenario game(script,files.objectives,files.profiles,&world);game.cinematic=true;
  auto example=*std::find_if(game.actors.begin(),game.actors.end(),[](const auto&a){return a.actor_class==5 && a.steering.type==7;});
  for(auto&a:game.actors)a.active=false;
  std::array<int,8> deadlines;
  for(int i=0;i<8;++i){int deadline;std::cin>>deadline;auto&a=game.actors[20+i];a=example;a.id=20+i;a.active=true;a.steering.placed_flags=0;a.ground_turret={};deadlines[i]=deadline;}
  game.tick(.02,{},&world);
  for(int i=0;i<8;++i){auto&t=game.actors[20+i].ground_turret[0];t={};t.initialized=true;t.pitch=0;t.last=20;t.next=20+deadlines[i];t.schedule_order=i+1;}
  if(mixed){game.civilians.slots.resize(4);game.setSteeringView({});for(int i=1;i<8;i+=2){game.actors[20+i].active=false;auto&slot=game.civilians.slots[i/2];slot.wake=20+deadlines[i];slot.schedule_order=i+1;}}
  game.randomState()=seed;game.tick(.02,{},&world);
  for(int i=0;i<8;++i){auto&t=game.actors[20+i].ground_turret[0];if(mixed && (i&1))std::cout<<game.civilians.slots[i/2].wake-20<<" 0 ";else std::cout<<t.yaw_rate<<' '<<t.pitch_rate<<' ';}
  std::cout<<game.randomState()<<'\n';
 }
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
