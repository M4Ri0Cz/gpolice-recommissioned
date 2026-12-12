#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <windows.h>
#include "win32hle.h"

#define TEST_THREAD_VA 0x00402000u
#define TEST_EXIT_THREAD_VA 0x00402004u
#define THREADS 3
/* Match the narrow kernel32_crt.c Windows bridge without its unrelated CRT. */
int hle_thread_done(uint32_t handle) { return hle_win32_thread_done(handle); }
static int failures;
static uint32_t seen_arg[THREADS], seen_tid[THREADS], seen_esp[THREADS], seen_fs[THREADS];
static volatile LONG callback_count, lock_probe;
static HANDLE detached_thread_complete;

static void guest_thread_entry(void) {
    uint32_t arg = MEM32(g_esp + 4u);
    uint32_t i = arg & 0xffu;
    if (i < THREADS) {
        seen_arg[i] = arg;
        seen_tid[i] = hle_thread_id();
        seen_esp[i] = g_esp;
        seen_fs[i] = g_fs_base;
    }
    InterlockedIncrement(&callback_count);
    if (arg == 0xA1B2C3D4u && detached_thread_complete) SetEvent(detached_thread_complete);
    g_eax = arg ^ 0x5a5aa5a5u;
}
static void guest_thread_exit_entry(void) {
    uint32_t arg = MEM32(g_esp + 4u);
    hle_win32_thread_exit(arg ^ 0x2468ACE0u);
}
const recomp_dispatch_entry_t recomp_dispatch_table[] = {
    { TEST_THREAD_VA, guest_thread_entry },
    { TEST_EXIT_THREAD_VA, guest_thread_exit_entry }
};
const uint32_t recomp_dispatch_count = 2;

static void check(const char *name, int passed) {
    if (!passed) { fprintf(stderr, "FAIL: %s\n", name); ++failures; }
}
static DWORD WINAPI lock_worker(void *unused) {
    (void)unused;
    mach_enter();
    InterlockedExchange(&lock_probe, 1);
    mach_leave();
    return 0;
}

int main(void) {
    hle_mem_init();
    check("real kernel32 table registers",win32hle_register(win32hle_kernel32)>0);
    const uint32_t time_page=0x01000000u;
    check("time output guest memory",hle_vm_reserve(time_page,0x1000)==time_page);
    unsigned char guarded[32];memset(guarded,0xa5,sizeof guarded);
    check("time sentinels initialized",hle_vm_write(time_page,guarded,sizeof guarded));
    uint32_t time_import=hle_resolve("GetLocalTime");
    check("GetLocalTime is implemented",time_import!=0);
    SYSTEMTIME before_time,after_time,guest_time;FILETIME before_ft,after_ft,guest_ft;
    mach_enter();mach_leave(); /* initialize the calling thread before comparing its stack */
    GetLocalTime(&before_time);hle_set_last_error(0x1234);
    uint32_t time_arg=time_page+8,old_esp=g_esp;
    hle_call_guest(time_import,1,&time_arg);
    check("void time shim preserves guest last-error and stack",hle_get_last_error()==0x1234 && g_esp==old_esp);
    GetLocalTime(&after_time);
    check("time bytes readable",hle_vm_read(time_page,guarded,sizeof guarded));
    memcpy(&guest_time,guarded+8,sizeof guest_time);
    int sentinel_ok=1;for(unsigned i=0;i<8;i++)sentinel_ok&=guarded[i]==0xa5 && guarded[24+i]==0xa5;
    check("exactly 16 SYSTEMTIME bytes written",sizeof guest_time==16 && sentinel_ok);
    check("all native date fields form a valid local date",SystemTimeToFileTime(&before_time,&before_ft) && SystemTimeToFileTime(&guest_time,&guest_ft) && SystemTimeToFileTime(&after_time,&after_ft));
    ULARGE_INTEGER b={.LowPart=before_ft.dwLowDateTime,.HighPart=before_ft.dwHighDateTime};
    ULARGE_INTEGER v={.LowPart=guest_ft.dwLowDateTime,.HighPart=guest_ft.dwHighDateTime};
    ULARGE_INTEGER a={.LowPart=after_ft.dwLowDateTime,.HighPart=after_ft.dwHighDateTime};
    check("guest local time lies between native before/after samples",v.QuadPart>=b.QuadPart && v.QuadPart<=a.QuadPart);
    check("weekday and milliseconds follow SYSTEMTIME ranges",guest_time.wDayOfWeek<=6 && guest_time.wMilliseconds<=999 && (guest_time.wDayOfWeek==before_time.wDayOfWeek || guest_time.wDayOfWeek==after_time.wDayOfWeek));
    hle_vm_release(time_page,0x1000);
    check("time reservation released",!hle_vm_read(time_page,guarded,sizeof guarded));
    char path[32768];
    check("host executable path is available as UTF-8", hle_win32_exe_path(path, sizeof path) && strstr(path, ".exe") != NULL);
    char short_path[2] = { 'x', 'x' };
    check("short path buffer fails cleanly", !hle_win32_exe_path(short_path, sizeof short_path) && short_path[0] == 0);
    check("zero path capacity fails cleanly", !hle_win32_exe_path(path, 0));

    uint64_t frequency = 0, first = 0, second = 0;
    check("QPC frequency is positive", hle_win32_qpc_frequency(&frequency) && frequency > 0);
    check("QPC counter is monotonic", hle_win32_qpc_counter(&first) && hle_win32_qpc_counter(&second) && second >= first);
    check("QPC rejects null output", !hle_win32_qpc_counter(NULL) && !hle_win32_qpc_frequency(NULL));
    uint32_t tick0 = hle_win32_ticks_ms();
    mach_enter();
    hle_win32_sleep(2);
    mach_leave();
    uint32_t tick1 = hle_win32_ticks_ms();
    check("QPC-to-millisecond conversion advances monotonically", (uint32_t)(tick1 - tick0) >= 1u);
    time_t epoch = 0;
    struct tm calendar;
    check("thread-safe local calendar conversion succeeds", hle_win32_localtime(&epoch, &calendar) && calendar.tm_mon >= 0 && calendar.tm_mon < 12 && calendar.tm_mday >= 1 && calendar.tm_mday <= 31);
    check("calendar conversion rejects null pointers", !hle_win32_localtime(NULL, &calendar) && !hle_win32_localtime(&epoch, NULL));

    HANDLE probe = CreateThread(NULL, 0, lock_worker, NULL, 0, NULL);
    check("lock probe native thread starts", probe != NULL);
    mach_enter();
    hle_win32_sleep(30);
    mach_leave();
    check("blocking sleep released the HLE machine lock", InterlockedCompareExchange(&lock_probe, 0, 0) == 1);
    if (probe) { WaitForSingleObject(probe, 5000); CloseHandle(probe); }
    hle_win32_sleep(0);

    mach_enter();
    uint32_t tids[THREADS] = {0}, handles[THREADS] = {0};
    handles[0] = hle_win32_thread_create(TEST_THREAD_VA, 0x100u, 1, &tids[0]);
    check("suspended lifted guest thread receives a handle and guest id", handles[0] != 0 && tids[0] != 0);
    uint32_t waited = 0;
    check("suspended guest thread times out", hle_win32_wait_threads(1, &handles[0], 0, 0, &waited) && waited == 258u);
    check("resume returns prior suspend count", hle_win32_thread_resume(handles[0]) == 1u);
    check("second resume reports no suspension", hle_win32_thread_resume(handles[0]) == 0u);
    for (uint32_t i = 1; i < THREADS; ++i)
        handles[i] = hle_win32_thread_create(TEST_THREAD_VA, 0x100u + i, 0, &tids[i]);
    check("multiple guest threads receive handles", handles[1] && handles[2]);
    check("native wait-all blocks without holding the machine lock",
          hle_win32_wait_threads(THREADS, handles, 1, 10000, &waited) && waited == 0);
    check("completed guest threads can be waited repeatedly",
          hle_win32_wait_threads(THREADS, handles, 0, 0, &waited) && waited < THREADS);
    check("real dispatch ran all lifted entry points", InterlockedCompareExchange(&callback_count, 0, 0) == THREADS);
    for (uint32_t i = 0; i < THREADS; ++i) {
        uint32_t code = 0;
        check("guest argument and thread id reached dispatch", seen_arg[i] == 0x100u + i && seen_tid[i] == tids[i]);
        check("guest stack and TIB were initialized", seen_esp[i] && seen_fs[i] && MEM32(seen_fs[i] + 0x18u) == seen_fs[i]);
        check("thread exit code is returned", hle_win32_thread_exit_code(handles[i], &code) && code == ((0x100u + i) ^ 0x5a5aa5a5u));
        check("thread completion is visible", hle_win32_thread_done(handles[i]));
        for (uint32_t j = 0; j < i; ++j)
            check("guest thread stacks and TIBs are unique", seen_esp[i] != seen_esp[j] && seen_fs[i] != seen_fs[j] && tids[i] != tids[j]);
        check("guest thread handle closes", hle_handle_close(handles[i]));
    }
    check("wait on a closed guest thread handle fails", hle_win32_wait_threads(1, &handles[0], 0, 0, &waited) && waited == 0xFFFFFFFFu);
    uint32_t exit_tid = 0;
    uint32_t exit_handle = hle_win32_thread_create(TEST_EXIT_THREAD_VA, 0x77u, 0, &exit_tid);
    check("guest ExitThread handle is created", exit_handle && exit_tid);
    check("guest ExitThread releases the machine and signals its native handle",
          hle_win32_wait_threads(1, &exit_handle, 0, 10000, &waited) && waited == 0);
    uint32_t exit_code = 0;
    check("guest ExitThread preserves its requested code",
          hle_win32_thread_exit_code(exit_handle, &exit_code) && exit_code == (0x77u ^ 0x2468ACE0u));
    check("guest ExitThread handle closes", hle_handle_close(exit_handle));
    detached_thread_complete = CreateEventW(NULL, TRUE, FALSE, NULL);
    uint32_t detached_handle = hle_win32_thread_create(TEST_THREAD_VA, 0xA1B2C3D4u, 0, NULL);
    check("running thread has a guest handle before close", detached_handle != 0);
    check("guest handle can close before its worker starts", hle_handle_close(detached_handle));
    mach_leave();
    check("worker reference keeps a closed-handle thread alive to completion",
          detached_thread_complete && WaitForSingleObject(detached_thread_complete, 10000) == WAIT_OBJECT_0);
    if (detached_thread_complete) CloseHandle(detached_thread_complete);

    if (failures) return 1;
    puts("kernel32_host_services_test: all checks passed");
    return 0;
}
