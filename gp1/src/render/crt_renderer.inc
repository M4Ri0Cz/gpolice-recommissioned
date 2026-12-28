/* Renderer-owned GPU composition, included after the ordinary draw helpers.
 * The retained scene target is never modified by CRT or screen-space text. */
#include "crt_shaders.inc"
#include "../host_path_io.h"
#include "../../../shared/hud_glyphs.h"
typedef struct {GLuint framebuffer,texture;int width,height;} crt_target;
static struct {
    int enabled,valid,dirty,output_valid,output_changed,asset_failed;
    char asset[4096];
    GLuint program,blur_program,vao,room;
    GLint source_rect,screen_rect,scene_rect,output_size,environment,has_motion,lamp_gain;
    GLint blur_rect,blur_direction,blur_extract;
    crt_target output,glow[2];
    gp_crt_state state;
    gp_crt_view view;
    SDL_atomic_t short_transition, movie_input;
    double last_composite, refresh_period;
    char overlay[32],rendered_overlay[32];
} crt;
static double crt_now(void){return (double)SDL_GetPerformanceCounter()/SDL_GetPerformanceFrequency();}
static void crt_drop(crt_target *t){
    if(t->framebuffer)gl_DeleteFramebuffers(1,&t->framebuffer);
    if(t->texture)gl_DeleteTextures(1,&t->texture);
    memset(t,0,sizeof *t);
}
static int crt_allocate(crt_target *t,int width,int height,int linear_light){
    if(t->framebuffer&&t->width==width&&t->height==height)return 1;
    crt_drop(t);
    if(!new_texture_name(&t->texture,"CRT target"))return 0;
    gl_BindTexture(GL_TEXTURE_2D,t->texture);
    gl_TexImage2D(GL_TEXTURE_2D,0,linear_light?GL_RGBA16F:GL_RGB8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    gl_GenFramebuffers(1,&t->framebuffer);gl_BindFramebuffer(GL_FRAMEBUFFER,t->framebuffer);
    gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t->texture,0);
    if(gl_CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){crt_drop(t);return fail("CRT framebuffer allocation failed");}
    t->width=width;t->height=height;return check_gl("CRT target");
}
static uint32_t crt_word(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
#include "crt_motion.inc"
static uint8_t *crt_read_asset(const char *path){
    FILE *f=gp_host_fopen(path,"rb");if(!f){fail("Cannot open CRT monitor asset: %s",path);return NULL;}
    uint8_t header[20];size_t bytes=2773u*1191u*3u;
    uint8_t *data=NULL;
    if(fread(header,1,20,f)!=20||memcmp(header,"GPCRT01\0",8)||
       crt_word(header+8)!=2773||crt_word(header+12)!=1191||crt_word(header+16)!=0xa31cd9b1u)goto bad;
    data=malloc(bytes);if(!data||fread(data,1,bytes,f)!=bytes||fgetc(f)!=EOF)goto bad;
    uint32_t crc=~0u;
    for(size_t i=0;i<bytes;i++){crc^=data[i];for(int bit=0;bit<8;bit++)crc=(crc>>1)^(0xedb88320u&-(crc&1u));}
    if((crc^~0u)!=crt_word(header+16))goto bad;
    fclose(f);return data;
bad:
    fclose(f);free(data);fail("Invalid or damaged CRT monitor asset: %s",path);return NULL;
}
int gp_render_crt_configure(int enabled,const char *path){
    if(r.context)return fail("Configure CRT before opening the renderer");
    if(enabled&&(!path||strlen(path)>=sizeof crt.asset))return fail("Invalid CRT asset path");
    crt.enabled=!!enabled;crt.asset[0]=0;crt.asset_failed=0;
    if(path&&strlen(path)<sizeof crt.asset)snprintf(crt.asset,sizeof crt.asset,"%s",path);
    memset(&crt.state,0,sizeof crt.state);crt.valid=crt.dirty=0;
    crt.output_valid=crt.output_changed=0;crt.overlay[0]=crt.rendered_overlay[0]=0;
    return 1;
}
static GLuint crt_program(const char *fragment){
    const char *vertex="#version 130\nout vec2 coord;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);coord=p;gl_Position=vec4(p*2-1,0,1);}";
    GLuint vs=shader(GL_VERTEX_SHADER,vertex),fs=shader(GL_FRAGMENT_SHADER,fragment);
    if(!vs||!fs){if(vs)gl_DeleteShader(vs);if(fs)gl_DeleteShader(fs);return 0;}
    GLuint p=gl_CreateProgram();gl_AttachShader(p,vs);gl_AttachShader(p,fs);link_program(p);
    gl_DeleteShader(vs);gl_DeleteShader(fs);GLint ok=0;gl_GetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){char log[1024];gl_GetProgramInfoLog(p,sizeof log,NULL,log);fail("CRT shader link: %s",log);gl_DeleteProgram(p);return 0;}
    return p;
}
static int crt_open(void){
    if(!crt.enabled)return 1;
    /* A monitor pack that passed the start-up check but fails here (a pixel
     * checksum, or a file changed since) turns the CRT off instead of stopping
     * the game; main.c then shows HD 4:3 (docs/GRAPHICS-MENU.md#hd-presentation). */
    uint8_t *data=crt_read_asset(crt.asset);if(!data){crt.enabled=0;crt.asset_failed=1;return 1;}
    if(!new_texture_name(&crt.room,"CRT room")){free(data);return 0;}
    gl_ActiveTexture(GL_TEXTURE0);gl_BindTexture(GL_TEXTURE_2D,crt.room);
    gl_PixelStorei(GL_UNPACK_ALIGNMENT,1);
    gl_TexImage2D(GL_TEXTURE_2D,0,GL_RGB8,2773,1191,0,GL_RGB,GL_UNSIGNED_BYTE,data);free(data);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);gl_GenerateMipmap(GL_TEXTURE_2D);
    crt.program=crt_program(crt_composite_source);crt.blur_program=crt_program(crt_glow_source);
    if(!crt.program||!crt.blur_program)return 0;
    gl_GenVertexArrays(1,&crt.vao);
    gl_UseProgram(crt.program);
    gl_Uniform1i(gl_GetUniformLocation(crt.program,"source_image"),0);
    gl_Uniform1i(gl_GetUniformLocation(crt.program,"room_image"),1);
    gl_Uniform1i(gl_GetUniformLocation(crt.program,"glow_image"),2);
    gl_Uniform1i(gl_GetUniformLocation(crt.program,"room_motion"),3);
    crt.lamp_gain=gl_GetUniformLocation(crt.program,"lamp_gain");
    crt.has_motion=gl_GetUniformLocation(crt.program,"has_motion");
    crt.source_rect=gl_GetUniformLocation(crt.program,"source_rect");
    crt.screen_rect=gl_GetUniformLocation(crt.program,"screen_rect");
    crt.scene_rect=gl_GetUniformLocation(crt.program,"scene_rect");
    crt.output_size=gl_GetUniformLocation(crt.program,"output_size");
    crt.environment=gl_GetUniformLocation(crt.program,"environment");
    gl_UseProgram(crt.blur_program);gl_Uniform1i(gl_GetUniformLocation(crt.blur_program,"source_image"),0);
    crt.blur_rect=gl_GetUniformLocation(crt.blur_program,"source_rect");
    crt.blur_direction=gl_GetUniformLocation(crt.blur_program,"direction");
    crt.blur_extract=gl_GetUniformLocation(crt.blur_program,"extract");
    gl_BindVertexArray(r.vao);gl_UseProgram(r.program);
    SDL_DisplayMode mode={0};int display=SDL_GetWindowDisplayIndex(r.window);
    int hz=display>=0&&SDL_GetCurrentDisplayMode(display,&mode)==0?mode.refresh_rate:0;
    crt.refresh_period=1.0/(hz>=24&&hz<=1000?hz:60);
    fprintf(stderr,"[native-crt] reported display refresh %d Hz; idle animation interval %.3f ms\n",hz,crt.refresh_period*1000);
    fprintf(stderr,"[native-crt] SDR VGA 480-line treatment, original monitor asset, 1-second transitions enabled\n");
    return check_gl("CRT initialization");
}
static void crt_close(void){
    hq_release();
    crt_drop(&crt.output);crt_drop(&crt.glow[0]);crt_drop(&crt.glow[1]);
    if(crt.program)gl_DeleteProgram(crt.program);if(crt.blur_program)gl_DeleteProgram(crt.blur_program);
    if(crt.vao)gl_DeleteVertexArrays(1,&crt.vao);if(crt.room)gl_DeleteTextures(1,&crt.room);
    crt.program=crt.blur_program=crt.vao=crt.room=0;crt.valid=crt.dirty=0;
    crt.output_valid=crt.output_changed=0;
    memset(&crt.state,0,sizeof crt.state);crt.overlay[0]=0;
    SDL_AtomicSet(&crt.movie_input,0);SDL_AtomicSet(&crt.short_transition,0);
}
int gp_render_crt_enabled(void){return crt.enabled;}
int gp_render_crt_asset_failed(void){return crt.asset_failed;}
void gp_render_crt_content(gp_crt_mode mode){
    if(!crt.enabled||startup_black())return;
    if(mode<GP_CRT_MENU||mode>GP_CRT_GAME)return;
    if(crt.state.initialized&&crt.state.mode==mode)return;
    gp_crt_select(&crt.state,mode,crt_now());
    SDL_AtomicSet(&crt.movie_input,mode==GP_CRT_MOVIE);
    if(SDL_AtomicSet(&crt.short_transition,0)&&(mode==GP_CRT_MENU||mode==GP_CRT_DETAIL))crt.state.duration=.25;
    crt.dirty=1;
    fprintf(stderr,"[native-crt] view=%s target=%.2f duration=%.2f\n",
        mode==GP_CRT_MENU?"menu":mode==GP_CRT_DETAIL?"submenu":mode==GP_CRT_MOVIE?"movie":mode==GP_CRT_LOADING?"loading":"game",crt.state.to,crt.state.duration);
}
static void crt_hint_skip(void){if(crt.enabled&&SDL_AtomicGet(&crt.movie_input))SDL_AtomicSet(&crt.short_transition,1);}
static void crt_begin(gp_render_phase phase){
    crt.overlay[0]=0;
    if(phase==GP_RENDER_GAME)gp_render_crt_content(GP_CRT_GAME);
    else if(!crt.state.initialized)gp_render_crt_content(GP_CRT_MENU);
}
void gp_render_screen_label(const char *label){
    snprintf(crt.overlay,sizeof crt.overlay,"%s",label?label:"");
}
int gp_render_crt_map_pointer(int x,int y,int *gx,int *gy){
    if(!crt.enabled||!crt.valid||r.frame_phase!=GP_RENDER_FRONTEND)return 0;
    gp_crt_map_point(&crt.view,(float)x,(float)y,r.info.logical_width,r.info.logical_height,gx,gy);
    return 1; /* Outside the glass is handled as (-1,-1), not clamped to a button. */
}
static int crt_animation_pending(void){
    double now=crt_now();
    if(!crt.enabled||!crt.valid||r.frame_phase!=GP_RENDER_FRONTEND)return 0;
    if(crt.view.environment>0 && hq.file && hq.frame!=hq_frame(now))return 1;
    return (crt.state.from!=crt.state.to||crt.state.environment_from!=crt.state.environment_to)&&crt.last_composite<crt.state.started+crt.state.duration&&
        now-crt.last_composite>=crt.refresh_period;
}
static int crt_output_changed(void){return crt.output_changed;}
static void crt_presented(void){crt.output_changed=0;}
static int crt_draw_label(void){
    if(!crt.overlay[0])return 1;
    /* Original vector glyph design in physical output pixels, after CRT. */
    int scale=r.info.drawable_height/240;if(scale<2)scale=2;if(scale>16)scale=16;
    int margin=scale*2,x=r.info.drawable_width-margin-(int)strlen(crt.overlay)*6*scale,y=margin;
    gp_render_vertex v[2048];uint32_t ix[2048];size_t used=0;
    for(size_t n=0;crt.overlay[n];n++,x+=6*scale){
        unsigned ch=(unsigned char)crt.overlay[n];if(ch<42||ch>90)continue;
        unsigned first=text_glyphs[ch-42].first,count=text_glyphs[ch-42].count;
        for(unsigned j=0;j<count;j++){
            const unsigned char *s=text_segments[first+j];
            int x0=x+scale/2+(s[0]*scale+1)/2,y0=y+scale/2+(s[1]*scale+1)/2;
            int x1=x+scale/2+(s[2]*scale+1)/2,y1=y+scale/2+(s[3]*scale+1)/2;
            int thickness=(scale+2)/3;
            for(int k=0;k<thickness;k++){
                int offset=k-thickness/2,ox=abs(y1-y0)>abs(x1-x0)?offset:0,oy=ox?0:offset;
                if(used+2>2048)return fail("Screen label exceeds bounded glyph storage");
                v[used]=(gp_render_vertex){x0+ox,y0+oy,0,1,0,0,{255,255,255,255}};ix[used]=(uint32_t)used;used++;
                v[used]=(gp_render_vertex){x1+ox,y1+oy,0,1,0,0,{255,255,255,255}};ix[used]=(uint32_t)used;used++;
            }
        }
    }
    gl_BindVertexArray(r.vao);gl_UseProgram(r.program);
    gl_Uniform2f(r.size_uniform,(float)r.info.drawable_width,(float)r.info.drawable_height);
    const gp_render_material material={GP_BLEND_OFF,0,0,0};const uint8_t fog[3]={0};
    return !used||submit_gpu(GL_LINES,&material,0,v,used,ix,used,1,fog);
}
static int crt_compose(int source_changed){
    if(startup_black())return 1;
    int active=crt.enabled&&r.frame_phase==GP_RENDER_FRONTEND;
    if(!active&&!crt.overlay[0]){crt.output_valid=crt.output_changed=0;return 1;}
    int w=r.info.drawable_width,h=r.info.drawable_height;
    double now=crt_now();float zoom=gp_crt_position(&crt.state,now);
    float environment=gp_crt_environment(&crt.state,now);
    int motion_due=active && environment>0 && (!hq.attempted || (hq.file && hq.frame!=hq_frame(now)));
    if(!motion_due&&!source_changed&&!crt.dirty&&crt.output_valid&&crt.output.width==w&&crt.output.height==h&&
       (!active||(zoom==crt.view.zoom&&environment==crt.view.environment))&&!strcmp(crt.overlay,crt.rendered_overlay)){
        r.present_framebuffer=crt.output.framebuffer;return 1;
    }
    gl_ActiveTexture(GL_TEXTURE0);
    if(!crt_allocate(&crt.output,w,h,0))return 0;
    gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);gl_Disable(GL_STENCIL_TEST);
    gl_Disable(GL_BLEND);gl_Disable(GL_SCISSOR_TEST);gl_Disable(GL_CULL_FACE);
    gl_Disable(GL_FRAMEBUFFER_SRGB);gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    if(active){
        if(!crt_allocate(&crt.glow[0],320,240,1)||!crt_allocate(&crt.glow[1],320,240,1))return 0;
        gl_BindVertexArray(crt.vao);
        float sx=(float)r.info.x/w,sy=(float)(h-r.info.y-r.info.height)/h;
        float sw=(float)r.info.width/w,sh=(float)r.info.height/h;
        if(source_changed||!crt.valid){
            gl_UseProgram(crt.blur_program);gl_Viewport(0,0,320,240);
            for(int i=0;i<2;i++){
                gl_BindFramebuffer(GL_FRAMEBUFFER,crt.glow[i].framebuffer);
                gl_ActiveTexture(GL_TEXTURE0);gl_BindTexture(GL_TEXTURE_2D,i?crt.glow[0].texture:r.resolved.colour);
                gl_Uniform4f(crt.blur_rect,i?0:sx,i?0:sy,i?1:sw,i?1:sh);
                gl_Uniform2f(crt.blur_direction,i?0:1.f/320,i?1.f/240:0);
                gl_Uniform1i(crt.blur_extract,!i);gl_DrawArrays(GL_TRIANGLES,0,3);
            }
        }
        crt.view=gp_crt_geometry(w,h,zoom);crt.view.environment=environment;
        gl_BindFramebuffer(GL_FRAMEBUFFER,crt.output.framebuffer);gl_Viewport(0,0,w,h);
        gl_UseProgram(crt.program);
        gl_ActiveTexture(GL_TEXTURE0);gl_BindTexture(GL_TEXTURE_2D,r.resolved.colour);
        gl_ActiveTexture(GL_TEXTURE1);gl_BindTexture(GL_TEXTURE_2D,crt.room);
        gl_ActiveTexture(GL_TEXTURE2);gl_BindTexture(GL_TEXTURE_2D,crt.glow[1].texture);
        gl_ActiveTexture(GL_TEXTURE3);
        int motion=environment>0 && hq_bind(now);
        gl_Uniform1i(crt.has_motion,motion);
        gl_Uniform2f(crt.lamp_gain,motion?hq.left_lamp:1.f,motion?hq.right_lamp:1.f);
        gl_Uniform4f(crt.source_rect,sx,sy,sw,sh);
        gl_Uniform4f(crt.screen_rect,crt.view.x,crt.view.y,crt.view.width,crt.view.height);
        gl_Uniform4f(crt.scene_rect,crt.view.scene_x,crt.view.scene_y,2773*crt.view.scale,1191*crt.view.scale);
        gl_Uniform2f(crt.output_size,(float)w,(float)h);gl_Uniform1f(crt.environment,crt.view.environment);
        gl_DrawArrays(GL_TRIANGLES,0,3);crt.valid=1;crt.dirty=0;crt.last_composite=crt_now();
    }else{
        gl_BindFramebuffer(GL_READ_FRAMEBUFFER,r.present_framebuffer);
        gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,crt.output.framebuffer);
        gl_BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    }
    gl_BindFramebuffer(GL_FRAMEBUFFER,crt.output.framebuffer);gl_Viewport(0,0,w,h);
    gl_ActiveTexture(GL_TEXTURE0);
    if(!crt_draw_label())return 0;
    crt.output_valid=crt.output_changed=1;
    memcpy(crt.rendered_overlay,crt.overlay,sizeof crt.overlay);
    r.present_framebuffer=crt.output.framebuffer;
    gl_BindVertexArray(r.vao);gl_UseProgram(r.program);
    gl_Uniform2f(r.size_uniform,(float)r.info.logical_width,(float)r.info.logical_height);
    return check_gl("CRT / screen label composition");
}

int gp_render_crt_select(int enabled){
 if(!owner()||r.frame_open)return fail("CRT style change requires a completed frame");
 if(enabled&&!crt.program){crt.enabled=1;if(!crt_open()){crt.enabled=0;return 0;}if(!crt.enabled)return 0;}
 crt.enabled=!!enabled;crt.dirty=1;crt.output_valid=0;memset(&crt.state,0,sizeof crt.state);return 1;
}
