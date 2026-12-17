#pragma once
#include "wi/traffic.hpp"

namespace wi::flow {
inline void advanceOrPark(traffic::Tick& m) {
    if (m.part<m.duration) ++m.part;
    else m={m.to,m.to,1,1};
}

// Check the whole commitment, even if the other vehicle stops at the
// end of its edge. A following vehicle must always be able to stop too.
inline bool compatible(traffic::Tick a,traffic::Tick b) {
    while (true) {
        if (!traffic::separated(a,b)) return false;
        if (a.part==a.duration && b.part==b.duration) return true;
        advanceOrPark(a);
        advanceOrPark(b);
    }
}
} // namespace wi::flow
