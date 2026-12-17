#include "wi/depot.hpp"
#include "wi/fleet.hpp"
#include <limits>

namespace wi::depot {
atlas::Terrain site() {
    atlas::Terrain field(std::vector<std::string>(16,std::string(30,'.')));
    for (int p=0;p<2;++p) {
        const auto d=dock(p);
        for (int x=d.x+1;x<=d.x+2;++x)
            for (int y=d.y-1;y<=d.y+1;++y) field.edit(x,y,true);
    }
    for (int y:{0,1,2,8,9,10,14,15}) field.edit(10,y,true);
    for (int x:{22,23,24,25}) field.edit(x,5,true);
    return field;
}

bool Depot::advance(int i) {
    using namespace atlas;
    auto& a=trucks[i];
    const auto goal=target(i);
    auto field=site();
    // Truck access ends at the fenced factory district. The stock T04.1
    // sites continue to use the full map.
    if (industrial) {
        for (int y=0;y<16;++y) for (int x=0;x<30;++x)
            if (y>=11 || (x>=20 && y>=6)) field.edit(x,y,true);
    }
    auto block=[&](Cell c) {
        if (c!=a.at) field.edit(c.x,c.y,true);
    };
    for (int p=0;p<sites;++p) {
        if (plants[p].owner!=i) {
            block(dock(p));
            block(exitPad(p));
        }
    }
    for (int k=0;k<count;++k) if (k!=i) {
        block(trucks[k].at);
        block(trucks[k].next);
    }
    if (!field.open(goal.x,goal.y)) return false;

    // Reuse the T03 miner envelope, swept pair check and shortest-path planner.
    // Only the next 12 ticks are committed. Score each valid neighbouring
    // centre with the entire remaining route, including bends around the yard.
    Body legPlan{pixel(a.at),pixel(a.at),Kind::miner,0};
    const int radius=legPlan.radius();
    Navigator planner(field,radius);
    double best=std::numeric_limits<double>::infinity();
    for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
        Cell step{a.at.x+dx,a.at.y+dy};
        if (step==a.at || !field.open(step.x,step.y)) continue;
        legPlan.end=pixel(step);
        if (!field.clear(legPlan.start,legPlan.end,radius)) continue;
        bool safe=true;
        for (int k=0;k<count;++k) if (k!=i) {
            const auto& other=trucks[k];
            if (!safePair(legPlan,Body{pixel(other.at),pixel(other.next),Kind::miner,0})) safe=false;
        }
        if (!safe) continue;
        auto route=planner.plan(legPlan.end,pixel(goal));
        if (!route.found()) continue;
        double cost=length(legPlan.start,legPlan.end);
        for (std::size_t j=1;j<route.path.size();++j) cost+=length(route.path[j-1],route.path[j]);
        if (cost<best) {
            best=cost;
            a.next=step;
        }
    }
    return a.moving();
}
}
