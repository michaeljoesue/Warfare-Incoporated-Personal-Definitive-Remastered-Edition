#include "watch_view.hpp"
#include "art.hpp"
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string_view>

namespace wi::watch::ui {
namespace {
bool checkpoint(Match& match,bool writing,const std::string& testDirectory) {
    try {
        std::string path=testDirectory;
        if (path.empty()) {
            std::unique_ptr<char,decltype(&SDL_free)> dir(SDL_GetPrefPath("WI","Ridgewatch"),SDL_free);
            if (!dir) return false;
            path=dir.get();
        }
        const auto root=std::filesystem::path(std::u8string(path.begin(),path.end()));
        const auto file=root/"ridge.sav",tmp=root/"ridge.tmp";
        if (writing) {
            auto bytes=match.save();
            if (bytes.empty()) return false;
            std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
            out<<bytes;
            out.close();
            if (!out) return false;
            std::filesystem::rename(tmp,file);
            return true;
        }
        if (std::filesystem::file_size(file)>524288) return false;
        std::ifstream in(file,std::ios::binary);
        if (!in) return false;
        const std::string bytes{std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
        return match.restore(bytes);
    } catch (const std::exception&) { return false; }
}
}

int Frame::pick(float u,float v) const {
    for (int j=size-1;j>=0;--j) {
        const auto& p=marks[j];
        if (std::abs(u-p.x)<=17 && v>=p.y-38 && v<=p.y+8) return p.id;
    }
    return -1;
}
void View::tell(const std::string& s) {
    status=s;
    expires=SDL_GetTicks()+1800;
}
void View::reset(Mode m,unsigned seed) {
    original.reset();
    cursor=0;
    reviewFailed=false;
    showLog=false;
    teams={1,2,4};
    sim=Match(m,seed);
    paused=true;
    speed=1;
    selected=squad;
    shown={};
    expires=0;
    dragging=false;
}
void View::pump() {
    if (!original) return;
    const auto& tape=original->commands();
    while (cursor<tape.size() && tape[cursor].tick==sim.clock())
        if (!sim.send(tape[cursor++].command)) { reviewFailed=true; break; }
    if (reviewFailed || sim.clock()>=original->clock() || sim.outcome()!=Outcome::active) {
        reviewFailed=reviewFailed || sim!=*original;
        sim=std::move(*original);
        original.reset();
        selected=sim.living();
        shown={};
        tell(reviewFailed?"REPLAY MISMATCH":"REPLAY VERIFIED   /   BACK TO LIVE");
        paused=true;
    }
}
void View::replay() {
    if (original) {
        sim=std::move(*original);
        original.reset();
        paused=true;
        tell("BACK TO LIVE");
    } else {
        if (!sim.clock()) { tell("START THE MISSION FIRST"); return; }
        original=std::move(sim);
        sim=Match(original->scenario(),original->seed());
        cursor=0;
        reviewFailed=false;
        paused=false;
        tell("REPLAY   /   F5 TO RETURN");
        pump();
    }
    dragging=false;
    shown={};
    selected=sim.living();
}
void View::tick() {
    sim.tick();
    pump();
    selected&=sim.living();
}
void View::select(int i,bool add) {
    if (i<0 || i>=guards || !sim.unit(i).alive()) return;
    selected=add?selected^(1u<<i):1u<<i;
}
void View::action(int i) {
    if (i==3 && sim.scenario()==Mode::passes) { showLog=!showLog; return; }
    if (original || sim.outcome()!=Outcome::active) return;
    if (i==0) {
        selected=sim.living();
        tell(sim.send({Verb::move,selected,line})?"SQUAD TO DEFENSE LINE":"NO GUARDS LEFT");
    } else if (i==1 || i==2) {
        if (sim.send({i==1?Verb::hold:Verb::retreat,selected}))
            tell(i==1?"HOLD AFTER CURRENT STEP":"FALL BACK TO START");
        else tell("SELECT A GUARD FIRST");
    } else if (i==3 && sim.rules().hold) {
        if (sim.connected()) { tell("BEACON ALREADY LINKED"); return; }
        const unsigned living=sim.living();
        const unsigned scout=(living&2u)?2u:living&(~living+1u);
        if (sim.send({Verb::move,scout,outpost})) {
            selected=scout;
            tell("SCOUT TO BEACON   /   HOLD FOR 3 SECONDS");
        } else tell("NO GUARDS LEFT");
    } else if (i==3) {
        if (sim.scenario()!=Mode::manual) tell("F2 ENABLES MANUAL SWITCH");
        else if (sim.send({Verb::toggle})) tell(paused?"SWITCH QUEUED   /   SPACE TO RUN":"SWITCH QUEUED");
        else tell("SWITCH ALREADY QUEUED");
    }
}
Command View::context(float u,float v) const {
    const int id=shown.pick(u,v);
    if (id>=guards && sim.spotted(Side::west,id)) return {Verb::attack,selected,{},id};
    return {Verb::move,selected,tileAt(u,v)};
}

void View::event(const SDL_Event& e) {
    if (e.type==SDL_EVENT_QUIT) running=false;
    if (e.type==SDL_EVENT_WINDOW_RESIZED || e.type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        shown={}; dragging=false;
    }
    if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) { paused=true; dragging=false; }
    if (e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        const auto k=e.key.key;
        if (k==SDLK_ESCAPE) running=false;
        if (k==SDLK_F1 || k==SDLK_F2) reset(k==SDLK_F1?Mode::delivery:Mode::manual,sim.seed());
        if (k==SDLK_F3 || k==SDLK_F4) reset(k==SDLK_F3?Mode::passes:Mode::beacon,sim.seed());
        if (k==SDLK_F5) { replay(); return; }
        if (k==SDLK_R) reset(sim.scenario(),sim.seed());
        if (k==SDLK_N) reset(sim.scenario(),sim.seed()%100+1);
        if (k==SDLK_SPACE && sim.outcome()==Outcome::active) paused=!paused;
        if (k==SDLK_TAB) speed=speed==4?1:speed*2;
        if (k==SDLK_M) showLog=!showLog;
        if (k==SDLK_A) selected=sim.living();
        if (k>=SDLK_1 && k<=SDLK_3) {
            const auto n=k-SDLK_1;
            if (e.key.mod&SDL_KMOD_CTRL) {
                teams[n]=selected;
                tell("GROUP "+std::to_string(n+1)+" SET");
            } else {
                const unsigned group=teams[n]&sim.living();
                selected=(e.key.mod&SDL_KMOD_SHIFT)?selected^group:group;
            }
        }
        if (original) return;
        if (k==SDLK_B && sim.rules().hold) action(3);
        if (k==SDLK_D) action(0);
        if (k==SDLK_S) action(1);
        if (k==SDLK_X) action(2);
        if (k==SDLK_G && sim.scenario()==Mode::manual) action(3);
        if (k==SDLK_F6) tell(checkpoint(sim,true,testDirectory)?"CHECKPOINT SAVED":"SAVE FAILED OR LIMIT REACHED");
        if (k==SDLK_F9) {
            if (checkpoint(sim,false,testDirectory)) {
                shown={}; teams={1,2,4}; selected=sim.living(); paused=true; dragging=false;
                tell("CHECKPOINT LOADED   /   SPACE TO RESUME");
            } else tell("NO VALID CHECKPOINT");
        }
    }
    if (e.type==SDL_EVENT_MOUSE_MOTION) mouse={e.motion.x,e.motion.y};
    if (e.type!=SDL_EVENT_MOUSE_BUTTON_DOWN && e.type!=SDL_EVENT_MOUSE_BUTTON_UP) return;
    const float u=e.button.x,v=e.button.y;
    mouse={u,v};
    if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN) {
        if (e.button.button==SDL_BUTTON_RIGHT) {
            dragging=false;
            if (original || !field(u,v) || sim.outcome()!=Outcome::active) return;
            const int old=shown.pick(u,v);
            if (old>=guards && !sim.spotted(Side::west,old)) { tell("CONTACT LOST"); return; }
            const auto cmd=context(u,v);
            if (!sim.send(cmd)) tell(!selected?"SELECT A GUARD FIRST":"INVALID DESTINATION OR TARGET");
            else tell(cmd.verb==Verb::attack?"FOCUS FIRE":"MOVE ORDERED");
        }
        if (e.button.button!=SDL_BUTTON_LEFT) return;
        additive=(SDL_GetModState()&SDL_KMOD_SHIFT)!=0;
        if (field(u,v)) { dragging=true; press=mouse; }
        else if (u>=1106 && u<1404 && v>=183 && v<183+3*68) select(int((v-183)/68),additive);
        else if (u>=36 && u<1084 && v>=728 && v<784) action(int((u-36)/262));
        else if (u>=1106 && u<1404 && v>=728 && v<784) {
            if (sim.outcome()!=Outcome::active) reset(sim.scenario(),sim.seed());
            else paused=!paused;
        }
    } else if (dragging && e.button.button==SDL_BUTTON_LEFT) {
        dragging=false;
        if (std::hypot(press.x-u,press.y-v)<5) {
            const int i=shown.pick(press.x,press.y);
            if (i<0 && !additive) selected=0;
            else select(i,additive);
            return;
        }
        if (!additive) selected=0;
        for (int i=0;i<shown.size;++i) {
            const auto& p=shown.marks[i];
            if (p.id<guards && p.x>=std::min(press.x,u) && p.x<=std::max(press.x,u) &&
                p.y-14>=std::min(press.y,v) && p.y-14<=std::max(press.y,v)) selected|=1u<<p.id;
        }
        selected&=sim.living();
    }
}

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

#ifndef WI_EMBED_WATCH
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
#endif
