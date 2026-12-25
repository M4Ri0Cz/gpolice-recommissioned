// [Graphics] Effects = low (docs/WEAPON-EFFECTS.md). A port of the parts of
// the first game's gp1/src/render/weapon_fx.c that suit the sequel's weapons:
// emit() (the mesh shading), replace() (which mesh stands for which shape)
// and the aftermath. Constants keep the first game's names and values; the
// sequel's sizes come from its own shapes (SIZE_* below).
#include "remaster_effects.hpp"
#include "graphics.hpp"
#include "weapon_fx_assets.h"
#include "../../../shared/weapon_cooling.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace woj::mission {
namespace {
constexpr float TAU=6.2831853f;
constexpr float SPRITE_HALF=3323.f;      // the first game's camera-facing sprite half-width
// The sequel's shapes against the ones the first game's meshes were sized
// for (measured from the PAL disc: docs/WEAPON-EFFECTS.md#sizes).
constexpr float SIZE_GLOW=1973.f/SPRITE_HALF;    // GpGlowmaa, -mfs, -mst, -mhy, -wyo, GpGlowwp
constexpr float SIZE_HAZEEXP=2973.f/SPRITE_HALF; // GpHazeexp 4978 as a launch or blast puff
constexpr float SIZE_EXP01=2973.f/SPRITE_HALF;   // GpExp01_2 4957-4969
constexpr float SIZE_EXP2=2272.f/SPRITE_HALF;    // GpExp2 4942-4956
constexpr float SIZE_PART2=961.f/SPRITE_HALF;    // GpPart2 5023
constexpr float SIZE_DOME=2973.f/2972.5f;        // GpHazemaa 4972 (and 4978 on a craft) against the dome mesh
constexpr float BURST_HAZE_SIZE=.664f;           // the 1,973-unit hazes (4973, 4977) against the dome
constexpr int EXPLOSION_HAZE_SCALE=300;
constexpr int NEAR_PIXELS=96,MIDDLE_PIXELS=20;
constexpr int LAYER_SLOTS=8;
constexpr float GRAVITY_Y=-1.f;
constexpr unsigned PARTICLES=512,EVENTS=24;
constexpr unsigned PALETTE_LASER=GP_FX_PALETTES,PALETTE_HAZE_GREEN=GP_FX_PALETTES+1,OWN_PALETTES=2;
enum { P_FREE,P_SPARK,P_EMBER,P_HOTSPOT,P_AFTERGLOW,P_FLAME };
enum { EVENT_SPIKE,EVENT_FIRE,EVENT_BLAST };
// A bomb's blast (cooling::BOMBS), the hot spot, and the laser's scar are
// shared with the surface marks laid under them (weapon_cooling.hpp).
using cooling::BOMBS;using cooling::IMPACT_SIZE;using cooling::HOT_SPOT;using cooling::HOT_SPOT_MS;using cooling::HOT_SPOT_HEAT;
using cooling::LASER_HIT_SIZE;using cooling::LASER_SCAR_MS;using cooling::LASER_SCAR_HEAT;using cooling::LASER_SCAR_STEP;
using cooling::LASER_SCAR_REACH;
constexpr float BLAST_GLOW_MS=1700.f,BLAST_FIRE_MS=240.f,BLAST_PART_MS=1300.f,BLAST_PART_REACH=17000.f;
constexpr float BLAST_RIPPLE_FROM=.25f,BLAST_RIPPLE_TO=1.5f,BLAST_RIPPLE_LEVEL=.6f,RIPPLE_RADIUS=1990.5f;
constexpr float RIPPLE_BAND=.7f,RIPPLE_EDGE_CLOSE=.75f,SHOCK_GRAZE=.5f,SHOCK_EDGE_DEPTH=.12f,SHOCK_EDGE_LEVEL=.12f;
constexpr float LASER_HAZE=1.15f,LASER_SPIKE=1.7f;
constexpr float LASER_SPARKS=14.f,LASER_SPARK_SPEED=2.f,LASER_SPARK_SIZE=.06f,LASER_SPARK_MS=380.f;
constexpr float LASER_SCAR_GAIN=2.5f,LASER_EMBERS=5.f,LASER_DRIPS=2.f,LASER_DRIP_HEAT=.84f;
constexpr float LASER_SCAR_CLOSE=.5f,LASER_BIT_CLOSE=.65f;
constexpr float SPARK_THIN=.0035f;
// Light shared among effects that stand together (weapon_fx.c crowd()).
constexpr float LASER_CROWD=2600.f,LASER_POP=1.f,LASER_POP_SHARE=.5f,LASER_POP_CLOSE=.7f,LASER_POP_RADIUS=2625.f;
constexpr float BURST_CLOSE=.35f,BLAST_EXTRA_CLOSE=.5f;
enum { HIT_LASER_POP,HIT_LASER_DOME,HIT_BURST_HAZE,HIT_FIREBALL };
// A Gouraud bolt (bolt(), docs/WEAPON-EFFECTS.md#bolts): the first game's
// tracer (a white-hot head, a soft halo, a shimmer running along it) in the
// bolt's own colours, around the sequel's mesh. The sequel's meshes fade from
// black at the tail to hot at the head, their own trail, so the first game's
// laser afterimage is left out.
constexpr float BOLT_HALO=3.f,LASER_BOLT_HALO=1.3f;   // halo half-width in the mesh's half-widths
constexpr float BOLT_HALO_GAIN=.5f,BOLT_LINE=.7f,BOLT_LINE_GAIN=.75f;
constexpr float BOLT_HEAD=2.2f,LASER_BOLT_HEAD=1.4f,BOLT_HEAD_GAIN=.7f,BOLT_HEAD_HEAT=.9f;
constexpr float BOLT_SHIMMER_MS=300.f,BOLT_SHIMMER=.35f,BOLT_SHIMMER_WIDTH=.12f;
constexpr float BOLT_FADE=.4f;   // the layers come up from the tail over this much of the lit stretch, as the mesh does
constexpr unsigned BOLT_STEPS=10;
// What falls (bomb_fall(), docs/WEAPON-EFFECTS.md#falls): the first game's
// BMB-500 and BMB-1000 falls (weapon_fx.c falls[], bomb_beat(), fall(),
// spawn_shed(), trail_length()), figures unchanged. By spec: 0 the 500 kg
// bomb's, 1 the 1000 kg bomb's.
// 2: a missile in flight (flight(), trail_length(), docs/WEAPON-EFFECTS.md#flight).
constexpr struct {float thread_ms,spark_ms,heat,beat,close;} FALLS[3]={
    {1100.f,100.f,185.f/255.f,.0026f,.6f},    // thread cools in, a spark about every, thread heat, beats per ms, halo lost close
    {1700.f,70.f,165.f/255.f,.0017f,.9f},
    {2600.f,0.f,.5f,0.f,0.f}};                // a missile's spark: about every 9,000 units of path, 45 to 130 ms apart
enum { SPEC_MISSILE=2 };
// Medium (docs/WEAPON-EFFECTS.md#medium): the first game's glare gain and the
// light its effects cast (weapon_fx.c light_add(), native_render.h), figures
// unchanged. GLARE_GAIN: a hot layer's emission gain (GP_RENDER_FX_GLARE_GAIN).
constexpr float GLARE_GAIN=3.f;
constexpr unsigned LIGHTS=48;                // gathered a frame, of which the 16 strongest are cast
constexpr float LASER_HIT_REACH=9000.f,LASER_HIT_LIGHT=1.5f;          // a laser hit's light, per unit of first size
constexpr float LASER_LIGHT_REACH=10000.f,LASER_LIGHT_LEVEL=.6f;     // the light that travels with a laser bolt
constexpr float TRACER_LIGHT_REACH=3600.f/9308.f,TRACER_LIGHT=.3f;   // a tracer's, at its head: reach against its length
constexpr float LASER_SCAR_LIGHT_REACH=2.f,LASER_SCAR_LIGHT=.6f,SCORCH_LIGHT=.45f,BOMBLET_LIGHT=.5f;
constexpr float LIGHT_REACH=20000.f,LIGHT_REACH_SCALE=60.f,LIGHT_LEVEL=1.3f,LIGHT_RISE_MS=400.f;   // a missile's travelling light
constexpr struct {float reach,level,heat;} FALL_LIGHTS[2]={{15000.f,.2f,.7f},{24000.f,.25f,.75f}};   // falls[] BMB-500, BMB-1000
constexpr double LIGHT_STALE_MS=250.;        // older lights (a pause in drawing) are dropped, not moved on
constexpr float FALL_STEP_MS=70.f,FALL_STEP_UNITS=6000.f;   // a point of the thread every WAKE_STEP_MS or WAKE_STEP_UNITS
constexpr float TRAIL_MIN_SIZE=450.f;
constexpr float BOMB_THREAD=.55f;            // the thread against the glow's half-width
constexpr float FALL_SPARK=.05f,FALL_THROWN=2.6f;
constexpr float BOMB_GLOW_LOW=.85f,BOMB_HALO_LOW=.7f,BOMB_HALO_HIGH=1.3f,BOMB_GLOW_CLOSE=.1f;
constexpr float BOMB_THROB_REACH=2.6f,BOMB_THROB_LEVEL=.65f;
constexpr float TRAIL_GAIN=.5f;
constexpr float SHELL_CLEAR=1.3f;            // the eye nearer than this, in the glow's radii: the original glow
constexpr float DOME_FAR=3.f,DOME_CLOSE=1.6f;     // a dome this near the eye (in its radii) fades if it is also
constexpr float PLANE_CLEAR=2.f,PLANE_GONE=1.f;   // this near the plane of the surface it hit (see effect())
// The first game's laser haze, red to gold (weapon_fx.c laser_stops).
constexpr struct {float at;std::uint8_t rgb[3];} laser_stops[]={{0,{0,0,0}},{.06f,{19,0,0}},{.19f,{42,0,0}},{.31f,{57,0,0}},
    {.44f,{95,0,0}},{.56f,{130,0,0}},{.69f,{166,43,33}},{.81f,{204,128,57}},{.94f,{234,200,127}},{1,{248,232,176}}};
// The green laser haze (GpHazemfs, SHP 4975, texture hazgrn), sampled as the
// first game sampled its palettes: the texture's radial profile, position =
// 1 - radius, black at the rim (16 December 2026). Dark green through yellow-
// green to a pale gold centre, close to the first game's glow_green.
constexpr struct {float at;std::uint8_t rgb[3];} haze_green_stops[]={{0,{0,0,0}},{.06f,{0,17,0}},{.19f,{0,32,0}},{.31f,{8,48,0}},
    {.44f,{24,73,0}},{.56f,{45,96,7}},{.69f,{82,125,22}},{.81f,{132,159,41}},{.94f,{203,211,73}},{1,{243,219,105}}};

std::uint32_t hash(std::uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
float unit(std::uint32_t x){return float(hash(x)>>8)/16777216.f;}
float lerp(float a,float b,float t){return a+(b-a)*t;}
void rotation(std::uint32_t seed,float out[9]) {
    const float a=unit(seed)*TAU,b=unit(seed+1)*TAU,c=unit(seed+2)*TAU;
    const float ca=std::cos(a),sa=std::sin(a),cb=std::cos(b),sb=std::sin(b),cc=std::cos(c),sc=std::sin(c);
    const float r[9]={cb*cc,cb*sc,-sb, sa*sb*cc-ca*sc,sa*sb*sc+ca*cc,sa*cb, ca*sb*cc+sa*sc,ca*sb*sc-sa*cc,ca*cb};
    std::memcpy(out,r,sizeof r);
}
void roll(float angle,float out[9]) {
    const float c=std::cos(angle),s=std::sin(angle);
    const float r[9]={c,s,0,-s,c,0,0,0,1};
    std::memcpy(out,r,sizeof r);
}
void cross3(const float a[3],const float b[3],float out[3]) {
    out[0]=a[1]*b[2]-a[2]*b[1];out[1]=a[2]*b[0]-a[0]*b[2];out[2]=a[0]*b[1]-a[1]*b[0];
}
float normalise(float v[3]) {
    const float length=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    if(length>1e-9f){v[0]/=length;v[1]/=length;v[2]/=length;}
    return length;
}
void sphere_point(std::uint32_t seed,float out[3]) {
    const float z=unit(seed)*2.f-1.f,a=unit(seed+1)*TAU,r=std::sqrt(1.f-z*z);
    out[0]=r*std::cos(a);out[1]=r*std::sin(a);out[2]=z;
}
void dim(std::uint8_t rgb[3],float keep) {for(int k=0;k<3;++k)rgb[k]=std::uint8_t(float(rgb[k])*keep+.5f);}
float smooth01(float f) {return f<=0?0.f:f>=1?1.f:f*f*(3.f-2.f*f);}
// How large something is on the screen, as weapon_fx.c measures it: 0 while
// its half-width is under 5% of the screen's height, 1 from 18%.
float crowd_weight(float half_pixels,float screen_height) {
    if(!(screen_height>0))return 0;
    return smooth01((half_pixels/screen_height-.05f)/.13f);
}
// How large a bomb's fireball is on the screen (bomblet_weight): none while
// its half-width is under 12% of the screen's height, all of it from 45%.
float bomblet_weight(float half_pixels,float screen_height) {
    if(!(screen_height>0))return 0;
    return smooth01((half_pixels/screen_height-.12f)/.33f);
}
}

void RemasterEffects::configure(int level,int gamma) {
    enabled_=level>=1;medium_=level>=2;gamma_=gamma;built_=false;reset();
    // WOJ_EFFECTS_TRACE=1: one line on stderr when each effect is first drawn.
    const char* trace=std::getenv("WOJ_EFFECTS_TRACE");
    trace_=trace && *trace && *trace!='0';
}
void RemasterEffects::reset() {
    particles_.assign(PARTICLES,Particle{});events_.assign(EVENTS,Event{});
    thrown_.clear();seen_.clear();falls_.clear();blasts_.clear();fires_.clear();hits_.clear();old_hits_.clear();char_notes_.clear();last_now_=-1;
    lights_.clear();glare_=false;
}
void RemasterEffects::layer_colours() {
    if(built_)return;
    built_=true;
    auto build=[](const auto& stops,std::uint8_t out[256][3]) {
        const unsigned count=sizeof stops/sizeof *stops;
        for(unsigned i=0,k=0;i<256;++i) {
            const float at=float(i)/255.f;
            while(k+2<count && at>stops[k+1].at)++k;
            const float span=stops[k+1].at-stops[k].at,t=span>0?(at-stops[k].at)/span:0;
            for(unsigned c=0;c<3;++c) {
                const float a=stops[k].rgb[c],b=stops[k+1].rgb[c];
                out[i][c]=std::uint8_t(a+(b-a)*std::clamp(t,0.f,1.f)+.5f);
            }
        }
    };
    build(laser_stops,own_[0]);build(haze_green_stops,own_[1]);
    // The first game's Gamma Correction levels 6..20 are this game's -4..+10.
    adjusted_.assign((GP_FX_PALETTES+OWN_PALETTES)*256,{});
    std::uint8_t curve[256];
    const int level=gamma_+10;
    for(unsigned i=0;i<256;++i)curve[i]=std::uint8_t(i);
    if(level!=10) {
        const float power=1.f/(float(level)*.1f+.01f);
        for(unsigned i=0;i<256;++i)curve[i]=std::uint8_t(255.f*std::pow(float(i)/255.f,power)+.5f);
    }
    for(unsigned id=0;id<GP_FX_PALETTES+OWN_PALETTES;++id)for(unsigned i=0;i<256;++i)for(unsigned c=0;c<3;++c)
        adjusted_[id*256+i][c]=curve[id<GP_FX_PALETTES?gp_fx_palettes[id][i][c]:own_[id-GP_FX_PALETTES][i][c]];
}
const std::uint8_t (*RemasterEffects::palette(unsigned id) const)[3] {
    return reinterpret_cast<const std::uint8_t (*)[3]>(adjusted_[std::min(id,PALETTE_HAZE_GREEN)*256].data());
}
void RemasterEffects::colour_at(unsigned id,float heat,float gain,std::uint8_t out[3]) const {
    const std::uint8_t* c=palette(id)[unsigned(std::clamp(heat,0.f,1.f)*255.f+.5f)];
    for(int k=0;k<3;++k){const float v=c[k]*gain;out[k]=std::uint8_t(v<0?0:v>255?255:v+.5f);}
}

void RemasterEffects::begin(double now_ms,const GLdouble view[16]) {
    if(!enabled_)return;
    layer_colours();
    if(last_now_>=0 && now_ms+1<last_now_)reset();  // the clock went back: a new mission or a rewind
    now_=last_now_=now_ms;
    std::memcpy(view_,view,sizeof view_);
    // The eye in world space: the view is a rotation and a translation.
    for(int k=0;k<3;++k)eye_[k]=-(view[k*4]*view[12]+view[k*4+1]*view[13]+view[k*4+2]*view[14]);
    GLdouble projection[16];GLint viewport[4];
    glGetDoublev(GL_PROJECTION_MATRIX,projection);glGetIntegerv(GL_VIEWPORT,viewport);
    screen_height_=float(viewport[3]);
    pixels_per_unit_=float(viewport[3])*.5f*float(projection[5]);
    // Medium: this frame's lights (the last frame's were cast before the
    // effects) and its glare start empty.
    std::memcpy(projection_,projection,sizeof projection_);std::memcpy(viewport_,viewport,sizeof viewport_);
    lights_.clear();lights_time_=now_;glare_=false;
    thrown_.clear();bolts_.clear();
    old_hits_.swap(hits_);hits_.clear();
    for(auto it=seen_.begin();it!=seen_.end();)
        if(now_-it->second>2000)it=seen_.erase(it);else ++it;
    for(auto it=fires_.begin();it!=fires_.end();)
        if(now_-it->second.time>2000)it=fires_.erase(it);else ++it;
    blasts_.erase(std::remove_if(blasts_.begin(),blasts_.end(),[&](const Blast& b){return now_-b.born>BLAST_PART_MS;}),blasts_.end());
    // A fall's thread stays until its last point has cooled.
    falls_.erase(std::remove_if(falls_.begin(),falls_.end(),[&](const Fall& f){
        return now_-f.seen>FALLS[f.spec].thread_ms+200.;}),falls_.end());
}

void RemasterEffects::world_axis(const GLdouble m[16],int axis,float out[3]) const {
    // The modelview's column in eye space, back through the view's rotation.
    for(int k=0;k<3;++k)out[k]=float(view_[k*4]*m[axis*4]+view_[k*4+1]*m[axis*4+1]+view_[k*4+2]*m[axis*4+2]);
    normalise(out);
}

void RemasterEffects::world_at(const GLdouble m[16],double mesh_z,double out[3]) const {
    const double p[3]={m[12]+m[8]*mesh_z,m[13]+m[9]*mesh_z,m[14]+m[10]*mesh_z};
    for(int k=0;k<3;++k)out[k]=eye_[k]+view_[k*4]*p[0]+view_[k*4+1]*p[1]+view_[k*4+2]*p[2];
}

// ---------------------------------------------------------------- medium --
// What each effect casts on the world around it (weapon_fx.c light_at()): a
// light in a palette's colour at a heat, of a strength and reach. Several
// shapes of one hit stand in the same place and make one light: a light
// within 0.3 of the reach of another of nearly the same reach adds 0.3 of
// the weaker to the stronger.
void RemasterEffects::light_at(const double world[3],float radius,unsigned palette,float heat,float intensity,const float* vel) {
    if(!medium_ || !(intensity>.02f) || !(radius>1.f))return;
    std::uint8_t rgb[3];colour_at(palette,heat,1.f,rgb);
    const float colour[3]={rgb[0]/255.f*intensity,rgb[1]/255.f*intensity,rgb[2]/255.f*intensity};
    light_rgb(world,radius,colour,vel);
}
void RemasterEffects::light_rgb(const double world[3],float radius,const float rgb[3],const float* vel) {
    if(!medium_ || !(radius>1.f) || !std::isfinite(world[0]+world[1]+world[2]))return;
    for(auto& o:lights_) {
        const double d[3]={world[0]-o.world[0],world[1]-o.world[1],world[2]-o.world[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]>double(radius)*radius*.09 || o.radius>radius*2.f || radius>o.radius*2.f)continue;
        for(int q=0;q<3;++q)o.rgb[q]=o.rgb[q]>rgb[q]?o.rgb[q]+rgb[q]*.3f:rgb[q]+o.rgb[q]*.3f;
        o.radius=std::max(o.radius,radius);
        return;
    }
    if(lights_.size()>=LIGHTS)return;
    Light l{};std::memcpy(l.world,world,sizeof l.world);std::memcpy(l.rgb,rgb,sizeof l.rgb);l.radius=radius;
    if(vel)std::memcpy(l.vel,vel,sizeof l.vel);
    lights_.push_back(l);
}
// The screen rectangle of a box of half-width r around an eye-space point,
// clipped to the viewport; false when it is behind the near plane or off it.
static bool screen_box(const GLdouble pr[16],const GLint vp[4],const double e[3],double r,float out[4]) {
    if(pr[11]!=-1 || pr[3]!=0 || pr[7]!=0 || pr[15]!=0)return false;    // a perspective projection only
    const double near=pr[14]/(pr[10]-1.);
    const double ahead=-e[2];
    if(!(near>0) || ahead+r<=near)return false;
    float box[4]={1e30f,1e30f,-1e30f,-1e30f};
    const double z[2]={-std::max(ahead-r,near),-(ahead+r)};
    for(int c=0;c<8;++c) {
        const double x=e[0]+(c&1?r:-r),y=e[1]+(c&2?r:-r),w=-z[c>>2];
        const double cx=(pr[0]*x+pr[4]*y+pr[8]*z[c>>2]+pr[12])/w,cy=(pr[1]*x+pr[5]*y+pr[9]*z[c>>2]+pr[13])/w;
        const float sx=float(vp[0]+(cx*.5+.5)*vp[2]),sy=float(vp[1]+(cy*.5+.5)*vp[3]);
        box[0]=std::min(box[0],sx);box[1]=std::min(box[1],sy);box[2]=std::max(box[2],sx);box[3]=std::max(box[3],sy);
    }
    out[0]=std::max(box[0],float(vp[0]));out[1]=std::max(box[1],float(vp[1]));
    out[2]=std::min(box[2],float(vp[0]+vp[2]));out[3]=std::min(box[3],float(vp[1]+vp[3]));
    return out[2]>out[0] && out[3]>out[1];
}
// A hot layer (GP_FX_LAYER_GLARE) drawn at GLARE_GAIN: the glare covers its rectangle.
void RemasterEffects::note_glare(const double eye[3],double radius) {
    float box[4];
    if(!screen_box(projection_,viewport_,eye,radius,box))return;
    if(!glare_){std::memcpy(glare_box_,box,sizeof box);glare_=true;return;}
    glare_box_[0]=std::min(glare_box_[0],box[0]);glare_box_[1]=std::min(glare_box_[1],box[1]);
    glare_box_[2]=std::max(glare_box_[2],box[2]);glare_box_[3]=std::max(glare_box_[3],box[3]);
}
bool RemasterEffects::glare_rect(int out[4]) const {
    if(!medium_ || !glare_)return false;
    out[0]=int(std::floor(glare_box_[0]));out[1]=int(std::floor(glare_box_[1]));
    out[2]=int(std::ceil(glare_box_[2]));out[3]=int(std::ceil(glare_box_[3]));
    return out[2]>out[0] && out[3]>out[1];
}
// weapon_fx.c gp_weapon_fx_lights_apply(): the strongest on the screen first,
// brightness times the square of the radius as the camera sees it.
unsigned RemasterEffects::cast_lights(double now_ms,const GLdouble view[16],const GLdouble projection[16],const GLint viewport[4],
                                      CastLight out[CAST_LIGHTS],int rect[4]) const {
    if(!medium_ || lights_.empty())return 0;
    const double moved=now_ms-lights_time_;
    if(!(moved>=0) || moved>LIGHT_STALE_MS)return 0;
    struct Seen {double eye[3];float score;const Light* light;};
    Seen seen[LIGHTS];unsigned n=0;
    for(const auto& l:lights_) {
        double w[3];for(int k=0;k<3;++k)w[k]=l.world[k]+double(l.vel[k])*moved;
        Seen s{};s.light=&l;
        for(int k=0;k<3;++k)s.eye[k]=view[k]*w[0]+view[4+k]*w[1]+view[8+k]*w[2]+view[12+k];
        float box[4];
        if(!screen_box(projection,viewport,s.eye,l.radius,box))continue;
        const double depth=std::max(-s.eye[2],double(l.radius)*.25);
        const float across=float(l.radius/depth);
        s.score=(l.rgb[0]+l.rgb[1]+l.rgb[2])*across*across;
        if(s.score>0 && n<LIGHTS)seen[n++]=s;
    }
    std::sort(seen,seen+n,[](const Seen& a,const Seen& b){return a.score>b.score;});
    const unsigned used=std::min(n,CAST_LIGHTS);
    float area[4]={1e30f,1e30f,-1e30f,-1e30f};
    for(unsigned i=0;i<used;++i) {
        const auto& s=seen[i];
        float box[4];screen_box(projection,viewport,s.eye,s.light->radius,box);
        area[0]=std::min(area[0],box[0]);area[1]=std::min(area[1],box[1]);area[2]=std::max(area[2],box[2]);area[3]=std::max(area[3],box[3]);
        for(int k=0;k<3;++k){out[i].position[k]=float(s.eye[k]);out[i].colour[k]=s.light->rgb[k];}
        out[i].position[3]=s.light->radius;
    }
    if(!used)return 0;
    rect[0]=int(std::floor(area[0]));rect[1]=int(std::floor(area[1]));rect[2]=int(std::ceil(area[2]));rect[3]=int(std::ceil(area[3]));
    return rect[2]>rect[0] && rect[3]>rect[1]?used:0;
}

// --------------------------------------------------------------- meshes --
// weapon_fx.c emit(): shade one layer of a baked mesh for where the eye is
// and draw it additively. A vertex without heat, or facing away, is black and
// a triangle with three black corners is dropped.
bool RemasterEffects::emit(int asset_id,int detail,unsigned index,float progress,int palette_id,float level) {
    const gp_fx_asset& asset=gp_fx_assets[detail][asset_id];
    const gp_fx_layer& layer=asset.layer[index];
    const unsigned frames=asset.frames,count=layer.vertices;
    float at=asset.loop?progress*float(frames):progress*float(frames-1);
    unsigned f0=unsigned(std::floor(at)),f1;float mix=at-std::floor(at);
    if(asset.loop){f0%=frames;f1=(f0+1)%frames;}
    else{if(f0>=frames-1){f0=frames-1;mix=0;}f1=f0+1<frames?f0+1:f0;}
    const std::int16_t *p0=layer.positions+std::size_t(f0)*count*3,*p1=layer.positions+std::size_t(f1)*count*3;
    const std::uint8_t *h0=layer.heat+std::size_t(f0)*count,*h1=layer.heat+std::size_t(f1)*count;
    const std::int8_t *n0=layer.normals?layer.normals+std::size_t(f0)*count*3:nullptr,*n1=layer.normals?layer.normals+std::size_t(f1)*count*3:nullptr;
    const auto* table=palette(unsigned(palette_id));
    const bool cold_is_black=!(table[0][0]|table[0][1]|table[0][2]);
    // The eye in mesh units: the inverse of the modelview's 3x3 applied to
    // minus its translation.
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const double a=m[0],b=m[4],c=m[8],d=m[1],e=m[5],f=m[9],g=m[2],h=m[6],k=m[10];
    const double det=a*(e*k-f*h)-b*(d*k-f*g)+c*(d*h-e*g);
    if(!(std::fabs(det)>1e-30))return false;
    const double inv[9]={(e*k-f*h)/det,(c*h-b*k)/det,(b*f-c*e)/det,(f*g-d*k)/det,(a*k-c*g)/det,(c*d-a*f)/det,
                         (d*h-e*g)/det,(b*g-a*h)/det,(a*e-b*d)/det};
    float eye[3];
    for(int r=0;r<3;++r)eye[r]=float(-(inv[r*3]*m[12]+inv[r*3+1]*m[13]+inv[r*3+2]*m[14]));
    const float away[3]={eye[0]-layer.centre[0],eye[1]-layer.centre[1],eye[2]-layer.centre[2]};
    const float distance=std::sqrt(away[0]*away[0]+away[1]*away[1]+away[2]*away[2]);
    // A camera inside a glow sees its far wall: both sides are lit there.
    const bool within=!(layer.flags&GP_FX_LAYER_OUTSIDE) && distance<layer.radius;
    float turn[9]{};
    const bool facing_viewer=(layer.shade==GP_FX_SHADE_ORB || (layer.flags&GP_FX_LAYER_BILLBOARD)) && distance>1e-3f;
    if(facing_viewer) {
        float *x=turn,*y=turn+3,*z=turn+6;
        for(int q=0;q<3;++q)z[q]=away[q]/distance;
        x[0]=z[2];x[1]=0;x[2]=-z[0];
        float length=std::sqrt(x[0]*x[0]+x[2]*x[2]);
        if(length<1e-3f){x[0]=0;x[1]=-z[2];x[2]=z[1];length=std::sqrt(x[1]*x[1]+x[2]*x[2]);}
        for(int q=0;q<3;++q)x[q]/=length;
        y[0]=z[1]*x[2]-z[2]*x[1];y[1]=z[2]*x[0]-z[0]*x[2];y[2]=z[0]*x[1]-z[1]*x[0];
    }
    const int shade=layer.shade;
    const bool radial=layer.flags&GP_FX_LAYER_RADIAL,fade=layer.flags&GP_FX_LAYER_FADE;
    const float gain=layer.gain*level,power=layer.power,floor_level=layer.floor,scale=layer.scale;
    positions_.resize(std::size_t(count)*3);colours_.resize(std::size_t(count)*4);
    unsigned lit=0;
    for(unsigned i=0;i<count;++i) {
        float v[3]={lerp(p0[i*3],p1[i*3],mix)*scale,lerp(p0[i*3+1],p1[i*3+1],mix)*scale,lerp(p0[i*3+2],p1[i*3+2],mix)*scale};
        if(facing_viewer) {
            const float l[3]={v[0]-layer.centre[0],v[1]-layer.centre[1],v[2]-layer.centre[2]};
            for(int q=0;q<3;++q)v[q]=layer.centre[q]+l[0]*turn[q]+l[1]*turn[3+q]+l[2]*turn[6+q];
        }
        std::memcpy(&positions_[i*3],v,sizeof v);
        std::uint8_t* rgb=&colours_[i*4];rgb[0]=rgb[1]=rgb[2]=0;rgb[3]=255;
        const float heat=lerp(h0[i],h1[i],mix);
        if(cold_is_black && heat<.5f)continue;
        float fall=1;
        if(shade!=GP_FX_SHADE_FLAT) {
            float n[3];
            if(shade==GP_FX_SHADE_NORMAL){for(int q=0;q<3;++q)n[q]=lerp(n0[i*3+q],n1[i*3+q],mix);}
            else {
                for(int q=0;q<3;++q)n[q]=v[q]-layer.centre[q];
                if(shade==GP_FX_SHADE_AXIS)n[2]=0;
            }
            const float to[3]={eye[0]-v[0],eye[1]-v[1],eye[2]-v[2]};
            float dot=n[0]*to[0]+n[1]*to[1]+n[2]*to[2];
            if(within && dot<0)dot=-dot;
            if(!(dot>0))continue;
            const float lengths=(n[0]*n[0]+n[1]*n[1]+n[2]*n[2])*(to[0]*to[0]+to[1]*to[1]+to[2]*to[2]);
            if(!(lengths>0))continue;
            if(radial) {
                const float cosine2=std::min(1.f,dot*dot/lengths);
                fall=1.f-std::sqrt(1.f-cosine2);
                if(power!=1.f)fall=std::pow(fall,power);
            } else {
                const float facing=std::min(1.f,dot/std::sqrt(lengths));
                fall=floor_level+(1.f-floor_level)*(power==1.f?facing:std::pow(facing,power));
            }
            if(!(fall>0))continue;
        }
        const std::uint8_t* colour=table[unsigned(std::min(255.f,(fade?heat:heat*fall)+.5f))];
        const float light=fade?gain*fall:gain;
        for(int q=0;q<3;++q){const float value=colour[q]*light;rgb[q]=std::uint8_t(value<0?0:value>255?255:value+.5f);}
        lit|=rgb[0]|rgb[1]|rgb[2];
    }
    if(!lit)return true;
    indices_.clear();
    for(unsigned t=0;t<layer.triangles;++t) {
        const std::uint16_t* tri=layer.indices+t*3;
        const auto* ca=&colours_[tri[0]*4];const auto* cb=&colours_[tri[1]*4];const auto* cc=&colours_[tri[2]*4];
        if(!(ca[0]|ca[1]|ca[2]|cb[0]|cb[1]|cb[2]|cc[0]|cc[1]|cc[2]))continue;
        indices_.insert(indices_.end(),tri,tri+3);
    }
    if(indices_.empty())return true;
    // Medium: a hot layer drives the bloom past its ordinary range (glare).
    scene_gl::emission_override(medium_ && (layer.flags&GP_FX_LAYER_GLARE)?GLARE_GAIN:layer.bloom);
    glVertexPointer(3,GL_FLOAT,0,positions_.data());
    glColorPointer(4,GL_UNSIGNED_BYTE,0,colours_.data());
    glDrawElements(GL_TRIANGLES,GLsizei(indices_.size()),GL_UNSIGNED_SHORT,indices_.data());
    stats_.triangles+=indices_.size()/3;
    return true;
}

// weapon_fx.c draw_asset(): each layer at the detail its own size on the
// screen calls for, in its palette and light.
bool RemasterEffects::draw_asset(int asset_id,float progress,unsigned skip,int from,int to,const float* levels) {
    const gp_fx_asset& asset=gp_fx_assets[0][asset_id];
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const float across=float(std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]));
    const float depth=float(-m[14]);
    const float unit_px=depth>asset.radius*across?pixels_per_unit_*across/depth:0;
    // Additive, depth-tested and not written to depth, whatever the caller had.
    const GLboolean cull=glIsEnabled(GL_CULL_FACE),blend=glIsEnabled(GL_BLEND);
    GLboolean depth_mask=GL_TRUE;glGetBooleanv(GL_DEPTH_WRITEMASK,&depth_mask);
    glDisable(GL_CULL_FACE);
    scene_gl::disable(GL_TEXTURE_2D);
    scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);glDepthMask(GL_FALSE);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    bool ok=true,glare=false;
    for(unsigned i=0;i<asset.layers && ok;++i) {
        if(skip>>i&1)continue;
        const float level=levels && i<unsigned(LAYER_SLOTS)?levels[i]:1.f;
        if(!(level>0))continue;
        glare=glare || (asset.layer[i].flags&GP_FX_LAYER_GLARE);
        int detail=0;
        if(unit_px>0) {
            const float pixels=asset.layer[i].radius*unit_px;
            detail=pixels>=NEAR_PIXELS?0:pixels>=MIDDLE_PIXELS?1:2;
        }
        const int own=gp_fx_assets[detail][asset_id].layer[i].palette;
        ok=emit(asset_id,detail,i,progress,own==from?to:own,level);
    }
    glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
    if(medium_ && glare && ok) {
        const double centre[3]={m[12],m[13],m[14]};
        note_glare(centre,double(asset.radius)*across);
    }
    if(cull)glEnable(GL_CULL_FACE);
    if(!blend)scene_gl::disable(GL_BLEND);
    glDepthMask(depth_mask);
    scene_gl::emission_override(-1);
    ++stats_.effects;
    return ok;
}

bool RemasterEffects::effect(const MeshEffect& e,int model,bool camera_facing) {
    if(!enabled_ || e.weapon_fx==WeaponFx::none)return false;
    const auto kind=e.weapon_fx;
    const int duration=std::max(1,e.duration);
    const double age=std::clamp(now_-double(e.start)-double(e.delay),0.,double(duration));
    const float progress=float(age/duration);
    const int scale=e.scale(unsigned(age));
    int asset=-1,from=-1,to=-1;unsigned skip=0;float size=1;
    float levels[LAYER_SLOTS];std::fill(std::begin(levels),std::end(levels),1.f);
    float spin[9]={1,0,0,0,1,0,0,0,1};
    const std::uint32_t seed=hash(e.fx_serial*2654435761u+0x9e37u);
    enum {NONE,SPIKE,FIRE,THROWN} after=NONE;
    const bool hit=kind==WeaponFx::cannon || kind==WeaponFx::laser;
    if((model==5020 || model==5021) && hit) {
        // A cannon or laser hit's spike: gold (GpSpike1) or pink-white (GpSpike2).
        asset=GP_FX_ASSET_SPIKE;from=GP_FX_PALETTE_SPARK_PINK;to=model==5020?GP_FX_PALETTE_SPARK_GOLD:GP_FX_PALETTE_SPARK_PINK;
        roll(unit(seed)*TAU,spin);after=SPIKE;
        if(kind==WeaponFx::laser){for(int i=0;i<4;++i)levels[i]*=LASER_SPIKE;skip|=1u<<4;}
    } else if(model==4972 && (kind==WeaponFx::cannon || kind==WeaponFx::explosive)) {
        asset=GP_FX_ASSET_IMPACT_HAZE;size=SIZE_DOME;
    } else if(model==4978 && kind==WeaponFx::cannon) {
        // The haze of a cannon hit on a craft: the impact dome.
        asset=GP_FX_ASSET_IMPACT_HAZE;size=SIZE_DOME;
    } else if(model==4978 && (kind==WeaponFx::explosive || kind==WeaponFx::muzzle)) {
        // A launch's haze, or a blast's glows: no ignition of its own in a blast.
        asset=GP_FX_ASSET_LAUNCH_PUFF;size=SIZE_HAZEEXP;rotation(seed,spin);
        if(e.start_scale>EXPLOSION_HAZE_SCALE)skip|=1u<<2;
    } else if(model==4973 && kind==WeaponFx::laser) {
        asset=GP_FX_ASSET_IMPACT_HAZE;from=GP_FX_PALETTE_HAZE;to=PALETTE_LASER;size=BURST_HAZE_SIZE;levels[0]*=LASER_HAZE;
    } else if(model==4975 && kind==WeaponFx::laser && e.end_scale<e.start_scale) {
        // Laser 12's green haze: the dome in hazgrn's own colours.
        asset=GP_FX_ASSET_IMPACT_HAZE;from=GP_FX_PALETTE_HAZE;to=PALETTE_HAZE_GREEN;size=BURST_HAZE_SIZE;
    } else if(model==4977 && (kind==WeaponFx::laser || kind==WeaponFx::explosive) && e.end_scale<e.start_scale) {
        asset=GP_FX_ASSET_IMPACT_HAZE;from=GP_FX_PALETTE_HAZE;to=GP_FX_PALETTE_HAZE_BLUE;size=BURST_HAZE_SIZE;
    } else if(model>=4957 && model<=4969 && kind==WeaponFx::explosive) {
        asset=GP_FX_ASSET_FIRECLOUD;size=SIZE_EXP01;rotation(seed+4*977u,spin);after=FIRE;
    } else if(model>=4942 && model<=4956 && kind==WeaponFx::explosive) {
        asset=GP_FX_ASSET_FIREBALL;size=SIZE_EXP2;rotation(seed+977u,spin);after=FIRE;
    } else if(model==5023 && hit) {
        // The star-shaped bits a hit throws, upright as the sprite is.
        asset=GP_FX_ASSET_MOTE;skip=1u<<0|1u<<2;to=GP_FX_PALETTE_MOTE;size=SIZE_PART2;after=THROWN;
        if(kind==WeaponFx::laser) {
            GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
            const float distance=float(std::sqrt(m[12]*m[12]+m[13]*m[13]+m[14]*m[14]));
            if(distance>1)levels[1]*=1.f-LASER_BIT_CLOSE*crowd_weight(pixels_per_unit_*SPRITE_HALF*size*e.start_scale/256.f/distance,screen_height_);
        }
    } else if(kind==WeaponFx::explosive && e.budgeted && (model==4981 || model==4982 || model==4987 || model==4993)) {
        // Glows a blast throws: the round glow without its halo, in the glow's colours.
        asset=GP_FX_ASSET_MOTE;skip=1u<<1|1u<<2;from=GP_FX_PALETTE_GLOW_VIOLET;size=SIZE_GLOW;rotation(seed,spin);after=THROWN;
        to=model==4981?GP_FX_PALETTE_GLOW:model==4982?GP_FX_PALETTE_GLOW_GREEN:model==4987?GP_FX_PALETTE_GLOW_AMBER:GP_FX_PALETTE_GLOW_VIOLET;
    } else if(kind==WeaponFx::trail && model==4993) {
        // The glows a missile drops along its path (GpGlowwp, white-violet), with their halo.
        asset=GP_FX_ASSET_MOTE;skip=1u<<1;size=SIZE_GLOW;rotation(seed,spin);
    } else return false;
    (void)camera_facing;
    if(scale<=0)return true;
    const double origin[3]={e.origin.x,e.origin.y,e.origin.z};
    GLdouble placed[16];glGetDoublev(GL_MODELVIEW_MATRIX,placed);
    const float first_size=float(e.start_scale)/256.f;
    auto [seen,fresh]=seen_.try_emplace(e.fx_serial,now_);
    seen->second=now_;
    if(fresh && trace_)
        std::cerr<<"[effects] "<<gp_fx_assets[0][asset].name<<" for SHP "<<model<<" at clock "<<long(now_)
                 <<", "<<long(std::sqrt(placed[12]*placed[12]+placed[13]*placed[13]+placed[14]*placed[14]))<<" units from the eye\n";
    // A laser's haze is noted where it stands (even where it fades at close
    // range), so the spike there knows whose it is and pops in its colours.
    if(asset==GP_FX_ASSET_IMPACT_HAZE && kind==WeaponFx::laser)
        hit_note(origin,gp_fx_assets[0][asset].radius*size*first_size,HIT_LASER_DOME,to);
    if(fresh && after==SPIKE) {
        float normal[3];world_axis(placed,2,normal);
        if(kind==WeaponFx::laser)spawn_laser_hit(origin,normal,first_size,seed);
        else if(event_new(EVENT_SPIKE,origin,1200.f*first_size,120))spawn_impact(origin,normal,IMPACT_SIZE*first_size,unsigned(to),seed);
    }
    // A bomb's blast: its aftermath starts with its dome (the first game's
    // haze), on the surface the dome stands on. Its fire cloud and fireballs
    // leave no explosion of their own; the fireballs that run out along the
    // ground leave small fires behind them (blast_fire).
    if(fresh && e.bomb_blast && asset==GP_FX_ASSET_IMPACT_HAZE) {
        const unsigned spec=e.bomb_blast-1u;
        float normal[3];world_axis(placed,2,normal);
        if(normalise(normal)>.5f && event_new(EVENT_BLAST,origin,BOMBS[spec].reach*.2f,BOMBS[spec].scorch_ms)) {
            Blast b;std::memcpy(b.origin,origin,sizeof b.origin);std::memcpy(b.normal,normal,sizeof b.normal);
            b.spec=std::uint8_t(spec);b.born=now_;blasts_.push_back(b);
            spawn_bomb(b,seed);
            CharNote note{};std::memcpy(note.origin,origin,sizeof note.origin);std::memcpy(note.normal,normal,sizeof note.normal);
            note.seed=seed;note.spec=std::uint8_t(spec);note.blast=true;char_notes_.push_back(note);
            if(trace_)std::cerr<<"[effects] BLAST "<<(spec?"BMB-1000":"BMB-500")<<" at clock "<<long(now_)<<"\n";
        }
    }
    if(e.bomb_blast && asset==GP_FX_ASSET_FIREBALL)blast_fire(e.fx_serial,placed);
    const bool blast_known=e.bomb_blast && std::any_of(blasts_.begin(),blasts_.end(),[&](const Blast& b){
        const double d[3]={origin[0]-b.origin[0],origin[1]-b.origin[1],origin[2]-b.origin[2]};
        return d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(BLAST_PART_REACH)*BLAST_PART_REACH;});
    if(fresh && after==FIRE && !blast_known) {
        const float blast=explosion_size(model,e.start_scale);
        // A missile's blast on a wall or street: its explosion stands over
        // its scorch, lifted off the surface as a bomb's blast lifts its own
        // (docs/MARKS-DESIGN.md#missile-scorch).
        double at[3]={origin[0],origin[1],origin[2]};
        if(e.surface_blast) {
            const double n[3]={e.surface_normal.x,e.surface_normal.y,e.surface_normal.z},lift=double(cooling::EXPLOSION_LIFT*blast);
            at[0]=e.blast_at.x+n[0]*lift;at[1]=e.blast_at.y+n[1]*lift;at[2]=e.blast_at.z+n[2]*lift;
        }
        if(event_new(EVENT_FIRE,at,SPRITE_HALF*size*first_size,400))spawn_explosion(at,blast,seed);
    }
    if(after==THROWN && (e.velocity[0] || e.velocity[1] || e.velocity[2])) {
        Thrown t;std::memcpy(t.origin,origin,sizeof origin);
        for(int k=0;k<3;++k)t.vel[k]=float(e.velocity[k])/256.f;   // units per millisecond
        t.size=SPRITE_HALF*size*float(scale)/256.f;t.heat=1.f-progress;t.palette=std::uint8_t(to>=0?to:GP_FX_PALETTE_GLOW_VIOLET);
        t.laser=kind==WeaponFx::laser;
        thrown_.push_back(t);
    }
    // A dome stands on the surface it hit, centred on it, and the depth
    // buffer cuts it in a circle where it goes into that surface. Seen from
    // close by and from near that surface (flying beside the wall or low over
    // the street it hit) the circle runs right across the dome's bright inside
    // and across the view as one long hard curve. There the dome fades: by how
    // near the eye is to its centre (from DOME_FAR radii in to DOME_CLOSE) and
    // to the surface's plane (from PLANE_CLEAR radii in to PLANE_GONE). A dome
    // seen from far off, or from well above the surface, is whole. (The
    // original's flat sprite is cut there too, but it is small and uneven.)
    if(asset==GP_FX_ASSET_IMPACT_HAZE && (e.normal.x || e.normal.y || e.normal.z)) {
        const float reach=gp_fx_assets[0][asset].radius*size*float(scale)/256.f;
        const double n[3]={view_[0]*e.normal.x+view_[4]*e.normal.y+view_[8]*e.normal.z,
                           view_[1]*e.normal.x+view_[5]*e.normal.y+view_[9]*e.normal.z,
                           view_[2]*e.normal.x+view_[6]*e.normal.y+view_[10]*e.normal.z};
        const double length=std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
        const float d=float(std::sqrt(placed[12]*placed[12]+placed[13]*placed[13]+placed[14]*placed[14]));
        const float plane=length>1e-9?float(std::fabs(n[0]*placed[12]+n[1]*placed[13]+n[2]*placed[14])/length):d;
        if(reach>0) {
            const float close=1.f-smooth01((d/reach-DOME_CLOSE)/(DOME_FAR-DOME_CLOSE));
            const float beside=1.f-smooth01((plane/reach-PLANE_GONE)/(PLANE_CLEAR-PLANE_GONE));
            const float keep=1.f-close*beside;
            if(trace_)std::cerr<<"[effects-dome] SHP "<<model<<" clock "<<long(now_)<<" reach "<<reach<<" centre "<<d<<" plane "<<plane<<" keep "<<keep<<"\n";
            if(!(keep>0))return true;
            for(auto& l:levels)l*=keep;
        }
    }
    float pop=0,share=1;int pop_palette=int(PALETTE_LASER);
    const float eye_distance=std::max(1.f,float(std::sqrt(placed[12]*placed[12]+placed[13]*placed[13]+placed[14]*placed[14])));
    if(after==SPIKE && kind==WeaponFx::laser) {
        // A laser hit's spike pops with light in the laser's own haze colours,
        // shared among the overlapping hits of a stream, and less of it where
        // it is large on the screen (weapon_fx.c LASER_POP).
        hits_near(old_hits_,origin,0,HIT_LASER_DOME,&pop_palette);hits_near(hits_,origin,0,HIT_LASER_DOME,&pop_palette);
        share=std::pow(crowd(origin,LASER_CROWD,HIT_LASER_POP),LASER_POP_SHARE);
        const float near_by=crowd_weight(pixels_per_unit_*LASER_POP_RADIUS*first_size/eye_distance,screen_height_);
        pop=LASER_POP*share*(1.f-LASER_POP_CLOSE*near_by);
    }
    // Medium: a hit lights the wall around it from a little off the surface
    // (1,400 of the spike's units out along it), a laser's in its haze's
    // colours (the first game's are red) and shared as its pop is.
    if(medium_ && after==SPIKE) {
        float normal[3];world_axis(placed,2,normal);
        const double out=1400.*double(scale)/256.*size;
        const double at[3]={origin[0]+normal[0]*out,origin[1]+normal[1]*out,origin[2]+normal[2]*out};
        if(kind==WeaponFx::laser)light_at(at,LASER_HIT_REACH*first_size,unsigned(pop_palette),.8f,LASER_HIT_LIGHT*(1.f-progress)*share);
        else light_at(at,6500.f*first_size,unsigned(to),.85f,.9f*(1.f-progress));
    }
    if(model==4977 && kind==WeaponFx::explosive) {
        // A Starburst's burst dome, large on the screen: BURST_CLOSE of its
        // light, shared with the others of its salvo.
        const float reach=gp_fx_assets[0][asset].radius*size*float(scale)/256.f;
        const float share=crowd(origin,reach,HIT_BURST_HAZE),weight=crowd_weight(pixels_per_unit_*reach/eye_distance,screen_height_);
        if(weight>0)for(auto& l:levels)l*=1.f-weight*(1.f-BURST_CLOSE*share);
    }
    // A fireball of a bomb's blast stands among the others of it.
    const float among=e.bomb_blast && asset==GP_FX_ASSET_FIREBALL?crowd(origin,SPRITE_HALF*first_size,HIT_FIREBALL):1.f;
    if(medium_ && asset==GP_FX_ASSET_FIREBALL) {
        // Its light: as wide as three sprites of its size (up to twice its
        // first), cooling as it goes; one of a blast's shares a bomblet's.
        const float grown=std::min(float(scale)/256.f,first_size*2.f)*size;
        light_at(origin,SPRITE_HALF*3.f*grown,GP_FX_PALETTE_FIRE,.78f-.4f*progress,
                 (e.bomb_blast?BOMBLET_LIGHT*among:1.f)*1.5f*std::pow(1.f-progress,1.3f));
    }
    if(e.bomb_blast && asset==GP_FX_ASSET_FIREBALL) {
        // One of a bomb's blast, large on the screen: the parts beyond the
        // original's frames keep BLAST_EXTRA_CLOSE, shared among the fireballs it stands with.
        const float near_by=bomblet_weight(2.5f*pixels_per_unit_*SPRITE_HALF*size*float(scale)/256.f/eye_distance,screen_height_);
        if(near_by>0)for(int i=3;i<LAYER_SLOTS;++i)levels[i]*=1.f-near_by*(1.f-BLAST_EXTRA_CLOSE*std::sqrt(among));
    }
    // A 500 kg bomb's blast sends one ripple out along the surface: the shock
    // ring's mesh in the haze's colour, from 0.25 to 1.5 of the blast's reach
    // in 650 ms, eased out and fading. Seen from near its own plane it is
    // flattened and dimmed as the shock ring is; large on the screen its soft
    // band carries it and its edge fades.
    if(e.bomb_blast==1 && asset==GP_FX_ASSET_IMPACT_HAZE && age<BOMBS[0].ripple_ms) {
        const float ripple=float(age)/BOMBS[0].ripple_ms,eased=1.f-(1.f-ripple)*(1.f-ripple);
        const float radius=BOMBS[0].reach*(BLAST_RIPPLE_FROM+(BLAST_RIPPLE_TO-BLAST_RIPPLE_FROM)*eased);
        const float away=float(std::sqrt(placed[12]*placed[12]+placed[13]*placed[13]+placed[14]*placed[14]));
        float axis[3]={float(placed[8]),float(placed[9]),float(placed[10])};
        if(normalise(axis)>1e-6f && away>1.f) {
            const float facing=std::fabs(float(axis[0]*placed[12]+axis[1]*placed[13]+axis[2]*placed[14]))/away/SHOCK_GRAZE;
            float lit=BLAST_RIPPLE_LEVEL,flat=1.f;
            if(facing<1.f){flat=SHOCK_EDGE_DEPTH+(1.f-SHOCK_EDGE_DEPTH)*facing;lit*=SHOCK_EDGE_LEVEL+(1.f-SHOCK_EDGE_LEVEL)*facing;}
            const float wide=crowd_weight(pixels_per_unit_*radius/away,screen_height_);
            float each[LAYER_SLOTS];std::fill(std::begin(each),std::end(each),0.f);
            each[0]=lit*RIPPLE_BAND;each[1]=lit*(1.f-RIPPLE_EDGE_CLOSE*wide);
            // The dome's frame carries the effect's own scale: take it out.
            const float own=std::sqrt(float(placed[0]*placed[0]+placed[1]*placed[1]+placed[2]*placed[2]));
            const double ring=radius/RIPPLE_RADIUS/std::max(1e-6f,own);
            glPushMatrix();glScaled(ring,ring,ring*flat);
            draw_asset(GP_FX_ASSET_SHOCK,ripple,1u<<2,GP_FX_PALETTE_SHOCK,GP_FX_PALETTE_HAZE,each);
            glPopMatrix();
        }
    }
    const GLfloat turn[16]={spin[0],spin[1],spin[2],0,spin[3],spin[4],spin[5],0,spin[6],spin[7],spin[8],0,0,0,0,1};
    glPushMatrix();
    glMultMatrixf(turn);
    const double s=double(scale)/256.*size;
    glScaled(s,s,s);
    const bool ok=draw_asset(asset,progress,skip,from,to,levels);
    if(ok && pop>.01f) {
        // The pop: the spike's own fifth layer, in the haze's colours.
        float lit[LAYER_SLOTS];std::fill(std::begin(lit),std::end(lit),0.f);lit[4]=pop;
        draw_asset(GP_FX_ASSET_SPIKE,progress,0xfu,GP_FX_PALETTE_SPARK_PINK,pop_palette,lit);
    }
    glPopMatrix();
    if(!ok)std::cerr<<"[effects] "<<gp_fx_assets[0][asset].name<<" could not be drawn; the original is used\n";
    return ok;
}

bool RemasterEffects::missile_flame(int model,int scale,std::uint32_t seed) {
    if(!enabled_ || scale<=0)return false;
    int to;
    switch(model) {
    case 4981:to=GP_FX_PALETTE_GLOW;break;
    case 4982:to=GP_FX_PALETTE_GLOW_GREEN;break;
    case 4983:to=GP_FX_PALETTE_GLOW_BLUE;break;
    case 4984:to=GP_FX_PALETTE_GLOW_PINK;break;
    case 4987:to=GP_FX_PALETTE_GLOW_AMBER;break;
    default:return false;
    }
    const float t=float(std::fmod(now_,8192.)),phase=unit(seed)*TAU;
    const float progress=float(std::fmod(std::fmod(now_,4096.)/260.+unit(seed),1.));
    // The halo, the nozzle and the corona flicker unevenly on the game clock.
    const float flicker=1.f+.11f*std::sin(t*.031f+phase)+.08f*std::sin(t*.071f+2.f*phase)+.05f*std::sin(t*.113f);
    float levels[LAYER_SLOTS];
    for(int i=0;i<LAYER_SLOTS;++i)levels[i]=i>=2?flicker:1.f;
    glPushMatrix();
    const double s=double(scale)/256.*SIZE_GLOW;
    glScaled(s,s,s);
    const bool ok=draw_asset(GP_FX_ASSET_MISSILE_FLAME,progress,0,GP_FX_PALETTE_GLOW,to,levels);
    glPopMatrix();
    return ok;
}

// The orbital enemy cannon's rounds (GpNewLaser, GpNewLaserGreen,
// GpNewLaserBlue, SHP 5055-5057, at scale 70) as the first game's bolt mesh,
// drawn in the shape's own frame. The red one is the first game's LASER bolt
// in the engine glow's colours, its shimmer running out and back every 0.3 s
// over the hottest 0.35 of the mesh's cooling; the green and blue ones are its
// Starburst bolts, their shimmer running over 0.25-0.85 every 1.2 s
// (weapon_fx.c GP_FX_LASER and GP_FX_BOLT).
bool RemasterEffects::orbital_bolt(int model,std::uint32_t seed,const float velocity[3]) {
    if(!enabled_ || model<5055 || model>5057)return false;
    const float spin_phase=unit(seed);
    float progress;int to;
    if(model==5055) {
        const float phase=float(std::fmod(std::fmod(now_,3600.)/300.+spin_phase,1.));
        progress=.35f*(phase<.5f?phase*2.f:2.f-phase*2.f);to=GP_FX_PALETTE_GLOW;
    } else {
        const float phase=float(std::fmod(std::fmod(now_,4096.)/600.+spin_phase,1.));
        progress=.25f+.6f*(phase<.5f?phase*2.f:2.f-phase*2.f);to=model==5056?GP_FX_PALETTE_GLOW_GREEN:GP_FX_PALETTE_GLOW_BLUE;
    }
    float spin[9];roll(spin_phase*TAU,spin);
    const GLfloat turn[16]={spin[0],spin[1],spin[2],0,spin[3],spin[4],spin[5],0,spin[6],spin[7],spin[8],0,0,0,0,1};
    glPushMatrix();glMultMatrixf(turn);
    const bool ok=draw_asset(GP_FX_ASSET_BOLT,progress,0,GP_FX_PALETTE_GLOW_GREEN,to,nullptr);
    glPopMatrix();
    if(ok && medium_ && model==5055) {
        // Medium: the red round carries the first game's laser bolt light
        // (red-gold, flickering); the green and blue rounds, as its bolts, none.
        GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
        double at[3];world_at(m,0,at);
        const float t=float(std::fmod(now_,8192.)),turn=spin_phase*TAU;
        const float flicker=1.f+.1f*std::sin(t*.053f+turn)+.06f*std::sin(t*.127f+2.f*turn);
        light_at(at,LASER_LIGHT_REACH,GP_FX_PALETTE_GLOW,.72f,LASER_LIGHT_LEVEL*flicker,velocity);
    }
    if(!ok)std::cerr<<"[effects] "<<gp_fx_assets[0][GP_FX_ASSET_BOLT].name<<" could not be drawn; the original is used\n";
    return ok;
}

// The Corsair Warhead's two glows (bomb 10: GpGlowmaa and GpGlowmst, pulsing
// in turn between scales 16 and 72) as the mote's round glow, without its
// star or halo, in each glow's own palette and at the original's scale, as a
// blast's thrown glows are. With the eye inside its shell the original is drawn.
bool RemasterEffects::mine_glow(int model,int scale) {
    if(!enabled_ || scale<=0 || (model!=4981 && model!=4983))return false;
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const float distance=float(std::sqrt(m[12]*m[12]+m[13]*m[13]+m[14]*m[14]));
    const float radius=gp_fx_assets[0][GP_FX_ASSET_MOTE].radius*SIZE_GLOW*float(scale)/256.f;
    if(distance<SHELL_CLEAR*radius)return false;
    glPushMatrix();
    const double s=double(scale)/256.*SIZE_GLOW;
    glScaled(s,s,s);
    const bool ok=draw_asset(GP_FX_ASSET_MOTE,0,1u<<1|1u<<2,GP_FX_PALETTE_GLOW_VIOLET,model==4981?GP_FX_PALETTE_GLOW:GP_FX_PALETTE_GLOW_BLUE,nullptr);
    glPopMatrix();
    return ok;
}

// ---------------------------------------------------------------- falls --
bool RemasterEffects::bomb_fall(int model,int scale,std::uint32_t seed,double age_ms,const double world[3],const float velocity[3]) {
    if(!enabled_ || scale<=0)return false;
    unsigned spec;int to;
    if(model==4981 && scale==128){spec=0;to=GP_FX_PALETTE_GLOW;}
    else if(model==4983 && scale==128){spec=0;to=GP_FX_PALETTE_GLOW_BLUE;}
    else if(model==4983 && scale==212){spec=1;to=GP_FX_PALETTE_GLOW_BLUE;}
    else return false;
    const auto& s=FALLS[spec];
    const float half=SPRITE_HALF*SIZE_GLOW*float(scale)/256.f;
    follow(seed,spec,to,half*BOMB_THREAD,world,velocity,model,scale);
    // It beats, faster the longer it falls (bomb_beat): on the beat the glow
    // is at the original's level and the halo at 1.3; large on the screen it
    // is the original's glow, with nearly all of the halo and no throb.
    const float t=float(age_ms),beats=s.beat*t*(1.f+t/4800.f),throb=beats-std::floor(beats);
    const float beat=std::pow(1.f-throb,2.5f);
    if(medium_) {
        // Medium: its light comes up over 250 ms from the release and beats with it.
        const auto& l=FALL_LIGHTS[spec];
        const float since=1.f-throb,flicker=.6f+.4f*since*since;
        light_at(world,l.reach,unsigned(to),l.heat,l.level*std::min(1.f,t/250.f)*flicker,velocity);
    }
    // Seen from inside its glow (released right under the eye) the mesh's
    // shell would cross the view as a flat hard edge: the original is drawn.
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const float distance=float(std::sqrt(m[12]*m[12]+m[13]*m[13]+m[14]*m[14]));
    const float radius=gp_fx_assets[0][GP_FX_ASSET_MOTE].radius*SIZE_GLOW*float(scale)/256.f;
    if(distance<SHELL_CLEAR*radius)return false;
    const float near_by=crowd_weight(pixels_per_unit_*half/std::max(1.f,distance),screen_height_);
    float levels[LAYER_SLOTS];for(auto& l:levels)l=1.f;
    levels[0]=(BOMB_GLOW_LOW+(1.f-BOMB_GLOW_LOW)*beat)*(1.f-BOMB_GLOW_CLOSE*near_by);
    levels[2]=(BOMB_HALO_LOW+(BOMB_HALO_HIGH-BOMB_HALO_LOW)*beat)*(1.f-s.close*near_by);
    glPushMatrix();
    const double size=double(scale)/256.*SIZE_GLOW;
    glScaled(size,size,size);
    const bool ok=draw_asset(GP_FX_ASSET_MOTE,0.f,1u<<1,GP_FX_PALETTE_GLOW_VIOLET,to,levels);
    glPopMatrix();
    // The throb: on each beat a second halo leaves it, grows and fades.
    const float throb_level=BOMB_THROB_LEVEL*(1.f-throb)*(1.f-throb)*(1.f-near_by);
    if(ok && throb_level>.01f) {
        float lit[LAYER_SLOTS]{};lit[2]=throb_level;
        const double wide=size*(1.+(BOMB_THROB_REACH-1.)*throb);
        glPushMatrix();glScaled(wide,wide,wide);
        draw_asset(GP_FX_ASSET_MOTE,0.f,1u<<0|1u<<1,GP_FX_PALETTE_GLOW_VIOLET,to,lit);
        glPopMatrix();
    }
    return ok;
}
// Follow something falling or flying: a point of its thread every
// FALL_STEP_MS (a missile's also every FALL_STEP_UNITS of path), and a spark
// shed now and then, thrown out of its path (spawn_shed).
void RemasterEffects::follow(std::uint32_t seed,unsigned spec,int palette,float size,const double world[3],const float velocity[3],int model,int scale) {
    const auto& s=FALLS[spec];
    auto found=std::find_if(falls_.begin(),falls_.end(),[&](const Fall& f){return f.seed==seed;});
    if(found==falls_.end()) {
        Fall f;f.seed=seed;f.spec=std::uint8_t(spec);f.palette=std::uint8_t(palette);f.size=size;f.spark=f.born=now_;
        falls_.push_back(f);found=falls_.end()-1;
        if(trace_)std::cerr<<"[effects] "<<(spec==SPEC_MISSILE?"FLIGHT":spec?"FALL BMB-1000":"FALL BMB-500")<<" for SHP "<<model
                           <<" at scale "<<scale<<" at clock "<<long(now_)<<"\n";
    }
    Fall& f=*found;
    if(now_<f.seen)return;
    f.seen=now_;std::memcpy(f.tip,world,sizeof f.tip);f.palette=std::uint8_t(palette);f.size=size;
    double gone=0;
    if(!f.points.empty())for(int k=0;k<3;++k){const double d=world[k]-f.points.back()[k];gone+=d*d;}
    if(f.points.empty() || now_-f.points.back()[3]>=FALL_STEP_MS || (spec==SPEC_MISSILE && gone>=double(FALL_STEP_UNITS)*FALL_STEP_UNITS))
        f.points.push_back({world[0],world[1],world[2],now_});
    while(!f.points.empty() && now_-f.points.front()[3]>=s.thread_ms)f.points.erase(f.points.begin());
    float dir[3]={velocity[0],velocity[1],velocity[2]};
    const float speed=normalise(dir);
    if(!(speed>1e-3f))return;
    const bool missile=spec==SPEC_MISSILE;
    const float gap=missile?std::clamp(9000.f/speed,45.f,130.f):s.spark_ms;
    if(now_-f.spark<gap+40.f*unit(seed+std::uint32_t(f.spark)))return;
    f.spark=now_;
    Particle* q=particle_new();
    if(!q)return;
    const std::uint32_t r=seed+std::uint32_t(now_)*2654435761u;
    float side[3];sphere_point(r,side);
    const float carry=std::min(speed*.25f,12.f),thrown=size*(.0012f+.0016f*unit(r+2))*(missile?1.f:FALL_THROWN);
    for(int k=0;k<3;++k){q->vel[k]=dir[k]*carry+side[k]*thrown;q->origin[k]=world[k]-dir[k]*size*.5f;}
    q->kind=P_SPARK;q->palette=std::uint8_t(palette);q->heat=.88f;q->size=std::max(size*FALL_SPARK,50.f);
    q->gravity=size*5e-6f;q->drag=420.f;q->life=380.+420.*unit(r+3);q->born=now_;q->seed=r;q->soft=missile?0:2;
}
// A missile in flight: its thread and shed sparks (the first game's flight()
// without the back-blast and, at Low, without the travelling light).
void RemasterEffects::missile_path(int model,int scale,std::uint32_t seed,const double world[3],const float velocity[3],bool engine_light) {
    if(!enabled_ || scale<=0)return;
    int to;
    switch(model) {
    case 4981:to=GP_FX_PALETTE_GLOW;break;
    case 4982:to=GP_FX_PALETTE_GLOW_GREEN;break;
    case 4983:to=GP_FX_PALETTE_GLOW_BLUE;break;
    case 4984:to=GP_FX_PALETTE_GLOW_PINK;break;
    case 4987:to=GP_FX_PALETTE_GLOW_AMBER;break;
    default:return;
    }
    // A missile from the rail (the red-gold and blue glows) burns from scale 16.
    if((model==4981 || model==4983) && scale<16)return;
    follow(seed,SPEC_MISSILE,to,SPRITE_HALF*SIZE_GLOW*float(scale)/256.f,world,velocity,model,scale);
    // Medium: the light that travels with it (the first game's flight()),
    // coming up over LIGHT_RISE_MS from when its flame is first seen. Where
    // the sequel's own engine light already lights the city around it for
    // the whole flight it adds none.
    if(medium_ && !engine_light) {
        const auto f=std::find_if(falls_.begin(),falls_.end(),[&](const Fall& x){return x.seed==seed;});
        const float rise=f==falls_.end()?1.f:std::min(1.f,float(now_-f->born)/LIGHT_RISE_MS);
        const float flicker=.9f+.1f*std::sin(float(std::fmod(now_,4096.))*.043f+unit(seed)*TAU);
        light_at(world,LIGHT_REACH+LIGHT_REACH_SCALE*float(scale),unsigned(to),.72f,LIGHT_LEVEL*(scale<64?.6f:1.f)*rise*flicker,velocity);
    }
}
// A fall's or a missile's thread (trail_length()): each point joined to the one before it,
// from its glow's palette at the fall's heat cooling to nothing, widening as
// it goes, and fading as it comes close to the eye.
void RemasterEffects::draw_threads(float ppu,float height) {
    auto near_keep=[&](const float rel[3],float half_width) {
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        if(!(d>1.f) || !(height>0))return 0.f;
        return 1.f-smooth01((ppu*half_width/d/height-.05f)/.13f);
    };
    for(const auto& f:falls_) {
        const auto& s=FALLS[f.spec];
        auto at=[&](std::size_t i,float rel[3],float& age) {
            const bool tip=i==f.points.size();
            const double* p=tip?f.tip:f.points[i].data();
            for(int k=0;k<3;++k)rel[k]=float(p[k]-eye_[k]);
            age=std::clamp(float((now_-(tip?f.seen:f.points[i][3]))/s.thread_ms),0.f,1.f);
        };
        // A missile's thread is never narrower than TRAIL_MIN_SIZE; only what
        // falls from the craft starts right under the eye and fades there.
        const bool missile=f.spec==SPEC_MISSILE;
        const float size=missile?std::max(f.size,TRAIL_MIN_SIZE):f.size;
        for(std::size_t i=0;i<f.points.size();++i) {
            float a[3],b[3],age_a,age_b;at(i+1,a,age_a);at(i,b,age_b);
            const float wa=size*(.24f+.36f*age_a),wb=size*(.24f+.36f*age_b);
            const float ka=missile?1.f:near_keep(a,wa),kb=missile?1.f:near_keep(b,wb);
            if(!(ka>0) && !(kb>0))continue;
            std::uint8_t ca[3],cb[3];
            colour_at(f.palette,s.heat*std::pow(1.f-age_a,1.3f),TRAIL_GAIN,ca);dim(ca,ka);
            colour_at(f.palette,s.heat*std::pow(1.f-age_b,1.3f),TRAIL_GAIN,cb);dim(cb,kb);
            const float along[3]={b[0]-a[0],b[1]-a[1],b[2]-a[2]};
            float side[3];cross3(along,a,side);
            if(normalise(side)<1e-6f)continue;
            const std::uint8_t black[3]{};
            for(int half=-1;half<=1;half+=2) {
                const float quad[4][3]={{a[0]+side[0]*wa*half,a[1]+side[1]*wa*half,a[2]+side[2]*wa*half},{a[0],a[1],a[2]},
                                        {b[0],b[1],b[2]},{b[0]+side[0]*wb*half,b[1]+side[1]*wb*half,b[2]+side[2]*wb*half}};
                const std::uint8_t rgb[4][3]={{black[0],black[1],black[2]},{ca[0],ca[1],ca[2]},{cb[0],cb[1],cb[2]},{black[0],black[1],black[2]}};
                polygon(quad,rgb,4,.25f);
            }
        }
    }
}

// ---------------------------------------------------------------- bolts --
void RemasterEffects::bolt(float x,float y,float tail_z,float head_z,float half_width,const BoltLook& look,std::uint32_t seed,
                           const float* velocity) {
    if(!enabled_ || !(head_z>tail_z))return;
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const double axis=std::sqrt(m[8]*m[8]+m[9]*m[9]+m[10]*m[10]);
    if(!(axis>0))return;
    Bolt b{};
    // Eye space back to world space relative to the eye (the frame's view).
    auto place=[&](double z,float out[3]) {
        const double p[3]={m[12]+m[0]*x+m[4]*y+m[8]*z,m[13]+m[1]*x+m[5]*y+m[9]*z,m[14]+m[2]*x+m[6]*y+m[10]*z};
        for(int k=0;k<3;++k)out[k]=float(view_[k*4]*p[0]+view_[k*4+1]*p[1]+view_[k*4+2]*p[2]);
    };
    place(tail_z,b.tail);place(head_z,b.head);
    b.width=float(half_width*axis);b.look=look;b.seed=seed;
    bolts_.push_back(b);
    if(medium_) {
        // Medium: a laser bolt carries the first game's laser light from the
        // shape's origin, flickering; a cannon round a tracer's, from its
        // head, as wide as 0.39 of its length. Each in the bolt's own colours.
        std::uint8_t rgb[3];float colour[3];double at[3];
        if(look.laser) {
            const float t=float(std::fmod(now_,8192.)),turn=unit(seed)*TAU;
            const float flicker=1.f+.1f*std::sin(t*.053f+turn)+.06f*std::sin(t*.127f+2.f*turn);
            bolt_colour(look,.72f,1.f,rgb);
            for(int k=0;k<3;++k)colour[k]=rgb[k]/255.f*LASER_LIGHT_LEVEL*flicker;
            float rel[3];place(0.,rel);
            for(int k=0;k<3;++k)at[k]=eye_[k]+rel[k];
            light_rgb(at,LASER_LIGHT_REACH,colour,velocity);
        } else {
            const float d[3]={b.head[0]-b.tail[0],b.head[1]-b.tail[1],b.head[2]-b.tail[2]};
            const float length=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
            bolt_colour(look,.62f,1.f,rgb);
            for(int k=0;k<3;++k){colour[k]=rgb[k]/255.f*TRACER_LIGHT;at[k]=eye_[k]+b.head[k];}
            light_rgb(at,TRACER_LIGHT_REACH*length,colour,velocity);
        }
    }
}
// The bolt's own colours as a ramp: black, its edge, its middle, its core and
// white-hot at the top, as the first game's tracer palettes run.
void RemasterEffects::bolt_colour(const BoltLook& look,float heat,float gain,std::uint8_t out[3]) const {
    constexpr float at[5]={0.f,.35f,.65f,.88f,1.f};
    const std::uint8_t white[3]={250,250,240},black[3]={0,0,0};
    const std::uint8_t* stop[5]={black,look.edge,look.mid,look.core,white};
    heat=std::clamp(heat,0.f,1.f);
    unsigned k=0;while(k<3 && heat>at[k+1])++k;
    const float f=(heat-at[k])/(at[k+1]-at[k]);
    for(int q=0;q<3;++q) {
        const float v=(stop[k][q]+(stop[k+1][q]-stop[k][q])*f)*gain;
        out[q]=std::uint8_t(v<0?0:v>255?255:v+.5f);
    }
}
void RemasterEffects::draw_bolts(float ppu,float height) {
    auto near_keep=[&](const float rel[3],float half_width) {
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        if(!(d>1.f) || !(height>0))return 0.f;
        return 1.f-smooth01((ppu*half_width/d/height-.05f)/.13f);
    };
    auto thin=[&](const float rel[3],float half_width) {
        if(!(ppu>0))return half_width;
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        return std::min(half_width,SPARK_THIN*height*d/ppu);
    };
    // A strip that faces the viewer along a line, from a to b: at each of its
    // points a heat, a gain and a half-width; its sides are black.
    struct Point {float at[3],heat,gain,width;};
    auto strip=[&](const Point* p,unsigned n,const BoltLook& look,float bloom) {
        for(unsigned i=0;i+1<n;++i) {
            float dir[3]={p[i+1].at[0]-p[i].at[0],p[i+1].at[1]-p[i].at[1],p[i+1].at[2]-p[i].at[2]};
            if(normalise(dir)<1e-6f)continue;
            float corner[2][3][3];std::uint8_t centre[2][3];
            for(unsigned e=0;e<2;++e) {
                const Point& q=p[i+e];
                float side[3];cross3(dir,q.at,side);
                if(normalise(side)<1e-6f)return;
                for(int k=0;k<3;++k){corner[e][0][k]=q.at[k]-side[k]*q.width;corner[e][1][k]=q.at[k];corner[e][2][k]=q.at[k]+side[k]*q.width;}
                bolt_colour(look,q.heat,q.gain,centre[e]);
            }
            const std::uint8_t black[3]{};
            for(unsigned s=0;s<2;++s) {
                const float at[4][3]={{corner[0][s][0],corner[0][s][1],corner[0][s][2]},{corner[0][s+1][0],corner[0][s+1][1],corner[0][s+1][2]},
                                      {corner[1][s+1][0],corner[1][s+1][1],corner[1][s+1][2]},{corner[1][s][0],corner[1][s][1],corner[1][s][2]}};
                std::uint8_t rgb[4][3];
                for(int k=0;k<3;++k){rgb[0][k]=s?centre[0][k]:black[k];rgb[1][k]=s?black[k]:centre[0][k];
                                     rgb[2][k]=s?black[k]:centre[1][k];rgb[3][k]=s?centre[1][k]:black[k];}
                polygon(at,rgb,4,bloom);
            }
        }
    };
    for(const auto& b:bolts_) {
        float dir[3]={b.head[0]-b.tail[0],b.head[1]-b.tail[1],b.head[2]-b.tail[2]};
        const float length=normalise(dir);
        if(!(length>0))continue;
        // The shimmer: a brighter band that runs from the head down the bolt.
        const float phase=1.f-float(std::fmod((now_+double(unit(b.seed))*BOLT_SHIMMER_MS)/BOLT_SHIMMER_MS,1.));
        const float halo=b.width*(b.look.laser?LASER_BOLT_HALO:BOLT_HALO);
        Point soft[BOLT_STEPS+2],line[BOLT_STEPS+1];
        for(unsigned i=0;i<=BOLT_STEPS;++i) {
            const float s=float(i)/float(BOLT_STEPS);
            float at[3];for(int k=0;k<3;++k)at[k]=b.tail[k]+dir[k]*length*s;
            const float band=(s-phase)/BOLT_SHIMMER_WIDTH,shimmer=1.f+BOLT_SHIMMER*std::exp(-band*band);
            const float rise=smooth01(s/BOLT_FADE),keep=near_keep(at,halo)*rise;
            std::memcpy(soft[i].at,at,sizeof at);std::memcpy(line[i].at,at,sizeof at);
            soft[i].heat=.28f+.17f*s;soft[i].gain=BOLT_HALO_GAIN*keep*shimmer;soft[i].width=halo;
            line[i].heat=.6f+.3f*s;line[i].gain=BOLT_LINE_GAIN*shimmer*near_keep(at,b.width)*rise;line[i].width=thin(at,b.width*BOLT_LINE);
        }
        // The halo ends in a soft cap past the head, not a cut across it.
        soft[BOLT_STEPS+1]=soft[BOLT_STEPS];soft[BOLT_STEPS+1].gain=0;
        for(int k=0;k<3;++k)soft[BOLT_STEPS+1].at[k]+=dir[k]*halo;
        strip(soft,BOLT_STEPS+2,b.look,.25f);
        // Medium: the hot line and head are the first game's tracer core, a
        // hot layer that feeds the glare.
        const float hot_bloom=medium_?GLARE_GAIN:1.f;
        strip(line,BOLT_STEPS+1,b.look,hot_bloom);
        if(medium_) {
            const float mid[3]={(b.head[0]+b.tail[0])*.5f,(b.head[1]+b.tail[1])*.5f,(b.head[2]+b.tail[2])*.5f};
            double eye[3];for(int k=0;k<3;++k)eye[k]=view_[k]*mid[0]+view_[4+k]*mid[1]+view_[8+k]*mid[2];
            note_glare(eye,length*.5+halo);
        }
        // The head: a white-hot glow facing the viewer.
        const float head=b.width*(b.look.laser?LASER_BOLT_HEAD:BOLT_HEAD);
        if(const float keep=near_keep(b.head,head);keep>0) {
            float toward[3]={-b.head[0],-b.head[1],-b.head[2]};
            if(normalise(toward)>1e-6f) {
                std::uint8_t hot[3];bolt_colour(b.look,BOLT_HEAD_HEAT,BOLT_HEAD_GAIN*keep,hot);
                disc(b.head,toward,head,hot,12,hot_bloom);
            }
        }
    }
}

// ------------------------------------------------------------ aftermath --
RemasterEffects::Particle* RemasterEffects::particle_new() {
    for(auto& q:particles_)if(!q.kind){q=Particle{};++stats_.particles;return &q;}
    return nullptr;
}
// The sequel draws several shapes for one blast: one aftermath per place and moment.
bool RemasterEffects::event_new(unsigned kind,const double origin[3],float reach,double window) {
    for(const auto& e:events_) {
        if(e.kind!=kind+1 || now_-e.time>window)continue;
        const double d[3]={origin[0]-e.origin[0],origin[1]-e.origin[1],origin[2]-e.origin[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(reach)*reach)return false;
    }
    auto& e=*std::min_element(events_.begin(),events_.end(),[](const Event& a,const Event& b){return a.time<b.time;});
    e.kind=std::uint8_t(kind+1);e.time=now_;std::memcpy(e.origin,origin,sizeof e.origin);
    return true;
}
// The hits of this frame and the last (weapon_fx.c hits_near, hit_note, crowd).
unsigned RemasterEffects::hits_near(const std::vector<Hit>& list,const double origin[3],float radius,unsigned kind,int* palette) const {
    unsigned n=0;
    for(const auto& h:list) {
        if(h.kind!=kind)continue;
        const double d[3]={origin[0]-h.origin[0],origin[1]-h.origin[1],origin[2]-h.origin[2]};
        const double reach=(radius+h.radius)*.8;
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<reach*reach){++n;if(palette)*palette=h.palette;}
    }
    return n;
}
void RemasterEffects::hit_note(const double origin[3],float radius,unsigned kind,int palette) {
    if(hits_.size()>=256)return;
    Hit h;std::memcpy(h.origin,origin,sizeof h.origin);h.radius=radius;h.kind=std::uint8_t(kind);h.palette=palette;hits_.push_back(h);
}
// The share an effect of this kind keeps among those it stands with; it joins the frame's list.
float RemasterEffects::crowd(const double origin[3],float radius,unsigned kind) {
    const unsigned old=hits_near(old_hits_,origin,radius,kind,nullptr),now=hits_near(hits_,origin,radius,kind,nullptr);
    hit_note(origin,radius,kind,0);
    // Not among the last frame's: it is new, and so are those drawn before it in this frame.
    return 1.f/float(old?old:1+now);
}
// weapon_fx.c spawn_impact(): sparks thrown off the surface and a spot left glowing on it.
void RemasterEffects::spawn_impact(const double origin[3],const float normal[3],float size,unsigned palette_id,std::uint32_t seed) {
    const float helper[3]={std::fabs(normal[1])<.9f?0.f:1.f,std::fabs(normal[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,normal,u);
    if(normalise(u)<1e-6f)return;
    cross3(normal,u,v);
    for(unsigned k=0;k<9;++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+k*31u;
        const float tilt=.35f+1.05f*unit(r),turn=TAU*unit(r+1),speed=size*(.004f+.007f*unit(r+2));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i){q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed;q->origin[i]=origin[i]+normal[i]*size*.03f;}
        q->kind=P_SPARK;q->palette=std::uint8_t(palette_id);q->heat=1.f;q->size=size*.028f;q->gravity=size*1.6e-5f;q->drag=600.f;
        q->life=260+220*unit(r+3);q->born=now_;q->seed=r;
    }
    Particle* q=particle_new();if(!q)return;
    std::memcpy(q->origin,origin,sizeof q->origin);std::memcpy(q->normal,normal,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=HOT_SPOT_HEAT;q->size=size*HOT_SPOT;q->life=HOT_SPOT_MS;q->born=now_;q->seed=seed;
}
// weapon_fx.c spawn_explosion(): embers that fly out, arc and fall, and a glow where it was.
void RemasterEffects::spawn_explosion(const double origin[3],float size,std::uint32_t seed) {
    for(unsigned k=0;k<12;++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+k*41u;
        float dir[3];sphere_point(r,dir);
        if(!space_)dir[1]-=GRAVITY_Y*.35f;   // tossed up to arc and fall; in space, out evenly
        normalise(dir);
        const float speed=size*(.0012f+.002f*unit(r+2));
        for(int i=0;i<3;++i){q->vel[i]=dir[i]*speed;q->origin[i]=origin[i]+dir[i]*size*.3f;}
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.78f+.22f*unit(r+4);q->size=size*.014f;q->gravity=size*2.2e-6f;q->drag=900.f;
        q->life=700+800*unit(r+3);q->born=now_;q->seed=r;
    }
    Particle* q=particle_new();if(!q)return;
    std::memcpy(q->origin,origin,sizeof q->origin);
    q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_FIRE;q->heat=cooling::EXPLOSION_GLOW_HEAT;q->size=size*cooling::EXPLOSION_GLOW;
    q->life=cooling::EXPLOSION_GLOW_MS;q->born=now_;q->seed=seed;
}
// weapon_fx.c spawn_bomb(): what a bomb's blast throws and leaves.
void RemasterEffects::spawn_bomb(const Blast& b,std::uint32_t seed) {
    const auto& s=BOMBS[b.spec];
    const float* n=b.normal;const float reach=s.reach;
    const float helper[3]={std::fabs(n[1])<.9f?0.f:1.f,std::fabs(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    auto at=[&](Particle* q,const float off[3]){for(int i=0;i<3;++i)q->origin[i]=b.origin[i]+(off?off[i]:0.f);};
    const float lift[3]={n[0]*reach*.012f,n[1]*reach*.012f,n[2]*reach*.012f};
    // The fan: debris thrown low along the surface, out to about where the fire runs.
    for(unsigned k=0;k<s.fan;++k) {
        Particle* q=particle_new();if(!q)break;
        const std::uint32_t r=seed+k*53u;
        const float tilt=1.2f+.3f*unit(r),turn=TAU*(float(k)+.6f*unit(r+1))/float(s.fan);
        const float speed=reach*(.00135f+.00165f*unit(r+2));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        at(q,lift);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.016f;q->gravity=reach*1.0e-6f;q->drag=520.f;
        q->life=560+540*unit(r+3);q->born=now_;q->seed=r;q->soft=1;
    }
    // Thrown up and out: it arcs over and falls back.
    for(unsigned k=0;k<s.high;++k) {
        Particle* q=particle_new();if(!q)break;
        const std::uint32_t r=seed+400u+k*47u;
        const float tilt=.15f+.75f*unit(r),turn=TAU*unit(r+1),speed=reach*(.0012f+.0018f*unit(r+2));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        at(q,lift);
        q->kind=P_SPARK;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.008f;q->gravity=reach*2.4e-6f;q->drag=800.f;
        q->life=600+600*unit(r+3);q->born=now_;q->seed=r;q->soft=1;
    }
    // The rain: embers thrown high, up to where the column of fire rises,
    // that come down and go out as they reach the ground again.
    for(unsigned k=0;k<s.rain;++k) {
        Particle* q=particle_new();if(!q)break;
        const std::uint32_t r=seed+800u+k*43u;
        const float pull=.012f,tilt=.04f+.4f*unit(r),turn=TAU*unit(r+1),speed=std::sqrt(2.f*pull*s.rise*(.5f+.5f*unit(r+2)));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i)q->vel[i]=(n[i]*ct+u[i]*cu+v[i]*sv)*speed;
        at(q,lift);
        q->kind=P_EMBER;q->palette=GP_FX_PALETTE_FIRE;q->heat=.8f+.2f*unit(r+4);q->size=std::max(reach*.005f,45.f);q->gravity=pull;q->drag=6000.f;
        q->life=2.f*speed*ct/pull;q->born=now_;q->seed=r;q->soft=1;
    }
    // The scorch: a wide dull glow on the surface and a hot heart, which cool
    // over scorch_ms, and hot patches around them.
    Particle* q=particle_new();if(!q)return;
    at(q,nullptr);std::memcpy(q->normal,n,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.85f;q->size=reach*.55f;q->life=s.scorch_ms;q->born=now_;q->seed=seed;
    q->light=reach*1.1f;   // at medium it lights what is around it
    // The glow an explosion leaves in the air: one for the whole blast.
    if(!(q=particle_new()))return;
    at(q,lift);std::memcpy(q->normal,n,sizeof q->normal);
    q->kind=P_AFTERGLOW;q->palette=GP_FX_PALETTE_FIRE;q->heat=.4f;q->size=reach*s.glow;q->life=BLAST_GLOW_MS;q->born=now_;q->seed=seed+2;
    if(!(q=particle_new()))return;
    at(q,nullptr);std::memcpy(q->normal,n,sizeof q->normal);
    q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.95f;q->size=reach*.2f;q->life=s.scorch_ms*.8f;q->born=now_;q->seed=seed+1;
    for(unsigned k=0;k<s.patches;++k) {
        if(!(q=particle_new()))return;
        const std::uint32_t r=seed+1200u+k*61u;
        const auto p=cooling::scorch_patch(s,k,seed);
        const float out=p.out,turn=p.turn;
        const float off[3]={(u[0]*std::cos(turn)+v[0]*std::sin(turn))*out,(u[1]*std::cos(turn)+v[1]*std::sin(turn))*out,(u[2]*std::cos(turn)+v[2]*std::sin(turn))*out};
        at(q,off);std::memcpy(q->normal,n,sizeof q->normal);
        q->kind=P_HOTSPOT;q->palette=GP_FX_PALETTE_FIRE;q->heat=.8f;q->size=p.size;
        q->life=p.life;q->born=now_;q->seed=r;
    }
    // Fires near the middle; the rest are left by the fire that runs outward
    // (blast_fire). Each lights as that fire would reach it.
    for(unsigned k=0;k<s.fires;++k) {
        if(!(q=particle_new()))return;
        const std::uint32_t r=seed+1600u+k*59u;
        const auto f=cooling::scorch_fire(s,k,seed);
        const float out=f.out,turn=f.turn;
        const float off[3]={(u[0]*std::cos(turn)+v[0]*std::sin(turn))*out,(u[1]*std::cos(turn)+v[1]*std::sin(turn))*out,(u[2]*std::cos(turn)+v[2]*std::sin(turn))*out};
        at(q,off);std::memcpy(q->normal,n,sizeof q->normal);
        q->kind=P_FLAME;q->palette=GP_FX_PALETTE_FIRE;q->heat=.82f;q->size=f.size;
        q->life=f.life;q->born=now_+f.delay;q->seed=r;q->soft=1;
    }
}
// weapon_fx.c blast_fire(): a fireball of a bomb's blast that runs outward
// along the ground leaves small fires behind it, one where it is first seen
// clear of the centre and one about every BLAST_FIRE_MS after that, for as
// long as it keeps to the surface. Its speed is measured from frame to frame.
void RemasterEffects::blast_fire(std::uint32_t serial,const GLdouble placed[16]) {
    double pos[3];
    for(int k=0;k<3;++k)pos[k]=eye_[k]+view_[k*4]*placed[12]+view_[k*4+1]*placed[13]+view_[k*4+2]*placed[14];
    const Blast* b=nullptr;double nearest=double(BLAST_PART_REACH)*BLAST_PART_REACH;
    for(const auto& c:blasts_) {
        const double d[3]={pos[0]-c.origin[0],pos[1]-c.origin[1],pos[2]-c.origin[2]};
        const double away=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
        if(away<nearest){nearest=away;b=&c;}
    }
    auto [it,fresh]=fires_.try_emplace(serial);
    Fire& f=it->second;
    float vel[3]{};
    if(!fresh && now_>f.time)for(int k=0;k<3;++k)vel[k]=float((pos[k]-f.pos[k])/(now_-f.time));
    const bool moved=!fresh && now_>f.time;
    std::memcpy(f.pos,pos,sizeof f.pos);f.time=now_;
    if(!b || !moved)return;
    const auto& s=BOMBS[b->spec];
    const float d[3]={float(pos[0]-b->origin[0]),float(pos[1]-b->origin[1]),float(pos[2]-b->origin[2])};
    const float up=d[0]*b->normal[0]+d[1]*b->normal[1]+d[2]*b->normal[2];
    const float out=std::sqrt(std::fabs(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]-up*up));
    const float rise=vel[0]*b->normal[0]+vel[1]*b->normal[1]+vel[2]*b->normal[2];
    const float run=std::sqrt(std::fabs(vel[0]*vel[0]+vel[1]*vel[1]+vel[2]*vel[2]-rise*rise));
    if(run<3.f || out<s.reach*.14f || std::fabs(up)>300.f+.06f*out)return;
    if(f.next>0 && now_<f.next)return;
    const std::uint32_t r=hash(serial)+std::uint32_t(now_)*2654435761u;
    // The next is due after about BLAST_FIRE_MS: unevenly, as fires catch.
    f.next=now_+BLAST_FIRE_MS*(.55f+.9f*unit(r+7));
    Particle* q=particle_new();if(!q)return;
    // On the surface under the fire, a little to one side of its path.
    float side[3];cross3(b->normal,vel,side);
    const float aside=normalise(side)>1e-6f?s.reach*.07f*(2.f*unit(r+5)-1.f):0.f;
    for(int k=0;k<3;++k)q->origin[k]=pos[k]+side[k]*aside-b->normal[k]*up;
    std::memcpy(q->normal,b->normal,sizeof q->normal);
    q->kind=P_FLAME;q->palette=GP_FX_PALETTE_FIRE;q->heat=.82f;q->size=s.reach*(.026f+.054f*unit(r+4)*unit(r+6));
    q->life=s.fire_ms*(.55f+.75f*unit(r+3));q->born=now_;q->seed=r;q->soft=1;
    CharNote note{};std::memcpy(note.origin,q->origin,sizeof note.origin);std::memcpy(note.normal,b->normal,sizeof note.normal);
    note.size=q->size;note.spec=b->spec;char_notes_.push_back(note);
}
void RemasterEffects::ember_colour(bool laser,float heat,std::uint8_t out[3]) const {
    colour_at(laser?PALETTE_LASER:unsigned(GP_FX_PALETTE_FIRE),heat,1.f,out);
}
// weapon_fx.c spawn_laser_hit(): a scar that grows hotter with each hit of a
// stream, sparks in the laser's colours and, off a hot scar, drips.
void RemasterEffects::spawn_laser_hit(const double origin[3],const float normal[3],float first_size,std::uint32_t seed) {
    const float size=LASER_HIT_SIZE*first_size,helper[3]={std::fabs(normal[1])<.9f?0.f:1.f,std::fabs(normal[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,normal,u);
    if(normalise(u)<1e-6f)return;
    cross3(normal,u,v);
    Particle* scar=nullptr;
    for(auto& q:particles_) {
        if(q.kind!=P_HOTSPOT || q.soft!=3)continue;
        const double d[3]={q.origin[0]-origin[0],q.origin[1]-origin[1],q.origin[2]-origin[2]};
        if(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]<double(LASER_SCAR_REACH*LASER_SCAR_REACH)*size*size){scar=&q;break;}
    }
    float heat=LASER_SCAR_HEAT;
    if(scar) {
        heat=std::min(1.f,scar->heat+LASER_SCAR_STEP);
        scar->born=now_;std::memcpy(scar->normal,normal,sizeof scar->normal);
    } else if((scar=particle_new())) {
        std::memcpy(scar->origin,origin,sizeof scar->origin);std::memcpy(scar->normal,normal,sizeof scar->normal);
        scar->kind=P_HOTSPOT;scar->palette=std::uint8_t(PALETTE_LASER);scar->life=LASER_SCAR_MS;scar->born=now_;scar->seed=seed;scar->soft=3;
        scar->light=size*LASER_SCAR_LIGHT_REACH;
    }
    if(scar){scar->heat=heat;scar->size=cooling::laser_scar_size(size,heat);}
    for(unsigned k=0;k<unsigned(LASER_SPARKS);++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+k*31u;
        const float tilt=.3f+1.05f*unit(r),turn=TAU*unit(r+1),speed=size*LASER_SPARK_SPEED*(.004f+.007f*unit(r+2));
        const float st=std::sin(tilt),ct=std::cos(tilt),cu=std::cos(turn)*st,sv=std::sin(turn)*st;
        for(int i=0;i<3;++i){q->vel[i]=(normal[i]*ct+u[i]*cu+v[i]*sv)*speed;q->origin[i]=origin[i]+normal[i]*size*.03f;}
        q->kind=P_SPARK;q->palette=std::uint8_t(PALETTE_LASER);q->heat=1.f;q->size=size*LASER_SPARK_SIZE;q->gravity=size*1.6e-5f;q->drag=600.f;
        q->life=LASER_SPARK_MS*(1.f+unit(r+3));q->born=now_;q->seed=r;q->soft=2;
    }
    if(heat<LASER_DRIP_HEAT)return;
    for(unsigned k=0;k<unsigned(LASER_DRIPS);++k) {
        Particle* q=particle_new();if(!q)return;
        const std::uint32_t r=seed+500u+k*37u;
        const float turn=TAU*unit(r+1),out=size*(.0005f+.0009f*unit(r+2)),aside=size*.0006f*unit(r+4);
        for(int i=0;i<3;++i){q->vel[i]=normal[i]*out+(u[i]*std::cos(turn)+v[i]*std::sin(turn))*aside;q->origin[i]=origin[i]+normal[i]*size*.03f;}
        q->kind=P_EMBER;q->palette=std::uint8_t(PALETTE_LASER);q->heat=.9f;q->size=size*LASER_SPARK_SIZE*.55f;q->gravity=.016f;q->drag=2500.f;
        q->life=500+400*unit(r+3);q->born=now_;q->seed=r;q->soft=2;
    }
}
// Where a moving particle is at an age, and how fast it goes: the first
// game's per-frame drag and gravity (weapon_fx.c aftermath) solved exactly,
// so the path is the same at any frame rate and in any replay.
void RemasterEffects::particle_path(const double origin[3],const float start[3],float gravity,float drag_ms,bool space,
                                    double age,double pos[3],float vel[3]) {
    const double drag=drag_ms,decay=std::exp(-age/drag);
    for(int k=0;k<3;++k) {
        const double terminal=k==1 && !space?double(GRAVITY_Y)*gravity*drag:0.;
        vel[k]=float(terminal+(start[k]-terminal)*decay);
        pos[k]=origin[k]+terminal*age+(start[k]-terminal)*drag*(1-decay);
    }
}
void RemasterEffects::particle_state(const Particle& q,double age,double pos[3],float vel[3]) const {
    particle_path(q.origin,q.vel,q.gravity,q.drag,space_,age,pos,vel);
}

void RemasterEffects::polygon(const float (*at)[3],const std::uint8_t (*rgb)[3],unsigned n,float bloom) {
    unsigned lit=0;
    for(unsigned k=0;k<n;++k)lit|=rgb[k][0]|rgb[k][1]|rgb[k][2];
    if(!lit)return;
    auto found=std::find_if(batches_.begin(),batches_.end(),[&](const Batch& b){return b.bloom==bloom;});
    if(found==batches_.end()){batches_.push_back({bloom,{},{}});found=batches_.end()-1;}
    if(found->vertices.size()+n>65535)flush(),found=batches_.begin(),batches_.front().bloom=bloom;
    const auto base=std::uint16_t(found->vertices.size());
    for(unsigned k=0;k<n;++k)found->vertices.push_back({at[k][0],at[k][1],at[k][2],rgb[k][0],rgb[k][1],rgb[k][2],255});
    for(unsigned k=1;k+1<n;++k)found->indices.insert(found->indices.end(),{base,std::uint16_t(base+k),std::uint16_t(base+k+1)});
}
void RemasterEffects::flush() {
    for(auto& b:batches_) {
        if(b.indices.empty())continue;
        scene_gl::emission_override(b.bloom);
        glVertexPointer(3,GL_FLOAT,sizeof(Vertex),&b.vertices[0].x);
        glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(Vertex),&b.vertices[0].r);
        glDrawElements(GL_TRIANGLES,GLsizei(b.indices.size()),GL_UNSIGNED_SHORT,b.indices.data());
        stats_.triangles+=b.indices.size()/3;
    }
    batches_.clear();
    batches_.push_back({1.f,{},{}});
}
// A streak that faces the viewer, from a cold tail to a hot head (draw_streak).
void RemasterEffects::streak(const float head[3],const float dir[3],float length,float width,
                             const std::uint8_t hot[3],const std::uint8_t cold[3],float bloom) {
    float side[3];cross3(dir,head,side);
    if(normalise(side)<1e-6f)return;
    float at[4][3];std::uint8_t rgb[4][3]{};
    for(unsigned k=0;k<4;++k) {
        const float back=k==0?length:k==2?0:length*.3f,across=k==1?width:k==3?-width:0;
        for(int q=0;q<3;++q)at[k][q]=head[q]-dir[q]*back+side[q]*across;
    }
    std::memcpy(rgb[0],cold,3);std::memcpy(rgb[2],hot,3);
    polygon(at,rgb,4,bloom);
}
// A soft disc across the direction n: its colour in the middle, black at the rim (draw_disc).
void RemasterEffects::disc(const float centre[3],const float n[3],float radius,const std::uint8_t colour[3],unsigned sides,float bloom) {
    const float helper[3]={std::fabs(n[1])<.9f?0.f:1.f,std::fabs(n[1])<.9f?1.f:0.f,0.f};
    float u[3],v[3];cross3(helper,n,u);
    if(normalise(u)<1e-6f)return;
    cross3(n,u,v);
    float at[3][3];std::uint8_t rgb[3][3]{};
    std::memcpy(at[0],centre,sizeof at[0]);std::memcpy(rgb[0],colour,3);
    float previous[3]{};
    for(unsigned k=0;k<=sides;++k) {
        const float a=TAU*float(k%sides)/float(sides),ca=std::cos(a)*radius,sa=std::sin(a)*radius;
        const float point[3]={centre[0]+u[0]*ca+v[0]*sa,centre[1]+u[1]*ca+v[1]*sa,centre[2]+u[2]*ca+v[2]*sa};
        if(k){std::memcpy(at[1],previous,sizeof previous);std::memcpy(at[2],point,sizeof point);polygon(at,rgb,3,bloom);}
        std::memcpy(previous,point,sizeof point);
    }
}

void RemasterEffects::aftermath() {
    if(!enabled_)return;
    bool any=!thrown_.empty() || !bolts_.empty() || !falls_.empty();
    for(const auto& q:particles_)any=any || q.kind;
    if(!any)return;
    glPushMatrix();
    glLoadMatrixd(view_);
    glTranslated(eye_[0],eye_[1],eye_[2]);
    batches_.clear();batches_.push_back({1.f,{},{}});
    const float ppu=pixels_per_unit_,height=screen_height_;
    // How much of something this wide is drawn this close (near_keep): all of
    // it under 5% of the screen's height in half-width, none from 18%.
    auto near_keep=[&](const float rel[3],float half_width) {
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        if(!(d>1.f) || !(height>0))return 0.f;
        return 1.f-smooth01((ppu*half_width/d/height-.05f)/.13f);
    };
    // A spark stays a thin line however close it is (thin).
    auto thin=[&](const float rel[3],float half_width) {
        if(!(ppu>0))return half_width;
        const float d=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]);
        return std::min(half_width,SPARK_THIN*height*d/ppu);
    };
    const float t=float(std::fmod(now_,8192.));
    for(auto& q:particles_) {
        if(!q.kind)continue;
        const double age_ms=now_-q.born;
        if(age_ms<0)continue;
        if(age_ms>=q.life){q.kind=P_FREE;continue;}
        const float age=float(age_ms/q.life);
        double pos[3];float vel[3];
        if(q.kind==P_SPARK || q.kind==P_EMBER)particle_state(q,age_ms,pos,vel);
        else {std::memcpy(pos,q.origin,sizeof pos);vel[0]=vel[1]=vel[2]=0;}
        const float rel[3]={float(pos[0]-eye_[0]),float(pos[1]-eye_[1]),float(pos[2]-eye_[2])};
        std::uint8_t hot[3],cold[3];
        if(q.kind==P_SPARK || q.kind==P_EMBER) {
            float dir[3]={vel[0],vel[1],vel[2]};
            const float speed=normalise(dir);
            if(speed<1e-6f)continue;
            float heat=q.heat,stretch=28.f;
            if(q.kind==P_SPARK)heat*=std::pow(1.f-age,1.2f);
            else {
                heat*=std::pow(1.f-age,.9f)*(.78f+.22f*std::sin(float(std::fmod(now_,4096.))*.021f+unit(q.seed)*TAU));
                stretch=42.f;
            }
            const float floor_length=q.size*3.f,length=std::max(speed*stretch,floor_length);
            colour_at(q.palette,heat,1.f,hot);colour_at(q.palette,heat*.3f,1.f,cold);
            float width=q.size*(1.f-.4f*age);
            if(q.soft) {
                const float keep=near_keep(rel,std::max(length*.5f,q.size));
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);
                if(q.soft==2)width=thin(rel,width);
            }
            streak(rel,dir,length,width,hot,cold,1.f);
        } else if(q.kind==P_HOTSPOT) {
            // Seen only from in front of the surface, lifted off it by more
            // than the depth buffer can confuse at that distance.
            const float facing=-(q.normal[0]*rel[0]+q.normal[1]*rel[1]+q.normal[2]*rel[2]);
            if(!(facing>0))continue;
            if(medium_ && q.light>0) {
                // Medium: a laser's scar lights what is around it while it is
                // hot, and a bomb's scorch while it cools, unsteadily as its
                // fires burn, both from a little above the surface.
                const double up=q.light*.12;
                const double at[3]={pos[0]+q.normal[0]*up,pos[1]+q.normal[1]*up,pos[2]+q.normal[2]*up};
                if(q.soft==3) {
                    const float simmer=.9f+.1f*std::sin(t*.027f+unit(q.seed)*TAU)*std::sin(t*.011f+1.7f);
                    light_at(at,q.light,q.palette,.62f,LASER_SCAR_LIGHT*q.heat*std::pow(1.f-age,1.4f)*simmer);
                } else light_at(at,q.light,q.palette,.55f,SCORCH_LIGHT*std::pow(1.f-age,1.5f)*(.85f+.15f*std::sin(t*.023f)*std::sin(t*.0091f+1.3f)));
            }
            const float distance=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=16.f+distance*.0005f;
            const float centre[3]={rel[0]+q.normal[0]*lift,rel[1]+q.normal[1]*lift,rel[2]+q.normal[2]*lift};
            // A hit beside the craft lays its disc in a plane that passes by
            // the eye, and the near plane cuts it in a straight edge across
            // the view: it fades there (near_keep), as the afterglow does.
            const float near=near_keep(rel,q.size);
            if(!(near>0))continue;
            if(q.soft==3) {
                // A laser's scar: three soft discs, each further up the haze's
                // colours, with embers in it; it simmers and cools.
                const float simmer=.9f+.1f*std::sin(t*.027f+unit(q.seed)*TAU)*std::sin(t*.011f+1.7f);
                const float cool=std::pow(1.f-age,1.4f)*simmer;
                const float keep=near*LASER_SCAR_GAIN*(1.f-LASER_SCAR_CLOSE*crowd_weight(ppu*q.size/std::max(1.f,distance),height));
                colour_at(q.palette,q.heat*.62f*cool,.8f*keep,hot);disc(centre,q.normal,q.size,hot,14,.25f);
                colour_at(q.palette,q.heat*.82f*cool,.8f*keep,hot);disc(centre,q.normal,q.size*.5f,hot,12,.25f);
                colour_at(q.palette,q.heat*cool,.7f*keep,hot);disc(centre,q.normal,q.size*.22f,hot,10,1.f);
                float u[3],v[3];const float helper[3]={std::fabs(q.normal[1])<.9f?0.f:1.f,std::fabs(q.normal[1])<.9f?1.f:0.f,0.f};
                cross3(helper,q.normal,u);
                if(normalise(u)>1e-6f) {
                    cross3(q.normal,u,v);
                    for(unsigned e=0;e<unsigned(LASER_EMBERS);++e) {
                        const std::uint32_t r=q.seed+e*97u;
                        const float turn=TAU*unit(r),out=q.size*(.2f+.5f*unit(r+1));
                        const float glow=.5f+.5f*std::sin(t*(.019f+.016f*unit(r+2))+TAU*unit(r+3));
                        const float ember=q.heat*std::pow(1.f-age,2.2f)*(.55f+.45f*glow);
                        const float at[3]={centre[0]+(u[0]*std::cos(turn)+v[0]*std::sin(turn))*out,centre[1]+(u[1]*std::cos(turn)+v[1]*std::sin(turn))*out,
                            centre[2]+(u[2]*std::cos(turn)+v[2]*std::sin(turn))*out};
                        colour_at(q.palette,ember,keep,hot);disc(at,q.normal,q.size*(.05f+.05f*unit(r+4)),hot,8,1.f);
                    }
                }
                continue;
            }
            colour_at(q.palette,q.heat*std::pow(1.f-age,1.5f),.9f*near,hot);
            disc(centre,q.normal,q.size*(1.f-.25f*age),hot,10,.25f);
        } else if(q.kind==P_FLAME) {
            // A fire left burning on the ground where a bomb went off: three
            // tongues that lick up from the surface, hot at the foot, over a
            // glow on the surface that flickers with them. It comes up in a
            // moment, burns down and gutters out.
            const float phase=unit(q.seed)*TAU;
            const float burn=std::pow(1.f-age,.6f)*(age_ms<160?float(age_ms)/160.f:1.f);
            const float flicker=.5f+.5f*std::sin(t*.031f+phase)*std::sin(t*.0127f+2.3f*phase);
            const float facing=-(q.normal[0]*rel[0]+q.normal[1]*rel[1]+q.normal[2]*rel[2]);
            if(facing>0) {
                const float distance=std::sqrt(rel[0]*rel[0]+rel[1]*rel[1]+rel[2]*rel[2]),lift=20.f+distance*.0006f;
                const float centre[3]={rel[0]+q.normal[0]*lift,rel[1]+q.normal[1]*lift,rel[2]+q.normal[2]*lift};
                // Its glow on the surface fades where it is large on the screen, as a hot spot's does.
                const float near=near_keep(rel,q.size*2.4f);
                if(near>0) {
                    colour_at(q.palette,q.heat*.55f*std::sqrt(burn)*(.75f+.25f*flicker),.9f*near,hot);
                    disc(centre,q.normal,q.size*2.4f,hot,10,.25f);
                    colour_at(q.palette,q.heat*std::sqrt(burn)*(.7f+.3f*flicker),near,hot);
                    disc(centre,q.normal,q.size*.8f*(.8f+.2f*flicker),hot,8,.6f);
                }
            }
            float across[3];cross3(q.normal,rel,across);
            if(normalise(across)<1e-6f)continue;
            for(unsigned k=0;k<3;++k) {
                const float lick=.5f+.5f*std::sin(t*(.019f+.008f*float(k))+phase*(1.f+float(k)));
                const float tall=q.size*burn*(k?1.7f:3.f)*(.55f+.45f*lick);
                const float off=(k==1?-.6f:k==2?.6f:0.f)*q.size,lean=.14f*std::sin(t*.011f+phase+2.f*float(k));
                const float foot[3]={rel[0]+across[0]*off,rel[1]+across[1]*off,rel[2]+across[2]*off};
                float dir[3]={-q.normal[0]-across[0]*lean,-q.normal[1]-across[1]*lean,-q.normal[2]-across[2]*lean};
                normalise(dir);
                colour_at(q.palette,q.heat*std::sqrt(burn)*(.8f+.2f*lick),1.f,hot);colour_at(q.palette,q.heat*.3f*std::sqrt(burn),1.f,cold);
                const float keep=near_keep(foot,tall*.5f);
                if(!(keep>0))continue;
                dim(hot,keep);dim(cold,keep);
                streak(foot,dir,tall,q.size*.5f*(.6f+.4f*burn),hot,cold,.6f);
            }
        } else {
            // An explosion's afterglow: a disc facing the viewer, rising and
            // falling. The ground cuts it in a straight line, which large on
            // the screen is a hard edge across the view: there it fades
            // (near_keep, as the first game's streaks do).
            float toward[3]={-rel[0],-rel[1],-rel[2]};
            if(normalise(toward)<1e-6f)continue;
            const float radius=q.size*(.85f+.35f*age),keep=near_keep(rel,radius);
            if(!(keep>0))continue;
            colour_at(q.palette,q.heat*std::sin(3.14159265f*age),keep,hot);
            disc(rel,toward,radius,hot,14,.25f);
        }
    }
    // A tail behind each bit a hit or a blast is throwing, as long as it is fast.
    for(const auto& m:thrown_) {
        float dir[3]={m.vel[0],m.vel[1],m.vel[2]};
        const float speed=normalise(dir);
        if(speed<.5f)continue;
        const float rel[3]={float(m.origin[0]-eye_[0]),float(m.origin[1]-eye_[1]),float(m.origin[2]-eye_[2])};
        const float length=std::min(speed*90.f,m.size*8.f);
        std::uint8_t hot[3],cold[3];
        colour_at(m.palette,.5f+.3f*m.heat,.8f,hot);colour_at(m.palette,.2f,.8f,cold);
        float width=m.size*.4f;
        if(m.laser) {
            const float keep=near_keep(rel,std::max(length*.5f,m.size));
            if(!(keep>0))continue;
            dim(hot,keep);dim(cold,keep);width=thin(rel,width);
        }
        streak(rel,dir,length,width,hot,cold,1.f);
    }
    draw_bolts(ppu,height);
    draw_threads(ppu,height);
    const GLboolean cull=glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    scene_gl::disable(GL_TEXTURE_2D);
    scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);
    glDepthMask(GL_FALSE);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    flush();
    glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
    glDepthMask(GL_TRUE);scene_gl::disable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
    scene_gl::emission_override(-1);
    glPopMatrix();
}

}
