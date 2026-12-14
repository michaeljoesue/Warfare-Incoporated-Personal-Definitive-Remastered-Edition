#include "wi/flow.hpp"
#include <algorithm>

namespace wi::flow {
namespace {
void advanceOrPark(traffic::Tick& m) {
    if (m.part<m.duration) ++m.part;
    else m={m.to,m.to,1,1};
}

// Check the whole commitment, even if the other vehicle stops at the
// end of its edge. A following vehicle must always be able to stop too.
bool compatible(traffic::Tick a,traffic::Tick b) {
    while (true) {
        if (!traffic::separated(a,b)) return false;
        if (a.part==a.duration && b.part==b.duration) return true;
        advanceOrPark(a);
        advanceOrPark(b);
    }
}
} // namespace

bool Passage::clear(int who,const traffic::Tick& move) const {
    const Cell p=move.from,q=move.to;
    for (int y=std::max(0,p.y-2);y<=std::min(grid_.height()-1,p.y+2);++y)
        for (int x=std::max(0,p.x-2);x<=std::min(grid_.width()-1,p.x+2);++x)
            for (int j=origins_[id({x,y})];j>=0;j=link_[j]) {
                if (j==who) continue;
                const auto& other=team_[j].motion;
                // Disjoint axis-aligned boxes imply at least a cell of clearance.
                if (std::max(p.x,q.x)<std::min(x,other.to.x) ||
                    std::min(p.x,q.x)>std::max(x,other.to.x) ||
                    std::max(p.y,q.y)<std::min(y,other.to.y) ||
                    std::min(p.y,q.y)>std::max(y,other.to.y)) continue;
                if (!compatible(move,other)) return false;
            }
    return true;
}

void Passage::chooseOctile(bool admit) {
    // A diagonal can still be underway when a parallel straight edge has
    // finished. Advance each commitment separately, never on a shared phase.
    bool advancing=false;
    for (auto& u:team_) {
        advanceOrPark(u.motion);
        advancing|=u.motion.from!=u.motion.to;
    }
    if (planning()) {
        if (!advancing) ++stats_.held;
        return;
    }
    std::fill(occupant_.begin(),occupant_.end(),-1);
    std::fill(origins_.begin(),origins_.end(),-1);
    std::fill(winner_.begin(),winner_.end(),-1);
    open_.clear();

    for (int i=0;i<int(team_.size());++i) {
        auto& u=team_[i];
        const auto& m=u.motion;
        const int from=id(m.from),here=id(m.to);
        link_[i]=origins_[from];
        origins_[from]=i;
        occupant_[here]=i;
        if (u.arrived || from!=here) continue;
        if (here==entry_ && !u.assigned) assign(u);
        const int next=u.assigned?u.exit.back():parent_[here];
        if (!admit && next==entry_) { ++stats_.blocked; continue; }
        // A diagonal can be blocked by a side neighbor. Retain lower
        // priority claims so a legal straight approach can still proceed.
        int* position=&winner_[next];
        while (*position>=0 && priority(i,next)<=priority(*position,next))
            position=&alternative_[*position];
        alternative_[i]=*position;
        *position=i;
    }

    for (int k=0;k<int(winner_.size());++k)
        if (winner_[k]>=0 && occupant_[k]<0) open_.push_back(k);
    for (std::size_t n=0;n<open_.size();++n) {
        const int dest=open_[n];
        for (int i=winner_[dest];i>=0;i=alternative_[i]) {
            const auto p=team_[i].motion.to,q=cell(dest);
            const int duration=p.x!=q.x && p.y!=q.y?4:3;
            if (!clear(i,{p,q,1,duration})) continue;
            depart(i,dest,duration);
            if (winner_[id(p)]>=0) open_.push_back(id(p));
            break;
        }
    }
}
} // namespace wi::flow
