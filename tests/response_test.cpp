#include "wi/p2.hpp"
#include "wi/response.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <string>

namespace wi::flow::probe { extern int lanes,depth,limit,wait,shoulder; }
namespace {
using namespace wi;
using namespace wi::p2;

void check(bool ok,const char* reason) {
    if (!ok) throw std::logic_error(reason);
}

void advance(flow::Passage& run,unsigned at) {
    while (!run.complete() && run.stats().ticks<at) run.tick(sliced);
}

struct Trace {
    std::vector<Cell> actual,control;
    bool paused=false,changed=false,different=false,parked=false;
};

// Compare trajectories against an independent continuation of the same
// simulation. A different timetable alone does not count as a reroute.
void compare(flow::Passage run,const std::string& tag,std::vector<unsigned> ids,Cell goal) {
    auto control=run;
    Response response;
    response.begin(run,ids,goal);
    std::vector<Trace> traces(count);
    for (unsigned i=0;i<count;++i) traces[i].parked=run.members()[i].arrived;
    check(response.total==ids.size() && run.retarget(ids,goal),"Missing command");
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
        for (unsigned i=0;i<count;++i) {
            if (response.delay[i]) continue;
            const auto a=edge(run,i,response.issued+t),b=edge(control,i,response.issued+t);
            auto& u=traces[i];
            check(run.members()[i].goal==control.members()[i].goal,"Lost original goal");
            if (a.part==1 && a.from!=a.to) u.actual.push_back(a.to);
            if (b.part==1 && b.from!=b.to) u.control.push_back(b.to);
            u.paused|=a.from==a.to && b.from!=b.to && !run.members()[i].arrived;
            u.changed|=a!=b;
            u.different|=t<=48 && a!=b;
        }
    }
    check(run.complete() && control.complete() && response.started==ids.size(),"Incomplete replay");
    unsigned routes=0,bays=0,changed=0,early=0,paused=0,woken=0;
    std::ofstream out("p2-response-"+tag+".csv");
    out<<"id,selected,start_ticks,changed_first_48,changed,extra_wait,route_changed,bay_changed,woken\n";
    for (unsigned i=0;i<count;++i) {
        const auto& u=traces[i];
        const bool selected=response.delay[i]!=0;
        const bool other=!selected && run.members()[i].motion.to!=control.members()[i].motion.to;
        const bool detour=u.actual!=u.control,wake=u.parked && !u.actual.empty();
        routes+=detour; bays+=other; early+=u.different;
        paused+=u.paused; changed+=u.changed; woken+=wake;
        out<<i<<','<<selected<<','<<response.delay[i]<<','<<u.different<<','<<u.changed
           <<','<<u.paused<<','<<detour<<','<<other<<','<<wake<<'\n';
    }
    out.close(); check(bool(out),"Trace write");
    std::cout<<"P2 response_"<<tag<<" n="<<ids.size()<<" first="<<response.first
             <<" half="<<response.half<<" last="<<response.last<<" early="<<early<<" changed="<<changed
             <<" waits="<<paused<<" routes="<<routes<<" bays="<<bays<<" woken="<<woken
             <<" done="<<run.stats().ticks-response.issued<<std::endl;
}
} // namespace

int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::ifstream source(argv[1]);
    const wi::Grid grid(source);
    auto run=approach(grid);
    run.order(entry,rally,flow::Routes::octile);
    advance(run,640);
    std::vector<unsigned> batch,dense,boxed,parked,west;
    for (unsigned i=0;i<count;++i) {
        if (!(i%5)) batch.push_back(i);
        if (!(i%2)) dense.push_back(i);
    }
    compare(run,"live",batch,north);
    auto split=run;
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
    advance(run,1977);
    for (unsigned i=0;i<count;++i)
        if (run.members()[i].motion.to==rally) boxed.push_back(i);
    check(run.complete() && boxed.size()==1,"Expected dense parking");
    compare(run,"boxed",boxed,north);
    compare(run,"dense",dense,north);
    struct Config { int lane,depth,limit,wait,shoulder; };
    const Config trials[]={{16,8,24,2,0},{32,8,24,2,0},{48,8,24,2,0},{24,0,24,2,0},
        {16,0,24,2,0},{16,16,24,2,0},{8,8,24,2,1},{16,8,24,2,1},
        {8,8,6,2,0},{8,8,12,4,0},{8,8,48,1,0},{8,8,0,1,0},
        {24,8,6,3,0},{24,8,12,4,1},{24,8,48,1,1},{24,8,0,1,0}};
    int n=0;
    for (auto c:trials) {
        namespace probe=wi::flow::probe;
        probe::lanes=c.lane; probe::depth=c.depth; probe::limit=c.limit;
        probe::wait=c.wait; probe::shoulder=c.shoulder;
        compare(run,"trial"+std::to_string(++n),dense,north);
    }
}
