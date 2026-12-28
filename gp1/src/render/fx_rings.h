/* Rings drawn from one small atlas: the shockwave and the PLASMA's rings.
 *
 * The same in both games (C and C++). The atlas, its cells and every number of the bands are baked into
 * weapon_fx_assets.h by scripts/weapon_fx_blender.py from scripts/rings_atlas.py and scripts/rings_geometry.py, and
 * this is rings_geometry.py's drawing, corner for corner. Each game's own part is small: put the nine levels in a
 * texture (fx_ring_atlas), place the corners, draw them (G-Police: fx_art.inc and ring_bands.inc).
 *
 * BANDS. A ring is a flat band of few quads in its own plane, one strip of the atlas laid across it. The strips are
 * drawn for exactly this band: every texel holds what a true circle has at the place the texel lands on. So the number
 * of segments, the corner a quad is cut from and the texture coordinates are part of the picture, not a detail level.
 * Change none of them without drawing the atlas anew.
 *
 * LIGHT. A corner has one level, 0 to 1, that multiplies the texel's colour; the result is added to the picture. The
 * levels of the atlas are its own (never the driver's), scaled so that a small ring keeps its light. */
#ifndef FX_RINGS_H
#define FX_RINGS_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include "weapon_fx_assets.h"

enum { FX_RING_CORNERS=2*(GP_FX_RING_WASH_SEGMENTS+1)+4*(GP_FX_RING_ARC_SEGMENTS+1)+2*(GP_FX_RING_LINE_SEGMENTS+1)+4*GP_FX_RING_FILAMENTS,
       FX_RING_INDICES=6*(GP_FX_RING_WASH_SEGMENTS+2*GP_FX_RING_ARC_SEGMENTS+GP_FX_RING_LINE_SEGMENTS+GP_FX_RING_FILAMENTS) };
#define FX_RING_SKIP (1.f/510.f)       /* a piece below this level is not drawn: half a step of 255 */
#define FX_RING_WASH_END (13.f/15.f)   /* the wall ring's wash is gone from this progress on, */
#define FX_RING_FILAMENT_END (6.f/15.f) /* and its filaments from this one */
#define FX_RING_ARC_PIXELS 96.f        /* below this line radius on the screen the arcs have half their segments, */
#define FX_RING_FILAMENT_PIXELS 20.f   /* and below this one there are no filaments */
#define FX_RING_REACH 1.49f            /* no corner of a wall's ring is farther out than this, in line radii */

/* x, y: in the ring's plane, in the units of the original shape at scale 256. u, v: 0 to 1 over the atlas. */
typedef struct { float x,y,u,v,level; } fx_ring_corner;
typedef struct { unsigned corners,indices;fx_ring_corner corner[FX_RING_CORNERS];uint16_t index[FX_RING_INDICES]; } fx_ring_mesh;
/* The wall ring's levels, all 1 as designed, and the hit's flicker for this frame (arcs and filaments). */
typedef struct { float line,wash,arcs,filaments,flicker; } fx_ring_light;

/* The atlas' levels as RGBA8, largest first, in one allocation at levels[0] (free that). curve: the Gamma Correction
 * table, or NULL. 0 when memory runs out. */
static inline int fx_ring_atlas(uint8_t *levels[GP_FX_RING_LEVELS],const uint8_t *curve){
    uint8_t *to=(uint8_t *)malloc((size_t)GP_FX_RING_TEXELS*4);const uint8_t *from=gp_fx_ring_texels;
    levels[0]=to;
    if(!to)return 0;
    for(int l=0;l<GP_FX_RING_LEVELS;l++){
        const int side=GP_FX_RING_SIZE>>l;levels[l]=to;
        for(int i=0;i<side*side;i++){for(int k=0;k<3;k++)*to++=curve?curve[*from++]:*from++;*to++=255;}
    }
    return 1;
}
static inline float fx_ring_clip(float v){return v<0?0:v>1.f?1.f:v;}
/* A corner's place on the unit circle. Every band has 12, 16 or 32 segments: 96 parts hold them all. */
static inline const float *fx_ring_circle(unsigned part){
    enum { PARTS=96 };static float at[PARTS+1][2];
    if(!(at[0][0]>0))for(unsigned i=PARTS+1;i-->0;){const double a=6.283185307179586*(double)(i%PARTS)/PARTS;at[i][0]=(float)cos(a);at[i][1]=(float)sin(a);}
    return at[part];
}
/* band() of rings_geometry.py. inner, outer: the circles. v0, v1: texels within the cell. each: every segment shows
 * v0 to v1, the next one v1 to v0 and cut along its other diagonal. */
static inline void fx_ring_band(fx_ring_mesh *m,float inner,float outer,unsigned segments,float turn,unsigned cell,float v0,float v1,int each,float level){
    if(!(level>=FX_RING_SKIP))return;
    const uint16_t *c=gp_fx_ring_cells[cell];const unsigned base=m->corners,n=segments+1;
    const float left=(float)(c[0]+GP_FX_RING_GUTTER)/GP_FX_RING_SIZE,right=(float)(c[0]+c[2]-GP_FX_RING_GUTTER)/GP_FX_RING_SIZE;
    const float ct=turn!=0?cosf(turn):1.f,st=turn!=0?sinf(turn):0;
    for(unsigned i=0;i<n;i++){
        const float *a=fx_ring_circle(i*(96u/segments)),x=a[0]*ct-a[1]*st,y=a[0]*st+a[1]*ct;
        const float v=((float)c[1]+(each?(i&1?v1:v0):v0+(v1-v0)*(float)i/(float)segments))/GP_FX_RING_SIZE;
        const fx_ring_corner in={x*inner,y*inner,left,v,level},out={x*outer,y*outer,right,v,level};
        m->corner[base+i]=in;m->corner[base+n+i]=out;
    }
    uint16_t *at=m->index+m->indices;
    for(unsigned i=0;i<segments;i++){
        const uint16_t a=(uint16_t)(base+i),b=(uint16_t)(a+1),d=(uint16_t)(a+n),e=(uint16_t)(d+1);
        /* From the second inner corner to the first outer one; in every second quad of `each` along the other diagonal. */
        if(each&&i&1){*at++=a;*at++=b;*at++=e;*at++=a;*at++=e;*at++=d;}
        else{*at++=a;*at++=b;*at++=d;*at++=b;*at++=e;*at++=d;}
    }
    m->corners+=2*n;m->indices+=6*segments;
}
/* shock_ring(): one wave, a young strip and an old one, each on its own band. progress: (frame + part) / 10. turn: the
 * ring's own, from its seed, fixed for its life. 64 triangles, 32 once the young strip is gone (progress .85). */
static inline void fx_ring_shock(fx_ring_mesh *m,float progress,float turn,float level){
    m->corners=m->indices=0;
    const float k=fx_ring_clip(progress)*GP_FX_RING_SHOCK_STEPS,at=turn+gp_fx_ring_shock_drift*progress;
    const unsigned first=k<GP_FX_RING_SHOCK_STEPS-1?(unsigned)k:GP_FX_RING_SHOCK_STEPS-1;
    for(unsigned i=0;i<2;i++){
        const float *t=gp_fx_ring_shock_level[i],part=k-(float)first;
        fx_ring_band(m,gp_fx_ring_shock_band[i][0],gp_fx_ring_shock_band[i][1],GP_FX_RING_SHOCK_SEGMENTS,at,GP_FX_RING_SHOCK_YOUNG+i,
                     GP_FX_RING_PAD+.5f,GP_FX_RING_PAD+.5f+GP_FX_RING_PERIOD,0,level*(t[first]*(1.f-part)+t[first+1]*part));
    }
}
/* plasma_line(): the line and ember of a PLASMA ring of any age. The ring shows the age it has last reached, dimmed to
 * what its line has between that one and the next. The ages stand closer where the line changes fast, so that each step
 * is about as large as the others. 24 triangles. */
static inline void fx_ring_line(fx_ring_mesh *m,float progress,float turn,float level){
    const float p=fx_ring_clip(progress);unsigned age=0;
    while(age<GP_FX_RING_AGES-2&&p>=gp_fx_ring_line_at[age+1])age++;
    const float part=fx_ring_clip((p-gp_fx_ring_line_at[age])/(gp_fx_ring_line_at[age+1]-gp_fx_ring_line_at[age]));
    const float light=(gp_fx_ring_line_light[age]*(1.f-part)+gp_fx_ring_line_light[age+1]*part)/gp_fx_ring_line_light[age];
    const float top=(float)(age%GP_FX_RING_AGE_COLUMN*GP_FX_RING_AGE_ROWS)+.5f;
    fx_ring_band(m,gp_fx_ring_line_band[0]*gp_fx_ring_line,gp_fx_ring_line_band[1]*gp_fx_ring_line,GP_FX_RING_LINE_SEGMENTS,turn,
                 GP_FX_RING_LANCE+age/GP_FX_RING_AGE_COLUMN,top,top+(GP_FX_RING_AGE_ROWS-1),1,level*(light<1.f?light:1.f));
}
/* hashed(): an even number in 0 to 1 from whole numbers. */
static inline float fx_ring_hash(uint32_t a,uint32_t b,uint32_t c,uint32_t d){
    const uint32_t key[4]={a,b,c,d};uint32_t h=2166136261u;
    for(int i=0;i<4;i++){h=(h^key[i])*16777619u;h^=h>>15;}
    h*=2246822519u;h^=h>>13;
    return (float)((double)h/4294967296.);
}
/* wall_ring(): the ring where a lance strikes: wash, two sets of arcs running against each other, line, filaments.
 * pixels: the line's radius on the screen. time_ms: since the ring began. */
static inline void fx_ring_wall(fx_ring_mesh *m,float progress,float pixels,float turn,float time_ms,uint32_t seed,const fx_ring_light *light){
    const float p=fx_ring_clip(progress),L=gp_fx_ring_line;
    m->corners=m->indices=0;
    if(p<FX_RING_WASH_END)
        fx_ring_band(m,gp_fx_ring_wash_band[0]*L,gp_fx_ring_wash_band[1]*L,GP_FX_RING_WASH_SEGMENTS,turn,GP_FX_RING_WASH,
                     GP_FX_RING_WASH_PAD+.5f,GP_FX_RING_WASH_PAD+.5f+GP_FX_RING_WASH_PERIOD,0,light->wash*powf(1.f-p,1.2f));
    enum { HALVES=sizeof gp_fx_ring_arc_half/sizeof *gp_fx_ring_arc_half };
    float half=gp_fx_ring_arc_half[0][1];
    for(unsigned i=1;i<HALVES;i++){
        const float *a=gp_fx_ring_arc_half[i-1],*b=gp_fx_ring_arc_half[i];
        if(p>=b[0])half=b[1];
        else if(p>a[0])half=a[1]+(b[1]-a[1])*(p-a[0])/(b[0]-a[0]);
    }
    const float rise=.35f+p*6.f,arcs=light->arcs*powf(1.f-p,1.3f)*(rise<1.f?rise:1.f)*light->flicker;
    for(unsigned i=0;i<2;i++)
        fx_ring_band(m,(1.f-half)*L,(1.f+half)*L,pixels>=FX_RING_ARC_PIXELS?GP_FX_RING_ARC_SEGMENTS:GP_FX_RING_ARC_SEGMENTS/2,turn+gp_fx_ring_arc_turn[i]*p,
                     GP_FX_RING_ARCS_A+i,GP_FX_RING_PAD+.5f,GP_FX_RING_PAD+.5f+GP_FX_RING_PERIOD,0,arcs);
    fx_ring_line(m,p,turn,light->line);
    if(!(p<FX_RING_FILAMENT_END)||!(pixels>=FX_RING_FILAMENT_PIXELS))return;
    const uint32_t step=(uint32_t)(time_ms/gp_fx_ring_filament_ms);
    for(unsigned k=0;k<GP_FX_RING_FILAMENTS;k++){
        const float *f=gp_fx_ring_filaments[k],life=fx_ring_clip((p-f[3])/.06f)*fx_ring_clip((f[4]-p)/.1f);
        const float level=light->filaments*life*(.55f+.45f*fx_ring_hash(seed,k,step,1))*light->flicker;
        if(!(level>=FX_RING_SKIP))continue;
        const unsigned shape=(unsigned)(fx_ring_hash(seed,k,step,2)*4.f)&3u;const uint16_t *c=gp_fx_ring_cells[GP_FX_RING_FILAMENT0+shape%2];
        const float a0=turn+f[0],a1=a0+f[2]*f[1],grown=p/.2f,far=L*(1.f+f[1]*(.75f+.25f*(grown<1.f?grown:1.f)));
        const float rx=cosf(a0)*L,ry=sinf(a0)*L,tx=cosf(a1)*far,ty=sinf(a1)*far,ax=tx-rx,ay=ty-ry;
        const float w=gp_fx_ring_filament_half*L/sqrtf(ax*ax+ay*ay),sx=-ay*w,sy=ax*w;
        const float u0=(float)c[0]/GP_FX_RING_SIZE,u1=(float)(c[0]+c[2])/GP_FX_RING_SIZE,left=shape<2?u0:u1,right=shape<2?u1:u0;
        const float v0=(float)(c[1]+GP_FX_RING_GUTTER)/GP_FX_RING_SIZE,v1=(float)(c[1]+c[3]-GP_FX_RING_GUTTER)/GP_FX_RING_SIZE;
        const fx_ring_corner q[4]={{rx-sx,ry-sy,left,v0,level},{rx+sx,ry+sy,right,v0,level},{tx-sx,ty-sy,left,v1,level},{tx+sx,ty+sy,right,v1,level}};
        const unsigned base=m->corners;uint16_t *at=m->index+m->indices;
        for(unsigned i=0;i<4;i++)m->corner[base+i]=q[i];
        at[0]=(uint16_t)base;at[1]=(uint16_t)(base+1);at[2]=(uint16_t)(base+2);at[3]=(uint16_t)(base+1);at[4]=(uint16_t)(base+3);at[5]=(uint16_t)(base+2);
        m->corners+=4;m->indices+=6;
    }
}
#endif
