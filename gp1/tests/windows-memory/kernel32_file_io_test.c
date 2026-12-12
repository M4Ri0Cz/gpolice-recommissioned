#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winioctl.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "win32hle.h"

#define GUEST_BASE 0x01000000u
#define GUEST_SIZE 0x00100000u
#define INVALID_GUEST_HANDLE 0xFFFFFFFFu
#define TEST_READ_VA 0x00401000u
#define TEST_WRITE_VA 0x00401004u
#define TEST_CLOSE_VA 0x00401008u
#define IOCTL_MOUNTMGR_CREATE_POINT 0u
#ifndef FSCTL_SET_REPARSE_POINT
#define FSCTL_SET_REPARSE_POINT CTL_CODE(FILE_DEVICE_FILE_SYSTEM, 41, METHOD_BUFFERED, FILE_SPECIAL_ACCESS)
#endif
#pragma pack(push, 1)
typedef struct { USHORT subst_offset, subst_length, print_offset, print_length; ULONG flags; WCHAR path[1]; } symlink_buffer;
typedef struct { ULONG tag; USHORT data_length, reserved; symlink_buffer link; } symlink_data;
typedef struct { USHORT subst_offset, subst_length, print_offset, print_length; WCHAR path[1]; } mount_buffer;
typedef struct { ULONG tag; USHORT data_length, reserved; mount_buffer mount; } mount_data;
#pragma pack(pop)

static int failures;
static uint32_t guest_cursor = GUEST_BASE;
static WCHAR g_base[MAX_PATH], g_overlay[MAX_PATH], g_outside[MAX_PATH], g_race_dir[MAX_PATH], g_race_old[MAX_PATH];
static WCHAR g_delete_race_dir[MAX_PATH], g_delete_race_old[MAX_PATH];
static LONG race_armed, race_attempts;
static LONG delete_race_armed, delete_race_attempts;
static LONG race_swap_stop, race_swap_count;
static LONG observed_open_count, observed_outside_identity, observed_base_identity;
static LONG observed_inheritable_handle;
static DWORD g_base_volume, g_base_index_high, g_base_index_low;
static DWORD g_outside_volume, g_outside_index_high, g_outside_index_low;
static DWORD g_last_error;
static LONG g_copy_fail_after = -1, g_publish_fail;
static LONG g_publish_collision;
static WCHAR g_publish_collision_path[MAX_PATH];
static LONG g_copy_workers_ready, g_copy_workers_go;
static int make_junction(const WCHAR *link, const WCHAR *target);

const recomp_dispatch_entry_t recomp_dispatch_table[] = {{TEST_READ_VA, NULL}, {TEST_WRITE_VA, NULL}, {TEST_CLOSE_VA, NULL}};
const uint32_t recomp_dispatch_count = 0;

void hle_set_last_error(uint32_t error) { g_last_error = error; }
uint32_t hle_get_last_error(void) { return g_last_error; }
void hle_test_file_opened(uintptr_t native_handle) {
    BY_HANDLE_FILE_INFORMATION info;
    DWORD flags = 0;
    if (GetHandleInformation((HANDLE)native_handle, &flags) && (flags & HANDLE_FLAG_INHERIT))
        InterlockedExchange(&observed_inheritable_handle, 1);
    if (!GetFileInformationByHandle((HANDLE)native_handle, &info)) return;
    InterlockedIncrement(&observed_open_count);
    if (info.dwVolumeSerialNumber == g_outside_volume &&
        info.nFileIndexHigh == g_outside_index_high && info.nFileIndexLow == g_outside_index_low)
        InterlockedExchange(&observed_outside_identity, 1);
    if (info.dwVolumeSerialNumber == g_base_volume &&
        info.nFileIndexHigh == g_base_index_high && info.nFileIndexLow == g_base_index_low)
        InterlockedExchange(&observed_base_identity, 1);
}
int hle_test_file_copy_should_fail(uint64_t copied_bytes) {
    LONG threshold = InterlockedCompareExchange(&g_copy_fail_after, 0, 0);
    return threshold >= 0 && copied_bytes >= (uint64_t)threshold;
}
int hle_test_file_publish_should_fail(void) {
    if (InterlockedExchange(&g_publish_collision, 0)) {
        HANDLE h = CreateFileW(g_publish_collision_path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                               FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            static const char winner[] = "winner-content"; DWORD wrote = 0;
            WriteFile(h, winner, sizeof winner - 1, &wrote, NULL); CloseHandle(h);
        }
        return 0;
    }
    return InterlockedExchange(&g_publish_fail, 0) != 0;
}

static void check(const char *what, int passed) {
    if (!passed) { fprintf(stderr, "FAIL: %s (winerr=%lu, guesterr=%lu)\n", what, GetLastError(), g_last_error); ++failures; }
}
void hle_test_file_open_after_resolve(void) {
    if (InterlockedCompareExchange(&race_armed, 0, 1) != 1) return;
    InterlockedIncrement(&race_attempts);
    if (!MoveFileExW(g_race_dir, g_race_old, MOVEFILE_WRITE_THROUGH)) return;
    make_junction(g_race_dir, g_outside);
}
void hle_test_file_delete_after_resolve(void) {
    if (InterlockedCompareExchange(&delete_race_armed, 0, 1) != 1) return;
    InterlockedIncrement(&delete_race_attempts);
    if (MoveFileExW(g_delete_race_dir, g_delete_race_old, MOVEFILE_WRITE_THROUGH))
        make_junction(g_delete_race_dir, g_outside);
}
static DWORD WINAPI concurrent_junction_swaps(void *unused) {
    (void)unused;
    while (InterlockedCompareExchange(&race_swap_stop, 0, 0) == 0) {
        if (!MoveFileExW(g_race_dir, g_race_old, MOVEFILE_WRITE_THROUGH)) { Sleep(0); continue; }
        if (make_junction(g_race_dir, g_outside)) {
            InterlockedIncrement(&race_swap_count);
            Sleep(1);
            RemoveDirectoryW(g_race_dir);
        }
        MoveFileExW(g_race_old, g_race_dir, MOVEFILE_WRITE_THROUGH);
    }
    return 0;
}

static int make_junction(const WCHAR *link, const WCHAR *target) {
    WCHAR nt_target[MAX_PATH], print_name[MAX_PATH];
    if (swprintf(nt_target, MAX_PATH, L"\\??\\%s", target) < 0 ||
        swprintf(print_name, MAX_PATH, L"%s", target) < 0 || !CreateDirectoryW(link, NULL)) return 0;
    HANDLE h = CreateFileW(link, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) { RemoveDirectoryW(link); return 0; }
    size_t nt_len = wcslen(nt_target) * sizeof(WCHAR), print_len = wcslen(print_name) * sizeof(WCHAR);
    size_t bytes = offsetof(mount_data, mount.path) + nt_len + sizeof(WCHAR) + print_len + sizeof(WCHAR);
    mount_data *data = (mount_data *)calloc(1, bytes);
    if (!data) { CloseHandle(h); RemoveDirectoryW(link); return 0; }
    data->tag = IO_REPARSE_TAG_MOUNT_POINT;
    data->mount.subst_offset = 0; data->mount.subst_length = (USHORT)nt_len;
    data->mount.print_offset = (USHORT)(nt_len + sizeof(WCHAR)); data->mount.print_length = (USHORT)print_len;
    memcpy(data->mount.path, nt_target, nt_len + sizeof(WCHAR));
    memcpy((BYTE *)data->mount.path + data->mount.print_offset, print_name, print_len + sizeof(WCHAR));
    data->data_length = (USHORT)(bytes - 8);
    DWORD returned = 0;
    BOOL ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, data, (DWORD)bytes, NULL, 0, &returned, NULL);
    free(data); CloseHandle(h);
    if (!ok) RemoveDirectoryW(link);
    return ok != 0;
}
static uint32_t guest_alloc(const void *bytes, size_t length) {
    uint32_t va = guest_cursor; guest_cursor += (uint32_t)((length + 15u) & ~15u);
    if (!hle_vm_write(va, bytes, length)) return 0;
    return va;
}
static uint32_t guest_string(const char *text) { return guest_alloc(text, strlen(text) + 1); }
static uint32_t call_import(const char *name, int argc, const uint32_t *args) {
    uint32_t va = hle_resolve(name);
    if (!va) return 0;
    mach_enter();
    uint32_t esp = g_esp, ebx = g_ebx, esi = g_esi, edi = g_edi, ebp = g_ebp;
    for (int i = argc - 1; i >= 0; --i) PUSH32(g_esp, args[i]);
    PUSH32(g_esp, RECOMP_RETADDR);
    recomp_func_t shim = recomp_lookup_import(va);
    check("registered import dispatch exists", shim != NULL);
    if (shim) shim();
    uint32_t result = g_eax;
    check("stdcall ABI stack purge", g_esp == esp);
    check("stdcall ABI nonvolatile registers", g_ebx == ebx && g_esi == esi && g_edi == edi && g_ebp == ebp);
    g_esp = esp; mach_leave(); return result;
}
static uint32_t open_guest(const char *path, uint32_t access, uint32_t share, uint32_t disposition) {
    uint32_t name_va = guest_string(path);
    uint32_t args[7] = {name_va, access, share, 0, disposition, 0, 0};
    return call_import("CreateFileA", 7, args);
}
static int close_guest(uint32_t handle) {
    uint32_t args[1] = {handle}; return call_import("CloseHandle", 1, args) != 0;
}
static uint32_t seek_guest(uint32_t handle, LONG low, LONG *high, DWORD origin) {
    uint32_t high_va = high ? guest_alloc(high, sizeof *high) : 0;
    uint32_t args[4] = {handle, (uint32_t)low, high_va, origin};
    uint32_t result = call_import("SetFilePointer", 4, args);
    if (high && high_va) hle_vm_read(high_va, high, sizeof *high);
    return result;
}
static int one_guest(const char *name, uint32_t handle) {
    uint32_t args[1] = {handle}; return call_import(name, 1, args) != 0;
}
typedef struct { uint32_t name_va, result; } copy_worker_args;
static DWORD WINAPI concurrent_copyup_open(void *opaque) {
    copy_worker_args *state = (copy_worker_args *)opaque;
    InterlockedIncrement(&g_copy_workers_ready);
    while (!InterlockedCompareExchange(&g_copy_workers_go, 0, 0)) SwitchToThread();
    uint32_t args[7] = {state->name_va, GENERIC_READ | GENERIC_WRITE, 7, 0, 3, 0, 0};
    state->result = call_import("CreateFileA", 7, args);
    return 0;
}
static int write_guest(uint32_t handle, const void *bytes, uint32_t length, uint32_t *written) {
    uint32_t buffer = guest_alloc(bytes, length), count = guest_alloc(&(uint32_t){0}, sizeof(uint32_t));
    uint32_t args[5] = {handle, buffer, length, count, 0};
    uint32_t result = call_import("WriteFile", 5, args);
    if (written) hle_vm_read(count, written, sizeof *written);
    return result != 0;
}
static int read_guest(uint32_t handle, void *buffer, uint32_t capacity, uint32_t *got) {
    uint32_t output = guest_cursor; guest_cursor += (capacity + 15u) & ~15u;
    uint32_t count = guest_alloc(&(uint32_t){0}, sizeof(uint32_t));
    uint32_t args[5] = {handle, output, capacity, count, 0};
    uint32_t result = call_import("ReadFile", 5, args);
    if (hle_vm_read(count, got, sizeof *got) && result && *got) hle_vm_read(output, buffer, *got);
    return result != 0;
}
static int hash_file(const WCHAR *path, BYTE digest[32]) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    BCRYPT_ALG_HANDLE alg = NULL; BCRYPT_HASH_HANDLE hash = NULL; DWORD object_size = 0, got = 0;
    BOOL ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0 &&
              BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&object_size, sizeof object_size, &got, 0) == 0;
    PUCHAR object = ok ? (PUCHAR)malloc(object_size) : NULL;
    ok = ok && object && BCryptCreateHash(alg, &hash, object, object_size, NULL, 0, 0) == 0;
    BYTE block[16384];
    while (ok) { DWORD n = 0; if (!ReadFile(file, block, sizeof block, &n, NULL)) { ok = FALSE; break; } if (!n) break; ok = BCryptHashData(hash, block, n, 0) == 0; }
    if (ok) ok = BCryptFinishHash(hash, digest, 32, 0) == 0;
    if (hash) BCryptDestroyHash(hash); if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    free(object); CloseHandle(file); return ok != 0;
}
static int file_identity(const WCHAR *path, DWORD *volume, DWORD *index_high, DWORD *index_low,
                         DWORD *size_high, DWORD *size_low) {
    HANDLE h = CreateFileW(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    BY_HANDLE_FILE_INFORMATION info; int ok = GetFileInformationByHandle(h, &info);
    if (ok) {
        if (volume) *volume = info.dwVolumeSerialNumber;
        if (index_high) *index_high = info.nFileIndexHigh;
        if (index_low) *index_low = info.nFileIndexLow;
        if (size_high) *size_high = info.nFileSizeHigh;
        if (size_low) *size_low = info.nFileSizeLow;
    }
    CloseHandle(h); return ok;
}
static int file_metadata(const WCHAR *path, BY_HANDLE_FILE_INFORMATION *info) {
    HANDLE h = CreateFileW(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int ok = GetFileInformationByHandle(h, info) != 0; CloseHandle(h); return ok;
}
static int write_disk(const WCHAR *path, const char *text) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD wrote = 0; BOOL ok = WriteFile(h, text, (DWORD)strlen(text), &wrote, NULL) && wrote == strlen(text);
    CloseHandle(h); return ok != 0;
}
static int read_disk(const WCHAR *path, char *out, DWORD capacity) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD got = 0; BOOL ok = ReadFile(h, out, capacity - 1, &got, NULL); out[got] = 0;
    CloseHandle(h); return ok != 0;
}
static void join(WCHAR *out, size_t cap, const WCHAR *root, const WCHAR *tail);
static int remove_tree(const WCHAR *path) {
    DWORD attrs = GetFileAttributesW(path);
    if (attrs == INVALID_FILE_ATTRIBUTES) return GetLastError() == ERROR_FILE_NOT_FOUND;
    if (!(attrs & FILE_ATTRIBUTE_DIRECTORY) || (attrs & FILE_ATTRIBUTE_REPARSE_POINT))
        return (attrs & FILE_ATTRIBUTE_DIRECTORY) ? RemoveDirectoryW(path) : DeleteFileW(path);
    WCHAR pattern[MAX_PATH]; WIN32_FIND_DATAW data;
    if (swprintf(pattern, MAX_PATH, L"%s\\*", path) < 0) return 0;
    HANDLE find = FindFirstFileW(pattern, &data);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..")) continue;
            WCHAR child[MAX_PATH]; join(child, MAX_PATH, path, data.cFileName);
            if (!remove_tree(child)) { FindClose(find); return 0; }
        } while (FindNextFileW(find, &data));
        DWORD error = GetLastError(); FindClose(find);
        if (error != ERROR_NO_MORE_FILES) return 0;
    } else if (GetLastError() != ERROR_FILE_NOT_FOUND) return 0;
    return RemoveDirectoryW(path) != 0;
}
static void join(WCHAR *out, size_t cap, const WCHAR *root, const WCHAR *tail) {
    swprintf(out, cap, L"%s\\%s", root, tail);
}
static int no_copyup_temps(const WCHAR *root) {
    WCHAR pattern[MAX_PATH]; WIN32_FIND_DATAW data;
    join(pattern, MAX_PATH, root, L"*");
    HANDLE find = FindFirstFileW(pattern, &data);
    if (find == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
    int clean = 1;
    do {
        if (!_wcsnicmp(data.cFileName, L".hle-copyup-", 12)) { clean = 0; break; }
    } while (FindNextFileW(find, &data));
    FindClose(find); return clean;
}


/* Synthetic campaign records transported by the real guest file service.
 * This checks persistence, not earned mission completion or the menu serializer. */
static int campaign_transport(const char *input, const char *output) {
    unsigned char records[35][61], restored[35][61];
    FILE *in = fopen(input, "rb");
    if (!in) return 2;
    size_t count = fread(records, 1, sizeof records, in);
    int extra = fgetc(in); fclose(in);
    if (count != sizeof records || extra != EOF) return 2;
    hle_mem_init();
    check("campaign guest reservation", hle_vm_reserve(GUEST_BASE, GUEST_SIZE) == GUEST_BASE);
    check("campaign file imports", win32hle_register(win32hle_kernel32_file_win32) == 12);
    WCHAR temp[MAX_PATH], root[MAX_PATH], base[MAX_PATH], overlay[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, temp);
    if (!n || n >= MAX_PATH || !GetTempFileNameW(temp, L"gpc", 0, root)) return 2;
    if (!DeleteFileW(root) || !CreateDirectoryW(root, NULL)) return 2;
    join(base, MAX_PATH, root, L"base"); join(overlay, MAX_PATH, root, L"overlay");
    check("campaign base directory", CreateDirectoryW(base, NULL));
    check("campaign overlay directory", CreateDirectoryW(overlay, NULL));
    char base_utf8[MAX_PATH * 4], overlay_utf8[MAX_PATH * 4];
    check("campaign base UTF8", WideCharToMultiByte(CP_UTF8, 0, base, -1, base_utf8, sizeof base_utf8, NULL, NULL) > 0);
    check("campaign overlay UTF8", WideCharToMultiByte(CP_UTF8, 0, overlay, -1, overlay_utf8, sizeof overlay_utf8, NULL, NULL) > 0);
    hle_set_drive('C', base_utf8); hle_set_overlay(base_utf8, overlay_utf8);
    for (unsigned id = 0; id < 35; ++id) {
        unsigned char expected[919] = {15, 0, 0, 0}, actual[920] = {0};
        unsigned slot = id % 15;
        memcpy(expected + 4 + slot * 61, records[id], 61);
        uint32_t h = open_guest("C:\\gpolice.sav", GENERIC_WRITE, 0, CREATE_ALWAYS), wrote = 0, got = 0;
        check("campaign save opens", h != INVALID_GUEST_HANDLE);
        /* Header/record writes deliberately cross separate guest calls. */
        check("campaign header persists", write_guest(h, expected, 4, &wrote) && wrote == 4);
        check("campaign records persist", write_guest(h, expected + 4, 915, &wrote) && wrote == 915);
        check("campaign writer closes", close_guest(h));
        h = open_guest("c:\\GPOLICE.SAV", GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING);
        check("campaign fresh read handle opens", h != INVALID_GUEST_HANDLE);
        check("campaign bytes roundtrip", read_guest(h, actual, sizeof actual, &got) && got == 919 && !memcmp(actual, expected, 919));
        check("campaign reader closes", close_guest(h));
        memcpy(restored[id], actual + 4 + slot * 61, 61);
    }
    check("campaign private fixture removed", remove_tree(root));
    if (failures) return 1;
    FILE *out = fopen(output, "wb");
    if (!out) return 2;
    int ok = fwrite(restored, 1, sizeof restored, out) == sizeof restored;
    if (fclose(out)) ok = 0;
    if (!ok) return 2;
    puts("PASS 35 synthetic 919-byte campaign files through real Windows HLE; closed and reopened; all 15 slot positions");
    return 0;
}

static uint32_t move_guest(const char *from, const char *to) {
    uint32_t args[] = {guest_string(from), guest_string(to)};
    return call_import("MoveFileA", 2, args);
}
static void move_contract(void) {
    WCHAR source[MAX_PATH], target[MAX_PATH], other[MAX_PATH]; BYTE before[32], after[32]; char content[64];
    join(source, MAX_PATH, g_base, L"move-source.txt");
    check("move base seed", write_disk(source, "original-move"));
    BY_HANDLE_FILE_INFORMATION old_info, new_info;
    HANDLE h = CreateFileW(source, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    check("move base identity before", h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &old_info));
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    check("move base hash before", hash_file(source, before));
    check("MoveFileA copies base and hides old logical name", move_guest("C:\\move-source.txt", "D:\\move-dest.txt"));
    check("moved source logically absent", open_guest("C:\\move-source.txt", GENERIC_READ, 1, OPEN_EXISTING) == INVALID_GUEST_HANDLE && hle_get_last_error() == ERROR_FILE_NOT_FOUND);
    join(target, MAX_PATH, g_overlay, L"move-dest.txt");
    check("destination contains source bytes", read_disk(target, content, sizeof content) && !strcmp(content, "original-move"));
    h = CreateFileW(source, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    check("base identity/time preserved", h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &new_info) &&
        old_info.dwVolumeSerialNumber == new_info.dwVolumeSerialNumber && old_info.nFileIndexLow == new_info.nFileIndexLow &&
        old_info.nFileIndexHigh == new_info.nFileIndexHigh && !memcmp(&old_info.ftLastWriteTime, &new_info.ftLastWriteTime, sizeof(FILETIME)));
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    check("base content never changed", hash_file(source, after) && !memcmp(before, after, 32));
    check("overlay move after source already whiteouted", move_guest("C:\\move-dest.txt", "C:\\move-again.txt"));
    check("same name collision", !move_guest("C:\\move-again.txt", "C:\\move-again.txt") && hle_get_last_error() == ERROR_ALREADY_EXISTS);
    join(other, MAX_PATH, g_base, L"move-existing.txt"); check("base collision seed", write_disk(other, "keep-base"));
    check("existing base target is not overwritten", !move_guest("C:\\move-again.txt", "C:\\move-existing.txt") && hle_get_last_error() == ERROR_ALREADY_EXISTS);
    join(other, MAX_PATH, g_overlay, L"move-existing-private.txt"); check("overlay collision seed", write_disk(other, "keep-private"));
    check("existing overlay target is not overwritten", !move_guest("C:\\move-again.txt", "C:\\move-existing-private.txt") && hle_get_last_error() == ERROR_ALREADY_EXISTS);
    check("missing source error", !move_guest("C:\\move-missing", "C:\\move-new") && hle_get_last_error() == ERROR_FILE_NOT_FOUND);
    check("missing destination parent error", !move_guest("C:\\move-again.txt", "C:\\missing-parent\\target") && hle_get_last_error() == ERROR_PATH_NOT_FOUND);
    uint32_t invalid[] = {0x50000000u, guest_string("C:\\move-new")};
    check("invalid source guest pointer", !call_import("MoveFileA", 2, invalid) && hle_get_last_error() == ERROR_NOACCESS);
    invalid[0] = guest_string("C:\\move-again.txt"); invalid[1] = 0xfffffffdu;
    check("invalid target guest pointer", !call_import("MoveFileA", 2, invalid) && hle_get_last_error() == ERROR_NOACCESS);
    join(source, MAX_PATH, g_base, L"move-fail.txt"); check("failure source seed", write_disk(source, "failure-safe"));
    InterlockedExchange(&g_copy_fail_after, 1);
    check("failed copy reports disk full", !move_guest("C:\\move-fail.txt", "C:\\move-failed-target") && hle_get_last_error() == ERROR_DISK_FULL);
    InterlockedExchange(&g_copy_fail_after, -1);
    InterlockedExchange(&g_publish_fail, 1);
    check("failed publish reports access error", !move_guest("C:\\move-fail.txt", "C:\\move-failed-target") && hle_get_last_error() == ERROR_ACCESS_DENIED);
    join(target, MAX_PATH, g_overlay, L"move-failed-target");
    check("failed publication leaves no destination", GetFileAttributesW(target) == INVALID_FILE_ATTRIBUTES);
    check("failed source marker rolled back", call_import("GetFileAttributesA", 1, &(uint32_t){guest_string("C:\\move-fail.txt")}) != INVALID_FILE_ATTRIBUTES);
    join(g_publish_collision_path, MAX_PATH, g_overlay, L"move-race-winner");
    InterlockedExchange(&g_publish_collision, 1);
    check("publication collision fails instead of opening winner", !move_guest("C:\\move-fail.txt", "C:\\move-race-winner") &&
        (hle_get_last_error() == ERROR_ALREADY_EXISTS || hle_get_last_error() == ERROR_FILE_EXISTS));
    check("concurrent winner preserved", read_disk(g_publish_collision_path, content, sizeof content) && !strcmp(content, "winner-content"));
    join(source, MAX_PATH, g_overlay, L"move-\x00e9.txt"); check("CP1252 move seed", write_disk(source, "accent"));
    check("CP1252 move across mapped roots", move_guest("C:\\move-\xe9.txt", "D:\\moved-\xe9.txt"));
    join(source, MAX_PATH, g_overlay, L"move-private-tree"); check("private tree seed", CreateDirectoryW(source, NULL));
    join(target, MAX_PATH, source, L"child"); check("private child seed", write_disk(target, "child"));
    check("private nonempty directory moves", move_guest("C:\\move-private-tree", "C:\\moved-private-tree"));
    join(source, MAX_PATH, g_base, L"move-empty"); check("empty base directory seed", CreateDirectoryW(source, NULL));
    check("empty base directory moves without base mutation", move_guest("C:\\move-empty", "C:\\moved-empty") && GetFileAttributesW(source) != INVALID_FILE_ATTRIBUTES);
    /* Deterministic source-parent junction swap at the old resolve/open gap. */
    join(g_race_dir, MAX_PATH, g_overlay, L"move-race-dir"); join(g_race_old, MAX_PATH, g_overlay, L"move-race-old");
    check("move race directory seed", CreateDirectoryW(g_race_dir, NULL));
    join(source, MAX_PATH, g_race_dir, L"victim.txt"); check("move race source", write_disk(source, "owned"));
    join(target, MAX_PATH, g_outside, L"victim.txt"); check("outside race source", write_disk(target, "outside"));
    check("outside move race hash", hash_file(target, before));
    InterlockedExchange(&race_armed, 1);
    check("source-parent junction swap refuses move", !move_guest("C:\\move-race-dir\\victim.txt", "C:\\move-escaped"));
    check("outside move race untouched", hash_file(target, after) && !memcmp(before, after, 32));
    check("remove owned race junction", RemoveDirectoryW(g_race_dir));
    check("restore owned race directory", MoveFileExW(g_race_old, g_race_dir, 0));
    join(g_race_dir, MAX_PATH, g_overlay, L"move-dest-parent"); join(g_race_old, MAX_PATH, g_overlay, L"move-dest-old");
    check("destination parent fixture", CreateDirectoryW(g_race_dir, NULL));
    InterlockedExchange(&race_armed, 1);
    check("destination-parent junction swap refuses publication", !move_guest("C:\\move-fail.txt", "C:\\move-dest-parent\\victim.txt"));
    check("destination swap preserves outside bytes", hash_file(target, after) && !memcmp(before, after, 32));
    check("remove destination junction", RemoveDirectoryW(g_race_dir));
    check("restore destination parent", MoveFileExW(g_race_old, g_race_dir, 0));
    check("stable source junction refused", make_junction((join(source, MAX_PATH, g_overlay, L"move-link"), source), g_outside) &&
        !move_guest("C:\\move-link\\victim.txt", "C:\\move-leaked"));
    check("remove stable junction", RemoveDirectoryW(source));
    join(source, MAX_PATH, g_overlay, L"move-hardlink");
    check("owned hardlink fixture", CreateHardLinkW(source, target, NULL));
    check("mutable hardlink source refused", !move_guest("C:\\move-hardlink", "C:\\move-hardlink-dest") &&
        (hle_get_last_error() == ERROR_ACCESS_DENIED || hle_get_last_error() == ERROR_TOO_MANY_LINKS));
    check("remove owned hardlink", DeleteFileW(source));
    check("outside identity preserved after link tests", hash_file(target, after) && !memcmp(before, after, 32));
    join(source, MAX_PATH, g_overlay, L"move-private-failure"); check("private failure seed", write_disk(source, "private-safe"));
    InterlockedExchange(&g_publish_fail, 1);
    check("failed private rename leaves source", !move_guest("C:\\move-private-failure", "C:\\move-private-failed-dest") &&
        read_disk(source, content, sizeof content) && !strcmp(content, "private-safe"));
    check("private rename retries after marker rollback", move_guest("C:\\move-private-failure", "C:\\move-private-retry"));
    join(source, MAX_PATH, g_overlay, L"move-source.txt"); check("whiteouted source recreated privately", write_disk(source, "recreated"));
    check("existing source marker does not leave old overlay copy", move_guest("C:\\move-source.txt", "C:\\move-recreated-dest") && GetFileAttributesW(source) == INVALID_FILE_ATTRIBUTES);
    check("move failures leave no copy temporaries", no_copyup_temps(g_overlay));
    puts("MoveFileA contract: ABI, COW, no-replace, rollback, Unicode and junction checks completed");
}
int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "--campaign-transport")) return campaign_transport(argv[2], argv[3]);
    if (argc != 1) return 2;
    hle_mem_init();
    check("guest memory allocated", hle_vm_reserve(GUEST_BASE, GUEST_SIZE) == GUEST_BASE);
    check("actual Windows file shim table registers", win32hle_register(win32hle_kernel32_file_win32) == 12);
    WCHAR temp[MAX_PATH], fixture[MAX_PATH], base[MAX_PATH], overlay[MAX_PATH], outside[MAX_PATH], file[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, temp); check("temporary directory available", n && n < MAX_PATH);
    check("unique fixture created", GetTempFileNameW(temp, L"gpr", 0, fixture) != 0);
    check("fixture seed removed", DeleteFileW(fixture)); check("fixture root created", CreateDirectoryW(fixture, NULL));
    join(base, MAX_PATH, fixture, L"gáme-base"); join(overlay, MAX_PATH, fixture, L"private-overlay");
    join(outside, MAX_PATH, fixture, L"outside-root");
    wcscpy(g_base, base); wcscpy(g_overlay, overlay); wcscpy(g_outside, outside);
    check("base directory created", CreateDirectoryW(base, NULL));
    check("overlay directory created", CreateDirectoryW(overlay, NULL));
    check("outside directory created", CreateDirectoryW(outside, NULL));
    join(file, MAX_PATH, base, L"Base.TXT"); check("base fixture created", write_disk(file, "base-content"));
    WCHAR cp1252_file[MAX_PATH]; join(cp1252_file, MAX_PATH, base, L"caf\u00e9.txt");
    check("CP1252 fixture created", write_disk(cp1252_file, "localized"));
    WCHAR outside_file[MAX_PATH]; join(outside_file, MAX_PATH, outside, L"secret.txt");
    check("outside fixture created", write_disk(outside_file, "outside-secret"));
    char utf8_base[32768], utf8_overlay[32768];
    check("base path converted", WideCharToMultiByte(CP_UTF8, 0, base, -1, utf8_base, sizeof utf8_base, NULL, NULL) > 0);
    check("overlay path converted", WideCharToMultiByte(CP_UTF8, 0, overlay, -1, utf8_overlay, sizeof utf8_overlay, NULL, NULL) > 0);
    hle_set_drive('C', utf8_base); hle_set_drive('D', utf8_base); hle_set_overlay(utf8_base, utf8_overlay);

    uint32_t drive_args[1] = {guest_string("C:\\")};
    check("GetDriveTypeA classifies mapped guest C drive as fixed", call_import("GetDriveTypeA", 1, drive_args) == DRIVE_FIXED);
    drive_args[0] = guest_string("D:\\");
    check("GetDriveTypeA classifies mapped guest D drive as fixed", call_import("GetDriveTypeA", 1, drive_args) == DRIVE_FIXED);
    drive_args[0] = guest_string("Q:\\");
    check("GetDriveTypeA rejects unmapped guest drive", call_import("GetDriveTypeA", 1, drive_args) == DRIVE_NO_ROOT_DIR);
    uint32_t attribute_args[1] = {guest_string("c:\\BASE.txt")};
    check("GetFileAttributesA resolves case-insensitive visible base file",
          call_import("GetFileAttributesA", 1, attribute_args) != INVALID_FILE_ATTRIBUTES);
    attribute_args[0] = guest_string("C:\\missing.txt");
    check("GetFileAttributesA reports missing guest path", call_import("GetFileAttributesA", 1, attribute_args) == INVALID_FILE_ATTRIBUTES &&
          hle_get_last_error() == ERROR_FILE_NOT_FOUND);
    uint32_t full_name = guest_string("C:\\folder\\..\\Base.TXT");
    uint32_t full_output = guest_alloc("xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", 32);
    uint32_t part_slot = guest_alloc(&(uint32_t){0xccccccccu}, sizeof(uint32_t));
    uint32_t full_args[4] = {full_name, 32, full_output, part_slot};
    check("GetFullPathNameA returns normalized guest path length",
          call_import("GetFullPathNameA", 4, full_args) == 11);
    char full_result[32] = {0}; uint32_t full_part = 0;
    hle_vm_read(full_output, full_result, sizeof full_result); hle_vm_read(part_slot, &full_part, sizeof full_part);
    check("GetFullPathNameA keeps guest drive and writes file-part pointer",
          !strcmp(full_result, "C:\\Base.TXT") && full_part == full_output + 3);
    full_args[1] = 4; full_args[2] = guest_alloc("KEEP", 4); full_args[3] = 0;
    uint32_t needed = call_import("GetFullPathNameA", 4, full_args);
    char short_result[4] = {0}; hle_vm_read(full_args[2], short_result, sizeof short_result);
    check("GetFullPathNameA reports required size without partial output",
          needed == 12 && hle_get_last_error() == ERROR_INSUFFICIENT_BUFFER && !memcmp(short_result, "KEEP", 4));
    WCHAR delete_base[MAX_PATH], delete_overlay[MAX_PATH];
    char delete_data[64] = {0};
    join(delete_base, MAX_PATH, base, L"delete-base.txt");
    join(delete_overlay, MAX_PATH, overlay, L"delete-overlay.txt");
    check("base delete fixture created", write_disk(delete_base, "keep-oem"));
    uint32_t delete_arg = guest_string("C:\\delete-base.txt");
    check("DeleteFileA hides a base file through a whiteout", one_guest("DeleteFileA", delete_arg));
    check("DeleteFileA preserves the original base asset", read_disk(delete_base, delete_data, sizeof delete_data) && !strcmp(delete_data, "keep-oem"));
    attribute_args[0] = guest_string("C:\\delete-base.txt");
    check("GetFileAttributesA cannot see a whiteouted base file",
          call_import("GetFileAttributesA", 1, attribute_args) == INVALID_FILE_ATTRIBUTES);
    check("overlay delete fixture created", write_disk(delete_overlay, "private"));
    uint32_t delete_overlay_arg = guest_string("C:\\delete-overlay.txt");
    check("DeleteFileA removes a private overlay copy", one_guest("DeleteFileA", delete_overlay_arg));
    check("private overlay file is removed", GetFileAttributesW(delete_overlay) == INVALID_FILE_ATTRIBUTES);
    WCHAR delete_race_base_dir[MAX_PATH], delete_race_base_file[MAX_PATH], delete_race_outside[MAX_PATH], delete_race_overlay_file[MAX_PATH];
    join(delete_race_base_dir, MAX_PATH, base, L"delete-race-dir");
    join(g_delete_race_dir, MAX_PATH, overlay, L"delete-race-dir");
    join(g_delete_race_old, MAX_PATH, overlay, L"delete-race-dir-old");
    check("delete junction race base directory created", CreateDirectoryW(delete_race_base_dir, NULL));
    check("delete junction race overlay directory created", CreateDirectoryW(g_delete_race_dir, NULL));
    join(delete_race_base_file, MAX_PATH, delete_race_base_dir, L"victim.txt");
    join(delete_race_overlay_file, MAX_PATH, g_delete_race_dir, L"victim.txt");
    join(delete_race_outside, MAX_PATH, outside, L"secret.txt");
    check("delete junction race base asset created", write_disk(delete_race_base_file, "base-victim"));
    check("delete junction race overlay copy created", write_disk(delete_race_overlay_file, "overlay-victim"));
    BYTE delete_outside_before[32], delete_outside_after[32];
    check("delete race outside hash captured", hash_file(delete_race_outside, delete_outside_before));
    InterlockedExchange(&delete_race_attempts, 0); InterlockedExchange(&delete_race_armed, 1);
    uint32_t delete_race_arg = guest_string("C:\\delete-race-dir\\victim.txt");
    int delete_race_result = one_guest("DeleteFileA", delete_race_arg);
    check("delete race hook fires", !delete_race_result && InterlockedCompareExchange(&delete_race_attempts, 0, 0) == 1);
    check("junction-swapped overlay deletion fails closed", hle_get_last_error() == ERROR_CANT_ACCESS_FILE ||
          hle_get_last_error() == ERROR_REPARSE_TAG_INVALID || hle_get_last_error() == ERROR_ACCESS_DENIED);
    check("outside file survives rejected overlay mutation", hash_file(delete_race_outside, delete_outside_after) &&
          !memcmp(delete_outside_before, delete_outside_after, sizeof delete_outside_before));
    if (GetFileAttributesW(g_delete_race_dir) != INVALID_FILE_ATTRIBUTES &&
        (GetFileAttributesW(g_delete_race_dir) & FILE_ATTRIBUTE_REPARSE_POINT)) RemoveDirectoryW(g_delete_race_dir);
    check("overlay directory restored after junction test", MoveFileExW(g_delete_race_old, g_delete_race_dir, MOVEFILE_WRITE_THROUGH));
    check("failed deletion removes its newly created whiteout",
          call_import("GetFileAttributesA", 1, &(uint32_t){guest_string("C:\\delete-race-dir\\victim.txt")}) != INVALID_FILE_ATTRIBUTES);

    uint32_t base_read = open_guest("C:\\base.txt", GENERIC_READ, FILE_SHARE_READ, 3);
    check("guest CreateFileA opens base through the real HLE dispatch", base_read != INVALID_GUEST_HANDLE && hle_handle_type(base_read) == 1);
    hle_set_last_error(ERROR_ACCESS_DENIED);
    check("GetFileType reports disk and clears last error for a live guest file handle",
          one_guest("GetFileType", base_read) == FILE_TYPE_DISK && hle_get_last_error() == ERROR_SUCCESS);
    check("GetFileType rejects a stale guest handle",
          one_guest("GetFileType", 0xDEADBEEFu) == FILE_TYPE_UNKNOWN && hle_get_last_error() == ERROR_INVALID_HANDLE);
    char data[64] = {0}; uint32_t got = 0;
    check("guest ReadFile reads base bytes", read_guest(base_read, data, sizeof data, &got) && got == 12 && !memcmp(data, "base-content", 12));
    check("guest EOF succeeds with zero bytes", read_guest(base_read, data, sizeof data, &got) && got == 0);
    uint32_t denied_written = 0;
    check("WriteFile refuses a read-only file handle", !write_guest(base_read, "x", 1, &denied_written) &&
          hle_get_last_error() == ERROR_ACCESS_DENIED);
    check("guest CloseHandle closes base handle", close_guest(base_read));
    check("double close fails", !close_guest(base_read) && hle_get_last_error() == ERROR_INVALID_HANDLE);
    uint32_t localized = open_guest("C:\\caf\xE9.TXT", GENERIC_READ, FILE_SHARE_READ, 3);
    memset(data, 0, sizeof data); got = 0;
    check("CreateFileA decodes the guest ANSI path using CP1252", localized != INVALID_GUEST_HANDLE &&
          read_guest(localized, data, sizeof data, &got) && got == 9 && !memcmp(data, "localized", 9));
    uint32_t noaccess_count = guest_alloc(&(uint32_t){0}, sizeof(uint32_t));
    uint32_t bad_read_args[5] = {localized, 0x50000000u, 4, noaccess_count, 0};
    check("ReadFile rejects an invalid guest destination", call_import("ReadFile", 5, bad_read_args) == 0 &&
          hle_get_last_error() == ERROR_NOACCESS);
    uint32_t bad_write_args[5] = {localized, 0x50000000u, 4, noaccess_count, 0};
    check("WriteFile rejects an invalid guest source", call_import("WriteFile", 5, bad_write_args) == 0 &&
          hle_get_last_error() == ERROR_NOACCESS);
    uint32_t unsupported_name = guest_string("C:\\base.txt");
    struct { uint32_t length, descriptor, inherit; } security_attributes = {12u, 0u, 1u};
    uint32_t security_va = guest_alloc(&security_attributes, sizeof security_attributes);
    uint32_t secure_open[7] = {unsupported_name, GENERIC_READ, FILE_SHARE_READ, security_va, 3, FILE_ATTRIBUTE_NORMAL, 0};
    uint32_t secure_handle = call_import("CreateFileA", 7, secure_open);
    check("CreateFileA accepts inheritable guest security attributes",
          secure_handle != 0xFFFFFFFFu && hle_get_last_error() == ERROR_SUCCESS);
    check("CreateFileA applies guest handle inheritance",
          InterlockedCompareExchange(&observed_inheritable_handle, 0, 0) != 0);
    check("CreateFileA closes handle opened with guest security attributes",
          secure_handle != 0xFFFFFFFFu && close_guest(secure_handle));
    secure_open[3] = 0x00500000u;
    check("CreateFileA rejects unreadable guest security attributes", call_import("CreateFileA", 7, secure_open) == 0xFFFFFFFFu &&
          hle_get_last_error() == ERROR_NOACCESS);
    uint32_t unsupported_overlapped[7] = {unsupported_name, GENERIC_READ, FILE_SHARE_READ, 0, 3, FILE_FLAG_OVERLAPPED, 0};
    check("CreateFileA rejects unsupported overlapped I/O", call_import("CreateFileA", 7, unsupported_overlapped) == 0xFFFFFFFFu &&
          hle_get_last_error() == ERROR_NOT_SUPPORTED);
    check("localized file handle closes", localized != INVALID_GUEST_HANDLE && close_guest(localized));

    BYTE base_hash_before[32], base_hash_after[32], outside_hash_before[32], outside_hash_after[32];
    check("base hash captured", hash_file(file, base_hash_before));
    check("outside hash captured", hash_file(outside_file, outside_hash_before));
    uint32_t cow = open_guest("C:\\BASE.txt", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, 3);
    check("write-capable OPEN_EXISTING performs safe copy-on-write", cow != INVALID_GUEST_HANDLE);
    uint32_t wrote = 0;
    check("guest WriteFile writes overlay bytes", write_guest(cow, "save-content", 12, &wrote) && wrote == 12);
    check("copy-on-write handle closes", close_guest(cow));
    check("immutable base hash is unchanged", hash_file(file, base_hash_after) && !memcmp(base_hash_before, base_hash_after, 32));
    join(file, MAX_PATH, overlay, L"Base.TXT");
    check("overlay copy contains guest write", read_disk(file, data, sizeof data) && !strcmp(data, "save-content"));

    uint32_t positioned = open_guest("C:\\base.txt", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, 3);
    check("positioned overlay handle opens", positioned != INVALID_GUEST_HANDLE);
    LONG high_part = 0;
    check("SetFilePointer seeks to beginning", seek_guest(positioned, 0, &high_part, FILE_BEGIN) == 0 && high_part == 0);
    check("SetFilePointer seeks forward from current", seek_guest(positioned, 5, NULL, FILE_CURRENT) == 5);
    memset(data, 0, sizeof data); got = 0;
    check("ReadFile observes current seek position", read_guest(positioned, data, 7, &got) && got == 7 && !memcmp(data, "content", 7));
    check("SetFilePointer seeks backward from end", seek_guest(positioned, -7, NULL, FILE_END) == 5);
    check("SetFilePointer rejects invalid origin", seek_guest(positioned, 0, NULL, 3) == INVALID_SET_FILE_POINTER &&
          hle_get_last_error() == ERROR_INVALID_PARAMETER);
    check("SetFilePointer rejects inaccessible high pointer", call_import("SetFilePointer", 4,
          (uint32_t[4]){positioned, 0, 0x50000000u, FILE_BEGIN}) == INVALID_SET_FILE_POINTER &&
          hle_get_last_error() == ERROR_NOACCESS);
    check("SetFilePointer seeks to exact signed position", seek_guest(positioned, 12, &high_part, FILE_BEGIN) == 12);
    check("FlushFileBuffers flushes writable handle", one_guest("FlushFileBuffers", positioned));
    check("positioned overlay handle closes", close_guest(positioned));
    check("FlushFileBuffers rejects invalid handle", !one_guest("FlushFileBuffers", 0xDEADBEEFu) && hle_get_last_error() == ERROR_INVALID_HANDLE);

    WCHAR sparse_path[MAX_PATH]; join(sparse_path, MAX_PATH, overlay, L"large-sparse.bin");
    HANDLE sparse = CreateFileW(sparse_path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD sparse_bytes = 0;
    check("sparse size fixture opened", sparse != INVALID_HANDLE_VALUE);
    check("sparse size fixture marked sparse", sparse != INVALID_HANDLE_VALUE &&
          DeviceIoControl(sparse, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &sparse_bytes, NULL));
    LARGE_INTEGER sparse_end; sparse_end.HighPart = 1; sparse_end.LowPart = 1;
    check("native sparse fixture extends beyond 32-bit size", sparse != INVALID_HANDLE_VALUE &&
          SetFilePointerEx(sparse, sparse_end, NULL, FILE_BEGIN) && SetEndOfFile(sparse));
    if (sparse != INVALID_HANDLE_VALUE) CloseHandle(sparse);
    uint32_t large = open_guest("C:\\large-sparse.bin", GENERIC_READ, FILE_SHARE_READ, 3);
    high_part = 1;
    check("large sparse file guest handle opens", large != INVALID_GUEST_HANDLE);
    check("SetFilePointer accepts signed high-order offset", seek_guest(large, 1, &high_part, FILE_BEGIN) == 1 && high_part == 1);
    check("large sparse guest handle closes", large != INVALID_GUEST_HANDLE && close_guest(large));

    WCHAR cow_hardlink[MAX_PATH]; join(cow_hardlink, MAX_PATH, outside, L"overlay-alias.bin");
    check("mutable overlay hard-link fixture created", CreateHardLinkW(cow_hardlink, file, NULL));
    BYTE alias_hash_before[32], alias_hash_after[32];
    BY_HANDLE_FILE_INFORMATION overlay_info_before, overlay_info_after, alias_info_before, alias_info_after;
    check("overlay hard-link hash captured", hash_file(file, alias_hash_before));
    check("overlay identity and metadata captured", file_metadata(file, &overlay_info_before));
    check("outside alias identity and metadata captured", file_metadata(cow_hardlink, &alias_info_before) &&
          alias_info_before.dwVolumeSerialNumber == overlay_info_before.dwVolumeSerialNumber &&
          alias_info_before.nFileIndexHigh == overlay_info_before.nFileIndexHigh &&
          alias_info_before.nFileIndexLow == overlay_info_before.nFileIndexLow && overlay_info_before.nNumberOfLinks == 2);
    uint32_t hardlink_write = open_guest("C:\\base.txt", GENERIC_WRITE, FILE_SHARE_READ, 3);
    check("mutable multi-link overlay object is refused", hardlink_write == INVALID_GUEST_HANDLE &&
          (hle_get_last_error() == ERROR_TOO_MANY_LINKS || hle_get_last_error() == ERROR_ACCESS_DENIED));
    check("hard-link write refusal preserves both identities and metadata",
          file_metadata(file, &overlay_info_after) && file_metadata(cow_hardlink, &alias_info_after) &&
          overlay_info_after.dwVolumeSerialNumber == overlay_info_before.dwVolumeSerialNumber &&
          overlay_info_after.nFileIndexHigh == overlay_info_before.nFileIndexHigh &&
          overlay_info_after.nFileIndexLow == overlay_info_before.nFileIndexLow &&
          overlay_info_after.nFileSizeHigh == overlay_info_before.nFileSizeHigh &&
          overlay_info_after.nFileSizeLow == overlay_info_before.nFileSizeLow &&
          overlay_info_after.dwFileAttributes == overlay_info_before.dwFileAttributes &&
          CompareFileTime(&overlay_info_after.ftCreationTime, &overlay_info_before.ftCreationTime) == 0 &&
          CompareFileTime(&overlay_info_after.ftLastWriteTime, &overlay_info_before.ftLastWriteTime) == 0 &&
          alias_info_after.nFileIndexHigh == alias_info_before.nFileIndexHigh &&
          alias_info_after.nFileIndexLow == alias_info_before.nFileIndexLow && hash_file(file, alias_hash_after) &&
          !memcmp(alias_hash_before, alias_hash_after, sizeof alias_hash_before));
    check("hard-link fixture removed", DeleteFileW(cow_hardlink));

    WCHAR failed_copy[MAX_PATH], failed_publish[MAX_PATH];
    join(failed_copy, MAX_PATH, base, L"copy-failure.bin");
    join(failed_publish, MAX_PATH, base, L"publish-failure.bin");
    check("copy failure source created", write_disk(failed_copy, "copy-failure-payload"));
    check("publish failure source created", write_disk(failed_publish, "publish-failure-payload"));
    WCHAR failed_copy_overlay[MAX_PATH], failed_publish_overlay[MAX_PATH];
    join(failed_copy_overlay, MAX_PATH, overlay, L"copy-failure.bin");
    join(failed_publish_overlay, MAX_PATH, overlay, L"publish-failure.bin");
    InterlockedExchange(&g_copy_fail_after, 1);
    uint32_t injected = open_guest("C:\\copy-failure.bin", GENERIC_WRITE, FILE_SHARE_READ, 3);
    InterlockedExchange(&g_copy_fail_after, -1);
    check("injected mid-copy failure aborts guest open", injected == INVALID_GUEST_HANDLE && hle_get_last_error() == ERROR_DISK_FULL);
    check("mid-copy failure leaves no published target", GetFileAttributesW(failed_copy_overlay) == INVALID_FILE_ATTRIBUTES);
    InterlockedExchange(&g_publish_fail, 1);
    injected = open_guest("C:\\publish-failure.bin", GENERIC_WRITE, FILE_SHARE_READ, 3);
    check("injected publication failure aborts guest open", injected == INVALID_GUEST_HANDLE && hle_get_last_error() == ERROR_ACCESS_DENIED);
    check("publication failure leaves no published target", GetFileAttributesW(failed_publish_overlay) == INVALID_FILE_ATTRIBUTES);
    check("recoverable copy failures remove temporary objects", no_copyup_temps(overlay));
    check("base source survives copy failures", read_disk(failed_copy, data, sizeof data) && !strcmp(data, "copy-failure-payload"));
    check("publication source survives copy failures", read_disk(failed_publish, data, sizeof data) && !strcmp(data, "publish-failure-payload"));

    WCHAR collision_source[MAX_PATH], collision_target[MAX_PATH];
    join(collision_source, MAX_PATH, base, L"copy-collision.bin");
    join(collision_target, MAX_PATH, overlay, L"copy-collision.bin");
    check("copy collision source created", write_disk(collision_source, "base-winner-source"));
    wcscpy(g_publish_collision_path, collision_target);
    InterlockedExchange(&g_publish_collision, 1);
    uint32_t collision_open = open_guest("C:\\copy-collision.bin", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, 3);
    check("copy-up collision opens independent overlay winner", collision_open != INVALID_GUEST_HANDLE);
    memset(data, 0, sizeof data); got = 0;
    check("copy-up collision preserves winner bytes", collision_open != INVALID_GUEST_HANDLE &&
          seek_guest(collision_open, 0, NULL, FILE_BEGIN) == 0 && read_guest(collision_open, data, sizeof data, &got) &&
          got == 14 && !memcmp(data, "winner-content", 14));
    if (collision_open != INVALID_GUEST_HANDLE) close_guest(collision_open);
    check("copy-up collision removes losing temporary object", no_copyup_temps(overlay));

    WCHAR concurrent_source[MAX_PATH], concurrent_overlay[MAX_PATH];
    join(concurrent_source, MAX_PATH, base, L"concurrent-copy.bin");
    join(concurrent_overlay, MAX_PATH, overlay, L"concurrent-copy.bin");
    check("concurrent copy-up source created", write_disk(concurrent_source, "concurrent-base"));
    copy_worker_args copy_args[2] = {{guest_string("C:\\concurrent-copy.bin"), INVALID_GUEST_HANDLE},
                                    {0, INVALID_GUEST_HANDLE}};
    copy_args[1].name_va = copy_args[0].name_va;
    InterlockedExchange(&g_copy_workers_ready, 0); InterlockedExchange(&g_copy_workers_go, 0);
    HANDLE copy_threads[2] = {CreateThread(NULL, 0, concurrent_copyup_open, &copy_args[0], 0, NULL),
                              CreateThread(NULL, 0, concurrent_copyup_open, &copy_args[1], 0, NULL)};
    check("concurrent copy-up workers start", copy_threads[0] != NULL && copy_threads[1] != NULL);
    if (copy_threads[0] && copy_threads[1]) {
        while (InterlockedCompareExchange(&g_copy_workers_ready, 0, 0) != 2) SwitchToThread();
        InterlockedExchange(&g_copy_workers_go, 1);
        WaitForMultipleObjects(2, copy_threads, TRUE, INFINITE);
        CloseHandle(copy_threads[0]); CloseHandle(copy_threads[1]);
        check("simultaneous guest copy-up opens both succeed", copy_args[0].result != INVALID_GUEST_HANDLE &&
              copy_args[1].result != INVALID_GUEST_HANDLE);
        if (copy_args[0].result != INVALID_GUEST_HANDLE) close_guest(copy_args[0].result);
        if (copy_args[1].result != INVALID_GUEST_HANDLE) close_guest(copy_args[1].result);
        check("concurrent copy-up leaves one complete private file", read_disk(concurrent_overlay, data, sizeof data) &&
              !strcmp(data, "concurrent-base"));
        check("concurrent copy-up leaves no temporary object", no_copyup_temps(overlay));
    } else {
        InterlockedExchange(&g_copy_workers_go, 1);
        for (int i = 0; i < 2; ++i) if (copy_threads[i]) {
            WaitForSingleObject(copy_threads[i], INFINITE); CloseHandle(copy_threads[i]);
        }
    }

    uint32_t always = open_guest("C:\\new.dat", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, 4);
    check("OPEN_ALWAYS creates a private file", always != INVALID_GUEST_HANDLE && hle_get_last_error() == 0);
    check("OPEN_ALWAYS handle closes", close_guest(always));
    uint32_t write_only = open_guest("C:\\write-only.dat", GENERIC_WRITE, FILE_SHARE_READ, 4);
    check("write-only private file creates", write_only != INVALID_GUEST_HANDLE);
    check("ReadFile refuses a write-only file handle", write_only != INVALID_GUEST_HANDLE &&
          !read_guest(write_only, data, sizeof data, &got) && hle_get_last_error() == ERROR_ACCESS_DENIED);
    check("write-only file handle closes", write_only != INVALID_GUEST_HANDLE && close_guest(write_only));
    always = open_guest("C:\\new.dat", GENERIC_READ, FILE_SHARE_READ, 4);
    check("OPEN_ALWAYS existing reports ERROR_ALREADY_EXISTS", always != INVALID_GUEST_HANDLE && hle_get_last_error() == ERROR_ALREADY_EXISTS);
    check("OPEN_ALWAYS existing handle closes", close_guest(always));
    uint32_t share_hold = open_guest("C:\\new.dat", GENERIC_READ, FILE_SHARE_READ, 3);
    uint32_t share_conflict = open_guest("C:\\new.dat", GENERIC_WRITE, FILE_SHARE_READ, 3);
    check("sharing conflict is reported by the native file open", share_hold != INVALID_GUEST_HANDLE &&
          share_conflict == INVALID_GUEST_HANDLE && hle_get_last_error() == ERROR_SHARING_VIOLATION);
    check("sharing-conflict owner closes", share_hold != INVALID_GUEST_HANDLE && close_guest(share_hold));
    uint32_t missing = open_guest("C:\\missing.dat", GENERIC_READ, FILE_SHARE_READ, 3);
    check("missing OPEN_EXISTING reports file-not-found", missing == INVALID_GUEST_HANDLE &&
          hle_get_last_error() == ERROR_FILE_NOT_FOUND);
    uint32_t missing_parent = open_guest("C:\\missing-parent\\new.dat", GENERIC_WRITE, FILE_SHARE_READ, 4);
    check("create below a missing parent is rejected", missing_parent == INVALID_GUEST_HANDLE &&
          hle_get_last_error() == ERROR_PATH_NOT_FOUND);
    uint32_t collision = open_guest("C:\\base.txt", GENERIC_WRITE, FILE_SHARE_READ, 1);
    check("CREATE_NEW collision is rejected", collision == INVALID_GUEST_HANDLE && hle_get_last_error() == ERROR_FILE_EXISTS);
    uint32_t truncate = open_guest("C:\\base.txt", GENERIC_WRITE, FILE_SHARE_READ, 5);
    check("TRUNCATE_EXISTING creates an empty private copy", truncate != INVALID_GUEST_HANDLE);
    check("truncate handle closes", truncate != INVALID_GUEST_HANDLE && close_guest(truncate));
    uint32_t create_always = open_guest("C:\\base.txt", GENERIC_WRITE, FILE_SHARE_READ, 2);
    check("CREATE_ALWAYS succeeds and reports existing target", create_always != INVALID_GUEST_HANDLE && hle_get_last_error() == ERROR_ALREADY_EXISTS);
    check("CREATE_ALWAYS handle closes", create_always != INVALID_GUEST_HANDLE && close_guest(create_always));
    WCHAR readonly_file[MAX_PATH], readonly_overlay[MAX_PATH];
    join(readonly_file, MAX_PATH, base, L"readonly.bin");
    join(readonly_overlay, MAX_PATH, overlay, L"readonly.bin");
    check("readonly COW fixture created", write_disk(readonly_file, "read-only-base"));
    check("readonly COW fixture marked", SetFileAttributesW(readonly_file, FILE_ATTRIBUTE_READONLY));
    uint32_t readonly_write = open_guest("C:\\readonly.bin", GENERIC_WRITE, FILE_SHARE_READ, 3);
    check("readonly base file refuses a write-capable open", readonly_write == INVALID_GUEST_HANDLE &&
          hle_get_last_error() == ERROR_ACCESS_DENIED);
    check("failed readonly copy-up leaves no overlay object", GetFileAttributesW(readonly_overlay) == INVALID_FILE_ATTRIBUTES);
    SetFileAttributesW(readonly_file, FILE_ATTRIBUTE_NORMAL);

    uint32_t slot = open_guest("C:\\new.dat", GENERIC_READ, FILE_SHARE_READ, 3);
    uint32_t slot_id = slot; check("first file handle exists", slot != INVALID_GUEST_HANDLE && close_guest(slot));
    uint32_t reused = open_guest("C:\\new.dat", GENERIC_READ, FILE_SHARE_READ, 3);
    check("guest handle table reuses its 32-bit slot", reused == slot_id && hle_handle_type(reused) == 1);
    check("reused native handle closes once", close_guest(reused));
    check("invalid guest handle fails", !close_guest(0xDEADBEEFu) && hle_get_last_error() == ERROR_INVALID_HANDLE);

    WCHAR race_file[MAX_PATH], outside_race[MAX_PATH];
    join(g_race_dir, MAX_PATH, base, L"race-dir"); join(g_race_old, MAX_PATH, base, L"race-dir-old");
    check("race directory created", CreateDirectoryW(g_race_dir, NULL));
    join(race_file, MAX_PATH, g_race_dir, L"safe.bin"); check("race base file created", write_disk(race_file, "safe-base"));
    join(outside_race, MAX_PATH, outside, L"safe.bin"); check("race outside file created", write_disk(outside_race, "outside-safe"));
    DWORD base_size_high = 0, base_size_low = 0, outside_size_high = 0, outside_size_low = 0;
    check("race base file identity captured", file_identity(race_file, &g_base_volume, &g_base_index_high,
          &g_base_index_low, &base_size_high, &base_size_low));
    check("race outside file identity captured", file_identity(outside_race, &g_outside_volume,
          &g_outside_index_high, &g_outside_index_low, &outside_size_high, &outside_size_low));
    BYTE race_hash_before[32], race_hash_after[32]; check("race outside hash captured", hash_file(outside_race, race_hash_before));
    uint32_t identity_probe = open_guest("C:\\race-dir\\safe.bin", GENERIC_READ, FILE_SHARE_READ, 3);
    check("guest file service returns the base race-file identity", identity_probe != INVALID_GUEST_HANDLE &&
          InterlockedCompareExchange(&observed_base_identity, 0, 0) == 1);
    check("identity probe handle closes", identity_probe != INVALID_GUEST_HANDLE && close_guest(identity_probe));
    LONG opens_before_race = InterlockedCompareExchange(&observed_open_count, 0, 0);
    LONG armed = InterlockedExchange(&race_armed, 1); (void)armed;
    uint32_t raced = open_guest("C:\\race-dir\\safe.bin", GENERIC_READ, FILE_SHARE_READ, 3);
    check("deterministic junction swap was attempted", InterlockedCompareExchange(&race_attempts, 0, 0) == 1);
    check("guest file open refuses the swapped junction", raced == INVALID_GUEST_HANDLE);
    check("rejected junction open returned no native handle", InterlockedCompareExchange(&observed_open_count, 0, 0) == opens_before_race);
    check("no outside native file identity was observed", InterlockedCompareExchange(&observed_outside_identity, 0, 0) == 0);
    check("outside file hash remains unchanged", hash_file(outside_race, race_hash_after) && !memcmp(race_hash_before, race_hash_after, 32));
    if (GetFileAttributesW(g_race_dir) != INVALID_FILE_ATTRIBUTES && (GetFileAttributesW(g_race_dir) & FILE_ATTRIBUTE_REPARSE_POINT)) {
        RemoveDirectoryW(g_race_dir);
        MoveFileExW(g_race_old, g_race_dir, MOVEFILE_WRITE_THROUGH);
    }
    DWORD base_size_high_after = 0, base_size_low_after = 0, outside_size_high_after = 0, outside_size_low_after = 0;
    DWORD base_volume_after = 0, base_index_high_after = 0, base_index_low_after = 0;
    DWORD outside_volume_after = 0, outside_index_high_after = 0, outside_index_low_after = 0;
    check("race base identity and size remain unchanged", file_identity(race_file, &base_volume_after,
          &base_index_high_after, &base_index_low_after, &base_size_high_after, &base_size_low_after) &&
          base_volume_after == g_base_volume && base_index_high_after == g_base_index_high &&
          base_index_low_after == g_base_index_low && base_size_high_after == base_size_high &&
          base_size_low_after == base_size_low);
    check("race outside identity and size remain unchanged", file_identity(outside_race, &outside_volume_after,
          &outside_index_high_after, &outside_index_low_after, &outside_size_high_after, &outside_size_low_after) &&
          outside_volume_after == g_outside_volume && outside_index_high_after == g_outside_index_high &&
          outside_index_low_after == g_outside_index_low && outside_size_high_after == outside_size_high &&
          outside_size_low_after == outside_size_low);
    HANDLE swap_thread = CreateThread(NULL, 0, concurrent_junction_swaps, NULL, 0, NULL);
    check("concurrent junction-swap worker starts", swap_thread != NULL);
    if (swap_thread) {
        int wrong_contents = 0, open_successes = 0;
        for (int i = 0; i < 128; ++i) {
            uint32_t handle = open_guest("C:\\race-dir\\safe.bin", GENERIC_READ, FILE_SHARE_READ, 3);
            if (handle != INVALID_GUEST_HANDLE) {
                char raced_bytes[32] = {0}; uint32_t raced_got = 0;
                if (!read_guest(handle, raced_bytes, sizeof raced_bytes, &raced_got) || raced_got != 9 ||
                    memcmp(raced_bytes, "safe-base", 9)) wrong_contents++;
                open_successes++;
                close_guest(handle);
            }
        }
        InterlockedExchange(&race_swap_stop, 1);
        WaitForSingleObject(swap_thread, INFINITE); CloseHandle(swap_thread);
        printf("concurrent junction swaps: %ld; guest open attempts: 128; successful opens: %d\n",
               InterlockedCompareExchange(&race_swap_count, 0, 0), open_successes);
        check("concurrent junction swaps actually occurred", InterlockedCompareExchange(&race_swap_count, 0, 0) > 0);
        check("concurrent guest opens never read outside-root bytes", wrong_contents == 0);
        check("concurrent guest opens returned no outside identity", InterlockedCompareExchange(&observed_outside_identity, 0, 0) == 0);
        check("concurrent file-open attempts completed", open_successes > 0 || InterlockedCompareExchange(&race_swap_count, 0, 0) > 0);
    }
    check("race outside SHA-256 remains unchanged after concurrent swaps", hash_file(outside_race, race_hash_after) && !memcmp(race_hash_before, race_hash_after, 32));

    check("outside final hash unchanged", hash_file(outside_file, outside_hash_after) && !memcmp(outside_hash_before, outside_hash_after, 32));
    check("no file-service handle remains", hle_handle_type(base_read) == 0 && hle_handle_type(cow) == 0);
    move_contract();
    check("temporary fixture removed", remove_tree(fixture));
    if (failures) fprintf(stderr, "kernel32_file_io_test: %d failure(s)\n", failures);
    else puts("kernel32_file_io_test: all guest file-service checks passed");
    return failures ? 1 : 0;
}
