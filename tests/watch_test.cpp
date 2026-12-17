#include "wi/watch.hpp"
#include "wi/fleet.hpp"
#include <fstream>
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
    check(m.size()==maximum && count(m,Event::deploy)==2 && count(m,Event::decide)==2 &&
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

void disk(bool write) {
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
            std::cout<<"WATCH fixtures passed\n";
        }
    } catch (const std::exception& e) {
        std::cerr<<"WATCH failure: "<<e.what()<<"\n";
        return 1;
    }
}
