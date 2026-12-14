#include "p2_view.hpp"
#include <cstdio>

namespace wi::client::pass {
void smoke(SDL_Renderer* r,const Art& art,View& v) {
    const auto check=[](bool ok,const char* why) {
        if (!ok) throw std::runtime_error(why);
    };
    auto key=[&](SDL_Keycode k) {
        SDL_Event e{};
        e.type=SDL_EVENT_KEY_DOWN; e.key.key=k;
        v.event(e);
    };
    const auto advance=[&](unsigned steps) {
        while (steps--) v.update(StepClock::period/rates[v.rate]);
    };
    auto show=[&](const char* name) {
        drawPass(r,art,v);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(image && SDL_SavePNG(image.get(),name));
        require(SDL_RenderPresent(r));
    };
    check(v.column.members().size()==500 && v.column.serial()==2,"Missing mass order");
    key(SDLK_SPACE); advance(3);
    check(!v.column.stats().ticks,"Pause advanced");
    key(SDLK_SPACE); key(SDLK_G); advance(240);
    check(v.column.stats().blocked>0 && v.column.stats().passed==0,"Gate closed");
    key(SDLK_G); advance(40);
    check(v.column.stats().passed>0,"Gate did not release");
    SDL_Event e{};
    e.type=SDL_EVENT_MOUSE_BUTTON_DOWN; e.button.button=SDL_BUTTON_LEFT;
    e.button.x=radar.x+radar.w; e.button.y=radar.y+80;
    v.event(e); check(v.cx==64.5f,"Radar border");
    e.button.x-=4; v.event(e);
    check(v.cx>70,"Radar focus");
    e={}; e.type=SDL_EVENT_MOUSE_WHEEL; e.wheel.y=3;
    e.wheel.mouse_x=centerX; e.wheel.mouse_y=centerY;
    v.event(e);
    check(v.scale>16,"Zoom");
    key(SDLK_F); key(SDLK_TAB);
    check(v.scale==10 && v.cx==64.5f && rates[v.rate]==16,"Camera or speed");
    key(SDLK_M); advance(10);
    check(v.merge==flow::Merge::oldest && v.column.stats().ticks==10,"Merge mode");
    key(SDLK_M); check(v.merge==flow::Merge::pressure,"Load mode");
    key(SDLK_M); check(v.merge==flow::Merge::pairs,"Pairs mode");
    key(SDLK_P); advance(10);
    check(v.budget==p2::full && v.column.stats().planning==1,"Baseline");
    key(SDLK_P); key(SDLK_R);
    check(v.open && v.budget==p2::sliced && !v.column.stats().ticks,"Restart");
    advance(920);
    check(v.column.stats().passed>0 && v.column.stats().passed<500,"No crossing");
    e.wheel.y=-1; v.event(e);
    show("passage.png");
    advance(30); key(SDLK_SPACE);
    e.wheel.y=6; v.event(e);
    e={}; e.type=SDL_EVENT_MOUSE_BUTTON_DOWN; e.button.button=SDL_BUTTON_LEFT;
    e.button.x=radar.x+56; e.button.y=radar.y+112;
    v.event(e);
    check(v.cx==32 && v.cy==64 && v.scale>30,"Feeder detail");
    show("passage-detail.png");
    key(SDLK_SPACE); advance(p2::timeout);
    check(v.column.stats().arrived==500,"Incomplete run");
    key(SDLK_ESCAPE); check(!v.running,"Exit");
    std::puts("P2 SDL: 500 arrived, gate, pause, speed, radar, zoom and replay passed");
}
} // namespace wi::client::pass
