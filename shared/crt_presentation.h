/* Pure presentation state and geometry. Times are monotonic seconds; the
 * texture, movie decoder, game clock and input devices remain separate owners. */
#ifndef GP_CRT_PRESENTATION_H
#define GP_CRT_PRESENTATION_H
#include <math.h>

typedef enum { GP_CRT_MENU, GP_CRT_DETAIL, GP_CRT_MOVIE, GP_CRT_LOADING, GP_CRT_GAME } gp_crt_mode;
typedef struct {
    gp_crt_mode mode;
    int initialized, seen_movie;
    double started, duration;
    float from, to, environment_from, environment_to;
} gp_crt_state;
typedef struct { float x,y,width,height,scale,scene_x,scene_y,environment,zoom; } gp_crt_view;

/* Camera anchors: wide main menu, close submenu, standalone movie. */
#define GP_CRT_DETAIL_ZOOM .75f
static inline float gp_crt_progress(const gp_crt_state *s,double now) {
    double t=s->duration>0?(now-s->started)/s->duration:1;
    if(t<0)t=0;
    if(t>1)t=1;
    t=t*t*(3-2*t);
    return (float)t;
}
static inline float gp_crt_position(const gp_crt_state *s,double now) {
    return s->from+(s->to-s->from)*gp_crt_progress(s,now);
}
static inline float gp_crt_environment(const gp_crt_state *s,double now) {
    return s->environment_from+(s->environment_to-s->environment_from)*gp_crt_progress(s,now);
}
static inline int gp_crt_animating(const gp_crt_state *s,double now) {
    return s->initialized&&s->mode!=GP_CRT_GAME&&(s->from!=s->to||s->environment_from!=s->environment_to)&&now<s->started+s->duration;
}
static inline void gp_crt_select(gp_crt_state *s,gp_crt_mode mode,double now) {
    if(s->initialized&&s->mode==mode)return;
    float current=s->initialized?gp_crt_position(s,now):0;
    float environment=s->initialized?gp_crt_environment(s,now):1;
    float target=mode==GP_CRT_MOVIE?1:mode==GP_CRT_DETAIL?GP_CRT_DETAIL_ZOOM:0;
    if(mode==GP_CRT_LOADING)target=s->initialized&&
        (s->mode==GP_CRT_MOVIE||(s->mode==GP_CRT_LOADING&&s->to==1))?1:GP_CRT_DETAIL_ZOOM;
    float target_environment=target==1?0:1;
    int instant=!s->initialized||mode==GP_CRT_GAME||
        (mode==GP_CRT_MOVIE&&!s->seen_movie);
    if(mode==GP_CRT_MOVIE)s->seen_movie=1;
    s->from=instant?target:current;s->to=target;
    s->environment_from=instant?target_environment:environment;s->environment_to=target_environment;
    s->started=now;s->duration=1;s->mode=mode;s->initialized=1;
}
static inline gp_crt_view gp_crt_geometry(int width,int height,float zoom) {
    /* The measured opening is an exact 1088x816 (4:3) rectangle. */
    float base=(float)height/1191.f;
    float full=fminf((float)height,(float)width*.75f)/816.f;
    /* The reference marks leave roughly 36 source pixels of bezel above
     * and below the 816px glass: an 888px tall crop centred on the glass.
     * Height always sets the scale; narrow outputs crop the monitor sides. */
    float close=(float)height/888.f;
    float a=zoom<=GP_CRT_DETAIL_ZOOM?base:close;
    float b=zoom<=GP_CRT_DETAIL_ZOOM?close:full;
    float t=zoom<=GP_CRT_DETAIL_ZOOM?zoom/GP_CRT_DETAIL_ZOOM:
        (zoom-GP_CRT_DETAIL_ZOOM)/(1-GP_CRT_DETAIL_ZOOM);
    float scale=a+(b-a)*t;
    float bx=((float)width-2773.f*base)*.5f;
    float cx=(float)width*.5f-1388.f*close,cy=(float)height*.5f-500.f*close;
    float fx=(float)width*.5f-1388.f*full,fy=(float)height*.5f-500.f*full;
    float ox=zoom<=GP_CRT_DETAIL_ZOOM?bx+(cx-bx)*t:cx+(fx-cx)*t;
    float oy=zoom<=GP_CRT_DETAIL_ZOOM?cy*t:cy+(fy-cy)*t;
    gp_crt_view v={ox+844.f*scale,oy+92.f*scale,1088.f*scale,816.f*scale,
        scale,ox,oy,1,zoom};
    return v;
}
/* Same inverse optical mapping as the GLSL compositor, including the small
 * safe border that keeps menu corner content clear of the curved glass. */
static inline int gp_crt_map_point(const gp_crt_view *v,float x,float y,
                                  int logical_w,int logical_h,int *gx,int *gy) {
    float u=(x-v->x)/v->width,w=(y-v->y)/v->height;
    if(u<0||u>1||w<0||w>1){*gx=*gy=-1;return 0;}
    float px=u*2-1,py=w*2-1;
    u=(px*(1+.018f*py*py)*1.018f+1)*.5f;
    w=(py*(1+.018f*px*px)*1.018f+1)*.5f;
    if(u<0||u>=1||w<0||w>=1){*gx=*gy=-1;return 0;}
    *gx=(int)(u*logical_w);*gy=(int)(w*logical_h);return 1;
}
#endif
