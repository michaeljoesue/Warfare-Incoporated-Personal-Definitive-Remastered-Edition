#include "app.hpp"
#include <cstdio>
#include <string>

namespace wi::client {
namespace {
void check(bool value,const char* note) {
    if (!value) throw std::runtime_error(note);
}
void capture(SDL_Renderer* r,const char* path) {
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(
        SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
    require(shot && SDL_SavePNG(shot.get(),path));
    require(SDL_RenderPresent(r));
}

// Contact sheet uses the exact same texture regions as the playable trial.
void sheet(SDL_Renderer* r,const Art& art) {
    require(SDL_SetRenderDrawColor(r,12,24,32,255) && SDL_RenderClear(r));
    auto label=[&](float x,float y,std::string_view str,Uint8 red,Uint8 green,Uint8 blue) {
        require(SDL_SetTextureColorMod(art.font.get(),red,green,blue));
        for (const auto c:str) {
            const SDL_FRect src{6.f*c,0,5,7},dst{x,y,10,14};
            require(SDL_RenderTexture(r,art.font.get(),&src,&dst));
            x+=12;
        }
    };
    label(22,18,"T03.6   /   FIELD SCOUT",100,241,211);
    label(790,18,"L AND R    SUPPORT FOOT",174,194,205);
    const char* names[]{"N","NE","E","SE","S","SW","W","NW"};
    const char* keys[]{"REST","L 01","L 02","L 03","R 04","R 05","R 06","IDLE"};
    for (unsigned col=0;col<8;++col) {
        const float x=86.f+col*148;
        label(x+46,48,keys[col],col<4?100:255,col<4?241:209,col<4?211:120);
        for (unsigned row=0;row<8;++row) {
            const float y=72.f+row*80;
            if (!col) label(24,y+32,names[row],212,223,231);
            const SDL_FRect box{x,y,144,77};
            require(SDL_SetRenderDrawColor(r,25,43,54,255) && SDL_RenderFillRect(r,&box));
            const auto clip=infantryClip({row,col==7?9:col,col==0 || col==7?0u:3u});
            const SDL_FRect dst{x+39,y+4,66,74.25f};
            require(SDL_RenderTexture(r,art.scout.get(),&clip,&dst));
        }
    }
    capture(r,"infantry-keys.png");
}
} // namespace

void infantrySmoke(SDL_Renderer* r,const Scene& base,const Art& art,bool restart) {
    Scene s(base.sim.world().map(),true);
    s.saveDirectory=base.saveDirectory/"infantry";
    s.resize(1280,720,1280,720,0);
    auto& team=*s.squad;
    Nanoseconds now=0;
    auto key=[&](SDL_Keycode k) {
        SDL_Event e{}; e.type=SDL_EVENT_KEY_DOWN; e.key.key=k;
        s.event(e,now,SDL_KMOD_NONE);
    };
    auto show=[&](const char* file) {
        draw(r,art,s);
        capture(r,file);
        s.presentedNow();
    };
    if (!restart) {
        sheet(r,art);
        s.march(0);
        check(team.infantry() && team.slots()==4,"March entry");
        for (unsigned n=1;n<=26;++n) { now+=StepClock::period; s.update(now); }
        now+=37'000'000; s.update(now);
        check(team.feet(0,true).walking() && team.feet(0,true).facing==1,"Expected northeast step");
        show("infantry.png");
        check(s.presented.images.size()==4,"Walk off camera");
        for (const auto& image:s.presented.images) {
            const auto p=image.center;
            check(s.presented.pick({p.x,p.y-35})==ux::bit(image.slot),"Torso pick missed");
            check(s.presented.pick(p)==ux::bit(image.slot),"Foot pick missed");
        }
        key(SDLK_SPACE);
        const auto foot=team.feet(0,true);
        key(SDLK_F6);
        check(!s.noticeError,"Infantry save");
        key(SDLK_EQUALS); now+=3'000'000'000ULL; s.update(now);
        check(team.feet(0,true)==foot,"Zoom or pause changed pose");
        key(SDLK_F7);
        check(!team.infantry(),"Vehicle switch");
    } else s.trial(true,false,0);
    key(SDLK_F9);
    check(team.infantry() && s.sim.clock.paused() && s.sim.world().tick()==26 &&
          team.feet(0,true).walking() && s.view.pixelsPerCell==76.5,"Infantry resume");
    key(SDLK_SPACE);
    s.notice.clear();
    s.update(now);
    show(restart?"infantry-restart.png":"infantry-restore.png");
    for (unsigned n=27;n<=110;++n) {
        now+=StepClock::period; s.update(now);
        check(s.status!="ARRIVED" || !team.finishingStride(),"Arrived before the last step");
    }
    check(s.status=="ARRIVED" && !team.feet(0,true).slot,"Walk did not return to rest");
    key(SDLK_W);
    check(team.infantry() && s.sim.world().tick()==0 && team.dispatch()->pending(),"W replay");
    key(SDLK_F5);
    check(team.infantry() && team.slots()==12,"Infantry count");
    key(SDLK_F7);
    check(!team.infantry() && team.slots()==12,"Vehicle count");
    std::puts("T03.6 SDL march, foot and torso picks, pause, zoom, resume and switching passed");
}
} // namespace wi::client
