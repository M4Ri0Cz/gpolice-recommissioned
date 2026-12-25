/* No context required. Exercise the same allocation policy as both queues. */
#include <assert.h>
#include <stdio.h>
typedef unsigned GLuint;
typedef int GLsizei;
#define APIENTRY
#include "texture_name_pool.h"

enum { N=GP_TEXTURE_NAME_CAPACITY };
static unsigned generated,returned,discarded,calls,discard_start;
static int omit=-1,last_request;

static GLuint name(unsigned i){return 17u+37u*i;}
static void generate(GLsizei n,GLuint *out){
    calls++;
    last_request=n;
    for(int i=0;i<n;i++)if(i!=omit)out[i]=name(generated++);
}
static void discard(GLsizei n,const GLuint *ids){
    for(int i=0;i<n;i++)if(ids[i]){
        assert(ids[i]==name(discard_start+discarded));
        discarded++;
    }
}
static int take(gp_texture_name_pool *pool,int n,GLuint *out){
    return gp_texture_names_take(pool,n,out,generate,discard);
}
static void request(gp_texture_name_pool *pool,int n){
    GLuint out[N+2]={0};
    unsigned have=pool->available,before=calls;
    assert(take(pool,n,out+1));
    assert(!out[0]&&!out[n+1]);
    assert(calls==before+(have<(unsigned)n));
    if(calls!=before)assert(last_request==(int)(N-have));
    for(int i=1;i<=n;i++)assert(out[i]==name(returned++));
    assert(pool->available<=N&&pool->available==generated-returned);
}
static void close_pool(gp_texture_name_pool *pool){
    if(!discarded)discard_start=returned;
    gp_texture_names_close(pool,discard);
    gp_texture_names_close(pool,discard);
    assert(!pool->available&&returned+discarded==generated);
    generated=returned=discarded=calls=0;
}
int main(void){
    gp_texture_name_pool pool={0};
    for(int have=0;have<=N;have++)for(int n=1;n<=N;n++){
        if(have==N){
            for(int i=0;i<N;i++)pool.names[i]=name(generated++);
            pool.available=N;
        }else if(have)request(&pool,N-have);
        request(&pool,n);
        close_pool(&pool);
    }
    for(int i=0;i<10000;i++)request(&pool,i%3==0?5:1);
    close_pool(&pool);

    /* A failed refill returns its fresh reservations only. Check the original
     * suffix independently, then drain it and account for the discarded batch. */
    for(int missing=0;missing<N-4;missing++){
        request(&pool,N-4);
        gp_texture_name_pool saved=pool;
        GLuint out[5]={0};
        discard_start=generated; /* The failed refill follows the original batch. */
        omit=missing;
        assert(!take(&pool,5,out));
        assert(pool.available==saved.available&&!memcmp(pool.names,saved.names,sizeof pool.names));
        assert(discarded==N-4-1);
        for(int i=0;i<5;i++)assert(!out[i]);
        omit=-1;
        assert(take(&pool,4,out));
        for(int i=0;i<4;i++)assert(out[i]==name(returned++));
        close_pool(&pool);
    }
    GLuint large[N+1]={0};
    request(&pool,1);
    assert(take(&pool,0,NULL)&&last_request==0);
    assert(take(&pool,-1,NULL)&&last_request==-1);
    assert(take(&pool,N+1,large)&&last_request==N+1);
    assert(pool.available==N-1);
    for(unsigned i=0;i<N+1;i++)assert(large[i]==name(N+i));
    assert(take(&pool,N-1,large));
    for(unsigned i=0;i<N-1;i++)assert(large[i]==name(i+1));
    assert(!pool.available&&calls==4);
    pool.available=N+1;
    assert(!take(&pool,1,large)&&calls==4);
    puts("Texture reservations: all pool states, mixed requests, failed refills and close passed");
}
