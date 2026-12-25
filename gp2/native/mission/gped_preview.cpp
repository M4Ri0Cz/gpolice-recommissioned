// Small C interface for Gtk.GLArea. GTK owns the context and destination.
// All texture matching and postprocessing use the native player's functions.
#define GL_GLEXT_PROTOTYPES
#include "graphics.hpp"
#include "bloom_catalog.hpp"
#include "palette_gamma.hpp"
#include <cstdio>
#include <exception>

using namespace woj::mission;
#define GPED_API extern "C" __attribute__((visibility("default")))
namespace {
struct RestoreFramebuffer {
    GLint id=0;
    RestoreFramebuffer() {glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&id);}
    ~RestoreFramebuffer() {glBindFramebuffer(GL_FRAMEBUFFER,id);}
};
GraphicsCaps caps() {
    GraphicsCaps result;
    result.framebuffers=result.post_processing=true; // GL 3.2 or later
    glGetIntegerv(GL_MAX_SAMPLES,&result.max_samples);
    return result;
}
}

GPED_API int gped_samples(int samples) {
    RestoreFramebuffer restore;
    try {
        SceneTarget probe(samples==2?woj::display::AntiAliasing::msaa2:woj::display::AntiAliasing::msaa4,caps());
        return probe.samples()==samples;
    } catch(...) {return 0;}
}

GPED_API SceneTarget* gped_open(int aa,int strength,int flare) {
    RestoreFramebuffer restore;
    try {
        auto target=std::make_unique<SceneTarget>(static_cast<woj::display::AntiAliasing>(aa),caps(),strength || flare);
        for(const auto& note:target->notes())std::fprintf(stderr,"[GPed] %s\n",note.c_str());
        target->set_bloom_strength(strength);
        target->set_lens_flare(flare);
        return target.release();
    } catch(const std::exception& e) {
        std::fprintf(stderr,"[GPed] Cannot open postprocessing: %s\n",e.what());
        return nullptr;
    }
}

GPED_API void gped_close(SceneTarget* target) {
    RestoreFramebuffer restore;
    delete target;
}

GPED_API int gped_begin(SceneTarget* target,int width,int height) {
    GLint id=0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&id);
    try {
        if(target && target->begin(width,height,false))return id;
    } catch(const std::exception& e) {
        std::fprintf(stderr,"[GPed] Cannot prepare 3D targets: %s\n",e.what());
    }
    glBindFramebuffer(GL_FRAMEBUFFER,id);
    return -1;
}

GPED_API void gped_finish(SceneTarget* target,int destination,int x,int y,int width,int height) {
    if(destination<0)return;
    const int rect[]={x,y,width,height};
    target->finish(nullptr,rect,destination);
}

// The editor does not keep a second atlas. Use the native mask at upload,
// and keep alpha-test coverage in the regular image.
GPED_API void gped_material(int id,int w,int h,unsigned char* pixels,unsigned char* emission,int gamma) {
    try {
        bloom::Emission source;
        const bool lit=bloom::emission_for(id,w,h,pixels,source)==bloom::Match::matched;
        const auto table=gamma_palette_table(gamma);
        for(int i=0;i<w*h;++i) {
            auto* texel=pixels+4*i;
            if(lit && (source.mask.empty() || source.mask[i]))emission[i]=static_cast<unsigned char>(255*source.gain+.5f);
            if(gamma && texel[3])for(int j=0;j<3;++j)texel[j]=table[texel[j]>>2];
        }
    } catch(const std::exception& e) {
        std::fprintf(stderr,"[GPed] Cannot prepare material: %s\n",e.what());
    }
}
