#include "wi/drive.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace wi::drive {
// The two lanes merge on a cubic transition from x=-13 to -5. Both
// profiles run on exactly the same guideway and use the same signals.
Pose sample(unsigned side,double progress) {
    const double u=std::clamp((std::abs(progress)-5.)/8.,0.,1.);
    const double lift=3*u*u*(3-2*u);
    const double slope=(progress<0?1:-1)*(18./8)*u*(1-u);
    const double sign=side?-1.:1.;
    return {64.5+sign*progress,64.5-sign*lift,
            (side?180.:0.)+std::atan(slope)*180/std::numbers::pi};
}

Run::Run(Profile p):profile(p) {
    for (unsigned i=0;i<total;++i) cars[i].position=-goal(perSide-1-i%perSide);
}

namespace {
// Distance consumed by this tick and the remaining discrete braking
// ramp before the speed is at or below the limit.
int brakeDistance(int speed,int limit,int decel) {
    if (speed<=limit) return 0;
    const int n=(speed-limit+decel-1)/decel;
    return n*speed-decel*n*(n-1)/2;
}
void move(Car& car,int ceiling,const Tune& tune) {
    const int room=ceiling-car.position;
    int v=std::min(tune.cruise,car.speed+tune.accel);
    // Maximum guideway heading derivative is below 16.12 degrees per
    // longitudinal cell. Reserve a little margin for angle quantization.
    const int turnSpeed=(tune.turn-1)*unit/162;
    const int beforeBend=std::max(0,-13*unit-car.position);
    while (v>0 && (brakeDistance(v,0,tune.brake)>room ||
           (car.position<13*unit && brakeDistance(v,turnSpeed,tune.brake)>beforeBend))) --v;
    car.position+=v;
    car.speed=v;
    const int angle=int(std::lround(sample(0,double(car.position)/unit).degrees*10));
    car.yaw+=std::clamp(angle-car.yaw,-tune.turn,tune.turn);
}
}

void Run::advance(bool open) {
    if (complete()) return;
    ++tick;
    const auto tune=settings(profile);
    // Never revoke a release during braking. A change of direction waits
    // for the tail to leave the full merge, not just the narrowest tile.
    if (released[owner]==passed[owner] && batch==4 && released[1-owner]<perSide) {
        owner=1-owner;
        batch=0;
        ++changes;
    }
    const unsigned n=released[owner];
    if (open && batch<4 && n<perSide &&
        (!n || cars[owner*perSide+n-1].position>=-line)) {
        ++released[owner];
        ++batch;
    }
    for (unsigned i=0;i<total;++i) {
        auto& car=cars[i];
        if (car.arrived) continue;
        const unsigned side=i/perSide,rank=i%perSide;
        const int dest=goal(rank);
        int ceiling=rank<released[side]?dest:-line;
        if (rank) ceiling=std::min(ceiling,cars[i-1].position-tune.gap);
        const auto prior=car;
        move(car,ceiling,tune);
        if (prior.position<line && car.position>=line) {
            ++passed[side];
            lastPass=tick;
        }
        if (car.position==dest && !car.speed) {
            car.arrived=tick;
            ++parked;
        } else if (car.speed) car.wait=0;
        else {
            if (prior.speed) { ++car.stops; ++stops; }
            car.longest=std::max(car.longest,++car.wait);
            longest=std::max(longest,car.longest);
        }
    }
}
} // namespace wi::drive
