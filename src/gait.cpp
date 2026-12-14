#include "wi/gait.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace wi::ux {
unsigned Gait::draw() {
    random^=random<<13;
    random^=random>>17;
    random^=random<<5;
    return random;
}
void Gait::schedule() { delay=50+draw()%51; }
void Gait::reset(unsigned unit) {
    *this=Gait{};
    random=0x6215f731u^(0x9e3779b9u*(unit+1));
    phase=((unit*5)%6)*(stride/6);
    schedule();
}

void Gait::begin(const traffic::Tick& step) {
    if (step.from==step.to) { travel=0; return; }
    const Cell dir{step.to.x-step.from.x,step.to.y-step.from.y};
    const auto it=std::find(compass.begin(),compass.end(),dir);
    if (it==compass.end() || step.part<1 || step.part>step.duration)
        throw std::invalid_argument("Invalid infantry motion");
    facing=static_cast<unsigned>(it-compass.begin());
    // Difference of cumulative endpoints gives the exact edge length,
    // including the remainder of a diagonal split into four intervals.
    const unsigned length=dir.x && dir.y ? diagonal : cell;
    travel=length*step.part/step.duration-length*(step.part-1)/step.duration;
    phase=(phase+travel)%stride;
    idle=delay=0;
}

void Gait::rest(bool blocked) {
    travel=0;
    if (blocked) { idle=delay=0; return; }
    if (idle) {
        if (++idle>12) { idle=0; schedule(); }
        return;
    }
    if (!delay) schedule();
    if (--delay) return;
    const auto turn=draw()%4;
    facing=(facing+(turn==2?7:turn==3?1:0))%8;
    idle=1;
}

FootPose Gait::pose(double alpha) const {
    if (travel) {
        const auto start=(phase+stride-travel%stride)%stride;
        const auto walked=static_cast<unsigned>(travel*std::clamp(alpha,0.,1.));
        constexpr unsigned samples=FootPose::samples;
        const unsigned frame=((start+walked)%stride)*6*samples/stride;
        return {facing,1+frame/samples,frame%samples};
    }
    // After a 45 degree turn show the matching standing pose first.
    constexpr unsigned glance[]{0,7,8,9,8,7};
    return {facing,idle?glance[(idle-1)/2]:0};
}
Shoe shoe(FootPose pose,bool right) {
    if (!pose.walking()) return {right?-.025:.025,0};
    // Six authored keys. Bake in-between poses once for the trial atlas.
    constexpr double forward[]{3,1,-1,-3,-1.7,1.55};
    constexpr double lift[]{0,0,0,0,.092,.109};
    const unsigned a=(pose.slot-1+(right?3:0))%6;
    const unsigned b=(a+1)%6;
    const double blend=(pose.sub+.5)/FootPose::samples;
    return {std::lerp(forward[a],forward[b],blend)*Gait::stride/(12.*Gait::cell),
            std::lerp(lift[a],lift[b],blend)};
}
} // namespace wi::ux
