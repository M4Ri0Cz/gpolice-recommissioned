// Private check of the Gouraud bolts at [Graphics] Effects = original, low
// and medium (docs/WEAPON-EFFECTS.md#bolts, #medium). Each player laser and cannon bolt, and the
// orbital cannon's three rounds (21-23, drawn at the player's scale), is frozen
// side-on across the view, far (18,000 units) and close (3,000), and captured
// at both settings. Low must add light around a far bolt (a close one may
// fill enough of the view that Low leaves it to the mesh), and redrawing a
// frozen scene must give the same pixels. A second pass, with bloom on,
// compares Low with Medium (its glare; the city is removed, so nothing is lit).
//   woj-bolt-render-check ASSETS OUTPUT
#include "session.hpp"
#include "projectile_visual.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
    if(argc!=3)return 2;
    SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
    auto* window=SDL_CreateWindow("Private bolt check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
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
    for(int pass=0;pass<2;++pass) {
        // Pass 1: Effects = medium against low, both with bloom on (the glare is part of the bloom).
        if(pass)renderer.set_graphics(woj::display::AntiAliasing::off,woj::display::TextureFiltering::nearest,{},woj::display::Haze::original,true,woj::display::default_bloom_strength);
    for(const auto& [weapon,type]:std::vector<std::pair<FlightWeapon,int>>{{FlightWeapon::laser,10},{FlightWeapon::laser,12},
            {FlightWeapon::laser,16},{FlightWeapon::cannon,7},{FlightWeapon::cannon,19},{FlightWeapon::cannon,20},
            {FlightWeapon::cannon,21},{FlightWeapon::cannon,22},{FlightWeapon::cannon,23}})
        // The orbital rounds fly at scale 70, the player's cannon at 764: they are
        // placed 764/70 times as far, so they look as an enemy's round does at
        // 8,000, 3,000 and 1,100 units (18,000 would be past the far plane).
        for(double distance:type>=21 && type<=23?std::vector<double>{87300.,32700.,12000.}:std::vector<double>{18000.,8000.,3000.}) {
            FlightProjectile shot;shot.weapon=weapon;shot.type=type;
            // Back along the view's X so the lit front of the bolt is in view.
            const auto visual=weapon==FlightWeapon::laser?laser_visual(type,false):cannon_visual(type,true);
            float front=0;for(const auto& v:world.models.at(visual.model).vertices)front=std::max(front,v.z);
            const double back=front*visual.scale/256.*.75;
            shot.position={eye.x+(b[6]*distance-b[0]*back)/16384,eye.y+(b[7]*distance-b[1]*back)/16384,eye.z+(b[8]*distance-b[2]*back)/16384};
            shot.velocity={b[0]*273000./16384,b[1]*273000./16384,b[2]*273000./16384};shot.age=.2;
            // Its own Z along the view's X: the bolt crosses the view side-on.
            shot.launch_pose={std::int16_t(-b[6]),std::int16_t(-b[7]),std::int16_t(-b[8]),b[3],b[4],b[5],b[0],b[1],b[2]};
            const auto name=std::string(weapon==FlightWeapon::laser?"laser-":"cannon-")+std::to_string(type)+(distance>10000*(type>=21 && type<=23?6.:1.)?"-far":distance>5000*(type>=21 && type<=23?4.:1.)?"-mid":"-close");
            std::vector<unsigned char> pictures[2];
            for(int low=0;low<2;++low) {
                const auto effects=pass?(low?woj::display::Effects::medium:woj::display::Effects::low):
                                   low?woj::display::Effects::low:woj::display::Effects::original;
                renderer.set_effects(effects,0);
                s.flight.projectiles.clear();const auto empty=frame();
                // A light is cast from the frame after the one that gathered it.
                s.flight.projectiles={shot};pictures[low]=frame();pictures[low]=frame();
                if(frame()!=pictures[low])throw std::runtime_error("Redrawing a frozen bolt changed the pixels");
                renderer.capture(output/(name+(pass?(low?"-medium.ppm":"-lowbloom.ppm"):low?"-low.ppm":"-original.ppm")));
                std::cout<<name<<" "<<woj::display::to_string(effects)<<(pass?" with bloom":"")<<" pixels "<<changed(pictures[low],empty)<<'\n';
            }
            const auto added=changed(pictures[1],pictures[0]);
            std::cout<<name<<(pass?" medium differs from low in ":" low differs in ")<<added<<" pixels\n";
            if(!pass && !added && distance>10000*(type>=21 && type<=23?6.:1.))throw std::runtime_error("Effects = low left a far bolt unchanged");
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
