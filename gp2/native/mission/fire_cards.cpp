// RemasterEffects' fire cards (fire_cards.hpp).
#include "fire_cards.hpp"
#include "graphics.hpp"
#include "jet_cards.hpp"
#include "hit_parts.hpp"
#include "remaster_effects.hpp"
#include "../../../shared/fire_art.h"
#include "../../../shared/weapon_cooling.hpp"
#include "fire_art_data.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <zlib.h>

namespace woj::mission {
// What FireArt.bin holds, in its order (shared/fire_art.py). The places of the first game's other types stay black.
constexpr int PACKED[]={FIRE_EXPLA,FIRE_XO,FIRE_KLAM2,FIRE_KLAM4};
// The pictures of the fires (shared/fire_art.h) in one atlas: unpacked, their levels made and handed to the card
// here and nowhere else. Original has none of it.
void RemasterEffects::fire_textures(bool release) {
    if(release || !enabled_) {
        if(fire_)fire_atlas_release(*fire_);
        fire_.reset();return;
    }
    if(fire_ && fire_->texture && fire_->gamma==gamma_)return;
    if(!fire_)fire_=std::make_shared<FireAtlas>();
    constexpr std::size_t picture=std::size_t(FIRE_CELL)*FIRE_CELL*3;
    std::vector<std::uint8_t> pictures(picture*FIRE_CELLS),unpacked(picture*FIRE_PICTURES);
    uLongf size=uLongf(unpacked.size());
    if(uncompress(unpacked.data(),&size,fire_art_packed,sizeof fire_art_packed)!=Z_OK || size!=unpacked.size()) {
        std::fprintf(stderr,"[effects] the fire's pictures are damaged; the original's fires are drawn\n");
        fire_atlas_release(*fire_);return;
    }
    const std::uint8_t* from=unpacked.data();
    for(const int type:PACKED) {
        const std::size_t bytes=picture*std::size_t(fire_types[type].pictures);
        std::memcpy(pictures.data()+picture*std::size_t(fire_types[type].first),from,bytes);from+=bytes;
    }
    fire_atlas_ready(*fire_,pictures.data(),FIRE_CELL,FIRE_CELLS,FX_CARD_GRID);
}
// Have an atlas ready: `cells` pictures of size x size RGB, one after the other. Costs a comparison when it is. It
// uploads when there is none yet or when Gamma Correction has changed. Call it only from fire_textures(), with the
// mission's other textures or as a menu closes, never in play. False: the driver refused it, and the log says why.
bool RemasterEffects::fire_atlas_ready(FireAtlas& f,const std::uint8_t* pictures,int size,int cells,int grid) const {
    if(f.texture && f.gamma==gamma_)return true;
    fire_atlas_release(f);
    // The first game's Gamma Correction levels 6..20 are this game's -4..+10, as layer_colours() has it.
    std::uint8_t curve[256];gamma_curve(curve);
    GLint limit=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
    if(!fx_card_atlas_build(&f.layout,pictures,size,cells,grid,std::min(limit,2048),gamma_?curve:nullptr)) {
        std::fprintf(stderr,"[effects] the fire atlas (%d pictures of %d) does not fit; the original's fires are drawn\n",cells,size);return false;
    }
    // The jets' and flames' block stands on four places the fire leaves free (jet_cards.hpp), the two of the ring, the
    // rays and the knots on two more (hit_parts.hpp).
    if(!jets::paint(f.layout.texels,f.layout.width,f.layout.height,gamma_?curve:nullptr) || !hit_parts::paint(f.layout.texels,f.layout.width,f.layout.height,gamma_?curve:nullptr)) {
        std::fprintf(stderr,"[effects] the pictures of the jets, flames and hits are damaged\n");fire_atlas_release(f);return false;
    }
    GLint bound=0,alignment=4;glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);
    while(glGetError()!=GL_NO_ERROR) {}
    glGenTextures(1,&f.texture);glBindTexture(GL_TEXTURE_2D,f.texture);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    // Its own levels, always filtered smoothly: Texture Filtering is about the game's textures.
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,f.layout.levels-1);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    for(int l=0;l<f.layout.levels;++l)
        glTexImage2D(GL_TEXTURE_2D,l,GL_RGBA8,f.layout.width>>l,f.layout.height>>l,0,GL_RGBA,GL_UNSIGNED_BYTE,f.layout.texels[l]);
    glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);glBindTexture(GL_TEXTURE_2D,GLuint(bound));
    fx_card_atlas_done(&f.layout);
    if(const GLenum error=glGetError();error!=GL_NO_ERROR) {
        std::fprintf(stderr,"[effects] fire atlas %d x %d: OpenGL error 0x%x; the original's fires are drawn\n",f.layout.width,f.layout.height,error);
        fire_atlas_release(f);return false;
    }
    f.gamma=gamma_;return true;
}
void RemasterEffects::fire_atlas_release(FireAtlas& f) {
    if(f.texture)glDeleteTextures(1,&f.texture);
    fx_card_atlas_free(&f.layout);f.texture=0;f.gamma=INT_MIN;
}
bool RemasterEffects::fire(int type,const double centre[3],float half,float progress,float turn,const FirePlane* plane,float among) {
    const auto& f=fire_types[type];
    if(dry_){drawn_.push_back({DRAWN_FIRE,unsigned(type),plane?1:0,half/f.fill,among,{centre[0],centre[1],centre[2]}});return true;}
    if(!fire_ || !fire_->texture)return false;
    const float tau=progress*f.frames;
    int a,b;float t,light;
    ++stats_.effects;
    if(!fire_pictures(&f,tau,&a,&b,&t,&light))return true;
    fire_card(centre,{fire_.get(),a,b,t,half/f.fill,turn,plane,{light,light,light},medium_?fire_gain(&f,tau,among):1.f});
    return true;
}
// One card with its middle at `centre`, eye space. It is drawn by the next fire_cards_flush().
void RemasterEffects::fire_card(const double centre[3],const FireCard& card) {
    const double depth=-centre[2],near=projection_[14]/(projection_[10]-1.);
    if(!(depth>near) || !card.atlas->texture)return;
    // Off the screen: nothing more is done.
    const float c=std::cos(card.turn),s=std::sin(card.turn),wide=std::fabs(c)+std::fabs(s);
    const float x=float((projection_[0]*centre[0]+projection_[8]*centre[2])/depth),y=float((projection_[5]*centre[1]+projection_[9]*centre[2])/depth);
    const float w=float(projection_[0]*card.half/depth),h=float(projection_[5]*card.half/depth);
    if(x-w*wide>1 || x+w*wide<-1 || y-h*wide>1 || y+h*wide<-1)return;
    const float half_px=std::min(w*.5f*float(viewport_[2]),h*.5f*float(viewport_[3]));
    if(half_px<1.f)return;
    fx_card_corner corner[FX_CARD_CORNERS];std::uint16_t index[FX_CARD_INDICES];unsigned indices=0;
    const unsigned corners=fx_card_mesh(&card.atlas->layout,card.a,card.b,card.t,half_px,
                                        card.turn,card.rgb,corner,index,&indices);
    if(card.plane)indices=fx_card_sink(centre,double(card.half),near,card.plane->at,card.plane->normal,corner,corners,index,indices);
    if(!indices)return;
    auto found=std::find_if(fire_batches_.begin(),fire_batches_.end(),[&](const FireBatch& b){
        return b.texture==card.atlas->texture && b.bloom==card.bloom && !b.twice && b.vertices.size()+corners<=65535;});
    if(found==fire_batches_.end()){fire_batches_.push_back({card.atlas->texture,card.bloom,{},{}});found=fire_batches_.end()-1;}
    const unsigned base=unsigned(found->vertices.size());
    float reach=0;
    for(unsigned i=0;i<corners;++i) {
        const auto& p=corner[i];
        if(p.rgb[0] || p.rgb[1] || p.rgb[2])reach=std::max({reach,std::fabs(p.x),std::fabs(p.y)});
        // On the screen where the flat card is; only the depth is another where it lies on its surface, by the fourth
        // coordinate: the projection takes it times its near and far term alone.
        found->vertices.push_back({float(centre[0]+double(p.x*card.half)),float(centre[1]+double(p.y*card.half)),float(centre[2]),1.f/p.depth,
                                   p.u,p.v,{p.rgb[0],p.rgb[1],p.rgb[2],255}});
    }
    for(unsigned i=0;i<indices;++i)found->indices.push_back(std::uint16_t(base+index[i]));
    if(medium_ && card.bloom>1)note_glare(centre,double(card.half*reach));   // as far as its parts with light
}
GroundCard ground_card(float half,float age,float level,std::uint32_t seed) {
    using cooling::unit;
    const bool tongue=unit(seed+11u)<.5f;
    const auto& type=fire_types[tongue?FIRE_KLAM2:FIRE_KLAM4];
    const float last=float(type.pictures-1),start=(tongue?8.f:6.f)+3.f*unit(seed+12u),picture=std::min(start+(last-start)*age,last-.001f);
    const float size=half*(.8f+.4f*unit(seed+13u)),wide=.78f+.44f*unit(seed+14u);
    const int a=int(picture);
    return {type.first+a,type.first+a+1,picture-float(a),size*wide,size*(2.f-wide),unit(seed)*cooling::TAU,unit(seed+16u)<.5f,
            std::min(1.f,level*(.8f+.4f*unit(seed+15u)))};
}
// One of them with its middle at `centre`, eye space, drawn by the next fire_cards_flush(). It is flat and has no grid: a
// quad for a picture, two while one becomes the next, each cut to the smallest rectangle of the atlas' grid that holds
// its light (as the first game's fx_card_parts.h has it).
void RemasterEffects::ground_card(const double centre[3],const GroundCard& card) {
    const double depth=-centre[2],near=projection_[14]/(projection_[10]-1.);
    if(!(depth>near) || !(card.level>0))return;
    const float c=std::cos(card.turn),s=std::sin(card.turn),reach=std::fabs(c)+std::fabs(s);
    const float x=float((projection_[0]*centre[0]+projection_[8]*centre[2])/depth),y=float((projection_[5]*centre[1]+projection_[9]*centre[2])/depth);
    const float w=float(projection_[0]*card.wide/depth),h=float(projection_[5]*card.high/depth);
    if(x-w*reach>1 || x+w*reach<-1 || y-h*reach>1 || y+h*reach<-1)return;
    const auto& atlas=fire_->layout;
    int level=1;   // as fx_card_mesh(): the coarsest level the filter can take from at this size, and one to spare
    for(float px=std::min(w*float(viewport_[2]),h*float(viewport_[3]));px<float(atlas.size) && level<atlas.levels-1;px*=2.f)++level;
    level=std::min(level,atlas.levels-1);
    auto found=std::find_if(fire_batches_.begin(),fire_batches_.end(),[&](const FireBatch& b){
        return b.texture==fire_->texture && b.bloom==FLAME_CARD_BLOOM && !b.twice && b.vertices.size()+8<=65535;});
    if(found==fire_batches_.end()){fire_batches_.push_back({fire_->texture,FLAME_CARD_BLOOM,{},{}});found=fire_batches_.end()-1;}
    for(int layer=0;layer<2;++layer) {
        const int cell=layer?card.b:card.a;
        const std::uint64_t lit=atlas.lit[cell*atlas.levels+level];
        const auto light=std::uint8_t(card.level*(layer?card.t:1.f-card.t)*255.f+.5f);
        if(!lit || !light)continue;
        int left=atlas.grid,right=0,top=atlas.grid,bottom=0;
        for(int g=0;g<FX_CARD_GRID*FX_CARD_GRID;++g)if(lit>>g&1) {
            left=std::min(left,g%FX_CARD_GRID);right=std::max(right,g%FX_CARD_GRID+1);
            top=std::min(top,g/FX_CARD_GRID);bottom=std::max(bottom,g/FX_CARD_GRID+1);
        }
        const auto base=std::uint16_t(found->vertices.size());
        for(int k=0;k<4;++k) {   // upper left, upper right, lower left, lower right
            const float u=float(((k&1)!=0)!=card.mirror?right:left)/float(atlas.grid),v=float(k>>1?bottom:top)/float(atlas.grid);
            const float px=card.mirror?1.f-2.f*u:2.f*u-1.f,py=1.f-2.f*v;
            found->vertices.push_back({float(centre[0]+double((px*c-py*s)*card.wide)),float(centre[1]+double((px*s+py*c)*card.high)),float(centre[2]),1.f,
                                       (float(cell%atlas.columns)+u)*float(atlas.size)/float(atlas.width),(float(cell/atlas.columns)+v)*float(atlas.size)/float(atlas.height),{light,light,light,255}});
        }
        for(const int i:{0,1,2,1,3,2})found->indices.push_back(std::uint16_t(base+i));
    }
}
void RemasterEffects::fire_cards_flush() {
    if(fire_batches_.empty())return;
    const GLboolean cull=glIsEnabled(GL_CULL_FACE),blend=glIsEnabled(GL_BLEND),textured=glIsEnabled(GL_TEXTURE_2D);
    GLboolean depth_mask=GL_TRUE;glGetBooleanv(GL_DEPTH_WRITEMASK,&depth_mask);
    GLint source=GL_ONE,destination=GL_ZERO,bound=0;
    glGetIntegerv(GL_BLEND_SRC,&source);glGetIntegerv(GL_BLEND_DST,&destination);glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);
    glPushMatrix();glLoadIdentity();
    glDisable(GL_CULL_FACE);glDepthMask(GL_FALSE);
    glEnable(GL_TEXTURE_2D);glEnable(GL_BLEND);
    scene_gl::smooth_sampling(true);
    scene_gl::blend_func(GL_ONE,GL_ONE);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_COLOR_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    for(const auto& b:fire_batches_) {
        glBindTexture(GL_TEXTURE_2D,b.texture);
        scene_gl::emission_override(b.bloom);
        glVertexPointer(4,GL_FLOAT,sizeof(FireVertex),&b.vertices[0].x);
        glTexCoordPointer(2,GL_FLOAT,sizeof(FireVertex),&b.vertices[0].u);
        glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(FireVertex),b.vertices[0].rgba);
        if(b.twice) {
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);
            scene_gl::tex_env(GL_TEXTURE_ENV,GL_RGB_SCALE,2);
        }
        glDrawElements(GL_TRIANGLES,GLsizei(b.indices.size()),GL_UNSIGNED_SHORT,b.indices.data());
        if(b.twice){scene_gl::tex_env(GL_TEXTURE_ENV,GL_RGB_SCALE,1);scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);}
        stats_.triangles+=b.indices.size()/3;
    }
    fire_batches_.clear();
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);glDisableClientState(GL_COLOR_ARRAY);glDisableClientState(GL_VERTEX_ARRAY);
    glPopMatrix();
    if(cull)glEnable(GL_CULL_FACE);
    glDepthMask(depth_mask);
    if(!blend)glDisable(GL_BLEND);
    if(!textured)glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,GLuint(bound));
    scene_gl::smooth_sampling(false);
    scene_gl::blend_func(GLenum(source),GLenum(destination));
    scene_gl::emission_override(-1);
}
}
