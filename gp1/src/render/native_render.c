#include "../../../shared/gl_proc.h"
#include "haze_shader.h"
#include "hud_shader.h"
/* Direct OpenGL engine renderer. No DirectDraw/D3D calls, execute-buffer
 * decoder, software-world frame upload, or graphics wrapper is used here. */
#include "native_render.h"
#include "../../../shared/window_msaa.h"
#include "frontend_cache.h"
#include "native_smaa.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

/* Resolve the driver through SDL, avoiding a platform-specific GL import ABI. */
#define GL_FUNCTIONS(X) \
 X(const GLubyte *,GetString,(GLenum)) X(const GLubyte *,GetStringi,(GLenum,GLuint)) \
 X(void,GetIntegerv,(GLenum,GLint *)) X(void,GetFloatv,(GLenum,GLfloat *)) X(GLenum,GetError,(void)) X(void,Finish,(void)) \
 X(void,GenVertexArrays,(GLsizei,GLuint *)) X(void,BindVertexArray,(GLuint)) X(void,DeleteVertexArrays,(GLsizei,const GLuint *)) \
 X(void,GenBuffers,(GLsizei,GLuint *)) X(void,BindBuffer,(GLenum,GLuint)) X(void,BufferData,(GLenum,GLsizeiptr,const void *,GLenum)) X(void,DeleteBuffers,(GLsizei,const GLuint *)) \
 X(void,DisableVertexAttribArray,(GLuint)) X(void,EnableVertexAttribArray,(GLuint)) X(void,VertexAttribPointer,(GLuint,GLint,GLenum,GLboolean,GLsizei,const void *)) \
 X(GLuint,CreateShader,(GLenum)) X(void,ShaderSource,(GLuint,GLsizei,const GLchar *const *,const GLint *)) X(void,CompileShader,(GLuint)) \
 X(void,GetShaderiv,(GLuint,GLenum,GLint *)) X(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei *,GLchar *)) X(void,DeleteShader,(GLuint)) \
 X(GLuint,CreateProgram,(void)) X(void,AttachShader,(GLuint,GLuint)) X(void,LinkProgram,(GLuint)) X(void,GetProgramiv,(GLuint,GLenum,GLint *)) \
 X(void,BindAttribLocation,(GLuint,GLuint,const GLchar *)) X(void,BindFragDataLocation,(GLuint,GLuint,const GLchar *)) \
 X(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei *,GLchar *)) X(void,UseProgram,(GLuint)) X(void,DeleteProgram,(GLuint)) \
 X(GLint,GetUniformLocation,(GLuint,const GLchar *)) X(void,Uniform1i,(GLint,GLint)) X(void,Uniform2f,(GLint,GLfloat,GLfloat)) X(void,Uniform4f,(GLint,GLfloat,GLfloat,GLfloat,GLfloat)) \
 X(void,Uniform1f,(GLint,GLfloat)) X(void,Uniform3f,(GLint,GLfloat,GLfloat,GLfloat)) X(void,UniformMatrix3fv,(GLint,GLsizei,GLboolean,const GLfloat *)) \
 X(void,StencilFunc,(GLenum,GLint,GLuint)) X(void,StencilOpSeparate,(GLenum,GLenum,GLenum,GLenum)) X(void,StencilMask,(GLuint)) \
 X(void,ClearStencil,(GLint)) X(void,ColorMask,(GLboolean,GLboolean,GLboolean,GLboolean)) X(void,Scissor,(GLint,GLint,GLsizei,GLsizei)) X(void,DrawArrays,(GLenum,GLint,GLsizei)) \
 X(void,DrawBuffers,(GLsizei,const GLenum *)) X(void,ReadBuffer,(GLenum)) \
 X(void,ActiveTexture,(GLenum)) \
 X(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint)) \
 X(void,GenTextures,(GLsizei,GLuint *)) X(void,BindTexture,(GLenum,GLuint)) X(void,TexImage2D,(GLenum,GLint,GLint,GLsizei,GLsizei,GLint,GLenum,GLenum,const void *)) \
 X(void,GetTexLevelParameteriv,(GLenum,GLint,GLenum,GLint *)) \
 X(void,TexSubImage2D,(GLenum,GLint,GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,const void *)) \
 X(void,TexParameteri,(GLenum,GLenum,GLint)) X(void,TexParameterf,(GLenum,GLenum,GLfloat)) X(void,GenerateMipmap,(GLenum)) X(void,DeleteTextures,(GLsizei,const GLuint *)) \
 X(void,GenFramebuffers,(GLsizei,GLuint *)) X(void,BindFramebuffer,(GLenum,GLuint)) X(GLenum,CheckFramebufferStatus,(GLenum)) X(void,DeleteFramebuffers,(GLsizei,const GLuint *)) \
 X(void,GenRenderbuffers,(GLsizei,GLuint *)) X(void,BindRenderbuffer,(GLenum,GLuint)) X(void,RenderbufferStorage,(GLenum,GLenum,GLsizei,GLsizei)) \
 X(void,RenderbufferStorageMultisample,(GLenum,GLsizei,GLenum,GLsizei,GLsizei)) X(void,GetRenderbufferParameteriv,(GLenum,GLenum,GLint *)) \
 X(void,FramebufferRenderbuffer,(GLenum,GLenum,GLenum,GLuint)) X(void,DeleteRenderbuffers,(GLsizei,const GLuint *)) \
 X(void,BlitFramebuffer,(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum)) \
 X(void,Viewport,(GLint,GLint,GLsizei,GLsizei)) X(void,ClearColor,(GLfloat,GLfloat,GLfloat,GLfloat)) X(void,ClearDepth,(GLdouble)) X(void,Clear,(GLbitfield)) \
 X(void,Enable,(GLenum)) X(void,Disable,(GLenum)) X(void,DepthMask,(GLboolean)) X(void,DepthFunc,(GLenum)) X(void,PolygonOffset,(GLfloat,GLfloat)) X(void,BlendFunc,(GLenum,GLenum)) \
 X(void,DrawElements,(GLenum,GLsizei,GLenum,const void *)) X(void,PixelStorei,(GLenum,GLint)) X(void,ReadPixels,(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void *))
#define GL32_FUNCTIONS(X) \
 X(void,TexImage2DMultisample,(GLenum,GLsizei,GLenum,GLsizei,GLsizei,GLboolean)) \
 X(void,ProvokingVertex,(GLenum))
#define DECLARE(result,name,args) static result (APIENTRY *gl_##name) args;
GL_FUNCTIONS(DECLARE)
GL32_FUNCTIONS(DECLARE)
#undef DECLARE

typedef struct { uint64_t generation; GLuint framebuffer,colour,depth; int width,height,samples,colour_texture,depth_texture; } target;
typedef struct { GLuint emission_mask,lit_mask; float emission_gain,ui_emission_gain; GLuint object; uint16_t generation; float legacy_us,legacy_vs; int width,height,mipmaps,diffuse_smoke,fx_tag,fixed_sampling,atlas; unsigned hud_w,hud_h,hud_pad; int hud_atlas,hud_seen; gp_hud_glyph *hud_glyphs; unsigned hud_glyph_count; int surface_class; } image;
/* 2047 OEM TEX registrations plus 100 frontend images, four master images,
 * one movie image and a reserved zero handle fit below this native bound. */
enum { GP_RENDER_TEXTURE_CAPACITY = 2304 };
static struct {
    SDL_Window *window; SDL_GLContext context; SDL_threadID thread;
    GLuint program,vao,packet_buffer,white; GLint size_uniform,cutout_uniform,fog_uniform,flat_uniform,affine_uniform,hud_uniform,hud_aa_uniform,hud_gain_uniform;
    uint8_t *packet_bytes;size_t packet_capacity;
    target resolved, multisample;
    GLuint present_framebuffer;
    gp_render_options options;
    gp_render_info info;
    gp_render_phase frame_phase;
    image textures[GP_RENDER_TEXTURE_CAPACITY];
    int configured, frame_open, ready, has_anisotropy, smaa_opened;
    float max_anisotropy;
    gp_frontend_cache *frontend;
    float clear_rgb[3];
    int replaying, frontend_reused, event_watch;
    Uint32 window_id;
    SDL_atomic_t refresh;
    char error[512];
} r;
enum { GP_BATCH_VERTICES=8192, GP_BATCH_INDICES=24576 };
static struct {
    gp_render_vertex vertices[GP_BATCH_VERTICES];
    uint32_t indices[GP_BATCH_INDICES];
    size_t vertex_count,index_count;
    GLenum primitive;
    uint32_t texture;
    gp_render_material material;
    float visibility;
    uint8_t fog[3];
    int enabled,error;
} batch;
static int flush_batch(void);
/* A bounded ordered stream shares one upload across different materials and
 * textures. Each command still executes its own draw in original order. */
enum { GP_STREAM_VERTICES=32768,GP_STREAM_INDICES=98304,GP_STREAM_COMMANDS=2048 };
typedef struct {
    GLenum primitive;uint32_t texture;gp_render_material material;
    size_t first_index,index_count;float visibility;uint8_t fog[3];
} stream_command;
static struct {
    gp_render_vertex vertices[GP_STREAM_VERTICES];
    uint32_t indices[GP_STREAM_INDICES];
    stream_command commands[GP_STREAM_COMMANDS];
    size_t vertex_count,index_count,command_count;
    int enabled;
} stream;
static struct { uint8_t *bytes;size_t size,capacity;int active; } world_effects;
static int flush_stream(void);
static int bloom_begin(void);
static unsigned bloom_cache_key(void);
static int bloom_frame_end(int reused);
static void bloom_controls_reset(void);
static void bloom_input_open(void);
static void bloom_input_event(const SDL_Event *event);
static void bloom_input_frame(void);
static int world_effects_uses_texture(uint32_t);
static void bloom_close(void);
static void shutter_close(void);
static void fx_light_close(void);
static void shutter_begin(void);
static void shutter_legacy_frame(void);
static void shutter_texture(GLuint texture,GLint format,int w,int h);
static void bloom_draw_state(const gp_render_material *,uint32_t,const stream_command *);
static GLint haze_mode_uniform,haze_reveal_uniform=-1;
static GLuint shader(GLenum,const char *);
static int legacy_haze_set(void);
static int legacy_haze_end(int x,int y,int width,int height);
static int legacy_shader_draw(const gp_render_material *,float,const uint8_t *);
static void haze_reset(void);
static void haze_close(void);
static void haze_draw_state(const gp_render_material *);
static GLint emission_uniform,emission_mask_uniform,ui_emission_uniform;
/* Surface shading, stage 0 (surface_pass.inc, docs/SURFACE-SHADING.md). */
static void surface_options(void);
static void surface_open(const char *vertex,const char *fragment);
static void surface_draw_state(const gp_render_material *,uint32_t);
static int surface_smoke_program(const gp_render_material *,uint32_t);
static void surface_clear_colour(gp_render_phase);
static void surface_composite(uint32_t composite,const uint32_t source[4]);
static void surface_frame_begin(gp_render_phase);
static void surface_close(void);
static int surface_world_draw(const gp_render_material *);
static void surface_smooth_count(GLenum,const gp_render_vertex *,const uint32_t *,size_t);
static const gp_render_material *surface_smooth(const gp_render_material *,gp_render_material *,GLenum,const gp_render_vertex *,const uint32_t *,size_t);
static int surface_smooth_on(void);
static void surface_world_end(void);
static void surface_corner_log(const char *);
static void timer_open(int version);
static void timer_close(void);
static void timer_world_begin(gp_render_phase);
static int timer_world_end(void);
static int flush_draws(void){return flush_batch()&&flush_stream();}

/* Optional CPU wall-time samples. GL calls may wait for the GPU, so these
 * numbers locate stalls but do not by themselves identify GPU execution time. */
static struct {
    int enabled;
    uint64_t frequency, window_start, frame_start, draw_ticks;
    uint64_t frame_begin_ticks, frame_end_ticks;
    uint64_t frame_draws, frame_packets, frame_triangles;
    uint64_t frames, draws, packets, triangles;
    uint64_t total_ticks, begin_ticks, draw_ticks_total, end_ticks;
    uint64_t present_ticks, swap_ticks, max_ticks;
    uint64_t packet_runs, adjacent_pairs, adjacent_same, max_run, current_run;
    GLenum previous_primitive;
    uint32_t previous_texture;
    gp_render_material previous_material;
    float previous_visibility;
    uint8_t previous_fog[3];
    int previous_valid;
} perf;

/* Frame parts (GP_FRAME_PARTS): per-frame CPU ticks by part for the frame
 * log. Off by default; each sample is two counter reads. */
static struct {
    int mode, depth;
    uint64_t ticks[GP_PART_COUNT], last[GP_PART_COUNT];
    uint64_t reads, last_reads; /* counter reads this frame and the presented one */
    double read_ticks;          /* calibrated cost of one read, in counter ticks */
} parts;
/* Every sample reads the performance counter, which costs about 1 us on an
 * HPET or ACPI clock. Count the reads so the frame log can report what the
 * measurement itself added (docs/FRAME-PARTS.md#timing-cost). */
static uint64_t parts_clock(void){parts.reads++;return SDL_GetPerformanceCounter();}
static void parts_calibrate(void){
    uint64_t start=SDL_GetPerformanceCounter(),sink=0;
    for(int i=0;i<4096;i++)sink+=SDL_GetPerformanceCounter();
    parts.read_ticks=(double)(SDL_GetPerformanceCounter()-start)/4097.0;(void)sink;
}
double gp_render_parts_clock_ms(void){return parts.last_reads*parts.read_ticks*1000.0/(double)SDL_GetPerformanceFrequency();}
int gp_render_parts_mode(void){return parts.mode;}
gp_render_part_span gp_render_part_open(void){
    gp_render_part_span span={0,0};
    if(parts.mode){span.start=parts_clock();span.draw=parts.ticks[GP_PART_DRAW];}
    return span;
}
void gp_render_part_close(gp_render_part part,gp_render_part_span span){
    if(!span.start || part<0 || part>=GP_PART_COUNT)return;
    uint64_t spent=parts_clock()-span.start,inner=parts.ticks[GP_PART_DRAW]-span.draw;
    parts.ticks[part]+=spent>inner?spent-inner:0;
}
void gp_render_parts_last(uint64_t ticks[GP_PART_COUNT]){memcpy(ticks,parts.last,sizeof parts.last);}
/* Renderer submission, counted once however deeply it nests. */
static uint64_t draw_enter(void){return parts.mode&&!parts.depth++?parts_clock():0;}
static void draw_leave(uint64_t started){
    if(!parts.mode)return;
    if(parts.depth)--parts.depth;
    if(started)parts.ticks[GP_PART_DRAW]+=parts_clock()-started;
}
static void parts_presented(void){
    if(!parts.mode)return;
    memcpy(parts.last,parts.ticks,sizeof parts.ticks);memset(parts.ticks,0,sizeof parts.ticks);parts.last_reads=parts.reads;parts.reads=0;
}
/* finish: wait for the GPU before presenting, so the wait is measured. */
static void parts_finish(void){
    if(parts.mode!=2||!gl_Finish)return;
    uint64_t started=parts_clock();
    gl_Finish();
    parts.ticks[GP_PART_GPU]+=parts_clock()-started;
}

static int same_material(const gp_render_material *a,const gp_render_material *b){
    return a->blend==b->blend && a->depth_test==b->depth_test &&
        a->depth_write==b->depth_write && a->cutout==b->cutout &&
        a->flat_shading==b->flat_shading && a->affine_texture==b->affine_texture &&
        a->ui_emission_gain==b->ui_emission_gain && a->surface_decal==b->surface_decal && a->hud_width==b->hud_width && a->hud_height==b->hud_height &&
        a->hud_axis_x==b->hud_axis_x && a->hud_axis_y==b->hud_axis_y &&
        a->emission_gain==b->emission_gain && a->world_haze==b->world_haze && a->dome_lattice==b->dome_lattice &&
        a->lamp_surface==b->lamp_surface && a->glare_engine==b->glare_engine;
}
static void perf_packet(GLenum primitive,uint32_t texture,const gp_render_material *material,
                        float visibility,const uint8_t fog[3]){
    if(!perf.enabled || r.frame_phase!=GP_RENDER_GAME)return;
    int same=perf.previous_valid && perf.previous_primitive==primitive &&
        perf.previous_texture==texture &&
        same_material(&perf.previous_material,material) &&
        !memcmp(&perf.previous_visibility,&visibility,sizeof visibility) &&
        !memcmp(perf.previous_fog,fog,3);
    if(perf.previous_valid)++perf.adjacent_pairs;
    if(same){++perf.adjacent_same;++perf.current_run;}
    else{++perf.packet_runs;perf.current_run=1;}
    if(perf.current_run>perf.max_run)perf.max_run=perf.current_run;
    perf.previous_primitive=primitive;perf.previous_texture=texture;
    perf.previous_material=*material;perf.previous_visibility=visibility;
    memcpy(perf.previous_fog,fog,3);perf.previous_valid=1;
}

static void perf_record(uint64_t finished,uint64_t present_ticks,uint64_t swap_ticks){
    if(!perf.enabled || r.frame_phase!=GP_RENDER_GAME)return;
    uint64_t frame=finished-perf.frame_start;
    if(!perf.window_start)perf.window_start=finished;
    perf.frames++;perf.draws+=r.info.draw_calls-perf.frame_draws;
    perf.packets+=r.info.submitted_packets-perf.frame_packets;
    perf.triangles+=r.info.triangles-perf.frame_triangles;
    perf.total_ticks+=frame;perf.begin_ticks+=perf.frame_begin_ticks;
    perf.draw_ticks_total+=perf.draw_ticks;perf.end_ticks+=perf.frame_end_ticks;
    perf.present_ticks+=present_ticks;perf.swap_ticks+=swap_ticks;
    if(frame>perf.max_ticks)perf.max_ticks=frame;
    if(finished-perf.window_start<perf.frequency*10 || !perf.frames)return;
    double unit=1000.0/((double)perf.frequency*(double)perf.frames);
    uint64_t known=perf.begin_ticks+perf.draw_ticks_total+perf.end_ticks+
                   perf.present_ticks+perf.swap_ticks;
    fprintf(stderr,"[render-perf] frames=%llu fps=%.1f packets/frame=%.0f draws/frame=%.0f triangles/frame=%.0f "
            "cpu_ms/frame total=%.2f max=%.2f begin=%.2f draw_gl=%.2f end=%.2f "
            "present_blit=%.2f swap=%.2f other=%.2f "
            "adjacent_same=%.1f%% packet_runs/frame=%.0f mean_run=%.2f max_run=%llu\n",
            (unsigned long long)perf.frames,
            (double)perf.frames*(double)perf.frequency/(double)(finished-perf.window_start),
            (double)perf.packets/(double)perf.frames,(double)perf.draws/(double)perf.frames,
            (double)perf.triangles/(double)perf.frames,
            perf.total_ticks*unit,perf.max_ticks*1000.0/(double)perf.frequency,
            perf.begin_ticks*unit,perf.draw_ticks_total*unit,perf.end_ticks*unit,
            perf.present_ticks*unit,perf.swap_ticks*unit,
            (perf.total_ticks>known?perf.total_ticks-known:0)*unit,
            perf.adjacent_pairs?
                100.0*(double)perf.adjacent_same/(double)perf.adjacent_pairs:0.0,
            (double)perf.packet_runs/(double)perf.frames,
            perf.packet_runs?(double)perf.packets/(double)perf.packet_runs:0.0,
            (unsigned long long)perf.max_run);
    perf.window_start=finished;perf.frames=perf.draws=perf.packets=perf.triangles=0;
    perf.total_ticks=perf.begin_ticks=perf.draw_ticks_total=perf.end_ticks=0;
    perf.present_ticks=perf.swap_ticks=perf.max_ticks=0;
    perf.packet_runs=perf.adjacent_pairs=perf.adjacent_same=perf.max_run=perf.current_run=0;
    perf.previous_valid=0;
}

static float hud_intensity=1.f; /* Startup percent / 50; 1 is authored strength. */
static int startup_pending,startup_movie;
static int startup_black(void){return startup_pending&&!startup_movie;}
void gp_render_startup(int pending){
    startup_pending=!!pending;
    /* Discard boot artwork prepared behind the mask. The next ordinary frame
     * supplies the menu, rather than replaying a stale pre-intro framebuffer. */
    r.ready=0;
    /* A reused frontend source still needs its first visible presentation. */
    SDL_AtomicSet(&r.refresh,1);
}
void gp_render_startup_movie(int active){startup_movie=!!active;}
void gp_render_hud_intensity(unsigned percent){hud_intensity=(percent>100?100:percent)*.02f;}
static int crt_open(void);
static void crt_close(void);
static void crt_begin(gp_render_phase phase);
static void crt_hint_skip(void);
static int crt_compose(int source_changed);
static int crt_output_changed(void);
static void crt_presented(void);
static int crt_animation_pending(void);

/* The event watch can run on SDL's event thread. It never touches GL or game
 * state; a restored/exposed/focused window requests one ordinary presentation. */
static int refresh_event(void *unused,SDL_Event *event){
    (void)unused;
    bloom_input_event(event);
    if((event->type==SDL_KEYDOWN&&(event->key.keysym.scancode==SDL_SCANCODE_ESCAPE||event->key.keysym.scancode==SDL_SCANCODE_RETURN))||event->type==SDL_MOUSEBUTTONDOWN)crt_hint_skip();
    if(event->type==SDL_WINDOWEVENT&&event->window.windowID==r.window_id){
        switch(event->window.event){
        case SDL_WINDOWEVENT_EXPOSED:case SDL_WINDOWEVENT_SHOWN:
        case SDL_WINDOWEVENT_RESTORED:case SDL_WINDOWEVENT_SIZE_CHANGED:
        case SDL_WINDOWEVENT_FOCUS_GAINED:case SDL_WINDOWEVENT_FOCUS_LOST:
            SDL_AtomicSet(&r.refresh,1);break;
        default:break;
        }
    }
    return 1;
}

static int fail(const char *format,...){
    va_list args;va_start(args,format);vsnprintf(r.error,sizeof r.error,format,args);va_end(args);
    fprintf(stderr,"[native-render] %s\n",r.error);return 0;
}
const char *gp_render_error(void){return r.error;}
static int owner(void){return r.context && SDL_ThreadID()==r.thread ? 1 : fail("Renderer accessed without its owning GL context/thread");}
/* While the render thread records (render_queue.inc), the check runs there
 * and an error is reported at the next synchronisation point. */
static int queue_active(void);
static int queue_check_gl(const char *where);
static int check_gl(const char *where){if(queue_active())return queue_check_gl(where);GLenum error=gl_GetError();return error==GL_NO_ERROR ? 1 : fail("OpenGL error 0x%x at %s",error,where);}
/* Allocations whose failure selects a fallback check at once, also while the
 * render thread records (gl_GetError is then a waiting call), so the fallback
 * is the same as without the thread. */
static int q_error_report(void);
static int check_gl_now(const char *where){
    if(queue_active()&&!q_error_report())return 0;
    GLenum error=gl_GetError();return error==GL_NO_ERROR ? 1 : fail("OpenGL error 0x%x at %s",error,where);
}
static int extension(const char *name){GLint n=0;gl_GetIntegerv(GL_NUM_EXTENSIONS,&n);for(GLint i=0;i<n;i++)if(!strcmp((const char*)gl_GetStringi(GL_EXTENSIONS,(GLuint)i),name))return 1;return 0;}
/* A name is a reservation until first bind. glIsTexture cannot validate it. */
static int new_texture_name(GLuint *name,const char *purpose){
    *name=0;
    gl_GenTextures(1,name);
    return *name!=0 || fail("No texture name for %s",purpose);
}
static void drop_target(target *t){
    if(t->depth){if(t->depth_texture)gl_DeleteTextures(1,&t->depth);else gl_DeleteRenderbuffers(1,&t->depth);}
    if(t->colour){if(t->colour_texture)gl_DeleteTextures(1,&t->colour);else gl_DeleteRenderbuffers(1,&t->colour);}
    if(t->framebuffer)gl_DeleteFramebuffers(1,&t->framebuffer);
    memset(t,0,sizeof *t);
}
static int full_gl32;
static int smoke_requested(void){if(!full_gl32)return 0;const char *v=getenv("GP_RENDER_SMOKE");return v&&!strcmp(v,"1");}
static int make_target(target *t,int width,int height,int samples,int sampled_colour,int sampled_depth){
    static uint64_t generation;
    if(t->framebuffer && t->width==width && t->height==height && t->samples==samples &&
       t->colour_texture==(samples?smoke_requested():!!sampled_colour) &&
       t->depth_texture==(samples?smoke_requested():!!sampled_depth))return 1;
    drop_target(t);gl_GenFramebuffers(1,&t->framebuffer);gl_BindFramebuffer(GL_FRAMEBUFFER,t->framebuffer);
    GLuint *attachments[]={&t->colour,&t->depth};GLenum formats[]={GL_RGB8,GL_DEPTH24_STENCIL8};
    for(int i=0;i<2;i++){
        if(samples&&smoke_requested()){
            if(!new_texture_name(attachments[i],"multisample attachment")){drop_target(t);return 0;}
            if(i)t->depth_texture=1;else t->colour_texture=1;
            gl_BindTexture(GL_TEXTURE_2D_MULTISAMPLE,*attachments[i]);
            gl_TexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE,samples,formats[i],width,height,GL_TRUE);
            GLint actual=0;gl_GetTexLevelParameteriv(GL_TEXTURE_2D_MULTISAMPLE,0,GL_TEXTURE_SAMPLES,&actual);
            if(actual!=samples){drop_target(t);return fail("Requested %d samples but driver allocated %d; refusing silent AA change",samples,actual);}
            gl_FramebufferTexture2D(GL_FRAMEBUFFER,i?GL_DEPTH_STENCIL_ATTACHMENT:GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D_MULTISAMPLE,*attachments[i],0);
            continue;
        }
        if(i==1 && !samples && sampled_depth){
            // The shutter reads world depth while its velocity FBO is bound.
            // The same D24S8 storage continues to serve stencil shadows.
            if(!new_texture_name(&t->depth,"scene depth")){drop_target(t);return 0;}
            t->depth_texture=1;
            shutter_texture(t->depth,GL_DEPTH24_STENCIL8,width,height);
            gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,t->depth,0);
            continue;
        }
        if(i==0&&!samples&&sampled_colour){
            if(!new_texture_name(&t->colour,"scene colour")){drop_target(t);return 0;}
            t->colour_texture=1;
            gl_ActiveTexture(GL_TEXTURE0);gl_BindTexture(GL_TEXTURE_2D,t->colour);
            gl_TexImage2D(GL_TEXTURE_2D,0,GL_RGB8,width,height,0,GL_RGB,GL_UNSIGNED_BYTE,NULL);
            gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t->colour,0);
            continue;
        }
        gl_GenRenderbuffers(1,attachments[i]);gl_BindRenderbuffer(GL_RENDERBUFFER,*attachments[i]);
        if(samples)gl_RenderbufferStorageMultisample(GL_RENDERBUFFER,samples,formats[i],width,height);
        else gl_RenderbufferStorage(GL_RENDERBUFFER,formats[i],width,height);
        GLint actual=0;gl_GetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&actual);
        if(actual!=samples){drop_target(t);return fail("Requested %d samples but driver allocated %d; refusing silent AA change",samples,actual);}
        gl_FramebufferRenderbuffer(GL_FRAMEBUFFER,i?GL_DEPTH_STENCIL_ATTACHMENT:GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,*attachments[i]);
    }
    if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){drop_target(t);return fail("Native RGB8/depth24-stencil8 framebuffer is incomplete");}
    t->width=width;t->height=height;t->samples=samples;t->generation=++generation;return check_gl_now("frame allocation");
}
static int valid_options(const gp_render_options *options){
    if(!options || (options->msaa!=0 && options->msaa!=2 && options->msaa!=4) ||
       options->filter<GP_RENDER_NEAREST || options->filter>GP_RENDER_SHARP_BILINEAR ||
       (options->anisotropy!=1 && options->anisotropy!=2 && options->anisotropy!=4 && options->anisotropy!=8 && options->anisotropy!=16) ||
       (options->filter==GP_RENDER_CRISP && !options->mipmaps) ||
       (options->smaa!=0&&options->smaa!=1) || (options->smaa&&options->msaa) ||
       options->aspect<GP_RENDER_ASPECT_AUTO || options->aspect>GP_RENDER_ASPECT_16_9 ||
       options->shadow_softness>512 || options->bloom_strength>100)
       return fail("Unsupported native render configuration");
    return 1;
}
#include "legacy_render.inc"
static void (*output_draw)(int,int);
static int (*output_refresh)(void);
void gp_render_output_hook(void (*draw)(int,int),int (*refresh)(void)){
    output_draw=draw;output_refresh=refresh;
}
static void output_swap(SDL_Window *window){
    if(output_draw){
        int width=0,height=0;
        SDL_GL_GetDrawableSize(window,&width,&height);
        if(width>0&&height>0)output_draw(width,height);
    }
    SDL_GL_SwapWindow(window);
}
#include "render_queue.inc"
int gp_render_configure(const gp_render_options *options){
    if(r.context)return fail("Configure native rendering before opening its window");
    if(!valid_options(options))return 0;
    if(legacy_mode&&options->smaa)return fail("SMAA requires the OpenGL 3.0 renderer");
    r.options=*options;r.configured=1;r.error[0]=0;bloom_controls_reset();
    return 1;
}
int gp_render_prepare_window(void){
    if(!r.configured || r.context || !(SDL_WasInit(SDL_INIT_VIDEO)&SDL_INIT_VIDEO))return fail("Prepare native GL after SDL video initialization and before window creation");
    const struct {SDL_GLattr attribute;int value;} attributes[]={
        {SDL_GL_CONTEXT_FLAGS,0},
        {SDL_GL_CONTEXT_MAJOR_VERSION,requested_version?requested_version/10:legacy_mode?1:3},
        {SDL_GL_CONTEXT_MINOR_VERSION,requested_version?requested_version%10:legacy_mode?4:2},
        {SDL_GL_CONTEXT_PROFILE_MASK,requested_version && requested_version<32?0:legacy_mode?(requested_version>=32?SDL_GL_CONTEXT_PROFILE_COMPATIBILITY:0):SDL_GL_CONTEXT_PROFILE_CORE},
        {SDL_GL_DEPTH_SIZE,legacy_mode?24:0},{SDL_GL_STENCIL_SIZE,legacy_mode&&(legacy_effects||legacy_stencil_requested)?8:0},
        {SDL_GL_RED_SIZE,8},{SDL_GL_GREEN_SIZE,8},{SDL_GL_BLUE_SIZE,8},
        {SDL_GL_DOUBLEBUFFER,1},{SDL_GL_MULTISAMPLEBUFFERS,legacy_mode&&r.options.msaa?1:0},{SDL_GL_MULTISAMPLESAMPLES,legacy_mode?(int)r.options.msaa:0}};
    for(size_t i=0;i<sizeof attributes/sizeof *attributes;i++)if(SDL_GL_SetAttribute(attributes[i].attribute,attributes[i].value))return fail("SDL GL attribute %d: %s",attributes[i].attribute,SDL_GetError());
    return 1;
}
static void link_program(GLuint program){
    gl_BindAttribLocation(program,0,"position");gl_BindAttribLocation(program,0,"point");
    gl_BindAttribLocation(program,1,"uv");gl_BindAttribLocation(program,1,"screen");
    gl_BindAttribLocation(program,2,"colour");
    gl_BindFragDataLocation(program,0,"output_colour");gl_BindFragDataLocation(program,0,"colour");
    gl_BindFragDataLocation(program,0,"mask");
    gl_BindFragDataLocation(program,1,"output_emission");gl_BindFragDataLocation(program,1,"emission");
    gl_LinkProgram(program);
}
/* The scene program's uniforms, looked up again when the surface program
 * replaces it (surface_pass.inc). */
static void scene_uniforms(void){
    haze_mode_uniform=gl_GetUniformLocation(r.program,"haze_mode");haze_reveal_uniform=gl_GetUniformLocation(r.program,"haze_reveal");
    r.size_uniform=gl_GetUniformLocation(r.program,"logical_size");r.cutout_uniform=gl_GetUniformLocation(r.program,"cutout");r.fog_uniform=gl_GetUniformLocation(r.program,"fog");
    emission_uniform=gl_GetUniformLocation(r.program,"emission_gain");
    ui_emission_uniform=gl_GetUniformLocation(r.program,"ui_emission");
    emission_mask_uniform=gl_GetUniformLocation(r.program,"emission_mask");
    gl_UseProgram(r.program);gl_Uniform1i(emission_mask_uniform,1);
    r.hud_uniform=gl_GetUniformLocation(r.program,"hud_extent");
    r.hud_aa_uniform=gl_GetUniformLocation(r.program,"hud_aa");
    r.hud_gain_uniform=gl_GetUniformLocation(r.program,"hud_gain");
    r.flat_uniform=gl_GetUniformLocation(r.program,"flat_shading");r.affine_uniform=gl_GetUniformLocation(r.program,"affine_texture");
}
static GLuint shader(GLenum type,const char *source){
    GLuint result=gl_CreateShader(type);gl_ShaderSource(result,1,&source,NULL);gl_CompileShader(result);
    GLint ok;gl_GetShaderiv(result,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[1024];gl_GetShaderInfoLog(result,sizeof log,NULL,log);fail("Shader compile: %s",log);gl_DeleteShader(result);return 0;}
    return result;
}
int gp_render_open(void *sdl_window){
    if(!r.configured || r.context || !sdl_window)return fail("Native renderer needs configuration and an unused SDL GL window");
    r.window=sdl_window;r.context=SDL_GL_CreateContext(r.window);r.thread=SDL_ThreadID();
    if(!r.context)return fail("Requested OpenGL context could not be created: %s; select OpenGLVersion=auto or a supported version",SDL_GetError());
    const GLubyte *(APIENTRY *version_string)(GLenum)=NULL;
    *(void **)(&version_string)=gp_gl_get_proc("glGetString");
    const char *actual=version_string?(const char*)version_string(GL_VERSION):"unknown";
    version_report(actual?actual:"unknown",version_string?(const char *)version_string(GL_VENDOR):NULL,
                   version_string?(const char *)version_string(GL_RENDERER):NULL);
    int actual_major=0,actual_minor=0;if(actual)sscanf(actual,"%d.%d",&actual_major,&actual_minor);
    if(requested_version && actual_major*10+actual_minor<requested_version){fail("Requested OpenGL %d.%d, received %s",requested_version/10,requested_version%10,actual?actual:"unknown");goto error;}
    full_gl32=(!requested_version || requested_version>=32) && actual_major*10+actual_minor>=32;
    memset(&perf,0,sizeof perf);
    const char *batch_option=getenv("GP_RENDER_BATCH");
    batch.enabled=!(batch_option && !strcmp(batch_option,"0"));
    batch.error=0;batch.vertex_count=batch.index_count=0;
    const char *stream_option=getenv("GP_RENDER_STREAM");
    stream.enabled=!(stream_option&&!strcmp(stream_option,"0"));
    stream.vertex_count=stream.index_count=stream.command_count=0;
    const char *perf_option=getenv("GP_RENDER_PERF");
    perf.enabled=perf_option && !strcmp(perf_option,"1");
    if(perf.enabled)perf.frequency=SDL_GetPerformanceFrequency();
    memset(&parts,0,sizeof parts);
    const char *parts_option=getenv("GP_FRAME_PARTS");
    if(parts_option&&*parts_option&&strcmp(parts_option,"off")){
        parts.mode=!strcmp(parts_option,"finish")?2:!strcmp(parts_option,"cpu")?1:0;
        if(!parts.mode)fprintf(stderr,"[render] GP_FRAME_PARTS accepts off, cpu or finish; using off\n");
        else{parts_calibrate();fprintf(stderr,"[render] Frame parts: %s; one clock read costs %.0f ns\n",parts.mode==2?"finish (waits for the GPU before each present)":"cpu",
            parts.read_ticks*1e9/(double)SDL_GetPerformanceFrequency());}
    }
#define LOAD(result,name,args) do { *(void **)(&gl_##name)=gp_gl_get_proc("gl" #name); if(!gl_##name&&!legacy_mode){fail("Required GL function missing: gl" #name);goto error;} } while(0);
    GL_FUNCTIONS(LOAD)
    if(!legacy_mode && full_gl32){GL32_FUNCTIONS(LOAD)}
#undef LOAD
    surface_options();
    if(legacy_mode){if(legacy_open()){gpu_frames_open(actual_major*10+actual_minor);queue_start();return 1;}goto error;}
    snprintf(r.info.vendor,sizeof r.info.vendor,"%s",gl_GetString(GL_VENDOR));
    snprintf(r.info.renderer,sizeof r.info.renderer,"%s",gl_GetString(GL_RENDERER));
    snprintf(r.info.version,sizeof r.info.version,"%s",gl_GetString(GL_VERSION));
    GLint major=0,minor=0,profile=0;gl_GetIntegerv(GL_MAJOR_VERSION,&major);gl_GetIntegerv(GL_MINOR_VERSION,&minor);if(actual_major*10+actual_minor>=32)gl_GetIntegerv(GL_CONTEXT_PROFILE_MASK,&profile);
    if(major<3 || (full_gl32 && !(profile&GL_CONTEXT_CORE_PROFILE_BIT))){
        fail("Native renderer requires OpenGL 3.0, or a core profile on 3.2+; received %d.%d profile 0x%x",major,minor,profile);goto error;
    }
    r.has_anisotropy=extension("GL_EXT_texture_filter_anisotropic") || extension("GL_ARB_texture_filter_anisotropic");
    r.max_anisotropy=1;if(r.has_anisotropy)gl_GetFloatv(0x84ff,&r.max_anisotropy);
    if(r.options.anisotropy>1 && (!r.has_anisotropy || r.options.anisotropy>r.max_anisotropy)){fail("Requested anisotropy is unsupported");goto error;}
    if(SDL_GL_SetSwapInterval(r.options.vsync?1:0)!=0 && r.options.vsync){fail("Requested VSync could not be selected: %s",SDL_GetError());goto error;}
    const char *vertex="#version 130\ninvariant gl_Position;in vec4 position;in vec2 uv;in vec4 colour;uniform vec2 logical_size;out vec2 texcoord;noperspective out vec2 affinecoord;out vec4 tint;flat out vec4 flat_tint;void main(){float w=1.0/position.w;vec2 ndc=vec2(position.x/logical_size.x*2.0-1.0,1.0-position.y/logical_size.y*2.0);gl_Position=vec4(ndc*w,(position.z*2.0-1.0)*w,w);texcoord=uv;affinecoord=uv;tint=colour;flat_tint=colour;}";
    const char *fragment="#version 130\n" GP_HAZE_GLSL "uniform int haze_mode;\nin vec2 texcoord;noperspective in vec2 affinecoord;in vec4 tint;flat in vec4 flat_tint;\nuniform int flat_shading;uniform int affine_texture;uniform sampler2D image;uniform int cutout;uniform vec4 fog;\n" GP_HUD_GLSL "out vec4 output_colour;out vec4 output_emission;uniform float emission_gain;uniform int ui_emission;uniform sampler2D emission_mask;\nvoid main(){\n output_emission=vec4(0); if(hud_extent.x>0.0){\n  vec2 p=affinecoord,edge=hud_edge(p);output_colour=hud_colour(p,tint,edge);\n  output_emission=vec4(tint.rgb*edge.x*edge.y*emission_gain*smoothstep(.25,.8,max(tint.r,max(tint.g,tint.b))),edge.x*edge.y*tint.a);return;\n }\n vec4 texel=texture(image,affine_texture!=0?affinecoord:texcoord);\n if(cutout!=0&&texel.a<0.5)discard;\n vec4 c=texel*(flat_shading!=0?flat_tint:tint);vec2 hf=haze_mode!=0?haze_factors(gl_FragCoord.xy,gl_FragCoord.w):vec2(1,0);float ht=hf.x;vec3 base=mix(fog.rgb,c.rgb,fog.a);output_colour=vec4(haze_mode==1?base*ht+haze_added(gl_FragCoord.xy,hf.y):base*ht,c.a);output_emission=vec4(0,0,0,c.a);if(emission_gain>0.0){float peak=max(texel.r,max(texel.g,texel.b));float gate=ui_emission!=0?smoothstep(.25,.8,max(c.r,max(c.g,c.b)))*smoothstep(.55,.95,texel.a):smoothstep(.016,.12,peak);output_emission.rgb=c.rgb*gate*fog.a*ht*emission_gain*texture(emission_mask,affine_texture!=0?affinecoord:texcoord).r;}\n}";
    GLuint vs=shader(GL_VERTEX_SHADER,vertex),fs=shader(GL_FRAGMENT_SHADER,fragment);
    if(!vs || !fs){if(vs)gl_DeleteShader(vs);if(fs)gl_DeleteShader(fs);goto error;}
    r.program=gl_CreateProgram();gl_AttachShader(r.program,vs);gl_AttachShader(r.program,fs);link_program(r.program);
    gl_DeleteShader(vs);gl_DeleteShader(fs);GLint ok;gl_GetProgramiv(r.program,GL_LINK_STATUS,&ok);
    if(!ok){char log[1024];gl_GetProgramInfoLog(r.program,sizeof log,NULL,log);fail("Shader link: %s",log);goto error;}
    scene_uniforms();
    if(full_gl32)gl_ProvokingVertex(GL_FIRST_VERTEX_CONVENTION);
    gl_UseProgram(r.program);gl_Uniform1i(gl_GetUniformLocation(r.program,"image"),0);
    surface_open(vertex,fragment);
    timer_open(actual_major*10+actual_minor);
    gl_GenVertexArrays(1,&r.vao);gl_BindVertexArray(r.vao);gl_GenBuffers(1,&r.packet_buffer);
    gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);gl_BindBuffer(GL_ELEMENT_ARRAY_BUFFER,r.packet_buffer);
    gl_EnableVertexAttribArray(0);gl_VertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,sizeof(gp_render_vertex),(void*)offsetof(gp_render_vertex,x));
    gl_EnableVertexAttribArray(1);gl_VertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(gp_render_vertex),(void*)offsetof(gp_render_vertex,u));
    gl_EnableVertexAttribArray(2);gl_VertexAttribPointer(2,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(gp_render_vertex),(void*)offsetof(gp_render_vertex,rgba));
    uint8_t white[]={255,255,255,255};if(!new_texture_name(&r.white,"white fallback"))goto error;
    gl_BindTexture(GL_TEXTURE_2D,r.white);
    gl_TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,white);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    gl_Disable(GL_DITHER);gl_Disable(GL_FRAMEBUFFER_SRGB);gl_Disable(GL_CULL_FACE);
    fprintf(stderr,"[native-render] Direct OpenGL %s; %s; RGB8/depth24-stencil8; requested gameplay samples %u\n",r.info.version,r.info.renderer,r.options.msaa);
    if(r.options.smaa){if(!gp_smaa_open(r.error,sizeof r.error))goto error;r.smaa_opened=1;}
    r.frontend=gp_frontend_cache_create();
    if(!r.frontend){fail("Cannot allocate native frontend cache");goto error;}
    if(!crt_open()||!check_gl("initialization"))goto error;
    r.window_id=SDL_GetWindowID(r.window);r.frontend_reused=0;bloom_input_open();
    SDL_AtomicSet(&r.refresh,1);SDL_AddEventWatch(refresh_event,NULL);r.event_watch=1;
    gpu_frames_open(actual_major*10+actual_minor);
    queue_start();
    return 1;
error:
    gp_render_close();return 0;
}
static void stencil_close(void);
static void cockpit_close(void);
static void smoke_close(void);
void gp_render_close(void){
    startup_pending=startup_movie=0;
    if(!r.context)return;
    if(SDL_ThreadID()!=r.thread){fail("Native renderer must close on its owning thread");return;}
    queue_stop();gpu_frames_close();timer_close();
    if(r.frame_open)flush_draws();
    free(world_effects.bytes);memset(&world_effects,0,sizeof world_effects);
    if(r.event_watch){SDL_DelEventWatch(refresh_event,NULL);r.event_watch=0;}
    if(!legacy_mode){
    crt_close();
    gp_smaa_close();r.smaa_opened=0;
    stencil_close();
    cockpit_close();
    smoke_close();
    shutter_close();
    fx_light_close();
    bloom_close();
    }
    haze_close();
    if(gl_DeleteFramebuffers){drop_target(&r.resolved);drop_target(&r.multisample);}
    if(gl_DeleteTextures){for(unsigned i=1;i<GP_RENDER_TEXTURE_CAPACITY;i++)if(r.textures[i].object){gl_DeleteTextures(1,&r.textures[i].object);if(r.textures[i].emission_mask)gl_DeleteTextures(1,&r.textures[i].emission_mask);r.textures[i].emission_mask=0;if(r.textures[i].lit_mask)gl_DeleteTextures(1,&r.textures[i].lit_mask);r.textures[i].lit_mask=0;r.textures[i].emission_gain=0;r.textures[i].surface_class=0;free(r.textures[i].hud_glyphs);r.textures[i].hud_glyphs=NULL;r.textures[i].hud_glyph_count=0;r.textures[i].object=0;}if(r.white)gl_DeleteTextures(1,&r.white);}
    surface_close();
    if(r.program && gl_DeleteProgram)gl_DeleteProgram(r.program);
    if(legacy_hud_program && gl_DeleteProgram)gl_DeleteProgram(legacy_hud_program);
    legacy_hud_program=legacy_bound_program=0;legacy_hud_cached=0;
    if(r.vao && gl_DeleteVertexArrays)gl_DeleteVertexArrays(1,&r.vao);
    if(gl_DeleteBuffers&&r.packet_buffer)gl_DeleteBuffers(1,&r.packet_buffer);
    free(r.packet_bytes);r.packet_bytes=NULL;r.packet_capacity=0;
    gp_frontend_cache_destroy(r.frontend);r.frontend=NULL;
    free(legacy_array);legacy_array=NULL;
    SDL_GL_DeleteContext(r.context);r.context=NULL;r.window=NULL;r.program=r.vao=r.packet_buffer=r.white=0;r.frame_open=r.ready=0;
    batch.vertex_count=batch.index_count=0;batch.error=0;
    stream.vertex_count=stream.index_count=stream.command_count=0;
}
void gp_render_fit_view(int width,int height,gp_render_phase phase,int *x,int *y,int *w,int *h){
    *x=*y=0;*w=width;*h=height;
    if(phase==GP_RENDER_FRONTEND){int units=width/4<height/3?width/4:height/3;*w=units*4;*h=units*3;*x=(width-*w)/2;*y=(height-*h)/2;}
    else if(phase==GP_RENDER_GAME && r.options.aspect!=GP_RENDER_ASPECT_AUTO){
        int numerator=r.options.aspect==GP_RENDER_ASPECT_4_3?4:16;
        int denominator=r.options.aspect==GP_RENDER_ASPECT_4_3?3:r.options.aspect==GP_RENDER_ASPECT_16_9?9:10;
        if((int64_t)width*denominator>(int64_t)height*numerator)*w=height*numerator/denominator;
        else *h=width*denominator/numerator;
        *x=(width-*w)/2;*y=(height-*h)/2;
    }
}
typedef struct {
    uint32_t primitive,texture;gp_render_material material;
    uint32_t vertices,indices;float visibility;uint8_t fog[3];
} frontend_command;
static int draw_packet(GLenum,const gp_render_material *,uint32_t,
    const gp_render_vertex *,size_t,const uint32_t *,size_t,float,const uint8_t *);
static int frontend_clear(void *context){
    (void)context;const GLenum colour=GL_COLOR_ATTACHMENT0;gl_DrawBuffers(1,&colour);gl_DepthMask(GL_TRUE);gl_ClearDepth(1);
    gl_ClearColor(r.clear_rgb[0],r.clear_rgb[1],r.clear_rgb[2],1);
    gl_Clear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    return check_gl("frontend clear");
}
static int frontend_draw(void *context,const void *bytes,size_t size){
    (void)context;frontend_command command;
    if(size<sizeof command)return fail("Truncated native frontend command");
    memcpy(&command,bytes,sizeof command);
    size_t vertex_bytes=(size_t)command.vertices*sizeof(gp_render_vertex);
    size_t index_bytes=(size_t)command.indices*sizeof(uint32_t);
    if(vertex_bytes>size-sizeof command||index_bytes!=size-sizeof command-vertex_bytes)
        return fail("Invalid native frontend command length");
    const gp_render_vertex *vertices=(const void *)((const uint8_t *)bytes+sizeof command);
    const uint32_t *indices=(const void *)((const uint8_t *)vertices+vertex_bytes);
    r.replaying=1;int ok=draw_packet(command.primitive,&command.material,command.texture,
        vertices,command.vertices,indices,command.indices,command.visibility,command.fog);
    r.replaying=0;return ok;
}
static int frontend_invalidate(void){
    return !r.frontend||gp_frontend_cache_invalidate(r.frontend);
}
static int render_begin(gp_render_phase phase,int logical_width,int logical_height,const float clear_rgb[3]);
int gp_render_begin(gp_render_phase phase,int logical_width,int logical_height,const float clear_rgb[3]){
#ifdef GP_LIGHT_PROBE
    if(phase==GP_RENDER_GAME)q_light_begin();else q_light.active=0;
#endif
    gp_render_part_span span=gp_render_part_open();
    int ok=render_begin(phase,logical_width,logical_height,clear_rgb);
    gp_render_part_close(GP_PART_BEGIN,span);
    return ok;
}
static int render_begin(gp_render_phase phase,int logical_width,int logical_height,const float clear_rgb[3]){
    surface_frame_begin(phase);
    if(legacy_mode){haze_reset();shutter_legacy_frame();return legacy_begin(phase,logical_width,logical_height,clear_rgb);}
    haze_reset();
    uint64_t perf_start=perf.enabled?SDL_GetPerformanceCounter():0;
    if(!owner())return 0;
    bloom_input_frame();
    shutter_begin();
    if(batch.error)return fail("Previous native batch submission failed");
    if(r.frame_open || batch.index_count || stream.command_count || (phase!=GP_RENDER_GAME && phase!=GP_RENDER_FRONTEND) || logical_width<=0 || logical_height<=0 || !clear_rgb)return fail("Invalid native frame boundary");
    for(int i=0;i<3;i++)if(!isfinite(clear_rgb[i]) || clear_rgb[i]<0 || clear_rgb[i]>1)return fail("Invalid clear colour");
    SDL_GL_GetDrawableSize(r.window,&r.info.drawable_width,&r.info.drawable_height);
    int width=r.info.drawable_width,height=r.info.drawable_height;
    if(width<=0 || height<=0)return fail("Drawable is empty");
    unsigned samples=phase==GP_RENDER_GAME?r.options.msaa:0;
    if(!make_target(&r.resolved,width,height,0,r.options.smaa||(phase==GP_RENDER_FRONTEND&&gp_render_crt_enabled()),!samples&&(gp_render_shutter_enabled()||gp_render_fx_lights_available())) || (samples && !make_target(&r.multisample,width,height,(int)samples,1,0)))return 0;
    r.info.samples=samples;r.info.logical_width=logical_width;r.info.logical_height=logical_height;
    gp_render_fit_view(width,height,phase,&r.info.x,&r.info.y,&r.info.width,&r.info.height);
    gl_BindFramebuffer(GL_FRAMEBUFFER,samples?r.multisample.framebuffer:r.resolved.framebuffer);
    memcpy(r.clear_rgb,clear_rgb,sizeof r.clear_rgb);surface_clear_colour(phase);
    gl_Viewport(0,0,width,height);
    gl_Viewport(r.info.x,height-r.info.y-r.info.height,r.info.width,r.info.height);
    gl_ActiveTexture(GL_TEXTURE0);gl_Disable(GL_SCISSOR_TEST);gl_Disable(GL_CULL_FACE);
    gl_UseProgram(r.program);gl_Uniform2f(r.size_uniform,(float)logical_width,(float)logical_height);
    r.frame_phase=phase;r.frame_open=1;r.ready=0;r.frontend_reused=0;
    crt_begin(phase);
    if(phase==GP_RENDER_FRONTEND){
        struct {int width,height,logical_width,logical_height;unsigned bloom;float clear[3];} key={0};
        key.bloom=bloom_cache_key();key.width=width;key.height=height;key.logical_width=logical_width;key.logical_height=logical_height;
        memcpy(key.clear,clear_rgb,sizeof key.clear);
        if(!gp_frontend_cache_begin(r.frontend,&key,sizeof key,frontend_clear,frontend_draw,NULL))return 0;
    }else if(!frontend_invalidate()||!frontend_clear(NULL))return 0;
    if(!bloom_begin())return 0;
    timer_world_begin(phase);
    int ok=check_gl("begin frame");
    if(ok && perf.enabled && phase==GP_RENDER_GAME){
        perf.frame_start=perf_start;
        perf.frame_draws=r.info.draw_calls;perf.frame_packets=r.info.submitted_packets;
        perf.frame_triangles=r.info.triangles;
        perf.draw_ticks=0;
        perf.previous_valid=0;perf.current_run=0;
        perf.frame_begin_ticks=SDL_GetPerformanceCounter()-perf_start;
    }
    return ok;
}
int gp_render_end(void){
    if(!owner())return 0;
    if(!r.frame_open)return fail("End without a native frame");
    if(!gp_render_world_effects_end())return 0;
    if(!flush_draws())return 0;
    if(!legacy_mode&&!timer_world_end())return 0; /* a frame without a world end (GP_SURFACE_TIMERS) */
    if(legacy_mode){
        if(legacy_scene_bound){gl_UseProgram(0);legacy_scene_bound=0;}
        r.frame_open=0;r.ready=1;r.info.submitted_frames++;return check_gl("legacy end");}
    uint64_t perf_start=perf.enabled?SDL_GetPerformanceCounter():0;
    if(r.frame_phase==GP_RENDER_FRONTEND){
        int reused=0;if(!gp_frontend_cache_end(r.frontend,&reused))return 0;
        r.frontend_reused=reused;
        if(reused)r.info.frontend_reused_frames++;
    }
    if(!bloom_frame_end(r.frontend_reused))return 0;
    if(r.info.samples){gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.multisample.framebuffer);gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,r.resolved.framebuffer);
        gl_BlitFramebuffer(0,0,r.info.drawable_width,r.info.drawable_height,0,0,r.info.drawable_width,r.info.drawable_height,GL_COLOR_BUFFER_BIT,GL_NEAREST);}
    r.present_framebuffer=r.resolved.framebuffer;
    if(r.frame_phase==GP_RENDER_GAME&&r.options.smaa){
        if(!gp_smaa_apply(r.resolved.colour,r.info.drawable_width,r.info.drawable_height,
            &r.present_framebuffer,r.error,sizeof r.error))return 0;
        gl_ActiveTexture(GL_TEXTURE0);
    }
    r.frame_open=0;r.ready=1;r.info.submitted_frames++;
    if(!crt_compose(!r.frontend_reused))return 0;
    int ok=check_gl("end frame");
#ifdef GP_LIGHT_PROBE
    q_light_end();
#endif
    if(ok && perf.enabled && r.frame_phase==GP_RENDER_GAME)
        perf.frame_end_ticks=SDL_GetPerformanceCounter()-perf_start;
    return ok;
}
static void (*present_hook)(const gp_render_present_sample *);
void gp_render_present_hook(void (*hook)(const gp_render_present_sample *)){present_hook=hook;}
static uint64_t present_clock(void){return present_hook?SDL_GetPerformanceCounter():0;}
static uint64_t previous_swap_end;
static void present_observed(gp_render_phase phase,int startup,uint64_t ready,uint64_t swap_begin){
    parts_presented();
    if(!present_hook)return;
    gp_render_present_sample sample={phase,startup,ready,swap_begin,SDL_GetPerformanceCounter(),0};
    sample.shown_previous=queue_previous_shown(previous_swap_end);previous_swap_end=sample.swap_end;
    present_hook(&sample);
}
void gp_render_present(void){
    if(!r.context || r.frame_open)return;
    if(startup_black()){
        if(!owner())return;
        uint64_t ready=present_clock();
        uint64_t now=SDL_GetTicks64(),last=r.info.last_present_ns/1000000u;
        if(r.info.presented_frames&&now-last<16)SDL_Delay((Uint32)(16-(now-last)));
        if(!legacy_mode)gl_BindFramebuffer(GL_FRAMEBUFFER,0);
        gl_Disable(GL_SCISSOR_TEST);gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        gl_ClearColor(0,0,0,1);gl_Clear(GL_COLOR_BUFFER_BIT);
        uint64_t swap=present_clock();
        queue_swap();r.ready=0;r.info.presented_frames++;
        r.info.last_present_phase=GP_RENDER_FRONTEND;r.info.last_present_ns=SDL_GetTicks64()*1000000u;
        present_observed(GP_RENDER_FRONTEND,1,ready,swap);
        return;
    }
    if(legacy_mode){
        if(!r.ready||!owner())return;
        parts_finish();
        uint64_t ready=present_clock();
        uint64_t now=SDL_GetTicks64(),last=r.info.last_present_ns/1000000u;
        if(r.info.presented_frames&&now-last<16)SDL_Delay((Uint32)(16-(now-last)));
        uint64_t swap=present_clock();
        queue_swap();r.ready=0;r.info.presented_frames++;
        r.info.last_present_phase=r.frame_phase;r.info.last_present_ns=SDL_GetTicks64()*1000000u;
        present_observed(r.frame_phase,0,ready,swap);return;
    }
    int animated=crt_animation_pending();
    if(!r.ready&&!animated)return;
    if(!owner())return;
    if(!r.ready){if(!crt_compose(0))return;r.ready=1;}
    uint64_t perf_present=perf.enabled?SDL_GetPerformanceCounter():0;
    uint64_t now=SDL_GetTicks64(),previous=r.info.last_present_ns/1000000u;
    int refresh=SDL_AtomicSet(&r.refresh,0);
    if(r.frame_phase==GP_RENDER_FRONTEND&&r.frontend_reused&&
       r.info.presented_frames&&r.info.last_present_phase==GP_RENDER_FRONTEND&&
       !animated&&!crt_output_changed()&&!refresh&&!(output_refresh&&output_refresh())&&now>=previous&&now-previous<1000){
        r.ready=0;r.info.frontend_skipped_presentations++;
        SDL_Delay(4);return;
    }
    parts_finish();
    uint64_t ready=present_clock();
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.present_framebuffer);gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
    gl_BlitFramebuffer(0,0,r.info.drawable_width,r.info.drawable_height,0,0,r.info.drawable_width,r.info.drawable_height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    if(!check_gl("presentation"))return;
    uint64_t perf_swap=perf.enabled?SDL_GetPerformanceCounter():0,swap=present_clock();
    queue_swap();crt_presented();r.ready=0;r.info.presented_frames++;
    r.info.last_present_phase=r.frame_phase;
    uint64_t ticks=SDL_GetTicks64();
    r.info.last_present_ns=ticks>UINT64_MAX/1000000u?UINT64_MAX:ticks*1000000u;
    if(perf.enabled && r.frame_phase==GP_RENDER_GAME){
        uint64_t finished=SDL_GetPerformanceCounter();
        /* The sampled frame includes engine work between begin and present. */
        perf_record(finished,perf_swap-perf_present,finished-perf_swap);
    }
    present_observed(r.frame_phase,0,ready,swap);
}
int gp_render_get_info(gp_render_info *out){if(!out || !r.context)return 0;*out=r.info;return 1;}
static GLuint texture_object(uint32_t handle){unsigned slot=handle&65535;return slot>0 && slot<GP_RENDER_TEXTURE_CAPACITY && r.textures[slot].generation==(handle>>16)?r.textures[slot].object:0;}
static int reject_texture(uint32_t handle){
    unsigned slot=handle&65535,expected=handle>>16;
    if(!handle)return fail("Missing native white texture");
    if(!slot||slot>=GP_RENDER_TEXTURE_CAPACITY)
        return fail("Unknown or stale native texture handle 0x%x (invalid slot %u)",handle,slot);
    unsigned current=r.textures[slot].generation;
    return fail("Unknown or stale native texture handle 0x%x (slot=%u expected=%u current=%u, %s)",
                handle,slot,expected,current,expected!=current?"generation mismatch":"missing GL object");
}
static int apply_draw_state(const gp_render_material *material,uint32_t texture,
                            float visibility,const uint8_t fog_rgb[3],const stream_command *previous){
    if(surface_smoke_program(material,texture))previous=NULL;
    const gp_render_material *last=previous?&previous->material:NULL;
    bloom_draw_state(material,texture,previous);
    haze_draw_state(material);
    if(!last || material->depth_test!=last->depth_test){
        if(material->depth_test){gl_Enable(GL_DEPTH_TEST);gl_DepthFunc(GL_LEQUAL);}
        else gl_Disable(GL_DEPTH_TEST);
    }
    if(!last || material->depth_write!=last->depth_write)
        gl_DepthMask(material->depth_write?GL_TRUE:GL_FALSE);
    if(!last || material->surface_decal!=last->surface_decal){
        if(material->surface_decal){gl_Enable(GL_POLYGON_OFFSET_FILL);gl_PolygonOffset(0.f,-1.f);}
        else gl_Disable(GL_POLYGON_OFFSET_FILL);
    }
    if(!last || material->blend!=last->blend){
        if(material->blend==GP_BLEND_OFF)gl_Disable(GL_BLEND);
        else {
            gl_Enable(GL_BLEND);
            GLenum source=material->blend==GP_BLEND_ONE_ONE?GL_ONE:GL_SRC_ALPHA;
            GLenum destination=material->blend==GP_BLEND_ALPHA?GL_ONE_MINUS_SRC_ALPHA:GL_ONE;
            if(material->blend==GP_BLEND_MODULATE2X){source=GL_DST_COLOR;destination=GL_SRC_COLOR;}
            gl_BlendFunc(source,destination);
        }
    }
    if(!last || material->hud_width!=last->hud_width || material->hud_height!=last->hud_height)
        gl_Uniform2f(r.hud_uniform,material->hud_width,material->hud_height);
    if(material->hud_width>0 && (!last || last->hud_width<=0 || material->hud_axis_x!=last->hud_axis_x || material->hud_axis_y!=last->hud_axis_y)){
        float aa[2];gp_hud_antialias(material->hud_axis_x,material->hud_axis_y,-material->hud_axis_y,material->hud_axis_x,
            r.info.logical_width,r.info.logical_height,r.info.width,r.info.height,aa);
        gl_Uniform2f(r.hud_aa_uniform,aa[0],aa[1]);
    }
    if(!last){float gain[4];gp_hud_gain(hud_intensity,gain);gl_Uniform4f(r.hud_gain_uniform,gain[0],gain[1],gain[2],gain[3]);}
    if(!last || material->cutout!=last->cutout)gl_Uniform1i(r.cutout_uniform,material->cutout);
    if(!last || material->flat_shading!=last->flat_shading)gl_Uniform1i(r.flat_uniform,material->flat_shading);
    if(!last || material->affine_texture!=last->affine_texture)gl_Uniform1i(r.affine_uniform,material->affine_texture);
    if(!previous || previous->visibility!=visibility || memcmp(previous->fog,fog_rgb,3))
        gl_Uniform4f(r.fog_uniform,fog_rgb[0]/255.f,fog_rgb[1]/255.f,fog_rgb[2]/255.f,visibility);
    if(!previous || previous->texture!=texture){
        GLuint object=texture?texture_object(texture):r.white;
        if(!object)return reject_texture(texture);
        gl_BindTexture(GL_TEXTURE_2D,object);
    }
    surface_draw_state(material,texture);
    return 1;
}
/* GL 3.0 uses the last vertex for flat colour. Cyclic order preserves
 * triangle winding and puts the OEM first vertex in that position. */
static void first_colour_last(uint32_t *indices,size_t n,GLenum primitive){
    size_t group=primitive==GL_LINES?2:3;
    for(size_t i=0;i<n;i+=group){
        uint32_t first=indices[i];indices[i]=indices[i+1];
        if(group==3)indices[i+1]=indices[i+2];
        indices[i+group-1]=first;
    }
}
static int upload_geometry(const gp_render_vertex *vertices,size_t vertex_count,
                           const uint32_t *indices,size_t index_count,GLenum rotate){
    if(vertex_count>SIZE_MAX/sizeof *vertices || index_count>SIZE_MAX/sizeof *indices)
        return fail("Native draw packet upload exceeds address space");
    size_t vertex_bytes=vertex_count*sizeof *vertices,index_bytes=index_count*sizeof *indices;
    if(vertex_bytes>SIZE_MAX-index_bytes || vertex_bytes+index_bytes>PTRDIFF_MAX)
        return fail("Native draw packet upload exceeds GL buffer size");
    size_t packet_size=vertex_bytes+index_bytes;
    if(packet_size>r.packet_capacity){
        size_t capacity=r.packet_capacity?r.packet_capacity:4096;
        while(capacity<packet_size)capacity=capacity>SIZE_MAX/2?packet_size:capacity*2;
        uint8_t *bytes=realloc(r.packet_bytes,capacity);
        if(!bytes)return fail("Cannot allocate native draw packet upload");
        r.packet_bytes=bytes;r.packet_capacity=capacity;
    }
    memcpy(r.packet_bytes,vertices,vertex_bytes);
    memcpy(r.packet_bytes+vertex_bytes,indices,index_bytes);
    if(rotate)first_colour_last((uint32_t *)(r.packet_bytes+vertex_bytes),index_count,rotate);
    gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);
    gl_BufferData(GL_ARRAY_BUFFER,(GLsizeiptr)packet_size,r.packet_bytes,GL_STREAM_DRAW);
    gl_BindVertexArray(r.vao);
    return check_gl("geometry stream upload");
}
#include "flight_shutter.inc"
#include "bloom_pass.inc"
#include "fx_light_pass.inc"
#include "haze_pass.inc"
#include "legacy_haze.inc"
#include "smoke_pass.inc"
#include "surface_pass.inc"
static int flush_stream_now(void);
static int flush_stream(void){uint64_t t=draw_enter();int ok=flush_stream_now();draw_leave(t);return ok;}
static int flush_stream_now(void){
    if(batch.error)return 0;
    if(!stream.command_count)return 1;
    uint64_t started=perf.enabled&&r.frame_phase==GP_RENDER_GAME?SDL_GetPerformanceCounter():0;
    int ok=upload_geometry(stream.vertices,stream.vertex_count,stream.indices,stream.index_count,0);
    size_t vertex_bytes=stream.vertex_count*sizeof *stream.vertices;
    /* Only consecutive ordinary commands share state. Other passes own their GL bindings. */
    const stream_command *previous=NULL;
    for(size_t i=0;ok&&i<stream.command_count;i++){
        const stream_command *c=&stream.commands[i];
        if(smoke_eligible(c)){
            size_t end=i+1;
            while(end<stream.command_count&&smoke_eligible(&stream.commands[end]))end++;
            ok=smoke_run(c,end-i,stream.vertices,stream.vertex_count,stream.indices,vertex_bytes);
            previous=NULL;i=end-1;continue;
        }
        if(!apply_draw_state(&c->material,c->texture,c->visibility,c->fog,previous)){ok=0;break;}
        previous=c;
        gl_DrawElements(c->primitive,(GLsizei)c->index_count,GL_UNSIGNED_INT,
            (const void *)(uintptr_t)(vertex_bytes+c->first_index*sizeof(uint32_t)));
        r.info.draw_calls++;
    }
    if(ok)ok=check_gl("ordered draw stream");
    stream.vertex_count=stream.index_count=stream.command_count=0;
    if(!ok)batch.error=1;
    if(started)perf.draw_ticks+=SDL_GetPerformanceCounter()-started;
    return ok;
}
static int submit_gpu_now(GLenum primitive,const gp_render_material *material,uint32_t texture,
                          const gp_render_vertex *vertices,size_t vertex_count,
                          const uint32_t *indices,size_t index_count,float visibility,
                          const uint8_t fog_rgb[3]);
static int submit_gpu(GLenum primitive,const gp_render_material *material,uint32_t texture,
                      const gp_render_vertex *vertices,size_t vertex_count,
                      const uint32_t *indices,size_t index_count,float visibility,
                      const uint8_t fog_rgb[3]){
    uint64_t t=draw_enter();
    int ok=submit_gpu_now(primitive,material,texture,vertices,vertex_count,indices,index_count,visibility,fog_rgb);
    draw_leave(t);return ok;
}
static int submit_gpu_now(GLenum primitive,const gp_render_material *material,uint32_t texture,
                          const gp_render_vertex *vertices,size_t vertex_count,
                          const uint32_t *indices,size_t index_count,float visibility,
                          const uint8_t fog_rgb[3]){
    if(legacy_mode)return legacy_draw(primitive,material,texture,vertices,indices,index_count,visibility,fog_rgb);
    bloom_note(material,texture,vertices,vertex_count,visibility);
    if(stream.enabled&&r.frame_phase==GP_RENDER_GAME&&
       vertex_count<=GP_STREAM_VERTICES&&index_count<=GP_STREAM_INDICES){
        if(stream.command_count==GP_STREAM_COMMANDS||
           vertex_count>GP_STREAM_VERTICES-stream.vertex_count||
           index_count>GP_STREAM_INDICES-stream.index_count){
            if(!flush_stream())return 0;
        }
        size_t base=stream.vertex_count;
        memcpy(stream.vertices+base,vertices,vertex_count*sizeof *vertices);
        for(size_t i=0;i<index_count;i++)stream.indices[stream.index_count+i]=indices[i]+(uint32_t)base;
        if(!full_gl32 && material->flat_shading)first_colour_last(stream.indices+stream.index_count,index_count,primitive);
        stream_command *c=&stream.commands[stream.command_count++];
        *c=(stream_command){primitive,texture,*material,stream.index_count,index_count,visibility,{0,0,0}};
        memcpy(c->fog,fog_rgb,3);
        stream.vertex_count+=vertex_count;stream.index_count+=index_count;
        return 1;
    }
    if(!flush_stream())return 0;
    uint64_t started=perf.enabled&&r.frame_phase==GP_RENDER_GAME?SDL_GetPerformanceCounter():0;
    int ok=upload_geometry(vertices,vertex_count,indices,index_count,!full_gl32 && material->flat_shading?primitive:0);
    stream_command command={primitive,texture,*material,0,index_count,visibility,{0,0,0}};
    memcpy(command.fog,fog_rgb,3);
    if(ok&&smoke_eligible(&command)){
        ok=smoke_run(&command,1,vertices,vertex_count,indices,vertex_count*sizeof *vertices);
        if(started)perf.draw_ticks+=SDL_GetPerformanceCounter()-started;
        return ok;
    }
    if(ok)ok=apply_draw_state(material,texture,visibility,fog_rgb,NULL);
    if(ok){
        gl_DrawElements(primitive,(GLsizei)index_count,GL_UNSIGNED_INT,
            (const void *)(uintptr_t)(vertex_count*sizeof *vertices));
        r.info.draw_calls++;
        ok=check_gl("draw batch");
    }
    if(started)perf.draw_ticks+=SDL_GetPerformanceCounter()-started;
    return ok;
}
static int flush_batch(void){
    if(batch.error)return 0;
    if(!batch.index_count)return 1;
    int ok=submit_gpu(batch.primitive,&batch.material,batch.texture,batch.vertices,
        batch.vertex_count,batch.indices,batch.index_count,batch.visibility,batch.fog);
    batch.vertex_count=batch.index_count=0;
    if(!ok)batch.error=1;
    return ok;
}
#include "world_effects.inc"
#include "hud_geometry.h"
static int hud_enabled,hud_scope;
#include "hud_layout.inc"
void gp_render_hud_configure(int enabled){hud_enabled=!!enabled;hud_scope=0;legacy_hud=!!enabled;}
void gp_render_hud_scope(int enabled){hud_scope=hud_enabled&&enabled;}
static int scoped_draw_suppression;
static float scoped_draw_opacity=1;
void gp_render_draw_opacity(float opacity){scoped_draw_opacity=fmaxf(0,fminf(1,opacity));}
static unsigned scoped_suppressed_packets;
void gp_render_suppress_draws(int enabled){
    if(!!enabled!=scoped_draw_suppression && r.frame_open)flush_draws();
    scoped_draw_suppression=!!enabled;if(enabled)scoped_suppressed_packets=0;
}
unsigned gp_render_suppressed_draws(void){return scoped_suppressed_packets;}
static gp_render_suppressed_observer suppressed_observer;
void gp_render_observe_suppressed(gp_render_suppressed_observer observer){suppressed_observer=observer;}
static gp_render_tagged_hook tagged_hook;
void gp_render_tagged_draws(gp_render_tagged_hook hook){tagged_hook=hook;}
#include "ground_textures.inc"
#include "fx_art.inc"
/* Preserve both kinds of shading in the same draw. Only the private
 * batch copy is tagged. Original vertices and CPU observers keep positive W. */
static void mark_flat_faces(size_t start,size_t nv,size_t first,size_t ni){
    for(size_t i=start;i<start+nv;i++)batch.vertices[i].reciprocal_w=-batch.vertices[i].reciprocal_w;
    if(!full_gl32)first_colour_last(batch.indices+first,ni,batch.primitive);
}
static int previous_corner_override;
static int merge_corner_split(GLenum primitive,uint32_t tex,const gp_render_material *m,
                               float visibility,const uint8_t fog[3],size_t nv,size_t ni){
    if(!surface.lamps||!batch.index_count||batch.primitive!=primitive||batch.texture!=tex||
       batch.material.flat_shading==m->flat_shading||(!previous_corner_override&&!surface.corners)||
       nv>GP_BATCH_VERTICES-batch.vertex_count||ni>GP_BATCH_INDICES-batch.index_count||
       memcmp(&batch.visibility,&visibility,sizeof visibility)||memcmp(batch.fog,fog,3))return 0;
    gp_render_material before=*m;
    before.flat_shading=batch.material.flat_shading;
    if(!same_material(&batch.material,&before))return 0;
    if(!surface.active||!surface_mixed_program()||primitive!=GL_TRIANGLES){
        surface.corner_splits++;
        return 0;
    }
    if(batch.material.flat_shading){
        mark_flat_faces(0,batch.vertex_count,0,batch.index_count);
        batch.material.flat_shading=0;
        previous_corner_override=1;
    }
    return 1;
}
static int draw_packet_substituted(GLenum primitive,const gp_render_material *material,uint32_t texture,const gp_render_vertex *vertices,size_t vertex_count,const uint32_t *indices,size_t index_count,float visibility,const uint8_t fog_rgb[3]);
static int dome_lattice_scope;
void gp_render_dome_scope(int enabled){dome_lattice_scope=!!enabled;}
/* Mark the scope's additive world draws as lattice, for the reveal fade
 * (haze_draw_state). Every route that takes engine faces must pass here: the
 * scope's panels arrive as packets, or as fans while the map light is on. */
static const gp_render_material *lattice_material(const gp_render_material *material,gp_render_material *lattice,uint32_t texture){
    if(!dome_lattice_scope||!material||!material->world_haze||material->depth_write||
       (material->blend!=GP_BLEND_ONE_ONE&&material->blend!=GP_BLEND_ALPHA_ONE))return material;
    *lattice=*material;lattice->dome_lattice=1;
    if(getenv("GP_HAZE_TRACE")){static unsigned traces;
        if(traces++<4)fprintf(stderr,"[haze-lattice] texture=0x%x blend=%d depth_test=%d depth_write=%d world_haze=%d queued=%d\n",
            texture,material->blend,material->depth_test,material->depth_write,material->world_haze,world_effects.active&&material->depth_test);}
    return lattice;
}
static int draw_packet(GLenum primitive,const gp_render_material *material,uint32_t texture,const gp_render_vertex *vertices,size_t vertex_count,const uint32_t *indices,size_t index_count,float visibility,const uint8_t fog_rgb[3]){
    gp_render_material lattice;
    return draw_packet_substituted(primitive,lattice_material(material,&lattice,texture),ground_substitute(texture),vertices,vertex_count,indices,index_count,visibility,fog_rgb);
}
static int draw_packet_substituted(GLenum primitive,const gp_render_material *material,uint32_t texture,const gp_render_vertex *vertices,size_t vertex_count,const uint32_t *indices,size_t index_count,float visibility,const uint8_t fog_rgb[3]){
    if(haze.active&&haze.legacy&&!original_haze)return 1; /* Original horizon state changes still execute. */
    if(!owner())return 0;
    if(batch.error)return fail("Previous native batch submission failed");
    if(!isfinite(visibility) || visibility<0 || visibility>1 || !fog_rgb)return fail("Invalid native fog material");
    if(!r.frame_open || !material || material->blend<GP_BLEND_OFF || material->blend>GP_BLEND_MODULATE2X ||
       (material->depth_test!=0 && material->depth_test!=1) ||
       (material->depth_write!=0 && material->depth_write!=1) ||
       (material->cutout!=0 && material->cutout!=1) ||
       (material->surface_decal!=0 && material->surface_decal!=1) ||
       !isfinite(material->ui_emission_gain) || material->ui_emission_gain<0 || material->ui_emission_gain>1 ||
       !isfinite(material->emission_gain) || material->emission_gain<0 || material->emission_gain>GP_RENDER_EMISSION_MAX ||
       !vertices || !indices || vertex_count<(primitive==GL_LINES?2:3) || vertex_count>1048576 ||
       !index_count || index_count%(primitive==GL_LINES?2:3) || index_count>INT_MAX)return fail("Unsupported native draw packet");
    GLuint object=texture?texture_object(texture):r.white;if(!object)return reject_texture(texture);
    for(size_t i=0;i<vertex_count;i++){const gp_render_vertex *v=&vertices[i];if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||v->depth<0||v->depth>1||!isfinite(v->reciprocal_w)||v->reciprocal_w<=0||!isfinite(v->u)||!isfinite(v->v))return fail("Invalid native vertex");}
    for(size_t i=0;i<index_count;i++)if(indices[i]>=vertex_count)return fail("Native index exceeds vertex array");
    gp_render_material smooth_material; /* GP_SURFACE_SMOOTH (surface_pass.inc) */
    material=surface_smooth(material,&smooth_material,primitive,vertices,indices,index_count);
    if(scoped_draw_suppression){
        scoped_suppressed_packets++;
        if(suppressed_observer)suppressed_observer(material,vertices,vertex_count,visibility,fog_rgb);
        return 1;
    }
    /* A tagged texture's packet may be drawn by its hook instead (the hook's
     * own draws are untextured, so they pass here untouched). */
    if(texture&&tagged_hook&&!r.replaying&&r.textures[texture&65535].fx_tag&&
       tagged_hook((unsigned)r.textures[texture&65535].fx_tag,material,vertices,vertex_count,visibility,fog_rgb))return 1;
    if(hud_layout.group && !hud_layout.replaying)
        return hud_layout_capture(primitive,material,texture,vertices,vertex_count,indices,index_count,visibility,fog_rgb);
    gp_render_vertex hud_vertices[4];gp_render_material hud_material;
    static const uint32_t hud_indices[]={0,1,2,0,2,3};
    /* Cached frontend packets already contain the padded positions and UVs
     * of the replacement atlas. Replay submits those prepared vertices. */
    if(!r.replaying && texture && vertex_count==4 && index_count==6 && r.textures[texture&65535].hud_w){
        image *im=&r.textures[texture&65535];
        const gp_hud_glyph *g=gp_hud_find_glyph(vertices,im->hud_w,im->hud_h,im->hud_glyphs,im->hud_glyph_count);
        /* Audited atlas draws must select a known isolated cell. Unknown draws
         * cannot sample the repacked atlas as if it still had OEM UVs. */
        if(im->hud_glyph_count&&!g)return fail("Unknown HUD font cell: texture=%u source=%ux%u cells=%u uvpx=[%.6g,%.6g;%.6g,%.6g;%.6g,%.6g;%.6g,%.6g]",
            texture,im->hud_w,im->hud_h,im->hud_glyph_count,
            vertices[0].u*im->hud_w,vertices[0].v*im->hud_h,
            vertices[1].u*im->hud_w,vertices[1].v*im->hud_h,
            vertices[2].u*im->hud_w,vertices[2].v*im->hud_h,
            vertices[3].u*im->hud_w,vertices[3].v*im->hud_h);
        if(g?gp_hud_glyph_quad(hud_vertices,vertices,im->hud_w,im->hud_h,im->width,im->height,g,0):
             gp_hud_texture_quad(hud_vertices,vertices,im->hud_w,im->hud_h,im->hud_pad,im->hud_atlas)){
            hud_material=*material;hud_material.blend=gp_hud_blend(material->blend);hud_material.cutout=0;
            hud_material.depth_test=hud_material.depth_write=0;
            /* ONE/ONE ignores vertex alpha. Add coverage alpha without
             * accidentally applying an opacity the original draw ignored. */
            if(material->blend==GP_BLEND_ONE_ONE)for(unsigned i=0;i<4;i++)hud_vertices[i].rgba[3]=255;
            /* Above the former strength, increase emitted light as well as halo.
             * Apply after source colour modulation would otherwise cap white
             * font cores at their dim original vertex tint. */
            float emission=1.f+.5f*fmaxf(hud_intensity-1.f,0.f);
            for(unsigned i=0;i<4;i++)for(unsigned c=0;c<3;c++)
                hud_vertices[i].rgba[c]=(uint8_t)fminf(255.f,roundf(hud_vertices[i].rgba[c]*emission));
            if(!im->hud_seen&&getenv("GP_HUD_TRACE"))fprintf(stderr,"[hud-draw] gpu=%u original_blend=%d replacement_blend=%d source=%ux%u first_xy=%.1f,%.1f alpha=%u\n",texture,material->blend,hud_material.blend,im->hud_w,im->hud_h,vertices[0].x,vertices[0].y,vertices[0].rgba[3]);
            im->hud_seen=1;vertices=hud_vertices;material=&hud_material;
        }
    }else if(hud_scope && hud_intensity>0 && r.frame_phase==GP_RENDER_GAME && !texture && !material->hud_width &&
             ((primitive==GL_LINES&&vertex_count==2)||(primitive==GL_TRIANGLES&&vertex_count==4&&index_count==6&&gp_hud_rectangle(vertices)))){
        float width,height,ux=1,uy=0,vx=0,vy=1,ox=vertices[0].x,oy=vertices[0].y;
        if(primitive==GL_LINES){
            float dx=vertices[1].x-ox,dy=vertices[1].y-oy;
            width=hypotf(dx,dy);height=1;
            if(width<.0001f)return 1;
            ux=dx/width;uy=dy/width;vx=-uy;vy=ux;ox-=vx*.5f;oy-=vy*.5f;
            hud_vertices[0]=hud_vertices[3]=vertices[0];hud_vertices[1]=hud_vertices[2]=vertices[1];
        }else{
            width=vertices[1].x-ox;height=vertices[3].y-oy;
            memcpy(hud_vertices,vertices,sizeof hud_vertices);
        }
        const float pad=legacy_mode&&!legacy_glsl?0:3;
        const float px[4]={-pad,width+pad,width+pad,-pad},py[4]={-pad,-pad,height+pad,height+pad};
        for(unsigned i=0;i<4;i++){
            hud_vertices[i].x=ox+px[i]*ux+py[i]*vx;hud_vertices[i].y=oy+px[i]*uy+py[i]*vy;
            hud_vertices[i].u=px[i];hud_vertices[i].v=py[i];
        }
        hud_material=*material;hud_material.blend=gp_hud_blend(material->blend);hud_material.cutout=0;
        hud_material.depth_test=hud_material.depth_write=hud_material.flat_shading=0;
        hud_material.hud_width=width;hud_material.hud_height=height;hud_material.hud_axis_x=ux;hud_material.hud_axis_y=uy;
        if(material->blend==GP_BLEND_ONE_ONE)for(unsigned i=0;i<4;i++)hud_vertices[i].rgba[3]=255;
        vertices=hud_vertices;material=&hud_material;indices=hud_indices;index_count=6;vertex_count=4;primitive=GL_TRIANGLES;
    }

    gp_render_material ui_material;
    if(hud_scope&&!texture&&!material->depth_test){
        ui_material=*material;ui_material.ui_emission_gain=.20f;material=&ui_material;
    }
    if(scoped_draw_opacity<1){
        if(!scoped_draw_opacity)return 1;
        gp_render_vertex *copy=malloc(vertex_count*sizeof *copy);
        if(!copy)return fail("Cannot copy original shadow fade vertices");
        memcpy(copy,vertices,vertex_count*sizeof *copy);
        float fade=scoped_draw_opacity;
        for(size_t i=0;i<vertex_count;i++)copy[i].rgba[3]=(uint8_t)lroundf(copy[i].rgba[3]*fade);
        gp_render_material faded=*material;faded.blend=GP_BLEND_ALPHA;faded.depth_write=0;
        scoped_draw_opacity=1;
        int ok=draw_packet(primitive,&faded,texture,copy,vertex_count,indices,index_count,visibility,fog_rgb);
        scoped_draw_opacity=fade;free(copy);return ok;
    }
    if(!legacy_mode&&r.frame_phase==GP_RENDER_FRONTEND&&!r.replaying){
        frontend_command command;memset(&command,0,sizeof command);
        command.primitive=primitive;command.texture=texture;command.material=*material;
        command.vertices=(uint32_t)vertex_count;command.indices=(uint32_t)index_count;
        command.visibility=visibility;memcpy(command.fog,fog_rgb,3);
        size_t vb=vertex_count*sizeof *vertices,ib=index_count*sizeof *indices;
        if(vb>SIZE_MAX-sizeof command||ib>SIZE_MAX-sizeof command-vb)return fail("Frontend command exceeds address space");
        size_t size=sizeof command+vb+ib;uint8_t *copy=malloc(size);
        if(!copy){if(!frontend_invalidate())return 0;}
        else{
            memcpy(copy,&command,sizeof command);memcpy(copy+sizeof command,vertices,vb);
            memcpy(copy+sizeof command+vb,indices,ib);
            int ok=gp_frontend_cache_submit(r.frontend,copy,size);free(copy);
            if(ok)r.info.submitted_packets++;
            return ok;
        }
    }
    if(!haze_capture(primitive,material,vertices,vertex_count,indices,index_count))return 0;
    if(world_effects.active&&material->depth_test&&!material->depth_write&&
       material->blend!=GP_BLEND_OFF&&!material->surface_decal){
        if(!fx_art_queue(primitive,material,texture,vertices,vertex_count,indices,index_count,visibility,fog_rgb))return 0;
        r.info.submitted_packets++;
        if(primitive==GL_TRIANGLES)r.info.triangles+=index_count/3;
        perf_packet(primitive,texture,material,visibility,fog_rgb);
        return 1;
    }
    int ok=1;
    if(batch.enabled && r.frame_phase==GP_RENDER_GAME &&
       vertex_count<=GP_BATCH_VERTICES && index_count<=GP_BATCH_INDICES){
        int compatible=batch.index_count && batch.primitive==primitive &&
            batch.texture==texture && same_material(&batch.material,material) &&
            !memcmp(&batch.visibility,&visibility,sizeof visibility) &&
            !memcmp(batch.fog,fog_rgb,3);
        if(!compatible&&surface.lamps)compatible=merge_corner_split(primitive,texture,material,visibility,fog_rgb,vertex_count,index_count);
        if(batch.index_count && (!compatible ||
           vertex_count>GP_BATCH_VERTICES-batch.vertex_count ||
           index_count>GP_BATCH_INDICES-batch.index_count)){
            if(!flush_batch())return 0;
        }
        if(!batch.index_count){
            batch.primitive=primitive;batch.texture=texture;batch.material=*material;previous_corner_override=surface.corners&&material==&smooth_material;
            batch.visibility=visibility;memcpy(batch.fog,fog_rgb,3);
        }
        size_t base=batch.vertex_count;
        memcpy(batch.vertices+base,vertices,vertex_count*sizeof *vertices);
        for(size_t i=0;i<index_count;i++)batch.indices[batch.index_count+i]=indices[i]+(uint32_t)base;
        if(material->flat_shading&&!batch.material.flat_shading)
            mark_flat_faces(base,vertex_count,batch.index_count,index_count);
        batch.vertex_count+=vertex_count;batch.index_count+=index_count;
    }else{
        if(!flush_batch())return 0;
        ok=submit_gpu(primitive,material,texture,vertices,vertex_count,indices,index_count,visibility,fog_rgb);
    }
    if(ok){
        if(!r.replaying)r.info.submitted_packets++;
        if(primitive==GL_TRIANGLES)r.info.triangles+=index_count/3;
        perf_packet(primitive,texture,material,visibility,fog_rgb);
    }
    return ok;
}
/* Resident runs (Rewrite 3, 12 December 2026; docs/GPU-RESIDENT-GEOMETRY.md#resident-runs).
 * The same work as draw_packet for each face of a run, packet for packet, with
 * the checks that cannot change within the run made once: the frame state,
 * the material and fog, the scoped overrides and the HUD capture. Each face
 * still takes ground_substitute, its own vertex checks, haze coverage, the
 * batch's compatibility and capacity rules (so batches split where they would)
 * and the packet and triangle counts. A face the shared checks do not cover
 * (a HUD atlas texture after substitution) takes draw_packet's own path. */
static const uint32_t fan_indices[18]={0,1,2,0,2,3,0,3,4,0,4,5,0,5,6,0,6,7};
int gp_render_draw_fans(const gp_render_material *material,uint32_t texture,const gp_render_fan *fans,size_t count,float visibility,const uint8_t fog_rgb[3]){
    if(!count)return 1;
    gp_render_material lattice;material=lattice_material(material,&lattice,texture);
    gp_render_material smooth_material; /* GP_SURFACE_SMOOTH (surface_pass.inc) */
    if(surface_smooth_on()&&material&&material->flat_shading&&surface_world_draw(material)){
        if(surface.smooth)for(size_t f=0;f<count;f++)if(fans[f].vertices&&fans[f].count>=3&&fans[f].count<=8)
            surface_smooth_count(GL_TRIANGLES,fans[f].vertices,fan_indices,(fans[f].count-2)*3);
        smooth_material=*material;smooth_material.flat_shading=0;
        smooth_material.lamp_surface=surface.relief?surface.corners:0;material=&smooth_material;
        if(surface.corners)surface.corner_draws++;
    }
    const int shared=batch.enabled&&r.frame_open&&r.frame_phase==GP_RENDER_GAME&&!r.replaying&&material&&fog_rgb&&!hud_scope&&
        !(haze.active&&haze.legacy&&!original_haze)&&!scoped_draw_suppression&&!(hud_layout.group&&!hud_layout.replaying)&&
        scoped_draw_opacity>=1&&!(world_effects.active&&material->depth_test&&!material->depth_write&&
        material->blend!=GP_BLEND_OFF&&!material->surface_decal)&&
        isfinite(visibility)&&visibility>=0&&visibility<=1&&material->blend>=GP_BLEND_OFF&&material->blend<=GP_BLEND_MODULATE2X&&
        (material->depth_test==0||material->depth_test==1)&&(material->depth_write==0||material->depth_write==1)&&
        (material->cutout==0||material->cutout==1)&&(material->surface_decal==0||material->surface_decal==1)&&
        isfinite(material->ui_emission_gain)&&material->ui_emission_gain>=0&&material->ui_emission_gain<=1&&
        isfinite(material->emission_gain)&&material->emission_gain>=0&&material->emission_gain<=GP_RENDER_EMISSION_MAX;
    if(shared&&!owner())return 0;
    /* same: the open batch's primitive, material, visibility and fog are this
     * run's (true once a face of the run has been appended). */
    int same=0;
    for(size_t f=0;f<count;f++){
        const gp_render_vertex *vertices=fans[f].vertices;const size_t n=fans[f].count,ni=n>=3?(n-2)*3:0;
        const uint32_t sub=ground_substitute(texture);
        if(!shared||!vertices||n<3||n>8||(sub&&n==4&&r.textures[sub&65535].hud_w)){
            if(!draw_packet_substituted(GL_TRIANGLES,material,sub,vertices,n,fan_indices,ni,visibility,fog_rgb))return 0;
            same=0;continue;
        }
        if(batch.error)return fail("Previous native batch submission failed");
        GLuint object=sub?texture_object(sub):r.white;if(!object)return reject_texture(sub);
        for(size_t i=0;i<n;i++){const gp_render_vertex *v=&vertices[i];if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||v->depth<0||v->depth>1||!isfinite(v->reciprocal_w)||v->reciprocal_w<=0||!isfinite(v->u)||!isfinite(v->v))return fail("Invalid native vertex");}
        if(!haze_capture(GL_TRIANGLES,material,vertices,n,fan_indices,ni))return 0;
        if(batch.index_count){
            int compatible=batch.texture==sub&&(same||(batch.primitive==GL_TRIANGLES&&same_material(&batch.material,material)&&
                !memcmp(&batch.visibility,&visibility,sizeof visibility)&&!memcmp(batch.fog,fog_rgb,3)));
            if(!compatible&&surface.lamps)compatible=merge_corner_split(GL_TRIANGLES,sub,material,visibility,fog_rgb,n,ni);
            if(!compatible||n>GP_BATCH_VERTICES-batch.vertex_count||ni>GP_BATCH_INDICES-batch.index_count){
                if(!flush_batch())return 0;
            }
        }
        if(!batch.index_count){
            batch.primitive=GL_TRIANGLES;batch.texture=sub;batch.material=*material;previous_corner_override=surface.corners&&material==&smooth_material;
            batch.visibility=visibility;memcpy(batch.fog,fog_rgb,3);
        }
        same=1;
        const uint32_t base=(uint32_t)batch.vertex_count;
        memcpy(batch.vertices+base,vertices,n*sizeof *vertices);
        uint32_t *out=batch.indices+batch.index_count;
        for(size_t i=0;i<ni;i++)out[i]=fan_indices[i]+base;
        if(material->flat_shading&&!batch.material.flat_shading)
            mark_flat_faces(base,n,batch.index_count,ni);
        batch.vertex_count+=n;batch.index_count+=ni;
        r.info.submitted_packets++;r.info.triangles+=ni/3;
        perf_packet(GL_TRIANGLES,sub,material,visibility,fog_rgb);
    }
    return 1;
}
static int class_material(gp_render_class kind,gp_render_material *material){
    switch(kind){
    case GP_RENDER_OPAQUE:*material=(gp_render_material){GP_BLEND_OFF,1,1,0};break;
    case GP_RENDER_CUTOUT:*material=(gp_render_material){GP_BLEND_OFF,1,1,1};break;
    case GP_RENDER_BLEND:*material=(gp_render_material){GP_BLEND_ALPHA,1,0,0};break;
    case GP_RENDER_ADDITIVE:*material=(gp_render_material){GP_BLEND_ALPHA_ONE,1,0,0};break;
    case GP_RENDER_UI:*material=(gp_render_material){GP_BLEND_ALPHA,0,0,0};break;
    default:return fail("Invalid native draw class");
    }
    return 1;
}
int gp_render_draw_fog(gp_render_class kind,uint32_t texture,const gp_render_vertex *vertices,size_t vertex_count,const uint32_t *indices,size_t index_count,float visibility,const uint8_t fog[3]){
    gp_render_material material;if(!class_material(kind,&material))return 0;
    return draw_packet(GL_TRIANGLES,&material,texture,vertices,vertex_count,indices,index_count,visibility,fog);
}
int gp_render_draw_material(const gp_render_material *material,uint32_t texture,
                            const gp_render_vertex *vertices,size_t vertex_count,
                            const uint32_t *indices,size_t index_count,
                            float visibility,const uint8_t fog[3]){
    return draw_packet(GL_TRIANGLES,material,texture,vertices,vertex_count,indices,index_count,visibility,fog);
}
int gp_render_lines_material(const gp_render_material *material,const gp_render_vertex *vertices,size_t count){
    if(!count || count%2 || count>1048576)return fail("Invalid native line count");
    uint32_t *indices=malloc(count*sizeof *indices);if(!indices)return fail("Cannot allocate native line indices");
    for(size_t i=0;i<count;i++)indices[i]=(uint32_t)i;
    const uint8_t fog[3]={0};int result=draw_packet(GL_LINES,material,0,vertices,count,indices,count,1,fog);free(indices);return result;
}
int gp_render_lines(gp_render_class kind,const gp_render_vertex *vertices,size_t count){
    gp_render_material material;if(!class_material(kind,&material))return 0;
    return gp_render_lines_material(&material,vertices,count);
}
int gp_render_draw(gp_render_class draw_class,uint32_t texture,const gp_render_vertex *vertices,size_t vertex_count,const uint32_t *indices,size_t index_count){
    const uint8_t fog[3]={0};return gp_render_draw_fog(draw_class,texture,vertices,vertex_count,indices,index_count,1,fog);
}
uint32_t gp_render_texture_rgba(int width,int height,const uint8_t *pixels,size_t bytes,int sampling){
    if(!owner())return 0;
    if(!flush_draws())return 0;
    GLint limit=0;gl_GetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    if(width<=0||height<=0||width>limit||height>limit||!pixels||(size_t)width>SIZE_MAX/4/(size_t)height||bytes!=(size_t)width*height*4){fail("Invalid native RGBA texture");return 0;}
    unsigned slot;for(slot=1;slot<GP_RENDER_TEXTURE_CAPACITY && (r.textures[slot].object || r.textures[slot].generation==UINT16_MAX);slot++);
    if(slot==GP_RENDER_TEXTURE_CAPACITY){fail("Native texture registry exhausted");return 0;}
    if(!frontend_invalidate())return 0;
    GLuint object;
    if(!new_texture_name(&object,"native RGBA upload"))return 0;
    gl_BindTexture(GL_TEXTURE_2D,object);gl_PixelStorei(GL_UNPACK_ALIGNMENT,1);
    int mip=sampling==GP_SAMPLE_UI_TRILINEAR || (sampling==GP_SAMPLE_WORLD && r.options.mipmaps);
    if(legacy_mode)gl_TexParameteri(GL_TEXTURE_2D,GL_GENERATE_MIPMAP,mip?GL_TRUE:GL_FALSE);
    if(legacy_mode){if(!legacy_texture(width,height,pixels)){gl_DeleteTextures(1,&object);return 0;}}
    else gl_TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    if(mip&&!legacy_mode)gl_GenerateMipmap(GL_TEXTURE_2D);
    GLint min_filter=GL_NEAREST,mag_filter=GL_NEAREST;
    if(sampling==GP_SAMPLE_WORLD && r.options.filter==GP_RENDER_BILINEAR)min_filter=mip?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR,mag_filter=GL_LINEAR;
    if(sampling==GP_SAMPLE_WORLD && r.options.filter==GP_RENDER_CRISP)min_filter=GL_LINEAR_MIPMAP_LINEAR;
    if(sampling==GP_SAMPLE_WORLD && r.options.filter==GP_RENDER_SHARP_BILINEAR)min_filter=GL_LINEAR;
    if(sampling==GP_SAMPLE_UI_LINEAR)min_filter=mag_filter=GL_LINEAR;
    if(sampling==GP_SAMPLE_UI_TRILINEAR){min_filter=GL_LINEAR_MIPMAP_LINEAR;mag_filter=GL_LINEAR;}
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,min_filter);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,mag_filter);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    if(r.has_anisotropy)gl_TexParameterf(GL_TEXTURE_2D,0x84fe,sampling==GP_SAMPLE_WORLD?(float)r.options.anisotropy:1.0f);
    if(!check_gl("texture upload")){gl_DeleteTextures(1,&object);return 0;}
    image *image=&r.textures[slot];image->generation++;image->object=object;image->emission_mask=0;image->lit_mask=0;image->emission_gain=image->ui_emission_gain=0;image->surface_class=0;image->width=width;image->height=height;
    if(legacy_mode){
        int pw=1,ph=1;while(pw<width)pw*=2;while(ph<height)ph*=2;
        image->legacy_us=(float)width/pw;image->legacy_vs=(float)height/ph;
    }
    if(sampling==GP_SAMPLE_WORLD)ground_note_texture(slot,width,height,pixels);else ground_forget_texture(slot);
    image->mipmaps=mip;image->fixed_sampling=sampling!=GP_SAMPLE_WORLD;image->atlas=0;free(image->hud_glyphs);image->hud_glyphs=NULL;image->hud_glyph_count=0;image->diffuse_smoke=0;image->fx_tag=0;image->hud_w=image->hud_h=image->hud_pad=0;image->hud_atlas=image->hud_seen=0;
    return (uint32_t)image->generation<<16 | slot;
}
int gp_render_texture_update_rgba(uint32_t handle,int width,int height,const uint8_t *pixels,size_t bytes){
    if(!owner())return 0;
    if(world_effects_uses_texture(handle))return fail("Cannot update texture before queued world effects replay");
    if(!flush_draws())return 0;
    GLuint object=texture_object(handle);if(!object)return fail("Unknown or stale native texture update");
    image *image=&r.textures[handle&65535];
    if(!pixels||width!=image->width||height!=image->height||bytes!=(size_t)width*(size_t)height*4)return fail("Invalid native texture update dimensions/span");
    if(!frontend_invalidate())return 0;
    free(image->hud_glyphs);image->hud_glyphs=NULL;image->hud_glyph_count=0;image->diffuse_smoke=0;image->fx_tag=0;image->hud_w=image->hud_h=image->hud_pad=0;image->hud_atlas=image->hud_seen=0;
    if(image->emission_mask)gl_DeleteTextures(1,&image->emission_mask);image->emission_mask=0;image->emission_gain=image->ui_emission_gain=0;image->surface_class=0;
    if(image->lit_mask)gl_DeleteTextures(1,&image->lit_mask);image->lit_mask=0;
    gl_BindTexture(GL_TEXTURE_2D,object);gl_PixelStorei(GL_UNPACK_ALIGNMENT,1);
    gl_TexSubImage2D(GL_TEXTURE_2D,0,0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    if(image->mipmaps&&!legacy_mode)gl_GenerateMipmap(GL_TEXTURE_2D);
    if(!image->fixed_sampling)ground_note_texture(handle&65535,width,height,pixels);
    ground_epoch++;
    return check_gl("texture update");
}
int gp_render_texture_size(uint32_t handle,int *width,int *height){
    if(width)*width=0;
    if(height)*height=0;
    const unsigned slot=handle&65535;
    if(!handle||slot>=GP_RENDER_TEXTURE_CAPACITY||!r.textures[slot].object||r.textures[slot].generation!=(uint16_t)(handle>>16))return 0;
    if(width)*width=r.textures[slot].width;
    if(height)*height=r.textures[slot].height;
    return 1;
}
/* The surface marks' atlases (docs/WEAPON-EFFECTS.md#marks): every level is
 * given explicitly, so a mark's cell is filtered down without reaching its
 * neighbours, and the world textures' filter applies (not fixed sampling). */
static int atlas_level(int level,int size,const uint8_t fill[4]){
    uint8_t *p=malloc((size_t)size*size*4);if(!p)return fail("Cannot allocate a marks atlas level");
    for(size_t i=0;i<(size_t)size*size;i++)memcpy(p+i*4,fill,4);
    gl_TexImage2D(GL_TEXTURE_2D,level,GL_RGBA8,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,p);free(p);return 1;
}
uint32_t gp_render_atlas_rgba(int size,int levels,const uint8_t fill[4]){
    if(!owner())return 0;
    if(!flush_draws())return 0;
    GLint limit=0;gl_GetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    if(size<=0||size>limit||(size&(size-1))||levels<1||levels>8||(size>>(levels-1))<1||!fill){fail("Invalid marks atlas");return 0;}
    unsigned slot;for(slot=1;slot<GP_RENDER_TEXTURE_CAPACITY && (r.textures[slot].object || r.textures[slot].generation==UINT16_MAX);slot++);
    if(slot==GP_RENDER_TEXTURE_CAPACITY){fail("Native texture registry exhausted");return 0;}
    if(!frontend_invalidate())return 0;
    GLuint object;
    if(!new_texture_name(&object,"marks atlas"))return 0;
    gl_BindTexture(GL_TEXTURE_2D,object);gl_PixelStorei(GL_UNPACK_ALIGNMENT,1);
    if(legacy_mode)gl_TexParameteri(GL_TEXTURE_2D,GL_GENERATE_MIPMAP,GL_FALSE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,levels-1);
    for(int level=0;level<levels;level++)if(!atlas_level(level,size>>level,fill)){gl_DeleteTextures(1,&object);return 0;}
    const int mip=r.options.mipmaps;
    GLint min_filter=GL_NEAREST,mag_filter=GL_NEAREST;
    if(r.options.filter==GP_RENDER_BILINEAR)min_filter=mip?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR,mag_filter=GL_LINEAR;
    if(r.options.filter==GP_RENDER_CRISP)min_filter=GL_LINEAR_MIPMAP_LINEAR;
    if(r.options.filter==GP_RENDER_SHARP_BILINEAR)min_filter=GL_LINEAR;
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,min_filter);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,mag_filter);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    if(r.has_anisotropy)gl_TexParameterf(GL_TEXTURE_2D,0x84fe,(float)r.options.anisotropy);
    if(!check_gl_now("marks atlas")){gl_DeleteTextures(1,&object);return 0;}
    image *image=&r.textures[slot];image->generation++;image->object=object;image->emission_mask=0;image->lit_mask=0;image->emission_gain=image->ui_emission_gain=0;image->surface_class=0;
    image->width=image->height=size;image->legacy_us=image->legacy_vs=1;
    ground_forget_texture(slot);
    image->mipmaps=1;image->fixed_sampling=0;image->atlas=1;free(image->hud_glyphs);image->hud_glyphs=NULL;image->hud_glyph_count=0;image->diffuse_smoke=0;image->fx_tag=0;image->hud_w=image->hud_h=image->hud_pad=0;image->hud_atlas=image->hud_seen=0;
    return (uint32_t)image->generation<<16 | slot;
}
int gp_render_atlas_update(uint32_t handle,int level,int x,int y,int width,int height,const uint8_t *pixels){
    if(!owner())return 0;
    if(world_effects_uses_texture(handle))return fail("Cannot update an atlas before queued world effects replay");
    if(!flush_draws())return 0;
    GLuint object=texture_object(handle);if(!object)return fail("Unknown or stale marks atlas");
    const image *im=&r.textures[handle&65535];
    const int size=level>=0&&level<8?im->width>>level:0;
    if(!im->atlas||!pixels||size<=0||x<0||y<0||width<=0||height<=0||x>size-width||y>size-height)return fail("Invalid marks atlas update");
    gl_BindTexture(GL_TEXTURE_2D,object);gl_PixelStorei(GL_UNPACK_ALIGNMENT,1);
    gl_TexSubImage2D(GL_TEXTURE_2D,level,x,y,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    return check_gl("marks atlas update");
}
int gp_render_texture_hud(uint32_t handle,unsigned w,unsigned h,unsigned pad,int atlas){
    if(!owner()||!flush_draws())return 0;
    if(!texture_object(handle)||!w||!h||w>128||h>128||pad!=4||(atlas!=0&&atlas!=1))return fail("Invalid HUD texture classification");
    image *im=&r.textures[handle&65535];
    if((!atlas&&(im->width!=(w+2*pad)*8||im->height!=(h+2*pad)*8))||im->width>4096||im->height>4096)return fail("Invalid HUD export dimensions");
    im->hud_w=w;im->hud_h=h;im->hud_pad=pad;im->hud_atlas=atlas;
    gl_BindTexture(GL_TEXTURE_2D,im->object);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    return check_gl("HUD texture sampling");
}
int gp_render_texture_hud_glyphs(uint32_t handle,const gp_hud_glyph *glyphs,unsigned count){
    if(!owner()||!flush_draws())return 0;
    if(!texture_object(handle)||!glyphs||!count||count>64)return fail("Invalid HUD glyph metadata");
    image *im=&r.textures[handle&65535];if(!im->hud_atlas)return fail("HUD glyphs require an atlas");
    for(unsigned i=0;i<count;i++)if(!gp_hud_glyph_valid(&glyphs[i],im->hud_w,im->hud_h,im->width,im->height))return fail("Invalid HUD glyph bounds");
    gp_hud_glyph *copy=malloc(count*sizeof *copy);if(!copy)return fail("HUD glyph allocation failed");
    memcpy(copy,glyphs,count*sizeof *copy);free(im->hud_glyphs);im->hud_glyphs=copy;im->hud_glyph_count=count;return 1;
}
int gp_render_texture_tag(uint32_t handle,unsigned tag){
    if(!owner())return 0;
    if(tag>255||!texture_object(handle))return fail("Invalid texture tag");
    if(!flush_draws())return 0;
    r.textures[handle&65535].fx_tag=(int)tag;return 1;
}
int gp_render_texture_diffuse_smoke(uint32_t handle,int enabled){
    if(!owner()||!flush_draws())return 0;
    if((enabled!=0&&enabled!=1)||!texture_object(handle))return fail("Invalid smoke texture classification");
    r.textures[handle&65535].diffuse_smoke=enabled;return 1;
}
int gp_render_texture_release(uint32_t handle){
    if(!owner())return 0;
    if(world_effects_uses_texture(handle))return fail("Cannot release texture before queued world effects replay");
    if(!flush_draws())return 0;
    GLuint object=texture_object(handle);if(!object)return fail("Unknown or stale native texture release");
    if(!frontend_invalidate())return 0;
    image *im=&r.textures[handle&65535];if(im->emission_mask)gl_DeleteTextures(1,&im->emission_mask);im->emission_mask=0;im->emission_gain=im->ui_emission_gain=0;im->surface_class=0;
    if(im->lit_mask)gl_DeleteTextures(1,&im->lit_mask);im->lit_mask=0;
    ground_forget_texture(handle&65535);
    gl_DeleteTextures(1,&object);free(r.textures[handle&65535].hud_glyphs);r.textures[handle&65535].hud_glyphs=NULL;r.textures[handle&65535].hud_glyph_count=0;r.textures[handle&65535].object=0;return check_gl("texture release");
}
static int read_rgb_now(uint8_t *pixels,size_t bytes){
    if(getenv("GP_BENCH_COMPLETION_LOG")&&gl_Finish){
        gl_Finish();
        static int logged;
        if(!logged){fprintf(stderr,"[bench-surface] drawable=%dx%d swap_interval=%d\n",r.info.drawable_width,r.info.drawable_height,SDL_GL_GetSwapInterval());logged=1;}
    }
    if(!owner())return 0;
    if(!flush_draws())return 0;
    size_t row=(size_t)r.info.drawable_width*3,total=row*(size_t)r.info.drawable_height;
    if(r.frame_open||(!legacy_mode&&!r.resolved.framebuffer)||!pixels||bytes!=total)return fail("Invalid completed native frame readback");
    if(legacy_mode)gl_ReadBuffer(r.ready?GL_BACK:GL_FRONT);else gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.present_framebuffer);gl_PixelStorei(GL_PACK_ALIGNMENT,1);
    gl_ReadPixels(0,0,r.info.drawable_width,r.info.drawable_height,GL_RGB,GL_UNSIGNED_BYTE,pixels);
    uint8_t *scratch=malloc(row);if(!scratch)return fail("Readback row allocation failed");
    for(int y=0;y<r.info.drawable_height/2;y++){uint8_t *a=pixels+(size_t)y*row,*b=pixels+(size_t)(r.info.drawable_height-1-y)*row;memcpy(scratch,a,row);memcpy(a,b,row);memcpy(b,scratch,row);}free(scratch);
    return check_gl("readback");
}
static int debug_depth_at_now(float logical_x,float logical_y,float *out){
    if(!owner()||!r.frame_open||!out||!isfinite(logical_x)||!isfinite(logical_y)||
       logical_x<0||logical_y<0||logical_x>=r.info.logical_width||
       logical_y>=r.info.logical_height||r.info.width<=0||r.info.height<=0)
        return 0;
    if(!flush_draws())return 0;
    int x=r.info.x+(int)floor((logical_x+0.5f)*r.info.width/r.info.logical_width);
    int top=r.info.y+(int)floor((logical_y+0.5f)*r.info.height/r.info.logical_height);
    if(x<r.info.x||x>=r.info.x+r.info.width||
       top<r.info.y||top>=r.info.y+r.info.height)return 0;
    int y=r.info.drawable_height-1-top;
    GLint read_before=0,draw_before=0;
    gl_GetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read_before);
    gl_GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw_before);
    if(r.info.samples){
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.multisample.framebuffer);
        gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,r.resolved.framebuffer);
        gl_BlitFramebuffer(0,0,r.info.drawable_width,r.info.drawable_height,
                           0,0,r.info.drawable_width,r.info.drawable_height,
                           GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    }
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.resolved.framebuffer);
    float depth=-1;
    gl_ReadPixels(x,y,1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&depth);
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)read_before);
    gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)draw_before);
    if(gl_GetError()!=GL_NO_ERROR||!isfinite(depth)||depth<0||depth>1)return 0;
    *out=depth;return 1;
}
static int debug_color_at_now(float logical_x,float logical_y,uint8_t rgba[4]){
    if(!owner()||!r.frame_open||!rgba||!isfinite(logical_x)||!isfinite(logical_y)||
       logical_x<0||logical_y<0||logical_x>=r.info.logical_width||
       logical_y>=r.info.logical_height||r.info.width<=0||r.info.height<=0)return 0;
    if(!flush_draws())return 0;
    int x=r.info.x+(int)floor((logical_x+0.5f)*r.info.width/r.info.logical_width);
    int top=r.info.y+(int)floor((logical_y+0.5f)*r.info.height/r.info.logical_height);
    if(x<r.info.x||x>=r.info.x+r.info.width||
       top<r.info.y||top>=r.info.y+r.info.height)return 0;
    int y=r.info.drawable_height-1-top;
    GLint read_before=0,draw_before=0;
    gl_GetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read_before);
    gl_GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw_before);
    if(r.info.samples){
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.multisample.framebuffer);
        gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,r.resolved.framebuffer);
        gl_BlitFramebuffer(0,0,r.info.drawable_width,r.info.drawable_height,
                           0,0,r.info.drawable_width,r.info.drawable_height,
                           GL_COLOR_BUFFER_BIT,GL_NEAREST);
    }
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.resolved.framebuffer);
    gl_ReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)read_before);
    gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)draw_before);
    return gl_GetError()==GL_NO_ERROR;
}
static int debug_color_region_now(int x0,int y0,int x1,int y1,
    uint8_t **rgba,size_t *pixels){
    if(!owner()||!r.frame_open||!rgba||!pixels||
       x0<0||y0<0||x1<=x0||y1<=y0||
       x1>r.info.logical_width||y1>r.info.logical_height||
       r.info.width<=0||r.info.height<=0)return 0;
    if(!flush_draws())return 0;
    *rgba=NULL;*pixels=0;
    int left=r.info.x+(int)floor((double)x0*r.info.width/r.info.logical_width);
    int right=r.info.x+(int)ceil((double)x1*r.info.width/r.info.logical_width);
    int top=r.info.y+(int)floor((double)y0*r.info.height/r.info.logical_height);
    int bottom=r.info.y+(int)ceil((double)y1*r.info.height/r.info.logical_height);
    if(left<0||top<0||right>r.info.drawable_width||
       bottom>r.info.drawable_height)return 0;
    size_t count=(size_t)(right-left)*(size_t)(bottom-top);
    if(!count||count>1024u*1024u)return 0;
    uint8_t *buffer=malloc(count*4);if(!buffer)return 0;
    GLint read_before=0,draw_before=0;
    gl_GetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read_before);
    gl_GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw_before);
    if(r.info.samples){
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.multisample.framebuffer);
        gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,r.resolved.framebuffer);
        gl_BlitFramebuffer(0,0,r.info.drawable_width,r.info.drawable_height,
                           0,0,r.info.drawable_width,r.info.drawable_height,
                           GL_COLOR_BUFFER_BIT,GL_NEAREST);
    }
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.resolved.framebuffer);
    gl_ReadPixels(left,r.info.drawable_height-bottom,right-left,bottom-top,
                  GL_RGBA,GL_UNSIGNED_BYTE,buffer);
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)read_before);
    gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)draw_before);
    if(gl_GetError()!=GL_NO_ERROR){free(buffer);return 0;}
    *rgba=buffer;*pixels=count;return 1;
}

#include "shadows/native_shadow_stencil.inc"
#include "shadows/cockpit_shadow_render.inc"
#include "crt_renderer.inc"

void *gp_render_window(void){return r.window;}
float gp_render_max_anisotropy(void){return r.max_anisotropy;}
int gp_render_scene_shaders(void){return !legacy_mode || legacy_glsl;}
int gp_render_atmosphere_shaders(void){return !legacy_mode || (legacy_glsl && legacy_full_shaders);}
static int msaa_supported_now(int samples){
    if(legacy_mode)return gp_window_msaa_supported(samples);
    GLint maximum=0,previous=0,colour=0,depth=0;GLuint probe=0;
    gl_GetIntegerv(GL_MAX_SAMPLES,&maximum);
    if(samples>maximum)return 0;
    gl_GetIntegerv(GL_RENDERBUFFER_BINDING,&previous);
    gl_GenRenderbuffers(1,&probe);gl_BindRenderbuffer(GL_RENDERBUFFER,probe);
    gl_RenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_RGB8,16,16);
    gl_GetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&colour);
    gl_RenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_DEPTH24_STENCIL8,16,16);
    gl_GetRenderbufferParameteriv(GL_RENDERBUFFER,GL_RENDERBUFFER_SAMPLES,&depth);
    int ok=gl_GetError()==GL_NO_ERROR && colour==samples && depth==samples;
    gl_BindRenderbuffer(GL_RENDERBUFFER,previous);gl_DeleteRenderbuffers(1,&probe);return ok;
}
static int update_now(const gp_render_options *options){
    if(!owner()||r.frame_open)return fail("Graphics changes require a completed frame");
    if(!valid_options(options))return 0;
    if(options->anisotropy>r.max_anisotropy)return fail("Requested anisotropy is unsupported");
    if(legacy_mode){
        /* The active backbuffer owns its sample count until the window is
         * recreated. The engine reuploads world textures for sampler edits. */
        if(options->vsync!=r.options.vsync && SDL_GL_SetSwapInterval(options->vsync?1:0) && options->vsync)
            return fail("V-Sync is unavailable: %s",SDL_GetError());
        int active_samples=r.options.msaa;
        r.options=*options;r.options.msaa=active_samples;r.error[0]=0;
        return 1;
    }
    /* Exercise exact sample allocation before touching the accepted options. */
    target probe={0};
    if(options->msaa&&!make_target(&probe,64,64,options->msaa,1,0)){drop_target(&probe);return 0;}
    drop_target(&probe);
    if(options->smaa&&!r.smaa_opened){if(!gp_smaa_open(r.error,sizeof r.error))return 0;r.smaa_opened=1;}
    if(SDL_GL_SetSwapInterval(options->vsync?1:0)&&options->vsync)return fail("V-Sync is unavailable: %s",SDL_GetError());
    if(!frontend_invalidate())return 0;
    for(unsigned i=1;i<GP_RENDER_TEXTURE_CAPACITY;i++){
        image *im=&r.textures[i];if(!im->object||im->fixed_sampling)continue;
        gl_BindTexture(GL_TEXTURE_2D,im->object);
        if(options->mipmaps&&!im->mipmaps&&!im->atlas)gl_GenerateMipmap(GL_TEXTURE_2D);
        GLint min=GL_NEAREST,mag=GL_NEAREST;
        if(options->filter==GP_RENDER_BILINEAR){min=options->mipmaps?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR;mag=GL_LINEAR;}
        else if(options->filter==GP_RENDER_CRISP)min=GL_LINEAR_MIPMAP_LINEAR;
        else if(options->filter==GP_RENDER_SHARP_BILINEAR)min=GL_LINEAR;
        gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,min);gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,mag);
        if(r.has_anisotropy)gl_TexParameterf(GL_TEXTURE_2D,0x84fe,(float)options->anisotropy);
        im->mipmaps=options->mipmaps;
    }
    r.options=*options;r.error[0]=0;return check_gl("graphics settings update");
}
void gp_render_debug_inject_gl_error(void){if(r.context&&owner())gl_Enable(0xffffffffu);}
/* Rare whole operations that read the context back run on the game thread
 * with direct calls while the render thread waits (render_queue.inc). */
#define EXCLUSIVE(call) do { queue_exclusive_begin();int ok_=(call);queue_exclusive_end();return ok_; } while(0)
int gp_render_read_rgb(uint8_t *pixels,size_t bytes){if(!owner())return 0;EXCLUSIVE(read_rgb_now(pixels,bytes));}
#ifdef GP_LIGHT_PROBE
#include "light_frame_replay.inc"
#endif
int gp_render_debug_depth_at(float logical_x,float logical_y,float *out){if(!owner())return 0;EXCLUSIVE(debug_depth_at_now(logical_x,logical_y,out));}
int gp_render_debug_color_at(float logical_x,float logical_y,uint8_t rgba[4]){if(!owner())return 0;EXCLUSIVE(debug_color_at_now(logical_x,logical_y,rgba));}
int gp_render_debug_color_region(int x0,int y0,int x1,int y1,uint8_t **rgba,size_t *pixels){if(!owner())return 0;EXCLUSIVE(debug_color_region_now(x0,y0,x1,y1,rgba,pixels));}
int gp_render_msaa_supported(int samples){if(!r.context||!owner())return legacy_mode?gp_window_msaa_supported(samples):0;EXCLUSIVE(msaa_supported_now(samples));}
int gp_render_update(const gp_render_options *options){if(!owner())return fail("Graphics changes require a completed frame");EXCLUSIVE(update_now(options));}
#undef EXCLUSIVE
