#pragma once

#include <cstddef>
#include <iosfwd>
#include <vector>

namespace wi {
struct Cell {
    int x;
    int y;
    bool operator==(const Cell&) const = default;
};

class Grid {
public:
    explicit Grid(std::istream& source);
    int width() const { return width_; }
    int height() const { return height_; }
    Cell start() const { return start_; }
    bool contains(Cell c) const;
    bool passable(Cell c) const;
    // An empty path means no steps. Callers handle start == target separately.
    std::vector<Cell> path(Cell start, Cell target) const;

private:
    int id(Cell c) const { return c.y * width_ + c.x; }
    int width_ = 0, height_ = 0;
    Cell start_{-1, -1};
    std::vector<unsigned char> walls_;
};

enum class Result { accepted, already_there, outside, blocked, unreachable };

class World {
public:
    explicit World(Grid map);
    Result move(Cell goal);
    void stop();
    void advance();
    void reset();
    Cell position() const { return position_; }
    std::size_t remaining() const { return route_.size() - cursor_; }
    unsigned long long tick() const { return tick_; }
    const Grid& map() const { return grid_; }
private:
    Grid grid_;
    Cell position_;
    std::vector<Cell> route_;
    std::size_t cursor_ = 0;
    unsigned long long tick_ = 0;
};
} // namespace wi
