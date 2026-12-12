#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winioctl.h>
#include <bcrypt.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "win32hle.h"

static int failures;
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "FAIL %s:%d: %s (winerr=%lu)\n", __FILE__, __LINE__, #expr, GetLastError()); \
    failures++; \
} } while (0)

static int write_file(const WCHAR *path, const char *data) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD n = 0, want = (DWORD)strlen(data);
    int ok = WriteFile(h, data, want, &n, NULL) && n == want;
    CloseHandle(h); return ok;
}
static int read_file(const WCHAR *path, char *out, size_t cap) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD n = 0; int ok = ReadFile(h, out, (DWORD)(cap - 1), &n, NULL);
    out[n] = 0; CloseHandle(h); return ok;
}
static int sha256_file(const WCHAR *path, BYTE digest[32]) {
    BCRYPT_ALG_HANDLE algorithm = NULL; BCRYPT_HASH_HANDLE hash = NULL;
    DWORD object_size = 0, received = 0; BYTE *object = NULL; BYTE buffer[4096]; int ok = 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0 ||
        BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, (PUCHAR)&object_size, sizeof object_size, &received, 0) < 0 ||
        !object_size || !(object = (BYTE *)malloc(object_size)) ||
        BCryptCreateHash(algorithm, &hash, object, object_size, NULL, 0, 0) < 0) goto done;
    for (;;) {
        DWORD count = 0;
        if (!ReadFile(file, buffer, sizeof buffer, &count, NULL)) goto done;
        if (!count) break;
        if (BCryptHashData(hash, buffer, count, 0) < 0) goto done;
    }
    ok = BCryptFinishHash(hash, digest, 32, 0) >= 0;
done:
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    free(object); CloseHandle(file); return ok;
}
static void join(WCHAR *out, size_t cap, const WCHAR *a, const WCHAR *b) {
    _snwprintf(out, cap, L"%s\\%s", a, b); out[cap - 1] = 0;
}
static int expect_guest(const char *guest, const WCHAR *expected) {
    char host[32768]; WCHAR wide[32768], canonical[32768];
    if (!hle_host_path(guest, host, sizeof host)) return 0;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, host, -1, wide, 32768);
    DWORD full_n = GetFullPathNameW(expected, 32768, canonical, NULL);
    if (!n || !full_n || full_n >= 32768) return 0;
    WCHAR extended[32768]; _snwprintf(extended, 32768, L"\\\\?\\%s", canonical); extended[32767] = 0;
    return CompareStringOrdinal(wide, -1, extended, -1, TRUE) == CSTR_EQUAL;
}

static int make_junction(const WCHAR *link_path, const WCHAR *target_path) {
    WCHAR substitute[1024];
    _snwprintf(substitute, 1024, L"\\??\\%s", target_path); substitute[1023] = 0;
    size_t sub_chars = wcslen(substitute), print_chars = wcslen(target_path);
    typedef struct {
        DWORD tag; WORD data_length; WORD reserved;
        WORD sub_offset; WORD sub_length; WORD print_offset; WORD print_length;
        WCHAR path[2048];
    } mount_reparse;
    mount_reparse data; memset(&data, 0, sizeof data);
    data.tag = IO_REPARSE_TAG_MOUNT_POINT;
    data.sub_offset = 0; data.sub_length = (WORD)(sub_chars * sizeof(WCHAR));
    memcpy(data.path, substitute, data.sub_length);
    data.print_offset = (WORD)(data.sub_length + sizeof(WCHAR));
    data.print_length = (WORD)(print_chars * sizeof(WCHAR));
    memcpy((BYTE *)data.path + data.print_offset, target_path, data.print_length);
    data.data_length = (WORD)(8 + data.sub_length + sizeof(WCHAR) + data.print_length + sizeof(WCHAR));
    HANDLE h = CreateFileW(link_path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD returned = 0;
    BOOL ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &data, 8 + data.data_length,
                              NULL, 0, &returned, NULL);
    CloseHandle(h); return ok != 0;
}

static int remove_tree(const WCHAR *path) {
    DWORD attrs = GetFileAttributesW(path);
    if (attrs == INVALID_FILE_ATTRIBUTES) return 1;
    if (attrs & FILE_ATTRIBUTE_REPARSE_POINT)
        return (attrs & FILE_ATTRIBUTE_DIRECTORY) ? RemoveDirectoryW(path) : DeleteFileW(path);
    if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) return DeleteFileW(path);
    WCHAR *pattern = (WCHAR *)malloc(32768 * sizeof(WCHAR));
    WCHAR *child = (WCHAR *)malloc(32768 * sizeof(WCHAR));
    if (!pattern || !child) { free(pattern); free(child); return 0; }
    _snwprintf(pattern, 32768, L"%s\\*", path); pattern[32767] = 0;
    WIN32_FIND_DATAW data; HANDLE find = FindFirstFileW(pattern, &data);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(data.cFileName, L".") || !wcscmp(data.cFileName, L"..")) continue;
            _snwprintf(child, 32768, L"%s\\%s", path, data.cFileName); child[32767] = 0;
            if (!remove_tree(child)) { FindClose(find); free(pattern); free(child); return 0; }
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    free(pattern); free(child); return RemoveDirectoryW(path) != 0;
}
typedef struct { int id; int failures; } worker_args;
static DWORD WINAPI path_worker(void *opaque) {
    worker_args *args = (worker_args *)opaque;
    char *host = (char *)malloc(32768); WCHAR *wide = (WCHAR *)malloc(32768 * sizeof(WCHAR));
    if (!host || !wide) { free(host); free(wide); return 1; }
    for (int i = 0; i < 16; ++i) {
        char guest[96];
        _snprintf(guest, sizeof guest, "C:\\Data\\worker-%d-%d.dat", args->id, i);
        if (hle_host_path_for_write(guest, host, 32768, 0) < 0 ||
            !MultiByteToWideChar(CP_UTF8, 0, host, -1, wide, 32768)) { args->failures++; continue; }
        HANDLE h = CreateFileW(wide, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) { args->failures++; continue; }
        char value[32]; _snprintf(value, sizeof value, "worker=%d iteration=%d", args->id, i);
        DWORD wrote = 0; if (!WriteFile(h, value, (DWORD)strlen(value), &wrote, NULL) || wrote != strlen(value)) args->failures++;
        CloseHandle(h); hle_path_changed();
        if (!hle_host_path(guest, host, 32768) || !hle_path_delete(guest, 0)) args->failures++;
    }
    free(host); free(wide);
    return (DWORD)args->failures;
}

int main(void) {
    WCHAR temp[MAX_PATH], original_cwd[MAX_PATH], root[MAX_PATH], base[MAX_PATH], overlay[MAX_PATH], other[MAX_PATH], outside[MAX_PATH];
    CHECK(GetCurrentDirectoryW(MAX_PATH, original_cwd) != 0);
    CHECK(GetTempPathW(MAX_PATH, temp) != 0);
    CHECK(GetTempFileNameW(temp, L"gpf", 0, root) != 0);
    CHECK(DeleteFileW(root)); CHECK(CreateDirectoryW(root, NULL));
    join(base, MAX_PATH, root, L"gáme data");
    join(overlay, MAX_PATH, root, L"private save");
    join(other, MAX_PATH, root, L"other drive");
    join(outside, MAX_PATH, root, L"outside.txt");
    CHECK(CreateDirectoryW(base, NULL)); CHECK(CreateDirectoryW(overlay, NULL));
    CHECK(CreateDirectoryW(other, NULL)); CHECK(write_file(outside, "outside"));

    WCHAR p[MAX_PATH];
    join(p, MAX_PATH, base, L"MiXeD.txt"); CHECK(write_file(p, "original"));
    BYTE original_hash[32] = {0}, final_hash[32] = {0}; CHECK(sha256_file(p, original_hash));
    HANDLE original_handle = CreateFileW(p, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                         NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    BY_HANDLE_FILE_INFORMATION original_info; memset(&original_info, 0, sizeof original_info);
    CHECK(original_handle != INVALID_HANDLE_VALUE && GetFileInformationByHandle(original_handle, &original_info));
    if (original_handle != INVALID_HANDLE_VALUE) CloseHandle(original_handle);
    join(p, MAX_PATH, base, L"Étage.bin"); CHECK(write_file(p, "unicode"));
    join(p, MAX_PATH, base, L"clamped.txt"); CHECK(write_file(p, "clamped"));
    WCHAR base_sub[MAX_PATH], overlay_sub[MAX_PATH];
    join(base_sub, MAX_PATH, base, L"Data"); CHECK(CreateDirectoryW(base_sub, NULL));
    join(p, MAX_PATH, base_sub, L"base.dat"); CHECK(write_file(p, "base"));
    join(overlay_sub, MAX_PATH, overlay, L"Data"); CHECK(CreateDirectoryW(overlay_sub, NULL));
    join(p, MAX_PATH, overlay_sub, L"overlay.dat"); CHECK(write_file(p, "overlay"));

    char base8[32768], overlay8[32768], other8[32768];
    CHECK(WideCharToMultiByte(CP_UTF8, 0, base, -1, base8, sizeof base8, NULL, NULL) > 0);
    CHECK(WideCharToMultiByte(CP_UTF8, 0, overlay, -1, overlay8, sizeof overlay8, NULL, NULL) > 0);
    CHECK(WideCharToMultiByte(CP_UTF8, 0, other, -1, other8, sizeof other8, NULL, NULL) > 0);
    hle_set_drive('C', base8); hle_set_drive('D', other8); hle_set_overlay(base8, overlay8);

    join(p, MAX_PATH, base, L"MiXeD.txt"); CHECK(expect_guest("c:/mixed.TXT", p));
    join(p, MAX_PATH, base, L"Étage.bin"); CHECK(expect_guest("C:\\" "\xC9" "TAGE.BIN", p));
    CHECK(expect_guest("D:\\", other));
    CHECK(!hle_host_path("Q:\\missing", base8, sizeof base8));
    CHECK(SetCurrentDirectoryW(other));
    join(p, MAX_PATH, base, L"MiXeD.txt"); CHECK(expect_guest("MiXeD.txt", p));
    CHECK(!hle_host_path("", base8, sizeof base8));
    CHECK(!hle_host_path("\\\\server\\share\\file", base8, sizeof base8));

    char **names = NULL; size_t count = 0;
    CHECK(hle_path_list("C:\\Data", &names, &count));
    int saw_base = 0, saw_overlay = 0;
    for (size_t i = 0; i < count; ++i) {
        if (!_stricmp(names[i], "base.dat")) saw_base = 1;
        if (!_stricmp(names[i], "overlay.dat")) saw_overlay = 1;
    }
    CHECK(saw_base && saw_overlay); hle_path_list_free(names, count);

    char host[32768], bytes[64];
    CHECK(hle_host_path_for_write("C:\\MiXeD.txt", host, sizeof host, 1) == 1);
    WCHAR wpath[32768]; CHECK(MultiByteToWideChar(CP_UTF8, 0, host, -1, wpath, 32768) > 0);
    CHECK(read_file(wpath, bytes, sizeof bytes) && !strcmp(bytes, "original"));
    CHECK(write_file(wpath, "modified"));
    join(p, MAX_PATH, base, L"MiXeD.txt");
    CHECK(read_file(p, bytes, sizeof bytes) && !strcmp(bytes, "original"));
    CHECK(hle_host_path("C:\\mixed.txt", host, sizeof host));
    CHECK(MultiByteToWideChar(CP_UTF8, 0, host, -1, wpath, 32768) > 0);
    CHECK(read_file(wpath, bytes, sizeof bytes) && !strcmp(bytes, "modified"));

    CHECK(hle_path_delete("C:\\MiXeD.txt", 0));
    CHECK(!hle_host_path("C:\\MiXeD.txt", host, sizeof host));
    CHECK(hle_host_path_for_write("C:\\MiXeD.txt", host, sizeof host, 0) == 0);
    CHECK(write_file(wpath, "recreated"));
    CHECK(hle_host_path("C:\\MiXeD.txt", host, sizeof host));

    CHECK(hle_path_set_readonly("C:\\MiXeD.txt", 1));
    CHECK(hle_path_set_readonly("C:\\MiXeD.txt", 0));
    CHECK(hle_path_move("C:\\MiXeD.txt", "C:\\Moved.txt"));
    CHECK(!hle_host_path("C:\\MiXeD.txt", host, sizeof host));
    CHECK(hle_host_path("C:\\Moved.txt", host, sizeof host));
    CHECK(!hle_path_move("C:\\Moved.txt", "C:\\Moved.txt"));
    CHECK(hle_host_path_for_write("C:\\locked.dat", host, sizeof host, 0) == 0);
    CHECK(MultiByteToWideChar(CP_UTF8, 0, host, -1, wpath, 32768) > 0);
    CHECK(write_file(wpath, "locked"));
    HANDLE locked = CreateFileW(wpath, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(locked != INVALID_HANDLE_VALUE);
    CHECK(hle_host_path("C:\\locked.dat", host, sizeof host));
    HANDLE blocked = CreateFileW(wpath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(blocked == INVALID_HANDLE_VALUE);
    if (blocked != INVALID_HANDLE_VALUE) CloseHandle(blocked);
    if (locked != INVALID_HANDLE_VALUE) CloseHandle(locked);
    CHECK(hle_host_path("C:\\locked.dat", host, sizeof host));
    join(p, MAX_PATH, base, L"clamped.txt"); CHECK(SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL | FILE_ATTRIBUTE_READONLY));
    errno = 0;
    CHECK(!hle_path_delete("C:\\clamped.txt", 0));
    CHECK(errno == EACCES);
    CHECK(SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL));
    WCHAR empty_dir[MAX_PATH]; join(empty_dir, MAX_PATH, base, L"Empty"); CHECK(CreateDirectoryW(empty_dir, NULL));
    CHECK(hle_path_move("C:\\Empty", "C:\\EmptyMoved"));
    CHECK(hle_host_path("C:\\EmptyMoved", host, sizeof host));
    CHECK(!hle_host_path("C:\\Empty", host, sizeof host));

    WCHAR hard_source[MAX_PATH], hard_link[MAX_PATH];
    join(hard_source, MAX_PATH, overlay, L"Data\\overlay.dat");
    join(hard_link, MAX_PATH, overlay, L"linked.dat");
    CHECK(CreateHardLinkW(hard_link, hard_source, NULL));
    CHECK(!hle_host_path("C:\\linked.dat", host, sizeof host));

    WCHAR outside_dir[MAX_PATH], outside_file[MAX_PATH], linkpath[MAX_PATH];
    join(outside_dir, MAX_PATH, root, L"outside-dir");
    join(outside_file, MAX_PATH, outside_dir, L"secret.txt");
    join(linkpath, MAX_PATH, base, L"escape");
    CHECK(CreateDirectoryW(outside_dir, NULL)); CHECK(write_file(outside_file, "secret"));
    CHECK(CreateDirectoryW(linkpath, NULL));
    if (make_junction(linkpath, outside_dir)) {
        CHECK(!hle_host_path("C:\\escape\\secret.txt", host, sizeof host));
    } else {
        fprintf(stderr, "SKIP reparse junction fixture: creation unavailable (winerr=%lu)\n", GetLastError());
    }

    WCHAR race_path[MAX_PATH]; join(race_path, MAX_PATH, base, L"race-dir"); CHECK(CreateDirectoryW(race_path, NULL));
    CHECK(hle_host_path("C:\\race-dir", host, sizeof host));
    WCHAR stale_path[32768]; CHECK(MultiByteToWideChar(CP_UTF8, 0, host, -1, stale_path, 32768) > 0);
    CHECK(RemoveDirectoryW(race_path)); CHECK(CreateDirectoryW(race_path, NULL));
    if (make_junction(race_path, outside_dir)) {
        HANDLE stale = CreateFileW(stale_path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        HANDLE target = CreateFileW(outside_dir, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        BY_HANDLE_FILE_INFORMATION stale_info, target_info;
        int escaped = stale != INVALID_HANDLE_VALUE && target != INVALID_HANDLE_VALUE &&
                      GetFileInformationByHandle(stale, &stale_info) && GetFileInformationByHandle(target, &target_info) &&
                      stale_info.dwVolumeSerialNumber == target_info.dwVolumeSerialNumber &&
                      stale_info.nFileIndexHigh == target_info.nFileIndexHigh && stale_info.nFileIndexLow == target_info.nFileIndexLow;
        CHECK(escaped);
        if (escaped) fprintf(stderr, "EXPECTED LIMITATION REPRODUCED: a previously returned path follows a junction installed before its caller opens it.\n");
        if (stale != INVALID_HANDLE_VALUE) CloseHandle(stale);
        if (target != INVALID_HANDLE_VALUE) CloseHandle(target);
    } else fprintf(stderr, "SKIP stale-path race fixture: junction creation unavailable (winerr=%lu)\n", GetLastError());

    worker_args args[4] = {{0,0},{1,0},{2,0},{3,0}}; HANDLE workers[4] = {0};
    for (int i = 0; i < 4; ++i) { workers[i] = CreateThread(NULL, 0, path_worker, &args[i], 0, NULL); CHECK(workers[i] != NULL); }
    for (int i = 0; i < 12; ++i) {
        names = NULL; count = 0; CHECK(hle_path_list("C:\\Data", &names, &count)); hle_path_list_free(names, count);
    }
    CHECK(WaitForMultipleObjects(4, workers, TRUE, 30000) == WAIT_OBJECT_0);
    for (int i = 0; i < 4; ++i) { CHECK(args[i].failures == 0); if (workers[i]) CloseHandle(workers[i]); }

    WCHAR longdir[32768]; _snwprintf(longdir, 32768, L"\\\\?\\%s", base); longdir[32767] = 0;
    for (int i = 0; i < 7; ++i) {
        WCHAR component[220]; for (int j = 0; j < 200; ++j) component[j] = L'a' + (i % 2); component[200] = 0;
        size_t used = wcslen(longdir); longdir[used++] = L'\\'; wcscpy(longdir + used, component);
        CHECK(CreateDirectoryW(longdir, NULL));
    }
    size_t long_used = wcslen(longdir); longdir[long_used++] = L'\\'; wcscpy(longdir + long_used, L"long.txt");
    CHECK(write_file(longdir, "long"));
    char long_guest[2048] = "C:";
    for (int i = 0; i < 7; ++i) { size_t n = strlen(long_guest); long_guest[n++] = '\\'; memset(long_guest + n, i % 2 ? 'b' : 'a', 200); long_guest[n + 200] = 0; }
    strcat(long_guest, "\\long.txt");
    int long_ok = hle_host_path(long_guest, host, sizeof host);
    CHECK(long_ok);
    CHECK(strlen(host) > MAX_PATH);

    char tiny[2] = "x";
    CHECK(!hle_host_path("C:\\Moved.txt", tiny, sizeof tiny)); CHECK(tiny[0] == 0);
    CHECK(!hle_host_path("C:\\..\\..\\outside.txt", host, sizeof host));
    join(p, MAX_PATH, base, L"clamped.txt"); CHECK(expect_guest("C:\\..\\clamped.txt", p));
    CHECK(hle_host_path_for_write("C:\\missing-parent\\new.dat", host, sizeof host, 0) == -1);
    CHECK(!hle_host_path("C:\\.hle-overlay\\deleted\\clamped.txt\\.deleted", host, sizeof host));

    join(p, MAX_PATH, base, L"MiXeD.txt"); CHECK(read_file(p, bytes, sizeof bytes));
    CHECK(!strcmp(bytes, "original"));
    original_handle = CreateFileW(p, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                  NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    BY_HANDLE_FILE_INFORMATION final_info; memset(&final_info, 0, sizeof final_info);
    CHECK(original_handle != INVALID_HANDLE_VALUE && GetFileInformationByHandle(original_handle, &final_info));
    if (original_handle != INVALID_HANDLE_VALUE) CloseHandle(original_handle);
    CHECK(sha256_file(p, final_hash) && !memcmp(original_hash, final_hash, sizeof original_hash));
    CHECK(original_info.dwVolumeSerialNumber == final_info.dwVolumeSerialNumber &&
          original_info.nFileIndexHigh == final_info.nFileIndexHigh && original_info.nFileIndexLow == final_info.nFileIndexLow &&
          original_info.nFileSizeHigh == final_info.nFileSizeHigh && original_info.nFileSizeLow == final_info.nFileSizeLow &&
          original_info.ftLastWriteTime.dwHighDateTime == final_info.ftLastWriteTime.dwHighDateTime &&
          original_info.ftLastWriteTime.dwLowDateTime == final_info.ftLastWriteTime.dwLowDateTime &&
          original_info.dwFileAttributes == final_info.dwFileAttributes);
    CHECK(SetCurrentDirectoryW(original_cwd));
    hle_set_overlay(NULL, NULL); hle_set_drive('C', NULL); hle_set_drive('D', NULL);
    WCHAR extended_root[32768]; _snwprintf(extended_root, 32768, L"\\\\?\\%s", root); extended_root[32767] = 0;
    CHECK(remove_tree(extended_root));
    fprintf(stdout, "Windows path-layer checks: %s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
