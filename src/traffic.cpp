#include "wi/traffic.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <queue>
#include <stdexcept>
#include <tuple>

namespace wi::traffic {
namespace {
constexpr int horizon=240, cellCount=30*17;
constexpr int id(Cell c) { return c.y*30+c.x; }
constexpr Cell at(int i) { return {i%30,i/30}; }
Tick still(Cell c) { return {c,c,1,1}; }
void keepCommitted(Lane& lane) {
    lane.future.clear();
    const Tick current=lane.current;
    for (int k=current.part+1;k<=current.duration;++k)
        lane.future.push_back({current.from,current.to,k,current.duration});
}
Cell endOf(const Lane& line) {
    return line.future.empty()?line.current.to:line.future.back().to;
}

// A dynamic barrier can disconnect otherwise legal destinations. Test that
// separately so a closed gate never turns an order into a fallback goal.
bool connected(const Grid& map,Cell start,Cell goal) {
    std::array<bool,cellCount> seen{};
    std::vector<Cell> todo{start};
    seen[id(start)]=true;
    for (std::size_t n=0;n<todo.size();++n) {
        const Cell p=todo[n];
        if (p==goal) return true;
        for (Cell d : {Cell{1,0},Cell{-1,0},Cell{0,-1},Cell{0,1}}) {
            const Cell q{p.x+d.x,p.y+d.y};
            if (!legal(map,p,q,true) || seen[id(q)]) continue;
            seen[id(q)]=true;
            todo.push_back(q);
        }
    }
    return false;
}

// A stop can discard every edge except the one already in progress.
// The earlier finisher must therefore be able to stay on its endpoint
// without relying on a future move to clear the other rover's way.
bool canBrake(Tick a,Tick b) {
    if (!separated(a,b)) return false;
    if (a.duration-a.part>b.duration-b.part) std::swap(a,b);
    b.part+=a.duration-a.part;
    for (++b.part;b.part<=b.duration;++b.part)
        if (!separated(still(a.to),b)) return false;
    return true;
}

// A one-cell move stays inside the square one cell from its origin,
// including the final braking position. If origins differ by >= 3 on
// either axis the centers can never come closer than a cell. Keep the
// exact swept test for every remaining candidate.
struct Reservations {
    unsigned columns[30]{},rows[17]{};
    std::array<Tick,convoy> moves{};
    void add(unsigned unit,Tick move) {
        moves[unit]=move;
        const auto [x,y]=move.from;
        for (int j=std::max(0,x-2);j<=std::min(29,x+2);++j) columns[j]|=1u<<unit;
        for (int j=std::max(0,y-2);j<=std::min(16,y+2);++j) rows[j]|=1u<<unit;
    }
    bool clear(unsigned unit,Tick move) const {
        unsigned candidates=columns[move.from.x] & rows[move.from.y] & ~(1u<<unit);
        while (candidates) {
            const auto other=std::countr_zero(candidates);
            if (!canBrake(move,moves[other])) return false;
            candidates&=candidates-1;
        }
        return true;
    }
};

struct Cost { int stamp=0, g=0, parent=-1; };
struct Search {
    const Grid& map;
    bool closed;
    unsigned& expanded;
    std::vector<Cost> nodes = std::vector<Cost>(cellCount*(horizon+1));
    int stamp=0;

    std::vector<Reservations> slots = std::vector<Reservations>(horizon);
    void reserve(unsigned i,const Lane& line,bool park) {
        int k=0;
        for (const auto& step:line.future) slots[k++].add(i,step);
        if (park) {
            const Tick final=still(endOf(line));
            for (;k<horizon;++k) slots[k].add(i,final);
        }
    }
    void start(const Lanes& lanes,unsigned fixed) {
        std::fill(slots.begin(),slots.end(),Reservations{});
        for (unsigned i=0;i<lanes.size();++i) reserve(i,lanes[i],fixed & (1u<<i));
    }

    bool leg(Lanes& lanes,unsigned unit,Cell goal,bool last) {
        auto& line=lanes[unit];
        const int startTime=int(line.future.size());
        const Cell from=endOf(line);
        // Reverse terrain distances include walls and detours. They never
        // overestimate the remaining cost of a collision-free path.
        const auto distance=travelCosts(map,goal,closed);
        if (distance[id(from)]==std::numeric_limits<int>::max()) return false;
        const int first=startTime*cellCount+id(from);
        // One stamp per search lets all agents and priority retries reuse the same arena.
        nodes[first]={++stamp,0,-1};
        using Entry=std::tuple<int,int,int,int>; // f, h, cell, time
        std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> open;
        // Dense trials trade optimality for input responsiveness. Weight
        // the terrain estimate, but still validate every occupied interval.
        const int weight=lanes.size()>size?2:1;
        open.emplace(weight*distance[id(from)],distance[id(from)],id(from),startTime);
        // Leave room to change priorities if one reservation blocks a whole leg.
        const auto limit=std::min(searchBudget,expanded+6'000u);
        while (!open.empty() && expanded<limit) {
            auto [f,h,index,t]=open.top(); open.pop();
            const int state=t*cellCount+index;
            if (f-weight*h!=nodes[state].g) continue;
            ++expanded;
            const Cell here=at(index);
            if (here==goal) {
                bool free=true;
                // A final parking spot must remain free after the arrival tick.
                if (last) for (int k=t;k<horizon && free;++k)
                    free=slots[k].clear(unit,still(goal));
                if (free) {
                    std::vector<Tick> reverse;
                    for (int s=state;s!=first;) {
                        const int parent=nodes[s].parent;
                        const int d=s/cellCount-parent/cellCount;
                        for (int j=d;j>0;--j)
                            reverse.push_back({at(parent%cellCount),at(s%cellCount),j,d});
                        s=parent;
                    }
                    line.future.insert(line.future.end(),reverse.rbegin(),reverse.rend());
                    return true;
                }
            }
            for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
                const Cell dest{here.x+dx,here.y+dy};
                const bool wait=!dx && !dy;
                const int span=wait?1:(dx && dy?4:3);
                if (t+span>horizon || !legal(map,here,dest,closed)) continue;
                // Waiting costs less than marching in a loop to burn time.
                const int price=f-weight*h+(wait?3:(dx && dy?14:10));
                auto& next=nodes[(t+span)*cellCount+id(dest)];
                if (next.stamp==stamp && price>=next.g) continue;
                bool safe=true;
                for (int k=1;k<=span && safe;++k)
                    safe=slots[t+k-1].clear(unit,{here,dest,k,span});
                if (!safe) continue;
                next={stamp,price,state};
                const int lower=distance[id(dest)];
                open.emplace(price+weight*lower,lower,id(dest),t+span);
            }
        }
        return false;
    }
};
} // namespace

Fleet::Fleet(const Grid& map,std::span<const Cell> starts):map_(map) {
    if (starts.empty() || starts.size()>convoy) throw std::invalid_argument("Invalid fleet size");
    lanes_.resize(starts.size());
    if (map.width()!=30 || map.height()!=17) throw std::invalid_argument("Traffic fixture must be 30x17");
    for (unsigned i=0;i<count();++i) {
        if (!map.passable(starts[i]) || std::count(starts.begin(),starts.end(),starts[i])!=1)
            throw std::invalid_argument("Invalid traffic start");
        lanes_[i].current=still(starts[i]);
    }
}

bool Fleet::rebuild(Lanes& next) {
    expanded_=0;
    std::vector<unsigned> priority;
    unsigned fixed=0;
    for (unsigned i=0;i<count();++i) {
        auto& r=next[i];
        keepCommitted(r);
        Cell start=r.current.to;
        while (!r.orders.empty() && r.orders.front()==start) r.orders.pop_front();
        if (r.orders.empty()) fixed|=1u<<i;
        // Do not search time layers for a route disconnected by the gate.
        for (Cell goal:r.orders) {
            if (closed_ && !connected(map_,start,goal)) { fixed|=1u<<i; break; }
            start=goal;
        }
    }
    for (unsigned i=0;i<count();++i)
        if (!(fixed & (1u<<i))) priority.push_back(i);
    if (priority.empty()) return true;
    // Reserve through trips before parking on the one-cell pass or either
    // approach. A car that has already stopped is still a real obstruction.
    const auto parksInPass=[&](unsigned i) {
        const auto goal=next[i].orders.back();
        return goal.y==gate.y && std::abs(goal.x-gate.x)<=1;
    };
    const auto older=[&](unsigned a,unsigned b) {
        if (parksInPass(a)!=parksInPass(b)) return !parksInPass(a);
        return next[a].wait!=next[b].wait ? next[a].wait>next[b].wait : a<b;
    };
    std::sort(priority.begin(),priority.end(),older);
    Search search{map_,closed_,expanded_};
    // Retry the unit that could not get through first. Never enumerate
    // all N! permutations or spend another batch on a repeated priority.
    unsigned promoted=0;
    while (expanded_<searchBudget) {
        auto trial=next;
        search.start(trial,fixed);
        unsigned failed=count();
        for (unsigned i:priority) {
            const auto& q=trial[i].orders;
            for (std::size_t j=0;j<q.size();++j) {
                if (!search.leg(trial,i,q[j],j+1==q.size())) { failed=i; break; }
            }
            if (failed!=count()) break;
            search.reserve(i,trial[i],true);
        }
        if (failed==count()) { next.swap(trial); return true; }
        if (failed==priority.front() || (promoted & (1u<<failed))) break;
        promoted|=1u<<failed;
        const auto it=std::find(priority.begin(),priority.end(),failed);
        std::rotate(priority.begin(),it,it+1);
    }
    return false;
}

Result Fleet::order(unsigned mask,Cell target,bool append) {
    if (!map_.contains(target)) return Result::outside;
    if (!map_.passable(target) || (closed_ && target==gate)) return Result::blocked;
    if (!(mask & ((1u<<count())-1))) return Result::unreachable;
    auto next=lanes_;
    std::vector<Cell> taken;
    for (unsigned i=0;i<count();++i) if (!(mask & (1u<<i)))
        taken.push_back(next[i].orders.empty()?next[i].current.to:next[i].orders.back());
    bool moved=false, first=true, changed=false;
    for (unsigned i=0;i<count();++i) if (mask & (1u<<i)) {
        auto& line=next[i];
        auto& orders=line.orders;
        if (!append) orders.clear();
        const Cell from=orders.empty()?line.current.to:orders.back();
        const auto dest=resolve(map_,from,target,taken);
        if (!dest) return Result::unreachable;
        if (first) { changed=*dest!=target; first=false; }
        if (*dest!=from) orders.push_back(*dest);
        taken.push_back(*dest);
        moved |= !orders.empty();
    }
    if (!rebuild(next)) { limited_=true; return Result::unreachable; }
    lanes_.swap(next);
    adjusted_=changed;
    limited_=false;
    return moved?Result::accepted:Result::already_there;
}

void Fleet::replan() {
    auto next=lanes_;
    limited_=!rebuild(next);
    if (!limited_) lanes_.swap(next);
    else for (auto& line:lanes_) keepCommitted(line);
}
void Fleet::stop(unsigned mask) {
    for (unsigned i=0;i<count();++i) if (mask & (1u<<i)) lanes_[i].orders.clear();
    replan();
}
bool Fleet::toggleGate() {
    if (!closed_) for (const auto& lane:lanes_)
        if (!legal(map_,lane.current.from,lane.current.to,true)) return false;
    closed_=!closed_;
    replan();
    return true;
}
bool Fleet::crossing() {
    auto next=lanes_;
    if (count()%2!=0) return false;
    for (unsigned i=0;i<count();++i)
        next[i].orders={lanes_[(i+count()/2)%count()].current.to};
    if (!rebuild(next)) return false;
    lanes_.swap(next);
    return true;
}
void Fleet::tick() {
    for (auto& r:lanes_) {
        const bool continuous = r.current.from!=r.current.to;
        r.current=still(r.current.to);
        if (!r.future.empty()) {
            r.current=r.future.front();
            r.future.pop_front();
        }
        const auto& move=r.current;
        if (move.from!=move.to) {
            if (move.part==1) {
                r.incoming=continuous?r.heading:Cell{};
                r.heading={move.to.x-move.from.x,move.to.y-move.from.y};
            }
            r.wait=0;
        } else if (!r.orders.empty()) ++r.wait;
        else { r.wait=0; r.incoming={}; }
        if (move.part==move.duration && !r.orders.empty() && r.orders.front()==move.to)
            r.orders.pop_front();
    }
}
State Fleet::state() const {
    bool held=false;
    for (const auto& line:lanes_) {
        if (!line.future.empty()) return State::moving;
        held |= !line.orders.empty();
    }
    if (limited_) return State::limit;
    return held?State::held:State::ready;
}
Pose Fleet::pose(unsigned index,double alpha,bool curves) const {
    const auto& line=lanes_.at(index);
    const auto& step=line.current;
    const double u=(step.part-1+std::clamp(alpha,0.0,1.0))/step.duration;
    viewport::Point p{step.from.x+0.5+(step.to.x-step.from.x)*u,
                      step.from.y+0.5+(step.to.y-step.from.y)*u};
    viewport::Point dir{double(line.heading.x),double(line.heading.y)};
    // Replace only the short tail and head of adjoining open-space segments
    // with the same quadratic arc. Use its tangent for heading. Near walls
    // keep the center on the straight segments and only rotate the sprite.
    constexpr double radius=0.18;
    if (curves && step.from!=step.to && (u<radius || u>1-radius)) {
        const bool entering=u>1-radius;
        Cell a=line.incoming, b=line.heading;
        if (entering) {
            a=b;
            b={};
            if (!line.future.empty()) {
                const auto& next=line.future.front();
                b={next.to.x-next.from.x,next.to.y-next.from.y};
            }
        }
        const Cell joint=entering?step.to:step.from;
        if (a!=Cell{} && b!=Cell{} && a.x*b.x+a.y*b.y>=0) {
            const double k=entering?(u-1+radius)/(2*radius):(u+radius)/(2*radius);
            dir={a.x+(b.x-a.x)*k,a.y+(b.y-a.y)*k};
            bool clear=true;
            for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x)
                clear &= legal(map_,joint,{joint.x+x,joint.y+y},closed_);
            if (clear) {
                const double w=std::min(k,1-k);
                p.x += (b.x-a.x)*radius*w*w;
                p.y += (b.y-a.y)*radius*w*w;
            }
        }
    }
    return {p,std::atan2(dir.y,dir.x)*180.0/std::acos(-1.0)};
}
} // namespace wi::traffic
