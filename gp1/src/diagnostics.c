#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "diagnostics.h"
#include "world_options.h"
#include "projection.h"
#include "render/native_render.h"
#ifdef _WIN32
#include "windows_startup.h"
#else
#include <unistd.h>
#endif
#include <stdio.h>
#include <time.h>
static int enabled,started,unavailable;
static struct timespec last;
void gp_diagnostics_configure(int memory_log) {enabled=!!memory_log;started=unavailable=0;}
void gp_diagnostics_poll(void) {
    if(!enabled||unavailable)return;
    struct timespec now;if(clock_gettime(CLOCK_MONOTONIC,&now))return;
    if(started&&(now.tv_sec-last.tv_sec<10 || (now.tv_sec-last.tv_sec==10&&now.tv_nsec<last.tv_nsec)))return;
    started=1;last=now;
    GPWorldDiagnostics world=gp_world_options_diagnostics();
    fprintf(stderr,"[world] extended=%u atmosphere=%u civilian=%u far=%u fade=%u black=%u detail=%llu cameras=%llu tiles=%u tile_frames=%llu grid_frames=%llu dome_frames=%llu fallback=%llu clamps=%llu overflow=%llu invalid_divisor=%llu ratio_saturation=%llu invalid_atmosphere=%llu\n",
        world.extended_active,world.atmosphere_active,world.civilian_active,world.selected_far,world.selected_fade,world.atmosphere_black,
        (unsigned long long)world.detail_decisions,(unsigned long long)world.cameras,world.tiles,(unsigned long long)world.tile_frames,
        (unsigned long long)world.grid_frames,(unsigned long long)world.dome_frames,(unsigned long long)world.fallbacks,
        (unsigned long long)world.coordinate_clamps,(unsigned long long)world.projection_overflows,(unsigned long long)world.invalid_divisors,
        (unsigned long long)world.ratio_saturations,(unsigned long long)world.atmosphere_invalid);
    GPProjectionDiagnostics projection=gp_projection_diagnostics();
    fprintf(stderr,"[projection] viewport=%ux%u original=%u applied=%u setups=%llu adjusted=%llu unsupported=%llu\n",
        projection.viewport_width,projection.viewport_height,projection.original_focal,projection.applied_focal,
        (unsigned long long)projection.setup_calls,(unsigned long long)projection.adjusted_calls,(unsigned long long)projection.unsupported_calls);
    gp_render_info renderer;
    if(gp_render_get_info(&renderer))
        fprintf(stderr,"[renderer] monotonic=%lld.%03ld phase=%s logical=%dx%d drawable=%dx%d samples=%u presented=%llu packets=%llu draws=%llu triangles=%llu frontend_reused=%llu frontend_skipped=%llu\n",
            (long long)now.tv_sec,now.tv_nsec/1000000,
            renderer.last_present_phase==GP_RENDER_GAME?"game":"frontend",
            renderer.logical_width,renderer.logical_height,renderer.drawable_width,renderer.drawable_height,
            renderer.samples,(unsigned long long)renderer.presented_frames,
            (unsigned long long)renderer.submitted_packets,
            (unsigned long long)renderer.draw_calls,(unsigned long long)renderer.triangles,
            (unsigned long long)renderer.frontend_reused_frames,
            (unsigned long long)renderer.frontend_skipped_presentations);
#ifdef _WIN32
    SIZE_T working_set,private_commit;DWORD page_size;
    if(gp_windows_process_memory(GetCurrentProcess(),&working_set,&private_commit,&page_size)) {
        fprintf(stderr,"[memory] Windows process memory counters unavailable\n");unavailable=1;return;
    }
    fprintf(stderr,"[memory] monotonic=%lld.%03ld working_set_bytes=%llu private_commit_bytes=%llu page_bytes=%lu\n",
        (long long)now.tv_sec,now.tv_nsec/1000000,(unsigned long long)working_set,
        (unsigned long long)private_commit,(unsigned long)page_size);
#else
    unsigned long long virtual_pages,resident_pages;
    long page_size=sysconf(_SC_PAGESIZE);FILE *f=fopen("/proc/self/statm","r");
    int ok=f&&fscanf(f,"%llu %llu",&virtual_pages,&resident_pages)==2&&page_size>0;
    if(f)fclose(f);
    if(!ok) {fprintf(stderr,"[memory] Linux process memory counters unavailable\n");unavailable=1;return;}
    fprintf(stderr,"[memory] monotonic=%lld.%03ld resident_bytes=%llu virtual_bytes=%llu\n",
        (long long)now.tv_sec,now.tv_nsec/1000000,resident_pages*(unsigned long long)page_size,virtual_pages*(unsigned long long)page_size);
#endif
}
