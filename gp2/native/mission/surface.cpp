#include "surface.hpp"
#include "bloom_catalog.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace woj::mission::surface {
namespace {
constexpr Row catalogue[]={
#include "surface_catalog.inc"
};
}
const Row* rows() {return catalogue;}
std::size_t size() {return std::size(catalogue);}

int class_for(int id,int width,int height,const unsigned char* rgba,bool* different) {
    if(different)*different=false;
    const auto at=std::lower_bound(std::begin(catalogue),std::end(catalogue),id,[](const Row& r,int v){return r.id<v;});
    if(at==std::end(catalogue) || at->id!=id)return SURFACE_CLASS_NONE;
    if(!rgba || width<=0 || height<=0 || at->width!=width || at->height!=height ||
       bloom::fingerprint(rgba,std::size_t(width)*std::size_t(height)*4)!=at->fnv64) {
        if(different)*different=true;
        return SURFACE_CLASS_NONE;
    }
    return at->surface_class;
}

Switches parse(const char* surface,const char* view,const char* timers,const char* alternate,std::vector<std::string>& warnings) {
    Switches s;
    if(surface && !std::strcmp(surface,"off"))s.off=true;
    else if(surface && *surface) {
        if(!std::strcmp(surface,"none")) {s.set=s.program=true;}
        else {
            unsigned named=0;bool bad=false;
            for(const char* p=surface;*p && !bad;) {
                const std::size_t n=std::strcspn(p,",");
                unsigned i=0;
                for(;i<SURFACE_ELEMENT_COUNT;++i){const char* name=surface_element_name(i);if(std::strlen(name)==n && !std::strncmp(p,name,n))break;}
                if(i==SURFACE_ELEMENT_COUNT || !n)bad=true;else named|=1u<<i;
                p+=n;if(*p==',')++p;
            }
            if(bad || !named)warnings.push_back(std::string("[effects] WOJ_SURFACE accepts off, none or a list of lamps,hold,metal,edge,dome,smoke; ignoring \"")+surface+"\"");
            else {
                s.set=s.program=true;s.named=named;
                for(unsigned i=0;i<SURFACE_ELEMENT_COUNT;++i)if((named&~SURFACE_ELEMENTS_BUILT)&(1u<<i))
                    warnings.push_back(std::string("[effects] WOJ_SURFACE: the ")+surface_element_name(i)+" element is not built yet; it draws nothing");
            }
        }
    }
    if(view && *view) {
        if(!std::strcmp(view,"class"))s.view=SURFACE_VIEW_CLASS;
        else if(!std::strcmp(view,"layers"))s.view=SURFACE_VIEW_LAYERS;
        else if(!std::strcmp(view,"layers2"))s.view=SURFACE_VIEW_LAYERS2;
        else if(!std::strcmp(view,"light"))s.view=view_light;
        else warnings.push_back(std::string("[effects] WOJ_SURFACE_VIEW accepts class, layers, layers2 or light; ignoring \"")+view+"\"");
        if(s.view)s.program=true;
    }
    if(timers && *timers && std::strcmp(timers,"0") && std::strcmp(timers,"off")) {
        if(!std::strcmp(timers,"1"))s.timers=true;
        else warnings.push_back(std::string("[surface-timers] WOJ_SURFACE_TIMERS accepts 0 or 1; ignoring \"")+timers+"\"");
    }
    if(alternate && *alternate) {
        char* end=nullptr;const long n=std::strtol(alternate,&end,10);
        if(end && !*end && n>=1 && n<=100000)s.alternate=int(n);
        else warnings.push_back(std::string("[effects] WOJ_SURFACE_ALTERNATE accepts a number of frames from 1; ignoring \"")+alternate+"\"");
    }
    return s;
}

const Switches& switches() {
    static const Switches s=[] {
        std::vector<std::string> warnings;
        const auto out=parse(std::getenv("WOJ_SURFACE"),std::getenv("WOJ_SURFACE_VIEW"),std::getenv("WOJ_SURFACE_TIMERS"),
                             std::getenv("WOJ_SURFACE_ALTERNATE"),warnings);
        for(const auto& line:warnings)std::cerr<<line<<'\n';
        return out;
    }();
    return s;
}

unsigned elements(const Switches& s,int effects_level,bool surface_stage) {
    unsigned e=(s.off?0u:s.set?s.named:surface_effects_elements(effects_level))&SURFACE_ELEMENTS_BUILT;
    if(!surface_stage)e&=SURFACE_LAMPS;
    return e;
}

Program program_for(const Switches& s,unsigned elements,bool stepped) {
    Program p;
    p.general=s.view!=SURFACE_VIEW_NONE || (s.set && !s.named);
    p.elements=p.general?0u:elements&SURFACE_ELEMENTS_BUILT&~(SURFACE_LAMPS|(stepped?0u:unsigned(SURFACE_HOLD)));
    p.needed=p.general || p.elements;
    return p;
}

} // namespace woj::mission::surface
