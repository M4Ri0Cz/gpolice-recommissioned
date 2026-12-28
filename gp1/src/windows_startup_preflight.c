#include "host_path_io.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32hle.h"
#include "windows_startup_preflight.h"

static volatile LONG active_stage;
static int probe_requested;
static int execute_requested;
static int stage_from_text(const char *text) {
    if (!text) return GP_WINDOWS_PREFLIGHT_NONE;
    if (!strcmp(text, "H1")) return GP_WINDOWS_PREFLIGHT_H1;
    if (!strcmp(text, "H2")) return GP_WINDOWS_PREFLIGHT_H2;
    if (!strcmp(text, "H3")) return GP_WINDOWS_PREFLIGHT_H3;
    return -1;
}

static const char *stage_name(int stage) {
    switch (stage) {
    case GP_WINDOWS_PREFLIGHT_H1: return "H1";
    case GP_WINDOWS_PREFLIGHT_H2: return "H2";
    case GP_WINDOWS_PREFLIGHT_H3: return "H3";
    default: return "NONE";
    }
}

int gp_windows_startup_preflight_begin(int argc, char **argv) {
    const char *selector = getenv("GP_NATIVE_STARTUP_PREFLIGHT");
    const char *probe = getenv("GP_NATIVE_STARTUP_PREFLIGHT_PROBE");
    const char *execute = getenv("GP_NATIVE_STARTUP_PREFLIGHT_EXECUTE");
    const char *headless = getenv("GP_HEADLESS");
    if (!selector || !*selector) {
        if (probe || execute || getenv("GP_NATIVE_STARTUP_PREFLIGHT_SNAPSHOT_SHA256")) {
            fprintf(stderr, "[phase1g4b] INVALID_SELECTOR preflight companion variable without stage selector\n");
            return -1;
        }
        return GP_WINDOWS_PREFLIGHT_NONE;
    }
    int stage = stage_from_text(selector);
    if (stage < 0) {
        fprintf(stderr, "[phase1g4b] INVALID_SELECTOR value=%s\n", selector);
        return -1;
    }
    execute_requested = execute && !strcmp(execute, "1");
    if (execute && (!execute_requested || stage != GP_WINDOWS_PREFLIGHT_H3 || probe)) {
        fprintf(stderr, "[phase1g5] INVALID_SELECTOR execution is permitted only as value 1 in H3 without the guard probe\n");
        return -1;
    }
    if (argc != 5 || !argv || !argv[4] || !*argv[4] ||
        (execute_requested ? (headless && !strcmp(headless, "1")) : (!headless || strcmp(headless, "1")))) {
        fprintf(stderr, "[phase1g4b] INVALID_SELECTOR stage=%s requires snapshot, asset-root, private-save, explicit-config and %s mode\n",
                stage_name(stage), execute_requested ? "visible" : "GP_HEADLESS=1");
        return -1;
    }
    if (probe && (strcmp(probe, "1") || stage != GP_WINDOWS_PREFLIGHT_H3)) {
        fprintf(stderr, "[phase1g4b] INVALID_SELECTOR probe is permitted only as value 1 in H3\n");
        return -1;
    }
    if (stage >= GP_WINDOWS_PREFLIGHT_H2) {
        const char *hash = getenv("GP_NATIVE_STARTUP_PREFLIGHT_SNAPSHOT_SHA256");
        if (!hash || strlen(hash) != 64) {
            fprintf(stderr, "[phase1g4b] INVALID_SELECTOR H2/H3 requires a 64-character expected snapshot SHA-256\n");
            return -1;
        }
        for (unsigned i = 0; i < 64; ++i) {
            char c = hash[i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
                fprintf(stderr, "[phase1g4b] INVALID_SELECTOR snapshot SHA-256 is not hexadecimal\n");
                return -1;
            }
        }
    }
    probe_requested = probe != NULL;
    InterlockedExchange(&active_stage, stage);
    fprintf(stderr, "[phase1g4b] PREFLIGHT_ARMED stage=%s guest_dispatch=%s headless=%d\n",
            stage_name(stage), execute_requested ? "explicitly-armed" : "blocked",
            !execute_requested);
    return stage;
}

int gp_windows_startup_preflight_stage(void) {
    return (int)InterlockedCompareExchange(&active_stage, 0, 0);
}

int gp_windows_startup_preflight_probe_requested(void) {
    return probe_requested;
}

int gp_windows_startup_preflight_execute_requested(void) {
    return execute_requested;
}

int gp_windows_startup_preflight_verify_snapshot_hash(const char *path) {
    const char *expected = getenv("GP_NATIVE_STARTUP_PREFLIGHT_SNAPSHOT_SHA256");
    if (!expected || strlen(expected) != 64) return -1;

    BCRYPT_ALG_HANDLE algorithm = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    PUCHAR object = NULL;
    FILE *file = NULL;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0);
    if (!BCRYPT_SUCCESS(status)) goto failed;
    DWORD object_size = 0, returned = 0;
    status = BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, (PUCHAR)&object_size,
                               sizeof object_size, &returned, 0);
    if (!BCRYPT_SUCCESS(status) || !object_size) goto failed;
    object = (PUCHAR)malloc(object_size);
    if (!object) goto failed;
    status = BCryptCreateHash(algorithm, &hash, object, object_size, NULL, 0, 0);
    if (!BCRYPT_SUCCESS(status)) goto failed;
    file = gp_host_fopen(path, "rb");
    if (!file) goto failed;
    UCHAR block[65536];
    size_t n;
    while ((n = fread(block, 1, sizeof block, file)) != 0) {
        status = BCryptHashData(hash, block, (ULONG)n, 0);
        if (!BCRYPT_SUCCESS(status)) goto failed;
    }
    if (ferror(file)) goto failed;
    UCHAR digest[32];
    status = BCryptFinishHash(hash, digest, sizeof digest, 0);
    if (!BCRYPT_SUCCESS(status)) goto failed;
    char actual[65];
    static const char hex[] = "0123456789abcdef";
    for (unsigned i = 0; i < sizeof digest; ++i) {
        actual[i * 2] = hex[digest[i] >> 4];
        actual[i * 2 + 1] = hex[digest[i] & 15];
    }
    actual[64] = 0;
    fclose(file);
    BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    free(object);
    if (_stricmp(actual, expected)) {
        fprintf(stderr, "[phase1g4b] S5 SNAPSHOT_HASH_MISMATCH expected=%s actual=%s\n", expected, actual);
        return 0;
    }
    fprintf(stderr, "[phase1g4b] SNAPSHOT_HASH_OK sha256=%s\n", actual);
    return 1;

failed:
    if (file) fclose(file);
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    free(object);
    fprintf(stderr, "[phase1g4b] S5 SNAPSHOT_HASH_READ_FAILURE path=%s status=0x%08lx\n",
            path ? path : "(null)", (unsigned long)status);
    return -1;
}

static int read_le(FILE *file, unsigned count, uint32_t *value) {
    uint32_t result = 0;
    for (unsigned i = 0; i < count; ++i) {
        int c = fgetc(file);
        if (c == EOF) return 0;
        result |= (uint32_t)(unsigned char)c << (i * 8);
    }
    *value = result;
    return 1;
}

int gp_windows_startup_preflight_verify_bindings(const char *path, uint32_t entry,
                                                  unsigned *handlers, unsigned *traps) {
    FILE *file = gp_host_fopen(path, "rb");
    if (!file) return 0;
    char magic[8];
    uint32_t base, size, expected_entry, resource_rva, resource_size, count;
    int valid = fread(magic, 1, sizeof magic, file) == sizeof magic && !memcmp(magic, "GPNAT001", 8) &&
        read_le(file, 4, &base) && read_le(file, 4, &size) && read_le(file, 4, &expected_entry) &&
        read_le(file, 4, &resource_rva) && read_le(file, 4, &resource_size) && read_le(file, 4, &count);
    if (!valid || base != 0x400000 || size != 0x445000 || expected_entry != entry ||
        entry != 0x4beb4c || resource_rva > size || resource_size > size - resource_rva || count != 144 ||
        fseek(file, (long)size, SEEK_CUR)) {
        fclose(file);
        return 0;
    }

    unsigned resolved = 0, unresolved = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t va, length;
        if (!read_le(file, 4, &va) || !read_le(file, 2, &length) ||
            va < base || va > base + size - 4 || !length || length >= 256) {
            valid = 0;
            break;
        }
        char name[256];
        if (fread(name, 1, length, file) != length || memchr(name, 0, length)) {
            valid = 0;
            break;
        }
        name[length] = 0;
        uint32_t actual = MEM32(va);
        uint32_t registered=hle_resolve(name);
        if(!registered||actual!=registered){valid=0;break;}
        ++resolved;
    }
    if (valid && fgetc(file) != EOF) valid = 0;
    fclose(file);
    if (!valid || resolved + unresolved != 144) return 0;
    if (handlers) *handlers = resolved;
    if (traps) *traps = unresolved;
    return 1;
}

void gp_windows_startup_preflight_checkpoint(const char *name, uint32_t entry,
                                              int snapshot_loaded, unsigned handlers,
                                              unsigned traps, uint32_t sdl_subsystems,
                                              int demo_directory_created) {
    fprintf(stderr,
            "[phase1g4b] CHECKPOINT stage=%s classification=S8 entry=0x%08x snapshot=%s handlers=%u traps=%u SDL_subsystems=0x%08x demo_directory=%s guest_dispatch=armed guest_execution=0\n",
            name, entry, snapshot_loaded ? "loaded-and-bound" : "not-loaded",
            handlers, traps, sdl_subsystems, demo_directory_created ? "created-private" : "not-created");
    fflush(stderr);
}

/* GNU ld --wrap redirects every external production reference through here.
 * The normal executable has no active selector and immediately calls the
 * original implementation. A diagnostic process can never enter guest code. */
uint32_t __real_hle_call_guest(uint32_t va, int nargs, const uint32_t *args);
uint32_t __wrap_hle_call_guest(uint32_t va, int nargs, const uint32_t *args) {
    int stage = gp_windows_startup_preflight_stage();
    const char *selector = getenv("GP_NATIVE_STARTUP_PREFLIGHT");
    if (stage == GP_WINDOWS_PREFLIGHT_NONE && selector && *selector) {
        int selected = stage_from_text(selector);
        stage = selected < 0 ? -1 : selected;
    }
    if (stage != GP_WINDOWS_PREFLIGHT_NONE &&
        !(stage == GP_WINDOWS_PREFLIGHT_H3 && execute_requested)) {
        uintptr_t caller = (uintptr_t)__builtin_return_address(0);
        HMODULE image = GetModuleHandleW(NULL);
        uintptr_t base = (uintptr_t)image;
        fprintf(stderr,
                "[phase1g4b] S7 GUEST_DISPATCH_BLOCKED stage=%s target_va=0x%08x caller_rva=0x%llx nargs=%d\n",
                stage < 0 ? "INVALID_SELECTOR" : stage_name(stage), va,
                (unsigned long long)(caller >= base ? caller - base : caller), nargs);
        fflush(stderr);
        exit(87);
    }
    return __real_hle_call_guest(va, nargs, args);
}
