#pragma once
#include "wi/basin.hpp"
#include <SDL3/SDL.h>
#include <memory>

namespace wi::basin::ui {
struct View;
struct Atmosphere {
    float red=255,green=255,blue=255;
    float hazeR=0,hazeG=0,hazeB=0;
    float darkness=0;
};
Atmosphere sky(double phase);
float intensity(const Actor&,bool shortage,double ticks);
struct Lighting {
    struct Buffer;
    std::shared_ptr<Buffer> buffer;
    void paint(SDL_Renderer*,const View&,Atmosphere);
};
class GeneratorArt {
    struct Pack;
    std::shared_ptr<Pack> pack;
public:
    void load(SDL_Renderer*,const std::filesystem::path&);
    bool ready() const { return bool(pack); }
    bool icon(SDL_Renderer*,float x,float y,int side) const;
    float coverage(int state,float x,float y) const;
    float beacon(double age,float power) const;
    bool draw(SDL_Renderer*,float x,float y,int side,int state,double age,
              float darkness,float power,bool flash=false,bool ghost=false) const;
};
}
