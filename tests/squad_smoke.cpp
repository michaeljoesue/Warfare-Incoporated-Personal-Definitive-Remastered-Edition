#include "app.hpp"
#include "wi/relay.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>

namespace wi::client {
namespace {
constexpr Nanoseconds ms = 1'000'000;
void check(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}
SDL_Event button(Uint32 type, Uint8 key, Point p, Uint8 clicks=1) {
    SDL_Event e{};
    e.type=type;
    e.button.button=key;
    e.button.clicks=clicks;
    e.button.x=float(p.x); e.button.y=float(p.y);
    return e;
}
SDL_Event keypress(SDL_Keycode k) {
    SDL_Event e{};
    e.type=SDL_EVENT_KEY_DOWN;
    e.key.key=k;
    return e;
}
void select(Scene& s, Point a, Point b, SDL_Keymod mods=SDL_KMOD_NONE, Uint8 clicks=1) {
    s.event(button(SDL_EVENT_MOUSE_BUTTON_DOWN,SDL_BUTTON_LEFT,a,clicks),0,mods);
    s.event(button(SDL_EVENT_MOUSE_BUTTON_UP,SDL_BUTTON_LEFT,b),0,mods);
}
void frame(SDL_Renderer* r, Scene& s, const Art& art, bool capture=false) {
    draw(r,art,s);
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> pixels(
        SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
    require(bool(pixels));
    if (capture) require(SDL_SavePNG(pixels.get(),"relay.png"));
    const auto pink = [&](int x,int y) {
        Uint8 red,green,blue,alpha;
        require(SDL_ReadSurfacePixel(pixels.get(),x,y,&red,&green,&blue,&alpha));
        return red==255 && green==144 && blue==226;
    };
    const bool visible = s.squad->light({18,7})==ux::Light::visible;
    check(pink(1201,146)==visible,"Minimap revealed or lost the relay");
    if (s.view.pixelsPerCell==36 && s.view.content.top==54) {
        bool found = false;
        for (int y=309;y<339 && !found;++y) for (int x=651;x<681;++x)
            if (pink(x,y)) { found=true; break; }
        check(found==visible,"World and radar disagree");
    }
    require(SDL_RenderPresent(r));
    s.presentedNow();
}

double scroll(const Grid& grid, unsigned hz) {
    Scene trial(grid,true);
    trial.resize(1280,720,1280,720,0);
    trial.event(keypress(SDLK_EQUALS),0,SDL_KMOD_NONE);
    trial.event(keypress(SDLK_RIGHT),0,SDL_KMOD_NONE);
    trial.update(0);
    for (unsigned j=1;j<=hz/5;++j) trial.update(1'000'000'000ULL*j/hz);
    return trial.view.origin.x;
}
} // namespace

int squadSmoke(SDL_Renderer* r, Scene& s, const Art& art) {
    auto& team = s.squad.value();
    const auto& map = s.sim.world().map();
    check(std::abs(scroll(map,30)-scroll(map,120))<1e-8 && scroll(map,30)>3,
          "Camera speed changed with refresh rate");
    s.resize(1280,720,1280,720,0);
    s.update(0);
    frame(r,s,art);
    select(s,{162,252},{162,252});
    check(team.selection()==1,"Single click");
    select(s,{270,252},{270,252},SDL_KMOD_SHIFT);
    check(team.selection()==3,"Shift selection");
    s.event(keypress(SDLK_1),0,SDL_KMOD_CTRL);
    select(s,{162,432},{162,432},SDL_KMOD_NONE,2);
    check(team.selection()==ux::all,"Double click");
    select(s,{295,470},{130,390});
    check(team.selection()==12,"Upward box");
    s.event(keypress(SDLK_1),0,SDL_KMOD_NONE);
    check(team.selection()==3,"Recall group");
    // Script the approach and click the lead rover during its turn.
    s.event(button(SDL_EVENT_MOUSE_BUTTON_DOWN,SDL_BUTTON_RIGHT,{882,252}),0,SDL_KMOD_NONE);
    for (unsigned n=1;n<=17;++n) s.update(80*ms*n);
    frame(r,s,art);
    const auto lead = s.presented.radar[0];
    check(lead.x==9.5 && lead.y>5.5 && lead.y<6.5,"Missing turning sample");
    const Point drawn{lead.x*36,54+lead.y*36};
    s.event(keypress(SDLK_EQUALS),1360*ms,SDL_KMOD_NONE);
    select(s,drawn,drawn);
    check(team.selection()==1,"Click used a camera not yet presented");
    s.event(button(SDL_EVENT_MOUSE_BUTTON_DOWN,SDL_BUTTON_MIDDLE,{520,320}),1360*ms,SDL_KMOD_NONE);
    SDL_Event drag{};
    drag.type=SDL_EVENT_MOUSE_MOTION;
    drag.motion.x=475; drag.motion.y=320;
    s.event(drag,1360*ms,SDL_KMOD_NONE);
    s.event(button(SDL_EVENT_MOUSE_BUTTON_UP,SDL_BUTTON_MIDDLE,{475,320}),1360*ms,SDL_KMOD_NONE);
    frame(r,s,art);
    const Point after{s.view.content.left+(lead.x-s.view.origin.x)*45,
                      s.view.content.top+(lead.y-s.view.origin.y)*45};
    select(s,after,after);
    check(team.selection()==1,"Click after pan");
    s.event(keypress(SDLK_F),1360*ms,SDL_KMOD_NONE);
    for (unsigned n=18;n<=45;++n) s.update(80*ms*n);
    check(team.light({18,7})==ux::Light::visible,"Expected contact in range");
    s.event(keypress(SDLK_1),3600*ms,SDL_KMOD_NONE);
    frame(r,s,art,true);
    for (unsigned n=46;n<=100;++n) s.update(80*ms*n);
    check(team.light({18,7})==ux::Light::explored,"Expected contact out of range");
    frame(r,s,art);
    s.event(button(SDL_EVENT_MOUSE_BUTTON_DOWN,SDL_BUTTON_LEFT,{200,150}),8000*ms,SDL_KMOD_NONE);
    SDL_Event lost{};
    lost.type=SDL_EVENT_WINDOW_FOCUS_LOST;
    s.event(lost,8000*ms,SDL_KMOD_NONE);
    check(!s.selecting && !s.presented.epoch,"Focus loss retained selection capture");
    lost.type=SDL_EVENT_WINDOW_FOCUS_GAINED;
    s.event(lost,8000*ms,SDL_KMOD_NONE);
    s.resize(1280,720,1920,1080,8000*ms);
    s.event(keypress(SDLK_R),8000*ms,SDL_KMOD_NONE);
    check(!team.group(1),"Reset retained old group IDs");
    s.pending=team.compose(s.view,true);
    s.presentedNow();
    select(s,{162,252},{162,252});
    check(team.selection()==1,"150 percent selection");
    std::puts("UX01 box, shift, click during turn, camera, fog pixels, focus and DPI passed");

    s.resize(1280,720,1280,720,9000*ms);
    const auto command=[&](SDL_Keycode key,Nanoseconds when) {
        s.event(keypress(key),when,SDL_KMOD_NONE);
    };
    command(SDLK_F4,9000*ms);
    check(s.fleet() && team.slots()==traffic::convoy && team.selection()==4095,"Twelve slot entry");
    s.pending=team.compose(s.view,true);
    s.presentedNow();
    const auto last=s.presented.radar[11];
    select(s,s.screen(last),s.screen(last));
    check(team.selection()==ux::bit(11),"Slot twelve not selectable");
    s.event(keypress(SDLK_1),9000*ms,SDL_KMOD_CTRL);
    select(s,{20,90},{980,590});
    check(team.selection()==4095,"Full convoy box");
    command(SDLK_1,9000*ms);
    check(team.selection()==ux::bit(11),"Recall slot twelve");
    command(SDLK_F5,9000*ms);
    check(s.fleet() && team.selection()==ux::all && team.slots()==4 && !team.group(1),
          "Four slot switch retained old IDs");
    command(SDLK_A,9000*ms);
    command(SDLK_G,9000*ms);
    s.update(9080*ms);
    check(s.fleet()->closed() && s.status=="HOLD","Gate hold lost");
    draw(r,art,s);
    {
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(bool(shot));
        Uint8 red,green,blue,alpha;
        require(SDL_ReadSurfacePixel(shot.get(),522,360,&red,&green,&blue,&alpha));
        check(red==255 && green==131 && blue==109,"Closed gate stripe missing");
    }
    require(SDL_RenderPresent(r));
    s.presentedNow();
    command(SDLK_G,9080*ms);
    check(!s.fleet()->closed() && team.dispatch()->pending(),"Gate resume missing");
    s.update(9160*ms);
    check(s.fleet()->state()==traffic::State::moving,"Gate resumed without route");
    command(SDLK_D,9200*ms);
    check(s.fleet() && s.status=="PLANNING","Crossing start");
    for (int i=1;i<=90;++i) {
        const auto t=(9200+80*i)*ms;
        s.update(t);
        if (i!=32) continue;
        const auto before=s.fleet()->lane(0);
        command(SDLK_V,t);
        check(!team.curves && s.fleet()->lane(0)==before,"V changed a reserved route");
        command(SDLK_V,t);
        draw(r,art,s);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(shot && SDL_SavePNG(shot.get(),"traffic.png"));
        require(SDL_RenderPresent(r));
        s.presentedNow();
        check(s.presented.images.size()==4,"Missing crossing rovers");
        const auto& target=s.presented.images.back();
        select(s,target.center,target.center);
        check(team.selection()==ux::bit(target.slot),"Moving vehicle hit test");
    }
    check(s.fleet()->state()==traffic::State::ready && s.status=="ARRIVED","Crossing failed");
    command(SDLK_F4,17'000*ms);
    check(!s.fleet() && !s.sim.world().tick(),"Return to T02.3");
    std::puts("T03.1 crossing, roadblock pixels, moving hit and F4 comparison passed");
    command(SDLK_F4,17'100*ms);
    command(SDLK_F5,17'100*ms);
    command(SDLK_D,17'100*ms);
    check(team.slots()==12 && s.status=="PLANNING","Twelve rover exchange refused");
    for (int n=1;n<=240;++n) {
        s.update((17'100+80*n)*ms);
        if (n==1) check(team.dispatch()->pending() && team.frameNodes()==3072 &&
                        s.status=="PLANNING","First search slice missing");
        if (n==2) check(!team.dispatch()->pending() && s.status=="EN ROUTE" &&
                        team.dispatch()->slices()==2,"Did not commit the exchange");
        if (n!=26) continue;
        draw(r,art,s);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(shot && SDL_SavePNG(shot.get(),"convoy.png"));
        require(SDL_RenderPresent(r));
        s.presentedNow();
        check(s.presented.images.size()==12 && s.presented.onScreen()==4095,"Lost convoy sprites");
        for (const auto& image:s.presented.images)
            check(s.presented.pick(image.center)==ux::bit(image.slot),"Incorrect moving hit");
    }
    check(s.fleet()->state()==traffic::State::ready && s.status=="ARRIVED","Exchange not finished");
    command(SDLK_R,37'000*ms);
    check(team.slots()==12 && !s.sim.world().tick(),"Lost fleet size during reset");
    std::puts("T03.2 twelve-unit selection, switching, moving hits and exchange passed");
    command(SDLK_P,37'000*ms);
    command(SDLK_D,37'000*ms);
    s.update(37'080*ms);
    check(team.budget()==256 && team.frameNodes()==256 && s.status=="PLANNING","Low budget");
    command(SDLK_SPACE,37'080*ms);
    s.update(38'000*ms);
    check(team.frameNodes()==0 && team.dispatch()->expanded()==256,"Pause spent budget");
    command(SDLK_SPACE,38'000*ms);
    s.update(38'160*ms);
    check(team.frameNodes()==512 && team.dispatch()->slices()==3,"Catch-up budget");
    command(SDLK_B,38'160*ms);
    s.update(38'240*ms);
    check(team.dispatch()->target()==beaconB && team.dispatch()->slices()==1,"B did not replace D");
    command(SDLK_S,38'240*ms);
    check(!team.dispatch()->pending(),"Stop ignored");
    for (int i=1;i<=30;++i) s.update((38'240+80*i)*ms);
    check(s.fleet()->state()==traffic::State::ready,"Cancelled exchange revived");
    command(SDLK_D,41'000*ms);
    for (int i=1;i<=46;++i) s.update((41'000+80*i)*ms);
    check(s.status=="EN ROUTE","Low budget exchange never moved");
    command(SDLK_B,44'680*ms);
    s.update(44'760*ms);
    check(team.dispatch()->pending() && s.status=="PLANNING","Moving B unexpectedly complete");
    draw(r,art,s);
    {
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(shot && SDL_SavePNG(shot.get(),"planning.png"));
    }
    require(SDL_RenderPresent(r));
    s.presentedNow();
    const auto held=s.presented.radar;
    s.update(44'800*ms);
    const auto midway=team.compose(s.view,true);
    for (unsigned i=0;i<12;++i)
        check(held[i].x==midway.radar[i].x && held[i].y==midway.radar[i].y,"Pending pose rewound");
    command(SDLK_F5,44'800*ms);
    check(team.slots()==4 && !team.dispatch()->pending() && !team.dispatch()->serial(),"Stale roster job");
    command(SDLK_F5,45'000*ms);
    command(SDLK_D,45'000*ms);
    s.update(45'080*ms);
    command(SDLK_R,45'080*ms);
    check(!team.dispatch()->pending() && !team.dispatch()->serial(),"Stale job after reset");
    command(SDLK_D,45'080*ms);
    s.update(45'160*ms);
    std::puts("T03.3 SDL slices, pause, replace, stop, held pose, reset and fleet swap passed");
    command(SDLK_P,46'000*ms);
    check(team.budget()==traffic::Dispatch::normalBudget,"Expected normal search rate");
    command(SDLK_C,46'000*ms);
    check(team.splitIn()==18 && team.selection()==4095,"Did not arm split trial");
    // Run the unmodified D exchange with the same initial planning delay as C.
    traffic::Dispatch reference(map,relay::sides);
    check(reference.crossing(),"Cannot prepare untouched exchange");
    unsigned continuous=0;
    for (int n=1;n<=150;++n) {
        s.update((46'000+80*n)*ms);
        reference.tick();
        for (unsigned i=0;i<9;++i)
            check(s.fleet()->lane(i)==reference.fleet().lane(i),"SDL changed an unrelated schedule");
        if (n==19) check(team.selection()==3584 && team.dispatch()->rolling() &&
                         team.budget()==256,"Wrong split selection or budget");
        if (team.dispatch()->rolling()) ++continuous;
        if (n!=25) continue;
        check(team.dispatch()->rolling() && team.dispatch()->affected()==3584,
              "Window missed the local request");
        draw(r,art,s);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(shot && SDL_SavePNG(shot.get(),"split.png"));
        Uint8 red,green,blue,alpha;
        require(SDL_ReadSurfacePixel(shot.get(),1182,335,&red,&green,&blue,&alpha));
        check(red==255 && green==206 && blue==99,"Gold badge missing on car ten");
        require(SDL_RenderPresent(r));
        s.presentedNow();
        check(s.presented.images.size()==12,"Split lost a vehicle");
        const auto& img=s.presented.images.front();
        check(s.presented.pick(img.center)==ux::bit(img.slot),"Stale split hit image");
    }
    check(continuous>=3 && !team.dispatch()->failed() && s.status=="ARRIVED" &&
          s.fleet()->lane(9).current.to==beaconB &&
          team.budget()==traffic::Dispatch::normalBudget,"Split arrival or budget restore failed");

    command(SDLK_C,59'000*ms);
    command(SDLK_S,59'000*ms);
    for (int n=1;n<=25;++n) s.update((59'000+80*n)*ms);
    check(!team.splitIn() && !team.dispatch()->pending() && team.selection()==4095,
          "Scheduled split survived a manual stop");
    command(SDLK_C,62'000*ms);
    for (int n=1;n<=25;++n) s.update((62'000+80*n)*ms);
    command(SDLK_SPACE,64'000*ms);
    check(team.dispatch()->rolling() && s.sim.clock.paused(),"F3 split fixture");
    std::puts("T03.4 SDL split, nine independent lanes, badges, moving hit and override passed");
    command(SDLK_EQUALS,64'000*ms);
    s.event(keypress(SDLK_7),64'000*ms,SDL_KMOD_CTRL);
    const auto sample=[&](const char* path) {
        draw(r,art,s);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> frame(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(frame && SDL_SavePNG(frame.get(),path));
        require(SDL_RenderPresent(r));
        s.presentedNow();
    };
    s.cursor={-1,-1};
    sample("before-save.png");
    command(SDLK_F6,64'000*ms);
    check(s.notice=="SAVED   TICK 25","F6 failed");
    command(SDLK_F5,64'000*ms);
    command(SDLK_F6,64'000*ms);
    check(team.slots()==4 && s.notice=="SAVED   TICK 0","Four-car save");
    s.event(keypress(SDLK_F9),64'000*ms,SDL_KMOD_SHIFT);
    check(s.notice=="BACKUP LOADED   TICK 25" && team.slots()==12 && team.group(7)==3584,
          "Previous slot did not restore the convoy");
    command(SDLK_F6,64'000*ms);
    command(SDLK_F5,64'000*ms);
    command(SDLK_F9,64'000*ms);
    check(s.notice=="LOADED   TICK 25" && team.dispatch()->rolling() && s.roster==traffic::convoy &&
          s.sim.clock.paused() && s.view.pixelsPerCell==45 && s.presented.images.empty(),
          "F9 session, camera or stale input");
    s.update(64'000*ms);
    draw(r,art,s);
    {
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> shot(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(shot && SDL_SavePNG(shot.get(),"resume.png"));
    }
    require(SDL_RenderPresent(r));
    s.presentedNow();
    check(!s.presented.images.empty() && s.presented.epoch==team.epoch(),"Restored frame missing");
    s.notice.clear();
    sample("after-load.png");
    std::puts("T03.5 SDL save, slot rotation, F9, pause, camera and selection passed");
    return 0;
}

// Separate process, no access to the original Scene or its planner.
int resumeSmoke(SDL_Renderer* r,Scene& s,const Art& art) {
    s.resize(1280,720,1280,720,0);
    s.trial(true,false,0);
    s.event(keypress(SDLK_F9),0,SDL_KMOD_NONE);
    s.update(0);
    auto& team=*s.squad;
    check(s.notice=="LOADED   TICK 25" && s.sim.clock.paused() && team.selection()==3584 &&
          team.group(7)==3584 && team.dispatch()->rolling() && team.dispatch()->expanded()==1070,
          "Fresh process missed the stored projection");
    draw(r,art,s);
    std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> frame(
        SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
    require(frame && SDL_SavePNG(frame.get(),"restart.png"));
    require(SDL_RenderPresent(r));
    s.presentedNow();
    ux::Squad control(s.sim.world().map());
    check(control.mode(s.sim.world().map(),true,true,true),"Control setup");
    control.armSplit();
    for (int tick=1;tick<=25;++tick) control.advance({1,0,0});
    unsigned arrival=0;
    s.event(keypress(SDLK_SPACE),10'000*ms,SDL_KMOD_NONE);
    for (unsigned n=1;n<=80;++n) {
        s.update((10'000+80*n)*ms);
        check(s.sim.world().tick()==25+n,"Clock caught up offline time");
        control.advance({1,0,0});
        for (unsigned i=0;i<team.slots();++i)
            check(s.fleet()->lane(i)==control.fleet()->lane(i),"Restart changed a reserved lane");
        check(control.dispatch()->pending()==team.dispatch()->pending() &&
              control.dispatch()->expanded()==team.dispatch()->expanded() &&
              control.dispatch()->slices()==team.dispatch()->slices(),"Restart changed search progress");
        if (!arrival && s.status=="ARRIVED") arrival=25+n;
        check((arrival!=0)==(control.fleet()->state()==traffic::State::ready &&
               !control.dispatch()->pending()),"Arrival differs from uninterrupted split");
    }
    check(s.status=="ARRIVED" && !team.dispatch()->failed() && s.fleet()->lane(9).current.to==beaconB &&
          team.budget()==traffic::Dispatch::normalBudget && arrival==86,"Restart arrival or budget changed");
    std::ofstream("arrival.txt")<<arrival<<'\n';
    std::puts("T03.5 process restart matched uninterrupted split through tick 105");
    return 0;
}
} // namespace wi::client
