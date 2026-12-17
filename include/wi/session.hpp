#pragma once

#include "wi/viewport.hpp"
#include "wi/world.hpp"
#include <cstdint>
#include <optional>

namespace wi {
using Nanoseconds = std::uint64_t;

struct FrameStep {
    unsigned steps;
    Nanoseconds pending;
    double alpha;
};

// All times come from the host. Only the session advances the logical world.
class StepClock {
public:
    static constexpr Nanoseconds period = 80'000'000;
    static constexpr unsigned limit = 5;
    FrameStep sample(Nanoseconds now);
    void rebase(Nanoseconds now) { last_ = now; }
    void pause(bool value, Nanoseconds now);
    void focus(bool value, Nanoseconds now);
    bool suspended() const { return paused_ || !focused_; }
    bool fast() const { return fast_; }
    bool paused() const { return paused_; }
    void clear(Nanoseconds now);
    void doubleSpeed(bool on, Nanoseconds now);

private:
    friend struct QuickSave;
    std::optional<Nanoseconds> last_;
    Nanoseconds balance_ = 0;
    bool paused_ = false, focused_ = true, fast_ = false;
};

viewport::Point interpolate(Cell from, Cell to, double alpha);

class Session {
public:
    explicit Session(Grid map);
    FrameStep update(Nanoseconds now);
    Result order(Cell goal);
    void stop();
    void reset(Nanoseconds now);
    const World& world() const { return world_; }
    std::optional<Cell> destination() const { return goal_; }
    viewport::Point center(bool smooth = true) const;
    Cell direction() const { return direction_; }
    StepClock clock;

private:
    friend struct QuickSave;
    World world_;
    Cell previous_;
    Cell direction_{1,0};
    std::optional<Cell> goal_;
    double alpha_ = 0;
};
} // namespace wi
