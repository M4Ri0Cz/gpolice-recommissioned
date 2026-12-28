#pragma once
// GPoliceWOJ.ini: the sequel's display configuration. See docs/DISPLAY.md.
// Parsing is lenient and predictable: every problem is reported with its line
// number and the affected setting falls back to a documented value. Nothing in
// this module rewrites a file unless the caller explicitly saves a change.
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace woj::display {

enum class ResolutionMode { desktop, fixed };
enum class AspectRatio { automatic, original };   // INI values auto | 4:3
enum class HudLines { scaled, thin };
// Which view gameplay decisions use on screens wider than 4:3 (INI values auto | 4:3).
// Auto: the displayed Hor+ view. 4:3: the original PAL view. See docs/DISPLAY.md.
enum class GameplayView { automatic, original };
// Which cockpits to draw (INI values completed | original). Completed adds the
// first game's lower, side and top pieces and the 2026-11-03 additions around
// the identical PAL Havoc centre, and (27 November 2026) the authored Corsair
// hoop, sills, footwell and hull around SHP 3851, the authored Raptor
// pillars, sills, walls and floor around SHP 3494 and (28 November 2026) the
// authored Rhino cowl, doors and floor around SHP 3658. See docs/COCKPIT.md.
enum class Cockpit { completed, original };
// [Graphics], with the first game's keys and values (its GRAPHICS-MENU.md and
// GRAPHICS-OPTIONS.md). See docs/GRAPHICS.md.
// Blur Mode applies to flight. Original retains PAL framebuffer feedback.
enum class BlurMode { off, original, remastered };
// AntiAliasing: off | smaa | msaa2 | msaa4. Smooths the 3D picture; the HUD,
// text and movies stay sharp.
enum class AntiAliasing { off, smaa, msaa2, msaa4 };
// TextureFilteringMode: nearest | bilinear-original | bilinear-sharp |
// trilinear | anisotropic2 | anisotropic4. World and cockpit textures only;
// the HUD keeps nearest sampling.
enum class TextureFiltering { nearest, bilinear_original, bilinear_sharp, trilinear, anisotropic2, anisotropic4 };
// [Camera] ViewDepth: original | further | furthest (docs/VIEW-DEPTH.md). Original is the
// PAL fade by forward camera depth, 100000..110000 units. Further is the first
// game's Further extension, in the same proportion, measured from the player.
// Furthest scales to the dome. UnlockedDrawDistance replaces any depth with UnlockedDistanceUnits.
enum class ViewDepth { original, further, furthest };
// [Graphics] TrafficDensity: low | medium | high (docs/TRAFFIC-DENSITY.md).
// High is the PAL's civilian car limits; Medium and Low use the first game's
// proportions (its 60 and 20 of 120 per family).
enum class TrafficDensity { low, medium, high };
// [Graphics] Haze: off | original | atmospheric (docs/HAZE.md), the first
// game's key and values. Original is the PAL dome gradient; off removes it;
// atmospheric is the first game's world haze in each dome's authored colour.
enum class Haze { off, original, atmospheric };
// [Graphics] Effects: original | low | medium | high (docs/WEAPON-EFFECTS.md), the
// first game's key and values. Original draws the PAL's weapon shapes; low
// draws the first game's remastered weapon effects (animated 3D shapes,
// sparks and embers) in their place, and the bullet holes and burn marks
// they leave on the city (docs/MARKS-DESIGN.md); medium adds the first game's glare and
// the light effects cast on the world, which need OpenGL 3.0 post-processing
// (greyed out without it, where medium runs as low). High adds
// the map light's texel steps and soft smoke edges (docs/SURFACE-SHADING.md#level).
// Applies at the next mission.
enum class Effects { original, low, medium, high };
// [Graphics] HazeStrength: atmospheric haze colour as a percentage of each
// dome's stored PAL colour. 213 (default, user decision 27 November 2026)
// matches the first game's stored red, 64 against the sequel's 30; 100 is the
// colour as stored. Clamped to full intensity per channel.
inline constexpr int min_haze_strength=50, max_haze_strength=400, default_haze_strength=213;
// [Bloom] Enabled and Strength (docs/BLOOM.md): the first game's selective
// bloom. Strength 0..100 scales the halo; 35 is that game's default.
inline constexpr int min_bloom_strength=0, max_bloom_strength=100, default_bloom_strength=35;
// [Graphics] BlurIntensity: how long the Remastered blur's trails are, in
// percent. 100 doubles the 10 December 2026 trails; 50 matches them.
inline constexpr int min_blur_intensity=10, max_blur_intensity=100, default_blur_intensity=100;
inline constexpr int min_unlocked_distance=1048576, max_unlocked_distance=8388608;

inline constexpr int min_width=640, min_height=480, max_dimension=8192, max_monitor=15;
// [Camera] FOVDegrees: the first game's range (horizontal degrees across the 4:3
// frame, Hor+). 0 means `original`, the PAL projection. The default is the
// first game's 80 (user decision, 25 November 2026). See docs/DISPLAY.md.
inline constexpr int min_fov=70, max_fov=90, default_fov=80;
// [Graphics] FrameRate (docs/FRAME-RATE.md). The game always advances 50 PAL
// fields a second. `original` draws one frame per field, as before 26 November
// 2026. `uncapped` and a number draw frames in between, blending motion
// between the last two fields; a number also caps the frame rate. The default
// is uncapped, like the first game's port (user request, 26 November 2026).
// `vrr` caps a few frames below the monitor's refresh rate, for variable-refresh
// (G-Sync, FreeSync) monitors; the cap is worked out when the game starts.
inline constexpr int frame_rate_original=0, frame_rate_uncapped=-1, frame_rate_vrr=-2,
                     min_frame_rate=30, max_frame_rate=1000;
// The frame rate `vrr` uses for a refresh rate in Hz: refresh - refresh^2/3600
// (59 at 60 Hz, 138 at 144 Hz, 224 at 240 Hz), at least 30. 0 when unknown.
int vrr_frame_rate(int refresh_hz);
// [Graphics] FrameQueue (docs/FRAME-RATE.md): frames the driver may hold
// before they are finished, counting the one just shown; 0 is `driver`, the
// driver's own queue.
inline constexpr int frame_queue_driver=0, max_frame_queue=3;
inline constexpr int config_version=1;

inline constexpr const char* subtitle_sizes[]={"small","medium","large"};
inline constexpr int subtitle_backgrounds[]={0,50,75,100};

struct Settings {
    bool remastered_sound=true;
    int music_volume=5,sfx_volume=6,speech_volume=5,sound_mode=1;
    bool crt=true, hd_menu_fonts=true, hd_hud_fonts=true;
    BlurMode blur_mode=BlurMode::remastered;
    int blur_intensity=default_blur_intensity;
    bool comms_text=true;
    bool subtitles=false, subtitle_speakers=true;
    int subtitle_size=1, subtitle_background=75;
    bool civilian_ship_collisions=true;
    int screen_x=0,screen_y=0;
    int opengl_version=0; // [Native] OpenGLVersion: 0=auto, otherwise major*10+minor; restart required
    ResolutionMode resolution=ResolutionMode::desktop;
    int width=1920, height=1080;          // last fixed size
    bool fullscreen=true;
    AspectRatio aspect=AspectRatio::automatic;
    int monitor=0;
    HudLines hud_lines=HudLines::scaled;
    bool hd_instruments=true;
    int phosphor_intensity=75;
    GameplayView gameplay_view=GameplayView::automatic;
    Cockpit cockpit=Cockpit::completed;
    int fov_degrees=default_fov;          // 0 = original
    // Defaults are the first game's first-run Medium profile: V-Sync off,
    // SMAA and Trilinear (user request, 25 November 2026: parity).
    bool vsync=false;                     // [Graphics] VSyncMode
    AntiAliasing antialiasing=AntiAliasing::smaa;
    TextureFiltering filtering=TextureFiltering::trilinear;
    int frame_rate=frame_rate_uncapped;   // [Graphics] FrameRate
    int frame_queue=1;                    // [Graphics] FrameQueue: 1..3, or 0 (driver)
    // [Camera] ViewDepth, UnlockedDrawDistance and UnlockedDistanceUnits, with
    // the first game's keys and its Medium default, Further (user request,
    // 26 November 2026: parity).
    ViewDepth view_depth=ViewDepth::further;
    bool unlocked_draw_distance=false;
    int unlocked_distance_units=max_unlocked_distance;
    // [Camera] ExtendCivilianRange: traffic spawns and retires in proportion to
    // a longer view depth, as in the first game (on in its template). No
    // effect with ViewDepth = original. Changes gameplay. docs/VIEW-DEPTH.md.
    bool extend_civilian_range=true;
    // [Graphics] FullDetail: orbital scenery keeps its nearest model at every
    // distance instead of the disc's coarser ones, as the first game's
    // FullDetail does (on in its template). docs/FULL-DETAIL.md.
    bool full_detail=true;
    // [Graphics] TrafficDensity, the first game's key and its default, High.
    TrafficDensity traffic_density=TrafficDensity::high;
    // [Graphics] Haze, with the first game's Medium default, Original.
    Haze haze=Haze::original;
    // [Graphics] Effects, default Medium (the first game's Medium preset
    // level; 16 December 2026), which runs as Low without post-processing.
    Effects effects=Effects::medium;
    int gamma=0;                         // [Graphics] GammaCorrection: -4..-1, normal, +1..+10
    int haze_strength=default_haze_strength;   // [Graphics] HazeStrength, percent
    // [Bloom] Enabled and Strength, the first game's section, keys and
    // defaults: a restrained halo around reviewed lights, windows, signs and
    // effects. docs/BLOOM.md.
    // [Shadows]: GP1 coverage levels; 1 aliases 2 (no native flat projection).
    int shadows=5, shadow_distance=100, shadow_opacity=70, shadow_softness=0;
    // Hidden [Shadows] EnableAbandonedSoftShadows. Soft shadows were retired on
    // 10 December 2026: SoftnessPixels only reaches the renderer when this is
    // true. Absent from the template on purpose. docs/SHADOWS.md#retired-soft-shadows.
    bool abandoned_soft_shadows=false;
    bool bloom=true;
    int bloom_strength=default_bloom_strength;
    // [Overlay] ShowFPS: the first game's gameplay counter (its NATIVE-FPS.md),
    // on in its template. See docs/FRAME-RATE.md.
    bool show_fps=true;
    bool operator==(const Settings&) const;
};

// The presentation used by replays without an explicit configuration: the
// source99 960x720 window, original 4:3 framing, one-pixel HUD lines and the
// original 4:3 gameplay view, the PAL cockpit alone, the PAL field of view,
// no V-Sync, anti-aliasing or texture filtering, one frame per field, no
// FPS counter, the original view depth and the disc's distance detail, and
// no bloom.
Settings source99_presentation();

struct Diagnostic { int line=0; std::string message; };

// Every `Key = Value` line with its section and 1-based line number, using the
// same rules as parse() (BOM, comments, inline comments). The control sections
// ([Controller], [Keyboard], [Mouse], [MouseBindings], [PadMap]) are read by
// controls_config.hpp through this, and parse() leaves them alone.
struct IniEntry { int line=0; std::string section, key, value; };
std::vector<IniEntry> ini_entries(std::string_view text);

struct Parsed {
    Settings settings;
    std::vector<Diagnostic> problems;  // empty when every line was understood
    int version=0;                     // 0 when [Config] Version is absent
    bool supported=true;               // false for a newer schema: defaults are used
};
Parsed parse(std::string_view text);

// Session or saved overrides, applied in order after the file is read.
struct Overrides {
    std::optional<ResolutionMode> resolution;
    std::optional<int> width, height;
    std::optional<bool> fullscreen;
    std::optional<AspectRatio> aspect;
    std::optional<int> monitor;
    std::optional<HudLines> hud_lines;
    std::optional<bool> hd_instruments;
    std::optional<int> phosphor_intensity;
    std::optional<GameplayView> gameplay_view;
    std::optional<Cockpit> cockpit;
    std::optional<int> fov_degrees;
    std::optional<bool> vsync;
    std::optional<BlurMode> blur_mode;
    std::optional<int> blur_intensity;
    std::optional<AntiAliasing> antialiasing;
    std::optional<TextureFiltering> filtering;
    std::optional<int> frame_rate;
    std::optional<int> frame_queue;
    std::optional<bool> crt;
    std::optional<bool> show_fps;
    std::optional<ViewDepth> view_depth;
    std::optional<bool> unlocked_draw_distance;
    std::optional<int> unlocked_distance_units;
    std::optional<bool> extend_civilian_range;
    std::optional<bool> full_detail;
    std::optional<TrafficDensity> traffic_density;
    std::optional<Haze> haze;
    std::optional<Effects> effects;
    std::optional<int> haze_strength;
    std::optional<int> gamma;
    std::optional<int> shadows, shadow_distance, shadow_opacity, shadow_softness;
    std::optional<bool> bloom;
    std::optional<int> bloom_strength;
    bool any() const;
};
void apply(Settings&, const Overrides&);
// Parses "desktop" or "WIDTHxHEIGHT"; returns an error message on failure.
std::optional<std::string> parse_resolution(std::string_view, Overrides&);
std::optional<std::string> parse_aspect(std::string_view, Overrides&);
std::optional<std::string> parse_hd_instruments(std::string_view, Overrides&);
std::optional<std::string> parse_phosphor_intensity(std::string_view, Overrides&);
std::optional<std::string> parse_hud_lines(std::string_view, Overrides&);
std::optional<std::string> parse_monitor(std::string_view, Overrides&);
std::optional<std::string> parse_gameplay_view(std::string_view, Overrides&);
std::optional<std::string> parse_cockpit(std::string_view, Overrides&);
std::optional<std::string> parse_fov(std::string_view, Overrides&);
std::optional<std::string> parse_vsync(std::string_view, Overrides&);
std::optional<std::string> parse_blur_mode(std::string_view, Overrides&);
std::optional<std::string> parse_blur_intensity(std::string_view, Overrides&);
std::optional<std::string> parse_antialiasing(std::string_view, Overrides&);
std::optional<std::string> parse_filtering(std::string_view, Overrides&);
std::optional<std::string> parse_frame_rate(std::string_view, Overrides&);
std::optional<std::string> parse_show_fps(std::string_view, Overrides&);
std::optional<std::string> parse_frame_queue(std::string_view, Overrides&);
std::optional<std::string> parse_view_depth(std::string_view, Overrides&);
std::optional<std::string> parse_unlocked_draw_distance(std::string_view, Overrides&);
std::optional<std::string> parse_unlocked_distance_units(std::string_view, Overrides&);
std::optional<std::string> parse_extend_civilian_range(std::string_view, Overrides&);
std::optional<std::string> parse_full_detail(std::string_view, Overrides&);
std::optional<std::string> parse_traffic_density(std::string_view, Overrides&);
std::optional<std::string> parse_haze(std::string_view, Overrides&);
std::optional<std::string> parse_effects(std::string_view, Overrides&);
std::string gamma_to_string(int);
std::optional<std::string> parse_gamma(std::string_view, Overrides&);
std::optional<std::string> parse_haze_strength(std::string_view, Overrides&);
std::optional<std::string> parse_shadows(std::string_view, Overrides&);
std::optional<std::string> parse_shadow_distance(std::string_view, Overrides&);
std::optional<std::string> parse_shadow_opacity(std::string_view, Overrides&);
std::optional<std::string> parse_shadow_softness(std::string_view, Overrides&);
// The feather radius the renderer receives: SoftnessPixels when the hidden
// EnableAbandonedSoftShadows flag is set, otherwise 0 (hard edges).
int effective_shadow_softness(const Settings&);
std::optional<std::string> parse_crt(std::string_view, Overrides&);
std::optional<std::string> parse_bloom(std::string_view, Overrides&);
std::optional<std::string> parse_bloom_strength(std::string_view, Overrides&);

struct Change { std::string section, key, value; };
// Changes saved by --set-display for these overrides, in file order.
std::vector<Change> changes_for(const Overrides&);
// Rewrites only the named values. Comments, spacing, unknown keys, line
// endings and every other line are kept. Missing keys are added to the end of
// their section; missing sections are appended.
std::string apply_changes(std::string_view text, const std::vector<Change>&);

std::string to_string(ResolutionMode);
std::string to_string(AspectRatio);
std::string to_string(HudLines);
std::string to_string(GameplayView);
std::string to_string(Cockpit);
std::string fov_to_string(int degrees);
std::string to_string(BlurMode);
std::string to_string(AntiAliasing);
std::string to_string(TextureFiltering);
std::string vsync_to_string(bool);
std::string frame_rate_to_string(int);
std::string frame_queue_to_string(int);
std::string to_string(ViewDepth);
std::string to_string(TrafficDensity);
std::string to_string(Haze);
std::string to_string(Effects);
// "furthest", "further", "original", or "unlocked 8388608 (further when locked)".
std::string view_depth_to_string(const Settings&);
std::string describe(const Settings&);

// Built from config/GPoliceWOJ.ini at configure time.
std::string_view default_template();

// $XDG_CONFIG_HOME/gpolice-woj/GPoliceWOJ.ini, else ~/.config/gpolice-woj/...
std::optional<std::filesystem::path> default_path();

enum class Source { builtin, file, created };
struct Loaded {
    Settings settings;
    Source source=Source::builtin;
    std::filesystem::path path;      // empty for built-in defaults
    std::string text;                // bytes as read; used for conflict checks
    Parsed parsed;
};
// Resolves the path (explicit > WOJ_CONFIG > default), creating the default
// file from the template with exclusive creation when it is missing. An
// explicitly requested file must exist. Throws std::runtime_error on failure.
Loaded load(const std::optional<std::filesystem::path>& explicit_path, bool use_file);

std::string read_text(const std::filesystem::path&);
// Writes beside the target and renames over it, after checking that the file
// still contains `expected` (protecting edits made since it was read).
void save_text(const std::filesystem::path&, const std::string& expected, const std::string& text);

} // namespace woj::display
