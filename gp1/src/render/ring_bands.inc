/* The shockwave and the PLASMA's rings in the world (fx_rings.h): part of weapon_fx.c.
 *
 * Flat textured bands, additive and depth-tested like every other shape here, drawn the way the fire cards are: their
 * packets take the material's bloom gain, and those of one gain that come with nothing between them but other added
 * light go out in one draw (fx_art.inc). So the rings of a lance are one draw, and so are the waves of a blast. */
#include "fx_rings.h"
#define RING_WAVE 1.f         /* the shockwave's light, at every level and every distance */
#define RING_LINE 1.f         /* the PLASMA line's light, on the lance and at the wall, */
#define RING_WASH 1.f         /* and at the wall the wash's, */
#define RING_ARCS 1.f         /* the arcs', */
#define RING_FIL 1.f          /* and the filaments', */
#define RING_BLOOM 1.f        /* the bloom gain of the original's own ring textures (bloom_catalog.h): no glare */
static struct { uint32_t texture;unsigned gamma;int refused; } ring_atlas;

/* Have the atlas ready. It goes up in the first frame the game begins, which is a menu's, and again only when Gamma
 * Correction has changed; every other call is a comparison. 0: the driver refused it, the log says why, and the
 * original's rings are drawn. */
static int ring_atlas_ready(void){
    const unsigned gamma=fx.gamma_level?fx.gamma_level:10;int w=0,h=0;
    if(ring_atlas.texture&&ring_atlas.gamma==gamma&&gp_render_texture_size(ring_atlas.texture,&w,&h))return 1;
    if(ring_atlas.refused)return 0;
    if(ring_atlas.texture&&gp_render_texture_size(ring_atlas.texture,&w,&h))gp_render_texture_release(ring_atlas.texture);
    ring_atlas.texture=0;
    struct timespec t0={0},t1={0};clock_gettime(CLOCK_MONOTONIC,&t0);
    uint8_t *levels[GP_FX_RING_LEVELS];
    if(fx_ring_atlas(levels,gamma==10?NULL:fx.curve))
        ring_atlas.texture=gp_render_fx_art(GP_FX_RING_SIZE,GP_FX_RING_SIZE,GP_FX_RING_LEVELS,(const uint8_t *const *)levels);
    free(levels[0]);
    clock_gettime(CLOCK_MONOTONIC,&t1);
    if(!ring_atlas.texture){ring_atlas.refused=1;fprintf(stderr,"[weapon-fx] ring atlas: %s; the original's rings are drawn\n",gp_render_error());return 0;}
    ring_atlas.gamma=gamma;
    if(fx.trace)fprintf(stderr,"[weapon-fx] ring atlas %d x %d, %d levels, Gamma Correction %u, up in %.2f ms %s\n",GP_FX_RING_SIZE,GP_FX_RING_SIZE,GP_FX_RING_LEVELS,
        gamma,(double)(t1.tv_sec-t0.tv_sec)*1e3+(double)(t1.tv_nsec-t0.tv_nsec)*1e-6,fx.game?"in a frame of play":"in a menu frame");
    return 1;
}
typedef struct { float cam[3],u,v,level; } ring_point;
static void ring_corner(const placement *p,const ring_point *c,gp_render_vertex *v){
    const float light=c->level*255.f;    /* the atlas has a ring's own colours */
    project(p,c->cam,v);v->u=c->u;v->v=c->v;v->rgba[0]=v->rgba[1]=v->rgba[2]=(uint8_t)(light<0?0:light>255.f?255.f:light+.5f);
}
/* Draw a ring's bands, flat in the placement's XY plane. Returns 0 only on a renderer failure. */
static int ring_draw(const placement *p,const fx_ring_mesh *m){
    ring_point at[FX_RING_CORNERS];uint16_t slot[FX_RING_CORNERS];
    if(!m->indices)return 1;
    for(unsigned i=0;i<m->corners;i++){
        const fx_ring_corner *c=&m->corner[i];
        for(unsigned q=0;q<3;q++)at[i].cam[q]=p->t[q]+c->x*p->a[q]+c->y*p->a[3+q];
        at[i].u=c->u;at[i].v=c->v;at[i].level=c->level;slot[i]=0xffff;
    }
    unsigned vertices=0,indices=0;
    for(unsigned t=0;t<m->indices;t+=3){
        const uint16_t *id=m->index+t;unsigned inside=0,beyond=0;
        for(unsigned k=0;k<3;k++){inside+=at[id[k]].cam[2]>=p->near_z;beyond+=at[id[k]].cam[2]>p->far_z;}
        if(!inside||beyond==3)continue;
        if(inside==3){
            for(unsigned k=0;k<3;k++){
                if(slot[id[k]]==0xffff){ring_corner(p,&at[id[k]],&fx.vertices[vertices]);slot[id[k]]=(uint16_t)vertices++;}
                fx.indices[indices++]=slot[id[k]];
            }
            continue;
        }
        /* Cut at the near plane, with its light and its place in the atlas, into one or two triangles. */
        const unsigned base=vertices;
        for(unsigned k=0;k<3;k++){
            const ring_point *a=&at[id[k]],*b=&at[id[(k+1)%3]];const int in0=a->cam[2]>=p->near_z,in1=b->cam[2]>=p->near_z;
            if(in0)ring_corner(p,a,&fx.vertices[vertices++]);
            if(in0!=in1){
                const float s=(p->near_z-a->cam[2])/(b->cam[2]-a->cam[2]);
                const ring_point c={{lerp(a->cam[0],b->cam[0],s),lerp(a->cam[1],b->cam[1],s),p->near_z},lerp(a->u,b->u,s),lerp(a->v,b->v,s),lerp(a->level,b->level,s)};
                ring_corner(p,&c,&fx.vertices[vertices++]);
            }
        }
        for(unsigned k=base+1;k+1<vertices;k++){fx.indices[indices++]=base;fx.indices[indices++]=k;fx.indices[indices++]=k+1;}
    }
    if(!indices)return 1;
    for(unsigned i=0;i<vertices;i++){
        const gp_render_vertex *v=&fx.vertices[i];
        if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||!isfinite(v->reciprocal_w)||v->reciprocal_w<=0)return 1;
    }
    const gp_render_material material={.blend=GP_BLEND_ONE_ONE,.depth_test=1,.world_haze=1,.emission_gain=RING_BLOOM};
    static const uint8_t fog[3]={0,0,0};
    if(!gp_render_draw_material(&material,ring_atlas.texture,fx.vertices,vertices,fx.indices,indices,1.f,fog)){
        fprintf(stderr,"[weapon-fx] rings: %s\n",gp_render_error());return 0;
    }
    fx.stats.triangles+=indices/3;
    return 1;
}
/* One wave of a shockwave. seed: the wave's own. */
static int ring_wave(const placement *p,float progress,uint32_t seed){
    fx_ring_mesh m;
    fx_ring_shock(&m,progress,unit(seed)*6.2831853f,RING_WAVE);
    return ring_draw(p,&m);
}
/* A PLASMA ring: one of a lance's, or the one where it strikes. pixels: the line's radius on the screen. */
static int ring_plasma(const placement *p,float progress,int wall,float pixels,float time_ms,uint32_t seed,float flicker){
    fx_ring_mesh m;m.corners=m.indices=0;
    if(!wall)fx_ring_line(&m,progress,0,RING_LINE);
    else{
        const fx_ring_light light={RING_LINE,RING_WASH,RING_ARCS,RING_FIL,flicker};
        fx_ring_wall(&m,progress,pixels,unit(seed)*6.2831853f,time_ms,seed,&light);
    }
    return ring_draw(p,&m);
}
