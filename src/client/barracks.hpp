#pragma once
#include "daylight.hpp"

namespace wi::basin::ui {
struct BarracksClock {
    // -1 idle, then Production, Dispatch and DispatchQueued.
    static constexpr int productionFrames=108,dispatchFrames=63;
    static constexpr int last=productionFrames,queued=last+dispatchFrames,total=queued+dispatchFrames;
    int frame=-1,half=0;
    float opening() const;
    float reader() const;
    static BarracksClock at(const World&,const Actor&,float fraction);
};
struct BarracksLamp {
    float x,y,radius;
    SDL_Color color;
    bool byBench=false;
};
class BarracksArt {
    struct Pack;
    std::shared_ptr<Pack> pack;
public:
    void load(const std::filesystem::path&);
    bool ready() const { return bool(pack); }
    const std::vector<BarracksLamp>& lamps(int state,BarracksClock,bool powered) const;
    bool draw(SDL_Renderer*,float x,float y,int side,int state,BarracksClock,
              float darkness,bool powered,bool flash=false,bool ghost=false,
              std::vector<NightMask>* masks=nullptr) const;
};
}
