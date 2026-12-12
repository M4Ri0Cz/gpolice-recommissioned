#include "shadows/native_shadow_surfaces.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#ifdef _WIN32
#define setenv(name,value,overwrite) ((void)(overwrite), _putenv_s(name,value))
#define unsetenv(name) _putenv_s(name, "")
#endif
static gp_render_vertex vertex(const gp_native_shadow_camera *c,double x,double y,double z){
    double world[3]={x-c->position[0],y-c->position[1],z-c->position[2]},q[3]={0};
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)q[i]+=world[j]*c->matrix[j*3+i]/16384.;
    return (gp_render_vertex){.x=c->view.origin_x+c->focal_x*q[0]/q[2]/2,
        .y=c->view.origin_y-c->focal_y*q[1]/q[2]/2,.depth=1-16/q[2],.reciprocal_w=16/q[2]};
}
static void plane(gp_native_shadow_surfaces *s,const gp_native_shadow_camera *c,double y,double slope){
    gp_render_vertex v[]={vertex(c,-1000,y-1000*slope,-1000),vertex(c,1000,y+1000*slope,-1000),
        vertex(c,1000,y+1000*slope,1000),vertex(c,-1000,y-1000*slope,1000)};
    uint32_t idx[]={0,1,2,0,2,3};gp_native_shadow_surfaces_add(s,v,4,idx,6);
}
/* Paired unprojection must equal the one-vertex path bit for bit, including
 * rejected vertices: random cameras and vertices, plus special values. */
static uint64_t rng=0x9e3779b97f4a7c15ull;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return (uint32_t)(rng>>16);}
static float uniform(float low,float high){return low+(high-low)*(float)(next()&0xffffff)/16777216.f;}
static void paired_unprojection(void){
    static gp_render_vertex v[4099];size_t checked=0,kept=0;
    const float special[]={0.f,-0.f,-1.f,INFINITY,-INFINITY,NAN,1e-38f,1e-45f,3e38f,1e-7f};
    for(unsigned camera=0;camera<300;camera++){
        gp_native_shadow_camera c={.position={(int32_t)(next()%0x800000)-0x400000,(int32_t)(next()%40000)-20000,
            (int32_t)(next()%0x800000)-0x400000},.view={.origin_x=(int)(next()%1000),.origin_y=(int)(next()%800)},
            .focal_x=(int16_t)(50+next()%3000),.focal_y=(int16_t)(50+next()%3000)};
        for(unsigned i=0;i<9;i++)c.matrix[i]=(int16_t)((int)(next()%32768)-16384);
        for(size_t i=0;i<sizeof v/sizeof *v;i++){
            v[i].x=uniform(-4000,6000);v[i].y=uniform(-4000,6000);v[i].depth=uniform(0,1);
            unsigned kind=next()%16;
            v[i].reciprocal_w=kind<3?special[next()%10]:kind<15?uniform(1e-3f,2.f):uniform(-1e-3f,1e-3f);
            if(next()%64==0)v[i].x=next()%2?INFINITY:NAN;
        }
        size_t differ=gp_native_shadow_surfaces_unproject_check(&c,v,sizeof v/sizeof *v,&kept);
        if(differ==(size_t)-1)continue; /* singular camera matrix */
        assert(differ==0);checked+=sizeof v/sizeof *v;
    }
    assert(checked>100000&&kept>checked/2);
    printf("paired unprojection %s: %zu vertices identical, %zu of them usable\n",
        gp_native_shadow_surfaces_unproject_paired()?"active":"inactive",checked,kept);
}
/* Receiver thread (12 December 2026): the same random frames of steps, with
 * the worker and the inline oracle twin, and with every step inline, give the
 * same sets (the oracle aborts on any difference) and the same counts. */
static size_t receiver_frames(int threaded,size_t *counts,size_t frames){
    setenv("GP_RECEIVER_THREAD",threaded?"on":"off",1);setenv("GP_RECEIVER_ORACLE",threaded?"1":"0",1);
    assert(gp_native_shadow_surfaces_thread_configure()==threaded);
    gp_native_shadow_surfaces *scene=gp_native_shadow_surfaces_create_scene(),*player=gp_native_shadow_surfaces_create();
    assert(scene&&player);rng=0x5eed5eed12345ull;size_t faces=0;
    for(size_t f=0;f<frames;f++){
        gp_native_shadow_camera c={.position={(int32_t)(next()%20000)-10000,1000+(int32_t)(next()%3000),(int32_t)(next()%20000)-10000},
            .matrix={8192,0,0,0,0,-16384,0,12288,0},.focal_x=(int16_t)(200+next()%800),.focal_y=(int16_t)(200+next()%600),
            .view={.origin_x=320,.origin_y=240}};
        if(next()%7==0)c.matrix[0]=0; /* a singular camera: the sets stay invalid this frame */
        const int32_t caster[3]={c.position[0],0,c.position[2]};
        gp_native_shadow_surfaces_begin_scene(scene,&c);
        gp_native_shadow_surfaces_begin(player,&c,caster,next()%2?1e8:500.);
        gp_native_shadow_surfaces_exclude(player,next()%4);
        const unsigned n=next()%3000;
        for(unsigned i=0;i<n;i++){
            if(next()%16==0){gp_native_shadow_surfaces_owner(scene,next()%5);gp_native_shadow_surfaces_owner(player,next()%5);}
            const double x=(double)(next()%30000)-15000,z=(double)(next()%30000)-15000,y=(double)(next()%2000)-500,w=50+next()%900;
            gp_render_vertex v[5]={vertex(&c,x,y,z),vertex(&c,x+w,y+(next()%3?0:w/3),z),vertex(&c,x+w,y,z+w),vertex(&c,x,y,z+w),
                vertex(&c,x+w/2,y,z+w*1.5)};
            if(next()%32==0)v[next()%5].reciprocal_w=next()%2?NAN:-1.f;
            static const uint32_t quad[]={0,1,2,0,2,3,0,3,4};
            gp_native_shadow_surfaces *a=next()%3?scene:NULL,*b=next()%2?player:NULL;
            gp_native_shadow_surfaces_add_pair(a,b,v,3+next()%3,quad,3*(1+next()%3));
            faces+=a||b; /* with neither set the step does nothing and is not queued */
        }
        counts[2*f]=gp_native_shadow_surfaces_count(scene);counts[2*f+1]=gp_native_shadow_surfaces_count(player);
    }
    gp_native_shadow_surfaces_destroy(scene);gp_native_shadow_surfaces_destroy(player);
    uint64_t steps=0,queued=0,waits=0,compared=0;gp_native_shadow_surfaces_thread_counts(&steps,&queued,&waits,&compared);
    if(threaded&&!(queued==faces&&waits>0&&compared>=2*frames)){
        fprintf(stderr,"receiver thread: %llu faces queued of %zu, %llu waits, %llu sets compared in %zu frames\n",
            (unsigned long long)queued,faces,(unsigned long long)waits,(unsigned long long)compared,frames);
        abort();
    }
    gp_native_shadow_surfaces_thread_stop();
    unsetenv("GP_RECEIVER_THREAD");unsetenv("GP_RECEIVER_ORACLE");
    return faces;
}
static void receiver_thread(void){
    enum {FRAMES=120};static size_t inline_counts[2*FRAMES],thread_counts[2*FRAMES];
    const size_t faces=receiver_frames(0,inline_counts,FRAMES);
    assert(receiver_frames(1,thread_counts,FRAMES)==faces);
    size_t kept=0;
    for(size_t i=0;i<2*FRAMES;i++){assert(inline_counts[i]==thread_counts[i]);kept+=inline_counts[i];}
    assert(kept>10000);
    printf("receiver thread: %zu faces in %d frames give the same sets as inline (%zu receivers kept)\n",faces,FRAMES,kept);
}
int main(void){
    paired_unprojection();
    receiver_thread();
    gp_native_shadow_surfaces *s=gp_native_shadow_surfaces_create();assert(s);
    gp_native_shadow_camera c={.position={0,1000,0},.matrix={8192,0,0,0,0,-16384,0,12288,0},
        .view={.origin_x=100,.origin_y=100},.focal_x=200,.focal_y=200};
    int32_t caster[]={0,500,0},ray[]={0,1000,0};GPShadowReceiverHit hit;
    gp_native_shadow_surfaces_begin(s,&c,caster,250);
    plane(s,&c,0,0);plane(s,&c,500,0); /* Caster is above the receiving ceiling. */
    assert(gp_native_shadow_surfaces_count(s)==2);
    assert(gp_native_shadow_surfaces_query(s,ray,2000,&hit)&&hit.y==0&&hit.normal[1]==16384);
    GPShadowMask mask={.x=-8192,.z=-8192};
    for(unsigned i=0;i<65*65;i++)mask.alpha[i]=255;
    GPShadowReceiverTriangle triangles[4096];size_t count=0;
    assert(gp_native_shadow_surfaces_mesh(s,&mask,250,triangles,4096,&count)&&count>0);
    double area=0;
    for(size_t i=0;i<count;i++){
        const int32_t *a=triangles[i].v[0].xyz,*b=triangles[i].v[1].xyz,*d=triangles[i].v[2].xyz;
        area+=fabs(((double)b[0]-a[0])*(d[2]-a[2])-((double)b[2]-a[2])*(d[0]-a[0]))/2;
        for(unsigned j=0;j<3;j++)assert(triangles[i].v[j].xyz[1]==2&&triangles[i].v[j].alpha==250);
    }
    assert(fabs(area-4000000)<1); /* No missing bands at mask cells/triangle joins. */
    assert(!gp_native_shadow_surfaces_mesh(s,&mask,250,triangles,1,&count)&&count==0);
    plane(s,&c,100,.1);ray[0]=500;
    assert(gp_native_shadow_surfaces_query(s,ray,2000,&hit)&&hit.y==150);
    assert(!gp_native_shadow_surfaces_query(s,ray,500,&hit));
    ray[0]=2000;assert(!gp_native_shadow_surfaces_query(s,ray,2000,&hit));
    gp_native_shadow_surfaces_begin(s,&c,caster,250);
    assert(!gp_native_shadow_surfaces_count(s));
    /* A steep building bevel (80.5 degrees) used to be rejected at 60. */
    c.position[1]=10000;
    gp_native_shadow_surfaces_begin(s,&c,caster,7000);
    plane(s,&c,0,6);
    assert(gp_native_shadow_surfaces_count(s)==2);
    assert(gp_native_shadow_surfaces_mesh(s,&mask,250,triangles,4096,&count)&&count>0);
    for(size_t i=0;i<count;i++)for(unsigned j=0;j<3;j++)
        assert(abs(triangles[i].v[j].xyz[1]-2-6*triangles[i].v[j].xyz[0])<=4);
    gp_native_shadow_surfaces_begin(s,&c,caster,7000);
    gp_render_vertex wall[]={vertex(&c,100,-1000,-1000),vertex(&c,100,1000,-1000),
        vertex(&c,100,1000,1000),vertex(&c,100,-1000,1000)};
    const uint32_t wi[]={0,1,2,0,2,3};
    gp_native_shadow_surfaces_add(s,wall,4,wi,6);
    assert(gp_native_shadow_surfaces_count(s)==0); /* Downward rays are parallel. */
    gp_native_shadow_surfaces_begin(s,&c,caster,250);
    for(unsigned i=0;i<2049;i++)plane(s,&c,0,0);
    ray[0]=0;assert(!gp_native_shadow_surfaces_query(s,ray,2000,&hit));
    gp_native_shadow_surfaces_destroy(s);
    puts("Rendered receiver planes, scaled inverse camera, slope, caster exclusion and bounded overflow pass");
}
