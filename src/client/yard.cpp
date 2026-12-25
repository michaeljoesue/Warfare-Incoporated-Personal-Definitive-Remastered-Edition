#include "yard.hpp"
#include <algorithm>
#include <cmath>
namespace wi::basin::ui {
YardClock::YardClock(double age,double progress) {
    // Mechanics run on age. Paid production has an independent clock.
    const GeneratorClock shared(age);
    blink=shared.blink;
    cool=shared.cool;
    fan=int(std::fmod(std::max(0.,age),12.5)*30/12.5+1e-6)%30;
    work=int(std::fmod(std::max(0.,progress),150.)*30/12.5+1e-6)%360;
}
YardClock YardClock::at(const World& w,const Actor& a,float subTick) {
    YardClock clock(double(w.ticks-a.born)+subTick);
    const auto frames=[](double ticks) { return int(ticks*30/12.5+1e-6); };
    if (a.yard.ready>=0) {
        clock.work=a.yard.returning(frames(w.ticks-a.yard.ready+double(subTick)));
        clock.half=int((w.ticks-a.yard.ready+double(subTick))*4.8+2e-6)%2;
        clock.lift=clock.work>=150 && clock.work<270;
    } else if (a.n && a.work<duration(a.queue[0])*100) {
        const int kind=a.queue[0],full=duration(kind)*100,step=w.constructionPace(a.side);
        const int next=int(std::int64_t(cost(kind))*std::min(full,a.work+step)/full)-a.paid;
        clock.stalled=!a.enabled || !step || w.team[a.side].credits<next;
        const double paid=(a.work+(clock.stalled?0.:double(subTick)*step))/100.;
        clock.work=YardCycle::working(frames(paid-a.yard.delay));
        clock.half=int(std::max(0.,paid-a.yard.delay)*4.8+2e-6)%2;
    }
    return clock;
}
}
