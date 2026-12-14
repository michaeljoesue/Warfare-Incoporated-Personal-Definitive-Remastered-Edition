#include "wi/relay.hpp"
#include "wi/quicksave.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
namespace wi::traffic { extern int comparison; }
using namespace wi;
using namespace wi::traffic;

void check(bool ok,const char* reason) {
    if (!ok) { std::cerr<<"FAIL "<<reason<<'\n'; std::exit(1); }
}
using Trace=std::vector<std::array<Tick,column>>;
constexpr unsigned full=(1u<<column)-1;
constexpr Cell north{24,5},south{23,11};
void inspect(const Grid& map,const Fleet& fleet) {
    for (unsigned i=0;i<column;++i) {
        const auto& m=fleet.lane(i).current;
        check(legal(map,m.from,m.to,fleet.closed()),"Wall");
        for (unsigned j=0;j<i;++j) check(separated(m,fleet.lane(j).current),"Swept collision");
    }
    for (double alpha:{0.,.25,.50,.75,1.}) {
        std::array<viewport::Point,column> positions{};
        for (unsigned i=0;i<column;++i) {
            const auto p=positions[i]=fleet.pose(i,alpha,true).center;
            for (unsigned j=0;j<i;++j)
                check(std::hypot(p.x-positions[j].x,p.y-positions[j].y)>=.82,"Rendered overlap");
        }
    }
}

Trace run(const Grid& map,int trial,unsigned budget,const Trace& reference) {
    Trace trace;
    std::array<Goals,column> original;
    std::array<Goals,column> remaining;
    bool planned=false,changed=false,appended=false,extended=false;
    const bool exchange=trial==0 || trial==4;
    Dispatch d(map,exchange?relay::massSides:relay::massWest);
    if (exchange) check(d.crossing(),"Crossing");
    else {
        check(d.order(full,trial==2?south:north)==Result::accepted,"A or B");
        if (trial==3) check(d.order(full,south,true)==Result::accepted,"Append");
    }
    unsigned ticks=0,through=0,peak=0,longest=0,slices=0,expanded=0;
    long long maxUs=0,totalUs=0;
    for (unsigned n=0;n<450;++n) {
        if (ticks==18 && trial==4 && !changed) {
            check(d.order(0xe00000u,south)==Result::accepted && d.rolling(),"Reroute");
            changed=true;
        }
        if (ticks==18 && trial==5 && !appended) {
            for (unsigned i=0;i<column;++i)
                for (const auto& step:d.fleet().lane(i).future)
                    if (step.part==step.duration) original[i].push_back(step.to);
            check(d.order(full,south,true)==Result::accepted && d.rolling(),"Moving append");
            appended=true;
        }
        const auto start=std::chrono::steady_clock::now();
        const auto slice=changed?Dispatch::inspectBudget:budget;
        d.tick(slice);
        if (d.failed()) std::cerr<<"T03.7 failed trial="<<trial<<" tick="<<ticks<<" nodes="<<d.expanded()<<'\n';
        check(!d.failed() && d.lastSlice()<=slice && d.expanded()<=searchBudget,"Planning budget");
        const auto cost=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start);
        totalUs+=cost.count();
        maxUs=std::max<long long>(maxUs,cost.count());
        expanded+=d.lastSlice();
        peak=std::max(peak,d.lastSlice());
        if (d.waiting()) {
            if (changed || appended) std::cerr<<"T03.7 interrupted tick="<<ticks<<" nodes="<<d.expanded()
                <<" attempts="<<d.retries()<<" budget="<<budget<<'\n';
            check(!changed && !appended,"Interrupted schedule");
            ++slices;
            continue;
        }
        const auto& f=d.fleet();
        inspect(map,f);
        trace.emplace_back();
        ++ticks;
        for (unsigned i=0;i<column;++i) {
            const auto& l=f.lane(i);
            longest=std::max(longest,l.wait);
            const auto& m=l.current;
            trace.back()[i]=m;
            if (!planned) {
                remaining[i]=l.orders;
                check(remaining[i].size()==(trial==3?2u:1u),"Waypoint count");
                if (exchange) check(remaining[i].back()==relay::massSides[(i+12)%column],"Exchange goal");
                else if (!i) {
                    check(remaining[i].front()==(trial==2?south:north),"Lead destination");
                    if (trial==3) check(remaining[i].back()==south,"Append destination");
                }
            }
            if (appended && m.part==m.duration && !original[i].empty()) {
                check(original[i].front()==m.to,"Old route changed on append");
                original[i].pop_front();
            }
            if (appended && !d.pending() && !extended) {
                check(l.orders.size()==2 && l.orders.front()==remaining[i].front(),"Lost moving waypoint");
                remaining[i].push_back(l.orders.back());
                if (!i) check(remaining[i].back()==south,"Moving append destination");
            }
            if (changed && i>=21 && !d.pending() && !remaining[i].empty() && remaining[i].back().x<gate.x) {
                remaining[i]=l.orders;
                check(remaining[i].size()==1 && (i!=21 || remaining[i].front()==south),"Split destination");
            }
            if (trial==4 && i<21)
                check(ticks<=reference.size() && m==reference[ticks-1][i],"Unselected schedule changed");
            if (m.part==m.duration) {
                if (m.to==gate) through|=1u<<i;
                if (!remaining[i].empty() && remaining[i].front()==m.to) remaining[i].pop_front();
            }
        }
        if (appended && !d.pending()) extended=true;
        planned=true;
        if (!d.pending() && f.state()!=State::moving) break;
    }
    std::cout<<"T03.7 trial="<<trial<<" budget="<<budget<<" ticks="<<ticks<<" held="<<slices<<" through="<<std::popcount(through)
             <<" wait="<<longest<<" nodes="<<expanded<<" peak="<<peak<<" failed="<<d.failed()<<" total_us="<<totalUs<<" max_us="<<maxUs<<'\n';
    check(planned && !d.pending() && d.fleet().state()==State::ready && ticks<=horizon,"Did not arrive");
    check(through==(trial==4?0x1fffffu:full),"Missing pass");
    check(longest>0 && longest<horizon,"Queue accounting");
    for (unsigned i=0;i<column;++i) check(remaining[i].empty() && original[i].empty(),"Skipped waypoint");
    return trace;
}

void restore(const Grid& map,bool foot) {
    Session a(map),b(map);
    ux::Squad left(map),right(map);
    TrialView view{};
    a.reset(0);
    check(left.deploy(map,column,true,foot),"Deploy");
    left.advance(a.update(StepClock::period));
    check(left.dispatch()->pending() && left.dispatch()->waiting(),"Partial plan");
    const auto saved=QuickSave::encode(a,left,view);
    check(QuickSave::decode(saved,b,right,view,StepClock::period)==SaveResult::ok,"Partial reload");
    check(saved==QuickSave::encode(b,right,view),"Round trip");
    for (unsigned n=2;n<=365;++n) {
        left.advance(a.update(n*StepClock::period));
        right.advance(b.update(n*StepClock::period));
        check(left.selection()==right.selection() && left.queued()==right.queued() &&
              left.longestWait()==right.longestWait() && left.crossed()==right.crossed(),"Counter drift");
        for (unsigned i=0;i<column;++i) {
            check(left.fleet()->lane(i).current==right.fleet()->lane(i).current,"Replay drift");
            if (foot) check(left.feet(i,true)==right.feet(i,true),"Foot drift");
        }
    }
    check(right.crossed()==column && !right.queued() && right.longestWait()>0 &&
          right.fleet()->state()==State::ready,"Incomplete restore");
}

void movingSave(const Grid& map) {
    Session sim(map),restored(map);
    ux::Squad a(map),b(map);
    TrialView view{};
    sim.reset(0);
    check(a.deploy(map,column,false,false),"Moving save setup");
    check(a.order(map,north,false)==Result::accepted,"Moving save A");
    for (unsigned n=1;n<=20;++n) a.advance(sim.update(n*StepClock::period));
    check(a.order(map,south,true)==Result::accepted && a.dispatch()->rolling(),"Moving save B");
    const auto saved=QuickSave::encode(sim,a,view);
    check(QuickSave::decode(saved,restored,b,view,20*StepClock::period)==SaveResult::ok &&
          b.dispatch()->rolling() && saved==QuickSave::encode(restored,b,view),"Rolling restore");
    for (unsigned n=21;n<=300;++n) {
        if (n==24 || n==32) {
            const auto partial=QuickSave::encode(sim,a,view);
            check(QuickSave::decode(partial,restored,b,view,(n-1)*StepClock::period)==SaveResult::ok &&
                  partial==QuickSave::encode(restored,b,view),"Mid-append save");
        }
        a.advance(sim.update(n*StepClock::period));
        b.advance(restored.update(n*StepClock::period));
        check(!b.dispatch()->waiting() && !b.dispatch()->failed(),"Restored queue blocked");
        for (unsigned i=0;i<column;++i)
            check(a.fleet()->lane(i).current==b.fleet()->lane(i).current,"Restored queue drift");
    }
    check(b.fleet()->state()==State::ready && b.rover(0).at==south && b.crossed()==column,
          "Restored queue incomplete");
}

void gateTest(const Grid& map) {
    Dispatch d(map,relay::massSides);
    check(d.crossing() && d.toggleGate(),"Close before planning");
    for (int n=0;n<5;++n) d.tick();
    check(!d.failed() && !d.pending() && d.fleet().state()==State::held,"Closed gate");
    check(d.toggleGate(),"Reopen");
    bool busy=false;
    for (int n=0;n<260;++n) {
        d.tick();
        if (!busy && d.fleet().lane(0).current.to==gate) {
            check(!d.toggleGate(),"Closed on occupant");
            busy=true;
        }
    }
    check(busy && !d.pending() && d.fleet().state()==State::ready,"Reopen path");
}
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const Grid g(input);
    for (int lead:{0,28,30,32,34,36,38,40,42,44,46,48,50,52,54,56,60,64,72,80,88,96,104,120,144}) {
        comparison=lead;
        Dispatch d(g,relay::massWest);
        check(d.order(full,north)==Result::accepted,"Compare A");
        for (int step=0;step<20;++step) d.tick();
        check(d.order(full,south,true)==Result::accepted,"Compare B");
        int holds=0,end=0,peak=0;
        for (int step=0;step<280;++step) {
            d.tick(256); holds+=d.waiting();
            for (unsigned i=0;i<column;++i) peak=std::max(peak,int(d.fleet().lane(i).wait));
            if (!d.pending() && d.fleet().state()==State::ready){end=step+1;break;}
        }
        std::cout<<"T03.7 compare="<<comparison<<" nodes="<<d.expanded()
                 <<" retries="<<d.retries()<<" holds="<<holds<<" ticks="<<end
                 <<" peak="<<peak<<" b="<<(d.fleet().lane(0).current.to==south)<<'\n';
    }
    comparison=0;
    Trace reference;
    for (int i=0;i<6;++i) {
        auto normal=run(g,i,Dispatch::columnBudget,reference);
        check(normal==run(g,i,Dispatch::inspectBudget,reference),"Budget changed route");
        if (i==0) reference=normal;
    }
    gateTest(g);
    movingSave(g);
    for (bool foot:{false,true}) restore(g,foot);
    std::cout<<"T03.7 gate, schedule isolation and partial restore passed\n";
}
