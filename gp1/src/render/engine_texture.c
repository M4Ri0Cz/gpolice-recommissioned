#include "engine_texture.h"
#include "../../../shared/menu_target.h"
#include "smoke_catalog.h"
#define GP_WEAPON_FX_FLARE_ONLY
#include "weapon_fx_catalog.h"
#include "bloom_gamma_catalog.h"
#include "cockpit_lit_catalog.h"
#include "surface_catalog.h"
#include "shadows/cockpit_shadows.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* One metadata entry per nonzero OEM registration index (1..2047). A
 * separate lifecycle reset evicts the prior mission's inactive entries. */
#define TEXTURE_CAPACITY 2048
#define TEXTURE_INDEX_CAPACITY 4096
typedef struct {
    uint32_t handle,address,palette_handle,bitmap_handle,gpu;
    uint64_t descriptor_revision,palette_revision,bitmap_revision;
    unsigned width,height,flags;
    int nearest;
    int menu_word;
    uint8_t *source; /* TEX + PAL + BMP snapshot belonging to this GPU identity. */
    size_t palette_size,bitmap_size;
} texture_entry;
struct gp_engine_textures {
    gp_engine_resources resources;
    texture_entry entries[TEXTURE_CAPACITY];
    /* Slot plus one; zero denotes an empty bucket. Rebuilt after removal so
     * lookup can stop at the first empty bucket without tombstones. */
    uint16_t handle_index[TEXTURE_INDEX_CAPACITY];
    uint32_t menu_shadow_gpu;
    int refreshing;
};
static uint64_t resource_generation=1;
uint64_t gp_engine_resource_generation(void){return resource_generation;}
void gp_engine_resource_changed(void){resource_generation++;}
static unsigned handle_bucket(uint32_t handle){
    handle^=handle>>16;handle*=0x7feb352du;
    handle^=handle>>15;handle*=0x846ca68bu;
    return (handle^(handle>>16))&(TEXTURE_INDEX_CAPACITY-1);
}
static unsigned handle_slot(const gp_engine_textures *cache,uint32_t handle){
    if(!handle)return 0;
    unsigned bucket=handle_bucket(handle);
    for(unsigned probe=0;probe<TEXTURE_INDEX_CAPACITY;probe++){
        unsigned encoded=cache->handle_index[bucket];
        if(!encoded)return 0;
        if(cache->entries[encoded-1].handle==handle)return encoded;
        bucket=(bucket+1)&(TEXTURE_INDEX_CAPACITY-1);
    }
    return 0;
}
static void rebuild_handle_index(gp_engine_textures *cache){
    memset(cache->handle_index,0,sizeof cache->handle_index);
    for(unsigned slot=0;slot<TEXTURE_CAPACITY;slot++){
        if(!cache->entries[slot].handle)continue;
        unsigned bucket=handle_bucket(cache->entries[slot].handle);
        while(cache->handle_index[bucket])bucket=(bucket+1)&(TEXTURE_INDEX_CAPACITY-1);
        cache->handle_index[bucket]=(uint16_t)(slot+1);
    }
}
static unsigned le16(const uint8_t *p){return (unsigned)p[0]|(unsigned)p[1]<<8;}
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
#include "menu_fonts.inc"
#include "hud_art.inc"
static int fail(char *out,size_t size,const char *text){if(out && size)snprintf(out,size,"%s",text);return 0;}
static int effect_trace_enabled(void){
    static int enabled=-1;
    if(enabled<0){const char *value=getenv("GP_EFFECT_TRACE");enabled=value&&value[0]&&strcmp(value,"0")!=0;}
    return enabled;
}
int gp_engine_texture_describe(const uint8_t *data,size_t size,gp_engine_texture_description *out,char *error,size_t error_size){
    if(!data || size!=32 || !out)return fail(error,error_size,"Unsupported TEX descriptor span");
    gp_engine_texture_description d={le16(data),le16(data+2),le16(data+6),le32(data+12),le32(data+16),le32(data+20)};
    /* Both original upload loops consume two horizontal pixels per step. */
    if(!d.width || !d.height || d.width>4096 || d.height>4096 || (d.width&1) || !d.palette_count || d.palette_count>256 || ((d.flags&4) && d.palette_count>16) || !d.palette_handle || !d.bitmap_handle)return fail(error,error_size,"Unsupported TEX dimensions, palette or resource handles");
    *out=d;if(error && error_size)error[0]=0;return 1;
}
int gp_engine_texture_decode(const gp_engine_texture_description *d,const gp_engine_blob *pal,const gp_engine_blob *bmp,gp_engine_image *out,char *error,size_t error_size){
    if(!d || !pal || !bmp || !pal->data || !bmp->data || !out || !d->width || !d->height || d->width>4096 || d->height>4096 || (d->width&1) || !d->palette_count || d->palette_count>256 || ((d->flags&4) && d->palette_count>16))return fail(error,error_size,"Invalid native indexed texture input");
    size_t pixels=(size_t)d->width*d->height,packed=pixels/((d->flags&4)?2:1);
    if(pal->size!=4+(size_t)d->palette_count*3 || le16(pal->data)!=1 || (le16(pal->data+2)&0x7fff)!=d->palette_count)return fail(error,error_size,"Unsupported PAL header or bounded RGB6 span");
    if(bmp->size<12)return fail(error,error_size,"BMP header shorter than 12 bytes");
    if(bmp->size!=12+packed || le16(bmp->data)!=1 || le16(bmp->data+2)!=d->width || le16(bmp->data+4)!=d->height || le16(bmp->data+6)!=d->palette_count || (le16(bmp->data+10)!=0 && le16(bmp->data+10)!=2 && le16(bmp->data+10)!=3)){
        if(error&&error_size)snprintf(error,error_size,
            "Unsupported BMP span/header: TEX %ux%u flags=%04x pal=%u; BMP size=%zu expected=%zu header=%u,%u,%u,%u,%u,%u",
            d->width,d->height,d->flags,d->palette_count,bmp->size,12+packed,
            le16(bmp->data),le16(bmp->data+2),le16(bmp->data+4),
            le16(bmp->data+6),le16(bmp->data+8),le16(bmp->data+10));
        return 0;
    }
    for(size_t i=4;i<pal->size;i++)if(pal->data[i]>63)return fail(error,error_size,"PAL component is outside original RGB6 range");
    uint8_t *rgba=malloc(pixels*4);if(!rgba)return fail(error,error_size,"Native texture allocation failed");
    /* OEM 4A3DF2..4A3E33: low nibble is the left pixel. The colour key
     * originates in TEX bit0 -> registration bit1 -> upload key index0. */
    for(size_t i=0;i<pixels;i++){
        unsigned index=(d->flags&4)?(bmp->data[12+i/2]>>(4*(i&1)))&15:bmp->data[12+i];
        if(index>=d->palette_count){free(rgba);return fail(error,error_size,"BMP index exceeds its original palette");}
        for(unsigned c=0;c<3;c++)rgba[i*4+c]=(uint8_t)(pal->data[4+index*3+c]<<2);
        rgba[i*4+3]=((d->flags&1) && index==0)?0:255;
    }
    gp_engine_image image={d->width,d->height,d->flags,pixels*4,rgba};*out=image;
    if(error && error_size)error[0]=0;
    return 1;
}
void gp_engine_image_free(gp_engine_image *image){if(image){free(image->rgba);memset(image,0,sizeof *image);}}
gp_engine_textures *gp_engine_textures_create(const gp_engine_resources *resources){
    gp_engine_resource_changed();
    if(!resources || !resources->acquire || !resources->release)return NULL;
    gp_engine_textures *cache=calloc(1,sizeof *cache);if(cache)cache->resources=*resources;return cache;
}
void gp_engine_textures_destroy(gp_engine_textures *cache){
    gp_engine_resource_changed();
    if(!cache)return;
    for(unsigned i=0;i<TEXTURE_CAPACITY;i++){if(cache->entries[i].gpu)gp_render_texture_release(cache->entries[i].gpu);free(cache->entries[i].source);}
    if(cache->menu_shadow_gpu)gp_render_texture_release(cache->menu_shadow_gpu);
    free(cache);
}
static int retire_reused_address(gp_engine_textures *cache,texture_entry *slot,
    uint32_t address,char *error,size_t error_size){
    gp_engine_resources *r=&cache->resources;
    /* A new OEM lease proves the descriptor address now belongs to its new
     * handle. Retained original slots may still use the old uploaded GPU
     * image, so only revoke the old CPU-address lookup. Fail closed if the
     * original resident ownership cannot be established. */
    for(unsigned i=0;i<TEXTURE_CAPACITY;i++){
        texture_entry *e=&cache->entries[i];
        if(e==slot||!e->handle||e->address!=address)continue;
        if(!r->address_current||r->address_current(r->context,e->handle,address)!=0)
            return fail(error,error_size,"Resource owner reused a live TEX address without eviction");
    }
    for(unsigned i=0;i<TEXTURE_CAPACITY;i++){
        texture_entry *e=&cache->entries[i];
        if(e!=slot&&e->handle&&e->address==address)e->address=0;
    }
    return 1;
}
int gp_engine_texture_stage(gp_engine_textures *cache,uint32_t handle,int nearest,int *changed,char *error,size_t error_size){
    gp_engine_resource_changed();
    if(!cache||!handle||!changed||(nearest!=0&&nearest!=1))return fail(error,error_size,"Invalid native texture stage");
    unsigned existing=handle_slot(cache,handle);
    texture_entry *slot=existing?&cache->entries[existing-1]:NULL;
    if(!slot)for(unsigned i=0;i<TEXTURE_CAPACITY;i++)if(!cache->entries[i].handle){slot=&cache->entries[i];break;}
    if(!slot)return fail(error,error_size,"Native texture cache capacity reached");
    gp_engine_resources *r=&cache->resources;gp_engine_blob descriptor={0},palette={0},bitmap={0};
    gp_engine_texture_description d={0};int have_d=0,have_p=0,have_b=0,ok=0;
    if(!(have_d=r->acquire(r->context,handle,&descriptor))){fail(error,error_size,"TEX resource unavailable");goto done;}
    if(!descriptor.address||!descriptor.revision||!gp_engine_texture_describe(descriptor.data,descriptor.size,&d,error,error_size))goto done;
    if(!retire_reused_address(cache,slot,descriptor.address,error,error_size))goto done;
    if(!(have_p=r->acquire(r->context,d.palette_handle,&palette))){fail(error,error_size,"PAL resource unavailable");goto done;}
    if(!(have_b=r->acquire(r->context,d.bitmap_handle,&bitmap))){fail(error,error_size,"BMP resource unavailable");goto done;}
    if(!palette.revision||!bitmap.revision){fail(error,error_size,"Resource owner supplied no replacement revision");goto done;}
    *changed=slot->handle!=handle||slot->descriptor_revision!=descriptor.revision||
        slot->palette_handle!=d.palette_handle||slot->bitmap_handle!=d.bitmap_handle||
        slot->palette_revision!=palette.revision||slot->bitmap_revision!=bitmap.revision||slot->nearest!=nearest;
    if(*changed){
        if(slot->gpu&&!gp_render_texture_release(slot->gpu)){fail(error,error_size,"Native texture release failed");goto done;}
        free(slot->source);
        *slot=(texture_entry){handle,descriptor.address,d.palette_handle,d.bitmap_handle,0,descriptor.revision,palette.revision,bitmap.revision,d.width,d.height,d.flags,nearest};
        if(!existing)rebuild_handle_index(cache);
    }else slot->address=descriptor.address;
    if(error&&error_size)error[0]=0;ok=1;
done:
    if(have_b)r->release(r->context,d.bitmap_handle);
    if(have_p)r->release(r->context,d.palette_handle);
    if(have_d)r->release(r->context,handle);
    return ok;
}
int gp_engine_texture_metadata(const gp_engine_textures *cache,uint32_t handle,gp_engine_texture *out){
    if(!cache||!handle||!out)return 0;
    unsigned slot=handle_slot(cache,handle);if(!slot)return 0;
    const texture_entry *e=&cache->entries[slot-1];
    *out=(gp_engine_texture){e->gpu,e->width,e->height,e->flags,e->descriptor_revision};return 1;
}
int gp_engine_texture_ensure(gp_engine_textures *cache,uint32_t handle,char *error,size_t error_size){
    gp_engine_resource_changed();
    if(!cache||!handle)return fail(error,error_size,"Missing staged native texture");
    unsigned slot=handle_slot(cache,handle);if(!slot)return fail(error,error_size,"Missing staged native texture");
    texture_entry *e=&cache->entries[slot-1];
    if(e->gpu){if(error&&error_size)error[0]=0;return 1;}
    return gp_engine_texture_register(cache,handle,e->nearest,error,error_size);
}
/* The OEM relocates resource IDs. Match the packed point bitmap after decode
 * has validated its bounds. Palette gamma can vary independently. */
static int is_menu_target(const gp_engine_texture_description *d,const gp_engine_blob *bmp){
    if(d->width!=32 || d->height!=32 || d->flags!=5 || d->palette_count!=13 || bmp->size!=524)return 0;
    uint64_t hash=UINT64_C(0xcbf29ce484222325);
    for(size_t i=12;i<bmp->size;++i)hash=(hash^bmp->data[i])*UINT64_C(0x100000001b3);
    return hash==UINT64_C(0x90405cdc5107b3c3);
}
int gp_engine_texture_register(gp_engine_textures *cache,uint32_t handle,int nearest,char *error,size_t error_size){
    gp_engine_resource_changed();
    if(!cache || !handle || (nearest!=0 && nearest!=1))return fail(error,error_size,"Invalid native texture registration");
    unsigned existing=handle_slot(cache,handle);
    texture_entry *slot=existing?&cache->entries[existing-1]:NULL;
    if(!slot)for(unsigned i=0;i<TEXTURE_CAPACITY;i++)if(!cache->entries[i].handle){slot=&cache->entries[i];break;}
    if(!slot)return fail(error,error_size,"Native texture cache capacity reached");
    gp_engine_blob descriptor={0},palette={0},bitmap={0};gp_engine_texture_description d;gp_engine_image image={0};int have_descriptor=0,have_palette=0,have_bitmap=0,ok=0;
    gp_engine_resources *r=&cache->resources;
    uint8_t *source=NULL;
    if(cache->refreshing){
        if(!slot->source){fail(error,error_size,"Missing retained texture source");goto done;}
        descriptor=(gp_engine_blob){slot->source,32,slot->address,slot->descriptor_revision};
        palette=(gp_engine_blob){slot->source+32,slot->palette_size,0,slot->palette_revision};
        bitmap=(gp_engine_blob){slot->source+32+slot->palette_size,slot->bitmap_size,0,slot->bitmap_revision};
        if(!gp_engine_texture_describe(descriptor.data,descriptor.size,&d,error,error_size))goto done;
    }else{
    if(!(have_descriptor=r->acquire(r->context,handle,&descriptor))){fail(error,error_size,"TEX resource unavailable");goto done;}
    if(!descriptor.address || !descriptor.revision){fail(error,error_size,"Resource owner supplied no descriptor identity");goto done;}
    if(!retire_reused_address(cache,slot,descriptor.address,error,error_size))goto done;
    if(!gp_engine_texture_describe(descriptor.data,descriptor.size,&d,error,error_size))goto done;
    if(!(have_palette=r->acquire(r->context,d.palette_handle,&palette))){fail(error,error_size,"PAL resource unavailable");goto done;}
    if(!(have_bitmap=r->acquire(r->context,d.bitmap_handle,&bitmap))){fail(error,error_size,"BMP resource unavailable");goto done;}
    if(!palette.revision || !bitmap.revision){fail(error,error_size,"Resource owner supplied no replacement revision");goto done;}
    }
    /* Repeated original registration is reuse, not a reference increment. */
    if(!cache->refreshing && slot->gpu && slot->handle==handle && slot->descriptor_revision==descriptor.revision && slot->palette_handle==d.palette_handle && slot->bitmap_handle==d.bitmap_handle && slot->palette_revision==palette.revision && slot->bitmap_revision==bitmap.revision && slot->nearest==nearest){slot->address=descriptor.address;ok=1;goto done;}
    if(!cache->refreshing){
        if(palette.size>SIZE_MAX-32||bitmap.size>SIZE_MAX-32-palette.size){fail(error,error_size,"Texture source size overflow");goto done;}
        source=malloc(32+palette.size+bitmap.size);
        if(!source){fail(error,error_size,"Texture source allocation failed");goto done;}
        memcpy(source,descriptor.data,32);memcpy(source+32,palette.data,palette.size);memcpy(source+32+palette.size,bitmap.data,bitmap.size);
    }
    if(!gp_engine_texture_decode(&d,&palette,&bitmap,&image,error,error_size))goto done;
    const gp_menu_font *font=menu_font_match(&image);
    const gp_hud_art *hud=hud_art_match(handle,&image,&bitmap);
    if(getenv("GP_MENU_FONT_TRACE")&&d.width<=64&&d.height<=64)fprintf(stderr,"[menu-font-match] handle=%u dims=%ux%u replacement=%d\n",handle,d.width,d.height,font!=NULL);
    if(font&&d.width==32&&!cache->menu_shadow_gpu){
        static const uint8_t clear[4]={0,0,0,0};
        cache->menu_shadow_gpu=gp_render_texture_rgba(1,1,clear,4,1);
        if(!cache->menu_shadow_gpu){fail(error,error_size,"Menu shadow texture allocation failed");goto done;}
    }
    uint32_t gpu;
    if(is_menu_target(&d,&bitmap)){
        size_t bytes=(size_t)GP_MENU_TARGET_SIZE*GP_MENU_TARGET_SIZE*4;
        uint8_t *pixels=malloc(bytes);
        if(pixels){
            gp_menu_target_pixels(pixels);
            gpu=gp_render_texture_rgba(GP_MENU_TARGET_SIZE,GP_MENU_TARGET_SIZE,pixels,bytes,GP_SAMPLE_UI_TRILINEAR);
            free(pixels);
        }else gpu=0;
        if(!gpu)gpu=gp_render_texture_rgba(d.width,d.height,image.rgba,image.bytes,nearest);
    }else if(hud)gpu=gp_render_texture_rgba((int)hud->hw,(int)hud->hh,hud->pixels,hud->bytes,1);
    else if(font)gpu=gp_render_texture_rgba((int)font->hw,(int)font->hh,font->pixels,font->bytes,nearest);
    else gpu=gp_render_texture_rgba((int)d.width,(int)d.height,image.rgba,image.bytes,nearest);
    if(!gpu){fail(error,error_size,gp_render_error());goto done;}
    if(hud&&(!gp_render_texture_hud(gpu,hud->w,hud->h,hud->pad,hud->atlas)||
       (hud->glyph_count&&!gp_render_texture_hud_glyphs(gpu,hud->glyph,hud->glyph_count)))){
        gp_render_texture_release(gpu);fail(error,error_size,gp_render_error());goto done;
    }
    /* Authored phosphor is the inner glow; classify a weaker outer halo. */
    if((hud||font)&&!gp_render_texture_ui_emission(gpu,hud?.20f:.28f)){
        gp_render_texture_release(gpu);fail(error,error_size,gp_render_error());goto done;
    }
    if(hud&&getenv("GP_HUD_TRACE"))fprintf(stderr,"[hud-match] handle=%08x source=%ux%u gpu=%u art=%ux%u atlas=%u\n",handle,d.width,d.height,gpu,hud->hw,hud->hh,hud->atlas);
    const gp_bloom_asset *emitter=gp_render_is_legacy()?NULL:gp_bloom_match(d.width,d.height,image.rgba,image.bytes);
    /* Gamma changes RGB6 palette values before native decode. Match only
     * precomputed exact original variants, retaining reviewed masks/gains. */
    if(!emitter&&!gp_render_is_legacy())emitter=gp_bloom_match_gamma(d.width,d.height,image.rgba,image.bytes);
    if(getenv("GP_BLOOM_TRACE")){
        uint64_t hash=UINT64_C(0xcbf29ce484222325);
        for(size_t i=0;i<image.bytes;i++)hash=(hash^image.rgba[i])*UINT64_C(0x100000001b3);
        fprintf(stderr,"[bloom-source] handle=%u gpu=%u size=%ux%u hash=%016llx gain=%.2f\n",handle,gpu,d.width,d.height,(unsigned long long)hash,emitter?emitter->gain:0);
    }
    if(emitter&&!hud&&!font){
        size_t pixels=(size_t)d.width*d.height;uint8_t *mask=NULL;
        if(emitter->mask>=0){
            mask=malloc(pixels);if(!mask){gp_render_texture_release(gpu);fail(error,error_size,"Emission mask allocation failed");goto done;}
            for(size_t i=0;i<pixels;i++)mask[i]=(gp_bloom_masks[emitter->mask+i/8]>>(i%8)&1)?255:0;
        }
        int classified=gp_render_texture_emission(gpu,emitter->gain,mask,mask?pixels:0);free(mask);
        if(!classified){gp_render_texture_release(gpu);fail(error,error_size,"Emission registration failed");goto done;}
        if(getenv("GP_BLOOM_TRACE"))fprintf(stderr,"[bloom-texture] handle=%u gpu=%u gain=%.2f mask=%d\n",handle,gpu,emitter->gain,emitter->mask>=0);
    }
    /* Surface class (docs/SURFACE-SHADING.md): exact reviewed images, raw or
     * under any original gamma palette; never on the legacy renderer. */
    const int surface_class=hud||font||gp_render_is_legacy()?0:gp_surface_match(d.width,d.height,image.rgba,image.bytes);
    if(surface_class&&!gp_render_texture_surface(gpu,surface_class)){
        gp_render_texture_release(gpu);fail(error,error_size,gp_render_error());goto done;
    }
    /* Cockpit screens and lamps (docs/SHADOWS.md#cockpit-shadows): exact
     * reviewed images, raw or under any original gamma palette. */
    const gp_cockpit_lit_asset *lit=hud||font?NULL:gp_cockpit_lit_match(d.width,d.height,image.rgba,image.bytes);
    if(lit){
        size_t pixels=(size_t)d.width*d.height;uint8_t *mask=malloc(pixels);
        if(!mask){gp_render_texture_release(gpu);fail(error,error_size,"Cockpit lit mask allocation failed");goto done;}
        for(size_t i=0;i<pixels;i++)mask[i]=(gp_cockpit_lit_masks[lit->mask+i/8]>>(i%8)&1)?255:0;
        int registered=gp_render_texture_cockpit_lit(gpu,mask,pixels,GP_COCKPIT_LIT_GAIN);free(mask);
        if(!registered){gp_render_texture_release(gpu);fail(error,error_size,gp_render_error());goto done;}
        if(getenv("GP_BLOOM_TRACE"))fprintf(stderr,"[cockpit-lit] handle=%u gpu=%u size=%ux%u\n",handle,gpu,d.width,d.height);
    }
    /* The lens flare images, for the remastered effects (docs/WEAPON-EFFECTS.md#flare). */
    const unsigned flare=hud||font?0:gp_weapon_fx_flare(d.width,d.height,image.rgba,image.bytes);
    if(flare&&!gp_render_texture_tag(gpu,flare)){
        gp_render_texture_release(gpu);fail(error,error_size,gp_render_error());goto done;
    }
    int diffuse=gp_smoke_image(d.width,d.height,image.rgba,image.bytes);
    if(diffuse&&!gp_render_texture_diffuse_smoke(gpu,1)){
        gp_render_texture_release(gpu);fail(error,error_size,gp_render_error());goto done;
    }
    if(effect_trace_enabled()){
        if(diffuse)fprintf(stderr,"[smoke-texture] handle=%u gpu=%u exact original smoke/steam image\n",handle,gpu);
        const uint8_t *p=palette.data;
        fprintf(stderr,"[effect-texture] handle=%u gpu=%u dims=%ux%u flags=%04x palette0_rgb=%u,%u,%u palette0_alpha=%u nearest=%d\n",
            handle,gpu,d.width,d.height,d.flags,(unsigned)p[4]*4,(unsigned)p[5]*4,(unsigned)p[6]*4,
            (d.flags&1)?0u:255u,nearest);
    }
    if(slot->gpu && !gp_render_texture_release(slot->gpu)){gp_render_texture_release(gpu);fail(error,error_size,"Native texture release failed");goto done;}
    if(cache->refreshing){source=slot->source;}else free(slot->source);
    *slot=(texture_entry){handle,descriptor.address,d.palette_handle,d.bitmap_handle,gpu,descriptor.revision,palette.revision,bitmap.revision,d.width,d.height,d.flags,nearest,font&&d.width==32,source,palette.size,bitmap.size};
    source=NULL; /* Ownership transfers only after a successful replacement. */
    if(!existing)rebuild_handle_index(cache);
    ok=1;
done:
    free(source);
    gp_engine_image_free(&image);
    if(have_bitmap)r->release(r->context,d.bitmap_handle);
    if(have_palette)r->release(r->context,d.palette_handle);
    if(have_descriptor)r->release(r->context,handle);
    if(ok && error && error_size)error[0]=0;
    return ok;
}
int gp_engine_texture_remove(gp_engine_textures *cache,uint32_t handle){
    gp_engine_resource_changed();
    if(!cache || !handle)return 0;
    unsigned slot=handle_slot(cache,handle);if(!slot)return 0;
    texture_entry *e=&cache->entries[slot-1];
    if(e->gpu && !gp_render_texture_release(e->gpu))return 0;
    free(e->source);memset(e,0,sizeof *e);rebuild_handle_index(cache);return 1;
}
/* The OEM menu-word owner stores the face and derived shadow in adjacent
 * twelve-byte resource slots. Only a positively identified replacement face
 * enables suppression of its old pixel shadow; v3 already carries a smooth
 * outline and shadow. Query-time selection also handles either upload order. */
static uint32_t texture_gpu(const gp_engine_textures *cache,const texture_entry *e){
    if(cache->menu_shadow_gpu && e->handle>=12){
        unsigned face=handle_slot(cache,e->handle-12);
        if(face && cache->entries[face-1].menu_word && cache->entries[face-1].gpu)
            return cache->menu_shadow_gpu;
    }
    return e->gpu;
}
int gp_engine_texture_find(const gp_engine_textures *cache,uint32_t address,gp_engine_texture *out){
    if(!cache || !address || !out)return 0;
    for(unsigned i=0;i<TEXTURE_CAPACITY;i++){const texture_entry *e=&cache->entries[i];if(e->handle && e->gpu && e->address==address){*out=(gp_engine_texture){texture_gpu(cache,e),e->width,e->height,e->flags,e->descriptor_revision};return 1;}}
    return 0;
}
int gp_engine_texture_find_handle(const gp_engine_textures *cache,uint32_t handle,gp_engine_texture *out){
    if(!cache || !handle || !out)return 0;
    unsigned slot=handle_slot(cache,handle);if(!slot)return 0;
    const texture_entry *e=&cache->entries[slot-1];if(!e->gpu)return 0;
    *out=(gp_engine_texture){texture_gpu(cache,e),e->width,e->height,e->flags,e->descriptor_revision};return 1;
}

int gp_engine_textures_suspend(gp_engine_textures *cache){
    gp_engine_resource_changed();
    if(!cache)return 0;
    if(cache->menu_shadow_gpu){if(!gp_render_texture_release(cache->menu_shadow_gpu))return 0;cache->menu_shadow_gpu=0;}
    for(unsigned i=0;i<TEXTURE_CAPACITY;i++)if(cache->entries[i].gpu){if(!gp_render_texture_release(cache->entries[i].gpu))return 0;cache->entries[i].gpu=0;}
    return 1;
}
int gp_engine_textures_prepare(gp_engine_textures *cache,char *error,size_t size){
    gp_engine_resource_changed();
    if(!cache)return fail(error,size,"Missing native texture owner");
    for(unsigned i=0;i<TEXTURE_CAPACITY;i++)if(cache->entries[i].handle && !gp_engine_texture_register(cache,cache->entries[i].handle,cache->entries[i].nearest,error,size))return 0;
    return 1;
}

/* Style changes run after the frame, when the OEM archive can be unprepared.
 * Rebuild only published images from their own retained source identity. Never
 * load dormant mission resources or eagerly decode staged/unused textures. */
int gp_engine_textures_refresh(gp_engine_textures *cache,char *error,size_t size){
    gp_engine_resource_changed();
    if(!cache)return fail(error,size,"Missing native texture owner");
    cache->refreshing=1;int ok=1;
    for(unsigned i=0;i<TEXTURE_CAPACITY;i++)if(cache->entries[i].source){
        if(!gp_engine_texture_register(cache,cache->entries[i].handle,cache->entries[i].nearest,error,size)){ok=0;break;}
    }
    cache->refreshing=0;return ok;
}
