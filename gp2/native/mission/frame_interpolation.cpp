#include "frame_interpolation.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace woj::mission {
namespace {
constexpr double pi=3.14159265358979323846;
constexpr double field_seconds=0.02;
using Quat=std::array<double,4>; // w, x, y, z

double lerp(double a,double b,double t) {return a+(b-a)*t;}
Vec3 lerp(Vec3 a,Vec3 b,double t) {return {lerp(a.x,b.x,t),lerp(a.y,b.y,t),lerp(a.z,b.z,t)};}
int lerp_int(int a,int b,double t) {return int(std::lround(a+(double(b)-a)*t));}
// 16-bit original angles take the short way round.
int lerp_angle16(int a,int b,double t) {return a+int(std::lround(std::int16_t(std::uint16_t(b-a))*t));}
double lerp_radians(double a,double b,double t) {return a+std::remainder(b-a,2*pi)*t;}
template<class V> double spread(const V& a,const V& b) {
    return std::max({std::abs(double(a[0])-b[0]),std::abs(double(a[1])-b[1]),std::abs(double(a[2])-b[2])});
}
double spread(Vec3 a,Vec3 b) {return std::max({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)});}
steering::Vector lerp_vector(const steering::Vector& a,const steering::Vector& b,double t) {
    return {lerp_int(a[0],b[0],t),lerp_int(a[1],b[1],t),lerp_int(a[2],b[2],t)};
}

// Quaternion of a rigid Q14 basis. Returns nothing for a scaled, sheared or
// degenerate matrix. `mirror` is set for a reflection, handled as -M.
std::optional<Quat> rotation(const std::array<double,9>& raw,bool& mirror) {
    std::array<double,9> m=raw;
    for(int r=0;r<3;++r) {
        const double length=std::sqrt(m[3*r]*m[3*r]+m[3*r+1]*m[3*r+1]+m[3*r+2]*m[3*r+2]);
        if(std::abs(length-1)>0.03)return std::nullopt;
    }
    for(int a=0;a<3;++a)for(int b=a+1;b<3;++b)
        if(std::abs(m[3*a]*m[3*b]+m[3*a+1]*m[3*b+1]+m[3*a+2]*m[3*b+2])>0.03)return std::nullopt;
    const double det=m[0]*(m[4]*m[8]-m[5]*m[7])-m[1]*(m[3]*m[8]-m[5]*m[6])+m[2]*(m[3]*m[7]-m[4]*m[6]);
    mirror=det<0;
    if(mirror)for(auto& v:m)v=-v;
    Quat q;
    const double trace=m[0]+m[4]+m[8];
    if(trace>0) {
        const double s=std::sqrt(trace+1)*2;
        q={.25*s,(m[7]-m[5])/s,(m[2]-m[6])/s,(m[3]-m[1])/s};
    } else if(m[0]>m[4] && m[0]>m[8]) {
        const double s=std::sqrt(1+m[0]-m[4]-m[8])*2;
        q={(m[7]-m[5])/s,.25*s,(m[1]+m[3])/s,(m[2]+m[6])/s};
    } else if(m[4]>m[8]) {
        const double s=std::sqrt(1+m[4]-m[0]-m[8])*2;
        q={(m[2]-m[6])/s,(m[1]+m[3])/s,.25*s,(m[5]+m[7])/s};
    } else {
        const double s=std::sqrt(1+m[8]-m[0]-m[4])*2;
        q={(m[3]-m[1])/s,(m[2]+m[6])/s,(m[5]+m[7])/s,.25*s};
    }
    const double n=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3]);
    for(auto& v:q)v/=n;
    return q;
}
std::array<double,9> matrix(const Quat& q) {
    const double w=q[0],x=q[1],y=q[2],z=q[3];
    return {1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),
            2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),
            2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)};
}
// Shortest-arc spherical blend; nothing when the turn exceeds `max_turn`.
std::optional<Quat> slerp(Quat a,Quat b,double t,double max_turn) {
    double dot=a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3];
    if(dot<0) {for(auto& v:b)v=-v;dot=-dot;}
    dot=std::min(1.0,dot);
    const double angle=std::acos(dot);
    if(2*angle>max_turn)return std::nullopt;
    Quat out;
    if(angle<1e-6) {for(int i=0;i<4;++i)out[i]=lerp(a[i],b[i],t);}
    else {
        const double s=std::sin(angle),wa=std::sin((1-t)*angle)/s,wb=std::sin(t*angle)/s;
        for(int i=0;i<4;++i)out[i]=wa*a[i]+wb*b[i];
    }
    const double n=std::sqrt(out[0]*out[0]+out[1]*out[1]+out[2]*out[2]+out[3]*out[3]);
    for(auto& v:out)v/=n;
    return out;
}
std::optional<std::array<double,9>> blend_rotation(const std::array<double,9>& a,const std::array<double,9>& b,
                                                   double t,double max_turn) {
    bool mirror_a=false,mirror_b=false;
    const auto qa=rotation(a,mirror_a),qb=rotation(b,mirror_b);
    if(!qa || !qb || mirror_a!=mirror_b)return std::nullopt;
    const auto q=slerp(*qa,*qb,t,max_turn);
    if(!q)return std::nullopt;
    auto m=matrix(*q);
    if(mirror_a)for(auto& v:m)v=-v;
    return m;
}
std::array<double,9> unit(const steering::Matrix& m) {
    std::array<double,9> out;
    for(int i=0;i<9;++i)out[i]=m[i]/16384.;
    return out;
}

// Ordered pairing for lists that only append and erase while keeping order:
// effects, fragments, projectiles and asteroids. A short look-ahead skips
// entries removed during the field.
template<class T> const T* match(const std::vector<T>& previous,std::size_t& cursor,const std::int64_t (&key)[4]) {
    for(std::size_t j=cursor;j<previous.size() && j<cursor+64;++j)
        if(std::equal(std::begin(key),std::end(key),std::begin(previous[j].key))) {cursor=j+1;return &previous[j];}
    return nullptr;
}
} // namespace

std::optional<steering::Matrix> blend_basis(const steering::Matrix& from,const steering::Matrix& to,double t,double max_turn) {
    if(from==to)return to;
    const auto m=blend_rotation(unit(from),unit(to),t,max_turn);
    if(!m)return std::nullopt;
    steering::Matrix out{};
    for(int i=0;i<9;++i)out[i]=std::int16_t(std::clamp<long>(std::lround((*m)[i]*16384),-32768,32767));
    return out;
}

void blend_angles(double from_yaw,double from_pitch,double from_roll,double& yaw,double& pitch,double& roll,double t) {
    if(from_yaw==yaw && from_pitch==pitch && from_roll==roll)return;
    auto axes=[](double y,double p,double r) {
        const auto right=view_axis_offset({},y,p,r,{1,0,0});
        const auto up=view_axis_offset({},y,p,r,{0,1,0});
        const auto nose=view_axis_offset({},y,p,r,{0,0,1});
        return std::array<double,9>{right.x,right.y,right.z,up.x,up.y,up.z,nose.x,nose.y,nose.z};
    };
    const auto m=blend_rotation(axes(from_yaw,from_pitch,from_roll),axes(yaw,pitch,roll),t,pi);
    if(!m)return;
    // The same decomposition as rotate_camera_axes (player_view.hpp).
    const Vec3 right{(*m)[0],(*m)[1],(*m)[2]},up{(*m)[3],(*m)[4],(*m)[5]},nose{(*m)[6],(*m)[7],(*m)[8]};
    yaw=std::atan2(nose.x,nose.z);
    pitch=std::atan2(nose.y,std::hypot(nose.x,nose.z));
    roll=std::atan2(-right.y,up.y);
}

FrameInterpolation::Snapshot FrameInterpolation::capture(const Session& s) {
    Snapshot out;
    out.flying=s.panel.screen==Screen::flight;
    out.shutter_view=out.flying && !s.scenario.cinematic && !s.scenario.scriptedView() && !s.panel.camera;
    out.external=s.panel.external;out.vehicle=s.flight.inventory.vehicle;
    out.shake_yaw=s.panel.camera_shake.yaw;out.shake_pitch=s.panel.camera_shake.pitch;
    out.elapsed_fields=s.panel.elapsed_fields;
    out.fields=s.fields;
    const auto& f=s.flight;
    auto& p=out.flight;
    p.position=f.position;p.yaw=f.yaw;p.pitch=f.pitch;p.roll=f.roll;
    p.corsair=f.corsair.basis;p.venom=f.venom_basis;
    p.view_mode=f.view_mode;p.flyby_eye=f.flyby_eye;
    p.camera_distance=f.camera_distance;p.camera_eased_distance=f.camera_eased_distance;
    p.camera_height=f.camera_height;p.camera_tilt=f.camera_tilt;
    p.raptor_head_offset=f.raptor_head_offset;
    const auto& r=f.raptor;
    p.raptor_heading=r.heading;p.raptor_hover_pitch=r.hover_pitch;p.raptor_hover_roll=r.hover_roll;
    p.raptor_bank=r.bank;p.raptor_aim=r.aim;p.raptor_cockpit_height=r.cockpit_height;
    p.raptor_cockpit_bank=r.cockpit_bank;p.raptor_jet_angle=r.jet_angle;
    const auto& h=f.rhino;
    p.rhino_heading=h.heading;p.rhino_surface_roll=h.surface_roll;p.rhino_body_roll=h.body_roll;
    p.rhino_air_roll=h.air_roll;p.rhino_surface_pitch=h.surface_pitch;p.rhino_body_pitch=h.body_pitch;
    p.rhino_air_pitch=h.air_pitch;
    p.reticle_x=f.reticle_x;p.reticle_y=f.reticle_y;
    p.acquisition_x=f.acquisition.x;p.acquisition_y=f.acquisition.y;
    p.targets=f.target_projection_;

    out.actors.reserve(s.scenario.actors.size());
    for(const auto& a:s.scenario.actors)
        out.actors.push_back({a.active && (!a.destroyed || a.death_until),a.model,a.position,a.yaw,
                              a.steering.orientation,a.asteroid_pose});
    out.civilians.reserve(s.scenario.civilians.slots.size());
    for(const auto& c:s.scenario.civilians.slots)
        out.civilians.push_back({c.road.active,c.model,c.road.position,c.road.yaw});
    for(const auto& shot:f.projectiles)
        out.projectiles.push_back({{shot.launch_clock,shot.type,int(shot.weapon),shot.target_id},shot.position});
    for(const auto& shot:s.scenario.rounds_)
        out.rounds.push_back({{shot.shooter,shot.type,int(shot.weapon),shot.launch_clock},shot.position});
    auto effects=[](const std::vector<MeshEffect>& list,std::vector<Effect>& into) {
        into.reserve(list.size());
        for(const auto& e:list)
            into.push_back({{std::int64_t(e.start),e.model,e.delay,e.duration},e.origin,e.basis,e.use_basis});
    };
    effects(s.panel.effects,out.effects);
    effects(s.panel.wide_effects,out.wide_effects);
    auto pieces=[](const std::vector<Fragment>& list,std::vector<Piece>& into) {
        into.reserve(list.size());
        for(const auto& e:list)into.push_back({{e.model,e.key,e.deadline,e.group},e.position,e.basis});
    };
    pieces(s.panel.fragments,out.fragments);
    pieces(s.panel.wide_fragments,out.wide_fragments);
    for(const auto& a:s.asteroids_.actors)out.asteroids.push_back({{a.id,a.model,0,0},a.position,a.basis});
    for(const auto& d:s.scene_collision_.debris)
        out.debris.push_back({d.shape,d.visible,{d.position[0],d.position[1],d.position[2]},d.matrix});
    out.dust=s.panel.space_dust;
    return out;
}

void FrameInterpolation::write(Session& s,const Snapshot& in) {
    s.panel.camera_shake.yaw=in.shake_yaw;s.panel.camera_shake.pitch=in.shake_pitch;
    auto& f=s.flight;
    const auto& p=in.flight;
    f.position=p.position;f.yaw=p.yaw;f.pitch=p.pitch;f.roll=p.roll;
    f.corsair.basis=p.corsair;f.venom_basis=p.venom;
    f.flyby_eye=p.flyby_eye;
    f.camera_distance=p.camera_distance;f.camera_eased_distance=p.camera_eased_distance;
    f.camera_height=p.camera_height;f.camera_tilt=p.camera_tilt;
    f.raptor_head_offset=p.raptor_head_offset;
    auto& r=f.raptor;
    r.heading=p.raptor_heading;r.hover_pitch=p.raptor_hover_pitch;r.hover_roll=p.raptor_hover_roll;
    r.bank=p.raptor_bank;r.aim=p.raptor_aim;r.cockpit_height=p.raptor_cockpit_height;
    r.cockpit_bank=p.raptor_cockpit_bank;r.jet_angle=p.raptor_jet_angle;
    auto& h=f.rhino;
    h.heading=p.rhino_heading;h.surface_roll=p.rhino_surface_roll;h.body_roll=p.rhino_body_roll;
    h.air_roll=p.rhino_air_roll;h.surface_pitch=p.rhino_surface_pitch;h.body_pitch=p.rhino_body_pitch;
    h.air_pitch=p.rhino_air_pitch;
    f.reticle_x=p.reticle_x;f.reticle_y=p.reticle_y;
    f.acquisition.x=p.acquisition_x;f.acquisition.y=p.acquisition_y;
    if(f.target_projection_.size()==p.targets.size())f.target_projection_=p.targets;

    auto& actors=s.scenario.actors;
    if(actors.size()==in.actors.size())for(std::size_t i=0;i<actors.size();++i) {
        auto& a=actors[i];const auto& pose=in.actors[i];
        a.position=pose.position;a.yaw=pose.yaw;a.steering.orientation=pose.orientation;
        if(a.asteroid_pose && pose.asteroid_pose)a.asteroid_pose=pose.asteroid_pose;
    }
    auto& slots=s.scenario.civilians.slots;
    if(slots.size()==in.civilians.size())for(std::size_t i=0;i<slots.size();++i) {
        slots[i].road.position=in.civilians[i].position;slots[i].road.yaw=in.civilians[i].yaw;
    }
    if(f.projectiles.size()==in.projectiles.size())
        for(std::size_t i=0;i<f.projectiles.size();++i)f.projectiles[i].position=in.projectiles[i].position;
    auto& rounds=s.scenario.rounds_;
    if(rounds.size()==in.rounds.size())for(std::size_t i=0;i<rounds.size();++i)rounds[i].position=in.rounds[i].position;
    auto effects=[](std::vector<MeshEffect>& list,const std::vector<Effect>& from) {
        if(list.size()!=from.size())return;
        for(std::size_t i=0;i<list.size();++i) {list[i].origin=from[i].origin;list[i].basis=from[i].basis;}
    };
    effects(s.panel.effects,in.effects);
    effects(s.panel.wide_effects,in.wide_effects);
    auto pieces=[](std::vector<Fragment>& list,const std::vector<Piece>& from) {
        if(list.size()!=from.size())return;
        for(std::size_t i=0;i<list.size();++i) {list[i].position=from[i].position;list[i].basis=from[i].basis;}
    };
    pieces(s.panel.fragments,in.fragments);
    pieces(s.panel.wide_fragments,in.wide_fragments);
    auto& rocks=s.asteroids_.actors;
    if(rocks.size()==in.asteroids.size())for(std::size_t i=0;i<rocks.size();++i) {
        rocks[i].position=in.asteroids[i].position;rocks[i].basis=in.asteroids[i].basis;
    }
    auto& debris=s.scene_collision_.debris;
    if(debris.size()==in.debris.size())for(std::size_t i=0;i<debris.size();++i) {
        const auto& d=in.debris[i];
        debris[i].position={d.position[0],d.position[1],d.position[2]};debris[i].matrix=d.basis;
    }
    s.panel.space_dust=in.dust;
}

bool FrameInterpolation::can_expose(const Session& s) const {
    return valid_ && previous_.shutter_view && previous_.fields+1==s.fields &&
        s.panel.screen==Screen::flight && !s.panel.frontend && !s.panel.campaign && !s.panel.camera &&
        !s.scenario.cinematic && !s.scenario.scriptedView() && s.flight.view_mode==previous_.flight.view_mode &&
        s.flight.inventory.vehicle==previous_.vehicle && s.panel.external==previous_.external &&
        spread(previous_.flight.position,s.flight.position)<=teleport &&
        (s.flight.view_mode!=5 || spread(previous_.flight.flyby_eye,s.flight.flyby_eye)<=teleport);
}

FrameInterpolation::Snapshot FrameInterpolation::blend(const Snapshot& now,const Snapshot& was,double t,bool exposure_sample) {
    Snapshot out=now;
    stats_={};stats_.alpha=t;
    const bool continuous=valid_ && now.flying && now.fields==was.fields+1 &&
        (now.elapsed_fields==was.elapsed_fields+1 || now.elapsed_fields==was.elapsed_fields);
    if(!continuous || t>=1)return out;
    stats_.blended=true;
    if(exposure_sample) {
        out.shake_yaw=lerp_int(was.shake_yaw,now.shake_yaw,t);
        out.shake_pitch=lerp_int(was.shake_pitch,now.shake_pitch,t);
    }

    // The player's craft and camera.
    auto& f=out.flight;const auto& a=was.flight;
    if(spread(a.position,f.position)<=teleport) {
        f.position=lerp(a.position,f.position,t);
        blend_angles(a.yaw,a.pitch,a.roll,f.yaw,f.pitch,f.roll,t);
        if(const auto m=blend_basis(a.corsair,f.corsair,t))f.corsair=*m;
        if(const auto m=blend_basis(a.venom,f.venom,t))f.venom=*m;
        f.raptor_head_offset=lerp(a.raptor_head_offset,f.raptor_head_offset,t);
        f.raptor_heading=lerp_angle16(a.raptor_heading,f.raptor_heading,t);
        f.raptor_hover_pitch=lerp_angle16(a.raptor_hover_pitch,f.raptor_hover_pitch,t);
        f.raptor_hover_roll=lerp_angle16(a.raptor_hover_roll,f.raptor_hover_roll,t);
        f.raptor_bank=lerp_angle16(a.raptor_bank,f.raptor_bank,t);
        f.raptor_aim=lerp_angle16(a.raptor_aim,f.raptor_aim,t);
        f.raptor_jet_angle=lerp_angle16(a.raptor_jet_angle,f.raptor_jet_angle,t);
        f.raptor_cockpit_bank=lerp_angle16(a.raptor_cockpit_bank,f.raptor_cockpit_bank,t);
        f.raptor_cockpit_height=lerp_int(a.raptor_cockpit_height,f.raptor_cockpit_height,t);
        f.rhino_heading=lerp_angle16(a.rhino_heading,f.rhino_heading,t);
        f.rhino_surface_roll=lerp_angle16(a.rhino_surface_roll,f.rhino_surface_roll,t);
        f.rhino_body_roll=lerp_angle16(a.rhino_body_roll,f.rhino_body_roll,t);
        f.rhino_air_roll=lerp_angle16(a.rhino_air_roll,f.rhino_air_roll,t);
        f.rhino_surface_pitch=lerp_angle16(a.rhino_surface_pitch,f.rhino_surface_pitch,t);
        f.rhino_body_pitch=lerp_angle16(a.rhino_body_pitch,f.rhino_body_pitch,t);
        f.rhino_air_pitch=lerp_angle16(a.rhino_air_pitch,f.rhino_air_pitch,t);
    } else ++stats_.snapped;
    // A view change snaps, as it does at the field rate.
    if(a.view_mode==f.view_mode) {
        if(spread(a.flyby_eye,f.flyby_eye)<=teleport)f.flyby_eye=lerp(a.flyby_eye,f.flyby_eye,t);
        f.camera_distance=lerp_int(a.camera_distance,f.camera_distance,t);
        f.camera_eased_distance=lerp_int(a.camera_eased_distance,f.camera_eased_distance,t);
        f.camera_height=lerp_int(a.camera_height,f.camera_height,t);
        f.camera_tilt=lerp_int(a.camera_tilt,f.camera_tilt,t);
    }
    f.reticle_x=lerp_int(a.reticle_x,f.reticle_x,t);f.reticle_y=lerp_int(a.reticle_y,f.reticle_y,t);
    f.acquisition_x=lerp_int(a.acquisition_x,f.acquisition_x,t);
    f.acquisition_y=lerp_int(a.acquisition_y,f.acquisition_y,t);
    for(auto& target:f.targets)
        for(const auto& old:a.targets)
            if(old.id==target.id) {
                if(old.visible && target.visible && std::abs(old.x-target.x)+std::abs(old.y-target.y)<160) {
                    target.x=lerp_int(old.x,target.x,t);target.y=lerp_int(old.y,target.y,t);
                }
                break;
            }

    // Mission actors share original indices between fields.
    if(was.actors.size()==out.actors.size())for(std::size_t i=0;i<out.actors.size();++i) {
        auto& pose=out.actors[i];const auto& old=was.actors[i];
        if(!pose.drawn)continue;
        if(!old.drawn || old.model!=pose.model || spread(old.position,pose.position)>teleport) {++stats_.snapped;continue;}
        pose.position=lerp(old.position,pose.position,t);
        pose.yaw=lerp_radians(old.yaw,pose.yaw,t);
        if(const auto m=blend_basis(old.orientation,pose.orientation,t))pose.orientation=*m;
        if(old.asteroid_pose && pose.asteroid_pose)
            if(const auto m=blend_basis(*old.asteroid_pose,*pose.asteroid_pose,t))pose.asteroid_pose=*m;
        ++stats_.actors;
    }
    if(was.civilians.size()==out.civilians.size())for(std::size_t i=0;i<out.civilians.size();++i) {
        auto& c=out.civilians[i];const auto& old=was.civilians[i];
        if(!c.active || !old.active || old.model!=c.model || spread(old.position,c.position)>teleport)continue;
        c.position=lerp_vector(old.position,c.position,t);
        c.yaw=lerp_angle16(old.yaw,c.yaw,t);
        ++stats_.actors;
    }

    // Shots: matched ones blend; one fired during this field is drawn back
    // along its own velocity, so it leaves the muzzle instead of appearing ahead.
    auto shots=[&](std::vector<Moving>& list,const std::vector<Moving>& old,auto velocity) {
        std::size_t cursor=0;
        for(std::size_t i=0;i<list.size();++i) {
            auto& shot=list[i];
            const auto* before=match(old,cursor,shot.key);
            if(before && spread(before->position,shot.position)<=teleport)
                shot.position=lerp(before->position,shot.position,t);
            else {
                const Vec3 v=velocity(i);
                const double back=(1-t)*field_seconds;
                shot.position={shot.position.x-v.x*back,shot.position.y-v.y*back,shot.position.z-v.z*back};
            }
            ++stats_.shots;
        }
    };
    shots(out.projectiles,was.projectiles,[&](std::size_t i){return velocities_.projectiles.at(i);});
    shots(out.rounds,was.rounds,[&](std::size_t i){return velocities_.rounds.at(i);});

    auto effects=[&](std::vector<Effect>& list,const std::vector<Effect>& old) {
        std::size_t cursor=0;
        for(auto& e:list) {
            const auto* before=match(old,cursor,e.key);
            if(!before)continue;
            if(spread(before->origin,e.origin)<=teleport)e.origin=lerp(before->origin,e.origin,t);
            if(e.use_basis && before->use_basis)
                if(const auto m=blend_basis(before->basis,e.basis,t))e.basis=*m;
            ++stats_.effects;
        }
    };
    effects(out.effects,was.effects);
    effects(out.wide_effects,was.wide_effects);
    auto pieces=[&](std::vector<Piece>& list,const std::vector<Piece>& old) {
        std::size_t cursor=0;
        for(auto& e:list) {
            const auto* before=match(old,cursor,e.key);
            if(!before || spread(before->position,e.position)>teleport)continue;
            e.position=lerp_vector(before->position,e.position,t);
            if(const auto m=blend_basis(before->basis,e.basis,t))e.basis=*m;
            ++stats_.pieces;
        }
    };
    pieces(out.fragments,was.fragments);
    pieces(out.wide_fragments,was.wide_fragments);
    pieces(out.asteroids,was.asteroids);
    if(was.debris.size()==out.debris.size())for(std::size_t i=0;i<out.debris.size();++i) {
        auto& d=out.debris[i];const auto& old=was.debris[i];
        if(!d.visible || !old.visible || d.shape!=old.shape || spread(old.position,d.position)>teleport)continue;
        d.position=lerp_vector(old.position,d.position,t);
        if(const auto m=blend_basis(old.basis,d.basis,t))d.basis=*m;
        ++stats_.pieces;
    }
    return out;
}

FrameInterpolation::Applied FrameInterpolation::apply(Session& s,double alpha,bool exposure_sample) {
    Applied guard;
    if(alpha>=1) {stats_={};return guard;}
    guard.original_=capture(s);
    velocities_.projectiles.clear();velocities_.rounds.clear();
    for(const auto& shot:s.flight.projectiles)velocities_.projectiles.push_back(shot.velocity);
    for(const auto& shot:s.scenario.rounds_)velocities_.rounds.push_back(shot.velocity);
    auto blended=blend(guard.original_,previous_,std::clamp(alpha,0.,1.),exposure_sample);
    // A shutter can open before the previous field. Keep the live lists and
    // keys while projecting their transforms through both intervals.
    if(exposure_sample && alpha<0 && stats_.blended && older_ && older_->shutter_view &&
       older_->fields+1==previous_.fields && older_->external==previous_.external && older_->vehicle==previous_.vehicle &&
       older_->flight.view_mode==previous_.flight.view_mode &&
       spread(older_->flight.position,previous_.flight.position)<=teleport) {
        blended.fields=previous_.fields;blended.elapsed_fields=previous_.elapsed_fields;
        blended=blend(blended,*older_,std::clamp(1.+alpha,0.,1.),true);
    }
    if(!stats_.blended)return guard;  // nothing to restore
    write(s,blended);
    guard.session_=&s;
    if(s.collision_.space) {
        // The dust is projected for the view actually drawn (Session::field uses the same view).
        const auto view=scene_view(s.flight,s.panel.external,s.scenario.scriptedView(),
                                   s.panel.camera_shake.yaw,s.panel.camera_shake.pitch);
        s.panel.space_dust.reproject(view.eye,view.yaw,view.pitch,view.roll);
    }
    return guard;
}

FrameInterpolation::Applied::~Applied() {
    if(session_)FrameInterpolation::write(*session_,original_);
}

FrameInterpolation::Shutter FrameInterpolation::shutter(double speed,double impact) {
    // Hovering keeps a short 4 ms shutter, so only fast traffic and quick
    // turns soften. It opens smoothly to 10 ms at the Havoc's full-thrust
    // cruise (about 45,400 units per second on Back on Patrol).
    constexpr double slow=4000,fast=45000;
    const double x=std::clamp((speed-slow)/(fast-slow),0.,1.),ramp=x*x*(3-2*x);
    Shutter out{.2+.3*ramp,.35};
    // A hit opens the shutter towards 19 ms and lets the whole shake blur,
    // the remastered form of the original game's impact feedback.
    impact=std::clamp(impact,0.,1.);
    out.fields+=(.95-out.fields)*impact;
    out.rotation+=(1-out.rotation)*impact;
    return out;
}

double FrameInterpolation::speed(const Session& s,double alpha) const {
    constexpr double fields_per_second=50;
    auto distance=[](Vec3 a,Vec3 b){return std::sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));};
    const double now=distance(previous_.flight.position,s.flight.position)*fields_per_second;
    if(!older_ || older_->fields+1!=previous_.fields || spread(older_->flight.position,previous_.flight.position)>teleport)
        return now;
    // Blend the two field speeds, so the shutter changes smoothly across a field.
    const double before=distance(older_->flight.position,previous_.flight.position)*fields_per_second;
    return before+(now-before)*std::clamp(alpha,0.,1.);
}

// The exposure is measured in simulation time. The same shutter covers the
// same motion regardless of how often the window is presented.
bool FrameInterpolation::draw(Session& s,Renderer& renderer,display::BlurMode mode,
                              double alpha,const SDL_Point* cursor) {
    if(mode==display::BlurMode::remastered && can_expose(s) && renderer.prepare_motion()) {
        const double impact=s.panel.camera_shake.blur_shock?s.panel.camera_shake.amplitude/450.:0.;
        const auto open=shutter(speed(s,alpha),impact);
        {
            const auto pose=apply(s,alpha-open.fields,true);
            renderer.set_present_lag(stats_.blended?std::clamp(1.-(alpha-open.fields),0.,2.):0.);
            renderer.record_shutter_open(s.scenario,s.flight,s.panel);
        }
        const auto pose=apply(s,alpha,true);
        renderer.set_present_lag(stats_.blended?std::clamp(1.-alpha,0.,1.):0.);
        renderer.motion_frame(s.scenario,s.flight,s.panel,float(open.rotation),cursor);
        return stats().blended;
    }
    if(alpha<1) {
        const auto pose=apply(s,alpha);
        renderer.set_present_lag(stats_.blended?std::clamp(1.-alpha,0.,1.):0.);
        renderer.frame(s.scenario,s.flight,s.panel,cursor);
        return stats().blended;
    }
    stats_={};
    renderer.set_present_lag(0);
    renderer.frame(s.scenario,s.flight,s.panel,cursor);
    return false;
}

} // namespace woj::mission
