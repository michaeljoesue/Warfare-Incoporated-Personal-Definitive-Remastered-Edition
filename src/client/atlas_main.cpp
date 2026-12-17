#include "atlas_view.hpp"
#include <SDL3/SDL_main.h>
#include <cstdio>
#include <string_view>

namespace wi::atlas::ui {
using Window=std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)>;
using Renderer=std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)>;
#ifdef WI_WITH_SMOKE
void loadTest(int n);
void smoke(Canvas&);
#endif

int run(int argc,char** argv) {
    bool test=false;
#ifdef WI_WITH_SMOKE
    if (argc==3 && std::string_view(argv[1])=="--load") { loadTest(std::stoi(argv[2])); return 0; }
    test=argc==2 && std::string_view(argv[1])=="--smoke";
#else
    (void)argc; (void)argv;
#endif
    Window window(SDL_CreateWindow("WI / Atlas - T03.34",1440,900,test?SDL_WINDOW_HIDDEN:
        SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY),SDL_DestroyWindow);
    require(bool(window));
    if (!test) require(SDL_SetWindowMinimumSize(window.get(),1040,620));
    Renderer r(SDL_CreateRenderer(window.get(),test?"software":nullptr),SDL_DestroyRenderer);
    require(bool(r));
    Canvas canvas(r.get());
#ifdef WI_WITH_SMOKE
    if (test) { smoke(canvas); return 0; }
#endif
    View v;
    bool vsync=SDL_SetRenderVSync(r.get(),1);
    Uint64 then=SDL_GetTicksNS(),debt=0;
    while (v.running) {
        Uint64 now=SDL_GetTicksNS();
        int w,h;
        require(SDL_GetRenderOutputSize(r.get(),&w,&h));
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            if (event.type==SDL_EVENT_MOUSE_BUTTON_DOWN || event.type==SDL_EVENT_MOUSE_MOTION)
                require(SDL_ConvertEventToRenderCoordinates(r.get(),&event));
            if (event.type==SDL_EVENT_RENDER_TARGETS_RESET || event.type==SDL_EVENT_RENDER_DEVICE_RESET)
                ++v.revision;
            v.event(event,Camera(v.fleet.terrain(),std::max(1,w),std::max(200,h)));
        }
        if (w<320 || h<240 || SDL_GetWindowFlags(window.get())&SDL_WINDOW_MINIMIZED) {
            then=now; SDL_Delay(40); continue;
        }
        const Uint64 delta=std::min<Uint64>(now-then,250000000ull);
        then=now;
        if (!v.paused) debt+=delta*60*v.speed;
        while (debt>=1000000000ull) { v.fleet.tick(); debt-=1000000000ull; }
        if (v.timeout) --v.timeout;
        canvas.draw(v,w,h);
        require(SDL_RenderPresent(r.get()));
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
        wi::atlas::ui::require(SDL_Init(SDL_INIT_VIDEO));
        result=wi::atlas::ui::run(argc,argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr,"ATLAS error: %s\n",e.what());
        if (argc==1) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Atlas",e.what(),nullptr);
    }
    SDL_Quit();
    return result;
}
