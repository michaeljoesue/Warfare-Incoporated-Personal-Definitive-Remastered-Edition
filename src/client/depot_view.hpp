#pragma once
#include "wi/yard.hpp"
#include <optional>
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
    Yard yard;
    bool base=false,showLog=false;
    std::optional<Product> placing;
    Product chosen=Product::scout;
    Cell cursor{-1,-1};
    void startBase();
    bool baseEvent(const SDL_Event& e);
    void submit(Action a);
    void update() { if (base) yard.tick(); else sim.tick(); }
    bool finished() const { return !base && sim.done(); }
    Step clock() const { return base?yard.depot().clock():sim.clock(); }
    int selected=0,speed=1,hover=-1;
    bool paused=false,running=true;
    std::string message;
    Uint64 expires=0;
    void reset(Trial trial);
    void event(const SDL_Event& e);
    void tell(std::string text);
    int station(float mx,float my) const;
};
constexpr float buttonTop=275,buttonStep=52;
inline constexpr const char* buttons[]{"D   GENERATOR   16","W   STORAGE     12","B   FACTORY     32",
                                        "T   SCOUT        4","Y   TANK         8","X   CANCEL UNIT","C   CANCEL BUILD"};
const char* describe(Result r);
const char* feedback(Answer result);
void draw(SDL_Renderer* r,const View& v);
#ifdef WI_WITH_SMOKE
void smoke(SDL_Renderer* r);
#endif
}
