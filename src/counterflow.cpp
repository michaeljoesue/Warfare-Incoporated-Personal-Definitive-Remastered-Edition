#include "wi/counterflow.hpp"
#include "wi/edge_motion.hpp"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <tuple>

namespace wi::p3 {
Crossing::Crossing(const Grid& grid,Options setup):grid_(&grid),options_(setup) {
    if (grid.width()!=128 || grid.height()!=128 || setup.east>count || setup.first>1)
        throw std::invalid_argument("P3 map or roster");
    batch(setup.batch);
    for (int x=mouth[0];x<=mouth[1];++x)
        if (!grid.passable({x,row})) throw std::invalid_argument("P3 corridor blocked");
    const int n=grid.width()*grid.height();
    parent_.assign(n,-1); depth_.assign(n,-1);
    claim_.resize(n); queueSize_.resize(n);
    if (options_.fair) oldestWait_.resize(n);
    origins_.resize(n); chain_.resize(count); rank_.resize(count);
    units_.resize(count); ready_.reserve(count);
    for (unsigned d:{0u,1u}) {
        const auto total=d?count-setup.east:setup.east;
        state_.side[d].total=total;
        const auto starts=basin(entry(d),{64-sign[d]*30,row-sign[d]*19},total,true);
        bays_[d]=basin(exitCell(d),{64+sign[d]*34,row-sign[d]*20},total,false);
        if (setup.split) rebuildBank(d);
        for (unsigned i=0;i<total;++i) {
            auto& u=units_[i+(d?setup.east:0)];
            const auto p=cell(starts[i]);
            if (setup.split && depth_[starts[i]]<=reach)
                throw std::invalid_argument("P3 start behind barrier");
            u.motion={p,p,1,1};
            u.heading={sign[d],0};
        }
    }
}

void Crossing::batch(unsigned size) {
    if (!size || size>count) throw std::invalid_argument("P3 batch size");
    options_.batch=size;
}

std::vector<int> Crossing::basin(Cell root,Cell center,unsigned n,bool inbound) {
    if (!grid_->passable(root)) throw std::invalid_argument("P3 mouth blocked");
    const bool left=root.x==mouth[0],upper=root.y<row;
    std::vector<int> queue{id(root)},slots;
    parent_[id(root)]=id(root);
    depth_[id(root)]=0;
    for (std::size_t head=0;head<queue.size();++head) {
        const int k=queue[head];
        const Cell p=cell(k);
        if (depth_[k]>=12 && (!inbound || (!(p.x%2) && !(p.y%2)))) slots.push_back(k);
        for (Cell delta:{Cell{-1,0},Cell{1,0},Cell{0,-1},Cell{0,1}}) {
            const Cell q{p.x+delta.x,p.y+delta.y};
            if ((left?q.x>root.x:q.x<root.x) || (upper?q.y>=row:q.y<=row)) continue;
            if (!grid_->passable(q) || depth_[id(q)]>=0) continue;
            parent_[id(q)]=k;
            depth_[id(q)]=depth_[k]+1;
            queue.push_back(id(q));
        }
    }
    if (slots.size()<n) throw std::invalid_argument("Insufficient reachable staging space");
    const auto score=[&](int k) {
        const auto p=cell(k);
        const int x=p.x-center.x,y=p.y-center.y;
        return std::pair{x*x+y*y,k};
    };
    std::sort(slots.begin(),slots.end(),[&](int a,int b){return score(a)<score(b);});
    slots.resize(n);
    // When filling a tree from its root, no parked car may block a
    // descendant. Allocate farthest first, in actual admission order.
    if (!inbound) std::stable_sort(slots.begin(),slots.end(),[&](int a,int b){
        return depth_[a]>depth_[b];
    });
    return slots;
}

void Crossing::block(unsigned mask) {
    if (!options_.split || mask>=16) throw std::invalid_argument("Invalid P3 road mask");
    const unsigned changed=state_.blocks^mask;
    state_.blocks=mask;
    for (unsigned n=0;n<4;++n) {
        const unsigned bit=1u<<n;
        if (!(changed&bit)) continue;
        auto& lane=state_.roads[n];
        lane.pending=!(mask&bit);
        if (lane.pending) ++lane.reopened;
        lane.openedAt=state_.ticks;
        lane.resumed=0;
        lane.clearing=false;
        if (mask&bit) for (const auto& u:units_) {
            const auto& m=u.motion;
            if (m.to==inlet(n) && m.part<m.duration) lane.clearing=true;
        }
    }
    for (unsigned d:{0u,1u})
        if (changed&(3u<<(2*d))) rebuildBank(d);
}

// Rebuild only the changed inbound quadrant. The other side, receiving
// trees, parking allocations and committed movements remain intact.
void Crossing::rebuildBank(unsigned d) {
    const Cell root=entry(d);
    const auto local=[&](Cell p) {
        return Cell{sign[d]*(root.x-p.x),sign[d]*(root.y-p.y)};
    };
    for (int y=root.y;y>=0 && y<grid_->height();y-=sign[d])
        for (int x=root.x;x>=0 && x<grid_->width();x-=sign[d])
            depth_[id({x,y})]=-1;
    std::vector<int> queue{id(root)};
    parent_[id(root)]=id(root);
    depth_[id(root)]=0;
    for (std::size_t head=0;head<queue.size();++head) {
        const int k=queue[head];
        const Cell p=cell(k);
        // A closed inlet can drain inwards but cannot accept new edges.
        const int port=inletNumber(p,d);
        if (port>=0 && (state_.blocks&(1u<<port))) continue;
        for (Cell delta:{Cell{-1,0},Cell{1,0},Cell{0,-1},Cell{0,1}}) {
            const Cell q{p.x+delta.x,p.y+delta.y};
            const auto [x,y]=local(q);
            if (x<0 || y<0 || (x>0 && y>0 && x<=reach && y<=reach) || !grid_->passable(q)) continue;
            const int j=id(q);
            if (depth_[j]<0) {
                parent_[j]=k;
                depth_[j]=depth_[k]+1;
                queue.push_back(j);
            } else if (depth_[j]==depth_[k]+1) {
                // Alternate the preferred axis between adjacent approach
                // rows. This splits equal paths without random tie breaks.
                const bool across=(y%2)!=0;
                if ((across && delta.x) || (!across && delta.y)) parent_[j]=k;
            }
        }
    }
}

// Visit the outer cars first. A waiting car can pass a value to the
// next merge only through a continuous line of cars ready on this tick.
// A moving car, an empty cell or a closed road breaks the chain.
void Crossing::reserveMerges() {
    std::fill(claim_.begin(),claim_.end(),-1);
    std::fill(queueSize_.begin(),queueSize_.end(),0);
    std::fill(oldestWait_.begin(),oldestWait_.end(),0);
    for (auto it=ready_.rbegin();it!=ready_.rend();++it) {
        const auto& u=units_[*it];
        if (u.assigned) continue;
        const int k=id(u.motion.to);
        if (depth_[k]<=0) continue;
        const int next=parent_[k];
        queueSize_[next]+=++queueSize_[k];
        if (options_.fair) {
            oldestWait_[k]=std::max(oldestWait_[k],u.wait);
            oldestWait_[next]=std::max(oldestWait_[next],oldestWait_[k]);
        }
    }

    // At the final merge keep both feeder roads supplied under light
    // pressure. A branch waiting eight game seconds gets precedence
    // there too. Elsewhere the oldest waiting branch wins immediately.
    // Equal scores keep ready_ order (leader wait, then stable unit ID).
    constexpr unsigned inletWait=100; // 100 ticks at 80 ms each.
    const auto priority=[&](unsigned i)->std::pair<bool,unsigned long long> {
        const auto& u=units_[i];
        const int k=id(u.motion.to);
        if (options_.fair && (depth_[k]>1 || oldestWait_[k]>=inletWait))
            return {true,oldestWait_[k]};
        return {false,static_cast<unsigned long long>(u.wait)*queueSize_[k]};
    };
    for (unsigned i:ready_) {
        const auto& u=units_[i];
        if (u.assigned) continue;
        const int k=id(u.motion.to);
        if (depth_[k]<=0) continue;
        auto& winner=claim_[parent_[k]];
        if (winner<0 || priority(i)>priority(unsigned(winner))) winner=int(i);
    }
}

bool Crossing::clear(unsigned who,Cell dest) const {
    const Cell p=units_[who].motion.to;
    if (!traffic::legal(*grid_,p,dest,false)) return false;
    const int owner=claim_[id(dest)];
    if (!units_[who].assigned && owner>=0 && owner!=int(who)) return false;
    const traffic::Tick m{p,dest,1,p.x!=dest.x && p.y!=dest.y?4:3};
    // Origins stay fixed throughout this planning pass. The swept boxes
    // of two one-cell moves can intersect only within two cells.
    for (int y=std::max(0,p.y-2);y<=std::min(grid_->height()-1,p.y+2);++y)
        for (int x=std::max(0,p.x-2);x<=std::min(grid_->width()-1,p.x+2);++x)
            for (int j=origins_[id({x,y})];j>=0;j=chain_[j]) {
                if (unsigned(j)==who) continue;
                const auto& other=units_[j].motion;
                if (std::max(p.x,dest.x)<std::min(x,other.to.x) ||
                    std::min(p.x,dest.x)>std::max(x,other.to.x) ||
                    std::max(p.y,dest.y)<std::min(y,other.to.y) ||
                    std::min(p.y,dest.y)>std::max(y,other.to.y)) continue;
                if (!flow::compatible(m,other)) return false;
            }
    return true;
}

void Crossing::admit(unsigned i) {
    auto& u=units_[i];
    const auto d=side(i);
    auto& stream=state_.side[d];
    u.assigned=true;
    // Consume the original ordinal even on a diversion. Every other
    // vehicle still receives its usual bay in the admission sequence.
    u.bay=bays_[d].at(stream.admitted++);
    for (auto& plan:rallies_) if (plan.members[i]) {
        u.bay=id(plan.reserved.back());
        plan.reserved.pop_back();
        break;
    }
    u.goal=cell(u.bay);
    for (int k=u.bay;k!=id(exitCell(d));k=parent_[k]) u.exit.push_back(k);
    ++state_.inside;
    ++state_.batchUsed;
    state_.peakInside=std::max(state_.peakInside,state_.inside);
}

// A legal first step can still put a stopped car immediately behind
// another one. Check the second cell on the current approach tree.
// Keep feeding the island. Never pause a committed move or a departure
// from the central lane.
bool Crossing::waitForSpace(unsigned i,Cell next) const {
    const auto& car=units_[i];
    const int k=id(next),from=id(car.motion.to);
    if (!options_.adaptive || !options_.fair || !car.wait || depth_[k]<reach+1) return false;
    const auto& team=state_.side[side(i)];
    // Only the outer part of the larger column can hold a whole
    // branch. Nearer the merge, only a lone car can yield briefly.
    constexpr int outerDepth=22;
    constexpr unsigned branchLimit=240,soloLimit=24; // 19.20 s and 1.92 s
    if (team.total>count/2 && depth_[k]>=outerDepth) {
        if (oldestWait_[from]>=branchLimit) return false;
    } else if (car.wait>=soloLimit || queueSize_[from]!=1) return false;

    // The leader may already have committed to the second cell during
    // this tick, even though its origin is still the first cell.
    const int ahead=parent_[k];
    for (int j=origins_[k];j>=0;j=chain_[j])
        if (id(units_[j].motion.to)==ahead) return true;
    for (int j=origins_[ahead];j>=0;j=chain_[j]) {
        const auto& m=units_[j].motion;
        if (m.from==m.to) return true;
    }
    return false;
}

void Crossing::move(unsigned i) {
    auto& u=units_[i];
    const auto p=u.motion.to;
    const auto d=side(i);
    const bool entering=!u.assigned && p==entry(d);
    Cell q{};
    if (u.passed) q=cell(u.exit.back());
    else if (u.assigned)
        q=p.x==mouth[1-d]?exitCell(d):Cell{p.x+sign[d],row};
    else if (entering) {
        if (state_.draining || state_.owner!=int(d)) return;
        q={p.x,row};
    } else {
        const int next=parent_[id(p)];
        q=cell(next);
        // A legal diagonal may bypass an empty bend on the way in.
        // Exiting cars keep FIFO order on the receiving tree.
        const Cell corner=cell(parent_[next]);
        // Stay axial near the island. No diagonal may cut a corner
        // or skip a barrier, even on the step that closes it.
        const auto outside=[&](Cell a) {
            const auto r=entry(d);
            return std::max(std::abs(r.x-a.x),std::abs(r.y-a.y))>reach+1;
        };
        if (p.x!=corner.x && p.y!=corner.y &&
            (!options_.split || (outside(p) && outside(corner))) && clear(i,corner)) q=corner;
        else if (!clear(i,q)) return;
        if (waitForSpace(i,q)) {
            stops_[i].yieldedAt=state_.ticks;
            return;
        }
    }
    if ((entering || u.assigned) && !clear(i,q)) return;
    if (options_.split && !u.assigned) {
        const int n=inletNumber(q,d);
        if (n>=0) {
            auto& road=state_.roads[n];
            ++road.entered;
            if (road.pending) {
                road.resumed=state_.ticks-road.openedAt;
                ++road.restarted;
                road.peakRestart=std::max(road.peakRestart,road.resumed);
                road.pending=false;
            }
        }
    }
    if (entering) admit(i);
    if (u.passed) u.exit.pop_back();
    u.heading={q.x-p.x,q.y-p.y};
    u.motion={p,q,1,p.x!=q.x && p.y!=q.y?4:3};
}

void Crossing::tick(bool open) {
    if (complete()) return;
    auto& s=state_;
    ++s.ticks;
    if (!open) ++s.held;
    std::fill(origins_.begin(),origins_.end(),-1);
    ready_.clear();
    bool request[2]{};
    for (unsigned i=0;i<count;++i) {
        auto& u=units_[i];
        flow::advanceOrPark(u.motion);
        const auto& m=u.motion;
        const int origin=id(m.from);
        chain_[i]=origins_[origin]; origins_[origin]=int(i);
        const auto d=side(i);
        if (options_.split && m.part==m.duration && m.from!=m.to) {
            const int n=inletNumber(m.to,d);
            if (n>=0) s.roads[n].clearing=false;
        }
        if (u.arrived || m.from!=m.to || (d && s.ticks<=options_.delay)) continue;
        if (!u.assigned && depth_[origin]<0) continue; // Both roads closed.
        if (!u.assigned && m.to==entry(d)) request[d]=true;
        // Leaders propose first. Followers may advance on a free straight
        // line in the same tick. reserveMerges resolves competing requests.
        rank_[i]=u.passed?-100-depth_[origin]:
                 u.assigned?-1-std::abs(m.to.x-mouth[d]):depth_[origin];
        ready_.push_back(i);
    }
    if (open && !s.inside && (request[0] || request[1])) {
        int next=s.owner;
        if (next<0) next=request[options_.first]?int(options_.first):1-int(options_.first);
        else if (!request[next] || (request[1-next] && s.batchUsed>=options_.batch)) next=1-next;
        if (next!=s.owner) {
            if (s.owner>=0) ++s.turns;
            s.owner=next;
            s.batchUsed=0;
        }
    }
    // Closing blocks only new entrants. A change of direction waits
    // for the tail to finish its edge off the shared row.
    s.draining=!open || (s.owner>=0 && request[1-s.owner] && s.batchUsed>=options_.batch);
    std::sort(ready_.begin(),ready_.end(),[&](unsigned a,unsigned b){
        if (rank_[a]!=rank_[b]) return rank_[a]<rank_[b];
        if (units_[a].wait!=units_[b].wait) return units_[a].wait>units_[b].wait;
        return a<b;
    });
    reserveMerges();
    for (unsigned i:ready_) move(i);

    for (auto& v:s.side) v.waiting=0;
    bool stopped[2]{};
    for (unsigned i=0;i<count;++i) {
        auto& u=units_[i];
        const auto& m=u.motion;
        const auto d=side(i);
        auto& v=s.side[d];
        if (u.arrived || (d && s.ticks<=options_.delay)) continue;
        auto& stop=stops_[i];
        auto& pace=stop.pace;
        if (m.from==m.to) {
            if (stop.yieldedAt==s.ticks) {
                ++pace.spacing;
                ++v.pace.spacing;
            }
            if (!u.wait && stop.run==1 && pace.restarts) {
                ++pace.oneCell;
                ++v.pace.oneCell;
            }
            ++v.waitTicks; ++v.waiting;
            v.longest=std::max(v.longest,++u.wait);
            ++stop.total;
            if (u.wait>stop.longest) {
                stop.longest=u.wait;
                stop.end=s.ticks;
                stop.cell=m.to;
            }
            if (m.to==entry(d)) stopped[d]=true;
            continue;
        }
        if (m.part==1) {
            if (u.wait && stop.run) {
                ++pace.restarts;
                ++v.pace.restarts;
                if (u.wait<=2) { ++pace.brief; ++v.pace.brief; }
                stop.run=0;
            }
            ++stop.run;
        }
        u.wait=0;
        if (m.part!=m.duration) continue;
        if (u.assigned && !u.passed && m.to==exitCell(d)) {
            u.passed=true;
            --s.inside;
            if (!v.passed++) v.firstPass=s.ticks;
            else v.maxGap=std::max(v.maxGap,s.ticks-v.lastPass);
            v.lastPass=s.ticks;
        }
        if (u.passed && m.to==u.goal) {
            u.arrived=true;
            if (++v.arrived==v.total) v.finish=s.ticks;
        }
    }
    for (unsigned d:{0u,1u}) {
        auto& v=s.side[d];
        v.gateWait=stopped[d]?v.gateWait+1:0;
        v.gatePeak=std::max(v.gatePeak,v.gateWait);
    }
}
} // namespace wi::p3
