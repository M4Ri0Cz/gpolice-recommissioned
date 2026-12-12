/* Recorded Mission 3 scan crop; no game, GL context, audio or save writes. */
#include "render/hud_geometry.h"
#include <assert.h>
#include <stdio.h>

static void near(float a,float b){assert(fabsf(a-b)<.0002f);}
static void quad(gp_render_vertex q[4],float x0,float y0,float x1,float y1,unsigned size){
    float u[4]={x0,x1,x1,x0},v[4]={y0,y0,y1,y1};
    for(unsigned i=0;i<4;i++)q[i]=(gp_render_vertex){20+u[i]*2,30+v[i]*3,.5f,1,u[i]/size,v[i]/size,{11,22,33,44}};
}
int main(void){
    const gp_hud_glyph cell={32,88,16,28,576,2016,192,288,{0,0,8.875f,12}};
    gp_render_vertex q[4],out[4];quad(q,32,88,44,102,128);
    if(gp_hud_find_glyph(q,128,128,&cell,1)!=&cell){
        fputs("FAIL: recorded scan crop 32,88..44,102 rejected inside audited 16x28 cell\n",stderr);return 1;
    }
    assert(gp_hud_glyph_valid(&cell,128,128,1536,2304));
    /* Crop edges remain at source x=12/y=14. Only actual outer left/top grow. */
    for(unsigned turn=0;turn<4;turn++)for(unsigned flip=0;flip<2;flip++){
        gp_render_vertex rotated[4];
        for(unsigned i=0;i<4;i++)rotated[i]=q[(turn+(flip?4-i:i))&3];
        assert(gp_hud_glyph_quad(out,rotated,128,128,1536,2304,&cell,0));
        for(unsigned i=0;i<4;i++){
            float x=rotated[i].u*128-32,y=rotated[i].v*128-88;
            float px=x==0?-4:x,py=y==0?-4:y;
            near(out[i].x,rotated[i].x+(px-x)*2);near(out[i].y,rotated[i].y+(py-y)*3);
            near(out[i].u,(576+(px+4)*8)/1536);near(out[i].v,(2016+(py+4)*8)/2304);
            near(out[i].depth,rotated[i].depth);assert(!memcmp(out[i].rgba,rotated[i].rgba,4));
        }
    }
    /* Interior crop: no snapping to the far edge or addition of outer halo. */
    quad(q,34,90,36,92,128);assert(gp_hud_find_glyph(q,128,128,&cell,1)==&cell);
    assert(gp_hud_glyph_quad(out,q,128,128,1536,2304,&cell,0));
    for(unsigned i=0;i<4;i++){near(out[i].x,q[i].x);near(out[i].y,q[i].y);}
    /* Whole-cell output retains all four 4-source-pixel margins. */
    quad(q,32,88,48,116,128);assert(gp_hud_find_glyph(q,128,128,&cell,1)==&cell);
    assert(gp_hud_glyph_quad(out,q,128,128,1536,2304,&cell,0));
    near(out[0].x,q[0].x-8);near(out[0].y,q[0].y-12);
    near(out[2].x,q[2].x+8);near(out[2].y,q[2].y+12);
    /* Ink bounds intersect the crop, including crops before the cell midpoint. */
    quad(q,34,90,36,92,128);assert(gp_hud_glyph_quad(out,q,128,128,1536,2304,&cell,1));
    near(out[0].x,q[0].x);near(out[2].x,q[2].x);
    gp_hud_glyph overlapping[2]={cell,cell};overlapping[1].sx=30;overlapping[1].sw=20;
    assert(!gp_hud_find_glyph(q,128,128,overlapping,2));
    quad(q,32,88,48,116,128);assert(gp_hud_find_glyph(q,128,128,overlapping,2)==&overlapping[0]);
    quad(q,31,88,44,102,128);assert(!gp_hud_find_glyph(q,128,128,&cell,1));
    quad(q,32,88,49,102,128);assert(!gp_hud_find_glyph(q,128,128,&cell,1));
    quad(q,32,88,32,102,128);assert(!gp_hud_find_glyph(q,128,128,&cell,1));
    quad(q,32,88,44,102,128);q[0].u=NAN;assert(!gp_hud_find_glyph(q,128,128,&cell,1));
    quad(q,32,88,44,102,128);q[0].u+=.01f;assert(!gp_hud_find_glyph(q,128,128,&cell,1));
    quad(q,32,88,44,102,128);q[0].u=INFINITY;assert(!gp_hud_find_glyph(q,128,128,&cell,1));
    assert(gp_hud_blend(GP_BLEND_ONE_ONE)==GP_BLEND_ALPHA_ONE);
    quad(q,0,0,128,128,128);assert(gp_hud_rectangle(q));assert(gp_hud_texture_quad(out,q,128,128,4,0));
    puts("PASS: recorded scan crop, eight orientations, preserved crop/full/ink edges and strict unknown/ambiguous/nonfinite rejection");
    return 0;
}
