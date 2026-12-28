/* The surface marks stood in for in the weapon-fx test: weapon_fx.c's own
 * rules are checked there, the marks in tests/surface_marks.cpp. The test may
 * make the marks take hits (stub_marks_taking), see the last hit asked for
 * and answer a hit on a mark already laid (stub_marks_on_mark). */
#include "surface_marks.h"
#include <string.h>
int stub_marks_taking,stub_marks_on_mark;
unsigned stub_marks_hits,stub_marks_kind;
uint32_t stub_marks_seed;
double stub_marks_point[3];
unsigned stub_marks_cold;   /* the last hit asked for a mark without embers, */
float stub_marks_within;    /* and for a surface this near */
void gp_surface_marks_configure(int level){(void)level;}
void gp_surface_marks_frame_begin(int game_phase,uint32_t tick,int clock_ok){(void)game_phase;(void)tick;(void)clock_ok;}
int gp_surface_marks_hit(const gp_mark_hit *hit){
    if(!stub_marks_taking||!hit)return 0;
    stub_marks_hits++;stub_marks_seed=hit->seed;stub_marks_kind=hit->kind;stub_marks_cold=hit->cold;stub_marks_within=hit->within;
    return 1;
}
int gp_surface_marks_taking(void){return stub_marks_taking;}
int gp_surface_marks_on_mark(unsigned kind,const int32_t origin[3],const float normal[3],double out[3]){
    (void)kind;(void)origin;(void)normal;
    if(!stub_marks_taking||!stub_marks_on_mark)return 0;
    memcpy(out,stub_marks_point,sizeof stub_marks_point);return 1;
}
void gp_surface_marks_fire(const float world[3],float radius,unsigned spec){(void)world;(void)radius;(void)spec;}
void gp_surface_marks_soot(void){}
void gp_surface_marks_embers(void){}
int gp_surface_marks_live(void){return 0;}
int gp_surface_marks_collecting(void){return 0;}
void gp_surface_marks_face(uint32_t texture,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni,float visibility,int moving_shape){
    (void)texture;(void)v;(void)n;(void)idx;(void)ni;(void)visibility;(void)moving_shape;
}
void gp_surface_marks_stats_read(gp_surface_marks_stats *out){(void)out;}
