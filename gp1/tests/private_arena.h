/* Private unit-test arena with the same address model as the native host.
 * Linux MAP_FIXED_NOREPLACE is deliberately used instead of clobbering mappings. */
#ifndef GP_TEST_PRIVATE_ARENA_H
#define GP_TEST_PRIVATE_ARENA_H
#include <assert.h>
#include <stdlib.h>
#ifndef _WIN32
#include <sys/mman.h>
#endif
static void gp_test_arena_begin(size_t end){
#ifdef HLE_FLAT
    void *p=mmap((void *)0x400000,end-0x400000,PROT_READ|PROT_WRITE,
        MAP_PRIVATE|MAP_ANONYMOUS|0x100000, -1,0);
    assert(p==(void *)0x400000);g_mem_base=0;
#else
    g_mem_base=(ptrdiff_t)(uintptr_t)calloc(1,end);assert(g_mem_base);
#endif
}
static void gp_test_arena_end(size_t end){
#ifdef HLE_FLAT
    assert(!munmap((void *)0x400000,end-0x400000));
#else
    (void)end;free((void *)(uintptr_t)g_mem_base);g_mem_base=0;
#endif
}
#endif
