#include "wi/watch.hpp"
#include "wi/fleet.hpp"
#include <fstream>
#include <set>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
using namespace wi;
using namespace wi::watch;
void check(bool test,const std::string& msg) { if (!test) throw std::runtime_error(msg); }
void advance(Match& m,Step t) {
    while (m.clock()<t && m.outcome()==Outcome::active) m.tick();
    check(m.clock()==t,"unexpected mission end");
}
int count(const Match& m,Event kind) {
    int n=0;
    for (auto& e:m.log()) if (e.event==kind) ++n;
    return n;
}
void defend(Match& m) { check(m.send({Verb::move,m.living(),line}),"defend"); }

void audit(const Match& m) {
    const auto body=[&](int i) {
        const auto& u=m.unit(i);
        return atlas::Body{depot::pixel(u.at),depot::pixel(u.next),atlas::Kind::infantry,0};
    };
    for (int i=0;i<m.size();++i) {
        const auto& a=m.unit(i);
        if (!a.alive()) continue;
        check(a.at!=relay && a.next!=relay && ground().clear(body(i).start,body(i).end,6),"terrain");
        if (a.target>=0 && a.target!=tower)
            check(a.target<m.size() && m.unit(a.target).alive() && (i<guards)!=(a.target<guards),"target owner");
        for (int j=0;j<i;++j) if (m.unit(j).alive())
            check(atlas::safePair(body(i),body(j)),"overlapping movement");
    }
}
void run(Match& m,Outcome want) {
    while (m.outcome()==Outcome::active && m.clock()<5000) {
        m.tick();
        audit(m);
    }
    if (want!=m.outcome()) {
        std::cerr<<"seed="<<m.seed()<<" t="<<m.clock()<<" hp="<<m.baseHP()<<" wave="<<m.wave()
                 <<" alive="<<m.enemies()<<" guards="<<m.living()<<"\n";
        for (int i=0;i<m.size();++i) {
            const auto& u=m.unit(i);
            std::cerr<<i<<" hp="<<u.hp<<" at="<<u.at.x<<","<<u.at.y<<" order="<<int(u.order)<<"\n";
        }
        throw std::runtime_error("wrong outcome");
    }
    const auto final=m;
    m.tick();
    check(!m.send({Verb::hold,squad}) && final==m,"result not frozen");
    check(count(m,Event::won)+count(m,Event::lost)==1,"terminal event");
    unsigned serial=0;
    Step prior=0;
    for (const auto& e:m.log()) {
        check(e.serial==++serial && e.tick>=prior && e.tick<=m.clock(),"event order");
        prior=e.tick;
    }
}

void delivery() {
    Match m;
    defend(m);
    advance(m,335);
    check(m.credits()==100 && !m.enabled() && m.log().empty(),"premature decision");
    m.tick();
    check(m.credits()==102 && !m.enabled() && !m.firstDecision(),"same-step receipt");
    m.tick();
    check(m.enabled() && m.due()==338 && m.rng()==m.seed(),"edge");
    m.tick();
    check(m.firstDecision()==338 && m.due()==339 && m.size()==guards,"decision");
    m.tick();
    check(m.wave()==1 && m.enemies()==3 && m.log().size()==3,"initial deployment");
    check(m.log()[0].tick==337 && m.log()[1].tick==338 && m.log()[2].tick==339,"D03 event timing");
    run(m,Outcome::won);
    check(m.size()==guards+m.rules().forces() && count(m,Event::deploy)==2 && count(m,Event::decide)==2 &&
          count(m,Event::open)==1 && m.baseHP()>0 && m.credits()>=108,"mission goals");
    Match loss;
    run(loss,Outcome::lost);
    check(loss.baseHP()==0 && loss.enemies()>0,"loss");
    std::cout<<"WATCH income=336 edge=337 decision=338 wave=339 victory="<<m.clock()
             <<" defeat="<<loss.clock()<<" events="<<m.log().size()<<"\n";
}
void switches() {
    Match m(Mode::manual,17);
    advance(m,900);
    check(!m.enabled() && !m.firstDecision() && m.size()==guards && m.log().empty() &&
          m.rng()==17 && m.credits()==111,"disabled trigger");
    auto flip=[&] {
        check(m.send({Verb::toggle}) && !m.send({Verb::toggle}),"double switch");
        m.tick();
    };
    flip(); flip();
    advance(m,920);
    check(m.rng()==17 && !m.firstDecision() && !m.wave(),"cancelled decision");
    defend(m);
    flip();
    m.tick();
    check(m.firstDecision()==922 && m.size()==guards,"manual decision");
    flip();
    check(!m.enabled() && m.wave()==1,"committed order dropped");
    const auto stream=m.rng();
    advance(m,1750);
    check(m.wave()==1 && m.rng()==stream && !m.enemies(),"wave while disabled");
    flip();
    run(m,Outcome::won);
    check(count(m,Event::decide)==2 && count(m,Event::deploy)==2,"duplicate wave");
}
void commands() {
    Match m;
    auto start=m;
    check(!m.send({Verb::toggle}) && !m.send({Verb::move,squad,relay}) &&
          !m.send({Verb::move,8,line}) && !m.send({Verb::move,squad,{17,6}}) &&
          !m.send({Verb::attack,squad,{},0}) && !m.send({Verb::attack,1,{},3}) && m==start,"invalid orders");
    check(!clearShot({15,6},{19,6},5) && clearShot({9,6},{14,6},5) && !clearShot({9,6},{15,6},5),"line of fire");
    defend(m);
    m.tick();
    check(m.unit(0).moving() && m.unit(0).gait.pose(1).walking(),"no stride");
    const auto end=m.unit(0).next;
    check(m.send({Verb::hold,1}),"stop");
    advance(m,beat+1);
    check(m.unit(0).at==end && !m.unit(0).moving() && !m.unit(0).gait.pose(1).walking(),"stopped gait");
    check(m.send({Verb::retreat,1}),"retreat");
    advance(m,100);
    check(m.unit(0).at==Cell{1,2},"return");
    defend(m);
    advance(m,340);
    check(m.send({Verb::attack,1,{},3}),"attack order");
    while (m.clock()<1000 && m.unit(3).alive() && m.outcome()==Outcome::active) {
        m.tick();
        audit(m);
    }
    check(!m.unit(3).alive() && !m.send({Verb::attack,1,{},3}) && m.unit(0).target!=3,"stale target");
}

void replay() {
    for (unsigned seed=1;seed<=32;++seed) {
        Match a(Mode::delivery,seed),b=a;
        defend(a); defend(b);
        for (int i=0;i<4000 && a.outcome()==Outcome::active;++i) {
            a.tick(); b.tick();
            check(a==b,"repeat diverged at "+std::to_string(a.clock()));
        }
        check(a.outcome()==Outcome::won,"seed failed");
    }
    Match m(Mode::manual,41);
    defend(m);
    advance(m,456);
    check(m.send({Verb::toggle}),"pending toggle");
    for (Step t:{456,457,458,459,500,740}) {
        advance(m,t);
        Match copy;
        const auto bytes=m.save();
        check(copy.restore(bytes) && m==copy && copy.save()==bytes,"switch checkpoint");
        auto bad=bytes;
        bad[0]='!';
        check(!copy.restore(bad) && !copy.restore(bytes.substr(0,bytes.size()-1)) && copy==m,"bad save replaced session");
        Match original=m;
        while (copy.outcome()==Outcome::active && copy.clock()<5000) {
            copy.tick(); original.tick();
            check(copy==original,"checkpoint divergence");
        }
        check(copy.outcome()==Outcome::won && count(copy,Event::deploy)==2,"repeated wave");
    }
    std::cout<<"WATCH repeated_seeds=32 manual_checkpoints=6\n";
}

void ruleTests() {
    auto op=operation(Mode::beacon);
    check(validate(op).empty(),"invalid shipped rules");
    auto bad=op;
    bad.rules[0].required=16;
    check(!validate(bad).empty(),"missing dependency");
    bad=op; bad.rules[1].required=3;
    check(!validate(bad).empty(),"recursive action");
    bad=op; bad.rules[0].effect=Effect(77);
    check(!validate(bad).empty(),"unknown effect");
    bad=op; bad.rules[0].id=bad.rules[1].id;
    check(!validate(bad).empty(),"duplicate action");
    Script script;
    auto finish=script.run(op,{110,0,true,true,true},1,true);
    check(finish.count==1 && finish.fired[0].effect==Effect::defeat,"terminal order");
    op.rules.clear();
    for (int i=1;i<=8;++i) op.rules.push_back({i,When::timer,Effect::report,2,0,i});
    check(validate(op).empty(),"test limits");
    Script a;
    const auto batch=a.run(op,{},2,false);
    check(batch.count==4 && batch.delayed && batch.fired[0].id==8 && a.overloads==1,"budget");
    check(a.run(op,{},3,false).count==4 && !a.run(op,{},4,false).count,"deferred rules");
}
void opening(Match& m) {
    defend(m);
    if (m.scenario()==Mode::beacon) check(m.send({Verb::move,2,outpost}),"send scout");
}
void patrol() {
    Match m(Mode::passes);
    check(!m.sight(Side::west).explored({22,5}) && !m.sight(Side::east).visible(line),"initial fog");
    check(m.send({Verb::move,1,{13,4}}),"scout");
    advance(m,290);
    check(m.sight(Side::west).visible({13,4}) && m.sight(Side::west).visible({12,2}) &&
          !m.sight(Side::west).visible({17,6}),"visibility or rock occlusion");
    check(m.send({Verb::retreat,1}),"return scout");
    advance(m,560);
    check(!m.sight(Side::west).visible({13,4}) && m.sight(Side::west).explored({13,4}),"shroud memory");
    defend(m);
    while (!m.wave() && m.clock()<1600) m.tick();
    const auto snapshot=m.intel();
    check(m.wave()==1 && m.enemies()==3 && !snapshot.contacts &&
          !snapshot.units[guards].alive() && !m.spotted(Side::east,0),"hidden snapshot");
    for (int j=0;j<snapshot.lines;++j)
        check(snapshot.feed[j].event!=Event::deploy && snapshot.feed[j].event!=Event::group &&
              snapshot.feed[j].event!=Event::decide,"fog event leak");
    check(!m.send({Verb::attack,squad,{},guards}) &&
          !m.accepts(Side::east,{Verb::attack,1u<<guards,{},0}) &&
          !m.accepts(Side::east,{Verb::move,1,line}) &&
          !m.accepts({Verb::move,1u<<guards,line}),"unauthorized target");
    while (m.clock()<1700 && !m.intel().contacts) m.tick();
    check(m.intel().contacts>0,"no contact");
    for (int i=guards;i<m.size();++i) if (m.spotted(Side::west,i)) {
        check(m.send({Verb::attack,1,{},i}),"visible attack");
        break;
    }
    Match scout(Mode::beacon);
    opening(scout);
    advance(scout,250);
    check(scout.progress()>0 && !scout.connected(),"capture progress");
    check(scout.send({Verb::retreat,2}),"break capture");
    advance(scout,310);
    check(scout.progress()==0,"uncontested time reset");
    Match timeout(Mode::beacon);
    defend(timeout);
    run(timeout,Outcome::lost);
    check(timeout.clock()==timeout.rules().deadline && timeout.timedOut() && timeout.baseHP()>0,"missed deadline");
}
void books(const Match& m) {
    const auto& ai=m.commandPost();
    const auto& yard=ai.rear;
    const auto& bank=yard.funds();
    int income=0,expense=0;
    for (const auto& r:yard.depot().ledger()) income+=r.amount;
    for (const auto& p:yard.log()) {
        if (p.type==depot::Line::charge) expense+=p.amount;
        check(p.balance>=p.reserved && p.reserved>=0 && p.refundable>=0,"credit underflow");
    }
    check(bank.balance==100+income-expense && !bank.reserved && !bank.refundable &&
          income>0 && expense==124 && yard.powered() && yard.queue().empty(),"ledger mismatch");
    check(ai.queued==12 && ai.used==12 && ai.divisions==6 && yard.produced()==12 &&
          m.size()==maximum && m.wave()==3 && count(m,Event::deploy)==3 &&
          count(m,Event::group)==6 && !count(m,Event::delayed),"incorrect transport release");
    std::set<int> serials;
    for (int i=guards;i<m.size();++i) {
        const auto& u=yard.vehicles()[i-guards];
        check(u.parked() && u.id==m.unit(i).transport && serials.insert(u.id).second,"reused ride");
    }
}
void disruption() {
    Commander ai;
    auto& yard=ai.rear;
    const auto& ops=operation(Mode::passes);
    auto disrupt=[&](depot::Action action) {
        check(yard.send(action)==depot::Result::ok,"inject disruption");
    };
    disrupt({depot::Act::grid});
    disrupt({depot::Act::gate});
    disrupt({depot::Act::dockGate});
    disrupt({depot::Act::truck,depot::Product::silo,{int(depot::Command::stop),0},0});
    bool canceled=false;
    for (Step t=1;t<=4000;++t) {
        ai.plan(t,ops);
        if (t==1) { // Another subsystem restores power before the queued toggle.
            check(!yard.gridOn() && ai.dispatch==2 && ai.issued==0,"early AI command");
            disrupt({depot::Act::grid});
        }
        if (t==2) check(yard.gridOn() && ai.issued==0,"redundant grid toggle");
        if (!canceled && yard.produced()==3 && !yard.queue().empty()) {
            disrupt({depot::Act::cancelUnit,depot::Product::silo,{},yard.queue().front().id});
            canceled=true;
        }
        yard.tick();
        if (ai.ready(ops.forces())) break;
    }
    check(canceled && ai.ready(12) && ai.queued==12 && yard.queue().empty() &&
          yard.produced()==12 && !yard.gateClosed() && !yard.depot().plant(0).gateClosed &&
          yard.depot().truck(0).job!=depot::Job::stopped && yard.powered() &&
          !yard.funds().reserved && !yard.funds().refundable,"industrial interruption");
    std::cout<<"FRONT recovery="<<yard.depot().clock()<<" power=ok haul=ok gates=ok cancelled=ok\n";
}
// Digest all ordered combat events and production postings, not wall time.
std::uint64_t fingerprint(const Match& m) {
    std::uint64_t hash=14695981039346656037ull;
    auto append=[&](std::uint64_t v) {
        for (int j=0;j<8;++j,v>>=8) hash=(hash^(v&255))*1099511628211ull;
    };
    for (const auto& e:m.log()) {
        append(e.tick); append(e.serial); append(int(e.event)); append(e.actor); append(e.value);
    }
    for (const auto& row:m.commandPost().rear.log()) {
        append(row.tick); append(row.seq); append(int(row.type)); append(row.source);
        append(row.amount); append(row.balance); append(row.reserved); append(row.refundable);
    }
    return hash;
}
void operations() {
    disruption();
    ruleTests();
    patrol();
    Match loss(Mode::passes);
    run(loss,Outcome::lost);
    std::cout<<"FRONT unguarded="<<loss.clock()<<" deadline="<<operation(Mode::beacon).deadline<<"\n";
    for (Mode mode:{Mode::passes,Mode::beacon}) {
        std::uint64_t flight=0;
        std::set<std::uint64_t> variations;
        for (unsigned seed=1;seed<=32;++seed) {
            Match a(mode,seed),b(mode,seed);
            opening(a); opening(b);
            for (int j=0;j<5000 && a.outcome()==Outcome::active;++j) {
                a.tick(); b.tick();
                if (a.clock()%beat==1 || (!a.log().empty() && a.log().back().tick==a.clock())) audit(a);
                if (a.clock()%60==0) check(a==b,"campaign replay mismatch");
            }
            run(a,Outcome::won);
            check(a==b && a.intel()==b.intel(),"campaign end mismatch");
            books(a);
            const auto signature=fingerprint(a);
            flight=(flight*16777619u)^signature;
            variations.insert(signature);
            if (mode==Mode::beacon) check(a.connected() && count(a,Event::linked)==1 &&
                count(a,Event::report)==2,"station not connected");
            if (seed==1) {
                std::cout<<"FRONT mission="<<int(mode)<<" win="<<a.clock()<<" hp="<<a.baseHP()
                         <<" used="<<a.commandPost().used<<" orders="<<a.commandPost().issued
                         <<" groups="<<a.commandPost().divisions<<" events="<<a.log().size();
                for (const auto& e:a.log()) if (e.event==Event::deploy || e.event==Event::linked)
                    std::cout<<(e.event==Event::deploy?" wave=":" link=")<<e.tick;
                std::cout<<"\n";
            }
        }
        check(variations.size()>1,"seed never changed the route");
        std::cout<<"FRONT mission="<<int(mode)<<" event_ledger_hash="<<flight
                 <<" distinct="<<variations.size()<<"\n";
    }
    std::cout<<"FRONT repeat=64 ledger=ok fog=ok rules=ok\n";
}
void campaignDisk(bool write) {
    int n=0;
    for (Mode mode:{Mode::passes,Mode::beacon}) {
        Match original(mode,17);
        opening(original);
        for (Step t:{1,2,49,159,240,336,359,360,361,560,800,1130,1740,2230}) {
            advance(original,t);
            auto bytes=original.save();
            auto path=std::string("front-")+std::to_string(++n)+".sav";
            if (write) {
                std::ofstream out(path,std::ios::binary|std::ios::trunc);
                out<<bytes;
                out.close();
                check(bool(out),"save front");
            } else {
                std::ifstream in(path,std::ios::binary);
                const std::string disk{std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
                Match restored;
                check(restored.restore(disk) && restored==original && disk==bytes &&
                      restored.intel()==original.intel(),"restore rear or intel");
                Match a=original;
                while (a.outcome()==Outcome::active && a.clock()<5000) { a.tick(); restored.tick(); }
                check(restored==a && a.outcome()==Outcome::won,"campaign resume");
                books(restored);
            }
        }
    }
    if (!write) std::cout<<"FRONT cross_process="<<n<<"\n";
}

void disk(bool write) {
    campaignDisk(write);
    Match reference;
    defend(reference);
    for (Step t:{335,336,337,338,339,605}) {
        advance(reference,t);
        auto path=std::string("watch-")+std::to_string(t)+".sav";
        if (write) {
            std::ofstream out(path,std::ios::binary|std::ios::trunc);
            out<<reference.save();
            out.close(); check(bool(out),"disk save");
        } else {
            std::ifstream in(path,std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
            Match copy(Mode::manual,99);
            check(copy.restore(bytes) && reference==copy,"disk load");
            auto forward=reference;
            run(copy,Outcome::won);
            run(forward,Outcome::won);
            check(copy==forward && copy.firstDecision()==338 && count(copy,Event::deploy)==2,"disk replay");
        }
    }
    if (!write) std::cout<<"WATCH disk_checkpoints=6\n";
}
}
int main(int argc,char** argv) {
    try {
        if (argc==2) {
            const std::string mode=argv[1];
            check(mode=="--write" || mode=="--read","disk mode");
            disk(mode=="--write");
        } else {
            delivery();
            switches();
            commands();
            replay();
            operations();
            std::cout<<"WATCH fixtures passed\n";
        }
    } catch (const std::exception& e) {
        std::cerr<<"WATCH failure: "<<e.what()<<"\n";
        return 1;
    }
}
