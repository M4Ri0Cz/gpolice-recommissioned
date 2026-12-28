// Bullet holes and burn marks (surface_marks.h, docs/WEAPON-EFFECTS.md#marks).
//
// Laying follows the sequel's marks::lay (gp2/native/mission/surface_marks.cpp)
// on faces carried back from the screen into the world; the rest keeps the
// marks, their atlas cells and the two draws. Every pool is fixed: when one is
// full the newest is dropped.
#include "surface_marks.h"
#include "surface_marks.hpp"
static_assert(GP_MARK_MISSILE_SCORCH==gp1::marks::cooling::MISSILE_SCORCH && GP_MARK_EXPLOSION_LIFT==gp1::marks::cooling::EXPLOSION_LIFT &&
              float(GP_MARK_EXPLOSION_GLOW_MS)==gp1::marks::cooling::EXPLOSION_GLOW_MS,
              "weapon_fx.c's missile scorch figures are the shared weapon_cooling.hpp's");
extern "C" {
#include "engine_live_material.h"
}
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace gp1::marks {
namespace {
using V3=std::array<double,3>;
double dot(const double a[3],const double b[3]) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
void cross(const double a[3],const double b[3],double o[3]) {
    o[0]=a[1]*b[2]-a[2]*b[1];o[1]=a[2]*b[0]-a[0]*b[2];o[2]=a[0]*b[1]-a[1]*b[0];
}
V3 texel_of(const double to_texel[2][3],const double t0[2],const double origin[3],const V3& p) {
    const double q[3]={p[0]-origin[0],p[1]-origin[1],p[2]-origin[2]};
    return {t0[0]+dot(to_texel[0],q),t0[1]+dot(to_texel[1],q),0};
}
void clip(std::vector<V3>& poly,const double n[3],double d,std::vector<V3>& scratch) {
    scratch.clear();
    if(poly.empty())return;
    V3 a=poly.back();double da=dot(n,a.data())+d;
    for(const auto& b:poly) {
        const double db=dot(n,b.data())+d;
        if((da>=0)!=(db>=0)) {
            const double t=da/(da-db);
            scratch.push_back({a[0]+t*(b[0]-a[0]),a[1]+t*(b[1]-a[1]),a[2]+t*(b[2]-a[2])});
        }
        if(db>=0)scratch.push_back(b);
        a=b;da=db;
    }
    poly.swap(scratch);
}
double area(const std::vector<V3>& p) {
    double sum[3]{};
    for(std::size_t i=1;i+1<p.size();++i) {
        const double a[3]={p[i][0]-p[0][0],p[i][1]-p[0][1],p[i][2]-p[0][2]},b[3]={p[i+1][0]-p[0][0],p[i+1][1]-p[0][1],p[i+1][2]-p[0][2]};
        double c[3];cross(a,b,c);for(int k=0;k<3;++k)sum[k]+=c[k];
    }
    return .5*std::sqrt(dot(sum,sum));
}
struct Candidate {const Face* f;double p0[3],E1[3],E2[3],ng[3];};
// A face's texel map: world -> texel on its plane, and back.
struct Map {double to_texel[2][3],t0[2],origin[3],to_world[3][2];};
bool face_map(const Candidate& c,Map& m) {
    const Face& f=*c.f;
    const double T0[2]={f.st[0][0],f.st[0][1]};
    const double D1[2]={f.st[1][0]-T0[0],f.st[1][1]-T0[1]},D2[2]={f.st[2][0]-T0[0],f.st[2][1]-T0[1]};
    const double det_d=D1[0]*D2[1]-D2[0]*D1[1];
    const double g11=dot(c.E1,c.E1),g12=dot(c.E1,c.E2),g22=dot(c.E2,c.E2),det_g=g11*g22-g12*g12;
    if(std::fabs(det_d)<1e-9 || std::fabs(det_g)<1e-9)return false;
    const double gi[2][2]={{g22/det_g,-g12/det_g},{-g12/det_g,g11/det_g}};
    const double A[2][2]={{D1[0]*gi[0][0]+D2[0]*gi[1][0],D1[0]*gi[0][1]+D2[0]*gi[1][1]},
                          {D1[1]*gi[0][0]+D2[1]*gi[1][0],D1[1]*gi[0][1]+D2[1]*gi[1][1]}};
    for(int r=0;r<2;++r)for(int k=0;k<3;++k)m.to_texel[r][k]=A[r][0]*c.E1[k]+A[r][1]*c.E2[k];
    const double di[2][2]={{D2[1]/det_d,-D2[0]/det_d},{-D1[1]/det_d,D1[0]/det_d}};
    for(int k=0;k<3;++k)for(int r=0;r<2;++r)m.to_world[k][r]=c.E1[k]*di[0][r]+c.E2[k]*di[1][r];
    std::memcpy(m.origin,c.p0,sizeof m.origin);m.t0[0]=T0[0];m.t0[1]=T0[1];
    return true;
}
bool candidate(const Face& f,Candidate& c) {
    c.f=&f;
    for(int k=0;k<3;++k){c.p0[k]=f.p[0][k];c.E1[k]=f.p[1][k]-f.p[0][k];c.E2[k]=f.p[2][k]-f.p[0][k];}
    cross(c.E1,c.E2,c.ng);
    const double length=std::sqrt(dot(c.ng,c.ng));
    if(!(length>1e-6))return false;
    for(double& k:c.ng)k/=length;
    return true;
}
// The candidate the line from the hit along `into` meets, from `front` in
// front of the hit back to `along` in: the first along the line, or with
// `nearest` the one nearest the hit either way. `best` is how far in along the
// line it lies (negative in front of the hit).
const Candidate* meet(const std::vector<Candidate>& candidates,const double contact[3],const double into[3],double front,double along,
                      bool nearest,double& best) {
    best=0;double score=1e300;const Candidate* found=nullptr;
    for(const auto& c:candidates) {
        const double facing=dot(into,c.ng);
        if(std::fabs(facing)<1e-6)continue;
        const double q[3]={c.p0[0]-contact[0],c.p0[1]-contact[1],c.p0[2]-contact[2]};
        const double t=dot(q,c.ng)/facing,s=nearest?std::fabs(t):t;
        if(t<-front || t>along || s>=score)continue;
        const double at[3]={contact[0]+into[0]*t-c.p0[0],contact[1]+into[1]*t-c.p0[1],contact[2]+into[2]*t-c.p0[2]};
        const double g11=dot(c.E1,c.E1),g12=dot(c.E1,c.E2),g22=dot(c.E2,c.E2),det=g11*g22-g12*g12;
        if(std::fabs(det)<1e-9)continue;
        const double x=dot(c.E1,at),y=dot(c.E2,at),a=(g22*x-g12*y)/det,b=(g11*y-g12*x)/det;
        if(a>=-1e-6 && b>=-1e-6 && a+b<=1+1e-6){score=s;best=t;found=&c;}
    }
    return found;
}
double slack_for(int period) {return std::max(GRID_SLACK,GRID_PERIOD_SLACK*period);}
} // namespace

bool axes(const float normal[3],double e1[3],double e2[3]) {
    float u[3],v[3];
    if(!cooling::plane_axes(normal,u,v))return false;
    for(int k=0;k<3;++k){e1[k]=u[k];e2[k]=v[k];}
    return true;
}

void fill(Group& g,const Pattern& p,const double hit[3],const double e1[3],const double e2[3],bool first) {
    g.soot.assign(std::size_t(g.nx)*g.ny*4,0);
    g.ember.assign(std::size_t(g.nx)*g.ny,0);
    const double a[3]={g.to_world[0][0],g.to_world[1][0],g.to_world[2][0]},b[3]={g.to_world[0][1],g.to_world[1][1],g.to_world[2][1]};
    double c[3];cross(a,b,c);
    const double m=g.k*std::sqrt(std::sqrt(dot(c,c)));
    std::int64_t hit_i=0,hit_j=0;
    if(first) {
        const double q[3]={hit[0]-g.origin[0],hit[1]-g.origin[1],hit[2]-g.origin[2]};
        hit_i=std::int64_t(std::floor((g.t0[0]+dot(g.to_texel[0],q))/g.k));
        hit_j=std::int64_t(std::floor((g.t0[1]+dot(g.to_texel[1],q))/g.k));
    }
    for(int row=0;row<g.ny;++row)
        for(int col=0;col<g.nx;++col) {
            const std::int64_t i=g.i0+col,j=g.j0+row;
            const double t[2]={(double(i)+.5)*g.k-g.t0[0],(double(j)+.5)*g.k-g.t0[1]};
            double d[3];
            for(int r=0;r<3;++r)d[r]=g.origin[r]+g.to_world[r][0]*t[0]+g.to_world[r][1]*t[1]-hit[r];
            const auto texel=evaluate(p,dot(d,e1),dot(d,e2),i,j,m,first && i==hit_i && j==hit_j);
            const std::size_t at=std::size_t(row)*g.nx+col;
            const std::uint8_t f=factor_byte(texel.factor);
            g.soot[at*4]=g.soot[at*4+1]=g.soot[at*4+2]=f;
            g.soot[at*4+3]=rank_byte(texel.factor,rank(texel.factor,p.seed,i,j));
            g.ember[at]=ember_byte(texel.ember);
        }
}

bool on_grid(const Group& g,const double p[3][3],const double st[3][2],double shift[2],double* worst) {
    double d[3][2],mean[2]={0,0};
    for(int v=0;v<3;++v) {
        const double q[3]={p[v][0]-g.origin[0],p[v][1]-g.origin[1],p[v][2]-g.origin[2]};
        for(int a=0;a<2;++a){d[v][a]=g.t0[a]+dot(g.to_texel[a],q)-st[v][a];mean[a]+=d[v][a]/3;}
    }
    const int period[2]={g.width,g.height};
    double miss=0;bool ok=true;
    for(int a=0;a<2;++a) {
        shift[a]=period[a]>0?std::round(mean[a]/period[a])*period[a]:0;
        for(int v=0;v<3;++v)miss=std::max(miss,std::fabs(d[v][a]-shift[a]));
        for(int v=0;v<3;++v)if(std::fabs(d[v][a]-shift[a])>slack_for(period[a]))ok=false;
    }
    if(worst)*worst=miss;
    return ok;
}

bool takes(const double p[3][3],const double centre[3],const float normal[3],double slab) {
    const double E1[3]={p[1][0]-p[0][0],p[1][1]-p[0][1],p[1][2]-p[0][2]},E2[3]={p[2][0]-p[0][0],p[2][1]-p[0][1],p[2][2]-p[0][2]};
    double ng[3];cross(E1,E2,ng);
    const double length=std::sqrt(dot(ng,ng));
    if(!(length>1e-6))return false;
    const double n[3]={normal[0],normal[1],normal[2]};
    if(std::fabs(dot(ng,n))/length<=FACING)return false;
    const double q[3]={centre[0]-p[0][0],centre[1]-p[0][1],centre[2]-p[0][2]};
    return std::fabs(dot(q,ng))/length<=slab;
}

bool in_square(const double p[3][3],const double centre[3],const float normal[3],double reach) {
    double e1[3],e2[3];
    if(!axes(normal,e1,e2))return true;
    for(const double* e:{e1,e2}) {
        double lo=1e300,hi=-1e300;
        for(int v=0;v<3;++v) {
            const double q[3]={p[v][0]-centre[0],p[v][1]-centre[1],p[v][2]-centre[2]};
            lo=std::min(lo,dot(q,e));hi=std::max(hi,dot(q,e));
        }
        if(hi<-reach || lo>reach)return false;
    }
    return true;
}

bool near_line(const double p[3][3],bool moving,const double contact[3],const float normal[3],double front,double along,double slab) {
    const double E1[3]={p[1][0]-p[0][0],p[1][1]-p[0][1],p[1][2]-p[0][2]},E2[3]={p[2][0]-p[0][0],p[2][1]-p[0][1],p[2][2]-p[0][2]};
    double ng[3];cross(E1,E2,ng);
    const double length=std::sqrt(dot(ng,ng));
    if(!(length>1e-6))return false;
    double n[3]={normal[0],normal[1],normal[2]};
    const double nl=std::sqrt(dot(n,n));
    if(!(nl>1e-9))return false;
    for(double& k:n)k/=nl;
    const double facing=dot(ng,n)/length;
    if(!moving && std::fabs(facing)<=FACING)return false;
    // The plane's distance from the point contact - n t, for t from -front to along.
    const double q[3]={contact[0]-p[0][0],contact[1]-p[0][1],contact[2]-p[0][2]};
    const double d0=dot(q,ng)/length,a=d0+front*facing,b=d0-along*facing;
    return std::max(a,b)>=-slab && std::min(a,b)<=slab;
}

Laid lay(const std::vector<Face>& faces,const Pattern& p,const double contact[3],const float normal[3],int usable,double within) {
    Laid out;
    double e1[3],e2[3];
    if(!axes(normal,e1,e2)){out.why="the hit has no normal";return out;}
    double n[3]={normal[0],normal[1],normal[2]};
    {const double l=std::sqrt(dot(n,n));for(double& k:n)k/=l;}
    const double reach=p.outer(),slab=slab_of(reach);
    const double into[3]={-n[0],-n[1],-n[2]},along=within>0?within:SURFACE_DEPTH,front=within>0?within:front_for(p.kind);
    const bool nearest=blast(p.kind);
    std::vector<Candidate> candidates;
    unsigned untextured=0,steep=0,degenerate=0;
    for(const auto& f:faces) {
        Candidate c;
        if(!candidate(f,c)){++degenerate;continue;}
        if(!f.moving) {
            if(!f.texture || f.width<=0 || f.height<=0){++untextured;continue;}
            if(std::fabs(dot(c.ng,n))<=FACING){++steep;continue;}
        }
        candidates.push_back(c);
    }
    unsigned apart=0,outside=0,unmapped=0;
    auto report=[&](const char* what) {
        char text[320];
        std::snprintf(text,sizeof text,"%s (%zu faces near: %u untextured, %u at a steep angle, %u degenerate, %u off its plane, "
                      "%u outside the square, %u without a texel map)",what,faces.size(),untextured,steep,degenerate,apart,outside,unmapped);
        return std::string(text);
    };
    // The nearest static surface behind the hit (a blast's: on either side of
    // it) takes the mark, unless something that moves lies more than
    // MOVING_CLEAR nearer the hit: then the round struck that (a craft, a car). A moving face within that of
    // the surface is something lying on it, such as an effect of the
    // original's that weapon_fx.c does not know.
    std::vector<Candidate> still,moving;
    for(const auto& c:candidates)(c.f->moving?moving:still).push_back(c);
    double best=0,best_moving=0;
    const Candidate* met=meet(still,contact,into,front,along,nearest,best);
    const Candidate* met_moving=meet(moving,contact,into,front,along,nearest,best_moving);
    if(!met && !met_moving) {
        // For the trace: where the nearest surface on the line is, out of reach.
        out.why=report("no surface behind the hit");
        double far=0;
        if(meet(still,contact,into,1e7,1e7,true,far)) {
            char tail[96];
            std::snprintf(tail,sizeof tail,"; the nearest on its line lies %.0f %s",std::fabs(far),far<0?"in front":"behind");
            out.why+=tail;
        }
        return out;
    }
    const bool nearer=met_moving && (nearest?std::fabs(best_moving)<std::fabs(best)-MOVING_CLEAR:best_moving<best-MOVING_CLEAR);
    if(!met || nearer) {
        out.depth=met_moving?best_moving:best;out.why=report("the hit lies on a moving model");return out;
    }
    out.depth=best;
    double hit[3];
    for(int k=0;k<3;++k)hit[k]=contact[k]+into[k]*best;
    std::memcpy(out.centre,hit,sizeof out.centre);
    struct Side {double n[3],d;};
    Side sides[4];
    for(int k=0;k<4;++k) {
        const double* e=k<2?e1:e2;const double sign=k%2?1.:-1.;
        for(int r=0;r<3;++r)sides[k].n[r]=sign*e[r];
        sides[k].d=reach-sign*dot(e,hit);
    }
    struct Kept {const Candidate* c;Map map;std::vector<V3> polygon;double distance;bool contains;};
    std::vector<Kept> kept;
    std::vector<V3> scratch;
    for(const auto& c:candidates) {
        if(c.f->moving)continue;
        const double q[3]={hit[0]-c.p0[0],hit[1]-c.p0[1],hit[2]-c.p0[2]};
        const double distance=dot(q,c.ng);
        if(std::fabs(distance)>slab){++apart;continue;}
        Kept f{&c,{},{},std::fabs(distance),false};
        for(int v=0;v<3;++v)f.polygon.push_back({c.f->p[v][0],c.f->p[v][1],c.f->p[v][2]});
        for(const auto& side:sides){clip(f.polygon,side.n,side.d,scratch);if(f.polygon.size()<3)break;}
        if(f.polygon.size()<3 || area(f.polygon)<1){++outside;continue;}
        if(!face_map(c,f.map)){++unmapped;continue;}
        const double g11=dot(c.E1,c.E1),g12=dot(c.E1,c.E2),g22=dot(c.E2,c.E2),det=g11*g22-g12*g12;
        const double x=dot(c.E1,q),y=dot(c.E2,q),a=(g22*x-g12*y)/det,b=(g11*y-g12*x)/det;
        f.contains=a>=-1e-6 && b>=-1e-6 && a+b<=1+1e-6;
        kept.push_back(std::move(f));
    }
    if(kept.empty()){out.why=report("no face within the mark's reach faces the hit");return out;}
    out.faces=unsigned(kept.size());
    const auto own=std::min_element(kept.begin(),kept.end(),[](const Kept& x,const Kept& y){
        return x.contains!=y.contains?x.contains:x.distance<y.distance;});
    std::iter_swap(kept.begin(),own);
    // Then outward from the hit, so each group's map is fitted near where it
    // is next compared.
    auto away=[&](const Kept& k) {
        double c[3]={0,0,0};
        for(const auto& v:k.polygon)for(int r=0;r<3;++r)c[r]+=v[r]/double(k.polygon.size());
        const double d[3]={c[0]-hit[0],c[1]-hit[1],c[2]-hit[2]};
        return dot(d,d);
    };
    std::stable_sort(kept.begin()+1,kept.end(),[&](const Kept& x,const Kept& y){return away(x)<away(y);});
    // Grouping: the same texture, a texel map within MAP_SLACK (the sequel's
    // 1 %: these maps come from corners carried back from the screen) and an
    // offset of whole periods of the texture. Each group's map is fitted by
    // least squares to every corner its faces give so far, in its plane's
    // axes about the hit, so one face's error does not set it.
    struct Building {
        Map map;std::uint32_t texture;int width,height;double normal[3],u1[3],u2[3];
        double M[3][3]{},R[2][3]{};unsigned used=0;
        std::vector<V3> texels,points;std::vector<char> exact;unsigned faces=0;
        void add(const V3& t,const V3& p,const double origin[3]) {
            const double q[3]={p[0]-origin[0],p[1]-origin[1],p[2]-origin[2]};
            const double row[3]={1,dot(q,u1),dot(q,u2)};
            for(int r=0;r<3;++r){for(int c=0;c<3;++c)M[r][c]+=row[r]*row[c];R[0][r]+=row[r]*t[0];R[1][r]+=row[r]*t[1];}
            ++used;
        }
        void solve(const double origin[3]) {
            if(used<3)return;
            double cof[3][3];
            for(int r=0;r<3;++r)for(int c=0;c<3;++c)
                cof[r][c]=M[(c+1)%3][(r+1)%3]*M[(c+2)%3][(r+2)%3]-M[(c+1)%3][(r+2)%3]*M[(c+2)%3][(r+1)%3];
            const double det=M[0][0]*cof[0][0]+M[0][1]*cof[1][0]+M[0][2]*cof[2][0];
            if(!(std::fabs(det)>1e-12*std::max(1.,M[0][0]*M[1][1]*M[2][2])))return;
            double s[2][3];
            for(int a=0;a<2;++a)for(int r=0;r<3;++r){s[a][r]=0;for(int c=0;c<3;++c)s[a][r]+=cof[r][c]*R[a][c]/det;}
            const double det2=s[0][1]*s[1][2]-s[0][2]*s[1][1];
            if(!(std::fabs(det2)>1e-12))return;
            std::memcpy(map.origin,origin,sizeof map.origin);
            map.t0[0]=s[0][0];map.t0[1]=s[1][0];
            for(int a=0;a<2;++a)for(int k=0;k<3;++k)map.to_texel[a][k]=s[a][1]*u1[k]+s[a][2]*u2[k];
            const double inv[2][2]={{s[1][2]/det2,-s[0][2]/det2},{-s[1][1]/det2,s[0][1]/det2}};
            for(int k=0;k<3;++k)for(int r=0;r<2;++r)map.to_world[k][r]=u1[k]*inv[0][r]+u2[k]*inv[1][r];
        }
    };
    std::vector<Building> built;
    auto same_map=[](const Map& g,const Map& f) {
        double scale=0,diff=0;
        for(int r=0;r<2;++r)for(int c=0;c<3;++c){scale=std::max(scale,std::fabs(g.to_texel[r][c]));diff=std::max(diff,std::fabs(g.to_texel[r][c]-f.to_texel[r][c]));}
        return diff<=MAP_SLACK*scale;
    };
    for(const auto& f:kept) {
        Building* into_group=nullptr;double shift[2]{};bool exact=false;
        for(auto& b:built) {
            if(b.texture!=f.c->f->texture || !same_map(b.map,f.map))continue;
            double d[2]={0,0};
            for(const auto& v:f.polygon) {
                const V3 at=texel_of(b.map.to_texel,b.map.t0,b.map.origin,v),own_at=texel_of(f.map.to_texel,f.map.t0,f.map.origin,v);
                d[0]+=(at[0]-own_at[0])/double(f.polygon.size());d[1]+=(at[1]-own_at[1])/double(f.polygon.size());
            }
            const int period[2]={b.width,b.height};
            const double s0=std::round(d[0]/period[0])*period[0],s1=std::round(d[1]/period[1])*period[1];
            if(std::fabs(d[0]-s0)>slack_for(period[0]) || std::fabs(d[1]-s1)>slack_for(period[1]))continue;
            into_group=&b;shift[0]=s0;shift[1]=s1;exact=true;break;
        }
        if(!into_group && built.size()<groups_for(p.kind)) {
            built.push_back({});
            auto& b=built.back();
            b.map=f.map;b.texture=f.c->f->texture;b.width=f.c->f->width;b.height=f.c->f->height;
            std::memcpy(b.normal,f.c->ng,sizeof b.normal);
            const float nf[3]={float(b.normal[0]),float(b.normal[1]),float(b.normal[2])};
            if(!axes(nf,b.u1,b.u2)){std::memcpy(b.u1,e1,sizeof b.u1);std::memcpy(b.u2,e2,sizeof b.u2);}
            into_group=&b;exact=true;
        }
        if(!into_group){into_group=&built.front();out.overflow=true;}
        ++into_group->faces;
        for(std::size_t k=1;k+1<f.polygon.size();++k)
            for(const auto* v:{&f.polygon[0],&f.polygon[k],&f.polygon[k+1]}) {
                V3 t=exact?texel_of(f.map.to_texel,f.map.t0,f.map.origin,*v):texel_of(into_group->map.to_texel,into_group->map.t0,into_group->map.origin,*v);
                if(exact){t[0]+=shift[0];t[1]+=shift[1];into_group->add(t,*v,hit);}
                into_group->texels.push_back(t);into_group->points.push_back(*v);into_group->exact.push_back(exact);
            }
        if(exact)into_group->solve(hit);
    }
    for(std::size_t index=0;index<built.size();++index) {
        auto& b=built[index];
        Group g;
        g.texture=b.texture;g.width=b.width;g.height=b.height;g.faces=b.faces;
        std::memcpy(g.normal,b.normal,sizeof g.normal);
        const V3 t=texel_of(b.map.to_texel,b.map.t0,b.map.origin,V3{hit[0],hit[1],hit[2]});
        std::memcpy(g.origin,hit,sizeof g.origin);g.t0[0]=t[0];g.t0[1]=t[1];
        std::memcpy(g.to_texel,b.map.to_texel,sizeof g.to_texel);std::memcpy(g.to_world,b.map.to_world,sizeof g.to_world);
        double lo[2]={1e300,1e300},hi[2]={-1e300,-1e300};
        for(std::size_t v=0;v<b.texels.size();++v) {
            const auto& t=b.texels[v];
            for(int a=0;a<2;++a){lo[a]=std::min(lo[a],t[a]);hi[a]=std::max(hi[a],t[a]);}
            if(b.exact[v]) {
                const V3 fit=texel_of(g.to_texel,g.t0,g.origin,b.points[v]);
                g.residual=std::max(g.residual,std::max(std::fabs(fit[0]-t[0]),std::fabs(fit[1]-t[1])));
            }
        }
        if(index==0)for(int a=0;a<2;++a){lo[a]=std::min(lo[a],g.t0[a]);hi[a]=std::max(hi[a],g.t0[a]);}
        g.k=std::max(1,int(std::ceil(std::max(hi[0]-lo[0],hi[1]-lo[1])/double(usable-4))));
        g.i0=std::int64_t(std::floor(lo[0]/g.k))-1;g.j0=std::int64_t(std::floor(lo[1]/g.k))-1;
        g.nx=int(std::int64_t(std::floor(hi[0]/g.k))+1-g.i0+1);g.ny=int(std::int64_t(std::floor(hi[1]/g.k))+1-g.j0+1);
        g.nx=std::min(g.nx,usable);g.ny=std::min(g.ny,usable);
        fill(g,p,hit,e1,e2,index==0);
        out.groups.push_back(std::move(g));
    }
    return out;
}
} // namespace gp1::marks

namespace {
using namespace gp1::marks;
constexpr int ATLAS=1024,SMALL=32,LARGE=64,BORDER=2,LEVELS=3;
constexpr int SMALL_CELLS=(ATLAS/SMALL)*(ATLAS/2/SMALL),LARGE_CELLS=(ATLAS/LARGE)*(ATLAS/2/LARGE);
constexpr unsigned MARKS=160,PENDING=32,FACES=8192,EMIT=16384,FIRES=24;
constexpr int COLS=64,ROWS=36;
constexpr double CLOCK_JUMP_MS=1500;

void cell_origin(int cell,int& x,int& y) {
    if(cell<SMALL_CELLS){x=cell%(ATLAS/SMALL)*SMALL;y=cell/(ATLAS/SMALL)*SMALL;}
    else {const int c=cell-SMALL_CELLS;x=c%(ATLAS/LARGE)*LARGE;y=ATLAS/2+c/(ATLAS/LARGE)*LARGE;}
}
// A box-filtered level below `in` (size x size RGBA).
void half(const std::uint8_t* in,int size,std::uint8_t* out) {
    const int h=size/2;
    for(int y=0;y<h;++y)for(int x=0;x<h;++x)for(int c=0;c<4;++c) {
        auto at=[&](int xx,int yy){return int(in[(std::size_t(yy)*size+xx)*4+c]);};
        out[(std::size_t(y)*h+x)*4+c]=std::uint8_t((at(2*x,2*y)+at(2*x+1,2*y)+at(2*x,2*y+1)+at(2*x+1,2*y+1)+2)/4);
    }
}

struct Mark {
    bool used=false;
    unsigned kind=0,spec=0,weight=1;
    Pattern pattern;
    std::uint32_t seed=0;
    double contact[3]{};float normal[3]{};
    double born=0,refreshed=0,ember_from=0,pushed=-1;
    double centre[3]{};
    bool aligned=false,overflow=false,cold=false;
    std::uint32_t blast_seed=0;double blast_origin[3]{};float blast_normal[3]{};
    std::vector<std::array<double,4>> ground_fires;
    std::vector<Group> groups;
    int cells[MAX_GROUPS]{};
    int soot_step=-1,ember_step=-1;
    bool onscreen=false;float rect[4]{};
    unsigned first=0,count=0;
};
struct Pending {
    gp_mark_hit hit;
    bool rected=false;unsigned arrived=0,frame=0,age=0;float rect[4]{};
};
struct Collected {
    std::uint32_t texture;float visibility;std::uint8_t moving,unprojected,valid,pad;
    gp_render_vertex v[3];float box[4];
    double p[3][3];
};
struct Emitted {float visibility;gp_render_vertex v[3];};
// A line lay() may search this frame for a waiting hit (the hit's own, or that
// of a mark it may deepen), with the largest reach, slab and front it may use.
struct Line {unsigned pending;double contact[3];float normal[3];double front,along,slab,reach;};

struct State {
    int level=0;bool on=false,failed=false;int trace=0;
    std::uint32_t soot=0,ember=0;
    Mark marks[MARKS];
    std::vector<int> free_small,free_large;
    Pending pending[PENDING];unsigned pending_count=0;
    std::vector<Line> lines;
    Collected faces[FACES];unsigned face_count=0;
    std::uint64_t static_tiles[ROWS]{},moving_tiles[ROWS]{};
    bool rects_ready=false,any_static=false,any_moving=false;
    float screen[2]{},tile[2]{};
    gp_marks_view view{};bool view_ok=false;double inverse[3][3]{};
    bool game=false;double now=0;std::uint32_t last_tick=0;bool clock_seen=false;unsigned frame=0;
    bool collecting=false;   // this frame copies faces: a hit waits or a mark is kept
    Emitted emitted[EMIT];unsigned emit_count=0;
    std::vector<unsigned> order;
    gp_surface_marks_stats stats{};
    unsigned full_reported=0,report_frame=0;
    std::uint64_t collected_static=0,collected_moving=0,refused=0,matched=0,rejected=0,frames=0;
    double worst_residual=0;
};
State st;

double threshold(const Mark& m) {
    double t=0;
    const double end=m.refreshed+KEEP_MS[m.kind];
    if(st.now>end)t=(st.now-end)/DISSOLVE_MS;
    if(m.pushed>=0)t=std::max(t,(st.now-m.pushed)/PUSHED_MS);
    return t;
}
double ember_life(const Mark& m) {
    if(m.kind!=SCORCH)return EMBER_MS[m.kind];
    return .8*double(cooling::BOMBS[m.spec==GP_MARK_BOMB1000?1:0].scorch_ms);
}
const char* kind_name(unsigned kind) {return kind==BULLET?"bullet mark":kind==LASER?"laser burn":kind==MISSILE?"missile scorch":"scorch";}

void release(Mark& m) {
    for(std::size_t g=0;g<m.groups.size();++g)(m.cells[g]<SMALL_CELLS?st.free_small:st.free_large).push_back(m.cells[g]);
    m.groups.clear();m.count=0;
}
void reset() {
    for(auto& m:st.marks){m.groups.clear();m.ground_fires.clear();m=Mark{};}
    st.free_small.clear();st.free_large.clear();
    for(int c=SMALL_CELLS-1;c>=0;--c)st.free_small.push_back(c);
    for(int c=LARGE_CELLS-1;c>=0;--c)st.free_large.push_back(SMALL_CELLS+c);
    st.pending_count=0;st.face_count=0;st.emit_count=0;st.rects_ready=false;
}
void fail(const char* why) {
    std::fprintf(stderr,"[marks] Marks are off: %s\n",why);
    st.failed=true;st.on=false;reset();
    gp_native_material_marks_observer(nullptr);
}
int take_cell(bool large,const Mark* keep) {
    auto& pool=large?st.free_large:st.free_small;
    while(pool.empty()) {
        Mark* oldest=nullptr;
        for(auto& m:st.marks) {
            if(!m.used || &m==keep || m.groups.empty() || (m.cells[0]>=SMALL_CELLS)!=large)continue;
            if(!oldest || (m.pushed>=0)>(oldest->pushed>=0) ||
               ((m.pushed>=0)==(oldest->pushed>=0) && m.refreshed<oldest->refreshed))oldest=&m;
        }
        if(!oldest)return -1;
        release(*oldest);oldest->used=false;
    }
    const int cell=pool.back();pool.pop_back();
    return cell;
}
bool atlases() {
    if(st.soot && st.ember)return true;
    const std::uint8_t neutral[4]={128,128,128,0},dark[4]={0,0,0,0};
    if(!st.soot)st.soot=gp_render_atlas_rgba(ATLAS,LEVELS,neutral);
    if(st.soot && !st.ember)st.ember=gp_render_atlas_rgba(ATLAS,LEVELS,dark);
    if(!st.soot || !st.ember) {
        char why[600];std::snprintf(why,sizeof why,"the atlas could not be created (%s)",gp_render_error());
        if(st.soot)gp_render_texture_release(st.soot);
        st.soot=st.ember=0;fail(why);return false;
    }
    // The embers glow in the bloom as the aftermath's light does.
    if(!gp_render_texture_emission(st.ember,1.f,nullptr,0) && st.trace)
        std::fprintf(stderr,"[marks] the embers take no bloom: %s\n",gp_render_error());
    return true;
}
// One atlas cell of a group, at a dissolve step (soot) or a cooling step (embers).
bool upload(const Mark& m,std::size_t index,bool ember) {
    const Group& g=m.groups[index];
    int x=0,y=0;cell_origin(m.cells[index],x,y);
    const int size=m.cells[index]<SMALL_CELLS?SMALL:LARGE;
    static std::uint8_t level[LEVELS][LARGE*LARGE*4];
    std::uint8_t* base=level[0];
    if(!ember) {
        for(int i=0;i<size*size;++i){base[i*4]=base[i*4+1]=base[i*4+2]=128;base[i*4+3]=0;}
        // A marked texel stays while its rank beats the dissolve.
        const int step=std::max(m.soot_step,0);
        static bool live[LARGE*LARGE];std::memset(live,0,sizeof live);
        for(int row=0;row<g.ny;++row)for(int col=0;col<g.nx;++col) {
            const std::uint8_t* t=&g.soot[(std::size_t(row)*g.nx+col)*4];
            if(t[3]>step) {
                const int at=(row+BORDER)*size+col+BORDER;
                live[at]=true;base[at*4]=t[0];base[at*4+1]=t[1];base[at*4+2]=t[2];base[at*4+3]=255;
            }
        }
        // A ring round the live texels is drawn too, unchanged (factor 1):
        // filtered, the soot fades into the surface over a texel as the
        // sequel's does (it draws wherever the filtered rank is above zero).
        for(int yy=1;yy+1<size;++yy)for(int xx=1;xx+1<size;++xx) {
            const int at=yy*size+xx;
            if(live[at])continue;
            bool near=false;
            for(int dy=-1;dy<=1 && !near;++dy)for(int dx=-1;dx<=1;++dx)if(live[at+dy*size+dx]){near=true;break;}
            if(near)base[at*4+3]=255;
        }
    } else {
        std::memset(base,0,std::size_t(size)*size*4);
        const int step=std::max(m.ember_step,0);
        for(int row=0;row<g.ny;++row)for(int col=0;col<g.nx;++col) {
            const std::uint8_t e=g.ember[std::size_t(row)*g.nx+col];
            const int at=(row+BORDER)*size+col+BORDER;
            base[at*4]=base[at*4+1]=base[at*4+2]=e;base[at*4+3]=e>step?255:0;
        }
    }
    for(int l=1;l<LEVELS;++l)half(level[l-1],size>>(l-1),level[l]);
    for(int l=0;l<LEVELS;++l)
        if(!gp_render_atlas_update(ember?st.ember:st.soot,l,x>>l,y>>l,size>>l,size>>l,level[l])) {
            char why[600];std::snprintf(why,sizeof why,"an atlas update failed (%s)",gp_render_error());fail(why);return false;
        }
    ++st.stats.uploads;
    return true;
}
bool upload_all(Mark& m) {
    for(std::size_t g=0;g<m.groups.size();++g)if(!upload(m,g,false) || !upload(m,g,true))return false;
    return true;
}

// Camera space and back (weapon_fx.c camera(), native_shadow_surfaces.c unproject()).
bool view_now() {
    if(st.view_ok)return true;
    if(!gp_weapon_fx_view(&st.view))return false;
    double a[3][3];
    for(int i=0;i<3;++i)for(int j=0;j<3;++j)a[i][j]=st.view.c[j*3+i];
    double cof[3][3];
    for(int r=0;r<3;++r)for(int c=0;c<3;++c)
        cof[r][c]=a[(c+1)%3][(r+1)%3]*a[(c+2)%3][(r+2)%3]-a[(c+1)%3][(r+2)%3]*a[(c+2)%3][(r+1)%3];
    const double det=a[0][0]*cof[0][0]+a[0][1]*cof[1][0]+a[0][2]*cof[2][0];
    if(!(std::fabs(det)>1e-12))return false;
    for(int r=0;r<3;++r)for(int c=0;c<3;++c)st.inverse[r][c]=cof[r][c]/det;
    st.screen[0]=2*st.view.origin_x;st.screen[1]=2*st.view.origin_y;
    if(!(st.screen[0]>0 && st.screen[1]>0))return false;
    st.tile[0]=st.screen[0]/COLS;st.tile[1]=st.screen[1]/ROWS;
    st.view_ok=true;
    return true;
}
bool project(const double p[3],double& x,double& y) {
    double cam[3];
    for(int i=0;i<3;++i){cam[i]=0;for(int j=0;j<3;++j)cam[i]+=(p[j]-st.view.eye[j])*st.view.c[j*3+i];}
    if(cam[2]<st.view.near_z)return false;
    x=st.view.origin_x+st.view.focal_x*cam[0]/cam[2]*.5;
    y=st.view.origin_y-st.view.focal_y*cam[1]/cam[2]*.5;
    return true;
}
void unproject(const gp_render_vertex& v,double out[3]) {
    const double z=16./v.reciprocal_w;
    const double q[3]={(double(v.x)-st.view.origin_x)*2*z/st.view.focal_x,(st.view.origin_y-double(v.y))*2*z/st.view.focal_y,z};
    for(int r=0;r<3;++r){out[r]=st.view.eye[r];for(int c=0;c<3;++c)out[r]+=st.inverse[r][c]*q[c];}
}
// The screen box round a region on a surface: `reach` either way along its
// axes, `front` out along the normal and `back` in. False when it is off the
// screen; the whole screen when part of it is behind the eye.
bool region_box(const double centre[3],const float normal[3],double reach,double front,double back,float box[4]) {
    double e1[3],e2[3];
    if(!axes(normal,e1,e2))return false;
    double lo[2]={1e300,1e300},hi[2]={-1e300,-1e300};
    for(int c=0;c<8;++c) {
        const double a=c&1?reach:-reach,b=c&2?reach:-reach,h=c&4?front:-back;
        const double p[3]={centre[0]+e1[0]*a+e2[0]*b+normal[0]*h,centre[1]+e1[1]*a+e2[1]*b+normal[1]*h,centre[2]+e1[2]*a+e2[2]*b+normal[2]*h};
        double x,y;
        if(!project(p,x,y)){lo[0]=lo[1]=-1e300;hi[0]=hi[1]=1e300;break;}
        lo[0]=std::min(lo[0],x);lo[1]=std::min(lo[1],y);hi[0]=std::max(hi[0],x);hi[1]=std::max(hi[1],y);
    }
    if(hi[0]<0 || hi[1]<0 || lo[0]>st.screen[0] || lo[1]>st.screen[1])return false;
    box[0]=float(std::max(lo[0],-1.));box[1]=float(std::max(lo[1],-1.));
    box[2]=float(std::min(hi[0],double(st.screen[0])+1));box[3]=float(std::min(hi[1],double(st.screen[1])+1));
    return true;
}
void tiles_set(std::uint64_t* rows,const float box[4]) {
    const int c0=std::clamp(int(box[0]/st.tile[0]),0,COLS-1),c1=std::clamp(int(box[2]/st.tile[0]),0,COLS-1);
    const int r0=std::clamp(int(box[1]/st.tile[1]),0,ROWS-1),r1=std::clamp(int(box[3]/st.tile[1]),0,ROWS-1);
    const std::uint64_t bits=(c1-c0==63?~0ull:((1ull<<(c1-c0+1))-1))<<c0;
    for(int r=r0;r<=r1;++r)rows[r]|=bits;
}
bool overlaps(const float a[4],const float b[4]) {return a[0]<=b[2] && b[0]<=a[2] && a[1]<=b[3] && b[1]<=a[3];}
Pattern pattern_for(const gp_mark_hit& h,std::uint32_t seed,unsigned hits) {
    if(h.kind==BULLET)return bullet(seed,hits);
    if(h.kind==LASER)return laser(seed,hits);
    if(h.kind==MISSILE)return missile_scorch(seed,double(h.reach));
    const double reach=h.spec==GP_MARK_BOMBLET?double(h.reach):double(cooling::BOMBS[h.spec==GP_MARK_BOMB1000?1:0].reach);
    return scorch(seed,reach,{},{});
}
// How far from a bullet hole or a laser burn a round or a beam deepens it.
double merge_reach(unsigned kind) {return kind==BULLET?ROUND/2:double(cooling::LASER_SCAR_REACH)*LASER_SIZE;}
// The largest mark a hit may make: a hole or a burn deepened to its widest.
double largest_reach(const gp_mark_hit& h) {
    if(h.kind==BULLET)return bullet(0,4).outer();
    if(h.kind==LASER)return laser(0,16).outer();
    return pattern_for(h,0,1).outer();
}
// How far round a waiting hit its faces are collected: the largest mark it
// may make, and for a bullet or a laser the mark it may join.
double pending_reach(const gp_mark_hit& h) {
    return largest_reach(h)+(h.kind==BULLET || h.kind==LASER?merge_reach(h.kind):0);
}
// The lines lay() may search for the waiting hit `index`: its own and, for a
// bullet or a laser, that of each mark it may deepen, a kept one or one an
// earlier hit lays this frame (lay_pending() and the sequel's
// SurfaceMarks::add choose among these).
void add_lines(unsigned index) {
    const gp_mark_hit& h=st.pending[index].hit;
    const double reach=largest_reach(h),slab=slab_of(reach)+COPY_MARGIN;
    const double front=(h.within>0?h.within:front_for(Kind(h.kind)))+COPY_MARGIN,along=(h.within>0?h.within:SURFACE_DEPTH)+COPY_MARGIN;
    auto add=[&](const double contact[3],const float normal[3]) {
        Line l{index,{contact[0],contact[1],contact[2]},{normal[0],normal[1],normal[2]},front,along,slab,copy_square(reach)};
        st.lines.push_back(l);
    };
    const double own[3]={double(h.origin[0]),double(h.origin[1]),double(h.origin[2])};
    add(own,h.normal);
    if(h.kind!=BULLET && h.kind!=LASER)return;
    const double near=merge_reach(h.kind);
    auto joins=[&](const double contact[3],const float normal[3]) {
        double d[3];for(int k=0;k<3;++k)d[k]=own[k]-contact[k];
        const double facing=double(h.normal[0])*normal[0]+double(h.normal[1])*normal[1]+double(h.normal[2])*normal[2];
        return dot(d,d)<=near*near && facing>=.7;
    };
    for(const auto& m:st.marks)
        if(m.used && m.kind==h.kind && m.pushed<0 && joins(m.contact,m.normal))add(m.contact,m.normal);
    for(unsigned i=0;i<st.pending_count;++i) {
        const gp_mark_hit& q=st.pending[i].hit;
        if(i==index || q.kind!=h.kind)continue;
        const double at[3]={double(q.origin[0]),double(q.origin[1]),double(q.origin[2])};
        if(joins(at,q.normal))add(at,q.normal);
    }
}
void build_rects() {
    st.rects_ready=true;st.any_static=st.any_moving=false;st.lines.clear();
    std::memset(st.static_tiles,0,sizeof st.static_tiles);std::memset(st.moving_tiles,0,sizeof st.moving_tiles);
    bool wanted=st.pending_count>0;
    for(const auto& m:st.marks)wanted=wanted || (m.used && !m.groups.empty());
    if(!wanted || !view_now())return;
    for(auto& m:st.marks) {
        m.onscreen=false;m.count=0;
        if(!m.used || m.groups.empty())continue;
        const double reach=m.pattern.outer(),slab=slab_of(reach);
        if(!region_box(m.centre,m.normal,reach,slab,slab,m.rect)) {
            if(st.trace>=3)std::fprintf(stderr,"[marks-gather] frame %u %s at %.0f %.0f %.0f: off the screen\n",st.frame,kind_name(m.kind),
                                        m.centre[0],m.centre[1],m.centre[2]);
            continue;
        }
        m.onscreen=true;tiles_set(st.static_tiles,m.rect);st.any_static=true;
    }
    for(unsigned i=0;i<st.pending_count;++i) {
        auto& p=st.pending[i];
        // A hit seen this frame waits: its faces are copied on the next.
        if(p.rected || p.arrived==st.frame)continue;
        const double contact[3]={double(p.hit.origin[0]),double(p.hit.origin[1]),double(p.hit.origin[2])};
        p.rected=true;p.frame=st.frame;
        if(!region_box(contact,p.hit.normal,pending_reach(p.hit)+64,(p.hit.within>0?p.hit.within:front_for(Kind(p.hit.kind)))+64,(p.hit.within>0?p.hit.within:SURFACE_DEPTH)+64,p.rect)){p.rect[0]=1;p.rect[2]=0;continue;}
        tiles_set(st.static_tiles,p.rect);tiles_set(st.moving_tiles,p.rect);st.any_static=st.any_moving=true;
        add_lines(i);
    }
}
bool ensure_world(Collected& f) {
    if(f.unprojected)return f.valid;
    f.unprojected=1;f.valid=0;
    for(int v=0;v<3;++v){if(!(f.v[v].reciprocal_w>0))return false;unproject(f.v[v],f.p[v]);}
    f.valid=1;return true;
}
// Whether a face over a mark's or a hit's screen box is of use this frame
// (docs/WEAPON-EFFECTS.md#marks-pool): gather() draws it under a kept mark
// (one of the mark's textures, or any with more grids than groups, on the
// mark's plane), or lay() could meet or keep it for a waiting hit. Before 18
// December 2026 the pool took every face over a box. Close to a missile
// scorch its box is the whole screen, so the pool filled with the rest of the
// city before the scorch's own faces came, and the scorch went.
bool wanted(Collected& f) {
    if(!f.moving)
        for(const auto& m:st.marks) {
            if(!m.used || m.groups.empty() || !m.onscreen || !overlaps(f.box,m.rect))continue;
            bool own=m.overflow;
            for(const auto& g:m.groups)own=own || g.texture==f.texture;
            if(!own)continue;
            if(!ensure_world(f))return false;
            if(takes(f.p,m.centre,m.normal,slab_of(m.pattern.outer())))return true;
        }
    for(const auto& l:st.lines) {
        const Pending& p=st.pending[l.pending];
        if(p.rect[0]>p.rect[2] || !overlaps(f.box,p.rect))continue;
        if(!ensure_world(f))return false;
        if(near_line(f.p,f.moving,l.contact,l.normal,l.front,l.along,l.slab) && in_square(f.p,l.contact,l.normal,l.reach))return true;
    }
    return false;
}
bool to_face(Collected& c,Face& f) {
    if(!ensure_world(c))return false;
    f.texture=c.texture;f.moving=c.moving;f.width=f.height=0;
    if(c.texture && !c.moving)gp_render_texture_size(c.texture,&f.width,&f.height);
    std::memcpy(f.p,c.p,sizeof f.p);
    for(int v=0;v<3;++v){f.st[v][0]=double(c.v[v].u)*f.width;f.st[v][1]=double(c.v[v].v)*f.height;}
    return true;
}
void trace_hit(const gp_mark_hit& h,const char* what) {
    if(st.trace)std::fprintf(stderr,"[marks] %s hit at %d %d %d (normal %.2f %.2f %.2f) %s\n",kind_name(h.kind),
                             h.origin[0],h.origin[1],h.origin[2],h.normal[0],h.normal[1],h.normal[2],what);
}
void layout(Mark& m) {
    if(m.kind!=SCORCH)return;
    double e1[3],e2[3];
    if(!axes(m.normal,e1,e2))return;
    std::vector<Spot> patches,fires;
    auto into_plane=[&](const double world[3],double r) {
        const double d[3]={world[0]-m.centre[0],world[1]-m.centre[1],world[2]-m.centre[2]};
        return Spot{dot(d,e1),dot(d,e2),r};
    };
    if(m.aligned) {
        const auto& bomb=cooling::BOMBS[m.spec==GP_MARK_BOMB1000?1:0];
        std::vector<Spot> local_patches,local_fires;
        scorch_layout(bomb,m.blast_seed,local_patches,local_fires);
        float u[3],v[3];
        if(cooling::plane_axes(m.blast_normal,u,v)) {
            auto place=[&](const Spot& s) {
                const double w[3]={m.blast_origin[0]+u[0]*s.x+v[0]*s.y,m.blast_origin[1]+u[1]*s.x+v[1]*s.y,m.blast_origin[2]+u[2]*s.x+v[2]*s.y};
                return into_plane(w,s.r);
            };
            for(const auto& s:local_patches)patches.push_back(place(s));
            for(const auto& s:local_fires)fires.push_back(place(s));
        }
    }
    for(const auto& f:m.ground_fires)fires.push_back(into_plane(f.data(),f[3]));
    m.pattern=scorch(m.seed,m.pattern.reach,std::move(patches),std::move(fires));
}
void refill(Mark& m) {
    double e1[3],e2[3];
    if(!axes(m.normal,e1,e2))return;
    for(std::size_t g=0;g<m.groups.size();++g)fill(m.groups[g],m.pattern,m.centre,e1,e2,g==0);
}
// A bullet, laser or missile hit's surface, for its remastered layers
// (weapon_fx.c, docs/WEAPON-EFFECTS.md#marks-surface): the point, or nullptr
// when none.
void report(const gp_mark_hit& h,const double* point) {
    if(h.kind!=SCORCH || h.within>0)gp_weapon_fx_hit_surface(h.seed,h.kind,point!=nullptr,point);
}
// Where a hit at c meets a mark's surface: along its own normal onto the plane
// through the mark's centre. False when it faces away from the mark (the rule
// that deepens a mark asks for a facing of .7 or more).
bool onto(const Mark& m,const double c[3],const float normal[3],double out[3]) {
    double n[3]={normal[0],normal[1],normal[2]};
    const double length=std::sqrt(dot(n,n));
    if(!(length>1e-9))return false;
    for(double& k:n)k/=length;
    const double mn[3]={m.normal[0],m.normal[1],m.normal[2]};
    const double facing=dot(n,mn);
    if(facing<.7)return false;
    const double d[3]={c[0]-m.centre[0],c[1]-m.centre[1],c[2]-m.centre[2]};
    const double t=dot(d,mn)/facing;
    for(int k=0;k<3;++k)out[k]=c[k]-n[k]*t;
    return true;
}
// Lays one waiting hit on the faces collected round it this frame.
void lay_pending(const Pending& p) {
    const gp_mark_hit& h=p.hit;
    if(p.rect[0]>p.rect[2]){trace_hit(h,"leaves no mark: it is off the screen");++st.stats.dropped;report(h,nullptr);return;}
    std::vector<Face> faces;
    for(unsigned i=0;i<st.face_count;++i) {
        Collected& c=st.faces[i];
        if(!overlaps(c.box,p.rect))continue;
        Face f;
        if(to_face(c,f))faces.push_back(f);
    }
    const double contact_hit[3]={double(h.origin[0]),double(h.origin[1]),double(h.origin[2])};
    // A round into a hole, or a laser hit within its scar's reach, deepens
    // that mark and restarts its time (the sequel's SurfaceMarks::add).
    Mark* merge=nullptr;
    if(h.kind==BULLET || h.kind==LASER) {
        const double reach=merge_reach(h.kind);
        for(auto& m:st.marks) {
            if(!m.used || m.kind!=h.kind || m.pushed>=0)continue;
            double d[3];for(int k=0;k<3;++k)d[k]=contact_hit[k]-m.contact[k];
            const double facing=double(h.normal[0])*m.normal[0]+double(h.normal[1])*m.normal[1]+double(h.normal[2])*m.normal[2];
            if(dot(d,d)>reach*reach || facing<.7)continue;
            merge=&m;break;
        }
    }
    const std::uint32_t seed=merge?merge->seed:cooling::hash(h.seed*2654435761u+0x51u*(h.kind+1u));
    Pattern pattern=pattern_for(h,seed,merge?merge->pattern.hits+1:1);
    const double* contact=merge?merge->contact:contact_hit;
    const float* normal=merge?merge->normal:h.normal;
    const bool large=h.kind!=BULLET;
    Laid laid=lay(faces,pattern,contact,normal,(large?LARGE:SMALL)-2*BORDER,h.kind==SCORCH?h.within:0);
    if(st.trace) {
        char what[512];
        if(laid.groups.empty())std::snprintf(what,sizeof what,"leaves no mark: %s",laid.why.c_str());
        else {
            int n=std::snprintf(what,sizeof what,"%s: surface %.0f %s along the normal, %zu group(s), %u face(s), hits %u",
                                merge?"deepens its mark":"lays a mark",std::fabs(laid.depth),laid.depth<0?"in front":"in",
                                laid.groups.size(),laid.faces,pattern.hits);
            for(const auto& g:laid.groups)if(n>0 && n<int(sizeof what))n+=std::snprintf(what+n,sizeof what-n,"; k %d %dx%d, %u face(s), residual %.2f",g.k,g.nx,g.ny,g.faces,g.residual);
            if(laid.overflow && n>0 && n<int(sizeof what))std::snprintf(what+n,sizeof what-n,"; more grids through the first");
        }
        trace_hit(h,what);
        if(!laid.groups.empty() || laid.why.rfind("no surface",0)!=0)
            std::fprintf(stderr,"[marks-depth] kind=%u depth=%.1f laid=%d faces=%zu\n",h.kind,laid.depth,!laid.groups.empty(),faces.size());
        if(st.trace>1) {
            std::size_t all[2]={0,0},near[2]={0,0};
            for(std::size_t i=0;i<st.face_count;++i){const Collected& c=st.faces[i];++all[c.moving];if(overlaps(c.box,p.rect))++near[c.moving];}
            std::fprintf(stderr,"[marks-faces] this frame %zu static and %zu moving faces; %zu and %zu over the hit's box %.0f %.0f %.0f %.0f\n",
                         all[0],all[1],near[0],near[1],p.rect[0],p.rect[1],p.rect[2],p.rect[3]);
        }
    }
    for(const auto& g:laid.groups)st.worst_residual=std::max(st.worst_residual,g.residual);
    // The hit's remastered layers stand where its mark lies: the mark's
    // centre, or, for a hit that deepens a mark, its own point on that mark.
    // A missile's explosion stands over its scorch's centre.
    if(h.kind!=SCORCH || h.within>0) {
        double own[3];
        if(merge && onto(*merge,contact_hit,h.normal,own))report(h,own);
        else report(h,laid.groups.empty()?nullptr:laid.centre);
    }
    if(laid.groups.empty()) {
        // A round whose surface cannot be found again still deepens its mark
        // where it lies (the cells are uploaded again by steps()).
        if(merge) {
            merge->pattern=pattern;merge->refreshed=merge->ember_from=st.now;refill(*merge);
            merge->soot_step=merge->ember_step=-1;++st.stats.merged;
        } else ++st.stats.dropped;
        return;
    }
    if(!atlases())return;
    Mark* m=merge;
    if(!m) {
        // Each kind keeps its own ring: the oldest is pushed out to make room.
        const unsigned weight=h.kind==SCORCH && h.spec==GP_MARK_BOMB1000?2:1;
        for(;;) {
            unsigned used=0;Mark* oldest=nullptr;
            for(auto& q:st.marks)if(q.used && q.kind==h.kind && q.pushed<0) {
                used+=q.weight;
                if(!oldest || q.refreshed<oldest->refreshed)oldest=&q;
            }
            if(used+weight<=RING[h.kind] || !oldest)break;
            oldest->pushed=st.now;
        }
        for(auto& q:st.marks)if(!q.used){m=&q;break;}
        if(!m) {
            // Every slot is taken (pushed-out marks still dissolving): the
            // oldest pushed-out one goes at once.
            for(auto& q:st.marks)if(q.used && q.pushed>=0 && (!m || q.pushed<m->pushed))m=&q;
            if(!m){++st.stats.dropped;return;}
            release(*m);
        }
        *m=Mark{};
        m->used=true;m->kind=h.kind;m->spec=h.spec;m->weight=weight;m->seed=seed;m->cold=h.cold!=0;
        m->born=m->refreshed=m->ember_from=st.now;
        std::memcpy(m->contact,contact_hit,sizeof m->contact);std::memcpy(m->normal,h.normal,sizeof m->normal);
        if(h.kind==SCORCH && h.spec!=GP_MARK_BOMBLET) {
            m->aligned=true;m->blast_seed=h.seed;
            for(int k=0;k<3;++k){m->blast_origin[k]=h.origin[k];m->blast_normal[k]=h.normal[k];}
        }
        if(h.kind==SCORCH && h.spec==GP_MARK_BOMBLET)
            for(unsigned f=0;f<h.fires && f<4;++f)m->ground_fires.push_back({h.fire[f][0],h.fire[f][1],h.fire[f][2],h.fire[f][3]});
        ++st.stats.laid;
    } else {
        release(*m);
        m->refreshed=m->ember_from=st.now;
        ++st.stats.merged;
    }
    m->pattern=std::move(pattern);
    m->overflow=laid.overflow;
    std::memcpy(m->centre,laid.centre,sizeof m->centre);
    for(std::size_t g=0;g<laid.groups.size();++g) {
        const int cell=take_cell(large,m);
        if(cell<0) {
            for(std::size_t k=0;k<g;++k)(large?st.free_large:st.free_small).push_back(m->cells[k]);
            m->used=false;++st.stats.dropped;
            if(st.trace)std::fprintf(stderr,"[marks] the atlas is full: the mark is dropped\n");
            return;
        }
        m->cells[g]=cell;
    }
    m->groups=std::move(laid.groups);
    if(m->kind==SCORCH){layout(*m);refill(*m);}
    // Drawn from this frame: the faces round the hit are the ones collected.
    if(merge && m->onscreen)for(int k=0;k<2;++k){m->rect[k]=std::min(m->rect[k],p.rect[k]);m->rect[k+2]=std::max(m->rect[k+2],p.rect[k+2]);}
    else std::memcpy(m->rect,p.rect,sizeof m->rect);
    m->onscreen=true;
    m->soot_step=0;m->ember_step=0;
    upload_all(*m);
}
// The soot and ember steps a mark's cells are drawn at now: re-uploaded
// when the dissolve or the cooling takes a texel away.
void steps(Mark& m) {
    const int soot=int(std::floor(std::min(1.,threshold(m))*255));
    int ember=255;
    const double age=st.now-m.ember_from,life=ember_life(m);
    if(m.pushed<0 && age>=0 && age<life) {
        const double cool=std::pow(1.-age/life,1.5);
        ember=int(std::floor((1.-cool)/1.25*255));
    }
    const bool soot_changed=soot!=m.soot_step,ember_changed=ember!=m.ember_step;
    m.soot_step=soot;m.ember_step=ember;
    for(std::size_t g=0;g<m.groups.size();++g) {
        if(soot_changed && !upload(m,g,false))return;
        if(ember_changed && !upload(m,g,true))return;
    }
}
// One collected triangle drawn again through a group: clipped to the mask in
// mask-texel space (corners interpolated in clip space, so they stay on the
// face's plane), with atlas coordinates and the depth offset of
// glPolygonOffset(-1, -2) the sequel uses.
void emit(const Collected& f,const double mask[3][2],const Mark& m,std::size_t index) {
    const Group& g=m.groups[index];
    int cx=0,cy=0;cell_origin(m.cells[index],cx,cy);
    struct C {double X,Y,Z,W,mx,my;};
    C poly[12],scratch[12];int count=3;
    for(int v=0;v<3;++v) {
        const double w=1./f.v[v].reciprocal_w;
        poly[v]={f.v[v].x*w,f.v[v].y*w,f.v[v].depth*w,w,mask[v][0],mask[v][1]};
    }
    for(int side=0;side<4 && count>=3;++side) {
        const int axis=side>>1;const double limit=side&1?(axis?g.ny:g.nx):0.;
        auto value=[&](const C& c){const double a=axis?c.my:c.mx;return side&1?limit-a:a-limit;};
        int out=0;
        for(int i=0;i<count;++i) {
            const C& a=poly[(i+count-1)%count];const C& b=poly[i];
            const double da=value(a),db=value(b);
            if((da>=0)!=(db>=0) && out<12) {
                const double t=da/(da-db);
                scratch[out++]={a.X+t*(b.X-a.X),a.Y+t*(b.Y-a.Y),a.Z+t*(b.Z-a.Z),a.W+t*(b.W-a.W),a.mx+t*(b.mx-a.mx),a.my+t*(b.my-a.my)};
            }
            if(db>=0 && out<12)scratch[out++]=b;
        }
        count=out;std::memcpy(poly,scratch,sizeof(C)*count);
    }
    if(count<3)return;
    gp_render_vertex v[12];
    for(int i=0;i<count;++i) {
        const C& c=poly[i];
        v[i].reciprocal_w=float(1./c.W);v[i].x=float(c.X/c.W);v[i].y=float(c.Y/c.W);v[i].depth=float(c.Z/c.W);
        v[i].u=float((cx+BORDER+c.mx)/ATLAS);v[i].v=float((cy+BORDER+c.my)/ATLAS);
        v[i].rgba[0]=v[i].rgba[1]=v[i].rgba[2]=v[i].rgba[3]=255;
    }
    for(int i=1;i+1<count;++i) {
        if(st.emit_count>=EMIT){++st.stats.full;return;}
        Emitted& e=st.emitted[st.emit_count];
        e.visibility=f.visibility;e.v[0]=v[0];e.v[1]=v[i];e.v[2]=v[i+1];
        // The depth's slope across the triangle (window depth is linear in
        // screen space), in logical pixels, which are no smaller than the
        // drawable's here, plus two steps of a 24-bit depth buffer.
        const double ax=e.v[1].x-e.v[0].x,ay=e.v[1].y-e.v[0].y,az=e.v[1].depth-e.v[0].depth;
        const double bx=e.v[2].x-e.v[0].x,by=e.v[2].y-e.v[0].y,bz=e.v[2].depth-e.v[0].depth;
        const double det=ax*by-ay*bx;
        if(std::fabs(det)<1e-9)continue;
        const double dzdx=(az*by-ay*bz)/det,dzdy=(ax*bz-az*bx)/det;
        const float bias=float(std::max(std::fabs(dzdx),std::fabs(dzdy))+2./16777216.);
        for(auto& p:e.v)p.depth=std::max(0.f,p.depth-bias);
        ++st.emit_count;
    }
}
void gather(Mark& m) {
    m.first=st.emit_count;m.count=0;
    const double reach=m.pattern.outer(),slab=slab_of(reach);
    auto by_texture=[](std::uint32_t texture) {
        const auto lo=std::lower_bound(st.order.begin(),st.order.end(),texture,[](unsigned i,std::uint32_t t){return st.faces[i].texture<t;});
        const auto hi=std::upper_bound(lo,st.order.end(),texture,[](std::uint32_t t,unsigned i){return t<st.faces[i].texture;});
        return std::make_pair(lo,hi);
    };
    std::uint32_t done[MAX_GROUPS]{};unsigned done_count=0;
    // For the level 3 trace: the mark's faces this frame, and why any are not drawn.
    unsigned over=0,apart=0,off_grid=0,drawn_faces=0;
    for(std::size_t index=0;index<m.groups.size();++index) {
        const std::uint32_t texture=m.groups[index].texture;
        if(std::find(done,done+done_count,texture)!=done+done_count)continue;
        done[done_count++]=texture;
        const auto range=by_texture(texture);
        for(auto it=range.first;it!=range.second;++it) {
            Collected& f=st.faces[*it];
            if(!overlaps(f.box,m.rect))continue;
            ++over;
            if(!ensure_world(f) || !takes(f.p,m.centre,m.normal,slab)){++apart;continue;}
            int w=0,h=0;gp_render_texture_size(f.texture,&w,&h);
            double own[3][2];
            for(int v=0;v<3;++v){own[v][0]=double(f.v[v].u)*w;own[v][1]=double(f.v[v].v)*h;}
            bool drawn=false;
            for(std::size_t g=index;g<m.groups.size() && !drawn;++g) {
                const Group& group=m.groups[g];
                if(group.texture!=texture || group.width!=w || group.height!=h)continue;
                double shift[2];
                if(!on_grid(group,f.p,own,shift,nullptr)){++st.rejected;continue;}
                double mask[3][2];
                for(int v=0;v<3;++v)for(int a=0;a<2;++a)mask[v][a]=(own[v][a]+shift[a])/group.k-double(a?group.j0:group.i0);
                emit(f,mask,m,g);drawn=true;++st.matched;
            }
            if(drawn)++drawn_faces;else ++off_grid;
        }
    }
    if(st.trace>=3)
        std::fprintf(stderr,"[marks-gather] frame %u %s at %.0f %.0f %.0f: box %.0f %.0f %.0f %.0f, eye %d %d %d; "
                     "%u face(s) of its textures over the box: %u off its plane, %u off its grid, %u drawn; %u in the pool\n",
                     st.frame,kind_name(m.kind),m.centre[0],m.centre[1],m.centre[2],m.rect[0],m.rect[1],m.rect[2],m.rect[3],
                     st.view.eye[0],st.view.eye[1],st.view.eye[2],over,apart,off_grid,drawn_faces,st.face_count);
    if(m.overflow) {
        // Grids beyond the fourth: the face's corners through the first group's map.
        const Group& group=m.groups[0];
        for(unsigned i=0;i<st.order.size();++i) {
            Collected& f=st.faces[st.order[i]];
            bool own=false;
            for(const auto& g:m.groups)own=own || g.texture==f.texture;
            if(own || !overlaps(f.box,m.rect) || !ensure_world(f) || !takes(f.p,m.centre,m.normal,slab))continue;
            double mask[3][2];
            for(int v=0;v<3;++v) {
                const double q[3]={f.p[v][0]-group.origin[0],f.p[v][1]-group.origin[1],f.p[v][2]-group.origin[2]};
                for(int a=0;a<2;++a)mask[v][a]=(group.t0[a]+dot(group.to_texel[a],q))/group.k-double(a?group.j0:group.i0);
            }
            emit(f,mask,m,0);
        }
    }
    m.count=st.emit_count-m.first;
}
// Draws emitted triangles in runs of one visibility (one renderer call each).
bool draw_runs(const gp_render_material& material,std::uint32_t texture,unsigned first,unsigned count,const std::uint8_t fog[3],
               const std::uint8_t* colour) {
    static gp_render_vertex v[3*256];static std::uint32_t idx[3*256];
    if(!idx[1])for(unsigned i=0;i<3*256;++i)idx[i]=i;
    unsigned at=first;const unsigned end=first+count;
    while(at<end) {
        const float visibility=st.emitted[at].visibility;
        unsigned n=0;
        while(at<end && n<256 && st.emitted[at].visibility==visibility) {
            for(int k=0;k<3;++k){v[n*3+k]=st.emitted[at].v[k];if(colour)std::memcpy(v[n*3+k].rgba,colour,4);}
            ++n;++at;
        }
        if(!gp_render_draw_material(&material,texture,v,n*3,idx,n*3,visibility,fog))return false;
        st.stats.triangles+=n;
    }
    return true;
}
} // namespace

extern "C" {
void gp_surface_marks_configure(int level) {
    st.level=level<0?0:level>2?2:level;
    const char* t=std::getenv("GP_WEAPON_FX_TRACE");st.trace=t?std::atoi(t):0;
    reset();
    st.on=st.level>0 && !st.failed;
    st.clock_seen=false;
    gp_native_material_marks_observer(st.on?gp_surface_marks_face:nullptr);
    if(!st.on && (st.soot || st.ember)) {
        if(st.soot)gp_render_texture_release(st.soot);
        if(st.ember)gp_render_texture_release(st.ember);
        st.soot=st.ember=0;
    }
}
void gp_surface_marks_frame_begin(int game_phase,std::uint32_t tick,int clock_ok) {
    st.face_count=0;st.emit_count=0;st.rects_ready=false;st.view_ok=false;++st.frame;
    st.game=st.on && game_phase;
    if(!st.on)return;
    if(clock_ok) {
        if(st.clock_seen && (tick<st.last_tick || double(tick-st.last_tick)>CLOCK_JUMP_MS)) {
            bool any=st.pending_count>0;
            for(const auto& m:st.marks)any=any || m.used;
            if(any && st.trace)std::fprintf(stderr,"[marks] cleared: the clock %s\n",tick<st.last_tick?"went back":"jumped");
            reset();
        }
        st.last_tick=tick;st.clock_seen=true;st.now=double(tick);
    }
    if(!game_phase)st.pending_count=0;
    st.collecting=st.game && st.pending_count>0;
    for(std::size_t i=0;!st.collecting && i<MARKS;++i)st.collecting=st.marks[i].used;
}
int gp_surface_marks_collecting(void) {return st.collecting;}
int gp_surface_marks_hit(const gp_mark_hit* hit) {
    if(!st.on || !st.game || !hit || hit->kind>MISSILE || (hit->kind==MISSILE && !(hit->reach>0)))return 0;
    if(st.pending_count==PENDING){trace_hit(*hit,"leaves no mark: too many hits wait");++st.stats.dropped;return 0;}
    Pending& p=st.pending[st.pending_count++];
    p=Pending{};p.hit=*hit;p.arrived=st.frame;
    return 1;
}
int gp_surface_marks_taking(void) {return st.on && st.game;}
int gp_surface_marks_on_mark(unsigned kind,const std::int32_t origin[3],const float normal[3],double out[3]) {
    if(!st.on || !st.game || !origin || !normal || !out || kind>=SCORCH)return 0;
    const double c[3]={double(origin[0]),double(origin[1]),double(origin[2])};
    const double reach=kind==BULLET?ROUND/2:double(cooling::LASER_SCAR_REACH)*LASER_SIZE;
    for(const auto& m:st.marks) {
        if(!m.used || m.kind!=kind || m.pushed>=0 || m.groups.empty())continue;
        double d[3];for(int k=0;k<3;++k)d[k]=c[k]-m.contact[k];
        if(dot(d,d)>reach*reach)continue;
        if(onto(m,c,normal,out))return 1;
    }
    return 0;
}
void gp_surface_marks_fire(const float world[3],float radius,unsigned spec) {
    if(!st.on || !world)return;
    const auto& bomb=cooling::BOMBS[spec==GP_MARK_BOMB1000?1:0];
    Mark* best=nullptr;double nearest=1e300;
    for(auto& m:st.marks) {
        if(!m.used || m.kind!=SCORCH || m.pushed>=0 || m.spec!=spec || m.groups.empty())continue;
        const double d[3]={world[0]-m.contact[0],world[1]-m.contact[1],world[2]-m.contact[2]};
        const double away=dot(d,d);
        if(away>1.05*1.05*double(bomb.reach)*double(bomb.reach) || away>=nearest)continue;
        nearest=away;best=&m;
    }
    if(!best || best->ground_fires.size()>=FIRES)return;
    best->ground_fires.push_back({world[0],world[1],world[2],1.2*double(radius)});
    layout(*best);refill(*best);
    best->soot_step=best->ember_step=-1;
    steps(*best);
    if(st.trace>1)std::fprintf(stderr,"[marks] scorch takes a ground fire: %zu now\n",best->ground_fires.size());
}
int gp_surface_marks_live(void) {
    if(!st.on)return 0;
    if(st.pending_count)return 1;
    for(const auto& m:st.marks)if(m.used && !m.groups.empty())return 1;
    return 0;
}
void gp_surface_marks_face(std::uint32_t texture,const gp_render_vertex* v,std::size_t n,const std::uint32_t* idx,std::size_t ni,
                           float visibility,int moving_shape) {
    if(!st.collecting)return;
    // A weapon effect's faces are not a surface: a hit's own spike and haze
    // stand between it and the wall (seen in flight, 16 December 2026).
    if(gp_weapon_fx_in_effect())return;
    if(!st.rects_ready)build_rects();
    const bool moving=moving_shape!=0;
    if(moving?!st.any_moving:!st.any_static)return;
    if(!moving && !texture)return;
    const std::uint64_t* tiles=moving?st.moving_tiles:st.static_tiles;
    for(std::size_t i=0;i+2<ni;i+=3) {
        if(idx[i]>=n || idx[i+1]>=n || idx[i+2]>=n)continue;
        const gp_render_vertex* a=&v[idx[i]];const gp_render_vertex* b=&v[idx[i+1]];const gp_render_vertex* c=&v[idx[i+2]];
        const float box[4]={std::min({a->x,b->x,c->x}),std::min({a->y,b->y,c->y}),std::max({a->x,b->x,c->x}),std::max({a->y,b->y,c->y})};
        if(!(box[2]>=0 && box[3]>=0 && box[0]<=st.screen[0] && box[1]<=st.screen[1]))continue;
        const int c0=std::clamp(int(box[0]/st.tile[0]),0,COLS-1),c1=std::clamp(int(box[2]/st.tile[0]),0,COLS-1);
        const int r0=std::clamp(int(box[1]/st.tile[1]),0,ROWS-1),r1=std::clamp(int(box[3]/st.tile[1]),0,ROWS-1);
        const std::uint64_t bits=(c1-c0==63?~0ull:((1ull<<(c1-c0+1))-1))<<c0;
        bool hit=false;
        for(int r=r0;r<=r1 && !hit;++r)hit=(tiles[r]&bits)!=0;
        if(!hit)continue;
        Collected f;
        f.texture=texture;f.visibility=visibility;f.moving=moving;f.unprojected=f.valid=0;
        f.v[0]=*a;f.v[1]=*b;f.v[2]=*c;std::memcpy(f.box,box,sizeof box);
        if(!wanted(f)){++st.refused;continue;}
        if(st.face_count==FACES) {
            ++st.stats.full;
            if(st.trace && st.full_reported!=st.frame){st.full_reported=st.frame;std::fprintf(stderr,"[marks] the face pool is full this frame\n");}
            return;
        }
        st.faces[st.face_count++]=f;
        if(moving)++st.collected_moving;else ++st.collected_static;
    }
}
void gp_surface_marks_soot(void) {
    if(!st.on || !st.game)return;
    if(!st.rects_ready)build_rects();
    ++st.frames;
    // Marks fully dissolved go.
    for(auto& m:st.marks)if(m.used && threshold(m)>=1){release(m);m.used=false;}
    // The hits whose faces were collected this frame are laid; those seen
    // since wait for the next.
    unsigned kept=0;
    for(unsigned i=0;i<st.pending_count;++i) {
        Pending& p=st.pending[i];
        if(p.rected && p.frame==st.frame && st.view_ok){lay_pending(p);if(!st.on)return;continue;}
        if(p.rected || ++p.age>2){trace_hit(p.hit,"leaves no mark: no frame drew the city round it");++st.stats.dropped;report(p.hit,nullptr);continue;}
        st.pending[kept++]=p;
    }
    st.pending_count=kept;
    st.stats.pending=kept;
    unsigned live=0;
    for(auto& m:st.marks)if(m.used && !m.groups.empty()){++live;steps(m);if(!st.on)return;}
    st.stats.marks=live;st.stats.faces=st.face_count;
    if(!live || !st.view_ok || !st.soot)return;
    // The collected static faces by texture.
    st.order.clear();
    for(unsigned i=0;i<st.face_count;++i)if(!st.faces[i].moving)st.order.push_back(i);
    std::stable_sort(st.order.begin(),st.order.end(),[](unsigned a,unsigned b){return st.faces[a].texture<st.faces[b].texture;});
    st.emit_count=0;
    for(auto& m:st.marks)if(m.used && !m.groups.empty() && m.onscreen)gather(m);
    if(!st.emit_count)return;
    // Soot: the scene colour times twice the atlas (128 leaves it), fading
    // with the face's own fog to the neutral grey; colour only, drawn at once.
    gp_render_material soot{};
    soot.blend=GP_BLEND_MODULATE2X;soot.depth_test=1;soot.depth_write=0;soot.cutout=1;soot.surface_decal=1;
    static const std::uint8_t grey[3]={128,128,128};
    if(!draw_runs(soot,st.soot,0,st.emit_count,grey,nullptr)) {
        char why[600];std::snprintf(why,sizeof why,"the soot draw failed (%s)",gp_render_error());fail(why);
    }
    if(st.trace && st.frames-st.report_frame>=600) {
        st.report_frame=unsigned(st.frames);
        std::fprintf(stderr,"[marks] %u mark(s), %u face(s) collected (%llu static, %llu moving so far), %u triangle(s) drawn, "
                     "%llu face(s) on a mark's grid and %llu off it, worst fitted residual %.2f texels, %u upload(s), pool full %u, "
                     "%llu face(s) over a box but of no use refused\n",
                     live,st.face_count,(unsigned long long)st.collected_static,(unsigned long long)st.collected_moving,st.emit_count,
                     (unsigned long long)st.matched,(unsigned long long)st.rejected,st.worst_residual,st.stats.uploads,st.stats.full,
                     (unsigned long long)st.refused);
    }
}
void gp_surface_marks_embers(void) {
    if(!st.on || !st.game || !st.ember || !st.emit_count)return;
    gp_render_material material{};
    material.blend=GP_BLEND_ONE_ONE;material.depth_test=1;material.cutout=1;material.world_haze=1;
    static const std::uint8_t black[3]={0,0,0};
    const float t=float(std::fmod(st.now,8192.));
    for(const auto& m:st.marks) {
        if(!m.used || !m.count || m.pushed>=0 || m.cold)continue;
        const double age=st.now-m.ember_from,life=ember_life(m);
        if(age<0 || age>=life)continue;
        const double cool=std::pow(1.-age/life,1.5);
        float flicker=1.f,peak=.9f;
        if(m.kind==LASER){peak=1.f;flicker=.9f+.1f*std::sin(t*.027f+cooling::unit(m.seed)*cooling::TAU)*std::sin(t*.011f+1.7f);}
        else if(m.kind==SCORCH || m.kind==MISSILE){peak=.95f;flicker=.85f+.15f*std::sin(t*.023f)*std::sin(t*.0091f+1.3f);}
        std::uint8_t rgb[3];
        gp_weapon_fx_ember_colour(m.kind==LASER,float(cool)*peak,rgb);
        const std::uint8_t colour[4]={std::uint8_t(rgb[0]*flicker),std::uint8_t(rgb[1]*flicker),std::uint8_t(rgb[2]*flicker),255};
        if(!draw_runs(material,st.ember,m.first,m.count,black,colour)) {
            char why[600];std::snprintf(why,sizeof why,"the ember draw failed (%s)",gp_render_error());fail(why);return;
        }
    }
}
void gp_surface_marks_stats_read(gp_surface_marks_stats* out) {if(out)*out=st.stats;}
} // extern "C"
