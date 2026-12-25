#pragma once
#include "daylight.hpp"

namespace wi::basin::ui {
struct YardClock {
    int work,fan,blink,cool,half=0;
    bool stalled=false,lift=false;
    bool suppressArc() const { return stalled || lift; }
    YardClock(double age=0,double progress=0);
    // The adjacent unlit pose supplies the material under a baked arc.
    int unlitPose() const {
        if (work>=181 && work<=204) return work<=192?180:205;
        if (work>=214 && work<=238) return work<=226?213:239;
        return work;
    }
    bool welding() const { return !suppressArc() && unlitPose()!=work; }
    static YardClock at(const World&,const Actor&,float subTick);
};
}
