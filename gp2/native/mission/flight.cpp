#include "flight_geometry.hpp"
#include "asteroid.hpp"
#include "collision_road.hpp"
#include "steering.hpp"

namespace woj::mission {
using namespace flight_math;
namespace {
constexpr double game_clock_per_second = 1040;
constexpr double velocity_scale = game_clock_per_second / 256.0;

int approach(int value, int target, int by) {
    return value + std::clamp(target - value, -by, by);
}

int damp(int value, int divisor) {
    value -= value / divisor;
    return std::abs(value) < divisor ? 0 : value;
}

// GP1 gunship hover-down, OEM 442ac8/442e3c and 444620/444977.
int hover_down_velocity(int previous, bool hover_up, bool thrusting) {
    if (hover_up) return previous - previous / (thrusting ? 32 : 8);
    const int damped = previous - previous / 32;
    return std::clamp(std::min(0, damped) + damped / 32 - 100, -6096, 6096);
}

int sign(double value) { return (value > 0) - (value < 0); }
double axis(double value) {
    return std::isfinite(value) ? std::clamp(value, -1.0, 1.0) : 0;
}

int held_clock(int previous, double input, int cap) {
    const int dir = sign(input);
    if (!dir || sign(previous) != dir) return dir;
    return dir * std::min(cap + 1, std::abs(previous) + 21);
}

struct Basis { Vec3 side, up, nose; };

Basis craft_basis(double yaw, double pitch, double roll) {
    const double sy = std::sin(yaw), cy = std::cos(yaw);
    const double sp = std::sin(pitch), cp = std::cos(pitch);
    const double sr = std::sin(roll), cr = std::cos(roll);
    const Vec3 nose{sy*cp, sp, cy*cp};
    const Vec3 flat_side{cy, 0, -sy};
    const Vec3 up = cross(nose, flat_side);
    return {sub(scale(flat_side, cr), scale(up, sr)),
            add(scale(up, cr), scale(flat_side, sr)), nose};
}

// The two PAL ambient profile families use the same ordering as their
// mission-ship counterparts (the next lower pair of bits in each size class).
unsigned player_contact_class(const FlightWorld& world,const PlayerCollider& body,const FlightTarget& target) {
    constexpr unsigned traffic_classes=0x18c630;
    if(world.civilian_ship_collisions && target.ambient_civilian && body.actor_class==1 &&
       (target.collision_class & traffic_classes))
        return target.collision_class>>2;
    return target.collision_class;
}

void deflect_civilian(Flight& player,const SteeringTables& tables,const FlightTarget& other,
                     CollisionVector position,CollisionVector& velocity,int elapsed) {
    auto traffic_velocity=fixed(other.velocity,1/velocity_scale);
    const auto start=fixed(other.position,256);
    CollisionVector delta;
    for(int i=0;i<3;++i)
        delta[i]=position[i]-(start[i]+traffic_velocity[i]*elapsed);
    // Already overlapping and separating: the PAL field query can report
    // this pair again before the hulls have cleared one another.
    std::int64_t outward=0;
    for(int i=0;i<3;++i)outward+=std::int64_t(delta[i])*(velocity[i]-traffic_velocity[i]);
    if(outward>0 || velocity==traffic_velocity)return;
    if(delta==CollisionVector{})
        for(int i=0;i<3;++i)delta[i]=traffic_velocity[i]-velocity[i];
    const auto direction=steering::normalized(tables,delta);
    const int speed=steering::length(tables,velocity),other_speed=steering::length(tables,traffic_velocity);
    // GP1 41831C adds each body's own speed along its outward centre line.
    for(int i=0;i<3;++i) {
        velocity[i]+=int((std::int64_t(direction[i])*speed)>>14);
        traffic_velocity[i]+=int((-std::int64_t(direction[i])*other_speed)>>14);
    }
    const int clock=player.collision_clock+elapsed;
    if(player.last_contact_clock==clock)player.contact_damage+=100;
    player.last_contact_clock=clock;
    player.civilian_contacts.push_back({other.id,elapsed,traffic_velocity});
}

void move_retail_hull(Flight& player, const FlightWorld& world) {
    const int ticks=20+int((++player.collision_fields)%5!=1);
    CollisionVector pos=fixed(player.position,256);
    CollisionVector velocity=fixed(player.velocity,1/velocity_scale);
    const auto body=player_collider(world.player_model);
    auto env_half=body.environment;
    for (int& n:env_half)n*=256;
    const double actor_half=body.actor_half;
    int elapsed=0;
    std::vector<int> contacted;
    while (elapsed<ticks) {
        int remaining=ticks-elapsed;
        auto hit=world.retail->sweep(world.region,pos,velocity,remaining,
                                    env_half,player.ignore_inside);
        const auto gate=world.retail->closed_gate(world.region,pos,velocity,body.actor_half,remaining);
        bool gate_first=gate.tick<hit.tick;
        int next=gate_first?gate.tick:hit.tick;
        const FlightTarget* other=nullptr;
        for (const auto& actor:world.targets) {
            if(!actor.collidable)continue;
            const int mode=world.retail->pair_mode(body.actor_class,player_contact_class(world,body,actor));
            if (!mode) continue;
            if (std::find(contacted.begin(),contacted.end(),actor.id)!=contacted.end()) continue;
            const auto target=fixed(actor.position,256), speed=fixed(actor.velocity,1/velocity_scale);
            const auto half=fixed(add(actor.half,{actor_half,actor_half,actor_half}),256);
            CollisionVector sep,rel;
            for (int i=0;i<3;++i) {sep[i]=target[i]+speed[i]*elapsed-pos[i]; rel[i]=speed[i]-velocity[i];}
            const int t=actor_contact_tick(sep,rel,half,mode==2);
            // Only a contact inside this step counts (1 December 2026). The
            // original scheduler (80028774/80028878) rechecks later pairs on a
            // later field; with no world hit, `next` starts at the miss
            // sentinel and a far actor on a converging course (Story 7's droid
            // 14, 231,000 units away) was otherwise contacted at once.
            if (t<next && t<=remaining) {next=t; other=&actor;gate_first=false;}
        }
        next=std::clamp(next,0,remaining);
        for (int i=0;i<3;++i) pos[i]+=velocity[i]*next;
        elapsed+=next;
        if (other) {
            contacted.push_back(other->id);
            player.contacts.push_back(other->id);
            if(player_contact_class(world,body,*other)!=other->collision_class && world.math_tables) {
                deflect_civilian(player,*world.math_tables,*other,pos,velocity,elapsed);
                continue;
            }
            if(other->id>=Asteroids::first_id && world.asteroid_contact) {
                CollisionVector center{pos[0]>>8,pos[1]>>8,pos[2]>>8};
                const int clock=player.collision_clock+elapsed;
                world.asteroid_contact(other->id,clock,center,velocity);
                if(world.player_model==953) {
                    if(player.last_contact_clock==clock)player.contact_damage+=100;
                    player.last_contact_clock=clock;
                }
            }
            // GAMEGYRO 8010f178. Flags 0x6318c exit before the impulse.
            if (world.player_model!=953 && world.math_tables &&
                !(other->collision_class&0x6318c) && (other->collision_class&0xf18c630)) {
                const auto target=fixed(other->position);
                CollisionVector away;
                for(int i=0;i<3;++i) away[i]=(pos[i]>>8)-target[i];
                const auto dir=steering::normalized(*world.math_tables,away);
                const auto source=fixed(other->velocity,1/velocity_scale);
                const int impulse=std::abs(velocity[0]/4)+std::abs(velocity[2]/4)+200;
                for(int i:{0,2}) velocity[i]=source[i]+int((std::int64_t(dir[i])*impulse)>>14);
                if (world.player_model==3483)
                    for (int& n:velocity)n=std::clamp(n,-10000,10000);
            }
        } else if(gate_first) {
            // Closed-door actor event 0x20, MAING 800ceb04. The Raptor has a
            // stronger lateral impulse. The callback touches axes on the entry face.
            const int kick=world.player_model==3483?16000:2000;
            for(int i=0;i<3;++i) {
                if(gate.normal[i]>0) velocity[i]=std::min(-kick,-velocity[i]/2);
                if(gate.normal[i]<0) velocity[i]=std::max(kick,-velocity[i]/2);
            }
        } else if (hit.tick<=remaining) {
            if (hit.kind==2) player.ignore_inside=true;
            if (world.player_model!=953 && hit.shape>=1670 && hit.shape<=1672) {
                world.retail->set_removed(world.region,hit.shape,hit.center,true);
                if (world.player_model==3038 || world.player_model==3365) velocity[1]=std::max(0,velocity[1]);
                continue;
            }
            if (world.math_tables) {
                const auto forward=fixed(player.forward(),16384);
                int projection=0;
                for (int i=0;i<3;++i) projection+=forward[i]*hit.normal[i];
                const int speed=steering::length(*world.math_tables,velocity);
                const int impact=(speed*256/body.damage_speed)*std::abs(projection>>14)/16384;
                if (impact>100) player.contact_damage+=(impact-100)*body.damage_scale/156;
            }
            const int clock=player.collision_clock+elapsed;
            const bool repeated=clock==player.last_contact_clock;
            if (world.player_model==782 && world.math_tables) {
                velocity=road_impact(*world.math_tables,velocity,hit.normal);
                int heading=std::lround(player.yaw/angle_unit);
                player.yaw=std::int16_t(road_impact_heading(*world.math_tables,heading,heading,hit.normal))*angle_unit;
                if(player.repeated_contacts>2) {
                    for(int& n:velocity)n=-(n*150/100);
                    player.contact_damage+=2;
                    player.repeated_contacts=0;
                }
                if (hit.normal[1]>0) {
                    auto shake=[&] {
                        const int first=steering::next_random(player.contact_seed)%5000;
                        return first-steering::next_random(player.contact_seed)%5000;
                    };
                    velocity={shake(),1000,shake()};
                }
            } else {
                velocity=impact_velocity(velocity,hit.normal,world.player_model);
                if (world.player_model==953) {
                    if(player.repeated_contacts>30) {velocity={};player.repeated_contacts=0;}
                    player.contact_damage+=100+(repeated?100:0);
                } else if(repeated) ++player.contact_damage;
            }
            player.repeated_contacts=repeated?player.repeated_contacts+1:0;
            player.last_contact_clock=clock;
            if (hit.tick<=0 && hit.kind!=2) {
                for (int i=0;i<3;++i) pos[i]+=velocity[i];
                ++elapsed;
            }
        }
    }
    player.collision_clock+=ticks;
    player.position=world_vec(pos,1./256);
    player.velocity=world_vec(velocity,velocity_scale);
}

void move_hull(Flight& player, const FlightWorld& world) {
    if (world.retail) {move_retail_hull(player,world);return;}
    // Normal campaign Havoc collision extents from GAMEGYRO +0x47f8.
    constexpr Vec3 clearance{1000, 1000, 1000};
    Vec3 delta = scale(player.velocity, step_seconds);
    // Each swept contact removes one component of movement, preserving the
    // remainder tangential to the surface. Three axes can meet at a corner.
    for (int i = 0; i < 3; ++i) {
        Contact hit = world_crossing(player.position, delta, world, clearance);
        for (const FlightTarget& target : world.targets) {
            if (!target.collidable || target.radius <= 0) continue;
            const Vec3 offset = sub(player.position,target.position);
            if (dot(offset,delta) >= 0) continue;
            const double time = sphere_crossing(player.position,delta,target.position,clearance.x+target.radius);
            if (time < hit.fraction) {
                const Vec3 surface = add(offset,scale(delta,time));
                hit = {time, unit(surface)};
            }
        }
        if (hit.fraction == miss) {
            player.position = add(player.position,delta);
            return;
        }
        player.position = add(add(player.position,scale(delta,hit.fraction)),scale(hit.normal,0.05));
        delta = scale(sub(delta,scale(hit.normal,dot(delta,hit.normal))),1.0-hit.fraction);
        player.velocity = sub(player.velocity,scale(hit.normal,dot(player.velocity,hit.normal)));
    }
}
} // namespace

void FlightWorld::contain_city(const Aabb& bounds) {
    constexpr double outer = 1.0e12;
    solids.push_back({{-outer,-outer,-outer},{bounds.min.x,outer,outer}});
    solids.push_back({{bounds.max.x,-outer,-outer},{outer,outer,outer}});
    solids.push_back({{-outer,-outer,-outer},{outer,outer,bounds.min.z}});
    solids.push_back({{-outer,-outer,bounds.max.z},{outer,outer,outer}});
    ceiling = bounds.max.y;
}

void Flight::set_vehicle(int model) {
    inventory.configure(model);
    camera_distance=camera_eased_distance=inventory.vehicle==PlayerVehicle::rhino?500:0;
    camera_height=inventory.vehicle==PlayerVehicle::rhino?1200:200;
    cannon_charge=inventory.slots[inventory.primary];
    seekers=inventory.secondary_amount();
}

void Flight::spawn(Vec3 point, std::uint16_t original_yaw) {
    *this = Flight{};
    position = point;
    yaw = std::remainder(original_yaw * angle_unit, turn);
}

void Flight::dock(Vec3 point,int heading_quarter) {
    // MAING 80089a78 levels the craft and replaces its motion transform.
    // Preserve inventory, projectiles, mission statistics and the clock.
    position=point;
    velocity={};
    pitch=roll=0;
    constexpr int headings[]{0,16384,32767,-16384};
    if(heading_quarter>=0 && heading_quarter<4) yaw=headings[heading_quarter]*angle_unit;
    side_command_=throttle_=pitch_units_=pitch_rate_=turn_bank_=yaw_hold_=pitch_hold_=previous_thrust_=0;
    boosted_=false;
    venom={};venom_velocity={};venom_attitude={};venom_started=false;
    corsair={};rhino={};
    raptor.heading=std::int16_t(std::lround(yaw/angle_unit));
    raptor.velocity={};raptor.pitch=raptor.bank=raptor.aim=raptor.aim_rate=0;
}

EngineSetting Flight::engine_setting(int view,bool starting) const {
    const auto craft=inventory.vehicle;
    if(craft==PlayerVehicle::corsair)return player_engine_setting(craft,corsair.local[2],0,0,view,starting);
    if(craft==PlayerVehicle::rhino)return player_engine_setting(craft,rhino.forward,0,rhino.mode,view,starting);
    if(craft==PlayerVehicle::venom)return player_engine_setting(craft,venom.throttle,venom.grade,venom.mode,view,starting);
    return player_engine_setting(craft,throttle_,gyro_gear(),boosted_ ? 3 : 9,view,starting);
}

Vec3 Flight::forward() const {
    return craft_basis(yaw,pitch,roll).nose;
}

void Flight::step(double seconds, const FlightInput& input, const FlightWorld& world) {
    hits.clear();
    impacts.clear();
    emissions.clear();
    launches.clear();
    contacts.clear();
    civilian_contacts.clear();
    contact_damage=0;
    if (!std::isfinite(seconds) || seconds <= 0 || hull <= 0) return;
    remainder_ += seconds;
    FlightInput current=input; // look acts on the first tick only
    while (remainder_ + 1e-10 >= step_seconds) {
        remainder_ -= step_seconds;
        project_targets(world);
        tick(current,world);
        weapons(current,world);
        current.look_yaw=current.look_pitch=0;
    }
}

void Flight::tick(const FlightInput& input, const FlightWorld& world) {
    if(inventory.vehicle==PlayerVehicle::corsair || inventory.vehicle==PlayerVehicle::rhino ||
       inventory.vehicle==PlayerVehicle::raptor || inventory.vehicle==PlayerVehicle::venom) {
        if(!world.math_tables) throw std::runtime_error("Missing original player trigonometry tables");
        const int elapsed=20+int((collision_fields+1)%5!=1);
        move_hull(*this,world);
        unsigned command=0;
        if(input.thrust>0)command|=0x100;
        if(input.thrust<0)command|=0x20;
        if(input.yaw<0)command|=1;
        if(input.yaw>0)command|=2;
        if(input.strafe<0)command|=4;
        if(input.strafe>0)command|=8;
        if(input.pitch>0)command|=0x1000;
        if(input.pitch<0)command|=0x400;
        if(input.lift>0)command|=0x40;
        if(input.raw_pad>=0) {
            constexpr unsigned mapping[14]={0x100,0,0,0,0x400,0x1000,1,2,0,0x20,0x40,0,4,8};
            command=0;
            for(unsigned i=0;i<14;++i) if(input.raw_pad&(1<<i))command|=mapping[i];
        }
        const auto& tables=*world.math_tables;
        steering::Matrix m;
        if(inventory.vehicle==PlayerVehicle::venom) {
            const int dt=20+int(venom_fields_++%5!=0);
            if(!venom_started) {
                venom_attitude.yaw=std::int16_t(std::lround(yaw/angle_unit));
                venom_basis=steering::heading_matrix(tables,venom_attitude.yaw);
                venom_velocity.bob_start=venom_clock_;
                venom_started=true;
            }
            // Look: the Venom's pitch is positive nose down.
            venom_attitude.yaw=std::int16_t(venom_attitude.yaw+input.look_yaw);
            venom_attitude.pitch=std::clamp(venom_attitude.pitch-input.look_pitch,-16000,16000);
            const int previous=venom.previous_pad;
            const bool hover_up=(command&0x40) || (command&12)==12;
            if(input.hover_down) {
                command &= ~0x40u;
                if((command&12)==12)command &= ~12u;
            }
            venom.update(command,venom_clock_,input.hover_down && !hover_up);
            venom_velocity.velocity=fixed(velocity,1/velocity_scale);
            const int vertical=venom_velocity.velocity[1];
            if(input.hover_down && !hover_up)venom_velocity.velocity[1]=0;
            venom_velocity.update(tables,venom,venom_basis,venom_attitude.pitch,venom_attitude.bank,
                                  command,previous,venom_clock_,venom_random_);
            if(input.hover_down) {
                venom_velocity.velocity[1]=hover_down_velocity(vertical,hover_up,venom.grade!=3);
                venom_velocity.saved_vertical=venom_velocity.velocity[1];
            }
            venom_attitude.controls(command,previous,venom_clock_,dt);
            venom_basis=venom_attitude.orient(tables,venom,venom_velocity.side_bank,venom_velocity.bank_limit,dt);
            venom_clock_+=dt;
            velocity=world_vec(venom_velocity.velocity,velocity_scale);
            m=venom_basis;
        } else if(inventory.vehicle==PlayerVehicle::corsair) {
            if(!corsair.started) {
                corsair.basis=steering::heading_matrix(tables,std::lround(yaw/angle_unit));
                corsair.started=true;
            }
            corsair.look(tables,input.look_yaw,input.look_pitch);
            corsair.velocity=fixed(velocity,1/velocity_scale);
            corsair.update(tables,command,elapsed);
            velocity=world_vec(corsair.velocity,velocity_scale);
            m=corsair.basis;
        } else if(inventory.vehicle==PlayerVehicle::raptor) {
            if(!world.retail)throw std::runtime_error("Missing original Raptor ground collision mesh");
            if(!raptor.started) {
                raptor.heading=std::lround(yaw/angle_unit);
                raptor.started=true;
            }
            // Look turns the walker and tilts its head; aim is positive nose down.
            raptor.heading=std::int16_t(raptor.heading+input.look_yaw);
            raptor.aim=std::clamp(raptor.aim-input.look_pitch,-10012,9102);
            const auto probe=world.retail->sweep(world.region,fixed(position,256),{0,-256,0},
                                                 0x400000,{8192,8192,8192},true);
            const int distance=probe.tick<=0x400000?probe.tick+32:-1;
            raptor.velocity=fixed(velocity,1/velocity_scale);
            const int vertical=raptor.velocity[1];
            const bool jump=(command&0x40)!=0;
            if(input.hover_down)command &= ~0x40u;
            m=raptor.update(tables,command,elapsed,distance,[&](RaptorMotion& model) {
                const auto basis=model.body(tables);
                const auto center=fixed(position,256);
                for(int side=0;side<2;++side) {
                    const unsigned name=side?0x100e9:0x100e4;
                    const auto foot=model.rendered_pose.positions.at(name);
                    CollisionVector start=center;
                    for(int c=0;c<3;++c)for(int r=0;r<3;++r)
                        start[c]+=int((std::int64_t(foot[r])*256*basis[r*3+c])>>14);
                    start[1]+=4000*256;
                    const auto hit=world.retail->sweep(world.region,start,{0,-256,0},0x400000,{8192,8192,8192},true);
                    model.foot_raise[side]=0;
                    if(hit.tick<=0x400000) {
                        model.foot_raise[side]=std::int16_t(std::max(0,3968-hit.tick));
                        model.foot_normals[side]=hit.normal;
                        const auto rotation=raptor_foot_rotation(tables,model.heading,hit.normal);
                        model.rendered_pose.rotations[name]=rotation;
                        model.rendered_pose.rotations[name+1]=rotation;
                    }
                }
            });
            // The walker can descend under power only while its feet are clear.
            if(input.hover_down && !raptor.contact && raptor.mode==10)
                raptor.velocity[1]=hover_down_velocity(vertical,jump,(command&0x120)!=0);
            velocity=world_vec(raptor.velocity,velocity_scale);
            // The aim hinges on a separate head mount above the body.
            const auto head_component=[&](int col) {
                return double((raptor.cockpit_x*m[col]+raptor.cockpit_height*m[3+col])>>14);
            };
            raptor_head_offset={head_component(0),head_component(1),head_component(2)};
            m=raptor.head(tables,m);
        } else {
            if(!world.retail)throw std::runtime_error("Missing original Rhino suspension collision mesh");
            if(!rhino.started) {rhino.heading=std::lround(yaw/angle_unit);rhino.started=true;}
            else {
                // The existing impact callback may have changed the road heading.
                const auto previous=rhino.body(tables);
                const double before=std::atan2(previous[6],previous[8]);
                rhino.heading=std::int16_t(rhino.heading+std::lround(std::remainder(yaw-before,turn)/angle_unit));
            }
            rhino.heading=std::int16_t(rhino.heading+input.look_yaw); // a ground vehicle: turn only
            const auto body=rhino.body(tables);
            const int mount_z[3]={1664,0,-655};
            const auto center=fixed(position);
            std::array<RoadProbe,3> samples{};
            for(int i=0;i<3;++i) {
                CollisionVector probe;
                for(int j=0;j<3;++j)probe[j]=(center[j]+((mount_z[i]*body[6+j])>>14))*256;
                const auto hit=world.retail->sweep(world.region,probe,{0,-256,0},0x400000,{8192,8192,8192},true);
                samples[i]={hit.tick,hit.tick<=0x400000,hit.normal};
            }
            rhino.velocity=fixed(velocity,1/velocity_scale);
            rhino.update(tables,command,elapsed,samples);
            velocity=world_vec(rhino.velocity,velocity_scale);
            m=rhino.body(tables);
        }
        yaw=std::atan2(m[6],m[8]);
        pitch=std::atan2(m[7],std::hypot(m[6],m[8]));
        roll=std::atan2(-m[1],m[4]);
        return;
    }
    const double stick_yaw = axis(input.yaw), stick_pitch = axis(input.pitch);
    const double thrust = axis(input.thrust), strafe = axis(input.strafe);
    const bool hover_up = input.lift > 0;
    const double lift = input.hover_down ? 0 : std::max(0.0,axis(input.lift));
    const int drive = sign(thrust);
    since_forward_ = std::min(1000,since_forward_+21);
    since_reverse_ = std::min(1000,since_reverse_+21);
    if (drive != previous_thrust_) {
        if (previous_thrust_ < 0) { since_reverse_ = 0; throttle_ = 0; }
        if (previous_thrust_ > 0) since_forward_ = 0;
        boosted_ = drive != 0 && (drive > 0 ? since_forward_ : since_reverse_) < 300;
        if (boosted_) throttle_ = drive * std::max(125, drive*throttle_);
    }
    if (!drive) {
        throttle_ -= throttle_ / 100;
        if (std::abs(throttle_) <= 100) throttle_ = 0;
    } else {
        const int cap = boosted_ ? 230 : 200;
        const int rate = boosted_ ? (drive > 0 ? 4 : 8) : 2;
        if (std::abs(throttle_) <= 100) throttle_ = 100*drive;
        // A partial analog command caps available thrust after the deadzone.
        const int target = drive * (100+static_cast<int>(std::lround((cap-100)*std::abs(thrust))));
        throttle_ = approach(throttle_,target,rate);
    }
    previous_thrust_ = drive;
    const bool powered = throttle_ != 0 || lift > 0 || (input.hover_down && !hover_up);

    // Retain momentum in world space when the vehicle rotates. The gyro
    // motion block damps and accelerates in its previous local basis.
    const Basis basis = craft_basis(yaw,pitch,roll);
    Vec3 raw = scale(velocity,1.0/velocity_scale);
    const int vertical = static_cast<int>(std::lround(raw.y));
    if (input.hover_down && !hover_up) raw.y = 0;
    int side = static_cast<int>(std::lround(dot(raw,basis.side)));
    int up = static_cast<int>(std::lround(dot(raw,basis.up)));
    int surge = static_cast<int>(std::lround(dot(raw,basis.nose)));
    side = damp(side,powered ? 8 : 32);
    if (powered) up = damp(up,16);
    else surge = damp(surge,32);

    const int target_command = static_cast<int>(std::lround(-400*strafe));
    side_command_ = target_command ? approach(side_command_,target_command,20) : side_command_*95/100;
    const int side_bank = 3078*side_command_/400;
    const int original_bank = side_bank-turn_bank_;
    const int magnitude = std::abs(5000*side_bank/3078);
    const double projected = (std::abs(original_bank) >> 4) * (turn/4096);
    const int cosine = static_cast<int>(std::lround(4096*std::cos(projected)));
    const int sine = static_cast<int>(std::lround(4096*std::sin(projected)));
    side = approach(side,(original_bank < 0 ? magnitude : -magnitude)*cosine/4096,std::abs(side_command_));
    up = approach(up,magnitude*sine/4096,std::abs(side_command_));
    if (lift > 0) {
        const int lift_step = static_cast<int>(std::lround(325*lift));
        const int target = static_cast<int>(std::lround(6000*lift));
        up = approach(up,static_cast<int>(target*std::cos(pitch)),lift_step);
        surge = approach(surge,static_cast<int>(target*std::sin(pitch)),lift_step);
    }
    if (throttle_ != 0) {
        int target;
        if (throttle_ > 0) {
            target = 11875-pitch_units_*5250/32000;
            if (!boosted_) target = target*throttle_/200;
        } else {
            target = -3500-pitch_units_/32;
            if (!boosted_) target = (-100-throttle_)*target/100;
            target -= 2000;
            surge -= surge/32;
        }
        surge = approach(surge,target,std::abs(throttle_)*(surge > target ? 2 : 1));
    }

    Vec3 next = add(add(scale(basis.side,side),scale(basis.up,up)),scale(basis.nose,surge));
    if (input.hover_down) {
        next.y = hover_down_velocity(vertical,hover_up,throttle_ != 0);
    } else if (!powered) {
        // The original picks a new hover cycle from 1750..2261 clock units.
        // Use the initial Mission 1 sampled period for deterministic bobbing.
        bob_clock_ = (bob_clock_ + 21) % 1758;
        if (std::abs(next.y) < 150) {
            next.y = std::clamp(next.y+(bob_clock_ < 879 ? 100 : -100),-150.0,150.0);
        } else {
            next.y -= static_cast<int>(next.y)/8;
        }
    }
    velocity = scale(next,velocity_scale);
    move_hull(*this,world);

    yaw_hold_ = held_clock(yaw_hold_,stick_yaw,1100);
    if (yaw_hold_) {
        const int time = std::abs(yaw_hold_) - 1;
        const int command = (((-204*time/1100+408)*time)/1100+116);
        const int bank_drag = ((turn_bank_*320)/8192)*turn_bank_/8192;
        int step = std::max(0,static_cast<int>(std::lround(command*std::abs(stick_yaw)))-bank_drag);
        if (sign(stick_yaw) != sign(turn_bank_)) step += bank_drag;
        turn_bank_ = std::clamp(turn_bank_+sign(stick_yaw)*step,-8192,8192);
    } else {
        const int decay = 90+(((turn_bank_*320)/8192)*turn_bank_)/8192;
        turn_bank_ = approach(turn_bank_,0,decay);
    }
    yaw = std::remainder(yaw + (34.0*turn_bank_/8192)*(game_clock_per_second*step_seconds)*angle_unit,turn);

    const int previous_pitch = pitch_hold_;
    pitch_hold_ = held_clock(pitch_hold_,stick_pitch,600);
    pitch_rate_ -= pitch_rate_/16;
    if (pitch_hold_) {
        if (sign(previous_pitch) != sign(pitch_hold_)) pitch_rate_ = 0;
        const int time = std::abs(pitch_hold_)-1;
        const int demand = ((-504*time/600+1008)*time)/600+96;
        const int requested = static_cast<int>(std::lround(demand*stick_pitch));
        pitch_rate_ += (requested-pitch_rate_)/6;
        const int resistance = sign(stick_pitch) == sign(pitch_units_)
                             ? ((600*pitch_units_/16000)*pitch_units_)/16000 : 0;
        const int step = std::max(0,std::abs(pitch_rate_)-resistance)*21/25;
        pitch_units_ = std::clamp(pitch_units_+sign(stick_pitch)*step,-16000,16000);
    }
    // Look: the first game writes its heading and pitch directly (±16000).
    if (input.look_yaw) yaw = std::remainder(yaw + input.look_yaw*angle_unit,turn);
    if (input.look_pitch) pitch_units_ = std::clamp(pitch_units_+input.look_pitch,-16000,16000);
    pitch = pitch_units_*angle_unit;
    roll = (turn_bank_-side_bank)*angle_unit;
}

} // namespace woj::mission
