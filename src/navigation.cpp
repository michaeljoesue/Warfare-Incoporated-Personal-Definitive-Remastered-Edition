#include "wi/traffic.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <tuple>

namespace wi::traffic {
bool legal(const Grid& grid,Cell a,Cell b,bool closed) {
    const auto clear = [&](Cell c) { return (!closed || c!=gate) && grid.passable(c); };
    if (!clear(a) || !clear(b) || std::abs(a.x-b.x)>1 || std::abs(a.y-b.y)>1) return false;
    if (a.x!=b.x && a.y!=b.y)
        return clear({a.x,b.y}) && clear({b.x,a.y});
    return true;
}

// With 3 ticks per axial move and 4 per diagonal, endpoints of every
// simulation tick are integral in twelfths of a cell. Check the exact
// minimum distance over the whole interval, including swaps and X crossings.
bool separated(const Tick& a,const Tick& b) {
    auto at = [](const Tick& p,int side) {
        const int k = (p.part-1+side)*12/p.duration;
        return Cell{12*p.from.x+k*(p.to.x-p.from.x),12*p.from.y+k*(p.to.y-p.from.y)};
    };
    auto delta = [&](int side) {
        const auto p = at(a,side), q = at(b,side);
        return Cell{p.x-q.x,p.y-q.y};
    };
    const auto start = delta(0), end = delta(1);
    const int dx=end.x-start.x, dy=end.y-start.y;
    const int d0=start.x*start.x+start.y*start.y;
    const int d1=end.x*end.x+end.y*end.y;
    if (d0<144 || d1<144) return false;
    const int speed2 = dx*dx+dy*dy;
    const int dot = -(start.x*dx+start.y*dy);
    return dot<=0 || dot>=speed2 || (d0-144)*speed2 >= dot*dot;
}

std::vector<int> travelCosts(const Grid& grid,Cell from,bool closed) {
    const int w=grid.width(), n=w*grid.height();
    std::vector<int> cost(n,std::numeric_limits<int>::max());
    using Entry = std::pair<int,int>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> open;
    if (!legal(grid,from,from,closed)) return cost;
    const int first=from.y*w+from.x;
    cost[first]=0;
    open.emplace(0,first);
    while (!open.empty()) {
        auto [g,id]=open.top(); open.pop();
        if (g!=cost[id]) continue;
        const Cell p{id%w,id/w};
        for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
            const Cell c{p.x+x,p.y+y};
            if ((!x && !y) || !legal(grid,p,c,closed)) continue;
            const int next=c.y*w+c.x, price=g+(x && y?14:10);
            if (price>=cost[next]) continue;
            cost[next]=price;
            open.emplace(price,next);
        }
    }
    return cost;
}

std::optional<Cell> resolve(const Grid& grid,Cell from,Cell target,
                            const std::vector<Cell>& taken) {
    if (!grid.passable(from) || !grid.passable(target)) return {};
    const int w=grid.width();
    const auto cost=travelCosts(grid,from,false);
    std::optional<std::tuple<int,int,int>> best;
    for (int id=0;id<w*grid.height();++id) {
        const int g=cost[id];
        if (g==std::numeric_limits<int>::max()) continue;
        const Cell p{id%w,id/w};
        if (std::find(taken.begin(),taken.end(),p)==taken.end()) {
            if (p==target) return p;
            const int dx=p.x-target.x, dy=p.y-target.y;
            const auto key=std::tuple{dx*dx+dy*dy,g,id};
            if (!best || key<*best) best=key;
        }
    }
    if (!best) return {};
    const int id=std::get<2>(*best);
    return Cell{id%w,id/w};
}
} // namespace wi::traffic
