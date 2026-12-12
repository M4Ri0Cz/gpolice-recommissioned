#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <windows.h>
#include "win32hle.h"

ptrdiff_t g_mem_base;

void hle_fatal(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    abort();
}

static int failures;
static void check(const char *label, int ok) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", label);
        failures++;
    }
}

static DWORD WINAPI reservation_worker(void *argument) {
    uintptr_t id = (uintptr_t)argument;
    for (uint32_t i = 0; i < 64; i++) {
        uint32_t va = hle_vm_reserve(0, 0x2000);
        if (!va) return 1;
        uint32_t value = (uint32_t)(id << 24) | i;
        memcpy(hle_ptr(va), &value, sizeof value);
        uint32_t copied = 0;
        if (!hle_vm_read(va, &copied, sizeof copied) || copied != value) return 2;
        hle_vm_release(va, 0x2000);
    }
    return 0;
}

static void owner_read_contract(void) {
    uint32_t va=hle_vm_reserve(0,0x10000),value=0,old=0;
    check("owner reserve",va!=0);if(!va)return;
    MEM32(va)=0x1234abcd;
    check("owner read",hle_vm_read_owned(va,&value,sizeof value)&&value==0x1234abcd);
    check("owner readonly",hle_vm_protect(va,0x1000,PAGE_READONLY,&old)&&hle_vm_read_owned(va,&value,4));
    check("owner noaccess",hle_vm_protect(va,0x1000,PAGE_NOACCESS,&old)&&!hle_vm_read_owned(va,&value,4));
    check("owner overflow",!hle_vm_read_owned(0xfffffffeu,&value,4));
    check("owner null out",!hle_vm_read_owned(va,NULL,4));
    check("owner empty",hle_vm_read_owned(0,NULL,0));
    hle_vm_release(va,0x10000);
    check("owner released",!hle_vm_read_owned(va,&value,4));
}

int main(void) {
    owner_read_contract();
    hle_mem_init();
    hle_mem_init();
    check("guest base is initialized", g_mem_base != 0);
    check("guest translation round-trips", hle_va(hle_ptr(0x12345678u)) == 0x12345678u);
    MEMORY_BASIC_INFORMATION guest_space;
    SIZE_T guest_query = VirtualQuery((void *)(uintptr_t)g_mem_base, &guest_space, sizeof guest_space);
    check("guest address space is reserved and inaccessible", guest_query == sizeof guest_space &&
          guest_space.State == MEM_RESERVE && guest_space.AllocationProtect == PAGE_NOACCESS);

    uint32_t anywhere = hle_vm_reserve(0, 0x1000u);
    check("anywhere request uses the guest first-fit interval", anywhere >= 0x10000000u && anywhere < 0x7F000000u &&
          !(anywhere < 0x80000000u && anywhere + 0x10000u > 0x7F000000u));
    if (anywhere) hle_vm_release(anywhere, 0x1000u);

    uint32_t fixed = hle_vm_reserve(0x00200000u, 0x3000u);
    check("fixed guest range reserves at requested base", fixed == 0x00200000u);
    check("overlapping fixed range is rejected", hle_vm_reserve(0x00201000u, 0x1000u) == 0);
    check("zero-size reservation is rejected", hle_vm_reserve(0x00300000u, 0) == 0);
    check("page zero is rejected", hle_vm_reserve(1u, 0x1000u) == 0);
    check("guest-space overflow is rejected", hle_vm_reserve(0xFFFFF001u, 0x2000u) == 0);

    if (fixed) {
        hle_vm_pin(fixed,0x3000u); /* Windows deliberately retains its checked read path. */
        uint8_t *p = (uint8_t *)hle_ptr(fixed);
        p[0x800] = 0x5a;
        p[0x1000] = 0xa5;
        p[0x1800] = 0x3c;
        hle_vm_zero(fixed + 0x800u, 0x1000u);
        uint8_t zeros[0x1000];
        memset(zeros, 0xff, sizeof zeros);
        check("zero/decommit range reads as zero", hle_vm_read(fixed + 0x800u, zeros, sizeof zeros));
        int all_zero = 1;
        for (size_t i = 0; i < sizeof zeros; i++) if (zeros[i] != 0) all_zero = 0;
        check("zero/decommit guarantees zero-fill", all_zero);
        MEMORY_BASIC_INFORMATION mbi;
        SIZE_T queried = VirtualQuery(p + 0x1000, &mbi, sizeof mbi);
        check("committed guest page is read-write", queried == sizeof mbi && mbi.State == MEM_COMMIT && mbi.Protect == PAGE_READWRITE);
        uint32_t old_protection = 0;
        check("protection crossing a page boundary is accepted", hle_vm_protect(fixed + 0x0fffu, 2u, PAGE_READONLY, &old_protection));
        check("protection reports the previous page mode", old_protection == PAGE_READWRITE);
        queried = VirtualQuery(p + 0x1000, &mbi, sizeof mbi);
        check("read-only protection reaches the next page", queried == sizeof mbi && mbi.Protect == PAGE_READONLY);
        queried = VirtualQuery(p + 0x0000, &mbi, sizeof mbi);
        check("range protection includes both boundary pages", queried == sizeof mbi && mbi.Protect == PAGE_READONLY);
        hle_vm_zero(fixed + 0x0fffu, 2u);
        uint8_t boundary_zero[2] = { 0xff, 0xff };
        check("zero-fill works across protected page boundaries", hle_vm_read(fixed + 0x0fffu, boundary_zero, sizeof boundary_zero) &&
              boundary_zero[0] == 0 && boundary_zero[1] == 0);
        queried = VirtualQuery(p, &mbi, sizeof mbi);
        check("partial zero-fill restores first-page protection", queried == sizeof mbi && mbi.Protect == PAGE_READONLY);
        queried = VirtualQuery(p + 0x1000, &mbi, sizeof mbi);
        check("partial zero-fill restores second-page protection", queried == sizeof mbi && mbi.Protect == PAGE_READONLY);
        check("read-write protection is restored", hle_vm_protect(fixed + 0x0fffu, 2u, PAGE_READWRITE, &old_protection) && old_protection == PAGE_READONLY);
        p[0x1000] = 0x91;
        p[0x2000] = 0x92;
        check("multiple full pages can be protected", hle_vm_protect(fixed + 0x1000u, 0x2000u, PAGE_READONLY, &old_protection));
        hle_vm_zero(fixed + 0x1000u, 0x2000u);
        uint8_t zero_pages[0x2000];
        memset(zero_pages, 0xff, sizeof zero_pages);
        check("multi-page decommit/recommit zero-fills data", hle_vm_read(fixed + 0x1000u, zero_pages, sizeof zero_pages));
        int pages_zero = 1;
        for (size_t i = 0; i < sizeof zero_pages; i++) if (zero_pages[i] != 0) pages_zero = 0;
        check("multi-page zero-fill contents are zero", pages_zero);
        queried = VirtualQuery(p + 0x1000, &mbi, sizeof mbi);
        check("multi-page zero-fill recommits the first page read-write", queried == sizeof mbi && mbi.State == MEM_COMMIT && mbi.Protect == PAGE_READWRITE);
        queried = VirtualQuery(p + 0x2000, &mbi, sizeof mbi);
        check("multi-page zero-fill recommits the second page read-write", queried == sizeof mbi && mbi.State == MEM_COMMIT && mbi.Protect == PAGE_READWRITE);
        check("explicit execute-read transition is accepted", hle_vm_protect(fixed + 0x2000u, 0x1000u, PAGE_EXECUTE_READ, &old_protection));
        queried = VirtualQuery(p + 0x2000, &mbi, sizeof mbi);
        check("explicit execute-read protection is exact", queried == sizeof mbi && mbi.Protect == PAGE_EXECUTE_READ);
        check("execute permission can be removed", hle_vm_protect(fixed + 0x2000u, 0x1000u, PAGE_READWRITE, &old_protection) && old_protection == PAGE_EXECUTE_READ);
        check("no-access protection is accepted", hle_vm_protect(fixed + 0x2000u, 0x1000u, PAGE_NOACCESS, &old_protection));
        check("checked read rejects no-access pages", !hle_vm_read(fixed + 0x2000u, zeros, 1));
        check("read-write protection is restored from no-access", hle_vm_protect(fixed + 0x2000u, 0x1000u, PAGE_READWRITE, &old_protection) && old_protection == PAGE_NOACCESS);
        check("checked read warms a restored readable range", hle_vm_read(fixed + 0x2000u, zeros, 1));
        check("warm readable range can be decommitted", hle_vm_decommit(fixed + 0x2000u, 0x1000u));
        check("checked read rejects previously cached decommitted range", !hle_vm_read(fixed + 0x2000u, zeros, 1));
        check("decommitted range can be committed without access", hle_vm_commit(fixed + 0x2000u, 0x1000u, PAGE_NOACCESS));
        check("checked read rejects recommitted no-access range", !hle_vm_read(fixed + 0x2000u, zeros, 1));
        check("cached-range fixture restores access", hle_vm_protect(fixed + 0x2000u, 0x1000u, PAGE_READWRITE, &old_protection));
        check("full-page read-only protection is accepted", hle_vm_protect(fixed + 0x2000u, 0x1000u, PAGE_READONLY, &old_protection));
        hle_vm_zero(fixed + 0x2000u, 0x1000u);
        queried = VirtualQuery(p + 0x2000, &mbi, sizeof mbi);
        check("full-page zero decommits and recommits as read-write", queried == sizeof mbi && mbi.State == MEM_COMMIT && mbi.Protect == PAGE_READWRITE);
        check("unsupported protection is rejected", !hle_vm_protect(fixed, 0x1000u, 0xDEADBEEFu, &old_protection));
        check("protection outside an owned reservation is rejected", !hle_vm_protect(0x00500000u, 0x1000u, PAGE_READONLY, &old_protection));
        check("read rejects an unowned guest address", !hle_vm_read(0x00500000u, zeros, 1));
        hle_vm_release(fixed, 0x3000u);
        check("released guest address is no longer readable", !hle_vm_read(fixed, zeros, 1));
        hle_vm_release(fixed, 0x3000u); /* documented no-op for an unknown reservation */
    }

    uint32_t last = hle_vm_reserve(0xFFFFFFFFu, 1);
    check("last guest byte can be reserved", last == 0xFFFF0000u);
    if (last) {
        *(uint8_t *)hle_ptr(0xFFFFFFFFu) = 0x71;
        uint8_t value = 0;
        check("last guest byte is readable", hle_vm_read(0xFFFFFFFFu, &value, 1) && value == 0x71);
        check("range crossing 4 GiB is rejected", !hle_vm_read(0xFFFFFFFFu, &value, 2));
        hle_vm_release(last, 0x10000u);
    }

    /* Model the PE image initialization contract used by pe_loader.c: a
       zeroed reserved span, copied file bytes, and zero-filled virtual tail. */
    uint32_t image = hle_vm_reserve(0x00400000u, 0x3000u);
    check("PE image range reserves at ImageBase", image == 0x00400000u);
    if (image) {
        uint8_t file_section[0x100];
        memset(file_section, 0x6d, sizeof file_section);
        memcpy(hle_ptr(image + 0x1000u), file_section, sizeof file_section);
        check("PE file-backed section bytes are preserved", ((uint8_t *)hle_ptr(image + 0x1000u))[0x7f] == 0x6d);
        check("PE virtual tail models zero-filled BSS", ((uint8_t *)hle_ptr(image + 0x1100u))[0] == 0);
        MEMORY_BASIC_INFORMATION mbi;
        SIZE_T queried = VirtualQuery(hle_ptr(image + 0x1000u), &mbi, sizeof mbi);
        check("PE bytes remain non-executable guest data", queried == sizeof mbi && mbi.State == MEM_COMMIT && mbi.Protect == PAGE_READWRITE);
        hle_vm_release(image, 0x3000u);
    }

    uint8_t *heap = (uint8_t *)hle_heap_alloc(96, 1);
    check("small guest heap block allocates", heap != NULL);
    if (heap) {
        int zeroed = 1;
        for (size_t i = 0; i < 96; i++) if (heap[i] != 0) zeroed = 0;
        check("zeroed guest heap allocation is zero-filled", zeroed);
        check("guest heap pointer translates to a guest VA", hle_va(heap) != 0);
        check("guest heap size metadata is available", hle_heap_size(heap) == 96);
        hle_heap_free(heap);
    }

    HANDLE workers[4] = {0};
    for (uintptr_t i = 0; i < 4; i++) workers[i] = CreateThread(NULL, 0, reservation_worker, (void *)i, 0, NULL);
    for (size_t i = 0; i < 4; i++) {
        check("worker thread starts", workers[i] != NULL);
        if (workers[i]) {
            check("concurrent guest reservation/read/release completes", WaitForSingleObject(workers[i], INFINITE) == WAIT_OBJECT_0);
            DWORD result = 1;
            check("concurrent guest operations preserve data", GetExitCodeThread(workers[i], &result) && result == 0);
            CloseHandle(workers[i]);
        }
    }

    if (failures) return 1;
    puts("production_guest_memory_test: all checks passed");
    return 0;
}
