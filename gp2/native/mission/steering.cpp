#include "steering.hpp"
#include "collision.hpp"
#include "flight.hpp"
#include "player_view.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace woj::mission {
SteeringTables load_steering_tables(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);
    char magic[8];
    if (!in.read(magic,sizeof magic) || std::string(magic,8)!=std::string("WOJSTR1\0",8))
        throw std::runtime_error("Invalid steering tables in " + path.u8string());
    SteeringTables t;
    t.roads=RoadMap::load(path.parent_path()/"road-map.bin");
    for (auto* table : {&t.quarter_sine,&t.octant_atan}) for (auto& x : *table) {
        unsigned char b[2];
        if (!in.read(reinterpret_cast<char*>(b),2)) throw std::runtime_error("Truncated steering tables");
        x=static_cast<std::int16_t>(b[0]+256*b[1]);
    }
    for (auto& seed : t.sqrt_seed) {
        unsigned char b[4];
        if (!in.read(reinterpret_cast<char*>(b),4)) throw std::runtime_error("Truncated steering square-root table");
        seed=std::uint32_t(b[0]) | std::uint32_t(b[1])<<8 | std::uint32_t(b[2])<<16 | std::uint32_t(b[3])<<24;
    }
    if (in.peek()!=std::char_traits<char>::eof() || t.quarter_sine.back()!=4096 || t.octant_atan.back()!=512)
        throw std::runtime_error("Malformed steering tables");
    std::ifstream roads(path.parent_path()/"road-models.bin",std::ios::binary);
    if (roads) {
        if (!roads.read(magic,8) || std::string(magic,8)!=std::string("WOJROD1\0",8))
            throw std::runtime_error("Invalid road model table");
        auto word=[&]() {
            unsigned char bytes[4];
            if (!roads.read(reinterpret_cast<char*>(bytes),4)) throw std::runtime_error("Truncated road model");
            return static_cast<int>((unsigned(bytes[3])<<24)|(unsigned(bytes[2])<<16)|(unsigned(bytes[1])<<8)|bytes[0]);
        };
        while (roads.peek()!=std::char_traits<char>::eof()) {
            const int model=word(), clearance=word();
            t.road_clearance.emplace(model,clearance);
        }
    }
    std::ifstream gait(path.parent_path()/"raptor-gait.bin",std::ios::binary);
    if(gait) {
        if(!gait.read(magic,8) || (std::string(magic,8)!=std::string("WOJRAP1\0",8) && std::string(magic,8)!=std::string("WOJRAP2\0",8)))
            throw std::runtime_error("Invalid original Raptor gait data");
        for(auto& track:t.raptor_gait.roots) for(auto& frame:track) for(auto& n:frame) {
            unsigned char bytes[2];
            if(!gait.read(reinterpret_cast<char*>(bytes),2)) throw std::runtime_error("Truncated Raptor root positions");
            n=std::int16_t(bytes[0]|unsigned(bytes[1])<<8);
        }
        t.raptor_gait.loaded=true;
        if(magic[6]=='2') {
            for(auto& clip:t.raptor_gait.limbs) for(auto& track:clip) for(auto& frame:track) for(auto& n:frame) {
                unsigned char b[2];
                if(!gait.read(reinterpret_cast<char*>(b),2)) throw std::runtime_error("Truncated Raptor limb positions");
                n=std::int16_t(b[0]|unsigned(b[1])<<8);
            }
            t.raptor_gait.limbs_loaded=true;
        }
    }
    std::ifstream mounts(path.parent_path()/"gun-mounts.bin",std::ios::binary);
    if (mounts) {
        if (!mounts.read(magic,8) || (std::string(magic,8)!=std::string("WOJMNT2\0",8) && std::string(magic,8)!=std::string("WOJMNT3\0",8)))
            throw std::runtime_error("Invalid gun mount table");
        auto number=[&](unsigned width) {
            unsigned value=0;
            for(unsigned i=0;i<width;++i) {
                int c=mounts.get();
                if (c==EOF) throw std::runtime_error("Truncated gun mount table");
                value|=unsigned(c)<<(8*i);
            }
            return value;
        };
        while (mounts.peek()!=EOF) {
            const int model=int(number(4)), slot=int(number(4));
            if (slot<0 || slot>=(magic[6]=='3'?15:12)) throw std::runtime_error("Invalid gun mount slot");
            SteeringTables::Mount mount;
            mount.local_x=std::int32_t(number(4));
            for(auto& v:mount.position) v=std::int32_t(number(4));
            for(auto& v:mount.orientation) v=std::int16_t(number(2));
            if(magic[6]=='3')mount.rotating_parent=number(4);
            t.mounts.emplace(std::make_pair(model,slot),mount);
        }
    }
    return t;
}
unsigned SteeringTables::root(unsigned value) const {
    if (!value) return 0;
    unsigned scaled=value,shift=0;
    while (!(scaled&0xc0000000u)) {scaled<<=2;++shift;}
    unsigned estimate=sqrt_seed[((scaled>>23)+1)>>1];
    if (shift) estimate=(estimate+(1u<<(shift-1)))>>shift;
    return std::min(65535u,(estimate+value/estimate)>>1);
}
int SteeringTables::sine(int angle) const {
    const unsigned a=(static_cast<unsigned>(angle)&65535)>>4;
    unsigned i=a&1023;
    if (a&1024) i=1024-i;
    return a&2048 ? -4*quarter_sine[i] : 4*quarter_sine[i];
}
int SteeringTables::cosine(int angle) const {return sine(angle+16384);}
SteeringTables::Polar SteeringTables::polar(int forward,int right) const {
    const int f=std::abs(forward),r=std::abs(right);
    const int large=std::max(f,r),small=std::min(f,r);
    if (!large) return {};
    const unsigned index=(small & 0x7fe00000) ? small/(large>>10) : (small*1024u)/large;
    int a=octant_atan.at(index);
    if (r>=f) a=1024-a;
    if (forward<0) a=2048-a;
    if (right<0) a=-a;
    a=static_cast<std::int16_t>(a*16);
    const int denom=std::abs(r<f?cosine(a):sine(a));
    return {a,int((std::int64_t(large)*16384)/denom)};
}
namespace steering {
namespace {
int q14(int a,int b) {return int((std::int64_t(a)*b)>>14);}
int wrapped(int a) {return static_cast<std::int16_t>(a);}
Vector forward(const SteeringTables& t,int yaw,int pitch) {
    int c=t.cosine(pitch);
    return {q14(c,t.sine(yaw)),-t.sine(pitch),q14(c,t.cosine(yaw))};
}
Matrix yaw_matrix(const SteeringTables& t,int yaw) {
    auto s=std::int16_t(t.sine(yaw)), c=std::int16_t(t.cosine(yaw));
    return {c,0,std::int16_t(-s),0,16384,0,s,0,c};
}
}
Matrix heading_matrix(const SteeringTables& t,int yaw) {return yaw_matrix(t,yaw);}
int distance(const Vector& v) {
    int x=std::abs(v[0]),y=std::abs(v[1]),z=std::abs(v[2]),low=std::min({x,y,z});
    return x+y+z-low+(low>>2);
}
bool View::drawable_visible(Vector center,int radius) const {
    // GP3DGR 800dd2a8 rejects distant drawables before the GTE narrows
    // coordinates to signed 16-bit values. The centre test includes the
    // boundary; a drawable outside must overlap it strictly.
    constexpr int extent=111793;
    const auto distance=std::max(std::abs(std::int64_t(center[0])-eye[0]),
                                 std::abs(std::int64_t(center[2])-eye[2]));
    if(distance>extent && distance>=extent+std::int64_t(radius))return false;
    return classify(center,radius,int(std::int64_t(radius)*0x2d41>>14))==0;
}
int View::classify(Vector center,int radius,int transverse_radius) const {
    // GP3DGR 800dcfe8 takes the MAC results before the GTE's 16-bit saturation.
    Vector delta{}, projected{};
    for (int i=0;i<3;++i) delta[i]=static_cast<std::int16_t>((center[i]-eye[i])>>4);
    for (int row=0;row<3;++row) {
        std::int64_t dot=0;
        for (int i=0;i<3;++i) dot+=projection[3*row+i]*delta[i];
        projected[row]=static_cast<int>(dot>>12)*16;
    }
    const int depth=(std::int64_t(radius)*depth_scale)>>14;
    const int side=transverse_radius*2;
    const auto [x,y,z]=projected;
    if (z < -depth || x-side>z || -x-side>z || y-side>z || -y-side>z) return 1;
    if (z<=depth+far_depth) return 0;
    return z<depth+extended_depth-0x1574a ? 2 : 1;
}
void advance_position(Vector& position,Vector& fraction,const Vector& velocity,int ticks) {
    for (int i=0;i<3;++i) {
        auto delta=std::int64_t(velocity[i])*ticks+fraction[i];
        position[i]+=int(delta>>8);
        fraction[i]=unsigned(delta)&255;
    }
}
Matrix transport(const SteeringTables& t,Motion& m,Target order,int level) {
    int yaw=order.yaw,pitch=order.pitch,speed=order.speed,flags=order.flags;
    if (order.mode==6 && (m.obstacles&1)) {
        auto horizontal=t.polar(m.velocity[2],m.velocity[0]);
        auto vertical=t.polar(horizontal.radius,-m.velocity[1]);
        if (!(m.obstacles&0x40)) {
            if ((m.obstacles&6)==4) pitch=std::max(-0x3000,vertical.angle-0x2000);
        } else {
            pitch=vertical.angle-0x2000;
            if (pitch>0) pitch-=0x2000;
        }
        if (m.obstacles&0x80) {
            pitch=vertical.angle+0x2000;
            if (pitch<0) pitch+=0x2000;
        }
        if (m.obstacles&0x100) yaw=horizontal.angle-0x2000;
        if (m.obstacles&0x200) yaw=horizontal.angle+0x2000;
    }
    const auto axis=forward(t,yaw,pitch);
    if (!m.mass) m.mass=1;
    int penalty=16384;
    if (order.mode!=6 && order.mode!=7) {
        const unsigned angle=std::abs(yaw-m.yaw);
        penalty=speed ? int(((unsigned(speed)*(65536u-angle)>>16)<<14)/unsigned(speed)) : 0;
    }
    for (int i=0;i<3;++i) {
        int force=q14(axis[i],speed) - m.velocity[i]*m.drag + m.avoidance_force[i];
        force=q14(q14(force,static_cast<std::int16_t>(penalty)),16384/m.mass);
        m.velocity[i]+=force*m.interval/1000;
        m.impulse[i]>>=1;
        if (order.mode==6) m.avoidance_force[i]=0;
    }
    m.top_speed=std::max(m.top_speed,distance(m.velocity));
    if ((flags&0x40000) && level==19) speed=0;
    int error=wrapped((speed ? t.polar(m.velocity[2],m.velocity[0]).angle : yaw)-m.yaw);
    m.bank=std::clamp(m.bank+(error>0 ? 1 : -1),-10,10);
    int turn=m.period*m.yaw_rate/10*m.bank;
    if (std::abs(error)<m.yaw_rate*4) turn/=4;
    if (std::abs(error)<m.yaw_rate/4) turn=error;
    if (flags&0x80000) turn=0;
    if (flags&0x100000) turn=128;
    if (flags&0x200000) turn=-128;
    if (flags&0x40000) turn/=2;
    m.yaw=wrapped(flags&0x20000 ? flags : m.yaw+turn);
    return yaw_matrix(t,m.yaw);
}
void trailer(const SteeringTables& t,Motion& m,Target order) {
    const auto axis=forward(t,order.yaw,order.pitch);
    if (!m.mass) m.mass=1;
    bool accelerating=m.maximum<=order.speed && distance(m.velocity)<m.maximum;
    if (!accelerating && !m.maximum) m.maximum=1;
    for(int i=0;i<3;++i) {
        const int demand=q14(axis[i],order.speed);
        if (accelerating) {
            m.acceleration[i]+=q14(demand,16384/m.mass)*m.interval/10;
            m.velocity[i]+=m.acceleration[i]/100;
            m.acceleration[i]%=100;
        } else {
            m.velocity[i]=std::int32_t(unsigned(order.speed)*unsigned(demand))/m.maximum;
        }
    }
}
} // namespace steering
} // namespace woj::mission

namespace woj::mission::steering {
namespace {
unsigned norm_shift(Vector& v) {
    unsigned bits=unsigned(std::abs(v[0])) | unsigned(std::abs(v[1])) | unsigned(std::abs(v[2]));
    unsigned shift=0;
    while(bits>32767){bits>>=1;++shift;}
    for(int& n:v)n>>=shift;
    return shift;
}
unsigned sum_squares(Vector v) {
    return unsigned(v[0])*v[0]+unsigned(v[1])*v[1]+unsigned(v[2])*v[2];
}
Vector normalized_impl(const SteeringTables& t,Vector v) {
    norm_shift(v);
    int n=t.root(sum_squares(v));
    if (!n) return v;
    if (n>32767) {for(int& x:v)x>>=1;n>>=1;}
    for(int& x:v)x=wrapped(x*16384/n);
    return v;
}
int random15(unsigned& seed) {
    seed=seed*12345u+1;
    return int(seed&32767);
}
int clock_product(int a,int b) {return std::int32_t(unsigned(a)*unsigned(b));}
Matrix rotate_pairs(const SteeringTables& t,Matrix m,int angle,int pivot,int other,bool columns,bool negate) {
    const int c=t.cosine(angle),s=(negate?-1:1)*t.sine(angle);
    for(int i=0;i<3;++i) {
        int x=columns?3*i+pivot:3*pivot+i, y=columns?3*i+other:3*other+i;
        const int a=m[x],b=m[y];
        m[x]=std::int16_t((a*c-b*s)>>14); m[y]=std::int16_t((a*s+b*c)>>14);
    }
    return m;
}
Matrix roll_matrix(const SteeringTables& t,int angle) {
    auto c=std::int16_t(t.cosine(angle)),s=std::int16_t(t.sine(angle));
    return {c,s,0,std::int16_t(-s),c,0,0,0,16384};
}
Matrix roll_pitch_yaw(const SteeringTables& t,int bank,int pitch,int yaw) {
    auto m=rotate_pairs(t,roll_matrix(t,bank),pitch,1,2,true,false);
    return rotate_pairs(t,m,yaw,0,2,true,true);
}
int turn_mode(Motion& m,int yaw,unsigned& seed) {
    if(m.obstacles&1) return 0;
    const int error=wrapped(yaw-m.yaw);
    if(m.turn_limit<std::abs(m.turn_ticks)) {
        if(m.turn_ticks<=0 && error<0)return 2;
        if(m.turn_ticks>0 && error>0)return 3;
        m.turn_ticks=0;
        if(!m.yaw_rate)m.yaw_rate=1;
        m.turn_limit=((random15(seed)&1023)+1024)*(65536/m.yaw_rate)/1024;
    } else {
        if(error>m.bank_rate)m.turn_ticks+=m.period;
        if(error < -m.bank_rate)m.turn_ticks-=m.period;
    }
    return 0;
}
}
Matrix euler(const SteeringTables& t,int roll,int pitch,int yaw) {
    return roll_pitch_yaw(t,roll,pitch,yaw);
}
// GP3DGR 800e47d8 scales each camera-matrix column, with the PAL signed bias.
// 800da950 then transposes that result and shifts Q14 to the Q12 used by culling.
View projected_view(Vector eye,const Matrix& camera,Vector scales,int far,int extended) {
    View view;
    view.eye=eye;
    view.nose={camera[2],camera[5],camera[8]};
    view.depth_scale=scales[2];
    view.far_depth=int((std::int64_t(far)*scales[2])>>14);
    view.extended_depth=extended;
    for (int row=0;row<3;++row) for (int col=0;col<3;++col) {
        const int value=camera[3*col+row];
        const int product=value*scales[row];
        const int bias=(value^scales[row])<0 ? -8192 : 8192;
        view.projection[3*row+col]=static_cast<std::int16_t>((product+bias)>>14)>>2;
    }
    return view;
}
View urban_view(const SteeringTables& t,const Flight& flight,bool external,int shake_yaw,int shake_pitch,int horizontal,int vertical) {
    constexpr double angle_scale=65536.0/6.2831853071795864769;
    auto raw=[](double value) {return static_cast<int>(std::lround(value));};
    const auto [eye,yaw,pitch,roll]=player_camera(flight,external,shake_yaw/angle_scale,-shake_pitch/angle_scale);
    const auto body=roll_pitch_yaw(t,raw(-roll*angle_scale),raw(-pitch*angle_scale),
                                   raw(yaw*angle_scale));
    Matrix camera;
    for (int i=0;i<3;++i) for(int j=0;j<3;++j) camera[3*i+j]=body[3*j+i];
    return projected_view({raw(eye.x),raw(eye.y),raw(eye.z)},camera,{horizontal,vertical,8388},110000,0);
}
Matrix body_matrix(const SteeringTables& t,int bank,int pitch,int yaw) {return roll_pitch_yaw(t,bank,pitch,yaw);}
Vector normalized(const SteeringTables& t,Vector value) { return normalized_impl(t,value); }
int next_random(unsigned& state) { return random15(state); }
int length(const SteeringTables& t,Vector v) {
    const auto shift=norm_shift(v);
    return int(t.root(sum_squares(v))<<shift);
}
// 80084084, actor-to-actor repulsion. The original target list is bounded at 20 slots.
Vector separation(const SteeringTables& t,int family,Vector position,Vector nose,int cruise,
                  const std::vector<Neighbor>& ordered) {
    Vector force{};
    int size=family==3?10:4,weight=family==3?16:1;
    for (std::size_t i=0;i<std::min<std::size_t>(20,ordered.size());++i) {
        const auto& other=ordered[i];
        if (other.self) continue;
        Vector delta;
        for (int j=0;j<3;++j) delta[j]=position[j]-other.position[j];
        int range=distance(delta);
        if (other.kind==0x8000) {size=12;weight=14;}
        if (range>=size*4000) continue;
        if (!range) {force[0]+=1000;force[2]+=1000;continue;}
        int projection=0;
        for (int j=0;j<3;++j) projection+=q14(delta[j],nose[j]);
        if (family!=3 && !other.player && projection>=0) continue;
        auto direction=normalized(t,delta);
        const int gain=(cruise/2)*4000/range;
        for (int j=0;j<3;++j) force[j]+=weight*q14(direction[j],gain);
    }
    return force;
}
Target point_target(const SteeringTables& t,Motion& m,Vector delta,unsigned& seed,bool course_tested) {
    Target out;
    if (m.family==3 || m.family==4) {
        const auto h=t.polar(delta[2],delta[0]);
        out.yaw=h.angle;out.pitch=t.polar(h.radius,-delta[1]).angle;
        out.speed=std::abs(m.cruise);
        if (m.family==4) {
            const int range=distance(delta);
            if (range<200)out.speed=0;
            else if(range<m.maximum*10) {
                if (!m.maximum)m.maximum=1;
                out.speed=std::max(m.maximum>>2,int((unsigned(range)*out.speed)/unsigned(m.maximum*10)));
            }
        }
    } else {
        auto direction=normalized(t,delta);
        int request=m.cruise;
        const int magnitude=request?std::abs(request):1500;
        for(int i=0;i<3;++i) direction[i]=q14(direction[i],magnitude*m.mass)-m.velocity[i];
        auto h=t.polar(direction[2],direction[0]);
        out.yaw=h.angle;out.pitch=t.polar(h.radius,-direction[1]).angle;
        if(!m.mass)m.mass=1;
        out.speed=request<=0?request:length(t,direction)/m.mass;
        if(request<=0)m.cruise=0;
    }
    if (course_tested && (m.obstacles&31))out.mode=6;
    else if(m.family!=3 && m.family!=4)out.mode=turn_mode(m,out.yaw,seed);
    return out;
}
Matrix aircraft(const SteeringTables& t,Motion& m,Target o,unsigned& seed,bool space) {
    int yaw=o.yaw,pitch=o.pitch,speed=o.speed;
    const int mode=o.mode,ob=m.obstacles;
    const bool forward_speed=speed>0;
    speed=std::abs(speed);
    if(mode==6) {
        const int error=wrapped(pitch-m.pitch);
        if(ob&1) {
            if(ob&64)pitch=m.pitch-m.period*m.pitch_rate;
            if(ob&128)pitch=m.pitch+m.period*m.pitch_rate;
        }else if((error < -2000 && (ob&2)) || (error>2000 && (ob&4)))pitch=m.pitch;
    }
    int max_pitch=m.period*m.pitch_rate;
    if(forward_speed) m.pitch=wrapped(m.pitch+std::clamp(wrapped(pitch-m.pitch),-max_pitch,max_pitch));
    else {
        if(m.pitch>0)m.pitch=wrapped(m.pitch-max_pitch/2);
        if(m.pitch<0)m.pitch=wrapped(m.pitch+max_pitch/2);
    }
    int error=wrapped(yaw-m.yaw),desired_bank=0,step=0;
    bool urgent=false;
    if(mode!=4) {
        int rate=m.yaw_rate;
        if(std::abs(error)<rate*4) desired_bank=-error*(8192/(rate*4));
        else desired_bank=error>0?-8192:8192;
        if(mode==2)desired_bank=-8192;
        if(mode==3)desired_bank=8192;
        if(mode==6) {
            if(ob&1) {
                urgent=true;
                if((ob&24)==24) {
                    desired_bank=m.bank>0?8192:-8192;
                    if(ob&256)desired_bank=8192;
                    if(ob&512)desired_bank=-8192;
                }else desired_bank=ob&8?-8192:8192;
            } else if((desired_bank<0 && (ob&16)) || (desired_bank>0 && (ob&8))) desired_bank=0;
        }
        int wanted=wrapped((wrapped(desired_bank-m.bank)/(urgent?4:8))*m.period);
        if(std::abs(wanted)>4096)wanted=wrapped((wanted/2)*m.period);
        int limit=m.period*m.bank_rate*(urgent?2:1);
        step=std::clamp(wanted,-limit,limit);
        if(forward_speed)m.bank=wrapped(m.bank+step);
        else {
            if(speed<200)step=wrapped(step*speed)/200;
            m.bank=std::clamp(wrapped(m.bank+step/2),-4096,4096);
        }
    }
    int yaw_delta=(m.period*m.yaw_rate*(forward_speed?m.bank:desired_bank))/8192;
    if(!forward_speed && speed<200)yaw_delta=yaw_delta*speed/200;
    int turn=-yaw_delta;
    if(!urgent && std::abs(error)<std::abs(yaw_delta))turn=error;
    m.yaw=wrapped(m.yaw+turn);
    Matrix pose=roll_pitch_yaw(t,m.bank,m.pitch,m.yaw);
    if(mode!=5) {
        auto travel=pose;
        if(!forward_speed){
            travel=rotate_pairs(t,pose,pitch,1,2,true,false);
            travel=rotate_pairs(t,travel,yaw,0,2,true,true);
        }
        speed=std::min(speed,60000);
        int restricted=int((unsigned(speed)*(65536-std::abs(error)))>>16);
        if(mode==6 && (ob&1024)) {
            if(!(ob&0x3e0))m.obstacles=0;
            if(m.braking_speed==-1)m.braking_speed=restricted;
            restricted=m.braking_speed/=2;
        }
        if(forward_speed)speed=restricted;
        m.random_force={};
        if(!((mode>=4 && mode<6) || mode==1 || space || m.cruise<7 || m.period!=1))
            for(auto& n:m.random_force)n=random15(seed)%(m.cruise/3)-m.cruise/6;
        if(!m.period)m.period=1;
        Vector influence{};
        for(int i=0;i<3;++i) {
            int force=q14(travel[6+i],speed)-m.drag*m.velocity[i]+m.random_force[i]+m.impulse[i]+m.avoidance_force[i];
            m.velocity[i]=std::clamp(m.velocity[i]+clock_product(m.interval/m.period,clock_product(force,m.mass))/1000,-30000,30000);
            influence[i]=m.impulse[i]+m.avoidance_force[i];
        }
        m.top_speed=std::max(m.top_speed,distance(m.velocity));
        for(int i=0;i<3;++i) {
            int sum=0;
            for(int j=0;j<3;++j)sum+=q14(influence[j],pose[3*i+j]);
            m.acceleration[i]=(m.acceleration[i]*8+sum)/9;
        }
        const auto bearing=t.polar(m.acceleration[2],m.acceleration[0]);
        const int elevation=std::min(16384,wrapped(t.polar(bearing.radius,-m.acceleration[1]).angle+16384))/2;
        const int tilt=std::min(8096,length(t,m.acceleration))*elevation/8096;
        pose=rotate_pairs(t,pose,bearing.angle,0,2,false,false);
        pose=rotate_pairs(t,pose,tilt,1,2,false,true);
        pose=rotate_pairs(t,pose,-bearing.angle,0,2,false,false);
        if(mode==6)m.avoidance_force={};
    }
    if(!m.period)m.period=1;
    auto previous=m.impulse;
    for(int i=0;i<3;++i)m.impulse[i]=previous[(i+1)%3]*2/(3*m.period);
    return pose;
}

void start_crash(Crash& c,int role,int type,int now,bool space,Vector angles,unsigned& seed,bool force_effects) {
    c={};c.active=true;c.gravity=role==15 && !space;
    c.previous_field=c.last_spin=now;c.angles=angles;
    if (type==233 || type==234 || type==235) {
        c.rates={1,0,0};
    } else if (role==15) {
        c.rates[0]=(next_random(seed)%16000-8000)/1024;
        c.rates[1]=(next_random(seed)-16384)/1024;
        c.rates[2]=(next_random(seed)%120000-60000)/1024;
    } else {
        c.rates[0]=(next_random(seed)%3000)/1024;
        c.rates[1]=(next_random(seed)%8000-4000)/1024;
        c.rates[2]=(next_random(seed)%4000-2000)/1024;
    }
    c.smoke_mode=force_effects || next_random(seed)%1000<=500;
    if (!c.smoke_mode) c.next_puff=now+next_random(seed)%500;
}
void step_crash(const SteeringTables& t,Crash& c,int now,bool drawable,Vector& velocity,Matrix& orientation) {
    if (drawable) {
        const int delta=now-c.last_spin;
        for (int j=0;j<3;++j) c.angles[j]=std::int16_t(c.angles[j]+c.rates[j]*delta);
        c.last_spin=now;
        orientation=euler(t,c.angles[2],c.angles[0],c.angles[1]);
        if (c.gravity) {
            velocity[1]-=(14*(now-c.previous_field))>>2;
            if (velocity[1]<-5000) {velocity[1]=-5000;c.gravity=false;}
        }
    }
    c.previous_field=now;
}
void brake_disabled(Vector& velocity,const Vector& drift) {
    // MAING 80075c50 brakes in the moving reference frame in space.
    for (int i=0;i<3;++i) velocity[i]=drift[i]+(velocity[i]-drift[i])/2;
}
} // namespace woj::mission::steering

namespace woj::mission::steering {
void Actor::configure(const std::vector<std::uint8_t>& profile,int placement_type,int heading,int flags,int mode) {
    auto word=[&](int offset) {
        auto p=profile.data()+offset;
        return std::int32_t(std::uint32_t(p[0])|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24);
    };
    if(profile.size()<104) throw std::runtime_error("Truncated PAL movement profile");
    type=placement_type; placed_flags=flags; departure=mode & 7; parked=(flags & 1)!=0;
    landing_spacing=word(88);
    spawn_yaw=wrapped(heading);
    profile_flags=unsigned(word(0));
    for (int i=0;i<10;++i) weapons[i]=unsigned(word(24+4*i));
    motion.family=(profile_flags&12)==4 ? 3 : 1;
    // The resident table assigns these original placement types to the
    // independently propelled/attachable cargo controller (MAING 80070d50).
    for (int special:{108,171,198,237,163,190,121,238,263,249})
        if(type==special)motion.family=4;
    motion.mass=word(64);motion.drag=word(68);
    motion.cruise=motion.maximum=motion.requested=word(72);
    motion.yaw_rate=word(76);motion.pitch_rate=word(80);motion.bank_rate=word(84);
    motion.turn_limit=200;motion.period=1;motion.interval=50;
    motion.yaw=spawn_yaw;
    initial=motion;
}
}

namespace woj::mission::steering {
namespace {
void path_step(Vector& point,const SteeringTables& t,int step,int yaw,int pitch,int vertical_pitch) {
    int flat=q14(step,t.cosine(pitch));
    point[0]+=q14(flat,t.sine(yaw));
    point[1]+=q14(step,-t.sine(vertical_pitch));
    point[2]+=q14(flat,t.cosine(yaw));
}
Paths predict_paths(const SteeringTables& t,Motion& m,Vector position,int speed) {
    Paths samples{};
    for(auto& path:samples)path[0]=position;
    const int rate=(speed*50)>>8;
    if(m.family==3) {
        const int step=(((16384/rate)/5)*speed*25)>>7;
        auto horizontal=t.polar(m.velocity[2],m.velocity[0]);
        const int yaw=horizontal.angle,pitch=t.polar(horizontal.radius,-m.velocity[1]).angle;
        for(int i=0;i<5;++i)for(int j=0;j<5;++j) {
            auto& p=samples[j][i];
            if(i)p=samples[j][i-1];
            const int y=yaw+(j==1?-8192:j==2?8192:0);
            const int v=pitch+(j==3?-16384:j==4?16384:0);
            path_step(p,t,step,y,pitch,v);
        }
        return samples;
    }
    if(!m.yaw_rate)m.yaw_rate=1;
    if(!m.pitch_rate)m.pitch_rate=1;
    int n=std::min({16384/m.yaw_rate,16384/m.pitch_rate,42598/rate})/5;
    int step=(speed*n*25)>>7;
    int turn=n*m.yaw_rate,bank_delta=n*m.bank_rate*2,pitch_delta=n*m.pitch_rate;
    for(int j=0;j<5;++j) {
        int yaw=m.yaw,bank=m.bank,pitch=m.pitch;
        Vector point=position;
        for(int i=0;i<5;++i) {
            if(j==1)bank=std::min(8192,wrapped(bank+bank_delta));
            else if(j==2)bank=std::max(-8192,wrapped(bank-bank_delta));
            else if(bank>0)bank=std::max(0,wrapped(bank-bank_delta));
            else bank=std::min(0,wrapped(bank+bank_delta));
            yaw=wrapped(yaw-turn*bank/8192);
            if(j==3)pitch=wrapped(pitch-pitch_delta);
            if(j==4)pitch=wrapped(pitch+pitch_delta);
            path_step(point,t,step,yaw,pitch,pitch);
            samples[j][i]=point;
        }
    }
    return samples;
}
unsigned path_cost(const std::array<Vector,5>& route,const std::vector<const CollisionVolume*>& volumes) {
    unsigned total=0;
    for (const auto* volume:volumes) {
        unsigned peak=0;
        for(const auto& p:route) {
            unsigned squared=0;
            bool far=false;
            for(int i=0;i<3;++i) {
                int delta=p[i]-volume->center[i];
                for(int gap:{delta-volume->half[i],-delta-volume->half[i]}) {
                    int d=gap>>4;
                    if(d>32767){far=true;break;}
                    if(d>0)squared+=unsigned(d*d);
                }
                if(far)break;
            }
            if(far)continue;
            if(!squared)return 0x80000000u;
            peak=std::max(peak,0x40000000u/squared);
        }
        total=std::min(total+peak,0x40000000u);
    }
    return total;
}
}
int avoidance(const SteeringTables& t,Motion& m,const Matrix& frame,Vector position,
              const CollisionData& city,int region,Avoidance* audit) {
    Avoidance a;
    if(m.family!=3) {
        int previous=m.probe_countdown--;
        if(!previous)m.probe_countdown=4;
        else if(m.period==1 && !(m.obstacles&1024) && (m.obstacles&31)!=31) return m.obstacles;
    }
    int speed=distance(m.velocity);
    if(!speed || m.family==4)return 0;
    speed=std::max(speed,m.top_speed/2);
    if(!(speed*50>>8))return 0;
    a.paths=predict_paths(t,m,position,speed);
    auto side=normalized(t,{frame[0],0,frame[2]});
    auto up=normalized(t,{0,frame[4],0});
    for(int i=0;i<3;++i) {
        int f=q14(frame[6+i],32768),s=q14(side[i],32768),u=q14(up[i],32768);
        int center=position[i]+f;
        a.lo[i]=std::min({position[i],center-s,center+s,center-u,center+u,center+f});
        a.hi[i]=std::max({position[i],center-s,center+s,center-u,center+u,center+f});
    }
    const auto volumes=city.candidates(region,a.lo,a.hi);
    if(volumes.empty()) {if(audit)*audit=a; return 0;}
    constexpr int blocked[]{1,8,16,2,4},course[]{32,256,512,64,128};
    int mask=1024,winner=0;
    unsigned best=0x80000000u;
    const unsigned threshold=m.family==3?16384:32768;
    for(int j=0;j<5;++j) {
        unsigned cost=path_cost(a.paths[j],volumes);a.costs[j]=cost;
        if(!(cost&0x80000000u))mask &= ~1024;
        if(cost>threshold)mask|=blocked[j];
        if(cost<best && (m.family==3 || cost<=threshold)){best=cost;winner=course[j];}
    }
    if(!(mask&1024))m.braking_speed=-1;
    if(audit)*audit=a;
    return mask|winner;
}
}

namespace woj::mission::steering {
// MAING 800815d4, case 1. Completion leaves the craft resting on the pad.
bool landing_order(const SteeringTables& t,Motion& m,Vector delta,Target& target) {
    target={};
    const int period=std::max(1,m.period), interval=std::max(1,m.interval);
    auto& ticks=m.landing_steps;auto& accel=m.landing_acceleration;
    if (!m.requested) {
        target.mode=1;
        ticks={};
        for (int i=0;i<3;++i) {
            if (m.velocity[i]) ticks[i]=delta[i]*512/(m.velocity[i]*interval)-1;
            if (ticks[i]) accel[i]=-(m.velocity[i]/ticks[i]);
            if (ticks[i]<3 || ticks[i]>=50 || std::abs(accel[i])<3) {
                ticks[i]=std::max(1,20/period);
                accel[i]=0;
                m.velocity[i]=delta[i]/ticks[i];
            }
            m.velocity[i]+=accel[i];
        }
        m.requested=1;
        return false;
    }
    target.mode=5;
    if (m.requested>0) {
        ++m.requested;
        int stopped=0;
        for(int i=0;i<3;++i) {
            if (ticks[i]<m.requested) {m.velocity[i]=0;++stopped;}
            else m.velocity[i]+=accel[i];
        }
        if (stopped==3) {m.requested=-1;target.yaw=m.yaw;}
        else target.yaw=t.polar(delta[2]-m.velocity[2],delta[0]-m.velocity[0]).angle;
        return false;
    }
    const int approach=std::max(1,40/period), total=50/period;
    if (m.requested==-1) {
        auto displacement=delta;
        displacement[1]-=13000;
        for(int i=0;i<3;++i) m.velocity[i]=(displacement[i]/approach)*(256/interval);
    }
    if (m.requested==-approach) {
        auto displacement=delta;
        displacement[1]=-2000;
        const int descent=std::max(1,total-approach);
        for(int i=0;i<3;++i) m.velocity[i]=(displacement[i]/descent)*(256/interval);
    }
    if (m.requested<=-approach) {target.yaw=m.yaw;m.pitch=0;}
    if (--m.requested>=-total) return false;
    m.velocity={};m.pitch=m.bank=0;target.yaw=m.yaw;
    return true;
}
// MAING 800815d4, takeoff cases 2 through 5.
bool departure_order(Motion& m,int& state,Target& target,unsigned& seed) {
    if(state<2 || state>5)return false;
    target={};
    m.avoidance_force={};
    if(m.requested==0){m.pitch=0;m.bank=0;}
    target.mode=state==5?7:1;
    const int period=m.period;
    bool finished=false;
    if(state==2) {
        m.requested-=period;
        if(m.requested< -35) {
            finished=true;m.pitch=m.bank=0;m.yaw=wrapped(m.yaw-32768);
        }else if(m.requested< -20) {
            m.pitch=wrapped(m.pitch-period*546);m.bank=wrapped(m.bank+period*2184);
            target.speed=m.maximum;target.mode=4;
        }else if(m.requested< -5) {
            m.pitch=wrapped(m.pitch-period*1092);
            m.avoidance_force[1]=m.maximum/2+(m.maximum/2)*(m.requested+5)/15;
            target.mode=4;
        }else {
            m.pitch=wrapped(m.pitch-period*1638);m.avoidance_force[1]=m.maximum;
        }
    }else if(state==3) {
        if(!m.requested)m.requested=-(random15(seed)%8);
        m.requested-=period;
        if(m.requested> -16)m.avoidance_force[1]=m.maximum;
        else if(m.requested> -26)m.avoidance_force[1]=m.maximum+(m.requested+15)*(m.maximum/5);
        else if(m.requested> -36) {
            target.speed=m.maximum;m.avoidance_force[1]=-(m.requested+25)*(m.maximum/10)-m.maximum;
        } else finished=true;
    }else if(state==4) {
        if(unsigned(m.requested)<unsigned(m.maximum/3)) {
            m.requested+=100*period;m.avoidance_force[1]=m.requested;
        } else {
            m.requested+=200*period;target.speed=m.requested;
            if(unsigned(m.requested)<unsigned(m.maximum)/2)m.avoidance_force[1]=m.requested;
            else finished=true;
        }
    }else {
        if(unsigned(m.requested)<unsigned(m.maximum)/2) {
            m.requested+=100*period;m.avoidance_force[1]=m.maximum/2;
        }else finished=true;
    }
    if(state!=3 || (m.requested<=-26&&m.requested>-36)) {target.yaw=m.yaw;target.pitch=m.pitch;}
    if(finished)state=0;
    return true;
}
}

namespace woj::mission::steering {
OrbitalView orbital_view(const Matrix& camera,Vector eye) {
    OrbitalView view;
    view.eye=eye;
    for (int i=0;i<9;++i)
        view.projection[i]=std::int16_t(i/3==1?(camera[i]*11874)>>16:camera[i]>>2);
    return view;
}

int OrbitalView::transverse(int radius) {
    // GP3DSP 800c8bf4 uses the orbital coefficient when it constructs the actor.
    return int(std::int64_t(radius)*0x2d3e>>14);
}
int OrbitalView::classify(Vector p,int radius,int& visible_depth) const {
    int shift=4, extent=0;
    for (int i=0;i<3;++i) {
        p[i]-=eye[i];
        extent=std::max(extent,std::abs(p[i]));
    }
    for (;extent>0x7fee0;extent>>=1) ++shift;
    Vector camera{};
    for (int row=0;row<3;++row) {
        std::int64_t dot=0;
        for (int i=0;i<3;++i) dot+=projection[3*row+i]*(p[i]>>shift);
        camera[row]=int(dot>>12)*(1<<shift);
    }
    const int side=2*transverse(radius);
    const int margin=int(std::int64_t(radius)*depth_scale>>14);
    if (camera[2]<-margin || camera[2]>far_depth+margin || std::abs(camera[0])-side>camera[2] ||
        std::abs(camera[1])-side>camera[2]) return 0;
    visible_depth=camera[2]?camera[2]:1;
    return camera[2]<=margin+200000?1:2;
}

void run_clock(Actor& actor,int now,const std::function<void(int)>& callback,const OrbitalTiming* orbit,
               const std::function<void(int)>& advance) {
    auto& m=actor.motion;
    while (actor.next_callback<=now) {
        const int when=actor.next_callback;
        if(advance)advance(when-actor.last_clock);
        else advance_position(actor.position,actor.fraction,m.velocity,when-actor.last_clock);
        actor.last_clock=when;
        if (orbit) {
            Vector delta;
            for (int i=0;i<3;++i) delta[i]=orbit->player[i]-actor.position[i];
            // MAING800725ac consumes the drawable's retained visibility bit.
            // Scenario samples it once per simulation field, before AI moves.
            const bool near=distance(delta)<=300000;
            m.period=near?(actor.visible?1:3):(actor.visible || m.family==3?3:6);
            m.interval=m.period*100;
        } else {
            m.period=actor.visible || actor.state==8 ? 1 : 5;
            m.interval=m.period*50;
        }
        callback(when);
        int delay=m.interval;
        if (orbit) {
            const int depth=std::abs(actor.visible_depth);
            delay*=depth>8000000?6:std::max(1,depth*6/8000000)*(depth>4000000?2:1);
        }
        actor.next_callback+=delay;
    }
    if(advance)advance(now-actor.last_clock);
    else advance_position(actor.position,actor.fraction,m.velocity,now-actor.last_clock);
    actor.last_clock=now;
}
bool can_attach(int trailer_type,int parent_type) {
    // MAING 8007d1a8 maps the compact level profile indices through 80040740..80040850.
    switch (trailer_type) {
    case 163: case 190: case 121: case 249: break;
    default: return false;
    }
    switch (parent_type) {
    case 162: case 163: case 190: case 121: case 249: case 247: case 189: return true;
    default: return false;
    }
}

void tow(Actor& actor,const Vector& parent_position,const Matrix& parent_orientation,
         int parent_type,unsigned& seed) {
    int gap=actor.type==249?11500:25000;
    switch (parent_type) {
    case 163: case 190: case 121: gap=25000; break;
    case 249: gap=11500; break;
    case 247: gap=2942; break;
    }
    actor.orientation=parent_orientation;
    auto& velocity=actor.motion.velocity;
    for (int axis=0;axis<3;++axis) {
        int offset=(-gap*parent_orientation[6+axis])>>14;
        velocity[axis]=parent_position[axis]+offset-actor.position[axis];
    }
    if (parent_type==247) velocity[1]-=1963;
    velocity[1]+=next_random(seed)%100-50;
    velocity[0]+=next_random(seed)%50-25;
    velocity[2]+=next_random(seed)%50-25;
}

void fly_toward(Actor& actor,const SteeringTables& t,Vector destination,bool landing,
                const CollisionData* city,int region,unsigned& seed,const Vector* orbital_drift) {
    auto& m=actor.motion;
    if (actor.settled) return;
    if(actor.parked) {
        m.requested=0;actor.parked=false;
        actor.state=m.family==3?5:actor.departure==1?4:actor.departure==2?3:actor.departure==3?2:0;
    } else if(!actor.state && landing)actor.state=7;
    Vector delta{};
    for(int i=0;i<3;++i)delta[i]=destination[i]-actor.position[i];
    if(actor.state==7||actor.state==8) {
        if (actor.state==7) m.requested=0;
        delta[1]+=15000;
        if(distance(delta)<15000)actor.state=8;
    }
    if (orbital_drift) {
        for (int axis=0;axis<3;++axis) m.velocity[axis]-=(*orbital_drift)[axis];
    }
    Target command;
    if (actor.state==8) {
        if (landing_order(t,m,delta,command)) {actor.settled=true;actor.parked=true;actor.state=0;}
    } else if(!departure_order(m,actor.state,command,seed)) {
        if (city && !orbital_drift) m.obstacles=actor.probe_solids?avoidance(t,m,actor.orientation,actor.position,*city,region):0;
        // 80080ce0 bypasses the entire urban course probe in GP3DSP.
        command=point_target(t,m,delta,seed,orbital_drift==nullptr);
    }
    if(m.family==1) actor.orientation=aircraft(t,m,command,seed,orbital_drift!=nullptr);
    else if(m.family==3) {
        if (orbital_drift) command.speed*=2;
        actor.orientation=transport(t,m,command,0);
    } else trailer(t,m,command);
    if (orbital_drift) {
        for (int axis=0;axis<3;++axis) m.velocity[axis]+=(*orbital_drift)[axis];
    }
}
}

namespace woj::mission::steering {
// SCES-01625 80021084 and 80021990, also used to orient the scripted camera.
Matrix direction_basis(const SteeringTables& t,Vector v) {
    v=steering::normalized(t,v);
    const auto h=int(t.root(unsigned(v[0]*v[0]+v[2]*v[2])));
    if(!h) {
        const auto vertical=std::int16_t(v[1]>0?16384:-16384);
        return {16384,0,0,0,0,std::int16_t(-vertical),0,vertical,0};
    }
    const int x=v[0]*16384/h,z=v[2]*16384/h;
    return {std::int16_t(z),0,std::int16_t(-x),std::int16_t((-v[1]*x)>>14),std::int16_t(h),
            std::int16_t((-v[1]*z)>>14),std::int16_t(v[0]),std::int16_t(v[1]),std::int16_t(v[2])};
}
}
