// Native lane and swept body probes on the workshop example, in both directions.
#include "steering.hpp"
#include "collision.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc<2)return 2;
    const std::filesystem::path root(argv[1]);
    const auto tables=load_steering_tables(root/"steering.bin");
    const auto collision=load_collision(root/"collision.bin");
    constexpr int cell=131072, lane=4096;
    constexpr int x0=30*cell,z0=31*cell; // south-west corner of block 36
    int passed=0;
    for(int h=0;h<4;++h) {
        const bool elevated=!(h&1);
        int best=0,blocked=0,unsupported=0;
        for(int n=0;n<32;++n) {
            const int offset=n*lane+2048;
            RoadMap::Point p{x0+offset,(elevated?32768:0)+1536,z0+cell-offset};
            if(h==0)p[2]=z0-2*cell+16384+2048;
            if(h==2)p[2]=z0+2*cell-16384-2048;
            if(h==1)p[0]=x0-cell+65536+2048;
            if(h==3)p[0]=x0+cell+65536-2048;
            RoadDriver car;
            if(!car.begin(tables.roads,0,p,h*16384,4000,1536,0) || std::abs(car.position[1]-p[1])>256)continue;
            const int count=elevated?118:62;
            auto target=p;
            target[elevated?2:0]+=(h<2?1:-1)*lane*count;
            int i=0;
            for(;i<count;++i) {
                const auto before=car.position;
                auto surface=tables.roads.surface(0,before);
                if(surface.height!=p[1]-1536 || !car.plan(tables,0,target,4000,false)||car.heading!=h)break;
                car.advance_clock(car.bucket_clock+car.interval);
                car.bucket_clock=car.previous_clock;
                auto delta=car.position;
                auto start=before;
                for(int j=0;j<3;++j){delta[j]=(delta[j]-before[j])*256/64;start[j]*=256;}
                auto hit=collision.sweep(0,start,delta,64,{900*256,768*256,900*256},false);
                if(hit.tick<=64){++blocked;break;}
                auto support=collision.sweep(0,start,{0,-256,0},3072,{384*256,128*256,384*256},false);
                if(support.tick>3072){++unsupported;break;}
                if(std::abs(car.position[elevated?2:0]-before[elevated?2:0])<3900)break;
            }
            best=std::max(best,i);
            if(i==count)break;
        }
        std::cout<<"NESW"[h]<<" clear advances "<<best<<" blocked trials "<<blocked<<" missing support "<<unsupported<<'\n';
        if(best==(elevated?118:62))++passed;
    }
    if(argc>2)return passed==2?0:1;
    return passed==4?0:1;
}
