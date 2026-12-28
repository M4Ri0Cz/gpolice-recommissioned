// surface-marks-test: bullet holes and burn marks (docs/WEAPON-EFFECTS.md#marks).
//
//   surface-marks-test [--golden FILE]
//
// Laying and grouping on synthetic faces (walls, floors, a corner, a texture
// whose period wraps, an offset that is not a whole period, no face, a hit on
// a moving model, faces carried back from whole screen pixels), then the whole
// module through a stand-in renderer and camera: the one-frame delay, the
// surface point each bullet or laser hit is reported at (its remastered layers
// stand there), the soot and ember draws, the dissolve and Effects =
// original. FILE: the reference
// masks both games check (shared/marks-golden.txt, written by Weapons of
// Justice's tools/marks-design-figures.py --golden); the shared rules
// (mark_patterns.hpp) must give the same bytes here. A FILE that cannot be
// read fails the test.
#include "surface_marks.h"
#include "surface_marks.hpp"
extern "C" {
#include "engine_live_material.h"
}
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace gp1::marks;
namespace {
int failures=0,checks=0;
void expect(bool ok,const std::string& what) {++checks;if(!ok){++failures;std::cerr<<"FAIL: "<<what<<'\n';}}

// The reference masks, case by case (as Weapons of Justice's woj-surface-marks-check).
int golden(const std::string& path) {
    std::ifstream in(path);
    if(!in){expect(false,"the reference masks "+path+" can be read");return 1;}
    std::string line;unsigned cases=0,same=0;
    while(std::getline(in,line)) {
        std::istringstream head(line);std::string word,kind;
        head>>word;
        if(word!="case")continue;
        std::uint32_t seed;unsigned hits,k,n,spec,np,nf;double texel,cx,cy;
        head>>kind>>seed>>hits>>texel>>k>>n>>cx>>cy>>spec>>np>>nf;
        double reach=0;   // a missile's scorch: its reach (17 December 2026)
        if(kind=="missile")head>>reach;
        std::vector<Spot> patches,fires;
        for(unsigned i=0;i<np+nf;++i) {
            std::getline(in,line);std::istringstream s(line);Spot spot;s>>word>>spot.x>>spot.y>>spot.r;
            (word=="patch"?patches:fires).push_back(spot);
        }
        std::vector<int> factor(n*n),ember(n*n);
        for(auto* list:{&factor,&ember}) {
            std::getline(in,line);std::istringstream s(line);s>>word;
            for(auto& v:*list)s>>v;
        }
        Pattern p;
        if(kind=="bullet")p=bullet(seed,hits);
        else if(kind=="laser")p=laser(seed,hits);
        else if(kind=="missile")p=missile_scorch(seed,reach);
        else {
            std::vector<Spot> own_patches,own_fires;
            scorch_layout(cooling::BOMBS[spec],seed,own_patches,own_fires);
            bool layout_same=own_patches.size()==patches.size();
            for(std::size_t i=0;layout_same && i<patches.size();++i)
                layout_same=std::fabs(own_patches[i].x-patches[i].x)<1e-6 && std::fabs(own_patches[i].y-patches[i].y)<1e-6 && std::fabs(own_patches[i].r-patches[i].r)<1e-6;
            for(std::size_t i=0;layout_same && i<own_fires.size();++i)
                layout_same=i<fires.size() && std::fabs(own_fires[i].x-fires[i].x)<1e-6 && std::fabs(own_fires[i].y-fires[i].y)<1e-6 && std::fabs(own_fires[i].r-fires[i].r)<1e-6;
            expect(layout_same,"scorch "+std::to_string(seed)+": the blast's patches and middle fires match the reference");
            p=scorch(seed,cooling::BOMBS[spec].reach,patches,fires);
        }
        const double m=k*texel;
        unsigned wrong=0;
        for(unsigned j=0;j<n;++j)for(unsigned i=0;i<n;++i) {
            const auto t=evaluate(p,(i+.5)*m-cx,(j+.5)*m-cy,i,j,m,kind=="bullet" && i==n/2 && j==n/2);
            if(factor_byte(t.factor)!=factor[j*n+i] || ember_byte(t.ember)!=ember[j*n+i])++wrong;
        }
        expect(wrong==0,kind+" "+std::to_string(seed)+": "+std::to_string(wrong)+" texels differ from the reference");
        same+=wrong==0;++cases;
    }
    expect(cases>0,"the reference file holds cases");
    std::cout<<"  reference masks: "<<same<<" of "<<cases<<" cases give the same bytes\n";
    return 0;
}

// A plane of square tiles, each two triangles. Its texture repeats every
// `period` tiles (u and v run 0..1 over that many); `offset` moves the UVs
// by that many texels. axis: the plane's normal is +X (0), +Y (1) or +Z (2).
void plane(std::vector<Face>& out,int axis,double level,double from_a,double from_b,int tiles,double tile,std::uint32_t texture,
           int texels,int period,double offset=0,bool moving=false) {
    const int a=(axis+1)%3,b=(axis+2)%3;
    for(int i=0;i<tiles;++i)for(int j=0;j<tiles;++j) {
        double c[4][3],uv[4][2];
        for(int k=0;k<4;++k) {
            const int di=k==1||k==2,dj=k>=2;
            c[k][axis]=level;c[k][a]=from_a+(i+di)*tile;c[k][b]=from_b+(j+dj)*tile;
            uv[k][0]=(double(i%period+di)/period)*texels+offset;uv[k][1]=(double(j%period+dj)/period)*texels;
        }
        static const int triangles[2][3]={{0,1,2},{0,2,3}};
        for(const int* t:triangles) {
            Face f;f.texture=texture;f.width=f.height=texels;f.moving=moving;
            for(int v=0;v<3;++v){for(int r=0;r<3;++r)f.p[v][r]=c[t[v]][r];f.st[v][0]=uv[t[v]][0];f.st[v][1]=uv[t[v]][1];}
            out.push_back(f);
        }
    }
}
unsigned marked(const Group& g) {unsigned n=0;for(std::size_t i=0;i<g.soot.size();i+=4)n+=g.soot[i+3]!=0;return n;}

// The faces the copy keeps for a hit (surface_marks.cpp wanted(), 18 December
// 2026): lay() must find the same mark on them as on every face.
std::vector<Face> copied(const std::vector<Face>& faces,const Pattern& p,const double contact[3],const float n[3]) {
    const double reach=p.outer();
    std::vector<Face> out;
    for(const auto& f:faces)
        if(near_line(f.p,f.moving,contact,n,front_for(p.kind)+COPY_MARGIN,SURFACE_DEPTH+COPY_MARGIN,slab_of(reach)+COPY_MARGIN) &&
           in_square(f.p,contact,n,copy_square(reach)))out.push_back(f);
    return out;
}
// Lays the hit on every face and on the copied ones, and checks both give the
// same mark, byte for byte.
Laid lay_copied(const std::string& what,const std::vector<Face>& faces,const Pattern& p,const double contact[3],const float n[3],int usable) {
    const Laid all=lay(faces,p,contact,n,usable);
    const std::vector<Face> kept=copied(faces,p,contact,n);
    const Laid some=lay(kept,p,contact,n,usable);
    bool same=all.groups.size()==some.groups.size() && all.faces==some.faces && all.depth==some.depth && all.overflow==some.overflow &&
              (all.groups.empty() || std::memcmp(all.centre,some.centre,sizeof all.centre)==0);
    for(std::size_t g=0;same && g<all.groups.size();++g) {
        const Group& a=all.groups[g];const Group& b=some.groups[g];
        same=a.texture==b.texture && a.k==b.k && a.i0==b.i0 && a.j0==b.j0 && a.nx==b.nx && a.ny==b.ny && a.faces==b.faces &&
             a.soot==b.soot && a.ember==b.ember;
    }
    expect(same,what+": the copied faces lay the same mark ("+std::to_string(kept.size())+" of "+std::to_string(faces.size())+" faces)");
    return all;
}

void laying() {
    // A wall facing +X, its texture 64 texels over 1280 units (20 a texel);
    // the round's box touched 30 units out from it.
    {
        std::vector<Face> faces;plane(faces,0,0,-2000,-2000,8,500,7,64,2);
        const double contact[3]={30,100,-40};const float n[3]={1,0,0};
        const Laid laid=lay_copied("wall",faces,bullet(11),contact,n,28);
        expect(laid.groups.size()==1,"wall: one group ("+laid.why+")");
        expect(std::fabs(laid.depth-30)<1e-6,"wall: the surface lies 30 units in along the normal");
        expect(std::fabs(laid.centre[0])<1e-9,"wall: the mark lies on the wall");
        if(!laid.groups.empty()) {
            const Group& g=laid.groups[0];
            expect(marked(g)>20,"wall: the mask is marked");
            expect(g.residual<1e-6,"wall: exact faces fit the map exactly");
            // The texel under the hit is the hole.
            const double q[3]={laid.centre[0]-g.origin[0],laid.centre[1]-g.origin[1],laid.centre[2]-g.origin[2]};
            const long i=long(std::floor((g.t0[0]+g.to_texel[0][0]*q[0]+g.to_texel[0][1]*q[1]+g.to_texel[0][2]*q[2])/g.k)-g.i0);
            const long j=long(std::floor((g.t0[1]+g.to_texel[1][0]*q[0]+g.to_texel[1][1]*q[1]+g.to_texel[1][2]*q[2])/g.k)-g.j0);
            expect(i>=0 && j>=0 && i<g.nx && j<g.ny && g.soot[(j*g.nx+i)*4]==factor_byte(HOLE),"wall: the hit's texel is a hole");
            expect(g.nx<=28 && g.ny<=28,"wall: the mask fits a small cell");
        }
    }
    // A floor (+Y) whose texture repeats every tile: neighbouring faces'
    // texel coordinates differ by whole periods, so they share one grid.
    {
        std::vector<Face> faces;plane(faces,1,0,-1500,-1500,6,500,9,32,1);
        const double contact[3]={0,12,0};const float n[3]={0,1,0};
        const Laid laid=lay_copied("floor",faces,laser(5,4),contact,n,60);
        expect(laid.groups.size()==1 && laid.faces>=8,"floor, wrapping texture: one group over "+std::to_string(laid.faces)+" faces");
        if(!laid.groups.empty()) {
            unsigned on=0,shifted=0;
            for(const auto& f:faces) {
                double shift[2];
                if(on_grid(laid.groups[0],f.p,f.st,shift)){++on;shifted+=shift[0]!=0 || shift[1]!=0;}
            }
            expect(on==faces.size() && shifted>0,"floor: every tile lies on the grid, moved by whole periods ("+std::to_string(on)+", "+std::to_string(shifted)+" moved)");
        }
    }
    // The same texture offset by a third of its period is another grid.
    {
        std::vector<Face> faces;plane(faces,1,0,-1000,-1000,2,1000,9,32,1);
        std::vector<Face> other;plane(other,1,0,1000,-1000,1,1000,9,32,1,32/3.);
        faces.insert(faces.end(),other.begin(),other.end());
        const double contact[3]={950,10,0};const float n[3]={0,1,0};
        const Laid laid=lay_copied("offset floor",faces,laser(8,6),contact,n,60);
        expect(laid.groups.size()==2,"floor, offset by a third of a period: two groups ("+std::to_string(laid.groups.size())+")");
    }
    // A corner: the wall is too steep for a hit on the floor, but a hit on
    // the floor beside it still lays its mark.
    {
        std::vector<Face> faces;plane(faces,1,0,-2000,-2000,4,1000,3,64,1);
        plane(faces,0,0,-2000,-2000,4,1000,4,64,1);
        const double contact[3]={60,20,0};const float n[3]={0,1,0};
        const Laid laid=lay_copied("corner",faces,bullet(2),contact,n,28);
        expect(laid.groups.size()==1 && laid.groups[0].texture==3,"corner: the floor alone takes a mark beside the wall");
    }
    // No face, and a hit with nothing behind it in reach.
    {
        std::vector<Face> faces;
        const double contact[3]={0,0,0};const float n[3]={0,1,0};
        Laid laid=lay(faces,bullet(1),contact,n,28);
        expect(laid.groups.empty() && laid.why.rfind("no surface behind the hit",0)==0,"no face: nothing is laid ("+laid.why+")");
        plane(faces,1,-900,-1000,-1000,2,1000,3,64,1);
        laid=lay(faces,bullet(1),contact,n,28);
        expect(laid.groups.empty(),"a floor 900 units below: out of reach");
    }
    // A blast under the surface the engine draws, as on Mission 1's pad: a
    // bomb's or a missile's scorch takes the surface in front of it, a round's
    // hole does not. A blast between a street and something above it takes
    // the nearer; a surface more than BLAST_FRONT in front is out of reach
    // (17 December 2026).
    {
        std::vector<Face> faces;plane(faces,1,0,-4000,-4000,8,1000,3,64,1);
        const double contact[3]={0,-120,0};const float n[3]={0,1,0};
        Laid laid=lay_copied("pad",faces,missile_scorch(6,4332.2314453125),contact,n,60);
        expect(laid.groups.size()==1 && std::fabs(laid.depth+120)<1e-6 && std::fabs(laid.centre[1])<1e-6,
               "pad: a missile's scorch under the drawn surface lies on it ("+std::to_string(laid.depth)+")");
        laid=lay(faces,scorch(3,cooling::BOMBS[0].reach,{},{}),contact,n,60);
        expect(laid.groups.size()==1 && std::fabs(laid.depth+120)<1e-6,"pad: a bomb's scorch under the drawn surface lies on it");
        laid=lay(faces,bullet(3),contact,n,28);
        expect(laid.groups.empty() && laid.why.find("the nearest on its line lies 120 in front")!=std::string::npos,
               "pad: a round under the surface lays nothing and says where it is ("+laid.why+")");
        plane(faces,1,500,-4000,-4000,8,1000,4,64,1);
        const double street[3]={0,200,0};
        laid=lay_copied("street under a roof",faces,missile_scorch(6,4332.2314453125),street,n,60);
        expect(!laid.groups.empty() && laid.groups[0].texture==3 && std::fabs(laid.depth-200)<1e-6,
               "a blast 200 over the street and 300 under a roof: the street takes it ("+std::to_string(laid.depth)+")");
        std::vector<Face> high;plane(high,1,700,-4000,-4000,8,1000,3,64,1);
        const double low[3]={0,0,0};
        laid=lay(high,missile_scorch(6,4332.2314453125),low,n,60);
        expect(laid.groups.empty() && BLAST_FRONT==SURFACE_DEPTH && laid.why.find("lies 700 in front")!=std::string::npos,
               "a surface 700 in front of a blast is out of reach ("+laid.why+")");
    }
    // A hit on a craft: a moving model's face lies between the hit and the
    // street under it. A moving face below the street does not stop it.
    {
        std::vector<Face> faces;plane(faces,1,0,-2000,-2000,4,1000,3,64,1);
        plane(faces,1,150,-300,-300,1,600,0,0,1,0,true);
        const double contact[3]={0,170,0};const float n[3]={0,1,0};
        Laid laid=lay_copied("craft",faces,bullet(4),contact,n,28);
        expect(laid.groups.empty() && laid.why.rfind("the hit lies on a moving model",0)==0,"craft: a hit on a moving model lays nothing ("+laid.why+")");
        std::vector<Face> below;plane(below,1,0,-2000,-2000,4,1000,3,64,1);
        plane(below,1,-200,-300,-300,1,600,0,0,1,0,true);
        laid=lay_copied("craft below the street",below,bullet(4),contact,n,28);
        expect(laid.groups.size()==1,"craft below the street: the street takes the mark");
    }
    // More grids than a mark may take: the rest go through the first group.
    // A scorch takes up to eight (gp1's streets are many small tiles, each
    // with its own grid), a hole or a burn four.
    {
        std::vector<Face> faces;
        for(int t=0;t<16;++t)plane(faces,1,0,-1000+(t/4)*500,-1000+(t%4)*500,1,500,20+t,64,1);
        const double contact[3]={0,40,0};const float n[3]={0,1,0};
        const Laid laid=lay_copied("sixteen textures",faces,scorch(3,cooling::BOMBS[0].reach,{},{}),contact,n,60);
        expect(groups_for(SCORCH)==8 && laid.groups.size()==groups_for(SCORCH) && laid.overflow,
               "bomb over sixteen textures: eight groups and the rest through the first ("+std::to_string(laid.groups.size())+")");
        std::vector<Face> small;
        for(int t=0;t<16;++t)plane(small,1,0,-120+(t/4)*60,-120+(t%4)*60,1,60,60+t,64,1);
        const Laid hole=lay(small,bullet(5),contact,n,28);
        expect(groups_for(BULLET)==4 && groups_for(LASER)==4 && hole.groups.size()==groups_for(BULLET) && hole.overflow,
               "a hole over sixteen textures: four groups and the rest through the first ("+std::to_string(hole.groups.size())+")");
        const Laid missile=lay(faces,missile_scorch(4,4332.2314453125),contact,n,60);
        expect(groups_for(MISSILE)==8 && missile.groups.size()==groups_for(MISSILE),
               "a missile's scorch over sixteen textures: eight groups, as a bomb's ("+std::to_string(missile.groups.size())+")");
    }
    // Faces carried back from the screen: corners off by up to 6 world
    // units. The tiles still form one grid, within the slack.
    {
        std::vector<Face> faces;plane(faces,1,0,-2000,-2000,8,500,5,64,1);
        std::uint32_t r=12345;
        for(auto& f:faces)for(auto& p:f.p)for(double& c:p){r=r*1664525u+1013904223u;c+=(double(r>>8)/16777216.-.5)*12;}
        const double contact[3]={10,25,-30};const float n[3]={0,1,0};
        const Laid laid=lay_copied("noisy floor",faces,laser(9,3),contact,n,60);
        unsigned on=0;
        if(!laid.groups.empty())for(const auto& f:faces){double shift[2];on+=on_grid(laid.groups[0],f.p,f.st,shift);}
        expect(laid.groups.size()==1,"noisy floor: one group ("+std::to_string(laid.groups.size())+")");
        expect(on==faces.size(),"noisy floor: every tile on the grid ("+std::to_string(on)+" of "+std::to_string(faces.size())+")");
        if(!laid.groups.empty())std::cout<<"  noisy floor: fitted residual "<<laid.groups[0].residual<<" texels\n";
    }
    // What the copy refuses (18 December 2026): a parallel floor out of the
    // slab, a wall too steep to take the mark, the same floor beyond the
    // mark's square, and a face with no area. A moving face of any slope on
    // the line is kept: it may stand in front of the surface.
    {
        const double contact[3]={0,40,0};const float n[3]={0,1,0};
        const Pattern p=missile_scorch(6,4332.2314453125);
        const double reach=p.outer(),slab=slab_of(reach)+COPY_MARGIN,front=BLAST_FRONT+COPY_MARGIN,along=SURFACE_DEPTH+COPY_MARGIN;
        auto tri=[](double a0,double a1,double a2,double b0,double b1,double b2,double c0,double c1,double c2) {
            Face f;f.texture=3;f.width=f.height=64;
            const double q[3][3]={{a0,a1,a2},{b0,b1,b2},{c0,c1,c2}};
            std::memcpy(f.p,q,sizeof f.p);
            return f;
        };
        const Face floor=tri(-500,0,-500,500,0,-500,500,0,500);
        expect(near_line(floor.p,false,contact,n,front,along,slab) && in_square(floor.p,contact,n,reach),"copy: the floor under the hit is kept");
        const double high=40+front+slab+10,low=40-along-slab+10;
        const Face roof=tri(-500,high,-500,500,high,-500,500,high,500);
        expect(!near_line(roof.p,false,contact,n,front,along,slab),"copy: a parallel surface past the front and slab is refused");
        const Face below=tri(-500,low,-500,500,low,-500,500,low,500);
        expect(near_line(below.p,false,contact,n,front,along,slab),"copy: a parallel surface just within the depth and slab is kept");
        const Face wall=tri(1000,0,-500,1000,2000,-500,1000,2000,500);
        expect(!near_line(wall.p,false,contact,n,front,along,slab),"copy: a wall too steep to take the mark is refused");
        Face craft=wall;craft.moving=1;
        expect(near_line(craft.p,true,contact,n,front,along,slab),"copy: a moving face of any slope near the line is kept");
        const double square=copy_square(reach);
        expect(square>=1.25*reach && square-reach>=COPY_MARGIN,"copy: the square reaches a quarter past the mark's");
        const Face far=tri(square+10,0,-500,square+1000,0,-500,square+1000,0,500);
        expect(near_line(far.p,false,contact,n,front,along,slab) && !in_square(far.p,contact,n,square),
               "copy: the same floor beyond the copied square is refused");
        const Face edge=tri(square-10,0,-500,square+1000,0,-500,square+1000,0,500);
        expect(in_square(edge.p,contact,n,square),"copy: a face reaching into the square is kept");
        const Face flat=tri(0,0,0,100,0,0,200,0,0);
        expect(!near_line(flat.p,true,contact,n,front,along,slab),"copy: a face with no area is refused");
    }
}

// The stand-in renderer and camera for the module's draws.
struct Draw {gp_render_material material;std::uint32_t texture;std::vector<gp_render_vertex> v;float visibility;std::uint8_t fog[3];};
std::vector<Draw> draws;
unsigned atlases=0,updates=0;
gp_world_face_observer observer=nullptr;
gp_marks_view camera{};
// The surface points reported to the weapon effects (gp_weapon_fx_hit_surface).
struct Report {unsigned count=0;std::uint32_t seed=0;unsigned kind=0;int found=0;double point[3]{};} report;
} // namespace

extern "C" {
std::uint32_t gp_render_atlas_rgba(int size,int levels,const std::uint8_t fill[4]) {
    expect(size==1024 && levels==3 && fill,"the atlas is 1024 square with three levels");
    return 0x10000u|(100+atlases++);
}
int gp_render_atlas_update(std::uint32_t texture,int level,int x,int y,int width,int height,const std::uint8_t* pixels) {
    expect(texture && pixels && level>=0 && level<3 && x>=0 && y>=0 && x+width<=(1024>>level) && y+height<=(1024>>level),"an atlas update stays in its level");
    ++updates;return 1;
}
int gp_render_texture_size(std::uint32_t texture,int* width,int* height) {*width=*height=texture?64:0;return texture!=0;}
int gp_render_texture_release(std::uint32_t) {return 1;}
int gp_render_texture_emission(std::uint32_t,float gain,const std::uint8_t*,std::size_t) {expect(gain==1.f,"the embers bloom at gain 1");return 1;}
const char* gp_render_error(void) {return "stand-in";}
int gp_render_draw_material(const gp_render_material* material,std::uint32_t texture,const gp_render_vertex* v,std::size_t n,
                            const std::uint32_t* idx,std::size_t ni,float visibility,const std::uint8_t fog[3]) {
    Draw d{*material,texture,{},visibility,{fog[0],fog[1],fog[2]}};
    for(std::size_t i=0;i<ni;++i){expect(idx[i]<n,"a draw's indices are in range");d.v.push_back(v[idx[i]]);}
    draws.push_back(d);return 1;
}
void gp_native_material_marks_observer(gp_world_face_observer o) {observer=o;}
int gp_weapon_fx_in_effect(void) {return 0;}
int gp_weapon_fx_view(gp_marks_view* out) {*out=camera;return 1;}
void gp_weapon_fx_ember_colour(int laser,float heat,std::uint8_t out[3]) {out[0]=std::uint8_t(255*heat);out[1]=std::uint8_t((laser?60:160)*heat);out[2]=std::uint8_t(20*heat);}
void gp_weapon_fx_hit_surface(std::uint32_t seed,unsigned kind,int found,const double point[3]) {
    ++report.count;report.seed=seed;report.kind=kind;report.found=found;
    if(found)std::memcpy(report.point,point,sizeof report.point);
}
}

namespace {
// The engine's projection of a world point: whole pixels and whole depth
// steps of 16 units, as engine_textured_variants.c receives them.
gp_render_vertex engine_vertex(const double p[3],double u,double v) {
    double cam[3];
    for(int i=0;i<3;++i){cam[i]=0;for(int j=0;j<3;++j)cam[i]+=(p[j]-camera.eye[j])*camera.c[j*3+i];}
    const double z=std::round(cam[2]/16);
    gp_render_vertex out{};
    out.x=float(std::round(camera.origin_x+camera.focal_x*cam[0]/cam[2]*.5));
    out.y=float(std::round(camera.origin_y-camera.focal_y*cam[1]/cam[2]*.5));
    out.reciprocal_w=float(1/z);
    out.depth=float(camera.depth_k*(1-camera.near_z/16/z));
    out.u=float(u);out.v=float(v);out.rgba[0]=out.rgba[1]=out.rgba[2]=out.rgba[3]=255;
    return out;
}
// `clutter` faces drawn first, as a city close to a mark draws thousands over
// its screen box: upright faces standing on the street, of the street's own
// texture, too steep to take a mark. They are large enough (some 20 pixels)
// that whole screen pixels keep them upright when carried back to the world.
void draw_clutter(unsigned clutter) {
    std::vector<gp_render_vertex> v;std::vector<std::uint32_t> idx;
    const unsigned side=unsigned(std::ceil(std::sqrt(double(clutter))));
    for(unsigned k=0;k<clutter;++k) {
        const double x=-1700+4000.*(k%side)/side,z=-1000+4000.*(k/side)/side;
        const double c[3][3]={{x,0,z},{x+200,0,z},{x,400,z}};
        for(const auto& q:c){idx.push_back(std::uint32_t(v.size()));v.push_back(engine_vertex(q,0,0));}
    }
    observer(0x10005u,v.data(),v.size(),idx.data(),idx.size(),.9f,0);
}
// One frame: the street drawn (a tile grid with a repeating texture), then a
// model's faces, then the world complete.
void frame(std::uint32_t tick,const gp_mark_hit* hit,int game=1,unsigned clutter=0) {
    gp_surface_marks_frame_begin(game,tick,1);
    if(observer && clutter)draw_clutter(clutter);
    if(observer)for(int i=-6;i<6;++i)for(int j=-6;j<6;++j) {
        const double c[4][3]={{i*1000.,0,j*1000.},{i*1000.+1000,0,j*1000.},{i*1000.+1000,0,j*1000.+1000},{i*1000.,0,j*1000.+1000}};
        const double uv[4][2]={{0,0},{1,0},{1,1},{0,1}};
        gp_render_vertex v[4];for(int k=0;k<4;++k)v[k]=engine_vertex(c[k],uv[k][0],uv[k][1]);
        bool ok=true;for(const auto& q:v)ok=ok && q.reciprocal_w>0 && q.reciprocal_w<1;
        if(!ok)continue;
        const std::uint32_t idx[6]={0,1,2,0,2,3};
        observer(0x10005u,v,4,idx,6,.9f,0);
    }
    if(hit)gp_surface_marks_hit(hit);
    gp_surface_marks_soot();
    gp_surface_marks_embers();
}
unsigned count(std::uint32_t texture,gp_render_blend_mode blend) {
    unsigned n=0;for(const auto& d:draws)n+=d.texture==texture && d.material.blend==blend?unsigned(d.v.size()/3):0;return n;
}

void module() {
    // A camera 6000 units up and 9000 back, looking down at the street.
    camera.eye[0]=0;camera.eye[1]=6000;camera.eye[2]=-9000;
    const double pitch=std::atan2(6000.,9000.),cp=std::cos(pitch),sp=std::sin(pitch),f=1.6;
    // camera[i] = sum_j (world[j] - eye[j]) c[j*3+i]: right, up, forward (the FOV in the columns).
    const double right[3]={1,0,0},up[3]={0,cp,sp},fwd[3]={0,-sp,cp};
    for(int j=0;j<3;++j){camera.c[j*3]=float(right[j]*f);camera.c[j*3+1]=float(up[j]*f);camera.c[j*3+2]=float(fwd[j]);}
    camera.near_z=16*32;camera.far_z=16*4096;camera.focal_x=camera.focal_y=1080/1.6f;camera.origin_x=960;camera.origin_y=540;
    camera.depth_k=camera.far_z/(camera.far_z-camera.near_z);

    // Effects = original: nothing watches the faces and nothing is drawn.
    gp_surface_marks_configure(0);
    expect(!observer,"original: no face observer");
    gp_mark_hit h{};h.kind=GP_MARK_BULLET;h.origin[0]=300;h.origin[1]=40;h.origin[2]=500;h.normal[1]=1;h.seed=77;
    frame(1000,&h);frame(1016,nullptr);
    expect(draws.empty() && !gp_surface_marks_live(),"original: no draws, nothing live");
    expect(!gp_surface_marks_hit(&h) && !report.count,"original: a hit is not taken and nothing is reported");

    gp_surface_marks_configure(1);
    expect(observer!=nullptr,"low: the faces are watched");
    frame(2000,&h);
    expect(draws.empty() && gp_surface_marks_live(),"the hit's frame: nothing drawn yet, the hit waits");
    frame(2016,nullptr);
    gp_surface_marks_stats s{};gp_surface_marks_stats_read(&s);
    expect(s.laid==1,"the next frame lays the mark ("+std::to_string(s.laid)+" laid, "+std::to_string(s.dropped)+" dropped)");
    // The hit stands where its mark lies: on the street under it.
    auto on_street=[](const double p[3]){return std::fabs(p[0]-300)<1e-6 && std::fabs(p[1])<12 && std::fabs(p[2]-500)<1e-6;};
    expect(report.count==1 && report.seed==77 && report.kind==GP_MARK_BULLET && report.found && on_street(report.point),
           "the hit's surface is reported with its mark: "+std::to_string(report.point[0])+" "+std::to_string(report.point[1])+" "+std::to_string(report.point[2]));
    {
        // A later round into the hole needs no wait; one beside it does.
        double at[3]{};std::int32_t beside[3]={h.origin[0]+400,h.origin[1],h.origin[2]};
        expect(gp_surface_marks_on_mark(GP_MARK_BULLET,h.origin,h.normal,at) && on_street(at),"a round into the hole stands on it at once");
        expect(!gp_surface_marks_on_mark(GP_MARK_BULLET,beside,h.normal,at) && !gp_surface_marks_on_mark(GP_MARK_LASER,h.origin,h.normal,at),
               "a round beside the hole, or a laser hit, waits");
        const float away[3]={0,-1,0};
        expect(!gp_surface_marks_on_mark(GP_MARK_BULLET,h.origin,away,at),"a round from the other side waits");
    }
    const std::uint32_t soot=0x10000u|100,ember=0x10000u|101;
    const unsigned soot_triangles=count(soot,GP_BLEND_MODULATE2X);
    expect(soot_triangles>0,"the soot is drawn on the street the frame it is laid ("+std::to_string(soot_triangles)+" triangles)");
    expect(count(ember,GP_BLEND_ONE_ONE)>0,"its embers glow");
    for(const auto& d:draws) {
        if(d.texture!=soot)continue;
        expect(d.material.surface_decal && d.material.cutout && !d.material.depth_write && d.fog[0]==128 && d.visibility==.9f,
               "soot: a decal, cut out, fading to grey with the face's fog");
        for(const auto& v:d.v)expect(v.u>=0 && v.u<=1 && v.v>=0 && v.v<=.5f && v.depth>=0 && v.depth<=1,"soot: in a small cell, depth in range");
        break;
    }
    // Every soot corner lies within the hit's mark on the screen.
    float lo[2]={1e9f,1e9f},hi[2]={-1e9f,-1e9f};
    for(const auto& d:draws)if(d.texture==soot)for(const auto& v:d.v){lo[0]=std::min(lo[0],v.x);lo[1]=std::min(lo[1],v.y);hi[0]=std::max(hi[0],v.x);hi[1]=std::max(hi[1],v.y);}
    const double spot[3]={300,0,500};
    const gp_render_vertex centre=engine_vertex(spot,0,0);
    expect(lo[0]<centre.x && centre.x<hi[0] && lo[1]<centre.y && centre.y<hi[1] && hi[0]-lo[0]<200,"soot: drawn round the hit");
    // Embers go out; the soot stays.
    draws.clear();
    for(std::uint32_t t=3000;t<=4000;t+=500)frame(t,nullptr);
    draws.clear();frame(4500,nullptr);
    expect(count(soot,GP_BLEND_MODULATE2X)==soot_triangles && count(ember,GP_BLEND_ONE_ONE)==0,"after a second: soot without embers");
    // A second round into the hole deepens it rather than making another.
    frame(4600,&h);frame(4616,nullptr);
    gp_surface_marks_stats_read(&s);
    expect(s.laid==1 && s.merged==1,"a round into the hole deepens it");
    expect(report.count==2 && report.found && on_street(report.point),"it stands at its own point on the hole");
    // Kept for KEEP_MS from the last round, then dissolved over DISSOLVE_MS.
    const unsigned before=updates;
    for(std::uint32_t t=5000;t<=4616+45000+3000+1000;t+=1000)frame(t,nullptr);
    expect(updates>before,"the dissolve re-uploads the cell");
    draws.clear();frame(4616+45000+3000+1200,nullptr);
    expect(count(soot,GP_BLEND_MODULATE2X)==0 && !gp_surface_marks_live(),"dissolved: nothing drawn, nothing live");
    // A clock that goes back (a new mission) clears the marks.
    frame(60000,&h);frame(60016,nullptr);
    expect(gp_surface_marks_live(),"a new mark");
    frame(100,nullptr);
    expect(!gp_surface_marks_live(),"the clock went back: the marks are cleared");
    // A hit on a model: its faces are drawn inside a shape bracket.
    gp_mark_hit c=h;c.origin[1]=250;
    frame(200,&c);
    gp_surface_marks_frame_begin(1,216,1);
    {
        const double q[4][3]={{0,230,200},{600,230,200},{600,230,800},{0,230,800}};
        gp_render_vertex v[4];for(int k=0;k<4;++k)v[k]=engine_vertex(q[k],0,0);
        const std::uint32_t idx[6]={0,1,2,0,2,3};
        observer(0,v,4,idx,6,1.f,1);
    }
    const unsigned reports=report.count;
    gp_surface_marks_soot();
    gp_surface_marks_stats_read(&s);
    expect(s.laid==2 && !gp_surface_marks_live(),"a hit on a model leaves no mark");
    expect(report.count==reports+1 && !report.found,"and finds no surface: it stands where the original put it");
    // A missile's scorch: taken only with a reach, laid a frame later and
    // reported, so its explosion's glow can stand over it.
    gp_mark_hit m=h;m.kind=GP_MARK_MISSILE;m.reach=0;
    expect(!gp_surface_marks_hit(&m),"a missile's scorch with no reach is not taken");
    m.reach=4332.f;m.seed=91;
    frame(300,&m);frame(316,nullptr);
    gp_surface_marks_stats_read(&s);
    expect(s.laid==3 && report.kind==GP_MARK_MISSILE && report.seed==91 && report.found && on_street(report.point),
           "a missile's scorch is laid on the street and its surface reported ("+std::to_string(s.laid)+" laid)");
    // Close to a scorch the city draws more faces over its box than the pool
    // holds (seen in flight, 18 December 2026). Only the faces a mark or a hit
    // can use are copied, so the scorch is drawn as before, and a new hit is
    // still laid.
    draws.clear();frame(332,nullptr);
    const unsigned clear=count(soot,GP_BLEND_MODULATE2X);
    draws.clear();frame(348,nullptr,1,9000);
    gp_surface_marks_stats_read(&s);
    expect(clear>0 && count(soot,GP_BLEND_MODULATE2X)==clear && s.full==0,
           "9000 upright faces drawn first: the scorch keeps its "+std::to_string(clear)+" soot triangles ("+
           std::to_string(count(soot,GP_BLEND_MODULATE2X))+" drawn, pool full "+std::to_string(s.full)+")");
    gp_mark_hit second=m;second.origin[0]=-1500;second.origin[2]=1500;second.seed=92;
    frame(364,&second,1,9000);frame(380,nullptr,1,9000);
    gp_surface_marks_stats_read(&s);
    expect(s.laid==4 && report.seed==92 && report.found && std::fabs(report.point[1])<12,
           "a second missile's hit among 9000 upright faces is laid ("+std::to_string(s.laid)+" laid)");
    // A scorch: with embers and unreported as a bomb's is; with a reach to its
    // surface it is reported as the other kinds are, and laid only where one
    // is that near; cold (an EPP's) it has its soot and no embers.
    gp_surface_marks_configure(0);gp_surface_marks_configure(1);
    auto cells=[&](gp_render_blend_mode blend){unsigned n=0;for(const auto& d:draws)n+=d.material.blend==blend?unsigned(d.v.size()/3):0;return n;};
    gp_mark_hit b=h;b.kind=GP_MARK_SCORCH;b.spec=GP_MARK_BOMBLET;b.reach=5130.f;b.seed=101;
    unsigned told=report.count;
    frame(1000,&b);draws.clear();frame(1016,nullptr);
    expect(cells(GP_BLEND_MODULATE2X)>0 && cells(GP_BLEND_ONE_ONE)>0 && report.count==told,"a bomblet's scorch has embers and is not reported");
    gp_surface_marks_configure(0);gp_surface_marks_configure(1);
    b.cold=1;b.within=1045.f;b.seed=102;
    gp_surface_marks_stats_read(&s);const auto laid_before=s.laid;
    frame(2000,&b);draws.clear();frame(2016,nullptr);
    gp_surface_marks_stats_read(&s);
    expect(s.laid==laid_before+1 && cells(GP_BLEND_MODULATE2X)>0 && cells(GP_BLEND_ONE_ONE)==0,"a cold scorch has soot and no embers");
    expect(report.count==told+1 && report.kind==GP_MARK_SCORCH && report.seed==102 && report.found && on_street(report.point),"and its surface is reported");
    b.origin[1]=1145;b.seed=103;
    frame(2100,&b);frame(2116,nullptr);
    gp_surface_marks_stats_read(&s);
    expect(s.laid==laid_before+1 && report.count==told+2 && report.seed==103 && !report.found,"1,145 units over the street: no surface near enough, no mark");
    b.origin[1]=945;b.seed=104;
    frame(2200,&b);frame(2216,nullptr);
    gp_surface_marks_stats_read(&s);
    expect(s.laid==laid_before+2 && report.count==told+3 && report.seed==104 && report.found,"945 units over it: laid");
    gp_surface_marks_configure(0);
}
} // namespace

int main(int argc,char** argv) {
    std::string golden_path;
    for(int i=1;i<argc;++i)if(std::string(argv[i])=="--golden" && i+1<argc)golden_path=argv[++i];
    if(!golden_path.empty())golden(golden_path);
    laying();
    module();
    std::cout<<"surface marks: "<<checks-failures<<" of "<<checks<<" checks passed\n";
    return failures?1:0;
}
