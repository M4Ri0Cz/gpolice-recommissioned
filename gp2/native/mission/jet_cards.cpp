// The jets and flames drawn from cards (jet_cards.hpp): their pictures and corners, and RemasterEffects' part.
#include "jet_cards.hpp"
#include "fire_cards.hpp"
#include "graphics.hpp"
#include "remaster_effects.hpp"
#include <zlib.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace woj::mission::jets {
namespace {
#include "jet_art.inc"
constexpr double TURN=6.283185307179586;
// The look (the design's values, 25 December 2026). Sizes against the original's own sprites, which the engine sizes.
constexpr double FLASH_LONG=558,FLASH_LENGTH=1.33,FLASH_BACK=.06,FLASH_HALF=.21;   // SHP 4979's tongue; ours: its length, the part behind the muzzle, half-width by length
constexpr double FLASH_STAR=184,FLASH_STAR_HALF=1.36;                              // its star's half-width, and ours by it
constexpr double PLUME_BACK=.55,PLUME_AHEAD=1.,POD_HALF=.86,MID_HALF=.96;          // behind the root and past the last sprite, in their half-widths; the body's half-width by the root's
constexpr double PLUME_END_ON=.5;                                                  // what the body loses seen along its axis
constexpr double KNOTS_FROM=.10,KNOTS_TO=.72,KNOTS_HALF=.16,KNOTS_LEVEL=.3,KNOTS_MS=340;   // the knots: their part of the length, half-width by the body's; one period in this time
constexpr double KNOTS_PIXELS=24;                                                  // not on a body shorter than this
constexpr double CAP_AT=.22,CAP_HALF=1.15,CAP_LEVEL=.6;                            // the plume seen along its axis
constexpr double PICTURE_MS=40;                                                    // a plume's pictures are chosen anew this often
constexpr double STAR_FLICKER=.92,STAR_FLICKER_MORE=.16;
constexpr double NEEDLE_LONG=.98,NEEDLE_THIN=.075,NEEDLE_LEVEL=.85,CROSS_LONG=.40,CROSS_LEVEL=.34;
constexpr float NEEDLE_ROSE[3]={1.f,.55f,.75f},WHITE[3]={1.f,1.f,1.f};
constexpr double GOUT_BACK=830,GOUT_AHEAD=3500,GOUT_HALF=420,GOUT_END_ON=.5,GOUT_SIZE=.92,GOUT_SIZE_MORE=.16,GOUT_CLEAR=1.01;   // the last: what a cut flame keeps from the near plane
constexpr double BURST_AT[2]={1900,500},BURST_HALF[2]={680,900},BURST_CLOSE=1200;  // its two bursts; none this near the eye
constexpr double END_ON_FROM=.45,END_ON_TO=.95;                                    // as the engine glows' ENGINE_ENDON_FROM and _TO
constexpr double SEEN=.01;

double dot(const Vec a,const Vec b) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
void cross(const Vec a,const Vec b,Vec out) {out[0]=a[1]*b[2]-a[2]*b[1];out[1]=a[2]*b[0]-a[0]*b[2];out[2]=a[0]*b[1]-a[1]*b[0];}
void on(const Vec from,const Vec along,double by,Vec out) {for(int k=0;k<3;++k)out[k]=from[k]+along[k]*by;}
// The card is in front of the near plane, on the screen and at least two pixels wide, or it is left out. No corner is moved.
void put(Cards& cards,const View& view,const Vec at[4],int cell,double level,const float tint[3],bool flip=false,double u0=0,double u1=1,bool twice=false) {
    unsigned outside=15;double low[2]={1e30,1e30},high[2]={-1e30,-1e30};
    for(int i=0;i<4;++i) {
        const double w=-at[i][2];
        if(!(w>view.near))return;
        const double x=view.x*at[i][0]+view.x0*at[i][2],y=view.y*at[i][1]+view.y0*at[i][2];
        outside&=unsigned(x>w)|unsigned(x<-w)<<1|unsigned(y>w)<<2|unsigned(y<-w)<<3;
        const double p[2]={x/w*.5*view.width,y/w*.5*view.height};
        for(int k=0;k<2;++k){low[k]=std::min(low[k],p[k]);high[k]=std::max(high[k],p[k]);}
    }
    if(outside || std::max(high[0]-low[0],high[1]-low[1])<2)return;
    Card c{};
    c.twice=twice;
    for(int k=0;k<3;++k)c.rgb[k]=std::uint8_t(std::clamp(level*double(tint[k])*(c.twice?.5:1.),0.,1.)*255+.5);
    if(!(c.rgb[0] | c.rgb[1] | c.rgb[2]))return;
    const Place& p=place(cell);
    const float u[2]={float(p.x+p.w*u0),float(p.x+p.w*u1)},v[2]={float(flip?p.y+p.h:p.y),float(flip?p.y:p.y+p.h)};
    for(int i=0;i<4;++i){std::memcpy(c.at[i],at[i],sizeof c.at[i]);c.uv[i][0]=u[i==1 || i==2];c.uv[i][1]=v[i>=2];}
    c.cell=cell;c.level=float(level);cards.push_back(c);
}
void quad(Cards& cards,const View& view,const Vec centre,const Vec right,const Vec up,double half_right,double half_up,int cell,double level,const float tint[3],bool twice=false) {
    Vec at[4];
    for(int k=0;k<3;++k) {
        const double r=right[k]*half_right,u=up[k]*half_up;
        at[0][k]=centre[k]-r+u;at[1][k]=centre[k]+r+u;at[2][k]=centre[k]+r-u;at[3][k]=centre[k]-r-u;
    }
    put(cards,view,at,cell,level,tint,false,0,1,twice);
}
// The picture plane's axes turned by `roll`.
void rolled(double roll,Vec right,Vec up) {right[0]=up[1]=std::cos(roll);right[1]=std::sin(roll);up[0]=-right[1];right[2]=up[2]=0;}
void facing(Cards& cards,const View& view,const Vec centre,double half,double roll,int cell,double level,const float tint[3]=WHITE) {
    Vec right,up;rolled(roll,right,up);quad(cards,view,centre,right,up,half,half,cell,level,tint);
}
void axial(Cards& cards,const View& view,const Vec from,const Vec to,double half,int cell,double level,bool flip,double u0=0,double u1=1) {
    Vec axis,middle,side;
    for(int k=0;k<3;++k){axis[k]=to[k]-from[k];middle[k]=from[k]+to[k];}
    cross(axis,middle,side);
    const double n=std::sqrt(dot(side,side));
    if(!(n>1e-4*std::sqrt(dot(axis,axis)*dot(middle,middle))))return;   // seen exactly along it
    Vec at[4];
    for(int k=0;k<3;++k){const double s=side[k]/n*half;at[0][k]=from[k]+s;at[1][k]=to[k]+s;at[2][k]=to[k]-s;at[3][k]=from[k]-s;}
    put(cards,view,at,cell,level,WHITE,flip,u0,u1);
}
}
const Place& place(int cell) {return places[cell];}
bool paint(std::uint8_t* const* levels,int width,int height,const std::uint8_t* curve) {
    std::vector<std::uint8_t> art(ART_BYTES);
    uLongf size=uLongf(art.size());
    if(uncompress(art.data(),&size,art_packed,ART_PACKED)!=Z_OK || size!=art.size())return false;
    const int columns=width/128,x0=BLOCK_CELL%columns*128,y0=BLOCK_CELL/columns*128;
    if(x0+BLOCK>width || y0+BLOCK>height)return false;
    const std::uint8_t* from=art.data();
    for(int l=0;l<LEVELS;++l)for(int y=0;y<BLOCK>>l;++y) {
        std::uint8_t* to=levels[l]+(std::size_t((y0>>l)+y)*std::size_t(width>>l)+std::size_t(x0>>l))*4;
        for(int x=0;x<BLOCK>>l;++x,to+=4,from+=3)for(int k=0;k<3;++k)to[k]=curve?curve[from[k]]:from[k];
    }
    return true;
}
bool in_view(const View& v,const double c[3],double radius) {
    if(-c[2]+radius<=v.near)return false;
    const double side[4][2]={{v.x,v.x0+1},{-v.x,1-v.x0},{v.y,v.y0+1},{-v.y,1-v.y0}};   // outside where side . (x or y, z) > 0
    for(int k=0;k<4;++k)if(side[k][0]*c[k/2]+side[k][1]*c[2]>radius*std::hypot(side[k][0],side[k][1]))return false;
    return true;
}
float hash(std::uint32_t a,std::uint32_t b,std::uint32_t c) {
    std::uint32_t x=0x9E3779B1u;
    for(const std::uint32_t v:{a,b,c}){if(v==0x80000000u)break;x=(x^v)*0x85EBCA77u+0xC2B2AE3Du;x^=x>>15;}
    x*=0x2C1B3C6Du;x^=x>>12;
    return std::min(float(double(x)/4294967296.),.99999994f);   // never 1: it picks from lists
}
double end_on(const Vec from,const Vec to) {
    Vec axis,middle;
    for(int k=0;k<3;++k){axis[k]=to[k]-from[k];middle[k]=from[k]+to[k];}
    const double n=std::sqrt(dot(axis,axis)*dot(middle,middle));
    const double t=std::clamp(((n>0?std::fabs(dot(axis,middle))/n:1.)-END_ON_FROM)/(END_ON_TO-END_ON_FROM),0.,1.);
    return t*t*(3-2*t);
}
void flash(Cards& cards,const View& view,const Vec origin,const Vec across,const Vec up,const Vec out,float scale,std::uint32_t shot) {
    const double s=double(scale)/256,length=FLASH_LONG*s*FLASH_LENGTH;
    Vec from,to;on(origin,out,-length*FLASH_BACK,from);on(origin,out,length*(1-FLASH_BACK),to);
    axial(cards,view,from,to,length*FLASH_HALF,TONGUE+int(hash(shot,2)*4),1,hash(shot,3)<.5f);
    const double roll=double(hash(shot,4))*TURN,c=std::cos(roll),n=std::sin(roll),half=FLASH_STAR*s*FLASH_STAR_HALF;
    Vec a,b;for(int k=0;k<3;++k){a[k]=across[k]*c+up[k]*n;b[k]=up[k]*c-across[k]*n;}
    quad(cards,view,origin,a,b,half,half,STAR+int(hash(shot,5)*2),1,WHITE);
}
void plume(Cards& cards,const View& view,const Vec root,const Vec axis,const Plume& p,bool middle,std::uint32_t key,double ms) {
    if(!(p.root_half>0))return;
    Vec from,to;on(root,axis,-PLUME_BACK*p.root_half,from);on(root,axis,double(p.far)+PLUME_AHEAD*p.tip_half,to);
    const double length=PLUME_BACK*p.root_half+double(p.far)+PLUME_AHEAD*p.tip_half,half=(middle?MID_HALF:POD_HALF)*p.root_half,end=end_on(from,to);
    const auto step=std::uint32_t(std::int64_t(std::floor(std::max(ms,0.)/PICTURE_MS)));
    axial(cards,view,from,to,half,(middle?MID:POD)+int(hash(key,step,1)*2),1-PLUME_END_ON*end,hash(key,step,2)<.5f);
    // The body's length on the screen; a plume that reaches behind the eye has none.
    double pixels=0;
    if(from[2]<-view.near && to[2]<-view.near)
        pixels=std::hypot((from[0]/-from[2]-to[0]/-to[2])*view.x*.5*view.width,(from[1]/-from[2]-to[1]/-to[2])*view.y*.5*view.height);
    if(pixels>=KNOTS_PIXELS && end<1-SEEN) {
        Vec a,b;on(from,axis,length*KNOTS_FROM,a);on(from,axis,length*KNOTS_TO,b);
        const double way=std::fmod(std::max(ms,0.),KNOTS_MS)/KNOTS_MS,at=.25*(1-way);   // the strip holds four periods, the card shows three
        axial(cards,view,a,b,half*KNOTS_HALF,KNOTS,KNOTS_LEVEL*(1-end),false,at,at+.75);
    }
    if(end<SEEN)return;
    Vec cap;on(root,axis,length*CAP_AT,cap);
    facing(cards,view,cap,half*CAP_HALF,double(hash(key,step,3))*TURN,middle?CAP_MID:CAP_POD,CAP_LEVEL*end);
}
void star(Cards& cards,const View& view,const Vec centre,float half,float roll,const float tint[3],bool rose,std::uint32_t key,std::uint32_t field) {
    const double level=STAR_FLICKER+STAR_FLICKER_MORE*double(hash(key,field,7));
    Vec right,up;rolled(roll,right,up);
    quad(cards,view,centre,right,up,half,half,rose?EXH_ROSE:EXH_WHITE,level,tint,true);
    float needle[3];for(int k=0;k<3;++k)needle[k]=tint[k]*(rose?NEEDLE_ROSE[k]:1.f);
    Vec left;for(int k=0;k<3;++k)left[k]=-right[k];
    quad(cards,view,centre,up,left,NEEDLE_LONG*half,NEEDLE_THIN*half,NEEDLE,NEEDLE_LEVEL*level,needle,true);
    quad(cards,view,centre,right,up,CROSS_LONG*half,NEEDLE_THIN*half,NEEDLE,CROSS_LEVEL*level,needle,true);
}
void gout(Cards& cards,const View& view,const Vec muzzle,const Vec axis,std::uint32_t shot) {
    const double size=GOUT_SIZE+GOUT_SIZE_MORE*double(hash(shot,41));
    Vec from,to;on(muzzle,axis,-GOUT_BACK*size,from);on(muzzle,axis,GOUT_AHEAD*size,to);
    const double end=end_on(from,to);
    // From the seat the flame starts behind the near plane: it is cut where all of its width is in front of it.
    Vec along,middle,side;double cut=0;
    for(int k=0;k<3;++k){along[k]=to[k]-from[k];middle[k]=from[k]+to[k];}
    cross(along,middle,side);
    const double n=std::sqrt(dot(side,side)),need=view.near*GOUT_CLEAR+(n>0?std::fabs(side[2])/n*GOUT_HALF*size:0);
    if(-from[2]<need && -to[2]>need){cut=(need+from[2])/(from[2]-to[2]);on(from,along,cut,from);}
    axial(cards,view,from,to,GOUT_HALF*size,GOUT+int(hash(shot,42)*3),1-GOUT_END_ON*end,hash(shot,43)<.5f,cut);
    if(end<SEEN || cut>0)return;   // a cut flame has no bursts
    for(int i=0;i<2;++i) {
        Vec at;on(muzzle,axis,BURST_AT[i],at);
        if(dot(at,at)<BURST_CLOSE*BURST_CLOSE)continue;
        facing(cards,view,at,BURST_HALF[i]*size,double(hash(shot,i?44:45))*TURN,BURST,end);
    }
}
}

namespace woj::mission {
bool RemasterEffects::jets_ready() const {return enabled_ && (dry_ || (fire_ && fire_->texture));}
// The projection and the picture's size the cards are drawn with: the player's craft is drawn before begin().
jets::View RemasterEffects::jet_view() {
    GLdouble q[16];GLint v[4];glGetDoublev(GL_PROJECTION_MATRIX,q);glGetIntegerv(GL_VIEWPORT,v);
    jets::View out;out.x=q[0];out.x0=q[8];out.y=q[5];out.y0=q[9];out.near=q[14]/(q[10]-1.);out.width=v[2];out.height=v[3];
    return out;
}
// cell: the place in the atlas from which the cards' texture coordinates count.
void RemasterEffects::jet_cards(const std::vector<jets::Card>& cards,int cell) {
    if(cards.empty())return;
    if(dry_) {
        for(const auto& c:cards)drawn_.push_back({cell==jets::BLOCK_CELL?DRAWN_JET:DRAWN_PART,unsigned(c.cell),int(c.rgb[0])<<16|int(c.rgb[1])<<8|int(c.rgb[2]),
            float(std::sqrt((c.at[1][0]-c.at[0][0])*(c.at[1][0]-c.at[0][0])+(c.at[1][1]-c.at[0][1])*(c.at[1][1]-c.at[0][1])+(c.at[1][2]-c.at[0][2])*(c.at[1][2]-c.at[0][2])))*.5f,
            c.level,{(c.at[0][0]+c.at[2][0])*.5,(c.at[0][1]+c.at[2][1])*.5,(c.at[0][2]+c.at[2][2])*.5}});
        return;
    }
    const float bloom=SceneShader::additive_gain;   // the halo of any added light, as the original's sprites have
    const bool twice=cards[0].twice;                // the same for all cards of one call
    auto batch=std::find_if(fire_batches_.begin(),fire_batches_.end(),[&](const FireBatch& b){
        return b.texture==fire_->texture && b.bloom==bloom && b.twice==twice && b.vertices.size()+cards.size()*4<=65535;});
    if(batch==fire_batches_.end()){fire_batches_.push_back({fire_->texture,bloom,{},{},twice});batch=fire_batches_.end()-1;}
    const auto& layout=fire_->layout;
    const float x0=float(cell%layout.columns*layout.size),y0=float(cell/layout.columns*layout.size),w=1.f/float(layout.width),h=1.f/float(layout.height);
    for(const auto& c:cards) {
        const unsigned base=unsigned(batch->vertices.size());
        for(int i=0;i<4;++i)batch->vertices.push_back({float(c.at[i][0]),float(c.at[i][1]),float(c.at[i][2]),1.f,(x0+c.uv[i][0])*w,(y0+c.uv[i][1])*h,{c.rgb[0],c.rgb[1],c.rgb[2],255}});
        for(const unsigned i:{0u,1u,2u,0u,2u,3u})batch->indices.push_back(std::uint16_t(base+i));
    }
}
// Each takes the modelview as it finds it: the craft's axes for the first two, the world for the others.
static void placed(const GLdouble m[16],const double at[3],double out[3],bool way=false) {
    for(int r=0;r<3;++r)out[r]=m[r]*at[0]+m[4+r]*at[1]+m[8+r]*at[2]+(way?0:m[12+r]);
}
bool RemasterEffects::muzzle_flash(const double muzzle[3],int scale,std::uint32_t shot) {
    if(!jets_ready())return false;
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    const double axes[3][3]={{1,0,0},{0,1,0},{0,0,1}};double at[3],eye[3][3];
    placed(m,muzzle,at);for(int k=0;k<3;++k)placed(m,axes[k],eye[k],true);
    std::vector<jets::Card> cards;jets::flash(cards,jet_view(),at,eye[0],eye[1],eye[2],float(scale),shot);
    jet_cards(cards);return true;
}
bool RemasterEffects::jet_plume(const double root[3],const double axis[3],const jets::Plume& plume,bool middle,std::uint32_t key,double ms) {
    if(!jets_ready())return false;
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    double at[3],way[3];placed(m,root,at);placed(m,axis,way,true);
    std::vector<jets::Card> cards;jets::plume(cards,jet_view(),at,way,plume,middle,key,ms);
    jet_cards(cards);return true;
}
bool RemasterEffects::exhaust_star(int model,int scale,int rotation,const float tint[3],const double eye[3],std::uint32_t key,std::uint32_t field) {
    if((model!=4905 && model!=4906) || scale<=0 || !jets_ready())return false;
    std::vector<jets::Card> cards;
    jets::star(cards,dry_?jets::View{}:jet_view(),eye,jets::EXHAUST_HALF*float(scale)/256.f,float(rotation)*6.2831853f/65536.f,tint,model==4905,key,field);
    jet_cards(cards);return true;
}
bool RemasterEffects::raptor_gout(const double muzzle[3],const double axis[3],std::uint32_t shot) {
    if(!jets_ready())return false;
    GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);
    double at[3],way[3];placed(m,muzzle,at);placed(m,axis,way,true);
    std::vector<jets::Card> cards;jets::gout(cards,jet_view(),at,way,shot);
    jet_cards(cards);return true;
}
}
