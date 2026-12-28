#pragma once

#include "world.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace woj::mission {

// Each interval contains consecutive vertices in the imported material order.
struct CityVertexRange { unsigned first, end; };

// How the static city is culled and relit. The default needs no setting.
// WOJ_CITY_PATH selects another variant for a matched benchmark or diagnosis:
//   stock      64-triangle groups, every lighting group refreshed (USB v3)
//   visible64  64-triangle groups, only groups in view are relit
//   visible32, visible16, visible8  smaller groups inside 64-triangle parents
// Shadow-casting and motion-vector passes always keep and light the whole
// region. See docs/THINKPAD-FLIGHT-PERFORMANCE.md.
struct CityPath {
    unsigned leaf_triangles=8;
    bool visible_lighting=true;
    std::string name="visible8";
    bool requested=false,invalid=false;
    static CityPath from_environment() {
        CityPath path;
        const char* value=std::getenv("WOJ_CITY_PATH");
        if(!value || !*value)return path;
        path.requested=true;
        const std::string text=value;
        if(text=="stock") {path.leaf_triangles=64;path.visible_lighting=false;path.name=text;return path;}
        for(unsigned leaf:{64u,32u,16u,8u})
            if(text=="visible"+std::to_string(leaf)) {path.leaf_triangles=leaf;path.name=text;return path;}
        path.invalid=true;
        return path;
    }
};

// Static city draw calls, triangles submitted and colour bytes sent to the GPU in one frame.
struct CityFrameStats { unsigned long long draws=0,triangles=0,colour_bytes=0; };

// Conservative view test for the static city mesh (docs/THINKPAD-FLIGHT-PERFORMANCE.md).
// Each material batch is cut into parents of up to 64 consecutive triangles and
// each parent into leaves of `leaf_triangles` (64, 32, 16 or 8). A parent wholly
// outside one clip plane rejects all its leaves without testing them. Every leaf
// box lies inside its parent box, so the result is exactly the set of leaves a
// flat leaf-by-leaf test keeps; the parents only remove work.
class CityVisibility {
public:
    static constexpr unsigned parent_triangles=64;
    explicit CityVisibility(const WorldMesh& mesh,unsigned leaf_triangles=parent_triangles) {
        if(leaf_triangles!=8 && leaf_triangles!=16 && leaf_triangles!=32)leaf_triangles=parent_triangles;
        leaf_triangles_=leaf_triangles;
        const unsigned parent_vertices=parent_triangles*3,leaf_vertices=leaf_triangles*3;
        for(const auto& batch:mesh.batches) {
            const unsigned batch_end=batch.first+batch.count;
            for(unsigned first=batch.first; first<batch_end; first+=parent_vertices) {
                const unsigned end=std::min(first+parent_vertices,batch_end);
                Parent parent{box(mesh,first,end),unsigned(leaves_.size()),0};
                if(leaf_vertices<parent_vertices)
                    for(unsigned leaf=first;leaf<end;leaf+=leaf_vertices)
                        leaves_.push_back(box(mesh,leaf,std::min(leaf+leaf_vertices,end)));
                parent.leaf_end=unsigned(leaves_.size());
                parents_.push_back(parent);
            }
        }
    }

    unsigned leaf_triangles() const {return leaf_triangles_;}

    const std::vector<CityVertexRange>& select(const std::array<double,16>& view,
                                               const std::array<double,16>& projection,
                                               Vec3 anchor={},double radius=0,double stretch=1) const {
        // Pull the six clip inequalities (w +/- x, y, z >= 0) into world space.
        // A box is outside only if even its most positive corner fails a plane.
        std::array<std::array<double,4>,6> planes{};
        for(unsigned i=0;i<planes.size();++i) {
            const int axis=i/2, sign=(i%2==0)?1:-1;
            auto& plane=planes[i];
            for(int col=0;col<4;++col)
                for(int k=0;k<4;++k)
                    plane[col]+=(projection[4*k+3]+sign*projection[4*k+axis])*view[4*col+k];
            // Retain boundary geometry across float transform/clip rounding on old GL drivers.
            plane[3]+=256*(std::abs(plane[0])+std::abs(plane[1])+std::abs(plane[2]));
        }
        auto outside=[&](const Box& box) {
            // Furthest. Test the nearest point, keeping every box which
            // straddles the boundary. Only the lattice stretches altitude.
            if(radius>0) {
                const auto gap=[&](int i,double x){return std::max({0.,box.low[i]-x,x-box.high[i]});};
                const double x=gap(0,anchor.x),y=gap(1,anchor.y)*stretch,z=gap(2,anchor.z);
                if(x*x+y*y+z*z>=radius*radius)return true;
            }
            return std::any_of(planes.begin(),planes.end(),[&](const auto& plane) {
                double support=plane[3];
                for(int axis=0;axis<3;++axis)
                    support+=plane[axis]*(plane[axis]>=0?box.high[axis]:box.low[axis]);
                return support<0;
            });
        };
        auto keep=[&](const CityVertexRange& range) {
            if(!visible_.empty() && visible_.back().end==range.first)visible_.back().end=range.end;
            else visible_.push_back(range);
        };
        visible_.clear();
        for(const auto& parent:parents_) {
            if(outside(parent.box))continue;
            if(parent.leaf_first==parent.leaf_end) {keep(parent.box.vertices);continue;}
            for(unsigned i=parent.leaf_first;i<parent.leaf_end;++i)
                if(!outside(leaves_[i]))keep(leaves_[i].vertices);
        }
        return visible_;
    }

    // The vertex ranges whose boxes touch a sphere: the surface marks' search
    // for the faces a mark lies on (docs/MARKS-DESIGN.md). Leaves where the
    // tree has them; each range lies within one material batch.
    void near(const std::array<double,3>& centre,double radius,std::vector<CityVertexRange>& out) const {
        out.clear();
        auto touches=[&](const Box& box) {
            double gap=0;
            for(int axis=0;axis<3;++axis) {
                const double low=box.low[axis]-centre[axis],high=centre[axis]-box.high[axis];
                const double d=std::max({low,high,0.});
                gap+=d*d;
            }
            return gap<=radius*radius;
        };
        for(const auto& parent:parents_) {
            if(!touches(parent.box))continue;
            if(parent.leaf_first==parent.leaf_end) {out.push_back(parent.box.vertices);continue;}
            for(unsigned i=parent.leaf_first;i<parent.leaf_end;++i)
                if(touches(leaves_[i]))out.push_back(leaves_[i].vertices);
        }
    }

private:
    struct Box { CityVertexRange vertices; std::array<float,3> low, high; };
    struct Parent { Box box; unsigned leaf_first, leaf_end; };
    static Box box(const WorldMesh& mesh,unsigned first,unsigned end) {
        const auto& v=mesh.vertices[first];
        Box b{{first,end},{v.x,v.y,v.z},{v.x,v.y,v.z}};
        for(unsigned i=first+1;i<end;++i) {
            const auto& p=mesh.vertices[i];
            b.low[0]=std::min(b.low[0],p.x); b.high[0]=std::max(b.high[0],p.x);
            b.low[1]=std::min(b.low[1],p.y); b.high[1]=std::max(b.high[1],p.y);
            b.low[2]=std::min(b.low[2],p.z); b.high[2]=std::max(b.high[2],p.z);
        }
        return b;
    }
    unsigned leaf_triangles_=parent_triangles;
    std::vector<Parent> parents_;
    std::vector<Box> leaves_;
    mutable std::vector<CityVertexRange> visible_;
};

} // namespace woj::mission
