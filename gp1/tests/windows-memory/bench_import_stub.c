/* Original-clock fixture: no benchmark clock substitution is requested. */
#include <stdint.h>
uint32_t gp_bench_import(const char *name) { (void)name; return 0; }
