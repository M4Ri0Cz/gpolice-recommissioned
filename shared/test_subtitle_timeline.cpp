// No SDL, audio, files or wall clock required.
#include "subtitle_timeline.hpp"
#include <cstdio>
#include <cstdlib>

int main() {
    using namespace gp_sub;
    Pack pack(2048);
    for (unsigned i=0; i<pack.size(); ++i) {
        auto& take=pack[i];
        std::snprintf(take.key,sizeof take.key,"test%04u",i);
        take.cues.push_back({100,200,"A","First",1});
        take.cues.push_back({200,310,"B","Next",2});
        take.cues.push_back({610,980,"C","Last",0});
        take.cues.push_back({16777000,16777215,"D","Long",1});
    }
    Timeline clock;
    unsigned checks=0;
    auto expect=[&](const char* name, const Cue* cue, unsigned slot=0) {
        auto p=clock.current(pack);
        if (p.cue!=cue || (cue && slot!=p.slot)) {
            std::fprintf(stderr,"Failed %s\n",name);
            std::exit(1);
        }
        ++checks;
    };
    const auto& a=pack.front();
    const auto& b=pack.back();
    expect("initial",nullptr);
    clock.publish(pack,0,a.key,99);
    expect("no lead",nullptr);
    clock.publish(pack,0,a.key,100);
    expect("start inclusive",&a.cues[0]);
    for (int i=0;i<100;++i) expect("paused",&a.cues[0]);
    clock.publish(pack,0,a.key,200);
    expect("adjoining cues",&a.cues[1]);
    clock.publish(pack,0,a.key,310);
    expect("end exclusive",nullptr);
    clock.publish(pack,0,a.key,609);
    expect("silent gap",nullptr);
    clock.publish(pack,0,a.key,960);
    expect("late frame",&a.cues[2]);
    clock.publish(pack,0,b.key,0);
    expect("prefix to body reset",nullptr);
    clock.publish(pack,0,b.key,190);
    expect("last index",&b.cues[0]);
    clock.publish(pack,63,a.key,195);
    expect("tie uses lower slot",&b.cues[0]);
    clock.publish(pack,63,a.key,222);
    expect("priority",&a.cues[1],63);
    clock.publish(pack,63,nullptr,0);
    expect("cancel one voice",&b.cues[0]);
    clock.publish(pack,0,"unknown",190);
    expect("untracked replacement",nullptr);
    clock.publish(pack,64,b.key,121);
    expect("outside slots",nullptr);
    clock.publish(pack,1,a.key,16777214);
    expect("long take",&a.cues[3],1);
    clock.publish(pack,1,a.key,(1ull<<32)+120);
    expect("overflow cannot wrap",nullptr);
    clock.publish(pack,1,a.key,222);
    clock.publish(pack,63,b.key,122);
    clock.clear();
    expect("retry clears all",nullptr);
    clock.publish(pack,63,b.key,122);
    expect("reuse after reset",&b.cues[0],63);
    std::printf("%u clock checks passed\n",checks);
}
