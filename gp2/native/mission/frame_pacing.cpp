// Frame pacing and frame-time records. See frame_pacing.hpp and docs/FRAME-RATE.md.
#include "frame_pacing.hpp"
#include "surface.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>

namespace woj::mission {

const char* FramePacer::name(Mode m) {
    return m==Mode::refresh?"refresh":m==Mode::cap?"cap":"now";
}

void FramePacer::configure(bool vsync,double refresh_hz,double cap_interval) {
    const double nominal=refresh_hz>0?1/refresh_hz:0;
    if(vsync!=vsync_ || nominal!=nominal_) {vsync_=vsync;nominal_=nominal;reset();}
    cap_=cap_interval>0?cap_interval:0;
}

void FramePacer::reset() {
    period_=nominal_;
    have_phase_=have_last_=have_previous_=false;
    score_=0;
}

void FramePacer::presented(double s) {
    if(!vsync_ || nominal_<=0 || !have_phase_) {
        phase_=last_=s;have_phase_=have_last_=true;
        return;
    }
    // Which refresh did this swap land on, and how far from it?
    const double k=std::round((s-phase_)/period_);
    const double snapped=phase_+k*period_;
    const double error=s-snapped;
    const bool on=k>=1 && std::abs(error)<period_/4;
    score_=score_*0.95+(on?0.05:0);
    if(on) {
        // A gentle phase-locked loop: follow the swap times' slow drift and
        // correct the period the display reported in whole hertz.
        phase_=snapped+0.1*error;
        period_=std::clamp(period_+0.002*error/k,nominal_*0.98,nominal_*1.02);
        last_=phase_;
    } else {
        phase_=last_=s;
    }
    have_last_=true;
}

double FramePacer::blend_time(double now,double scheduled) {
    const Mode m=locked()?Mode::refresh:cap_>0?Mode::cap:Mode::now;
    double t=now;
    if(m==Mode::refresh) {
        // The next refresh after the last presented one that is still ahead.
        const double base=have_last_?last_:now;
        const double n=std::max(1.0,std::floor((now-base)/period_)+1);
        t=base+(n-1)*period_;   // that refresh, one period earlier: never after now
    } else if(m==Mode::cap) {
        if(scheduled<=now && now-scheduled<cap_)t=scheduled;
    }
    if(have_previous_ && t<previous_)t=previous_;
    previous_=t;have_previous_=true;
    mode_=m;
    return t;
}

FrameTimes::Summary FrameTimes::summary() const {
    Summary out;
    out.frames=times_.size();
    if(times_.empty())return out;
    std::vector<float> sorted(times_);
    std::sort(sorted.begin(),sorted.end());
    const std::size_t n=sorted.size();
    out.median=n%2?sorted[n/2]:(double(sorted[n/2-1])+sorted[n/2])/2;
    out.p99=sorted[std::min(n-1,std::size_t(std::ceil(0.99*double(n)))-1)];
    out.longest=sorted.back();
    out.hitches=std::size_t(sorted.end()-std::upper_bound(sorted.begin(),sorted.end(),float(2*out.median)));
    return out;
}

FrameLog::FrameLog(const std::string& path):out_(path) {
    if(out_)out_<<"frame,field,screen,start_ms,present_ms,interval_ms,draw_ms,swap_ms,blend_time_ms,alpha,blended,"
                  "field_late_ms,pacing,refresh_hz,counter_fps,queue_wait_ms,unfinished,finished_frame,finished_latency_ms,city_triangles,city_colour_bytes,city_draws,"
                  "shadow_casters,shadow_groups,shadow_receivers,shadow_draws,shadow_culled";
    parts_=frame_parts::enabled();
    if(out_ && parts_)for(std::size_t i=0;i<frame_parts::part_count;++i)out_<<",part_"<<frame_parts::name(frame_parts::Part(i))<<"_ms";
    world_gpu_=surface::switches().timers;alternate_=surface::switches().alternate>0;
    if(out_ && world_gpu_)out_<<",world_gpu_ms";
    if(out_ && world_gpu_ && alternate_)out_<<",world_gpu_state";
    if(out_ && alternate_)out_<<",surface_state";
    if(out_)out_<<'\n';
}

void FrameLog::write(const Row& r) {
    if(!out_)return;
    auto ms=[](double s){return s*1000;};
    out_<<r.frame<<','<<r.field<<','<<r.screen<<','<<std::fixed<<std::setprecision(3)
        <<ms(r.start)<<','<<ms(r.present)<<','<<(previous_<0?0.0:ms(r.present-previous_))<<','
        <<ms(r.draw)<<','<<ms(r.swap)<<','<<ms(r.blend_time)<<','<<std::setprecision(4)<<r.alpha<<','
        <<(r.blended?1:0)<<','<<std::setprecision(3)<<ms(r.field_late)<<','<<r.pacing<<','<<r.refresh_hz<<',';
    if(r.counter_tenths)out_<<r.counter_tenths/10<<'.'<<r.counter_tenths%10;
    out_<<','<<std::fixed<<std::setprecision(3)<<ms(r.queue_wait)<<','<<r.unfinished<<',';
    if(r.finished_frame>=0)out_<<r.finished_frame<<','<<ms(r.finished_latency);
    else out_<<',';
    out_.unsetf(std::ios::floatfield);
    out_<<','<<r.city_triangles<<','<<r.city_colour_bytes<<','<<r.city_draws;
    out_<<','<<r.shadow_casters<<','<<r.shadow_groups<<','<<r.shadow_receivers<<','<<r.shadow_draws<<','<<r.shadow_culled;
    if(parts_) {
        out_<<std::fixed<<std::setprecision(3);
        for(const double t:r.parts)out_<<','<<t*1000;
        out_.unsetf(std::ios::floatfield);
    }
    if(world_gpu_) {
        out_<<',';
        if(r.world_gpu_ms>=0)out_<<std::fixed<<std::setprecision(4)<<r.world_gpu_ms;
        out_.unsetf(std::ios::floatfield);
        if(alternate_) {out_<<',';if(r.world_gpu_ms>=0)out_<<r.world_gpu_state;}
    }
    if(alternate_)out_<<','<<r.surface_state;
    out_<<'\n';
    out_.unsetf(std::ios::floatfield);
    previous_=r.present;
}

} // namespace woj::mission
