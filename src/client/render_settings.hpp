#pragma once
#include <cstdint>

namespace wi::basin::ui {
// Append persistent options before PersistentEnd. No state travels with a match.
struct RenderOptions {
    enum Item {
        Landscape,Brush,Ruts,Banks,Relief,Water,
        Sunlight,Sky,GroundBounce,NightFill,Normals,Roughness,Specular,AO,
        Contact,Footing,Self,Moving,Receive,Lights,Emission,Local,Lens,
        GroundLight,Neighbours,Units,Plants,Grade,Bloom,Transition,
        Smoke,Steam,Damage,Electric,Sparks,Bounce,Headlights,Tracks,Dust,Crater,Flashes,Hits,
        PersistentEnd,
        Beacon,Entrance,Task,Reader,Hall,Factory,Sill,Weld,Rotors,Work,End
    };
    static_assert(End<63);
    static constexpr std::uint64_t permanent=(1ull<<PersistentEnd)-1;
    std::uint64_t off=0;
    int tier=0; // automatic, low, medium, high
    bool guides=false,timing=false;
    bool on(Item i) const { return !(off&(1ull<<i)); }
    void toggle(Item i) { off^=1ull<<i; }
    unsigned ground() const { return unsigned(off&15); }
    void resetSession() { *this=RenderOptions{off&permanent}; }
};
using R2=RenderOptions;
}
