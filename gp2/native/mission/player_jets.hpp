#pragma once
// The flash of the Havoc's and Venom's cannon and the glow and plumes of their engines, which the original draws outside the
// cockpit view and the port lacked (docs/WEAPON-EFFECTS.md#jets). Presentation only, one step a field. What the original would
// show is worked out here from GAMEGYRO's own numbers: which sprites live, how large and how far away. Its random numbers are
// replaced by jets::hash() of the field, so the shared sequences and a replay stay exactly as they were.
#include "jet_cards.hpp"
#include "steering.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace woj::mission {
constexpr int MUZZLE_FLASH_SHAPE=4979,ENGINE_GLOW_SHAPE=4981,MUZZLE_FLASH_FIELDS=2;
constexpr float JET_HALF=1973.f;                 // SHP 4985's half-width at scale 256; 4989's is taken as the same
constexpr unsigned JET_START_CLOCKS=2000;        // no plume before this (GAMEGYRO 80110194)

struct PlayerJets {
    // One kind of sprite: born every update at the nozzle, flying off along its axis and shrinking.
    struct Sprite {unsigned born=0;int from=0,to=0,life=0,speed=0;};   // scales Q8, clocks, units Q8 a clock
    struct Trail {
        std::array<Sprite,10> sprites{};unsigned next=0,count=0;
        void add(Sprite s) {sprites[next]=s;next=(next+1)%sprites.size();count=std::min(count+1,unsigned(sprites.size()));}
        // The newest and the oldest of those that still live at `clock`.
        jets::Plume at(unsigned clock) const {
            jets::Plume out;
            const auto half=[](const Sprite& s,unsigned age) {return JET_HALF/256.f*(float(s.from)+float(s.to-s.from)*float(age)/float(s.life));};
            for(unsigned k=1;k<=count;++k) {
                const auto& s=sprites[(next+sprites.size()-k)%sprites.size()];const unsigned age=clock-s.born;
                if(age>=unsigned(s.life))break;
                if(k==1)out.root_half=half(s,age);
                out.tip_half=half(s,age);out.far=float(s.speed)/256.f*float(age);
            }
            return out;
        }
    };
    struct Engine {int drive=0,gear=3;bool boost=false,middle=false;int pitch=0,rotor=0;bool rotor_known=false;};   // pitch: nose up, 65536 a turn
    unsigned clock=0;bool flown=false;
    // The flash.
    bool fired=false;int flash=0,flash_scale=0;std::uint32_t shot=0;
    std::array<int,3> muzzle{};
    // The engines: the glow at each pod, the pods' angle now and a field ago (0: straight back, -16384: down), the plumes.
    std::array<int,2> glow{};
    int rotor=-16384,rotor_before=-16384;
    Trail pod,middle;

    // Where the pods turn to, as VenomAttitude::orient() has it; gear 1 forward, 2 back, 3 neither.
    static int rotor_target(const Engine& e) {
        return std::int16_t(e.gear==3?-16384+e.pitch:e.gear==1?(e.drive-100)*126-16384:(e.drive+230)*81-27000);
    }
    void step(unsigned now,const Engine& e,bool shoots,std::array<int,3> at) {
        if(!flown){pod=middle={};rotor=rotor_before=e.rotor_known?e.rotor:-16384;}
        flown=true;clock=now;
        // GAMEGYRO shows SHP 4979 in the picture after a shot, for that picture: one to three PAL fields.
        if(fired){++shot;flash=MUZZLE_FLASH_FIELDS;flash_scale=512+std::min(119,int(jets::hash(shot,1)*120));}
        else if(flash)--flash;
        fired=shoots;if(shoots)muzzle=at;
        rotor_before=rotor;
        rotor=e.rotor_known?e.rotor:std::clamp(rotor+(rotor_target(e)-rotor)/16,-27000,0);
        // 80110014: SHP 4981 at each pod, new every update.
        for(std::uint32_t k=0;k<2;++k)glow[k]=e.boost?128+int(jets::hash(now,k,11)*25):64+int(jets::hash(now,k,12)*16);
        if(now<=JET_START_CLOCKS)return;
        // 801101f8: SHP 4985; the modes of a double tap throw them faster and larger.
        pod.add(e.boost?Sprite{now,190,75,155,2700}:Sprite{now,170,65,155,2500});
        if(!e.middle)return;
        // 80110890: SHP 4989, behind the Venom's body.
        if(e.drive>0){const int end=16+54*e.drive/230;middle.add({now,end*3/2,end,155,10*e.drive});}
        else middle.add({now,64,16,55,400});
    }
    bool shown(unsigned now) const {return flown && now-clock<=42;}   // a movie or a script does not step them
};
// Where they hang, in the craft's own axes (right, up, nose).
struct JetMounts {double pod[3],tip;bool middle;double middle_at[3];};
constexpr JetMounts HAVOC_JETS{{675,-113,-222},998,false,{0,0,0}},VENOM_JETS{{1485,-455,150},1055,true,{0,278,-2269}};
}
