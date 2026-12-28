#include "audio.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace woj::mission {
void MissionAudio::Clip::load_sound(const std::filesystem::path& path) {
    if (!file.open(path) || file.size()<12)
        throw std::runtime_error("Cannot map sound " + path.u8string());
    const auto* header=file.data();
    rate=gp_readonly_le32(header);
    channels=gp_readonly_le16(header+4);
    frames=gp_readonly_le32(header+8);
    const auto invalid=[&] { return std::runtime_error("Invalid sound " + path.u8string()); };
    if (rate<8000 || rate>96000 || (channels!=1 && channels!=2) ||
        gp_readonly_le16(header+6)!=16 || !frames || frames>32000000) throw invalid();
    const uint64_t first_pass=12ULL+uint64_t(frames)*channels*2;
    if (file.size()==first_pass) return;
    if (rate!=88200 || channels!=1 || file.size()<first_pass+12) throw invalid();
    const auto* footer=file.data()+file.size()-12;
    if (std::memcmp(footer,"SFX3",4)!=0) throw invalid();
    source_rate=gp_readonly_le32(footer+4);
    if (source_rate!=11025 && source_rate!=22050) throw invalid();
    const unsigned scale=rate/source_rate;
    const uint32_t repeat=gp_readonly_le32(footer+8);
    if (frames%scale) throw invalid();
    if (repeat!=UINT32_MAX) {
        if (repeat>=frames/scale) throw invalid();
        sustain_frames=frames-repeat*scale;
    }
    if (file.size()!=first_pass+2ULL*sustain_frames+12) throw invalid();
}

MissionAudio::MissionAudio() {open_device();}
namespace {
std::filesystem::path edition(const std::filesystem::path& path,bool remastered) {
    return remastered ? path : path.parent_path()/"original"/path.filename();
}
}
void MissionAudio::load_clip(const std::string& key,const std::filesystem::path& path) {
    Clip clip;
    clip.load_sound(edition(path,remastered_));
    clips_.insert_or_assign(key,std::move(clip));
    clip_paths_[key]=path;
}
void MissionAudio::select_remaster(bool enabled) {
    if(enabled==remastered_)return;
    std::map<std::string,Clip> next;
    for(const auto& [key,path]:clip_paths_)next[key].load_sound(edition(path,enabled));
    voices_={};
    radio_={};
    if(s1_enabled())subtitles_.replace();
    clips_.swap(next);
    remastered_=enabled;
}
void MissionAudio::briefing_voice(const std::filesystem::path& path) {
    menu_stop();
    if(path.empty())return;
    load_clip("briefing",path);
    play("briefing",.94,true);
}

MissionAudio::MissionAudio(const std::filesystem::path& directory,bool remastered) : music_(directory),remastered_(remastered) {
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (entry.path().extension() != ".pcm") continue;
        load_clip(entry.path().stem().u8string(),entry.path());
    }
    if (!clips_.count("engine")) throw std::runtime_error("Missing player engine sample");
    open_device();
}

void MissionAudio::release_device() {
    silence();
    SDL_CloseAudioDevice(device_);
    device_=0;
}
void MissionAudio::open_device() {
    SDL_AudioSpec spec{};
    spec.freq = 44100;
    spec.format = AUDIO_S16SYS;
    spec.channels = 2;
    spec.samples = 1024;
    device_ = SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
    if (!device_) throw std::runtime_error(SDL_GetError());
    SDL_PauseAudioDevice(device_,paused_?1:0);
}

MissionAudio::~MissionAudio() {
    if(s1_enabled())subtitles_.replace();
    if(device_)SDL_CloseAudioDevice(device_);
}

void MissionAudio::subtitle_story(int story) {
    subtitle_keys_.clear();
    if(story>0) {
        subtitle_keys_["briefing"]="brief-"+std::to_string(story);
        subtitle_keys_["debrief"]="debrief-"+std::to_string(story);
    }
}
void MissionAudio::subtitle_message(int index,int bank,int channel) {
    if(bank>=0 && channel>=0)
        subtitle_keys_["radio-"+std::to_string(index)]=std::to_string(bank)+"-"+std::to_string(channel);
}

double MissionAudio::play(const std::string& key, double gain, bool radio, double pitch) {
    return play_stereo(key,gain,gain,radio,pitch);
}

double MissionAudio::play_stereo(const std::string& key,double left,double right,bool radio,double pitch) {
    const auto it = clips_.find(key);
    if (it == clips_.end()) return 0;
    Voice* voice=radio ? &radio_ : free_voice();
    if (!voice) return 0;
    *voice={&it->second,0,left,right,pitch};
    if(radio && s1_enabled()) {
        const auto match=subtitle_keys_.find(key);
        subtitles_.replace(match==subtitle_keys_.end()?std::string{}:match->second);
    }
    return double(it->second.frames) / it->second.rate;
}

MissionAudio::Voice* MissionAudio::free_voice() {
    auto it=std::find_if(voices_.begin(),voices_.end(),[](const Voice& v){return !v.clip;});
    return it==voices_.end() ? nullptr : &*it;
}

void MissionAudio::stop_loop(int owner) {
    for (auto& voice:voices_) if (voice.clip && voice.owner==owner) voice={};
}

void MissionAudio::update_loop(int owner,const std::string& key,double left,double right,double pitch,int repeat) {
    const auto clip=clips_.find(key);
    if (clip==clips_.end()) {stop_loop(owner);return;}
    const auto it=std::find_if(voices_.begin(),voices_.end(),[&](const Voice& v){return v.clip && v.owner==owner;});
    Voice* voice=it==voices_.end() ? free_voice() : &*it;
    if (!voice) return;
    if (voice->clip!=&clip->second) *voice={&clip->second};
    voice->owner=owner;
    const Clip& sound=clip->second;
    if (sound.sustain_frames)
        voice->loop_start=static_cast<int>(sound.frames);
    else
        voice->loop_start=sound.source_rate ? repeat*int(sound.rate/sound.source_rate) : repeat;
    voice->left_gain=left;
    voice->right_gain=right;
    voice->pitch=pitch;
    voice->refreshed=true;
}

void MissionAudio::scene_loop(int actor,int resource,double left,double right,double pitch) {
    // The helicopter's repeat flag is on VAG block six. All other scene engines repeat at block one.
    update_loop(actor,"scene-"+std::to_string(resource),left,right,pitch,resource==1238 ? 168 : 28);
}

void MissionAudio::silence() {
    SDL_ClearQueuedAudio(device_);
    if(s1_enabled())subtitles_.replace();
    voices_={};
    radio_={};
}

void MissionAudio::restart() {
    silence();
    pause(false);
    music_.reset();
}

void MissionAudio::pause(bool paused) {
    if (paused_ == paused) return;
    SDL_PauseAudioDevice(device_,paused ? 1 : 0);
    paused_=paused;
}

bool MissionAudio::player_engine_running() const {
    return std::any_of(voices_.begin(),voices_.end(),[](const Voice& v){return v.clip && v.owner==-2;});
}

void MissionAudio::player_engine(double left,double right,double pitch) {
    update_loop(-2,"engine",left,right,pitch,28);
}

void MissionAudio::cannon_loop(int resource,double left,double right,double pitch) {
    update_loop(-3,"weapon-"+std::to_string(resource),left,right,pitch,28);
}

void MissionAudio::raptor_servo(double left,double right,double pitch,bool restart) {
    if(restart)stop_loop(-4);
    update_loop(-4,"weapon-1244",left,right,pitch,28);
}

void MissionAudio::field(int mood,bool scripted) {
    if (paused_) return;
    constexpr unsigned field_frames = 44100 / 50;
    std::array<double,field_frames*2> mix{};
    // A scripted soundtrack occupies the same XA channel as a radio
    // voice. Observe sample advance even when the music slider is at zero.
    const bool movie=scripted && mood>=19 && mood<=26 && !menu_mode_ && !radio_.clip && s1_enabled();
    MissionMusic::CutSpan cut;
    if (!menu_mode_ && mood>=0) music_.mix(mix.data(),field_frames,mood,radio_.clip!=nullptr,movie?&cut:nullptr);
    for(auto& value:mix)value*=music_gain_;
    auto mix_voice=[&](Voice& v,double gain) {
        if (!v.clip) return;
        const auto& clip=*v.clip;
        const auto frames=clip.frames+(v.loop_start>=0 ? clip.sustain_frames : 0);
        const double step=v.pitch*clip.rate/44100.;
        for (unsigned i=0;i<field_frames;++i) {
            const auto frame=static_cast<unsigned>(v.position);
            if (clip.source_rate) {
                const bool wraps=v.loop_start>=0 && unsigned(v.loop_start)<frames;
                const auto next=frame+1<frames ? frame+1 : (wraps ? unsigned(v.loop_start) : frame);
                const double a=clip.sample(frame);
                const double sample=a+(clip.sample(next)-a)*(v.position-frame);
                mix[2*i]+=sample*v.left_gain*gain;
                mix[2*i+1]+=sample*v.right_gain*gain;
            } else {
                const auto p=size_t(frame)*clip.channels;
                mix[2*i]+=clip.sample(p)*v.left_gain*gain;
                mix[2*i+1]+=clip.sample(p+clip.channels-1)*v.right_gain*gain;
            }
            v.position+=step;
            if (v.position<frames) continue;
            if (v.loop_start<0 || size_t(v.loop_start)>=frames) {v={};break;}
            v.position=v.loop_start+std::fmod(v.position-frames,frames-v.loop_start);
        }
    };
    for (auto& voice:voices_) {
        if (voice.owner!=-1 && !voice.refreshed) voice={};
        mix_voice(voice,sfx_gain_);
        voice.refreshed=false;
    }
    double start_ms=0,step_ms=0;
    unsigned voiced=0;
    const bool track=subtitles_.active();
    if(track && radio_.clip) {
        const auto& c=*radio_.clip;
        start_ms=1000*radio_.position/c.rate;
        step_ms=1000*radio_.pitch/44100.;
        voiced=std::min<double>(field_frames,std::ceil((c.frames-radio_.position)*44100/(c.rate*radio_.pitch)));
    }
    mix_voice(radio_,speech_gain_);
    if(menu_mode_)mix_voice(menu_voice_,music_gain_);
    if(sound_mode_==0)for(unsigned i=0;i<field_frames;++i)mix[2*i]=mix[2*i+1]=(mix[2*i]+mix[2*i+1])*.5;
    std::array<std::int16_t,field_frames*2> pcm{};
    for (unsigned i=0; i<pcm.size(); ++i)
        pcm[i] = static_cast<std::int16_t>(std::clamp(mix[i],-32768.0,32767.0));
    for (unsigned i=0; i<field_frames; ++i) audible_frames += (pcm[2*i] || pcm[2*i+1]);
    const bool accepted=SDL_GetQueuedAudioSize(device_) < 44100*4/8;
    if(accepted && SDL_QueueAudio(device_,pcm.data(),sizeof(pcm))<0)
        throw std::runtime_error(SDL_GetError());
    if(movie) {
        if(!track && accepted && cut.count)subtitles_.replace("GPCUT"+std::to_string(mood-18));
        subtitles_.submit(accepted?field_frames:0,accepted?cut.count:0,cut.start_ms,1000./44100,cut.ended,cut.offset);
    } else if(track)subtitles_.submit(accepted?field_frames:0,accepted?voiced:0,start_ms,step_ms,!radio_.clip);
}
void MissionAudio::levels(int music,int sfx,int speech,int mode) {
    music_gain_=std::clamp(music,0,8)/5.;sfx_gain_=std::clamp(sfx,0,8)/6.;speech_gain_=std::clamp(speech,0,8)/5.;sound_mode_=mode;
}
void MissionAudio::menu_track(const std::filesystem::path& path,bool loop) {
    silence();menu_voice_={};menu_clip_=Clip{};
    if(!menu_clip_.file.open(path) || menu_clip_.file.size()<12)throw std::runtime_error("Missing original menu music: "+path.u8string());
    const auto* h=menu_clip_.file.data();menu_clip_.rate=gp_readonly_le32(h);menu_clip_.channels=gp_readonly_le16(h+4);menu_clip_.frames=gp_readonly_le32(h+8);
    if(menu_clip_.rate<8000 || menu_clip_.rate>96000 || (menu_clip_.channels!=1 && menu_clip_.channels!=2) || gp_readonly_le16(h+6)!=16 || !menu_clip_.frames || menu_clip_.file.size()!=12ULL+uint64_t(menu_clip_.frames)*menu_clip_.channels*2)throw std::runtime_error("Invalid menu music");
    menu_voice_={&menu_clip_,0,5./9,5./9,1};menu_voice_.loop_start=loop?0:-1;menu_mode_=true;pause(false);
}
void MissionAudio::menu_stop() {
    silence();
    menu_voice_={};
    menu_clip_=Clip{};
    menu_mode_=true;
    pause(false);
}
void MissionAudio::leave_menu() {menu_mode_=false;menu_voice_={};menu_clip_=Clip{};silence();}
void MissionAudio::menu_sounds(const std::filesystem::path& directory) {
    for(const char* name:{"move","select","back"}) {
        load_clip(std::string("menu-")+name,directory/(std::string(name)+".pcm"));
    }
}
} // namespace woj::mission
