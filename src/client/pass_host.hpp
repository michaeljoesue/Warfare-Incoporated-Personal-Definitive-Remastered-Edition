#pragma once
#include "art.hpp"
#include "pass_metrics.hpp"
#include <string>
#include <SDL3/SDL_main.h>
#include <cstdio>
#include <fstream>
#include <filesystem>

namespace wi::client {
template<class View>
int runPass(bool test,const char* title) {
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
        SDL_CreateWindow(title,1280,720,flags),SDL_DestroyWindow);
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
    PassMetrics metrics;
    while (view.running) {
        const auto start=SDL_GetTicksNS();
        SDL_Event e{};
        while (SDL_PollEvent(&e)) {
            if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN || e.type==SDL_EVENT_MOUSE_BUTTON_UP ||
                e.type==SDL_EVENT_MOUSE_WHEEL || e.type==SDL_EVENT_MOUSE_MOTION)
                require(SDL_ConvertEventToRenderCoordinates(r,&e));
            if (e.type==SDL_EVENT_KEY_DOWN && e.key.key==SDLK_O && !e.key.repeat) {
                std::string message=title;
                if (metrics.active()) {
                    if (metrics.finish()) {
                        const auto micros=[&](unsigned p) {return std::to_string(metrics.percentile(p)/1000);};
                        message+=" / P95 "+micros(95)+" us / P99 "+micros(99)+" us";
                    } else message+=" / FRAME LOG WRITE FAILED";
                } else {
                    const auto file=directory/("pass-"+std::to_string(start)+".csv");
                    message+=metrics.begin(file)?" / RECORDING - O TO FINISH":" / CANNOT CREATE FRAME LOG";
                }
                SDL_SetWindowTitle(w.get(),message.c_str());
                continue;
            }
            if (metrics.active() && (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN ||
                e.type==SDL_EVENT_KEY_DOWN || e.type==SDL_EVENT_MOUSE_WHEEL ||
                e.type==SDL_EVENT_MOUSE_MOTION)) metrics.input(SDL_GetTicksNS());
            view.event(e);
        }
        const auto now=SDL_GetTicksNS();
        view.update(now-previous);
        previous=now;
        const auto sim=metrics.active()?SDL_GetTicksNS():0;
        drawPass(r,art,view);
        const auto drawn=metrics.active()?SDL_GetTicksNS():0;
        require(SDL_RenderPresent(r));
        if (metrics.active()) metrics.record(view,"live",start,now,sim,drawn,SDL_GetTicksNS());
        if (!vsync) {
            const auto elapsed=SDL_GetTicksNS()-now;
            if (elapsed<8'333'333) SDL_DelayNS(8'333'333-elapsed);
        }
    }
    return 0;
}

template<class View>
int launchPass(int argc,char** argv,const char* title) {
#ifdef WI_WITH_SMOKE
    const bool test=argc==2 && std::string_view(argv[1])=="--smoke";
#else
    (void)argc; (void)argv;
    const bool test=false;
#endif
    int status=1;
    try {
        status=runPass<View>(test,title);
    } catch (const std::exception& ex) {
        std::fprintf(stderr,"%s error %s\n",title,ex.what());
        if (!test) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,title,ex.what(),nullptr);
    }
    SDL_Quit();
    return status;
}
} // namespace wi::client
