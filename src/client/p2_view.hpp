#pragma once

#include "art.hpp"
#include "wi/p2.hpp"
#include "wi/response.hpp"
#include "wi/queue_times.hpp"
#include "wi/flow_pose.hpp"
#include <algorithm>
#include <cmath>
#include <array>
#include <bitset>

namespace wi::client::pass {
constexpr SDL_FRect field{0,60,960,600}, radar{1008,108,224,224};
constexpr float centerX=480,centerY=360;
constexpr unsigned rates[]{1,4,8,16};

enum class Panel { selection,diagnostics,timing,queues,parking,orders,search };
enum class Cue { quiet,changed,unchanged,invalid,baseline,empty,saved,missing };
using Selection=std::bitset<p2::count>;

struct View {
    const Grid& grid;
    flow::Passage column;
    flow::Poses poses;
    StepClock clock;
    p2::Response response;
    p2::QueueWatch queues;
    Selection priorBookings;
    unsigned orderNodes=0,orderSearches=0,peakStop=0,peakNodes=0;
    Panel panel=Panel::selection;
    flow::Routes routes=flow::Routes::octile;
    bool smooth=true,settling=false,settled=false;
    Nanoseconds time=0,feedback=0;
    Cue cue=Cue::quiet;
    unsigned rate=2, budget=p2::sliced;
    flow::Merge merge=flow::Merge::pairs;
    flow::Handoff handoff=flow::Handoff::carry;
    double alpha=0;
    float cx=64.5f,cy=64.5f,scale=10;
    Selection selected=Selection{}.set();
    std::array<Selection,9> groups{};
    int active=-1;
    bool boxing=false,shift=false;
    float anchorX=0,anchorY=0;
    bool open=true,running=true,dragging=false;
    float lastX=0,lastY=0;

    explicit View(const Grid& g):grid(g),column(p2::approach(g)) {
        column.order(p2::entry,p2::rally,routes);
        poses.reset(column);
        clock.clear(0);
    }

    void reset(flow::Parking parking=flow::Parking::nearby,
               flow::Repeat repeat=flow::Repeat::compact) {
        column=p2::approach(grid,merge,handoff,parking,repeat);
        column.order(p2::entry,p2::rally,routes);
        poses.reset(column);
        settling=settled=false;
        response={};
        queues={};
        priorBookings.reset();
        orderNodes=orderSearches=peakStop=peakNodes=0;
        panel=Panel::selection;
        cue=Cue::quiet;
        feedback=0;
        clock.clear(time);
        clock.pause(false,time);
        alpha=0;
        open=true;
        dragging=boxing=shift=false;
        selected.set(); groups={}; active=-1;
    }

    void toggle(Panel value) {
        panel=panel==value?Panel::selection:value;
    }

    // Stop before the player's command. F8 uses the fully settled
    // formation instead of relying on a hard-coded arrival tick.
    void prepareSplit(SDL_Keycode key,bool original,bool older) {
        const bool again=key==SDLK_F9 || key==SDLK_F10 || key==SDLK_F11;
        const bool parked=key==SDLK_F8 || key==SDLK_F9 || key==SDLK_F11;
        const unsigned tick=parked?p2::timeout:key==SDLK_F6?900u:1400u;
        routes=flow::Routes::octile;
        merge=flow::Merge::pairs;
        handoff=flow::Handoff::carry;
        budget=p2::sliced;
        const auto repeat=older && key==SDLK_F9?flow::Repeat::legacy:
                          !original?flow::Repeat::compact:
                          again?flow::Repeat::adaptive:flow::Repeat::legacy;
        reset(original && !again?flow::Parking::original:flow::Parking::nearby,repeat);
        rate=parked?0:2;
        scale=parked?16.f:8.f;
        if (parked) focus(104.5f,64.5f);
        else focus(64.5f,64.5f);
        while (column.stats().ticks<tick && !column.complete()) {
            column.tick(budget);
            poses.capture(column);
        }
        clock.pause(true,time);
        selected.reset();
        if (parked && column.complete()) {
            poses.capture(column,true);
            settled=true;
        }
        const unsigned stride=parked || again?2:5;
        for (unsigned i=0;i<p2::count;i+=stride) selected.set(i);
        panel=parked?Panel::parking:Panel::queues;
        if (again) {
            // Use the same recipients from either side of the gate.
            // Finish the first interval with the regular simulation clock paused.
            groups[0]=selected;
            redirect(p2::north);
            const unsigned gap=key==SDLK_F11?12u:90u;
            for (unsigned n=0;n<gap && !column.complete();++n) step();
            for (unsigned i=0;i<p2::count;++i) {
                if (i%4==0) groups[1].set(i);
                if (i%3==0) groups[2].set(i);
            }
            selected=groups[1]; active=1;
            panel=key==SDLK_F9?Panel::orders:Panel::search;
            cue=Cue::quiet; feedback=0;
            scale=parked?12.f:9.f;
            focus(parked?104.5f:80.5f,64.5f);
        }
    }

    void selectAt(float x,float y) {
        boxing=false;
        Selection hits;
        const bool point=std::abs(x-anchorX)<5 && std::abs(y-anchorY)<5;
        float best=std::max(5.f,scale*.58f);
        best*=best;
        for (unsigned i=0;i<p2::count;++i) {
            const auto pos=poses.sample(i,alpha,smooth).center;
            const float px=centerX+(float(pos.x)-cx)*scale;
            const float py=centerY+(float(pos.y)-cy)*scale;
            if (!inside(px,py,field)) continue;
            if (point) {
                const float d=(px-x)*(px-x)+(py-y)*(py-y);
                if (d<best) { best=d; hits.reset(); hits.set(i); }
            } else if (px>=std::min(x,anchorX) && px<=std::max(x,anchorX) &&
                       py>=std::min(y,anchorY) && py<=std::max(y,anchorY)) hits.set(i);
        }
        if (!shift) selected=hits;
        else if (point) selected^=hits;
        else selected|=hits;
        active=-1;
        cue=Cue::quiet;
    }

    void groupKey(int slot,bool save,bool add) {
        feedback=1'600'000'000;
        if (save) {
            if (selected.none()) { cue=Cue::empty; return; }
            groups[slot]=selected;
            active=slot; cue=Cue::saved;
        } else if (groups[slot].none()) cue=Cue::missing;
        else {
            if (add) selected|=groups[slot];
            else selected=groups[slot];
            active=selected==groups[slot]?slot:-1;
            cue=Cue::quiet;
        }
    }

    Cell shownGoal() const {
        Cell point=column.rally();
        bool found=false;
        for (unsigned i=0;i<p2::count;++i) if (selected[i]) {
            const auto p=column.members()[i].goal;
            if (found && point!=p) return column.rally();
            point=p; found=true;
        }
        return point;
    }

    void redirect(Cell target) {
        feedback=1'600'000'000;
        if (routes==flow::Routes::axial) { cue=Cue::baseline; return; }
        if (selected.none()) { cue=Cue::empty; return; }
        if (!column.canRetarget(target)) { cue=Cue::invalid; return; }
        std::vector<unsigned> ids;
        for (unsigned i=0;i<p2::count;++i) if (selected[i]) ids.push_back(i);
        p2::Response next;
        next.begin(column,ids,target);
        Selection booked;
        for (unsigned i=0;i<p2::count;++i) {
            const auto& u=column.members()[i];
            if (!next.delay[i] && u.bay>=0 && !u.arrived && !u.diverting) booked.set(i);
        }
        if (!column.retarget(ids,target)) { cue=Cue::unchanged; return; }
        priorBookings=booked;
        orderNodes=column.stats().expanded;
        orderSearches=column.stats().searches;
        peakStop=peakNodes=0;
        response=std::move(next);
        queues.begin(column);
        cue=Cue::changed;
        if (settled) poses.capture(column,true);
        settled=settling=false;
    }

    unsigned parkingRadius2() const {
        unsigned farthest=0;
        for (const auto& u:column.members()) {
            if (!u.arrived) continue;
            const int dx=u.motion.to.x-u.goal.x,dy=u.motion.to.y-u.goal.y;
            farthest=std::max(farthest,unsigned(dx*dx+dy*dy));
        }
        return farthest;
    }

    void step() {
        column.tick(budget,open);
        response.sample(column);
        queues.sample(column);
        if (response.total) {
            peakNodes=std::max(peakNodes,column.stats().nodes);
            const unsigned elapsed=column.stats().ticks-response.issued;
            for (const auto& u:column.members())
                peakStop=std::max(peakStop,std::min(elapsed,u.wait));
        }
        poses.capture(column);
    }

    void update(Nanoseconds delta) {
        feedback-=std::min(delta,feedback);
        if (!feedback) cue=Cue::quiet;
        time+=std::min<Nanoseconds>(delta,250'000'000)*rates[rate];
        const auto frame=clock.sample(time);
        for (unsigned n=0;n<frame.steps;++n) {
            if (!column.complete()) {
                step();
            } else if (!settling) {
                poses.capture(column,true);
                settling=true;
            } else {
                settled=true;
                break;
            }
        }
        alpha=settled?1:frame.alpha;
    }

    void focus(float x,float y) {
        const float hw=field.w/(2*scale),hh=field.h/(2*scale);
        cx=std::clamp(x,hw,128-hw);
        cy=std::clamp(y,hh,128-hh);
    }

    static bool inside(float x,float y,const SDL_FRect& box) {
        return x>=box.x && x<box.x+box.w && y>=box.y && y<box.y+box.h;
    }

    void event(const SDL_Event& e) {
        switch (e.type) {
        case SDL_EVENT_QUIT: running=false; break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            boxing=dragging=shift=false; clock.focus(false,time); break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: clock.focus(true,time); break;
        case SDL_EVENT_KEY_UP:
            shift=(e.key.mod&SDL_KMOD_SHIFT)!=0;
            break;
        case SDL_EVENT_KEY_DOWN:
            shift=(e.key.mod&SDL_KMOD_SHIFT)!=0;
            if (e.key.repeat) break;
            if (e.key.key>=SDLK_1 && e.key.key<=SDLK_9) {
                groupKey(int(e.key.key-SDLK_1),(e.key.mod&SDL_KMOD_CTRL)!=0,shift);
                break;
            }
            switch (e.key.key) {
            case SDLK_ESCAPE: running=false; break;
            case SDLK_A: selected.set(); active=-1; cue=Cue::quiet; break;
            case SDLK_0: selected.reset(); active=-1; cue=Cue::quiet; break;
            case SDLK_R: reset(); break;
            case SDLK_B: redirect(p2::rally); break;
            case SDLK_C: redirect(p2::north); break;
            case SDLK_N: redirect(p2::south); break;
            case SDLK_H: {
                const auto at=shownGoal();
                focus(at.x+.5f,at.y+.5f);
                break;
            }
            case SDLK_D:
                routes=routes==flow::Routes::octile?flow::Routes::axial:flow::Routes::octile;
                reset(); break;
            case SDLK_V: smooth=!smooth; break;
            case SDLK_I: toggle(Panel::diagnostics); break;
            case SDLK_T: toggle(Panel::timing); break;
            case SDLK_Q: toggle(Panel::queues); break;
            case SDLK_E: toggle(Panel::parking); break;
            case SDLK_U: toggle(Panel::orders); break;
            case SDLK_L: toggle(Panel::search); break;
            case SDLK_F6:
            case SDLK_F7:
            case SDLK_F8:
            case SDLK_F9:
            case SDLK_F10:
            case SDLK_F11: prepareSplit(e.key.key,shift,(e.key.mod&SDL_KMOD_CTRL)!=0); break;
            case SDLK_J: scale=32; focus(46.5f,64.5f); rate=0; break;
            case SDLK_G: open=!open; break;
            case SDLK_TAB: rate=(rate+1)%4; break;
            case SDLK_SPACE: clock.pause(!clock.paused(),time); break;
            case SDLK_F2:
                handoff=handoff==flow::Handoff::carry?flow::Handoff::rebuild:flow::Handoff::carry;
                reset();
                panel=Panel::diagnostics; break;
            case SDLK_M:
                merge=merge==flow::Merge::pairs?flow::Merge::oldest:
                      merge==flow::Merge::oldest?flow::Merge::pressure:flow::Merge::pairs;
                reset(); break;
            case SDLK_P: budget=budget==p2::sliced?p2::full:p2::sliced; reset(); break;
            case SDLK_F: scale=10; focus(64.5f,64.5f); break;
            default: break;
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL: {
            const auto& w=e.wheel;
            if (boxing || !inside(w.mouse_x,w.mouse_y,field)) break;
            const float delta=w.direction==SDL_MOUSEWHEEL_FLIPPED?-w.y:w.y;
            const float prior=scale;
            scale=std::clamp(scale*std::pow(1.25f,delta),7.5f,38.f);
            focus(cx+(w.mouse_x-centerX)*(1/prior-1/scale),
                  cy+(w.mouse_y-centerY)*(1/prior-1/scale));
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN: {
            const auto& b=e.button;
            if (b.button==SDL_BUTTON_RIGHT) {
                if (boxing) { boxing=false; break; }
                if (inside(b.x,b.y,radar))
                    redirect({int((b.x-radar.x)*128/radar.w),int((b.y-radar.y)*128/radar.h)});
                else if (inside(b.x,b.y,field))
                    redirect({int(std::floor(cx+(b.x-centerX)/scale)),
                              int(std::floor(cy+(b.y-centerY)/scale))});
                break;
            }
            if (b.button==SDL_BUTTON_LEFT && inside(b.x,b.y,radar))
                focus((b.x-radar.x)*128/radar.w,(b.y-radar.y)*128/radar.h);
            if (inside(b.x,b.y,field)) {
                if (b.button==SDL_BUTTON_MIDDLE) {
                    boxing=false; dragging=true; lastX=b.x; lastY=b.y;
                } else if (b.button==SDL_BUTTON_LEFT && !dragging) {
                    boxing=true; anchorX=lastX=b.x; anchorY=lastY=b.y;
                }
            }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.button==SDL_BUTTON_MIDDLE) dragging=false;
            if (boxing && e.button.button==SDL_BUTTON_LEFT) selectAt(e.button.x,e.button.y);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (boxing) { lastX=e.motion.x; lastY=e.motion.y; }
            else if (dragging) {
                focus(cx+(lastX-e.motion.x)/scale,cy+(lastY-e.motion.y)/scale);
                lastX=e.motion.x; lastY=e.motion.y;
            }
            break;
        default: break;
        }
    }
};
void drawPass(SDL_Renderer* r,const Art& art,const View& view);
} // namespace wi::client::pass
