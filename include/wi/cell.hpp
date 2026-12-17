#pragma once

namespace wi {
struct Cell {
    int x;
    int y;
    bool operator==(const Cell&) const = default;
};
} // namespace wi
