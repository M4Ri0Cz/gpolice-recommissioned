#ifndef GP_DOME_RANGE_H
#define GP_DOME_RANGE_H
#include <math.h>

/* Long-range tuning rule (18-19 December 2026; docs/UNLOCKED-HAZE-20261219.md).
 * radius is the visible radius (frame fade_end), footprint sqrt(width*depth) of
 * the dome region in world units. blend is 0 at View Depth Further (276,736)
 * and below and 1 from 1,048,576 (every Unlocked setting). The layer thins to
 * tau_layer across the footprint (0 keeps 1/262144) and the veil's optical
 * depth (veil*s)^2 reaches tau_veil at one footprint. At blend 0 the result
 * is today's profile: density 1/262144 (0 with haze off), no veil, no bound.
 * 19 December 2026: set H+ (2.25, 3.0), a little stronger than set H (2.0, 2.5). */
#define GP_HAZE_TAU_LAYER 2.25
#define GP_HAZE_TAU_VEIL 3.0
/* Dome lattice reveal (19 December 2026; docs/DOME-REVEAL-20261219.md). The
 * lattice's brightness is multiplied by 1 - smoothstep(near, far, d), where d
 * is the player-to-fragment distance with its vertical part stretched by s:
 * d = |(dx, s*dy, dz)|. near and far scale with the footprint L, like the
 * veil, so a wall comes in as the haze in front of it thins; s = far/(reach*H)
 * puts the roof's outer edge at reach*H above the player (H the roof height).
 * Set W1 (0.10 L, 0.36 L, 0.75 H, the designer): no roof from street level,
 * the roof begins to show from about a quarter of the height and is 43 %
 * present straight overhead from half way up. */
#define GP_HAZE_REVEAL_NEAR 0.10
#define GP_HAZE_REVEAL_FAR 0.36
#define GP_HAZE_REVEAL_ROOF 0.75
/* Shader coefficients: reveal = clamp(d*out[0]+out[1], 0, 1), then smoothed,
 * with out[2] = s the vertical stretch. All zero (off) for invalid input. */
static inline int gp_haze_reveal_coefficients(double footprint,double roof,double near_depth,double far_depth,double reach,float out[3]){
    out[0]=out[1]=out[2]=0;
    if(!(footprint>0)||!(roof>0)||!(near_depth>=0)||!(far_depth>near_depth)||!(reach>0)||!isfinite(footprint*roof*far_depth*reach))return 0;
    const double n=near_depth*footprint,f=far_depth*footprint;
    out[0]=(float)(1/(f-n));out[1]=(float)(-n/(f-n));out[2]=(float)(f/(reach*roof));return 1;
}
/* The stretched distance of a player-relative offset; units. */
static inline double gp_haze_reveal_distance(const double rel[3],double stretch){
    return sqrt(rel[0]*rel[0]+stretch*stretch*rel[1]*rel[1]+rel[2]*rel[2]);
}
/* CPU reference: the smoothed reveal (1 hides the lattice fully) at a
 * player-relative offset; the shader multiplies by 1 - this value. */
static inline double gp_haze_reveal_hidden(const double rel[3],double footprint,double roof,double near_depth,double far_depth,double reach){
    float c[3];
    if(!gp_haze_reveal_coefficients(footprint,roof,near_depth,far_depth,reach,c))return 0;
    double t=gp_haze_reveal_distance(rel,c[2])*c[0]+c[1];t=t<0?0:t>1?1:t;
    return t*t*(3-2*t);
}
/* Furthest (trade D, 19 December 2026). The radius at which the
 * veil alone passes transmission t: (k*R)^2 = ln(1/t), k = sqrt(tau_veil)/L.
 * The layer only removes more, so the sphere is conservative in every
 * direction. D deliberately fades some still-visible buildings, from
 * about 0.45 L to 0.60 L at the standard veil strength of 3.0. */
#define GP_HAZE_MATCH_T_START 0.545
#define GP_HAZE_MATCH_T_END 0.34
static inline double gp_haze_match_radius(double footprint,double tau_veil,double t){
    if(!(footprint>0)||!(tau_veil>0)||!(t>0)||!(t<1))return INFINITY;
    return footprint*sqrt(log(1/t)/tau_veil);
}
typedef struct {double blend,density,veil;int bounded;} gp_haze_tuning;
static inline gp_haze_tuning gp_haze_tune(double radius,double footprint,int atmospheric,int have_planes,
    double tau_layer,double tau_veil){
    const double r1=276736,r2=1048576,sigma0=1./262144;
    gp_haze_tuning t={radius>r1?fmin(1,log(radius/r1)/log(r2/r1)):0,atmospheric?sigma0:0,0,0};
    if(!(footprint>0))t.blend=0;
    if(t.blend>0&&t.density>0){
        double layer=tau_layer>0?fmin(sigma0,tau_layer/footprint):sigma0;
        t.density=sigma0*pow(layer/sigma0,t.blend);t.veil=sqrt(t.blend*tau_veil)/footprint;
    }
    t.bounded=t.blend>0&&have_planes;
    return t;
}
#endif
