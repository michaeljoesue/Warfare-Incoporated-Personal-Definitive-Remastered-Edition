#pragma once

#include "wi/viewport.hpp"
#include "wi/world.hpp"
#include <array>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace wi::traffic {
// Fixed scenario counters, not a limit imposed on the World or T01.
constexpr unsigned size = 4;
constexpr unsigned convoy = 12;
constexpr unsigned column = 24;
static_assert(column<32); // One bit per unit in a trial selection.
constexpr unsigned searchBudget = 32'000;
constexpr int horizon = 240;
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
enum class Edit { placed,removed,busy,invalid };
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
    const Grid& navigation() const { return map_; }
    std::span<const Cell> barriers() const { return barriers_; }
    State state() const;
    bool adjusted() const { return adjusted_; }
    unsigned expansions() const { return expanded_; }
    Pose pose(unsigned id,double alpha,bool curves) const;
private:
    friend class Dispatch;
    friend struct wi::QuickSave;
    Result prepare(Lanes& next,unsigned mask,Cell target,bool append,bool& changed) const;
    friend struct FleetFixture; // Tests can restore in-flight segments from captured traces.
    Grid ground_,map_;
    std::vector<Cell> barriers_;
    Lanes lanes_{};
    bool closed_ = false, adjusted_ = false, limited_ = false;
    unsigned expanded_ = 0;
    bool rebuild(Lanes& next);
    void replan();
};

// A single fixed-step owner. Replacing a request destroys its entire
// search, so a superseded route has no callback into the live fleet.
struct PlanJob;
class Dispatch {
public:
    static constexpr unsigned normalBudget=3'072, columnBudget=1'024, inspectBudget=256;
    Dispatch(const Grid& map,std::span<const Cell> starts);
    ~Dispatch();
    Dispatch(const Dispatch&)=delete;
    Dispatch& operator=(const Dispatch&)=delete;

    const Fleet& fleet() const { return live_; }
    bool pending() const { return !intent_.empty(); }
    bool waiting() const { return waiting_; }
    bool rolling() const { return pending() && rolling_; }
    unsigned affected() const { return pending()?affected_:0; }
    unsigned retries() const { return retries_; }
    bool failed() const { return failed_; }
    unsigned serial() const { return serial_; }
    unsigned version() const { return version_; }
    unsigned lastSlice() const { return last_; }
    unsigned expanded() const { return expanded_; }
    unsigned slices() const { return slices_; }
    std::optional<Cell> target() const { return target_; }
    Result order(unsigned mask,Cell target,bool append=false);
    void stop(unsigned mask);
    bool toggleGate();
    Edit toggleBarrier(Cell cell);
    bool clearBarriers();
    bool crossing();
    bool formationRoute(std::span<const Cell> offsets);
    void tick(unsigned budget=normalBudget);
private:
    friend struct wi::QuickSave;
    unsigned startCost() const;
    std::span<const unsigned> budgets() const;
    bool rebuildJob(unsigned spent,std::span<const unsigned> history);
    Fleet live_;
    Lanes intent_;
    std::unique_ptr<PlanJob> job_;
    std::optional<Cell> target_;
    unsigned serial_=0,version_=0,last_=0,expanded_=0,slices_=0;
    bool adjusted_=false,waiting_=false,failed_=false;
    unsigned affected_=0,lead_=0,retries_=0;
    bool rolling_=false,ready_=false;
    void submit(Lanes next,bool adjusted,std::optional<Cell> target,unsigned changed);
    void beginJob();
    void proceed();
    void interrupt(unsigned stopped);
    bool replaceBarriers(std::vector<Cell> next);
};
} // namespace wi::traffic
