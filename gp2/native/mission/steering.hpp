#pragma once

#include "steering_road.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <vector>

namespace woj::mission {
struct CollisionData;
struct Flight;
struct SteeringTables {
    struct Mount {
        int local_x=0;
        std::array<int,3> position{};
        std::array<std::int16_t,9> orientation{};
        unsigned rotating_parent=0;
    };
    std::map<std::pair<int,int>,Mount> mounts;
    struct RaptorGait {
        std::array<std::array<std::array<std::int16_t,3>,30>,2> roots{};
        std::array<std::array<std::array<std::array<std::int16_t,3>,30>,4>,2> limbs{};
        bool loaded=false, limbs_loaded=false;
    } raptor_gait;
    std::map<int,int> road_clearance;
    RoadMap roads;
    std::array<std::int16_t,1025> quarter_sine{}, octant_atan{};
    std::array<std::uint32_t,257> sqrt_seed{};
    unsigned root(unsigned value) const;
    int sine(int angle) const;
    int cosine(int angle) const;
    struct Polar { int angle, radius; };
    Polar polar(int forward,int right) const;
};
SteeringTables load_steering_tables(const std::filesystem::path& path);

namespace steering {
using Vector = std::array<int,3>;
using Matrix = std::array<std::int16_t,9>;
struct View {
    Vector eye{};
    Matrix projection{}; // transposed, pre-scaled Q12 3x3 from GP3DGR
    int depth_scale=8388, far_depth=56315, extended_depth=0;
    Vector nose{};
    int classify(Vector center, int radius, int transverse_radius) const;
    bool drawable_visible(Vector center, int radius) const;
};
View projected_view(Vector eye, const Matrix& camera, Vector scales, int far, int extended);
// `horizontal` is the camera row-0 culling scale: 13107 is the original 4:3 view.
View urban_view(const SteeringTables&,const Flight&,bool external,int shake_yaw=0,int shake_pitch=0,int horizontal=13107,int vertical=16384);
struct OrbitalView {
    Vector eye{};
    Matrix projection{};
    int depth_scale=0, far_depth=11763916;
    static int transverse(int radius);
    int classify(Vector position,int radius,int& visible_depth) const;
};
OrbitalView orbital_view(const Matrix& camera,Vector eye);
struct OrbitalTiming {
    const OrbitalView* view=nullptr;
    Vector player{};
    int radius=0;
};
struct Motion {
    int family=0, mass=0, drag=0, cruise=0, maximum=0, requested=0, interval=0;
    int yaw_rate=0, pitch_rate=0, bank_rate=0;
    Vector impulse{}, random_force{}, avoidance_force{}, acceleration{};
    Vector landing_steps{}, landing_acceleration{};
    int turn_ticks=0, turn_limit=0;
    int pitch=0, bank=0, yaw=0, braking_speed=-1, top_speed=0, obstacles=0, probe_countdown=0, period=0;
    Vector velocity{};
};
struct Crash {
    bool active=false,gravity=false;
    int previous_field=0,last_spin=0,next_puff=0,smoke_mode=0;
    Vector angles{},rates{}; // pitch, yaw, roll
};
void start_crash(Crash&,int role,int placement_type,int now,bool space,Vector angles,unsigned& seed,bool force_effects=false);
void step_crash(const SteeringTables&,Crash&,int now,bool drawable,Vector& velocity,Matrix& orientation);
void brake_disabled(Vector& velocity,const Vector& drift);
struct Actor {
    unsigned team_formation_generation=0;
    Motion motion, initial;
    RoadDriver road;
    Crash crash;
    unsigned profile_flags=0;
    std::array<unsigned,10> weapons{};
    Matrix orientation{};
    Vector position{}, fraction{}, formation_offset{};
    Vector landing_pad{};
    int landing_spacing=0;
    bool landing_pad_active=false;
    int type=-1, state=0, placed_flags=0, departure=0, spawn_yaw=0, command=-1, reference=-1, chosen=-1;
    bool parked=false, visible=false, settled=false;
    int next_callback=0,last_clock=0,visible_depth=0,activation_clock=-1;
    unsigned generation=0;
    bool active=false, probe_solids=true;
    std::uint64_t schedule_order=0;
    void configure(const std::vector<std::uint8_t>& profile,int placement_type,int heading,int flags=0,int mode=0);
};
struct Target { int yaw=0,pitch=0,speed=0,mode=0,flags=0; };
using Paths = std::array<std::array<Vector,5>,5>;
struct Avoidance {
    Vector lo{},hi{};
    Paths paths{};
    std::array<unsigned,5> costs{};
};
struct Neighbor {
    Vector position{};
    bool self=false, player=false;
    int kind=0;
};
Vector separation(const SteeringTables&,int family,Vector position,Vector nose,int cruise,
                  const std::vector<Neighbor>& ordered);
int avoidance(const SteeringTables&,Motion&,const Matrix&,Vector position,const CollisionData&,int region,
              Avoidance* audit=nullptr);
Matrix body_matrix(const SteeringTables&,int bank,int pitch,int yaw);
Matrix euler(const SteeringTables&,int roll,int pitch,int yaw);
Matrix heading_matrix(const SteeringTables&,int yaw);
int distance(const Vector& v);
int length(const SteeringTables&, Vector);
Vector normalized(const SteeringTables&, Vector);
Matrix direction_basis(const SteeringTables&,Vector);
int next_random(unsigned& state);
Target point_target(const SteeringTables&, Motion&, Vector delta,unsigned& random_seed,bool course_tested=true);
void run_clock(Actor&,int now,const std::function<void(int)>& callback,const OrbitalTiming* orbital=nullptr,
               const std::function<void(int)>& advance={});
void fly_toward(Actor&,const SteeringTables&,Vector destination,bool landing,
                const CollisionData*,int region,unsigned& random_seed,const Vector* orbital_drift=nullptr);
bool landing_order(const SteeringTables&,Motion&,Vector delta,Target&);
bool departure_order(Motion&,int& state,Target&,unsigned& seed);
Matrix aircraft(const SteeringTables&,Motion&,Target,unsigned& random_seed,bool space=false);
void advance_position(Vector& position,Vector& fraction,const Vector& velocity,int clock_delta);
Matrix transport(const SteeringTables& tables,Motion& motion,Target target,int level);
bool can_attach(int trailer_type,int parent_type);
void tow(Actor&,const Vector& parent_position,const Matrix& parent_orientation,
         int parent_type,unsigned& random_seed);
void trailer(const SteeringTables& tables,Motion& motion,Target target);
} // namespace steering
} // namespace woj::mission
