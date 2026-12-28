// Surface shading, stages 0 and 2 (docs/SURFACE-SHADING.md): the shared header
// in C++, the class catalogue, the developer switches, the surface program's
// source for every scene shader variant, and the map light's rules
// (surface_lamps.hpp). No display needed.
// Build: cmake --build build --target woj-surface-check
#include "surface.hpp"
#include "graphics.hpp"
#include "surface_lamps.hpp"
#include <cstdlib>
#include <random>
#include <iostream>
#include <string>
#include <vector>

using namespace woj::mission;
namespace {
int checks=0,failures=0;
void expect(bool ok,const std::string& what) {
    ++checks;
    if(!ok){++failures;std::cout<<"FAIL "<<what<<'\n';}
}
std::size_t count(const std::string& text,const std::string& part) {
    std::size_t n=0;
    for(auto at=text.find(part);at!=std::string::npos;at=text.find(part,at+1))++n;
    return n;
}
namespace lamps=surface_lamps;
// Today's light row for one vertex, as Renderer::light_colours: an upright
// pavement normal, the lights' directions dotted with it, the colour sums, then
// urban_shade and the ordinary scene's mix with a base colour. Returns the
// 8-bit colour of each channel for a mid-grey base (0.5 before the x2 scale).
std::array<int,3> tint(const std::vector<LocalLight>& lights) {
    std::array<int,3> sum{};
    const double w[3]={0,16384,0};
    for(const auto& l:lights) {
        const int point=std::max(0,int((l.direction[0]*w[0]+l.direction[1]*w[1]+l.direction[2]*w[2])/16384.));
        for(int k=0;k<3;++k)sum[k]+=l.colour[k]*16*point;
    }
    std::array<int,3> out{};
    const double base=0.5,baked=112./128;
    for(int k=0;k<3;++k) {
        const int added=urban_shade(0,0,0,0,sum[k]);
        const float c=std::min(float(base/baked*255/256.),float(base/2+base/baked*added/256.));
        out[k]=int(std::lround(std::clamp(2*c,0.f,1.f)*255));
    }
    return out;
}
// A WOJCLT2 lamp record's light, as light_colours builds it from the cache.
LocalLight stored_light(int strength,int channel,unsigned colour,const CityLampClock& clock) {
    const int gain=clock.intensity(unsigned(channel),unsigned(strength));
    LocalLight light{strength,{},{int((colour>>10)&31)*8,int((colour>>5)&31)*8,int(colour&31)*8}};
    light.direction[1]=(16384*(gain+1))>>10;
    return light;
}
// The importer's choice at a point (world_assets.instance_lamp_choice, pavement).
std::array<int,2> instance_choice(const std::vector<MapLamp>& pool,const std::vector<int>& order,const lamps::Corner& p,std::array<int,2>& strength) {
    std::array<int,2> pick{-1,-1};strength={0,0};
    for(int i:order) {
        const int s=lamps::ground_strength(pool[std::size_t(i)],p);
        const int slot=strength[1]<strength[0]?1:0;
        if(s<=strength[std::size_t(slot)])continue;
        strength[std::size_t(slot)]=s;pick[std::size_t(slot)]=i;
    }
    return pick;
}
}

int main() {
    // The shared header compiles as C++ and holds what stage 0 promises.
    expect(SURFACE_CLASS_COUNT==5 && SURFACE_CLASS_MATTE==1 && SURFACE_CLASS_DOME==4,"class numbers");
    expect(SURFACE_ELEMENT_COUNT==6 && std::string(surface_element_name(0))=="lamps" && std::string(surface_element_name(5))=="smoke" &&
           surface_element_name(6)==nullptr,"element names");
    for(int level=-1;level<=4;++level)
        expect(surface_effects_elements(level)==(level==3?SURFACE_LAMPS|SURFACE_HOLD|SURFACE_SMOKE:level==1 || level==2?SURFACE_LAMPS:0u),
               "Low and Medium hold the map light alone, High the texel steps and the smoke edges too: "+std::to_string(level));
    expect(SURFACE_ELEMENTS_BUILT==(SURFACE_LAMPS|SURFACE_HOLD|SURFACE_METAL|SURFACE_EDGE|SURFACE_SMOKE),"the sequel builds every element but the dome pulse");

    // The catalogue: sorted by TEX, unique, classes in range; no dome yet.
    const auto* rows=surface::rows();
    const auto n=surface::size();
    expect(n>0,"the catalogue has rows");
    bool sorted=true,bounded=true,held=true;
    for(std::size_t i=0;i<n;++i) {
        if(i && rows[i-1].id>=rows[i].id)sorted=false;
        if(rows[i].surface_class<=SURFACE_CLASS_NONE || rows[i].surface_class>=SURFACE_CLASS_COUNT || rows[i].width<=0 || rows[i].height<=0)bounded=false;
        if(rows[i].surface_class==SURFACE_CLASS_DOME)held=false;
    }
    expect(sorted,"rows sorted by TEX and unique");
    expect(bounded,"classes and sizes in range");
    expect(held,"stages 2 and 3 list matte, panes and metal");
    // The lookup: a listed TEX takes its class only with the reviewed image.
    {
        const auto& r=rows[0];
        std::vector<unsigned char> image(std::size_t(r.width)*r.height*4,0);
        bool different=false;
        expect(surface::class_for(r.id,r.width,r.height,image.data(),&different)==SURFACE_CLASS_NONE && different,
               "a listed TEX with another image is class 0 and reported");
        expect(surface::class_for(r.id,r.width+1,r.height,image.data(),&different)==SURFACE_CLASS_NONE && different,"another size is class 0");
        expect(surface::class_for(1,1,1,image.data(),&different)==SURFACE_CLASS_NONE && !different,"an unlisted TEX is class 0");
        // The reviewed image itself is matched in the game, where the
        // imported world holds it: the start-up log counts the classed
        // textures (docs/SURFACE-SHADING.md#checks).
    }

    // The switches.
    {
        std::vector<std::string> warnings;
        auto s=surface::parse(nullptr,nullptr,nullptr,nullptr,warnings);
        expect(!s.set && !s.off && !s.program && !s.view && !s.timers && !s.alternate && warnings.empty(),"unset: nothing");
        s=surface::parse("off",nullptr,"0",nullptr,warnings);
        expect(s.off && !s.set && !s.program && !s.timers && warnings.empty(),"off: nothing");
        for(int level=0;level<=3;++level)for(const bool stage:{false,true})
            expect(surface::elements(s,level,stage)==0 && !surface::program_for(s,surface::elements(s,level,stage),true).needed,"off draws no element at any level: "+std::to_string(level));
        s=surface::parse("none",nullptr,nullptr,nullptr,warnings);
        expect(s.set && s.program && s.named==0 && warnings.empty(),"none: the program with no element");
        s=surface::parse("lamps,dome",nullptr,nullptr,nullptr,warnings);
        expect(s.set && s.program && s.named==(SURFACE_LAMPS|SURFACE_DOME) && warnings.size()==1,"a list: named, and the unbuilt dome warned");
        warnings.clear();
        s=surface::parse("lamps,shine",nullptr,nullptr,nullptr,warnings);
        expect(!s.set && !s.program && warnings.size()==1,"an unknown name rejects the whole value");
        warnings.clear();
        s=surface::parse(",",nullptr,nullptr,nullptr,warnings);
        expect(!s.program && warnings.size()==1,"an empty list is rejected");
        warnings.clear();
        s=surface::parse(nullptr,"class",nullptr,nullptr,warnings);
        expect(s.program && s.view==SURFACE_VIEW_CLASS && !s.set,"a view alone builds the program");
        s=surface::parse("off","layers2",nullptr,nullptr,warnings);
        expect(s.off && s.program && s.view==SURFACE_VIEW_LAYERS2 && surface::elements(s,2,true)==0,"layers2, with no element");
        s=surface::parse(nullptr,"light",nullptr,nullptr,warnings);
        expect(s.program && s.view==surface::view_light && warnings.empty(),"the light view");
        s=surface::parse(nullptr,nullptr,"1","8",warnings);
        expect(s.timers && s.alternate==8 && !s.program,"timers and alternation without the program");
        s=surface::parse(nullptr,nullptr,"yes","0",warnings);
        expect(!s.timers && !s.alternate && warnings.size()==2,"bad timer and alternation values are ignored");
        // The elements drawn: switch list or the level, then built, then renderer.
        surface::Switches list;list.set=true;list.named=SURFACE_LAMPS|SURFACE_DOME;
        expect(surface::elements(list,2,true)==SURFACE_LAMPS && surface::elements(surface::Switches{},2,true)==SURFACE_LAMPS &&
               surface::elements(surface::Switches{},3,false)==SURFACE_LAMPS && surface::elements(surface::Switches{},0,true)==0 &&
               surface::elements(surface::Switches{},3,true)==(SURFACE_LAMPS|SURFACE_HOLD|SURFACE_SMOKE),
               "the switch draws built elements; High draws the map light alone without the surface stage");
        list.named=SURFACE_LAMPS|SURFACE_HOLD;
        expect(surface::elements(list,1,false)==SURFACE_LAMPS && surface::elements(list,1,true)==(SURFACE_LAMPS|SURFACE_HOLD),
               "lamps on every renderer, hold only with the surface stage");
        list.named=SURFACE_METAL|SURFACE_EDGE|SURFACE_SMOKE;
        expect(surface::elements(list,3,true)==list.named && surface::elements(list,3,false)==0,"metal, edge and smoke need the surface stage");
        // The effect models that fade where they meet a surface: smoke and dust, never fire, sparks or exhaust.
        for(int model:{5091,4901,4909,5012,5019,5061,5074})expect(surface::smoke_model(model),"smoke: "+std::to_string(model));
        for(int model:{0,4942,4957,4972,4978,4993,5011,5020,5023,5060,5075,5090,5092,3372,3637,3833})
            expect(!surface::smoke_model(model),"not smoke: "+std::to_string(model));
    }

    // The program a set of elements needs.
    {
        surface::Switches unset,none,view,list;none.set=true;view.view=SURFACE_VIEW_CLASS;list.set=true;list.named=SURFACE_LAMPS|SURFACE_HOLD;
        const auto p=[](const surface::Switches& s,unsigned e,bool stepped=true){return surface::program_for(s,e,stepped);};
        expect(!p(unset,0).needed && !p(unset,SURFACE_LAMPS).needed && !p(list,SURFACE_LAMPS).needed,"no element and the map light alone draw through today's program");
        expect(p(none,0).needed && p(none,0).general && p(view,SURFACE_LAMPS|SURFACE_HOLD).general && !p(view,SURFACE_HOLD).elements,"none and the views draw through the general program");
        expect(p(unset,SURFACE_LAMPS|SURFACE_HOLD).needed && p(unset,SURFACE_LAMPS|SURFACE_HOLD).elements==SURFACE_HOLD && !p(list,SURFACE_LAMPS|SURFACE_HOLD).general,"hold has its own program");
        expect(!p(unset,SURFACE_LAMPS|SURFACE_HOLD,false).needed && p(unset,SURFACE_HOLD|SURFACE_SMOKE,false).elements==SURFACE_SMOKE,"hold needs no program where it may not step");
        const auto high=surface_effects_elements(3);
        expect(p(unset,high).elements==(SURFACE_HOLD|SURFACE_SMOKE) && !p(unset,high).general && p(unset,high,false).elements==SURFACE_SMOKE &&
               !p(unset,surface_effects_elements(2)).needed,"High's own program; Medium stays on today's");
    }

    // The surface program's source: every scene shader variant takes the four
    // insertions once, in GLSL 1.30, and the GLSL 1.10 conversion refuses it.
    for(int bits=0;bits<16;++bits) {
        SceneShader::Features f;
        f.bloom=bits&1;f.haze=bits&2;f.furthest=bits&4;f.motion=bits&8;
        std::string why;
        const auto today=SceneShader::fragment_source(f,false,why);
        f.surface=true;
        const auto with=SceneShader::fragment_source(f,false,why);
        const std::string name="bloom "+std::to_string(f.bloom)+" haze "+std::to_string(f.haze)+" furthest "+std::to_string(f.furthest)+
                               " motion "+std::to_string(f.motion);
        expect(!today.empty() && !with.empty(),"sources for "+name+(why.empty()?"":": "+why));
        expect(count(with,"uniform int surface_class;")==1 && count(with,"vec3 surface_stage(vec3 lit,vec4 texel,float scale,int textured_draw){")==1 &&
               count(with,"vec3 surface_hold(")==1,"uniforms, stage and the shared hold: "+name);
        expect(count(with,"if(surface_view>=2&&surface_class<0)discard;")==1,"layer-view discard: "+name);
        expect(with.find("surface_tdx=dFdx(gl_Color.rgb)")<with.find("if(surface_view>=2&&surface_class<0)discard;") &&
               with.find("surface_udx=dFdx(surface_uv)")<with.find("discard;"),"derivatives before any discard: "+name);
        expect(count(with,"c.rgb=surface_stage(c.rgb,texel,textured!=0?rgb_scale:1.0,textured);\n if(fog!=0)")==1,"stage before fog and haze: "+name);
        expect(count(with,"surface_view==4")==1,"the light view: "+name);
        expect(count(with,"lit+=surface_glint(")==1 && count(with,"lit+=surface_edge(")==1 && count(with,"vec3 surface_glint(")==1 &&
               with.find("lit+=surface_glint(")>with.find("lit=clamp(texel.rgb*held"),"metal and edge once, after hold: "+name);
        expect(count(with,"if(surface_fade>0.0)")==1 && with.find("if(surface_fade>0.0)")>with.find("if(fog!=0)"),"the smoke fade once, after fog and haze: "+name);
        expect(count(with,"surface_class_view(surface_class,texel.rgb)")==1,"views: "+name);
        expect(with.rfind("surface_layer_view(surface_class,surface_view==3)")>with.find("c.rgb=surface_stage("),"views after the stage: "+name);
        expect(count(with,"#version 130\n")==1 && today.find("surface")==std::string::npos,"today's source has no surface code: "+name);
        // Each set of elements has its own source: that set's code once and nothing of the others.
        for(unsigned set=SURFACE_HOLD;set<(1u<<SURFACE_ELEMENT_COUNT);++set) {
            if(set&(SURFACE_LAMPS|SURFACE_DOME))continue;
            f.surface_elements=set;
            const auto own=SceneShader::fragment_source(f,false,why);
            const bool hold=set&SURFACE_HOLD,metal=set&SURFACE_METAL,edge=set&SURFACE_EDGE,smoke=set&SURFACE_SMOKE;
            const auto stage=own.find(" if(fog!=0){float d=radial");
            expect(!own.empty() && count(own,"#version 130\n")==1 && count(own,"discard")==count(today,"discard") && count(own,"surface_view")==0 && count(own,"surface_elements")==0 &&
                   count(own,"if(surface_class>0)")==hold && count(own,"dFdx(gl_Color.rgb)")==hold && count(own,"vec3 surface_hold(")==(hold||metal||edge) &&
                   count(own,"if(surface_metal!=0)")==(metal||edge) && count(own,"dFdx(eye_position)")==(metal||edge) &&
                   count(own,"c.rgb+=surface_glint(")==metal && count(own,"c.rgb+=surface_edge(")==edge && count(own,"if(surface_fade>0.0)")==smoke &&
                   (!hold || own.find("if(surface_class>0)")<stage) && (!(metal||edge) || own.find("if(surface_metal!=0)")<stage) &&
                   (!smoke || own.find("if(surface_fade>0.0)")>stage),"set "+std::to_string(set)+" holds only its own code: "+name);
        }
        f.surface_elements=0;
        f.surface=false;
        std::string legacy_why;
        const auto legacy=SceneShader::fragment_source(f,true,legacy_why);
        f.surface=true;
        std::string refused;
        expect(!legacy.empty() && legacy.find("surface")==std::string::npos && SceneShader::fragment_source(f,true,refused).empty() && !refused.empty(),
               "the GLSL 1.10 conversion never receives the stage: "+name);
    }

    // The map light's rules (surface_lamps.hpp).
    {
        expect(lamps::lattice(8191.9f)==8192 && lamps::lattice(131072.f+100.f)==131072 && lamps::lattice(4096.f+300.f)==4396,
               "corners snap to the 4,096 lattice within 128 units");
        const auto c=lamps::ground_corner(131072.f,2047.f,262144.f+50.f);
        expect(c.x==131072 && c.y==2048 && c.z==262144,"a corner's height rounds to 64");
        MapLamp near{0,0,0,0,32768,1,1},far{0,0,0,0,32768,3,1};
        expect(lamps::in_pool(near,{131072,0,131072}) && lamps::in_pool(far,{262144+8192,0,131072+8192}) &&
               !lamps::in_pool(far,{131072-8192,0,131072+8192}) && !lamps::in_pool(far,{131072,0,131072}) &&
               lamps::in_pool(far,{262144,0,131072+8192}) && !lamps::in_pool(far,{262144-8192,0,131072+8192}),
               "a corner on a cell edge pools both cells' candidates");
        MapLamp l{100,0,0,0,32768,0,0};
        expect(lamps::ground_strength(l,{100,0,0})==255 && lamps::ground_strength(l,{100+32768,0,0})==0 &&
               lamps::ground_strength(l,{100+16384,0,0})==128,"pavement falloff over R");
        expect(lamps::piece_strength(l,100+32768,0,0,false)==128 && lamps::piece_strength(l,100+65536,0,0,false)==0,"pieces fall off over 2R");
        expect(lamps::piece_strength(l,100+20000,50000,0,true)==lamps::piece_strength(l,100+20000,0,0,true) &&
               lamps::piece_strength(l,100+20000,50000,0,false)<lamps::piece_strength(l,100+20000,0,0,false),"flat pieces measure in 2-D");
    }
    {
        // A tile's centre with only its own lamps, weights 0 or 1: the corner's
        // tint equals today's flat tint from the WOJCLT2 records, exactly.
        std::mt19937 rng(20261222);
        CityLampClock clock;clock.advance(200);   // some channels away from full gain
        int same=0,cases=0,tested=0;
        for(int trial=0;trial<4000;++trial) {
            std::vector<MapLamp> pool;
            const int n=1+int(rng()%7);
            const lamps::Corner centre{3*131072+8192*int(rng()%15+1),int(rng()%8)*2048,5*131072+8192*int(rng()%15+1)};
            for(int i=0;i<n;++i) {
                MapLamp m;m.x=centre.x+int(rng()%60000)-30000;m.y=int(rng()%20000);m.z=centre.z+int(rng()%60000)-30000;
                m.colour=std::uint16_t(rng()&0x7fff);m.radius=std::uint16_t((32768+int(rng()%3)*16384)|int(rng()%23));
                m.owner_x=std::int16_t(centre.x>>17);m.owner_z=std::int16_t(centre.z>>17);
                pool.push_back(m);
            }
            std::vector<int> order(pool.size());for(std::size_t i=0;i<order.size();++i)order[i]=int(i);
            std::array<int,2> stored{};
            const auto pick=instance_choice(pool,order,centre,stored);
            // Weights 0 or 1 only: the third strongest at least 32 below the second.
            std::vector<int> s;for(const auto& m:pool)s.push_back(lamps::ground_strength(m,centre));
            std::sort(s.rbegin(),s.rend());
            if(s.size()>2 && s[1]-s[2]<32 && s[2]>0)continue;
            ++cases;
            std::vector<LocalLight> today;
            for(int j=0;j<2;++j)if(pick[j]>=0 && stored[j]) {
                const auto& m=pool[std::size_t(pick[j])];
                today.push_back(stored_light(stored[j],m.radius&255,m.colour,clock));
            }
            std::vector<std::int32_t> listed(order.begin(),order.end());
            lamps::Weighted found[lamps::max_pool];
            const int k=lamps::ground_lamps(pool,listed.data(),int(listed.size()),centre,2,found);
            std::vector<LocalLight> corner;
            for(int i=0;i<k;++i) {
                const auto& m=pool[std::size_t(found[i].lamp)];
                corner.push_back(lamps::ground_light(m,found[i].strength,clock.intensity(m.radius&255u,unsigned(found[i].strength))));
            }
            if(!today.empty())++tested;
            same+=tint(today)==tint(corner);
        }
        std::cout<<"centre test: "<<same<<" of "<<cases<<" tints equal today's, "<<tested<<" of them lit\n";
        expect(cases>1000 && tested>500 && same==cases,"centre test: "+std::to_string(same)+" of "+std::to_string(cases)+" tints equal today's ("+std::to_string(tested)+" lit)");
    }
    {
        // Shared corners agree bit for bit from both tiles, whatever lamps each
        // tile's list holds: each list is what the importer writes, the pool
        // lamps in reach of that tile's own corners.
        std::mt19937 rng(7);
        std::vector<MapLamp> table;
        for(int i=0;i<400;++i) {
            MapLamp m;m.x=131072*2+int(rng()%(131072*3));m.y=int(rng()%16000);m.z=131072*2+int(rng()%(131072*3));
            m.colour=std::uint16_t(rng()&0x7fff);m.radius=std::uint16_t(32768|int(rng()%23));
            m.owner_x=std::int16_t(m.x>>17);m.owner_z=std::int16_t(m.z>>17);table.push_back(m);
        }
        auto list_for=[&](int tx,int tz) {   // a 16,384 tile's 3 x 3 corners
            std::vector<std::int32_t> out;
            for(std::int32_t i=0;i<std::int32_t(table.size());++i)
                for(int a=0;a<3;++a)for(int b=0;b<3;++b) {
                    const lamps::Corner p{tx+8192*a,0,tz+8192*b};
                    if(lamps::in_pool(table[std::size_t(i)],p) && light_distance({table[std::size_t(i)].x-p.x,table[std::size_t(i)].y,table[std::size_t(i)].z-p.z})<table[std::size_t(i)].radius)
                        {out.push_back(i);a=b=3;}
                }
            return out;
        };
        int corners=0,agree=0;
        for(int tz=131072*3-16384*2;tz<=131072*3+16384;tz+=16384)
            for(int tx=131072*3-16384*2;tx<=131072*3+16384;tx+=16384) {
                const auto a=list_for(tx,tz),b=list_for(tx+16384,tz),c=list_for(tx,tz+16384);
                for(int e=0;e<3;++e) {
                    // Shared with the east neighbour: x = tx + 16384; with the north: z = tz + 16384.
                    for(int side=0;side<2;++side) {
                        const lamps::Corner p=side?lamps::Corner{tx+8192*e,0,tz+16384}:lamps::Corner{tx+16384,0,tz+8192*e};
                        const auto& other=side?c:b;
                        lamps::Weighted x[lamps::max_pool],y[lamps::max_pool];
                        const int nx=lamps::ground_lamps(table,a.data(),int(a.size()),p,2,x),ny=lamps::ground_lamps(table,other.data(),int(other.size()),p,2,y);
                        bool same=nx==ny;
                        for(int i=0;same && i<nx;++i)same=x[i].lamp==y[i].lamp && x[i].strength==y[i].strength;
                        ++corners;agree+=same;
                    }
                }
            }
        std::cout<<"shared corners: "<<agree<<" of "<<corners<<" identical from both tiles\n";
        expect(corners==96 && agree==corners,"shared corners: "+std::to_string(agree)+" of "+std::to_string(corners)+" identical from both tiles (cell edges included)");
    }
    {
        // The soft top two is continuous: one lamp's strength swept through
        // another's in steps of 1 changes no channel by more than 9 of 255
        // in a step, where the hard top two jumps by their whole difference.
        CityLampClock clock;
        const unsigned red=31u<<10,blue=31u,white=0x7fff;
        MapLamp a{0,0,0,white,32768,0,0},b{0,0,0,red,32768,0,0},c{0,0,0,blue,32768,0,0};
        int soft_step=0,hard_step=0;
        std::array<int,3> last_soft{},last_hard{};
        for(int sc=20;sc<=100;++sc) {
            const int s[3]={150,60,sc};
            double w[3];lamps::soft_weights(s,3,2,w);
            std::vector<LocalLight> soft,hard;
            const MapLamp* m[3]={&a,&b,&c};
            for(int i=0;i<3;++i) {
                const int ws=lamps::weighted(s[i],w[i]);
                if(ws>0)soft.push_back(lamps::ground_light(*m[i],ws,clock.intensity(0,unsigned(ws))));
            }
            hard.push_back(lamps::ground_light(a,150,clock.intensity(0,150)));
            hard.push_back(sc>60?lamps::ground_light(c,sc,clock.intensity(0,unsigned(sc))):lamps::ground_light(b,60,clock.intensity(0,60)));
            const auto ts=tint(soft),th=tint(hard);
            if(sc>20)for(int k=0;k<3;++k){soft_step=std::max(soft_step,std::abs(ts[k]-last_soft[k]));hard_step=std::max(hard_step,std::abs(th[k]-last_hard[k]));}
            last_soft=ts;last_hard=th;
        }
        std::cout<<"soft top two: largest step "<<soft_step<<" of 255, hard top two "<<hard_step<<"\n";
        expect(soft_step<=9 && hard_step>20,"soft top two: largest step "+std::to_string(soft_step)+" of 255 (hard: "+std::to_string(hard_step)+")");
        int s4[4]={200,150,149,10};double w4[4];lamps::soft_weights(s4,4,2,w4);
        expect(std::abs(w4[0]+w4[1]+w4[2]+w4[3]-2)<1e-9 && w4[0]==1 && w4[3]==0,"weights add up to two");
        int s1[2]={90,0};double w1[2];lamps::soft_weights(s1,2,2,w1);
        expect(w1[0]==1 && w1[1]==0,"with two or fewer lamps in reach every weight is 1");
        lamps::soft_weights(s4,4,1,w4);
        expect(std::abs(w4[0]+w4[1]+w4[2]+w4[3]-1)<1e-9,"a moving light in a slot leaves the soft top one");
    }
    {
        // A placed piece: at its origin each lamp's strength is the importer's.
        MapLamp l{50000,9000,70000,0x7fff,32768|5,0,0};
        const int x=30000,y=1000,z=60000;
        auto importer=[&](bool flat) {
            int dx=l.x-x,dy=l.y-y,dz=l.z-z,d;
            if(flat)d=std::max(std::abs(dx),std::abs(dz))+(std::min(std::abs(dx),std::abs(dz))>>1);
            else{int xy=std::max(std::abs(dx),std::abs(dy))+(std::min(std::abs(dx),std::abs(dy))>>1);d=std::max(xy,std::abs(dz))+(std::min(xy,std::abs(dz))>>1);}
            const int limit=2*int(l.radius);
            return d>=limit?0:std::min(255,(limit-d)*256/limit);
        };
        expect(lamps::piece_strength(l,x,y,z,false)==importer(false) && lamps::piece_strength(l,x,y,z,true)==importer(true) && importer(false)>0,
               "origin test: a piece's lamp at its origin has the stored strength");
    }
    {
        // A face whose corners all stand at the group origin's distance from the
        // lamp (sign flips of the origin's offset: the same octagonal
        // distance) takes today's flat light exactly: the corner changes only the
        // falloff, and the angle stays the stored direction (ruling, 22 December 2026).
        MapLamp l{50000,9000,70000,0x5a5f,20000|7,0,0};
        const int ox=50000-12000,oy=9000-3000,oz=70000+7000;
        CityLampClock clock;clock.advance(200);
        for(bool flat:{false,true}) {
            const int s0=lamps::piece_strength(l,ox,oy,oz,flat);
            CityLamp stored{std::uint8_t(s0),7,0x5a5f,{-9000,2200,-12400}};
            const int gain=clock.intensity(7,unsigned(s0));
            LocalLight today{s0,{},{int((0x5a5f>>10)&31)*8,int((0x5a5f>>5)&31)*8,int(0x5a5f&31)*8}};
            for(int k=0;k<3;++k)today.direction[k]=(-stored.normal[k]*(gain+1))>>10;
            const int corners[4][3]={{50000+12000,oy,oz},{ox,oy,70000-7000},{50000+12000,9000+3000,70000-7000},{ox,9000+3000,oz}};
            bool all=s0>0;
            for(const auto& c:corners) {
                const int s=lamps::piece_strength(l,c[0],c[1],c[2],flat);
                all=all && s==s0 && lamps::piece_light(stored,s,clock.intensity(7,unsigned(s)))==today;
            }
            expect(all,flat?"equal-distance corners keep today's tint exactly (flat piece)":"equal-distance corners keep today's tint exactly");
        }
    }

    std::cout<<"surface: "<<checks-failures<<"/"<<checks<<" checks passed\n";
    return failures?1:0;
}
