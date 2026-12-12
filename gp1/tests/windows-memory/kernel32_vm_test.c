#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "win32hle.h"

ptrdiff_t g_mem_base;
uint32_t g_eax, g_esp;
static uint32_t g_last_error;
void hle_set_last_error(uint32_t error) { g_last_error = error; }
uint32_t hle_get_last_error(void) { return g_last_error; }
void hle_fatal(const char *format, ...) { (void)format; abort(); }

static int failures;
static void check(const char *what, int ok) {
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); ++failures; }
}
static const win32hle_shim *find_shim(const char *name) {
    for (const win32hle_shim *s = win32hle_kernel32_memory; s->name; ++s)
        if (!strcmp(s->name, name)) return s;
    return NULL;
}
static uint32_t call(const char *name, const uint32_t *args, unsigned count) {
    static uint32_t stack_va;
    if (!stack_va) stack_va = hle_vm_reserve(0x01000000u, 0x10000u);
    uint32_t *stack = (uint32_t *)hle_ptr(stack_va);
    stack[0] = 0xfeedfaceu;
    for (unsigned i = 0; i < count; ++i) stack[i + 1] = args[i];
    const win32hle_shim *shim = find_shim(name);
    if (!shim) { check("shim is registered", 0); return 0; }
    g_esp = stack_va; g_eax = 0xccccccccu; shim->fn();
    check("stdcall shim pops return and arguments", g_esp == stack_va + 4u * (count + 1));
    return g_eax;
}
static uint32_t vmalloc(uint32_t address, uint32_t size, uint32_t type, uint32_t protection) {
    uint32_t args[4] = {address, size, type, protection};
    return call("VirtualAlloc", args, 4);
}
static uint32_t vmfree(uint32_t address, uint32_t size, uint32_t type) {
    uint32_t args[3] = {address, size, type}; return call("VirtualFree", args, 3);
}
static uint32_t vmquery(uint32_t address, uint32_t output, uint32_t size) {
    uint32_t args[3] = {address, output, size}; return call("VirtualQuery", args, 3);
}

int main(void) {
    hle_mem_init();
    uint32_t out_va = hle_vm_reserve(0x01100000u, 0x10000u);
    check("guest output buffer maps", out_va == 0x01100000u);
    uint32_t base = vmalloc(0x02000000u, 0x3000u, MEM_RESERVE, PAGE_READWRITE);
    check("MEM_RESERVE returns guest address", base == 0x02000000u);
    check("VirtualQuery reports reserved region", vmquery(base + 0x1000u, out_va, 28) == 28u);
    uint32_t *mbi = (uint32_t *)hle_ptr(out_va);
    check("MBI BaseAddress is guest VA", mbi[0] == base);
    check("MBI AllocationBase is guest VA", mbi[1] == base);
    check("MBI allocation protection retained", mbi[2] == PAGE_READWRITE);
    check("MBI reserved state/protect/type", mbi[4] == MEM_RESERVE && mbi[5] == 0 && mbi[6] == MEM_PRIVATE);
    check("reserved region is bounded to reservation", mbi[3] == 0x3000u);

    check("MEM_COMMIT commits an owned page", vmalloc(base + 0x1000u, 1u, MEM_COMMIT, PAGE_READWRITE) == base + 0x1000u);
    *(uint32_t *)hle_ptr(base + 0x1000u) = 0x1234abcd;
    check("committed guest memory is writable", *(uint32_t *)hle_ptr(base + 0x1000u) == 0x1234abcdu);
    check("query reports committed page", vmquery(base + 0x1000u, out_va, 28) == 28u &&
          mbi[0] == base + 0x1000u && mbi[3] == 0x1000u && mbi[4] == MEM_COMMIT && mbi[5] == PAGE_READWRITE);

    uint32_t old_out = out_va + 0x100u;
    uint32_t protect_args[4] = {base + 0x1001u, 8u, PAGE_READONLY, old_out};
    check("VirtualProtect succeeds on committed memory", call("VirtualProtect", protect_args, 4) == 1u);
    check("VirtualProtect writes prior protection", *(uint32_t *)hle_ptr(old_out) == PAGE_READWRITE);
    check("VirtualProtect applies page protection", vmquery(base + 0x1000u, out_va, 28) == 28u && mbi[5] == PAGE_READONLY);
    protect_args[2] = PAGE_READWRITE;
    check("VirtualProtect restores write access", call("VirtualProtect", protect_args, 4) == 1u);
    protect_args[2] = PAGE_NOACCESS; protect_args[3] = 0x04000000u;
    check("VirtualProtect rejects an invalid output pointer", call("VirtualProtect", protect_args, 4) == 0);
    check("failed output write restores page protection", vmquery(base + 0x1000u, out_va, 28) == 28u && mbi[5] == PAGE_READWRITE);
    protect_args[2] = PAGE_READWRITE; protect_args[3] = old_out;
    check("VirtualProtect succeeds after failed output pointer", call("VirtualProtect", protect_args, 4) == 1u);

    check("MEM_DECOMMIT requires nonzero size and succeeds", vmfree(base + 0x1000u, 0x1000u, MEM_DECOMMIT) == 1u);
    check("decommitted page returns to reserved state", vmquery(base + 0x1000u, out_va, 28) == 28u && mbi[4] == MEM_RESERVE);
    check("MEM_RELEASE requires allocation base and zero size", vmfree(base, 0, MEM_RELEASE) == 1u);
    check("released allocation becomes free", vmquery(base, out_va, 28) == 28u && mbi[4] == MEM_FREE);

    check("invalid allocation flags fail", vmalloc(0, 0x1000u, 0, PAGE_READWRITE) == 0);
    check("invalid flags set ERROR_INVALID_PARAMETER", hle_get_last_error() == ERROR_INVALID_PARAMETER);
    check("invalid release is rejected", vmfree(base, 0x1000u, MEM_RELEASE) == 0);
    check("VirtualQuery rejects short 32-bit MBI buffer", vmquery(0x03000000u, out_va, 27) == 0);
    check("short MBI sets ERROR_INVALID_PARAMETER", hle_get_last_error() == ERROR_INVALID_PARAMETER);
    check("VirtualQuery returns guest free region", vmquery(0x03000000u, out_va, 28) == 28u && mbi[4] == MEM_FREE);
    check("VirtualQuery returns the requested 32-bit guest region", mbi[0] == 0x03000000u && mbi[1] == 0);
    check("VirtualQuery rejects invalid output memory", vmquery(0x03000000u, 0x04000000u, 28) == 0);

    uint32_t both = vmalloc(0x02100000u, 0x1001u, MEM_RESERVE | MEM_COMMIT, PAGE_READONLY);
    check("reserve plus commit returns allocation base", both == 0x02100000u);
    check("reserve plus commit rounds committed range to pages", vmquery(both + 0x1000u, out_va, 28) == 28u &&
          mbi[0] == both && mbi[2] == PAGE_READONLY && mbi[4] == MEM_COMMIT && mbi[5] == PAGE_READONLY);
    check("zero-size decommit at allocation base decommits whole region", vmfree(both, 0, MEM_DECOMMIT) == 1u);
    check("whole-region decommit leaves reservation", vmquery(both + 0x1000u, out_va, 28) == 28u && mbi[4] == MEM_RESERVE);
    check("combined allocation releases with exact base and zero size", vmfree(both, 0, MEM_RELEASE) == 1u);

    uint32_t null_commit = vmalloc(0, 0x10000u, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    check("NULL MEM_COMMIT chooses a guest allocation", null_commit != 0);
    check("NULL MEM_COMMIT returns committed executable memory",
          null_commit && vmquery(null_commit, out_va, 28) == 28u &&
          mbi[0] == null_commit && mbi[4] == MEM_COMMIT && mbi[5] == PAGE_EXECUTE_READWRITE);
    check("NULL MEM_COMMIT guest memory is writable",
          null_commit && (*(uint32_t *)hle_ptr(null_commit) = 0x1a2b3c4du,
                          *(uint32_t *)hle_ptr(null_commit) == 0x1a2b3c4du));
    check("NULL MEM_COMMIT allocation releases cleanly",
          null_commit && vmfree(null_commit, 0, MEM_RELEASE) == 1u);

    uint32_t large = vmalloc(0x06000000u, 0x01000000u,
                             MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    check("large query fixture allocates", large == 0x06000000u);
    if (large) {
        uint32_t split[4] = {large + 0x00fff000u, 0x1000u, PAGE_READONLY, old_out};
        check("large fixture tail protection splits native region", call("VirtualProtect", split, 4) == 1u);
        check("interior query recovers prefix start and stops at protection split",
              vmquery(large + 0x00ffe000u, out_va, 28) == 28u &&
              mbi[0] == large && mbi[3] == 0x00fff000u && mbi[5] == PAGE_READWRITE);
        check("tail query reports its own protection run",
              vmquery(large + 0x00fff000u, out_va, 28) == 28u &&
              mbi[0] == large + 0x00fff000u && mbi[3] == 0x1000u && mbi[5] == PAGE_READONLY);
        split[2] = PAGE_READWRITE;
        check("large fixture protection restores", call("VirtualProtect", split, 4) == 1u);
        check("restored interior query coalesces whole guest allocation",
              vmquery(large + 0x00fff000u, out_va, 28) == 28u &&
              mbi[0] == large && mbi[3] == 0x01000000u && mbi[5] == PAGE_READWRITE);
        check("large fixture releases", vmfree(large, 0, MEM_RELEASE) == 1u);
    }
    hle_vm_release(out_va, 0x10000u);
    if (failures) return 1;
    puts("kernel32_vm_test: all checks passed");
    return 0;
}
