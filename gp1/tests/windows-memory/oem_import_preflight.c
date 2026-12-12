#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <SDL2/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "windows_startup_preflight.h"
#include "config.h"
#include "config_store.h"
#include "graphics_settings.h"
#include "keyboard_config.h"
#include "input_host.h"
#include "pe_loader.h"
#include "win32hle.h"

uint32_t gp_load_snapshot(const char *path);
void gp_register_compat(void);
void gp_register_music(void);
void gp_register_input(void);
uint32_t hle_create_window(uint32_t exstyle, const char *cls, const char *title, uint32_t style,
                           int x, int y, int width, int height, uint32_t parent,
                           uint32_t menu, uint32_t instance, uint32_t param);
void gp_input_snapshot(uint8_t keys[256], unsigned *buttons, int *focused, unsigned *generation);

enum { MAX_IMPORTS = 512 };
typedef struct import_record {
    uint32_t iat_va;
    char name[256];
    uint32_t registered_va;
} import_record;

static uint32_t read_u32(FILE *file, const char *field) {
    unsigned char b[4];
    if (fread(b, 1, sizeof b, file) != sizeof b) {
        fprintf(stderr, "preflight: truncated snapshot while reading %s\n", field);
        ExitProcess(2);
    }
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static int read_snapshot_imports(const char *path, import_record records[MAX_IMPORTS], uint32_t *count_out) {
    FILE *file = fopen(path, "rb");
    if (!file) { perror(path); return 0; }
    unsigned char magic[8];
    uint32_t base, size, entry, resource_rva, resource_size, count;
    int ok = fread(magic, 1, sizeof magic, file) == sizeof magic && !memcmp(magic, "GPNAT001", 8);
    if (!ok) { fprintf(stderr, "preflight: invalid snapshot signature\n"); fclose(file); return 0; }
    base = read_u32(file, "base"); size = read_u32(file, "size"); entry = read_u32(file, "entry");
    resource_rva = read_u32(file, "resource RVA"); resource_size = read_u32(file, "resource size");
    count = read_u32(file, "import count");
    if (base != 0x400000 || size != 0x445000 || entry != 0x4beb4c ||
        resource_rva > size || resource_size > size - resource_rva || count > MAX_IMPORTS) {
        fprintf(stderr, "preflight: unexpected OEM snapshot header\n"); fclose(file); return 0;
    }
    if (fseek(file, (long)size, SEEK_CUR) != 0) {
        fprintf(stderr, "preflight: truncated guest image in snapshot\n"); fclose(file); return 0;
    }
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t va = read_u32(file, "IAT VA");
        unsigned char len_bytes[2];
        if (fread(len_bytes, 1, 2, file) != 2) { fclose(file); return 0; }
        uint16_t length = (uint16_t)(len_bytes[0] | (uint16_t)len_bytes[1] << 8);
        if (!length || length >= sizeof records[i].name || va < base || va > base + size - 4 ||
            fread(records[i].name, 1, length, file) != length) {
            fprintf(stderr, "preflight: malformed import record %u\n", i); fclose(file); return 0;
        }
        records[i].iat_va = va;
        records[i].name[length] = 0;
    }
    if (fgetc(file) != EOF) { fprintf(stderr, "preflight: trailing snapshot data\n"); fclose(file); return 0; }
    fclose(file);
    *count_out = count;
    return 1;
}

static void register_production_shims(void) {
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    gp_register_compat();
    gp_register_music();
    recomp_host_init();
    gp_register_input();
}

static uint32_t call_import(const char *name, int count, const uint32_t *args) {
    uint32_t target = hle_resolve(name);
    return target ? hle_call_guest(target, count, args) : 0;
}

typedef struct native_module_result {
    DWORD value, error;
    WCHAR output[512];
} native_module_result;

static native_module_result native_module_call(HMODULE module, DWORD size) {
    native_module_result result;
    memset(&result, 0xA5, sizeof result);
    SetLastError(ERROR_ACCESS_DENIED);
    result.value = GetModuleFileNameW(module, result.output, size);
    result.error = GetLastError();
    return result;
}

static int module_filename_contract(void) {
    static const uint32_t guest_base = 0x03000000u, guest_size = 0x10000u;
    static const uint32_t guest_buffer = guest_base + 0x1000u;
    static const char main_path[] = "C:\\G\xC3\xA1me\\\xF0\x9F\x9A\x80\\GPOLICE.EXE";
    static const char dll_path[] = "C:\\G\xC3\xA1me\\LANGUAGE.DLL";
    static const WCHAR canary = 0xA55Au;
    WCHAR expected[260], output[260];
    native_module_result native_full;
    uint32_t args[3], result, old_protection = 0;
    int expected_units;

    register_production_shims();
    uint32_t shim = hle_resolve("GetModuleFileNameW");
    if (!shim || !hle_name(shim) || strcmp(hle_name(shim), "GetModuleFileNameW")) {
        fprintf(stderr, "module filename: production resolver did not bind GetModuleFileNameW\n");
        return 2;
    }
    if (sizeof(WCHAR) != 2 || hle_vm_reserve(guest_base, guest_size) != guest_base ||
        !hle_vm_commit(guest_base, guest_size, PAGE_READWRITE)) {
        fprintf(stderr, "module filename: guest fixture memory setup failed\n");
        return 2;
    }
    if (hle_module_add(main_path, 0x00400000u, 0, 0, 1) != 0 ||
        hle_module_add(dll_path, 0x00600000u, 0, 0, 0) != 1) {
        fprintf(stderr, "module filename: synthetic guest module registration failed\n");
        return 2;
    }
    expected_units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, main_path, -1,
                                         expected, (int)(sizeof expected / sizeof expected[0]));
    if (expected_units <= 1) {
        fprintf(stderr, "module filename: expected guest path conversion failed\n");
        return 2;
    }
    --expected_units; /* code units excluding terminator */

    native_full = native_module_call(NULL, (DWORD)(sizeof native_full.output / sizeof native_full.output[0]));
    if (!native_full.value || native_full.value >= sizeof native_full.output / sizeof native_full.output[0]) {
        fprintf(stderr, "module filename: native Win32 reference call failed (%lu)\n", (unsigned long)native_full.error);
        return 2;
    }
    native_module_result native_zero = native_module_call(NULL, 0);
    native_module_result native_one = native_module_call(NULL, 1);
    native_module_result native_exact = native_module_call(NULL, native_full.value);
    native_module_result native_fit = native_module_call(NULL, native_full.value + 1u);
    native_module_result native_bad_module = native_module_call(
        (HMODULE)(uintptr_t)0x12345678u, (DWORD)(sizeof native_full.output / sizeof native_full.output[0]));
    if (native_zero.value != 0 || native_zero.error != ERROR_INSUFFICIENT_BUFFER ||
        native_one.value != 1 || native_one.error != ERROR_INSUFFICIENT_BUFFER ||
        native_exact.value != native_full.value || native_exact.error != ERROR_INSUFFICIENT_BUFFER ||
        native_fit.value != native_full.value || native_fit.error != native_full.error ||
        native_bad_module.value != 0 || native_bad_module.error != ERROR_MOD_NOT_FOUND ||
        native_full.output[native_full.value] != 0 ||
        native_one.output[1] != (WCHAR)0xA5A5u ||
        native_exact.output[native_exact.value] != (WCHAR)0xA5A5u ||
        native_fit.output[native_fit.value] != 0) {
        fprintf(stderr, "module filename: native edge-case reference did not match observed Win32 contract\n");
        return 2;
    }
    printf("NATIVE_REFERENCE\tfull=%lu\tsuccess_error=%lu\tzero=%lu/%lu\tshort=%lu/%lu\texact=%lu/%lu\tfit=%lu/%lu\tinvalid=%lu/%lu\n",
           (unsigned long)native_full.value, (unsigned long)native_full.error,
           (unsigned long)native_zero.value, (unsigned long)native_zero.error,
           (unsigned long)native_one.value, (unsigned long)native_one.error,
           (unsigned long)native_exact.value, (unsigned long)native_exact.error,
           (unsigned long)native_fit.value, (unsigned long)native_fit.error,
           (unsigned long)native_bad_module.value, (unsigned long)native_bad_module.error);

    /* NULL selects the registered OEM-style main module; WCHAR count includes
     * no terminator in the return, while the successful buffer has one. */
    memset(output, 0xA5, sizeof output);
    if (!hle_vm_write(guest_buffer, output, sizeof output)) { fprintf(stderr, "module filename: seed guest output failed\n"); return 2; }
    args[0] = 0; args[1] = guest_buffer; args[2] = (uint32_t)expected_units + 1u;
    hle_set_last_error(ERROR_ACCESS_DENIED);
    result = call_import("GetModuleFileNameW", 3, args);
    printf("HLE_MAIN\tret=%lu\terror=%lu\texpected=%d\tnative_success_error=%lu\n",
           (unsigned long)result, (unsigned long)hle_get_last_error(), expected_units,
           (unsigned long)native_full.error);
    if (result != (uint32_t)expected_units || hle_get_last_error() != native_full.error ||
        !hle_vm_read(guest_buffer, output, ((size_t)expected_units + 1u) * sizeof(WCHAR)) ||
        memcmp(output, expected, ((size_t)expected_units + 1u) * sizeof(WCHAR))) {
        fprintf(stderr, "module filename: NULL/main path, UTF-16 or success last-error mismatch\n");
        return 2;
    }

    /* A real guest module base must select that module's own path. */
    memset(output, 0, sizeof output);
    if (!hle_vm_write(guest_buffer, output, sizeof output)) return 2;
    args[0] = 0x00600000u; args[1] = guest_buffer; args[2] = 260;
    result = call_import("GetModuleFileNameW", 3, args);
    int dll_units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, dll_path, -1,
                                        expected, (int)(sizeof expected / sizeof expected[0]));
    printf("HLE_DLL\tret=%lu\terror=%lu\texpected=%d\tnative_success_error=%lu\n",
           (unsigned long)result, (unsigned long)hle_get_last_error(), dll_units - 1,
           (unsigned long)native_full.error);
    if (dll_units <= 1 || result != (uint32_t)(dll_units - 1) ||
        hle_get_last_error() != native_full.error ||
        !hle_vm_read(guest_buffer, output, (size_t)dll_units * sizeof(WCHAR)) ||
        memcmp(output, expected, (size_t)dll_units * sizeof(WCHAR))) {
        fprintf(stderr, "module filename: valid 32-bit guest module handle mismatch\n");
        return 2;
    }
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, main_path, -1,
                            expected, (int)(sizeof expected / sizeof expected[0])) != expected_units + 1)
        return 2;

    /* The native Windows API is the reference for truncation: nSize WCHARs
     * are copied, no terminator is promised, return equals nSize, and error is
     * ERROR_INSUFFICIENT_BUFFER. Check 1, exact-name, and zero capacities. */
    const uint32_t capacities[] = {1u, (uint32_t)expected_units, 0u};
    for (size_t k = 0; k < sizeof capacities / sizeof capacities[0]; ++k) {
        uint32_t capacity = capacities[k];
        memset(output, 0xA5, sizeof output);
        if (capacity < 260u) output[capacity] = canary;
        if (!hle_vm_write(guest_buffer, output, sizeof output)) return 2;
        args[0] = 0; args[1] = guest_buffer; args[2] = capacity;
        hle_set_last_error(ERROR_ACCESS_DENIED);
        result = call_import("GetModuleFileNameW", 3, args);
        printf("HLE_CAP\tcap=%lu\tret=%lu\terror=%lu\n", (unsigned long)capacity,
               (unsigned long)result, (unsigned long)hle_get_last_error());
        if (capacity == 0) {
            if (result != native_zero.value || hle_get_last_error() != native_zero.error) return 2;
            continue;
        }
        if (result != capacity || hle_get_last_error() != ERROR_INSUFFICIENT_BUFFER ||
            !hle_vm_read(guest_buffer, output, ((size_t)capacity + 1u) * sizeof(WCHAR)) ||
            memcmp(output, expected, (size_t)capacity * sizeof(WCHAR)) || output[capacity] != canary) {
            fprintf(stderr, "module filename: truncated buffer contract/guard mismatch at %lu WCHARs\n",
                    (unsigned long)capacity);
            return 2;
        }
    }

    /* The exact name length is still truncated because there is no room for
     * the NUL. One more code unit is the first successful exact-fit capacity. */
    memset(output, 0xA5, sizeof output);
    if (!hle_vm_write(guest_buffer, output, sizeof output)) return 2;
    args[0] = 0; args[1] = guest_buffer; args[2] = (uint32_t)expected_units + 1u;
    result = call_import("GetModuleFileNameW", 3, args);
    if (result != (uint32_t)expected_units || hle_get_last_error() != native_full.error) return 2;

    /* Huge nSize must not overflow an nSize*sizeof(WCHAR) calculation; only
     * the actual path plus terminator may be written. */
    memset(output, 0xA5, sizeof output);
    output[expected_units + 1] = canary;
    if (!hle_vm_write(guest_buffer, output, sizeof output)) return 2;
    args[0] = 0; args[1] = guest_buffer; args[2] = UINT32_MAX;
    result = call_import("GetModuleFileNameW", 3, args);
    if (result != (uint32_t)expected_units || hle_get_last_error() != native_full.error ||
        !hle_vm_read(guest_buffer, output, ((size_t)expected_units + 2u) * sizeof(WCHAR)) ||
        memcmp(output, expected, ((size_t)expected_units + 1u) * sizeof(WCHAR)) ||
        output[expected_units + 1] != canary) return 2;

    /* Safe failure for null/unmapped guest buffers; these are HLE errors,
     * since invoking native Win32 with such pointers would fault the process. */
    args[0] = 0; args[1] = 0; args[2] = 8;
    if (call_import("GetModuleFileNameW", 3, args) != 0 || hle_get_last_error() != ERROR_NOACCESS) return 2;
    args[2] = 0;
    if (call_import("GetModuleFileNameW", 3, args) != 0 ||
        hle_get_last_error() != native_zero.error) return 2;
    args[2] = 8;
    args[1] = 0x05000000u;
    if (call_import("GetModuleFileNameW", 3, args) != 0 || hle_get_last_error() != ERROR_NOACCESS) return 2;

    /* A declared range crossing the reservation boundary fails atomically. */
    WCHAR boundary_before = canary;
    uint32_t boundary = guest_base + guest_size - sizeof(WCHAR);
    if (!hle_vm_write(boundary, &boundary_before, sizeof boundary_before)) return 2;
    args[0] = 0; args[1] = boundary; args[2] = 2;
    if (call_import("GetModuleFileNameW", 3, args) != 0 || hle_get_last_error() != ERROR_NOACCESS ||
        !hle_vm_read(boundary, &output[0], sizeof(WCHAR)) || output[0] != boundary_before) return 2;

    /* Read-only committed guest output is rejected without changing bytes. */
    args[1] = guest_buffer; args[2] = 260;
    WCHAR readonly_before[260];
    if (!hle_vm_read(guest_buffer, readonly_before, sizeof readonly_before)) return 2;
    if (!hle_vm_protect(guest_buffer & ~0xfffu, 0x1000, PAGE_READONLY, &old_protection)) return 2;
    if (call_import("GetModuleFileNameW", 3, args) != 0 || hle_get_last_error() != ERROR_NOACCESS ||
        !hle_vm_protect(guest_buffer & ~0xfffu, 0x1000, PAGE_READWRITE, &old_protection)) return 2;
    if (!hle_vm_read(guest_buffer, output, sizeof output) ||
        memcmp(output, readonly_before, sizeof output)) return 2;

    args[0] = 0x12345678u; args[1] = guest_buffer; args[2] = 260;
    result = call_import("GetModuleFileNameW", 3, args);
    if (result != native_bad_module.value || result != 0 ||
        hle_get_last_error() != native_bad_module.error) {
        fprintf(stderr, "module filename: invalid module handle differs from native reference\n");
        return 2;
    }

    /* The module store is UTF-8. Reject malformed bytes rather than returning
     * the host image or substituting best-fit characters. */
    char invalid_path[] = {'C', ':', '\\', 'B', 'a', 'd', '\\', (char)0xFF, '.', 'e', 'x', 'e', 0};
    if (hle_module_add(invalid_path, 0x00700000u, 0, 0, 0) != 2) return 2;
    memset(output, 0xA5, sizeof output);
    output[0] = canary;
    if (!hle_vm_write(guest_buffer, output, sizeof output)) return 2;
    args[0] = 0x00700000u; args[1] = guest_buffer; args[2] = 260;
    if (call_import("GetModuleFileNameW", 3, args) != 0 ||
        hle_get_last_error() != ERROR_NO_UNICODE_TRANSLATION ||
        !hle_vm_read(guest_buffer, output, sizeof output) || output[0] != canary) return 2;

    hle_vm_release(guest_base, guest_size);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    puts("production GetModuleFileNameW guest ABI contract passed");
    return 0;
}

static int joystick_capture_contract(void) {
    register_production_shims();
    if (hle_vm_reserve(0x03000000u, 0x10000u) != 0x03000000u ||
        !hle_vm_commit(0x03000000u, 0x10000u, PAGE_READWRITE)) return 2;
    static const char class_name[] = "STATIC", title[] = "joystick-contract";
    uint32_t class_va = 0x03001000u, title_va = 0x03001100u;
    if (!hle_vm_write(class_va, class_name, sizeof class_name) || !hle_vm_write(title_va, title, sizeof title)) return 2;
    uint32_t window_args[12] = {0, class_va, title_va, 0, 0, 0, 64, 64, 0, 0, 0, 0};
    uint32_t hwnd = call_import("CreateWindowExA", 12, window_args);
    if (!hwnd || !hle_is_window(hwnd)) { fprintf(stderr, "joystick contract: synthetic window creation failed\n"); return 2; }
    uint32_t args[4] = {hwnd, 16, 10, 0};
    if (call_import("joySetCapture", 4, args) != MMSYSERR_INVALPARAM) {
        fprintf(stderr, "joystick contract: invalid ID did not return MMSYSERR_INVALPARAM\n"); return 2;
    }
    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK)) { fprintf(stderr, "joystick contract: SDL joystick subsystem failed: %s\n", SDL_GetError()); return 2; }
    if (SDL_NumJoysticks() == 0) {
        args[1] = 0; args[2] = 5; args[3] = 0;
        if (call_import("joySetCapture", 4, args) != JOYERR_UNPLUGGED) {
            fprintf(stderr, "joystick contract: absent device did not return JOYERR_UNPLUGGED\n"); return 2;
        }
    }
    int virtual_id = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN, 3, 4, 0);
    if (virtual_id < 0) {
        fprintf(stderr, "joystick contract: SDL virtual joystick unavailable: %s\n", SDL_GetError()); return 2;
    }
    if (virtual_id > 1) {
        fprintf(stderr, "joystick contract: virtual joystick index %d exceeds supported legacy WinMM IDs 0 and 1\n", virtual_id);
        SDL_JoystickDetachVirtual(virtual_id); return 2;
    }
    int virtual_id2 = -1;
    if (virtual_id == 0) {
        virtual_id2 = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_UNKNOWN, 3, 4, 0);
        if (virtual_id2 != 1) {
            fprintf(stderr, "joystick contract: second virtual device did not map to WinMM ID 1\n");
            if (virtual_id2 >= 0) SDL_JoystickDetachVirtual(virtual_id2);
            SDL_JoystickDetachVirtual(virtual_id); return 2;
        }
    }
    args[0] = hwnd; args[1] = (uint32_t)virtual_id; args[2] = 5; args[3] = 0;
    if (call_import("joySetCapture", 4, args) != JOYERR_NOERROR) {
        fprintf(stderr, "joystick contract: virtual capture failed\n"); return 2;
    }
    if (call_import("joySetCapture", 4, args) != JOYERR_NOCANDO) {
        fprintf(stderr, "joystick contract: duplicate capture did not return JOYERR_NOCANDO\n"); return 2;
    }
    if (virtual_id2 == 1) {
        args[1] = 1;
        if (call_import("joySetCapture", 4, args) != JOYERR_NOERROR) {
            fprintf(stderr, "joystick contract: simultaneous second capture failed\n"); return 2;
        }
    }
    uint32_t wrong_release[1] = {(uint32_t)(virtual_id ^ 1)};
    if (call_import("joyReleaseCapture", 1, wrong_release) != JOYERR_NOERROR) {
        fprintf(stderr, "joystick contract: valid uncaptured joystick release did not succeed\n"); return 2;
    }
    uint8_t keys[256]; unsigned buttons, generation; int focused;
    gp_input_snapshot(keys, &buttons, &focused, &generation);
    uint32_t release[1] = {(uint32_t)virtual_id};
    uint32_t release2[1] = {1};
    if (call_import("joyReleaseCapture", 1, release) != JOYERR_NOERROR ||
        (virtual_id2 == 1 && call_import("joyReleaseCapture", 1, release2) != JOYERR_NOERROR) ||
        call_import("joyReleaseCapture", 1, release) != JOYERR_NOERROR) {
        fprintf(stderr, "joystick contract: release/reuse contract failed\n"); return 2;
    }
    args[2] = 5;
    if (call_import("joySetCapture", 4, args) != JOYERR_NOERROR ||
        call_import("DestroyWindow", 1, (uint32_t[1]){hwnd}) != 1) {
        fprintf(stderr, "joystick contract: second capture or window destruction failed\n"); return 2;
    }
    gp_input_snapshot(keys, &buttons, &focused, &generation);
    if (call_import("joyReleaseCapture", 1, release) != JOYERR_NOERROR) {
        fprintf(stderr, "joystick contract: destroyed owner window did not release capture\n"); return 2;
    }
    if ((virtual_id2 == 1 && SDL_JoystickDetachVirtual(virtual_id2) != 0) ||
        SDL_JoystickDetachVirtual(virtual_id) != 0) { fprintf(stderr, "joystick contract: virtual detach failed\n"); return 2; }
    uint32_t destroy[1] = {hwnd}; call_import("DestroyWindow", 1, destroy);
    hle_vm_release(0x03000000u, 0x10000u); SDL_QuitSubSystem(SDL_INIT_JOYSTICK); SDL_QuitSubSystem(SDL_INIT_EVENTS);
    puts("production joySetCapture/joyReleaseCapture virtual-device contract passed"); return 0;
}

static int movie_skip_input_contract(void) {
    register_production_shims();
    GPConfig config;
    gp_config_defaults(&config);
    if (gp_config_int(&config, "MenuKey", "SkipMovie") != 1 ||
        gp_config_set(&config, "Controller", "Enabled", "0", NULL, 0) != 0) {
        fprintf(stderr, "movie skip: expected Escape default and disabled test controller\n");
        return 2;
    }
    gp_input_controller_configure(&config);
    (void)gp_input_controller_movie_skip(0);
    if (gp_input_controller_movie_skip(1)) {
        fprintf(stderr, "movie skip: movie activation was mistaken for a fresh input edge\n");
        return 2;
    }

    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_KEYDOWN;
    event.key.state = SDL_PRESSED;
    event.key.keysym.scancode = SDL_SCANCODE_ESCAPE;
    event.key.keysym.sym = SDLK_ESCAPE;
    if (SDL_PushEvent(&event) != 1 || !gp_input_controller_movie_skip(1) ||
        gp_input_controller_movie_skip(1)) {
        fprintf(stderr, "movie skip: Escape did not produce exactly one movie-skip edge\n");
        return 2;
    }
    event.type = SDL_KEYUP;
    event.key.state = SDL_RELEASED;
    if (SDL_PushEvent(&event) != 1 || gp_input_controller_movie_skip(1)) {
        fprintf(stderr, "movie skip: Escape release left the movie-skip action held\n");
        return 2;
    }

    /* Losing focus clears held keys; regaining it permits a new press. */
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    if (SDL_PushEvent(&event) != 1 || gp_input_controller_movie_skip(1)) {
        fprintf(stderr, "movie skip: focus loss did not suppress input\n");
        return 2;
    }
    event.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
    if (SDL_PushEvent(&event) != 1) return 2;
    event.type = SDL_KEYDOWN;
    event.key.state = SDL_PRESSED;
    event.key.keysym.scancode = SDL_SCANCODE_ESCAPE;
    event.key.keysym.sym = SDLK_ESCAPE;
    if (SDL_PushEvent(&event) != 1 || !gp_input_controller_movie_skip(1)) {
        fprintf(stderr, "movie skip: Escape did not work after focus regain\n");
        return 2;
    }
    event.type = SDL_KEYUP;
    event.key.state = SDL_RELEASED;
    (void)SDL_PushEvent(&event);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    puts("production SDL Escape movie-skip edge/focus contract passed");
    return 0;
}

/* Real store/validator and OEM token table, never a window or guest execution. */
static int settings_restart_contract(const char *mode,const char *snapshot,const char *path) {
    register_production_shims();
    if(gp_load_snapshot(snapshot)!=0x4beb4c)return 2;
    GPConfig before,candidate,merged;char error[512];GPConfigChange changes[GP_CONFIG_MAX_OPTIONS];size_t count=0;
    if(gp_config_read(&before,path,error,sizeof error)){fprintf(stderr,"settings: %s\n",error);return 2;}
    candidate=before;
    if(!strcmp(mode,"--settings-write-graphics")){
        if(strcmp(gp_config_string(&before,"Graphics","AntiAliasing"),"smaa"))return 2;
        gp_graphics_step(&candidate,GP_GRAPHICS_AA,-1);
        count=gp_graphics_changes(&candidate,changes,GP_CONFIG_MAX_OPTIONS);
        if(gp_config_store(path,&before,changes,count,&merged,error,sizeof error))goto failed;
    }else if(!strcmp(mode,"--settings-write-controls")||!strcmp(mode,"--settings-reject-controls")){
        int reject=!strcmp(mode,"--settings-reject-controls");
        gp_config_set(&candidate,"Controls","ApplyKeyboard","true",NULL,0);
        gp_config_set(&candidate,"Keyboard","Fire",reject?"KEY_ESC":"KEY_G",NULL,0);
        count=gp_config_diff(&before,&candidate,changes);
        int result=gp_config_store_checked(path,&before,changes,count,&merged,gp_keyboard_config_check,error,sizeof error);
        if(reject){if(!result){fprintf(stderr,"settings: reserved-key save unexpectedly succeeded\n");return 2;}printf("SETTINGS rejected reserved binding: %s\n",error);return 0;}
        if(result)goto failed;
    }else if(strcmp(mode,"--settings-inspect"))return 64;
    if(gp_config_read(&merged,path,error,sizeof error))goto failed;
    if(!gp_keyboard_config_check(&merged,error,sizeof error))goto failed;
    gp_keyboard_configure(&merged);
    int applied=gp_keyboard_config_apply(error,sizeof error);if(applied<0)goto failed;
    printf("SETTINGS aa=%s fire=%s apply=%d guest_fire=%u\n",gp_config_string(&merged,"Graphics","AntiAliasing"),gp_config_string(&merged,"Keyboard","Fire"),gp_config_int(&merged,"Controls","ApplyKeyboard"),applied?MEM32(0x50097c+4*4):255);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);return 0;
failed:
    fprintf(stderr,"settings: %s\n",error);return 2;
}

int main(int argc, char **argv) {
    if(argc==4 && !strncmp(argv[1],"--settings-",11))return settings_restart_contract(argv[1],argv[2],argv[3]);
    if (argc == 2 && !strcmp(argv[1], "--module-filename-contract"))
        return module_filename_contract();
    if (argc == 2 && !strcmp(argv[1], "--joystick-capture-contract"))
        return joystick_capture_contract();
    if (argc == 2 && !strcmp(argv[1], "--movie-skip-input-contract"))
        return movie_skip_input_contract();
    if (argc == 3 && !strcmp(argv[1], "--bind-only")) {
        register_production_shims();
        uint32_t entry = gp_load_snapshot(argv[2]);
        if (!entry) return 2;
        hle_vm_release(0x400000, 0x445000);
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
        return 0;
    }
    if (argc != 2) {
        fprintf(stderr, "usage: %s [--bind-only] prepared.gpn\n", argv[0]);
        return 64;
    }
    import_record records[MAX_IMPORTS] = {0};
    uint32_t count = 0;
    if (!read_snapshot_imports(argv[1], records, &count)) return 2;

    /* Match main.c's shim registration order without opening a window, audio
     * device, data directory or executing the guest entry point. Input's
     * production registration needs SDL events and is closed before exit. */
    register_production_shims();
    /* The project compatibility tables intentionally register before the
     * pcrecomp OS tables. The real linear resolver keeps the first match. */
    if (hle_resolve("GetVersion") != 0x7f000000u ||
        hle_resolve("MessageBoxA") != 0x7f000040u) {
        fprintf(stderr, "preflight: production registration order changed\n");
        return 2;
    }
    for (uint32_t i = 0; i < count; ++i)
        records[i].registered_va = hle_resolve(records[i].name);
    uint32_t local_time_records = 0;
    for (uint32_t i = 0; i < count; ++i) if (!strcmp(records[i].name, "GetLocalTime")) {
        ++local_time_records;
        if (!records[i].registered_va) {
            fprintf(stderr, "preflight: save-time GetLocalTime is not implemented\n");
            return 2;
        }
    }
    if (local_time_records != 1) {
        fprintf(stderr, "preflight: expected exactly one OEM GetLocalTime record\n");
        return 2;
    }
    const char *required_api[] = {"MoveFileA", "SetEnvironmentVariableW"};
    const uint32_t required_iat[] = {0x004f84f4u, 0x004f8518u};
    for (unsigned api = 0; api < 2; ++api) {
        unsigned found = 0;
        for (uint32_t i = 0; i < count; ++i) if (!strcmp(records[i].name, required_api[api])) {
            ++found;
            if (records[i].iat_va != required_iat[api] || !records[i].registered_va ||
                !hle_name(records[i].registered_va) || strcmp(hle_name(records[i].registered_va), required_api[api])) {
                fprintf(stderr, "preflight: required API not implemented: %s\n", required_api[api]); return 2;
            }
        }
        if (found != 1) { fprintf(stderr, "preflight: required OEM API missing: %s\n", required_api[api]); return 2; }
    }
    uint32_t module_filename_records = 0;
    for (uint32_t i = 0; i < count; ++i) if (!strcmp(records[i].name, "GetModuleFileNameW")) {
        ++module_filename_records;
        if (records[i].iat_va != 0x004F84BCu || !records[i].registered_va ||
            strcmp(hle_name(records[i].registered_va), "GetModuleFileNameW")) {
            fprintf(stderr, "preflight: GetModuleFileNameW did not resolve at OEM IAT 0x004F84BC\n");
            return 2;
        }
    }
    if (module_filename_records != 1) {
        fprintf(stderr, "preflight: expected one GetModuleFileNameW OEM record, found %u\n",
                module_filename_records);
        return 2;
    }
    if (hle_resolve("__gpolice_phase1g4a_unknown_import__") != 0) {
        fprintf(stderr, "preflight: unknown-name negative control unexpectedly resolved\n");
        return 2;
    }

    uint32_t entry = gp_load_snapshot(argv[1]);
    if (entry != 0x4beb4c) {
        fprintf(stderr, "preflight: production snapshot binder returned entry %#x\n", entry);
        return 2;
    }
    uint32_t resolved = 0, trapped = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t bound = MEM32(records[i].iat_va);
        const char *trap_name = records[i].registered_va ? NULL : hle_name(bound);
        if (records[i].registered_va) {
            if (bound != records[i].registered_va) {
                fprintf(stderr, "preflight: resolved IAT mismatch for %s\n", records[i].name);
                return 2;
            }
            ++resolved;
        } else {
            if (!bound || !trap_name || strcmp(trap_name, records[i].name)) {
                fprintf(stderr, "preflight: unresolved import did not bind its named trap: %s\n", records[i].name);
                return 2;
            }
            ++trapped;
        }
        printf("IMPORT\t%08X\t%08X\t%08X\t%s\t%s\n", records[i].iat_va,
               records[i].registered_va, bound, records[i].registered_va ? "handler" : "trap", records[i].name);
    }
    if (count != 144 || resolved + trapped != count) {
        fprintf(stderr, "preflight: expected 144 records, observed %u\n", count);
        return 2;
    }
    printf("PREFLIGHT\tentry=%08X\timports=%u\thandlers=%u\ttraps=%u\n",
           entry, count, resolved, trapped);
    if (resolved != 144 || trapped != 0) {
        fprintf(stderr, "preflight: unresolved OEM imports; require 144 handlers and zero traps\n"); return 2;
    }
    unsigned startup_handlers=0,startup_traps=0;
    if(!gp_windows_startup_preflight_verify_bindings(argv[1],entry,&startup_handlers,&startup_traps)||
       startup_handlers!=144||startup_traps){
        fprintf(stderr,"startup binding verifier must report 144 real handlers and zero traps\n");return 2;
    }
    uint32_t first_binding=MEM32(records[0].iat_va);MEM32(records[0].iat_va)=0;
    int rejected= !gp_windows_startup_preflight_verify_bindings(argv[1],entry,NULL,NULL);
    MEM32(records[0].iat_va)=first_binding;
    if(!rejected||gp_windows_startup_preflight_verify_bindings(argv[1],entry+1,NULL,NULL)){
        fprintf(stderr,"startup binding verifier accepted altered IAT or entry\n");return 2;
    }
    puts("STARTUP_BINDINGS: 144 handlers, zero traps; altered IAT and entry rejected");
    hle_vm_release(0x400000, 0x445000);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    return 0;
}
