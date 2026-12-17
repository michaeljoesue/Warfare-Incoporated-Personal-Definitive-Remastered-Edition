#include "wi/world.hpp"

#include <algorithm>
#include <cstddef>
#include <istream>
#include <stdexcept>
#include <string>
#include <utility>

namespace wi {
Grid::Grid(std::istream& input) {
    std::string row;
    constexpr int max_side = 256;
    while (std::getline(input, row)) {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.empty() || row.size() > max_side || height_ == max_side)
            throw std::invalid_argument("Grid dimensions must be 1..256");
        if (!height_) width_ = static_cast<int>(row.size());
        if (static_cast<int>(row.size()) != width_)
            throw std::invalid_argument("Unequal map rows");
        for (int x = 0; x < width_; ++x) {
            char tile = row[x];
            if (tile == 'S') {
                if (start_.x >= 0) throw std::invalid_argument("Duplicate start");
                start_ = {x, height_};
            } else if (tile != '#' && tile != '.' && tile != 'A' && tile != 'B') {
                throw std::invalid_argument("Unknown tile");
            }
            walls_.push_back(tile == '#');
        }
        ++height_;
    }
    if (input.bad() || start_.x < 0) throw std::invalid_argument("Missing start or invalid input");
}

bool Grid::contains(Cell c) const {
    return c.x >= 0 && c.y >= 0 && c.x < width_ && c.y < height_;
}

bool Grid::passable(Cell c) const {
    return contains(c) && !walls_[id(c)];
}

Grid Grid::withBarriers(std::span<const Cell> cells) const {
    auto copy=*this;
    for (Cell p:cells) {
        if (!copy.passable(p)) throw std::invalid_argument("Invalid barrier");
        copy.walls_[id(p)]=1;
    }
    return copy;
}

std::vector<Cell> Grid::path(Cell start, Cell target) const {
    if (!passable(start) || !passable(target) || start == target) return {};
    // Uniform four-way cost. Discovery order is also the deterministic tie breaker.
    constexpr Cell offsets[] = {{0,-1},{1,0},{0,1},{-1,0}};
    std::vector<int> parent(walls_.size(), -1);
    std::vector<Cell> queue{start};
    parent[id(start)] = id(start);
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const Cell here = queue[head];
        for (Cell d : offsets) {
            const Cell next{here.x + d.x, here.y + d.y};
            if (!passable(next) || parent[id(next)] != -1) continue;
            parent[id(next)] = id(here);
            if (next == target) {
                std::vector<Cell> route;
                for (int k = id(next); k != id(start); k = parent[k])
                    route.push_back({k % width_, k / width_});
                std::reverse(route.begin(), route.end());
                return route;
            }
            queue.push_back(next);
        }
    }
    return {};
}

World::World(Grid map) : grid_(std::move(map)), position_(grid_.start()) {}

Result World::move(Cell goal) {
    if (!grid_.contains(goal)) return Result::outside;
    if (!grid_.passable(goal)) return Result::blocked;
    if (position_ == goal) {
        stop();
        return Result::already_there;
    }
    auto path = grid_.path(position_, goal);
    if (path.empty()) return Result::unreachable; // Failed orders preserve an active route.
    route_ = std::move(path);
    cursor_ = 0;
    return Result::accepted;
}

void World::advance() {
    ++tick_;
    if (remaining()) position_ = route_[cursor_++];
}

void World::stop() {
    route_.clear();
    cursor_ = 0;
}

void World::reset() {
    stop();
    position_ = grid_.start();
    tick_ = 0;
}
} // namespace wi
