/* Remastered weapon fire (docs/WEAPON-EFFECTS.md): the generated tables, and
 * the rules for when an original shape is replaced and when it is left to
 * draw as the game drew it. The renderer, the engine view and guest memory
 * are stood in for here, so no game data is needed. */
#include "weapon_fx.h"
#include "surface_marks.h"
#include "weapon_fx_assets.h"
#include "weapon_fx_catalog.h"
#include "engine_geometry.h"
#include "native_render.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
static int setenv(const char *name,const char *value,int overwrite){
    return !overwrite&&getenv(name)?0:_putenv_s(name,value);
}
static int unsetenv(const char *name){return _putenv_s(name,"");}
#endif

static uint8_t guest[0x600000];
int hle_vm_read_owned(uint32_t address,void *out,size_t size){
    if(address>sizeof guest||size>sizeof guest-address)return 0;
    memcpy(out,guest+address,size);return 1;
}
static void put32(uint32_t a,uint32_t v){memcpy(guest+a,&v,4);}
static void put16(uint32_t a,int v){int16_t w=(int16_t)v;memcpy(guest+a,&w,2);}

/* What the stand-in renderer was given. */
typedef struct {
    int held,draws,fail;size_t triangles,unused,given;   /* given: the vertices handed over */
    float box[4],first[4],brightest[2],emission,lit_reach,widest,largest,largest_depth,largest_facing;unsigned peak;   /* lit_reach: how far from the screen's centre a clearly lit corner was drawn. widest: the largest height of a lit triangle over its longest edge (a streak's half-width). largest: the area of the largest lit triangle; largest_depth: how much nearer its nearest corner is than its farthest, as a share (0: it lies across the view). largest_facing: the area of the largest lit triangle that lies across the view (that share under 0.02) */unsigned long long light,rgb[3],each[8];   /* each: the light of each of the first eight draws */
    gp_render_material material;
} seen_state;
/* seen: the replacement meshes of the frame. after: what the aftermath drew
 * when the world pass ended (finish). */
static seen_state seen,after;
static void clear(void){int held=seen.held,fail=seen.fail;memset(&seen,0,sizeof seen);seen.held=held;seen.fail=fail;seen.box[0]=seen.box[1]=1e9f;seen.box[2]=seen.box[3]=-1e9f;}
void gp_render_suppress_draws(int enabled){seen.held=enabled;}
void gp_render_observe_suppressed(gp_render_suppressed_observer observer){(void)observer;}
/* The hook the module gives the renderer for tagged textures (the lens flare). */
static gp_render_tagged_hook tagged;
void gp_render_tagged_draws(gp_render_tagged_hook hook){tagged=hook;}
const char *gp_render_error(void){return "stand-in renderer failure";}
int gp_render_draw_material(const gp_render_material *material,uint32_t texture,const gp_render_vertex *v,size_t n,
                            const uint32_t *indices,size_t count,float visibility,const uint8_t fog[3]){
    (void)fog;
    if(seen.fail)return 0;
    assert(!seen.held);                 /* a replacement is never drawn while packets are held back */
    assert(!texture&&visibility==1.f&&count&&count%3==0);
    seen.material=*material;seen.draws++;seen.triangles+=count/3;seen.given+=n;
    if(material->emission_gain>seen.emission)seen.emission=material->emission_gain;
    static uint8_t used[GP_WEAPON_FX_MAX_VERTICES+GP_WEAPON_FX_MAX_INDICES];
    assert(n<=sizeof used);memset(used,0,n);
    for(size_t i=0;i<count;i++)if(indices[i]<n)used[indices[i]]=1;
    for(size_t i=0;i<n;i++)seen.unused+=!used[i];
    for(size_t i=0;i<count;i++){
        assert(indices[i]<n);
        const gp_render_vertex *p=&v[indices[i]];
        assert(isfinite(p->x)&&isfinite(p->y)&&p->depth>=0&&p->depth<=1&&p->reciprocal_w>0&&p->rgba[3]==255);
        const unsigned level=(unsigned)p->rgba[0]+p->rgba[1]+p->rgba[2];
        seen.light+=level;if(seen.draws<=8)seen.each[seen.draws-1]+=level;
        for(unsigned k=0;k<3;k++)seen.rgb[k]+=p->rgba[k];
        if(level>seen.peak){seen.peak=level;seen.brightest[0]=p->x;seen.brightest[1]=p->y;}
        if(level>=24){const float reach=hypotf(p->x-960.f,p->y-540.f);if(reach>seen.lit_reach)seen.lit_reach=reach;}
        /* The box is of every corner drawn: a glow's outline is black. */
        if(p->x<seen.box[0])seen.box[0]=p->x;
        if(p->y<seen.box[1])seen.box[1]=p->y;
        if(p->x>seen.box[2])seen.box[2]=p->x;
        if(p->y>seen.box[3])seen.box[3]=p->y;
    }
    for(size_t i=0;i+2<count;i+=3){
        const gp_render_vertex *a=&v[indices[i]],*b=&v[indices[i+1]],*c=&v[indices[i+2]];
        if((unsigned)a->rgba[0]+a->rgba[1]+a->rgba[2]<24&&(unsigned)b->rgba[0]+b->rgba[1]+b->rgba[2]<24&&(unsigned)c->rgba[0]+c->rgba[1]+c->rgba[2]<24)continue;
        const float ab=hypotf(b->x-a->x,b->y-a->y),bc=hypotf(c->x-b->x,c->y-b->y),ca=hypotf(a->x-c->x,a->y-c->y);
        const float longest=ab>bc?(ab>ca?ab:ca):(bc>ca?bc:ca);
        if(longest>0){const float height=fabsf((b->x-a->x)*(c->y-a->y)-(c->x-a->x)*(b->y-a->y))/longest;if(height>seen.widest)seen.widest=height;}
        const float area=.5f*fabsf((b->x-a->x)*(c->y-a->y)-(c->x-a->x)*(b->y-a->y));
        const float w0=a->reciprocal_w,w1=b->reciprocal_w,w2=c->reciprocal_w;
        const float nearest=w0>w1?(w0>w2?w0:w2):(w1>w2?w1:w2),farthest=w0<w1?(w0<w2?w0:w2):(w1<w2?w1:w2);
        if(area>seen.largest){seen.largest=area;seen.largest_depth=(nearest-farthest)/nearest;}
        if(nearest-farthest<nearest*.02f&&area>seen.largest_facing)seen.largest_facing=area;
    }
    /* first: the box of the frame's first draw alone (an effect's first layer). */
    if(seen.draws==1)memcpy(seen.first,seen.box,sizeof seen.first);
    return 1;
}
/* The medium level's renderer half: what it was switched to and handed. */
static struct {
    int glare,enabled,calls;unsigned count;
    gp_render_fx_light lights[GP_RENDER_FX_LIGHTS];gp_render_fx_view view;
} cast;
void gp_render_fx_glare_enable(int enabled){cast.glare=enabled;}
void gp_render_fx_lights_enable(int enabled){cast.enabled=enabled;}
int gp_render_fx_lights_available(void){return cast.enabled;}
int gp_render_fx_lights(const gp_render_fx_view *view,const gp_render_fx_light *lights,unsigned count){
    assert(view&&lights&&count&&count<=GP_RENDER_FX_LIGHTS);
    cast.calls++;cast.count=count;cast.view=*view;memcpy(cast.lights,lights,count*sizeof *lights);
    return 1;
}
static gp_render_phase phase=GP_RENDER_GAME;
int gp_native_engine_active(void){return 1;}
int gp_native_engine_phase(gp_render_phase *out){*out=phase;return 1;}
int gp_native_engine_view(gp_engine_view *out){memset(out,0,sizeof *out);out->near_depth=16;out->far_depth=65536;return 1;}

/* A scene: the camera at the origin looking along +Z with the engine's
 * field-of-view factor in its matrix, and one shape record per kind. */
enum { EYE=0x100000, RECORD=0x200000, PAYLOAD=0x210000, TRANSFORM=0x220000, MODEL=0x230000, PARENT=0x240000, STEP=0x1000,
       DISTANCE=40000, FOCAL=1280 };
static const float fov=.5625f;
static const gp_weapon_fx_source *source_of(int kind,int variant){
    for(size_t i=0;i<sizeof gp_weapon_fx_sources/sizeof *gp_weapon_fx_sources;i++)
        if(gp_weapon_fx_sources[i].kind==kind&&gp_weapon_fx_sources[i].variant==variant&&!gp_weapon_fx_sources[i].frame)return &gp_weapon_fx_sources[i];
    assert(!"kind is in the catalogue");return NULL;
}
static uint32_t record(int slot,int kind,int variant,int scale,int z){
    const gp_weapon_fx_source *source=source_of(kind,variant);
    const uint32_t r=RECORD+slot*STEP,payload=PAYLOAD+slot*STEP,transform=TRANSFORM+slot*STEP,model=MODEL+slot*STEP;
    put32(r+0x14,payload);put32(payload-24,source->size);put32(payload-20,0);put32(payload-12,source->location);
    put32(r+0x18,transform);put32(r+0x1c,model);
    memset(guest+transform,0,0x4c);
    put16(transform,16384);put16(transform+8,16384);put16(transform+16,16384);
    put32(transform+0x16+8,(uint32_t)z);put16(transform+0x4a,scale);
    put32(model+0x0c,0);
    return r;
}
static void scene(void){
    memset(guest,0,sizeof guest);
    put32(0x509e90,1000);put32(0x541d60,EYE);
    put16(0x53dea4,(int)(16384*fov));put16(0x53dea4+8,(int)(16384*fov));put16(0x53dea4+16,16384);
    put16(0x53e05c,FOCAL);put16(0x53e05e,FOCAL);put32(0x5429d0,960);put32(0x5429d4,540);
    guest[0x504fdf]=10;
}
/* End the world pass. What the aftermath draws there is counted apart, so
 * `seen` stays the frame's replacement meshes. */
static void finish(void){
    const seen_state meshes=seen;
    clear();
    gp_weapon_fx_world_complete();
    after=seen;seen=meshes;
}
/* One shape draw at the outermost level of a game frame. */
static int draw(uint32_t r){
    clear();
    gp_weapon_fx_frame_begin(phase==GP_RENDER_GAME);
    gp_weapon_fx_shape_begin(r);
    const int held=seen.held;
    gp_weapon_fx_shape_end();
    assert(!seen.held);
    finish();
    return held;
}
/* One shape draw as a part of another model (the engine's level 2), as a
 * missile's flame and a Starburst's bolt are drawn. */
static int draw_part(uint32_t r){
    clear();
    gp_weapon_fx_frame_begin(1);
    gp_weapon_fx_shape_begin(0);
    gp_weapon_fx_shape_begin(r);
    const int held=seen.held;
    gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_end();
    finish();
    return held;
}
static uint64_t missiles(void){gp_weapon_fx_stats t;gp_weapon_fx_stats_read(&t);return t.missiles;}
static uint64_t flares(void){gp_weapon_fx_stats t;gp_weapon_fx_stats_read(&t);return t.flares;}
/* Several shapes in one frame; returns how many were replaced. */
static int draw_all(const uint32_t *records,int count){
    int replaced=0;
    clear();
    gp_weapon_fx_frame_begin(1);
    for(int i=0;i<count;i++){
        gp_weapon_fx_shape_begin(records[i]);replaced+=seen.held;
        gp_weapon_fx_shape_end();
    }
    return replaced;
}
static uint64_t particles(void){gp_weapon_fx_stats t;gp_weapon_fx_stats_read(&t);return t.particles;}
static uint64_t ribbons(void){gp_weapon_fx_stats t;gp_weapon_fx_stats_read(&t);return t.ribbons;}

static void tables(void){
    const size_t count=sizeof gp_weapon_fx_sources/sizeof *gp_weapon_fx_sources;
    assert(count);
    for(size_t i=0;i<count;i++){
        const gp_weapon_fx_source *s=&gp_weapon_fx_sources[i];
        assert(!i||s[-1].location<s->location);       /* the lookup is a binary search */
        assert(s->kind<GP_FX_KINDS&&s->frames&&s->frame<s->frames&&s->size);
        assert(gp_weapon_fx_match(s->location,s->size)==s);
        assert(!gp_weapon_fx_match(s->location,s->size+1u));
        assert(i+1==count||s[1].location!=s->location+1u?!gp_weapon_fx_match(s->location+1u,s->size):1);
    }
    assert(!gp_weapon_fx_match(0,211));
    /* No heat is no light, and such triangles are skipped. The tracer ramps
     * are the exception: they start at the original texture's dark tail colour. */
    for(unsigned id=GP_FX_PALETTE_FIRE;id<GP_FX_PALETTES;id++)
        assert(!gp_fx_palettes[id][0][0]&&!gp_fx_palettes[id][0][1]&&!gp_fx_palettes[id][0][2]);
    for(unsigned id=GP_FX_PALETTE_TRACER_ORANGE;id<GP_FX_PALETTE_FIRE;id++)
        assert(gp_fx_palettes[id][255][0]==252&&gp_fx_palettes[id][255][1]==252&&gp_fx_palettes[id][255][2]==252);
    for(unsigned d=0;d<GP_FX_DETAILS;d++)for(unsigned a=0;a<GP_FX_ASSETS;a++){
        const gp_fx_asset *asset=&gp_fx_assets[d][a],*near=&gp_fx_assets[0][a];
        assert(asset->name&&asset->frames&&asset->layers&&asset->radius>0);
        /* Every detail of an asset is the same effect: same animation, same
         * layers with the same shading, never more vertices than the nearer one. */
        assert(!strcmp(asset->name,near->name)&&asset->frames==near->frames&&asset->loop==near->loop&&
               asset->layers==near->layers&&asset->radius==near->radius);
        for(unsigned l=0;l<asset->layers;l++){
            const gp_fx_layer *layer=&asset->layer[l],*finer=&gp_fx_assets[d?d-1:0][a].layer[l];
            assert(layer->shade==finer->shade&&layer->palette==finer->palette&&layer->flags==finer->flags&&
                   layer->gain==finer->gain&&layer->power==finer->power&&layer->floor==finer->floor&&layer->bloom==finer->bloom);
            assert(layer->vertices<=finer->vertices&&layer->triangles<=finer->triangles);
            /* Round layers differ, and the bolt's discs and sheath, which are rounds too. */
            assert(layer->shade==GP_FX_SHADE_ORB||a==GP_FX_ASSET_BOLT||layer->vertices==finer->vertices);
            /* The same size at every detail. The bolt's coarser discs are a little
             * wider, so that a disc of fewer sides gives the same light. */
            const float slack=a==GP_FX_ASSET_BOLT?.005f:.001f;
            assert(layer->radius<=finer->radius*(1.f+slack)&&layer->radius>=finer->radius*(1.f-slack));
            assert(layer->vertices&&layer->vertices<=GP_WEAPON_FX_MAX_VERTICES);
            assert(layer->triangles&&layer->triangles*3u<=GP_WEAPON_FX_MAX_INDICES);
            assert(layer->shade<=GP_FX_SHADE_NORMAL&&layer->palette<GP_FX_PALETTES);
            /* A layer that turns to the screen is a flat shape in its own XY plane. */
            assert(!(layer->flags&GP_FX_LAYER_BILLBOARD)||layer->shade==GP_FX_SHADE_FLAT);
            assert(layer->gain>0&&layer->power>0&&layer->scale>0&&layer->bloom>=0&&layer->bloom<=1&&layer->radius>0);
            assert(layer->positions&&layer->heat&&layer->indices&&!!layer->normals==(layer->shade==GP_FX_SHADE_NORMAL));
            for(unsigned i=0;i<layer->triangles*3u;i++)assert(layer->indices[i]<layer->vertices);
            /* The asset's radius bounds every frame of every layer (the off-screen test relies on it). */
            for(size_t i=0;i<(size_t)asset->frames*layer->vertices;i++){
                const int16_t *p=layer->positions+i*3;
                const float x=p[0]*layer->scale,y=p[1]*layer->scale,z=p[2]*layer->scale;
                assert(sqrtf(x*x+y*y+z*z)<=asset->radius*1.001f+1);
            }
        }
    }
    /* The hypervelocity, Firestreak and Starburst missiles (13 December 2026):
     * every shape of theirs is in the catalogue (source_of fails otherwise), and
     * the layers the runtime picks by number are where it expects them. */
    source_of(GP_FX_MISSILE_GLOW,1);source_of(GP_FX_MISSILE_GLOW,2);source_of(GP_FX_MISSILE_GLOW,3);source_of(GP_FX_BOLT,0);source_of(GP_FX_BOLT,1);
    source_of(GP_FX_GLOW,0);source_of(GP_FX_GLOW,1);source_of(GP_FX_PARTICLE,0);source_of(GP_FX_BURST_HAZE,0);
    const gp_fx_asset *bolt=&gp_fx_assets[0][GP_FX_ASSET_BOLT],*mote=&gp_fx_assets[0][GP_FX_ASSET_MOTE];
    assert(!strcmp(bolt->name,"bolt")&&bolt->layers==5&&!bolt->loop);
    assert(!(bolt->layer[0].flags&GP_FX_LAYER_OUTSIDE)&&(bolt->layer[1].flags&GP_FX_LAYER_GLARE)&&(bolt->layer[2].flags&GP_FX_LAYER_OUTSIDE));
    /* 15 December 2026: the aura (3) and the hot head (4), which is at the bolt's front. */
    assert((bolt->layer[3].flags&GP_FX_LAYER_OUTSIDE)&&(bolt->layer[3].flags&GP_FX_LAYER_FADE)&&!(bolt->layer[3].flags&GP_FX_LAYER_GLARE));
    assert((bolt->layer[4].flags&GP_FX_LAYER_GLARE)&&bolt->layer[4].shade==GP_FX_SHADE_ORB&&bolt->layer[4].centre[2]>8000);
    /* A glow is the mote's round layer and a particle its star, which turns to the screen; layer 2 is a trail glow's halo. */
    assert(!strcmp(mote->name,"mote")&&mote->layers==3&&mote->layer[0].shade==GP_FX_SHADE_ORB&&mote->layer[2].shade==GP_FX_SHADE_ORB);
    assert(mote->layer[2].radius>mote->layer[0].radius*1.5f&&!(mote->layer[2].flags&GP_FX_LAYER_GLARE));
    /* The missile's flame: orb, plume, nozzle, then the halo and the corona; the trail glow has a halo too. */
    const gp_fx_asset *flame=&gp_fx_assets[0][GP_FX_ASSET_MISSILE_FLAME],*dropped=&gp_fx_assets[0][GP_FX_ASSET_TRAIL_GLOW];
    assert(flame->layers==5&&flame->loop&&flame->layer[3].radius>flame->layer[0].radius*1.5f&&(flame->layer[4].flags&GP_FX_LAYER_GLARE));
    assert(flame->layer[3].palette==GP_FX_PALETTE_GLOW&&flame->layer[4].palette==GP_FX_PALETTE_GLOW);   /* in the missile's own colours */
    assert(dropped->layers==2&&dropped->layer[1].radius>dropped->layer[0].radius*1.5f);
    /* No asset has more layers than the runtime keeps a level for. */
    for(unsigned a=0;a<GP_FX_ASSETS;a++)assert(gp_fx_assets[0][a].layers<=8);
    /* The lens flare images are known by fingerprint only; nothing else is one. */
    static const uint8_t blank[64*64*4];
    assert(!gp_weapon_fx_flare(64,64,blank,sizeof blank)&&!gp_weapon_fx_flare(16,16,blank,16*16*4)&&!gp_weapon_fx_flare(16,32,blank,16*32*4));
    assert((mote->layer[1].flags&GP_FX_LAYER_BILLBOARD)&&(mote->layer[1].flags&GP_FX_LAYER_GLARE)&&!(mote->layer[0].flags&GP_FX_LAYER_GLARE));
    /* Layer 2 of the launch puff is the ignition a Firestreak's large haze leaves out. */
    assert(gp_fx_assets[0][GP_FX_ASSET_LAUNCH_PUFF].layers>2);
}

int main(void){
    unsetenv("GP_WEAPON_FX_TRACE");unsetenv("GP_WEAPON_FX_DETAIL");
    tables();
    scene();
    const uint32_t muzzle=record(0,GP_FX_MUZZLE,0,256,DISTANCE),tracer=record(1,GP_FX_TRACER,0,364,DISTANCE),
        glow=record(2,GP_FX_MISSILE_GLOW,0,144,DISTANCE),fireball=record(3,GP_FX_FIREBALL,0,356,DISTANCE),
        haze=record(4,GP_FX_IMPACT_HAZE,0,164,DISTANCE);

    /* Original setting: nothing is drawn and nothing is held back, so every
     * original effect, the muzzle flash included, draws as the game drew it. */
    gp_weapon_fx_configure(0);assert(!gp_weapon_fx_enabled());
    assert(!draw(muzzle)&&!seen.draws);assert(!draw(tracer)&&!seen.draws);assert(!draw(fireball)&&!seen.draws);

    /* Remastered: the replacement is drawn first, additive and depth-tested
     * without writing depth, and only then are the original's packets held. */
    gp_weapon_fx_configure(1);assert(gp_weapon_fx_enabled());
    assert(draw(muzzle)&&seen.draws&&seen.triangles);
    assert(seen.material.blend==GP_BLEND_ONE_ONE&&seen.material.depth_test&&!seen.material.depth_write&&seen.material.world_haze);
    assert(draw(tracer)&&seen.draws);assert(draw(fireball)&&seen.draws);assert(draw(haze)&&seen.draws);
    gp_weapon_fx_stats stats;gp_weapon_fx_stats_read(&stats);
    assert(stats.effects==4&&stats.kinds[GP_FX_MUZZLE]==1&&stats.kinds[GP_FX_TRACER]==1&&stats.triangles);

    /* A shape the catalogue does not know, the frontend and anything after the
     * world pass are left alone. */
    put32(PAYLOAD-12,gp_weapon_fx_sources[0].location+1u);assert(!draw(muzzle)&&!seen.draws);
    put32(PAYLOAD-12,source_of(GP_FX_MUZZLE,0)->location);
    phase=GP_RENDER_FRONTEND;assert(!draw(muzzle)&&!seen.draws);phase=GP_RENDER_GAME;
    clear();gp_weapon_fx_frame_begin(1);finish();
    gp_weapon_fx_shape_begin(muzzle);assert(!seen.held&&!seen.draws);gp_weapon_fx_shape_end();

    /* If the renderer refuses the replacement, the original draws instead. */
    seen.fail=1;gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(muzzle);assert(!seen.held);gp_weapon_fx_shape_end();
    gp_weapon_fx_world_complete();seen.fail=0;

    /* The original's own parts, drawn nested inside it, stay held until the
     * replaced shape itself ends, and are not replaced a second time. */
    clear();gp_weapon_fx_frame_begin(1);
    gp_weapon_fx_shape_begin(fireball);assert(seen.held);
    const int draws=seen.draws;seen.held=0;       /* let the stand-in accept a draw if one were made */
    gp_weapon_fx_shape_begin(haze);assert(seen.draws==draws);seen.held=1;
    gp_weapon_fx_shape_end();assert(seen.held);
    gp_weapon_fx_shape_end();assert(!seen.held);
    gp_weapon_fx_world_complete();

    /* The glow shape: alone it is a missile's trail; under the IR missile it is
     * the missile's engine; under anything else it is a craft's engine glow and
     * is not weapon fire. */
    assert(draw(glow)&&seen.draws);
    clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(tracer);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_begin(0);                  /* an unresolved parent still counts as a level */
    gp_weapon_fx_shape_begin(glow);assert(!seen.held);gp_weapon_fx_shape_end();
    put32(MODEL+2*STEP+0x0c,PARENT);put32(PARENT+0x28,0x50def0+4*7000);
    gp_weapon_fx_shape_begin(glow);assert(!seen.held);gp_weapon_fx_shape_end();
    put32(PARENT+0x28,0x50def0+4*7214);
    const int before=seen.draws;
    gp_weapon_fx_shape_begin(glow);assert(seen.held&&seen.draws>before);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_end();gp_weapon_fx_world_complete();
    put32(MODEL+2*STEP+0x0c,0);

    /* Size: a sprite-kind effect is its raw half-width (3323) times the
     * transform scale / 256, through a camera matrix that carries the field of
     * view. On the view axis the orb covers the original sprite's square. */
    gp_weapon_fx_configure(1);
    const float half=FOCAL*.5f*fov*3323.f*(144/256.f)/DISTANCE;
    assert(draw(glow)&&seen.draws==2);                 /* the orb, then its halo (15 December 2026) */
    assert(fabsf(seen.brightest[0]-960)<.5f&&fabsf(seen.brightest[1]-540)<.5f);
    assert(seen.first[0]>960-half-.5f&&seen.first[2]<960+half+.5f&&seen.first[2]-seen.first[0]>2*half*.9f);
    assert(seen.first[1]>540-half-.5f&&seen.first[3]<540+half+.5f&&seen.first[3]-seen.first[1]>2*half*.9f);
    /* The halo reaches 1.9 half-widths and no further. */
    assert(seen.box[0]>960-1.9f*half-.5f&&seen.box[2]<960+1.9f*half+.5f&&seen.box[2]-seen.box[0]>2*1.9f*half*.9f);
    /* Place: off the view axis an orb still turns its brightest vertex to the
     * viewer, so the hot point stays on the effect's centre. A sphere there is
     * wider than the sprite by no more than 1 / cos(angle off the axis). */
    gp_weapon_fx_configure(1);
    put32(TRANSFORM+2*STEP+0x16,(uint32_t)12000);put32(TRANSFORM+2*STEP+0x16+4,(uint32_t)-7000);
    assert(draw(glow)&&seen.draws==2);
    const float centre_x=960+FOCAL*.5f*(12000*fov)/DISTANCE,centre_y=540-FOCAL*.5f*(-7000*fov)/DISTANCE;
    const float wider=half*sqrtf(12000.f*12000+7000.f*7000+(float)DISTANCE*DISTANCE)/DISTANCE+.5f;
    assert(fabsf(seen.brightest[0]-centre_x)<.75f&&fabsf(seen.brightest[1]-centre_y)<.75f);
    assert(seen.first[0]>centre_x-wider&&seen.first[2]<centre_x+wider&&seen.first[1]>centre_y-wider&&seen.first[3]<centre_y+wider);
    put32(TRANSFORM+2*STEP+0x16,0);put32(TRANSFORM+2*STEP+0x16+4,0);

    /* Detail: a round layer is drawn from a coarser version of its mesh when it
     * is small on screen. This glow's radius in pixels is
     * FOCAL / 2 * fov * 3323 * 144 / 256 / distance: 112, 34 and 17 here. Each
     * version has the same vertex at its centre, so the brightest colour is
     * the same and stays on the centre. */
    unsetenv("GP_WEAPON_FX_DETAIL");gp_weapon_fx_configure(1);
    const uint32_t depth=TRANSFORM+2*STEP+0x16+8;
    put32(depth,6000);assert(draw(glow)&&seen.draws==2);
    const size_t near_triangles=seen.triangles;const unsigned peak=seen.peak;
    assert(fabsf(seen.brightest[0]-960)<.5f&&fabsf(seen.brightest[1]-540)<.5f);
    put32(depth,20000);assert(draw(glow)&&seen.draws==2&&seen.peak==peak);
    const size_t middle_triangles=seen.triangles;
    assert(fabsf(seen.brightest[0]-960)<.5f&&fabsf(seen.brightest[1]-540)<.5f);
    put32(depth,DISTANCE);assert(draw(glow)&&seen.draws==2&&seen.peak==peak);
    const size_t far_triangles=seen.triangles;
    assert(fabsf(seen.brightest[0]-960)<.5f&&fabsf(seen.brightest[1]-540)<.5f);
    assert(near_triangles>middle_triangles&&middle_triangles>far_triangles&&far_triangles>=24);
    /* GP_WEAPON_FX_DETAIL draws every layer at one detail whatever its size. */
    setenv("GP_WEAPON_FX_DETAIL","0",1);gp_weapon_fx_configure(1);
    assert(draw(glow)&&seen.triangles>middle_triangles&&seen.peak==peak);
    setenv("GP_WEAPON_FX_DETAIL","2",1);gp_weapon_fx_configure(1);
    put32(depth,6000);assert(draw(glow)&&seen.triangles<middle_triangles&&seen.peak==peak);
    put32(depth,DISTANCE);
    unsetenv("GP_WEAPON_FX_DETAIL");gp_weapon_fx_configure(1);

    /* Only what reaches the screen is sent: every vertex of a packet belongs
     * to a triangle in it (the stand-in counts them). */
    assert(draw(fireball)&&seen.draws&&seen.unused==0);

    /* Behind the camera there is nothing to draw, and the original has nothing to show either. */
    put32(TRANSFORM+4*STEP+0x16+8,(uint32_t)-DISTANCE);assert(draw(haze)&&!seen.draws);
    put32(TRANSFORM+4*STEP+0x16+8,(uint32_t)DISTANCE);
    /* Across the near plane the triangles are cut, never projected from behind it (the stand-in checks every vertex). */
    put32(TRANSFORM+4*STEP+0x16+8,(uint32_t)300);assert(draw(haze));put32(TRANSFORM+4*STEP+0x16+8,(uint32_t)DISTANCE);

    /* The colours follow the game's Gamma Correction level as the original palettes do. */
    assert(draw(haze));const unsigned long long normal=seen.light;
    guest[0x504fdf]=16;assert(draw(haze));assert(seen.light>normal);
    guest[0x504fdf]=7;assert(draw(haze));assert(seen.light<normal);
    guest[0x504fdf]=10;assert(draw(haze));assert(seen.light==normal);

    /* Levels: low draws with the ordinary bloom gains and asks the renderer for
     * nothing; medium drives its hot layers past them and switches the glare
     * and the cast light on. */
    gp_weapon_fx_configure(1);assert(gp_weapon_fx_level()==1&&!cast.glare&&!cast.enabled&&!gp_weapon_fx_lights());
    assert(draw(muzzle)&&seen.emission>0&&seen.emission<=1);
    gp_weapon_fx_lights_apply();assert(!cast.calls);
    gp_weapon_fx_configure(2);assert(gp_weapon_fx_level()==2&&cast.glare&&cast.enabled&&gp_weapon_fx_lights());
    assert(draw(muzzle)&&seen.emission==GP_RENDER_FX_GLARE_GAIN&&seen.emission<=GP_RENDER_EMISSION_MAX);
    gp_weapon_fx_configure(7);assert(gp_weapon_fx_level()==2);
    gp_weapon_fx_configure(0);assert(!gp_weapon_fx_level()&&!cast.glare&&!cast.enabled);

    /* Cast light: at medium each effect of the frame names a light where it
     * stands, in the camera's space, and the list goes to the renderer once
     * the opaque world is complete. Effects in one place share a light. */
    gp_weapon_fx_configure(2);
    assert(draw(muzzle)&&!cast.calls);
    gp_weapon_fx_lights_apply();
    assert(cast.calls==1&&cast.count==1&&cast.lights[0].radius>0);
    assert(cast.lights[0].rgb[0]>0&&cast.lights[0].rgb[0]>=cast.lights[0].rgb[2]);       /* a warm light */
    assert(fabsf(cast.lights[0].position[0])<1&&fabsf(cast.lights[0].position[1])<1&&fabsf(cast.lights[0].position[2]-DISTANCE)<400);
    assert(cast.view.focal_x==FOCAL&&cast.view.origin_x==960&&cast.view.origin_y==540&&cast.view.near_z==256&&cast.view.far_z==1048576);
    assert(fabsf(cast.view.axis[0]-1/fov)<1e-3f&&fabsf(cast.view.axis[1]-1/fov)<1e-3f&&fabsf(cast.view.axis[2]-1)<1e-3f);
    gp_weapon_fx_lights_apply();assert(cast.calls==1);              /* a frame's lights are cast once */
    const uint32_t both[]={fireball,haze};
    put32(0x509e90,3000);                                           /* a new moment: nothing carries over */
    assert(draw_all(both,2)==2);finish();
    gp_weapon_fx_lights_apply();assert(cast.calls==2&&cast.count==1);
    /* More effects than the renderer takes: the strongest on screen are kept. */
    uint32_t many[24];
    for(int i=0;i<24;i++){
        many[i]=record(8+i,GP_FX_MUZZLE,0,256,DISTANCE);
        put32(TRANSFORM+(8+i)*STEP+0x16,(uint32_t)(i*9000));
    }
    assert(draw_all(many,24)==24);finish();
    gp_weapon_fx_lights_apply();assert(cast.calls==3&&cast.count==GP_RENDER_FX_LIGHTS);
    /* The renderer cannot cast it (its pass failed): nothing is handed over. */
    cast.enabled=0;assert(draw(muzzle));gp_weapon_fx_lights_apply();assert(cast.calls==3);

    /* Aftermath: a cannon hit throws sparks and leaves a hot spot, once, however
     * often the engine draws the hit. They live on the game clock. */
    gp_weapon_fx_configure(1);
    put32(0x509e90,10000);
    const uint32_t spike=record(5,GP_FX_SPIKE,0,256,DISTANCE);
    put16(TRANSFORM+5*STEP+16,-16384);                              /* the surface faces the camera */
    uint64_t count=particles();
    assert(draw(spike)&&seen.draws&&after.draws&&after.triangles>=8);
    assert(after.material.blend==GP_BLEND_ONE_ONE&&after.material.depth_test&&!after.material.depth_write&&after.material.world_haze);
    assert(particles()==count+10);
    const float started=after.box[2]-after.box[0];
    put32(0x509e90,10100);
    assert(draw(spike)&&particles()==count+10&&after.draws);
    assert(after.box[2]-after.box[0]>started);                     /* the sparks have flown outward */
    put32(0x509e90,10700);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(after.draws&&after.triangles<=10);                      /* the sparks are out; the hot spot still glows */
    put32(0x509e90,11000);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(!after.draws);
    /* The same hit after a while is a new hit. */
    put32(0x509e90,11600);assert(draw(spike)&&particles()==count+20);
    /* A paused game: the clock stands still and so does the aftermath. */
    assert(draw(spike)&&after.draws);const seen_state still=after;
    assert(draw(spike)&&after.triangles==still.triangles&&!memcmp(after.box,still.box,sizeof still.box));
    /* An explosion: embers and an afterglow, one set for the shapes of one blast. */
    put32(0x509e90,20000);count=particles();
    const uint32_t blast[]={fireball,record(6,GP_FX_FIREBALL,0,356,DISTANCE)};
    assert(draw_all(blast,2)==2);finish();
    assert(particles()==count+13&&after.draws);
    /* A rocket's flash throws fast sparks. */
    const uint32_t flash=record(7,GP_FX_FLASH,0,300,DISTANCE);
    count=particles();assert(draw(flash)&&particles()==count+14);
    /* A loaded game or a new mission: the clock jumps and nothing carries over. */
    put32(0x509e90,90000);clear();gp_weapon_fx_frame_begin(1);finish();assert(!after.draws);
    put32(0x509e90,500);clear();gp_weapon_fx_frame_begin(1);finish();assert(!after.draws);
    /* The frontend draws none of it. */
    put32(0x509e90,600);assert(draw(spike)&&after.draws);
    phase=GP_RENDER_FRONTEND;clear();gp_weapon_fx_frame_begin(0);finish();assert(!after.draws);phase=GP_RENDER_GAME;
    /* If the renderer refuses the aftermath it is skipped; the meshes still decide for themselves. */
    seen.fail=1;clear();gp_weapon_fx_frame_begin(1);finish();assert(!after.draws);seen.fail=0;
    /* Gravity pulls towards world -Y: in the game +Y is up (weapon_fx.c). A hit
     * on a floor, with the transform Mission 1's pad gives it, throws every
     * spark upward. While all nine are alive the slow ones have come back down
     * past the floor; with gravity the other way none ever would. This view
     * draws +Y towards the top of the screen. */
    put32(0x509e90,3000);
    const uint32_t floor_hit=record(8,GP_FX_SPIKE,0,256,DISTANCE);
    put16(TRANSFORM+8*STEP+8,0);put16(TRANSFORM+8*STEP+10,-16384);put16(TRANSFORM+8*STEP+14,16384);put16(TRANSFORM+8*STEP+16,0);
    count=particles();assert(draw(floor_hit)&&particles()==count+10&&after.draws);
    put32(0x509e90,3050);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(after.triangles==18&&after.box[1]<535&&after.box[3]<541);    /* nine sparks, all above the floor */
    for(uint32_t t=3100;t<=3250;t+=50){put32(0x509e90,t);clear();gp_weapon_fx_frame_begin(1);finish();}
    assert(after.triangles==18&&after.box[1]<515&&after.box[3]>544);    /* some still rise; some have fallen past it */

    /* The missile ribbon: trail glows one drop apart are joined, each to the
     * one before it; glows too far apart are separate trails. */
    gp_weapon_fx_configure(1);
    put32(0x509e90,30000);
    uint32_t trail[4];
    for(int i=0;i<4;i++){
        trail[i]=record(40+i,GP_FX_MISSILE_GLOW,0,144,DISTANCE);
        put32(TRANSFORM+(40+i)*STEP+0x16,(uint32_t)(i*9375));
    }
    uint64_t lengths=ribbons();
    assert(draw_all(trail,1)==1);finish();assert(ribbons()==lengths&&!after.draws);        /* one glow is no trail */
    assert(draw_all(trail,4)==4);finish();assert(ribbons()==lengths+3&&after.draws&&after.triangles>=12);
    assert(after.material.emission_gain>0&&after.material.emission_gain<1);
    put32(TRANSFORM+43*STEP+0x16,(uint32_t)(3*9375+40000));
    lengths=ribbons();assert(draw_all(trail,4)==4);finish();assert(ribbons()==lengths+2);
    put32(TRANSFORM+43*STEP+0x16,(uint32_t)(3*9375));

    /* ---- The hypervelocity, Firestreak and Starburst missiles ----
     * Each missile's glow is the one mesh in the colours of its own texture:
     * green for the hypervelocity missile, blue for the other two. */
    gp_weapon_fx_configure(1);
    put32(0x509e90,50000);
    const uint32_t green=record(16,GP_FX_MISSILE_GLOW,1,96,DISTANCE),blue=record(17,GP_FX_MISSILE_GLOW,2,132,DISTANCE);
    assert(draw(green)&&seen.draws&&seen.rgb[1]>seen.rgb[0]&&seen.rgb[1]>seen.rgb[2]);
    assert(draw(blue)&&seen.draws&&seen.rgb[2]>seen.rgb[0]&&seen.rgb[2]>seen.rgb[1]);
    /* Under the hypervelocity missile it is that missile's engine; under a craft it is left alone. */
    clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(0);
    put32(MODEL+16*STEP+0x0c,PARENT);put32(PARENT+0x28,0x50def0+4*7000);
    gp_weapon_fx_shape_begin(green);assert(!seen.held&&!seen.draws);gp_weapon_fx_shape_end();
    put32(PARENT+0x28,0x50def0+4*7211);
    gp_weapon_fx_shape_begin(green);assert(seen.held&&seen.draws);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_end();gp_weapon_fx_world_complete();
    put32(MODEL+16*STEP+0x0c,0);

    /* The bolt. A length of the hypervelocity missile's wake stands alone, in
     * green, and shrinks with the engine's scale. */
    put32(0x509e90,52000);
    const uint32_t wake=record(18,GP_FX_BOLT,0,220,DISTANCE);
    assert(draw(wake)&&seen.draws>=2&&seen.rgb[1]>seen.rgb[0]&&seen.rgb[1]>seen.rgb[2]);   /* from behind the sheath is edge-on and dark */
    const float wide=seen.box[2]-seen.box[0];
    assert(fabsf((seen.box[0]+seen.box[2])*.5f-960)<1&&fabsf((seen.box[1]+seen.box[3])*.5f-540)<1&&wide>8);
    put16(TRANSFORM+18*STEP+0x4a,110);put32(0x509e90,52100);
    assert(draw(wake)&&seen.draws);
    assert((seen.box[2]-seen.box[0])>wide*.4f&&(seen.box[2]-seen.box[0])<wide*.6f);
    /* From the side all five layers show: the discs, the filament, the sheath, the aura and the head. */
    put16(TRANSFORM+18*STEP,0);put16(TRANSFORM+18*STEP+4,16384);put16(TRANSFORM+18*STEP+12,-16384);put16(TRANSFORM+18*STEP+16,0);
    put16(TRANSFORM+18*STEP+0x4a,220);put32(0x509e90,52600);
    assert(draw(wake)&&seen.draws==5&&seen.box[2]-seen.box[0]>wide*5);
    put16(TRANSFORM+18*STEP,16384);put16(TRANSFORM+18*STEP+4,0);put16(TRANSFORM+18*STEP+12,0);put16(TRANSFORM+18*STEP+16,16384);
    /* A Starburst submunition carries one as a part of itself, in blue. */
    const uint32_t carried=record(19,GP_FX_BOLT,1,550,DISTANCE);
    clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(0);
    gp_weapon_fx_shape_begin(carried);assert(seen.held&&seen.draws&&seen.rgb[2]>seen.rgb[0]&&seen.rgb[2]>seen.rgb[1]);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_end();gp_weapon_fx_world_complete();
    /* The engine tints the surroundings of a hypervelocity missile itself, so the bolt casts no light at medium. */
    gp_weapon_fx_configure(2);put32(0x509e90,53000);
    const int cast_before=cast.calls;
    assert(cast.enabled&&draw(wake));gp_weapon_fx_lights_apply();assert(cast.calls==cast_before);
    gp_weapon_fx_configure(1);

    /* A Firestreak's path: large white-violet glows standing alone, one drop
     * (5,469) apart. Each is the mote's round layer, and a ribbon joins them. */
    put32(0x509e90,60000);
    uint32_t drops[3];
    for(int i=0;i<3;i++){
        drops[i]=record(20+i,GP_FX_GLOW,0,164,DISTANCE);
        put32(TRANSFORM+(20+i)*STEP+0x16,(uint32_t)(i*5469));
    }
    lengths=ribbons();
    assert(draw_all(drops,3)==3&&seen.draws==6);finish();     /* each with its halo */
    assert(ribbons()==lengths+2&&after.draws);
    /* As a part of something else the same glow is not weapon fire. */
    clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(0);
    gp_weapon_fx_shape_begin(drops[0]);assert(!seen.held&&!seen.draws);gp_weapon_fx_shape_end();
    gp_weapon_fx_shape_end();gp_weapon_fx_world_complete();
    /* Trails keep to their own kind: an IR missile's glow beside a Firestreak's is not joined to it. */
    const uint32_t lines[]={glow,drops[1]};
    lengths=ribbons();
    assert(draw_all(lines,2)==2);finish();assert(ribbons()==lengths);

    /* What a Firestreak's explosion throws: small amber and white-violet glows
     * and star-shaped bits. Each is one layer of the mote; while the engine
     * moves it, a tail follows it, and one that stands still has none. */
    put32(0x509e90,62000);
    const uint32_t amber=record(24,GP_FX_GLOW,1,32,DISTANCE),star=record(25,GP_FX_PARTICLE,0,20,DISTANCE);
    lengths=ribbons();
    assert(draw(amber)&&seen.draws==1&&seen.rgb[0]>seen.rgb[2]);
    assert(ribbons()==lengths&&!after.draws);
    put32(0x509e90,62050);put32(TRANSFORM+24*STEP+0x16,1500);          /* 30 units a millisecond */
    assert(draw(amber)&&ribbons()==lengths+1&&after.draws&&after.triangles>=2);
    assert(after.box[0]<960+FOCAL*.5f*(1500*fov)/DISTANCE);            /* the tail lies behind it */
    assert(draw(amber)&&ribbons()==lengths+2);                          /* a paused game keeps the tail */
    put32(0x509e90,62300);assert(draw(amber)&&ribbons()==lengths+2);    /* too long ago to tell a speed */
    assert(draw(star)&&seen.draws==1&&seen.emission<=1);
    const uint32_t small=record(26,GP_FX_GLOW,0,20,DISTANCE);           /* a small white-violet glow is thrown, not dropped */
    put32(0x509e90,62400);assert(draw(small));
    put32(0x509e90,62450);put32(TRANSFORM+26*STEP+0x16+4,1500);
    lengths=ribbons();assert(draw(small)&&ribbons()==lengths+1);
    /* At medium the star is driven into the glare; the round glow is not. */
    gp_weapon_fx_configure(2);put32(0x509e90,63000);
    assert(draw(star)&&seen.emission==GP_RENDER_FX_GLARE_GAIN);
    assert(draw(amber)&&seen.emission<=1);
    gp_weapon_fx_configure(1);

    /* A Starburst submunition's hit: the impact dome at the size of the
     * original's quad (2,001 against the dome's 3,012), in its blue-grey. */
    put32(0x509e90,64000);
    const uint32_t burst=record(27,GP_FX_BURST_HAZE,0,164,DISTANCE);
    assert(draw(haze)&&seen.draws);const float dome=seen.box[2]-seen.box[0];
    assert(draw(burst)&&seen.draws&&seen.rgb[2]>seen.rgb[0]);
    assert((seen.box[2]-seen.box[0])>dome*.63f&&(seen.box[2]-seen.box[0])<dome*.69f);

    /* The launch haze reused several times the size in a Firestreak's explosion has no ignition. */
    put32(0x509e90,66000);
    const uint32_t puff=record(28,GP_FX_EXHAUST_HAZE,0,124,DISTANCE),cloud=record(29,GP_FX_EXHAUST_HAZE,0,1100,DISTANCE);
    assert(draw(puff)&&seen.draws>1);const int puff_layers=seen.draws;
    assert(draw(cloud)&&seen.draws==puff_layers-1);

    /* The shock ring. Facing the viewer it is drawn in full; seen from its own
     * plane it is a thin, faint line, as the original's flat ring is. */
    put32(0x509e90,68000);
    const uint32_t ring=record(30,GP_FX_SHOCK,0,1360,DISTANCE);
    assert(draw(ring)&&seen.draws);
    const unsigned facing_peak=seen.peak;const float facing_height=seen.box[3]-seen.box[1];
    assert(facing_peak&&facing_height>100);
    put16(TRANSFORM+30*STEP+8,0);put16(TRANSFORM+30*STEP+10,-16384);put16(TRANSFORM+30*STEP+14,16384);put16(TRANSFORM+30*STEP+16,0);
    put32(0x509e90,70000);
    assert(draw(ring)&&seen.draws&&seen.peak*5<facing_peak&&seen.box[3]-seen.box[1]<facing_height*.02f);

    /* ---- The flight (15 December 2026) ----
     * A missile's engine flame under its missile, frame after frame, is one
     * missile. It leaves a thread behind it, joined point to point, and sheds
     * sparks. The Rockets' pink flame is a missile's too. */
    gp_weapon_fx_configure(1);
    put32(0x509e90,100000);clear();gp_weapon_fx_frame_begin(1);finish();
    const uint32_t engine=record(31,GP_FX_MISSILE_GLOW,1,96,DISTANCE),rocket=record(32,GP_FX_MISSILE_GLOW,3,44,DISTANCE);
    put32(MODEL+31*STEP+0x0c,PARENT);put32(MODEL+32*STEP+0x0c,PARENT);put32(PARENT+0x28,0x50def0+4*7211);
    assert(draw_part(rocket)&&seen.draws&&seen.rgb[0]>seen.rgb[1]&&seen.rgb[2]>seen.rgb[1]);   /* pink */
    put32(0x509e90,100500);clear();gp_weapon_fx_frame_begin(1);finish();
    uint64_t flown=missiles();lengths=ribbons();count=particles();
    for(int t=0;t<=400;t+=10){
        put32(0x509e90,(uint32_t)(101000+t));put32(TRANSFORM+31*STEP+0x16,(uint32_t)(t*50));   /* 50 units a millisecond, across the view */
        assert(draw_part(engine)&&seen.draws);
    }
    assert(missiles()==flown+1);
    assert(after.draws&&ribbons()>lengths+4&&particles()>count);
    assert(after.material.blend==GP_BLEND_ONE_ONE&&after.material.depth_test&&!after.material.depth_write);
    /* A paused game adds nothing: no new missile, no new spark. */
    count=particles();assert(draw_part(engine)&&missiles()==flown+1&&particles()==count);
    /* The missile is gone: its thread lingers, cools, and after WAKE_LIFE_MS is gone too. */
    put32(0x509e90,102300);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(after.draws&&after.triangles>=8);
    const unsigned long long warm=after.light;
    put32(0x509e90,103200);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(after.draws&&after.light<warm);
    put32(0x509e90,104100);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(!after.draws);
    /* The same model far from where its missile was is the next missile. */
    put32(0x509e90,104200);assert(draw_part(engine));flown=missiles();
    put32(0x509e90,104210);put32(TRANSFORM+31*STEP+0x16,(uint32_t)500000);assert(draw_part(engine)&&missiles()==flown+1);
    put32(TRANSFORM+31*STEP+0x16,0);
    /* The back-blast: where the engine has just started a launch puff, the
     * missile that flies from there throws eight sparks back, once. */
    gp_weapon_fx_configure(1);
    put32(0x509e90,120000);clear();gp_weapon_fx_frame_begin(1);finish();
    count=particles();
    assert(draw(puff)&&particles()==count);
    assert(draw_part(engine)&&particles()==count);                      /* no speed yet */
    put32(0x509e90,120010);put32(TRANSFORM+31*STEP+0x16,(uint32_t)500);
    assert(draw_part(engine)&&particles()==count+8);
    put32(0x509e90,120020);put32(TRANSFORM+31*STEP+0x16,(uint32_t)1000);
    assert(draw_part(engine)&&particles()==count+8);
    put32(TRANSFORM+31*STEP+0x16,0);
    /* The travelling light (medium): none while the engine's own launch light
     * is on (1.25 s for the hypervelocity missile), then one in the glow's green. */
    gp_weapon_fx_configure(2);
    put32(0x509e90,130000);clear();gp_weapon_fx_frame_begin(1);finish();
    int casts=cast.calls;
    for(int t=0;t<=1200;t+=40){
        put32(0x509e90,(uint32_t)(131000+t));put32(TRANSFORM+31*STEP+0x16+4,(uint32_t)(t*5));
        assert(draw_part(engine));gp_weapon_fx_lights_apply();
    }
    assert(cast.calls==casts);
    for(int t=1240;t<=1800;t+=40){
        put32(0x509e90,(uint32_t)(131000+t));put32(TRANSFORM+31*STEP+0x16+4,(uint32_t)(t*5));
        assert(draw_part(engine));gp_weapon_fx_lights_apply();
    }
    assert(cast.calls>casts&&cast.count==1&&cast.lights[0].radius>20000);
    assert(cast.lights[0].rgb[1]>cast.lights[0].rgb[0]&&cast.lights[0].rgb[1]>cast.lights[0].rgb[2]);
    put32(TRANSFORM+31*STEP+0x16+4,0);
    /* Low casts none. */
    gp_weapon_fx_configure(1);casts=cast.calls;
    for(int t=0;t<=1800;t+=40){put32(0x509e90,(uint32_t)(135000+t));assert(draw_part(engine));gp_weapon_fx_lights_apply();}
    assert(cast.calls==casts);
    /* An IR missile appears unlit, its glow at scale 8, and lights later at
     * 132: no trail, no spark and no light before it lights, a trail from
     * then on, and the light 0.8 s after that, in the glow's red-gold. */
    gp_weapon_fx_configure(2);
    put32(0x509e90,160000);clear();gp_weapon_fx_frame_begin(1);finish();
    const uint32_t ir=record(33,GP_FX_MISSILE_GLOW,0,8,DISTANCE);
    put32(MODEL+33*STEP+0x0c,PARENT);put32(PARENT+0x28,0x50def0+4*7214);
    lengths=ribbons();count=particles();casts=cast.calls;
    for(int t=0;t<=600;t+=20){
        put32(0x509e90,(uint32_t)(160100+t));put32(TRANSFORM+33*STEP+0x16,(uint32_t)(t*20));
        assert(draw_part(ir));gp_weapon_fx_lights_apply();
    }
    assert(ribbons()==lengths&&particles()==count&&cast.calls==casts);
    put16(TRANSFORM+33*STEP+0x4a,132);
    for(int t=620;t<=1300;t+=20){
        put32(0x509e90,(uint32_t)(160100+t));put32(TRANSFORM+33*STEP+0x16,(uint32_t)(t*20));
        assert(draw_part(ir));gp_weapon_fx_lights_apply();
    }
    assert(ribbons()>lengths&&particles()>count&&cast.calls==casts);
    for(int t=1320;t<=1800;t+=20){
        put32(0x509e90,(uint32_t)(160100+t));put32(TRANSFORM+33*STEP+0x16,(uint32_t)(t*20));
        assert(draw_part(ir));gp_weapon_fx_lights_apply();
    }
    assert(cast.calls>casts&&cast.lights[0].rgb[0]>cast.lights[0].rgb[2]);
    put32(PARENT+0x28,0x50def0+4*7211);gp_weapon_fx_configure(1);

    /* The split flash: a Starburst's submunition lighting its bolt draws a
     * small flash with it and throws six sparks; a quarter of a second later
     * the bolt is alone. */
    put32(0x509e90,140000);clear();gp_weapon_fx_frame_begin(1);finish();
    count=particles();
    assert(draw_part(carried)&&particles()==count+6);
    const int lighting=seen.draws;
    put32(0x509e90,140100);assert(draw_part(carried)&&seen.draws==lighting&&particles()==count+6);
    put32(0x509e90,140300);assert(draw_part(carried)&&seen.draws<lighting&&seen.draws);
    /* The filament from very close by (the camera beside the bolt): drawn, without a bad vertex. */
    put32(TRANSFORM+19*STEP+0x16,(uint32_t)400);put32(TRANSFORM+19*STEP+0x16+8,(uint32_t)2000);
    put32(0x509e90,140400);assert(draw_part(carried)&&seen.draws);
    put32(TRANSFORM+19*STEP+0x16,0);put32(TRANSFORM+19*STEP+0x16+8,(uint32_t)DISTANCE);
    /* Right at the camera the layers the original does not have fade as well
     * (here the head, the last layer drawn), while the discs, which are the
     * original's own, stay whole: a bolt seen from the side, near and very near. */
    const uint32_t near_bolt=record(34,GP_FX_BOLT,0,96,960);
    put16(TRANSFORM+34*STEP,0);put16(TRANSFORM+34*STEP+4,16384);put16(TRANSFORM+34*STEP+12,-16384);put16(TRANSFORM+34*STEP+16,0);
    put32(0x509e90,141000);assert(draw(near_bolt)&&seen.draws==5);
    const unsigned long long discs=seen.each[0],head=seen.each[4];
    put32(TRANSFORM+34*STEP+0x16+8,405);put32(0x509e90,141010);
    assert(draw(near_bolt)&&seen.draws>=4&&seen.each[0]>=discs);
    assert(seen.each[seen.draws-1]*10<head*7&&seen.each[seen.draws-1]*2>head);   /* about 0.6 of it */

    /* Hits that stand together, large on the screen, share their light: eight
     * flashes in one place give about what one gives (more on the frame they
     * appear, when each knows only those drawn before it). Far off, where
     * they are small, each is whole. */
    uint32_t group[8];
    for(int i=0;i<8;i++)group[i]=record(48+i,GP_FX_FLASH,0,300,5000);
    put32(0x509e90,150000);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(draw(group[0]));const unsigned long long one=seen.light;
    put32(0x509e90,151000);clear();gp_weapon_fx_frame_begin(1);finish();
    put32(0x509e90,151010);assert(draw_all(group,8)==8);finish();
    assert(seen.light>one&&seen.light<one*3);
    put32(0x509e90,151020);assert(draw_all(group,8)==8);finish();
    assert(seen.light*4>one&&seen.light*10<one*12);
    for(int i=0;i<8;i++)put32(TRANSFORM+(48+i)*STEP+0x16+8,(uint32_t)DISTANCE);
    put32(0x509e90,152000);clear();gp_weapon_fx_frame_begin(1);finish();
    put32(0x509e90,152010);assert(draw(group[0]));const unsigned long long far_one=seen.light;
    put32(0x509e90,153000);clear();gp_weapon_fx_frame_begin(1);finish();
    put32(0x509e90,153010);assert(draw_all(group,8)==8);finish();
    assert(seen.light>far_one*8*8/10);
    /* A Starburst's burst domes share their light the same way among
     * themselves. */
    uint32_t domes[8];
    for(int i=0;i<8;i++)domes[i]=record(56+i,GP_FX_BURST_HAZE,0,1200,5000);
    put32(0x509e90,154000);clear();gp_weapon_fx_frame_begin(1);finish();
    put32(0x509e90,154010);assert(draw(domes[0]));const unsigned long long one_dome=seen.light;
    put32(0x509e90,155000);clear();gp_weapon_fx_frame_begin(1);finish();
    put32(0x509e90,155010);assert(draw_all(domes,8)==8);finish();
    assert(seen.light>one_dome&&seen.light<one_dome*3);
    put32(0x509e90,155020);assert(draw_all(domes,8)==8);finish();
    assert(seen.light*10>one_dome*7&&seen.light*10<one_dome*13);
    /* A Starburst's burst, large on the screen, keeps about a third of its
     * flash: one that stands with a burst dome, or where the engine drew a
     * submunition's blue bolt the frame before. A flash with neither (a
     * rocket's) is whole, and so is one beside a green bolt. */
    put32(TRANSFORM+48*STEP+0x16+8,5000);put32(TRANSFORM+49*STEP+0x16+8,5000);put32(TRANSFORM+50*STEP+0x16+8,5000);
    put32(0x509e90,156000);clear();gp_weapon_fx_frame_begin(1);finish();
    put32(0x509e90,156010);assert(draw(group[0]));const unsigned long long whole_flash=seen.light;
    assert(whole_flash*10>one*9&&whole_flash*10<one*11);
    put32(0x509e90,157000);clear();gp_weapon_fx_frame_begin(1);finish();
    const uint32_t pair[]={domes[0],group[0]};
    put32(0x509e90,157010);assert(draw_all(pair,2)==2);finish();
    assert(seen.light>one_dome+whole_flash/4&&seen.light<one_dome+whole_flash/2);
    const uint32_t blue_bolt=record(36,GP_FX_BOLT,1,550,5000);
    put32(0x509e90,158000);clear();gp_weapon_fx_frame_begin(1);finish();
    put32(0x509e90,158010);assert(draw_part(blue_bolt));
    put32(0x509e90,158020);assert(draw(group[1]));
    assert(seen.light>whole_flash/4&&seen.light<whole_flash/2);
    put32(0x509e90,158030);assert(draw(group[1]));
    assert(seen.light>whole_flash/4&&seen.light<whole_flash/2);
    const uint32_t green_bolt=record(35,GP_FX_BOLT,0,550,5000);
    put32(0x509e90,159000);clear();gp_weapon_fx_frame_begin(1);finish();
    put32(0x509e90,159010);assert(draw_part(green_bolt));
    put32(0x509e90,159020);assert(draw(group[2]));
    assert(seen.light*10>whole_flash*9);

    /* ---- Bomblets ----
     * A bomblet is the engine's own body and nothing else. It is never held
     * back: the engine draws it, and the module draws a fuse over it and
     * follows it, as it follows a missile, for the thread it leaves. A burst
     * haze that appears where one was falling a moment before is a
     * bomblet's: it keeps far more of its dome than a Starburst's does close
     * in, sends a ripple and throws debris. At Original none of it is drawn. */
    const uint32_t bomblet=record(70,GP_FX_BOMBLET,0,256,6000);
    gp_weapon_fx_stats fell;gp_weapon_fx_stats_read(&fell);
    put32(0x509e90,170000);assert(!draw(bomblet)&&seen.draws>=1&&seen.triangles);
    gp_weapon_fx_stats falls;gp_weapon_fx_stats_read(&falls);
    assert(falls.kinds[GP_FX_BOMBLET]==fell.kinds[GP_FX_BOMBLET]+1);
    const uint64_t threads=ribbons();
    for(int i=1;i<=6;i++){
        put32(TRANSFORM+70*STEP+0x16+4,(uint32_t)(-400*i));put32(0x509e90,170000u+20u*(unsigned)i);
        assert(!draw(bomblet)&&seen.draws>=1);
    }
    assert(ribbons()>threads&&after.draws);
    const uint32_t bomblet_burst=record(71,GP_FX_BURST_HAZE,0,1100,6000);
    put32(TRANSFORM+71*STEP+0x16+4,(uint32_t)-2400);
    const uint64_t thrown=particles();
    put32(0x509e90,170140);assert(draw(bomblet_burst));
    const unsigned long long bomblet_dome=seen.light;const int bomblet_draws=seen.draws;
    assert(particles()==thrown+28&&after.draws);   /* sixteen sparks, six embers, a scorch and four flames, and the cluster's one glow */
    /* The same haze with no bomblet near it is a Starburst's. */
    put32(0x509e90,175000);clear();gp_weapon_fx_frame_begin(1);finish();
    const uint32_t lone=record(72,GP_FX_BURST_HAZE,0,1100,6000);
    put32(TRANSFORM+72*STEP+0x16+4,(uint32_t)-2400);
    const uint64_t unthrown=particles();
    put32(0x509e90,175010);assert(draw(lone)&&particles()==unthrown);
    assert(bomblet_dome>seen.light*2&&bomblet_draws>seen.draws);
    gp_weapon_fx_configure(0);
    put32(0x509e90,176000);assert(!draw(bomblet)&&!seen.draws&&!after.draws);
    gp_weapon_fx_configure(1);

    /* ---- Bombs ----
     * A 500 kg or 1000 kg bomb carries a missile's glow that never changes:
     * the red-gold one at scale 128, the blue one at 212. It is drawn as a
     * round light that beats, not as a missile's jet; it leaves a thread and
     * sheds sparks, and at medium it casts light in its own colour. */
    gp_weapon_fx_configure(2);
    put32(0x509e90,180000);clear();gp_weapon_fx_frame_begin(1);finish();
    const uint32_t jet=record(73,GP_FX_MISSILE_GLOW,0,132,DISTANCE),bomb500=record(74,GP_FX_MISSILE_GLOW,0,128,DISTANCE);
    const uint32_t bomb1000=record(75,GP_FX_MISSILE_GLOW,2,212,DISTANCE);
    put32(MODEL+73*STEP+0x0c,PARENT);put32(MODEL+74*STEP+0x0c,PARENT);put32(MODEL+75*STEP+0x0c,PARENT);put32(PARENT+0x28,0x50def0+4*7214);
    put32(0x509e90,180100);assert(draw_part(jet));
    const size_t jet_triangles=seen.triangles;
    lengths=ribbons();count=particles();casts=cast.calls;
    unsigned long long dimmest=~0ull,lightest=0;
    for(int t=0;t<=900;t+=20){
        put32(0x509e90,(uint32_t)(180200+t));put32(TRANSFORM+74*STEP+0x16+4,(uint32_t)(-t*15));
        assert(draw_part(bomb500)&&seen.triangles&&seen.triangles!=jet_triangles);gp_weapon_fx_lights_apply();
        if(seen.light<dimmest)dimmest=seen.light;
        if(seen.light>lightest)lightest=seen.light;
    }
    assert(ribbons()>lengths&&particles()>count&&lightest*10>dimmest*12);
    assert(cast.calls>casts&&cast.lights[0].rgb[0]>cast.lights[0].rgb[2]);
    casts=cast.calls;
    for(int t=0;t<=400;t+=20){
        put32(0x509e90,(uint32_t)(181200+t));put32(TRANSFORM+75*STEP+0x16+4,(uint32_t)(-t*15));
        assert(draw_part(bomb1000)&&seen.triangles!=jet_triangles);gp_weapon_fx_lights_apply();
    }
    assert(cast.calls>casts&&cast.lights[0].rgb[2]>cast.lights[0].rgb[0]);
    /* A bomb falls away from under the nose camera, which passes out through
     * its glow. Until the camera is well clear of a glow it is drawn as a
     * larger shell around the camera (so that the near plane never cuts it),
     * shaded as the glow of its true size: where the camera would see past
     * the glow, the shell is dark. Here the 500 kg bomb is brought towards
     * the camera in small steps across the distance at which its widest layer
     * changes to the shell: the lit part of the picture grows a little with
     * each step, as anything does that comes nearer, and never steps to a
     * wash over the whole view. */
    put32(TRANSFORM+74*STEP+0x16+4,0);
    {
        float last=0;
        for(int z=2800,n=0;z>=2000;z-=100,n++){
            put32(TRANSFORM+74*STEP+0x16+8,(uint32_t)z);put32(0x509e90,(uint32_t)(182000+n));
            assert(draw_part(bomb500)&&seen.triangles&&seen.lit_reach>0);
            if(n)assert(seen.lit_reach<last*1.5f&&seen.lit_reach>last*.6f);
            last=seen.lit_reach;
        }
    }
    put32(TRANSFORM+74*STEP+0x16+8,(uint32_t)DISTANCE);
    /* The haze of a large explosion starts at scale 1,100 whatever exploded.
     * How fast it shrinks says what did: a missile's (55 gone after 40 ms)
     * starts nothing, a 500 kg bomb's (42 gone) throws its blast, and a
     * 1000 kg bomb's (32 gone) throws a larger one. A fireball inside a
     * bomb's blast starts no explosion of its own; one elsewhere does. */
    /* (Its fire that runs along the ground leaves small fires behind it.) */
    gp_weapon_fx_configure(1);
    const uint32_t big_haze=record(76,GP_FX_IMPACT_HAZE,0,1100,DISTANCE);
    put32(0x509e90,185000);clear();gp_weapon_fx_frame_begin(1);finish();
    count=particles();
    put32(0x509e90,185100);assert(draw(big_haze));
    put16(TRANSFORM+76*STEP+0x4a,1045);put32(0x509e90,185140);assert(draw(big_haze)&&particles()==count);
    put32(0x509e90,188000);clear();gp_weapon_fx_frame_begin(1);finish();
    put16(TRANSFORM+76*STEP+0x4a,1100);put32(0x509e90,188100);assert(draw(big_haze)&&particles()==count);
    put16(TRANSFORM+76*STEP+0x4a,1058);put32(0x509e90,188140);assert(draw(big_haze)&&particles()>=count+30&&after.draws);
    const uint64_t blast500=particles()-count;
    const uint32_t part=record(77,GP_FX_FIREBALL,0,356,DISTANCE);
    count=particles();
    put32(0x509e90,188250);assert(draw(part)&&particles()==count);
    /* The same fireball running outward along the surface, as the blast's
     * ground fire does, leaves a fire behind it about every 240 ms (130 to
     * 350 ms apart); rising off the surface it leaves none. */
    for(int t=50;t<=350;t+=50){
        put32(0x509e90,(uint32_t)(188250+t));put32(TRANSFORM+77*STEP+0x16,(uint32_t)(1400+t*12));
        assert(draw(part));
    }
    assert(particles()>=count+2&&particles()<=count+3);
    const uint64_t left=particles();
    for(int t=400;t<=700;t+=50){
        put32(0x509e90,(uint32_t)(188250+t));put32(TRANSFORM+77*STEP+0x16+8,(uint32_t)(DISTANCE+(t-350)*12));
        assert(draw(part));
    }
    assert(particles()==left);
    put32(TRANSFORM+77*STEP+0x16,0);put32(TRANSFORM+77*STEP+0x16+8,(uint32_t)DISTANCE);
    put32(0x509e90,191000);clear();gp_weapon_fx_frame_begin(1);finish();
    count=particles();
    put16(TRANSFORM+76*STEP+0x4a,1100);put32(0x509e90,191100);assert(draw(big_haze)&&particles()==count);
    put16(TRANSFORM+76*STEP+0x4a,1068);put32(0x509e90,191140);assert(draw(big_haze)&&particles()>count+blast500);
    put32(0x509e90,194000);clear();gp_weapon_fx_frame_begin(1);finish();
    count=particles();
    put32(0x509e90,194100);assert(draw(part)&&particles()>count);
    /* At medium a bomb's scorch lights what is around it, in the fire's colour, for as long as it cools; at low it casts nothing.
     * The surface faces the camera here, so the scorch is seen. */
    put16(TRANSFORM+76*STEP+16,-16384);
    put32(0x509e90,200000);clear();gp_weapon_fx_frame_begin(1);finish();gp_weapon_fx_lights_apply();
    put16(TRANSFORM+76*STEP+0x4a,1100);put32(0x509e90,200100);assert(draw(big_haze));
    put16(TRANSFORM+76*STEP+0x4a,1068);put32(0x509e90,200140);assert(draw(big_haze));
    casts=cast.calls;
    put32(0x509e90,200900);clear();gp_weapon_fx_frame_begin(1);finish();gp_weapon_fx_lights_apply();
    assert(cast.calls==casts&&after.draws);
    gp_weapon_fx_configure(2);
    put32(0x509e90,210000);clear();gp_weapon_fx_frame_begin(1);finish();gp_weapon_fx_lights_apply();
    put16(TRANSFORM+76*STEP+0x4a,1100);put32(0x509e90,210100);assert(draw(big_haze));gp_weapon_fx_lights_apply();
    put16(TRANSFORM+76*STEP+0x4a,1068);put32(0x509e90,210140);assert(draw(big_haze));gp_weapon_fx_lights_apply();
    casts=cast.calls;
    put32(0x509e90,210900);clear();gp_weapon_fx_frame_begin(1);finish();gp_weapon_fx_lights_apply();
    assert(cast.calls==casts+1&&cast.lights[0].rgb[0]>cast.lights[0].rgb[2]&&after.draws);
    put32(0x509e90,211400);clear();gp_weapon_fx_frame_begin(1);finish();gp_weapon_fx_lights_apply();
    gp_weapon_fx_configure(1);
    gp_weapon_fx_configure(0);
    put16(TRANSFORM+76*STEP+0x4a,1100);put32(0x509e90,197000);assert(!draw(big_haze)&&!seen.draws);
    put16(TRANSFORM+76*STEP+0x4a,1058);put32(0x509e90,197040);assert(!draw(big_haze)&&!seen.draws&&!after.draws);
    assert(!draw_part(bomb500)&&!seen.draws);
    gp_weapon_fx_configure(1);
    /* A launch puff right at the camera (a bomb released under the nose view)
     * is the original's thin cloud: no ignition, and less of its heart and
     * cloud, so that it does not fill the view with yellow-white (its hottest
     * corner is under half as bright). A puff that is small on the screen is
     * whole, as every launch seen from outside is. */
    put32(0x509e90,220000);clear();gp_weapon_fx_frame_begin(1);finish();
    const uint32_t far_puff=record(60,GP_FX_EXHAUST_HAZE,0,124,DISTANCE),close_puff=record(61,GP_FX_EXHAUST_HAZE,0,124,1100);
    put32(0x509e90,220100);assert(draw(far_puff)&&seen.draws==puff_layers);
    const unsigned puff_peak=seen.peak;
    assert(draw(close_puff)&&seen.triangles&&seen.peak*2<puff_peak);
    /* The sparks a bomb sheds right at the camera stay thin lines. A bomb
     * this near has no thread left (it is faded out), so what the aftermath
     * draws is its sparks alone: none is wider than a few pixels, where one
     * of its true width would be a kite about thirty pixels across. */
    put32(0x509e90,230000);clear();gp_weapon_fx_frame_begin(1);finish();
    const uint32_t near_bomb=record(62,GP_FX_MISSILE_GLOW,0,128,600);
    put32(MODEL+62*STEP+0x0c,PARENT);
    count=particles();lengths=0;
    for(int t=0;t<=400;t+=20){
        put32(0x509e90,(uint32_t)(230100+t));put32(TRANSFORM+62*STEP+0x16,(uint32_t)(t*2-400));
        lengths=ribbons();
        assert(draw_part(near_bomb));
    }
    assert(particles()>=count+2&&ribbons()==lengths&&after.draws&&after.triangles>=2&&after.widest>1.f&&after.widest<8.f);
    /* A shock ring of a bomb's blast that is large on the screen (the nose
     * camera above the blast) is soft, as the original's rings are: nearly
     * all of its narrow bright edge and of its second ring goes, which would
     * be hard white bands there, and its soft band carries it. So its
     * brightest corner is well under that of the same ring with no blast
     * near, which is a missile's and unchanged. A ring of the blast that is
     * small on the screen is whole. */
    put32(0x509e90,240000);clear();gp_weapon_fx_frame_begin(1);finish();
    const uint32_t lone_ring=record(63,GP_FX_SHOCK,0,1360,6000),lone_small=record(67,GP_FX_SHOCK,0,120,6000);
    put32(0x509e90,240100);assert(draw(lone_ring)&&seen.draws==3);
    const unsigned ring_peak=seen.peak;const size_t ring_triangles=seen.triangles;
    assert(draw(lone_small)&&seen.draws);
    const unsigned small_peak=seen.peak;const int small_draws=seen.draws;
    const uint32_t close_haze=record(64,GP_FX_IMPACT_HAZE,0,1100,6000),blast_ring=record(65,GP_FX_SHOCK,0,1360,6000),small_ring=record(66,GP_FX_SHOCK,0,120,6000);
    put32(0x509e90,240200);assert(draw(close_haze));
    put16(TRANSFORM+64*STEP+0x4a,1058);put32(0x509e90,240240);assert(draw(close_haze));
    put32(0x509e90,240300);
    assert(draw(blast_ring)&&seen.draws==3&&seen.triangles==ring_triangles&&seen.peak&&seen.peak*10<ring_peak*7);
    assert(draw(small_ring)&&seen.draws==small_draws&&seen.peak==small_peak);

    /* The glow a bomb's blast leaves in the air is a disc that faces the
     * viewer, and the ground cuts it through its middle. Large on the screen
     * and seen from above that is a hard straight edge across the street, so
     * there it lies on the surface instead. The blast is on a surface tilted
     * 60 degrees from the line of sight, on the view's axis: a disc that
     * faces the viewer has every corner at one depth; one on the surface has
     * not. The glow's are the largest lit triangles of the aftermath. The
     * same blast fifteen times as far away is small on the screen, and its
     * glow still faces the viewer.
     * A fireball of the blast that is drawn with its haze, before the blast
     * is known, starts an explosion of its own as a missile's hit does:
     * twelve embers and a glow that faces the viewer. That glow is handed to
     * the blast when it is known, and lies on the surface with the blast's
     * own: near, no large lit triangle of the aftermath lies across the view. */
    put32(0x509e90,250000);clear();gp_weapon_fx_frame_begin(1);finish();
    for(int far=0;far<2;far++){
        const int slot=69+far;
        const uint32_t tilted=record(slot,GP_FX_IMPACT_HAZE,0,1100,far?90000:6000);
        put16(TRANSFORM+slot*STEP+8,8192);put16(TRANSFORM+slot*STEP+10,14189);put16(TRANSFORM+slot*STEP+14,14189);put16(TRANSFORM+slot*STEP+16,-8192);
        const uint32_t at=250100+far*10000;
        const uint32_t early=record(68,GP_FX_FIREBALL,0,356,far?90000:6000);
        put32(0x509e90,at);assert(draw(tilted));
        count=particles();assert(draw(early)&&particles()==count+13);
        put16(TRANSFORM+slot*STEP+0x4a,1058);put32(0x509e90,at+40);assert(draw(tilted));
        put32(0x509e90,at+850);clear();gp_weapon_fx_frame_begin(1);finish();
        /* Measured: 0.957 near and 0 far; with the rule taken out, 0.016 near.
         * The largest lit triangle across the view, near: 71 square pixels,
         * and 34,917 while the fireball's glow was not handed to the blast. */
        assert(after.draws&&after.largest>0);
        if(far)assert(after.largest_depth<.1f&&after.largest_facing>0);
        else assert(after.largest_depth>.5f&&after.largest_facing<2000.f);
    }

    /* ---- The lens flare ----
     * The renderer hands each packet drawn with a flare image to the module.
     * At Original it is left alone. At low the disc is drawn as rings in the
     * packet's rectangle, tint and blend, brightest at its rim. */
    assert(tagged);
    gp_render_vertex disc[4]={{100,100,1,1,0,0,{62,30,62,255}},{164,100,1,1,1,0,{62,30,62,255}},{164,164,1,1,1,1,{62,30,62,255}},{100,164,1,1,0,1,{62,30,62,255}}};
    gp_render_material additive={.blend=GP_BLEND_ONE_ONE,.cutout=1,.flat_shading=1};
    const uint8_t no_fog[3]={0,0,0};
    gp_weapon_fx_configure(0);clear();gp_weapon_fx_frame_begin(1);
    assert(!tagged(1,&additive,disc,4,1.f,no_fog)&&!seen.draws);
    gp_weapon_fx_configure(1);clear();gp_weapon_fx_frame_begin(1);
    const uint64_t redrawn=flares();
    assert(tagged(1,&additive,disc,4,1.f,no_fog)&&seen.draws==1&&seen.triangles>100&&flares()==redrawn+1);
    /* A whole disc of this size has 28 sides: seven bands of triangles (one triangle a side at the
     * centre, two elsewhere) over eight rings of 29 points, each point shared by the triangles around it. */
    assert(seen.triangles==13*28&&seen.given==8*29&&seen.unused<=1);
    assert(seen.material.blend==GP_BLEND_ONE_ONE&&!seen.material.cutout&&!seen.material.flat_shading);
    assert(seen.box[0]<101&&seen.box[2]>163&&seen.box[0]>100-32*.08f&&seen.box[2]<164+32*.08f);
    assert(seen.box[1]<101&&seen.box[3]>163&&seen.box[1]>100-32*.08f&&seen.box[3]<164+32*.08f);
    assert(seen.rgb[0]>seen.rgb[2]&&seen.rgb[2]>seen.rgb[1]);         /* the image's tan under the engine's violet tint */
    assert(hypotf(seen.brightest[0]-132,seen.brightest[1]-132)>32*.8f);
    assert(seen.peak<=3u*62);                                           /* never brighter than the tint */
    /* The bright dot (lf4) is brightest at its centre. */
    clear();assert(tagged(4,&additive,disc,4,1.f,no_fog)&&hypotf(seen.brightest[0]-132,seen.brightest[1]-132)<32*.5f);
    /* Cut by the edge of the view on the left (the texture starts a quarter
     * in): the whole disc lies around x 116, and nothing is drawn left of the cut. */
    disc[0].u=disc[3].u=.25f;disc[1].x=disc[2].x=148;
    clear();assert(tagged(1,&additive,disc,4,1.f,no_fog)&&seen.draws==1&&seen.box[0]>=100-.01f&&seen.box[0]<100.5f&&seen.box[2]>148&&seen.box[2]<116+32*1.08f);
    disc[0].u=disc[3].u=0;disc[1].x=disc[2].x=164;
    /* Another blend, another tag, a frontend frame or a shape that is not a rectangle: left to the renderer. */
    additive.blend=GP_BLEND_ALPHA;clear();assert(!tagged(1,&additive,disc,4,1.f,no_fog)&&!seen.draws);additive.blend=GP_BLEND_ONE_ONE;
    assert(!tagged(5,&additive,disc,4,1.f,no_fog)&&!tagged(0,&additive,disc,4,1.f,no_fog)&&!tagged(1,&additive,disc,3,1.f,no_fog));
    disc[2].x=170;assert(!tagged(1,&additive,disc,4,1.f,no_fog));disc[2].x=164;
    gp_weapon_fx_frame_begin(0);assert(!tagged(1,&additive,disc,4,1.f,no_fog));
    /* If the renderer refuses the rings, the image is drawn as it was. */
    gp_weapon_fx_frame_begin(1);seen.fail=1;assert(!tagged(1,&additive,disc,4,1.f,no_fog));seen.fail=0;
    assert(!seen.draws);

    /* ---- The laser ----
     * Its bolt and the red haze of its hit are shapes of its own. The bolt is
     * the bolt mesh in the engine glow's red-gold; it is followed from frame
     * to frame for a flare at its gun (once, when its direction is known, and
     * only for a bolt first seen well inside the view) and a short
     * afterimage (a hot line in a soft band: two ribbons), which runs on for
     * a moment after the bolt is gone. At medium a red light travels with
     * it. At Original none of it is drawn. */
    {
    put32(0x509e90,300000);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(source_of(GP_FX_LASER,0)->size==1683&&source_of(GP_FX_LASER,1)->size==211);
    const uint32_t beam=record(80,GP_FX_LASER,0,256,DISTANCE);
    put32(TRANSFORM+80*STEP+0x16,4000);                                     /* a little to one side: its path is not the line of sight */
    gp_weapon_fx_configure(0);assert(!draw(beam)&&!seen.draws&&!after.draws);
    gp_weapon_fx_configure(1);put32(0x509e90,300000);
    gp_weapon_fx_stats lasers;gp_weapon_fx_stats_read(&lasers);
    const uint64_t unfired=particles();uint64_t lines=ribbons();
    const int beam_held=draw(beam);
    if(getenv("LASER_PRINT"))fprintf(stderr,"bolt held %d draws %d emission %.2f rgb %llu %llu %llu each %llu %llu %llu %llu %llu\n",beam_held,seen.draws,seen.emission,seen.rgb[0],seen.rgb[1],seen.rgb[2],seen.each[0],seen.each[1],seen.each[2],seen.each[3],seen.each[4]);
    assert(beam_held&&seen.draws>=3&&seen.emission<=1);                 /* from straight behind: its discs, filament and head */
    assert(seen.rgb[0]>seen.rgb[1]*3/2&&seen.rgb[1]>seen.rgb[2]&&seen.rgb[0]>seen.rgb[2]*3);   /* the engine glow's red-gold */
    gp_weapon_fx_stats fired;gp_weapon_fx_stats_read(&fired);
    assert(fired.kinds[GP_FX_LASER]==lasers.kinds[GP_FX_LASER]+1);
    assert(particles()==unfired&&ribbons()==lines&&!after.draws);          /* first seen: nothing is known of its flight yet */
    for(int i=1;i<=4;i++){
        put32(TRANSFORM+80*STEP+0x16+8,(uint32_t)(DISTANCE+1900*i));put32(0x509e90,300000u+7u*(unsigned)i);   /* 271 units a millisecond */
        assert(draw(beam)&&particles()==unfired+1);                         /* the flare, once */
        assert((ribbons()>lines)==(i==4));                                  /* the afterimage starts behind its tail */
    }
    assert(after.draws);
    lines=ribbons();
    assert(draw(beam)&&ribbons()==lines+2&&particles()==unfired+1);        /* a paused game keeps the afterimage */
    put32(0x509e90,300058);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(ribbons()==lines+4);                                             /* the bolt has struck: the afterimage runs on, */
    put32(0x509e90,300098);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(ribbons()==lines+4);                                             /* and is over 50 ms after the bolt was last seen */
    /* The engine gives the model to the next bolt, which starts back at the gun: another bolt, another flare. */
    put32(0x509e90,301000);put32(TRANSFORM+80*STEP+0x16+8,DISTANCE);assert(draw(beam));
    put32(0x509e90,301007);put32(TRANSFORM+80*STEP+0x16+8,DISTANCE+1900);assert(draw(beam));
    const uint64_t refired=particles();assert(refired==unfired+2);
    put32(0x509e90,301014);put32(TRANSFORM+80*STEP+0x16+8,DISTANCE+3800);assert(draw(beam)&&particles()==refired);
    put32(0x509e90,301021);put32(TRANSFORM+80*STEP+0x16+8,DISTANCE);assert(draw(beam)&&particles()==refired);
    put32(0x509e90,301028);put32(TRANSFORM+80*STEP+0x16+8,DISTANCE+1900);assert(draw(beam)&&particles()==refired+1);
    /* A bolt that is first seen at the edge of the view flew into it: no flare. */
    const uint32_t stray=record(81,GP_FX_LASER,0,256,DISTANCE);
    put32(TRANSFORM+81*STEP+0x16,100000);put32(0x509e90,302000);draw(stray);
    put32(TRANSFORM+81*STEP+0x16+8,DISTANCE+1900);put32(0x509e90,302007);draw(stray);
    assert(particles()==refired+1);
    /* Passing close by the camera its afterimage is thin lines, as its sparks are, and the glow of its head is not drawn. */
    const uint32_t passing=record(90,GP_FX_LASER,0,256,2000);
    put32(TRANSFORM+90*STEP+0x16,1200);
    for(int i=0;i<=8;i++){
        put32(TRANSFORM+90*STEP+0x16+8,(uint32_t)(2000+1900*i));put32(0x509e90,302500u+7u*(unsigned)i);
        lines=ribbons();draw(passing);
    }
    if(getenv("LASER_PRINT"))fprintf(stderr,"passing widest %.2f draws %d ribbons %llu\n",after.widest,after.draws,(unsigned long long)(ribbons()-lines));
    assert(ribbons()==lines+2&&after.draws&&after.widest>0&&after.widest<16.f);   /* unheld, its band would be hundreds of pixels wide here */
    /* Medium: its filament and head are driven into the glare, and it casts a red light. */
    gp_weapon_fx_configure(2);put32(0x509e90,303000);put32(TRANSFORM+80*STEP+0x16+8,DISTANCE);
    int casts=cast.calls;
    assert(draw(beam)&&seen.emission==GP_RENDER_FX_GLARE_GAIN);gp_weapon_fx_lights_apply();
    assert(cast.calls==casts+1&&cast.count==1&&cast.lights[0].rgb[0]>cast.lights[0].rgb[2]*3);
    gp_weapon_fx_configure(1);put32(0x509e90,303100);casts=cast.calls;
    assert(draw(beam));gp_weapon_fx_lights_apply();assert(cast.calls==casts);    /* none at low */

    /* The hit. The red haze is the impact dome in the haze's own colours and
     * starts nothing by itself. The spike drawn at its place is the laser's:
     * a scar and fourteen sparks, where the same spike with no haze near it is
     * a cannon's (nine sparks and a hot spot). Each further hit on the scar
     * heats it and also throws two drips. The scar outlives the sparks and is
     * gone 3.4 s after the last hit. */
    const uint32_t red=record(82,GP_FX_LASER,1,1100,DISTANCE),gold=record(83,GP_FX_SPIKE,0,400,DISTANCE);
    put16(TRANSFORM+83*STEP+16,-16384);                                  /* the surface faces the camera */
    put32(0x509e90,310000);
    const uint64_t unhit=particles();
    assert(draw(red)&&seen.draws==1&&particles()==unhit&&!after.draws);
    if(getenv("LASER_PRINT"))fprintf(stderr,"haze rgb %llu %llu %llu\n",seen.rgb[0],seen.rgb[1],seen.rgb[2]);
    assert(seen.rgb[0]>seen.rgb[1]*2&&seen.rgb[0]>seen.rgb[2]*3);          /* red */
    const uint32_t both[2]={red,gold};
    put32(0x509e90,310100);assert(draw_all(both,2)==2);finish();
    assert(particles()==unhit+15&&after.draws);
    for(unsigned n=1;n<=3;n++){
        put16(TRANSFORM+83*STEP+0x4a,300);put32(0x509e90,310100u+105u*n-50u);
        const uint64_t held=particles();
        assert(draw_all(both,2)==2);finish();assert(particles()==held);    /* the same hit, a moment on */
        put16(TRANSFORM+83*STEP+0x4a,400);put32(0x509e90,310100u+105u*n);
        assert(draw_all(both,2)==2);finish();assert(particles()==held+16u);
    }
    put32(0x509e90,311415);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(after.draws&&after.triangles<=80);                              /* the sparks and drips are out: the scar's three discs and five embers */
    put32(0x509e90,312400);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(after.draws);                                                   /* 2 s after the last hit the scar still glows, */
    put32(0x509e90,313900);clear();gp_weapon_fx_frame_begin(1);finish();
    assert(!after.draws);                                                  /* and 3.4 s after it nothing is left */
    /* The same spike with no haze at its place is the cannon's. */
    const uint32_t plain=record(84,GP_FX_SPIKE,0,400,DISTANCE);
    put16(TRANSFORM+84*STEP+16,-16384);put32(TRANSFORM+84*STEP+0x16,20000);
    put32(0x509e90,314000);
    const uint64_t cannon=particles();
    assert(draw(plain)&&particles()==cannon+10);
    /* A spike seen a frame before its haze is the laser's from then on. */
    const uint32_t late=record(85,GP_FX_SPIKE,0,400,DISTANCE),late_red=record(86,GP_FX_LASER,1,1100,DISTANCE);
    put16(TRANSFORM+85*STEP+16,-16384);put32(TRANSFORM+85*STEP+0x16,(uint32_t)-20000);put32(TRANSFORM+86*STEP+0x16,(uint32_t)-20000);
    put32(0x509e90,314200);assert(draw(late)&&particles()==cannon+20);
    const uint32_t pair[2]={late_red,late};
    put16(TRANSFORM+85*STEP+0x4a,390);put32(0x509e90,314207);
    assert(draw_all(pair,2)==2);finish();assert(particles()==cannon+35);
    /* Medium: the hit's light is the haze's red, where a cannon hit's is gold. */
    gp_weapon_fx_configure(2);put32(0x509e90,320000);casts=cast.calls;
    assert(draw_all(both,2)==2);finish();gp_weapon_fx_lights_apply();
    assert(cast.calls==casts+1&&cast.count>=1);
    for(unsigned i=0;i<cast.count;i++)assert(cast.lights[i].rgb[0]>cast.lights[i].rgb[2]*2);
    put32(0x509e90,323000);casts=cast.calls;
    assert(draw(plain));gp_weapon_fx_lights_apply();
    assert(cast.calls==casts+1&&cast.lights[0].rgb[0]<cast.lights[0].rgb[2]*2);
    gp_weapon_fx_configure(1);
    /* The star-shaped bits a hit throws: one that starts in a laser's haze
     * keeps under half of its star where it is large on the screen; the same
     * bit with no haze near it is whole. */
    const uint32_t near_red=record(87,GP_FX_LASER,1,1100,2500),bit=record(88,GP_FX_PARTICLE,0,96,2500),other=record(89,GP_FX_PARTICLE,0,96,2500);
    put32(0x509e90,330000);assert(draw(other));
    const unsigned long long whole_star=seen.light;
    const uint32_t duo[2]={near_red,bit};
    put32(0x509e90,330400);assert(draw_all(duo,2)>=1);finish();
    put32(0x509e90,330407);assert(draw(bit));
    if(getenv("LASER_PRINT"))fprintf(stderr,"star %llu of %llu\n",seen.light,whole_star);
    assert(seen.light*2<whole_star&&seen.light*5>whole_star);
    gp_weapon_fx_configure(0);put32(0x509e90,331000);
    assert(!draw(beam)&&!seen.draws&&!draw(red)&&!seen.draws&&!after.draws);
    }

    /* Stand on the surface (docs/WEAPON-EFFECTS.md#marks-surface). With the
     * marks taking hits, a cannon hit waits for its surface: the original is
     * held back, nothing is drawn and nothing starts. Then the spike and its
     * dome stand at the surface point, the same size there as the original
     * would be at that depth, and its aftermath starts. A hit whose surface is
     * not found stands where the original put it. */
    {
        extern int stub_marks_taking,stub_marks_on_mark;extern unsigned stub_marks_hits,stub_marks_kind;
        extern uint32_t stub_marks_seed;extern double stub_marks_point[3];
        enum { BEHIND=8000 };
        gp_weapon_fx_configure(1);
        const uint32_t hit=record(93,GP_FX_SPIKE,0,256,DISTANCE),dome=record(94,GP_FX_IMPACT_HAZE,0,256,DISTANCE);
        const uint32_t deep=record(95,GP_FX_SPIKE,0,256,DISTANCE+BEHIND),deep_dome=record(96,GP_FX_IMPACT_HAZE,0,256,DISTANCE+BEHIND);
        for(int i=93;i<=96;i++)put16(TRANSFORM+i*STEP+16,-16384);    /* the surface faces the camera */
        const uint32_t pair[2]={hit,dome},deep_pair[2]={deep,deep_dome};
        /* The size of the pair at the surface's depth, drawn there by the engine. */
        put32(0x509e90,500000);assert(draw_all(deep_pair,2)==2);finish();
        const float there=seen.box[2]-seen.box[0];
        put32(0x509e90,510000);assert(draw_all(pair,2)==2);finish();
        const float here=seen.box[2]-seen.box[0];
        stub_marks_taking=1;
        put32(0x509e90,520000);
        const uint64_t before=particles();const unsigned asked=stub_marks_hits;
        assert(draw_all(pair,2)==2);finish();
        assert(!seen.draws&&particles()==before&&stub_marks_hits==asked+1&&stub_marks_kind==0);
        put32(0x509e90,520007);assert(draw_all(pair,2)==2);finish();assert(!seen.draws&&particles()==before);
        const double point[3]={0,0,DISTANCE+BEHIND};
        gp_weapon_fx_hit_surface(stub_marks_seed,0,1,point);
        put32(0x509e90,520014);assert(draw_all(pair,2)==2);finish();
        const float stood=seen.box[2]-seen.box[0];
        if(getenv("STAND_PRINT"))fprintf(stderr,"here %.1f there %.1f stood %.1f\n",here,there,stood);
        assert(seen.draws&&after.draws&&particles()==before+10&&fabsf(stood-there)<.03f*there&&stood<here*.95f);
        /* A hit with no surface found stands where the original put it. */
        put32(0x509e90,530000);assert(draw_all(pair,2)==2);finish();assert(!seen.draws);
        gp_weapon_fx_hit_surface(stub_marks_seed,0,0,NULL);
        put32(0x509e90,530007);assert(draw_all(pair,2)==2);finish();
        assert(seen.draws&&fabsf(seen.box[2]-seen.box[0]-here)<.03f*here&&particles()==before+20);
        /* And one never answered gives up after a few frames. */
        put32(0x509e90,540000);assert(draw_all(pair,2)==2);finish();assert(!seen.draws);
        int frames=1;
        for(;frames<10&&!seen.draws;frames++){put32(0x509e90,540000u+7u*(unsigned)frames);draw_all(pair,2);finish();}
        assert(seen.draws&&frames>=4&&frames<=7&&fabsf(seen.box[2]-seen.box[0]-here)<.03f*here);
        /* A laser hit: its haze, spike and thrown bit wait together, then
         * stand together; a later hit on the burn stands at once. */
        const uint32_t laser_haze=record(97,GP_FX_LASER,1,1100,DISTANCE),laser_spike=record(98,GP_FX_SPIKE,0,400,DISTANCE),
                       laser_bit=record(99,GP_FX_PARTICLE,0,96,DISTANCE);
        put16(TRANSFORM+97*STEP+16,-16384);put16(TRANSFORM+98*STEP+16,-16384);
        const uint32_t three[3]={laser_haze,laser_spike,laser_bit};
        put32(0x509e90,550000);
        const uint64_t laser_before=particles();const unsigned laser_asked=stub_marks_hits;
        assert(draw_all(three,3)==3);finish();
        assert(!seen.draws&&particles()==laser_before&&stub_marks_hits==laser_asked+1&&stub_marks_kind==1);
        gp_weapon_fx_hit_surface(stub_marks_seed,1,1,point);
        put32(0x509e90,550007);assert(draw_all(three,3)==3);finish();
        assert(seen.draws>=3&&particles()>laser_before);
        stub_marks_on_mark=1;memcpy(stub_marks_point,point,sizeof point);
        put32(TRANSFORM+97*STEP+0x16,300);put32(TRANSFORM+98*STEP+0x16,300);put32(TRANSFORM+99*STEP+0x16,300);
        put32(0x509e90,560000);const unsigned on_asked=stub_marks_hits;
        assert(draw_all(three,3)==3);finish();
        assert(seen.draws>=3&&stub_marks_hits==on_asked+1);
        stub_marks_taking=stub_marks_on_mark=0;
    }

    /* Original draws none of it, even with an aftermath still alive. */
    put32(0x509e90,40000);gp_weapon_fx_configure(1);assert(draw(spike)&&after.draws);
    gp_weapon_fx_configure(0);clear();gp_weapon_fx_frame_begin(1);finish();assert(!after.draws);

    /* Switching back to Original mid-session restores the original draws at once. */
    gp_weapon_fx_configure(0);assert(!draw(muzzle)&&!seen.draws);
    puts("weapon effects: tables, replacement rules, levels, aftermath, ribbon, missiles, flight, crowd, bomblets, bombs, the laser, lens flare and cast lights hold");
    return 0;
}
