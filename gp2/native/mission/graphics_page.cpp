// Graphics Setup uses the same 512 x 256 canvas and CRT pointer transform as Options.
#include "main_menu.hpp"
#include "../../../shared/settings_layout.h"
#include <algorithm>
#include <cmath>

namespace woj::mission {
namespace {
using G=GraphicsMenu;
constexpr int display_heading=-10,advanced_heading=-11,more_heading=-12;
constexpr int rows[]={display_heading,G::window_mode,G::resolution,G::blur,G::blur_intensity,G::fov,G::vsync,G::aa,G::filtering,G::gamma,
    advanced_heading,G::depth,G::bloom,G::intensity,G::shadows,G::opacity,G::haze,G::effects,G::traffic,
    more_heading,G::hud,G::menus,G::detail,G::unlocked,G::fps};
constexpr int scroll_max=int(std::size(rows))-G::visible_rows;
constexpr int row_y=GP_LIST_Y,pitch=GP_LIST_PITCH,track_length=pitch*G::visible_rows;
constexpr float thumb_length=float(track_length)*G::visible_rows/std::size(rows);
constexpr int arrow_base=100,slider_base=200,scrollbar=300;
constexpr int slider_left=GP_VALUE_X,slider_width=GP_SLIDER_WIDTH;
constexpr unsigned white=0xffffff,gold=0xffbc55,dim=0x858585;
}
void MainMenu::finish_graphics(bool keep) {
    if(keep)host_.graphics_save(graphics_);
    if(preview_until_)host_.finish_preview(keep);
    preview_until_=0;drag_=-1;
    open("options");selected_=4;
}
void MainMenu::graphics_field(const controls::FieldInput& in,const controls::Controls::Navigation& nav,
                              controls::Controls& controls,const Renderer& renderer) {
    const bool confirm=in.player.confirm;
    const bool cancel=in.player.back || in.player.pause;
    const auto [x,y]=renderer.frontend_point(in.pointer_x,in.pointer_y);
    const bool motion=in.pointer && (in.pointer_x!=last_x_ || in.pointer_y!=last_y_);
    last_x_=in.pointer_x;last_y_=in.pointer_y;
    int hit=-1;
    if(in.click || motion)hit=renderer.frontend_hit(view(controls),in.pointer_x,in.pointer_y);
    if(page_=="keep-display") {
        if(cancel || SDL_GetTicks64()>=preview_until_) {finish_graphics(false);controls.rearm();return;}
        if(nav.adjust || nav.step)selected_=1-selected_;
        if((motion || in.click) && (hit==0 || hit==1))selected_=hit;
        if(confirm || (in.click && (hit==0 || hit==1))) {
            finish_graphics(selected_==1);controls.rearm();
        }
        return;
    }
    if(cancel) {finish_graphics(false);controls.rearm();return;}
    if(!in.pointer_held)drag_=-1;
    if(nav.step || nav.home || nav.end) {
        const int step=std::abs(nav.step)==10?(nav.step>0?G::visible_rows:-G::visible_rows):nav.step;
        selected_=nav.home?int(G::preset):nav.end?int(G::ok):std::clamp(selected_+step,0,int(G::ok));
        if(selected_>G::preset && selected_<G::cancel) {
            int i=int(std::find(std::begin(rows),std::end(rows),selected_)-std::begin(rows));
            graphics_top_=std::clamp(graphics_top_,i-G::visible_rows+1,i);
        }
    }
    graphics_top_=std::clamp(graphics_top_-nav.wheel,0,scroll_max);
    if(nav.adjust)graphics_.step(G::Row(selected_),nav.adjust);
    if((motion || in.click) && drag_<0 && hit>=0 && hit<scrollbar) {
        selected_=hit>=slider_base?hit-slider_base:hit>=arrow_base?(hit-arrow_base)/2:hit;
    }
    if(in.click && hit>=arrow_base && hit<slider_base)graphics_.step(G::Row(selected_),(hit-arrow_base)%2?1:-1);
    if(in.click && hit>=slider_base && hit<scrollbar && graphics_.enabled(G::Row(selected_)))drag_=selected_;
    if(in.click && hit==scrollbar) {
        drag_=scrollbar;
        const float top=row_y+(track_length-thumb_length)*graphics_top_/scroll_max;
        scroll_grab_=y>=top && y<top+thumb_length?y-top:thumb_length/2;
    }
    if(drag_==scrollbar && (x>=0 || y>=0)) {
        graphics_top_=std::clamp(int(std::lround((y-row_y-scroll_grab_)*scroll_max/(track_length-thumb_length))),0,scroll_max);
    } else if(drag_>=0 && drag_!=scrollbar && (x>=0 || y>=0)) {
        auto r=G::Row(drag_);
        const int low=graphics_.minimum(r),high=graphics_.maximum(r);
        graphics_.select(r,std::clamp(low+int(std::lround((x-slider_left)*(high-low)/slider_width)),low,high));
    }
    if(confirm || (in.click && (hit==G::cancel || hit==G::ok))) {
        if(selected_==G::cancel)finish_graphics(false);
        else if(selected_==G::ok) {
            host_.graphics_validate(graphics_);
            const auto& a=graphics_.initial;const auto& b=graphics_.candidate;
            if(a.fullscreen!=b.fullscreen || a.resolution!=b.resolution || (b.resolution==display::ResolutionMode::fixed && (a.width!=b.width || a.height!=b.height))) {
                host_.preview_resolution(b);
                open("keep-display");preview_until_=SDL_GetTicks64()+15000;
            } else finish_graphics(true);
        }
        controls.rearm();
    }
}
void MainMenu::graphics_view(Panel::Frontend& p) const {
    p.prompts=false;
    auto text=[&](std::string s,float x,float y,unsigned colour=white,bool large=false) {
        p.text.push_back({std::move(s),x,y,large,colour});
    };
    auto button=[&](int id,const char* label,float x,float y) {
        text(label,x,y,id==selected_?gold:white);
        p.hits.push_back({id,x-8,y-3,70,18});
    };
    text("GRAPHICS SETUP",-1,11,gold,true);
    if(page_=="keep-display") {
        text("Keep these display settings?",-1,94);
        const auto now=SDL_GetTicks64();
        text("Reverts in "+std::to_string((std::max(now,preview_until_)-now+999)/1000)+" seconds",-1,120);
        button(0,"Revert",147,166);button(1,"Keep",321,166);return;
    }
    auto row=[&](G::Row r,float y) {
        const auto colour=!graphics_.enabled(r)?dim:r==selected_?gold:white;
        text(G::label(r),GP_LABEL_X,y,colour);
        p.hits.push_back({r,42,y-1,409,16});
        text("<",GP_ARROW_LEFT,y,graphics_.can_step(r,-1)?colour:dim);
        text(">",GP_ARROW_RIGHT,y,graphics_.can_step(r,1)?colour:dim);
        p.hits.push_back({arrow_base+2*r,232,y-2,21,17});
        p.hits.push_back({arrow_base+2*r+1,431,y-2,24,17});
        if(G::slider(r)) {
            const int low=graphics_.minimum(r);
            const float pos=slider_left+float(slider_width)*(graphics_.index(r)-low)/(graphics_.maximum(r)-low);
            p.fills.push_back({slider_left,y+5,slider_width,2,dim,1});
            p.fills.push_back({pos-2,y+1,4,10,colour,1});
            p.hits.push_back({slider_base+r,slider_left-4,y-2,slider_width+8,17});
            text(graphics_.value(r),GP_NUMBER_X,y,colour);
        } else text(graphics_.value(r),GP_VALUE_X,y,graphics_.available(r,graphics_.index(r))?colour:dim);
    };
    row(G::preset,GP_PRESET_Y);
    for(int k=0;k<G::visible_rows;++k) {
        const int id=rows[graphics_top_+k];const float y=row_y+k*pitch;
        if(id<0)text(id==display_heading?"Display":id==advanced_heading?"Advanced":"More",-1,y,gold);
        else row(G::Row(id),y);
    }
    p.fills.push_back({466,row_y,4,track_length,0x656565,.75f});
    p.fills.push_back({465,row_y+(track_length-thumb_length)*graphics_top_/scroll_max,6,thumb_length,gold,1});
    p.hits.push_back({scrollbar,459,row_y,16,track_length});
    button(G::cancel,"Cancel",GP_CANCEL_X,GP_FOOTER_Y);button(G::ok,"OK",GP_OK_X,GP_FOOTER_Y);
    // Why the highlighted HUD or Menus choice is greyed out, as in the first game.
    if(selected_>G::preset && selected_<G::cancel) {
        if(auto why=graphics_.hint(G::Row(selected_));!why.empty()) {
            Panel::Frontend::Text hint{std::move(why),-1,GP_FOOTER_Y,false,dim};hint.size=10;p.text.push_back(std::move(hint));
        }
    }
}
}
