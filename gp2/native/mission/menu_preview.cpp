// Original standalone briefing/loadout previews; never use the flight model.
#include "render.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace woj::mission {
namespace {
struct PreviewReader {
    std::ifstream stream;
    explicit PreviewReader(const std::filesystem::path& path):stream(path,std::ios::binary) {if(!stream)throw std::runtime_error("Missing menu preview cache: "+path.u8string());}
    void bytes(void* p,std::size_t size){if(!stream.read(static_cast<char*>(p),size))throw std::runtime_error("Truncated menu preview cache");}
    template<class T>T scalar(){T value{};bytes(&value,sizeof value);return value;}
    unsigned count(unsigned limit){const auto n=scalar<std::uint32_t>();if(n>limit)throw std::runtime_error("Invalid menu preview count");return n;}
};
}
void Renderer::frontend_model(const std::filesystem::path& assets,int group,int model,bool briefing,float angle,int depth,bool clip_to_panel) {
    const auto path=assets/"menu"/"previews"/(std::to_string(group)+".bin");
    if(path!=preview_path_) {
        PreviewReader in(path);char header[8];in.bytes(header,8);
        if(std::memcmp(header,"WOJPRV1\0",8))throw std::runtime_error("Invalid menu preview header");
        // Parse all CPU data before replacing the current group's GL resources.
        std::map<int,WorldTexture> images;std::map<int,unsigned> modes;std::map<int,PreviewMesh> meshes;
        GLint previous_texture=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous_texture);
        const auto count=in.count(4096);
        for(unsigned i=0;i<count;++i) {
            const auto id=in.count(65535);WorldTexture image;image.width=in.scalar<std::uint16_t>();image.height=in.scalar<std::uint16_t>();
            const auto mode=in.count(3);
            if(!image.width||!image.height||image.width>1024||image.height>1024||images.count(id))throw std::runtime_error("Invalid menu preview texture");
            image.rgba.resize(image.width*image.height*4u);in.bytes(image.rgba.data(),image.rgba.size());images.emplace(id,std::move(image));modes.emplace(id,mode);
        }
        const auto nmodels=in.count(256);
        for(unsigned i=0;i<nmodels;++i) {
            const auto id=in.count(65535);PreviewMesh entry;entry.scale=in.count(65535);
            if(!entry.scale||meshes.count(id))throw std::runtime_error("Invalid menu preview model");
            const auto nbatches=in.count(4096);
            for(unsigned j=0;j<nbatches;++j) {
                const auto material=in.scalar<std::int32_t>();const auto n=in.count(200000);
                if(n%3||(material!=-1&&!images.count(material)))throw std::runtime_error("Invalid menu preview batch");
                auto& mesh=entry.mesh;const auto first=mesh.vertices.size();mesh.batches.push_back({material,unsigned(first),n});
                for(unsigned k=0;k<n;++k){WorldVertex vertex;std::array<std::int16_t,4> normal;in.bytes(&vertex,sizeof vertex);in.bytes(normal.data(),sizeof normal);const std::array<float,8> values{vertex.x,vertex.y,vertex.z,vertex.u,vertex.v,vertex.r,vertex.g,vertex.b};for(float value:values)if(!std::isfinite(value))throw std::runtime_error("Non-finite menu preview vertex");mesh.vertices.push_back(vertex);mesh.normals.push_back(normal);}
                for(unsigned k=0;k<n/3;++k)mesh.face_flags.push_back(in.scalar<std::uint16_t>());
            }
            meshes.emplace(id,std::move(entry));
        }
        if(in.stream.peek()!=EOF)throw std::runtime_error("Trailing menu preview data");
        for(const auto& [id,texture]:preview_textures_)glDeleteTextures(1,&texture.name);
        preview_textures_.clear();preview_models_=std::move(meshes);preview_blends_=std::move(modes);
        for(const auto& [id,image]:images) {
            Sprite texture{};texture.width=image.width;texture.height=image.height;glGenTextures(1,&texture.name);glBindTexture(GL_TEXTURE_2D,texture.name);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,image.width,image.height,0,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());preview_textures_.emplace(id,texture);
        }
        glBindTexture(GL_TEXTURE_2D,GLuint(previous_texture));preview_path_=path;
    }
    if(!preview_models_.count(model))throw std::runtime_error("Unknown original menu preview model");
    // Original callbacks 8005e164/8005e57c. Same two light directions, source
    // angles, source scale cancellation and projection origins; no auto-fit.
    const double yaw=angle*3.14159265358979323846/180.;
    const double pitch=(briefing?-3500:-4961)*6.2831853071795864769/65536.;
    const double cy=std::cos(yaw),sy=std::sin(yaw),cp=std::cos(pitch),sp=std::sin(pitch);
    auto rotated=[&](double x,double y,double z){const double xx=cy*x+sy*z,zz=-sy*x+cy*z;return std::array<double,3>{xx,cp*y-sp*zz,sp*y+cp*zz};};
    glPushAttrib(GL_ALL_ATTRIB_BITS);glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    const double cx=briefing?108:114,centre_y=briefing?197:71,near=10,h=256,v=h*11274/16384.;
    glFrustum(-cx*near/h,(512-cx)*near/h,-(256-centre_y)*near/v,centre_y*near/v,near,200000);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glScaled(1,1,-1);glTranslated(0,0,depth);glRotated(pitch*180/3.14159265358979323846,1,0,0);glRotated(angle,0,1,0);
    glDisable(GL_SCISSOR_TEST);glDepthMask(GL_TRUE);glClear(GL_DEPTH_BUFFER_BIT);
    if(clip_to_panel) {
        // Project the mask into the active menu framebuffer (also used by the CRT).
        GLint vport[4];glGetIntegerv(GL_VIEWPORT,vport);
        const int left=briefing?18:16,top=briefing?159:12,right=briefing?202:217,bottom=briefing?223:115;
        glScissor(vport[0]+left*vport[2]/512,vport[1]+(256-bottom)*vport[3]/256,
                  (right-left)*vport[2]/512,(bottom-top)*vport[3]/256);
        glEnable(GL_SCISSOR_TEST);
    }
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.2f);glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(GL_CW);glDisable(GL_FOG);glDisable(GL_LIGHTING);glDisable(GL_MULTISAMPLE);
    auto draw=[&](int id){
        const auto found=preview_models_.find(id);if(found==preview_models_.end())throw std::runtime_error("Missing original menu preview companion");
        const auto& entry=found->second;const auto& mesh=entry.mesh;
        const unsigned scale=briefing&&(id==278||id==3365)?300:65536/entry.scale;
        glPushMatrix();glScaled(scale/256.,scale/256.,scale/256.);
        for(int pass=0;pass<2;++pass) {
            if(pass){glEnable(GL_BLEND);glDepthMask(GL_FALSE);}else{glDisable(GL_BLEND);glDepthMask(GL_TRUE);}
            for(const auto& batch:mesh.batches) {
                const bool textured=batch.texture!=-1;
                if(textured){glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,preview_textures_.at(batch.texture).name);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);glTexEnvf(GL_TEXTURE_ENV,GL_RGB_SCALE,2);}else glDisable(GL_TEXTURE_2D);
                if(pass){const unsigned mode=textured?preview_blends_.at(batch.texture):1;blend_equation_(mode==2?GL_FUNC_REVERSE_SUBTRACT:GL_FUNC_ADD);if(mode==0||mode==3){const float gain=mode==0?.5f:.25f;blend_colour_(gain,gain,gain,gain);glBlendFunc(GL_CONSTANT_COLOR,mode==0?GL_CONSTANT_COLOR:GL_ONE);}else glBlendFunc(GL_ONE,GL_ONE);}
                glBegin(GL_TRIANGLES);
                for(unsigned i=batch.first;i<batch.first+batch.count;++i) {
                    if(bool(mesh.face_flags[i/3]&0x100)!=bool(pass))continue;
                    const auto& vertex=mesh.vertices[i];const auto& normal=mesh.normals[i];double shade[3]={127,127,127};
                    if(normal[3]) {
                        const auto n=rotated(normal[0]/16384.,normal[1]/16384.,normal[2]/16384.);
                        const double a=briefing?std::max(0.,-n[1]):0,b=std::max(0.,(11585*n[1]-8192*n[2])/16384.);
                        // GTE neutral modulation is127: original colour matrix uses
                        // RGB<<4, followed by (127*light)>>12.
                        for(int k=0;k<3;++k){const int light=int(255*16*a+(briefing||k==2?255:230)*16*b);shade[k]=std::clamp((127*light)>>12,0,255);}
                    } else if(batch.texture==-1)shade[0]=shade[1]=shade[2]=128;
                    glColor3d(vertex.r*shade[0]/(textured?256:128),vertex.g*shade[1]/(textured?256:128),vertex.b*shade[2]/(textured?256:128));glTexCoord2f(vertex.u,vertex.v);glVertex3f(vertex.x,vertex.y,vertex.z);
                }
                glEnd();
            }
        }
        glPopMatrix();
    };
    draw(model);if(briefing&&model==782)draw(783);
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);glPopAttrib();
}
} // namespace woj::mission
