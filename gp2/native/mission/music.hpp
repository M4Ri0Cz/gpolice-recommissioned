#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>

namespace woj::mission {

class MissionMusic {
public:
    // Import includes every mood used by the selected mission.
    MissionMusic()=default;
    explicit MissionMusic(const std::filesystem::path& directory);
    void reset();
    // Mix native-clock stereo PCM into the 44.1 kHz output field. Radio
    // retains priority on the single retail soundtrack stream.
    // A one-shot can start partway through a field after the initial seek
    // or radio hold. Offsets/counts are output frames, times refer to XA.
    struct CutSpan {
        unsigned offset=0, count=0;
        double start_ms=0;
        bool ended=false;
    };
    void mix(double* stereo, unsigned frames, int mood, bool radio_active, CutSpan* cut=nullptr);

private:
    struct Track {
        std::ifstream file;
        std::uint32_t frames = 0, block_start = 0, block_count = 0;
        double position = 0;
        bool looping = true;
        std::array<unsigned char,16384> block{};
        void open(const std::filesystem::path& path);
        std::array<double,2> at(std::uint32_t frame);
        std::array<double,2> sample();
    };
    std::map<int,Track> tracks_;
    int current_ = 0;
    bool radio_ = false;
    double level_ = 0, wait_ = 0;
};

} // namespace woj::mission
