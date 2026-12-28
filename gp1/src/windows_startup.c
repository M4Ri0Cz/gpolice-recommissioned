#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "windows_startup.h"
#include <windows.h>
#include <psapi.h>
#include <errno.h>
#include <io.h>
#include <stdint.h>
#include <stdlib.h>
#include <wchar.h>

static wchar_t *utf8_to_wide(const char *text) {
    if (!text) { errno = EINVAL; return NULL; }
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0);
    if (!count) { errno = EINVAL; return NULL; }
    wchar_t *wide = malloc((size_t)count * sizeof *wide);
    if (!wide) { errno = ENOMEM; return NULL; }
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, wide, count)) {
        free(wide); errno = EINVAL; return NULL;
    }
    return wide;
}

static char *wide_to_utf8(const wchar_t *wide) {
    int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, NULL, 0, NULL, NULL);
    if (!count) { errno = EINVAL; return NULL; }
    char *text = malloc((size_t)count);
    if (!text) { errno = ENOMEM; return NULL; }
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1, text, count, NULL, NULL)) {
        free(text); errno = EINVAL; return NULL;
    }
    return text;
}

void gp_windows_free_arguments(int argc,char **argv) {
    if(!argv)return;
    for(int i=0;i<argc;i++)free(argv[i]);
    free(argv);
}
char **gp_windows_utf8_arguments(int argc,wchar_t *const *argv) {
    if(argc<1||argc>32768||!argv){errno=EINVAL;return NULL;}
    char **result=calloc((size_t)argc+1,sizeof *result);
    if(!result){errno=ENOMEM;return NULL;}
    for(int i=0;i<argc;i++){
        if(!argv[i]||!(result[i]=wide_to_utf8(argv[i]))){
            gp_windows_free_arguments(argc,result);errno=EINVAL;return NULL;
        }
    }
    return result;
}

/* Build an extended-length absolute path before opening. GetFullPathNameW is
 * only lexical normalization; the subsequent handle query supplies the
 * canonical final target and rejects a missing object. */
static wchar_t *absolute_wide(const wchar_t *input) {
    DWORD capacity = GetFullPathNameW(input, 0, NULL, NULL);
    if (!capacity) { errno = EINVAL; return NULL; }
    wchar_t *full = malloc(((size_t)capacity + 1) * sizeof *full);
    if (!full) { errno = ENOMEM; return NULL; }
    DWORD count = GetFullPathNameW(input, capacity + 1, full, NULL);
    if (!count || count > capacity) { free(full); errno = EINVAL; return NULL; }
    if (wcslen(full) >= MAX_PATH && wcsncmp(full, L"\\\\?\\", 4)) {
        size_t n = wcslen(full);
        wchar_t *extended = malloc((n + 7) * sizeof *extended);
        if (!extended) { free(full); errno = ENOMEM; return NULL; }
        if (n >= 2 && full[0] == L'\\' && full[1] == L'\\') {
            wcscpy(extended, L"\\\\?\\UNC\\"); wcscat(extended, full + 2);
        } else {
            wcscpy(extended, L"\\\\?\\"); wcscat(extended, full);
        }
        free(full); full = extended;
    }
    return full;
}

char *gp_windows_absolute_path(const char *utf8_path) {
    wchar_t *input = utf8_to_wide(utf8_path);
    if (!input) return NULL;
    wchar_t *absolute = absolute_wide(input); free(input);
    if (!absolute) return NULL;
    char *result = wide_to_utf8(absolute); free(absolute); return result;
}

char *gp_windows_resolve_existing_path(const char *utf8_path) {
    wchar_t *input = utf8_to_wide(utf8_path);
    if (!input) return NULL;
    wchar_t *absolute = absolute_wide(input); free(input);
    if (!absolute) return NULL;
    HANDLE handle = CreateFileW(absolute, FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS, NULL);
    free(absolute);
    if (handle == INVALID_HANDLE_VALUE) { DWORD error = GetLastError(); errno = error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? ENOENT : EACCES; return NULL; }
    DWORD needed = GetFinalPathNameByHandleW(handle, NULL, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (!needed) { CloseHandle(handle); errno = EIO; return NULL; }
    wchar_t *final = malloc(((size_t)needed + 1) * sizeof *final);
    if (!final) { CloseHandle(handle); errno = ENOMEM; return NULL; }
    DWORD count = GetFinalPathNameByHandleW(handle, final, needed + 1, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    CloseHandle(handle);
    if (!count || count > needed) { free(final); errno = EIO; return NULL; }
    char *result = wide_to_utf8(final); free(final); return result;
}

char *gp_windows_executable_path(void) {
    DWORD capacity = 260;
    wchar_t *wide = NULL;
    for (;;) {
        wchar_t *next = realloc(wide, (size_t)capacity * sizeof *wide);
        if (!next) { free(wide); errno = ENOMEM; return NULL; }
        wide = next;
        DWORD count = GetModuleFileNameW(NULL, wide, capacity);
        if (!count) { free(wide); errno = EIO; return NULL; }
        if (count < capacity) break;
        if (capacity > 32768) { free(wide); errno = ENAMETOOLONG; return NULL; }
        capacity *= 2;
    }
    char *reported = wide_to_utf8(wide); free(wide);
    if (!reported) return NULL;
    char *canonical = gp_windows_resolve_existing_path(reported);
    free(reported);
    if (!canonical) return NULL;
    /* Return a normal absolute spelling so callers can join `..` before the
     * extended prefix is reintroduced by absolute_wide for long paths. */
    const char *tail = canonical;
    size_t prefix = 0;
    if (!strncmp(canonical, "\\\\?\\UNC\\", 8)) { tail = canonical + 8; prefix = 2; }
    else if (!strncmp(canonical, "\\\\?\\", 4)) tail = canonical + 4;
    char *result = malloc(strlen(tail) + prefix + 1);
    if (!result) { free(canonical); errno = ENOMEM; return NULL; }
    if (prefix) { result[0]='\\'; result[1]='\\'; strcpy(result+2,tail); }
    else strcpy(result,tail);
    free(canonical);
    return result;
}

int gp_windows_flush_file(FILE *file) {
    if (!file) { errno = EINVAL; return -1; }
    int fd = _fileno(file);
    if (fd < 0) return -1;
    intptr_t native = _get_osfhandle(fd);
    if (native == -1) return -1;
    if (!FlushFileBuffers((HANDLE)native)) {
        DWORD error = GetLastError();
        errno = error == ERROR_ACCESS_DENIED ? EACCES : EIO;
        return -1;
    }
    return 0;
}

int gp_windows_chdir(const char *utf8_path) {
    wchar_t *wide = utf8_to_wide(utf8_path);
    if (!wide) return -1;
    int result = SetCurrentDirectoryW(wide) ? 0 : -1;
    if (result) { DWORD error = GetLastError(); errno = error == ERROR_PATH_NOT_FOUND || error == ERROR_FILE_NOT_FOUND ? ENOENT : EACCES; }
    free(wide);
    return result;
}

int gp_windows_process_memory(HANDLE process, SIZE_T *working_set, SIZE_T *private_commit, DWORD *page_bytes) {
    if (!process || !working_set || !private_commit || !page_bytes) { errno = EINVAL; return -1; }
    PROCESS_MEMORY_COUNTERS_EX counters;
    counters.cb = sizeof counters;
    if (!GetProcessMemoryInfo(process, (PROCESS_MEMORY_COUNTERS *)&counters, sizeof counters)) {
        errno = EIO; return -1;
    }
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    if (!info.dwPageSize) { errno = EIO; return -1; }
    *working_set = counters.WorkingSetSize;
    *private_commit = counters.PrivateUsage;
    *page_bytes = info.dwPageSize;
    return 0;
}
#endif
