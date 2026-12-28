/* Fire cards: the pictures and the shape of an animated fire that is drawn from textures.
 *
 * The same in both games (C and C++), so that one set of pictures looks alike in both. Each game's own part is
 * small: put the levels in a texture, place the corners, draw them (G-Police: fx_art.inc and weapon_fx.c;
 * Weapons of Justice: fire_cards.cpp).
 *
 * PICTURES. An atlas holds square pictures ("cells") of `size` texels a side, a multiple of 16, side by side, RGB on
 * black: they are added to the scene, so black is nothing and no alpha is needed. Its own sides are powers of two.
 * Every mipmap level is made here, cell by cell, down to 8 to 15 texels a cell, so a cell never takes light from its neighbour, and the outermost texel
 * of each cell is black at every level, so the filter at a cell's border finds black on both sides. A picture may
 * use the inner 15/16 of its cell; only a thin rim of the smallest levels is lost to the border.
 *
 * SHAPE. A card faces the camera and is flat: it stands on the plane of the original's sprite, so whatever hides
 * that sprite hides the card. A part of the grid without any light in a picture is left out (it would add black).
 *
 * THE SINK. Only the surface a fire burns on would cut it in a straight line, so where that surface is known
 * fx_card_sink() lets the fire fade into it. A corner's light goes by how far it is below the line where the card and
 * the surface meet, measured in the card's plane: whole from .15 half-sizes above that line, nothing from .35 below.
 * That is two parts of the grid, the same at every corner, so no part draws a ramp of its own. The fire cools as it
 * falls: green goes faster than red and blue faster than green, so white ends through yellow and orange, never grey. A
 * corner in front of which the surface stands lies on the surface. Each corner keeps its place on the screen; only its
 * depth and its light change.
 *
 * TWO PICTURES. Between picture a and picture b the card is both, one over the other in the same draw: a with
 * 1 - t of its light and b with t. Added light makes that the exact mixture. */
#ifndef FX_CARD_H
#define FX_CARD_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { FX_CARD_GRID=8, FX_CARD_LEVELS=8, FX_CARD_CORNERS=2*(FX_CARD_GRID+1)*(FX_CARD_GRID+1), FX_CARD_INDICES=2*FX_CARD_GRID*FX_CARD_GRID*6 };

typedef struct {
    int size,cells;             /* texels a side of a cell, and how many cells */
    int columns,width,height;   /* the atlas */
    int levels;                 /* mipmap levels, the last with 8 to 15 texels a cell */
    int grid;                   /* parts a side of the card */
    uint64_t *lit;              /* [cell*levels+level]: the parts that hold light at this level or a finer one */
    uint8_t *texels[FX_CARD_LEVELS]; /* RGBA, width>>level x height>>level; one allocation, at texels[0] */
} fx_card_atlas;

typedef struct { float x,y,u,v,depth; uint8_t rgb[3]; } fx_card_corner; /* x right, y up, in half-sizes; depth over the flat card's */

static inline void fx_card_atlas_free(fx_card_atlas *a){
    free(a->texels[0]);free(a->lit);memset(a,0,sizeof *a);
}
/* The texels are not needed once they are in a texture. */
static inline void fx_card_atlas_done(fx_card_atlas *a){free(a->texels[0]);memset(a->texels,0,sizeof a->texels);}

/* Lay `cells` pictures out (size x size x 3 bytes each, one after the other) and make every level of the atlas.
 * widest: the largest texture side allowed. curve: the Gamma Correction table, or NULL. grid: 2 to FX_CARD_GRID,
 * a divisor of nothing in particular. 0 when it does not fit or memory runs out. */
static inline int fx_card_atlas_build(fx_card_atlas *a,const uint8_t *pictures,int size,int cells,int grid,int widest,const uint8_t *curve){
    memset(a,0,sizeof *a);
    if(!pictures||size<16||size>1024||(size&15)||cells<1||grid<2||grid>FX_CARD_GRID)return 0;
    int width=16,height;
    while(width<size)width*=2;
    height=width;
    while((width/size)*(height/size)<cells){if(width<=height)width*=2;else height*=2;}
    if(width>widest||height>widest)return 0;
    a->size=size;a->cells=cells;a->columns=width/size;a->width=width;a->height=height;a->grid=grid;
    /* As many levels as keep the cells whole, and at least 8 texels a side. */
    for(a->levels=1;!(size>>(a->levels-1)&1)&&size>>a->levels>=8&&a->levels<FX_CARD_LEVELS;)a->levels++;
    size_t bytes=0;
    for(int l=0;l<a->levels;l++)bytes+=(size_t)(width>>l)*(size_t)(height>>l)*4;
    uint8_t *all=(uint8_t *)malloc(bytes);a->lit=(uint64_t *)calloc((size_t)cells*(size_t)a->levels,sizeof *a->lit);
    if(!all||!a->lit){free(all);free(a->lit);memset(a,0,sizeof *a);return 0;}
    for(int l=0;l<a->levels;l++){a->texels[l]=all;all+=(size_t)(width>>l)*(size_t)(height>>l)*4;}
    for(int l=0;l<a->levels;l++){
        const int s=size>>l,w=width>>l,h=height>>l;uint8_t *to=a->texels[l];
        for(int i=0;i<w*h;i++){to[i*4]=to[i*4+1]=to[i*4+2]=0;to[i*4+3]=255;}
        for(int c=0;c<cells;c++){
            const int x0=c%a->columns*s,y0=c/a->columns*s;uint64_t lit=l?a->lit[c*a->levels+l-1]:0;
            for(int y=1;y<s-1;y++)for(int x=1;x<s-1;x++){
                uint8_t *t=to+((size_t)(y0+y)*(size_t)w+(size_t)(x0+x))*4;
                if(l){
                    const uint8_t *f=a->texels[l-1]+((size_t)(y0+y)*2*(size_t)(w*2)+(size_t)(x0+x)*2)*4,*g=f+(size_t)(w*2)*4;
                    for(int k=0;k<3;k++)t[k]=(uint8_t)((f[k]+f[k+4]+g[k]+g[k+4]+2)/4);
                }else{
                    const uint8_t *f=pictures+((size_t)c*(size_t)size*(size_t)size+(size_t)y*(size_t)size+(size_t)x)*3;
                    for(int k=0;k<3;k++)t[k]=curve?curve[f[k]]:f[k];
                }
                if(!(t[0]|t[1]|t[2]))continue;
                /* The filter carries this texel half a texel beyond itself on each side. */
                const int gx0=(2*x-1)*grid/(2*s),gx1=((2*x+3)*grid-1)/(2*s),gy0=(2*y-1)*grid/(2*s),gy1=((2*y+3)*grid-1)/(2*s);
                for(int gy=gy0;gy<=gy1&&gy<grid;gy++)for(int gx=gx0;gx<=gx1&&gx<grid;gx++)lit|=(uint64_t)1<<(gy*FX_CARD_GRID+gx);
            }
            a->lit[c*a->levels+l]=lit;
        }
    }
    return 1;
}
/* The corners and triangles of one card. a, b, t: from picture a to picture b. half_px: its half-size on the
 * screen in pixels (or fewer: then a part too many is drawn, never one too few). turn: about the line of sight, in
 * radians. rgb: its colour, light included, 0 to 1. Returns the number of corners; *indices the triangles' corners. */
static inline unsigned fx_card_mesh(const fx_card_atlas *atlas,int a,int b,float t,float half_px,float turn,const float rgb[3],
                                    fx_card_corner corners[FX_CARD_CORNERS],uint16_t index[FX_CARD_INDICES],unsigned *indices){
    const int grid=atlas->grid;const float c=cosf(turn),s=sinf(turn);
    unsigned used=0,n=0;int level=1;
    /* The coarsest level the filter can take from at this size, and one to spare. */
    for(float px=half_px*2.f;px<(float)atlas->size&&level<atlas->levels-1;px*=2.f)level++;
    if(level>atlas->levels-1)level=atlas->levels-1;
    if(t<0)t=0;
    if(t>1)t=1;
    if(a==b)t=0;
    for(int layer=0;layer<2;layer++){
        const int cell=layer?b:a;const float share=layer?t:1.f-t;
        if(cell<0||cell>=atlas->cells||!(share>0))continue;
        uint8_t colour[3];unsigned any=0;
        for(int k=0;k<3;k++){const float v=rgb[k]*share*255.f;colour[k]=(uint8_t)(v<0?0:v>255.f?255.f:v+.5f);any|=colour[k];}
        if(!any)continue;
        const uint64_t lit=atlas->lit[cell*atlas->levels+level];
        const float u0=(float)(cell%atlas->columns)*(float)atlas->size/(float)atlas->width,v0=(float)(cell/atlas->columns)*(float)atlas->size/(float)atlas->height;
        const float du=(float)atlas->size/(float)atlas->width/(float)grid,dv=(float)atlas->size/(float)atlas->height/(float)grid;
        uint16_t at[(FX_CARD_GRID+1)*(FX_CARD_GRID+1)];memset(at,0xff,sizeof at);
        for(int gy=0;gy<grid;gy++)for(int gx=0;gx<grid;gx++){
            if(!(lit>>(gy*FX_CARD_GRID+gx)&1))continue;
            uint16_t q[4];
            for(int k=0;k<4;k++){
                const int ix=gx+(k&1),iy=gy+(k>>1),slot=iy*(FX_CARD_GRID+1)+ix;
                if(at[slot]==0xffff){
                    const float x=2.f*(float)ix/(float)grid-1.f,y=1.f-2.f*(float)iy/(float)grid;
                    fx_card_corner *p=&corners[used];
                    p->x=x*c-y*s;p->y=x*s+y*c;p->depth=1.f;
                    p->u=u0+du*(float)ix;p->v=v0+dv*(float)iy;memcpy(p->rgb,colour,3);
                    at[slot]=(uint16_t)used++;
                }
                q[k]=at[slot];
            }
            /* The seam of each part runs round the middle, so that the sink is the same on all four sides. */
            if((2*gx+1<grid)==(2*gy+1<grid)){index[n++]=q[0];index[n++]=q[1];index[n++]=q[2];index[n++]=q[1];index[n++]=q[3];index[n++]=q[2];}
            else{index[n++]=q[0];index[n++]=q[1];index[n++]=q[3];index[n++]=q[0];index[n++]=q[3];index[n++]=q[2];}
        }
    }
    *indices=n;return used;
}
/* Let a card sink into the surface it burns on (THE SINK, above). Everything in eye space, the eye at 0 and the line of
 * sight along the third axis: centre, the card's middle; half, its half-size; near_plane, the nearest depth drawn;
 * surface, a point of the plane, and normal, the unit normal out of it. Changes the depth and the colour of the corners
 * and leaves out the triangles that have become black. Returns how many indices are left. An eye on or behind the
 * surface changes nothing. */
static inline unsigned fx_card_sink(const double centre[3],double half,double near_plane,const double surface[3],const double normal[3],
                                    fx_card_corner *corners,unsigned used,uint16_t *index,unsigned indices){
    const double d=fabs(centre[2]),margin=.01*half,c=normal[0]*surface[0]+normal[1]*surface[1]+normal[2]*surface[2];
    const double g=sqrt(normal[0]*normal[0]+normal[1]*normal[1]),below=-1./((g>1e-6?g:1e-6)*half);
    unsigned kept=0,sunk=0;
    if(c>-margin)return indices;
    for(unsigned i=0;i<used;i++){
        fx_card_corner *p=&corners[i];
        const double den=normal[0]*(centre[0]+p->x*half)+normal[1]*(centre[1]+p->y*half)+normal[2]*centre[2];
        double w=(.35-(den-c)*below)/.5;            /* (den-c)*below: below the line where they meet, in half-sizes */
        if(den<0.){
            const double at=c/den;                  /* the surface on this line of sight, over the card's depth */
            if(at<1.){const double depth=at*d-margin,first=near_plane*1.0001;p->depth=(float)((depth>first?depth:first)/d);sunk=1;}
        }
        if(w>=1.)continue;
        w=w<0.?0.:w*w*(3.-2.*w);sunk=1;
        p->rgb[0]=(uint8_t)(p->rgb[0]*w+.5);p->rgb[1]=(uint8_t)(p->rgb[1]*w*w+.5);p->rgb[2]=(uint8_t)(p->rgb[2]*w*w*w+.5);
    }
    if(!sunk)return indices;
    for(unsigned i=0;i+2<indices;i+=3){
        const uint8_t *a=corners[index[i]].rgb,*b=corners[index[i+1]].rgb,*e=corners[index[i+2]].rgb;
        if(!(a[0]|a[1]|a[2]|b[0]|b[1]|b[2]|e[0]|e[1]|e[2]))continue;
        for(int k=0;k<3;k++)index[kept+(unsigned)k]=index[i+(unsigned)k];
        kept+=3;
    }
    return kept;
}
#endif
