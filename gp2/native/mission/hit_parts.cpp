// The ring, the rays and the knots of fire (hit_parts.hpp): their pictures and corners, and RemasterEffects' part.
#include "hit_parts.hpp"
#include "graphics.hpp"
#include "remaster_effects.hpp"
#include <zlib.h>
#include <algorithm>
#include <cmath>

namespace woj::mission::hit_parts {
namespace {
#include "hit_part_art.inc"
using jets::Card;using jets::Cards;using jets::Vec;using jets::View;using jets::hash;
constexpr double TURN=6.283185307179586,DEGREE=TURN/360;
// The look (the design's values, 25 December 2026).
constexpr double RING_AT[3]={.44,.84,1.06},RING_FIRST=120;            // the circles of its corners, by its radius; where the original's first tooth starts, degrees
constexpr double RING_U[2]={2,30},RING_ROWS=32,RING_TEETH_MS=80,RING_LEVEL=.92,RING_LEVEL_MORE=.08;
constexpr double RAY_ROOT=1334,RAY_FROM=.8,RAY_TO=1.08,RAY_CUT=.14,RAY_WIDE=1.54,RAY_WIDE_LEAST=.026;
constexpr double RAY_LEVEL=.55,RAY_FLICKER=.85,RAY_FLICKER_MORE=.30,RAY_MS=50,RAY_PIXELS=3,KNOT_PIXELS=2;
constexpr float WARM[3]={1.f,240/255.f,180/255.f},COLD[3]={180/255.f,240/255.f,1.f};
// The original's rays in its mesh's own axes: direction and width in degrees, the tip's radius at scale 256.
struct Ray {double direction,width,tip;int cell;};
constexpr Ray RAY[RAYS]={{39.6,5.5,10021,MED},{75.4,2.5,7343,THIN},{92.3,15.2,7343,FAN},{137.9,4.8,5986,MED+1},{153.1,2.4,9397,THIN+1},{184.4,1.9,5300,THIN},
    {229.1,3.6,10703,MED},{245.1,1.8,5284,THIN+1},{269.6,5.3,9022,MED+1},{298.8,7.7,7342,MED},{334.9,22.4,5855,FAN+1}};

constexpr double RAY_REACH=11600;                                     // no corner of a ray is farther from the middle
std::uint32_t step(double ms,double each) {return std::uint32_t(std::int64_t(std::max(ms,0.)/each));}
double pixels(const View& view,double depth,double units) {return units/depth*std::max(view.x*.5*view.width,view.y*.5*view.height);}
// A quad facing the camera round `centre`: its corners in the picture plane, drawn as triangles 0 1 2 and 0 2 3.
void put(Cards& cards,const View& view,const Vec centre,const double at[4][2],const double uv[4][2],int cell,double level,const float tint[3]) {
    Card c{};
    for(int k=0;k<3;++k)c.rgb[k]=std::uint8_t(std::clamp(level*double(tint[k]),0.,1.)*255+.5);
    if(!(c.rgb[0] | c.rgb[1] | c.rgb[2]))return;
    unsigned outside=15;const double w=-centre[2];
    const jets::Place& p=place(cell);
    for(int i=0;i<4;++i) {
        for(int k=0;k<3;++k)c.at[i][k]=centre[k]+(k<2?at[i][k]:0);
        const double x=view.x*c.at[i][0]+view.x0*c.at[i][2],y=view.y*c.at[i][1]+view.y0*c.at[i][2];
        outside&=unsigned(x>w)|unsigned(x<-w)<<1|unsigned(y>w)<<2|unsigned(y<-w)<<3;
        c.uv[i][0]=float(p.x+uv[i][0]);c.uv[i][1]=float(p.y+uv[i][1]);
    }
    if(outside)return;
    c.cell=cell;c.level=float(level);cards.push_back(c);
}
}
const jets::Place& place(int cell) {return places[cell];}
bool paint(std::uint8_t* const* levels,int width,int height,const std::uint8_t* curve) {
    std::vector<std::uint8_t> art(ART_BYTES);
    uLongf size=uLongf(art.size());
    if(uncompress(art.data(),&size,art_packed,ART_PACKED)!=Z_OK || size!=art.size())return false;
    const int columns=width/128,x0=BLOCK_CELL%columns*128,y0=BLOCK_CELL/columns*128;
    if(x0+WIDTH>width || y0+HEIGHT>height)return false;
    const std::uint8_t* from=art.data();
    for(int l=0;l<LEVELS;++l)for(int y=0;y<HEIGHT>>l;++y) {
        std::uint8_t* to=levels[l]+(std::size_t((y0>>l)+y)*std::size_t(width>>l)+std::size_t(x0>>l))*4;
        for(int x=0;x<WIDTH>>l;++x,to+=4,from+=3)for(int k=0;k<3;++k)to[k]=curve?curve[from[k]]:from[k];
    }
    return true;
}
// Two quads a tooth of 12 degrees: the band, and the rim with its tooth. Their corners, their diagonal and their texture
// coordinates belong to the picture. The band's pictures stay, the teeth's change.
void ring(Cards& cards,const View& view,const Vec centre,double radius,const float tint[3],std::uint32_t key,double ms) {
    if(!(-centre[2]>view.near) || !(radius>0) || !jets::in_view(view,centre,RING_AT[2]*radius))return;
    const std::uint32_t now=step(ms,RING_TEETH_MS);
    double c[SECTORS+1],s[SECTORS+1];
    for(int k=0;k<=SECTORS;++k){const double a=(RING_FIRST-k*360./SECTORS)*DEGREE;c[k]=std::cos(a)*radius;s[k]=std::sin(a)*radius;}
    for(int k=0;k<SECTORS;++k) {
        const double level=RING_LEVEL+RING_LEVEL_MORE*double(hash(key,std::uint32_t(k)));
        for(int band=0;band<2;++band) {
            const double r0=RING_AT[band],r1=RING_AT[band+1],row=RING_ROWS*int(hash(key,std::uint32_t(k),band?now:0)*4),v0=row+.5,v1=row+RING_ROWS-.5;
            // B C D A: from this sector's far end (the tooth's white head) round to its start.
            const double at[4][2]={{c[k+1]*r0,s[k+1]*r0},{c[k+1]*r1,s[k+1]*r1},{c[k]*r1,s[k]*r1},{c[k]*r0,s[k]*r0}};
            const double uv[4][2]={{RING_U[0],v1},{RING_U[1],v1},{RING_U[1],v0},{RING_U[0],v0}};
            put(cards,view,centre,at,uv,band?RING_OUT:RING_IN,level,tint);
        }
    }
}
void rays(Cards& cards,const View& view,const Vec centre,double size,double turn,const float tint[3],bool cold,std::uint32_t key,double ms) {
    const double depth=-centre[2];
    if(!(depth>view.near) || !(size>0) || !jets::in_view(view,centre,RAY_REACH*size))return;
    float colour[3];for(int k=0;k<3;++k)colour[k]=tint[k]*(cold?COLD[k]:WARM[k]);
    for(int i=0;i<RAYS;++i) {
        const Ray& r=RAY[i];
        const double a=r.direction*DEGREE+turn,c=std::cos(a),s=std::sin(a),r0=RAY_FROM*RAY_ROOT*size,r1=RAY_TO*r.tip*size;
        if(pixels(view,depth,r1-r0)<RAY_PIXELS)continue;
        const double half=std::max(RAY_WIDE*r.tip*std::tan(r.width*DEGREE/2),RAY_WIDE_LEAST*r.tip)*size*(i%2?-1:1);   // every second one mirrored
        const double x=s*half,y=-c*half,h=place(r.cell).h,middle=h/2,v=middle-1.5;
        const double at[4][2]={{c*r0-x*RAY_CUT,s*r0-y*RAY_CUT},{c*r1-x,s*r1-y},{c*r1+x,s*r1+y},{c*r0+x*RAY_CUT,s*r0+y*RAY_CUT}};
        const double uv[4][2]={{1,middle-v*RAY_CUT},{63,middle-v},{63,middle+v},{1,middle+v*RAY_CUT}};
        put(cards,view,centre,at,uv,r.cell,RAY_LEVEL*(RAY_FLICKER+RAY_FLICKER_MORE*double(hash(key,std::uint32_t(i),step(ms,RAY_MS)))),colour);
    }
}
void knot(Cards& cards,const View& view,const Vec centre,double half,double roll,const float tint[3],int picture) {
    const double depth=-centre[2];
    if(!(depth>view.near) || pixels(view,depth,2*half)<KNOT_PIXELS)return;
    const double c=std::cos(roll)*half,s=std::sin(roll)*half;
    const double at[4][2]={{-c-s,-s+c},{c-s,s+c},{c+s,s-c},{-c+s,-s-c}};
    const double uv[4][2]={{0,0},{64,0},{64,64},{0,64}};
    put(cards,view,centre,at,uv,KNOT+picture,1,tint);
}
}

namespace woj::mission {
// Which of these parts a shape is (hit_parts.hpp); the ring's light at Medium is ring()'s.
RemasterEffects::HitPart RemasterEffects::hit_part_of(const MeshEffect& e,int model) {
    if(model==RAYS_SHAPE)return PART_RAYS;
    if(model==RING_SHAPE && e.missile==RING_MISSILE)return PART_RING;
    if(model!=GLOW_SHAPE)return PART_NONE;
    if(e.orbit_glow)return PART_ORBIT;
    // The puff of a BBQ-ROCKET's small hit. A Corsair's has its ping, and the flash of any missile on a craft stays.
    return e.missile==PING_MISSILE && e.hit_type==0 && e.start_scale==PING_SCALE?PART_PUFF:PART_NONE;
}
// The modelview holds the shape's place, pulled to the eye by `pull` (ring()); age and turn as the renderer has them.
bool RemasterEffects::hit_part(const MeshEffect& e,int model,unsigned age,int turn,double pull) {
    const HitPart part=jets_ready()?hit_part_of(e,model):PART_NONE;
    if(part==PART_NONE)return false;
    const int scale=e.scale(age);if(scale<=0)return true;
    double at[3];const double from[3]={e.origin.x,e.origin.y,e.origin.z};
    if(dry_)for(int k=0;k<3;++k)at[k]=(double(view_[k])*from[0]+double(view_[4+k])*from[1]+double(view_[8+k])*from[2]+double(view_[12+k]))*pull;
    else {GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);for(int k=0;k<3;++k)at[k]=m[12+k];}
    constexpr double FULL=6.283185307179586;
    const double size=double(scale)/256*pull,ms=double(age)/1.04;   // the game's clock runs at 1,040 a second
    float tint[3];for(int k=0;k<3;++k)tint[k]=float(e.shade(age,k))/128.f;
    const jets::View view=dry_?jets::View{}:jet_view();
    std::vector<jets::Card> cards;
    if(part==PART_RING)hit_parts::ring(cards,view,at,double(hit_parts::RING_HALF)*size,tint,e.fx_serial,ms);
    else if(part==PART_RAYS) {
        // The sheets of the EPP and of a destroyed craft have no number; what tells one from another makes theirs.
        std::uint32_t key=e.fx_serial;
        for(const std::uint32_t v:{std::uint32_t(e.start),e.crown_group,std::uint32_t(e.start_scale),std::uint32_t(e.duration),std::uint32_t(e.angular_velocity)}){key=(key^v)*0x85EBCA77u;key^=key>>15;}
        hit_parts::rays(cards,view,at,size,double(turn)*FULL/65536,tint,cold_rays(e,model),key,ms);
    } else if(part==PART_PUFF)
        hit_parts::knot(cards,view,at,double(hit_parts::GLOW_HALF)*size,double(jets::hash(e.fx_serial,1))*FULL,tint,int(jets::hash(e.fx_serial,std::uint32_t(ms/60),2)*3));
    else {
        // Not with the eye inside the craft it circles.
        const double r=e.orbit_radius/16384.,middle[3]={from[0]-e.basis[6]*r,from[1]-e.basis[7]*r,from[2]-e.basis[8]*r};
        if(distance_to(middle)<float(e.orbit_radius))return true;
        const std::uint32_t n=e.orbit_glow-1u,key=(std::uint32_t(e.start)^std::uint32_t(e.orbit_actor)*0x9E3779B1u)*0x85EBCA77u;
        const double roll=double(jets::hash(key,n))*FULL+(n%2?-1.1:1.1)*ms/1000;
        hit_parts::knot(cards,view,at,double(hit_parts::GLOW_HALF)*size,roll,tint,int(jets::hash(key,n,std::uint32_t(ms/70))*3));
    }
    jet_cards(cards,hit_parts::BLOCK_CELL);
    return true;
}
}
