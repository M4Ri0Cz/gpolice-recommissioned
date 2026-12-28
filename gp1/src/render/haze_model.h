#ifndef GP_HAZE_MODEL_H
#define GP_HAZE_MODEL_H
#include <math.h>
#include "../../../shared/dome_range.h"
#include <stdint.h>
/* Raw OEM world units; positive Y is altitude. Linear density rising to a fixed
 * world height has an analytic integral, including horizontal rays. Above that
 * height density stays at its maximum; it is not a finite top boundary. */
typedef struct {
    float colour[3],camera_y,inverse[9];
    float origin_x,origin_y,focal_x,focal_y,near_depth,far_depth;
    float ceiling,density;
    uint32_t region;
    /* Base is raw world Y. Fade endpoints are camera-projected distance
     * (decoded native depth * 16), before inverse projection. They include
     * FOV/aspect scaling; zero-initialized generic profiles are unbounded. */
    float base_height,fade_start,fade_end;
    /* Radial profiles use raw world radii, with camera minus player as origin.
     * Zero retains the projected-depth fixture/legacy contract. */
    int radial;
    float camera_from_player[3];
    /* Long-range dome model (18 December 2026). The veil's optical depth to
     * distance s is (veil*s)^2; layer and veil glow fully in the dome colour.
     * When bounded, rays end at the dome's inner surfaces: dome[0..3] are the
     * x-, x+, z-, z+ wall planes and dome[4] the roof, all minus the camera
     * position. Zero-initialized profiles have no veil and no bound. */
    float veil,dome[5];
    int bounded;
    /* 19 December 2026 (docs/DOME-REVEAL-20261219.md). horizon: radius of the
     * player-centred sphere that ends background rays; 0 uses fade_end, as
     * before. Furthest sets it to the Unlocked radius while fade_start/end
     * hold its shorter fade band. reveal: lattice reveal coefficients, applied
     * only to dome-lattice draws: scale, offset, vertical stretch; zero is off. */
    float horizon,reveal[3];
    float camera_x,camera_z; /* Map position for ground projection. */
} gp_haze_frame;
/* Conservative screen bounds of rays that can reach the elevated layer
 * before the current horizon. Used only to skip provably clear air. */
static inline int gp_haze_screen_bounds(const gp_haze_frame *f,float w,float h,float out[4]){
    out[0]=out[1]=0;out[2]=w;out[3]=h;
    /* Radial distance also fades clear air. Its replay needs the whole view. */
    if(f->radial||f->camera_y>=f->base_height||f->fade_end<=0)return 1;
    float p[4][3]={{0,0,0},{w,0,0},{w,h,0},{0,h,0}},q[8][2];int count=0;
    for(int i=0;i<4;i++)p[i][2]=f->camera_y-f->base_height+f->fade_end*(
        f->inverse[1]*(p[i][0]-f->origin_x)*2/f->focal_x+
        f->inverse[4]*(f->origin_y-p[i][1])*2/f->focal_y+f->inverse[7]);
    for(int i=0;i<4;i++){
        float *a=p[i],*b=p[(i+1)%4];
        if(a[2]>=0){q[count][0]=a[0];q[count++][1]=a[1];}
        if((a[2]<0)!=(b[2]<0)){float t=a[2]/(a[2]-b[2]);q[count][0]=a[0]+t*(b[0]-a[0]);q[count++][1]=a[1]+t*(b[1]-a[1]);}
    }
    if(!count)return 0;
    out[0]=out[2]=q[0][0];out[1]=out[3]=q[0][1];
    for(int i=1;i<count;i++){out[0]=fminf(out[0],q[i][0]);out[1]=fminf(out[1],q[i][1]);out[2]=fmaxf(out[2],q[i][0]);out[3]=fmaxf(out[3],q[i][1]);}
    return 1;
}
static inline double gp_haze_primitive(double y,double h){
    return y<=0?0:y>=h?y-h*.5:y*y/(2*h);
}
static inline double gp_haze_optical_depth(double y,double dy,double distance,double ceiling,double density){
    double mean=fabs(dy)<.01?fmax(0,fmin(1,y/ceiling)):
        (gp_haze_primitive(y+dy,ceiling)-gp_haze_primitive(y,ceiling))/dy;
    return fmax(0,fmin(1,mean))*fmax(0,distance)*density;
}
static inline double gp_haze_transmittance(double y,double dy,double distance,double ceiling,double density){
    return exp(-gp_haze_optical_depth(y,dy,distance,ceiling,density));
}
/* CPU reference of the shader's medium (haze_medium): unit direction d from a
 * camera y_rel above the layer base, path length len. out[0] is the surface
 * transmission, out[1] the added fraction of the dome colour. */
static inline void gp_haze_medium(double y_rel,double ceiling,double density,double veil,
    const double d[3],double len,double out[2]){
    double u=len*veil;
    out[0]=exp(-(gp_haze_optical_depth(y_rel,d[1]*len,len,ceiling,density)+u*u));
    out[1]=1-out[0];
}
/* Distance from the camera to the dome's inner surface along unit d; planes
 * as in gp_haze_frame.dome. A plane behind the camera does not bound. */
static inline double gp_haze_dome_exit(const float dome[5],const double d[3]){
    double s[3]={d[0]<0?-dome[0]:dome[1],dome[4],d[2]<0?-dome[2]:dome[3]},best=1e30;
    for(int i=0;i<3;i++){
        if(i==1&&d[1]<=0)continue;
        double a=fabs(d[i]);if(s[i]>0)best=fmin(best,s[i]/fmax(a,1e-6));
    }
    return best;
}
#endif
