#pragma once
#include "daylight.hpp"

namespace wi::basin::ui {
struct BarracksClock {
    // -1 idle, then Production, Dispatch and DispatchQueued.
    static constexpr int productionFrames=108,dispatchFrames=63;
    static constexpr int last=productionFrames,queued=last+dispatchFrames,total=queued+dispatchFrames;
    int frame=-1;
    float opening() const;
    float reader() const;
    static BarracksClock at(const World&,const Actor&,float fraction);
};
class BarracksArt {
    struct Pack;
    std::shared_ptr<Pack> pack;
public:
    void load(SDL_Renderer*,const std::filesystem::path&);
    bool ready() const { return bool(pack); }
    bool icon(SDL_Renderer*,float x,float y,int side) const;
    bool draw(SDL_Renderer*,float x,float y,int side,int state,BarracksClock,
              float darkness,bool powered,bool flash=false,bool ghost=false,
              std::vector<NightMask>* masks=nullptr) const;
};
}
