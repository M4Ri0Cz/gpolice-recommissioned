// The rules of the surface marks (docs/MARKS-DESIGN.md): what each mask texel
// of a bullet mark, a laser burn, a bomb's scorch or a missile's scorch holds.
// Pure functions with no OpenGL, mirrored texel for texel by
// gp2/tools/marks-design-figures.py, which draws the design's figures and
// writes the reference masks that both games' mark checks compare against.
//
// A rule is evaluated at a mask texel's centre: (x, y) is that centre's offset
// from the hit in world units, in the hit's plane; (i, j) is the texel's index
// on the surface's grid (dither and hashes use it, so a mark's grain stays on
// the surface); m is the mask texel's size in world units.
#pragma once
#include "weapon_cooling.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace woj::mission::marks {
// MISSILE: a missile's or rocket's scorch, the scorch's rules at its blast's
// size (missile_scorch), with a ring and a cooling time of its own.
enum Kind : std::uint8_t {BULLET=0,LASER=1,SCORCH=2,MISSILE=3};
// Soot levels: the factor the surface is multiplied by. CHIP and GLAZE
// brighten (the stored byte is factor / 2, so 128 leaves the surface as it is).
constexpr double L1=.82,L2=.62,L3=.42,L4=.24,HOLE=.10,CHIP=1.30,GLAZE=1.10;
constexpr double PI=3.14159265358979323846;
// A cannon round's width (SHP 5080), and the sizes the remastered effects give
// a cannon hit and a laser hit (weapon_cooling.hpp), in world units.
constexpr double ROUND=220.;
constexpr double HOT_SPOT=double(cooling::HOT_SPOT)*double(cooling::IMPACT_SIZE)*double(cooling::CANNON_FIRST_SIZE);
constexpr double LASER_SIZE=double(cooling::LASER_HIT_SIZE)*double(cooling::LASER_FIRST_SIZE);

// A stable value in [0, 1) per texel: the same seed gives the same mark.
inline double hashf(std::uint32_t seed,std::int64_t i,std::int64_t j,std::uint32_t salt=0) {
    std::uint64_t h=std::uint64_t(seed)*0x9E3779B1ull+std::uint64_t(i)*0x85EBCA77ull+std::uint64_t(j)*0xC2B2AE3Dull
                    +std::uint64_t(salt)*0x27D4EB2Full;
    h^=h>>15;h*=0x2C1B3C6Dull;h^=h>>12;
    return double(h&0xFFFFFFull)/double(0x1000000);
}
// The 4 x 4 ordered threshold, fixed to the surface's grid.
inline double bayer(std::int64_t i,std::int64_t j) {
    static constexpr int b[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
    return b[j&3][i&3]/16.+1./32.;
}
// Between two soot levels: the darker where f beats the threshold.
inline double dither(double hi,double lo,double f,std::int64_t i,std::int64_t j) {return f>bayer(i,j)?lo:hi;}
// Smooth angular unevenness of an outline: 1 +- amount (never more, as the
// harmonics' weights add up to 1). The phases depend only on the seed.
struct Wobble {
    double ph[5]{};
    Wobble()=default;
    explicit Wobble(std::uint32_t seed) {for(int k=0;k<5;++k)ph[k]=2*PI*hashf(seed,k,0,11);}
    double operator()(double theta,double amount) const {
        return 1+amount*(.45*std::sin(2*theta+ph[0])+.25*std::sin(3*theta+ph[1])+.15*std::sin(5*theta+ph[2])
                         +.1*std::sin(7*theta+ph[3])+.05*std::sin(11*theta+ph[4]));
    }
};
inline double wobble(std::uint32_t seed,double theta,double amount) {return Wobble(seed)(theta,amount);}
// The furthest a wobbled outline of radius r reaches (a texel beyond it is
// outside without evaluating the wobble).
inline double wobble_reach(double r,double amount) {return r*(1+amount)*(1+1e-9);}
inline double clip01(double v) {return v<0?0:v>1?1:v;}

struct Spot {double x=0,y=0,r=0;};          // in the hit's plane, world units
struct Ray {double angle=0,length=0,c=1,s=0;};
struct Pattern {
    Kind kind=BULLET;
    std::uint32_t seed=0;
    unsigned hits=1;                         // a burst into one hole, or a laser's stream
    double reach=0;                          // a scorch: its bomb's reach
    std::vector<Spot> patches,fires;         // a scorch: hot patches (their glow's radius) and fires (char radius)
    std::vector<Ray> rays;
    // Outline phases: the seed's own, seed + 1 and seed + 2 (a scorch's heart
    // and inner blot), and each patch's (seed + 3 + k) and fire's (seed + 7 + k).
    Wobble own,heart,inner;
    std::vector<Wobble> patch_wobble,fire_wobble;
    // Derived by the makers below.
    double r_hole=0,r_chip=0,r_soot=0,r_out=0;          // bullet
    double scar=0,r_core=0,r_scorch=0,r_halo=0,core=0;  // laser
    double outer() const {return kind==BULLET?r_out:kind==LASER?r_halo:1.05*reach;}   // a scorch's or a missile's: its longest ray
};

// Fills the cached outline phases; call after changing seed, patches or fires.
inline void prepare(Pattern& p) {
    p.own=Wobble(p.seed);p.heart=Wobble(p.seed+1);p.inner=Wobble(p.seed+2);
    p.patch_wobble.clear();p.fire_wobble.clear();
    for(std::size_t k=0;k<p.patches.size();++k)p.patch_wobble.emplace_back(p.seed+3+std::uint32_t(k));
    for(std::size_t k=0;k<p.fires.size();++k)p.fire_wobble.emplace_back(p.seed+7+std::uint32_t(k));
}
// A cannon round's mark: a hole the round's width, chips, and a soot lip the
// hot spot's size. Each further round into the hole widens the lip a little.
inline Pattern bullet(std::uint32_t seed,unsigned hits=1) {
    Pattern p;p.kind=BULLET;p.seed=seed;p.hits=std::max(1u,hits);
    p.r_hole=ROUND/2;p.r_chip=1.7*ROUND/2;
    p.r_soot=HOT_SPOT*(1+.1*std::min(p.hits-1,3u));
    p.r_out=1.15*p.r_soot;
    prepare(p);
    return p;
}
// The burn under a laser's scar, which grows hotter, and so larger, with each
// hit of a stream; its core darkens every third hit.
inline double laser_heat(unsigned hits) {
    return std::min(1.,double(cooling::LASER_SCAR_HEAT)+double(cooling::LASER_SCAR_STEP)*double(std::max(1u,hits)-1));
}
inline Pattern laser(std::uint32_t seed,unsigned hits=1) {
    Pattern p;p.kind=LASER;p.seed=seed;p.hits=std::max(1u,hits);
    const double heat=laser_heat(p.hits),from=double(cooling::LASER_SCAR_HEAT);
    p.scar=LASER_SIZE*double(cooling::LASER_SCAR)*(1+double(cooling::LASER_SCAR_GROW)*(heat-from)/(1-from));
    p.r_core=.22*p.scar;p.r_scorch=.5*p.scar;p.r_halo=.62*p.scar;
    p.core=std::max(.16,L4-.04*double((p.hits-1)/3));
    prepare(p);
    return p;
}
// A bomb's scorch: a heart, a soot blot, blast rays past it, the char of its
// hot patches and of its fires.
inline Pattern scorch(std::uint32_t seed,double reach,std::vector<Spot> patches,std::vector<Spot> fires) {
    Pattern p;p.kind=SCORCH;p.seed=seed;p.reach=reach;p.patches=std::move(patches);p.fires=std::move(fires);
    const unsigned rays=11+seed%5;
    for(unsigned r=0;r<rays;++r) {
        const double angle=2*PI*hashf(seed,r,0,12);
        p.rays.push_back({angle,reach*(.65+.4*hashf(seed,r,0,13)),std::cos(angle),std::sin(angle)});
    }
    prepare(p);
    return p;
}
// A missile's or rocket's scorch on a wall or street (docs/MARKS-DESIGN.md#missile-scorch):
// a bomb's scorch without hot patches or fires (its explosion leaves none), at
// a reach of cooling::MISSILE_SCORCH times the explosion's size. It is
// evaluated by the scorch's rules; only its kind (ring, keep and cooling) differs.
inline Pattern missile_scorch(std::uint32_t seed,double reach) {
    Pattern p=scorch(seed,reach,{},{});
    p.kind=MISSILE;
    return p;
}
// The patches and middle fires the remastered effects lay for a blast with
// this seed (cooling::scorch_patch, scorch_fire), in its plane's axes: a
// patch's char is 0.75 of its glow, a fire's 1.2 of its flame.
inline void scorch_layout(const cooling::Bomb& bomb,std::uint32_t seed,std::vector<Spot>& patches,std::vector<Spot>& fires) {
    for(unsigned k=0;k<bomb.patches;++k) {
        const auto s=cooling::scorch_patch(bomb,k,seed);
        patches.push_back({double(s.out)*std::cos(double(s.turn)),double(s.out)*std::sin(double(s.turn)),.75*double(s.size)});
    }
    for(unsigned k=0;k<bomb.fires;++k) {
        const auto s=cooling::scorch_fire(bomb,k,seed);
        fires.push_back({double(s.out)*std::cos(double(s.turn)),double(s.out)*std::sin(double(s.turn)),1.2*double(s.size)});
    }
}

struct Texel {double factor=1,ember=0;};
// hit_texel: the mask texel the hit lies in (a bullet's is always a hole).
inline Texel evaluate(const Pattern& p,double x,double y,std::int64_t i,std::int64_t j,double m,bool hit_texel=false) {
    Texel t;
    double& f=t.factor;
    if(p.kind==BULLET) {
        if(std::hypot(x,y)>wobble_reach(p.r_out,.12) && !hit_texel)return t;
        const double d=std::hypot(x,y)/p.own(std::atan2(y,x),.12);
        if(d>p.r_chip && d<=p.r_soot)f=dither(L1,L2,1-(d-p.r_chip)/(p.r_soot-p.r_chip),i,j);
        if(d>p.r_soot && d<=p.r_out)f=(1-(d-p.r_soot)/(p.r_out-p.r_soot))>bayer(i,j)?L1:1.;
        if(d>p.r_hole && d<=p.r_chip)f=hashf(p.seed,i,j,1+16*(p.hits-1))<.3?CHIP:L3;
        if(d<=p.r_hole)f=HOLE;
        if(hit_texel)f=HOLE;
        const double e=std::pow(clip01(1-d/p.r_chip),.7)*(.6+.4*hashf(p.seed,i,j,2));
        t.ember=e>.15?e:0.;
        if(hit_texel)t.ember=1;
    } else if(p.kind==LASER) {
        if(std::hypot(x,y)>wobble_reach(p.r_halo,.08))return t;
        const double d=std::hypot(x,y)/p.own(std::atan2(y,x),.08);
        if(d>p.r_scorch && d<=p.r_halo)f=.5*(1-(d-p.r_scorch)/(p.r_halo-p.r_scorch))>bayer(i,j)?L1:1.;
        if(d>p.r_core && d<=p.r_scorch)f=dither(L2,L3,1-(d-p.r_core)/(p.r_scorch-p.r_core),i,j);
        if(d<=p.r_core)f=p.core;
        if(d<=p.r_core && d>p.r_core-m && hashf(p.seed,i,j,6)<.45)f=GLAZE;   // glazed in places, never a whole ring
        const double e=std::pow(clip01(1-d/p.r_scorch),.8)*(.5+.5*hashf(p.seed,i,j,3));
        t.ember=e>.2 && hashf(p.seed,i,j,7)<.35?e:0.;
    } else {
        const double reach=p.reach,th=std::atan2(y,x);
        // Ragged edges: each texel's distance jittered by up to 9 %.
        const double d=std::hypot(x,y)*(1+.18*(hashf(p.seed,i,j,9)-.5));
        if(d<=wobble_reach(.5*reach,.18)) {
            const double r_b=.5*reach*p.own(th,.18);
            if(d<=r_b)f=dither(L1,L2,clip01(1.6*(1-d/r_b)),i,j);
            if(d<=.32*reach*p.inner(th,.15))f=dither(L2,L3,clip01(1.8*(1-d/(.32*reach))),i,j);
        }
        for(const auto& ray:p.rays) {
            const double along=x*ray.c+y*ray.s;
            const double across=std::fabs(-x*ray.s+y*ray.c);
            const double w=std::max(m,.035*reach)*std::clamp(1-along/ray.length,.15,1.);
            const bool on=along>.12*reach && along<ray.length && across<=std::max(w,.5*m);
            const double s=along/ray.length;
            const double level=s<.45?L3:s<.8?L2:L1;
            if(on && clip01(1.2-s)>bayer(i,j))f=std::min(f,level);
        }
        bool hot=false;
        for(std::size_t k=0;k<p.patches.size();++k) {
            const auto& s=p.patches[k];
            const double dx=x-s.x,dy=y-s.y,h=std::hypot(dx,dy);
            if(h>wobble_reach(s.r,.2))continue;
            const double dd=h/p.patch_wobble[k](std::atan2(dy,dx),.2);
            if(dd<=s.r)f=std::min(f,dither(L2,L3,clip01(1.5*(1-dd/s.r)),i,j));
            hot=hot || h<=.6*s.r;
        }
        for(std::size_t k=0;k<p.fires.size();++k) {
            const auto& s=p.fires[k];
            const double r=std::max(s.r,2*m),dx=x-s.x,dy=y-s.y,h=std::hypot(dx,dy);
            if(h>wobble_reach(r,.25))continue;
            const double dd=h/p.fire_wobble[k](std::atan2(dy,dx),.25);
            if(dd<=r)f=std::min(f,dither(L1,L2,clip01(2*(1-dd/r)),i,j));
        }
        const bool heart=d<=wobble_reach(.18*reach,.12) && d<=.18*reach*p.heart(th,.12);
        if(heart)f=L4;
        const double e=(.5+.5*hashf(p.seed,i,j,8))*std::clamp(1-d/(.2*reach),.35,1.);
        t.ember=(heart || hot) && hashf(p.seed,i,j,4)<.16?e:0.;
    }
    return t;
}
// Order in which a texel goes when the mark is old: light soot first, the
// hole last.
inline double rank(double factor,std::uint32_t seed,std::int64_t i,std::int64_t j) {
    return .6*clip01(1-std::min(factor,1.))/(1-HOLE)+.4*hashf(seed,i,j,5);
}
// The stored bytes: soot as factor / 2 (128 leaves the surface unchanged),
// the dissolve rank in alpha (0 for an unmarked texel, which is never drawn),
// and the ember weight.
inline std::uint8_t factor_byte(double f) {return std::uint8_t(std::clamp(std::floor(f*127.5+.5),0.,255.));}
inline std::uint8_t rank_byte(double f,double r) {return f==1.?0:std::uint8_t(std::clamp(std::floor(r*255+.5),1.,255.));}
inline std::uint8_t ember_byte(double e) {return std::uint8_t(std::clamp(std::floor(e*255+.5),0.,255.));}

// Lifetimes (ms) and ring sizes, by Kind. A mark is kept, then dissolves over
// DISSOLVE_MS; one pushed out of its ring dissolves over PUSHED_MS. A missile's
// scorch is kept as a bomb's is, in a ring of its own large enough for a
// Starburst's eight submunitions, so missiles never push a bomb's scorch out.
constexpr double KEEP_MS[4]={45000.,60000.,120000.,120000.};
constexpr unsigned RING[4]={96,24,6,8};
constexpr double DISSOLVE_MS=3000.,PUSHED_MS=600.;
// The light each kind's ember texels go out with: 0.8 of the remastered
// light's own life (a bomb's scorch: its scorch disc's, by bomb; a missile's
// scorch: its explosion's glow).
constexpr double EMBER_MS[4]={.8*double(cooling::HOT_SPOT_MS),.8*double(cooling::LASER_SCAR_MS),.8*3000.,
                              .8*double(cooling::EXPLOSION_GLOW_MS)};
} // namespace woj::mission::marks
