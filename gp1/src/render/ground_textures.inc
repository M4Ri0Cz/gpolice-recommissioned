/* Distant-ground composites (GroundDetail sharp/fast, 3 December 2026).
 *
 * The original coarse ground mesh draws 20-odd 32x32 textures that are
 * hand-shrunk composites of 2x2 near road tiles. Their 1-texel markings vanish
 * under mipmapping. When enabled, the renderer replaces each known coarse
 * texture at draw time by a 64x64 composite assembled from the game's own
 * near tiles, at the near tiles' texel density. Nothing is loaded from disk.
 *
 * Identity: a texture's "label hash" numbers its distinct RGB colours in order
 * of first appearance and hashes that label image. Palette gamma changes the
 * colours but not which pixels share a colour, so the key survives the gamma
 * setting. ground_layout.h (generated from frozen-camera geometry) maps each
 * coarse label to four placements of near labels (2x2 affine, offset) in
 * texture-coordinate units. Unknown, emissive or incomplete textures keep the
 * original. A composite is rebuilt when its coarse or source textures change
 * generation (gamma, filtering or mission reloads). */
/* Windows headers define the obsolete near keyword as an empty macro.
 * Keep the frozen layout table and its field names byte-for-byte unchanged. */
#if defined(_WIN32) && defined(near)
#undef near
#endif
#include "ground_layout.h"
static uint64_t ground_label[GP_RENDER_TEXTURE_CAPACITY];
static uint8_t *ground_pixels[GP_RENDER_TEXTURE_CAPACITY];
static uint32_t ground_composite[GP_RENDER_TEXTURE_CAPACITY];      /* coarse slot -> composite handle */
static uint32_t ground_sources[GP_RENDER_TEXTURE_CAPACITY][5];     /* coarse + 4 source handles at build */
static unsigned char ground_failed[GP_RENDER_TEXTURE_CAPACITY];
static int ground_enabled=-1;
static unsigned ground_epoch=1,ground_composite_epoch[GP_RENDER_TEXTURE_CAPACITY];
static unsigned ground_built,ground_substituted;
/* Developer capture cycles live in world_options.c; renderer-only test
 * programs link without it, so the reference is weak. */
int gp_world_ground_textures(void) __attribute__((weak));
void gp_render_ground_textures(int enabled){ground_enabled=!!enabled;}
static int ground_textures_enabled(void){return ground_enabled>0||(gp_world_ground_textures&&gp_world_ground_textures());}
static uint64_t ground_label_hash(int w,int h,const uint8_t *rgba){
    uint32_t colours[1024];unsigned count=0;uint64_t hash=1469598103934665603ull^(uint64_t)w^((uint64_t)h<<16);
    for(int i=0;i<w*h;i++){
        uint32_t c=(uint32_t)rgba[i*4]|(uint32_t)rgba[i*4+1]<<8|(uint32_t)rgba[i*4+2]<<16;unsigned id;
        for(id=0;id<count&&colours[id]!=c;id++){}
        if(id==count){if(count==1024)return 0;colours[count++]=c;}
        hash=(hash^id)*1099511628211ull;
    }
    return hash;
}
static void ground_note_texture(unsigned slot,int w,int h,const uint8_t *rgba){
    if(slot>=GP_RENDER_TEXTURE_CAPACITY)return;
    free(ground_pixels[slot]);ground_pixels[slot]=NULL;ground_label[slot]=0;ground_failed[slot]=0;
    if(w!=32||h!=32||!rgba)return;
    ground_label[slot]=ground_label_hash(w,h,rgba);
    ground_pixels[slot]=malloc(32*32*4);if(ground_pixels[slot])memcpy(ground_pixels[slot],rgba,32*32*4);
}
static void ground_forget_texture(unsigned slot){
    if(slot<GP_RENDER_TEXTURE_CAPACITY){free(ground_pixels[slot]);ground_pixels[slot]=NULL;ground_label[slot]=0;}
}
static const ground_layout_entry *ground_find(uint64_t label){
    for(size_t i=0;i<sizeof ground_layouts/sizeof *ground_layouts;i++)if(ground_layouts[i].coarse==label)return &ground_layouts[i];
    return NULL;
}
static uint32_t ground_source(uint64_t label){
    for(unsigned s=1;s<GP_RENDER_TEXTURE_CAPACITY;s++)
        if(ground_label[s]==label&&ground_pixels[s]&&r.textures[s].object)return (uint32_t)r.textures[s].generation<<16|s;
    return 0;
}
static uint32_t ground_retired[64];static unsigned ground_retired_count;
static void ground_retire(uint32_t handle){
    if(ground_retired_count<64)ground_retired[ground_retired_count++]=handle;
}
static void ground_release_retired(void){
    for(unsigned i=0;i<ground_retired_count;){
        uint32_t h=ground_retired[i];
        if(!texture_object(h)){ground_retired[i]=ground_retired[--ground_retired_count];continue;}
        if(world_effects_uses_texture(h)){i++;continue;}
        gp_render_texture_release(h);ground_retired[i]=ground_retired[--ground_retired_count];
    }
}
static uint32_t ground_substitute(uint32_t texture){
    if(!texture||!ground_textures_enabled())return texture;
    if(ground_retired_count)ground_release_retired();
    unsigned slot=texture&65535;
    if(!slot||slot>=GP_RENDER_TEXTURE_CAPACITY||!ground_label[slot]||ground_failed[slot])return texture;
    uint32_t composite=ground_composite[slot];
    if(composite){
        int valid=texture_object(composite)&&ground_sources[slot][0]==texture&&ground_composite_epoch[slot]==ground_epoch;
        for(int i=1;valid&&i<5;i++)valid=texture_object(ground_sources[slot][i])!=0;
        if(valid){ground_substituted++;return composite;}
        ground_retire(composite);ground_composite[slot]=0;
    }
    const ground_layout_entry *e=ground_find(ground_label[slot]);
    if(!e||r.textures[slot].emission_gain>0||r.textures[slot].emission_mask){ground_failed[slot]=1;return texture;}
    uint32_t src[4];
    for(int q=0;q<4;q++){src[q]=ground_source(e->place[q].near);if(!src[q])return texture;} /* retry later */
    uint8_t out[64*64*4];
    for(int y=0;y<64;y++)for(int x=0;x<64;x++){
        const double u=(x+.5)/64.,v=(y+.5)/64.;int done=0;
        for(int q=0;q<4&&!done;q++){
            const ground_placement *p=&e->place[q];
            const double det=p->m[0]*p->m[3]-p->m[1]*p->m[2];
            const double du=u-p->m[4],dv=v-p->m[5];
            const double nu=( p->m[3]*du-p->m[1]*dv)/det,nv=(-p->m[2]*du+p->m[0]*dv)/det;
            if(nu<0||nu>=1||nv<0||nv>=1)continue;
            const uint8_t *t=ground_pixels[src[q]&65535]+(((int)(nv*32))*32+(int)(nu*32))*4;
            memcpy(out+(y*64+x)*4,t,4);done=1;
        }
        if(!done){ground_failed[slot]=1;return texture;} /* layout does not cover the texture */
    }
    composite=gp_render_texture_rgba(64,64,out,sizeof out,GP_SAMPLE_WORLD);
    if(!composite){ground_failed[slot]=1;return texture;}
    ground_composite[slot]=composite;ground_sources[slot][0]=texture;ground_composite_epoch[slot]=ground_epoch;
    for(int q=0;q<4;q++)ground_sources[slot][q+1]=src[q];
    surface_composite(composite,src);
    ground_built++;
    if(ground_built<=64||!(ground_built%64))fprintf(stderr,"[ground-textures] composite %u for %08x (%016llx)\n",ground_built,texture,(unsigned long long)ground_label[slot]);
    return composite;
}
