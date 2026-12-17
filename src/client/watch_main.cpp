#include "watch_view.hpp"
#include "art.hpp"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string_view>

namespace wi::watch::ui {
int run(bool test) {
    using client::require;
    using Window=std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)>;
    using Renderer=std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)>;
    Window win(SDL_CreateWindow("WI / Ridgewatch - T05",test?screenW:1280,test?screenH:800,
        test?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY),SDL_DestroyWindow);
    require(bool(win));
    Renderer r(SDL_CreateRenderer(win.get(),test?"software":nullptr),SDL_DestroyRenderer);
    require(bool(r));
    require(SDL_SetRenderLogicalPresentation(r.get(),screenW,screenH,SDL_LOGICAL_PRESENTATION_LETTERBOX));
    auto people=client::infantryAtlas(r.get());
#ifdef WI_WITH_SMOKE
    if (test) { smoke(r.get(),people.get()); return 0; }
#endif
    require(SDL_SetWindowMinimumSize(win.get(),960,600));
    const bool vsync=SDL_SetRenderVSync(r.get(),1);
    View v;
    Uint64 then=SDL_GetTicksNS(),debt=0;
    while (v.running) {
        const Uint64 now=SDL_GetTicksNS();
        const bool paused=v.paused;
        SDL_Event e{};
        while (SDL_PollEvent(&e)) {
            if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN || e.type==SDL_EVENT_MOUSE_BUTTON_UP || e.type==SDL_EVENT_MOUSE_MOTION)
                require(SDL_ConvertEventToRenderCoordinates(r.get(),&e));
            if (e.type==SDL_EVENT_RENDER_DEVICE_RESET) people=client::infantryAtlas(r.get());
            v.event(e);
        }
        if (SDL_GetWindowFlags(win.get())&SDL_WINDOW_MINIMIZED) {
            then=now; debt=0; SDL_Delay(40); continue;
        }
        if (v.paused || paused || v.sim.outcome()!=Outcome::active) debt=0;
        else debt+=std::min<Uint64>(now-then,250000000)*60*v.speed;
        then=now;
        while (!v.paused && debt>=1000000000 && v.sim.outcome()==Outcome::active) {
            v.tick(); debt-=1000000000;
        }
        const auto next=draw(r.get(),people.get(),v);
        require(SDL_RenderPresent(r.get()));
        v.shown=next;
        if (!vsync) {
            const auto cost=SDL_GetTicksNS()-now;
            if (cost<8333333) SDL_DelayNS(8333333-cost);
        }
    }
    return 0;
}
}

int main(int argc,char** argv) {
    int result=1;
    try {
        wi::client::require(SDL_Init(SDL_INIT_VIDEO));
        result=wi::watch::ui::run(argc==2 && std::string_view(argv[1])=="--smoke");
    } catch (const std::exception& e) {
        std::fprintf(stderr,"WATCH failure: %s\n",e.what());
        if (argc==1) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Ridgewatch",e.what(),nullptr);
    }
    SDL_Quit();
    return result;
}
