#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

#define GUEST_SPACE_SIZE UINT64_C(0x100000000)
#define TEST_OFFSET UINT64_C(0x20000)

static int guest_range_to_host(uintptr_t host_base, uint64_t reservation_size,
                               uint32_t guest_address, size_t length,
                               size_t alignment, uint8_t **result)
{
    const uint64_t offset = (uint64_t)guest_address;
    if (result == NULL || host_base == 0 || length == 0 || alignment == 0 ||
        (alignment & (alignment - 1)) != 0 || offset % alignment != 0 ||
        offset > reservation_size ||
        (uint64_t)length > reservation_size - offset ||
        offset > UINTPTR_MAX - host_base)
        return 0;
    *result = (uint8_t *)(host_base + (uintptr_t)offset);
    return 1;
}

static int expect(int condition, const char *description)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s (GetLastError=%lu)\n", description,
                (unsigned long)GetLastError());
        return 0;
    }
    printf("PASS: %s\n", description);
    return 1;
}

int main(void)
{
#if !defined(_WIN64)
#error This probe must be compiled for 64-bit Windows.
#endif
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    int ok = expect(info.dwPageSize != 0 && info.dwAllocationGranularity != 0,
                    "GetSystemInfo returns page and allocation granularities");
    if (!ok)
        return 1;
    printf("page_size=%lu allocation_granularity=%lu guest_space=%" PRIu64 "\n",
           (unsigned long)info.dwPageSize,
           (unsigned long)info.dwAllocationGranularity,
           (uint64_t)GUEST_SPACE_SIZE);

    uint8_t *base = (uint8_t *)VirtualAlloc(NULL, (SIZE_T)GUEST_SPACE_SIZE,
                                             MEM_RESERVE, PAGE_NOACCESS);
    if (!expect(base != NULL, "reserve the full 4 GiB guest address space"))
        return 2;
    printf("reservation_base=%p reservation_size=%" PRIu64 "\n",
           (void *)base, (uint64_t)GUEST_SPACE_SIZE);

    MEMORY_BASIC_INFORMATION mbi;
    SIZE_T queried = VirtualQuery(base, &mbi, sizeof(mbi));
    printf("reserve_query_state=0x%lx protect=0x%lx allocation_protect=0x%lx region_size=%llu\n",
           (unsigned long)mbi.State, (unsigned long)mbi.Protect,
           (unsigned long)mbi.AllocationProtect,
           (unsigned long long)mbi.RegionSize);
    ok = expect(queried == sizeof(mbi) && mbi.State == MEM_RESERVE &&
                mbi.AllocationBase == base &&
                mbi.RegionSize == (SIZE_T)GUEST_SPACE_SIZE &&
                mbi.AllocationProtect == PAGE_NOACCESS,
                "VirtualQuery observes the reserved region and its no-access allocation protection");
    if (!ok) {
        VirtualFree(base, 0, MEM_RELEASE);
        return 3;
    }

    SetLastError(ERROR_SUCCESS);
    ok = expect(VirtualAlloc(NULL, 0, MEM_RESERVE, PAGE_NOACCESS) == NULL,
                "reject a zero-size reserve request");
    ok = expect(ok && VirtualProtect(NULL, (SIZE_T)info.dwPageSize,
                                     PAGE_READONLY, &(DWORD){0}) == 0,
                "reject protection of a null address");
    ok = expect(ok && VirtualFree(NULL, 0, MEM_RELEASE) == 0,
                "reject release of a null reservation");
    ok = expect(ok && VirtualFree(NULL, (SIZE_T)info.dwPageSize, MEM_DECOMMIT) == 0,
                "reject decommit of a null address");

    const SIZE_T page_size = (SIZE_T)info.dwPageSize;
    uint8_t *committed = (uint8_t *)VirtualAlloc(base, page_size,
                                                  MEM_COMMIT, PAGE_READWRITE);
    ok = expect(ok && committed == base, "commit the first host page");
    if (!ok) {
        VirtualFree(base, 0, MEM_RELEASE);
        return 4;
    }
    committed[0] = UINT8_C(0x5a);
    committed[page_size - 1] = UINT8_C(0xa5);
    ok = expect(committed[0] == UINT8_C(0x5a) &&
                committed[page_size - 1] == UINT8_C(0xa5),
                "read and write committed guest bytes");

    DWORD old_protect = 0;
    ok = expect(ok && VirtualProtect(committed + 1, page_size - 1, PAGE_READONLY,
                                    &old_protect) && old_protect == PAGE_READWRITE,
                "protect an unaligned in-page range (Windows rounds to page boundaries)");
    queried = VirtualQuery(committed, &mbi, sizeof(mbi));
    ok = expect(ok && queried == sizeof(mbi) && mbi.State == MEM_COMMIT &&
                mbi.Protect == PAGE_READONLY,
                "VirtualQuery observes committed read-only page");
    ok = expect(ok && VirtualProtect(committed, page_size, PAGE_READWRITE,
                                     &old_protect) && old_protect == PAGE_READONLY,
                "restore committed page to read-write protection");
    ok = expect(ok && VirtualFree(committed, page_size, MEM_DECOMMIT),
                "decommit the tested page");
    queried = VirtualQuery(committed, &mbi, sizeof(mbi));
    ok = expect(ok && queried == sizeof(mbi) && mbi.State == MEM_RESERVE,
                "VirtualQuery observes reserved page after decommit");

    uint8_t *mapped = NULL;
    const uintptr_t host_base = (uintptr_t)base;
    ok = expect(ok && guest_range_to_host(host_base, GUEST_SPACE_SIZE,
                                          0, 1, 1, &mapped) && mapped == base,
                "map guest address zero to the reservation base");
    ok = expect(ok && guest_range_to_host(host_base, GUEST_SPACE_SIZE,
                                          (uint32_t)TEST_OFFSET, 4, 4, &mapped) &&
                mapped == base + TEST_OFFSET,
                "map a low aligned 32-bit guest address");
    ok = expect(ok && !guest_range_to_host(host_base, GUEST_SPACE_SIZE,
                                           1, 4, 4, &mapped),
                "reject a guest address that violates requested alignment");
    ok = expect(ok && guest_range_to_host(host_base, GUEST_SPACE_SIZE,
                                          info.dwPageSize - 1, 2, 1, &mapped),
                "allow a bounds-checked guest range that crosses a page");
    ok = expect(ok && guest_range_to_host(host_base, GUEST_SPACE_SIZE,
                                          UINT32_MAX, 1, 1, &mapped) &&
                mapped == (uint8_t *)(host_base + UINT32_MAX),
                "map the last valid 32-bit guest byte");
    ok = expect(ok && !guest_range_to_host(host_base, GUEST_SPACE_SIZE,
                                           UINT32_MAX, 2, 1, &mapped),
                "reject a guest range that crosses the 32-bit address limit");
    ok = expect(ok && !guest_range_to_host(host_base, GUEST_SPACE_SIZE,
                                           0, SIZE_MAX, 1, &mapped),
                "reject a range whose length exceeds guest space");
    ok = expect(ok && !guest_range_to_host(host_base, GUEST_SPACE_SIZE,
                                           0, 0, 1, &mapped),
                "reject a zero-length guest range");
    ok = expect(ok && !guest_range_to_host(UINTPTR_MAX - 1, GUEST_SPACE_SIZE,
                                           2, 1, 1, &mapped),
                "reject host pointer addition that would overflow uintptr_t");
    ok = expect(ok && !guest_range_to_host(host_base, GUEST_SPACE_SIZE,
                                           0, 1, 1, NULL),
                "reject a missing mapping output pointer");
    ok = expect(ok && VirtualFree(base, 0, MEM_RELEASE),
                "release the complete guest reservation");
    ok = expect(ok && VirtualFree(base, 0, MEM_RELEASE) == 0,
                "reject a repeated release of an already released reservation");
    return ok ? 0 : 4;
}
