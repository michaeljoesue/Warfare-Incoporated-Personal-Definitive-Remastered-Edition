#pragma once
#include "wi/flow.hpp"
#include <array>
#include <bitset>

namespace wi::p3 {
inline constexpr unsigned count=500;
inline constexpr int row=64;
inline constexpr std::array<int,2> mouth{59,69};
inline constexpr std::array<int,2> sign{1,-1};
inline constexpr Cell entry(unsigned side) { return {mouth[side],row-sign[side]}; }
inline constexpr Cell exitCell(unsigned side) { return {mouth[1-side],row-sign[side]}; }

// Viewed from each bank, two short roads run along the sides of a
// raised island. Each has a removable barrier across its outer edge.
inline constexpr int reach=5;
inline constexpr Cell bank(unsigned d,int across,int back) {
    return {entry(d).x-sign[d]*across,entry(d).y-sign[d]*back};
}
inline constexpr Cell inlet(unsigned n) {
    return n%2 ? bank(n/2,0,reach) : bank(n/2,reach,0);
}
inline constexpr int inletNumber(Cell p,unsigned d) {
    return p==inlet(2*d)?int(2*d):p==inlet(2*d+1)?int(2*d+1):-1;
}

struct Options {
    unsigned east=250;   // Number starting in the west and moving east.
    unsigned batch=16;
    unsigned delay=0;    // Release the westbound column this many ticks later.
    unsigned first=0;    // Tie-break only.
    bool split=false;    // Two approach roads per bank.
    bool fair=false;     // Pass the oldest stop forward through each waiting line.
    bool adaptive=false; // Leave room for a second move when restarting upstream.
};

// Only count a restart after a completed move, a real stop, and
// another departure. Initial queuing and parking do not count.
struct Pace {
    unsigned restarts=0,oneCell=0,brief=0,spacing=0;
    bool operator==(const Pace&) const = default;
};

struct Stop {
    Pace pace{};
    unsigned run=0;  // Edges since the latest start.
    unsigned yieldedAt=0; // Latest tick spent waiting for a second space.
    unsigned longest=0,end=0,total=0;
    Cell cell{};
    unsigned start() const { return longest?end-longest+1:0; }
};

struct Direction {
    Pace pace{};
    unsigned total=0,admitted=0,passed=0,arrived=0;
    unsigned firstPass=0,lastPass=0,finish=0,maxGap=0;
    unsigned waiting=0,longest=0,gateWait=0,gatePeak=0;
    unsigned long long waitTicks=0;
};
struct Inlet {
    unsigned entered=0;  // Count at the start of the crossing edge.
    unsigned openedAt=0,resumed=0;
    unsigned reopened=0,restarted=0,peakRestart=0;
    bool pending=false,clearing=false;
};
struct Report {
    std::array<Inlet,4> roads{};
    unsigned blocks=0;
    std::array<Direction,2> side{};
    unsigned ticks=0,inside=0,peakInside=0,turns=0,batchUsed=0,held=0;
    int owner=-1;
    bool draining=false;
};

using Roster=std::bitset<count>;
inline constexpr int rallyRadius=12;
enum class RallyStatus { accepted,empty,invalid,wrongSide,committed,noRoom };
struct RallyResult {
    RallyStatus status;
    Roster accepted{};
};
struct RallyPreview {
    RallyStatus status;
    Roster eligible{}; // The entire group must fit before any order takes effect.
    std::vector<Cell> slots{};
    unsigned capacity=0;
};
struct RallyPlan {
    Cell target;
    Roster members; // Includes cars already admitted under this order.
    std::vector<Cell> reserved; // Unallocated bays, deepest at the back.
};

// One shared, reversible single-lane corridor between two staging areas.
// Approaches and receiving yards occupy separate halves of each bank.
class Crossing {
public:
    explicit Crossing(const Grid& grid,Options setup={});
    void tick(bool open=true);
    void batch(unsigned size);
    void block(unsigned mask);
    RallyPreview preview(const Roster& selected,Cell target) const;
    RallyResult rally(const Roster& selected,Cell target);
    std::span<const RallyPlan> rallies() const { return rallies_; }
    const Options& options() const { return options_; }
    const Report& stats() const { return state_; }
    bool complete() const { return state_.side[0].arrived+state_.side[1].arrived==count; }
    unsigned side(unsigned i) const { return i<options_.east?0u:1u; }
    std::span<const flow::Member> members() const { return units_; }
    const Stop& stop(unsigned i) const { return stops_.at(i); }
private:
    const Grid* grid_;
    Options options_;
    Report state_;
    std::vector<flow::Member> units_;
    std::array<Stop,count> stops_{};
    std::array<std::vector<int>,2> bays_;
    std::vector<RallyPlan> rallies_;
    // The four shortest-path trees cover disjoint quadrants.
    std::vector<int> parent_,depth_,origins_,chain_,rank_;
    std::vector<unsigned> ready_;
    std::vector<int> claim_;
    std::vector<unsigned> queueSize_,oldestWait_;
    int id(Cell c) const { return c.y*grid_->width()+c.x; }
    Cell cell(int k) const { return {k%grid_->width(),k/grid_->width()}; }
    std::vector<int> basin(Cell root,Cell center,unsigned n,bool inbound);
    bool clear(unsigned who,Cell dest) const;
    void rebuildBank(unsigned d);
    void reserveMerges();
    void admit(unsigned who);
    bool waitForSpace(unsigned i,Cell next) const;
    void move(unsigned who);
};
} // namespace wi::p3
