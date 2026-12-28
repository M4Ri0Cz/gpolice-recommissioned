// Shared English subtitle presentation. See gp2/docs/SUBTITLE-S2.md.
#include "subtitle_s1.h"
#include "subtitle_timeline.hpp"
#include "subtitle_face.h"
#define GL_GLEXT_PROTOTYPES
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include "gl_proc.h"
#include "windows_environment_path.hpp"
#include <string>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <iterator>
#include <memory>
#include <zlib.h>

namespace {
using namespace gp_sub;
Pack tracks;
Timeline clock_state;
std::atomic<bool> enabled{false},preview{false};
std::atomic<unsigned> style{1u|(75u<<2)|512u};
bool attempted=false, legacy=false, trace=false;

// Keep the S1 research route available for replaying the original fixtures.
// Its format is private and never discovered automatically.
bool read_track(FILE* in, Pack& result) {
    char line[256];
    unsigned rows=0;
    while (std::fgets(line,sizeof line,in)) {
        if (++rows>512 || (!std::strchr(line,'\n') && !std::feof(in))) return false;
        line[std::strcspn(line,"\r\n")]=0;
        if (!*line || *line=='#') continue;
        for (const unsigned char* p=(unsigned char*)line;*p;++p)
            if (*p!='\t' && (*p<32 || *p>126)) return false;
        char key[32];
        Cue c{};
        int n=0;
        if (std::sscanf(line,"%31[A-Za-z0-9_-]%*1[\t]%8u%*1[\t]%8u%*1[\t]%31[^\t]%*1[\t]%127[^\t]%n",
                        key,&c.begin,&c.end,c.speaker,c.words,&n)!=5 || line[n] ||
            c.begin>=c.end || c.end>=1u<<24) return false;
        const char* split=std::strchr(c.words,'|');
        if (split && (split==c.words || !split[1] || std::strchr(split+1,'|'))) return false;
        auto it=std::find_if(result.begin(),result.end(),[&](const Take& t){return !std::strcmp(key,t.key);});
        if (it==result.end()) {
            if (result.size()>=128) return false;
            result.emplace_back();
            it=result.end()-1;
            std::strcpy(it->key,key);
        }
        if (it->cues.size()==24 || (!it->cues.empty() && it->cues.back().end>c.begin)) return false;
        it->cues.push_back(c);
    }
    std::sort(result.begin(),result.end(),[](const Take& a,const Take& b){return std::strcmp(a.key,b.key)<0;});
    return !result.empty() && !std::ferror(in);
}

std::string subtitle_path(const char* name) {
#ifdef _WIN32
    try {
        const auto wide=std::filesystem::u8path(name).wstring();
        const auto path=gp::host::environment_path(wide.c_str());
        return path ? path->u8string() : std::string{};
    } catch(const std::exception&) {
        return {};
    }
#else
    const char* path=std::getenv(name);
    return path ? path : "";
#endif
}
void open_pack(const char* game) {
    attempted=true;
    trace=std::getenv("GP_SUBTITLE_TRACE")!=nullptr;
    const auto override_path=subtitle_path("GP_SUBTITLE_PACK");
    const char* path=override_path.c_str();
    char local[4096];
    if (!path || !*path) {
        char* folder=SDL_GetBasePath();
        if (!folder) return;
        int n=std::snprintf(local,sizeof local,"%s../.local/subtitles/%s.en.gps",folder,game);
        SDL_free(folder);
        if (n<0 || std::size_t(n)>=sizeof local) return;
        path=local;
    }
    if (!load(path,game,tracks)) {
        std::fprintf(stderr,"[subtitles] Missing or invalid %s English pack, playback disabled\n",game);
        return;
    }
    if (trace) std::fprintf(stderr,"[subtitles] %s English pack, %zu recordings\n",game,tracks.size());
}

struct Vertex { float x,y,u,v,r,g,b,a; };
struct Batch {
    Vertex vertices[2112];
    int n=0;
    float w,h;
    void quad(float x,float y,float dx,float dy,float u,float v,float du,float dv,
              float r,float g,float b,float a) {
        if(n+6>int(std::size(vertices))) return;
        const float x0=2*x/w-1, x1=2*(x+dx)/w-1, y0=1-2*y/h, y1=1-2*(y+dy)/h;
        vertices[n++]={x0,y0,u,v,r,g,b,a};
        vertices[n++]={x0,y1,u,v+dv,r,g,b,a};
        vertices[n++]={x1,y1,u+du,v+dv,r,g,b,a};
        vertices[n]=vertices[n-3]; ++n;
        vertices[n]=vertices[n-2]; ++n;
        vertices[n++]={x1,y0,u+du,v,r,g,b,a};
    }
};
// A single batch for the backing, outline, speaker and dialogue.
struct Overlay {
    SDL_GLContext context{};
    GLuint texture=0,program=0,array=0,buffer=0;
    int version=0;
    bool ready=false;
#ifdef _WIN32
    PFNGLACTIVETEXTUREPROC glActiveTexture=nullptr;
    PFNGLBLENDFUNCSEPARATEPROC glBlendFuncSeparate=nullptr;
    PFNGLCREATEPROGRAMPROC glCreateProgram=nullptr;
    PFNGLCREATESHADERPROC glCreateShader=nullptr;
    PFNGLSHADERSOURCEPROC glShaderSource=nullptr;
    PFNGLCOMPILESHADERPROC glCompileShader=nullptr;
    PFNGLATTACHSHADERPROC glAttachShader=nullptr;
    PFNGLDELETESHADERPROC glDeleteShader=nullptr;
    PFNGLBINDATTRIBLOCATIONPROC glBindAttribLocation=nullptr;
    PFNGLLINKPROGRAMPROC glLinkProgram=nullptr;
    PFNGLGETPROGRAMIVPROC glGetProgramiv=nullptr;
    PFNGLGENVERTEXARRAYSPROC glGenVertexArrays=nullptr;
    PFNGLGENBUFFERSPROC glGenBuffers=nullptr;
    PFNGLBLENDEQUATIONPROC glBlendEquation=nullptr;
    PFNGLUSEPROGRAMPROC glUseProgram=nullptr;
    PFNGLBINDVERTEXARRAYPROC glBindVertexArray=nullptr;
    PFNGLBINDBUFFERPROC glBindBuffer=nullptr;
    PFNGLBUFFERDATAPROC glBufferData=nullptr;
    PFNGLVERTEXATTRIBPOINTERPROC glVertexAttribPointer=nullptr;
    PFNGLENABLEVERTEXATTRIBARRAYPROC glEnableVertexAttribArray=nullptr;
    PFNGLBLENDEQUATIONSEPARATEPROC glBlendEquationSeparate=nullptr;
    bool resolve() {
        glActiveTexture=reinterpret_cast<PFNGLACTIVETEXTUREPROC>(gp_gl_get_proc("glActiveTexture"));
        if(!glActiveTexture) return false;
        glBlendFuncSeparate=reinterpret_cast<PFNGLBLENDFUNCSEPARATEPROC>(gp_gl_get_proc("glBlendFuncSeparate"));
        if(!glBlendFuncSeparate) return false;
        if(version<20) return true;
        glCreateProgram=reinterpret_cast<PFNGLCREATEPROGRAMPROC>(gp_gl_get_proc("glCreateProgram"));
        if(!glCreateProgram) return false;
        glCreateShader=reinterpret_cast<PFNGLCREATESHADERPROC>(gp_gl_get_proc("glCreateShader"));
        if(!glCreateShader) return false;
        glShaderSource=reinterpret_cast<PFNGLSHADERSOURCEPROC>(gp_gl_get_proc("glShaderSource"));
        if(!glShaderSource) return false;
        glCompileShader=reinterpret_cast<PFNGLCOMPILESHADERPROC>(gp_gl_get_proc("glCompileShader"));
        if(!glCompileShader) return false;
        glAttachShader=reinterpret_cast<PFNGLATTACHSHADERPROC>(gp_gl_get_proc("glAttachShader"));
        if(!glAttachShader) return false;
        glDeleteShader=reinterpret_cast<PFNGLDELETESHADERPROC>(gp_gl_get_proc("glDeleteShader"));
        if(!glDeleteShader) return false;
        glBindAttribLocation=reinterpret_cast<PFNGLBINDATTRIBLOCATIONPROC>(gp_gl_get_proc("glBindAttribLocation"));
        if(!glBindAttribLocation) return false;
        glLinkProgram=reinterpret_cast<PFNGLLINKPROGRAMPROC>(gp_gl_get_proc("glLinkProgram"));
        if(!glLinkProgram) return false;
        glGetProgramiv=reinterpret_cast<PFNGLGETPROGRAMIVPROC>(gp_gl_get_proc("glGetProgramiv"));
        if(!glGetProgramiv) return false;
        glGenVertexArrays=reinterpret_cast<PFNGLGENVERTEXARRAYSPROC>(gp_gl_get_proc("glGenVertexArrays"));
        if(!glGenVertexArrays) return false;
        glGenBuffers=reinterpret_cast<PFNGLGENBUFFERSPROC>(gp_gl_get_proc("glGenBuffers"));
        if(!glGenBuffers) return false;
        glBlendEquation=reinterpret_cast<PFNGLBLENDEQUATIONPROC>(gp_gl_get_proc("glBlendEquation"));
        if(!glBlendEquation) return false;
        glUseProgram=reinterpret_cast<PFNGLUSEPROGRAMPROC>(gp_gl_get_proc("glUseProgram"));
        if(!glUseProgram) return false;
        glBindVertexArray=reinterpret_cast<PFNGLBINDVERTEXARRAYPROC>(gp_gl_get_proc("glBindVertexArray"));
        if(!glBindVertexArray) return false;
        glBindBuffer=reinterpret_cast<PFNGLBINDBUFFERPROC>(gp_gl_get_proc("glBindBuffer"));
        if(!glBindBuffer) return false;
        glBufferData=reinterpret_cast<PFNGLBUFFERDATAPROC>(gp_gl_get_proc("glBufferData"));
        if(!glBufferData) return false;
        glVertexAttribPointer=reinterpret_cast<PFNGLVERTEXATTRIBPOINTERPROC>(gp_gl_get_proc("glVertexAttribPointer"));
        if(!glVertexAttribPointer) return false;
        glEnableVertexAttribArray=reinterpret_cast<PFNGLENABLEVERTEXATTRIBARRAYPROC>(gp_gl_get_proc("glEnableVertexAttribArray"));
        if(!glEnableVertexAttribArray) return false;
        glBlendEquationSeparate=reinterpret_cast<PFNGLBLENDEQUATIONSEPARATEPROC>(gp_gl_get_proc("glBlendEquationSeparate"));
        if(!glBlendEquationSeparate) return false;
        return true;
    }
#endif
    bool prepare() {
        GLint max_size=0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&max_size);
        if(max_size<1024) return false;
        // White glyphs and expanded silhouettes in one alpha texture.
        // Build three coverage levels once so small type remains legible on
        // fixed-function renderers as well as modern GL.
        std::unique_ptr<unsigned char[]> mask(new(std::nothrow) unsigned char[1024*1024]);
        std::unique_ptr<unsigned char[]> pixels(new(std::nothrow) unsigned char[1024*1024*4]);
        uLongf size=1024*1024;
        if (!mask || !pixels ||
            uncompress(mask.get(),&size,subtitle_face+95,sizeof subtitle_face-95)!=Z_OK ||
            size!=1024*1024) return false;
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,3);
        std::memset(pixels.get(),255,1024*1024*4);
        for (int level=0,side=1024;level<=3;++level,side/=2) {
            for(int i=0;i<side*side;++i) pixels[i*4+3]=mask[i];
            glTexImage2D(GL_TEXTURE_2D,level,GL_RGBA8,side,side,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.get());
            if (level<3) for(int y=0;y<side;y+=2) for(int x=0;x<side;x+=2) {
                const unsigned char* p=mask.get()+y*side+x;
                mask[y/2*(side/2)+x/2]=(p[0]+p[1]+p[side]+p[side+1]+2)/4;
            }
        }
        GLint width=0; glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
        if(!texture || width!=1024) return false;
        if(version<30) return true;
        program=glCreateProgram();
        auto attach=[&](GLenum type,const char *text) {
            GLuint shader=glCreateShader(type);
            glShaderSource(shader,1,&text,nullptr);
            glCompileShader(shader);
            glAttachShader(program,shader);
            glDeleteShader(shader);
        };
        attach(GL_VERTEX_SHADER,"#version 130\nin vec4 xyuv; in vec4 color; out vec2 uv; out vec4 tint;"
               "void main(){gl_Position=vec4(xyuv.xy,0.,1.);uv=xyuv.zw;tint=color;}");
        attach(GL_FRAGMENT_SHADER,"#version 130\nuniform sampler2D atlas; in vec2 uv; in vec4 tint; out vec4 pixel;"
               "void main(){pixel=tint*texture(atlas,uv);}");
        glBindAttribLocation(program,0,"xyuv");
        glBindAttribLocation(program,1,"color");
        glLinkProgram(program);
        GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok) return false;
        glGenVertexArrays(1,&array);
        glGenBuffers(1,&buffer);
        return array && buffer;
    }
    bool draw(const Batch& b) {
        auto current=SDL_GL_GetCurrentContext();
        if(!current) return false;
        if(context!=current || (ready && !glIsTexture(texture))) {
            *this=Overlay{};
            context=current;
            int major=0,minor=0;
            std::sscanf((const char*)glGetString(GL_VERSION),"%d.%d",&major,&minor);
            version=major*10+minor;
        }
        if(!ready && texture) return false;
#ifdef _WIN32
        if(!resolve()) return false;
#endif
        GLint vp[4],unit,tex,prog=0,vao=0,vbo=0,src,dst,sa,da,eq=GL_FUNC_ADD,ea=GL_FUNC_ADD;
        glGetIntegerv(GL_VIEWPORT,vp);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex);
        if(version>=20) glGetIntegerv(GL_CURRENT_PROGRAM,&prog);
        if(!ready) {
            GLint alignment,row,skip,x;
            glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);glGetIntegerv(GL_UNPACK_ROW_LENGTH,&row);
            glGetIntegerv(GL_UNPACK_SKIP_ROWS,&skip);glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&x);
            glPixelStorei(GL_UNPACK_ALIGNMENT,4); glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
            glPixelStorei(GL_UNPACK_SKIP_ROWS,0); glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
            ready=prepare();
            glPixelStorei(GL_UNPACK_ALIGNMENT,alignment); glPixelStorei(GL_UNPACK_ROW_LENGTH,row);
            glPixelStorei(GL_UNPACK_SKIP_ROWS,skip); glPixelStorei(GL_UNPACK_SKIP_PIXELS,x);
            if(!ready) {
                std::fprintf(stderr,"[s1] unable to initialise caption overlay\n");
                glBindTexture(GL_TEXTURE_2D,tex);glActiveTexture(unit);
                return false;
            }
        }
        glGetIntegerv(GL_BLEND_SRC_RGB,&src); glGetIntegerv(GL_BLEND_DST_RGB,&dst);
        glGetIntegerv(GL_BLEND_SRC_ALPHA,&sa); glGetIntegerv(GL_BLEND_DST_ALPHA,&da);
        if(version>=20) {
            glGetIntegerv(GL_BLEND_EQUATION_RGB,&eq); glGetIntegerv(GL_BLEND_EQUATION_ALPHA,&ea);
            glBlendEquation(GL_FUNC_ADD);
            glUseProgram(program);
        }
        const GLenum modes[]={GL_DEPTH_TEST,GL_CULL_FACE,GL_SCISSOR_TEST,GL_STENCIL_TEST,GL_BLEND};
        GLboolean old[5];
        for(int i=0;i<5;++i){old[i]=glIsEnabled(modes[i]); glDisable(modes[i]);}
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glBindTexture(GL_TEXTURE_2D,texture);
        glViewport(0,0,int(b.w),int(b.h));
        if(version>=30) {
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&vbo);
            glBindVertexArray(array);glBindBuffer(GL_ARRAY_BUFFER,buffer);
            glBufferData(GL_ARRAY_BUFFER,sizeof(Vertex)*b.n,b.vertices,GL_STREAM_DRAW);
            glVertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
            glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(4*sizeof(float)));
            glEnableVertexAttribArray(0);glEnableVertexAttribArray(1);
            glDrawArrays(GL_TRIANGLES,0,b.n);
            glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        } else {
            glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT|GL_TRANSFORM_BIT);
            glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_ALPHA_TEST);
            glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
            for(GLenum m:{GL_PROJECTION,GL_MODELVIEW,GL_TEXTURE}){glMatrixMode(m);glPushMatrix();glLoadIdentity();}
            glBegin(GL_TRIANGLES);
            for(int i=0;i<b.n;++i){
                const auto& p=b.vertices[i];glColor4fv(&p.r);glTexCoord2f(p.u,p.v);glVertex2f(p.x,p.y);
            }
            glEnd();
            for(GLenum m:{GL_TEXTURE,GL_MODELVIEW,GL_PROJECTION}){glMatrixMode(m);glPopMatrix();}
            glPopAttrib();
        }
        glViewport(vp[0],vp[1],vp[2],vp[3]);
        glBindTexture(GL_TEXTURE_2D,tex);glActiveTexture(unit);
        if(version>=20){glUseProgram(prog);glBlendEquationSeparate(eq,ea);}
        glBlendFuncSeparate(src,dst,sa,da);
        for(int i=0;i<5;++i) {if(old[i])glEnable(modes[i]);else glDisable(modes[i]);}
        return true;
    }
} overlay;


float advance(unsigned char c,float em) {
    return subtitle_face[c-32]*em/192.f;
}
float measure(const char* s,float em) {
    float result=0;
    for(;*s;++s) result+=advance(*s,em);
    return result;
}
void panel(Batch& b,float x,float y,float w,float h,float radius,float opacity) {
    if(opacity==0) return;
    // Small stepped corners, with no separate shader or extra draw call.
    auto band=[&](float top,float height,float inset) {
        b.quad(x+inset,top,w-2*inset,height,.5f,.488f,0,0,.019f,.045f,.077f,opacity);
    };
    int r=std::clamp(int(std::round(radius)),1,10);
    band(y+r,h-2*r,0);
    for(int i=0;i<r;++i) {
        float d=r-i-.5f;
        float inset=std::round(r-std::sqrt(r*r-d*d));
        band(y+i,1,inset);
        band(y+h-1-i,1,inset);
    }
}
void glyphs(Batch& b,const char* text,float x,float baseline,float size,bool speaker,bool border) {
    float scale=size/48.f;
    for(const char* p=text;*p;++p) {
        int id=*p-32;
        if (id) b.quad(std::round(x-7*scale),std::round(baseline-53*scale),
            64*scale,80*scale,(id%16)*64/1024.f,(id/16*80+(border?512:0))/1024.f,
            64/1024.f,80/1024.f,border?0.f:speaker?.45f:1.f,
            border?.013f:speaker?.9f:1.f,border?.035f:1.f,border?.96f:1.f);
        x+=advance(*p,size);
    }
}

bool paint(const Cue& cue,int w,int h,const char* key,bool sample) {
    const unsigned prefs=style.load();
    const float opacity=((prefs>>2)&127)*.01f;
    const bool film=!sample && *key>='A' && *key<='Z';
    const bool numeric=*key>='0' && *key<='9';
    const bool pal=numeric && std::strchr(key,'-');
    const bool pc=numeric && !pal && std::strlen(key)<=4;
    const float cx=w*.5f;
    // Leave each flight HUD its own clearance for the lower readouts.
    // They scale with the height of the 4:3 HUD even on a wide display.
    const float extent=pal?std::min(w*.46f,h*.58f):pc?std::min(w*.51f,h*.68f):std::min(w*.82f,h*1.23f);
    char text[128],label[32]{};
    // The label identifies the speaker. Always wrap the entire spoken line,
    // including a matching name or call sign at its start.
    std::strcpy(text,cue.words);
    if(prefs&512u) {
        std::strcpy(label,cue.speaker);
        for(char* p=label;*p;++p) if(*p>='a' && *p<='z') *p-=32;
    }
    // The original S2 Small is now the ceiling. Keep the old ratios between steps.
    constexpr float large=.83f, medium=large/1.22f;
    constexpr float sizes[]={medium*.83f,medium,large};
    float em=sizes[prefs&3]*std::min(h*(pc?.037f:pal?.04f:.044f),w*.039f);
    const float label_width=*label?measure(label,.78f)+.48f:0.f;
    constexpr float padding=1.36f;
    char* split=std::strchr(text,'|');
    if(!split && (measure(text,1)+label_width+padding)*em>extent) {
        float best=1e9f;
        for(char* p=text;*p;++p) if(*p==' ') {
            *p=0;
            float width=std::max(label_width+measure(text,1),measure(p+1,1));
            *p=' ';
            if(width<best) {split=p;best=width;}
        }
    }
    if(split) *split++=0;
    const float first=measure(text,1)+label_width;
    const float second=split?measure(split,1):0;
    const float width=std::max(first,second)+padding;
    const float height=split?2.57f:1.44f;
    // Limit the footprint of a two-line cue on both flight displays.
    em=std::min({em,extent/width,h*(pc?.097f:pal?.113f:.164f)/height});
    const float box=std::ceil(width*em), tall=std::ceil(height*em);
    const float center=cx;
    // PAL briefing and debriefing share a scrolling panel ending at row
    // 124 of 256. Keep both lines in the gap above the craft and controls.
    const bool pal_narration=!std::strncmp(key,"brief-",6) || !std::strncmp(key,"debrief-",8);
    const float y=std::round(sample?h*.78f-tall*.5f:
        pal_narration?h*.55f-tall*.5f:
        (film || pc || pal)?h*.976f-tall:h*.045f);
    Batch batch;
    batch.w=float(w);
    batch.h=float(h);
    panel(batch,std::round(center-box/2),y,box,tall,em*.22f,opacity);
    const float baseline=y+em*1.05f;
    for(bool border:{true,false}) {
        float x=center-first*em*.5f;
        if(*label) glyphs(batch,label,x,baseline-.045f*em,em*.78f,true,border);
        glyphs(batch,text,x+label_width*em,baseline,em,false,border);
        if(split) glyphs(batch,split,center-second*em*.5f,baseline+1.13f*em,em,false,border);
    }
    return overlay.draw(batch);
}
}

extern "C" void s1_init() {
    if(attempted) return;
    const auto path=subtitle_path("GP_SUBTITLE_S1");
    if(path.empty()) return;
    attempted=true;
#ifdef _WIN32
    FILE* file=nullptr;
    try {
        if(std::filesystem::u8path(path).is_absolute()) file=gp_readonly_stream(path.c_str());
    } catch(const std::exception&) {}
#else
    FILE* file=path.front()=='/'?std::fopen(path.c_str(),"rb"):nullptr;
#endif
    Pack parsed;
    try { legacy=file && read_track(file,parsed); } catch(const std::bad_alloc&) { legacy=false; }
    if(file) std::fclose(file);
    if(!legacy) {std::fprintf(stderr,"[s1] invalid private track, disabled\n");return;}
    tracks.swap(parsed);
    trace=std::getenv("GP_SUBTITLE_TRACE")!=nullptr;
    enabled=true;
    std::fprintf(stderr,"[s1] loaded %zu private recordings\n",tracks.size());
}
extern "C" void s2_configure(const char* game,int on,int size,int opacity,int speakers) {
    s1_init();
    if(!attempted && game && (!std::strcmp(game,"gp1") || !std::strcmp(game,"gp2"))) open_pack(game);
    if(size<0 || size>2) size=1;
    if(opacity!=0 && opacity!=50 && opacity!=75 && opacity!=100) opacity=75;
    style=unsigned(size)|(unsigned(opacity)<<2)|(speakers?512u:0u);
    const bool next=!tracks.empty() && (legacy || on);
    if(next!=enabled.load()) {
        enabled=false;
        clock_state.clear();
        enabled=next;
    }
    if(trace) std::fprintf(stderr,"[subtitles] enabled=%d size=%d opacity=%d speakers=%d\n",next,size,opacity,!!speakers);
}
extern "C" int s2_available(){return !tracks.empty();}
extern "C" void s2_preview(int active){preview=active!=0;}
extern "C" int s2_drawing(){return enabled.load() || preview.load();}
extern "C" int s1_enabled(){return enabled.load();}
extern "C" void s1_clear(){clock_state.clear();}
extern "C" void s1_voice(unsigned slot,const char* key,unsigned long long ms) {
    if(s1_enabled()) clock_state.publish(tracks,slot,key,ms);
}
extern "C" void s1_draw(int w,int h) {
    if(w<=0 || h<=0) return;
    if(preview.load()) {
        static const Cue example{0,1,"Control","This is how subtitles will appear.",0};
        paint(example,w,h,"",true);
        return;
    }
    if(!s1_enabled()) return;
    auto pos=clock_state.current(tracks);
    if(pos.cue && !paint(*pos.cue,w,h,pos.key,false)) pos.cue=nullptr;
    if(trace) {
        static bool active=false;
        if(active || *pos.key!='-'){
            timespec now{};clock_gettime(CLOCK_MONOTONIC,&now);
            std::fprintf(stderr,"[s1-frame] %lld %u %s %u %d %d %d\n",
                         1000000LL*now.tv_sec+now.tv_nsec/1000,pos.slot,pos.key,pos.ms,
                         pos.cue?int(pos.cue->begin):-1,w,h);
        }
        active=*pos.key!='-';
    }
}
