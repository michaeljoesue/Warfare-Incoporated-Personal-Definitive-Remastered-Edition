#include "wi/session.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace wi {
FrameStep StepClock::sample(Nanoseconds now) {
    const auto elapsed = last_ && now >= *last_ ? now - *last_ : 0;
    rebase(now);
    unsigned steps = 0;
    if (!suspended()) {
        const Nanoseconds rate = fast_ ? 2 : 1;
        const auto capacity = std::numeric_limits<Nanoseconds>::max() - balance_;
        balance_ += std::min(elapsed, capacity / rate) * rate;
        steps = static_cast<unsigned>(std::min<Nanoseconds>(limit, balance_ / period));
        balance_ -= steps * period;
    }
    // Never extrapolate beyond the latest completed state when catching up.
    return {steps, balance_ / period, std::min(1.0, double(balance_) / period)};
}

void StepClock::pause(bool value, Nanoseconds now) {
    if (value != paused_) { paused_ = value; rebase(now); }
}
void StepClock::focus(bool value, Nanoseconds now) {
    if (value != focused_) { focused_ = value; rebase(now); }
}
void StepClock::clear(Nanoseconds now) {
    balance_ = 0;
    rebase(now);
}
void StepClock::doubleSpeed(bool on, Nanoseconds now) {
    if (fast_ != on) { fast_ = on; rebase(now); }
}

viewport::Point interpolate(Cell from, Cell to, double alpha) {
    const double a = std::clamp(alpha, 0.0, 1.0);
    return {0.5 + from.x + (double(to.x) - from.x) * a,
            0.5 + from.y + (double(to.y) - from.y) * a};
}

Session::Session(Grid map) : world_(std::move(map)), previous_(world_.position()) {}

FrameStep Session::update(Nanoseconds now) {
    const auto frame = clock.sample(now);
    for (unsigned i = 0; i < frame.steps; ++i) {
        previous_ = world_.position();
        world_.advance();
        const Cell here = world_.position();
        if (here != previous_) direction_ = {here.x - previous_.x, here.y - previous_.y};
        if (!world_.remaining()) goal_.reset();
    }
    alpha_ = frame.alpha;
    return frame;
}

Result Session::order(Cell goal) {
    const auto result = world_.move(goal);
    if (result == Result::accepted) goal_ = goal;
    if (result == Result::already_there) goal_.reset();
    return result;
}
void Session::stop() {
    world_.stop();
    goal_.reset();
}
void Session::reset(Nanoseconds now) {
    world_.reset();
    previous_ = world_.position();
    goal_.reset();
    direction_ = {1,0};
    alpha_ = 0;
    clock.clear(now);
}
viewport::Point Session::center(bool smooth) const {
    return interpolate(previous_, world_.position(), smooth ? alpha_ : 1.0);
}
} // namespace wi
