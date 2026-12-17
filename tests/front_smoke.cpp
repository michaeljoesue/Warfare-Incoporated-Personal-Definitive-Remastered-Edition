#include "front.hpp"
#include <cstdio>
#include <memory>
#include <stdexcept>
namespace wi::copper::ui {
namespace {
void check(bool ok,const char* reason) { if (!ok) throw std::runtime_error(reason); }
void key(Front& f,SDL_Keycode k,SDL_Keymod mod=SDL_KMOD_NONE) {
    SDL_Event e{}; e.type=SDL_EVENT_KEY_DOWN; e.key.key=k; e.key.mod=mod; f.event(e);
}
void click(Front& f,float u,float v,bool right=false) {
    SDL_Event e{}; e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button=right?SDL_BUTTON_RIGHT:SDL_BUTTON_LEFT;
    e.button.x=u; e.button.y=v; e.button.clicks=1; f.event(e);
    e.type=SDL_EVENT_MOUSE_BUTTON_UP; f.event(e);
}
void choose(Front& f,int i) { click(f,mx+32,my+i*pitch+20); }
void frame(Front& f,SDL_Renderer* r,SDL_Texture* t,const char* name) {
    const auto before=f.game;
    f.until=0;
    f.draw(r,t);
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> img(SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
    check(img && img->w==1440 && SDL_SavePNG(img.get(),name) && SDL_RenderPresent(r),"front screenshot");
    check(before==f.game,"drawing changed simulation");
}
void advance(Front& f,Word tick) {
    while (f.rate() && f.game.world.tick<tick) f.tick();
    check(f.game.world.tick==tick,"unexpected end");
}
}
void smoke(SDL_Renderer* r,SDL_Texture* t) {
    const auto root=std::filesystem::path("copper-trial-"+std::to_string(SDL_GetPerformanceCounter()));
    check(std::filesystem::create_directory(root),"isolated data");
    Front f(root);
    frame(f,r,t,"front-menu.png");
    choose(f,2); choose(f,1); choose(f,3);
    check(Front(root).prefs==f.prefs && f.prefs.contrast && f.prefs.alternate,"prefs");
    choose(f,1); choose(f,3);
    key(f,SDLK_ESCAPE);
    check(f.focus==2 && f.page==Page::home,"menu focus");
    choose(f,0); choose(f,1); choose(f,0); choose(f,2);
    check(f.page==Page::ridge && f.ridge.sim.scenario()==watch::Mode::passes,"T05 route");
    key(f,SDLK_ESCAPE); key(f,SDLK_ESCAPE); key(f,SDLK_ESCAPE);
    check(f.page==Page::play && f.focus==1,"back");
    choose(f,0); choose(f,0);
    check(f.page==Page::combat && !f.rate(),"setup");
    frame(f,r,t,"front-deploy.png");
    key(f,SDLK_C);
    for (int i:{0,2}) {
        const Cell p=f.game.world.units[i].at;
        click(f,x(p),y(p));
        check(f.game.selected==(1u<<i),"selection");
        click(f,x(pump[i/2]),y(pump[i/2]),true);
    }
    key(f,SDLK_1,SDL_KMOD_CTRL);
    key(f,SDLK_SPACE);
    advance(f,185);
    key(f,SDLK_F6);
    check(f.note.starts_with("SAVED"),"first save");
    advance(f,404);
    key(f,SDLK_ESCAPE);
    choose(f,1); choose(f,0);
    check(f.page==Page::pause,"save and pause");
    const auto state=f.game;
    Front resumed(root);
    choose(resumed,1);
    frame(resumed,r,t,"front-slots.png");
    choose(resumed,3); choose(resumed,0);
    check(resumed.game.world.tick==185 && resumed.paused,"preview backup");
    key(resumed,SDLK_F9);
    check(resumed.game==state && resumed.paused,"resume current");
    key(resumed,SDLK_A); key(resumed,SDLK_1);
    check(resumed.game.selected==4,"recall");
    key(resumed,SDLK_SPACE);
    advance(resumed,540);
    for (Word i=540;i<5000 && resumed.page==Page::combat;i+=180) {
        key(resumed,SDLK_A); key(resumed,SDLK_F);
        for (int n=0;n<180 && resumed.rate();++n) {
            resumed.tick();
            if (resumed.game.world.tick==840) frame(resumed,r,t,"front-crossing.png");
        }
    }
    check(resumed.game.world.result==Result::victory && resumed.page==Page::finished,"victory");
    frame(resumed,r,t,"front-win.png");
    const auto victory=resumed.game;
    choose(resumed,1);
    for (int n=0;n<5000 && resumed.tape;++n) resumed.tick();
    check(!resumed.tape && resumed.note=="REPLAY VERIFIED" && resumed.game==victory,"F5 replay");
    choose(resumed,0);
    check(resumed.game.world.tick==0 && resumed.paused && resumed.game.orders.empty(),"restart");
    key(resumed,SDLK_SPACE);
    for (int n=0;n<5000 && resumed.rate();++n) resumed.tick();
    check(resumed.game.world.result==Result::defeat,"defeat");
    choose(resumed,2); choose(resumed,3); choose(resumed,0);
    check(!resumed.running,"quit");
    for (auto file:{"front.ini","crossing-1.sav","crossing-1.sav.bak"}) std::filesystem::remove(root/file);
    std::filesystem::remove(root);
    std::printf("COPPER UI play=ok prefs=ok groups=ok backup=ok reload=ok win=%u replay=ok loss=ok quit=ok\n",victory.world.tick);
}
}
