#pragma once
#include "flight.hpp"
#include "model_lighting.hpp"
namespace woj::mission {
// plasma: the Corsair Plasma's ball (cannon 11), for its remastered form (Effects = low and medium).
struct ProjectileVisual {int model=0,scale=256;unsigned tint=0;bool plasma=false;};
// Missile constructor80094538..94728, profile table800b3a6c and
// original SRT5037/5040. Exhaust attachments have their own lifecycle.
inline ProjectileVisual missile_visual(int type) {
    switch(type) {
    case 5:return {5036,164};
    case 10:case 14:return {5036,256};
    case 12:case 15:case 17:return {5039,164};
    case 1:case 3:case 6:case 7:case 9:case 11:case 13:case 16:case 18:case 19:return {5039,256};
    default:return {};
    }
}
// MAING 80095020 installs the urban missile light. Flag 0x40 lights it at launch;
// otherwise the ignition callback enables it, except for the scatter pair.
inline CraftLight urban_missile_light(int type,int phase) {
    struct Profile {int flags;std::array<int,3> colour;};
    static constexpr Profile profiles[]={
        {},{1,{200,50,50}},{},{17,{250,50,250}},{},{114,{200,50,200}},
        {213,{150,70,70}},{17,{200,50,50}},{},{21,{50,50,200}},{106,{50,200,50}},
        {17,{210,90,150}},{113,{50,50,200}},{657,{210,90,150}},{354,{50,200,50}},
        {97,{50,50,200}},{21,{250,50,250}},{3313,{250,250,250}},
        {14389,{250,250,250}},{17041,{210,90,150}}};
    if(type<0 || type>=int(std::size(profiles)))return {};
    const auto& profile=profiles[type];
    if(!profile.flags)return {};
    const bool ignited=phase==3 && !(profile.flags&0x20) && type!=6 && type!=16;
    if(!(profile.flags&0x40) && !ignited)return {};
    return {profile.flags&0x10?44767:800,profile.colour};
}
// Original bomb constructor trees5040/2262/3850 and direct shape handles.
inline ProjectileVisual bomb_visual(int type) {
    switch(type) {
    case 1:case 5:case 9:case 11:case 12:return {5039,128};
    case 2:case 6:return {5039,196};
    case 3:return {5045,256};
    case 7:return {2265,256};
    case 8:return {2259,256};
    case 10:return {1090,256};
    default:return {};
    }
}
struct MissileHalo {int model=0,scale=0,z=0;};
// Original root child HRC offsets and constructor/ignition scale writes.
// The five spinning children also receive the separate pose/colour below.
inline MissileHalo missile_halo(int type,int phase) {
    switch(type) {
    case 1:case 7:return {4981,phase>=2?132:8,-1157};
    case 3:return {4983,phase>=2?132:8,-1157};
    case 11:return {4984,phase>=2?132:8,-1157};
    case 6:return {4905,phase>=2?150:128,-1157};
    case 13:return {4905,600,-1157};
    case 17:return {4906,100,-1157};
    case 18:return {4906,150,-1157};
    case 19:return {4983,phase>=2?600:200,-1157};
    case 9:return {4983,32,-1157};
    case 5:return {4984,44,-1885};
    case 10:return {4982,96,-1885};
    case 12:case 15:return {4981,8,-1157};
    case 14:return {4987,96,-1885};
    case 16:return {4905,150,-1157};
    default:return {};
    }
}
struct ExhaustAppearance { int rotation=0; unsigned tint=0; };
inline ExhaustAppearance missile_exhaust(int type,int salvo,int colour_slot,int updates) {
    if(type!=6 && type!=13 && type!=17 && type!=18 && type!=19)return {};
    // 8009517c wraps the existing HRC child. The effect callback adds 16
    // times the truncated rate to its signed 16-bit billboard angle.
    constexpr int rates[]={0,40960,50960,60960,-40960,-50960,-60960};
    const int index=salvo>=1 && salvo<=6?salvo:0;
    const int initial=index==0?0:index<=3?-5370:5370;
    const int rate=type==18?-80960:rates[index];
    unsigned rgb=0;
    if(type==17 || type==18)rgb=0xc8c8c8;
    if(type==19) {
        // Corsair 800bba3c selects RGB by remaining burst size, separately
        // from the constant one passed to the projectile as its salvo index.
        constexpr unsigned colours[]={0xbf0000,0x967a0f,0xb033b0,0x9c00e8,
                                      0x2b459c,0xb0611c,0x309c21,0x2ba8a8};
        rgb=colours[std::clamp(colour_slot,1,8)-1];
    }
    const unsigned tint=rgb?0x8000|((rgb>>9)&0x7c00)|((rgb>>6)&0x3e0)|((rgb>>3)&31):0;
    return {std::int16_t(initial+16*(rate/1024)*updates),tint};
}
struct BombHalo {int model=0,scale=0,x=0,y=0,z=0;};
// Original80069148 constructor bindings and8006a504 mine callback. HRC5041,
// 2261 and3849 give offsets; the mine writes its two scales before advancing.
inline std::array<BombHalo,2> bomb_halos(int type,int age_clock) {
    switch(type) {
    case 1:case 9:case 11:return {{{4981,128,0,0,-1157},{}}};
    case 2:return {{{4983,212,0,0,-1157},{}}};
    case 5:return {{{4978,64,0,0,-1157},{}}};
    case 6:return {{{4981,296,0,0,-1157},{}}};
    case 7:return {{{2260,256,0,0,-950},{}}};
    case 12:return {{{4983,128,0,0,-1157},{}}};
    case 10: {
        auto scale=[](int n){n%=14;return 16+8*(n<=7?n:14-n);};
        const int n=std::max(0,age_clock/100-1);
        return {{{4981,age_clock<100?128:scale(n),717,0,-989},
                 {4983,age_clock<100?128:scale(n+7),-717,0,-989}}};
    }
    default:return {};
    }
}
inline std::array<float,3> projectile_tint(unsigned tint,int shade) {
    return {((int((tint>>10)&31)*8*shade)>>4)/255.f,
            ((int((tint>>5)&31)*8*shade)>>4)/255.f,
            ((int(tint&31)*8*shade)>>4)/255.f};
}
// Laser8008b740 selects the same original table as cannon800b2b6c.
// Four orbital laser types override base RGB (8001fba8 packs5-bit channels;
// GP3DSP800d7a24 substitutes RGB before the authored corner multiply).
inline ProjectileVisual laser_visual(int type,bool space) {
    static constexpr int models[]={0,5079,5079,5079,5079,5079,5079,5080,
        5079,5079,5075,4903,5077,0,0,0,5078,5085,5085,5081,5082,5055,5056,5057,5078};
    if(type<0 || type>=int(std::size(models)))return {};
    const unsigned tint=space ? type==10?0xfc00:type==12?0x83e0:
        (type==16 || type==24)?0x801f:0 : 0;
    return {models[type],256,tint};
}
// The cannon constructor at 800b1038 creates a drawable only when packet
// flag 2 is set. Both Raptor rounds use flags=1. The Corsair plasma shape
// carries the camera-facing SHP flag, independently of its launch basis.
inline ProjectileVisual cannon_visual(int type,bool player) {
    if(player && (type==17 || type==18))return {};
    auto visual=laser_visual(type,false);
    visual.scale=player?(type==11?100:764):(type>=21 && type<=23?70:244);
    visual.plasma=type==11;
    return visual;
}

}
