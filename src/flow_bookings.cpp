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

void Passage::startRoute(int who) {
    auto& s=*split_;
    const auto& u=team_[who];
    const int from=id(u.motion.to);
    s.searchTick=stats_.ticks;
    // Balance lateral alignment and depth in a parked block. Keep
    // the original scoring while the entry queue is still feeding.
    const bool fanOut=from!=entry_ && s.work.size()+s.restarts.size()>=32;
    const int dx=u.motion.to.x-u.goal.x,dy=u.motion.to.y-u.goal.y;
    int best=std::numeric_limits<int>::max();
    for (int k:s.bays) {
        if (s.solid[k]>=0) continue;
        const auto p=cell(k);
        const int x=p.x-u.goal.x,y=p.y-u.goal.y;
        int score=x*x+y*y;
        if (fanOut) {
            const auto sign=[](int v){ return (v>0)-(v<0); };
            const int lane=s.drained?16:8,depth=s.drained?12:8;
            if (std::abs(dy)>=std::abs(dx)) score+=lane*std::abs(x-dx)+depth*sign(dy)*y;
            else score+=lane*std::abs(y-dy)+depth*sign(dx)*x;
        }
        if (score<best) { best=score; s.destination=k; }
    }
    if (s.destination<0) throw std::logic_error("Insufficient accessible group parking");
    std::fill(s.cost.begin(),s.cost.end(),std::numeric_limits<long long>::max());
    s.cost[from]=0; s.parent[from]=from;
    const int h=estimate(cell(from),cell(s.destination));
    s.frontier.emplace(h,h,from);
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
            for (int at=k;at!=origin;at=s.parent[at]) u.exit.push_back(at);
            std::vector<traffic::Tick> path;
            auto a=u.motion.to;
            for (auto it=u.exit.rbegin();it!=u.exit.rend();++it) {
                const auto b=cell(*it);
                const int ticks=a.x!=b.x && a.y!=b.y?4:3;
                for (int t=1;t<=ticks;++t) path.push_back({a,b,t,ticks});
                a=b;
            }
            reserve(who,path);
            s.solid[origin]=-1; s.solid[k]=who;
            u.bay=k;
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
            const auto cost=arrival-s.searchTick+std::min(24LL,(backlog+1)/2)+(crossing?12:0);
            if (cost>=s.cost[next]) continue;
            s.cost[next]=cost;
            s.parent[next]=k;
            const int remaining=estimate(q,cell(s.destination));
            s.frontier.emplace(cost+remaining,remaining,next);
        }
        return;
    }
    throw std::logic_error("Disconnected group route");
}

void Passage::reserve(int who,const std::vector<traffic::Tick>& path) {
    auto& s=*split_;
    auto& u=team_[who];
    const auto now=stats_.ticks;
    // Only intersecting unit-edge boxes can violate one cell of clearance.
    // Record conflicting launch offsets once, instead of repeatedly trying
    // whole paths. A parked endpoint remains blocked by the solid table.
    const auto visit=[&](const traffic::Tick& m,auto fn) {
        fn(id(m.from)); fn(id(m.to));
        if (m.from.x!=m.to.x && m.from.y!=m.to.y) {
            fn(id({m.from.x,m.to.y})); fn(id({m.to.x,m.from.y}));
        }
    };
    std::vector<unsigned char> forbidden;
    unsigned launch=now;
    for (unsigned i=0;i<path.size();++i) {
        const auto& m=path[i];
        visit(m,[&](int k) {
            if (s.release[k]>launch+i) launch=s.release[k]-i;
            if (s.last[k]<now+i) return;
            for (const auto& slot:s.calendar[k]) {
                if (slot.time<now+i || traffic::separated(m,slot.motion)) continue;
                const auto offset=slot.time-now-i;
                if (offset>=forbidden.size()) forbidden.resize(offset+1);
                forbidden[offset]=1;
            }
        });
    }
    const unsigned end=s.last[s.destination]+1;
    if (end>launch+path.size()) launch=end-unsigned(path.size());
    while (launch-now<forbidden.size() && forbidden[launch-now]) ++launch;
    u.launch=launch;
    s.release[id(u.motion.to)]=launch;
    for (unsigned i=0;i<path.size();++i) {
        visit(path[i],[&](int k) {
            if (s.last[k]<now) s.calendar[k].clear();
            s.calendar[k].push_back({launch+i,path[i]});
            s.last[k]=std::max(s.last[k],launch+i);
        });
    }
}
} // namespace wi::flow
