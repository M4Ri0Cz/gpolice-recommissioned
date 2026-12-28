// woj-remaster-effects-check: the remastered sparks and embers fall in the
// city and not in space (docs/WEAPON-EFFECTS.md#space), with the same drag;
// and the craft engine jets' family, size unit, length and detail versions
// (docs/WEAPON-EFFECTS.md#engines, 21 December 2026); and the Corsair Plasma's
// recognition, halo, tail, pop, star and hot spot (#plasma, 23 December 2026);
// and the EPP's and the BBQ-BOMB's tags, ball, glows and hits, and what is added round the original's flames (#epp).
#include "../remaster_effects.hpp"
#include "../projectile_visual.hpp"
#include "../attached_effects.hpp"
#include "../fire_cards.hpp"
#include "../hit_parts.hpp"
#include "../../../../shared/weapon_cooling.hpp"
#include "../../../../shared/fire_art.h"
#include "../../../../shared/fx_card.h"
#include "weapon_fx_assets.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
using woj::mission::RemasterEffects;
namespace {
int failures=0,checks=0;
void expect(bool ok,const std::string& what) {++checks;if(!ok){++failures;std::cerr<<"FAIL: "<<what<<'\n';}}
}
int main() {
    const double origin[3]={1000,2000,3000};
    // A blast's ember and a cannon hit's spark, from spawn_explosion and spawn_impact.
    struct Case {const char* name;float vel[3],gravity,drag;} cases[]={
        {"ember",{2.f,1.5f,-1.f},2600*2.2e-6f,900},
        {"spark",{-3.f,4.f,2.f},3600*1.6e-5f,600},
        {"still",{0,0,0},.016f,2500}};
    for(const auto& c:cases) {
        for(double age:{0.,100.,500.,1500.}) {
            double city[3],space[3];float vc[3],vs[3];
            RemasterEffects::particle_path(origin,c.vel,c.gravity,c.drag,false,age,city,vc);
            RemasterEffects::particle_path(origin,c.vel,c.gravity,c.drag,true,age,space,vs);
            const std::string at=std::string(c.name)+" at "+std::to_string(int(age))+" ms";
            // Across: the same drag in both.
            expect(city[0]==space[0] && city[2]==space[2] && vc[0]==vs[0] && vc[2]==vs[2],at+": the same path across");
            // Up and down: drag alone in space, so it ends where its own speed carries it.
            const double decay=std::exp(-age/c.drag),coast=origin[1]+c.vel[1]*c.drag*(1-decay);
            expect(std::fabs(space[1]-coast)<1e-6*std::max(1.,std::fabs(coast)),at+": no fall in space");
            expect(std::fabs(vs[1]-c.vel[1]*decay)<1e-6,at+": its upward speed only decays in space");
            if(age>0)expect(city[1]<space[1] && vc[1]<vs[1],at+": it falls in the city");
            else expect(city[1]==space[1],at+": both start at the origin");
        }
    }
    // A still particle stays put in space and sinks in the city.
    double pos[3];float vel[3];
    RemasterEffects::particle_path(origin,cases[2].vel,cases[2].gravity,cases[2].drag,true,2000,pos,vel);
    expect(pos[0]==origin[0] && pos[1]==origin[1] && pos[2]==origin[2],"a still particle stays put in space");
    RemasterEffects::particle_path(origin,cases[2].vel,cases[2].gravity,cases[2].drag,false,2000,pos,vel);
    expect(pos[1]<origin[1]-1,"a still particle sinks in the city");
    // Engine jets: the family by halo SHP, with its palette and size unit R.
    struct Family {int shp,palette;float unit;} family[]={
        {5010,GP_FX_PALETTE_ENGINE_5010,4150},{5009,GP_FX_PALETTE_ENGINE_5009,4150},{5008,GP_FX_PALETTE_ENGINE_5008,4150},
        {5011,GP_FX_PALETTE_ENGINE_5011,4150},{5007,GP_FX_PALETTE_ENGINE_5011,4150},{4981,GP_FX_PALETTE_GLOW,2000},
        {4991,GP_FX_PALETTE_ENGINE_WBP,2000},{4993,GP_FX_PALETTE_ENGINE_WP,2000}};
    for(const auto& f:family) {
        int palette=-1;float unit=0;
        expect(RemasterEffects::engine_family(f.shp,&palette,&unit) && palette==f.palette && unit==f.unit,
               "SHP "+std::to_string(f.shp)+": its engine palette and size unit");
    }
    for(int shp:{4983,4982,4984,4987,4972,5006,0})expect(!RemasterEffects::engine_family(shp,nullptr,nullptr),
        "SHP "+std::to_string(shp)+" is not an engine halo");
    // The measured palettes (verdict 3): a near-white centre and the green, lavender, pale blue and amber rims.
    expect(gp_fx_palettes[GP_FX_PALETTE_ENGINE_5010][255][0]==252 && gp_fx_palettes[GP_FX_PALETTE_ENGINE_5010][255][2]==238,"5010's centre");
    expect(gp_fx_palettes[GP_FX_PALETTE_ENGINE_5008][204][2]==176 && gp_fx_palettes[GP_FX_PALETTE_ENGINE_5011][204][0]==202,"the rings at heat 0.8");
    // Its length: 1.4 U up to U 4,900, 0.9 from 11,400, a straight line between.
    expect(RemasterEffects::engine_length(1000)==1.4f && RemasterEffects::engine_length(4900)==1.4f,"k 1.4 for small nodes");
    expect(RemasterEffects::engine_length(11400)==.9f && RemasterEffects::engine_length(15400)==.9f,"k 0.9 for carriers");
    expect(std::fabs(RemasterEffects::engine_length(8150)-1.15f)<1e-4f,"k halfway");
    // Detail versions by the node's largest U on the screen, with 15 % hysteresis upwards.
    // Near from 9 % (verdict 7's ladder, rung 3, 21 December 2026; 4.5 % before).
    expect(RemasterEffects::engine_version(.1f,255)==0 && RemasterEffects::engine_version(.02f,255)==1 &&
           RemasterEffects::engine_version(.005f,255)==2 && RemasterEffects::engine_version(.002f,255)==3,"the versions by size");
    expect(RemasterEffects::engine_version(.1f,1)==1 && RemasterEffects::engine_version(.104f,1)==0,"near only at 1.15 times 9 %");
    expect(RemasterEffects::engine_version(.089f,0)==1,"middle again under 9 %");
    expect(RemasterEffects::engine_version(.003f,3)==3 && RemasterEffects::engine_version(.0033f,3)==2,"the halo until 1.15 times 0.28 %");
    // The plume (verdict 4): level 0.70 and heat^0.5 in the four dark-rimmed palettes, 0.85 and heat^1 elsewhere.
    for(int palette:{GP_FX_PALETTE_ENGINE_5010,GP_FX_PALETTE_ENGINE_5009,GP_FX_PALETTE_ENGINE_5008,GP_FX_PALETTE_ENGINE_5011}) {
        float level=0,gamma=0;RemasterEffects::engine_plume(palette,&level,&gamma);
        expect(level==.7f && gamma==.5f,"palette "+std::to_string(palette)+": the dark plume's level and heat power");
    }
    for(int palette:{GP_FX_PALETTE_GLOW,GP_FX_PALETTE_ENGINE_WBP,GP_FX_PALETTE_ENGINE_WP}) {
        float level=0,gamma=0;RemasterEffects::engine_plume(palette,&level,&gamma);
        expect(level==.85f && gamma==1.f,"palette "+std::to_string(palette)+": the plume as decided");
    }
    // The round glow by craft model (verdict 6): half its level for model 7234 (the grey craft of movie 8, whose nodes
    // lie inside its pods), its own level for every other model, 6830 and 5525 included. No model's jet is moved.
    expect(RemasterEffects::engine_pod_orb(7234)==.5f,"model 7234's round glow at half its level");
    for(int model:{0,5525,6830,6821,4094})expect(RemasterEffects::engine_pod_orb(model)==1.f,"model "+std::to_string(model)+": the round glow at its level");
    // Original draws nothing of this.
    RemasterEffects off;off.configure(0,0);
    expect(!off.engine_jet(5010,250,300,1),"Original: the halo is drawn");
    expect(!off.engine_jet(5009,250,300,1,7234),"Original: the halo is drawn for model 7234 too");
    // The Corsair Plasma. Its ball is known by the cannon, not by the shape alone.
    using namespace woj::mission;
    auto near=[](float a,float b,float by){return std::fabs(a-b)<=by;};
    for(bool player:{true,false})for(int type=0;type<=24;++type) {
        if(player && (type==17 || type==18))continue;
        const auto visual=cannon_visual(type,player);
        expect(visual.plasma==(type==11) && (visual.model==4903)==(type==11),"cannon "+std::to_string(type)+": plasma only for cannon 11");
    }
    expect(cannon_visual(11,true).scale==100,"the player's ball at scale 100");
    expect(!laser_visual(11,true).plasma && !laser_visual(11,false).plasma,"SHP 4903 from the laser table stays untagged");
    // Its halo: nothing at the launch, whole after 60 ms, breathing by 18 %, 1/sqrt(n), gone where large.
    expect(RemasterEffects::plasma_halo(0,0,1,10,1080)==0,"no halo at age 0");
    expect(near(RemasterEffects::plasma_halo(300,0,1,10,1080),4.2f,1e-3f),"the whole halo at 300 ms");
    expect(near(RemasterEffects::plasma_halo(30,0,1,10,1080),.5f*4.2f*(1+.18f*std::sin(6.2831853f*.1f)),1e-3f),"half of it at 30 ms");
    expect(near(RemasterEffects::plasma_halo(60,0,1,10,1080),4.2f*(1+.18f*std::sin(6.2831853f*.2f)),1e-3f),"all of it at 60 ms");
    expect(near(RemasterEffects::plasma_halo(300,1,1,10,1080),4.2f*(1+.18f*std::sin(2.4f)),1e-3f),"the next ball breathes 2.4 rad later");
    expect(near(RemasterEffects::plasma_halo(300,0,4,10,1080),2.1f,1e-3f),"four overlapping balls keep half each");
    expect(near(RemasterEffects::plasma_halo(300,0,1,.0499f*1080,1080),4.2f,1e-3f) && RemasterEffects::plasma_halo(300,0,1,.181f*1080,1080)==0,
           "the halo is whole under 5 % of the screen's height and gone at 18 %");
    // Its tail: 30 ms of flight, held to 2,600-11,000 units, and gone before the halo near the eye.
    expect(near(RemasterEffects::plasma_tail_length(152.65f),4579.5f,1) && near(RemasterEffects::plasma_tail_length(350),10500,1),"the tail at 153 and 350 units/ms");
    expect(RemasterEffects::plasma_tail_length(84)==2600 && RemasterEffects::plasma_tail_length(406)==11000,"the tail's limits");
    expect(RemasterEffects::plasma_tail_keep(.0499f*1080,1080)==1 && RemasterEffects::plasma_tail_keep(.181f*1080,1080)==0,"the tail is whole and gone with the halo");
    expect(near(RemasterEffects::plasma_tail_keep(.115f*1080,1080),.25f,1e-3f) && near(RemasterEffects::near_keep(.115f*1080,1080),.5f,1e-3f),
           "where half the halo is kept, a quarter of the tail is");
    // A hull hit's pop, gone at 160 ms; close to the eye it and the star's burst keep 0.3 of their light.
    constexpr float POP=.62f,POP_R=3900.f,STAR_WIDE=2.8f,STAR_BURST=.9f;
    float radius=0,level=0;
    expect(RemasterEffects::plasma_pop(0,&radius,&level) && near(radius,POP_R,.1f) && near(level,POP,1e-4f),"the pop starts whole");
    expect(RemasterEffects::plasma_pop(80,&radius,&level) && near(radius,.5f*POP_R,.1f) && near(level,.5f*POP,1e-4f),"half of it at 80 ms");
    expect(RemasterEffects::plasma_pop_keep(.0499f*1080,1080)==1 && near(RemasterEffects::plasma_pop_keep(.181f*1080,1080),.3f,1e-5f),"0.3 of it large on the screen");
    expect(!RemasterEffects::plasma_pop(160,&radius,&level) && !RemasterEffects::plasma_pop(-1,&radius,&level),"no pop from 160 ms");
    // The star keeps the engine's size: 925 units at scale 120, 77 at 10. Its burst is a pop round it,
    // wider than the ball, and its level falls in a straight line over the star's life.
    expect(near(RemasterEffects::plasma_star_radius(120),925,1) && near(RemasterEffects::plasma_star_radius(10),77,1),"the star's size");
    expect(near(RemasterEffects::plasma_star_burst(120,0,&level),STAR_WIDE*924.8f,1) && near(level,STAR_BURST,1e-4f),"the burst starts this much wider than the ball");
    expect(near(RemasterEffects::plasma_star_burst(65,.5f,&level),STAR_WIDE*501,1) && near(level,.5f*STAR_BURST,1e-4f),"half its level half way");
    RemasterEffects::plasma_star_burst(10,1,&level);expect(level==0,"and none at the end");
    // The spot cools as the square root of the life it has left.
    expect(near(RemasterEffects::plasma_spot_heat(.8f,0),.8f,1e-5f) && near(RemasterEffects::plasma_spot_heat(.8f,1000.f/2200),.5909f,1e-3f),"the spot's heat at 0 and 1.0 s");
    expect(RemasterEffects::plasma_spot_heat(.8f,1900.f/2200)<.3f && RemasterEffects::plasma_spot_heat(.8f,1)==0,"below 0.3 at 1.9 s and none at the end");
    // It comes up under the pop, over its first 160 ms.
    expect(RemasterEffects::plasma_spot_rise(0)==0 && near(RemasterEffects::plasma_spot_rise(40),.25f,1e-5f) && RemasterEffects::plasma_spot_rise(160)==1 &&
           RemasterEffects::plasma_spot_rise(2000)==1,"the spot rises over 160 ms and stays");
    // Hits: eight sparks each; one hot spot for each place, hotter by 0.04 a hit up to 0.92 and 40 % larger there.
    const float up[3]={0,1,0};const double beside[3]={1000,2000,4100},apart[3]={1000,2000,4300};
    RemasterEffects low;low.configure(1,0);
    low.plasma_hit(origin,up,nullptr,true,7);
    auto spots=low.plasma_spots();
    expect(spots.size()==1 && near(spots[0].heat,.8f,1e-5f) && near(spots[0].size,1300,.1f) && spots[0].until==2200 && spots[0].rise==0,"a hull hit leaves a spot for 2,200 ms");
    expect(low.stats().particles==9,"with eight sparks");
    low.plasma_hit(beside,up,nullptr,true,8);spots=low.plasma_spots();
    expect(spots.size()==1 && near(spots[0].heat,.84f,1e-5f) && low.stats().particles==17,"a hit within 1,200 units heats it and adds none");
    for(unsigned i=0;i<10;++i)low.plasma_hit(origin,up,nullptr,true,9+i);
    spots=low.plasma_spots();
    expect(spots.size()==1 && near(spots[0].heat,.92f,1e-5f) && near(spots[0].size,1820,.2f),"at most heat 0.92, 1,820 units");
    low.plasma_hit(apart,up,nullptr,true,30);
    expect(low.plasma_spots().size()==2,"a hit 1,300 units away has its own");
    const float drift[3]={5,0,0};
    RemasterEffects craft;craft.configure(1,0);craft.plasma_hit(origin,up,drift,false,7);
    expect(craft.plasma_spots().empty() && craft.stats().particles==8,"a craft hit leaves no spot");
    low.reset();expect(low.plasma_spots().empty(),"a reset forgets them");
    // Original draws none of it, and an untagged shape is never the plasma's.
    off.plasma_hit(origin,up,nullptr,true,7);
    expect(off.plasma_spots().empty() && off.stats().particles==0,"Original: nothing from a hit");
    const double world[3]={0,0,0};const float flying[3]={0,0,200};
    expect(!off.plasma_ball(4903,100,1,100,world,flying),"Original: the sprite is drawn");
    RemasterEffects other;other.configure(1,0);
    expect(!other.plasma_ball(4981,100,1,100,world,flying),"another shape is not the plasma's ball");
    MeshEffect puff;puff.model=5012;puff.duration=800;
    expect(!other.effect(puff,5012,true) && other.stats().particles==0,"an untagged puff (another weapon's) is left alone");
    // ------------------------------------------------ The EPP and the BBQ-BOMB.
    // Which of the original's shapes carry a tag is session.cpp's; here, what each tagged shape becomes.
    const unsigned EPP_VIOLET=GP_FX_PALETTES+3;   // remaster_effects.cpp's PALETTE_EPP
    const double ahead[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};   // the eye at the origin, looking along -z
    const float ppu=756,height=1080;
    using Energy=RemasterEffects;
    auto fx=[&](int level) {auto e=std::make_unique<Energy>();e->configure(level,0);e->dry(ahead,ppu,height);return e;};
    auto fly=[&](Energy& e,double now,double z,bool bbq,double age,int surface=-1,int pulse=-1) {
        e.clock(now);
        Energy::EnergyShot s;s.bbq=bbq;s.seed=bbq?Energy::energy_seed(5):77;s.age=age;s.world[2]=z;s.velocity[2]=bbq?-81.2f:-162.5f;s.surface_clock=surface;s.pulse_clock=pulse;
        return e.energy_ball(s);
    };
    auto drew=[](const Energy& e,int asset,unsigned layer,int palette=-1) {
        const Energy::Drawn* found=nullptr;
        for(const auto& d:e.drawn())if(d.asset==asset && d.layer==layer && (palette<0 || d.palette==palette))found=&d;
        return found;
    };
    auto count=[](const std::vector<Energy::Piece>& list,int kind,int palette=-1) {
        unsigned n=0;for(const auto& q:list)n+=q.kind==kind && (palette<0 || q.palette==palette);return n;
    };
    // An ordinary view of the ball: born red-gold, turned at its first glow, one throb every fourth birth.
    {
        auto e=fx(1);
        expect(fly(*e,1000,-60000,false,0),"the EPP's ball is drawn");
        const auto* body=drew(*e,GP_FX_ASSET_TRAIL_GLOW,0);
        expect(body && body->palette==GP_FX_PALETTE_GLOW && body->level==1.f && near(body->radius,2170,1),"its body red-gold, at the original's size");
        expect(drew(*e,GP_FX_ASSET_FLASH,0,GP_FX_PALETTE_GLOW) && drew(*e,GP_FX_ASSET_FLASH,2) && !drew(*e,GP_FX_ASSET_FLASH,1) && !drew(*e,GP_FX_ASSET_FLASH,3),
               "a bloom at its birth, without rays or star");
        expect(!drew(*e,GP_FX_ASSET_BOLT,4) && !drew(*e,GP_FX_ASSET_TRAIL_GLOW,1),"no heart and no skin at its birth");
        fly(*e,1050,-60000,false,50);
        expect(!drew(*e,GP_FX_ASSET_BOLT,4),"nor as its first glow appears");
        fly(*e,1100,-60000,false,100);
        const auto* heart=drew(*e,GP_FX_ASSET_BOLT,4);const auto* skin=drew(*e,GP_FX_ASSET_TRAIL_GLOW,1);
        expect(heart && unsigned(heart->palette)==EPP_VIOLET && near(heart->radius,986.5f,1) && heart->level>.9f,"50 clocks after it, a whole heart");
        expect(skin && unsigned(skin->palette)==EPP_VIOLET && near(skin->radius,4340.6f,1) && skin->level>1.5f,"and skin");
        expect(!drew(*e,GP_FX_ASSET_FLASH,0),"the bloom is over at 90");
        expect(e->lights()==0,"Low casts no light");
        expect(e->pieces().empty(),"no crackle in the first 120");
        fly(*e,1160,-60000,false,160);
        expect(count(e->pieces(),Energy::SPARK,GP_FX_PALETTE_GLOW_BLUE)==2 && count(e->pieces(),Energy::SPARK,int(EPP_VIOLET))==2,"four sparks at the birth at 150, half of them violet");
        fly(*e,1260,-60000,false,260);
        expect(!drew(*e,GP_FX_ASSET_FLASH,0) && count(e->pieces(),Energy::SPARK,GP_FX_PALETTE_GLOW_BLUE)==6,"at ten frames a second it is the same ball: no second bloom, no birth lost");
    }
    for(int k=1;k<=4;++k) {
        expect(Energy::epp_ball(200*k+1,1e6).throb>.65f && Energy::epp_ball(200*k+181,1e6).throb==0,"a throb at birth "+std::to_string(4*k));
        for(int j=1;j<4;++j)expect(Energy::epp_ball(200*k+50*j,1e6).throb<Energy::epp_ball(200*k+50*j-10,1e6).throb+1e-6f,"none at birth "+std::to_string(4*k+j));
    }
    expect(Energy::epp_ball(150,1e6).throb==0,"none before the fourth");
    // The ball filling the view: only the body. Inside it, the original.
    {
        auto e=fx(2);
        const double close=-1973.*ppu/(.18*height);
        fly(*e,1000,close,false,0);fly(*e,1210,close,false,210);
        expect(drew(*e,GP_FX_ASSET_TRAIL_GLOW,0) && e->drawn().size()==1,"the ball at 18 % of the screen's height is its body alone");
        expect(e->lights()==1,"Medium: one light travels with it");
        auto fire=fx(1);fly(*fire,1210,close,true,210);
        const auto* heart=drew(*fire,GP_FX_ASSET_LAUNCH_PUFF,1);
        expect(heart && near(heart->radius,887.9f,1) && heart->level>1.1f && !drew(*fire,GP_FX_ASSET_TRAIL_GLOW,1),"the BBQ-BOMB's there keeps its whole heart, without the halo");
        expect(!fly(*e,1220,-2500,false,220) && e->drawn().empty(),"with the eye inside it the original is drawn");
        fly(*e,1230,-60000,false,230);
        e->clock(1260);e->dry_end();
        expect(drew(*e,GP_FX_ASSET_BOLT,4) && !drew(*e,GP_FX_ASSET_TRAIL_GLOW,0),"gone, its heart and skin fade where it was");
        e->clock(1291);e->dry_end();
        expect(e->drawn().empty(),"for 60");
    }
    // The levels over time: the ball's light, the hit's and the burn's.
    expect(Energy::epp_ball_light(80)==0 && near(Energy::epp_ball_light(190),.8f,1e-4f) && Energy::epp_ball_light(300)==1.6f && Energy::epp_ball_light(900)==1.6f,
           "the ball's light comes up from 80 to 300");
    expect(near(Energy::epp_hit_light(0,0),.55f,1e-5f) && near(Energy::epp_hit_light(0,1),.28f,1e-5f) && Energy::epp_hit_light(336.5,0)<.14f && Energy::epp_hit_light(673,0)==0,
           "the hit's light is half as strong close by and gone with the haze");
    expect(near(Energy::epp_burn_heat(.8f,0,1800),.8f,1e-5f) && near(Energy::epp_burn_heat(.8f,900,1800),.28284f,1e-4f) && Energy::epp_burn_heat(.8f,1800,1800)==0,"the burn's heart cools fast at first, over 1,800");
    // The glows: a round ball and a halo, no star; no halo beside the ball.
    auto glow=[&](double z,int from,int to,int duration,bool thrown) {
        MeshEffect m;m.model=4983;m.origin={0,0,z};m.duration=duration;m.start_scale=from;m.end_scale=to;m.start=2000;m.weapon_fx=WeaponFx::epp;m.fx_serial=9;m.budgeted=thrown;return m;
    };
    {
        auto e=fx(1);
        fly(*e,2000,-60000,false,400);
        expect(e->effect(glow(-61500,128,96,300,false),4983,true) && drew(*e,GP_FX_ASSET_MOTE,0,GP_FX_PALETTE_GLOW_BLUE) && !drew(*e,GP_FX_ASSET_MOTE,2) &&
               !drew(*e,GP_FX_ASSET_MOTE,1),"a glow beside its ball: no halo, no star");
        e->effect(glow(-66000,128,96,300,false),4983,true);
        const auto* halo=drew(*e,GP_FX_ASSET_MOTE,2,GP_FX_PALETTE_GLOW_BLUE);
        expect(halo && near(halo->radius,1.75f*986.5f,1) && halo->level>.7f,"clear of it, a halo of 1.75 radii");
        expect(!e->effect(glow(-1100,128,96,300,false),4983,true),"the eye inside a glow: the original");
        for(int model:{5092,4978,4881,4942})expect(!e->effect(glow(-60000,384,204,300,false),model,true),"SHP "+std::to_string(model)+" stays the original's");
        auto plain=glow(-60000,128,96,300,false);plain.weapon_fx=WeaponFx::none;
        expect(!e->effect(plain,4983,true),"an untagged blue glow is left alone");
        // Thrown: it sheds a spark every 110.
        e->effect(glow(-60000,376,4,900,true),4983,true);
        e->clock(2230);e->effect(glow(-60000,376,4,900,true),4983,true);
        expect(count(e->pieces(),Energy::SPARK)==2,"a thrown glow sheds a spark every 110");
    }
    // The haze and the pulse lose a quarter where they are large on the screen.
    {
        auto e=fx(1);e->clock(2000);
        auto dome=[&](int model,double z) {
            auto m=glow(z,1356,1356,700,false);m.model=model;e->effect(m,model,true);const auto* d=drew(*e,GP_FX_ASSET_IMPACT_HAZE,0);return d?d->level:0.f;
        };
        expect(near(dome(4977,-400000),.85f,1e-3f) && near(dome(4974,-400000),1.f,1e-3f),"a hit's haze and pulse far away");
        expect(near(dome(4977,-20000),.6375f,1e-3f) && near(dome(4974,-20000),.75f,1e-3f),"and filling the view");
    }
    // A hit: sparks every time, one burn a place, nothing left two seconds after.
    auto contact=[](EnergyContact::Kind kind,double x,unsigned clock,std::uint32_t serial) {
        EnergyContact c;c.kind=kind;c.at={x,0,-60000};c.normal={0,0,1};c.clock=clock;c.serial=serial;return c;
    };
    auto strike=[&](Energy& e,const EnergyContact& c) {const double at[3]={c.at.x,c.at.y,c.at.z};const float n[3]={0,0,1};e.energy_contact(c,at,n);};
    auto hearts=[](const std::vector<Energy::Piece>& list) {unsigned n=0;for(const auto& q:list)n+=q.kind==Energy::HOT_SPOT && std::fabs(q.size-.07f*EPP_HAZE_HALF)<1;return n;};
    for(int level:{1,2}) {
        auto e=fx(level);e->clock(3000);
        strike(*e,contact(EnergyContact::wall,0,3000,1));strike(*e,contact(EnergyContact::wall,0,3000,1));
        auto list=e->pieces();
        expect(hearts(list)==1 && count(list,Energy::HOT_SPOT,int(EPP_VIOLET))==6 && count(list,Energy::AFTERGLOW)==1 && count(list,Energy::SPARK,GP_FX_PALETTE_GLOW_BLUE)==18 &&
               count(list,Energy::SPARK,int(EPP_VIOLET))==8,"a hit, taken once: a burn's heart with five spots round it, an afterglow, 18 blue and 8 violet sparks");
        bool uneven=true;double least=1e9,most=0;
        for(const auto& q:list)if(q.kind==Energy::HOT_SPOT && q.size<.065f*EPP_HAZE_HALF) {
            const double out=std::hypot(q.origin[0],q.origin[1])/EPP_HAZE_HALF;least=std::min(least,out);most=std::max(most,out);
            uneven=uneven && q.heat<=.45f && q.life<=1500 && std::fabs(q.origin[2]+60000)<1;
        }
        for(const auto& q:list)if(q.kind==Energy::AFTERGLOW)uneven=uneven && near(q.size,3135,1) && near(q.heat,.1063f,1e-5f);
        expect(uneven && near(float(least),.11f,1e-3f) && near(float(most),.2f,1e-3f),"the spots lie on the surface, .11 to .2 from the middle, cooler than the heart; the afterglow is small and dim");
        e->dry_end();
        expect(drew(*e,GP_FX_ASSET_FLASH,0,int(EPP_VIOLET)) && !drew(*e,GP_FX_ASSET_FLASH,1) && e->lights()==(level==2?1u:0u),"a pop; a light at Medium only");
        e->clock(3500);strike(*e,contact(EnergyContact::wall,3000,3500,2));
        list=e->pieces();unsigned burns=0;float heat=0,left=0;
        for(const auto& q:list)if(q.kind==Energy::HOT_SPOT && std::fabs(q.size-.07f*EPP_HAZE_HALF)<1){++burns;heat=q.heat;left=float(q.born+q.life-3500);}
        expect(burns==1 && near(heat,.9f,1e-4f) && near(left,1800,1) && count(list,Energy::HOT_SPOT)==6,"a second hit 3,000 units away reheats the heart, not the spots");
        expect(count(list,Energy::SPARK)>=26,"with sparks of its own");
        strike(*e,contact(EnergyContact::wall,6500,3500,3));
        expect(hearts(e->pieces())==2 && count(e->pieces(),Energy::HOT_SPOT)==12,"one 6,500 units away has its own");
        e->clock(5500);
        expect(e->pieces().empty(),"nothing is left two seconds after the last hit");
        e->clock(6000);strike(*e,contact(EnergyContact::craft,0,6000,4));e->dry_end();list=e->pieces();
        expect(list.size()==10 && count(list,Energy::SPARK,GP_FX_PALETTE_GLOW_BLUE)==10,"a craft: ten sparks and nothing on a surface");
        const auto* pop=drew(*e,GP_FX_ASSET_FLASH,0,int(EPP_VIOLET));
        expect(pop && near(pop->radius,2959.5f,1),"and a pop of 1.5 ball radii");
    }
    // A visible wall in front of the contact: the burn lies on it and the sparks and the pop start there.
    {
        auto e=fx(1);e->clock(3000);
        const double wall[3]={0,0,-59300};const float n[3]={0,0,1};e->energy_contact(contact(EnergyContact::wall,0,3000,1),wall,n);
        bool clear=true;for(const auto& q:e->pieces())clear=clear && q.origin[2]>=-59300;
        e->dry_end();const auto* pop=drew(*e,GP_FX_ASSET_FLASH,0);
        expect(clear && !e->pieces().empty() && pop && pop->world[2]>=-59300.5,"nothing of a hit starts behind the visible wall");
        // No wall, or one too far from the contact: sparks and a pop, and nothing that lies on it.
        auto air=fx(1);air->clock(3000);air->energy_contact(contact(EnergyContact::wall,0,3000,1),wall,n,false);
        const double far[3]={0,0,-58900};air->energy_contact(contact(EnergyContact::wall,0,3000,2),far,n);
        expect(count(air->pieces(),Energy::SPARK)==52 && air->pieces().size()==52,"without a surface near it a hit leaves no burn and no afterglow");
    }
    // The session's rule for the mark under a burn is the burn's own.
    {
        std::vector<EnergyContact> list;
        expect(epp_burn_new(list,{0,0,0},100),"a first hit lights a burn");
        EnergyContact c;c.burn=true;c.burn_until=1700;list.push_back(c);
        expect(!epp_burn_new(list,{3000,0,0},1600) && list[0].burn_until==3400 && !epp_burn_new(list,{0,0,0},3399) && epp_burn_new(list,{3200,0,0},3500),
               "a hit there keeps it alive, one 3,200 units away lights its own");
        expect(epp_burn_new(list,{0,0,0},5199),"and so does one after it is cold");
    }
    // The BBQ-BOMB: fire from the gun to the last flame.
    auto sheet=[&](int first,int from,int duration,unsigned cycles,unsigned start,std::uint32_t serial) {
        MeshEffect m;m.model=first;m.origin={0,0,-60000};m.duration=duration;m.start_scale=m.end_scale=from;m.start=start;m.cycles=cycles;m.weapon_fx=WeaponFx::bbq;m.fx_serial=serial;
        m.contact=m.blast_at={0,0,-60100};m.contact_normal={0,0,1};m.surface_blast=m.surface_found=true;m.fx_shot=5;return m;
    };
    {
        auto e=fx(2);bool fire=true;std::size_t lights=0;
        auto check=[&]{for(const auto& d:e->drawn())fire=fire && unsigned(d.palette)<EPP_VIOLET;for(const auto& q:e->pieces())fire=fire && q.palette==GP_FX_PALETTE_FIRE;lights=std::max(lights,e->lights());};
        fly(*e,10000,-60000,true,0);e->dry_end();check();
        fly(*e,10150,-60000,true,150);
        const auto shown=e->drawn().size();
        expect(!e->effect(sheet(3087,64,650,1,10100,40),3088,true) && e->drawn().size()==shown,"a puff stays the original's, and nothing is drawn before it");
        const auto* heart=drew(*e,GP_FX_ASSET_LAUNCH_PUFF,1);const float whole=heart?heart->radius:0;
        const auto* halo=drew(*e,GP_FX_ASSET_TRAIL_GLOW,1,GP_FX_PALETTE_GLOW);
        expect(near(whole,887.9f,1) && halo && near(halo->radius,5129.8f,1),"in flight: a fire heart and a halo");
        e->dry_end();check();
        const auto* kernel=drew(*e,GP_FX_ASSET_LAUNCH_PUFF,1);
        expect(kernel && near(kernel->radius,880,1) && near(kernel->level,1.2115f,1e-3f) && !drew(*e,GP_FX_ASSET_LAUNCH_PUFF,0),"a fire inside the puff, and no cloud");
        expect(!drew(*e,GP_FX_ASSET_BOLT,4) && count(e->pieces(),Energy::EMBER)==3,"it never turns; an ember every 48");
        // It sticks and burns on the wall.
        e->clock(10200);strike(*e,contact(EnergyContact::splash,0,10200,50));
        fly(*e,10200,-60000,true,200,200);
        expect(e->energy_surface_wanted(Energy::energy_seed(5),200),"its wall is looked for");
        const double under[3]={0,0,-60100};const float out[3]={0,0,1};e->energy_surface(Energy::energy_seed(5),200,under,out);
        expect(!e->energy_surface_wanted(Energy::energy_seed(5),200),"once");
        e->dry_end();check();
        expect(!drew(*e,GP_FX_ASSET_FIRECLOUD,0) && drew(*e,GP_FX_ASSET_FIRECLOUD,2) && drew(*e,GP_FX_ASSET_FIRECLOUD,5) && !drew(*e,GP_FX_ASSET_FIRECLOUD,1) &&
               !drew(*e,GP_FX_ASSET_FIRECLOUD,3) && !drew(*e,GP_FX_ASSET_FIRECLOUD,4),"the splash: fringe and tongues, no billows");
        expect(!drew(*e,GP_FX_ASSET_TRAIL_GLOW,1),"no halo while it clings");
        const auto quick=sheet(3067,192,900,3,10250,60);auto slow=sheet(3067,192,1950,3,10250,61);slow.fx_flame=1;
        fly(*e,10250,-59600,true,250,200);
        expect(e->energy_surface_wanted(Energy::energy_seed(5),200),"400 units further its wall is looked for again");
        fly(*e,10250,-60000,true,250,200);const auto before=count(e->pieces(),Energy::EMBER);
        const auto drawn=e->drawn().size();
        expect(!e->effect(quick,3067,true) && !e->effect(slow,3067,true) && e->drawn().size()==drawn,"its flames stay the original's");e->dry_end();check();
        const auto* aura=drew(*e,GP_FX_ASSET_TRAIL_GLOW,1,GP_FX_PALETTE_HAZE);
        expect(aura && near(aura->radius,5279.8f,1) && !drew(*e,GP_FX_ASSET_TRAIL_GLOW,0,GP_FX_PALETTE_FIRE),"a glow round each, no body of their own");
        expect(count(e->pieces(),Energy::HOT_SPOT)==0 && count(e->pieces(),Energy::EMBER)==before+8,"three embers and a drip each; nothing glows under a living flame");
        fly(*e,10710,-60000,true,710,200);const auto later=count(e->pieces(),Energy::EMBER);
        e->effect(quick,3067,true);e->effect(slow,3067,true);
        expect(count(e->pieces(),Energy::EMBER)==later+2,"and one more ember from each after 450");
        // The bed: `quick` is the bomb's first flame (a small spot for 1,200), `slow` its second (none).
        e->clock(11149);expect(count(e->pieces(),Energy::HOT_SPOT)==0,"no bed before the flame has ended");
        e->clock(11151);
        {
            unsigned beds=0;const auto list=e->pieces();
            for(const auto& q:list)if(q.kind==Energy::HOT_SPOT) {
                ++beds;fire=fire && q.palette==GP_FX_PALETTE_FIRE;
                expect(near(q.size,931.8f,1) && near(q.heat,.245f,1e-5f) && q.life==1200 && q.share==1.f && near(float(std::hypot(q.origin[0],q.origin[1])),1242.3f,1) && std::fabs(q.origin[2]+60100)<1,
                       "where it ended a small dim spot on its wall, moved aside");
            }
            expect(beds==1,"one for the pair");
            unsigned slow_embers=0;for(const auto& q:list)slow_embers+=q.kind==Energy::EMBER && q.born==11150 && q.life<=900 && q.life>=500;
            expect(slow_embers==1,"and one ember from it");
        }
        e->dry_end();expect(e->lights()==1,"Medium: the bed casts one light");
        e->clock(12349);expect(count(e->pieces(),Energy::HOT_SPOT)==1,"it glows for 1,200");
        e->clock(12350);e->dry_end();expect(count(e->pieces(),Energy::HOT_SPOT)==0 && e->lights()==0,"and no longer, nor does its light");
        expect(fire,"nothing of the BBQ-BOMB is drawn in an EPP palette");
        expect(lights>=1 && lights<=3,"and it casts three lights at most");
        // A damage pulse against the same moment without one: its heart, its flames' glow and its embers.
        auto moment=[&](int pulse,double age,int flames) {
            auto q=fx(1);fly(*q,20000,-60000,true,600,200);fly(*q,20000+age-600,-60000,true,age,200,pulse);
            for(int k=0;k<flames;++k)q->effect(sheet(3067,192,1950,3,unsigned(20000+age-610),70),3067,true);
            struct {float heart=0,aura=0;unsigned embers=0;} m;
            if(const auto* d=drew(*q,GP_FX_ASSET_LAUNCH_PUFF,1))m.heart=d->level;
            m.embers=count(q->pieces(),Energy::EMBER);q->dry_end();
            if(const auto* d=drew(*q,GP_FX_ASSET_TRAIL_GLOW,1,GP_FX_PALETTE_HAZE))m.aura=d->level;
            return m;
        };
        const auto calm=moment(-1,900,1),flare=moment(880,900,1),over=moment(749,900,1);
        expect(near(flare.heart,calm.heart*1.5f,1e-3f) && near(flare.aura,calm.aura*1.6f,1e-3f) && flare.embers==calm.embers+10,"a damage pulse flares the heart and the glow, with ten embers");
        expect(near(over.heart,calm.heart,1e-4f) && near(over.aura,calm.aura,1e-4f),"for 150");
        expect(near(moment(-1,900,4).aura,calm.aura*.25f,1e-4f),"four flames in one place keep a quarter of their glow each");
        // The embers of burning flames are the first left out.
        {
            auto q=fx(1);q->clock(10250);std::vector<MeshEffect> many;
            for(unsigned k=0;k<30;++k)many.push_back(sheet(3067,192,900,3,10250,100+k));
            for(const auto& f:many)q->effect(f,3067,true);
            expect(q->pieces().size()==120,"30 flames light");
            q->clock(10705);const auto left=q->pieces().size();
            for(const auto& f:many)q->effect(f,3067,true);
            expect(left>=110?q->pieces().size()==left:q->pieces().size()<=110,"with 110 pieces alive a bomb's flames throw no more");
        }
        // Of every six flames of a bomb the first, third and fourth leave a spot; those that stand together share one's heat.
        for(unsigned k=0;k<12;++k) {
            auto q=fx(1);q->clock(10250);auto flame=quick;flame.fx_flame=k;q->effect(flame,3067,true);q->clock(11200);
            float size=0;for(const auto& o:q->pieces())if(o.kind==Energy::HOT_SPOT)size=o.size;
            const float want=k%6==0?931.8f:k%6==2?1863.6f:k%6==3?1397.7f:0;
            expect(near(size,want,1),"the bed under flame "+std::to_string(k+1));
        }
        for(int apart=0;apart<2;++apart) {
            auto q=fx(1);q->clock(10250);auto one=quick,two=quick;two.fx_serial=62;two.blast_at={apart?1900.:1800.,0,-60100};two.origin={apart?1900.:1800.,0,-60000};
            q->effect(one,3067,true);q->effect(two,3067,true);q->clock(11200);
            unsigned beds=0;bool shared=true;for(const auto& o:q->pieces())if(o.kind==Energy::HOT_SPOT){++beds;shared=shared && o.share==(apart?1.f:.5f);}
            expect(beds==2 && shared,apart?"two spots 1,900 units apart keep their heat":"two within 1,863 units keep half each");
        }
        // No bed where there is no surface, or none near the flame.
        for(int place=0;place<2;++place) {
            auto q=fx(1);q->clock(10250);auto flame=quick;if(place)flame.blast_at={0,0,-58400};else flame.surface_found=false;
            q->effect(flame,3067,true);const bool four=count(q->pieces(),Energy::EMBER)==4;q->clock(11200);
            expect(four && count(q->pieces(),Energy::HOT_SPOT)==0,place?"no bed on a wall 1,600 units away":"no bed without a wall");
        }
        // On the street and in space nothing drips.
        for(int place=0;place<2;++place) {
            auto q=fx(1);q->set_space(place==1);q->clock(10250);auto flame=quick;if(!place)flame.contact_normal={0,1,0};
            q->effect(flame,3067,true);expect(count(q->pieces(),Energy::EMBER)==3,place?"no drip in space":"no drip on the street");
        }
    }
    // The tags of the original's builders, and Original.
    {
        auto e=fx(0);e->clock(1000);
        expect(!fly(*e,1000,-60000,false,100) && !e->effect(glow(-60000,128,96,300,false),4983,true) && !e->effect(sheet(3067,192,900,3,1000,1),3067,true),"Original: every shape is the engine's");
        strike(*e,contact(EnergyContact::wall,0,1000,1));e->dry_end();
        expect(!e->energy_contact_new(contact(EnergyContact::wall,0,1000,2)) && e->pieces().empty() && e->drawn().empty(),"Original: nothing from a hit");
    }
    // Batch 2 (23 December 2026): the four palettes, by what an exhaust, a ping and a crown draw in.
    constexpr int ROSE=GP_FX_PALETTES+5,WHITE=GP_FX_PALETTES+6,SONIC=GP_FX_PALETTES+7,CROWN=GP_FX_PALETTES+8,COLD=GP_FX_PALETTES+9;
    auto stop=[](unsigned palette,float at,int r,int g,int b) {
        Energy e;e.configure(1,0);e.clock(1);std::uint8_t c[3];e.palette_colour(palette,at,c);
        return std::abs(c[0]-r)<=2 && std::abs(c[1]-g)<=2 && std::abs(c[2]-b)<=2;
    };
    expect(stop(ROSE,.44f,92,39,57) && stop(ROSE,.69f,207,125,144) && stop(ROSE,1,255,236,250) && stop(ROSE,0,0,0,0),"exhaust_rose has SHP 4905's stops");
    expect(stop(WHITE,.31f,44,44,44) && stop(WHITE,.69f,150,150,150) && stop(WHITE,1,200,200,200),"exhaust_white has SHP 4906's stops");
    expect(stop(SONIC,.81f,96,190,226) && stop(SONIC,.44f,22,72,128) && stop(SONIC,1,225,240,250),"sonic has SHP 4902's stops");
    expect(stop(CROWN,1,232,216,156) && stop(CROWN,.56f,150,120,60) && stop(CROWN,.31f,86,62,24),"crown has SHP 5092's stops");
    // The police lamps' lights: medium only, one a craft, four at most, the first to go.
    {
        auto rgb=[](bool red,float part,int out[3]){float c[3];Energy::beacon_colour(red,part,c);for(int k=0;k<3;++k)out[k]=int(std::lround(c[k]*255));};
        int c[3];rgb(true,.14f,c);expect(!c[0] && !c[1] && !c[2],"beacon: dark under 0.15 of the lamp");
        rgb(true,1,c);expect(c[0]==367 && c[1]==117 && c[2]==51,"beacon: red at level 2.2");
        rgb(false,.5f,c);expect(c[0]==103 && c[1]==103 && c[2]==191,"beacon: blue at half its scale");
        expect(Energy::beacon_far(90000)==1 && Energy::beacon_far(105000)==.5f && Energy::beacon_far(120000)==0,"beacon: gone at 120,000 units");
        const auto lamp=woj::mission::craft_glow(212u<<16|1u<<5|8u,1);
        expect(lamp.model==4983 && lamp.maximum==212 && lamp.blank_start==0 && woj::mission::craft_glow((65536u-212u)<<16|8u,0).blank_start==400,"beacon: the descriptor's lamps");
        const float up[3]={0,1,0};
        for(int level=0;level<3;++level) {
            auto e=fx(level);const double at[2][3]={{-800,0,-30000},{800,0,-30000}};
            e->beacon_note(7,0,4981,159,212,1000,0,at[0],up);e->beacon_note(7,1,4983,159,212,1000,0,at[1],up);
            e->clock(1000);e->beacon_lights();const auto l=e->light_list();
            if(level<2){expect(l.empty(),"beacon: no light at "+std::to_string(level));continue;}
            expect(l.size()==1 && l[0].lamp && std::fabs(l[0].world[0])<2 && std::fabs(l[0].world[1]-817)<2 && std::fabs(l[0].world[2]+30000)<2 && std::fabs(l[0].radius-13071)<4 &&
                   std::fabs(l[0].rgb[0]/l[0].rgb[2]-261.f/197)<.001f,"beacon: one light in the colour of both lamps, 817 above their middle, reaching 13,071");
            for(int craft=0;craft<20;++craft){const double far[3]={craft*300.,0,-20000.-craft*1000.};e->beacon_note(craft,0,4981,200,212,1020,0,far,up);}
            e->clock(1020);e->beacon_lights();const auto many=e->light_list();
            expect(many.size()==4 && many[0].world[2]>-20001 && many[3].world[2]>-23001 && std::fabs(many[1].world[0]-300)<1,"beacon: four craft at most, the nearest");
            for(int craft=0;craft<20;++craft)for(int side=0;side<2;++side){const double far[3]={craft*300.+side*900.,0,-20000.-craft*1000.};e->beacon_note(craft,side,side?4983:4981,200,212,1040,0,far,up);}
            e->clock(1040);e->beacon_lights();expect(e->light_list().size()==4,"beacon: four lights at most, whatever the lamps");
            const double away[2][3]={{-800,0,-80000},{800,0,-80000}};auto w=fx(2);w->beacon_note(1,0,4981,159,212,1000,0,away[0],up);w->beacon_note(1,1,4983,159,212,1000,0,away[1],up);
            w->clock(1000);w->beacon_lights();const auto far_=w->light_list();
            expect(far_.size()==1 && std::fabs(far_[0].rgb[0]-2.2f*.75f*261/255)<.01f && std::fabs(far_[0].rgb[2]-2.2f*.75f*197/255)<.01f,"beacon: whole where the lamps are small on the screen, both lamps' light added");
            // Between fields the scale runs from the last field's to this one's.
            const double off[3]={0,0,-80000};auto q=fx(2);q->beacon_note(1,0,4981,100,200,2000,0,off,up);q->clock(2000);q->beacon_lights();
            q->beacon_note(1,0,4981,200,200,2020,.5f,off,up);q->clock(2020);q->beacon_lights();
            expect(q->light_list().size()==1 && std::fabs(q->light_list()[0].rgb[0]-2.2f*.75f*167/255)<.01f,"beacon: smooth between fields");
        }
    }
    // Exhausts: the table's sizes whatever the sprite's scale, the thread's start, the Helix's one light.
    {
        const float speed[3]={0,0,-91};
        auto run=[&](Energy& e,double now,int type,int scale,double z,unsigned n=1) {
            e.clock(now);
            for(unsigned k=0;k<n;++k){const double at[3]={2000.*k,0,z};e.exhaust(type,500,k,scale,at,speed);}
            e.dry_end();
        };
        for(int type:{6,13,16,17,18}) {
            auto e=fx(1);run(*e,1000,type,300,-400000);
            expect(Energy::exhaust_spec(type) && e->drawn().empty(),"exhaust "+std::to_string(type)+": no halo round its star");
        }
        for(int type:{1,3,9,10,11,12,14,15,19})expect(!Energy::exhaust_spec(type),"missile "+std::to_string(type)+" has no exhaust wake");
        auto o=fx(0);run(*o,1000,6,128,-60000);expect(o->drawn().empty() && o->pieces().empty(),"exhaust: nothing at Original");
        auto e=fx(1);bool early=false;double z=-60000;
        for(double now=1000;now<1240;now+=20,z-=1820){run(*e,now,6,128,z);early=early || drew(*e,-1,0) || std::any_of(e->drawn().begin(),e->drawn().end(),[](const auto& d){return d.asset==-1;});}
        expect(!early,"exhaust: no thread for 250 ms");
        for(double now=1240;now<=1700;now+=20,z-=1820)run(*e,now,6,128,z);
        const auto thread=std::find_if(e->drawn().begin(),e->drawn().end(),[](const auto& d){return d.asset==-1;});
        expect(thread!=e->drawn().end() && thread->layer>=5 && thread->layer<=8,"exhaust: then a point every 70 ms");
        expect(count(e->pieces(),Energy::SPARK)>=2 && count(e->pieces(),Energy::SPARK)<=5,"exhaust: a HKR's spark every 140 ms");
        e->clock(1720);e->dry_end();expect(std::any_of(e->drawn().begin(),e->drawn().end(),[](const auto& d){return d.asset==-1;}),"exhaust: the thread stays when the star is gone");
        e->clock(3200);e->dry_end();expect(e->drawn().empty(),"exhaust: for its life");
        // Seen along its path a thread is gone, from the side whole; a small, far star's cools.
        expect(Energy::exhaust_fade(.05f)==0 && Energy::exhaust_fade(.08f)==0 && std::fabs(Energy::exhaust_fade(.19f)-.5f)<1e-3f && Energy::exhaust_fade(.31f)==1,"exhaust: the fade along the line of sight");
        expect(Energy::exhaust_far(.2f)==1 && std::fabs(Energy::exhaust_far(.04175f)-.5f)<1e-3f && Energy::exhaust_far(0)==0,"exhaust: the far factor");
        for(const bool aside:{false,true}) {
            const float away[3]={aside?-91.f:0.f,0,aside?0.f:-91.f};auto t=fx(1);
            for(double now=1000,k=0;now<=1700;now+=20,k+=1820){const double at[3]={aside?30000-k:0,0,aside?-90000:-30000-k};t->clock(now);t->exhaust(18,500,1,600,at,away);t->dry_end();}
            const auto line=std::find_if(t->drawn().begin(),t->drawn().end(),[](const auto& d){return d.asset==-1;});
            expect(line!=t->drawn().end() && (aside?std::fabs(line->level-(.5877f+.4123f*Energy::exhaust_far(ppu*4141.f*600/256/std::hypot(30000-1820*35.f,90000.f)/height))*.5f)<.01f:line->level==0),aside?"exhaust: a thread seen from the side is whole":"exhaust: a thread seen along its path is not drawn");
        }
        auto h=fx(2);run(*h,1000,13,600,-400000,3);run(*h,1500,13,600,-445500,3);
        expect(h->light_list().size()==1 && std::fabs(h->light_list()[0].world[0]-2000)<1 && h->light_list()[0].radius==24000 && h->light_list()[0].rgb[0]<=1.7f*207/255+.001f,
               "exhaust: the Helix's three have one light, at their mean");
        auto six=fx(2);run(*six,1000,6,128,-400000,6);run(*six,1500,6,128,-445500,6);
        bool under=!six->light_list().empty();for(const auto& l:six->light_list())under=under && l.rgb[0]<=1.7f*207/255+.001f;
        expect(under,"exhaust: six HKR never light above 1.7");
    }
    // The ring: the pull, and that the picture stays where it is.
    {
        expect(std::fabs(Energy::ring_pull(48900,40000)-.65)<1e-6 && std::fabs(Energy::ring_pull(10000,83000)-.8795)<5e-4,"ring: the pull at two distances");
        const double k=Energy::ring_pull(20000,60000),p[3]={5000,-3000,-52000};
        expect(std::fabs(p[0]*k/(p[2]*k)-p[0]/p[2])<1e-12 && std::fabs(p[1]*k/(p[2]*k)-p[1]/p[2])<1e-12,"ring: the same place on the screen");
        MeshEffect r;r.model=4902;r.origin={0,0,-60000};r.duration=750;r.start_scale=16;r.end_scale=7500;r.start=1000;r.weapon_fx=WeaponFx::explosive;r.fx_serial=9;r.hit_type=r.missile=12;
        for(int level=0;level<3;++level) {
            auto e=fx(level);e->clock(1104);const double a=e->ring(r,4902),b=e->ring(r,4902);
            expect(level?a<1 && a==b:a==1 && b==1,"ring: pulled at Low and Medium only");expect(e->light_list().size()==(level==2?1u:0u),"ring: one light for both copies at Medium");
            if(level==2){
                const auto& l=e->light_list()[0];const float left=1-100.f/250;
                expect(l.radius==6000 && l.rgb[2]>l.rgb[1] && l.rgb[1]>l.rgb[0] && l.rgb[2]<=.8f*left*left*235/255+1e-4f && l.rgb[2]>.2f*left*left,"ring: a small blue light that falls over a quarter of a second");
                auto young=fx(2);young->clock(1010);young->ring(r,4902);expect(young->light_list().size()==1 && young->light_list()[0].radius==1500,"ring: its light reaches 1,500 units at the least");
                auto late=fx(2);late->clock(1261);late->ring(r,4902);expect(late->light_list().empty(),"ring: no light after 250 ms");
            }
        }
        auto e=fx(1);e->clock(1100);r.missile=15;expect(e->ring(r,4902)==1,"ring: only missile 12's");
        r.missile=12;r.hit_type=0;auto b=fx(2);b->clock(1100);expect(b->ring(r,4902)<1 && b->light_list().size()==1,"ring: a BBQ-ROCKET's is the same, with its light");
    }
    // The Sonic's small hits.
    {
        MeshEffect g;g.model=4978;g.origin={0,0,-90000};g.duration=800;g.delay=100;g.start_scale=1100;g.end_scale=4;g.start=1000;g.weapon_fx=WeaponFx::explosive;g.fx_serial=21;g.hit_type=15;g.contact_normal={0,0,1};
        auto smoke=g;smoke.model=4942;smoke.fx_serial=22;
        auto e=fx(2);e->clock(1100);expect(e->effect(g,4978,true) && e->effect(smoke,4942,true) && drew(*e,Energy::DRAWN_FIRE,FIRE_EXPLA) && e->pieces().empty(),"ping: in place of the puff, its fire a card that throws nothing");e->dry_end();
        const auto* cold=drew(*e,GP_FX_ASSET_MOTE,0,COLD);
        expect(cold && near(cold->radius,12775,2) && cold->level==1,"ping: a cold glow of the original's size, whole");
        expect(drew(*e,GP_FX_ASSET_FLASH,0,SONIC) && drew(*e,GP_FX_ASSET_SHOCK,0,SONIC) && !drew(*e,GP_FX_ASSET_LAUNCH_PUFF,0) && !drew(*e,GP_FX_ASSET_MOTE,2),"ping: a pop and a wave on the surface");
        expect(e->light_list().size()==1 && e->light_list()[0].rgb[2]>e->light_list()[0].rgb[0] && e->pieces().empty(),"ping: a cold light, no sparks and no embers");
        const float whole=drew(*e,GP_FX_ASSET_FLASH,0)->level;
        // Close by, all of it stays; only the pop is held to 9 % of the screen's height.
        {auto by=fx(1);auto close=g;close.origin.z=-20000;by->clock(1100);by->effect(close,4978,true);by->dry_end();const auto* pop=drew(*by,GP_FX_ASSET_FLASH,0);
         expect(pop && near(pop->radius,.09f*height*20000/ppu,2) && pop->level==whole && drew(*by,GP_FX_ASSET_MOTE,0,COLD)->level==1 && drew(*by,GP_FX_ASSET_SHOCK,0),"ping: near the eye the glow and the wave stay whole, the pop small");}
        auto rays=g;rays.model=5092;rays.start_scale=384;rays.duration=300;rays.fx_serial=24;
        expect(!e->effect(rays,5092,true) && e->cold_rays(rays,5092) && !e->cold_rays(g,4978),"ping: its rays are cold");
        rays.hit_type=10;expect(!e->effect(rays,5092,true) && !e->cold_rays(rays,5092),"ping: another missile's rays keep their colours");
        rays.hit_type=0;expect(!e->effect(rays,5092,true) && !e->cold_rays(rays,5092),"ping: and a BBQ-ROCKET's");rays.hit_type=15;
        auto off=fx(0);expect(!off->effect(rays,5092,true) && !off->cold_rays(rays,5092),"ping: and Original's");
        e->clock(1300);e->effect(g,4978,true);e->dry_end();expect(!drew(*e,GP_FX_ASSET_FLASH,0) && drew(*e,GP_FX_ASSET_SHOCK,0),"ping: the pop is over in 140 ms");
        auto second=g;second.fx_serial=23;second.start=1200;e->clock(1310);e->effect(g,4978,true);e->effect(second,4978,true);e->dry_end();
        expect(drew(*e,GP_FX_ASSET_FLASH,0) && std::fabs(drew(*e,GP_FX_ASSET_FLASH,0)->level/(whole*(1-10.f/140))-.7f)<.01f,"ping: a second near it keeps 0.7");
        e->clock(1530);e->effect(g,4978,true);e->dry_end();expect(e->drawn().size()==1 && drew(*e,GP_FX_ASSET_MOTE,0,COLD),"ping: over in 420 ms, the glow stays for the original's 800");
        g.contact_normal={};g.fx_serial=31;auto craft=fx(1);craft->clock(1110);craft->effect(g,4978,true);craft->dry_end();
        expect(drew(*craft,GP_FX_ASSET_MOTE,2,SONIC) && !drew(*craft,GP_FX_ASSET_SHOCK,0),"ping: a throb where there is no surface");
        auto o=fx(0);o->clock(1110);expect(!o->effect(g,4978,true),"ping: Original draws its own");
    }
    // The spherical wave (wave_shells.hpp, docs/WEAPON-EFFECTS.md#wave): one shell's corners and triangles, eye space.
    {
        namespace w=woj::mission::wave_shells;
        auto shell=[](bool dome,int number,int version,double progress,double z=-60000) {
            w::Shell s;s.dome=dome;s.number=number;s.version=version;s.progress=progress;s.scale=5;
            s.placed[0]=s.placed[5]=s.placed[10]=s.placed[15]=1;s.placed[14]=z;
            const float colours[3][3]={{70,70,70},{110,80,15},{200,120,50}};for(int c=0;c<3;++c)s.colour[c]=colours[number][c];
            s.view[0]=s.view[2]=1.5f;s.near=32;return s;};
        std::vector<w::Vertex> v;std::vector<std::uint16_t> i;
        const unsigned triangles[2][3]={{592,240,128},{264,136,64}},corners[2][3]={{504,232,144},{240,144,80}};
        for(int dome=0;dome<2;++dome)for(int version=0;version<3;++version) {
            v.clear();i.clear();const auto n=w::build(shell(dome,0,version,.1),v,i);
            expect(n.made==triangles[dome][version] && n.sent<=n.made && i.size()==n.sent*3 && v.size()==corners[dome][version] && n.strips==8,
                   std::string("wave: the ")+(dome?"dome's":"sphere's")+" version "+std::to_string(version));
            // Only the side turned outwards: the middle of every triangle that is sent faces the eye.
            bool outward=true;for(std::size_t k=0;outward && k<i.size();k+=3){double q[3]{};for(int c=0;c<3;++c){const auto& p=v[i[k+std::size_t(c)]];q[0]+=p.x/3.;q[1]+=p.y/3.;q[2]+=p.z/3.;}outward=q[0]*q[0]+q[1]*q[1]+(q[2]+60000)*q[2]<0;}
            expect(outward && (dome || n.sent<=n.made/2),"wave: only its outward side");
        }
        expect(w::version(.28f,9)==0 && w::version(.279f,9)==1 && w::version(.055f,9)==1 && w::version(.054f,9)==2 && w::version(0,1.49f)==0,"wave: the versions by size, near where the eye is close");
        expect(near(w::last_radius(false),2805*1700/256.f,1) && near(w::last_radius(true),2805*1360/256.f,1),"wave: the last radii");
        // A street under a Harbinger's shell: nothing of it lies below, what is cut there is black.
        auto cut=shell(false,1,0,.5);cut.surface=true;cut.normal[1]=1;cut.point[1]=-1000;
        v.clear();i.clear();const auto through=w::build(cut,v,i);bool above=true,black=true;unsigned at=0;
        for(auto k:i){above=above && v[k].y>=-1000.1f;if(v[k].y<-999.9f){++at;black=black && !(v[k].rgb[0]|v[k].rgb[1]|v[k].rgb[2]);}}
        expect(through.sent && above && at && black,"wave: cut at the surface, black there");
        cut.point[1]=20000;v.clear();i.clear();const auto under=w::build(cut,v,i);expect(!under.sent && v.empty() && i.empty(),"wave: a shell wholly behind the surface is left out");
        // The dome is dark at its foot; its orange shell turns the other way and is mirrored.
        v.clear();i.clear();w::build(shell(true,1,0,.1),v,i);bool foot=true;for(const auto& p:v)if(p.z<=-60000.f)foot=foot && !(p.rgb[0]|p.rgb[1]|p.rgb[2]);expect(foot,"wave: the dome is black at its foot");
        std::vector<w::Vertex> a,b;std::vector<std::uint16_t> other;auto one=shell(true,2,0,.1);w::build(one,a,other);one.dome=false;one.number=0;w::build(one,b,other);
        v.clear();i.clear();w::build(shell(true,0,0,.1),v,i);bool mirrored=v.size()==a.size();for(std::size_t k=0;mirrored && k<v.size();++k)mirrored=near(v[k].x,-a[k].x,.01f) && v[k].y==a[k].y && near(a[k].u,v[k].u+.5f,1e-5f) && a[k].v==v[k].v;
        expect(mirrored,"wave: the Mortar's orange shell is mirrored");
        // Two times over: at double the light where that fits, else the triangles twice.
        auto twice=shell(false,2,0,.1);twice.twice=true;v.clear();i.clear();const auto early=w::build(twice,v,i);twice.progress=.9;v.clear();i.clear();const auto late=w::build(twice,v,i);
        twice.twice=false;a.clear();other.clear();const auto once=w::build(twice,a,other);bool doubled=v.size()==a.size();for(std::size_t k=0;doubled && k<v.size();++k)doubled=std::abs(int(v[k].rgb[0])-2*int(a[k].rgb[0]))<=1;
        // Twice the light lifts a few corners from black by rounding, so late may send a few triangles more, never both passes.
        expect(early.again && early.sent==2*early.again && !late.again && late.sent>=once.sent && late.sent<=early.again*11/10 && doubled,"wave: the second orange shell");
        // Seen from inside there is nothing of it, as of the original's; from the side the strips turned away are not worked out.
        bool none=true;for(int dome=0;dome<2;++dome)for(double z:{-100.,-3000.,-13000.}){v.clear();i.clear();const auto n=w::build(shell(dome,0,0,.5,z),v,i);none=none && !n.made && v.empty() && i.empty();}
        expect(none,"wave: nothing from inside");
        auto side=shell(false,0,0,.1);side.placed[5]=side.placed[10]=0;side.placed[6]=1;side.placed[9]=-1;v.clear();i.clear();const auto turned=w::build(side,v,i);
        expect(turned.sent && turned.strips<8 && turned.made==74*turned.strips && turned.sent<592/2+60,"wave: strips turned away are left out");
        // The Mortar's strands draw back from the top of the dome late in its life, each strip's by its own amount; the Harbinger's do not.
        auto highest=[&](bool dome,double t){v.clear();i.clear();w::build(shell(dome,0,0,t),v,i);float most=0;for(const auto& p:v)most=std::max(most,p.v);return most;};
        expect(near(highest(true,.1),174/180.f,1e-3f) && highest(true,.95)>1.06f && highest(true,.95)<1.084f && near(highest(false,.1),highest(false,.95),1e-6f),"wave: the dome's strands draw back");
        // Where the surface is looked for all round a hit: two rings of eight, in front of the plane.
        {
            const float up[3]={0,1,0};const double at[3]={1000,-200,3000};double p[w::PROBES][3];w::around(up,at,p);bool rings=true;
            for(int k=0;k<w::PROBES;++k){const double x=p[k][0]-at[0],z=p[k][2]-at[2],r=std::sqrt(x*x+z*z);rings=rings && std::fabs(p[k][1]-100)<.1 && std::fabs(r-(k<8?9300:18600))<1;
                const auto* q=p[k%8==7?k-7:k+1];const double qx=q[0]-at[0],qz=q[2]-at[2];rings=rings && std::fabs((x*qx+z*qz)/(r*r)-std::sqrt(.5))<1e-4;}
            const double a=(p[0][0]-at[0])*(p[8][0]-at[0])+(p[0][2]-at[2])*(p[8][2]-at[2]);
            expect(rings && std::fabs(a/9300/18600-std::cos(3.14159265358979/8))<1e-4,"wave: where the surface is looked for round a hit");
        }
        v.clear();i.clear();expect(!w::build(shell(false,0,0,.5,60000),v,i).sent,"wave: behind the eye nothing is sent");
        int width=0,height=0;const auto sheet=w::sheet(nullptr,width,height);std::size_t texels=0;for(int l=0;l<w::SHEET_LEVELS;++l)texels+=std::size_t(std::max(1,width>>l))*std::size_t(std::max(1,height>>l));
        bool edge=true;for(int y=0;y<height;++y)for(int x=0;x<8;++x)edge=edge && !sheet[std::size_t(y*width+x)] && !sheet[std::size_t(y*width+width-1-x)];
        expect(width==1024 && height==128 && sheet.size()==texels && edge,"wave: its sheet, dark where it wraps");
        std::uint8_t curve[256];for(int k=0;k<256;++k)curve[k]=std::uint8_t(255-k);auto curved=w::sheet(curve,width,height);for(auto& t:curved)t=std::uint8_t(255-t);
        expect(curved==sheet,"wave: Gamma Correction is applied to each of the sheet's copies");
        MeshEffect hit;hit.model=3506;hit.wave_shell=1;hit.duration=1000;hit.weapon_fx=woj::mission::WeaponFx::explosive;hit.origin={0,0,-60000};auto e=fx(2);e->clock(100);
        expect(!e->effect(hit,3506,false),"wave: without its sheet the original's shells are drawn");e->dry_end();
    }
    // The destruction crown: DESTRUCTION_CROWN is off.
    {
        auto sheet=[](int sign,std::uint32_t group,double x){MeshEffect m;m.model=5092;m.origin={x,0,-300000};m.duration=800;m.start_scale=512;m.end_scale=384;m.start=1000;m.rotation=sign*5370;
            m.angular_velocity=-sign*20480;m.fade=true;m.fade_rgb={127,127,127};m.crown=1;m.crown_group=group;return m;};
        auto glow=[](std::uint32_t group,double x){MeshEffect m;m.model=4978;m.origin={x,0,-300000};m.duration=1300;m.start_scale=1100;m.end_scale=4;m.start=1000;m.crown=2;m.crown_group=group;return m;};
        for(int level=0;level<3;++level) {
            auto e=fx(level);e->clock(1000);const bool own=e->crown(sheet(-1,1,0)),two_=e->crown(sheet(1,1,0)),round=e->crown(glow(1,0));e->dry_end();
            expect(!own && !two_ && !round && e->drawn().empty() && e->pieces().empty() && e->light_list().empty(),
                   "crown: off, a destroyed craft keeps the original's rays and glow at level "+std::to_string(level));
        }
    }
    // The Corsair Starburst's eight palettes (#tints): the blue glow times the lock's tint, the hottest stop 40 % towards white.
    {
        const auto tints=fx(2);tints->clock(1000);
        const int middle[8][3]={{173,0,0},{136,111,22},{160,46,255},{141,0,255},{39,63,232},{160,88,42},{44,141,49},{39,152,249}};
        const int core[8][3]={{255,0,0},{225,183,29},{255,76,255},{234,0,255},{64,103,255},{255,146,54},{72,234,64},{64,252,255}};
        for(int lock=1;lock<=8;++lock) {
            const std::string name="tint "+std::to_string(lock);std::uint8_t c[3];bool mid=true,hot=true;
            tints->palette_colour(Energy::tint_palette(lock),207/255.f,c);for(int k=0;k<3;++k)mid=mid && std::abs(c[k]-middle[lock-1][k])<=2;
            expect(mid,name+": its middle");
            tints->palette_colour(Energy::tint_palette(lock),1,c);for(int k=0;k<3;++k)hot=hot && std::fabs(c[k]-(core[lock-1][k]+.4f*(255-core[lock-1][k])))<=2;
            expect(hot,name+": its core, 40 % towards white");
            tints->palette_colour(Energy::tint_palette(lock),0,c);expect(!(c[0]|c[1]|c[2]),name+": black at the rim");
        }
        std::uint8_t c[3];tints->palette_colour(Energy::tint_palette(1),239/255.f,c);expect(c[1]<=1 && c[2]<=1,"no other stop has any white");
        expect(Energy::tint_palette(0)==Energy::tint_palette(1) && Energy::tint_palette(9)==Energy::tint_palette(8),"the locks are 1 to 8");
        // The crowd rule, seen from far off and close by.
        for(unsigned n=1;n<=8;++n) {
            const auto l=Energy::tint_levels(true,n,10,2,1080);
            expect(near(l.halo,1.f/n,1e-5f) && near(l.corona,.8f/n,1e-5f) && near(l.ball,std::max(.7f,std::pow(float(n),-.25f)),1e-5f) && l.plume==1 && l.nozzle==1,std::to_string(n)+" missiles together: the soft light is shared, the jets are whole");
            expect(l.corona_glare==(n<4) && l.thread_ms==(n<=4?2600.f:1600.f) && near(l.spark_gap,std::max(1.f,n/3.f),1e-5f),std::to_string(n)+" missiles together: the glare, the threads and the sparks");
        }
        const auto wait=Energy::tint_levels(false,1,10,2,1080),big=Energy::tint_levels(true,1,.181f*1080,.181f*1080,1080);
        expect(wait.ball==1 && wait.halo==1 && wait.corona==0 && wait.plume==0 && wait.nozzle==0,"before the engine burns: a ball and a halo, whole");
        for(unsigned n=2;n<=8;++n){const auto l=Energy::tint_levels(false,n,10,2,1080);expect(l.ball==1 && l.halo==1,"before the engine burns: whole among "+std::to_string(n));}
        {const auto l=Energy::tint_levels(false,8,.181f*1080,1,1080);expect(near(l.halo,.1f,1e-5f) && near(l.ball,.9f,1e-5f),"before the engine burns: large on the screen the close rule still holds");}
        for(float f:{0.f,.05f,.075f,.15f,.6f,1.f})expect(near(Energy::thread_narrow(f*8000,8000),std::min(1.f,f/.15f),1e-5f),"thread: to a point over its oldest 15 %");
        expect(Energy::thread_narrow(0,0)==1,"thread: one without length");
        expect(near(big.halo,.1f,1e-5f) && big.corona==0 && near(big.ball,.9f,1e-5f) && big.plume==0,"large on the screen: the halo loses .9, the ball .1, the corona and the plume go");
        // One missile, as it is drawn.
        const float axes[9]={1,0,0,0,1,0,0,0,1};
        auto shot=[](int lock,double x,double z,bool burning){Energy::TintShot q;q.lock=lock;q.scale=burning?600:200;q.burning=burning;q.seed=100+unsigned(lock);q.world[0]=x;q.world[2]=z;q.velocity[0]=142;return q;};
        for(int level=0;level<3;++level) {
            auto e=fx(level);e->clock(1000);const auto q=shot(3,0,-200000,true);e->tinted_note(q.world,q.burning);
            const bool drawn=e->tinted_flame(q,axes);e->dry_end();
            expect(drawn==(level>0) && e->drawn().size()==(level?5u:0u) && e->light_list().empty(),"tint: drawn at Low and Medium only, at level "+std::to_string(level));
            if(!level)continue;
            const auto pal=int(Energy::tint_palette(3));
            const auto* ball=drew(*e,GP_FX_ASSET_MISSILE_FLAME,0,pal);const auto* plume=drew(*e,GP_FX_ASSET_MISSILE_FLAME,1,pal);
            expect(ball && plume && drew(*e,GP_FX_ASSET_MISSILE_FLAME,3,pal) && drew(*e,GP_FX_ASSET_MISSILE_FLAME,4,pal) && drew(*e,GP_FX_ASSET_MISSILE_FLAME,2,GP_FX_PALETTE_FIRE),"tint: its layers in its colour, the nozzle hot");
            expect(ball && near(ball->radius,4809,3) && plume && near(plume->radius,5668,6),"tint: the ball at the engine's scale, the jet at 260");
            // The thread and the sparks start with the engine.
            for(int t=1;t<=50;++t){e->clock(1000+20*t);auto r=q;r.world[0]=142.*20*t;e->tinted_note(r.world,r.burning);e->tinted_flame(r,axes);}
            e->dry_end();
            const auto sparks=count(e->pieces(),Energy::SPARK,pal);expect(sparks>4 && sparks<12 && sparks==e->pieces().size(),"tint: sparks in its colour, one about every 9,000 units");
            const auto lights=e->light_list();expect(lights.size()==(level==2?1u:0u),"tint: a light at Medium");
            if(!lights.empty())expect(near(lights[0].radius,32000,1) && near(lights[0].rgb[2]/lights[0].rgb[0],255.f/160,.02f) && lights[0].rgb[2]>=1.3f*.79f && lights[0].rgb[2]<=1.3f,"tint: its light's reach, colour and level");
            // In a city whose own engine light lights the way, none.
            auto o=fx(level);for(int t=0;t<=50;++t){o->clock(1000+20*t);o->tinted_note(q.world,q.burning);o->tinted_flame(q,axes,true);}
            o->dry_end();expect(o->light_list().empty(),"tint: no light beside the engine's own");
            auto w=fx(level);w->clock(1000);const auto p=shot(3,0,-200000,false);w->tinted_note(p.world,p.burning);w->tinted_flame(p,axes);w->clock(1200);w->tinted_note(p.world,p.burning);w->tinted_flame(p,axes);w->dry_end();
            expect(w->drawn().size()==2 && w->pieces().empty() && w->light_list().empty(),"tint: before the engine burns no jet, spark or light");
        }
        {auto e=fx(1);e->clock(1000);const auto q=shot(2,0,-5900,true),p=shot(2,0,-6100,true);e->tinted_note(q.world,q.burning);
         expect(!e->tinted_flame(q,axes) && e->tinted_flame(p,axes),"tint: from inside its glow (1.3 half-widths) the original");}
        // The crowd counts only the missiles whose engine burns: beside seven that wait one is whole, and beside one that burns the seven are.
        for(int alight:{1,2}) {
            auto e=fx(1);e->clock(1000);bool whole=true;
            for(int k=1;k<=8;++k){const auto q=shot(k,k*1000.,-300000,k<=alight);e->tinted_note(q.world,q.burning);}
            for(int k=1;k<=8;++k)e->tinted_flame(shot(k,k*1000.,-300000,k<=alight),axes);
            for(int k=1;k<=8;++k) {
                const auto pal=int(Energy::tint_palette(k));const auto *ball=drew(*e,GP_FX_ASSET_MISSILE_FLAME,0,pal),*halo=drew(*e,GP_FX_ASSET_MISSILE_FLAME,3,pal);
                const float b=k<=alight && alight>1?std::pow(2.f,-.25f):1.f;whole=whole && ball && halo && near(ball->level,b,1e-4f) && (k<=alight || near(halo->level,1,.25f));
            }
            expect(whole,"tint: "+std::to_string(alight)+" burning among eight: the waiting are whole and not counted");
        }
        // Eight together cast one light; far apart three.
        for(int apart=0;apart<2;++apart) {
            auto e=fx(2);
            for(int t=0;t<=30;++t) {
                e->clock(1000+20*t);
                for(int pass=0;pass<2;++pass)for(int k=1;k<=8;++k){const auto q=shot(k,apart?k*20000.:k*1000.,-300000,true);if(pass)e->tinted_flame(q,axes);else e->tinted_note(q.world,q.burning);}
            }
            const auto* ball=drew(*e,GP_FX_ASSET_MISSILE_FLAME,0,int(Energy::tint_palette(1)));expect(ball && near(ball->level,apart?1.f:.7f,.01f),apart?"tint: apart, each ball whole":"tint: together, each ball at .7");
            e->dry_end();const auto lights=e->light_list();expect(lights.size()==(apart?3u:1u),apart?"tint: a salvo casts three lights at most":"tint: a tight salvo casts one");
            float most=0;for(const auto& l:lights)for(float c:l.rgb)most=std::max(most,c);
            expect(most<=1.3f*1.25f*1.001f,"tint: never over 1.25 of one missile's light");
        }
        for(int type:{17,18})expect(missile_exhaust(type,1,1,0).tint && missile_halo(type,3).model==4906,"the spinning stars' tint is another matter");
        expect(!missile_exhaust(9,1,1,0).tint && !missile_exhaust(11,1,1,0).tint,"missiles 9 and 11 have no tint");
    }
    // A Starburst's hit on a wall (#starburst-hit).
    {
        expect(Energy::star_far(6900)<.001f && Energy::star_far(13900)==1 && near(Energy::star_far(10406),.5f,1e-2f),"dome: its close rule by distance, 6,900 to 13,900 units");
        const std::uint8_t usual[3]={240,140,40};float c[3];
        Energy::star_light(0,usual,c);expect(c[0]==120 && c[1]==130 && c[2]==230,"dome: its light starts blue");
        Energy::star_light(400,usual,c);expect(near(c[0],180,.1f) && near(c[2],135,.1f),"half way at 400 clocks");
        Energy::star_light(900,usual,c);expect(c[0]==240 && c[2]==40,"and its usual colour from 800");
        // Its dome alone lies on the wall. A layer drawn flat towards the eye: at the depth of its middle, where it was on the screen.
        MeshEffect h;h.weapon_fx=WeaponFx::explosive;h.hit_type=9;expect(Energy::star_dome(h,4977) && !Energy::star_dome(h,4942) && !Energy::star_dome(h,5092),"dome: a disc, not the hit's fire or flash");
        h.hit_type=12;expect(!Energy::star_dome(h,4977),"dome: a Vindicator's is not");h.hit_type=9;h.weapon_fx=WeaponFx::laser;expect(!Energy::star_dome(h,4977),"dome: nor a laser's");
        const float eye[3]={3000,-2000,17000},middle[3]={0,0,0},row[3]={.6f,0,.8f};
        for(const auto& v:{std::array<float,3>{4000,1000,2000},{-3000,500,-1500},{0,-6000,6000}}) {
            float p[3]={v[0],v[1],v[2]};Energy::flatten(eye,middle,row,0,p);
            const float a[3]={v[0]-eye[0],v[1]-eye[1],v[2]-eye[2]},b[3]={p[0]-eye[0],p[1]-eye[1],p[2]-eye[2]};
            const float across=std::fabs(a[1]*b[2]-a[2]*b[1])+std::fabs(a[2]*b[0]-a[0]*b[2])+std::fabs(a[0]*b[1]-a[1]*b[0]);
            expect(near(p[0]*row[0]+p[2]*row[2],0,2) && across<1e-3f*17000*17000,"flat: a vertex at its middle's depth, on its own line of sight");
        }
        float behind[3]={3000,0,17500};Energy::flatten(eye,middle,row,0,behind);expect(behind[2]==17500,"flat: one beside or behind the eye stays");
        {float half[3]={0,3000,-2000};const float was[3]={0,3000,-2000};auto deep=[&](const float p[3]){return p[0]*row[0]+p[2]*row[2];};Energy::flatten(eye,middle,row,.5f,half);
         expect(near(deep(half),.5f*deep(was),2),"flat: half its depth half way");}
        // The disc: whatever the eye's side, a vertex comes into the wall's plane, on its own spoke from the middle, and a ring of the dome stays a ring.
        const float centre[3]={10,-20,30};float over[3],away[3],up[3]={0,0,1};Energy::above(centre,17000,over,away);
        expect(over[0]==10 && over[1]==-20 && over[2]==17030 && away[0]==0 && away[1]==0 && away[2]==17000,"dome: seen from straight above its middle");
        float reach=-1;bool flat=true,ring=true,spoke=true;
        for(int k=0;k<8;++k) {
            const float a=float(k)*.785398f,c=std::cos(a),s=std::sin(a);float p[3]={centre[0]+5000*c,centre[1]+5000*s,centre[2]+3000};Energy::flatten(over,centre,up,0,p);
            const float x=p[0]-centre[0],y=p[1]-centre[1],r=std::sqrt(x*x+y*y);if(reach<0)reach=r;
            flat=flat && near(p[2],centre[2],2);ring=ring && near(r,reach,2);spoke=spoke && near(x*s-y*c,0,2);
        }
        expect(flat && ring && spoke,"dome: flat in the wall's plane, round");
    }
    // The drawn fires' pictures by time (shared/fire_art.h).
    {
        int a,b;float t,light;const auto& f=fire_types[FIRE_EXPLA];const auto& g=fire_types[FIRE_XO];
        expect(fire_pictures(&f,0,&a,&b,&t,&light) && a==0 && b==0 && t==0 && light==1,"fire: its first picture alone before the first moment");
        expect(fire_pictures(&f,.75f,&a,&b,&t,&light) && a==0 && b==1 && near(t,.5f,1e-5f) && light==1,"fire: half way between two");
        expect(fire_pictures(&f,1.5f,&a,&b,&t,&light) && a==2 && t==0,"fire: a picture's own moment shows it alone");
        expect(fire_pictures(&f,15.f*.6f,&a,&b,&t,&light) && a==9 && b==10 && near(t,.5f,1e-5f),"fire: frame 9 of 15 ends between pictures 9 and 10");
        expect(fire_pictures(&f,12.f,&a,&b,&t,&light) && a==12 && b==12 && near(light,.5f,1e-5f),"fire: the last fades alone");
        expect(!fire_pictures(&f,12.5f,&a,&b,&t,&light) && !fire_pictures(&f,15.f,&a,&b,&t,&light),"fire: nothing once it is over");
        expect(fire_pictures(&g,4.f,&a,&b,&t,&light) && a==16 && b==17 && near(t,.5f,1e-5f),"fire: a burst has places of its own");
        fire_pictures(&g,3.74f,&a,&b,&t,&light);const float held=t;fire_pictures(&g,4.26f,&a,&b,&t,&light);
        expect(a==16 && held==0 && t==1,"fire: each picture stands alone for a quarter of the way");
        fire_pictures(&g,3.875f,&a,&b,&t,&light);expect(near(t,.15625f,1e-5f),"fire: and the change is eased");
        expect(fire_gain(&f,2,1)==1.4f && fire_gain(&f,5,1)==1.2f && fire_gain(&f,7,1)==1 && fire_gain(&f,12,1)==1 && fire_gain(&g,1,1)==1.2f && fire_gain(&g,3.5f,1)==1.1f && fire_gain(&g,5,1)==1,"fire: its glare falls with its age, in tenths");
        expect(fire_gain(&f,2,.5f)==1.2f && fire_gain(&f,2,.1f)==1,"fire: and is shared");
        const int packed[]={FIRE_EXPLA,FIRE_XO,FIRE_KLAM2,FIRE_KLAM4};int pictures=0;bool apart=true;   // the types this game draws (fire_cards.cpp)
        for(const int type:packed) {
            const auto& each=fire_types[type];pictures+=each.pictures;
            for(const int block:{110,111,113,114,126,127})apart=apart && (block<each.first || block>=each.first+each.pictures);
            bool rising=each.at[each.pictures-1]<each.end && each.end<=each.frames && each.first+each.pictures<=FIRE_CELLS;
            for(int k=1;k<each.pictures;++k)rising=rising && each.at[k]>each.at[k-1];
            expect(rising,"fire: its moments follow each other and end within the run");
        }
        // The sink (shared/fx_card.h): a grid of white corners 100 wide each way, 1,000 away.
        auto sink=[&](const double at[3],const double n[3],fx_card_corner corner[81],unsigned* left) {
            std::uint16_t index[384];unsigned used=0,n_index=0;const double centre[3]={0,0,-1000};
            for(int y=0;y<9;++y)for(int x=0;x<9;++x){auto& p=corner[used++];p={};p.x=x/4.f-1;p.y=1-y/4.f;p.depth=1;p.rgb[0]=p.rgb[1]=p.rgb[2]=200;}
            for(int y=0;y<8;++y)for(int x=0;x<8;++x)for(int k:{0,1,9,1,10,9})index[n_index++]=std::uint16_t(y*9+x+k);
            *left=fx_card_sink(centre,100,1,at,n,corner,used,index,n_index);
        };
        fx_card_corner corner[81];unsigned left=0;
        const double behind[3]={0,0,-1100},towards[3]={0,0,1},side[3]={0,0,-1000},right[3]={-1,0,0},slant[3]={-.6,0,.8},near_wall[3]={0,0,-990},away[3]={0,0,-1};
        auto flat=[&]{bool all=left==384;for(const auto& p:corner)all=all && p.depth==1 && p.rgb[0]==200;return all;};
        sink(behind,towards,corner,&left);expect(flat(),"sink: a wall behind the card changes nothing");
        sink(behind,away,corner,&left);expect(flat(),"sink: nor does one whose back is to the eye");
        sink(near_wall,towards,corner,&left);expect(left==0,"sink: a card behind a wall square to the eye is gone");
        sink(side,right,corner,&left);
        expect(flat(),"sink: nor a wall the eye lies in");
        // Beside a slanted wall a corner's x is how far it is below the line where they meet, in half-sizes.
        sink(side,slant,corner,&left);
        {
            bool whole=true,lies=true,dark=true;const double c=slant[2]*-1000;
            for(const auto& p:corner) {
                if(p.x<=0){whole=whole && p.depth==1 && (p.x==0 || p.rgb[2]==200);continue;}
                const double at=c/(slant[0]*p.x*100+slant[2]*-1000)*1000;   // the wall's depth on this line of sight
                lies=lies && p.depth<1 && near(float(p.depth*1000),float(at-1),.01f);
                if(p.x>=.5f)dark=dark && !(p.rgb[0] | p.rgb[1] | p.rgb[2]);
            }
            expect(whole && lies && dark && left==288,"sink: beside a slanted wall one half is whole, the other lies on it and is dark from .35 below");
        }
        const double shifted[3]={15,0,-1000};sink(shifted,slant,corner,&left);   // the line now at x = .15
        {
            bool falls=true;
            for(const auto& p:corner) {
                const int want=p.x<=0?0:p.x==.25f?1:2;const int light[3][3]={{200,200,200},{100,50,25},{0,0,0}};
                for(int k=0;k<3;++k)falls=falls && p.rgb[k]==light[want][k];
            }
            expect(falls && left==288,"sink: whole .15 above the line, half, a quarter and an eighth of red, green and blue .10 below it, nothing from .35, and those triangles are not sent");
        }
        expect(pictures==FIRE_PICTURES && apart,"fire: FireArt.bin holds their pictures, and none stands on the jets' or the hits' places");
    }
    // Every explosive hit burns in cards: SHP 4942-4956 and 4957-4969, flat or in the surface that was found, and no mesh.
    {
        MeshEffect h;h.model=4942;h.origin={0,0,-60000};h.duration=900;h.start_scale=356;h.end_scale=556;h.start=1000;h.weapon_fx=WeaponFx::explosive;h.fx_serial=31;
        auto e=fx(2);e->clock(1000);expect(e->effect(h,4942,true),"fire: a hit in the air");
        const auto* card=drew(*e,Energy::DRAWN_FIRE,FIRE_EXPLA);
        expect(card && near(card->radius,2272.f*356/256/.8f,1) && card->palette==0 && card->level==1 && e->drawn().size()==1 && e->light_list().size()==1,"fire: one card a quarter wider than the sprite, flat, with its light; no mesh");
        auto burst=h;burst.model=4957;burst.fx_serial=32;expect(e->effect(burst,4960,true) && drew(*e,Energy::DRAWN_FIRE,FIRE_XO) && e->drawn().size()==2,"fire: a burst too");
        expect(e->drawn()[1].level==.5f,"fire: two that stand together share their glare");
        auto wall=h;wall.fx_serial=33;wall.surface_blast=true;wall.blast_at={0,0,-60300};wall.surface_normal={0,0,1};
        auto q=fx(1);q->clock(1000);q->effect(wall,4942,true);wall.surface_found=true;wall.fx_serial=34;q->effect(wall,4942,true);
        expect(q->drawn().size()==2 && q->drawn()[0].palette==0 && q->drawn()[1].palette==1,"fire: it sinks into a wall that was found, and only then");
        auto bomb=h;bomb.fx_serial=42;bomb.bomb_blast=1;auto b=fx(2);b->clock(1000);b->effect(bomb,4942,true);
        expect(b->drawn().size()==1 && b->drawn()[0].palette==0 && b->light_list().size()==1,"fire: a bomb's before its blast is known is flat");
    }
    // What a bomb leaves on the ground: its patches light as the fire reaches them, and its fires are torn cards, each its own.
    for(const unsigned spec:{0u,1u}) {
        namespace C=woj::mission::cooling;
        const auto& s=C::BOMBS[spec];const std::string name=spec?"1,000 kg: ":"500 kg: ";
        MeshEffect dome;dome.model=4972;dome.origin={0,0,-60000};dome.duration=400;dome.start_scale=200;dome.end_scale=900;dome.start=1000;dome.weapon_fx=WeaponFx::explosive;dome.fx_serial=70+spec;dome.bomb_blast=std::uint8_t(spec+1);
        const std::uint32_t seed=C::hash(dome.fx_serial*2654435761u+0x9e37u);
        auto patches=[](const Energy& e){unsigned n=0;for(const auto& q:e.pieces())n+=q.kind==Energy::HOT_SPOT && q.heat==.45f;return n;};
        auto spots=[&](const Energy& e){return count(e.pieces(),Energy::HOT_SPOT);};
        auto e=fx(1);e->clock(1000);e->effect(dome,4972,false);   // it cannot be drawn without OpenGL, but its blast starts
        expect(spots(*e)==2 && patches(*e)==0,name+"the crater and its heart glow at once, no patch does");
        std::vector<double> births;for(unsigned k=0;k<s.patches;++k)births.push_back(1000+double(C::scorch_patch(s,k,seed).out)/double(s.spread));
        std::sort(births.begin(),births.end());bool turns=births.front()>1000+.29*double(s.reach/s.spread);
        for(std::size_t k=0;k<births.size();++k){e->clock(births[k]-1);turns=turns && patches(*e)==k;e->clock(births[k]+1);turns=turns && patches(*e)==k+1;}
        expect(turns,name+"each patch lights as the fire reaches it");
        bool same=true;for(const auto& q:e->pieces())if(q.heat==.45f){bool found=false;for(unsigned k=0;k<s.patches;++k){const auto p=C::scorch_patch(s,k,seed);found=found || (q.size==p.size && q.life==p.life);}same=same && found;}
        expect(same,name+"and keeps its size and its life");
        e->clock(2000);e->ground_fires();unsigned cards=0;bool clear=true;
        for(const auto& d:e->drawn())if(d.asset==Energy::DRAWN_GROUND){++cards;clear=clear && d.world[2]>-60000 && d.level>0 && d.level<=.72f;}
        expect(cards==count(e->pieces(),Energy::FLAME) && cards>0 && clear,name+"a card for each fire that burns, off the ground");
        auto off=fx(0);off->clock(1000);expect(!off->effect(dome,4972,false),name+"none of it at Original");off->ground_fires();expect(off->drawn().empty() && off->pieces().empty(),name+"nothing on the ground there");
    }
    {
        using woj::mission::ground_card;namespace C=woj::mission::cooling;
        // The fires of 200 blasts of the largest bomb at one age: both sets, every start, and no two of one blast alike.
        unsigned tongues=0,mirrored=0,alike=0;bool places=true,shape=true;float least=9,most=0;
        for(std::uint32_t blast=0;blast<200;++blast) {
            woj::mission::GroundCard c[5];const std::uint32_t seed=C::hash(blast*2654435761u+0x9e37u);
            for(unsigned k=0;k<5;++k) {
                c[k]=ground_card(1000,.3f,.6f,seed+1600u+k*59u);const auto& q=c[k];const bool tongue=q.a<fire_types[FIRE_KLAM4].first;
                tongues+=tongue;mirrored+=q.mirror;const float size=(q.wide+q.high)*.5f;least=std::min(least,q.wide);most=std::max(most,q.wide);
                places=places && q.b==q.a+1 && q.t>=0 && q.t<1 && (tongue?q.a>=39+10 && q.a<=39+12:q.a>=71+8 && q.a<=71+11);
                shape=shape && size>799 && size<1201 && q.wide/size>.779f && q.wide/size<1.221f && q.level>=.479f && q.level<=.7201f && q.turn>=0 && q.turn<=C::TAU;
                for(unsigned j=0;j<k;++j)alike+=c[j].a==q.a && c[j].mirror==q.mirror && std::fabs(c[j].turn-q.turn)<.2f && std::fabs(c[j].wide-q.wide)<50;
            }
        }
        expect(tongues>400 && tongues<600 && mirrored>400 && mirrored<600 && places && shape && most>1.8f*least,"ground fires: each has its set, start, size, shape, light, turn and side by its seed");
        expect(alike<=10,"ground fires: two of a blast alike no oftener than chance has it, about 2 of the 2,000 pairs (here "+std::to_string(alike)+")");
        bool cools=true;for(std::uint32_t seed=0;seed<50;++seed){float before=-1;for(int i=0;i<=20;++i){const auto q=ground_card(1,float(i)/20,1,seed);const float at=float(q.a)+q.t;cools=cools && at>before && q.level<=1;before=at;}
            cools=cools && (std::fabs(before-54)<.01f || std::fabs(before-86)<.01f);}
        expect(cools,"ground fires: each goes through its pictures once, to the last");
    }
    // The Warhead (#warhead): both glows change together, and near the eye they lie flat.
    {
        auto e=fx(1);e->clock(1000);const double red[3]={700,0,-3000},blue[3]={-700,0,-3000};
        auto at=[&](double z,int a,int b){const double r[3]={0,0,-z},l[3]={1434,0,-z};return e->mine_close(7,r,a,l,b);};
        expect(!e->mine_close(7,red,128,blue,128),"mine: the round glows at 3,000 units");
        expect(at(1200,128,16),"mine: 1.3 half-widths from the red one, both are the original's");
        expect(at(1400,128,16) && !at(1900,16,128) && !at(1400,128,16),"mine: and stay so until beyond 1.5 of both");
        const double p[3]={0,0,-1200},q[3]={5000,0,-1200};expect(!e->mine_close(8,q,128,p,16) && e->mine_close(8,p,16,q,128)==false,"mine: each by its own glow's size");
        expect(Energy::mine_depth(2500)==0 && Energy::mine_depth(10000)==0 && near(Energy::mine_depth(11750),.5f,1e-5f) && Energy::mine_depth(13500)==1 && Energy::mine_depth(60000)==1,"mine: flat up to 10,000 units, as it was from 13,500");
        auto off=fx(0);expect(off->mine_close(7,red,128,blue,128) && !off->mine_glow(4981,128),"mine: Original draws its own");
    }
    // The orbital bolt by its angle (#orbital-side).
    {
        const auto side=Energy::orbital_look(0,20,1,1080),along=Energy::orbital_look(.87f,20,1,1080),half=Energy::orbital_look(.425f,20,1,1080);
        expect(side.w==0 && side.sheath==0 && side.aura==0 && near(side.line,.224f,1e-5f) && side.width==1,"bolt: from the side no sheath, no aura, .224 of the line");
        expect(along.w==1 && along.sheath==1 && along.aura==1 && along.line==1 && along.width==1,"bolt: 60 degrees towards the eye, as it was");
        expect(near(half.w,.5f,1e-4f) && near(half.sheath,.5f,1e-4f) && near(half.aura,.5f,1e-4f),"bolt: smooth between");
        expect(Energy::orbital_look(.25f,20,1,1080).w==0 && Energy::orbital_look(.6f,20,1,1080).w==1,"bolt: from .25 to .6");
        const auto by=Energy::orbital_look(0,.2f*1080,20,1080);expect(by.aura==0 && near(by.line,.0224f,1e-5f) && near(by.width,.0035f*1080/20,1e-5f),"bolt: close by a tenth of the line, and it is thin");
        const auto near_along=Energy::orbital_look(.87f,.2f*1080,20,1080),near_half=Energy::orbital_look(.425f,.2f*1080,20,1080);
        expect(near_along.aura==1 && near_along.line==1 && near_along.sheath==1,"bolt: close by, 60 degrees towards the eye, as it was");
        expect(near(near_half.line,.612f*.55f,1e-4f) && near(near_half.aura,.5f,1e-4f),"bolt: close by, half the close rule half way");
        expect(Energy::orbital_look(1,.2f*1080,20,1080).width==1,"bolt: along its path the line's own width");
        auto off=fx(0);const float still[3]={};expect(!off->orbital_bolt(5055,1,still),"bolt: Original draws its own");
    }
    {
        // A ball is left out only when no part of it can be seen.
        const jets::View v;const double ahead[3]={0,0,-100},aside[3]={150,0,-100},above[3]={0,-150,-100},behind[3]={0,0,40};
        expect(jets::in_view(v,ahead,1) && jets::in_view(v,aside,36) && !jets::in_view(v,aside,35) && jets::in_view(v,above,36) && !jets::in_view(v,above,35) &&
               jets::in_view(v,behind,42) && !jets::in_view(v,behind,41),"part: nothing is worked out for what is wholly off the screen");
    }
    // Jets and flames (jet_cards.hpp): the block of pictures in the atlas, and each card's place, size, light and picture.
    {
        namespace J=woj::mission::jets;
        {
            std::vector<std::uint8_t> store[5];std::uint8_t* levels[5];
            for(int l=0;l<5;++l){store[l].assign(std::size_t(2048>>l)*std::size_t(1024>>l)*4,7);levels[l]=store[l].data();}
            std::uint8_t curve[256];for(int i=0;i<256;++i)curve[i]=std::uint8_t(255-i);
            expect(J::paint(levels,2048,1024,nullptr),"jets: the block unpacks");
            const auto lit=[&](int l,int x,int y){const auto* t=levels[l]+(std::size_t(y)*std::size_t(2048>>l)+std::size_t(x))*4;return int(t[0])+t[1]+t[2];};
            bool outside=true;for(int l=0;l<5;++l)for(int y=0;y<1024>>l;++y)for(int x=0;x<2048>>l;++x)
                if(x<1792>>l || y<768>>l)outside=outside && lit(l,x,y)==21;
            expect(outside,"jets: places 110, 111, 126 and 127 only");
            bool edges=true,filled=true;
            for(int c=0;c<J::CELLS;++c) {
                const auto& p=J::place(c);int most=0;
                for(int l=0;l<5;++l)for(int y=0;y<p.h>>l;++y)for(int x=0;x<p.w>>l;++x) {
                    const int v=lit(l,((1792+p.x)>>l)+x,((768+p.y)>>l)+y);most=std::max(most,v);
                    if(l==0 && (y==0 || y==p.h-1 || ((x==0 || x==p.w-1) && c!=J::KNOTS)) && v)edges=false;
                }
                filled=filled && most>150;
                for(int o=0;o<c;++o){const auto& q=J::place(o);if(p.x<q.x+q.w && q.x<p.x+p.w && p.y<q.y+q.h && q.y<p.y+p.h)edges=false;}
            }
            expect(edges && filled,"jets: every picture is there, none over another, black at its edges");
            const auto plain=store[0];J::paint(levels,2048,1024,curve);
            bool turned=true;for(int y=0;y<64;++y)for(int x=0;x<128;++x){const std::size_t t=(std::size_t(768+y)*2048+1920+std::size_t(x))*4;turned=turned && store[0][t]==255-plain[t];}
            expect(turned,"jets: Gamma Correction reaches them");
            expect(!J::paint(levels,1024,1024,nullptr),"jets: an atlas too small for the block is refused");
        }
        expect(near(J::hash(1,2),.2250819f,1e-6f) && near(J::hash(5,7,3),.5954760f,1e-6f) && near(J::hash(12345,9,7),.1776734f,1e-6f),"jets: the design's own hash");
        J::View view;view.x=2*935./1920;view.y=2*935./1080;
        const auto half=[](const J::Card& c){return .5*std::hypot(std::hypot(c.at[3][0]-c.at[0][0],c.at[3][1]-c.at[0][1]),c.at[3][2]-c.at[0][2]);};
        const auto wide=[](const J::Card& c){return std::hypot(std::hypot(c.at[1][0]-c.at[0][0],c.at[1][1]-c.at[0][1]),c.at[1][2]-c.at[0][2]);};
        const auto mid=[](const J::Card& c,int k){return .25*(c.at[0][k]+c.at[1][k]+c.at[2][k]+c.at[3][k]);};
        const auto of=[](const J::Cards& l,int from,int to){const J::Card* f=nullptr;for(const auto& c:l)if(c.cell>=from && c.cell<to)f=&c;return f;};
        const double right[3]={1,0,0},up[3]={0,1,0},away[3]={0,0,-1};
        {
            J::Cards side,front;const double at[3]={0,0,-6000};
            J::flash(side,view,at,up,away,right,512,3);J::flash(front,view,at,right,up,away,512,3);
            const auto* t=of(side,J::TONGUE,J::STAR);const auto* s=of(front,J::STAR,J::EXH_ROSE);
            const double length=558*2*1.33;
            // The star stands across the barrel: from the side its card is still made (it is tall enough) but has no width on the screen.
            const auto* edge=of(side,J::STAR,J::EXH_ROSE);
            const bool thin=edge && std::all_of(edge->at,edge->at+4,[](const auto& q){return std::fabs(q[0]/q[2])<1e-6;});
            expect(side.size()==2 && thin && t && near(float(wide(*t)),float(length),.5f) && near(float(half(*t)),float(.21*length),.1f) && near(float(mid(*t,0)),float(.44*length),.5f) && t->rgb[0]==255,
                   "flash: the tongue from .06 behind the muzzle, and its star without width from the side");
            expect(s && near(float(half(*s)),float(184*2*1.36),.1f) && std::fabs(mid(*s,0))<.01 && std::fabs(mid(*s,2)+6000)<.01,"flash: the star across the muzzle");
            bool all[4]={};for(std::uint32_t n=0;n<40;++n){J::Cards l;J::flash(l,view,at,up,away,right,512,n);all[l[0].cell-J::TONGUE]=true;}
            expect(all[0] && all[1] && all[2] && all[3],"flash: four tongues, by the shot");
            J::Cards none;const double close[3]={0,0,-.5},behind[3]={0,0,500},far_[3]={0,0,-3e6};
            J::flash(none,view,close,right,up,away,512,3);J::flash(none,view,behind,right,up,right,512,3);J::flash(none,view,far_,right,up,right,512,3);
            expect(none.empty(),"jets: a card that touches the near plane, lies behind the eye or is under two pixels is not drawn, and none is bent");
        }
        {
            const J::Plume p{1310,547,1422};const double at[3]={-700,0,-9000};
            J::Cards side,along,small;J::plume(side,view,at,right,p,false,0,1000);
            const auto* body=of(side,J::POD,J::MID);const auto* knots=of(side,J::KNOTS,J::GOUT);const double length=.55*1310+1422+547;
            expect(side.size()==2 && body && near(float(wide(*body)),float(length),.5f) && near(float(half(*body)),.86f*1310,.1f) && body->level==1,"plume: from behind its nozzle past its last sprite");
            expect(knots && near(float(wide(*knots)),float(.62*length),.5f) && near(float(half(*knots)),.16f*.86f*1310,.1f) && near(knots->level,.3f,1e-6f),"plume: its knots");
            bool in=true;float first=0,last=0;
            for(int ms=0;ms<340;++ms){J::Cards l;J::plume(l,view,at,right,p,false,0,3400+ms);const auto* k=of(l,J::KNOTS,J::GOUT);in=in && k->uv[0][0]>=64 && k->uv[1][0]<=128 && near(k->uv[1][0]-k->uv[0][0],48,1e-3f);if(!ms)first=k->uv[0][0];last=k->uv[0][0];}
            expect(in && first==80 && near(last,64,.1f),"plume: the knots run one period to the tip in 340 ms, and never leave their picture");
            J::plume(along,view,at,away,p,true,0,1000);const double on_axis[3]={0,0,-9000};J::Cards end;J::plume(end,view,on_axis,away,p,true,0,1000);
            const auto* cap=of(along,J::CAP_MID,J::KNOTS);
            expect(cap && near(cap->level,.6f,1e-3f) && near(float(half(*cap)),1.15f*.96f*1310,.1f) && near(float(mid(*cap,2)),float(-9000-.22*length),.5f) && !of(along,J::KNOTS,J::GOUT) &&
                   near(of(along,J::MID,J::CAP_POD)->level,.5f,1e-3f),"plume: seen along it half its body, its cap and no knots");
            expect(end.size()==1 && end[0].cell==J::CAP_MID,"plume: exactly along it the cap alone");
            const double off[3]={-700,0,-300000};J::plume(small,view,off,right,p,false,0,1000);expect(small.size()==1,"plume: no knots on a body under 24 pixels");
            J::Cards none;J::plume(none,view,at,right,{},false,0,1000);expect(none.empty(),"plume: none before the engine's first sprite");
        }
        {
            const double at[3]={0,0,-20000};const float white[3]={200/127.5f,200/127.5f,200/127.5f},one[3]={1,1,1};
            J::Cards w,r;J::star(w,view,at,2426,.5f,white,false,1,2);J::star(r,view,at,2426,.5f,one,true,1,2);
            const float glow=.92f+.16f*J::hash(1,2,7);
            expect(w.size()==3 && r.size()==3 && w[0].cell==J::EXH_WHITE && r[0].cell==J::EXH_ROSE && w[1].cell==J::NEEDLE && w[2].cell==J::NEEDLE,"star: a glow and two needles");
            expect(near(float(half(w[0])),2426,.1f) && near(float(wide(w[1])),2*.98f*2426,.1f) && near(float(half(w[1])),.075f*2426,.01f) && near(float(wide(w[2])),2*.4f*2426,.1f),"star: their sizes, by the original's");
            const double ax=w[1].at[1][0]-w[1].at[0][0],ay=w[1].at[1][1]-w[1].at[0][1];
            expect(std::fabs(ax/wide(w[1])+std::sin(.5))<1e-6 && std::fabs(ay/wide(w[1])-std::cos(.5))<1e-6,"star: the long needle turns with it");
            expect(w[0].twice && r[0].twice && r[1].twice && std::abs(w[0].rgb[0]-int(200*glow+.5f))<=1 && std::abs(r[0].rgb[0]-int(glow*.5f*255+.5f))<=1 && near(r[0].level,glow,1e-5f) &&
                   std::abs(r[1].rgb[1]-int(.85f*glow*.55f*.5f*255+.5f))<=1 && near(w[1].level,.85f*glow,1e-5f) && near(w[2].level,.34f*glow,1e-5f),
                   "star: the console's tint above 1 is kept, both glows stand at 1, and the rose star's needles are rose");
        }
        {
            const double at[3]={-1300,0,-9000},close[3]={0,0,-750},slant[3]={.6,0,-.8},nearer[3]={150,-80,-500};J::Cards side,along,by,root;
            J::gout(side,view,at,right,4);J::gout(along,view,at,away,4);J::gout(by,view,close,slant,4);J::gout(root,view,nearer,away,4);
            const float size=.92f+.16f*J::hash(4,41);
            expect(side.size()==1 && near(float(wide(side[0])),4330*size,.5f) && near(float(half(side[0])),420*size,.1f),"flame: one tongue from the side");
            const auto bursts=[&](const J::Cards& l){unsigned n=0;for(const auto& c:l)n+=c.cell==J::BURST;return n;};
            expect(along.size()==3 && bursts(along)==2 && near(float(half(along[1])),680*size,.1f) && near(float(half(along[2])),900*size,.1f),"flame: two bursts along it");
            // Whole, its near burst 1,188 units from the eye and its far one 2,540: only the far one is drawn. Cut, it has none.
            expect(by.size()==2 && bursts(by)==1 && near(float(wide(by[0])),4330*size,.5f),"flame: none within 1,200 units of the eye");
            expect(root.size()==1 && !bursts(root),"flame: none while it is cut");
            // From the seat: it starts behind the near plane, is cut in front of it, and has no bursts.
            auto seat=view;seat.near=512;const double gun[3]={1156,-415,345};J::Cards cut,before;J::gout(cut,seat,gun,away,4);
            const double ahead_[3]={1156,-415,-9000};J::gout(before,seat,ahead_,away,4);
            expect(cut.size()==1 && cut[0].cell>=J::GOUT && cut[0].cell<J::BURST && bursts(before)==2,"flame: from the seat the tongue alone");
            bool front=true;for(const auto& q:cut[0].at)front=front && -q[2]>512;
            const auto& p=J::place(cut[0].cell);const double part=(cut[0].uv[0][0]-p.x)/p.w,left=(-3500*size-830*size)*(1-part);
            expect(front && part>.2 && part<.6 && near(float(.5*(cut[0].at[1][2]+cut[0].at[2][2])-.5*(cut[0].at[0][2]+cut[0].at[3][2])),float(left),1.f),"flame: cut in front of the near plane, its picture with it");
        }
        {
            const double at[3]={0,0,-20000};const float one[3]={1,1,1};
            for(int level=0;level<3;++level) {
                auto e=fx(level);const bool drawn=e->exhaust_star(4906,150,0,one,at,1,2);
                expect(drawn==(level>0) && e->drawn().size()==(level?3u:0u) && !e->exhaust_star(4981,150,0,one,at,1,2),"star: ours at Low and above, for its two shapes");
                if(level)expect(e->drawn()[0].asset==Energy::DRAWN_JET && e->drawn()[0].layer==unsigned(J::EXH_WHITE) && near(e->drawn()[0].radius,4141.f*150/256,.1f),"star: as large as the original's");
            }
        }
    }
    // The ring, the rays and the knots of fire (hit_parts.hpp).
    {
        namespace H=woj::mission::hit_parts;namespace J=woj::mission::jets;
        {
            // The two blocks stand on places 113 and 114, whole and apart, with black round every picture but the band's own rows.
            std::vector<std::uint8_t> store[5];std::uint8_t* levels[5];
            for(int l=0;l<5;++l){store[l].assign(std::size_t(2048>>l)*std::size_t(1024>>l)*4,0);levels[l]=store[l].data();}
            expect(H::paint(levels,2048,1024,nullptr),"parts: the pictures unpack");
            const auto lit=[&](int l,int x,int y){const auto* t=store[l].data()+(std::size_t(y)*std::size_t(2048>>l)+std::size_t(x))*4;return t[0] || t[1] || t[2];};
            bool inside=true,filled=true,apart=true;
            for(int y=0;y<1024;++y)for(int x=0;x<2048;++x)inside=inside && (!lit(0,x,y) || (x>=128 && x<384 && y>=896));
            for(int c=0;c<H::CELLS;++c) {
                const auto& p=H::place(c);bool any=false;
                for(int y=0;y<p.h;++y)for(int x=0;x<p.w;++x) {
                    any=any || lit(0,128+p.x+x,896+p.y+y);
                    if(x==0 || x==p.w-1 || (c>=H::THIN && (y==0 || y==p.h-1)))apart=apart && !lit(0,128+p.x+x,896+p.y+y);
                }
                filled=filled && any;
                for(int o=0;o<c;++o){const auto& q=H::place(o);apart=apart && (p.x>=q.x+q.w || q.x>=p.x+p.w || p.y>=q.y+q.h || q.y>=p.y+p.h);}
            }
            expect(inside && filled,"parts: every picture is there, on places 113 and 114 only");
            expect(apart,"parts: none over another, black where another could reach in");
            expect(lit(4,8+8,56+3) || lit(4,8+8+2,56+3) || lit(4,8+8+3,56+3),"parts: their smallest copy is there");
            expect(!H::paint(levels,1024,1024,nullptr),"parts: an atlas too small for them is refused");
        }
        J::View view;view.x=2*935./1920;view.y=2*935./1080;view.near=100;
        const auto near=[](double a,double b,double by){return std::fabs(a-b)<=by;};
        const double at[3]={500,-300,-60000};const float one[3]={1,1,1};
        {
            J::Cards c,again,later;H::ring(c,view,at,10000,one,7,0);H::ring(again,view,at,10000,one,7,40);H::ring(later,view,at,10000,one,7,100);
            expect(c.size()==60,"ring: two quads a tooth, 120 triangles");
            bool circles=true,heads=true,rows=true,flat=true,calm=true,same=true,teeth=false,level=true;
            for(std::size_t i=0;i<c.size();++i) {
                const auto& q=c[i];const int k=int(i/2),band=int(i%2);
                const double r[2]={band?.84:.44,band?1.06:.84},from=(120-12*k)*3.14159265358979/180,to=from-12*3.14159265358979/180;
                const double want[4][2]={{r[0],to},{r[1],to},{r[1],from},{r[0],from}};
                for(int j=0;j<4;++j) {
                    circles=circles && near(q.at[j][0]-at[0],1e4*want[j][0]*std::cos(want[j][1]),.01) && near(q.at[j][1]-at[1],1e4*want[j][0]*std::sin(want[j][1]),.01);
                    flat=flat && q.at[j][2]==at[2];
                }
                const auto& p=H::place(band?H::RING_OUT:H::RING_IN);const float v=q.uv[2][1]-float(p.y);
                // The white head, the picture's last row, lies at the smaller angle, as on the original's teeth.
                heads=heads && q.uv[0][1]==q.uv[2][1]+31 && q.uv[0][1]==q.uv[1][1] && q.uv[2][1]==q.uv[3][1];
                rows=rows && std::fmod(v,32.f)==.5f && v<128 && q.uv[0][0]==float(p.x+2) && q.uv[1][0]==float(p.x+30);
                level=level && q.level>=.92f && q.level<=1.f && q.level==c[i-std::size_t(band)].level;
                same=same && again[i].uv[0][1]==q.uv[0][1];
                if(band)teeth=teeth || later[i].uv[0][1]!=q.uv[0][1];else calm=calm && later[i].uv[0][1]==q.uv[0][1];
            }
            expect(circles && flat,"ring: its corners on three circles, facing the camera, from the original's first tooth");
            expect(heads && rows,"ring: a tooth's white head at the smaller angle, its picture whole");
            expect(level,"ring: a tooth's level from .92 to 1, the same in both quads");
            expect(same && calm && teeth,"ring: the teeth change every 80 ms, the band stays");
            const double behind[3]={0,0,-50};J::Cards none;H::ring(none,view,behind,10,one,7,0);expect(none.empty(),"ring: not behind the near plane");
        }
        {
            J::Cards warm,cold,turned,far_;H::rays(warm,view,at,1.5,0,one,false,3,0);H::rays(cold,view,at,1.5,0,one,true,3,0);H::rays(turned,view,at,1.5,.25,one,false,3,0);
            const double away[3]={0,0,-1.2e7};H::rays(far_,view,away,.3,0,one,false,3,0);
            expect(warm.size()==11 && far_.empty(),"rays: eleven, and none shorter than three pixels");
            const auto tip=[&](const J::Card& c,int k){return .5*(c.at[1][k]+c.at[2][k])-at[k];};
            const auto angle=[&](const J::Card& c){return std::atan2(tip(c,1),tip(c,0));};
            expect(near(angle(warm[0]),39.6*3.14159265/180,1e-6) && near(std::hypot(tip(warm[0],0),tip(warm[0],1)),1.08*10021*1.5,.1) && warm[2].cell==H::FAN && warm[10].cell==H::FAN+1,"rays: the original's directions and lengths");
            expect(near(std::remainder(angle(turned[4])-angle(warm[4]),6.283185307),.25,1e-6),"rays: they turn as the engine turns them");
            const auto width=[](const J::Card& c,int a,int b){return std::hypot(c.at[a][0]-c.at[b][0],c.at[a][1]-c.at[b][1]);};
            expect(near(width(warm[2],1,2),2*1.54*7343*std::tan(7.6*3.14159265/180)*1.5,.1) && near(width(warm[2],0,3)/width(warm[2],1,2),.14,1e-6) && near(width(warm[5],1,2),2*.026*5300*1.5,.1),"rays: their widths, and never too thin");
            const float light=.55f*(.85f+.30f*J::hash(3,0,0));
            expect(near(warm[0].level,light,1e-5) && std::abs(warm[0].rgb[0]-int(light*255+.5f))<=1 && std::abs(warm[0].rgb[2]-int(light*180+.5f))<=1 && cold[0].rgb[0]==warm[0].rgb[2] && cold[0].rgb[2]==warm[0].rgb[0],"rays: warm, or cold with red and blue exchanged");
        }
        {
            using woj::mission::WeaponFx;using woj::mission::MeshEffect;
            const double size=300/256.;
            MeshEffect e;e.model=4978;e.origin={0,0,-90000};e.duration=800;e.delay=100;e.start_scale=1100;e.end_scale=4;e.start=1000;e.weapon_fx=WeaponFx::explosive;e.fx_serial=5;e.missile=15;
            const auto part=[](const MeshEffect& m){return Energy::hit_part_of(m,m.model);};
            auto sonic=e;sonic.hit_type=15;auto flash=e;flash.start_scale=764;auto other=e;other.missile=10;auto launch=e;launch.missile=0;launch.weapon_fx=WeaponFx::launch;
            expect(part(e)==Energy::PART_PUFF && !part(sonic) && !part(flash) && !part(other) && !part(launch),"parts: the knot is a BBQ-ROCKET's puff only");
            auto wave=e;wave.model=4902;wave.missile=12;auto stray=wave;stray.missile=0;auto sheet=e;sheet.model=5092;sheet.missile=0;sheet.weapon_fx=WeaponFx::none;
            expect(part(wave)==Energy::PART_RING && !part(stray) && part(sheet)==Energy::PART_RAYS,"parts: missile 12's ring, and every sheet of rays");
            auto laid=wave;laid.normal={0,1,0};auto based=wave;based.use_basis=true;
            expect(Energy::faces_camera(wave,0) && !Energy::faces_camera(laid,0) && !Energy::faces_camera(based,0) && Energy::faces_camera(laid,0x20),"parts: the ring faces the camera without the flag for it");
            {
                // As the renderer has it: two on a wall, each a ring of its own.
                auto x=fx(1);x->clock(1100);const double pull=x->ring(wave,4902);
                expect(x->hit_part(wave,4902,100,0,pull) && x->drawn().size()==60 && x->drawn()[0].asset==Energy::DRAWN_PART,"parts: the ring is drawn from our cards");
            }
            for(int level=0;level<3;++level) {
                auto x=fx(level);x->clock(1100);
                expect(x->hit_part(e,4978,0,0)==(level>0) && x->drawn().size()==(level?1u:0u),"parts: ours at Low and above");
                if(level)expect(x->drawn()[0].asset==Energy::DRAWN_PART && near(x->drawn()[0].radius,2973*1100/256.,.1) && x->drawn()[0].level==1 && x->light_list().empty(),"parts: the knot as large as the glow, with no light of its own");
            }
            // The four glows of an EPP's hit, apart from each other; not from inside the craft.
            std::vector<MeshEffect> list;unsigned seed=1;auto random=[&]{seed=seed*12345u+1u;return seed&32767;};
            woj::mission::epp_orbit_effects(list,3,{0,0,-90000},2000,1000,random);
            auto x=fx(1);x->clock(1400);bool numbers=list.size()==4;
            for(std::size_t i=0;i<list.size();++i) {
                auto& g=list[i];g.origin.x+=double(int(g.basis[6])*g.orbit_radius>>14);g.origin.y+=double(int(g.basis[7])*g.orbit_radius>>14);g.origin.z+=double(int(g.basis[8])*g.orbit_radius>>14);
                numbers=numbers && g.orbit_glow==i+1 && part(g)==Energy::PART_ORBIT && x->hit_part(g,4978,400,0);
            }
            expect(numbers && x->drawn().size()==4 && near(x->drawn()[3].radius,2973*size,.1),"parts: four glows round a craft the EPP has struck");
            auto close=list[0];close.origin.z+=89000;auto y=fx(1);y->clock(1400);expect(y->hit_part(close,4978,400,0) && y->drawn().empty(),"parts: none with the eye inside the craft");
            std::vector<MeshEffect> fires;woj::mission::epp_orbit_effects(fires,3,{0,0,-90000},2000,1000,random,true);
            expect(fires.size()==4 && fires[0].orbit_glow==0,"parts: the Super EPP's fires are no glows");
        }
    }
    std::cout<<(checks-failures)<<" of "<<checks<<" remastered effects checks passed\n";
    return failures?1:0;
}
