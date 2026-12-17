#include "wi/flow.hpp"
#include <algorithm>
#include <stdexcept>
#include <cstdlib>

namespace wi::flow {
Passage::Passage(const Grid& grid,std::span<const Cell> starts,Merge merge,Handoff handoff,Parking parking,Repeat repeat)
    :grid_(grid),merge_(merge),handoff_(handoff),parking_(parking),repeat_(repeat) {
    const int n=grid.width()*grid.height();
    if (starts.empty() || starts.size()>std::size_t(n))
        throw std::invalid_argument("Invalid formation size");
    parent_.resize(n); depth_.resize(n); seen_.resize(n);
    queue_.reserve(n); places_.reserve(starts.size());
    occupant_.assign(n,-1); winner_.resize(n);
    moves_.resize(starts.size()); open_.reserve(starts.size());
    team_.reserve(starts.size());
    for (Cell p:starts) {
        if (!grid.passable(p) || occupant_[id(p)]!=-1)
            throw std::invalid_argument("Invalid starting cell");
        occupant_[id(p)]=int(team_.size());
        team_.emplace_back().motion={p,p,1,1};
    }
}

void Passage::order(Cell via,Cell goal,Routes routes) {
    if (!grid_.passable(via) || !grid_.passable(goal) || via==goal)
        throw std::invalid_argument("Bad passage order");
    // Moving the gate itself requires a fresh trial after distribution.
    // retarget() keeps the approach tree and its outstanding claims.
    if (routes_==Routes::octile && routes==Routes::axial)
        throw std::logic_error("Reset the trial before returning to synchronized movement");
    if (taken_ || redirected() || grouped()) throw std::logic_error("Already distributing a column");
    ++serial_;
    if (merge_==Merge::pairs) previous_.assign(parent_.size(),{});
    stats_={};
    for (auto& u:team_) { u.wait=0; u.goal=goal; }
    entry_=id(via); rally_=id(goal);
    std::fill(parent_.begin(),parent_.end(),-1);
    ++builds_;
    parent_[entry_]=entry_; depth_[entry_]=0;
    routes_=routes;
    indexEast();
    queue_.clear();
    frontier_={};
    if (routes_==Routes::octile) {
        frontier_.emplace(0,entry_);
        origins_.resize(parent_.size());
        clearance_.resize(parent_.size());
        link_.resize(team_.size());
        alternative_.resize(team_.size());
    } else queue_.push_back(entry_);
    places_.clear(); head_=0;
    stage_=Stage::tree;
}

void Passage::beginParking() {
    if (parent_[rally_]<0) throw std::runtime_error("Rally unreachable");
    for (auto& u:team_) if (parent_[id(u.motion.to)]<0)
        throw std::runtime_error("Entry unreachable");
    // In reverse settlement order each subtree is complete before its
    // parent. A departure later removes one unit only at its origin.
    load_.assign(parent_.size(),0);
    for (const auto& u:team_) ++load_[id(u.motion.to)];
    for (auto it=queue_.rbegin();it!=queue_.rend();++it)
        if (*it!=entry_) load_[parent_[*it]]+=load_[*it];
    if (split()) { stage_=Stage::ready; return; }
    if (redirected()) { beginDistribution(); return; }
    std::fill(seen_.begin(),seen_.end(),0);
    seen_[entry_]=seen_[rally_]=1;
    queue_.clear(); queue_.push_back(rally_); head_=0;
    stage_=Stage::parking;
}

// On the approach side, group equally short diagonal roads into
// parallel feeders. Between them prefer an axial link to the next
// feeder. Keep the exit fan independent of this merge preference.
bool Passage::preferFeeder(Cell q,Cell proposed,Cell current) const {
    if (proposed.x!=q.x && proposed.y!=q.y) return false;
    if (current.x==q.x || current.y==q.y) return false;
    const auto e=cell(entry_),r=cell(rally_);
    const int x=q.x-e.x,y=q.y-e.y;
    if (x*(r.x-e.x)+y*(r.y-e.y)>=0) return false;
    constexpr int pitch=5;
    return (std::abs(x)-std::abs(y))%pitch!=0;
}

void Passage::expand(unsigned budget) {
    constexpr Cell dirs[]={{1,0},{-1,0},{0,-1},{0,1}};
    auto& s=stats_;
    while (planning() && s.nodes<budget) {
        if (stage_==Stage::redistribute) {
            expandDistribution();
            ++s.nodes;
            continue;
        }
        if (stage_==Stage::tree && routes_==Routes::octile) {
            // Reverse Dijkstra. An axial edge takes three ticks, a
            // diagonal takes four. Never relax across a blocked corner.
            const auto [cost,here]=frontier_.top();
            frontier_.pop();
            if (depth_[here]==cost) {
                ++s.nodes;
                queue_.push_back(here);
                const auto p=cell(here);
                for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
                    if (!dx && !dy) continue;
                    const Cell q{p.x+dx,p.y+dy};
                    if (!traffic::legal(grid_,p,q,false)) continue;
                    const int k=id(q),distance=cost+(dx && dy?4:3);
                    if (parent_[k]!=-1 && distance>=depth_[k]) {
                        if (distance==depth_[k] && preferFeeder(q,p,cell(parent_[k])))
                            parent_[k]=here;
                        continue;
                    }
                    parent_[k]=here;
                    depth_[k]=distance;
                    frontier_.emplace(distance,k);
                }
            }
            if (frontier_.empty()) beginParking();
            continue;
        }
        if (head_==queue_.size()) throw std::runtime_error("Insufficient parking area");
        const int here=queue_[head_++];
        const Cell p=cell(here);
        ++s.nodes;
        for (const auto d:dirs) {
            const Cell q{p.x+d.x,p.y+d.y};
            if (!grid_.passable(q)) continue;
            const int k=id(q);
            if (stage_==Stage::tree) {
                if (parent_[k]!=-1) continue;
                parent_[k]=here;
                depth_[k]=depth_[here]+1;
            } else {
                if (seen_[k]) continue;
                seen_[k]=1;
            }
            queue_.push_back(k);
        }
        if (stage_==Stage::tree && head_==queue_.size()) {
            beginParking();
        } else if (stage_==Stage::parking) {
            places_.push_back(here);
            if (places_.size()==team_.size()) {
                // A parked ancestor must never cut off a deeper leaf.
                std::sort(places_.begin(),places_.end(),[&](int a,int b) {
                    return depth_[a]!=depth_[b]?depth_[a]>depth_[b]:a<b;
                });
                stage_=Stage::ready;
            }
        }
    }
    s.expanded+=s.nodes;
    s.peak=std::max(s.peak,s.nodes);
}

void Passage::assign(Member& u) {
    for (int k=places_.at(taken_++);k!=entry_;k=parent_[k]) u.exit.push_back(k);
    u.assigned=true;
}

unsigned long long Passage::priority(int j,int next) const {
    const auto& a=team_[j];
    if (merge_==Merge::oldest) return a.wait;
    if (redirected() && a.assigned) {
        // Waiting at the front alone hides an entire backed-up road.
        // Weight by remaining flow, then give long waits first claim.
        constexpr unsigned overdue=250; // 20 seconds at 80 ms/tick
        if (a.wait>=overdue) return (1ULL<<60)+a.wait;
        const int here=id(a.motion.to);
        const int remaining=east_.parent[here]==next?east_.balance[here]:-east_.balance[next];
        return (a.wait+4ULL)*remaining;
    }
    // Give a busy feeder four movement intervals of base weight.
    // Each skipped slot increases its claim, even for a lone unit.
    // Let moving through-traffic keep the line for a short burst.
    // Two successive admissions from one feeder end its preference.
    // The next claim then competes on load and age as usual.
    if (merge_==Merge::pairs && !a.wait && previous_[next].count<2) {
        const Cell center=cell(next),ahead=cell(parent_[next]);
        if (a.motion.to.x+ahead.x==2*center.x && a.motion.to.y+ahead.y==2*center.y)
            return 1ULL<<60;
    }
    const auto remaining=load_[id(a.motion.to)];
    return (a.wait+1ULL+4*3)*std::max(1u,remaining);
}

void Passage::choose(bool admit) {
    std::fill(occupant_.begin(),occupant_.end(),-1);
    std::fill(winner_.begin(),winner_.end(),-1);
    std::fill(moves_.begin(),moves_.end(),-1);
    open_.clear();
    const int count=int(team_.size());
    for (int i=0;i<count;++i) {
        auto& u=team_[i];
        const Cell p=u.motion.to;
        u.motion={p,p,1,1};
        const int here=id(p);
        occupant_[here]=i;
        if (u.arrived) continue;
        if (here==entry_ && !u.assigned) assign(u);
        const int next=u.assigned?u.exit.back():parent_[here];
        if (!admit && next==entry_) { ++stats_.blocked; continue; }
        int& claim=winner_[next];
        // Iteration order supplies a stable ID tie break.
        if (claim<0 || priority(i,next)>priority(claim,next)) claim=i;
    }
    // Only empty targets seed a move. Follow winning claims backwards
    // through straight lines. At a bend leave the corner clear for a step.
    // Head-on swaps and cycles can never acquire an empty seed.
    for (int k=0;k<int(winner_.size());++k)
        if (winner_[k]>=0 && occupant_[k]<0) open_.push_back(k);
    for (std::size_t n=0;n<open_.size();++n) {
        const int dest=open_[n],who=winner_[dest];
        moves_[who]=dest;
        const Cell q=cell(dest),p=team_[who].motion.to;
        const int behind=winner_[id(p)];
        if (behind<0) continue;
        const Cell tail=team_[behind].motion.to;
        if (p.x-tail.x==q.x-p.x && p.y-tail.y==q.y-p.y) open_.push_back(id(p));
    }
    for (int i=0;i<count;++i) if (moves_[i]>=0) depart(i,moves_[i],3);
}

void Passage::depart(int i,int dest,int duration) {
    auto& u=team_[i];
    const Cell p=u.motion.to,q=cell(dest);
    u.motion={p,q,1,duration};
    u.heading={q.x-p.x,q.y-p.y};
    if (merge_==Merge::pairs) {
        auto& last=previous_[dest];
        if (last.from!=id(p)) last={id(p),0};
        ++last.count;
    }
    if (!u.assigned) --load_[id(p)];
    else if (!redirected()) u.exit.pop_back();
}

bool Passage::parked(const Member& u) const {
    if (split()) return !u.diverting && id(u.motion.to)==u.bay && u.exit.empty();
    if (!redirected()) return u.exit.empty();
    return east_.parking[id(u.motion.to)] && outbound(id(u.motion.to))<0;
}

void Passage::tick(unsigned budget,bool admit) {
    if (!serial_ || !budget) throw std::invalid_argument("Missing order or budget");
    // The original tree can keep running until an order actually
    // needs a different exit. Switch before that vehicle is assigned.
    if (pending_>=0) {
        for (const auto& u:team_) {
            if (id(u.motion.to)==entry_ && id(u.goal)!=rally_) {
                startSplit(pending_,true);
                break;
            }
        }
    }
    auto& s=stats_;
    ++s.ticks;
    s.nodes=s.moving=s.waiting=0;
    if (planning()) { ++s.planning; expand(budget); }
    if (routes_==Routes::octile) {
        chooseOctile(admit,budget);
    } else if (!phase_) {
        if (!planning()) choose(admit);
        else {
            ++s.held;
            for (auto& u:team_) u.motion={u.motion.to,u.motion.to,1,1};
        }
    } else {
        for (auto& u:team_) if (u.motion.part<u.motion.duration) ++u.motion.part;
    }
    if (routes_==Routes::axial && (phase_ || !planning())) phase_=(phase_+1)%3;
    for (auto& u:team_) {
        const auto& m=u.motion;
        if (m.from!=m.to) {
            u.wait=0; ++s.moving;
        }
        if (m.part==m.duration && u.assigned && !u.arrived) {
            if (!u.passed && m.from!=m.to) { u.passed=true; ++s.passed; }
            if (u.passed && !planning() && parked(u)) {
                u.arrived=true; ++s.arrived;
                u.wait=0;
            }
        }
        if (m.from==m.to && !u.arrived) {
            ++s.waiting;
            s.longest=std::max(s.longest,++u.wait);
        }
    }
}
} // namespace wi::flow
