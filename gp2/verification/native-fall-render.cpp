// Private check of the bomb falls at [Graphics] Effects = original, low and
// medium (docs/WEAPON-EFFECTS.md#falls, #medium). Each player bomb with a fall (types 11, 12
// and 2) is released in front of the eye, far (16,000 units), mid (6,000) and
// close (2,000), and flown field by field for 3.1 s, falling across the view.
// Stills are captured at 0.5, 1.5 and 3.0 s at both settings. Low must change
// the picture of a far fall at every still, and the same flight flown again
// must give the same pixels. It also prints the mean time of a drawn frame
// (including the read-back, the same at both settings) for each setting. A
// second pass, with bloom on, compares Low with Medium (the city is removed,
// so nothing is lit).
//   woj-fall-render-check ASSETS OUTPUT
#include "session.hpp"
#include <chrono>
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
    if(argc!=3)return 2;
    SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
    auto* window=SDL_CreateWindow("Private fall check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    SDL_GL_CreateContext(window);
    const auto assets=std::filesystem::path(argv[1]),output=std::filesystem::path(argv[2]);
    std::filesystem::create_directories(output);
    auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
    for(int n=0;n<700;++n)s.field(0);
    const auto view=s.scenario.scriptedView();
    if(!view){s.scenario.cinematic=true;s.flight.yaw=s.flight.pitch=s.flight.roll=0;}
    for(auto& a:s.scenario.actors)a.model=0;
    for(auto& r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
    s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;
    Renderer renderer(window,world,assets/"hud.bin");
    auto frame=[&]{
        renderer.frame(s.scenario,s.flight,s.panel);
        std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;
    };
    auto changed=[](const auto& a,const auto& b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
    const auto b=view?view->basis:steering::Matrix{16384,0,0,0,16384,0,0,0,16384};
    auto eye=view?view->eye:s.flight.position;if(!view)eye.y+=646;
    const auto base_fields=s.panel.elapsed_fields+1000;
    constexpr int stills[]={24,72,144};
    for(int pass=0;pass<2;++pass) {
        // Pass 1: Effects = medium against low, both with bloom on (the glare is part of the bloom).
        if(pass)renderer.set_graphics(woj::display::AntiAliasing::off,woj::display::TextureFiltering::nearest,{},woj::display::Haze::original,true,woj::display::default_bloom_strength);
    for(int type:{11,12,2})
        for(double distance:{16000.,6000.,2000.}) {
            const auto name="bomb-"+std::to_string(type)+(distance>10000?"-far":distance>4000?"-mid":"-close");
            std::vector<std::vector<unsigned char>> pictures[2];double spent[2]{};int drawn[2]{};
            for(int low=0;low<2;++low)for(int lap=0;lap<2;++lap) {
                renderer.set_effects(pass?(low?woj::display::Effects::medium:woj::display::Effects::low):
                                     low?woj::display::Effects::low:woj::display::Effects::original,0);
                // Released above the line of sight, slightly to the left; it
                // falls across the view at 4,000 units a second and drifts right.
                const double above=distance*.3,left=distance*.2;
                FlightProjectile shot;shot.weapon=FlightWeapon::bomb;shot.type=type;shot.launch_clock=5000;
                shot.launch_pose={16384,0,0,0,16384,0,0,0,16384};
                auto at=[&](double ax,double ay,double az){return Vec3{eye.x+(b[0]*ax+b[3]*ay+b[6]*az)/16384,
                                                                       eye.y+(b[1]*ax+b[4]*ay+b[7]*az)/16384,
                                                                       eye.z+(b[2]*ax+b[5]*ay+b[8]*az)/16384};};
                const Vec3 start=at(-left,above,distance),later=at(-left+600,above-4000,distance);
                shot.velocity={later.x-start.x,later.y-start.y,later.z-start.z};
                std::vector<std::vector<unsigned char>> taken;
                for(int f=0;f<=stills[2];++f) {
                    s.panel.elapsed_fields=base_fields+f;
                    shot.age=f*.02;
                    shot.position={start.x+shot.velocity.x*shot.age,start.y+shot.velocity.y*shot.age,start.z+shot.velocity.z*shot.age};
                    s.flight.projectiles={shot};
                    const auto began=std::chrono::steady_clock::now();
                    auto pixels=frame();
                    spent[low]+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count();++drawn[low];
                    for(int k=0;k<3;++k)if(f==stills[k]) {
                        if(!lap)renderer.capture(output/(name+"-"+std::to_string(f*20)+"ms"+
                            (pass?(low?"-medium.ppm":"-lowbloom.ppm"):low?"-low.ppm":"-original.ppm")));
                        taken.push_back(std::move(pixels));break;
                    }
                }
                // Rewinding the clock clears the falls for the next lap.
                s.panel.elapsed_fields=base_fields-1000;s.flight.projectiles.clear();frame();
                if(lap && taken!=pictures[low])throw std::runtime_error("Flying "+name+" again changed the pixels");
                pictures[low]=std::move(taken);
            }
            if(!pass)std::cout<<name<<" frame: original "<<spent[0]/drawn[0]<<" ms, low "<<spent[1]/drawn[1]<<" ms\n";
            for(int k=0;k<3;++k) {
                const auto added=changed(pictures[1][k],pictures[0][k]);
                std::cout<<name<<" at "<<stills[k]*20<<" ms: "<<(pass?"medium differs from low":"low differs")<<" in "<<added<<" pixels\n";
                if(!pass && !added && distance>10000)throw std::runtime_error("Effects = low left a far fall unchanged");
            }
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
