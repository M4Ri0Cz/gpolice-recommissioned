/* The POSIX kernel32_ext.c combines this portable diagnostic switch with
 * filesystem code that is replaced on Windows. Keep the switch behavior in
 * the Windows-selected HLE object graph without importing that POSIX module. */
#include <stdlib.h>
#include "win32hle.h"

int hle_filetrace_on;

int hle_filetrace(void) {
    static int environment_enabled = -1;
    if (environment_enabled < 0)
        environment_enabled = getenv("HLE_FILETRACE") != NULL;
    return environment_enabled || hle_filetrace_on;
}
