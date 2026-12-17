#include "wi/relay.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace {
using namespace wi;
using namespace wi::traffic;

void check(bool ok,const char* reason) {
    if (!ok) { std::cerr<<"FAIL "<<reason<<'\n'; std::exit(1); }
}
void safe(const Fleet& f,const Grid& map) {
    for (unsigned i=0;i<f.count();++i) {
        const auto m=f.lane(i).current;
        check(legal(map,m.from,m.to,f.closed()),"Wall or closed gate");
        for (unsigned j=0;j<i;++j) {
            check(separated(m,f.lane(j).current),"Swept collision");
            for (double t:{0.,0.25,0.5,0.75,1.}) {
                const auto p=f.pose(i,t,true).center;
                const auto q=f.pose(j,t,true).center;
                check(std::hypot(p.x-q.x,p.y-q.y)>=0.82,"Drawing clearance");
            }
        }
    }
}
void identical(const Fleet& f,const Fleet& ref,unsigned changed) {
    for (unsigned i=0;i<f.count();++i) if (!(changed & (1u<<i))) {
        check(f.lane(i)==ref.lane(i),"Unrelated reservation drift");
        const auto p=f.pose(i,.375,true),q=ref.pose(i,.375,true);
        check(p.center.x==q.center.x && p.center.y==q.center.y && p.degrees==q.degrees,
              "Unrelated pose drift");
    }
}
void start(Dispatch& d,unsigned moves) {
    check(d.crossing(),"Exchange refused");
    for (unsigned n=0;n<moves+1;++n) d.tick();
    check(!d.pending() && !d.failed(),"Exchange setup failed");
}

bool compare(const Grid& map,unsigned changes,unsigned moves,unsigned budget) {
    Dispatch d(map,relay::sides);
    start(d,moves);
    auto ref=d.fleet();
    check(d.order(changes,{23,11})==Result::accepted,"Local order rejected");
    check(d.rolling() && d.affected()==changes,"Local mask");
    unsigned waits=0,tick=moves,moved=0,last=0,arrived=0;
    for (;tick<320 && (d.pending() || ref.state()==State::moving ||
                         d.fleet().state()==State::moving);) {
        ++tick;
        d.tick(budget);
        ref.tick();
        check(d.lastSlice()<=budget && d.expanded()<=searchBudget,"Budget overflow");
        safe(d.fleet(),map);
        identical(d.fleet(),ref,changes);
        if (!arrived && !d.pending() && d.fleet().state()==State::ready) arrived=tick;
        bool motion=false;
        for (unsigned i=0;i<convoy;++i) if (!(changes & (1u<<i))) {
            const auto& c=ref.lane(i).current;
            if (c.from!=c.to) { last=tick; motion=true; }
        }
        if (d.pending()) {
            ++waits;
            moved+=motion;
            identical(d.fleet(),ref,0);
        }
    }
    const auto first=static_cast<unsigned>(std::countr_zero(changes));
    const bool ok=!d.failed() && d.fleet().state()==State::ready &&
                  d.fleet().lane(first).current.to==Cell{23,11};
    std::cout<<"T03.4 exchange mask="<<changes<<" after="<<moves<<" budget="<<budget
             <<" waits="<<waits<<" moving="<<moved<<" retries="<<d.retries()
             <<" total="<<d.expanded()<<" last_other="<<last<<" end="<<tick<<" arrival="<<arrived<<" success="<<ok<<'\n';
    check(ok && arrived,"Diversion did not reach assigned target");
    if (changes==0xe00u && moves==18)
        check(waits==12 && moved==waits && last==85 && arrived==85 && tick==104,"Split timing regression");
    return waits && moved;
}
void replaceDuringProjection(const Grid& map) {
    Dispatch d(map,relay::sides);
    start(d,18);
    auto ref=d.fleet();
    constexpr unsigned changed=0xe00;
    check(d.order(changed,{23,11})==Result::accepted,"Original diversion");
    for (int i=0;i<2;++i) { d.tick(256); ref.tick(); }
    const auto id=d.serial();
    check(d.pending() && d.retries()>0 && d.order(changed,{14,7})==Result::blocked &&
          d.serial()==id,"Invalid target replaced an in-flight request");
    check(d.order(changed,{24,5})==Result::accepted && d.serial()==id+1,"Replacement");
    for (int i=0;i<160;++i) {
        d.tick(256); ref.tick();
        safe(d.fleet(),map);
        identical(d.fleet(),ref,changed);
    }
    check(!d.failed() && !d.pending() && d.fleet().lane(9).current.to==Cell{24,5},
          "Superseded destination revived");
}
void appendDuringMotion(const Grid& map) {
    const std::array<Cell,3> starts{{{3,4},{3,9},{3,13}}};
    Dispatch d(map,starts);
    check(d.order(1,{7,4})==Result::accepted && d.order(2,{9,9})==Result::accepted &&
          d.order(4,{9,13})==Result::accepted,"Parallel starts");
    d.tick();
    auto ref=d.fleet();
    check(d.order(1,{7,1},true)==Result::accepted,"Append pending stop");
    bool passed=false;
    for (int n=0;n<100;++n) {
        d.tick(1); ref.tick();
        safe(d.fleet(),map); identical(d.fleet(),ref,1);
        const auto m=d.fleet().lane(0).current;
        if (m.to==Cell{7,4} && m.part==m.duration) passed=true;
        if (m.to.y<4) check(passed,"Skipped earlier waypoint");
    }
    check(!d.failed() && passed && d.fleet().lane(0).current.to==Cell{7,1},"Append was lost");
}
void gateInterrupt(const Grid& map) {
    Dispatch d(map,relay::sides);
    start(d,8);
    check(d.order(0xe00,{23,11})==Result::accepted,"Before gate");
    d.tick(256);
    check(d.rolling() && d.toggleGate() && !d.rolling(),"Gate did not invalidate projection");
    for (int i=0;i<80;++i) {
        d.tick();
        safe(d.fleet(),map);
        for (unsigned j=0;j<convoy;++j)
            check(d.fleet().lane(j).current.to!=gate,"Old reservation crossed a closed gate");
    }
    check(d.fleet().state()==State::held && d.toggleGate(),"Gate order lost");
    for (int i=0;i<250;++i) { d.tick(); safe(d.fleet(),map); }
    check(!d.failed() && d.fleet().state()==State::ready &&
          d.fleet().lane(9).current.to==Cell{23,11},"Lost diversion after reopening");
}
void partialStop(const Grid& map) {
    constexpr Cells starts{{{4,3},{4,6},{4,9},{4,14}}};
    Dispatch d(map,starts);
    check(d.order(15,{8,8})==Result::accepted,"Initial order");
    for (int i=0;i<3;++i) d.tick();
    check(!d.pending() && !d.failed(),"Initial plan");
    auto ref=d.fleet();
    check(d.order(8,{24,5})==Result::accepted,"Diversion");
    d.tick(1); ref.tick();
    check(d.pending(),"No window to cancel");
    d.stop(8);
    check(!d.pending(),"Stop restarted unrelated work");
    for (int i=0;i<150;++i) {
        d.tick(); ref.tick();
        safe(d.fleet(),map); identical(d.fleet(),ref,8);
    }
    check(d.fleet().state()==State::ready && d.fleet().lane(3).current.to.x<14,"Cancelled order revived");
}
} // namespace
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const wi::Grid map(input);
    unsigned multiStep=0;
    for (const unsigned moves:{8u,18u,25u})
        for (const unsigned mask:{7u,56u,63u,0xe00u})
            multiStep+=compare(map,mask,moves,256);
    check(multiStep>=6,"Insufficient multi-step diversions");
    partialStop(map);
    replaceDuringProjection(map);
    appendDuringMotion(map);
    gateInterrupt(map);
    std::cout<<"T03.4 independent movement passed\n";
}
