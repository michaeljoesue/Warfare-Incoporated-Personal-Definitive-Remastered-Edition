#include "wi/relay.hpp"
#include "wi/squad.hpp"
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
void rates(const Grid& map) {
    for (unsigned hz:{30u,60u,120u,144u,165u}) for (bool fast:{false,true}) {
        ux::Squad team(map);
        check(team.mode(map,true,true,true),"Timed crossing");
        StepClock clock;
        clock.clear(0);
        clock.doubleSpeed(fast,0);
        unsigned tick=0;
        for (unsigned k=1;k<=hz*10;++k) {
            const auto frame=clock.sample(1'000'000'000ULL*k/hz);
            team.advance(frame);
            tick+=frame.steps;
            check(team.frameNodes()<=frame.steps*team.budget(),"Render-only frame spent budget");
            if (!team.dispatch()->pending() && team.fleet()->state()==State::ready) break;
        }
        check(tick==105 && team.dispatch()->expanded()==5513 &&
              team.dispatch()->slices()==2,"Refresh rate changed arrival");
    }
    std::cout<<"T03.3 30/60/120/144/165 Hz, 1x/2x: 105 logical ticks including planning\n";
}

void mixed(const Grid& map) {
    constexpr Cells starts{{{4,5},{7,5},{4,10},{7,10}}};
    Dispatch d(map,starts);
    unsigned seed=0x8424abcdu;
    const auto roll=[&]() { seed=seed*1664525u+1013904223u; return seed>>8; };
    unsigned scheduled=0,failed=0,peak=0;
    for (int n=0;n<840;++n) {
        if (n%83==0) d.toggleGate();
        if (n%47==0) d.stop(1u<<(roll()%4));
        if (n%11==0) {
            const unsigned mask=1+roll()%15;
            const bool append=roll()%4==0;
            const Cell goal{int(roll()%30),int(roll()%17)};
            if (d.order(mask,goal,append)==Result::accepted) ++scheduled;
        }
        const bool planning=d.pending();
        d.tick();
        peak=std::max(peak,d.lastSlice());
        if (planning && d.failed()) {
            ++failed;
            for (unsigned k=0;k<4;++k) {
                const auto& l=d.fleet().lane(k);
                std::cout<<"Replay car "<<k<<" at "<<l.current.to.x<<","<<l.current.to.y;
                for (auto c:l.orders) std::cout<<" ["<<c.x<<","<<c.y<<"]";
                std::cout<<" retries="<<d.retries()<<" closed="<<d.fleet().closed()<<'\n';
            }
            std::cout<<"T03.3 failure at tick "<<n<<" nodes="<<d.expanded()<<'\n';
        }
        const Fleet& f=d.fleet();
        for (unsigned i=0;i<f.count();++i) {
            const auto& m=f.lane(i).current;
            check(legal(map,m.from,m.to,f.closed()),"Replay cut corner");
            for (unsigned j=0;j<i;++j)
                check(separated(m,f.lane(j).current),"Replay collision");
        }
    }
    std::cout<<"T03.3 mixed 840: scheduled="<<scheduled<<" failed="<<failed<<" peak="<<peak<<'\n';
    check(peak<=Dispatch::normalBudget && scheduled>40 && !failed,"Mixed replay");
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
    rates(map);
    mixed(map);
    std::cout<<"T03.3 command cancellation, partial stop, queue and gate versions passed\n";
}
