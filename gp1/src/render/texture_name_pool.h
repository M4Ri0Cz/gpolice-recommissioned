/* Game-thread reservations for queued glGenTextures. Only the suffix
 * [capacity - available, capacity) is owned by the pool, in delivery order.
 * The GL types and APIENTRY come from the including translation unit. */
#ifndef GP_TEXTURE_NAME_POOL_H
#define GP_TEXTURE_NAME_POOL_H
#include <string.h>

enum { GP_TEXTURE_NAME_CAPACITY = 64 };
typedef struct {
    GLuint names[GP_TEXTURE_NAME_CAPACITY];
    unsigned available;
} gp_texture_name_pool;

typedef void (APIENTRY *gp_generate_names)(GLsizei,GLuint *);
typedef void (APIENTRY *gp_delete_names)(GLsizei,const GLuint *);

/* OpenGL reserves distinct, nonzero names. Stage a refill before committing
 * it so a failed reservation cannot consume the caller's existing supply. */
static int gp_texture_names_take(gp_texture_name_pool *pool,GLsizei count,GLuint *out,
                                 gp_generate_names generate,gp_delete_names discard){
    if(count<=0 || count>GP_TEXTURE_NAME_CAPACITY){
        generate(count,out);
        return 1; /* preserve GL's own contract outside the pooled range */
    }
    const unsigned wanted=(unsigned)count, held=pool->available;
    if(held>GP_TEXTURE_NAME_CAPACITY)return 0;
    if(held<wanted){
        const unsigned space=GP_TEXTURE_NAME_CAPACITY-held;
        GLuint fresh[GP_TEXTURE_NAME_CAPACITY]={0};
        generate((GLsizei)space,fresh);
        for(unsigned i=0;i<space;i++)if(!fresh[i]){
            discard((GLsizei)space,fresh); /* GL ignores zero entries */
            return 0;
        }
        /* Consume old reservations first, even for repeated grouped requests. */
        if(held)memmove(pool->names,pool->names+space,held*sizeof *out);
        memcpy(pool->names+held,fresh,space*sizeof *out);
        pool->available=GP_TEXTURE_NAME_CAPACITY;
    }
    memcpy(out,pool->names+GP_TEXTURE_NAME_CAPACITY-pool->available,wanted*sizeof *out);
    pool->available-=wanted;
    return 1;
}

static void gp_texture_names_close(gp_texture_name_pool *pool,gp_delete_names discard){
    if(pool->available && pool->available<=GP_TEXTURE_NAME_CAPACITY)
        discard((GLsizei)pool->available,pool->names+GP_TEXTURE_NAME_CAPACITY-pool->available);
    pool->available=0;
}
#endif
