#pragma once
#include "subtitle_pack.hpp"
#include <array>
#include <atomic>

namespace gp_sub {
// One publication per game voice, containing a take number and its cursor.
// The high bits carry the reset generation. A callback that began before a
// clear cannot restore the old cue after a retry or a settings change.
struct Position {
    const Cue* cue=nullptr;
    const char* key="-";
    unsigned ms=0, slot=0;
};
class Timeline {
    std::array<std::atomic<std::uint64_t>,64> slots_{};
    std::atomic<unsigned> generation_{1};
public:
    void clear() noexcept {
        generation_.fetch_add(1);
        for (auto& s:slots_) s.store(0);
    }
    void publish(const Pack& tracks, unsigned slot, const char* key, std::uint64_t ms) noexcept {
        if (slot>=slots_.size()) return;
        const auto epoch=generation_.load() & 0x0fffffffu;
        std::uint64_t value=0;
        if (key && ms<(1u<<24)) {
            auto it=std::lower_bound(tracks.begin(),tracks.end(),key,
                [](const Take& t,const char* k){return std::strcmp(t.key,k)<0;});
            if (it!=tracks.end() && !std::strcmp(it->key,key))
                value=(std::uint64_t(epoch)<<36)|(std::uint64_t(it-tracks.begin()+1)<<24)|ms;
        }
        slots_[slot].store(value,std::memory_order_release);
    }
    Position current(const Pack& tracks) const noexcept {
        Position best;
        const auto epoch=generation_.load() & 0x0fffffffu;
        for (unsigned slot=0;slot<slots_.size();++slot) {
            const auto value=slots_[slot].load(std::memory_order_acquire);
            if (!value || (value>>36)!=epoch) continue;
            const auto& take=tracks[((value>>24)&4095)-1];
            const unsigned ms=value & 0xffffff;
            const auto& cues=take.cues;
            auto it=std::upper_bound(cues.begin(),cues.end(),ms,
                [](unsigned tick,const Cue& c){return tick<c.begin;});
            const Cue* cue=nullptr;
            if (it!=cues.begin() && ms<(--it)->end) cue=&*it;
            if (!best.cue || (cue && cue->priority>best.cue->priority))
                best={cue,take.key,ms,slot};
        }
        return best;
    }
};
}
