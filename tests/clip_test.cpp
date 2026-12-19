#include "clip.hpp"
#include <cmath>
#include <cstdio>
int main() {
    using namespace tracecss;
    auto inside=clip_triangle({{{1,1,0,0},{9,1,1,0},{1,9,0,1}}},0,0,10,10);
    if(inside.count!=3)return 1;
    auto outside=clip_triangle({{{-9,1,0,0},{-1,1,1,0},{-1,9,1,1}}},0,0,10,10);
    if(outside.count)return 2;
    auto crossing=clip_triangle({{{-10,0,0,0},{10,0,1,0},{0,20,.5f,1}}},0,0,10,10);
    if(crossing.count<3||crossing.count>7)return 3;
    bool interpolated=false;
    for(int i=0;i<crossing.count;++i) {
        auto v=crossing.vertices[i];
        if(v.x<0||v.x>10||v.y<0||v.y>10)return 4;
        if(std::abs(v.x)<.001f&&std::abs(v.y)<.001f&&std::abs(v.u-.5f)<.001f)interpolated=true;
    }
    if(!interpolated)return 5;
    std::puts("Surface clipping bounds and texture interpolation passed");
}
