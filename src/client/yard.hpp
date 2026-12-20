#pragma once
#include "daylight.hpp"

namespace wi::basin::ui {
struct YardClock {
    int work,fan,blink;
    YardClock(double age=0,double progress=0);
    static YardClock at(const World&,const Actor&,float subTick);
};
struct YardLights {
    SDL_FPoint beacon,crane,weld;
    float arc;
};
struct YardMask {
    const SDL_Color* pixels;
    float coverage(int,float x,float y) const;
};
class YardArt {
    struct Pack;
    std::shared_ptr<Pack> pack;
public:
    void load(SDL_Renderer*,const std::filesystem::path&);
    bool ready() const { return bool(pack); }
    bool icon(SDL_Renderer*,float x,float y,int side) const;
    bool draw(SDL_Renderer*,float x,float y,int side,int state,YardClock,
              float darkness,bool powered,bool flash=false,bool ghost=false) const;
    YardMask mask(int state,int work) const;
    const std::array<SDL_FPoint,7>& lamps() const;
    const YardLights& lights(YardClock) const;
    float beacon(YardClock,float darkness) const;
};
}
