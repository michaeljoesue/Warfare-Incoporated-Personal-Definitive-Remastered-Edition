#include "wi/traffic.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <queue>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace wi::traffic {
int comparison=0;
namespace {
constexpr int cellCount=30*17;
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

void advanceLane(Lane& r) {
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

// During a local request the last approved schedule keeps running. The
// draft follows the exact same motion, consuming any waypoints passed
// en route. Keep the final target if the old path would go past it.
void advanceRequest(Lanes& draft,unsigned changes) {
    for (unsigned i=0;i<draft.size();++i) {
        auto& r=draft[i];
        const bool keep=(changes & (1u<<i)) && r.orders.size()==1 &&
                        r.orders.front()!=endOf(r);
        const Cell target=keep?r.orders.front():Cell{};
        advanceLane(r);
        if (keep && r.orders.empty()) r.orders.push_back(target);
    }
}

// Stationary endpoints matter even after a path ends. Check both a
// rendezvous on the same cell and an unsafe stop between grid centers.
bool compatible(const Lanes& lines,unsigned changes) {
    for (unsigned i=0;i<lines.size();++i) if (changes & (1u<<i)) {
        const auto& a=lines[i];
        for (unsigned j=0;j<lines.size();++j) if (!(changes & (1u<<j))) {
            const auto& b=lines[j];
            if (endOf(a)==endOf(b)) return false;
            const auto length=std::max(a.future.size(),b.future.size());
            for (std::size_t t=0;t<length;++t) {
                const auto x=t<a.future.size()?a.future[t]:still(endOf(a));
                const auto y=t<b.future.size()?b.future[t]:still(endOf(b));
                if (!canBrake(x,y)) return false;
            }
        }
    }
    return true;
}

// A one-cell move stays inside the square one cell from its origin,
// including the final braking position. If origins differ by >= 3 on
// either axis the centers can never come closer than a cell. Keep the
// exact swept test for every remaining candidate.
struct Reservations {
    unsigned columns[30]{},rows[17]{};
    std::array<Tick,column> moves{};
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
// For larger groups, a cell reached earlier can be held for free in
// search-space terms up to the next conflicting reservation. Different
// safe intervals of that cell must remain distinct.
struct Windows {
    static_assert(horizon<255);
    int stamp=0;
    std::array<std::uint8_t,horizon+1> until{},earliest{};
};

struct Search {
    const Grid& map;
    bool closed;
    unsigned& expanded;
    std::vector<Cost> nodes = std::vector<Cost>(cellCount*(horizon+1));
    int stamp=0;

    std::vector<Reservations> slots = std::vector<Reservations>(horizon);
    // In a dense column many legs query the same stationary cells.
    // A cell outside a move's bounding box is at least one cell away.
    // Cache the exact brake test inside the box, including diagonal sides.
    std::vector<std::array<unsigned,horizon>> blocked;
    void book(unsigned i,int time,const Tick& step) {
        slots[time].add(i,step);
        if (blocked.empty()) return;
        for (int y=std::min(step.from.y,step.to.y);y<=std::max(step.from.y,step.to.y);++y)
            for (int x=std::min(step.from.x,step.to.x);x<=std::max(step.from.x,step.to.x);++x)
                if (!canBrake(still({x,y}),step)) blocked[id({x,y})][time]|=1u<<i;
    }
    void reserve(unsigned i,const Lane& line,bool park) {
        int k=0;
        for (const auto& step:line.future) book(i,k++,step);
        if (park) {
            const Tick final=still(endOf(line));
            for (;k<horizon;++k) book(i,k,final);
        }
    }
    void start(const Lanes& lanes,unsigned fixed) {
        std::fill(slots.begin(),slots.end(),Reservations{});
        if (lanes.size()>convoy) blocked.assign(cellCount,{});
        for (unsigned i=0;i<lanes.size();++i) reserve(i,lanes[i],fixed & (1u<<i));
    }

    using Entry=std::tuple<int,int,int,int>; // f, h, cell, time
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> open;
    // A priority retry changes reservations, not terrain. Retain the
    // reverse fields within this request only. A gate change discards them.
    std::vector<std::vector<int>> fields;
    std::span<const int> distance;
    int first=0, weight=1;
    unsigned limit=0;
    bool searching=false;

    std::vector<Windows> windows;
    Windows& intervals(Cell p,unsigned unit) {
        auto& cell=windows[id(p)];
        if (cell.stamp!=stamp) {
            cell.stamp=stamp;
            cell.earliest.fill(horizon+1);
            cell.until[horizon]=horizon;
            const auto& conflicts=blocked[id(p)];
            for (int t=horizon-1;t>=0;--t)
                cell.until[t]=(conflicts[t] & ~(1u<<unit))?std::uint8_t(t):cell.until[t+1];
        }
        return cell;
    }

    // Find the first feasible entry into each reachable safe interval.
    // A failed move only rules out this departure time. Never jump across
    // an unsafe wait or infer that an edge is clear from its endpoints.
    void visit(unsigned unit,Cell here,Cell dest,int state,int t,int span) {
        const int last=std::min<int>(windows[id(here)].until[t],horizon-span);
        auto& target=intervals(dest,unit);
        for (int depart=t;depart<=last;) {
            const int arrival=depart+span;
            const int end=target.until[arrival];
            if (target.earliest[end]>arrival) {
                bool clear=true;
                for (int k=1;k<=span && clear;++k)
                    clear=slots[depart+k-1].clear(unit,{here,dest,k,span});
                if (!clear) { ++depart; continue; }
                target.earliest[end]=std::uint8_t(arrival);
                const int price=arrival*3;
                nodes[arrival*cellCount+id(dest)]={stamp,price,state};
                const int lower=distance[id(dest)];
                open.emplace(price+weight*lower,lower,id(dest),arrival);
            }
            depart=end+1-span;
        }
    }

    // A null result suspends a leg without rebuilding the frontier or
    // counting the same state twice on the next simulation tick.
    std::optional<bool> leg(Lanes& lanes,unsigned unit,Cell goal,bool last,unsigned until) {
        auto& line=lanes[unit];
        if (!searching) {
            const int startTime=int(line.future.size());
            const Cell from=endOf(line);
            // Reverse terrain distances include walls and detours. They never
            // overestimate the remaining cost of a collision-free path.
            const bool dense=lanes.size()>convoy;
            if (fields.empty()) fields.resize(dense?cellCount:1);
            auto& field=fields[dense?id(goal):0];
            if (!dense || field.empty()) field=travelCosts(map,goal,closed);
            distance=field;
            if (distance[id(from)]==std::numeric_limits<int>::max()) return false;
            first=startTime*cellCount+id(from);
            // One stamp per search lets all agents and priority retries reuse the same arena.
            nodes[first]={++stamp,0,-1};
            if (lanes.size()>convoy) {
                if (windows.empty()) windows.resize(cellCount);
                auto& start=intervals(from,unit);
                start.earliest[start.until[startTime]]=std::uint8_t(startTime);
            }
            open={};
            // Dense trials trade optimality for input responsiveness. Weight
            // the terrain estimate, but still validate every occupied interval.
            weight=lanes.size()>size?2:1;
            open.emplace(weight*distance[id(from)],distance[id(from)],id(from),startTime);
            // Leave room to change priorities if one reservation blocks a whole leg.
            limit=std::min(searchBudget,expanded+6'000u);
            searching=true;
        }
        while (!open.empty() && expanded<limit) {
            if (expanded>=until) return std::nullopt;
            auto [f,h,index,t]=open.top(); open.pop();
            const int state=t*cellCount+index;
            if (f-weight*h!=nodes[state].g) continue;
            if (!windows.empty() && windows[index].earliest[windows[index].until[t]]!=t)
                continue;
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
                        const Cell a=at(parent%cellCount),b=at(s%cellCount);
                        const int elapsed=s/cellCount-parent/cellCount;
                        const int d=a==b?1:(a.x!=b.x && a.y!=b.y?4:3);
                        for (int j=d;j>0;--j) reverse.push_back({a,b,j,d});
                        for (int j=elapsed;j>d;--j) reverse.push_back(still(a));
                        s=parent;
                    }
                    line.future.insert(line.future.end(),reverse.rbegin(),reverse.rend());
                    searching=false;
                    return true;
                }
            }
            for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
                const Cell dest{here.x+dx,here.y+dy};
                const bool wait=!dx && !dy;
                const int span=wait?1:(dx && dy?4:3);
                if (t+span>horizon || !legal(map,here,dest,closed)) continue;
                if (!windows.empty()) {
                    if (!wait) visit(unit,here,dest,state,t,span);
                    continue;
                }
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
        searching=false;
        return false;
    }
};
} // namespace

Fleet::Fleet(const Grid& map,std::span<const Cell> starts):map_(map) {
    if (starts.empty() || starts.size()>column) throw std::invalid_argument("Invalid fleet size");
    lanes_.resize(starts.size());
    if (map.width()!=30 || map.height()!=17) throw std::invalid_argument("Traffic fixture must be 30x17");
    for (unsigned i=0;i<count();++i) {
        if (!map.passable(starts[i]) || std::count(starts.begin(),starts.end(),starts[i])!=1)
            throw std::invalid_argument("Invalid traffic start");
        lanes_[i].current=still(starts[i]);
    }
}

// Only the completed trial may replace a live fleet. Both the synchronous
// reference and the interactive scheduler use this state machine.
struct PlanJob {
    Lanes initial,trial;
    unsigned expanded=0,fixed=0,promoted=0;
    std::vector<unsigned> priority;
    std::array<std::size_t,column> retained{};

    // Preserve an approved schedule when it already covers a prefix of
    // the new queue. In particular, appending B on the way to A must not
    // erase the convoy's existing reservations at a crowded entrance.
    static std::size_t covered(const Lane& lane) {
        if (lane.orders.size()<2 || lane.future.empty()) return 0;
        std::size_t n=0;
        for (const auto& step:lane.future) {
            if (step.part==step.duration && step.to==lane.orders[n]) {
                if (++n==lane.orders.size()) return 0;
            }
        }
        return n && endOf(lane)==lane.orders[n-1]?n:0;
    }
    std::size_t car=0,waypoint=0;
    Search search;
    // Only the live attempt needs a replay log. Failed predictions have
    // already consumed their cost and have no remaining search state.
    unsigned startCost;
    std::vector<unsigned> budgets;
    std::optional<bool> step(unsigned budget) {
        budgets.push_back(std::min(budget,searchBudget));
        // Bound the work both by expanded nodes and by started legs.
        // Permit a full column's worth of short legs in one slice.
        return resume(budget,initial.size()>convoy?column:convoy);
    }

    PlanJob(const Grid& map,bool closed,const Lanes& request,unsigned pinned=0,
            unsigned ahead=0,unsigned spent=0)
        :initial(request),expanded(spent),fixed(pinned),search{map,closed,expanded},startCost(spent) {
        // The projected state is only a scratch copy. Never pop a live
        // waypoint or advance an actor merely to estimate a handover.
        for (unsigned t=0;t<ahead;++t) advanceRequest(initial,~pinned);
        auto& next=initial;
        for (unsigned i=0;i<next.size();++i) {
            // Pinned actors retain their complete time-indexed reservations.
            if (pinned & (1u<<i)) continue;
            auto& r=next[i];
            Cell start=r.current.to;
            while (!r.orders.empty() && r.orders.front()==start) r.orders.pop_front();
            if (next.size()>convoy) retained[i]=covered(r);
            if (!retained[i]) keepCommitted(r);
            if (r.orders.empty()) fixed|=1u<<i;
            // Do not search time layers for a route disconnected by the gate.
            for (Cell goal:r.orders) {
                if (closed && !connected(map,start,goal)) { fixed|=1u<<i; break; }
                start=goal;
            }
        }
        for (unsigned i=0;i<next.size();++i)
            if (!(fixed & (1u<<i))) priority.push_back(i);
        if (priority.empty()) return;
        // Reserve through trips before parking on the one-cell pass or either
        // approach. A car that has already stopped is still a real obstruction.
        const auto parksInPass=[&](unsigned i) {
            const auto goal=next[i].orders.back();
            return goal.y==gate.y && std::abs(goal.x-gate.x)<=1;
        };
        // When every route is already booked up to its waypoint, the
        // earliest arrivals need room to leave before the next wave.
        // A queue at the gate should not reserve parking at the far end
        // before the units which already went through.
        const bool extending=std::all_of(priority.begin(),priority.end(),
            [&](unsigned i){ return retained[i]!=0; });
        const auto rank=[&](unsigned i) {
            const auto& lane=next[i];
            const auto a=endOf(lane),b=lane.orders.back();
            const int t=int(lane.future.size());
            int crowded=0,nearby=0;
            for (const auto j:priority) if (i!=j) {
                const auto other=next[j].orders.back();
                const int dx=std::abs(b.x-other.x),dy=std::abs(b.y-other.y);
                crowded+=(dx+dy==1);
                nearby+=(dx<=1 && dy<=1);
            }
            const int trip=std::abs(a.x-b.x)+std::abs(a.y-b.y);
            switch (comparison) {
                case 1: return -t;
                case 2: return -crowded*1000+t;
                case 3: return -nearby*1000+t;
                case 4: return -crowded*1000+int(i);
                case 5: return -nearby*1000+int(i);
                case 6: return -trip*1000+t;
                case 7: return trip*1000+t;
                case 8: return -b.y*1000+t;
                case 9: return b.y*1000+t;
                case 10: return -a.y*1000+t;
                case 11: return a.y*1000+t;
                case 12: return int(i);
                case 13: return -int(i);
                case 14: return -nearby*1000-t;
                case 15: return -crowded*1000-t;
                default: return t;
            }
        };
        std::array<int,column> scores{};
        if (extending) for (auto i:priority) scores[i]=rank(i);
        const auto older=[&](unsigned a,unsigned b) {
            if (parksInPass(a)!=parksInPass(b)) return !parksInPass(a);
            if (extending) {
                if (scores[a]!=scores[b]) return scores[a]<scores[b];
                return a<b;
            }
            return next[a].wait!=next[b].wait ? next[a].wait>next[b].wait : a<b;
        };
        std::sort(priority.begin(),priority.end(),older);
        restart();
    }

    void restart() {
        trial=initial;
        car=waypoint=0;
        search.start(trial,fixed);
    }

    // The cap is per request, including all priority retries. Also bound
    // the number of new terrain fields built by a single UI slice.
    std::optional<bool> resume(unsigned budget,unsigned maxLegs) {
        if (priority.empty()) { trial=initial; return true; }
        const unsigned until=expanded+std::min(budget,searchBudget-expanded);
        while (expanded<until) {
            const unsigned i=priority[car];
            const auto& q=trial[i].orders;
            if (!waypoint) waypoint=retained[i];
            if (!search.searching) {
                if (!maxLegs) return std::nullopt;
                --maxLegs;
            }
            const auto done=search.leg(trial,i,q[waypoint],waypoint+1==q.size(),until);
            if (!done) return std::nullopt;
            if (!*done) {
                if (i==priority.front() || (promoted & (1u<<i))) return false;
                promoted|=1u<<i;
                const auto it=priority.begin()+car;
                std::rotate(priority.begin(),it,it+1);
                restart();
                continue;
            }
            if (++waypoint<q.size()) continue;
            search.reserve(i,trial[i],true);
            waypoint=0;
            if (++car==priority.size()) return true;
        }
        if (expanded>=searchBudget) return false;
        return std::nullopt;
    }
};

bool Fleet::rebuild(Lanes& next) {
    PlanJob job(map_,closed_,next);
    const bool ok=job.resume(searchBudget,searchBudget).value_or(false);
    expanded_=job.expanded;
    if (ok) next.swap(job.trial);
    return ok;
}

Result Fleet::prepare(Lanes& next,unsigned mask,Cell target,bool append,bool& changed) const {
    if (!map_.contains(target)) return Result::outside;
    if (!map_.passable(target) || (closed_ && target==gate)) return Result::blocked;
    if (!(mask & ((1u<<count())-1))) return Result::unreachable;
    std::vector<Cell> taken;
    for (unsigned i=0;i<count();++i) if (!(mask & (1u<<i)))
        taken.push_back(next[i].orders.empty()?next[i].current.to:next[i].orders.back());
    bool moved=false, first=true;
    changed=false;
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
    return moved?Result::accepted:Result::already_there;
}

Result Fleet::order(unsigned mask,Cell target,bool append) {
    auto next=lanes_;
    bool changed=false;
    const auto result=prepare(next,mask,target,append,changed);
    if (result!=Result::accepted && result!=Result::already_there) return result;
    if (!rebuild(next)) { limited_=true; return Result::unreachable; }
    lanes_.swap(next);
    adjusted_=changed;
    limited_=false;
    return result;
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
    for (auto& r:lanes_) advanceLane(r);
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

Dispatch::Dispatch(const Grid& map,std::span<const Cell> starts):live_(map,starts) {}
Dispatch::~Dispatch()=default;

void Dispatch::submit(Lanes next,bool adjusted,std::optional<Cell> target,unsigned changed) {
    job_.reset();
    ++serial_;
    last_=expanded_=slices_=lead_=retries_=0;
    affected_=changed & ((1u<<live_.count())-1);
    ready_=rolling_=false;
    // A planned stop on the pass is part of any trip that needs to
    // traverse it. Let the parking car yield before it becomes a wall.
    bool needsPass=false;
    for (unsigned i=0;i<live_.count();++i) if (affected_ & (1u<<i)) {
        auto from=next[i].current.to;
        for (const auto goal:next[i].orders) {
            if ((from.x-gate.x)*(goal.x-gate.x)<0) needsPass=true;
            from=goal;
        }
    }
    if (needsPass) for (unsigned i=0;i<live_.count();++i) {
        const auto& lane=next[i];
        if (lane.orders.empty()) continue;
        const auto park=lane.orders.back();
        if (park.y==gate.y && std::abs(park.x-gate.x)<=1) affected_|=1u<<i;
    }
    for (unsigned i=0;i<live_.count();++i)
        if (!(affected_ & (1u<<i)) && !live_.lane(i).future.empty()) rolling_=true;
    failed_=false;
    intent_=std::move(next);
    target_=target;
    adjusted_=adjusted;
}

Result Dispatch::order(unsigned mask,Cell target,bool append) {
    auto next=pending()?intent_:live_.lanes_;
    bool adjusted=false;
    const auto result=live_.prepare(next,mask,target,append,adjusted);
    if (result==Result::accepted || result==Result::already_there) {
        // An order to the current cell is a real destination when the
        // approved path can carry that car past it before the handover.
        for (unsigned i=0;i<live_.count();++i)
            if ((mask & (1u<<i)) && next[i].orders.empty() && !next[i].future.empty())
                next[i].orders.push_back(next[i].current.to);
        const bool extend=append && live_.count()>convoy && !pending() &&
            live_.state()==State::moving;
        submit(std::move(next),adjusted,target,mask|affected());
        // Even when the entire column appends, the approved prefix
        // remains playable until a replacement schedule can take over.
        if (extend) rolling_=true;
    }
    return result;
}

// Submit relative waypoints for a complete formation in one request.
// The regular planner still owns every path and reservation.
bool Dispatch::formationRoute(std::span<const Cell> offsets) {
    if (offsets.empty() || pending() || live_.state()!=State::ready) return false;
    auto next=live_.lanes_;
    for (auto& line:next) {
        Cell dest=line.current.to;
        for (const auto delta:offsets) {
            dest={dest.x+delta.x,dest.y+delta.y};
            if (!live_.map_.passable(dest) || (live_.closed_ && dest==gate)) return false;
            line.orders.push_back(dest);
        }
    }
    submit(std::move(next),false,{},(1u<<live_.count())-1);
    return true;
}

bool Dispatch::crossing() {
    auto next=live_.lanes_;
    const auto n=live_.count();
    if (n%2) return false;
    for (unsigned i=0;i<n;++i) next[i].orders={next[(i+n/2)%n].current.to};
    submit(std::move(next),false,{},(1u<<n)-1);
    return true;
}

// A gate or stop invalidates existing reservations immediately. Never
// resurrect the old future on failure. Keep only committed edges plus
// the outstanding orders of cars that were not stopped.
void Dispatch::interrupt(unsigned stopped) {
    auto next=pending()?intent_:live_.lanes_;
    bool remaining=false;
    for (unsigned i=0;i<live_.count();++i) {
        auto& lane=next[i];
        keepCommitted(lane);
        if (stopped & (1u<<i)) lane.orders.clear();
        remaining|=!lane.orders.empty();
    }
    live_.lanes_=next;
    live_.limited_=live_.adjusted_=false;
    submit(std::move(next),false,{},(1u<<live_.count())-1);
    if (!remaining) intent_.clear();
}

void Dispatch::stop(unsigned mask) {
    mask&=(1u<<live_.count())-1;
    if (!mask) return;
    const unsigned outstanding=affected() & ~mask;
    auto stopped=live_.lanes_;
    for (unsigned i=0;i<live_.count();++i) if (mask & (1u<<i)) {
        keepCommitted(stopped[i]);
        stopped[i].orders.clear();
    }
    // A stop on a shared route may force another car to brake. In that
    // case revoke the affected schedule before any vehicle moves.
    if (!compatible(stopped,mask)) { interrupt(mask); return; }
    live_.lanes_.swap(stopped);
    live_.limited_=live_.adjusted_=false;
    auto next=live_.lanes_;
    for (unsigned i=0;i<live_.count();++i) if (outstanding & (1u<<i))
        next[i].orders=intent_[i].orders;
    submit(std::move(next),false,{},outstanding);
    if (!outstanding) intent_.clear();
}
bool Dispatch::toggleGate() {
    if (!live_.closed_) for (const auto& lane:live_.lanes_)
        if (!legal(live_.map_,lane.current.from,lane.current.to,true)) return false;
    live_.closed_=!live_.closed_;
    ++version_;
    interrupt(0);
    return true;
}

void Dispatch::beginJob() {
    const unsigned full=(1u<<live_.count())-1;
    if (rolling_) {
        // Try the current tick first. On a miss reserve a wider window,
        // but never project past the end of all previously approved motion.
        unsigned longest=0;
        for (const auto& lane:live_.lanes_)
            longest=std::max(longest,static_cast<unsigned>(lane.future.size()));
        lead_=std::min(longest,slices_*2);
        // A full-column append has a known, conflict-free runway. Use it
        // to compute the tail once instead of repeatedly missing a local
        // handover. Leave one complete diagonal before the first arrival.
        if (affected_==full && live_.count()>convoy) {
            unsigned common=longest;
            for (const auto& lane:intent_) {
                if (!PlanJob::covered(lane)) { common=0; break; }
                common=std::min(common,static_cast<unsigned>(lane.future.size()));
            }
            if (common>4) lead_=std::max(lead_,std::min(24u,common-4));
        }
        if (!longest) rolling_=false;
    }
    const auto pinned=rolling_?full & ~affected_:0u;
    job_=std::make_unique<PlanJob>(live_.map_,live_.closed_,intent_,pinned,lead_,expanded_);
}

void Dispatch::proceed() {
    // Do not splice predictions into a different tick. If a search misses
    // its window, discard it and charge its work to the same 32k cap.
    if (lead_) --lead_;
    else { job_.reset(); ++retries_; }
    advanceRequest(intent_,affected_);
    live_.tick();
    waiting_=false;
}

unsigned Dispatch::startCost() const { return job_?job_->startCost:expanded_; }
std::span<const unsigned> Dispatch::budgets() const {
    if (job_) return job_->budgets;
    return {};
}

bool Dispatch::rebuildJob(unsigned spent,std::span<const unsigned> history) {
    if (history.empty()) return !ready_ && !lead_ && spent==expanded_;
    if (!pending() || spent>expanded_ || history.size()>slices_ ||
        (rolling_ && waiting_) || (!rolling_ && (lead_ || ready_ || !waiting_))) return false;
    // The live draft has already consumed the elapsed prefix. Project only
    // the remaining lead to recreate exactly the original handover state.
    const auto pinned=rolling_?((1u<<live_.count())-1)&~affected_:0u;
    job_=std::make_unique<PlanJob>(live_.map_,live_.closed_,intent_,pinned,lead_,spent);
    std::optional<bool> result;
    for (const auto budget:history) {
        if (result || !budget || budget>searchBudget) return false;
        result=job_->step(budget);
    }
    return job_->expanded==expanded_ && (result?(*result && ready_):!ready_);
}

void Dispatch::tick(unsigned budget) {
    last_=0;
    if (pending()) {
        if (!budget) throw std::invalid_argument("Empty path budget");
        if (live_.count()>convoy) budget=std::min(budget,columnBudget);
        if (!job_) beginJob();
        if (!ready_) {
            const auto done=job_->step(budget);
            last_=job_->expanded-expanded_;
            expanded_=job_->expanded;
            ++slices_;
            if (!done) {
                if (rolling_) proceed();
                else waiting_=true;
                return;
            }
            ready_=*done;
        }
        if (ready_ && lead_) { proceed(); return; }
        // The unaffected lanes have already played their predicted prefix.
        // Retain the live instances even on success, including wait/heading.
        if (ready_ && rolling_) {
            for (unsigned i=0;i<live_.count();++i)
                if (!(affected_ & (1u<<i))) job_->trial[i]=live_.lane(i);
            ready_=compatible(job_->trial,affected_);
        }
        if (!ready_ && rolling_ && expanded_<searchBudget) {
            // A dense turn can leave no exit at this exact handover tick.
            // Retry from the moving schedule before coordinating a yield.
            const bool retry=retries_<3 && expanded_<6'000;
            job_.reset();
            ++retries_;
            lead_=0;
            if (!retry) {
                rolling_=false;
                affected_=(1u<<live_.count())-1;
            }
            advanceRequest(intent_,affected_);
            live_.tick();
            waiting_=false;
            return;
        }
        failed_=!ready_;
        live_.expanded_=expanded_;
        if (ready_) {
            live_.lanes_.swap(job_->trial);
            live_.adjusted_=adjusted_;
            live_.limited_=false;
            target_.reset();
        } else {
            live_.limited_=true;
        }
        job_.reset();
        intent_.clear();
    }
    waiting_=false;
    live_.tick();
}
} // namespace wi::traffic
