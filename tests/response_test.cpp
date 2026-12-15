#include "wi/p2.hpp"
#include "wi/response.hpp"
#include "wi/queue_times.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <string>

namespace {
using namespace wi;
using namespace wi::p2;

void check(bool ok,const char* reason) {
    if (!ok) { std::cerr<<"FAIL P2 response "<<reason<<std::endl; throw std::logic_error(reason); }
}

void checkQueueTimes() {
    QueueTimes q;
    flow::Member car;
    const Cell left{entry.x-1,entry.y},right{entry.x+1,entry.y};
    car.motion={left,left,1,1};
    q.sample(car,entry);
    car.motion={left,entry,3,3};
    q.sample(car,entry);
    car.motion={entry,entry,1,1};
    q.sample(car,entry);
    car.motion={entry,right,1,3};
    q.sample(car,entry);
    check(q.west==1 && q.contact==3 && q.gate==1 && q.stopped()==2,"Gate classification");
    car.passed=car.arrived=true;
    car.motion={right,right,1,1};
    q.sample(car,entry);
    car.arrived=false;
    q.sample(car,entry);
    car.bay=1;
    q.sample(car,entry);
    car.motion={right,{right.x+1,right.y},3,3};
    car.arrived=true;
    q.sample(car,entry);
    check(q.unbooked==1 && q.launch==1 && q.stopped()==4 &&
          q.yielding==3 && q.yieldWait==2 && !q.givingWay,"Parking classification");
}

void advance(flow::Passage& run,unsigned at) {
    while (!run.complete() && run.stats().ticks<at) run.tick(sliced);
}

struct Trace {
    std::vector<Cell> actual,control;
    bool paused=false,changed=false,different=false,parked=false;
    bool booked=false,stopped=false;
    unsigned diverted=0,gate=0,referenceGate=0;
    bool assignedRoute=false,waitingWest=false;
};

// Compare trajectories against an independent continuation of the same
// simulation. A different timetable alone does not count as a reroute.
void compare(flow::Passage run,const std::string& tag,std::vector<unsigned> ids,Cell goal) {
    auto control=run;
    Response response;
    response.begin(run,ids,goal);
    std::vector<Trace> traces(count);
    unsigned booked=0;
    for (unsigned i=0;i<count;++i) {
        const auto& u=run.members()[i];
        auto& trace=traces[i];
        trace.parked=u.arrived;
        trace.assignedRoute=!response.delay[i] && u.assigned && !u.arrived &&
                            u.bay<0 && !u.exit.empty();
        trace.waitingWest=!response.delay[i] && !u.assigned && u.motion.to.x<entry.x;
        traces[i].booked=!response.delay[i] && u.bay>=0 && !u.arrived;
        booked+=traces[i].booked;
    }
    check(response.total==ids.size() && run.retarget(ids,goal),"Missing command");
    QueueWatch queues;
    queues.begin(run);
    unsigned stationary=0;
    std::vector<bool> protectedPath(count);
    unsigned protectedCount=0;
    const bool moving=tag.starts_with("moving") || tag.starts_with("after");
    const bool local=tag=="west12" || tag=="parked12" || moving;
    if (local) {
        check(run.builds()==control.builds(),"Unnecessary rebuild");
        for (unsigned i=0;i<count;++i) {
            if (response.delay[i] || control.members()[i].bay<0) continue;
            const auto& a=run.members()[i];
            const auto& b=control.members()[i];
            check(a.exit==b.exit && a.bay==b.bay && a.launch==b.launch,"Lost reservation");
            protectedPath[i]=true;
            if (!b.arrived) ++protectedCount;
        }
        check(protectedCount>0 && run.stats().retained==protectedCount,"Untracked bookings");
    }
    const auto step=[](flow::Passage& g){
        if (!g.complete()) g.tick(sliced);
        check(g.stats().nodes<=sliced,"Search overspent");
    };
    const auto edge=[](const flow::Passage& g,unsigned i,unsigned tick) {
        auto m=g.members()[i].motion;
        if (g.stats().ticks<tick) m={m.to,m.to,1,1};
        return m;
    };
    for (unsigned t=1;t<=timeout && !(run.complete() && control.complete());++t) {
        step(run); step(control);
        response.sample(run);
        if (queues.last!=run.stats().ticks) stationary+=run.stats().waiting;
        queues.sample(run);
        for (unsigned i=0;i<count;++i) {
            const auto a=edge(run,i,response.issued+t),b=edge(control,i,response.issued+t);
            auto& u=traces[i];
            if (response.delay[i]) {
                if (!run.members()[i].arrived && a.from==a.to) u.stopped=true;
                if (!u.diverted && a.part==1 && a.from!=a.to && a!=b) u.diverted=t;
                continue;
            }
            if (u.waitingWest) {
                if (!u.gate && run.members()[i].passed) u.gate=t;
                if (!u.referenceGate && control.members()[i].passed) u.referenceGate=t;
            }
            if (protectedPath[i]) check(a==b,"Existing reservation interrupted");
            check(run.members()[i].goal==control.members()[i].goal,"Lost original goal");
            if (a.part==1 && a.from!=a.to) u.actual.push_back(a.to);
            if (b.part==1 && b.from!=b.to) u.control.push_back(b.to);
            u.paused|=a.from==a.to && b.from!=b.to && !run.members()[i].arrived;
            u.changed|=a!=b;
            u.different|=t<=48 && a!=b;
        }
    }
    check(run.complete() && control.complete() && response.started==ids.size(),"Incomplete replay");
    std::vector<unsigned> starts;
    for (auto i:ids) {
        check(run.members()[i].goal==goal,"Lost selected goal");
        starts.push_back(response.delay[i]);
    }
    std::sort(starts.begin(),starts.end());
    check(response.first==starts.front() && response.half==starts[(starts.size()-1)/2] &&
          response.last==starts.back(),"Incorrect start times");
    unsigned routes=0,bays=0,changed=0,early=0,paused=0,woken=0;
    unsigned interrupted=0,stops=0,lastTurn=0;
    unsigned previous=0,kept=0,west=0,late=0,lag=0,westEarly=0;
    unsigned gate=0,westWait=0,unbooked=0,launch=0,yielding=0,yieldWait=0,maxGate=0;
    std::ofstream out("p2-response-"+tag+".csv");
    out<<"id,selected,start_ticks,changed_first_48,changed,extra_wait,route_changed,bay_changed,woken,booked,stopped,first_new_motion,assigned_route,waiting_west,pass_tick,control_pass_tick,west_wait,gate_contact,gate_wait,east_unbooked,east_launch_wait,yield_ticks,yield_wait\n";
    for (unsigned i=0;i<count;++i) {
        const auto& u=traces[i];
        const bool selected=response.delay[i]!=0;
        const bool other=!selected && run.members()[i].motion.to!=control.members()[i].motion.to;
        const bool detour=u.actual!=u.control,wake=u.parked && !u.actual.empty();
        previous+=u.assignedRoute;
        kept+=u.assignedRoute && !detour;
        if (u.waitingWest) {
            check(u.gate && u.referenceGate,"No gate event");
            ++west;
            westEarly+=u.different;
            late+=u.gate>u.referenceGate;
            if (u.gate>u.referenceGate) lag+=u.gate-u.referenceGate;
        }
        interrupted+=u.booked && u.changed;
        stops+=u.stopped;
        lastTurn=std::max(lastTurn,u.diverted);
        routes+=detour; bays+=other; early+=u.different;
        paused+=u.paused; changed+=u.changed; woken+=wake;
        const auto& q=queues.units[i];
        check(q.gate<=q.contact && q.yieldWait<=q.yielding && !q.givingWay,"Invalid queue time");
        gate+=q.gate; westWait+=q.west; unbooked+=q.unbooked; launch+=q.launch;
        yielding+=q.yielding; yieldWait+=q.yieldWait;
        maxGate=std::max(maxGate,q.gate);
        out<<i<<','<<selected<<','<<response.delay[i]<<','<<u.different<<','<<u.changed
           <<','<<u.paused<<','<<detour<<','<<other<<','<<wake<<','<<u.booked
           <<','<<u.stopped<<','<<u.diverted<<','<<u.assignedRoute<<','<<u.waitingWest
           <<','<<u.gate<<','<<u.referenceGate<<','<<q.west<<','<<q.contact<<','<<q.gate
           <<','<<q.unbooked<<','<<q.launch<<','<<q.yielding<<','<<q.yieldWait<<'\n';
    }
    out.close(); check(bool(out),"Trace write");
    check(stationary==westWait+gate+unbooked+launch,"Missing or duplicated queue tick");
    check(std::count_if(queues.units.begin(),queues.units.end(),
          [](const QueueTimes& q){return q.yielding!=0;})==woken,"Yield trace mismatch");
    std::cout<<"P2 queues_"<<tag<<" west="<<westWait<<" gate="<<gate<<" peak="<<maxGate
             <<" noBay="<<unbooked<<" launch="<<launch<<" yield="<<yielding
             <<" yieldWait="<<yieldWait<<" trials="<<run.stats().gateTrials
             <<" used="<<run.stats().gateChanges<<" lag="<<lag<<" late="<<late<<" n="<<west
             <<" done="<<run.stats().ticks-response.issued<<" nodes="<<run.stats().expanded<<std::endl;
    std::cout<<"P2 response_"<<tag<<" n="<<ids.size()<<" first="<<response.first
             <<" half="<<response.half<<" last="<<response.last<<" early="<<early<<" changed="<<changed
             <<" waits="<<paused<<" routes="<<routes<<" bays="<<bays<<" woken="<<woken
             <<" booked="<<booked<<" interrupted="<<interrupted<<" stops="<<stops
             <<" splice="<<run.stats().diverted<<" turn="<<lastTurn<<" builds="<<run.builds()-control.builds()
             <<" done="<<run.stats().ticks-response.issued<<std::endl;
    std::cout<<"P2 handoff_"<<tag<<" assigned="<<previous<<" kept="<<kept
             <<" west="<<west<<" early="<<westEarly<<" late="<<late<<" lag="<<lag
             <<" carry="<<run.stats().inherited<<" later="<<run.stats().continued
             <<" searches="<<run.stats().searches<<" reset="<<run.stats().resetCells
             <<" nodes="<<run.stats().expanded<<" peak="<<run.stats().peak<<std::endl;
    if (tag=="live" || tag=="first900" || tag=="first1400") {
        const auto& s=run.stats();
        check(previous && s.candidates==previous && s.inherited && s.inherited<=kept &&
              s.continued<=west && routes+kept<=count-ids.size(),"Invalid route handoff");
        const unsigned cells=unsigned(run.grid().width()*run.grid().height());
        check(s.searches && s.resetCells<s.searches*cells/8,"Sparse reset regressed");
    }
    // Guard the better of the T03.13 and T03.14 delay and completion
    // results. Delays sum only positive differences, for the same IDs.
    // Bound search growth separately from the per-tick budget.
    const auto done=run.stats().ticks-response.issued;
    if (tag=="live")
        check(!run.stats().gateTrials && response.last<=165 && lag<=33715 && done<=1588,
              "A light handoff reshuffled the early column");
    if (tag=="first900" || tag=="first1400") {
        const bool mid=tag=="first900";
        check(west==(mid?208u:101u) && lag<(mid?40354u:33277u) &&
              done<(mid?1381u:999u) && gate<(mid?386u:430u) && maxGate<=(mid?75u:234u) &&
              kept>=(mid?23u:9u) && run.stats().gateChanges &&
              run.stats().expanded<(mid?100000u:130000u),"Mixed gate regression");
    }
    if (tag=="firstWest")
        check(!early && !westEarly && previous && kept==previous && !woken &&
              late<west/2 && lag<48281 && run.builds()==control.builds()+1,
              "Upstream order disturbed the original column");
    if (moving) {
        for (auto i:ids) check(traces[i].diverted>0,"No observable course change");
        check(run.stats().diverted==ids.size() && !interrupted && !woken && !stops &&
              lastTurn<=24 && early<=8,"Delayed or interrupted rolling diversion");
    }
    // T03.11 recorded 259 / 273 route changes and 259 / 272 extra
    // waits in these two paired continuations. Keep the benefit visible.
    if (tag=="west12")
        check(!early && routes<259 && paused<259 && !woken,"Approach edit disrupted traffic");
    if (tag=="parked12")
        check(early<204 && routes<273 && paused<272 && !woken &&
              response.half<=16 && response.last<=45,"Parked edit disrupted traffic");
    if (tag=="dense" || tag=="south") {
        const auto& s=run.stats();
        check(s.expanded<=(tag=="dense"?301563u:277314u) && s.searches>0 &&
              s.resetCells<s.searches*unsigned(run.grid().width()*run.grid().height())/8,
              "Dense search work regressed");
        const bool northbound=tag=="dense";
        check(response.first<=2 && response.half<=(northbound?157u:186u) &&
              response.last<(northbound?559u:572u) &&
              run.stats().ticks-response.issued<(northbound?776u:879u) && woken<=36,
              "Dense departure regressed against T03.12");
    }
}

// Compare the same input snapshot across bay scores and path costs.
// Retain the unmodified strategy in the first row for each workload.
void study(const flow::Passage& original,const std::vector<unsigned>& ids,Cell goal,int scenario) {
    auto reference=original;
    std::vector<unsigned> gateTimes(count);
    while (!reference.complete()) {
        reference.tick(sliced);
        for (unsigned i=0;i<count;++i)
            if (!gateTimes[i] && reference.members()[i].passed) gateTimes[i]=reference.stats().ticks;
    }
    struct Policy { int yield,depart,route,penalty; unsigned cap; };
    const Policy policies[]{
        {0,0,0,0,96},
        {-12,0,0,4,96},
        {-12,4,0,3,96},
        {-8,0,0,3,12},
        {-8,0,0,3,24},
        {-8,0,0,3,48},
        {-8,0,0,3,96},
        {-12,0,0,3,12},
        {-12,0,0,3,24},
        {-12,0,0,3,48},
        {-12,0,0,3,96},
        {-16,0,0,3,12},
        {-16,0,0,3,24},
        {-16,0,0,3,48},
        {-16,0,0,3,96},
        {-8,0,4,3,12},
        {-8,0,4,3,24},
        {-8,0,4,3,48},
        {-8,0,4,3,96},
        {-12,0,4,3,12},
        {-12,0,4,3,24},
        {-12,0,4,3,48},
        {-12,0,4,3,96},
        {-16,0,4,3,12},
        {-16,0,4,3,24},
        {-16,0,4,3,48},
        {-16,0,4,3,96},
        {-8,3,0,3,24},
        {-8,3,0,3,48},
        {-12,3,0,3,24},
        {-12,3,0,3,48},
        {-16,3,0,3,24},
        {-16,3,0,3,48}
    };
    int n=0;
    for (const auto& p:policies) {
        auto run=original;
        run.nearYield=p.yield; run.nearDepart=p.depart; run.routeBias=p.route; run.bookingPenalty=p.penalty;
        run.penaltyCap=p.cap;
        Response response;
        response.begin(run,ids,goal);
        std::vector<bool> waiting(count);
        for (unsigned i=0;i<count;++i) {
            const auto& u=original.members()[i];
            waiting[i]=!response.delay[i] && !u.assigned && u.motion.to.x<entry.x;
        }
        check(run.retarget(ids,goal),"Study order");
        QueueWatch watch;
        watch.begin(run);
        unsigned lag=0;
        while (!run.complete() && run.stats().ticks<response.issued+timeout) {
            run.tick(sliced);
            response.sample(run);
            watch.sample(run);
            for (unsigned i=0;i<count;++i) if (waiting[i] && run.members()[i].passed) {
                waiting[i]=false;
                if (run.stats().ticks>gateTimes[i]) lag+=run.stats().ticks-gateTimes[i];
            }
        }
        unsigned east=0,stall=0,yield=0,unbooked=0,radius=0,gate=0,maxGate=0;
        for (unsigned i=0;i<count;++i) {
            const auto& q=watch.units[i];
            east+=q.launch+q.unbooked;
            stall=std::max(stall,q.launch+q.unbooked);
            yield+=q.yieldWait; unbooked+=q.unbooked; gate+=q.gate;
            maxGate=std::max(maxGate,q.gate);
            const auto& u=run.members()[i];
            int x=u.motion.to.x-u.goal.x,y=u.motion.to.y-u.goal.y;
            radius=std::max(radius,unsigned(x*x+y*y));
        }
        const auto& s=run.stats();
        std::cout<<"P2 study_"<<scenario<<"_"<<n++<<" east="<<east<<" yield="<<yield<<" noBay="<<unbooked
                 <<" stall="<<stall<<" last="<<response.last<<" half="<<response.half<<" lag="<<lag
                 <<" done="<<s.ticks-response.issued<<" nodes="<<s.expanded<<" kept="<<s.inherited
                 <<" r2="<<radius<<" gate="<<gate<<" peak="<<maxGate<<" got="<<s.arrived<<std::endl;
    }
}
} // namespace

int main(int argc,char** argv) {
    if (argc!=2) return 2;
    checkQueueTimes();
    std::ifstream source(argv[1]);
    const wi::Grid grid(source);
    auto run=approach(grid);
    run.order(entry,rally,flow::Routes::octile);
    advance(run,640);
    {
        Response metric;
        const unsigned repeated[]{0,1,0,1,1};
        metric.begin(run,repeated,rally);
        check(!metric.total,"Ignored target counted");
        metric.begin(run,repeated,north);
        metric.sample(run);
        check(metric.total==2 && !metric.started,"Duplicate ID or same-tick start");
    }
    std::vector<unsigned> batch,dense,boxed,parked,west;
    for (unsigned i=0;i<count;++i) {
        if (!(i%5)) batch.push_back(i);
        if (!(i%2)) dense.push_back(i);
    }
    compare(run,"live",batch,north);
    for (unsigned at:{900u,1400u}) {
        auto later=run;
        advance(later,at);
        compare(later,"first"+std::to_string(at),batch,north);
    }
    // Hold out intermediate issue times, a southbound split and an
    // off-axis destination. Each starts from the unsplit column.
    for (unsigned at:{760u,1050u,1230u,1520u}) {
        auto later=run;
        advance(later,at);
        compare(later,"mix"+std::to_string(at),batch,at==1050?south:at==1230?Cell{112,46}:north);
    }
    std::vector<unsigned> incoming;
    for (unsigned i=0;i<count && incoming.size()<12;++i)
        if (run.members()[i].motion.to.x<50) incoming.push_back(i);
    check(incoming.size()==12,"Not enough upstream units");
    compare(run,"firstWest",incoming,south);
    {
        // Two commands before any recipient reaches the gate must be
        // reversible without even a one-tick change in the original column.
        auto hold=run,control=run;
        const auto builds=hold.builds();
        check(hold.retarget(incoming,south) && hold.grouped() && !hold.split() &&
              hold.retarget(incoming,north) && !hold.retarget(incoming,north),
              "Missing deferred order");
        for (int t=0;t<64;++t) {
            hold.tick(sliced,false);
            control.tick(sliced,false);
            for (unsigned i=0;i<count;++i)
                check(hold.members()[i].motion==control.members()[i].motion,
                      "Held gate changed trajectory before activation");
        }
        check(hold.retarget(incoming,rally) && !hold.grouped() && hold.builds()==builds,
              "Cancelling deferred split rebuilt the tree");
        for (unsigned t=0;t<timeout && !control.complete();++t) {
            hold.tick(sliced);
            control.tick(sliced);
            for (unsigned i=0;i<count;++i)
                check(hold.members()[i].motion==control.members()[i].motion,
                      "Deferred cancellation changed trajectory");
        }
        check(hold.complete() && control.complete(),"Incomplete cancellation replay");
    }
    auto transferred=run;
    check(transferred.retarget(batch,north),"Missing handoff");
    for (unsigned at:{1120u,1400u,1700u}) {
        advance(transferred,at);
        std::vector<unsigned> moving;
        for (unsigned i=0;i<count && moving.size()<8;++i) {
            const auto& u=transferred.members()[i];
            const auto& m=u.motion;
            if (u.passed && m.from!=m.to && m.part<m.duration && u.exit.size()>=4)
                moving.push_back(i);
        }
        check(moving.size()==8,"Missing transfer sample");
        compare(transferred,"after"+std::to_string(at),moving,south);
    }
    // Preserve the exact preconditions of the T03.12/13 regression suite.
    auto split=approach(grid,flow::Merge::pairs,flow::Handoff::rebuild);
    split.order(entry,rally,flow::Routes::octile);
    advance(split,640);
    check(split.retarget(batch,north),"Missing split");
    advance(split,1120);
    for (unsigned i=0;i<count;++i) {
        const auto& u=split.members()[i];
        if (u.arrived && u.goal==north && parked.size()<12) parked.push_back(i);
        if (!u.assigned && u.motion.to.x<50 && west.size()<12) west.push_back(i);
    }
    check(parked.size()==12 && west.size()==12,"Incomplete samples");
    compare(split,"parked12",parked,south);
    compare(split,"west12",west,south);
    // Change the target in the middle of a booked edge, without
    // filtering for a convenient handoff cell or a particular heading.
    auto transit=split;
    for (unsigned at:{1120u,1400u,1700u}) {
        advance(transit,at);
        std::vector<unsigned> moving;
        for (unsigned i=0;i<count && moving.size()<8;++i) {
            const auto& u=transit.members()[i];
            const auto& m=u.motion;
            if (u.passed && m.from!=m.to && m.part<m.duration && u.exit.size()>=4)
                moving.push_back(i);
        }
        check(moving.size()==8,"Missing live sample");
        compare(transit,"moving"+std::to_string(at),moving,south);
    }
    advance(run,1977);
    for (unsigned i=0;i<count;++i)
        if (run.members()[i].motion.to==rally) boxed.push_back(i);
    check(run.complete() && boxed.size()==1,"Expected dense parking");
    compare(run,"boxed",boxed,north);
    compare(run,"dense",dense,north);
    compare(run,"south",dense,south);
    auto part=approach(grid);
    part.order(entry,rally,flow::Routes::octile);
    for (unsigned at:{760u,900u,1050u,1230u,1400u,1520u}) {
        advance(part,at);
        study(part,batch,at==1050?south:at==1230?Cell{112,46}:north,int(at));
    }
    study(run,dense,north,2000);
    study(run,dense,south,2001);
}
