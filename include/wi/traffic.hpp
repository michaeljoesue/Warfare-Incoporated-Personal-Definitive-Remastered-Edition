#pragma once

#include "wi/viewport.hpp"
#include "wi/world.hpp"
#include <array>
#include <deque>
#include <optional>
#include <span>
#include <vector>

namespace wi::traffic {
// Fixed scenario counters, not a limit imposed on the World or T01.
constexpr unsigned size = 4;
constexpr unsigned convoy = 12;
constexpr unsigned searchBudget = 32'000;
constexpr Cell gate{14,8};
using Cells = std::array<Cell,size>;
using Goals = std::deque<Cell>;

struct Tick {
    Cell from{}, to{};
    int part = 1, duration = 1;
    bool operator==(const Tick&) const = default;
};
struct Lane {
    Tick current;
    std::deque<Tick> future;
    Goals orders;
    Cell heading{1,0};
    Cell incoming{};
    unsigned wait = 0;
    bool operator==(const Lane&) const = default;
};
using Lanes = std::vector<Lane>;

enum class State { ready, moving, held, limit };
struct Pose { viewport::Point center; double degrees; };

bool legal(const Grid& grid, Cell from, Cell to, bool closed);
bool separated(const Tick& a, const Tick& b);

// Terrain-only 10/14 distances, indexed by row. Occupancy is time-dependent.
std::vector<int> travelCosts(const Grid& grid, Cell from, bool closed);

// For a new move, find the nearest reachable free endpoint. Ties prefer
// cheaper paths, then row-major cell index. Walls and outside clicks fail.
std::optional<Cell> resolve(const Grid& map, Cell from, Cell target,
                            const std::vector<Cell>& taken);

class Fleet {
public:
    Fleet(const Grid& map, std::span<const Cell> starts);
    unsigned count() const { return static_cast<unsigned>(lanes_.size()); }
    Result order(unsigned mask,Cell target,bool append=false);
    void stop(unsigned mask);
    bool toggleGate();
    bool crossing();
    void tick();
    const Lane& lane(unsigned i) const { return lanes_.at(i); }
    bool closed() const { return closed_; }
    State state() const;
    bool adjusted() const { return adjusted_; }
    unsigned expansions() const { return expanded_; }
    Pose pose(unsigned id,double alpha,bool curves) const;
private:
    friend struct FleetFixture; // Tests can restore in-flight segments from captured traces.
    Grid map_;
    Lanes lanes_{};
    bool closed_ = false, adjusted_ = false, limited_ = false;
    unsigned expanded_ = 0;
    bool rebuild(Lanes& next);
    void replan();
};
} // namespace wi::traffic
