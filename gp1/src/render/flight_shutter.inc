/* Remastered flight blur (docs/FLIGHT-BLUR.md). The world's depth gives each
 * pixel's movement across the exposure; the sharp world is copied once and the
 * gather writes the blurred world back before the cockpit and HUD draw. */
#include "flight_shutter_glsl.h"
enum { SHARP, MOTION, BLOCK_MAX, TILE_MAX, NEIGHBOUR_MAX, SHUTTER_TARGETS };
enum { VELOCITY_PASS, REDUCE_PASS, GATHER_PASS, SHUTTER_PROGRAMS };
/* The first reduction takes 8 x 8 pixel blocks; the longest trail at Blur
 * Intensity 100 % is this share of the drawable height, as in the sequel.
 * 100 % doubles every displacement the exposure records, so it has twice the
 * 10 December 2026 trails and 50 % has them. */
enum { SHUTTER_BLOCK=8 };
static const float shutter_longest_trail=.06f,shutter_full_gain=2.f;
/* Player speeds (original units per second) where the shutter starts to open
 * and where it is fully open: the Havoc cruises at about 30,800 under full
 * thrust (Mission 1, docs/FLIGHT-BLUR.md). The sequel's craft are faster, so
 * its thresholds are higher; the curve is the same. */
#define SHUTTER_SLOW 2700.f
#define SHUTTER_FAST 30000.f
static struct {
    GLuint texture[SHUTTER_TARGETS], fbo[SHUTTER_TARGETS], depth, program[SHUTTER_PROGRAMS];
    GLint projection, planes, rotation, translation, bounds, craft_matrix, craft_offset, craft_low, craft_high;
    GLint reduce_stage, reduce_block, pixels, reduce_longest;
    GLint scene_rect, gather_pixels, gather_longest, tile_size;
    int width,height,view[4],logical_w,logical_h,samples,valid,pending,failed,tile_block;
    float longest;
    Uint32 last_world_ms;
    float impact;
    gp_shutter_pose current,previous;
} shutter;
static int shutter_enabled;
/* Read only the resolved world depth, before the blur gather and HUD.
 * -1 means that no sample was available. Allow for a point inside a hull. */
static const double *(*film_focus)(void);
static int film_visible=-1;
void gp_render_film_probe(const double *(*focus)(void)){film_focus=focus;}
int gp_render_film_visibility(void){int v=film_visible;film_visible=-1;return v;}
static void film_sample(const gp_shutter_pose *a,GLuint fbo,int h){
    const double *target=film_focus();
    if(!target)return;
    double eye[3]={0};
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)
        eye[i]+=(target[j]-a->position[j])*a->basis[3*j+i]/16384.;
    film_visible=0;
    if(eye[2]<=0)return;
    double x=a->origin_x+.5*a->focal_x*eye[0]/eye[2];
    double y=a->origin_y-.5*a->focal_y*eye[1]/eye[2];
    if(x<0||y<0||x>=r.info.logical_width||y>=r.info.logical_height)return;
    float depth=0;
    gl_BindFramebuffer(GL_READ_FRAMEBUFFER,fbo);
    gl_ReadPixels(r.info.x+(int)(x*r.info.width/r.info.logical_width),
        h-1-r.info.y-(int)(y*r.info.height/r.info.logical_height),1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&depth);
    double z=16./((1.-depth)/a->near_z+depth/a->far_z);
    film_visible=z+2600.+eye[2]*.03>=eye[2];
}
/* [Graphics] BlurIntensity as a share of the longest trails, 0.1..1. */
static float shutter_share=1.f;
static void shutter_reset(void){shutter.valid=shutter.pending=0;}
void gp_render_shutter_intensity(int percent){
    shutter_share=(percent<10?10:percent>100?100:percent)/100.f;
}
void gp_render_shutter_enable(int enabled){
    if(shutter_enabled!=!!enabled){shutter_reset();shutter.failed=0;}
    shutter_enabled=!!enabled;
}
int gp_render_shutter_enabled(void){return shutter_enabled&&!legacy_mode&&!shutter.failed;}
void gp_render_shutter_pose(const gp_shutter_pose *pose){
    if(!pose){shutter_reset();return;}
    shutter.current=*pose;shutter.pending=1;
}
/* The legacy renderer cannot run the shutter, and Graphics Setup greys the
 * row out there. A settings file that still asks for it draws as Off. */
static void shutter_legacy_frame(void){
    static int logged;
    if(shutter_enabled&&!logged){
        logged=1;
        fprintf(stderr,"[shutter] Remastered flight blur needs the OpenGL 3.0 renderer; the legacy renderer draws flight without blur\n");
    }
}
static void shutter_begin(void){
    /* GP1 opens auxiliary render frames between successive flight worlds. Only
     * a complete world owns a pose or can invalidate the previous one. */
    shutter.pending=0;
    if(!shutter_enabled && shutter.width)shutter_close();
}
static void shutter_close(void){
    if(gl_DeleteTextures){gl_DeleteTextures(SHUTTER_TARGETS,shutter.texture);gl_DeleteTextures(1,&shutter.depth);}
    if(gl_DeleteFramebuffers)gl_DeleteFramebuffers(SHUTTER_TARGETS,shutter.fbo);
    for(int i=0;i<SHUTTER_PROGRAMS;i++)if(shutter.program[i])gl_DeleteProgram(shutter.program[i]);
    memset(&shutter,0,sizeof shutter);
}
static void shutter_texture(GLuint name,GLint format,int w,int h){
    int depth=format==GL_DEPTH24_STENCIL8;
    gl_BindTexture(GL_TEXTURE_2D,name);
    gl_TexImage2D(GL_TEXTURE_2D,0,format,w,h,0,depth?GL_DEPTH_STENCIL:GL_RGBA,
                  depth?GL_UNSIGNED_INT_24_8:GL_UNSIGNED_BYTE,NULL);
    GLint filter=format==GL_RGB8?GL_LINEAR:GL_NEAREST;
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    gl_TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
}
static void shutter_sampler(GLuint program,const char *name,int unit){
    gl_Uniform1i(gl_GetUniformLocation(program,name),unit);
}
static int shutter_allocate(int w,int h){
    static const char vs[]="#version 130\nout vec2 texcoord;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);texcoord=p;gl_Position=vec4(p*2.-1.,0,1);}";
    const char *fs[]={shutter_motion_glsl,shutter_max_glsl,shutter_gather_glsl};
    for(int i=0;i<SHUTTER_PROGRAMS;i++){
        GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs[i]);
        if(!v||!f){if(v)gl_DeleteShader(v);if(f)gl_DeleteShader(f);return 0;}
        GLuint p=shutter.program[i]=gl_CreateProgram();
        gl_AttachShader(p,v);gl_AttachShader(p,f);gl_LinkProgram(p);gl_DeleteShader(v);gl_DeleteShader(f);
        GLint linked;gl_GetProgramiv(p,GL_LINK_STATUS,&linked);
        if(!linked){char log[1024];gl_GetProgramInfoLog(p,sizeof log,NULL,log);return fail("Flight shutter link: %s",log);}
        gl_UseProgram(p);
        if(i==VELOCITY_PASS){
            shutter_sampler(p,"depthImage",0);
            shutter.projection=gl_GetUniformLocation(p,"projection");
            shutter.planes=gl_GetUniformLocation(p,"planes");
            shutter.rotation=gl_GetUniformLocation(p,"eyeToPrevious");
            shutter.translation=gl_GetUniformLocation(p,"eyeOffset");
            shutter.bounds=gl_GetUniformLocation(p,"sceneRect");
            shutter.craft_matrix=gl_GetUniformLocation(p,"craftFromEye");
            shutter.craft_offset=gl_GetUniformLocation(p,"craftOffset");
            shutter.craft_low=gl_GetUniformLocation(p,"craftLow");
            shutter.craft_high=gl_GetUniformLocation(p,"craftHigh");
        }else if(i==REDUCE_PASS){
            shutter_sampler(p,"vectors",0);shutter.pixels=gl_GetUniformLocation(p,"viewportPixels");
            shutter.reduce_stage=gl_GetUniformLocation(p,"stage");shutter.reduce_block=gl_GetUniformLocation(p,"block");
            shutter.reduce_longest=gl_GetUniformLocation(p,"maximumLength");
        }else{
            shutter_sampler(p,"sceneImage",0);shutter_sampler(p,"motionImage",1);shutter_sampler(p,"tileImage",2);
            shutter.scene_rect=gl_GetUniformLocation(p,"sceneRect");
            shutter.gather_pixels=gl_GetUniformLocation(p,"viewportPixels");
            shutter.gather_longest=gl_GetUniformLocation(p,"maximumLength");
            shutter.tile_size=gl_GetUniformLocation(p,"tileSize");
        }
    }
    /* A tile is at least the longest trail at full intensity: the 3 x 3
     * tiles around a pixel hold every surface whose trail can reach it, at
     * any Blur Intensity. */
    shutter.longest=fmaxf(4.f,shutter_longest_trail*h);
    shutter.tile_block=(int)ceilf(shutter.longest/SHUTTER_BLOCK);
    if(shutter.tile_block<1)shutter.tile_block=1;
    const int tile=SHUTTER_BLOCK*shutter.tile_block;
    gl_ActiveTexture(GL_TEXTURE0);
    static const char *const labels[SHUTTER_TARGETS]={"SHARP","MOTION","BLOCK_MAX","TILE_MAX","NEIGHBOUR_MAX"};
    if(r.info.samples){
        if(!new_texture_name(&shutter.depth,"flight shutter depth"))return 0;
        shutter_texture(shutter.depth,GL_DEPTH24_STENCIL8,w,h);
    }
    gl_GenTextures(SHUTTER_TARGETS,shutter.texture);
    for(int i=0;i<SHUTTER_TARGETS;i++)if(!shutter.texture[i])
        return fail("Flight shutter %s has no texture name (%dx%d, samples=%d)",labels[i],w,h,r.info.samples);
    gl_GenFramebuffers(SHUTTER_TARGETS,shutter.fbo);
    for(int i=0;i<SHUTTER_TARGETS;i++){
        int div=i>=TILE_MAX?tile:i==BLOCK_MAX?SHUTTER_BLOCK:1;
        int tw=(w+div-1)/div,th=(h+div-1)/div;
        if(!shutter.fbo[i])return fail("Flight shutter %s has no framebuffer (%dx%d, samples=%d)",labels[i],tw,th,r.info.samples);
        shutter_texture(shutter.texture[i],i==SHARP?GL_RGB8:GL_RGBA16F,tw,th);
        gl_BindFramebuffer(GL_FRAMEBUFFER,shutter.fbo[i]);
        gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,shutter.texture[i],0);
        if(i==SHARP && shutter.depth)gl_FramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,shutter.depth,0);
        GLenum status=gl_CheckFramebufferStatus(GL_FRAMEBUFFER);
        if(status!=GL_FRAMEBUFFER_COMPLETE)
            return fail("Flight shutter framebuffer incomplete (%s %dx%d, samples=%d, fbo=%u, texture=%u, status=0x%x)",
                        labels[i],tw,th,r.info.samples,shutter.fbo[i],shutter.texture[i],status);
    }
    shutter.width=w;shutter.height=h;
    fprintf(stderr,"[shutter] Remastered flight blur %dx%d: trails up to %.0f px at full intensity, %d px tiles\n",w,h,shutter.longest,tile);
    return check_gl_now("flight shutter allocation");
}
/* The exposure before the presented world, in milliseconds, and the share of
 * the camera's own turn within it. Hovering keeps a short 4 ms shutter; it
 * opens smoothly to 10 ms towards full speed. A hit opens it towards 19 ms
 * and lets the whole turn blur. Same curve as the sequel's FrameInterpolation::shutter. */
static void shutter_exposure(float speed,float impact,float *ms,float *rotation){
    const float slow=SHUTTER_SLOW,fast=SHUTTER_FAST;
    float x=fminf(1.f,fmaxf(0.f,(speed-slow)/(fast-slow))),ramp=x*x*(3-2*x);
    float fields=.2f+.3f*ramp;
    impact=fminf(1.f,fmaxf(0.f,impact));
    fields+=(.95f-fields)*impact;
    *ms=20.f*fields;*rotation=.35f+.65f*impact;
}
/* m[i][j] = basis[3j+i] / 16384: the eye's world-to-eye rotation and the
 * craft's model-to-world rotation share this layout. */
static void shutter_basis(const int16_t basis[9],double m[3][3]){
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)m[i][j]=basis[3*j+i]/16384.;
}
static int shutter_invert(double m[3][3],double out[3][3]){
    double co[3][3];
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)
        co[i][j]=m[(i+1)%3][(j+1)%3]*m[(i+2)%3][(j+2)%3]-m[(i+1)%3][(j+2)%3]*m[(i+2)%3][(j+1)%3];
    double det=m[0][0]*co[0][0]+m[0][1]*co[0][1]+m[0][2]*co[0][2];
    if(fabs(det)<1e-8)return 0;
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)out[i][j]=co[j][i]/det;
    return 1;
}
static int shutter_craft_known(const gp_shutter_pose *p){return p->craft_high[0]>p->craft_low[0];}
/* Eye space to the craft's own axes: local = A * eye + b, with
 * world = eye position + inverse(view) * eye and local = inverse(C) * (world - craft). */
static int shutter_craft(const gp_shutter_pose *a,float matrix[9],float offset[3]){
    double view[3][3],craft[3][3],from_eye[3][3],to_craft[3][3];
    shutter_basis(a->basis,view);shutter_basis(a->craft_basis,craft);
    if(!shutter_invert(view,from_eye)||!shutter_invert(craft,to_craft))return 0;
    for(int i=0;i<3;i++){
        double b=0;
        for(int k=0;k<3;k++)b+=to_craft[i][k]*((double)a->position[k]-a->craft[k]);
        offset[i]=(float)b;
        for(int j=0;j<3;j++){
            double v=0;for(int k=0;k<3;k++)v+=to_craft[i][k]*from_eye[k][j];
            matrix[j*3+i]=(float)v;
        }
    }
    return 1;
}
/* Invert the actual projection basis; it can contain scale as well as
 * rotation. rot and offset map the presented eye to the shutter-opening eye.
 * The camera keeps its whole movement but only `share` of its turn, so a turn
 * reads as a gentle sweep while speed still streaks the city. */
static int shutter_transform(const gp_shutter_pose *a,const gp_shutter_pose *b,double share,float rot[9],float offset[3]){
    double m[3][3],inverse[3][3],prior[3][3],turn[3][3],step[3];
    shutter_basis(a->basis,m);shutter_basis(b->basis,prior);
    if(!shutter_invert(m,inverse))return 0;
    /* turn = prior * inverse(m): the camera's own turn across the exposure. */
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){
        double value=0;for(int k=0;k<3;k++)value+=prior[i][k]*inverse[k][j];
        turn[i][j]=value;
    }
    if(turn[0][0]+turn[1][1]+turn[2][2]<=2.5)return 0;
    double cosine=fmin(1,fmax(-1,(turn[0][0]+turn[1][1]+turn[2][2]-1)/2)),angle=acos(cosine),sine=sin(angle);
    double partial[3][3]={{1,0,0},{0,1,0},{0,0,1}};
    if(sine>1e-9){
        double ax=(turn[2][1]-turn[1][2])/(2*sine),ay=(turn[0][2]-turn[2][0])/(2*sine),az=(turn[1][0]-turn[0][1])/(2*sine);
        double t=share*angle,c=cos(t),s=sin(t),v=1-c;
        double q[3][3]={{c+ax*ax*v,ax*ay*v-az*s,ax*az*v+ay*s},{ay*ax*v+az*s,c+ay*ay*v,ay*az*v-ax*s},{az*ax*v-ay*s,az*ay*v+ax*s,c+az*az*v}};
        memcpy(partial,q,sizeof q);
    }
    /* offset = partial * m * (a - b): the movement seen from the damped eye. */
    for(int i=0;i<3;i++){
        step[i]=0;for(int k=0;k<3;k++)step[i]+=m[i][k]*((double)a->position[k]-b->position[k]);
    }
    for(int i=0;i<3;i++){
        double t=0;for(int k=0;k<3;k++)t+=partial[i][k]*step[k];
        offset[i]=(float)t;
        if(fabs(t)>131072)return 0;
        for(int j=0;j<3;j++)rot[j*3+i]=(float)partial[i][j];
    }
    return 1;
}
static void shutter_bind(int unit,GLuint texture){
    gl_ActiveTexture(GL_TEXTURE0+unit);gl_BindTexture(GL_TEXTURE_2D,texture);
}
static double shutter_distance(const int32_t a[3],const int32_t b[3]){
    double x=(double)a[0]-b[0],y=(double)a[1]-b[1],z=(double)a[2]-b[2];
    return sqrt(x*x+y*y+z*z);
}
static int shutter_composite(void){
    if(!gp_render_shutter_enabled()||!shutter.pending||r.frame_phase!=GP_RENDER_GAME)return 1;
    if(!flush_draws())return 0;
    int w=r.info.drawable_width,h=r.info.drawable_height;
    gp_shutter_pose a=shutter.current,b=shutter.previous;
    target *scene=r.info.samples?&r.multisample:&r.resolved;
    if(w!=shutter.width||h!=shutter.height||!!shutter.depth!=!!r.info.samples){
        shutter_close();
        if(!shutter_allocate(w,h)){
            fprintf(stderr,"[shutter] Keeping sharp world: %s\n",r.error);
            shutter_close();shutter.failed=1;r.error[0]=0;
            while(gl_GetError()!=GL_NO_ERROR){}
            goto restore;
        }
    }
    int view[]={r.info.x,h-r.info.y-r.info.height,r.info.width,r.info.height};
    unsigned dt=a.time_ms-b.time_ms;
    Uint32 host_ms=SDL_GetTicks();
    int valid=a.focal_x>0&&a.focal_y>0&&a.near_z>0&&a.far_z>a.near_z;
    if(!valid){shutter_reset();goto restore;}
    int usable=shutter.valid&&(film_focus||host_ms-shutter.last_world_ms<=250)&&dt>0&&dt<=150&&a.mission==b.mission&&a.player==b.player&&
        a.focal_x==b.focal_x&&a.focal_y==b.focal_y&&a.origin_x==b.origin_x&&a.origin_y==b.origin_y&&
        a.near_z==b.near_z&&a.far_z==b.far_z&&r.info.samples==shutter.samples&&
        r.info.logical_width==shutter.logical_w&&r.info.logical_height==shutter.logical_h&&
        !memcmp(view,shutter.view,sizeof view);
    float rot[9],offset[3],exposure=0,share=0;
    if(usable){
        /* The OEM health counter has 5001 units at full health. A 10% hit
         * reaches the longest shutter. Decay in simulation time. */
        float hit=fminf(1.f,fmaxf(0.f,((float)b.health-(float)a.health)/500.f));
        shutter.impact=fmaxf(hit,fmaxf(0.f,shutter.impact-dt/100.f));
        /* Speed from the player's craft, or the eye when the craft is unknown. */
        double moved=shutter_craft_known(&a)&&shutter_craft_known(&b)?shutter_distance(a.craft,b.craft):shutter_distance(a.position,b.position);
        shutter_exposure((float)(moved*1000./dt),shutter.impact,&exposure,&share);
        static int trace=-1;if(trace<0)trace=getenv("GP_SHUTTER_TRACE")!=NULL;
        if(trace)fprintf(stderr,"[shutter] t=%u dt=%u speed=%.0f exposure=%.1fms turn=%.2f intensity=%.0f%% craft=%d\n",
                         a.time_ms,dt,moved*1000./dt,exposure,share,shutter_share*100,shutter_craft_known(&a));
        usable=shutter_transform(&a,&b,share,rot,offset);
    }
    if(usable){
        const GLenum colour=GL_COLOR_ATTACHMENT0;
        gl_Disable(GL_SCISSOR_TEST);gl_BindFramebuffer(GL_READ_FRAMEBUFFER,scene->framebuffer);
        gl_ReadBuffer(colour);gl_BindFramebuffer(GL_DRAW_FRAMEBUFFER,shutter.fbo[SHARP]);
        gl_BlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT|(r.info.samples?GL_DEPTH_BUFFER_BIT:0),GL_NEAREST);
        if(film_focus)film_sample(&a,r.info.samples?shutter.fbo[SHARP]:scene->framebuffer,h);
        float sx=(float)view[2]/(w*(float)r.info.logical_width),sy=(float)view[3]/(h*(float)r.info.logical_height);
        float x0=(view[0]+.5f)/w,y0=(view[1]+.5f)/h,x1=(view[0]+view[2]-.5f)/w,y1=(view[1]+view[3]-.5f)/h;
        /* The player's craft in the presented eye; no box when it is unknown. */
        float craft_matrix[9]={1,0,0,0,1,0,0,0,1},craft_offset[3]={0,0,0},low[3]={0,0,0},high[3]={0,0,0};
        if(shutter_craft_known(&a)&&shutter_craft(&a,craft_matrix,craft_offset))
            for(int i=0;i<3;i++){low[i]=a.craft_low[i];high[i]=a.craft_high[i];}
        gl_Viewport(0,0,w,h);gl_Disable(GL_DEPTH_TEST);gl_DepthMask(GL_FALSE);
        gl_Disable(GL_BLEND);gl_Disable(GL_STENCIL_TEST);gl_Disable(GL_CULL_FACE);gl_Disable(GL_POLYGON_OFFSET_FILL);
        gl_ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);gl_BindVertexArray(r.vao);
        gl_BindFramebuffer(GL_FRAMEBUFFER,shutter.fbo[MOTION]);gl_UseProgram(shutter.program[VELOCITY_PASS]);
        shutter_bind(0,r.info.samples?shutter.depth:scene->depth);
        gl_Uniform4f(shutter.projection,(float)view[0]/w+a.origin_x*sx,(float)(view[1]+view[3])/h-a.origin_y*sy,a.focal_x*.5f*sx,a.focal_y*.5f*sy);
        gl_Uniform4f(shutter.planes,a.near_z*16.f,a.far_z*16.f,exposure/dt,0);
        gl_UniformMatrix3fv(shutter.rotation,1,GL_FALSE,rot);gl_Uniform3f(shutter.translation,offset[0],offset[1],offset[2]);
        gl_Uniform4f(shutter.bounds,x0,y0,x1,y1);
        gl_UniformMatrix3fv(shutter.craft_matrix,1,GL_FALSE,craft_matrix);gl_Uniform3f(shutter.craft_offset,craft_offset[0],craft_offset[1],craft_offset[2]);
        gl_Uniform3f(shutter.craft_low,low[0],low[1],low[2]);gl_Uniform3f(shutter.craft_high,high[0],high[1],high[2]);
        gl_DrawArrays(GL_TRIANGLES,0,3);
        /* The fastest and second motions of each 8 x 8 block, tile and tile
         * neighbourhood. Blur Intensity scales every displacement and the
         * longest trail. */
        const float gain=shutter_full_gain*shutter_share,longest=shutter.longest*shutter_share;
        gl_UseProgram(shutter.program[REDUCE_PASS]);gl_Uniform2f(shutter.pixels,gain*w,gain*h);
        gl_Uniform1f(shutter.reduce_longest,longest);
        const int tile=SHUTTER_BLOCK*shutter.tile_block,blocks[]={SHUTTER_BLOCK,shutter.tile_block,3},divs[]={SHUTTER_BLOCK,tile,tile};
        for(int i=0;i<3;i++){
            gl_Viewport(0,0,(w+divs[i]-1)/divs[i],(h+divs[i]-1)/divs[i]);
            gl_BindFramebuffer(GL_FRAMEBUFFER,shutter.fbo[BLOCK_MAX+i]);shutter_bind(0,shutter.texture[MOTION+i]);
            gl_Uniform1i(shutter.reduce_stage,i);gl_Uniform1i(shutter.reduce_block,blocks[i]);gl_DrawArrays(GL_TRIANGLES,0,3);
        }
        gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);gl_DrawBuffers(1,&colour);
        gl_Viewport(0,0,w,h);gl_UseProgram(shutter.program[GATHER_PASS]);
        gl_Uniform4f(shutter.scene_rect,x0,y0,x1,y1);gl_Uniform2f(shutter.gather_pixels,gain*w,gain*h);
        gl_Uniform1f(shutter.gather_longest,longest);gl_Uniform1i(shutter.tile_size,tile);
        shutter_bind(0,shutter.texture[SHARP]);shutter_bind(1,shutter.texture[MOTION]);
        shutter_bind(2,shutter.texture[NEIGHBOUR_MAX]);
        gl_DrawArrays(GL_TRIANGLES,0,3);
    }else shutter.impact=0;
    shutter.previous=a;shutter.last_world_ms=host_ms;shutter.valid=1;shutter.pending=0;
    memcpy(shutter.view,view,sizeof view);shutter.samples=r.info.samples;
    shutter.logical_w=r.info.logical_width;shutter.logical_h=r.info.logical_height;
restore:
    gl_BindFramebuffer(GL_FRAMEBUFFER,scene->framebuffer);gl_ActiveTexture(GL_TEXTURE0);
    gl_Viewport(r.info.x,h-r.info.y-r.info.height,r.info.width,r.info.height);
    gl_UseProgram(r.program);gl_BindVertexArray(r.vao);gl_BindBuffer(GL_ARRAY_BUFFER,r.packet_buffer);
    gl_DepthMask(GL_TRUE);return check_gl("flight shutter");
}
