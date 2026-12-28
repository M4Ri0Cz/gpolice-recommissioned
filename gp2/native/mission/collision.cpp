#include "collision.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace woj::mission {
namespace {
using V = CollisionVector;
using Wide = std::int64_t;

int dot14(const V& a, const V& b) {
    Wide result = 0;
    for (int n=0;n<3;++n) result += (Wide(a[n])*b[n]) >> 14;
    return int(result);
}

bool overlaps(int min, int max, int center, int half) {
    // 800e36e0 also handles signed half-extents on a clipped cell edge.
    const int a = center-half, b = center+half;
    return min < std::max(a,b) && std::min(a,b) < max;
}

CollisionHit box_entry(const V& relative, const V& half, const V& velocity) {
    // 800258c0/800259b8. X, then Y, then Z wins an equal entry time.
    V entry{}, start{}, speed{};
    int axis = 0;
    for (int i=0;i<3;++i) {
        const bool mirror = velocity[i] > 0 || (!velocity[i] && relative[i] < 0);
        start[i] = (mirror ? -relative[i] : relative[i])+half[i];
        speed[i] = std::abs(velocity[i]);
        entry[i] = speed[i] && start[i] <= 0 ? -start[i]/speed[i] : -1;
        if (entry[i] > entry[axis]) axis=i;
    }
    int t = entry[axis];
    for (int i=0;i<3;++i) {
        if (i!=axis && Wide(t)*speed[i]+start[i] > 2LL*half[i]) return {};
    }
    CollisionHit hit;
    hit.tick=t; hit.kind=1;
    hit.normal[axis]=velocity[axis]>0?-16384:16384;
    return hit;
}

CollisionHit plane_entry(const CollisionData& data, const CollisionVolume& body, V relative,
                         const V& velocity, const V& half) {
    int enter = -1, leave = CollisionHit::miss;
    V normal{};
    for (int i=0;i<body.plane_count;++i) {
        const auto& plane = data.planes[body.first_plane+i];
        V support;
        for (int n=0;n<3;++n)
            support[n] = (plane.normal[n]<0 ? half[n] : -half[n])-relative[n];
        const int distance = dot14(support,plane.normal)-plane.distance;
        const int inward = -dot14(velocity,plane.normal);
        if (distance<0) {
            if (inward<0) {
                // The signed division rounds towards zero on the MIPS CPU.
                leave=std::min(leave,int((Wide(distance)+inward-1)/inward));
                if (leave<enter) return {};
            }
        } else {
            if (inward<1) return {};
            const int time=distance/inward;
            if (time>leave) return {};
            if (time>enter) { enter=time; normal=plane.normal; }
        }
    }
    return {std::max(0,enter),normal,enter<0?2:1,body.shape};
}

int read_int(std::istream& in) {
    unsigned char b[4];
    if (!in.read(reinterpret_cast<char*>(b),4)) throw std::runtime_error("Truncated collision cache");
    const auto bits=std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|
        (std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24);
    return static_cast<std::int32_t>(bits);
}
V read_vec(std::istream& in) {return {read_int(in),read_int(in),read_int(in)};}
int count(std::istream& in, int max) {
    const int n=read_int(in);
    if (n<0 || n>max) throw std::runtime_error("Invalid count in collision cache");
    return n;
}
}

CollisionVector CollisionGate::trigger_center() const {
    auto p=position;
    const int quadrant=((yaw+8192)>>14)&3;
    p[1]+=10240;
    p[quadrant&1?0:2]+=quadrant>=2?-40960:40960;
    return p;
}
CollisionVector CollisionGate::trigger_half() const {
    // 800ce638 captures the most recent quadrant from the link half of the paired record.
    const int quadrant=((destination_yaw+8192)>>14)&3;
    return quadrant&1 ? V{8192,21480,32768}:V{32768,21480,8192};
}
int CollisionData::cross_gate(int region,V position) const {
    // 80098328 prepends gates to a linked list. 80098e54 walks that list,
    // carrying the newly assigned region if another portal follows it.
    for(auto it=gates.rbegin();it!=gates.rend();++it) {
        const auto& gate=*it;
        if(gate.source!=region || !gate.open || gate.destination==region) continue;
        const int quadrant=((gate.yaw+8192)>>14)&3;
        const int axis=(quadrant&1)?0:2, across=2-axis;
        auto center=gate.position;
        center[axis]+=quadrant>=2?-229376:229376;
        center[1]+=10240;
        if (std::abs(Wide(center[axis])-position[axis])<=65536 &&
            std::abs(Wide(center[1])-position[1])<=30480 &&
            std::abs(Wide(center[across])-position[across])<=Wide(gate.width)*32768)
            region=gate.destination;
    }
    return region;
}
void CollisionData::set_gates(int source,int destination,bool open) const {
    for (auto& gate:gates)
        if (source<0 || (gate.source==source && gate.destination==destination)) gate.open=open;
}
void CollisionData::set_gate_occupancy(int source,int ordinal,bool occupied) const {
    for (auto& gate:gates)
        if (gate.source==source && gate.ordinal==ordinal) gate.occupied=occupied;
}
CollisionHit CollisionData::closed_gate(int region,V pos,V velocity,int actor_half,int ticks) const {
    CollisionHit first;
    for(const auto& gate:gates) {
        if(gate.source!=region || gate.open)continue;
        const auto center=gate.trigger_center(),half=gate.trigger_half();
        V sep{},relative{},extent{},depth{};
        for(int axis=0;axis<3;++axis) {
            sep[axis]=int(std::int32_t(std::uint32_t(center[axis])*256-std::uint32_t(pos[axis])));
            relative[axis]=-velocity[axis];
            extent[axis]=(half[axis]+actor_half)*256;
            depth[axis]=int(std::abs(Wide(sep[axis]))-extent[axis]);
        }
        if(*std::max_element(depth.begin(),depth.end())<0)continue; // initial event 8
        const int t=actor_contact_tick(sep,relative,extent,false);
        if(t>ticks || t>=first.tick)continue;
        for(int axis=0;axis<3;++axis) {
            sep[axis]+=t*relative[axis];
            depth[axis]=std::abs(sep[axis])-extent[axis];
        }
        const auto limit=*std::max_element(depth.begin(),depth.end());
        if(limit>=0)continue; // 80029cf4 only dispatches event 0x20 on actual entry
        const int axes=std::count(depth.begin(),depth.end(),limit);
        static constexpr int n[4]={0,16384,11585,9459};
        V normal{};
        for(int axis=0;axis<3;++axis) if(depth[axis]==limit)
            normal[axis]=sep[axis]<0?-n[axes]:n[axes];
        first={t,normal,1,0,center};
    }
    return first;
}
void CollisionData::restore_instances() const {
    removed_placements.clear();
    replacements.clear();
    for(auto& region:regions) for(auto& body:region) body.removed=false;
    for(auto& gate:gates) {gate.open=false;gate.occupied=false;}
    boundary_region=-1;
}
bool CollisionData::set_replacement(int region,int source,int replacement,V position) const {
    // MAING 8006c5b8 bypasses city registration for SHP 5518 and orbital scenes.
    if(region<0 || std::size_t(region)>=regions.size() || !source || source==5518 ||
       !orbital_sectors.empty())return false;
    const PlacementKey key{position[0]>>7,position[2]>>7};
    const auto previous=removed_placements.find(region);
    if(previous!=removed_placements.end() && previous->second.count(key))return false;
    if(!replacement) {
        set_removed(region,source,position,true);
        removed_placements[region].insert(key);
        return true;
    }
    // The registration and each subsequent shape lookup are separate. Some
    // scripted positions and physical placements straddle a 128-unit boundary.
    for(const auto& entry:replacement_templates) {
        const auto& v=entry.volume;
        if(entry.region!=region || entry.source!=source || v.shape!=replacement)continue;
        if((v.center[0]>>7)!=key[0] || (v.center[2]>>7)!=key[1])continue;
        replacements.emplace(std::make_pair(region,entry.index),v);
    }
    removed_placements[region].insert(key);
    return true;
}
bool CollisionData::set_removed(int region,int shape,V position,bool removed) const {
    if(region<0 || std::size_t(region)>=regions.size() || !shape) return false;
    bool found=false;
    for (auto& body:regions[region]) {
        // 800e0ce4 and 800e0d74 pack the world X/Z at seven-bit precision.
        if(body.shape && (position[0]>>7)==(body.center[0]>>7) &&
           (position[2]>>7)==(body.center[2]>>7)) {
            body.removed=removed; found=true;
        }
    }
    if (found) {
        PlacementKey key{position[0]>>7,position[2]>>7};
        if (removed) removed_placements[region].insert(key);
        else if (auto it=removed_placements.find(region);it!=removed_placements.end()) it->second.erase(key);
    }
    return found;
}

std::vector<const CollisionVolume*> CollisionData::candidates(int region, V lo, V hi) const {
    std::vector<const CollisionVolume*> result;
    const bool outside=region==INT32_MAX && !orbital_sectors.empty();
    if (!outside && (region<0 || std::size_t(region)>=regions.size()))return result;
    const auto& sector=outside?debris_volumes:regions[region];
    // GP3DGR caches 800e1888's wall records until queries switch region.
    if (boundary_region!=region) {
        for(const auto& g:gates) {
            if(g.source!=region || g.upper_wall<0)continue;
            auto& upper=regions[region][g.upper_wall];
            auto& lower=regions[region][g.upper_wall+1];
            const int y=g.raw_height();
            upper.center[1]=(g.ceiling+y+30720)>>1;
            upper.half[1]=(g.ceiling-y-30720)>>1;
            lower.center[1]=(y-139264)>>1;
            lower.half[1]=(y+118784)>>1;
        }
        boundary_region=region;
    }
    if(!sector.empty() && sector.front().cell_kind!=3) {
        // The city first scales the query to 24.8, including overflow in the
        // signed upperbound at +8388608. GP3DSP tests full world coordinates.
        for(int axis=0;axis<3;++axis) {
            lo[axis]=std::int32_t(std::uint32_t(lo[axis])*256)>>8;
            hi[axis]=std::int32_t(std::uint32_t(hi[axis])*256)>>8;
            if(hi[axis]<lo[axis])return result;
        }
    }
    for (std::size_t i=0;i<sector.size();++i) {
        const auto changed=replacements.empty()?replacements.end():replacements.find({region,int(i)});
        const auto& body=changed==replacements.end()?sector[i]:changed->second;
        if (body.removed) continue;
        if (body.cell_half && (!overlaps(lo[0],hi[0],body.cell[0],body.cell_half) ||
                               !overlaps(lo[2],hi[2],body.cell[2],body.cell_half))) continue;
        if (body.cell_kind==1 && (hi[1]<=body.cell[1] || lo[1]>=body.cell[1]+0x23d2b)) continue;
        if (body.cell_kind==2) {
            if (lo[1]<body.cell[1]) result.push_back(&body);
            continue;
        }
        bool accept=true;
        for (int i=0;i<3;++i)
            if (!overlaps(lo[i],hi[i],body.center[i],body.half[i])) {accept=false; break;}
        if (accept) result.push_back(&body);
    }
    return result;
}

CollisionHit CollisionData::sweep(int region, V start, V velocity, int ticks, V half,
                                  bool ignore_inside) const {
    if (ticks<0) return {};
    V lo, hi;
    for (int i=0;i<3;++i) {
        Wide end=Wide(start[i])+Wide(velocity[i])*ticks;
        if (i!=1 && start[i]>0 && velocity[i]>0 && end+half[i]>INT32_MAX)
            end=0x7ffffeff-half[i];
        lo[i]=int((std::min<Wide>(start[i],end)-half[i])>>8);
        hi[i]=int((std::max<Wide>(start[i],end)+half[i]+255)>>8);
    }
    CollisionHit best;
    for (const auto* candidate : candidates(region,lo,hi)) {
        const auto& body=*candidate;
        bool inside=true;
        V relative, extent;
        for (int i=0;i<3;++i) {
            relative[i]=std::int32_t(std::uint32_t(body.center[i])*256-start[i]);
            extent[i]=body.half[i]*256+half[i];
            if (std::abs(Wide(relative[i]))>=extent[i]) inside=false;
        }
        CollisionHit hit;
        if (inside) {
            hit = body.plane_count ? plane_entry(*this,body,relative,velocity,half)
                                   : CollisionHit{0,{},2,0};
            if (hit.kind==2 && ignore_inside) continue;
        } else {
            if (!velocity[0] && !velocity[1] && !velocity[2]) continue;
            hit=box_entry(relative,extent,velocity);
            if (hit.tick>=best.tick) continue;
            if (body.plane_count) {
                const auto convex=plane_entry(*this,body,relative,velocity,half);
                if (convex.tick>=best.tick) continue;
                if (convex.kind!=2 && hit.tick<=convex.tick) hit=convex;
                hit.shape=body.shape;
            }
        }
        if (hit.tick<best.tick || (inside && !body.plane_count && !ignore_inside)) {
            hit.center=body.center; best=hit;
        }
    }
    return best;
}

CollisionHit CollisionData::sight(int region, V start, V end, int& ticks) const {
    V velocity;
    unsigned magnitude=0;
    for (int i=0;i<3;++i) {
        velocity[i]=end[i]-start[i];
        magnitude|=unsigned(std::abs(velocity[i]));
        start[i]=std::int32_t(std::uint32_t(start[i])*256);
    }
    int shift=0;
    while ((magnitude>>shift)>32767) ++shift;
    for (int& component : velocity) component=((component>>shift)+32)>>6;
    ticks=(16384<<shift)-1;
    if (!velocity[0] && !velocity[1] && !velocity[2]) return {};
    return sweep(region,start,velocity,ticks,{256,256,256},true);
}
bool CollisionData::visible(int region, V start, V end) const {
    int ticks;
    return sight(region,start,end,ticks).tick==CollisionHit::miss;
}

int CollisionData::pair_mode(unsigned first,unsigned second) const {
    const Profile* a=nullptr;
    const Profile* b=nullptr;
    for(const auto& p:profiles) {
        if(p.tag==first) a=&p;
        if(p.tag==second) b=&p;
    }
    if(!a || !b || (!(a->tag & b->events) && !(b->tag & a->events))) return 0;
    return (a->tag & b->touch_mask) || (b->tag & a->touch_mask) ? 1 : 2;
}

unsigned craft_collision_class(int actor_class, unsigned flags) {
    // MAING 80070b58 and GAMEVEHS 800b6814 select 40-byte profile rows.
    static constexpr unsigned classes[4][4]={
        {0x1000,0x80,4,0x20000},{0x2000,0x100,8,0x40000},
        {0x4000,0x200,16,0x80000},{0x8000,0x400,32,0x100000}
    };
    const unsigned family=(flags>>2)&3;
    if ((actor_class==1 || actor_class==3) && family<2) return classes[family][flags&3];
    if (actor_class==4 && family>=2) return classes[family][flags&3];
    return 0;
}

int actor_contact_tick(V sep,V velocity,V half,bool touch) {
    // 80028774/800287fc and 80028878. The coarse scheduler's future
    // recheck is unnecessary for a pair already selected for this host field.
    V depth, position, speed, entry;
    int axis=0, stationary_faces=0, on_faces=0;
    bool moving=false,inside=true;
    for (int i=0;i<3;++i) {
        depth[i]=std::abs(sep[i])-half[i];
        inside=inside && depth[i]<0;
        const bool mirror=velocity[i]<0 || (!velocity[i] && sep[i]<0);
        position[i]=mirror?-sep[i]:sep[i];
        speed[i]=std::abs(velocity[i]);
        moving=moving || speed[i];
        stationary_faces+=(!speed[i] && depth[i]==0);
        on_faces+=position[i]==half[i];
    }
    if (inside) return 0;
    if (!moving) return touch && stationary_faces==1 &&
        *std::max_element(depth.begin(),depth.end())==0 ? 0 : CollisionHit::miss;
    for (int i=0;i<3;++i) {
        if (touch) {
            if ((!speed[i] && depth[i]>0) || position[i]>half[i] || on_faces>1) return CollisionHit::miss;
        } else if ((!speed[i] && depth[i]>=0) || position[i]>=half[i]) return CollisionHit::miss;
        entry[i]=speed[i]?std::max(0,-(position[i]+half[i])/speed[i]):-1;
        if (entry[i]>entry[axis]) axis=i;
    }
    const int t=entry[axis];
    for (int i=0;i<3;++i)
        if (i!=axis && Wide(t)*speed[i]+position[i]>half[i]) return CollisionHit::miss+!touch;
    if (touch && stationary_faces>1) return CollisionHit::miss;
    return t + (!touch || stationary_faces==1);
}

PlayerCollider player_collider(int model) {
    switch (model) {
    case 782: return {{200,1,200},700,10500,0,0x80000000u};
    case 3483: return {{1250,700,1250},3000,6346,100,1};
    case 953: return {{500,1000,500},700,10500,200,1};
    case 3038: case 3365: return {{500,1000,500},1000,15000,200,1};
    default: throw std::runtime_error("Unknown PAL player collision model "+std::to_string(model));
    }
}

CollisionVector impact_velocity(V velocity,V normal,int model) {
    // Havoc GAMEGYRO 8010e3e0..8010e67c. Every division truncates separately.
    const int inward=dot14(velocity,normal)-1;
    for (int i=0;i<3;++i) {
        const int projected=normal[i]*inward/16384;
        velocity[i]-=7*projected/4;
        if (model==953) velocity[i]=std::clamp(velocity[i]-2*projected,-7000,7000);
        if (model==3483) velocity[i]=std::clamp(velocity[i],-10000,10000);
    }
    return velocity;
}

CollisionData load_collision(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);
    char magic[8];
    if (!in.read(magic,8) || std::string(magic,6)!="WOJCOL" ||
        magic[6]<'1' || magic[6]>'5' || magic[7]!=0)
        throw std::runtime_error("Invalid collision data at "+path.u8string());
    CollisionData data;
    const int nr=count(in,256), np=count(in,1000000);
    data.planes.reserve(np);
    for (int i=0;i<np;++i) data.planes.push_back({read_vec(in),read_int(in)});
    data.regions.resize(nr);
    for (auto& records : data.regions) {
        const int n=count(in,1000000);
        records.reserve(n);
        for (int i=0;i<n;++i) {
            CollisionVolume b{read_int(in),read_vec(in),read_vec(in),read_int(in),read_int(in),
                              read_vec(in),read_int(in),read_int(in)};
            if (b.first_plane<0 || b.first_plane>np || b.plane_count<0 || b.plane_count>np-b.first_plane)
                throw std::runtime_error("Invalid SHP plane span in collision data");
            records.push_back(b);
        }
    }
    if(in.peek()!=std::char_traits<char>::eof()) {
        const int n=count(in,64);
        for(int i=0;i<n;++i) data.profiles.push_back({unsigned(read_int(in)),unsigned(read_int(in)),unsigned(read_int(in))});
    }
    if(in.peek()!=std::char_traits<char>::eof()) {
        const int n=count(in,4096);
        for(int i=0;i<n;++i) {
            CollisionGate gate{read_int(in),read_int(in),read_int(in),read_vec(in),
                               read_int(in),read_int(in),read_int(in),0,1};
            gate.destination_yaw=magic[6]>='2' ? read_int(in) : gate.yaw;
            if(magic[6]>='4')gate.width=read_int(in);
            if(gate.source<0 || gate.source>=nr || gate.upper_wall < -1 ||
               (gate.upper_wall>=0 && std::size_t(gate.upper_wall+1)>=data.regions[gate.source].size()))
                throw std::runtime_error("Invalid collision gate wall index");
            data.gates.push_back(gate);
        }
    }
    if(magic[6]>='3') {
        const int sectors=count(in,256);
        for(int i=0;i<sectors;++i) {
            auto pos=read_vec(in);
            data.orbital_sectors.push_back({pos[0],pos[1],pos[2],read_int(in)});
        }
        if(sectors) for(int i=0;i<3;++i) {
            const int shape=read_int(in),radius=read_int(in),n=count(in,256);
            DebrisTemplate part{shape,radius,{}};
            for(int j=0;j<n;++j)part.planes.push_back({read_vec(in),read_int(in)});
            data.debris_templates.push_back(std::move(part));
        }
        if(sectors) for(int i=0;i<64;++i) {
            auto& part=data.debris_templates[i%3];
            const int first=int(data.planes.size()),n=int(part.planes.size()),r=part.radius;
            data.debris_volumes.push_back({part.shape,{},{r,r,r},first,n,{},0,3,true});
            data.planes.insert(data.planes.end(),part.planes.begin(),part.planes.end());
        }
    }
    if(magic[6]>='5' && data.orbital_sectors.empty()) {
        const int n=count(in,100000);
        for(int i=0;i<n;++i) {
            const int region=read_int(in),index=read_int(in),source=read_int(in),shape=read_int(in),dy=read_int(in);
            if(region<0 || region>=nr || index<0 || std::size_t(index)>=data.regions[region].size())
                throw std::runtime_error("Invalid urban replacement placement");
            auto v=data.regions[region][index];
            v.shape=shape;v.center[1]+=dy;v.half=read_vec(in);
            v.first_plane=read_int(in);v.plane_count=read_int(in);
            if(v.first_plane<0 || v.first_plane>np || v.plane_count<0 || v.plane_count>np-v.first_plane)
                throw std::runtime_error("Invalid urban replacement convex planes");
            data.replacement_templates.push_back({region,index,source,v});
        }
    }
    if (in.peek()!=std::char_traits<char>::eof()) throw std::runtime_error("Unexpected collision data");
    return data;
}
} // namespace woj::mission
