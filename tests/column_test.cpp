#include "wi/relay.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
using namespace wi;
using namespace wi::traffic;

void check(bool ok,const char* reason) {
    if (!ok) { std::cerr<<"FAIL "<<reason<<'\n'; std::exit(1); }
}
void run(const Grid& map,int trial) {
    const bool exchange=trial==0 || trial==4;
    Dispatch d(map,exchange?relay::massSides:relay::massWest);
    constexpr unsigned all=(1u<<column)-1;
    if (exchange) check(d.crossing(),"Crossing");
    else {
        check(d.order(all,trial==2?Cell{23,11}:Cell{24,5})==Result::accepted,"A or B");
        if (trial==3) check(d.order(all,{23,11},true)==Result::accepted,"Append");
    }
    unsigned ticks=0,through=0,peak=0,longest=0,slices=0,expanded=0;
    long long maxUs=0,totalUs=0;
    for (unsigned n=0;n<450;++n) {
        if (ticks==18 && trial==4 && d.serial()==1)
            check(d.order(0xe00000u,{23,11})==Result::accepted,"Reroute");
        const auto start=std::chrono::steady_clock::now();
        d.tick();
        const auto cost=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start);
        totalUs+=cost.count();
        maxUs=std::max<long long>(maxUs,cost.count());
        expanded+=d.lastSlice();
        peak=std::max(peak,d.lastSlice());
        if (d.waiting()) {++slices; continue;}
        const auto& f=d.fleet();
        ++ticks;
        for (unsigned i=0;i<column;++i) {
            const auto& l=f.lane(i);
            longest=std::max(longest,l.wait);
            const auto& m=l.current;
            check(legal(map,m.from,m.to,f.closed()),"Wall");
            if (m.to==gate && m.part==m.duration) through|=1u<<i;
            for (unsigned j=0;j<i;++j) check(separated(m,f.lane(j).current),"Collision");
        }
        if (d.failed() || (!d.pending() && f.state()!=State::moving)) break;
    }
    std::cout<<"T03.7 trial="<<trial<<" ticks="<<ticks<<" held="<<slices<<" through="<<std::popcount(through)
             <<" wait="<<longest<<" nodes="<<expanded<<" peak="<<peak<<" failed="<<d.failed()<<" total_us="<<totalUs<<" max_us="<<maxUs<<'\n';
    check(peak<=Dispatch::normalBudget,"Slice cap");
}
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const Grid g(input);
    for (int i=0;i<5;++i) run(g,i);
}
