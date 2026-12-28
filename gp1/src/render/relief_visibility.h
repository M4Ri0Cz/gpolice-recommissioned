/* Ground visibility for one point light. Coordinates are in a receiver's
 * horizontal texels. Height above the receiver stays in world units. */
#ifndef GP_RELIEF_VISIBILITY_H
#define GP_RELIEF_VISIBILITY_H
#include "relief_shape.h"
#include <string.h>

/* Clip a convex polygon to one side of a horizontal plane. A triangle
 * clipped at both the floor and source height has at most five vertices. */
static inline int sr_plane(const sr_vertex *in,int count,sr_vertex *out,float y,int above) {
    int n=0;
    if (!count) return 0;
    sr_vertex a=in[count-1];
    for (int i=0;i<count;i++) {
        sr_vertex b=in[i];
        int keep_a=above?a.y>=y:a.y<=y,keep_b=above?b.y>=y:b.y<=y;
        if (keep_a!=keep_b) {
            float t=(y-a.y)/(b.y-a.y);
            out[n++]=(sr_vertex){a.x+t*(b.x-a.x),a.z+t*(b.z-a.z),y};
        }
        if (keep_b) out[n++]=b;
        a=b;
    }
    return n;
}

static inline int sr_limit(float coord,int side) {
    return coord<=.5f?0:coord>=side+.5f?side:(int)ceilf(coord-.5f);
}

/* A shadow covers P iff the segment from the light to P hits this face.
 * Intersect the line from L through each corner V with the receiver plane
 * at y=0. Clip below the light before dividing, including for tall walls.
 * A scanline union makes each lamp contribute at most once per texel. */
static inline void sr_project(uint8_t *shadow,int side,sr_vertex light,const sr_vertex triangle[3]) {
    if (light.y<=0.f) return;
    sr_vertex a[5],b[6];
    int n=sr_plane(triangle,3,a,0.f,1);
    n=sr_plane(a,n,b,light.y*(1.f-1.f/65536.f),0);
    if (n<3) return;
    float x0=side,x1=0.f,z0=side,z1=0.f;
    for (int i=0;i<n;i++) {
        float q=b[i].y/(light.y-b[i].y);
        b[i].x+=q*(b[i].x-light.x);
        b[i].z+=q*(b[i].z-light.z);
        if (b[i].x<x0) x0=b[i].x;
        if (b[i].x>x1) x1=b[i].x;
        if (b[i].z<z0) z0=b[i].z;
        if (b[i].z>z1) z1=b[i].z;
    }
    if (x1<=0.f||x0>=side||z1<=0.f||z0>=side) return;
    int end=sr_limit(z1,side);
    for (int row=sr_limit(z0,side);row<end;row++) {
        float z=row+.5f,lo=side,hi=0.f;
        for (int j=n-1,i=0;i<n;j=i++) {
            if ((b[i].z>z)==(b[j].z>z)) continue;
            /* Start at the closer endpoint to retain precision on a long edge. */
            int u=fabsf(z-b[i].z)<fabsf(z-b[j].z)?i:j,v=u==j?i:j;
            float x=b[u].x+(b[v].x-b[u].x)*((z-b[u].z)/(b[v].z-b[u].z));
            if (x<lo) lo=x;
            if (x>hi) hi=x;
        }
        int left=sr_limit(lo,side),right=sr_limit(hi,side);
        if (right>left) memset(shadow+row*side+left,1,(size_t)(right-left));
    }
}

/* Lift partial occlusion without extending any lamp's reach. The fill
 * keeps a lone fading light from casting an opaque shadow at its limit. */
static inline uint8_t sr_loss(float blocked,float total) {
    float lost=fminf(blocked,total);
    float fill=.42f+total-lost;
    return (uint8_t)(.5f+255.f*.72f*lost/(lost+.135f*fill));
}
#endif
