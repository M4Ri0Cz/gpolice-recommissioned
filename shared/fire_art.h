/* The fire's pictures: our own drawings for each type of the original's animated fires (docs/WEAPON-EFFECTS.md).
 *
 * The same in both games: FIRE_CELL x FIRE_CELL texels each, RGB on black. The atlas is laid out for every type at once,
 * FIRE_CELLS places in one 2048 x 1024 texture; a type a game does not draw leaves its places black. The sequel packs
 * expla, xo, 2klam and 4klam in this order (FireArt.bin, FIRE_PICTURES pictures; fire_art.py), G-Police all seven
 * (scripts/card_pictures.py).
 *
 * TIME. `tau` counts the original's frames: frame i of the original stands from i - 1 to i. Picture k of a type is
 * the state at at[k]; between two of them the card shows both, each with its share, and after the last that one
 * fades to nothing at `end`. The share is held at either picture for a quarter of the way and eased between, so that
 * what flies out of the fire seldom stands half-lit at two places. SIZE. The original's sprite fills `fill` of our cell, the rest is room for what flies
 * out of it, so the card is 1 / fill times as wide as that sprite. GLARE. Where the game has bloom on the hot parts of
 * its effects, a fire's gain is `gain` until `hot` and falls to 1 at `cold`, both moments of tau (fire_gain()). */
#ifndef FIRE_ART_H
#define FIRE_ART_H
#include <math.h>
enum { FIRE_CELL=128, FIRE_CELLS=128, FIRE_PICTURES=55 };
enum { FIRE_EXPLA, FIRE_XO,                 /* GpExp2 (the sequel's SHP 4942-4956), GpExp01_2 (SHP 4957-4969) */
       FIRE_KLAM1, FIRE_KLAM2, FIRE_KLAM3, FIRE_KLAM4, FIRE_FBMB, FIRE_TYPES };   /* GpKlm1 to GpKlm4 and GpFbmbx: G-Police's; of them the sequel's ground fires use 2klam and 4klam */
typedef struct {
    short first,pictures;   /* its places in the atlas */
    float frames;           /* of the original's run */
    float fill,end;
    float gain,hot,cold;
    float at[16];
} fire_type;
#define FIRE_KLAM_AT {.5f,1.f,1.5f,2.5f,3.5f,4.5f,5.5f,6.5f,7.5f,8.5f,9.5f,11.5f,14.5f,17.5f,20.5f,23.5f}
static const fire_type fire_types[FIRE_TYPES]={
    {0,13,15.f,.8f,12.5f,1.4f,3.f,7.f,{.5f,1.f,1.5f,2.5f,3.5f,4.5f,5.5f,6.5f,7.5f,8.5f,9.5f,10.5f,11.5f}},
    {13,10,13.f,.8f,10.5f,1.2f,2.f,5.f,{.5f,1.5f,2.5f,3.5f,4.5f,5.5f,6.5f,7.5f,8.5f,9.5f}},
    /* `hot` and `cold` stand two frames before and after the last frame of the original with 20 white texels or more. */
    {23,16,28.f,.9f,25.5f,1.4f,7.f,11.f,FIRE_KLAM_AT},{39,16,28.f,.9f,25.5f,1.4f,8.f,12.f,FIRE_KLAM_AT},
    {55,16,28.f,.9f,25.5f,1.4f,6.f,10.f,FIRE_KLAM_AT},{71,16,28.f,.9f,25.5f,1.4f,5.f,9.f,FIRE_KLAM_AT},
    /* GpFbmbx has no such frame: xo's gain and moments, by its own number of frames. */
    {87,16,25.f,.9f,25.5f,1.2f,2.f*25.f/13.f,5.f*25.f/13.f,
        {.5f,1.f,1.5f,2.5f,3.5f,4.5f,5.5f,6.5f,7.5f,9.5f,11.5f,13.5f,15.5f,17.5f,19.5f,22.5f}}};
/* The pictures at a moment: the way *t from place *a to place *b, and *light, what the last keeps as it fades. 0: over. */
static inline int fire_pictures(const fire_type *type,float tau,int *a,int *b,float *t,float *light){
    const int last=type->pictures-1;int k=0;
    if(!(tau<type->end))return 0;
    *light=1.f;*t=0.f;
    if(tau>=type->at[last]){*a=*b=type->first+last;*light=1.f-(tau-type->at[last])/(type->end-type->at[last]);return 1;}
    if(tau<=type->at[0]){*a=*b=type->first;return 1;}
    while(tau>=type->at[k+1])k++;
    *a=type->first+k;*b=*a+1;*t=(tau-type->at[k])/(type->at[k+1]-type->at[k]);
    *t=(*t-.25f)*2.f;*t=*t<0.f?0.f:*t>1.f?1.f:*t;*t*=*t*(3.f-2.f**t);
    return 1;
}
/* The bloom gain at a moment, in steps of .1, so that the cards of a frame share a few draws. among: its share (0 to 1) of
 * the glare, among the fires it stands with. */
static inline float fire_gain(const fire_type *type,float tau,float among){
    const float heat=(type->cold-tau)/(type->cold-type->hot);
    return 1.f+.1f*floorf((type->gain-1.f)*(heat<0.f?0.f:heat>1.f?1.f:heat)*among*10.f+.5f);
}
#endif
