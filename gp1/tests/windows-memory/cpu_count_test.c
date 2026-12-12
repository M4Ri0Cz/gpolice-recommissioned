#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>

int hle_host_cpu_count(void);

int main(void) {
    GROUP_AFFINITY original, restricted, restored;
    int count = hle_host_cpu_count();
    if (count < 1) {
        fprintf(stderr, "host CPU count was not positive: %d\n", count);
        return 1;
    }
    if (!GetThreadGroupAffinity(GetCurrentThread(), &original) || !original.Mask) {
        fprintf(stderr, "cannot query current thread group affinity\n");
        return 1;
    }
    restricted = original;
    restricted.Mask = original.Mask & (~original.Mask + 1);
    if (!SetThreadGroupAffinity(GetCurrentThread(), &restricted, &restored)) {
        fprintf(stderr, "cannot restrict current thread affinity for the fixture\n");
        return 1;
    }
    int restricted_count = hle_host_cpu_count();
    BOOL restored_ok = SetThreadGroupAffinity(GetCurrentThread(), &original, NULL);
    if (!restored_ok) {
        fprintf(stderr, "cannot restore current thread affinity\n");
        return 1;
    }
    if (restricted_count != 1) {
        fprintf(stderr, "single-processor affinity returned %d\n", restricted_count);
        return 1;
    }
    printf("host processor count %d, restricted affinity %d\n", count, restricted_count);
    return 0;
}
