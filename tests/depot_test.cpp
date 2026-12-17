#include "wi/depot.hpp"
#include "wi/fleet.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace wi;
using namespace wi::depot;

void check(bool value,const char* why) {
    if (!value) throw std::runtime_error(why);
}

void audit(const Depot& d) {
    static const auto terrain=site();
    const auto& bank=d.account();
    int remaining=0,income=0;
    Step id=0,last=0;
    for (const auto& r:d.ledger()) {
        check(r.id==++id && r.tick>=last && r.tick<=d.clock(),"transaction sequence");
        last=r.tick;
        check(r.truck>=0 && r.truck<d.size() && r.plant>=0 && r.plant<d.plantCount(),"bad attribution");
        check(r.amount>0 && r.amount<=2,"invalid batch");
        income+=r.amount;
        check(r.balance==openingBalance+income,"incorrect running balance");
    }
    check(bank.available()==bank.balance && bank.room()>=0 && bank.balance==openingBalance+income,"bad funds");
    auto body=[&](int i) {
        const auto& a=d.truck(i);
        return atlas::Body{pixel(a.at),pixel(a.next),atlas::Kind::miner,0};
    };
    for (int i=0;i<d.size();++i) {
        const auto& a=d.truck(i);
        check(a.ore>=0 && a.cargo>=0 && a.cargo<=loadLimit,"negative stock or excess payload");
        remaining+=a.ore+a.cargo;
        check((a.job==Job::queued)==(a.ticket!=0),"orphan ticket");
        if (a.plant>=0) check(a.plant<d.plantCount() && d.plant(a.plant).online,"stale factory");
        if (a.job==Job::entering || a.job==Job::unloading || a.job==Job::leaving)
            check(a.plant>=0 && d.plant(a.plant).owner==i,"missing dock lease");
        if (a.job==Job::unloading) check(a.at==dock(a.plant) && a.cargo>0,"remote unloading");
        check(terrain.clear(body(i).start,body(i).end,body(i).radius()),"wall");
        for (int j=0;j<i;++j) check(atlas::safePair(body(i),body(j)),"collision");
    }
    for (int p=0;p<d.plantCount();++p) {
        const int owner=d.plant(p).owner;
        if (owner>=0) check(d.truck(owner).plant==p && d.plant(p).online,"orphan lease");
        int occupied=0;
        for (int i=0;i<d.size();++i)
            occupied+=d.truck(i).at==dock(p) || d.truck(i).next==dock(p);
        check(occupied<=1,"shared entrance");
    }
    check(remaining+income==(d.size()==2?40:24),"conservation");
}

void step(Depot& d) {
    const auto before=d;
    d.tick();
    audit(d);
    std::array<int,3> credited{};
    for (auto k=before.ledger().size();k<d.ledger().size();++k) {
        const auto& r=d.ledger()[k];
        check(r.tick==d.clock() && before.plant(r.plant).owner==r.truck &&
              before.truck(r.truck).at==dock(r.plant),"receipt for wrong tick or owner");
        credited[r.truck]+=r.amount;
    }
    for (int i=0;i<d.size();++i) {
        const auto& a=before.truck(i);
        const auto& b=d.truck(i);
        check(a.ore+a.cargo==b.ore+b.cargo+credited[i],"unbalanced vehicle");
    }
}

template<class F> void until(Depot& d,F predicate) {
    for (int t=0;t<5000;++t) {
        if (predicate()) return;
        step(d);
    }
    throw std::runtime_error("timeout at tick "+std::to_string(d.clock()));
}

void report(const char* name,const Depot& d) {
    Step total=0;
    for (int i=0;i<d.size();++i) {
        const auto& a=d.truck(i);
        check(a.job==Job::idle && a.at==pit(i) && !a.ore && !a.cargo,"final position");
        total+=a.total;
        std::cout<<"DEPOT "<<name<<" truck="<<i+1<<" wait="<<a.total<<" peak="<<a.peak
                 <<" reason="<<int(a.peakCause)<<" at="<<a.peakAt.x<<","<<a.peakAt.y
                 <<" episodes="<<a.episodes<<" yields="<<a.yields<<"\n";
    }
    for (const auto& r:d.ledger())
        std::cout<<"RECEIPT "<<name<<" #"<<r.id<<" t="<<r.tick<<" truck="<<r.truck+1
                 <<" plant="<<char('A'+r.plant)<<" +"<<r.amount<<" balance="<<r.balance<<"\n";
    std::cout<<"DEPOT "<<name<<" finish="<<d.clock()<<" first="<<d.ledger().front().tick
             <<" wait="<<total<<" p95="<<d.wait95()<<" balance="<<d.account().balance<<"\n";
}

void shared() {
    Depot d,repeat;
    auto initial=d;
    check(d.preview(-1,Command::stop)==Answer::unknownTruck &&
          d.order(0,Command::deliver,0)==Answer::empty &&
          d.order(0,Command::deliver,1)==Answer::unknownPlant &&
          !d.setOnline(-1,true) && !d.closeExit(1,true) && d==initial,"rejected order mutated state");
    int full=0;
    while (!d.done() && d.clock()<5000) {
        if (!d.account().room()) {
            check(d.account().balance==111 && d.ledger().size()==6 && d.ledger().back().amount==1,"partial credit");
            check(d.truck(1).cargo==5 && d.plant(0).owner==1,"partial load lost");
            if (++full==301) check(d.expand() && repeat.expand(),"expand");
        }
        step(d);
        repeat.tick();
        check(d==repeat,"shared replay");
    }
    check(d.done() && full==301 && d.account().balance==140 && d.wait95()==300 && d.truck(1).peak==300,"storage recovery");
    report("shared",d);
}

Depot compare(bool manual) {
    Depot d(Trial::d02),repeat=d;
    check(d.truck(0).ticket==1 && d.truck(1).ticket==2 && d.truck(2).plant==0,"D02 setup");
    for (Depot* s:{&d,&repeat}) {
        if (manual) check(s->order(2,Command::deliver,1)==Answer::accepted,"override");
        check(s->order(1,Command::deliver,0)==Answer::accepted && s->truck(1).ticket==2,"duplicate click");
    }
    until(d,[&] {
        check(d==repeat,"D02 replay");
        if (d.done()) return true;
        repeat.tick();
        return false;
    });
    int far=0;
    for (const auto& r:d.ledger()) {
        check(r.plant==int(manual && r.truck==2),"wrong factory");
        if (r.plant==1) far+=r.amount;
        if (!manual) check(r.truck==int((r.id-1)/4),"FIFO");
    }
    check(far==(manual?8:0) && d.account().balance==124,"D02 income");
    report(manual?"manual":"auto",d);
    return d;
}

void interruptions() {
    Depot d(Trial::d02);
    d.closeExit(0,true);
    until(d,[&]{return d.truck(0).waiting==Wait::exit;});
    for (int t=0;t<180;++t) step(d);
    check(d.account().balance==108 && d.plant(0).owner==0 && d.truck(1).waiting==Wait::line,"gate bypass");
    d.order(0,Command::stop);
    check(d.plant(0).owner<0,"stop kept lease");
    d.order(0,Command::automatic);
    step(d);
    check(d.truck(0).waiting==Wait::exit,"restart bypassed gate");
    d.closeExit(0,false);
    until(d,[&]{return d.done();});
    check(d.account().balance==124,"lost after opening gate");

    Depot outage;
    until(outage,[&]{return outage.account().balance==102;});
    outage.setOnline(0,false);
    auto copy=outage;
    check(outage.order(0,Command::deliver,0)==Answer::offline && outage==copy,"offline order");
    for (int t=0;t<180;++t) step(outage);
    check(outage.account().balance==102 && outage.plant(0).owner<0 &&
          outage.truck(0).waiting==Wait::offline && outage.truck(0).cargo==6,"lost cargo offline");
    outage.setOnline(0,true);
    outage.expand();
    until(outage,[&]{return outage.done();});
    check(outage.account().balance==140,"outage recovery");

    Depot hand(Trial::d02);
    until(hand,[&]{return hand.truck(0).work==transferTime-1;});
    hand.order(0,Command::deliver,1);
    hand.order(1,Command::stop);
    check(hand.plant(0).owner<0 && !hand.truck(1).ticket,"cancellation");
    step(hand);
    check(hand.ledger().empty(),"stale credit");
    until(hand,[&]{return hand.truck(0).cargo==6;});
    // Both plants post on the same tick. The last receipt can belong to
    // another truck, so match the entire batch by truck and destination.
    int redirected=0,nearby=0;
    for (const auto& r:hand.ledger()) {
        if (r.truck==0) {
            check(r.plant==1 && r.tick==hand.clock(),"manual destination lost");
            redirected+=r.amount;
        }
        if (r.tick==hand.clock() && r.truck==2 && r.plant==0) nearby+=r.amount;
    }
    check(redirected==2 && nearby==2,"concurrent deposits");
    std::cout<<"DEPOT simultaneous tick="<<hand.clock()<<" truck1-B="<<redirected
             <<" truck3-A="<<nearby<<"\n";
    hand.setOnline(1,false);
    hand.order(1,Command::automatic);
    until(hand,[&]{return hand.done();});
    int b=0;
    for (const auto& r:hand.ledger()) if (r.plant==1) b+=r.amount;
    check(b==2 && hand.account().balance==124,"failover credited twice");

    Depot light;
    until(light,[&]{return light.truck(0).cargo==3;});
    light.order(0,Command::deliver,0);
    light.expand();
    until(light,[&]{return light.done();});
    check(light.ledger()[0].amount==2 && light.ledger()[1].amount==1 &&
          light.account().balance==140,"partial harvest");

    Depot moving(Trial::d02);
    step(moving);
    check(moving.truck(2).moving(),"no leg");
    moving.order(2,Command::deliver,1);
    until(moving,[&]{return moving.done();});
    for (const auto& r:moving.ledger()) if (r.truck==2) check(r.plant==1,"stale route");
}

// Unsigned wraparound deliberately matches the portable fixture generator.
void recover(unsigned seed) {
    Depot d(seed%2?Trial::d02:Trial::shared);
    d.expand();
    unsigned state=seed;
    auto choose=[&](int n) {
        state=1664525u*state+1013904223u;
        return int((state>>8)%unsigned(n));
    };
    for (int t=0;t<700 && !d.done();++t) {
        if (t%17==0) {
            const int action=choose(6);
            const int i=choose(d.size());
            const int p=choose(d.plantCount());
            switch (action) {
                case 0: d.setOnline(p,!d.plant(p).online); break;
                case 1: d.closeExit(p,!d.plant(p).gateClosed); break;
                case 2: d.order(i,Command::stop); break;
                case 3: d.order(i,Command::automatic); break;
                default: d.order(i,Command::deliver,p); break;
            }
        }
        step(d);
    }
    if (!d.done()) {
        for (int p=0;p<d.plantCount();++p) {
            d.setOnline(p,true);
            d.closeExit(p,false);
        }
        for (int i=0;i<d.size();++i) d.order(i,Command::automatic);
        until(d,[&]{return d.done();});
    }
    check(d.account().balance==(seed%2?124:140),"recovery balance");
    for (int i=0;i<d.size();++i) check(d.truck(i).at==pit(i),"recovery parking");
}
}
int main() {
    try {
        shared();
        auto a=compare(false);
        auto b=compare(true);
        check(a.ledger().front().tick==b.ledger().front().tick,"manual altered first return");
        interruptions();
        for (unsigned seed=1;seed<=256;++seed) {
            try { recover(seed); }
            catch (...) {
                std::cerr<<"DEPOT failing seed "<<seed<<"\n";
                throw;
            }
        }
        std::cout<<"DEPOT fixtures passed\n";
    } catch (const std::exception& e) {
        std::cerr<<"DEPOT failure: "<<e.what()<<"\n";
        return 1;
    }
}
