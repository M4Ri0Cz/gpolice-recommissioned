#define _DEFAULT_SOURCE 1
#include <stdlib.h>
/* Isolated native arena. No display, audio, original install writes or saves. */
#include "win32hle.h"
#include "world_options.h"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "private_arena.h"

ptrdiff_t g_mem_base;
static uint32_t allocation=0x900000;
void *hle_alloc(uint32_t n){uint32_t at=allocation;allocation+=(n+15)&~15u;assert(allocation<0xb00000);return hle_ptr(at);}
uint32_t hle_va_bad(const void *p){(void)p;abort();}
void hle_fatal(const char *format,...){va_list ap;va_start(ap,format);vfprintf(stderr,format,ap);va_end(ap);abort();}
static int dome_scope_calls,dome_scope_state;
void gp_render_dome_scope(int enabled){dome_scope_calls++;dome_scope_state=enabled;}
static const int16_t identity[9]={16384,0,0,0,16384,0,0,0,16384};
static const uint32_t stack=0x600000,region=0x601000,camera=0x602000,grid=0x603000,projection=0x604000,frame=0x605000;
static int64_t floor2(int64_t n,unsigned bits){int64_t d=(int64_t)1<<bits;return n/d-(n<0 && n%d);}
static GPWorldOptions selected= {GP_WORLD_ATMOSPHERE,100,8388608,1,1,1};
static void camera_setup(void) {
    MEM8(0x504fde)=4;MEM32(0x531938)=1920;MEM32(0x53193c)=1080;MEM32(0x50a780)=195000;
    MEM32(stack)=175000;MEM32(stack+4)=195000;
}
static void ranges(void) {
    GPWorldAtmosphere previous=gp_world_atmosphere_range(0);
    assert(previous.cull==215000 && previous.black==195000 && previous.fade==175000 && previous.gap==20000);
    for(unsigned scale=1;scale<=100;++scale) {
        GPWorldAtmosphere next=gp_world_atmosphere_range(scale);
        assert(next.cull>previous.cull && next.fade>previous.fade && next.fade<next.black && next.black<next.cull);
        assert(next.gap>=20000 && next.cull-next.black==next.gap);previous=next;
    }
    assert(previous.cull==8388608);assert(gp_world_atmosphere_range(101).cull==previous.cull);
    assert(gp_world_atmosphere_q14(100,100,200)==0);
    assert(gp_world_atmosphere_q14(200,100,200)==8192);
    assert(gp_world_atmosphere_q14(300,100,200)==16384);
    assert(gp_world_atmosphere_q14(INT32_MAX,100,200)==16384);
    assert(gp_world_atmosphere_q14(200,100,0)==0);
    assert(gp_world_options_configure(NULL));assert(!gp_world_full_detail());
    camera_setup();assert(gp_world_camera(stack,195000)==195000 && MEM32(stack)==175000);
    assert(gp_world_options_configure(&selected));assert(gp_world_full_detail());
    GPWorldOptions invalid=selected;invalid.atmosphere_scale=101;
    assert(!gp_world_options_configure(&invalid));assert(gp_world_options_get().atmosphere_scale==1);
    GPWorldAtmosphere range=gp_world_atmosphere_range(1);
    assert(gp_world_camera(stack,195000)==range.cull && MEM32(stack)==range.fade && MEM32(stack+4)==range.cull);
    assert(MEM32(0x50a780)==195000 && gp_world_extended());
    assert(gp_world_traffic_far(0)==range.cull && gp_world_traffic_cap()==127);
    uint32_t table=gp_world_traffic_table();assert(table>=0x900000 && table<0xb00000);
    for(unsigned i=0;i<256;++i)assert(MEM8(table+i)==255);
    camera_setup();MEM8(0x504fde)=3;
    assert(gp_world_camera(stack,195000)==195000 && !gp_world_extended());
    assert(gp_world_traffic_cap()==127 && gp_world_traffic_table()==table);
    assert(gp_world_traffic_far(0)==195000); /* Stable table for an existing grid. */
    camera_setup();MEM32(0x531938)=8193;
    assert(gp_world_camera(stack,195000)==195000 && MEM32(stack)==175000);
    GPWorldOptions maximum=selected;maximum.atmosphere_scale=100;assert(gp_world_options_configure(&maximum));
    camera_setup();assert(gp_world_camera(stack,195000)==8388608);
    assert(gp_world_traffic_far(0)==8388608 && gp_world_traffic_far(1)==2082151);
    assert(gp_world_options_configure(&selected));camera_setup();gp_world_camera(stack,195000);
    MEM32(0x53dff4)=range.cull;MEM32(0x53dff8)=range.cull*2;MEM32(0x53dffc)=range.fade*2;
    int32_t gap=(int32_t)range.gap*2,band=(int32_t)(range.cull-range.fade)*2-gap;
    assert(gp_world_fade(gap).quotient==0);
    assert(gp_world_fade(gap+band).quotient==16384);
    assert(gp_world_fade(gap+band/2).quotient>=8191 && gp_world_fade(gap+band/2).quotient<=8192);
}
static void division(void) {
    for(int32_t n=-200003;n<200003;n+=7919)for(int32_t f=1;f<=8192;f+=997) {
        int32_t z=31+(uint32_t)n%993;GPWorldDivision q=gp_world_projection(n,f,z);
        int64_t product=(int64_t)n*f;
        assert(q.quotient==(uint32_t)(product/z) && q.remainder==(uint32_t)(product%z));
    }
    GPWorldDivision q=gp_world_projection(INT32_MAX,8192,1);
    assert(q.quotient==(uint32_t)((int64_t)INT32_MAX*8192));
    assert(gp_world_projection(1,1,0).quotient==0);
    MEM32(0x800648)=8388608;q=gp_world_ratio(-1,65535);
    assert(q.quotient==(uint32_t)(((int64_t)8388608*256-1)/65535));
    MEM32(0x800648)=INT32_MAX;q=gp_world_ratio(0,1);assert(q.quotient==INT32_MAX && q.remainder==0);
    q=gp_world_ratio(0,0);assert(q.quotient==INT32_MAX);
}
static void tiles(void) {
    GPWorldTile cells[4097];memset(cells,0xa5,sizeof cells);GPWorldTile canary=cells[4096];
    assert(!gp_world_tiles_build(cells,4096,65,2,0,0,0,0));
    assert(!gp_world_tiles_build(cells,3,2,2,0,0,0,0));
    assert(gp_world_tiles_build(cells,4096,64,64,0,0,-1,-131073)==4096);
    assert(!memcmp(&canary,&cells[4096],sizeof canary));
    unsigned seen[64][64]={0};int64_t last=INT64_MAX;
    for(unsigned i=0;i<4096;++i) {
        int x=cells[i].x-1,z=cells[i].z-2;assert(x>=0 && x<64 && z>=0 && z<64);
        assert(!seen[z][x]++);int64_t d=llabs(cells[i].x)+llabs(cells[i].z);assert(d<=last);last=d;
    }
    MEM32(0x536024)=region;MEM32(region)=MEM32(region+4)=0;MEM8(region+12)=7;MEM8(region+13)=8;
    MEM32(camera+0x16)=2*131072;MEM32(camera+0x1a)=65536;MEM32(camera+0x1e)=3*131072;
    MEM32(0x536064)=grid;MEM16(grid+8)=7;MEM16(grid+10)=8;MEM8(frame-4)=0;
    gp_world_tiles_frame(camera,frame);assert(MEM32(0x536044)==56);
    assert(gp_world_tile_pass(1,1,1)==-1); /* Interior preserves original two passes. */
    MEM8(frame-4)=1;gp_world_tiles_frame(camera,frame);
    assert(gp_world_tile_pass(1,0,0)==1 && gp_world_tile_pass(2,0,0)==0);
    assert(gp_world_tile_pass(1,-1,0)==0 && gp_world_tile_pass(1,7,0)==0);
    // The OEM receives a new list even if it changed last frame's copy.
    GPWorldTile reference[56];
    memcpy(reference,hle_ptr(MEM32(0x53602c)),sizeof reference);
    memset(hle_ptr(MEM32(0x53602c)),0x5b,sizeof reference);
    gp_world_tiles_frame(camera,frame);
    assert(!memcmp(reference,hle_ptr(MEM32(0x53602c)),sizeof reference));
    MEM32(camera+0x16)-=131072;
    gp_world_tiles_frame(camera,frame);
    assert(gp_world_tiles_build(reference,56,7,8,(int32_t)MEM32(region),(int32_t)MEM32(region+4),
        (int32_t)MEM32(camera+0x16),(int32_t)MEM32(camera+0x1e))==56);
    assert(!memcmp(reference,hle_ptr(MEM32(0x53602c)),sizeof reference));
    MEM32(camera+0x16)+=131072;
}
static void object_and_grid(void) {
    int32_t camera_xyz[3]={-131073,12345,-22},point[3]={8388608,-123,4194304},out[3];
    gp_world_object_transform(point,camera_xyz,identity,out);
    for(unsigned j=0;j<3;++j)assert(out[j]==floor2((int64_t)point[j]-camera_xyz[j],4)*16);
    /* Signed16 aliasing is removed: a far object cannot wrap close to camera. */
    assert(out[0]>8388608);
    GPWorldVertex vertices[289];memset(vertices,0,sizeof vertices);uint32_t clamps=0,overflows=0;
    gp_world_grid_build(vertices,camera_xyz,identity,1,3,0,3000,2000,&clamps,&overflows);
    assert(!clamps && !overflows);
    for(unsigned row=0;row<17;++row)for(unsigned col=0;col<17;++col) {
        GPWorldVertex *v=&vertices[row*17+col];
        int32_t x=-131072+(int32_t)col*8192-camera_xyz[0];
        int32_t z=393216-(int32_t)row*8192-camera_xyz[2];
        assert(v->x==x && v->y==-camera_xyz[1] && v->z==z);
        assert(v->sx==(int16_t)(uint16_t)floor2((int64_t)3000*x/z,1));
        assert(v->sy==(int16_t)(uint16_t)floor2((int64_t)2000*v->y/z,1));
    }
    gp_world_grid_build(vertices,camera_xyz,identity,1,3,1500,3000,2000,&clamps,&overflows);
    assert(vertices[0].sx==0x7fff && vertices[288].sx==0x7fff && vertices[0].y==1500-camera_xyz[1]);
    gp_world_grid_build(vertices,camera_xyz,identity,1,-4,0,3000,2000,&clamps,&overflows);
    for(unsigned i=0;i<289;++i)assert(vertices[i].sx==0x7fff);
}
static void dome(void) {
    GPWorldTile panels[4096];
    assert(!gp_world_dome_build(panels,4096,0,65,8,0,0,131072,0,0,0));
    assert(!gp_world_dome_build(panels,4096,4,7,8,1,0,131072,0,0,0));
    assert(gp_world_dome_build(panels,4096,0,7,8,0,0,131073,0,0,0)==10);
    assert(gp_world_dome_build(panels,4096,4,7,8,0,0,131072,0,0,0)==30);
    MEM32(0x541d60)=camera;MEM32(0x541d58)=projection;MEM16(projection+0x10)=16384;
    MEM32(0x536028)=262144;
    uint32_t addresses[]={0x53dff0,0x53dff4,0x53dff8,0x53dffc,0x541d5c,0x800648,0x53dfec};
    uint32_t saved[7];for(unsigned i=0;i<7;++i){saved[i]=100+i;MEM32(addresses[i])=saved[i];}
    assert(gp_world_dome_begin()==0x11f);assert(!gp_world_options_configure(NULL));
    assert(MEM32(0x541d5c)==saved[1] && MEM32(0x800648)==saved[2]);
    assert(!gp_world_dome_begin()); /* Scope cannot overwrite saved render state. */
    uint32_t native=0x51df1c,p=gp_world_dome_list(frame,4,native);
    assert(p!=native && p>=0x900000 && MEM32(frame+0x5a)==30);
    gp_world_dome_end();for(unsigned i=0;i<7;++i)assert(MEM32(addresses[i])==saved[i]);
    assert(gp_world_dome_list(frame,4,native)==native);gp_world_dome_end();
    /* Lattice reveal (19 December 2026): the renderer's lattice scope follows
     * the dome scope; a reveal limit leaves out far panels and empty planes. */
    assert(dome_scope_state==0&&dome_scope_calls>=2);
    {   GPWorldTile all[4096],near[4096];const int32_t c=131072;
        /* 7 x 8 region at the origin, roof 131,072: 30 roof panels, walls one row. */
        const int32_t px=3*c+c/2,py=1000,pz=4*c+c/2;
        unsigned n=gp_world_dome_build(all,4096,4,7,8,0,0,c,px,py,pz);assert(n==30);
        assert(gp_world_dome_build_near(near,4096,4,7,8,0,0,c,px,py,pz,0,px,py,pz,1)==30&&!memcmp(all,near,30*sizeof *all));
        assert(gp_world_dome_build_near(near,4096,4,7,8,0,0,c,px,py,pz,4000000000u,px,py,pz,1)==30&&!memcmp(all,near,30*sizeof *all));
        /* Straight overhead is 130,072 away; the neighbours at least 145,650. */
        assert(gp_world_dome_build_near(near,4096,4,7,8,0,0,c,px,py,pz,131000,px,py,pz,1)==1);
        int found=0;for(unsigned i=0;i<n;i++)if(all[i].x==near[0].x&&all[i].z==near[0].z)found=1;
        assert(found&&near[0].x==0&&near[0].z==0); /* The roof cell straight above: offset (0, 0) from the camera cell. */
        assert(gp_world_dome_build_near(near,4096,4,7,8,0,0,c,px,py,pz,130000,px,py,pz,1)==0);
        /* The reveal's vertical stretch (W1: about 2): overhead counts as 260,144. */
        assert(gp_world_dome_build_near(near,4096,4,7,8,0,0,c,px,py,pz,261000,px,py,pz,2)==1);
        assert(gp_world_dome_build_near(near,4096,4,7,8,0,0,c,px,py,pz,260000,px,py,pz,2)==0);
        /* A wall's horizontal gap is not stretched: the z-max wall 10,000 away, row 0. */
        /* Planes 0 and 2: the z-max wall (z 917,504) and z-min wall (z 131,072). */
        const int32_t wz=917504-10000;
        assert(gp_world_dome_build_near(near,4096,0,7,8,0,0,c,px,py,wz,20000,px,py,wz,1)==1);
        assert(gp_world_dome_build_near(near,4096,0,7,8,0,0,c,px,py,wz,20000,px,py,wz,3)==1);
        assert(gp_world_dome_build_near(near,4096,2,7,8,0,0,c,px,py,wz,20000,px,py,wz,1)==0);
        assert(gp_world_dome_build_near(near,4096,1,7,8,0,0,c,6*c-5000,py,pz,6000,6*c-5000,py,pz,1)==1); /* x-max wall, 786,432. */
        assert(gp_world_dome_build_near(near,4096,3,7,8,0,0,c,6*c-5000,py,pz,6000,6*c-5000,py,pz,1)==0);
    }
    {   const int32_t away[3]={-50000000,0,-50000000};
        gp_world_dome_reveal(1000,away,2);assert(gp_world_dome_begin()==0x100);gp_world_dome_end();
        assert(gp_world_dome_begin()==0x11f);gp_world_dome_end(); /* Cleared with the scope. */
        gp_world_dome_reveal(4000000000u,away,2);assert(gp_world_dome_begin()==0x11f);gp_world_dome_end();
        gp_world_dome_reveal(1000,NULL,2);assert(gp_world_dome_begin()==0x11f);gp_world_dome_end();
        gp_world_dome_reveal(1000,away,0);assert(gp_world_dome_begin()==0x11f);gp_world_dome_end(); /* No valid stretch: skip nothing. */
    }
    assert(gp_world_options_configure(NULL));assert(!gp_world_dome_begin());
    assert(gp_world_traffic_cap()==14 && gp_world_traffic_table()==0x50084c);
}
/* Haze-Matched (19 December 2026): the published radius replaces the raw
 * camera range at the start of 0x49279C, and the Unlocked values come back. */
static void haze_matched(void) {
    GPWorldOptions o=GP_WORLD_OPTIONS_DEFAULT;o.draw_mode=GP_WORLD_UNLIMITED;o.haze_matched=1;
    assert(gp_world_options_configure(&o)&&gp_world_options_get().haze_matched==1);
    camera_setup();assert(gp_world_camera(stack,195000)==8388608&&MEM32(stack)==8368608);
    MEM32(0x53dfd4)=8388608;MEM32(0x53dfe8)=8368608;
    gp_world_range_frame();assert(MEM32(0x53dfd4)==8388608&&MEM32(0x53dfe8)==8368608); /* Nothing published. */
    gp_world_haze_match(900000);gp_world_range_frame();
    assert(MEM32(0x53dfd4)==900000&&MEM32(0x53dfe8)==880000&&gp_world_options_diagnostics().haze_matched_far==900000);
    gp_world_haze_match(0);gp_world_range_frame();assert(MEM32(0x53dfd4)==8388608&&MEM32(0x53dfe8)==8368608);
    gp_world_haze_match(200000);gp_world_range_frame();assert(MEM32(0x53dfd4)==8388608); /* Below Further's cull: refused. */
    gp_world_haze_match(8388608);gp_world_range_frame();assert(MEM32(0x53dfd4)==8388608); /* Not shorter: refused. */
    gp_world_haze_match(900000);gp_world_range_frame();assert(MEM32(0x53dfd4)==900000);
    o.haze_matched=0;assert(gp_world_options_configure(&o)); /* Configure puts the camera range back. */
    assert(MEM32(0x53dfd4)==8388608&&MEM32(0x53dfe8)==8368608);
    camera_setup();gp_world_camera(stack,195000);gp_world_haze_match(900000);gp_world_range_frame();
    assert(MEM32(0x53dfd4)==8388608); /* Full Unlocked ignores the radius. */
    assert(gp_world_options_configure(NULL));
}
int main(void) {
    gp_test_arena_begin(0xc00000);
    ranges();division();tiles();object_and_grid();dome();haze_matched();
    setenv("GP_DEMO_FILM_TRAFFIC","furthest",1);
    assert(gp_world_options_configure(NULL)&&gp_world_traffic_cap()==14);
    setenv("GP_DEMO_FILM","fixture",1);
    assert(gp_world_options_configure(NULL)&&gp_world_traffic_cap()==127);
    camera_setup();assert(gp_world_camera(stack,195000)==195000&&!gp_world_extended());
    assert(gp_world_traffic_far(0)==8388608&&gp_world_traffic_far(1)==2082151);
    unsetenv("GP_DEMO_FILM");unsetenv("GP_DEMO_FILM_TRAFFIC");
    gp_test_arena_end(0xc00000);
    puts("Native world options: ranges, projections, candidate order, dome scope, lattice reveal panels, Haze-Matched range and original mode passed");return 0;
}
