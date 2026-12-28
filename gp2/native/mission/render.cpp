#include "render.hpp"
#include "../../../shared/menu_target.h"
#include "crt/monitor.hpp"
#include "fps_counter.hpp"
#include "player_view.hpp"
#include "hierarchy.hpp"
#include "urban_sky.hpp"
#include "gate_field.hpp"
#include "model_lighting.hpp"
#include "impact_effects.hpp"
#include "projectile_visual.hpp"
#include "bloom_catalog.hpp"
#include "frame_parts.hpp"
#include "surface.hpp"
#include "surface_lamps.hpp"
#ifndef GL_TIME_ELAPSED
#define GL_TIME_ELAPSED 0x88BF
#endif
#ifndef GL_QUERY_RESULT
#define GL_QUERY_RESULT 0x8866
#endif
#ifndef GL_QUERY_RESULT_AVAILABLE
#define GL_QUERY_RESULT_AVAILABLE 0x8867
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <tuple>

namespace woj::mission {
namespace {
Vec3 point(const steering::Vector& v) {return {double(v[0]),double(v[1]),double(v[2])};}
constexpr double radians_to_degrees = 57.29577951308232;
// A whole number of triangles, with every index representable in 16 bits.
constexpr unsigned legacy_index_vertices = 65535;
void camera(Vec3 eye, double yaw, double pitch, double roll) {
    const double cy=std::cos(yaw), sy=std::sin(yaw), cp=std::cos(pitch), sp=std::sin(pitch);
    const double cr=std::cos(roll), sr=std::sin(roll);
    const double m[] = {
        cy*cr+sy*sp*sr, cy*sr-sy*sp*cr, -sy*cp, 0,
        -cp*sr,         cp*cr,          -sp,    0,
        -sy*cr+cy*sp*sr,-sy*sr-cy*sp*cr,-cy*cp, 0,
        0,0,0,1
    };
    glLoadMatrixd(m);
    glTranslated(-eye.x,-eye.y,-eye.z);
}
void view_camera(Vec3 eye,double yaw,double pitch,double roll,const steering::Matrix* basis) {
    if(!basis) {camera(eye,yaw,pitch,roll);return;}
    double m[16]{};
    for(int i=0;i<3;++i) {
        m[i*4]=(*basis)[i]/16384.;
        m[i*4+1]=(*basis)[3+i]/16384.;
        m[i*4+2]=-(*basis)[6+i]/16384.;
    }
    m[15]=1;
    glLoadMatrixd(m);
    glTranslated(-eye.x,-eye.y,-eye.z);
}
void space_projection(double extend=1,double fov=1,double far=orbital_far) {
    // GP3DSP's visible primitives use (256,128), H=425 and the PAL Y scaling.
    // The original 512x252 capture starts nine columns left and one row below GPU (0,0).
    constexpr double h = 425., v = h*2968/4096, near = 32.;
    if(extend==1 && fov==1) {glFrustum(-265*near/h, 247*near/h, -125*near/v, 127*near/v, near, far);return;}
    // Hor+: keep the projection centre and vertical extent; widen the sides.
    // A wider [Camera] FOVDegrees scales the whole frame about the optical axis.
    const double centre=-9*near/h*fov, half=256*near/h*extend*fov;
    glFrustum(centre-half, centre+half, -125*near/v*fov, 127*near/v*fov, near, far);
}
void urban_projection(double extend,double fov,double far_plane,double near_plane) {
    constexpr double projection=250;
    glFrustum(-160*near_plane/projection*extend*fov,160*near_plane/projection*extend*fov,
              -124*near_plane/projection*fov,128*near_plane/projection*fov,near_plane,far_plane);
}
} // namespace
Renderer::Renderer(SDL_Window* window,const WorldData& world,const std::filesystem::path& hudpath,int gamma,bool hd_hud_fonts,
                   bool frontend_only,const std::function<void()>& service)
    : world_(world),gamma_(hudpath.parent_path()/"gamma.bin",gamma),window_(window),
      hud_emblems_(hudpath.parent_path()) {
    if(!frontend_only)space_math_ = load_steering_tables(hudpath.parent_path()/"steering.bin");
    auto upload = [&](int id,int w,int h,const unsigned char* data, bool repeat) {
        GLuint tex;
        glGenTextures(1,&tex);
        scene_gl::bind_texture(GL_TEXTURE_2D,tex);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);
        const auto corrected=gamma_.image(id,w,h,data);
        const auto* display_data=corrected.empty()?data:corrected.data();
        hud_emblems_.load(id,w,h,data,display_data);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,display_data);
        textures_[id]={tex,w,h};
        if(service)service();
    };
    const unsigned char white[]={255,255,255,255};
    upload(-1,1,1,white,false);
    {
        constexpr int size=GP_MENU_TARGET_SIZE;
        std::vector<uint8_t> pixels(size*size*4);
        gp_menu_target_pixels(pixels.data());
        GLuint target;
        glGenTextures(1,&target);
        scene_gl::bind_texture(GL_TEXTURE_2D,target);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        auto generate=query_caps().framebuffers?reinterpret_cast<PFNGLGENERATEMIPMAPPROC>(SDL_GL_GetProcAddress("glGenerateMipmap")):nullptr;
        if(!generate)glTexParameteri(GL_TEXTURE_2D,GL_GENERATE_MIPMAP,GL_TRUE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        if(generate)generate(GL_TEXTURE_2D);
        textures_[-2]={target,size,size};
    }
    for (const auto& [id,tex] : world.textures)
        upload(id,tex.width,tex.height,tex.rgba.data(),true);
    if(!frontend_only) {
        std::ifstream in(hudpath,std::ios::binary);
        if (!in) throw std::runtime_error("Could not open HUD textures");
        while (in.peek()!=EOF) {
            unsigned char fields[8];
            if (!in.read(reinterpret_cast<char*>(fields),8)) throw std::runtime_error("Short HUD record");
            int id = fields[0]+256*fields[1]+65536*fields[2];
            int w=fields[4]+256*fields[5],h=fields[6]+256*fields[7];
            if (w<=0 || h<=0 || w>512 || h>512) throw std::runtime_error("Invalid HUD texture");
            std::vector<unsigned char> data(4*w*h);
            if (!in.read(reinterpret_cast<char*>(data.data()),data.size())) throw std::runtime_error("Short HUD image");
            // A HUD material may also be used by a 3D model. It has the same disc image.
            if (!textures_.count(id)) upload(id,w,h,data.data(),false);
        }
    }
    load_frontend(hudpath.parent_path()/"frontend.bin");
    load_fonts(hudpath.parent_path()/"fonts.bin",hd_hud_fonts);
    gen_buffers_=reinterpret_cast<PFNGLGENBUFFERSPROC>(SDL_GL_GetProcAddress("glGenBuffers"));
    buffer_data_=reinterpret_cast<PFNGLBUFFERDATAPROC>(SDL_GL_GetProcAddress("glBufferData"));
    buffer_sub_data_=reinterpret_cast<PFNGLBUFFERSUBDATAPROC>(SDL_GL_GetProcAddress("glBufferSubData"));
    bind_buffer_=reinterpret_cast<PFNGLBINDBUFFERPROC>(SDL_GL_GetProcAddress("glBindBuffer"));
    blend_equation_=reinterpret_cast<PFNGLBLENDEQUATIONPROC>(SDL_GL_GetProcAddress("glBlendEquation"));
    blend_colour_=reinterpret_cast<PFNGLBLENDCOLORPROC>(SDL_GL_GetProcAddress("glBlendColor"));
    delete_buffers_=reinterpret_cast<PFNGLDELETEBUFFERSPROC>(SDL_GL_GetProcAddress("glDeleteBuffers"));
    if (!blend_equation_ || !blend_colour_)
        throw std::runtime_error("The native renderer needs OpenGL 1.4 blend equations");
    const auto caps=query_caps();
    const bool buffers=(caps.major>1 || (caps.major==1 && caps.minor>=5)) &&
                       gen_buffers_ && buffer_data_ && bind_buffer_ && delete_buffers_;
    // OpenGL 1.4 drivers can draw the retained client arrays without a second
    // copy in video memory. Function addresses alone do not establish support.
    // Transparency and triangle order are fixed for the lifetime of this world.
    // Retain spans only for mixed city meshes. Destruction still cuts them at draw time.
    if(city_path_.invalid)std::cerr<<"[graphics] WOJ_CITY_PATH accepts stock, visible64, visible32, visible16 or visible8; using visible8\n";
    std::cerr<<"[graphics] City path: "<<city_path_.name<<" ("<<city_path_.leaf_triangles<<"-triangle groups"
             <<(city_path_.leaf_triangles<CityVisibility::parent_triangles?" inside 64-triangle parents":"")
             <<(city_path_.visible_lighting?", lighting refreshed for groups in view":", every lighting group refreshed")
             <<(city_path_.requested && !city_path_.invalid?", WOJ_CITY_PATH":", default")<<")\n";
    // WOJ_EFFECTS_TRACE also logs where each cannon hit's spike stands.
    if(const char* trace=std::getenv("WOJ_EFFECTS_TRACE"))anchor_trace_=*trace && *trace!='0';
    // Models outside the view volume are neither lit nor drawn, and the city is
    // view-culled during shadow collection too (docs/VIEW-CULLING.md).
    // WOJ_VIEW_CULLING=off restores the drawing of every model, for comparison.
    if(const char* choice=std::getenv("WOJ_VIEW_CULLING"); choice && *choice) {
        const std::string value=choice;
        if(value=="off" || value=="0")view_culling_=false;
        else if(value!="on" && value!="1")std::cerr<<"[graphics] WOJ_VIEW_CULLING accepts on or off; using on\n";
    }
    std::cerr<<"[graphics] View culling: "<<(view_culling_?"models and shadowed city":"off (WOJ_VIEW_CULLING)")<<"\n";
    if(!world.models.empty() && std::all_of(world.models.begin(),world.models.end(),[](const auto& m){return !m.second.shape_flags;}))
        std::cerr<<"[graphics] Camera-facing effects wound away from the camera stay hidden: this mission cache has no model-shapes.bin; launch with ./play to reimport it\n";
    for(const auto& region:world.regions){
        city_visibility_.try_emplace(&region.geometry,region.geometry,city_path_.leaf_triangles);
        // The dome's walls and lid (one unlit additive mesh) take the same
        // conservative view test; see docs/FRAME-PARTS.md#dome-mesh.
        city_visibility_.try_emplace(&region.force_field,region.force_field,city_path_.leaf_triangles);
        const auto& flags=region.geometry.face_flags;
        auto& runs=region_faces_[&region.geometry];
        if(std::none_of(flags.begin(),flags.end(),[](auto value){return value&0x100;}))continue;
        for(unsigned first=0;first<flags.size();){
            const bool blend=flags[first]&0x100;
            unsigned end=first+1;
            while(end<flags.size() && bool(flags[end]&0x100)==blend)++end;
            runs.push_back({3*first,3*end,blend});first=end;
        }
    }
    if(buffers)for (const auto& region : world.regions) {
        GLuint buffer;
        gen_buffers_(1,&buffer);
        if(service)service();
        region_buffers_.emplace(&region.geometry,buffer);
        bind_buffer_(GL_ARRAY_BUFFER,buffer);
        buffer_data_(GL_ARRAY_BUFFER,region.geometry.vertices.size()*sizeof(WorldVertex),
                    region.geometry.vertices.data(),GL_STATIC_DRAW);
    }
    if(buffers)bind_buffer_(GL_ARRAY_BUFFER,0);
    std::string submission_reason;
    if(!buffers && !world.regions.empty()) {
        // Without vertex buffers (OpenGL 1.4), the city spans can be drawn as
        // ordinary arrays or as bounded indexed client arrays of the same
        // vertices in the same order. WOJ_LEGACY_SUBMISSION=arrays|indexed
        // overrides the default for a matched comparison or to work around a
        // driver fault; auto or unset keeps it (docs/LEGACY-HARDWARE.md).
        // Indexed is the default on every driver: faster on NVIDIA (28 November
        // 2026), equal on llvmpipe and with identical images (5 December 2026,
        // docs/THINKPAD-FLIGHT-PERFORMANCE.md#usb-v5). GP1 uses the same default
        // (gp1/src/render/legacy_render.inc).
        bool indexed=true;
        submission_reason="default";
        if(const char* choice=std::getenv("WOJ_LEGACY_SUBMISSION"); choice && *choice && std::string(choice)!="auto") {
            if(std::string(choice)=="indexed") {indexed=true;submission_reason="WOJ_LEGACY_SUBMISSION";}
            else if(std::string(choice)=="arrays") {indexed=false;submission_reason="WOJ_LEGACY_SUBMISSION";}
            else std::cerr<<"[graphics] WOJ_LEGACY_SUBMISSION accepts auto, arrays or indexed; using the default\n";
        }
        if(indexed)draw_range_=reinterpret_cast<PFNGLDRAWRANGEELEMENTSPROC>(SDL_GL_GetProcAddress("glDrawRangeElements"));
        if(indexed && !draw_range_)submission_reason="glDrawRangeElements unavailable";
        if(draw_range_) {
            // Core since GL 1.2. Keep the original draw path if the loader
            // cannot provide it; neither VBOs nor optional extensions are needed.
            legacy_indices_.resize(legacy_index_vertices);
            for(std::size_t i=0;i<legacy_indices_.size();++i)legacy_indices_[i]=GLushort(i);
        }
    }
    std::cerr<<"[graphics] Geometry storage: "<<(buffers?"vertex buffers":"client arrays (OpenGL 1.4)")<<'\n';
    std::cerr<<"[graphics] City submission: "<<(buffers?"vertex buffers":legacy_indices_.empty()?"ordinary client arrays":"bounded indexed client arrays (16-bit)");
    if(!submission_reason.empty())std::cerr<<" ("<<submission_reason<<")";
    std::cerr<<'\n';
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glAlphaFunc(GL_GREATER,0.2f);
}
Renderer::~Renderer() {
    if(lamp_trace_.on)print_lamp_trace();   // a replay with captures presents few frames
    release_emission();
    surface_other_.reset();
    scene_shader_.reset();
    remaster_.fire_textures(true);remaster_.wave_texture(true);
    if(world_timer_.on) {
        if(world_timer_.open)world_timer_.EndQuery(GL_TIME_ELAPSED);
        world_timer_.DeleteQueries(WorldTimer::queries,world_timer_.query);
    }
    release_scene_textures();
    target_.reset();
    for(auto& [mesh,lit]:lit_city_)if(lit.colour_buffer)delete_buffers_(1,&lit.colour_buffer);
    for(auto& [mesh,lit]:lit_lamps_)if(lit.colour_buffer)delete_buffers_(1,&lit.colour_buffer);
    for (auto& buffer:region_buffers_) delete_buffers_(1,&buffer.second);
    for (const auto& item : textures_) glDeleteTextures(1,&item.second.name);
    for (const auto& item : alternate_menu_fonts_) glDeleteTextures(1,&item.second.name);
    for (const auto& item : preview_textures_) glDeleteTextures(1,&item.second.name);
}

void Renderer::set_shadows(const display::Settings& settings) {
    shadows_=std::make_unique<StencilShadows>(settings);
    std::cerr<<"[shadows] "<<shadows_->diagnostic()<<'\n';
}

void Renderer::release_scene_textures() {
    for(const auto& [id,copy]:scene_textures_)
        if(const auto own=textures_.find(id);own==textures_.end() || own->second.name!=copy.name)glDeleteTextures(1,&copy.name);
    scene_textures_.clear();
}
void Renderer::release_emission() {
    if(scene_shader_)scene_shader_->clear_emission();
    if(surface_other_)surface_other_->clear_emission();
    if(!emission_masks_.empty())glDeleteTextures(GLsizei(emission_masks_.size()),emission_masks_.data());
    emission_masks_.clear();
    bloom_catalogue_={};
    for(const auto& [id,name]:cockpit_lit_)glDeleteTextures(1,&name);
    cockpit_lit_.clear();
}
void Renderer::register_cockpit_lit(const Sampling& sampling) {
    auto generate=query_caps().framebuffers?reinterpret_cast<PFNGLGENERATEMIPMAPPROC>(SDL_GL_GetProcAddress("glGenerateMipmap")):nullptr;
    for(const auto& [id,tex]:world_.textures) {
        const auto* row=bloom::find(id);
        if(!row || row->kind!=bloom::Kind::cockpit)continue;
        bloom::Emission e;
        if(bloom::emission_for(id,int(tex.width),int(tex.height),tex.rgba.data(),e)!=bloom::Match::matched)continue;
        if(e.mask.empty())e.mask.assign(std::size_t(tex.width)*tex.height,255);
        GLuint name=0;glGenTextures(1,&name);scene_gl::bind_texture(GL_TEXTURE_2D,name);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,sampling.min_filter);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,sampling.mag_filter);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        if(sampling.mipmaps && !generate)glTexParameteri(GL_TEXTURE_2D,GL_GENERATE_MIPMAP,GL_TRUE);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,GL_ALPHA8,int(tex.width),int(tex.height),0,GL_ALPHA,GL_UNSIGNED_BYTE,e.mask.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);
        if(sampling.mipmaps && generate)generate(GL_TEXTURE_2D);
        cockpit_lit_[id]=name;
    }
    scene_gl::bind_texture(GL_TEXTURE_2D,0);
}
// Gains and texel masks for the catalogued world textures (bloom_catalog.hpp),
// registered for both the nearest and the filtered copy of each. Masks are
// sampled like the scene textures, so a minified window keeps its share of light.
void Renderer::register_emission(const Sampling& sampling) {
    auto generate=query_caps().framebuffers?reinterpret_cast<PFNGLGENERATEMIPMAPPROC>(SDL_GL_GetProcAddress("glGenerateMipmap")):nullptr;
    for(const auto& [id,tex]:world_.textures) {
        bloom::Emission e;
        const auto match=bloom::emission_for(id,int(tex.width),int(tex.height),tex.rgba.data(),e);
        if(match==bloom::Match::different_image)++bloom_catalogue_.different;
        if(match!=bloom::Match::matched)continue;
        ++bloom_catalogue_.matched;
        GLuint mask=0;
        if(!e.mask.empty()) {
            ++bloom_catalogue_.masked;
            glGenTextures(1,&mask);glBindTexture(GL_TEXTURE_2D,mask);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,sampling.min_filter);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,sampling.mag_filter);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
            if(sampling.mipmaps && !generate)glTexParameteri(GL_TEXTURE_2D,GL_GENERATE_MIPMAP,GL_TRUE);
            glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            glTexImage2D(GL_TEXTURE_2D,0,GL_R8,int(tex.width),int(tex.height),0,GL_RED,GL_UNSIGNED_BYTE,e.mask.data());
            glPixelStorei(GL_UNPACK_ALIGNMENT,4);
            if(sampling.mipmaps && generate)generate(GL_TEXTURE_2D);
            emission_masks_.push_back(mask);
        }
        each_scene_shader([&](SceneShader& shader) {
            if(const auto own=textures_.find(id);own!=textures_.end())shader.emission(own->second.name,e.gain,mask);
            if(const auto copy=scene_textures_.find(id);copy!=scene_textures_.end())shader.emission(copy->second.name,e.gain,mask);
        });
    }
    glBindTexture(GL_TEXTURE_2D,0);
}
void Renderer::each_scene_shader(const std::function<void(SceneShader&)>& f) {
    if(scene_shader_)f(*scene_shader_);
    if(surface_other_)f(*surface_other_);
}
// Soft smoke edges (docs/SURFACE-SHADING.md#smoke): the distance over which
// this effect fades in front of the scene, or 0 when it is not smoke or the
// element is off. Half the sprite's half-size, at its size now; a trail's
// segment counts across, not along. The first smoke of a frame copies the depth.
// The frame's view for the smoke edges, and the screen rectangle of the smoke
// it will draw: only that much of the scene's depth is copied (22 December 2026).
void Renderer::smoke_begin(const Panel& p) const {
    smoke_depth_=0;smoke_area_={0,0,0,0};
    if(!(surface_elements_&SURFACE_SMOKE) || !surface_state_ || !scene_shader_ || !scene_shader_->features().surface || !target_) {smoke_depth_=-1;return;}
    bool any=false;
    for(const auto* effects:{&p.effects,&p.wide_effects})for(const auto& effect:*effects) {
        const unsigned since=pal_clock(p.elapsed_fields)-effect.start;
        if(effect.alpha || since<unsigned(effect.delay))continue;
        const unsigned age=since-unsigned(effect.delay);const int model=effect.frame(age);
        if(effect.orbit_actor>=0 ? age>unsigned(effect.duration) : age>=unsigned(effect.duration))continue;
        if(!surface::smoke_model(model))continue;
        const auto mesh=world_.models.find(model);if(mesh==world_.models.end())continue;
        if(!any) {
            any=true;
            glGetIntegerv(GL_VIEWPORT,smoke_viewport_);glGetDoublev(GL_PROJECTION_MATRIX,smoke_projection_);glGetDoublev(GL_MODELVIEW_MATRIX,smoke_view_);
        }
        const auto box=smoke_box(effect,mesh->second,age);auto& a=smoke_area_;
        if(box[0]>=box[2] || box[1]>=box[3])continue;
        if(a[0]>=a[2])a=box;
        else a={std::min(a[0],box[0]),std::min(a[1],box[1]),std::max(a[2],box[2]),std::max(a[3],box[3])};
    }
    if(!any)smoke_depth_=-1;
}
// Where one sprite can lie on the screen, in pixels (x0, y0, x1, y1), from the
// sphere around its shape; empty when it is out of view.
std::array<int,4> Renderer::smoke_box(const MeshEffect& effect,const WorldMesh& mesh,unsigned age) const {
    double reach=0;
    for(const auto& v:mesh.vertices)reach=std::max(reach,double(v.x)*v.x+double(v.y)*v.y+double(v.z)*v.z);
    reach=std::sqrt(reach)*std::max(std::fabs(effect.scale(age)/256.),std::fabs(effect.longitudinal_scale/256.));
    const auto& o=effect.origin;const auto* v=smoke_view_;const auto* q=smoke_projection_;
    double eye[3];for(int r=0;r<3;++r)eye[r]=v[r]*o.x+v[4+r]*o.y+v[8+r]*o.z+v[12+r];
    const int left=smoke_viewport_[0],bottom=smoke_viewport_[1],right=left+smoke_viewport_[2],top=bottom+smoke_viewport_[3];
    const double nearest=q[14]/(q[10]-1.),z0=-eye[2]-reach,z1=-eye[2]+reach;
    if(z1<=nearest)return {0,0,0,0};
    if(z0<=nearest)return {left,bottom,right,top};
    double low[2]={1e30,1e30},high[2]={-1e30,-1e30};
    for(int n=0;n<8;++n) {
        const double z=n&1?z1:z0,side=n&2?reach:-reach;
        const double at[2]={(q[0]*(eye[0]+side)-q[8]*z)/z,(q[5]*(eye[1]+side)-q[9]*z)/z};
        for(int k=0;k<2;++k){low[k]=std::min(low[k],at[k]);high[k]=std::max(high[k],at[k]);}
    }
    auto pixel=[](double ndc,int from,int size){return from+(std::clamp(ndc,-1.,1.)*.5+.5)*size;};
    return {std::max(left,int(std::floor(pixel(low[0],left,right-left)))-1),std::max(bottom,int(std::floor(pixel(low[1],bottom,top-bottom)))-1),
            std::min(right,int(std::ceil(pixel(high[0],left,right-left)))+1),std::min(top,int(std::ceil(pixel(high[1],bottom,top-bottom)))+1)};
}
float Renderer::smoke_fade(const MeshEffect& effect,int model,const WorldMesh& mesh,unsigned age) const {
    if(smoke_depth_<0 || !surface::smoke_model(model))return 0;
    const auto box=smoke_box(effect,mesh,age);auto& a=smoke_area_;
    if(box[0]>=box[2] || box[1]>=box[3])return 0;   // none of it is on the screen
    const bool inside=box[0]>=a[0] && box[1]>=a[1] && box[2]<=a[2] && box[3]<=a[3];
    if(!smoke_depth_ || !inside) {
        // A sprite moved onto a surface can leave the listed rectangle: the whole view then.
        if(!inside)a={smoke_viewport_[0],smoke_viewport_[1],smoke_viewport_[0]+smoke_viewport_[2],smoke_viewport_[1]+smoke_viewport_[3]};
        smoke_depth_=-1;
        const auto* q=smoke_projection_;const float planes[2]={float(q[14]/(q[10]-1.)),float(q[14]/(q[10]+1.))};
        if(const GLuint depth=planes[0]>0 && planes[1]>planes[0]?target_->copy_depth(a.data()):0) {
            scene_shader_->surface_depth(depth,planes);smoke_depth_=1;
        }
    }
    if(smoke_depth_<0)return 0;
    float half=0;
    for(const auto& v:mesh.vertices) {
        half=std::max({half,std::fabs(float(v.x)),std::fabs(float(v.y))});
        if(!effect.longitudinal_scale)half=std::max(half,std::fabs(float(v.z)));
    }
    return .5f*half*float(effect.scale(age)/256.);
}
// Where the light on painted metal comes from (docs/SURFACE-SHADING.md#metal):
// straight above under a dome, the disc's sun in orbit (the direction of
// vertex_colours' lambert), turned into eye space with the frame's view.
void Renderer::surface_from(bool orbit) const {
    if(!(surface_elements_&(SURFACE_METAL|SURFACE_EDGE)))return;
    const double world[3]={orbit?-2365.:0.,orbit?2364.:4096.,orbit?-2365.:0.};
    float eye[3];double length=0;
    for(int r=0;r<3;++r) {
        double sum=0;for(int c=0;c<3;++c)sum+=light_view_[c*4+r]*world[c];
        eye[r]=float(sum);length+=sum*sum;
    }
    if(!(length>0))return;
    for(auto& v:eye)v=float(v/std::sqrt(length));
    if(scene_shader_)scene_shader_->surface_from(eye);
    if(surface_other_)surface_other_->surface_from(eye);
}
// Surface shading (docs/SURFACE-SHADING.md#class-at-draw-time): each world
// texture's class from the catalogue, for both the nearest and the filtered
// copy, in the per-texture records of the surface program. Only the reviewed
// image takes a row's class; a listed TEX with another image stays class 0.
void Renderer::register_surface() {
    SceneShader* program=scene_shader_ && scene_shader_->features().surface?scene_shader_.get():
                         surface_other_ && surface_other_->features().surface?surface_other_.get():nullptr;
    if(!program)return;
    int counts[SURFACE_CLASS_COUNT]{},different=0;
    for(const auto& [id,tex]:world_.textures) {
        bool other=false;
        const int k=surface::class_for(id,int(tex.width),int(tex.height),tex.rgba.data(),&other);
        different+=other;
        ++counts[k];
        if(k==SURFACE_CLASS_NONE)continue;
        if(const auto own=textures_.find(id);own!=textures_.end())program->surface_class(own->second.name,k);
        if(const auto copy=scene_textures_.find(id);copy!=scene_textures_.end())program->surface_class(copy->second.name,k);
    }
    std::fprintf(stderr,"[effects] Surface classes: %d of %zu world textures listed (matte %d, metal %d, panes %d, dome %d); %d listed with another image (class 0)\n",
                 counts[1]+counts[2]+counts[3]+counts[4],world_.textures.size(),counts[1],counts[2],counts[3],counts[4],different);
}
void Renderer::print_lamp_trace() const {
    const auto& t=lamp_trace_;
    std::fprintf(stderr,"[effects] WOJ_SURFACE_TRACE frame %llu: centre %llu/%llu same, origin %llu/%llu same, shared corners %llu with %llu differing, "
                     "pools over %d lamps %llu; groups built %llu, relit %llu, reused %llu; vertices lit %llu\n",
                     (unsigned long long)t.frames,(unsigned long long)t.centre_same,(unsigned long long)t.centre,(unsigned long long)t.origin_same,
                     (unsigned long long)t.origin,(unsigned long long)t.shared,(unsigned long long)t.shared_differ,surface_lamps::max_pool,
                     (unsigned long long)t.pool_capped,(unsigned long long)t.groups_built,(unsigned long long)t.groups_relit,
                     (unsigned long long)t.groups_reused,(unsigned long long)t.vertices_lit);
    if(t.piece_vertices)
        std::fprintf(stderr,"[effects] WOJ_SURFACE_TRACE pieces: %llu corners, added light today %.2f, lit %.2f, with the corner's angle %.2f\n",
                     (unsigned long long)t.piece_vertices,t.piece_today/double(t.piece_vertices),t.piece_lit/double(t.piece_vertices),
                     t.piece_angle/double(t.piece_vertices));
}
void Renderer::surface_next_frame() {
    if(lamp_trace_.on && ++lamp_trace_.frames%100==0)print_lamp_trace();
    const int n=surface::switches().alternate;
    if(!surface_other_ || n<=0 || ++surface_frames_%std::uint64_t(n))return;
    std::swap(scene_shader_,surface_other_);
    surface_state_=!surface_state_;
    // Neither program inherits the other's cached uniform values.
    scene_shader_->invalidate();surface_other_->invalidate();
}
void Renderer::world_timer_begin() const {
    auto& t=world_timer_;
    if(!t.on)return;
    // Collect finished results in order, without waiting.
    while(t.tail!=t.head) {
        const unsigned i=t.tail%WorldTimer::queries;
        GLint available=0;t.GetQueryObjectiv(t.query[i],GL_QUERY_RESULT_AVAILABLE,&available);
        if(!available)break;
        GLuint64 ns=0;t.GetQueryObjectui64v(t.query[i],GL_QUERY_RESULT,&ns);
        t.latest_ms=double(ns)/1e6;t.latest_state=t.state[i];t.fresh=true;
        ++t.tail;
    }
    t.open=t.head-t.tail<unsigned(WorldTimer::queries);
    if(!t.open)return;
    const unsigned i=t.head%WorldTimer::queries;
    t.state[i]=surface_state();
    t.BeginQuery(GL_TIME_ELAPSED,t.query[i]);
}
void Renderer::world_end() const {
    scene_gl::surface_world(false);
    auto& t=world_timer_;
    if(!t.open)return;
    t.EndQuery(GL_TIME_ELAPSED);++t.head;t.open=false;
}
bool Renderer::take_world_gpu(double& ms,int& state) const {
    if(!world_timer_.fresh)return false;
    world_timer_.fresh=false;ms=world_timer_.latest_ms;state=world_timer_.latest_state;
    return true;
}
// [Graphics] Effects (docs/WEAPON-EFFECTS.md#setting). Medium needs OpenGL
// 3.0 post-processing and the offscreen scene target; without them Graphics
// Setup greys it out and a saved medium runs as low. Its cast light needs a
// program and depth copy of its own: when those fail the glare stays.
int Renderer::effects_level(display::Effects effects,std::string& why) const {
    const int level=effects==display::Effects::original?0:effects==display::Effects::low?1:effects==display::Effects::medium?2:3;
    if(level<2)return level;
    const auto caps=query_caps();
    if(!caps.framebuffers || !caps.post_processing)why="it needs OpenGL 3.0 and GLSL 1.30; this context is "+caps.version;
    else if(!target_)why="the offscreen scene target is unavailable";
    return why.empty()?level:1;
}
void Renderer::set_effects(display::Effects effects,int gamma) {
    // High draws what medium draws; only the surface elements below tell them apart.
    std::string why;
    int level=effects_level(effects,why);
    high_effects_=level==3;level=std::min(level,2);
    if(target_)target_->set_cast_light(false);
    if(!why.empty())std::fprintf(stderr,"[effects] Effects = %s is unavailable (%s); low is used\n",display::to_string(effects).c_str(),why.c_str());
    else if(level==2)
        if(const auto off=target_->set_cast_light(true);!off.empty())
            std::fprintf(stderr,"[effects] Cast light is off: %s; the glare stays\n",off.c_str());
    remaster_.configure(level,gamma);
    remaster_.fire_textures();remaster_.wave_texture();
    // Surface shading (docs/SURFACE-SHADING.md#level): the elements of the
    // applied level, or the switch's list, that are built and that this
    // renderer can draw. Low, Medium and High hold the map light (23 December 2026).
    {
        const auto& sw=surface::switches();
        const bool stage=(scene_shader_ && scene_shader_->features().surface) || (surface_other_ && surface_other_->features().surface);
        surface_elements_=surface::elements(sw,high_effects_?3:level,stage);
        // The map light needs the WOJCLT3 cache; without it the flat light stays.
        map_light_=false;
        if(surface_elements_&SURFACE_LAMPS) {
            switch(world_.map_light) {
            case WorldData::MapLight::ready:map_light_=true;break;
            case WorldData::MapLight::missing:
                std::fprintf(stderr,"[effects] The map light needs a rebuilt city light cache (WOJCLT3)\n");break;
            case WorldData::MapLight::invalid:
                std::fprintf(stderr,"[effects] The map light needs a rebuilt city light cache (WOJCLT3): city-lamps.bin is invalid (%s)\n",world_.map_light_error.c_str());break;
            case WorldData::MapLight::none:
                std::fprintf(stderr,"[effects] The map light has nothing to light: this world has no city light groups\n");break;
            }
            if(map_light_) {
                std::size_t lamps=0,groups=0;
                for(const auto& region:world_.regions)if(region.geometry.map_lamps) {
                    lamps+=region.geometry.map_lamps->size();
                    for(const auto& g:region.geometry.light_groups) {
                        bool any=false;   // a group with at least one lamp listed (pieces list -1 for an empty slot)
                        for(std::uint32_t k=0;k<g.lamp_count && !any;++k)any=region.geometry.lamp_indices[g.lamp_first+k]>=0;
                        groups+=any;
                    }
                }
                std::fprintf(stderr,"[effects] The map light is on: %zu lamps, %zu placement groups with lamps in reach, lit at their corners (every renderer)\n",lamps,groups);
            }
            if(const char* t=std::getenv("WOJ_SURFACE_TRACE");t && !std::strcmp(t,"1"))lamp_trace_.on=true;
        }
        if(stage) {
            // Hold steps the light only where texels magnify hard (not Bilinear (Original)).
            const bool stepped=filtering_!=display::TextureFiltering::bilinear_original;
            each_scene_shader([&](SceneShader& shader){shader.surface_setup(sw.view,surface_elements_,stepped);});
        }
        if(stage || surface_elements_) {
            static const char* const views[]={"none","class","layers","layers2","light"};
            std::string names;
            for(unsigned i=0;i<SURFACE_ELEMENT_COUNT;++i)if(surface_elements_&(1u<<i))names+=(names.empty()?"":",")+std::string(surface_element_name(i));
            // As G-Police's log. The map light alone is vertex colours: every renderer's own program or none draws it.
            std::fprintf(stderr,"[effects] Surface %s: elements=%s view=%s (%s)\n",stage?"program on":"shading in today's program",
                         names.empty()?"none":names.c_str(),views[stage?sw.view:0],sw.set?"WOJ_SURFACE":"Effects level");
        }
    }
    // Bullet holes and burn marks come with Low and Medium: OpenGL 1.2 client
    // arrays and textures, so wherever Low runs (docs/MARKS-DESIGN.md).
    marks_.configure(level>=1,query_caps().framebuffers);
}
void Renderer::set_graphics(display::AntiAliasing aa,display::TextureFiltering filter,ViewRange range,display::Haze haze,
                            bool want_bloom,int bloom_strength,const std::function<void()>& service,display::Effects effects) {
    graphics_notes_.clear();
    const auto caps=query_caps();
    release_emission();
    target_.reset();
    bloom_strength_=want_bloom?bloom_strength:0;
    window_msaa_=false;
    if(!caps.framebuffers && (aa==display::AntiAliasing::msaa2 || aa==display::AntiAliasing::msaa4)) {
        GLint samples=0;glGetIntegerv(GL_SAMPLES,&samples);
        const int requested=aa==display::AntiAliasing::msaa2?2:4;
        window_msaa_=samples==requested;
        graphics_notes_.push_back(window_msaa_?"window MSAA "+std::to_string(samples)+"x (legacy driver)":
            "window MSAA sample count does not match request; using AA off");
        aa=display::AntiAliasing::off;
    }
    if(aa!=display::AntiAliasing::off || want_bloom || caps.post_processing) {
        // Bloom draws the scene offscreen even without anti-aliasing (graphics.hpp).
        target_=std::make_unique<SceneTarget>(aa,caps,want_bloom);
        graphics_notes_=target_->notes();
        if(!target_->active() && !caps.post_processing)target_.reset();
    }
    release_scene_textures();
    surface_other_.reset();surface_state_=true;surface_frames_=0;
    scene_shader_.reset();
    dome_ranges_.clear();
    if(range.furthest) {
        range=mission::view_range(display::ViewDepth::further,false,0);
        if(!caps.atmosphere_shaders)
            graphics_notes_.push_back("Furthest needs the atmospheric shader; using Further");
        else if(world_.sky.stars.empty()) {
            for(const auto& region:world_.regions) {
                const auto& d=region.domain;
                const auto r=furthest_range(d.max.x-d.min.x,d.max.z-d.min.z);
                if(!r.furthest || !(region.play_bounds.max.y>0)) {
                    graphics_notes_.push_back("Furthest needs valid dome dimensions; using Further");
                    dome_ranges_.clear();
                    break;
                }
                dome_ranges_.push_back(r);
            }
            for(const auto& r:dome_ranges_)if(r.black>range.black)range=r;
        }
    }
    view_range_=range;
    haze_=haze;
    auto sampling=sampling_for(filter);
    if(sampling.anisotropy>caps.max_anisotropy) {
        graphics_notes_.push_back(display::to_string(filter)+" is unavailable (driver maximum anisotropy "+
                                  std::to_string(int(caps.max_anisotropy))+"); using trilinear");
        filter=display::TextureFiltering::trilinear;sampling=sampling_for(filter);
    }
    filtering_=filter;
    marks_.set_sampling(sampling);
    SceneShader::Features features{sampling.anisotropy>1,range.radial,haze==display::Haze::atmospheric,target_ && target_->bloom(),caps.post_processing};
    features.furthest=range.furthest;
    if(features.haze && !caps.atmosphere_shaders){
        graphics_notes_.push_back("atmospheric haze is unavailable (the driver allows "+std::to_string(caps.fragment_alu)+
                                  " native fragment instructions; it needs 512); using the original dome gradient");
        features.haze=false;haze_=display::Haze::original;
    }
    if(features.crisp && !caps.crisp_sampling){
        graphics_notes_.push_back("anisotropic filtering uses driver sampling; exact crisp magnification needs GLSL 1.30");features.crisp=false;
    }
    // Surface shading (docs/SURFACE-SHADING.md#program): the program of the
    // elements that the switch names or this Effects level holds, on the OpenGL
    // 3.0 renderer. Otherwise, and for the map light alone, today's.
    const auto& surface_switches=surface::switches();
    std::string low_why;
    const auto surface_program=surface::program_for(surface_switches,surface::elements(surface_switches,effects_level(effects,low_why),true),
                                                    filtering_!=display::TextureFiltering::bilinear_original);
    if(surface_program.needed) {
        if(!caps.post_processing) {
            // The renderer's level, not the driver's version string: a lower
            // OpenGLVersion caps both.
            char level[64];
            std::snprintf(level,sizeof level,"OpenGL %d.%d with GLSL %d.%02d",caps.major,caps.minor,caps.glsl_major,caps.glsl_minor);
            std::fprintf(stderr,"[effects] Surface shading is off: %s\n",caps.scene_shaders?
                ("the surface stage needs OpenGL 3.0 and GLSL 1.30; this renderer runs at "+std::string(level)).c_str():
                ("the fixed-function renderer has no scene shader; it runs at OpenGL "+std::to_string(caps.major)+"."+std::to_string(caps.minor)).c_str());
        } else {
            features.surface=true;features.surface_elements=surface_program.elements;
            std::string why;
            scene_shader_=SceneShader::create(caps,features,why);
            if(!scene_shader_) {std::fprintf(stderr,"[effects] Surface shading is off: %s\n",why.c_str());features.surface=false;features.surface_elements=0;}
        }
    }
    if(!scene_shader_ && (features.crisp || features.radial || features.haze || features.bloom || features.motion)) {
        std::string why;
        scene_shader_=SceneShader::create(caps,features,why);
        if(!scene_shader_ && features.motion) {
            graphics_notes_.push_back("motion vectors unavailable ("+why+"); using temporal scene samples");
            features.motion=false;
            if(features.crisp || features.radial || features.haze || features.bloom)
                scene_shader_=SceneShader::create(caps,features,why);
        }
        if(!scene_shader_ && features.furthest) {
            graphics_notes_.push_back("Furthest shader unavailable ("+why+"); using Further");
            dome_ranges_.clear();
            view_range_=mission::view_range(display::ViewDepth::further,false,0);
            features.furthest=false;
            scene_shader_=SceneShader::create(caps,features,why);
        }
        if(!scene_shader_) {
            if(features.crisp)graphics_notes_.push_back("crisp anisotropic sampling is unavailable ("+why+
                                                        "); magnified texels may be filtered by the driver");
            if(features.radial)graphics_notes_.push_back("distance from the player is unavailable ("+why+
                                                         "); the view depth fades by depth ahead of the camera");
            if(features.haze) {
                graphics_notes_.push_back("atmospheric haze is unavailable ("+why+"); using the original dome gradient");
                haze_=display::Haze::original;
            }
            if(features.bloom) {
                graphics_notes_.push_back("bloom is unavailable ("+why+"); the game runs without it");
                target_->set_bloom_strength(0);
                if(target_->effective()==display::AntiAliasing::off)target_.reset();
            }
        }
    }
    if(filter!=display::TextureFiltering::nearest) {
    // The HUD keeps the nearest textures uploaded by the constructor, as the
    // first game keeps its HUD and font images nearest; the scene gets copies.
    auto generate=query_caps().framebuffers?reinterpret_cast<PFNGLGENERATEMIPMAPPROC>(SDL_GL_GetProcAddress("glGenerateMipmap")):nullptr;
    scene_textures_=textures_;
    for(const auto& [id,tex]:world_.textures) {
        if(service)service();
        GLuint name=0;
        glGenTextures(1,&name);scene_gl::bind_texture(GL_TEXTURE_2D,name);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,sampling.min_filter);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,sampling.mag_filter);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        if(sampling.mipmaps && !generate)glTexParameteri(GL_TEXTURE_2D,GL_GENERATE_MIPMAP,GL_TRUE);
        auto corrected=gamma_.image(id,tex.width,tex.height,tex.rgba.data());
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,tex.width,tex.height,0,GL_RGBA,GL_UNSIGNED_BYTE,corrected.empty()?tex.rgba.data():corrected.data());
        if(sampling.mipmaps && generate)generate(GL_TEXTURE_2D);
        if(caps.max_anisotropy>1)glTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_MAX_ANISOTROPY_EXT,float(sampling.anisotropy));
        scene_textures_[id]={name,int(tex.width),int(tex.height)};
    }
    scene_gl::bind_texture(GL_TEXTURE_2D,0);
    }
    // WOJ_SURFACE_ALTERNATE: the other state's program, today's (the surface
    // stage off). With WOJ_SURFACE=off both states draw today's program: the
    // null run that shows the method's resolution.
    if(surface_switches.alternate>0) {
        std::string why;
        auto today=scene_shader_?scene_shader_->features():features;
        today.surface=false;today.surface_elements=0;
        // SceneShader::create refuses on any pending OpenGL error. One left by
        // the texture uploads above is not the second program's; name it and
        // clear it (glGetError changes no picture).
        for(GLenum e;(e=glGetError())!=GL_NO_ERROR;)
            std::fprintf(stderr,"[effects] WOJ_SURFACE_ALTERNATE: cleared a pending OpenGL error 0x%04x before building the second program\n",unsigned(e));
        if(scene_shader_)surface_other_=SceneShader::create(caps,today,why);
        if(surface_other_)std::fprintf(stderr,"[effects] WOJ_SURFACE_ALTERNATE=%d: state 1 %s, state 0 today's program\n",
                                       surface_switches.alternate,scene_shader_->features().surface?"the surface program":
                                       surface::elements(surface_switches,effects_level(effects,low_why),true)&SURFACE_LAMPS?"today's program with the map light":"today's program (null run)");
        else std::fprintf(stderr,"[effects] WOJ_SURFACE_ALTERNATE is off: %s\n",scene_shader_?why.c_str():"this renderer draws without a scene shader");
    }
    if(surface_switches.timers && !world_timer_.on) {
        auto& t=world_timer_;
        if(caps.major*10+caps.minor>=33 || SDL_GL_ExtensionSupported("GL_ARB_timer_query")) {
            *reinterpret_cast<void**>(&t.GenQueries)=SDL_GL_GetProcAddress("glGenQueries");
            *reinterpret_cast<void**>(&t.DeleteQueries)=SDL_GL_GetProcAddress("glDeleteQueries");
            *reinterpret_cast<void**>(&t.BeginQuery)=SDL_GL_GetProcAddress("glBeginQuery");
            *reinterpret_cast<void**>(&t.EndQuery)=SDL_GL_GetProcAddress("glEndQuery");
            *reinterpret_cast<void**>(&t.GetQueryObjectiv)=SDL_GL_GetProcAddress("glGetQueryObjectiv");
            *reinterpret_cast<void**>(&t.GetQueryObjectui64v)=SDL_GL_GetProcAddress("glGetQueryObjectui64v");
        }
        if(t.GenQueries && t.DeleteQueries && t.BeginQuery && t.EndQuery && t.GetQueryObjectiv && t.GetQueryObjectui64v) {
            t.GenQueries(WorldTimer::queries,t.query);t.on=true;
            std::fprintf(stderr,"[surface-timers] on: the world's drawing is timed on the GPU each game frame (frame log column world_gpu_ms)\n");
        } else {
            t=WorldTimer{};
            std::fprintf(stderr,"[surface-timers] off: OpenGL %s offers no timer queries (GL_ARB_timer_query)\n",caps.version.c_str());
        }
    }
    // The surface stage's metal leaves lit texels alone, with bloom on or off, so it needs the masks too.
    if(bloom() || (surface::switches().named&(SURFACE_METAL|SURFACE_EDGE) &&
                   ((scene_shader_ && scene_shader_->features().surface) || (surface_other_ && surface_other_->features().surface))))
        register_emission(sampling);
    register_surface();
    register_cockpit_lit(sampling);
}

// An EPP's or a BBQ-BOMB's surface: as surface_anchor() finds it, or up to 1,248 units in front of
// the contact, where a sign's panel or a sloped wall stands before the plane
// the game collides with and would hide what lies on that plane. normal
// becomes the face's own. False: none (the contact itself).
static bool energy_surface_at(const marks::Surface& surface,const double at[3],float normal[3],double out[3]) {
    for(double before:{0.,marks::SURFACE_DEPTH,2*marks::SURFACE_DEPTH}) {
        const double from[3]={at[0]+normal[0]*before,at[1]+normal[1]*before,at[2]+normal[2]*before};
        float face[3];
        if(marks::find_surface(surface,from,normal,nullptr,out,face)){for(int k=0;k<3;++k)normal[k]=face[k];return true;}
    }
    for(int k=0;k<3;++k)out[k]=at[k];
    return false;
}

// A cannon or laser world hit at Low and Medium stands on the surface behind
// where its search starts (a cannon hit: the contact moved across the surface
// by the original's scatter), found as its mark's centre is, and so does a
// missile's explosion over its scorch. Where no city surface lies there it
// stands at that start. Found once per hit, and kept while its layers last.
Vec3 Renderer::surface_anchor(const MeshEffect& e) const {
    auto& a=surface_anchors_[e.surface_key];
    if(a.frame && a.from.x==e.surface_from.x && a.from.y==e.surface_from.y && a.from.z==e.surface_from.z) {
        a.frame=anchor_frame_;return a.at;
    }
    a.from=a.at=e.surface_from;a.frame=anchor_frame_;a.around=-1;
    const double from[3]={e.surface_from.x,e.surface_from.y,e.surface_from.z};
    const Vec3& n=e.surface_blast?e.surface_normal:e.normal;
    float normal[3]={float(n.x),float(n.y),float(n.z)};
    const bool path=e.surface_path[0] || e.surface_path[1] || e.surface_path[2];
    double at[3];
    const bool found=e.weapon_fx==WeaponFx::bbq?energy_surface_at(effects_surface_,from,normal,at):
        marks::find_surface(effects_surface_,from,normal,path?e.surface_path:nullptr,at);
    if(found)a.at={at[0],at[1],at[2]};
    a.normal={normal[0],normal[1],normal[2]};a.found=found;
    if(anchor_trace_) {
        // A missile's blast is measured from its contact, a hit from where the original put its spike.
        const Vec3& ref=e.surface_blast?e.surface_from:e.surface_ref;
        const double moved=std::sqrt((ref.x-a.at.x)*(ref.x-a.at.x)+(ref.y-a.at.y)*(ref.y-a.at.y)+(ref.z-a.at.z)*(ref.z-a.at.z));
        std::cerr<<"[effects] "<<(e.weapon_fx==WeaponFx::bbq?"BBQ-BOMB flame":e.surface_blast?"missile":e.weapon_fx==WeaponFx::laser?"laser":"cannon")<<" hit "<<e.surface_key
                 <<(found?" stands on the surface at ":" finds no surface; at its contact's plane at ")
                 <<long(a.at.x)<<" "<<long(a.at.y)<<" "<<long(a.at.z)<<", "<<long(moved)
                 <<(e.surface_blast?" units from its contact\n":" units from the original's place\n");
    }
    return a.at;
}

// Whether the surface a Harbinger hit lies all round the hit, as far as its spherical wave reaches: only then is the wave
// cut at it. On a narrow rib, near an edge or in a tight street it is not. After surface_anchor(); asked once per hit.
bool Renderer::surface_around(const MeshEffect& e) const {
    auto& a=surface_anchors_[e.surface_key];
    if(a.around>=0)return a.around;
    a.around=a.found;
    if(!a.found)return false;
    const float normal[3]={float(a.normal.x),float(a.normal.y),float(a.normal.z)};
    const double at[3]={a.at.x,a.at.y,a.at.z};
    double from[wave_shells::PROBES][3],out[3];
    wave_shells::around(normal,at,from);
    int found=0;
    while(found<wave_shells::PROBES && marks::find_surface(effects_surface_,from[found],normal,nullptr,out))++found;
    a.around=found==wave_shells::PROBES;
    if(anchor_trace_)std::cerr<<"[effects] missile hit "<<e.surface_key<<(a.around?" has its surface all round: its wave is cut there\n":" has no surface all round: its wave is left whole\n");
    return a.around;
}

void Renderer::light_origin(LitMesh::LightOrigin& origin) const {
    origin.lights={};
    for(const auto& source:scene_points_) {
        auto delta=source.first;
        for(int k=0;k<3;++k)delta[k]-=origin.position[k];
        if(origin.horizontal)delta[1]=0;
        select_local_light(origin.lights,local_light(delta,source.second,false,origin.pavement));
    }
}

// The map light (docs/SURFACE-SHADING.md#lamps): the lamps each corner of one
// placement group takes, before flicker. Ground corners: the soft top two of
// the corner's pool (surface_lamps::ground_lamps). Placed pieces: each of the
// two stored lamps measured at the corner. Worked out once per group and kept.
void Renderer::build_corners(const WorldMesh& mesh,std::size_t group_index,LitMesh::CornerGroup& out) const {
    const auto& group=mesh.light_groups[group_index];
    const auto& table=*mesh.map_lamps;
    const std::int32_t* listed=mesh.lamp_indices.data()+group.lamp_first;
    out.first.assign(1,0);out.lamp.clear();out.strength.clear();out.channels=0;
    auto channel=[&](unsigned c){if(c<23)out.channels|=1u<<c;};
    surface_lamps::Weighted found[surface_lamps::max_pool];
    surface_lamps::Corner last{};int last_n=-1;
    for(std::uint32_t i=group.first;i<group.first+group.count;++i) {
        const auto& v=mesh.vertices[i];
        if(group.lamp_kind==1) {
            const auto p=surface_lamps::ground_corner(v.x,v.y,v.z);
            if(last_n<0 || !(p==last)) {
                last=p;last_n=surface_lamps::ground_lamps(table,listed,int(group.lamp_count),p,2,found);
                if(lamp_trace_.on) {
                    int pool=0;
                    for(std::uint32_t k=0;k<group.lamp_count;++k)pool+=surface_lamps::in_pool(table[std::size_t(listed[k])],p) &&
                                                                       surface_lamps::ground_strength(table[std::size_t(listed[k])],p)>0;
                    lamp_trace_.pool_capped+=pool>surface_lamps::max_pool;
                    // Shared corners: every group measuring this point must get the same lamps.
                    std::uint64_t h=1469598103934665603ull;
                    for(int k=0;k<last_n;++k)h=(h^std::uint64_t(found[k].lamp)*1000003u^std::uint64_t(found[k].strength))*1099511628211ull;
                    const auto [it,fresh]=lamp_trace_.corners.try_emplace({&table,p.x,p.y,p.z},h);
                    if(!fresh){++lamp_trace_.shared;lamp_trace_.shared_differ+=it->second!=h;}
                    // Centre test: at the tile's centre the hard top two equal the stored strengths.
                    if(p.x==group.origin[0] && p.z==group.origin[2]) {
                        int s[surface_lamps::max_pool],n=0;
                        for(std::uint32_t k=0;k<group.lamp_count && n<surface_lamps::max_pool;++k) {
                            const auto& l=table[std::size_t(listed[k])];
                            const surface_lamps::Corner c{group.origin[0],group.origin[1],group.origin[2]};
                            if(surface_lamps::in_pool(l,c))s[n++]=surface_lamps::ground_strength(l,c);
                        }
                        std::sort(s,s+n,std::greater<int>());
                        int a=n>0?s[0]:0,b=n>1?s[1]:0;
                        int x=group.lamps[0].strength,y=group.lamps[1].strength;if(y>x)std::swap(x,y);
                        ++lamp_trace_.centre;lamp_trace_.centre_same+=a==x && b==y;
                    }
                }
            }
            for(int k=0;k<last_n;++k) {
                out.lamp.push_back(found[k].lamp);out.strength.push_back(std::uint8_t(found[k].strength));
                channel(table[std::size_t(found[k].lamp)].radius&255u);
            }
        } else {
            const int x=int(std::floor(double(v.x)+0.5)),y=int(std::floor(double(v.y)+0.5)),z=int(std::floor(double(v.z)+0.5));
            for(int j=0;j<2;++j) {
                const auto index=listed[j];
                const int strength=index<0?0:surface_lamps::piece_strength(table[std::size_t(index)],x,y,z,group.horizontal_distance);
                out.lamp.push_back(j);out.strength.push_back(std::uint8_t(strength));
                if(index>=0)channel(group.lamps[j].channel);
            }
        }
        out.first.push_back(std::uint32_t(out.lamp.size()));
    }
    if(lamp_trace_.on && group.lamp_kind==2)
        for(int j=0;j<2;++j)if(listed[j]>=0) {
            const int s=surface_lamps::piece_strength(table[std::size_t(listed[j])],group.origin[0],group.origin[1],group.origin[2],group.horizontal_distance);
            ++lamp_trace_.origin;lamp_trace_.origin_same+=s==group.lamps[j].strength;
        }
    out.ready=true;++lamp_trace_.groups_built;
}

void Renderer::light_colours(const WorldMesh& mesh,std::vector<std::array<float,3>>& colours,LitMesh* cache,
                             const std::vector<CityVertexRange>* needed,bool corners) const {
    corners=corners && cache && mesh.map_lamps && mesh.baked_light && !mesh.light_groups.empty();
    const bool reuse=cache && colours.size()==mesh.vertices.size() && cache->ambient==ambient_ &&
                     cache->sun==sun_ && cache->scripted==scene_lighting_;
    const bool unchanged=reuse && cache->points==scene_points_ &&
                         (!(mesh.has_city_lamps || (corners && mesh.has_map_lamps)) || cache->lamp_gains==lamp_clock_->gain);
    // Visible-only lighting (docs/THINKPAD-FLIGHT-PERFORMANCE.md): relight just
    // the placement groups that overlap `needed` (all groups when it is null).
    // A skipped group is marked stale whenever the light state moves on, and a
    // stale group is relit before it is next drawn. Colours, light choices and
    // their order are those of the full pass.
    const bool partial=cache && city_path_.visible_lighting && mesh.baked_light && !mesh.light_groups.empty();
    if(unchanged && (!partial || !cache->stale_groups))return;
    colours.resize(mesh.vertices.size());
    if(partial && cache->group_current.size()!=mesh.light_groups.size()) {
        cache->group_current.assign(mesh.light_groups.size(),0);
        cache->stale_groups=mesh.light_groups.size();
    }
    std::vector<unsigned char> origin_ready;
    if(cache) {
        cache->ambient=ambient_;cache->sun=sun_;cache->scripted=scene_lighting_;
        cache->group_lights.resize(mesh.light_groups.size());
        cache->points=scene_points_;
        if(mesh.has_city_lamps || (corners && mesh.has_map_lamps))cache->lamp_gains=lamp_clock_->gain;
        if(corners && cache->corner_groups.size()!=mesh.light_groups.size()) {
            cache->corner_groups.assign(mesh.light_groups.size(),{});
            cache->gain_key.assign(mesh.light_groups.size(),0);
        }
        // The importer splits a placement by material. Its position and
        // distance rules select the same two transient lights for every part.
        if(cache->group_origin.empty() && !mesh.light_groups.empty()) {
            std::map<std::tuple<steering::Vector,bool,bool>,std::size_t> lookup;
            for(const auto& group:mesh.light_groups) {
                const bool pavement=mesh.normals[group.first][3]==2;
                const auto key=std::make_tuple(group.origin,group.horizontal_distance,pavement);
                const auto [entry,fresh]=lookup.try_emplace(key,cache->origins.size());
                if(fresh)cache->origins.push_back({group.origin,group.horizontal_distance,pavement});
                cache->group_origin.push_back(entry->second);
            }
        }
        if(partial)origin_ready.assign(cache->origins.size(),0);
        else for(auto& origin:cache->origins)light_origin(origin);
    }
    double modelview[16];if(!mesh.baked_light)glGetDoublev(GL_MODELVIEW_MATRIX,modelview);
    std::size_t group_index=0,range_index=0;
    std::array<LocalLight,2> local{model_local_,model_local_extra_};
    // The map light: for the current group, the slots its own lamps took (-1:
    // a moving light or empty), its corners, and for ground with moving lights
    // in a slot, the soft top of the slots left, worked out live.
    std::array<int,2> lamp_slot{-1,-1};
    const LitMesh::CornerGroup* corner=nullptr;
    LitMesh::CornerGroup live;
    std::array<LocalLight,2+surface_lamps::max_pool> vertex_lights{};
    for(std::size_t i=0;i<mesh.vertices.size();++i) {
        if(mesh.baked_light && !mesh.light_groups.empty()) {
            while(group_index+1<mesh.light_groups.size() && i>=mesh.light_groups[group_index].first+mesh.light_groups[group_index].count)++group_index;
            const auto& group=mesh.light_groups[group_index];
            if(i==group.first) {
                if(partial) {
                    auto& current=cache->group_current[group_index];
                    bool skip=unchanged && current;
                    if(!skip && needed) {
                        while(range_index<needed->size() && (*needed)[range_index].end<=group.first)++range_index;
                        skip=range_index==needed->size() || (*needed)[range_index].first>=group.first+group.count;
                        if(skip && current && !unchanged) {current=0;++cache->stale_groups;}
                    }
                    if(skip) {i+=group.count-1;continue;}
                    const auto origin=cache->group_origin[group_index];
                    if(!origin_ready[origin]) {origin_ready[origin]=1;light_origin(cache->origins[origin]);}
                }
                local=cache->origins[cache->group_origin[group_index]].lights;
                lamp_slot={-1,-1};
                for(int j=0;j<2;++j) {
                    const auto& lamp=group.lamps[j];
                    if(!lamp.strength)continue;
                    const int gain=lamp_clock_->intensity(lamp.channel,lamp.strength);
                    const unsigned rgb=lamp.colour;
                    LocalLight light{lamp.strength,{}, {int((rgb>>10)&31)*8,int((rgb>>5)&31)*8,int(rgb&31)*8}};
                    for(int k=0;k<3;++k)light.direction[k]=(-lamp.normal[k]*(gain+1))>>10;
                    // select_local_light, noting which slot the lamp took.
                    const int least=local[1].strength<local[0].strength ? 1 : 0;
                    if(light.strength>local[least].strength){local[least]=light;lamp_slot[least]=j;}
                }
                corner=nullptr;
                std::uint64_t key=0;
                if(corners && group.lamp_kind) {
                    auto& built=cache->corner_groups[group_index];
                    if(!built.ready)build_corners(mesh,group_index,built);
                    int moving=0;
                    for(int t=0;t<2;++t)moving+=lamp_slot[t]<0 && local[t].strength>0;
                    corner=&built;
                    if(group.lamp_kind==1 && moving) {
                        // Moving lights keep their places: the corners take the soft top of the slots left.
                        live.first.assign(1,0);live.lamp.clear();live.strength.clear();
                        surface_lamps::Weighted found[surface_lamps::max_pool];
                        for(std::uint32_t v=group.first;v<group.first+group.count;++v) {
                            const auto& p=mesh.vertices[v];
                            const int n=surface_lamps::ground_lamps(*mesh.map_lamps,mesh.lamp_indices.data()+group.lamp_first,int(group.lamp_count),
                                                                    surface_lamps::ground_corner(p.x,p.y,p.z),2-moving,found);
                            for(int k=0;k<n;++k){live.lamp.push_back(found[k].lamp);live.strength.push_back(std::uint8_t(found[k].strength));}
                            live.first.push_back(std::uint32_t(live.lamp.size()));
                        }
                        corner=&live;
                    }
                    key=1469598103934665603ull^std::uint64_t(moving);
                    for(std::uint32_t c=built.channels;c;c&=c-1)key=(key^std::uint64_t(lamp_clock_->gain[std::size_t(__builtin_ctz(c))]))*1099511628211ull;
                }
                if(cache) {
                    const bool was_current=!partial || cache->group_current[group_index];
                    if(partial && !was_current) {cache->group_current[group_index]=1;--cache->stale_groups;}
                    if(reuse && was_current && cache->group_lights[group_index]==local && (!corner || cache->gain_key[group_index]==key)) {
                        if(corner)++lamp_trace_.groups_reused;
                        i+=group.count-1;
                        continue;
                    }
                    cache->group_lights[group_index]=local;
                    if(corner){cache->gain_key[group_index]=key;++lamp_trace_.groups_relit;}
                }
            }
        } else if(mesh.baked_light) {
            if(reuse)return;
            local={};
        }
        if(cache) {
            cache->dirty=true;
            auto& runs=cache->dirty_runs;
            if(!runs.empty() && runs.back().second==i)runs.back().second=i+1;
            else runs.emplace_back(i,i+1);
        }
        const auto& n=mesh.normals[i];const auto& v=mesh.vertices[i];
        double w[3]={double(n[0]),double(n[1]),double(n[2])};
        if(!mesh.baked_light) {
            double eye[3]{};
            for(int r=0;r<3;++r)for(int c=0;c<3;++c)eye[r]+=modelview[c*4+r]*n[c];
            for(int r=0;r<3;++r) {w[r]=0;for(int c=0;c<3;++c)w[r]+=light_view_[r*4+c]*eye[c];}
            // SHP/HRC drawable scale changes positions, not the original GTE
            // normal magnitude. Remove the uniform draw scale from this basis.
            const double length=std::sqrt(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);
            const double original=std::sqrt(double(n[0])*n[0]+double(n[1])*n[1]+double(n[2])*n[2]);
            if(length)for(auto& component:w)component*=original/length;
        }
        // Negative dot products clamp to zero. Positive values truncate to their floor.
        const int lambert=std::max(0,int((-2365*w[0]+2364*w[1]-2365*w[2])/16384.));
        const int fill=mesh.baked_light ? 0 : std::max(0,int((model_fill_[0]*w[0]+model_fill_[1]*w[1]+model_fill_[2]*w[2])/16384.));
        std::array<int,3> local_sum{};
        if(corner) {
            // The map light at this corner: the moving lights as chosen at the
            // origin, then the corner's own lamps, each through today's light row.
            const auto& g=mesh.light_groups[group_index];
            const std::size_t at=i-g.first;
            std::size_t n=0;
            for(int t=0;t<2;++t)if(lamp_slot[t]<0 && local[t].strength>0)vertex_lights[n++]=local[t];
            for(std::uint32_t k=corner->first[at];k<corner->first[at+1];++k) {
                const int strength=corner->strength[k];
                if(g.lamp_kind==1) {
                    const auto& lamp=(*mesh.map_lamps)[std::size_t(corner->lamp[k])];
                    vertex_lights[n++]=surface_lamps::ground_light(lamp,strength,lamp_clock_->intensity(lamp.radius&255u,unsigned(strength)));
                } else {
                    const int j=corner->lamp[k];
                    if(!strength || (lamp_slot[0]!=j && lamp_slot[1]!=j))continue; // out of reach here, or its slot was lost
                    const auto& stored=g.lamps[std::size_t(j)];
                    vertex_lights[n++]=surface_lamps::piece_light(stored,strength,lamp_clock_->intensity(stored.channel,unsigned(strength)));
                }
            }
            for(std::size_t k=0;k<n;++k) {
                const auto& source=vertex_lights[k];
                const int point=std::max(0,int((source.direction[0]*w[0]+source.direction[1]*w[1]+source.direction[2]*w[2])/16384.));
                for(int c=0;c<3;++c)local_sum[c]+=source.colour[c]*16*point;
            }
            ++lamp_trace_.vertices_lit;
            if(lamp_trace_.on && g.lamp_kind==2 && mesh.normals[i][3]!=0) {
                // Without flicker: today's stored lamps, the lit path, and the corner's own angle.
                std::array<int,3> sum[3]{};
                auto add=[&](std::array<int,3>& to,const LocalLight& source) {
                    const int point=std::max(0,int((source.direction[0]*w[0]+source.direction[1]*w[1]+source.direction[2]*w[2])/16384.));
                    for(int c=0;c<3;++c)to[c]+=source.colour[c]*16*point;
                };
                const int x=int(std::floor(double(v.x)+0.5)),y=int(std::floor(double(v.y)+0.5)),z=int(std::floor(double(v.z)+0.5));
                for(int j=0;j<2;++j) {
                    if(lamp_slot[0]!=j && lamp_slot[1]!=j)continue;
                    const auto& stored=g.lamps[std::size_t(j)];
                    add(sum[0],surface_lamps::piece_light(stored,stored.strength,stored.strength));
                    const auto index=mesh.lamp_indices[g.lamp_first+std::uint32_t(j)];
                    if(index<0)continue;
                    const auto& lamp=(*mesh.map_lamps)[std::size_t(index)];
                    const int s=surface_lamps::piece_strength(lamp,x,y,z,g.horizontal_distance);
                    if(!s)continue;
                    add(sum[1],surface_lamps::piece_light(stored,s,s));
                    steering::Vector delta{lamp.x-x,lamp.y-y,lamp.z-z};
                    if(g.horizontal_distance)delta[1]=0;
                    const int d=light_distance(delta);
                    LocalLight own=surface_lamps::piece_light(stored,s,s);
                    for(int k=0;k<3;++k) {
                        const int normal=d ? int(-std::int64_t(delta[k])*16384/d) : k==0 ? 0 : -11585;
                        own.direction[k]=(-normal*(s+1))>>10;
                    }
                    add(sum[2],own);
                }
                double* out[3]={&lamp_trace_.piece_today,&lamp_trace_.piece_lit,&lamp_trace_.piece_angle};
                for(int m=0;m<3;++m)for(int c=0;c<3;++c)*out[m]+=urban_shade(0,0,0,0,sum[m][c])/3.0;
                ++lamp_trace_.piece_vertices;
            }
        } else
        for(const auto& source:local) {
            const int point=std::max(0,int((source.direction[0]*w[0]+source.direction[1]*w[1]+source.direction[2]*w[2])/16384.));
            for(int k=0;k<3;++k)local_sum[k]+=source.colour[k]*16*point;
        }
        const double baked=!mesh.prelit_shades.empty() ? std::max(1,int(mesh.prelit_shades[i]))/128. : !mesh.baked_light ? 1. : n[3]==2 ? 112./128 : n[3]==0 ? 127./128 :
            (54+std::max(0.,47.*(n[1]-n[0]-n[2])/16384))/128;
        const float base[3]={v.r,v.g,v.b};
        for(int k=0;k<3;++k) {
            if(!scene_lighting_) {
                // Ordinary scenes retain their imported baseline. A transient
                // adds its recovered GTE light-row contribution; it must not
                // switch on unrelated ambient, sun or camera-fill shading.
                const int added=n[3]!=0 ? urban_shade(0,0,0,0,local_sum[k]) : 0;
                colours[i][k]=std::min(float(base[k]/baked*255/256.),base[k]/2+float(base[k]/baked*added/256.));
                continue;
            }
            const int shade=n[3]==0 ? 127 : urban_shade(ambient_[k],sun_[k],lambert,fill,local_sum[k]);
            const bool direct=!mesh.baked_light && n[3]==0 && mesh.face_flags.size()*3==mesh.vertices.size() && (mesh.face_flags[i/3]&1);
            colours[i][k]=direct ? base[k]/2 : float(base[k]/baked*shade/256.);
        }
    }
}

void Renderer::mesh(const WorldMesh& mesh,const std::vector<std::array<float,3>>* colours,
                    const WorldRegion* region,const std::set<CollisionData::PlacementKey>* removed,const CockpitLight* cockpit,
                    const std::vector<CityVertexRange>* visible) const {
    if (mesh.vertices.empty()) return;
    std::vector<std::array<float,3>> temporary;
    LitMesh* city_colours=nullptr;
    // The map light (docs/SURFACE-SHADING.md#lamps) lights from its own caches.
    const bool map_lamps=lamps_now() && mesh.baked_light && mesh.has_map_lamps;
    const bool city_point=mesh.baked_light && !mesh.light_groups.empty() && (!scene_points_.empty() || mesh.has_city_lamps || map_lamps);
    const bool lit=!transparent_replay_ && !colours && (cockpit || scene_lighting_ || model_local_.strength>0 || model_local_extra_.strength>0 || city_point) && mesh.normals.size()==mesh.vertices.size();
    // View culling (docs/VIEW-CULLING.md). A model wholly outside the view
    // volume produces no pixels, so it is neither lit nor drawn. While stencil
    // shadows are collected it can still cast or block, so its opaque ranges
    // are captured exactly as before (capture-only). Baked city meshes keep
    // their light caches current and are never skipped here.
    bool capture_only=capture_only_;
    if(!capture_only && view_culling_ && !region && !cockpit && !mesh.baked_light && !transparent_replay_ &&
       !mesh.batches.empty() && outside_view(mesh)) {
        if(!shadow_collect_) {
            // Leave the texture binding as the full call's final batch would.
            int material=mesh.batches.back().texture;
            const auto anim=world_.animations.find(material);
            if(anim!=world_.animations.end())
                material=anim->second.frames[material_frame(anim->second.period_ms,anim->second.frames.size())];
            const auto tex=textures_.find(material);
            if(tex!=textures_.end()) {glEnable(GL_TEXTURE_2D);scene_gl::bind_texture(GL_TEXTURE_2D,tex->second.name);}
            else if(lit) {glEnable(GL_TEXTURE_2D);scene_gl::bind_texture(GL_TEXTURE_2D,textures_.at(-1).name);}
            scene_gl::disable(GL_TEXTURE_2D);
            return;
        }
        capture_only=true;
    }
    const bool shade=lit && !capture_only;
    if(shade) {
        if(cockpit) {
            temporary.reserve(mesh.vertices.size());
            for(std::size_t i=0;i<mesh.vertices.size();++i) {
                const auto shade=cockpit->shade(mesh.normals[i]);
                const auto& v=mesh.vertices[i];
                temporary.push_back({v.r*shade[0]/256.f,v.g*shade[1]/256.f,v.b*shade[2]/256.f});
            }
            colours=&temporary;
        } else if(mesh.baked_light) {
            auto& cached=(map_lamps?lit_lamps_:lit_city_)[&mesh];
            light_colours(mesh,cached.colours,&cached,visible,map_lamps);
            colours=&cached.colours;city_colours=&cached;
        } else {light_colours(mesh,temporary);colours=&temporary;}
    }
    if(asteroid_tint_ && !transparent_replay_ && !capture_only) {
        if(colours && colours!=&temporary)temporary=*colours;
        if(!colours) {
            temporary.reserve(mesh.vertices.size());
            for(const auto& v:mesh.vertices)temporary.push_back({v.r,v.g,v.b});
        }
        for(auto& colour:temporary)
            for(int k=0;k<3;++k)colour[k]*=((asteroid_tint_>>(10-5*k))&31)/16.f;
        colours=&temporary;
    }
    // Save the computed per-vertex light, exact pose and mesh for transparent
    // replay after shadows. No object/animation state is advanced a second time.
    const auto city_faces=region?region_faces_.find(&mesh):region_faces_.end();
    const auto* runs=city_faces!=region_faces_.end()?&city_faces->second:nullptr;
    const bool translucent=runs?!runs->empty():std::any_of(mesh.face_flags.begin(),mesh.face_flags.end(),
                                     [](auto flags){return flags&0x100;});
    if((shadow_collect_ || defer_blended_) && translucent && !shadow_only_ && !capture_only) {
        std::array<double,16> pose;glGetDoublev(GL_MODELVIEW_MATRIX,pose.data());
        std::vector<std::array<float,3>> saved;
        // The active region is submitted once before its transparent replay.
        // Its exact colours are still in the same VBO. Unlit meshes can also
        // keep using their immutable vertex colours. Only snapshot transient light.
        const auto* region_light=region && city_colours && colours==&city_colours->colours ? city_colours : nullptr;
        if(colours && !region_light)saved=*colours;
        shadow_effects_.push_back([this,&mesh,pose,lit,saved=std::move(saved),region_light,region,removed,movement=object_motion_] {
            if(using_motion_)scene_shader_->motion_view(movement.data(),1);
            glPushMatrix();glLoadMatrixd(pose.data());
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);
            scene_gl::tex_envf(GL_TEXTURE_ENV,GL_RGB_SCALE,lit?2:1);
            const auto* replay_colours=region_light?&region_light->colours:saved.empty()?nullptr:&saved;
            transparent_replay_=true;this->mesh(mesh,replay_colours,region,removed);transparent_replay_=false;
            scene_gl::tex_envf(GL_TEXTURE_ENV,GL_RGB_SCALE,1);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);glPopMatrix();
        });
    }
    const auto buffer=region_buffers_.find(&mesh);
    const bool city=buffer!=region_buffers_.end();
    if(city && region && transparent_replay_ && colours) {
        auto& lit=map_lamps?lit_lamps_:lit_city_;
        const auto cached=lit.find(&mesh);
        if(cached!=lit.end() && colours==&cached->second.colours)city_colours=&cached->second;
    }
    if (city) bind_buffer_(GL_ARRAY_BUFFER,buffer->second);
    auto attr=[&](std::size_t offset)->const void* {
        if (city) return reinterpret_cast<const void*>(offset);
        return reinterpret_cast<const unsigned char*>(mesh.vertices.data())+offset;
    };
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3,GL_FLOAT,sizeof(WorldVertex),attr(offsetof(WorldVertex,x)));
    glTexCoordPointer(2,GL_FLOAT,sizeof(WorldVertex),attr(offsetof(WorldVertex,u)));
    if(colours) {
        if(city && city_colours && colours==&city_colours->colours) {
            // Client colour arrays otherwise make the driver repeatedly upload
            // portions of the same city mesh for every material draw. Keep one
            // exact GPU copy, refreshed only when the existing light cache changes.
            if(!city_colours->colour_buffer)gen_buffers_(1,&city_colours->colour_buffer);
            bind_buffer_(GL_ARRAY_BUFFER,city_colours->colour_buffer);
            if(city_colours->dirty) {
                // Lamp flicker usually relights a few placement groups. After
                // the first full upload, resend only the recomputed runs. Runs
                // separated by fewer than 1,024 unchanged vertices are sent
                // together; the bytes between them are already identical.
                constexpr std::size_t stride=sizeof((*colours)[0]);
                auto& runs=city_colours->dirty_runs;
                if(!buffer_sub_data_ || city_colours->uploaded!=colours->size()) {
                    city_stats_.colour_bytes+=colours->size()*stride;
                    buffer_data_(GL_ARRAY_BUFFER,colours->size()*stride,colours->data(),GL_DYNAMIC_DRAW);
                    city_colours->uploaded=colours->size();
                } else {
                    std::sort(runs.begin(),runs.end());
                    for(std::size_t k=0;k<runs.size();) {
                        auto [first,end]=runs[k++];
                        while(k<runs.size() && runs[k].first<end+1024)end=std::max(end,runs[k++].second);
                        end=std::min(end,colours->size());
                        if(first<end) {
                            city_stats_.colour_bytes+=(end-first)*stride;
                            buffer_sub_data_(GL_ARRAY_BUFFER,first*stride,(end-first)*stride,(*colours)[first].data());
                        }
                    }
                }
                runs.clear();city_colours->dirty=false;
            }
            glColorPointer(3,GL_FLOAT,0,nullptr);
        } else {
            if(city)bind_buffer_(GL_ARRAY_BUFFER,0);
            glColorPointer(3,GL_FLOAT,0,colours->data());
        }
    }
    else glColorPointer(3,GL_FLOAT,sizeof(WorldVertex),attr(offsetof(WorldVertex,r)));
    if(shade) {
        // Keep 0..255 PSX modulation above neutral128: GL clamps primary
        // colour before texturing, so apply the factor2 in the texture stage.
        glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
        glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);
        scene_gl::tex_envf(GL_TEXTURE_ENV,GL_RGB_SCALE,2);
    }
    GLboolean old_depth_mask=GL_TRUE;
    const bool old_blend=translucent && glIsEnabled(GL_BLEND);
    const bool old_cull=translucent && glIsEnabled(GL_CULL_FACE);
    GLint old_src=GL_ONE,old_dst=GL_ZERO;
    GLint old_equation=GL_FUNC_ADD;GLfloat old_blend_colour[4]{};
    GLint old_front=GL_CCW,old_cull_mode=GL_BACK;
    if(translucent) {
        glGetBooleanv(GL_DEPTH_WRITEMASK,&old_depth_mask);
        glGetIntegerv(GL_BLEND_SRC,&old_src);glGetIntegerv(GL_BLEND_DST,&old_dst);
        glGetIntegerv(GL_BLEND_EQUATION,&old_equation);glGetFloatv(GL_BLEND_COLOR,old_blend_colour);
        glGetIntegerv(GL_FRONT_FACE,&old_front);glGetIntegerv(GL_CULL_FACE_MODE,&old_cull_mode);
    }
    const bool indexed=region && !city && !legacy_indices_.empty();
    auto draw_arrays=[&](unsigned first,unsigned count) {
        if(region){++city_stats_.draws;city_stats_.triangles+=count/3;}
        if(!indexed){glDrawArrays(GL_TRIANGLES,first,count);return;}
        // The same consecutive triangles, colours and UVs, in the same order.
        // Bounded indexed submission avoids the expensive non-indexed client
        // path on measured legacy drivers. Rebase all attributes together and
        // split only at triangle boundaries; removal/transparency spans remain
        // authoritative. The colour source may change every frame.
        while(count) {
            const auto n=std::min<unsigned>(count,legacy_indices_.size());
            const auto* vertices=mesh.vertices.data()+first;
            glVertexPointer(3,GL_FLOAT,sizeof(WorldVertex),&vertices->x);
            glTexCoordPointer(2,GL_FLOAT,sizeof(WorldVertex),&vertices->u);
            if(colours)glColorPointer(3,GL_FLOAT,0,(*colours)[first].data());
            else glColorPointer(3,GL_FLOAT,sizeof(WorldVertex),&vertices->r);
            draw_range_(GL_TRIANGLES,0,n-1,n,GL_UNSIGNED_SHORT,legacy_indices_.data());
            first+=n;count-=n;
        }
    };
    std::optional<StencilShadows::Pose> shadow_pose;
    for(int pass=0;pass<(translucent?2:1);++pass) {
    if(((shadow_collect_ || defer_blended_) && pass==1) || (transparent_replay_ && pass==0))continue;
    if(translucent) {
        if(pass) {
            scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);glDepthMask(GL_FALSE);
            // Model normals follow authored winding; the PAL +Z camera has
            // the opposite handedness to OpenGL. Do not add both cone walls.
            // A camera-facing shape shows every face (blended_front_only).
            if(blended_front_only(mesh.shape_flags)){glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CW);}
            else glDisable(GL_CULL_FACE);
        }
        else {scene_gl::disable(GL_BLEND);glDepthMask(old_depth_mask);}
    }
    std::size_t span_index=0;
    for (const auto& batch : mesh.batches) {
        bool material_ready=false;
        auto frame=[&] {
            const auto anim=world_.animations.find(batch.texture);
            if(anim==world_.animations.end())return batch.texture;
            const auto& sequence=anim->second;
            return sequence.frames[material_frame(sequence.period_ms,sequence.frames.size())];
        };
        auto set_material=[&] {
            if(material_ready)return;
            material_ready=true;
            const int material=frame();
            const auto tex=textures_.find(material);
            if (tex!=textures_.end()) {
                glEnable(GL_TEXTURE_2D);
                scene_gl::bind_texture(GL_TEXTURE_2D,tex->second.name);
            } else if(lit) {
                glEnable(GL_TEXTURE_2D);scene_gl::bind_texture(GL_TEXTURE_2D,textures_.at(-1).name);
            } else scene_gl::disable(GL_TEXTURE_2D);
            if(translucent && pass) {
                const auto found=world_.texture_blends.find(material);
                const unsigned mode=found==world_.texture_blends.end()?1:found->second;
                blend_equation_(mode==2?GL_FUNC_REVERSE_SUBTRACT:GL_FUNC_ADD);
                if(mode==0 || mode==3) {
                    const float gain=mode==0?.5f:.25f;blend_colour_(gain,gain,gain,gain);
                    scene_gl::blend_func(GL_CONSTANT_COLOR,mode==0?GL_CONSTANT_COLOR:GL_ONE);
                } else scene_gl::blend_func(GL_ONE,GL_ONE);
            }
        };
        // A material span may contain only opaque faces on the deferred
        // transparent pass, or only removed placements. Sync scene uniforms
        // once, immediately before the first real draw of this material.
        auto submit=[&](unsigned start,unsigned size) {
            if(!shadow_only_ && !capture_only){set_material();draw_arrays(start,size);}
        };
        auto draw=[&](unsigned first,unsigned count) {
            auto opaque_draw=[&](unsigned start,unsigned size) {
                if(shadow_collect_ && !skip_capture_){
                    if(!shadow_pose)shadow_pose=shadows_->pose();
                    shadows_->capture(mesh,start,size,shadow_owner_,shadow_category_,shadow_origin_,!shadow_only_,&*shadow_pose);
                }
                else if(cockpit_capture_) {
                    const auto lit=cockpit_lit_.find(frame());
                    shadows_->cockpit_capture(mesh,start,size,cockpit_painter_,lit==cockpit_lit_.end()?0:lit->second);
                }
                submit(start,size);
            };
            if(!translucent) {opaque_draw(first,count);return;}
            const unsigned end=first+count;
            if(runs){
                auto it=std::lower_bound(runs->begin(),runs->end(),first,[](const FaceRun& run,unsigned vertex){return run.end<=vertex;});
                for(;it!=runs->end() && it->first<end;++it){
                    if(it->translucent!=bool(pass))continue;
                    const unsigned start=std::max(first,it->first),size=std::min(end,it->end)-start;
                    if(!pass)opaque_draw(start,size);
                    else submit(start,size);
                }
                return;
            }
            while(first<end) {
                const bool blend=mesh.face_flags[first/3]&0x100;
                unsigned next=first+3;
                while(next<end && bool(mesh.face_flags[next/3]&0x100)==blend)next+=3;
                if(blend==bool(pass)) {
                    if(!pass)opaque_draw(first,next-first);
                    else submit(first,next-first);
                }
                first=next;
            }
        };
        // Clip the surviving placement spans before the opaque/transparent runs.
        auto draw_visible=[&](unsigned first,unsigned end) {
            if(!visible) {draw(first,end-first);return;}
            auto it=std::lower_bound(visible->begin(),visible->end(),first,
                [](const CityVertexRange& range,unsigned v){return range.end<=v;});
            for(;it!=visible->end() && it->first<end;++it) {
                const auto start=std::max(first,it->first);
                draw(start,std::min(end,it->end)-start);
            }
        };
        auto first=batch.first;
        const unsigned end=first+batch.count;
        if (removed && !removed->empty()) {
            while(span_index<region->placed_ranges.size() && region->placed_ranges[span_index].first<end) {
                const auto& span=region->placed_ranges[span_index++];
                if(!removed->count(span.key)) continue;
                if(span.first>first) draw_visible(first,span.first);
                first=span.first+span.count;
            }
        }
        if(first<end) draw_visible(first,end);
        if(&batch==&mesh.batches.back())set_material(); // Preserve the final bound texture.
    }
    }
    if(translucent) {
        blend_equation_(old_equation);blend_colour_(old_blend_colour[0],old_blend_colour[1],old_blend_colour[2],old_blend_colour[3]);
        glDepthMask(old_depth_mask);scene_gl::blend_func(old_src,old_dst);
        if(old_blend)scene_gl::enable(GL_BLEND);else scene_gl::disable(GL_BLEND);
        glFrontFace(old_front);glCullFace(old_cull_mode);
        if(old_cull)glEnable(GL_CULL_FACE);else glDisable(GL_CULL_FACE);
    }
    if(shade) {
        glTexEnvf(GL_TEXTURE_ENV,GL_RGB_SCALE,1);
        scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    }
    scene_gl::disable(GL_TEXTURE_2D);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    if (city) bind_buffer_(GL_ARRAY_BUFFER,0);
}
bool Renderer::outside_view(const WorldMesh& mesh) const {
    auto [entry,fresh]=mesh_radius_.try_emplace(&mesh,0.f);
    if(fresh) {
        double r2=0;
        for(const auto& v:mesh.vertices)r2=std::max(r2,double(v.x)*v.x+double(v.y)*v.y+double(v.z)*v.z);
        entry->second=float(std::sqrt(r2))+1;
    }
    std::array<double,16> view,projection;
    glGetDoublev(GL_MODELVIEW_MATRIX,view.data());glGetDoublev(GL_PROJECTION_MATRIX,projection.data());
    // Bounding sphere about the model origin, in eye space. The 256-unit margin
    // matches the city's allowance for float transform and clip rounding.
    double scale=0;
    for(int c=0;c<3;++c)scale=std::max(scale,std::sqrt(view[4*c]*view[4*c]+view[4*c+1]*view[4*c+1]+view[4*c+2]*view[4*c+2]));
    const double radius=entry->second*scale+256,x=view[12],y=view[13],z=view[14];
    for(int i=0;i<6;++i) {
        const int axis=i/2;const double sign=(i%2==0)?1:-1;
        double plane[4];
        for(int c=0;c<4;++c)plane[c]=projection[4*c+3]+sign*projection[4*c+axis];
        const double length=std::sqrt(plane[0]*plane[0]+plane[1]*plane[1]+plane[2]*plane[2]);
        if(length>0 && plane[0]*x+plane[1]*y+plane[2]*z+plane[3]< -radius*length)return true;
    }
    return false;
}

void Renderer::space_environment(Vec3 eye, double yaw, double pitch, double roll,
                                 const std::vector<DebrisSlot>* debris,const std::vector<Asteroid>* asteroids,const steering::Matrix* basis,const SpaceDust* dust) const {
    glDisable(GL_DEPTH_TEST);
    scene_gl::disable(GL_TEXTURE_2D);
    scene_gl::disable(GL_BLEND);
    scene_gl::disable(GL_FOG);
    // Widescreen gameplay extends the 2D star/dust canvas and the 3D projection
    // by the same factor; layout_.extend is 1 for the original 4:3 frame.
    const double extend=layout_.extend;
    draw_space_stars(world_.sky.stars, yaw, pitch, roll, extend, fov_);
    glEnable(GL_ALPHA_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    space_projection(extend,fov_);
    glMatrixMode(GL_MODELVIEW);
    view_camera({},yaw,pitch,roll,basis);
    const std::array<WorldMesh,2>* background = nullptr;
    if(!world_.sky.sector_backgrounds.empty()) {
        const int i=world_.collision.orbital_region({int(eye.x),int(eye.y),int(eye.z)});
        if(i>=0 && std::size_t(i)<world_.sky.sector_backgrounds.size())
            background=&world_.sky.backgrounds[world_.sky.sector_backgrounds[i]];
    }
    mesh(background ? (*background)[0] : world_.sky.far_background);
    mesh(background ? (*background)[1] : world_.sky.near_background);
    scene_gl::disable(GL_TEXTURE_2D);
    if(dust)dust->draw(extend);
    else {
        // Static scene previews have no mission clock.
        SpaceDust preview;preview.set_horizontal_extent(extend);preview.set_fov(fov_);
        preview.advance(space_math_,eye,yaw,pitch,roll);preview.draw(extend);
    }
    glEnable(GL_DEPTH_TEST);
    const double far=orbital_draw_limit(world_.sky.regions,eye,view_range_.unlocked);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();space_projection(extend,fov_,far);
    glMatrixMode(GL_MODELVIEW);view_camera(eye,yaw,pitch,roll,basis);
    glGetDoublev(GL_MODELVIEW_MATRIX,light_view_.data());
    surface_from(true);
    motion_world();
    if(shadows_)shadow_collect_=shadows_->begin(eye,20000000);
    for (const auto& region : world_.sky.regions) {
        if (!space_region_visible(region, eye, yaw, pitch, roll, extend, fov_,far)) continue;
        for (const auto& compound : region.compounds) {
            // [Graphics] FullDetail: every compound at its near level at any
            // distance, as the first game stops following the SHP detail link
            // (docs/FULL-DETAIL.md). Each piece then draws its nearest model,
            // and pieces that exist only up close (The Barrosa's eleven around
            // its 1675 root) stay instead of the far stand-in (1688).
            if(compound.empty() || compound.front().lods.empty())continue;
            auto lod = presentation_.full_detail ? 0u : space_detail(compound, eye);
            if(view_range_.unlocked)lod=std::min(lod,unsigned(compound.front().lods.size()-1));
            for (const auto& part : compound) {
                if (lod >= part.lods.size()) continue;
                glPushMatrix();
                apply_space_transform(part);
                std::array<LocalLight,2> slots{};
                for(const auto& source:scene_points_) {
                    auto delta=source.first;
                    delta[0]-=int(part.position.x);delta[1]-=int(part.position.y);delta[2]-=int(part.position.z);
                    select_local_light(slots,local_light(delta,source.second,true));
                }
                model_local_=slots[0];model_local_extra_=slots[1];
                mesh(world_.sky.lit_models.at(part.lods[lod].variant));
                model_local_={};model_local_extra_={};
                glPopMatrix();
            }
        }
    }
    std::vector<std::array<float,3>> colours;
    auto rock=[&](int shape,const steering::Vector& position,const steering::Matrix& matrix,int tint,
                  double scale,int fade_end,int fade_range) {
        const auto model=world_.models.find(shape);
        if(model==world_.models.end())return;
        const Vec3 pos{double(position[0]),double(position[1]),double(position[2])};
        const int depth=int((pos.y-eye.y)*std::sin(pitch)+std::cos(pitch)*
                            ((pos.x-eye.x)*std::sin(yaw)+(pos.z-eye.z)*std::cos(yaw)));
        // GP3DSP 800d0df0 fades the packed colour by camera depth and SHP distance class.
        const int fade=view_range_.unlocked?255:std::clamp(int((std::int64_t(fade_end)-depth)*255/fade_range),0,255);
        if(!fade)return;
        const int rgb[3]={((tint>>10)&31)*8*fade/255,((tint>>5)&31)*8*fade/255,
                          (tint&31)*8*fade/255};
        const auto& vertices=model->second.vertices;
        const auto normals=world_.sky.debris_normals.find(shape);
        colours.resize(vertices.size());
        for(std::size_t i=0;i<vertices.size();++i) {
            int light=4096;
            if(normals!=world_.sky.debris_normals.end() && normals->second[i][3]) {
                const auto& n=normals->second[i];
                int w[3];
                for(int k=0;k<3;++k)
                    w[k]=(n[0]*matrix[k]>>14)+(n[1]*matrix[k+3]>>14)+(n[2]*matrix[k+6]>>14);
                const int lambert=std::max(0,(-2365*w[0]+2364*w[1]-2365*w[2])>>14);
                light=std::min(4096,640+(4080*lambert>>12));
            }
            const auto& v=vertices[i];
            colours[i]={v.r*((rgb[0]*light)>>12)/128.f,v.g*((rgb[1]*light)>>12)/128.f,
                        v.b*((rgb[2]*light)>>12)/128.f};
        }
        glPushMatrix();
        apply_space_transform({pos,matrix,{}});
        glScaled(scale,scale,scale);
        mesh(model->second,&colours);
        glPopMatrix();
    };
    if(debris)for(const auto& slot:*debris)if(slot.visible) {
        if(using_motion_)motion_object(&slot,{point(slot.position),MotionRotation::basis(slot.matrix)});
        rock(slot.shape,slot.position,slot.matrix,slot.tint,1,2400000,800000);
    }
    if(asteroids)for(const auto& a:*asteroids)if(a.visible || asteroid_extended_visible(a)) {
        if(using_motion_)motion_object(&a,{point(a.position),MotionRotation::basis(a.basis)});
        rock(a.model,a.position,a.basis,a.tint,a.scale/256.,300000,120000);
    }
    motion_world();
}

bool Renderer::asteroid_extended_visible(const Asteroid& a) const {
    // Display-only widescreen addition: a rock whose centre lies beyond the
    // original 4:3 side planes but inside the widened projection. The original
    // classification (a.visible) still owns spin and fragment lifetime, so a
    // rock seen only in the side area keeps its last orientation.
    if(layout_.extend<=1 && fov_<=1)return false;
    const auto& m=light_view_;
    const double x=a.position[0],y=a.position[1],z=a.position[2];
    const double vx=m[0]*x+m[4]*y+m[8]*z+m[12];
    const double vy=m[1]*x+m[5]*y+m[9]*z+m[13];
    const double depth=-(m[2]*x+m[6]*y+m[10]*z+m[14]);
    const auto found=world_.model_radii.find(a.model);
    const double radius=found==world_.model_radii.end()?0:found->second*a.scale/256.;
    if(depth<=-radius || depth>11763916+radius)return false;
    constexpr double h=425., v=h*2968/4096;
    const double centre=-9/h*fov_, half=256/h*layout_.extend*fov_, margin=radius*2;
    const bool beyond_original=vx>247/h*depth || vx<-265/h*depth || vy>127/v*depth || vy<-125/v*depth;
    return beyond_original && vx<=(centre+half)*depth+margin && vx>=(centre-half)*depth-margin &&
           vy<=127/v*fov_*depth+margin && vy>=-125/v*fov_*depth-margin;
}

void Renderer::actor_mesh(const MissionActor& actor,const Flight* player,int clock) const {
    const auto tree=world_.shape_trees.find(actor.shape_tree);
    const auto hierarchy=world_.hierarchies.find(actor.hierarchy);
    const bool npc_raptor=!player && actor.actor_class==15 && actor.hierarchy==2936;
    if(((player && player->raptor.started) || npc_raptor) && tree!=world_.shape_trees.end() && hierarchy!=world_.hierarchies.end()) {
        auto nodes=hierarchy->second;
        const auto& raptor=player?player->raptor:actor.npc_raptor;
        auto rotations=npc_raptor ? std::map<std::uint32_t,steering::Matrix>{} : raptor.local_rotations(space_math_);
        const auto animated=npc_raptor ? raptor.npc_pose(space_math_) : raptor.rendered_pose;
        const auto positions=animated.positions.empty()
            ? raptor.standing_positions(space_math_) : animated.positions;
        for(auto& node:nodes) {
            const auto found=positions.find(node.name);
            if(found!=positions.end())node.position=found->second;
        }
        const auto legs=animated.rotations.empty()
            ? raptor.standing_rotations(space_math_) : animated.rotations;
        for(const auto& [name,rotation]:legs)rotations[name]=rotation;
        const auto poses=hierarchy_pose(nodes,rotations);
        bool complete=true,drawn=false;
        for(const auto& binding:tree->second)
            if(!binding.transform && binding.shape && !poses.count(binding.node)) complete=false;
        if(complete) {
            for(const auto& binding:tree->second) {
                // Named state-dependent attachments require their original animation
                // dispatcher. Fixed mesh bindings use the authored HRC pose.
                if(binding.transform || !binding.shape) continue;
                const auto& pose=poses.at(binding.node);
                const auto& shape=world_.models.at(binding.shape);
                if(shape.vertices.empty()) continue;
                glPushMatrix();
                apply_space_transform({{double(pose.position[0]),double(pose.position[1]),double(pose.position[2])},pose.basis,{}});
                mesh(shape);glPopMatrix();drawn=true;
            }
            if(drawn) return;
        }
    }
    if(actor.actor_class==5 && placed_turret_rotating(placed_turret_row(actor.steering.type)) &&
       actor.ground_turret[0].initialized && tree!=world_.shape_trees.end() && hierarchy!=world_.hierarchies.end()) {
        const auto& state=actor.ground_turret[0];const int elapsed=std::max(0,clock-state.last);
        const int yaw=std::int16_t(state.yaw+state.yaw_rate*elapsed),pitch=std::int16_t(state.pitch+state.pitch_rate*elapsed);
        const auto tilt=steering::euler(space_math_,0,pitch,0);
        const auto poses=hierarchy_pose(hierarchy->second,
            {{0x10023,steering::heading_matrix(space_math_,yaw)},{0x10026,tilt},{0x10024,tilt}});
        bool drawn=false;
        //8001f2a8 retains SHP at+28 and the third-word HRC name at+30.
        //The fifth SRT word is an auxiliary name, not a visibility switch.
        for(const auto& binding:tree->second) {
            const auto pose=poses.find(binding.node);const auto part=world_.models.find(actor.presentation_model && binding.shape==actor.model?actor.presentation_model:binding.shape);
            if(pose==poses.end() || part==world_.models.end() || part->second.vertices.empty())continue;
            glPushMatrix();apply_space_transform({{double(pose->second.position[0]),double(pose->second.position[1]),
                double(pose->second.position[2])},pose->second.basis,{}});mesh(part->second);glPopMatrix();drawn=true;
        }
        if(drawn)return;
    }
    const int posed_model=actor.actor_class==4 && (actor.model==3933 || actor.model==3942)
        ?actor.infantry.model(actor.model):actor.presentation_model?actor.presentation_model:actor.model;
    const auto model=world_.models.find(posed_model);
    if(model!=world_.models.end()) mesh(model->second);
    const auto ground_specs=ground_turrets(actor.steering.type,actor.steering.profile_flags,&space_math_,actor.hierarchy);
    for(int index=0;index<2;++index) {
        const auto& state=actor.ground_turret[index];const auto& spec=ground_specs[index];
        if(!state.initialized || !spec.row)continue;
        const auto tree=world_.shape_trees.find(spec.tree);const auto nodes=world_.hierarchies.find(spec.hierarchy);
        if(tree==world_.shape_trees.end() || nodes==world_.hierarchies.end())continue;
        const int elapsed=std::max(0,clock-state.last);
        const int yaw=std::int16_t(state.yaw+state.yaw_rate*elapsed);
        const int pitch=spec.rotating()?std::int16_t(state.pitch+state.pitch_rate*elapsed):state.body_pitch;
        const auto tilt=steering::euler(space_math_,0,pitch,0);
        const auto poses=spec.rotating()?hierarchy_pose(nodes->second,
            {{0x10023,steering::heading_matrix(space_math_,yaw)},{0x10026,tilt},{0x10024,tilt}}):hierarchy_pose(nodes->second);
        glPushMatrix();glTranslated(spec.attachment[0],spec.attachment[1],spec.attachment[2]);
        if(!spec.rotating())apply_space_transform({{},tilt,{}});
        for(const auto& binding:tree->second) {
            const auto pose=poses.find(binding.node);const auto part=world_.models.find(binding.shape);
            if(binding.transform || pose==poses.end() || part==world_.models.end() || part->second.vertices.empty())continue;
            glPushMatrix();apply_space_transform({{double(pose->second.position[0]),double(pose->second.position[1]),
                double(pose->second.position[2])},pose->second.basis,{}});mesh(part->second);glPopMatrix();
        }
        glPopMatrix();
    }
    if(actor.turret_initialized && actor.steering.type==133) {
        // The TRUCK's turret is a separately constructed child, not a binding
        // in the truck SRT. MAING row8 uses HRC2682/SRT2683 (three solid parts).
        const auto child_tree=world_.shape_trees.find(2683);
        const auto child_nodes=world_.hierarchies.find(2682);
        if(child_tree!=world_.shape_trees.end() && child_nodes!=world_.hierarchies.end()) {
            const auto& turret=actor.paired_turret;
            const int elapsed=std::max(0,clock-actor.last_turret_clock);
            const int yaw=std::int16_t(turret.yaw+turret.yaw_rate*elapsed);
            const int pitch=std::int16_t(turret.pitch+turret.pitch_rate*elapsed);
            const auto aim=steering::euler(space_math_,0,pitch,0);
            const auto poses=hierarchy_pose(child_nodes->second,
                {{0x10023,steering::heading_matrix(space_math_,yaw)},{0x10026,aim},{0x10024,aim}});
            for(const auto& binding:child_tree->second) {
                const auto pose=poses.find(binding.node);
                const auto part=world_.models.find(binding.shape);
                if(pose==poses.end() || part==world_.models.end() || part->second.vertices.empty())continue;
                glPushMatrix();
                apply_space_transform({{double(pose->second.position[0]),double(pose->second.position[1]),
                    double(pose->second.position[2])},pose->second.basis,{}});
                mesh(part->second);glPopMatrix();
            }
        }
    }
}

// The flash of the Havoc's and Venom's cannon, at every level, and at low and higher the glow and plumes of their engines
// (player_jets.hpp, docs/WEAPON-EFFECTS.md#jets), in the axes of the craft as it is drawn.
void Renderer::player_jets(const Panel& p,PlayerVehicle vehicle,const GLdouble pose[16]) const {
    const auto& j=p.restored.jets;
    if((vehicle!=PlayerVehicle::havoc && vehicle!=PlayerVehicle::venom) || !j.shown(pal_clock(p.elapsed_fields)))return;
    if(using_motion_)scene_shader_->motion_view(nullptr,2);   // sharp with its craft
    glPushMatrix();glLoadMatrixd(pose);
    const auto sprite=[&](int model,int scale,bool facing,const double at[3]) {
        const auto found=world_.models.find(model);if(found==world_.models.end())return;
        glPushMatrix();
        if(facing) {
            double eye[3];for(int r=0;r<3;++r)eye[r]=pose[r]*at[0]+pose[4+r]*at[1]+pose[8+r]*at[2]+pose[12+r];
            glLoadIdentity();glTranslated(eye[0],eye[1],eye[2]);
        } else glTranslated(at[0],at[1],at[2]);
        glScaled(scale/256.,scale/256.,scale/256.);
        scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);glDepthMask(GL_FALSE);
        mesh(found->second);
        glDepthMask(GL_TRUE);scene_gl::disable(GL_BLEND);glPopMatrix();
    };
    if(remaster_.jets_ready()) {
        const auto& at=vehicle==PlayerVehicle::venom?VENOM_JETS:HAVOC_JETS;
        const double ms=(double(j.clock)-present_lag_*20.8)/1.04;
        const double turn=(j.rotor+(j.rotor_before-j.rotor)*present_lag_)*6.283185307179586/65536.,c=std::cos(turn),s=std::sin(turn);
        const double axis[3]={0,s,-c};const auto plume=j.pod.at(j.clock);
        for(int k=0;k<2;++k) {
            const double root[3]={k?-at.pod[0]:at.pod[0],at.pod[1]+s*at.tip,at.pod[2]-c*at.tip};
            const GLdouble pod[16]={1,0,0,0, 0,c,s,0, 0,-s,c,0, root[0],root[1],root[2],1};
            glPushMatrix();glMultMatrixd(pod);
            const bool glow=remaster_.engine_jet(ENGINE_GLOW_SHAPE,j.glow[k],152,0xe0000000u+unsigned(k),0,1u|8u);   // orb and nozzle
            glPopMatrix();
            if(!glow)sprite(ENGINE_GLOW_SHAPE,j.glow[k],true,root);
            remaster_.jet_plume(root,axis,plume,false,std::uint32_t(k),ms);
        }
        const double back[3]={0,0,-1};
        if(at.middle)remaster_.jet_plume(at.middle_at,back,j.middle.at(j.clock),true,2,ms);
    }
    if(j.flash) {
        const double muzzle[3]={double(j.muzzle[0]),double(j.muzzle[1]),double(j.muzzle[2])};
        if(!remaster_.muzzle_flash(muzzle,j.flash_scale,j.shot))sprite(MUZZLE_FLASH_SHAPE,j.flash_scale,false,muzzle);
    }
    glPopMatrix();
    if(using_motion_){remaster_.fire_cards_flush();motion_world();}
}

void Renderer::craft_glows(const MissionActor& actor,const std::array<int,4>& scales,unsigned clock) const {
    const auto tree=world_.shape_trees.find(actor.shape_tree);
    const auto hierarchy=world_.hierarchies.find(actor.hierarchy);
    if(tree==world_.shape_trees.end() || hierarchy==world_.hierarchies.end())return;
    const auto poses=hierarchy_pose(hierarchy->second);
    GLdouble view[16];glGetDoublev(GL_MODELVIEW_MATRIX,view);
    const bool lighting=scene_lighting_;scene_lighting_=false;
    scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);glDepthMask(GL_FALSE);
    for(int slot=0;slot<4 && (actor.special_effects[slot]&31);++slot) {
        const auto glow=craft_glow(actor.special_effects[slot],slot);
        if(!glow.model || !scales[slot])continue;
        const auto binding=std::find_if(tree->second.begin(),tree->second.end(),[&](const auto& b){return b.name==glow.attachment;});
        if(binding==tree->second.end())continue;
        const auto pose=poses.find(binding->node);
        const auto model=world_.models.find(glow.model);
        if(pose==poses.end() || model==world_.models.end())continue;
        GLdouble eye[3]{};
        for(int row=0;row<3;++row) {
            eye[row]=view[12+row];
            for(int col=0;col<3;++col)eye[row]+=view[col*4+row]*pose->second.position[col];
        }
        // [Graphics] Effects = low: an engine halo (kind 1 or 4) as the first game's engine jet, along the
        // node's own -z (its basis: the Proto Venom's nodes tilt 21 degrees), at the halo's size and unscaled
        // by the craft as the halo is (docs/WEAPON-EFFECTS.md#engines). Kind 8 (the beacons) stays the original.
        if(remaster_.enabled() && glow.blank_start<0) {
            GLdouble placed[16]{};
            for(int col=0;col<3;++col) {
                double length=0;
                for(int row=0;row<3;++row) {
                    double v=0;
                    for(int k=0;k<3;++k)v+=view[k*4+row]*pose->second.basis[col*3+k]/16384.;
                    placed[col*4+row]=v;length+=v*v;
                }
                length=std::sqrt(length);
                if(length>1e-9)for(int row=0;row<3;++row)placed[col*4+row]/=length;
            }
            for(int row=0;row<3;++row)placed[12+row]=eye[row];
            placed[15]=1;
            const std::uint32_t seed=std::uint32_t(actor.id)*4u+std::uint32_t(slot);
            glPushMatrix();glLoadMatrixd(placed);
            remaster_.engine_run_begin();   // the craft's jets share one setting of the additive state (rung 1)
            const bool jet=remaster_.engine_jet(glow.model,scales[slot],glow.maximum,seed,actor.model);
            glPopMatrix();
            if(jet)continue;
        }
        if(remaster_.engine_run_end())scene_gl::enable(GL_BLEND),scene_gl::blend_func(GL_ONE,GL_ONE),glDepthMask(GL_FALSE);
        glPushMatrix();glLoadIdentity();glTranslated(eye[0],eye[1],eye[2]);
        const double scale=scales[slot]/256.;glScaled(scale,scale,scale);
        mesh(model->second);glPopMatrix();
        // [Graphics] Effects = medium: a beacon that is drawn lights what is round its craft
        // (docs/WEAPON-EFFECTS.md#beacons); the lamp itself stays the original.
        if(glow.blank_start>=0) {
            const float up[3]={float(view[4]),float(view[5]),float(view[6])};
            remaster_.beacon_note(std::uint32_t(actor.id),slot,glow.model,scales[slot],glow.maximum,double(clock),float(present_lag_),eye,up);
        }
    }
    remaster_.engine_run_end();
    glDepthMask(GL_TRUE);scene_gl::disable(GL_BLEND);scene_lighting_=lighting;
}

void Renderer::gate_field(const WorldRegion& region,int index,const CollisionData& collision,Vec3 eye,int range) const {
    // All 116 PAL urban regions use SHP 2267. Its four companion shapes form the gate edge and closure.
    const int low[]{int(region.play_bounds.min.x),0,int(region.play_bounds.min.z)};
    const int high[]{int(region.play_bounds.max.x),int(region.play_bounds.max.y),int(region.play_bounds.max.z)};
    const CollisionVector camera{int(eye.x),int(eye.y),int(eye.z)};
    auto centre=[](int coordinate){return (coordinate&~131071)+65536;};
    // The PAL draws walls, closed gates and the lid within 131072 units, the
    // projection's far plane. A longer [Camera] ViewDepth widens that range
    // and the number of 131072-unit tiles around the camera; tiles beyond the
    // dome, where field_cell draws nothing, are skipped.
    const int tiles=(range+131071)/131072;
    const bool wide=tiles>1;
    // Intersect the camera's tile grid with the dome before iterating it.
    // Coordinates on either side of zero use the same aligned tile centres.
    constexpr int tile_size=131072;
    auto tile_offsets=[&](int origin,int lower,int upper) {
        const int first=int(std::ceil((double(lower)-origin)/tile_size));
        const int last=int(std::floor((double(upper)-origin)/tile_size));
        return std::pair{std::max(-tiles,first),std::min(tiles,last)};
    };
    const std::pair pal_offsets{-tiles,tiles};
    const int middle_y=centre(camera[1]);
    const auto heights=wide?tile_offsets(middle_y,-tile_size,high[1]+tile_size):pal_offsets;
    const bool lighting=scene_lighting_;
    scene_lighting_=false;
    for(int side=0;side<4;++side) {
        const int normal=(side&1)?0:2,axis=2-normal;
        const int plane=side<2?high[normal]:low[normal];
        const int distance=side<2?plane-camera[normal]:camera[normal]-plane;
        if(distance>=range)continue;
        auto draw=[&](int model,int tangent,int y) {
            glPushMatrix();
            glTranslated(normal==0?plane:tangent,y,normal==2?plane:tangent);
            glRotated(side*90,0,1,0);
            mesh(world_.models.at(model));
            glPopMatrix();
        };
        std::vector<const CollisionGate*> openings;
        for(const auto& gate:collision.gates) {
            if(gate.source!=index || gate.yaw!=side*16384)continue;
            if(gate.open) {openings.push_back(&gate);continue;}
            CollisionVector delta=gate.position;
            delta[1]=gate.raw_height();
            for(int k=0;k<3;++k)delta[k]-=camera[k];
            if(light_distance(delta)>=range)continue;
            draw(2267,gate.position[axis],gate.raw_height()+0x5800);
            if(!(gate.raw_height()&2))draw(2271,gate.position[axis],gate.raw_height()+0x2ce7);
        }
        if(distance<=0)continue;
        // At the PAL range the nine neighbouring coarse tiles cover the camera's 110000-unit draw range.
        // Offscreen candidates are clipped by the active projection.
        const int middle=centre(camera[axis]);
        const auto tangents=wide?tile_offsets(middle,low[axis]-tile_size,high[axis]+tile_size):pal_offsets;
        for(int dx=tangents.first;dx<=tangents.second;++dx)for(int dy=heights.first;dy<=heights.second;++dy) {
            const int tangent=middle+dx*tile_size;
            const int height=middle_y+dy*tile_size;
            const auto gate=std::find_if(openings.begin(),openings.end(),[&](const auto* g) {
                return std::abs(tangent-g->position[axis])<0x16ccf &&
                       std::abs(height-(g->raw_height()+0x2ce7))<0x154e7;
            });
            field_cell(tangent,height,high[1],low[axis],high[axis],
                       gate==openings.end()?nullptr:*gate,axis,draw);
        }
    }
    const int to_lid=high[1]-camera[1];
    if(to_lid>0 && to_lid<range) {
        const int middle_x=centre(camera[0]),middle_z=centre(camera[2]);
        const auto xs=tile_offsets(middle_x,low[0]+1,high[0]-1);
        const auto zs=tile_offsets(middle_z,low[2]+1,high[2]-1);
        for(int dx=xs.first;dx<=xs.second;++dx)for(int dz=zs.first;dz<=zs.second;++dz) {
            const int x=middle_x+dx*tile_size,z=middle_z+dz*tile_size;
            for(int tx:{x-32768,x+32768})for(int tz:{z-32768,z+32768}) {
                glPushMatrix();glTranslated(tx,high[1],tz);glRotated(90,1,0,0);
                mesh(world_.models.at(2267));glPopMatrix();
            }
        }
    }
    scene_lighting_=lighting;
}

SceneView scene_view(const Flight& flight,bool external,const std::optional<CameraView>& scripted,int shake_yaw,int shake_pitch) {
    if(scripted) {
        const auto& b=scripted->basis;
        return {scripted->eye,std::atan2(b[6],b[8]),std::atan2(b[7],std::hypot(b[6],b[8])),0};
    }
    constexpr double angle=6.283185307179586/65536;
    return player_camera(flight,external,shake_yaw*angle,-shake_pitch*angle);
}

bool Renderer::prepare_motion() {
    if(!target_ || !scene_shader_ || !scene_shader_->features().motion) {
        static bool logged=false;
        if(!logged)std::fprintf(stderr,"[graphics] Remastered flight blur needs OpenGL 3.0 with GLSL 1.30 motion "
                                       "vectors, which this context lacks; flight is drawn without blur\n");
        logged=true;
        return false;
    }
    int w,h;SDL_GL_GetDrawableSize(window_,&w,&h);
    return target_->prepare_motion(w,h);
}
namespace {
SceneView shutter_camera(const Flight& flight,const Panel& p) {
    const auto& shake=p.camera_shake.active?p.camera_shake:p.wide_shake;
    return scene_view(flight,p.external,{},shake.yaw,shake.pitch);
}

}
MotionPose Renderer::actor_motion(const MissionActor& a,const Flight* player) const {
    const auto pos=player?player->position:a.position;
    if(a.asteroid_pose)return {pos,MotionRotation::basis(*a.asteroid_pose)};
    if(!player && (a.steering.active || a.steering.crash.active))return {pos,MotionRotation::basis(a.steering.orientation)};
    if(player && player->raptor.started)return {pos,MotionRotation::basis(player->raptor.body(space_math_))};
    if(player && player->inventory.vehicle==PlayerVehicle::corsair && player->corsair.started)
        return {pos,MotionRotation::basis(player->corsair.basis)};
    return {pos,player?MotionRotation::body(player->yaw,player->pitch,player->roll):MotionRotation::body(a.yaw)};
}
void Renderer::record_shutter_open(const Scenario& sc,const Flight& f,const Panel& p) {
    motion_.past=shutter_camera(f,p);
    motion_.past_eye=MotionRotation::eye(motion_.past.yaw,motion_.past.pitch,motion_.past.roll);
    auto& objects=motion_.objects;objects.clear();
    for(const auto& a:sc.actors)if(a.active)objects.emplace(&a,actor_motion(a,a.id==sc.player_id?&f:nullptr));
    for(const auto& c:sc.civilians.slots)if(c.road.active)
        objects.emplace(&c,MotionPose{point(c.road.position),MotionRotation::body(c.road.yaw*6.283185307179586/65536)});
    for(const auto& shot:f.projectiles)objects.emplace(&shot,MotionPose{shot.position});
    for(const auto& shot:sc.rounds())objects.emplace(&shot,MotionPose{shot.position});
    for(const auto* list:{&p.effects,&p.wide_effects})for(const auto& e:*list)
        objects.emplace(&e,MotionPose{e.origin,e.use_basis?MotionRotation::basis(e.basis):MotionRotation{}});
    for(const auto* list:{&p.fragments,&p.wide_fragments})for(const auto& e:*list)
        objects.emplace(&e,MotionPose{e.origin(),MotionRotation::basis(e.basis)});
    if(p.debris)for(const auto& d:*p.debris)if(d.visible)
        objects.emplace(&d,MotionPose{point(d.position),MotionRotation::basis(d.matrix)});
    if(p.asteroids)for(const auto& a:*p.asteroids)
        objects.emplace(&a,MotionPose{point(a.position),MotionRotation::basis(a.basis)});
}
void Renderer::motion_frame(const Scenario& sc,const Flight& f,const Panel& p,float rotation_share,const SDL_Point* cursor) {
    motion_.now=shutter_camera(f,p);
    motion_.now_eye=MotionRotation::eye(motion_.now.yaw,motion_.now.pitch,motion_.now.roll);
    // The camera keeps its whole movement but only part of its turn, so a
    // turn reads as a gentle sweep while speed still streaks the city.
    const auto past=MotionRotation::eye(motion_.past.yaw,motion_.past.pitch,motion_.past.roll);
    motion_.past_eye=MotionRotation::partial(motion_.now_eye,past,std::clamp(double(rotation_share),0.,1.));
    motion_.world=motion_.transform({},{});
    using_motion_=true;
    struct Reset {bool& active;~Reset(){active=false;}} reset{using_motion_};
    frame(sc,f,p,cursor);
}
// Drivers finish compiling the motion-vector variants of the scene, gather
// and reduction shaders when they are first drawn. Draw one such frame while
// the mission loads, so the first flight frame does not stall. Nothing of it
// is kept: the next exposure records its own shutter and starts a new history.
void Renderer::warm_motion(const Scenario& sc,const Flight& f,const Panel& p) {
    if(!prepare_motion())return;
    record_shutter_open(sc,f,p);
    motion_frame(sc,f,p,1.f,nullptr);
}
void Renderer::motion_world() const {
    if(using_motion_){object_motion_=motion_.world;scene_shader_->motion_view(object_motion_.data(),1);}
}
void Renderer::motion_object(const void* key,const MotionPose& current) const {
    const auto it=motion_.objects.find(key);
    object_motion_=motion_.world;
    if(it!=motion_.objects.end()) {
        const auto& old=it->second;
        if(old.position.x!=current.position.x || old.position.y!=current.position.y ||
           old.position.z!=current.position.z || old.rotation.m!=current.rotation.m)
            object_motion_=motion_.transform(old,current);
    }
    scene_shader_->motion_view(object_motion_.data(),1);
}
void Renderer::scene(const Scenario& scenario,const Flight& flight,const Panel& p) const {
    shadow_collect_=shadow_only_=transparent_replay_=false;
    shadow_owner_=0;shadow_category_=0;shadow_effects_.clear();
    // [Graphics] Effects = medium: with lights to cast, the blended world
    // draws wait until the light pass has lit the opaque world, as they wait
    // for the stencil shadows (docs/WEAPON-EFFECTS.md#cast-light).
    defer_blended_=remaster_.lights_pending() && target_ && target_->cast_light_on();
    const auto scripted=scenario.scriptedView();
    // The presentation-only side-area shake applies when the original one is idle.
    const auto& shake=p.camera_shake.active ? p.camera_shake : p.wide_shake;
    // Debug tools: a free or spectator camera replaces the view (presentation only).
    const auto [eye,yaw,pitch,roll]=p.camera ? *p.camera : scene_view(flight,p.external,scripted,shake.yaw,shake.pitch);
    const auto* basis=scripted && !p.camera ? &scripted->basis : nullptr;
    std::size_t draw_region=p.world_region;
    if(scripted && world_.sky.stars.empty()) {
        // MAING 80098c5c selects the first inclusive interior; unmatched positions use dome zero.
        draw_region=0;
        for(std::size_t i=0;i<world_.regions.size();++i) {
            const auto& box=world_.regions[i].play_bounds;
            if(eye.x>=box.min.x && eye.x<=box.max.x && eye.z>=box.min.z && eye.z<=box.max.z) {
                draw_region=i;break;
            }
        }
    }
    // Use the region selected by the movie camera or flight, including
    // after a gate transition. The orbital pass has its own projection.
    const auto& depth=dome_ranges_.empty()?view_range_:dome_ranges_.at(draw_region);
    lamp_clock_=&p.city_lamps;
    scene_lighting_=false;model_local_={};model_local_extra_={};scene_points_.clear();
    for(const auto* lights:{&p.lights,&p.wide_lights})for(const auto& source:*lights) {
        const auto light=source.light(pal_clock(p.elapsed_fields));
        if(light.radius>0)scene_points_.push_back({{int(source.position.x),int(source.position.y),int(source.position.z)},light});
    }
    if(world_.sky.stars.empty()) {
        auto add_light=[&](Vec3 pos,CraftLight light) {
            if(light.radius)scene_points_.push_back({{int(pos.x)+200,int(pos.y)+200,int(pos.z)+200},light});
        };
        for(const auto& shot:flight.projectiles)
            if(shot.weapon==FlightWeapon::missile)add_light(shot.position,urban_missile_light(shot.type,shot.phase));
        for(const auto& shot:scenario.rounds())
            if(shot.weapon==FlightWeapon::missile)add_light(shot.position,urban_missile_light(shot.type,shot.phase));
    }
    const auto projectile_light_end=scene_points_.size();
    if(world_.sky.stars.empty()) {
        // The city receives craft lights through its placed-instance list. Actors exclude their own light below.
        for(const auto& actor:scenario.actors)
            if(actor.active && (!actor.destroyed || actor.death_until) && actor.engine_light.radius &&
               (actor.id!=scenario.player_id || scenario.cinematic))
                scene_points_.push_back({{int(actor.position.x)+200,int(actor.position.y)+200,int(actor.position.z)+200},actor.engine_light});
    }
    if(using_motion_) {
        glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
        if(world_.sky.stars.empty())urban_projection(layout_.extend,fov_,depth.far_plane,512);
        else space_projection(layout_.extend,fov_);
        float projection[16];glGetFloatv(GL_PROJECTION_MATRIX,projection);glPopMatrix();glMatrixMode(GL_MODELVIEW);
        scene_shader_->motion_sky(motion_.world.data(),projection);
    }
    using frame_parts::Part;
    if (!world_.sky.stars.empty()) {
        if(!frame_parts::skip(Part::sky))space_environment(eye,yaw,pitch,roll,p.debris,p.asteroids,basis,&p.space_dust);
        frame_parts::mark(Part::sky);
        // GP3DSP's actor path has the same fixed ambient/sun as its static
        // variants, two point rows, and no urban camera-relative fill.
        scene_lighting_=true;ambient_={40,40,40};sun_={255,255,255};model_fill_={};
    } else {
        glDisable(GL_DEPTH_TEST);
        scene_gl::disable(GL_TEXTURE_2D);
        scene_gl::disable(GL_BLEND);
        scene_gl::disable(GL_FOG);
        // GP3DGR 800c8b40: authored dome RGB, 200-pixel gradient,
        // altitude fade and the initial movie sky suppression.
        // Widescreen extends the 320-column canvas symmetrically (Hor+).
        const double extend=layout_.extend, canvas_left=160-160*extend, canvas_right=160+160*extend;
        glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(canvas_left,canvas_right,252,0,-1,1);
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();
        // [Graphics] Haze: off draws no gradient; atmospheric draws the haze
        // of empty sky after the camera is set (below) instead.
        const bool sky_shown=!scenario.cinematic || pal_clock(p.elapsed_fields)>=10501u;
        if(sky_shown && haze_==display::Haze::original && !frame_parts::skip(Part::sky)) {
            int pitch_angle=int(std::lround(pitch*65536/(2*3.14159265358979323846)));
            if(basis) {
                const auto horizontal=space_math_.polar((*basis)[8],(*basis)[6]).radius;
                pitch_angle=std::int16_t(space_math_.polar(horizontal,(*basis)[7]).angle);
            }
            const int roll_angle=int(std::lround(roll*65536/(2*3.14159265358979323846)));
            const auto sky=urban_sky(space_math_,pitch_angle,roll_angle,int(eye.y),
                                     world_.regions.at(draw_region).sky_colour);
            // Original integer edges at columns 0 and 320; a wider FOV evaluates
            // the same rules with its scale (urban_sky_column).
            double top_left=sky.top_left,top_right=sky.top_right,bottom_left=sky.bottom_left,bottom_right=sky.bottom_right;
            if(fov_>1) {
                const auto a=urban_sky_column(space_math_,pitch_angle,roll_angle,0,fov_);
                const auto b=urban_sky_column(space_math_,pitch_angle,roll_angle,320,fov_);
                top_left=a.top;bottom_left=a.bottom;top_right=b.top;bottom_right=b.bottom;
            }
            glBegin(GL_QUADS);
            glColor3ub(sky.colour[0],sky.colour[1],sky.colour[2]);
            glVertex2d(0,top_left);glVertex2d(320,top_right);
            glColor3ub(0,0,0);
            glVertex2d(320,bottom_right);glVertex2d(0,bottom_left);
            glEnd();
            if(extend>1) {
                // Continue the same horizon edges beyond the original columns.
                const auto left=urban_sky_column(space_math_,pitch_angle,roll_angle,canvas_left,fov_);
                const auto right=urban_sky_column(space_math_,pitch_angle,roll_angle,canvas_right,fov_);
                auto top=[&]{glColor3ub(sky.colour[0],sky.colour[1],sky.colour[2]);};
                auto bottom=[]{glColor3ub(0,0,0);};
                glBegin(GL_QUADS);
                top();glVertex2d(canvas_left,left.top);glVertex2d(0,top_left);
                bottom();glVertex2d(0,bottom_left);glVertex2d(canvas_left,left.bottom);
                top();glVertex2d(320,top_right);glVertex2d(canvas_right,right.top);
                bottom();glVertex2d(canvas_right,right.bottom);glVertex2d(320,bottom_right);
                glEnd();
            }
        }
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_ALPHA_TEST);
        scene_gl::disable(GL_BLEND);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        // Render the same 4:3 view in square display pixels, including the PAL viewport.
        // Hor+ widens only the horizontal extent; extend is exactly 1 at 4:3.
        // A wider [Camera] FOVDegrees scales the frame about the optical axis (fov_ = 1 is the original).
        // A 32-unit near plane cannot distinguish authored city layers at
        // distance (about 19 units per depth24 step at 100,000). The cockpit
        // has its own cleared depth buffer and restores the close projection.
        urban_projection(extend,fov_,depth.far_plane,512);
        glMatrixMode(GL_MODELVIEW);
        view_camera(eye,yaw,pitch,roll,basis);
        glGetDoublev(GL_MODELVIEW_MATRIX,light_view_.data());
        surface_from(false);
        motion_world();
        scene_lighting_=world_.has_grd_lighting || scenario.cinematic || scenario.lighting().enabled;
        ambient_=scenario.lighting().ambient_at(scenario.lighting_clock());
        sun_=scenario.lighting().sun_at(scenario.lighting_clock());
        const int fill_heading=basis ? -std::int16_t(space_math_.polar((*basis)[8],(*basis)[6]).angle) :
            -int(std::lround(yaw*65536/(2*3.14159265358979323846)));
        model_fill_=model_fill(space_math_,fill_heading,int(eye.y)).direction();
        const GLfloat haze[]={0,0,0,1};
        glFogfv(GL_FOG_COLOR,haze);
        glFogi(GL_FOG_MODE,GL_LINEAR);
        // [Camera] ViewDepth: the PAL 100000..110000, or a longer range that
        // the scene shader measures from the player's craft (view_depth.hpp).
        glFogf(GL_FOG_START,GLfloat(depth.fade));
        glFogf(GL_FOG_END,GLfloat(depth.black));
        const Vec3 anchor=scripted || scenario.cinematic || p.editor_view ? eye : flight.position;
        if(depth.radial) {
            // Scripted views keep the camera as the origin: the craft may be
            // far from a movie camera.
            const auto& m=light_view_;
            double at[3];
            for(int r=0;r<3;++r)at[r]=m[12+r]+m[r]*anchor.x+m[4+r]*anchor.y+m[8+r]*anchor.z;
            scene_gl::fog_anchor(at);
        }
        scene_gl::enable(GL_FOG);
        const auto& region=world_.regions.at(draw_region);
        std::array<float,3> reveal{};
        gp_haze_tuning tuning{};
        if(depth.furthest) {
            const auto& box=region.play_bounds;
            const float walls[]={float(box.min.x-eye.x),float(box.max.x-eye.x),float(box.min.z-eye.z),float(box.max.z-eye.z)};
            tuning=gp_haze_tune(8388608,depth.footprint,haze_==display::Haze::atmospheric,1,GP_HAZE_TAU_LAYER,GP_HAZE_TAU_VEIL);
            scene_shader_->dome(light_view_.data(),walls,float(box.max.y-eye.y),float(tuning.veil));
            if(haze_!=display::Haze::off && sky_shown && !frame_parts::skip(Part::sky))
                gp_haze_reveal_coefficients(depth.footprint,box.max.y,GP_HAZE_REVEAL_NEAR,GP_HAZE_REVEAL_FAR,GP_HAZE_REVEAL_ROOF,reveal.data());
        }
        if(haze_==display::Haze::atmospheric && sky_shown && !frame_parts::skip(Part::sky)) {
            // The first game's world haze (docs/HAZE.md): the dome's authored
            // colour times [Graphics] HazeStrength (213% by default, the first
            // game's 64,0,0 red against the sequel's 30,0,0); density 1/262144 per unit, rising from 40% to 80% of the
            // dome height (play-area top). The horizon is the view range,
            // around the player with a radial range, else around the camera.
            const auto& dome=world_.regions.at(draw_region);
            const auto& m=light_view_;
            const double top=dome.play_bounds.max.y>0 ? dome.play_bounds.max.y : 196608;
            auto& h=haze_frame_;
            for(int k=0;k<3;++k)h.colour[k]=std::min(1.f,dome.sky_colour[k]*float(haze_strength_)/(100*255.f));
            for(int k=0;k<3;++k)h.up[k]=float(m[4+k]);
            h.camera_y=float(eye.y);h.base=float(top*0.4);h.span=float(top*0.4);
            h.density=depth.furthest?float(tuning.density):1.f/262144;
            h.radius=depth.furthest?8388608.f:float(depth.black);
            scene_gl::haze(&h);
            if(!depth.radial) {const double origin[3]{};scene_gl::fog_anchor(origin);}
            // Empty sky: a quad over the whole view, behind everything.
            glPushMatrix();glLoadIdentity();
            glDepthMask(GL_FALSE);glDisable(GL_DEPTH_TEST);
            scene_gl::disable(GL_TEXTURE_2D);scene_gl::disable(GL_BLEND);
            scene_gl::haze_sky(true);
            constexpr double projection=250;
            const double depth=1000,x=160*depth/projection*extend*fov_,low=-124*depth/projection*fov_,high=128*depth/projection*fov_;
            glBegin(GL_QUADS);glVertex3d(-x,low,-depth);glVertex3d(x,low,-depth);glVertex3d(x,high,-depth);glVertex3d(-x,high,-depth);glEnd();
            scene_gl::haze_sky(false);
            glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
            glPopMatrix();
        }
        frame_parts::mark(Part::sky);
        const std::set<CollisionData::PlacementKey>* removed=nullptr;
        if (p.collision) {
            const auto it=p.collision->removed_placements.find(draw_region);
            if(it!=p.collision->removed_placements.end()) removed=&it->second;
        }
        // The surface cannon hits' spikes stand on at Low and Medium.
        if(remaster_.enabled())effects_surface_={&region.geometry,&region.placed_ranges,removed,&world_.textures,&city_visibility_.at(&region.geometry)};
        if(shadows_)shadow_collect_=shadows_->begin(eye,depth.black);
        // Off-camera shadow casters can affect visible pixels: their pass
        // keeps the complete region.
        const std::vector<CityVertexRange>* visible=nullptr;
        const std::vector<CityVertexRange>* field_visible=nullptr;
        // With view culling the city is drawn view-culled during shadow
        // collection too; its whole region is captured separately below.
        if(view_culling_ || !shadow_collect_) {
            std::array<double,16> projection;
            glGetDoublev(GL_PROJECTION_MATRIX,projection.data());
            visible=&city_visibility_.at(&region.geometry).select(light_view_,projection,anchor,
                depth.furthest?depth.far_plane:0);
            // Dome triangles outside the clip volume produce no pixels, and the
            // remaining additive draws keep their order, so pictures are unchanged.
            if(!shadow_collect_ || depth.furthest) {
                const double limit=reveal[0]>0?std::ceil(depth.footprint*GP_HAZE_REVEAL_FAR)+2048:0;
                field_visible=&city_visibility_.at(&region.force_field).select(light_view_,projection,anchor,limit,reveal[2]);
            }
            if(!city_visibility_reported_) {
                std::size_t vertices=0;
                for(const auto& range:*visible)vertices+=range.end-range.first;
                std::cerr<<"[graphics] City visibility: "<<vertices/3<<" of "<<region.geometry.vertices.size()/3
                         <<" static triangles in view bounds before placement and material passes\n";
                city_visibility_reported_=true;
            }
        }
        if(!frame_parts::skip(Part::city)) {
        if(shadow_collect_ && visible) {
            // Shadow receivers and blockers: every opaque range of the region,
            // in the same order as a full draw, without lighting or drawing it.
            capture_only_=true;mesh(region.geometry,nullptr,&region,removed,nullptr,nullptr);capture_only_=false;
            skip_capture_=true;mesh(region.geometry,nullptr,&region,removed,nullptr,visible);skip_capture_=false;
        } else mesh(region.geometry,nullptr,&region,removed,nullptr,visible);
        if(!scenario.placed_replacements.empty()) for(const auto& variant:region.replacements) {
            const auto entry=scenario.placed_replacements.find({int(draw_region),variant.key[0],variant.key[1]});
            if(entry!=scenario.placed_replacements.end() && entry->second==variant.model) mesh(variant.geometry);
        }
        // Bullet holes and burn marks: new contacts are laid, then the soot
        // is multiplied into the opaque city before shadows and cast light.
        if(marks_.on()) {
            auto& f=marks_frame_;
            f.now=double(pal_clock(p.elapsed_fields))-present_lag_*20.8;
            f.region=unsigned(draw_region);f.world=&world_;f.space=!world_.sky.stars.empty();
            f.surface={&region.geometry,&region.placed_ranges,removed,&world_.textures,&city_visibility_.at(&region.geometry)};
            marks_.update(f,p.marks,p.mark_serial);
            marks_.draw_soot(f,light_view_.data(),haze_==display::Haze::atmospheric && sky_shown && !frame_parts::skip(Part::sky)?&haze_frame_:nullptr);
        }
        }
        frame_parts::mark(Part::city);
        auto fields=[this,&p,&region,draw_region,eye,field_visible,depth,reveal,lighting=scene_lighting_] {
        const bool previous=scene_lighting_;scene_lighting_=lighting;
        scene_gl::enable(GL_BLEND);
        scene_gl::blend_func(GL_ONE,GL_ONE);
        glDepthMask(GL_FALSE);
        if(reveal[0]>0)scene_shader_->lattice(reveal.data());
        if(p.collision && !region.gates.empty()) {
            if(!depth.furthest)glFogf(GL_FOG_START,GLfloat(depth.field_fade()));
            gate_field(region,int(draw_region),*p.collision,eye,depth.far_plane);
            glFogf(GL_FOG_START,GLfloat(depth.fade));
        } else mesh(region.force_field,nullptr,nullptr,nullptr,nullptr,field_visible);
        if(reveal[0]>0){const float off[3]{};scene_shader_->lattice(off);}
        glDepthMask(GL_TRUE);
        scene_gl::disable(GL_BLEND);scene_lighting_=previous;
        };
        if(frame_parts::skip(Part::fields)) {}
        else if(shadow_collect_ || defer_blended_)shadow_effects_.push_back(fields);else fields();
        frame_parts::mark(Part::fields);
    }
    for(const auto& s:scenario.civilians.slots) {
        if(!s.road.active || frame_parts::skip(Part::traffic))continue;
        const auto model=world_.models.find(s.model);
        if(model==world_.models.end())continue;
        shadow_owner_=0x100000000ull+std::uint64_t(&s-scenario.civilians.slots.data());shadow_category_=4;
        shadow_origin_={double(s.road.position[0]),double(s.road.position[1]),double(s.road.position[2])};
        glPushMatrix();
        if(using_motion_)motion_object(&s,{point(s.road.position),MotionRotation::body(s.road.yaw*6.283185307179586/65536)});
        glTranslated(s.road.position[0],s.road.position[1],s.road.position[2]);
        glRotated(double(s.road.yaw)*360/65536,0,1,0);
        mesh(model->second);glPopMatrix();
    }
    frame_parts::mark(Part::traffic);
    bool own_pose_shown=false;GLdouble own_pose[16];   // where the player's craft is drawn, for its flash and engines
    for (const auto& actor : scenario.actors) {
        if (!actor.active || (actor.destroyed && !actor.death_until) || frame_parts::skip(Part::craft)) continue;
        const bool hidden=actor.id==scenario.player_id && !p.external && !p.camera && !scripted;
        if(hidden && !shadow_collect_)continue;
        if (actor.actor_class==6 && world_.sky.stars.empty()) {
            const CollisionData::PlacementKey key{int(actor.spawn.x)>>7,int(actor.spawn.z)>>7};
            const auto& ranges=world_.regions.at(draw_region).placed_ranges;
            if(std::any_of(ranges.begin(),ranges.end(),[&](const auto& span){return span.key==key;})) continue;
        }
        auto model=world_.models.find(actor.model);
        if (model==world_.models.end()) continue;
        const Vec3 pos=actor.id==scenario.player_id ? flight.position : actor.position;
        shadow_owner_=std::uint64_t(actor.id)+1;
        const bool vehicle=actor.actor_class==1 || actor.actor_class==3 || actor.actor_class==4 || actor.actor_class==5 || actor.actor_class==15;
        shadow_category_=actor.id==scenario.player_id?2:vehicle?3:0;
        shadow_origin_=pos;shadow_only_=hidden;
        // The flight blur ignores the player's own craft, as it ignores the
        // cockpit (motion mode 2): it stays sharp and leaves no trail.
        const bool own_craft=actor.id==scenario.player_id && !scenario.cinematic;
        if(using_motion_) {
            if(own_craft)scene_shader_->motion_view(nullptr,2);
            else motion_object(&actor,actor_motion(actor,actor.id==scenario.player_id?&flight:nullptr));
        }
        const double yaw=actor.id==scenario.player_id ? flight.yaw : actor.yaw;
        glPushMatrix();
        if(actor.asteroid_pose) {
            apply_space_transform({pos,*actor.asteroid_pose,{}});
        } else if((actor.id!=scenario.player_id || scenario.cinematic) &&
           (actor.steering.active || actor.steering.crash.active)) {
            apply_space_transform({pos,actor.steering.orientation,{}});
        } else if(actor.id==scenario.player_id && flight.raptor.started) {
            apply_space_transform({pos,flight.raptor.body(space_math_),{}});
        } else if(actor.id==scenario.player_id && flight.inventory.vehicle==PlayerVehicle::corsair && flight.corsair.started) {
            apply_space_transform({pos,flight.corsair.basis,{}});
        } else {
            glTranslated(pos.x,pos.y,pos.z);
            glRotated(yaw*radians_to_degrees,0,1,0);
            if (actor.id==scenario.player_id) {
                glRotated(-flight.pitch*radians_to_degrees,1,0,0);
                glRotated(-flight.roll*radians_to_degrees,0,0,1);
            }
        }
        std::array<LocalLight,2> local_slots{};
        const bool orbital=!world_.sky.stars.empty();
        for(const auto& source:scenario.actors) {
            if(source.id==actor.id || !source.active || (source.destroyed && !source.death_until) || !source.engine_light.radius)continue;
            if(source.id==scenario.player_id && !scenario.cinematic)continue;
            steering::Vector delta{int(source.position.x)+200-int(actor.position.x),
                int(source.position.y)+200-int(actor.position.y),int(source.position.z)+200-int(actor.position.z)};
            select_local_light(local_slots,local_light(delta,source.engine_light,orbital));
        }
        for(std::size_t i=0;i<projectile_light_end;++i) {
            const auto& source=scene_points_[i];
            const steering::Vector delta{source.first[0]-int(pos.x),source.first[1]-int(pos.y),source.first[2]-int(pos.z)};
            select_local_light(local_slots,local_light(delta,source.second,orbital));
        }
        model_local_=local_slots[0];model_local_extra_=orbital?local_slots[1]:LocalLight{};
        if(actor.asteroid_tint) {
            const double scale=actor.drawable_scale/256.;
            glScaled(scale,scale,scale);
            asteroid_tint_=actor.asteroid_tint;
        }
        actor_mesh(actor,actor.id==scenario.player_id && !scenario.cinematic ? &flight : nullptr,int(scenario.source_clock()));
        asteroid_tint_=0;
        const auto glows=p.craft_glow_scales.find(actor.id);
        if(glows!=p.craft_glow_scales.end() && !hidden) {
            std::array<double,16> pose;glGetDoublev(GL_MODELVIEW_MATRIX,pose.data());
            auto glow=[this,&actor,scales=glows->second,pose,movement=object_motion_,own_craft,clock=pal_clock(p.elapsed_fields)] {
                if(using_motion_)scene_shader_->motion_view(own_craft?nullptr:movement.data(),own_craft?2:1);
                glPushMatrix();glLoadMatrixd(pose.data());craft_glows(actor,scales,clock);glPopMatrix();
            };
            if(shadow_collect_ || defer_blended_)shadow_effects_.push_back(glow);else glow();
        }
        if(own_craft && !hidden){own_pose_shown=true;glGetDoublev(GL_MODELVIEW_MATRIX,own_pose);}
        shadow_only_=false;
        glPopMatrix();
    }
    model_local_={};model_local_extra_={};
    frame_parts::mark(Part::craft);
    for(const auto* fragments:{&p.fragments,&p.wide_fragments})for(const auto& fragment:*fragments) {
        if(frame_parts::skip(Part::fragments))break;
        const WorldMesh* geometry=nullptr;
        if(fragment.whole) {
            const auto model=world_.models.find(fragment.model);
            if(model!=world_.models.end())geometry=&model->second;
        } else {
            const auto model=world_.fragments.find(fragment.model);
            if(model!=world_.fragments.end()) {
                const auto part=model->second.find(fragment.key);
                if(part!=model->second.end())geometry=&part->second.mesh;
            }
        }
        if(!geometry)continue;
        std::array<LocalLight,2> local_slots{};
        const auto pos=fragment.origin();
        const bool orbital=!world_.sky.stars.empty();
        for(const auto* lights:{&p.lights,&p.wide_lights})for(const auto& source:*lights) {
            const steering::Vector delta{int(source.position.x)-int(pos.x),int(source.position.y)-int(pos.y),int(source.position.z)-int(pos.z)};
            select_local_light(local_slots,local_light(delta,source.light(pal_clock(p.elapsed_fields)),orbital));
        }
        model_local_=local_slots[0];model_local_extra_=orbital?local_slots[1]:LocalLight{};
        shadow_owner_=0x200000000ull+std::uint64_t(&fragment-fragments->data())+(fragments==&p.wide_fragments?0x10000000ull:0);
        shadow_category_=5;shadow_origin_=pos;
        if(using_motion_)motion_object(&fragment,{pos,MotionRotation::basis(fragment.basis)});
        glPushMatrix();apply_space_transform({pos,fragment.basis,{}});
        mesh(*geometry);glPopMatrix();
    }
    model_local_={};model_local_extra_={};
    shadow_owner_=0;shadow_category_=0;
    if(shadow_collect_ || defer_blended_) {
        if(shadow_collect_){shadow_collect_=false;shadows_->finish();}
        if(defer_blended_) {
            defer_blended_=false;
            // The last frame's effect lights, moved on to now, over the opaque world.
            GLdouble view[16],projection[16];GLint viewport[4];
            glGetDoublev(GL_MODELVIEW_MATRIX,view);glGetDoublev(GL_PROJECTION_MATRIX,projection);glGetIntegerv(GL_VIEWPORT,viewport);
            RemasterEffects::CastLight lights[RemasterEffects::CAST_LIGHTS];int area[4];
            const unsigned n=remaster_.cast_lights(double(pal_clock(p.elapsed_fields))-present_lag_*20.8,view,projection,viewport,lights,area);
            if(n) {
                float position[RemasterEffects::CAST_LIGHTS][4],colour[RemasterEffects::CAST_LIGHTS][3];
                for(unsigned i=0;i<n;++i)for(int k=0;k<4;++k){position[i][k]=lights[i].position[k];if(k<3)colour[i][k]=lights[i].colour[k];}
                const float lens[4]={float(projection[0]),float(projection[5]),float(projection[8]),float(projection[9])};
                const float planes[2]={float(projection[14]/(projection[10]-1.)),float(projection[14]/(projection[10]+1.))};
                target_->cast_light(lens,planes,viewport,area,position,colour,n);
            }
        }
        const bool lighting=scene_lighting_;scene_lighting_=false;
        motion_world();
        for(const auto& draw:shadow_effects_)draw();
        shadow_effects_.clear();scene_lighting_=lighting;
    }
    frame_parts::mark(Part::fragments);
    scene_gl::disable(GL_FOG);
    scene_gl::disable(GL_TEXTURE_2D);
    scene_lighting_=false;
    motion_world();
    auto projectile_mesh=[&](Vec3 pos,Vec3 velocity,ProjectileVisual visual,const steering::Matrix* launch=nullptr) {
        const auto found=world_.models.find(visual.model);
        if(found==world_.models.end())return false;
        const double speed=std::sqrt(velocity.x*velocity.x+velocity.y*velocity.y+velocity.z*velocity.z);
        if(!speed && !launch)return false;
        auto basis=speed?steering::direction_basis(space_math_,
            {int(velocity.x*16384/speed),int(velocity.y*16384/speed),int(velocity.z*16384/speed)}):steering::Matrix{};
        if(launch && std::any_of(launch->begin(),launch->end(),[](auto v){return v!=0;}))basis=*launch;
        glPushMatrix();apply_space_transform({pos,basis,{}});
        const double scale=visual.scale/256.;
        glScaled(scale,scale,scale);
        if(visual.tint && found->second.override_shades.size()==found->second.vertices.size()) {
            std::vector<std::array<float,3>> colours;
            for(auto shade:found->second.override_shades)colours.push_back(projectile_tint(visual.tint,shade));
            mesh(found->second,&colours);
        } else mesh(found->second);
        glPopMatrix();
        return true;
    };
    GLdouble projectile_view[16];glGetDoublev(GL_MODELVIEW_MATRIX,projectile_view);
    // [Graphics] Effects = low: the clock at the presented moment (docs/WEAPON-EFFECTS.md).
    remaster_.set_space(!world_.sky.stars.empty());   // as session.cpp's collision_.space
    remaster_.begin(double(pal_clock(p.elapsed_fields))-present_lag_*20.8,projectile_view);
    if(own_pose_shown)player_jets(p,flight.inventory.vehicle,own_pose);
    // A missile's engine glow as the first game's flame, along the missile's
    // own axes. The spinning stars (HKR, Helix, Harbinger, Mortar) are remaster_star()'s.
    // The Corsair Starburst's (missile 19) are tinted by their lock: tinted_flame() (docs/WEAPON-EFFECTS.md#tints).
    auto remaster_flame=[&](const auto& shot,Vec3 tail,MissileHalo halo,unsigned tint,int lock=0) {
        const bool tinted=shot.type==19 && tint;
        if(!remaster_.enabled() || (tint && !tinted))return false;
        const double speed=std::sqrt(shot.velocity.x*shot.velocity.x+shot.velocity.y*shot.velocity.y+shot.velocity.z*shot.velocity.z);
        steering::Matrix basis{};
        if(std::any_of(shot.launch_pose.begin(),shot.launch_pose.end(),[](auto v){return v!=0;}))basis=shot.launch_pose;
        else if(speed)basis=steering::direction_basis(space_math_,{int(shot.velocity.x*16384/speed),
            int(shot.velocity.y*16384/speed),int(shot.velocity.z*16384/speed)});
        else return false;
        const std::uint32_t seed=std::uint32_t(shot.launch_clock)*2654435761u^std::uint32_t(shot.type)*97u^std::uint32_t(shot.launch_pose[0]);
        glPushMatrix();apply_space_transform({tail,basis,{}});
        if(tinted) {
            RemasterEffects::TintShot s;s.lock=std::clamp(lock,1,8);s.scale=halo.scale;s.burning=shot.phase>=2;
            // Its launch and lock, not its pose: it steers, and a new seed would start a new thread at each turn.
            s.seed=(std::uint32_t(shot.launch_clock)*2654435761u)^std::uint32_t(shot.type*97)^std::uint32_t(s.lock)*0x01000193u;
            s.world[0]=tail.x;s.world[1]=tail.y;s.world[2]=tail.z;
            s.velocity[0]=float(shot.velocity.x/1000.);s.velocity[1]=float(shot.velocity.y/1000.);s.velocity[2]=float(shot.velocity.z/1000.);
            GLdouble m[16];glGetDoublev(GL_MODELVIEW_MATRIX,m);glPopMatrix();
            float turn[9];
            for(int j=0;j<3;++j) {
                const double length=std::max(1e-9,std::sqrt(m[j*4]*m[j*4]+m[j*4+1]*m[j*4+1]+m[j*4+2]*m[j*4+2]));
                for(int k=0;k<3;++k)turn[j*3+k]=float(m[j*4+k]/length);
            }
            const bool lit=world_.sky.stars.empty() && std::max(urban_missile_light(shot.type,3).radius,urban_missile_light(shot.type,0).radius)>=44767;
            return remaster_.tinted_flame(s,turn,lit);
        }
        const bool drawn=remaster_.missile_flame(halo.model,halo.scale,seed);
        glPopMatrix();
        // Its lingering thread and shed sparks (docs/WEAPON-EFFECTS.md#flight).
        if(drawn) {
            const double world[3]={tail.x,tail.y,tail.z};
            // Shots and rounds hold units per second.
            const float velocity[3]={float(shot.velocity.x/1000.),float(shot.velocity.y/1000.),float(shot.velocity.z/1000.)};
            // In a city a missile whose engine light (urban_missile_light) is
            // the wide one lights the city itself for its whole flight.
            const bool engine_light=world_.sky.stars.empty() &&
                std::max(urban_missile_light(shot.type,3).radius,urban_missile_light(shot.type,0).radius)>=44767;
            remaster_.missile_path(halo.model,halo.scale,seed,world,velocity,engine_light);
        }
        return drawn;
    };
    // [Graphics] Effects = low and medium: the wake of a missile whose exhaust is the spinning star (SHP 4905
    // and 4906), which stays the original (docs/WEAPON-EFFECTS.md#exhausts). key: the salvo's number for the
    // missile, or the round's shooter; aftermath() draws it.
    auto remaster_exhaust=[&](const auto& shot,Vec3 tail,MissileHalo halo,int key) {
        if(!remaster_.enabled() || (halo.model!=4905 && halo.model!=4906))return;
        const double world[3]={tail.x,tail.y,tail.z};
        const float velocity[3]={float(shot.velocity.x/1000.),float(shot.velocity.y/1000.),float(shot.velocity.z/1000.)};
        remaster_.exhaust(shot.type,std::uint32_t(shot.launch_clock),std::uint32_t(key),halo.scale,world,velocity);
    };
    // Its star (jet_cards.hpp), of the original's size, turn and tint. With the flight blur each goes with its own missile.
    auto remaster_star=[&](const auto& shot,Vec3 tail,MissileHalo halo,int rotation,unsigned tint,int key) {
        if(halo.model!=4905 && halo.model!=4906)return false;
        std::array<float,3> colour{1,1,1};
        if(tint){colour=projectile_tint(tint,16);for(float& c:colour)c*=2;}   // as billboard_mesh(): 128 is whole
        double eye[3];for(int r=0;r<3;++r)eye[r]=projectile_view[r]*tail.x+projectile_view[4+r]*tail.y+projectile_view[8+r]*tail.z+projectile_view[12+r];
        if(!remaster_.exhaust_star(halo.model,halo.scale,rotation,colour.data(),eye,
                                   std::uint32_t(shot.launch_clock)*2654435761u+std::uint32_t(key)*97u,p.elapsed_fields))return false;
        if(using_motion_)remaster_.fire_cards_flush();
        return true;
    };
    // [Graphics] Effects = low: a falling bomb's glow as the first game's bomb
    // light, with its thread and shed sparks (docs/WEAPON-EFFECTS.md#falls).
    auto remaster_fall=[&](const FlightProjectile& shot,Vec3 pos,BombHalo halo) {
        if(!remaster_.enabled())return false;
        const std::uint32_t seed=std::uint32_t(shot.launch_clock)*2654435761u^std::uint32_t(shot.type)*97u^std::uint32_t(shot.launch_pose[0]);
        const double world[3]={pos.x,pos.y,pos.z};
        const float velocity[3]={float(shot.velocity.x/1000.),float(shot.velocity.y/1000.),float(shot.velocity.z/1000.)};
        glPushMatrix();glLoadIdentity();
        glTranslated(projectile_view[0]*pos.x+projectile_view[4]*pos.y+projectile_view[8]*pos.z+projectile_view[12],
                     projectile_view[1]*pos.x+projectile_view[5]*pos.y+projectile_view[9]*pos.z+projectile_view[13],
                     projectile_view[2]*pos.x+projectile_view[6]*pos.y+projectile_view[10]*pos.z+projectile_view[14]);
        // The Warhead (a mine) does not fall: its two glows pulse where it lies.
        const bool drawn=shot.type==10?remaster_.mine_glow(halo.model,halo.scale)
                                      :remaster_.bomb_fall(halo.model,halo.scale,seed,shot.age*1000.,world,velocity);
        glPopMatrix();
        return drawn;
    };
    // A seed of each shot's own for its shimmer.
    auto shot_seed=[](const auto& shot) {
        return std::uint32_t(shot.launch_clock)*2654435761u^std::uint32_t(shot.type)*97u^std::uint32_t(shot.launch_pose[0]);
    };
    // [Graphics] Effects = low: a Gouraud bolt (untextured cannon and laser
    // meshes) gets the first game's tracer layers in its own colours; the
    // mesh itself is still drawn as the original (docs/WEAPON-EFFECTS.md#bolts).
    auto remaster_bolt=[&](Vec3 pos,Vec3 velocity,ProjectileVisual visual,const steering::Matrix& launch,bool laser,std::uint32_t seed) {
        if(!remaster_.enabled())return;
        const auto found=world_.models.find(visual.model);
        if(found==world_.models.end() || (found->second.shape_flags&0x20) || found->second.vertices.empty())return;
        const auto& model=found->second;
        if(std::any_of(model.batches.begin(),model.batches.end(),[](const auto& b){return b.texture>=0;}))return;
        // A bolt mesh holds one needle or several (the Venom's rounds are three,
        // side by side and staggered): triangles whose cross-sections overlap
        // are one needle. Each needle's layers cover what it lights: from its
        // last black corner behind its lit band (where its fade begins) to its
        // furthest lit corner, the hot head. A round is black over its rear half.
        struct Needle {float cx=0,cy=0,tail=-1e30f,head=-1e30f,lit=1e30f,lowest=1e30f,width=0;bool any=false;};
        const std::size_t triangles=model.vertices.size()/3;
        std::vector<std::size_t> group(triangles);
        std::vector<std::array<float,4>> box(triangles);
        for(std::size_t i=0;i<triangles;++i) {
            group[i]=i;box[i]={1e30f,1e30f,-1e30f,-1e30f};
            for(std::size_t k=0;k<3;++k) {
                const auto& v=model.vertices[i*3+k];
                box[i]={std::min(box[i][0],v.x),std::min(box[i][1],v.y),std::max(box[i][2],v.x),std::max(box[i][3],v.y)};
            }
        }
        auto root=[&](std::size_t i){while(group[i]!=i)i=group[i]=group[group[i]];return i;};
        for(std::size_t i=0;i<triangles;++i)for(std::size_t j=i+1;j<triangles;++j)
            if(box[i][0]<=box[j][2]+1 && box[j][0]<=box[i][2]+1 && box[i][1]<=box[j][3]+1 && box[j][1]<=box[i][3]+1)group[root(i)]=root(j);
        std::map<std::size_t,Needle> needles;
        std::map<std::size_t,std::array<float,3>> sums;
        std::vector<std::array<float,3>> colours;
        for(std::size_t i=0;i<triangles*3;++i) {
            const auto& v=model.vertices[i];auto& sum=sums[root(i/3)];
            sum[0]+=v.x;sum[1]+=v.y;sum[2]+=1;
            if(v.r+v.g+v.b>.02f && std::none_of(colours.begin(),colours.end(),[&](const auto& c){return c[0]==v.r && c[1]==v.g && c[2]==v.b;}))
                colours.push_back({v.r,v.g,v.b});
        }
        for(const auto& [g,sum]:sums){auto& n=needles[g];n.cx=sum[0]/sum[2];n.cy=sum[1]/sum[2];}
        for(std::size_t i=0;i<triangles*3;++i) {
            const auto& v=model.vertices[i];auto& n=needles[root(i/3)];
            n.width=std::max({n.width,std::fabs(v.x-n.cx),std::fabs(v.y-n.cy)});n.lowest=std::min(n.lowest,v.z);
            if(v.r+v.g+v.b>.02f){n.any=true;n.lit=std::min(n.lit,v.z);n.head=std::max(n.head,v.z);}
        }
        for(std::size_t i=0;i<triangles*3;++i) {
            const auto& v=model.vertices[i];auto& n=needles[root(i/3)];
            if(v.r+v.g+v.b<=.02f && v.z<n.lit)n.tail=std::max(n.tail,v.z);
        }
        if(visual.tint) {
            const auto t=projectile_tint(visual.tint,16);
            colours={{t[0]*.45f,t[1]*.45f,t[2]*.45f},{t[0]*.75f,t[1]*.75f,t[2]*.75f},t};
        }
        if(colours.empty())return;
        std::sort(colours.begin(),colours.end(),[](const auto& a,const auto& b){return a[0]+a[1]+a[2]<b[0]+b[1]+b[2];});
        const auto& edge=colours.front();const auto& core=colours.back();
        const auto mid=colours.size()>2?colours[colours.size()/2]:
            std::array<float,3>{(edge[0]+core[0])*.5f,(edge[1]+core[1])*.5f,(edge[2]+core[2])*.5f};
        RemasterEffects::BoltLook look{};look.laser=laser;
        for(int k=0;k<3;++k){look.edge[k]=std::uint8_t(edge[k]*255.f+.5f);look.mid[k]=std::uint8_t(mid[k]*255.f+.5f);look.core[k]=std::uint8_t(core[k]*255.f+.5f);}
        const double speed=std::sqrt(velocity.x*velocity.x+velocity.y*velocity.y+velocity.z*velocity.z);
        if(!speed && std::all_of(launch.begin(),launch.end(),[](auto v){return v==0;}))return;
        auto basis=speed?steering::direction_basis(space_math_,
            {int(velocity.x*16384/speed),int(velocity.y*16384/speed),int(velocity.z*16384/speed)}):steering::Matrix{};
        if(std::any_of(launch.begin(),launch.end(),[](auto v){return v!=0;}))basis=launch;
        glPushMatrix();apply_space_transform({pos,basis,{}});
        const double scale=visual.scale/256.;glScaled(scale,scale,scale);
        const float moving[3]={float(velocity.x/1000.),float(velocity.y/1000.),float(velocity.z/1000.)};   // units per millisecond
        for(const auto& [g,n]:needles)if(n.any)
            remaster_.bolt(n.cx,n.cy,n.tail>-1e29f?n.tail:n.lowest,n.head,n.width,look,seed^std::uint32_t(g)*977u,moving);
        glPopMatrix();
    };
    auto billboard_mesh=[&](Vec3 pos,ProjectileVisual visual,int rotation=0) {
        const auto found=world_.models.find(visual.model);
        if(found==world_.models.end())return false;
        // SHP bit0x20 bypasses launch orientation in8001f97c.
        // EPP primary4981 and qualified missile exhaust share this path.
        glPushMatrix();glLoadIdentity();
        glTranslated(projectile_view[0]*pos.x+projectile_view[4]*pos.y+projectile_view[8]*pos.z+projectile_view[12],
                     projectile_view[1]*pos.x+projectile_view[5]*pos.y+projectile_view[9]*pos.z+projectile_view[13],
                     projectile_view[2]*pos.x+projectile_view[6]*pos.y+projectile_view[10]*pos.z+projectile_view[14]);
        scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_ONE,GL_ONE);glDepthMask(GL_FALSE);
        const double scale=visual.scale/256.;glScaled(scale,scale,scale);
        if(rotation)glRotated(rotation*360./65536,0,0,1);
        if(visual.tint) {
            const auto colour=projectile_tint(visual.tint,16);
            std::vector<std::array<float,3>> colours(found->second.vertices.size(),colour);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_RGB_SCALE,2);
            mesh(found->second,&colours);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_RGB_SCALE,1);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
        } else mesh(found->second);
        glDepthMask(GL_TRUE);scene_gl::disable(GL_BLEND);glPopMatrix();
        return true;
    };
    // The orbital enemy cannon at Low: the first game's bolt mesh, placed as projectile_mesh places the shape.
    auto orbital_bolt=[&](const auto& shot,ProjectileVisual visual) {
        if(!remaster_.enabled() || visual.model<5055 || visual.model>5057)return false;
        const double speed=std::sqrt(shot.velocity.x*shot.velocity.x+shot.velocity.y*shot.velocity.y+shot.velocity.z*shot.velocity.z);
        const bool posed=std::any_of(shot.launch_pose.begin(),shot.launch_pose.end(),[](auto v){return v!=0;});
        if(!speed && !posed)return false;
        auto basis=speed?steering::direction_basis(space_math_,
            {int(shot.velocity.x*16384/speed),int(shot.velocity.y*16384/speed),int(shot.velocity.z*16384/speed)}):steering::Matrix{};
        if(posed)basis=shot.launch_pose;
        glPushMatrix();apply_space_transform({shot.position,basis,{}});
        const double scale=visual.scale/256.;
        glScaled(scale,scale,scale);
        // Shots and rounds hold units per second.
        const float velocity[3]={float(shot.velocity.x/1000.),float(shot.velocity.y/1000.),float(shot.velocity.z/1000.)};
        const bool drawn=remaster_.orbital_bolt(visual.model,shot_seed(shot),velocity);
        glPopMatrix();
        return drawn;
    };
    // [Graphics] Effects = low and medium: the Corsair Plasma's ball (docs/WEAPON-EFFECTS.md#plasma),
    // facing the camera where the original is. Only the player fires it (no NPC gun descriptor gives cannon 11).
    auto remaster_plasma=[&](const FlightProjectile& shot) {
        const auto visual=cannon_visual(shot.type,true);
        if(!remaster_.enabled() || !visual.plasma)return false;
        const auto& pos=shot.position;
        const double world[3]={pos.x,pos.y,pos.z};
        const float velocity[3]={float(shot.velocity.x/1000.),float(shot.velocity.y/1000.),float(shot.velocity.z/1000.)};
        // Its age on the game clock at the presented moment. Shots leave 100
        // clocks apart, so the launch clock's hundreds number them.
        const double age=std::max(0.,shot.age*1040.-present_lag_*20.8);
        glPushMatrix();glLoadIdentity();
        glTranslated(projectile_view[0]*pos.x+projectile_view[4]*pos.y+projectile_view[8]*pos.z+projectile_view[12],
                     projectile_view[1]*pos.x+projectile_view[5]*pos.y+projectile_view[9]*pos.z+projectile_view[13],
                     projectile_view[2]*pos.x+projectile_view[6]*pos.y+projectile_view[10]*pos.z+projectile_view[14]);
        const bool drawn=remaster_.plasma_ball(visual.model,visual.scale,shot.launch_clock/100,age,world,velocity);
        glPopMatrix();
        return drawn;
    };
    // The player's launches and the Raptor's cannon flame (restored_effects.hpp): the puffs standing now, whether the
    // eye is in the craft, and the light of a burst of fire.
    remaster_.set_inside(!p.external && !p.camera && !scripted && !scenario.cinematic);
    if(remaster_.enabled()) {
        for(const auto& e:p.effects)
            if(e.weapon_fx==WeaponFx::launch && pal_clock(p.elapsed_fields)-e.start<unsigned(e.duration)) {
                const double world[3]={e.origin.x,e.origin.y,e.origin.z};
                remaster_.launch_note(world);
            }
    }
    // The Corsair Starburst's missiles too: those that fly together share their soft light.
    if(remaster_.enabled())for(const auto& shot:flight.projectiles)
        if(shot.weapon==FlightWeapon::missile && shot.type==19) {
            const auto halo=missile_halo(shot.type,shot.phase);const auto& b=shot.launch_pose;
            const double world[3]={shot.position.x+b[6]*double(halo.z)/16384,shot.position.y+b[7]*double(halo.z)/16384,shot.position.z+b[8]*double(halo.z)/16384};
            remaster_.tinted_note(world,shot.phase>=2);
        }
    // All of a burst's balls are noted before the first is drawn: overlapping halos share their light.
    if(remaster_.enabled())for(const auto& shot:flight.projectiles)
        if(shot.weapon==FlightWeapon::cannon && cannon_visual(shot.type,true).plasma) {
            const double world[3]={shot.position.x,shot.position.y,shot.position.z};
            remaster_.plasma_note(world);
        }
    // [Graphics] Effects = low and medium: the EPP and the BBQ-BOMB (docs/WEAPON-EFFECTS.md#epp). First the
    // contacts not seen yet, each with the wall or street behind it, then each shot's ball.
    auto surface_behind=[&](Vec3 from,float normal[3],double out[3]) {
        const double at[3]={from.x,from.y,from.z};
        return energy_surface_at(effects_surface_,at,normal,out);
    };
    if(remaster_.enabled())for(const auto& c:p.energy_contacts)if(remaster_.energy_contact_new(c)) {
        double surface[3]={c.at.x,c.at.y,c.at.z};
        float normal[3]={float(c.normal.x),float(c.normal.y),float(c.normal.z)};
        const bool found=c.kind!=EnergyContact::craft && surface_behind(c.at,normal,surface);
        remaster_.energy_contact(c,surface,normal,found);
    }
    auto remaster_energy=[&](const FlightProjectile& shot) {
        if(!remaster_.enabled() || (shot.type!=0 && shot.type!=1 && shot.type<10))return false;
        RemasterEffects::EnergyShot s;s.bbq=shot.type!=0;
        s.seed=RemasterEffects::energy_seed(shot.fx_number);
        s.age=std::max(0.,shot.age*1040.-present_lag_*20.8);
        s.world[0]=shot.position.x;s.world[1]=shot.position.y;s.world[2]=shot.position.z;
        s.velocity[0]=float(shot.velocity.x/1000.);s.velocity[1]=float(shot.velocity.y/1000.);s.velocity[2]=float(shot.velocity.z/1000.);
        s.surface_clock=shot.surface_clock;s.pulse_clock=shot.pulse_clock;
        const bool drawn=remaster_.energy_ball(s);
        if(remaster_.energy_surface_wanted(s.seed,s.surface_clock)) {
            const auto& n=shot.surface_normal;float normal[3]={float(n.x),float(n.y),float(n.z)};
            double at[3];const bool found=surface_behind(shot.position,normal,at);
            remaster_.energy_surface(s.seed,s.surface_clock,at,normal,found);
        }
        return drawn;
    };
    auto cannon_mesh=[&](const auto& shot,bool player) {
        const auto visual=cannon_visual(shot.type,player);
        if(!visual.model && player && (shot.type==17 || shot.type==18))return true;
        const auto found=world_.models.find(visual.model);
        if(found!=world_.models.end() && (found->second.shape_flags&0x20))
            return billboard_mesh(shot.position,visual);
        if(orbital_bolt(shot,visual))return true;
        const bool drawn=projectile_mesh(shot.position,shot.velocity,visual,&shot.launch_pose);
        if(drawn)remaster_bolt(shot.position,shot.velocity,visual,shot.launch_pose,false,shot_seed(shot));
        return drawn;
    };
    const bool shots_shown=!frame_parts::skip(Part::shots);
    std::vector<bool> player_mesh(flight.projectiles.size(),!shots_shown),npc_mesh(scenario.rounds().size(),!shots_shown);
    for(std::size_t i=0;shots_shown && i<flight.projectiles.size();++i) {
        const auto& shot=flight.projectiles[i];
        if(using_motion_)motion_object(&shot,{shot.position});
        if(shot.weapon==FlightWeapon::cannon)player_mesh[i]=remaster_plasma(shot) || cannon_mesh(shot,true);
        else if(shot.weapon==FlightWeapon::epp)player_mesh[i]=remaster_energy(shot) || billboard_mesh(shot.position,{4981,256});
        else if(shot.weapon==FlightWeapon::missile) {
            player_mesh[i]=projectile_mesh(shot.position,shot.velocity,missile_visual(shot.type),&shot.launch_pose);
            const auto halo=missile_halo(shot.type,shot.phase);
            if(halo.model) {
                const auto& b=shot.launch_pose;
                Vec3 tail{shot.position.x+b[6]*double(halo.z)/16384,
                          shot.position.y+b[7]*double(halo.z)/16384,
                          shot.position.z+b[8]*double(halo.z)/16384};
                const auto appearance=missile_exhaust(shot.type,shot.exhaust_salvo,shot.exhaust_colour_slot,
                                                     shot.exhaust_display_updates);
                if(!remaster_flame(shot,tail,halo,appearance.tint,shot.exhaust_colour_slot) &&
                   !remaster_star(shot,tail,halo,appearance.rotation,appearance.tint,shot.exhaust_salvo*64+shot.exhaust_colour_slot))
                    billboard_mesh(tail,{halo.model,halo.scale,appearance.tint},appearance.rotation);
                remaster_exhaust(shot,tail,halo,shot.exhaust_salvo*64+shot.exhaust_colour_slot);
                if(shot.launch_number && remaster_.enabled()) {
                    RemasterEffects::LaunchShot s;s.number=shot.launch_number;s.type=shot.type;s.lock=shot.exhaust_colour_slot;s.age=shot.age*1040;
                    s.burning=shot.type==19?shot.phase>=2:halo.scale>16;
                    s.world[0]=tail.x;s.world[1]=tail.y;s.world[2]=tail.z;
                    for(int k=0;k<3;++k)s.axis[k]=float(b[6+k])/16384.f;
                    s.launcher[0]=float(flight.velocity.x/1000.);s.launcher[1]=float(flight.velocity.y/1000.);s.launcher[2]=float(flight.velocity.z/1000.);
                    remaster_.launch_shot(s);
                }
            }
        }
        else if(shot.weapon==FlightWeapon::bomb) {
            player_mesh[i]=projectile_mesh(shot.position,shot.velocity,bomb_visual(shot.type),&shot.launch_pose);
            const auto halos=bomb_halos(shot.type,int(std::lround(shot.age*1040)));
            auto halo_at=[&](const BombHalo& halo) {
                const auto& b=shot.launch_pose;
                return Vec3{shot.position.x+(b[0]*double(halo.x)+b[3]*double(halo.y)+b[6]*double(halo.z))/16384,
                            shot.position.y+(b[1]*double(halo.x)+b[4]*double(halo.y)+b[7]*double(halo.z))/16384,
                            shot.position.z+(b[2]*double(halo.x)+b[5]*double(halo.y)+b[8]*double(halo.z))/16384};
            };
            // The Warhead's two glows are both remade or both the original's.
            bool original=false;
            if(shot.type==10 && remaster_.enabled()) {
                const Vec3 red=halo_at(halos[0]),blue=halo_at(halos[1]);
                const double a[3]={red.x,red.y,red.z},b[3]={blue.x,blue.y,blue.z};
                original=remaster_.mine_close(shot_seed(shot),a,halos[0].scale,b,halos[1].scale);
            }
            for(const auto& halo:halos)if(halo.model) {
                const Vec3 pos=halo_at(halo);
                if(original || !remaster_fall(shot,pos,halo))billboard_mesh(pos,{halo.model,halo.scale});
            }
        }
        else if(shot.weapon==FlightWeapon::laser) {
            const auto visual=laser_visual(shot.type,!world_.sky.stars.empty());
            player_mesh[i]=projectile_mesh(shot.position,shot.velocity,visual,&shot.launch_pose);
            if(player_mesh[i])remaster_bolt(shot.position,shot.velocity,visual,shot.launch_pose,true,shot_seed(shot));
        }
    }
    for(std::size_t i=0;shots_shown && i<scenario.rounds().size();++i) {
        const auto& shot=scenario.rounds()[i];
        if(using_motion_)motion_object(&shot,{shot.position});
        if(shot.weapon==FlightWeapon::cannon)npc_mesh[i]=cannon_mesh(shot,false);
        else if(shot.weapon==FlightWeapon::epp)npc_mesh[i]=billboard_mesh(shot.position,{4981,256});
        else if(shot.weapon==FlightWeapon::missile) {
            npc_mesh[i]=projectile_mesh(shot.position,shot.velocity,missile_visual(shot.type),&shot.launch_pose);
            const auto halo=missile_halo(shot.type,shot.phase);const auto& b=shot.launch_pose;
            const Vec3 tail{shot.position.x+b[6]*double(halo.z)/16384,
                shot.position.y+b[7]*double(halo.z)/16384,shot.position.z+b[8]*double(halo.z)/16384};
            if(halo.model && !remaster_flame(shot,tail,halo,0) && !remaster_star(shot,tail,halo,0,0,-1-shot.shooter))billboard_mesh(tail,{halo.model,halo.scale});
            remaster_exhaust(shot,tail,halo,-1-shot.shooter);
        }
        else if(shot.weapon==FlightWeapon::laser) {
            const auto visual=laser_visual(shot.type,!world_.sky.stars.empty());
            npc_mesh[i]=projectile_mesh(shot.position,shot.velocity,visual,&shot.launch_pose);
            if(npc_mesh[i])remaster_bolt(shot.position,shot.velocity,visual,shot.launch_pose,true,shot_seed(shot));
        }
    }
    glLineWidth(tracer_line_width_);
    // Bloom: tracer lines are the first game's tracer cores (gain 1).
    scene_gl::emission_override(1);
    motion_world();
    if(!using_motion_)glBegin(GL_LINES);
    for (std::size_t i=0;i<flight.projectiles.size();++i) {
        if(player_mesh[i])continue;
        const auto& shot=flight.projectiles[i];
        if (shot.weapon==FlightWeapon::cannon) glColor3f(1,.75f,.29f);
        else glColor3f(.8f,.88f,1);
        if(using_motion_){motion_object(&shot,{shot.position});glBegin(GL_LINES);}
        glVertex3d(shot.position.x,shot.position.y,shot.position.z);
        glVertex3d(shot.position.x-shot.velocity.x*.015,shot.position.y-shot.velocity.y*.015,
                   shot.position.z-shot.velocity.z*.015);
        if(using_motion_)glEnd();
    }
    glColor3f(1,.33f,.12f);
    for (std::size_t i=0;i<scenario.rounds().size();++i) {
        if(npc_mesh[i])continue;
        const auto& shot=scenario.rounds()[i];
        if(using_motion_){motion_object(&shot,{shot.position});glBegin(GL_LINES);}
        glVertex3d(shot.position.x,shot.position.y,shot.position.z);
        glVertex3d(shot.position.x-shot.velocity.x*.018,shot.position.y-shot.velocity.y*.018,
                   shot.position.z-shot.velocity.z*.018);
        if(using_motion_)glEnd();
    }
    if(!using_motion_)glEnd();
    motion_world();
    scene_gl::emission_override(-1);
    frame_parts::mark(Part::shots);
    const bool effects_shown=!frame_parts::skip(Part::effects);
    // The flame of the Raptor's cannon, one for each shot in place of its sprites (jet_cards.hpp).
    bool gout=false;
    if(const auto& r=p.restored;effects_shown && r.flames && pal_clock(p.elapsed_fields)-r.last_fire<20) {
        const double muzzle[3]={r.muzzle.x,r.muzzle.y,r.muzzle.z},axis[3]={r.axis.x,r.axis.y,r.axis.z};
        gout=remaster_.raptor_gout(muzzle,axis,r.flames);
    }
    if(effects_shown && (!p.effects.empty() || !p.wide_effects.empty())) {
        GLdouble view[16];glGetDoublev(GL_MODELVIEW_MATRIX,view);
        scene_gl::enable(GL_BLEND);scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE);
        glDepthMask(GL_FALSE);
        scene_lighting_=false;
        smoke_begin(p);
        // The opaque models among them first (shell casings): the game's plain surfaces, with no glare of their own.
        for(const auto& e:p.effects) {
            if(!e.solid || pal_clock(p.elapsed_fields)-e.start>=unsigned(e.duration))continue;
            const auto model=world_.models.find(e.model);
            if(model==world_.models.end())continue;
            if(using_motion_)motion_object(&e,{e.origin,MotionRotation::basis(e.basis)});
            glPushMatrix();apply_space_transform({e.origin,e.basis,{}});
            // Its two sides are faces of their own in one plane, as the original's: each is seen from its front.
            const GLboolean cull=glIsEnabled(GL_CULL_FACE);
            scene_gl::disable(GL_BLEND);glDepthMask(GL_TRUE);
            glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CW);
            scene_gl::emission_override(0);
            mesh(model->second);
            scene_gl::emission_override(-1);
            if(!cull)glDisable(GL_CULL_FACE);
            glPopMatrix();
            scene_gl::enable(GL_BLEND);glDepthMask(GL_FALSE);
        }
        // Original effects first, then Hor+ side-area effects (empty at 4:3).
        ++anchor_frame_;
        for(const auto* effects:{&p.effects,&p.wide_effects})for(const auto& listed:*effects) {
            if(listed.solid || (listed.flame && gout))continue;
            const unsigned since=pal_clock(p.elapsed_fields)-listed.start;
            if(since<unsigned(listed.delay) || (listed.orbit_actor>=0 ? since>unsigned(listed.duration+listed.delay) : since>=unsigned(listed.duration+listed.delay)))continue;
            const unsigned age=since-unsigned(listed.delay);
            // [Graphics] Effects = low and medium: a cannon or laser world
            // hit's spike, with its sparks, hot spot, scar and light, its haze
            // dome and its thrown bits, stand on the surface where its mark lies.
            // A missile's blast on a wall or street is drawn where the
            // original draws it, its fire fades into that surface and its explosion stands over its scorch.
            MeshEffect moved;
            const bool lay=listed.on_surface && remaster_.enabled(),blast=listed.surface_blast && remaster_.enabled();
            if(lay || blast)moved=listed;
            if(lay) {
                const Vec3 at=surface_anchor(listed);
                moved.origin={listed.origin.x+at.x-listed.surface_ref.x,listed.origin.y+at.y-listed.surface_ref.y,listed.origin.z+at.z-listed.surface_ref.z};
            }
            if(blast) {
                moved.blast_at=surface_anchor(listed);
                const auto& a=surface_anchors_[listed.surface_key];moved.surface_found=a.found;
                if(moved.wave_shell)moved.surface_found=surface_around(listed);
                if(moved.weapon_fx==WeaponFx::bbq)moved.contact_normal=a.normal;
            }
            const MeshEffect& effect=lay || blast?moved:listed;
            if(using_motion_)motion_object(&listed,{effect.origin,effect.use_basis?MotionRotation::basis(effect.basis):MotionRotation{}});
            auto model=world_.models.find(effect.frame(age));
            scene_gl::blend_func(GL_SRC_ALPHA,effect.alpha?GL_ONE_MINUS_SRC_ALPHA:GL_ONE);
            if(model==world_.models.end())continue;
            const auto& o=effect.origin;
            glPushMatrix();
            const auto& normal=effect.normal;
            // [Graphics] Effects = low and medium: a laser hit's spike stands
            // on the surface's normal, as a cannon hit's does. The original's
            // basis points it into the street (laser_effects.hpp).
            const bool on_normal=remaster_.enabled() && effect.weapon_fx==WeaponFx::laser && (normal.x || normal.y || normal.z);
            if(effect.use_basis && !(model->second.shape_flags&0x20) && !on_normal) {
                apply_space_transform({o,effect.basis,{}});
            } else if(!(model->second.shape_flags&0x20) && (normal.x || normal.y || normal.z)) {
                const auto orientation=steering::direction_basis(space_math_,
                    {int(normal.x*16384),int(normal.y*16384),int(normal.z*16384)});
                apply_space_transform({o,orientation,{}});
            } else {
                glLoadIdentity();
                glTranslated(view[0]*o.x+view[4]*o.y+view[8]*o.z+view[12],
                             view[1]*o.x+view[5]*o.y+view[9]*o.z+view[13],
                             view[2]*o.x+view[6]*o.y+view[10]*o.z+view[14]);
            }
            // [Graphics] Effects = low and medium: a Sonic or BBQ-ROCKET ring is pulled towards the eye, which leaves
            // it where it is on the screen, so that less of it is hidden (docs/WEAPON-EFFECTS.md#ring); and a craft's
            // destruction has its crown (#crown) in place of the ray sheets and the glow that the original draws there.
            const double pull=remaster_.ring(effect,model->first);
            if(pull<1.) {
                GLdouble placed[16];glGetDoublev(GL_MODELVIEW_MATRIX,placed);
                for(int col=0;col<4;++col)for(int row=0;row<3;++row)placed[col*4+row]*=pull;
                glLoadMatrixd(placed);
            }
            if(effect.crown && remaster_.crown(effect)){glPopMatrix();continue;}
            // The ring, the light rays, a BBQ-ROCKET's puffs and the glows of an EPP hit are cards of our own (hit_parts.hpp).
            if(RemasterEffects::faces_camera(effect,model->second.shape_flags) && remaster_.hit_part(effect,model->first,age,effect.rotation+effect.spin*int(age/20),pull)) {
                glPopMatrix();continue;
            }
            // [Graphics] Effects = low: a weapon's shape drawn as the first game's remastered effect.
            if(effect.weapon_fx!=WeaponFx::none && remaster_.effect(effect,model->first,model->second.shape_flags&0x20)) {
                glPopMatrix();continue;
            }
            // Fire lies under the smoke drawn after it. It has gathered from several effects and stands still for the motion
            // vectors, as the world does; what is drawn next has its own motion again.
            if(effect.alpha && remaster_.fire_cards_waiting()) {
                motion_world();remaster_.fire_cards_flush();
                if(using_motion_)motion_object(&listed,{effect.origin,effect.use_basis?MotionRotation::basis(effect.basis):MotionRotation{}});
            }
            glRotated(double(effect.rotation+effect.spin*int(age/20))*360/65536,0,0,1);
            const double scale=effect.scale(age)/256.;
            glScaled(scale,scale,effect.longitudinal_scale?effect.longitudinal_scale/256.:scale);
            std::vector<std::array<float,3>> colours;
            colours.reserve(model->second.vertices.size());
            const float red=effect.shade(age,0)/256.f,green=effect.shade(age,1)/256.f,blue=effect.shade(age,2)/256.f;
            for(const auto& vertex:model->second.vertices)colours.push_back({vertex.r*red,vertex.g*green,vertex.b*blue});
            // PSX texture modulation uses 128 as unity. Keep vertex colours
            // in 0..1 and apply the fixed-function texture scale after sampling.
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_RGB_SCALE,2);
            const float soft=effect.alpha?0.f:smoke_fade(effect,model->first,model->second,age);
            if(soft>0)scene_shader_->surface_fade(soft);
            mesh(model->second,&colours);
            if(soft>0)scene_shader_->surface_fade(0);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_RGB_SCALE,1);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
            glPopMatrix();
        }
        remaster_.ground_fires();   // a bomb's, in one draw with the last of the fires
        if(remaster_.fire_cards_waiting()){motion_world();remaster_.fire_cards_flush();}
        glDepthMask(GL_TRUE);scene_gl::disable(GL_BLEND);
        // Spikes no longer drawn give up their place on the surface.
        for(auto it=surface_anchors_.begin();it!=surface_anchors_.end();)
            if(it->second.frame!=anchor_frame_)it=surface_anchors_.erase(it);else ++it;
    }
    effects_surface_={};
    motion_world();
    if(effects_shown && p.effects.empty() && p.wide_effects.empty())remaster_.ground_fires();
    if(remaster_.fire_cards_waiting())remaster_.fire_cards_flush();   // no effect has drawn them
    // What the remastered effects leave behind: sparks, embers, hot spots, scars.
    if(effects_shown)remaster_.aftermath();
    // The marks' ember texels go out last, under the aftermath; a scorch takes
    // its blast's patches and fires (the notes are taken even with marks off).
    if(const auto notes=remaster_.take_char_notes();marks_.on() && !frame_parts::skip(Part::city)) {
        marks_.notes(marks_frame_,notes);
        if(effects_shown)marks_.draw_embers(marks_frame_,light_view_.data(),remaster_);
    }
    if (effects_shown && !p.explosions.empty()) {
        // Sprites face the active view, including scripted cameras and rolled flight.
        // Transform only their centres to eye space; player attitude is independent
        // of the scripted camera and must not rotate these screen-aligned quads.
        GLdouble view[16];
        glGetDoublev(GL_MODELVIEW_MATRIX,view);
        scene_gl::enable(GL_BLEND);
        // MAING's common 15-frame fire/smoke sequence at 800b281c refers
        // to SHPs 4942..4956. Unlike the gyro-only impact sequence it is
        // present in every craft family and uses opaque smoke texels.
        scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glColor3f(1,1,1);
        for (const auto& e:p.explosions) {
            const unsigned elapsed=pal_clock(p.elapsed_fields)-pal_clock(e.start);
            if(elapsed<e.delay_ms)continue;
            const unsigned age=elapsed-e.delay_ms;
            static constexpr int materials[]={5213,5216,5219,5222,5225,5228,5231,
                5234,5237,5240,5243,5246,5248,5250,5252};
            const int material=materials[effect_frame(age,15,e.duration_ms)];
            const auto& o=e.origin;
            glPushMatrix();glLoadIdentity();
            glTranslated(view[0]*o.x+view[4]*o.y+view[8]*o.z+view[12],
                         view[1]*o.x+view[5]*o.y+view[9]*o.z+view[13],
                         view[2]*o.x+view[6]*o.y+view[10]*o.z+view[14]);
            const float radius=std::max(1100.,e.radius)*1.6;
            sprite(material,-radius,radius,2*radius,-2*radius);
            glPopMatrix();
        }
        glDepthMask(GL_TRUE);scene_gl::disable(GL_BLEND);
    }
    frame_parts::mark(Part::effects);
    world_end();
    if(using_motion_)scene_shader_->motion_view(nullptr,2);
    if(flight.cockpit_visible && !p.external && !p.camera && !p.cockpit_hidden && !scripted && !scenario.cinematic &&
       !frame_parts::skip(Part::cockpit))
        cockpit(cockpit_pose(flight));
    frame_parts::mark(Part::cockpit);
}
namespace {
// Cockpit eye-space units per world unit, for cockpit shadows
// (docs/SHADOWS.md#cockpit-shadows). Each PAL cockpit is drawn many times
// larger than the craft it sits in. The Corsair and Raptor use the scales
// their completions were matched to the exterior hulls with (docs/COCKPIT.md).
// The others divide the cockpit's half-width by the exterior cabin's, the
// same rule that gives 6.9 for the Raptor: Havoc SHP 3044 (3,887) over
// SHP 3038's cabin (374), Venom over SHP 3365's cabin (1,026), Rhino
// SHP 3658 (21,344) over its windscreen, material 786 of SHP 782 (1,005).
double cockpit_world_scale(PlayerVehicle vehicle) {
    switch(vehicle) {
    case PlayerVehicle::corsair:return 16;
    case PlayerVehicle::raptor:return 7;
    case PlayerVehicle::rhino:return 21344./1005;
    case PlayerVehicle::venom:return 3887./1026;
    case PlayerVehicle::havoc:break;
    }
    return 3887./374;
}
}
CockpitPose Renderer::cockpit_pose(const Flight& flight) const {
    return {flight.inventory.vehicle,flight.raptor.cockpit_bank,flight.raptor.cockpit_height,
            player_sight_basis(flight,space_math_)};
}
void Renderer::cockpit(const CockpitPose& cabin) const {
    const auto vehicle=cabin.vehicle;
    const int shape=vehicle==PlayerVehicle::raptor ? 3494 : vehicle==PlayerVehicle::corsair ? 3851 :
                    vehicle==PlayerVehicle::rhino ? 3658 : 3044;
    auto cockpit=world_.models.find(shape);
    if (cockpit!=world_.models.end()) {
        glClear(GL_DEPTH_BUFFER_BIT);
        if(world_.sky.stars.empty()) {
            glMatrixMode(GL_PROJECTION);glLoadIdentity();
            urban_projection(layout_.extend,fov_,view_range_.far_plane,32);
            glMatrixMode(GL_MODELVIEW);
        }
        camera({},0,0,0);
        if(vehicle==PlayerVehicle::raptor) {
            // GAMERAPT 8010c384 reads the current head height and one eighth of its bank.
            glTranslated(0,130-std::min(800,cabin.height/2),2800);
            glRotated((-cabin.bank/8)*360./65536,0,0,1);
        } else if(vehicle==PlayerVehicle::corsair) {
            // GP3DSP 800c2294 offsets the cockpit in the camera's up/nose basis.
            glTranslated(0,1820,16850);
            glRotated(400*360./65536,1,0,0);
        } else if(vehicle==PlayerVehicle::rhino) {
            glTranslated(29,1935,14317);
        } else {
            glTranslated(-31,212,3403);
        }
        const auto& body=cabin.body;
        const auto local=steering::euler(space_math_,vehicle==PlayerVehicle::raptor?-cabin.bank/8:0,
                                         vehicle==PlayerVehicle::corsair?400:0,0);
        steering::Matrix pose{};
        for(int r=0;r<3;++r)for(int c=0;c<3;++c) {
            int dot=0;
            for(int k=0;k<3;++k)dot+=local[3*r+k]*body[3*k+c];
            pose[3*r+c]=std::int16_t(dot>>14);
        }
        const CockpitLight light(pose,ambient_);
        // Completed cockpits share their PAL SHP's basis and light (for the
        // Raptor also its head bob and bank). Havoc: the first game's order
        // (additions, centre, top, bottom, console closures, left, right).
        // Corsair, Raptor and Rhino: the hull seen through the canopy (Corsair) and
        // the interior backdrop are drawn first without depth, in their stored
        // order, then the depth is cleared again, so the PAL SHP covers them
        // everywhere it draws; the frame pieces follow it. See docs/COCKPIT.md.
        // Shadows of the craft above fall on the cockpit at Medium and above.
        // The Raptor's cockpit bobs and banks with its head; the others are
        // fixed about the eye, one layout per craft with or without completion.
        const bool completed=cockpit_completed();
        cockpit_capture_=shadows_ && shadows_->cockpit_begin(cockpit_world_scale(vehicle),
            vehicle==PlayerVehicle::raptor?-1:int(vehicle)*2+(completed?1:0));
        auto parts=[&](CockpitSlot slot) {
            if(completed)for(const auto& part:world_.cockpit_completion)
                if(part.shape==shape && part.slot==slot)mesh(part.mesh,nullptr,nullptr,nullptr,&light);
        };
        if(completed && std::any_of(world_.cockpit_completion.begin(),world_.cockpit_completion.end(),
                                     [&](const auto& part){return part.shape==shape &&
                                         (part.slot==CockpitSlot::hull || part.slot==CockpitSlot::backdrop);})) {
            glDisable(GL_DEPTH_TEST);cockpit_painter_=true;
            parts(CockpitSlot::hull);
            parts(CockpitSlot::backdrop);
            cockpit_painter_=false;glEnable(GL_DEPTH_TEST);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        parts(CockpitSlot::before_centre);
        mesh(cockpit->second,nullptr,nullptr,nullptr,&light);
        parts(CockpitSlot::after_centre);
        if(cockpit_capture_){cockpit_capture_=false;shadows_->cockpit_finish();}
    }
}
void Renderer::menu_frame(const Panel& panel,const SDL_Point* cursor) {
    int w,h;
    SDL_GL_GetDrawableSize(window_,&w,&h);
    if(w<=0 || h<=0)return;
    if(monitor_) {
        auto mode=panel.frontend && panel.frontend->root?GP_CRT_MENU:GP_CRT_DETAIL;
        if(panel.frontend && panel.frontend->image==7)mode=GP_CRT_LOADING;
        monitor_->begin(mode,w,h);
    }
    const bool framed=monitor_ && monitor_->active();
    layout_=framed?screen_adjusted(original_layout(w,h),screen_offset_x_,screen_offset_y_):layout_for(false);
    const auto& hud_rect=layout_.frame;
    const auto& out=layout_.output;
    viewport_[0]=out.x;viewport_[1]=out.y;viewport_[2]=out.w;viewport_[3]=out.h;
    // A separate, opaque front-end page. No 3D scene or postprocessing is
    // needed here; the original pixels stay sharp on GL 1.4 as well.
    if(scene_shader_)scene_shader_->end();
    glViewport(0,0,w,h);glDisable(GL_SCISSOR_TEST);glDepthMask(GL_TRUE);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);glDisable(GL_FOG);
    glDisable(GL_MULTISAMPLE);scene_gl::enable(GL_BLEND);
    scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glViewport(hud_rect.x,hud_rect.y,hud_rect.w,hud_rect.h);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,512,256,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    if(panel.frontend)frontend_page(*panel.frontend);
    else campaign_page(*panel.campaign);
    if(framed) {
        if(cursor)pointer(cursor->x,cursor->y);
        monitor_->compose();
        viewport_[0]=viewport_[1]=0;viewport_[2]=w;viewport_[3]=h;
    }
}
void Renderer::frame(const Scenario& sc,const Flight& fl,const Panel& panel,const SDL_Point* cursor,WorldReadback* world) {
    if(panel.campaign || panel.frontend) {menu_frame(panel,cursor);return;}
    animation_ms_=11100+pal_clock(panel.elapsed_fields);
    int w,h;
    SDL_GL_GetDrawableSize(window_,&w,&h);
    if (w<=0 || h<=0) return;
    // The 3D scene renders directly at drawable resolution. The 4:3 layout
    // reproduces source99; see display_layout.hpp for the widescreen regions.
    if(monitor_) {
        auto mode=GP_CRT_GAME;
        if(panel.screen==Screen::briefing && !sc.cinematic)mode=GP_CRT_DETAIL;
        monitor_->begin(mode,w,h);
    }
    const bool framed=monitor_ && monitor_->active();
    layout_=framed?screen_adjusted(original_layout(w,h),screen_offset_x_,screen_offset_y_):layout_for(sc.cinematic);
    auto finish_monitor=[&] {
        if(!framed)return;
        if(cursor)pointer(cursor->x,cursor->y);
        monitor_->compose();
        viewport_[0]=viewport_[1]=0;viewport_[2]=w;viewport_[3]=h;
    };
    // [Camera] FOVDegrees applies to gameplay views; Database movies keep their authored frame.
    fov_=sc.cinematic ? 1 : fov_scale(presentation_.fov_degrees,!world_.sky.stars.empty());
    hud_line_width_=hud_line_width(layout_,presentation_.scaled_lines);
    tracer_line_width_=tracer_line_width(layout_,presentation_.scaled_lines);
    const auto& out=layout_.output;
    const auto& scene_rect=layout_.scene;
    const auto& hud_rect=layout_.frame;
    viewport_[0]=out.x;viewport_[1]=out.y;viewport_[2]=out.w;viewport_[3]=out.h;
    // [Graphics] AntiAliasing: the 3D scene goes to an offscreen target that is
    // resolved before the overlays and HUD, which stay sharp (graphics.hpp).
    if(target_ && target_->bloom())target_->set_bloom_strength(bloom_on()?bloom_strength_:0);
    const bool offscreen=target_ && target_->begin(w,h,using_motion_);
    if(window_msaa_ || (target_ && target_->samples()>0))glEnable(GL_MULTISAMPLE);else glDisable(GL_MULTISAMPLE);
    glDisable(GL_SCISSOR_TEST);
    glViewport(scene_rect.x,scene_rect.y,scene_rect.w,scene_rect.h);
    glClearColor(0,0,0,1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    {
        // [Graphics] TextureFilteringMode applies to the scene's world textures only.
        struct Swap {
            std::map<int,Sprite>& a; std::map<int,Sprite>& b; bool on;
            ~Swap() {if(on)a.swap(b);}
        } swap{textures_,scene_textures_,!scene_textures_.empty()};
        // Filtered texels have partial alpha at transparent (palette index 0)
        // edges. The first game discards below 0.5 there, which is exactly the
        // silhouette nearest sampling gives, without the dark fringe a lower
        // threshold lets through. Nearest texels are 0 or 1, so source99's
        // 0.2 is kept for it and its pixels are unchanged.
        if(swap.on) {textures_.swap(scene_textures_);glAlphaFunc(GL_GEQUAL,0.5f);}
        // Anisotropic modes: exact base texels when magnified; radial view
        // depth: fade by distance from the player (graphics.hpp).
        struct Bound {
            SceneShader* s;
            ~Bound() {if(s)s->end();}
        } bound{scene_shader_.get()};
        // Space has no distance fog: without crisp sampling it stays fixed
        // function, exactly as before the view depth existed.
        // Bloom needs the shader's emission output everywhere.
        // The surface views (developer switches) and the hold element need the
        // shader in every case.
        if(bound.s && !using_motion_ && !bound.s->features().crisp && !bound.s->features().bloom &&
           (!world_.sky.stars.empty() || (!bound.s->features().haze && !bound.s->features().radial)) &&
           bound.s->surface_view()==SURFACE_VIEW_NONE && !(bound.s->features().surface && (surface_elements_&~unsigned(SURFACE_LAMPS))))bound.s=nullptr;
        if(bound.s)bound.s->begin();
        frame_parts::mark(frame_parts::Part::setup);
        world_timer_begin();
        scene(sc,fl,panel);
        world_end();
        if(world) {
            glGetDoublev(GL_PROJECTION_MATRIX,world->projection.data());
            world->view=light_view_;
            world->read_depth();
        }
        if(bound.s) {bound.s->end();bound.s=nullptr;}
        if(swap.on)glAlphaFunc(GL_GREATER,0.2f);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_ALPHA_TEST);
    // [Graphics] Effects = medium: the craft engine jets' hot extent this frame (taken every frame, so it
    // never carries over), which feeds their own glare pass.
    int engine_glare[4];
    const bool engine_hot=remaster_.take_engine_glare_rect(engine_glare);
    if(offscreen) {
        const int rect[]={scene_rect.x,scene_rect.y,scene_rect.w,scene_rect.h};
        target_->set_blur_intensity(blur_intensity_);
        // [Graphics] Effects = medium: the hot layers' rectangle feeds the glare.
        int glare[4];
        target_->set_glare(remaster_.medium() && remaster_.glare_rect(glare)?glare:nullptr);
        target_->set_engine_glare(engine_hot?engine_glare:nullptr,remaster_.engine_glare_cut());
        target_->finish(using_motion_?rect:nullptr,rect);
    }
    if(window_msaa_)glDisable(GL_MULTISAMPLE);
    scene_gl::enable(GL_BLEND);
    scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    if(world)return; // Resolved scene only. Never draw the flight HUD in GPed.
    // Full-picture overlays cover the whole scene, including Hor+ side areas.
    const double left=160-160*layout_.extend, right=160+160*layout_.extend;
    glViewport(scene_rect.x,scene_rect.y,scene_rect.w,scene_rect.h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();glOrtho(left,right,252,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    auto full_picture=[&] {
        glBegin(GL_QUADS);glVertex2d(left,0);glVertex2d(right,0);glVertex2d(right,252);glVertex2d(left,252);glEnd();
    };
    if(sc.cinematic) {
        // Retained PAL Database frames have an active movie rectangle at
        // capture rows37..216 in the252-line canvas. Keep the scene projection
        // unchanged: these are masks, not a narrower camera field of view.
        scene_gl::disable(GL_TEXTURE_2D);glColor4f(0,0,0,1);
        glBegin(GL_QUADS);
        glVertex2d(left,0);glVertex2d(right,0);glVertex2d(right,37);glVertex2d(left,37);
        glVertex2d(left,217);glVertex2d(right,217);glVertex2d(right,252);glVertex2d(left,252);
        glEnd();glColor4f(1,1,1,1);
    }
    if(sc.cinematic || sc.success_scene_clock>=0) { // movie End or mission-success end state 4
        const int fade=movie_fade_intensity(sc.source_clock(),sc.cinematic_fade_clock);
        if(fade>0) {
            // PSX semi-transparency mode2 subtracts foreground RGB from the
            // background. Multiplicative alpha would leave bright pixels too bright.
            scene_gl::disable(GL_TEXTURE_2D);scene_gl::blend_func(GL_ONE,GL_ONE);
            blend_equation_(GL_FUNC_REVERSE_SUBTRACT);glColor4f(fade/255.f,fade/255.f,fade/255.f,1);
            full_picture();
            blend_equation_(GL_FUNC_ADD);scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        }
    }
    const int clock=pal_clock(panel.elapsed_fields);
    if(fl.dock_start>=0 && panel.screen==Screen::flight) {
        // Story 14's chase view: two contracting green strips flank the
        // status text at PAL rows 194..200. The white flash covers this layer.
        const double width=128*std::clamp(1.-(clock-fl.dock_start)/6500.,0.,1.);
        scene_gl::disable(GL_TEXTURE_2D);
        auto strip=[](double rim,double centre) {
            glBegin(GL_QUADS);
            glColor4f(0,1,0,0);glVertex2d(rim,194);glVertex2d(rim,201);
            glColor4f(0,1,0,1);glVertex2d(centre,201);glVertex2d(centre,194);
            glEnd();
        };
        strip(140-width,140);strip(190+width,190);
        glColor3ub(240,24,0);instrument_text("REARMING",142,194);
    }
    // Story 14: the two white pulses first appear four scanout fields after
    // the camera register changes. Match the measured RGB555 dark-background
    // ramp, separately from the immediate logical 1200-clock flash.
    const int dock_age=clock-panel.dock_flash_start;
    int dock_flash=0;
    if(panel.dock_flash_start>=0 && dock_age>=int(pal_clock(4))) {
        const int scan_age=dock_age-int(pal_clock(2));
        if(scan_age<1200)dock_flash=std::min(248,((255-scan_age*255/1200)*4/3)&~7);
    }
    const int flash=std::max(dock_flash,panel.destruction_flash.intensity(clock));
    if(flash>0) {
        // Orion's mode0 selects source ABR1: add RGB, then restore HUD blending.
        scene_gl::disable(GL_TEXTURE_2D);scene_gl::blend_func(GL_ONE,GL_ONE);
        glColor4f(flash/255.f,flash/255.f,flash/255.f,1);
        full_picture();
        scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    }
    // The HUD, briefing and pause panels keep the original 320x252 layout in
    // the centred 4:3 frame, aligned with the projected 3D scene.
    glViewport(hud_rect.x,hud_rect.y,hud_rect.w,hud_rect.h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();glOrtho(0,320,252,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    const GLboolean hud_textured=glIsEnabled(GL_TEXTURE_2D);
    GLint hud_texture=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&hud_texture);
    frame_parts::mark(frame_parts::Part::overlays);
    const bool hud_shown=!frame_parts::skip(frame_parts::Part::hud);
    if(hud_shown)hud(sc,fl,panel);
    // [Bloom] interface halo (docs/BLOOM.md#interface-bloom): the first game's
    // weaker HUD and panel bloom. The HUD is drawn again, from the same state,
    // into the emission target only; the picture above is not redrawn.
    if(hud_shown && offscreen && scene_shader_ && scene_shader_->features().bloom && target_->begin_interface(hud_rect.x,hud_rect.y,hud_rect.w,hud_rect.h)) {
        glViewport(hud_rect.x,hud_rect.y,hud_rect.w,hud_rect.h);
        glBindTexture(GL_TEXTURE_2D,GLuint(hud_texture));
        if(hud_textured)glEnable(GL_TEXTURE_2D);else glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        scene_shader_->begin(true);
        hud(sc,fl,panel,false);
        const bool emitted=scene_shader_->interface_emitted();
        scene_shader_->end();
        target_->finish_interface(emitted);
    }
    frame_parts::mark(frame_parts::Part::hud);
    // 80089870 draws 38-line bars in a 256-line frame. The PAL 252-line
    // capture clips one top and three bottom lines from that picture.
    using Entry=Scenario::Entry;
    const int opening_age=sc.entry_letterbox_open<0?-1:clock-sc.entry_letterbox_open;
    if(panel.screen==Screen::flight && (sc.entry!=Entry::none || (opening_age>=0 && opening_age<1000))) {
        glViewport(scene_rect.x,scene_rect.y,scene_rect.w,scene_rect.h);
        glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(left,right,252,0,-1,1);
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();
        scene_gl::disable(GL_TEXTURE_2D);scene_gl::enable(GL_BLEND);
        // 80018d44 starts mode 1 at clock zero. The unscripted opening
        // switches to mode 3 before the chase ends. The cockpit overlay
        // (800c8a80) subtracts a decreasing shade until clock 10500.
        int fade=0;
        if(sc.entry!=Entry::none && clock<2500)fade=255-clock*255/2500;
        if(sc.entry==Entry::chase && clock>5800)fade=std::clamp((clock-5800)*255/600,0,255);
        if(sc.entry==Entry::cockpit)fade=255-std::clamp(clock-6400,0,4100)*255/4100;
        if(fade) {
            scene_gl::blend_func(GL_ONE,GL_ONE);
            blend_equation_(GL_FUNC_REVERSE_SUBTRACT);glColor4f(fade/255.f,fade/255.f,fade/255.f,1);
            full_picture();blend_equation_(GL_FUNC_ADD);
        }
        scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glColor4f(0,0,0,1);
        const int bars=38-(opening_age<0?0:std::clamp(opening_age,0,1000)*38/1000);
        const int top=std::max(0,bars-1),bottom=252-std::max(0,bars-3);
        glBegin(GL_QUADS);
        glVertex2d(left,0);glVertex2d(right,0);glVertex2d(right,top);glVertex2d(left,top);
        glVertex2d(left,bottom);glVertex2d(right,bottom);glVertex2d(right,252);glVertex2d(left,252);
        glEnd();glColor4f(1,1,1,1);
    }
    finish_monitor();
}
namespace {
// Window coordinates to drawable pixels, top-down (HiDPI windows differ).
std::array<double,2> drawable_point(SDL_Window* window,int x,int y) {
    int ww=0,wh=0,dw=0,dh=0;
    SDL_GetWindowSize(window,&ww,&wh);SDL_GL_GetDrawableSize(window,&dw,&dh);
    if(ww<=0 || wh<=0)return {double(x),double(y)};
    return {(x+.5)*dw/ww,(y+.5)*dh/wh};
}
}
std::array<double,2> Renderer::hud_point(int window_x,int window_y) const {
    int w=0,h=0;SDL_GL_GetDrawableSize(window_,&w,&h);
    const auto& f=layout_.frame;
    if(f.w<=0 || f.h<=0)return {-1,-1};
    auto d=drawable_point(window_,window_x,window_y);
    if(monitor_ && monitor_->active()) {
        d=monitor_->source_point(d[0],d[1]);
        if(d[0]<0)return {-1,-1};
    }
    // The HUD's 320x252 canvas fills the frame; GL rows count from the bottom.
    return {(d[0]-f.x)*320/f.w,(d[1]-(h-f.y-f.h))*252/f.h};
}
Renderer::DebugHit Renderer::debug_hit(const Panel& p,int window_x,int window_y) const {
    DebugHit hit;
    const auto [hx,hy]=hud_point(window_x,window_y);
    if(p.campaign) {
        const double x=hx*512/320,y=hy*256/252;
        const auto& c=*p.campaign;
        if(y>=220 && y<244) {
            if(x>=40 && x<200) {hit.kind=5;return hit;}
            if(x>=310 && x<476) {hit.kind=6;return hit;}
        }
        if(c.phase==Panel::Campaign::Phase::slots) {
            for(int i=0;i<4;++i)if(x>=215 && x<276 && y>=131+i*18 && y<149+i*18) {
                hit.kind=4;hit.index=i;return hit;
            }
        } else if(c.phase==Panel::Campaign::Phase::overwrite && y>=164 && y<184) {
            if(x>=206 && x<254) {hit.kind=4;hit.index=0;return hit;}
            if(x>=272 && x<320) {hit.kind=4;hit.index=1;return hit;}
        }
        return hit;
    }
    if(p.debug_list) {
        const auto& l=*p.debug_list;
        for(int i=0;i<debug_list_rows && l.first+i<int(l.rows.size());++i) {
            const double y=48+i*10.0;
            if(hx>=36 && hx<284 && hy>=y-1 && hy<y+9) {hit.kind=1;hit.index=l.first+i;return hit;}
        }
    }
    if(p.demo_bar) {
        if(hy>=228 && hy<244) {
            for(int b=0;b<5;++b)if(hx>=12+b*16 && hx<26+b*16) {hit.kind=2;hit.index=b;return hit;}
            if(hx>=296 && hx<308) {hit.kind=2;hit.index=5;return hit;}
            if(hx>=96 && hx<=236) {hit.kind=3;hit.fraction=std::clamp((hx-96)/140,0.0,1.0);return hit;}
        }
    }
    return hit;
}
int Renderer::panel_item_at(const Panel& p,int window_x,int window_y) const {
    const auto [hx,hy]=hud_point(window_x,window_y);
    if(hx<0 && hy<0)return -1;
    const auto boxes=panel_item_boxes(p);
    for(std::size_t i=0;i<boxes.size();++i) {
        const auto& b=boxes[i];
        if(hx>=b[0] && hx<b[0]+b[2] && hy>=b[1] && hy<b[1]+b[3])return int(i);
    }
    return -1;
}
void Renderer::pointer(int window_x,int window_y) const {
    int w=0,h=0;
    SDL_GL_GetDrawableSize(window_,&w,&h);
    if(w<=0 || h<=0)return;
    auto d=drawable_point(window_,window_x,window_y);
    if(monitor_ && monitor_->active()) {
        d=monitor_->source_point(d[0],d[1]);
        if(d[0]<0)return;
    }
    // GP1 uses a 32x32 sprite on a 640x480 canvas, hotspot (16,16).
    // Convert the SDL window point to drawable pixels once (HiDPI included).
    glViewport(0,0,w,h);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,w,h,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    scene_gl::disable(GL_DEPTH_TEST);
    scene_gl::disable(GL_ALPHA_TEST);
    scene_gl::enable(GL_BLEND);
    scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1,1,1,1);
    const double size=32.0*layout_.frame.h/480.0;
    sprite(-2,d[0]-size/2,d[1]-size/2,size,size);
}
void Renderer::fps_counter(std::string_view label) const {
    int w=0,h=0;
    SDL_GL_GetDrawableSize(window_,&w,&h);
    if(w<=0 || h<=0)return;
    // The game picture of the last frame: the Hor+ scene, or the 4:3 frame.
    const auto& r=layout_.scene;
    const auto l=fps_layout(r.x,h-(r.y+r.h),r.w,r.h,label.size());
    if(!l)return;
    glViewport(0,0,w,h);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,w,h,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    scene_gl::disable(GL_TEXTURE_2D);
    scene_gl::disable(GL_BLEND);glDisable(GL_POINT_SMOOTH);
    glPointSize(1);glColor4f(1,1,1,1);
    glBegin(GL_POINTS);
    for(const auto& p:fps_pixels(*l,label))glVertex2f(float(p[0])+.5f,float(p[1])+.5f);
    glEnd();
    scene_gl::enable(GL_BLEND);
}
DisplayLayout Renderer::layout_for(bool cinematic) const {
    int w=0,h=0;
    SDL_GL_GetDrawableSize(window_,&w,&h);
    if(w<=0 || h<=0)return {};
    const auto layout=presentation_.widescreen ? (cinematic ? cinematic_layout(w,h) : widescreen_layout(w,h)) : original_layout(w,h);
    return screen_adjusted(layout,screen_offset_x_,screen_offset_y_);
}
void Renderer::capture(const std::filesystem::path& file) const {
    int w=viewport_[2],h=viewport_[3];
    std::vector<unsigned char> data(static_cast<size_t>(w)*h*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(viewport_[0],viewport_[1],w,h,GL_RGB,GL_UNSIGNED_BYTE,data.data());
    std::ofstream out(file,std::ios::binary);
    out<<"P6\n"<<w<<" "<<h<<"\n255\n";
    for (int y=h-1;y>=0;--y) out.write(reinterpret_cast<const char*>(data.data()+size_t(y)*w*3),w*3);
    if (!out) throw std::runtime_error("Cannot save native capture " + file.u8string());
}
} // namespace woj::mission
