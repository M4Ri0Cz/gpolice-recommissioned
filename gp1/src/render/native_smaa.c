/* Three-pass SMAA 1x. Shader and lookup tables are the official MIT-licensed
 * iryoku/smaa files in the top-level shared/smaa, which both games use
 * (commit 71c806a838bdd7d517df19192a20f0c61b3ca29d). */
#include "native_smaa.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <stdio.h>
#include <string.h>
#include "../../../shared/smaa/AreaTex.h"
#include "../../../shared/smaa/SearchTex.h"
/* The string literal shared/embed-smaa.py generates from SMAA.hlsl. */
static const char gp_smaa_shader_source[] =
#include "../../../shared/smaa_shader.inc"
    ;

#ifndef GL_RG8
#define GL_RG8 0x822B
#define GL_RG 0x8227
#define GL_R8 0x8229
#define GL_RED 0x1903
#endif

#define FUNCTIONS(X) \
 X(GLuint,CreateShader,(GLenum)) X(void,ShaderSource,(GLuint,GLsizei,const GLchar *const *,const GLint *)) \
 X(void,CompileShader,(GLuint)) X(void,GetShaderiv,(GLuint,GLenum,GLint *)) \
 X(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei *,GLchar *)) X(void,DeleteShader,(GLuint)) \
 X(GLuint,CreateProgram,(void)) X(void,AttachShader,(GLuint,GLuint)) X(void,LinkProgram,(GLuint)) \
 X(void,GetProgramiv,(GLuint,GLenum,GLint *)) X(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei *,GLchar *)) \
 X(void,UseProgram,(GLuint)) X(void,DeleteProgram,(GLuint)) X(GLint,GetUniformLocation,(GLuint,const GLchar *)) \
 X(void,Uniform1i,(GLint,GLint)) X(void,Uniform4f,(GLint,GLfloat,GLfloat,GLfloat,GLfloat)) \
 X(void,GenVertexArrays,(GLsizei,GLuint *)) X(void,BindVertexArray,(GLuint)) X(void,DeleteVertexArrays,(GLsizei,const GLuint *)) \
 X(void,GenTextures,(GLsizei,GLuint *)) X(void,BindTexture,(GLenum,GLuint)) \
 X(void,TexImage2D,(GLenum,GLint,GLint,GLsizei,GLsizei,GLint,GLenum,GLenum,const void *)) \
 X(void,TexParameteri,(GLenum,GLenum,GLint)) X(void,DeleteTextures,(GLsizei,const GLuint *)) X(void,ActiveTexture,(GLenum)) \
 X(void,GenFramebuffers,(GLsizei,GLuint *)) X(void,BindFramebuffer,(GLenum,GLuint)) \
 X(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint)) X(GLenum,CheckFramebufferStatus,(GLenum)) \
 X(void,DeleteFramebuffers,(GLsizei,const GLuint *)) X(void,Viewport,(GLint,GLint,GLsizei,GLsizei)) \
 X(void,ClearColor,(GLfloat,GLfloat,GLfloat,GLfloat)) X(void,Clear,(GLbitfield)) \
 X(void,Disable,(GLenum)) X(void,DepthMask,(GLboolean)) X(void,DrawArrays,(GLenum,GLint,GLsizei)) \
 X(GLenum,GetError,(void))
#define DECLARE(ret,name,args) static ret (APIENTRY *p##name) args;
FUNCTIONS(DECLARE)
#undef DECLARE

/* The render thread (render_queue.inc) points this table at its recording
 * stubs while it owns the context, and back at the driver afterwards. */
void gp_smaa_dispatch(void *(*lookup)(const char *name)){
#define LOOKUP(ret,name,args) *(void **)(&p##name)=lookup("gl" #name);
    FUNCTIONS(LOOKUP)
#undef LOOKUP
}
typedef struct {GLuint texture,framebuffer;int width,height;} pass_target;
static struct {GLuint program[3],vao,area,search;GLint metrics[3];pass_target target[3];int ready;} s;
static int fail(char *error,size_t size,const char *message){if(size)snprintf(error,size,"%s",message);return 0;}
static GLuint compile(GLenum type,const char *const *parts,int count,char *error,size_t size){
    GLuint shader=pCreateShader(type);pShaderSource(shader,count,parts,NULL);pCompileShader(shader);
    GLint status=0;pGetShaderiv(shader,GL_COMPILE_STATUS,&status);
    if(!status){char log[1024]={0};pGetShaderInfoLog(shader,sizeof log,NULL,log);fail(error,size,log);pDeleteShader(shader);return 0;}
    return shader;
}
static GLuint program(const char *fragment,char *error,size_t size){
    const char *vertex[]={"#version 130\n",
      "out vec2 texcoord;void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);texcoord=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n"};
    const char *prefix="#version 130\n#define SMAA_GLSL_3 1\n#define SMAA_PRESET_HIGH 1\n#define SMAA_RT_METRICS metrics\nuniform vec4 metrics;\nin vec2 texcoord;\n";
    const char *pieces[]={prefix,gp_smaa_shader_source,fragment};
    GLuint vs=compile(GL_VERTEX_SHADER,vertex,2,error,size),fs=compile(GL_FRAGMENT_SHADER,pieces,3,error,size);
    if(!vs||!fs){if(vs)pDeleteShader(vs);if(fs)pDeleteShader(fs);return 0;}
    GLuint result=pCreateProgram();pAttachShader(result,vs);pAttachShader(result,fs);pLinkProgram(result);
    pDeleteShader(vs);pDeleteShader(fs);GLint ok=0;pGetProgramiv(result,GL_LINK_STATUS,&ok);
    if(!ok){char log[1024]={0};pGetProgramInfoLog(result,sizeof log,NULL,log);fail(error,size,log);pDeleteProgram(result);return 0;}
    return result;
}
static int texture(GLuint *id,GLenum internal,int width,int height,GLenum format,const void *data,int linear){
    *id=0;pGenTextures(1,id);if(!*id)return 0;
    pBindTexture(GL_TEXTURE_2D,*id);
    pTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,linear?GL_LINEAR:GL_NEAREST);
    pTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,linear?GL_LINEAR:GL_NEAREST);
    pTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    pTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    pTexImage2D(GL_TEXTURE_2D,0,internal,width,height,0,format,GL_UNSIGNED_BYTE,data);
    return 1;
}
static void drop_target(pass_target *t){
    if(t->framebuffer)pDeleteFramebuffers(1,&t->framebuffer);
    if(t->texture)pDeleteTextures(1,&t->texture);
    memset(t,0,sizeof *t);
}
static int target(pass_target *t,int width,int height,int edge,char *error,size_t size){
    if(t->framebuffer&&t->width==width&&t->height==height)return 1;
    drop_target(t);
    if(!texture(&t->texture,edge?GL_RG8:GL_RGBA8,width,height,edge?GL_RG:GL_RGBA,NULL,1))
        return fail(error,size,"No texture name for SMAA target");
    pGenFramebuffers(1,&t->framebuffer);pBindFramebuffer(GL_FRAMEBUFFER,t->framebuffer);
    pFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t->texture,0);
    if(pCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){drop_target(t);return fail(error,size,"SMAA framebuffer incomplete");}
    t->width=width;t->height=height;return 1;
}
int gp_smaa_open(char *error,size_t size){
    if(s.ready)return fail(error,size,"SMAA already open");
#define LOAD(ret,name,args) do {*(void **)(&p##name)=SDL_GL_GetProcAddress("gl" #name);if(!p##name)return fail(error,size,"Required SMAA GL function missing: gl" #name);} while(0);
    FUNCTIONS(LOAD)
#undef LOAD
    static const char *fragment[]={
      "uniform sampler2D colorTex;out vec4 outColor;void main(){vec4 o[3];SMAAEdgeDetectionVS(texcoord,o);outColor=vec4(SMAAColorEdgeDetectionPS(texcoord,o,colorTex),0.0,0.0);}\n",
      "uniform sampler2D edgesTex;uniform sampler2D areaTex;uniform sampler2D searchTex;out vec4 outColor;void main(){vec2 p;vec4 o[3];SMAABlendingWeightCalculationVS(texcoord,p,o);outColor=SMAABlendingWeightCalculationPS(texcoord,p,o,edgesTex,areaTex,searchTex,vec4(0.0));}\n",
      "uniform sampler2D colorTex;uniform sampler2D blendTex;out vec4 outColor;void main(){vec4 o;SMAANeighborhoodBlendingVS(texcoord,o);outColor=SMAANeighborhoodBlendingPS(texcoord,o,colorTex,blendTex);}\n"};
    for(int i=0;i<3;i++)if(!(s.program[i]=program(fragment[i],error,size))){gp_smaa_close();return 0;}
    const char *samplers[3][3]={{"colorTex",NULL,NULL},{"edgesTex","areaTex","searchTex"},{"colorTex","blendTex",NULL}};
    for(int i=0;i<3;i++){
        pUseProgram(s.program[i]);s.metrics[i]=pGetUniformLocation(s.program[i],"metrics");
        for(int j=0;j<3 && samplers[i][j];j++)pUniform1i(pGetUniformLocation(s.program[i],samplers[i][j]),j);
    }
    pUseProgram(0);pGenVertexArrays(1,&s.vao);
    if(!texture(&s.area,GL_RG8,AREATEX_WIDTH,AREATEX_HEIGHT,GL_RG,areaTexBytes,1)||
       !texture(&s.search,GL_R8,SEARCHTEX_WIDTH,SEARCHTEX_HEIGHT,GL_RED,searchTexBytes,0)){
        gp_smaa_close();return fail(error,size,"No texture name for SMAA lookups");
    }
    if(pGetError()!=GL_NO_ERROR){gp_smaa_close();return fail(error,size,"SMAA lookup texture initialization failed");}
    s.ready=1;
    if(size)*error=0;
    return 1;
}
int gp_smaa_apply(unsigned source_texture,int width,int height,unsigned *output_framebuffer,char *error,size_t size){
    if(!s.ready||!source_texture||width<=0||height<=0||!output_framebuffer)return fail(error,size,"Invalid SMAA frame input");
    for(int i=0;i<3;i++){
        if(s.target[i].width==width && s.target[i].height==height)continue;
        if(!target(&s.target[i],width,height,i==0,error,size))return 0;
        pUseProgram(s.program[i]);pUniform4f(s.metrics[i],1.f/width,1.f/height,(float)width,(float)height);
    }
    pDisable(GL_DEPTH_TEST);pDisable(GL_BLEND);pDisable(GL_CULL_FACE);pDepthMask(GL_FALSE);
    pViewport(0,0,width,height);pBindVertexArray(s.vao);
    for(int i=0;i<3;i++){
        pBindFramebuffer(GL_FRAMEBUFFER,s.target[i].framebuffer);
        // Only edge detection discards fragments. The other two passes overwrite every pixel.
        if(i==0){pClearColor(0,0,0,0);pClear(GL_COLOR_BUFFER_BIT);}
        pUseProgram(s.program[i]);
        const GLuint inputs[][3]={{source_texture,0,0},{s.target[0].texture,s.area,s.search},{source_texture,s.target[1].texture,0}};
        for(int j=0;j<3 && inputs[i][j];j++){
            pActiveTexture(GL_TEXTURE0+j);pBindTexture(GL_TEXTURE_2D,inputs[i][j]);
        }
        pDrawArrays(GL_TRIANGLES,0,3);
    }
    pActiveTexture(GL_TEXTURE0);*output_framebuffer=s.target[2].framebuffer;
    if(pGetError()!=GL_NO_ERROR)return fail(error,size,"SMAA OpenGL pass failed");
    if(size)*error=0;
    return 1;
}
void gp_smaa_close(void){
    for(int i=0;i<3;i++){if(pDeleteFramebuffers&&pDeleteTextures)drop_target(&s.target[i]);if(s.program[i]&&pDeleteProgram)pDeleteProgram(s.program[i]);}
    if(s.area&&pDeleteTextures)pDeleteTextures(1,&s.area);
    if(s.search&&pDeleteTextures)pDeleteTextures(1,&s.search);
    if(s.vao&&pDeleteVertexArrays)pDeleteVertexArrays(1,&s.vao);
    memset(&s,0,sizeof s);
}
