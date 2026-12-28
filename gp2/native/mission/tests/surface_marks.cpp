// woj-surface-marks-check: bullet holes and burn marks (docs/MARKS-DESIGN.md#checks).
//
//   woj-surface-marks-check [--golden FILE]
//
// FILE: the reference masks from tools/marks-design-figures.py --golden. Each
// rule must give the same stored bytes, texel for texel. Without it the
// layout, clipping, grouping, merging, ring and dissolve checks still run.
#include "../surface_marks.hpp"
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>

using namespace woj::mission;
namespace {
int failures=0,checks=0;
void expect(bool ok,const std::string& what) {++checks;if(!ok){++failures;std::cerr<<"FAIL: "<<what<<'\n';}}

// The reference masks, case by case.
int golden(const std::string& path) {
    std::ifstream in(path);
    if(!in){std::cerr<<"cannot read "<<path<<'\n';return 1;}
    std::string line;
    unsigned cases=0;
    while(std::getline(in,line)) {
        std::istringstream head(line);std::string word,kind;
        head>>word;
        if(word!="case")continue;
        std::uint32_t seed;unsigned hits,k,n,spec,np,nf;double texel,cx,cy;
        head>>kind>>seed>>hits>>texel>>k>>n>>cx>>cy>>spec>>np>>nf;
        double reach=0;   // a missile's scorch: its reach (17 December 2026)
        if(kind=="missile")head>>reach;
        std::vector<marks::Spot> patches,fires;
        for(unsigned i=0;i<np+nf;++i) {
            std::getline(in,line);std::istringstream s(line);marks::Spot spot;s>>word>>spot.x>>spot.y>>spot.r;
            (word=="patch"?patches:fires).push_back(spot);
        }
        std::vector<int> factor(n*n),ember(n*n);
        for(auto* list:{&factor,&ember}) {
            std::getline(in,line);std::istringstream s(line);s>>word;
            for(auto& v:*list)s>>v;
        }
        marks::Pattern p;
        if(kind=="bullet")p=marks::bullet(seed,hits);
        else if(kind=="laser")p=marks::laser(seed,hits);
        else if(kind=="missile")p=marks::missile_scorch(seed,reach);
        else {
            // The middle patches and fires the game derives from the blast's
            // seed must be the script's (cooling::scorch_patch, scorch_fire).
            std::vector<marks::Spot> own_patches,own_fires;
            marks::scorch_layout(cooling::BOMBS[spec],seed,own_patches,own_fires);
            bool same=own_patches.size()==patches.size();
            for(std::size_t i=0;same && i<patches.size();++i)
                same=std::fabs(own_patches[i].x-patches[i].x)<1e-6 && std::fabs(own_patches[i].y-patches[i].y)<1e-6 && std::fabs(own_patches[i].r-patches[i].r)<1e-6;
            for(std::size_t i=0;same && i<own_fires.size();++i)
                same=i<fires.size() && std::fabs(own_fires[i].x-fires[i].x)<1e-6 && std::fabs(own_fires[i].y-fires[i].y)<1e-6 && std::fabs(own_fires[i].r-fires[i].r)<1e-6;
            expect(same,"scorch "+std::to_string(seed)+": the blast's patches and middle fires match the script's");
            p=marks::scorch(seed,cooling::BOMBS[spec].reach,patches,fires);
        }
        const double m=k*texel;
        unsigned wrong=0,marked=0;
        for(unsigned j=0;j<n;++j)for(unsigned i=0;i<n;++i) {
            const auto t=marks::evaluate(p,(i+.5)*m-cx,(j+.5)*m-cy,i,j,m,kind=="bullet" && i==n/2 && j==n/2);
            const int f=marks::factor_byte(t.factor),e=marks::ember_byte(t.ember);
            if(f!=factor[j*n+i] || e!=ember[j*n+i]) {
                if(wrong<4)std::cerr<<"  "<<kind<<" "<<seed<<" texel "<<i<<","<<j<<": "<<f<<"/"<<e<<" against "<<factor[j*n+i]<<"/"<<ember[j*n+i]<<'\n';
                ++wrong;
            }
            marked+=t.factor!=1;
        }
        expect(wrong==0,kind+" "+std::to_string(seed)+" ("+std::to_string(n)+"x"+std::to_string(n)+", k "+std::to_string(k)+
               "): "+std::to_string(wrong)+" texels differ from the reference");
        std::cout<<"  reference "<<kind<<" seed "<<seed<<", hits "<<hits<<", texel "<<texel<<": "<<n<<"x"<<n<<", "<<marked<<" marked, "
                 <<(wrong?"differs":"same bytes")<<'\n';
        ++cases;
    }
    expect(cases>0,"the reference file holds cases");
    return 0;
}

// A synthetic city: a level floor of square tiles, a wall and their textures.
struct City {
    WorldMesh mesh;
    std::map<int,WorldTexture> textures;
    std::vector<WorldRegion::PlacedRange> placed;
    std::set<CollisionData::PlacementKey> removed;
    void texture(int id,unsigned size) {textures[id]={size,size,std::vector<unsigned char>(size*size*4,255)};}
    // A quad from a, b, c, d (corners in order) with UVs 0..1 (u along a->b, v along a->d).
    void quad(int tex,const std::array<double,3>& a,const std::array<double,3>& b,const std::array<double,3>& c,const std::array<double,3>& d,
              std::array<std::int16_t,4> normal) {
        if(mesh.batches.empty() || mesh.batches.back().texture!=tex)mesh.batches.push_back({tex,std::uint32_t(mesh.vertices.size()),0});
        auto v=[&](const std::array<double,3>& p,float u,float w){
            mesh.vertices.push_back({float(p[0]),float(p[1]),float(p[2]),u,w,1,1,1});mesh.normals.push_back(normal);};
        // Wound so that the normal faces `normal`.
        v(a,0,0);v(d,0,1);v(c,1,1);v(a,0,0);v(c,1,1);v(b,1,0);
        mesh.batches.back().count+=6;mesh.face_flags.push_back(0);mesh.face_flags.push_back(0);
    }
    // n x n floor tiles of `tile` units at height 0 from (0, 0).
    void floor(int tex,unsigned n,double tile) {
        for(unsigned j=0;j<n;++j)for(unsigned i=0;i<n;++i)
            quad(tex,{i*tile,0,j*tile},{(i+1)*tile,0,j*tile},{(i+1)*tile,0,(j+1)*tile},{i*tile,0,(j+1)*tile},{0,4096,0,0});
    }
    marks::Surface surface() const {return {&mesh,&placed,&removed,&textures,nullptr};}
};
const float UP[3]={0,1,0};
// Whether a group's mask coordinates are its surface's texels: at every
// vertex, (s + i0) k (and t) differ from the surface texel under it by one
// whole number of texels (the group's reference tile).
bool on_surface_grid(const marks::Group& g,double texel) {
    double offset[2]={0,0};bool first=true,ok=!g.vertices.empty();
    for(std::size_t v=0;v+5<=g.vertices.size();v+=5) {
        const double d[2]={(g.vertices[v+3]+double(g.i0))*g.k-g.vertices[v]/texel,(g.vertices[v+4]+double(g.j0))*g.k-g.vertices[v+2]/texel};
        if(first){offset[0]=d[0];offset[1]=d[1];first=false;}
        for(int a=0;a<2;++a)ok=ok && std::fabs(d[a]-offset[a])<2e-3 && std::fabs(d[a]-std::round(d[a]))<2e-3;
    }
    return ok;
}

void layout_checks() {
    // A wall panel's texels are 131 units across (the city's median).
    City city;city.texture(7,16);city.floor(7,8,16*131.);
    // A wall standing on the floor at x = 1000, facing -x.
    city.quad(7,{1000,0,0},{1000,0,2096},{1000,2096,2096},{1000,2096,0},{-4096,0,0,0});
    const auto s=city.surface();
    const double at[3]={300,0,300};
    auto bullet=marks::lay(s,marks::bullet(9),at,UP,nullptr,28);
    expect(bullet.groups.size()==1,"a bullet mark on one floor tile is one group");
    if(!bullet.groups.empty()) {
        const auto& g=bullet.groups[0];
        expect(g.k==1,"a bullet mark at 131 units a texel uses k = 1");
        bool floor_only=true;
        for(std::size_t v=0;v+5<=g.vertices.size();v+=5)floor_only=floor_only && g.vertices[v+1]==0;
        expect(on_surface_grid(g,131),"a bullet mark's texture coordinates are its surface's texels");
        expect(floor_only,"nothing of a floor mark lies on the wall standing beside it");
        // The hit's own texel is a hole.
        const std::int64_t hi=std::int64_t(std::floor(300/131.))-g.i0,hj=std::int64_t(std::floor(300/131.))-g.j0;
        expect(g.soot[(hj*g.nx+hi)*4]==marks::factor_byte(marks::HOLE),"the hit's own texel is a hole");
    }
    // At the wall's foot: the wall (at right angles) is not marked.
    const double foot[3]={990,0,1000};
    auto at_foot=marks::lay(s,marks::bullet(10),foot,UP,nullptr,28);
    bool floor_only=!at_foot.groups.empty();
    for(const auto& g:at_foot.groups)for(std::size_t v=0;v+5<=g.vertices.size();v+=5)floor_only=floor_only && g.vertices[v+1]==0;
    expect(floor_only,"a bullet at a wall's foot marks the floor only");
    // A laser burn across the seam of two tiles of one texture: one grid.
    const double seam[3]={2096,0,1000};
    auto burn=marks::lay(s,marks::laser(11),seam,UP,nullptr,60);
    expect(burn.groups.size()==1,"a burn across two tiles of one texture is one group (the next tile's texels continue the grid)");
    if(!burn.groups.empty()) {
        expect(on_surface_grid(burn.groups[0],131),"across the seam the burn's texels stay on the surface's texels");
    }
    // A wall's mark on the wall; a floor mark leaves it alone and vice versa.
    const float west[3]={-1,0,0};const double on_wall[3]={1000,800,1000};
    auto wall=marks::lay(s,marks::bullet(12),on_wall,west,nullptr,28);
    bool wall_only=!wall.groups.empty();
    for(const auto& g:wall.groups)for(std::size_t v=0;v+5<=g.vertices.size();v+=5)wall_only=wall_only && g.vertices[v]==1000;
    expect(wall_only,"a bullet on a wall marks the wall only");
    // The back of the wall faces away from a hit there.
    const float east[3]={1,0,0};
    expect(marks::lay(s,marks::bullet(13),on_wall,east,nullptr,28).groups.empty(),"a hit from behind a face leaves nothing on it");
    // A contact is reported where the round's box touched, off the surface:
    // straight down, the mark lies on the floor under it; on a slant, where
    // the round's path meets the floor; level into the wall, on the wall.
    {
        const double above[3]={300,227,300};
        const auto down=marks::lay(s,marks::bullet(9),above,UP,nullptr,28);
        expect(!down.groups.empty() && down.centre[0]==300 && std::fabs(down.centre[1])<1e-9 && down.centre[2]==300,
               "a contact 227 units above the floor leaves its mark on the floor under it");
        const float slant[3]={3,-4,0};      // 4 down for every 3 along x
        const auto along=marks::lay(s,marks::bullet(9),above,UP,slant,28);
        expect(!along.groups.empty() && std::fabs(along.centre[0]-(300+227*.75))<1e-6 && std::fabs(along.centre[1])<1e-9,
               "on a slant the mark lies where the round's path meets the floor");
        const float level[3]={1,0,0};       // too glancing to the floor: straight down
        const auto glancing=marks::lay(s,marks::bullet(9),above,UP,level,28);
        expect(!glancing.groups.empty() && glancing.centre[0]==300,"a path along the surface falls back to the normal");
        const double before_wall[3]={800,800,1000};
        const auto into_wall=marks::lay(s,marks::bullet(12),before_wall,west,level,28);
        expect(!into_wall.groups.empty() && into_wall.centre[0]==1000,"a contact 200 units before the wall leaves its mark on the wall");
        const double far_above[3]={300,900,300};
        expect(marks::lay(s,marks::bullet(9),far_above,UP,nullptr,28).groups.empty(),
               "a contact 900 units above the floor (beyond the 600-unit search) leaves nothing");
        // A cannon hit's spike stands where its mark lies (find_surface).
        bool same=true;double at[3];
        const struct {const double* contact;const float* normal;const float* path;} cases[]={
            {above,UP,nullptr},{above,UP,slant},{above,UP,level},{before_wall,west,level},{on_wall,west,nullptr}};
        for(const auto& c:cases) {
            const auto laid=marks::lay(s,marks::bullet(9),c.contact,c.normal,c.path,28);
            same=same && !laid.groups.empty() && marks::find_surface(s,c.contact,c.normal,c.path,at) &&
                 at[0]==laid.centre[0] && at[1]==laid.centre[1] && at[2]==laid.centre[2];
        }
        expect(same,"a spike's surface point is its mark's centre, on the floor and the wall");
        expect(!marks::find_surface(s,far_above,UP,nullptr,at),"with nothing within the search, a spike finds no surface");
        const float* none=nullptr;
        expect(!marks::find_surface(marks::Surface{},above,UP,none,at),"without a city surface, a spike finds none");
        // A sign's translucent panel takes no mark and no spike; an energy weapon's light lies on it.
        for(std::size_t k=city.mesh.face_flags.size()-2;k<city.mesh.face_flags.size();++k)city.mesh.face_flags[k]|=0x100;
        float face[3]{};
        expect(!marks::find_surface(s,before_wall,west,nullptr,at) && marks::find_surface(s,before_wall,west,nullptr,at,face) && at[0]==1000 &&
               face[0]==-1 && face[1]==0 && face[2]==0,"a translucent face is found only when its normal is asked for");
        for(auto& k:city.mesh.face_flags)k=0;
    }

    // Another texture beside: a second group.
    City two;two.texture(7,16);two.texture(8,32);
    two.quad(7,{0,0,0},{2096,0,0},{2096,0,2096},{0,0,2096},{0,4096,0,0});
    two.quad(8,{2096,0,0},{4192,0,0},{4192,0,2096},{2096,0,2096},{0,4096,0,0});
    auto both=marks::lay(two.surface(),marks::laser(14),seam,UP,nullptr,60);
    expect(both.groups.size()==2,"a burn across two textures lays two groups");
    // The second tile as a placement the scenario removes: its faces go.
    two.placed.push_back({{1,2},6,6});two.removed.insert({1,2});
    auto cut=marks::lay(two.surface(),marks::laser(14),seam,UP,nullptr,60);
    bool kept_left=!cut.groups.empty();
    for(const auto& g:cut.groups)for(std::size_t v=0;v+5<=g.vertices.size();v+=5)kept_left=kept_left && g.vertices[v]<=2096.01f;
    expect(cut.groups.size()==1 && kept_left,"a removed placement's faces are not marked");

    // k = 1, 2 and 3: mask texel centres on surface texel centres.
    for(double texel:{26.,59.,131.}) {
        City c;c.texture(9,64);c.floor(9,8,64*texel);
        const double centre[3]={4*64*texel+17,0,4*64*texel+29};
        const auto scorch=marks::lay(c.surface(),marks::scorch(21,cooling::BOMBS[0].reach,{},{}),centre,UP,nullptr,60);
        if(scorch.groups.empty()){expect(false,"a scorch is laid at "+std::to_string(texel));continue;}
        const auto& g=scorch.groups[0];
        expect(g.nx<=60 && g.ny<=60,"a scorch at "+std::to_string(int(texel))+" units a texel fits its cell ("+std::to_string(g.nx)+"x"+std::to_string(g.ny)+", k "+std::to_string(g.k)+")");
        // The mask's texel edges are multiples of k surface texels.
        expect(on_surface_grid(g,texel),"a scorch's mask texels are whole blocks of "+std::to_string(g.k)+" surface texels at "+std::to_string(int(texel)));
        std::cout<<"  scorch at "<<texel<<" units a texel: k "<<g.k<<", "<<g.nx<<"x"<<g.ny<<", "<<scorch.groups.size()<<" group(s)\n";
    }
    // The same seed gives the same bytes.
    const auto again=marks::lay(s,marks::bullet(9),at,UP,nullptr,28);
    expect(!again.groups.empty() && !bullet.groups.empty() && again.groups[0].soot==bullet.groups[0].soot && again.groups[0].ember==bullet.groups[0].ember,
           "the same seed lays the same bytes");
    // The dissolve never brings a texel back: a texel drawn at a threshold was drawn at every lower one.
    if(!bullet.groups.empty()) {
        const auto& soot=bullet.groups[0].soot;
        bool monotonic=true;unsigned before=~0u;
        for(int step=0;step<=255;++step) {
            unsigned shown=0;for(std::size_t i=3;i<soot.size();i+=4)shown+=soot[i]>step;
            monotonic=monotonic && shown<=before;before=shown;
        }
        expect(monotonic && before==0,"the dissolve only takes texels away, and takes them all");
        bool neutral_hidden=true;
        for(std::size_t i=0;i<soot.size();i+=4)if(soot[i]==128 && soot[i+3])neutral_hidden=false;
        expect(neutral_hidden,"unmarked texels are never drawn");
    }
}

// A cannon hit's mark lies under its scattered spike, or at the contact
// when nothing lies under the spike.
void scatter_checks() {
    City city;city.texture(7,16);city.floor(7,8,16*131.);   // 0 to 16,768 each way
    SurfaceMarks marks;marks.configure_headless();
    SurfaceMarks::Frame frame;frame.region=0;frame.surface=city.surface();frame.now=1000;
    std::vector<MarkHit> hits(2);
    for(auto& h:hits){h.kind=marks::BULLET;h.normal[1]=1;h.position[1]=200;}
    hits[0].position[0]=3000;hits[0].position[2]=3000;hits[0].scatter[0]=-800;hits[0].serial=1;
    hits[1].position[0]=3000;hits[1].position[2]=16500;hits[1].scatter[2]=900;hits[1].serial=2;   // off the far edge
    marks.update(frame,hits,2);
    const auto list=marks.list();
    expect(list.size()==2,"both scattered rounds leave a mark");
    for(const auto& m:list) {
        if(m.serial==1)expect(m.centre[0]==2200 && m.centre[2]==3000 && std::fabs(m.centre[1])<1e-9,"a mark lies on the surface under its scattered spike");
        if(m.serial==2)expect(m.centre[2]==16500 && std::fabs(m.centre[1])<1e-9,"with nothing under its spike, the mark lies at the contact");
    }
}

void mark_checks() {
    City city;city.texture(7,16);city.floor(7,8,16*131.);
    SurfaceMarks marks;marks.configure_headless();
    SurfaceMarks::Frame frame;frame.region=0;frame.surface=city.surface();
    std::vector<MarkHit> hits;std::uint32_t serial=0;
    auto hit=[&](std::uint8_t kind,double x,double z,std::uint8_t type=0) {
        MarkHit h;h.kind=kind;h.type=type;h.position[0]=x;h.position[1]=0;h.position[2]=z;
        h.normal[1]=1;h.serial=++serial;hits.push_back(h);
    };
    auto step=[&](double now){frame.now=now;marks.update(frame,hits,serial);hits.clear();};
    // A burst into one hole deepens it.
    for(int k=0;k<5;++k)hit(marks::BULLET,3000+k*10,3000);
    step(1000);
    auto list=marks.list();
    expect(list.size()==1 && list[0].hits==5,"five rounds into one hole make one mark of five hits");
    // A laser stream merges; a hit beyond its reach is a burn of its own.
    for(int k=0;k<6;++k)hit(marks::LASER,6000+k*150,6000);
    hit(marks::LASER,6000,8500);
    step(1100);
    unsigned burns=0,stream=0;
    for(const auto& m:marks.list())if(m.kind==marks::LASER){++burns;stream=std::max(stream,m.hits);}
    expect(burns==2 && stream==6,"a stream of six laser hits is one burn; a hit beyond its reach is another");
    // The ring: 100 more bullets push out the oldest, which dissolve quickly.
    for(int k=0;k<100;++k)hit(marks::BULLET,500+(k%10)*1200,500+(k/10)*1200);
    step(1200);
    unsigned kept=0,pushed=0;
    for(const auto& m:marks.list())if(m.kind==marks::BULLET)(m.pushed?pushed:kept)+=1;
    expect(kept==96 && pushed==5,"the bullet ring keeps 96 marks and pushes out the oldest ("+std::to_string(kept)+" kept, "+std::to_string(pushed)+" pushed)");
    step(1200+marks::PUSHED_MS+1);
    kept=0;for(const auto& m:marks.list())kept+=m.kind==marks::BULLET;
    expect(kept==96,"pushed-out marks are gone after their quick dissolve");
    // A scorch takes its blast's patches and fires, and a ground fire's char.
    hit(marks::SCORCH,8000,8000,11);
    step(2000);
    std::vector<RemasterEffects::CharNote> notes(2);
    notes[0]={{8010,0,8005},{0,1,0},0,777u,0,true};
    notes[1]={{8000+3000,0,8000+500},{0,1,0},300,0,0,false};
    marks.notes(frame,notes);
    const SurfaceMarks::View* scorch=nullptr;
    const auto after=marks.list();
    for(const auto& m:after)if(m.kind==marks::SCORCH)scorch=&m;
    expect(scorch && scorch->aligned && scorch->ground_fires==1,"a scorch takes its blast's layout and a ground fire's char");
    if(scorch) {
        std::vector<marks::Spot> patches,fires;marks::scorch_layout(cooling::BOMBS[0],777u,patches,fires);
        // Up: the plane's axes are z then x, so the blast 10 units along x and
        // 5 along z puts each patch at (its x + 5, its y + 10) in the mark's plane.
        bool same=scorch->pattern->patches.size()==patches.size();
        for(std::size_t i=0;same && i<patches.size();++i)
            same=std::fabs(scorch->pattern->patches[i].x-(patches[i].x+5))<1e-3 && std::fabs(scorch->pattern->patches[i].y-(patches[i].y+10))<1e-3;
        expect(same,"the scorch's patches lie where the blast's glowed");
    }
    // Missile scorches keep a ring of their own, eight, so a salvo never
    // pushes out a bomb's scorch; they never merge, and one with no reach
    // (no explosion to size it from) is not laid.
    for(int k=0;k<9;++k){hit(marks::MISSILE,3500+k*1200,12000,1);hits.back().reach=2787.f;}
    hit(marks::MISSILE,8000,15000,1);
    step(2100);
    unsigned missiles=0,missiles_pushed=0,scorches=0;float missile_reach=0;
    for(const auto& m:marks.list()) {
        if(m.kind==marks::MISSILE){(m.pushed?missiles_pushed:missiles)+=1;missile_reach=float(m.pattern->reach);}
        if(m.kind==marks::SCORCH && !m.pushed)++scorches;
    }
    expect(missiles==8 && missiles_pushed==1 && scorches==1,"the missile ring keeps 8 scorches without pushing out a bomb's ("+std::to_string(missiles)+" kept, "
           +std::to_string(missiles_pushed)+" pushed, "+std::to_string(scorches)+" bomb scorch)");
    expect(missile_reach==2787.f,"a missile's scorch reaches as far as its hit says");
    expect(marks::KEEP_MS[marks::MISSILE]==120000. && marks::EMBER_MS[marks::MISSILE]==.8*1900.,
           "a missile's scorch stays 120 s and its embers last 0.8 of its explosion's 1,900 ms glow");
    // Kept time, then the dissolve.
    step(2000+marks::KEEP_MS[marks::BULLET]+marks::DISSOLVE_MS+1);
    unsigned bullets=0;for(const auto& m:marks.list())bullets+=m.kind==marks::BULLET;
    expect(bullets==0,"bullet marks are gone after 45 s and their dissolve");
    // A new mission (the serial starts again) clears every mark.
    serial=0;hit(marks::BULLET,1000,1000);
    step(2000+marks::KEEP_MS[marks::BULLET]+marks::DISSOLVE_MS+2);
    list=marks.list();
    expect(list.size()==1 && list[0].serial==1,"a new mission clears the marks");
    // The clock going back (a rewind) clears them too.
    step(10);
    expect(marks.list().empty(),"the clock going back clears the marks");
    // A contact on nothing leaves no mark.
    hit(marks::BULLET,-50000,-50000);step(20);
    expect(marks.list().empty(),"a contact far from any face leaves no mark");
}

void timing() {
    // The heaviest mark to lay: a BMB-1000 scorch on the finest texels, over many faces.
    City city;city.texture(9,64);city.floor(9,24,64*26.);
    const double centre[3]={12*64*26.+100,0,12*64*26.+300};
    auto pattern=marks::scorch(31,cooling::BOMBS[1].reach,{},{});
    std::vector<marks::Spot> patches,fires;marks::scorch_layout(cooling::BOMBS[1],31,patches,fires);
    pattern=marks::scorch(31,cooling::BOMBS[1].reach,patches,fires);
    const auto start=std::chrono::steady_clock::now();
    const auto laid=marks::lay(city.surface(),pattern,centre,UP,nullptr,60);
    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    std::cout<<"  laying a BMB-1000 scorch over "<<laid.faces<<" faces at 26 units a texel: "<<ms<<" ms, "
             <<laid.groups.size()<<" group(s)\n";
    expect(!laid.groups.empty(),"the heaviest scorch is laid");
}
} // namespace

int main(int argc,char** argv) {
    for(int i=1;i<argc;++i) {
        const std::string a=argv[i];
        if(a=="--golden" && i+1<argc){if(golden(argv[++i]))return 1;}
        else {std::cerr<<"usage: woj-surface-marks-check [--golden FILE]\n";return 2;}
    }
    layout_checks();
    scatter_checks();
    mark_checks();
    timing();
    std::cout<<(checks-failures)<<" of "<<checks<<" surface marks checks passed\n";
    return failures?1:0;
}
