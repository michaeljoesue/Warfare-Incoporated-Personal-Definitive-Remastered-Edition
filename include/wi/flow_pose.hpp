#pragma once
#include "wi/flow.hpp"

namespace wi::flow {
// Presentation state only. Capture every fixed tick, including catch-up
// ticks that won't have their own video frame.
class Poses {
public:
    void reset(std::span<const Member> units);
    void capture(std::span<const Member> units,bool rest=false);
    void reset(const Passage& group) { reset(group.members()); }
    void capture(const Passage& group,bool rest=false) { capture(group.members(),rest); }
    traffic::Pose sample(std::size_t index,double alpha,bool smooth) const;
private:
    struct Frame {
        viewport::Point start,prior,velocity;
        double from,turn,desired;
    };
    std::vector<Frame> frames_;
};
} // namespace wi::flow
