#include "wi/quicksave.hpp"
#include "wi/relay.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace wi;
using namespace wi::traffic;
constexpr Cell cut{13,8},detour{11,8},east{24,5},west{4,5};
void check(bool ok,const char* what) {
    if (!ok) throw std::runtime_error(what);
}

void inspect(const Fleet& f) {
    for (unsigned i=0;i<f.count();++i) {
        const auto& lane=f.lane(i);
        const auto& m=lane.current;
        check(legal(f.navigation(),m.from,m.to,f.closed()),"Entered a barrier");
        for (const auto& segment:lane.future)
            check(legal(f.navigation(),segment.from,segment.to,f.closed()),"Stale reservation");
        for (unsigned j=0;j<i;++j)
            check(separated(m,f.lane(j).current),"Swept collision");
        for (double u:{0.,.25,.5,.75,1.}) {
            const auto a=f.pose(i,u,false),b=f.pose(i,u,true);
            check(std::isfinite(b.degrees) && std::hypot(a.center.x-b.center.x,a.center.y-b.center.y)<.16,
                  "Unbounded curve");
        }
    }
}

void d01(const Grid& map) {
    const Cell start[]{map.start()};
    Dispatch d(map,start);
    check(d.order(1,east)==Result::accepted,"D01 start");
    for (int i=0;i<6;++i) d.tick();
    const auto& f=d.fleet();
    check(f.state()==State::moving,"D01 not in transit");
    const Cell isolated{23,11};
    const auto dest=resolve(map,f.lane(0).current.to,isolated,{});
    check(dest && *dest==Cell{20,11},"D01 fallback");
    check(d.order(1,isolated)==Result::accepted,"D01 redirect");
    const auto serial=d.serial();
    const auto old=f.lane(0);
    check(d.order(1,{30,17})==Result::outside && d.order(1,{10,7})==Result::blocked &&
          serial==d.serial() && d.pending() && old==f.lane(0),"D01 rejected replacement");
    bool adjacent=false;
    for (int t=0;t<250;++t) {
        d.tick(32);
        const auto& p=f.lane(0).current.to;
        if (!adjacent && f.state()==State::moving) {
            for (Cell offset:{Cell{1,0},Cell{-1,0},Cell{0,1},Cell{0,-1}}) {
                const Cell wall{p.x+offset.x,p.y+offset.y};
                if (!map.contains(wall) || map.passable(wall)) continue;
                const auto before=f.lane(0);
                check(d.order(1,wall)==Result::blocked && serial==d.serial() &&
                      f.lane(0)==before,"D01 adjacent wall replaced the route");
                adjacent=true;
                break;
            }
        }
        inspect(f);
    }
    check(adjacent && f.adjusted() && !d.failed() && f.state()==State::ready &&
          f.lane(0).current.to==*dest,"D01 arrival");
    std::cout<<"T03 D01: moving target=23,11 resolved=20,11 adjacent=kept outside=kept\n";
}

void edits(const Grid& g) {
    const Cell start[]{west};
    Dispatch d(g,start);
    check(d.order(1,{6,7})==Result::accepted,"Start diagonal");
    d.tick();
    const auto& f=d.fleet();
    const auto original=f.lane(0);
    check(original.current.duration==4,"Need diagonal test");
    for (Cell p:{Cell{4,5},Cell{5,6},Cell{4,6},Cell{5,5}})
        check(d.toggleBarrier(p)==Edit::busy,"Allowed edit on committed diagonal");
    for (Cell p:{gate,Cell{-1,8},Cell{30,8},Cell{10,5}})
        check(d.toggleBarrier(p)==Edit::invalid,"Allowed illegal edit");
    check(!d.version() && original==f.lane(0),"Rejected edit mutated route");
    check(d.toggleBarrier({2,5})==Edit::placed && !d.pending() && original==f.lane(0),
          "Remote edit interrupted movement");
    check(d.toggleBarrier({6,7})==Edit::placed && d.pending(),"Block assigned goal");
    for (int i=0;i<12;++i) { d.tick(); inspect(f); }
    check(f.state()==State::held && f.lane(0).orders.front()==Cell{6,7},"Lost held goal");
    check(d.order(1,{6,7})==Result::blocked && d.clearBarriers() && !d.clearBarriers(),
          "Goal edit or clear");
    for (int i=0;i<24;++i) { d.tick(); inspect(f); }
    check(f.state()==State::ready && f.lane(0).current.to==Cell{6,7},"Did not resume goal");
    Dispatch work(g,relay::massSides);
    check(work.crossing(),"Start column");
    work.tick(1);
    check(work.pending() && work.lastSlice()==1,"No unfinished request");
    const auto serial=work.serial();
    check(work.toggleBarrier(cut)==Edit::placed && work.serial()>serial &&
          !work.expanded(),"Failed cancellation");
    for (int t=0;t<10;++t) work.tick();
    check(work.fleet().state()==State::held && !work.failed(),"Closed route should wait");
    check(work.toggleGate() && work.clearBarriers(),"Independent closures");
    work.tick();
    check(work.fleet().state()==State::held && work.toggleGate(),"Gate was bypassed");
    for (int i=0;i<260;++i) { work.tick(); inspect(work.fleet()); }
    check(!work.failed() && !work.pending() && work.fleet().state()==State::ready,
          "Stale paths after reopening");
    for (unsigned i=0;i<column;++i)
        check(work.fleet().lane(i).current.to==relay::massSides[(i+column/2)%column],"Wrong destination");
    std::cout<<"T03 barriers: diagonal=4 held_goal=1 cancelled=1 arrived=24\n";
}

struct Run {
    Session sim;
    ux::Squad team;
    TrialView camera{};
    Nanoseconds now=0;
    explicit Run(const Grid& g):sim(g),team(g) {
        sim.reset(0);
        check(team.deploy(g,size,false,false),"Spawn");
        team.slowPlan=true;
    }
    std::string save() const { return QuickSave::encode(sim,team,camera); }
    SaveResult restore(const std::string& bytes) {
        return QuickSave::decode(bytes,sim,team,camera,now);
    }
    void tick(unsigned t) {
        // Forty trips across the choke point in alternating directions.
        const auto local=t%250;
        const auto eastbound=(t/250)%2==0;
        if (local==0) {
            check(team.barrier(detour)==Edit::placed,"Place detour");
            check(team.order(sim.world().map(),eastbound?east:west,false)==Result::accepted,"Command");
        }
        if (local==1) check(team.barrier(cut)==Edit::placed,"Cut road");
        if (local==8) {
            check(team.fleet()->state()==State::held,"Missing hold");
            check(team.barrier(cut)==Edit::removed,"Open road");
        }
        if (local==200) {
            check(team.fleet()->state()==State::ready && team.rover(0).at==(eastbound?east:west),
                  "Missed arrival");
            check(team.clearBarriers(),"Clear road");
        }
        now+=StepClock::period;
        team.advance(sim.update(now));
        check(!team.dispatch()->failed() && team.dispatch()->lastSlice()<=team.budget(),
              "Invalid result or search budget");
    }
};

void replay(const Grid& g) {
    Run a(g),b(g);
    unsigned restores=0,planning=0,held=0,driving=0;
    std::ofstream csv("t03-checkpoints.csv");
    csv<<"tick,version,serial,bytes,digest,restores\n";
    for (unsigned t=0;t<10000;++t) {
        a.tick(t); b.tick(t);
        inspect(*a.team.fleet());
        const auto bytes=a.save();
        if (bytes!=b.save()) {
            std::cerr<<"First mismatch at "<<t+1<<'\n';
            for (unsigned i=0;i<size;++i) if (a.team.fleet()->lane(i)!=b.team.fleet()->lane(i))
                std::cerr<<"Lane "<<i+1<<'\n';
            throw std::runtime_error("Diverging replay");
        }
        const auto phase=t%250;
        if (phase==2 || phase==8 || phase==25) {
            if (a.team.dispatch()->pending()) ++planning;
            else if (a.team.fleet()->state()==State::held) ++held;
            else if (a.team.fleet()->state()==State::moving) ++driving;
            if (t==2) {
                auto corrupt=bytes;
                corrupt.at(31)^=1;
                check(b.restore(corrupt)==SaveResult::damaged && b.save()==bytes,
                      "Damaged barrier section changed the session");
            }
            b.now+=17*StepClock::period;
            check(b.restore(bytes)==SaveResult::ok && b.save()==bytes,"Mid-session restore");
            ++restores;
        }
        if ((t+1)%100==0) {
            std::uint64_t h=14695981039346656037ULL;
            for (unsigned char c:bytes) h=(h^c)*1099511628211ULL;
            csv<<t+1<<','<<a.team.dispatch()->version()<<','<<a.team.dispatch()->serial()
               <<','<<bytes.size()<<','<<h<<','<<restores<<'\n';
        }
    }
    check(csv.good() && planning && held && driving && restores==120,"Missing checkpoint phase");
    std::cout<<"T03 replay: ticks=10000 samples=100 restores="<<restores<<" planning="
             <<planning<<" held="<<held<<" driving="<<driving<<" arrivals=40\n";
}
}
int main(int argc,char** argv) {
    try {
        check(argc==3,"T01 and UX01 maps required");
        std::ifstream first(argv[1]),second(argv[2]);
        const wi::Grid g(second);
        d01(wi::Grid(first));
        edits(g);
        replay(g);
    } catch (const std::exception& ex) {
        std::cerr<<"T03 acceptance error: "<<ex.what()<<'\n';
        return 1;
    }
}
