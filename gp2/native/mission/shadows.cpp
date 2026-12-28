#include "shadows.hpp"
#include "projected_shadow.hpp"
#include "graphics.hpp"
#include "windows_gl.hpp"
#include "shadow_shaders.hpp"
#include <SDL.h>
#include <SDL_opengl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <stdexcept>
#include <unordered_map>

namespace woj::mission {
namespace {
using Matrix=std::array<double,16>;
Matrix identity(){Matrix m{};m[0]=m[5]=m[10]=m[15]=1;return m;}
Matrix multiply(const Matrix& a,const Matrix& b){Matrix c{};for(int j=0;j<4;++j)for(int i=0;i<4;++i)for(int k=0;k<4;++k)c[j*4+i]+=a[k*4+i]*b[j*4+k];return c;}
Vec3 transform(const Matrix& m,Vec3 v){return {m[0]*v.x+m[4]*v.y+m[8]*v.z+m[12],m[1]*v.x+m[5]*v.y+m[9]*v.z+m[13],m[2]*v.x+m[6]*v.y+m[10]*v.z+m[14]};}
Matrix inverse(const Matrix& m){
    const double a=m[0],b=m[4],c=m[8],d=m[1],e=m[5],f=m[9],g=m[2],h=m[6],i=m[10];
    const double det=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    if(std::abs(det)<1e-12)throw std::runtime_error("singular shadow pose");
    Matrix r=identity();r[0]=(e*i-f*h)/det;r[4]=(c*h-b*i)/det;r[8]=(b*f-c*e)/det;
    r[1]=(f*g-d*i)/det;r[5]=(a*i-c*g)/det;r[9]=(c*d-a*f)/det;
    r[2]=(d*h-e*g)/det;r[6]=(b*g-a*h)/det;r[10]=(a*e-b*d)/det;
    const auto t=transform(r,{-m[12],-m[13],-m[14]});r[12]=t.x;r[13]=t.y;r[14]=t.z;return r;
}
struct Bounds {
    Vec3 lo{1e30,1e30,1e30},hi{-1e30,-1e30,-1e30};
    void add(Vec3 p){lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};}
    void add(const Bounds& b){add(b.lo);add(b.hi);}
    bool overlaps(const Bounds& b)const{return lo.x<=b.hi.x&&hi.x>=b.lo.x&&lo.y<=b.hi.y&&hi.y>=b.lo.y&&lo.z<=b.hi.z&&hi.z>=b.lo.z;}
    Vec3 corner(unsigned n)const{return {n&1?hi.x:lo.x,n&2?hi.y:lo.y,n&4?hi.z:lo.z};}
};
Bounds transformed(const Bounds& b,const Matrix& m){Bounds r;for(int i=0;i<8;++i)r.add(transform(m,b.corner(i)));return r;}
using Cell=std::pair<int,int>;
int cell(double x){return int(std::floor(x/16384));}
}

struct StencilShadows::Impl {
#define GL_FUNCTIONS(X) \
 X(PFNGLCREATESHADERPROC,CreateShader) X(PFNGLSHADERSOURCEPROC,ShaderSource) X(PFNGLCOMPILESHADERPROC,CompileShader) \
 X(PFNGLGETSHADERIVPROC,GetShaderiv) X(PFNGLGETSHADERINFOLOGPROC,GetShaderInfoLog) X(PFNGLDELETESHADERPROC,DeleteShader) \
 X(PFNGLCREATEPROGRAMPROC,CreateProgram) X(PFNGLATTACHSHADERPROC,AttachShader) X(PFNGLLINKPROGRAMPROC,LinkProgram) \
 X(PFNGLGETPROGRAMIVPROC,GetProgramiv) X(PFNGLGETPROGRAMINFOLOGPROC,GetProgramInfoLog) X(PFNGLDELETEPROGRAMPROC,DeleteProgram) \
 X(PFNGLUSEPROGRAMPROC,UseProgram) X(PFNGLGETUNIFORMLOCATIONPROC,GetUniformLocation) X(PFNGLUNIFORM1IPROC,Uniform1i) \
 X(PFNGLUNIFORM1FPROC,Uniform1f) X(PFNGLUNIFORM2FPROC,Uniform2f) X(PFNGLUNIFORM3FPROC,Uniform3f) X(PFNGLUNIFORMMATRIX4FVPROC,UniformMatrix4fv) \
 X(PFNGLGENBUFFERSPROC,GenBuffers) X(PFNGLBINDBUFFERPROC,BindBuffer) X(PFNGLBUFFERDATAPROC,BufferData) X(PFNGLDELETEBUFFERSPROC,DeleteBuffers) \
 X(PFNGLSTENCILOPSEPARATEPROC,StencilOpSeparate) X(PFNGLDRAWBUFFERSPROC,DrawBuffers) X(PFNGLACTIVETEXTUREPROC,ActiveTexture) \
 X(PFNGLGENFRAMEBUFFERSPROC,GenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC,BindFramebuffer) X(PFNGLDELETEFRAMEBUFFERSPROC,DeleteFramebuffers) \
 X(PFNGLGETFRAMEBUFFERATTACHMENTPARAMETERIVPROC,GetFramebufferAttachmentParameteriv) X(PFNGLFRAMEBUFFERTEXTURE2DPROC,FramebufferTexture2D) X(PFNGLCHECKFRAMEBUFFERSTATUSPROC,CheckFramebufferStatus) X(PFNGLBLITFRAMEBUFFERPROC,BlitFramebuffer) \
 X(PFNGLGENRENDERBUFFERSPROC,GenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC,BindRenderbuffer) X(PFNGLRENDERBUFFERSTORAGEPROC,RenderbufferStorage) \
 X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC,RenderbufferStorageMultisample) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC,FramebufferRenderbuffer) \
 X(PFNGLDELETERENDERBUFFERSPROC,DeleteRenderbuffers) X(PFNGLGETRENDERBUFFERPARAMETERIVPROC,GetRenderbufferParameteriv)
#define DECL(type,name) type name=nullptr;
    GL_FUNCTIONS(DECL)
#undef DECL
    GLuint volume=0,flat=0,fold=0,composite=0,blur=0;
    GLuint mask_fbo=0,mask_colour=0,mask_depth=0,filter_fbo[2]{},filter_texture[2]{};
    GLint volume_model=-1,flat_model=-1,volume_vp=-1,flat_vp=-1,blocker=-1;
    GLint volume_ceiling=-1,flat_ceiling=-1,volume_eye=-1,volume_bottom=-1,blur_axis=-1,opacity=-1;
    int width=0,height=0,samples=-1;
    bool mask_attached=false;GLuint scene_depth=0;
    display::Settings config;
    bool cpu=false,post=false,fbo_context=false,shader_context=false,buffer_context=false;
    bool available=false,enabled=false,collecting=false,deferred=false;
    bool finished=false; // finish() ended this frame's collection: its casters are current
    bool view_culling=true; // WOJ_VIEW_CULLING=off keeps every caster to the receiver test
    std::string note;
    Matrix view{},view_inverse{},projection{},view_projection{};
    Vec3 eye{};int range=0,viewport[4]{};
    Stats stats{};
    struct Source {
        GLuint buffer=0;Bounds bounds;std::vector<Bounds> triangles;
        std::vector<bool> projects_down;
        // Local bounds of each captured range, keyed first<<32|count. Hashed:
        // the city alone captures about two thousand ranges a frame. The
        // standard integer hash narrows to size_t, which on i686 keeps only
        // count, so ranges of equal length would share a bucket; this mixes
        // both halves on every architecture (docs/SHADOWS.md#cpu-work).
        struct RangeHash {std::size_t operator()(std::uint64_t k)const noexcept{
            k^=k>>33;k*=0xff51afd7ed558ccdULL;k^=k>>33;return std::size_t(k^(k>>32));}};
        std::unordered_map<std::uint64_t,Bounds,RangeHash> ranges;
        std::map<Cell,std::vector<unsigned>> grid;std::vector<unsigned> large;
    };
    // Node-based, so Source addresses held by parts survive rehashing.
    std::unordered_map<const WorldMesh*,Source> sources;
    const WorldMesh* last_mesh=nullptr;Source* last_source=nullptr;
    // One copy of each distinct pose. The parts of one mesh draw share its
    // pose, and every city range shares the view (docs/SHADOWS.md#cpu-work).
    struct PoseEntry {Matrix model,modelview;bool world_space;std::uint64_t serial;};
    std::vector<PoseEntry> poses;
    mutable std::uint64_t pose_serial=0;
    struct Part {
        Source* source;const WorldMesh* mesh;unsigned first,count,pose;
        Bounds bounds;std::uint64_t owner;bool receiver,world_space;
    };
    const Matrix& model(const Part& p)const{return poses[p.pose].model;}
    const Matrix& modelview(const Part& p)const{return poses[p.pose].modelview;}
    struct Caster {std::vector<std::size_t> parts;Bounds bounds;Vec3 origin;int category;};
    std::vector<Part> parts;std::map<std::uint64_t,Caster> casters;
    std::vector<Vec3> projected_vertices;
    // Receiver parts by X/Z cell over the cells the casters' footprints cover,
    // rebuilt each frame. A query returns, in capture order, every receiver
    // part whose bounds can overlap a footprint; the exact tests that follow
    // are unchanged. WOJ_SHADOW_INDEX=off scans every part, as before.
    // On by default on x86-64 only. Its cell arithmetic calls floor(), which
    // i686 glibc runs out of line on the x87 unit; there that cost more than
    // the scan it saves (user decision, 10 December 2026; docs/SHADOWS.md#cpu-work).
    // WOJ_SHADOW_INDEX=on switches it on anywhere, for comparison.
    struct PartIndex {
#if defined(__i386__)
        bool enabled=false,active=false;
#else
        bool enabled=true,active=false;
#endif
        int x0=0,z0=0,w=0,h=0;
        std::vector<unsigned> start,items,large,candidates;
        std::vector<std::uint64_t> marks;
    } index;

    struct State {
        Impl& s;GLint program=0,buffer=0,element=0,read=0,draw=0,renderbuffer=0,active,matrix_mode;Matrix modelview;
        explicit State(Impl& i):s(i){
            if(s.shader_context)glGetIntegerv(GL_CURRENT_PROGRAM,&program);
            if(s.buffer_context){glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&buffer);
            glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING,&element);}
            if(s.fbo_context){glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);glGetIntegerv(GL_RENDERBUFFER_BINDING,&renderbuffer);}
            glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
            glGetIntegerv(GL_MATRIX_MODE,&matrix_mode);glGetDoublev(GL_MODELVIEW_MATRIX,modelview.data());
            glPushAttrib(GL_ALL_ATTRIB_BITS);glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
        }
        ~State(){
            if(s.fbo_context){s.BindFramebuffer(GL_READ_FRAMEBUFFER,read);s.BindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);s.BindRenderbuffer(GL_RENDERBUFFER,renderbuffer);}
            glPopClientAttrib();glPopAttrib();if(s.buffer_context){s.BindBuffer(GL_ARRAY_BUFFER,buffer);s.BindBuffer(GL_ELEMENT_ARRAY_BUFFER,element);}
            if(s.shader_context)s.UseProgram(program);
            glActiveTexture(active);glMatrixMode(GL_MODELVIEW);glLoadMatrixd(modelview.data());glMatrixMode(matrix_mode);
        }
    };
    explicit Impl(const display::Settings& c):config(c),enabled(c.shadows!=0){
        if(const char* v=std::getenv("WOJ_VIEW_CULLING"); v && (std::string(v)=="off" || std::string(v)=="0"))view_culling=false;
        if(const char* v=std::getenv("WOJ_SHADOW_INDEX")) {
            const std::string w=v;
            if(w=="off" || w=="0")index.enabled=false;
            else if(w=="on" || w=="1")index.enabled=true;
        }
        if(const char* v=std::getenv("WOJ_SHADOW_BATCH"); v && (std::string(v)=="off" || std::string(v)=="0"))batching=false;
        if(const char* v=std::getenv("WOJ_COCKPIT_SHADOWS"); v && (std::string(v)=="off" || std::string(v)=="0"))cockpit_off=true;
        if(!enabled){deferred=true;note="off (no shadow resources)";return;}
        const auto caps=query_caps();
        cpu=!caps.geometry_shaders || caps.stencil_bits<8;
        shader_context=caps.major>=2;
        buffer_context=caps.major>1 || caps.minor>=5;
        fbo_context=caps.major>=3;
        post=caps.post_processing && caps.stencil_bits>=8;
        if(caps.stencil_bits<2){note="shadow stencil unavailable";return;}
        bool loaded=true;
#define LOAD(type,name) name=reinterpret_cast<type>(SDL_GL_GetProcAddress("gl" #name));loaded=loaded&&name;
        GL_FUNCTIONS(LOAD)
#undef LOAD
        if((shader_context && !UseProgram) || (buffer_context && !BindBuffer) ||
           (fbo_context && (!BindFramebuffer || !BindRenderbuffer || !DrawBuffers))){
            note="required OpenGL entry points unavailable";return;
        }
        if(cpu && (!post || !loaded || !c.shadow_softness)){
            post=false;available=true;note="CPU projected, hard edges";return;
        }
        if(!loaded){note="required OpenGL entry points unavailable";return;}
        try {
            State state(*this);
            if(!cpu){
                volume=program(shadow_shader::vertex,shadow_shader::volume,shadow_shader::solid);
                flat=program(shadow_shader::flat,nullptr,shadow_shader::solid);
            }
            fold=program(shadow_shader::full,nullptr,shadow_shader::solid);
            composite=program(shadow_shader::receiver,nullptr,shadow_shader::composite);
            blur=program(shadow_shader::full,nullptr,shadow_shader::blur);
            if(!cpu){
            volume_model=GetUniformLocation(volume,"model");flat_model=GetUniformLocation(flat,"model");
            volume_vp=GetUniformLocation(volume,"viewProjection");flat_vp=GetUniformLocation(flat,"viewProjection");
            blocker=GetUniformLocation(volume,"blocker");volume_ceiling=GetUniformLocation(volume,"ceiling");
            flat_ceiling=GetUniformLocation(flat,"ceiling");volume_eye=GetUniformLocation(volume,"eye");
            volume_bottom=GetUniformLocation(volume,"bottom");
            }
            blur_axis=GetUniformLocation(blur,"axis");
            opacity=GetUniformLocation(composite,"opacity");
            UseProgram(composite);Uniform1i(GetUniformLocation(composite,"soft"),config.shadow_softness!=0);
            Uniform1i(GetUniformLocation(composite,"shadowMask"),0);
            UseProgram(blur);Uniform1i(GetUniformLocation(blur,"shadowMask"),0);
            if(c.shadow_softness>0){
                const int radius=c.shadow_softness;double w[513]{},sum=0,sigma=radius/3.;
                for(int k=0;k<=radius;++k){w[k]=std::exp(-.5*k*k/(sigma*sigma));sum+=w[k]*(k?2:1);}
                Uniform1f(GetUniformLocation(blur,"centreWeight"),float(w[0]/sum));
                Uniform1i(GetUniformLocation(blur,"pairs"),(radius+1)/2);
                for(int k=1,j=0;k<=radius;k+=2,++j){const double b=k<radius?w[k+1]:0;
                    const auto name="taps["+std::to_string(j)+"]";
                    Uniform2f(GetUniformLocation(blur,name.c_str()),float(k+b/(w[k]+b)),float((w[k]+b)/sum));}
            }
            available=true;note=std::string(cpu?"CPU projected, setting ":"GPU stencil, setting ")+std::to_string(c.shadows)+", distance "+std::to_string(c.shadow_distance)+
                "%, opacity "+std::to_string(c.shadow_opacity)+"%, softness "+std::to_string(c.shadow_softness)+" px";
        }catch(const std::exception& e){available=cpu;post=false;note=std::string(e.what())+(cpu?"; CPU projected, hard edges":"; shadows disabled");}
    }
    GLuint program(const char* vs,const char* gs,const char* fs){
        GLuint p=CreateProgram();
        try{
            for(const auto& stage:{std::make_pair(GL_VERTEX_SHADER,vs),std::make_pair(GL_GEOMETRY_SHADER,gs),std::make_pair(GL_FRAGMENT_SHADER,fs)}){
                if(!stage.second)continue;
                GLuint shader=CreateShader(stage.first);const char* source=stage.second;std::string legacy;
                if(cpu){legacy=source;legacy.replace(0,legacy.find('\n'),"#version 130");source=legacy.c_str();}
                ShaderSource(shader,1,&source,nullptr);CompileShader(shader);
                GLint ok=0;GetShaderiv(shader,GL_COMPILE_STATUS,&ok);
                if(!ok){char log[2048]{};GetShaderInfoLog(shader,sizeof log,nullptr,log);DeleteShader(shader);throw std::runtime_error(std::string("shadow shader: ")+log);}
                AttachShader(p,shader);DeleteShader(shader);
            }
            LinkProgram(p);GLint ok=0;GetProgramiv(p,GL_LINK_STATUS,&ok);
            if(!ok){char log[2048]{};GetProgramInfoLog(p,sizeof log,nullptr,log);throw std::runtime_error(std::string("shadow link: ")+log);}
        }catch(...){DeleteProgram(p);throw;}
        return p;
    }
    void drop_mask(){
        if(mask_fbo)DeleteFramebuffers(1,&mask_fbo);
        if(mask_colour)DeleteRenderbuffers(1,&mask_colour);
        if(mask_depth)DeleteRenderbuffers(1,&mask_depth);
        if(filter_fbo[0])DeleteFramebuffers(2,filter_fbo);
        if(filter_texture[0])glDeleteTextures(2,filter_texture);
        mask_fbo=mask_colour=mask_depth=0;filter_fbo[0]=filter_fbo[1]=filter_texture[0]=filter_texture[1]=0;
        width=height=0;samples=-1;
    }
    ~Impl(){
        drop_mask();for(auto& entry:sources)if(entry.second.buffer)DeleteBuffers(1,&entry.second.buffer);
        for(GLuint p:{volume,flat,fold,composite,blur})if(p)DeleteProgram(p);
    }
    void matrix(GLint location,const Matrix& m){float f[16];for(int i=0;i<16;++i)f[i]=float(m[i]);UniformMatrix4fv(location,1,GL_FALSE,f);}
    Source& source(const WorldMesh& mesh){
        if(&mesh==last_mesh)return *last_source;
        auto [it,fresh]=sources.try_emplace(&mesh);auto& s=it->second;
        last_mesh=&mesh;last_source=&s;if(!fresh)return s;
        std::vector<float> vertices;if(!cpu)vertices.reserve(mesh.vertices.size()*3);
        for(const auto& v:mesh.vertices){if(!cpu)vertices.insert(vertices.end(),{v.x,v.y,v.z});s.bounds.add(Vec3{v.x,v.y,v.z});}
        for(unsigned i=0;i+2<mesh.vertices.size();i+=3){Bounds b;for(int k=0;k<3;++k){const auto& v=mesh.vertices[i+k];b.add(Vec3{v.x,v.y,v.z});}s.triangles.push_back(b);
            const auto& a=mesh.vertices[i];const auto& v=mesh.vertices[i+1];const auto& c=mesh.vertices[i+2];
            const double area=(double(v.z)-a.z)*(double(c.x)-a.x)-(double(v.x)-a.x)*(double(c.z)-a.z);
            s.projects_down.push_back(std::abs(area)>=.0001);
            const int x0=cell(b.lo.x),x1=cell(b.hi.x),z0=cell(b.lo.z),z1=cell(b.hi.z);
            if((std::int64_t(x1)-x0+1)*(std::int64_t(z1)-z0+1)>256)s.large.push_back(i);
            else for(int x=x0;x<=x1;++x)for(int z=z0;z<=z1;++z)s.grid[{x,z}].push_back(i);
        }
        if(cpu)return s;
        GLint previous;glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&previous);
        GenBuffers(1,&s.buffer);BindBuffer(GL_ARRAY_BUFFER,s.buffer);BufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(float),vertices.data(),GL_STATIC_DRAW);BindBuffer(GL_ARRAY_BUFFER,previous);
        return s;
    }
    Pose pose() const{
        Pose result;
        glGetDoublev(GL_MODELVIEW_MATRIX,result.modelview.data());
        result.model=multiply(view_inverse,result.modelview);
        const auto unit=identity();
        result.world_space=std::equal(unit.begin(),unit.end(),result.model.begin(),
            [](double a,double b){return std::abs(a-b)<=1e-7;});
        if(result.world_space)result.model=unit;
        result.serial=++pose_serial;
        return result;
    }
    void capture(const WorldMesh& mesh,unsigned first,unsigned count,std::uint64_t owner,int category,Vec3 origin,bool receiver,const Pose* cached){
        if(!collecting||!count)return;
        auto& src=source(mesh);
        Pose fetched;if(!cached)fetched=pose();
        const Pose& current=cached?*cached:fetched;
        // Reuse the previous entry only for a copy of the same pose() result
        // (same serial), so every part keeps exactly the matrices it was
        // captured with. Every mesh draw fetches its pose once.
        if(poses.empty() || !current.serial || poses.back().serial!=current.serial)
            poses.push_back({current.model,current.modelview,current.world_space,current.serial});
        auto [bounds_entry,fresh]=src.ranges.try_emplace(std::uint64_t(first)<<32|count);
        if(fresh)for(unsigned i=first;i<first+count;i+=3)bounds_entry->second.add(src.triangles.at(i/3));
        const auto& local=bounds_entry->second;
        parts.push_back({&src,&mesh,first,count,unsigned(poses.size()-1),current.world_space?local:transformed(local,current.model),owner,receiver,current.world_space});
        const int mode=config.shadows?config.shadows:5;
        if(owner && category && category<=std::max(2,mode)){
            const double dx=origin.x-eye.x,dy=origin.y-eye.y,dz=origin.z-eye.z;
            if(dx*dx+dy*dy+dz*dz<double(range)*range){auto& c=casters[owner];c.parts.push_back(parts.size()-1);c.bounds.add(parts.back().bounds);c.origin=origin;c.category=category;}
        }
    }
    std::vector<unsigned> select(const Part& p,const Bounds& footprint,Bounds& receiving){
        const Bounds local=p.world_space?footprint:transformed(footprint,inverse(model(p)));std::vector<unsigned> candidates;
        const int x0=cell(local.lo.x),x1=cell(local.hi.x),z0=cell(local.lo.z),z1=cell(local.hi.z);
        if((std::int64_t(x1)-x0+1)*(std::int64_t(z1)-z0+1)>4096){for(unsigned i=p.first;i<p.first+p.count;i+=3)candidates.push_back(i);}
        else {
            // Buckets are built in mesh order. A city material span only needs
            // its own triangles, even when many materials share the same cell.
            auto append_range=[&](const std::vector<unsigned>& bucket) {
                const auto first=std::lower_bound(bucket.begin(),bucket.end(),p.first);
                const auto end=std::lower_bound(first,bucket.end(),p.first+p.count);
                candidates.insert(candidates.end(),first,end);
            };
            append_range(p.source->large);
            for(int x=x0;x<=x1;++x)for(int z=z0;z<=z1;++z){
                const auto it=p.source->grid.find({x,z});
                if(it!=p.source->grid.end())append_range(it->second);
            }
            std::sort(candidates.begin(),candidates.end());candidates.erase(std::unique(candidates.begin(),candidates.end()),candidates.end());}
        std::vector<unsigned> indices;
        for(unsigned i:candidates){if(i<p.first||i>=p.first+p.count||!p.source->triangles[i/3].overlaps(local))continue;
            if(p.world_space){
                if(!p.source->projects_down[i/3])continue;
                receiving.add(p.source->triangles[i/3]);
            }else{
                Bounds world;Vec3 v[3];for(int k=0;k<3;++k){const auto& a=p.mesh->vertices[i+k];v[k]=transform(model(p),{a.x,a.y,a.z});world.add(v[k]);}
                const double area=(v[1].z-v[0].z)*(v[2].x-v[0].x)-(v[1].x-v[0].x)*(v[2].z-v[0].z);
                if(std::abs(area)<.0001 || !world.overlaps(footprint))continue;
                receiving.add(world);
            }
            indices.insert(indices.end(),{i,i+1,i+2});
        }return indices;
    }
    void bind(const Part& p,GLuint program){
        glLoadMatrixd(modelview(p).data());if(program==volume || program==flat)matrix(program==volume?volume_model:flat_model,model(p));
        BindBuffer(GL_ARRAY_BUFFER,p.source->buffer);glVertexPointer(3,GL_FLOAT,0,nullptr);
    }
    void volumes(const Part& p,const std::vector<unsigned>* indices,bool subtract){
        const unsigned count=indices?unsigned(indices->size()):p.count,batch=subtract?63*3:127*3;
        for(unsigned first=0;first<count;first+=batch){
            const unsigned n=std::min(batch,count-first);UseProgram(volume);bind(p,volume);
            Uniform1i(blocker,subtract);glStencilMask(0x7f);glEnable(GL_DEPTH_TEST);glEnable(GL_DEPTH_CLAMP);
            glDepthFunc(subtract?GL_LESS:GL_LEQUAL);glStencilFunc(GL_ALWAYS,0,0xff);
            StencilOpSeparate(GL_FRONT,GL_KEEP,GL_DECR_WRAP,GL_KEEP);StencilOpSeparate(GL_BACK,GL_KEEP,GL_INCR_WRAP,GL_KEEP);
            if(indices)glDrawElements(GL_TRIANGLES,n,GL_UNSIGNED_INT,indices->data()+first);else glDrawArrays(GL_TRIANGLES,p.first+first,n);
            glDisable(GL_DEPTH_CLAMP);glDisable(GL_DEPTH_TEST);UseProgram(fold);
            glStencilMask(0xff);glStencilFunc(GL_NOTEQUAL,0x80,0x7f);glStencilOp(GL_KEEP,GL_KEEP,subtract?GL_ZERO:GL_REPLACE);
            glDrawArrays(GL_TRIANGLES,0,3);stats.draws+=2;
        }
    }
    void check_fbo(){if(CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("incomplete shadow feather target");}
    void mask_renderbuffer(GLuint& id,GLenum format,GLenum attachment) {
        GenRenderbuffers(1,&id);BindRenderbuffer(GL_RENDERBUFFER,id);
        if(samples)RenderbufferStorageMultisample(GL_RENDERBUFFER,samples,format,width,height);
        else RenderbufferStorage(GL_RENDERBUFFER,format,width,height);
        FramebufferRenderbuffer(GL_FRAMEBUFFER,attachment,GL_RENDERBUFFER,id);
    }
    void prepare_mask(int w,int h,int ns) {
        if(width!=w || height!=h || samples!=ns){
            drop_mask();width=w;height=h;samples=ns;
            GenFramebuffers(2,filter_fbo);glGenTextures(2,filter_texture);
            for(int i=0;i<2;++i){
                glBindTexture(GL_TEXTURE_2D,filter_texture[i]);glTexImage2D(GL_TEXTURE_2D,0,GL_R16F,w,h,0,GL_RED,GL_FLOAT,nullptr);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                BindFramebuffer(GL_FRAMEBUFFER,filter_fbo[i]);FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,filter_texture[i],0);check_fbo();
            }
            GenFramebuffers(1,&mask_fbo);BindFramebuffer(GL_FRAMEBUFFER,mask_fbo);
            if(ns)mask_renderbuffer(mask_colour,GL_R8,GL_COLOR_ATTACHMENT0);
            else FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,filter_texture[0],0);
            mask_attached=false;
        }
        BindFramebuffer(GL_FRAMEBUFFER,mask_fbo);
        if(!mask_attached) {
            // Attach once per frame. Resizing or recreating the scene can recycle
            // the numeric GL name while this framebuffer still holds the old object.
            if(!scene_depth && !mask_depth)mask_renderbuffer(mask_depth,GL_DEPTH24_STENCIL8,GL_DEPTH_STENCIL_ATTACHMENT);
            FramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,scene_depth?scene_depth:mask_depth);
            check_fbo();mask_attached=true;
        }
    }
    void feather(GLuint scene,int w,int h,int ns,int left,int low,int right,int top){
        prepare_mask(w,h,ns);
        if(!scene_depth){
            BindFramebuffer(GL_READ_FRAMEBUFFER,scene);BindFramebuffer(GL_DRAW_FRAMEBUFFER,mask_fbo);
            BlitFramebuffer(left,low,right,top,left,low,right,top,GL_STENCIL_BUFFER_BIT,GL_NEAREST);
        }
        // The last pass only feeds receiver pixels inside the caster scissor.
        // Populate its entire input footprint, including bilinear neighbours,
        // so a larger shadow from the preceding caster cannot bleed into it.
        const int pad=config.shadow_softness+1;
        const int x0=std::max(0,left-pad),x1=std::min(w,right+pad);
        const int y0=std::max(0,low-pad),y1=std::min(h,top+pad);
        BindFramebuffer(GL_FRAMEBUFFER,mask_fbo);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glScissor(x0,y0,x1-x0,y1-y0);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
        glStencilMask(0);glStencilFunc(GL_EQUAL,0x80,0x80);glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);glDisable(GL_DEPTH_TEST);
        glScissor(left,low,right-left,top-low);UseProgram(fold);glDrawArrays(GL_TRIANGLES,0,3);
        if(ns){
            BindFramebuffer(GL_READ_FRAMEBUFFER,mask_fbo);BindFramebuffer(GL_DRAW_FRAMEBUFFER,filter_fbo[0]);
            glScissor(x0,y0,x1-x0,y1-y0);
            BlitFramebuffer(x0,y0,x1,y1,x0,y0,x1,y1,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        }
        glDisable(GL_STENCIL_TEST);UseProgram(blur);glViewport(0,0,w,h);
        for(int i=0;i<2;++i){
            glScissor(left,i?low:y0,right-left,i?top-low:y1-y0);
            BindFramebuffer(GL_FRAMEBUFFER,filter_fbo[1-i]);glBindTexture(GL_TEXTURE_2D,filter_texture[i]);
            Uniform2f(blur_axis,i?0.f:1.f,i?1.f:0.f);glDrawArrays(GL_TRIANGLES,0,3);
        }
        glBindTexture(GL_TEXTURE_2D,filter_texture[0]);BindFramebuffer(GL_FRAMEBUFFER,scene);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);glEnable(GL_STENCIL_TEST);stats.draws+=3;
    }
    struct Receiver {const Part* part;std::vector<unsigned> indices;};
    // One caster ready to draw: its receivers, ceiling, opacity and scissor.
    struct Job {const Caster* caster;std::vector<Receiver> receivers;Bounds receiving;double ceiling,alpha;
                int left,low,right,top;bool horizontal;};
    std::vector<Job> jobs;
    bool batching=true; // WOJ_SHADOW_BATCH=off draws each caster as its own group
    bool cockpit_off=false; // WOJ_COCKPIT_SHADOWS=off: diagnostic, world shadows only
    // The cockpit's reach (docs/SHADOWS.md#cockpit-shadows): the farthest
    // captured point of the cockpit whose fixed geometry reach_layout names,
    // in world units from the eye, plus one; 0 until measured. cockpit_layout: this
    // frame's layout, or -1 for a cockpit that moves about the eye.
    int reach_layout=-1,cockpit_layout=-1;double reach_scale=0,reach=0;
    // A volume-count round: up to 127 caster or 63 blocker triangles of one part.
    struct Round {const Part* part;const std::vector<unsigned>* indices;unsigned first,count;bool subtract;};
    std::vector<Round> rounds;std::vector<unsigned> round_start;

    Vec3 world_vertex(const Part& p,unsigned i) const {
        const auto& v=p.mesh->vertices[i];
        return p.world_space?Vec3{v.x,v.y,v.z}:transform(model(p),{v.x,v.y,v.z});
    }
    void cpu_mask(const Caster& c,const std::vector<Receiver>& receivers,double ceiling,
                  const Bounds& receiving,GLuint bit) {
        using namespace projected_shadow;
        glLoadMatrixd(view.data());
        projected_vertices.clear();
        for(auto i:c.parts) {
            const auto& p=parts[i];
            for(unsigned j=p.first;j<p.first+p.count;++j)projected_vertices.push_back(world_vertex(p,j));
        }
        auto project=[&](const std::array<double,3>& h,bool masked) {
            glDisable(GL_DEPTH_TEST);glStencilMask(bit);
            glStencilFunc(masked?GL_EQUAL:GL_ALWAYS,bit|1,1);
            glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
            for(auto& v:projected_vertices)v.y=h[0]*v.x+h[1]*v.z+h[2];
            glVertexPointer(3,GL_DOUBLE,sizeof(Vec3),projected_vertices.data());
            glDrawArrays(GL_TRIANGLES,0,projected_vertices.size());++stats.draws;
        };
        if(receiving.lo.y==receiving.hi.y){project({0,0,receiving.lo.y},false);return;}
        std::vector<Surface> surfaces;
        for(const auto& r:receivers)
            for(std::size_t i=0;i<r.indices.size();i+=3)
                surfaces.emplace_back(Triangle{world_vertex(*r.part,r.indices[i]),
                    world_vertex(*r.part,r.indices[i+1]),world_vertex(*r.part,r.indices[i+2])},ceiling);
        std::map<std::array<double,3>,std::vector<std::size_t>> planes;
        for(std::size_t i=0;i<surfaces.size();++i)planes[surfaces[i].height].push_back(i);
        for(const auto& [height,group]:planes) {
            // Bit zero marks only the visible first receiver below the aircraft.
            // Project its actual silhouette once per plane, regardless of overlaps.
            glStencilMask(1);glClear(GL_STENCIL_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1,-1);
            glStencilFunc(GL_ALWAYS,1,1);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
            glBegin(GL_TRIANGLES);
            for(auto i:group)for(const auto& f:first_hit(surfaces[i],surfaces,ceiling))
                for(std::size_t j=1;j+1<f.size();++j)for(auto v:{f[0],f[j],f[j+1]})glVertex3d(v.x,v.y,v.z);
            glEnd();++stats.draws;glDisable(GL_POLYGON_OFFSET_FILL);
            project(height,true);
        }
    }
    // A receiver inside this box must survive the same near plane as the
    // original scene. Include all near-plane/box-edge intersections. Their
    // projected extrema bound the clipped convex box even in cockpit view.
    bool screen_rect(const Bounds& box,int margin,int& left,int& low,int& right,int& top) const {
        struct Clip {double x,y,z,w;};
        Clip corners[8];
        double x0=std::numeric_limits<double>::max(),y0=x0,x1=-x0,y1=-x0;
        bool visible=false,unbounded=false,clipped=false;
        auto include=[&](Clip p) {
            visible=true;
            if(p.w<=1.e-8){unbounded=true;return;}
            x0=std::min(x0,p.x/p.w);x1=std::max(x1,p.x/p.w);
            y0=std::min(y0,p.y/p.w);y1=std::max(y1,p.y/p.w);
        };
        for(unsigned i=0;i<8;++i) {
            const auto p=box.corner(i),v=transform(view_projection,p);
            const double w=view_projection[3]*p.x+view_projection[7]*p.y+view_projection[11]*p.z+view_projection[15];
            corners[i]={v.x,v.y,v.z,w};
            if(v.z+w>=0)include(corners[i]);else clipped=true;
        }
        if(!visible)return false;
        if(clipped)for(unsigned i=0;i<8;++i)for(unsigned edge:{1u,2u,4u}) {
            if(i&edge)continue;
            const auto a=corners[i],b=corners[i|edge];
            const double da=a.z+a.w,db=b.z+b.w;
            if((da<0)==(db<0))continue;
            const double t=da/(da-db);
            include({a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),0,a.w+t*(b.w-a.w)});
        }
        left=viewport[0];low=viewport[1];right=left+viewport[2];top=low+viewport[3];
        if(!unbounded) {
            // Clamp before integer conversion even for corners close to the eye.
            auto px=[&](double x){return viewport[0]+(std::clamp(x,-2.,2.)+1)*viewport[2]/2;};
            auto py=[&](double y){return viewport[1]+(std::clamp(y,-2.,2.)+1)*viewport[3]/2;};
            left=std::max(left,int(std::floor(px(x0)))-margin);right=std::min(right,int(std::ceil(px(x1)))+margin);
            low=std::max(low,int(std::floor(py(y0)))-margin);top=std::min(top,int(std::ceil(py(y1)))+margin);
        }
        return left<right && low<top;
    }
    // Darken one caster's receivers: the last step of every caster. Used per
    // caster in a group, after any feather, with the state set here or by
    // composite_state.
    void composite_state(GLuint coverage) {
        if(!cpu || post)UseProgram(composite);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_EQUAL);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glStencilMask(coverage);glStencilFunc(GL_EQUAL,coverage,coverage);glStencilOp(GL_KEEP,GL_KEEP,GL_ZERO);
    }
    void composite_receivers(const Job& job) {
        glScissor(job.left,job.low,job.right-job.left,job.top-job.low);
        if(!cpu || post)Uniform1f(opacity,float(job.alpha));
        else glColor4f(0,0,0,float(job.alpha));
        for(const auto& r:job.receivers){
            if(cpu){
                glLoadMatrixd(modelview(*r.part).data());
                glVertexPointer(3,GL_FLOAT,sizeof(WorldVertex),&r.part->mesh->vertices.front().x);
            }else bind(*r.part,composite);
            glDrawElements(GL_TRIANGLES,r.indices.size(),GL_UNSIGNED_INT,r.indices.data());++stats.draws;}
        ++stats.casters;for(auto i:job.caster->parts)stats.triangles+=parts[i].count/3;
    }
    void feather_job(const Job& job,GLuint scene,int ns) {
        feather(scene,viewport[0]+viewport[2],viewport[1]+viewport[3],ns,job.left,job.low,job.right,job.top);
        glEnable(GL_SCISSOR_TEST);
    }
    // One caster at a time, every step in turn: the CPU projector's order on
    // OpenGL 1.4-3.1, unchanged.
    void draw_alone(const Job& job,GLuint coverage,GLuint scene,int ns) {
        glEnable(GL_SCISSOR_TEST);glScissor(job.left,job.low,job.right-job.left,job.top-job.low);
        glStencilMask(0xff);glClearStencil(0);glClear(GL_STENCIL_BUFFER_BIT);
        glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glDisable(GL_BLEND);
        if(shader_context)UseProgram(0);
        cpu_mask(*job.caster,job.receivers,job.ceiling,job.receiving,GLuint(coverage));
        if(config.shadow_softness && post)feather_job(job,scene,ns);
        glEnable(GL_SCISSOR_TEST);composite_state(coverage);composite_receivers(job);++stats.groups;
    }
    // GPU stencil casters [first,last), whose rectangles are pairwise disjoint,
    // one phase at a time (docs/SHADOWS.md#grouped-drawing). Each caster's own
    // operations keep their order, and each draw has the same program,
    // uniforms, geometry and state as when the caster is drawn alone.
    void draw_group(std::size_t first,std::size_t last,GLuint coverage,GLuint scene,int ns,bool soft) {
        auto scissor=[](const Job& j){glScissor(j.left,j.low,j.right-j.left,j.top-j.low);};
        // Clear each rectangle's stencil.
        glEnable(GL_SCISSOR_TEST);glStencilMask(0xff);glClearStencil(0);
        for(std::size_t i=first;i<last;++i){scissor(jobs[i]);glClear(GL_STENCIL_BUFFER_BIT);}
        glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glDisable(GL_BLEND);
        // Coverage for casters over one flat receiving height.
        bool flat_state=false;
        for(std::size_t i=first;i<last;++i) {
            const auto& job=jobs[i];if(!job.horizontal)continue;
            if(!flat_state) {
                UseProgram(flat);glDisable(GL_DEPTH_TEST);
                glStencilMask(0x80);glStencilFunc(GL_ALWAYS,0x80,0x80);glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);flat_state=true;
            }
            scissor(job);Uniform1f(flat_ceiling,float(job.receiving.lo.y));
            for(auto index:job.caster->parts){const auto& p=parts[index];bind(p,flat);glDrawArrays(GL_TRIANGLES,p.first,p.count);++stats.draws;}
        }
        // Volume counts in rounds of at most 127 caster or 63 blocker
        // triangles, each followed by its fold. Round k of every caster runs
        // before round k+1 of any, so each caster's rounds keep their order.
        rounds.clear();round_start.clear();
        for(std::size_t i=first;i<last;++i) {
            const auto& job=jobs[i];round_start.push_back(unsigned(rounds.size()));if(job.horizontal)continue;
            auto add=[&](const Part& p,const std::vector<unsigned>* indices,bool subtract) {
                const unsigned count=indices?unsigned(indices->size()):p.count,batch=subtract?63*3:127*3;
                for(unsigned at=0;at<count;at+=batch)rounds.push_back({&p,indices,at,std::min(batch,count-at),subtract});
            };
            for(auto index:job.caster->parts)add(parts[index],nullptr,false);
            if(job.receiving.hi.y-job.receiving.lo.y>1)for(const auto& r:job.receivers)add(*r.part,&r.indices,true);
        }
        round_start.push_back(unsigned(rounds.size()));
        for(unsigned k=0;;++k) {
            bool any=false;
            for(std::size_t i=first;i<last;++i) {
                const unsigned at=round_start[i-first]+k;if(at>=round_start[i-first+1])continue;
                if(!any) {
                    UseProgram(volume);glStencilMask(0x7f);glEnable(GL_DEPTH_TEST);glEnable(GL_DEPTH_CLAMP);
                    glStencilFunc(GL_ALWAYS,0,0xff);
                    StencilOpSeparate(GL_FRONT,GL_KEEP,GL_DECR_WRAP,GL_KEEP);StencilOpSeparate(GL_BACK,GL_KEEP,GL_INCR_WRAP,GL_KEEP);any=true;
                }
                const auto& r=rounds[at];
                scissor(jobs[i]);Uniform1f(volume_ceiling,float(jobs[i].ceiling));Uniform1i(blocker,r.subtract);
                glDepthFunc(r.subtract?GL_LESS:GL_LEQUAL);bind(*r.part,volume);
                if(r.indices)glDrawElements(GL_TRIANGLES,r.count,GL_UNSIGNED_INT,r.indices->data()+r.first);
                else glDrawArrays(GL_TRIANGLES,r.part->first+r.first,r.count);
            }
            if(!any)break;
            glDisable(GL_DEPTH_CLAMP);glDisable(GL_DEPTH_TEST);UseProgram(fold);
            glStencilMask(0xff);glStencilFunc(GL_NOTEQUAL,0x80,0x7f);
            for(std::size_t i=first;i<last;++i) {
                const unsigned at=round_start[i-first]+k;if(at>=round_start[i-first+1])continue;
                scissor(jobs[i]);glStencilOp(GL_KEEP,GL_KEEP,rounds[at].subtract?GL_ZERO:GL_REPLACE);
                glDrawArrays(GL_TRIANGLES,0,3);stats.draws+=2;
            }
        }
        // Darken. A soft caster's feather comes first; it runs with blending
        // off, as when the caster is drawn alone.
        if(soft) {
            for(std::size_t i=first;i<last;++i) {
                glDisable(GL_BLEND);feather_job(jobs[i],scene,ns);composite_state(coverage);composite_receivers(jobs[i]);
            }
        } else {
            composite_state(coverage);
            for(std::size_t i=first;i<last;++i)composite_receivers(jobs[i]);
        }
        ++stats.groups;
    }
    // Build the per-frame receiver index (docs/SHADOWS.md#cpu-work). Cells are
    // 16384 units, as in each source's triangle grid, over the X/Z rectangle
    // that holds every caster footprint. A receiver part outside it cannot
    // overlap any footprint and is left out. One covering more than 16 cells,
    // or with a coordinate that is not finite, is a candidate for every query.
    // Each bucket lists its parts in capture order.
    void index_parts(){
        auto& ix=index;ix.active=false;
        if(!ix.enabled)return;
        double lx=std::numeric_limits<double>::infinity(),lz=lx,hx=-lx,hz=-lx;
        for(const auto& entry:casters){const auto& b=entry.second.bounds;
            lx=std::min(lx,b.lo.x);lz=std::min(lz,b.lo.z);hx=std::max(hx,b.hi.x);hz=std::max(hz,b.hi.z);}
        constexpr double limit=1e12;
        auto usable=[&](double v){return std::isfinite(v) && std::abs(v)<limit;};
        if(!usable(lx) || !usable(lz) || !usable(hx) || !usable(hz) || lx>hx || lz>hz)return;
        const int cx0=cell(lx),cx1=cell(hx),cz0=cell(lz),cz1=cell(hz);
        const std::int64_t cells=(std::int64_t(cx1)-cx0+1)*(std::int64_t(cz1)-cz0+1);
        if(cells>65536)return;
        ix.x0=cx0;ix.z0=cz0;ix.w=cx1-cx0+1;ix.h=cz1-cz0+1;
        ix.start.assign(std::size_t(cells)+1,0);ix.large.clear();
        // Classify once; the second pass fills the counted buckets.
        auto span=[&](const Bounds& b,int& a0,int& a1,int& b0,int& b1)->int {
            if(!usable(b.lo.x) || !usable(b.hi.x) || !usable(b.lo.z) || !usable(b.hi.z))return 2;
            if(b.hi.x<lx || b.lo.x>hx || b.hi.z<lz || b.lo.z>hz)return 0;
            a0=std::max(cell(b.lo.x),cx0);a1=std::min(cell(b.hi.x),cx1);
            b0=std::max(cell(b.lo.z),cz0);b1=std::min(cell(b.hi.z),cz1);
            return (std::int64_t(a1)-a0+1)*(std::int64_t(b1)-b0+1)>16?2:1;
        };
        for(unsigned i=0;i<parts.size();++i) {
            if(!parts[i].receiver)continue;
            int a0,a1,b0,b1;const int kind=span(parts[i].bounds,a0,a1,b0,b1);
            if(kind==2){ix.large.push_back(i);continue;}
            if(kind==1)for(int z=b0;z<=b1;++z)for(int x=a0;x<=a1;++x)++ix.start[std::size_t(z-cz0)*ix.w+(x-cx0)+1];
        }
        for(std::size_t c=1;c<ix.start.size();++c)ix.start[c]+=ix.start[c-1];
        ix.items.resize(ix.start.back());
        std::vector<unsigned>& fill=ix.candidates;fill.assign(ix.start.begin(),ix.start.end()-1);
        for(unsigned i=0;i<parts.size();++i) {
            if(!parts[i].receiver)continue;
            int a0,a1,b0,b1;
            if(span(parts[i].bounds,a0,a1,b0,b1)!=1)continue;
            for(int z=b0;z<=b1;++z)for(int x=a0;x<=a1;++x)ix.items[fill[std::size_t(z-cz0)*ix.w+(x-cx0)]++]=i;
        }
        ix.marks.assign((parts.size()+63)/64,0);ix.active=true;
    }
    // Parts to test against one caster footprint, in capture order. Only
    // called with an active index; without one, finish() walks every part.
    const std::vector<unsigned>& candidates(const Bounds& footprint){
        auto& ix=index;ix.candidates.clear();
        auto mark=[&](unsigned i){ix.marks[i>>6]|=std::uint64_t(1)<<(i&63);};
        for(unsigned i:ix.large)mark(i);
        // The footprint's X/Z extent is its caster's, inside the indexed area.
        const int a0=std::max(cell(footprint.lo.x),ix.x0),a1=std::min(cell(footprint.hi.x),ix.x0+ix.w-1);
        const int b0=std::max(cell(footprint.lo.z),ix.z0),b1=std::min(cell(footprint.hi.z),ix.z0+ix.h-1);
        for(int z=b0;z<=b1;++z)for(int x=a0;x<=a1;++x) {
            const std::size_t c=std::size_t(z-ix.z0)*ix.w+(x-ix.x0);
            for(unsigned k=ix.start[c];k<ix.start[c+1];++k)mark(ix.items[k]);
        }
        for(std::size_t w=0;w<ix.marks.size();++w)
            for(std::uint64_t bits=ix.marks[w];bits;bits&=bits-1)ix.candidates.push_back(unsigned(w*64+__builtin_ctzll(bits)));
        std::fill(ix.marks.begin(),ix.marks.end(),0);
        return ix.candidates;
    }
    void finish(){
        finished=collecting;collecting=false;if(casters.empty())return;
        // The check at the end must see only this pass's errors. Drawing earlier
        // in the session can leave one pending (the loading screen's
        // glDrawBuffer on an EGL pbuffer), and it is not a shadow failure.
        while(glGetError()!=GL_NO_ERROR){}
        State state(*this);GLint stencil=0;glGetIntegerv(GL_STENCIL_BITS,&stencil);
        if(stencil<(cpu?2:8))throw std::runtime_error("scene stencil unavailable");
        const GLuint coverage=stencil>=8?0x80:2;
        glMatrixMode(GL_MODELVIEW);glActiveTexture(GL_TEXTURE0);glDisable(GL_TEXTURE_2D);glDisable(GL_FOG);glDisable(GL_ALPHA_TEST);
        glDisable(GL_LIGHTING);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glDisable(GL_POLYGON_OFFSET_FILL);glFrontFace(GL_CCW);
        glDepthMask(GL_FALSE);glEnable(GL_STENCIL_TEST);glEnableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        if(buffer_context){BindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);if(cpu)BindBuffer(GL_ARRAY_BUFFER,0);}
        // Preserve the emission attachment: shadows must not manufacture or
        // erase light in the selective-bloom mask.
        GLint buffers_count=1;if(fbo_context)glGetIntegerv(GL_MAX_DRAW_BUFFERS,&buffers_count);
        std::vector<GLenum> draw_buffers(std::min(8,buffers_count));for(unsigned i=0;i<draw_buffers.size();++i){GLint b;glGetIntegerv(fbo_context?GL_DRAW_BUFFER0+i:GL_DRAW_BUFFER,&b);draw_buffers[i]=b;}
        while(draw_buffers.size()>1 && draw_buffers.back()==GL_NONE)draw_buffers.pop_back();
        struct RestoreBuffers{Impl& s;const std::vector<GLenum>& buffers;GLuint fbo;~RestoreBuffers(){
            if(s.fbo_context)s.BindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);
            if(fbo)s.DrawBuffers(buffers.size(),buffers.data());else glDrawBuffer(buffers[0]);
        }} restore{*this,draw_buffers,GLuint(state.draw)};
        // GL_BACK is accepted by glDrawBuffer, but older glDrawBuffers needs
        // the explicit left buffer when targeting a non-stereo window.
        const GLenum colour=state.draw?GL_COLOR_ATTACHMENT0:GL_BACK_LEFT;if(state.draw)DrawBuffers(1,&colour);
        if(!cpu){
        for(GLuint p:{volume,flat}){UseProgram(p);matrix(p==volume?volume_vp:flat_vp,view_projection);}
        UseProgram(volume);Uniform3f(volume_eye,eye.x,eye.y,eye.z);
        }
        // This bottom is below every selected receiver; depth clamp closes both
        // camera clipping planes as in GP1, including a camera inside a volume.
        double bottom=-16777216.;for(const auto& p:parts)bottom=std::min(bottom,p.bounds.lo.y-65536);
        index_parts();
        if(!cpu)Uniform1f(volume_bottom,float(bottom));
        GLint ns=0;glGetIntegerv(GL_SAMPLES,&ns);
        mask_attached=false;scene_depth=0;
        if(state.draw && post && config.shadow_softness){
            GLint type=0;
            GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&type);
            if(type==GL_RENDERBUFFER){
                GLint depth_type=0;
                GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE,&depth_type);
                if(depth_type==GL_RENDERBUFFER){
                    GLint depth=0,stencil_name=0;
                    GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&depth);
                    GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME,&stencil_name);
                    if(depth==stencil_name)scene_depth=GLuint(depth);
                }
            }
        }
        // Choose every caster's receivers and rectangle first. This makes no
        // OpenGL call, so drawing can then be grouped (docs/SHADOWS.md#grouped-drawing).
        jobs.clear();
        for(const auto& [owner,c]:casters){
            const double ceiling=c.category==5?c.bounds.lo.y-2:std::max(c.origin.y,c.bounds.lo.y)+32;
            Bounds footprint=c.bounds;footprint.lo.y=bottom;footprint.hi.y=ceiling;
            // The parts to test, in capture order: the index's candidates, or
            // every part, walked directly as before when there is no index.
            // (Listing every part for each caster cost i686 about 0.15 ms
            // a frame; docs/SHADOWS.md#cpu-work.)
            const std::vector<unsigned>* nearby=index.active?&candidates(footprint):nullptr;
            auto each_nearby=[&](auto&& visit) {
                if(nearby){for(const unsigned i:*nearby)visit(parts[i]);}
                else for(const auto& p:parts)visit(p);
            };
            if(view_culling) {
                // Every pixel this caster can darken lies in its footprint
                // between the lowest overlapping receiver and its ceiling. If
                // that column is off screen, skip receiver selection; the box
                // tested below lies inside it (docs/VIEW-CULLING.md#shadows).
                double lowest=ceiling;bool any=false;
                each_nearby([&](const Part& p) {
                    if(p.receiver && p.owner!=owner && p.bounds.overlaps(footprint)){any=true;lowest=std::min(lowest,p.bounds.lo.y);}});
                if(!any)continue;
                Bounds column=footprint;column.lo.y=std::max(bottom,lowest);
                int l,b,r,t;if(!screen_rect(column,config.shadow_softness+4,l,b,r,t)){++stats.culled;continue;}
            }
            std::vector<Receiver> receivers;
            Bounds receiving;
            each_nearby([&](const Part& p) {
                if(!p.receiver||p.owner==owner||!p.bounds.overlaps(footprint))return;
                auto indices=select(p,footprint,receiving);if(indices.empty())return;
                stats.receivers+=indices.size()/3;receivers.push_back({&p,std::move(indices)});
            });
            if(receivers.empty())continue;
            double alpha=((config.shadow_opacity*255+50)/100)/255.;
            if(config.shadow_distance<100){const auto d=c.origin;const double distance=std::sqrt((d.x-eye.x)*(d.x-eye.x)+(d.y-eye.y)*(d.y-eye.y)+(d.z-eye.z)*(d.z-eye.z));
                const double t=std::clamp((distance/range-.85)/.15,0.,1.);alpha*=1-t*t*(3-2*t);}
            if(alpha<=0)continue;
            Bounds box=footprint;box.lo.y=receiving.lo.y;box.hi.y=std::min(ceiling,receiving.hi.y);
            Job job{&c,std::move(receivers),receiving,ceiling,alpha,0,0,0,0,receiving.lo.y==receiving.hi.y};
            if(!screen_rect(box,config.shadow_softness+4,job.left,job.low,job.right,job.top))continue;
            jobs.push_back(std::move(job));
        }
        const bool soft=config.shadow_softness && post;
        if(cpu) {
            for(const auto& job:jobs)draw_alone(job,coverage,state.draw,ns);
        } else {
            // Consecutive casters whose rectangles are pairwise disjoint form
            // one group. Every scene write is scissored to its caster's
            // rectangle, and the feather's padded reach lies in its own
            // textures, so no caster in a group can see another's pixels.
            // Groups keep the casters' order, so overlapping shadows still
            // darken in the same order. WOJ_SHADOW_BATCH=off puts each caster alone.
            auto apart=[](const Job& a,const Job& b) {
                return a.right<=b.left || b.right<=a.left || a.top<=b.low || b.top<=a.low;
            };
            for(std::size_t first=0;first<jobs.size();) {
                std::size_t last=first+1;
                while(batching && last<jobs.size() &&
                      std::all_of(jobs.begin()+first,jobs.begin()+last,[&](const Job& j){return apart(j,jobs[last]);}))++last;
                draw_group(first,last,coverage,state.draw,ns,soft);first=last;
            }
        }
        if(const auto error=glGetError();error!=GL_NO_ERROR)throw std::runtime_error("OpenGL shadow error "+std::to_string(error));
    }

    // Cockpit shadows (docs/SHADOWS.md#cockpit-shadows). The cockpit is drawn
    // in eye space many times larger than the craft it sits in. Dividing its
    // eye-space position by the scale about the eye gives the same picture
    // and the cockpit's place in the world, where the frame's casters are
    // tested. Coordinates are kept relative to the eye, so they stay small.
    // lit: the alpha mask of a screen or lamp texture, with the face's texture
    // coordinates; its lit texels are left out of every shade.
    struct CockpitFace {std::array<Vec3,3> rel,eye;Bounds bounds;bool painter;GLuint lit=0;std::array<std::array<double,2>,3> uv{};};
    std::vector<CockpitFace> cockpit_faces;
    // cockpit_failed: a cockpit pass failed; the world shadows carry on.
    bool cockpit_active=false,cockpit_failed=false;double cockpit_scale=1;
    static Vec3 linear(const Matrix& m,Vec3 v){return {m[0]*v.x+m[4]*v.y+m[8]*v.z,m[1]*v.x+m[5]*v.y+m[9]*v.z,m[2]*v.x+m[6]*v.y+m[10]*v.z};}
    double ceiling_of(const Caster& c) const {return c.category==5?c.bounds.lo.y-2:std::max(c.origin.y,c.bounds.lo.y)+32;}
    double alpha_of(const Caster& c) const {
        double alpha=((config.shadow_opacity*255+50)/100)/255.;
        if(config.shadow_distance<100){const auto d=c.origin;const double distance=std::sqrt((d.x-eye.x)*(d.x-eye.x)+(d.y-eye.y)*(d.y-eye.y)+(d.z-eye.z)*(d.z-eye.z));
            const double t=std::clamp((distance/range-.85)/.15,0.,1.);alpha*=1-t*t*(3-2*t);}
        return alpha;
    }
    bool cockpit_begin(double scale,int layout) {
        cockpit_faces.clear();cockpit_active=false;
        const int mode=config.shadows?config.shadows:5;
        if(!available || !enabled || !finished || cockpit_failed || cockpit_off || mode<3 || !(scale>0))return false;
        // A cockpit fixed about the eye lies within reach world units of it,
        // measured from its own captured faces. A caster whose footprint stays
        // farther away along x or z, or whose ceiling lies below that, cannot
        // shade it, and cockpit_finish() would find nothing to draw. A frame
        // with no caster but the player is skipped for every cockpit; the
        // first frame of each layout with one, and those of a cockpit that
        // moves about the eye, are captured.
        const bool measured=layout>=0 && layout==reach_layout && scale==reach_scale && reach>0;
        if(measured)stats.cockpit_reach=reach;
        if(std::none_of(casters.begin(),casters.end(),[&](const auto& e) {
            const auto& c=e.second;
            return c.category!=2 && (!measured || (ceiling_of(c)>eye.y-reach &&
                   c.bounds.lo.x<eye.x+reach && c.bounds.hi.x>eye.x-reach && c.bounds.lo.z<eye.z+reach && c.bounds.hi.z>eye.z-reach));
        }))return false;
        cockpit_scale=scale;cockpit_layout=layout;cockpit_active=true;return true;
    }
    void cockpit_capture(const WorldMesh& mesh,unsigned first,unsigned count,bool painter,GLuint lit) {
        if(!cockpit_active)return;
        Matrix modelview;glGetDoublev(GL_MODELVIEW_MATRIX,modelview.data());
        for(unsigned i=first;i+3<=first+count && i+3<=mesh.vertices.size();i+=3) {
            CockpitFace f{};f.painter=painter;f.lit=lit;
            for(int k=0;k<3;++k) {
                const auto& v=mesh.vertices[i+k];
                f.uv[k]={v.u,v.v};
                f.eye[k]=transform(modelview,{v.x,v.y,v.z});
                f.rel[k]=linear(view_inverse,{f.eye[k].x/cockpit_scale,f.eye[k].y/cockpit_scale,f.eye[k].z/cockpit_scale});
                f.bounds.add(f.rel[k]);
            }
            cockpit_faces.push_back(f);
        }
    }
    void cockpit_finish() {
        if(!cockpit_active)return;
        cockpit_active=false;
        if(cockpit_faces.empty())return;
        using namespace projected_shadow;
        Bounds cockpit;for(const auto& f:cockpit_faces)cockpit.add(f.bounds);
        if(cockpit_layout>=0) {
            // The distance from the eye, not the extent along each axis, so
            // the reach holds however the craft turns; one unit covers rounding.
            double far=0;
            for(const auto& f:cockpit_faces)for(const auto& q:f.rel)far=std::max(far,std::sqrt(q.x*q.x+q.y*q.y+q.z*q.z));
            if(cockpit_layout!=reach_layout || cockpit_scale!=reach_scale){reach_layout=cockpit_layout;reach_scale=cockpit_scale;reach=far+1;}
            else reach=std::max(reach,far+1);
        }
        auto apart_xz=[](const Bounds& a,const Bounds& b){return a.hi.x<b.lo.x||b.hi.x<a.lo.x||a.hi.z<b.lo.z||b.hi.z<a.lo.z;};
        auto relative=[&](Vec3 p){return Vec3{p.x-eye.x,p.y-eye.y,p.z-eye.z};};
        auto to_eye=[&](Vec3 p){const auto e=linear(view,p);return Vec3{e.x*cockpit_scale,e.y*cockpit_scale,e.z*cockpit_scale};};
        // Each caster's pieces: the parts of cockpit faces inside its column,
        // below its ceiling and not under a world surface that catches it first.
        // uv: texture coordinates on a lit face, from the piece's position on it.
        struct Piece {std::size_t face;Polygon eye;std::vector<std::array<double,2>> uv;};
        auto texcoords=[&](const CockpitFace& f,const Polygon& piece) {
            auto sub=[](Vec3 a,Vec3 b){return Vec3{a.x-b.x,a.y-b.y,a.z-b.z};};
            auto cross=[](Vec3 a,Vec3 b){return Vec3{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
            auto dot=[](Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;};
            const Vec3 ab=sub(f.eye[1],f.eye[0]),ac=sub(f.eye[2],f.eye[0]),n=cross(ab,ac);const double nn=dot(n,n);
            std::vector<std::array<double,2>> uv;uv.reserve(piece.size());
            for(const auto& p:piece) {
                const Vec3 ap=sub(p,f.eye[0]);
                const double b=nn>0?dot(cross(ap,ac),n)/nn:0,c=nn>0?dot(cross(ab,ap),n)/nn:0,a=1-b-c;
                uv.push_back({a*f.uv[0][0]+b*f.uv[1][0]+c*f.uv[2][0],a*f.uv[0][1]+b*f.uv[1][1]+c*f.uv[2][1]});
            }
            return uv;
        };
        struct Shade {double alpha;std::vector<Piece> pieces;};
        std::vector<Shade> shades;
        std::vector<Column> columns;std::vector<Surface> blockers;
        std::vector<Polygon> fragments,next;Polygon piece,clipped; // reused: no allocation per clip
        for(const auto& [owner,c]:casters) {
            if(c.category==2)continue; // the player's own craft holds the cockpit
            const double ceiling=ceiling_of(c)-eye.y;
            Bounds near;near.add(relative(c.bounds.lo));near.add(relative(c.bounds.hi));
            if(apart_xz(near,cockpit) || cockpit.lo.y>=ceiling)continue;
            const double alpha=alpha_of(c);if(alpha<=0)continue;
            columns.clear();
            for(auto index:c.parts) {
                const auto& p=parts[index];
                for(unsigned j=p.first;j+3<=p.first+p.count;j+=3) {
                    Column column;
                    if(!column.build({relative(world_vertex(p,j)),relative(world_vertex(p,j+1)),relative(world_vertex(p,j+2))}))continue;
                    if(column.x1<cockpit.lo.x || column.x0>cockpit.hi.x || column.z1<cockpit.lo.z || column.z0>cockpit.hi.z)continue;
                    columns.push_back(column);
                }
            }
            if(columns.empty())continue;
            // World surfaces between the cockpit and the ceiling: a bridge or
            // another craft catches the shadow first, as it does in the world.
            blockers.clear();
            Bounds reach;
            reach.lo={std::max(cockpit.lo.x,near.lo.x)+eye.x,cockpit.lo.y+eye.y,std::max(cockpit.lo.z,near.lo.z)+eye.z};
            reach.hi={std::min(cockpit.hi.x,near.hi.x)+eye.x,ceiling+eye.y,std::min(cockpit.hi.z,near.hi.z)+eye.z};
            for(const auto& p:parts) {
                if(!p.receiver || p.owner==owner || !p.bounds.overlaps(reach))continue;
                Bounds unused;const auto indices=select(p,reach,unused);
                for(std::size_t k=0;k+2<indices.size();k+=3) {
                    const unsigned i=indices[k];
                    Surface s({relative(world_vertex(p,i)),relative(world_vertex(p,i+1)),relative(world_vertex(p,i+2))},ceiling);
                    if(s.y1>cockpit.lo.y)blockers.push_back(s);
                }
            }
            Shade shade{alpha,{}};
            for(std::size_t fi=0;fi<cockpit_faces.size();++fi) {
                const auto& f=cockpit_faces[fi];
                if(apart_xz(f.bounds,near) || f.bounds.lo.y>=ceiling)continue;
                Polygon face(f.rel.begin(),f.rel.end());
                if(f.bounds.hi.y>ceiling)face=clip(face,{0,-1,0,ceiling});
                if(!has_area3(face))continue;
                fragments.clear();fragments.push_back(std::move(face));
                for(const auto& b:blockers) {
                    if(fragments.empty())break;
                    if(b.y1<=f.bounds.lo.y+1 || b.x1<=f.bounds.lo.x || b.x0>=f.bounds.hi.x || b.z1<=f.bounds.lo.z || b.z0>=f.bounds.hi.z)continue;
                    next.clear();for(const auto& g:fragments)subtract3(g,b.blocker,next);fragments.swap(next);
                }
                for(const auto& g:fragments) {
                    Bounds gb;for(const auto& v:g)gb.add(v);
                    for(const auto& column:columns) {
                        if(column.x1<=gb.lo.x || column.x0>=gb.hi.x || column.z1<=gb.lo.z || column.z0>=gb.hi.z)continue;
                        // Test the fragment against each side once. Wholly
                        // outside one side, it has nothing in this column.
                        // Inside all three, clipping would return it
                        // unchanged. Every piece is kept, so the pictures
                        // match clipping each one (docs/SHADOWS.md).
                        bool outside=false,inside=true;
                        for(const auto& side:column.sides) {
                            bool any=false,all=true;
                            for(const auto& v:g){const bool in=side.at(v)>=0;any|=in;all&=in;}
                            if(!any){outside=true;break;}
                            inside&=all;
                        }
                        if(outside)continue;
                        if(inside){piece=g;}
                        else {
                            piece=g;
                            for(const auto& side:column.sides){clip(piece,side,clipped);piece.swap(clipped);if(piece.size()<3)break;}
                            if(piece.size()<3 || !has_area3(piece))continue;
                        }
                        for(auto& v:piece)v=to_eye(v);
                        auto uv=f.lit?texcoords(f,piece):std::vector<std::array<double,2>>{};
                        shade.pieces.push_back({fi,piece,std::move(uv)});
                    }
                }
            }
            if(!shade.pieces.empty())shades.push_back(std::move(shade));
        }
        if(shades.empty())return;
        while(glGetError()!=GL_NO_ERROR){}
        State state(*this);GLint stencil=0;glGetIntegerv(GL_STENCIL_BITS,&stencil);
        if(stencil<2)throw std::runtime_error("scene stencil unavailable");
        const GLuint coverage=stencil>=8?0x80:2;
        glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();glActiveTexture(GL_TEXTURE0);glClientActiveTexture(GL_TEXTURE0);glDisable(GL_TEXTURE_2D);glDisable(GL_FOG);glDisable(GL_ALPHA_TEST);
        glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);glAlphaFunc(GL_LESS,.5f);
        struct TextureMatrix{~TextureMatrix(){GLint mode;glGetIntegerv(GL_MATRIX_MODE,&mode);glMatrixMode(GL_TEXTURE);glPopMatrix();glMatrixMode(mode);}} texture_matrix;
        glDisable(GL_LIGHTING);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthMask(GL_FALSE);glEnable(GL_STENCIL_TEST);glEnableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        if(buffer_context){BindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);BindBuffer(GL_ARRAY_BUFFER,0);}
        if(shader_context)UseProgram(0);
        // As in finish(): darken the colour only, never the bloom emission mask.
        GLint buffers_count=1;if(fbo_context)glGetIntegerv(GL_MAX_DRAW_BUFFERS,&buffers_count);
        std::vector<GLenum> draw_buffers(std::min(8,buffers_count));for(unsigned i=0;i<draw_buffers.size();++i){GLint b;glGetIntegerv(fbo_context?GL_DRAW_BUFFER0+i:GL_DRAW_BUFFER,&b);draw_buffers[i]=b;}
        while(draw_buffers.size()>1 && draw_buffers.back()==GL_NONE)draw_buffers.pop_back();
        struct RestoreBuffers{Impl& s;const std::vector<GLenum>& buffers;GLuint fbo;~RestoreBuffers(){
            if(s.fbo_context)s.BindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);
            if(fbo)s.DrawBuffers(buffers.size(),buffers.data());else glDrawBuffer(buffers[0]);
        }} restore{*this,draw_buffers,GLuint(state.draw)};
        const GLenum colour=state.draw?GL_COLOR_ATTACHMENT0:GL_BACK_LEFT;if(state.draw)DrawBuffers(1,&colour);
        std::vector<double> vertices;
        auto add=[&](const Vec3* v,std::size_t n){for(std::size_t i=1;i+1<n;++i)for(auto p:{v[0],v[i],v[i+1]})vertices.insert(vertices.end(),{p.x,p.y,p.z});};
        auto flush=[&]{if(vertices.empty())return;glVertexPointer(3,GL_DOUBLE,0,vertices.data());glDrawArrays(GL_TRIANGLES,0,GLsizei(vertices.size()/3));vertices.clear();++stats.draws;++stats.cockpit_draws;};
        auto mark=[&](GLuint value){flush();glStencilFunc(GL_ALWAYS,value,coverage);};
        // Pieces on lit faces mark only their unlit texels: each lit mask's
        // pieces draw in one batch with the alpha test.
        struct LitBatch {std::vector<double> xyz,uv;};
        std::map<GLuint,LitBatch> lit;
        auto add_lit=[&](const Piece& p) {
            auto& b=lit[cockpit_faces[p.face].lit];
            for(std::size_t i=1;i+1<p.eye.size();++i)for(std::size_t k:{std::size_t(0),i,i+1}) {
                b.xyz.insert(b.xyz.end(),{p.eye[k].x,p.eye[k].y,p.eye[k].z});b.uv.insert(b.uv.end(),{p.uv[k][0],p.uv[k][1]});
            }
        };
        auto flush_lit=[&] {
            if(lit.empty())return;
            glEnable(GL_TEXTURE_2D);glEnable(GL_ALPHA_TEST);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            for(const auto& [mask,b]:lit) {
                glBindTexture(GL_TEXTURE_2D,mask);glVertexPointer(3,GL_DOUBLE,0,b.xyz.data());glTexCoordPointer(2,GL_DOUBLE,0,b.uv.data());
                glDrawArrays(GL_TRIANGLES,0,GLsizei(b.xyz.size()/3));++stats.draws;++stats.cockpit_draws;
            }
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);glDisable(GL_ALPHA_TEST);glDisable(GL_TEXTURE_2D);lit.clear();
        };
        // Screen outlines in window pixels, for ordering the painted faces. A
        // vertex at or behind the eye makes an outline that overlaps
        // everything. Faces and pieces are convex: two outlines are apart
        // only when an edge of either leaves a gap of a sixteenth of a pixel,
        // wider than the rasterizer's sub-pixel snapping, so no pixel centre
        // can fall in both. Touching outlines count as overlapping.
        constexpr double gap=1./16;
        struct Outline {
            std::vector<std::array<double,2>> v;double x0=1e30,y0=1e30,x1=-1e30,y1=-1e30;bool all=false;
            bool overlaps(const Outline& o) const {
                if(all || o.all)return true;
                if(x1+gap<=o.x0 || o.x1+gap<=x0 || y1+gap<=o.y0 || o.y1+gap<=y0)return false;
                auto separated=[](const Outline& a,const Outline& b) {
                    for(std::size_t i=0;i<a.v.size();++i) {
                        const auto& p=a.v[i];const auto& q=a.v[(i+1)%a.v.size()];
                        const double nx=q[1]-p[1],ny=p[0]-q[0];
                        double lo=1e300,hi=-1e300,olo=1e300,ohi=-1e300;
                        for(const auto& w:a.v){const double d=nx*w[0]+ny*w[1];lo=std::min(lo,d);hi=std::max(hi,d);}
                        for(const auto& w:b.v){const double d=nx*w[0]+ny*w[1];olo=std::min(olo,d);ohi=std::max(ohi,d);}
                        const double slack=gap*std::sqrt(nx*nx+ny*ny);
                        if(hi+slack<=olo || ohi+slack<=lo)return true;
                    }
                    return false;
                };
                return !separated(*this,o) && !separated(o,*this);
            }
        };
        Matrix projection;glGetDoublev(GL_PROJECTION_MATRIX,projection.data());
        GLint port[4];glGetIntegerv(GL_VIEWPORT,port);
        auto outline=[&](const Vec3* v,std::size_t n) {
            Outline r;r.v.reserve(n);
            for(std::size_t i=0;i<n;++i) {
                const auto c=transform(projection,v[i]);
                const double w=projection[3]*v[i].x+projection[7]*v[i].y+projection[11]*v[i].z+projection[15];
                if(w<=1e-8){r.all=true;return r;}
                const double x=(c.x/w+1)*port[2]/2,y=(c.y/w+1)*port[3]/2;r.v.push_back({x,y});
                r.x0=std::min(r.x0,x);r.x1=std::max(r.x1,x);r.y0=std::min(r.y0,y);r.y1=std::max(r.y1,y);
            }
            return r;
        };
        for(const auto& shade:shades) {
            glStencilMask(coverage);glClearStencil(0);glClear(GL_STENCIL_BUFFER_BIT);
            glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glDisable(GL_BLEND);
            glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);
            // The completed hull and backdrop were drawn without depth, in
            // order, and the depth was cleared after them. Replay them in
            // order at depth 1.0, so any depth-tested face covers them: each
            // face clears the marks it covers, then marks its own pieces.
            std::size_t first_painted=cockpit_faces.size();
            for(const auto& piece:shade.pieces)if(cockpit_faces[piece.face].painter)first_painted=std::min(first_painted,piece.face);
            if(first_painted<cockpit_faces.size()) {
                // Faces are batched into runs: a face whose outline overlaps,
                // on screen, a shadow piece already in the run starts a new
                // run, so every run's result equals drawing its faces one by
                // one. Faces that only share an edge stay in one run.
                glDepthRange(1,1);
                std::vector<double> marks;std::vector<Outline> marked;
                auto run=[&]{glStencilFunc(GL_ALWAYS,0,coverage);flush();vertices.swap(marks);
                    glStencilFunc(GL_ALWAYS,coverage,coverage);flush();flush_lit();marked.clear();};
                std::size_t at=0;
                for(std::size_t fi=first_painted;fi<cockpit_faces.size();++fi) {
                    const auto& f=cockpit_faces[fi];if(!f.painter)continue;
                    const Outline area=outline(f.eye.data(),3);
                    if(std::any_of(marked.begin(),marked.end(),[&](const Outline& o){return o.overlaps(area);}))run();
                    add(f.eye.data(),3);
                    while(at<shade.pieces.size() && shade.pieces[at].face<fi)++at;
                    if(at<shade.pieces.size() && shade.pieces[at].face==fi) {
                        vertices.swap(marks);
                        for(;at<shade.pieces.size() && shade.pieces[at].face==fi;++at) {
                            const auto& piece=shade.pieces[at];
                            if(f.lit)add_lit(piece);else add(piece.eye.data(),piece.eye.size());
                            marked.push_back(outline(piece.eye.data(),piece.eye.size()));
                        }
                        vertices.swap(marks);
                    }
                }
                run();glDepthRange(0,1);
            }
            // Depth-tested faces: each piece lies on its own face, so only the
            // nearest face's pieces pass, as in the world's CPU projector.
            glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1,-1);mark(coverage);
            for(const auto& piece:shade.pieces) {
                const auto& f=cockpit_faces[piece.face];if(f.painter)continue;
                if(f.lit)add_lit(piece);else add(piece.eye.data(),piece.eye.size());
            }
            flush();flush_lit();glDisable(GL_POLYGON_OFFSET_FILL);
            // Darken every marked pixel once, as the world's composite does.
            glDisable(GL_DEPTH_TEST);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
            glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            glStencilMask(coverage);glStencilFunc(GL_EQUAL,coverage,coverage);glStencilOp(GL_KEEP,GL_KEEP,GL_ZERO);
            glColor4f(0,0,0,float(shade.alpha));
            glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glMatrixMode(GL_MODELVIEW);
            const Vec3 quad[]{{-1,-1,0},{1,-1,0},{1,1,0},{-1,1,0}};add(quad,4);flush();
            glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
            ++stats.cockpit;
        }
        if(const auto error=glGetError();error!=GL_NO_ERROR)throw std::runtime_error("OpenGL cockpit shadow error "+std::to_string(error));
    }
};

StencilShadows::StencilShadows(const display::Settings& c):impl_(std::make_unique<Impl>(c)){}
StencilShadows::~StencilShadows()=default;
bool StencilShadows::available()const{return impl_->available;}
const std::string& StencilShadows::diagnostic()const{return impl_->note;}
bool StencilShadows::on()const{return impl_->available&&impl_->enabled;}
bool StencilShadows::toggle(){
    if(impl_->deferred){
        auto settings=impl_->config;settings.shadows=5;impl_=std::make_unique<Impl>(settings);
    }else impl_->enabled=!impl_->enabled;
    return on();
}
bool StencilShadows::begin(Vec3 eye,int distance){
    auto& s=*impl_;s.parts.clear();s.poses.clear();s.casters.clear();s.stats={};s.collecting=s.finished=false;
    if(!on()||!s.config.shadow_distance||!s.config.shadow_opacity)return false;
    s.eye=eye;s.range=int(std::int64_t(distance)*s.config.shadow_distance/100);
    glGetDoublev(GL_MODELVIEW_MATRIX,s.view.data());glGetDoublev(GL_PROJECTION_MATRIX,s.projection.data());
    glGetIntegerv(GL_VIEWPORT,s.viewport);s.view_inverse=inverse(s.view);s.view_projection=multiply(s.projection,s.view);s.collecting=true;return true;
}
StencilShadows::Pose StencilShadows::pose() const{return impl_->pose();}
void StencilShadows::capture(const WorldMesh& m,unsigned first,unsigned count,std::uint64_t owner,int category,Vec3 origin,bool receiver,const Pose* pose){impl_->capture(m,first,count,owner,category,origin,receiver,pose);}
void StencilShadows::finish(){try{impl_->finish();}catch(const std::exception& e){impl_->collecting=false;impl_->available=false;impl_->note=e.what();std::fprintf(stderr,"[shadows] %s; disabled for this session\n",e.what());}}
bool StencilShadows::cockpit_begin(double scale,int layout){return impl_->cockpit_begin(scale,layout);}
void StencilShadows::cockpit_capture(const WorldMesh& m,unsigned first,unsigned count,bool painter,unsigned lit){impl_->cockpit_capture(m,first,count,painter,lit);}
void StencilShadows::cockpit_finish(){try{impl_->cockpit_finish();}catch(const std::exception& e){impl_->cockpit_active=false;impl_->cockpit_failed=true;std::fprintf(stderr,"[shadows] cockpit shadows: %s; cockpit shadows disabled for this session, world shadows unchanged\n",e.what());}}
const StencilShadows::Stats& StencilShadows::stats()const{return impl_->stats;}
StencilShadows::Stats StencilShadows::take_stats(){const auto taken=impl_->stats;impl_->stats={};return taken;}
}
