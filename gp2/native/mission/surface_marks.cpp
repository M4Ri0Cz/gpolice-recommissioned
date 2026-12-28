// Bullet holes and burn marks (surface_marks.hpp, docs/MARKS-DESIGN.md).
#include "surface_marks.hpp"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace woj::mission {
namespace marks {
namespace {
using V3=std::array<double,3>;
double dot(const double a[3],const double b[3]) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
V3 sub(const V3& a,const double b[3]) {return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
// One face kept for a mark: its texel map and the part of it inside the mark's square.
struct Face {
    int texture=-1;
    double origin[3]{},to_texel[2][3]{},t0[2]{},to_world[3][2]{};
    std::vector<V3> polygon;
    std::int32_t placement=-1;
    double distance=0;
    bool contains=false;
};
V3 texel_of(const double to_texel[2][3],const double t0[2],const double origin[3],const V3& p) {
    const double q[3]={p[0]-origin[0],p[1]-origin[1],p[2]-origin[2]};
    return {t0[0]+dot(to_texel[0],q),t0[1]+dot(to_texel[1],q),0};
}
// The polygon on the kept side (value >= 0) of a plane through the hit.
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
        const V3 a=sub(p[i],p[0].data()),b=sub(p[i+1],p[0].data());
        sum[0]+=a[1]*b[2]-a[2]*b[1];sum[1]+=a[2]*b[0]-a[0]*b[2];sum[2]+=a[0]*b[1]-a[1]*b[0];
    }
    return .5*std::sqrt(dot(sum,sum));
}
// A face that may take a mark, and the counts of those turned away.
struct Candidate {unsigned v;int texture;const WorldTexture* image;double p0[3],E1[3],E2[3],ng[3];std::int32_t placement;};
struct Counts {unsigned considered=0,translucent=0,untextured=0,steep=0,behind=0,gone=0;};
// The faces near `centre` that may take a mark: textured, opaque, turned
// towards the contact within 70 degrees, and not in a placement the scenario
// removed. glow: for light that lies on a surface, translucent ones (a neon
// sign's panel) are taken too.
void candidates_near(const Surface& s,const double n[3],const double centre[3],double radius,
                     std::vector<CityVertexRange>& ranges,std::vector<Candidate>& candidates,Counts& counts,bool glow=false) {
    const auto& mesh=*s.mesh;
    if(s.visibility)s.visibility->near({centre[0],centre[1],centre[2]},radius,ranges);
    else ranges.push_back({0,unsigned(mesh.vertices.size())});
    const bool flags=mesh.face_flags.size()*3==mesh.vertices.size();
    const bool lit=mesh.normals.size()==mesh.vertices.size();
    for(const auto& range:ranges) {
        auto batch=std::upper_bound(mesh.batches.begin(),mesh.batches.end(),range.first,
                                    [](unsigned v,const WorldBatch& b){return v<b.first;});
        if(batch==mesh.batches.begin())continue;
        --batch;
        for(unsigned v=range.first;v+3<=range.end;v+=3) {
            while(batch!=mesh.batches.end() && v>=batch->first+batch->count)++batch;
            if(batch==mesh.batches.end())break;
            if(v<batch->first)continue;
            ++counts.considered;
            const auto texture=s.textures->find(batch->texture);
            if(texture==s.textures->end() || !texture->second.width || !texture->second.height){++counts.untextured;continue;}
            if(!glow && flags && (mesh.face_flags[v/3]&0x100)){++counts.translucent;continue;}
            Candidate c{v,batch->texture,&texture->second,{},{},{},{},-1};
            const auto& w0=mesh.vertices[v];const auto& w1=mesh.vertices[v+1];const auto& w2=mesh.vertices[v+2];
            c.p0[0]=w0.x;c.p0[1]=w0.y;c.p0[2]=w0.z;
            for(int k=0;k<3;++k){c.E1[k]=double((&w1.x)[k])-c.p0[k];c.E2[k]=double((&w2.x)[k])-c.p0[k];}
            c.ng[0]=c.E1[1]*c.E2[2]-c.E1[2]*c.E2[1];c.ng[1]=c.E1[2]*c.E2[0]-c.E1[0]*c.E2[2];c.ng[2]=c.E1[0]*c.E2[1]-c.E1[1]*c.E2[0];
            const double length=std::sqrt(dot(c.ng,c.ng));
            if(length<1e-6)continue;
            for(double& k:c.ng)k/=length;
            if(std::fabs(dot(c.ng,n))<=.35){++counts.steep;continue;}
            if(lit) {
                double sum[3]{};
                for(int k=0;k<3;++k)for(int r=0;r<3;++r)sum[r]+=mesh.normals[v+k][r];
                if(dot(sum,n)<0){++counts.behind;continue;}            // its back is to the contact
            }
            if(s.placed && !s.placed->empty()) {
                auto it=std::upper_bound(s.placed->begin(),s.placed->end(),v,
                                         [](unsigned x,const WorldRegion::PlacedRange& r){return x<r.first;});
                if(it!=s.placed->begin()) {
                    --it;
                    if(v<it->first+it->count) {
                        if(s.removed && s.removed->count(it->key)){++counts.gone;continue;}
                        c.placement=std::int32_t(it-s.placed->begin());
                    }
                }
            }
            candidates.push_back(c);
        }
    }
}
// A contact is reported where the round's collision box touched, up to a few
// hundred units off the surface. The surface is looked for along the round's
// path when it goes into the surface, else straight in along the normal.
void direction(const double n[3],const float* path,double into[3],double& along) {
    for(int k=0;k<3;++k)into[k]=-n[k];
    if(path) {
        double d[3]={path[0],path[1],path[2]};const double l=std::sqrt(dot(d,d));
        if(l>1e-9 && dot(d,n)/l<-.2)for(int k=0;k<3;++k)into[k]=d[k]/l;
    }
    along=std::min(2000.,SURFACE_DEPTH/std::max(.2,-dot(into,n)));
}
// How far along `into` from the contact the nearest candidate lies, from 48
// units back to `along` in; above 1e299 for none.
double meet(const std::vector<Candidate>& candidates,const double contact[3],const double into[3],double along,const Candidate** met=nullptr) {
    double best=1e300;
    for(const auto& c:candidates) {
        const double facing=dot(into,c.ng);
        if(std::fabs(facing)<1e-6)continue;
        const double q[3]={c.p0[0]-contact[0],c.p0[1]-contact[1],c.p0[2]-contact[2]};
        const double t=dot(q,c.ng)/facing;
        if(t<-48 || t>along || t>=best)continue;
        const double at[3]={contact[0]+into[0]*t-c.p0[0],contact[1]+into[1]*t-c.p0[1],contact[2]+into[2]*t-c.p0[2]};
        const double g11=dot(c.E1,c.E1),g12=dot(c.E1,c.E2),g22=dot(c.E2,c.E2),det=g11*g22-g12*g12;
        if(std::fabs(det)<1e-9)continue;
        const double x=dot(c.E1,at),y=dot(c.E2,at),a=(g22*x-g12*y)/det,b=(g11*y-g12*x)/det;
        if(a>=-1e-6 && b>=-1e-6 && a+b<=1+1e-6){best=t;if(met)*met=&c;}
    }
    return best;
}
} // namespace

bool axes(const float normal[3],double e1[3],double e2[3]) {
    float u[3],v[3];
    if(!cooling::plane_axes(normal,u,v))return false;
    for(int k=0;k<3;++k){e1[k]=u[k];e2[k]=v[k];}
    return true;
}

void fill(Group& g,const Pattern& p,const double hit[3],const double e1[3],const double e2[3],bool first) {
    g.soot.assign(std::size_t(g.nx)*g.ny*4,0);
    g.ember.assign(std::size_t(g.nx)*g.ny*2,0);
    // A mask texel's size in world units: k times the surface texel's side.
    const double a[3]={g.to_world[0][0],g.to_world[1][0],g.to_world[2][0]},b[3]={g.to_world[0][1],g.to_world[1][1],g.to_world[2][1]};
    const double c[3]={a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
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
            g.ember[at*2]=g.ember[at*2+1]=ember_byte(texel.ember);
        }
}

bool find_surface(const Surface& s,const double contact[3],const float normal[3],const float* path,double out[3],float* face) {
    if(!s.mesh || s.mesh->vertices.size()<3 || !s.textures)return false;
    double e1[3],e2[3];
    if(!axes(normal,e1,e2))return false;
    const double n[3]={normal[0],normal[1],normal[2]};
    double into[3],along;
    direction(n,path,into,along);
    std::vector<CityVertexRange> ranges;
    std::vector<Candidate> candidates;
    Counts counts;
    // A sphere round the line from 48 units back to `along` in.
    const double centre[3]={contact[0]+into[0]*along/2,contact[1]+into[1]*along/2,contact[2]+into[2]*along/2};
    candidates_near(s,n,centre,along/2+64,ranges,candidates,counts,face!=nullptr);
    const Candidate* met=nullptr;
    const double t=meet(candidates,contact,into,along,&met);
    if(t>1e299)return false;
    for(int k=0;k<3;++k)out[k]=contact[k]+into[k]*t;
    if(face)for(int k=0;k<3;++k)face[k]=float(dot(met->ng,n)<0?-met->ng[k]:met->ng[k]);
    return true;
}

Laid lay(const Surface& s,const Pattern& p,const double contact[3],const float normal[3],const float* path,int usable) {
    Laid out;
    if(!s.mesh || s.mesh->vertices.size()<3 || !s.textures){out.why="no city surface here";return out;}
    double e1[3],e2[3];
    if(!axes(normal,e1,e2)){out.why="the contact has no normal";return out;}
    const double n[3]={normal[0],normal[1],normal[2]};
    const double reach=p.outer(),slab=std::max(48.,.25*reach);
    const auto& mesh=*s.mesh;
    // The mark lies where the round's path meets the surface (or straight in
    // along the normal for a glancing one), so from the shooter's eye it sits
    // under the hit's glow.
    double into[3],along;
    direction(n,path,into,along);
    std::vector<CityVertexRange> ranges;
    std::vector<Candidate> candidates;
    Counts counts;
    const double centre[3]={contact[0]+into[0]*along/2,contact[1]+into[1]*along/2,contact[2]+into[2]*along/2};
    candidates_near(s,n,centre,reach*1.4142136+64+along/2,ranges,candidates,counts);
    unsigned apart=0,outside=0,unmapped=0;
    auto report=[&](const std::string& what) {
        return what+" ("+std::to_string(ranges.size())+" groups near, "+std::to_string(counts.considered)+" faces: "+
               std::to_string(counts.untextured)+" untextured, "+std::to_string(counts.translucent)+" translucent, "+std::to_string(counts.steep)+
               " at a steep angle, "+std::to_string(counts.behind)+" facing away, "+std::to_string(counts.gone)+" removed, "+std::to_string(apart)+
               " off its plane, "+std::to_string(outside)+" outside the square, "+std::to_string(unmapped)+" without a texel map)";
    };
    // The surface behind the contact: the nearest face the path meets.
    const double best=meet(candidates,contact,into,along);
    if(best>1e299){out.why=report("no surface behind the contact");return out;}
    double hit[3];
    for(int k=0;k<3;++k)hit[k]=contact[k]+into[k]*best;
    std::memcpy(out.centre,hit,sizeof out.centre);
    // The mark's square, as four planes through its centre along its axes.
    struct Side {double n[3],d;};
    Side sides[4];
    for(int k=0;k<4;++k) {
        const double* e=k<2?e1:e2;const double sign=k%2?1.:-1.;
        for(int r=0;r<3;++r)sides[k].n[r]=sign*e[r];
        sides[k].d=reach-sign*dot(e,hit);
    }
    std::vector<Face> faces;
    std::vector<V3> scratch;
    for(const auto& c:candidates) {
        const double q[3]={hit[0]-c.p0[0],hit[1]-c.p0[1],hit[2]-c.p0[2]};
        const double distance=dot(q,c.ng);
        if(std::fabs(distance)>slab){++apart;continue;}
        const auto& w0=mesh.vertices[c.v];const auto& w1=mesh.vertices[c.v+1];const auto& w2=mesh.vertices[c.v+2];
        Face f;
        f.polygon={V3{c.p0[0],c.p0[1],c.p0[2]},V3{w1.x,w1.y,w1.z},V3{w2.x,w2.y,w2.z}};
        for(const auto& side:sides) {clip(f.polygon,side.n,side.d,scratch);if(f.polygon.size()<3)break;}
        if(f.polygon.size()<3 || area(f.polygon)<1){++outside;continue;}
        // World -> surface texel on this face, and back.
        const double W=c.image->width,H=c.image->height;
        const double T0[2]={w0.u*W,w0.v*H},D1[2]={w1.u*W-T0[0],w1.v*H-T0[1]},D2[2]={w2.u*W-T0[0],w2.v*H-T0[1]};
        const double det_d=D1[0]*D2[1]-D2[0]*D1[1];
        const double g11=dot(c.E1,c.E1),g12=dot(c.E1,c.E2),g22=dot(c.E2,c.E2),det_g=g11*g22-g12*g12;
        if(std::fabs(det_d)<1e-9 || std::fabs(det_g)<1e-9){++unmapped;continue;}
        const double gi[2][2]={{g22/det_g,-g12/det_g},{-g12/det_g,g11/det_g}};
        const double A[2][2]={{D1[0]*gi[0][0]+D2[0]*gi[1][0],D1[0]*gi[0][1]+D2[0]*gi[1][1]},
                              {D1[1]*gi[0][0]+D2[1]*gi[1][0],D1[1]*gi[0][1]+D2[1]*gi[1][1]}};
        for(int r=0;r<2;++r)for(int k=0;k<3;++k)f.to_texel[r][k]=A[r][0]*c.E1[k]+A[r][1]*c.E2[k];
        const double di[2][2]={{D2[1]/det_d,-D2[0]/det_d},{-D1[1]/det_d,D1[0]/det_d}};
        for(int k=0;k<3;++k)for(int r=0;r<2;++r)f.to_world[k][r]=c.E1[k]*di[0][r]+c.E2[k]*di[1][r];
        std::memcpy(f.origin,c.p0,sizeof f.origin);f.t0[0]=T0[0];f.t0[1]=T0[1];
        f.texture=c.texture;f.placement=c.placement;f.distance=std::fabs(distance);
        const double a=gi[0][0]*dot(c.E1,q)+gi[0][1]*dot(c.E2,q),b=gi[1][0]*dot(c.E1,q)+gi[1][1]*dot(c.E2,q);
        f.contains=a>=-1e-6 && b>=-1e-6 && a+b<=1+1e-6;
        faces.push_back(std::move(f));
    }
    if(faces.empty()){out.why=report("no face within the mark's reach faces the contact");return out;}
    out.faces=unsigned(faces.size());
    // The hit's own face first: the nearest that the hit lies on.
    const auto own=std::min_element(faces.begin(),faces.end(),[](const Face& x,const Face& y){
        return x.contains!=y.contains?x.contains:x.distance<y.distance;});
    std::iter_swap(faces.begin(),own);
    struct Building {Group group;std::vector<V3> texels;std::vector<V3> points;std::vector<std::int32_t> placements;};
    std::vector<Building> built;
    auto same_map=[](const Group& g,const Face& f) {
        double scale=0,diff=0;
        for(int r=0;r<2;++r)for(int c=0;c<3;++c){scale=std::max(scale,std::fabs(g.to_texel[r][c]));diff=std::max(diff,std::fabs(g.to_texel[r][c]-f.to_texel[r][c]));}
        return diff<=.01*scale;
    };
    for(const auto& f:faces) {
        Building* into=nullptr;double shift[2]{};bool exact=false;
        for(auto& b:built) {
            if(b.group.texture!=f.texture || !same_map(b.group,f))continue;
            const V3 at=texel_of(b.group.to_texel,b.group.t0,b.group.origin,f.polygon[0]);
            const V3 own_at=texel_of(f.to_texel,f.t0,f.origin,f.polygon[0]);
            const double dx=at[0]-own_at[0],dy=at[1]-own_at[1];
            if(std::fabs(dx-std::round(dx))>.02 || std::fabs(dy-std::round(dy))>.02)continue;
            into=&b;shift[0]=std::round(dx);shift[1]=std::round(dy);exact=true;break;
        }
        if(!into && built.size()<MAX_GROUPS) {
            built.push_back({});
            auto& g=built.back().group;
            g.texture=f.texture;std::memcpy(g.origin,f.origin,sizeof g.origin);std::memcpy(g.t0,f.t0,sizeof g.t0);
            std::memcpy(g.to_texel,f.to_texel,sizeof g.to_texel);std::memcpy(g.to_world,f.to_world,sizeof g.to_world);
            into=&built.back();exact=true;
        }
        // A fifth grid or more: through the first group's map (off its own
        // surface's grid by part of a texel at most; a known limitation).
        if(!into)into=&built.front();
        for(std::size_t k=1;k+1<f.polygon.size();++k)
            for(const auto* v:{&f.polygon[0],&f.polygon[k],&f.polygon[k+1]}) {
                V3 t=exact?texel_of(f.to_texel,f.t0,f.origin,*v):texel_of(into->group.to_texel,into->group.t0,into->group.origin,*v);
                if(exact){t[0]+=shift[0];t[1]+=shift[1];}
                into->texels.push_back(t);into->points.push_back(*v);
            }
        for(std::size_t k=1;k+1<f.polygon.size();++k)into->placements.push_back(f.placement);
    }
    for(std::size_t index=0;index<built.size();++index) {
        auto& b=built[index];auto& g=b.group;
        double lo[2]={1e300,1e300},hi[2]={-1e300,-1e300};
        for(const auto& t:b.texels)for(int a=0;a<2;++a){lo[a]=std::min(lo[a],t[a]);hi[a]=std::max(hi[a],t[a]);}
        if(index==0) {
            const V3 t=texel_of(g.to_texel,g.t0,g.origin,V3{hit[0],hit[1],hit[2]});
            for(int a=0;a<2;++a){lo[a]=std::min(lo[a],t[a]);hi[a]=std::max(hi[a],t[a]);}
        }
        g.k=std::max(1,int(std::ceil(std::max(hi[0]-lo[0],hi[1]-lo[1])/double(usable-4))));
        g.i0=std::int64_t(std::floor(lo[0]/g.k))-1;g.j0=std::int64_t(std::floor(lo[1]/g.k))-1;
        g.nx=int(std::int64_t(std::floor(hi[0]/g.k))+1-g.i0+1);g.ny=int(std::int64_t(std::floor(hi[1]/g.k))+1-g.j0+1);
        if(g.nx>usable || g.ny>usable) {g.nx=std::min(g.nx,usable);g.ny=std::min(g.ny,usable);}
        g.vertices.reserve(b.points.size()*5);
        for(std::size_t v=0;v<b.points.size();++v) {
            for(int r=0;r<3;++r)g.vertices.push_back(float(b.points[v][r]));
            g.vertices.push_back(float(b.texels[v][0]/g.k-double(g.i0)));
            g.vertices.push_back(float(b.texels[v][1]/g.k-double(g.j0)));
        }
        g.placements=std::move(b.placements);
        fill(g,p,hit,e1,e2,index==0);
        out.groups.push_back(std::move(g));
    }
    return out;
}
} // namespace marks

namespace {
constexpr int ATLAS=1024,SMALL=32,LARGE=64,BORDER=2,LEVELS=3;
constexpr int SMALL_CELLS=(ATLAS/SMALL)*(ATLAS/2/SMALL),LARGE_CELLS=(ATLAS/LARGE)*(ATLAS/2/LARGE);
void cell_origin(int cell,int& x,int& y) {
    if(cell<SMALL_CELLS){x=cell%(ATLAS/SMALL)*SMALL;y=cell/(ATLAS/SMALL)*SMALL;}
    else {const int c=cell-SMALL_CELLS;x=c%(ATLAS/LARGE)*LARGE;y=ATLAS/2+c/(ATLAS/LARGE)*LARGE;}
}
// A box-filtered level below `in` (size x size, `channels` bytes a texel).
std::vector<std::uint8_t> half(const std::vector<std::uint8_t>& in,int size,int channels) {
    const int h=size/2;std::vector<std::uint8_t> out(std::size_t(h)*h*channels);
    for(int y=0;y<h;++y)for(int x=0;x<h;++x)for(int c=0;c<channels;++c) {
        const auto at=[&](int xx,int yy){return int(in[(std::size_t(yy)*size+xx)*channels+c]);};
        out[(std::size_t(y)*h+x)*channels+c]=std::uint8_t((at(2*x,2*y)+at(2*x+1,2*y)+at(2*x,2*y+1)+at(2*x+1,2*y+1)+2)/4);
    }
    return out;
}
PFNGLDRAWBUFFERSPROC draw_buffers() {
    static auto f=reinterpret_cast<PFNGLDRAWBUFFERSPROC>(SDL_GL_GetProcAddress("glDrawBuffers"));
    return f;
}
} // namespace

SurfaceMarks::~SurfaceMarks() {
    if(soot_)glDeleteTextures(1,&soot_);
    if(ember_)glDeleteTextures(1,&ember_);
}

void SurfaceMarks::fail(const std::string& why) {
    std::cerr<<"[marks] Marks are off: "<<why<<"\n";
    on_=false;marks_.clear();
}

void SurfaceMarks::configure(bool on,bool framebuffers) {
    wanted_=on;framebuffers_=framebuffers;
    const char* trace=std::getenv("WOJ_MARKS_TRACE");trace_=trace && *trace && *trace!='0';
    reset();
    if(!on){on_=false;return;}
    if(!soot_) {
        while(glGetError()!=GL_NO_ERROR){}
        GLint bound=0,align=4;glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);glGetIntegerv(GL_UNPACK_ALIGNMENT,&align);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glGenTextures(1,&soot_);glGenTextures(1,&ember_);
        for(int which=0;which<2;++which) {
            const int channels=which?2:4;const GLenum format=which?GL_LUMINANCE_ALPHA:GL_RGBA;
            glBindTexture(GL_TEXTURE_2D,which?ember_:soot_);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,LEVELS-1);
            for(int level=0;level<LEVELS;++level) {
                const int size=ATLAS>>level;
                std::vector<std::uint8_t> blank(std::size_t(size)*size*channels,0);
                if(!which)for(std::size_t i=0;i<blank.size();i+=4)blank[i]=blank[i+1]=blank[i+2]=128;
                glTexImage2D(GL_TEXTURE_2D,level,which?GL_LUMINANCE8_ALPHA8:GL_RGBA8,size,size,0,format,GL_UNSIGNED_BYTE,blank.data());
            }
        }
        glBindTexture(GL_TEXTURE_2D,GLuint(bound));glPixelStorei(GL_UNPACK_ALIGNMENT,align);
        if(const GLenum error=glGetError();error!=GL_NO_ERROR) {
            char code[16];std::snprintf(code,sizeof code,"0x%04x",unsigned(error));
            glDeleteTextures(1,&soot_);glDeleteTextures(1,&ember_);soot_=ember_=0;
            fail(std::string("the atlas could not be created (OpenGL error ")+code+")");
            return;
        }
    }
    on_=true;
    set_sampling(sampling_);
}

void SurfaceMarks::set_sampling(const Sampling& sampling) {
    sampling_=sampling;
    if(!soot_)return;
    GLint bound=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);
    for(GLuint texture:{soot_,ember_}) {
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,sampling.min_filter);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,sampling.mag_filter);
        if(query_caps().max_anisotropy>1)glTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_MAX_ANISOTROPY_EXT,float(sampling.anisotropy));
    }
    glBindTexture(GL_TEXTURE_2D,GLuint(bound));
}

void SurfaceMarks::reset() {
    marks_.clear();free_small_.clear();free_large_.clear();
    for(int c=SMALL_CELLS-1;c>=0;--c)free_small_.push_back(c);
    for(int c=LARGE_CELLS-1;c>=0;--c)free_large_.push_back(SMALL_CELLS+c);
    last_serial_=0;last_now_=-1;
}

void SurfaceMarks::release(Mark& m) {
    for(int c:m.cells)(c<SMALL_CELLS?free_small_:free_large_).push_back(c);
    m.cells.clear();m.groups.clear();m.draw.clear();m.draw_placements.clear();
}

int SurfaceMarks::take_cell(bool large,const Mark* keep) {
    auto& pool=large?free_large_:free_small_;
    while(pool.empty()) {
        // The oldest mark holding cells of this size gives them up at once,
        // a pushed-out one first.
        Mark* oldest=nullptr;
        for(auto& m:marks_) {
            if(!m.used || &m==keep || m.cells.empty() || (m.cells.front()>=SMALL_CELLS)!=large)continue;
            if(!oldest || (m.pushed>=0)>(oldest->pushed>=0) ||
               ((m.pushed>=0)==(oldest->pushed>=0) && m.refreshed<oldest->refreshed))oldest=&m;
        }
        if(!oldest)return -1;
        release(*oldest);oldest->used=false;
    }
    const int cell=pool.back();pool.pop_back();
    return cell;
}

double SurfaceMarks::threshold(const Mark& m,double now) const {
    double t=0;
    const double end=m.refreshed+marks::KEEP_MS[m.hit.kind];
    if(now>end)t=(now-end)/marks::DISSOLVE_MS;
    if(m.pushed>=0)t=std::max(t,(now-m.pushed)/marks::PUSHED_MS);
    return t;
}

void SurfaceMarks::layout(Mark& m) {
    if(m.hit.kind!=marks::SCORCH)return;
    const auto& bomb=cooling::BOMBS[m.spec];
    std::vector<marks::Spot> patches,fires;
    double e1[3],e2[3];
    if(!marks::axes(m.hit.normal,e1,e2))return;
    auto into_plane=[&](const double world[3],double r) {
        const double d[3]={world[0]-m.centre[0],world[1]-m.centre[1],world[2]-m.centre[2]};
        return marks::Spot{marks::dot(d,e1),marks::dot(d,e2),r};
    };
    if(m.aligned) {
        // Where the blast's own patches and fires glowed: its seed, in its plane.
        float u[3],v[3];
        std::vector<marks::Spot> local_patches,local_fires;
        marks::scorch_layout(bomb,m.blast_seed,local_patches,local_fires);
        if(cooling::plane_axes(m.blast_normal,u,v)) {
            auto place=[&](const marks::Spot& s) {
                const double w[3]={m.blast_origin[0]+u[0]*s.x+v[0]*s.y,m.blast_origin[1]+u[1]*s.x+v[1]*s.y,m.blast_origin[2]+u[2]*s.x+v[2]*s.y};
                return into_plane(w,s.r);
            };
            for(const auto& s:local_patches)patches.push_back(place(s));
            for(const auto& s:local_fires)fires.push_back(place(s));
        }
    } else marks::scorch_layout(bomb,m.seed,patches,fires);
    for(const auto& f:m.ground_fires)fires.push_back(into_plane(f.data(),f[3]));
    m.pattern=marks::scorch(m.seed,bomb.reach,std::move(patches),std::move(fires));
}

bool SurfaceMarks::lay(Mark& m,const Frame& frame) {
    release(m);
    const bool large=m.hit.kind!=marks::BULLET;
    const float* path=m.hit.path[0] || m.hit.path[1] || m.hit.path[2]?m.hit.path:nullptr;
    double at[3];
    for(int k=0;k<3;++k)at[k]=m.hit.position[k]+m.hit.scatter[k];
    auto laid=marks::lay(frame.surface,m.pattern,at,m.hit.normal,path,(large?LARGE:SMALL)-2*BORDER);
    if(laid.groups.empty() && (m.hit.scatter[0] || m.hit.scatter[1] || m.hit.scatter[2])) {
        if(trace_)std::cerr<<"[marks] contact "<<m.hit.serial<<": nothing under its spike ("<<laid.why<<"); laid at the contact\n";
        laid=marks::lay(frame.surface,m.pattern,m.hit.position,m.hit.normal,path,(large?LARGE:SMALL)-2*BORDER);
    }
    if(laid.groups.empty()) {
        if(trace_)std::cerr<<"[marks] contact "<<m.hit.serial<<" at "<<long(m.hit.position[0])<<" "<<long(m.hit.position[1])<<" "
                           <<long(m.hit.position[2])<<" leaves no mark: "<<laid.why<<"\n";
        return false;
    }
    for(std::size_t g=0;g<laid.groups.size();++g) {
        const int cell=take_cell(large,&m);
        if(cell<0){release(m);if(trace_)std::cerr<<"[marks] contact "<<m.hit.serial<<" leaves no mark: the atlas is full\n";return false;}
        m.cells.push_back(cell);
    }
    m.groups=std::move(laid.groups);
    std::memcpy(m.centre,laid.centre,sizeof m.centre);
    upload(m);
    if(trace_) {
        std::cerr<<"[marks] "<<(m.hit.kind==marks::BULLET?"bullet mark":m.hit.kind==marks::LASER?"laser burn":
                                m.hit.kind==marks::MISSILE?"missile scorch":"scorch")
                 <<" for contact "<<m.hit.serial<<" at clock "<<long(frame.now)<<": "<<m.groups.size()<<" group(s), "
                 <<laid.faces<<" face(s), hits "<<m.pattern.hits;
        for(const auto& g:m.groups)std::cerr<<"; k "<<g.k<<", "<<g.nx<<"x"<<g.ny;
        std::cerr<<"; centre "<<long(m.centre[0])<<" "<<long(m.centre[1])<<" "<<long(m.centre[2])<<"\n";
    }
    return true;
}

void SurfaceMarks::upload(Mark& m) {
    GLint bound=0,align=4;
    if(soot_){glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);glGetIntegerv(GL_UNPACK_ALIGNMENT,&align);glPixelStorei(GL_UNPACK_ALIGNMENT,1);}
    m.draw.clear();m.draw_placements.clear();
    for(std::size_t index=0;index<m.groups.size();++index) {
        const auto& g=m.groups[index];
        int x=0,y=0;cell_origin(m.cells[index],x,y);
        const int size=m.cells[index]<SMALL_CELLS?SMALL:LARGE;
        std::vector<std::uint8_t> soot(std::size_t(size)*size*4,0),ember(std::size_t(size)*size*2,0);
        for(std::size_t i=0;i<soot.size();i+=4)soot[i]=soot[i+1]=soot[i+2]=128;
        for(int row=0;row<g.ny;++row) {
            std::memcpy(&soot[(std::size_t(row+BORDER)*size+BORDER)*4],&g.soot[std::size_t(row)*g.nx*4],std::size_t(g.nx)*4);
            std::memcpy(&ember[(std::size_t(row+BORDER)*size+BORDER)*2],&g.ember[std::size_t(row)*g.nx*2],std::size_t(g.nx)*2);
        }
        for(int level=0;level<LEVELS && soot_;++level) {
            if(level){soot=half(soot,size>>(level-1),4);ember=half(ember,size>>(level-1),2);}
            const int s=size>>level;
            glBindTexture(GL_TEXTURE_2D,soot_);
            glTexSubImage2D(GL_TEXTURE_2D,level,x>>level,y>>level,s,s,GL_RGBA,GL_UNSIGNED_BYTE,soot.data());
            glBindTexture(GL_TEXTURE_2D,ember_);
            glTexSubImage2D(GL_TEXTURE_2D,level,x>>level,y>>level,s,s,GL_LUMINANCE_ALPHA,GL_UNSIGNED_BYTE,ember.data());
        }
        for(std::size_t v=0;v+5<=g.vertices.size();v+=5) {
            m.draw.insert(m.draw.end(),&g.vertices[v],&g.vertices[v]+3);
            m.draw.push_back((float(x+BORDER)+g.vertices[v+3])/float(ATLAS));
            m.draw.push_back((float(y+BORDER)+g.vertices[v+4])/float(ATLAS));
        }
        m.draw_placements.insert(m.draw_placements.end(),g.placements.begin(),g.placements.end());
    }
    if(soot_){glBindTexture(GL_TEXTURE_2D,GLuint(bound));glPixelStorei(GL_UNPACK_ALIGNMENT,align);}
}

void SurfaceMarks::add(const MarkHit& hit,const Frame& frame) {
    const auto kind=hit.kind;
    if(kind>marks::MISSILE || (kind==marks::MISSILE && !(hit.reach>0)))return;
    const double now=frame.now;
    // A round into a hole, or a laser hit within its scar's reach, deepens
    // that mark and restarts its time.
    if(kind==marks::BULLET || kind==marks::LASER) {
        const double reach=kind==marks::BULLET?marks::ROUND/2:double(cooling::LASER_SCAR_REACH)*marks::LASER_SIZE;
        for(auto& m:marks_) {
            if(!m.used || m.hit.kind!=kind || m.region!=frame.region || m.pushed>=0)continue;
            double d[3];
            for(int k=0;k<3;++k)d[k]=hit.position[k]+hit.scatter[k]-(m.hit.position[k]+m.hit.scatter[k]);
            const double facing=double(hit.normal[0])*m.hit.normal[0]+double(hit.normal[1])*m.hit.normal[1]+double(hit.normal[2])*m.hit.normal[2];
            if(marks::dot(d,d)>reach*reach || facing<.7)continue;
            const unsigned hits=m.pattern.hits+1;
            m.pattern=kind==marks::BULLET?marks::bullet(m.seed,hits):marks::laser(m.seed,hits);
            m.refreshed=m.ember_from=now;
            ++stats_.merged;
            if(!lay(m,frame)){m.used=false;++stats_.dropped;}
            return;
        }
    }
    // Each kind keeps its own ring: the oldest is pushed out to make room.
    const unsigned weight=kind==marks::SCORCH && hit.type==2?2:1;
    for(;;) {
        unsigned used=0;Mark* oldest=nullptr;
        for(auto& m:marks_)if(m.used && m.hit.kind==kind && m.pushed<0) {
            used+=m.weight;
            if(!oldest || m.refreshed<oldest->refreshed)oldest=&m;
        }
        if(used+weight<=marks::RING[kind] || !oldest)break;
        oldest->pushed=now;
    }
    Mark* slot=nullptr;
    for(auto& m:marks_)if(!m.used){slot=&m;break;}
    if(!slot){marks_.emplace_back();slot=&marks_.back();}
    Mark& m=*slot;
    m=Mark{};
    m.used=true;m.hit=hit;m.region=frame.region;m.weight=weight;m.born=m.refreshed=m.ember_from=now;
    m.seed=cooling::hash(hit.serial*2654435761u+0x51u*(kind+1u));
    m.spec=kind==marks::SCORCH && hit.type==2?1:0;
    for(int k=0;k<3;++k)m.centre[k]=hit.position[k]+hit.scatter[k];     // until it is laid
    if(kind==marks::BULLET)m.pattern=marks::bullet(m.seed);
    else if(kind==marks::LASER)m.pattern=marks::laser(m.seed);
    else if(kind==marks::MISSILE)m.pattern=marks::missile_scorch(m.seed,hit.reach);
    else layout(m);
    if(lay(m,frame))++stats_.laid;
    else {m.used=false;++stats_.dropped;}
}

void SurfaceMarks::update(const Frame& frame,const std::vector<MarkHit>& hits,std::uint32_t latest) {
    if(!on_){last_serial_=latest;return;}
    if((last_now_>=0 && frame.now+1<last_now_) || latest<last_serial_) {
        if(trace_)std::cerr<<"[marks] cleared: "<<(latest<last_serial_?"a new mission":"the clock went back")<<"\n";
        reset();
    }
    last_now_=frame.now;
    for(auto& m:marks_)if(m.used && threshold(m,frame.now)>=1){release(m);m.used=false;}
    if(frame.space || !frame.surface.mesh){last_serial_=std::max(last_serial_,latest);return;}
    for(const auto& hit:hits)
        if(hit.serial>last_serial_)add(hit,frame);
    last_serial_=std::max(last_serial_,latest);
}

void SurfaceMarks::notes(const Frame& frame,const std::vector<RemasterEffects::CharNote>& notes) {
    if(!on_ || notes.empty())return;
    std::vector<Mark*> changed;
    for(const auto& note:notes) {
        const auto& bomb=cooling::BOMBS[note.spec&1];
        Mark* best=nullptr;double nearest=1e300;
        for(auto& m:marks_) {
            if(!m.used || m.hit.kind!=marks::SCORCH || m.region!=frame.region || m.pushed>=0 || m.spec!=(note.spec&1u))continue;
            const double d[3]={note.origin[0]-m.hit.position[0],note.origin[1]-m.hit.position[1],note.origin[2]-m.hit.position[2]};
            const double away=marks::dot(d,d);
            if(note.blast) {
                if(m.aligned || frame.now-m.born>1000. || away>double(bomb.reach*.2f)*double(bomb.reach*.2f))continue;
            } else if(away>1.05*1.05*double(bomb.reach)*double(bomb.reach))continue;
            if(away<nearest){nearest=away;best=&m;}
        }
        if(!best)continue;
        if(note.blast) {
            best->aligned=true;best->blast_seed=note.seed;
            std::memcpy(best->blast_origin,note.origin,sizeof best->blast_origin);
            std::memcpy(best->blast_normal,note.normal,sizeof best->blast_normal);
        } else best->ground_fires.push_back({note.origin[0],note.origin[1],note.origin[2],1.2*double(note.size)});
        if(std::find(changed.begin(),changed.end(),best)==changed.end())changed.push_back(best);
    }
    // The faces stay; only the masks are evaluated again.
    double e1[3],e2[3];
    for(Mark* m:changed) {
        layout(*m);
        if(!marks::axes(m->hit.normal,e1,e2))continue;
        for(std::size_t g=0;g<m->groups.size();++g)marks::fill(m->groups[g],m->pattern,m->centre,e1,e2,g==0);
        upload(*m);
        if(trace_)std::cerr<<"[marks] scorch for contact "<<m->hit.serial<<": "<<(m->aligned?"its blast's patches and fires":"own layout")
                           <<", "<<m->ground_fires.size()<<" ground fire(s)\n";
    }
}

namespace {
// The fixed-function state both passes change, put back afterwards.
struct Saved {
    GLboolean blend,alpha,offset,texture,fog,cull,lighting,depth_mask,colour_array,texcoord_array,vertex_array;
    GLint src,dst,alpha_func,bound,env,depth_func;
    GLfloat alpha_ref,factor,units,fog_colour[4],colour[4];
    Saved() {
        blend=glIsEnabled(GL_BLEND);alpha=glIsEnabled(GL_ALPHA_TEST);offset=glIsEnabled(GL_POLYGON_OFFSET_FILL);
        texture=glIsEnabled(GL_TEXTURE_2D);fog=glIsEnabled(GL_FOG);cull=glIsEnabled(GL_CULL_FACE);lighting=glIsEnabled(GL_LIGHTING);
        colour_array=glIsEnabled(GL_COLOR_ARRAY);texcoord_array=glIsEnabled(GL_TEXTURE_COORD_ARRAY);vertex_array=glIsEnabled(GL_VERTEX_ARRAY);
        glGetBooleanv(GL_DEPTH_WRITEMASK,&depth_mask);
        glGetIntegerv(GL_BLEND_SRC,&src);glGetIntegerv(GL_BLEND_DST,&dst);glGetIntegerv(GL_ALPHA_TEST_FUNC,&alpha_func);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);glGetTexEnviv(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,&env);glGetIntegerv(GL_DEPTH_FUNC,&depth_func);
        glGetFloatv(GL_ALPHA_TEST_REF,&alpha_ref);glGetFloatv(GL_POLYGON_OFFSET_FACTOR,&factor);glGetFloatv(GL_POLYGON_OFFSET_UNITS,&units);
        glGetFloatv(GL_FOG_COLOR,fog_colour);glGetFloatv(GL_CURRENT_COLOR,colour);
    }
    ~Saved() {
        auto set=[](GLenum cap,GLboolean on){if(on)scene_gl::enable(cap);else scene_gl::disable(cap);};
        auto array=[](GLenum cap,GLboolean on){if(on)glEnableClientState(cap);else glDisableClientState(cap);};
        glFogfv(GL_FOG_COLOR,fog_colour);
        glDepthMask(depth_mask);glDepthFunc(GLenum(depth_func));
        glAlphaFunc(GLenum(alpha_func),alpha_ref);glPolygonOffset(factor,units);
        glColor4fv(colour);
        array(GL_COLOR_ARRAY,colour_array);array(GL_TEXTURE_COORD_ARRAY,texcoord_array);array(GL_VERTEX_ARRAY,vertex_array);
        scene_gl::blend_func(GLenum(src),GLenum(dst));
        scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,env);
        scene_gl::bind_texture(GL_TEXTURE_2D,GLuint(bound));
        set(GL_POLYGON_OFFSET_FILL,offset);set(GL_ALPHA_TEST,alpha);set(GL_CULL_FACE,cull);set(GL_LIGHTING,lighting);
        set(GL_FOG,fog);set(GL_TEXTURE_2D,texture);set(GL_BLEND,blend);
    }
};
} // namespace

void SurfaceMarks::draw_soot(const Frame& frame,const GLdouble view[16],const SceneShader::Haze* haze) {
    stats_.marks=0;stats_.triangles=0;
    if(!on_)return;
    const auto* placed=frame.surface.placed;const auto* removed=frame.surface.removed;
    auto visible=[&](const Mark& m,std::size_t triangle) {
        const auto p=m.draw_placements[triangle];
        return p<0 || !removed || removed->empty() || !placed || std::size_t(p)>=placed->size() || !removed->count((*placed)[p].key);
    };
    auto gather=[&](const Mark& m,std::vector<float>& out) {
        for(std::size_t t=0;t*15<m.draw.size();++t)
            if(visible(m,t))out.insert(out.end(),&m.draw[t*15],&m.draw[t*15]+15);
    };
    batch_.clear();
    std::vector<const Mark*> fading;
    for(const auto& m:marks_) {
        if(!m.used || m.region!=frame.region || m.draw.empty())continue;
        ++stats_.marks;
        if(threshold(m,frame.now)>0)fading.push_back(&m);else gather(m,batch_);
    }
    if(batch_.empty() && fading.empty())return;
    while(glGetError()!=GL_NO_ERROR){}
    {
        Saved saved;
        // The scene colour only: no light in the bloom's emission, no motion.
        GLint fbo=0,buffers[4]={GL_NONE,GL_NONE,GL_NONE,GL_NONE},count=1;
        const auto set_buffers=framebuffers_?draw_buffers():nullptr;
        if(set_buffers) {
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&fbo);
            if(fbo) {
                glGetIntegerv(GL_MAX_DRAW_BUFFERS,&count);count=std::min(count,GLint(4));
                for(GLint i=0;i<count;++i)glGetIntegerv(GL_DRAW_BUFFER0+i,&buffers[i]);
                const GLenum colour=GL_COLOR_ATTACHMENT0;set_buffers(1,&colour);
            }
        }
        glPushMatrix();glLoadMatrixd(view);
        // Fog to neutral grey: a mark fades into the distance as its surface does.
        scene_gl::haze(nullptr);
        const GLfloat grey[4]={.5f,.5f,.5f,1};glFogfv(GL_FOG_COLOR,grey);
        scene_gl::disable(GL_LIGHTING);scene_gl::disable(GL_CULL_FACE);
        scene_gl::enable(GL_TEXTURE_2D);scene_gl::bind_texture(GL_TEXTURE_2D,soot_);
        scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
        glColor4f(1,1,1,1);
        glDisableClientState(GL_COLOR_ARRAY);glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_DST_COLOR,GL_SRC_COLOR);   // modulate 2x
        scene_gl::enable(GL_ALPHA_TEST);
        glDepthMask(GL_FALSE);glDepthFunc(GL_LEQUAL);
        scene_gl::enable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1,-2);
        auto draw=[&](const std::vector<float>& v,float threshold) {
            if(v.empty())return;
            glAlphaFunc(GL_GREATER,threshold);
            glVertexPointer(3,GL_FLOAT,5*sizeof(float),v.data());
            glTexCoordPointer(2,GL_FLOAT,5*sizeof(float),v.data()+3);
            glDrawArrays(GL_TRIANGLES,0,GLsizei(v.size()/5));
            stats_.triangles+=unsigned(v.size()/15);
        };
        draw(batch_,0.f);
        std::vector<float> one;
        for(const Mark* m:fading){one.clear();gather(*m,one);draw(one,float(std::min(1.,threshold(*m,frame.now))));}
        glPopMatrix();
        scene_gl::haze(haze);
        if(fbo && set_buffers) {
            GLenum restore[4];for(GLint i=0;i<count;++i)restore[i]=GLenum(buffers[i]);
            while(count>1 && restore[count-1]==GL_NONE)--count;
            set_buffers(count,restore);
        }
    }
    if(const GLenum error=glGetError();error!=GL_NO_ERROR) {
        char code[16];std::snprintf(code,sizeof code,"0x%04x",unsigned(error));
        fail(std::string("the soot pass raised OpenGL error ")+code);
    }
}

void SurfaceMarks::draw_embers(const Frame& frame,const GLdouble view[16],const RemasterEffects& effects) {
    if(!on_ || !effects.enabled())return;
    struct Hot {const Mark* m;double cool;};
    std::vector<Hot> hot;
    for(const auto& m:marks_) {
        if(!m.used || m.region!=frame.region || m.draw.empty() || m.pushed>=0)continue;
        double life=marks::EMBER_MS[m.hit.kind];
        if(m.hit.kind==marks::SCORCH)life=.8*double(cooling::BOMBS[m.spec].scorch_ms);
        const double age=frame.now-m.ember_from;
        if(age<0 || age>=life)continue;
        hot.push_back({&m,std::pow(1.-age/life,1.5)});
    }
    if(hot.empty())return;
    Saved saved;
    glPushMatrix();glLoadMatrixd(view);
    scene_gl::disable(GL_LIGHTING);scene_gl::disable(GL_CULL_FACE);
    scene_gl::enable(GL_TEXTURE_2D);scene_gl::bind_texture(GL_TEXTURE_2D,ember_);
    scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glDisableClientState(GL_COLOR_ARRAY);glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);
    scene_gl::enable(GL_ALPHA_TEST);
    glDepthMask(GL_FALSE);glDepthFunc(GL_LEQUAL);
    scene_gl::enable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1,-2);
    scene_gl::emission_override(1.f);
    const float t=float(std::fmod(frame.now,8192.));
    std::vector<float> v;
    for(const auto& h:hot) {
        const Mark& m=*h.m;
        // The coolest texels go out first: a texel stays while its weight
        // beats the fall of the heat.
        const float threshold=float((1.-h.cool)/1.25);
        float flicker=1.f,peak=.9f;
        if(m.hit.kind==marks::LASER) {
            peak=1.f;flicker=.9f+.1f*std::sin(t*.027f+cooling::unit(m.seed)*cooling::TAU)*std::sin(t*.011f+1.7f);
        } else if(m.hit.kind==marks::SCORCH || m.hit.kind==marks::MISSILE) {
            peak=.95f;flicker=.85f+.15f*std::sin(t*.023f)*std::sin(t*.0091f+1.3f);
        }
        std::uint8_t rgb[3];
        effects.ember_colour(m.hit.kind==marks::LASER,float(h.cool)*peak,rgb);
        glColor4ub(std::uint8_t(rgb[0]*flicker),std::uint8_t(rgb[1]*flicker),std::uint8_t(rgb[2]*flicker),255);
        glAlphaFunc(GL_GREATER,threshold);
        v.clear();
        for(std::size_t tri=0;tri*15<m.draw.size();++tri) {
            const auto p=m.draw_placements[tri];
            const auto* placed=frame.surface.placed;const auto* removed=frame.surface.removed;
            if(p>=0 && removed && placed && std::size_t(p)<placed->size() && removed->count((*placed)[p].key))continue;
            v.insert(v.end(),&m.draw[tri*15],&m.draw[tri*15]+15);
        }
        if(v.empty())continue;
        glVertexPointer(3,GL_FLOAT,5*sizeof(float),v.data());
        glTexCoordPointer(2,GL_FLOAT,5*sizeof(float),v.data()+3);
        glDrawArrays(GL_TRIANGLES,0,GLsizei(v.size()/5));
    }
    scene_gl::emission_override(-1.f);
    glPopMatrix();
}
} // namespace woj::mission
