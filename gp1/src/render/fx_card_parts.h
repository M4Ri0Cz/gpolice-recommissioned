/* Small pictures on flat cards: several to a place of a card atlas (fx_card.h).
 *
 * A place may be divided into 2 x 2 or 4 x 4 parts, each a picture of its own with a black rim. Such a picture is drawn
 * on one flat quad: it has no grid, and its depth is that of its middle. Between two pictures the card is
 * both, one over the other in the same draw, as with the large ones: at most 4 triangles. A place that is one whole
 * picture can be drawn so too (parts 1). It is cut to the smallest rectangle of the atlas' grid that holds its light,
 * which leaves out only what would add black.
 *
 * LEVELS. fx_card_atlas_build() keeps the rim of a whole place black at every level and knows nothing of its parts.
 * fx_card_atlas_divide() makes the levels of a divided place again, as plain means: a black rim at every level would
 * take half the light of a picture of 32 texels. A part never mixes with its neighbour in them, because the atlas'
 * last level still has 8 texels a place, 2 a part; what the filter can take from the next part is less than a texel of
 * its rim there. Since the coarse levels now reach the rim of the place itself, a divided place wants black places round
 * it, or others of its kind. */
#ifndef FX_CARD_PARTS_H
#define FX_CARD_PARTS_H
#include "../../../shared/fx_card.h"

enum { FX_CARD_PART_CORNERS=8, FX_CARD_PART_INDICES=12 };

/* The smaller levels of a divided place: call it between fx_card_atlas_build() and the upload. */
static inline void fx_card_atlas_divide(fx_card_atlas *a,int place){
    for(int l=1;l<a->levels;l++){
        const int s=a->size>>l,w=a->width>>l,x0=place%a->columns*s,y0=place/a->columns*s;
        for(int y=0;y<s;y++)for(int x=0;x<s;x++){
            uint8_t *t=a->texels[l]+((size_t)(y0+y)*(size_t)w+(size_t)(x0+x))*4;
            const uint8_t *f=a->texels[l-1]+((size_t)(y0+y)*2*(size_t)(w*2)+(size_t)(x0+x)*2)*4,*g=f+(size_t)(w*2)*4;
            for(int k=0;k<3;k++)t[k]=(uint8_t)((f[k]+f[k+4]+g[k]+g[k+4]+2)/4);
        }
    }
}
/* The smaller levels of a place as plain means of its first level, each rounded once and to the even number: what a picture
 * holds that brings its own smaller copies, made that way (numpy's round). */
static inline void fx_card_atlas_means(fx_card_atlas *a,int place){
    for(int l=1;l<a->levels;l++){
        const int s=a->size>>l,n=1<<l,w=a->width>>l,x0=place%a->columns,y0=place/a->columns;const unsigned all=1u<<(2*l);
        for(int y=0;y<s;y++)for(int x=0;x<s;x++)for(int k=0;k<3;k++){
            unsigned sum=0;
            for(int j=0;j<n;j++)for(int i=0;i<n;i++)sum+=a->texels[0][((size_t)(y0*a->size+y*n+j)*(size_t)a->width+(size_t)(x0*a->size+x*n+i))*4+(size_t)k];
            const unsigned whole=sum/all,rest=(sum%all)*2;
            a->texels[l][((size_t)(y0*s+y)*(size_t)w+(size_t)(x0*s+x))*4+(size_t)k]=(uint8_t)(whole+(rest>all||(rest==all&&(whole&1))));
        }
    }
}
/* The corners and triangles of one card. first: the set's first place; parts: pictures a side of a place. a, b, t: from
 * picture a of the set to picture b. half_px: the card's half-size on the screen in pixels (or fewer: then too little is
 * cut off, never too much). turn: about the line of sight, in radians. mirror: the picture is the other way round. rgb: its colour, light included, 0 to 1. Returns the number of corners; *indices the triangles' corners. */
static inline unsigned fx_card_part_mesh(const fx_card_atlas *atlas,int first,int parts,int a,int b,float t,float half_px,float turn,int mirror,const float rgb[3],
                                         fx_card_corner corners[FX_CARD_PART_CORNERS],uint16_t index[FX_CARD_PART_INDICES],unsigned *indices){
    const float c=cosf(turn),s=sinf(turn),du=(float)(atlas->size/parts)/(float)atlas->width,dv=(float)(atlas->size/parts)/(float)atlas->height;
    unsigned used=0,n=0;int level=1;
    /* As fx_card_mesh(): the coarsest level the filter can take from at this size, and one to spare. */
    for(float px=half_px*2.f;px<(float)(atlas->size/parts)&&level<atlas->levels-1;px*=2.f)level++;
    if(level>atlas->levels-1)level=atlas->levels-1;
    if(!(t>0)||a==b)t=0;
    if(t>1)t=1;
    for(int layer=0;layer<2;layer++){
        const int picture=layer?b:a,place=first+picture/(parts*parts),part=picture%(parts*parts);const float share=layer?t:1.f-t;
        if(picture<0||place>=atlas->cells||!(share>0))continue;
        uint8_t colour[3];unsigned any=0;
        for(int k=0;k<3;k++){const float v=rgb[k]*share*255.f;colour[k]=(uint8_t)(v<0?0:v>255.f?255.f:v+.5f);any|=colour[k];}
        if(!any)continue;
        float cut[4]={0,1.f,0,1.f};                  /* left, right, top, bottom of what is drawn of the picture */
        if(parts==1){
            const uint64_t lit=atlas->lit[place*atlas->levels+level];int edge[4]={FX_CARD_GRID,0,FX_CARD_GRID,0};
            if(!lit)continue;
            for(int g=0;g<FX_CARD_GRID*FX_CARD_GRID;g++)if(lit>>g&1){
                const int x=g%FX_CARD_GRID,y=g/FX_CARD_GRID;
                if(x<edge[0])edge[0]=x;
                if(x>=edge[1])edge[1]=x+1;
                if(y<edge[2])edge[2]=y;
                if(y>=edge[3])edge[3]=y+1;
            }
            for(int k=0;k<4;k++)cut[k]=(float)edge[k]/(float)atlas->grid;
        }
        const float u0=(float)(place%atlas->columns*parts+part%parts)*du,v0=(float)(place/atlas->columns*parts+part/parts)*dv;
        const uint16_t base=(uint16_t)used;
        for(int k=0;k<4;k++){                        /* upper left, upper right, lower left, lower right */
            const float at_u=cut[(k&1)!=(mirror!=0)],at_v=cut[2+(k>>1)],x=mirror?1.f-2.f*at_u:2.f*at_u-1.f,y=1.f-2.f*at_v;fx_card_corner *p=&corners[used++];
            p->x=x*c-y*s;p->y=x*s+y*c;p->depth=1.f;memcpy(p->rgb,colour,3);
            p->u=u0+du*at_u;p->v=v0+dv*at_v;
        }
        static const uint8_t quad[6]={0,1,2,1,3,2};
        for(int k=0;k<6;k++)index[n++]=(uint16_t)(base+quad[k]);
    }
    *indices=n;return used;
}
#endif
