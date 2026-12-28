/* Surface classes (docs/SURFACE-SHADING.md#tests): the shared header's
 * numbers, element names and Effects levels, and the generated catalogue's
 * table. The disc check (scripts/catalog_surfaces.py --check, CTest
 * native-surface-catalog) confirms that the rows match the reviewed textures. */
#define GP_SURFACE_MAP_LIGHT 1
#include "../../shared/surface_shading.h"
#include "surface_catalog.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int surface_shading_cxx(void);
int main(void){
    assert(SURFACE_CLASS_NONE==0&&SURFACE_CLASS_MATTE==1&&SURFACE_CLASS_METAL==2&&SURFACE_CLASS_PANES==3&&SURFACE_CLASS_DOME==4);
    static const char *const names[]={"lamps","hold","metal","edge","dome","smoke"};
    for(unsigned i=0;i<SURFACE_ELEMENT_COUNT;i++)assert(!strcmp(surface_element_name(i),names[i]));
    assert(!surface_element_name(SURFACE_ELEMENT_COUNT));
    assert(SURFACE_LAMPS==1&&SURFACE_SMOKE==32);
    assert(SURFACE_ELEMENTS_BUILT==(SURFACE_LAMPS|SURFACE_HOLD|SURFACE_METAL|SURFACE_EDGE|SURFACE_DOME|SURFACE_SMOKE));
    assert(strstr(GP_SURFACE_METAL_GLSL,"vec3 surface_glint(")&&strstr(GP_SURFACE_METAL_GLSL,"vec3 surface_edge("));
    assert(strstr(GP_SURFACE_HOLD_GLSL,"vec3 surface_hold("));
    /* The design's placement, and what a level draws of it: only elements
     * that are both accepted and built. */
    static const unsigned placed[]={0,SURFACE_LAMPS,SURFACE_LAMPS|SURFACE_HOLD|SURFACE_METAL|SURFACE_DOME,(1u<<SURFACE_ELEMENT_COUNT)-1u};
    for(int level=SURFACE_EFFECTS_ORIGINAL;level<=SURFACE_EFFECTS_HIGH;level++){
        assert(surface_effects_placement(level)==placed[level]);
        assert(surface_effects_elements(level)==(placed[level]&(SURFACE_ELEMENTS_ACCEPTED|(level==SURFACE_EFFECTS_HIGH?SURFACE_ELEMENTS_ACCEPTED_HIGH:0u))&SURFACE_ELEMENTS_BUILT));
    }
    assert(surface_effects_placement(-1)==0&&surface_effects_placement(4)==0);
    assert(surface_effects_elements(SURFACE_EFFECTS_ORIGINAL)==0);
    /* Accepted in play on 20 December 2026, joined on 22 December 2026. The dome
     * pulse and the smoke edges are over the limits of Low and Medium; the user
     * accepted their cost for High alone on 23 December 2026. */
    assert(surface_effects_elements(SURFACE_EFFECTS_LOW)==SURFACE_LAMPS);
    assert(surface_effects_elements(SURFACE_EFFECTS_MEDIUM)==(SURFACE_LAMPS|SURFACE_HOLD));
    assert(surface_effects_elements(SURFACE_EFFECTS_HIGH)==(SURFACE_LAMPS|SURFACE_HOLD|SURFACE_DOME|SURFACE_SMOKE));
    assert(surface_effects_elements(-1)==0&&surface_effects_elements(4)==0);
    /* The table: sorted by fingerprint and size, unique, classes 1..4. */
    size_t n=sizeof gp_surface_assets/sizeof *gp_surface_assets;unsigned by_class[SURFACE_CLASS_COUNT]={0},proposed=0;
    assert(n>0);
    for(size_t i=0;i<n;i++){
        const gp_surface_asset *e=&gp_surface_assets[i];
        const int k=e->surface_class&~SURFACE_CLASS_PROPOSED;
        assert(k>SURFACE_CLASS_NONE&&k<SURFACE_CLASS_COUNT);by_class[k]++;proposed+=k!=e->surface_class;
        if(i){const gp_surface_asset *p=&gp_surface_assets[i-1];
            assert(p->hash<e->hash||(p->hash==e->hash&&(p->w<e->w||(p->w==e->w&&p->h<e->h))));}
    }
    assert(by_class[SURFACE_CLASS_MATTE]&&by_class[SURFACE_CLASS_DOME]&&by_class[SURFACE_CLASS_PANES]);
    /* Unlisted and malformed images are class 0. */
    unsigned char pixels[32*32*4];memset(pixels,7,sizeof pixels);
    assert(gp_surface_match(32,32,pixels,sizeof pixels)==0);
    assert(gp_surface_match(32,32,pixels,sizeof pixels-1)==0);
    assert(gp_surface_match(0,32,pixels,0)==0&&gp_surface_match(32,32,NULL,sizeof pixels)==0);
    assert(surface_shading_cxx()==SURFACE_CLASS_DOME);
    printf("PASS surface classes: %zu identities (matte %u, metal %u, panes %u, dome %u; %u proposed); header compiles as C and C++\n",n,by_class[1],by_class[2],by_class[3],by_class[4],proposed);
    return 0;
}
