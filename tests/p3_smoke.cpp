#include "p3_view.hpp"
#include "pass_sample.hpp"
#include <cstdio>
#include <stdexcept>

namespace wi::client::cross {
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
    key(SDLK_H,SDL_KMOD_CTRL);
    check(v.comparison() && v.clock.paused() && v.baseline && !v.traffic.options().adaptive &&
          v.pacePanel && v.watched==p3::paceUnit && s.ticks==p3::paceTick,"T03.22 pace bookmark");
    const auto oldPace=v.traffic.stop(v.watched).pace;
    show("pace-before.png");
    key(SDLK_H);
    check(v.comparison() && v.clock.paused() && v.traffic.options().adaptive && v.rate==0 &&
          v.pacePanel && v.watched==p3::paceUnit && s.ticks==p3::paceTick,"T03.23 pace bookmark");
    const auto newPace=v.traffic.stop(v.watched).pace;
    check(oldPace.restarts==53 && oldPace.oneCell==53 && newPace.restarts==11 &&
          newPace.oneCell==9 && newPace.spacing==91,"Changed pace example");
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
    // Send actual logical SDL coordinates through the event path. Select
    // every sprite at a fractional frame, then again with smoothing off.
    const auto click=[&](float x,float y,unsigned clicks=1) {
        SDL_Event event{};
        event.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.button=SDL_BUTTON_LEFT;
        event.button.clicks=Uint8(clicks);
        event.button.x=x; event.button.y=y;
        v.event(event);
        event.type=SDL_EVENT_MOUSE_BUTTON_UP;
        v.event(event);
    };
    const auto choose=[&](unsigned i,unsigned clicks=1) {
        const auto p=v.point(i);
        v.focus(float(p.x),float(p.y));
        click(v.screenX(p.x),v.screenY(p.y),clicks);
        check(v.watched==i,"Picked another vehicle");
    };
    const auto aligned=[&] {
        const auto p=v.point(v.watched);
        return std::abs(float(p.x)-v.cx)<.001f && std::abs(float(p.y)-v.cy)<.001f;
    };
    key(SDLK_F6); advance(460);
    v.update(StepClock::period/(2*rates[v.rate]));
    check(std::abs(v.alpha-.5)<.001,"No intermediate frame");
    for (int pass=0;pass<2;++pass) {
        key(SDLK_V);
        for (unsigned i=0;i<p3::count;++i) {
            choose(i);
            check(!v.following && s.ticks==460,"Selection changed time");
            key(SDLK_I);
        }
    }
    choose(87);
    const auto firstPress=v.point(87);
    advance(17);
    click(v.screenX(firstPress.x),v.screenY(firstPress.y),2);
    check(v.watched==87 && v.following && v.scale>=22 && aligned(),"Double-click camera");
    advance(63);
    check(v.watched==87 && aligned(),"Lost tracked car");
    wheel.wheel.mouse_x=550; wheel.wheel.mouse_y=200;
    v.event(wheel);
    check(v.following && aligned(),"Wheel detached camera");
    click(smallMap.x+70,smallMap.y+70);
    check(!v.following && v.watched==87,"Map click cleared selection");
    key(SDLK_C); check(aligned(),"Return to unit");
    SDL_Event drag{};
    drag.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
    drag.button.button=SDL_BUTTON_MIDDLE; drag.button.x=400; drag.button.y=340;
    v.event(drag);
    drag.type=SDL_EVENT_MOUSE_BUTTON_UP; v.event(drag);
    check(!v.following && !v.dragging && v.watched==87,"Drag did not release camera");
    click(v.panelLeft()+146,244);
    check(!v.showTrail && v.watched==87,"Trail button picked a car");
    key(SDLK_L); key(SDLK_F);
    check(v.showTrail && v.watched==87 && !v.following,"Overview cleared selection");
    bool empty=false;
    for (float py=338;py<530 && !empty;py+=16) for (float px=20;px<920;px+=12) {
        if (v.hit(px,py)!=p3::count) continue;
        click(px,py); empty=true; break;
    }
    check(empty && !v.selected(),"Empty ground did not deselect");

    // The hotkey and direct mouse selection must show identical records.
    key(SDLK_H);
    const auto pace=v.traffic.stop(p3::paceUnit).pace;
    const auto record=v.history[p3::paceUnit];
    key(SDLK_I); choose(p3::paceUnit,2);
    check(v.following && v.clock.paused() && aligned(),"Paused follow");
    click(600,600);
    check(v.watched==p3::paceUnit,"Statistics strip picked a car");
    unsigned waited=0;
    for (const auto& visit:v.trails.paths[v.watched]) waited+=visit.waited;
    check(waited==v.traffic.stop(v.watched).total && waited==2769,"Lost pre-selection stops");
    const auto path=v.trails.paths[v.watched];
    show("track-live.png");
    const auto replayStart=SDL_GetTicksNS();
    click(v.panelLeft()+211,245);
    const auto replayTime=SDL_GetTicksNS()-replayStart;
    check(v.baseline && v.watched==p3::paceUnit && v.following && aligned() &&
          s.ticks==p3::paceTick && v.clock.paused() && v.traffic.stop(v.watched).pace==oldPace &&
          v.trails.paths[v.watched]!=path,"Matched comparison did not rebuild the old route");
    show("track-base.png");
    key(SDLK_T);
    check(!v.baseline && v.clock.paused() && v.watched==p3::paceUnit && s.ticks==p3::paceTick &&
          v.traffic.stop(v.watched).pace==pace && v.trails.paths[v.watched]==path &&
          v.history[v.watched]==record,"Round trip changed trail or counters");
    key(SDLK_F);
    for (const auto& visit:path) {
        const float px=v.screenX(visit.cell.x+.5f),py=v.screenY(visit.cell.y+.5f);
        check(View::inside(px,py,v.area()) &&
              !View::inside(px,py,{v.panelLeft(),78,294,194}),"Route cropped in overview");
    }
    show("track-map.png");
    // Alternate on and off at the same paused frame. These software
    // timings are observations only and do not gate slower runners.
    constexpr unsigned samples=24;
    Uint64 renderTime[2]{};
    for (unsigned pair=0;pair<=samples;++pair) {
        for (int j=0;j<2;++j) {
            key(SDLK_L);
            const auto start=SDL_GetTicksNS();
            drawPass(r,art,v);
            require(SDL_RenderPresent(r));
            if (pair) renderTime[v.showTrail?1:0]+=SDL_GetTicksNS()-start;
        }
    }
    std::printf("P3 timing: tick=%u pairs=%u off=%.3f ms on=%.3f ms replay=%.1f ms\n",
                s.ticks,samples,double(renderTime[0])/samples/1e6,
                double(renderTime[1])/samples/1e6,double(replayTime)/1e6);
    key(SDLK_SPACE); advance(650);
    check(v.traffic.complete() && s.ticks==3395 && v.watched==p3::paceUnit,"Lost car on arrival");
    for (unsigned i=0;i<p3::count;++i) {
        const auto& route=v.trails.paths[i];
        const auto& stop=v.traffic.stop(i);
        unsigned total=0,peakWait=0;
        Cell site{};
        for (const auto& visit:route) {
            total+=visit.waited;
            if (visit.waited>peakWait) { peakWait=visit.waited; site=visit.cell; }
        }
        check(total==stop.total && peakWait==stop.longest && site==stop.cell &&
              route.back().cell==v.traffic.members()[i].goal,"Incomplete journey");
    }

    // Apply several changes at one tick, then choose a car much later.
    // Replaying the two versions must reproduce every user's action.
    const auto manual=[&](bool base) {
        key(SDLK_F12);
        if (base) { key(SDLK_T); advance(300); key(SDLK_SPACE); }
        check(s.ticks==300 && s.blocks==10,"Missing planned works");
        key(SDLK_B); key(SDLK_G); key(SDLK_SPACE); advance(36);
        key(SDLK_G); key(SDLK_1); key(SDLK_2); advance(129);
        key(SDLK_0); key(SDLK_B,SDL_KMOD_SHIFT); advance(244);
        key(SDLK_4); advance(91);
    };
    manual(true);
    const auto alternate=v.traffic;
    const auto manual22=v.trails.transit;
    manual(false);
    const auto original=v.traffic;
    const auto manual23=v.trails.transit;
    check(s.ticks==800 && v.changes.size()==8 && s.blocks==8 && s.held==36,"Missing player input");
    choose(418,2);
    const auto identical=[&](const p3::Crossing& expected) {
        check(s.ticks==800 && s.held==36 && s.blocks==8 &&
              v.plan.mode()==p3::RoadPlan::Mode::manual && !v.plan.next() &&
              v.clock.paused() && v.watched==418 && v.traffic.options().batch==16 &&
              v.changes.size()==8 && v.open && v.following,"Failed to restore manual controls");
        for (unsigned i=0;i<p3::count;++i) {
            const auto& a=expected.members()[i]; const auto& b=v.traffic.members()[i];
            check(a.motion==b.motion && a.wait==b.wait && a.goal==b.goal &&
                  expected.stop(i).pace==v.traffic.stop(i).pace &&
                  expected.stop(i).total==v.traffic.stop(i).total,"Manual replay mismatch");
        }
    };
    key(SDLK_T); identical(alternate);
    check(v.paired && v.trails.transit.cars==manual22.cars && v.otherTransit.cars==manual23.cars,
          "Manual actions changed group history");
    key(SDLK_T); identical(original);
    check(v.paired && v.trails.transit.cars==manual23.cars && v.otherTransit.cars==manual22.cars,
          "Manual actions did not round trip");
    key(SDLK_R);
    check(v.changes.empty() && !v.following && !v.selected() && !s.ticks &&
          v.trails.paths[418].size()==1,"Stale trip after reset");
    key(SDLK_Q,SDL_KMOD_CTRL);
    const auto legacyTrips=v.trails.transit;
    key(SDLK_T);
    check(v.legacyPair && v.paired && v.otherTransit.cars==legacyTrips.cars,"Lost T03.21 report");
    check(v.traffic.options().adaptive && s.ticks==p3::probeTick,"Cannot compare T03.21");
    key(SDLK_T);
    check(v.priorRules && v.traffic.members()[p3::probeUnit].wait==1836,"Lost T03.21");
    key(SDLK_F12); key(SDLK_T); key(SDLK_B,SDL_KMOD_SHIFT); advance(4200);
    check(v.traffic.complete() && s.ticks==3901,"Reference finish");
    choose(0); key(SDLK_T);
    check(s.ticks==3896 && v.observed()==3901 && v.watched==0 && v.rest &&
          v.clock.paused() && v.changes.size()==1,"Earlier finish changed observation time");
    const auto allCars=Members{}.set();
    check(v.paired && v.trails.transit.sum(allCars).parked.completeAt(500)==3896 &&
          v.otherTransit.sum(allCars).parked.completeAt(500)==3901,"Observation overwrote finish");
    key(SDLK_T);
    check(s.ticks==3901 && v.observed()==3901 && v.baseline,"Lost later finish");
    std::printf("P3 tracking: 1000 picks, 500 full trails, same-tick comparison, controls and unequal finishes passed\n");
    // Hit tests use SDL logical coordinates, with independent screen bounds
    // here so an off-by-one car or a stale camera changes the expected IDs.
    const auto pointer=[&](Uint32 type,float x,float y) {
        SDL_Event event{};
        event.type=type;
        if (type==SDL_EVENT_MOUSE_MOTION) {
            event.motion.x=x; event.motion.y=y;
        } else {
            event.button.button=SDL_BUTTON_LEFT; event.button.clicks=1;
            event.button.x=x; event.button.y=y;
        }
        v.event(event);
    };
    const auto beginBox=[&](float x,float y,float endX,float endY) {
        pointer(SDL_EVENT_MOUSE_BUTTON_DOWN,x,y);
        pointer(SDL_EVENT_MOUSE_MOTION,endX,endY);
    };
    const auto lift=[&](float x,float y) { pointer(SDL_EVENT_MOUSE_BUTTON_UP,x,y); };
    const auto release=[&](SDL_Keycode code) {
        SDL_Event event{};
        event.type=SDL_EVENT_KEY_UP; event.key.key=code;
        v.event(event);
    };
    const auto expectedBox=[&](float x1,float y1,float x2,float y2) {
        Members expected;
        for (unsigned i=0;i<p3::count;++i) {
            const auto p=v.poses.sample(i,v.alpha,v.smooth).center;
            const float x=480+(float(p.x)-v.cx)*v.scale;
            const float y=v.midY()+(float(p.y)-v.cy)*v.scale;
            if (x>=x1 && x<=x2 && y>=y1 && y<=y2 && x>=0 && x<960 && y>=60 &&
                y<60+v.area().h && !(v.selected() && x>=v.panelLeft() &&
                x<v.panelLeft()+294 && y>=78 && y<272)) expected.set(i);
        }
        return expected;
    };
    key(SDLK_M);
    auto& pickSet=v.selection;
    const auto firstTeam=pickSet.groups[0],secondTeam=pickSet.groups[1];
    const auto both=firstTeam.ids|secondTeam.ids;
    std::printf("P3 groups: tick=%u team1=%zu team2=%zu combined=%zu\n",
                s.ticks,firstTeam.ids.count(),secondTeam.ids.count(),both.count());
    check(s.ticks==460 && v.clock.paused() && firstTeam.ids.count()>1 && secondTeam.ids.count()>1 &&
          (firstTeam.ids&secondTeam.ids).none() && pickSet.ids==firstTeam.ids &&
          pickSet.active==0 && v.watched==firstTeam.primary,"Practice roster");
    show("groups-demo.png");
    key(SDLK_I);
    check(expectedBox(119,115,409,317)==firstTeam.ids &&
          expectedBox(551,303,841,505)==secondTeam.ids,"Practice bounds");
    beginBox(409,317,119,115);
    check(pickSet.box.visible() && !v.selected() && v.boxed()==firstTeam.ids,"Reverse drag preview");
    show("groups-box.png");
    lift(119,115);
    check(pickSet.ids==firstTeam.ids && !pickSet.box.pressed,"Reverse box hit");
    key(SDLK_I);
    beginBox(119,115,409,317); lift(409,317);
    check(pickSet.ids==firstTeam.ids,"Drag direction changed roster");
    key(SDLK_LSHIFT,SDL_KMOD_SHIFT);
    beginBox(551,303,841,505); lift(841,505); release(SDLK_LSHIFT);
    check(pickSet.ids==both && v.watched==firstTeam.primary,"Shift box did not union IDs");
    key(SDLK_LSHIFT,SDL_KMOD_SHIFT);
    beginBox(841,505,551,303); lift(551,303); release(SDLK_LSHIFT);
    check(pickSet.ids==both && v.watched==firstTeam.primary,"Duplicate IDs after overlap");
    key(SDLK_3,SDL_KMOD_CTRL); release(SDLK_LCTRL);
    show("groups-union.png");
    key(SDLK_N);
    check(pickSet.ids==both && v.watched!=firstTeam.primary && aligned(),"Next within group");
    key(SDLK_N,SDL_KMOD_SHIFT); release(SDLK_LSHIFT);
    check(v.watched==firstTeam.primary,"Previous within group");
    key(SDLK_2,SDL_KMOD_ALT); release(SDLK_LALT);
    check(pickSet.ids==secondTeam.ids && v.watched==secondTeam.primary,"Alt recall");
    key(SDLK_1,SDL_KMOD_SHIFT); release(SDLK_LSHIFT);
    check(pickSet.ids==both && v.watched==secondTeam.primary,"Keep primary on merge");
    key(SDLK_LCTRL,SDL_KMOD_CTRL);
    click(slotBox(3).x+8,686); release(SDLK_LCTRL);
    key(SDLK_I);
    key(SDLK_4,SDL_KMOD_CTRL); release(SDLK_LCTRL);
    click(slotBox(3).x+8,686);
    check(pickSet.ids==both && v.watched==secondTeam.primary,"Click save and recall");
    click(slotBox(0).x+10,680);
    key(SDLK_LSHIFT,SDL_KMOD_SHIFT); click(slotBox(1).x+10,690); release(SDLK_LSHIFT);
    check(pickSet.ids==both && v.watched==firstTeam.primary,"Click merge");
    key(SDLK_C);
    check(v.following && aligned(),"Follow primary");
    key(SDLK_T);
    check(v.baseline && v.following && s.ticks==460 && pickSet.ids==both &&
          pickSet.groups[2].ids==both && v.watched==firstTeam.primary,"Replay lost group");
    key(SDLK_T);
    check(!v.baseline && pickSet.ids==both && v.watched==firstTeam.primary,"Return lost group");
    key(SDLK_C);
    const auto timedRecall=[&](Uint64 ns) {
        SDL_Event event{};
        event.type=SDL_EVENT_KEY_DOWN; event.key.key=SDLK_1;
        event.key.mod=SDL_KMOD_ALT; event.key.timestamp=ns;
        v.event(event);
    };
    v.focus(92,90); const float prevCx=v.cx;
    timedRecall(1'000'000'000);
    check(v.cx==prevCx && pickSet.ids==firstTeam.ids,"Single recall moved camera");
    timedRecall(1'200'000'000); release(SDLK_LALT);
    check(v.cx<64.5f && !v.following,"Double recall did not find first team");
    click(slotBox(1).x+12,691,2);
    check(v.cx>64.5f && pickSet.ids==secondTeam.ids,"Double click did not find second team");
    key(SDLK_A);
    check(pickSet.ids.all() && v.watched==secondTeam.primary,"Select all lost primary");
    for (unsigned n=0;n<groupCount;++n) {
        const auto number=SDL_Keycode(SDLK_0+digit(n));
        key(number,SDL_KMOD_CTRL); release(SDLK_LCTRL);
        key(SDLK_I); key(number,SDL_KMOD_ALT); release(SDLK_LALT);
        check(pickSet.ids.all() && pickSet.active==int(n),"Ten-slot round trip");
    }
    check(s.ticks==460 && v.changes.empty() && !s.blocks && v.plan.mode()==Mode::scheduled,
          "Modified digits changed road plan");
    key(SDLK_1); check(s.blocks==1 && v.changes.size()==1,"Road shortcut intercepted");
    key(SDLK_0); check(!s.blocks && v.changes.size()==2,"Road clear intercepted");
    key(SDLK_R);
    check(!v.selected() && !pickSet.showSlots() && !pickSet.box.pressed,"Groups survived restart");
    advance(460); v.update(StepClock::period/(2*rates[v.rate]));
    choose(87);
    key(SDLK_LSHIFT,SDL_KMOD_SHIFT);
    const auto pointClick=[&](unsigned i) {
        const auto p=v.point(i);
        v.focus(float(p.x),float(p.y));
        click(v.screenX(p.x),v.screenY(p.y));
    };
    pointClick(88);
    check(pickSet.ids.count()==2 && pickSet.ids[88] && v.watched==87,"Shift click add");
    pointClick(87);
    check(pickSet.ids.count()==1 && v.watched==88,"Primary not replaced after removal");
    pointClick(88); release(SDLK_LSHIFT);
    check(!v.selected() && !pickSet.ids.any(),"Last member not removed");
    choose(87); key(SDLK_2,SDL_KMOD_CTRL); release(SDLK_LCTRL);
    key(SDLK_9,SDL_KMOD_ALT); release(SDLK_LALT);
    check(v.watched==87 && pickSet.ids.count()==1,"Empty recall cleared selection");
    const float panel=v.panelLeft();
    beginBox(panel+25,110,500,400); lift(500,400);
    check(v.watched==87 && pickSet.ids.count()==1,"Panel leaked to map");
    beginBox(180,335,770,590);
    SDL_Event blur{};
    blur.type=SDL_EVENT_WINDOW_FOCUS_LOST; v.event(blur);
    blur.type=SDL_EVENT_WINDOW_FOCUS_GAINED; v.event(blur);
    lift(770,590);
    check(!pickSet.box.pressed && pickSet.ids.count()==1,"Stale selection after focus loss");
    beginBox(1,555,1190,12);
    const auto visible=expectedBox(1,60,960,555);
    lift(1190,12);
    check(pickSet.ids==visible && visible.any(),"HUD or hidden vehicles selected");
    key(SDLK_I); key(SDLK_2,SDL_KMOD_ALT); release(SDLK_LALT);
    check(pickSet.ids.count()==1 && v.watched==87,"Saved IDs drifted");
    key(SDLK_F6);
    check(!pickSet.showSlots(),"Selection leaked between presets");
    const auto initial=v.point(87);
    v.focus(float(initial.x),float(initial.y));
    const float downX=v.screenX(initial.x),downY=v.screenY(initial.y);
    pointer(SDL_EVENT_MOUSE_BUTTON_DOWN,downX,downY);
    advance(80); lift(downX+1,downY-1);
    check(v.watched==87 && pickSet.ids.count()==1,"Late release picked a different car");
    key(SDLK_F6);
    beginBox(240,160,440,380);
    advance(140);
    const auto moved=expectedBox(240,160,440,380);
    lift(440,380);
    check(pickSet.ids==moved && moved.any(),"Stale box targets during playback");
    advance(4300);
    check(v.traffic.complete() && pickSet.ids==moved,"Lost selection after parking");
    std::printf("P3 selection: drag, toggle, ten groups, focus, playback, reset and parked IDs passed\n");

    // The transit log is independent of selection and available for a
    // late pick, in classic scenes as well as the paired trials.
    const Members everyone=Members{}.set();
    const auto verifyDirections=[&] {
        for (unsigned d=0;d<2;++d) {
            Members side;
            for (unsigned i=0;i<p3::count;++i) if (v.traffic.side(i)==d) side.set(i);
            const auto summary=v.trails.transit.sum(side);
            const auto& expected=s.side[d];
            check(summary.size==expected.total && summary.wait==expected.waitTicks &&
                  summary.peak==expected.longest && summary.passed.count==expected.passed &&
                  summary.passed.first==expected.firstPass && summary.passed.last==expected.lastPass &&
                  summary.parked.count==expected.arrived &&
                  summary.parked.completeAt(summary.size)==expected.finish,"Direction totals disagree");
        }
    };
    verifyDirections();
    key(SDLK_U);
    check(v.transitVisible() && v.area().h==500 && !v.paired,"Live group display");
    key(SDLK_U); check(!v.transitVisible() && v.area().h==600,"Classic view not restored");
    key(SDLK_F12);
    Members delayed;
    for (unsigned i=350;i<p3::count;++i) delayed.set(i);
    const auto notStarted=v.trails.transit.sum(delayed);
    check(notStarted.size==150 && !notStarted.wait && !notStarted.passed.count &&
          !notStarted.parked.first && !notStarted.meanCs(),"Delayed release counted as waiting");
    key(SDLK_A); key(SDLK_T);
    check(v.paired && v.otherTransit.sum(delayed)==notStarted &&
          v.trails.transit.sum(delayed)==notStarted,"Late column changed in replay");
    verifyDirections();
    key(SDLK_G); check(!v.paired,"Control edit kept stale comparison");
    key(SDLK_P);
    check(s.ticks==1800 && v.paired && v.baseline && v.transitVisible() && v.clock.paused() &&
          pickSet.active==2 && pickSet.ids==both && both.count()==105 && v.changes.empty(),
          "Transit sample not matched to the M groups");
    const auto framed=[&] {
        const auto p=v.point(v.watched);
        const float px=v.screenX(p.x),py=v.screenY(p.y);
        return View::inside(px,py,v.area()) && py>v.area().y+40 &&
               !v.underPanel(px,py) && View::inside(v.screenX(64.5),v.screenY(64.5),v.area());
    };
    check(framed(),"Offscreen primary in transit demo");
    const auto partial22=v.trails.transit,partial23=v.otherTransit;
    const auto logTotals=[&](const char* sample,const TransitLog& log,const Members& team) {
        const auto t=log.sum(team);
        std::printf("P3 transit %s n=%u wait=%llu mean_cs=%llu peak=%u pass=%u first=%u out=%u parked=%u first_in=%u finish=%u\n",
                    sample,t.size,static_cast<unsigned long long>(t.wait),
                    static_cast<unsigned long long>(t.meanCs()),t.peak,t.passed.count,
                    t.passed.first,t.passed.completeAt(t.size),t.parked.count,
                    t.parked.first,t.parked.completeAt(t.size));
    };
    logTotals("mid22",partial22,both); logTotals("mid23",partial23,both);
    verifyDirections();
    show("transit-mid.png");
    key(SDLK_1,SDL_KMOD_ALT); release(SDLK_LALT);
    check(v.paired && pickSet.ids==firstTeam.ids && v.trails.transit.cars==partial22.cars &&
          v.otherTransit.cars==partial23.cars && s.ticks==1800,"Recall reused a group total");
    const auto sideA=partial22.sum(firstTeam.ids),sideB=partial22.sum(secondTeam.ids);
    const auto combined=partial22.sum(both);
    check(sideA.wait+sideB.wait==combined.wait && sideA.passed.count+sideB.passed.count==
          combined.passed.count && sideA.parked.count+sideB.parked.count==combined.parked.count &&
          combined.peak==std::max(sideA.peak,sideB.peak) &&
          combined.meanCs()==(combined.wait*8+52)/105,"Mixed convoy aggregate");
    key(SDLK_2,SDL_KMOD_SHIFT); release(SDLK_LSHIFT);
    key(SDLK_T);
    check(!v.baseline && v.paired && pickSet.ids==both && s.ticks==1800 &&
          v.trails.transit.cars==partial23.cars && v.otherTransit.cars==partial22.cars,
          "Rule switch changed event times");
    key(SDLK_K); check(!v.transitVisible() && v.paired,"Road plan lost data");
    key(SDLK_U); check(v.transitVisible() && v.paired,"Transit panel lost data");
    key(SDLK_SPACE); advance(1);
    check(s.ticks==1801 && !v.paired && v.transitVisible(),"Stale second row after play");
    show("transit-live.png");
    key(SDLK_P,SDL_KMOD_SHIFT); release(SDLK_LSHIFT);
    check(v.traffic.complete() && v.paired && s.ticks==3395 && v.baseline &&
          pickSet.ids==both && v.clock.paused(),"Finish sample lost group");
    check(framed(),"Offscreen primary at finish");
    show("transit-end.png");
    key(SDLK_T); key(SDLK_F);
    const auto final23=v.trails.transit,final22=v.otherTransit;
    logTotals("end22",final22,both); logTotals("end23",final23,both);
    logTotals("east22",final22,firstTeam.ids); logTotals("east23",final23,firstTeam.ids);
    logTotals("west22",final22,secondTeam.ids); logTotals("west23",final23,secondTeam.ids);
    check(v.paired && !v.baseline && final23.sum(everyone).wait==815962 &&
          final22.sum(everyone).wait==814972 && final23.sum(both).parked.count==105 &&
          final22.sum(both).parked.count==105,"Whole trial wait or arrival mismatch");
    verifyDirections();

    // Reconstruct events from completed edges and stationary frames without
    // consulting the window history, stop counters or saved pass timestamps.
    const auto verifyEvents=[&](bool adaptive,const TransitLog& mid,const TransitLog& end) {
        auto options=p3::roster(p3::Trial::east);
        options.adaptive=adaptive;
        p3::Crossing replay(v.grid,options);
        p3::RoadPlan schedule(Mode::scheduled);
        std::array<Journey,p3::count> expected{};
        std::array<unsigned,p3::count> streak{};
        for (unsigned tick=1;tick<=3395;++tick) {
            replay.tick(true); schedule.apply(replay);
            for (unsigned i=0;i<p3::count;++i) {
                auto& item=expected[i];
                if (item.parked) continue;
                const auto& car=replay.members()[i];
                const auto& m=car.motion;
                if (m.from==m.to) {
                    ++item.wait; item.peak=std::max(item.peak,++streak[i]);
                    continue;
                }
                streak[i]=0;
                if (m.part!=m.duration) continue;
                if (!item.passed && m.to==p3::exitCell(replay.side(i))) item.passed=tick;
                if (item.passed && m.to==car.goal) item.parked=tick;
            }
            if (tick==1800) check(expected==mid.cars,"Midpoint per-car transit mismatch");
        }
        check(replay.complete() && expected==end.cars,"Final per-car transit mismatch");
    };
    verifyEvents(false,partial22,final22);
    verifyEvents(true,partial23,final23);
    key(SDLK_R);
    const auto emptyReport=v.trails.transit.sum(everyone);
    check(!v.paired && !v.transitVisible() && !emptyReport.wait && !emptyReport.parked.count &&
          !emptyReport.passed.first && !v.trails.transit.sum({}).meanCs(),"Stale transit record");
    for (const auto scenario:{SDLK_F10,SDLK_F11}) {
        key(scenario,SDL_KMOD_SHIFT); release(SDLK_LSHIFT);
        advance(940);
        const auto openLog=v.trails.transit;
        verifyDirections();
        key(SDLK_A); key(SDLK_T);
        check(v.reference && v.baseline && v.paired && v.observed()==940 &&
              v.otherTransit.cars==openLog.cars && !s.blocks,"Open group comparison");
        verifyDirections();
    }
    key(SDLK_F1); key(SDLK_U);
    check(v.transitVisible() && !v.selected() && !v.paired && v.area().h==500,
          "Unselected classic report");
    key(SDLK_A); click(320,610);
    check(pickSet.ids.all() && !v.comparison(),"Classic report click picked a car");
    key(SDLK_U); check(v.area().h==600 && pickSet.ids.all(),"Classic report changed selection");
    std::printf("P3 transit: 2000 vehicle records verified, live, regroup, controls and unequal finishes passed\n");
    const auto rightClick=[&](float x,float y) {
        SDL_Event ev{};
        ev.type=SDL_EVENT_MOUSE_BUTTON_DOWN; ev.button.button=SDL_BUTTON_RIGHT;
        ev.button.x=x; ev.button.y=y;
        v.event(ev);
        ev.type=SDL_EVENT_MOUSE_BUTTON_UP;
        v.event(ev);
    };
    const auto onMap=[&](SDL_FRect chart,Cell p) {
        rightClick(chart.x+(p.x+.5f)*chart.w/128,chart.y+(p.y+.5f)*chart.h/128);
    };
    using Status=p3::RallyStatus;
    key(SDLK_F1);
    onMap(radar,{82,31});
    check(v.notice.status==Status::empty && v.traffic.rallies().empty(),"No selection");
    key(SDLK_A); onMap(radar,{44,109});
    check(v.notice.accepted.count()==250 && v.orders.empty(),"Classic radar order");
    key(SDLK_D);
    check(v.clock.paused() && s.ticks==460 && v.orders.size()==1 &&
          v.orders.front().ids==firstTeam.ids && v.notice.accepted==firstTeam.ids &&
          v.traffic.rallies().front().reserved.size()==68,"Rally demo");
    show("rally-plan.png");
    rightClick(v.panelLeft()+20,130); rightClick(448,610); rightClick(1040,roadList+6);
    check(v.changes.size()==1 && !s.blocks,"HUD forwarded an order");
    onMap(smallMap,{44,109});
    check(v.notice.status==Status::wrongSide,"Wrong bank");
    onMap(smallMap,{127,31});
    check(v.notice.status==Status::invalid && v.orders.size()==1,"Cliff changed order");
    const auto initialBays=v.traffic.rallies()[0].reserved;
    onMap(smallMap,{116,50});
    check(v.orders.size()==2 && v.orders.back().target==Cell{116,50} &&
          v.traffic.rallies().size()==1,"Small map replacement");
    rightClick(v.screenX(82.5),v.screenY(31.5));
    check(v.orders.size()==3 && v.orders.back().target==Cell{82,31} &&
          v.traffic.rallies()[0].reserved==initialBays && pickSet.ids==firstTeam.ids &&
          s.ticks==460 && v.clock.paused(),"Field replacement");
    key(SDLK_2,SDL_KMOD_SHIFT); release(SDLK_LSHIFT);
    check(!v.noticeLeft,"New selection shows the previous command result");
    onMap(smallMap,{44,109});
    check(v.notice.accepted==secondTeam.ids && v.requested==105 && v.orders.size()==4,
          "Mixed selection redirected the wrong cars");
    key(SDLK_G); key(SDLK_1); key(SDLK_B);
    key(SDLK_2,SDL_KMOD_ALT); release(SDLK_LALT);
    key(SDLK_SPACE); advance(40); key(SDLK_G); advance(320); key(SDLK_SPACE);
    const auto commanded=v.trails.transit;
    key(SDLK_T); key(SDLK_T);
    check(s.ticks==820 && v.paired && !v.baseline && v.orders.size()==4 &&
          v.changes.size()==8 && v.traffic.rallies().size()==2 &&
          v.traffic.rallies()[0].members==firstTeam.ids &&
          v.traffic.rallies()[1].members==secondTeam.ids && pickSet.ids==secondTeam.ids &&
          v.trails.transit.cars==commanded.cars && !v.replaySkipped && v.open && s.blocks==1,
          "Replay with controls or a different selection");
    key(SDLK_D); key(SDLK_SPACE); advance(740); key(SDLK_SPACE);
    const auto underway=v.trails.transit.sum(firstTeam.ids);
    check(s.ticks==1200 && underway.parked.count && underway.parked.count<68,"Rally in progress");
    show("rally-run.png");
    key(SDLK_D,SDL_KMOD_SHIFT); release(SDLK_LSHIFT);
    check(v.traffic.complete() && v.clock.paused() && v.traffic.rallies()[0].reserved.empty(),
          "Unfinished rally");
    const auto gathered=v.trails.transit.sum(firstTeam.ids);
    for (unsigned i=0;i<p3::count;++i) {
        const auto& trip=v.trails.transit.cars[i];
        const auto& referenceTrip=final23.cars[i];
        check(trip.passed==referenceTrip.passed && trip.wait==referenceTrip.wait,"Gate or wait drift");
        if (!firstTeam.ids[i]) check(trip==referenceTrip,"Unselected arrival changed");
        else {
            const auto& car=v.traffic.members()[i];
            const auto dx=car.goal.x-82,dy=car.goal.y-31;
            check(car.motion.to==car.goal && dx*dx+dy*dy<=p3::rallyRadius*p3::rallyRadius,
                  "Parked outside rally area");
        }
    }
    show("rally-end.png");
    onMap(smallMap,{116,50});
    check(v.notice.status==Status::committed && v.orders.size()==1,"Parked order");
    key(SDLK_T);
    check(v.paired && v.baseline && v.replaySkipped>0,"Replay hid committed vehicles");
    key(SDLK_T);
    check(!v.replaySkipped && v.trails.transit.sum(firstTeam.ids)==gathered,"Rally replay drift");
    std::printf("P3 rally: demo=%u at1200=%u passed=%u parked=%u original=%u finish=%u others=432\n",
                gathered.size,underway.parked.count,gathered.passed.last,gathered.parked.last,
                final23.sum(firstTeam.ids).parked.last,s.ticks);
    key(SDLK_R);
    check(v.changes.empty() && v.orders.empty() && !v.noticeLeft && !v.replaySkipped &&
          v.traffic.rallies().empty() && !v.selected(),"Reset left rally state");
    // Aiming is read-only, including when a replacement cannot fit.
    const auto hover=[&](float x,float y) {
        SDL_Event ev{};
        ev.type=SDL_EVENT_MOUSE_MOTION;
        ev.motion.x=x; ev.motion.y=y;
        v.event(ev);
        return v.preview();
    };
    key(SDLK_Y);
    check(v.preview() && v.preview()->plan.status==Status::accepted &&
          v.preview()->plan.eligible==firstTeam.ids && v.preview()->cell==Cell{82,31} &&
          v.orders.empty() && v.traffic.rallies().empty() && s.ticks==460,"Aim only");
    const auto suggested=v.preview()->plan;
    show("aim.png");
    check(!hover(v.panelLeft()+10,90) && !hover(224,610),"Aim through panels");
    key(SDLK_RETURN);
    check(v.orders.empty(),"Confirm behind panel");
    v.focus(81,42);
    const auto* tight=hover(smallMap.x+98.5f*smallMap.w/128,smallMap.y+44.5f*smallMap.h/128);
    check(tight && tight->plan.status==Status::noRoom && tight->plan.eligible==firstTeam.ids &&
          tight->plan.capacity<68 && tight->plan.slots.size()==tight->plan.capacity,
          "Not enough room forecast");
    const auto available=tight->plan.capacity;
    show("aim-full.png");
    key(SDLK_RETURN);
    check(v.notice.status==Status::noRoom && v.orders.empty() && !v.preview(),"Rejected aim");
    const auto* opposite=hover(smallMap.x+12.5f*smallMap.w/128,smallMap.y+90.5f*smallMap.h/128);
    check(opposite && opposite->plan.status==Status::wrongSide,"Opposite approach");
    v.focus(74.5f,47.5f);
    const auto* again=hover(v.screenX(82.5),v.screenY(31.5));
    check(again && again->plan.slots==suggested.slots,"Mouse aim changed slots");
    key(SDLK_RETURN);
    check(v.notice.accepted==suggested.eligible && v.orders.size()==1 &&
          v.traffic.rallies()[0].reserved==suggested.slots && !v.preview(),"Confirm differs");
    key(SDLK_2,SDL_KMOD_SHIFT); release(SDLK_LSHIFT);
    const float rx=smallMap.x+116.5f*smallMap.w/128,ry=smallMap.y+50.5f*smallMap.h/128;
    const auto* mixedAim=hover(rx,ry);
    check(mixedAim && mixedAim->plan.eligible==firstTeam.ids && v.requested==68 &&
          v.traffic.rallies()[0].reserved==suggested.slots,"Replacement changed old order");
    const auto replacement=mixedAim->plan.slots;
    rightClick(rx,ry);
    check(v.requested==105 && v.notice.accepted==firstTeam.ids &&
          v.traffic.rallies()[0].reserved==replacement,"Minimap prediction mismatch");
    hover(rx,ry);
    SDL_Event leave{};
    leave.type=SDL_EVENT_WINDOW_MOUSE_LEAVE; v.event(leave);
    check(!v.preview(),"Stale aim on leave");
    key(SDLK_Y); key(SDLK_SPACE); advance(740); key(SDLK_SPACE);
    const auto* later=v.preview();
    check(later && later->plan.eligible.any() && later->plan.eligible.count()<68 &&
          v.orders.empty() && s.ticks==1200,"Stale eligibility after entry");
    const auto leftToSend=later->plan.eligible;
    key(SDLK_RETURN);
    check(v.notice.accepted==leftToSend,"Admission changed preview");
    key(SDLK_Y); key(SDLK_R);
    check(!v.preview() && v.changes.empty(),"Stale hint after reset");
    std::printf("P3 preview: ready=%zu free=%u tight=%u later=%zu staged=0\n",
                suggested.eligible.count(),suggested.capacity,available,leftToSend.count());
    key(SDLK_D);
    const auto beforeLab=v.trails.transit;
    key(SDLK_E);
    auto& lab=v.driveLab;
    const auto labSteps=[&](unsigned count) {
        while (count--) v.update(StepClock::period/DriveTrial::speeds[lab.rate]);
    };
    labSteps(65);
    key(SDLK_SPACE);
    check(lab.visible && lab.paused && lab.run().tick==65 && s.ticks==460 &&
          v.orders.size()==1 && v.clock.paused(),"Drive trial advanced the crossing");
    show("drive.png");
    const auto carPoint=lab.pose(6);
    click(float(carPoint.x),float(carPoint.y));
    check(lab.watched==6,"Pick a moving drive car");
    key(SDLK_G); key(SDLK_T); key(SDLK_TAB);
    key(SDLK_F6);
    const auto savedPair=lab.live;
    key(SDLK_SPACE); labSteps(80);
    const auto heldPair=lab.live;
    check(heldPair.runs[0].released==savedPair.runs[0].released &&
          heldPair.runs[1].released==savedPair.runs[1].released,"Drive gate still admitting");
    key(SDLK_R); key(SDLK_T); key(SDLK_N); key(SDLK_F9);
    check(lab.paused && lab.shown==1 && lab.watched==6 && !lab.live.open &&
          lab.live.runs==savedPair.runs && lab.live.previous==savedPair.previous,"Drive bookmark");
    key(SDLK_SPACE); labSteps(80);
    check(lab.live.runs==heldPair.runs,"Drive replay changed");
    key(SDLK_G); labSteps(4600);
    check(lab.live.done(),"Drive restart stalled");
    key(SDLK_R); labSteps(4600);
    check(lab.live.done() && lab.live.runs[0].tick!=lab.live.runs[1].tick,"Drive comparison");
    show("drive-end.png");
    std::printf("T03 drive: SDL brisk=%u steady=%u controls, bookmark and replay passed\n",
                lab.live.runs[0].tick,lab.live.runs[1].tick);
    key(SDLK_E);
    check(!lab.visible && s.ticks==460 && v.clock.paused() && v.orders.size()==1 &&
          v.trails.transit.cars==beforeLab.cars && pickSet.ids==firstTeam.ids,
          "Experiment changed group or simulation");
    const auto paintSample=[&](bool present) {
        if (present) require(SDL_RenderPresent(r));
        else drawPass(r,art,v);
    };
    const auto quiet=[](unsigned) { return false; };
    key(SDLK_Y);
    const auto holdStep=s.ticks;
    samplePass(v,"p3","idle",paintSample,quiet);
    check(s.ticks==holdStep && v.orders.empty(),"Idle sample changed traffic");
    samplePass(v,"p3","aim",paintSample,[&](unsigned i) {
        hover(v.screenX(77.5+i%9),v.screenY(30.5+i%4));
        return true;
    });
    check(s.ticks==holdStep && v.orders.empty(),"Preview profiling emitted commands");
    key(SDLK_RETURN); key(SDLK_SPACE);
    samplePass(v,"p3","rolling",paintSample,quiet);
    check(s.ticks>holdStep && v.orders.size()==1,"Rolling sample did not execute order");
    key(SDLK_ESCAPE); check(!v.running,"Window exit");
    std::printf("P3 SDL: 500 parked at %u, %u switches, closure, controls and presets passed\n",
                finish,classicTurns);
}
} // namespace wi::client::cross
