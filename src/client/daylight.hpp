#pragma once
#include "wi/basin.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace wi::basin::ui {
// The opacity every building picture is drawn with. Below 1 while a placed
// building fades in. Its night cutout uses the same opacity.
inline float buildFade=1;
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
float intensity(const Actor&,bool shortage,double ticks);
struct Lighting {
    struct Buffer;
    std::shared_ptr<Buffer> buffer;
    void paint(SDL_Renderer*,const View&,Atmosphere,const std::function<void()>& foreground={});
};
// Independent tracks follow simulation age, including the interpolated fraction.
// The door pulse is six samples at 30 Hz, followed by four eight-frame gaps.
struct GeneratorClock {
    static constexpr int coolPulse=6,coolGap=8,coolPeriod=coolPulse+4*coolGap;
    int rotor,blink,cool;
    explicit GeneratorClock(double age);
};
struct GeneratorLamp {
    enum Tint { ice,amber,signal } tint;
    bool foot,indicator;
    float x,y,radius;
    std::array<float,60> emission{};
};
// A sprite covers its alpha silhouette. A built-in lamp covers its solid rectangle.
struct NightMask {
    std::shared_ptr<SDL_Texture> texture;
    SDL_FRect bounds;
    float opacity=1;
    bool shaded=false;
};
class GeneratorArt {
    struct Pack;
    std::shared_ptr<Pack> pack;
public:
    // Independent of the direct lamp emission and exterior work lights.
    bool coolReflections=true;
    void load(const std::filesystem::path&);
    bool ready() const { return bool(pack); }
    float coverage(int state,float x,float y) const;
    const std::vector<GeneratorLamp>& lamps(int state) const;
    float entrance(GeneratorClock clock,int state,bool powered) const;
    float beacon(GeneratorClock clock,float darkness) const;
    bool draw(SDL_Renderer*,float x,float y,int side,int state,double age,
              float darkness,float power,bool flash=false,bool ghost=false,
              std::vector<NightMask>* masks=nullptr) const;
};
}
