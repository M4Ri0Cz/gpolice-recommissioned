#pragma once
// The map light, element `lamps` of surface shading (docs/SURFACE-SHADING.md#lamps,
// docs/SHADERS-DESIGN.md#brief-2): the light of the map's own GRD lamps worked
// out at every corner of a city face instead of once for the whole placement.
// These are the rules, free of OpenGL and of the renderer, so that
// woj-surface-check can test them; render.cpp applies them in light_colours().
//
// Ground (compact pavement): a corner chooses from the candidate lists of the
// coarse cells it touches and keeps the strongest two with a soft change-over.
// Placed pieces: the two lamps the game chose for the placement keep their
// slots and their stored direction; only their strength is measured again from
// each corner. Flicker scales the strength after the choice, as today.
#include "model_lighting.hpp"
#include "world.hpp"
#include <cmath>
#include <cstdint>

namespace woj::mission::surface_lamps {

struct Corner { int x=0,y=0,z=0; bool operator==(const Corner& o) const {return x==o.x && y==o.y && z==o.z;} };

// A ground corner is measured at the 4,096-unit lattice point within 128 units
// of it in x and z (otherwise at its own rounded position) with its height
// rounded to 64, so every tile sharing the corner measures the same point.
// world_assets.lamp_corner() applies the same rule to the same float.
inline int lattice(float c) {
    const double r=std::floor(double(c)/4096.0+0.5)*4096.0;
    return std::fabs(double(c)-r)<=128.0 ? int(r) : int(std::floor(double(c)+0.5));
}
inline Corner ground_corner(float x,float y,float z) {
    return {lattice(x),int(std::floor(double(y)/64.0+0.5)*64.0),lattice(z)};
}

// The pool a ground corner chooses from: candidates() in world_assets.py lists,
// for the coarse cell (x>>17, z>>17), every lamp whose owner lies in the 3 x 3
// cells around it. A corner on a cell edge touches two cells, at a cell corner
// four, and takes the union, so both sides of an edge see the same pool.
inline bool in_pool(const MapLamp& lamp,const Corner& p) {
    const int cx=p.x>>17,cz=p.z>>17;
    const int x0=cx-((p.x&131071)==0?1:0),z0=cz-((p.z&131071)==0?1:0);
    return lamp.owner_x>=x0-1 && lamp.owner_x<=cx+1 && lamp.owner_z>=z0-1 && lamp.owner_z<=cz+1;
}

// 800efd24's strength of a lamp at a point: (limit - d) * 256 / limit, at most
// 255, none at or beyond the limit. Pavement: limit R and the 3-D octagonal
// distance. Pieces: limit 2R, 3-D, or 2-D for "flat" (horizontal-distance) ones.
inline int falloff(int distance,int limit) {
    if(limit<=0 || distance>=limit)return 0;
    return std::min(255,int((std::int64_t(limit)-distance)*256/limit));
}
inline int ground_strength(const MapLamp& lamp,const Corner& p) {
    return falloff(light_distance({lamp.x-p.x,lamp.y-p.y,lamp.z-p.z}),lamp.radius);
}
inline int piece_strength(const MapLamp& lamp,int x,int y,int z,bool flat) {
    const int dx=std::abs(lamp.x-x),dz=std::abs(lamp.z-z);
    const int d=flat?std::max(dx,dz)+(std::min(dx,dz)>>1):light_distance({lamp.x-x,lamp.y-y,lamp.z-z});
    return falloff(d,2*int(lamp.radius));
}

// The soft top `keep`: weights w = clamp(0.5 + (s - tau) / 32, 0, 1) for the
// lamps that reach (s > 0), tau chosen so the weights add up to `keep`; every
// weight 1 when `keep` or fewer reach. Where the strongest `keep` stand 32 or
// more above the rest this is exactly the game's choice. s must come in a fixed
// order (by lamp index) so that shared corners agree bit for bit.
constexpr double soft_width=32.0;
constexpr int max_pool=32;
inline double soft_sum(const int* s,int n,double tau) {
    double sum=0;
    for(int i=0;i<n;++i) {
        if(s[i]<=0)continue;
        const double w=0.5+(double(s[i])-tau)/soft_width;
        sum+=w<0?0:w>1?1:w;
    }
    return sum;
}
inline void soft_weights(const int* s,int n,int keep,double* w) {
    int reach=0;
    for(int i=0;i<n;++i)reach+=s[i]>0;
    if(keep<=0){for(int i=0;i<n;++i)w[i]=0;return;}
    if(reach<=keep){for(int i=0;i<n;++i)w[i]=s[i]>0?1:0;return;}
    // The sum falls piecewise linearly with tau; its corners are s +- 16.
    double corner[2*max_pool];int nc=0;
    for(int i=0;i<n && nc<2*max_pool;++i)if(s[i]>0){corner[nc++]=s[i]-soft_width/2;corner[nc++]=s[i]+soft_width/2;}
    std::sort(corner,corner+nc);
    double tau=corner[0];
    for(int i=0;i+1<nc;++i) {
        const double a=soft_sum(s,n,corner[i]),b=soft_sum(s,n,corner[i+1]);
        if(a>=keep && b<=keep){tau=a==b?corner[i]:corner[i]+(corner[i+1]-corner[i])*(a-keep)/(a-b);break;}
    }
    for(int i=0;i<n;++i) {
        if(s[i]<=0){w[i]=0;continue;}
        const double v=0.5+(double(s[i])-tau)/soft_width;
        w[i]=v<0?0:v>1?1:v;
    }
}
// A weighted strength in the game's integer arithmetic (as G-Police's
// sl_weighted): the stored strength's place in today's light loop.
inline int weighted(int s,double w) {
    if(w>=1)return s;
    if(w<=0)return 0;
    return int(std::lround(double(s)*w));
}

// One lamp's light at a ground corner, as light_colours() takes a lamp from a
// WOJCLT2 record: straight down, the colour's 5-bit channels times 8, and the
// direction (-normal * (gain + 1)) >> 10 with gain the flickered strength.
inline LocalLight ground_light(const MapLamp& lamp,int strength,int gain) {
    const unsigned rgb=lamp.colour;
    LocalLight light{strength,{},{int((rgb>>10)&31)*8,int((rgb>>5)&31)*8,int(rgb&31)*8}};
    light.direction[1]=(16384*(gain+1))>>10;
    return light;
}
// The same for a placed piece's lamp: the direction the game stored for the
// placement, the strength measured at the corner.
inline LocalLight piece_light(const CityLamp& stored,int strength,int gain) {
    const unsigned rgb=stored.colour;
    LocalLight light{strength,{},{int((rgb>>10)&31)*8,int((rgb>>5)&31)*8,int(rgb&31)*8}};
    for(int k=0;k<3;++k)light.direction[k]=(-stored.normal[k]*(gain+1))>>10;
    return light;
}

// A ground corner's lamps: the group's listed lamps that are in this corner's
// pool, weighed by the soft top `keep`. Writes (index into the region's table,
// weighted strength) for each lamp with a weight, in lamp-index order.
// Returns how many. `listed` must be sorted (city-lamps.bin keeps them so).
struct Weighted { std::int32_t lamp; int strength; };
inline int ground_lamps(const std::vector<MapLamp>& table,const std::int32_t* listed,int count,const Corner& p,int keep,
                        Weighted* out) {
    std::int32_t lamp[max_pool];int s[max_pool];int n=0;
    for(int i=0;i<count && n<max_pool;++i) {
        const auto& l=table[std::size_t(listed[i])];
        if(!in_pool(l,p))continue;
        const int strength=ground_strength(l,p);
        if(strength<=0)continue;
        lamp[n]=listed[i];s[n]=strength;++n;
    }
    double w[max_pool];
    soft_weights(s,n,keep,w);
    int m=0;
    for(int i=0;i<n;++i){const int ws=weighted(s[i],w[i]);if(ws>0)out[m++]={lamp[i],ws};}
    return m;
}

} // namespace woj::mission::surface_lamps
