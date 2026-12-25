// Private check of a bomb's blast at [Graphics] Effects = original, low and
// medium (docs/WEAPON-EFFECTS.md#blasts, #medium). For each player bomb with a blast of the
// first game's (Vanguard Mk II 11, Cluster Bombs 12), the game itself
// flies a bomb from above and ahead of the eye down onto the city and builds
// the blast from the real impact. Stills are kept at fixed times after the
// impact at both settings. Lasers 10, 12 and 16 strike the same street from
// beside the eye (their haze domes, pop and scar), and a Corsair Warhead
// (bomb 10) is laid ahead of the eye (its two pulsing glows); the flight is flown twice at Low and must give the
// same pixels, and Low must change the picture. A second pass, with bloom on,
// compares Low with Medium (flown twice, which must give the same pixels; its
// glare and cast light must change the picture). Bomb 2 is not flown: its
// blast draws no shape at either setting, so its 1000 kg aftermath never starts.
//   woj-blast-render-check ASSETS OUTPUT
#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
    if(argc!=3)return 2;
    SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
    auto* window=SDL_CreateWindow("Private blast check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    SDL_GL_CreateContext(window);
    const auto assets=std::filesystem::path(argv[1]),output=std::filesystem::path(argv[2]);
    std::filesystem::create_directories(output);
    auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");
    Renderer renderer(window,world,assets/"hud.bin");
    auto changed=[](const auto& a,const auto& b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
    // Fields after the impact at which stills are kept.
    constexpr int stills[]={2,10,25,50,90,140};
    struct Case {FlightWeapon weapon;int type;};
    for(int pass=0;pass<2;++pass) {
        // Pass 1: Effects = medium against low, both with bloom on (the glare is part of the bloom).
        if(pass)renderer.set_graphics(woj::display::AntiAliasing::off,woj::display::TextureFiltering::nearest,{},woj::display::Haze::original,true,woj::display::default_bloom_strength);
    for(const Case c:{Case{FlightWeapon::bomb,11},Case{FlightWeapon::bomb,12},Case{FlightWeapon::laser,10},
                      Case{FlightWeapon::laser,12},Case{FlightWeapon::laser,16},Case{FlightWeapon::bomb,10}}) {
        const int type=c.type;const bool laser=c.weapon==FlightWeapon::laser,mine=!laser && type==10;
        const std::string name=std::string(laser?"laser-":"bomb-")+std::to_string(type);
        std::vector<std::vector<unsigned char>> pictures[3];
        for(int run=0;run<3;++run) {
            const bool low=run>0;
            renderer.set_effects(pass?(low?woj::display::Effects::medium:woj::display::Effects::low):
                                 low?woj::display::Effects::low:woj::display::Effects::original,0);
            Session s(world,assets,audio,false);
            // Past the opening panels (the deploying confirm), then settled in flight.
            for(int n=0;n<700;++n) {
                PlayerInput in;in.confirm=s.panel.screen!=Screen::flight && n%10==0;
                s.field(in);
            }
            if(s.panel.screen!=Screen::flight)throw std::runtime_error("The mission did not reach flight");
            s.panel.radio.clear();
            // Forward is the craft's heading; the bomb starts 14,000 units
            // ahead and 9,000 above and comes down at 6,000 units a second.
            const double yaw=s.flight.yaw;
            const Vec3 forward{std::sin(yaw),0,std::cos(yaw)};
            FlightProjectile shot;shot.weapon=c.weapon;shot.type=type;shot.launch_clock=5000;
            shot.launch_pose={16384,0,0,0,16384,0,0,0,16384};
            shot.position={s.flight.position.x+forward.x*14000,s.flight.position.y+9000,s.flight.position.z+forward.z*14000};
            shot.velocity={forward.x*1500,-6000,forward.z*1500};
            // A laser comes down on the same spot from just above the eye, at a laser's speed;
            // the Warhead (a mine) is laid 9,000 units ahead, level with the eye, and stays.
            if(laser){shot.position={s.flight.position.x,s.flight.position.y+600,s.flight.position.z};
                      const Vec3 aim{forward.x*14000,-s.flight.position.y-600,forward.z*14000};
                      const double l=std::sqrt(aim.x*aim.x+aim.y*aim.y+aim.z*aim.z);
                      shot.velocity={aim.x/l*273000,aim.y/l*273000,aim.z/l*273000};shot.damage=10;}
            if(mine){shot.position={s.flight.position.x+forward.x*9000,s.flight.position.y,s.flight.position.z+forward.z*9000};shot.velocity={0,0,0};}
            shot.seconds_left=std::numeric_limits<double>::infinity();shot.actor_half=shot.actor_half_y=100;shot.wall_half=200;
            s.flight.projectiles.push_back(shot);
            int hit=-1;
            for(int f=0;f<400 && hit<0;++f) {
                s.field(0);
                for(const auto& i:s.flight.impacts)if(i.weapon==c.weapon)hit=f;
                if(mine && f==20)hit=f;
            }
            if(hit<0)throw std::runtime_error(name+" did not reach the ground");
            int done=0;
            for(int f=1;f<=stills[5];++f) {
                s.field(0);
                renderer.frame(s.scenario,s.flight,s.panel);
                if(f!=stills[done])continue;
                std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
                if(run<2)renderer.capture(output/(name+"-"+std::to_string(f*20)+"ms"+
                    (pass?(low?"-medium.ppm":"-lowbloom.ppm"):low?"-low.ppm":"-original.ppm")));
                pictures[run].push_back(std::move(pixels));++done;
            }
            if(run==0 && !pass)std::cout<<name<<(mine?" laid":" reached the ground")<<" "<<hit<<" fields after release\n";
        }
        const std::string level=pass?"medium":"low";
        if(pictures[2]!=pictures[1])throw std::runtime_error("Flying "+name+" again at "+level+" changed the pixels");
        unsigned total=0;
        for(int k=0;k<6;++k) {
            const auto added=changed(pictures[1][k],pictures[0][k]);total+=added;
            std::cout<<name<<" at "<<stills[k]*20<<" ms after the impact: "<<level<<" differs"<<(pass?" from low":"")<<" in "<<added<<" pixels\n";
        }
        if(!total && (!pass || !mine))throw std::runtime_error("Effects = "+level+" left "+name+" unchanged");
    }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
