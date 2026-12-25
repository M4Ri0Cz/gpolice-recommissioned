#pragma once
// The first G-Police port's debug tools in the sequel (docs/DEBUG-TOOLS.md):
// free camera, time-stop, HUD toggle, FOV presets, demo recording and the
// demo browser with its playback bar and spectator camera, the weapons
// (ammunition) editor and mission selection, with session bloom/shadow toggles.
//
// Demos rely on the sequel being deterministic: a mission restarted with
// Session::restart and fed the same fields reproduces itself. The tools keep a
// journal of every simulated field since the mission (re)started; a recording
// saves that journal with the clip's start and end, and playback rebuilds the
// mission from it.
#include "controls.hpp"
#include "render.hpp"
#include "session.hpp"
#include "campaign_profile.hpp"
#include <chrono>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace woj::debug {

// One simulated field: the input, the previous field's pad (for button edges),
// the gameplay view that GameplayView = auto uses, and any weapons-editor
// change applied just before it.
struct Entry {
    mission::PlayerInput in;
    unsigned last_pad=0;
    double extent=1;
    int fov=0;
    std::vector<std::pair<int,int>> ammo;
};
struct Demo {
    std::string mission, identity, title, created;
    std::size_t clip_start=0, clip_end=0;
    std::vector<Entry> entries;
    std::filesystem::path path;
    double seconds() const {return double(clip_end-clip_start)/50;}
};
std::string demo_text(const Demo&);
std::optional<Demo> parse_demo(std::string_view text,std::string& error,bool allow_empty=false,std::size_t max_fields=50u*60*60*24);
// $XDG_DATA_HOME/gpolice-woj/demos, else ~/.local/share/gpolice-woj/demos.
std::filesystem::path demo_directory();

// The sequel's 30 story and 15 bonus selections, as ./play numbers them.
struct MissionChoice { const char* kind; int number; const char* title; };
const std::vector<MissionChoice>& mission_choices();

// Original-style campaign checkpoints: the last successfully completed story mission.
// No flight state, input journal, settings, or memory-card data is stored.
inline constexpr int campaign_slot_count=4;
struct SavedGame {
    int completed=1;
    std::string created;
    std::optional<campaign::Profile> profile;
    int next_mission() const {return profile?profile->selected_story:(completed<30?completed+1:30);}
    campaign::Profile effective_profile() const;
};
bool campaign_save_available(const mission::Session&,std::string_view kind,int number);
std::filesystem::path save_directory();
std::filesystem::path save_slot(int slot);
std::string save_text(const SavedGame&);
SavedGame parse_save(std::string_view);
SavedGame read_save(const std::filesystem::path&);
void write_save(const std::filesystem::path&,const SavedGame&);

class DebugTools {
public:
    struct Host {
        // Leave this process and start another mission at its briefing.
        std::function<void(const MissionChoice&)> launch_mission;
        // Menu-origin campaign results return to their active main menu.
        std::function<void()> continue_campaign;
        std::function<void(const std::filesystem::path&)> launch_save;
        std::function<campaign::Profile()> current_profile;
        std::filesystem::path assets;
        std::string kind="story";
        int number=1;
        // Session and renderer field of view, in [Camera] FOVDegrees degrees (0 = PAL).
        std::function<void(int)> set_fov;
        // Toggle bloom (docs/BLOOM.md): switches the renderer's bloom for the
        // session and returns the new state, or nothing when bloom is off in
        // the settings or unavailable.
        std::function<std::optional<bool>()> toggle_bloom;
        std::function<std::optional<bool>()> toggle_shadows;
    };
    DebugTools(const controls::Settings&,mission::Session&,mission::MissionAudio&,std::string mission_key,int fov,Host);
    ~DebugTools();
    // Which context Controls should read this field.
    controls::Context context(mission::Screen,const controls::Controls&) const;
    // True while a debug panel or the demo bar has the mouse.
    bool owns_pointer() const {return list_!=List::none || pointer_held_;}
    struct FieldResult { bool quit=false, jumped=false, simulated=false; };
    // One 50 Hz field. Handles the debug actions, the open panel, playback,
    // time-stop and quitting, and calls Session::field when the game advances.
    FieldResult field(controls::Controls&,controls::FieldInput&,const controls::Controls::Navigation&,
                      const mission::Renderer&,bool focused);
    // Once per drawn frame, before Renderer::frame: catch-up work for seeks,
    // free-camera movement and everything the panel shows.
    bool frame(controls::Controls&,mission::Panel&);   // true: the simulation jumped
    bool hud_hidden() const;
    bool camera_active() const {return camera_.has_value();}
    bool time_stopped() const {return time_stopped_;}
    bool recording() const {return record_start_.has_value();}
    std::size_t journal_size() const {return journal_.size();}
    // Finish a recording (on quitting or a mission change).
    void finish();
    std::vector<std::string> take_notes();
    std::string state() const;      // for --controls-log: "freecam timestop rec play:123"
private:
    enum class List { none, weapons, browser, levels, save, load, overwrite, notice };
    void refresh_saves();
    void save_game(int slot);
    std::array<std::optional<SavedGame>,campaign_slot_count> saves_;
    std::array<std::string,campaign_slot_count> save_labels_;
    int overwrite_slot_=0;
    List campaign_parent_=List::save;
    bool save_succeeded_=false;
    std::string campaign_message_;
    bool campaign_open() const {return list_==List::save || list_==List::load || list_==List::overwrite || list_==List::notice;}
    void campaign_back();
    void campaign_notice(bool success,std::string message);
    struct Camera { mission::Vec3 eye; double yaw=0, pitch=0; };
    struct Playback {
        Demo demo;
        std::size_t position=0;     // next entry to feed
        bool paused=false, bar=true;
        int view=0;                 // 0 recorded, 1 cockpit, 2 chase
        double look_yaw=0, look_pitch=0;
        std::vector<Entry> live;    // the live journal, rebuilt on exit
        bool live_hud=true;
        std::string live_identity;
    };
    void toast(std::string);
    void journal(const mission::PlayerInput&,unsigned last_pad);
    void simulate(const Entry&);     // feeds one recorded field to the session
    void begin_catch_up(std::size_t target,bool restart);
    void start_recording();
    void stop_recording(bool announce=true);
    void open_list(List);
    void close_list();
    void list_field(controls::Controls&,controls::FieldInput&,const controls::Controls::Navigation&,const mission::Renderer&);
    void activate_row(int row);
    void playback_field(controls::Controls&,controls::FieldInput&,const mission::Renderer&);
    void start_playback(Demo);
    void stop_playback();
    void seek(long fields);
    void set_fov(int degrees);
    void refresh_demos();
    controls::Settings settings_;
    mission::Session& s_;
    mission::MissionAudio& audio_;
    std::string mission_key_;
    int base_fov_=0, fov_=0;
    Host host_;
    std::vector<Entry> journal_;
    std::vector<std::pair<int,int>> pending_ammo_;
    std::optional<std::size_t> record_start_;
    std::optional<Camera> camera_;
    bool time_stopped_=false, hud_visible_=true, pointer_held_=false;
    int camera_speed_=30000;
    List list_=List::none;
    int selected_=0, first_=0;
    std::vector<int> ammo_edit_;     // pending weapons-editor values
    std::vector<Demo> demos_;        // browser rows (header only)
    std::optional<Playback> playback_;
    // Catch-up: rebuilding the mission to `catch_target_` fields of `catch_source_`.
    const std::vector<Entry>* catch_source_=nullptr;
    std::size_t catch_done_=0, catch_target_=0;
    bool catching_up_=false, catch_pause_after_=false;
    std::string toast_;
    std::chrono::steady_clock::time_point toast_until_{}, last_frame_{};
    std::vector<std::string> notes_;
    int bar_hover_=-1;
    bool dragging_=false;
};

} // namespace woj::debug
