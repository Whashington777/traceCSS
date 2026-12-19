#pragma once
#include <array>
namespace tracecss {
struct SurfaceVertex {float x,y,u,v;};
struct ClippedTriangle {std::array<SurfaceVertex,8> vertices{};int count=3;};
inline ClippedTriangle clip_triangle(const std::array<SurfaceVertex,3>& triangle,float left,float top,float right,float bottom) {
    ClippedTriangle result;
    for(int i=0;i<3;++i)result.vertices[i]=triangle[i];
    for(int edge=0;edge<4&&result.count;++edge) {
        ClippedTriangle next;next.count=0;
        auto distance=[&](SurfaceVertex p){return edge==0?p.x-left:edge==1?right-p.x:edge==2?p.y-top:bottom-p.y;};
        auto previous=result.vertices[result.count-1];float pd=distance(previous);
        for(int i=0;i<result.count;++i) {
            auto current=result.vertices[i];float cd=distance(current);
            if((pd>=0)!=(cd>=0)) {
                float t=pd/(pd-cd);
                next.vertices[next.count++]={previous.x+(current.x-previous.x)*t,previous.y+(current.y-previous.y)*t,previous.u+(current.u-previous.u)*t,previous.v+(current.v-previous.v)*t};
            }
            if(cd>=0)next.vertices[next.count++]=current;
            previous=current;pd=cd;
        }
        result=next;
    }
    return result;
}
}
