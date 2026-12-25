// Private check of bullet holes and burn marks at [Graphics] Effects =
// original, low and medium (docs/MARKS-DESIGN.md#checks). Story 1 is flown
// into flight and the cockpit shell is hidden (one press of Select), so the
// street ahead is in plain view. The game itself then flies each round from
// just above the eye onto the street at 6,500, 9,000 and 14,000 units ahead:
// one cannon round, a burst of five, and a stream of six laser hits (type
// 10). A Vanguard Mk II (bomb 11) comes down on the road as in
// woj-blast-render-check. An armed missile (type 1) flies straight onto the
// road 14,000 units ahead and leaves a missile scorch (17 December 2026).
// For the wall, the craft is set 6,000 units in
// front of the nearest textured wall of the city mesh, facing it, and three
// rounds are fired at the wall's middle. The craft is held still, so every
// still of a case has the same view. Stills are kept at 40 ms, 0.4, 1.5, 3 and 8 s after
// the first impact: Original, Low with Nearest and with Trilinear filtering,
// and Medium (bloom on). Low is flown twice and must give the same pixels,
// and Low must still change the picture at 8 s, when only the soot is left.
// Original is compared with the build before marks separately.
//   woj-marks-render-check ASSETS OUTPUT [CASE...]
#include "session.hpp"
#include <cmath>
#include <iostream>
#include <set>
using namespace woj::mission;
namespace {
constexpr double PI=3.14159265358979323846;
// Story 1 in flight, cockpit shell hidden.
void into_flight(Session& s) {
    for(int n=0;n<700;++n) {
        PlayerInput in;in.confirm=s.panel.screen!=Screen::flight && n%10==0;
        s.field(in);
    }
    if(s.panel.screen!=Screen::flight)throw std::runtime_error("The mission did not reach flight");
    for(int n=0;n<4;++n){PlayerInput in;in.pad=n==0?4u:0u;s.field(in);}
    s.panel.radio.clear();
}
FlightProjectile round(FlightWeapon weapon,int type,const Vec3& from,const Vec3& aim) {
    FlightProjectile shot;shot.weapon=weapon;shot.type=type;shot.launch_clock=5000;
    shot.launch_pose={16384,0,0,0,16384,0,0,0,16384};
    shot.seconds_left=std::numeric_limits<double>::infinity();shot.actor_half=shot.actor_half_y=100;shot.wall_half=200;
    shot.damage=10;shot.position=from;
    const double l=std::sqrt(aim.x*aim.x+aim.y*aim.y+aim.z*aim.z);
    const double speed=weapon==FlightWeapon::laser?273000:120000;
    shot.velocity={aim.x/l*speed,aim.y/l*speed,aim.z/l*speed};
    if(weapon==FlightWeapon::missile) {
        // Guidance sets a missile's velocity each field from its pose's
        // forward row and its cruise speed; with no target it flies straight.
        shot.target_id=-1;shot.cruise=speed;
        for(int k=0;k<3;++k)shot.launch_pose[6+k]=std::int16_t(std::lround((k==0?aim.x:k==1?aim.y:aim.z)/l*16384));
    }
    return shot;
}
}
int main(int argc,char**argv) try {
    if(argc<3)return 2;
    std::set<std::string> only;for(int i=3;i<argc;++i)only.insert(argv[i]);
    SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
    auto* window=SDL_CreateWindow("Private marks check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    SDL_GL_CreateContext(window);
    const auto assets=std::filesystem::path(argv[1]),output=std::filesystem::path(argv[2]);
    std::filesystem::create_directories(output);
    auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");
    Renderer renderer(window,world,assets/"hud.bin");
    auto changed=[](const auto& a,const auto& b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
    // Fields after the first impact at which stills are kept: 40 ms, 0.4,
    // 1.5, 3 and 8 s. Every field is drawn to 3 s, as in play.
    constexpr int stills[]={2,20,75,150,400};
    constexpr int drawn_to=150,last=400;
    struct Case {std::string name;FlightWeapon weapon;int type,shots,every;double ahead,turn;bool level;Vec3 aim{},stand{};};
    std::vector<Case> cases;
    for(double ahead:{6500.,9000.,14000.}) {
        const std::string at=std::to_string(int(ahead));
        cases.push_back({"cannon-"+at,FlightWeapon::cannon,7,1,1,ahead,0,false});
        cases.push_back({"burst-"+at,FlightWeapon::cannon,7,5,1,ahead,0,false});
        cases.push_back({"laser-"+at,FlightWeapon::laser,10,6,3,ahead,0,false});
    }
    cases.push_back({"bomb-11",FlightWeapon::bomb,11,1,1,14000,0,false});
    cases.push_back({"missile-14000",FlightWeapon::missile,1,1,1,14000,0,false});
    if(only.empty() || only.count("wall")) {
        // The nearest textured, opaque wall of the city mesh facing the eye,
        // in any direction, its triangle at least 300 units across, with a
        // texel map. The craft
        // is then held 6,000 units in front of it, facing it, and the rounds
        // are aimed at its middle.
        Session s(world,assets,audio,false);into_flight(s);
        const Vec3 eye=s.flight.position;
        const auto& mesh=world.regions.at(s.panel.world_region).geometry;
        const bool lit=mesh.normals.size()==mesh.vertices.size();
        double best=1e300;Vec3 target{},out{};
        for(const auto& batch:mesh.batches) {
            const auto texture=world.textures.find(batch.texture);
            if(texture==world.textures.end() || !texture->second.width)continue;
            for(std::uint32_t v=batch.first;v+3<=batch.first+batch.count;v+=3) {
                if(mesh.face_flags.size()*3==mesh.vertices.size() && (mesh.face_flags[v/3]&0x100))continue;
                const auto& a=mesh.vertices[v];const auto& b=mesh.vertices[v+1];const auto& c=mesh.vertices[v+2];
                const double A[3]={b.x-a.x,b.y-a.y,b.z-a.z},B[3]={c.x-a.x,c.y-a.y,c.z-a.z};
                double n[3]={A[1]*B[2]-A[2]*B[1],A[2]*B[0]-A[0]*B[2],A[0]*B[1]-A[1]*B[0]};
                const double area=std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
                if(area<2*300*300)continue;
                for(double& k:n)k/=area;
                if(std::fabs(n[1])>.2)continue;
                // A texel map (0.2 % of the city's faces have none and take no mark).
                if(std::fabs((b.u-a.u)*(c.v-a.v)-(c.u-a.u)*(b.v-a.v))<1e-9)continue;
                const Vec3 mid{(a.x+b.x+c.x)/3,(a.y+b.y+c.y)/3,(a.z+b.z+c.z)/3};
                const double to[3]={eye.x-mid.x,eye.y-mid.y,eye.z-mid.z};
                double sign=n[0]*to[0]+n[1]*to[1]+n[2]*to[2]>0?1:-1;
                if(lit) {
                    double sum[3]{};
                    for(int k=0;k<3;++k)for(int r=0;r<3;++r)sum[r]+=mesh.normals[v+k][r];
                    if(sum[0]*to[0]+sum[1]*to[1]+sum[2]*to[2]<=0)continue;
                    sign=sum[0]*n[0]+sum[1]*n[1]+sum[2]*n[2]>0?1:-1;
                } else if(sign<0)continue;
                const double d=std::sqrt(to[0]*to[0]+to[2]*to[2]);
                if(d>=best || mid.y<300)continue;
                const double h=std::sqrt(n[0]*n[0]+n[2]*n[2]);
                best=d;target=mid;out={sign*n[0]/h,0,sign*n[2]/h};
            }
        }
        if(best<1e299) {
            std::cout<<"wall: a city wall "<<int(best)<<" units from the eye, its middle "<<int(target.y)<<" up\n";
            Case wall{"wall",FlightWeapon::cannon,7,3,1,6000,0,true};
            wall.stand={target.x+out.x*6000,eye.y,target.z+out.z*6000};wall.aim={target.x-wall.stand.x,target.y-wall.stand.y,target.z-wall.stand.z};
            cases.push_back(wall);
        } else std::cout<<"wall: no city wall; not flown\n";
    }
    struct Mode {const char* name;woj::display::Effects effects;woj::display::TextureFiltering filter;bool bloom;};
    const Mode modes[]={{"original",woj::display::Effects::original,woj::display::TextureFiltering::nearest,false},
                        {"low",woj::display::Effects::low,woj::display::TextureFiltering::nearest,false},
                        {"low-again",woj::display::Effects::low,woj::display::TextureFiltering::nearest,false},
                        {"low-trilinear",woj::display::Effects::low,woj::display::TextureFiltering::trilinear,false},
                        {"medium",woj::display::Effects::medium,woj::display::TextureFiltering::nearest,true}};
    int failures=0;
    for(const auto& c:cases) {
        if(!only.empty() && !only.count(c.name))continue;
        std::vector<std::vector<unsigned char>> pictures[5];
        for(int run=0;run<5;++run) {
            const auto& mode=modes[run];
            renderer.set_graphics(woj::display::AntiAliasing::off,mode.filter,{},woj::display::Haze::original,mode.bloom,
                                  mode.bloom?woj::display::default_bloom_strength:0);
            renderer.set_effects(mode.effects,0);
            Session s(world,assets,audio,false);into_flight(s);
            if(c.level){s.flight.position=c.stand;s.flight.yaw=std::atan2(c.aim.x,c.aim.z);s.flight.velocity={0,0,0};}
            const double yaw=s.flight.yaw+c.turn;
            const Vec3 forward{std::sin(yaw),0,std::cos(yaw)};
            const Vec3 eye=s.flight.position;
            // The craft is held where it is, so every still has the same view.
            const double held[3]={s.flight.yaw,s.flight.pitch,s.flight.roll};
            auto hold=[&]{s.flight.position=eye;s.flight.velocity={0,0,0};s.flight.yaw=held[0];s.flight.pitch=held[1];s.flight.roll=held[2];};
            auto shoot=[&] {
                if(c.weapon==FlightWeapon::bomb) {
                    auto shot=round(c.weapon,c.type,{eye.x+forward.x*14000,eye.y+9000,eye.z+forward.z*14000},{0,-1,0});
                    shot.velocity={forward.x*1500,-6000,forward.z*1500};
                    s.flight.projectiles.push_back(shot);
                } else if(c.level)s.flight.projectiles.push_back(round(c.weapon,c.type,eye,c.aim));
                else s.flight.projectiles.push_back(round(c.weapon,c.type,{eye.x,eye.y+600,eye.z},
                                                          {forward.x*c.ahead,-eye.y-600,forward.z*c.ahead}));
            };
            int fired=0,hit=-1;
            for(int f=0;f<600 && hit<0;++f) {
                if(fired<c.shots && f%c.every==0){shoot();++fired;}
                s.field(0);hold();
                for(const auto& i:s.flight.impacts)if(i.weapon==c.weapon){hit=f;
                    if(run==0)std::cout<<c.name<<": first impact "<<f<<" fields after the first shot, "
                        <<int(std::sqrt((i.position.x-eye.x)*(i.position.x-eye.x)+(i.position.z-eye.z)*(i.position.z-eye.z)))
                        <<" units away, "<<int(i.position.y)<<" up, normal "<<i.normal.x<<" "<<i.normal.y<<" "<<i.normal.z
                        <<(i.actor_id>=0?", on a craft":"")<<"\n";}
            }
            if(hit<0)throw std::runtime_error(c.name+" hit nothing");
            int done=0;
            for(int f=1;f<=last;++f) {
                if(fired<c.shots && (hit+f)%c.every==0){shoot();++fired;}
                s.field(0);hold();
                const bool still=f==stills[done];
                if(f>drawn_to && !still)continue;
                renderer.frame(s.scenario,s.flight,s.panel);
                if(!still)continue;
                std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
                if(run!=2)renderer.capture(output/(c.name+"-"+std::to_string(f*20)+"ms-"+mode.name+".ppm"));
                pictures[run].push_back(std::move(pixels));++done;
            }
        }
        if(pictures[2]!=pictures[1]){std::cout<<"FAIL "<<c.name<<": flying again at low changed the pixels\n";++failures;}
        for(int k=0;k<5;++k)
            std::cout<<c.name<<" at "<<stills[k]*20<<" ms: low differs from original in "<<changed(pictures[1][k],pictures[0][k])
                     <<" pixels, trilinear from nearest in "<<changed(pictures[3][k],pictures[1][k])
                     <<", medium from low in "<<changed(pictures[4][k],pictures[1][k])<<"\n";
        // Where the mark is: the box of pixels Low changes at 8 s.
        int x0=640,y0=480,x1=-1,y1=-1;
        for(int y=0;y<480;++y)for(int x=0;x<640;++x) {
            const std::size_t i=(std::size_t(y)*640+x)*3;const auto& a=pictures[1][4];const auto& b=pictures[0][4];
            if(a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2]){x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,479-y);y1=std::max(y1,479-y);}
        }
        if(x1>=0)std::cout<<c.name<<": the mark at 8 s spans x "<<x0<<"-"<<x1<<", y "<<y0<<"-"<<y1<<" (from the top)\n";
        else{std::cout<<"FAIL "<<c.name<<": no mark is left at 8 s\n";++failures;}
    }
    std::cout<<(failures?"FAILED":"passed")<<"\n";
    return failures?1:0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
