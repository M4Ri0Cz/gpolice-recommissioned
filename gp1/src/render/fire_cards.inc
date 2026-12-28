/* Fire cards in the world (fx_card.h, fire_art.h): part of weapon_fx.c.
 *
 * Every explosion burns in cards (GP_FX_FIREBALL): a flat animated picture that faces the camera, additive and
 * depth-tested like every other shape here, where the original's sprite stands and as large as that is. It fades into
 * the surface it burns on, where that is known (fx_card_sink()). What it costs: the corners of the parts that hold light
 * (at most 2 x 81), their triangles (at most 256 for two pictures) and nothing at all when it is off the screen, under
 * two pixels wide or black. Cards of one atlas and one bloom gain go out in one draw (fx_art.inc).
 *
 * All cards share one atlas of 2048 x 1024 (scripts/card_pictures.py; its pictures are packed in weapon_fx_assets.h).
 * The BEACON's are small flat ones (fx_card_parts.h): one quad for a picture, two while one becomes the next. */
#include "../../../shared/fire_art.h"
#include "../../../shared/fx_card.h"
#include "fx_card_parts.h"
#include <zlib.h>
typedef struct { uint32_t texture;unsigned gamma;fx_card_atlas layout; } fire_atlas;
typedef struct {
    int a,b;float t;     /* from picture a to picture b: t of the way */
    float half;          /* half the card's width, in the placement's mesh units */
    float turn;          /* about the line of sight, radians */
    const fire_ground *ground; /* what it sinks into, or NULL: it is flat */
    float rgb[3];        /* its colour with its light, 0 to 1: 1 is the picture as it is */
    float bloom;         /* the bloom gain (emission_gain): 0 none, 1 the usual, up to GP_RENDER_EMISSION_MAX for glare */
} fire_card;
_Static_assert((int)GP_FX_CARD_PLACE==(int)FIRE_CELL&&(int)GP_FX_CARD_PLACES==(int)FIRE_CELLS,"the fires' places are the atlas'");

static struct { fire_atlas art;int refused; } cards; /* the atlas of all cards */

/* The packed pictures in their places, GP_FX_CARD_PLACES of GP_FX_CARD_PLACE x GP_FX_CARD_PLACE RGB: free it. */
static uint8_t *card_pictures(void){
    enum { PICTURE=GP_FX_CARD_PLACE*GP_FX_CARD_PLACE*3 };
    uint8_t *all=(uint8_t *)calloc(GP_FX_CARD_PLACES,PICTURE),*packed=(uint8_t *)malloc(GP_FX_CARD_BYTES),*from=packed;
    uLongf bytes=GP_FX_CARD_BYTES;
    if(all&&packed&&uncompress(packed,&bytes,gp_fx_card_packed,sizeof gp_fx_card_packed)==Z_OK&&bytes==GP_FX_CARD_BYTES)
        for(unsigned i=0;i<sizeof gp_fx_card_sets/sizeof *gp_fx_card_sets;i++){
            const size_t n=(size_t)gp_fx_card_sets[i].places*PICTURE;
            memcpy(all+(size_t)gp_fx_card_sets[i].first*PICTURE,from,n);from+=n;
        }
    else{free(all);all=NULL;}
    free(packed);return all;
}
/* Have the atlas ready, as ring_atlas_ready() does: it goes up in the first frame the game begins, which is a menu's,
 * and again only when Gamma Correction has changed. 0: the driver refused it, the log says why, and the original's
 * sprites are drawn. */
static int card_atlas_ready(void){
    fire_atlas *f=&cards.art;const unsigned gamma=fx.gamma_level?fx.gamma_level:10;int w=0,h=0;
    if(f->texture&&f->gamma==gamma&&gp_render_texture_size(f->texture,&w,&h))return 1;
    if(cards.refused)return 0;
    if(f->texture&&gp_render_texture_size(f->texture,&w,&h))gp_render_texture_release(f->texture);
    f->texture=0;fx_card_atlas_free(&f->layout);
    struct timespec t0={0},t1={0};clock_gettime(CLOCK_MONOTONIC,&t0);
    uint8_t *pictures=card_pictures();
    if(pictures&&fx_card_atlas_build(&f->layout,pictures,GP_FX_CARD_PLACE,GP_FX_CARD_PLACES,FX_CARD_GRID,2048,gamma==10?NULL:fx.curve)){
        for(unsigned i=0;i<sizeof gp_fx_card_sets/sizeof *gp_fx_card_sets;i++)if(gp_fx_card_sets[i].parts>1)
            for(unsigned k=0;k<gp_fx_card_sets[i].places;k++)fx_card_atlas_divide(&f->layout,gp_fx_card_sets[i].first+(int)k);
        fx_card_atlas_means(&f->layout,GP_FX_CARD_SMALL_EMBER); /* its smaller copies are its designer's own */
        f->texture=gp_render_fx_art(f->layout.width,f->layout.height,f->layout.levels,(const uint8_t *const *)f->layout.texels);
        fx_card_atlas_done(&f->layout);
    }
    free(pictures);
    clock_gettime(CLOCK_MONOTONIC,&t1);
    if(!f->texture){
        cards.refused=1;fprintf(stderr,"[weapon-fx] card atlas: %s; the original's sprites are drawn\n",f->layout.size?gp_render_error():"its pictures cannot be unpacked");
        fx_card_atlas_free(&f->layout);return 0;
    }
    f->gamma=gamma;
    if(fx.trace)fprintf(stderr,"[weapon-fx] card atlas %d x %d, %d levels, Gamma Correction %u, up in %.2f ms %s\n",f->layout.width,f->layout.height,f->layout.levels,
        gamma,(double)(t1.tv_sec-t0.tv_sec)*1e3+(double)(t1.tv_nsec-t0.tv_nsec)*1e-6,fx.game?"in a frame of play":"in a menu frame");
    return 1;
}
/* The surface a card burns on, in true eye space, and the card's own middle and half-width there. The engine's camera
 * matrix carries the field of view, so each of its columns has a length of its own: divided by them, camera space has
 * one measure on all three axes, which the sink's distances want. card_unit: how long column 2 is, for the depth. */
typedef struct { double centre[3],half,surface[3],normal[3],card_unit; } card_eye;
static int card_eye_read(const placement *p,const fire_ground *ground,float size,card_eye *e){
    const float *c=fx.view.c;
    memset(e,0,sizeof *e);
    for(unsigned i=0;i<3;i++){
        const double unit=sqrt((double)c[i]*c[i]+(double)c[3+i]*c[3+i]+(double)c[6+i]*c[6+i]);
        if(!(unit>1e-6))return 0;
        e->centre[i]=p->t[i]/unit;
        for(unsigned j=0;j<3;j++){e->surface[i]+=(ground->at[j]-fx.view.eye[j])*c[j*3+i]/unit;e->normal[i]+=(double)ground->normal[j]*c[j*3+i]/unit;}
        if(!i)e->half=size/unit;
        e->card_unit=unit;
    }
    return 1;
}
/* Draw one card with its middle at the placement's origin. Returns 0 only on a renderer failure. */
static int fire_card_draw(const placement *p,const fire_card *card){
    const float z=p->t[2];
    if(!(z>p->near_z)||z>p->far_z)return 1;
    /* The engine's camera matrix carries the field of view, so its columns have lengths of their own. */
    float size[2];
    for(unsigned i=0;i<2;i++)size[i]=card->half*sqrtf(p->a[i]*p->a[i]+p->a[3+i]*p->a[3+i]+p->a[6+i]*p->a[6+i]);
    const float inverse=1.f/z,w=size[0]*p->focal_x*.5f*inverse,h=size[1]*p->focal_y*.5f*inverse;
    const float x=p->origin_x+p->focal_x*p->t[0]*inverse*.5f,y=p->origin_y-p->focal_y*p->t[1]*inverse*.5f;
    const float wide=fabsf(cosf(card->turn))+fabsf(sinf(card->turn)),half_px=w<h?w:h;
    if(!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||half_px<1.f)return 1;
    if(x+w*wide<0||x-w*wide>2.f*p->origin_x+2.f||y+h*wide<0||y-h*wide>2.f*p->origin_y+2.f)return 1;
    fx_card_corner corner[FX_CARD_CORNERS];uint16_t index[FX_CARD_INDICES];unsigned indices;
    const unsigned corners=fx_card_mesh(&cards.art.layout,card->a,card->b,card->t,half_px,card->turn,card->rgb,corner,index,&indices);
    card_eye e;
    if(card->ground&&card_eye_read(p,card->ground,size[0],&e))
        indices=fx_card_sink(e.centre,e.half,p->near_z/e.card_unit,e.surface,e.normal,corner,corners,index,indices);
    if(!indices)return 1;
    for(unsigned i=0;i<corners;i++){
        gp_render_vertex *v=&fx.vertices[i];const fx_card_corner *c=&corner[i];
        /* On the screen where the flat card is; only the depth is another where it lies on its surface. The sink never
         * passes the near plane, so there is nothing to clip. */
        const float depth=p->depth_k*(1.f-p->near_z*inverse/c->depth);
        v->x=x+c->x*w;v->y=y-c->y*h;v->depth=depth<0?0:depth>1?1:depth;v->reciprocal_w=16.f*inverse;v->u=c->u;v->v=c->v;
        v->rgba[0]=c->rgb[0];v->rgba[1]=c->rgb[1];v->rgba[2]=c->rgb[2];v->rgba[3]=255;
        if(!isfinite(v->depth))return 1;
    }
    for(unsigned i=0;i<indices;i++)fx.indices[i]=index[i];
    const gp_render_material material={.blend=GP_BLEND_ONE_ONE,.depth_test=1,.world_haze=1,.emission_gain=card->bloom};
    static const uint8_t fog[3]={0,0,0};
    if(!gp_render_draw_material(&material,cards.art.texture,fx.vertices,corners,fx.indices,indices,1.f,fog))return 0;
    fx.stats.triangles+=indices/3;
    return 1;
}
/* An explosion's fire at a moment of its life: the type's pictures, where the original's sprite of the same scale stands.
 * seed: its turn's. among: the share of the glare it keeps, at medium. */
static int fire_draw(const placement *p,const fire_type *type,float progress,uint32_t seed,const fire_ground *ground,float among){
    const float tau=progress*type->frames;fire_card card={.half=SPRITE_HALF/type->fill,.turn=unit(seed)*6.2831853f,.ground=ground};float light;
    if(!fire_pictures(type,tau,&card.a,&card.b,&card.t,&light))return 1;
    card.rgb[0]=card.rgb[1]=card.rgb[2]=light;
    card.bloom=fx.level>1?fire_gain(type,tau,among):1.f;
    if(fire_card_draw(p,&card))return 1;
    fprintf(stderr,"[weapon-fx] cards: %s\n",gp_render_error());return 0;
}
/* A small flat card (fx_card_parts.h). */
typedef struct {
    int first,parts;     /* the set's first place, and its pictures a side of a place */
    int a,b;float t;     /* from picture a to picture b: t of the way */
    float half;          /* half the card's width, in units of the world */
    float wide,tall;     /* the card is this many times as wide and as high on the screen, 0: once */
    float turn;int mirror;
    float level,bloom;   /* its light, 0 to 1, and its bloom gain */
} part_card;
/* Draw one with its middle at a place in the world. Returns 0 only on a renderer failure. */
static int part_card_draw(const int32_t at[3],const part_card *card){
    static const float upright[9]={1,0,0,0,1,0,0,0,1};
    placement p;
    if(!(card->level>0)||!camera(&p,at,upright,1.f))return 1;
    const float z=p.t[2];
    if(!(z>p.near_z)||z>p.far_z)return 1;
    float size[2];
    for(unsigned i=0;i<2;i++)size[i]=card->half*sqrtf(p.a[i]*p.a[i]+p.a[3+i]*p.a[3+i]+p.a[6+i]*p.a[6+i]);
    const float inverse=1.f/z,w=size[0]*p.focal_x*.5f*inverse*(card->wide>0?card->wide:1.f),h=size[1]*p.focal_y*.5f*inverse*(card->tall>0?card->tall:1.f);
    const float x=p.origin_x+p.focal_x*p.t[0]*inverse*.5f,y=p.origin_y-p.focal_y*p.t[1]*inverse*.5f;
    const float wide=fabsf(cosf(card->turn))+fabsf(sinf(card->turn)),depth=p.depth_k*(1.f-p.near_z*inverse);
    if(!isfinite(x)||!isfinite(y)||!isfinite(w)||!isfinite(h)||!isfinite(depth))return 1;
    if(x+w*wide<0||x-w*wide>2.f*p.origin_x+2.f||y+h*wide<0||y-h*wide>2.f*p.origin_y+2.f)return 1;
    const float rgb[3]={card->level,card->level,card->level};
    fx_card_corner corner[FX_CARD_PART_CORNERS];uint16_t index[FX_CARD_PART_INDICES];unsigned indices;
    const unsigned corners=fx_card_part_mesh(&cards.art.layout,card->first,card->parts,card->a,card->b,card->t,w<h?w:h,card->turn,card->mirror,rgb,corner,index,&indices);
    if(!indices)return 1;
    for(unsigned i=0;i<corners;i++){
        gp_render_vertex *v=&fx.vertices[i];const fx_card_corner *c=&corner[i];
        v->x=x+c->x*w;v->y=y-c->y*h;v->depth=depth<0?0:depth>1?1:depth;v->reciprocal_w=16.f*inverse;v->u=c->u;v->v=c->v;
        v->rgba[0]=c->rgb[0];v->rgba[1]=c->rgb[1];v->rgba[2]=c->rgb[2];v->rgba[3]=255;
    }
    for(unsigned i=0;i<indices;i++)fx.indices[i]=index[i];
    const gp_render_material material={.blend=GP_BLEND_ONE_ONE,.depth_test=1,.world_haze=1,.emission_gain=card->bloom};
    static const uint8_t fog[3]={0,0,0};
    if(!gp_render_draw_material(&material,cards.art.texture,fx.vertices,corners,fx.indices,indices,1.f,fog)){
        fprintf(stderr,"[weapon-fx] cards: %s\n",gp_render_error());return 0;
    }
    fx.stats.triangles+=indices/3;
    return 1;
}
/* A star with its tail (the small ember's lower right quarter: two pictures of twice the width to the height). half: the
 * original quad's half-width in units of the world. Its way is the line on the screen from where it was in the last
 * picture to where it is, both seen from here; its first is the way out from the crate. Under half a pixel the last way
 * stands, and up where there is none. grown: how much of its tail is there, 1 the whole: under it the picture is cut
 * that far behind the spark, from as far as it reaches ahead. Returns 0 only on a renderer failure. */
static int star_screen(const placement *p,float out[2]){
    if(!(p->t[2]>p->near_z))return 0;
    out[0]=p->origin_x+p->focal_x*p->t[0]/p->t[2]*.5f;out[1]=p->origin_y-p->focal_y*p->t[1]/p->t[2]*.5f;
    return isfinite(out[0])&&isfinite(out[1]);
}
static int star_card_draw(crate_part *q,const int32_t at[3],float half,int picture,float grown){
    static const float upright[9]={1,0,0,0,1,0,0,0,1};
    placement p,was;float c[2],o[2];
    if(!camera(&p,at,upright,1.f)||p.t[2]>p.far_z||!star_screen(&p,c))return 1;
    if(camera(&was,q->place,upright,1.f)&&star_screen(&was,o)){
        const float x=c[0]-o[0],y=o[1]-c[1],away=hypotf(x,y);
        if(away>=.5f){q->path[0]=x/away;q->path[1]=y/away;}
    }
    const float right=q->path[0],up=right||q->path[1]?q->path[1]:1.f;
    const float size[2]={half*sqrtf(p.a[0]*p.a[0]+p.a[3]*p.a[3]+p.a[6]*p.a[6]),half*sqrtf(p.a[1]*p.a[1]+p.a[4]*p.a[4]+p.a[7]*p.a[7])};
    const float inverse=1.f/p.t[2],w=size[0]*p.focal_x*.5f*inverse,h=size[1]*p.focal_y*.5f*inverse,depth=p.depth_k*(1.f-p.near_z*inverse),reach=CRATE_STAR_BACK+CRATE_STAR_HALF;
    if(!isfinite(w)||!isfinite(h)||!isfinite(depth)||(w<h?w:h)*CRATE_STAR_HALF<1.f)return 1;
    if(c[0]+w*reach<0||c[0]-w*reach>2.f*p.origin_x+2.f||c[1]+h*reach<0||c[1]-h*reach>2.f*p.origin_y+2.f)return 1;
    const fx_card_atlas *a=&cards.art.layout;const float side=(float)a->size*.5f;
    const float u0=((float)(GP_FX_CARD_SMALL_EMBER%a->columns*a->size)+side)/(float)a->width,v0=((float)(GP_FX_CARD_SMALL_EMBER/a->columns*a->size)+side+(float)picture*side*.5f)/(float)a->height;
    const float back=CRATE_STAR_AHEAD+(CRATE_STAR_BACK-CRATE_STAR_AHEAD)*(grown<0?0:grown<1.f?grown:1.f);
    for(int k=0;k<4;k++){                            /* the back's left, the front's left, and their right */
        const float along=k&1?CRATE_STAR_AHEAD:-back,across=k>>1?-CRATE_STAR_HALF:CRATE_STAR_HALF;gp_render_vertex *v=&fx.vertices[k];
        v->x=c[0]+(right*along-up*across)*w;v->y=c[1]-(up*along+right*across)*h;
        v->depth=depth<0?0:depth>1?1:depth;v->reciprocal_w=16.f*inverse;
        v->u=u0+side/(float)a->width*((along+CRATE_STAR_BACK)/(CRATE_STAR_BACK+CRATE_STAR_AHEAD));v->v=v0+(k>>1?side*.5f/(float)a->height:0);
        v->rgba[0]=v->rgba[1]=v->rgba[2]=v->rgba[3]=255;
    }
    static const uint8_t quad[6]={0,1,2,1,3,2};
    for(unsigned k=0;k<6;k++)fx.indices[k]=quad[k];
    const gp_render_material material={.blend=GP_BLEND_ONE_ONE,.depth_test=1,.world_haze=1,.emission_gain=CRATE_STAR_BLOOM};
    static const uint8_t fog[3]={0,0,0};
    if(!gp_render_draw_material(&material,cards.art.texture,fx.vertices,4,fx.indices,6,1.f,fog)){fprintf(stderr,"[weapon-fx] cards: %s\n",gp_render_error());return 0;}
    fx.stats.triangles+=2;
    return 1;
}
