#include "wi/flow_pose.hpp"
#include "wi/session.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace wi::flow {
namespace {
viewport::Point velocity(traffic::Tick m) {
    return {double(m.to.x-m.from.x)/m.duration,double(m.to.y-m.from.y)/m.duration};
}
double bearing(Cell h) {
    return std::atan2(double(h.y),double(h.x))*180/std::numbers::pi;
}
} // namespace

void Poses::reset(const Passage& group) {
    frames_.clear();
    for (const auto& u:group.members()) {
        const auto speed=velocity(u.motion);
        frames_.push_back({{},speed,speed,bearing(u.heading),0,bearing(u.heading)});
    }
    capture(group);
}

void Poses::capture(const Passage& group,bool rest) {
    std::size_t i=0;
    for (const auto& u:group.members()) {
        auto& f=frames_.at(i++);
        const auto& m=u.motion;
        f.start=interpolate(m.from,m.to,rest?1.0:double(m.part-1)/m.duration);
        f.prior=f.velocity;
        f.velocity=rest?viewport::Point{0,0}:velocity(m);
        f.from=std::remainder(f.from+f.turn,360.0);
        f.desired=bearing(u.heading);
        f.turn=std::clamp(std::remainder(f.desired-f.from,360.0),-45.0,45.0);
    }
}

traffic::Pose Poses::sample(std::size_t i,double alpha,bool smooth) const {
    const auto& f=frames_.at(i);
    const double t=std::clamp(alpha,0.0,1.0);
    // Exact mean of the last half tick of the piecewise linear route.
    // Integrating both velocities keeps position and tangent continuous.
    // All vehicles lag by at most 0.25 tick (20 ms at 1x). No prediction.
    const double overlap=smooth?std::max(0.0,0.5-t):0.0;
    const double before=overlap*overlap,now=smooth?t-0.25+before:t;
    return {{f.start.x+now*f.velocity.x-before*f.prior.x,
             f.start.y+now*f.velocity.y-before*f.prior.y},
            smooth?f.from+t*f.turn:f.desired};
}
} // namespace wi::flow
