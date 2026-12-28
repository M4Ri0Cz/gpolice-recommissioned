#include "crash_context.h"
#include "host_path_io.h"
#include "render/engine_texture.h"
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "host.h"
#include "audio_remaster.h"
#include "subtitle_pc.h"
#include "sound_menu.h"
#include "win32hle.h"
#include "movie_kernel.h"
#include "controls.h"
#include "input_host.h"
#include "bindings.h"
#include "control_menu.h"
#include "app_icon.h"
#include "crash.h"
#include "config.h"
#include "../../shared/opengl_version.h"
#include "camera_tools.h"
#include "keyboard_config.h"
#include "mouse_menu.h"
#include "graphics_menu.h"
#include "graphics_settings.h"
#include "render/native_haze.h"
#include "debug_tools.h"
#include "demo_tools.h"
#include "demo_bar.h"
#include "world_options.h"
void gp_render_ground_textures(int enabled);
#include "ship_collisions.h"
#include "attract_log.h"
#include "gameplay_menu.h"
#include "projection.h"
#include "diagnostics.h"
#include "bench_input.h"
#include "render/native_session.h"
#include "render/hud_text.h"
#include "render/map_text.h"
#include "render/frontend_background.h"
#include "render/movie_frame.h"
#include "render/fps_overlay.h"
#include "render/shadows/native_shadow_live.h"
#include "render/weapon_fx.h"
#include "render/surface_lamps.h"
#include "resource_overrides.h"
#include "presentation_packs.h"
#ifdef _WIN32
#include "windows_startup.h"
#ifdef GP_WINDOWS_STARTUP_PREFLIGHT
#include "windows_startup_preflight.h"
#endif
#include <io.h>
#ifdef PATH_MAX
#undef PATH_MAX
#endif
#define PATH_MAX 32768
#endif
#include <SDL2/SDL.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

uint32_t gp_load_snapshot(const char *path);
void gp_register_compat(void);
void gp_register_music(void);
void gp_register_input(void);
void gp_music_poll(void);
static GPConfig config;
#ifdef _WIN32
#define GP_PATH_SEPARATOR "\\"
static const char *path_last_separator(const char *path) {
    const char *a=strrchr(path,'/'),*b=strrchr(path,'\\');return !a?b:!b?a:(a>b?a:b);
}
static char *program_path(const char *argv0) { (void)argv0; return gp_windows_executable_path(); }
static char *resolve_input_path(const char *path) { return gp_windows_resolve_existing_path(path); }
static int program_asset_path(char *out,size_t capacity,const char *program,const char *relative) {
    char joined[PATH_MAX];
    int n=snprintf(joined,sizeof joined,"%s%s%s",program,GP_PATH_SEPARATOR,relative);
    if(n<0||(size_t)n>=sizeof joined)return -1;
    char *absolute=gp_windows_absolute_path(joined);
    if(!absolute)return -1;
    size_t length=strlen(absolute);
    if(length>=capacity){free(absolute);return -1;}
    memcpy(out,absolute,length+1);free(absolute);return (int)length;
}
static int path_is_absolute(const char *path) {
    return (path[0] && path[1]==':' && (path[2]=='\\'||path[2]=='/')) ||
           ((path[0]=='\\'||path[0]=='/')&&(path[1]=='\\'||path[1]=='/'));
}
#else
#define GP_PATH_SEPARATOR "/"
static const char *path_last_separator(const char *path) { return strrchr(path,'/'); }
static char *program_path(const char *argv0) { return realpath(argv0,NULL); }
static char *resolve_input_path(const char *path) { return realpath(path,NULL); }
static int path_is_absolute(const char *path) { return path[0]=='/'; }
#endif
static char menu_pack[PATH_MAX],monitor_pack[PATH_MAX],font_pack[PATH_MAX],hud_pack[PATH_MAX];
/* HD presentation fallback (docs/GRAPHICS-MENU.md#hd-presentation). One line
 * each time what the HUD or Menus row shows differs from the saved choice. */
static void presentation_report(const GPConfig *c) {
    static char reported[2][192];
    static const char *const shown[2][3]={{"the original HUD","the HD HUD",""},{"Original menus","HD 4:3 menus","Recommissioned menus"}};
    const int v2=gp_config_int(c,"Native","ConfigVersion")>=2;
    for(int row=0;row<2;row++) {
        char line[192]="",why[96]="";
        if(v2) {
            const char *style=gp_config_string(c,row?"Frontend":"HUD","Style");
            const int want=row?(!strcmp(style,"recommissioned")?2:!strcmp(style,"hd-4x3")?1:0):!strcmp(style,"hd");
            const int got=row?gp_config_menus_shown(c):gp_config_hud_shown(c);
            if(got!=want&&gp_config_presentation_unavailable(c,row,want,why,sizeof why))
                snprintf(line,sizeof line,"[%s] Style = %s shows %s: %s",row?"Frontend":"HUD",style,shown[row][got],why);
        }
        if(strcmp(line,reported[row])) {
            if(*line)fprintf(stderr,"[presentation] %s\n",line);
            snprintf(reported[row],sizeof reported[row],"%s",line);
        }
    }
}
/* Apply a pack state to the runtime configuration. Schema 1 logs each switch
 * it turns off; schema 2 reports through presentation_report. */
static void presentation_settle(GPConfig *c) {
    static const char *const keys[3][2]={{"HUD","Remastered"},{"Frontend","Enabled"},{"CRT","Enabled"}};
    int before[3];for(int i=0;i<3;i++)before[i]=gp_config_int(c,keys[i][0],keys[i][1]);
    gp_config_settle_presentation(c);
    if(gp_config_int(c,"Native","ConfigVersion")<2) {
        for(int i=0;i<3;i++)if(before[i]&&!gp_config_int(c,keys[i][0],keys[i][1])) {
            char why[96]="";gp_config_presentation_unavailable(c,i>0,i?i:1,why,sizeof why);
            fprintf(stderr,"[presentation] [%s] %s = true cannot be shown here%s%s\n",keys[i][0],keys[i][1],*why?": ":"",why);
        }
    }
    presentation_report(c);
}
static void presentation_failed(GPConfig *c,int pack) {
    gp_config_set_pack(pack,GP_PACK_DAMAGED);presentation_settle(c);
}
static int native_graphics_overlay(const gp_render_info *info,gp_render_phase phase) {
    if(gp_frontend_loading_active()){gp_frontend_loading_frame();return 1;}
    /* Observe the actual previous presentation before drawing this frame. */
    gp_fps_overlay_presented(info,phase==GP_RENDER_GAME&&!gp_native_movie_active()&&!MEM32(0x532494));
    if(phase==GP_RENDER_FRONTEND){
        gp_render_crt_content(gp_frontend_main_menu_active()&&!gp_debug_tools_page()?GP_CRT_MENU:GP_CRT_DETAIL);
        gp_render_screen_label(NULL);
        gp_gameplay_menu_draw(info->logical_width,info->logical_height);
        gp_sound_menu_overlay(info->logical_width,info->logical_height);
    }
    return gp_fps_overlay_draw(info,phase==GP_RENDER_GAME,!gp_camera_tools_hide_hud()&&!MEM32(0x532494),0) &&
        gp_debug_tools_draw(info->logical_width,info->logical_height,phase==GP_RENDER_GAME) &&
        gp_demo_bar_draw(info->logical_width,info->logical_height) &&
        gp_graphics_menu_draw(info->logical_width,info->logical_height) &&
        gp_control_menu_draw(info->logical_width,info->logical_height);
}
/* Automatic renderer choice (docs/OPENGL-VERSION.md#automatic-legacy-fallback).
 * With Renderer=opengl and OpenGLVersion=auto the modern renderer asks for an
 * OpenGL 3.2 core context. Try one on a small hidden window before any
 * renderer-dependent setting is applied. Returns 0 only when the context itself
 * is refused; a display or window failure is left for the normal start-up path
 * to report. */
static int modern_context_available(char *why,size_t size) {
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS,"1");
    if(SDL_InitSubSystem(SDL_INIT_VIDEO))return 1;
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    int available=1;
    SDL_Window *probe=SDL_CreateWindow("G-Police OpenGL check",SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,
                                       16,16,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(probe) {
        SDL_GLContext context=SDL_GL_CreateContext(probe);
        if(context)SDL_GL_DeleteContext(context);
        else {available=0;snprintf(why,size,"%s",SDL_GetError());}
        SDL_DestroyWindow(probe);
    }
    SDL_GL_ResetAttributes();
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return available;
}
static int native_graphics_prepare(void) {
    if(gp_render_prepare_window())return 0;
    gp_crash_context_failure(gp_render_error());
    fprintf(stderr,"[native-render] %s\n",gp_render_error());return -1;
}
/* hle_screen_open has already established the renderer at startup.
 * Apply the same capability check to saved choices and live edits. */
static int configure_world(const GPConfig *c,int atmosphere_shaders) {
    const char *mode=gp_config_string(c,"Camera","DrawDistanceMode");
    GPWorldOptions world={
        !strcmp(mode,"atmosphere")?GP_WORLD_ATMOSPHERE:!strcmp(mode,"unlimited")?GP_WORLD_UNLIMITED:
        !strcmp(mode,"percent")?GP_WORLD_PERCENT:GP_WORLD_ORIGINAL,
        gp_config_int(c,"Camera","DrawDistancePercent"),gp_config_int(c,"Camera","DrawDistanceUnits"),
        gp_config_int(c,"Camera","DrawDistanceScalePercent"),gp_config_int(c,"Camera","ExtendCivilianRange"),
        gp_config_int(c,"Graphics","FullDetail"),
        gp_config_int(c,"Native","ConfigVersion")>=2 && !gp_config_int(c,"Camera","UnlockedDrawDistance") &&
        !strcmp(gp_config_string(c,"Camera","ViewDepth"),"furthest")};
    if(world.haze_matched && !atmosphere_shaders){
        fprintf(stderr,"[world] Furthest needs the atmospheric shader; using Further for this driver\n");
        world.draw_mode=GP_WORLD_ATMOSPHERE;world.haze_matched=0;
    }
    return gp_world_options_configure(&world);
}
static int native_graphics_open(void *window) {
    if(gp_render_open(window)){
        if(gp_render_crt_asset_failed()&&gp_config_pack(GP_PACK_MONITOR)==GP_PACK_PRESENT)presentation_failed(&config,GP_PACK_MONITOR);
        gp_render_startup(1);gp_render_present();return 0;
    }
    gp_crash_context_failure(gp_render_error());
    fprintf(stderr,"[native-render] %s\n",gp_render_error());return -1;
}
static void native_graphics_present(void) {
    gp_render_present();gp_render_info info;
    if(gp_render_get_info(&info)) {
        gp_attract_log_present(info.last_present_phase==GP_RENDER_GAME,info.drawable_width,info.drawable_height,
                               info.vendor,info.renderer,info.version);
        gp_fps_overlay_presented(&info,info.last_present_phase==GP_RENDER_GAME&&!gp_native_movie_active()&&!gp_frontend_loading_active()&&!MEM32(0x532494));
        if(info.logical_width>0&&info.logical_height>0)
            hle_screen_native_view(info.logical_width,info.logical_height,info.x,info.y,info.width,info.height);
    }
}
/* OEM ExitProcess uses _exit. Release the exclusive monitor mode while
 * SDL still owns the window on both that path and normal runtime teardown. */
static void restore_desktop_on_exit(int status) {
    (void)status;
    SDL_Window *window=gp_render_window();
    if(window && (SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN))
        SDL_SetWindowFullscreen(window,0);
}
#ifdef _WIN32
static SDL_threadID native_game_thread;
#endif
static int native_graphics_closed;
static void native_graphics_close(void) {
    if(native_graphics_closed)return;
    native_graphics_closed=1;
    restore_desktop_on_exit(0);
    gp_control_menu_close();gp_graphics_menu_close();gp_native_engine_after_frame(NULL);gp_native_engine_overlay(NULL);gp_fps_overlay_reset();
    gp_native_movie_detach();gp_frontend_images_detach();gp_native_shadow_live_detach();gp_native_session_detach();gp_render_close();
}
#ifdef _WIN32
/* ExitProcess bypasses atexit. Drain/join workers while their window and data
 * still exist. A fatal secondary-thread exit must not steal the GL context. */
static void native_shutdown_on_exit(int status) {
    if(SDL_ThreadID()==native_game_thread){
        if(getenv("GP_RUNTIME_PATH_STATS")){
            extern void gp_native_transform_stats(uint64_t *,uint64_t *,uint64_t *);
            uint64_t handled,fallbacks,handovers;
            gp_native_transform_stats(&handled,&fallbacks,&handovers);
            fprintf(stderr,"[windows-paths] native-transform handled=%llu fallback=%llu handover=%llu\n",
                    (unsigned long long)handled,(unsigned long long)fallbacks,(unsigned long long)handovers);

        }
        gp_bench_shutdown();native_graphics_close();
        fprintf(stderr,"[windows-runtime] native workers and GL context closed before exit=%d\n",status);
    }else fprintf(stderr,"[windows-runtime] secondary-thread exit=%d; OS process teardown (no cross-thread GL call)\n",status);
}
#endif
static void mouse_settings_applied(const GPConfig *accepted,void *context) {
    (void)context; config=*accepted; gp_controls_configure(&config);gp_graphics_menu_accept_external(&config);
    gp_input_controller_configure(&config);
    gp_render_bloom_shortcut(gp_sdl_scancode(gp_config_int(&config,"DebugKey","Bloom")),gp_input_bloom_down);
    gp_keyboard_configure(&config);gp_keyboard_config_loaded();
}
/* [Graphics] Effects as the level the effects module runs at: 0 original,
 * 1 low, 2 medium, 3 high. Medium and High need the full renderer; on the
 * legacy renderer the menu greys them out and a saved medium or high runs as
 * low, with the reason logged once per change (docs/WEAPON-EFFECTS.md#setting).
 * High differs from Medium only in the surface elements it holds
 * (shared/surface_shading.h); the weapon effects draw the same at both. */
static int effects_level(const GPConfig *c) {
    static int reported=-1;
    const char *value=gp_config_string(c,"Graphics","Effects");
    int level=!strcmp(value,"high")?3:!strcmp(value,"medium")?2:!strcmp(value,"low")?1:0;
    const int state=gp_render_is_legacy()&&level>1?level:0;
    if(state)level=1;
    if(state!=reported){
        if(state)fprintf(stderr,"[effects] Effects = %s needs the full renderer; the legacy renderer runs low\n",value);
        reported=state;
    }
    return level;
}
static int graphics_settings_apply(const GPConfig *requested,char *error,size_t size) {
    int legacy=gp_render_is_legacy();
    /* A pack that fails to load here falls back like a missing one. */
    GPConfig settled=*requested;const GPConfig *next=&settled;
    static int resources_dirty;
    const char *filter=gp_config_string(next,"Graphics","TextureFilterMode"),*aa=gp_config_string(next,"Graphics","ModernAA");
    gp_render_options options={.msaa=!strcmp(aa,"msaa")?gp_config_int(next,"Graphics","MSAASamples"):0,
      .vsync=gp_config_int(next,"Graphics","VSync"),.filter=!strcmp(filter,"crisp-anisotropic")?GP_RENDER_CRISP:!strcmp(filter,"bilinear")?GP_RENDER_BILINEAR:!strcmp(filter,"bilinear-sharp")?GP_RENDER_SHARP_BILINEAR:GP_RENDER_NEAREST,
      .anisotropy=gp_config_int(next,"Graphics","Anisotropy"),.mipmaps=gp_config_int(next,"Graphics","MipmappedFiltering"),.smaa=!legacy&&!strcmp(aa,"smaa"),.aspect=GP_RENDER_ASPECT_AUTO,
      .shadow_softness=gp_config_shadow_softness(next),.bloom_strength=gp_config_int(next,"Bloom","Strength")};
    if(!gp_render_update(&options)){if(size)snprintf(error,size,"%s",gp_render_error());return 0;}
    int style=resources_dirty||strcmp(gp_config_string(next,"Frontend","Style"),gp_config_string(&config,"Frontend","Style"));
    int hud=resources_dirty||strcmp(gp_config_string(next,"HUD","Style"),gp_config_string(&config,"HUD","Style"));
    int sampling=legacy && strcmp(gp_config_string(next,"Graphics","TextureFilteringMode"),
                                 gp_config_string(&config,"Graphics","TextureFilteringMode"));
    resources_dirty=style||hud||sampling;
    if(style){
      for(;;){
        const int menus=gp_config_int(next,"Frontend","Enabled");
        if(!gp_frontend_images_select(menus,menu_pack,error,size)){if(!menus)return 0;presentation_failed(&settled,GP_PACK_MENUS);continue;}
        if(menus&&!gp_menu_fonts_configure(font_pack)){presentation_failed(&settled,GP_PACK_FONTS);continue;}
        if(!menus)gp_menu_fonts_configure(NULL);
        break;
      }
      if(!legacy && !gp_render_crt_select(gp_config_int(next,"CRT","Enabled"))){
        if(!gp_render_crt_asset_failed()){if(size)snprintf(error,size,"%s",gp_render_error());return 0;}
        presentation_failed(&settled,GP_PACK_MONITOR);
      }
    }
    if(hud){
      if(gp_config_int(next,"HUD","Remastered")&&!gp_hud_art_configure(hud_pack))presentation_failed(&settled,GP_PACK_HUD);
      if(!gp_config_int(next,"HUD","Remastered"))gp_hud_art_configure(NULL);
      gp_render_hud_configure(gp_hud_art_enabled());
    }
    if(resources_dirty&&!gp_native_session_refresh(error,size))return 0;
    gp_render_bloom_set_enabled(!legacy && gp_config_int(next,"Bloom","Enabled"));
    gp_render_shutter_enable(!strcmp(gp_config_string(next,"Graphics","BlurMode"),"remastered"));
    gp_render_shutter_intensity(gp_config_int(next,"Graphics","BlurIntensity"));
    const char *haze=gp_config_string(next,"Graphics","Haze");gp_native_haze_configure(!strcmp(haze,"original")?1:!strcmp(haze,"atmospheric")?2:0);gp_render_haze_original(!strcmp(haze,"original"));
    gp_projection_configure_degrees(gp_config_int(next,"Camera","FOVDegrees"));
    const char *mode=gp_config_string(next,"Camera","DrawDistanceMode");
    if(legacy)gp_render_legacy_effects_configure(!strcmp(haze,"atmospheric") || strcmp(mode,"original"));
    {const char *g=gp_config_string(next,"Graphics","GroundDetail");int mode=!strcmp(g,"sharp")?1:!strcmp(g,"fast")?2:0;gp_world_ground_detail(mode);gp_render_ground_textures(mode!=0&&gp_config_int(next,"Graphics","FullDetail"));}
    if(!configure_world(next,gp_render_atmosphere_shaders())||!gp_native_shadow_live_configure(gp_config_int(next,"Shadows","Setting"),gp_config_int(next,"Shadows","DrawDistancePercent"),
       gp_config_int(next,"Shadows","Setting")==1?255:(gp_config_int(next,"Shadows","OpacityPercent")*255+50)/100))return 0;
    if(!gp_native_session_resize(gp_config_int(next,"Display","Width"),gp_config_int(next,"Display","Height")))return 0;
    /* Schema 2: the HD HUD is the artwork pack; without it the HUD is wholly original. */
    gp_hud_text_configure(gp_config_int(next,"Native","ConfigVersion")<2&&!gp_hud_art_enabled()&&gp_config_int(next,"HUD","VectorText"),gp_config_int(next,"HUD","TextStrokePercent"));
    gp_map_text_configure(gp_config_int(next,"HUD","Remastered")&&gp_config_int(next,"HUD","ScaleMap"));
    gp_fps_overlay_configure(gp_config_int(next,"Overlay","ShowFPS"),100,1);
    {const int level=effects_level(next);gp_weapon_fx_configure(level);gp_render_surface_level(level);}
    gp_surface_lamps_ground_enabled(gp_config_int(next,"Graphics","GroundLighting"));
    config=*next;resources_dirty=0;presentation_report(&config);if(size)*error=0;return 1;
}
static void add_controller_mappings(const char *file,int optional) {
    if(!file || !*file || (optional && gp_host_access(file,F_OK)!=0 && errno==ENOENT))return;
    int count=SDL_GameControllerAddMappingsFromFile(file);
    if(count<0)fprintf(stderr,"[controller] Cannot read mappings from %s: %s\n",file,SDL_GetError());
    else fprintf(stderr,"[controller] Applied mappings from %s (%d new GUIDs)\n",file,count);
}
static void load_controller_mappings(const char *ini_path) {
    /* The SDL mapping API replaces matching GUIDs at the same priority.
     * Apply broad project defaults first, then the player's files. Entries
     * in SDL_GAMECONTROLLERCONFIG retain SDL's higher hint priority. */
    char path[PATH_MAX];
    char *base=SDL_GetBasePath();
    if(base) {
        int n=snprintf(path,sizeof path,"%s..%sassets%scontrollers%sgamecontrollerdb.txt",base,GP_PATH_SEPARATOR,GP_PATH_SEPARATOR,GP_PATH_SEPARATOR);
        if(n>=0 && (size_t)n<sizeof path)add_controller_mappings(path,0);
        SDL_free(base);
    }
    const char *slash=path_last_separator(ini_path);
    if(slash) {
        int n=snprintf(path,sizeof path,"%.*s%sgamecontrollerdb.txt",(int)(slash-ini_path),ini_path,GP_PATH_SEPARATOR);
        if(n>=0 && (size_t)n<sizeof path)add_controller_mappings(path,1);
    }
    add_controller_mappings(SDL_GetHint(SDL_HINT_GAMECONTROLLERCONFIG_FILE),0);
}

static void gp_pump(void) {
    gp_music_poll();
    hle_screen_pump();
    if(gp_input_controller_movie_skip(gp_native_movie_active())) {
        /* Movies own a nested Win32 message loop and do not poll DirectInput.
         * Use the same Escape messages as the physical keyboard without
         * changing the state of any concurrently held keyboard key. */
        uint32_t window=hle_focus_window();
        if(window) {
            hle_post_message(window,0x100,0x1b,0x00010001);
            hle_post_message(window,0x101,0x1b,0xc0010001);
        }
    }
    gp_diagnostics_poll();
}
static void startup_dialog(uint32_t hwnd,uint32_t id) {
    fprintf(stderr,"[gpolice] Original dialog resource %u created (hwnd %u)\n",id,hwnd);
    if(id==101 && (getenv("GP_AUTOPLAY") || (config.loaded && gp_config_int(&config,"Startup","SkipSelector") && !getenv("GP_SETUP")))) {
        /* Drive the actual Play button (resource control 102), not an edited
         * game variable or a bypassed startup procedure. */
        hle_post_message(hwnd,0x111,102,hle_dialog_item(hwnd,102));
    }
}
static int run_game(int argc, char **argv,const char *environment_config) {
    gp_app_icon_prepare(); /* Before any SDL video initialization. */
#ifdef GP_WINDOWS_STARTUP_PREFLIGHT
    int preflight_stage=gp_windows_startup_preflight_begin(argc,argv);
    if(preflight_stage<0)return 64;
#endif
    gp_config_defaults(&config);
    char config_path[PATH_MAX],error[512];
    if(argc==3 && !strcmp(argv[1],"--check-config")) {
        if(gp_config_read(&config,argv[2],error,sizeof error)){fprintf(stderr,"[config] %s\n",error);return 64;}
        gp_config_report(&config,stdout);return 0;
    }
    if (argc != 4 && argc != 5) {
        fprintf(stderr, "usage: %s prepared.gpn game-data private-save-directory [GPoliceNative.ini]\n", argv[0]);
        return 64;
    }
    const char *requested_config=argc==5?argv[4]:environment_config;
    const char *diagnostic=getenv("GP_NATIVE_RENDER_DIAGNOSTIC");
    if(diagnostic&&strcmp(diagnostic,"1")) {
        fprintf(stderr,"[native-render] GP_NATIVE_RENDER_DIAGNOSTIC accepts only 1\n");return 64;
    }
    if(!requested_config) {
        char *program=program_path(argv[0]);
        if(!program){perror("executable path");return 1;}
        char *slash=(char *)path_last_separator(program);if(slash)*slash=0;
        int n=snprintf(config_path,sizeof config_path,"%s%sGPoliceNative.ini",program,GP_PATH_SEPARATOR);free(program);
        if(n<0||n>=(int)sizeof config_path)return 64;
        requested_config=config_path;
    }
    if(gp_host_access(requested_config,F_OK)==0 || argc==5 || getenv("GP_NATIVE_CONFIG")) {
        if(gp_config_read(&config,requested_config,error,sizeof error)){fprintf(stderr,"[config] %s\n",error);return 64;}
        fprintf(stderr,"[config] Loaded %s\n",requested_config);
        gp_config_report(&config,stderr);
    } else if(errno!=ENOENT) {perror("configuration");return 1;}
    else if(!gp_graphics_first_run(requested_config,&config,error,sizeof error)){fprintf(stderr,"[config] %s\n",error);return 64;}
    int native_renderer=diagnostic!=NULL ||
        (config.loaded&&strcmp(gp_config_string(&config,"Native","Renderer"),"reference"));
    if(native_renderer && !strcmp(gp_config_string(&config,"Native","Renderer"),"opengl") &&
       gp_gl_version_parse(gp_config_string(&config,"Native","OpenGLVersion"))==0) {
        char why[256]="";
        if(!modern_context_available(why,sizeof why)) {
            gp_config_set_legacy_fallback(1);
            fprintf(stderr,"[native-render] OpenGL 3.2 is not available (%s); using the legacy renderer for this launch. "
                    "Set [Native] Renderer = legacy to skip this check.\n",why[0]?why:"context refused");
        }
    }
    int legacy_renderer=gp_config_legacy_renderer(&config);
    gp_render_legacy_configure(legacy_renderer);
    if(native_renderer){
        gp_render_version_reporter(gp_crash_context_graphics);
        gp_render_version_configure(gp_gl_version_parse(gp_config_string(&config,"Native","OpenGLVersion")));
    }else gp_crash_context_graphics("renderer=reference OpenGLVersion=auto actual=not-created feature_level=not-applicable");
    gp_render_legacy_effects_configure(!strcmp(gp_config_string(&config,"Graphics","Haze"),"atmospheric") || gp_config_int(&config,"Camera","UnlockedDrawDistance") || strcmp(gp_config_string(&config,"Camera","DrawDistanceMode"),"original"));
    /* Cockpit shadows need a stencil buffer in the legacy window (docs/SHADOWS.md#cockpit-shadows). */
    gp_render_legacy_stencil_configure(gp_config_int(&config,"Shadows","Setting")>=3);
    if(native_renderer&&gp_config_validate_opengl(&config,error,sizeof error)){
        fprintf(stderr,"[config] %s\n",error);return 64;
    }
    if(native_renderer) {
        char *program=program_path(argv[0]);
        if(!program){perror("native executable path");return 1;}
        char *slash=(char *)path_last_separator(program);if(slash)*slash=0;
        char *const packs[GP_PACK_COUNT]={hud_pack,menu_pack,font_pack,monitor_pack};
        for(int i=0;i<GP_PACK_COUNT;i++) {
            int n;
#ifdef _WIN32
            char relative[PATH_MAX];
            n=snprintf(relative,sizeof relative,"..\\%s",gp_config_pack_path(i));
            if(n<0||n>=(int)sizeof relative){free(program);return 64;}
            for(char *p=relative;*p;p++)if(*p=='/')*p='\\';
            n=program_asset_path(packs[i],PATH_MAX,program,relative);
#else
            n=snprintf(packs[i],PATH_MAX,"%s/../%s",program,gp_config_pack_path(i));
#endif
            if(n<0||n>=PATH_MAX){fprintf(stderr,"[native-render] Artwork path is too long\n");free(program);return 64;}
            /* Grey out and fall back from what is missing (docs/GRAPHICS-MENU.md#hd-presentation). */
            gp_config_set_pack(i,gp_presentation_probe(i,packs[i]));
        }
        free(program);
        const int hud_wanted=gp_config_int(&config,"Native","ConfigVersion")>=2?!strcmp(gp_config_string(&config,"HUD","Style"),"hd"):gp_config_int(&config,"HUD","Remastered");
        presentation_settle(&config);
        /* Schema 1 keeps its earlier rule: the fonts follow [Frontend] Style. */
        const int fonts=gp_config_int(&config,"Native","ConfigVersion")<2?strcmp(gp_config_string(&config,"Frontend","Style"),"original")&&gp_config_pack(GP_PACK_FONTS)==GP_PACK_PRESENT:gp_config_int(&config,"Frontend","Enabled");
        if(fonts&&!gp_menu_fonts_configure(font_pack))presentation_failed(&config,GP_PACK_FONTS);
        unsigned hud_intensity=(unsigned)gp_config_int(&config,"HUD","PhosphorIntensity");
        gp_hud_art_set_intensity(hud_intensity);gp_render_hud_intensity(hud_intensity);
        if(gp_config_int(&config,"HUD","Remastered")){if(!gp_hud_art_configure(hud_pack))presentation_failed(&config,GP_PACK_HUD);}
        else if(!hud_wanted)
            fprintf(stderr,"[hud-phosphor] Disabled by [HUD] Remastered; previous HUD retained\n");
        gp_render_hud_configure(gp_hud_art_enabled());
    }
    /* Freeze the launch directory before chdir without resolving a final-file
     * symlink: reads may follow one, but the transactional writer rejects it. */
    char native_config_file[PATH_MAX];
    if(config.loaded) {
        int n;
        if(path_is_absolute(requested_config))n=snprintf(native_config_file,sizeof native_config_file,"%s",requested_config);
#ifdef _WIN32
        else {
            char *absolute=gp_windows_absolute_path(requested_config);
            if(!absolute){perror("configuration directory");return 1;}
            n=snprintf(native_config_file,sizeof native_config_file,"%s",absolute);free(absolute);
        }
#else
        else {
            char origin[PATH_MAX];
            if(!getcwd(origin,sizeof origin)){perror("configuration directory");return 1;}
            n=snprintf(native_config_file,sizeof native_config_file,"%s/%s",origin,requested_config);
        }
#endif
        if(n<0||n>=(int)sizeof native_config_file){fprintf(stderr,"[config] Native INI path is too long\n");return 64;}
    }
    if(config.loaded&&gp_config_int(&config,"Resources","Enabled")) {
        char override_pack[PATH_MAX];
        const char *slash=path_last_separator(native_config_file);
        size_t directory=(size_t)(slash-native_config_file);
        int n=snprintf(override_pack,sizeof override_pack,"%.*s%sGPoliceOverrides.bin",(int)directory,GP_PATH_SEPARATOR,native_config_file);
        if(n<0||n>=(int)sizeof override_pack){fprintf(stderr,"[resources] Optional pack path is too long; using original resources\n");}
        else gp_resource_overrides_configure(1,override_pack);
    }
    char *exe = resolve_input_path(argv[1]), *data = resolve_input_path(argv[2]);
    char *save = resolve_input_path(argv[3]);
    if (!exe || !data || !save) { perror("paths"); return 1; }
#ifdef GP_WINDOWS_STARTUP_PREFLIGHT
    if(preflight_stage>=GP_WINDOWS_PREFLIGHT_H2) {
        int hash_ok=gp_windows_startup_preflight_verify_snapshot_hash(exe);
        if(hash_ok!=1){free(exe);free(data);free(save);return 2;}
    }
#endif
    if (
#ifdef _WIN32
        !_stricmp(data,save)
#else
        !strcmp(data,save)
#endif
       ) { fprintf(stderr,"Save directory must differ from original data\n"); return 1; }
    /* Relative resource names resolve in the installation. The HLE overlay
     * redirects writes to save and reads its overrides before original data. */
    gp_subtitle_pc_init(&config);
    gp_audio_remaster_configure(argv[0]);
    gp_sound_menu_configure(native_config_file, &config);
    gp_diagnostics_configure(config.loaded&&gp_config_int(&config,"Diagnostics","MemoryLog"));
    /* [Diagnostics] AttractLog (docs/ATTRACT-DEMOS.md#diagnostic-log); the
     * launcher's GP_ATTRACT_LOG_DIR places logs in its run directory. */
    gp_attract_log_configure(config.loaded&&gp_config_int(&config,"Diagnostics","AttractLog"),native_config_file,&config);
    gp_ship_collision_set_mission_hook(gp_attract_log_mission_event);
    gp_bench_configure();
    /* Input initializes SDL events before screen.c initializes video. Apply
     * the host's existing process-termination policy before either can install
     * SDL signal handlers; a real window close remains a distinct game event. */
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS,"1");
    gp_crash_context_event("initializing runtime and input");
    gp_register_compat();
    gp_register_music();
    recomp_host_init();
    hle_manual_lookup=gp_movie_lookup;
    gp_register_input();
    gp_input_controller_configure(&config);
    gp_render_bloom_shortcut(gp_sdl_scancode(gp_config_int(&config,"DebugKey","Bloom")),gp_input_bloom_down);
    if(gp_config_int(&config,"Controller","Enabled") &&
       (SDL_WasInit(SDL_INIT_GAMECONTROLLER)&SDL_INIT_GAMECONTROLLER))
        load_controller_mappings(native_config_file);
#ifdef _WIN32
    if (gp_windows_chdir(data)) { perror("data directory"); return 1; }
#else
    if (chdir(data)) { perror("data directory"); return 1; }
#endif
    hle_set_drive('C', data);
    hle_set_drive('D', data);
    hle_set_overlay(data, save);
    hle_set_command_line("C:\\gpolice.exe");
    const char *key = "Software\\Psygnosis\\Studios\\G-Police";
    hle_reg_set_string(0x80000002u,key,"Path","C:\\");
    hle_reg_set_string(0x80000002u,key,"Resource Path","D:\\");
    hle_reg_set_string(0x80000002u,key,"Configuration File","C:\\gpolice.cfg");
    hle_reg_set_string(0x80000002u,key,"Saved Game File","C:\\gpolice.sav");
    hle_reg_set_string(0x80000002u,key,"Control Method","KEYBOARD");
    hle_reg_set_string(0x80000002u,key,"SysChk","0005002400000000");
    win32hle_trace = getenv("GP_TRACE") != NULL;
    hle_dialog_hook=startup_dialog;
    hle_screen_cursor_hook=hle_cursor_shown;
    if(native_renderer)gp_graphics_display_startup(&config);
    if(config.loaded) {
        hle_screen_configure(gp_config_int(&config,"Display","OutputWidth"),gp_config_int(&config,"Display","OutputHeight"),gp_config_int(&config,"Graphics","VSync"));
        const char *scale=gp_config_string(&config,"Display","ScalingFilter");
        hle_screen_scale(!strcmp(scale,"linear")?"smooth":scale);
        hle_screen_bars(0);
    }
    if(native_renderer) {
        const char *filter=gp_config_string(&config,"Graphics","TextureFilterMode");
        const char *aa=gp_config_string(&config,"Graphics","ModernAA");
        const char *aspect=gp_config_string(&config,"Display","AspectRatio");
        gp_render_options options={!strcmp(aa,"msaa")?gp_config_int(&config,"Graphics","MSAASamples"):0,
            gp_config_int(&config,"Graphics","VSync"),
            !strcmp(filter,"crisp-anisotropic")?GP_RENDER_CRISP:!strcmp(filter,"bilinear")?GP_RENDER_BILINEAR:!strcmp(filter,"bilinear-sharp")?GP_RENDER_SHARP_BILINEAR:GP_RENDER_NEAREST,
            gp_config_int(&config,"Graphics","Anisotropy"),gp_config_int(&config,"Graphics","MipmappedFiltering"),
            !legacy_renderer && !strcmp(aa,"smaa"),
            !strcmp(aspect,"4:3")?GP_RENDER_ASPECT_4_3:!strcmp(aspect,"16:10")?GP_RENDER_ASPECT_16_10:
                !strcmp(aspect,"16:9")?GP_RENDER_ASPECT_16_9:GP_RENDER_ASPECT_AUTO,
            gp_config_shadow_softness(&config),
            gp_config_int(&config,"Bloom","Strength")};
        /* Soft shadows were retired on 10 December 2026; docs/SHADOWS.md#retired-soft-shadows. */
        if(gp_config_int(&config,"Shadows","SoftnessPixels") && !gp_config_shadow_softness(&config))
            fprintf(stderr,"[native-render] [Shadows] SoftnessPixels=%d ignored: soft shadows were retired on 10 December 2026 "
                           "and need [Shadows] EnableAbandonedSoftShadows=true (docs/SHADOWS.md#retired-soft-shadows)\n",
                    gp_config_int(&config,"Shadows","SoftnessPixels"));
        else if(gp_config_shadow_softness(&config))
            fprintf(stderr,"[native-render] Abandoned soft shadows unlocked by [Shadows] EnableAbandonedSoftShadows; this unfinished feature is unsupported\n");
        if(!gp_render_configure(&options)){fprintf(stderr,"[native-render] %s\n",gp_render_error());return 64;}
        gp_render_bloom_set_enabled(!legacy_renderer && gp_config_int(&config,"Bloom","Enabled"));
        gp_render_shutter_enable(!strcmp(gp_config_string(&config,"Graphics","BlurMode"),"remastered"));
        gp_render_shutter_intensity(gp_config_int(&config,"Graphics","BlurIntensity"));
        const char *haze=gp_config_string(&config,"Graphics","Haze");
        gp_native_haze_configure(gp_config_int(&config,"Native","ConfigVersion")<2?2:!strcmp(haze,"original")?1:!strcmp(haze,"atmospheric")?2:0);
        gp_render_haze_original(gp_config_int(&config,"Native","ConfigVersion")>=2&&!strcmp(haze,"original"));
        if(!gp_frontend_images_configure(gp_config_int(&config,"Frontend","Enabled"),menu_pack,error,sizeof error)) {
            fprintf(stderr,"[native-frontend] %s\n",error);
            if(!gp_config_int(&config,"Frontend","Enabled"))return 64;
            presentation_failed(&config,GP_PACK_MENUS);gp_menu_fonts_configure(NULL);
            if(!gp_frontend_images_configure(0,menu_pack,error,sizeof error)){fprintf(stderr,"[native-frontend] %s\n",error);return 64;}
        }
        if(!gp_render_crt_configure(!legacy_renderer && gp_config_int(&config,"CRT","Enabled"),monitor_pack)){
            fprintf(stderr,"[native-crt] %s\n",gp_render_error());return 64;
        }
        hle_screen_native_point_hook=gp_render_crt_map_pointer;
        hle_screen_native_prepare_hook=native_graphics_prepare;
        hle_screen_native_open_hook=native_graphics_open;
        hle_screen_native_present_hook=native_graphics_present;
        hle_screen_native_close_hook=native_graphics_close;
#ifdef _WIN32
        native_game_thread=SDL_ThreadID();native_graphics_closed=0;
        hle_on_exit=native_shutdown_on_exit;
#else
        hle_on_exit=restore_desktop_on_exit;
#endif
    }
    gp_crash_context_event("opening SDL window and renderer");
    int initial_fullscreen=config.loaded && gp_config_int(&config,"Display","Fullscreen");
    /* Open at the requested windowed size before entering an exclusive mode.
     * SDL can then restore a normal window when the player leaves fullscreen. */
    if(native_renderer && gp_config_int(&config,"Native","ConfigVersion")>=2 &&
       !strcmp(gp_config_string(&config,"Display","ResolutionMode"),"fixed"))initial_fullscreen=0;
    if(hle_screen_open("G-Police: Recommissioned",initial_fullscreen,getenv("GP_HEADLESS")!=NULL)) return 3;
    gp_app_icon_apply((SDL_Window *)hle_screen_window());
    if(native_renderer)gp_graphics_display_open(&config);
    hle_set_pump_hook(gp_pump);
#ifdef GP_WINDOWS_STARTUP_PREFLIGHT
    if(preflight_stage==GP_WINDOWS_PREFLIGHT_H1) {
        gp_windows_startup_preflight_checkpoint("H1",0,0,0,0,SDL_WasInit(0),0);
        free(exe);free(data);free(save);return 0;
    }
#endif
    gp_crash_context_event("loading OEM snapshot");
    uint32_t entry=gp_load_snapshot(exe);
    if (!entry) return 2;
#ifdef GP_WINDOWS_STARTUP_PREFLIGHT
    unsigned preflight_handlers=0,preflight_traps=0;
    if(preflight_stage>=GP_WINDOWS_PREFLIGHT_H2) {
        if(!gp_windows_startup_preflight_verify_bindings(exe,entry,&preflight_handlers,&preflight_traps)) {
            fprintf(stderr,"[phase1g4b] S6 IMPORT_BINDING_STATE_MISMATCH entry=0x%08x\n",entry);
            return 2;
        }
        if(preflight_stage==GP_WINDOWS_PREFLIGHT_H2) {
            gp_windows_startup_preflight_checkpoint("H2",entry,1,preflight_handlers,preflight_traps,SDL_WasInit(0),0);
            free(exe);free(data);free(save);return 0;
        }
    }
#endif
    if(!gp_ship_collisions_configure(gp_config_int(&config,"Gameplay","CivilianShipCollisions"))) {
        fprintf(stderr,"[ship-collisions] Unexpected OEM collision profiles\n");return 2;
    }
    if(native_renderer) {
        gp_oem_memory memory=gp_oem_runtime_memory();
        const gp_native_session_options options={gp_config_int(&config,"Display","GameWidth"),
            gp_config_int(&config,"Display","GameHeight"),1,2147483648.f};
        if(!gp_native_session_attach(&memory,&options)){fprintf(stderr,"[native-render] Cannot attach diagnostic engine session\n");return 3;}
        if(!gp_native_shadow_live_configure(gp_config_int(&config,"Shadows","Setting"),
            (unsigned)gp_config_int(&config,"Shadows","DrawDistancePercent"),
            gp_config_int(&config,"Shadows","Setting")==1?255:(unsigned)(gp_config_int(&config,"Shadows","OpacityPercent")*255+50)/100)){
            fprintf(stderr,"[native-shadow] Invalid native shadow settings\n");return 64;
        }
        {const int level=effects_level(&config);gp_weapon_fx_configure(level);gp_render_surface_level(level);}
        gp_surface_lamps_ground_enabled(gp_config_int(&config,"Graphics","GroundLighting"));
        if(!gp_frontend_images_attach(&memory)){fprintf(stderr,"[native-frontend] Cannot attach native image resources\n");return 3;}
        if(!gp_native_movie_attach(&memory,gp_config_int(&config,"Movies","ScaleToHeight"))){fprintf(stderr,"[native-movie] Cannot attach native movie output\n");return 3;}
        if(!gp_fps_overlay_configure(gp_config_int(&config,"Overlay","ShowFPS"),100,1))return 64;
        gp_native_engine_overlay(native_graphics_overlay);
        gp_native_engine_after_frame(gp_graphics_menu_present);
    }
    gp_controls_init(save);
    gp_demo_tools_history_enabled(gp_config_int(&config,"Demo","RecordHistory"));
    gp_demo_tools_init(save);
    gp_demo_bar_configure(gp_config_int(&config,"Demo","ShowControls"));
    atexit(gp_demo_tools_shutdown);
    gp_debug_tools_level_selection_configure(gp_config_int(&config,"Debug","LevelSelection"));
    if(config.loaded) {
        gp_controls_configure(&config);
        gp_keyboard_configure(&config);
        /* Schema 2: the HD HUD is the artwork pack and never pairs vector text
         * with the original artwork. Schema 1 keeps its separate VectorText. */
        gp_hud_text_configure(gp_config_int(&config,"Native","ConfigVersion")<2&&!gp_hud_art_enabled()&&gp_config_int(&config,"HUD","VectorText"),gp_config_int(&config,"HUD","TextStrokePercent"));
        gp_map_text_configure((gp_config_int(&config,"Native","ConfigVersion")<2||gp_config_int(&config,"HUD","Remastered"))&&gp_config_int(&config,"HUD","ScaleMap"));
        if(!gp_projection_configure(gp_config_int(&config,"Camera","HorPlus"),gp_config_int(&config,"Camera","FOVScalePercent")))return 64;
        if(gp_config_int(&config,"Native","ConfigVersion")>=2)gp_projection_configure_degrees(gp_config_int(&config,"Camera","FOVDegrees"));
        if(native_renderer)gp_control_menu_configure(native_config_file,mouse_settings_applied);
        else gp_mouse_menu_configure(native_config_file,&config,mouse_settings_applied,NULL);
        if(native_renderer){
            gp_gameplay_menu_configure(native_config_file,&config);
            gp_graphics_menu_configure(native_config_file,&config,graphics_settings_apply);
        }
        if(!configure_world(&config,native_renderer && gp_render_atmosphere_shaders())){fprintf(stderr,"[world] Invalid native world settings\n");return 64;}
        {const char *g=gp_config_string(&config,"Graphics","GroundDetail");int mode=!strcmp(g,"sharp")?1:!strcmp(g,"fast")?2:0;gp_world_ground_detail(mode);gp_render_ground_textures(mode!=0&&gp_config_int(&config,"Graphics","FullDetail"));}
        gp_camera_tools_configure(gp_config_int(&config,"FreeCamera","Enabled"),
            gp_config_int(&config,"FreeCamera","Speed"),gp_config_int(&config,"FreeCamera","Sensitivity"),
            gp_config_int(&config,"FreeCamera","InvertY"),gp_config_int(&config,"HUD","Visible"),gp_config_int(&config,"Debug","FOVNumpad"));
    }
#ifdef GP_WINDOWS_STARTUP_PREFLIGHT
    if(preflight_stage==GP_WINDOWS_PREFLIGHT_H3) {
        unsigned handlers=0,traps=0;
        if(!gp_windows_startup_preflight_verify_bindings(exe,entry,&handlers,&traps)) {
            fprintf(stderr,"[phase1g4b] S6 IMPORT_BINDING_CHANGED_BEFORE_ENTRY entry=0x%08x\n",entry);
            return 2;
        }
        gp_windows_startup_preflight_checkpoint("H3",entry,1,handlers,traps,SDL_WasInit(0),
                                                 gp_demo_tools_directory_ready());
        if(gp_windows_startup_preflight_probe_requested())
            (void)hle_call_guest(entry,0,NULL);
        if(!gp_windows_startup_preflight_execute_requested()) {
            free(exe);free(data);free(save);return 0;
        }
        fprintf(stderr,"[phase1g5] GUEST_EXECUTION_ARMED entry=0x%08x handlers=%u traps=%u headless=0\n",
                entry,handlers,traps);
        fflush(stderr);
    }
#endif
    gp_crash_context_event("entering OEM game");
    fprintf(stderr,"[gpolice] Running AOT compiled PC entry 0x%08x\n",entry);
    return (int)hle_call_guest(entry,0,NULL);
}

static int native_main(int argc,char **argv) {
    if(gp_crash_install()<0){perror("crash reporting");return 1;}
    char *environment_config=gp_host_getenv_path("GP_NATIVE_CONFIG");
    int status=run_game(argc,argv,environment_config);
    free(environment_config);
    if(status && (argc==4 || argc==5))gp_crash_exit_status(status);
    return status;
}
#ifdef _WIN32
int wmain(int argc,wchar_t **argv) {
    char **utf8=gp_windows_utf8_arguments(argc,argv);
    if(!utf8){fprintf(stderr,"[startup] Cannot decode Windows command line as UTF-8\n");return 64;}
    int status=native_main(argc,utf8);
    gp_windows_free_arguments(argc,utf8);return status;
}
#else
int main(int argc,char **argv){return native_main(argc,argv);}
#endif
