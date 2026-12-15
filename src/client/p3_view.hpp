#pragma once
#include "art.hpp"
#include "wi/counterflow.hpp"
#include "wi/flow_pose.hpp"
#include "wi/session.hpp"
#include <algorithm>
#include <cmath>

namespace wi::client::cross {
constexpr SDL_FRect field{0,60,960,600},radar{1025,77,190,190};
constexpr float centerX=480,centerY=360;
constexpr unsigned rates[]{1,4,8,16,32};
constexpr unsigned batches[]{1,8,16,32,64};

struct View {
    const Grid& grid;
    p3::Crossing traffic;
    flow::Poses poses;
    StepClock clock;
    Nanoseconds time=0;
    unsigned rate=2;
    float cx=64.5f,cy=64.5f,scale=8;
    double alpha=0;
    bool running=true,open=true,smooth=true,dragging=false,rest=false;
    float lastX=0,lastY=0;

    explicit View(const Grid& g):grid(g),traffic(g) {
        poses.reset(traffic.members());
        clock.clear(0);
    }
    void focus(float x,float y) {
        const float hw=field.w/(2*scale),hh=field.h/(2*scale);
        cx=std::clamp(x,hw,128-hw);
        cy=std::clamp(y,hh,128-hh);
    }

    static bool inside(float x,float y,const SDL_FRect& box) {
        return x>=box.x && x<box.x+box.w && y>=box.y && y<box.y+box.h;
    }


    void step() {
        if (!traffic.complete()) {
            traffic.tick(open);
            poses.capture(traffic.members());
        } else if (!rest) {
            poses.capture(traffic.members(),true);
            rest=true;
        }
    }

    void reset(SDL_Keycode key) {
        p3::Options opts;
        if (key==SDLK_F3) opts.east=350;
        if (key==SDLK_F4) opts.east=150;
        if (key==SDLK_F5) opts.delay=360;
        traffic=p3::Crossing(grid,opts);
        poses.reset(traffic.members());
        clock.clear(time);
        clock.pause(false,time);
        alpha=0; dragging=rest=false; open=true;
        scale=8; focus(64.5f,64.5f); rate=2;
        if (key==SDLK_F2) {
            const auto& s=traffic.stats();
            while (s.ticks<1000 && !(s.inside>=3 && s.owner>=0 && s.side[1-s.owner].gateWait))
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
            case SDLK_R: case SDLK_F2: case SDLK_F3: case SDLK_F4: case SDLK_F5:
                reset(e.key.key); break;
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
            if (b.button==SDL_BUTTON_LEFT && inside(b.x,b.y,radar))
                focus((b.x-radar.x)*128/radar.w,(b.y-radar.y)*128/radar.h);
            if (b.button==SDL_BUTTON_MIDDLE && inside(b.x,b.y,field)) {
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
