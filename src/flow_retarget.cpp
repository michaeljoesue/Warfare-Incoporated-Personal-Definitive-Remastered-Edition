#include "wi/flow.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace wi::flow {
namespace {
constexpr std::array<Cell,4> directions{{{1,0},{-1,0},{0,-1},{0,1}}};
}

// P2 has a single eastbound crossing. Index its connected exit sector
// once at trial setup so a rejected click cannot cancel a live search.
void Passage::indexEast() {
    east_={};
    if (routes_!=Routes::octile) return;
    const auto gate=entry();
    const Cell first{gate.x+1,gate.y};
    if (!grid_.passable(first)) return;
    east_.reachable.resize(parent_.size());
    std::vector<int> cells{id(first)};
    east_.reachable[cells.front()]=1;
    for (std::size_t i=0;i<cells.size();++i) {
        const auto p=cell(cells[i]);
        for (auto d:directions) {
            const Cell q{p.x+d.x,p.y+d.y};
            if (q.x<=gate.x || !grid_.passable(q) || east_.reachable[id(q)]) continue;
            east_.reachable[id(q)]=1;
            cells.push_back(id(q));
        }
    }
    if (cells.size()<team_.size()) east_.reachable.clear();
}

bool Passage::canRetarget(Cell goal) const {
    return !east_.reachable.empty() && grid_.contains(goal) && east_.reachable[id(goal)];
}

bool Passage::retarget(Cell goal) {
    if (!canRetarget(goal) || (!grouped() && goal==rally())) return false;
    for (const auto& u:team_) {
        const int endpoint=id(u.motion.to);
        if (u.assigned && endpoint!=entry_ && !east_.reachable[endpoint]) return false;
    }
    if (pending_>=0 && id(goal)==rally_) {
        // Cancel a deferred split without disrupting the original queue.
        pending_=-1;
        ++serial_;
        for (auto& u:team_) u.goal=goal;
        return true;
    }
    pending_=-1;
    split_.reset();
    stats_.retained=stats_.diverted=0;
    stats_.retries=stats_.retryNodes=0;
    stats_.candidates=stats_.inherited=stats_.continued=0;
    ++serial_; ++builds_;
    east_.goal=id(goal);
    // Keep each already committed edge and the lifetime passage counters.
    // A previously parked vehicle can now be the first in a departing row.
    stats_.arrived=0;
    places_.clear();
    for (auto& u:team_) {
        u.goal=goal; u.bay=-1; u.launch=0; u.diverting=false;
        u.arrived=false;
        u.exit.clear();
    }
    // The incoming tree depends only on the original gate and approach.
    // Finish it once, even when orders arrive faster than the search.
    if (stage_!=Stage::tree) beginDistribution();
    return true;
}

void Passage::beginDistribution() {
    auto& e=east_;
    e.parent.assign(parent_.size(),-1);
    e.balance.assign(parent_.size(),0);
    e.parking.assign(parent_.size(),0);
    // Credit unfinished edges at their endpoints. Until this plan is
    // ready the gate cannot issue new exits, so inbound traffic forms
    // one future supply just east of the gate.
    for (const auto& u:team_) ++e.balance[u.assigned?id(u.motion.to):entry_];
    e.parent[entry_]=id({entry().x+1,entry().y});
    e.balance[e.parent[entry_]]+=e.balance[entry_];
    e.unseen=int(team_.size());
    queue_.clear(); head_=0;
    queue_.push_back(e.goal);
    e.parent[e.goal]=e.goal;
    stage_=Stage::redistribute;
}

// Build a four-neighbor tree rooted at the latest flag. Allocate the first
// N cells in BFS order. Every edge can carry traffic in only one direction.
void Passage::expandDistribution() {
    auto& e=east_;
    const int here=queue_[head_++];
    const auto p=cell(here);
    e.unseen-=e.balance[here];
    if (head_<=team_.size()) {
        e.parking[here]=1;
        --e.balance[here];
    }
    for (auto d:directions) {
        const Cell q{p.x+d.x,p.y+d.y};
        if (!grid_.contains(q)) continue;
        const int k=id(q);
        if (!e.reachable[k] || e.parent[k]!=-1) continue;
        e.parent[k]=here;
        queue_.push_back(k);
    }
    // Unvisited branches carry neither supply nor demand once all
    // endpoints and all parking cells have been settled.
    if (head_<team_.size() || e.unseen) {
        if (head_==queue_.size()) throw std::logic_error("Unreachable rally supply");
        return;
    }
    for (auto it=queue_.rbegin();it!=queue_.rend();++it)
        if (*it!=e.goal) e.balance[e.parent[*it]]+=e.balance[*it];
    if (e.balance[e.goal]!=0) throw std::logic_error("Unbalanced rally");
    stage_=Stage::ready;
}

int Passage::outbound(int here) const {
    // A subtree with surplus sends it to its parent. Deficits are filled
    // from the parent. Changing one edge never reverses another claim.
    const auto& e=east_;
    int best=-1,amount=0;
    if (e.balance[here]>0) { best=e.parent[here]; amount=e.balance[here]; }
    const auto p=cell(here);
    for (auto d:directions) {
        const Cell q{p.x+d.x,p.y+d.y};
        if (!grid_.contains(q)) continue;
        const int k=id(q);
        if (e.parent[k]==here && -e.balance[k]>amount) {
            best=k; amount=-e.balance[k];
        }
    }
    return best;
}

void Passage::consume(int from,int to) {
    auto& e=east_;
    if (e.parent[from]==to && e.balance[from]>0) --e.balance[from];
    else if (e.parent[to]==from && e.balance[to]<0) ++e.balance[to];
    else throw std::logic_error("Duplicate or reversed rally claim");
}

// Collapse an empty elbow into a diagonal only when no other vehicle
// has a claim on its endpoint. Otherwise the axial edges remain valid.
int Passage::shortcut(int who,int via) const {
    const auto p=team_[who].motion.to;
    if (id(p)==entry_ || occupant_[via]>=0) return -1;
    const int next=outbound(via);
    if (next<0 || occupant_[next]>=0 || winner_[next]>=0) return -1;
    const auto q=cell(next);
    if (p.x==q.x || p.y==q.y || !traffic::legal(grid_,p,q,false)) return -1;
    return clear(who,{p,q,1,4})?next:-1;
}
} // namespace wi::flow
