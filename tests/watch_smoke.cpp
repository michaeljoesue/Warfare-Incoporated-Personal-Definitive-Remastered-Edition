#include "watch_view.hpp"
#include "art.hpp"
#include <stdexcept>
#include <filesystem>
#include <cstdio>

namespace wi::watch::ui {
namespace {
void expect(bool ok,const char* reason) { if (!ok) throw std::runtime_error(reason); }
void press(View& v,SDL_Keycode key) {
    SDL_Event event{};
    event.type=SDL_EVENT_KEY_DOWN;
    event.key.key=key;
    v.event(event);
}
void mouse(View& v,Uint32 type,Uint8 which,float u,float b) {
    SDL_Event event{};
    event.type=type;
    event.button.button=which;
    event.button.x=u;
    event.button.y=b;
    v.event(event);
}
void click(View& v,Uint8 which,float u,float b) {
    mouse(v,SDL_EVENT_MOUSE_BUTTON_DOWN,which,u,b);
    mouse(v,SDL_EVENT_MOUSE_BUTTON_UP,which,u,b);
}
void frame(SDL_Renderer* r,SDL_Texture* t,View& v,const char* path=nullptr) {
    v.expires=0;
    const auto before=v.sim;
    v.shown=draw(r,t,v);
    if (path) {
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        expect(image && image->w==screenW && image->h==screenH && SDL_SavePNG(image.get(),path),"watch readback");
    }
    expect(SDL_RenderPresent(r) && v.sim==before,"drawing advanced combat");
}
void advance(View& v,Step tick) {
    while (!v.paused && v.sim.clock()<tick && v.sim.outcome()==Outcome::active) v.tick();
    expect(v.sim.clock()==tick,"unexpected stop");
}
}

void smoke(SDL_Renderer* r,SDL_Texture* t) {
    View v;
    expect(v.sim.scenario()==Mode::passes,"default operation");
    press(v,SDLK_F1);
    frame(r,t,v);
    expect(v.paused && v.shown.size==3 && v.selected==squad,"startup");
    click(v,SDL_BUTTON_LEFT,x({1,2}),y({1,2})-13);
    expect(v.selected==1,"pick guard");
    click(v,SDL_BUTTON_RIGHT,x({17,6}),y({17,6}));
    expect(v.sim.commands().empty(),"move into rock");
    click(v,SDL_BUTTON_RIGHT,x(line),y(line));
    expect(v.sim.unit(0).goal==line && !v.sim.clock(),"paused move");
    mouse(v,SDL_EVENT_MOUSE_BUTTON_DOWN,SDL_BUTTON_LEFT,left+8,top+12);
    mouse(v,SDL_EVENT_MOUSE_BUTTON_UP,SDL_BUTTON_LEFT,left+120,bottom-8);
    expect(v.selected==squad,"box select");
    press(v,SDLK_F2);
    press(v,SDLK_SPACE);
    advance(v,400);
    expect(!v.sim.enabled() && !v.sim.firstDecision(),"manual off");
    click(v,SDL_BUTTON_LEFT,930,746);
    advance(v,403);
    expect(v.sim.wave()==1 && v.sim.firstDecision()==402,"manual edge");
    frame(r,t,v);
    for (int i=0;i<v.shown.size;++i) {
        const auto p=v.shown.marks[i];
        if (p.id==guards) click(v,SDL_BUTTON_RIGHT,p.x,p.y-13);
    }
    expect(v.sim.unit(0).target==guards,"target selection");
    press(v,SDLK_X);
    expect(v.sim.unit(0).order==Verb::retreat,"retreat");
    press(v,SDLK_F1);
    click(v,SDL_BUTTON_LEFT,120,743);
    click(v,SDL_BUTTON_LEFT,1262,754);
    advance(v,339);
    frame(r,t,v,"watch-wave.png");
    expect(v.shown.size==6 && v.sim.wave()==1 && v.sim.unit(0).at==line,"defense line");
    while (v.sim.clock()<750 && v.sim.outcome()==Outcome::active && !v.sim.unit(0).flashed) v.tick();
    expect(v.sim.unit(0).flashed>0,"no combat");
    frame(r,t,v,"watch-contact.png");
    while (v.sim.clock()<2500 && v.sim.outcome()==Outcome::active) v.tick();
    expect(v.sim.outcome()==Outcome::won,"missing victory");
    frame(r,t,v,"watch-victory.png");
    press(v,SDLK_R);
    press(v,SDLK_SPACE);
    while (v.sim.clock()<2500 && v.sim.outcome()==Outcome::active) v.tick();
    expect(v.sim.outcome()==Outcome::lost,"missing defeat");
    frame(r,t,v);
    press(v,SDLK_N);
    expect(v.sim.seed()==2 && v.paused && v.sim.log().empty() && !v.shown.size,"reset");

    // Use an isolated directory rather than a personal save slot even when
    // a developer invokes the executable's --smoke mode outside the build.
    v.testDirectory="watch-smoke-"+std::to_string(SDL_GetPerformanceCounter());
    expect(std::filesystem::create_directory(v.testDirectory),"isolated save folder");
    v.reset(Mode::delivery,1);
    press(v,SDLK_F3);
    press(v,SDLK_D);
    press(v,SDLK_SPACE);
    advance(v,730);
    frame(r,t,v,"watch-fog.png");
    const auto hidden=v.sim.unit(guards).at;
    expect(v.sim.enemies()==3 && !v.sim.intel().contacts && v.shown.size==3 &&
           v.shown.pick(x(hidden),y(hidden))==-1 && v.context(x(hidden),y(hidden)).verb==Verb::move,
           "hidden pick or radar contact");
    const auto before=v.sim.commands().size();
    click(v,SDL_BUTTON_RIGHT,1180,604);
    expect(v.sim.commands().size()==before,"radar click passed through");
    press(v,SDLK_M);
    expect(v.showLog,"log toggle");
    press(v,SDLK_M);
    press(v,SDLK_F6);
    expect(v.status=="CHECKPOINT SAVED","F6");
    while (!v.sim.intel().contacts && v.sim.clock()<1100) v.tick();
    frame(r,t,v,"watch-radar.png");
    expect(v.shown.size>guards,"missing enemy");
    for (int j=0;j<v.shown.size;++j) {
        const auto& mark=v.shown.marks[j];
        if (mark.id<guards) continue;
        click(v,SDL_BUTTON_RIGHT,mark.x,mark.y-13);
        expect(v.sim.unit(0).target==mark.id,"visible focus");
        break;
    }
    press(v,SDLK_F9);
    expect(v.paused && v.sim.clock()==730 && !v.shown.size && v.status=="CHECKPOINT LOADED   /   SPACE TO RESUME","F9");
    press(v,SDLK_SPACE);
    advance(v,1440);
    press(v,SDLK_F6);
    expect(v.status=="CHECKPOINT SAVED","replace save");
    press(v,SDLK_F4);
    press(v,SDLK_D);
    press(v,SDLK_B);
    press(v,SDLK_SPACE);
    advance(v,255);
    frame(r,t,v,"watch-beacon.png");
    expect(!v.sim.connected() && v.sim.progress()>0,"uplink pending");
    press(v,SDLK_F5);
    advance(v,55);
    press(v,SDLK_X);
    expect(v.original && v.sim.commands().size()==2,"replay accepted order");
    press(v,SDLK_F5);
    expect(!v.original && v.paused && v.sim.clock()==255,"early exit replay");
    press(v,SDLK_SPACE);
    advance(v,360);
    expect(v.sim.connected(),"capture");
    advance(v,880);
    frame(r,t,v,"watch-uplink.png");
    while (v.sim.clock()<4200 && v.sim.outcome()==Outcome::active) v.tick();
    expect(v.sim.outcome()==Outcome::won,"beacon win");
    const auto won=v.sim;
    press(v,SDLK_F5);
    while (v.original && v.sim.clock()<4200) v.tick();
    expect(!v.original && v.paused && !v.reviewFailed && v.sim==won,"replay failed");
    press(v,SDLK_F9);
    expect(v.paused && v.sim.scenario()==Mode::passes && v.sim.clock()==1440,"reload other mission");
    press(v,SDLK_F4);
    press(v,SDLK_D);
    press(v,SDLK_SPACE);
    advance(v,1080);
    expect(v.sim.timedOut() && v.sim.outcome()==Outcome::lost,"beacon timeout");
    frame(r,t,v,"watch-timeout.png");
    press(v,SDLK_R);
    press(v,SDLK_A);
    SDL_Event bind{};
    bind.type=SDL_EVENT_KEY_DOWN;
    bind.key.key=SDLK_2;
    bind.key.mod=SDL_KMOD_CTRL;
    v.event(bind);
    press(v,SDLK_1);
    expect(v.selected==1,"single soldier");
    press(v,SDLK_2);
    expect(v.selected==squad,"team binding");
    std::filesystem::remove(std::filesystem::path(v.testDirectory)/"ridge.sav");
    std::filesystem::remove(v.testDirectory);
    std::printf("FRONT UI fog=ok radar=ok select=ok save=ok playback=ok timeout=ok teams=ok\n");
}
}
