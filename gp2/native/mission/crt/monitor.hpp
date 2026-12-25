#pragma once

#include "../../../../shared/crt_presentation.h"
#include "display_layout.hpp"
#include <array>
#include <memory>

namespace woj::mission {

// GP2 replaces the executable between several frontend pages and films. Keep
// the optical state at the last displayed frame while the next route loads.
class MonitorCamera {
public:
    gp_crt_view frame(gp_crt_mode mode,int width,int height);
    void movie_skipped() {skipped_=true;}
    void pass_to_next_route(bool skipped=false) const;
    bool animating() const;
private:
    gp_crt_state state_{};
    double last_time_=0;
    bool skipped_=false;
    void restore(double now);
};

class Monitor {
public:
    Monitor(MonitorCamera&,bool requested);
    ~Monitor();
    Monitor(const Monitor&)=delete;
    Monitor& operator=(const Monitor&)=delete;
    void set_enabled(bool);
    void prepare_resources();
    bool enabled() const {return enabled_;}
    bool animating() const {return active_ && camera_.animating();}
    bool active() const {return active_;}
    void begin(gp_crt_mode mode,int width,int height);
    // The renderer has drawn the original PAL frame to the window back buffer.
    // An unchanged source may be reused during camera motion between movie frames.
    void compose(bool new_source=true);
    std::array<double,2> source_point(double drawable_x,double drawable_y) const;
private:
    struct Resources;
    std::unique_ptr<Resources> gpu_;
    MonitorCamera& camera_;
    gp_crt_view view_{};
    ViewRect source_{};
    int width_=0,height_=0;
    bool enabled_=false,active_=false;
};
}
