#pragma once
#include "wi/cell.hpp"
#include <array>
#include <cstdint>

namespace wi::ux {
// Clockwise from north. Slot zero is the neutral stance, slots 1..6
// walk, and slots 7..9 form a short, non-looping idle glance.
constexpr std::array<Cell,8> compass{{
    {0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}
}};
struct FootPose {
    static constexpr unsigned samples=8;
    unsigned facing=2,slot=0,sub=0;
    bool walking() const { return slot>=1 && slot<=6; }
    bool operator==(const FootPose&) const = default;
};

// One step between two cells, and how much of it has been walked.
struct Tick {
    Cell from{},to{};
    int part=1,duration=1;
};
// Ground plane positions in map cells, before the foot is lifted. The
// planted half of the stride retreats exactly as fast as the body advances.
struct Shoe {
    double forward=0,lift=0;
};
Shoe shoe(FootPose pose,bool right);

struct Gait {
    static constexpr unsigned cell=120'000,diagonal=169'706,stride=115'200;
    unsigned phase=0,travel=0,facing=2;
    unsigned delay=0,idle=0;
    std::uint32_t random=1;
    void reset(unsigned unit);
    // Begin one reservation interval. Called only when the planner has
    // actually advanced, never for a screen refresh or a camera operation.
    void begin(const Tick& step);
    void rest(bool blocked);
    FootPose pose(double alpha) const;
    bool operator==(const Gait&) const = default;
private:
    unsigned draw();
    void schedule();
};
} // namespace wi::ux
