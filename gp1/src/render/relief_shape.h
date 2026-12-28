/* Static ground receivers. Coordinates in this file are world X,Z or map
 * texels. The hull is counterclockwise, without repeated vertices. */
#ifndef GP_RELIEF_SHAPE_H
#define GP_RELIEF_SHAPE_H
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
typedef struct { float x,z; } sr_point;
typedef struct { float x,z,y; } sr_vertex;
typedef struct { float x,z,nx,nz,length; } sr_edge;

static inline float sr_unit(float v) { return fminf(1.f,fmaxf(0.f,v)); }
static inline float sr_ramp(float v) { v=sr_unit(v); return v*v*(3.f-2.f*v); }
static inline int sr_strength(int strength, int centre) {
    /* Anchor to the original selection at the piece origin. A bounded
     * shoulder avoids a second, much steeper falloff on very tall faces. */
    if (strength<=0 || strength>=255) return strength<=0?0:255;
    int d=strength-centre;
    int adjustment=112*d/(48+abs(d));
    int v=strength+adjustment;
    return v<0?0:v>255?255:v;
}
static inline int sr_order(const void *a,const void *b) {
    const sr_point *p=a,*q=b;
    return p->x==q->x?(p->z>q->z)-(p->z<q->z):(p->x>q->x)-(p->x<q->x);
}
static inline float sr_cross(sr_point a,sr_point b,sr_point c) {
    return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);
}
/* out has space for 2*n. Degenerate silhouettes have no coverage. */
static inline int sr_hull(sr_point *in,int n,sr_point *out) {
    if(n<3)return 0;
    qsort(in,(size_t)n,sizeof *in,sr_order);
    int used=0;
    for(int i=0;i<n;i++){
        while(used>=2&&sr_cross(out[used-2],out[used-1],in[i])<=0)--used;
        out[used++]=in[i];
    }
    int lower=used;
    for(int i=n-2;i>=0;i--){
        while(used>lower&&sr_cross(out[used-2],out[used-1],in[i])<=0)--used;
        out[used++]=in[i];
    }
    return used>=4?used-1:0;
}
static inline void sr_edges(const sr_point *v,int n,sr_edge *edges) {
    for(int i=0;i<n;i++){
        sr_point a=v[i],b=v[(i+1)%n];
        float dx=b.x-a.x,dz=b.z-a.z,len=sqrtf(dx*dx+dz*dz);
        edges[i]=(sr_edge){a.x,a.z,-dz/len,dx/len,len};
    }
}
static inline float sr_inside(const sr_edge *e,int n,float x,float z) {
    float dist=1e20f;
    for(int i=0;i<n;i++){
        float d=(x-e[i].x)*e[i].nx+(z-e[i].z)*e[i].nz;
        if(d<dist)dist=d;
    }
    return dist;
}
/* Measure to the finite sides of the convex footprint. Extending the
 * supporting lines past a corner would leave a spike at narrow tips. */
static inline float sr_base_distance(const sr_edge *e,int n,float x,float z,float radius) {
    float best=radius*radius;
    int outside=0;
    for (int i=0;i<n;i++) {
        float dx=x-e[i].x,dz=z-e[i].z;
        float d=-(dx*e[i].nx+dz*e[i].nz);
        if (d<=0.f) continue;
        if (d>=radius) return radius;
        outside=1;
        float along=dx*e[i].nz-dz*e[i].nx;
        float end=along<0.f?-along:along>e[i].length?along-e[i].length:0.f;
        float dist2=d*d+end*end;
        if (dist2<best) best=dist2;
    }
    return outside?sqrtf(best):0.f;
}

/* A tight seam and a softer falloff around the base, independent of
 * lamp direction. Limit the outer band on low structures. */
static inline float sr_contact_radius(float height) {
    return fminf(6656.f,fmaxf(2048.f,height));
}
static inline uint8_t sr_contact(float distance,float radius) {
    float seam=sr_ramp(1.f-distance/2048.f);
    float outer=sr_ramp(1.f-distance/radius);
    return (uint8_t)(255.f*(.40f*seam+.34f*outer)+.5f);
}

/* Keep at least a fifth of the paving value even where the two overlap. */
static inline uint8_t sr_combine(uint8_t contact,uint8_t direct) {
    const int limit=204;
    return (uint8_t)(contact+((limit-contact)*direct+limit/2)/limit);
}
#endif
