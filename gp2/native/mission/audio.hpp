#pragma once

#include "music.hpp"
#include "subtitle_clock.hpp"
#include "../../../shared/readonly_file.h"
#include <SDL.h>
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace woj::mission {

class MissionAudio {
    struct Clip {
        gp::ReadonlyFile file;
        unsigned frames = 0;
        int16_t sample(size_t index) const {return gp_readonly_sample(file.data()+12+index*2);}
        unsigned rate = 0, channels = 0;
        unsigned source_rate = 0, sustain_frames = 0;
        void load_sound(const std::filesystem::path& path);
    };
    struct Voice {
        const Clip* clip = nullptr;
        double position = 0, left_gain = 0, right_gain = 0, pitch = 1;
        int owner = -1, loop_start = -1;
        bool refreshed = false;
    };
    MissionMusic music_;
    std::map<std::string, Clip> clips_;
    std::array<Voice,24> voices_{};
    Voice radio_;
    SubtitleClock subtitles_;
    std::map<std::string,std::string> subtitle_keys_;
    bool remastered_=true;
    std::map<std::string,std::filesystem::path> clip_paths_;
    void load_clip(const std::string&,const std::filesystem::path&);
    Voice* free_voice();
    void update_loop(int owner,const std::string& key,double left,double right,double pitch,int repeat);
    void stop_loop(int owner);
    SDL_AudioDeviceID device_ = 0;
    bool paused_ = false;
    double music_gain_=1,sfx_gain_=1,speech_gain_=1;
    int sound_mode_=1;
    Clip menu_clip_; Voice menu_voice_;
    bool menu_mode_=false;
public:
    MissionAudio(); // Front end: UI sounds and selected briefing voice only.
    void briefing_voice(const std::filesystem::path&);
    explicit MissionAudio(const std::filesystem::path& directory,bool remastered=true);
    void select_remaster(bool);
    // Instance-local clip names only identify a recording within one import.
    void subtitle_story(int story);
    void subtitle_message(int index,int bank,int channel);
    void draw_subtitles(SDL_Window* window) {subtitles_.present(device_,window);}
    ~MissionAudio();
    MissionAudio(const MissionAudio&) = delete;
    MissionAudio& operator=(const MissionAudio&) = delete;
    double play(const std::string& key, double gain, bool radio = false,double pitch = 1.0);
    double play_stereo(const std::string& key, double left, double right, bool radio, double pitch);
    void scene_loop(int actor,int resource,double left,double right,double pitch);
    void silence();
    // Give the STR player exclusive use of the device at its original XA rate.
    void release_device();
    void open_device();
    void levels(int music,int sfx,int speech,int mode);
    void menu_track(const std::filesystem::path&,bool loop);
    void menu_stop();
    void menu_sounds(const std::filesystem::path&);
    void leave_menu();
    bool player_engine_running() const;
    void player_engine(double left,double right,double pitch);
    void cannon_loop(int resource,double left,double right,double pitch);
    void raptor_servo(double left,double right,double pitch,bool restart);
    void field(int mood,bool scripted=false);
    void restart();
    void pause(bool paused);
    std::uint64_t audible_frames = 0;
};

} // namespace woj::mission
