#pragma once
#include "wi/flow.hpp"
#include <array>

namespace wi::p3 {
inline constexpr unsigned count=500;
inline constexpr int row=64;
inline constexpr std::array<int,2> mouth{59,69};
inline constexpr std::array<int,2> sign{1,-1};
inline constexpr Cell entry(unsigned side) { return {mouth[side],row-sign[side]}; }
inline constexpr Cell exitCell(unsigned side) { return {mouth[1-side],row-sign[side]}; }

struct Options {
    unsigned east=250;   // Number starting in the west and moving east.
    unsigned batch=16;
    unsigned delay=0;    // Release the westbound column this many ticks later.
    unsigned first=0;    // Tie-break only.
};

struct Direction {
    unsigned total=0,admitted=0,passed=0,arrived=0;
    unsigned firstPass=0,lastPass=0,finish=0;
    unsigned waiting=0,longest=0,gateWait=0,gatePeak=0;
    unsigned long long waitTicks=0;
};
struct Report {
    std::array<Direction,2> side{};
    unsigned ticks=0,inside=0,peakInside=0,turns=0,batchUsed=0,held=0;
    int owner=-1;
    bool draining=false;
};

// One shared, reversible single-lane corridor between two staging areas.
// Approaches and receiving yards occupy separate halves of each bank.
class Crossing {
public:
    explicit Crossing(const Grid& grid,Options setup={});
    void tick(bool open=true);
    void batch(unsigned size);
    const Options& options() const { return options_; }
    const Report& stats() const { return state_; }
    bool complete() const { return state_.side[0].arrived+state_.side[1].arrived==count; }
    unsigned side(unsigned i) const { return i<options_.east?0u:1u; }
    std::span<const flow::Member> members() const { return units_; }
private:
    const Grid* grid_;
    Options options_;
    Report state_;
    std::vector<flow::Member> units_;
    std::array<std::vector<int>,2> bays_;
    // The four shortest-path trees cover disjoint quadrants.
    std::vector<int> parent_,depth_,origins_,chain_,rank_;
    std::vector<unsigned> ready_;
    std::vector<int> claim_;
    std::vector<unsigned> queued_;
    int id(Cell c) const { return c.y*grid_->width()+c.x; }
    Cell cell(int k) const { return {k%grid_->width(),k/grid_->width()}; }
    std::vector<int> basin(Cell root,Cell center,unsigned n,bool inbound);
    bool clear(unsigned who,Cell dest) const;
    void reserveMerges();
    void admit(unsigned who);
    void move(unsigned who);
};
} // namespace wi::p3
