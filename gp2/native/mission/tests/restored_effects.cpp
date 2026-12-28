// The puff at a launch, the Raptor's cannon flame and the shell casings (restored_effects.hpp) against the PAL original's
// own code: GAMEGYRO 801139c0, MAING 80064ec0 and 800651c4 were run on a private memory capture with the random
// numbers given here, and what they hand to the effect constructor (8005d9b0) is written out below.
// Arguments: a mission cache's steering.bin.
#include "restored_effects.hpp"
#include "game_clock.hpp"
#include "remaster_effects.hpp"
#include <cmath>
#include <iostream>
#include <memory>
using namespace woj::mission;
namespace {
int checks=0,failures=0;
void expect(bool good,const char* what) {++checks;if(!good){++failures;std::cout<<"FAILED: "<<what<<"\n";}}
// The cannon's fire: SHP 4957 and 4942, whose other animation starts at 4881.
bool fire_sprite(const MeshEffect& e) {return e.model==4957 || e.model==4942 || e.model==4881;}
bool at(const Vec3& v,double x,double y,double z) {return v.x==x && v.y==y && v.z==z;}
}
int main(int argc,char** argv) {
    if(argc<2){std::cerr<<"usage: restored-effects STEERING.bin\n";return 2;}
    const auto tables=load_steering_tables(argv[1]);
    using V=PlayerVehicle;using E=WeaponEffect;
    // --------------------------------------------------- which launches show the puff.
    for(const auto craft:{V::havoc,V::venom}) {
        for(int type:{1,3,5,9,10,11,12,15})expect(launch_puff_shown(craft,E::missile,type),"Havoc and Venom: every missile");
        expect(launch_puff_shown(craft,E::bomb,11) && launch_puff_shown(craft,E::bomb,12),"and every falling bomb");
        expect(launch_puff_shown(craft,E::epp,1) && !launch_puff_shown(craft,E::epp,0),"the BBQ-BOMB, not the EPP's ball");
        expect(!launch_puff_shown(craft,E::bullet,7) && !launch_puff_shown(craft,E::laser,10),"no cannon and no laser");
    }
    for(int type:{6,12,14,15})expect(launch_puff_shown(V::raptor,E::missile,type),"Raptor: its missiles");
    expect(!launch_puff_shown(V::raptor,E::missile,17) && !launch_puff_shown(V::raptor,E::epp,0),"but type 17, and no EPP");
    for(int type:{12,13,15,19})expect(launch_puff_shown(V::corsair,E::missile,type),"Corsair: every missile");
    expect(!launch_puff_shown(V::corsair,E::bomb,10),"not its mine");
    expect(!launch_puff_shown(V::rhino,E::missile,18),"Rhino: none");
    {
        std::vector<MeshEffect> list;RestoredEffects state;launch_puff(list,state,{1,2,3},5000);
        const auto& e=list.at(0);
        expect(list.size()==1 && e.model==4978 && e.duration==120 && e.start_scale==124 && e.end_scale==2 && at(e.origin,1,2,3) && e.start==5000,"puff: SHP 4978, 124 to 2 in 120 clocks");
        expect(e.velocity==std::array<int,3>{} && !e.gravity && !e.budgeted && e.weapon_fx==WeaponFx::launch && e.fx_serial==0x80000001u,"puff: still, outside the pool, with a serial of its own");
        update_mesh_effects(list,5119);expect(list.size()==1 && list[0].scale(119)==4,"puff: there at 119 clocks");
        update_mesh_effects(list,5120);expect(list.empty(),"puff: gone at 120");
    }
    // --------------------------------------------------- the casing.
    // The original's five draws come from a list there; here the state is set so that the port draws the same numbers.
    {
        const steering::Matrix pose={-376,0,16380,0,16384,0,-16380,0,-376};
        std::vector<MeshEffect> list;RestoredEffects state;
        // Its rows are orthogonal, and each speed lies in the original's range.
        for(unsigned n=0;n<200;++n) {
            const unsigned seed=state.random;unsigned s=seed;int r[5];for(int& v:r)v=steering::next_random(s);
            list.clear();shell_casings(list,state,V::havoc,{10,20,30},pose,{2133,-150,-14},tables,7000,false);
            const auto& e=list.at(0);const int across=350+r[0]%100,up=4*(15+r[1]%150);
            const std::array<int,3> v{2133+((-376*across)>>14),-150+up,-14+((16380*across)>>14)};
            if(n==0 || e.velocity!=v || list.size()!=1 || state.random!=s)expect(e.velocity==v && list.size()==1 && state.random==s,"casing: its velocity from two draws, five in all");
            if(e.basis!=steering::euler(tables,r[2]%12000,r[3]%12000,r[4]%12000))expect(false,"casing: its pose from three");
        }
        // The original's own results for its draws (1234, 20000, 777, 5555, 11999) and (32767, 0, 6000, 30000, 1).
        expect(steering::euler(tables,777,5555,11999)==steering::Matrix{7247,1037,-14658,7073,14078,4493,12878,-8316,5779},"casing: the original's pose");
        expect(steering::euler(tables,6000,30000%12000,1)==steering::Matrix{13748,7478,4847,-8912,11536,7478,0,-8912,13748},"casing: and another");
        expect(2133+((-376*(350+1234%100))>>14)==2124 && -150+4*(15+20000%150)==110 && -14+((16380*(350+1234%100))>>14)==369,"casing: the original's velocity");
        list.clear();shell_casings(list,state,V::venom,{10,20,30},pose,{0,0,0},tables,7000,false);
        auto e=list.at(0);const auto still=e.basis;const int rise=e.velocity[1];
        expect(e.model==4980 && e.duration==650 && e.scale(300)==256 && at(e.origin,10,20,30) && e.solid && e.use_basis && !e.budgeted && e.weapon_fx==WeaponFx::none,"casing: SHP 4980 whole, opaque, 650 clocks, outside the pool");
        e.advance(7294,&tables);expect(e.velocity[1]==rise-1029 && e.basis==still,"casing: falls 3.5 a clock and does not turn");
        update_mesh_effects(list,7649,&tables);expect(list.size()==1,"casing: there at 649 clocks");
        update_mesh_effects(list,7650,&tables);expect(list.empty(),"casing: gone at 650");
        list.clear();shell_casings(list,state,V::havoc,{0,0,0},pose,{0,0,0},tables,7000,true);expect(!list.at(0).gravity,"casing: no fall in space");
        list.clear();shell_casings(list,state,V::raptor,{0,0,0},pose,{0,0,0},tables,7000,false);shell_casings(list,state,V::corsair,{0,0,0},pose,{0,0,0},tables,7000,false);
        expect(list.empty(),"casing: none from the Raptor or the Corsair");
        const steering::Matrix turned={11585,0,-11585, 8192,11585,8192, 8192,-11585,8192};
        shell_casings(list,state,V::rhino,{1,2,3},turned,{100,200,300},tables,7000,false);
        expect(list.size()==2 && list[0].basis==list[1].basis && at(list[1].origin,1,2,3),"casing: the Rhino throws two in one pose");
        const auto& a=list.at(0).velocity;const auto& b=list.at(1).velocity;
        const int up=(a[1]-200)*16384/11585;   // this pose's side row has no height
        expect(std::abs(b[0]-(200-a[0]))<=1 && b[1]==a[1] && std::abs((a[2]-300)+(b[2]-300)-2*(8192*up/16384))<=4,"casing: the second to the left, with the original's sign in X");
    }
    // --------------------------------------------------- the Raptor's flame.
    {   // It hangs on the gun as drawn: HRC 3497's nodes 0x100d5, 0x100d7 and 0x100dd, the body standing 564 units under the mount.
        const steering::Matrix one={16384,0,0,0,16384,0,0,0,16384};
        const std::vector<HierarchyNode> nodes={{0x100d5,-1,one,{0,0,0}},{0x100d7,0,one,{0,0,0}},{0x100dd,1,one,{1114,1059,387}}};
        RaptorMotion walker;Vec3 place;steering::Matrix pose{};
        expect(raptor_gun(nodes,walker,tables,{1000,2000,3000},place,pose) && std::abs(place.x-2177)<=2 && std::abs(place.y-2495)<=2 && std::abs(place.z-3387)<=2 && std::abs(pose[8]-16384)<=2,
               "flame: at the standing Raptor's gun");
        walker.heading=16384;walker.leg_height=0;
        expect(raptor_gun(nodes,walker,tables,{0,0,0},place,pose) && std::abs(place.y-995)<=2 && std::abs(std::abs(pose[6])-16384)<=2 && std::abs(place.x*pose[6]/16384.-387)<=2,"flame: it turns with the body and rises when the legs are drawn in");
        walker.aim=2048;const auto before=place;
        expect(raptor_gun(nodes,walker,tables,{0,0,0},place,pose) && std::abs(place.y-before.y)>50 && std::abs(pose[7])>2000,"flame: it follows the gun's aim");
        expect(!raptor_gun({{0x100d5,-1,one,{0,0,0}}},walker,tables,{0,0,0},place,pose),"flame: no such node, the mount stays");
    }
    struct Packet {double x,y,z;int model,duration,end,start,rise;};
    const steering::Matrix gun={-376,0,16380,0,16384,0,-16380,0,-376};const Vec3 muzzle{6975675,4983,1998966};
    const struct {unsigned seed,end;std::vector<Packet> packets;} bursts[]={
        {1,267136070u,{{6975421,4983,1998960,4942,20,70,90,0},{6975048,4983,1998951,4957,20,60,78,0},{6974588,4983,1998941,4957,20,50,42,0},{6974176,4983,1998931,4942,20,40,60,0},
            {6973715,4983,1998921,4942,20,30,40,0},{6973462,4983,1998915,4957,20,20,21,0},{6973066,4983,1998906,4957,20,20,24,0},{6972646,4983,1998896,4942,20,20,15,0}}},
        {77,793666617u,{{6975369,4983,1998958,5012,500,70,65,200},{6974973,4983,1998949,4942,20,60,54,0},{6974664,4983,1998942,4942,20,50,37,0},{6974251,4983,1998933,4957,20,40,31,0},
            {6973767,4983,1998922,4942,20,30,30,0},{6973434,4983,1998914,4957,20,20,25,0},{6973022,4983,1998905,4942,20,20,22,0},{6972481,4983,1998892,4942,20,20,19,0}}},
        {4242,3522974393u,{{6975302,4983,1998957,4957,20,70,86,0},{6975002,4983,1998950,4957,20,60,74,0},{6974502,4983,1998939,4942,20,50,59,0},{6974153,4983,1998931,4957,20,40,36,0},
            {6973701,4983,1998920,4957,20,30,44,0},{6973321,4983,1998911,4957,20,20,35,0},{6972925,4983,1998902,4942,20,20,17,0},{6972528,4983,1998893,4957,20,20,11,0}}}};
    for(const auto& b:bursts) {
        std::vector<MeshEffect> list;RestoredEffects state;state.fired=true;state.random=b.seed;
        raptor_flame(list,state,muzzle,gun,false,9000);
        bool same=list.size()==b.packets.size() && state.random==b.end;
        for(std::size_t i=0;same && i<list.size();++i) {
            const auto& e=list[i];const auto& p=b.packets[i];const bool ball=p.model==4942;
            same=at(e.origin,p.x,p.y,p.z) && (e.model==p.model || (ball && e.model==4881)) && e.duration==p.duration && e.start_scale==p.start && e.end_scale==p.end &&
                e.velocity==std::array<int,3>{0,p.rise,0} && !e.budgeted;
            same=same && e.weapon_fx==WeaponFx::none && (p.model==5012 || e.alpha);   // none: the original's picture at every Effects level
        }
        expect(same,"flame: the original's eight sprites for these random numbers");
        update_mesh_effects(list,9019);expect(!list.empty(),"flame: there for its field");
        update_mesh_effects(list,9020);expect(std::none_of(list.begin(),list.end(),[](const MeshEffect& e){return fire_sprite(e);}),"flame: and gone on the next");
    }
    {
        const struct {unsigned seed,end;double x,z;int start;} smokes[]={{1,322699348u,6975278,1998956,60},{77,379683712u,6975426,1998960,60},{4242,959504077u,6974935,1998949,38}};
        for(const auto& s:smokes) {
            std::vector<MeshEffect> list;RestoredEffects state;state.burnt=true;state.last_fire=9000;state.random=s.seed;
            raptor_flame(list,state,muzzle,gun,false,9499);
            expect(list.size()==1 && at(list[0].origin,s.x,4983,s.z) && list[0].model==5012 && list[0].duration==200 && list[0].start_scale==s.start && list[0].end_scale==40 &&
                   list[0].velocity==std::array<int,3>{399,1500,9} && state.random==s.end,"smoke: the original's puff");
        }
        std::vector<MeshEffect> list;RestoredEffects state;state.burnt=true;state.last_fire=9000;
        raptor_flame(list,state,muzzle,gun,false,9500);expect(list.empty(),"smoke: none from 500 clocks after the shot");
        RestoredEffects fresh;raptor_flame(list,fresh,muzzle,gun,false,100);expect(list.empty(),"smoke: none before the first shot");
    }
    {
        // One shot every eighth field for a second, then none: a flame on the field after each shot and on no other.
        std::vector<MeshEffect> list;RestoredEffects state;unsigned lit=0,shots=0,clock=20000;bool placed=true;
        for(int field=0;field<100;++field) {
            clock+=20+unsigned(field%5!=0);update_mesh_effects(list,clock);
            const bool trigger=field<50,shot=trigger && field%8==0,due=state.fired;shots+=shot;
            raptor_flame(list,state,muzzle,gun,shot,clock);
            const bool fire=std::any_of(list.begin(),list.end(),[&](const MeshEffect& e){return fire_sprite(e) && e.start==clock;});
            lit+=fire;placed=placed && fire==due;
        }
        expect(shots==7 && lit==7 && placed,"flame: one lit field a shot, the one after it");
        expect(state.serial==0x80000000u,"flame: the original's own sprites take no serial from the launch puffs");
    }
    // --------------------------------------------------- the remastered forms.
    {
        using R=RemasterEffects;auto near=[](float a,float b){return std::fabs(a-b)<1e-4f;};
        auto l=R::launch_levels(1,100,1080);expect(l.cloud==1 && l.heart==1 && l.ignition==1 && near(l.size,1.12f),"puff: an enemy's levels when small, its cloud 1.12 times as wide");
        l=R::launch_levels(1,.25f*1080,1080);expect(near(l.cloud,1) && near(l.heart,.4f) && l.ignition==0 && near(l.size,1),"puff: from 24 % of the screen's height 1, .4 and 0, and the mesh's own size");
        l=R::launch_levels(1,.12f*1080,1080);expect(near(l.cloud,1) && near(l.heart,1) && near(l.ignition,1),"puff: whole up to 12 %");
        l=R::launch_levels(4,10,1080);expect(near(l.cloud,.5f) && near(l.heart,.25f) && near(l.ignition,.25f),"puff: four share their light");
        const double ahead[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        auto fx=[&](int level){auto e=std::make_unique<R>();e->configure(level,0);e->dry(ahead,756,1080);return e;};
        auto shot=[](std::uint32_t number,int type,double age,bool burning){R::LaunchShot s;s.number=number;s.type=type;s.age=age;s.burning=burning;s.world[2]=-9000;s.axis[2]=-1;s.launcher[2]=-40;return s;};
        for(int level:{1,2}) {
            auto e=fx(level);e->clock(1000);e->launch_shot(shot(1,11,20,false));expect(e->pieces().empty(),"back-blast: none before the engine burns");
            e->clock(1650);e->launch_shot(shot(1,11,670,true));auto list=e->pieces();
            bool cone=list.size()==12;
            for(const auto& q:list) {
                const float v[3]={q.vel[0],q.vel[1],q.vel[2]+20.f};const float speed=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);   // less half the craft's velocity
                cone=cone && speed>=7.999f && speed<=18.001f && v[2]/speed>=std::cos(.5f)-1e-3f && q.life>=300 && q.life<=550 && q.size==60 && q.heat==.95f && q.origin[2]==-9000;
            }
            expect(cone,"back-blast: twelve sparks in a half-radian cone behind an engine that lights late");
            e->clock(1670);e->launch_shot(shot(1,11,690,true));expect(e->pieces().size()==12,"back-blast: once a missile");
            e->clock(2210);expect(e->pieces().empty(),"back-blast: over in 550 ms");
            e->launch_shot(shot(3,9,20,true));bool small=e->pieces().size()==8;for(const auto& q:e->pieces())small=small && q.size==43 && q.life>=200 && q.life<=400;
            expect(small,"back-blast: eight smaller ones where the engine burns at once");
        }
        {auto e=fx(1);e->clock(1000);e->launch_shot(shot(2,11,700,true));expect(e->pieces().empty(),"back-blast: not from a missile first seen in flight");}
        {auto e=fx(1);e->set_inside(true);e->clock(1000);e->launch_shot(shot(2,6,20,true));expect(e->pieces().empty(),"back-blast: none seen from inside the craft");
         e->set_inside(false);e->clock(1020);e->launch_shot(shot(2,6,40,true));expect(e->pieces().empty(),"back-blast: nor later");}
        {
            auto e=fx(1);e->clock(1000);const double p[3]={0,0,-9000};for(int k=0;k<8;++k)e->launch_note(p);
            for(unsigned k=1;k<=8;++k)e->launch_shot(shot(k,9,20,true));
            expect(e->pieces().size()==16,"back-blast: eight together throw two each");
            e->clock(1300);for(unsigned k=9;k<=12;++k)e->launch_shot(shot(k,9,20,true));
            expect(e->stats().particles==24,"back-blast: at most 24 for a salvo");
        }
        {auto e=fx(0);e->clock(1000);e->launch_shot(shot(1,6,20,true));expect(e->stats().particles==0,"back-blast: none at Original");}
    }
    // --------------------------------------------------- the Havoc's and Venom's flash, glow and plumes (player_jets.hpp).
    {
        const std::array<int,3> gun={196,-706,3164};
        PlayerJets j;PlayerJets::Engine e;unsigned f=0;const auto clock=[&]{return pal_clock(f);};
        const auto field=[&](bool shot=false){++f;j.step(clock(),e,shot,gun);};
        for(int n=0;n<5;++n)field();
        expect(!j.flash && j.shown(clock()) && j.pod.at(clock()).root_half==0,"engines: no plume in the first 2,000 clocks");
        field(true);expect(!j.flash,"flash: not on the field of the shot");
        field();const int scale=j.flash_scale;expect(j.flash && scale>=512 && scale<632 && j.muzzle==gun && j.shot==1,"flash: on the next, 512 to 631, at the cannon's mount");
        field();expect(j.flash && j.flash_scale==scale,"flash: the same for two fields");
        field();expect(!j.flash,"flash: then gone");
        unsigned lit=0;for(int n=0;n<50;++n){field(n%5==0);lit+=j.flash>0;}expect(lit==20 && j.shot==11,"flash: two fields for each shot of the cannon");
        bool idle=true;for(int n=0;n<200;++n){field();for(int g:j.glow)idle=idle && g>=64 && g<80;}
        expect(idle,"glow: 64 to 79");
        const auto p=j.pod.at(clock());
        expect(p.root_half==1973*170/256.f && p.far>1400 && p.far<1440 && p.tip_half>1973*70/256.f && p.tip_half<1973*73/256.f,"plume: from 170 to about 71, its last sprite some 1,420 units out");
        expect(j.middle.at(clock()).root_half==0,"plume: the Havoc has two");
        expect(j.rotor>-16500 && j.rotor<-16300,"pods: straight down when hovering");
        e.drive=200;e.gear=1;for(int n=0;n<200;++n)field();
        expect(std::abs(j.rotor+3784)<16 && j.rotor_before==j.rotor,"pods: 21 degrees below straight back at full thrust");
        e.drive=-200;e.gear=2;field();expect(j.rotor<j.rotor_before,"pods: they swing, a sixteenth of the way a field");
        for(int n=0;n<200;++n)field();
        expect(std::abs(j.rotor+24570)<16,"pods: forward and down in reverse");
        e.boost=true;bool high=true;for(int n=0;n<20;++n){field();for(int g:j.glow)high=high && g>=128 && g<153;}
        expect(high && j.pod.at(clock()).root_half==1973*190/256.f && j.pod.at(clock()).far>1510,"glow and plume: larger after a double tap");
        e={};e.middle=e.rotor_known=true;e.rotor=-1234;for(int n=0;n<20;++n)field();
        const auto m=j.middle.at(clock());expect(m.root_half==1973*64/256.f && m.far>60 && m.far<70 && j.rotor==-1234,"middle plume: short while the Venom hovers, and its pods are the Venom's own");
        e.drive=200;for(int n=0;n<20;++n)field();
        expect(j.middle.at(clock()).root_half==1973*93/256.f && j.middle.at(clock()).far>1130,"middle plume: long under thrust");
        ++f;expect(j.shown(clock()),"engines: a field late is still shown");f+=3;expect(!j.shown(clock()),"engines: not in a movie");
    }
    std::cout<<(checks-failures)<<" of "<<checks<<" restored effects checks passed\n";
    return failures?1:0;
}
