#pragma once
#include "pass_metrics.hpp"
#include <cstdio>
#include <string>
#include "wi/session.hpp"
#include <stdexcept>

namespace wi::client {
// Exercise the in-game logger on software frames. Durations are evidence,
// never a pass/fail threshold on a shared runner.
template<class View,class Paint,class Action>
void samplePass(View& v,const char* scene,const char* phase,Paint draw,Action input) {
    const std::string name=std::string(scene)+"-"+phase+".csv";
    PassMetrics log;
    if (!log.begin(std::ofstream(name))) throw std::runtime_error("Sample log");
    for (unsigned i=0;i<48;++i) {
        const auto start=SDL_GetTicksNS();
        const bool action=input(i);
        if (action) log.input(start);
        const auto now=SDL_GetTicksNS();
        v.update(StepClock::period/8);
        const auto sim=SDL_GetTicksNS();
        draw(false);
        const auto drawn=SDL_GetTicksNS();
        draw(true);
        log.record(v,phase,start,now,sim,drawn,SDL_GetTicksNS());
    }
    if (!log.finish()) throw std::runtime_error("Short sample log");
    const auto us=[&](unsigned pct){ return static_cast<unsigned long long>(log.percentile(pct)/1000); };
    std::printf("T03 timing: %s %s frames=48 p50_us=%llu p95_us=%llu p99_us=%llu\n",
                scene,phase,us(50),us(95),us(99));
}
} // namespace wi::client
