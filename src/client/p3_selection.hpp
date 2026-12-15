#pragma once
#include "wi/counterflow.hpp"
#include <SDL3/SDL.h>
#include <cmath>
#include <algorithm>
#include <array>
#include <bitset>

namespace wi::client::cross {
// Slots store roster indices, never positions or references into a replay.
// A fresh trial clears every slot, even if it uses the same roster size.
using Members=std::bitset<p3::count>;
struct Group {
    Members ids;
    unsigned primary=p3::count;
};
constexpr unsigned groupCount=10;
constexpr unsigned digit(unsigned slot) { return (slot+1)%groupCount; }
constexpr SDL_FRect slotBox(unsigned slot) {
    return {14.f+48.f*slot,668,44,45};
}
struct Marquee {
    bool pressed=false,add=false,twice=false;
    float x=0,y=0,toX=0,toY=0;
    unsigned first=p3::count;

    SDL_FRect bounds() const {
        return {std::min(x,toX),std::min(y,toY),std::abs(toX-x),std::abs(toY-y)};
    }
    bool visible() const {
        const auto b=bounds();
        return pressed && (b.w>=5 || b.h>=5);
    }
    void move(float px,float py,const SDL_FRect& area) {
        toX=std::clamp(px,area.x,area.x+area.w);
        toY=std::clamp(py,area.y,area.y+area.h);
    }
};

struct Selection {
    Members ids;
    std::array<Group,groupCount> groups{};
    Marquee box;
    int active=-1,lastRecall=-1;
    Uint64 recalledAt=0;

    bool showSlots() const {
        return ids.count()>1 || std::any_of(groups.begin(),groups.end(),
            [](const Group& g){ return g.ids.any(); });
    }
    // Keep the current primary when growing the selection. If removed,
    // replace it with the lowest remaining stable roster index.
    unsigned replace(Members next,unsigned preferred=p3::count) {
        ids=next;
        active=lastRecall=-1;
        if (preferred<p3::count && ids[preferred]) return preferred;
        for (unsigned i=0;i<p3::count;++i) if (ids[i]) return i;
        return p3::count;
    }
};
} // namespace wi::client::cross
