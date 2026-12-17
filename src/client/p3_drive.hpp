#pragma once
#include "wi/drive.hpp"
#include "wi/session.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <optional>

namespace wi::client::cross {
// Both controllers receive each input on the same tick. The 500-car
// trial and its clock remain untouched while this experiment is open.
struct DriveTrial {
    struct Pair {
        std::array<drive::Run,2> runs{drive::Run{drive::Profile::brisk},drive::Run{drive::Profile::steady}};
        std::array<drive::Run,2> previous=runs;
        bool open=true;
        bool done() const { return runs[0].complete() && runs[1].complete(); }
    };
    Pair live{};
    struct Bookmark {
        Pair pair;
        Nanoseconds balance;
        unsigned shown,watched,rate;
    };
    std::optional<Bookmark> bookmark;
    bool visible=false,paused=false,focused=true;
    unsigned shown=0,watched=0,rate=1;
    Nanoseconds balance=0;
    static constexpr unsigned speeds[]{1,4,8,16};
    static constexpr float zoom=20,mid=265;
    const drive::Run& run() const { return live.runs[shown]; }
    drive::Pose pose(unsigned i) const {
        const auto& a=live.previous[shown].cars[i];
        const auto& b=run().cars[i];
        const auto d=i/drive::perSide;
        const double u=run().complete()?1.:double(balance)/StepClock::period;
        auto p=drive::sample(d,(a.position+(b.position-a.position)*u)/drive::unit);
        p.degrees=(d?180:0)+(a.yaw+(b.yaw-a.yaw)*u)/10.;
        p.x=640+(p.x-64.5)*zoom;
        p.y=mid+(p.y-64.5)*zoom;
        return p;
    }
    void update(Nanoseconds elapsed) {
        if (!focused || paused || live.done()) return;
        balance+=std::min<Nanoseconds>(elapsed,100'000'000)*speeds[rate];
        while (balance>=StepClock::period) {
            balance-=StepClock::period;
            live.previous=live.runs;
            for (auto& controller:live.runs) controller.advance(live.open);
        }
    }
    void input(const SDL_Event& e) {
        if (e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_LEFT) {
            double best=15*15;
            for (unsigned i=0;i<drive::total;++i) {
                const auto p=pose(i);
                const double dx=p.x-e.button.x,dy=p.y-e.button.y;
                if (dx*dx+dy*dy<best) { best=dx*dx+dy*dy; watched=i; }
            }
        }
        if (e.type!=SDL_EVENT_KEY_DOWN || e.key.repeat) return;
        switch (e.key.key) {
        case SDLK_SPACE: paused=!paused; break;
        case SDLK_TAB: rate=(rate+1)%std::size(speeds); break;
        case SDLK_T: shown=1-shown; break;
        case SDLK_G: live.open=!live.open; break;
        case SDLK_N: watched=(watched+1)%drive::total; break;
        case SDLK_R: live=Pair{}; balance=0; paused=false; break;
        case SDLK_F6: bookmark=Bookmark{live,balance,shown,watched,rate}; break;
        case SDLK_F9:
            if (bookmark) {
                live=bookmark->pair;
                balance=bookmark->balance;
                shown=bookmark->shown;
                watched=bookmark->watched;
                rate=bookmark->rate;
                paused=true;
            }
            break;
        default: break;
        }
    }
};
} // namespace wi::client::cross
