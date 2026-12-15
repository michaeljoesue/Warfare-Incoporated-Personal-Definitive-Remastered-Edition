#include "p3_view.hpp"
#include <cstdio>
#include <stdexcept>

namespace wi::client::cross {
void compareWindows(const Grid& map) {
    using namespace wi::p3;
    auto opts=roster(Trial::east);
    opts.adaptive=false;
    Crossing a(map,opts);
    opts.adaptive=true;
    Crossing b(map,opts);
    RoadPlan x(RoadPlan::Mode::scheduled),y(RoadPlan::Mode::scheduled);
    struct Record { Pace old,now; };
    std::vector<Record> window(count*100);
    int score=0;
    for (unsigned t=1;t<=2900;++t) {
        x.apply(a); y.apply(b); a.tick(); b.tick();
        for (unsigned i=0;i<count;++i) {
            auto& base=window[(t%100)*count+i];
            const auto& l=a.stop(i).pace; const auto& r=b.stop(i).pace;
            const int old=int(l.restarts-base.old.restarts),now=int(r.restarts-base.now.restarts);
            const int one=int(l.oneCell-base.old.oneCell),two=int(r.oneCell-base.now.oneCell);
            base={l,r};
            const auto& u=a.members()[i];
            const auto& v=b.members()[i];
            if (t<100 || v.assigned || u.assigned || now<1 || old<=now || one<=two || v.wait>2 || !u.wait) continue;
            const int value=(old-now)*10+(one-two)*12+std::min(now,4)+int(l.oneCell)-int(r.oneCell);
            if (value<=score) continue;
            score=value;
            paceUnit=i; paceTick=t;
            std::printf("P3 pick i=%u t=%u starts=%d/%d one=%d/%d stop=%u/%u score=%d\n",
                        i+1,t,old,now,one,two,u.wait,v.wait,score);
        }
    }
}

void smoke(SDL_Renderer* r,const Art& art,View& v) {
    const auto check=[](bool ok,const char* message) {
        if (!ok) throw std::runtime_error(message);
    };
    const auto key=[&](SDL_Keycode k,SDL_Keymod mod=SDL_KMOD_NONE) {
        SDL_Event e{};
        e.type=SDL_EVENT_KEY_DOWN; e.key.key=k; e.key.mod=mod;
        v.event(e);
    };
    const auto advance=[&](unsigned n){
        while (n--) v.update(StepClock::period/rates[v.rate]);
    };
    const auto show=[&](const char* name) {
        drawPass(r,art,v);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(image && SDL_SavePNG(image.get(),name));
        require(SDL_RenderPresent(r));
    };
    const auto& s=v.traffic.stats();
    check(s.side[0].total==250 && s.side[1].total==250 && v.open && !s.ticks,"Default crossing");
    check(v.traffic.options().split,"Missing multi-road start");
    advance(460);
    for (const auto& lane:s.roads) check(lane.entered>0,"Unused road");
    show("approaches.png");
    key(SDLK_F7);
    check(s.ticks==300 && v.clock.paused() && s.blocks==1 && v.releaseAt==540,
          "Wrong diversion preset");
    show("detour.png");
    const auto in1=s.roads[0].entered,in2=s.roads[1].entered;
    advance(4);
    check(s.ticks==300 && s.blocks==1,"Closed timer advanced during pause");
    key(SDLK_SPACE); advance(240);
    check(!s.blocks && !v.releaseAt && s.roads[0].entered==in1 &&
          s.roads[1].entered>in2 && s.roads[0].pending,"Diversion failed");
    advance(300);
    check(s.roads[0].resumed && s.roads[0].entered>in1,"Inlet did not resume");
    show("reopened.png");
    key(SDLK_F8);
    check(s.ticks==600 && !s.inside && s.blocks==15 && v.releaseAt==660 &&
          v.clock.paused(),"All-road pause");
    for (const auto& car:v.traffic.members()) check(car.motion.from==car.motion.to,"Still moving");
    show("standstill.png");
    key(SDLK_SPACE); advance(60);
    check(s.ticks==660 && !s.blocks && !v.releaseAt,"Automatic reopen");
    advance(5500);
    check(v.traffic.complete(),"Window failed to recover");
    key(SDLK_F7); key(SDLK_2);
    check(s.blocks==3 && !v.releaseAt && v.clock.paused(),"Manual override");
    key(SDLK_3); key(SDLK_4);
    check(s.blocks==15,"Number keys");
    key(SDLK_0);
    check(!s.blocks && s.roads[0].pending,"Remove all barriers");
    key(SDLK_F6);
    check(!s.ticks && !v.clock.paused() && !s.blocks && v.traffic.options().split,
          "Multi-road reset");
    SDL_Event pick{};
    pick.type=SDL_EVENT_MOUSE_BUTTON_DOWN; pick.button.button=SDL_BUTTON_LEFT;
    pick.button.x=1120; pick.button.y=roadList+2.5f*roadHeight;
    v.event(pick);
    check(s.blocks==4,"Road click");
    key(SDLK_1); key(SDLK_R);
    check(!s.blocks && v.traffic.options().split,"R should clear barriers");
    key(SDLK_F1); key(SDLK_1);
    check(!s.blocks && !v.traffic.options().split && !s.ticks,"Classic reset");
    advance(440);
    check(s.ticks==440 && s.turns && s.side[0].passed && s.side[1].passed,"Two directions");
    show("crossing.png");
    key(SDLK_F2);
    const auto at=s.ticks,entered=s.side[0].admitted+s.side[1].admitted;
    check(at<1000 && v.clock.paused() && s.inside>=6 && s.owner>=0 &&
          s.side[1-s.owner].gateWait && v.rate==0,"Contested preset");
    advance(2);
    check(s.ticks==at,"Pause advanced");
    show("crossing-detail.png");
    key(SDLK_G); key(SDLK_SPACE); advance(180);
    check(!v.open && !s.inside && s.side[0].admitted+s.side[1].admitted==entered &&
          s.held==180,"Closure did not drain");
    key(SDLK_B); check(v.traffic.options().batch==32,"Batch control");
    key(SDLK_B,SDL_KMOD_SHIFT); check(v.traffic.options().batch==16,"Reverse batch control");
    for (auto quota:{32u,64u,1u,8u,16u}) {
        key(SDLK_B);
        check(v.traffic.options().batch==quota && s.ticks==at+180 && !v.open,"Live batch cycle");
    }
    key(SDLK_G); key(SDLK_TAB); advance(220);
    check(v.rate==1 && s.turns && v.open && s.side[0].passed && s.side[1].passed,"Did not resume");
    key(SDLK_F); check(v.scale==8,"Overview");
    key(SDLK_J); check(v.rate==0 && v.scale==24,"Detail view");
    SDL_Event m{};
    m.type=SDL_EVENT_MOUSE_BUTTON_DOWN; m.button.button=SDL_BUTTON_LEFT;
    m.button.x=radar.x+radar.w*.7f; m.button.y=radar.y+radar.h*.3f;
    v.event(m); check(v.cx>80 && v.cy<48,"Map jump");
    SDL_Event wheel{};
    wheel.type=SDL_EVENT_MOUSE_WHEEL; wheel.wheel.y=1;
    wheel.wheel.mouse_x=centerX; wheel.wheel.mouse_y=centerY;
    v.event(wheel); check(v.scale>24,"Wheel zoom");
    key(SDLK_F3); check(s.side[0].total==350 && !s.ticks && !s.held,"East-heavy preset");
    key(SDLK_F4); check(s.side[1].total==350 && v.open,"West-heavy preset");
    key(SDLK_F5); advance(360);
    check(s.side[1].admitted==0 && s.side[0].passed && !s.side[1].waitTicks,"Delayed release");
    advance(400); check(s.side[1].passed,"Missing westbound departures");
    key(SDLK_R); key(SDLK_V); key(SDLK_TAB);
    check(!v.smooth && v.rate==3 && v.open && !s.ticks && !v.clock.paused(),"Reset and speed");
    advance(6500);
    check(v.traffic.complete() && v.rest && !s.inside &&
          s.side[0].arrived==250 && s.side[1].arrived==250,"Window lost arrivals");
    const auto finish=s.ticks,classicTurns=s.turns;
    advance(12); check(s.ticks==finish,"Finished clock drift");
    std::printf("P3 roads: manual blocks, timed detour, four-way recovery and legacy controls passed\n");
    using Mode=p3::RoadPlan::Mode;
    key(SDLK_V); key(SDLK_F9);
    check(v.comparison() && !v.reference && s.side[0].total==350 && v.area().h==500 &&
          v.plan.mode()==Mode::scheduled,"Missing F9 plan");
    advance(179); check(!s.blocks && !v.plan.applied(),"Early first closure");
    advance(1); check(s.blocks==5 && v.plan.applied()==1,"First change boundary");
    key(SDLK_G); advance(120);
    check(!v.open && s.blocks==10 && v.plan.applied()==2,"Gate interrupted schedule");
    key(SDLK_G); key(SDLK_0); advance(290);
    check(!s.blocks && v.plan.mode()==Mode::manual && !v.plan.next(),"Override lost");
    key(SDLK_R); check(!s.ticks && v.plan.next() && s.side[0].total==350,"R lost schedule");
    key(SDLK_F10); advance(500);
    check(s.side[0].total==150 && s.side[1].total==350 &&
          s.side[0].passed && s.side[1].passed,"F10 asymmetric traffic");
    key(SDLK_F11); advance(360);
    check(!s.side[1].waitTicks && !s.side[1].admitted && s.side[0].passed &&
          s.side[1].total==250,"Delayed split roster");
    key(SDLK_F12);
    check(s.ticks==300 && s.blocks==10 && v.clock.paused() && v.plan.applied()==2 &&
          s.side[1].total==150 && v.rate==1,"F12 pause");
    show("departure.png");
    advance(3); check(s.ticks==300,"Paused plan moved");
    wheel.wheel.mouse_y=600; v.event(wheel);
    check(v.scale==10,"Wheel under statistics strip");
    key(SDLK_SPACE); advance(60);
    check(!s.side[1].waitTicks && !s.side[1].admitted,"Counted pre-launch wait");
    advance(260); key(SDLK_J);
    check(s.ticks==620 && s.blocks==9 && s.side[1].firstPass>360,"Delayed first pass");
    show("rolling.png");
    key(SDLK_F); advance(280);
    check(s.ticks==900 && s.blocks==15 && v.plan.applied()==7,"Full closure skipped");
    advance(720);
    check(!s.blocks && !v.plan.next() && v.plan.applied()==12,"Plan did not finish");
    advance(4500);
    check(v.traffic.complete() && v.rest && s.side[0].arrived==350 && s.side[1].arrived==150 &&
          s.side[0].maxGap && s.side[1].maxGap,"Rolling traffic incomplete");
    const auto rollingTicks=s.ticks;
    show("rolling-finish.png");
    key(SDLK_F12,SDL_KMOD_SHIFT);
    check(v.reference && !v.plan.next() && !s.blocks && v.clock.paused() && s.ticks==300,
          "Different time origin for open run");
    key(SDLK_SPACE); advance(5500);
    check(v.traffic.complete() && !s.blocks && !v.plan.applied(),"Open run incomplete");
    std::printf("P3 trials: F12 rolling=%u open=%u, schedule and manual override passed\n",
                rollingTicks,s.ticks);
    key(SDLK_R);
    check(!s.ticks && !v.clock.paused() && v.reference && !v.plan.next(),"Open run replay");
    key(SDLK_F12); key(SDLK_B,SDL_KMOD_SHIFT);
    check(v.traffic.options().batch==8 && v.plan.applied()==2 && v.clock.paused(),"F12 batch edit");
    key(SDLK_SPACE); advance(5200);
    check(v.traffic.complete() && s.side[1].maxGap<150 && s.ticks>rollingTicks,
          "Smaller quota did not shorten the west passage gap");
    key(SDLK_F10,SDL_KMOD_SHIFT); v.event(pick);
    check(s.blocks==4 && v.plan.mode()==Mode::manual && !v.plan.next(),"Click override");
    key(SDLK_F6);
    check(!v.comparison() && !s.blocks && !v.plan.next() && v.area().h==600,"Trial leaked into F6");
    key(SDLK_Q,SDL_KMOD_CTRL);
    check(v.comparison() && v.clock.paused() && s.ticks==p3::probeTick &&
          v.watched==p3::probeUnit && !v.traffic.options().fair && v.priorRules &&
          v.traffic.members()[v.watched].wait==1836,"Legacy queue bookmark");
    show("queue-old.png");
    advance(3); check(s.ticks==p3::probeTick,"Bookmark advanced while paused");
    key(SDLK_Q);
    check(v.clock.paused() && s.ticks==p3::probeTick && v.watched==p3::probeUnit &&
          v.traffic.options().fair && !v.priorRules && v.traffic.stop(v.watched).longest<=750,
          "Queue comparison changed time or subject");
    show("queue-new.png");
    const auto snapshot=v.traffic;
    key(SDLK_I); check(v.watched==p3::count,"Release queue highlight");
    key(SDLK_R); key(SDLK_I);
    check(v.watched==p3::count,"Inspected a queue before any wait");
    constexpr unsigned peakTick=1516;
    advance(peakTick); key(SDLK_I); key(SDLK_SPACE);
    check(v.watched<p3::count && v.traffic.stop(v.watched).longest==s.side[0].longest &&
          s.side[0].longest==693 && v.traffic.members()[v.watched].wait==693,"Inspect longest wait");
    show("queue-peak.png");
    const auto pinned=v.watched;
    key(SDLK_F); advance(2);
    check(s.ticks==peakTick && v.watched==pinned,"Overview moved paused traffic");
    key(SDLK_SPACE); advance(p3::probeTick-peakTick);
    check(s.ticks==p3::probeTick && v.watched==pinned,"Lost the selected car during replay");
    for (unsigned i=0;i<p3::count;++i) {
        const auto& a=snapshot.members()[i].motion;
        const auto& b=v.traffic.members()[i].motion;
        const auto& before=snapshot.stop(i);
        const auto& after=v.traffic.stop(i);
        check(a.from==b.from && a.to==b.to && a.part==b.part && a.duration==b.duration &&
              before.longest==after.longest && before.end==after.end &&
              before.total==after.total && before.cell==after.cell,"Inspection changed the replay");
    }
    advance(2400);
    check(v.traffic.complete() && s.ticks==3395 && s.side[1].finish==2357 &&
          v.traffic.stop(p3::probeUnit).longest<750,"F9 queue inspection changed traffic");
    key(SDLK_F9,SDL_KMOD_CTRL);
    check(v.priorRules && !v.traffic.options().fair && !s.ticks && v.watched==p3::count,
          "Ctrl F9 did not restore the baseline");
    key(SDLK_R); check(!v.traffic.options().fair && v.priorRules,"Lost baseline on reset");
    key(SDLK_F12,SDL_Keymod(SDL_KMOD_CTRL|SDL_KMOD_SHIFT));
    check(v.reference && v.priorRules && !s.blocks && s.ticks==300,"Legacy open comparison");
    key(SDLK_F6); check(!v.priorRules && !v.traffic.options().fair && v.watched==p3::count,
                        "Comparison leaked into four-road preset");
    std::printf("P3 wait: tracked same unit and tick, replayed previous rules and inspected peak\n");
    compareWindows(v.grid);
    key(SDLK_H,SDL_KMOD_CTRL);
    check(v.comparison() && v.clock.paused() && v.baseline && !v.traffic.options().adaptive &&
          v.pacePanel && v.watched==p3::paceUnit && s.ticks==p3::paceTick,"T03.22 pace bookmark");
    const auto oldPace=v.traffic.stop(v.watched).pace;
    show("pace-before.png");
    key(SDLK_H);
    check(v.comparison() && v.clock.paused() && v.traffic.options().adaptive && v.rate==0 &&
          v.pacePanel && v.watched==p3::paceUnit && s.ticks==p3::paceTick,"T03.23 pace bookmark");
    const auto newPace=v.traffic.stop(v.watched).pace;
    check(s.side[0].pace.spacing+s.side[1].pace.spacing>0,"Missing spacing history");
    show("pace-after.png");
    const auto tape=v.history[v.watched];
    key(SDLK_K); check(!v.pacePanel,"Road plan hidden");
    advance(3); key(SDLK_K);
    check(v.pacePanel && s.ticks==p3::paceTick && v.history[v.watched]==tape &&
          v.traffic.stop(v.watched).pace==newPace,"Pause changed drive history");
    key(SDLK_SPACE); advance(1);
    check(s.ticks==p3::paceTick+1 && v.watched==p3::paceUnit,"Lost pace selection");
    key(SDLK_F); key(SDLK_I); advance(3600);
    check(v.traffic.complete() && v.watched==p3::count && v.pacePanel,"Pace totals incomplete");
    show("pace-totals.png");
    const auto restarts=s.side[0].pace.restarts+s.side[1].pace.restarts;
    const auto hops=s.side[0].pace.oneCell+s.side[1].pace.oneCell;
    key(SDLK_T);
    check(v.baseline && !v.traffic.options().adaptive && !s.ticks && !s.side[0].pace.restarts,
          "Pace comparison did not reset");
    advance(3600);
    check(v.traffic.complete() && s.side[0].pace.restarts+s.side[1].pace.restarts>restarts &&
          s.side[0].pace.oneCell+s.side[1].pace.oneCell>hops,"Pace comparison has no benefit");
    key(SDLK_F11,SDL_KMOD_SHIFT); key(SDLK_T); key(SDLK_R);
    check(v.reference && v.baseline && v.pacePanel && !s.ticks && !v.plan.next(),"Lost open reference");
    key(SDLK_T); check(v.reference && v.traffic.options().adaptive && !v.baseline,"Cannot return to new rules");
    key(SDLK_F6); key(SDLK_T); key(SDLK_K);
    check(!v.pacePanel && !v.traffic.options().adaptive && !v.baseline,"Pace trial leaked into F6");
    std::printf("P3 pace: unit=%u tick=%u starts=%u/%u one=%u/%u all=%u hops=%u\n",
                p3::paceUnit+1,p3::paceTick,oldPace.restarts,newPace.restarts,oldPace.oneCell,
                newPace.oneCell,restarts,hops);
    key(SDLK_ESCAPE); check(!v.running,"Window exit");
    std::printf("P3 SDL: 500 parked at %u, %u switches, closure, controls and presets passed\n",
                finish,classicTurns);
}
} // namespace wi::client::cross
