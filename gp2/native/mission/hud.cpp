#include "render.hpp"
#include "hud_panels.hpp"
#include "hud_instruments.hpp"
#include "fonts.hpp"
#include "target_hud.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cmath>
#include <sstream>
#include <vector>

namespace woj::mission {
namespace {
struct Glyph { int x,y,w; };
Glyph lookup(unsigned char c) {
    // Original packed 4910 font. Each row begins on an eight-pixel scanline.
    static const std::vector<std::vector<int>> starts {
        {0,6,8,12,18,24,28,34,36,40,44,50,54,56,60,63},
        {0,4,10,14,20,26,32,38,44,50,56,62,64},
        {0,4,10,14,20,26,32,38,44,50,56,62},
        {0,6,12,18,22,28,34,38,44,50,56,62},
        {0,6,12,18,22,28,34,40,46,52,58},
        {0,4,8,12,16,22,24,28,32,36,40,46,50,54,58,60,64},
        {0,4,6,12,16,20,24,28,32,36,40,44,48,54,58,62},
        {0,6}
    };
    static constexpr int base[]={32,47,59,70,81,91,107,122};
    if (c<' ' || c>'z')c='?';
    int r=7;
    while (c<base[r]) --r;
    int i=c-base[r],x=starts[r][i];
    return {x,r*8,std::min(6,starts[r][i+1]-x-(c==' '?2:1))};
}
void rect(float x,float y,float w,float h) {
    glBegin(GL_QUADS);glVertex2f(x,y);glVertex2f(x+w,y);glVertex2f(x+w,y+h);glVertex2f(x,y+h);glEnd();
}
void line(float x,float y,float u,float v) {
    glBegin(GL_LINES);glVertex2f(x,y);glVertex2f(u,v);glEnd();
}
// The disc's @01..@08 button tokens: Cross, Triangle, Square, Circle, R1, L1,
// R2 and L2, named by Panel::button_names (docs/CONTROLS.md).
std::string controls(std::string text,const std::array<std::string,9>& buttons) {
    for (int i=1;i<=8;++i) {
        const std::string token="@0"+std::to_string(i);
        for (size_t p=0;(p=text.find(token,p))!=std::string::npos;p+=buttons[i].size()) text.replace(p,3,buttons[i]);
    }
    std::replace(text.begin(),text.end(),'^','\n');
    return text;
}
}
void Renderer::sprite(int id,float x,float y,float w,float h,bool mirror) const {
    auto it=textures_.find(id);
    if (it==textures_.end()) return;
    scene_gl::bind_texture(GL_TEXTURE_2D,it->second.name);scene_gl::enable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    glTexCoord2f(mirror,0);glVertex2f(x,y);
    glTexCoord2f(!mirror,0);glVertex2f(x+w,y);
    glTexCoord2f(!mirror,1);glVertex2f(x+w,y+h);
    glTexCoord2f(mirror,1);glVertex2f(x,y+h);
    glEnd();scene_gl::disable(GL_TEXTURE_2D);
}
void Renderer::region(int id,float x,float y,float w,float h,float u,float v,float du,float dv) const {
    region(textures_.at(id),x,y,w,h,u,v,du,dv);
}
void Renderer::region(const Sprite& tex,float x,float y,float w,float h,float u,float v,float du,float dv) const {
    scene_gl::bind_texture(GL_TEXTURE_2D,tex.name);scene_gl::enable(GL_TEXTURE_2D);
    float a=u/tex.width,b=v/tex.height,c=(u+du)/tex.width,d=(v+dv)/tex.height;
    glBegin(GL_QUADS);
    glTexCoord2f(a,b);glVertex2f(x,y);glTexCoord2f(c,b);glVertex2f(x+w,y);
    glTexCoord2f(c,d);glVertex2f(x+w,y+h);glTexCoord2f(a,d);glVertex2f(x,y+h);
    glEnd();scene_gl::disable(GL_TEXTURE_2D);
}
// MAING 8008a4f8/8008a83c. The instrument atlas has ten six-pixel cells per row.
void Renderer::instrument_text(std::string_view text,int x,int y,bool right) const {
    const auto cells=fonts::cells(text);
    if(right && !cells.empty())x-=6*(int(cells.size())-1);
    for(unsigned char c:cells) {
        if(remastered_fonts_) {
            if(c!=' ')hud_letter(c,fonts::instrument,x,y-1,6,8,8*(c%16),8*(c/16),6,8);
        } else if(c>='*' && c<='_') {
            const int index=c-'*';
            hud_letter(c,4913,x,y+(c==','?4:0),6,6,6*(index%10),6*(index/10),6,6);
        }
        x+=6;
    }
}
float Renderer::label_advance(unsigned char c) const {
    return remastered_fonts_?panel_advances_[c]:lookup(c).w+1;
}
float Renderer::label_width(std::string_view text) const {
    float width=0;
    for(unsigned char c:fonts::cells(text))width+=label_advance(c);
    return width;
}
void Renderer::label(const std::string& text,float x,float y) const {
    const int id=remastered_fonts_?fonts::panel:4910;
    const bool outlines=remastered_fonts_ && presentation_.hd_instruments;
    const float size=remastered_fonts_?128.f:64.f;
    if(!outlines) {
        scene_gl::enable(GL_TEXTURE_2D);
        scene_gl::bind_texture(GL_TEXTURE_2D,textures_.at(id).name);
        glBegin(GL_QUADS);
    }
    for(unsigned char c:fonts::cells(text)) {
        if(c!=' ') {
            const Glyph g=remastered_fonts_?Glyph{8*(c%16),8*(c/16),6}:lookup(c);
            if(outlines)hud_letter(c,id,x,y,g.w,8,g.x,g.y,g.w,8);
            else {
                const float u=g.x/size,v=g.y/size,r=(g.x+g.w)/size,b=(g.y+8)/size;
                glTexCoord2f(u,v);glVertex2f(x,y);glTexCoord2f(r,v);glVertex2f(x+g.w,y);
                glTexCoord2f(r,b);glVertex2f(x+g.w,y+8);glTexCoord2f(u,b);glVertex2f(x,y+8);
            }
        }
        x+=label_advance(c);
    }
    if(!outlines){glEnd();scene_gl::disable(GL_TEXTURE_2D);}
}
float Renderer::paragraph(const std::string& content,float x,float y,float width) const {
    std::istringstream paragraphs(controls(content,button_names_));
    std::string source;
    while (std::getline(paragraphs,source)) {
        std::istringstream words(source);std::string word,row;
        float used=0;
        while (words>>word) {
            const float width_word=label_width(word);
            if (!row.empty() && used+label_advance(' ')+width_word>width) {label(row,x,y);row.clear();y+=9;used=0;}
            if (!row.empty()) {row+=' ';used+=label_advance(' ');}
            if(width_word<=width) {row+=word;used+=width_word;continue;}
            // A device can supply a single binding name wider than the panel.
            for(unsigned char c:fonts::cells(word)) {
                const float step=label_advance(c);
                if(!row.empty() && used+step>width) {label(row,x,y);row.clear();y+=9;used=0;}
                row+=char(c);used+=step;
            }
        }
        label(row,x,y);y+=9;
    }
    return y;
}
std::vector<std::array<float,4>> Renderer::panel_item_boxes(const Panel& p) const {
    std::vector<std::array<float,4>> out;
    // The rows the PAL-pad hints use on each panel.
    float x=48,y=194;
    if(p.screen==Screen::briefing) {x=22;y=218;}
    else if(p.screen==Screen::training) {x=39;y=182;}
    else if(p.screen!=Screen::pause && p.screen!=Screen::result) return out;
    const float left=x,right=p.screen==Screen::briefing?296:p.screen==Screen::training?281:272;
    const float bottom=y;
    for(const auto& item:p.items) {
        const float w=(item.key.empty()?0:label_width(item.key)+label_width("  "))+label_width(item.text);
        // Raw joystick names can be longer than Start/A/B. Keep the existing
        // art and bottom hint baseline, wrapping whole items upwards as needed.
        // Drawing and mouse hit testing share these exact boxes.
        if(x>left && x+w>right) {x=left;y+=14;}
        out.push_back({x-3,y-2,w+5,12});
        x+=w+14;
    }
    for(auto& box:out)box[1]-=y-bottom;
    return out;
}
void Renderer::panel_items(const Panel& p) const {
    const auto boxes=panel_item_boxes(p);
    for(std::size_t i=0;i<boxes.size();++i) {
        const auto& b=boxes[i];
        const auto& item=p.items[i];
        const bool hovered=int(i)==p.hover;
        if(hovered) {
            // The selection box is a background; only the labels glow.
            scene_gl::disable(GL_TEXTURE_2D);scene_gl::interface_emission(0);
            glColor4f(.2f,.46f,.08f,.55f);rect(b[0],b[1],b[2],b[3]);
            glColor3f(.52f,.87f,.24f);
            line(b[0],b[1],b[0]+b[2],b[1]);line(b[0]+b[2],b[1],b[0]+b[2],b[1]+b[3]);
            line(b[0]+b[2],b[1]+b[3],b[0],b[1]+b[3]);line(b[0],b[1]+b[3],b[0],b[1]);
            scene_gl::interface_emission(SceneShader::menu_gain);
        }
        float x=b[0]+3;
        if(!item.key.empty()) {
            if(hovered)glColor3f(1,1,.75f);else glColor3f(.52f,.87f,.24f);
            label(item.key,x,b[1]+2);
            x+=label_width(item.key)+label_width("  ");
        }
        if(hovered)glColor3f(1,1,1);else glColor3f(.9f,.9f,.9f);
        label(item.text,x,b[1]+2);
    }
    glColor3f(.9f,.9f,.9f);
}
void Renderer::debug_overlays(const Panel& p) const {
    // Debug tools (docs/DEBUG-TOOLS.md): status lines, the list panel used by
    // the weapons editor, demo browser and mission selection, and the demo bar.
    float y=4;
    // Interface halo: debug text and controls as menu text (the first game's
    // debug menu), panels and selection bars dark. Set only when there is
    // text, so a frame without overlays emits nothing (the pass is skipped).
    if(!p.debug_status.empty())scene_gl::interface_emission(SceneShader::menu_gain);
    for(const auto& line:p.debug_status) {glColor3f(1,.85f,.3f);label(line,4,y);y+=9;}
    if(p.debug_list) {
        const auto& l=*p.debug_list;
        panel(30,22,260,206);
        glColor3f(.52f,.87f,.24f);label(l.title,40,30);
        for(int i=0;i<debug_list_rows && l.first+i<int(l.rows.size());++i) {
            const int row=l.first+i;
            const float ry=48+i*10.f;
            if(row==l.selected) {
                scene_gl::disable(GL_TEXTURE_2D);scene_gl::interface_emission(0);
                glColor4f(.2f,.46f,.08f,.55f);rect(36,ry-1,248,10);
                scene_gl::interface_emission(SceneShader::menu_gain);
            }
            const bool dim=row<int(l.dim.size()) && l.dim[row];
            if(dim)glColor3f(.45f,.47f,.45f);else if(row==l.selected)glColor3f(1,1,1);else glColor3f(.86f,.88f,.83f);
            label(l.rows[row],40,ry);
        }
        if(l.first>0) {glColor3f(.52f,.87f,.24f);label("^",276,40);}
        if(l.first+debug_list_rows<int(l.rows.size())) {glColor3f(.52f,.87f,.24f);label("v",276,198);}
        glColor3f(.9f,.9f,.9f);paragraph(l.footer,40,206,240);
    }
    if(p.demo_bar) {
        const auto& b=*p.demo_bar;
        panel(8,226,304,20);
        // Transport icons drawn as shapes (the PAL font has no bar glyph):
        // start, back, play or pause, forward, end.
        auto triangle=[](float x,float y,bool right) {
            glBegin(GL_TRIANGLES);
            if(right) {glVertex2f(x,y);glVertex2f(x+5,y+3.5f);glVertex2f(x,y+7);}
            else {glVertex2f(x+5,y);glVertex2f(x,y+3.5f);glVertex2f(x+5,y+7);}
            glEnd();
        };
        for(int i=0;i<5;++i) {
            const float x=12+i*16.f;
            scene_gl::disable(GL_TEXTURE_2D);
            if(b.hover==i) {scene_gl::interface_emission(0);glColor4f(.2f,.46f,.08f,.7f);rect(x,229,14,12);scene_gl::interface_emission(SceneShader::menu_gain);}
            glColor3f(.86f,.88f,.83f);
            const float y=231.5f;
            switch(i) {
            case 0: rect(x+3,y,1.5f,7);triangle(x+5,y,false);break;
            case 1: triangle(x+2,y,false);triangle(x+7,y,false);break;
            case 2: if(b.paused)triangle(x+4.5f,y,true);else {rect(x+4,y,2,7);rect(x+8,y,2,7);}break;
            case 3: triangle(x+2,y,true);triangle(x+7,y,true);break;
            case 4: triangle(x+3,y,true);rect(x+9,y,1.5f,7);break;
            }
        }
        scene_gl::disable(GL_TEXTURE_2D);
        scene_gl::interface_emission(0);glColor4f(.2f,.46f,.08f,.8f);rect(96,234,140,3);scene_gl::interface_emission(SceneShader::menu_gain);
        const double f=b.total>0?std::clamp(b.position/b.total,0.0,1.0):0;
        glColor3f(.52f,.87f,.24f);rect(96,234,float(140*f),3);
        rect(float(96+140*f)-1,231,3,9);
        auto clock=[](double s){const int t=int(s);char out[16];std::snprintf(out,sizeof out,"%d:%02d",t/60,t%60);return std::string(out);};
        glColor3f(.86f,.88f,.83f);label(clock(b.position)+"/"+clock(b.total),242,231);
        if(b.hover==5) {scene_gl::disable(GL_TEXTURE_2D);scene_gl::interface_emission(0);glColor4f(.2f,.46f,.08f,.7f);rect(296,229,12,12);scene_gl::interface_emission(SceneShader::menu_gain);}
        glColor3f(.86f,.88f,.83f);label("x",299,231);
        if(!b.label.empty()) {glColor3f(1,.85f,.3f);label(b.label,12,216);}
    }
    glColor3f(1,1,1);
}
void Renderer::panel(float x,float y,float w,float h,float text_gain) const {
    // Interface halo: the panel and its border stay dark, the text glows.
    scene_gl::interface_emission(0);
    if(text_gain==SceneShader::menu_gain)glColor4f(0,0,0,Panel::menu_opacity);
    else glColor4f(.008f,.018f,.014f,.91f);
    rect(x,y,w,h);
    glColor3f(.2f,.46f,.08f);
    line(x,y,x+w,y);line(x+w,y,x+w,y+h);line(x+w,y+h,x,y+h);line(x,y+h,x,y);
    glColor3f(.88f,.91f,.87f);
    scene_gl::interface_emission(text_gain);
}
void Renderer::urban_radar(const UrbanRadar& radar) const {
    // The GT4 quarters on the original use additive texture colour. The thin
    // upper ring follows altitude and has its own dimmer top/bottom gradient.
    scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE);
    if(presentation_.hd_instruments) {
        scene_gl::disable(GL_TEXTURE_2D);
        // The transparent background must not mask contact halos inside the scope.
        scene_gl::interface_emission(0);
        hud_instruments::radar_fill(52);
        scene_gl::interface_emission(SceneShader::hud_gain);
        hud_instruments::radar_ring(52,false);
        hud_instruments::radar_ring(52-radar.altitude,true);
    } else {
        scene_gl::enable(GL_TEXTURE_2D);scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
        scene_gl::tex_env(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_MODULATE);scene_gl::tex_envf(GL_TEXTURE_ENV,GL_RGB_SCALE,2);
        for(int layer=0;layer<2;++layer) {
            const auto& tex=textures_.at(layer?4914:4915);
            scene_gl::bind_texture(GL_TEXTURE_2D,tex.name);glBegin(GL_QUADS);
            for(int i=0;i<4;++i) {
                const bool right=i%2,lower=i/2;
                const int x=right?160:113,y=(lower?51:37)-(layer?radar.altitude:0);
                const int top=layer?(lower?25:10):(lower?80:20);
                const int bottom=layer?(lower?40:25):(lower?160:90);
                const float u0=((right?0:48)+.5f)/tex.width,u1=((right?48:0)+.5f)/tex.width;
                const float v0=((lower?15:0)+.5f)/tex.height,v1=((lower?0:15)+.5f)/tex.height;
                glColor3ub(0,top,top);glTexCoord2f(u0,v0);glVertex2i(x,y);
                glTexCoord2f(u1,v0);glVertex2i(x+48,y);
                glColor3ub(0,bottom,bottom);glTexCoord2f(u1,v1);glVertex2i(x+48,y+15);
                glTexCoord2f(u0,v1);glVertex2i(x,y+15);
            }
            glEnd();
        }
        scene_gl::tex_envf(GL_TEXTURE_ENV,GL_RGB_SCALE,1);scene_gl::tex_env(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    }
    scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);scene_gl::disable(GL_TEXTURE_2D);
    glBegin(GL_LINES);
    const int center=52-radar.altitude;
    for(const auto pt:std::array<RadarPoint,4>{{{160,center-5},{160,center+7},{172,center},{148,center}}}) {
        glColor4ub(0,40,0,128);glVertex2i(160,center);glColor4ub(0,0,0,128);glVertex2i(pt.x,pt.y);
    }
    glEnd();
    glBegin(GL_TRIANGLE_STRIP);
    for(unsigned i=0;i<4;++i) {
        glColor4ub(0,i==0?164:0,0,128);
        glVertex2i(radar.sweep[i].x,radar.sweep[i].y);
    }
    glEnd();
    glBegin(GL_LINES);
    glColor4ub(0,255,0,128);glVertex2i(radar.sweep[0].x,radar.sweep[0].y);
    glColor4ub(0,0,0,128);glVertex2i(radar.sweep[1].x,radar.sweep[1].y);
    glEnd();
    glColor3ub(0,200,0);rect(160,52,1,1);
    for(const auto& mark:radar.contacts) {
        const int x=mark.x,y=mark.y;
        const auto colour=mark.dot_colour();
        if(mark.aircraft) {
            glColor3ub(80,80,80);line(x,mark.base_y,x,y);
            if(!mark.selected) {
                glColor4ub(colour[0]/8,colour[1]/8,colour[2]/8,128);
                rect(x-1,y-1,3,3);
            }
        } else {
            if(mark.echo>0 && mark.side>=0 && mark.side<=6) {
                const auto echo=mark.echo_colour();
                glColor4ub(echo[0],echo[1],echo[2],128);
                rect(x-1,y-1,3,3);
            }
        }
        glColor3ub(colour[0],colour[1],colour[2]);rect(x,y,1,1);
        if(mark.selected || mark.prop || mark.objective) {
            if(mark.selected)glColor3ub(255,255,255);
            else glColor4ub(128,mark.prop?128:0,mark.prop?0:128,128);
            glBegin(GL_LINE_LOOP);glVertex2i(x-1,y-1);glVertex2i(x+2,y-1);
            glVertex2i(x+2,y+2);glVertex2i(x-1,y+2);glEnd();
        }
    }
    if(radar.has_bearing) {
        glColor4ub(0,170,0,128);glBegin(GL_LINE_LOOP);
        for(const auto& pt:radar.bearing)glVertex2i(pt.x,pt.y);
        glEnd();
    }
}
void Renderer::flight_instruments(const Scenario& sc,const Flight& f,const Panel& p) const {
    if(f.inventory.vehicle==PlayerVehicle::corsair) {
        orbital_hud(sc,f,p);
    } else if(!p.first_game_hud(f.inventory.vehicle)) {
        const auto family=f.inventory.vehicle==PlayerVehicle::venom?PlayerVehicle::havoc:f.inventory.vehicle;
        // The FT4 instrument palettes mark all visible texels for half blending.
        // Interface halo (docs/BLOOM.md#interface-bloom): these instrument
        // frames stay dark, as the first game's instrument textures.
        scene_gl::interface_emission(0);
        if(presentation_.hd_instruments) {
            scene_gl::disable(GL_TEXTURE_2D);
            if(family==PlayerVehicle::rhino)hud_instruments::rhino_frame();
            else for(bool right:{false,true})
                hud_instruments::scale_frame(hud_instruments::urban_scale(family==PlayerVehicle::raptor,right),false);
        } else {
            glColor4f(1,1,1,.5f);
            for (const auto& panel:craft_panels) {
                if (panel.vehicle!=family) continue;
                const auto& texture=textures_.at(panel.material);
                scene_gl::bind_texture(GL_TEXTURE_2D,texture.name);
                scene_gl::enable(GL_TEXTURE_2D);
                glBegin(GL_TRIANGLE_STRIP);
                for (const auto& corner:panel.corners) {
                    glTexCoord2f((corner.u+.5f)/texture.width,(corner.v+.5f)/texture.height);
                    glVertex2i(corner.x,corner.y);
                }
                glEnd();
            }
            scene_gl::disable(GL_TEXTURE_2D);
        }
    }
    scene_gl::interface_emission(SceneShader::hud_gain);
    if(f.inventory.vehicle!=PlayerVehicle::corsair) {
        urban_instruments(sc,f,p);
        const bool compact=p.first_game_hud(f.inventory.vehicle);
        if(compact) {glPushMatrix();glTranslatef(32,10.4f,0);glScalef(.8f,.8f,1);}
        urban_radar(p.radar);
        if(compact)glPopMatrix();
    }
    if(const auto* target=f.acquired_projection()) {
        const bool space=!world_.sky.stars.empty();
        const int side=std::size_t(target->id)<sc.actors.size() && sc.actors[target->id].target_known()?
                       sc.actors[target->id].side:-1;
        const auto at=fov_point(target->x,target->y,space);
        const auto lines=hit_lock_lines(at[0],at[1],space,f.acquisition.lock_age,target_colour(side),
                                       p.target_hit.age(pal_clock(p.elapsed_fields)));
        scene_gl::disable(GL_TEXTURE_2D);scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glBegin(GL_LINES);
        for(auto it=lines.rbegin();it!=lines.rend();++it) {
            glColor4f(it->colour[0]/255.f,it->colour[1]/255.f,it->colour[2]/255.f,.5f);
            glVertex2f(space?(it->x0+9)*320.f/512:it->x0,space?it->y0-1:it->y0);
            glVertex2f(space?(it->x1+9)*320.f/512:it->x1,space?it->y1-1:it->y1);
        }
        glEnd();
    }
    if(f.inventory.vehicle==PlayerVehicle::corsair && f.armament.lock_count) {
        scene_gl::disable(GL_TEXTURE_2D);scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        auto vertex=[](int x,int y) {glVertex2f((x+9)*320.f/512,y-1);};
        for(const auto& target:f.target_projections()) {
            if(!target.visible || (target.id!=f.acquisition.current &&
               (std::abs(target.x-256)>=200 || std::abs(target.y-128)>=80 || target.depth>target.hud_depth)))continue;
            for(int i=0;i<f.armament.lock_count;++i)if(f.armament.locked[i]==target.id) {
                const auto at=fov_point(target.x,target.y,true);
                const auto box=starburst_box(at[0],at[1],f.armament.clock-f.armament.locked_at[i]);
                glColor4f(box.red/255.f,0,0,.5f);glBegin(GL_LINE_LOOP);
                vertex(box.x,box.y);vertex(box.x+box.width,box.y);
                vertex(box.x+box.width,box.y+box.height);vertex(box.x,box.y+box.height);glEnd();
            }
        }
        glBegin(GL_QUADS);
        for(int i=0;i<f.armament.lock_count;++i) {
            const auto dot=starburst_dot(i);glColor4f(dot.red/255.f,0,0,.5f);
            vertex(dot.x,dot.y);vertex(dot.x+dot.width,dot.y);
            vertex(dot.x+dot.width,dot.y+dot.height);vertex(dot.x,dot.y+dot.height);
        }
        glEnd();
    }
    if(p.target_scan.draw_actor>=0) {
        for(const auto& target:f.target_projections())if(target.id==p.target_scan.draw_actor) {
            const bool space=!world_.sky.stars.empty();
            std::vector<LockLine> lines;
            if(space) {
                int radius=0;
                if(std::size_t(target.id)<sc.actors.size()) {
                    const auto found=world_.model_radii.find(sc.actors[target.id].model);
                    if(found!=world_.model_radii.end())radius=found->second;
                }
                // A wider FOV draws the target smaller; the box follows it.
                const auto at=fov_point(target.x,target.y,true);
                const auto box=orbital_scan_lines(at[0],at[1],radius,int(std::lround(target.depth*fov_)));
                lines.assign(box.begin(),box.end());
            } else {
                const auto at=fov_point(target.x,target.y,false);
                const auto diamond=scan_lines(at[0],at[1],p.target_scan.remaining);
                lines.assign(diamond.begin(),diamond.end());
            }
            scene_gl::disable(GL_TEXTURE_2D);scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glBegin(GL_LINES);
            for(auto it=lines.rbegin();it!=lines.rend();++it) {
                glColor4f(it->colour[0]/255.f,it->colour[1]/255.f,it->colour[2]/255.f,.5f);
                glVertex2f(space?(it->x0+9)*320.f/512:it->x0,space?it->y0-1:it->y0);
                glVertex2f(space?(it->x1+9)*320.f/512:it->x1,space?it->y1-1:it->y1);
            }
            glEnd();break;
        }
    }
    if(const auto* target=f.pending_projection()) {
        const bool space=!world_.sky.stars.empty();
        const auto from=fov_point(f.acquisition.x,f.acquisition.y,space),to=fov_point(target->x,target->y,space);
        const auto lines=acquisition_lines(from[0],from[1],to[0],to[1],space);
        auto vertex=[&](int x,int y) {
            glVertex2f(space?(x+9)*320.f/512:x,space?y-1:y);
        };
        scene_gl::disable(GL_TEXTURE_2D);
        // Original line packets are semi-transparent. Preserve the native HUD's
        // standard half-background/half-foreground compositing for these lines.
        scene_gl::blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glBegin(GL_LINES);
        // The source prepends each packet to its ordering-table chain.
        for(auto it=lines.rbegin();it!=lines.rend();++it) {
            const auto& segment=*it;
            glColor4f(0,segment.green0/255.f,0,.5f);vertex(segment.x0,segment.y0);
            glColor4f(0,segment.green1/255.f,0,.5f);vertex(segment.x1,segment.y1);
        }
        glEnd();
    }
}
void Renderer::hud(const Scenario& sc,const Flight& f,const Panel& p,bool colour_pass) const {
    button_names_=p.button_names;
    scene_gl::interface_emission(0);
    // The Raptor berth uses the chase picture and rearming strip until release.
    if(p.screen==Screen::flight && (f.dock_start>=0 || sc.entry==Scenario::Entry::prepared ||
       sc.entry==Scenario::Entry::chase || sc.entry==Scenario::Entry::tracking))return;
    glLineWidth(hud_line_width_);
    glColor3f(1,1,1);
    // Draw the clean layer first. Its local emission is laid down before the
    // next panel, so radio, pause and debug backplates occlude the instruments.
    const int intensity=colour_pass && presentation_.hd_instruments?presentation_.phosphor_intensity:0;
    auto layer=[&](const auto& draw) {
        draw();
        if(intensity>0)phosphor_.draw(textures_.at(-1).name,intensity,draw);
    };
    if(!sc.cinematic && f.view_mode!=5 && !p.hud_hidden)
        layer([&]{flight_instruments(sc,f,p);});
    if(f.view_mode!=5 && !p.radio.empty() && p.screen==Screen::flight && !p.hud_hidden) {
        panel(84,67,164,40,SceneShader::hud_gain);
        layer([&] {
            scene_gl::interface_emission(SceneShader::hud_gain);
            glColor3f(.88f,.91f,.87f);
            paragraph(p.radio,93,80,148);
        });
    }
    // MAING 80109448..801094c4: in end state 4 the original blinks this caption
    // in the instrument font, hidden for the first 201 clocks of every 1024.
    if(p.screen==Screen::flight && !sc.cinematic && sc.success_scene_clock>=0 && sc.source_clock()%1024>=201) {
        layer([&] {
            if(colour_pass)scene_gl::interface_emission(SceneShader::hud_gain);
            glColor3f(1,1,1);
            instrument_text("MISSION ACCOMPLISHED",100,131);
        });
    }
    switch (p.screen) {
    case Screen::briefing:
        panel(13,16,294,220);glColor3f(.52f,.87f,.24f);label("MISSION BRIEF",22,24);
        glColor3f(1,1,1);label(p.title,22,38);paragraph(p.briefing,22,58,274);
        if(p.items.empty())label(p.hints.briefing,22,218);else panel_items(p);
        break;
    case Screen::training:
        panel(28,51,264,149);paragraph(p.tutorial,39,64,242);if(p.items.empty())label(p.hints.training,39,182);else panel_items(p);
        break;
    case Screen::pause:
    case Screen::result: {
        panel(38,38,244,176);
        label(p.screen==Screen::pause?"PAUSED":(sc.cinematic?"MOVIE COMPLETE":
              sc.result==MissionResult::success?"MISSION COMPLETE":"MISSION FAILED"),48,50);
        float y=73;
        if(p.screen!=Screen::pause && sc.result==MissionResult::success && !p.custom_debrief.empty())
            y=paragraph(p.custom_debrief.size()>160?p.custom_debrief.substr(0,157)+"...":p.custom_debrief,49,y,222)+5;
        for (size_t i=0;i<sc.objective.size();++i) {
            if(sc.custom_required>=0 && y>173)break;
            if (sc.objective[i]==ObjectiveState::hidden || sc.objective_text[i].empty()) continue;
            if (sc.objective[i]==ObjectiveState::complete) glColor3f(.45f,.8f,.25f);
            else if (sc.objective[i]==ObjectiveState::failed) glColor3f(.95f,.2f,.1f);
            else glColor3f(.86f,.88f,.83f);
            y=paragraph(sc.objective_text[i],49,y,222)+3;
        }
        glColor3f(.9f,.9f,.9f);
        if(p.items.empty())label(p.screen==Screen::pause?p.hints.pause:sc.cinematic?p.hints.movie_result:p.hints.result,48,194);
        else panel_items(p);
        break;
    }
    default: break;
    }
    debug_overlays(p);
}
} // namespace woj::mission
