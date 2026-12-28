#include "flight_geometry.hpp"
#include "effect_visibility.hpp"
#include "player_view.hpp"
#include "urban_sight.hpp"
#include "projectile_epp.hpp"
#include "projectile_bomb_visual.hpp"
#include "missile_trail.hpp"
#include "projectile_visual.hpp"
#include "restored_effects.hpp"

namespace woj::mission {
using namespace flight_math;
namespace {
constexpr double clock_hz = 1040.0;
constexpr double speed_scale = clock_hz / 256.0;
constexpr double cannon_interval = 151/clock_hz, seeker_interval = 901/clock_hz;
constexpr double seeker_lifetime = 10000/clock_hz;

void advance_epp(FlightProjectile& shot,int elapsed,const FlightWorld& world,std::vector<FlightHit>& hits,
                 std::vector<FlightImpact>& impacts,std::vector<FlightBlast>& blasts,std::vector<FlightEmission>& emissions,std::uint32_t& statistic_hits) {
    int clock=int(std::lround(shot.age*clock_hz));
    const int begin=clock,end=std::min(4000,clock+elapsed);
    if(!shot.guide_next)shot.guide_next=50;
    int contacts=0;
    while(clock<end && shot.seconds_left>0) {
        const int ticks=std::min(end,shot.guide_next)-clock;
        if(ticks>0) {
            const auto delta=scale(shot.velocity,ticks/clock_hz);
            Vec3 normal;
            double first;
            if(world.retail)first=retail_projectile_world(world,shot.position,shot.velocity,ticks,shot.wall_half,&normal);
            else {const auto c=world_crossing(shot.position,delta,world);first=c.fraction;normal=c.normal;}
            int actor=-1;
            for(const auto& target:world.targets) {
                if(!target.collidable || target.radius<=0 || std::find(shot.ignored_actors.begin(),shot.ignored_actors.end(),target.id)!=shot.ignored_actors.end())continue;
                const double fraction=world.retail
                    ?retail_projectile_actor(*world.retail,2,shot.position,shot.velocity,ticks,shot.actor_half,
                                             target.collision_class,target.position,target.velocity,target.half,shot.actor_half_y)
                    :sphere_crossing(shot.position,delta,target.position,target.radius+shot.actor_half);
                if(fraction<first){first=fraction;actor=target.id;normal={};}
            }
            if(first!=miss && contacts++<32) {
                const int consumed=std::clamp(int(std::lround(first*ticks)),0,ticks);
                shot.position=add(shot.position,scale(shot.velocity,consumed/clock_hz));clock+=consumed;
                impacts.push_back({shot.position,shot.velocity,shot.weapon,shot.type,shot.damage,actor,false,normal,false,clock,shot.launch_pose});
                if(actor>=0) {
                    ++statistic_hits;
                    hits.push_back({actor,shot.damage,shot.weapon});
                    if(shot.type==1)shot.ignored_actors.push_back(actor);
                    else shot.seconds_left=0;
                } else if((shot.type==1 || shot.type>=10) && world.math_tables) {
                    shot.surface_at=shot.position;shot.surface_normal=normal;shot.surface_clock=clock;   // presentation only
                    shot.velocity=world_vec(epp_surface_velocity(*world.math_tables,fixed(shot.velocity,1/speed_scale),
                                                                fixed(normal,16384),shot.type==1),speed_scale);
                    if(shot.type==1)shot.type=10;
                    else if(shot.type>20)shot.seconds_left=0;
                } else shot.seconds_left=0;
                continue;
            }
            if(first==miss)shot.position=add(shot.position,delta);
            clock+=ticks;
        }
        if(clock==shot.guide_next) {
            emissions.push_back({shot.position,shot.velocity,FlightWeapon::epp,shot.type,clock-end});
            if(shot.type>=10) {
                auto& e=emissions.back();
                e.surface_at=shot.surface_at;e.surface_normal=shot.surface_normal;e.flame_pair=++shot.flame_pairs;e.fx_number=shot.fx_number;
            }
            auto velocity=fixed(shot.velocity,1/speed_scale);
            if(epp_maintenance(shot.type,velocity)) {
                shot.pulse_clock=clock;   // presentation only
                blasts.push_back({shot.position,-(clock-begin),0,{}});
                impacts.push_back({shot.position,{},FlightWeapon::epp,16,600,-1,false,{},true});
            }
            shot.velocity=world_vec(velocity,speed_scale);
            shot.guide_next+=shot.type>=10?100:50;
        }
    }
    shot.age=end/clock_hz;
    if(shot.seconds_left>0) {
        shot.seconds_left=(4000-end)/clock_hz;
        if(end==4000)impacts.push_back({shot.position,shot.velocity,shot.weapon,shot.type,shot.damage,-1,true});
    }
}

// MAING 8006b73c/8006ba5c: each250-clock stage creates a new collision object,
// with permanent per-stage actor exclusions and100-unit growth on every axis.
void advance_blast(FlightBlast& blast,int ticks,const FlightWorld& world,std::vector<FlightHit>& hits,std::uint32_t& statistic_shots) {
    const auto& profile=blast.profile;
    const int lifetime=profile.period*profile.stages;
    const int end=std::min(lifetime,blast.age+ticks);
    int at=std::max(0,blast.age);
    while(at<end) {
        const int stage=at/profile.period,span=std::min(end,(stage+1)*profile.period)-at;
        // MAING6b908 counts each owned collision volume;6bc64 counts its
        // first actor contact as another shot, not as a hit.
        if(blast.statistic_stage!=stage){++statistic_shots;blast.statistic_stage=stage;blast.statistic_contact=false;}
        if(stage!=blast.stage){blast.stage=stage;blast.hit_actors.clear();}
        const int half=std::int16_t(profile.half[0]+profile.growth[0]*stage);
        const int half_y=std::int16_t(profile.half[1]+profile.growth[1]*stage);
        int first_actor=-1;double first=miss;
        auto test=[&](const FlightTarget& target) {
            if(!target.collidable || target.id<0 || target.radius<=0 || std::find(blast.hit_actors.begin(),blast.hit_actors.end(),target.id)!=blast.hit_actors.end())return;
            const auto contact=world.retail
                ?retail_projectile_actor(*world.retail,0x800000,blast.position,{},span,half,target.collision_class,
                                         target.position,target.velocity,target.half,half_y)
                :sphere_crossing(blast.position,{},target.position,target.radius+half);
            if(contact==miss)return;
            if(!blast.statistic_contact){++statistic_shots;blast.statistic_contact=true;}
            if(profile.expanding()) {
                hits.push_back({target.id,profile.damage,blast.weapon,profile.damage,blast.position});blast.hit_actors.push_back(target.id);
            } else if(contact<first){first=contact;first_actor=target.id;}
        };
        for(const auto& target:world.targets)test(target);
        test(world.player_target);
        if(first_actor>=0) {
            hits.push_back({first_actor,profile.damage,blast.weapon,profile.damage,blast.position});blast.age=lifetime;return;
        }
        at+=span;
    }
    blast.age=end;
}

WeaponBasis shot_basis(const Flight& ship,const FlightWorld& world,int yaw_offset=0,int pitch_offset=0) {
    const auto nose=ship.forward();
    const Vec3 right{std::cos(ship.yaw),0,-std::sin(ship.yaw)};
    const auto upright=cross(nose,right);
    const auto side=add(scale(right,std::cos(ship.roll)),scale(upright,-std::sin(ship.roll)));
    const auto up=add(scale(right,std::sin(ship.roll)),scale(upright,std::cos(ship.roll)));
    WeaponBasis body{};
    const auto axes=std::array<Vec3,3>{side,up,nose};
    for(int row=0;row<3;++row) {
        const auto q=fixed(axes[row],16384);
        for(int col=0;col<3;++col)body[3*row+col]=std::int16_t(q[col]);
    }
    if(!world.math_tables)return body;
    const auto& tables=*world.math_tables;
    const auto vehicle=ship.inventory.vehicle;
    if(vehicle==PlayerVehicle::corsair)body=ship.corsair.basis;
    if(vehicle==PlayerVehicle::venom && ship.venom_started)body=ship.venom_basis;
    if(vehicle==PlayerVehicle::rhino)body=ship.rhino.body(tables);
    if(vehicle==PlayerVehicle::raptor)body=ship.raptor.head(tables,ship.raptor.body(tables));
    return launch_basis(tables,body,yaw_offset,pitch_offset);
}

Vec3 mount_position(const Flight& ship, Vec3 local) {
    const Vec3 nose = ship.forward();
    const Vec3 flat{std::cos(ship.yaw),0,-std::sin(ship.yaw)};
    const Vec3 upright = cross(nose,flat);
    const double c = std::cos(ship.roll), s = std::sin(ship.roll);
    return add(ship.position,
               add(scale(nose,local.z),
                   add(scale(flat,c*local.x+s*local.y),scale(upright,c*local.y-s*local.x))));
}

void guide_original(FlightProjectile& shot,const FlightWorld& world,Vec3 observer,int& last_smart_target,
                    std::vector<FlightEmission>& emissions,int elapsed) {
    const int now=int(std::lround(shot.age*clock_hz));
    if(now<shot.guide_next)return;
    shot.guide_next+=shot.guide_period;
    if(shot.phase==1) {
        if(now>int(std::lround(shot.ignition*clock_hz)))shot.phase=2;
        return;
    }
    const auto& t=*world.math_tables;
    auto target=std::find_if(world.targets.begin(),world.targets.end(),
                             [&](const FlightTarget& actor){return actor.id==shot.target_id;});
    const bool scatter=shot.type==6 || shot.type==16;
    if((scatter && target==world.targets.end()) || shot.type==9) {
        // MAING 800acd64 uses the ordered target list and a 300,000-unit distance from the viewer.
        std::size_t first=0;
        if(shot.type==9 && last_smart_target>=0) {
            auto previous=std::find_if(world.targets.begin(),world.targets.end(),
                                       [&](const FlightTarget& a){return a.id==last_smart_target;});
            if(previous!=world.targets.end())first=std::size_t(previous-world.targets.begin())+1;
        }
        for(std::size_t i=0;i<world.targets.size();++i) {
            auto candidate=world.targets.begin()+(i+first)%world.targets.size();
            if(candidate->hostile && steering::distance(fixed(sub(candidate->position,observer)))<=300000) {
                target=candidate;shot.target_id=candidate->id;
                if(shot.type==9)last_smart_target=candidate->id;
                break;
            }
        }
    }
    if(scatter || shot.type==3) {
        const int maximum=scatter?16000:8000;
        if(shot.turn_acceleration<maximum)shot.turn_acceleration+=scatter?800:400;
        if(shot.turn_rate<maximum)shot.turn_rate=shot.turn_acceleration;
    }
    if(shot.type==18)shot.launch_pose=launch_basis(t,shot.launch_pose,0,1500);
    const bool targeted=shot.type==1 || shot.type==3 || shot.type==11 || shot.type==13 || shot.type==19 || scatter;
    if(target!=world.targets.end()) {
        const auto delta=fixed(sub(target->position,shot.position));
        if(shot.type==9)shot.launch_pose=steering::direction_basis(t,delta);
        else if(targeted)steer_projectile(t,shot.launch_pose,delta,int(shot.turn_rate),
                                          scatter?((shot.launch_clock&2)?2000:-2000):0);
    }
    Vec3 direction{double(shot.launch_pose[6]),double(shot.launch_pose[7]),double(shot.launch_pose[8])};
    shot.velocity=scale(direction,shot.cruise/16384);
    if(world.space)shot.velocity=add(shot.velocity,world_vec(world.relative_motion,speed_scale));
    const auto visual=missile_visual(shot.type);
    const bool keeps_endpoint=shot.type!=3 && shot.type!=12 && shot.type!=15;
    if(missile_has_trail(shot.type) && (!world.effect_visible || world.effect_visible(shot.position,visual.model,visual.scale))) {
        // Source phase2 prepares the previous endpoint but does not submit a
        // drawable until the following maintenance callback reaches phase3.
        if(shot.phase==3)emissions.push_back({shot.position,
            world.space?world_vec(world.relative_motion,speed_scale):Vec3{},FlightWeapon::missile,
            shot.type,-elapsed,shot.trail_previous,now-int(std::lround(shot.ignition*clock_hz)),
            int(std::lround(shot.cruise/speed_scale))});
        if(keeps_endpoint)shot.trail_previous=shot.wide_trail_previous=shot.position;
    } else if(missile_has_trail(shot.type) && world.wide_visible && world.wide_visible(shot.position,visual.model,visual.scale)) {
        // Hor+ side area: the original skips this drawable and keeps its own
        // endpoint. Emit from separate presentation state instead.
        if(shot.phase==3)emissions.push_back({shot.position,
            world.space?world_vec(world.relative_motion,speed_scale):Vec3{},FlightWeapon::missile,
            shot.type,-elapsed,shot.wide_trail_previous,now-int(std::lround(shot.ignition*clock_hz)),
            int(std::lround(shot.cruise/speed_scale)),true});
        if(keeps_endpoint)shot.wide_trail_previous=shot.position;
    }
    shot.phase=3;
}

void guide_patrol_seeker(FlightProjectile& shot,const FlightWorld& world) {
    if(seeker_lifetime-shot.seconds_left<=650/clock_hz)return;
    Vec3 direction=unit(shot.velocity);
    const auto target=std::find_if(world.targets.begin(),world.targets.end(),
                                   [&](const FlightTarget& t){return t.id==shot.target_id;});
    if(target!=world.targets.end()) {
        const Vec3 desired=unit(sub(target->position,shot.position));
        const double alignment=std::clamp(dot(direction,desired),-1.0,1.0);
        const double angle=std::acos(alignment);
        const double step=2000*angle_unit*clock_hz/100*step_seconds;
        if(angle<=step)direction=desired;
        else {
            const Vec3 tangent=unit(sub(desired,scale(direction,alignment)));
            direction=unit(add(scale(direction,std::cos(step)),scale(tangent,std::sin(step))));
        }
    }
    shot.velocity=scale(direction,11000*speed_scale);
}
} // namespace

void Flight::project_targets(const FlightWorld& world) {
    // Weapon selection consumes the preceding field's camera/object state, before
    // this field's controller moves the player. Match the native scene camera.
    constexpr double shake_angle=6.283185307179586/65536;
    const auto camera=player_camera(*this,world.external_view,world.view_shake_yaw*shake_angle,-world.view_shake_pitch*shake_angle);
    const auto eye=camera.eye;
    const double cy=std::cos(camera.yaw),sy=std::sin(camera.yaw),cp=std::cos(camera.pitch),sp=std::sin(camera.pitch);
    const double cr=std::cos(camera.roll),sr=std::sin(camera.roll);
    const Vec3 right{cy*cr+sy*sp*sr,-cp*sr,-sy*cr+cy*sp*sr};
    const Vec3 up{cy*sr-sy*sp*cr,cp*cr,-sy*sr-cy*sp*cr};
    const Vec3 nose{sy*cp,sp,cy*cp};
    steering::Matrix basis{};
    const std::array<Vec3,3> axes{right,up,nose};
    for(int row=0;row<3;++row) {
        const auto q=fixed(axes[row],16384);
        for(int col=0;col<3;++col)basis[3*row+col]=std::int16_t(q[col]);
    }
    // The city HUD projects a point 60,000 units along the gyro/chassis or Raptor head.
    const auto origin=inventory.vehicle==PlayerVehicle::raptor?add(position,raptor_head_offset):position;
    const auto sight=sub(add(origin,scale(forward(),60000)),eye);
    const double sight_depth=dot(sight,nose);
    reticle_x=world.space?256:160;reticle_y=128;
    if(world.space && sight_depth>0) {
        reticle_x+=int(std::floor(425*dot(sight,right)/sight_depth));
        reticle_y-=int(std::ceil((425.*2968/4096)*dot(sight,up)/sight_depth));
    } else if(!world.space) {
        const auto& tables=world.math_tables;
        auto physical=basis;
        if(tables)physical=player_sight_basis(*this,*tables);
        else {
            const auto axis=fixed(forward(),16384);
            std::copy(axis.begin(),axis.end(),physical.begin()+6);
        }
        const bool aligned=!world.external_view && !world.view_shake_yaw && !world.view_shake_pitch;
        const auto xy=urban_sight(fixed(origin),fixed(eye),{physical[6],physical[7],physical[8]},aligned?physical:basis);
        reticle_x=xy[0];reticle_y=xy[1];
    }
    // Acquisition and scans use the gameplay view: the original 4:3 one, or the
    // displayed Hor+ view with GameplayView = auto (docs/DISPLAY.md).
    auto city=world.math_tables?steering::urban_view(*world.math_tables,*this,world.external_view,world.view_shake_yaw,
        world.view_shake_pitch,urban_horizontal_scale(world.gameplay_extent*world.gameplay_fov),
        urban_vertical_scale(world.gameplay_fov)):steering::View{};
    city.eye=fixed(eye);
    auto orbit=steering::orbital_view(basis,fixed(eye));
    widen_orbital(orbit,world.gameplay_extent,world.gameplay_fov);
    const auto& classified=world.target_visible?world.target_visible:world.effect_visible;
    target_projection_.erase(std::remove_if(target_projection_.begin(),target_projection_.end(),[&](const auto& old) {
        return std::none_of(world.targets.begin(),world.targets.end(),[&](const auto& t){return t.id==old.id && t.radius>0;});
    }),target_projection_.end());
    for(const auto& target:world.targets) {
        if(target.radius<=0)continue;
        auto entry=std::find_if(target_projection_.begin(),target_projection_.end(),[&](const auto& t){return t.id==target.id;});
        if(entry==target_projection_.end())entry=target_projection_.insert(target_projection_.begin(),TargetProjection{});
        const Vec3 delta=sub(target.position,eye);
        const double z=dot(delta,nose),x=dot(delta,right),y=dot(delta,up);
        TargetProjection out;out.id=target.id;out.excluded=target.target_excluded;
        out.classification=target.target_classification;out.hud_depth=target.target_hud_depth;
        out.depth=int(z*(world.space?1:8388./16384));
        if(z>0) {
            const double h=world.space?425:250,v=world.space?425.*2968/4096:250;
            out.x=std::clamp(int(std::floor((world.space?256:160)+x*h/z)),-1024,1023);
            out.y=std::clamp(int(std::floor(128-y*v/z)),-1024,1023);
            int depth=0;
            out.visible=world.space?orbit.classify(fixed(target.position),int(target.radius),depth)!=0:
                std::abs(delta.x)<=111793 && std::abs(delta.z)<=111793 &&
                (!world.math_tables || city.classify(fixed(target.position),int(target.radius),int(target.radius))==0);
            if(classified && target.render_model)
                out.visible=classified(target.position,target.render_model,target.render_scale) &&
                    (world.space || (std::abs(delta.x)<=111793 && std::abs(delta.z)<=111793));
        }
        *entry=out;
    }
}

FlightLaunch Flight::muzzle_now(Muzzle muzzle,const FlightWorld& world) const {
    return {WeaponEffect::bullet,0,mount_position(*this,world_vec(world.weapon_assets.muzzles[static_cast<unsigned>(muzzle)])),shot_basis(*this,world)};
}

void Flight::fire_request(const WeaponRequest& req,const FlightWorld& world) {
    const auto& assets=world.weapon_assets;
    const auto& mount=assets.muzzles[static_cast<unsigned>(req.muzzle)];
    FlightProjectile shot{FlightWeapon::cannon,mount_position(*this,world_vec(mount)),{},0,req.target};
    const auto nose=forward();
    const Vec3 right{std::cos(yaw),0,-std::sin(yaw)};
    const auto upright=cross(nose,right);
    const Vec3 side=add(scale(right,std::cos(roll)),scale(upright,-std::sin(roll)));
    const Vec3 up=add(scale(right,std::sin(roll)),scale(upright,std::cos(roll)));
    const double banked_yaw=req.yaw*angle_unit,pitched=req.pitch*angle_unit;
    Vec3 ray=add(scale(side,std::sin(banked_yaw)*std::cos(pitched)),
                 add(scale(up,-std::sin(pitched)),scale(nose,std::cos(banked_yaw)*std::cos(pitched))));
    const auto vehicle=inventory.vehicle;
    double raw_speed=0;
    shot.type=req.type;
    shot.launch_pose=shot_basis(*this,world,req.yaw,req.pitch);
    switch(req.effect) {
    case WeaponEffect::bullet:
        raw_speed=75000;
        shot.seconds_left=1000/clock_hz;
        shot.damage=vehicle==PlayerVehicle::venom?120:100;
        if(req.type==11) {
            raw_speed=25000+steering::next_random(weapon_random_)*18750/8096;
            shot.damage=200;shot.actor_half=1000;shot.seconds_left=1500/clock_hz;
            shot.position=sub(shot.position,scale(up,16384./10));
        } else if(req.type==17 || req.type==18) {
            raw_speed=300000;shot.seconds_left=250/clock_hz;
        } else if(req.type==19 || req.type==20) {
            raw_speed=50000;
        }
        if(req.type==7 || req.type==19 || req.type==20)
            shot.position=add(shot.position,scale(ray,16384./3));
        shot.velocity=scale(ray,raw_speed*speed_scale);
        if(vehicle==PlayerVehicle::corsair)shot.velocity=add(shot.velocity,velocity);
        break;
    case WeaponEffect::laser:
        shot.weapon=FlightWeapon::laser;
        shot.velocity=scale(ray,70000*speed_scale);
        shot.seconds_left=700/clock_hz;shot.damage=200;shot.wall_half=100;shot.actor_half=250;shot.actor_half_y=200;
        break;
    case WeaponEffect::missile: {
        const auto& profile=assets.missiles.at(req.type);
        shot.weapon=FlightWeapon::missile;shot.flags=profile.flags;
        shot.exhaust_salvo=req.salvo_index;shot.exhaust_colour_slot=req.burst_member;
        shot.from_corsair=vehicle==PlayerVehicle::corsair;
        shot.ignition=(profile.ignition+((profile.flags&0x200)?200*req.salvo_index:0))/clock_hz;
        shot.cruise=profile.cruise*speed_scale;shot.turn_rate=profile.turn_limit;
        shot.seconds_left=(world.space?profile.space_life:profile.urban_life)/clock_hz;
        shot.damage=profile.damage;shot.wall_half=100;
        shot.actor_half=req.type==10?1400:(profile.flags&0x400)?6000:700;
        const Vec3 inherited=add(velocity,add(scale(side,req.side_impulse*speed_scale),
                                             scale(up,req.up_impulse*speed_scale)));
        Vec3 initial=inherited,launch_ray=ray;
        if(profile.flags&4) {
            initial=add(initial,scale(ray,profile.launch_speed*speed_scale));
            launch_ray=unit(initial);
        }
        const auto target=std::find_if(world.targets.begin(),world.targets.end(),
                                     [&](const FlightTarget& t){return t.id==req.target;});
        raw_speed=length(initial)/speed_scale+profile.launch_speed;
        if((profile.flags&0x1000) && target!=world.targets.end()) {
            const auto gap=fixed(sub(target->position,shot.position));
            raw_speed=2*profile.launch_speed+(steering::distance(gap)-80000)/10;
            shot.cruise=raw_speed*speed_scale;
            launch_ray=ray;
            shot.target_id=-1;
        }
        shot.phase=(profile.flags&0x20)?3:1;
        shot.turn_acceleration=profile.turn_rate;
        shot.launch_clock=armament.clock;
        if(shot.phase==3)shot.cruise=raw_speed*speed_scale;
        shot.guide_next=shot.guide_period=profile.period;
        shot.velocity=scale(launch_ray,raw_speed*speed_scale);
        if(world.space)shot.velocity=add(shot.velocity,world_vec(world.relative_motion,speed_scale));
        break;
    }
    case WeaponEffect::epp:
        // MAING 8007fb90 deletes at creation +4000; 1217 belongs to the
        // separate swept-world query, not the projectile scheduler.
        shot.weapon=FlightWeapon::epp;shot.seconds_left=4000/clock_hz;
        shot.velocity=scale(ray,(req.type?20000:40000)*speed_scale);
        if(world.space)shot.velocity=add(shot.velocity,world_vec(world.relative_motion,speed_scale));
        shot.damage=req.type?2000:1;shot.wall_half=100;shot.fx_number=statistic_shots+1;
        break;
    case WeaponEffect::bomb:
        shot.weapon=FlightWeapon::bomb;
        if(world.math_tables)shot.launch_pose=bomb_visual_pose(*world.math_tables,req.type,shot.launch_pose,int(std::lround(yaw/angle_unit)),weapon_random_);
        // 8006a348 reschedules mine lights every 100 clocks and bomb maintenance
        // every 10000. These intervals are not projectile expiry deadlines.
        shot.seconds_left=std::numeric_limits<double>::infinity();
        shot.actor_half=req.type==10?1000:100;shot.actor_half_y=req.type==10?200:100;shot.wall_half=200;
        if(req.type==10) {
            shot.velocity=add(velocity,scale(nose,2000*speed_scale));
            shot.damage=0;
        } else {
            double drop=std::max(8192*angle_unit,-pitch);
            if(req.type==12)drop+=(steering::next_random(weapon_random_)*728/32763-364)*angle_unit;
            shot.velocity=scale({std::sin(yaw)*std::cos(drop),-std::sin(drop),std::cos(yaw)*std::cos(drop)},4000*speed_scale);
            shot.damage=req.type==11?600:200;
        }
        break;
    case WeaponEffect::wingman:case WeaponEffect::ground_team:return;
    }
    shot.trail_previous=shot.wide_trail_previous=shot.position;
    auto launch=muzzle_now(req.muzzle,world);launch.effect=req.effect;launch.type=req.type;launches.push_back(launch);
    if(req.effect==WeaponEffect::missile && launch_puff_shown(vehicle,req.effect,req.type))shot.launch_number=++launch_count_;
    projectiles.push_back(shot);
    if(req.effect!=WeaponEffect::bomb)++statistic_shots;
    if(req.primary)++primary_shots;else ++secondary_shots;
}

void Flight::weapons(const FlightInput& input, const FlightWorld& world) {
    const Vec3 nose=forward();
    acquisition.lock_age=std::min(280,acquisition.lock_age+20+int(collision_fields%5!=1));
    const int weapon_elapsed=20+int(collision_fields%5!=1);
    const bool starburst=world.space && inventory.secondary==2;
    // Corsair samples the aiming list at the same 300-clock boundary as its locks.
    if(!starburst || armament.clock+weapon_elapsed-armament.lock_last>300)
        acquisition.select(target_projection_,world.space,starburst,reticle_x,reticle_y);
    if(std::none_of(target_projection_.begin(),target_projection_.end(),
                   [&](const auto& t){return t.id==acquisition.current;}))acquisition.current=-1;
    aimed_actor=acquisition.current;
    acquisition.animate(target_projection_,world.space,20+int(collision_fields%5!=1));
    // Imported games always use the authored controller and missile profiles,
    // including a Havoc carrying only its initial seeker ammunition.
    const bool stock_havoc=inventory.vehicle==PlayerVehicle::havoc && world.weapon_assets.missiles.empty();
    if(!stock_havoc) {
        const auto* selected=acquired_projection();
        armament.update(inventory,weapon_elapsed,input.primary_fire,input.secondary_fire,input.next_weapon,aimed_actor,
                        selected?selected->classification:1,input.previous_weapon);
        for(const auto& request:armament.requests)fire_request(request,world);
        cannon_charge=inventory.slots[inventory.primary];
        seekers=inventory.secondary_amount();
    } else {
    cannon_delay_ -= step_seconds;
    seeker_delay_ -= step_seconds;
    cannon_recharge_ -= step_seconds;
    if (!input.primary_fire && cannon_recharge_ <= 0) {
        cannon_charge = std::min(99,cannon_charge+1);
        cannon_recharge_ = cannon_interval;
    }

    if (input.primary_fire && cannon_delay_ <= 0 && cannon_charge > 0) {
        projectiles.push_back({FlightWeapon::cannon,add(mount_position(*this,{196,-706,3164}),scale(nose,16384./3)),
                               scale(nose,75000*speed_scale),1000/clock_hz,-1});
        projectiles.back().type=7;
        projectiles.back().launch_pose=shot_basis(*this,world);
        --cannon_charge;
        ++primary_shots;
        ++statistic_shots;
        cannon_delay_ = cannon_interval;
    }
    // Back on Patrol's only stocked secondary is the seeker. Cycling returns
    // to this same slot. Both rails can also launch with an empty target ID.
    if (input.secondary_fire && seeker_delay_ <= 0 && seekers > 0) {
        Vec3 mount{secondary_shots%2 == 0 ? 1351.0 : -1354.0,-597,1561};
        projectiles.push_back({FlightWeapon::seeker,mount_position(*this,mount),
                               scale(nose,length(velocity)+2500*speed_scale),seeker_lifetime,aimed_actor});
        projectiles.back().type=11;
        projectiles.back().launch_pose=shot_basis(*this,world);
        --seekers;
        ++secondary_shots;
        ++statistic_shots;
        seeker_delay_ = seeker_interval;
    }
    if(!world.weapon_assets.missiles.empty()) {
        inventory.slots[inventory.primary]=cannon_charge;
        inventory.slots[2]=seekers;
        if(!seekers)inventory.select_secondary();
    }
    }
    const int elapsed=20+int((++projectile_fields_)%5!=1);
    for (auto& shot : projectiles) {
        const auto visual=missile_visual(shot.type);
        const bool contact_visible=(shot.weapon!=FlightWeapon::missile && shot.weapon!=FlightWeapon::seeker) ||
            !world.effect_visible || world.effect_visible(shot.position,visual.model,visual.scale);
        const bool contact_wide=!contact_visible && world.wide_visible &&
            world.wide_visible(shot.position,visual.model,visual.scale);
        if(shot.weapon==FlightWeapon::missile) {
            const auto halo=missile_halo(shot.type,shot.phase);const auto& b=shot.launch_pose;
            const Vec3 tail{shot.position.x+b[6]*double(halo.z)/16384,
                            shot.position.y+b[7]*double(halo.z)/16384,
                            shot.position.z+b[8]*double(halo.z)/16384};
            const bool shown=!world.effect_visible || world.effect_visible(tail,halo.model,halo.scale);
            if(halo.model && shown)++shot.exhaust_visible_updates;
            if(halo.model && (shown || (world.wide_visible && world.wide_visible(tail,halo.model,halo.scale))))
                ++shot.exhaust_display_updates;
        }
        if(shot.weapon==FlightWeapon::epp) {advance_epp(shot,elapsed,world,hits,impacts,blasts,emissions,statistic_hits);continue;}
        if(shot.weapon==FlightWeapon::seeker)guide_patrol_seeker(shot,world);
        if(shot.weapon==FlightWeapon::missile)guide_original(shot,world,position,last_smart_target_,emissions,elapsed);
        const double initial_age=shot.age;
        shot.age+=step_seconds;
        double remaining=std::min(step_seconds,shot.seconds_left),consumed=0;
        shot.seconds_left-=step_seconds;
        bool terminated=false;
        while(remaining>1e-10) {
            const Vec3 delta=scale(shot.velocity,remaining);
            const int ticks=std::max(1,int(std::lround(remaining*clock_hz)));
            const int wall_half=shot.weapon==FlightWeapon::seeker?100:shot.wall_half;
            Vec3 normal;
            double first;
            if(world.retail)first=retail_projectile_world(world,shot.position,shot.velocity,ticks,wall_half,&normal);
            else {const auto contact=world_crossing(shot.position,delta,world);first=contact.fraction;normal=contact.normal;}
            int actor_hit=-1;
            const double radius=shot.weapon==FlightWeapon::seeker?700:shot.actor_half;
            for(const FlightTarget& target:world.targets) {
                if(!target.collidable || target.radius<=0 || std::find(shot.ignored_actors.begin(),shot.ignored_actors.end(),target.id)!=shot.ignored_actors.end())continue;
                const double fraction=world.retail
                    ?retail_projectile_actor(*world.retail,2,shot.position,shot.velocity,ticks,int(radius),
                                             target.collision_class,target.position,target.velocity,target.half,shot.actor_half_y)
                    :sphere_crossing(shot.position,delta,target.position,target.radius+radius);
                if(fraction<first){first=fraction;actor_hit=target.id;normal={};}
            }
            if(first==miss) {shot.position=add(shot.position,delta);break;}
            shot.position=add(shot.position,scale(delta,first));
            consumed+=remaining*first;remaining*=1-first;
            const int age=int(std::lround((initial_age+consumed)*clock_hz));
            const int damage=shot.weapon==FlightWeapon::seeker?900:shot.damage;
            impacts.push_back({shot.position,shot.velocity,shot.weapon,shot.type,damage,actor_hit,false,normal,false,age,shot.launch_pose,contact_visible,contact_wide,shot.from_corsair});
            if(actor_hit>=0)hits.push_back({actor_hit,damage,shot.weapon});
            if(actor_hit>=0 && shot.weapon!=FlightWeapon::bomb && !(shot.weapon==FlightWeapon::missile && shot.type==17 && age<200))++statistic_hits;
            if(shot.weapon==FlightWeapon::bomb || shot.weapon==FlightWeapon::missile) {
                const auto profile=explosive_blast(shot.weapon==FlightWeapon::bomb,shot.type,actor_hit>=0,age);
                if(profile.stages)blasts.push_back({shot.position,-int(std::lround(consumed*clock_hz)),0,{},profile,shot.weapon});
            }
            if(actor_hit>=0 && shot.weapon==FlightWeapon::missile && (shot.type==10 || (shot.type==17 && age<200))) {
                shot.ignored_actors.push_back(actor_hit);
                continue;
            }
            shot.seconds_left=0;terminated=true;break;
        }
        if(shot.seconds_left<=0 && !terminated)
            impacts.push_back({shot.position,shot.velocity,shot.weapon,shot.type,shot.damage,-1,true,{},false,
                               int(std::lround(shot.age*clock_hz)),shot.launch_pose});
    }
    projectiles.erase(std::remove_if(projectiles.begin(),projectiles.end(),
                                     [](const FlightProjectile& p){ return p.seconds_left <= 0; }),
                      projectiles.end());
    for(auto& blast:blasts)advance_blast(blast,elapsed,world,hits,statistic_shots);
    blasts.erase(std::remove_if(blasts.begin(),blasts.end(),[](const auto& b){return b.age>=b.profile.period*b.profile.stages;}),blasts.end());
}

} // namespace woj::mission
