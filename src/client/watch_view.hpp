#pragma once
#include "wi/watch.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <string>
#include <optional>

namespace wi::watch::ui {
constexpr int screenW=1440,screenH=900;
constexpr float left=36,top=154,tile=42,right=left+tile*width,bottom=top+tile*height;
inline float x(Cell c) { return left+tile*(c.x+.5f); }
inline float y(Cell c) { return top+tile*(c.y+.5f); }
inline bool field(float u,float v) { return u>=left && u<right && v>=top && v<bottom; }
inline Cell tileAt(float u,float v) {
    if (!field(u,v)) return {-1,-1};
    return {int((u-left)/tile),int((v-top)/tile)};
}
struct Mark {
    float x=0,y=0;
    int id=-1;
};
struct Frame {
    std::array<Mark,maximum> marks{};
    int size=0;
    int pick(float u,float v) const;
};
struct View {
    Match sim{Mode::passes};
    std::optional<Match> original;
    std::size_t cursor=0;
    bool reviewFailed=false,showLog=false;
    std::string testDirectory;
    void replay();
    void pump();
    std::array<unsigned,3> teams{1,2,4};
    Frame shown{};
    unsigned selected=squad;
    bool running=true,paused=true,dragging=false;
    int speed=1;
    SDL_FPoint press{},mouse{-1,-1};
    bool additive=false;
    Uint64 expires=0;
    std::string status;
    void tell(const std::string& s);
    void reset(Mode m,unsigned seed);
    void event(const SDL_Event& e);
    void action(int index);
    void select(int i,bool add);
    void tick();
    Command context(float u,float v) const;
};
Frame draw(SDL_Renderer* renderer,SDL_Texture* infantry,const View& view);
#ifdef WI_WITH_SMOKE
void smoke(SDL_Renderer*,SDL_Texture*);
#endif
}
