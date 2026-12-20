#pragma once
#include "wi/basin.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <memory>
#include <vector>

namespace wi::basin::ui {
struct View;
struct Atmosphere {
    float red=255,green=255,blue=255;
    float hazeR=0,hazeG=0,hazeB=0;
    float darkness=0;
};
Atmosphere sky(double phase);
// Smooth response to the loss of ambient light. This is shared by
// projected light, the Generator's power layer, reflections and beacons.
constexpr float lampLevel(float darkness) {
    return darkness*darkness*(3-2*darkness);
}
// The Generator has continuous work lights. The yard derives its local
// surface response from the per-pose light map instead.
constexpr float surfaceShade(float darkness,bool powered) {
    return powered?darkness-.60f*lampLevel(darkness):darkness;
}
float intensity(const Actor&,bool shortage,double ticks);
struct Lighting {
    struct Buffer;
    std::shared_ptr<Buffer> buffer;
    void paint(SDL_Renderer*,const View&,Atmosphere);
};
// Both tracks use simulation ticks, including the interpolated fraction.
// One revolution per second at 60 RPM, one warning pulse every two seconds.
struct GeneratorClock {
    int rotor,blink;
    explicit GeneratorClock(double age);
};
struct GeneratorLamp {
    enum Tint { ice,amber,signal } tint;
    float x,y,radius;
    std::array<float,60> emission{};
};
// Screen-space coverage for a sprite which has already sampled its night art.
struct NightMask {
    std::shared_ptr<SDL_Texture> texture;
    SDL_FRect bounds;
};
class GeneratorArt {
    struct Pack;
    std::shared_ptr<Pack> pack;
public:
    // Independent of the direct lamp emission and exterior work lights.
    bool coolReflections=true;
    void load(SDL_Renderer*,const std::filesystem::path&);
    bool ready() const { return bool(pack); }
    bool icon(SDL_Renderer*,float x,float y,int side) const;
    float coverage(int state,float x,float y) const;
    const std::vector<GeneratorLamp>& lamps(int state) const;
    float beacon(GeneratorClock clock,float darkness) const;
    bool draw(SDL_Renderer*,float x,float y,int side,int state,double age,
              float darkness,float power,bool flash=false,bool ghost=false,
              std::vector<NightMask>* masks=nullptr) const;
};
}
