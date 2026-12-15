#pragma once
#include "wi/flow.hpp"
#include <stdexcept>

namespace wi::p2 {
inline constexpr unsigned count=500, warmup=7;
inline constexpr Cell entry{64,64},rally{104,64},north{104,38},south{104,87};
inline constexpr unsigned full=2*128*128;
inline constexpr unsigned sliced=4608;
inline constexpr unsigned timeout=6000;

// Starts 500 real motions before replacing the entire order, including
// the route tree, partway through a three-tick edge.
inline flow::Passage approach(const Grid& grid,flow::Merge merge=flow::Merge::pairs,
                              flow::Handoff handoff=flow::Handoff::carry,
                              flow::Parking parking=flow::Parking::nearby,
                              flow::Repeat repeat=flow::Repeat::adaptive) {
    if (grid.width()!=128 || grid.height()!=128) throw std::invalid_argument("P2 dimensions");
    std::vector<Cell> starts;
    for (unsigned i=0;i<count;++i)
        starts.push_back({grid.start().x+int(i%20)*2,grid.start().y+int(i/20)*4});
    flow::Passage group(grid,starts,merge,handoff,parking,repeat);
    group.order({24,6},{42,7});
    for (unsigned i=0;i<warmup;++i) group.tick(full);
    if (group.stats().moving!=count) throw std::logic_error("P2 needs 500 moving units");
    return group;
}
} // namespace wi::p2
