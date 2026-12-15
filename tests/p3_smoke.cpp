#include "p3_view.hpp"
#include <cstdio>
#include <stdexcept>

namespace wi::client::cross {
void smoke(SDL_Renderer* r,const Art& art,View& v) {
    const auto check=[](bool ok,const char* message) {
        if (!ok) throw std::runtime_error(message);
    };
    const auto key=[&](SDL_Keycode k,SDL_Keymod mod=SDL_KMOD_NONE) {
        SDL_Event e{};
        e.type=SDL_EVENT_KEY_DOWN; e.key.key=k; e.key.mod=mod;
        v.event(e);
    };
    const auto advance=[&](unsigned n){
        while (n--) v.update(StepClock::period/rates[v.rate]);
    };
    const auto show=[&](const char* name) {
        drawPass(r,art,v);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(image && SDL_SavePNG(image.get(),name));
        require(SDL_RenderPresent(r));
    };
    const auto& s=v.traffic.stats();
    check(s.side[0].total==250 && s.side[1].total==250 && v.open && !s.ticks,"Default crossing");
    advance(440);
    check(s.ticks==440 && s.turns && s.side[0].passed && s.side[1].passed,"Two directions");
    show("crossing.png");
    key(SDLK_F2);
    const auto at=s.ticks,entered=s.side[0].admitted+s.side[1].admitted;
    check(at<1000 && v.clock.paused() && s.inside>=6 && s.owner>=0 &&
          s.side[1-s.owner].gateWait && v.rate==0,"Contested preset");
    advance(2);
    check(s.ticks==at,"Pause advanced");
    show("crossing-detail.png");
    key(SDLK_G); key(SDLK_SPACE); advance(180);
    check(!v.open && !s.inside && s.side[0].admitted+s.side[1].admitted==entered &&
          s.held==180,"Closure did not drain");
    key(SDLK_B); check(v.traffic.options().batch==32,"Batch control");
    key(SDLK_B,SDL_KMOD_SHIFT); check(v.traffic.options().batch==16,"Reverse batch control");
    for (auto quota:{32u,64u,1u,8u,16u}) {
        key(SDLK_B);
        check(v.traffic.options().batch==quota && s.ticks==at+180 && !v.open,"Live batch cycle");
    }
    key(SDLK_G); key(SDLK_TAB); advance(220);
    check(v.rate==1 && s.turns && v.open && s.side[0].passed && s.side[1].passed,"Did not resume");
    key(SDLK_F); check(v.scale==8,"Overview");
    key(SDLK_J); check(v.rate==0 && v.scale==24,"Detail view");
    SDL_Event m{};
    m.type=SDL_EVENT_MOUSE_BUTTON_DOWN; m.button.button=SDL_BUTTON_LEFT;
    m.button.x=radar.x+radar.w*.7f; m.button.y=radar.y+radar.h*.3f;
    v.event(m); check(v.cx>80 && v.cy<48,"Map jump");
    SDL_Event wheel{};
    wheel.type=SDL_EVENT_MOUSE_WHEEL; wheel.wheel.y=1;
    wheel.wheel.mouse_x=centerX; wheel.wheel.mouse_y=centerY;
    v.event(wheel); check(v.scale>24,"Wheel zoom");
    key(SDLK_F3); check(s.side[0].total==350 && !s.ticks && !s.held,"East-heavy preset");
    key(SDLK_F4); check(s.side[1].total==350 && v.open,"West-heavy preset");
    key(SDLK_F5); advance(360);
    check(s.side[1].admitted==0 && s.side[0].passed && !s.side[1].waitTicks,"Delayed release");
    advance(400); check(s.side[1].passed,"Missing westbound departures");
    key(SDLK_R); key(SDLK_V); key(SDLK_TAB);
    check(!v.smooth && v.rate==3 && v.open && !s.ticks && !v.clock.paused(),"Reset and speed");
    advance(6500);
    check(v.traffic.complete() && v.rest && !s.inside &&
          s.side[0].arrived==250 && s.side[1].arrived==250,"Window lost arrivals");
    const auto finish=s.ticks;
    advance(12); check(s.ticks==finish,"Finished clock drift");
    key(SDLK_ESCAPE); check(!v.running,"Window exit");
    std::printf("P3 SDL: 500 parked at %u, %u switches, closure, controls and presets passed\n",
                finish,s.turns);
}
} // namespace wi::client::cross
