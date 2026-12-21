#pragma once
#include "daylight.hpp"

namespace wi::basin::ui {
struct YardClock {
    int work,fan,blink,cool;
    YardClock(double age=0,double progress=0);
    bool welding() const { return (work>=181 && work<=204) || (work>=214 && work<=238); }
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
    void load(SDL_Renderer*,const std::filesystem::path&);
    bool ready() const { return bool(pack); }
    float entrance(YardClock,int state,bool powered) const;
    bool icon(SDL_Renderer*,float x,float y,int side) const;
    bool draw(SDL_Renderer*,float x,float y,int side,int state,YardClock,
              float darkness,bool powered,bool flash=false,bool ghost=false,
              std::vector<NightMask>* masks=nullptr) const;
    const std::array<YardLamp,7>& lamps() const;
    const YardLights& lights(YardClock) const;
    float beacon(YardClock,float darkness) const;
};
}
