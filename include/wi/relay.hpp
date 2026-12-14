#pragma once

#include "wi/traffic.hpp"

namespace wi::relay {
// Shared spawn layouts for the UX01 client and deterministic convoy tests.
constexpr traffic::Cells fourSides{{{4,5},{7,10},{22,5},{23,11}}};
using Formation = std::array<Cell,traffic::convoy>;
constexpr Formation west{{
    {8,8},{8,6},{8,10}, {6,8},{6,6},{6,10},
    {4,8},{4,6},{4,10}, {2,8},{2,6},{2,10}
}};
constexpr Formation sides{{
    {7,8},{7,6},{7,10}, {5,8},{5,6},{5,10},
    {21,8},{21,6},{21,10}, {25,8},{24,6},{24,10}
}};
} // namespace wi::relay
