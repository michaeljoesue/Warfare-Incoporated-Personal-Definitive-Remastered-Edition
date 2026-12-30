#pragma once
#include "wi/basin.hpp"
#include "render_settings.hpp"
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
struct Sun {
    float x,y,z,power;
};
// One snapshot per field draw, derived entirely from the simulation clock.
// The moon provides fill only. It never enters the solar occlusion map.
struct DayLighting {
    Atmosphere air;
    Sun sun,moon;
    std::array<float,3> direct,lunar;
    float exposure,desaturation,terrainSky;
};
enum class SunPath { original, northUp };
DayLighting daylightAt(double phase,const RenderOptions&,bool snow,SunPath);
DayLighting daylightAt(double phase,const RenderOptions&,bool snow=false);
Atmosphere sky(double phase);
Sun solarDirection(double phase);
inline thread_local std::array<float,3> actorLight{1,1,1};
// Smooth response to the loss of ambient light. This is shared by
// T07 materials and the built-in status lamps.
constexpr float lampLevel(float darkness) {
    return darkness*darkness*(3-2*darkness);
}
struct Lighting {
    struct Buffer;
    std::shared_ptr<Buffer> buffer;
    void paint(SDL_Renderer*,const View&,Atmosphere,const std::function<void()>& foreground={},SDL_Rect crossing={});
};
// Independent tracks follow simulation age, including the interpolated fraction.
// The door pulse is six samples at 30 Hz, followed by four eight-frame gaps.
struct GeneratorClock {
    static constexpr int coolPulse=6,coolGap=8,coolPeriod=coolPulse+4*coolGap;
    int rotor,blink,cool;
    static float beacon(int sample);
    static float entrance(int sample);
    explicit GeneratorClock(double age);
};
// A sprite covers its alpha silhouette. A built-in lamp covers its solid rectangle.
struct NightMask {
    std::shared_ptr<SDL_Texture> texture;
    SDL_FRect bounds;
    float opacity=1;
    // Aliased ownership keeps the source alive for this pass only.
    std::shared_ptr<const std::vector<SDL_Color>> plane{};
    int cols=0,rows=0;
};
}
