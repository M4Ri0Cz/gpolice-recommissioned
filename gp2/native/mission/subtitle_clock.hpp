#pragma once

#include "../../../shared/subtitle_s1.h"
#include <SDL.h>
#include <array>
#include <cstdint>
#include <string>

namespace woj::mission {

// MissionAudio and Video each own one queued, signed 16-bit stereo device.
// Keep the mapping from *accepted* output blocks back to the source cursor.
// A field discarded by the queue cap advances the mixer but contributes no
// output frames. The largest queue here is the film's 250 ms + one 20 ms field.
class SubtitleClock {
    struct Block {
        std::uint64_t first;
        unsigned count;
        double start_ms, step_ms;
    };
    std::array<Block,16> blocks_{};
    std::string key_;
    std::uint64_t written_=0;
    unsigned next_=0, size_=0;
    bool ended_=false;
public:
    void replace(const std::string& key={}) {
        key_=key;
        written_=next_=size_=0;
        ended_=false;
        s1_voice(0,nullptr,0);
    }
    bool active() const {return !key_.empty();}
    void submit(unsigned frames,unsigned voiced,double source_ms,double step_ms,bool ended,unsigned offset=0) {
        if(!active())return;
        if(voiced) {
            blocks_[next_]={written_+offset,voiced,source_ms,step_ms};
            next_=(next_+1)%blocks_.size();
            if(size_<blocks_.size())++size_;
        }
        written_+=frames;
        ended_=ended;
    }
    void present(SDL_AudioDeviceID device,SDL_Window* window) {
        if(!s2_drawing())return;
        if(s1_enabled() && active()) {
            const auto queued=SDL_GetQueuedAudioSize(device)/4;
            // A replaced voice can still have buffered sound. Until that
            // drains the new voice has no audible span. Never anticipate it.
            if(queued<=written_) {
                const auto cursor=written_-queued;
                for(unsigned i=0;i<size_;++i) {
                    const auto& b=blocks_[(next_+blocks_.size()-1-i)%blocks_.size()];
                    if(cursor<b.first)continue;
                    const auto offset=cursor-b.first;
                    // The hardware can consume a whole field before the
                    // following field is mixed. Hold its last valid sample.
                    if(offset<b.count || (!ended_ && cursor==written_ && offset==b.count)) {
                        const auto frame=offset<b.count?offset:b.count-1;
                        s1_voice(0,key_.c_str(),std::uint64_t(b.start_ms+frame*b.step_ms));
                    } else if(ended_)replace();
                    break;
                }
            }
        }
        int w,h;
        SDL_GL_GetDrawableSize(window,&w,&h);
        if(w>0 && h>0)s1_draw(w,h);
    }
};
}
