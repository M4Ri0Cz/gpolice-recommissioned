#ifndef _GNU_SOURCE
#define _GNU_SOURCE /* pthread_setname_np */
#endif
#include "native_shadow_surfaces.h"
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#if defined(__SSE__)
#include <xmmintrin.h>
#endif
#if defined(__SSE2_MATH__)
#include <emmintrin.h>
#endif
/* Only opaque, nonvertical triangles near the current caster are retained.
 * Unproject the submitted RHW/XY, so receiver planes match the visible mesh,
 * including its original fixed-point transform and projection rounding. */
enum { CAPACITY=4096 };
enum { GRID_BUCKETS=4096,GRID_ENTRIES=131072,GRID_CELL=8192,SCENE_CAPACITY=32768 };
typedef struct {int x,z,next;uint32_t surface;} GridEntry;
typedef struct {
    int heads[GRID_BUCKETS];
    GridEntry entries[GRID_ENTRIES];
    uint32_t large[SCENE_CAPACITY];
    size_t count,large_count;
} Grid;
enum { FIRST_FRAGMENTS=512,FIRST_VERTICES=16 };
typedef struct {double p[3];} FirstPoint;
typedef struct {unsigned count;FirstPoint v[FIRST_VERTICES];} FirstPolygon;
typedef struct {
    unsigned candidates[SCENE_CAPACITY];
    FirstPolygon fragments[2][FIRST_FRAGMENTS];
} FirstScratch;
typedef struct {double p[3][3],normal[3],area,minx,maxx,minz,maxz,miny,maxy;uint32_t owner;float screen[3][4];} Surface;
struct gp_native_shadow_surfaces {
    gp_native_shadow_camera camera;
    double inverse[3][3],ceiling,x,z,radius;
    size_t count,capacity;int valid,overflow;
    uint32_t owner,excluded;
    Grid *grid;int indexed;
    FirstScratch *first;
    gp_native_shadow_surfaces *twin; /* GP_RECEIVER_ORACLE: the same steps, run inline */
    int is_twin;
    uint32_t queued_owner;           /* the game thread's copy of owner after every queued step */
    Surface surfaces[];
};
static void drain(void);
static void oracle_register(gp_native_shadow_surfaces *s,int add);
static int oracle_on(void);
static gp_native_shadow_surfaces *create_plain(size_t capacity){
    gp_native_shadow_surfaces *s=calloc(1,sizeof *s+capacity*sizeof(Surface));
    if(s){
        s->capacity=capacity;s->first=malloc(sizeof *s->first);
        if(!s->first){free(s);return NULL;}
    }
    return s;
}
static void destroy_plain(gp_native_shadow_surfaces *s){if(s){free(s->grid);free(s->first);}free(s);}
static gp_native_shadow_surfaces *create(size_t capacity){
    gp_native_shadow_surfaces *s=create_plain(capacity);
    if(s&&oracle_on()){
        s->twin=create_plain(capacity);
        if(!s->twin){destroy_plain(s);return NULL;}
        s->twin->is_twin=1;oracle_register(s,1);
    }
    return s;
}
gp_native_shadow_surfaces *gp_native_shadow_surfaces_create(void){return create(CAPACITY);}
gp_native_shadow_surfaces *gp_native_shadow_surfaces_create_scene(void){
    gp_native_shadow_surfaces *s=create(SCENE_CAPACITY);
    if(s)s->grid=malloc(sizeof *s->grid); /* Optional acceleration only. */
    return s;
}
void gp_native_shadow_surfaces_destroy(gp_native_shadow_surfaces *s){
    drain();
    if(s&&s->twin){oracle_register(s,0);destroy_plain(s->twin);}
    destroy_plain(s);
}
static void begin_now(gp_native_shadow_surfaces *s,
    const gp_native_shadow_camera *c,const int32_t caster[3],double ceiling){
    if(!s)return;
    s->count=0;s->valid=s->overflow=s->indexed=0;
    s->owner=s->excluded=0;
    if(!c||!caster||!isfinite(ceiling)||c->focal_x<=0||c->focal_y<=0)return;
    double a[3][3],co[3][3];
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)a[i][j]=c->matrix[j*3+i]/16384.;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)
        co[i][j]=a[(i+1)%3][(j+1)%3]*a[(i+2)%3][(j+2)%3]-a[(i+1)%3][(j+2)%3]*a[(i+2)%3][(j+1)%3];
    double determinant=a[0][0]*co[0][0]+a[0][1]*co[0][1]+a[0][2]*co[0][2];
    if(!isfinite(determinant)||fabs(determinant)<1e-8)return;
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)s->inverse[i][j]=co[j][i]/determinant;
    s->camera=*c;s->ceiling=ceiling;s->x=caster[0];s->z=caster[2];s->radius=16000;s->valid=1;
}
static void begin_scene_now(gp_native_shadow_surfaces *s,const gp_native_shadow_camera *c){
    const int32_t origin[3]={0};
    begin_now(s,c,origin,1e8);
    if(s)s->radius=1e8;
}
static void owner_now(gp_native_shadow_surfaces *s,uint32_t owner){if(s)s->owner=owner;}
static void exclude_now(gp_native_shadow_surfaces *s,uint32_t owner){if(s)s->excluded=owner;}
static int unproject(const gp_native_shadow_surfaces *s,const gp_render_vertex *v,double p[3]){
    if(!isfinite(v->reciprocal_w)||v->reciprocal_w<=0)return 0;
    double z=16./v->reciprocal_w;
    double q[3]={(v->x-s->camera.view.origin_x)*2.*z/s->camera.focal_x,
        (s->camera.view.origin_y-v->y)*2.*z/s->camera.focal_y,z};
    for(unsigned i=0;i<3;i++){
        p[i]=s->camera.position[i];
        for(unsigned j=0;j<3;j++)p[i]+=s->inverse[i][j]*q[j];
        if(!isfinite(p[i])||fabs(p[i])>0x700000)return 0;
    }
    return 1;
}
/* Unproject every vertex of a face, two at a time where the target's double
 * maths is SSE2 (x86-64, and the i686 build's -mfpmath=sse). Each lane
 * performs unproject()'s IEEE operations in the same order on the same
 * operands, so every coordinate and usable flag is bit-identical
 * (10 December 2026). The receiver test compares both on random cameras. */
static void unproject_all(const gp_native_shadow_surfaces *s,const gp_render_vertex *v,size_t n,
    double (*points)[3],unsigned char *usable){
    size_t i=0;
#if defined(__SSE2_MATH__)
    const float ox=(float)s->camera.view.origin_x,oy=(float)s->camera.view.origin_y;
    const __m128d sixteen=_mm_set1_pd(16.),fx=_mm_set1_pd((double)s->camera.focal_x),
        fy=_mm_set1_pd((double)s->camera.focal_y),limit=_mm_set1_pd((double)0x700000),sign=_mm_set1_pd(-0.);
    __m128d position[3],inverse[3][3];
    for(unsigned k=0;k<3;k++){
        position[k]=_mm_set1_pd((double)s->camera.position[k]);
        for(unsigned j=0;j<3;j++)inverse[k][j]=_mm_set1_pd(s->inverse[k][j]);
    }
    for(;i+1<n;i+=2){
        const gp_render_vertex *a=v+i,*b=v+i+1;
        /* Lane 0 is vertex i, lane 1 vertex i+1. Float differences first,
         * as in unproject(); doubling by addition equals multiplying by 2. */
        __m128d z=_mm_div_pd(sixteen,_mm_set_pd((double)b->reciprocal_w,(double)a->reciprocal_w));
        __m128d dx=_mm_set_pd((double)(b->x-ox),(double)(a->x-ox));
        __m128d dy=_mm_set_pd((double)(oy-b->y),(double)(oy-a->y));
        __m128d q0=_mm_div_pd(_mm_mul_pd(_mm_add_pd(dx,dx),z),fx);
        __m128d q1=_mm_div_pd(_mm_mul_pd(_mm_add_pd(dy,dy),z),fy);
        int inside=3;
        for(unsigned k=0;k<3;k++){
            __m128d p=_mm_add_pd(position[k],_mm_mul_pd(inverse[k][0],q0));
            p=_mm_add_pd(p,_mm_mul_pd(inverse[k][1],q1));
            p=_mm_add_pd(p,_mm_mul_pd(inverse[k][2],z));
            _mm_storel_pd(&points[i][k],p);_mm_storeh_pd(&points[i+1][k],p);
            /* Ordered |p| <= limit: false for NaN and infinity, as the
             * scalar isfinite and magnitude tests. */
            inside&=_mm_movemask_pd(_mm_cmple_pd(_mm_andnot_pd(sign,p),limit));
        }
        usable[i]=(unsigned char)((inside&1)&&isfinite(a->reciprocal_w)&&a->reciprocal_w>0);
        usable[i+1]=(unsigned char)((inside&2)&&isfinite(b->reciprocal_w)&&b->reciprocal_w>0);
    }
#endif
    for(;i<n;i++)usable[i]=(unsigned char)unproject(s,&v[i],points[i]);
}
int gp_native_shadow_surfaces_unproject_paired(void){
#if defined(__SSE2_MATH__)
    return 1;
#else
    return 0;
#endif
}
size_t gp_native_shadow_surfaces_unproject_check(const gp_native_shadow_camera *c,const gp_render_vertex *v,size_t n,size_t *kept){
    gp_native_shadow_surfaces *s=create_plain(1);if(!s)return (size_t)-1;
    const int32_t origin[3]={0};begin_now(s,c,origin,0);
    size_t differ=s->valid?0:(size_t)-1;
    double batch[256][3],one[3];unsigned char usable[256];
    for(size_t first=0;s->valid&&first<n;first+=256){
        size_t m=n-first<256?n-first:256;
        unproject_all(s,v+first,m,batch,usable);
        for(size_t i=0;i<m;i++){
            int u=unproject(s,v+first+i,one);if(kept)*kept+=(size_t)u;
            if(u!=usable[i]||(u&&memcmp(one,batch[i],sizeof one)))differ++;
        }
    }
    destroy_plain(s);return differ;
}
static void add_pair_now(gp_native_shadow_surfaces *s,gp_native_shadow_surfaces *other,
    const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t count);
static int eligible(const gp_native_shadow_surfaces *s,double minx,double maxx,double minz,double maxz,double miny){
    return s&&s->valid&&!s->overflow&&miny<s->ceiling&&
        maxx>=s->x-s->radius&&minx<=s->x+s->radius&&
        maxz>=s->z-s->radius&&minz<=s->z+s->radius;
}
/* Receiver triangles kept since start-up, for the GPU-resident world survey
 * (docs/GPU-RESIDENT-GEOMETRY.md, stage A0). Read only by that survey. */
static uint64_t retained_total;
uint64_t gp_native_shadow_surfaces_retained_total(void){drain();return retained_total;}
static void retain(gp_native_shadow_surfaces *s,const Surface *t){
    if(!s->is_twin)retained_total++;
    if(s->count==s->capacity){s->count=0;s->overflow=1;return;}
    s->surfaces[s->count]=*t;s->surfaces[s->count++].owner=s->owner;s->indexed=0;
}
static void add_pair_now(gp_native_shadow_surfaces *s,gp_native_shadow_surfaces *other,
    const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t count){
    if(!s||!s->valid||s->overflow){s=other;other=NULL;}
    if(!s||!s->valid||s->overflow||!v||!idx)return;
    if(other==s)other=NULL;
    if(other&&other->valid&&!other->overflow&&
       (memcmp(s->camera.position,other->camera.position,sizeof s->camera.position)||
        memcmp(s->camera.matrix,other->camera.matrix,sizeof s->camera.matrix)||
        s->camera.focal_x!=other->camera.focal_x||s->camera.focal_y!=other->camera.focal_y||
        s->camera.view.origin_x!=other->camera.view.origin_x||s->camera.view.origin_y!=other->camera.view.origin_y)){
        add_pair_now(other,NULL,v,n,idx,count);other=NULL;
    }
    /* World callbacks submit bounded faces, commonly quads. Reuse each
     * unprojection across their fan triangles. */
    double points[256][3];unsigned char usable[256];
    if(n>256)return;
    unproject_all(s,v,n,points,usable);
    Surface scratch;
    for(size_t i=0;i+2<count;i+=3){
        /* Third pass, 10 December 2026: bounds, eligibility and the vertical
         * test read the unprojected points in place, and only an accepted
         * triangle writes its record (the next free slot when the primary
         * collector has room, as before). The values and their order of
         * computation are unchanged; a rejected triangle writes nothing. */
        const double *q[3];int valid=1;
        for(unsigned j=0;j<3;j++){
            if(idx[i+j]>=n||!usable[idx[i+j]]){valid=0;break;}
            q[j]=points[idx[i+j]];
        }
        if(!valid)continue;
        double minx=q[0][0],maxx=minx,minz=q[0][2],maxz=minz,miny=q[0][1],maxy=miny;
        for(unsigned j=1;j<3;j++){
            /* unproject already proved every coordinate finite. Comparisons
             * avoid libm calls without changing any bound or vertex value. */
            if(q[j][0]<minx)minx=q[j][0];
            if(q[j][0]>maxx)maxx=q[j][0];
            if(q[j][2]<minz)minz=q[j][2];
            if(q[j][2]>maxz)maxz=q[j][2];
            if(q[j][1]<miny)miny=q[j][1];
            if(q[j][1]>maxy)maxy=q[j][1];
        }
        int first=eligible(s,minx,maxx,minz,maxz,miny),second=eligible(other,minx,maxx,minz,maxz,miny);
        if(!first&&!second)continue;
        double a[3],b[3],normal[3];
        for(unsigned j=0;j<3;j++){a[j]=q[1][j]-q[0][j];b[j]=q[2][j]-q[0][j];}
        for(unsigned j=0;j<3;j++)normal[j]=a[(j+1)%3]*b[(j+2)%3]-a[(j+2)%3]*b[(j+1)%3];
        double length=sqrt(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
        if(length<1e-6||fabs(normal[1])<length*1e-4)continue;
        Surface *t=s->count<s->capacity?&s->surfaces[s->count]:&scratch;
        for(unsigned j=0;j<3;j++){
            memcpy(t->p[j],q[j],sizeof t->p[j]);
            const gp_render_vertex *original=&v[idx[i+j]];
            t->screen[j][0]=original->x;t->screen[j][1]=original->y;
            t->screen[j][2]=original->depth;t->screen[j][3]=original->reciprocal_w;
        }
        t->minx=minx;t->maxx=maxx;t->minz=minz;t->maxz=maxz;t->miny=miny;t->maxy=maxy;
        t->area=-normal[1];
        double sign=normal[1]<0?-1:1;
        for(unsigned j=0;j<3;j++)t->normal[j]=normal[j]*(sign/length);
        t->owner=0;
        if(second)retain(other,t);
        if(first){
            if(t==&s->surfaces[s->count]){s->surfaces[s->count++].owner=s->owner;s->indexed=0;}
            else retain(s,t);
        }
    }
}
static unsigned bucket(int x,int z){
    return ((uint32_t)x*73856093u^(uint32_t)z*19349663u)&(GRID_BUCKETS-1);
}
/* Retained receiver coordinates are finite and bounded by unproject().
 * Truncation followed by one signed-boundary correction is exact on i686
 * as well as x86-64, including points on a negative cell boundary. */
static int receiver_cell(double coordinate){
    const double cell=coordinate/GRID_CELL;
    const int truncated=(int)cell;
    return truncated-(cell<truncated);
}
void gp_native_shadow_surfaces_index(gp_native_shadow_surfaces *s){drain();
    if(!s||s->indexed||!s->valid||s->overflow||!s->grid||s->count<128)return;
    Grid *g=s->grid;g->count=g->large_count=0;
    for(unsigned i=0;i<GRID_BUCKETS;i++)g->heads[i]=-1;
    for(size_t i=0;i<s->count;i++){
        const Surface *t=&s->surfaces[i];
        int x0=receiver_cell(t->minx),x1=receiver_cell(t->maxx);
        int z0=receiver_cell(t->minz),z1=receiver_cell(t->maxz);
        if((int64_t)(x1-x0+1)*(z1-z0+1)>64){g->large[g->large_count++]=(uint32_t)i;continue;}
        for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){
            if(g->count==GRID_ENTRIES)return; /* Leave the original scan active. */
            unsigned b=bucket(x,z);
            g->entries[g->count]=(GridEntry){x,z,g->heads[b],(uint32_t)i};
            g->heads[b]=(int)g->count++;
        }
    }
    s->indexed=1;
}
size_t gp_native_shadow_surfaces_count(const gp_native_shadow_surfaces *s){drain();return s?s->count:0;}
int gp_native_shadow_surfaces_query(void *opaque,const int32_t origin[3],uint32_t distance,GPShadowReceiverHit *hit){drain();
    gp_native_shadow_surfaces *s=opaque;
    if(!s||!s->valid||s->overflow||!origin||!hit)return 0;
    double highest=-INFINITY;const Surface *best=NULL;
    for(size_t i=0;i<s->count;i++){
        const Surface *t=&s->surfaces[i];double x=origin[0],z=origin[2];
        if(s->excluded&&t->owner==s->excluded)continue;
        if(x<t->minx||x>t->maxx||z<t->minz||z>t->maxz)continue;
        double dx=x-t->p[0][0],dz=z-t->p[0][2];
        double u=(dx*(t->p[2][2]-t->p[0][2])-dz*(t->p[2][0]-t->p[0][0]))/t->area;
        double v=((t->p[1][0]-t->p[0][0])*dz-(t->p[1][2]-t->p[0][2])*dx)/t->area;
        if(u<-.000001||v<-.000001||u+v>1.000001)continue;
        double y=t->p[0][1]+u*(t->p[1][1]-t->p[0][1])+v*(t->p[2][1]-t->p[0][1]);
        if(y>=s->ceiling||y>origin[1]||origin[1]-y>distance||y<=highest)continue;
        highest=y;best=t;
    }
    if(!best)return 0;
    hit->y=(int32_t)lround(highest);
    for(unsigned j=0;j<3;j++)hit->normal[j]=(int16_t)lround(best->normal[j]*16384.);
    return 1;
}

/* Clip each visible receiver to the mask cells instead of sampling a surface
 * discontinuity and dropping a whole cell. Depth testing selects the visible
 * receiver where projected layers overlap. */
typedef struct {double p[3];} ClipPoint;
static unsigned clip(const ClipPoint *in,unsigned n,ClipPoint *out,unsigned axis,double edge,int greater){
    unsigned used=0;
    for(unsigned i=0;i<n;i++){
        const ClipPoint *a=&in[i],*b=&in[(i+1)%n];
        int ia=greater?a->p[axis]>=edge:a->p[axis]<=edge;
        int ib=greater?b->p[axis]>=edge:b->p[axis]<=edge;
        if(ia)out[used++]=*a;
        if(ia!=ib){double t=(edge-a->p[axis])/(b->p[axis]-a->p[axis]);
            ClipPoint p;for(unsigned j=0;j<3;j++)p.p[j]=a->p[j]+t*(b->p[j]-a->p[j]);
            p.p[axis]=edge;out[used++]=p;
        }
    }
    return used;
}
int gp_native_shadow_surfaces_mesh(const gp_native_shadow_surfaces *s,const GPShadowMask *mask,unsigned opacity,
    GPShadowReceiverTriangle *out,size_t capacity,size_t *count){drain();
    if(count)*count=0;
    if(!s||!s->valid||s->overflow||!mask||opacity>255||!out||!count)return 0;
    size_t used=0;
    for(size_t i=0;i<s->count;i++){
        const Surface *t=&s->surfaces[i];
        int x0=(int)fmax(0,floor((t->minx-mask->x)/GP_SHADOW_MASK_STEP));
        int x1=(int)fmin(63,floor((t->maxx-mask->x)/GP_SHADOW_MASK_STEP));
        int z0=(int)fmax(0,floor((t->minz-mask->z)/GP_SHADOW_MASK_STEP));
        int z1=(int)fmin(63,floor((t->maxz-mask->z)/GP_SHADOW_MASK_STEP));
        for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){
            const uint8_t *a=&mask->alpha[z*GP_SHADOW_MASK_SIDE+x];
            if(!(a[0]|a[1]|a[65]|a[66]))continue;
            double left=mask->x+x*GP_SHADOW_MASK_STEP,top=mask->z+z*GP_SHADOW_MASK_STEP;
            ClipPoint p[12],q[12];for(unsigned j=0;j<3;j++)memcpy(p[j].p,t->p[j],sizeof p[j].p);
            unsigned n=clip(p,3,q,0,left,1);
            n=clip(q,n,p,0,left+GP_SHADOW_MASK_STEP,0);
            n=clip(p,n,q,2,top,1);
            n=clip(q,n,p,2,top+GP_SHADOW_MASK_STEP,0);
            n=clip(p,n,q,1,s->ceiling-1,0);
            if(n<3)continue;
            GPShadowReceiverVertex vertices[12];
            for(unsigned j=0;j<n;j++){
                double u=fmax(0,fmin(1,(q[j].p[0]-left)/GP_SHADOW_MASK_STEP));
                double v=fmax(0,fmin(1,(q[j].p[2]-top)/GP_SHADOW_MASK_STEP));
                double alpha=(1-v)*((1-u)*a[0]+u*a[1])+v*((1-u)*a[65]+u*a[66]);
                for(unsigned k=0;k<3;k++)vertices[j].xyz[k]=(int32_t)lround(q[j].p[k]);
                vertices[j].xyz[1]+=2;
                vertices[j].alpha=(uint8_t)lround(alpha*opacity/255.);
            }
            for(unsigned j=1;j+1<n;j++){
                const int32_t *a0=vertices[0].xyz,*b=vertices[j].xyz,*c=vertices[j+1].xyz;
                double area=((double)b[0]-a0[0])*(c[2]-a0[2])-((double)b[2]-a0[2])*(c[0]-a0[0]);
                if(fabs(area)<1)continue;
                if(used==capacity)return 0;
                out[used++]=(GPShadowReceiverTriangle){{vertices[0],vertices[j],vertices[j+1]}};
            }
        }
    }
    *count=used;return 1;
}

int gp_native_shadow_surfaces_silhouette(const gp_native_shadow_surfaces *s,const GPShadowSilhouette *shape,
    unsigned opacity,GPShadowReceiverTriangle *out,size_t capacity,size_t *count){drain();
    return gp_native_shadow_surfaces_receive(s,shape,s?s->ceiling:0,opacity,out,capacity,count);
}
static int surface_candidates(const gp_native_shadow_surfaces *s,double minx,double maxx,
    double minz,double maxz,uint64_t candidates[SCENE_CAPACITY/64]){
    int indexed=0;
    if(s->indexed&&isfinite(minx)&&isfinite(maxx)&&isfinite(minz)&&isfinite(maxz)&&
       fabs(minx)<1e8&&fabs(maxx)<1e8&&fabs(minz)<1e8&&fabs(maxz)<1e8){
        int x0=(int)floor(minx/GRID_CELL),x1=(int)floor(maxx/GRID_CELL);
        int z0=(int)floor(minz/GRID_CELL),z1=(int)floor(maxz/GRID_CELL);
        if((int64_t)(x1-x0+1)*(z1-z0+1)<=256){
            const Grid *g=s->grid;indexed=1;
            for(size_t j=0;j<g->large_count;j++){unsigned i=g->large[j];candidates[i/64]|=UINT64_C(1)<<(i%64);}
            for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++)
                for(int j=g->heads[bucket(x,z)];j>=0;j=g->entries[j].next){
                    const GridEntry *e=&g->entries[j];
                    if(e->x==x&&e->z==z)candidates[e->surface/64]|=UINT64_C(1)<<(e->surface%64);
                }
        }
    }
    return indexed;
}
int gp_native_shadow_surfaces_overlap(gp_native_shadow_surfaces *s,double minx,double maxx,
    double minz,double maxz,double ceiling){drain();
    if(!s||!s->valid||s->overflow)return 0;
    gp_native_shadow_surfaces_index(s);
    uint64_t candidates[SCENE_CAPACITY/64]={0};
    int indexed=surface_candidates(s,minx,maxx,minz,maxz,candidates);
    for(size_t i=0;i<s->count;i++){
        if(indexed){
            if(!candidates[i/64]){i=(i/64+1)*64-1;continue;}
            if(!(candidates[i/64]&(UINT64_C(1)<<(i%64))))continue;
        }
        const Surface *t=s->surfaces+i;
        if(t->maxx<minx||t->minx>maxx||t->maxz<minz||t->minz>maxz)continue;
        if(t->p[0][1]<ceiling||t->p[1][1]<ceiling||t->p[2][1]<ceiling)return 1;
    }
    return 0;
}
int gp_native_shadow_surfaces_receive(const gp_native_shadow_surfaces *s,const GPShadowSilhouette *shape,
    double ceiling,unsigned opacity,GPShadowReceiverTriangle *out,size_t capacity,size_t *count){drain();
    if(count)*count=0;
    if(!s||!s->valid||s->overflow||!shape||!out||!count||opacity>255)return 0;
    size_t used=0;
    double minx=INFINITY,maxx=-INFINITY,minz=INFINITY,maxz=-INFINITY;
    for(size_t i=0;i<shape->count;i++)for(unsigned j=0;j<4;j++){
        minx=fmin(minx,shape->pieces[i].p[j][0]);maxx=fmax(maxx,shape->pieces[i].p[j][0]);
        minz=fmin(minz,shape->pieces[i].p[j][1]);maxz=fmax(maxz,shape->pieces[i].p[j][1]);
    }
    uint64_t candidates[SCENE_CAPACITY/64]={0};
    int indexed=shape->count&&surface_candidates(s,minx,maxx,minz,maxz,candidates);
    /* Iterate in the same order as the original scan, including shared-cell
     * deduplication. Broad-phase acceleration cannot alter blending or joins. */
    for(size_t i=0;i<s->count;i++){
        if(indexed){
            if(!candidates[i/64]){i=(i/64+1)*64-1;continue;}
            if(!(candidates[i/64]&(UINT64_C(1)<<(i%64))))continue;
        }
        const Surface *t=&s->surfaces[i];
        if(t->maxx<minx||t->minx>maxx||t->maxz<minz||t->minz>maxz)continue;
        if(!gp_shadow_silhouette_receive(shape,t->p,ceiling-1,2,opacity,out,capacity,&used))return 0;
    }
    *count=used;return 1;
}

/* Subtract only the part of each higher triangle between this receiver and
 * the caster. Camera depth alone cannot stop a shadow passing through a roof
 * onto a lower surface that is also visible from the side. */
static double first_area(const FirstPolygon *p){
    double area=0;
    for(unsigned j=1;j+1<p->count;j++)
        area+=(p->v[j].p[0]-p->v[0].p[0])*(p->v[j+1].p[2]-p->v[0].p[2])-
              (p->v[j].p[2]-p->v[0].p[2])*(p->v[j+1].p[0]-p->v[0].p[0]);
    return fabs(area);
}
static int first_clip(const FirstPolygon *in,FirstPolygon *out,const double plane[4],int inside){
    out->count=0;double sign=inside?1:-1;
    for(unsigned i=0;i<in->count;i++){
        const FirstPoint *a=in->v+i,*b=in->v+(i+1)%in->count;
        double da=plane[3],db=plane[3];
        for(unsigned k=0;k<3;k++){da+=a->p[k]*plane[k];db+=b->p[k]*plane[k];}
        da*=sign;db*=sign;int ia=da>=0,ib=db>=0;
        if(ia){if(out->count==FIRST_VERTICES)return 0;out->v[out->count++]=*a;}
        if(ia!=ib){
            if(out->count==FIRST_VERTICES)return 0;
            double t=da/(da-db);
            for(unsigned k=0;k<3;k++)out->v[out->count].p[k]=a->p[k]+t*(b->p[k]-a->p[k]);
            out->count++;
        }
    }
    return 1;
}
static int first_keep(FirstPolygon *out,size_t *count,const FirstPolygon *p){
    if(p->count<3||first_area(p)<1e-5)return 1;
    if(*count==FIRST_FRAGMENTS)return 0;
    out[(*count)++]=*p;return 1;
}
static int first_subtract(const FirstPolygon *in,const double planes[5][4],
    FirstPolygon *out,size_t *count){
    FirstPolygon remaining=*in,next,intersection=*in;
    /* Do not fragment a receiver when the projected triangle has no overlap. */
    for(unsigned i=0;i<5&&intersection.count>=3;i++){
        if(!first_clip(&intersection,&next,planes[i],1))return 0;
        intersection=next;
    }
    if(intersection.count<3||first_area(&intersection)<1e-5)return first_keep(out,count,in);
    for(unsigned i=0;i<5&&remaining.count>=3;i++){
        if(!first_clip(&remaining,&next,planes[i],0)||!first_keep(out,count,&next))return 0;
        if(!first_clip(&remaining,&next,planes[i],1))return 0;
        remaining=next;
    }
    return 1;
}
int gp_native_shadow_surfaces_receive_first(const gp_native_shadow_surfaces *s,
    const GPShadowSilhouette *shape,double ceiling,unsigned opacity,
    GPShadowReceiverTriangle *out,size_t capacity,size_t *count){drain();
    if(count)*count=0;
    if(!s||!s->valid||s->overflow||!s->first||!shape||!out||!count||opacity>255||
       shape->count>GP_SILHOUETTE_PIECES||!isfinite(ceiling))return 0;
    if(!shape->count||!opacity)return 1;
    double minx=INFINITY,maxx=-INFINITY,minz=INFINITY,maxz=-INFINITY;
    for(size_t i=0;i<shape->count;i++)for(unsigned j=0;j<4;j++){
        minx=fmin(minx,shape->pieces[i].p[j][0]);maxx=fmax(maxx,shape->pieces[i].p[j][0]);
        minz=fmin(minz,shape->pieces[i].p[j][1]);maxz=fmax(maxz,shape->pieces[i].p[j][1]);
    }
    uint64_t bits[SCENE_CAPACITY/64]={0};
    int indexed=surface_candidates(s,minx,maxx,minz,maxz,bits);
    FirstScratch *scratch=s->first;size_t candidates=0,used=0;
    for(size_t i=0;i<s->count;i++){
        if(indexed){
            if(!bits[i/64]){i=(i/64+1)*64-1;continue;}
            if(!(bits[i/64]&(UINT64_C(1)<<(i%64))))continue;
        }
        const Surface *t=s->surfaces+i;
        if((s->excluded&&t->owner==s->excluded)||t->miny>=ceiling-1||
           t->maxx<minx||t->minx>maxx||t->maxz<minz||t->minz>maxz)continue;
        scratch->candidates[candidates++]=(unsigned)i;
    }
    for(size_t i=0;i<candidates;i++){
        const Surface *t=s->surfaces+scratch->candidates[i];
        unsigned active=0;size_t fragments=1;
        FirstPolygon *initial=&scratch->fragments[0][0];initial->count=3;
        for(unsigned j=0;j<3;j++)memcpy(initial->v[j].p,t->p[j],sizeof t->p[j]);
        for(size_t j=0;j<candidates&&fragments;j++){
            const Surface *b=s->surfaces+scratch->candidates[j];
            if(i==j||b->maxy<=t->miny+1||b->maxx<=t->minx||b->minx>=t->maxx||
               b->maxz<=t->minz||b->minz>=t->maxz)continue;
            double planes[5][4],sign=b->area>0?1:-1;
            for(unsigned k=0;k<3;k++){
                const double *p=b->p[k],*q=b->p[(k+1)%3];
                double dx=q[0]-p[0],dz=q[2]-p[2];
                planes[k][0]=-dz*sign;planes[k][1]=0;planes[k][2]=dx*sign;
                planes[k][3]=(dz*p[0]-dx*p[2])*sign;
            }
            double d=0;for(unsigned k=0;k<3;k++)d+=b->normal[k]*b->p[0][k];
            /* A one-world-unit tolerance ignores coplanar reconstruction noise. */
            for(unsigned k=0;k<3;k++)planes[3][k]=-b->normal[k];
            planes[3][3]=d-b->normal[1];
            planes[4][0]=b->normal[0];planes[4][1]=0;planes[4][2]=b->normal[2];
            planes[4][3]=(ceiling-1)*b->normal[1]-d;
            size_t next=0;
            for(size_t k=0;k<fragments;k++)
                if(!first_subtract(&scratch->fragments[active][k],planes,
                    scratch->fragments[active^1],&next))return 0;
            active^=1;fragments=next;
        }
        for(size_t j=0;j<fragments;j++){
            const FirstPolygon *p=&scratch->fragments[active][j];
            for(unsigned k=1;k+1<p->count;k++){
                double triangle[3][3];
                memcpy(triangle[0],p->v[0].p,sizeof triangle[0]);
                memcpy(triangle[1],p->v[k].p,sizeof triangle[1]);
                memcpy(triangle[2],p->v[k+1].p,sizeof triangle[2]);
                if(!gp_shadow_silhouette_receive(shape,triangle,ceiling-1,2,opacity,out,capacity,&used))return 0;
            }
        }
    }
    *count=used;return 1;
}

int gp_native_shadow_surfaces_silhouette_first(const gp_native_shadow_surfaces *s,
    const GPShadowSilhouette *shape,unsigned opacity,GPShadowReceiverTriangle *out,size_t capacity,size_t *count){drain();
    return gp_native_shadow_surfaces_receive_first(s,shape,s?s->ceiling:0,opacity,out,capacity,count);
}

int gp_native_shadow_surfaces_stencil(gp_native_shadow_surfaces *s,double minx,double maxx,
    double minz,double maxz,double ceiling,gp_shadow_stencil_receiver *out,size_t capacity,size_t *count){drain();
    *count=0;
    if(!s||!s->valid||s->overflow)return 0;
    gp_native_shadow_surfaces_index(s);
    uint64_t candidates[SCENE_CAPACITY/64]={0};
    int indexed=surface_candidates(s,minx,maxx,minz,maxz,candidates);
    for(size_t i=0;i<s->count;i++){
        if(indexed){
            if(!candidates[i/64]){i=(i/64+1)*64-1;continue;}
            if(!(candidates[i/64]&(UINT64_C(1)<<(i%64))))continue;
        }
        const Surface *t=s->surfaces+i;
        if((s->excluded&&t->owner==s->excluded)||t->miny>=ceiling||
           t->maxx<minx||t->minx>maxx||t->maxz<minz||t->minz>maxz)continue;
        if(*count==capacity){*count=0;return 0;}
        gp_shadow_stencil_receiver *r=&out[(*count)++];
        for(unsigned j=0;j<3;j++){
            for(unsigned k=0;k<3;k++)r->v[j].world[k]=(float)t->p[j][k];
            memcpy(r->v[j].screen,t->screen[j],sizeof t->screen[j]);
        }
    }
    return 1;
}

/* Cockpit shadows (docs/SHADOWS.md#cockpit-shadows): whole world triangles
 * inside the x/z box that reach above floor and start below ceiling, owned by
 * neither excluded owner. 0 when more than capacity are found (count then
 * holds how many were found) or the collector is unusable. */
int gp_native_shadow_surfaces_blockers(gp_native_shadow_surfaces *s,double minx,double maxx,
    double minz,double maxz,double floor,double ceiling,uint32_t a,uint32_t b,
    double (*out)[3][3],size_t capacity,size_t *count){drain();
    *count=0;
    if(!s||!s->valid||s->overflow)return 0;
    gp_native_shadow_surfaces_index(s);
    uint64_t candidates[SCENE_CAPACITY/64]={0};
    int indexed=surface_candidates(s,minx,maxx,minz,maxz,candidates);
    size_t found=0;
    for(size_t i=0;i<s->count;i++){
        if(indexed){
            if(!candidates[i/64]){i=(i/64+1)*64-1;continue;}
            if(!(candidates[i/64]&(UINT64_C(1)<<(i%64))))continue;
        }
        const Surface *t=s->surfaces+i;
        if((a&&t->owner==a)||(b&&t->owner==b)||t->miny>=ceiling||t->maxy<=floor||
           t->maxx<minx||t->minx>maxx||t->maxz<minz||t->minz>maxz)continue;
        if(found<capacity)memcpy(out[found],t->p,sizeof t->p);
        found++;
    }
    *count=found;
    return found<=capacity;
}

/* Receiver thread (12 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#receiver-thread).
 * The world pass adds every drawn world face to the receiver sets, and nothing
 * reads a set until the pass has ended. So each step that changes a set
 * (begin, begin_scene, owner, exclude, add_pair) copies its arguments into an
 * ordered queue, and one worker thread runs the same steps in the same order;
 * every function that reads a set first waits until the queue is empty
 * (drain). The sets are then exactly what the steps would have built inline.
 * The game thread hands steps over in batches of Q_PUBLISH_BYTES, and at once
 * when a read waits; a step equal to the set's last queued owner is skipped.
 * GP_RECEIVER_THREAD: auto (the default) runs the worker when the process may
 * run on three or more CPUs, on (or 1) always, off (or 0) never.
 * GP_RECEIVER_ORACLE=1 also runs every step inline on a twin of each set and
 * compares the two at every read that follows new steps. */
enum { Q_BYTES=1u<<23,Q_PUBLISH_BYTES=65536,Q_SPINS=2000,Q_MAX_INDICES=4096 };
enum { OP_PAD,OP_BEGIN,OP_BEGIN_SCENE,OP_OWNER,OP_EXCLUDE,OP_ADD };
typedef struct {uint32_t kind,bytes;} OpHeader;
typedef struct {OpHeader h;gp_native_shadow_surfaces *s;gp_native_shadow_camera camera;int32_t caster[3];
    double ceiling;int has_camera,has_caster;} OpBegin;
typedef struct {OpHeader h;gp_native_shadow_surfaces *s;uint32_t owner;} OpOwner;
typedef struct {OpHeader h;gp_native_shadow_surfaces *s,*other;uint16_t n,count;} OpAdd; /* n <= 256, count <= Q_MAX_INDICES */
/* A queued face keeps only the vertex fields add_pair_now reads: the first
 * four floats, copied bit for bit. An index is kept when it is below n and
 * becomes 0xffff otherwise; add_pair_now rejects any index at or above n
 * before it reads a vertex, so both give the same result. */
typedef struct {float x,y,depth,reciprocal_w;} QVertex;
_Static_assert(offsetof(gp_render_vertex,x)==0&&offsetof(gp_render_vertex,reciprocal_w)==12&&sizeof(QVertex)==16,
    "QVertex is the first four floats of gp_render_vertex");
/* Each _Alignas declarator (head, published_at, tail_cache, published, tail and
 * each flag) starts a cache line. The worker still reads ring and spins from
 * tail_cache's line, which edits shares (profiled: no measurable cost). */
static struct {
    _Alignas(64) uint32_t head,published_at,tail_cache; /* game thread only */
    uint64_t edits,compared_edits;       /* steps queued or run directly; the oracle's last comparison */
    int configured,on,oracle,started;
    unsigned spins;                       /* Q_SPINS with three or more CPUs, else 0 */
    uint8_t *ring;
    unsigned csr;
    uint64_t ops,faces,waits,stalls,publishes,compared,compared_surfaces,rounds,owners_skipped,direct;
    gp_native_shadow_surfaces *live[16];
    pthread_t thread;sem_t wake,done;
    _Alignas(64) _Atomic uint32_t published;
    _Alignas(64) _Atomic uint32_t tail;
    _Alignas(64) _Atomic int consumer_sleeping,producer_waiting,stop;
} q;
static int oracle_on(void){return q.on&&q.oracle;}
static void oracle_register(gp_native_shadow_surfaces *s,int add){
    for(unsigned i=0;i<16;i++)if(add?!q.live[i]:q.live[i]==s){q.live[i]=add?s:NULL;return;}
    if(add){fprintf(stderr,"[receiver-oracle] more than 16 receiver sets\n");abort();}
}
static void relax(void){
#if defined(__SSE2__)
    _mm_pause();
#endif
}
/* Hand every step so far to the worker, waking it if it sleeps. The fence
 * orders the published store before the sleeping flag's load; the worker
 * sets the flag before it checks the published position again. */
static void publish(void){
    atomic_store_explicit(&q.published,q.head,memory_order_release);q.published_at=q.head;q.publishes++;
    atomic_thread_fence(memory_order_seq_cst);
    if(atomic_load_explicit(&q.consumer_sleeping,memory_order_relaxed)&&atomic_exchange(&q.consumer_sleeping,0))
        sem_post(&q.wake);
}
static void wait_done(void){
    struct timespec t;clock_gettime(CLOCK_REALTIME,&t);
    t.tv_nsec+=10000000;if(t.tv_nsec>=1000000000){t.tv_sec++;t.tv_nsec-=1000000000;}
    (void)sem_timedwait(&q.done,&t); /* a post, a timeout or a signal: the caller checks again */
}
/* Wait until the worker has run every step up to `until` (a queue position). */
static void wait_tail(uint32_t until_free){
    if(q.head-q.tail_cache<=until_free)return;
    q.tail_cache=atomic_load_explicit(&q.tail,memory_order_acquire);
    if(q.head-q.tail_cache<=until_free)return;
    if(q.published_at!=q.head)publish();
    for(unsigned i=0;i<q.spins;i++){
        q.tail_cache=atomic_load_explicit(&q.tail,memory_order_acquire);
        if(q.head-q.tail_cache<=until_free)return;
        relax();
    }
    q.stalls++;
    for(;;){
        atomic_store(&q.producer_waiting,1);
        q.tail_cache=atomic_load(&q.tail);
        if(q.head-q.tail_cache<=until_free){atomic_store(&q.producer_waiting,0);return;}
        publish();wait_done();
    }
}
static void run_step(const OpHeader *h){
    switch(h->kind){
    case OP_BEGIN:{const OpBegin *o=(const void *)h;
        begin_now(o->s,o->has_camera?&o->camera:NULL,o->has_caster?o->caster:NULL,o->ceiling);break;}
    case OP_BEGIN_SCENE:{const OpBegin *o=(const void *)h;begin_scene_now(o->s,o->has_camera?&o->camera:NULL);break;}
    case OP_OWNER:{const OpOwner *o=(const void *)h;owner_now(o->s,o->owner);break;}
    case OP_EXCLUDE:{const OpOwner *o=(const void *)h;exclude_now(o->s,o->owner);break;}
    case OP_ADD:{const OpAdd *o=(const void *)h;const QVertex *qv=(const void *)(o+1);const uint16_t *qi=(const void *)(qv+o->n);
        gp_render_vertex v[256];uint32_t idx[Q_MAX_INDICES];
        for(unsigned i=0;i<o->n;i++){memset(&v[i],0,sizeof v[i]);memcpy(&v[i],&qv[i],sizeof qv[i]);}
        for(unsigned i=0;i<o->count;i++)idx[i]=qi[i]==0xffff?UINT32_MAX:qi[i];
        add_pair_now(o->s,o->other,v,o->n,idx,o->count);break;}
    default:break;
    }
}
static void *worker(void *unused){
    (void)unused;
#if defined(__SSE__)
    _mm_setcsr(q.csr); /* the game thread's SSE rounding and denormal modes */
#endif
    uint32_t tail=atomic_load(&q.tail);unsigned since=0;
    for(;;){
        uint32_t published=atomic_load(&q.published);
        if(tail==published){
            atomic_store(&q.tail,tail);since=0;
            if(atomic_load(&q.producer_waiting)&&atomic_exchange(&q.producer_waiting,0))sem_post(&q.done);
            for(unsigned i=0;i<q.spins&&(published=atomic_load(&q.published))==tail&&!atomic_load(&q.stop);i++)relax();
            if(published==tail){
                if(atomic_load(&q.stop))break;
                atomic_store(&q.consumer_sleeping,1);
                if(atomic_load(&q.published)==tail&&!atomic_load(&q.stop))sem_wait(&q.wake);
                atomic_store(&q.consumer_sleeping,0);
                continue;
            }
        }
        while(tail!=published){
            const OpHeader *h=(const void *)(q.ring+(tail&(Q_BYTES-1)));
            run_step(h);tail+=h->bytes;
            if(++since==64){
                since=0;atomic_store(&q.tail,tail);
                if(atomic_load(&q.producer_waiting)&&atomic_exchange(&q.producer_waiting,0))sem_post(&q.done);
            }
        }
    }
    return NULL;
}
/* Room for one step of `bytes` (a multiple of 8), padding to the ring's end
 * when it would not fit there. */
static void *reserve(uint32_t bytes){
    uint32_t at=q.head&(Q_BYTES-1);
    if(at+bytes>Q_BYTES){
        const uint32_t pad=Q_BYTES-at;
        wait_tail(Q_BYTES-pad);
        OpHeader *h=(void *)(q.ring+at);h->kind=OP_PAD;h->bytes=pad;q.head+=pad;at=0;
    }
    wait_tail(Q_BYTES-bytes);
    OpHeader *h=(void *)(q.ring+at);h->bytes=bytes;
    return h;
}
static void commit(const void *step){
    q.head+=((const OpHeader *)step)->bytes;q.ops++;q.edits++;
    if(q.head-q.published_at>=Q_PUBLISH_BYTES)publish();
}
#define STEP_BYTES(type,extra) ((uint32_t)((sizeof(type)+(extra)+7u)&~(size_t)7u))
static int oracle_same(const gp_native_shadow_surfaces *a,const gp_native_shadow_surfaces *b,char *what,size_t size){
#define SAME(field) if(memcmp(&a->field,&b->field,sizeof a->field)){snprintf(what,size,"%s",#field);return 0;}
    SAME(count)SAME(valid)SAME(overflow)SAME(owner)SAME(excluded)SAME(inverse)SAME(ceiling)SAME(x)SAME(z)SAME(radius)
    SAME(camera.position)SAME(camera.matrix)SAME(camera.focal_x)SAME(camera.focal_y)SAME(camera.view.origin_x)SAME(camera.view.origin_y)
#undef SAME
    const size_t n=a->count<a->capacity?a->count:a->capacity;
    for(size_t i=0;i<n;i++){
        const Surface *x=&a->surfaces[i],*y=&b->surfaces[i];
#define SAME(field) if(memcmp(&x->field,&y->field,sizeof x->field)){snprintf(what,size,"surface %zu %s",i,#field);return 0;}
        SAME(p)SAME(normal)SAME(area)SAME(minx)SAME(maxx)SAME(minz)SAME(maxz)SAME(miny)SAME(maxy)SAME(owner)SAME(screen)
#undef SAME
    }
    return 1;
}
static void oracle_compare(void){
    for(unsigned i=0;i<16;i++){
        const gp_native_shadow_surfaces *s=q.live[i];
        if(!s)continue;
        char what[96];
        if(!oracle_same(s,s->twin,what,sizeof what)){
            fprintf(stderr,"[receiver-oracle] MISMATCH set %u after %llu steps: %s (count %zu, inline %zu)\n",i,
                (unsigned long long)q.ops,what,s->count,s->twin->count);
            abort();
        }
        q.compared++;q.compared_surfaces+=s->count;
    }
    if(++q.rounds%2000==0)fprintf(stderr,"[receiver-oracle] %llu reads after new steps, %llu sets and %llu receivers compared, %llu steps: no difference\n",
        (unsigned long long)q.rounds,(unsigned long long)q.compared,(unsigned long long)q.compared_surfaces,(unsigned long long)q.ops);
}
static void drain(void){
    if(!q.on)return;
    if(q.head!=q.tail_cache&&q.head!=(q.tail_cache=atomic_load_explicit(&q.tail,memory_order_acquire))){
        publish();
        wait_tail(0);
        q.waits++;
    }
    /* The oracle compares at every read that follows new steps, whether or
     * not the worker had already finished them. */
    if(q.oracle&&q.edits!=q.compared_edits){q.compared_edits=q.edits;oracle_compare();}
}
void gp_native_shadow_surfaces_begin(gp_native_shadow_surfaces *s,
    const gp_native_shadow_camera *c,const int32_t caster[3],double ceiling){
    if(!s)return;
    if(!q.on){begin_now(s,c,caster,ceiling);return;}
    s->queued_owner=0; /* begin_now clears the owner */
    OpBegin *o=reserve(STEP_BYTES(OpBegin,0));o->h.kind=OP_BEGIN;o->s=s;o->ceiling=ceiling;
    o->has_camera=c!=NULL;if(c)o->camera=*c;
    o->has_caster=caster!=NULL;if(caster)memcpy(o->caster,caster,sizeof o->caster);
    commit(o);
    if(s->twin)begin_now(s->twin,c,caster,ceiling);
}
void gp_native_shadow_surfaces_begin_scene(gp_native_shadow_surfaces *s,const gp_native_shadow_camera *c){
    if(!q.on||!s){begin_scene_now(s,c);return;}
    s->queued_owner=0;
    OpBegin *o=reserve(STEP_BYTES(OpBegin,0));o->h.kind=OP_BEGIN_SCENE;o->s=s;
    o->has_camera=c!=NULL;if(c)o->camera=*c;o->has_caster=0;
    commit(o);
    if(s->twin)begin_scene_now(s->twin,c);
}
/* True when the game thread last saw the worker finish every queued step (a
 * read that waited leaves tail_cache at head). The game thread may then change
 * a set itself: the worker touches no set until the next publish, and that
 * load's acquire ordered the worker's writes before the game thread's. Used
 * for owner and exclude, which the vehicle shadows set between reads at the
 * end of the world pass; queuing them there would cost a round trip each.
 * It does not load the worker's position, which during the world pass would
 * cost a transfer from the worker's core at every owner change. */
static int queue_idle(void){return q.head==q.tail_cache;}
static void owner_step(gp_native_shadow_surfaces *s,uint32_t owner,uint32_t kind){
    if(queue_idle()){
        if(kind==OP_OWNER)owner_now(s,owner);else exclude_now(s,owner);
        q.direct++;q.edits++;return;
    }
    OpOwner *o=reserve(STEP_BYTES(OpOwner,0));o->h.kind=kind;o->s=s;o->owner=owner;commit(o);
}
void gp_native_shadow_surfaces_owner(gp_native_shadow_surfaces *s,uint32_t owner){
    if(!q.on||!s){owner_now(s,owner);return;}
    /* After every queued step the set's owner is queued_owner, so an equal
     * owner changes nothing and needs no step. */
    if(owner==s->queued_owner){q.owners_skipped++;return;}
    s->queued_owner=owner;
    owner_step(s,owner,OP_OWNER);
    owner_now(s->twin,owner);
}
void gp_native_shadow_surfaces_exclude(gp_native_shadow_surfaces *s,uint32_t owner){
    if(!q.on||!s){exclude_now(s,owner);return;}
    owner_step(s,owner,OP_EXCLUDE);
    exclude_now(s->twin,owner);
}
void gp_native_shadow_surfaces_add_pair(gp_native_shadow_surfaces *s,gp_native_shadow_surfaces *other,
    const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t count){
    /* add_pair_now does nothing for these; a step that cannot be queued runs
     * in order after a wait. */
    if(!q.on||(!s&&!other)||!v||!idx||n>256){add_pair_now(s,other,v,n,idx,count);return;}
    if(count>Q_MAX_INDICES){drain();add_pair_now(s,other,v,n,idx,count);
        if(q.oracle)add_pair_now(s?s->twin:NULL,other?other->twin:NULL,v,n,idx,count);return;}
    const size_t extra=n*sizeof(QVertex)+count*sizeof(uint16_t);
    OpAdd *o=reserve(STEP_BYTES(OpAdd,extra));o->h.kind=OP_ADD;o->s=s;o->other=other;o->n=(uint16_t)n;o->count=(uint16_t)count;
    QVertex *qv=(void *)(o+1);uint16_t *qi=(void *)(qv+n);
    for(size_t i=0;i<n;i++)memcpy(&qv[i],&v[i],sizeof qv[i]);
    for(size_t i=0;i<count;i++)qi[i]=idx[i]<n?(uint16_t)idx[i]:0xffff;
    commit(o);q.faces++;
    if(q.oracle)add_pair_now(s?s->twin:NULL,other?other->twin:NULL,v,n,idx,count);
}
void gp_native_shadow_surfaces_add(gp_native_shadow_surfaces *s,
    const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t count){
    gp_native_shadow_surfaces_add_pair(s,NULL,v,n,idx,count);
}
void gp_native_shadow_surfaces_thread_stop(void){
    if(!q.started)return;
    drain();
    if(q.faces||q.ops)fprintf(stderr,"[native-shadow-surfaces] receiver thread stopped: %llu steps, %llu faces, %llu owner steps skipped, "
        "%llu owner or exclude steps run directly, %llu publishes, %llu waits, %llu producer stalls\n",(unsigned long long)q.ops,(unsigned long long)q.faces,
        (unsigned long long)q.owners_skipped,(unsigned long long)q.direct,(unsigned long long)q.publishes,(unsigned long long)q.waits,(unsigned long long)q.stalls);
    atomic_store(&q.stop,1);sem_post(&q.wake);
    pthread_join(q.thread,NULL);
    sem_destroy(&q.wake);sem_destroy(&q.done);free(q.ring);
    q.ring=NULL;q.started=q.on=0;
}
int gp_native_shadow_surfaces_thread_configure(void){
    gp_native_shadow_surfaces_thread_stop();
    for(unsigned i=0;i<16;i++)if(q.live[i]){fprintf(stderr,"[native-shadow-surfaces] receiver thread configured with sets alive\n");abort();}
    const char *option=getenv("GP_RECEIVER_THREAD"),*oracle=getenv("GP_RECEIVER_ORACLE");
    /* The CPUs this process may run on (its affinity, so taskset counts),
     * or the online CPUs when the affinity cannot be read. */
#ifdef _WIN32
    DWORD_PTR allowed=0,system=0;long cpus=0;
    if(GetProcessAffinityMask(GetCurrentProcess(),&allowed,&system))
        while(allowed){cpus+=(long)(allowed&1);allowed>>=1;}
    if(cpus<1){SYSTEM_INFO info;GetSystemInfo(&info);cpus=(long)info.dwNumberOfProcessors;}
#else
    long cpus=sysconf(_SC_NPROCESSORS_ONLN);
#endif
#if defined(__linux__)
    cpu_set_t allowed;
    if(!sched_getaffinity(0,sizeof allowed,&allowed))cpus=CPU_COUNT(&allowed);
#endif
    /* auto needs three CPUs: one each for the game thread, the render thread
     * and the worker. With two, the render thread already uses the second, and
     * the worker measured slower in one of the two timed views on both builds
     * (docs/GPU-RESIDENT-GEOMETRY.md#receiver-thread-timing). */
    int on=cpus>=3;const char *reason=on?"auto":"auto, fewer than three CPUs";
    if(option&&*option&&strcmp(option,"auto")){
        if(!strcmp(option,"1")||!strcmp(option,"on")){on=1;reason="GP_RECEIVER_THREAD";}
        else if(!strcmp(option,"0")||!strcmp(option,"off")){on=0;reason="GP_RECEIVER_THREAD";}
        else fprintf(stderr,"[native-shadow-surfaces] GP_RECEIVER_THREAD accepts auto, on, off, 1 or 0; using auto\n");
    }
    memset(&q,0,sizeof q);
    q.configured=1;
    /* With fewer than three CPUs the game thread and the render thread already
     * keep them busy, so a thread that has caught up sleeps at once instead of
     * spinning on a CPU another thread needs. */
    q.spins=cpus>=3?Q_SPINS:0;q.oracle=oracle&&!strcmp(oracle,"1");
    if(on){
        q.ring=malloc(Q_BYTES);
        if(!q.ring||sem_init(&q.wake,0,0)||sem_init(&q.done,0,0)){
            fprintf(stderr,"[native-shadow-surfaces] receiver thread unavailable: no memory or semaphore; receivers inline\n");
            free(q.ring);q.ring=NULL;on=0;reason="no memory or semaphore";
        }
    }
    if(on){
#if defined(__SSE__)
        q.csr=_mm_getcsr();
#endif
        q.on=1;
        if(pthread_create(&q.thread,NULL,worker,NULL)){
            fprintf(stderr,"[native-shadow-surfaces] receiver thread could not start; receivers inline\n");
            sem_destroy(&q.wake);sem_destroy(&q.done);free(q.ring);q.ring=NULL;q.on=0;on=0;reason="thread start failed";
        }else{q.started=1;
#ifndef _WIN32
            pthread_setname_np(q.thread,"gp-receivers");
#endif
        }
    }
    fprintf(stderr,"[native-shadow-surfaces] receiver thread %s (%s, %ld CPU%s available%s)%s\n",on?"on":"off",reason,cpus,cpus==1?"":"s",
        on&&!q.spins?", no spinning":"",
        q.oracle?(on?"; GP_RECEIVER_ORACLE comparing every set with an inline twin":"; GP_RECEIVER_ORACLE needs the thread, so it is off"):"");
    if(!on)q.oracle=0;
    return on;
}
void gp_native_shadow_surfaces_thread_counts(uint64_t *steps,uint64_t *faces,uint64_t *waits,uint64_t *compared){
    if(steps)*steps=q.ops;if(faces)*faces=q.faces;if(waits)*waits=q.waits;if(compared)*compared=q.compared;
}
