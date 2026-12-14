#include "wi/relay.hpp"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace {
using namespace wi;
using namespace wi::traffic;
constexpr unsigned all=(1u<<convoy)-1;
constexpr Cell a{24,5}, b{23,11};
void check(bool condition,const char* reason) {
    if (!condition) { std::cerr<<"FAIL "<<reason<<'\n'; std::exit(1); }
}
void equal(const Fleet& first,const Fleet& second) {
    check(first.count()==second.count() && first.closed()==second.closed(),"Fleet drift");
    for (unsigned i=0;i<first.count();++i)
        check(first.lane(i)==second.lane(i),"Partial plan or mismatched queue");
}
void complete(Dispatch& d,unsigned budget) {
    const auto before=d.fleet();
    for (unsigned n=0;n<searchBudget && d.pending();++n) {
        d.tick(budget);
        check(d.lastSlice()<=budget && d.expanded()<=searchBudget,"Exceeded budget");
        if (d.pending()) equal(before,d.fleet());
    }
    check(!d.pending() && !d.waiting(),"Planner did not terminate");
}
void compare(const Grid& map,unsigned budget) {
    Dispatch d(map,relay::sides);
    Fleet ref(map,relay::sides);
    check(d.crossing() && ref.crossing(),"Exchange setup");
    check(d.pending() && !d.expanded(),"Synchronous work at input");
    unsigned peak=0,ticks=0,total=0;
    long long maximum=0;
    while (d.pending()) {
        const auto start=std::chrono::steady_clock::now();
        d.tick(budget);
        const auto us=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-start).count();
        maximum=std::max(maximum,static_cast<long long>(us));
        peak=std::max(peak,d.lastSlice());
        total+=d.lastSlice();
        check(++ticks<=searchBudget && peak<=budget,"Slice runaway");
    }
    check(!d.failed() && ticks==d.slices() && total==ref.expansions(),"Restarted frontier");
    ref.tick();
    equal(ref,d.fleet());
    int moves=1;
    while (ref.state()==State::moving && moves<241) {
        ref.tick(); d.tick(budget); ++moves;
        equal(ref,d.fleet());
    }
    check(moves==104 && d.fleet().state()==State::ready,"Exchange timing");
    std::cout<<"T03.3 budget="<<budget<<" peak="<<peak<<" slices="<<ticks
             <<" total="<<total<<" movement="<<moves<<" max_us="<<maximum<<'\n';
}
void replace(const Grid& map) {
    Dispatch d(map,relay::west);
    check(d.order(all,a)==Result::accepted,"A order");
    d.tick(37);
    check(d.pending() && d.expanded()==37,"First slice");
    const auto id=d.serial();
    check(d.order(all,{-1,5})==Result::outside &&
          d.order(all,{14,7})==Result::blocked && d.serial()==id && d.expanded()==37,
          "Invalid click erased pending work");
    check(d.order(all,b)==Result::accepted && d.serial()==id+1 && !d.expanded(),"Replace A");
    complete(d,113);
    Fleet ref(map,relay::west);
    check(ref.order(all,b)==Result::accepted,"Reference B");
    ref.tick();
    equal(d.fleet(),ref);
    for (int i=0;i<8;++i) { ref.tick(); d.tick(); }
    check(d.order(all,a)==Result::accepted,"Moving replacement");
    d.tick(31);
    equal(d.fleet(),ref);
    d.stop(all);
    ref.stop(all);
    check(!d.pending(),"Stop did not cancel");
    for (int n=0;n<130;++n) { d.tick(); ref.tick(); equal(d.fleet(),ref); }
    check(d.fleet().state()==State::ready,"Old route revived");
}
void partial(const Grid& map) {
    Dispatch d(map,relay::west);
    check(d.order(1,a)==Result::accepted,"First car");
    d.tick(1);
    check(d.order(1,b,true)==Result::accepted,"Append in flight");
    check(d.order(2,{7,3})==Result::accepted,"Second car");
    d.tick(1);
    d.stop(2);
    complete(d,43);
    check(!d.failed() && d.fleet().lane(0).orders==Goals{a,b} &&
          d.fleet().lane(1).orders.empty(),"Partial stop or append lost");
    for (int n=0;n<240;++n) d.tick();
    check(d.fleet().lane(0).current.to==b &&
          d.fleet().lane(1).current.to==relay::west[1],"Stale partial order");
}
void gateChange(const Grid& map) {
    Dispatch d(map,relay::west);
    check(d.order(all,a)==Result::accepted,"Gate order");
    d.tick(1);
    check(d.toggleGate() && d.version()==1,"Cannot close gate");
    complete(d,128);
    check(!d.failed() && d.fleet().state()==State::held,"Closed gate leak");
    for (int n=0;n<25;++n) d.tick();
    check(d.toggleGate() && d.version()==2,"Cannot reopen");
    d.tick(20);
    check(d.pending() && d.toggleGate(),"Cannot invalidate new plan");
    complete(d,128);
    check(d.fleet().state()==State::held,"Stale reopen");
    check(d.toggleGate(),"Last reopen");
    complete(d,256);
    check(!d.failed(),"Gate order lost");
    for (int n=0;n<240;++n) d.tick();
    check(d.fleet().state()==State::ready,"Reopen blocked");
    for (unsigned i=0;i<convoy;++i) check(d.fleet().lane(i).current.to.x>14,"Left behind");
}
void failedPlan(const Grid& map) {
    const std::array<Cell,2> starts{{gate,{5,8}}};
    Dispatch d(map,starts);
    check(d.order(2,{4,4})==Result::accepted,"Safe order");
    complete(d,94);
    auto ref=d.fleet();
    check(d.order(2,a)==Result::accepted,"Queue blocked order");
    complete(d,171);
    ref.tick();
    equal(d.fleet(),ref);
    check(d.failed() && d.slices()>1,"Missing failure");
    for (int n=0;n<60;++n) d.tick();
    check(d.fleet().lane(1).current.to==Cell{4,4},"Original order lost");
}
} // namespace
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const wi::Grid map(input);
    for (unsigned limit:{1u,137u,Dispatch::inspectBudget,Dispatch::normalBudget})
        compare(map,limit);
    replace(map);
    partial(map);
    gateChange(map);
    failedPlan(map);
    std::cout<<"T03.3 command cancellation, partial stop, queue and gate versions passed\n";
}
