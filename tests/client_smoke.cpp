#include "app.hpp"
#include <cmath>
#include <cstdio>

namespace wi::client {
namespace {
constexpr Nanoseconds ms = 1'000'000;
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
SDL_Event key(SDL_Keycode code) {
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = code;
    return e;
}
SDL_Event click(Uint8 button,float x,float y) {
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button = button; e.button.x = x; e.button.y = y;
    return e;
}
SDL_Event eventOf(Uint32 type) {
    SDL_Event e{}; e.type = type; return e;
}
void send(Scene& scene, SDL_Event e, Nanoseconds now, SDL_Keymod mods = SDL_KMOD_NONE) {
    require(SDL_PushEvent(&e));
    SDL_Event actual;
    while (SDL_PollEvent(&actual)) scene.event(actual,now,mods);
}

void capture(SDL_Renderer* renderer, const Scene& scene, const Art& art, bool save) {
    draw(renderer,art,scene);
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(
        SDL_RenderReadPixels(renderer,nullptr),SDL_DestroySurface);
    require(bool(shot));
    check(shot->w == 1280 && shot->h == 720,"Wrong output size");
    // Locate the mint selection brackets in a bounded area around the expected pose.
    // For the first T01 step the rover drives east from cell (4,7).
    // Use the known fixture coordinates, independent of the projection under test.
    const Point p{scene.smooth ? 180.0 : 198.0, 324.0};
    int mint = 0;
    for (int y=int(p.y)-20; y<=int(p.y)+20; ++y)
        for (int x=int(p.x)-20; x<=int(p.x)+20; ++x) {
            Uint8 r,g,b,a;
            require(SDL_ReadSurfacePixel(shot.get(),x,y,&r,&g,&b,&a));
            if (r == 96 && g == 242 && b == 207) ++mint;
        }
    check(mint >= 32,"Selection brackets missing at drawn position");
    // White roof and dark dashboard both have to be inside the bracketed pose.
    int roof = 0, dash = 0;
    for (int y=int(p.y)-10; y<int(p.y)+10; ++y)
        for (int x=int(p.x)-12; x<int(p.x)+12; ++x) {
            Uint8 r,g,b,a;
            require(SDL_ReadSurfacePixel(shot.get(),x,y,&r,&g,&b,&a));
            if (r == 233 && g == 233 && b == 204) ++roof;
            if (r == 22 && g == 40 && b == 54) ++dash;
        }
    check(roof >= 12 && dash >= 8,"Rover body is not at the expected position");
    if (save) require(SDL_SavePNG(shot.get(),"canyon.png"));
    require(SDL_RenderPresent(renderer));
}
} // namespace

int smoke(SDL_Renderer* renderer, Scene& s, const Art& art) {
    SDL_FlushEvents(SDL_EVENT_FIRST,SDL_EVENT_LAST);
    s.resize(1280,720,1280,720,0);
    s.update(0);
    send(s,click(SDL_BUTTON_RIGHT,882,252),0);
    check(s.sim.world().remaining()==30 && s.sim.destination()==beaconA,"Right-click A");
    send(s,click(SDL_BUTTON_LEFT,1160,489),0);
    check(s.rejected==beaconB && s.sim.world().remaining()==30,"B must preserve A");
    send(s,key(SDLK_A),0);
    s.update(120*ms);
    check(s.sim.world().tick()==1 && s.sim.world().remaining()==29,"First tick");
    const auto p = s.sim.center();
    check(std::abs(p.x-4.5)+std::abs(p.y-7.5)==0.5,"Expected half cell");
    capture(renderer,s,art,true);
    send(s,key(SDLK_I),120*ms);
    check(!s.smooth,"Toggle interpolation");
    capture(renderer,s,art,false);
    send(s,key(SDLK_I),120*ms);
    send(s,key(SDLK_SPACE),120*ms);
    SDL_Event wheel = eventOf(SDL_EVENT_MOUSE_WHEEL);
    wheel.wheel.mouse_x=540; wheel.wheel.mouse_y=360; wheel.wheel.y=1;
    send(s,wheel,120*ms,SDL_KMOD_CTRL);
    check(s.view.pixelsPerCell==45,"Anchored zoom");
    const auto start = s.view.origin;
    send(s,click(SDL_BUTTON_MIDDLE,500,360),120*ms);
    SDL_Event motion = eventOf(SDL_EVENT_MOUSE_MOTION);
    motion.motion.x=455; motion.motion.y=360;
    send(s,motion,120*ms);
    check(s.dragging && s.view.origin.x==start.x+1,"Paused drag");
    send(s,eventOf(SDL_EVENT_WINDOW_FOCUS_LOST),120*ms);
    send(s,key(SDLK_R),150*ms);
    send(s,eventOf(SDL_EVENT_WINDOW_FOCUS_GAINED),10'120*ms);
    check(!s.dragging && !s.update(10'120*ms).steps && s.sim.clock.paused(),"Focus lost pause");
    check(s.sim.center().x==p.x && s.sim.center().y==p.y,"Pause changed pose");
    send(s,click(SDL_BUTTON_LEFT,1260,198),10'120*ms);
    check(s.view.origin.x>start.x+1 && s.sim.world().remaining()==29,"Radar changed route");
    send(s,key(SDLK_SPACE),10'120*ms);
    check(s.update(10'160*ms).steps==1,"Pause debt");
    s.resize(960,600,1440,900,10'160*ms);
    send(s,click(SDL_BUTTON_RIGHT,400,2),10'160*ms);
    send(s,click(SDL_BUTTON_RIGHT,900,300),10'160*ms);
    check(s.sim.world().remaining()==28,"Bar or HUD click leaked");
    for (int i=1;i<=28;++i) s.update((10'160+80*i)*ms);
    check(s.completedMoves==30 && s.sim.world().position()==beaconA,"Arrival");
    s.resize(1280,720,1280,720,12'400*ms);
    send(s,key(SDLK_R),12'400*ms);
    check(!s.sim.world().tick() && s.view.pixelsPerCell==36,"Reset");
    send(s,key(SDLK_A),12'400*ms);
    send(s,key(SDLK_S),12'400*ms);
    check(!s.sim.world().remaining(),"Stop");
    send(s,eventOf(SDL_EVENT_QUIT),12'400*ms);
    check(!s.running,"Quit");
    std::puts("SDL3 event queue, pixel readback, pause, zoom, drag and arrival step 30 passed");
    return 0;
}
} // namespace wi::client
