#include "display.hpp"
#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace woj::display {
namespace {
int checked_monitor(int monitor,std::vector<std::string>* notes) {
    const int count=SDL_GetNumVideoDisplays();
    if(monitor>=0 && monitor<count)return monitor;
    if(notes)notes->push_back("Monitor "+std::to_string(monitor)+" is not connected ("+std::to_string(std::max(count,0))+
                              " available); using monitor 0");
    return 0;
}
}

bool ModeList::offers(int w,int h) const {
    return std::any_of(modes.begin(),modes.end(),[&](const Mode& m){return m.w==w && m.h==h;});
}

ModeList modes_for(int monitor) {
    ModeList list;
    list.monitor=checked_monitor(monitor,nullptr);
    if(const char* name=SDL_GetDisplayName(list.monitor))list.name=name;
    SDL_DisplayMode desktop{};
    if(!SDL_GetDesktopDisplayMode(list.monitor,&desktop))list.desktop={desktop.w,desktop.h};
    const int count=SDL_GetNumDisplayModes(list.monitor);
    for(int i=0;i<count;++i) {
        SDL_DisplayMode m{};
        if(SDL_GetDisplayMode(list.monitor,i,&m) || m.w<min_width || m.h<min_height ||
           m.w>max_dimension || m.h>max_dimension)continue;
        if(!list.offers(m.w,m.h))list.modes.push_back({m.w,m.h});
    }
    // Refresh rates share one entry; deterministic order by pixel area, then width.
    std::sort(list.modes.begin(),list.modes.end(),[](const Mode& a,const Mode& b) {
        const auto aa=std::int64_t(a.w)*a.h, bb=std::int64_t(b.w)*b.h;
        return aa!=bb ? aa<bb : a.w<b.w;
    });
    return list;
}

void print_modes(std::ostream& out,const Settings& settings) {
    const int count=SDL_GetNumVideoDisplays();
    for(int monitor=0;monitor<count;++monitor) {
        const auto list=modes_for(monitor);
        out<<"Monitor "<<monitor<<(list.name.empty()?"":" ("+list.name+")")<<'\n';
        const bool selected=settings.monitor==monitor;
        out<<"  "<<(selected && settings.resolution==ResolutionMode::desktop?"*":" ")
           <<" desktop      Desktop ("<<list.desktop.w<<"x"<<list.desktop.h<<")\n";
        for(const auto& m:list.modes) {
            const bool chosen=selected && settings.resolution==ResolutionMode::fixed && settings.width==m.w && settings.height==m.h;
            std::ostringstream size;size<<m.w<<"x"<<m.h;
            out<<"  "<<(chosen?"*":" ")<<' '<<size.str()<<std::string(size.str().size()<12?12-size.str().size():1,' ')
               <<"fullscreen or windowed\n";
        }
        if(selected && settings.resolution==ResolutionMode::fixed && !list.offers(settings.width,settings.height))
            out<<"  * "<<settings.width<<"x"<<settings.height<<"  windowed only: this monitor does not offer it fullscreen\n";
    }
    if(count<=0)out<<"No displays are available: "<<SDL_GetError()<<'\n';
}

std::string WindowState::text() const {
    std::ostringstream out;
    out<<"monitor "<<monitor<<", "<<(fullscreen?(exclusive?"exclusive fullscreen":"desktop fullscreen"):"windowed")
       <<", window "<<window_w<<"x"<<window_h<<", drawable "<<drawable_w<<"x"<<drawable_h
       <<", display mode "<<mode_w<<"x"<<mode_h;
    if(refresh)out<<"@"<<refresh;
    return out.str();
}

Window::Window(const char* title,const Settings& requested) : settings_(requested) {
    settings_.monitor=checked_monitor(settings_.monitor,&notes_);
    const auto list=modes_for(settings_.monitor);
    if(settings_.resolution==ResolutionMode::fixed && settings_.fullscreen && !list.offers(settings_.width,settings_.height)) {
        notes_.push_back("Fullscreen "+std::to_string(settings_.width)+"x"+std::to_string(settings_.height)+
                         " is not offered by monitor "+std::to_string(settings_.monitor)+"; using Desktop");
        settings_.resolution=ResolutionMode::desktop;
    }
    SDL_Rect usable{0,0,list.desktop.w,list.desktop.h};
    SDL_GetDisplayUsableBounds(settings_.monitor,&usable);
    if(settings_.resolution==ResolutionMode::fixed) {windowed_w_=settings_.width;windowed_h_=settings_.height;}
    else {windowed_w_=std::max(usable.w,min_width);windowed_h_=std::max(usable.h,min_height);}
    const int centred=int(SDL_WINDOWPOS_CENTERED_DISPLAY(settings_.monitor));
    Uint32 flags=SDL_WINDOW_OPENGL|SDL_WINDOW_ALLOW_HIGHDPI;
#ifdef _WIN32
    // Private startup probes can render to an owned hidden window.
    if(const char* hidden=SDL_getenv("WOJ_WINDOW_HIDDEN");hidden && std::string_view(hidden)=="1")
        flags|=SDL_WINDOW_HIDDEN;
#endif
    int w=windowed_w_, h=windowed_h_;
    if(!settings_.fullscreen) {
        flags|=SDL_WINDOW_RESIZABLE;
        if(settings_.resolution==ResolutionMode::desktop)flags|=SDL_WINDOW_MAXIMIZED;
    } else if(settings_.resolution==ResolutionMode::desktop) {
        flags|=SDL_WINDOW_FULLSCREEN_DESKTOP;
        w=std::max(list.desktop.w,1);h=std::max(list.desktop.h,1);
    }
    window_.reset(SDL_CreateWindow(title,centred,centred,w,h,flags));
    if(!window_) {
        // Older contexts may offer 24-bit depth without packed stencil. Keep
        // the game launchable; the shadow pass diagnoses missing stencil.
        int stencil=0;SDL_GL_GetAttribute(SDL_GL_STENCIL_SIZE,&stencil);
        if(stencil) {
            notes_.push_back(std::string("Stencil window unavailable: ")+SDL_GetError()+"; retrying without stencil");
            SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,0);
            window_.reset(SDL_CreateWindow(title,centred,centred,w,h,flags));
        }
    }
    if(!window_)throw std::runtime_error(SDL_GetError());
    if(char* base=SDL_GetBasePath()) {
        const auto path=std::filesystem::u8path(base)/"../assets/icons/gpolice-woj.bmp";
        SDL_free(base);
        if(SDL_Surface* icon=SDL_LoadBMP(path.u8string().c_str())) {
            SDL_SetWindowIcon(window_.get(),icon);
            SDL_FreeSurface(icon);
        } else notes_.push_back("Application icon unavailable; using the desktop default");
    }
    fullscreen_=settings_.fullscreen && settings_.resolution==ResolutionMode::desktop;
    // enter_fullscreen() records any fallback to Desktop or to a window.
    if(settings_.fullscreen && settings_.resolution==ResolutionMode::fixed)enter_fullscreen();
    if(settings_.fullscreen && !(SDL_GetWindowFlags(window_.get())&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_FULLSCREEN_DESKTOP))) {
        notes_.push_back("Fullscreen could not be entered; continuing in a window");
        fullscreen_=false;
    }
}

bool Window::enter_fullscreen() {
    SDL_Window* w=window_.get();
    const int monitor=SDL_GetWindowDisplayIndex(w)>=0?SDL_GetWindowDisplayIndex(w):settings_.monitor;
    if(settings_.resolution==ResolutionMode::fixed) {
        SDL_DisplayMode want{},got{};
        want.w=settings_.width;want.h=settings_.height;
        SDL_ClearError();
        if(SDL_GetClosestDisplayMode(monitor,&want,&got) && got.w==want.w && got.h==want.h &&
           !SDL_SetWindowDisplayMode(w,&got) && !SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN)) {
            // Check the monitor's actual mode, not only the window's requested mode.
            SDL_DisplayMode current{};
            if(!SDL_GetCurrentDisplayMode(monitor,&current) && current.w==want.w && current.h==want.h) {fullscreen_=true;return true;}
        }
        notes_.push_back("The display did not switch to "+std::to_string(want.w)+"x"+std::to_string(want.h)+
                         (SDL_GetError()[0]?std::string(" (")+SDL_GetError()+")":std::string())+"; using Desktop");
        SDL_SetWindowFullscreen(w,0);
        settings_.resolution=ResolutionMode::desktop;
    }
    if(!SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN_DESKTOP)) {fullscreen_=true;return true;}
    notes_.push_back(std::string("Desktop fullscreen failed: ")+SDL_GetError());
    fullscreen_=false;
    return false;
}

void Window::enter_windowed() {
    SDL_Window* w=window_.get();
    SDL_SetWindowFullscreen(w,0);
    SDL_SetWindowResizable(w,SDL_TRUE);
    SDL_SetWindowSize(w,windowed_w_,windowed_h_);
    const int monitor=SDL_GetWindowDisplayIndex(w)>=0?SDL_GetWindowDisplayIndex(w):settings_.monitor;
    SDL_SetWindowPosition(w,int(SDL_WINDOWPOS_CENTERED_DISPLAY(monitor)),int(SDL_WINDOWPOS_CENTERED_DISPLAY(monitor)));
    fullscreen_=false;
}

void Window::preview_resolution(const Settings& s) {
    const auto old=state();
    SDL_Window* w=get();
    int x,y;SDL_GetWindowPosition(w,&x,&y);
    preview_=Preview{settings_,old,x,y,windowed_w_,windowed_h_,bool(SDL_GetWindowFlags(w)&SDL_WINDOW_MAXIMIZED)};
    settings_.fullscreen=s.fullscreen;settings_.resolution=s.resolution;settings_.width=s.width;settings_.height=s.height;
    const auto desktop=modes_for(old.monitor).desktop;
    const bool fixed=s.resolution==ResolutionMode::fixed;
    windowed_w_=fixed?s.width:desktop.w;windowed_h_=fixed?s.height:desktop.h;
    if(s.fullscreen) {
        SDL_SetWindowFullscreen(w,0);
        enter_fullscreen();
    } else {
        SDL_RestoreWindow(w);enter_windowed();
        if(!fixed)SDL_MaximizeWindow(w);
    }
    const auto actual=state();
    if(actual.fullscreen!=s.fullscreen || (fixed && (actual.window_w!=s.width || actual.window_h!=s.height ||
       (s.fullscreen && !actual.exclusive)))) {
        finish_preview(false);
        throw std::runtime_error("The display could not use that resolution.");
    }
}
void Window::finish_preview(bool keep) {
    if(!preview_)return;
    const auto previous=*preview_;preview_.reset();
    if(keep)return;
    settings_=previous.settings;
    windowed_w_=previous.windowed_w;windowed_h_=previous.windowed_h;
    SDL_Window* w=get();
    SDL_SetWindowFullscreen(w,0);SDL_RestoreWindow(w);
    SDL_SetWindowPosition(w,previous.x,previous.y);
    fullscreen_=false;
    if(previous.state.fullscreen)enter_fullscreen();
    else {
        SDL_SetWindowSize(w,previous.state.window_w,previous.state.window_h);
        if(previous.maximized)SDL_MaximizeWindow(w);
    }
}
void Window::toggle_fullscreen() {
    if(preview_)return;
    const auto before=notes_.size();
    if(fullscreen_)enter_windowed();
    else enter_fullscreen();
    for(auto i=before;i<notes_.size();++i)std::cerr<<"[display] "<<notes_[i]<<'\n';
    std::cerr<<"[display] F11: "<<state().text()<<" (this session only)\n";
}

bool Window::handle(const SDL_Event& e) {
    if(e.type==SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym==SDLK_F11) {toggle_fullscreen();return true;}
    if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED &&
       e.window.windowID==SDL_GetWindowID(window_.get())) {
        std::cerr<<"[display] resized: "<<state().text()<<'\n';
    }
    return false;
}

WindowState Window::state() const {
    WindowState s;
    SDL_Window* w=window_.get();
    const Uint32 flags=SDL_GetWindowFlags(w);
    s.monitor=std::max(SDL_GetWindowDisplayIndex(w),0);
    s.fullscreen=(flags&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_FULLSCREEN_DESKTOP))!=0;
    s.desktop=(flags&SDL_WINDOW_FULLSCREEN_DESKTOP)==SDL_WINDOW_FULLSCREEN_DESKTOP;
    s.exclusive=s.fullscreen && !s.desktop;
    SDL_GetWindowSize(w,&s.window_w,&s.window_h);
    SDL_GL_GetDrawableSize(w,&s.drawable_w,&s.drawable_h);
    SDL_DisplayMode mode{};
    if(!SDL_GetCurrentDisplayMode(s.monitor,&mode)) {s.mode_w=mode.w;s.mode_h=mode.h;s.refresh=mode.refresh_rate;}
    return s;
}

} // namespace woj::display
