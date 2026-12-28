#include "music.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace woj::mission {
namespace {
constexpr double output_rate = 44100;
constexpr double input_rate = 37800;
constexpr double clock_rate = 1040;
constexpr double dt = 1 / output_rate;
constexpr double default_gain = 5.0/9.0;

unsigned le16(const unsigned char* b) { return b[0] | (unsigned(b[1]) << 8); }
unsigned le32(const unsigned char* b) { return le16(b) | (le16(b+2) << 16); }
int signal(const unsigned char* b) {
    const int value = static_cast<int>(le16(b));
    return value >= 32768 ? value-65536 : value;
}
} // namespace

void MissionMusic::Track::open(const std::filesystem::path& path) {
    file.open(path,std::ios::binary);
    unsigned char header[12];
    if (!file.read(reinterpret_cast<char*>(header),sizeof header) ||
        le32(header) != input_rate || le16(header+4) != 2 || le16(header+6) != 16)
        throw std::runtime_error("Invalid Mission 1 soundtrack " + path.u8string());
    frames = le32(header+8);
    if (!frames || std::filesystem::file_size(path) != 12ULL+4ULL*frames)
        throw std::runtime_error("Truncated Mission 1 soundtrack " + path.u8string());
}

std::array<double,2> MissionMusic::Track::at(std::uint32_t frame) {
    if (frame < block_start || frame >= block_start+block_count) {
        constexpr std::uint32_t block_frames = 4096;
        block_start = (frame/block_frames)*block_frames;
        block_count = std::min(block_frames,frames-block_start);
        file.seekg(12ULL+4ULL*block_start);
        if (!file.read(reinterpret_cast<char*>(block.data()),4*block_count))
            throw std::runtime_error("Cannot read Mission 1 soundtrack samples");
    }
    const auto* b = &block[4*(frame-block_start)];
    return {double(signal(b)),double(signal(b+2))};
}

std::array<double,2> MissionMusic::Track::sample() {
    if (!looping && position >= frames) return {};
    const auto frame = static_cast<std::uint32_t>(position);
    const auto a = at(frame), b = at(looping ? (frame+1)%frames : std::min(frame+1,frames-1));
    const double frac = position-frame;
    position += input_rate/output_rate;
    if (looping && position >= frames) position -= frames;
    return {a[0]+(b[0]-a[0])*frac,a[1]+(b[1]-a[1])*frac};
}

MissionMusic::MissionMusic(const std::filesystem::path& directory) {
    for (int mood=0;mood<27;++mood) {
        auto path=directory/"music"/("mood-"+std::to_string(mood)+".pcm");
        if (std::filesystem::exists(path)) {
            tracks_[mood].open(path);
            tracks_[mood].looping=mood<19;
        }
    }
    if (!tracks_.count(0)) throw std::runtime_error("Missing initial PAL soundtrack");
    reset();
}

void MissionMusic::reset() {
    for (auto& entry : tracks_) entry.second.position = 0;
    current_ = 0;
    radio_ = false;
    level_ = 0;
    wait_ = 200/clock_rate;
}

void MissionMusic::mix(double* stereo, unsigned frames, int mood, bool radio_active, CutSpan* cut) {
    if(cut)*cut={};
    const int requested=mood;
    if (!tracks_.count(requested)) throw std::runtime_error("Missing requested PAL soundtrack mood " + std::to_string(mood));
    if (radio_active) {
        radio_ = true;
        level_ = 0;
        return;
    }
    if (radio_) {
        radio_ = false;
        current_ = requested;
        // Gap between end-of-voice and the first new music sector in the PAL
        // patrol trace, including the original XA distributor and seek delay.
        wait_ = .65;
    }
    // Only a stock Database/story one-shot with the expected XA length
    // can drive a film caption. The ordinary song mixer has no observer.
    static constexpr unsigned lengths[]={1368864,1614816,2604672,1788192,1294272,1919232,1520064,1766016};
    if(cut && (requested<19 || requested>26 || tracks_.at(requested).frames!=lengths[requested-19]))
        cut=nullptr;
    const double before=cut?tracks_.at(requested).position:0;
    unsigned leading=0;
    Track *track=&tracks_.at(current_);
    for (unsigned i=0;i<frames;++i) {
        if (current_ != requested && level_ <= 0) {
            current_ = requested;
            track=&tracks_.at(current_);
            wait_ = 200/clock_rate;
        }
        if (wait_ > 0) { wait_ -= dt; leading=i+1; continue; }
        const auto v = track->sample();
        if (current_ != requested) level_ = std::max(0.0,level_-dt*clock_rate/1000);
        else level_ = std::min(1.0,level_+dt*clock_rate/300);
        stereo[2*i] += v[0]*level_*default_gain;
        stereo[2*i+1] += v[1]*level_*default_gain;
    }
    if(cut) {
        const auto& source=tracks_.at(requested);
        // sample() stops advancing at EOF. The real advance thus excludes
        // both an initial wait and a partially filled final field.
        cut->offset=leading;
        cut->start_ms=before*1000/input_rate;
        cut->count=unsigned(std::llround((source.position-before)*output_rate/input_rate));
        cut->ended=source.position>=source.frames;
    }
}

} // namespace woj::mission
