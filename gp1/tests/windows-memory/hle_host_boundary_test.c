#include <stdint.h>
#include <stdio.h>
#include <windows.h>
#include "host.h"
#include "win32hle.h"

#define TEST_FUNCTION_VA 0x00401000u
#define WORKERS 4u
#define ITERATIONS 1000u

static volatile uint32_t serialized_updates;
static uint32_t thread_stacks[WORKERS];
static uint32_t thread_tibs[WORKERS];
static int thread_failures[WORKERS];
static int failures;

/* The boundary-only fixture has no kernel32 module; sampled diagnostics use
 * the native thread error slot when reporting this fixture's test shims. */
uint32_t hle_get_last_error(void) { return GetLastError(); }

static void lifted_add(void) {
    g_eax = MEM32(g_esp + 4u) + MEM32(g_esp + 8u);
}

static void shim_increment(void) {
    RET(A32(0) + 0x10u, 1);
}

static const win32hle_shim test_shims[] = {
    {"Phase1DTestIncrement", shim_increment},
    {NULL, NULL}
};

const recomp_dispatch_entry_t recomp_dispatch_table[] = {
    {TEST_FUNCTION_VA, lifted_add}
};
const uint32_t recomp_dispatch_count = 1;

static void check(const char *name, int passed) {
    if (!passed) { fprintf(stderr, "FAIL: %s\n", name); ++failures; }
}

static DWORD WINAPI worker(void *opaque) {
    uint32_t index = (uint32_t)(uintptr_t)opaque;
    uint32_t expected = 0xD00D0000u | index;
    mach_enter();
    thread_stacks[index] = g_esp;
    thread_tibs[index] = g_fs_base;
    if (!g_fs_base || MEM32(g_fs_base + 0x18u) != g_fs_base) thread_failures[index] = 1;

    for (uint32_t i = 0; i < ITERATIONS; ++i) {
        g_eax = expected;
        mach_enter();
        if (g_eax != expected) thread_failures[index] = 1;
        mach_leave();
        if (g_eax != expected) thread_failures[index] = 1;
        ++serialized_updates;
    }
    mach_leave();
    return 0;
}

int main(void) {
    hle_mem_init();
    check("guest memory initialization is repeatable", (hle_mem_init(), g_mem_base != 0));

    mach_enter();
    uint32_t initial_eax = 0xA55A1234u;
    g_eax = initial_eax;
    const uint32_t args[2] = {19u, 23u};
    check("guest register machine initializes a simulated TIB",
          g_fs_base != 0 && MEM32(g_fs_base + 0x18u) == g_fs_base);
    check("native-to-guest call uses the 32-bit guest argument stack",
          hle_call_guest(TEST_FUNCTION_VA, 2, args) == 42u);
    check("native-to-guest call restores caller guest registers", g_eax == initial_eax);

    check("shim registry accepts a host service", win32hle_register(test_shims) == 1);
    uint32_t shim_arg = 0x35u;
    uint32_t shim_va = hle_resolve("Phase1DTestIncrement");
    check("shim lookup returns a guest import address", shim_va >= 0x7F000000u);
    check("guest import dispatch calls the linked host shim",
          hle_call_guest(shim_va, 1, &shim_arg) == 0x45u);
    check("unregistered import lookup fails closed", hle_resolve("Phase1DMissing") == 0u);
    mach_leave();

    HANDLE handles[WORKERS] = {0};
    for (uint32_t i = 0; i < WORKERS; ++i) {
        handles[i] = CreateThread(NULL, 0, worker, (void *)(uintptr_t)i, 0, NULL);
        if (!handles[i]) { fprintf(stderr, "FAIL: CreateThread(%u)\n", i); ++failures; }
    }
    for (uint32_t i = 0; i < WORKERS; ++i) {
        if (!handles[i]) continue;
        if (WaitForSingleObject(handles[i], 30000u) != WAIT_OBJECT_0) {
            fprintf(stderr, "FAIL: worker %u completed before timeout\n", i);
            ++failures;
        }
        CloseHandle(handles[i]);
        if (thread_failures[i]) { fprintf(stderr, "FAIL: worker %u retained TLS guest state\n", i); ++failures; }
        if (!thread_stacks[i] || !thread_tibs[i]) { fprintf(stderr, "FAIL: worker %u initialized its guest TIB/stack\n", i); ++failures; }
        for (uint32_t j = 0; j < i; ++j) {
            if (thread_stacks[i] == thread_stacks[j] || thread_tibs[i] == thread_tibs[j]) {
                fprintf(stderr, "FAIL: guest stack/TIB is not private for worker %u\n", i);
                ++failures;
            }
        }
    }
    check("machine lock serializes concurrent host threads",
          serialized_updates == WORKERS * ITERATIONS);

    if (failures) return 1;
    puts("hle_host_boundary_test: all checks passed");
    return 0;
}
