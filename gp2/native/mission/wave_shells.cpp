// The spherical wave (wave_shells.hpp): one shell's corners and triangles, its sheet, and RemasterEffects' part.
#include "wave_shells.hpp"
#include "graphics.hpp"
#include "remaster_effects.hpp"
#include "../../../shared/weapon_cooling.hpp"
#include <zlib.h>
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdio>

namespace woj::mission::wave_shells {
namespace {
#include "wave_shell_assets.inc"
static_assert(SHEET_COPIES==SHEET_LEVELS);
constexpr Look LOOK={{LEVEL_HARBINGER,LEVEL_MORTAR},SURFACE_SPAN,NEAR_FROM,FAR_BELOW};
float mix(float a,float b,float t) {return a+(b-a)*t;}
}
const Look& look() {return LOOK;}
void around(const float normal[3],const double at[3],double out[PROBES][3]) {
    float e1[3]{},e2[3]{};
    cooling::plane_axes(normal,e1,e2);
    for(int i=0;i<PROBES;++i) {
        const bool outer=i>=PROBES/2;
        const double turn=(double(i%(PROBES/2))+(outer?.5:0.))*2*3.14159265358979323846/(PROBES/2),far=outer?PROBE_OUTER:PROBE_INNER,c=std::cos(turn)*far,s=std::sin(turn)*far;
        for(int k=0;k<3;++k)out[i][k]=at[k]+e1[k]*c+e2[k]*s+normal[k]*PROBE_FRONT;
    }
}
float last_radius(bool dome) {return RADIUS*float(WAVE_SHELL_SIZES[0]/(dome?5:4))/256.f;}
int version(float share,float eye) {
    const auto& l=look();
    return eye<1.5f || share>=l.near_from?0:share>=l.far_below?1:2;
}
Count build(const Shell& s,std::vector<Vertex>& vertices,std::vector<std::uint16_t>& indices) {
    const auto& l=look();
    const Mesh& mesh=meshes[s.dome][std::clamp(s.version,0,2)];
    const unsigned n=mesh.corners,t=mesh.triangles,frame=n*STRIPS;
    const float at=float(std::clamp(s.progress,0.,1.))*float(FRAMES-1);
    const int a=std::min(int(at),FRAMES-2);const float f=at-float(a);
    const std::int16_t *p0=mesh.position+std::size_t(a)*frame*3,*p1=p0+frame*3;
    const std::uint8_t *k0=mesh.fade+std::size_t(a)*frame,*k1=k0+frame;
    // The dome's strands draw back: its v moves too.
    const std::uint16_t *v0=mesh.v+(mesh.drawn?std::size_t(a)*frame:0),*v1=v0+(mesh.drawn?frame:0);
    // The engine's fade (MeshEffect::shade) without its steps: whole at birth, half after a third, none at the end.
    const float age=float(std::clamp(s.progress,0.,1.)),fade=age<1.f/3.f?1.f-1.5f*age:.5f-.75f*(age-1.f/3.f);
    const float light=fade*mix(RISE[s.dome][a],RISE[s.dome][a+1],f)*l.level[s.dome];
    float colour[3],most=0;
    for(int c=0;c<3;++c){colour[c]=s.colour[c]*light;most=std::max(most,colour[c]);}
    // Twice: at double the light where no channel would be cut off, else the same corners with their triangles two times.
    int passes=1;
    if(s.twice){if(most*2.f<=255.f)for(float& c:colour)c*=2.f;else passes=2;}
    // The Mortar's orange shell turns the other way: mirrored, so that its crisp side leads too.
    const float grown=s.scale/POSITION_UNIT,m[9]={float(s.placed[0])*(s.dome && s.number==2?-grown:grown),float(s.placed[1])*(s.dome && s.number==2?-grown:grown),
        float(s.placed[2])*(s.dome && s.number==2?-grown:grown),float(s.placed[4])*grown,float(s.placed[5])*grown,float(s.placed[6])*grown,
        float(s.placed[8])*grown,float(s.placed[9])*grown,float(s.placed[10])*grown};
    const float centre[3]={float(s.placed[12]),float(s.placed[13]),float(s.placed[14])};
    const float radius=RADIUS*s.scale;
    const float behind=s.normal[0]*s.point[0]+s.normal[1]*s.point[1]+s.normal[2]*s.point[2],span=l.span*radius,foot=l.span*RADIUS*POSITION_UNIT;
    Count count;
    std::array<float,STRIP_CORNERS> height{};
    for(unsigned strip=0;strip<unsigned(STRIPS);++strip) {
        const unsigned first=strip*n,base=unsigned(vertices.size());
        unsigned outside=31;bool above=!s.surface,facing=false;
        vertices.resize(base+n);
        Vertex* out=&vertices[base];
        for(unsigned i=0;i<n;++i) {
            const std::int16_t *q0=p0+(first+i)*3,*q1=p1+(first+i)*3;
            const float x=mix(q0[0],q1[0],f),y=mix(q0[1],q1[1],f),z=mix(q0[2],q1[2],f);
            Vertex& v=out[i];
            v.x=m[0]*x+m[3]*y+m[6]*z+centre[0];v.y=m[1]*x+m[4]*y+m[7]*z+centre[1];v.z=m[2]*x+m[5]*y+m[8]*z+centre[2];
            v.u=z;   // until the colours are known
            const float w=-v.z,cx=s.view[0]*v.x+s.view[1]*v.z,cy=s.view[2]*v.y+s.view[3]*v.z;
            outside&=unsigned(w<s.near)|unsigned(cx>w)<<1|unsigned(cx<-w)<<2|unsigned(cy>w)<<3|unsigned(cy<-w)<<4;
            // It lies on the sphere, so its outward normal is its way from the centre.
            facing|=(v.x-centre[0])*v.x+(v.y-centre[1])*v.y+(v.z-centre[2])*v.z<0;
            if(s.surface){height[i]=s.normal[0]*v.x+s.normal[1]*v.y+s.normal[2]*v.z-behind;above|=height[i]>0;}
        }
        // Out of view, wholly behind the surface, or turned away: only the outward side is seen, as of the original's.
        if(outside || !above || !facing){vertices.resize(base);continue;}
        count.made+=t;
        for(unsigned i=0;i<n;++i) {
            Vertex& v=out[i];
            float keep=mix(k0[first+i],k1[first+i],f)*(1.f/255.f);
            if(s.dome)keep*=std::clamp(v.u/foot,0.f,1.f);   // it rises out of its own ground
            if(s.surface)keep*=std::clamp(height[i]/span,0.f,1.f);
            for(int c=0;c<3;++c)v.rgb[c]=std::uint8_t(std::min(colour[c]*keep,255.f)+.5f);
            v.u=float(mesh.u[first+i])/UV_ONE+UV_SHIFT[s.number];
            const float along=mix(v0[first+i],v1[first+i],f)/UV_ONE;   // beyond the sheet it is black (the sampler's clamp)
            v.v=UV_FLIP[s.number]?1.f-along:along;
        }
        const std::size_t from=indices.size();
        auto lit=[&](unsigned i){return out[i].rgb[0] | out[i].rgb[1] | out[i].rgb[2];};
        // A triangle is seen when its own middle faces the eye, as the original's faces are: at the outline none folds back.
        // Three times the middle against three times the centre: no division.
        auto faces=[&](const std::uint8_t* tri) {
            const Vertex &a=out[tri[0]],&b=out[tri[1]],&c=out[tri[2]];
            const float x=a.x+b.x+c.x,y=a.y+b.y+c.y,z=a.z+b.z+c.z;
            return (x-3*centre[0])*x+(y-3*centre[1])*y+(z-3*centre[2])*z<0;
        };
        for(unsigned j=0;j<t;++j) {
            const std::uint8_t* tri=mesh.index+j*3;
            if(!faces(tri) || !(lit(tri[0]) | lit(tri[1]) | lit(tri[2])))continue;
            if(!s.surface || (height[tri[0]]>=0 && height[tri[1]]>=0 && height[tri[2]]>=0)) {
                for(int c=0;c<3;++c)indices.push_back(std::uint16_t(base+tri[c]));
                continue;
            }
            // It goes through the surface: cut there, with black corners at the cut. (Uncut, the surface would cut the
            // streak off at a third of its brightness, in a straight line.)
            unsigned part[4],parts=0;
            for(int c=0;c<3;++c) {
                const unsigned i=tri[c],k=tri[(c+1)%3];
                if(height[i]>=0)part[parts++]=base+i;
                if((height[i]>=0)==(height[k]>=0))continue;
                // From the corner above to the one below, whichever way round: two triangles share the same new corner.
                const unsigned up=height[i]>=0?i:k,down=up==i?k:i;
                const Vertex p=out[up],q=out[down];const float share=height[up]/(height[up]-height[down]);
                part[parts++]=unsigned(vertices.size());
                vertices.push_back({mix(p.x,q.x,share),mix(p.y,q.y,share),mix(p.z,q.z,share),mix(p.u,q.u,share),mix(p.v,q.v,share),{0,0,0}});
                out=&vertices[base];
            }
            for(unsigned c=2;c<parts;++c){indices.push_back(std::uint16_t(part[0]));indices.push_back(std::uint16_t(part[c-1]));indices.push_back(std::uint16_t(part[c]));}
        }
        const std::size_t to=indices.size();
        if(from==to){vertices.resize(base);continue;}
        if(passes==2){indices.resize(to+(to-from));std::copy_n(indices.begin()+std::ptrdiff_t(from),to-from,indices.begin()+std::ptrdiff_t(to));}
        count.sent+=unsigned(indices.size()-from)/3;count.again+=passes==2?unsigned(to-from)/3:0;count.corners+=unsigned(vertices.size())-base;++count.strips;
    }
    return count;
}
std::vector<std::uint8_t> sheet(const std::uint8_t* curve,int& width,int& height) {
    width=SHEET_W;height=SHEET_H;
    std::vector<std::uint8_t> levels(SHEET_BYTES);
    uLongf size=uLongf(levels.size());
    if(uncompress(levels.data(),&size,sheet_packed,SHEET_PACKED)!=Z_OK || size!=levels.size())return {};
    if(curve)for(auto& v:levels)v=curve[v];
    return levels;
}
}

namespace woj::mission {
// Have the sheet in a texture: at a mission's start and when a menu closes with Effects or Gamma Correction changed, never
// in play. One channel (GL_LUMINANCE8), which every OpenGL the game runs on has. Given back at Effects = original.
void RemasterEffects::wave_texture(bool release) {
    if(wave_sheet_ && (release || !enabled_ || wave_gamma_!=gamma_)){glDeleteTextures(1,&wave_sheet_);wave_sheet_=0;}
    if(release || !enabled_ || wave_sheet_)return;
    std::uint8_t curve[256];gamma_curve(curve);
    int width=0,height=0;
    const auto levels=wave_shells::sheet(gamma_?curve:nullptr,width,height);
    if(levels.empty()){std::fprintf(stderr,"[effects] the spherical wave's sheet cannot be unpacked; the original's shells are used\n");return;}
    GLint bound=0,alignment=4;glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);
    while(glGetError()!=GL_NO_ERROR) {}
    glGenTextures(1,&wave_sheet_);glBindTexture(GL_TEXTURE_2D,wave_sheet_);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    // Its own levels, always filtered smoothly: Texture Filtering is about the game's textures. It goes twice round a shell.
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    const std::uint8_t* from=levels.data();
    for(int l=0;l<wave_shells::SHEET_LEVELS;++l) {
        const int w=std::max(1,width>>l),h=std::max(1,height>>l);
        glTexImage2D(GL_TEXTURE_2D,l,GL_LUMINANCE8,w,h,0,GL_LUMINANCE,GL_UNSIGNED_BYTE,from);from+=w*h;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);glBindTexture(GL_TEXTURE_2D,GLuint(bound));
    if(const GLenum error=glGetError();error!=GL_NO_ERROR) {
        std::fprintf(stderr,"[effects] the spherical wave's sheet: OpenGL error 0x%x; the original's shells are used\n",error);
        glDeleteTextures(1,&wave_sheet_);wave_sheet_=0;return;
    }
    wave_gamma_=gamma_;
}
// One shell, with the modelview at its place and turn. It goes out with the frame's fire cards, in one draw with the
// hit's others (fire_cards_flush()): textured, added, depth-tested, no light cast and no glare.
bool RemasterEffects::wave_shell(const MeshEffect& e,int model,double age) {
    if(!wave_sheet_)return false;
    if(e.wave_shell==WAVE_SECOND)return true;   // drawn with the first
    wave_shells::Shell s;
    glGetDoublev(GL_MODELVIEW_MATRIX,s.placed);
    s.dome=model==3653;s.number=std::min(int(e.wave_shell),3)-1;s.twice=e.wave_shell==WAVE_TWICE;
    s.scale=float(e.scale(unsigned(age)))/256.f;s.progress=age/std::max(1,e.duration);
    for(int c=0;c<3;++c)s.colour[c]=float(e.fade_rgb[std::size_t(c)]);
    s.view[0]=float(projection_[0]);s.view[1]=float(projection_[8]);s.view[2]=float(projection_[5]);s.view[3]=float(projection_[9]);
    s.near=float(projection_[14]/(projection_[10]-1.));
    if(!s.dome && e.surface_blast && e.surface_found) {
        // The wall or street it hit, found all round it (Renderer::surface_around); else the depth test alone, as for the original's.
        const auto& n=e.surface_normal;const Vec3& at=e.blast_at;
        const double length=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
        s.surface=true;
        for(int k=0;k<3;++k) {
            s.normal[k]=float((view_[k]*n.x+view_[4+k]*n.y+view_[8+k]*n.z)/length);
            s.point[k]=float(view_[k]*at.x+view_[4+k]*at.y+view_[8+k]*at.z+view_[12+k]);
        }
    }
    const float last=wave_shells::last_radius(s.dome);
    const float away=float(std::sqrt(s.placed[12]*s.placed[12]+s.placed[13]*s.placed[13]+s.placed[14]*s.placed[14]));
    const int now=wave_shells::version(away>0?last*.5f*float(projection_[5])/away:1.f,away/last);
    auto seen=std::find_if(wave_seen_.begin(),wave_seen_.end(),[&](const WaveSeen& w){return w.serial==e.fx_serial;});
    if(seen==wave_seen_.end()){wave_seen_.push_back({e.fx_serial,now_,now});seen=wave_seen_.end()-1;}
    seen->seen=now_;s.version=seen->version=std::min(seen->version,now);
    wave_vertices_.clear();wave_indices_.clear();
    ++stats_.effects;
    if(!jets::in_view({s.view[0],s.view[1],s.view[2],s.view[3],s.near},&s.placed[12],double(wave_shells::RADIUS*s.scale)*1.01))return true;   // no part of it is on the screen
    wave_shells::build(s,wave_vertices_,wave_indices_);
    if(wave_indices_.empty())return true;
    const float bloom=SceneShader::additive_gain;   // the halo of any added light, as the original's shells have
    auto batch=std::find_if(fire_batches_.begin(),fire_batches_.end(),[&](const FireBatch& b){
        return b.texture==wave_sheet_ && b.bloom==bloom && b.vertices.size()+wave_vertices_.size()<=65535;});
    if(batch==fire_batches_.end()){fire_batches_.push_back({wave_sheet_,bloom,{},{}});batch=fire_batches_.end()-1;}
    const unsigned base=unsigned(batch->vertices.size());
    for(const auto& v:wave_vertices_)batch->vertices.push_back({v.x,v.y,v.z,1.f,v.u,v.v,{v.rgb[0],v.rgb[1],v.rgb[2],255}});
    for(const auto i:wave_indices_)batch->indices.push_back(std::uint16_t(base+i));
    return true;
}
}
