#include "app.hpp"
#include <cstdio>
#include <stdexcept>

namespace wi::client {
void columnSmoke(SDL_Renderer* r,const Scene& base,const Art& art,bool restart) {
    Scene s(base.sim.world().map(),true);
    s.saveDirectory=base.saveDirectory/"column";
    s.resize(1280,720,1280,720,0);
    auto& team=*s.squad;
    Nanoseconds now=0;
    auto check=[](bool ok,const char* reason) {
        if (!ok) throw std::runtime_error(reason);
    };
    auto key=[&](SDL_Keycode k,SDL_Keymod mod=SDL_KMOD_NONE) {
        SDL_Event e{}; e.type=SDL_EVENT_KEY_DOWN; e.key.key=k;
        s.event(e,now,mod);
    };
    auto step=[&](unsigned ticks) {
        while (ticks--) { now+=StepClock::period; s.update(now); }
    };
    auto show=[&](const char* file) {
        draw(r,art,s);
        if (file) {
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(
                SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
            require(shot && SDL_SavePNG(shot.get(),file));
        }
        require(SDL_RenderPresent(r));
        s.presentedNow();
    };
    s.columnTrial(0);
    if (!restart) {
        show(nullptr);
        check(s.presented.images.size()==24,"Column spawn");
        const auto p=s.screen({27.5,10.5});
        for (auto type:{SDL_EVENT_MOUSE_BUTTON_DOWN,SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event e{}; e.type=type; e.button.button=SDL_BUTTON_LEFT;
            e.button.x=float(p.x); e.button.y=float(p.y);
            s.event(e,now,SDL_KMOD_NONE);
        }
        key(SDLK_2,SDL_KMOD_CTRL);
        check(team.selection()==ux::bit(23) && team.group(2)==ux::bit(23),"Pick unit 24");
        s.cursor={-1,-1};
        key(SDLK_X);
        step(58);
        now+=37'000'000; s.update(now);
        check(team.crossed()>0 && team.crossed()<24 && team.longestWait()>0,"Pass progress");
        show("column.png");
        key(SDLK_F6);
        check(!s.noticeError,"Column save");
        key(SDLK_F5);
        check(team.slots()==4,"Return to four");
    }
    key(SDLK_F9);
    check(!s.noticeError && s.roster==24 && team.slots()==24 && team.selection()==0xffffffu &&
          s.sim.world().tick()==58 && team.crossed() && team.longestWait(),"Column restore");
    s.notice.clear();
    s.update(now);
    show(restart?"column-restart.png":"column-restore.png");
    step(165);
    check(s.status=="ARRIVED" && team.crossed()==24 && !team.queued(),"Column arrival");
    key(SDLK_R); key(SDLK_A); key(SDLK_B,SDL_KMOD_SHIFT);
    step(270);
    check(s.status=="ARRIVED" && team.rover(0).at==beaconB && team.crossed()==24,"Column A then B");
    key(SDLK_F7); key(SDLK_C);
    step(375);
    check(team.infantry() && team.selection()==0xe00000u && team.crossed()==21 &&
          s.status=="ARRIVED" && team.rover(21).at==beaconB,"Column infantry split");
    std::puts("T03.7 SDL pick, groups, restart, queued beacons and infantry split passed");

    s.saveDirectory=base.saveDirectory/"barriers";
    const auto edit=[&](Cell cell) {
        const auto p=s.screen({cell.x+.5,cell.y+.5});
        SDL_Event ev{}; ev.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
        ev.button.button=SDL_BUTTON_RIGHT;
        ev.button.x=float(p.x); ev.button.y=float(p.y);
        s.event(ev,now,SDL_KMOD_CTRL);
    };
    if (!restart) {
        key(SDLK_Z); step(10); show(nullptr);
        check(s.fleet()->state()==traffic::State::held && team.slots()==4 &&
              s.fleet()->barriers().size()==2 && s.status=="HOLD","Barrier exercise");
        edit({4,5});
        check(s.noticeError && team.dispatch()->version()==2,"Occupied edit changed plan");
        edit({26,12});
        check(s.noticeError && team.dispatch()->version()==2,"Fog leaked through editing");
        s.notice.clear(); s.cursor={-1,-1};
        show("barrier.png");
        key(SDLK_F6);
        check(!s.noticeError,"Barrier save");
        key(SDLK_R);
        check(s.fleet()->barriers().empty(),"R retained barriers");
    }
    key(SDLK_F9);
    check(!s.noticeError && s.fleet()->barriers().size()==2 && team.dispatch()->version()==2 &&
          s.fleet()->state()==traffic::State::held,"Barrier restore");
    s.notice.clear(); s.update(now);
    show(restart?"barrier-restart.png":"barrier-restore.png");
    edit({13,8});
    check(!s.noticeError && s.fleet()->barriers().size()==1 && team.dispatch()->pending(),
          "Remove one barrier");
    step(25); s.cursor={-1,-1};
    check(s.fleet()->state()==traffic::State::moving && team.dispatch()->version()==3,
          "Detour not in motion");
    show(restart?"detour-restart.png":"barrier-route.png");
    step(180);
    check(s.fleet()->state()==traffic::State::ready && team.rover(0).at==beaconA &&
          !team.dispatch()->failed(),"Detour arrival");
    key(SDLK_BACKSPACE);
    check(s.fleet()->barriers().empty(),"Clear barriers");
    std::puts("T03 SDL barriers: rejected busy and fog, restart, detour and clear passed");
}
} // namespace wi::client
