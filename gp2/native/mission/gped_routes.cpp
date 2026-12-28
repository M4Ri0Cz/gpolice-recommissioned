// Continuous City road trials on the exact exported steering and collision streams.
#include "steering.hpp"
#include "collision.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace woj::mission;
using Point = RoadMap::Point;

namespace {
struct Gate {
    Point p;
    int heading;
};
constexpr int dx[]{0,1,0,-1}, dz[]{1,0,-1,0};
constexpr int ride = 1792;
Gate read_gate() {
    Gate g{};
    auto& p = g.p;
    if (!(std::cin >> p[0] >> p[1] >> p[2] >> g.heading) ||
        p[0]<0 || p[0]>=8192000 || p[2]<0 || p[2]>=8192000 ||
        p[1]<-500000 || p[1]>500000 || g.heading<0 || g.heading>3)
        throw std::runtime_error("Invalid lane point");
    p[1] += ride;
    return g;
}

const char* drive(const SteeringTables& tables, const CollisionData& collision, int region,
                  Gate start, const std::vector<Gate>& path, std::vector<Point>& trace) {
    RoadDriver car;
    if (!car.begin(tables.roads,region,start.p,start.heading*16384,4000,ride,0))
        return "start";
    if (std::abs(car.position[1]-start.p[1])>256) return "deck";
    trace.push_back(car.position);
    for (const auto& goal : path) {
        const int h=goal.heading;
        Point target=goal.p;
        // Aim beyond the requested exit while negotiating a corner. Stop at
        // its plane and require the expected lane, direction and deck there.
        target[0]+=dx[h]*131072;
        target[2]+=dz[h]*131072;
        for (int step=0;;++step) {
            const auto before=car.position;
            const int x=goal.p[0]-before[0], z=goal.p[2]-before[2];
            const int remaining=x*dx[h]+z*dz[h];
            if (remaining<=128 && car.heading==h) {
                if (remaining < -2048 || std::abs(x*dz[h]-z*dx[h])>256) return "lane";
                if (std::abs(goal.p[1]-before[1])>256) return "level";
                break;
            }
            if (step>=80 || !car.plan(tables,region,target,4000,false)) return "steering";
            car.advance_clock(car.previous_clock+car.interval);
            const auto after=car.position;
            if (std::abs(after[1]-before[1])>1152) return "step";
            Point origin{}, velocity{};
            for (int j=0;j<3;++j) {
                if (std::abs(after[j]-before[j])>4352) return "jump";
                origin[j]=before[j]*256;
                velocity[j]=(after[j]-before[j])*4;
            }
            if (collision.sweep(region,origin,velocity,64,{900*256,768*256,900*256},false).tick<=64)
                return "collision";
            // Include the destination and midpoint, not just the previous pose.
            for (int t : {0,32,64}) {
                Point sample{};
                for (int j=0;j<3;++j) sample[j]=origin[j]+velocity[j]*t;
                if (collision.sweep(region,sample,{0,-256,0},3072,{384*256,128*256,384*256},false).tick>3072)
                    return "support";
            }
            trace.push_back(after);
        }
    }
    return trace.size()>1 ? "clear" : "empty";
}
}
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) try {
#else
int main(int argc, char** argv) try {
#endif
    if (argc!=2) return 2;
    const std::filesystem::path folder(argv[1]);
    const auto tables=load_steering_tables(folder/"steering.bin");
    const auto collision=load_collision(folder/"collision.bin");
    int id, region, count;
    while (std::cin>>id>>region>>count) {
        if (region<0 || std::size_t(region)>=tables.roads.regions.size() ||
            std::size_t(region)>=collision.regions.size() || count<1 || count>64) return 3;
        const auto start=read_gate();
        std::vector<Gate> path(count);
        for (auto& g : path) g=read_gate();
        std::vector<Point> trace;
        const auto result=drive(tables,collision,region,start,path,trace);
        std::cout<<id<<' '<<result<<' '<<trace.size();
        for (auto p : trace) std::cout<<' '<<p[0]<<' '<<p[1]-ride<<' '<<p[2];
        std::cout<<'\n';
    }
    return std::cin.eof()?0:3;
} catch (const std::exception&) { return 4; }
