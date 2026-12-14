#include "wi/traffic.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>

namespace {
using namespace wi;
using namespace wi::traffic;
constexpr Cells west{{{4,5},{7,5},{4,10},{7,10}}};
constexpr Cells sides{{{4,5},{7,10},{22,5},{23,11}}};

void expect(bool value,const char* reason) {
    if (!value) { std::cerr << "FAIL " << reason << '\n'; std::exit(1); }
}
void inspect(const Grid& map,const Fleet& fleet) {
    for (unsigned i=0;i<size;++i) {
        const auto a=fleet.lane(i).current;
        expect(legal(map,a.from,a.to,fleet.closed()),"Corner or closed gate");
        for (unsigned j=0;j<i;++j) {
            expect(separated(a,fleet.lane(j).current),"Swept collision");
            for (int f=0;f<=8;++f) {
                const auto p=fleet.pose(i,f/8.0,true).center;
                const auto q=fleet.pose(j,f/8.0,true).center;
                expect(std::hypot(p.x-q.x,p.y-q.y)>=0.82,"Visual clearance");
            }
        }
    }
}
void drain(const Grid& map,Fleet& fleet) {
    for (int i=0;i<250 && fleet.state()==State::moving;++i) {
        fleet.tick(); inspect(map,fleet);
    }
    expect(fleet.state()==State::ready,"Stuck or incomplete");
}
void flow(const Grid& map,bool crossing) {
    Fleet a(map,crossing?sides:west);
    if (crossing) expect(a.crossing(),"Opposing routes");
    else expect(a.order(15,{24,5})==Result::accepted,"Convoy");
    auto b=a;
    const auto planned=a.expansions();
    Cells goals{};
    for (unsigned i=0;i<size;++i) goals[i]=a.lane(i).orders.back();
    unsigned passed=0;
    int elapsed=0,diagonal=0,waits=0;
    double turn=0;
    for (;elapsed<250 && a.state()==State::moving;++elapsed) {
        a.tick();
        b.tick();
        inspect(map,a);
        auto braking=a;
        braking.stop(15);
        for (int t=0;t<4;++t) { braking.tick(); inspect(map,braking); }
        expect(braking.state()==State::ready,"Emergency stop still moving");
        for (unsigned i=0;i<size;++i) {
            const auto& l=a.lane(i);
            const auto p=a.pose(i,0.95,true).center;
            const auto q=b.pose(i,0.95,false).center;
            turn=std::max(turn,std::hypot(p.x-q.x,p.y-q.y));
            expect(l==b.lane(i),"Curves mutated simulation");
            if (l.current.to==gate) passed |= 1u<<i;
            if (l.current.duration==4 && l.current.part==1) ++diagonal;
            if (l.wait) ++waits;
        }
    }
    expect(a.state()==State::ready && passed==15 && diagonal>0,"Gate progress");
    std::set<int> parked;
    for (unsigned i=0;i<size;++i) {
        const Cell end=a.lane(i).current.to;
        expect(end==goals[i],"Lost target");
        parked.insert(end.y*30+end.x);
    }
    expect(parked.size()==4,"Shared parking");
    std::cout << (crossing?"Opposing":"Convoy") << ": ticks=" << elapsed
              << " expansions=" << planned << " waits=" << waits << " diagonals=" << diagonal
              << " max curve offset=" << turn << '\n';
}
void barrier(const Grid& map) {
    Fleet fleet(map,west);
    expect(fleet.order(15,{24,5})==Result::accepted,"Before closure");
    for (int n=0;n<8;++n) fleet.tick();
    expect(fleet.toggleGate() && fleet.closed(),"Close gate");
    for (int i=0;i<30;++i) { fleet.tick(); inspect(map,fleet); }
    expect(fleet.state()==State::held && !fleet.lane(3).orders.empty(),"Hold and keep order");
    expect(fleet.toggleGate(),"Reopen");
    bool challenged=false;
    for (int i=0;i<250 && fleet.state()==State::moving;++i) {
        fleet.tick(); inspect(map,fleet);
        if (!challenged && fleet.lane(0).current.to==gate) {
            expect(!fleet.toggleGate() && !fleet.closed(),"Gate crushed a vehicle");
            challenged=true;
        }
    }
    expect(challenged && fleet.state()==State::ready,"Resume failed");
}
void queue(const Grid& map) {
    Fleet fleet(map,west);
    expect(fleet.order(1,{22,5})==Result::accepted,"First leg");
    fleet.tick();
    const auto committed=fleet.lane(0).current;
    expect(fleet.order(1,{23,11},true)==Result::accepted,"Append");
    expect(fleet.lane(0).orders.size()==2,"Replaced queued target");
    expect(fleet.lane(0).current==committed,"Mid-edge teleport");
    const auto before=fleet.lane(0);
    expect(fleet.order(1,{-1,0})==Result::outside && fleet.lane(0)==before,"Outside");
    expect(fleet.order(1,{14,7})==Result::blocked && fleet.lane(0)==before,"Wall");
    expect(fleet.order(1,{5,9})==Result::accepted && fleet.lane(0).orders.size()==1,"Replace");
    fleet.stop(1);
    drain(map,fleet);
    expect(fleet.lane(0).current.to==committed.to,"Stop interrupted committed edge");
    expect(fleet.order(1,{6,6})==Result::accepted,"Resume after stop");
    drain(map,fleet);
    expect(fleet.lane(0).current.to==Cell{6,6},"Destination");
}
void replay(const Grid& map) {
    // Repeat the same changing orders from scratch. This also exercises
    // replanning between the ticks of diagonal moves and on a closed gate.
    Fleet one(map,west),two(map,west);
    unsigned seed=0x8424abcdu;
    const auto roll=[&]() { seed=seed*1664525u+1013904223u; return seed>>8; };
    unsigned accepted=0,limited=0;
    for (int n=0;n<840;++n) {
        if (n%83==0) expect(one.toggleGate()==two.toggleGate(),"Gate replay drift");
        if (n%47==0) {
            const unsigned mask=1u<<(roll()%4);
            one.stop(mask); two.stop(mask);
        }
        if (n%11==0) {
            const unsigned mask=1+roll()%15;
            const bool append=roll()%4==0;
            Cell goal{int(roll()%30),int(roll()%17)};
            const auto before=one;
            const auto result=one.order(mask,goal,append);
            expect(result==two.order(mask,goal,append),"Replan drift");
            if (result==Result::accepted) ++accepted;
            if (result==Result::blocked || result==Result::unreachable) {
                for (unsigned i=0;i<size;++i)
                    expect(before.lane(i)==one.lane(i),"Rejected order replaced an existing route");
            }
            if (result==Result::unreachable) {
                ++limited;
                for (unsigned i=0;i<size;++i) {
                    const auto& lane=before.lane(i);
                    const auto& m=lane.current;
                    std::cout << "Fixture " << n << " #" << i << " "
                              << m.from.x << ',' << m.from.y << " -> " << m.to.x << ',' << m.to.y
                              << " part=" << m.part << "/" << m.duration << " wait=" << lane.wait;
                    for (Cell goalCell:lane.orders) std::cout<<" ["<<goalCell.x<<","<<goalCell.y<<"]";
                    std::cout << '\n';
                }
                std::cout << "Unplanned: tick=" << n << " mask=" << mask
                          << " goal=" << goal.x << ',' << goal.y << " append=" << append
                          << " closed=" << one.closed() << " expansions=" << one.expansions()
                          << " routes preserved\n";
            }
        }
        one.tick(); two.tick();
        inspect(map,one);
        for (unsigned i=0;i<size;++i)
            expect(one.lane(i)==two.lane(i),"Replay divergence");
    }
    expect(accepted>=20,"Not enough valid replay samples");
    std::cout << "Traffic replay: 840 ticks, accepted=" << accepted << " unplanned=" << limited << '\n';
}
void corners(const Grid& map,const Grid& canyon) {
    expect(!legal(map,{13,8},{14,9},false),"Wall cut");
    expect(!legal(map,{13,9},{14,8},false),"Diagonal corner cut");
    expect(legal(map,{4,5},{5,6},false),"Clear diagonal");
    expect(!separated({{0,0},{1,1},2,4},{{1,0},{0,1},2,4}),"Crossing undetected");
    expect(!separated({{0,0},{1,0},2,3},{{1,0},{0,0},2,3}),"Swap undetected");
    expect(separated({{0,0},{1,0},2,3},{{1,0},{2,0},2,3}),"Following");
    const auto nearCell=resolve(canyon,canyon.start(),{23,11},{});
    expect(nearCell && *nearCell!=Cell{23,11} &&
           !canyon.path(canyon.start(),*nearCell).empty(),"D01 isolated fallback");
    expect(!resolve(canyon,canyon.start(),{10,7},{}),"D01 wall");
    expect(!resolve(canyon,canyon.start(),{30,17},{}),"D01 boundary");
    std::cout << "D01 fallback=" << nearCell->x << "," << nearCell->y << '\n';
}
} // namespace
int main(int argc,char** argv) {
    if (argc!=3) return 2;
    std::ifstream source(argv[1]), other(argv[2]);
    const wi::Grid map(source),canyon(other);
    corners(map,canyon);
    flow(map,false);
    flow(map,true);
    barrier(map);
    queue(map);
    replay(map);
    std::cout << "T03.1 traffic tests passed\n";
}
