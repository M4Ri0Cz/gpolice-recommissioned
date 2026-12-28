#pragma once
#include "audio.hpp"
#include "campaign_profile.hpp"
#include "asteroid.hpp"
#include "mission_files.hpp"
#include "drawable_residue.hpp"
#include "render.hpp"
#include "field_of_view.hpp"
#include "player_input.hpp"
#include <deque>

namespace woj::mission {
class Session {
    friend class FrameInterpolation; // drawn asteroid and debris poses only; docs/FRAME-RATE.md
    MissionFiles source_;
    SteeringTables steering_tables_;
    AmbientTraffic civilian_config_;
    std::string brief_,debrief_;
    MissionAudio& audio_;
    const WorldData& world_;
    CollisionData scene_collision_;
    FlightWorld collision_;
    Asteroids asteroids_;
    DrawableResidue drawable_residue_;
    bool loading_drawables_=false;
    AsteroidPlayer asteroid_player(const steering::Vector& drift) const;
    Vec3 spawn_;
    unsigned short heading_;
    size_t next_message_=0;
    std::deque<MissionMessage> pending_;
    std::optional<std::string> pending_training_;
    std::vector<bool> was_destroyed_;
    int radio_fields_=0, last_pad_=0, engine_pan_=16;
    double presentation_extent_=1; // Hor+ factor of the current display; 1 keeps the original 4:3 behavior
    bool gameplay_follows_display_=false; // [Display] GameplayView = auto
    // Hor+ factor of the view used by gameplay decisions: the displayed one with
    // GameplayView = auto, otherwise 1 (the original PAL 4:3 view).
    double gameplay_extent() const {return gameplay_follows_display_?presentation_extent_:1;}
    int fov_degrees_=0; // [Camera] FOVDegrees; 0 is the PAL projection (field_of_view.hpp)
    CivilianRange civilian_range_{}; // [Camera] ExtendCivilianRange
    int civilian_sight_=100000;
    display::TrafficDensity traffic_density_=display::TrafficDensity::high;
    int difficulty_=1;
    std::string demo_identity(bool entry,bool collisions) const;
    bool play_entry_=false;
    void advance_entry(bool skip);
    std::filesystem::path assets_dir_; // for a handover vehicle's player-weapons-MODEL.bin
    int initial_player_model_=0;
    double presentation_fov() const {return scenario.cinematic?1:fov_scale(fov_degrees_,collision_.space);}
    double gameplay_fov() const {return gameplay_follows_display_?presentation_fov():1;}
    void reset(bool briefing);
    void enter_region(int region);
    void messages();
    void rearm();
    void transfer_player();
    void update_radar(const SceneView&);
    void scene_audio(steering::Vector eye,steering::Vector right);
    void restore_effects(unsigned clock);
public:
    Scenario scenario;
    Flight flight;
    Panel panel;
    unsigned fields=0;
    const std::string& mission_title() const { return source_.title; }
    // `civilians` ([Camera] ExtendCivilianRange, view_depth.hpp) sets where
    // traffic spawns and retires and scales its car limits; it changes
    // gameplay, and the default is the PAL rule. `sight` (the view's fade
    // start) only classifies spawns for diagnostics.
    // `density` ([Graphics] TrafficDensity) sets the car limits before the
    // range scales them; High is the PAL's.
    Session(const WorldData&, const std::filesystem::path&, MissionAudio&, bool briefing,
            const CivilianRange& civilians={}, int sight=100000,
            display::TrafficDensity density=display::TrafficDensity::high,int difficulty=1,bool play_entry=false);
    const std::string& debrief() const {return debrief_;}
    campaign::Performance performance() const;
    int difficulty() const {return difficulty_;}
    // A recorded PAL digital pad field: Cross confirms, Start pauses and
    // resumes, `restart` (R) restarts from the pause or result panel.
    void field(unsigned pad,bool restart=false);
    // A live field from the first game's controls (controls.hpp, docs/CONTROLS.md).
    void field(const PlayerInput&);
    // Debug tools (docs/DEBUG-TOOLS.md). Demo playback rebuilds a mission by
    // restarting it and feeding the recorded fields again; these expose the
    // little state that recording needs besides the input itself.
    void restart() {reset(false);}
    unsigned last_pad() const {return unsigned(last_pad_);}
    void set_last_pad(unsigned pad) {last_pad_=int(pad);}
    double presentation_extent() const {return presentation_extent_;}
    int fov_degrees() const {return fov_degrees_;}
    // The weapons editor: write ammunition counters (slot, value), keeping the
    // HUD's cannon and seeker counts in step, as a rearm does.
    void set_ammunition(const std::vector<std::pair<int,int>>& slots);
    // Identifies the mission and the settings that change its simulation, so a
    // recording is only played back where it can reproduce.
    std::string simulation_identity() const {return demo_identity(play_entry_,collision_.civilian_ship_collisions);}
    bool compatible_demo(const std::string& identity) const;
    // Select the recorded entry and contact rules, including when restoring live play.
    void select_demo_entry(const std::string& identity);
    // Display-only: widescreen side areas receive effects the original view
    // rejects (docs/DISPLAY.md). Never alters simulation or original effects.
    void set_presentation_extent(double extend) {presentation_extent_=extend>1?extend:1;}
    // GameplayView = auto: AI drawable flags and cadence, targeting and scans,
    // asteroid-field fragment lifetime and the civilian spawn cone follow the
    // displayed Hor+ view instead of the 4:3 one. No effect at 4:3 or in movies.
    void set_gameplay_follows_display(bool follow) {gameplay_follows_display_=follow;}
    // [Camera] FOVDegrees (0 = PAL projection). Presentation, and gameplay with GameplayView = auto.
    void set_civilian_collisions(bool enabled) {collision_.civilian_ship_collisions=enabled;}
    bool civilian_collisions() const {return collision_.civilian_ship_collisions;}
    void set_fov_degrees(int degrees) {fov_degrees_=degrees;}
    const CivilianRange& civilian_range() const {return civilian_range_;}
    display::TrafficDensity traffic_density() const {return traffic_density_;}
    // The car limits in use: ground, airborne.
    std::array<int,2> civilian_capacity() const {return scenario.civilians.capacity;}
    void report(std::ostream&) const;
    // Asteroid-field objects, for controlled verification harnesses only.
    std::vector<Asteroid>& asteroid_actors_for_checks() {return asteroids_.actors;}
};
} // namespace woj::mission
