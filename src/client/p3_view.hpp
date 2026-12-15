#pragma once
#include "art.hpp"
#include "wi/road_trial.hpp"
#include "wi/flow_pose.hpp"
#include "wi/session.hpp"
#include <algorithm>
#include <cmath>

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
    p3::Trial trial=p3::Trial::none;
    p3::RoadPlan plan;
    bool reference=false,priorRules=false,baseline=false,pacePanel=false;
    enum class Mark : unsigned char { idle,roll,space,wait };
    static constexpr unsigned window=100;
    // Indexed by simulation time. No capture on a redraw or pause.
    std::array<std::array<Mark,window>,p3::count> history{};
    unsigned watched=p3::count;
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
        clock.clear(0);
    }
    bool comparison() const { return trial!=p3::Trial::none; }
    SDL_FRect area() const {
        return comparison()?SDL_FRect{field.x,field.y,field.w,field.h-100}:field;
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

    void setRoads(unsigned mask) {
        if (!traffic.options().split || traffic.complete()) return;
        releaseAt=0; // A manual change replaces a timed closure.
        if (comparison()) plan.overrideWith(traffic,mask);
        else traffic.block(mask);
    }
    void toggleRoad(unsigned n) {
        setRoads(traffic.stats().blocks^(1u<<n));
    }

    void step() {
        if (!traffic.complete()) {
            traffic.tick(open);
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
        watched=i;
        const auto point=poses.sample(i,alpha,smooth).center;
        scale=18;
        focus(float(point.x),float(point.y));
        rate=1;
    }
    void inspectLongest() {
        if (!comparison()) return;
        if (watched<p3::count) { watched=p3::count; return; }
        unsigned best=0;
        for (unsigned i=1;i<p3::count;++i)
            if (traffic.stop(i).longest>traffic.stop(best).longest) best=i;
        if (traffic.stop(best).longest) inspect(best);
    }

    void reset(SDL_Keycode key,bool shift=false,bool ctrl=false) {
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
        watched=p3::count;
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
        clock.clear(time);
        clock.pause(false,time);
        alpha=0; dragging=rest=false; open=true;
        scale=8; focus(64.5f,64.5f); rate=2;
        if (key==SDLK_H) {
            while (traffic.stats().ticks<p3::paceTick && !traffic.complete()) step();
            inspect(p3::paceUnit);
            scale=26; rate=0;
            const auto point=poses.sample(watched,alpha,smooth).center;
            focus(float(point.x),float(point.y));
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
        time+=std::min<Nanoseconds>(delta,250'000'000)*rates[rate];
        const auto f=clock.sample(time);
        for (unsigned i=0;i<f.steps;++i) step();
        alpha=rest?1:f.alpha;
    }

    void event(const SDL_Event& e) {
        switch (e.type) {
        case SDL_EVENT_QUIT: running=false; break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            dragging=false; clock.focus(false,time); break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: clock.focus(true,time); break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat) break;
            switch (e.key.key) {
            case SDLK_ESCAPE: running=false; break;
            case SDLK_SPACE: clock.pause(!clock.paused(),time); break;
            case SDLK_TAB: rate=(rate+1)%std::size(rates); break;
            case SDLK_G: open=!open; break;
            case SDLK_V: smooth=!smooth; break;
            case SDLK_B: {
                auto pos=std::find(std::begin(batches),std::end(batches),traffic.options().batch);
                const int dir=e.key.mod&SDL_KMOD_SHIFT?-1:1;
                const auto n=int(std::size(batches));
                traffic.batch(batches[(int(pos-std::begin(batches))+n+dir)%n]);
                break;
            }
            case SDLK_F: scale=8; focus(64.5f,64.5f); break;
            case SDLK_J: scale=24; focus(64.5f,64.5f); rate=0; break;
            case SDLK_0: setRoads(0); break;
            case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4:
                toggleRoad(unsigned(e.key.key-SDLK_1)); break;
            case SDLK_I: inspectLongest(); break;
            case SDLK_K: if (comparison()) pacePanel=!pacePanel; break;
            case SDLK_H: case SDLK_T:
            case SDLK_Q: case SDLK_F9: case SDLK_F10: case SDLK_F11: case SDLK_F12:
            case SDLK_F6: case SDLK_F7: case SDLK_F8: case SDLK_F1:
            case SDLK_R: case SDLK_F2: case SDLK_F3: case SDLK_F4: case SDLK_F5:
                reset(e.key.key,(e.key.mod&SDL_KMOD_SHIFT)!=0,(e.key.mod&SDL_KMOD_CTRL)!=0);
                break;
            default: break;
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL: {
            const auto& w=e.wheel;
            if (!inside(w.mouse_x,w.mouse_y,area())) break;
            const float delta=w.direction==SDL_MOUSEWHEEL_FLIPPED?-w.y:w.y;
            const float prior=scale;
            scale=std::clamp(scale*std::pow(1.25f,delta),7.5f,38.f);
            focus(cx+(w.mouse_x-centerX)*(1/prior-1/scale),
                  cy+(w.mouse_y-midY())*(1/prior-1/scale));
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN: {
            const auto& b=e.button;
            const auto chart=traffic.options().split?smallMap:radar;
            if (b.button==SDL_BUTTON_LEFT && inside(b.x,b.y,chart))
                focus((b.x-chart.x)*128/chart.w,(b.y-chart.y)*128/chart.h);
            if (b.button==SDL_BUTTON_LEFT && traffic.options().split &&
                inside(b.x,b.y,{978,roadList,284,4*roadHeight}))
                toggleRoad(unsigned((b.y-roadList)/roadHeight));
            if (b.button==SDL_BUTTON_MIDDLE && inside(b.x,b.y,area())) {
                dragging=true; lastX=b.x; lastY=b.y;
            }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.button==SDL_BUTTON_MIDDLE) dragging=false;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (dragging) {
                focus(cx+(lastX-e.motion.x)/scale,cy+(lastY-e.motion.y)/scale);
                lastX=e.motion.x; lastY=e.motion.y;
            }
            break;
        default: break;
        }
    }
};

void drawPass(SDL_Renderer*,const Art&,const View&);
} // namespace wi::client::cross
