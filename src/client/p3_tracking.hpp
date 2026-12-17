#pragma once
#include "p3_transit.hpp"
#include <array>
#include <vector>

namespace wi::client::cross {
// Display-only history. Keep one entry per completed edge so a late
// selection can see the trip from the start, including any revisits.
struct Visit {
    Cell cell;
    unsigned waited=0;
    bool operator==(const Visit&) const = default;
};
struct Trails {
    TransitLog transit;
    std::array<std::vector<Visit>,p3::count> paths;
    void reset(const p3::Crossing& traffic) {
        transit={};
        unsigned i=0;
        for (const auto& car:traffic.members()) {
            auto& path=paths[i++];
            path.clear();
            path.push_back({car.motion.from});
        }
    }
    void capture(const p3::Crossing& traffic) {
        unsigned i=0;
        for (const auto& car:traffic.members()) {
            transit.record(i,traffic);
            const auto& m=car.motion;
            auto& path=paths[i++];
            if (m.from!=m.to && m.part==m.duration) path.push_back({m.to});
            else if (car.wait) path.back().waited=car.wait;
        }
    }
};

// Manual changes take effect between completed ticks, after the scheduled
// road change at that time. Preserve insertion order even while paused.
enum class Control { roads,gate,batch,rally };
struct RallyOrder {
    Members ids;
    Cell target;
};
struct Change {
    unsigned after;
    Control control;
    unsigned value;
};
} // namespace wi::client::cross
