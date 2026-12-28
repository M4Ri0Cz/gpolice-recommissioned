#pragma once
// [Graphics] rendering options with the first game's meaning: anti-aliasing
// (SMAA 1x or MSAA 2x/4x), texture filtering and the sampler state it implies.
// See docs/GRAPHICS.md. V-Sync is the swap interval, set where each context is
// created (main.cpp, video.cpp).
//
// The 3D scene is the only layer these options touch. With anti-aliasing on,
// Renderer::frame draws the scene into an offscreen target, resolves it into
// the window's back buffer, and then draws the full-picture overlays, HUD,
// text and panels directly at the drawable resolution, so they stay sharp.
// With AntiAliasing = off nothing here is used: the scene is drawn straight to
// the window exactly as in source99.
#include "display_config.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace woj::mission {

// The sampler state for one TextureFilteringMode. The mapping is the first
// game's (its config.c and native_render.c): enhanced modes keep nearest
// magnification, so close-up texels stay sharp; trilinear and anisotropic
// minify through mipmaps.
struct Sampling {
    GLint min_filter=GL_NEAREST, mag_filter=GL_NEAREST;
    bool mipmaps=false;
    int anisotropy=1;
};
Sampling sampling_for(display::TextureFiltering);

// [Graphics] VSyncMode for the current context: swap interval 1 for on, 0 for
// off, as in the first game. The window stays double buffered; no triple
// buffering or adaptive mode is offered. Returns the interval in effect and
// writes one "[graphics] V-Sync" line to stderr; an unavailable On runs with
// V-Sync off and says so.
int set_vsync(bool on);

// 32-bit colour, as the first game's port requires ([Graphics] ColourDepth = 32
// there; src/render/native_render.c): 8 bits per red, green and blue channel
// for the window, sized RGBA8 textures and no dithering. The sequel has no
// setting for it because 32-bit is the only supported value.
// request_colour_depth() sets the SDL attributes and must be called before the
// window is created. prepare_colour_output() runs on the new context: it
// disables GL_DITHER, reads the channel sizes the window actually received and
// writes one "[graphics] Colour" line to stderr. A shallower window is reported
// rather than refused.
struct ColourDepth { int red=0, green=0, blue=0, alpha=0; bool full() const { return red>=8 && green>=8 && blue>=8; } };
void request_colour_depth();
ColourDepth prepare_colour_output();

// Driver facts needed to honour the options. Read once from the current context.
struct GraphicsCaps {
    int major=0, minor=0;          // context version
    int glsl_major=0, glsl_minor=0;
    bool scene_shaders=false;     // GLSL 1.10: haze and radial fade
    bool atmosphere_shaders=false; // scene shaders whose fragment limit holds atmospheric haze
    int fragment_alu=0;            // native fragment ALU limit (GL_ARB_fragment_program); 0 not reported
    bool crisp_sampling=false;    // GLSL 1.30: integer texel fetch, independent of tier
    bool framebuffers=false;       // FBOs, blits and multisample renderbuffers (GL 3.0)
    bool post_processing=false;    // GL 3.0 FBOs, VAOs and GLSL 1.30
    bool geometry_shaders=false;   // GL 3.2 with GLSL 1.50
    int stencil_bits=0;
    int max_samples=0;
    float max_anisotropy=1;        // 1 when GL_EXT/ARB_texture_filter_anisotropic is absent
    std::string version, renderer;
};
GraphicsCaps query_caps();
void select_opengl_version(int version); // Before SDL initialization; publishes pending crash diagnostics.
void request_opengl_context();          // After SDL initialization, before creating a window.
SDL_GLContext create_opengl_context(SDL_Window* window); // Validated; caller owns the returned context.
void validate_opengl_context();         // After context creation; publish actual/effective versions.

// The scene shader: a compatibility-profile replacement for the scene's
// fixed-function texturing and fog, bound only while the 3D scene is drawn and
// only when one of its two features is wanted. Without either, the scene stays
// fixed function, exactly as before.
//
// Crisp anisotropic sampling (TextureFilteringMode = anisotropic2 or
// anisotropic4): the first game's C046 rule (legacy D7VK gp3
// `crispAnisotropic`, docs/RENDERING-C046.md there). Drivers may filter
// magnified texels linearly whenever anisotropy is above 1, even with nearest
// magnification; C046 found this on Intel, and llvmpipe does it too. So,
// per fragment: when the largest axis of the texel footprint is at most one
// texel, fetch the exact base texel (as nearest does); otherwise sample with
// hardware anisotropic filtering using explicit gradients.
//
// Radial distance ([Camera] ViewDepth = further, or an unlocked draw
// distance; docs/VIEW-DEPTH.md): the linear fog uses the straight-line
// distance from an anchor, the player's craft, instead of forward eye depth,
// as the first game's player-centred distance does. The anchor is given in
// eye space with scene_gl::fog_anchor after the camera is set.
//
// Atmospheric haze ([Graphics] Haze = atmospheric; docs/HAZE.md): the first
// game's world-anchored dome haze. Density rises with world height between
// two levels; each fogged fragment is blended toward the dome colour by the
// air between the camera and it, exp(-integral), and the distance fade leads
// to the haze of empty sky on that ray instead of black. Additive draws only
// fade. In sky mode a quad behind the city shows the haze out to the range.
//
// Selective bloom ([Bloom] Enabled; docs/BLOOM.md): the first game's
// emission output. Alongside its colour every fragment writes an emission
// colour to a second render target: the lit colour before fog, times the
// texture's catalogued gain (bloom_catalog.hpp), its texel mask, a small
// black gate on the texel and the fog and haze visibility. Ordinary opaque
// fragments write zero there, so they hide light behind them; alpha smoke
// attenuates it with the same blending as the colour.
//
// Surface shading (developer switches only; docs/SURFACE-SHADING.md): with
// Features::surface the program is built from the same source with a surface
// stage, by checked insertions as the bloom program is built. Each set of
// elements has its own source with only that set's code (surface_elements);
// with none named it is the general program of the views and of
// WOJ_SURFACE=none, with everything in it. Never in the GLSL 1.10 conversion.
// Without it the program and its calls are today's.
//
// It reproduces the states the scene uses (MODULATE, COMBINE with an RGB
// scale, linear fog). The scene_gl wrappers below keep its uniforms in step
// with texture, texture-environment and fog changes; with no shader active
// they are the plain GL calls. Alpha testing stays a fixed-function stage.
class SceneShader {
public:
    struct Features {
        bool crisp=false, radial=false, haze=false, bloom=false, motion=false, furthest=false, surface=false;
        unsigned surface_elements=0;   // with surface: the SURFACE_* bits its program holds; 0: the general program
    };
    // One frame's atmosphere; colour 0..1, distances in world units, `up` the
    // world's +Y in eye space and `camera_y` the camera's world height.
    struct Haze {
        float colour[3]{}, up[3]{}, camera_y=0, base=0, span=1, density=0, radius=1;
    };
    // Needs GLSL 1.10; exact crisp sampling additionally needs GLSL 1.30.
    // Returns null and sets `why` if unavailable or compilation fails.
    static std::unique_ptr<SceneShader> create(const GraphicsCaps&,Features,std::string& why);
    ~SceneShader();
    const Features& features() const {return features_;}
    // Bind for the scene pass and read the current state. interface: the
    // first game's interface bloom pass (docs/BLOOM.md#interface-bloom): the
    // HUD drawn again with only the gain set by interface_emission, gated by
    // brightness 0.25..0.8 and texel alpha 0.55..0.95 instead of the world rule.
    void begin(bool interface=false);
    void end();     // unbind; the HUD and overlays use fixed function
    void sync();    // re-read texture, environment and fog state
    void motion_view(const float* matrix,int mode);
    void motion_sky(const float* matrix,const float* projection);
    void motion_blending();
    void anchor(const double eye[3]);  // radial distance and haze horizon origin, eye space
    void haze(const Haze*);            // this frame's atmosphere, or none
    // Furthest only. Columns of the camera rotation take eye rays back
    // to world axes by dot product. Bounds are relative to the camera.
    void dome(const double view[16],const float walls[4],float roof,float veil);
    void lattice(const float reveal[3]);
    void sky(bool);                    // draw the haze of empty sky instead of a surface
    // Bloom: a texture's emission gain and optional R8 texel mask (0 = every
    // texel). Unregistered textures do not glow; untextured draws glow only
    // through emission_override, and uncatalogued additive draws at
    // additive_gain (docs/BLOOM.md).
    void emission(GLuint texture,float gain,GLuint mask);
    void clear_emission();
    void emission_override(float gain);  // < 0: none
    void smooth_sampling(bool);          // scene_gl::smooth_sampling
    static constexpr float additive_gain=.65f;
    // Interface bloom gains, the first game's: HUD markings and text 0.20,
    // panel and menu text 0.28. Backgrounds, frames and logos use 0.
    static constexpr float hud_gain=.20f, menu_gain=.28f;
    void interface_emission(float gain);
    // True when the interface pass since begin(true) set a gain above 0;
    // otherwise its emission is empty and the halo can be skipped.
    bool interface_emitted() const;
    // Surface shading, with Features::surface only (otherwise these do
    // nothing). surface_class: a texture's class (shared/surface_shading.h),
    // kept in the same record as its emission; every other texture is class 0.
    // surface_world(false): the following draws are outside the world (the
    // cockpit), class -1, until the next begin(); the interface pass is -1
    // throughout. view: SURFACE_VIEW_*; elements: SURFACE_* bits.
    void surface_class(GLuint texture,int surface_class);
    void surface_world(bool world);
    // stepped: hold may step the light (0 under Bilinear (Original)).
    void surface_setup(int view,unsigned elements,bool stepped=true);
    // Where the light on painted metal comes from, a unit direction in eye space.
    void surface_from(const float direction[3]);
    // Soft smoke edges: the scene depth copy with the near and far planes, and
    // the distance over which the following draws fade; 0 for none.
    void surface_depth(GLuint depth,const float planes[2]);
    void surface_fade(float distance);
    int surface_view() const;
    // Forget every cached uniform value, so the next sync writes them all
    // (WOJ_SURFACE_ALTERNATE switches programs between frames).
    void invalidate();
    // The surface program's source for these features, or empty and `why`
    // set when an insertion point is missing (woj-surface-check).
    static std::string fragment_source(Features,bool glsl110,std::string& why);
    struct Impl;
private:
    SceneShader();
    Features features_;
    std::unique_ptr<Impl> impl_;
};
namespace scene_gl {
void enable(GLenum);
void disable(GLenum);
void tex_env(GLenum target,GLenum name,GLint value);
void tex_envf(GLenum target,GLenum name,GLfloat value);
void bind_texture(GLenum target,GLuint texture);
// A HUD tile can supply ink coverage separately from its visible backing.
void bind_hud_texture(GLuint colour,GLuint phosphor_ink);
// Sets the radial fog origin (eye space) when the active shader uses one.
void fog_anchor(const double eye[3]);
void blend_func(GLenum source,GLenum destination);
// The active shader's atmosphere for this frame (null: none) and sky mode.
void haze(const SceneShader::Haze*);
void haze_sky(bool);
// Surface shading: the cockpit and anything else drawn after the world in the
// scene pass is class -1 (SceneShader::surface_world).
void surface_world(bool);
// Bloom: emission gain for the following draws regardless of texture (the
// first game's tracer cores), or < 0 to return to the catalogue.
void emission_override(float);
// Our own textures (the fire cards): the driver's smooth filter for the following draws, whatever Texture
// Filtering says. Without it the exact magnification of that setting would turn them into blocks.
void smooth_sampling(bool);
// Standard HUD markings participate in both interface bloom and local phosphor.
// Callers can select the phosphor mask independently of the bloom gain.
void interface_emission(float);
void interface_emission(float bloom_gain,bool phosphor_ink);
// Replay only the instrument light at a group of subpixel offsets. Unit 1
// weights each tap while unit 0 retains the draw's original texture and alpha.
void draw_phosphor_mask(const std::function<void()>& ink);
void legacy_hud_phosphor(GLuint& list,GLuint white,int intensity,const std::function<void()>& draw);
}

// The offscreen scene target and SMAA passes. Construct with a current context.
// A mode the driver cannot provide exactly falls back to Off with a note, as
// the first game refuses rather than silently changing the sample count.
class SceneTarget {
public:
    // bloom: also keep an emission target and blur it into the scene before
    // the resolve. With anti-aliasing off the scene is then still drawn
    // offscreen, into a plain single-sample target.
    SceneTarget(display::AntiAliasing requested,const GraphicsCaps&,bool bloom=false);
    ~SceneTarget();
    SceneTarget(const SceneTarget&)=delete;
    SceneTarget& operator=(const SceneTarget&)=delete;
    display::AntiAliasing effective() const {return mode_;}
    // True when the target is in use: anti-aliasing, bloom, Effects = medium's
    // cast light, or several of them.
    bool active() const {return mode_!=display::AntiAliasing::off || bloom_ || cast_light_;}
    // Bloom was requested and its target and programs are available.
    bool bloom() const {return bloom_;}
    // [Bloom] Strength for the following frames, 0..100; 0 draws no halo and
    // skips the emission target (the debug Toggle bloom uses it).
    void set_lens_flare(bool enabled) {lens_flare_=enabled;}
    void set_bloom_strength(int strength) {bloom_strength_=strength;}
    int bloom_strength() const {return bloom_strength_;}
    // [Graphics] BlurIntensity for the following motion frames, 10..100 percent
    // of the longest Remastered trails (docs/FRONTEND-BLUR.md).
    void set_blur_intensity(int percent) {blur_share_=float(percent<10?10:percent>100?100:percent)/100.f;}
    int samples() const {return samples_;}
    const std::vector<std::string>& notes() const {return notes_;}
    // Allocates the Remastered flight blur's motion vectors, tiles and
    // programs for a w x h drawable; false when the context cannot run them.
    bool prepare_motion(int w,int h);
    // Binds the framebuffer the 3D scene is drawn into for a w x h drawable.
    // Returns false (and leaves the window bound) when the mode is Off.
    // motion: also record motion vectors (attachment 2) for the flight blur.
    bool begin(int w,int h,bool motion=false);
    // Resolves the scene into the window's back buffer, leaves framebuffer 0
    // bound and restores the fixed-function state the renderer expects. With
    // recorded motion and the scene rectangle (x, y, w, h) it applies the
    // flight blur (docs/FRONTEND-BLUR.md).
    void finish(const int* rect=nullptr,const int* scene_rect=nullptr,GLuint output=0);
    // Interface bloom (docs/BLOOM.md#interface-bloom), after finish() and the
    // HUD: begin_interface binds the cleared emission target for a second HUD
    // pass and returns false when bloom is not drawing this frame;
    // finish_interface blurs it and adds the capped halo to the window.
    // The pass is bounded to the HUD frame (x, y, w, h in GL window pixels,
    // as glViewport) plus the blur's reach. emitted = false skips the blur and
    // composite: an empty emission adds nothing.
    bool begin_interface(int x,int y,int w,int h);
    void finish_interface(bool emitted);
    // [Graphics] Effects = medium (docs/WEAPON-EFFECTS.md#medium).
    // set_cast_light(true) draws the scene offscreen and prepares the light
    // pass; it returns why that is unavailable (empty when it is ready).
    std::string set_cast_light(bool on);
    bool cast_light_on() const {return cast_light_;}
    // The cast-light pass, between the opaque world and the blended draws:
    // each pixel of the scene inside rect (x0, y0, x1, y1) is multiplied by
    // 1 + the light that reaches it, at most 2 (the first game's
    // fx_light_pass.inc). lens: the projection's [0], [5], [8] and [9];
    // planes: near and far; viewport: the scene's (x, y, w, h); position:
    // eye-space and radius; colour: linear, at most n of 16. A failure turns
    // the cast light off for the session with one line on stderr.
    void cast_light(const float lens[4],const float planes[2],const GLint viewport[4],const int rect[4],
                    const float (*position)[4],const float (*colour)[3],unsigned n);
    // Copies the scene's depth inside rect (x0, y0, x1, y1) for the soft smoke
    // edges and returns the texture, or 0 when the scene is not drawn offscreen or the
    // driver refuses the copy (logged once).
    GLuint copy_depth(const int rect[4]);
    // The glare's hot rectangle (x0, y0, x1, y1) for this frame's bloom, or
    // nullptr for none. Set each frame before finish().
    void set_glare(const int* rect) {glare_on_=rect!=nullptr;if(rect)for(int i=0;i<4;++i)glare_[i]=rect[i];}
    // The craft engine jets' hot extent (x0, y0, x1, y1) and the threshold of their own glare pass, or
    // nullptr for none (docs/WEAPON-EFFECTS.md#engines). Set each frame before finish().
    void set_engine_glare(const int* rect,float cut) {engine_glare_on_=rect!=nullptr;engine_cut_=cut;if(rect)for(int i=0;i<4;++i)engine_glare_[i]=rect[i];}
    struct Impl;
private:
    display::AntiAliasing mode_=display::AntiAliasing::off;
    int samples_=0;
    bool bloom_=false,motion_capable_=false,motion_reported_=false;
    std::string motion_unavailable_;
    int bloom_strength_=0;
    bool lens_flare_=false;
    float blur_share_=1.f;
    bool cast_light_=false,glare_on_=false,engine_glare_on_=false;
    bool depth_refused_=false,depth_reported_=false;
    int glare_[4]{},engine_glare_[4]{};
    float engine_cut_=1.25f;
    std::vector<std::string> notes_;
    std::unique_ptr<Impl> impl_;
};

} // namespace woj::mission
