#include "p2_view.hpp"
#include "pass_sample.hpp"
#include <cstdio>

namespace wi::client::pass {
void smoke(SDL_Renderer* r,const Art& art,View& v) {
    const auto check=[](bool ok,const char* why) {
        if (!ok) throw std::runtime_error(why);
    };
    auto key=[&](SDL_Keycode k,SDL_Keymod mod=SDL_KMOD_NONE) {
        SDL_Event e{};
        e.type=SDL_EVENT_KEY_DOWN; e.key.key=k; e.key.mod=mod;
        v.event(e);
    };
    const auto advance=[&](unsigned steps) {
        while (steps--) v.update(StepClock::period/rates[v.rate]);
    };
    auto show=[&](const char* name) {
        drawPass(r,art,v);
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> image(
            SDL_RenderReadPixels(r,nullptr),SDL_DestroySurface);
        require(image && SDL_SavePNG(image.get(),name));
        require(SDL_RenderPresent(r));
    };
    check(v.column.members().size()==500 && v.column.serial()==2,"Missing mass order");
    check(v.smooth && v.column.routes()==flow::Routes::octile,"Eight-way default");
    key(SDLK_D); advance(16);
    check(v.column.routes()==flow::Routes::axial && v.column.stats().ticks==16,"Four-way replay");
    key(SDLK_D);
    check(v.column.routes()==flow::Routes::octile && !v.column.stats().ticks,"Eight-way reset");
    key(SDLK_SPACE); advance(3);
    check(!v.column.stats().ticks,"Pause advanced");
    key(SDLK_SPACE); key(SDLK_G); advance(240);
    check(v.column.stats().blocked>0 && v.column.stats().passed==0,"Gate closed");
    key(SDLK_G); advance(40);
    check(v.column.stats().passed>0,"Gate did not release");
    SDL_Event e{};
    e.type=SDL_EVENT_MOUSE_BUTTON_DOWN; e.button.button=SDL_BUTTON_LEFT;
    e.button.x=radar.x+radar.w; e.button.y=radar.y+80;
    v.event(e); check(v.cx==64.5f,"Radar border");
    e.button.x-=4; v.event(e);
    check(v.cx>70,"Radar focus");
    e={}; e.type=SDL_EVENT_MOUSE_WHEEL; e.wheel.y=3;
    e.wheel.mouse_x=centerX; e.wheel.mouse_y=centerY;
    v.event(e);
    check(v.scale>16,"Zoom");
    key(SDLK_F); key(SDLK_TAB);
    check(v.scale==10 && v.cx==64.5f && rates[v.rate]==16,"Camera or speed");
    key(SDLK_M); advance(10);
    check(v.merge==flow::Merge::oldest && v.column.stats().ticks==10,"Merge mode");
    key(SDLK_M); check(v.merge==flow::Merge::pressure,"Load mode");
    key(SDLK_M); check(v.merge==flow::Merge::pairs,"Pairs mode");
    key(SDLK_P); advance(10);
    check(v.budget==p2::full && v.column.stats().planning==1,"Baseline");
    key(SDLK_P); key(SDLK_R);
    check(v.open && v.budget==p2::sliced && !v.column.stats().ticks,"Restart");
    advance(640);
    check(v.column.stats().passed>0 && v.column.stats().passed<500,"No crossing");
    e.wheel.y=-1; v.event(e);
    show("passage.png");
    const auto right=[&](float x,float y) {
        SDL_Event b{};
        b.type=SDL_EVENT_MOUSE_BUTTON_DOWN; b.button.button=SDL_BUTTON_RIGHT;
        b.button.x=x; b.button.y=y;
        v.event(b);
    };
    key(SDLK_SPACE);
    const auto before=v.column.stats();
    const auto serial=v.column.serial();
    right(radar.x+radar.w,radar.y+90);
    check(v.cue==Cue::quiet,"Outside radar");
    right(centerX-100,centerY);
    check(v.cue==Cue::invalid && v.column.serial()==serial,"West click");
    right(centerX+40*v.scale,centerY-26*v.scale);
    check(v.column.rally()==p2::north && v.column.serial()==serial+1 &&
          v.column.stats().passed==before.passed && !v.column.stats().arrived &&
          !v.dragging && v.cue==Cue::changed,"Map order");
    advance(2);
    check(v.column.stats().ticks==before.ticks && v.clock.paused(),"Paused order advanced time");
    key(SDLK_SPACE); advance(190);
    show("rally.png");
    key(SDLK_H);
    check(v.cx>64.5f && v.cy<64.5f,"Find rally");
    key(SDLK_N);
    check(v.column.rally()==p2::south,"South preset");
    right(radar.x+104.5f*radar.w/128,radar.y+38.5f*radar.h/128);
    check(v.column.rally()==p2::north,"Radar order");
    key(SDLK_C);
    check(v.cue==Cue::unchanged && v.column.serial()==serial+3,"Repeat cancelled route");
    advance(p2::timeout);
    check(v.column.stats().arrived==500 && v.settled,"Live orders did not complete");
    key(SDLK_B);
    check(!v.settled && !v.column.complete() && v.column.rally()==p2::rally &&
          v.column.stats().passed==500,"Wake settled column");
    advance(p2::timeout);
    check(v.column.complete() && v.column.stats().passed==500,"Resettlement");
    key(SDLK_J);
    check(v.cx==46.5f && v.cy==64.5f && v.scale==32 && rates[v.rate]==1,"Feeder detail");
    key(SDLK_R); advance(375); v.update(StepClock::period/4);
    show("passage-detail.png");
    key(SDLK_SPACE);
    const auto t=v.column.stats().ticks;
    const auto beforeComparison=v.column.members().front().motion;
    key(SDLK_V); advance(4);
    check(!v.smooth && v.column.stats().ticks==t && v.alpha==.25 &&
          beforeComparison==v.column.members().front().motion,"Comparison changed simulation");
    drawPass(r,art,v);
    key(SDLK_V); check(v.smooth && v.column.stats().ticks==t,"Restore smooth");
    key(SDLK_SPACE); advance(p2::timeout);
    check(v.column.stats().arrived==500 && v.settled,"Incomplete run");
    // Stop on a live picture. Mouse hit testing must use its interpolated
    // centers, including after panning, rather than a logical end tile.
    key(SDLK_R); key(SDLK_F); advance(640); key(SDLK_SPACE);
    e.wheel.y=-1; v.event(e);
    auto left=[&](float x,float y,bool down) {
        SDL_Event a{};
        a.type=down?SDL_EVENT_MOUSE_BUTTON_DOWN:SDL_EVENT_MOUSE_BUTTON_UP;
        a.button.button=SDL_BUTTON_LEFT;
        a.button.x=x; a.button.y=y; v.event(a);
    };
    auto motion=[&](float x,float y) {
        SDL_Event a{};
        a.type=SDL_EVENT_MOUSE_MOTION; a.motion.x=x; a.motion.y=y; v.event(a);
    };
    check(v.selected.all() && v.groups[0].none(),"Selection reset");
    key(SDLK_0); key(SDLK_C);
    check(v.cue==Cue::empty && v.column.serial()==2,"No selection issued an order");
    left(30,80,true); motion(438,333);
    check(v.boxing && !v.dragging,"Marquee");
    show("selection.png");
    left(438,333,false);
    const auto first=v.selected;
    check(first.any() && !first.all(),"Box selection");
    key(SDLK_1,SDL_KMOD_CTRL); key(SDLK_C);
    check(v.groups[0]==first && v.column.grouped() && v.column.serial()==3,"Store north group");
    left(438,640,true); left(30,390,false);
    const auto second=v.selected;
    check(second.any() && (first&second).none(),"Reverse box");
    key(SDLK_2,SDL_KMOD_CTRL);
    right(radar.x+104.5f*radar.w/128,radar.y+87.5f*radar.h/128);
    check(v.column.serial()==4 && v.column.stats().ticks==640,"Paused subgroup order");
    key(SDLK_T);
    check(v.panel==Panel::timing && !v.response.started && v.response.total==second.count() &&
          v.response.issued==640,"Paused start timer");
    key(SDLK_1,SDL_KMOD_SHIFT);
    check(v.selected==(first|second),"Group union");
    key(SDLK_1);
    check(v.selected==first && v.active==0 && v.shownGoal()==p2::north,"Recall stable IDs");
    key(SDLK_SPACE); key(SDLK_TAB); key(SDLK_TAB); advance(480);
    check(v.response.started>0 && v.response.first>0 && v.response.total==second.count() &&
          v.response.issued==640,"Timer followed a selection change");
    show("response.png");
    key(SDLK_T);
    show("groups.png");
    const auto order=v.column.serial();
    key(SDLK_I);
    check(v.panel==Panel::diagnostics && v.selected==first && v.column.serial()==order,"Stats changed group");
    drawPass(r,art,v);
    key(SDLK_I);
    check(v.panel==Panel::selection && v.active==0,"Restore group panel");
    key(SDLK_SPACE);
    bool hit=false;
    for (unsigned i=0;i<p2::count;++i) {
        const auto pos=v.poses.sample(i,v.alpha,v.smooth).center;
        const float x=centerX+(float(pos.x)-v.cx)*v.scale;
        const float y=centerY+(float(pos.y)-v.cy)*v.scale;
        if (!View::inside(x,y,field)) continue;
        left(x,y,true); left(x,y,false);
        check(v.selected.count()==1 && v.selected[i],"Click on visible center");
        key(SDLK_LSHIFT,SDL_KMOD_SHIFT);
        left(x,y,true); left(x,y,false);
        check(v.selected.none(),"Shift deselect");
        hit=true; break;
    }
    check(hit,"No unit in field");
    key(SDLK_2);
    check(v.selected==second,"Moving recall");
    key(SDLK_SPACE); advance(p2::timeout);
    check(v.column.complete() && v.column.stats().passed==500,"Group arrival");
    for (unsigned i=0;i<p2::count;++i) {
        const auto& member=v.column.members()[i];
        const auto target=first[i]?p2::north:second[i]?p2::south:p2::rally;
        check(member.goal==target && member.arrived,"Unselected order overwritten");
    }
    check(v.response.total==v.response.started && v.response.first<=v.response.half &&
          v.response.half<=v.response.last,"Missed a start");
    const auto last=v.response.last;
    key(SDLK_N);
    check(v.cue==Cue::unchanged && v.response.last==last,"Duplicate order reset timing");
    key(SDLK_A); key(SDLK_B);
    check(v.selected.all() && !v.column.split(),"Regroup");
    key(SDLK_R);
    check(!v.response.total && v.groups[0].none() && v.groups[1].none() && v.selected.all(),
          "Stale timer or control groups");
    // The default handoff and the rebuild control start from the same state.
    key(SDLK_F); advance(640);
    v.selected.reset();
    for (unsigned i=0;i<p2::count;i+=5) v.selected.set(i);
    key(SDLK_C); key(SDLK_I); advance(120);
    const auto& counts=v.column.stats();
    check(v.panel==Panel::diagnostics && counts.candidates==36 && counts.inherited>0 &&
          counts.inherited<=counts.candidates,"First split counters");
    v.scale=16; v.focus(82,61);
    show("handoff.png");
    key(SDLK_F2);
    check(v.handoff==flow::Handoff::rebuild && !counts.ticks && !counts.inherited &&
          !counts.continued && v.selected.all(),"Rebuild reset");
    key(SDLK_I);
    // Reproduce the T03.13 paired transit sample with its original policy.
    key(SDLK_F); advance(640);
    v.selected.reset();
    for (unsigned i=0;i<p2::count;i+=5) v.selected.set(i);
    key(SDLK_C); advance(480);
    key(SDLK_SPACE);
    v.selected.reset();
    for (unsigned i=0;i<p2::count && v.selected.count()<8;++i) {
        const auto& u=v.column.members()[i];
        const auto& m=u.motion;
        if (u.passed && m.from!=m.to && m.part<m.duration && u.exit.size()>=4)
            v.selected.set(i);
    }
    key(SDLK_T); key(SDLK_N);
    check(v.panel==Panel::timing && v.response.total==8 && v.column.stats().retained==24 &&
          !v.column.stats().diverted,"Invalid in-flight counters");
    v.scale=17; v.focus(94,73);
    drawPass(r,art,v);
    key(SDLK_SPACE); advance(45);
    check(v.column.stats().retained==24 && v.column.stats().diverted==8,
          "In-flight reroute panel");
    show("diversion.png");
    key(SDLK_T); key(SDLK_F2);
    check(v.handoff==flow::Handoff::carry && !counts.candidates,"Carry reset");
    key(SDLK_I);
    check(!v.column.stats().retained && !v.column.stats().diverted,"Stale booking counts");
    key(SDLK_D); key(SDLK_C);
    check(v.cue==Cue::baseline && v.column.rally()==p2::rally,"Baseline changed");
    advance(p2::timeout);
    check(v.column.stats().arrived==500 && v.column.stats().ticks==2426,"T03.8 replay");
    // Both presets stop BEFORE issuing a command, even from another
    // movement mode or while paused. Compare the live counters to the
    // scenario, and exercise pause, selection, duplicate and reset paths.
    for (auto k:{SDLK_F6,SDLK_F7}) {
        key(k);
        const unsigned tick=k==SDLK_F6?900:1400;
        check(v.clock.paused() && v.panel==Panel::queues && v.queues.units.empty() &&
              v.column.stats().ticks==tick && v.column.stats().passed==(tick==900?232u:372u) &&
              v.column.serial()==2 && v.selected.count()==100 && v.groups[0].none() &&
              v.routes==flow::Routes::octile && v.handoff==flow::Handoff::carry,
              "Wrong mixed split preset");
        for (unsigned i=0;i<p2::count;++i) check(v.selected[i]==(i%5==0),"Wrong preset roster");
        key(SDLK_C); advance(12);
        check(v.queues.issued==tick && v.queues.last==tick && v.queues.units.size()==500,
              "Paused queue charged time");
        key(SDLK_SPACE); advance(160);
        key(SDLK_C); key(SDLK_A); key(SDLK_Q); advance(10); key(SDLK_Q);
        check(v.panel==Panel::queues && v.queues.issued==tick && v.queues.last==tick+170 &&
              v.column.serial()==3,"Queue counters followed the visible panel");
        if (tick==1400) show("queues.png");
        advance(p2::timeout);
        unsigned gates=0,yields=0;
        for (const auto& q:v.queues.units) {
            gates+=q.gate;
            yields+=q.yielding!=0;
        }
        check(v.column.complete() && gates && yields==v.column.yielding() &&
              v.queues.last==v.column.stats().ticks,"Missing gate or yield time");
        key(SDLK_I); check(v.panel==Panel::diagnostics,"Queue overlay conflict");
        key(SDLK_N);
        check(v.queues.issued==v.column.stats().ticks && v.queues.units[0].stopped()==0,
              "New command did not reset queue counters");
    }
    key(SDLK_R);
    check(v.queues.units.empty() && v.panel==Panel::selection,"Stale queue data");
    for (auto target:{SDLK_C,SDLK_N}) {
        key(SDLK_F8);
        check(v.clock.paused() && v.settled && v.column.complete() && v.selected.count()==250 &&
              v.column.stats().ticks==1977 && v.panel==Panel::parking && v.queues.units.empty(),
              "Parked departure preset");
        for (unsigned i=0;i<p2::count;++i) check(v.selected[i]==(i%2==0),"Wrong parked roster");
        key(target); advance(3);
        check(!v.column.complete() && v.queues.last==1977 && !v.queues.parking(v.column).longest,
              "Paused departure");
        key(SDLK_SPACE); advance(1);
        const auto start=v.queues.parking(v.column);
        check(start.unbooked==250 && !start.booked && start.longest==1,"Unbooked snapshot");
        advance(89); key(SDLK_SPACE);
        const auto waiting=v.queues.parking(v.column);
        check(waiting.booked && waiting.next && waiting.longest && waiting.yielding,
              "Parking counters");
        key(SDLK_A);
        if (target==SDLK_C) show("parking.png");
        key(SDLK_Q); advance(2); key(SDLK_E);
        check(v.panel==Panel::parking && v.queues.parking(v.column).next==waiting.next &&
              v.column.stats().ticks==2067 && v.column.serial()==3,"Parking panel changed a command");
        key(SDLK_E);
        check(v.panel==Panel::selection,"Parking overlay stayed active");
        key(SDLK_SPACE); advance(p2::timeout);
        const auto end=v.queues.parking(v.column);
        check(v.column.complete() && !end.unbooked && !end.booked && !end.yielding && !end.next &&
              end.longest>=waiting.longest && v.response.started==250,"Parking did not settle");
    }
    for (auto keycode:{SDLK_F6,SDLK_F7,SDLK_F8}) {
        key(keycode,SDL_KMOD_SHIFT);
        const unsigned issued=keycode==SDLK_F6?900u:keycode==SDLK_F7?1400u:1977u;
        const unsigned done=keycode==SDLK_F6?1312u:keycode==SDLK_F7?758u:765u;
        check(v.column.parking()==flow::Parking::original && v.column.stats().ticks==issued &&
              v.clock.paused() && v.selected.count()==(keycode==SDLK_F8?250u:100u),
              "Reference preset");
        key(SDLK_C); key(SDLK_SPACE); advance(p2::timeout);
        check(v.column.complete() && v.queues.last-issued==done,"T03.15 reference timing");
    }
    key(SDLK_R);
    check(v.column.parking()==flow::Parking::nearby && !v.column.stats().ticks,
          "Reference leaked after reset");
    for (bool prior:{false,true}) {
        key(SDLK_F9,prior?SDL_KMOD_CTRL:SDL_KMOD_SHIFT);
        check(v.clock.paused() && v.panel==Panel::orders && v.active==1 &&
              v.column.stats().ticks==2067 && v.column.serial()==3 &&
              v.response.total==250 && v.queues.last==2067 &&
              v.column.parking()==flow::Parking::nearby &&
              (v.column.repeat()==flow::Repeat::legacy)==prior,"Repeat preset");
        for (unsigned i=0;i<p2::count;++i) {
            check(v.selected[i]==(i%4==0) && v.groups[0][i]==(i%2==0) &&
                  v.groups[1][i]==v.selected[i] && v.groups[2][i]==(i%3==0),"Repeat group");
            check(v.column.members()[i].goal==(i%2?p2::rally:p2::north),"First order changed");
        }
        key(SDLK_N);
        check(v.response.total==125 && v.response.issued==2067 && v.column.serial()==4 &&
              v.priorBookings.count()==141 && v.column.stats().retained==(prior?0u:141u) &&
              !v.peakStop,"Missing second order");
        key(SDLK_N); key(SDLK_1); key(SDLK_3); advance(5);
        check(v.selected.count()==167 && v.column.serial()==4 && v.response.started==0 &&
              v.column.stats().ticks==2067 && v.queues.last==2067,"Paused replay changed");
        key(SDLK_2); key(SDLK_SPACE); advance(48); key(SDLK_SPACE);
        check(v.column.stats().ticks==2115 && v.peakStop && v.peakStop<=48 &&
              v.column.stats().expanded>v.orderNodes,"Missing order metrics");
        if (!prior) check(v.column.repeat()==flow::Repeat::adaptive,"T03.17 comparison");
        key(SDLK_T); key(SDLK_Q); key(SDLK_U); advance(2);
        check(v.panel==Panel::orders && v.queues.last==2115,"Order overlay advanced");
        key(SDLK_SPACE); advance(p2::timeout);
        check(v.column.complete() && v.response.started==125 &&
              v.queues.last-2067==(prior?799u:747u) && v.peakStop==(prior?636u:496u) &&
              v.response.last==(prior?585u:497u),"Repeat timing");
    }
    for (auto k:{SDLK_F9,SDLK_F10,SDLK_F11}) for (bool ref:{false,true}) {
        key(k,ref?SDL_KMOD_SHIFT:SDL_KMOD_NONE);
        const auto& s=v.column.stats();
        const unsigned at=k==SDLK_F9?2067u:k==SDLK_F10?1490u:1989u;
        check(s.ticks==at && v.column.serial()==3 && v.clock.paused() &&
              v.panel==(k==SDLK_F9?Panel::orders:Panel::search) &&
              v.column.repeat()==(ref?flow::Repeat::adaptive:flow::Repeat::compact) &&
              v.selected.count()==125 && v.response.total==250,"Search preset");
        for (unsigned i=0;i<p2::count;++i)
            check(v.selected[i]==(i%4==0) &&
                  v.column.members()[i].goal==(i%2?p2::rally:p2::north),"Search roster");
        key(SDLK_N); key(SDLK_N); advance(3);
        check(v.column.serial()==4 && v.response.issued==at && v.orderNodes==s.expanded &&
              v.orderSearches==s.searches && !s.retryNodes && !s.retries && !v.peakNodes,
              "Stale search counters");
        key(SDLK_SPACE); advance(48); key(SDLK_SPACE);
        if (k==SDLK_F9 && !ref) show("repeat.png");
        const auto expanded=s.expanded;
        key(SDLK_U); key(SDLK_L); key(SDLK_1); key(SDLK_2); advance(3);
        check(s.ticks==at+48 && v.panel==Panel::search && v.response.total==125 &&
              s.expanded==expanded && v.peakNodes && v.peakNodes<=p2::sliced,"Search overlay");
        key(SDLK_SPACE); advance(p2::timeout);
        check(v.column.complete() && v.response.started==125 && v.parkingRadius2()<=625 &&
              s.retryNodes<=s.expanded-v.orderNodes,"Search did not finish");
        if (k==SDLK_F10 && !ref) show("search.png");
        const unsigned base=k==SDLK_F9?103960u:k==SDLK_F10?301681u:397237u;
        check(ref?s.expanded-v.orderNodes==base:s.expanded-v.orderNodes<base,"Preset work");
        const unsigned retries=k==SDLK_F9?241u:k==SDLK_F10?176u:218u;
        const unsigned original=k==SDLK_F9?929u:k==SDLK_F10?199u:673u;
        check(s.retries==(ref?original:retries) && s.retryNodes &&
              v.peakNodes==p2::sliced,"Search counter regression");
        if (k==SDLK_F9) check(v.parkingRadius2()==(ref?577u:445u),"Parking radius");
        const auto frozen=s.retryNodes;
        key(SDLK_L); key(SDLK_Q); key(SDLK_L); advance(2);
        check(v.panel==Panel::search && s.retryNodes==frozen,"Lost search totals");
    }
    key(SDLK_R);
    check(v.column.repeat()==flow::Repeat::compact && v.priorBookings.none() &&
          !v.orderNodes && !v.orderSearches && !v.peakNodes && !v.peakStop && !v.column.stats().ticks,"Repeat reset");
    const auto paintSample=[&](bool present) {
        if (present) require(SDL_RenderPresent(r));
        else drawPass(r,art,v);
    };
    const auto quiet=[](unsigned) { return false; };
    key(SDLK_SPACE);
    samplePass(v,"p2","idle",paintSample,quiet);
    check(!v.column.stats().ticks,"P2 idle profile");
    key(SDLK_SPACE);
    samplePass(v,"p2","rolling",paintSample,quiet);
    const auto priorOrder=v.column.serial();
    samplePass(v,"p2","redirect",paintSample,[&](unsigned i) {
        if (i%12) return false;
        key(i%24?SDLK_N:SDLK_C);
        return true;
    });
    check(v.column.serial()>priorOrder,"P2 profile did not redirect");
    key(SDLK_ESCAPE); check(!v.running,"Exit");
    std::puts("P2 SDL: 500 arrived, marquee, control groups, independent orders, rolling diversions, start times, queue presets, parking counters, repeat orders, search counters, rejoin and replay passed");
}
} // namespace wi::client::pass
