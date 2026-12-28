#ifndef GP_WINDOWS_STARTUP_H
#define GP_WINDOWS_STARTUP_H

#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#endif

#ifdef _WIN32
/* Returned UTF-8 strings are allocated with malloc and owned by the caller.
 * Existing paths are opened by handle so junctions and file symlinks resolve
 * to the same final object semantics as POSIX realpath. */
char *gp_windows_resolve_existing_path(const char *utf8_path);
char *gp_windows_absolute_path(const char *utf8_path);
char *gp_windows_executable_path(void);
/* CRT wmain arguments become owned host UTF-8, independently of the ANSI ACP. */
char **gp_windows_utf8_arguments(int argc,wchar_t *const *argv);
void gp_windows_free_arguments(int argc,char **argv);
int gp_windows_flush_file(FILE *file);
int gp_windows_chdir(const char *utf8_path);
int gp_windows_process_memory(HANDLE process, SIZE_T *working_set, SIZE_T *private_commit, DWORD *page_bytes);
#endif

#endif
