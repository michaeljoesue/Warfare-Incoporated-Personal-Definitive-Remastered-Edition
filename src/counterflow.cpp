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
    origins_.resize(n); chain_.resize(count); rank_.resize(count);
    units_.resize(count); ready_.reserve(count);
    for (unsigned d:{0u,1u}) {
        const auto total=d?count-setup.east:setup.east;
        state_.side[d].total=total;
        const auto starts=basin(entry(d),{64-sign[d]*30,row-sign[d]*19},total,true);
        bays_[d]=basin(exitCell(d),{64+sign[d]*34,row-sign[d]*20},total,false);
        for (unsigned i=0;i<total;++i) {
            auto& u=units_[i+(d?setup.east:0)];
            const auto p=cell(starts[i]);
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

bool Crossing::clear(unsigned who,Cell dest) const {
    const Cell p=units_[who].motion.to;
    if (!traffic::legal(*grid_,p,dest,false)) return false;
    if (options_.policy && !units_[who].assigned && claim_[id(dest)]>=0 &&
        claim_[id(dest)]!=int(who)) return false;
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
    u.bay=bays_[d].at(stream.admitted++);
    u.goal=cell(u.bay);
    for (int k=u.bay;k!=id(exitCell(d));k=parent_[k]) u.exit.push_back(k);
    ++state_.inside;
    ++state_.batchUsed;
    state_.peakInside=std::max(state_.peakInside,state_.inside);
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
        if (p.x!=corner.x && p.y!=corner.y && clear(i,corner)) q=corner;
    }
    if (options_.pilot && !entering && !u.assigned) {
        const auto root=entry(d);
        const auto less=[](int a){return (a>0)-(a<0);};
        const int x=root.x-p.x,y=root.y-p.y;
        const int dist=depth_[id(p)];
        const auto closer=[&](Cell m) {
            const int depth=depth_[id(m)];
            return depth>=0 && depth<dist && clear(i,m);
        };
        const Cell horiz{p.x+less(x),p.y},vert{p.x,p.y+less(y)};
        const bool across=std::abs(x)<std::abs(y);
        if (closer(across?horiz:vert)) q=across?horiz:vert;
        else if (closer(across?vert:horiz)) q=across?vert:horiz;
    }
    if (!clear(i,q)) return;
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
        if (u.arrived || m.from!=m.to || (d && s.ticks<=options_.delay)) continue;
        if (!u.assigned && m.to==entry(d)) request[d]=true;
        // Leaders propose first. Followers may advance on a free straight
        // line in the same tick. Oldest waiter wins an equal-depth merge.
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
    if (options_.policy) {
        claim_.assign(depth_.size(),-1);
        loads_.assign(depth_.size(),0);
        for (auto it=ready_.rbegin();it!=ready_.rend();++it) {
            const auto& u=units_[*it];
            if (u.assigned) continue;
            const int k=id(u.motion.to);
            if (depth_[k]>0) loads_[parent_[k]]+=++loads_[k];
        }
        const auto priority=[&](unsigned i) {
            const auto& u=units_[i];
            const unsigned n=loads_[id(u.motion.to)];
            return options_.policy==1?u.wait*n:u.wait+(options_.policy-2)*n;
        };
        for (unsigned i:ready_) {
            const auto& u=units_[i];
            const int k=id(u.motion.to);
            if (u.assigned || depth_[k]<=0 || u.wait<options_.grace) continue;
            auto& pick=claim_[parent_[k]];
            if (pick<0 || priority(i)>priority(unsigned(pick))) pick=int(i);
        }
    }
    for (unsigned i:ready_) move(i);

    for (auto& v:s.side) v.waiting=0;
    bool stopped[2]{};
    for (unsigned i=0;i<count;++i) {
        auto& u=units_[i];
        const auto& m=u.motion;
        const auto d=side(i);
        auto& v=s.side[d];
        if (u.arrived || (d && s.ticks<=options_.delay)) continue;
        if (m.from==m.to) {
            ++v.waitTicks; ++v.waiting;
            v.longest=std::max(v.longest,++u.wait);
            if (m.to==entry(d)) stopped[d]=true;
            continue;
        }
        u.wait=0;
        if (m.part!=m.duration) continue;
        if (u.assigned && !u.passed && m.to==exitCell(d)) {
            u.passed=true;
            --s.inside;
            if (!v.passed++) v.firstPass=s.ticks;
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
