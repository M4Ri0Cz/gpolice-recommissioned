/* Remastered weapon fire (docs/WEAPON-EFFECTS.md): the generated tables, and
 * the rules for when an original shape is replaced and when it is left to
 * draw as the game drew it. The renderer, the engine view and guest memory
 * are stood in for here, so no game data is needed. */
#include "weapon_fx.h"
#include "surface_marks.h"
#include "weapon_fx_assets.h"
#include "weapon_fx_catalog.h"
#include "fx_rings.h"
#include "../../shared/fire_art.h"
#include "../../shared/fx_card.h"
#include "fx_card_parts.h"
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
    float box[4],first[4],brightest[2],emission,lit_reach,widest,largest,largest_depth,largest_facing,longest,slimness;unsigned peak;   /* lit_reach: how far from the screen's centre a clearly lit corner was drawn. widest: the largest height of a lit triangle over its longest edge (a streak's half-width). largest: the area of the largest lit triangle; largest_depth: how much nearer its nearest corner is than its farthest, as a share (0: it lies across the view). largest_facing: the area of the largest lit triangle that lies across the view (that share under 0.02). longest: the longest edge of a lit triangle; slimness: that edge over twice its triangle's height (a streak: its length against its width) */unsigned long long light,rgb[3],each[8],tint[8][3];float shallow[8],deep[8];   /* each: the light of each of the first eight draws; tint: the same, by colour */
    gp_render_material material;
    int engine_glare,weapon_glare;   /* draws past the glare threshold marked as an engine jet's (own rectangle) and not (21 December 2026, build 3) */
} seen_state;
/* seen: the replacement meshes of the frame. after: what the aftermath drew
 * when the world pass ended (finish). */
static seen_state seen,after;
static void shapes_see(const gp_render_vertex *v,const uint32_t *indices,size_t count);
static void rung_clear(void);
static void clear(void){rung_clear();int held=seen.held,fail=seen.fail;memset(&seen,0,sizeof seen);seen.held=held;seen.fail=fail;seen.box[0]=seen.box[1]=1e9f;seen.box[2]=seen.box[3]=-1e9f;}
void gp_render_suppress_draws(int enabled){seen.held=enabled;}
void gp_render_observe_suppressed(gp_render_suppressed_observer observer){(void)observer;}
/* The hook the module gives the renderer for tagged textures (the lens flare). */
static gp_render_tagged_hook tagged;
void gp_render_tagged_draws(gp_render_tagged_hook hook){tagged=hook;}
const char *gp_render_error(void){return "stand-in renderer failure";}
/* The rings' atlas (25 December 2026): how often it was handed over, in what phase, and its bytes (FNV-1a). rung: the
 * last ring drawn, corner for corner, and how many were in this frame. */
enum { RING_ATLAS=0x10007, RING_ATLAS_NEXT=0x20007 };
static struct { int uploads,released,refuse,in_play;uint32_t handle;uint64_t bytes; } atlas;
static struct { int draws;size_t corners,triangles;gp_render_vertex v[FX_RING_CORNERS*2];uint32_t index[FX_RING_INDICES*2];gp_render_material material; } rung;
/* The cards' atlas likewise. carded: the BEACON's small cards drawn so far, and what each of the last ones was. A
 * card's picture: its set's first place and its number there. part: the second picture's share; level: both together. */
enum { CARD_ATLAS=0x30007, CARD_ATLAS_NEXT=0x40007, CARDS_KEPT=64 };
static struct { int uploads,released,refuse,in_play;uint32_t handle;uint64_t bytes,ember; } card_atlas; /* ember: the bytes of the crate's place alone, RGB, largest level first */
typedef struct { int place,picture,next,mirror;float x,y,half,turn,part,level,depth,bloom; } card_seen;
static struct { unsigned draws,triangles;card_seen last[CARDS_KEPT]; } carded;
static gp_render_phase phase=GP_RENDER_GAME;
uint32_t gp_render_fx_art(int width,int height,int levels,const uint8_t *const *rgba){
    assert(rgba);
    if(width==2048){
        assert(height==1024&&levels==5);
        card_atlas.uploads++;card_atlas.in_play=phase==GP_RENDER_GAME;card_atlas.bytes=0xcbf29ce484222325u;
        for(int l=0;l<levels;l++)for(int i=0;i<(width>>l)*(height>>l)*4;i++)card_atlas.bytes=(card_atlas.bytes^rgba[l][i])*0x100000001b3u;
        card_atlas.ember=0xcbf29ce484222325u;
        for(int l=0;l<levels;l++)for(int y=0;y<128>>l;y++)for(int x=0;x<128>>l;x++)for(int k=0;k<3;k++)
            card_atlas.ember=(card_atlas.ember^rgba[l][(((GP_FX_CARD_SMALL_EMBER/16*128>>l)+y)*(2048>>l)+(GP_FX_CARD_SMALL_EMBER%16*128>>l)+x)*4+k])*0x100000001b3u;
        return card_atlas.handle=card_atlas.refuse?0:card_atlas.handle==CARD_ATLAS?CARD_ATLAS_NEXT:CARD_ATLAS;
    }
    assert(width==256&&height==256&&levels==9);
    atlas.uploads++;atlas.in_play=phase==GP_RENDER_GAME;atlas.bytes=0xcbf29ce484222325u;
    for(int l=0;l<levels;l++)for(int i=0;i<(width>>l)*(height>>l)*4;i++)atlas.bytes=(atlas.bytes^rgba[l][i])*0x100000001b3u;
    return atlas.handle=atlas.refuse?0:atlas.handle==RING_ATLAS?RING_ATLAS_NEXT:RING_ATLAS;
}
int gp_render_texture_release(uint32_t texture){
    if(texture&&texture==card_atlas.handle){card_atlas.released++;card_atlas.handle=0;return 1;}
    assert(texture&&texture==atlas.handle);atlas.released++;atlas.handle=0;return 1;}
int gp_render_texture_size(uint32_t texture,int *width,int *height){
    if(texture&&texture==card_atlas.handle){*width=2048;*height=1024;return 1;}
    if(!texture||texture!=atlas.handle)return 0;
    *width=*height=256;return 1;}
static void rung_clear(void){rung.draws=0;}
static void ring_see(const gp_render_material *material,const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count){
    assert(n<=sizeof rung.v/sizeof *rung.v&&count<=sizeof rung.index/sizeof *rung.index);
    rung.draws++;rung.corners=n;rung.triangles=count/3;rung.material=*material;memcpy(rung.v,v,n*sizeof *v);memcpy(rung.index,indices,count*sizeof *indices);
    /* Added, tested, never written; the gain of the original's own ring textures, so no glare; one light a corner; inside the atlas. */
    assert(material->blend==GP_BLEND_ONE_ONE&&material->depth_test&&!material->depth_write&&material->world_haze&&material->emission_gain==1.f&&!material->affine_texture&&!material->flat_shading);
    for(size_t i=0;i<n;i++)assert(v[i].rgba[0]==v[i].rgba[1]&&v[i].rgba[0]==v[i].rgba[2]&&v[i].u>=0&&v[i].u<=1&&v[i].v>=0&&v[i].v<=1);   /* white: none has a colour of its own */
}
/* An explosion's fire: the last card drawn, read back from its corners. a, b: its pictures' places (b -1: one alone); part:
 * b's share; level: both together, at the brightest corner; half in pixels; shallow, deep: its depths. */
static struct { unsigned draws,triangles;size_t corners;int a,b;float part,level,x,y,half,turn,bloom,shallow,deep;gp_render_vertex v[FX_CARD_CORNERS]; } fired;
static void fire_see(const gp_render_material *material,const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count){
    assert(n<=FX_CARD_CORNERS&&count<=FX_CARD_INDICES);
    assert(material->blend==GP_BLEND_ONE_ONE&&material->depth_test&&!material->depth_write&&material->world_haze&&!material->affine_texture&&!material->flat_shading&&material->emission_gain>=1.f&&material->emission_gain<=GP_RENDER_EMISSION_MAX);
    const unsigned draws=fired.draws;memset(&fired,0,sizeof fired);fired.draws=draws+1;fired.corners=n;fired.triangles=(unsigned)count/3;fired.b=-1;fired.bloom=material->emission_gain;
    memcpy(fired.v,v,n*sizeof *v);fired.shallow=fired.deep=v[0].depth;
    uint8_t light[2]={0,0};int one=-1;float at[2][2];
    for(size_t i=0;i<count;i+=3){
        float u=0,w=0;for(int k=0;k<3;k++){u+=v[indices[i+k]].u*16.f/3;w+=v[indices[i+k]].v*8.f/3;}
        const int place=(int)w*16+(int)u;assert(place>=0&&place<GP_FX_CARD_BEACON_PUFF_GREEN);
        if(!i)fired.a=place;else if(place!=fired.a){assert(fired.b<0||fired.b==place);fired.b=place;}
        for(int k=0;k<3;k++){
            const gp_render_vertex *c=&v[indices[i+k]];uint8_t *most=&light[place!=fired.a];
            assert(c->reciprocal_w==v[0].reciprocal_w);if(c->rgba[0]>*most)*most=c->rgba[0];
            if(c->depth<fired.shallow)fired.shallow=c->depth;
            if(c->depth>fired.deep)fired.deep=c->depth;
            if(place!=fired.a)continue;
            const float x=(c->u*16.f-(float)(place%16))*2.f-1.f,y=1.f-(c->v*8.f-(float)(place/16))*2.f; /* its place on the picture, -1 to 1 */
            assert(fabsf(x)<1.001f&&fabsf(y)<1.001f);
            if(one<0){one=(int)indices[i+k];at[0][0]=x;at[0][1]=y;}
            else if(hypotf(x-at[0][0],y-at[0][1])>.1f){
                const gp_render_vertex *o=&v[one];const float px=c->x-o->x,py=o->y-c->y,qx=x-at[0][0],qy=y-at[0][1];
                fired.half=hypotf(px,py)/hypotf(qx,qy);fired.turn=atan2f(py,px)-atan2f(qy,qx);if(fired.turn<-1e-3f)fired.turn+=6.2831853f;
                fired.x=o->x-fired.half*(at[0][0]*cosf(fired.turn)-at[0][1]*sinf(fired.turn));fired.y=o->y+fired.half*(at[0][0]*sinf(fired.turn)+at[0][1]*cosf(fired.turn));
            }
        }
    }
    fired.level=(float)(light[0]+light[1])/255.f;fired.part=(float)light[1]/(float)(light[0]+light[1]);
}
/* A bomb's fires on the ground and its wisps: a late picture of 2klam or of 4klam on a flat quad, or two, all at one depth, each
 * cut to the rectangle that holds its light. The last ones drawn. first: the set; a, b: its pictures (b -1: one alone); part:
 * b's share; level: both together; x, y, w, h, turn: the whole card's middle, its half-sizes and its turn, read back from
 * the corners; cut: the share of the whole card that is drawn. */
enum { BURNS_KEPT=128 };
typedef struct { int first,a,b,mirror;float part,level,x,y,w,h,turn,depth,cut; } burn_seen;
static struct { unsigned draws;burn_seen last[BURNS_KEPT]; } burns;
static void burn_see(const gp_render_material *material,const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count){
    assert(count==n/4*6&&material->blend==GP_BLEND_ONE_ONE&&material->depth_test&&!material->depth_write&&material->world_haze&&!material->affine_texture&&!material->flat_shading&&material->emission_gain==1.f);
    burn_seen *q=&burns.last[burns.draws++%BURNS_KEPT];memset(q,0,sizeof *q);q->b=-1;q->depth=v[0].depth;
    float light[2]={0,0};
    for(size_t k=0;k<n;k+=4){
        const gp_render_vertex *c=v+k;const int place=(int)((c[0].v+c[2].v)*4.f)*16+(int)((c[0].u+c[1].u)*8.f),mirror=c[0].u>c[1].u,first=place<GP_FX_CARD_3KLAM?GP_FX_CARD_2KLAM:GP_FX_CARD_4KLAM;
        assert(indices[k/4*6]==k&&place>=first&&place<first+16);
        for(int i=0;i<4;i++)assert(c[i].depth==v[0].depth&&c[i].rgba[0]==c[0].rgba[0]&&c[i].rgba[1]==c[0].rgba[0]&&c[i].rgba[2]==c[0].rgba[0]);
        /* Where its corners are on the whole picture, from the card's left and top. */
        const float u0=c[0].u*16.f-(float)(place%16),u1=c[1].u*16.f-(float)(place%16),left=mirror?1.f-u0:u0,right=mirror?1.f-u1:u1,top=c[0].v*8.f-(float)(place/16),bottom=c[2].v*8.f-(float)(place/16);
        assert(left>-1e-4f&&right<1.0001f&&right>left&&top>-1e-4f&&bottom<1.0001f&&bottom>top);
        const float ax=(c[1].x-c[0].x)/(right-left),ay=(c[1].y-c[0].y)/(right-left),dx=(c[2].x-c[0].x)/(bottom-top),dy=(c[2].y-c[0].y)/(bottom-top);
        const float x=c[0].x+ax*(.5f-left)+dx*(.5f-top),y=c[0].y+ay*(.5f-left)+dy*(.5f-top),w=hypotf(ax,dx)*.5f,h=hypotf(ay,dy)*.5f;
        if(k)assert(mirror==q->mirror&&first==q->first&&fabsf(x-q->x)<.02f*w&&fabsf(y-q->y)<.02f*w&&fabsf(w-q->w)<.01f*w&&fabsf(h-q->h)<.01f*h); /* the second picture on the same card */
        q->first=first;q->mirror=mirror;q->x=x;q->y=y;q->w=w;q->h=h;q->turn=atan2f(-ay/h,ax/w);q->cut+=(right-left)*(bottom-top)/(float)(n/4);
        light[k/4]=(float)c[0].rgba[0]/255.f;*(k?&q->b:&q->a)=place-first;
    }
    q->level=light[0]+light[1];q->part=light[1]/q->level;
}
static const burn_seen *burn_back(unsigned back){assert(back<BURNS_KEPT&&back<burns.draws);return &burns.last[(burns.draws-1-back)%BURNS_KEPT];}
/* A crate's release: a knot of fire or a star, the last cards drawn. half: a knot's half-width, or half a star's height; back, ahead: how far a star's card reaches along its way; way: where that points. */
typedef struct { int star,picture;float x,y,half,back,ahead,way,bloom,depth; } ember_seen;
static struct { unsigned draws;ember_seen last[8]; } embers;
static void ember_see(const gp_render_material *material,const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count){
    static const uint8_t quad[6]={0,1,2,1,3,2};
    assert(n==4&&count==6&&material->blend==GP_BLEND_ONE_ONE&&material->depth_test&&!material->depth_write&&material->world_haze&&!material->affine_texture&&!material->flat_shading);
    for(int k=0;k<6;k++)assert(indices[k]==quad[k]);
    for(int k=0;k<4;k++)assert(v[k].depth==v[0].depth&&v[k].rgba[0]==255&&v[k].rgba[1]==255&&v[k].rgba[2]==255);
    ember_seen *q=&embers.last[embers.draws++%8];memset(q,0,sizeof *q);q->bloom=material->emission_gain;q->depth=v[0].depth;
    const float left=v[0].u*2048.f-128.f,right=v[1].u*2048.f-128.f,wide=right-left;const int u=(int)(left+.5f),w=(int)(v[0].v*1024.f+.5f)-896,high=(int)((v[2].v-v[0].v)*1024.f+.5f);
    q->star=high==32;q->picture=q->star?(w-64)/32:w/64*2+u/64;
    if(q->star)assert(fabsf(right-128.f)<.01f&&left>63.99f&&(w==64||w==96)); /* its front is the picture's end; its back is where its tail is cut */
    else assert(high==64&&fabsf(wide-64.f)<.01f&&u%64==0&&w%64==0&&(u!=64||w!=64));
    const float dx=v[1].x-v[0].x,dy=v[0].y-v[1].y,length=hypotf(dx,dy);q->way=atan2f(dy,dx);q->half=hypotf(v[2].x-v[0].x,v[2].y-v[0].y)*.5f;
    const float mx=(v[0].x+v[2].x)*.5f,my=(v[0].y+v[2].y)*.5f;   /* the middle of its back edge */
    q->ahead=q->star?length*(1.7325f/6.16f)*64.f/wide:length*.5f;q->back=length-q->ahead;q->x=mx+dx*q->back/length;q->y=my-dy*q->back/length;
}
static const ember_seen *ember_back(unsigned back){assert(back<8&&back<embers.draws);return &embers.last[(embers.draws-1-back)%8];}
/* A small card: one or two quads, one over the other, turned about the line of sight, all at one depth. */
static void card_see(const gp_render_material *material,const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count){
    assert((n==4&&count==6)||(n==8&&count==12));
    assert(material->blend==GP_BLEND_ONE_ONE&&material->depth_test&&!material->depth_write&&material->world_haze&&!material->affine_texture&&!material->flat_shading&&material->emission_gain<=1.f);
    card_seen *q=&carded.last[carded.draws++%CARDS_KEPT];memset(q,0,sizeof *q);carded.triangles+=(unsigned)count/3;
    q->next=-1;q->bloom=material->emission_gain;q->depth=v[0].depth;
    float light[2]={0,0};
    for(size_t k=0;k<n;k+=4){
        const gp_render_vertex *c=v+k;float u0=2,v0=2,u1=-1,v1=-1;
        assert(indices[k/4*6]==k&&!memcmp(c[0].rgba,c[1].rgba,4)&&!memcmp(c[0].rgba,c[2].rgba,4)&&!memcmp(c[0].rgba,c[3].rgba,4)&&c[0].rgba[0]==c[0].rgba[1]&&c[0].rgba[0]==c[0].rgba[2]);
        for(int i=0;i<4;i++){assert(c[i].depth==v[0].depth);if(c[i].u<u0)u0=c[i].u;if(c[i].v<v0)v0=c[i].v;if(c[i].u>u1)u1=c[i].u;if(c[i].v>v1)v1=c[i].v;}
        const int px=(int)(u0*2048.f+.5f),py=(int)(v0*1024.f+.5f),side=(int)((u1-u0)*2048.f+.5f),parts=128/side,at=py/128*16+px/128;
        assert((side==32||side==64)&&(int)((v1-v0)*1024.f+.5f)==side&&px%side==0&&py%side==0&&at>=GP_FX_CARD_BEACON_PUFF_GREEN&&(at>=GP_FX_CARD_BEACON_HEART_GREEN)==(side==64));
        const int first=side==64?at:GP_FX_CARD_BEACON_PUFF_GREEN+(at-GP_FX_CARD_BEACON_PUFF_GREEN)/2*2,picture=(at-first)*parts*parts+py%128/side*parts+px%128/side;
        light[k/4]=(float)c[0].rgba[0]/255.f;
        if(!k){
            q->place=first;q->picture=picture;q->mirror=c[0].u>c[1].u;
            q->x=(c[0].x+c[3].x)*.5f;q->y=(c[0].y+c[3].y)*.5f;q->half=hypotf(c[1].x-c[0].x,c[1].y-c[0].y)*.5f;q->turn=atan2f(c[0].y-c[1].y,c[1].x-c[0].x);
        }else{assert(first==q->place&&(c[0].u>c[1].u)==q->mirror&&c[0].x==v[0].x&&c[3].y==v[3].y);q->next=picture;}
    }
    q->level=light[0]+light[1];q->part=light[1]/q->level;
}
/* The card drawn so many before the last one (0). */
static const card_seen *card_back(unsigned back){assert(back<CARDS_KEPT&&back<carded.draws);return &carded.last[(carded.draws-1-back)%CARDS_KEPT];}
int gp_render_draw_material(const gp_render_material *material,uint32_t texture,const gp_render_vertex *v,size_t n,
                            const uint32_t *indices,size_t count,float visibility,const uint8_t fog[3]){
    (void)fog;
    if(seen.fail)return 0;
    assert(!seen.held);                 /* a replacement is never drawn while packets are held back */
    assert((!texture||texture==atlas.handle||texture==card_atlas.handle)&&visibility==1.f&&count&&count%3==0);
    int burn=0;                         /* one of a bomb's fires on the ground: it faces the viewer, and is none of the aftermath's discs */
    if(texture&&texture==card_atlas.handle){
        float u=2,w=2;for(int k=0;k<3;k++){if(v[indices[k]].u<u)u=v[indices[k]].u;if(v[indices[k]].v<w)w=v[indices[k]].v;}
        const int place=(int)(w*8.f+1e-3f)*16+(int)(u*16.f+1e-3f);
        if(place==GP_FX_CARD_SMALL_EMBER)ember_see(material,v,n,indices,count);
        else if(((place>=GP_FX_CARD_2KLAM&&place<GP_FX_CARD_3KLAM)||(place>=GP_FX_CARD_4KLAM&&place<GP_FX_CARD_FBMB))&&(n==4||n==8)){burn=1;burn_see(material,v,n,indices,count);}
        else if(place<GP_FX_CARD_BEACON_PUFF_GREEN)fire_see(material,v,n,indices,count);
        else card_see(material,v,n,indices,count);
    }
    else if(texture)ring_see(material,v,n,indices,count);
    seen.material=*material;seen.draws++;seen.triangles+=count/3;seen.given+=n;
    if(material->emission_gain>seen.emission)seen.emission=material->emission_gain;
    assert(!material->glare_engine||material->emission_gain>1);   /* only a hot layer is marked */
    if(material->emission_gain>1){if(material->glare_engine)seen.engine_glare++;else seen.weapon_glare++;}
    static uint8_t used[GP_WEAPON_FX_MAX_VERTICES+GP_WEAPON_FX_MAX_INDICES];
    assert(n<=sizeof used);memset(used,0,n);
    for(size_t i=0;i<count;i++)if(indices[i]<n)used[indices[i]]=1;
    for(size_t i=0;i<n;i++)seen.unused+=!used[i];
    for(size_t i=0;i<count;i++){
        assert(indices[i]<n);
        const gp_render_vertex *p=&v[indices[i]];
        assert(isfinite(p->x)&&isfinite(p->y)&&p->depth>=0&&p->depth<=1&&p->reciprocal_w>0&&p->rgba[3]==255);
        const unsigned level=(unsigned)p->rgba[0]+p->rgba[1]+p->rgba[2];
        if(seen.draws<=8){
            float *lo=&seen.shallow[seen.draws-1],*hi=&seen.deep[seen.draws-1];
            if(!i||p->depth<*lo)*lo=p->depth;
            if(!i||p->depth>*hi)*hi=p->depth;
        }
        seen.light+=level;if(seen.draws<=8){seen.each[seen.draws-1]+=level;for(unsigned k=0;k<3;k++)seen.tint[seen.draws-1][k]+=p->rgba[k];}
        for(unsigned k=0;k<3;k++)seen.rgb[k]+=p->rgba[k];
        if(level>seen.peak){seen.peak=level;seen.brightest[0]=p->x;seen.brightest[1]=p->y;}
        if(level>=24){const float reach=hypotf(p->x-960.f,p->y-540.f);if(reach>seen.lit_reach)seen.lit_reach=reach;}
        /* The box is of every corner drawn: a glow's outline is black. */
        if(p->x<seen.box[0])seen.box[0]=p->x;
        if(p->y<seen.box[1])seen.box[1]=p->y;
        if(p->x>seen.box[2])seen.box[2]=p->x;
        if(p->y>seen.box[3])seen.box[3]=p->y;
    }
    if(!burn)shapes_see(v,indices,count);
    for(size_t i=0;!burn&&i+2<count;i+=3){
        const gp_render_vertex *a=&v[indices[i]],*b=&v[indices[i+1]],*c=&v[indices[i+2]];
        if((unsigned)a->rgba[0]+a->rgba[1]+a->rgba[2]<24&&(unsigned)b->rgba[0]+b->rgba[1]+b->rgba[2]<24&&(unsigned)c->rgba[0]+c->rgba[1]+c->rgba[2]<24)continue;
        const float ab=hypotf(b->x-a->x,b->y-a->y),bc=hypotf(c->x-b->x,c->y-b->y),ca=hypotf(a->x-c->x,a->y-c->y);
        const float longest=ab>bc?(ab>ca?ab:ca):(bc>ca?bc:ca);
        if(longest>0){const float height=fabsf((b->x-a->x)*(c->y-a->y)-(c->x-a->x)*(b->y-a->y))/longest;if(height>seen.widest)seen.widest=height;if(longest>seen.longest&&height>0){seen.longest=longest;seen.slimness=longest/(2.f*height);}}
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
    int glare,enabled,calls;unsigned count;float engine_cut;
    gp_render_fx_light lights[GP_RENDER_FX_LIGHTS];gp_render_fx_view view;
} cast;
/* The dome pulse follows the same game clock (src/render/surface_pass.inc). Nothing to draw here. */
void gp_render_surface_clock(uint32_t ms){(void)ms;}
void gp_render_fx_glare_enable(int enabled){cast.glare=enabled;}
void gp_render_fx_engine_glare_cut(float cut){cast.engine_cut=cut;}
void gp_render_fx_lights_enable(int enabled){cast.enabled=enabled;}
int gp_render_fx_lights_available(void){return cast.enabled;}
int gp_render_fx_lights(const gp_render_fx_view *view,const gp_render_fx_light *lights,unsigned count){
    assert(view&&lights&&count&&count<=GP_RENDER_FX_LIGHTS);
    cast.calls++;cast.count=count;cast.view=*view;memcpy(cast.lights,lights,count*sizeof *lights);
    return 1;
}
int gp_native_engine_active(void){return 1;}
int gp_native_engine_phase(gp_render_phase *out){*out=phase;return 1;}
int gp_native_engine_view(gp_engine_view *out){memset(out,0,sizeof *out);out->near_depth=16;out->far_depth=65536;return 1;}

/* The aftermath's discs and streaks of a frame: a triangle of a disc has one
 * lit corner, its middle (of eight triangles or more: a ring's outline has
 * lone ones), and one of a streak two. half: how far the disc
 * reaches to the side. */
static struct { unsigned discs,streaks;struct { float x,y,half,dx,dy;uint8_t red;unsigned sides; } disc[256]; } shapes; /* dx, dy: the sum of its rim's way from the middle: near 0 for an even rim */
static void shapes_see(const gp_render_vertex *v,const uint32_t *indices,size_t count){
    for(size_t i=0;i+2<count;i+=3){
        const gp_render_vertex *c[3]={&v[indices[i]],&v[indices[i+1]],&v[indices[i+2]]};unsigned lit=0;int one=-1;
        for(int k=0;k<3;k++)if(c[k]->rgba[0]|c[k]->rgba[1]|c[k]->rgba[2]){lit++;one=k;}
        if(lit==2)shapes.streaks++;
        if(lit!=1)continue;
        const unsigned n=shapes.discs;
        if(!n||shapes.disc[n-1].x!=c[one]->x||shapes.disc[n-1].y!=c[one]->y||shapes.disc[n-1].red!=c[one]->rgba[0]){
            if(n==256)continue;
            shapes.disc[n].x=c[one]->x;shapes.disc[n].y=c[one]->y;shapes.disc[n].red=c[one]->rgba[0];shapes.disc[n].half=shapes.disc[n].dx=shapes.disc[n].dy=0;shapes.disc[n].sides=0;shapes.discs++;
        }
        shapes.disc[shapes.discs-1].sides++;
        for(int k=0;k<3;k++){const float side=fabsf(c[k]->x-c[one]->x);shapes.disc[shapes.discs-1].dx+=c[k]->x-c[one]->x;shapes.disc[shapes.discs-1].dy+=c[k]->y-c[one]->y;if(side>shapes.disc[shapes.discs-1].half)shapes.disc[shapes.discs-1].half=side;}
    }
}

/* The aftermath's hot patches: its discs of ten sides whose rim is torn, dull red in the middle. An even one straight ahead or
 * straight below is the same to the left and to the right. */
static unsigned torn_discs(void){
    unsigned n=0;
    for(unsigned i=0;i<shapes.discs;i++){
        const int torn=shapes.disc[i].sides==10&&fabsf(shapes.disc[i].dx)>.001f*shapes.disc[i].half;
        assert(!torn||shapes.disc[i].red<=115);n+=(unsigned)torn;
    }
    return n;
}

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
    clear();memset(&shapes,0,sizeof shapes);
    gp_weapon_fx_world_complete();
    unsigned whole=0;
    for(unsigned i=0;i<shapes.discs;i++)if(shapes.disc[i].sides>=8)shapes.disc[whole++]=shapes.disc[i];
    shapes.discs=whole;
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
static uint64_t engine_count(void);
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
            /* Round layers differ, and the bolt's discs and sheath, which are rounds too, and the engine jet's
             * plume and core, whose coarser versions have fewer sides and rings (21 December 2026). */
            assert(layer->shade==GP_FX_SHADE_ORB||a==GP_FX_ASSET_BOLT||a==GP_FX_ASSET_ENGINE_JET||layer->vertices==finer->vertices);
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


/* Craft engine jets (21 December 2026; docs/WEAPON-EFFECTS.md#engines). Each node has a block of its own
 * here, apart from the records above: its record, payload header, transform, model and parent. sideways: the
 * node's Z is the world's +X (its jet runs towards -X, across the view); otherwise its Z is the world's +Z
 * and the jet runs towards the camera. */
enum { ENGINE_BASE=0x300000, ENGINE_STEP=0x1000 };
static uint32_t engine_record(int slot,int kind,int variant,int scale,int resource,int z,int sideways){
    const gp_weapon_fx_source *source=source_of(kind,variant);
    const uint32_t r=ENGINE_BASE+slot*ENGINE_STEP,payload=r+0x100,transform=r+0x200,model=r+0x300,parent=r+0x400;
    put32(r+0x14,payload);put32(payload-24,source->size);put32(payload-20,0);put32(payload-12,source->location);
    put32(r+0x18,transform);put32(r+0x1c,model);
    memset(guest+transform,0,0x4c);
    if(sideways){put16(transform+4,-16384);put16(transform+8,16384);put16(transform+12,16384);}
    else{put16(transform,16384);put16(transform+8,16384);put16(transform+16,16384);}
    put32(transform+0x16+8,(uint32_t)z);put16(transform+0x4a,scale);
    put32(model+0x0c,resource?parent:0);put32(parent+0x28,0x50def0+4u*(uint32_t)resource);
    return r;
}
static void engine_move(uint32_t r,int z,int scale){put32(r+0x200+0x16+8,(uint32_t)z);put16(r+0x200+0x4a,scale);}
static uint32_t engine_tick=900000;
static int engine_frame(uint32_t r){engine_tick+=7;put32(0x509e90,engine_tick);const int held=draw_part(r);if(getenv("ENGINE_PRINT"))fprintf(stderr,"engine frame: held %d draws %d light %llu box %.1f,%.1f,%.1f,%.1f each %llu %llu %llu %llu emission %.3f\n",held,seen.draws,seen.light,seen.box[0],seen.box[1],seen.box[2],seen.box[3],seen.each[0],seen.each[1],seen.each[2],seen.each[3],seen.material.emission_gain);return held;}
static uint64_t engine_count(void){gp_weapon_fx_stats t;gp_weapon_fx_stats_read(&t);return t.engines;}
/* The distance at which a node of this scale is P of the screen's height (the scene: 360 pixels per unit at 1). */
static int engine_at(float share,int scale){return (int)(3323.f*scale/256.f*FOCAL*.5f*fov/(share*1080.f)+.5f);}
static void engines(void){
    scene();engine_tick=900000;
    /* The catalogue: the three shapes only craft carry. */
    for(int v=0;v<3;v++)assert(source_of(GP_FX_ENGINE,v)->kind==GP_FX_ENGINE);
    const gp_fx_asset *jet=&gp_fx_assets[0][GP_FX_ASSET_ENGINE_JET];
    assert(!strcmp(jet->name,"engine_jet")&&jet->layers==4&&jet->loop&&jet->frames==8);
    assert((jet->layer[2].flags&GP_FX_LAYER_GLARE)&&(jet->layer[3].flags&GP_FX_LAYER_GLARE)&&!(jet->layer[0].flags&GP_FX_LAYER_GLARE)&&!(jet->layer[1].flags&GP_FX_LAYER_GLARE));
    for(int l=0;l<4;l++)assert(jet->layer[l].palette==GP_FX_PALETTE_GLOW);
    const int mid=engine_at(.028f,256);
    const uint32_t wbp=engine_record(0,GP_FX_ENGINE,0,256,10158,mid,1);
    /* Original: nothing. */
    gp_weapon_fx_configure(0);
    assert(!engine_frame(wbp)&&!seen.draws);
    /* Low: a GpGlowwbp on rscane0 is a jet; standing alone it is the original. */
    gp_weapon_fx_configure(1);
    const uint64_t counted=engine_count();
    assert(engine_frame(wbp)&&seen.draws==3&&engine_count()==counted+1);    /* the middle version: orb, plume, core */
    assert(seen.material.blend==GP_BLEND_ONE_ONE&&seen.material.depth_test&&!seen.material.depth_write);
    /* Along the node's -Z: the jet reaches far to the left of the node (the screen's centre) and little to the right. */
    const float left=960-seen.box[0],right=seen.box[2]-960,unit_px=3323.f*FOCAL*.5f*fov/(float)mid;
    /* (Length factor 1.84 at this scale since 21 December 2026, verdict 1; 2.84 before, when this was 2 U.) */
    assert(left>1.5f*unit_px&&right<1.2f*unit_px&&fabsf(seen.box[1]+seen.box[3]-1080)<4);
    const float width=seen.box[2]-seen.box[0];
    assert(!draw(wbp)&&!seen.draws);
    /* The size follows the frame's scale (the flicker); the length factor, from the node's largest, does not. */
    engine_move(wbp,mid,176);assert(engine_frame(wbp)&&seen.draws==3);
    assert(fabsf((seen.box[2]-seen.box[0])/width-176.f/256.f)<.03f);
    engine_move(wbp,mid,256);
    /* The family by parent: GpGlowmaa on rclmj0 is a jet; on rscane0 (a beacon), on the Venom body (6512),
     * on a missile and standing alone it is not an engine jet. */
    const uint32_t maa=engine_record(1,GP_FX_MISSILE_GLOW,0,256,13896,mid,1);
    assert(engine_frame(maa)&&seen.draws==3);
    const uint64_t jets=engine_count();
    engine_record(1,GP_FX_MISSILE_GLOW,0,256,10158,mid,1);assert(!engine_frame(maa)&&!seen.draws);
    engine_record(1,GP_FX_MISSILE_GLOW,0,256,6512,mid,1);assert(!engine_frame(maa)&&!seen.draws);
    engine_record(1,GP_FX_MISSILE_GLOW,0,256,7214,mid,1);assert(engine_frame(maa)&&seen.draws);   /* the IR missile's flame */
    engine_record(1,GP_FX_MISSILE_GLOW,2,256,10158,mid,1);assert(!engine_frame(maa)&&!seen.draws); /* the blue beacon */
    engine_record(1,GP_FX_MISSILE_GLOW,2,256,7592,mid,1);assert(engine_frame(maa)&&seen.draws==3);
    engine_record(1,GP_FX_MISSILE_GLOW,2,256,9793,mid,1);assert(engine_frame(maa)&&seen.draws==3);  /* rcarc0, GpAirC58 */
    assert(engine_count()==jets+2);
    const uint32_t alone=engine_record(2,GP_FX_ENGINE,1,256,0,mid,1);assert(!engine_frame(alone)&&!seen.draws);
    const uint32_t wp=engine_record(3,GP_FX_GLOW,0,256,8137,mid,1);assert(engine_frame(wp)&&seen.draws==3);
    /* The palette by shape: GpGpGlowib is pure blue, GpGlowwyo2 warm. */
    const uint32_t ib=engine_record(4,GP_FX_ENGINE,2,256,7591,mid,1);
    assert(engine_frame(ib)&&seen.light&&!seen.rgb[0]&&!seen.rgb[1]&&seen.rgb[2]);
    const uint32_t wyo=engine_record(5,GP_FX_ENGINE,1,256,11964,mid,1);
    assert(engine_frame(wyo)&&seen.rgb[0]>seen.rgb[2]*2);
    /* Detail versions by the node's largest size on the screen, with hysteresis. */
    const uint32_t node=engine_record(6,GP_FX_ENGINE,0,256,10158,engine_at(.044f,256),1);
    assert(engine_frame(node)&&seen.draws==3);              /* first seen at 4.4 %: middle */
    engine_move(node,engine_at(.050f,256),256);assert(engine_frame(node)&&seen.draws==3);   /* under 4.5 % x 1.15 */
    engine_move(node,engine_at(.055f,256),256);assert(engine_frame(node)&&seen.draws==4);   /* near, the nozzle whole */
    const unsigned long long nozzle_whole=seen.each[3];
    engine_move(node,engine_at(.048f,256),256);assert(engine_frame(node)&&seen.draws==4);   /* stays near, the nozzle fading */
    assert(seen.each[3]<nozzle_whole/2);
    engine_move(node,engine_at(.044f,256),256);assert(engine_frame(node)&&seen.draws==3);   /* middle again */
    engine_move(node,engine_at(.006f,256),256);assert(engine_frame(node)&&seen.draws==2);   /* far: orb and plume */
    const float long_box=(seen.box[2]-seen.box[0])/(seen.box[3]-seen.box[1]);
    engine_move(node,engine_at(.0031f,256),256);assert(engine_frame(node)&&seen.draws==2);  /* turning round near the sprite */
    const float round_box=(seen.box[2]-seen.box[0])/(seen.box[3]-seen.box[1]);
    assert(long_box>1.4f&&round_box<1.2f);   /* (long_box > 2, round_box < 1.7 until the shorter jets of 21 December 2026) */
    engine_move(node,engine_at(.0027f,256),256);assert(!engine_frame(node)&&!seen.draws);   /* the original sprite */
    engine_move(node,engine_at(.0030f,256),256);assert(!engine_frame(node));                /* under 0.28 % x 1.15 */
    /* Seen along its axis the round glow keeps its light (it gained a quarter until 21 December 2026, verdict 2), and
     * the nozzle loses 0.7, as the core (ENGINE_ENDON_HOT, verdict 3; half, as the plume, until then; it kept its
     * light until verdict 2): the jet towards the camera against across the view. */
    const uint32_t across=engine_record(7,GP_FX_ENGINE,0,256,10158,engine_at(.06f,256),1),towards=engine_record(8,GP_FX_ENGINE,0,256,10158,engine_at(.06f,256),0);
    assert(engine_frame(across)&&seen.draws==4);const double orb_across=(double)seen.each[0],plume_across=(double)seen.each[1],nozzle_across=(double)seen.each[3];
    assert(engine_frame(towards)&&seen.draws>=2);const double orb_towards=(double)seen.each[0];
    assert(fabs(orb_towards/orb_across-1.)<.06);
    if(seen.draws==4)assert(fabs((double)seen.each[3]/nozzle_across-.3)<.08);
    /* Large on the screen (12 % of the height: crowd weight 0.56) the round glow loses 0.4 of that (0.6 until
     * 21 December 2026), the plume 0.35 and the nozzle 0.5. Nearer, the shading of every layer changes as well, so the round glow is
     * judged against the plume. */
    engine_move(across,engine_at(.12f,256),256);assert(engine_frame(across)&&seen.draws==4);
    const double w=.5574;
    /* (Within 0.1 since 21 December 2026: the plume's exact normals change its shading with distance a little
     * more than the orb's; 0.06 before. 0.965 expected here against 0.83 for the old 0.6.) */
    assert(fabs((double)seen.each[0]/(double)seen.each[1]/(orb_across/plume_across)-(1.-.4*w)/(1.-.35*w))<.1);
    assert(fabs((double)seen.each[3]/nozzle_across-(1.-.5*w))<.06);
    /* The eye near the jet's axis: faded at 1.2 U, nothing (but no sprite either) at 0.9 U. */
    engine_move(across,(int)(1.2f*3323.f),256);assert(engine_frame(across)&&seen.draws&&seen.light*4<(unsigned long long)orb_across*3);
    engine_move(across,(int)(.9f*3323.f),256);assert(engine_frame(across)&&!seen.draws);
    /* The player's craft (21 December 2026, verdict 1; until then 0.6 of the light and a shorter jet): the
     * Havoc's and the Venom's engine glows stay the original, beside an rclmj0 node that is a jet. */
    const uint32_t other=engine_record(10,GP_FX_MISSILE_GLOW,0,100,13896,engine_at(.03f,100),1);
    assert(engine_frame(other)&&seen.draws==3);
    for(int i=0;i<4;i++){
        static const int player[4]={6368,6381,6513,6514};
        const uint32_t own=engine_record(9,GP_FX_MISSILE_GLOW,0,100,player[i],engine_at(.03f,100),1);
        assert(!engine_frame(own)&&!seen.draws);
    }
    /* The round glow's light by size (verdict 1): 1.0 at 0.93 % of the height and under, 0.8 from 4.5 %, a
     * straight line between; the plume's stays. Judged against the plume at the far and the near version. */
    {
        const uint32_t far=engine_record(11,GP_FX_ENGINE,0,256,10158,engine_at(.007f,256),1);
        assert(engine_frame(far)&&seen.draws==2);const double far_ratio=(double)seen.each[0]/(double)seen.each[1];
        engine_move(far,engine_at(.0093f,256),256);assert(engine_frame(far));const double at_middle=(double)seen.each[0]/(double)seen.each[1];
        assert(fabs(at_middle/far_ratio-1.)<.08);
    }
    /* The plume carries its own smooth normals (verdict 1): the exact normal of the stretched lathe. */
    assert(jet->layer[1].shade==GP_FX_SHADE_NORMAL&&jet->layer[1].normals&&jet->layer[0].shade==GP_FX_SHADE_ORB);
    /* So does the core (verdict 2; 'axis' shading and 8 sides until then, now 12 at the near version), and the
     * orb's rim fade is baked into its heat: full at the pole, nothing at the silhouette. */
    assert(jet->layer[2].shade==GP_FX_SHADE_NORMAL&&jet->layer[2].normals&&jet->layer[2].vertices==2+3*12);
    {
        unsigned lo=255,hi=0;
        for(unsigned i=0;i<jet->layer[0].vertices;i++){const unsigned h=jet->layer[0].heat[i];if(h<lo)lo=h;if(h>hi)hi=h;}
        assert(lo==0&&hi==255&&jet->layer[0].heat[0]==255);
    }
    /* Medium: no light of its own and, since verdict 6's fallback (21 December 2026, ENGINE_GLARE 0), no glare either:
     * its glare layers write Low's emission and mark no glare rectangle. (A weapon's weight from verdict 2, half before.) */
    gp_weapon_fx_configure(2);cast.enabled=1;
    assert(fabsf(cast.engine_cut-.6f)<1e-6f);   /* the engines' own glare pass thresholds at ENGINE_GLARE_CUT (verdict 3) */
    gp_weapon_fx_stats lit;gp_weapon_fx_stats_read(&lit);
    engine_move(across,engine_at(.06f,256),256);
    assert(engine_frame(across)&&seen.draws==4&&seen.emission>0.f&&seen.emission<=1.f);
    assert(!seen.engine_glare&&!seen.weapon_glare);
    gp_weapon_fx_stats medium;gp_weapon_fx_stats_read(&medium);
    assert(medium.lights==lit.lights&&medium.effects==lit.effects&&medium.triangles==lit.triangles&&medium.engine_triangles>lit.engine_triangles);
    cast.enabled=0;gp_weapon_fx_configure(1);
}

/* The DROPBOMB (23 December 2026; docs/WEAPON-EFFECTS.md). Its shapes have
 * blocks of their own, as the engine jets have, standing alone and with their
 * Z up: the surface it falls on lies under the camera, ahead of it. */
static void drop_at(uint32_t r,int x,int y,int z){put32(r+0x200+0x16,(uint32_t)x);put32(r+0x200+0x16+4,(uint32_t)y);put32(r+0x200+0x16+8,(uint32_t)z);}
static uint32_t drop_record(int slot,int kind,int variant,int scale,int x,int y,int z){
    const uint32_t r=engine_record(slot,kind,variant,scale,0,z,0),t=r+0x200;
    put16(t+8,0);put16(t+10,-16384);put16(t+14,16384);put16(t+16,0);
    drop_at(r,x,y,z);
    return r;
}
/* A frame with none of its shapes in it. A clock that jumps by more than 1.5 s clears the aftermath, so a test of its end steps there. */
static void drop_frame(uint32_t tick){put32(0x509e90,tick);clear();gp_weapon_fx_frame_begin(1);finish();gp_weapon_fx_lights_apply();}
enum { DROP_GROUND=-12000, DROP_BODY=100, DROP_HAZE=101, DROP_RUN=102 };
/* The body falls for ms to the ground at z, 15.6 units a ms, a frame every 20 ms; the time it lands. */
static uint32_t drop_fall(uint32_t body,uint32_t tick,int ms,int z){
    for(int t=0;t<=ms;t+=20){
        drop_at(body,0,DROP_GROUND+(int)((ms-t)*15.6f),z);
        put32(0x509e90,tick+(uint32_t)t);assert(!draw(body));gp_weapon_fx_lights_apply();
    }
    return tick+(uint32_t)ms;
}
/* The blast's haze at its first frame and 42 ms later, when it has shrunk by gone; the pieces the blast starts. */
static uint64_t drop_blast(uint32_t haze,uint32_t tick,int gone,int z){
    drop_at(haze,0,DROP_GROUND,z);
    put16(haze+0x200+0x4a,1100);put32(0x509e90,tick);assert(draw(haze));gp_weapon_fx_lights_apply();
    const uint64_t count=particles();
    put16(haze+0x200+0x4a,1100-gone);put32(0x509e90,tick+42);assert(draw(haze));gp_weapon_fx_lights_apply();
    return particles()-count;
}
/* What a bomb leaves on the ground (25 December 2026, verdict 1 on the new fire): its hot patches light as the fire that
 * runs outward reaches them, .3 to .75 of 14,700 units out at 12.2 a ms, and their rims are torn; its fires and its wisps
 * are torn cards that go through the late pictures of 2klam or 4klam to the last, each its own. None of it is worked out
 * while the camera looks elsewhere. */
static void look_aside(int aside){   /* 100 degrees to the right: the view is 69 wide to a side, the blast 22, and a part of it still lies before the camera's plane */
    const float c=aside?-.1736482f:1.f,n=aside?.9848078f:0.f;
    put16(0x53dea4,(int)(16384*fov*c));put16(0x53dea4+4,(int)(16384*n));put16(0x53dea4+12,-(int)(16384*fov*n));put16(0x53dea4+16,(int)(16384*c));
}
static void ground_left(uint32_t body,uint32_t haze,uint32_t clock,int falls,unsigned patches,unsigned fires,unsigned wisps,int z){
    drop_frame(clock);
    const uint32_t blast=(falls?drop_fall(body,clock,400,z):clock+100)+7;
    drop_blast(haze,blast,31,z);
    unsigned most=0,first=0,last=0,cards=0,kinds[2]={0,0},sides[2]={0,0};float low[2]={99,99},high=-1,bright=0,flat=9,drawn=0,seen_all=0;
    for(uint32_t t=60;t<=4200;t+=20){
        const unsigned before=burns.draws;
        if(t==1500){look_aside(1);drop_frame(blast+t);assert(!after.draws&&!after.triangles&&burns.draws==before);look_aside(0);}
        drop_frame(blast+t);
        const unsigned torn=torn_discs(),n=burns.draws-before;
        if(torn&&!first)first=t;
        if(torn>most){most=torn;last=t;}
        if(n>cards)cards=n;
        assert(n<=fires+wisps);
        for(unsigned k=0;k<n;k++){
            const burn_seen *q=burn_back(k);const float picture=(float)q->a+(q->b>=0?q->part:0),shape=2.f*q->w/(q->w+q->h);const int clump=q->first==GP_FX_CARD_4KLAM;
            assert((q->b<0||q->b==q->a+1)&&picture<=15.f&&shape>.777f&&shape<1.223f&&q->cut<=1.f);
            kinds[clump]++;sides[q->mirror]++;drawn+=q->cut;seen_all++;
            if(picture<low[clump])low[clump]=picture;
            if(picture>high)high=picture;
            if(q->level>bright)bright=q->level;
            if(shape<flat)flat=shape;
        }
    }
    if(getenv("GROUND_PRINT"))fprintf(stderr,"ground: %u patches, %u to %u ms; %u cards at once; %u tongues from %.2f, %u clumps from %.2f, to %.2f; %u and %u by side; level to %.3f; narrowest %.2f; %.2f of a card drawn\n",
        most,first,last,cards,kinds[0],low[0],kinds[1],low[1],high,sides[0],sides[1],bright,flat,drawn/seen_all);
    assert(most==patches&&first>=340&&last<=940&&cards==fires+wisps&&high>14.5f&&bright>.4f&&bright<.725f&&drawn<.97f*seen_all);
    assert(kinds[0]&&kinds[1]&&sides[0]&&sides[1]&&low[0]>=7.99f&&low[0]<11.01f&&low[1]>=5.99f&&low[1]<9.01f);
}
static void dropbomb(void){
    scene();engine_tick=900000;
    const int print=getenv("DROPBOMB_PRINT")!=NULL,far=40000,near=8000;
    gp_weapon_fx_configure(0);
    const uint32_t body=drop_record(DROP_BODY,GP_FX_DROPBOMB,0,256,0,0,far),haze=drop_record(DROP_HAZE,GP_FX_IMPACT_HAZE,0,1100,0,DROP_GROUND,far);
    uint32_t run[9];
    for(int k=0;k<8;k++)run[k]=drop_record(DROP_RUN+k,GP_FX_FIREBALL,1,356,0,DROP_GROUND,far);
    run[8]=drop_record(DROP_RUN+9,GP_FX_FIREBALL,3,412,0,DROP_GROUND,far);
    /* Original: nothing, and nothing is followed. */
    drop_frame(300000);
    const uint64_t none=particles(),followed=missiles();
    uint32_t at=drop_fall(body,300000,400,far);
    assert(!seen.draws&&!after.draws&&particles()==none&&missiles()==followed);
    /* Low: the engine draws the body (it is never held back). Its fuse is
     * drawn from the second frame on, when it is known to fall: a ball, a
     * star that spits and a halo. It sheds a spark every 55 ms and two more
     * on each spit, and its thread is about 25 lengths long once the first of
     * them have cooled. It casts no light. */
    gp_weapon_fx_configure(1);drop_frame(310000);
    gp_weapon_fx_stats first;gp_weapon_fx_stats_read(&first);
    int calls=cast.calls;
    drop_at(body,0,DROP_GROUND+40560,far);put32(0x509e90,310000);assert(!draw(body)&&!seen.draws);
    unsigned long long calm=~0ull,spit=0;uint64_t lengths=0;
    for(int t=20;t<=2600;t+=20){
        drop_at(body,0,DROP_GROUND+(int)((2600-t)*15.6f),far);put32(0x509e90,310000u+(uint32_t)t);
        lengths=ribbons();
        assert(!draw(body)&&seen.draws==3&&seen.material.blend==GP_BLEND_ONE_ONE&&!seen.material.depth_write);
        lengths=ribbons()-lengths;
        gp_weapon_fx_lights_apply();
        if(t<400)continue;   /* small and far throughout: its size on the screen changes little */
        if(seen.each[1]<calm)calm=seen.each[1];
        if(seen.each[1]>spit)spit=seen.each[1];
    }
    gp_weapon_fx_stats fell;gp_weapon_fx_stats_read(&fell);
    const unsigned shed=(unsigned)(fell.particles-first.particles);
    if(print)fprintf(stderr,"fall: star %llu to %llu, %u sparks, thread %u lengths\n",calm,spit,shed,(unsigned)lengths);
    assert(fell.kinds[GP_FX_DROPBOMB]==first.kinds[GP_FX_DROPBOMB]+131&&fell.missiles==first.missiles+1);
    assert(spit>calm*3&&shed>=47+2*9&&shed<=47+2*24&&lengths>=24&&lengths<=29&&cast.calls==calls);
    /* Its blast: the haze shrinks as a 1000 kg bomb's does, and the body was
     * falling there. 44 bits of debris along the surface and 14 up, the
     * crater's two discs and seven patches, five fires, thirty embers, one
     * glow and sixteen wisps. The same haze with no body beside it is a
     * 1000 kg bomb's, and so is one beside a body that hangs still. */
    at=310000+2600;
    const uint64_t dropped=drop_blast(haze,at+7,31,far);
    assert(dropped==44+14+2+7+5+30+1+16);
    /* The eight fireballs that run outward leave fires behind them on the
     * way, and one large one each a second after they appeared, and no ninth:
     * the ninth fireball here is the column's, which rises over the middle.
     * Which of GpKlm1 to 4 they are the engine changes from blast to blast.
     * Here they leave the ground after 0.8 s, so the last are alone. */
    const uint32_t blast=at+7;
    uint64_t count=particles(),lines=0;
    for(int t=0;t<=1050;t+=50){
        clear();put32(0x509e90,blast+150u+(uint32_t)t);
        for(int k=0;k<8;k++){
            const float turn=(float)k*.7853982f,out=1835.f+12.f*(float)t;
            drop_at(run[k],(int)(cosf(turn)*out),DROP_GROUND+(t>800?5000:0),far+(int)(sinf(turn)*out));
        }
        drop_at(run[8],0,DROP_GROUND+600+4*t,far);
        assert(draw_all(run,9)==9);finish();gp_weapon_fx_lights_apply();
        if(t==800)lines=particles()-count;
        if(t==850)count=particles();
        if(t==950)assert(particles()==count);
        if(t>=1000)assert(particles()==count+8);
    }
    if(print)fprintf(stderr,"lines of fire: %u fires on the way\n",(unsigned)lines);
    assert(lines>=8*2&&lines<=8*6);
    /* The glow on the ground starts 1,100 ms after the blast (between two
     * wisps) and lies on the surface: no large lit triangle lies across the
     * view. Nothing is left 4,100 ms after the blast; at Low no light is cast. */
    drop_frame(blast+1500);const float faced=after.largest_facing;
    drop_frame(blast+2050);
    if(print)fprintf(stderr,"at its height: largest facing %.0f then %.0f of %.0f, light %llu\n",faced,after.largest_facing,after.largest,after.light);
    assert(after.draws&&after.largest_facing<300.f&&after.largest>after.largest_facing);
    for(uint32_t t=2100;t<=3900;t+=100){drop_frame(blast+t);assert(after.draws&&after.light);}
    drop_frame(blast+4101);assert(!after.draws&&cast.calls==calls);
    /* A 1000 kg bomb's: the same haze alone, and beside a body that does not fall. */
    drop_frame(320000);
    const uint64_t plain=drop_blast(haze,320100,31,far);
    assert(plain==44+14+18+3+5+5);
    drop_frame(330000);
    for(int t=0;t<=300;t+=20){drop_at(body,0,DROP_GROUND+500,far);put32(0x509e90,330000u+(uint32_t)t);assert(!draw(body)&&!seen.draws&&!after.draws);}
    assert(drop_blast(haze,330310,31,far)==plain);
    /* A body that fell 6,100 units away, or 160 ms before, is not this blast's. */
    drop_frame(340000);at=drop_fall(body,340000,400,far+6100);
    assert(drop_blast(haze,at+7,31,far)==plain);
    drop_frame(350000);at=drop_fall(body,350000,400,far);
    assert(drop_blast(haze,at+160,31,far)==plain);
    /* A 500 kg bomb's or a missile's rate is not a DROPBOMB's either. */
    drop_frame(360000);at=drop_fall(body,360000,400,far);
    assert(drop_blast(haze,at+7,42,far)!=dropped);
    ground_left(body,haze,362000,1,7,5,16,far);ground_left(body,haze,366500,0,5,5,0,far);
    /* A second DROPBOMB's blast on the same spot within a second throws its debris and leaves nothing more. */
    drop_frame(370000);at=drop_fall(body,370000,400,far);
    assert(drop_blast(haze,at+7,31,far)==dropped);
    const uint32_t again=drop_record(DROP_RUN+8,GP_FX_IMPACT_HAZE,0,1100,0,DROP_GROUND,far);
    drop_at(body,0,DROP_GROUND+4000,far);put32(0x509e90,at+100);assert(!draw(body));
    for(int t=120;t<=340;t+=20){drop_at(body,0,DROP_GROUND+4000-(t-100)*15,far);put32(0x509e90,at+(uint32_t)t);assert(!draw(body));}
    assert(drop_blast(again,at+350,31,far)==44+14);
    /* Under the craft: half the embers and half the wisps. */
    drop_frame(380000);at=drop_fall(body,380000,400,near);
    assert(drop_blast(haze,at+7,31,near)==dropped-15-8);
    /* The glow lies on the surface near the camera too. */
    drop_frame(at+7+1000);drop_frame(at+7+2050);
    if(print)fprintf(stderr,"near: largest facing %.0f of %.0f\n",after.largest_facing,after.largest);
    assert(after.draws&&after.largest_facing<after.largest*.2f);
    drop_frame(at+7+3400);assert(after.draws);drop_frame(at+7+4101);assert(!after.draws);
    /* Its fuse comes up evenly in 300 ms from the body's first frame, all three
     * parts of it, and stays (its flicker moves it by a quarter at most, the
     * star is at rest or spits). Its halo is its thread's orange at every
     * place, and its ball and star are that or paler: nothing of it is the
     * dark red of the sparks' colours at low heat. */
    drop_frame(386000);
    unsigned long long up[3][3]={{0}};
    for(int t=0;t<=800;t+=20){
        drop_at(body,0,DROP_GROUND+(int)((2600-t)*15.6f),near);put32(0x509e90,386000u+(uint32_t)t);assert(!draw(body));
        if(!t)continue;
        assert(seen.draws==3);
        const int part=t<=60?0:t<=160?1:t>=300?2:-1; /* the most light: mean age 40, 160 and all of it */
        for(unsigned k=0;part>=0&&k<3;k++)if(seen.each[k]>up[part][k])up[part][k]=seen.each[k];
        if(t>=300)assert((double)seen.tint[2][1]>.7*(double)seen.tint[2][0]&&(double)seen.tint[2][1]<.85*(double)seen.tint[2][0]&&(double)seen.tint[2][2]<.45*(double)seen.tint[2][0]);
        for(unsigned k=0;t>=300&&k<2;k++)assert((double)seen.tint[k][1]>.72*(double)seen.tint[k][0]);
    }
    if(print)fprintf(stderr,"fuse: ball %llu %llu %llu, star %llu %llu %llu, halo %llu %llu %llu\n",up[0][0],up[1][0],up[2][0],up[0][1],up[1][1],up[2][1],up[0][2],up[1][2],up[2][2]);
    for(unsigned k=0;k<3;k+=2)assert(up[0][k]*4<up[2][k]&&up[1][k]*10>up[2][k]*3&&up[1][k]*10<up[2][k]*7);
    /* Right at the camera the fuse is not drawn at all. */
    drop_frame(390000);
    for(int t=0;t<=240;t+=20){
        drop_at(body,0,600-t*12,900);put32(0x509e90,390000u+(uint32_t)t);assert(!draw(body)&&!seen.draws);
    }
    /* Medium: a light falls with it in the sparks' colour; the blast's crater
     * casts one only after 900 ms, in the fire's, and none 2,400 ms after. */
    gp_weapon_fx_configure(2);drop_frame(400000);
    float lit[2]={0,0};
    for(int t=20;t<=600;t+=20){
        if(t==20){drop_at(body,0,DROP_GROUND+9400,far);put32(0x509e90,399000);assert(!draw(body));gp_weapon_fx_lights_apply();}
        drop_at(body,0,DROP_GROUND+9400-(int)(t*15.6f),far);put32(0x509e90,399000u+(uint32_t)t);assert(!draw(body));gp_weapon_fx_lights_apply();
        if(t==60)lit[0]=cast.lights[0].rgb[0];
        if(t==400)lit[1]=cast.lights[0].rgb[0];
    }
    if(print)fprintf(stderr,"its light: %.4f at 60 ms, %.4f at 400\n",lit[0],lit[1]);
    assert(lit[0]>0&&lit[0]<lit[1]*.35f);   /* it comes up with the fuse */
    drop_frame(400000);
    calls=cast.calls;at=drop_fall(body,400000,600,far);
    assert(cast.calls>calls&&cast.lights[0].rgb[0]>cast.lights[0].rgb[2]&&fabsf(cast.lights[0].radius-20000.f)<1.f);
    assert(drop_blast(haze,at+7,31,far)==dropped);
    calls=cast.calls;drop_frame(at+7+850);assert(cast.calls==calls&&after.draws);
    drop_frame(at+7+950);assert(cast.calls==calls+1&&cast.count==1&&fabsf(cast.lights[0].radius-16170.f)<1.f);
    const float early=cast.lights[0].rgb[0];
    /* It falls evenly for 1,500 ms from 900 ms after the blast, and with the crater's own heat, which goes from 500 ms to 4,000; it is unsteady as its fires are. */
    drop_frame(at+7+2000);assert(cast.calls==calls+2);
    float left[2];
    for(unsigned k=0;k<2;k++){
        const float ms=k?2000.f:950.f,beat=(float)((at+7+(uint32_t)ms)%8192);
        left[k]=(1.f-(ms-900.f)/1500.f)*powf(1.f-(ms-500.f)/3500.f,1.5f)*(.85f+.15f*sinf(beat*.023f)*sinf(beat*.0091f+1.3f));
    }
    if(print)fprintf(stderr,"the crater's light at 2,000 ms: %.3f of that at 950, %.3f wanted\n",cast.lights[0].rgb[0]/early,left[1]/left[0]);
    assert(fabsf(cast.lights[0].rgb[0]/early-left[1]/left[0])<.03f);
    drop_frame(at+7+2420);assert(cast.calls==calls+2&&after.draws);
    drop_frame(at+7+3600);assert(after.draws);drop_frame(at+7+4101);assert(!after.draws);
    /* Back to Original with it all in the air: nothing. */
    at=drop_fall(body,410000,400,far);
    gp_weapon_fx_configure(0);drop_frame(at+20);assert(!after.draws);
    assert(!draw(body)&&!seen.draws&&!after.draws);
}
/* The EPP (23 December 2026; docs/WEAPON-EFFECTS.md): one ball and what it
 * drops and leaves, as the engine draws them (GP_WEAPON_FX_TRACE=2), a frame
 * every 7 ms. The ball flies down to a surface that lies under the camera. */
enum { EPP_BALL=120, EPP_TRAIL=121, EPP_TRAILS=24, EPP_FLASH=150, EPP_HAZE_SLOT=151, EPP_VIOLET=152, EPP_BIG=153, EPP_ALONE=158 };
typedef struct {
    uint32_t start;int z,ground,flight;       /* flight: ms from its first draw to its last */
    uint32_t glow[EPP_TRAILS];int born[EPP_TRAILS],lingers[EPP_TRAILS],pairs;
    int ball,added,others,throbs;             /* draws of the ball's shape, and past its own glow; of its glows; breaths begun so far */
    unsigned long long first,rest;            /* the light of the ball's own glow and of all it adds */
    int breathing;
} epp_shot;
static uint32_t epp_record(int slot,int kind,int variant,int scale){return drop_record(slot,kind,variant,scale,0,0,0);}
static void epp_begin(void){clear();gp_weapon_fx_frame_begin(1);}
static void epp_picture(void){clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_frame_begin(1);} /* as the game does: a frame begins twice in one picture */
static void epp_end(void){finish();gp_weapon_fx_lights_apply();}
static int epp_shape(uint32_t r){gp_weapon_fx_shape_begin(r);const int held=seen.held;gp_weapon_fx_shape_end();return held;}
static void epp_shot_begin(epp_shot *s,uint32_t start,int z,int flight){
    memset(s,0,sizeof *s);s->start=start;s->z=z;s->ground=DROP_GROUND;s->flight=flight;
    for(int i=0;i<EPP_TRAILS;i++){s->glow[i]=epp_record(EPP_TRAIL+i,GP_FX_MISSILE_GLOW,2,128);s->born[i]=-1;}
}
static int epp_height(const epp_shot *s,int t){return s->ground+390+(s->flight-t)*78;}
/* Its glows of this frame: a pair every 49 ms from the 49th, beside the ball; one shrinks to 96 in 300 ms, the other to 2 in 650. */
static void epp_glows(epp_shot *s,int t,int with_new){
    if(with_new&&t>=49*(s->pairs+1)){
        for(int k=0;k<2;k++){
            const int i=(s->pairs*2+k)%EPP_TRAILS;
            s->born[i]=t;s->lingers[i]=k;drop_at(s->glow[i],k?700:-700,epp_height(s,t),s->z);
        }
        s->pairs++;
    }
    for(int i=0;i<EPP_TRAILS;i++){
        if(s->born[i]<0)continue;
        const int age=t-s->born[i],life=s->lingers[i]?650:300;
        if(age>=life){s->born[i]=-1;continue;}
        put16(s->glow[i]+0x200+0x4a,s->lingers[i]?128-126*age/650:128-32*age/300);
        const int before=seen.draws;assert(epp_shape(s->glow[i]));s->others+=seen.draws-before;
    }
}
/* The frame at t ms after the first draw: the ball, then its glows. */
static void epp_fly(epp_shot *s,uint32_t ball,int t,int glows){
    put32(0x509e90,s->start+(uint32_t)t);epp_picture();
    drop_at(ball,0,epp_height(s,t),s->z);
    assert(epp_shape(ball));
    s->ball=seen.draws;s->added=seen.draws-1;s->first=seen.each[0];s->rest=seen.light-seen.each[0];
    if(s->added>2&&!s->breathing&&t>90)s->throbs++;
    s->breathing=s->added>2;s->others=0;
    if(glows)epp_glows(s,t,1);
    epp_end();
}
static void epp(void){
    scene();engine_tick=900000;
    const int print=getenv("EPP_PRINT")!=NULL,far=90000;
    gp_weapon_fx_configure(0);
    const uint32_t ball=epp_record(EPP_BALL,GP_FX_MISSILE_GLOW,0,256),flash=epp_record(EPP_FLASH,GP_FX_FLASH,0,768),
        haze=epp_record(EPP_HAZE_SLOT,GP_FX_BURST_HAZE,0,1356),violet=epp_record(EPP_VIOLET,GP_FX_PLASMA,5,4);
    uint32_t big[5];for(int i=0;i<5;i++)big[i]=epp_record(EPP_BIG+i,GP_FX_MISSILE_GLOW,2,374);
    /* What stands far down the bolt's mesh can be drawn alone: its head is a round ball that glares. */
    const gp_fx_layer *head=&gp_fx_assets[0][GP_FX_ASSET_BOLT].layer[4];
    assert(head->shade==GP_FX_SHADE_ORB&&(head->flags&GP_FX_LAYER_GLARE)&&!(head->flags&GP_FX_LAYER_OUTSIDE));
    epp_shot s;
    /* Original: nothing of it, nothing followed. */
    drop_frame(300000);epp_shot_begin(&s,300000,far,140);
    const uint64_t none=particles(),followed=missiles();
    for(int t=0;t<=140;t+=7){
        put32(0x509e90,300000u+(uint32_t)t);epp_picture();drop_at(ball,0,epp_height(&s,t),far);
        assert(!epp_shape(ball)&&!epp_shape(s.glow[0])&&!epp_shape(haze)&&!epp_shape(violet)&&!epp_shape(big[0]));epp_end();
        assert(!seen.draws&&!after.draws);
    }
    assert(particles()==none&&missiles()==followed);
    /* Low. Before the turn: the ball's own round glow and the bloom at the gun
     * (two layers, gone after 90 ms), no heart and no skin. The first pair of
     * blue glows turns it: from the next frame a skin and a heart, whole
     * within 50 ms. Every fourth pair it breathes: one more layer for 180 ms.
     * Streaks crackle off it from its third pair on, three a pair. The glows
     * are joined by no ribbon, and nothing casts light. */
    gp_weapon_fx_configure(1);drop_frame(310000);epp_shot_begin(&s,310000,far,1008);
    const int calls=cast.calls;const uint64_t lengths=ribbons(),made=particles();
    unsigned long long bloom=0,skin_early=0;
    for(int t=0;t<=1008;t+=7){
        epp_fly(&s,ball,t,1);
        if(print&&t<=300)fprintf(stderr,"t %4d ball %d draws, own %llu added %llu, glows %d draws, %u pieces\n",t,s.ball,s.first,s.rest,s.others,(unsigned)(particles()-made));
        if(t==0){assert(s.added==2);bloom=s.rest;}
        if(t==42)assert(s.added==2&&s.rest<bloom*3/4);
        if(t==49)assert(s.added==2);
        if(t==56){assert(s.added==4);skin_early=s.rest;}
        if(t==98)assert(s.added==2&&s.rest>skin_early);
        if(t>=98)assert(s.added==2||s.added==3);
        assert(seen.material.blend==GP_BLEND_ONE_ONE&&!seen.material.depth_write);
    }
    if(print)fprintf(stderr,"flight: %d pairs, %d breaths, %u pieces\n",s.pairs,s.throbs,(unsigned)(particles()-made));
    assert(s.pairs==20&&s.throbs==5&&ribbons()==lengths&&cast.calls==calls);
    assert(particles()-made==3*(20-2)&&missiles()==followed+1);
    /* Its end: heart and skin fade over 60 ms where it was last seen, and a ball that strikes nothing leaves nothing more. */
    const uint32_t gone=s.start+1008;
    unsigned long long last=~0ull;
    drop_frame(gone+600);   /* let the crackle and the glows go */
    epp_shot_begin(&s,320000,far,140);drop_frame(320000);
    for(int t=0;t<=140;t+=7)epp_fly(&s,ball,t,0);
    assert(s.added==2);
    for(int t=147;t<=140+63;t+=7){
        drop_frame(s.start+(uint32_t)t);
        if(t<200){assert(after.draws==2&&after.light<last);last=after.light;}else assert(!after.draws);
    }
    /* Flown towards the viewer its glows lie behind it and are drawn before it. They are births all the same: six pairs, streaks from the third on. */
    drop_frame(324000);epp_shot_begin(&s,325000,far,300);drop_frame(325000);
    const uint64_t before_it=particles();
    for(int t=0;t<=300;t+=7){
        put32(0x509e90,s.start+(uint32_t)t);epp_picture();epp_glows(&s,t,1);
        drop_at(ball,0,epp_height(&s,t),far);assert(epp_shape(ball));epp_end();
    }
    assert(s.pairs==6&&particles()-before_it==3*(6-2));
    drop_frame(326500);
    /* With no blue glow in sight it turns 80 ms after its first draw. */
    epp_shot_begin(&s,330000,far,300);drop_frame(330000);
    for(int t=0;t<=112;t+=7){
        epp_fly(&s,ball,t,0);
        if(t<=70)assert(s.added==2);
        if(t==77)assert(s.added==1);   /* the last of the bloom is one layer */
        if(t==84)assert(s.added==3);
        if(t==98)assert(s.added==2);
    }
    /* A ball that is a part of something, another size, or another weapon's glow is none. */
    const uint32_t other=epp_record(EPP_ALONE,GP_FX_MISSILE_GLOW,0,144);
    drop_at(other,0,0,far);drop_frame(335000);assert(draw(other)&&seen.draws==2);   /* a missile's trail glow: ball and halo */
    const uint32_t lone=epp_record(EPP_ALONE+1,GP_FX_MISSILE_GLOW,2,128),lone2=epp_record(EPP_ALONE+2,GP_FX_MISSILE_GLOW,2,128);
    drop_at(lone,0,0,far);drop_at(lone2,3000,0,far);
    const uint64_t joined=ribbons();
    {const uint32_t two[2]={lone,lone2};epp_picture();gp_weapon_fx_shape_begin(lone);gp_weapon_fx_shape_end();gp_weapon_fx_shape_begin(lone2);gp_weapon_fx_shape_end();(void)two;epp_end();}
    assert(ribbons()==joined+1);                       /* blue glows with no ball: joined as before */
    /* Beside the ball a glow has no halo; 2.5 half-widths away it has all of it. */
    epp_shot_begin(&s,340000,far,300);drop_frame(340000);
    epp_fly(&s,ball,0,0);
    put32(0x509e90,340007);epp_picture();drop_at(ball,0,epp_height(&s,7),far);epp_shape(ball);
    drop_at(s.glow[0],700,epp_height(&s,7),far);int before=seen.draws;assert(epp_shape(s.glow[0])&&seen.draws==before+1);
    drop_at(s.glow[1],2400,epp_height(&s,7),far);before=seen.draws;assert(epp_shape(s.glow[1])&&seen.draws==before+1);
    epp_end();
    put32(0x509e90,340014);epp_picture();drop_at(ball,0,epp_height(&s,14)-9000,far);epp_shape(ball);
    before=seen.draws;assert(epp_shape(s.glow[0])&&seen.draws==before+2);epp_end();
    /* Near the camera, one ball seen at one moment through longer and longer lenses, so that nothing but its size on the screen differs. Its own glow
     * always stays. Skin and breath are whole while the glow's half-width is 5 % of the height, EPP_SKIN_FLOOR (.15) of that from 18 to 30 %, and gone at
     * 45 %; the heart is gone at 18 %. */
    setenv("GP_WEAPON_FX_DETAIL","0",1);gp_weapon_fx_configure(1);
    drop_frame(350000);epp_shot_begin(&s,350000,far,300);
    for(int t=0;t<=196;t+=7)epp_fly(&s,ball,t,1);
    {
        const double share[7]={.03,.05,.115,.18,.30,.375,.46},left[7]={1,1,.575,.15,.15,.075,0};
        double skin[7],breath[7];
        for(int i=0;i<7;i++){
            const double off[2]={(double)epp_height(&s,196),(double)far};
            const int focal=(int)(share[i]*1080.*2.*sqrt(off[0]*off[0]+off[1]*off[1])/(1.1*3323.));
            put16(0x53e05c,focal);put16(0x53e05e,focal);
            epp_picture();assert(epp_shape(ball));
            const int heart=share[i]<.18;
            if(print)fprintf(stderr,"near: %.3f of the height: %d draws, each %llu %llu %llu %llu\n",share[i],seen.draws,seen.each[0],seen.each[1],seen.each[2],seen.each[3]);
            assert(seen.draws==(left[i]>0?heart?4:3:1));
            skin[i]=left[i]>0?(double)seen.each[1]:0;breath[i]=left[i]>0?(double)seen.each[heart?3:2]:0;
            if(print)fprintf(stderr,"  left: skin %.3f, breath %.3f, asked %.3f\n",skin[i]/skin[0],breath[i]/breath[0],left[i]);
            assert(fabs(skin[i]/skin[0]-left[i])<.03&&fabs(breath[i]/breath[0]-left[i])<.05);
            epp_end();
        }
        put16(0x53e05c,FOCAL);put16(0x53e05e,FOCAL);
    }
    unsetenv("GP_WEAPON_FX_DETAIL");gp_weapon_fx_configure(1);
    /* A crackle streak is at least six times as long as it is wide, slow as well as fast: the longest of the three of a ball's third
     * pair, seen alone (heart and skin have gone 60 ms after the ball). Where a streak points hangs on the ball's serial number, and one
     * that points away from the eye looks shorter than it is, never longer: the best of six balls. */
    float slim[4]={0};
    for(int shot=0;shot<6;shot++){
        const uint32_t at=355000u+600u*(uint32_t)shot;
        drop_frame(at);epp_shot_begin(&s,at,far,300);
        for(int t=0;t<=147;t+=7)epp_fly(&s,ball,t,1);
        for(int k=0;k<4;k++){
            drop_frame(at+217u+70u*(uint32_t)k);
            if(print)fprintf(stderr,"crackle of ball %d at %d: %d draws, %.1f long, half-width %.2f, %.1f times as long as wide\n",shot,217+70*k,after.draws,after.longest,after.widest,after.slimness);
            assert(after.draws&&after.widest<1.1f*.02f*3323.f*640.f/40000.f);
            if(after.slimness>slim[k])slim[k]=after.slimness;
        }
    }
    for(int k=0;k<4;k++)assert(slim[k]>5.8f);
    /* A hit. The haze and the flash appear in the frame after the ball's last,
     * 390 units on, the violet haze with them. 26 sparks at once; the flash
     * throws its own 14 as any flash does. A scorch without embers is asked for,
     * with a surface within 1,045 units; a burn (heart and mark), a glow over it
     * and the five spots of its rim come when that is found, and not before. The large blue glows, 200 ms later and up to
     * 3,242 units off, are the hit's: ball and halo, no ribbon, each sheds one
     * streak. */
    extern int stub_marks_taking;extern unsigned stub_marks_hits,stub_marks_kind,stub_marks_cold;extern uint32_t stub_marks_seed;extern float stub_marks_within;
    stub_marks_taking=1;
    for(int shot=0;shot<4;shot++){
        /* The second falls on the first's burn while it glows, the third far from it, and the fourth finds no surface. */
        const uint32_t at=shot==0?360000:shot==1?361000:shot==2?365000:368500;
        if(shot!=1)drop_frame(at-300);
        epp_shot_begin(&s,at-140,far,140);
        for(int t=0;t<=140;t+=7)epp_fly(&s,ball,t,0);
        drop_at(haze,0,DROP_GROUND,far);drop_at(flash,0,DROP_GROUND,far);drop_at(violet,0,DROP_GROUND,far);
        const unsigned marks=stub_marks_hits;uint64_t count=particles();const uint64_t still=ribbons();
        for(int t=7;t<=700;t+=7){
            put32(0x509e90,at+(uint32_t)t);epp_picture();
            if(t==14&&shot!=1){
                const double ground[3]={0,DROP_GROUND+40,far};
                gp_weapon_fx_hit_surface(stub_marks_seed+1u,GP_MARK_SCORCH,1,ground);assert(particles()==count);   /* another's */
                gp_weapon_fx_hit_surface(stub_marks_seed,GP_MARK_SCORCH,shot!=3,shot!=3?ground:NULL);
                assert(particles()-count==(shot==3?0:7));count=particles();
                gp_weapon_fx_hit_surface(stub_marks_seed,GP_MARK_SCORCH,1,ground);assert(particles()==count);      /* once */
            }
            put16(haze+0x200+0x4a,1356-1352*(t-7)/700);put16(violet+0x200+0x4a,t<357?4+1352*(t-7)/350:1356-1352*(t-357)/350);
            if(t<=300){put16(flash+0x200+0x4a,768-764*(t-7)/300);assert(epp_shape(flash));}
            before=seen.draws;assert(epp_shape(haze)&&seen.draws==before+1);
            before=seen.draws;assert(epp_shape(violet)&&seen.draws<=before+1);if(t>50)assert(seen.draws==before+1);
            if(t==7){
                if(print)fprintf(stderr,"hit %d: %u pieces, %u marks\n",shot,(unsigned)(particles()-count),stub_marks_hits-marks);
                assert(particles()-count==(shot==1?26+14+1:26+14));      /* the second heats the burn; its glow is new (400 ms) */
                assert(stub_marks_hits-marks==(shot==1?0u:1u));
                if(shot!=1)assert(stub_marks_kind==GP_MARK_SCORCH&&stub_marks_cold&&fabsf(stub_marks_within-1045.f)<.5f);
                count=particles();
            }
            if(t>=203&&t<=378)for(int i=0;i<5;i++){
                put16(big[i]+0x200+0x4a,374-72*(t-203)/175);
                drop_at(big[i],(int)(cosf((float)i*1.2566f)*3000),DROP_GROUND+1200,far);
                before=seen.draws;assert(epp_shape(big[i])&&seen.draws==before+2);
            }
            epp_end();
            if(t==70)assert(particles()==count);
            if(print&&shapes.discs&&(t<30||t%70==0))for(unsigned i=0;i<shapes.discs;i++)fprintf(stderr,"hit %d, %d ms: disc %.1f %.1f half %.2f red %d\n",shot,t-7,shapes.disc[i].x,shapes.disc[i].y,shapes.disc[i].half,shapes.disc[i].red);
            if((t==7&&shot!=1)||shot==3)assert(!shapes.discs);               /* nothing on a surface before one is found, or without one */
            if(shot==2&&(t==14||t==210))assert(shapes.discs==(t==14?7u:8u));  /* heart, mark and five spots; then the glow that swells over them */
            /* The second hit heats heart and mark again and brings its own glow; the first's rim goes out in its own time. */
            if(shot==1&&(t==14||t==490||t==518))assert(shapes.discs==(t==14?3u+3u:t==490?4u+1u:4u));
        }
        assert(particles()-count==5&&ribbons()==still);
        if(shot==0){drop_frame(at+800);assert(after.draws);}
        if(shot==2){
            /* Half its life on. The glow: .3 hz, heat .15 at its height. The mark: .2 hz and heat .19, the heart: .08 hz and heat .85, both a
             * quarter smaller at their end, the heat of both falling evenly. Three spots of the rim are left. */
            drop_frame(at+7+900);
            const float glow=.3f*10450.f*.5625f*640.f/(float)far,middle=960.f;unsigned rim=0;int glows=0,marks_seen=0,hearts=0;
            for(unsigned i=0;i<shapes.discs;i++){
                const float x=shapes.disc[i].x,half=shapes.disc[i].half,share=half/glow*.3f;const int red=shapes.disc[i].red;
                if(print)fprintf(stderr,"disc at %.2f: .%03d hz, red %d\n",x-middle,(int)(share*1000.f+.5f),red);
                if(fabsf(x-middle)<.02f&&fabsf(share-.3f)<.004f&&abs(red-22)<=1)glows++;
                else if(fabsf(x-middle)<.02f&&fabsf(share-.175f)<.004f&&abs(red-17)<=1)marks_seen++;
                else if(fabsf(x-middle)<.02f&&fabsf(share-.07f)<.004f&&abs(red-80)<=1)hearts++;
                else{rim++;assert(share<.061f&&fabsf(x-middle)<glow/.3f*.151f);}
            }
            assert(glows==1&&marks_seen==1&&hearts==1&&rim==3);
        }
        if(shot==1||shot==2){
            /* It lies on the surface: seen flat from the side, no large lit triangle across the view. */
            drop_frame(at+1500);assert(after.draws&&after.largest_facing<300.f);
            drop_frame(at+1790);assert(after.draws);
            drop_frame(at+1808);assert(!after.draws);                      /* 1,800 ms after the hit */
        }
        if(shot==3){drop_frame(at+1000);assert(!after.draws);}                 /* the last spark has gone (900 ms) and nothing lies there */
    }
    stub_marks_taking=0;
    /* A violet haze elsewhere, or long after a hit, stays the original's; so do the flash's rules anywhere. */
    drop_frame(370000);drop_at(violet,0,DROP_GROUND,far);put16(violet+0x200+0x4a,900);assert(!draw(violet)&&!seen.draws);
    drop_frame(371000);epp_shot_begin(&s,371000,far,140);
    for(int t=0;t<=140;t+=7)epp_fly(&s,ball,t,0);
    put32(0x509e90,371147);epp_picture();put16(haze+0x200+0x4a,1356);assert(epp_shape(haze));
    drop_at(violet,1600,DROP_GROUND,far);assert(!epp_shape(violet));drop_at(violet,1400,DROP_GROUND,far);assert(epp_shape(violet));epp_end();
    /* A burst haze with no ball that ended there is a Starburst's or a bomblet's, drawn as before: the same light with and
     * without this effect's rules, and nothing left. So is one 3,100 units from the ball, or four frames after it. */
    drop_frame(373000);put16(haze+0x200+0x4a,1356);
    uint64_t count=particles();assert(draw(haze)&&seen.draws==1&&particles()==count);const unsigned long long plain=seen.light;
    epp_shot_begin(&s,375000,far,140);drop_frame(375000);
    for(int t=0;t<=140;t+=7)epp_fly(&s,ball,t,0);
    put32(0x509e90,375147);count=particles();epp_picture();drop_at(haze,0,epp_height(&s,140)-3100,far);assert(epp_shape(haze));epp_end();
    assert(particles()==count);
    drop_frame(378000);epp_shot_begin(&s,378000,far,140);
    for(int t=0;t<=140;t+=7)epp_fly(&s,ball,t,0);
    for(int t=147;t<=161;t+=7)drop_frame(s.start+(uint32_t)t);
    put32(0x509e90,378168);count=particles();epp_picture();drop_at(haze,0,DROP_GROUND,far);put16(haze+0x200+0x4a,1356);assert(epp_shape(haze));epp_end();
    assert(particles()==count&&seen.light==plain);
    /* A craft: flashes and no haze. Four frames later, eight sparks and nothing on any surface. */
    drop_frame(381000);epp_shot_begin(&s,381000,far,140);
    for(int t=0;t<=140;t+=7)epp_fly(&s,ball,t,0);
    count=particles();
    for(int t=147;t<=168;t+=7){
        put32(0x509e90,s.start+(uint32_t)t);epp_picture();put16(flash+0x200+0x4a,768-764*(t-147)/300);drop_at(flash,0,DROP_GROUND,far);assert(epp_shape(flash));epp_end();
        assert(particles()-count==(t<168?14:14+8));
    }
    drop_frame(381168+1000);assert(!after.draws);
    /* Medium: a light goes with the ball, 26,000 units in reach, magenta. It starts at 160 ms and has its whole strength at 600. The
     * hit's starts in the haze's blue, turns magenta and falls as a square to nothing at the haze's end; the burn's comes up as that
     * goes; none 2 s after. */
    stub_marks_taking=1;
    gp_weapon_fx_configure(2);drop_frame(390000);epp_shot_begin(&s,390000,far,1001);
    float half_way=0,whole=0;
    for(int t=0;t<=1001;t+=7){
        const int calls_before=cast.calls;
        epp_fly(&s,ball,t,1);
        if(t<=161)assert(cast.calls==calls_before);
        if(t==0)assert(seen.emission<=1.f);
        if(t==196)assert(seen.emission>1.f&&seen.weapon_glare);   /* the heart glares */
        if(t>=182)assert(cast.calls==calls_before+1&&cast.count==1&&fabsf(cast.lights[0].radius-26000.f)<1.f&&cast.lights[0].rgb[2]>cast.lights[0].rgb[1]*1.5f);
        if(t==378)half_way=cast.lights[0].rgb[0];
        if(t==602)whole=cast.lights[0].rgb[0];
        if(t>602)assert(cast.lights[0].rgb[0]==whole);
    }
    if(print)fprintf(stderr,"ball's light: %.3f at 378 ms, %.3f whole\n",half_way,whole);
    assert(fabsf(half_way/whole-(378.f-160.f)/440.f)<.01f&&whole>.4f&&whole<=.5f);
    put16(haze+0x200+0x4a,1356);
    float blue=0,half=0;
    for(int t=1008;t<=1001+700;t+=7){
        const int calls_before=cast.calls;
        put32(0x509e90,390000u+(uint32_t)t);epp_picture();put16(haze+0x200+0x4a,1356-1352*(t-1008)/700);drop_at(haze,0,DROP_GROUND,far);assert(epp_shape(haze));epp_end();
        const float strongest=cast.lights[0].rgb[2];
        if(print&&(t-1008)%70==0)fprintf(stderr,"hit's light at %d ms: %.3f %.3f %.3f, reach %.0f\n",t-1008,cast.lights[0].rgb[0],cast.lights[0].rgb[1],strongest,cast.lights[0].radius);
        if(t==1008){blue=cast.lights[0].rgb[1]/cast.lights[0].rgb[0];assert(strongest<=.45f&&strongest>.25f&&cast.count==1&&fabsf(cast.lights[0].radius-26125.f)<1.f);}
        if(t==1008+350){assert(cast.lights[0].rgb[1]/cast.lights[0].rgb[0]<blue*.7f);half=cast.lights[0].rgb[0];assert(fabsf(half/whole-.45f*.25f/.5f)<.01f);}   /* wholly magenta, a quarter left */
        if(t==1008+420)assert(fabsf(cast.lights[0].rgb[0]/half-.16f/.25f)<.02f);
        if(t>=1008+595)assert(cast.calls==calls_before);        /* under .02: none */
    }
    /* The crackle a ball still has at its hit is out 60 ms after it (its life is 300 ms or more); the hit's 26 sparks fly on. */
    gp_weapon_fx_configure(1);drop_frame(392000);epp_shot_begin(&s,392000,far,300);
    for(int t=0;t<=294;t+=7)epp_fly(&s,ball,t,1);
    const unsigned crackle=shapes.streaks/2;
    for(int t=0;t<=70;t+=10){
        put32(0x509e90,392301u+(uint32_t)t);epp_picture();put16(haze+0x200+0x4a,1356-2*t);drop_at(haze,0,DROP_GROUND,far);assert(epp_shape(haze));epp_end();
        if(print)fprintf(stderr,"%d ms after a hit: %u streaks (%u before it)\n",t,shapes.streaks/2,crackle);
        assert(t<60?shapes.streaks/2>=26+crackle:shapes.streaks/2==26);     /* (heart and skin of the ball are still there before) */
    }
    assert(crackle==12);
    gp_weapon_fx_configure(2);
    /* With its burn: the burn's light has the scorch's place once the hit's has gone, .3 for each of the heart's heat. */
    drop_frame(393500);epp_shot_begin(&s,393500,far,140);
    for(int t=0;t<=140;t+=7)epp_fly(&s,ball,t,0);
    put32(0x509e90,393647);epp_picture();put16(haze+0x200+0x4a,1356);drop_at(haze,0,DROP_GROUND,far);assert(epp_shape(haze));epp_end();
    {const double ground[3]={0,DROP_GROUND+40,far};gp_weapon_fx_hit_surface(stub_marks_seed,GP_MARK_SCORCH,1,ground);}
    int lit=cast.calls;drop_frame(393647+750);assert(cast.calls==lit+1&&cast.count==1&&fabsf(cast.lights[0].radius-8360.f)<1.f&&fabsf(cast.lights[0].rgb[0]/whole-.3f*.85f*(1.f-750.f/1800.f)/.5f)<.01f);
    drop_frame(393647+1800);assert(cast.calls==lit+1&&!after.draws);
    stub_marks_taking=0;
    /* Back to Original with a ball in the air: nothing. */
    drop_frame(395000);epp_shot_begin(&s,395000,far,300);
    for(int t=0;t<=98;t+=7)epp_fly(&s,ball,t,1);
    gp_weapon_fx_configure(0);drop_frame(395105);assert(!after.draws&&!draw(ball)&&!seen.draws);
}
/* The PLASMA (23 December 2026; docs/WEAPON-EFFECTS.md): one lance and its
 * hit, as the engine draws them (GP_WEAPON_FX_TRACE=2), a frame every 7 ms:
 * seventeen glows laid 10 ms apart across the view, the newest drawn first,
 * each with its ring after it, one band of 24 triangles in one draw. */
enum { PLASMA_GLOW_SLOT=200, PLASMA_RING_SLOT=220, PLASMA_HAZE_SLOT=240, PLASMA_POINT=242, PLASMA_LONE=250, PLASMA_GLOWS=17 };
typedef struct { int z,bare;int glows,rings,known;uint64_t lines; } lance;   /* bare: no rings. glows, rings: draws of this frame, and rings drawn; known: glows with more than their two */
static void plasma_picture(void){clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_frame_begin(1);} /* as the game does: a frame begins twice in one picture */
static void plasma_frame(uint32_t tick){put32(0x509e90,tick);plasma_picture();finish();gp_weapon_fx_lights_apply();}
/* across: its Z axis runs across the view, as a lance's that crosses it does; else it faces the camera. */
static uint32_t plasma_record(int slot,int kind,int variant,int scale,int x,int y,int z,int across){
    const uint32_t r=drop_record(slot,kind,variant,scale,x,y,z),t=r+0x200;
    for(int i=0;i<9;i++)put16(t+(uint32_t)i*2,0);
    if(across){put16(t+4,16384);put16(t+8,16384);put16(t+12,-16384);}
    else{put16(t,16384);put16(t+8,16384);put16(t+16,16384);}
    return r;
}
static void plasma_lance(lance *l,uint32_t start,int t){
    put32(0x509e90,start+(uint32_t)t);plasma_picture();
    l->glows=l->rings=l->known=0;
    for(int i=PLASMA_GLOWS-1;i>=0;i--){
        const int age=t-10*i;
        if(age<0||age>=700)continue;
        const int x=-42000+i*5234+age*39/10;
        int before=seen.draws;
        assert(epp_shape(plasma_record(PLASMA_GLOW_SLOT+i,GP_FX_MISSILE_GLOW,3,240-236*age/700,x,0,l->z,1)));
        l->glows+=seen.draws-before;l->known+=seen.draws-before>2;
        if(l->bare)continue;
        before=seen.draws;
        l->rings+=epp_shape(plasma_record(PLASMA_RING_SLOT+i,GP_FX_PLASMA,age/140,64+60*age/700,x,0,l->z,1))&&seen.draws==before+1&&rung.triangles==24;
    }
    assert(rung.draws==l->rings);
    const uint64_t before=ribbons();epp_end();l->lines=ribbons()-before;
}
/* Count glows of a lance at one place, each with its ring, all at this moment. Returns the light of the first's halo. */
static unsigned long long plasma_halo(int count,int scale,int z){
    plasma_picture();unsigned long long light=0;
    for(int i=0;i<count;i++){
        assert(epp_shape(plasma_record(PLASMA_GLOW_SLOT+i,GP_FX_MISSILE_GLOW,3,scale,0,0,z,0)));
        if(!i)light=seen.each[1];
        assert(epp_shape(plasma_record(PLASMA_RING_SLOT+i,GP_FX_PLASMA,0,64,0,0,z,0)));
    }
    epp_end();return light;
}
/* The light of the line of three glows of this scale across the view, at one moment. */
static unsigned long long plasma_line(uint32_t at,int scale,int z){
    plasma_frame(at-3000);
    for(int k=0;k<2;k++){
        put32(0x509e90,at);plasma_picture();
        for(int i=2;i>=0;i--){
            assert(epp_shape(plasma_record(PLASMA_GLOW_SLOT+i,GP_FX_MISSILE_GLOW,3,scale,(i-1)*5234,0,z,1)));
            assert(epp_shape(plasma_record(PLASMA_RING_SLOT+i,GP_FX_PLASMA,0,64,(i-1)*5234,0,z,1)));
        }
        epp_end();
    }
    return after.light;
}
/* One frame of a hit: the haze and its points, the points first. Counts the draws of each. */
static void plasma_hit_frame(uint32_t at,int t,int z,int craft,int *haze,int *points){
    put32(0x509e90,at+(uint32_t)t);plasma_picture();*haze=*points=0;
    for(int i=0;i<6;i++){
        const uint32_t r=plasma_record(PLASMA_POINT+i,GP_FX_PLASMA,6,craft?64:96-80*t/1000,(i-3)*t,DROP_GROUND+t,z,0);
        const int before=seen.draws,held=epp_shape(r);
        assert(held==(seen.draws>before));*points+=seen.draws-before;
    }
    if(t<700){
        const uint32_t r=drop_record(PLASMA_HAZE_SLOT,GP_FX_PLASMA,5,1356-1352*t/700,0,DROP_GROUND,z);
        const int before=seen.draws;assert(epp_shape(r));*haze=seen.draws-before;
    }
    epp_end();
}
static void plasma(void){
    scene();engine_tick=900000;
    const int print=getenv("PLASMA_PRINT")!=NULL,far=90000;
    int haze=0,points=0;
    /* Original: nothing of it. */
    gp_weapon_fx_configure(0);plasma_frame(500000);
    const uint64_t none=particles();
    put32(0x509e90,500007);plasma_picture();
    assert(!epp_shape(plasma_record(PLASMA_GLOW_SLOT,GP_FX_MISSILE_GLOW,3,240,0,0,far,1))&&!epp_shape(plasma_record(PLASMA_RING_SLOT,GP_FX_PLASMA,0,64,0,0,far,1))&&
           !epp_shape(drop_record(PLASMA_HAZE_SLOT,GP_FX_PLASMA,5,1356,0,DROP_GROUND,far))&&!epp_shape(plasma_record(PLASMA_POINT,GP_FX_PLASMA,6,96,0,DROP_GROUND,far,0)));
    epp_end();assert(!seen.draws&&!after.draws&&particles()==none);
    /* Every ring is the engine's at Original and none is from Low up: a lance's in its five shapes and the wall's, near and far, one draw each. */
    for(int level=0;level<3;level++){
        gp_weapon_fx_configure(level);plasma_frame(505000+(uint32_t)level*100);
        for(int shape=0;shape<5;shape++)for(int z=3000;z<=far;z*=5){
            assert(draw(plasma_record(PLASMA_RING_SLOT,GP_FX_PLASMA,shape,64+12*shape,0,0,z,shape&1))==(level>0)&&seen.draws==(level>0)&&(!level||rung.triangles==24));
            assert(draw(plasma_record(PLASMA_RING_SLOT+1,GP_FX_PLASMA,shape,4+349*shape,0,0,z,0))==(level>0)&&seen.draws==(level>0)&&(!level||(rung.triangles>24&&rung.triangles<=198)));
        }
    }
    /* Low. Pink glows without rings are a Rocket's: the ball and the halo of any trail glow, joined by its ribbon, and no more. */
    gp_weapon_fx_configure(1);plasma_frame(510000);
    lance l={far,1,0,0,0,0};
    const int calls=cast.calls;
    for(int t=0;t<=161;t+=7){
        plasma_lance(&l,510000,t);const int n=t/10<16?t/10+1:17;
        assert(l.glows==2*n&&!l.known&&l.lines==(uint64_t)(n-1));
    }
    {
        /* To the vertex what another missile's glow of that size is. */
        plasma_frame(512000);assert(draw(plasma_record(PLASMA_LONE,GP_FX_MISSILE_GLOW,3,240,0,0,far,1)));
        const size_t given=seen.given,triangles=seen.triangles;const int two=seen.draws;
        assert(draw(plasma_record(PLASMA_LONE+1,GP_FX_MISSILE_GLOW,1,240,0,0,far,1))&&seen.given==given&&seen.triangles==triangles&&seen.draws==two&&two==2);
    }
    /* With its rings it is a lance: from its second frame each glow has its
     * ball, its halo and, for 180 ms, the pulse, and all 17 rings are
     * drawn, alike to the material, so that the renderer makes one draw of them. Its line is a sheath and a line inside it from the first glow to
     * the last, with a further cut where each end's taper is whole (one for both
     * while there are but two glows), and the Rocket's ribbon is gone.
     * It casts no light and throws nothing until the glows are nearly gone. */
    plasma_frame(520000);l=(lance){far,0,0,0,0,0};
    uint64_t made=particles();
    for(int t=0;t<=413;t+=7){
        plasma_lance(&l,520000,t);const int n=t/10<16?t/10+1:17;
        const int fresh=t<=160&&t%10<7;   /* a glow laid in this frame is drawn before its ring: it is known in the next */
        if(print&&t<=210)fprintf(stderr,"lance %3d: %d glows, %d draws, %d with a pulse, %d rings, %llu lengths\n",t,n,l.glows,l.known,l.rings,(unsigned long long)l.lines);
        assert(l.rings==n&&l.lines==(uint64_t)(n<2?0:n==2?4:2*(n-1)+4)&&l.glows==2*n+l.known);
        if(t>7&&t<170)assert(l.known>=n-1-fresh);
        if(t>=350)assert(!l.known);
        assert(!seen.weapon_glare&&seen.material.blend==GP_BLEND_ONE_ONE&&!seen.material.depth_write);
    }
    assert(particles()==made&&cast.calls==calls);
    /* The wake: each glow leaves one as it falls below scale 96, 427 ms after it was laid, is full as it is born and only fades, and is gone 1,800 ms later. */
    for(int t=420;t<=868;t+=7){
        plasma_lance(&l,520000,t);int due=0;
        for(int i=0;i<PLASMA_GLOWS;i++)due+=240-236*(t-10*i)/700<96||t-10*i>=700;
        assert(particles()-made==(uint64_t)due);
    }
    assert(particles()-made==17&&!l.glows);
    unsigned long long last=after.light;const unsigned long long whole=last;
    for(int t=875;t<=160+434+1800;t+=7){plasma_frame(520000+(uint32_t)t);assert(after.light<=last);last=after.light;if(t==1302)assert(after.light&&after.light<whole*3/4);}
    plasma_frame(520000+160+434+1801);assert(!after.draws);
    {
        /* The halo follows its glow: all measured at one size on the screen
         * and one moment. Whole from scale 160 up, 0.93 of 2.0 at 96, 0.6 from
         * 76 down. Sixteen in one place keep half of theirs each. */
        static const int scales[6]={240,160,96,76,64,40};unsigned long long lit[6];
        plasma_frame(529900);put32(0x509e90,530000);plasma_halo(1,240,240*375);
        for(int i=0;i<6;i++){lit[i]=plasma_halo(1,scales[i],scales[i]*375);if(print)fprintf(stderr,"halo at %3d: %llu\n",scales[i],lit[i]);}
        assert(fabs((double)lit[1]/lit[0]-1)<.03&&lit[0]*2>lit[2]*3&&fabs((double)lit[4]/lit[2]-.643)<.05&&fabs((double)lit[3]/lit[4]-1)<.03&&fabs((double)lit[5]/lit[4]-1)<.03);
        plasma_frame(531900);put32(0x509e90,532000);plasma_halo(1,96,36000);const unsigned long long one=plasma_halo(1,96,36000);
        plasma_halo(16,96,36000);const unsigned long long crowd=plasma_halo(16,96,36000);
        if(print)fprintf(stderr,"one of sixteen halos: %.3f\n",(double)crowd/(double)one);
        assert(fabs((double)crowd/(double)one-.5)<.04);
    }
    {
        /* Two glows in one place share their light from the second picture on, each keeping 0.841 of its own whichever is drawn first, and one that is gone has left the count by the picture after its last. */
        for(int turn=0;turn<2;turn++){
            unsigned long long lit[4][2]={{0}};   /* both, in the third picture; then each alone, for each flickers by itself, in the second one it is alone in */
            plasma_frame(532500+(uint32_t)turn*600);put32(0x509e90,532600+(uint32_t)turn*600);plasma_halo(1,96,36000);
            for(int k=0;k<7;k++){
                plasma_picture();
                for(int i=0;i<2;i++){
                    const int slot=turn?1-i:i,before=seen.draws;
                    if(k>2&&slot!=(k-3)/2)continue;
                    assert(epp_shape(plasma_record(PLASMA_GLOW_SLOT+slot,GP_FX_MISSILE_GLOW,3,96,0,0,36000,0)));lit[k<3?0:1+(k-3)/2][slot]=seen.each[before+1];
                    assert(epp_shape(plasma_record(PLASMA_RING_SLOT+slot,GP_FX_PLASMA,0,64,0,0,36000,0)));
                }
                epp_end();
            }
            const double first=(double)lit[0][0]/(double)lit[1][0],second=(double)lit[0][1]/(double)lit[2][1];
            if(print)fprintf(stderr,"two in one place, %s drawn first: %.3f and %.3f\n",turn?"the second":"the first",first,second);
            assert(fabs(first-.841)<.03&&fabs(second-.841)<.03);
        }
    }
    {
        /* Large on the screen the ball is 0.91 of another missile's at that place, and stands alone; far off it is as large. */
        const double ball=3655.*240./256.;
        for(int k=0;k<2;k++){
            const int z=(int)(640.*ball/((k?.18:.04)*1080.));float across[2];
            plasma_frame(533900+(uint32_t)k*2000);put32(0x509e90,534000+(uint32_t)k*2000);plasma_halo(1,240,z);
            for(int other=0;other<2;other++){
                plasma_picture();assert(epp_shape(plasma_record(other?PLASMA_LONE+1:PLASMA_GLOW_SLOT,GP_FX_MISSILE_GLOW,other?1:3,240,0,0,z,0)));
                if(!other)assert(seen.draws==(k?1:3));
                const float rim=(seen.first[2]-seen.first[0])*.5f/640.f;   /* so close, the outline is the rim's, before the middle */
                across[other]=rim/sqrtf(1.f+rim*rim);epp_end();
            }
            if(print)fprintf(stderr,"ball: %.3f of another's\n",across[0]/across[1]);
            assert(fabsf(across[0]/across[1]-(k?.91f:1.f))<.02f);
        }
    }
    {
        /* Line and sheath have half their light at half the scale: 0.5 and 0.4 at 64, 1.0 and 0.8 at 128. */
        const unsigned long long full=plasma_line(539000,128,far),half=plasma_line(545000,64,far);
        if(print)fprintf(stderr,"line at 64: %.3f of that at 128\n",(double)half/(double)full);
        assert(full&&fabs((double)half/(double)full-.5)<.07)   /* the sheath flickers */;
    }
    /* The hit: sparks and a scar; the dome in one draw; the points, which the
     * engine draws before it, are known from the second frame: a ball, a halo
     * and a star each. */
    for(int shot=0;shot<3;shot++){
        /* The second falls on the first's place 300 ms later: more sparks and a hotter scar. The third a long time after. */
        const uint32_t at=shot==0?546000:shot==1?546300:551000;
        if(shot!=1)plasma_frame(at-100);
        made=particles();
        plasma_hit_frame(at,0,far,0,&haze,&points);
        if(print)fprintf(stderr,"hit %d: %u pieces, after %d\n",shot,(unsigned)(particles()-made),after.draws);
        assert(haze==1&&!(shot!=1&&points)&&particles()-made==(shot==1?12u:13u));
        if(shot==0){
            for(int t=7;t<=280;t+=7){plasma_hit_frame(at,t,far,0,&haze,&points);assert(haze==1&&points==18);}
            continue;
        }
        for(int t=7;t<=980;t+=7){plasma_hit_frame(at,t,far,0,&haze,&points);assert(haze==(t<700)&&points==18);}
        assert(particles()-made==(shot==1?12u:13u));
        plasma_frame(at+1800);plasma_frame(at+2400);assert(after.draws&&after.light);   /* cooling: all but black by now */
        plasma_frame(at+2601);assert(!after.draws);
    }
    {
        /* No ripple runs out under the ring any more: with the haze out of the picture the frame's world draws are the scar's from then on. */
        plasma_frame(554900);plasma_hit_frame(555000,0,far,0,&haze,&points);
        plasma_frame(555700);const int with=after.draws;plasma_frame(555801);const int without=after.draws;
        if(print)fprintf(stderr,"after the hit: %d draws, then %d\n",with,without);
        assert(with==without&&!rung.draws);
        /* A point: its ball is .7 of the sprite and stays at one light, its star has the size of the sprite, arms upright. */
        put32(0x509e90,556500);plasma_picture();
        const uint32_t point=plasma_record(PLASMA_POINT,GP_FX_PLASMA,6,96,0,DROP_GROUND,far,0);
        assert(epp_shape(drop_record(PLASMA_HAZE_SLOT,GP_FX_PLASMA,5,1356,0,DROP_GROUND,far)));epp_end();
        put32(0x509e90,556507);plasma_picture();assert(epp_shape(point)&&seen.draws==3);
        const gp_fx_asset *mote=&gp_fx_assets[0][GP_FX_ASSET_MOTE];const float pixel=640.f*fov/(float)far*96.f/256.f;
        if(print)fprintf(stderr,"a point: ball %.2f px wide, all %.2f px, star to halo peak %u\n",seen.first[2]-seen.first[0],seen.box[2]-seen.box[0],seen.peak);
        float wide=0;const gp_fx_layer *small=&gp_fx_assets[2][GP_FX_ASSET_MOTE].layer[0];   /* as it starts, in the version for its size */
        for(unsigned i=0;i<small->vertices;i++){const float x=small->positions[i*3]*small->scale,y=small->positions[i*3+1]*small->scale,out=hypotf(x,y);if(out>wide)wide=out;}
        assert(fabsf((seen.first[2]-seen.first[0])/(2.f*wide*pixel)-.7f)<.03f&&fabsf((seen.box[3]-seen.box[1])/(2.f*mote->layer[2].radius*pixel)-1.f)<.2f);epp_end();
    }
    /* A craft: its points stay one size. Sparks and no scar,
     * whichever of the two is drawn first, and six crackles from each point
     * where it is then. No light at Low. */
    int casts=cast.calls;
    plasma_frame(569900);made=particles();
    plasma_hit_frame(570000,0,far,1,&haze,&points);assert(haze==1&&particles()-made==16);
    for(int t=7;t<600;t+=7){
        plasma_hit_frame(570000,t,far,1,&haze,&points);assert(points==18);
        assert(particles()-made==(uint64_t)(16+6*(t/100+1)));
    }
    assert(particles()-made==16+36&&after.draws);
    plasma_frame(571020);assert(!after.draws);
    plasma_frame(572000);made=particles();
    put32(0x509e90,572100);plasma_picture();assert(epp_shape(drop_record(PLASMA_HAZE_SLOT,GP_FX_PLASMA,5,1356,0,DROP_GROUND,far)));epp_end();
    assert(particles()-made==13);   /* as on a surface; the points then bring the other four */
    for(int t=7;t<600;t+=7)plasma_hit_frame(572100,t,far,1,&haze,&points);
    assert(particles()-made==17+36);
    plasma_frame(573120);assert(!after.draws&&cast.calls==casts);
    /* A point with no such haze near is the original's; so is one 2,100 units off, or one that started small. */
    plasma_frame(575000);assert(!draw(plasma_record(PLASMA_LONE,GP_FX_PLASMA,6,96,0,0,far,0))&&!seen.draws);
    plasma_frame(576000);plasma_hit_frame(576100,0,far,0,&haze,&points);
    put32(0x509e90,576107);plasma_picture();
    assert(epp_shape(drop_record(PLASMA_HAZE_SLOT,GP_FX_PLASMA,5,1342,0,DROP_GROUND,far)));
    assert(!epp_shape(plasma_record(PLASMA_LONE,GP_FX_PLASMA,6,96,2100,DROP_GROUND,far,0)));
    assert(epp_shape(plasma_record(PLASMA_LONE+1,GP_FX_PLASMA,6,96,1900,DROP_GROUND,far,0)));
    assert(!epp_shape(plasma_record(PLASMA_LONE+3,GP_FX_PLASMA,6,20,500,DROP_GROUND,far,0)));   /* an EPP's point */
    epp_end();
    /* An EPP and a PLASMA strike one place 100 ms apart, each first in turn.
     * The EPP's violet haze grows from 4, the PLASMA's starts whole: each is
     * drawn once by its own rules, and only the PLASMA's throws its sparks. */
    const uint32_t ball=epp_record(EPP_BALL,GP_FX_MISSILE_GLOW,0,256),burst=epp_record(EPP_HAZE_SLOT,GP_FX_BURST_HAZE,0,1356),violet=epp_record(EPP_VIOLET,GP_FX_PLASMA,5,4);
    for(int turn=0;turn<2;turn++){
        const uint32_t at=turn?590000:580000,lead=turn?100:0,follow=turn?0:100;   /* the EPP's hit at at+lead, the PLASMA's at at+follow */
        plasma_frame(at-300);
        epp_shot s;epp_shot_begin(&s,at+lead-147,far,140);
        uint64_t pink=0;
        for(int t=-147;t<=690;t+=7){
            const int e=t-(int)lead,p=t-(int)follow;
            put32(0x509e90,at+(uint32_t)t);plasma_picture();
            if(e>=-147&&e<=-7){drop_at(ball,0,epp_height(&s,e+147),far);assert(epp_shape(ball));}
            if(e>=0&&e<700){
                drop_at(burst,0,DROP_GROUND,far);put16(burst+0x200+0x4a,1356-1352*e/700);assert(epp_shape(burst));
                drop_at(violet,0,DROP_GROUND,far);put16(violet+0x200+0x4a,e<350?4+1352*e/350:1356-1352*(e-350)/350);
                const uint64_t before=particles();const int one=seen.draws;assert(epp_shape(violet)&&particles()==before&&seen.draws<=one+1);
                /* Its points come late, small and wide of it: the original's, beside a PLASMA's haze as anywhere. */
                if(e>=203)assert(!epp_shape(plasma_record(PLASMA_LONE+4,GP_FX_PLASMA,6,20,1500,DROP_GROUND,far,0)));
            }
            if(p>=0&&p<700){
                const uint64_t before=particles();
                assert(epp_shape(drop_record(PLASMA_HAZE_SLOT,GP_FX_PLASMA,5,1356-1352*p/700,0,DROP_GROUND,far)));
                pink+=particles()-before;
                const int one=seen.draws;assert(epp_shape(plasma_record(PLASMA_POINT,GP_FX_PLASMA,6,96-80*p/1000,0,DROP_GROUND+p,far,0))&&seen.draws==one+3);
            }
            epp_end();
        }
        if(print)fprintf(stderr,"both, turn %d: %u pieces of the PLASMA's\n",turn,(unsigned)pink);
        assert(pink==13);
    }
    /* Medium: five of the seventeen glows cast a light of 16,000 units, and the scar one of 9,000. No glare. */
    gp_weapon_fx_configure(2);plasma_frame(600000);l=(lance){far,0,0,0,0,0};
    for(int t=0;t<=175;t+=7){plasma_lance(&l,600000,t);assert(!seen.weapon_glare&&!after.weapon_glare);}
    if(print)fprintf(stderr,"medium: %u lights\n",cast.count);
    assert(cast.count==5);
    for(unsigned i=0;i<5;i++)assert(fabsf(cast.lights[i].radius-16000.f)<1.f&&cast.lights[i].rgb[2]>cast.lights[i].rgb[1]*2.f);
    plasma_frame(602500);plasma_hit_frame(603000,0,far,0,&haze,&points);plasma_frame(603400);
    assert(cast.count==1&&fabsf(cast.lights[0].radius-9000.f)<1.f);
    plasma_frame(603000+1800);int lit=cast.calls;plasma_frame(603000+2601);assert(cast.calls==lit&&!after.draws);
    /* The hit on a craft casts one of 9,000 that falls evenly for 600 ms. */
    plasma_frame(606900);plasma_hit_frame(607000,0,far,1,&haze,&points);
    assert(cast.count==1&&fabsf(cast.lights[0].radius-9000.f)<1.f);const float bright=cast.lights[0].rgb[0];
    plasma_frame(607300);assert(cast.count==1&&fabsf(cast.lights[0].rgb[0]/bright-.5f)<.01f);
    lit=cast.calls;plasma_frame(607601);assert(cast.calls==lit);
    /* Close to the camera a glow is its ball alone: halo and pulse are gone, and the ball is seen from inside. */
    gp_weapon_fx_configure(1);plasma_frame(610000);l=(lance){9000,0,0,0,0,0};
    for(int t=0;t<=42;t+=7){
        put32(0x509e90,610000u+(uint32_t)t);plasma_picture();
        assert(epp_shape(plasma_record(PLASMA_GLOW_SLOT,GP_FX_MISSILE_GLOW,3,240-236*t/700,0,0,9000,0)));
        if(t)assert(seen.draws==1);
        assert(epp_shape(plasma_record(PLASMA_RING_SLOT,GP_FX_PLASMA,0,64+60*t/700,0,0,9000,0)));epp_end();
    }
    /* Back to Original with a lance in the air and a scar: nothing. */
    plasma_hit_frame(610049,0,far,0,&haze,&points);
    gp_weapon_fx_configure(0);plasma_frame(610056);assert(!after.draws&&!draw(plasma_record(PLASMA_GLOW_SLOT,GP_FX_MISSILE_GLOW,3,200,0,0,far,1))&&!seen.draws);
}
/* The rings from the atlas (25 December 2026; fx_rings.h): when it goes up and what it holds, the shockwave's levels and
 * its turn, and what the wall's ring is made of at each size and age. */
static uint32_t ring_wave_record(int slot,unsigned frame,int scale,int z){
    const uint32_t r=record(slot,GP_FX_SHOCK,0,scale,z);const uint8_t variant=(uint8_t)source_of(GP_FX_SHOCK,0)->variant;
    for(size_t i=0;i<sizeof gp_weapon_fx_sources/sizeof *gp_weapon_fx_sources;i++){
        const gp_weapon_fx_source *w=&gp_weapon_fx_sources[i];
        if(w->kind==GP_FX_SHOCK&&w->variant==variant&&w->frame==frame){put32(PAYLOAD+slot*STEP-24,w->size);put32(PAYLOAD+slot*STEP-12,w->location);return r;}
    }
    assert(!"a wave has ten frames");return 0;
}
/* Where a corner lies round the ring's middle, which is the screen's. */
static float ring_angle(const gp_render_vertex *v){return atan2f(540.f-v->y,v->x-960.f);}
static float ring_turned(float from,float to){return remainderf(to-from,6.2831853f);}
static unsigned ring_light(float level){return (unsigned)(level*255.f+.5f);}
/* The wall's ring of this age and line radius on the screen, in pixels: its triangles. age: ms of its 800. */
static size_t ring_wall(uint32_t at,int age,float pixels){
    const int scale=4+1396*age/800,z=(int)(640.f*fov*1727.f*(float)scale/256.f/pixels);
    put32(0x509e90,at);assert(draw(plasma_record(PLASMA_RING_SLOT,GP_FX_PLASMA,0,4,0,0,z,0)));
    for(int t=0;t<age;t+=100){put32(0x509e90,at+(uint32_t)t);assert(draw(plasma_record(PLASMA_RING_SLOT,GP_FX_PLASMA,t/160,4+1396*t/800,0,0,z,0)));}
    put32(0x509e90,at+(uint32_t)age);assert(draw(plasma_record(PLASMA_RING_SLOT,GP_FX_PLASMA,age/160,scale,0,0,z,0))&&seen.draws==1);
    return rung.triangles;
}
static void rings(void){
    scene();
    /* The atlas goes up in the first frame that begins with the effects on, a menu's too, and once; at Original never. */
    gp_weapon_fx_configure(0);atlas.uploads=0;
    if(atlas.handle){gp_render_texture_release(atlas.handle);}      /* as when the renderer was opened anew: its handle is unknown */
    phase=GP_RENDER_FRONTEND;gp_weapon_fx_frame_begin(0);assert(!atlas.uploads);
    gp_weapon_fx_configure(1);gp_weapon_fx_frame_begin(0);assert(atlas.uploads==1&&!atlas.in_play&&atlas.bytes==0xb1817b27637c6ec5u);
    phase=GP_RENDER_GAME;for(int i=0;i<3;i++)gp_weapon_fx_frame_begin(1);
    assert(atlas.uploads==1);
    /* Gamma Correction: the texels follow the game's curve, as the palettes do, and go up again only when it moves. */
    const int gone=atlas.released;guest[0x504fdf]=15;gp_weapon_fx_frame_begin(1);gp_weapon_fx_frame_begin(1);
    assert(atlas.uploads==2&&atlas.released==gone+1&&atlas.bytes!=0xb1817b27637c6ec5u);
    guest[0x504fdf]=10;gp_weapon_fx_frame_begin(1);assert(atlas.uploads==3&&atlas.bytes==0xb1817b27637c6ec5u);
    /* The wave: both strips at the levels of the table at each tenth of its life, 64 triangles, 32 once the young one is gone (.85). */
    static const float young[10]={1,.9287f,.8007f,.663f,.5117f,.3587f,.2168f,.0996f,.0198f,0},old[10]={0,.0427f,.1197f,.2107f,.2984f,.3659f,.3965f,.3729f,.2647f,.1061f};
    float first=0;
    for(unsigned f=0;f<10;f++){
        put32(0x509e90,300000+f*110);assert(draw(ring_wave_record(20,f,1360,DISTANCE))&&seen.draws==1);
        const int two=f&&f<9;
        assert(rung.triangles==(two?64u:32u)&&rung.corners==(two?68u:34u));
        assert(rung.v[0].rgba[0]==ring_light(f<9?young[f]:old[f])&&(!two||rung.v[34].rgba[0]==ring_light(old[f])));
        for(size_t i=0;i<rung.corners;i++)assert(rung.v[i].rgba[0]==rung.v[i/34*34].rgba[0]&&fabsf(rung.v[i].depth-rung.v[0].depth)<1e-6f);
        /* It turns by .40 over its life and is a circle of the engine's size. */
        const float angle=ring_angle(&rung.v[0]),radius=hypotf(rung.v[17].x-960.f,rung.v[17].y-540.f);
        if(!f)first=angle;
        assert(fabsf(fabsf(ring_turned(first,angle))-.04f*(float)f)<2e-3f);
        assert(fabsf(radius/(64.2f*1990.5f/64.f*1360.f/256.f*640.f*fov/DISTANCE)-1.f)<2e-3f);
    }
    /* Between frames it goes on: half way through the frame it is at the twentieth between two tenths. */
    put32(0x509e90,310000);assert(draw(ring_wave_record(20,0,1360,DISTANCE)));put32(0x509e90,310110);assert(draw(ring_wave_record(20,1,1360,DISTANCE)));
    put32(0x509e90,310165);assert(draw(ring_wave_record(20,1,1360,DISTANCE))&&abs((int)rung.v[0].rgba[0]-(int)ring_light(.8626f))<=1);
    for(unsigned f=0;f<9;f++){put32(0x509e90,312000+f*110);assert(draw(ring_wave_record(20,f,1360,DISTANCE)));}
    put32(0x509e90,312000+880+40);assert(draw(ring_wave_record(20,8,1360,DISTANCE))&&rung.triangles==64);put32(0x509e90,312000+880+56);assert(draw(ring_wave_record(20,8,1360,DISTANCE))&&rung.triangles==32);
    /* The PLASMA's line: each age from its own progress on, whole there and dimmed towards the next. */
    for(unsigned i=0;i+1<GP_FX_RING_AGES;i++){
        static fx_ring_mesh m[3];const float at=gp_fx_ring_line_at[i],next=gp_fx_ring_line_at[i+1];
        m[0].corners=m[0].indices=m[1].corners=m[1].indices=m[2].corners=m[2].indices=0;
        fx_ring_line(&m[0],at,0,1.f);fx_ring_line(&m[1],(at+next)*.5f,0,1.f);fx_ring_line(&m[2],i+2<GP_FX_RING_AGES?next:1.f,0,1.f);
        const float half=(1.f+gp_fx_ring_line_light[i+1]/gp_fx_ring_line_light[i])*.5f;
        assert(m[0].indices==72&&m[0].corner[0].level==1.f&&fabsf(m[1].corner[0].level-(half<1.f?half:1.f))<1e-4f&&m[1].corner[0].v==m[0].corner[0].v&&m[1].corner[0].u==m[0].corner[0].u);
        if(i+2<GP_FX_RING_AGES)assert(m[2].corner[0].level==1.f&&(m[2].corner[0].v!=m[0].corner[0].v||m[2].corner[0].u!=m[0].corner[0].u));
        else assert(fabsf(m[2].corner[0].level-gp_fx_ring_line_light[31]/gp_fx_ring_line_light[30])<1e-4f);
    }
    /* Two waves of one blast are turned differently. */
    put32(0x509e90,320000);assert(draw(ring_wave_record(20,0,1360,DISTANCE)));first=ring_angle(&rung.v[0]);
    assert(draw(ring_wave_record(21,0,1360,DISTANCE))&&fabsf(ring_turned(first,ring_angle(&rung.v[0])))>.01f);
    /* Its plane through the camera: cut at the near plane, still in the atlas (ring_see) and in front of the eye. */
    const uint32_t through=ring_wave_record(22,3,4000,2000);
    put16(TRANSFORM+22*STEP+8,0);put16(TRANSFORM+22*STEP+10,-16384);put16(TRANSFORM+22*STEP+14,16384);put16(TRANSFORM+22*STEP+16,0);put32(TRANSFORM+22*STEP+0x16+4,(uint32_t)-900);
    put32(0x509e90,330000);assert(draw(through)&&seen.draws==1&&rung.triangles<64&&rung.triangles>8);
    /* The wall's ring: wash, two sets of arcs, line, seven filaments. The arcs have half their segments under 96 px of
     * line radius, and there are no filaments under 20 px or from six fifteenths of its life; the wash ends at thirteen. */
    const size_t near_by=ring_wall(340000,120,300),smaller=ring_wall(342000,120,80),dot=ring_wall(344000,120,15),later=ring_wall(346000,400,300),end=ring_wall(348000,720,300);
    if(getenv("RINGS_PRINT"))fprintf(stderr,"wall ring: %zu near, %zu at 80 px, %zu at 15 px, %zu at 400 ms, %zu at 720 ms\n",near_by,smaller,dot,later,end);
    assert(near_by>=190&&near_by<=198&&smaller==near_by-64&&dot==120&&later==184&&end==152);
    /* First drawn as large as a lance's ring it is one until it is larger than those ever are. */
    put32(0x509e90,350000);assert(draw(plasma_record(PLASMA_RING_SLOT+2,GP_FX_PLASMA,0,90,0,0,DISTANCE,0))&&rung.triangles==24);
    put32(0x509e90,350017);assert(draw(plasma_record(PLASMA_RING_SLOT+2,GP_FX_PLASMA,0,120,0,0,DISTANCE,0))&&rung.triangles==24);
    put32(0x509e90,350034);assert(draw(plasma_record(PLASMA_RING_SLOT+2,GP_FX_PLASMA,0,150,0,0,DISTANCE,0))&&rung.triangles==120);
}
/* A driver that refuses the atlas: the original's rings are drawn. Last, for the driver is not asked again. */
static void rings_refused(void){
    scene();gp_weapon_fx_configure(1);
    if(atlas.handle)gp_render_texture_release(atlas.handle);
    atlas.refuse=1;atlas.uploads=0;put32(0x509e90,360000);
    assert(!draw(ring_wave_record(20,2,1360,DISTANCE))&&!seen.draws&&!draw(plasma_record(PLASMA_RING_SLOT,GP_FX_PLASMA,1,80,0,0,DISTANCE,0))&&!seen.draws&&atlas.uploads==1);
    atlas.refuse=0;
}
/* The BEACON and the crate's lamp (23 December 2026; docs/WEAPON-EFFECTS.md),
 * as the engine draws them (GP_WEAPON_FX_TRACE=2), a frame every 7 ms. A
 * BEACON flies across the view for 1,750 ms and stands: its glow is at scale
 * 16 for 210 ms, then at a new one between 149 and 164 every 70 ms. From
 * 217 ms it leaves a puff every 70 ms: six steps in 595 ms from scale 32 to
 * 198, moving on at half its speed. (Standing they are at rest here; the
 * engine makes them more often there and lets them drift.) */
enum { BEACON_GLOW=260, BEACON_CRATE=262, BEACON_LAMP=263, BEACON_HAZE=264, BEACON_BIT=265, BEACON_PUFF=270, BEACON_FLIES=1750 };
typedef struct { uint32_t start;int variant,colour,z,slot;int ball,rest,trail,cards;unsigned long long light,rest_light; } flare;   /* ball: draws of its glow; rest: of the aftermath; trail: its puffs; cards: those of them that were drawn */
static int beacon_scale(int t){static const int scales[6]={150,164,155,149,161,158};return t<210?16:scales[(t-210)/70%6];}
static int beacon_x(int t){return -27000+31*(t<BEACON_FLIES?t:BEACON_FLIES);}
static uint64_t puffs_of(void){gp_weapon_fx_stats t;gp_weapon_fx_stats_read(&t);return t.kinds[GP_FX_BEACON_RING];}
/* The puffs alive t ms after its first frame, born by end: each is held, and nothing is drawn for it yet (own: at Low and above). */
static int beacon_trail(const flare *f,int t,int end,int own){
    int n=0;
    for(int born=217;born<=t&&born<=end;born+=70){
        const int age=t-born;if(age>595)continue;
        const int before=seen.draws,held=epp_shape(drop_record(BEACON_PUFF+n,GP_FX_BEACON_RING,6*f->colour+age*6/596,32+age*166/595,beacon_x(born)+(born<BEACON_FLIES?age*31/2:0),0,f->z));
        assert(held==own&&seen.draws==before);n++;
    }
    return n;
}
static void beacon_frame(flare *f,int t,int puffs){
    put32(0x509e90,f->start+(uint32_t)t);epp_begin();
    assert(epp_shape(drop_record(f->slot,GP_FX_MISSILE_GLOW,f->variant,beacon_scale(t),beacon_x(t),0,f->z)));
    f->ball=seen.draws;f->light=seen.light;f->trail=puffs?beacon_trail(f,t,t,1):0;
    const unsigned lamp=carded.draws;const int ring=rung.draws;const size_t shown=seen.triangles;epp_end();f->cards=(int)(carded.draws-lamp);f->rest=after.draws-f->cards;f->rest_light=after.light;
    assert(rung.draws==ring&&shown+4u*(size_t)f->cards<=90);   /* the whole flare but its line and its sparks */
    assert(!seen.weapon_glare&&!after.weapon_glare&&seen.material.blend==GP_BLEND_ONE_ONE&&!seen.material.depth_write);
}
/* A crate and the lamp it carries, as the engine draws them: the lamp inside the crate. */
static int crate_frame(uint32_t tick,int scale,int z,int variant){
    put32(0x509e90,tick);epp_begin();
    gp_weapon_fx_shape_begin(drop_record(BEACON_CRATE,GP_FX_CRATE,0,256,0,-3000,z));assert(!seen.held);
    const int held=epp_shape(drop_record(BEACON_LAMP,GP_FX_MISSILE_GLOW,variant,scale,950,-3000,z));
    gp_weapon_fx_shape_end();
    return held;   /* the frame is still open */
}
/* The cards' atlas (25 December 2026): up once, in a menu's frame; again with Gamma Correction only. */
enum { FIRE_SLOT=260, FIRE_VARIANT_FBMB=4 };
static void card_atlas_up(void){
    scene();gp_weapon_fx_configure(0);card_atlas.uploads=0;
    if(card_atlas.handle)gp_render_texture_release(card_atlas.handle);
    phase=GP_RENDER_FRONTEND;gp_weapon_fx_frame_begin(0);assert(!card_atlas.uploads);
    gp_weapon_fx_configure(1);gp_weapon_fx_frame_begin(0);
    if(getenv("CRATE_PRINT"))fprintf(stderr,"atlas %llx, ember %llx\n",(unsigned long long)card_atlas.bytes,(unsigned long long)card_atlas.ember);
    assert(card_atlas.uploads==1&&!card_atlas.in_play&&card_atlas.bytes==0xd3b65e0eaf93466u);
    assert(card_atlas.ember==0xa8301aa802d163edu);   /* the crate's place holds its designer's levels, byte for byte (small-ember.mips) */
    phase=GP_RENDER_GAME;for(int i=0;i<3;i++)gp_weapon_fx_frame_begin(1);
    assert(card_atlas.uploads==1);
    const int gone=card_atlas.released;guest[0x504fdf]=15;gp_weapon_fx_frame_begin(1);gp_weapon_fx_frame_begin(1);
    assert(card_atlas.uploads==2&&card_atlas.released==gone+1&&card_atlas.bytes!=0xd3b65e0eaf93466u);
    guest[0x504fdf]=10;gp_weapon_fx_frame_begin(1);assert(card_atlas.uploads==3&&card_atlas.bytes==0xd3b65e0eaf93466u);
}
/* A driver that refuses it: the engine draws its own lamp and puffs; the line and the sparks stay. */
static void cards_refused(void){
    scene();gp_weapon_fx_configure(1);
    if(card_atlas.handle)gp_render_texture_release(card_atlas.handle);
    card_atlas.refuse=1;card_atlas.uploads=0;drop_frame(3000000);
    const uint64_t made=particles(),lengths=ribbons();const unsigned before=carded.draws;
    for(int t=0;t<=1400;t+=7){
        put32(0x509e90,3002000u+(uint32_t)t);epp_begin();
        assert(!epp_shape(drop_record(BEACON_GLOW,GP_FX_MISSILE_GLOW,1,beacon_scale(t),beacon_x(t),0,60000))&&!epp_shape(drop_record(BEACON_PUFF,GP_FX_BEACON_RING,0,40,beacon_x(t),0,60000)));
        epp_end();
    }
    assert(card_atlas.uploads==1&&carded.draws==before&&particles()-made>=20&&ribbons()>lengths&&after.draws);
    /* A crate's release is the engine's too. */
    drop_frame(3006000);const unsigned embered=embers.draws;
    put32(0x509e90,3007000);epp_begin();gp_weapon_fx_shape_begin(drop_record(BEACON_CRATE,GP_FX_CRATE,0,256,0,-3000,60000));gp_weapon_fx_shape_end();
    assert(!epp_shape(drop_record(BEACON_HAZE,GP_FX_EXHAUST_HAZE,0,124,0,-3000,60000))&&!epp_shape(drop_record(BEACON_BIT,GP_FX_PARTICLE,0,56,70,-3000,60000)));epp_end();
    assert(embers.draws==embered);
    /* An explosion: the engine draws its sprite; what it starts and the light it casts stay. */
    gp_weapon_fx_configure(2);drop_frame(3010000);
    const uint32_t fire=record(FIRE_SLOT,GP_FX_FIREBALL,0,356,DISTANCE);
    const uint64_t thrown=particles();const unsigned cards=fired.draws;const int calls=cast.calls;
    put32(0x509e90,3010100);assert(!draw(fire)&&!seen.draws&&fired.draws==cards&&particles()==thrown+13&&after.draws);
    gp_weapon_fx_lights_apply();assert(cast.calls==calls+1&&cast.count);
    gp_weapon_fx_configure(1);
    /* A bomb's fires on the ground are the discs they were. */
    const uint32_t body=drop_record(DROP_BODY,GP_FX_DROPBOMB,0,256,0,0,40000),haze=drop_record(DROP_HAZE,GP_FX_IMPACT_HAZE,0,1100,0,DROP_GROUND,40000);
    drop_frame(3012000);const uint32_t blast=drop_fall(body,3012000,400,40000)+7;const unsigned burnt=burns.draws;
    drop_blast(haze,blast,31,40000);drop_frame(blast+1200);assert(burns.draws==burnt&&shapes.discs>=5*2+8);
    card_atlas.refuse=0;
}
/* ---- The explosions' fire (docs/WEAPON-EFFECTS.md) ---- */
static void fire_frame(uint32_t r,int variant,int frame){
    for(size_t i=0;i<sizeof gp_weapon_fx_sources/sizeof *gp_weapon_fx_sources;i++)
        if(gp_weapon_fx_sources[i].kind==GP_FX_FIREBALL&&gp_weapon_fx_sources[i].variant==variant&&gp_weapon_fx_sources[i].frame==frame){
            put32(r+PAYLOAD-RECORD-24,gp_weapon_fx_sources[i].size);put32(r+PAYLOAD-RECORD-12,gp_weapon_fx_sources[i].location);return;
        }
    assert(!"the frame is in the catalogue");
}
static void fires(void){
    scene();gp_weapon_fx_configure(0);gp_weapon_fx_configure(1);
    /* The sink itself, in half-sizes below the line where the card meets its surface: whole from .15 above it, and .5 of red, .25 of green and .125 of blue at .10
     * below, and gone from .35 on. The surface here lies under the line of sight, seen from .2 above it. */
    {
        const double centre[3]={0,-.2,10},surface[3]={0,-.2,10},normal[3]={0,1,0};fx_card_corner c[6];uint16_t index[6]={0,1,2,3,4,5};
        static const float ys[6]={.15f,-.0999f,-.3501f,-.4f,-.5f,-.6f};
        for(int i=0;i<6;i++)c[i]=(fx_card_corner){i&1?.5f:-.5f,ys[i],0,0,1.f,{255,255,255}};
        assert(fx_card_sink(centre,1.,.01,surface,normal,c,6,index,6)==3);
        assert(c[0].rgb[0]==255&&c[0].depth==1.f&&c[1].rgb[0]==128&&c[1].rgb[1]==64&&c[1].rgb[2]==32&&!c[2].rgb[0]&&!c[3].rgb[0]&&!c[5].rgb[0]);
        /* A corner below lies on the surface: a third of the way for one .3 below the eye where the surface is .2 below. */
        assert(fabsf(c[1].depth-(float)((.2/.2999*10.-.01)/10.))<1e-5f&&index[0]==0&&index[2]==2);
        fx_card_corner d=(fx_card_corner){0,-.5f,0,0,1.f,{255,255,255}};uint16_t alone[3]={0,0,0};const double behind[3]={0,.3,10};
        assert(fx_card_sink(centre,1.,.01,behind,normal,&d,1,alone,3)==3&&d.rgb[0]==255&&d.depth==1.f); /* an eye behind the surface */
    }
    /* Each frame sequence has its own type, over its whole life: a card of its type's pictures at the original's moment, as wide as its sprite and the room round
     * it, one draw, flat, turned one way from its first picture to its last; and at medium the type's glare, which cools. */
    static const uint8_t types[]={FIRE_KLAM1,FIRE_KLAM2,FIRE_KLAM3,FIRE_KLAM4,FIRE_FBMB,FIRE_EXPLA,FIRE_XO};
    static const short places[7]={23,39,55,71,87,0,13},spans[7]={16,16,16,16,16,13,10};static const float fills[7]={.9f,.9f,.9f,.9f,.9f,.8f,.8f},gains[7]={1.4f,1.4f,1.4f,1.4f,1.2f,1.4f,1.2f};
    uint32_t at=5000000;float turns[7];
    for(int level=1;level<=2;level++)for(int v=0;v<7;v++){
        gp_weapon_fx_configure(level);
        const uint32_t r=record(FIRE_SLOT,GP_FX_FIREBALL,v,356,DISTANCE);const int frames=source_of(GP_FX_FIREBALL,v)->frames;const fire_type *type=&fire_types[types[v]];
        assert(type->frames==(float)frames&&type->first==places[v]&&type->pictures==spans[v]&&type->fill==fills[v]&&type->gain==gains[v]);
        const float half=FOCAL*.5f*3323.f/fills[v]*356.f/256.f/DISTANCE*fov;
        drop_frame(at+=5000);float turn=0;int gone=0;
        for(int f=0;f<frames;f++)for(int part=0;part<2;part++){
            fire_frame(r,v,f);put32(0x509e90,at+100u+(uint32_t)(f*32+part*16));   /* (its pace before it has shown one: 32 ms) */
            const unsigned before=fired.draws;assert(draw(r));gp_weapon_fx_lights_apply();
            int a,b;float share,light;
            const float tau=(float)f+(part?.5f:0.f);
            if(!fire_pictures(type,tau,&a,&b,&share,&light)||light<1.f/255.f){assert(!seen.draws&&fired.draws==before);gone=1;continue;}
            assert(!gone&&seen.draws==1&&fired.draws==before+1&&fired.triangles&&fired.triangles<=256&&fired.shallow==fired.deep);
            assert(fired.a==(share<1.f?a:b)&&fired.b==(share>0&&share<1.f?b:-1)&&fabsf(fired.level-light)<.006f);
            if(share>0&&share<1.f)assert(fabsf(fired.part-share)<.006f);
            assert(fabsf(fired.half-half)<.003f*half&&fabsf(fired.x-960.f)<.05f&&fabsf(fired.y-540.f)<.05f);
            if(!f&&!part)turn=fired.turn;else assert(fabsf(fired.turn-turn)<.02f);
            if(level==1)assert(fired.bloom==1.f);
            else assert(fabsf(fired.bloom-fire_gain(type,tau,1.f))<1e-4f&&(f||fabsf(fired.bloom-gains[v])<1e-4f)&&(tau<type->cold||fired.bloom==1.f));
        }
        assert(gone==(v!=FIRE_VARIANT_FBMB));turns[v]=turn;
        /* GpKlm3's picture between two moments, by hand: its frame 3 at its start is 3 frames in, half way from the picture of 2.5 to that of 3.5. */
        if(v==2){fire_frame(r,v,3);drop_frame(at+=5000);put32(0x509e90,at+100);assert(draw(r)&&fired.a==55+3&&fired.b==55+4&&fabsf(fired.part-.5f)<.005f);}
    }
    int differ=0;for(int v=1;v<7;v++)differ+=fabsf(turns[v]-turns[v-1])>.05f;
    assert(differ>=5);
    /* Under two pixels wide nothing is drawn, and the original's sprite is held all the same. */
    gp_weapon_fx_configure(1);
    drop_frame(at+=5000);put32(0x509e90,at+100);assert(draw(record(FIRE_SLOT,GP_FX_FIREBALL,0,20,DISTANCE))&&seen.draws==1);
    drop_frame(at+=5000);put32(0x509e90,at+100);assert(draw(record(FIRE_SLOT,GP_FX_FIREBALL,0,4,DISTANCE*2))&&!seen.draws);
    /* The glare is shared by those that stand together: at once by their order, and evenly from the next picture on. One far off keeps its own. */
    gp_weapon_fx_configure(2);drop_frame(at+=5000);
    uint32_t group[5];
    for(int i=0;i<5;i++){group[i]=record(FIRE_SLOT+i,GP_FX_FIREBALL,0,356,DISTANCE);put32(group[i]+TRANSFORM-RECORD+0x16,(uint32_t)(i==4?60000:i*300));}
    for(int k=0;k<3;k++){
        static const float first[5]={1.4f,1.2f,1.1f,1.1f,1.4f};
        put32(0x509e90,at+100u+(uint32_t)k*7u);clear();gp_weapon_fx_frame_begin(1);
        for(int i=0;i<5;i++){gp_weapon_fx_shape_begin(group[i]);assert(seen.held);gp_weapon_fx_shape_end();assert(fabsf(fired.bloom-(k?i==4?1.4f:1.1f:first[i]))<1e-4f);}
        finish();gp_weapon_fx_lights_apply();
    }
    /* What it sinks into. A surface seen from above, 60 degrees from the line of sight, and a fire on it: its lower part is nearer than its upper one and
     * fades. A bomblet's is its burst's; a missile's its hit's, once the marks have found it (above); a blast's fires take the blast's. In the air it is flat. */
    gp_weapon_fx_configure(1);
    for(int k=0;k<3;k++){
        drop_frame(at+=10000);
        const uint32_t haze=record(FIRE_SLOT+6,k==1?GP_FX_BURST_HAZE:GP_FX_IMPACT_HAZE,0,k==1?200:1100,DISTANCE),t=haze+TRANSFORM-RECORD,fire=record(FIRE_SLOT,GP_FX_FIREBALL,0,356,DISTANCE);
        put16(t+8,8192);put16(t+10,14189);put16(t+14,14189);put16(t+16,-8192);
        uint32_t now=at+100;
        if(k==1){
            const uint32_t body=record(FIRE_SLOT+7,GP_FX_BOMBLET,0,128,DISTANCE);
            for(int i=6;i>0;i--){put32(0x509e90,now-(uint32_t)i*20u);put32(body+TRANSFORM-RECORD+0x16+4,(uint32_t)(i*300));(void)draw(body);}
        }
        put32(0x509e90,now);
        if(k){assert(draw(haze));if(k==2){put16(t+0x4a,1058);put32(0x509e90,now+=40);assert(draw(haze));}}
        put32(0x509e90,now+=20);assert(draw(fire)&&seen.draws==1);
        if(getenv("FIRE_PRINT"))fprintf(stderr,"on %s: depths %.7f to %.7f, light %llu, level %.3f\n",k?k==1?"a bomblet's surface":"a blast's":"nothing",fired.shallow,fired.deep,seen.light,fired.level);
        if(!k){assert(fired.shallow==fired.deep);continue;}
        assert(fired.shallow<fired.deep);
        /* The nearest corner is a low one, and a dim one. */
        int low=0;for(size_t i=1;i<fired.corners;i++)if(fired.v[i].depth<fired.v[low].depth)low=(int)i;
        assert(fired.v[low].y>540.f&&fired.v[low].rgba[0]<64);
        /* It keeps its surface when the haze is gone. */
        for(int f=1;f<=20;f++){fire_frame(fire,0,f);put32(0x509e90,now+(uint32_t)f*42u);assert(draw(fire)&&seen.draws==1);}
        assert(fired.shallow<fired.deep);
    }
    puts("fires: types, timing, size, glare, crowd and sink");
}
static void lamps(void){
    scene();engine_tick=900000;
    const int print=getenv("BEACON_PRINT")!=NULL,far=60000;const float screen=FOCAL*.5f*3323.f/256.f/(float)far*fov;   /* a sprite's half-width in pixels, by its scale */
    for(int v=0;v<18;v++)assert(source_of(GP_FX_BEACON_RING,v)->kind==GP_FX_BEACON_RING);
    for(int v=0;v<2;v++)assert(source_of(GP_FX_CRATE,v)->kind==GP_FX_CRATE);
    /* Original: nothing of it. The engine draws the 18 shapes of its puffs, beside their glow and without it. */
    gp_weapon_fx_configure(0);drop_frame(700000);
    const uint64_t none=particles(),followed=missiles(),no_puff=puffs_of();
    for(int v=0;v<18;v++)for(int with=0;with<2;with++){
        put32(0x509e90,700000u+7u*(uint32_t)(2*v+with+1));epp_begin();
        if(with)assert(!epp_shape(drop_record(BEACON_GLOW,GP_FX_MISSILE_GLOW,1,150,0,0,far)));
        assert(!epp_shape(drop_record(BEACON_PUFF,GP_FX_BEACON_RING,v,64+v,0,0,far)));epp_end();
        assert(!seen.draws&&!after.draws);
    }
    assert(!crate_frame(700514,210,far,1));epp_end();
    assert(!seen.draws&&!after.draws&&particles()==none&&missiles()==followed&&puffs_of()==no_puff);
    /* Low. Before it lights: the lamp alone, two cards, no line, no spark. It
     * lights once (ten sparks), and no rise of its scale starts it again. In
     * flight it is the two cards, with a third for 260 ms as it lights; a line;
     * and a spark every 70 ms. Its puffs are held and are a card each in the
     * aftermath: up to nine in flight, and where it stands those younger than
     * 210 ms, while the ones of its flight live out. */
    gp_weapon_fx_configure(1);
    const int calls=cast.calls;
    static int rest[5608];
    for(int turn=0;turn<2;turn++){
        /* Without its puffs, and with. */
        flare f={turn?730000u:710000u,1,0,far,BEACON_GLOW,0,0,0,0,0,0};
        drop_frame(f.start-1600);
        const uint64_t made=particles(),count=missiles(),lengths=ribbons(),shapes=puffs_of();
        int sparks=10,beats=0,beating=0,stood=0,most=0;uint64_t trail=0;float flying=0;const int ringed=rung.draws;uint32_t beat_at[4]={0};
        for(int t=0;t<=5600;t+=7){
            beacon_frame(&f,t,turn);
            if(!turn){rest[t]=f.rest;assert(!f.cards);}else if(t<2350)assert(f.rest==rest[t]);   /* later the last sparks go, each at its own time */
            if(t<BEACON_FLIES)assert(f.cards<=f.trail&&f.cards>=f.trail-1);   /* one's last picture is too dim to draw */
            else if(turn&&t>BEACON_FLIES+620)assert(f.cards>=1&&f.cards<=4);  /* one every 70 ms, gone at 135 to 210 */
            trail+=(uint64_t)f.trail;if(f.trail>most)most=f.trail;
            if(t<210){assert(f.ball==2&&!f.rest&&particles()==made&&ribbons()==lengths);continue;}
            if(t>210&&t<=BEACON_FLIES&&(t-210)%70<7)sparks++;
            if(t<=BEACON_FLIES)assert(particles()-made==(uint64_t)sparks);
            if(print&&(t<900||(t>1740&&t<2100)||(t>2750&&t<3800)))fprintf(stderr,"beacon %4d: %d draws, %u pieces, %d puffs, %d after, light %llu and %llu\n",t,f.ball,(unsigned)(particles()-made),f.trail,f.rest,f.light,f.rest_light);
            if(t==210)assert(f.ball==3);
            if(t>210&&t<BEACON_FLIES)assert((t<210+230?f.ball==3:t<210+260?f.ball>=2&&f.ball<=3:f.ball==2)&&ribbons()>lengths&&f.rest);   /* the pulse's last frames are too dim to draw */
            /* Standing, the lamp is nearer to the eye than it was in flight, and as large on the screen. */
            if(t==1701){flying=seen.deep[0];assert(seen.deep[1]==flying);}
            if(t==2751)assert(seen.deep[0]<flying);
            if(t==1701||t==2751){const card_seen *c=card_back((unsigned)f.cards);assert(c->bloom==.25f&&fabsf(c->half-screen*(float)beacon_scale(t))<.02f*c->half);}
            /* Standing: a pulse as it arrives; on each beat a pulse. */
            const int on=f.ball>=3;
            if(t>=BEACON_FLIES+7*2&&on&&!beating){if(!stood)stood=t;assert(beats<4&&f.ball==3);beat_at[beats++]=(uint32_t)t;}
            if(t>=BEACON_FLIES+7*2)beating=on;
        }
        if(print)fprintf(stderr,"beacon: at most %d puffs, stands at %d, pulses at %u %u %u %u\n",most,stood,beat_at[0],beat_at[1],beat_at[2],beat_at[3]);
        assert(puffs_of()-shapes==trail&&most==(turn?9:0));
        assert(missiles()==count+1&&particles()-made==(uint64_t)sparks);
        assert(stood-BEACON_FLIES>=14&&stood-BEACON_FLIES<=28&&beats==4);  /* it arrives, and beats every 1,008 ms */
        for(int i=1;i<4;i++)assert(beat_at[i]-beat_at[0]==1008u*(unsigned)i);
        assert(cast.calls==calls);
        assert(rung.draws==ringed);  /* no ring runs out with a beat */
        /* Removed: a glow that is gone 2,400 ms later. The engine draws its
         * puffs for up to 600 ms more; they are held to the end, and are gone
         * from the picture after 150 ms at most. */
        int gone=0;float had=1e9f;
        for(int t=5607;t<=6300;t+=7){
            put32(0x509e90,f.start+(uint32_t)t);epp_begin();
            const unsigned before=carded.draws;const int n=turn?beacon_trail(&f,t,5600,1):0;epp_end();
            const int puffs=(int)(carded.draws-before);   /* how dim a last frame is still drawn goes by their level */
            assert(after.draws==1+puffs&&puffs<=n&&(t<5607+150||!puffs)&&(!turn||t>=5537+105||puffs));   /* the last was made at 5,537 and is bright for 105 ms at least */
            if(puffs){float level=0;for(int k=0;k<puffs;k++)if(card_back((unsigned)k)->level>level)level=card_back((unsigned)k)->level;if(t==5607)had=level;if(t>=5607+100)assert(level<had*.4f);gone=t;}
        }
        assert(particles()-made==(uint64_t)sparks+1&&(!turn||(gone>=5537+98&&gone<5607+150)));
        drop_frame(f.start+6307);assert(after.draws==1&&after.light);
        drop_frame(f.start+5607+1400);assert(after.draws==1);drop_frame(f.start+5607+2407);assert(!after.draws);
    }
    /* A puff's picture goes by its size, its light by its colour: the first alone until half a step, then two with the
     * share of the way between them, the last fading to black at six; .80 green, 1 blue, .76 red, less in its dips, which
     * take .62 at most and .15 in the mean. */
    {
        static const float at[8]={.5f,1.f,1.5f,2.f,2.5f,3.5f,4.5f,5.5f},fly[3]={.80f,1.f,.76f};static const int sets[3]={GP_FX_CARD_BEACON_PUFF_GREEN,GP_FX_CARD_BEACON_PUFF_BLUE,GP_FX_CARD_BEACON_PUFF_RED};
        double sum=0,low=1,high=0;unsigned variants=0,mirrors=0,count=0;
        for(int colour=0;colour<3;colour++)for(int scale=32;scale<=198;scale++){
            drop_frame(1000000u+(uint32_t)(colour*400+scale)*1000u);   /* no other puff is near in time: each is a new one */
            put32(0x509e90,1000000u+(uint32_t)(colour*400+scale)*1000u+500u);epp_begin();
            assert(epp_shape(drop_record(BEACON_PUFF,GP_FX_BEACON_RING,6*colour+(scale-32)*6/167,scale,600,0,far)));
            const unsigned before=carded.draws;epp_end();
            const float tau=(float)(scale-32)/27.7f;
            if(carded.draws==before){assert(tau>5.9f);continue;}
            const card_seen *c=card_back(0);int k=0;while(k<7&&tau>=at[k+1])k++;
            const float t=k==7||tau<at[k]?0:(tau-at[k])/(at[k+1]-at[k]),left=k==7?(6.f-tau)*2.f:1.f,level=c->level/fly[colour]/left;
            assert(carded.draws==before+1&&c->place==sets[colour]&&c->picture%8==k&&c->bloom==0&&fabsf(c->half-screen*(float)scale/.85f)<.02f*c->half);
            if(t*c->level>.01f&&(1.f-t)*c->level>.01f)assert(c->next==c->picture+1&&fabsf(c->part-t)<.01f+.004f/c->level);
            if(left<1.f)continue;
            assert(level<=1.005f&&level>=.375f);
            sum+=level;count++;if(level<low)low=level;if(level>high)high=level;
            variants|=1u<<(c->picture/8);mirrors|=1u<<c->mirror;
        }
        if(print)fprintf(stderr,"a puff: %.3f in the mean of %u, %.3f to %.3f\n",sum/count,count,low,high);
        assert(variants==15u&&mirrors==3u&&fabs(sum/count-.85)<.03&&high>.97&&low<.6);
    }
    /* A puff keeps its own picture, side and way of turning from frame to frame, though the engine never says which is
     * which: in flight one every 70 ms, standing one every 40 ms that drifts off; and a picture's frame begins twice. */
    for(int stands=0;stands<2;stands++){
        const uint32_t start=2000000u+20000u*(uint32_t)stands;const int gap=stands?40:70;
        struct { int variant,mirror;float turn,rate; } own[64];memset(own,0xff,sizeof own);unsigned twist=0,kinds=0;
        drop_frame(start-1600);
        for(int t=0;t<=1400;t+=t%49?7:14){
            put32(0x509e90,start+(uint32_t)t);epp_picture();
            int n=0,born[24];
            for(int b=0;b<=t;b+=gap){
                const int age=t-b;if(age>=595)continue;
                assert(epp_shape(drop_record(BEACON_PUFF+n,GP_FX_BEACON_RING,age*6/596,32+(int)((float)age*.279f),stands?age*3+(b*37)%140:31*b+age*31/2,stands?age*2:0,far)));born[n++]=b;
            }
            const unsigned before=carded.draws;epp_end();
            const int drawn=(int)(carded.draws-before);assert(drawn<=n&&drawn>=n-1);
            for(int i=0;i<drawn;i++){   /* the oldest, which is the first, may be too dim */
                const card_seen *c=card_back((unsigned)(drawn-1-i));const int id=born[n-drawn+i]/gap,age=t-born[n-drawn+i];
                if(own[id].variant>=0&&age>14){
                    const float turned=ring_turned(own[id].turn,c->turn);
                    assert(c->picture/8==own[id].variant&&c->mirror==own[id].mirror&&fabsf(turned)<=5.25f*.026f);
                    if(fabsf(turned)>.005f)twist|=turned>0?1u:2u;
                }
                own[id].variant=c->picture/8;own[id].mirror=c->mirror;own[id].turn=c->turn;kinds|=1u<<c->picture/8;
            }
        }
        assert(twist==3u&&kinds==15u);
    }
    /* What a standing BEACON gives off is bright until 105 to 180 ms and gone 30 ms later. Near the camera a puff keeps
     * .4 of its light and the lamp .55; the pulses go. */
    {
        drop_frame(2098000);
        for(int t=0;t<=1700;t+=7){
            put32(0x509e90,2100000u+(uint32_t)t);epp_begin();assert(epp_shape(drop_record(BEACON_GLOW,GP_FX_MISSILE_GLOW,1,beacon_scale(t),0,0,far)));
            int n=0,ages[24];for(int b=300;b<=t;b+=40)if(t-b<595){ages[n]=t-b;assert(epp_shape(drop_record(BEACON_PUFF+n,GP_FX_BEACON_RING,(t-b)*6/596,32+(int)((float)(t-b)*.279f),(t-b)*4,0,far)));n++;}
            const unsigned before=carded.draws;epp_end();const int drawn=(int)(carded.draws-before);
            if(t<900)continue;
            int young=0,all=0;for(int i=0;i<n;i++){young+=ages[i]<101;all+=ages[i]<214;}
            assert(n>=14&&drawn>=young&&drawn<=all&&drawn<=8);
            for(int i=0;i<drawn;i++){const float level=card_back((unsigned)i)->level;assert(level<=.93f*1.005f&&(i>=young||level>=.93f*.375f));}
        }
        float level[2][2]={{0,0},{0,0}};
        for(int near=0;near<2;near++)for(int i=0;i<60;i++){
            const int z=near?1500:far;put32(0x509e90,2200000u+(uint32_t)near*100000u+(uint32_t)i*1007u);epp_begin();const int ring=rung.draws;const unsigned had=carded.draws;
            assert(epp_shape(drop_record(BEACON_GLOW+1,GP_FX_MISSILE_GLOW,1,150,0,0,z))==1);
            if(carded.draws>=had+2){level[near][0]+=carded.last[had%CARDS_KEPT].level;}
            assert(epp_shape(drop_record(BEACON_PUFF,GP_FX_BEACON_RING,1,64,0,0,z)));epp_end();
            level[near][1]+=card_back(0)->level;assert(rung.draws==ring);
        }
        if(print)fprintf(stderr,"near: the lamp %.3f, a puff %.3f of its light\n",level[1][0]/(level[0][0]+1e-9f),level[1][1]/level[0][1]);
        assert(fabsf(level[1][1]/level[0][1]-.4f)<.06f);
    }
    /* No other smoke is taken for a puff: beside a lit BEACON every other shape
     * is what it is without one, and one the catalogue does not hold is left to
     * the engine. */
    {
        static const struct { int kind,scale; } smoke[]={{GP_FX_EXHAUST_HAZE,124},{GP_FX_IMPACT_HAZE,164},{GP_FX_BURST_HAZE,200},{GP_FX_PARTICLE,40},{GP_FX_PLASMA,64},{GP_FX_GLOW,100},{GP_FX_FLASH,200},{GP_FX_FIREBALL,356}};
        for(unsigned i=0;i<sizeof smoke/sizeof *smoke;i++){
            int held[2],drew[2];unsigned long long light[2];const uint64_t shapes=puffs_of();
            for(int with=0;with<2;with++){
                gp_weapon_fx_configure(1);const uint32_t at=900000u+6000u*i+3000u*(uint32_t)with;drop_frame(at-1600);
                for(int t=0;t<=280;t+=7){
                    put32(0x509e90,at+(uint32_t)t);epp_begin();
                    if(with)assert(epp_shape(drop_record(BEACON_GLOW,GP_FX_MISSILE_GLOW,1,beacon_scale(t),0,0,far)));
                    if(t<280){epp_end();continue;}
                    const int before=seen.draws;const unsigned long long had=seen.light;
                    held[with]=epp_shape(drop_record(BEACON_HAZE,smoke[i].kind,0,smoke[i].scale,600,0,far));drew[with]=seen.draws-before;light[with]=seen.light-had;
                    if(with){
                        const uint32_t r=drop_record(BEACON_PUFF,GP_FX_BEACON_RING,0,64,0,0,far);uint32_t payload;memcpy(&payload,guest+r+0x14,4);
                        put32(payload-12,source_of(GP_FX_BEACON_RING,0)->location+1u);const int draws=seen.draws;assert(!epp_shape(r)&&seen.draws==draws);
                        put32(payload-12,source_of(GP_FX_BEACON_RING,0)->location);
                    }
                    epp_end();
                }
            }
            if(print)fprintf(stderr,"kind %d beside a BEACON: held %d %d, draws %d %d, light %llu %llu\n",smoke[i].kind,held[0],held[1],drew[0],drew[1],light[0],light[1]);
            assert(held[0]==held[1]&&drew[0]==drew[1]&&puffs_of()==shapes);
        }
        gp_weapon_fx_configure(1);
    }
    /* Out of the view and back it is the same one: it does not light again. */
    {
        flare f={750000,1,0,far,BEACON_GLOW,0,0,0,0,0,0};drop_frame(f.start-1600);
        for(int t=0;t<=700;t+=7)beacon_frame(&f,t,0);
        const uint64_t made=particles(),count=missiles();
        put16(0x53dea4+16,-16384);put16(0x53dea4,-(int)(16384*fov));   /* the camera turns round */
        for(int t=707;t<=1000;t+=7)drop_frame(f.start+(uint32_t)t);
        put16(0x53dea4+16,16384);put16(0x53dea4,(int)(16384*fov));
        beacon_frame(&f,1050,0);assert(missiles()==count&&particles()-made<=1&&f.ball==2&&card_back(0)->place==GP_FX_CARD_BEACON_HEART_GREEN);
    }
    /* A glow at scale 16 that does not light within 400 ms is any glow: a halo from then on. One that shrinks through 16 always was. */
    drop_frame(760000);
    const uint32_t lone=drop_record(BEACON_GLOW+1,GP_FX_MISSILE_GLOW,2,16,0,0,far);
    for(int t=0;t<=500;t+=7){put32(0x509e90,760100u+(uint32_t)t);const unsigned before=carded.draws;assert(draw(lone)&&seen.draws==2&&carded.draws-before==(t<=400?2u:0u));}
    drop_frame(765000);
    for(int s=30;s>4;s--){put16(lone+0x200+0x4a,s);put32(0x509e90,765100u+7u*(uint32_t)(30-s));assert(draw(lone)&&seen.draws==2);}
    /* Medium: no light before it lights, 1.3 in flight 120 ms later, 2.4 on a beat and 1.0 before the next, of its colour and 16,000 units; gone 300 ms after it. */
    gp_weapon_fx_configure(2);
    for(int v=0;v<3;v++){
        flare f={770000u+10000u*(uint32_t)v,v,v==1?0:v==2?1:2,far,BEACON_GLOW,0,0,0,0,0,0};
        drop_frame(f.start-1600);
        const int before=cast.calls;float fly=0,high=0,low=1e9f;
        for(int t=0;t<=3800;t+=7){
            beacon_frame(&f,t,0);
            if(t<=210){assert(cast.calls==before);continue;}
            if(t<336)continue;
            assert(cast.count==1&&fabsf(cast.lights[0].radius-16000.f)<1.f);
            const float *c=cast.lights[0].rgb,level=c[0]>c[1]?(c[0]>c[2]?c[0]:c[2]):(c[1]>c[2]?c[1]:c[2]);
            assert(v==0?c[0]>c[1]&&c[1]>c[2]:v==1?c[1]>c[0]&&c[0]>c[2]:c[2]>c[0]&&c[2]>c[1]);
            if(t==1001)fly=level;
            if(t>BEACON_FLIES+500){if(level>high)high=level;if(level<low)low=level;}
        }
        if(print)fprintf(stderr,"medium %d: %.3f in flight, %.3f on a beat, %.3f between\n",v,fly,high,low);
        assert(fabsf(high/fly-2.4f/1.3f)<.03f&&fabsf(low/fly-1.f/1.3f)<.03f);
        drop_frame(f.start+3807);int lit=cast.calls;
        drop_frame(f.start+3957);assert(cast.calls==lit+1);
        drop_frame(f.start+4114);assert(cast.calls==lit+1);
    }
    /* Close to the camera: the lamp alone. */
    gp_weapon_fx_configure(1);
    {
        flare f={880000,1,0,5000,BEACON_GLOW,0,0,0,0,0,0};drop_frame(f.start-1600);
        for(int t=0;t<=224;t+=7){
            put32(0x509e90,f.start+(uint32_t)t);epp_begin();
            assert(epp_shape(drop_record(BEACON_GLOW,GP_FX_MISSILE_GLOW,1,beacon_scale(t),0,0,5000))&&seen.draws==2);epp_end();
        }
    }
    /* The crate's lamp: no engine, whatever its scale. A ball, and a halo for
     * as much of the blink as there is, each at one depth, which is the lamp's
     * for both. From the fourth frame in which the crate has stood, a pool on
     * the ground; falling, none. No light at low. */
    drop_frame(820000);
    const uint64_t engines_before=engine_count();const int low_calls=cast.calls;
    for(int s=7;s<=210;s+=7){
        assert(crate_frame(820100+(uint32_t)s,s,far,1)&&seen.draws==(s==7?1:2));
        for(int k=0;k<seen.draws;k++)assert(seen.shallow[k]==seen.deep[k]&&seen.shallow[k]==seen.shallow[0]);
        epp_end();
        assert(after.draws==(s>=28)&&!seen.engine_glare&&!seen.weapon_glare);
    }
    for(int t=0;t<70;t+=7){
        put32(0x509e90,823000u+(uint32_t)t);epp_begin();
        gp_weapon_fx_shape_begin(drop_record(BEACON_CRATE,GP_FX_CRATE,0,256,0,3000-16*t,far));
        assert(epp_shape(drop_record(BEACON_LAMP,GP_FX_MISSILE_GLOW,1,210,950,3000-16*t,far))&&seen.draws==2&&seen.shallow[1]==seen.deep[1]);gp_weapon_fx_shape_end();epp_end();
        assert(!after.draws);
    }
    /* Right at the camera the engine draws its own. */
    assert(!crate_frame(825000,210,1000,1)&&!seen.draws);epp_end();
    assert(engine_count()==engines_before&&cast.calls==low_calls);
    /* A craft's engine after it is a jet as ever. */
    epp_begin();gp_weapon_fx_shape_begin(0);
    assert(epp_shape(engine_record(0,GP_FX_ENGINE,0,256,10158,engine_at(.028f,256),1)));gp_weapon_fx_shape_end();epp_end();
    assert(engine_count()==engines_before+1);
    /* The haze it is released in is a ragged knot of fire, as wide as the original's quad, its picture new every 40 ms and turned one way; each bit is a star with
     * its tail lying back along its way. Without a crate they are what they were. */
    for(int with=1;with>=0;with--){
        const uint32_t at=with?830000:840000;int changed=0,flicked=0;ember_seen first={0},star[4];memset(star,0,sizeof star);
        drop_frame(at-1600);
        for(int t=0;t<175;t+=7){          /* the haze is there for 119 ms, a bit for longer than its tail takes to move out */
            if(with)assert(crate_frame(at+(uint32_t)t,7,far,1));else{put32(0x509e90,at+(uint32_t)t);epp_begin();}
            const int before=seen.draws;const unsigned cards=embers.draws;
            if(t<119)assert(epp_shape(drop_record(BEACON_HAZE,GP_FX_EXHAUST_HAZE,0,124-t,0,-3000,far)));
            if(with&&t<119){
                assert(embers.draws==cards+1&&seen.draws==before+1);const ember_seen knot=*ember_back(0);
                assert(!knot.star&&knot.picture<3&&knot.bloom==.25f&&fabsf(knot.half-screen*(float)(124-t))<.01f*knot.half);
                if(!t)first=knot;
                assert(fabsf(knot.way-first.way)<.01f&&(t/40!=0||knot.picture==first.picture));changed+=knot.picture!=first.picture;
            }
            for(int i=0;i<4;i++){
                static const float ways[4]={2.6779450f,2.0344439f,1.1071487f,.4636476f}; /* of (-200, 100), (-100, 200), (100, 200) and (200, 100) */
                static const int16_t thrown[4][2]={{-20,10},{-10,20},{10,20},{20,10}};
                assert(epp_shape(drop_record(BEACON_BIT+i,GP_FX_PARTICLE,0,56-t/20,thrown[i][0]*(t+7),-3000+thrown[i][1]*(t+7),far)));
                if(!with)continue;
                const ember_seen q=*ember_back(0);
                if(getenv("CRATE_PRINT"))fprintf(stderr,"bit %d at %d: way %.4f of %.4f, half %.2f of %.2f, back %.2f, picture %d\n",i,t,q.way,ways[i],q.half,1.54f*screen*(float)(56-t/20),q.back,q.picture);
                assert(q.star&&q.bloom==1.f&&q.depth>0&&fabsf(q.way-ways[i])<.03f&&fabsf(q.half-1.54f*screen*(float)(56-t/20))<.01f*q.half);
                /* It reaches 1.7325 ahead and 4.4275 back, against 1.54; its tail is cut and moves out to that in 150 ms. */
                assert(fabsf(q.ahead-1.125f*q.half)<.02f*q.half&&fabsf(q.back-(1.125f+1.75f*(t<150?(float)t/150.f:1.f))*q.half)<.02f*q.half);
                if(t)flicked+=q.picture!=star[i].picture;
                star[i]=q;
            }
            assert(with?embers.draws==cards+(t<119?5u:4u):embers.draws==cards&&seen.draws>before);epp_end();
        }
        if(with)assert(changed&&flicked&&flicked<=12);
    }
    /* Another's haze beside a crate that has been there for some frames is another's. */
    drop_frame(849000);
    for(int t=0;t<35;t+=7){assert(crate_frame(850000u+(uint32_t)t,7,far,1));epp_end();}
    assert(crate_frame(850035,7,far,1)&&epp_shape(drop_record(BEACON_HAZE,GP_FX_EXHAUST_HAZE,0,124,0,-3000,far)));epp_end();
    /* Medium: a light of 20,000 units above it, by the blink, and none in its dark part. */
    gp_weapon_fx_configure(2);drop_frame(860000);
    const int dark=cast.calls;
    assert(crate_frame(860100,7,far,1));epp_end();assert(crate_frame(860107,30,far,1));epp_end();assert(cast.calls==dark);
    assert(crate_frame(860114,109,far,1));epp_end();assert(cast.calls==dark+1&&cast.count==1);
    const float half=cast.lights[0].rgb[1];
    assert(crate_frame(860121,210,far,1));epp_end();assert(cast.count==1&&fabsf(cast.lights[0].radius-20000.f)<1.f);
    if(print)fprintf(stderr,"crate: %.3f of its light at half the blink\n",half/cast.lights[0].rgb[1]);
    assert(fabsf(half/cast.lights[0].rgb[1]-102.f/203.f)<.03f&&cast.lights[0].rgb[1]>cast.lights[0].rgb[0]);
    /* Back to Original with a BEACON in the air: nothing. */
    {
        flare f={870000,1,0,far,BEACON_GLOW,0,0,0,0,0,0};drop_frame(f.start-1600);
        for(int t=0;t<=700;t+=7)beacon_frame(&f,t,1);
        gp_weapon_fx_configure(0);drop_frame(f.start+707);assert(!after.draws);
        put32(0x509e90,f.start+714);epp_begin();assert(!epp_shape(drop_record(BEACON_GLOW,GP_FX_MISSILE_GLOW,1,150,0,0,far)));epp_end();assert(!seen.draws);
    }
}
/* ---- A missile's hit close to the camera (docs/WEAPON-EFFECTS.md#close-hit) ----
 * A flown missile ends at z; then its dome, a fireball and a shock ring are
 * drawn there, or a flash. The same shapes with no missile before them are
 * what the rules are measured against: a hit nobody's missile made takes
 * none of them. */
enum { NEAR_DOME=90, NEAR_FIRE=91, NEAR_RING=92, NEAR_FLASH=93, NEAR_FLAME=94, NEAR_PUFF=95 };
static uint32_t near_shape(int slot,int kind,int variant,int scale,int z,int facing){
    const uint32_t r=record(slot,kind,variant,scale,z);
    if(facing)put16(TRANSFORM+slot*STEP+16,-16384);
    return r;
}
static void near_fly_as(uint32_t at,int z,int variant,int parent,int scale){
    const uint32_t flame=record(NEAR_FLAME,GP_FX_MISSILE_GLOW,variant,scale,z);
    put32(MODEL+NEAR_FLAME*STEP+0x0c,PARENT);put32(PARENT+0x28,0x50def0+4*(uint32_t)parent);
    for(int t=-700;t<0;t+=20){put32(TRANSFORM+NEAR_FLAME*STEP+0x16+4,(uint32_t)(t*5));put32(0x509e90,at+(uint32_t)t);assert(draw_part(flame));}
}
static void near_fly(uint32_t at,int z,int variant,int parent){near_fly_as(at,z,variant,parent,132);}
/* The light of each layer of one shape at one time after it appeared, and the cast light's strength. */
typedef struct { double each[8];float cast,emission;double all; } near_light;
static near_light near_draw(uint32_t r,uint32_t tick){
    near_light l;memset(&l,0,sizeof l);
    const int calls=cast.calls;
    put32(0x509e90,tick);assert(draw(r));gp_weapon_fx_lights_apply();
    for(int i=0;i<8;i++){l.each[i]=(double)seen.each[i];l.all+=l.each[i];}
    l.emission=seen.emission;
    if(cast.calls>calls)for(unsigned k=0;k<3;k++)l.cast+=cast.lights[0].rgb[k];
    return l;
}
static int about(double a,double b,double share){return a>b*(1-share)&&a<b*(1+share);}
/* Dome at `at`, then the shape after wait ms. missile: a missile flew there first. */
static near_light near_hit(uint32_t at,int z,int missile,int kind,int variant,int scale,int wait,int age,near_light *dome){
    put32(0x509e90,at-2500);clear();gp_weapon_fx_frame_begin(1);finish();gp_weapon_fx_lights_apply();
    if(missile)near_fly(at,z,0,7214);
    const uint32_t haze=near_shape(NEAR_DOME,GP_FX_IMPACT_HAZE,0,missile?1100:1000,z,1);
    near_light d={0};
    if(missile)d=near_draw(haze,at);
    if(dome)*dome=d;
    const uint32_t r=near_shape(kind==GP_FX_FIREBALL?NEAR_FIRE:kind==GP_FX_SHOCK?NEAR_RING:NEAR_FLASH,kind,variant,scale,z,0);
    near_light first=near_draw(r,at+(uint32_t)wait);
    return age?near_draw(r,at+(uint32_t)(wait+age)):first;
}
/* The surface under the dome drawn at `at` (its pace tells it for a missile's 40 ms later), found at that depth, facing the eye. */
static void near_ground_at(uint32_t at,int z,int wall){
    extern uint32_t stub_marks_seed;extern unsigned stub_marks_kind;
    const double ground[3]={0,0,wall};
    (void)near_shape(NEAR_DOME,GP_FX_IMPACT_HAZE,0,1030,z,1);stub_marks_kind=0;(void)near_draw(RECORD+NEAR_DOME*STEP,at+56);
    assert(stub_marks_kind==GP_MARK_MISSILE);gp_weapon_fx_hit_surface(stub_marks_seed,GP_MARK_MISSILE,1,ground);
}
static void near_ground(uint32_t at,int z){near_ground_at(at,z,z);}
static void near_glows(uint32_t tick){put32(0x509e90,tick);clear();gp_weapon_fx_frame_begin(1);finish();}
static void close_hits(void){
    static const int full=15000,half=26180; /* the dome's first half-size is 12,773: q 1.17 and 2.05, a weight of 1 and of .5 */
    uint32_t at=2000000;
    for(int level=1;level<=2;level++)for(int middle=0;middle<2;middle++){
        const int z=middle?half:full;const double w=middle?.5:1.;
        gp_weapon_fx_configure(0);gp_weapon_fx_configure(level);
        #define LEFT(keep) (1.-(1.-(keep))*w)
        /* The explosion: its fire is any other's card, its light keeps .37, and its glare half of what the card has over the usual, in steps of a tenth. */
        near_light plain=near_hit(at+=10000,z,0,GP_FX_FIREBALL,3,456,42,0,NULL);const float wide=fired.half;
        near_light hit=near_hit(at+=10000,z,1,GP_FX_FIREBALL,3,456,42,0,NULL);
        assert(plain.all>0&&seen.draws==1&&hit.all==plain.all&&fabsf(fired.half-wide)<.01f*wide);
        if(level==2)assert(plain.cast>0&&about(hit.cast,plain.cast*LEFT(.37),.02)&&fabsf(plain.emission-1.4f)<1e-4f&&fabsf(hit.emission-(middle?1.3f:1.2f))<1e-4f);
        else assert(plain.emission==1.f&&hit.emission==1.f);
        /* The flash: ball .75, rays .35, burst and star .20. */
        plain=near_hit(at+=10000,z,0,GP_FX_FLASH,0,768,0,0,NULL);hit=near_hit(at+=10000,z,1,GP_FX_FLASH,0,768,0,0,NULL);
        static const double flash[4]={.75,.35,.2,.2};
        for(int i=0;i<4;i++)if(plain.each[i]>2000)assert(about(hit.each[i],plain.each[i]*LEFT(flash[i]),.08));
        if(level==2)assert(about(hit.cast,plain.cast*LEFT(.37),.02));
        /* The shockwave has no rule for a hit close to the camera: a missile's is any other's, one flat soft sheet of 64 triangles. */
        plain=near_hit(at+=10000,z,0,GP_FX_SHOCK,0,400,300,42,NULL);assert(seen.draws==1&&rung.triangles==64);
        hit=near_hit(at+=10000,z,1,GP_FX_SHOCK,0,400,300,42,NULL);
        assert(seen.draws==1&&rung.triangles==64&&hit.all==plain.all&&hit.emission==1.f&&seen.deep[0]-seen.shallow[0]<1e-6f);
        #undef LEFT
        /* The dome: .85. Its reference is one whose maker is not known yet: no missile was near. It is known for a missile's by its pace 40 ms later. */
        near_light dome,unknown,known;
        near_hit(at+=10000,z,1,GP_FX_FIREBALL,3,456,42,0,&dome);
        put32(0x509e90,(at+=10000)-2500);clear();gp_weapon_fx_frame_begin(1);finish();
        const uint32_t haze=near_shape(NEAR_DOME,GP_FX_IMPACT_HAZE,0,1100,z,1);
        unknown=near_draw(haze,at);put16(TRANSFORM+NEAR_DOME*STEP+0x4a,1045);known=near_draw(haze,at+40);
        put32(0x509e90,(at+=10000)-2500);clear();gp_weapon_fx_frame_begin(1);finish();near_fly(at,z,0,7214);
        (void)near_draw(near_shape(NEAR_DOME,GP_FX_IMPACT_HAZE,0,1100,z,1),at);put16(TRANSFORM+NEAR_DOME*STEP+0x4a,1045);
        const near_light flown=near_draw(haze,at+40);
        assert(flown.each[0]>0&&about(known.each[0],flown.each[0],.002)); /* from then on the two are one */
        assert(about(dome.each[0],unknown.each[0]*(1-.15*w),.02));
    }
    /* From q 2.6 on nothing is changed: a hit 33,300 units off has the light of one that no missile made. */
    for(int k=0;k<3;k++){
        static const int kinds[3]={GP_FX_FIREBALL,GP_FX_FLASH,GP_FX_SHOCK},variants[3]={3,0,0},scales[3]={456,768,400};
        near_light plain=near_hit(at+=10000,33300,0,kinds[k],variants[k],scales[k],k==1?0:200,0,NULL);const int draws=seen.draws;
        near_light hit=near_hit(at+=10000,33300,1,kinds[k],variants[k],scales[k],k==1?0:200,0,NULL);
        assert(seen.draws==draws&&about(hit.all,plain.all,.03)&&(float)hit.cast==(float)plain.cast&&hit.emission==plain.emission);
    }
    /* The two afterglows: the explosion's on the surface, and one 448 ms later that a puff leaves 4,400 units out from it. With the surface known both lie on it, at
     * one place, and neither is wider than .20 of the screen's height either way of its middle. Without a surface the first is not drawn, and the second faces the
     * eye, as wide on the screen, and stands nearer. They live 1.35 times 1,900 ms. */
    gp_weapon_fx_configure(0);gp_weapon_fx_configure(1);
    extern int stub_marks_taking;extern uint32_t stub_marks_seed;extern unsigned stub_marks_kind;
    for(int surface=0;surface<2;surface++){
        stub_marks_taking=surface;
        near_hit(at+=10000,8000,1,GP_FX_FIREBALL,3,456,42,0,NULL);
        if(surface)near_ground(at,8000);
        near_glows(at+42+200);assert(shapes.discs==(surface?1u:0u)); /* (the first, before the second starts) */
        (void)near_draw(near_shape(NEAR_PUFF,GP_FX_FIREBALL,0,456,3600,0),at+42+448);
        near_glows(at+42+950);
        if(getenv("CLOSE_PRINT"))for(unsigned i=0;i<shapes.discs;i++)fprintf(stderr,"afterglow surface %d: at %.2f %.2f half %.1f px of 1080, red %u, %u sides\n",surface,shapes.disc[i].x,shapes.disc[i].y,shapes.disc[i].half,shapes.disc[i].red,shapes.disc[i].sides);
        assert(shapes.discs==(surface?2u:1u));
        for(unsigned i=0;i<shapes.discs;i++)assert(shapes.disc[i].half>1080*.185f&&shapes.disc[i].half<1080*.202f&&shapes.disc[i].red&&shapes.disc[i].sides==(surface?16u:14u));
        if(surface)assert(fabsf(shapes.disc[0].half-shapes.disc[1].half)<1.f&&fabsf(shapes.disc[0].x-shapes.disc[1].x)<.5f&&fabsf(shapes.disc[0].y-shapes.disc[1].y)<.5f);
        for(uint32_t t=950;t<448+1900+300;t+=100)near_glows(at+42+t); /* (a clock that jumps clears everything) */
        near_glows(at+42+448+1900+300);assert(shapes.discs==1);
        near_glows(at+42+448+1900*1.35+20);assert(!shapes.discs);
    }
    /* Its fire sinks into its surface once that is found (fx_card.h): behind the card by more than the sink reaches it changes nothing, in front of it nothing of
     * the card is left, and through its middle every corner keeps the same share, for a surface that faces the eye. The card stays where it was on the screen. */
    for(int middle=0;middle<2;middle++){
        const int z=middle?half:full;double light[4];float wide=0;
        for(int k=0;k<4;k++){
            stub_marks_taking=k>0;
            near_hit(at+=10000,z,1,GP_FX_FIREBALL,3,456,42,0,NULL);
            if(k)near_ground_at(at,z,k==1?z+9000:k==2?z-9000:z);
            light[k]=near_draw(RECORD+NEAR_FIRE*STEP,at+70).each[0];
            if(k==2){assert(!seen.draws);continue;}
            assert(seen.draws==1&&fired.shallow<=fired.deep);
            if(!k)wide=fired.half;else assert(fabsf(fired.half-wide)<.01f*wide);
            if(getenv("CLOSE_PRINT"))fprintf(stderr,"sink %d %d: light %.0f, level %.3f, half %.1f px, %u triangles\n",middle,k,light[k],fired.level,fired.half,fired.triangles);
        }
        assert(light[0]>0&&light[1]==light[0]&&!light[2]&&light[3]>light[0]*.4&&light[3]<light[0]*.8);
    }
    stub_marks_taking=0;
    /* A hit with no dome (in the air, on a craft) is measured by the IR missile's: a flash of scale 768 is changed at q 1.17 and 2.05 of 12,800 units, and not at all from 33,280 on. */
    for(int k=0;k<3;k++){
        static const int places[3]={15000,26240,33300};static const double weights[3]={1,.5,0};double ball[2];
        for(int missile=0;missile<2;missile++){
            put32(0x509e90,(at+=10000)-2500);clear();gp_weapon_fx_frame_begin(1);finish();
            if(missile)near_fly(at,places[k],0,7214);
            const uint32_t flash=near_shape(NEAR_FLASH,GP_FX_FLASH,0,768,places[k],0);
            (void)near_draw(flash,at);ball[missile]=near_draw(flash,at+14).each[0];
        }
        assert(ball[0]>0&&about(ball[1],ball[0]*(1-.25*weights[k]),k<2?.08:.03));
    }
    /* A Firestreak's larger explosion, in the air: its cloud is .60 at its heart, whole outside it at first, and .8 less at its end; the bits it throws go with
     * the hit, and right at the camera they and their tails fade. */
    {
        double cloud[2][2],heart[2][2],bit[2][2];
        for(int missile=0;missile<2;missile++){
            put32(0x509e90,(at+=10000)-2500);clear();gp_weapon_fx_frame_begin(1);finish();
            if(missile)near_fly(at,full,2,7214);
            (void)near_draw(near_shape(NEAR_FLASH,GP_FX_FLASH,0,768,full,0),at);
            const uint32_t puff=near_shape(NEAR_FIRE,GP_FX_EXHAUST_HAZE,0,1100,full,0);
            near_light l=near_draw(puff,at+14);cloud[missile][0]=l.each[0];heart[missile][0]=l.each[1];
            for(int left=1050;left>=220;left-=83){put16(TRANSFORM+NEAR_FIRE*STEP+0x4a,left);l=near_draw(puff,at+14+(1100-left)*2/3);}
            cloud[missile][1]=l.each[0];heart[missile][1]=l.each[1];
            for(int k=0;k<2;k++){
                put32(0x509e90,(at+=10000)-2500);clear();gp_weapon_fx_frame_begin(1);finish();
                if(missile)near_fly(at,full,2,7214);
                (void)near_draw(near_shape(NEAR_FLASH,GP_FX_FLASH,0,768,full,0),at);
                const uint32_t star=near_shape(NEAR_RING,GP_FX_PARTICLE,0,20,k?1500:full,0);
                if(k){put32(TRANSFORM+NEAR_RING*STEP+0x16+8,(uint32_t)(full-4000));(void)near_draw(star,at+14);put32(TRANSFORM+NEAR_RING*STEP+0x16+8,1500);}
                bit[missile][k]=near_draw(star,at+28).all;
            }
        }
        if(getenv("CLOSE_PRINT"))fprintf(stderr,"larger explosion: cloud %.3f %.3f heart %.3f %.3f bit %.3f %.3f\n",cloud[1][0]/cloud[0][0],cloud[1][1]/cloud[0][1],heart[1][0]/heart[0][0],heart[1][1]/heart[0][1],bit[1][0]/bit[0][0],bit[1][1]/bit[0][1]);
        assert(about(cloud[1][0],cloud[0][0],.01)&&about(cloud[1][1],cloud[0][1]*(1-.8*.8*.8),.06)&&about(heart[1][0],heart[0][0]*.6,.08));
        assert(about(bit[1][0],bit[0][0],.01)&&bit[1][1]<bit[0][1]*.7);
    }
    /* The flash's sparks right at the camera: no thicker than .35% of the screen's height either side, and fading at the lens. The hit here is
     * known by a hypervelocity missile's dome alone (scale 1300), so that no thread of a missile is in the picture; without it they are as they were. */
    for(int missile=0;missile<2;missile++){
        put32(0x509e90,(at+=10000)-2500);clear();gp_weapon_fx_frame_begin(1);finish();
        if(missile)(void)near_draw(near_shape(NEAR_DOME,GP_FX_IMPACT_HAZE,0,1300,1500,1),at);
        (void)near_draw(near_shape(NEAR_FLASH,GP_FX_FLASH,0,1400,1500,0),at);
        float widest=0;
        for(int t=4;t<=16;t+=4){put32(0x509e90,at+(uint32_t)t);clear();gp_weapon_fx_frame_begin(1);finish();assert(after.draws);if(after.widest>widest)widest=after.widest;}
        if(getenv("CLOSE_PRINT"))fprintf(stderr,"sparks, missile %d: up to %.1f px across\n",missile,widest);
        if(!missile)assert(widest>2*.0035f*1080*2.f);else assert(widest>0&&widest<=2*.0035f*1080*1.25f); /* (a spark coming at the lens is wider at its near end) */
    }
    /* Whose missile it was. A Firestreak and a Starburst's submunition have the same blue glow (variant 2) under the same body (7214): the first at
     * scale 132 when it strikes, the second at 32. A flash with no dome is a hit of the first from its first picture on, and none of the second. */
    {
        double ball[3];
        for(int k=0;k<3;k++){
            put32(0x509e90,(at+=10000)-2500);clear();gp_weapon_fx_frame_begin(1);finish();
            if(k)near_fly_as(at,full,2,7214,k==1?132:32);
            ball[k]=near_draw(near_shape(NEAR_FLASH,GP_FX_FLASH,0,768,full,0),at).each[0];
        }
        assert(ball[0]>0&&about(ball[1],ball[0]*.75,.08)&&about(ball[2],ball[0],.002));
    }
    /* A bomb's blast, a bomblet's and a Starburst's have none of it: they are drawn as before (the tests above), and leave no hit to take part in. */
    puts("close hits: weights and shares");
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
    assert(seen.weapon_glare&&!seen.engine_glare);   /* a weapon's glare is never marked as an engine's */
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
    /* Under the hypervelocity missile it is that missile's engine; under a craft it was left alone until
     * 21 December 2026, and is now that craft's engine jet (engines() below): GpGlowmfs is one of the shapes
     * of the engines' family under any craft. */
    clear();gp_weapon_fx_frame_begin(1);gp_weapon_fx_shape_begin(0);
    put32(MODEL+16*STEP+0x0c,PARENT);put32(PARENT+0x28,0x50def0+4*7000);
    {const uint64_t jets=engine_count();
     gp_weapon_fx_shape_begin(green);assert(seen.held&&seen.draws&&engine_count()==jets+1);gp_weapon_fx_shape_end();}
    seen.draws=0;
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

    /* The shockwave is flat. Facing the viewer it is a ring; seen from its own
     * plane it is a thin line with the light it has anywhere, as the original's flat ring is. */
    put32(0x509e90,68000);
    const uint32_t ring=record(30,GP_FX_SHOCK,0,1360,DISTANCE);
    assert(draw(ring)&&seen.draws);
    const unsigned facing_peak=seen.peak;const float facing_height=seen.box[3]-seen.box[1];
    assert(facing_peak&&facing_height>100);
    put16(TRANSFORM+30*STEP+8,0);put16(TRANSFORM+30*STEP+10,-16384);put16(TRANSFORM+30*STEP+14,16384);put16(TRANSFORM+30*STEP+16,0);
    put32(0x509e90,70000);
    assert(draw(ring)&&seen.draws&&seen.peak==facing_peak&&seen.box[3]-seen.box[1]<facing_height*.02f);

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
    /* A shockwave of a bomb's blast is any other's, large on the screen (the
     * nose camera above the blast) or small: one draw, 32 triangles in the picture it starts in and 64 from then on. */
    put32(0x509e90,240000);clear();gp_weapon_fx_frame_begin(1);finish();
    const uint32_t lone_ring=record(63,GP_FX_SHOCK,0,1360,6000);
    put32(0x509e90,240100);assert(draw(lone_ring)&&seen.draws==1&&rung.triangles==32);
    const unsigned ring_peak=seen.peak;
    const uint32_t close_haze=record(64,GP_FX_IMPACT_HAZE,0,1100,6000),blast_ring=record(65,GP_FX_SHOCK,0,1360,6000),small_ring=record(66,GP_FX_SHOCK,0,120,6000);
    put32(0x509e90,240200);assert(draw(close_haze));
    put16(TRANSFORM+64*STEP+0x4a,1058);put32(0x509e90,240240);assert(draw(close_haze));
    put32(0x509e90,240300);
    assert(draw(blast_ring)&&seen.draws==1&&rung.triangles==32&&seen.peak==ring_peak);
    assert(draw(small_ring)&&seen.draws==1&&rung.triangles==32&&seen.peak==ring_peak);
    put32(0x509e90,240342);assert(draw(blast_ring)&&seen.draws==1&&rung.triangles==64&&draw(small_ring)&&seen.draws==1&&rung.triangles==64);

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
        put32(0x509e90,570000);const unsigned on_asked=stub_marks_hits;
        assert(draw_all(three,3)==3);finish();
        assert(seen.draws>=3&&stub_marks_hits==on_asked+1);
        stub_marks_taking=stub_marks_on_mark=0;
    }

    /* Original draws none of it, even with an aftermath still alive. */
    put32(0x509e90,40000);gp_weapon_fx_configure(1);assert(draw(spike)&&after.draws);
    gp_weapon_fx_configure(0);clear();gp_weapon_fx_frame_begin(1);finish();assert(!after.draws);

    /* Switching back to Original mid-session restores the original draws at once. */
    gp_weapon_fx_configure(0);assert(!draw(muzzle)&&!seen.draws);
    engines();gp_weapon_fx_configure(0);
    dropbomb();gp_weapon_fx_configure(0);
    epp();
    plasma();gp_weapon_fx_configure(0);
    close_hits();gp_weapon_fx_configure(0);
    card_atlas_up();lamps();gp_weapon_fx_configure(0);
    fires();gp_weapon_fx_configure(0);
    rings();rings_refused();cards_refused();gp_weapon_fx_configure(0);
    puts("weapon effects: tables, replacement rules, levels, aftermath, ribbon, missiles, flight, crowd, bomblets, bombs, the laser, lens flare, cast lights, engine jets, the DROPBOMB, the EPP, the PLASMA, the BEACON, the crate's lamp, the rings and the cards hold");
    return 0;
}
