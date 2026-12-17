#pragma once
#include "wi/counterflow.hpp"

namespace wi::p3 {
// View/test bookmarks for the worst stop observed in the T03.21 F9
// replay. The movement scheduler has no knowledge of this selection.
inline constexpr unsigned probeUnit=349-1;  // Display IDs start at 1.
inline constexpr unsigned probeTick=1870;
// Same F9 car and window on each side of the T03.23 comparison.
inline constexpr unsigned paceUnit=209-1,paceTick=2864;

// Use identical departure times and rosters with or without the roadworks.
enum class Trial { none, east, west, late, combined };
inline constexpr Options roster(Trial trial) {
    Options opts;
    opts.split=true;
    opts.fair=trial!=Trial::none;
    opts.adaptive=opts.fair;
    if (trial==Trial::east || trial==Trial::combined) opts.east=350;
    if (trial==Trial::west) opts.east=150;
    if (trial==Trial::late || trial==Trial::combined) opts.delay=360;
    return opts;
}

struct RoadChange {
    unsigned after; // Completed ticks. Affects the following tick.
    unsigned mask;  // Bits 0..3 are inlets 1..4. A set bit means closed.
};
inline constexpr std::array<RoadChange,12> works{{
    {180,5}, {300,10}, {420,0},    // Alternate the straight and side roads.
    {540,9}, {660,6},  {780,0},    // Switch diagonally opposite entrances.
    {900,15},{1080,5}, {1200,10},  // Close both banks, then reopen in stages.
    {1320,15},{1500,10},{1620,0}
}};

class RoadPlan {
public:
    enum class Mode { off, scheduled, manual };
    explicit RoadPlan(Mode mode=Mode::off):mode_(mode) {}
    Mode mode() const { return mode_; }
    unsigned applied() const { return next_; }
    const RoadChange* next() const {
        return mode_==Mode::scheduled && next_<works.size()?&works[next_]:nullptr;
    }
    void apply(Crossing& crossing) {
        while (const auto* change=next()) {
            if (change->after>crossing.stats().ticks) break;
            crossing.block(change->mask);
            ++next_;
        }
    }
    void overrideWith(Crossing& crossing,unsigned mask) {
        crossing.block(mask);
        mode_=Mode::manual;
    }
private:
    Mode mode_;
    unsigned next_=0;
};
} // namespace wi::p3
