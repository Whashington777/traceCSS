#pragma once
#include <algorithm>
#include <cmath>
namespace tracecss {
struct RecoilReturn {
    float start_pitch{};
    int command{};
    bool firing{},pending{};
    void reset(){*this={};}
    bool observe(bool enabled,bool shooting,float pitch,int number) {
        if(!enabled||!std::isfinite(pitch)){reset();return false;}
        if(number==command)return false;
        if(number!=command+1){firing=false;pending=false;}
        command=number;
        if(shooting) {
            if(!firing)start_pitch=pitch;
            pending=false;
        } else if(firing)pending=true;
        firing=shooting;return true;
    }
    float step(float pitch,bool manual_vertical_input) {
        if(manual_vertical_input){pending=false;return pitch;}
        if(!pending)return pitch;
        float error=start_pitch-pitch;
        if(std::abs(error)<.02f){pending=false;return start_pitch;}
         
        return pitch+std::clamp(error*.3f,-2.f,2.f);
    }
};
}
