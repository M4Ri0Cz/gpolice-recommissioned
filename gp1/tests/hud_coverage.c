#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "../../shared/hud_glyphs.h"
#include "render/hud_coverage.h"
int main(void) {
    unsigned maxrect=0,maxlines=0,tenmax=0,tensum=0;
    unsigned cases=0;
    for(unsigned weight=50;weight<=300;++weight) {
    text_stroke_percent=weight;coverage_scale=0;
    for(unsigned s=3;s<=32;++s) for(unsigned g=0;g<49;++g) {
        struct text_coverage *c=coverage_get(g,s);
        ++cases;assert(!c->failed);
        unsigned char actual[TEXT_MAX_CELL][TEXT_MAX_CELL]={0};
        for(unsigned j=0;j<c->count;++j) {
            const struct text_rect *r=&c->rect[j];
            assert(r->w && r->h && r->x+r->w<=s*6 && r->y+r->h<=s*6);
            for(unsigned y=r->y;y<r->y+r->h;++y) for(unsigned x=r->x;x<r->x+r->w;++x) {
                assert(!actual[y][x]);actual[y][x]=1;
            }
        }
        assert(!memcmp(actual,coverage_mask,sizeof(actual)));
        if(c->count>maxrect) maxrect=c->count;
        if(c->lines>maxlines) maxlines=c->lines;
        if(s==10) {tensum+=c->lines;if(c->lines>tenmax)tenmax=c->lines;}
    }
    }
    printf("%u glyph/scale cases: exact union; no overlap, gaps, overflow or out-of-cell coordinates\nmax_rectangles=%u max_lines=%u scale10_max_lines=%u all_weights_scale10_mean_lines=%.2f cache_bytes=%zu scratch_bytes=%zu\n",cases,maxrect,maxlines,tenmax,(double)tensum/(49*251),sizeof(coverage),sizeof(coverage_mask));
}
