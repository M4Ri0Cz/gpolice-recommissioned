#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "win32hle.h"
const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0, NULL}};
const uint32_t recomp_dispatch_count = 0;
static int failures;
static void check(const char *what, int ok) {
    if (!ok) { fprintf(stderr, "FAIL %s (guest error %u)\n", what, hle_get_last_error()); ++failures; }
}
static uint32_t bytes(const void *p, size_t n) {
    void *out = hle_alloc((uint32_t)n); check("guest allocation", out != NULL);
    if (!out) exit(2); memcpy(out, p, n); return hle_va(out);
}
static uint32_t astring(const char *p) { return bytes(p, strlen(p) + 1); }
static uint32_t wstring(const WCHAR *p) { return bytes(p, (wcslen(p) + 1) * 2); }
static uint32_t invoke(const char *name, int count, const uint32_t *args) {
    uint32_t va = hle_resolve(name); check("registered import", va != 0);
    if (!va) return 0;
    mach_enter(); uint32_t esp = g_esp, ebx = g_ebx, esi = g_esi, edi = g_edi, ebp = g_ebp;
    for (int i = count - 1; i >= 0; --i) PUSH32(g_esp, args[i]);
    PUSH32(g_esp, RECOMP_RETADDR);
    recomp_func_t f = recomp_lookup_import(va); check("real import dispatch", f != NULL);
    if (f) f();
    uint32_t result = g_eax;
    check("stdcall callee pops exactly return and arguments", g_esp == esp);
    check("nonvolatile guest registers preserved", g_ebx == ebx && g_esi == esi && g_edi == edi && g_ebp == ebp);
    g_esp = esp; mach_leave(); return result;
}
static uint32_t set(int wide, uint32_t name, uint32_t value) {
    uint32_t args[] = {name, value}; return invoke(wide ? "SetEnvironmentVariableW" : "SetEnvironmentVariableA", 2, args);
}
static uint32_t get(int wide, uint32_t name, uint32_t out, uint32_t size) {
    uint32_t args[] = {name, out, size}; return invoke(wide ? "GetEnvironmentVariableW" : "GetEnvironmentVariableA", 3, args);
}
int main(void) {
    hle_mem_init(); win32hle_register(win32hle_kernel32); win32hle_register(win32hle_kernel32_crt);
    uint32_t n = wstring(L"Gp_Env_\x00c1"), lower = wstring(L"gP_eNV_\x00e1"), output = hle_va(hle_alloc(131072));
    const WCHAR value[] = L"caf\x00e9 \x20ac \xd83d\xde80 \x6f22";
    hle_set_last_error(0x3456);
    check("W creates Unicode value", set(1, n, wstring(value)) == 1 && hle_get_last_error() == 0x3456);
    check("W required size counts UTF16 units including nul", get(1, lower, 0, 0) == sizeof(value) / 2);
    WCHAR actual[80]; memset(actual, 0xcc, sizeof actual);
    check("case insensitive Unicode lookup", get(1, lower, output, 80) == wcslen(value));
    check("W roundtrip supplementary and BMP", hle_vm_read(output, actual, sizeof value) && !memcmp(actual, value, sizeof value));
    uint32_t an = astring("CP1252"), wn = wstring(L"cp1252");
    check("A sets CP1252", set(0, an, astring("caf\xe9 \x80")));
    check("W reads A", get(1, wn, output, 80) == 6 && hle_vm_read(output, actual, 14) && !wcscmp(actual, L"caf\x00e9 \x20ac"));
    check("W overwrites A entry", set(1, wn, wstring(L"\x00e9\x20ac")));
    char narrow[16];
    check("A reads W through same CP1252 store", get(0, an, output, 16) == 2 && hle_vm_read(output, narrow, 3) && !memcmp(narrow, "\xe9\x80", 3));
    check("empty value is stored", set(1, wn, wstring(L"")));
    hle_set_last_error(999);
    check("empty is found and nul written", get(0, an, output, 16) == 0 && hle_get_last_error() == 0 && hle_vm_read(output, narrow, 1) && narrow[0] == 0);
    check("NULL deletes instead of setting empty", set(1, wn, 0));
    check("deleted variable not found", get(0, an, output, 16) == 0 && hle_get_last_error() == ERROR_ENVVAR_NOT_FOUND);
    check("delete absent variable succeeds", set(0, an, 0));
    check("invalid name pointer", !set(1, 0x50000000, wstring(L"x")) && hle_get_last_error() == ERROR_NOACCESS);
    check("NULL name", !set(1, 0, 0) && hle_get_last_error() == ERROR_INVALID_PARAMETER);
    check("empty name", !set(1, wstring(L""), 0) && hle_get_last_error() == ERROR_INVALID_PARAMETER);
    check("equals in name", !set(1, wstring(L"a=b"), 0) && hle_get_last_error() == ERROR_INVALID_PARAMETER);
    check("invalid value pointer", !set(1, n, 0xfffffffdu) && hle_get_last_error() == ERROR_NOACCESS);
    check("bad write pointer", !get(1, n, 0x50000000, 80) && hle_get_last_error() == ERROR_NOACCESS);
    check("invalid A value pointer", !set(0, an, 0x50000000) && hle_get_last_error() == ERROR_NOACCESS);
    check("invalid A name pointer", !get(0, 0xfffffffdu, output, 16) && hle_get_last_error() == ERROR_NOACCESS);
    uint32_t edge = 0x04000000u;
    check("boundary fixture reserved", hle_vm_reserve(edge, 8192) == edge);
    WCHAR unterminated = L'x'; check("boundary string initialized", hle_vm_write(edge + 4094, &unterminated, 2));
    uint32_t old_protection;
    check("explicit inaccessible guard page", hle_vm_protect(edge + 4096, 4096, PAGE_NOACCESS, &old_protection));
    check("unterminated W at inaccessible boundary", !set(1, edge + 4094, 0) && hle_get_last_error() == ERROR_NOACCESS);
    check("read-only output fixture", hle_vm_protect(edge, 4096, PAGE_READONLY, &old_protection));
    check("read-only guest output refused", !get(1, n, edge, 80) && hle_get_last_error() == ERROR_NOACCESS);
    check("boundary fixture released", hle_vm_release_checked(edge, 8192));
    const WCHAR broken[] = {0xd800, 0};
    check("unpaired surrogate rejected", !set(1, n, bytes(broken, sizeof broken)) && hle_get_last_error() == ERROR_NO_UNICODE_TRANSLATION);
    check("failed updates preserve original value", get(1, n, output, 80) == wcslen(value) && hle_vm_read(output, actual, sizeof value) && !memcmp(actual, value, sizeof value));
    WCHAR *long_value = calloc(32769, 2);
    for (int i = 0; i < 32767; ++i) long_value[i] = L'z';
    check("value beyond old 4KiB block and at 32767 limit", set(1, wn, wstring(long_value)) && get(1, wn, 0, 0) == 32768 && get(1, wn, output, 65536) == 32767);
    long_value[32767] = L'z';
    check("overlong value rejected without deleting old value", !set(1, wn, wstring(long_value)) && hle_get_last_error() == ERROR_INVALID_PARAMETER && get(1, wn, 0, 0) == 32768);
    free(long_value);
    WCHAR host_name[80], host_value[80]; swprintf(host_name, 80, L"GP_PRIVATE_ENV_%lu", GetCurrentProcessId());
    check("owned host sentinel set", SetEnvironmentVariableW(host_name, L"host-only"));
    uint32_t hn = wstring(host_name);
    check("host variable is not inherited by guest", get(1, hn, output, 80) == 0 && hle_get_last_error() == ERROR_ENVVAR_NOT_FOUND);
    check("guest variable does not mutate host", set(1, hn, wstring(L"guest-only")) && GetEnvironmentVariableW(host_name, host_value, 80) == 9 && !wcscmp(host_value, L"host-only"));
    check("guest removal does not remove host sentinel", set(1, hn, 0) && GetEnvironmentVariableW(host_name, host_value, 80) == 9);
    SetEnvironmentVariableW(host_name, NULL);
    uint32_t snapshot = invoke("GetEnvironmentStringsW", 0, NULL);
    check("Unicode environment snapshot is guest memory", snapshot && hle_vm_read(snapshot, actual, 2));
    const WCHAR initial_path[] = L"PATH=C:\\WINDOWS\\SYSTEM32;C:\\WINDOWS";
    check("snapshot uses filtered guest environment", hle_vm_read(snapshot, actual, sizeof initial_path) && !memcmp(actual, initial_path, sizeof initial_path));
    uint32_t ansi_snapshot = invoke("GetEnvironmentStringsA", 0, NULL);
    char path_copy[80];
    check("A snapshot reads same canonical environment", ansi_snapshot && hle_vm_read(ansi_snapshot, path_copy, sizeof "PATH=C:\\WINDOWS\\SYSTEM32;C:\\WINDOWS") && !strcmp(path_copy, "PATH=C:\\WINDOWS\\SYSTEM32;C:\\WINDOWS"));
    check("snapshot remains stable after PATH overwrite", set(0, astring("PATH"), astring("private-new")) &&
        hle_vm_read(snapshot, actual, sizeof initial_path) && !memcmp(actual, initial_path, sizeof initial_path));
    uint32_t ansi_free_args[] = {ansi_snapshot};
    check("A snapshot free", invoke("FreeEnvironmentStringsA", 1, ansi_free_args));
    uint32_t free_args[] = {snapshot};
    check("matching snapshot free succeeds", invoke("FreeEnvironmentStringsW", 1, free_args));
    check("double snapshot free rejected", !invoke("FreeEnvironmentStringsW", 1, free_args));
    puts(failures ? "guest environment FAILED" : "guest environment: ABI, A/W, Unicode, empty/NULL, bounds and host isolation passed");
    return failures ? 1 : 0;
}
