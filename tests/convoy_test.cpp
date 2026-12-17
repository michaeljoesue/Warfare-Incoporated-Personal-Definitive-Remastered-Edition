#include "wi/relay.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>

namespace wi::traffic {
// State just before an order. The solver discards all uncommitted steps.
// A captured step, its pending goals and wait age determine the replan.
struct FleetFixture {
    static Fleet restore(const Grid& map,int tick) {
        Fleet f(map,relay::fourSides);
        auto& l=f.lanes_;
        if (tick==143) {
            l[0].current={{8,8},{9,8},2,3};  l[0].orders={{14,8}};
            l[1].current={{7,6},{7,6},1,1};
            l[2].current={{15,8},{16,7},1,4}; l[2].orders={{16,2}};
            l[3].current={{4,13},{4,13},1,1};
        } else {
            l[0].current={{17,6},{18,5},4,4}; l[0].orders={{25,2},{25,11},{13,15}};
            l[1].current={{13,8},{12,8},2,3}; l[1].orders={{5,6},{24,11},{13,14}};
            l[2].current={{6,6},{6,6},1,1};
            l[3].current={{14,8},{13,8},1,3}; l[3].orders={{8,8},{25,10},{12,15}};
        }
        return f;
    }
};
} // namespace wi::traffic

namespace {
using namespace wi;
using namespace wi::traffic;
constexpr unsigned all=(1u<<convoy)-1;
void check(bool ok,const char* reason) {
    if (!ok) { std::cerr<<"FAIL "<<reason<<'\n'; std::exit(1); }
}
void inspect(const Grid& map,const Fleet& f) {
    for (unsigned i=0;i<f.count();++i) {
        const auto& move=f.lane(i).current;
        check(legal(map,move.from,move.to,f.closed()),"Wall or closed door");
        for (unsigned j=0;j<i;++j) {
            check(separated(move,f.lane(j).current),"Swept collision");
            for (double a:{0.,.25,.5,.75,1.}) {
                const auto p=f.pose(i,a,true).center,q=f.pose(j,a,true).center;
                check(std::hypot(p.x-q.x,p.y-q.y)>=.82,"Rendered collision");
            }
        }
    }
}
int finish(const Grid& map,Fleet& f,bool through=false) {
    std::vector<Goals> goals;
    for (unsigned i=0;i<f.count();++i) goals.push_back(f.lane(i).orders);
    int ticks=0;
    unsigned passed=0,maxWait=0;
    while (ticks<241 && f.state()==State::moving) {
        f.tick();
        ++ticks;
        inspect(map,f);
        if (through && ticks%7==0) {
            auto braking=f;
            braking.stop(all);
            for (int n=0;n<4;++n) { braking.tick(); inspect(map,braking); }
            check(braking.state()==State::ready,"Incomplete twelve-car stop");
        }
        for (unsigned i=0;i<f.count();++i) {
            const auto& l=f.lane(i);
            maxWait=std::max(maxWait,l.wait);
            if (l.current.to==gate) passed|=1u<<i;
            if (!goals[i].empty() && l.current.part==l.current.duration &&
                l.current.to==goals[i].front()) goals[i].pop_front();
        }
    }
    check(f.state()==State::ready && ticks<=240,"Route did not finish");
    std::set<int> parked;
    for (unsigned i=0;i<f.count();++i) {
        check(goals[i].empty() && f.lane(i).orders.empty(),"Dropped a waypoint");
        const auto p=f.lane(i).current.to;
        parked.insert(p.y*30+p.x);
    }
    check(parked.size()==f.count(),"Shared destination");
    if (through) {
        check(passed==all,"Not all twelve passed");
        std::cout<<"All twelve through: ticks="<<ticks<<" longest consecutive wait="<<maxWait<<'\n';
    }
    return ticks;
}
bool reproduce(const Grid& map,int tick) {
    Fleet f=FleetFixture::restore(map,tick);
    const auto result=tick==143 ? f.order(14,{20,7},true) : f.order(10,{13,14},false);
    std::cout<<"Historical "<<tick<<" accepted="<<(result==Result::accepted)
             <<" expansions="<<f.expansions()<<'\n';
    if (result!=Result::accepted) return false;
    check(f.expansions()<searchBudget,"Historical budget");
    if (tick==143) {
        check(f.lane(0).orders==Goals{{14,8}} && f.lane(2).orders.size()==2 &&
              f.lane(2).orders.front()==Cell{16,2},"Lost original destination");
    } else {
        check(f.lane(0).orders==Goals{{25,2},{25,11},{13,15}} &&
              f.lane(1).orders==Goals{{13,14}} && f.lane(3).orders.size()==1,"Incorrect replacement");
    }
    finish(map,f);
    return true;
}
bool run(const Grid& map,int scenario) {
    const bool exchange=scenario==2;
    const auto plan=[&](Fleet& fleet) {
        return exchange ? fleet.crossing() :
            fleet.order(all,scenario?Cell{23,11}:Cell{24,5})==Result::accepted;
    };
    Fleet f(map,exchange?relay::sides:relay::west);
    const auto name=exchange?"exchange":scenario?"B":"A";
    if (!plan(f)) {
        std::cerr<<"FAIL Twelve "<<name<<" expansions="<<f.expansions()<<'\n';
        return false;
    }
    std::array<long long,9> samples{};
    for (auto& us:samples) {
        Fleet copy(map,exchange?relay::sides:relay::west);
        const auto begin=std::chrono::steady_clock::now();
        check(plan(copy),"Replan rejected");
        const auto elapsed=std::chrono::steady_clock::now()-begin;
        us=std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
        for (unsigned i=0;i<convoy;++i)
            check(copy.lane(i)==f.lane(i),"Twelve rover replay differs");
    }
    std::sort(samples.begin(),samples.end());
    std::cout<<"Twelve "<<name<<" expansions="<<f.expansions()<<" median_us="<<samples[4]
             <<" max_us="<<samples.back()<<'\n';
    if (scenario==0) {
        auto other=f;
        for (int n=0;n<8;++n) other.tick();
        check(other.toggleGate(),"Could not close");
        for (int n=0;n<30;++n) { other.tick(); inspect(map,other); }
        check(other.state()==State::held,"Hold lost");
        check(other.toggleGate() && other.state()==State::moving,"Resume failed");
        finish(map,other,true);
    }
    if (scenario==0) {
        auto diverted=f;
        for (int n=0;n<12;++n) diverted.tick();
        check(diverted.order(all,{23,11})==Result::accepted,"Moving diversion to B");
        std::cout<<"Divert A to B expansions="<<diverted.expansions()<<'\n';
        finish(map,diverted,true);
    }
    finish(map,f,true);
    return true;
}
} // namespace
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const wi::Grid map(input);
    const std::array<wi::Cell,2> parked{{{14,8},{5,8}}};
    wi::traffic::Fleet blocked(map,parked);
    const auto before=blocked.lane(1);
    check(blocked.order(2,{24,5})==wi::Result::unreachable && blocked.lane(1)==before,
          "Drove through a parked vehicle");
    check(blocked.order(1,{19,5})==wi::Result::accepted &&
          blocked.order(2,{24,5})==wi::Result::accepted,"Did not recover after clearing the gate");
    finish(map,blocked);
    bool ok=reproduce(map,143);
    ok &= reproduce(map,781);
    for (int n=0;n<3;++n) ok &= run(map,n);
    check(ok,"Incomplete plans");
    std::cout<<"T03.2 convoy tests passed\n";
}
