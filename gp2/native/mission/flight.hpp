#pragma once

#include "vehicle.hpp"
#include "player_engine.hpp"
#include "armament.hpp"
#include "vehicle_road.hpp"
#include "vehicle_raptor.hpp"
#include "vehicle_gyro.hpp"
#include "projectile_blast.hpp"
#include "target_acquisition.hpp"

#include <cstdint>
#include <functional>
#include <vector>

namespace woj::mission {
class DrawableResidue;

// Original level coordinates, with Y up. A zero yaw faces positive Z.
struct Vec3 {
    double x = 0, y = 0, z = 0;
};

struct Aabb {
    Vec3 min, max;
};

struct FlightTarget {
    int id = -1;
    Vec3 position;
    double radius = 0;
    bool hostile = false;
    Vec3 half{}, velocity{};
    unsigned collision_class = 0;
    bool target_excluded = false;
    int render_model = 0,render_scale = 256;
    int target_classification = 1,target_hud_depth = 800000;
    bool collidable=true;
    bool ambient_civilian=false;
};

struct CollisionData;
struct SteeringTables;

struct MissionActor;
struct FlightWorld {
    DrawableResidue* drawable_residue = nullptr;
    const CollisionData* retail = nullptr;
    int region = 0, player_model = 3038;
    Aabb domain{};
    std::vector<Aabb> dome_domains;
    bool space = false;
    bool external_view = false;
    std::array<int,3> relative_motion{};
    std::function<void(int,const std::array<int,3>&,unsigned&)> spawn_asteroids;
    std::function<void(int,int,std::array<int,3>,std::array<int,3>&)> asteroid_contact;
    std::function<void(const MissionActor&,const std::array<int,3>&,int,unsigned&)> asteroid_death;
    bool civilian_ship_collisions=false; // Verification replays use the PAL pairs.
    const SteeringTables* math_tables = nullptr;
    WeaponAssets weapon_assets;
    double floor = -1.0e12;
    double ceiling = 1.0e12;
    std::vector<Aabb> solids;
    std::vector<FlightTarget> targets;
    FlightTarget player_target; // blast collision only; ordinary rounds exclude their owner
    // Ground elevation at world X/Z on the city's 16,384-unit road grid.
    std::function<double(double,double)> ground_height;
    // Prior-field presentation view, reconstructed each simulation field.
    // An absent callback preserves standalone physics-fixture visibility.
    std::function<bool(Vec3,int,int)> effect_visible;
    // Widescreen (Hor+) side areas only: true when the widened presentation
    // view contains a drawable the original 4:3 classification rejected.
    // Presentation consumers only; absent at 4:3 and in fixtures. See docs/DISPLAY.md.
    std::function<bool(Vec3,int,int)> wide_visible;
    // Gameplay view for target acquisition and cargo scans. With
    // [Display] GameplayView = auto on a wide screen it is the displayed Hor+
    // view; otherwise the original 4:3 view (then equal to effect_visible).
    std::function<bool(Vec3,int,int)> target_visible;
    double gameplay_extent=1; // Hor+ factor of that view; 1 is the original
    double gameplay_fov=1;    // [Camera] FOVDegrees scale of that view (both axes); 1 is the original
    int view_shake_yaw=0,view_shake_pitch=0; // source camera angles, not weapon orientation
    int urban_region(const steering::Vector& p) const {
        for(std::size_t i=0;i<dome_domains.size();++i) {
            const auto& bounds=dome_domains[i];
            if(p[0]>=bounds.min.x+131072 && p[0]<=bounds.max.x-131072 &&
               p[2]>=bounds.min.z+131072 && p[2]<=bounds.max.z-131072)return int(i);
        }
        return dome_domains.empty()?region:0;
    }
    void contain_city(const Aabb& bounds);
};

struct FlightInput {
    // Positive values mean forward, turn right, nose up, slide right, ascend.
    // Axes accept values between -1 and 1, inclusive.
    double thrust = 0, yaw = 0, pitch = 0, strafe = 0, lift = 0;
    bool primary_fire = false, secondary_fire = false, next_weapon = false;
    bool previous_weapon = false; // the first game's Weapon_Select_Down (docs/CONTROLS.md)
    int raw_pad = -1; // optional uncombined physical buttons from the PAL digital pad
    // The first game's mouse and stick look: a direct turn and pitch this field,
    // in 65536-a-turn angle units (positive turns right and raises the nose).
    // Applied once, before the craft's own controls. Replays leave both at zero.
    int look_yaw = 0, look_pitch = 0;
    bool hover_down = false; // held independently so opposing hover inputs can brake
};

enum class FlightWeapon { cannon, seeker, missile, laser, bomb, epp };

struct FlightProjectile {
    FlightWeapon weapon;
    Vec3 position, velocity;
    double seconds_left;
    int target_id;
    int type=0, damage=100, actor_half=500, wall_half=300;
    double age=0,ignition=0,cruise=0,turn_rate=0;
    int flags=0, actor_half_y=-1,guide_period=0,guide_next=0,phase=0;
    WeaponBasis launch_pose{};
    int turn_acceleration=0,launch_clock=0;
    std::vector<int> ignored_actors{}; // penetrating Super EPP's original permanent pair exclusions
    int exhaust_salvo=1,exhaust_colour_slot=1;
    Vec3 trail_previous{}; // prior original missile-maintenance position
    int exhaust_visible_updates=0;
    // Presentation-only widescreen state: the previous trail endpoint and the
    // exhaust animation count including Hor+ side-area updates. Equal to the
    // original values whenever no widened view is active.
    Vec3 wide_trail_previous{};
    int exhaust_display_updates=0;
    // Presentation only (Effects = low and medium): an EPP's own number, as
    // its launch clock is not kept. Then the BBQ-BOMB's (EPP type 1):
    // where it last touched a surface, that surface's normal and the shot's age
    // then in original clocks (-1: not yet), its age at its last damage pulse,
    // and how many pairs of flames it has left. Never read by the simulation.
    Vec3 surface_at{},surface_normal{};
    int surface_clock=-1,pulse_clock=-1,flame_pairs=0;
    std::uint32_t fx_number=0;
    // Presentation only: the number of a player's launch that shows the original's puff (restored_effects.hpp), 0 for any other.
    std::uint32_t launch_number=0;
    // Presentation only: fired by a Corsair. Its SONIC and the Raptor's BBQ-ROCKET launch the same missiles 15 and 12.
    bool from_corsair=false;
};

// What the player fired on this field, where the original's muzzle callbacks stand, with the craft's own axes
// (rows right, up, nose). Presentation only (restored_effects.hpp).
struct FlightLaunch {
    WeaponEffect effect=WeaponEffect::bullet;
    int type=0;
    Vec3 muzzle{};
    WeaponBasis pose{};
};

struct FlightImpact {
    Vec3 position, velocity;
    FlightWeapon weapon;
    int type=0, damage=0, actor_id=-1;
    bool expired=false;
    Vec3 normal{}; // world-contact unit normal; zero for actor contact/expiry
    bool pulse=false; // Super EPP's recurring damage-volume creation, distinct from a contact
    int age_clock=0; // original projectile age for armed/unarmed contact presentation
    WeaponBasis launch_pose{}; // current original projectile frame at contact/expiry
    bool presentation_visible=true; // preceding drawable visibility; collision/damage are independent
    bool wide_visible=false; // rejected by the original view but inside the Hor+ side area
    bool from_corsair=false; // presentation only: FlightProjectile::from_corsair
};

struct FlightBlast {
    Vec3 position;
    int age=0,stage=0;
    std::vector<int> hit_actors;
    BlastProfile profile{};
    FlightWeapon weapon=FlightWeapon::epp;
    int statistic_stage=-1;
    bool statistic_contact=false;
};

struct FlightEmission {
    Vec3 position,velocity;
    FlightWeapon weapon=FlightWeapon::epp;
    int type=0,clock_offset=0; // original clocks relative to the end of this50Hz field
    Vec3 previous{};
    int age_clock=0,raw_speed=0;
    bool wide=false; // Hor+ side-area trail; drawn from presentation-only state
    // The surface a BBQ-BOMB burns on (FlightProjectile::surface_at), the
    // number of this pair of flames on it, from 1, and the bomb's own (fx_number). Presentation only.
    Vec3 surface_at{},surface_normal{};
    int flame_pair=0;
    std::uint32_t fx_number=0;
};

struct FlightHit {
    int actor_id;
    int damage;
    FlightWeapon weapon;
    int blast_damage=0; // original type13 source's raw damage distinguishes car death paths
    Vec3 blast_origin{};
};

struct Flight {
    PlayerInventory inventory;
    Armament armament;
    CorsairMotion corsair;
    RhinoMotion rhino;
    RaptorMotion raptor;
    int view_mode=2;
    int dock_start=-1, dock_saved_view=2;
    bool dock_saved_shell=true;
    bool cockpit_visible=true;
    Vec3 flyby_eye{};
    int camera_distance=0,camera_eased_distance=0,camera_height=200,camera_tilt=0;
    Vec3 raptor_head_offset{0,-500,0};
    VenomActuators venom;
    VenomVelocity venom_velocity;
    VenomAttitude venom_attitude;
    steering::Matrix venom_basis{};
    bool venom_started = false;
    void set_vehicle(int model);
    Vec3 position, velocity; // velocity in original world units per second
    double yaw = 0, pitch = 0, roll = 0; // radians, positive roll banks right
    int hull = 100, cannon_charge = 99, seekers = 10;
    int primary_shots = 0, secondary_shots = 0;
    std::uint32_t statistic_shots=0,statistic_hits=0;
    int aimed_actor = -1;
    int reticle_x=160,reticle_y=128;
    TargetAcquisition acquisition;
    int contact_damage = 0;
    unsigned collision_fields = 0, contact_seed = 0;
    int collision_clock = 0, last_contact_clock = -1, repeated_contacts = 0;
    bool ignore_inside = false;
    std::vector<FlightProjectile> projectiles;
    std::vector<FlightBlast> blasts;
    // Hit events produced by the most recent step; apply them to live scenario actors.
    std::vector<FlightHit> hits;
    std::vector<FlightImpact> impacts;
    std::vector<FlightEmission> emissions;
    std::vector<FlightLaunch> launches;   // of the most recent step, like armament.requests
    std::vector<int> contacts;
    struct CivilianContact {
        int id,offset;
        std::array<int,3> velocity; // civilian Q8 velocity after impact
    };
    std::vector<CivilianContact> civilian_contacts;

    void spawn(Vec3 position, std::uint16_t original_yaw);
    void dock(Vec3 position,int heading_quarter);
    // Where a muzzle of the craft is now, with the craft's axes.
    FlightLaunch muzzle_now(Muzzle,const FlightWorld&) const;
    void step(double seconds, const FlightInput& input, const FlightWorld& world);
    Vec3 forward() const;
    int gyro_throttle() const {return inventory.vehicle==PlayerVehicle::havoc?throttle_:venom.throttle;}
    int gyro_gear() const {return inventory.vehicle==PlayerVehicle::havoc?(throttle_>100?1:throttle_<-100?2:3):venom.grade;}
    // Presentation only (player_jets.hpp): the modes a double tap starts.
    bool gyro_boosted() const {return inventory.vehicle==PlayerVehicle::havoc?boosted_:venom.mode==2 || venom.mode==3 || venom.mode==5 || venom.mode==6;}
    EngineSetting engine_setting(int view,bool starting) const;
    const std::vector<TargetProjection>& target_projections() const {return target_projection_;}
    const TargetProjection* pending_projection() const {
        for(const auto& target:target_projection_)if(target.id==acquisition.pending)return &target;
        return nullptr;
    }
    const TargetProjection* acquired_projection() const {
        for(const auto& target:target_projection_)if(target.id==acquisition.current)return &target;
        return nullptr;
    }

private:
    friend class FrameInterpolation; // drawn target markers only; docs/FRAME-RATE.md
    void tick(const FlightInput& input, const FlightWorld& world);
    void weapons(const FlightInput& input, const FlightWorld& world);
    void project_targets(const FlightWorld& world);
    void fire_request(const WeaponRequest&,const FlightWorld&);
    double remainder_ = 0;
    unsigned projectile_fields_=0;
    std::uint32_t launch_count_=0; // presentation only: FlightProjectile::launch_number
    int side_command_ = 0, throttle_ = 0, pitch_units_ = 0, pitch_rate_ = 0;
    int turn_bank_ = 0, yaw_hold_ = 0, pitch_hold_ = 0;
    int previous_thrust_ = 0, since_forward_ = 1000, since_reverse_ = 1000;
    int bob_clock_ = 0;
    int venom_fields_ = 0;
    int venom_clock_ = 1000; // deployed game clock is past the initial boost window
    bool boosted_ = false;
    unsigned weapon_random_=1, venom_random_=1;
    int last_smart_target_=-1;
    std::vector<TargetProjection> target_projection_;
    double cannon_delay_ = 0, cannon_recharge_ = 0, seeker_delay_ = 0;
};

} // namespace woj::mission
