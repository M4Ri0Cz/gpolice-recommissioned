// Original PAL front-end artwork, native PC campaign UI (docs/SAVES.md).
#include "render.hpp"
#include "../../../shared/settings_layout.h"
#include "../../../shared/settings_type.h"
#include "crt/monitor.hpp"
#include "ui_art_pack.hpp"
#include "fonts.hpp"
#include "presentation.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace woj::mission {
namespace {
constexpr int texture_base=10000;
struct Glyph {
    int texture,x,y,w,h,advance;
    int draw_width=w;
};
// Packed PAL font bounds. Never sample the yellow atlas-edge markers.
constexpr Glyph body[]={
    {133,1,0,1,12,2}, // ASCII 33
    {133,4,0,3,12,4}, // ASCII 34
    {133,9,0,10,12,11}, // ASCII 35
    {133,21,0,6,12,7}, // ASCII 36
    {133,30,0,7,12,8}, // ASCII 37
    {133,39,0,8,12,9}, // ASCII 38
    {133,49,0,3,12,4}, // ASCII 39
    {133,54,0,4,12,5}, // ASCII 40
    {133,1,12,4,12,5}, // ASCII 41
    {133,7,12,7,12,8}, // ASCII 42
    {133,16,12,8,12,9}, // ASCII 43
    {133,25,12,3,12,4}, // ASCII 44
    {133,30,12,7,12,8}, // ASCII 45
    {133,39,12,2,12,3}, // ASCII 46
    {133,43,12,5,12,6}, // ASCII 47
    {133,50,12,8,12,9}, // ASCII 48
    {133,1,24,5,12,6}, // ASCII 49
    {133,7,24,6,12,7}, // ASCII 50
    {133,15,24,6,12,7}, // ASCII 51
    {133,23,24,6,12,7}, // ASCII 52
    {133,31,24,6,12,7}, // ASCII 53
    {133,39,24,6,12,7}, // ASCII 54
    {133,47,24,6,12,7}, // ASCII 55
    {133,55,24,6,12,7}, // ASCII 56
    {133,1,36,6,12,7}, // ASCII 57
    {133,9,36,2,12,3}, // ASCII 58
    {133,13,36,3,12,4}, // ASCII 59
    {133,17,36,5,12,6}, // ASCII 60
    {133,24,36,7,12,8}, // ASCII 61
    {133,33,36,5,12,6}, // ASCII 62
    {133,40,36,6,12,7}, // ASCII 63
    {133,48,36,9,12,10}, // ASCII 64
    {133,1,48,7,12,8}, // ASCII 65
    {133,10,48,6,12,7}, // ASCII 66
    {133,18,48,7,12,8}, // ASCII 67
    {133,26,48,7,12,8}, // ASCII 68
    {133,36,48,7,12,8}, // ASCII 69
    {133,44,48,5,12,6}, // ASCII 70
    {133,51,48,8,12,9}, // ASCII 71
    {136,1,0,7,12,8}, // ASCII 72
    {136,9,0,3,12,4}, // ASCII 73
    {136,14,0,4,12,5}, // ASCII 74
    {136,20,0,7,12,8}, // ASCII 75
    {136,29,0,6,12,7}, // ASCII 76
    {136,36,0,8,12,9}, // ASCII 77
    {136,46,0,7,12,8}, // ASCII 78
    {136,1,12,8,12,9}, // ASCII 79
    {136,11,12,6,12,7}, // ASCII 80
    {136,19,12,8,12,9}, // ASCII 81
    {136,29,12,7,12,8}, // ASCII 82
    {136,37,12,6,12,7}, // ASCII 83
    {136,44,12,7,12,8}, // ASCII 84
    {136,53,12,6,12,7}, // ASCII 85
    {136,1,24,7,12,8}, // ASCII 86
    {136,10,24,10,12,11}, // ASCII 87
    {136,22,24,7,12,8}, // ASCII 88
    {136,30,24,9,12,10}, // ASCII 89
    {136,40,24,7,12,8}, // ASCII 90
    {136,49,24,3,12,4}, // ASCII 91
    {136,54,24,5,12,6}, // ASCII 92
    {136,1,36,3,12,4}, // ASCII 93
    {136,5,36,7,12,8}, // ASCII 94
    {136,13,36,7,12,8}, // ASCII 95
    {136,21,36,3,12,4}, // ASCII 96
    {136,26,36,5,12,6}, // ASCII 97
    {136,34,36,6,12,7}, // ASCII 98
    {136,41,36,5,12,6}, // ASCII 99
    {136,48,36,6,12,7}, // ASCII 100
    {136,55,36,6,12,7}, // ASCII 101
    {136,1,48,4,12,5}, // ASCII 102
    {136,6,48,6,12,7}, // ASCII 103
    {136,14,48,5,12,6}, // ASCII 104
    {136,22,48,1,12,2}, // ASCII 105
    {136,25,48,3,12,4}, // ASCII 106
    {136,29,48,6,12,7}, // ASCII 107
    {136,36,48,1,12,2}, // ASCII 108
    {136,39,48,9,12,10}, // ASCII 109
    {136,50,48,5,12,6}, // ASCII 110
    {139,1,0,6,12,7}, // ASCII 111
    {139,9,0,6,12,7}, // ASCII 112
    {139,17,0,6,12,7}, // ASCII 113
    {139,24,0,4,12,5}, // ASCII 114
    {139,30,0,5,12,6}, // ASCII 115
    {139,36,0,4,12,5}, // ASCII 116
    {139,42,0,5,12,6}, // ASCII 117
    {139,49,0,6,12,7}, // ASCII 118
    {139,1,12,9,12,10}, // ASCII 119
    {139,11,12,6,12,7}, // ASCII 120
    {139,18,12,6,12,7}, // ASCII 121
    {139,26,12,5,12,6}, // ASCII 122
    {139,33,12,6,12,7}, // ASCII 123
    {139,41,12,2,12,3}, // ASCII 124
    {139,45,12,6,12,7}, // ASCII 125
    {139,52,12,6,12,7}, // ASCII 126
};
constexpr Glyph heading[]={
    {210,1,0,12,18,14}, // A
    {210,15,0,12,18,14}, // B
    {210,29,0,12,18,14}, // C
    {210,44,0,12,18,14}, // D
    {210,0,18,9,18,11}, // E
    {210,11,18,8,18,10}, // F
    {210,20,18,12,18,14}, // G
    {210,34,18,12,18,14}, // H
    {210,48,18,6,18,8}, // I
    {210,1,36,12,18,14}, // J
    {210,15,36,12,18,14}, // K
    {210,28,36,8,18,10}, // L
    {210,37,36,16,18,18}, // M
    {213,1,0,12,18,14}, // N
    {213,15,0,12,18,14}, // O
    {213,30,0,12,18,14}, // P
    {213,44,0,12,20,14}, // Q
    {213,1,20,12,18,14}, // R
    {213,14,20,12,18,14}, // S
    {213,29,20,10,18,12}, // T
    {213,41,20,12,18,14}, // U
    {213,0,38,13,18,15}, // V
    {213,13,38,18,18,20}, // W
    {213,33,38,13,18,15}, // X
    {216,1,0,12,18,14}, // Y
    {216,14,0,10,18,12}, // Z
};
static_assert(std::size(body)==94 && std::size(heading)==26);
// FRONT78d90: the credits use distinct 15-pixel atlases and advances.
Glyph credits_glyph(unsigned char c) {
    if(c>='a' && c<='z') {
        constexpr int u[]={0,6,12,18,24,30,36,42,48,51,54,60,0,10,16,23,29,35,40,46,51,0,6,17,22,28};
        int w=6;if(c=='i'||c=='j'||c=='l')w=3;else if(c=='r'||c=='t'||c=='x')w=5;else if(c=='o'||c=='u')w=7;else if(c=='m')w=10;else if(c=='w')w=11;
        return {117,u[c-'a'],c<'m'?0:c<'v'?15:30,w,15,w+1};
    }
    if(c>='A' && c<='Z') {
        constexpr int u[]={0,9,17,24,32,39,46,54,0,3,10,18,25,37,46,54,0,10,18,26,34,42,49,0,9,18};
        constexpr int w[]={9,8,7,8,7,7,8,8,3,7,8,7,12,9,8,7,10,8,8,8,8,7,14,9,9,8};
        return {175,u[c-'A'],c<'I'?0:c<'Q'?15:c<'X'?30:45,w[c-'A'],15,w[c-'A']+1};
    }
    if(c>='0' && c<='9') {
        constexpr int u[]={0,7,11,18,26,34,41,48,55,0};int w=c=='1'?4:(c=='3'||c=='4'||c=='8')?8:7;
        return {219,u[c-'0'],c<'9'?0:15,w,15,w+1};
    }
    if(c=='\'')return {117,47,30,3,15,4};
    if(c=='.')return {117,34,30,2,15,3};
    if(c=='-')return {117,39,33,6,15,7};
    if(c=='/')return {117,50,30,11,15,12};
    return {0,0,0,0,0,6};
}
Glyph frontend_glyph(unsigned char c,bool large,bool remastered) {
    if(c>=128 && remastered) {
        const int advance=c==0x92?body['\''-33].advance:c==0x85?3*body['.'-33].advance:7;
        return {fonts::body-texture_base,8*(c%16),8*(c/16),6,8,advance};
    }
    if(c==' ')return {0,0,0,0,0,large?8:4};
    if(large) {
        if(c>='a' && c<='z')c-=32;
        if(c>='A' && c<='Z') {
            auto glyph=heading[c-'A'];
            if(remastered && c=='I') {
                // The GP1 I is a single stem packed into the wider PAL cell.
                glyph.draw_width=2;
                glyph.advance=glyph.draw_width+2;
            }
            return glyph;
        }
    }
    if(c<33 || c>126)c='?';
    return body[c-33];
}
void box(float x,float y,float w,float h) {
    scene_gl::disable(GL_TEXTURE_2D);
    glColor4f(.015f,.02f,.025f,.28f);
    glBegin(GL_QUADS);glVertex2f(x,y);glVertex2f(x+w,y);glVertex2f(x+w,y+h);glVertex2f(x,y+h);glEnd();
    glColor4f(.65f,.67f,.67f,.85f);
    glBegin(GL_LINE_LOOP);glVertex2f(x,y);glVertex2f(x+w,y);glVertex2f(x+w,y+h);glVertex2f(x,y+h);glEnd();
}
}
float fonts::menu_body_width(std::string_view text,float tracking) {
    float width=0;
    for(unsigned char ch:fonts::cells(text))width+=frontend_glyph(ch,false,true).advance+tracking;
    return width;
}
std::vector<std::string> fonts::menu_lines(std::string_view text,float max_width) {
    std::vector<std::string> result;
    std::istringstream words{std::string(text)};
    std::string word,line;
    float width=0;
    constexpr float space=4+menu_copy_tracking;
    while(words>>word) {
        const auto cells=fonts::cells(word);
        const float word_width=menu_body_width(word,menu_copy_tracking);
        if(!line.empty() && width+space+word_width>max_width) {
            result.push_back(std::move(line));line.clear();width=0;
        }
        if(!line.empty()){line+=' ';width+=space;}
        for(unsigned char ch:cells) {
            const float advance=frontend_glyph(ch,false,true).advance+menu_copy_tracking;
            if(width+advance>max_width){result.push_back(std::move(line));line.clear();width=0;}
            line+=char(ch);width+=advance;
        }
    }
    if(!line.empty() || result.empty())result.push_back(std::move(line));
    return result;
}
void Renderer::load_frontend(const std::filesystem::path& path) {
    frontend_assets_=path.parent_path();
    std::ifstream in(path,std::ios::binary);
    if(!in) {
        std::cerr<<"[campaign] Original menu artwork missing; launch with ./play to reimport the mission cache\n";
        return;
    }
    auto fail=[] {throw std::runtime_error("Invalid frontend.bin; launch with ./play after moving aside the damaged mission cache");};
    auto u16=[&] {unsigned char b[2];if(!in.read(reinterpret_cast<char*>(b),2))fail();return unsigned(b[0])+(unsigned(b[1])<<8);};
    auto u32=[&] {const auto lo=u16(),hi=u16();return lo+(hi<<16);};
    char magic[8];if(!in.read(magic,8) || std::string(magic,8)!="WOJUI001")fail();
    const auto count=u32();if(count!=9 && count!=12 && count!=15)fail();
    std::map<int,std::pair<int,int>> expected={{133,{64,64}},{136,{64,64}},{139,{64,64}},
        {210,{64,64}},{213,{64,64}},{216,{32,32}},{192,{16,16}},{195,{16,16}},{272,{512,256}}};
    if(count>=12) {expected[157]={32,32};expected[163]={32,32};expected[19]={64,16};}
    if(count==15) {expected[117]={64,64};expected[175]={64,64};expected[219]={64,64};}
    for(unsigned i=0;i<count;++i) {
        const auto id=u32(),w=u16(),h=u16();
        const auto it=expected.find(int(id));
        if(it==expected.end() || it->second!=std::pair<int,int>{int(w),int(h)})fail();
        std::vector<unsigned char> data(w*h*4);
        if(!in.read(reinterpret_cast<char*>(data.data()),std::streamsize(data.size())))fail();
        GLuint texture;glGenTextures(1,&texture);scene_gl::bind_texture(GL_TEXTURE_2D,texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,int(w),int(h),0,GL_RGBA,GL_UNSIGNED_BYTE,data.data());
        textures_[texture_base+int(id)]={texture,int(w),int(h)};
        expected.erase(it);
    }
    if(in.peek()!=EOF || !expected.empty())fail();
    frontend_ready_=true;
    std::cerr<<"[campaign] Original PAL front-end background, fonts and prompts loaded\n";
}
float Renderer::frontend_width(std::string_view text,bool large,float tracking) const {
    float width=0;
    for(unsigned char c:fonts::cells(text))width+=frontend_glyph(c,large,remastered_menu_fonts_).advance+tracking;
    return text.empty()?0:width-tracking;
}
void Renderer::frontend_text(std::string_view text,float x,float y,bool large,float clip_top,float clip_bottom,float tracking) const {
    for(unsigned char c:fonts::cells(text)) {
        const auto g=frontend_glyph(c,large,remastered_menu_fonts_);
        if(g.texture) {
            if(frontend_ready_ || remastered_menu_fonts_) {const float height=c>=128 && remastered_menu_fonts_?12.f:float(g.h);
                const float top=std::max(y,clip_top),bottom=std::min(y+height,clip_bottom);
                if(bottom>top)region(texture_base+g.texture,x,top,float(g.draw_width),bottom-top,float(g.x),float(g.y)+(top-y)*g.h/height,float(g.w),(bottom-top)*g.h/height);}
            else {glPushMatrix();glTranslatef(x,y,0);glScalef(large?2:1,large?2:1.5f,1);label(std::string(1,char(c)),0,0);glPopMatrix();}
        }
        x+=g.advance+tracking;
    }
}
float Renderer::frontend_paragraph(std::string_view text,float x,float y,float width,int lines) const {
    std::string row;
    auto flush=[&] {if(lines-->0) {frontend_text(row,x,y);y+=12;}row.clear();};
    std::istringstream words{std::string(text)};std::string word;
    while(words>>word && lines>0) {
        if(!row.empty()) {
            if(frontend_width(row+" "+word)>width)flush();
            else row+=' ';
        }
        // Bound unbroken filesystem/error tokens too.
        for(char c:fonts::cells(word)) {
            if(frontend_width(row+std::string(1,c))>width)flush();
            if(lines<=0)break;
            row+=c;
        }
    }
    if(!row.empty() && lines>0)flush();
    return y;
}
// The master spans the same 4:3 frame as the PAL text, hit targets and model projection.
bool Renderer::menu_backdrop(const std::filesystem::path& assets,int picture) {
    if(!hd_menu_art_ || !(picture==18 || picture==272 || picture==273 || picture==274 || picture==1273))
        return false;
    if(menu_art_source_!=assets) {
        menu_art_source_=assets;
        menu_art_pack_=ui_art::installed_pack(assets,"menu-scenes-v1");
        menu_art_id_=-1;
    }
    constexpr int slot=texture_base+998;
    int wanted=0;
    while(wanted<6 && (30<<wanted)<layout_.frame.h)++wanted;
    if(menu_art_id_!=picture || menu_art_level_!=wanted) {
        menu_art_id_=picture;menu_art_level_=wanted;menu_art_width_=0;
        GLint maximum=0;glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximum);
        const auto path=menu_art_pack_/(std::to_string(picture)+".bin");
        for(int level=wanted;!menu_art_pack_.empty() && level>=0;--level) {
            const int w=40<<level,h=30<<level,tw=64<<level,th=32<<level;
            if(tw>maximum || th>maximum)continue;
            const auto data=ui_art::read_plane(path,picture,level,40,30,"WOJMENU1");
            if(data.empty())break;
            auto& tex=textures_[slot];
            if(!tex.name)glGenTextures(1,&tex.name);
            scene_gl::bind_texture(GL_TEXTURE_2D,tex.name);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,tw,th,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
            GLint actual_w=0,actual_h=0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&actual_w);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&actual_h);
            if(actual_w!=tw || actual_h!=th)continue;
            glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
            glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,data.data());
            glPopClientAttrib();
            tex.width=tw;tex.height=th;menu_art_width_=w;menu_art_height_=h;
            break;
        }
        if(!menu_art_width_ && !menu_art_pack_.empty()) {
            // A picture that passed the start-up check but fails here (its pixel
            // checksum, or a file changed since) takes the whole HD menus with it:
            // Original lettering and pictures, no monitor, never one retail picture
            // among HD ones (docs/GRAPHICS-SETUP.md#hd-presentation).
            presentation::menu_art_failed("Menu art damaged: menu-scenes-v1");
            std::cerr<<"[presentation] Menus show Original menus: Menu art damaged: menu-scenes-v1 (picture "<<picture<<")\n";
            set_menu_fonts(false);
            if(monitor_)monitor_->set_enabled(false);
            return false;
        }
    }
    if(!menu_art_width_)return false;
    region(slot,0,0,512,256,.5f,.5f,float(menu_art_width_-1),float(menu_art_height_-1));
    return true;
}
namespace {
void menu_plate(float left,float top,float right,float bottom) {
    scene_gl::disable(GL_TEXTURE_2D);
    glColor4f(0,0,0,Panel::menu_opacity);
    glRectf(left,top,right,bottom);
    glColor4f(1,1,1,1);
}
}
void Renderer::campaign_page(const Panel::Campaign& c) {
    scene_gl::interface_emission(0);glColor4f(1,1,1,1);
    if(!menu_backdrop(frontend_assets_,272) && frontend_ready_)sprite(texture_base+272,0,0,512,256);
    if(monitor_ && monitor_->active())menu_plate(0,0,512,256);
    else menu_plate(28,5,484,249);
    const std::string title=c.saving?"SAVE GAME":"LOAD GAME";
    glColor4f(1,1,1,1);frontend_text(title,(512-frontend_width(title,true))/2,48,true);
    glLineWidth(std::max(1.f,float(layout_.frame.h)/768.f));
    using Phase=Panel::Campaign::Phase;
    if(c.phase==Phase::slots) {
        glColor3f(1,.22f,.22f);frontend_text(c.saving?"save game":"load game",215,94);
        box(215.5f,130.5f,60,77);box(285.5f,109.5f,170,98);
        for(int i=0;i<4;++i) {
            if(i==c.selected)glColor3f(1,.22f,.22f);else glColor3f(.86f,.86f,.86f);
            frontend_text(c.slots[std::size_t(i)],219,131+18.f*i);
        }
        float y=113;
        glColor3f(.95f,.95f,.95f);
        for(const auto& line:c.details) {
            if(y>197)break;
            if(line.empty())y+=6;
            else y=frontend_paragraph(line,290,y,160,int((209-y)/12));
        }
    } else {
        box(107.5f,100.5f,297,105);
        glColor3f(1,.22f,.22f);
        const std::string label=c.phase==Phase::overwrite?"Overwrite?":c.phase==Phase::success?"Save successful":c.saving?"Save failed":"Cannot load game";
        frontend_text(label,(512-frontend_width(label))/2,111);
        glColor3f(.95f,.95f,.95f);
        if(c.phase==Phase::overwrite) {
            frontend_paragraph("Replace the saved game in slot "+std::to_string(c.selected+1)+"?",125,134,262,2);
            for(int i=0;i<2;++i) {
                glColor3f(1,i==c.choice?.22f:1.f,i==c.choice?.22f:1.f);
                frontend_text(i?"Yes":"No",i?277.f:213.f,166);
            }
        } else frontend_paragraph(c.message,125,134,262,5);
    }
    // Original prompt artwork plus the actual current bindings. The picture
    // identifies the menu action; the text always names the usable PC input.
    glColor3f(1,1,1);
    if(frontend_ready_)sprite(texture_base+(textures_.count(texture_base+157)?157:192),47,225,20,16);
    const std::string back=(c.back_key.empty()?"":c.back_key+"  ")+"Back";
    frontend_paragraph(back,76,226,125,2);
    const std::string select=(c.select_key.empty()?"":c.select_key+"  ")+
        (c.phase==Phase::success || c.phase==Phase::error?"Continue":"Select");
    const float sx=std::max(332.f,466-frontend_width(select));
    if(frontend_ready_)sprite(texture_base+(textures_.count(texture_base+163)?163:195),sx-26,225,20,16);
    frontend_paragraph(select,sx,226,466-sx,2);
    if(!frontend_ready_) {glColor3f(1,.7f,.25f);frontend_paragraph("Menu artwork missing. Launch with ./play to reimport.",70,76,380,2);}
    glColor4f(1,1,1,1);
}

// These are separate foreground labels. The picture cache, including all
// lettering and drawings in the source image, always uses its original bytes.
void Renderer::picture_caption(int id) const {
    auto overlay=[&](std::string_view words,int left,int top,int right,int bottom,bool heading,bool dark,bool orange) {
        if(dark)glColor3ub(10,13,17);else glColor3ub(249,249,247);
        scene_gl::disable(GL_TEXTURE_2D);
        glRectf(float(left),float(top),float(right),float(bottom));
        if(orange)glColor3ub(dark?255:178,dark?106:48,dark?62:16);
        else if(dark)glColor3ub(248,248,248);else glColor3ub(19,23,27);
        // Gallery captions share one type size. The rectangles only mask the
        // original caption ink; their widths and heights never set tracking
        // or stretch an individual word. Both faces share an eight-pixel cap.
        const bool loading=id<22;
        const float baseline=loading?bottom-5.f:std::floor((top+bottom)*.5f)+3;
        const float sy=loading?3.f:heading?8.f/14:1.f;
        const float sx=loading?(right-left-2)/frontend_width(words):
                       heading?103.f/frontend_width("GP DATAFILES",true):1.f;
        const float origin=baseline-(heading?16:10)*sy;
        glPushMatrix();glTranslatef(float(left+1),origin,0);
        glScalef(sx,sy,1);
        frontend_text(words,0,0,heading,(top-origin)/sy,(bottom-origin)/sy);glPopMatrix();
    };
    if(id>=12 && id<=16) {
        glPushMatrix();glScalef(512.f/160,256.f/176,1);
        overlay("..loading",3,113,87,148,false,true,false);glPopMatrix();
    } else if(id>=22 && id<=111) {
        struct Caption {int id,hleft,hright,left,right,top,bottom;bool dark;const char* words;};
        static constexpr Caption captions[]={
#include "gallery_captions.inc"
        };
        for(const auto& c:captions)if(c.id==id) {
            glPushMatrix();glScalef(1,256.f/240,1);
            overlay("GP DATAFILES",c.hleft,c.top,c.hright,c.bottom,true,c.dark,false);
            overlay(c.words,c.left,c.top,c.right,c.bottom,false,c.dark,true);
            glPopMatrix();break;
        }
    }
    glColor4f(1,1,1,1);
}

// The settings face is prepared on the build machine. Its power-of-two
// allocation also fits cards which require padding for non-square atlases.
namespace { constexpr int settings_face_id=19999; }
bool Renderer::settings_font_ready(){
    if(auto it=textures_.find(settings_face_id);it!=textures_.end())return it->second.name!=0;
    static_assert(sizeof gp_settings_face==104+1024*432);
    std::vector<unsigned char> pixels(1024*512);
    std::copy_n(gp_settings_face+104,1024*432,pixels.begin());
    auto& font=textures_[settings_face_id];
    glGenTextures(1,&font.name);
    if(!font.name)return false;
    scene_gl::bind_texture(GL_TEXTURE_2D,font.name);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_ALPHA,1024,512,0,GL_ALPHA,GL_UNSIGNED_BYTE,pixels.data());
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&font.width);
    if(!font.width){glDeleteTextures(1,&font.name);font.name=0;return false;}
    font.height=512;
    return true;
}
void Renderer::settings_text(std::string_view str,float x,float y,float size) const {
    const auto glyph=[](unsigned char c){return (c>=32 && c<128?c:'?')-32;};
    const auto cells=fonts::cells(str);
    if(x<0){float w=0;for(unsigned char c:cells)w+=gp_body_advance(glyph(c),size);x=(GP_PAGE_W-w)/2;}
    scene_gl::enable(GL_TEXTURE_2D);scene_gl::bind_texture(GL_TEXTURE_2D,textures_.at(settings_face_id).name);
    glBegin(GL_QUADS);
    for(unsigned char c:cells){
        const int id=glyph(c);
        if(id){float u=(id%16)/16.f,v=(id/16)*72/512.f,r=x+size*1.14f,b=y+size*1.125f;
            glTexCoord2f(u,v);glVertex2f(x,y);glTexCoord2f(u+1/16.f,v);glVertex2f(r,y);
            glTexCoord2f(u+1/16.f,v+72/512.f);glVertex2f(r,b);glTexCoord2f(u,v+72/512.f);glVertex2f(x,b);}
        x+=gp_body_advance(id,size);
    }
    glEnd();scene_gl::disable(GL_TEXTURE_2D);
}
void Renderer::frontend_page(const Panel::Frontend& page) {
    scene_gl::interface_emission(0);glColor4f(1,1,1,1);
    constexpr int picture=texture_base+999;
    const bool live_weapon=page.image==273 && page.preview_group && page.preview_model;
    const bool hd=menu_backdrop(page.assets,live_weapon?1273:page.image);
    if(!hd && page.image!=272 && page.image>=0) {
        const auto path=page.assets/"menu"/(std::to_string(page.image)+".rgba");
        if(menu_image_id_!=page.image || menu_image_path_!=path) {
            std::ifstream in(path,std::ios::binary);
            unsigned char header[4];
            if(!in.read(reinterpret_cast<char*>(header),4))throw std::runtime_error("Missing original menu picture: "+path.u8string());
            const int w=header[0]+256*header[1],h=header[2]+256*header[3];
            if(w<1 || h<1 || w>512 || h>512)throw std::runtime_error("Invalid original menu picture dimensions");
            int tw=1,th=1;while(tw<w)tw*=2;while(th<h)th*=2;
            std::vector<unsigned char> pixels(std::size_t(tw)*th*4,0);
            for(int y=0;y<h;++y)
                if(!in.read(reinterpret_cast<char*>(pixels.data()+std::size_t(y)*tw*4),w*4))throw std::runtime_error("Truncated original menu picture");
            if(in.peek()!=EOF)throw std::runtime_error("Trailing original menu picture data");
            auto& sprite=textures_[picture];
            if(!sprite.name)glGenTextures(1,&sprite.name);
            scene_gl::bind_texture(GL_TEXTURE_2D,sprite.name);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,tw,th,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            sprite.width=tw;sprite.height=th;
            menu_image_id_=page.image;menu_image_path_=path;
            // Store authored dimensions separately from the POT allocation.
            menu_image_width_=w;menu_image_height_=h;
        }
        if(page.image==7)region(picture,512.f*112/320,256.f*80/252,512.f*96/320,256.f*48/252,0,0,float(menu_image_width_),float(menu_image_height_));
        else if(page.image==18)region(picture,0,256.f*90/540,512,256.f*336/540,0,0,float(menu_image_width_),float(menu_image_height_));
        else region(picture,0,0,512,256,0,0,float(menu_image_width_),float(menu_image_height_));
    } else if(!hd && page.image==272 && frontend_ready_)sprite(texture_base+272,0,0,512,256);
    if(remastered_menu_fonts_)picture_caption(page.image);
    if(!hd && page.image==18 && !page.text.empty() && textures_.count(texture_base+19))sprite(texture_base+19,94,256.f*288/540,64,256.f*16/540);
    const bool title_prompt=page.image==18 && !page.text.empty();
    const bool has_plate=page.image==272 || page.image==273 || page.image==274 || title_prompt;
    if(has_plate && monitor_ && monitor_->active())menu_plate(0,0,512,256);
    else if(page.image==272)menu_plate(GP_PAGE_PLATE_X,GP_PAGE_PLATE_Y,GP_PAGE_PLATE_X+GP_PAGE_PLATE_W,GP_PAGE_PLATE_Y+GP_PAGE_PLATE_H);
    else if(page.image==274) {
        menu_plate(28,5,486,126);
        menu_plate(207,199,507,248);
    } else if(page.image==273) {
        menu_plate(245,6,505,122);
        menu_plate(28,130,485,216);
        menu_plate(23,222,505,249);
    } else if(title_prompt) {
        if(hd) {
            const auto& prompt=page.text.front();
            menu_plate(474-frontend_width(prompt.text,prompt.large,prompt.tracking),220,493,246);
        }
        else menu_plate(181,220,331,246);
    }
    if(page.preview_group && page.preview_model)
        frontend_model(page.assets,page.preview_group,page.preview_model,page.image==274,page.preview_angle,page.preview_depth,hd);
    for(const auto& r:page.fills) {
        scene_gl::disable(GL_TEXTURE_2D);
        glColor4f(((r.colour>>16)&255)/255.f,((r.colour>>8)&255)/255.f,(r.colour&255)/255.f,r.alpha);
        glRectf(r.x,r.y,r.x+r.w,r.y+r.h);
    }
    for(const auto& r:page.boxes) {
        if(page.image==273 && r.selected) {
            scene_gl::disable(GL_TEXTURE_2D);glColor3ub(238,58,54);
            const float a=r.x,b=r.y,c=a+r.w,d=b+r.h,stroke=.9f;
            glRectf(a,b,c,b+stroke);glRectf(a,d-stroke,c,d);
            glRectf(a,b+stroke,a+stroke,d-stroke);glRectf(c-stroke,b+stroke,c,d-stroke);
            continue;
        }
        box(r.x,r.y,r.w,r.h);
        if(r.selected) {
            glColor4f(.7f,.03f,.03f,.4f);scene_gl::disable(GL_TEXTURE_2D);
            glBegin(GL_QUADS);glVertex2f(r.x,r.y);glVertex2f(r.x+r.w,r.y);glVertex2f(r.x+r.w,r.y+r.h);glVertex2f(r.x,r.y+r.h);glEnd();
        }
    }
    const bool use_settings_font=page.settings_page && settings_font_ready();
    for(const auto& t:page.text) {
        glColor3f(float((t.colour>>16)&255)/255,float((t.colour>>8)&255)/255,float(t.colour&255)/255);
        // Large settings labels use the active menu atlas, just like the root menu.
        if(use_settings_font && (!t.large || !(frontend_ready_ || remastered_menu_fonts_))) {
            settings_text(t.text,t.x,t.y,t.size>0?t.size:t.large?18:12);continue;
        }
        if(remastered_menu_fonts_ && t.auxiliary!=fonts::Auxiliary::count) {
            const bool briefing=t.auxiliary==fonts::Auxiliary::briefing;
            if(briefing) {
                // Use the sharp briefing glyph alpha and the PAL header ink.
                glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_COMBINE);
                glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_RGB,GL_REPLACE);
                glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE0_RGB,GL_PRIMARY_COLOR);
                glTexEnvi(GL_TEXTURE_ENV,GL_COMBINE_ALPHA,GL_MODULATE);
            }
            auxiliary_text(t.auxiliary,t.text,t.x,t.y+2,briefing?8.f:9.f,briefing?7.f:8.f);
            if(briefing) {glTexEnvi(GL_TEXTURE_ENV,GL_SOURCE0_RGB,GL_TEXTURE);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);}
        } else if(t.credits) {
            float x=t.x;for(unsigned char c:t.text) {const auto g=credits_glyph(c);
                if(g.texture)region(texture_base+g.texture,x,t.y,float(g.w),float(g.h),float(g.x),float(g.y),float(g.w),float(g.h));
                x+=g.advance;
            }
        } else {
            const float width=frontend_width(t.text,t.large,t.tracking);
            const float x=hd && page.image==18 ? 485-width : t.x<0 ? (512-width)/2 : t.x;
            if(hd && (page.image==272 || page.image==18 || page.image==273)) {
                glColor4f(0,0,0,.82f);
                frontend_text(t.text,x+.9f,t.y+.8f,t.large,t.clip_top,t.clip_bottom,t.tracking);
                glColor3ub(t.colour>>16,(t.colour>>8)&255,t.colour&255);
            }
            frontend_text(t.text,x,t.y,t.large,t.clip_top,t.clip_bottom,t.tracking);
        }
    }
    if(page.prompts) {
        glColor3f(1,1,1);
        if(frontend_ready_)sprite(texture_base+(textures_.count(texture_base+157)?157:192),47,225,20,16);
        frontend_text(page.back_key+"  Back",76,226);
        const std::string select=page.select_key+"  Select";
        const float x=std::max(310.f,466-frontend_width(select));
        if(frontend_ready_)sprite(texture_base+(textures_.count(texture_base+163)?163:195),x-26,225,20,16);
        frontend_text(select,x,226);
    }
    glColor4f(1,1,1,1);
}
std::array<double,2> Renderer::frontend_point(int window_x,int window_y) const {
    const auto p=hud_point(window_x,window_y);
    return {p[0]*512/320,p[1]*256/252};
}
int Renderer::frontend_hit(const Panel::Frontend& page,int window_x,int window_y) const {
    const auto [x,y]=frontend_point(window_x,window_y);
    if(x<0 || x>=512 || y<0 || y>=256)return -4;
    for(auto it=page.hits.rbegin();it!=page.hits.rend();++it)
        if(x>=it->x && x<it->x+it->w && y>=it->y && y<it->y+it->h)return it->action;
    if(page.prompts && y>=220 && y<250) {
        if(x>=40 && x<210)return -2;
        if(x>=290 && x<480)return -3;
    }
    return -1;
}
} // namespace woj::mission
