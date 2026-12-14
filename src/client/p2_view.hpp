#pragma once

#include "art.hpp"
#include "wi/p2.hpp"
#include "wi/flow_pose.hpp"
#include <algorithm>
#include <cmath>

namespace wi::client::pass {
constexpr SDL_FRect field{0,60,960,600}, radar{1008,108,224,224};
constexpr float centerX=480,centerY=360;
constexpr unsigned rates[]{1,4,8,16};

enum class Cue { quiet,changed,unchanged,invalid,baseline };

struct View {
    const Grid& grid;
    flow::Passage column;
    flow::Poses poses;
    StepClock clock;
    flow::Routes routes=flow::Routes::octile;
    bool smooth=true,settling=false,settled=false;
    Nanoseconds time=0,feedback=0;
    Cue cue=Cue::quiet;
    unsigned rate=2, budget=p2::sliced;
    flow::Merge merge=flow::Merge::pairs;
    double alpha=0;
    float cx=64.5f,cy=64.5f,scale=10;
    bool open=true,running=true,dragging=false;
    float lastX=0,lastY=0;

    explicit View(const Grid& g):grid(g),column(p2::approach(g)) {
        column.order(p2::entry,p2::rally,routes);
        poses.reset(column);
        clock.clear(0);
    }

    void reset() {
        column=p2::approach(grid,merge);
        column.order(p2::entry,p2::rally,routes);
        poses.reset(column);
        settling=settled=false;
        cue=Cue::quiet;
        feedback=0;
        clock.clear(time);
        clock.pause(false,time);
        alpha=0;
        open=true;
        dragging=false;
    }

    void redirect(Cell target) {
        feedback=1'600'000'000;
        if (routes==flow::Routes::axial) { cue=Cue::baseline; return; }
        if (target==column.rally()) { cue=Cue::unchanged; return; }
        if (!column.retarget(target)) { cue=Cue::invalid; return; }
        cue=Cue::changed;
        if (settled) poses.capture(column,true);
        settled=settling=false;
    }

    void update(Nanoseconds delta) {
        feedback-=std::min(delta,feedback);
        if (!feedback) cue=Cue::quiet;
        time+=std::min<Nanoseconds>(delta,250'000'000)*rates[rate];
        const auto frame=clock.sample(time);
        for (unsigned n=0;n<frame.steps;++n) {
            if (!column.complete()) {
                column.tick(budget,open);
                poses.capture(column);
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
        case SDL_EVENT_WINDOW_FOCUS_LOST: dragging=false; clock.focus(false,time); break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: clock.focus(true,time); break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat) break;
            switch (e.key.key) {
            case SDLK_ESCAPE: running=false; break;
            case SDLK_R: reset(); break;
            case SDLK_B: redirect(p2::rally); break;
            case SDLK_C: redirect(p2::north); break;
            case SDLK_N: redirect(p2::south); break;
            case SDLK_H: {
                const auto at=column.rally();
                focus(at.x+.5f,at.y+.5f);
                break;
            }
            case SDLK_D:
                routes=routes==flow::Routes::octile?flow::Routes::axial:flow::Routes::octile;
                reset(); break;
            case SDLK_V: smooth=!smooth; break;
            case SDLK_J: scale=32; focus(46.5f,64.5f); rate=0; break;
            case SDLK_G: open=!open; break;
            case SDLK_TAB: rate=(rate+1)%4; break;
            case SDLK_SPACE: clock.pause(!clock.paused(),time); break;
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
            if (!inside(w.mouse_x,w.mouse_y,field)) break;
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
                if (inside(b.x,b.y,radar))
                    redirect({int((b.x-radar.x)*128/radar.w),int((b.y-radar.y)*128/radar.h)});
                else if (inside(b.x,b.y,field))
                    redirect({int(std::floor(cx+(b.x-centerX)/scale)),
                              int(std::floor(cy+(b.y-centerY)/scale))});
                break;
            }
            if (b.button==SDL_BUTTON_LEFT && inside(b.x,b.y,radar))
                focus((b.x-radar.x)*128/radar.w,(b.y-radar.y)*128/radar.h);
            if ((b.button==SDL_BUTTON_MIDDLE || b.button==SDL_BUTTON_LEFT) &&
                inside(b.x,b.y,field)) {
                dragging=true; lastX=b.x; lastY=b.y;
            }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_UP: dragging=false; break;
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
void drawPass(SDL_Renderer* r,const Art& art,const View& view);
} // namespace wi::client::pass
