#include "p2_view.hpp"
#include <SDL3/SDL_main.h>
#include <cstdio>
#include <fstream>
#include <filesystem>

namespace wi::client::pass {
#ifdef WI_WITH_SMOKE
void smoke(SDL_Renderer* r,const Art& art,View& view);
#endif

int run(bool test) {
    require(SDL_Init(SDL_INIT_VIDEO));
    const char* path=SDL_GetBasePath();
    require(path!=nullptr);
    const std::string_view utf8(path);
    const auto directory=std::filesystem::path(std::u8string(utf8.begin(),utf8.end()));
    std::ifstream input(directory/"P2.map");
    if (!input) throw std::runtime_error("P2.map missing. Extract the entire trial folder.");
    Grid map(input);
    View view(map);
    const SDL_WindowFlags flags=test?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY;
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> w(
        SDL_CreateWindow("WI / Needle Pass - 500 units",1280,720,flags),SDL_DestroyWindow);
    require(bool(w));
    if (!test) require(SDL_SetWindowMinimumSize(w.get(),800,450));
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(w.get(),test?"software":nullptr),SDL_DestroyRenderer);
    auto* r=renderer.get();
    require(r && SDL_SetRenderLogicalPresentation(r,1280,720,SDL_LOGICAL_PRESENTATION_LETTERBOX));
    Art art(r,map);
#ifdef WI_WITH_SMOKE
    if (test) {
        smoke(r,art,view);
        return 0;
    }
#endif
    const bool vsync=SDL_SetRenderVSync(r,1);
    auto previous=SDL_GetTicksNS();
    while (view.running) {
        SDL_Event e{};
        while (SDL_PollEvent(&e)) {
            if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN || e.type==SDL_EVENT_MOUSE_BUTTON_UP ||
                e.type==SDL_EVENT_MOUSE_WHEEL || e.type==SDL_EVENT_MOUSE_MOTION)
                require(SDL_ConvertEventToRenderCoordinates(r,&e));
            view.event(e);
        }
        const auto now=SDL_GetTicksNS();
        view.update(now-previous);
        previous=now;
        drawPass(r,art,view);
        require(SDL_RenderPresent(r));
        if (!vsync) {
            const auto elapsed=SDL_GetTicksNS()-now;
            if (elapsed<8'333'333) SDL_DelayNS(8'333'333-elapsed);
        }
    }
    return 0;
}
} // namespace wi::client::pass

int main(int argc,char** argv) {
#ifdef WI_WITH_SMOKE
    const bool test=argc==2 && std::string_view(argv[1])=="--smoke";
#else
    (void)argc; (void)argv;
    const bool test=false;
#endif
    int status=1;
    try {
        status=wi::client::pass::run(test);
    } catch (const std::exception& ex) {
        std::fprintf(stderr,"P2 error %s\n",ex.what());
        if (!test) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Needle Pass",ex.what(),nullptr);
    }
    SDL_Quit();
    return status;
}
