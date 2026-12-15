#include "wi/flow.hpp"
#include <algorithm>
#include <cstdlib>
#include <limits>
#include <stdexcept>

namespace wi::flow {
namespace {
int estimate(Cell a,Cell b) {
    const int x=std::abs(a.x-b.x),y=std::abs(a.y-b.y);
    return 3*std::max(x,y)+std::min(x,y);
}
}

bool Passage::carryRoute(int who) {
    auto& s=*split_;
    auto& u=team_[who];
    if (u.bay>=0 || u.diverting || s.drained) return false;
    const int from=id(u.motion.to);
    const bool assigned=!u.exit.empty();
    auto route=std::move(u.exit);
    u.exit.clear();
    if (assigned) s.preferred[route.front()]=-1;
    else if (from==entry_ && taken_) {
        const int bay=places_.at(taken_-1);
        if (id(u.goal)!=rally_ || s.roads[bay] || s.solid[bay]>=0) return false;
        for (int k=bay;k!=entry_;k=parent_[k]) route.push_back(k);
    } else return false;
    if (id(u.goal)!=rally_ || s.roads[route.front()]) return false;
    Cell p=u.motion.to;
    for (auto it=route.rbegin();it!=route.rend();++it) {
        const Cell q=cell(*it);
        if (!east_.reachable[*it] || s.solid[*it]>=0) return false;
        if (p.x!=q.x && p.y!=q.y && (id(p)==entry_ ||
            s.solid[id({p.x,q.y})]>=0 || s.solid[id({q.x,p.y})]>=0)) return false;
        p=q;
    }
    s.destination=route.front();
    if (!reserve(who,route,true)) {
        s.destination=-1;
        return false;
    }
    s.solid[from]=-1;
    s.solid[s.destination]=who;
    u.exit=std::move(route);
    u.bay=s.destination;
    if (assigned) ++stats_.inherited;
    else ++stats_.continued;
    s.destination=-1;
    ++s.head;
    return true;
}

void Passage::startRoute(int who) {
    auto& s=*split_;
    const auto& u=team_[who];
    const int from=id(u.motion.to);
    s.origin=from;
    // A bystander only needs to open its aisle. Avoid sending it
    // through the middle of the departing group to reach a deep bay.
    const bool local=s.localParking && !s.reusing && from!=entry_;
    const bool yielding=local && s.yielding[who];
    const bool fanOut=from!=entry_ && s.work.size()+s.restarts.size()>=32;
    const int dx=u.motion.to.x-u.goal.x,dy=u.motion.to.y-u.goal.y;
    int best=std::numeric_limits<int>::max();
    for (int k:s.bays) {
        if (s.solid[k]>=0 || (!s.preferred.empty() && s.preferred[k]>=0)) continue;
        const auto p=cell(k);
        const int x=p.x-u.goal.x,y=p.y-u.goal.y;
        int score=x*x+y*y;
        if (yielding) {
            score+=(s.drained?16:8)*estimate(u.motion.to,p);
        } else if (fanOut) {
            const auto sign=[](int v){ return (v>0)-(v<0); };
            const int lane=s.drained?16:8,depth=s.drained?12:8;
            if (std::abs(dy)>=std::abs(dx)) score+=lane*std::abs(x-dx)+depth*sign(dy)*y;
            else score+=lane*std::abs(y-dy)+depth*sign(dx)*x;
        }
        // In a full lot, a nominally vacant bay may still have
        // through-traffic. Limit the bias to eight straight moves so
        // an older reservation cannot push parking arbitrarily far out.
        if (local && s.drained) {
            const auto eta=stats_.ticks+unsigned(estimate(u.motion.to,p));
            if (s.last[k]>=eta) score+=3*int(std::min(24u,s.last[k]-eta+1));
        }
        // A rolling handoff cannot rely on waiting at a junction.
        // Favor a free approach to the bay over crossing a later booking.
        if (u.diverting && s.last[k]>=stats_.ticks+estimate(cell(from),p)) score+=64;
        if (from==entry_ && !s.fallback.empty()) {
            // When a downstream booking would idle the gate, try a
            // nearby bay on the approach side. Prefer a free arrival
            // window but retain a connected route even in a full lot.
            const int travel=estimate(u.motion.to,p);
            const auto eta=stats_.ticks+unsigned(travel);
            score+=6*travel;
            if (s.last[k]>=eta) score+=int(std::min(96u,s.last[k]-eta+1))*4;
            if (k==s.fallback.front()) score+=32;
        }
        if (score<best) { best=score; s.destination=k; }
    }
    if (s.destination<0) throw std::logic_error("Insufficient accessible group parking");
    beginSearch(from);
    if (u.diverting && u.motion.from!=u.motion.to)
        s.searchTick+=unsigned(u.motion.duration-u.motion.part+1);
}

void Passage::beginSearch(int from) {
    auto& s=*split_;
    s.frontier={};
    s.searchTick=stats_.ticks;
    s.travel[from]=0;
    // The tree has settled every reachable cell. Later searches reset
    // only cells actually written, including an abandoned frontier.
    ++stats_.searches;
    stats_.resetCells+=unsigned(s.order.size());
    for (int k:s.order) s.cost[k]=std::numeric_limits<long long>::max();
    s.order.clear();
    s.order.push_back(from);
    s.cost[from]=0; s.parent[from]=from;
    const int h=estimate(cell(from),cell(s.destination));
    s.frontier.emplace(h,h,from);
}

// Extra filter for a rolling diversion. Travel is physical time, before
// any congestion penalties. A conflict here lets A* try a different
// edge instead of rejecting the entire route at the end of the search.
bool Passage::canSplice(int who,Cell a,Cell b,unsigned start,int duration) const {
    const auto& s=*split_;
    const auto free=[&](int k) {
        if (s.release[k]>start) return false;
        if (s.last[k]<start) return true;
        for (const auto& slot:s.calendar[k]) {
            if (slot.time<start || slot.time>=start+duration || slot.owner==who) continue;
            const traffic::Tick candidate{a,b,int(slot.time-start)+1,duration};
            if (!traffic::separated(candidate,slot.motion)) return false;
        }
        return true;
    };
    if (!free(id(a)) || !free(id(b))) return false;
    return a.x==b.x || a.y==b.y || (free(id({a.x,b.y})) && free(id({b.x,a.y})));
}

void Passage::retryDiversion(int who) {
    auto& s=*split_;
    // Keep the previous reservation intact, and let the other vehicles
    // try a junction before revisiting this one.
    s.frontier={};
    s.destination=-1;
    s.work.erase(s.work.begin()+s.head);
    s.restarts.push_back(who);
}

void Passage::bookRoute(int who) {
    auto& s=*split_;
    auto& u=team_[who];
    // A* uses the same three/four tick edge costs as the traffic model.
    // One settled cell is charged to the shared budget, even on resume.
    while (!s.frontier.empty()) {
        const auto [total,h,k]=s.frontier.top(); s.frontier.pop();
        if (s.cost[k]+h!=total) continue;
        ++stats_.nodes;
        const auto p=cell(k);
        if (k==s.destination) {
            const int origin=id(u.motion.to);
            std::vector<int> route;
            for (int at=k;at!=origin;at=s.parent[at]) route.push_back(at);
            if (!reserve(who,route)) {
                if (u.diverting) retryDiversion(who);
                else if (origin==entry_) startRoute(who);
                else beginSearch(origin);
                return;
            }
            if (u.diverting) {
                s.solid[u.bay]=-1;
                u.diverting=false;
                if (u.diversionOrder==serial_) ++stats_.diverted;
            } else s.solid[origin]=-1;
            s.solid[s.destination]=who;
            u.exit=std::move(route);
            u.bay=s.destination;
            s.destination=-1; s.frontier={}; ++s.head;
            return;
        }
        for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
            if (!x && !y) continue;
            const Cell q{p.x+x,p.y+y};
            if (!traffic::legal(grid_,p,q,false)) continue;
            const int next=id(q);
            if (!east_.reachable[next] || s.solid[next]>=0) continue;
            if (x && y && (k==entry_ || s.solid[id({p.x,q.y})]>=0 ||
                                      s.solid[id({q.x,p.y})]>=0)) continue;
            // Favor an open parallel lane over waiting behind a long
            // reservation. This affects route choice only. The exact
            // launch delay is checked against every overlapping motion.
            const auto arrival=s.searchTick+s.cost[k]+(x && y?4:3);
            const auto backlog=std::max(0LL,s.last[next]-arrival);
            // Restarting parked cars can cut across the feeder. Prefer
            // cells with no booking history in this split while the gate
            // is active. Never change the actual duration of a move.
            const bool crossing=s.reusing && !s.drained && id(u.motion.to)!=entry_ && s.last[next]!=0;
            // Rolling diversions check actual passing times below. Apply
            // only a light history bias instead of counting backlog twice.
            const auto penalty=u.diverting ? (crossing?4LL:0LL)
                : std::min(24LL,(backlog+1)/2)+(crossing?12:0);
            auto cost=arrival-s.searchTick+penalty;
            const int duration=x && y?4:3;
            if (s.localParking && !s.reusing && s.origin!=entry_) {
                // Compare actual swept occupancy at the projected tick,
                // not the last time anyone will use the cell. A conflict
                // costs one diagonal move for ranking, never for motion.
                cost=s.cost[k]+duration;
                if (cost>=s.cost[next]) continue;
                if (!canSplice(who,p,q,s.searchTick+s.travel[k],duration)) cost+=4;
            }
            if (!s.fallback.empty()) {
                if (s.origin==entry_) {
                    // Bias the second route away from actual conflicts at
                    // physical arrival times. A penalty never removes the
                    // only path and reserve() still checks the full motion.
                    cost=s.cost[k]+duration;
                    if (cost>=s.cost[next]) continue;
                    if (!canSplice(who,p,q,s.searchTick+s.travel[k],duration)) cost+=12;
                } else {
                    const auto eta=s.searchTick+estimate(cell(s.origin),q);
                    if (s.last[next]>=eta) cost+=4;
                }
            }
            if (cost>=s.cost[next]) continue;
            if (u.diverting && !u.exit.empty() &&
                !canSplice(who,p,q,s.searchTick+s.travel[k],duration)) continue;
            s.travel[next]=s.travel[k]+duration;
            if (s.cost[next]==std::numeric_limits<long long>::max()) s.order.push_back(next);
            s.cost[next]=cost;
            s.parent[next]=k;
            const int remaining=estimate(q,cell(s.destination));
            s.frontier.emplace(cost+remaining,remaining,next);
        }
        return;
    }
    if (u.diverting && !u.exit.empty()) {
        retryDiversion(who);
        return;
    }
    throw std::logic_error("Disconnected group route");
}

bool Passage::reserve(int who,std::vector<int>& route,bool previous) {
    auto& s=*split_;
    auto& u=team_[who];
    // The current edge is immutable. On its final tick the earliest
    // possible departure on the next edge is still one tick away.
    const auto& edge=u.motion;
    const auto now=stats_.ticks+(edge.from==edge.to?0u:unsigned(edge.duration-edge.part+1));
    // Only intersecting unit-edge boxes can violate one cell of clearance.
    // Record conflicting launch offsets once, instead of repeatedly trying
    // whole paths. A parked endpoint remains blocked by the solid table.
    const auto visit=[&](const traffic::Tick& m,auto fn) {
        fn(id(m.from)); fn(id(m.to));
        if (m.from.x!=m.to.x && m.from.y!=m.to.y) {
            fn(id({m.from.x,m.to.y})); fn(id({m.to.x,m.from.y}));
        }
    };
    const auto expandPath=[&](const std::vector<int>& cells) {
        std::vector<traffic::Tick> path;
        auto a=u.motion.to;
        for (auto it=cells.rbegin();it!=cells.rend();++it) {
            const auto b=cell(*it);
            const int ticks=a.x!=b.x && a.y!=b.y?4:3;
            for (int t=1;t<=ticks;++t) path.push_back({a,b,t,ticks});
            a=b;
        }
        return path;
    };
    const auto earliest=[&](const std::vector<traffic::Tick>& path,int bay) {
        std::vector<unsigned char> forbidden;
        unsigned launch=now;
        for (unsigned i=0;i<path.size();++i) {
            const auto& m=path[i];
            visit(m,[&](int k) {
                if (s.release[k]>launch+i) launch=s.release[k]-i;
                if (s.last[k]<now+i) return;
                for (const auto& slot:s.calendar[k]) {
                    if (slot.time<now+i || slot.owner==who || traffic::separated(m,slot.motion)) continue;
                    const auto offset=slot.time-now-i;
                    if (offset>=forbidden.size()) forbidden.resize(offset+1);
                    forbidden[offset]=1;
                }
            });
        }
        const unsigned end=s.last[bay]+1;
        if (end>launch+path.size()) launch=end-unsigned(path.size());
        while (launch-now<forbidden.size() && forbidden[launch-now]) ++launch;
        return launch;
    };
    auto path=expandPath(route);
    auto launch=earliest(path,s.destination);
    // Accept a delay of at most one axial move for the old gate route.
    if (previous && id(edge.to)==entry_ && launch>now+3) return false;
    // Four axial travel intervals are just under a second in P2.
    // Ignore short gaps to keep a flowing column on its original plan.
    constexpr unsigned fourMoves=4*3;
    const bool gateJam=s.denseHandoff && !previous && id(edge.to)==entry_ &&
                       launch-now>fourMoves;
    if (!s.fallback.empty()) {
        // Time may have advanced during the second search. Re-evaluate
        // both candidates against the same calendar and departure tick.
        auto original=expandPath(s.fallback);
        const auto prior=earliest(original,s.fallback.front());
        if (launch>=prior || launch+path.size()>prior+original.size()) {
            s.destination=s.fallback.front();
            route.swap(s.fallback);
            path.swap(original);
            launch=prior;
        } else if (id(edge.to)==entry_) {
            ++stats_.gateChanges;
        }
        s.fallback.clear();
    } else if (gateJam ||
               (s.drained && !u.diverting && s.work.size()>=32 && launch>now+96)) {
        // At most one alternative under the same tick budget. Keep the
        // first path until the replacement wins on departure and arrival.
        if (gateJam) ++stats_.gateTrials;
        s.fallback=std::move(route);
        return false;
    }
    if (u.diverting) {
        // An intermediate cell was never reserved for a stop. Either
        // splice at full speed or follow the old booking and try later.
        // Waiting is safe at the exclusively held original bay.
        if (launch!=now && !u.exit.empty()) return false;
        auto from=u.motion.to;
        for (auto it=u.exit.rbegin();it!=u.exit.rend();++it) {
            const auto to=cell(*it);
            visit({from,to,1,1},[&](int k) {
                auto& slots=s.calendar[k];
                if (!std::erase_if(slots,[&](const Split::Slot& t) {
                    return t.owner==who && t.time>=now;
                })) return;
                s.last[k]=0;
                for (const auto& t:slots) s.last[k]=std::max(s.last[k],t.time);
            });
            from=to;
        }
    }
    u.launch=launch;
    auto& released=s.release[id(u.motion.to)];
    released=std::max(released,launch);
    for (unsigned i=0;i<path.size();++i) {
        visit(path[i],[&](int k) {
            if (s.last[k]<stats_.ticks) s.calendar[k].clear();
            s.calendar[k].push_back({launch+i,path[i],who});
            s.last[k]=std::max(s.last[k],launch+i);
        });
    }
    return true;
}
} // namespace wi::flow
