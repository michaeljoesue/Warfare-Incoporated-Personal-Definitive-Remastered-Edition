#pragma once
#include "art.hpp"
#include "p3_tracking.hpp"
#include "p3_drive.hpp"
#include "p3_selection.hpp"
#include "wi/road_trial.hpp"
#include "wi/flow_pose.hpp"
#include "wi/session.hpp"
#include <algorithm>
#include <cmath>
#include <optional>

namespace wi::client::cross {
constexpr SDL_FRect field{0,60,960,600},radar{1025,77,190,190};
constexpr SDL_FRect smallMap{980,74,144,144};
constexpr float roadList=258,roadHeight=28;
constexpr float centerX=480,centerY=360;
constexpr unsigned rates[]{1,4,8,16,32};
constexpr unsigned batches[]{1,8,16,32,64};

struct View {
    const Grid& grid;
    p3::Crossing traffic;
    DriveTrial driveLab;
    p3::Trial trial=p3::Trial::none;
    p3::RoadPlan plan;
    bool reference=false,priorRules=false,baseline=false,pacePanel=false;
    enum class Mark : unsigned char { idle,roll,space,wait };
    static constexpr unsigned window=100;
    // Indexed by simulation time. No capture on a redraw or pause.
    std::array<std::array<Mark,window>,p3::count> history{};
    unsigned watched=p3::count,parkedAt=0;
    bool following=false,showTrail=true,legacyPair=false;
    Selection selection;
    bool shiftDown=false,ctrlDown=false;
    Trails trails;
    enum class Panel { automatic,transit,standard };
    Panel reportMode=Panel::automatic;
    TransitLog otherTransit;
    bool paired=false;
    std::vector<Change> changes;
    std::vector<RallyOrder> orders;
    p3::RallyResult notice{p3::RallyStatus::empty};
    unsigned requested=0,replaySkipped=0;
    Nanoseconds noticeLeft=0;
    struct Hint {
        Cell cell;
        Members selection;
        unsigned admitted;
        p3::RallyPreview plan;
    };
    float aimX=-1,aimY=-1;
    mutable std::optional<Hint> hint;
    flow::Poses poses;
    StepClock clock;
    Nanoseconds time=0;
    unsigned rate=2,releaseAt=0;
    float cx=64.5f,cy=64.5f,scale=8;
    double alpha=0;
    bool running=true,open=true,smooth=true,dragging=false,rest=false;
    float lastX=0,lastY=0;

    explicit View(const Grid& g):grid(g),traffic(g,{250,16,0,0,true}) {
        poses.reset(traffic.members());
        trails.reset(traffic);
        clock.clear(0);
    }
    bool comparison() const { return trial!=p3::Trial::none; }
    bool transitVisible() const {
        return reportMode==Panel::transit ||
               (reportMode==Panel::automatic && comparison() && selection.ids.count()>1);
    }
    SDL_FRect area() const {
        return comparison() || transitVisible()?SDL_FRect{field.x,field.y,field.w,field.h-100}:field;
    }
    float midY() const { return field.y+area().h/2; }
    void focus(float x,float y) {
        const float hw=field.w/(2*scale),hh=area().h/(2*scale);
        cx=std::clamp(x,hw,128-hw);
        cy=std::clamp(y,hh,128-hh);
    }

    static bool inside(float x,float y,const SDL_FRect& box) {
        return x>=box.x && x<box.x+box.w && y>=box.y && y<box.y+box.h;
    }

    bool selected() const { return watched<p3::count; }
    unsigned observed() const { return std::max(traffic.stats().ticks,parkedAt); }
    viewport::Point point(unsigned i) const { return poses.sample(i,alpha,smooth).center; }
    float screenX(double x) const { return centerX+(float(x)-cx)*scale; }
    float screenY(double y) const { return midY()+(float(y)-cy)*scale; }
    void centerSelection() {
        if (!selected()) return;
        const auto p=point(watched);
        focus(float(p.x),float(p.y));
    }
    void clearSelection() {
        noticeLeft=0;
        selection.box.pressed=false;
        watched=selection.replace({});
        following=false;
    }
    void follow(bool enable) {
        following=enable && selected();
        if (following) centerSelection();
    }
    void overview() {
        following=false;
        scale=8;
        // Keep the pass and the travelled part of the route in frame.
        // Leave space above the car for the numeric tag.
        float top=64.5f,bottom=64.5f;
        if (selected()) {
            const auto include=[&](float y) {
                top=std::min(top,y); bottom=std::max(bottom,y);
            };
            include(float(point(watched).y));
            for (const auto& visit:trails.paths[watched]) include(visit.cell.y+.5f);
            scale=std::clamp((area().h-80)/(bottom-top+1),7.5f,8.f);
        }
        focus(64.5f,(top+bottom)*.5f);
    }
    float panelLeft() const {
        const auto pos=point(watched);
        // Prefer the bank opposite the start of this trip. Move the
        // panel aside if the selected vehicle passes underneath it.
        if (screenY(pos.y)<315) {
            if (screenX(pos.x)<345) return 648.f;
            if (screenX(pos.x)>615) return 18.f;
        }
        return traffic.side(watched)?18.f:648.f;
    }
    unsigned hit(float x,float y) const {
        if (!inside(x,y,area())) return p3::count;
        unsigned best=p3::count;
        const SDL_FRect panel{selected()?panelLeft():0.f,78,294,194};
        float limit=scale*scale*.52f*.52f;
        for (unsigned i=0;i<p3::count;++i) {
            const auto p=point(i);
            const float px=screenX(p.x),py=screenY(p.y);
            if (!inside(px,py,area()) || (selected() && inside(px,py,panel))) continue;
            const float dx=px-x,dy=py-y;
            const float dist=dx*dx+dy*dy;
            if (dist<limit) { best=i; limit=dist; }
        }
        return best;
    }
    bool underPanel(float x,float y) const {
        return selected() && inside(x,y,{panelLeft(),78,294,194});
    }
    Members boxed() const {
        Members out;
        const auto b=selection.box.bounds();
        const SDL_FRect panel{selected()?panelLeft():0.f,78,294,194};
        for (unsigned i=0;i<p3::count;++i) {
            const auto p=point(i);
            const float x=screenX(p.x),y=screenY(p.y);
            if (x>=b.x && x<=b.x+b.w && y>=b.y && y<=b.y+b.h &&
                inside(x,y,area()) && !(selected() && inside(x,y,panel))) out.set(i);
        }
        return out;
    }
    void startPick(float x,float y,bool twice) {
        if (!inside(x,y,area()) || dragging) return;
        // Take the click target from the frame under the pointer on press.
        // At 8x the car can move several cells before the second click.
        const bool zoom=twice && !shiftDown && selected();
        selection.box={true,shiftDown,twice && !shiftDown,x,y,x,y,zoom?watched:hit(x,y)};
    }
    void finishPick(float x,float y) {
        auto& b=selection.box;
        if (!b.pressed) return;
        b.move(x,y,area());
        const bool drag=b.visible();
        b.pressed=false;
        Members hits;
        if (drag) hits=boxed();
        else if (b.first<p3::count) hits.set(b.first);
        if (b.add && hits.none()) return;
        if (b.add) {
            if (drag) hits|=selection.ids;
            else hits^=selection.ids;
        }
        noticeLeft=0;
        watched=selection.replace(hits,b.add?watched:p3::count);
        const bool zoom=!drag && b.twice && selected();
        if (zoom) scale=std::max(scale,22.f);
        follow(zoom);
    }
    void cycle(bool backward) {
        if (!selected()) return;
        const auto increment=backward?p3::count-1:1u;
        do { watched=(watched+increment)%p3::count; } while (!selection.ids[watched]);
        centerSelection();
    }
    void centerGroup() {
        if (!selected()) return;
        float left=128,right=0,top=128,bottom=0;
        for (unsigned i=0;i<p3::count;++i) if (selection.ids[i]) {
            const auto p=point(i);
            left=std::min(left,float(p.x)); right=std::max(right,float(p.x));
            top=std::min(top,float(p.y)); bottom=std::max(bottom,float(p.y));
        }
        focus((left+right)*.5f,(top+bottom)*.5f);
    }
    void groupKey(unsigned slot,bool save,bool add,bool twice=false,Uint64 stamp=0) {
        auto& g=selection.groups[slot];
        if (save) {
            if (!selected()) return;
            g={selection.ids,watched};
            selection.active=int(slot); selection.lastRecall=-1;
            return;
        }
        if (g.ids.none()) return;
        noticeLeft=0;
        const bool locate=twice || (stamp && selection.lastRecall==int(slot) &&
            stamp>=selection.recalledAt && stamp-selection.recalledAt<=450'000'000);
        watched=selection.replace(add?selection.ids|g.ids:g.ids,add && selected()?watched:g.primary);
        if (selection.ids==g.ids) selection.active=int(slot);
        following=false;
        if (!add && locate) centerGroup();
        else if (!add && stamp) {
            selection.lastRecall=int(slot);
            selection.recalledAt=stamp;
        }
    }
    // A reproducible practice scene. Pick the cars near each approach from
    // live interpolated positions, using the same hit region as a mouse box.
    void groupDemo() {
        reset(SDLK_F9);
        while (traffic.stats().ticks<460) step();
        scale=17; rate=0;
        clock.pause(true,time);
        for (unsigned d=0;d<2;++d) {
            selection.box=d?Marquee{true,false,false,551,303,841,505}:
                            Marquee{true,false,false,119,115,409,317};
            watched=selection.replace(boxed());
            groupKey(d,true,false);
            clearSelection();
        }
        selection.box={};
        groupKey(0,false,false);
    }
    // Freeze the roster from the M exercise before either replay advances.
    // The two runs may disperse these cars onto different roads.
    void transitDemo(bool finish) {
        groupDemo();
        groupKey(1,false,true);
        groupKey(2,true,false);
        while (!traffic.complete() && (finish || traffic.stats().ticks<1800)) step();
        reportMode=Panel::transit;
        match();
        // The focus car may already be parked far beyond the gate.
        // Reserve room for both its number tag and the pass in each demo.
        if (finish) { overview(); return; }
        const auto p=point(watched);
        const float dx=std::abs(float(p.x)-64.5f),dy=std::abs(float(p.y)-64.5f);
        scale=std::clamp(std::min((field.w-120)/(dx+1),(area().h-110)/(dy+1)),7.5f,13.f);
        focus((float(p.x)+64.5f)*.5f,(float(p.y)+64.5f)*.5f);
    }
    std::optional<Cell> rallyCell(float px,float py) const {
        const auto chart=traffic.options().split?smallMap:radar;
        if (inside(px,py,chart))
            return Cell{int((px-chart.x)*128/chart.w),int((py-chart.y)*128/chart.h)};
        if (!inside(px,py,area()) || underPanel(px,py)) return {};
        return Cell{int(std::floor(cx+(px-centerX)/scale)),
                    int(std::floor(cy+(py-midY())/scale))};
    }
    void dismissHint() {
        hint.reset();
        aimX=aimY=-1;
    }
    // Pointer motion can arrive much faster than drawing. Resolve the
    // most recent pointer once per displayed cell, including camera pans.
    const Hint* preview() const {
        if (!selected() || dragging || selection.box.pressed || aimX<0) return nullptr;
        const auto p=rallyCell(aimX,aimY);
        if (!p) return nullptr;
        const auto& sides=traffic.stats().side;
        const auto n=sides[0].admitted+sides[1].admitted;
        if (!hint || hint->cell!=*p || hint->selection!=selection.ids || hint->admitted!=n)
            hint=Hint{*p,selection.ids,n,traffic.preview(selection.ids,*p)};
        return &*hint;
    }
    void order(Cell target) {
        dismissHint();
        requested=unsigned(selection.ids.count());
        notice=traffic.rally(selection.ids,target);
        noticeLeft=3'000'000'000;
        if (notice.accepted.none()) return;
        paired=false;
        if (comparison()) {
            // Freeze the actual recipients. The current selection may be
            // completely different when T reconstructs the other trial.
            changes.push_back({observed(),Control::rally,unsigned(orders.size())});
            orders.push_back({notice.accepted,target});
        }
    }
    void rallyDemo(bool finish,bool previewOnly=false) {
        groupDemo();
        scale=10.5f; focus(74.5f,47.5f);
        rate=3;
        if (previewOnly) {
            aimX=screenX(82.5); aimY=screenY(31.5);
            return;
        }
        order({82,31});
        if (finish) {
            while (!traffic.complete()) step();
            step();
            noticeLeft=0;
        }
    }
    void apply(Control type,unsigned value) {
        switch (type) {
        case Control::roads:
            releaseAt=0;
            if (comparison()) plan.overrideWith(traffic,value);
            else traffic.block(value);
            break;
        case Control::gate: open=value!=0; break;
        case Control::batch: traffic.batch(value); break;
        case Control::rally: {
            const auto& cmd=orders.at(value);
            const auto sent=traffic.rally(cmd.ids,cmd.target);
            replaySkipped+=unsigned(cmd.ids.count()-sent.accepted.count());
            break;
        }
        }
    }
    void change(Control type,unsigned value) {
        paired=false;
        if (comparison()) changes.push_back({observed(),type,value});
        apply(type,value);
    }
    void setRoads(unsigned mask) {
        if (traffic.options().split && !traffic.complete()) change(Control::roads,mask);
    }
    void toggleRoad(unsigned n) {
        setRoads(traffic.stats().blocks^(1u<<n));
    }

    void step() {
        if (!traffic.complete()) {
            paired=false;
            traffic.tick(open);
            trails.capture(traffic);
            plan.apply(traffic);
            if (releaseAt && traffic.stats().ticks>=releaseAt) setRoads(0);
            if (comparison()) {
                const unsigned column=(traffic.stats().ticks-1)%window;
                unsigned i=0;
                for (const auto& car:traffic.members()) {
                    const auto& m=car.motion;
                    const bool spacing=traffic.stop(i).yieldedAt==traffic.stats().ticks;
                    history[i++][column]=m.from!=m.to?Mark::roll:spacing?Mark::space:
                                         car.wait?Mark::wait:Mark::idle;
                }
            }
            poses.capture(traffic.members());
        } else if (!rest) {
            poses.capture(traffic.members(),true);
            rest=true;
        }
    }

    // Select one unit once. The highlighted car stays the same even if
    // another queue sets a higher record while the camera is moving.
    void inspect(unsigned i) {
        noticeLeft=0;
        watched=selection.replace(Members{}.set(i)); following=false;
        scale=18;
        centerSelection();
        rate=1;
    }
    void inspectLongest() {
        if (selected()) { clearSelection(); return; }
        if (!comparison()) return;
        unsigned best=0;
        for (unsigned i=1;i<p3::count;++i)
            if (traffic.stop(i).longest>traffic.stop(best).longest) best=i;
        if (traffic.stop(best).longest) inspect(best);
    }

    // Rebuild only on request. During normal play there is no second
    // simulation. Camera, speed, fractional frame and selection stay local.
    void match() {
        if (!comparison() || !selected()) return;
        selection.box.pressed=false;
        // Cache all IDs, not just a roll-up. A different group can be
        // recalled at the same observation tick without another simulation.
        otherTransit=trails.transit;
        paired=false;
        const unsigned target=observed();
        const bool settled=rest;
        clock.pause(true,time);
        const bool toOld=!baseline && !priorRules;
        priorRules=toOld && legacyPair;
        baseline=toOld && !legacyPair;
        auto opts=p3::roster(trial);
        opts.fair=!priorRules;
        opts.adaptive=!toOld;
        traffic=p3::Crossing(grid,opts);
        plan=p3::RoadPlan(reference?p3::RoadPlan::Mode::off:p3::RoadPlan::Mode::scheduled);
        open=true; rest=dragging=false;
        releaseAt=parkedAt=0;
        poses.reset(traffic.members());
        trails.reset(traffic);
        dismissHint();
        noticeLeft=replaySkipped=0;
        auto input=changes.begin();
        for (;;) {
            const auto now=traffic.stats().ticks;
            while (input!=changes.end() && input->after==now) {
                apply(input->control,input->value);
                ++input;
            }
            if (now==target || traffic.complete()) break;
            step();
        }
        // In an earlier-finishing run keep the real finish time. Show idle
        // cells to the observation tick without advancing the finished world.
        const auto end=traffic.stats().ticks;
        if (end<target) {
            parkedAt=target;
            for (unsigned j=0;j<std::min(target-end,window);++j)
                for (auto& tape:history) tape[(target-1-j)%window]=Mark::idle;
            for (;input!=changes.end();++input)
                if (input->control!=Control::roads) apply(input->control,input->value);
        }
        if (traffic.complete() && (settled || end<target)) step();
        paired=true;
        if (selection.ids.count()>1) reportMode=Panel::transit;
        centerSelection();
    }

    void reset(SDL_Keycode key,bool shift=false,bool ctrl=false) {
        if (key==SDLK_T && selected()) { match(); return; }
        const bool replay=(key==SDLK_R || key==SDLK_T) && comparison();
        if (key==SDLK_T) {
            if (!comparison()) return;
            baseline=!baseline;
            priorRules=false;
            pacePanel=true;
        }
        if (!replay) {
            switch (key) {
            case SDLK_H: case SDLK_Q: case SDLK_F9: trial=p3::Trial::east; break;
            case SDLK_F10: trial=p3::Trial::west; break;
            case SDLK_F11: trial=p3::Trial::late; break;
            case SDLK_F12: trial=p3::Trial::combined; break;
            default: trial=p3::Trial::none; break;
            }
            reference=comparison() && shift && key!=SDLK_Q && key!=SDLK_H;
            priorRules=comparison() && ctrl && key!=SDLK_H;
            baseline=(key==SDLK_Q && !ctrl) || (key==SDLK_H && ctrl);
            pacePanel=key==SDLK_H;
        }
        using Mode=p3::RoadPlan::Mode;
        plan=p3::RoadPlan(comparison() && !reference?Mode::scheduled:Mode::off);
        p3::Options opts;
        opts.split=key==SDLK_F6 || key==SDLK_F7 || key==SDLK_F8 ||
                   (key==SDLK_R && traffic.options().split);
        releaseAt=0;
        paired=false;
        reportMode=Panel::automatic;
        selection={};
        clearSelection();
        showTrail=true; parkedAt=0; changes.clear();
        dismissHint();
        orders.clear(); noticeLeft=requested=replaySkipped=0;
        notice={p3::RallyStatus::empty};
        legacyPair=priorRules;
        if (comparison()) {
            opts=p3::roster(trial);
            opts.fair=!priorRules;
            opts.adaptive=!priorRules && !baseline;
        }
        if (key==SDLK_F3) opts.east=350;
        if (key==SDLK_F4) opts.east=150;
        if (key==SDLK_F5) opts.delay=360;
        traffic=p3::Crossing(grid,opts);
        poses.reset(traffic.members());
        trails.reset(traffic);
        clock.clear(time);
        clock.pause(false,time);
        alpha=0; dragging=rest=false; open=true;
        scale=8; focus(64.5f,64.5f); rate=2;
        if (key==SDLK_H) {
            while (traffic.stats().ticks<p3::paceTick && !traffic.complete()) step();
            inspect(p3::paceUnit);
            scale=26; rate=0;
            centerSelection();
            clock.pause(true,time);
        }
        if (key==SDLK_Q) {
            while (traffic.stats().ticks<p3::probeTick && !traffic.complete()) step();
            inspect(p3::probeUnit);
            clock.pause(true,time);
        }
        if (key==SDLK_F12) {
            // Pause before the smaller column is released, at exactly
            // the same time in both the scheduled and reference runs.
            while (traffic.stats().ticks<300) step();
            rate=1;
            scale=10;
            clock.pause(true,time);
        }
        if (key==SDLK_F7 || key==SDLK_F8) {
            const bool all=key==SDLK_F8;
            while (traffic.stats().ticks<180) step();
            traffic.block(all?15u:1u);
            releaseAt=all?660:540;
            while (traffic.stats().ticks<(all?600u:300u)) step();
            scale=25; focus(64.5f,64.5f); rate=all?0:1;
            clock.pause(true,time);
        }
        if (key==SDLK_F2) {
            const auto& s=traffic.stats();
            while (s.ticks<1000 && !(s.inside>=6 && s.owner>=0 && s.side[1-s.owner].gateWait))
                step();
            scale=22; focus(64.5f,64.5f); rate=0;
            clock.pause(true,time);
        }
    }

    void update(Nanoseconds delta) {
        if (driveLab.visible) { driveLab.update(delta); return; }
        noticeLeft-=std::min(delta,noticeLeft);
        time+=std::min<Nanoseconds>(delta,250'000'000)*rates[rate];
        const auto f=clock.sample(time);
        for (unsigned i=0;i<f.steps;++i) step();
        alpha=rest?1:f.alpha;
        if (following) centerSelection();
    }

    void event(const SDL_Event& e) {
        if (e.type==SDL_EVENT_WINDOW_FOCUS_LOST) driveLab.focused=false;
        if (e.type==SDL_EVENT_WINDOW_FOCUS_GAINED) driveLab.focused=true;
        if (e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key==SDLK_E) {
            dismissHint();
            selection.box={}; selection.lastRecall=-1;
            dragging=shiftDown=ctrlDown=false;
            driveLab.visible=!driveLab.visible;
            return;
        }
        if (driveLab.visible && e.type!=SDL_EVENT_WINDOW_FOCUS_LOST &&
            e.type!=SDL_EVENT_WINDOW_FOCUS_GAINED && e.type!=SDL_EVENT_QUIT) {
            if (e.type==SDL_EVENT_KEY_DOWN && e.key.key==SDLK_ESCAPE) driveLab.visible=false;
            else driveLab.input(e);
            return;
        }
        switch (e.type) {
        case SDL_EVENT_QUIT: running=false; break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE: dismissHint(); break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            dismissHint();
            selection.box={}; selection.lastRecall=-1;
            dragging=shiftDown=ctrlDown=false; clock.focus(false,time); break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: clock.focus(true,time); break;
        case SDL_EVENT_KEY_UP:
            shiftDown=(e.key.mod&SDL_KMOD_SHIFT)!=0;
            ctrlDown=(e.key.mod&SDL_KMOD_CTRL)!=0;
            break;
        case SDL_EVENT_KEY_DOWN: {
            if (e.key.repeat) break;
            shiftDown=(e.key.mod&SDL_KMOD_SHIFT)!=0;
            ctrlDown=(e.key.mod&SDL_KMOD_CTRL)!=0;
            const auto k=e.key.key;
            if (k==SDLK_LSHIFT || k==SDLK_RSHIFT || k==SDLK_LCTRL ||
                k==SDLK_RCTRL || k==SDLK_LALT || k==SDLK_RALT) break;
            if (k==SDLK_RETURN && (selection.box.pressed || dragging)) break;
            selection.box.pressed=false;
            if (k>=SDLK_0 && k<=SDLK_9 && (ctrlDown || shiftDown || (e.key.mod&SDL_KMOD_ALT))) {
                const unsigned slot=(unsigned(k-SDLK_0)+9)%groupCount;
                groupKey(slot,ctrlDown,shiftDown,false,e.key.timestamp);
                break;
            }
            selection.lastRecall=-1;
            switch (k) {
            case SDLK_A:
                noticeLeft=0;
                watched=selection.replace(Members{}.set(),watched); following=false; break;
            case SDLK_N: cycle(shiftDown); break;
            case SDLK_M: groupDemo(); break;
            case SDLK_P: transitDemo(shiftDown); break;
            case SDLK_D: rallyDemo(shiftDown); break;
            case SDLK_Y: rallyDemo(false,true); break;
            case SDLK_RETURN:
                if (const auto* shown=preview()) order(shown->cell);
                break;
            case SDLK_U:
                reportMode=transitVisible()?Panel::standard:Panel::transit;
                if (following) centerSelection(); else focus(cx,cy);
                break;
            case SDLK_ESCAPE: running=false; break;
            case SDLK_SPACE: clock.pause(!clock.paused(),time); break;
            case SDLK_TAB: rate=(rate+1)%std::size(rates); break;
            case SDLK_G: change(Control::gate,!open); break;
            case SDLK_C: follow(!following); break;
            case SDLK_L: if (selected()) showTrail=!showTrail; break;
            case SDLK_V: smooth=!smooth; break;
            case SDLK_B: {
                auto pos=std::find(std::begin(batches),std::end(batches),traffic.options().batch);
                const int dir=e.key.mod&SDL_KMOD_SHIFT?-1:1;
                const auto n=int(std::size(batches));
                change(Control::batch,batches[(int(pos-std::begin(batches))+n+dir)%n]);
                break;
            }
            case SDLK_F: overview(); break;
            case SDLK_J: following=false; scale=24; focus(64.5f,64.5f); rate=0; break;
            case SDLK_0: setRoads(0); break;
            case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4:
                toggleRoad(unsigned(e.key.key-SDLK_1)); break;
            case SDLK_I: inspectLongest(); break;
            case SDLK_K:
                if (comparison()) {
                    if (!transitVisible()) pacePanel=!pacePanel;
                    reportMode=Panel::standard;
                }
                break;
            case SDLK_H: case SDLK_T:
            case SDLK_Q: case SDLK_F9: case SDLK_F10: case SDLK_F11: case SDLK_F12:
            case SDLK_F6: case SDLK_F7: case SDLK_F8: case SDLK_F1:
            case SDLK_R: case SDLK_F2: case SDLK_F3: case SDLK_F4: case SDLK_F5:
                reset(e.key.key,(e.key.mod&SDL_KMOD_SHIFT)!=0,(e.key.mod&SDL_KMOD_CTRL)!=0);
                break;
            default: break;
            }
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL: {
            selection.box.pressed=false;
            const auto& w=e.wheel;
            aimX=w.mouse_x; aimY=w.mouse_y;
            if (!inside(w.mouse_x,w.mouse_y,area())) break;
            const float delta=w.direction==SDL_MOUSEWHEEL_FLIPPED?-w.y:w.y;
            const float prior=scale;
            scale=std::clamp(scale*std::pow(1.25f,delta),7.5f,38.f);
            if (following) centerSelection();
            else focus(cx+(w.mouse_x-centerX)*(1/prior-1/scale),
                  cy+(w.mouse_y-midY())*(1/prior-1/scale));
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN: {
            const auto& b=e.button;
            dismissHint();
            const auto chart=traffic.options().split?smallMap:radar;
            if (b.button==SDL_BUTTON_RIGHT && !dragging && !selection.box.pressed) {
                if (auto p=rallyCell(b.x,b.y)) order(*p);
                break;
            }
            if (b.button==SDL_BUTTON_LEFT && !dragging) {
                selection.box.pressed=false;
                selection.lastRecall=-1;
                if (b.y>=660 && selection.showSlots()) {
                    for (unsigned n=0;n<groupCount;++n) if (inside(b.x,b.y,slotBox(n)))
                        groupKey(n,ctrlDown,shiftDown,b.clicks>=2);
                } else if (inside(b.x,b.y,chart)) {
                    following=false;
                    focus((b.x-chart.x)*128/chart.w,(b.y-chart.y)*128/chart.h);
                } else if (traffic.options().split && inside(b.x,b.y,{978,roadList,284,4*roadHeight}))
                    toggleRoad(unsigned((b.y-roadList)/roadHeight));
                else if (underPanel(b.x,b.y)) {
                    const float left=panelLeft();
                    if (selection.ids.count()>1 && inside(b.x,b.y,{left+12,193,272,31}))
                        cycle(shiftDown);
                    else if (inside(b.x,b.y,{left+12,232,86,30})) follow(!following);
                    else if (inside(b.x,b.y,{left+103,232,82,30})) showTrail=!showTrail;
                    else if (inside(b.x,b.y,{left+190,232,94,30})) {
                        if (comparison()) match(); else clearSelection();
                    }
                } else startPick(b.x,b.y,b.clicks>=2);
            }
            if (b.button==SDL_BUTTON_MIDDLE && inside(b.x,b.y,area())) {
                selection.box.pressed=false;
                following=false; dragging=true; lastX=b.x; lastY=b.y;
            }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.button==SDL_BUTTON_LEFT) finishPick(e.button.x,e.button.y);
            if (e.button.button==SDL_BUTTON_MIDDLE) dragging=false;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (selection.box.pressed) selection.box.move(e.motion.x,e.motion.y,area());
            else if (dragging) {
                focus(cx+(lastX-e.motion.x)/scale,cy+(lastY-e.motion.y)/scale);
                lastX=e.motion.x; lastY=e.motion.y;
            } else {
                aimX=e.motion.x; aimY=e.motion.y;
            }
            break;
        default: break;
        }
    }
};

void drawPass(SDL_Renderer*,const Art&,const View&);
} // namespace wi::client::cross
