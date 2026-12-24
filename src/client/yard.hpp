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
struct YardLamp {
    enum Socket { walk,stores,service,foot,walkFront,gate,flood };
    SDL_FPoint lens,ground;
};
struct YardLights {
    SDL_FPoint beacon,weld;
    YardLamp crane;
    float arc;
};
class YardArt {
    struct Pack;
    std::shared_ptr<Pack> pack;
public:
    void load(const std::filesystem::path&);
    bool ready() const { return bool(pack); }
    // Tests only: recompose whole frames instead of the changed area.
    void recomposeAll(bool);
#ifdef WI_FRONT_TEST
    void referenceUpdates(bool);
#endif
    float entrance(YardClock,int state,bool powered) const;
    bool draw(SDL_Renderer*,float x,float y,int side,int state,YardClock,
              float darkness,bool powered,bool flash=false,bool ghost=false,
              std::vector<NightMask>* masks=nullptr) const;
    const std::array<YardLamp,7>& lamps() const;
    YardLights lights(YardClock) const;
    float beacon(YardClock,float darkness) const;
};
}
