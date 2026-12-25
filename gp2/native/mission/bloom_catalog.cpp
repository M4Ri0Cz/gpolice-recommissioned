#include "bloom_catalog.hpp"
#include <algorithm>

namespace woj::mission::bloom {
namespace {
constexpr Source rows[]={
#include "bloom_catalog.inc"
};
}
const Source* find(int id) {
    const auto at=std::lower_bound(std::begin(rows),std::end(rows),id,[](const Source& s,int v){return s.id<v;});
    return at!=std::end(rows) && at->id==id ? at : nullptr;
}
std::size_t size() {return std::size(rows);}
std::uint64_t fingerprint(const unsigned char* rgba,std::size_t bytes) {
    std::uint64_t h=0xcbf29ce484222325ull;
    for(std::size_t i=0;i<bytes;++i) {
        unsigned byte=rgba[i];
        if((i&3)!=3 && byte<=4)byte=0;
        h=(h^byte)*0x100000001b3ull;
    }
    return h;
}
bool selected(const Source& s,int x,int y,const unsigned char* p) {
    const int r=p[0],g=p[1],b=p[2],a=p[3];
    if(!a)return false;
    if(s.rect_count) {
        bool inside=false;
        for(int i=0;i<s.rect_count;++i) {
            const auto& q=s.rects[i];
            inside=inside || (x>=q.left && x<q.right && y>=q.top && y<q.bottom);
        }
        if(!inside)return false;
    }
    const double t=s.threshold;
    const int hi=std::max({r,g,b}),lo=std::min({r,g,b});
    switch(s.rule) {
    case Rule::full: return true;
    case Rule::chromatic: return hi>=t && hi-lo>=16;
    case Rule::warm: return r>=t && g>=t*.75 && r>=g*.9 && g>=b*1.15;
    case Rule::neutral: return lo>=t;
    case Rule::bright: return hi>=t;
    case Rule::red: return r>=t && r>=g*1.8 && r>=b*1.8;
    case Rule::cool: return std::max(g,b)>=t && std::max(g,b)>=r*1.5;
    case Rule::signal: return (r>=t && r>=g*1.8 && r>=b*1.8) || (g>=t && g>=r*1.4 && g>=b*1.4);
    }
    return false;
}
Match emission_for(int id,int width,int height,const unsigned char* rgba,Emission& out) {
    const auto* s=find(id);
    if(!s)return Match::none;
    const std::size_t bytes=std::size_t(width)*height*4;
    if(s->width!=width || s->height!=height || fingerprint(rgba,bytes)!=s->fnv64)return Match::different_image;
    out.gain=s->gain;
    out.mask.clear();
    if(s->rule!=Rule::full || s->rect_count) {
        out.mask.resize(std::size_t(width)*height);
        for(int y=0;y<height;++y)for(int x=0;x<width;++x)
            out.mask[std::size_t(y)*width+x]=selected(*s,x,y,rgba+(std::size_t(y)*width+x)*4)?255:0;
    }
    return Match::matched;
}
}
