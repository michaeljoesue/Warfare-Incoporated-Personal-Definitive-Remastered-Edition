#include "wi/flow.hpp"
#include <algorithm>
#include <stdexcept>

namespace wi::flow {
int comparison=0;
Passage::Passage(const Grid& grid,std::span<const Cell> starts):grid_(grid) {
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

void Passage::order(Cell via,Cell goal) {
    if (!grid_.passable(via) || !grid_.passable(goal) || via==goal)
        throw std::invalid_argument("Bad passage order");
    // This trial accepts a full replacement on approach only. A new
    // two-way order after the first exit needs a different conflict policy.
    if (taken_) throw std::logic_error("Already distributing a column");
    ++serial_;
    stats_={};
    for (auto& u:team_) u.wait=u.total=0;
    entry_=id(via); rally_=id(goal);
    std::fill(parent_.begin(),parent_.end(),-1);
    parent_[entry_]=entry_; depth_[entry_]=0;
    queue_.clear(); queue_.push_back(entry_);
    places_.clear(); head_=0;
    stage_=Stage::tree;
}

void Passage::expand(unsigned budget) {
    constexpr Cell dirs[]={{1,0},{-1,0},{0,-1},{0,1}};
    auto& s=stats_;
    while (planning() && s.nodes<budget) {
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
            if (parent_[rally_]<0) throw std::runtime_error("Rally unreachable");
            for (auto& u:team_) if (parent_[id(u.motion.to)]<0)
                throw std::runtime_error("Entry unreachable");
            load_.assign(parent_.size(),0);
            for (auto& u:team_) {
                ++load_[id(u.motion.to)];
                u.initial=depth_[id(u.motion.to)];
            }
            for (auto it=queue_.rbegin();it!=queue_.rend();++it)
                if (*it!=entry_) load_[parent_[*it]]+=load_[*it];
            std::fill(seen_.begin(),seen_.end(),0);
            seen_[entry_]=seen_[rally_]=1;
            queue_.clear(); queue_.push_back(rally_); head_=0;
            stage_=Stage::parking;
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
        const auto score=[&](int j)->unsigned long long {
            const auto& a=team_[j];
            const unsigned long long w=a.wait+1,l=load_[id(a.motion.to)];
            switch (comparison) {
            case 1:return a.total;
            case 2:return 10000-a.initial;
            case 3:return l*w;
            case 4:return l*w*w;
            case 5:return l*l*w;
            case 6:return l;
            case 7:return (l+4)*w;
            case 8:return l*l*w*w*w;
            case 9:return l*l*l*w;
            case 10:return l*l*l*w*w;
            case 11:return (l+1)*w*w;
            case 12:return w+3*l;
            case 13:return w+10*l;
            case 14:return w+l;
            case 15:return w*l/(l+10);
            case 16:return l*(w+12);
            case 17:return l*(w+33);
            case 18:return l*(w+99);
            case 19:return (l+1)*w;
            default:return w;
            }
        };
        if (claim<0 || score(i)>score(claim)) claim=i;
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
    for (int i=0;i<count;++i) if (moves_[i]>=0) {
        auto& u=team_[i];
        const Cell p=u.motion.to,q=cell(moves_[i]);
        u.motion={p,q,1,3};
        u.heading={q.x-p.x,q.y-p.y};
        if (u.assigned) u.exit.pop_back();
        else --load_[id(p)];
    }
}

void Passage::tick(unsigned budget,bool admit) {
    if (!serial_ || !budget) throw std::invalid_argument("Missing order or budget");
    auto& s=stats_;
    ++s.ticks;
    s.nodes=s.moving=s.waiting=0;
    if (planning()) { ++s.planning; expand(budget); }
    if (!phase_) {
        if (!planning()) choose(admit);
        else {
            ++s.held;
            for (auto& u:team_) u.motion={u.motion.to,u.motion.to,1,1};
        }
    } else {
        for (auto& u:team_) if (u.motion.part<u.motion.duration) ++u.motion.part;
    }
    if (phase_ || !planning()) phase_=(phase_+1)%3;
    for (auto& u:team_) {
        const auto& m=u.motion;
        if (m.from!=m.to) {
            u.wait=0; ++s.moving;
            if (m.part==m.duration && u.assigned) {
                if (!u.passed) { u.passed=true; ++s.passed; }
                if (u.exit.empty()) { u.arrived=true; ++s.arrived; }
            }
        } else if (!u.arrived) {
            ++s.waiting; ++u.total;
            s.longest=std::max(s.longest,++u.wait);
        }
    }
}
} // namespace wi::flow
