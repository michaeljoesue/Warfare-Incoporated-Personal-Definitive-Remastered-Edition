#include "watch_view.hpp"
#include "art.hpp"
#include <stdexcept>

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
}
}
