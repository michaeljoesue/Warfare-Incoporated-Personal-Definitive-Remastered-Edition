#pragma once
#include "wi/depot.hpp"
#include <SDL3/SDL.h>
#include <string>

namespace wi::depot::ui {
constexpr int width=1440,height=900;
constexpr float left=36,top=142,tile=34;
inline float x(Cell c) { return left+tile*(c.x+0.5f); }
inline float y(Cell c) { return top+tile*(c.y+0.5f); }
inline SDL_FPoint position(const Depot& d,int i) {
    const auto& t=d.truck(i);
    const float k=float(d.clock()%leg)/leg;
    return {x(t.at)+(x(t.next)-x(t.at))*k,y(t.at)+(y(t.next)-y(t.at))*k};
}
struct View {
    Trial mode=Trial::shared;
    Depot sim;
    int selected=0,speed=1,hover=-1;
    bool paused=false,running=true;
    std::string message;
    Uint64 expires=0;
    void reset(Trial trial);
    void event(const SDL_Event& e);
    void tell(std::string text);
    int station(float mx,float my) const;
};
const char* feedback(Answer result);
void draw(SDL_Renderer* r,const View& v);
#ifdef WI_WITH_SMOKE
void smoke(SDL_Renderer* r);
#endif
}
