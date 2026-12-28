/* Native adaptation of the user's C041/C044-C051 distance/detail algorithms.
 * Existing original geometry, materials, clipping, population and capacities
 * remain authoritative. This module changes candidate selection and integer
 * precision; it never changes depth testing, blending or native draw order.
 * Guest-visible scratch lives in the host arena, never a narrowed host pointer. */
#include "win32hle.h"
#include "world_options.h"
#include <limits.h>
#include <math.h>
#include <string.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#define CELL 131072
#define CAP 4096u
static GPWorldOptions options=GP_WORLD_OPTIONS_DEFAULT;
static GPWorldDiagnostics diagnostics;
static GPWorldAtmosphere atmosphere;
static int extended,atmosphere_active,traffic_active,traffic_ready,tiles_valid,merge_passes;
static uint32_t tiles_address,panels_address,traffic_address,traffic_far,traffic_search;
/* A demo recorded at Furthest has the expanded traffic grid from the
 * first mission step. Keep that population even for a V. Far film render.
 * The camera, haze, tile grid and culling still follow the display INI. */
static int film_traffic;
static int dome_active;
static int32_t dome_x,dome_z,dome_cx,dome_cy,dome_cz,dome_ceiling;
static unsigned dome_width,dome_depth;
static const uint32_t dome_scope[]={0x53dff0,0x53dff4,0x53dff8,0x53dffc,0x541d5c,0x800648,0x53dfec};
static uint32_t dome_saved[7];
/* Lattice reveal (per frame) and Furthest range (docs/DOME-REVEAL-20261219.md). */
static uint32_t reveal_limit,match_far,range_far,range_fade;
static int range_applied;
static int32_t reveal_player[3];
static double reveal_stretch=1;
void gp_render_dome_scope(int enabled);
static int64_t floor_shift(int64_t n,unsigned bits) {
    int64_t d=(int64_t)1<<bits;return n/d-(n<0 && n%d!=0);
}
static int32_t cell_of(int32_t n){return (int32_t)floor_shift(n,17);}
static uint32_t scratch(uint32_t size) {
    void *p=hle_alloc(size);if(!p)hle_fatal("Cannot allocate native world scratch");
    memset(p,0,size);return hle_va(p);
}
int gp_world_options_configure(const GPWorldOptions *requested) {
    GPWorldOptions value=GP_WORLD_OPTIONS_DEFAULT;if(requested)value=*requested;
    if(value.draw_mode<GP_WORLD_ORIGINAL || value.draw_mode>GP_WORLD_ATMOSPHERE ||
       value.draw_percent<100 || value.draw_percent>400 ||
       value.draw_units<1048576 || value.draw_units>8388608 || value.atmosphere_scale>100)return 0;
    if(dome_active)return 0; /* Never replace a live scoped render transaction. */
    /* A Furthest radius in the raw camera range goes back to the camera
     * setup's values; the next camera setup applies the new settings. */
    if(range_applied){MEM32(0x53dfd4)=range_far;MEM32(0x53dfe8)=range_fade;range_applied=0;}
    match_far=0;diagnostics.haze_matched_far=0;
    value.extend_civilian_range=!!value.extend_civilian_range;value.full_detail=!!value.full_detail;value.haze_matched=!!value.haze_matched;
    options=value;atmosphere=gp_world_atmosphere_range(value.atmosphere_scale);
    extended=atmosphere_active=traffic_active=tiles_valid=merge_passes=0;
    const char *table=getenv("GP_DEMO_FILM"),*traffic=getenv("GP_DEMO_FILM_TRAFFIC");
    film_traffic=table&&*table&&traffic&&!strcmp(traffic,"furthest");
    traffic_ready=film_traffic || value.draw_mode==GP_WORLD_ATMOSPHERE || (value.extend_civilian_range &&
        (value.draw_mode==GP_WORLD_UNLIMITED || (value.draw_mode==GP_WORLD_PERCENT && value.draw_percent>100)));
    if(film_traffic || value.draw_mode!=GP_WORLD_ORIGINAL) {
        if(!tiles_address)tiles_address=scratch(CAP*sizeof(GPWorldTile));
        if(!panels_address)panels_address=scratch(CAP*sizeof(GPWorldTile));
        if(!traffic_address)traffic_address=scratch(256);
        memset(hle_ptr(traffic_address),255,256);
    }
    return 1;
}
GPWorldOptions gp_world_options_get(void){return options;}
GPWorldDiagnostics gp_world_options_diagnostics(void){
    GPWorldDiagnostics out=diagnostics;out.extended_active=extended;
    out.atmosphere_active=atmosphere_active;out.civilian_active=traffic_active;
    out.atmosphere_black=options.draw_mode==GP_WORLD_ATMOSPHERE?atmosphere.black:0;return out;
}
int gp_world_full_detail(void){if(options.full_detail)++diagnostics.detail_decisions;return options.full_detail;}
int gp_world_extended(void){return extended;}
GPWorldAtmosphere gp_world_atmosphere_range(unsigned scale) {
    if(scale>100)scale=100;
    GPWorldAtmosphere out;out.cull=215000+(uint32_t)((uint64_t)(8388608-215000)*scale/100);
    out.gap=out.cull/20;if(out.gap<20000)out.gap=20000;
    out.black=out.cull-out.gap;out.fade=(uint32_t)((uint64_t)out.black*175/195);return out;
}
uint32_t gp_world_atmosphere_q14(int32_t delta,int32_t gap,int32_t band) {
    if(band<=0 || delta<=gap)return 0;
    int64_t visible=(int64_t)delta-gap;
    return visible>=band?16384:(uint32_t)(visible*16384/band);
}
GPWorldDivision gp_world_divide(int64_t numerator,int32_t denominator,int saturate) {
    GPWorldDivision out={0,0};
    if(!denominator || (numerator==INT64_MIN && denominator==-1)) {
        ++diagnostics.invalid_divisors;
        if(saturate)out.quotient=numerator<0?(uint32_t)INT32_MIN:INT32_MAX;
        return out;
    }
    int64_t q=numerator/denominator;
    if(q>INT32_MAX || q<INT32_MIN) {
        if(saturate){++diagnostics.ratio_saturations;out.quotient=q<0?(uint32_t)INT32_MIN:INT32_MAX;return out;}
        ++diagnostics.projection_overflows;
    }
    out.quotient=(uint32_t)q;out.remainder=(uint32_t)(numerator%denominator);return out;
}
GPWorldDivision gp_world_projection(int32_t coordinate,int32_t factor,int32_t depth) {
    int64_t product=(int64_t)coordinate*factor;
    if(product>INT32_MAX || product<INT32_MIN)++diagnostics.ground_wide_products;
    if(depth<=0){++diagnostics.invalid_divisors;return (GPWorldDivision){0,0};}
    return gp_world_divide(product,depth,0);
}
GPWorldDivision gp_world_ratio(int32_t half,uint32_t divisor) {
    return gp_world_divide((int64_t)(int32_t)MEM32(0x800648)*256+half,(int32_t)(divisor&65535),1);
}
GPWorldDivision gp_world_fade(int32_t delta) {
    if(!atmosphere_active)return gp_world_divide((int64_t)delta*16384,(int32_t)MEM32(0x53dfec),0);
    ++diagnostics.atmosphere_calls;
    int32_t far=(int32_t)MEM32(0x53dff8),fade=(int32_t)MEM32(0x53dffc),world=(int32_t)MEM32(0x53dff4);
    int64_t gap=world>0 && far>0?((int64_t)far*atmosphere.gap+world-1)/world:0;
    int64_t band=(int64_t)far-fade-gap;
    if(world<=0 || far<=fade || gap>INT32_MAX || band<=0 || band>INT32_MAX) {
        ++diagnostics.atmosphere_invalid;return (GPWorldDivision){0,0};
    }
    return (GPWorldDivision){gp_world_atmosphere_q14(delta,(int32_t)gap,(int32_t)band),0};
}
uint32_t gp_world_camera(uint32_t stack,uint32_t original_far) {
    extended=atmosphere_active=traffic_active=tiles_valid=merge_passes=0;
    match_far=range_far=range_fade=0;range_applied=0;diagnostics.haze_matched_far=0;
    diagnostics.selected_far=original_far;diagnostics.selected_fade=MEM32(stack);
    if(film_traffic && MEM8(0x504fde)==4 && original_far==195000){
        traffic_active=1;
        traffic_far=8388608;
        traffic_search=2082151;
    }
    if(options.draw_mode==GP_WORLD_ORIGINAL || MEM8(0x504fde)!=4 ||
       MEM32(stack)!=175000 || MEM32(stack+4)!=195000 || original_far!=195000)return original_far;
    uint32_t width=MEM32(0x531938),height=MEM32(0x53193c),dimension=width>height?width:height;
    if(dimension<640 || dimension>8192){++diagnostics.fallbacks;return original_far;}
    uint32_t far=options.draw_mode==GP_WORLD_ATMOSPHERE?atmosphere.cull:
        options.draw_mode==GP_WORLD_UNLIMITED?options.draw_units:195000*options.draw_percent/100;
    uint32_t fade=options.draw_mode==GP_WORLD_ATMOSPHERE?atmosphere.fade:
        options.draw_mode==GP_WORLD_UNLIMITED?far-20000:far*175/195;
    MEM32(stack)=fade;MEM32(stack+4)=far;
    atmosphere_active=options.draw_mode==GP_WORLD_ATMOSPHERE;
    extended=atmosphere_active || options.draw_mode==GP_WORLD_UNLIMITED || options.draw_percent>110;
    traffic_active=atmosphere_active || (options.extend_civilian_range && far>195000);
    traffic_far=far;traffic_search=far>2082151?2082151:far;
    diagnostics.selected_far=far;diagnostics.selected_fade=fade;
    if(options.draw_mode==GP_WORLD_UNLIMITED){range_far=far;range_fade=fade;}
    ++diagnostics.cameras;return far;
}
void gp_world_haze_match(uint32_t far){
    match_far=options.draw_mode==GP_WORLD_UNLIMITED&&options.haze_matched&&range_far&&
        far>=296736&&far<range_far?far:0;
}
/* Entry of 0x49279C, which derives every per-frame cull and fade value from
 * the raw far 0x53DFD4 and fade 0x53DFE8 that camera setup stored. Furthest
 * replaces those two with its radius (and Unlocked's 20,000 band); otherwise
 * the camera setup's Unlocked values are put back. Nothing else is written. */
void gp_world_range_frame(void){
    const int want=extended&&range_far&&match_far&&options.draw_mode==GP_WORLD_UNLIMITED&&options.haze_matched;
    if(!want&&!range_applied)return;
    MEM32(0x53dfd4)=want?match_far:range_far;MEM32(0x53dfe8)=want?match_far-20000:range_fade;
    range_applied=want;diagnostics.haze_matched_far=want?match_far:0;
}
void gp_world_dome_reveal(uint32_t limit,const int32_t player[3],double stretch){
    reveal_limit=player&&stretch>0&&isfinite(stretch)?limit:0;
    if(reveal_limit){memcpy(reveal_player,player,sizeof reveal_player);reveal_stretch=stretch;}
}
uint32_t gp_world_traffic_far(int search){return traffic_active?(search?traffic_search:traffic_far):MEM32(0x50a780);}
/* Keep the expanded byte table stable across camera setup/fallback. A live
 * CivCar grid may retain its width until its next original initializer. */
unsigned gp_world_traffic_cap(void){return traffic_ready?127:14;}
uint32_t gp_world_traffic_table(void){return traffic_ready?traffic_address:0x50084c;}

static int64_t magnitude(int32_t n){return n<0?-(int64_t)n:n;}
static int tile_less(GPWorldTile a,GPWorldTile b) {
    int64_t da=magnitude(a.x)+magnitude(a.z),db=magnitude(b.x)+magnitude(b.z);
    if(da!=db)return da<db;
    int64_t ra=(int64_t)a.x*a.x+(int64_t)a.z*a.z,rb=(int64_t)b.x*b.x+(int64_t)b.z*b.z;
    if(ra!=rb)return ra<rb;
    if(a.z!=b.z)return a.z<b.z;
    return a.x<b.x;
}
static void tile_sift(GPWorldTile *out,unsigned at,unsigned n) {
    for(;;){unsigned child=2*at+1;if(child>=n)return;
        if(child+1<n && tile_less(out[child+1],out[child]))++child;
        if(!tile_less(out[child],out[at]))return;
        GPWorldTile tmp=out[at];out[at]=out[child];out[child]=tmp;at=child;}
}
unsigned gp_world_tiles_build(GPWorldTile *out,unsigned capacity,unsigned width,unsigned depth,
    int32_t ox,int32_t oz,int32_t cx,int32_t cz) {
    if(!out || !width || !depth || width>64 || depth>64 || width*depth>capacity || width*depth>CAP)return 0;
    int32_t dx=cell_of(ox)-cell_of(cx),dz=cell_of(oz)-cell_of(cz);unsigned n=0;
    for(unsigned z=0;z<depth;++z)for(unsigned x=0;x<width;++x)out[n++]=(GPWorldTile){dx+(int32_t)x,dz+(int32_t)z};
    for(unsigned i=n/2;i;i--)tile_sift(out,i-1,n);
    for(unsigned end=n;end>1;){--end;GPWorldTile tmp=out[0];out[0]=out[end];out[end]=tmp;tile_sift(out,0,end);}
    return n;
}
void gp_world_tiles_frame(uint32_t camera,uint32_t frame) {
    tiles_valid=merge_passes=0;if(!extended)return;
    uint32_t region=MEM32(0x536024);if(!region || !camera){++diagnostics.fallbacks;return;}
    // The sorted offsets depend only on the region dimensions and relative
    // camera cell. Publish a fresh guest copy even if an OEM caller rewrote it.
    static GPWorldTile sorted[CAP];
    static unsigned saved_width,saved_depth;
    static int32_t saved_dx,saved_dz;
    const unsigned width=(unsigned)(int8_t)MEM8(region+12),depth=(unsigned)(int8_t)MEM8(region+13);
    const int32_t x=(int32_t)MEM32(region),z=(int32_t)MEM32(region+4);
    const int32_t cx=(int32_t)MEM32(camera+0x16),cz=(int32_t)MEM32(camera+0x1e);
    const int32_t dx=cell_of(x)-cell_of(cx),dz=cell_of(z)-cell_of(cz);
    if(!saved_width || width!=saved_width || depth!=saved_depth || dx!=saved_dx || dz!=saved_dz) {
        if(!gp_world_tiles_build(sorted,CAP,width,depth,x,z,cx,cz)){++diagnostics.fallbacks;return;}
        saved_width=width;saved_depth=depth;saved_dx=dx;saved_dz=dz;
    }
    const unsigned n=width*depth;
    memcpy(hle_ptr(tiles_address),sorted,n*sizeof *sorted);
    MEM32(0x53602c)=tiles_address;MEM32(0x536044)=n;
    tiles_valid=1;merge_passes=MEM8(frame-4)!=0;diagnostics.tiles=n;++diagnostics.tile_frames;
}
int gp_world_tile_pass(uint32_t pass,int32_t x,int32_t z) {
    if(!tiles_valid || !merge_passes)return -1;
    uint32_t grid=MEM32(0x536064);
    int accept=pass==1 && grid && x>=0 && z>=0 && x<(int16_t)MEM16(grid+8) && z<(int16_t)MEM16(grid+10);
    if(accept)++diagnostics.merged_cells;
    return accept;
}

/* C044 grid: preserve native recursive interpolation and signed16 clipping. */
static int32_t narrow_coordinate(int64_t v,uint32_t *clamps){
    if(v>INT32_MAX){++*clamps;return INT32_MAX;}
    if(v<INT32_MIN){++*clamps;return INT32_MIN;}
    return (int32_t)v;
}
static void transform(const int64_t p[3],const int16_t m[9],int32_t out[3],uint32_t *clamps){
    for(unsigned j=0;j<3;j++){
        int64_t v=0;
        for(unsigned k=0;k<3;k++)v+=floor_shift(p[k]*m[k*3+j],14);
        out[j]=narrow_coordinate(v,clamps);
    }
}
static void project(GPWorldVertex *v,int16_t fx,int16_t fy,uint32_t *overflow){
    if(v->z<=0){v->sx=0x7fff;return;}
    int64_t x=(int64_t)fx*v->x,y=(int64_t)fy*v->y;
#if UINTPTR_MAX == UINT32_MAX
    if(x>=INT32_MIN && x<=INT32_MAX && y>=INT32_MIN && y<=INT32_MAX) {
        // Positive depth makes both signed 32-bit divisions exact and safe.
        v->sx=(int16_t)(uint16_t)floor_shift((int32_t)x/v->z,1);
        v->sy=(int16_t)(uint16_t)floor_shift((int32_t)y/v->z,1);
        return;
    }
#endif
    x/=v->z;y/=v->z;
    if(x>INT32_MAX||x<INT32_MIN||y>INT32_MAX||y<INT32_MIN)++*overflow;
    /* Native IDIV truncates toward0, then SAR1 floors, then stores low16. */
    v->sx=(int16_t)(uint16_t)floor_shift(x,1);
    v->sy=(int16_t)(uint16_t)floor_shift(y,1);
}
static void fill_line(GPWorldVertex *v,unsigned a,unsigned b,unsigned segments){
    if(segments<=1)return;
    unsigned c=(a+b)/2;
    v[c].x=(int32_t)floor_shift((int64_t)v[a].x+v[b].x,1);
    v[c].y=(int32_t)floor_shift((int64_t)v[a].y+v[b].y,1);
    v[c].z=(int32_t)floor_shift((int64_t)v[a].z+v[b].z,1);
    fill_line(v,a,c,segments/2);fill_line(v,c,b,segments/2);
}
/* Pure entry also exercised by grid-check.c. grid must contain289 records.
 * Dead SY is intentionally unspecified whenever SX is0x7fff, as in the OEM.
 * A projected value outside signed16 is truncated identically to the OEM;
 * this preserves its established clipping representation and near-scene parity.
 */
void gp_world_grid_build(GPWorldVertex grid[289],const int32_t camera[3],
        const int16_t matrix[9],int32_t tile_x,int32_t tile_z,int32_t height,
        int16_t fx,int16_t fy,uint32_t *clamps,uint32_t *overflows){
    const unsigned corners[4]={0,16,272,288};
    int64_t left=(floor_shift(camera[0],17)+(int64_t)tile_x)*131072;
    int64_t top=(floor_shift(camera[2],17)+(int64_t)tile_z+1)*131072;
    int64_t hp[3]={0,height,0};int32_t h[3];
    transform(hp,matrix,h,clamps);
    for(unsigned i=0;i<4;i++){
        int64_t p[3]={left+(i&1?131072:0)-camera[0],-(int64_t)camera[1],top-(i&2?131072:0)-camera[2]};
        int32_t xyz[3];transform(p,matrix,xyz,clamps);
        GPWorldVertex *v=&grid[corners[i]];
        v->x=xyz[0];v->y=xyz[1];v->z=xyz[2];project(v,fx,fy,overflows);
        if(height){v->x=narrow_coordinate((int64_t)v->x+h[0],clamps);v->y=narrow_coordinate((int64_t)v->y+h[1],clamps);v->z=narrow_coordinate((int64_t)v->z+h[2],clamps);v->sx=0x7fff;}
    }
    fill_line(grid,0,272,16);fill_line(grid,16,288,16);
    for(unsigned row=0;row<17;row++)fill_line(grid,row*17,row*17+16,16);
    for(unsigned row=0;row<17;row++)for(unsigned col=0;col<17;col++)
        if((row!=0&&row!=16)||(col!=0&&col!=16))project(&grid[row*17+col],fx,fy,overflows);
}

void gp_world_object_transform(const int32_t position[3],
        const int32_t camera[3], const int16_t matrix[9], int32_t result[3]) {
    int64_t q[3];
    for(unsigned j=0;j<3;++j)
        q[j]=floor_shift((int64_t)position[j]-camera[j],4);
    for(unsigned i=0;i<3;++i) {
        int64_t dot=0;
        for(unsigned j=0;j<3;++j) dot+=q[j]*matrix[j*3+i];
        int64_t value=floor_shift(dot,14);
        /* Avoid narrowing overflow for out-of-contract/corrupt coordinates.
         * This preserves sign instead of admitting an aliased nearby object. */
        if(value>INT32_MAX/16) value=INT32_MAX/16;
        if(value<INT32_MIN/16) value=INT32_MIN/16;
        result[i]=(int32_t)(value*16);
    }
}


/* C050/C051 dome candidates: current world-aligned surface, bounded storage. */
static unsigned dome_dimensions(unsigned capacity,unsigned plane,unsigned w,unsigned d,
    int32_t x,int32_t z,int32_t top,unsigned *cols,unsigned *rows) {
    if(plane>4 || w<3 || d<3 || w>64 || d>64 ||
       x%CELL || z%CELL || top<=0 || top>64*CELL) return 0;
    *rows=plane==4?d-2:(unsigned)((top+(int64_t)CELL-1)/CELL);
    *cols=(plane&1)?d-2:w-2;
    const unsigned n=*cols * *rows;
    return n<=capacity && n<=CAP?n:0;
}
/* Squared distance from p to the interval [lo,hi]. */
static double gap2(double p,double lo,double hi){double g=p<lo?lo-p:p>hi?p-hi:0;return g*g;}
unsigned gp_world_dome_build(GPWorldTile *out,unsigned capacity,unsigned plane,
    unsigned w,unsigned d,int32_t x,int32_t z,int32_t top,
    int32_t camera_x,int32_t camera_y,int32_t camera_z) {
    return gp_world_dome_build_near(out,capacity,plane,w,d,x,z,top,camera_x,camera_y,camera_z,0,0,0,0,1);
}
/* Planes as gp_world_dome_begin's mask: 0 the z-max wall, 1 x-max, 2 z-min,
 * 3 x-min, 4 the roof. A panel (a,b) spans one cell along its wall (or one
 * cell in x and z on the roof) and, on a wall, rows b*cell..(b+1)*cell up to
 * the ceiling. Distances to (px,py,pz) stretch the vertical part by stretch,
 * as the lattice reveal does (docs/DOME-REVEAL-20261219.md#panels); the
 * rectangles are axis-aligned, so the per-axis clamp is still the nearest point. */
unsigned gp_world_dome_build_near(GPWorldTile *out,unsigned capacity,unsigned plane,
    unsigned w,unsigned d,int32_t x,int32_t z,int32_t top,
    int32_t camera_x,int32_t camera_y,int32_t camera_z,uint32_t limit,int32_t px,int32_t py,int32_t pz,double stretch) {
    unsigned cols,rows;
    unsigned n=dome_dimensions(capacity,plane,w,d,x,z,top,&cols,&rows);
    if(!out || !n)return 0;
    const double reach=(double)limit*limit,s2=stretch*stretch;
    int32_t base_a=cell_of((plane&1)&&plane!=4?z:x);
    int32_t camera_a=cell_of((plane&1)&&plane!=4?camera_z:camera_x);
    int32_t base_b=plane==4?cell_of(z)+1:0;
    int32_t camera_b=cell_of(plane==4?camera_z:camera_y);
    unsigned at=0;
    for(unsigned b=0;b<rows;++b)
      for(unsigned a=0;a<cols;++a) {
        if(limit) {
            double lo=((double)base_a+1+a)*CELL,g;
            if(plane==4)g=gap2(px,lo,lo+CELL)+gap2(pz,((double)base_b+b)*CELL,((double)base_b+b+1)*CELL)+s2*gap2(py,top,top);
            else {
                double wall=plane==0?(double)z+(d-1)*(double)CELL:plane==2?(double)z+CELL:
                    plane==1?(double)x+(w-1)*(double)CELL:(double)x+CELL;
                double ylo=(double)b*CELL,yhi=fmin(ylo+CELL,top);
                g=s2*gap2(py,ylo,yhi)+((plane&1)?gap2(px,wall,wall)+gap2(pz,lo,lo+CELL):gap2(pz,wall,wall)+gap2(px,lo,lo+CELL));
            }
            if(g>reach)continue;
        }
        int32_t da=base_a+1+(int32_t)a-camera_a;
        out[at].x=plane==2?-da:da;
        out[at++].z=base_b+(int32_t)b-camera_b;
      }
    return at;
}
void gp_world_grid_frame(int32_t height) {
    uint32_t view=MEM32(0x541d60);if(!view){++diagnostics.fallbacks;return;}
    int32_t camera[3];int16_t matrix[9];uint32_t clamps=0,overflows=0;
    memcpy(camera,hle_ptr(view+0x16),sizeof camera);memcpy(matrix,hle_ptr(0x53dea4),sizeof matrix);
    gp_world_grid_build(hle_ptr(0x5338b0),camera,matrix,(int32_t)MEM32(0x536104),
        (int32_t)MEM32(0x536108),height,(int16_t)MEM16(0x53e05c),(int16_t)MEM16(0x53e05e),&clamps,&overflows);
    ++diagnostics.grid_frames;diagnostics.coordinate_clamps+=clamps;diagnostics.projection_overflows+=overflows;
}
uint32_t gp_world_object_frame(uint32_t position,uint32_t frame) {
    int32_t source[3],camera[3],result[3];int16_t matrix[9];uint32_t view=MEM32(0x541d60);
    memcpy(source,hle_ptr(position),sizeof source);memcpy(camera,hle_ptr(view+0x16),sizeof camera);
    memcpy(matrix,hle_ptr(0x53dea4),sizeof matrix);gp_world_object_transform(source,camera,matrix,result);
    memcpy(hle_ptr(frame-0x1c),result,sizeof result);
    for(unsigned j=0;j<3;++j) {
        MEM16(frame-0x10+j*2)=(uint16_t)floor_shift((int64_t)source[j]-camera[j],4);
        MEM16(frame-8+j*2)=(uint16_t)(result[j]/16);
    }
    return (uint32_t)(result[2]/16);
}
unsigned gp_world_dome_begin(void) {
    if(dome_active || !tiles_valid)return 0;
    uint32_t region=MEM32(0x536024),camera=MEM32(0x541d60),grid=MEM32(0x536064),projection=MEM32(0x541d58);
    if(!region || !camera || !grid || !projection){++diagnostics.fallbacks;return 0;}
    dome_x=(int32_t)MEM32(region);dome_z=(int32_t)MEM32(region+4);
    dome_cx=(int32_t)MEM32(camera+0x16);dome_cy=(int32_t)MEM32(camera+0x1a);dome_cz=(int32_t)MEM32(camera+0x1e);
    dome_width=(unsigned)(int16_t)MEM16(grid+8);dome_depth=(unsigned)(int16_t)MEM16(grid+10);
    dome_ceiling=(int32_t)MEM32(0x536028);
    if((int16_t)MEM16(projection+0x10)<=0){++diagnostics.fallbacks;return 0;}
    unsigned counts[5];
    for(unsigned i=0;i<5;++i) {
        unsigned cols,rows;
        counts[i]=dome_dimensions(CAP,i,dome_width,dome_depth,dome_x,dome_z,dome_ceiling,&cols,&rows);
        if(!counts[i]){++diagnostics.fallbacks;return 0;}
    }
    for(unsigned i=0;i<7;++i)dome_saved[i]=MEM32(dome_scope[i]);
    /* Keep native setup's selected world/projected ranges and atmospheric gap;
     * synchronize only its Shape rejection and fade-band variables in scope. */
    MEM32(0x541d5c)=MEM32(0x53dff4);MEM32(0x800648)=MEM32(0x53dff8);
    MEM32(0x53dfec)=MEM32(0x53dff8)-MEM32(0x53dffc);
    dome_active=1;++diagnostics.dome_frames;
    memcpy(diagnostics.dome_panels,counts,sizeof counts);
    /* Lattice reveal: a plane whose panels all lie beyond the reveal limit adds
     * nothing; leave it out of the mask, since gp_world_dome_list cannot
     * return an empty list (docs/DOME-REVEAL-20261219.md#panels). */
    unsigned kept[5];
    for(unsigned i=0;i<5;++i)kept[i]=reveal_limit?gp_world_dome_build_near(hle_ptr(panels_address),CAP,i,dome_width,dome_depth,
        dome_x,dome_z,dome_ceiling,dome_cx,dome_cy,dome_cz,reveal_limit,reveal_player[0],reveal_player[1],reveal_player[2],reveal_stretch):counts[i];
    memcpy(diagnostics.dome_kept,kept,sizeof kept);
    gp_render_dome_scope(1);
    int64_t xmin=(int64_t)dome_x+CELL,xmax=(int64_t)dome_x+(dome_width-1)*CELL;
    int64_t zmin=(int64_t)dome_z+CELL,zmax=(int64_t)dome_z+(dome_depth-1)*CELL;
    /* High bit distinguishes successful setup with zero inward-facing planes. */
    return 0x100u|(dome_cz<zmax&&kept[0]?1u:0u)|(dome_cx<xmax&&kept[1]?2u:0u)|(dome_cz>zmin&&kept[2]?4u:0u)|
        (dome_cx>xmin&&kept[3]?8u:0u)|(dome_cy<dome_ceiling&&kept[4]?16u:0u);
}
uint32_t gp_world_dome_list(uint32_t frame,unsigned plane,uint32_t original) {
    if(!dome_active)return original;
    unsigned n=gp_world_dome_build_near(hle_ptr(panels_address),CAP,plane,dome_width,dome_depth,dome_x,dome_z,
        dome_ceiling,dome_cx,dome_cy,dome_cz,reveal_limit,reveal_player[0],reveal_player[1],reveal_player[2],reveal_stretch);
    if(!n)hle_fatal("Invalid active native dome surface");
    unsigned offset=plane==4?0x5a:((plane&1)?0x46:0x5e);
    MEM32(frame+offset)=n;return panels_address;
}
void gp_world_dome_end(void) {
    if(!dome_active)return;
    for(unsigned i=0;i<7;++i)MEM32(dome_scope[i])=dome_saved[i];
    dome_active=0;gp_render_dome_scope(0);reveal_limit=0;
}

/* Distant ground (GroundDetail, 3 December 2026). Under Full detail the original
 * ground switch at 0x476B5A (distance > [0x535FE4], 25,000 units) is bypassed and
 * the near 25-vertex mesh is drawn at every distance. GroundDetail=sharp/fast keep
 * the near mesh out to 4.5x/2.25x that distance and use the coarse mesh beyond it
 * (sharp is the default from 4 December 2026). Without Full detail the original
 * comparison is unchanged and main.c leaves the original coarse textures. Developer captures
 * only: GP_GROUND_DETAIL_SCALE overrides the multiplier (0 = always near) and
 * GP_GROUND_DETAIL_CYCLE lists multipliers that SIGUSR1 steps through (values of
 * 100 or more also enable composites, see gp_world_ground_textures). */
static double ground_configured;
static double ground_scales[16];static unsigned ground_count;
static volatile sig_atomic_t ground_index,ground_ready;
#ifndef _WIN32
static void ground_next(int sig){(void)sig;if(ground_count)ground_index=(ground_index+1)%(int)ground_count;}
#endif
static void ground_setup(void){
    ground_ready=1;const char *cycle=getenv("GP_GROUND_DETAIL_CYCLE"),*one=getenv("GP_GROUND_DETAIL_SCALE");
#ifdef _WIN32
    if(cycle){fprintf(stderr,"[ground-detail] GP_GROUND_DETAIL_CYCLE requires POSIX SIGUSR1; use GP_GROUND_DETAIL_SCALE on Windows\n");cycle=NULL;}
#endif
    const char *text=cycle?cycle:one;if(!text)return;
    char *end;const char *at=text;
    while(*at&&ground_count<16){double v=strtod(at,&end);if(end==at)break;ground_scales[ground_count++]=v;at=*end==','?end+1:end;}
#ifndef _WIN32
    if(cycle){struct sigaction sa;memset(&sa,0,sizeof sa);sa.sa_handler=ground_next;sigaction(SIGUSR1,&sa,NULL);}
#endif
    fprintf(stderr,"[ground-detail] prototype scales=%u first=%g\n",ground_count,ground_count?ground_scales[0]:-1.);
}
int gp_world_ground_near(uint32_t distance,uint32_t threshold){
    if(!ground_ready)ground_setup();
    const int32_t a=(int32_t)distance,b=(int32_t)threshold;
    if(!options.full_detail)return a<=b;
    ++diagnostics.detail_decisions;
    if(!ground_count){if(ground_configured<=0)return 1;return (double)a<=(double)b*ground_configured;}
    double scale=ground_scales[ground_index];if(scale>=100)scale-=100;
    if(scale<=0)return 1;
    return (double)a<=(double)b*scale;
}

/* Prototype: composites are active when GP_GROUND_TEXTURES=1 or the current
 * cycle scale is 100 or more (scale-100 is then the switch multiplier). */
int gp_world_ground_textures(void){
    if(!ground_ready)ground_setup();
    static int fixed=-1;if(fixed<0){const char *e=getenv("GP_GROUND_TEXTURES");fixed=e&&*e=='1';}
    return fixed||(ground_count&&ground_scales[ground_index]>=100);
}
void gp_world_ground_detail(int mode){ground_configured=mode==1?4.5:mode==2?2.25:0;}
