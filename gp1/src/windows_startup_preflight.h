#ifndef GP_WINDOWS_STARTUP_PREFLIGHT_H
#define GP_WINDOWS_STARTUP_PREFLIGHT_H

#ifdef _WIN32
#include <stdint.h>

enum {
    GP_WINDOWS_PREFLIGHT_NONE = 0,
    GP_WINDOWS_PREFLIGHT_H1 = 1,
    GP_WINDOWS_PREFLIGHT_H2 = 2,
    GP_WINDOWS_PREFLIGHT_H3 = 3
};

int gp_windows_startup_preflight_begin(int argc, char **argv);
int gp_windows_startup_preflight_stage(void);
int gp_windows_startup_preflight_probe_requested(void);
int gp_windows_startup_preflight_execute_requested(void);
int gp_windows_startup_preflight_verify_snapshot_hash(const char *path);
int gp_windows_startup_preflight_verify_bindings(const char *path, uint32_t entry,
                                                  unsigned *handlers, unsigned *traps);
void gp_windows_startup_preflight_checkpoint(const char *name, uint32_t entry,
                                              int snapshot_loaded, unsigned handlers,
                                              unsigned traps, uint32_t sdl_subsystems,
                                              int demo_directory_created);

#endif
#endif
