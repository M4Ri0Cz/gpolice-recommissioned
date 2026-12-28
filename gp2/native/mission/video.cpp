#include "video.hpp"
#include "subtitle_clock.hpp"
#include "crash_log.hpp"
#include "crt/monitor.hpp"
#include "video_audio.hpp"
#include "display.hpp"
#include "display_layout.hpp"
#include "graphics.hpp"
#include "controls.hpp"
#include <SDL.h>
#include <cerrno>
#include "windows_platform.hpp"
#ifndef _WIN32
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif
#include <SDL_opengl.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
namespace {
struct SDLGuard { SDLGuard(){if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER))throw std::runtime_error(SDL_GetError());} ~SDLGuard(){SDL_Quit();} };
struct AudioGuard { SDL_AudioDeviceID id=0; ~AudioGuard(){if(id)SDL_CloseAudioDevice(id);} };
struct TextureGuard { GLuint id=0; ~TextureGuard(){if(id)glDeleteTextures(1,&id);} };
class Video {
    Monitor& monitor_;
    int last_w_=0,last_h_=0;
    std::ifstream video_,audio_;
    int width_=0,height_=0,fps_=0,rate_=0;
    int texture_width_=0,texture_height_=0;
    std::uint64_t frames_=0,audio_frames_=0,elapsed_=0;
    unsigned previous_=0;
    bool paused_=false,finished_=false,skipped_=false;
    std::vector<unsigned char> pixels_;
    std::vector<std::int16_t> samples_;
    AudioGuard device_;
    SubtitleClock subtitles_;
    TextureGuard texture_;
    std::uint64_t drawn_=~std::uint64_t(0);
public:
    Video(const std::filesystem::path& directory,Monitor& monitor,const woj::display::Settings& settings)
        : monitor_(monitor),video_(directory/"video.rgb",std::ios::binary),audio_(directory/"audio.pcm",std::ios::binary) {
        widescreen=settings.aspect==woj::display::AspectRatio::automatic;
        screen_x=settings.screen_x;screen_y=settings.screen_y;
        std::ifstream metadata(directory/"video.txt");
        if(!(metadata>>width_>>height_>>fps_>>frames_>>rate_>>audio_frames_) ||
           !((width_==320 && (height_==192 || height_==208)) || (width_==240 && height_==240)) || fps_!=25 || rate_!=37800 || !frames_ || frames_>100000 ||
           std::filesystem::file_size(directory/"video.rgb")!=frames_*width_*height_*3 ||
           std::filesystem::file_size(directory/"audio.pcm")!=audio_frames_*4 || !video_ || !audio_)
            throw std::runtime_error("Invalid native movie cache");
        if(s1_enabled() && width_==320 && height_==192 && audio_frames_==frames_*rate_/fps_) {
            // Bind only the importer's released PAL cut. A file name or
            // decoded (untrimmed) picture count alone is not its identity.
            std::ifstream source(directory/"source.json");
            const bool intro=frames_==5641;
            const char* key=intro?"INTA":"OUTA";
            const char* digest=intro?"40726d3aae255f29d0bc77c55b4a5466bc91b8efccbf7f2f79edde966da9a4d0":
                                     "613b66ba82ef84734b07cc5f905d12cb39ce5edcc66927d07c777a0eb61ec7f3";
            bool file=false,original=false;
            for(std::string line;std::getline(source,line);) {
                if(line==std::string("  \"file\": \"")+key+".STR\",")file=true;
                if(line==std::string("  \"raw_sha256\": \"")+digest+"\",")original=true;
            }
            if((intro || frames_==7039) && file && original)subtitles_.replace(key);
        }
        pixels_.resize(width_*height_*3);samples_.resize(rate_/50*2);
        SDL_AudioSpec wanted{};wanted.freq=rate_;wanted.format=AUDIO_S16SYS;wanted.channels=2;wanted.samples=1024;
        device_.id=SDL_OpenAudioDevice(nullptr,0,&wanted,nullptr,0);
        if(!device_.id)throw std::runtime_error(SDL_GetError());
        glGenTextures(1,&texture_.id);glBindTexture(GL_TEXTURE_2D,texture_.id);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        const auto caps=query_caps();
        const bool npot=caps.major>=2 || SDL_GL_ExtensionSupported("GL_ARB_texture_non_power_of_two");
        texture_width_=npot?width_:512;texture_height_=npot?height_:256;
        // Allocate once. Older drivers need power-of-two storage; only the
        // decoded rectangle and its linear-filter border change each frame.
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB8,texture_width_,texture_height_,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
        SDL_PauseAudioDevice(device_.id,0);
    }
    ~Video() {if(s1_enabled())subtitles_.replace();}
    bool skipped() const{return skipped_;}
    bool finished() const{return finished_ && SDL_GetQueuedAudioSize(device_.id)==0;}
    void field(unsigned pad) {
        if(!paused_ && !finished_ && elapsed_%25==0)crash_activity("movie field="+std::to_string(elapsed_)+" frame="+std::to_string(elapsed_*fps_/50)+" total_frames="+std::to_string(frames_));
        const auto pressed=pad&~previous_;previous_=pad;
        if(pressed&1) {
            skipped_=true;finished_=true;SDL_ClearQueuedAudio(device_.id);
            if(s1_enabled())subtitles_.replace();
            return;
        }
        if(pressed&8) {paused_=!paused_;SDL_PauseAudioDevice(device_.id,paused_);}
        if(paused_ || finished_)return;
        const auto start=elapsed_*(rate_/50);
        const auto count=std::min<std::uint64_t>(samples_.size()/2,start<audio_frames_?audio_frames_-start:0);
        if(count) {
            if(!audio_.read(reinterpret_cast<char*>(samples_.data()),count*4))throw std::runtime_error("Truncated movie audio");
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
            for(std::size_t i=0;i<count*2;++i)samples_[i]=SDL_Swap16(samples_[i]);
#endif
            const int level=pal_movie_volume(elapsed_*fps_/50,frames_);
            for(std::size_t i=0;i<count*2;++i)samples_[i]=pal_movie_sample(samples_[i],level);
            const bool accepted=SDL_GetQueuedAudioSize(device_.id)<unsigned(rate_);
            if(accepted && SDL_QueueAudio(device_.id,samples_.data(),count*4))
                throw std::runtime_error(SDL_GetError());
            if(subtitles_.active()) {
                const unsigned frames=accepted?unsigned(count):0;
                subtitles_.submit(frames,frames,1000.*start/rate_,1000./rate_,start+count==audio_frames_);
            }
        }
        ++elapsed_;
        finished_=elapsed_*fps_>=frames_*50 && elapsed_*rate_>=audio_frames_*50;
    }
    // AspectRatio=4:3 keeps the source99 frame. Auto fits the whole 320x192
    // picture at its original display aspect, as large as the drawable allows.
    bool widescreen=false;int screen_x=0,screen_y=0;
    void draw(SDL_Window* window) {
        int w,h;SDL_GL_GetDrawableSize(window,&w,&h);if(!w || !h)return;
        monitor_.begin(GP_CRT_MOVIE,w,h);
        const auto frame=std::min(frames_-1,elapsed_*fps_/50);
        if(monitor_.active() && frame==drawn_ && w==last_w_ && h==last_h_) {
            monitor_.compose(false);
            subtitles_.present(device_.id,window);
            return;
        }
        last_w_=w;last_h_=h;
        glViewport(0,0,w,h);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
        auto picture=!monitor_.active() && widescreen && width_==320 && height_==192?video_frame(w,h):fit_4_3(w,h);
        picture.x+=int(std::lround(double(screen_x)*picture.w/512));
        picture.y-=int(std::lround(double(screen_y)*picture.h/256));
        glViewport(picture.x,picture.y,picture.w,picture.h);
        glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,320,252,0,-1,1);
        glMatrixMode(GL_MODELVIEW);glLoadIdentity();
        glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glEnable(GL_TEXTURE_2D);glColor3f(1,1,1);
        glBindTexture(GL_TEXTURE_2D,texture_.id);
        if(drawn_!=frame) {
            video_.seekg(frame*pixels_.size());
            if(!video_.read(reinterpret_cast<char*>(pixels_.data()),pixels_.size()))throw std::runtime_error("Truncated movie picture");
            glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            glTexSubImage2D(GL_TEXTURE_2D,0,0,0,width_,height_,GL_RGB,GL_UNSIGNED_BYTE,pixels_.data());
            if(texture_width_!=width_) {
                std::vector<unsigned char> edge(std::size_t(height_)*3);
                for(int y=0;y<height_;++y)std::copy_n(pixels_.data()+(y*width_+width_-1)*3,3,edge.data()+y*3);
                glTexSubImage2D(GL_TEXTURE_2D,0,width_,0,1,height_,GL_RGB,GL_UNSIGNED_BYTE,edge.data());
                glTexSubImage2D(GL_TEXTURE_2D,0,0,height_,width_,1,GL_RGB,GL_UNSIGNED_BYTE,pixels_.data()+(height_-1)*width_*3);
                glTexSubImage2D(GL_TEXTURE_2D,0,width_,height_,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixels_.data()+pixels_.size()-3);
            }
            drawn_=frame;
        }
        glBegin(GL_QUADS);
        // Original PAL movie rectangle observed in the320x252 output.
        const float u=float(width_)/texture_width_,v=float(height_)/texture_height_;
        // GP1 fills its 4:3 CRT with the complete decoded rectangle.
        const float dw=monitor_.active()?320:width_,dh=monitor_.active()?252:height_;
        const float left=monitor_.active()?0:width_==320?3.f:(320-width_)*.5f;
        const float top=monitor_.active()?0:(252-height_)*.5f+1;
        glTexCoord2f(0,0);glVertex2f(left,top);glTexCoord2f(u,0);glVertex2f(left+dw,top);
        glTexCoord2f(u,v);glVertex2f(left+dw,top+dh);glTexCoord2f(0,v);glVertex2f(left,top+dh);glEnd();
        monitor_.compose();
        subtitles_.present(device_.id,window);
    }
    void capture(SDL_Window* window,const std::filesystem::path& path) {
        draw(window);int w,h;SDL_GL_GetDrawableSize(window,&w,&h);
        std::vector<unsigned char> pixels(std::size_t(w)*h*3);glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        std::ofstream out(path,std::ios::binary);out.exceptions(std::ios::badbit|std::ios::failbit);
        out<<"P6\n"<<w<<' '<<h<<"\n255\n";
        for(int y=h-1;y>=0;--y)out.write(reinterpret_cast<const char*>(pixels.data()+std::size_t(y)*w*3),w*3);
    }
    void report()const{std::cout<<"Movie field "<<elapsed_<<" frame "<<std::min(frames_-1,elapsed_*fps_/50)<<" of "<<frames_<<" paused "<<paused_<<" finished "<<finished_<<'\n';}
};
bool pump(woj::display::Window& window,woj::controls::Controls* controls=nullptr){
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
        if(e.type==SDL_QUIT || (!controls && e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE))return false;
        if(controls)controls->handle(e);
        window.handle(e);
    }
    return true;
}
int play_live(Video& movie,woj::display::Window& window,Monitor& monitor,woj::controls::Controls& controls) {
    using Clock=std::chrono::steady_clock;auto next=Clock::now();constexpr auto step=std::chrono::milliseconds(20);
    SDL_DisplayMode display{};
    SDL_GetCurrentDisplayMode(SDL_GetWindowDisplayIndex(window.get()),&display);
    const auto refresh=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(
        1.0/(display.refresh_rate>=24 && display.refresh_rate<=1000?display.refresh_rate:60)));
    auto next_camera=next;
    bool first=true;
    while(pump(window,&controls) && !movie.finished()) {
        const auto now=Clock::now();if(now<next) {
            if(monitor.animating() && now>=next_camera) {
                movie.draw(window.get());
                SDL_GL_SwapWindow(window.get());
                next_camera=now+refresh;
            }
            SDL_Delay(1);
            continue;
        }
        if(next+step*6<now)next=now;
        const bool focused=(SDL_GetWindowFlags(window.get())&SDL_WINDOW_INPUT_FOCUS)!=0;
        do{
            const auto in=controls.field(woj::controls::Context::movie,focused);
            movie.field(in.player.confirm || in.player.pause || in.player.back || in.click ? 1u : 0u);
            next+=step;
        }while(next<=now);
        movie.draw(window.get());SDL_GL_SwapWindow(window.get());
        if(first) {
            std::cerr<<"[movie] first frame presented\n";
            first=false;
        }
        next_camera=now+refresh;
    }
    movie.report();return movie.skipped()?2:movie.finished()?0:3;
}
}
std::filesystem::path prepare_menu_video(const std::filesystem::path& launcher,int number) {
    // Ask the same importer as --movie to validate/materialize this one cache.
    // The last menu image stays on the window during a cold disc import.
#ifdef _WIN32
    std::string result;
    const auto code=platform::python({launcher.u8string(),"--prepare-movie",std::to_string(number)},
        [&](std::string_view bytes){result.append(bytes);},platform::pump_helper);
    if(code || result.empty() || result.back()!='\n')throw std::runtime_error("Could not prepare PAL movie "+std::to_string(number));
    result.pop_back();if(!result.empty() && result.back()=='\r')result.pop_back();
    if(result.find_first_of("\r\n")!=std::string::npos)throw std::runtime_error("Invalid movie preparation reply");
    auto path=std::filesystem::u8path(result);
    if(!path.is_absolute())throw std::runtime_error("Movie importer did not return an absolute path");
    return path;
#else
    int channel[2];
    if(pipe2(channel,O_CLOEXEC))throw std::runtime_error("Cannot open movie importer pipe");
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions,channel[1],STDOUT_FILENO);
    std::array<std::string,4> words={"python3",launcher.string(),"--prepare-movie",std::to_string(number)};
    char* argv[]={words[0].data(),words[1].data(),words[2].data(),words[3].data(),nullptr};
    pid_t pid;
    int error=posix_spawnp(&pid,"python3",&actions,nullptr,argv,environ);
    posix_spawn_file_actions_destroy(&actions);
    close(channel[1]);
    std::string path;
    char buf[512];
    ssize_t count;
    while((count=read(channel[0],buf,sizeof buf))!=0) {
        if(count>0)path.append(buf,size_t(count));
        else if(errno!=EINTR)break;
    }
    close(channel[0]);
    int status=0;
    if(!error) {
        pid_t done;
        do {done=waitpid(pid,&status,0);}while(done<0 && errno==EINTR);
        if(done<0 || !WIFEXITED(status) || WEXITSTATUS(status))error=1;
    }
    if(error || path.empty() || path.back()!='\n')throw std::runtime_error("Could not prepare PAL movie "+std::to_string(number));
    path.pop_back();
    return path;
#endif
}

int play_menu_video(const std::filesystem::path& directory,woj::display::Window& window,Monitor& monitor,
                    woj::controls::Controls& controls,const woj::display::Settings& settings) {
    Video movie(directory,monitor,settings);
    return play_live(movie,window,monitor,controls);
}
int run_video(const std::filesystem::path& directory,const std::filesystem::path& replay,const std::filesystem::path& captures,
              const woj::display::Settings& settings,const woj::controls::Settings& control_settings,MonitorCamera& camera) {
    SDLGuard sdl;
    woj::mission::select_opengl_version(settings.opengl_version);
    woj::mission::request_opengl_context();
    woj::mission::request_colour_depth();
    woj::display::Window window("Weapons of Justice — Movie",settings);
    for(const auto& note:window.notes())std::cerr<<"[display] "<<note<<'\n';
    std::unique_ptr<void,decltype(&SDL_GL_DeleteContext)> context(woj::mission::create_opengl_context(window.get()),SDL_GL_DeleteContext);
    woj::mission::set_vsync(settings.vsync);
    woj::mission::prepare_colour_output();
    std::cerr<<"[display] opened: "<<window.state().text()<<'\n';
    Monitor monitor(camera,settings.crt);
    Video movie(directory,monitor,settings);
    if(!replay.empty()) {
        std::ifstream in(replay);if(!in)throw std::runtime_error("Cannot read movie input sequence");
        for(std::string line;std::getline(in,line);) {
            line=line.substr(0,line.find('#'));std::istringstream row(line);std::string command,extra;if(!(row>>command))continue;
            if(command=="run") {
                unsigned count,pad;if(!(row>>count>>std::hex>>pad)||row>>extra||!count||count>1000000||pad>16383)throw std::runtime_error("Invalid movie input");
                for(unsigned i=0;i<count;++i){if(!(i%50)&&!pump(window))return 0;movie.field(pad);}
            } else if(command=="snap") {
                std::string name;if(!(row>>name)||row>>extra||captures.empty()||name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")!=std::string::npos)throw std::runtime_error("Invalid movie capture");
                movie.capture(window.get(),captures/(name+".ppm"));std::cout<<name<<' ';movie.report();
            } else throw std::runtime_error("Unknown movie input command");
        }
        movie.report();return 0;
    }
    // The first game's movie controls: Esc, Start, Enter, A or a click skips
    // (docs/CONTROLS.md). Inputs held when the movie starts must be released first.
    woj::controls::Controls controls(control_settings,window.get());
    for(const auto& note:controls.take_notes())std::cerr<<"[controls] "<<note<<'\n';
    return play_live(movie,window,monitor,controls);
}
}
