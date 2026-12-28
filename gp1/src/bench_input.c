#include "host_path_io.h"
/* ThinkPad T43 benchmark: per-frame log and scripted keyboard input.
 * See docs/T43-BENCHMARK.md for the formats and how play.sh bench uses them.
 *
 * The frame log observes every presented swap through gp_render_present_hook.
 * The script runs on its own thread and pushes ordinary SDL key events, so the
 * input reaches the game exactly as a keyboard would: through SDL's event
 * watch (DirectInput state in dinput.c) and the queued window messages. It
 * only reads presentation state; it never writes game memory. */
#include "demo_film.h"
#include "bench_input.h"
#include "camera_tools.h"
#include "render/native_render.h"
#include "render/movie_frame.h"
#include "win32hle.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_STEPS=512, NAME=40 };
typedef enum { S_MENU, S_TAP, S_DOWN, S_UP, S_SLEEP, S_UNTIL_GAME, S_UNTIL_NO_WORLD, S_UNTIL_WORLD, S_SECTION, S_CAPTURE, S_QUIT } step_kind;
typedef struct { step_kind kind; SDL_Scancode key; unsigned ms, every, timeout; char name[NAME]; } step;

static step steps[MAX_STEPS];
static unsigned step_count;
static FILE *frames,*completion,*states;
static int world_gpu_column; /* GP_SURFACE_TIMERS: the frame log has world_gpu_ms */
static int surface_state_column; /* GP_SURFACE_ALTERNATE: surface_state, and world_gpu_state with the timers */
static SDL_atomic_t section_index,game_frames,menu_frames,window_id,started,failed;
static SDL_atomic_t last_movie_ms,last_menu_ms;
/* World waits (until-no-world, until-world): a game frame "draws the world"
 * when it issues at least world_threshold draw calls. The presentation side
 * records when the last frame below the threshold was presented and when the
 * current run of frames at or above it began (0: no such frame). */
static SDL_atomic_t world_threshold,below_ms,above_since_ms;
static uint64_t first_present,previous_end,frequency,frame_number;
static unsigned long long previous_draws,previous_triangles,previous_packets,previous_casters,previous_groups;
static char sections[MAX_STEPS][NAME];
/* Experimental fixed time step (GP_BENCH_STEP_MS, 9 December 2026; see
 * docs/BENCH-DETERMINISM-20261209.md). The game's only clock import,
 * timeGetTime, returns a virtual time that advances by step_ms at every
 * presented frame. Reads without a present advance it by 1 ms per
 * STALL_READS, so a loop waiting for time to pass still ends. */
enum { STALL_READS=4096, VIRTUAL_START=0x100000 };
static unsigned step_ms;
static SDL_atomic_t virtual_ms,reads_since_present,stall_advances;
/* Wall-clock pace (GP_BENCH_PACE_MS, 11 December 2026, Rewrite 3; see
 * docs/GPU-RESIDENT-GEOMETRY.md#guest-dumps-at-an-equal-pace). The audio,
 * speech and 10 ms timer threads run in real time, so two builds of
 * different speed leave different guest memory even on the fixed clock. With
 * a pace, the gameplay presentation hook follows a nominal wall-clock schedule.
 * Small overshoots shorten the next wait. Late frames restart the schedule.
 * The wait falls in the next frame's work_ms: not for timing.
 * Needs GP_BENCH_STEP_MS. */
static unsigned pace_ms;
static uint64_t pace_last;
#include "bench_pace.inc"
/* With a fixed step, the steps after the first until-game run in the
 * presentation hook, timed in game milliseconds, so every key reaches the same
 * frame in every run. handoff holds that step's index + 1 once the input
 * thread has passed it on. */
static SDL_atomic_t handoff;
/* capture NAME (10 December 2026): write the frame just presented to
 * GP_BENCH_CAPTURE_DIR/NAME.ppm. With a fixed step it runs in the
 * presentation hook, so every player saves the same game frame; without one
 * the input thread asks for the next presented frame (capture_pending holds
 * that step's index + 1). Reading back stalls the frame: not for timing. */
static SDL_atomic_t capture_pending;
static unsigned section_count=1; /* 0 is "-" */
/* The route section of the frame now being drawn ("-" before the first). */
const char *gp_bench_section(void){return sections[SDL_AtomicGet(&section_index)];}

static double ms(uint64_t ticks){return frequency?(double)ticks*1000.0/(double)frequency:0;}
static unsigned now_ms(void){return (unsigned)SDL_GetTicks64();}

/* A row stays open until the next presentation supplies when its frame
 * reached the window (shown_ms, docs/RENDER-THREAD.md#latency). */
static int row_open;static uint64_t row_ready;
static void close_log(void){if(frames){if(row_open)fputs(",\n",frames);row_open=0;fflush(frames);fclose(frames);frames=NULL;}}

/* Opt-in A/B observer: no rendering/state change outside benchmark runs.
 * Section timestamps follow an actual GPU drain, not command submission. */
void gp_bench_shutdown(void){
    close_log();
    if(completion){fflush(completion);fclose(completion);completion=NULL;}
    if(states){fflush(states);fclose(states);states=NULL;}
}
static void completion_boundary(const char *section){
    if(!completion)return;
    gp_render_info info;
    if(!gp_render_get_info(&info)||info.drawable_width<=0||info.drawable_height<=0)return;
    size_t bytes=(size_t)info.drawable_width*info.drawable_height*3;
    uint8_t *pixels=malloc(bytes);uint64_t begin=SDL_GetPerformanceCounter();
    int ok=pixels&&gp_render_read_rgb(pixels,bytes);uint64_t end=SDL_GetPerformanceCounter();free(pixels);
    fprintf(completion,"%s,%llu,%llu,%u,%.6f,%d\n",section,(unsigned long long)frame_number,
        (unsigned long long)end,(unsigned)SDL_AtomicGet(&virtual_ms)-VIRTUAL_START,
        (double)(end-begin)*1000.0/frequency,ok);fflush(completion);
    if(!ok){fprintf(stderr,"[bench] GPU-completion boundary failed\n");exit(2);}
}
static void state_row(void){
    if(!states)return;
    uint32_t eye=0,sim=0;uint8_t mission=0;int32_t position[3]={0};int16_t matrix[9]={0};
    int ok=hle_vm_read(0x541d60,&eye,4)&&eye&&eye<=UINT32_MAX-0x22&&
        hle_vm_read(eye+0x16,position,sizeof position)&&hle_vm_read(0x53dea4,matrix,sizeof matrix)&&
        hle_vm_read(0x509e90,&sim,4)&&hle_vm_read(0x509e88,&mission,1);
    fprintf(states,"%llu,%s,%u,%u,%d,%d,%d,%d",(unsigned long long)frame_number,
        sections[SDL_AtomicGet(&section_index)],sim,(unsigned)mission,ok,position[0],position[1],position[2]);
    for(unsigned i=0;i<9;i++)fprintf(states,",%d",matrix[i]);fputc('\n',states);
}

static void push_key(SDL_Scancode sc,int down){
    SDL_Event e;SDL_zero(e);
    e.type=down?SDL_KEYDOWN:SDL_KEYUP;
    e.key.state=down?SDL_PRESSED:SDL_RELEASED;
    e.key.windowID=(Uint32)SDL_AtomicGet(&window_id);
    e.key.keysym.scancode=sc;e.key.keysym.sym=SDL_GetKeyFromScancode(sc);
    SDL_PushEvent(&e);
}
static void quit_game(void){SDL_Event e;SDL_zero(e);e.type=SDL_QUIT;SDL_PushEvent(&e);}
static void tap(SDL_Scancode sc,unsigned hold){push_key(sc,1);SDL_Delay(hold?hold:100);push_key(sc,0);SDL_Delay(200);}

static int script_thread(void *unused){
    (void)unused;
    unsigned origin=now_ms();
    for(unsigned i=0;i<step_count;i++){
        const step *s=&steps[i];
        unsigned begin=now_ms();
        fprintf(stderr,"[bench] t=%.3f step %u\n",(begin-origin)/1000.0,i+1);
        switch(s->kind){
        case S_SECTION:SDL_AtomicSet(&section_index,(int)s->ms);
            fprintf(stderr,"[bench] section %s\n",sections[s->ms]);break;
        case S_TAP:tap(s->key,s->ms);break;
        case S_DOWN:push_key(s->key,1);break;
        case S_UP:push_key(s->key,0);break;
        case S_SLEEP:SDL_Delay(s->ms);break;
        case S_CAPTURE:SDL_AtomicSet(&capture_pending,(int)i+1);break;
        case S_QUIT:quit_game();return 0;
        case S_MENU:{
            /* Skip the start-up films with Escape and continue once the menu has
             * presented ordinary frames for two seconds with no film. */
            unsigned last_escape=0;
            for(;;){
                unsigned t=now_ms();
                if(t-begin>s->timeout)goto timeout;
                unsigned movie=(unsigned)SDL_AtomicGet(&last_movie_ms),menu=(unsigned)SDL_AtomicGet(&last_menu_ms);
                if(movie && t-movie<400 && t-last_escape>1200){tap(SDL_SCANCODE_ESCAPE,100);last_escape=now_ms();continue;}
                if(SDL_AtomicGet(&menu_frames)>=60 && menu && t-menu<300 && (!movie || t-movie>2000))break;
                SDL_Delay(20);
            }
            break;
        }
        case S_UNTIL_NO_WORLD:
            /* Wait for a game frame that does not draw the world, such as the
             * frames between Mission 1's start view and its flight. */
            SDL_AtomicSet(&world_threshold,(int)s->ms);SDL_AtomicSet(&below_ms,0);
            for(;;){
                if(now_ms()-begin>s->timeout)goto timeout;
                if(SDL_AtomicGet(&below_ms))break;
                SDL_Delay(5);
            }
            fprintf(stderr,"[bench] a game frame drew fewer than %u draws after %.3f s\n",s->ms,(now_ms()-begin)/1000.0);
            break;
        case S_UNTIL_WORLD:{
            /* Wait until consecutive game frames have drawn the world for the
             * hold time. A frame that takes longer than the hold (a load) only
             * starts the run; the hold is counted from that frame on. */
            SDL_AtomicSet(&world_threshold,(int)s->ms);SDL_AtomicSet(&above_since_ms,0);
            for(;;){
                unsigned t=now_ms();
                if(t-begin>s->timeout)goto timeout;
                unsigned since=(unsigned)SDL_AtomicGet(&above_since_ms);
                if(since && t-since>=s->every)break;
                SDL_Delay(5);
            }
            fprintf(stderr,"[bench] the world has been drawn for %u ms; waited %.3f s\n",s->every,(now_ms()-begin)/1000.0);
            break;
        }
        case S_UNTIL_GAME:{
            unsigned last=0;
            for(;;){
                unsigned t=now_ms();
                if(t-begin>s->timeout)goto timeout;
                if(SDL_AtomicGet(&game_frames)>=10)break;
                if(!last || t-last>=s->every){tap(s->key,100);last=now_ms();}
                SDL_Delay(20);
            }
            if(step_ms && i+1<step_count){
                fprintf(stderr,"[bench] fixed time step: steps %u-%u run at presented frames, timed in game milliseconds\n",i+2,step_count);
                SDL_AtomicSet(&handoff,(int)i+2);return 0;
            }
            break;
        }
        }
        continue;
timeout:
        fprintf(stderr,"[bench] step %u timed out after %u ms; closing the game\n",i+1,s->timeout);
        SDL_AtomicSet(&failed,1);quit_game();return 1;
    }
    return 0;
}

static void capture(const step *s){
    char *dir=gp_host_getenv_path("GP_BENCH_CAPTURE_DIR");
    if(!dir||!*dir){free(dir);fprintf(stderr,"[bench] capture %s skipped: GP_BENCH_CAPTURE_DIR is not set\n",s->name);return;}
    gp_render_info info;
    if(!gp_render_get_info(&info)||info.drawable_width<=0||info.drawable_height<=0){
        free(dir);fprintf(stderr,"[bench] capture %s failed: no presented frame\n",s->name);return;
    }
    size_t bytes=(size_t)info.drawable_width*(size_t)info.drawable_height*3;
    uint8_t *pixels=malloc(bytes);
    if(!pixels||!gp_render_read_rgb(pixels,bytes)){free(dir);free(pixels);fprintf(stderr,"[bench] capture %s failed: readback: %s\n",s->name,gp_render_error());return;}
    char path[1024];FILE *f=NULL;
    if(snprintf(path,sizeof path,"%s/%s.ppm",dir,s->name)<(int)sizeof path)f=gp_host_fopen(path,"wb");
    free(dir);
    int ok=f&&fprintf(f,"P6\n%d %d\n255\n",info.drawable_width,info.drawable_height)>0&&fwrite(pixels,1,bytes,f)==bytes;
    if(f&&fclose(f))ok=0;
    free(pixels);
    if(step_ms)fprintf(stderr,"[bench] capture %s %s at game clock %u ms (%dx%d)\n",s->name,ok?"written":"FAILED",
                       (unsigned)SDL_AtomicGet(&virtual_ms)-VIRTUAL_START,info.drawable_width,info.drawable_height);
    else fprintf(stderr,"[bench] capture %s %s (%dx%d)\n",s->name,ok?"written":"FAILED",info.drawable_width,info.drawable_height);
}

/* Fixed-step script steps, run by the presentation hook on the main thread. */
static unsigned hook_step,hook_due,hook_since,hook_begin;
static int hook_on,hook_entered,hook_pressed;
static void hook_fail(const char *why){
    fprintf(stderr,"[bench] step %u %s; closing the game\n",hook_step+1,why);
    SDL_AtomicSet(&failed,1);quit_game();hook_step=step_count;
}
static void hook_script(int game,unsigned long long frame_draws,unsigned wall){
    if(!hook_on){int h=SDL_AtomicGet(&handoff);if(!h)return;hook_on=1;hook_step=(unsigned)h-1;hook_entered=0;}
    const unsigned now=(unsigned)SDL_AtomicGet(&virtual_ms);
    while(hook_step<step_count){
        const step *s=&steps[hook_step];
        if(!hook_entered){
            hook_entered=1;hook_begin=wall;hook_since=0;hook_pressed=0;hook_due=now+s->ms;
            fprintf(stderr,"[bench] game clock %u ms: step %u\n",now-VIRTUAL_START,hook_step+1);
        }
        int done=1;
        switch(s->kind){
        case S_SECTION:completion_boundary(sections[s->ms]);SDL_AtomicSet(&section_index,(int)s->ms);fprintf(stderr,"[bench] section %s\n",sections[s->ms]);break;
        case S_DOWN:push_key(s->key,1);break;
        case S_UP:push_key(s->key,0);break;
        case S_TAP:
            if(!hook_pressed){push_key(s->key,1);hook_pressed=1;hook_due=now+(s->ms?s->ms:100);done=0;}
            else if(now>=hook_due)push_key(s->key,0);else done=0;
            break;
        case S_SLEEP:done=now>=hook_due;break;
        case S_UNTIL_NO_WORLD:done=game&&frame_draws<s->ms;break;
        case S_UNTIL_WORLD:
            if(game&&frame_draws>=s->ms){if(!hook_since)hook_since=now;done=now-hook_since>=s->every;}
            else{hook_since=0;done=0;}
            break;
        case S_CAPTURE:capture(s);break;
        case S_QUIT:quit_game();hook_step=step_count;return;
        default:hook_fail("cannot run once the mission has started");return;
        }
        if(!done){
            if((s->kind==S_UNTIL_NO_WORLD||s->kind==S_UNTIL_WORLD)&&wall-hook_begin>s->timeout)hook_fail("timed out");
            return;
        }
        hook_step++;hook_entered=0;
    }
}

static void bench_timeGetTime(void){
    if(SDL_AtomicAdd(&reads_since_present,1)+1>=STALL_READS){
        SDL_AtomicSet(&reads_since_present,0);SDL_AtomicAdd(&virtual_ms,1);
        if(SDL_AtomicAdd(&stall_advances,1)==0)
            fprintf(stderr,"[bench] timeGetTime read %d times without a presented frame; advancing 1 ms per %d reads\n",STALL_READS,STALL_READS);
    }
    RET((uint32_t)SDL_AtomicGet(&virtual_ms),0);
}
static const win32hle_shim bench_shims[]={{"GPBench.timeGetTime",bench_timeGetTime},{NULL,NULL}};
uint32_t gp_bench_import(const char *name){
    return step_ms&&!strcmp(name,"timeGetTime")?hle_resolve("GPBench.timeGetTime"):0;
}

static const double *film_focus(void){
    const GPFilmRow *r=gp_film_view();
    return r&&r->probe?r->focus:NULL;
}
static void presented(const gp_render_present_sample *p){
    if(gp_film_view() && !p->startup && p->phase==GP_RENDER_GAME){
        gp_render_info display;
        if(!gp_render_get_info(&display))gp_film_fail("missing drawable");
        if(gp_film_present(gp_render_read_rgb,display.drawable_width,display.drawable_height,gp_render_film_visibility())){
            gp_camera_tools_film_lens(0);
            quit_game();
        }
    }
    {int pending=SDL_AtomicSet(&capture_pending,0);if(pending&&!p->startup)capture(&steps[pending-1]);
     else if(pending)SDL_AtomicSet(&capture_pending,pending);}
    if(step_ms){SDL_AtomicAdd(&virtual_ms,(int)step_ms);SDL_AtomicSet(&reads_since_present,0);}
    const int movie=gp_native_movie_active();
    gp_render_info info;const int have=gp_render_get_info(&info);
    unsigned t=now_ms();
    if(p->startup){SDL_AtomicSet(&menu_frames,0);SDL_AtomicSet(&game_frames,0);}
    else if(movie){SDL_AtomicSet(&last_movie_ms,(int)t);SDL_AtomicSet(&menu_frames,0);SDL_AtomicSet(&game_frames,0);}
    else if(p->phase==GP_RENDER_GAME){SDL_AtomicAdd(&game_frames,1);SDL_AtomicSet(&menu_frames,0);}
    else {SDL_AtomicSet(&last_menu_ms,(int)t);SDL_AtomicAdd(&menu_frames,1);SDL_AtomicSet(&game_frames,0);}
    if(!SDL_AtomicGet(&window_id)){
        SDL_Window *w=gp_render_window(); /* the render thread may hold the context (docs/RENDER-THREAD.md) */
        if(w)SDL_AtomicSet(&window_id,(int)SDL_GetWindowID(w));
    }
    if(step_count && !SDL_AtomicGet(&started)){
        SDL_AtomicSet(&started,1);
        SDL_Thread *thread=SDL_CreateThread(script_thread,"gp-bench-input",NULL);
        if(thread)SDL_DetachThread(thread);else fprintf(stderr,"[bench] cannot start the input thread: %s\n",SDL_GetError());
    }
    unsigned long long draws=have?info.draw_calls:0,triangles=have?info.triangles:0,packets=have?info.submitted_packets:0;
    unsigned long long casters=have?info.shadow_casters:0,groups=have?info.shadow_groups:0;
    if(!p->startup&&!movie&&p->phase==GP_RENDER_GAME&&draws-previous_draws>=(unsigned long long)(unsigned)SDL_AtomicGet(&world_threshold)){
        if(!SDL_AtomicGet(&above_since_ms))SDL_AtomicSet(&above_since_ms,(int)(t?t:1));
    } else {
        SDL_AtomicSet(&above_since_ms,0);
        if(!p->startup&&!movie&&p->phase==GP_RENDER_GAME)SDL_AtomicSet(&below_ms,(int)(t?t:1));
    }
    const int game=!p->startup&&!movie&&p->phase==GP_RENDER_GAME;
    if(game)state_row();
    pace(game);
    const unsigned long long frame_draws=draws-previous_draws;
    if(!frames){previous_draws=draws;if(step_ms)hook_script(game,frame_draws,t);return;}
    if(!first_present){first_present=p->swap_end;previous_end=p->swap_end;}
    if(row_open){
        if(p->shown_previous>=row_ready&&p->shown_previous)fprintf(frames,",%.3f\n",ms(p->shown_previous-row_ready));
        else fputs(",\n",frames);
        row_open=0;
    }
    fprintf(frames,"%llu,%s,%d,%s,%.3f,%.3f,%.3f,%.3f,%.3f,%llu,%llu,%llu",(unsigned long long)frame_number++,
            p->phase==GP_RENDER_GAME?"game":"frontend",movie,sections[SDL_AtomicGet(&section_index)],
            ms(p->swap_end-first_present),ms(p->swap_end-previous_end),
            p->ready>previous_end?ms(p->ready-previous_end):0.0,ms(p->swap_begin-p->ready),ms(p->swap_end-p->swap_begin),
            draws-previous_draws,triangles-previous_triangles,packets-previous_packets);
    if(gp_render_parts_mode()){
        /* Frame parts (docs/FRAME-PARTS.md): the original engine's share is
         * the frame's work time less every measured part. */
        uint64_t part[GP_PART_COUNT],known=0;gp_render_parts_last(part);
        for(int i=0;i<GP_PART_COUNT;i++){fprintf(frames,",%.3f",ms(part[i]));known+=part[i];}
        uint64_t work=p->ready>previous_end?p->ready-previous_end:0;
        fprintf(frames,",%.3f,%.3f",work>known?ms(work-known):0.0,gp_render_parts_clock_ms());
    } else fputs(",,,,,,,,",frames);
    /* GPU stencil casters drawn and the screen-disjoint groups they formed. */
    fprintf(frames,",%llu,%llu",casters-previous_casters,groups-previous_groups);
    if(world_gpu_column){
        double gpu_ms=0;
        if(gp_render_world_gpu_ms(&gpu_ms)>0){
            fprintf(frames,",%.4f",gpu_ms);
            if(surface_state_column)fprintf(frames,",%d,%llu",gp_render_world_gpu_state(),
                (unsigned long long)gp_render_world_gpu_frame());
        }else fputs(surface_state_column?",,,":",",frames);
        if(surface_state_column)fprintf(frames,",%llu",(unsigned long long)gp_render_surface_frame());
    }
    if(surface_state_column)fprintf(frames,",%d",gp_render_surface_state());
    row_open=1;row_ready=p->ready;
    previous_end=p->swap_end;previous_draws=draws;previous_triangles=triangles;previous_packets=packets;
    previous_casters=casters;previous_groups=groups;
    if(!(frame_number%32))fflush(frames); /* keep most rows if the run is interrupted */
    if(step_ms)hook_script(game,frame_draws,t); /* after the row: a new section starts with the next frame */
}

static int parse(const char *path){
    FILE *f=gp_host_fopen(path,"r");
    if(!f){fprintf(stderr,"[bench] cannot read %s\n",path);return 0;}
    char line[256];unsigned number=0;
    while(fgets(line,sizeof line,f)){
        number++;char *hash=strchr(line,'#');if(hash)*hash=0;
        char word[32]={0},arg[NAME]={0};unsigned a=0,b=0;
        int n=sscanf(line,"%31s %39s %u %u",word,arg,&a,&b);
        if(n<1)continue;
        if(step_count==MAX_STEPS){fprintf(stderr,"[bench] %s: too many steps\n",path);fclose(f);return 0;}
        step *s=&steps[step_count];memset(s,0,sizeof *s);
        int ok=1;
        if(!strcmp(word,"menu")){s->kind=S_MENU;s->timeout=n>=2?(unsigned)atoi(arg):240000;}
        else if(!strcmp(word,"sleep")&&n>=2){s->kind=S_SLEEP;s->ms=(unsigned)atoi(arg);}
        else if(!strcmp(word,"quit"))s->kind=S_QUIT;
        else if(!strcmp(word,"capture")&&n>=2){
            s->kind=S_CAPTURE;snprintf(s->name,NAME,"%s",arg);
            for(const char *c=s->name;*c;c++)if(!((*c>='a'&&*c<='z')||(*c>='A'&&*c<='Z')||(*c>='0'&&*c<='9')||*c=='-'||*c=='_'))ok=0;
        }
        else if(!strcmp(word,"until-no-world")&&n>=2){s->kind=S_UNTIL_NO_WORLD;s->ms=(unsigned)atoi(arg);s->timeout=n>=3?a:120000;}
        else if(!strcmp(word,"until-world")&&n>=2){s->kind=S_UNTIL_WORLD;s->ms=(unsigned)atoi(arg);s->every=n>=3?a:1000;s->timeout=n>=4?b:120000;}
        else if(!strcmp(word,"section")&&n>=2){
            s->kind=S_SECTION;s->ms=section_count;snprintf(sections[section_count++],NAME,"%s",arg);
        }else if((!strcmp(word,"tap")||!strcmp(word,"down")||!strcmp(word,"up")||!strcmp(word,"until-game"))&&n>=2){
            s->key=SDL_GetScancodeFromName(arg);
            if(s->key==SDL_SCANCODE_UNKNOWN)ok=0;
            if(!strcmp(word,"tap")){s->kind=S_TAP;s->ms=n>=3?a:100;}
            else if(!strcmp(word,"down"))s->kind=S_DOWN;
            else if(!strcmp(word,"up"))s->kind=S_UP;
            else {s->kind=S_UNTIL_GAME;s->every=n>=3?a:1500;s->timeout=n>=4?b:180000;}
        }else ok=0;
        if(!ok){fprintf(stderr,"[bench] %s:%u: cannot read \"%s\"\n",path,number,word);fclose(f);return 0;}
        step_count++;
    }
    fclose(f);return 1;
}

void gp_bench_configure(void){
    char *log=gp_host_getenv_path("GP_FRAME_LOG"),*script=gp_host_getenv_path("GP_BENCH_INPUT");
    const char *step=getenv("GP_BENCH_STEP_MS"),*pace_env=getenv("GP_BENCH_PACE_MS");
    char *completed_path=gp_host_getenv_path("GP_BENCH_COMPLETION_LOG"),*state_path=gp_host_getenv_path("GP_BENCH_STATE_LOG");
    if(completed_path&&*completed_path){
        completion=gp_host_fopen(completed_path,"w");if(!completion){perror(completed_path);exit(2);}
        fputs("section,frames,ticks,game_ms,drain_ms,complete\n",completion);
    }
    if(state_path&&*state_path){
        states=gp_host_fopen(state_path,"w");if(!states){perror(state_path);exit(2);}
        fputs("frame,section,sim_ms,mission,valid,x,y,z,m0,m1,m2,m3,m4,m5,m6,m7,m8\n",states);
    }
    if(completion||states)atexit(gp_bench_shutdown);
    /* GP_SURFACE_TIMERS=1 adds the world's GPU time (docs/SURFACE-SHADING.md#timers). */
    {const char *timers=getenv("GP_SURFACE_TIMERS");world_gpu_column=timers&&!strcmp(timers,"1");}
    /* GP_SURFACE_ALTERNATE=N adds each frame's surface state (docs/SURFACE-SHADING.md#alternate). */
    surface_state_column=gp_render_surface_alternate_frames()>0;
    snprintf(sections[0],NAME,"-");
    frequency=SDL_GetPerformanceFrequency();
    if(completion)fprintf(stderr,"[bench] completion counter frequency=%llu\n",(unsigned long long)frequency);
    if(log&&*log){
        frames=gp_host_fopen(log,"w");
        if(!frames)fprintf(stderr,"[bench] cannot write the frame log %s\n",log);
        else{
            setvbuf(frames,NULL,_IOFBF,1<<16);
            fprintf(frames,"frame,phase,movie,section,present_ms,interval_ms,work_ms,throttle_ms,swap_ms,draws,triangles,packets,"
                   "part_begin_ms,part_bridge_ms,part_draw_ms,part_shadows_ms,part_overlay_ms,part_gpu_ms,part_engine_ms,timing_clock_ms,"
                   "shadow_casters,shadow_groups,%s%s%sshown_ms\n",world_gpu_column?"world_gpu_ms,":"",
                   world_gpu_column&&surface_state_column?"world_gpu_state,world_gpu_frame,surface_frame,":"",surface_state_column?"surface_state,":"");
            atexit(close_log);
            fprintf(stderr,"[bench] frame log: %s\n",log);
        }
    }
    if(script&&*script){
        if(parse(script))fprintf(stderr,"[bench] input script: %s (%u steps)\n",script,step_count);
        else step_count=0;
    }
    if(step&&*step){
        char *end=NULL;long v=strtol(step,&end,10);
        if(*end||v<1||v>100){fprintf(stderr,"GP_BENCH_STEP_MS must be a whole number of milliseconds from 1 to 100\n");exit(2);}
        step_ms=(unsigned)v;SDL_AtomicSet(&virtual_ms,VIRTUAL_START);win32hle_register(bench_shims);
        fprintf(stderr,"[bench] fixed time step: %u ms of game time per presented frame (experimental)\n",step_ms);
    }
    if(pace_env&&*pace_env){
        char *end=NULL;long v=strtol(pace_env,&end,10);
        if(*end||v<1||v>1000||!step_ms){fprintf(stderr,"GP_BENCH_PACE_MS must be a whole number of milliseconds from 1 to 1000, with GP_BENCH_STEP_MS\n");exit(2);}
        pace_ms=(unsigned)v;
        fprintf(stderr,"[bench] wall-clock pace: %u ms nominal gameplay interval (not for timing)\n",pace_ms);
    }
    if(gp_film_configure())gp_render_film_probe(film_focus);
    if(frames||step_count||step_ms||gp_film_requested())gp_render_present_hook(presented);
    free(log);free(script);free(completed_path);free(state_path);
}
