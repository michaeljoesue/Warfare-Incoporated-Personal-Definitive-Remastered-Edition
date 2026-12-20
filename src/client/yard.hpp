#pragma once
#include "daylight.hpp"

namespace wi::basin::ui {
struct YardClock {
    int work,fan,blink;
    YardClock(double age=0,double progress=0);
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
struct YardMask {
    std::shared_ptr<SDL_Texture> texture;
    SDL_FRect bounds;
};
class YardArt {
    struct Pack;
    std::shared_ptr<Pack> pack;
public:
    void load(SDL_Renderer*,const std::filesystem::path&);
    bool ready() const { return bool(pack); }
    bool icon(SDL_Renderer*,float x,float y,int side) const;
    bool draw(SDL_Renderer*,float x,float y,int side,int state,YardClock,
              float darkness,bool powered,bool flash=false,bool ghost=false,
              std::vector<YardMask>* masks=nullptr) const;
    const std::array<YardLamp,7>& lamps() const;
    const YardLights& lights(YardClock) const;
    float beacon(YardClock,float darkness) const;
};
}
