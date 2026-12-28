#pragma once
#include <string_view>
#include <unordered_map>
#include "world.hpp"
#include "city_visibility.hpp"
#include "asteroid.hpp"
#include "scenario.hpp"
#include "effects.hpp"
#include "player_view.hpp"
#include "cockpit_lighting.hpp"
#include "field_of_view.hpp"
#include "transient_light.hpp"
#include "target_scan.hpp"
#include "radar.hpp"
#include "fragments.hpp"
#include "destruction_feedback.hpp"
#include "display_layout.hpp"
#include "flight_motion.hpp"
#include "graphics.hpp"
#include "hud_phosphor.hpp"
#include "fonts.hpp"
#include "hud_letters.hpp"
#include "hud_emblems.hpp"
#include "view_depth.hpp"
#include "shadows.hpp"
#include "palette_gamma.hpp"
#include "remaster_effects.hpp"
#include "restored_effects.hpp"
#include "surface_marks.hpp"
#include <functional>
#include <SDL.h>
#include <SDL_opengl.h>
#include <array>
#include <optional>
#include <filesystem>
#include <map>
#include <tuple>
#include <memory>
#include <string>

namespace woj::mission {
enum class Screen { briefing, flight, training, pause, result };
struct Explosion { Vec3 origin; double radius; unsigned start; unsigned duration_ms=640, delay_ms=0; };
struct Panel {
    static constexpr float menu_opacity=.25f;
    Screen screen = Screen::flight;
    std::string title, briefing, radio, tutorial;
    // Panel instructions. Replays keep the PAL pad wording; live play shows
    // the configured keys or controller buttons (docs/CONTROLS.md).
    struct Hints {
        std::string briefing="X / Enter   Start mission", training="X   Continue",
                    pause="Enter   Resume     R   Restart",
                    result="R   Fly again     Esc   Exit", movie_result="R   Play again     Esc   Exit";
    } hints;
    // What the disc's @01..@08 tutorial tokens print (Cross, Triangle, Square,
    // Circle, R1, L1, R2, L2). The defaults are the keys before 27 November 2026.
    std::array<std::string,9> button_names{"","X","S","Z","C","D","A","E","Q"};
    // Live play: the panel instructions as clickable items ("Enter  Start
    // mission"), drawn in place of `hints` when not empty. `action` is the
    // host's (controls::Action); `hover` is the item under the pointer.
    struct Item { std::string key, text; int action=0; };
    std::vector<Item> items;
    int hover=-1;
    // Debug tools (docs/DEBUG-TOOLS.md); presentation only, set by the host.
    // `camera` replaces the player's view (free camera, demo spectator); the
    // player's craft is then drawn and the cockpit is not.
    std::optional<SceneView> camera;
    bool editor_view=false;
    bool hud_hidden=false, cockpit_hidden=false;
    struct DebugList {
        std::string title, footer;
        std::vector<std::string> rows;
        std::vector<bool> dim;      // rows shown greyed (not selectable)
        int selected=-1, first=0;   // `first` is the top visible row
    };
    std::optional<DebugList> debug_list;
    // Original front-end presentation over native PC saves (docs/SAVES.md).
    struct Campaign {
        enum class Phase { slots, overwrite, success, error };
        Phase phase=Phase::slots;
        bool saving=false;
        int selected=0, choice=0;
        std::array<std::string,4> slots;
        std::vector<std::string> details;
        std::string message, back_key, select_key;
    };
    std::optional<Campaign> campaign;
    struct Frontend {
        struct Text {std::string text;float x=0,y=0;bool large=false;unsigned colour=0xffffff;bool credits=false;float clip_top=0,clip_bottom=256;fonts::Auxiliary auxiliary=fonts::Auxiliary::count;float tracking=0;
                     float size=0;}; // settings pages only: 0 is 12, or 18 when large
        struct Box {float x=0,y=0,w=0,h=0;bool selected=false;};
        struct Fill {float x,y,w,h;unsigned colour;float alpha;};
        std::vector<Fill> fills;
        struct Hit {int action=0;float x=0,y=0,w=0,h=0;};
        std::filesystem::path assets;
        int image=272;
        int preview_model=0;
        int preview_group=0;
        int preview_depth=14000;
        float preview_angle=0;
        bool prompts=true,root=false,settings_page=false;
        std::string back_key,select_key;
        std::vector<Text> text;
        std::vector<Box> boxes;
        std::vector<Hit> hits;
    };
    std::optional<Frontend> frontend;
    struct DemoBar { double position=0, total=0; bool paused=false; int hover=-1; std::string label; };
    std::optional<DemoBar> demo_bar;
    std::vector<std::string> debug_status;   // short lines at the top left ("REC 0:12", "TIME STOPPED")
    bool gp1_layout=false;
    std::string custom_debrief;
    bool first_game_hud(PlayerVehicle vehicle) const {
        return gp1_layout && (vehicle==PlayerVehicle::havoc || vehicle==PlayerVehicle::venom);
    }
    std::vector<std::string> weapon_names;
    int radio_speaker = 0;
    unsigned elapsed_fields = 0;
    std::size_t world_region = 0;
    const std::vector<DebrisSlot>* debris = nullptr;
    const CollisionData* collision = nullptr;
    const std::vector<Asteroid>* asteroids = nullptr;
    SpaceDust space_dust;
    CityLampClock city_lamps;
    std::vector<Explosion> explosions;
    std::vector<TransientLight> lights;
    std::vector<MeshEffect> effects;
    std::vector<Fragment> fragments;
    std::map<int,std::array<int,4>> craft_glow_scales;
    unsigned effect_random=0;
    // Serials for weapon effects' remastered forms (MeshEffect::fx_serial).
    // Presentation only: separate from effect_random, so the original sequence is untouched.
    std::uint32_t fx_serial=0;
    // The launch puffs, the Raptor's flame and the shell casings: their own random
    // sequence, serials and clocks. Presentation only.
    RestoredEffects restored;
    // World contacts that leave a bullet hole or a burn mark (surface_marks.hpp),
    // newest last and at most 256; mark_serial counts them. Presentation only.
    std::vector<MarkHit> marks;
    std::uint32_t mark_serial=0;
    // The EPP's and the BBQ-BOMB's contacts whose remastered form is more than
    // a shape of the original (docs/WEAPON-EFFECTS.md#epp), newest last, kept
    // for two seconds; energy_serial counts them. Presentation only.
    std::vector<EnergyContact> energy_contacts;
    std::uint32_t energy_serial=0;
    CameraShake camera_shake;
    DestructionFlash destruction_flash;
    int dock_flash_start=-1;
    // Widescreen (Hor+) side-area presentation. Effects the original 4:3
    // classification would not create are kept here with their own random
    // sequence and budget, so the original lists, effect_random, camera shake
    // and the AI view built from it are unchanged. Empty at 4:3.
    std::vector<MeshEffect> wide_effects;
    std::vector<Fragment> wide_fragments;
    std::vector<TransientLight> wide_lights;
    unsigned wide_random=0;
    unsigned wide_spawned=0;  // diagnostic: side-area effects and fragments created so far
    CameraShake wide_shake;   // renderer only; never feeds the simulation view
    bool external = false;
    int tracked = -1;
    double scan = 0;
    UrbanRadar radar;
    TargetScan target_scan;
    TargetHitFeedback target_hit;
};
SceneView scene_view(const Flight&,bool external,const std::optional<CameraView>& scripted,int shake_yaw=0,int shake_pitch=0);
// Display presentation chosen by GPoliceWOJ.ini. The default reproduces
// source99 exactly: a centred 4:3 frame and one-pixel HUD lines.
struct Presentation {
    bool widescreen=false;     // AspectRatio=auto
    bool scaled_lines=false;   // HUD.LineWidth=scaled
    bool completed_cockpit=false; // Display.Cockpit=completed; source99 draws the PAL cockpit alone
    int fov_degrees=0;            // Camera.FOVDegrees, 70..90; 0 is the PAL projection
    bool full_detail=false;       // Graphics.FullDetail: orbital scenery keeps its nearest model (docs/FULL-DETAIL.md)
    bool hd_instruments=false;    // direct renderer fixtures use source99 until a launch profile is applied
    int phosphor_intensity=75;
};
class Monitor;
struct CockpitPose {
    PlayerVehicle vehicle;
    int bank,height;
    steering::Matrix body;
};
struct WorldReadback {
    std::array<double,16> projection{}, view{};
    std::function<void()> read_depth;
};

class Renderer {
    Monitor* monitor_=nullptr;
    bool window_msaa_=false;
    struct Sprite { GLuint name; int width, height; };
    const WorldData& world_;
    PaletteGamma gamma_;
    // [Graphics] Effects = low (docs/WEAPON-EFFECTS.md).
    mutable RemasterEffects remaster_;
    // Bullet holes and burn marks: part of Effects = low and medium
    // (docs/MARKS-DESIGN.md). The frame's region, clock and faces for both passes.
    mutable SurfaceMarks marks_;
    mutable SurfaceMarks::Frame marks_frame_;
    // Effects = low and medium: where each cannon or laser world hit stands on
    // the surface (MeshEffect::on_surface), found once per hit while its
    // layers last, and the frame's city surface to find it on
    // (docs/MARKS-DESIGN.md#spike-on-surface).
    struct SurfaceAnchor {Vec3 from{},at{},normal{};std::uint64_t frame=0;bool found=false;signed char around=-1;};   // normal: the surface's; around: surface_around(), -1 not asked yet
    mutable std::unordered_map<std::uint32_t,SurfaceAnchor> surface_anchors_;
    mutable marks::Surface effects_surface_;
    mutable std::uint64_t anchor_frame_=0;
    bool anchor_trace_=false;
    Vec3 surface_anchor(const MeshEffect&) const;
    bool surface_around(const MeshEffect&) const;
    // How far the presented moment is behind the current field, in fields
    // (frame interpolation); the remastered effects move on that clock.
    double present_lag_=0;
    SDL_Window* window_;
    std::map<int, Sprite> textures_;          // nearest, as uploaded; the HUD always uses these
    // [Graphics] TextureFilteringMode copies of the world textures, swapped in
    // for the 3D scene only. Empty with Nearest. See docs/GRAPHICS.md.
    std::map<int, Sprite> scene_textures_;
    display::TextureFiltering filtering_=display::TextureFiltering::nearest;
    std::unique_ptr<SceneTarget> target_;     // [Graphics] AntiAliasing; null = off
    // Crisp anisotropic sampling and/or radial view distance; null when the
    // scene needs neither and stays fixed function (graphics.hpp).
    std::unique_ptr<SceneShader> scene_shader_;
    FlightMotion motion_;
    bool using_motion_=false;
    mutable FlightMotion::Matrix object_motion_{};
    void motion_world() const;
    void motion_object(const void*,const MotionPose&) const;
    MotionPose actor_motion(const MissionActor&,const Flight*) const;
    ViewRange view_range_{};                  // [Camera] ViewDepth; the default is the PAL range
    std::vector<ViewRange> dome_ranges_;     // Furthest by region, view_range_ holds the widest for traffic
    display::Haze haze_=display::Haze::original; // [Graphics] Haze in effect (docs/HAZE.md)
    mutable SceneShader::Haze haze_frame_{};
    int haze_strength_=display::default_haze_strength;
    std::vector<std::string> graphics_notes_;
    std::unique_ptr<StencilShadows> shadows_;
    mutable bool shadow_collect_=false, shadow_only_=false, transparent_replay_=false;
    mutable bool defer_blended_=false;   // Effects = medium: blended world draws wait for the light pass
    // View culling of models and of the city during shadow collection
    // (docs/VIEW-CULLING.md). capture_only_ hands a mesh's opaque ranges to
    // the shadow collector without lighting or drawing it.
    bool view_culling_=true;
    mutable bool capture_only_=false, skip_capture_=false;
    // Cockpit shadows (docs/SHADOWS.md#cockpit-shadows): while the cockpit is
    // drawn, its opaque ranges go to the cockpit pass; painter marks the
    // completed hull and backdrop, drawn without depth.
    mutable bool cockpit_capture_=false, cockpit_painter_=false;
    mutable std::unordered_map<const WorldMesh*,float> mesh_radius_;
    bool outside_view(const WorldMesh&) const;
    mutable std::uint64_t shadow_owner_=0;
    mutable int shadow_category_=0;
    mutable Vec3 shadow_origin_{};
    mutable std::vector<std::function<void()>> shadow_effects_;
    void release_scene_textures();
    // [Bloom] (docs/BLOOM.md): R8 texel masks for catalogued textures, the
    // strength and the session switch (debug Toggle bloom).
    std::vector<GLuint> emission_masks_;
    int bloom_strength_=0;
    int blur_intensity_=100;
    bool bloom_switch_=true;
    struct BloomCatalogue { int matched=0, different=0, masked=0; } bloom_catalogue_{};
    void release_emission();
    void register_emission(const Sampling&);
    // Surface shading, developer switches only (docs/SURFACE-SHADING.md).
    // surface_other_: with WOJ_SURFACE_ALTERNATE, the program of the other
    // state, swapped with scene_shader_ every N game frames. Each world
    // texture's class goes to the surface program's per-texture records.
    std::unique_ptr<SceneShader> surface_other_;
    bool surface_state_=true;          // WOJ_SURFACE_ALTERNATE: scene_shader_ is the state-1 program
    std::uint64_t surface_frames_=0;
    bool high_effects_=false;   // Effects = high asked for and drawn
    unsigned surface_elements_=0;      // SURFACE_* drawn (none at stage 0)
    // The map light (docs/SURFACE-SHADING.md#lamps): drawn this frame, that is
    // asked for, its cache loaded, and not in WOJ_SURFACE_ALTERNATE's state 0.
    bool map_light_=false;
    bool lamps_now() const {return map_light_ && surface_state_;}
    // The Effects level this renderer can draw, 0 to 3, and why it is not the one asked for.
    int effects_level(display::Effects,std::string& why) const;
    void register_surface();
    void smoke_begin(const Panel& p) const;
    std::array<int,4> smoke_box(const MeshEffect&,const WorldMesh&,unsigned age) const;
    float smoke_fade(const MeshEffect&,int model,const WorldMesh&,unsigned age) const;
    mutable int smoke_depth_=0;      // this frame's depth copy: 0 not asked yet, 1 bound, -1 none
    mutable std::array<int,4> smoke_area_{};   // the part of the screen it covers (x0, y0, x1, y1)
    mutable GLint smoke_viewport_[4]{};
    mutable GLdouble smoke_view_[16]{},smoke_projection_[16]{};
    void surface_from(bool orbit) const;   // the light on painted metal, for this frame's view
    void each_scene_shader(const std::function<void(SceneShader&)>&);
    // WOJ_SURFACE_TIMERS=1: GL_TIME_ELAPSED queries around the world's
    // drawing, from the start of the scene pass to the cockpit, read a few
    // frames later without waiting.
    struct WorldTimer {
        static constexpr int queries=8;
        bool on=false, open=false;
        GLuint query[queries]{};
        int state[queries]{};
        unsigned head=0, tail=0;
        double latest_ms=-1; int latest_state=-1; bool fresh=false;
        void (APIENTRY* GenQueries)(GLsizei,GLuint*)=nullptr;
        void (APIENTRY* DeleteQueries)(GLsizei,const GLuint*)=nullptr;
        void (APIENTRY* BeginQuery)(GLenum,GLuint)=nullptr;
        void (APIENTRY* EndQuery)(GLenum)=nullptr;
        void (APIENTRY* GetQueryObjectiv)(GLuint,GLenum,GLint*)=nullptr;
        void (APIENTRY* GetQueryObjectui64v)(GLuint,GLenum,GLuint64*)=nullptr;
    };
    mutable WorldTimer world_timer_;
    void world_timer_begin() const;
    // The end of the world in the scene pass: later draws (the cockpit) are
    // outside the world, and the world timer stops.
    void world_end() const;
    // Cockpit screens and lamps (bloom catalogue kind cockpit): an alpha mask
    // of each texture's lit texels, sampled like the scene textures, for every
    // renderer tier with or without bloom. The cockpit shadow pass leaves those
    // texels unshaded (docs/SHADOWS.md#cockpit-shadows).
    std::unordered_map<int,GLuint> cockpit_lit_;
    void register_cockpit_lit(const Sampling&);
    int viewport_[4]{};
    Presentation presentation_{};
    DisplayLayout layout_{};
    int screen_offset_x_=0,screen_offset_y_=0;
    double fov_=1; // [Camera] FOVDegrees scale for this frame; 1 is the PAL projection (field_of_view.hpp)
    // Moves a point projected with the PAL distance to where the wider FOV shows it.
    // HUD markers stay in whole canvas units, as the original draws them.
    std::array<int,2> fov_point(int x,int y,bool space) const {
        if(fov_==1)return {x,y};
        const double cx=space?256:160;
        return {int(std::lround(cx+(x-cx)/fov_)),int(std::lround(128+(y-128)/fov_))};
    }
    float hud_line_width_=1, tracer_line_width_=2;
    bool asteroid_extended_visible(const Asteroid&) const;
    unsigned animation_ms_=0, animation_step_=1;
    unsigned material_frame(unsigned period, unsigned count) const {
        const unsigned frame=(animation_ms_/period)%count;
        return animation_step_ ? frame-frame%animation_step_ : 0;
    }
    mutable bool scene_lighting_=false;
    mutable const CityLampClock* lamp_clock_=nullptr;
    mutable ScriptLighting::Colour ambient_{},sun_{};
    mutable std::array<double,16> light_view_{};
    mutable std::array<int,3> model_fill_{};
    mutable std::uint16_t asteroid_tint_=0;
    mutable LocalLight model_local_{},model_local_extra_{};
    mutable std::vector<std::pair<steering::Vector,CraftLight>> scene_points_;
    struct LitMesh {
        struct LightOrigin {
            steering::Vector position;
            bool horizontal,pavement;
            std::array<LocalLight,2> lights{};
        };
        std::vector<LightOrigin> origins;
        std::vector<std::size_t> group_origin;
        std::vector<std::pair<steering::Vector,CraftLight>> points;
        decltype(CityLampClock::gain) lamp_gains{};
        ScriptLighting::Colour ambient{},sun{};
        bool scripted=false,dirty=true;
        GLuint colour_buffer=0;
        // Recomputed vertex runs [first,end) since the last upload. Once the
        // buffer holds every colour, only these runs are sent again.
        std::vector<std::pair<std::size_t,std::size_t>> dirty_runs;
        std::size_t uploaded=0;
        std::vector<std::array<LocalLight,2>> group_lights;
        // Visible-only lighting: 1 when a group's colours match the last light
        // state this cache saw. Off-view groups may fall behind and are relit
        // before they are drawn again.
        std::vector<unsigned char> group_current;
        std::size_t stale_groups=0;
        std::vector<std::array<float,3>> colours;
        // The map light only (lit_lamps_): per group, the lamps each corner
        // takes before flicker, worked out once (ground with both slots free
        // of moving lights; placed pieces always), the flicker channels they
        // use and the gains those channels had when the group was last lit.
        struct CornerGroup {
            bool ready=false;
            std::uint32_t channels=0;
            std::vector<std::uint32_t> first;   // per vertex of the group, then the end
            std::vector<std::int32_t> lamp;     // ground: index in the region's table; pieces: slot 0 or 1
            std::vector<std::uint8_t> strength; // weighted (ground) or measured (pieces) strength
        };
        std::vector<CornerGroup> corner_groups;
        std::vector<std::uint64_t> gain_key;
    };
    mutable std::map<const WorldMesh*,LitMesh> lit_city_;
    // The map light's own caches, so WOJ_SURFACE_ALTERNATE's state 0 keeps
    // today's (lit_city_) exactly and neither state relights the other's.
    mutable std::map<const WorldMesh*,LitMesh> lit_lamps_;
    // WOJ_SURFACE_TRACE=1: counts for the map light, printed every 100 frames.
    struct LampTrace {
        bool on=false;
        std::uint64_t centre=0,centre_same=0,origin=0,origin_same=0,pool_capped=0;
        std::uint64_t groups_built=0,groups_relit=0,groups_reused=0,vertices_lit=0;
        std::uint64_t shared=0,shared_differ=0;
        // Placed-piece corners: the added light (0..255, channel mean, no flicker)
        // with today's stored lamps, with the corner's strength and the stored
        // direction (the lit path) and with the corner's own strength and angle.
        std::uint64_t piece_vertices=0;double piece_today=0,piece_lit=0,piece_angle=0;
        std::map<std::tuple<const void*,int,int,int>,std::uint64_t> corners; // region table, corner -> its lamps' hash
        std::uint64_t frames=0;
    };
    mutable LampTrace lamp_trace_;
    void print_lamp_trace() const;
    void build_corners(const WorldMesh&,std::size_t group_index,LitMesh::CornerGroup&) const;
    void light_origin(LitMesh::LightOrigin&) const;
    // corners: the map light (lit_lamps_ caches only).
    void light_colours(const WorldMesh&,std::vector<std::array<float,3>>&,LitMesh* cache=nullptr,
                       const std::vector<CityVertexRange>* needed=nullptr,bool corners=false) const;
    CityPath city_path_=CityPath::from_environment();
    SteeringTables space_math_;
    std::map<const WorldMesh*,CityVisibility> city_visibility_;
    mutable bool city_visibility_reported_=false;
    mutable CityFrameStats city_stats_{};
    struct FaceRun { unsigned first,end;bool translucent; };
    std::map<const WorldMesh*,std::vector<FaceRun>> region_faces_;
    std::map<const WorldMesh*,GLuint> region_buffers_;
    std::vector<GLushort> legacy_indices_;
    PFNGLDRAWRANGEELEMENTSPROC draw_range_=nullptr;
    PFNGLGENBUFFERSPROC gen_buffers_=nullptr;
    PFNGLBUFFERDATAPROC buffer_data_=nullptr;
    PFNGLBUFFERSUBDATAPROC buffer_sub_data_=nullptr;
    PFNGLBINDBUFFERPROC bind_buffer_=nullptr;
    PFNGLBLENDEQUATIONPROC blend_equation_=nullptr;
    PFNGLBLENDCOLORPROC blend_colour_=nullptr;
    PFNGLDELETEBUFFERSPROC delete_buffers_=nullptr;
    void mesh(const WorldMesh&,const std::vector<std::array<float,3>>* colours=nullptr,
              const WorldRegion* region=nullptr,const std::set<CollisionData::PlacementKey>* removed=nullptr,
              const CockpitLight* cockpit=nullptr,const std::vector<CityVertexRange>* visible=nullptr) const;
    void gate_field(const WorldRegion&,int region,const CollisionData&,Vec3 eye,int range) const;
    void urban_instruments(const Scenario&,const Flight&,const Panel&) const;
    void urban_radar(const UrbanRadar&) const;
    void orbital_hud(const Scenario&,const Flight&,const Panel&) const;
    void flight_instruments(const Scenario&, const Flight&, const Panel&) const;
    void hud(const Scenario&, const Flight&, const Panel&,bool colour_pass=true) const;
    mutable HudPhosphor phosphor_;
    void scene(const Scenario&,const Flight&,const Panel&) const;
    void cockpit(const CockpitPose&) const;
    void actor_mesh(const MissionActor&,const Flight* player,int clock) const;
    void craft_glows(const MissionActor&,const std::array<int,4>&,unsigned clock) const;
    void player_jets(const Panel&,PlayerVehicle,const GLdouble pose[16]) const;
    void sprite(int id,float x,float y,float w,float h,bool mirror=false) const;
    void region(int id,float x,float y,float w,float h,float u,float v,float du,float dv) const;
    void region(const Sprite& tex,float x,float y,float w,float h,float u,float v,float du,float dv) const;
    mutable HudLetters hud_letters_;
    mutable HudEmblems hud_emblems_;
    void hud_letter(unsigned char, int page, float x,float y,float w,float h,int u,int v,int sw,int sh) const;
    void instrument_text(std::string_view text,int x,int y,bool right=false) const;

    std::array<float,256> panel_advances_{};
    float label_advance(unsigned char) const;
    float label_width(std::string_view) const;
    void label(const std::string&,float x,float y) const;
    float paragraph(const std::string&, float x,float y,float width) const;
    mutable std::array<std::string,9> button_names_{"","X","S","Z","C","D","A","E","Q"}; // from Panel, for paragraph()
    // text_gain: the interface bloom gain of the text that follows (graphics.hpp).
    void panel(float x,float y,float w,float h,float text_gain=SceneShader::menu_gain) const;
    std::vector<std::array<float,4>> panel_item_boxes(const Panel&) const; // x, y, w, h in HUD units
    void panel_items(const Panel&) const;
    void debug_overlays(const Panel&) const;
    bool frontend_ready_=false,remastered_fonts_=false,remastered_menu_fonts_=false;
    bool menu_fonts_available_=false;
    std::map<int,Sprite> alternate_menu_fonts_;
    void load_fonts(const std::filesystem::path&,bool hd_hud_fonts);
    void picture_caption(int id) const;
    void auxiliary_text(fonts::Auxiliary,std::string_view,float x,float y,float step,float height,bool right=false,bool hud=false) const;
    int menu_image_id_=-1,menu_image_width_=0,menu_image_height_=0;
    std::filesystem::path menu_image_path_;
    struct PreviewMesh {WorldMesh mesh;unsigned scale=256;};
    std::filesystem::path preview_path_;
    std::map<int,PreviewMesh> preview_models_;
    std::map<int,Sprite> preview_textures_;
    std::map<int,unsigned> preview_blends_;
    void frontend_model(const std::filesystem::path&,int group,int model,bool briefing,float angle,int depth=14000,bool clip_to_panel=false);
    void frontend_page(const Panel::Frontend&);
    void load_frontend(const std::filesystem::path&);
    void campaign_page(const Panel::Campaign&);
    bool menu_backdrop(const std::filesystem::path&,int picture);
    bool hd_menu_art_=true;
    std::filesystem::path frontend_assets_,menu_art_source_,menu_art_pack_;
    int menu_art_id_=-1,menu_art_level_=-1,menu_art_width_=0,menu_art_height_=0;
    bool settings_font_ready();
    void settings_text(std::string_view,float x,float y,float size) const;
    void frontend_text(std::string_view,float x,float y,bool heading=false,float clip_top=0,float clip_bottom=256,float tracking=0) const;
    float frontend_paragraph(std::string_view,float x,float y,float width,int lines=5) const;
    std::array<double,2> hud_point(int window_x,int window_y) const;
public:
    Renderer(SDL_Window*, const WorldData&, const std::filesystem::path& hud,int gamma=0,bool hd_hud_fonts=true,
             bool frontend_only=false,const std::function<void()>& service={});
    void set_menu_fonts(bool enhanced);
    bool has_font_pack() const {return menu_fonts_available_;}
    ~Renderer();
    void space_environment(Vec3 eye, double yaw, double pitch, double roll,
                           const std::vector<DebrisSlot>* debris=nullptr,
                           const std::vector<Asteroid>* asteroids=nullptr,const steering::Matrix* basis=nullptr,
                           const SpaceDust* dust=nullptr) const;
    void use_monitor(Monitor& monitor) {monitor_=&monitor;}
    void menu_frame(const Panel&,const SDL_Point* cursor=nullptr);
    CockpitPose cockpit_pose(const Flight&) const;
    // Remastered flight blur (docs/FRONTEND-BLUR.md). prepare_motion reports
    // whether this context can draw it. record_shutter_open keeps the poses at
    // the start of the exposure; motion_frame draws the presented pose with
    // motion vectors and the trail gather. rotation_share (0..1) is how much
    // of the camera's own turn across the exposure blurs the picture.
    bool prepare_motion();
    void record_shutter_open(const Scenario&,const Flight&,const Panel&);
    void motion_frame(const Scenario&,const Flight&,const Panel&,float rotation_share,const SDL_Point* cursor);
    // One Remastered-blur frame before flight, discarded (docs/FRAME-RATE.md#first-flight-frame).
    void warm_motion(const Scenario&,const Flight&,const Panel&);
    void frame(const Scenario&,const Flight&,const Panel&,const SDL_Point* cursor=nullptr,WorldReadback* world=nullptr);
    std::array<double,2> frontend_point(int window_x,int window_y) const;
    int frontend_hit(const Panel::Frontend&,int window_x,int window_y) const;
    float frontend_width(std::string_view,bool heading=false,float tracking=0) const;
    // [Overlay] ShowFPS: the first game's counter, drawn after frame() over the
    // top right of the game picture as white pixels (fps_counter.hpp).
    // The live loop draws it during flight only; replays never do.
    void fps_counter(std::string_view label) const;
    // Mouse menus (docs/CONTROLS.md). The panel item under a window-coordinate
    // point, or -1; and the GP1 target cursor drawn at that point over the
    // whole picture, sized with the 4:3 frame.
    int panel_item_at(const Panel&, int window_x, int window_y) const;
    // Debug overlays: what a window point is over. kind: 0 none, 1 list row
    // (index), 4 campaign row/choice, 5 campaign Back, 6 campaign Select; 2 demo-bar button (0 start, 1 back, 2 play/pause, 3 forward,
    // 4 end, 5 close), 3 the demo timeline (fraction 0..1).
    struct DebugHit { int kind=0, index=-1; double fraction=0; };
    DebugHit debug_hit(const Panel&, int window_x, int window_y) const;
    static constexpr int debug_list_rows=15;
    void pointer(int window_x, int window_y) const;
    void capture(const std::filesystem::path&) const;
    void set_presentation(const Presentation& p) {presentation_=p;}
    // Live preview for original Screen Adjust, in 512x256 source raster units.
    // Scene, HUD and menu viewports move together; pointer positions remain
    // physical window coordinates and hit testing uses the shifted frame.
    void set_screen_offset(int x,int y) {
        screen_offset_x_=std::clamp(x,-10,10);screen_offset_y_=std::clamp(y,-10,10);
    }
    // [Graphics] AntiAliasing and TextureFilteringMode, with the first game's
    // meaning (docs/GRAPHICS.md). Needs the window's context to be current.
    // Without this call the renderer keeps source99's nearest sampling and no
    // anti-aliasing. A mode the driver cannot provide falls back with a note.
    // The view range ([Camera] ViewDepth, docs/VIEW-DEPTH.md) is set here too,
    // because a radial range needs the scene shader. Without a shader (no
    // GLSL 1.10) a radial range keeps its distances but fades by eye depth.
    // Atmospheric haze also needs the scene shader; without it the PAL
    // gradient (original) is used and a note says so.
    // [Bloom] Enabled and Strength (docs/BLOOM.md) are set here too: bloom
    // needs the scene shader and an offscreen target. Unavailable bloom adds a
    // note and the game runs without it.
    // effects: the level set_effects will apply. Its surface elements decide
    // the scene program (docs/SURFACE-SHADING.md#program); left out, no level's
    // element beyond the map light is drawn.
    void set_graphics(display::AntiAliasing,display::TextureFiltering,ViewRange={},display::Haze=display::Haze::original,
                      bool bloom=false,int bloom_strength=0,const std::function<void()>& service={},
                      display::Effects effects=display::Effects::original);
    // True when bloom was requested and is available.
    bool bloom() const {return target_ && target_->bloom() && scene_shader_ && scene_shader_->features().bloom;}
    int bloom_strength() const {return bloom_strength_;}
    void set_map_effects(unsigned step,bool flare) {
        animation_step_=step;
        if(bloom())target_->set_lens_flare(flare);
    }
    // [Graphics] BlurIntensity, 10..100: how long the Remastered trails are.
    void set_blur_intensity(int percent) {blur_intensity_=percent;}
    // Session switch, as the first game's Toggle bloom; the strength is kept.
    void set_shadows(const display::Settings&);
    std::optional<bool> toggle_shadows() {
        if(!shadows_)return {};
        const bool enabled=shadows_->toggle();
        if(!shadows_->available())return {};
        return enabled;
    }
    StencilShadows::Stats shadow_stats() const {return shadows_?shadows_->stats():StencilShadows::Stats{};}
    StencilShadows::Stats take_shadow_stats() {return shadows_?shadows_->take_stats():StencilShadows::Stats{};}
    void set_bloom_on(bool on) {bloom_switch_=on;}
    bool bloom_on() const {return bloom() && bloom_switch_;}
    // Catalogue rows that matched this mission's textures, rows whose TEX id is
    // present with another image (refused), and how many use a texel mask.
    const BloomCatalogue& bloom_catalogue() const {return bloom_catalogue_;}
    display::Haze haze() const {return haze_;}
    // [Graphics] HazeStrength: atmospheric colour, percent of the stored dome colour.
    void set_haze_strength(int percent) {haze_strength_=percent;}
    // [Graphics] Effects. gamma: [Graphics] GammaCorrection, which the
    // remastered palettes follow. Takes effect from the next frame.
    // Medium falls back to low, with a line on stderr, where it cannot run.
    // Call after set_graphics.
    void set_effects(display::Effects effects,int gamma);
    // Surface shading switches (docs/SURFACE-SHADING.md#switches). Call once
    // per presented game frame, before drawing: with WOJ_SURFACE_ALTERNATE=N
    // the surface state changes every N such frames.
    void surface_next_frame();
    // 1 or 0 with WOJ_SURFACE_ALTERNATE (the state of the frame drawn last),
    // otherwise -1.
    int surface_state() const {return surface_other_?(surface_state_?1:0):-1;}
    // WOJ_SURFACE_TIMERS: the newest world GPU time since the previous call,
    // in milliseconds, and the surface state of the frame that issued it.
    bool take_world_gpu(double& ms,int& state) const;
    display::Effects effects() const {
        return remaster_.medium()?(high_effects_?display::Effects::high:display::Effects::medium):remaster_.enabled()?display::Effects::low:display::Effects::original;}
    // Frame interpolation: the presented moment is this many fields before the current one.
    void set_present_lag(double fields) {present_lag_=fields;}
    display::AntiAliasing antialiasing() const {return target_?target_->effective():display::AntiAliasing::off;}
    int antialiasing_samples() const {return target_?target_->samples():0;}
    display::TextureFiltering filtering() const {return filtering_;}
    // True when the anisotropic modes use the crisp per-fragment rule.
    bool crisp_sampling() const {return scene_shader_ && scene_shader_->features().crisp;}
    const ViewRange& view_range() const {return view_range_;}
    // True when the fade is measured from the player (needs the scene shader).
    bool radial_distance() const {return scene_shader_ && scene_shader_->features().radial;}
    const std::vector<std::string>& graphics_notes() const {return graphics_notes_;}
    // Static city work since the previous call: the frame log takes it once
    // per presented frame, so motion-blur exposures count together.
    CityFrameStats take_city_stats() const {const auto taken=city_stats_;city_stats_={};return taken;}
    const CityPath& city_path() const {return city_path_;}
    // The first game's completed Havoc cockpit is drawn (docs/COCKPIT.md).
    bool cockpit_completed() const {return presentation_.completed_cockpit && !world_.cockpit_completion.empty();}
    const Presentation& presentation() const {return presentation_;}
    // Layout for the current drawable; frame() stores the one it used.
    DisplayLayout layout_for(bool cinematic) const;
    const DisplayLayout& layout() const {return layout_;}
};
} // namespace woj::mission
