/* The textures of the fire cards (fx_card.h; docs/WEAPON-EFFECTS.md), and the gathering of their packets.
 *
 * A fire texture differs from the engine's in three ways. It has its own mipmap levels, made per cell. It is always
 * filtered smoothly, whatever Texture Filtering says: that setting is about the engine's textures, and nearest
 * sampling would turn our fire into blocks. And it takes the bloom gain of the material it is drawn with, as our
 * untextured shapes do (bloom_source_gain, bloom_note), not one of its own: image.atlas is 2.
 *
 * Every call here is OpenGL 1.4: RGBA8, sides that are powers of two, clamp to edge, trilinear. */
enum { FX_ART_ATLAS=2, FX_ART_VERTICES=8192, FX_ART_INDICES=24576, FX_ART_WAITS=8 /* the fires' five steps of glare, and rings, flares and lamps */ };
static int fx_art(const image *im){return im->atlas==FX_ART_ATLAS;}
uint32_t gp_render_fx_art(int width,int height,int levels,const uint8_t *const *rgba){
    if(!owner()||!flush_draws())return 0;
    GLint limit=0;gl_GetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    if(width<=0||height<=0||width>limit||height>limit||(width&(width-1))||(height&(height-1))||levels<1||
       !(width>>(levels-1))||!(height>>(levels-1))||!rgba){fail("Invalid fire atlas %d x %d, %d levels (the driver allows %d)",width,height,levels,(int)limit);return 0;}
    unsigned slot;for(slot=1;slot<GP_RENDER_TEXTURE_CAPACITY && (r.textures[slot].object || r.textures[slot].generation==UINT16_MAX);slot++);
    if(slot==GP_RENDER_TEXTURE_CAPACITY){fail("Native texture registry exhausted");return 0;}
    if(!frontend_invalidate())return 0;
    GLuint object;
    if(!new_texture_name(&object,"fire atlas"))return 0;
    gl_BindTexture(GL_TEXTURE_2D,object);gl_PixelStorei(GL_UNPACK_ALIGNMENT,1);
    if(legacy_mode)gl_TexParameteri(GL_TEXTURE_2D,GL_GENERATE_MIPMAP,GL_FALSE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,levels-1);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,levels>1?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    for(int level=0;level<levels;level++)gl_TexImage2D(GL_TEXTURE_2D,level,GL_RGBA8,width>>level,height>>level,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba[level]);
    if(!check_gl_now("fire atlas")){gl_DeleteTextures(1,&object);return 0;}
    image *im=&r.textures[slot];im->generation++;im->object=object;im->emission_mask=0;im->lit_mask=0;im->emission_gain=im->ui_emission_gain=0;im->surface_class=0;
    im->width=width;im->height=height;im->legacy_us=im->legacy_vs=1;
    ground_forget_texture(slot);
    im->mipmaps=1;im->fixed_sampling=1;im->atlas=FX_ART_ATLAS;free(im->hud_glyphs);im->hud_glyphs=NULL;im->hud_glyph_count=0;im->diffuse_smoke=0;im->fx_tag=0;
    im->hud_w=im->hud_h=im->hud_pad=0;im->hud_atlas=im->hud_seen=0;
    return (uint32_t)im->generation<<16 | slot;
}
/* Cards of one atlas and one material become one draw. The world's effects wait in a queue (world_effects.inc) and are
 * drawn in the order they came; light that is added gives the same sum in any order, so a card may wait here for the
 * next one of its kind, whatever other cards come between, until something comes that is not added (smoke), and go out
 * in front of that. */
static struct { frontend_command c;gp_render_vertex vertices[FX_ART_VERTICES];uint32_t indices[FX_ART_INDICES]; } fx_art_wait[FX_ART_WAITS];
static unsigned fx_art_waits;   /* those in use, in the order their first cards came */
static int fx_art_settle(void){
    const unsigned waits=fx_art_waits;int ok=1;fx_art_waits=0;
    for(unsigned i=0;i<waits;i++){
        const frontend_command *c=&fx_art_wait[i].c;
        ok=ok&&world_effects_capture(c->primitive,&c->material,c->texture,fx_art_wait[i].vertices,c->vertices,fx_art_wait[i].indices,c->indices,c->visibility,c->fog);
    }
    return ok;
}
static int fx_art_queue(GLenum primitive,const gp_render_material *material,uint32_t texture,const gp_render_vertex *vertices,size_t vertex_count,
    const uint32_t *indices,size_t index_count,float visibility,const uint8_t fog[3]){
    const int card=texture&&fx_art(&r.textures[texture&65535])&&material->blend==GP_BLEND_ONE_ONE&&primitive==GL_TRIANGLES&&
        vertex_count<=FX_ART_VERTICES&&index_count<=FX_ART_INDICES;
    if(!card){
        if(fx_art_waits&&material->blend!=GP_BLEND_ONE_ONE&&material->blend!=GP_BLEND_ALPHA_ONE&&!fx_art_settle())return 0;
        return world_effects_capture(primitive,material,texture,vertices,vertex_count,indices,index_count,visibility,fog);
    }
    unsigned at=0;
    for(;at<fx_art_waits;at++){
        const frontend_command *c=&fx_art_wait[at].c;
        if(c->texture==texture&&same_material(&c->material,material)&&c->visibility==visibility&&!memcmp(c->fog,fog,3)&&
           vertex_count<=FX_ART_VERTICES-c->vertices&&index_count<=FX_ART_INDICES-c->indices)break;
    }
    if(at==FX_ART_WAITS){if(!fx_art_settle())return 0;at=0;}
    frontend_command *c=&fx_art_wait[at].c;
    if(at==fx_art_waits){
        fx_art_waits++;
        memset(c,0,sizeof *c);c->primitive=primitive;c->texture=texture;c->material=*material;c->visibility=visibility;memcpy(c->fog,fog,3);
    }
    memcpy(fx_art_wait[at].vertices+c->vertices,vertices,vertex_count*sizeof *vertices);
    for(size_t i=0;i<index_count;i++)fx_art_wait[at].indices[c->indices+i]=indices[i]+c->vertices;
    c->vertices+=(uint32_t)vertex_count;c->indices+=(uint32_t)index_count;
    return 1;
}
