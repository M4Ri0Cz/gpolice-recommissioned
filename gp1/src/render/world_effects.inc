/* Original world submission interleaves opaque meshes and blended effects.
 * Keep the latter until all receivers and stencil shadows are complete. This
 * arena owns the transient vertices/indices, while texture handles stay live. */
static int fx_art_settle(void); /* fx_art.inc: the fire cards still waiting go into the queue */
static size_t world_effects_packet_size(const frontend_command *c){
    return sizeof *c+(size_t)c->vertices*sizeof(gp_render_vertex)+(size_t)c->indices*sizeof(uint32_t);
}
static int world_effects_uses_texture(uint32_t texture){
    if(!texture)return 0;
    for(size_t offset=0;offset<world_effects.size;){
        frontend_command c;memcpy(&c,world_effects.bytes+offset,sizeof c);
        if(c.texture==texture)return 1;
        offset+=world_effects_packet_size(&c);
    }
    return 0;
}
static int world_effects_capture(GLenum primitive,const gp_render_material *material,uint32_t texture,
    const gp_render_vertex *vertices,size_t vertex_count,const uint32_t *indices,size_t index_count,
    float visibility,const uint8_t fog[3]){
    frontend_command c={0};
    c.primitive=primitive;c.texture=texture;c.material=*material;
    c.vertices=(uint32_t)vertex_count;c.indices=(uint32_t)index_count;c.visibility=visibility;memcpy(c.fog,fog,3);
    size_t size=world_effects_packet_size(&c);
    if(size>SIZE_MAX-world_effects.size)return fail("World effects queue exceeds address space");
    size_t needed=world_effects.size+size;
    if(needed>world_effects.capacity){
        size_t capacity=world_effects.capacity?world_effects.capacity:65536;
        while(capacity<needed)capacity=capacity>SIZE_MAX/2?needed:capacity*2;
        uint8_t *bytes=realloc(world_effects.bytes,capacity);
        if(!bytes)return fail("Cannot allocate world effects queue");
        world_effects.bytes=bytes;world_effects.capacity=capacity;
    }
    uint8_t *dest=world_effects.bytes+world_effects.size;
    size_t vb=vertex_count*sizeof *vertices;
    memcpy(dest,&c,sizeof c);memcpy(dest+sizeof c,vertices,vb);
    memcpy(dest+sizeof c+vb,indices,index_count*sizeof *indices);
    world_effects.size=needed;return 1;
}
int gp_render_world_effects_begin(void){
    if(!owner()||!r.frame_open||r.frame_phase!=GP_RENDER_GAME)return fail("World effects need a gameplay frame");
    if(world_effects.active||world_effects.size)return fail("World effects queue already open");
    world_effects.active=1;return 1;
}
int gp_render_world_effects_end(void){
    world_effects.active=0;
    if(!fx_art_settle())return 0;
    if(!world_effects.size)return 1;
    if(!owner()||!r.frame_open||!flush_draws())return 0;
    /* The smoke's screen rectangle, for its copy of the depth (surface_pass.inc). */
    surface_smoke_queue_begin();
    for(size_t offset=0;soft_smoke.queued&&offset<world_effects.size;){
        frontend_command c;const uint8_t *bytes=world_effects.bytes+offset;
        memcpy(&c,bytes,sizeof c);
        surface_smoke_queue_add(&c.material,c.texture,(const void *)(bytes+sizeof c),c.vertices);
        offset+=world_effects_packet_size(&c);
    }
    int ok=1;
    for(size_t offset=0;ok&&offset<world_effects.size;){
        frontend_command c;const uint8_t *bytes=world_effects.bytes+offset;
        memcpy(&c,bytes,sizeof c);
        const gp_render_vertex *vertices=(const void *)(bytes+sizeof c);
        const uint32_t *indices=(const void *)(bytes+sizeof c+(size_t)c.vertices*sizeof *vertices);
        ok=submit_gpu(c.primitive,&c.material,c.texture,vertices,c.vertices,indices,c.indices,c.visibility,c.fog);
        offset+=world_effects_packet_size(&c);
    }
    if(ok){world_effects.size=0;ok=flush_draws();}
    surface_smoke_queue_end();
    return ok;
}
