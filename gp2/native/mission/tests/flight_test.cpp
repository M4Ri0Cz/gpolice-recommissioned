#include "../flight_geometry.hpp"
#include "../steering.hpp"
#include <cstdlib>
#include <iostream>

using namespace woj::mission;
using namespace woj::mission::flight_math;

namespace {
void check(bool ok, const char* what) {
    if (!ok) { std::cerr << "FAILED " << what << '\n'; std::exit(1); }
}
void near(double actual, double ref, double tolerance, const char* label) {
    if (std::abs(actual-ref) > tolerance) {
        std::cerr << label << " got " << actual << ", expected " << ref << " +/- " << tolerance << '\n';
        std::exit(1);
    }
}

// Independent 430-field PAL mission.csv observed 7 November 2026.
// Starts each trial in free space. The original full run included urban
// collisions, so use its clear-flight intervals for speed comparisons.
void flight_trace() {
    const Vec3 spawn{6832128,2030,2506752};
    const double vscale = 1040.0/256;
    Flight f; f.spawn(spawn,48920);
    FlightInput input;
    input.strafe = 1;
    f.step(20*.02,input,{});
    near(f.roll/angle_unit,3078,1e-8,"right bank at field 20");
    f.step(5*.02,input,{});
    near(f.velocity.z/vscale,4998,10,"right strafe at field 25");
    near(f.velocity.x/vscale,-116,10,"right strafe yaw projection");
    near(f.velocity.y/vscale,90,30,"right strafe world lift");
    input.strafe = -1;
    f.step(20*.02,input,{});
    near(f.roll/angle_unit,0,1e-8,"twentieth reversal update passes level");
    check(f.velocity.z>0,"reversal carries residual lateral motion");
    f.step(27*.02,input,{});
    near(f.velocity.z/vscale,-5001,15,"left strafe within two fields of PAL field 45");
    f.step(20*.02,{},{});
    check(std::abs(f.velocity.z/vscale)<2200,"release decays roll and lateral motion");

    f.spawn(spawn,48920);
    input = {}; input.lift=1;
    f.step(1,input,{});
    near(f.velocity.y/vscale,5051,70,"raised hover at field 50");
    near(std::hypot(f.velocity.x,f.velocity.z),0,1e-7,"hover stays on the vertical axis");
    f.spawn(spawn,48920);
    input = {}; input.thrust=1; input.strafe=1;
    f.step(1.5,input,{});
    near(f.velocity.y/vscale,475,40,"banked forward lift at field 75");
    near(f.velocity.z/vscale,3189,80,"banked forward lateral speed at field 75");
    check(f.velocity.x/vscale < -9695,"open-air drive reaches reference speed from wall contact");
}

void timing_and_steering() {
    Flight a,b; FlightInput input;
    input.yaw=.6; input.pitch=-.4; input.thrust=1; input.strafe=.5;
    a.step(1.5,input,{});
    for (int i=0;i<180;++i) b.step(1.0/120,input,{});
    near(length(sub(a.position,b.position)),0,1e-8,"120 Hz rendering preserves motion");
    near(length(sub(a.velocity,b.velocity)),0,1e-8,"120 Hz rendering preserves speed");
    check(a.yaw>0 && a.pitch<0 && a.roll>0,"turn and pitch directions");
    near(length(a.forward()),1,1e-12,"normalized gun/camera forward vector");
    a.spawn({},0); input={}; input.thrust=-1;
    a.step(2,input,{}); check(a.velocity.z<0,"reverse produces aft movement");
}

void sweeps() {
    FlightWorld w;
    w.solids.push_back({{-4000,0,12000},{4000,8000,12010}});
    Flight f; f.spawn({0,3000,0},0); FlightInput input; input.thrust=1;
    f.step(3,input,w);
    check(f.position.z<=11000 && f.position.z>=10999,"thin wall blocks full thrust at hull extent");
    input.strafe=1; f.step(.4,input,w);
    check(f.position.x>500,"wall contact permits lateral sliding");
    w.solids.clear();
    w.ground_height=[](double x,double) { return x>=16384 ? 32768.0 : 0.0; };
    Contact c=world_crossing({15000,7000,8000},{6000,0,0},w);
    near(c.fraction,(16384.0-15000)/6000,1e-10,"ray hits raised road tile edge");
    check(c.normal.x==-1,"raised road edge normal");
    c=world_crossing({20000,35000,10000},{0,-3000,0},w);
    near(c.fraction,(35000.0-32768)/3000,1e-10,"ray hits actual road elevation");
    w.contain_city({{0,0,0},{50000,196608,50000}});
    c=world_crossing({47000,70000,25000},{5000,0,0},w,{1000,1000,1000});
    near(c.fraction,.4,1e-10,"city boundary retains hull inside authored area");
    c=world_crossing({45000,195000,25000},{0,2000,0},w,{1000,1000,1000});
    near(c.fraction,608.0/2000,1e-10,"force-field ceiling retains hull");
}

void combat() {
    Flight f; f.spawn({0,6000,0},0); FlightWorld w;
    w.targets.push_back({19,{120,6000,25000},1600,true});
    FlightInput i; i.primary_fire=true;
    f.step(.12,i,w);
    check(f.hits.size()==1 && f.hits[0].actor_id==19 && f.hits[0].damage==100,
          "cannon sweep hits the live actor between fields");
    check(f.impacts.size()==1 && f.impacts[0].actor_id==19 && !f.impacts[0].expired &&
          f.impacts[0].position.z>22000 && f.impacts[0].position.z<25000,
          "actor impact exposes the contact position");
    check(f.primary_shots==1 && f.cannon_charge==98 && f.aimed_actor==19,
          "primary ammunition and Normal damage");
    f.step(.5,{},w); check(f.cannon_charge==99,"primary charge regenerates on release");
    check(f.impacts.empty(),"impact notifications clear between public steps");
    w.solids.push_back({{-5000,0,18000},{5000,10000,18001}});
    f.step(.3,i,w);
    check(f.aimed_actor==-1 && f.hits.empty(),"wall occludes both reticle and rounds");
    check(!f.impacts.empty() && f.impacts[0].actor_id==-1 && !f.impacts[0].expired,
          "world contact emits an impact without actor damage");
    near(f.impacts[0].position.z,18000,1e-6,"world impact contact position");
    check(f.impacts[0].normal.z==-1 && f.impacts[0].normal.x==0 && f.impacts[0].normal.y==0,
          "world impact exposes the swept plane normal");
    f.spawn({0,6000,0},0); w.solids.clear(); i={}; i.secondary_fire=true;
    f.step(.66,i,w);
    check(f.secondary_shots==1 && f.seekers==9,"seeker ammo and independent cooldown");
    f.step(.6,{},w);
    check(f.hits.size()==1 && f.hits[0].actor_id==19 && f.hits[0].damage==900,"seeker impact");
    w.targets.clear(); f.spawn({0,6000,0},0);
    f.step(.02,i,w);
    check(f.projectiles.size()==1 && f.projectiles.front().target_id==-1,"unlocked seeker launch");
    f.step(11,{},{});
    check(f.projectiles.empty(),"unlocked seeker expires");
    check(f.impacts.size()==1 && f.impacts[0].expired && f.impacts[0].actor_id==-1,
          "expiry is distinguished from a contact effect");
}
} // namespace

// The Corsair's SONIC and the Raptor's BBQ-ROCKET fire the same missiles; their hits tell whose they were (presentation only).
// A Raptor moves only over a retail city, so a Venom's rocket stands for every craft that is no Corsair. Both
// move by the disc's trigonometry tables: a mission cache's steering.bin, the program's argument.
void sonic_or_bbq(const char* path) {
    const auto tables=load_steering_tables(path);
    for(const bool corsair:{true,false}) {
        Flight f;f.spawn({0,6000,0},0);f.inventory.configure(corsair?953:3365);f.inventory.slots.fill(50);f.inventory.secondary=corsair?4:2;
        FlightWorld w;w.space=corsair;w.math_tables=&tables;
        for(const int type:{11,12,15}){MissileProfile p;p.launch_speed=p.cruise=60000;p.urban_life=p.space_life=4000;p.damage=100;w.weapon_assets.missiles[type]=p;}
        w.solids.push_back({{-50000,-50000,30000},{50000,50000,30001}});
        int seen[2]{};bool right=true;FlightInput i;i.secondary_fire=true;
        for(int field=0;field<100;++field) {
            f.step(.02,i,w);if(field==30)i.secondary_fire=false;
            for(const auto& hit:f.impacts)if(hit.weapon==FlightWeapon::missile){++seen[hit.type==12];right=right && hit.from_corsair==corsair;}
        }
        check(right && (corsair?seen[0]>=2 && seen[1]>=1:seen[0]>=1),corsair?"a SONIC's hits are a Corsair's":"another craft's are not");
    }
}

int main(int argc,char** argv) {
    if(argc>1)sonic_or_bbq(argv[1]);
    else std::cout << "without a steering.bin: whose a SONIC's and a BBQ-ROCKET's hits are was not checked\n";
    flight_trace();
    timing_and_steering();
    sweeps();
    combat();
    std::cout << "PAL flight trace, render timing, hull sweeps and live weapons passed\n";
}
