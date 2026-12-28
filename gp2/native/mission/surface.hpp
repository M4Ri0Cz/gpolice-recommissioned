#pragma once
// Surface shading in the sequel, stage 0 (docs/SURFACE-SHADING.md): the
// class catalogue and the developer switches. The class numbers, elements,
// Effects levels and the shared GLSL are G-Police's and the sequel's common
// definitions in shared/surface_shading.h. The scene shader's surface stage
// is in graphics.cpp (SceneShader, Features::surface).
//
// Nothing here makes an OpenGL call. Without a developer switch the renderer
// asks for no class and builds today's scene shader.
// Stage 2 (22 December 2026) builds the map light and its hold in the sequel:
// the shared header's SURFACE_ELEMENTS_BUILT then names them. Include this
// header before any other route to the shared one.
#ifndef WOJ_SURFACE_MAP_LIGHT
#define WOJ_SURFACE_MAP_LIGHT 1
#endif
#include "../../../shared/surface_shading.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace woj::mission::surface {

// WOJ_SURFACE_VIEW=light (stage 2): the light that reaches the surface stage,
// without the texture. The sequel's own number after the shared views, as
// G-Police numbers its light view.
constexpr int view_light=SURFACE_VIEW_LAYERS2+1;

// One catalogue row (surface_catalog.inc, written by surface_catalog.py from
// surface_classes.txt): a PAL TEX number, the reviewed image's size and FNV-64
// fingerprint (bloom::fingerprint), and its class.
struct Row { int id, width, height; std::uint64_t fnv64; int surface_class; };
const Row* rows();
std::size_t size();
// The class of a world texture: the row's class when TEX `id` is listed and
// this is the reviewed image, otherwise SURFACE_CLASS_NONE. `different` is set
// when the TEX is listed but its image is not the reviewed one.
int class_for(int id,int width,int height,const unsigned char* rgba,bool* different=nullptr);

// The developer switches, read once from the environment (switches()).
//   WOJ_SURFACE            unset (the Effects level's elements) | off (no element, today's
//                          program) | none | lamps,hold,metal,edge,dome,smoke
//   WOJ_SURFACE_VIEW       class | layers | layers2 | light
//   WOJ_SURFACE_TIMERS     0 | 1
//   WOJ_SURFACE_ALTERNATE  N >= 1 frames
// A bad value warns and is ignored.
struct Switches {
    bool set=false;          // WOJ_SURFACE names none or a list: the switch decides the elements
    bool off=false;          // WOJ_SURFACE=off: no element at any Effects level
    bool program=false;      // build the scene shader with the surface stage
    unsigned named=0;        // SURFACE_* elements the switch names
    int view=SURFACE_VIEW_NONE;
    bool timers=false;
    int alternate=0;         // 0: off; else switch the surface state every N frames
};
// Parses the four values (null for unset) and appends one line per warning.
Switches parse(const char* surface,const char* view,const char* timers,const char* alternate,std::vector<std::string>& warnings);
// The process's switches, parsed on first use; the warnings go to stderr once.
const Switches& switches();
// The elements a renderer draws: none with WOJ_SURFACE=off, the switch's list
// when it names one, otherwise those the applied Effects level holds
// (surface_effects_elements),
// limited to the elements built so far (SURFACE_ELEMENTS_BUILT) and to what
// the renderer can draw: lamps on every renderer, the rest only with the
// surface stage (OpenGL 3.0 with GLSL 1.30).
unsigned elements(const Switches&,int effects_level,bool surface_stage);
// The scene program a renderer needs for those elements (docs/SURFACE-SHADING.md#program).
// Each set of elements has its own program, which holds only that set's code. The map
// light is already in the vertex colours, so `lamps` alone needs none, and hold
// needs none where it may not step the light (Bilinear (Original), stepped false).
// `general` is the program of the views and of WOJ_SURFACE=none, with every
// element in it, chosen by uniform.
struct Program {
    bool needed=false, general=false;
    unsigned elements=0;     // SURFACE_* bits whose code the program holds; 0 with general
};
Program program_for(const Switches&,unsigned elements,bool stepped);

// The effect models that are smoke or dust (docs/SURFACE-SHADING.md#smoke):
// proposed on 22 December 2026 for the user to confirm. The urban radial smoke
// and the orbital smoke plane, the dust ring of a ground burst, the grey puffs,
// and the smoke of missile trails. Not here: fire, sparks, exhaust streaks and rings.
inline bool smoke_model(int model) {
    return model==5091 || model==4901 || model==4909 || (model>=5012 && model<=5019) || (model>=5061 && model<=5074);
}
} // namespace woj::mission::surface
