#include "wi/road_trial.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace wi;
using namespace wi::p3;
void check(bool ok,const char* why) {
    if (!ok) throw std::logic_error(why);
}
bool nearby(Cell p,Cell q) {
    const int x=p.x-q.x,y=p.y-q.y;
    return x*x+y*y<=rallyRadius*rallyRadius;
}

void run(const Grid& map) {
    const auto setup=roster(Trial::combined);
    Crossing control(map,setup),game(map,setup);
    RoadPlan a(RoadPlan::Mode::scheduled),b(RoadPlan::Mode::scheduled);
    Roster all,east,west,subset;
    all.set();
    for (unsigned i=0;i<count;++i) {
        if (i<setup.east && i%3==0) east.set(i);
        if (i>=setup.east && i%2==0) west.set(i);
        if (east[i] && i%2==0) subset.set(i);
    }
    constexpr Cell first{82,31},second{116,50},other{44,109};
    check(game.rally({},first).status==RallyStatus::empty,"Empty order");
    for (Cell bad:{Cell{-1,28},Cell{116,128},Cell{127,30},entry(0),exitCell(1),Cell{64,64}})
        check(game.rally(all,bad).status==RallyStatus::invalid,"Invalid ground");
    check(game.rally(west,first).status==RallyStatus::wrongSide,"Opposite bank");
    check(game.rally(east|west,first).accepted==east,"Mixed selection");
    const auto saved=game.rallies().front().reserved;
    check(game.rally(east,first).accepted==east && game.rallies().size()==1 &&
          game.rallies()[0].reserved==saved,"Repeat order changed bays");
    check(game.rally(all,{98,44}).status==RallyStatus::noRoom &&
          game.rallies().size()==1 && game.rallies()[0].members==east &&
          game.rallies()[0].reserved==saved,"Failed order was not atomic");
    check(game.rally(west,other).accepted==west,"Delayed vehicles");
    check(game.rally(subset,second).accepted==subset,"Overlapping replacement");
    check(game.rallies()[0].members==(east&~subset) && game.rallies()[1].members==west,
          "Unselected group lost its order");

    const auto index=[&](Cell p){return p.y*map.width()+p.x;};
    std::vector<int> cells(map.width()*map.height()),link(count);
    std::array<Cell,count> expected{};
    for (unsigned i=0;i<count;++i) expected[i]=west[i]?other:subset[i]?second:first;
    unsigned moves=0,late=0;
    for (unsigned t=1;t<=10000 && !(game.complete() && control.complete());++t) {
        if (t==1100) {
            // Include both admitted and pending cars. Place this new plan
            // beside the existing one while the first vehicles are parked.
            Roster pending;
            for (unsigned i=0;i<count;++i) if (east[i] && !game.members()[i].assigned) {
                pending.set(i);
                expected[i]={83,21};
            }
            late=unsigned(pending.count());
            check(late && late<east.count() && game.rally(east,{83,21}).accepted==pending,
                  "Mid-run replacement changed an admitted vehicle");
        }
        const bool open=t<690 || t>=810;
        control.tick(open); a.apply(control);
        game.tick(open); b.apply(game);
        std::fill(cells.begin(),cells.end(),-1);
        for (unsigned i=0;i<count;++i) {
            const auto& u=game.members()[i];
            const auto& ref=control.members()[i];
            const auto& m=u.motion;
            check(u.assigned==ref.assigned && u.passed==ref.passed,"Gate timing changed");
            if (!east[i] && !west[i]) {
                check(u.goal==ref.goal && (u.arrived || m==ref.motion) && u.arrived==ref.arrived,
                      "Unselected goal, route or arrival changed");
            } else if (u.assigned) {
                check(u.goal!=ref.goal && nearby(u.goal,expected[i]),"Wrong rally placement");
                if (u.passed && m.from!=m.to && m.part==1) ++moves;
            }
            for (int y=std::max(0,m.from.y-2);y<=std::min(map.height()-1,m.from.y+2);++y)
                for (int x=std::max(0,m.from.x-2);x<=std::min(map.width()-1,m.from.x+2);++x)
                    for (int j=cells[index({x,y})];j>=0;j=link[j])
                        check(traffic::separated(m,game.members()[j].motion),"Swept collision");
            link[i]=cells[index(m.from)]; cells[index(m.from)]=int(i);
        }
    }
    check(control.complete() && game.complete() && moves>0,"Did not drive to completion");
    std::fill(cells.begin(),cells.end(),-1);
    for (const auto& u:game.members()) {
        check(u.arrived && u.motion.to==u.goal && cells[index(u.goal)]<0,"Parking conflict");
        cells[index(u.goal)]=1;
    }
    for (const auto& plan:game.rallies()) check(plan.reserved.empty(),"Leaked pending bay");
    check(game.rally(all,first).status==RallyStatus::committed,"Parked cars moved");
    std::cout<<"P3 rally: changed="<<(east|west).count()<<" unchanged="<<(~(east|west)).count()
             <<" reordered="<<late<<" steps="<<moves<<" parked=500 gate_matches=500 finish="
             <<game.stats().ticks<<" control="<<control.stats().ticks<<'\n';
}
} // namespace
int main(int argc,char** argv) {
    try {
        check(argc==2,"Missing map");
        std::ifstream file(argv[1]);
        run(wi::Grid(file));
    } catch (const std::exception& ex) {
        std::cerr<<"Rally test error: "<<ex.what()<<'\n';
        return 1;
    }
}
