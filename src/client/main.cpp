#include "app.hpp"
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <fstream>
#include <string>

namespace wi::client {
namespace {
void resize(SDL_Window* w, SDL_Renderer* r, Scene& scene, Nanoseconds now) {
    int lw = 0, lh = 0, pw = 0, ph = 0;
    require(SDL_GetWindowSize(w,&lw,&lh) && SDL_GetRenderOutputSize(r,&pw,&ph));
    scene.resize(lw,lh,pw,ph,now);
}

class FrameLog {
public:
    void toggle(SDL_Window* window, const std::filesystem::path& directory) {
        if (out.is_open()) {
            out.close();
            SDL_SetWindowTitle(window,"WI / T01 - Canyon Pass");
            return;
        }
        const auto path = directory / ("frames-" + std::to_string(SDL_GetTicksNS()) + ".csv");
        out.open(path);
        if (!out) {
            SDL_SetWindowTitle(window,"WI / Cannot create frame log in game folder");
            return;
        }
        out << "frame,interval_ns,simulation_ns,texture_setup_ns,draw_ns,present_ns,steps,pending,tick,alpha\n";
        SDL_SetWindowTitle(window,"WI / T01 - Recording frame times [F3 to finish]");
    }
    void write(Nanoseconds start, Nanoseconds last, Nanoseconds sim, Nanoseconds setup,
               Nanoseconds drawn, Nanoseconds end, FrameStep info, unsigned long long tick) {
        if (out.is_open()) {
            out << serial++ << ',' << start-last << ',' << sim-start << ',' << setup-sim
                << ',' << drawn-setup << ',' << end-drawn << ',' << info.steps << ','
                << info.pending << ',' << tick << ',' << info.alpha << '\n';
        }
    }
private:
    std::ofstream out;
    unsigned long long serial = 0;
};
} // namespace

void play(SDL_Window* w, SDL_Renderer* r, Scene& scene, Art& art,
          const std::filesystem::path& directory, unsigned frameLimit) {
    const bool vsync = SDL_SetRenderVSync(r,1);
    FrameLog log;
    auto last = SDL_GetTicksNS();
    resize(w,r,scene,last);
    while (scene.running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            const auto now = SDL_GetTicksNS();
            switch (e.type) {
            case SDL_EVENT_WINDOW_RESIZED:
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
            case SDL_EVENT_WINDOW_RESTORED:
                resize(w,r,scene,now);
                break;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.key == SDLK_F3 && !e.key.repeat && scene.focused)
                    log.toggle(w,directory);
                break;
            case SDL_EVENT_RENDER_DEVICE_LOST:
                throw std::runtime_error("The rendering device is no longer available");
            default: break;
            }
            scene.event(e,now,SDL_GetModState());
        }
        if (!scene.running) break;
        const auto start = SDL_GetTicksNS();
        if (!scene.valid || scene.minimized) {
            scene.sim.clock.rebase(start);
            last = start;
            SDL_Delay(25);
            continue;
        }
        const auto f = scene.update(start);
        const auto sim = SDL_GetTicksNS();
        if (scene.rebuild) { art = Art(r,scene.sim.world().map()); scene.rebuild = false; }
        const auto setup = SDL_GetTicksNS();
        draw(r,art,scene);
        const auto drawn = SDL_GetTicksNS();
        require(SDL_RenderPresent(r));
        const auto end = SDL_GetTicksNS();
        log.write(start,last,sim,setup,drawn,end,f,scene.sim.world().tick());
        last = start;
        if (frameLimit && --frameLimit == 0) break;
        if (!scene.focused) SDL_Delay(30);
        else if (!vsync && end-start < 6'000'000) SDL_DelayNS(6'000'000-(end-start));
    }
}

int run(bool test) {
    require(SDL_Init(SDL_INIT_VIDEO));
    const char* base = SDL_GetBasePath();
    require(base != nullptr);
    const std::string_view utf8(base);
    const std::filesystem::path directory(std::u8string(utf8.begin(),utf8.end()));
    std::ifstream input(directory / "T01.map");
    if (!input) throw std::runtime_error("T01.map is missing. Extract all files before starting.");
    Scene scene{Grid(input)};
    const SDL_WindowFlags flags = test ? SDL_WINDOW_HIDDEN
        : (SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("WI / T01 - Canyon Pass",1280,720,flags),SDL_DestroyWindow);
    require(bool(window));
    if (!test) require(SDL_SetWindowMinimumSize(window.get(),800,450));
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(),test ? "software" : nullptr),SDL_DestroyRenderer);
    require(bool(renderer));
    Art art(renderer.get(),scene.sim.world().map());
#ifdef WI_WITH_SMOKE
    if (test) {
        const int rc = smoke(renderer.get(),scene,art);
        if (rc != 0) return rc;
        // Also exercise the normal event pump and presentation path for three frames.
        scene.running = true;
        SDL_Event record{};
        record.type = SDL_EVENT_KEY_DOWN;
        record.key.key = SDLK_F3;
        require(SDL_PushEvent(&record));
        play(window.get(),renderer.get(),scene,art,std::filesystem::current_path(),3);
        return 0;
    }
#endif
    play(window.get(),renderer.get(),scene,art,directory);
    return 0;
}
} // namespace wi::client

int main(int argc, char** argv) {
#ifdef WI_WITH_SMOKE
    const bool test = argc == 2 && std::string_view(argv[1]) == "--smoke";
#else
    const bool test = false;
#endif
    int status = 1;
    try {
        status = wi::client::run(test);
    } catch (const std::exception& ex) {
        std::fprintf(stderr,"Canyon Pass: %s\n",ex.what());
        if (!test) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Canyon Pass",ex.what(),nullptr);
    }
    SDL_Quit();
    return status;
}
