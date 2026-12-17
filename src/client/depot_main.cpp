#include "depot_view.hpp"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace wi::depot::ui {
const char* feedback(Answer result) {
    switch (result) {
        case Answer::accepted: return "DELIVERY SET";
        case Answer::offline: return "PLANT OFFLINE";
        case Answer::empty: return "NO ORE ON BOARD";
        case Answer::unknownTruck: return "SELECT A TRUCK";
        default: return "CHOOSE A PLANT";
    }
}

void View::tell(std::string text) {
    message=std::move(text);
    expires=SDL_GetTicks()+2200;
}

void View::reset(Trial trial) {
    base=false;
    placing.reset();
    mode=trial;
    sim=Depot(mode);
    paused=mode==Trial::d02;
    selected=sim.size()==3?2:0;
    speed=1;
    hover=-1;
    expires=0;
}

int View::station(float mx,float my) const {
    for (int p=0;p<sim.plantCount();++p) {
        const auto d=dock(p);
        if (mx>=x(d)-17 && mx<x(d)+85 && my>=y(d)-51 && my<y(d)+51) return p;
    }
    return -1;
}

void View::event(const SDL_Event& e) {
    if (e.type==SDL_EVENT_QUIT) running=false;
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) paused=true;
    if (base && baseEvent(e)) return;
    if (e.type==SDL_EVENT_MOUSE_MOTION) hover=station(e.motion.x,e.motion.y);
    if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
        const float mx=e.button.x,my=e.button.y;
        hover=station(mx,my);
        if (e.button.button==SDL_BUTTON_RIGHT) {
            tell(feedback(sim.order(selected,Command::deliver,hover)));
        } else if (e.button.button==SDL_BUTTON_LEFT) {
            float best=23*23;
            for (int i=0;i<sim.size();++i) {
                const auto pos=position(sim,i);
                const float dx=pos.x-mx,dy=pos.y-my;
                if (dx*dx+dy*dy<best) { selected=i; best=dx*dx+dy*dy; }
                if (mx>=1080 && mx<1404 && my>=153+82*i && my<231+82*i) selected=i;
            }
        }
    }
    if (e.type!=SDL_EVENT_KEY_DOWN || e.key.repeat) return;
    const auto key=e.key.key;
    if (key>=SDLK_1 && key<=SDLK_3 && int(key-SDLK_1)<sim.size()) selected=int(key-SDLK_1);
    if (key==SDLK_SPACE) paused=!paused;
    if (key==SDLK_TAB) speed=speed==4?1:speed*2;
    if (key==SDLK_R) reset(mode);
    if (key==SDLK_F1) reset(Trial::shared);
    if (key==SDLK_F2) reset(Trial::d02);
    if (key==SDLK_F3) startBase();
    if (key==SDLK_ESCAPE) running=false;
    if (key==SDLK_E) tell(sim.expand()?"STORAGE +32":"ENOUGH STORAGE");
    if (key==SDLK_G) {
        sim.closeExit(0,!sim.plant(0).gateClosed);
        tell(sim.plant(0).gateClosed?"EXIT A BLOCKED":"EXIT A OPEN");
    }
    if (key==SDLK_P) {
        sim.setOnline(0,!sim.plant(0).online);
        tell(sim.plant(0).online?"PLANT A ONLINE":"PLANT A OFFLINE");
    }
    if (key==SDLK_A || key==SDLK_S) {
        sim.order(selected,key==SDLK_A?Command::automatic:Command::stop);
        tell(key==SDLK_A?"AUTO ASSIGNED":"ORDER CANCELLED");
    }
}

int run(bool test) {
    using Window=std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)>;
    using Render=std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)>;
    Window w(SDL_CreateWindow("WI / Foundry - T04",test?width:1280,test?height:800,test?SDL_WINDOW_HIDDEN:
        SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY),SDL_DestroyWindow);
    if (!w) throw std::runtime_error(SDL_GetError());
    Render r(SDL_CreateRenderer(w.get(),test?"software":nullptr),SDL_DestroyRenderer);
    if (!r || !SDL_SetRenderLogicalPresentation(r.get(),width,height,SDL_LOGICAL_PRESENTATION_LETTERBOX))
        throw std::runtime_error(SDL_GetError());
#ifdef WI_WITH_SMOKE
    if (test) { smoke(r.get()); return 0; }
#endif
    SDL_SetWindowMinimumSize(w.get(),960,600);
    const bool vsync=SDL_SetRenderVSync(r.get(),1);
    View v;
    v.startBase();
    Uint64 last=SDL_GetTicksNS(),debt=0;
    while (v.running) {
        const Uint64 now=SDL_GetTicksNS();
        const bool paused=v.paused;
        const auto prior=v.clock();
        SDL_Event e{};
        while (SDL_PollEvent(&e)) {
            if ((e.type==SDL_EVENT_MOUSE_BUTTON_DOWN || e.type==SDL_EVENT_MOUSE_MOTION) &&
                !SDL_ConvertEventToRenderCoordinates(r.get(),&e)) throw std::runtime_error(SDL_GetError());
            v.event(e);
        }
        if (SDL_GetWindowFlags(w.get())&SDL_WINDOW_MINIMIZED) {
            last=now; debt=0; SDL_Delay(40); continue;
        }
        if (v.paused || paused || v.clock()!=prior || v.finished()) debt=0;
        else debt+=std::min<Uint64>(now-last,250000000)*60*v.speed;
        last=now;
        while (debt>=1000000000 && !v.finished()) {
            v.update();
            debt-=1000000000;
        }
        draw(r.get(),v);
        if (!SDL_RenderPresent(r.get())) throw std::runtime_error(SDL_GetError());
        if (!vsync) {
            const auto used=SDL_GetTicksNS()-now;
            if (used<8333333) SDL_DelayNS(8333333-used);
        }
    }
    return 0;
}
}

int main(int argc,char** argv) {
    int result=1;
    try {
        if (!SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
        result=wi::depot::ui::run(argc==2 && std::string_view(argv[1])=="--smoke");
    } catch (const std::exception& e) {
        std::fprintf(stderr,"DEPOT error: %s\n",e.what());
        if (argc==1) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Ore Run",e.what(),nullptr);
    }
    SDL_Quit();
    return result;
}
