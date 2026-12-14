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

void Passage::chooseOctile(bool admit,unsigned budget) {
    // A diagonal can still be underway when a parallel straight edge has
    // finished. Advance each commitment separately, never on a shared phase.
    bool advancing=false;
    for (auto& u:team_) {
        advanceOrPark(u.motion);
        advancing|=u.motion.from!=u.motion.to;
    }
    if (planning() && stage_!=Stage::redistribute) {
        if (!advancing) ++stats_.held;
        return;
    }
    if (split()) {
        dispatchTeams(budget);
        advancing|=std::any_of(team_.begin(),team_.end(),[](const Member& u){
            return u.assigned && u.motion.from!=u.motion.to;
        });
    }
    std::fill(occupant_.begin(),occupant_.end(),-1);
    std::fill(origins_.begin(),origins_.end(),-1);
    std::fill(winner_.begin(),winner_.end(),-1);
    std::fill(clearance_.begin(),clearance_.end(),0);
    open_.clear();

    for (int i=0;i<int(team_.size());++i) {
        auto& u=team_[i];
        const auto& m=u.motion;
        const int from=id(m.from),here=id(m.to);
        link_[i]=origins_[from];
        origins_[from]=i;
        occupant_[here]=i;
        if (u.arrived || from!=here) continue;
        if (split() && (here==entry_ || u.assigned)) continue;
        if (redirected() && here==entry_) u.assigned=true;
        if (u.assigned && planning()) continue;
        if (here==entry_ && !u.assigned) assign(u);
        const int next=!u.assigned?parent_[here]:redirected()?outbound(here):u.exit.back();
        if (next<0) continue;
        if (!admit && next==entry_) { ++stats_.blocked; continue; }
        // After six seconds let an aging diagonal claim compete for
        // clearance on both shoulders. Lower priority traffic may leave
        // those cells, but may not keep refilling them ahead of the turn.
        constexpr unsigned yieldAfter=75;
        const auto q=cell(next);
        if (!u.assigned && u.wait>=yieldAfter && q.x!=m.to.x && q.y!=m.to.y) {
            const auto weight=priority(i,next);
            for (int side:{id({q.x,m.to.y}),id({m.to.x,q.y})})
                clearance_[side]=std::max(clearance_[side],weight);
        }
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
    const auto release=[&](bool yield) {
        for (std::size_t n=0;n<open_.size();++n) {
            const int dest=open_[n];
            for (int i=winner_[dest];i>=0;i=alternative_[i]) {
                if (yield && !team_[i].assigned && clearance_[dest]>priority(i,dest)) continue;
                const auto p=team_[i].motion.to,q=cell(dest);
                const int duration=p.x!=q.x && p.y!=q.y?4:3;
                if (!clear(i,{p,q,1,duration})) {
                    // Keep the axial winner's slot until its leader clears
                    // the bend, or through-traffic could starve it forever.
                    if (yield && duration==3) break;
                    continue;
                }
                if (redirected() && team_[i].assigned) {
                    const int skip=shortcut(i,dest);
                    consume(id(p),dest);
                    if (skip>=0) {
                        consume(dest,skip);
                        occupant_[skip]=i;
                        depart(i,skip,4);
                    } else depart(i,dest,duration);
                } else depart(i,dest,duration);
                advancing=true;
                if (winner_[id(p)]>=0) open_.push_back(id(p));
                break;
            }
        }
    };
    release(true);
    // A courtesy hold must never be the sole cause of a global standstill.
    // A retry sees the same claims and still checks all swept distances.
    if (!advancing && admit) release(false);
    if (planning() && !advancing) ++stats_.held;
}
} // namespace wi::flow
