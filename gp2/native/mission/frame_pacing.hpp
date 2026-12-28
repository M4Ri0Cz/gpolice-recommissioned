#pragma once
// Frame pacing and frame-time records for [Graphics] FrameRate. See
// docs/FRAME-RATE.md.
//
// A blended frame should show the game at the moment the frame reaches the
// screen, so consecutive frames step by the time between them on screen.
// FramePacer chooses that time:
//   refresh  V-Sync is on and buffer swaps land on the display's refresh grid:
//            each frame is one (or more) refresh periods after the last one.
//            The grid's phase and period are tracked from the swap times, so
//            a 59.94 Hz display reported as 60 Hz stays locked.
//   cap      A FrameRate number: the frame's scheduled start time.
//   now      Otherwise: the time drawing starts.
// In refresh mode the chosen refresh is less than one period ahead, and one
// period is subtracted, so the blend time is never later than now and
// blending never needs a field that has not run yet; the constant offset does
// not change the spacing. Blend times never go backwards: after a frame late
// enough to use `now`, the next scheduled time can be earlier, and is then
// raised to the previous blend time. Times are seconds on one monotonic clock.
#include "frame_parts.hpp"
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace woj::mission {

class FramePacer {
public:
    enum class Mode { now, cap, refresh };
    // refresh_hz 0 when the display does not report one; cap_interval 0 for no cap.
    void configure(bool vsync,double refresh_hz,double cap_interval);
    // The time the frame about to be drawn stands for. `scheduled` is the
    // cap's start time for this frame (ignored without a cap).
    double blend_time(double now,double scheduled);
    // Immediately after each buffer swap returns.
    void presented(double now);
    // Forget the refresh grid, for example after the loop skipped time.
    void reset();
    Mode mode() const {return mode_;}
    bool locked() const {return vsync_ && period_>0 && score_>=lock_score;}
    double period() const {return period_;}   // tracked refresh period (s), 0 unknown
    static constexpr double lock_score=0.8;
    static const char* name(Mode);
private:
    bool vsync_=false;
    double nominal_=0,period_=0,cap_=0;
    bool have_phase_=false;
    double phase_=0;        // a recent refresh time
    double last_=0;         // last presentation, snapped to the grid when on it
    bool have_last_=false;
    double score_=0;        // running share of swaps that landed on the grid
    Mode mode_=Mode::now;
    double previous_=0;     // last blend time: blend times never go backwards
    bool have_previous_=false;
};

// Frame-to-frame times of presented flight frames, for the exit summary.
class FrameTimes {
public:
    void add(double seconds) {if(times_.size()<max_samples)times_.push_back(float(seconds));}
    std::size_t size() const {return times_.size();}
    struct Summary {
        std::size_t frames=0;
        double median=0,p99=0,longest=0;   // seconds
        std::size_t hitches=0;             // frames over twice the median
    };
    Summary summary() const;
    static constexpr std::size_t max_samples=4'000'000;
private:
    std::vector<float> times_;
};

// One CSV row per presented frame (--frame-log PATH). Columns are listed in
// docs/FRAME-RATE.md and written as the file's first line.
class FrameLog {
public:
    explicit FrameLog(const std::string& path);
    struct Row {
        std::uint64_t frame=0,field=0;
        const char* screen="flight";
        double start=0,present=0,draw=0,swap=0,blend_time=0,alpha=1,field_late=0;
        bool blended=false;
        const char* pacing="now";
        int refresh_hz=0;
        std::uint64_t counter_tenths=0;   // what the FPS counter shows x10; 0 while "FPS --"
        // [Graphics] FrameQueue: time waiting on fences after the swap, frames
        // still unfinished afterwards, and the newest frame seen finished here
        // (-1 none) with its time from drawing start to GPU finish.
        double queue_wait=0,finished_latency=0;
        int unfinished=0;
        std::int64_t finished_frame=-1;
        // Static city triangles submitted and colour bytes uploaded for this
        // frame (Renderer::take_city_stats, docs/THINKPAD-FLIGHT-PERFORMANCE.md).
        unsigned long long city_triangles=0,city_colour_bytes=0,city_draws=0;
        // Vehicle shadows drawn this frame (StencilShadows::Stats, docs/SHADOWS.md).
        unsigned shadow_casters=0,shadow_groups=0,shadow_receivers=0,shadow_draws=0,shadow_culled=0;
        // WOJ_FRAME_PARTS: the drawn frame split into parts (docs/FRAME-PARTS.md).
        // Written as part_*_ms columns only when timing is on.
        frame_parts::Times parts{};
        // Surface shading switches (docs/SURFACE-SHADING.md#timers):
        // WOJ_SURFACE_TIMERS adds world_gpu_ms (empty until a result arrives)
        // and, with WOJ_SURFACE_ALTERNATE, world_gpu_state, the surface state
        // of the frame that issued that result; WOJ_SURFACE_ALTERNATE adds
        // surface_state, the state of this frame.
        double world_gpu_ms=-1;
        int world_gpu_state=-1, surface_state=-1;
    };
    void write(const Row&);
    bool good() const {return bool(out_);}
private:
    std::ofstream out_;
    double previous_=-1;
    bool parts_=false, world_gpu_=false, alternate_=false;
};

} // namespace woj::mission
