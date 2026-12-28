#pragma once

#include "flight.hpp"
#include "steering.hpp"
#include "effect_visibility.hpp"
#include "scripted_camera.hpp"
#include "steering_duel.hpp"
#include "steering_traffic.hpp"
#include "ambient_traffic.hpp"
#include "view_depth.hpp"
#include "lighting.hpp"
#include "model_lighting.hpp"
#include "program.hpp"
#include "camera_motion.hpp"
#include "vehicle_turret.hpp"
#include "game_clock.hpp"
#include "cinematic_tail.hpp"
#include "ground_motion.hpp"
#include "ground_body.hpp"
#include "ground_turret.hpp"
#include "team_defense.hpp"
#include "vehicle_raptor_npc.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <iosfwd>
#include <string>
#include <vector>

namespace woj::mission {

enum class ObjectiveState { hidden, active, complete, failed };
enum class MissionResult { flying, success, failure };
struct MissionMessage {
    int index = -1, speaker = 0, bank = 0, channel = -1;
    bool training = false;
    std::string text;
};
struct MissionActor {
    steering::Actor steering;
    RaptorMotion npc_raptor;
    RaptorNavigation npc_raptor_navigation;
    steering::DuelPilot duel;
    steering::Guns guns;
    CraftLight engine_light;
    std::array<unsigned,4> special_effects{};
    int id = -1, model = 0, hierarchy = 0, shape_tree = 0, profile = 0;
    int presentation_model=0;
    int drawable_scale=256;
    std::uint16_t asteroid_tint=0;
    std::array<int,3> asteroid_angles{};
    std::array<int,2> asteroid_spin{};
    int asteroid_angle_clock=0;
    std::optional<steering::Matrix> asteroid_pose;
    bool scripted_asteroid() const {
        return actor_class==3 && (steering.type==238 || steering.type==263);
    }
    int actor_class = 0, side=-1, target = -1, order = 0;
    int attack_side_selector = 0;
    bool mission_wreck = false; // MOB +0x2b is 1 during the crash callback.
    int combat_strength = 0, defender_leader = -1;
    int ground_mode=0,ground_target=-1,opportunistic_target=-1,next_opportunistic_clock=0;
    unsigned ground_generation=0,ground_applied_generation=0;
    steering::GroundMotion ground_motion;
    steering::Infantry infantry;
    std::array<GroundTurret,2> ground_turret;
    bool ground_motion_active=false;
    steering::GroundBody ground_body;
    int ground_spawn_clock=0,ground_command_clock=0,ground_wake_delay=0,ground_start_phase=0,ground_body_clock=0;
    unsigned ground_body_field=0;
    bool ground_spawn_road=false,ground_spawn_ready=false;
    PairedLaserTurret paired_turret;
    int next_turret_clock=0,last_turret_clock=0;
    bool turret_initialized=false;
    unsigned order_generation = 0;
    Vec3 position{}, spawn{}, velocity{};
    steering::Vector move_offset{};
    bool arn_collision=true;
    Vec3 collision_half{};
    unsigned collision_class = 0;
    double yaw = 0, radius = 0;
    std::uint16_t spawn_yaw = 0;
    int spawn_flags=0;
    int hull = 0, max_hull = 0, shield_reference = 0, epp_resistance=0;
    bool active = false, destroyed = false, hostile = false, identified = false;
    bool requires_scan=false,target_classified=false;
    bool target_known() const {return !requires_scan || target_classified;}
    bool epp_attack = false, disabled=false;
    int lethal_stage=0,lethal_clock=0; // Pending choice, crash initialization, then falling wreck.
    int death_until = 0; // Original Orion's visible five-second destruction stage.
    std::string name;
};

inline int aircraft_role(const MissionActor& actor,int player) {
    if (actor.id==player) return 1003;
    if (actor.actor_class==1 || actor.actor_class==3) return actor.steering.initial.family==1?15:14;
    if (actor.actor_class==5) return 20;
    return 0;
}

class Scenario {
public:
    using Bytes = std::vector<std::uint8_t>;
    using Profiles = std::map<int, Bytes>;
    Scenario(const Bytes& mission, const Bytes& objectives, const Profiles& profiles,
             const FlightWorld* world=nullptr,bool skip_flyin=false,const AmbientTraffic* initial_traffic=nullptr,int difficulty=1,bool staged_entry=false,int required=-1, bool editor=false);
    enum class Entry { none, prepared, tracking, chase, cockpit };
    Entry entry=Entry::none;
    int entry_letterbox_open=-1;
    int difficulty=1;
    AmbientTraffic civilians;
    struct CivilianDestruction {
        AmbientTraffic::Slot vehicle;
        FlightWeapon weapon=FlightWeapon::cannon;
        bool visible=true,wide=false;
        int blast_damage=0;
        Vec3 blast_origin{};
    };
    void playerKill(int counter);
    void damageCivilian(int id,int amount,bool player_origin=false,FlightWeapon weapon=FlightWeapon::cannon,
                       int blast_damage=0,Vec3 blast_origin={});
    std::vector<CivilianDestruction> takeCivilianDestruction() {
        std::vector<CivilianDestruction> result;result.swap(civilian_destruction_);return result;
    }
    unsigned& randomState() { return steering_random_; }
    void setSteeringView(const steering::View& view) { steering_view_=view; has_steering_view_=true; }
    // `extend` > 1 widens the AI's drawable classification to the displayed
    // Hor+ view ([Display] GameplayView = auto); 1 is the original view.
    void setOrbitalView(const steering::Matrix& body,steering::Vector eye,double extend=1,double fov=1) {
        orbital_view_=steering::orbital_view(body,eye);
        widen_orbital(orbital_view_,extend,fov);
    }
    // Q14 cosine of the civilian spawn exclusion cone; 0x2d41 is the original 45 degrees.
    void setCivilianSpawnCone(int cosine) { civilian_spawn_cone_=cosine; }
    // [Camera] ExtendCivilianRange (view_depth.hpp); the default is the PAL rule.
    void setCivilianRange(const CivilianRange& range) {
        if(range==civilian_range_)return;
        civilian_range_=range;
        civilian_order_=range.extended()?AmbientTraffic::tile_order_for(2*range.radius+1):std::vector<unsigned char>{};
    }
    // Diagnostics only (verification/native-civilian-range.py): spawns and
    // retirements, and those inside the spawn cone nearer than `sight`
    // (the view's fade start), where a car appears or vanishes in plain view.
    struct CivilianStats { int spawned=0, spawned_in_sight=0, retired=0, retired_in_sight=0; };
    void setCivilianSight(int distance) { civilian_sight_=distance; }
    const CivilianStats& civilianStats() const { return civilian_stats_; }
    void setModelScales(const std::map<int,std::uint16_t>& scales) { model_scales_=&scales; }
    void setFlightWorld(const FlightWorld& world) { world_=&world; }
    void setSteeringTables(const SteeringTables& tables) { steering_tables_ = &tables; }
    void tick(double seconds, Vec3 player, const FlightWorld* world = nullptr,bool radio_busy=false);
    void damage(int actor, int amount, int source = -1,bool epp=false);
    void collide(int first,int second);
    void playerCommand(WeaponEffect command,int target);
    void identify(int actor);
    void failPlayer();
    int takePlayerDamage();
    int last_player_attacker=-1; // diagnostics: source of the latest damage to the player
    struct Round {
        Vec3 position, velocity;
        double remaining;
        int shooter;
        int damage=63,type=0,actor_half=500,actor_half_y=-1,wall_half=300;
        FlightWeapon weapon=FlightWeapon::cannon;
        unsigned collision_class=0;
        WeaponBasis launch_pose{};
        int phase=0,age_clock=0;
        std::vector<int> ignored_actors;
        int wall_region=-1,launch_clock=-1;
        bool world_contact=true;
    };
    const std::vector<Round>& rounds() const { return rounds_; }
    struct RoundLaunch { Vec3 position; FlightWeapon weapon; unsigned collision_class; steering::Vector muzzle_velocity; bool turret; int clock; bool special_cannon=false; };
    const std::vector<RoundLaunch>& roundLaunches() const { return round_launches_; }
    const std::vector<FlightImpact>& impacts() const { return round_impacts_; }
    // Actor IDs are original indices. Non-actor indices remain inactive.
    int player_id = -1;
    int barossa_shield=10000; // MAING 800980e0 / 80098138.
    bool cinematic = false; // Script controls the player-designated actor in movie scenes.
    int failure_request_clock=-1,failure_scene_clock=-1;
    // MAING 8009cfb8 (action 12) only requests success; the mission keeps
    // running until speech drains (8009a460, 30000-clock cap), then end state 4
    // runs another 15000 clocks (800190b0). docs/native-mission-scenario.md#success-tail--1-december-2026
    int custom_required=-1,original_player=-1;
    int success_request_clock=-1,success_scene_clock=-1;
    std::optional<std::size_t> discard_radio_before;
    int cinematic_end_clock=-1; // MAING retains the scene for15000 clocks after End.
    int cinematic_fade_clock=-1;
    std::vector<MissionActor> actors;
    // MAING800aca60 prepends; turret ties retain the first registered candidate.
    const std::vector<int>& targetRegistry() const {return target_registry_;}
    std::array<std::string,32> objective_text;
    std::array<ObjectiveState,32> objective{};
    std::uint32_t objective_total_mask=0;
    std::uint16_t enemy_kills=0,civilian_kills=0;
    std::vector<MissionMessage> messages; // Append-only; the host consumes by index.
    std::vector<int> fired; // Original event IDs in execution order.
    MissionResult result = MissionResult::flying;
    int waypointActor() const;
    bool waypointMarker(int actor) const {return objects.at(actor).kind==-2;}
    Vec3 waypoint() const;
    std::optional<CameraView> scriptedView() const;
    const ScriptLighting& lighting() const {return lighting_;}
    std::uint32_t source_clock() const {return pal_clock(fields_);}
    std::uint32_t lighting_clock() const {return source_clock();}
    void returnPlayerView() {viewpoint=player_id;view_target=-1;view_mode=0;}
    int mood = 0;
    std::array<int,2> orbital_asteroids{};
    std::array<int,3> relative_motion{};
    int special_mode=0, lap_mode=0;
    std::uint64_t lap_start=0, last_lap=0, best_lap=0, timed_start=0;
    bool timed_mission=false, special_five=false;
    struct Berth { Vec3 point; bool visited=false; };
    std::vector<Berth> berths;
    struct Rearm { std::vector<int> slots; std::optional<Vec3> dock; };
    std::vector<Rearm> pending_rearms;
    // Story 7 (docs/EARNED-CAMPAIGN.md#story-7--the-rhino): Create (action 5) of a
    // second class-0 player record with a player vehicle model hands the player
    // over to it. Session::transfer_player() consumes this.
    int player_transfer=-1;
    void adopt_player(int id);
    int ground_team_group=-1;
    int wingmen=-1;
    // Read-only original script flag; bounds remain checked by the interpreter.
    bool flag(int index) const;
    void editor_state(std::ostream& out) const;
    std::map<std::array<int,3>,int> placed_replacements;
private:
    friend class Session;
    friend struct ScenarioProbe; // Controlled mission verification.
    friend class FrameInterpolation; // drawn positions only; docs/FRAME-RATE.md
    Scenario()=default;
    using Action = Instruction;
    using Trigger = Event;
    const FlightWorld* world_ = nullptr;
    struct PlacedBlast {
        int model,replacement,region,yaw,flags;
        Vec3 origin,half;
        enum Stage { scripted, damage, removal } stage;
    };
    struct PendingRemoval { int actor; PlacedBlast blast; std::uint64_t due; };
    std::vector<PlacedBlast> placed_blasts_; // Drained by Session after simulation.

    std::vector<PendingRemoval> pending_removals_;
    std::uint64_t fields_=0;
    std::vector<int> target_registry_;
    void registerTarget(const MissionActor&);
    void unregisterTarget(int);
    void synchronizeTargets();
    void removePlaced(const MissionActor&,bool scripted=false);
    void updatePlaced();
    void updateTeam(int team,int member,bool add);
    struct Object { int kind,flags=0,team=-1,leader=-1; std::vector<int> members; Vec3 point{}; };
    std::vector<Object> objects;
    std::vector<Trigger> triggers;
    std::vector<MissionMessage> radio;
    std::vector<double> speeds, weapon_cooldown;
    std::vector<bool> camera_arrived;
    std::vector<int> camera_speed;
    std::vector<CameraMotion> camera_motion;
    std::uint64_t flags=0;
    std::array<int,2> mission_variables{{-1,-1}};
    std::vector<std::int64_t> counts;
    int event_first=-1,event_second=-1;
    std::optional<std::uint32_t> action_clock_;
    std::uint32_t next_proximity_clock_=250;
    void reserveLandingPad(MissionActor&,steering::Vector);
    int resolveActor(int reference) const;
    void writeFlag(int index,bool set);
    void actorConditionChanged(unsigned code,int actor);
    double clock=0, remainder=0;
    int damage_player=0;
    int viewpoint=-1,view_target=-1,view_mode=0;
    steering::Vector view_offset{};
    ScriptLighting lighting_;
    using Aggressor=steering::TeamThreat;
    std::map<int,std::vector<Aggressor>> aggressors;
    void addAggressor(int roster,int actor);
    void resolveAttackSide(MissionActor&,steering::Vector origin);
    struct DefenseOrder {
        int target=-1,leader=-1,code=49;
        bool pending=true;
        std::vector<int> roster;
    };
    std::map<int,DefenseOrder> defense_orders_;
    void orderTeamDefend(int team,int target,int code=49);
    void updateDefenseOrders();
    void activate(int id);
    void fire(int id);
    void action(const Action&,const Trigger* source=nullptr);
    bool matches(const Trigger&);
    const std::vector<int>& members(int reference) const;
    int live(int reference) const;
    std::vector<Round> rounds_;
    std::vector<RoundLaunch> round_launches_;
    void launch_round(Round shot,int when,bool turret=false);
    std::vector<FlightImpact> round_impacts_;
    std::vector<double> turn_rates;
    const SteeringTables* steering_tables_ = nullptr;
    const std::map<int,std::uint16_t>* model_scales_ = nullptr;
    StreetSignals street_signals_;
    steering::View steering_view_;
    steering::OrbitalView orbital_view_;
    bool has_steering_view_=false;
    int civilian_spawn_cone_=0x2d41;
    CivilianRange civilian_range_{};
    std::vector<unsigned char> civilian_order_;
    int civilian_sight_=100000;
    CivilianStats civilian_stats_;
    std::vector<CivilianDestruction> civilian_destruction_;
    unsigned steering_random_ = 0;
    int formation_slot_=0;
    std::map<int,int> ground_turret_periods_;
    void initialize_ground_turrets(MissionActor&,int now);
    void steer_crash(MissionActor&,const FlightWorld&);
    bool queued_aircraft(const MissionActor&,const FlightWorld&) const;
    void prepare_aircraft(MissionActor&,const FlightWorld&);
    void steer_aircraft(MissionActor&,const FlightWorld&,int until=-1,bool prepared=false);
    void steer_civilians(int region,int now,bool single=false);
    RoadTraffic road_traffic(int id,int when);
    bool steer_road(MissionActor&,const MissionActor&,const FlightWorld&);
    void steer_raptor(MissionActor&,const FlightWorld&);
    void start_ground(MissionActor&,int);
    bool steer_ground_motion(MissionActor&,const MissionActor*,const FlightWorld&,bool idle=false);
    bool steer_ground_return(MissionActor&,const MissionActor&,const FlightWorld&);
    void steer_paired_turret(MissionActor&,int now);
    std::uint64_t turret_schedule_order_=0;
    void bind_ground_turret_targets(MissionActor&);
    void steer_all_ground_turrets(const FlightWorld&,int now);
    void steer_ground_turrets(MissionActor&,const FlightWorld&,int now);
    void movementComplete(int actor);
    bool emit_gun_round(MissionActor&,const steering::GunRequest&,const steering::GunRound&,const FlightWorld&,int when,
                        const steering::Matrix* basis=nullptr,bool inherit_velocity=true,int damage=-1,unsigned cannon_flags=3,bool special_cannon=false);
    void fire_bike(MissionActor&,const MissionActor&,const FlightWorld&,int when,int region);
    void steer_other(MissionActor&,const MissionActor&,double dt,const FlightWorld*);
    void advance_rounds(const FlightWorld*);
    void steer(double dt, const FlightWorld* world);
};
} // namespace woj::mission
