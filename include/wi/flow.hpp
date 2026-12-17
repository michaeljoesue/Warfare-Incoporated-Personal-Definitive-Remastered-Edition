#pragma once
#include "wi/traffic.hpp"
#include <vector>
#include <deque>
#include <tuple>
#include <optional>
#include <functional>
#include <queue>
#include <utility>

namespace wi::flow {
enum class Routes { axial, octile };
enum class Handoff { rebuild, carry };
enum class Parking { original, nearby };
enum class Repeat { legacy, adaptive, compact };
enum class Merge { oldest, pressure, pairs };

struct Member {
    traffic::Tick motion{};
    Cell heading{0,-1};
    std::vector<int> exit; // From destination back to the next cell.
    unsigned wait=0;
    bool assigned=false, passed=false, arrived=false;
    Cell goal{};
    int bay=-1;
    unsigned launch=0;
    bool diverting=false; // Follow the existing booking until a new suffix is safe.
    unsigned diversionOrder=0;
};

struct Stats {
    unsigned ticks=0,expanded=0,peak=0,nodes=0,planning=0,held=0;
    unsigned moving=0,waiting=0,longest=0,passed=0,arrived=0;
    unsigned blocked=0;
    unsigned candidates=0,inherited=0,continued=0;
    unsigned searches=0,resetCells=0;
    unsigned gateTrials=0,gateChanges=0; // Lifetime alternative and replacement counts.
    unsigned retries=0,retryNodes=0; // Failed rolling searches since the last order.
    unsigned retained=0,diverted=0; // Most recent command, not lifetime counts.
};

// A one-way group order through one entry. Members share a shortest-path
// tree and receive a distinct parking space as they reach the entry.
class Passage {
public:
    Passage(const Grid& grid,std::span<const Cell> starts,Merge merge=Merge::pairs,
            Handoff handoff=Handoff::carry,Parking parking=Parking::nearby,
            Repeat repeat=Repeat::compact);
    void order(Cell entry,Cell rally,Routes routes=Routes::axial);
    // Keep the gate and incoming queue. Replace the destination on its
    // eastern side, even while distributing or after the last arrival.
    bool retarget(Cell goal);
    bool retarget(std::span<const unsigned> ids,Cell goal);
    bool split() const { return split_.has_value(); }
    bool grouped() const { return split() || pending_>=0; }
    bool routing() const;
    unsigned yielding() const;
    Cell rally() const { return cell(pending_>=0?pending_:redirected()?east_.goal:rally_); }
    bool redirected() const { return east_.goal>=0; }
    bool canRetarget(Cell goal) const;
    Routes routes() const { return routes_; }
    Parking parking() const { return parking_; }
    Repeat repeat() const { return repeat_; }
    void tick(unsigned budget,bool admit=true);
    const Stats& stats() const { return stats_; }
    const Grid& grid() const { return grid_; }
    std::span<const Member> members() const { return team_; }
    bool complete() const { return stats_.arrived==team_.size(); }
    bool planning() const { return stage_!=Stage::ready; }
    unsigned serial() const { return serial_; }
    // Local edits advance serial() without constructing a new route tree.
    unsigned builds() const { return builds_; }
    Cell entry() const { return cell(entry_); }
private:
    enum class Stage { tree,parking,redistribute,ready };
    struct Distribution {
        int goal=-1,unseen=0;
        std::vector<unsigned char> reachable,parking;
        std::vector<int> parent,balance;
    } east_;
    void indexEast();
    void beginDistribution();
    void expandDistribution();
    int outbound(int here) const;
    int shortcut(int who,int via) const;
    void consume(int from,int to);
    int id(Cell p) const { return p.y*grid_.width()+p.x; }
    Cell cell(int i) const { return {i%grid_.width(),i/grid_.width()}; }
    void expand(unsigned budget);
    void assign(Member&);
    void choose(bool admit);
    void chooseOctile(bool admit,unsigned budget);
    // The roster index is the persistent vehicle ID. Control groups
    // belong to the client and never become part of a path search.
    struct Split {
        struct Slot { unsigned time; traffic::Tick motion; int owner; };
        using Item=std::tuple<long long,int,int>;
        std::priority_queue<Item,std::vector<Item>,std::greater<Item>> frontier;
        std::vector<int> solid,parent,roads,work,bays;
        // Road tree settlement order, then the cost entries touched by A*.
        std::vector<int> order;
        std::vector<int> preferred;
        std::vector<bool> yielding; // Bystanders displaced while opening an aisle.
        // A stationary, booked unit may owe other routes its departure.
        // Defer the diversion search until that first edge is underway.
        std::vector<bool> onDeparture;
        std::vector<unsigned> retryAfter; // First tick with a new junction to try.
        std::deque<int> restarts;
        std::vector<long long> cost;
        std::vector<int> fallback;
        std::vector<unsigned> release,last,travel;
        std::vector<std::vector<Slot>> calendar;
        std::size_t head=0;
        int destination=-1,origin=-1;
        unsigned yields=0,searchTick=0,searchNodes=0;
        bool indexed=false,live=false,drained=false,reusing=false;
        bool denseHandoff=false,localParking=false;
        bool batchRebuild=false,turnColumn=false,compact=false;
    };
    std::optional<Split> split_;
    bool amendSplit(std::span<const unsigned char> selected,Cell goal,bool keepQueue);
    void startSplit(int goal,bool transfer);
    void beginSplit();
    void buildRoads(unsigned budget);
    void dispatchTeams(unsigned budget);
    bool carryRoute(int who);
    void startRoute(int who);
    void beginSearch(int from);
    bool canSplice(int who,Cell a,Cell b,unsigned start,int duration) const;
    void bookRoute(int who);
    void retryDiversion(int who);
    bool reserve(int who,std::vector<int>& route,bool previous=false);
    bool parked(const Member& unit) const;
    bool clear(int who,const traffic::Tick& move) const;
    unsigned long long priority(int unit,int next) const;
    void depart(int unit,int dest,int duration);
    void beginParking();
    using Node=std::pair<int,int>; // remaining ticks, row-major cell index
    std::priority_queue<Node,std::vector<Node>,std::greater<Node>> frontier_;
    std::vector<int> origins_,link_,alternative_;
    std::vector<unsigned long long> clearance_;
    bool preferFeeder(Cell q,Cell proposed,Cell current) const;
    Routes routes_=Routes::axial;
    Grid grid_;
    Merge merge_;
    Handoff handoff_;
    Parking parking_;
    Repeat repeat_;
    std::vector<unsigned> load_;
    struct Admission { int from=-1; unsigned count=0; };
    std::vector<Admission> previous_;
    std::vector<Member> team_;
    std::vector<int> parent_,depth_,queue_,places_,occupant_,winner_,moves_,open_;
    std::vector<unsigned char> seen_;
    int entry_=-1,rally_=-1,pending_=-1;
    std::size_t head_=0,taken_=0;
    unsigned phase_=0,serial_=0,builds_=0;
    Stage stage_=Stage::ready;
    Stats stats_;
};
} // namespace wi::flow
