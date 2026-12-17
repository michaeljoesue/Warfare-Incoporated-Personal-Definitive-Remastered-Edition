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
            SDL_SetWindowTitle(window,"WI / Field trials");
            return;
        }
        const auto path = directory / ("frames-" + std::to_string(SDL_GetTicksNS()) + ".csv");
        out.open(path);
        if (!out) {
            SDL_SetWindowTitle(window,"WI / Cannot create frame log in game folder");
            return;
        }
        out << "frame,interval_ns,simulation_ns,texture_setup_ns,draw_ns,present_ns,steps,pending,tick,alpha,request,gate_version,planning,plan_budget,frame_nodes,request_nodes,plan_slices,local_plan,affected_mask,reforecasts,units,passed,queued,max_wait\n";
        SDL_SetWindowTitle(window,"WI / Recording frame times [F3 to finish]");
    }
    void write(Nanoseconds start, Nanoseconds last, Nanoseconds sim, Nanoseconds setup,
               Nanoseconds drawn, Nanoseconds end, FrameStep info, const Scene& scene) {
        if (out.is_open()) {
            out << serial++ << ',' << start-last << ',' << sim-start << ',' << setup-sim
                << ',' << drawn-setup << ',' << end-drawn << ',' << info.steps << ','
                << info.pending << ',' << scene.sim.world().tick() << ',' << info.alpha;
            if (const auto* work=scene.squad?scene.squad->dispatch():nullptr)
                out << ',' << work->serial() << ',' << work->version() << ',' << work->pending()
                    << ',' << scene.squad->budget() << ',' << scene.squad->frameNodes()
                    << ',' << work->expanded() << ',' << work->slices()
                    << ',' << work->rolling() << ',' << work->affected() << ',' << work->retries();
            else out << ",0,0,0,0,0,0,0,0,0,0";
            if (scene.squad) {
                const auto& team=*scene.squad;
                out << ',' << team.slots() << ',' << team.crossed() << ',' << team.queued()
                    << ',' << team.longestWait();
            } else out << ",0,0,0,0";
            out << '\n';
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
    struct Cursors {
        SDL_Cursor* cross = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
        SDL_Cursor* point = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
        SDL_Cursor* move = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE);
        SDL_Cursor* blocked = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NOT_ALLOWED);
        void update(const Scene& s) const {
            auto* c = SDL_GetDefaultCursor();
            if (s.dragging) c = move;
            else if (s.over(sendA) || s.over(sendB) || s.over(homeButton) || s.over(stopButton) ||
                     s.over(radar) || s.presented.pick(s.cursor)) c = point;
            else if (auto cell = viewport::pick(s.view,s.cursor)) {
                const bool unknown = s.squad && s.squad->light(*cell)==ux::Light::unknown;
                const auto& grid=s.fleet()?s.fleet()->navigation():s.sim.world().map();
                c = (unknown || grid.passable(*cell)) ? cross : blocked;
            }
            if (c && SDL_GetCursor()!=c) SDL_SetCursor(c);
        }
        ~Cursors() {
            if (auto* c = SDL_GetDefaultCursor()) SDL_SetCursor(c);
            for (auto* c : {cross,point,move,blocked}) if (c) SDL_DestroyCursor(c);
        }
    } cursors;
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
            scene.event(e,now,e.type==SDL_EVENT_KEY_DOWN ? e.key.mod : SDL_GetModState());
            if (e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat && scene.fleet() &&
                (e.key.key==SDLK_F6 || e.key.key==SDLK_F9))
                scene.sim.clock.rebase(SDL_GetTicksNS());
            if (!scene.running) break;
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
        scene.presentedNow();
        cursors.update(scene);
        const auto end = SDL_GetTicksNS();
        log.write(start,last,sim,setup,drawn,end,f,scene);
        last = start;
        if (frameLimit && --frameLimit == 0) break;
        if (!scene.focused) SDL_Delay(30);
        else if (!vsync && end-start < 6'000'000) SDL_DelayNS(6'000'000-(end-start));
    }
}

std::filesystem::path trialDirectory() {
    const char* local=SDL_getenv("LOCALAPPDATA");
    if (!local || !*local) return {};
    const std::string_view path(local);
    return std::filesystem::path(std::u8string(path.begin(),path.end()))/"WIEngine"/"T03.30";
}

int run(bool test,bool resume) {
    require(SDL_Init(SDL_INIT_VIDEO));
    const char* base = SDL_GetBasePath();
    require(base != nullptr);
    const std::string_view utf8(base);
    const std::filesystem::path directory(std::u8string(utf8.begin(),utf8.end()));
    const SDL_WindowFlags flags = test ? SDL_WINDOW_HIDDEN
        : (SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("WI / T01 - Canyon Pass",1280,720,flags),SDL_DestroyWindow);
    require(bool(window));
    if (!test) require(SDL_SetWindowMinimumSize(window.get(),800,450));
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(),test ? "software" : nullptr),SDL_DestroyRenderer);
    require(bool(renderer));
    bool multi = !test || resume;
    for (;;) {
        const auto file = multi ? "UX01.map" : "T01.map";
        std::ifstream input(directory / file);
        if (!input) throw std::runtime_error(std::string(file)+" missing. Extract the full trial folder.");
        Scene scene{Grid(input),multi};
        if (multi) scene.saveDirectory=test?std::filesystem::current_path()/"test-save":trialDirectory();
        if (multi && !test) scene.columnTrial(SDL_GetTicksNS());
        SDL_SetWindowTitle(window.get(),multi?"WI / Relay Pass - T03.30 Movement Trial":"WI / T01 - Canyon Pass");
        Art art(renderer.get(),scene.sim.world().map());
#ifdef WI_WITH_SMOKE
        if (test) {
            if (multi) columnSmoke(renderer.get(),scene,art,resume);
            if (multi) infantrySmoke(renderer.get(),scene,art,resume);
            if (resume) return resumeSmoke(renderer.get(),scene,art);
            if (multi) {
                const int rc=squadSmoke(renderer.get(),scene,art);
                if (rc!=0) return rc;
                SDL_Event capture{};
                capture.type=SDL_EVENT_KEY_DOWN;
                capture.key.key=SDLK_F3;
                require(SDL_PushEvent(&capture));
                play(window.get(),renderer.get(),scene,art,std::filesystem::current_path(),3);
                return 0;
            }
            const int rc = smoke(renderer.get(),scene,art);
            if (rc != 0) return rc;
            scene.running = true;
            SDL_Event record{};
            record.type = SDL_EVENT_KEY_DOWN;
            record.key.key = SDLK_F3;
            require(SDL_PushEvent(&record));
            play(window.get(),renderer.get(),scene,art,std::filesystem::current_path(),3);
            SDL_Event swap{};
            swap.type = SDL_EVENT_KEY_DOWN;
            swap.key.key = SDLK_F2;
            scene.event(swap,SDL_GetTicksNS(),SDL_KMOD_NONE);
            if (!scene.switching) throw std::runtime_error("F2 mode switch failed");
        } else
#endif
        {
            play(window.get(),renderer.get(),scene,art,directory);
        }
        if (!scene.switching) return 0;
        multi = !multi;
    }
}
} // namespace wi::client

int main(int argc, char** argv) {
#ifdef WI_WITH_SMOKE
    const bool resume=argc==2 && std::string_view(argv[1])=="--resume-smoke";
    const bool test = resume || (argc == 2 && std::string_view(argv[1]) == "--smoke");
#else
    const bool test = false, resume=false;
#endif
    int status = 1;
    try {
        status = wi::client::run(test,resume);
    } catch (const std::exception& ex) {
        std::fprintf(stderr,"Canyon Pass: %s\n",ex.what());
        if (!test) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Canyon Pass",ex.what(),nullptr);
    }
    SDL_Quit();
    return status;
}
