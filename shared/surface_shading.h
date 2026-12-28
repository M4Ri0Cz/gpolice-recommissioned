/* Surface shading: what both games must define the same way
 * (docs/SHADERS-DESIGN.md, gp1/docs/SURFACE-SHADING.md).
 *
 * The surface elements belong to the Effects setting. Each texture has a
 * class, chosen by review and found by its fingerprint at registration; the
 * scene program's surface stage decides from the class what a pixel receives.
 * This header holds the class numbers, the elements as bit flags, the
 * elements each Effects level holds, the limits of the look and the GLSL text
 * both games share. Catalogues, light gathering and settings stay in each
 * game. It compiles as C (G-Police) and C++ (Weapons of Justice) and is
 * reached by a relative include.
 *
 * An Effects level holds the elements the design places in it that the user
 * has accepted and the game has built (surface_effects_elements). Every other
 * element is drawn only by the developer switch. */
#ifndef GP_SHARED_SURFACE_SHADING_H
#define GP_SHARED_SURFACE_SHADING_H

/* Classes, one per texture. 0 is anything unreviewed and receives nothing. */
enum {
    SURFACE_CLASS_NONE = 0,  /* unreviewed, signs, sky, effects, fonts, HUD, cockpit */
    SURFACE_CLASS_MATTE = 1, /* ground, pads, plain walls and roofs */
    SURFACE_CLASS_METAL = 2, /* craft and vehicle bodies, gantries */
    SURFACE_CLASS_PANES = 3, /* tower and office facades */
    SURFACE_CLASS_DOME = 4,  /* G-Police's iforce grids */
    SURFACE_CLASS_COUNT = 5
};
/* Added to a class the user has not confirmed yet: only the developer switches
 * use it, and an Effects level treats the texture as unreviewed. */
enum { SURFACE_CLASS_PROPOSED = 0x10 };

/* Elements, as bit flags. The developer switch names them in this order:
 * GP_SURFACE / WOJ_SURFACE = lamps,hold,metal,edge,dome,smoke. */
enum {
    SURFACE_LAMPS = 1u << 0, /* the map light spread to every corner (Low) */
    SURFACE_HOLD = 1u << 1,  /* that light held to the texel in dithered steps */
    SURFACE_METAL = 1u << 2, /* the glint on painted metal */
    SURFACE_EDGE = 1u << 3,  /* the edge light on near-black metal */
    SURFACE_DOME = 1u << 4,  /* G-Police's dome pulse */
    SURFACE_SMOKE = 1u << 5, /* smoke that fades where it meets a surface */
    SURFACE_ELEMENT_COUNT = 6
};
static inline const char *surface_element_name(unsigned index)
{
    static const char *const names[SURFACE_ELEMENT_COUNT] = {"lamps", "hold", "metal", "edge", "dome", "smoke"};
    return index < SURFACE_ELEMENT_COUNT ? names[index] : 0;
}

/* The Effects levels, in the order of both games' [Graphics] Effects values. */
enum { SURFACE_EFFECTS_ORIGINAL = 0, SURFACE_EFFECTS_LOW = 1, SURFACE_EFFECTS_MEDIUM = 2, SURFACE_EFFECTS_HIGH = 3 };
/* Elements built so far, which the switch can enable. None at stage 0;
 * stage 1 (20 December 2026) adds the map light and texel hold, built first
 * in G-Police. */
#ifdef GP_SURFACE_MAP_LIGHT
/* Stages 3, 4 and 5 (22 December 2026) add the metal pair, the dome pulse and
 * the soft smoke edges. */
#define SURFACE_ELEMENTS_BUILT (SURFACE_LAMPS|SURFACE_HOLD|SURFACE_METAL|SURFACE_EDGE|SURFACE_DOME|SURFACE_SMOKE)
#elif defined(WOJ_SURFACE_MAP_LIGHT)
/* Weapons of Justice, stage 2 (22 December 2026; gp2/docs/SURFACE-SHADING.md). */
#define SURFACE_ELEMENTS_BUILT (SURFACE_LAMPS|SURFACE_HOLD|SURFACE_METAL|SURFACE_EDGE|SURFACE_SMOKE)
#else
#define SURFACE_ELEMENTS_BUILT 0u
#endif

/* Elements the user has accepted, in each game (docs/SHADERS-DESIGN.md#brief-accepted-mask).
 * An element joins its level only when it is in this mask; until then only the
 * developer switch reaches it. G-Police's lamps and hold were accepted in play
 * on 20 December 2026 and joined on 22 December 2026, when stage 1 passed its
 * 4K frame-interval check. The dome pulse's look is approved too; with it Medium
 * is over the 4K frame interval (23 December 2026), so it waits for the user.
 * In Weapons of Justice the map light's look was approved on 22 December 2026
 * and its lamps joined on 23 December 2026, when their cost passed. Its hold is
 * approved too and is over the limit at 4K.
 * SURFACE_ELEMENTS_ACCEPTED_HIGH: what High holds beside them. The user accepted
 * these elements' cost for High alone on 23 December 2026 (docs/EFFECTS-LEVELS.md);
 * the limits stand for Low and Medium. */
#ifdef GP_SURFACE_MAP_LIGHT
#define SURFACE_ELEMENTS_ACCEPTED (SURFACE_LAMPS|SURFACE_HOLD)
#define SURFACE_ELEMENTS_ACCEPTED_HIGH (SURFACE_DOME|SURFACE_SMOKE)
#else
#define SURFACE_ELEMENTS_ACCEPTED SURFACE_LAMPS
#define SURFACE_ELEMENTS_ACCEPTED_HIGH (SURFACE_HOLD|SURFACE_SMOKE)
#endif

/* The Effects level that holds each element: the design's placement. */
static inline unsigned surface_effects_placement(int level)
{
    static const unsigned held[4] = { /* original, low, medium, high */
        0u, SURFACE_LAMPS, SURFACE_LAMPS | SURFACE_HOLD | SURFACE_METAL | SURFACE_DOME,
        SURFACE_LAMPS | SURFACE_HOLD | SURFACE_METAL | SURFACE_DOME | SURFACE_EDGE | SURFACE_SMOKE};
    return level >= 0 && level < 4 ? held[level] : 0u;
}
/* What a level draws: its placement, limited to what the user has accepted and
 * to what is built. The renderer limits it again to what it can draw. */
static inline unsigned surface_effects_elements(int level)
{
    const unsigned accepted = SURFACE_ELEMENTS_ACCEPTED | (level == SURFACE_EFFECTS_HIGH ? SURFACE_ELEMENTS_ACCEPTED_HIGH : 0u);
    return surface_effects_placement(level) & accepted & SURFACE_ELEMENTS_BUILT;
}

/* Limits of the look (docs/SHADERS-DESIGN.md#look), as fractions of a
 * texel's own colour unless stated. Starting values for the user to change. */
#define SURFACE_ADDED_LIGHT_MAX 0.8f  /* most a texel gains from added light; not the map's own lamps */
#define SURFACE_LIGHT_STEP 0.1f       /* one step of held light (SMAA's edge threshold is 0.1) */
#define SURFACE_GLINT_MAX 0.13f       /* glint on painted metal, where the artist painted a highlight */
#define SURFACE_EDGE_MAX 0.035f       /* edge light on near-black metal */
#define SURFACE_DOME_PULSE 0.22f      /* dome pulse, of the grid's own brightness */
/* The reflection in dark panes (0.085) was dropped on 19 December 2026. */

/* Developer views (GP_SURFACE_VIEW / WOJ_SURFACE_VIEW). */
enum { SURFACE_VIEW_NONE = 0, SURFACE_VIEW_CLASS = 1, SURFACE_VIEW_LAYERS = 2, SURFACE_VIEW_LAYERS2 = 3 };
/* One fragment of a layer view adds this many 8-bit steps to its channel. */
#define SURFACE_LAYER_STEP 8

/* Stage 1d. Keep texel_step, levels and bayer identical to
 * tools/shader-design/surface.glsl. Derivatives are supplied by the
 * scene shader, before discard. Black has no hue to rescale. */
#define GP_SURFACE_HOLD_GLSL \
"vec2 texel_step(vec2 uv,vec2 ux,vec2 uy,vec2 size,out float hold){\n" \
"    vec2 d=(floor(uv*size)+.5)/size-uv;\n" \
"    float det=ux.x*uy.y-ux.y*uy.x;\n" \
"    float span=max(length(ux*size),length(uy*size)); /* texels a pixel covers */\n" \
"    hold=det==0.?0.:1.-smoothstep(.35,.8,span);\n" \
"    return hold>0.?vec2(d.x*uy.y-d.y*uy.x,d.y*ux.x-d.x*ux.y)/det*hold:vec2(0);\n" \
"}\n" \
"/* n levels, with a narrow ramp between two so that noise cannot flicker. */\n" \
"float levels(float x,float n){x*=n;float f=floor(x);return (f+smoothstep(.4,.6,x-f))/n;}\n" \
"float bayer(vec2 t){ivec2 p=ivec2(mod(t,4.));int x=p.x^p.y;\n" \
"    return (float(((x&1)<<3)|((p.y&1)<<2)|((x&2))|((p.y&2)>>1))+.5)/16.;}\n" \
"vec3 surface_hold(vec3 tint,vec3 tint_dx,vec3 tint_dy,vec2 uv,vec2 uv_dx,vec2 uv_dy,vec2 size,int stepped){\n" \
"    if(stepped==0||(all(equal(tint_dx,vec3(0)))&&all(equal(tint_dy,vec3(0)))))return tint;\n" \
"    float hold;\n" \
"    vec2 s=texel_step(uv,uv_dx,uv_dy,size,hold);\n" \
"    vec3 at=max(tint+tint_dx*s.x+tint_dy*s.y,vec3(0));\n" \
"    float m=max(at.r,max(at.g,at.b));\n" \
"    if(m==0.)return at;\n" \
"    vec2 texel=floor(uv*size);\n" \
"    float q=levels(m+(bayer(texel)-.5)*.05,10.);\n" \
"    return at*mix(1.,q/m,hold);\n" \
"}\n"

/* Stage 3 (22 December 2026; docs/SHADERS-DESIGN.md#brief-3), GLSL 1.30, after
 * GP_SURFACE_HOLD_GLSL. Light added to painted metal, before fog and haze.
 * Never negative, and never written to the emission.
 *   surface_normal(px, py, p): the drawn face's own normal, turned to the
 *     viewer, from the derivatives of the position p seen from the eye.
 *   surface_glint(texel, n, v, l): the artist's painted highlight catching
 *     light from direction l (straight above, or the sequel's sun in orbit).
 *   surface_edge(n, v, most): the faint edge light, `most` at its strongest:
 *     SURFACE_EDGE_MAX, or half of it in the sequel.
 * v points from the texel's centre to the eye. */
#define GP_SURFACE_METAL_GLSL \
"const vec3 surface_cool=vec3(.80,.88,1.);\n" \
"vec3 surface_normal(vec3 px,vec3 py,vec3 p){vec3 n=cross(px,py);n*=inversesqrt(max(dot(n,n),1e-12));return dot(n,p)>0.?-n:n;}\n" \
"vec3 surface_glint(vec3 texel,vec3 n,vec3 v,vec3 l){\n" \
"    float gloss=smoothstep(.10,.45,max(texel.r,max(texel.g,texel.b)));\n" \
"    vec3 h=v+l;h*=inversesqrt(max(dot(h,h),1e-12));\n" \
"    float g=max(dot(n,h),0.);g*=g;g*=g;g*=g;g*=g;\n" \
"    return levels(g*gloss,5.)*.13*surface_cool;\n" \
"}\n" \
"vec3 surface_edge(vec3 n,vec3 v,float most){float e=1.-clamp(dot(n,v),0.,1.);return levels(e*e*e,4.)*most*surface_cool;}\n"

/* GLSL 1.30 functions of the views. Each game declares its own uniforms and
 * calls them from its scene program.
 *   surface_class_view(k, texel): the class view's colour for class k, a flat
 *     colour (none grey, matte green, metal orange, panes blue, dome magenta)
 *     times 0.35 + 0.65 x the texel's brightness (Rec. 601 luma).
 *   surface_layer_view(k, second): what one fragment adds in a layer view:
 *     8/255 in red for class 0, green for matte, blue for metal; with second
 *     set, red for panes and green for the dome. Other classes add nothing. */
#define GP_SURFACE_VIEW_GLSL \
"vec3 surface_class_tint(int k){return k==1?vec3(0.15,0.85,0.15):k==2?vec3(1.0,0.55,0.05):k==3?vec3(0.2,0.45,1.0):k==4?vec3(1.0,0.15,1.0):vec3(0.6);}\n" \
"vec3 surface_class_view(int k,vec3 texel){return surface_class_tint(k)*(0.35+0.65*dot(texel,vec3(0.299,0.587,0.114)));}\n" \
"vec3 surface_layer_view(int k,bool second){float s=8.0/255.0;\n" \
" if(second)return k==3?vec3(s,0.0,0.0):k==4?vec3(0.0,s,0.0):vec3(0.0);\n" \
" return k==0?vec3(s,0.0,0.0):k==1?vec3(0.0,s,0.0):k==2?vec3(0.0,0.0,s):vec3(0.0);}\n"

#endif
