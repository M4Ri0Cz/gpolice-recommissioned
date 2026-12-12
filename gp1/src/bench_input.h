#ifndef GP_BENCH_INPUT_H
#define GP_BENCH_INPUT_H
/* ThinkPad T43 benchmark support (docs/T43-BENCHMARK.md). Both are inert
 * unless their environment variable names an absolute path:
 *   GP_FRAME_LOG=/abs/frames.csv   one CSV row per presented frame
 *   GP_BENCH_INPUT=/abs/script     scripted keyboard input for a repeatable flight
 * Call once after the configuration is read, before the window opens. */
void gp_bench_configure(void);
/* Flush benchmark-owned streams before the Windows OEM ExitProcess path. */
void gp_bench_shutdown(void);
/* Experimental (docs/BENCH-DETERMINISM-20261209.md):
 *   GP_BENCH_STEP_MS=N   the game clock advances N ms per presented frame
 * The import binder asks for a replacement shim by name; 0 keeps the usual one. */
#include <stdint.h>
uint32_t gp_bench_import(const char *name);
#endif
