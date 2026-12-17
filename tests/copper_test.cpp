#include "wi/copper.hpp"
#include <iostream>
#include <fstream>
#include <set>
#include <stdexcept>

namespace {
using namespace wi;
using namespace wi::copper;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void opening(Session& s) {
    require(s.send(Order::automatic),"auto");
    require(s.send(Order::move,1,pump[0]) && s.send(Order::move,4,pump[1]),"capture");
    s.teams[0].assign(s.world,5);
    s.teams[9].assign(s.world,2);
    s.selected=5; s.speed=2;
}
void audit(const Session& s) {
    const auto& w=s.world;
    std::set<int> places;
    std::set<Word> ids;
    for (const auto& a:w.units) if (a.active()) {
        require(terrain().open(a.at.x,a.at.y) && a.at!=hq[0] && a.at!=hq[1],"terrain");
        require(places.insert(a.at.x+cols*a.at.y).second && ids.insert(a.serial).second,"collision");
        if (w.rule==Rule::cardinal) require(squareDistance(a.at,a.from)<=1,"diagonal on four-way map");
    }
    for (const auto& b:w.base)
        require(b.credits>=0 && b.credits==100+b.earned-b.spent && b.spent==(b.built+b.queue)*price,"accounting");
    require(!(s.selected&~w.live()),"selection");
}
void play(Session& s,Word start=1200) {
    while (s.world.tick<9000 && s.world.result==Result::live) {
        if (s.world.tick>=start && !(s.world.tick%180)) s.send(Order::assault,s.world.live());
        s.advance();
        if (s.world.tick%beat==1) audit(s);
    }
}
void checkSave(Session& s) {
    const auto buf=pack(s);
    Session other;
    require(unpack(buf,other).empty() && other==s && buf==pack(other),"round trip");
    for (auto pos:{0u,8u,12u,22u,105u,unsigned(buf.size()-1)}) {
        auto bad=buf; bad[pos]^=1;
        require(!unpack(bad,other).empty() && other==s,"corrupt slot");
    }
    require(!unpack(buf.substr(0,buf.size()-3),other).empty() && other==s,"truncation");
    require(!unpack(buf+"!",other).empty() && other==s,"trailing bytes");
}
void endurance() {
    // P4: keep the vehicles on guard around the crossings, with no final HQ rush.
    Session a(Rule::octile,1);
    opening(a);
    Session b=a;
    for (Word t=1;t<=10000;++t) {
        a.advance(); b.advance();
        if (t==5013) {
            Session restart;
            require(unpack(pack(b),restart).empty() && b==restart,"P4 restore");
            b=std::move(restart);
        }
        if (t%100==0 && (a!=b || a.world.tick!=t)) {
            std::cerr<<"COPPER P4 stopped at "<<t<<" world="<<a.world.tick<<"\n";
            throw std::runtime_error("P4 interval");
        }
    }
    Session again(a.world.rule,a.world.seed);
    while (again.world.tick<10000) require(again.playbackFrame(a),"P4 replay");
    require(again.playbackFrame(a) && a.checks.size()==100,"P4 final");
    std::cout<<"COPPER P4 tick="<<a.world.tick<<" restored=5013 checks="<<a.checks.size()
             <<" hash="<<signature(a.world)<<"\n";
}
void driving() {
    Session s(Rule::drive,17);
    require(s.send(Order::move,1,{4,7}),"route to queue");
    while (s.world.tick<125) s.advance();
    const auto& motor=s.world.units[0].motor;
    require(motor.wait>0 && motor.yields && !motor.speed,"waiting behind parked vehicle");
    checkSave(s);
    require(s.send(Order::move,2,{7,5}),"clear queue");
    while (s.world.tick<230) s.advance();
    require(s.world.units[0].at==Cell{4,7} && !motor.wait,"blocked after release");
    require(s.send(Order::move,1,{5,4}) && s.send(Order::append,1,{9,4}) &&
            s.send(Order::append,1,{12,4}),"waypoints");
    while (s.world.tick<241) s.advance();
    checkSave(s);
    require(s.world.units[0].pending==2,"queue lost");
    while (s.world.tick<490) s.advance();
    require(s.world.units[0].pending==0,"waypoints stalled");
    Session a(Rule::drive,13);
    require(a.send(Order::move,2,{5,6}),"braking");
    int peak=0,prior=0; bool slowed=false;
    for (int k=0;k<70;++k) {
        a.advance();
        const auto& m=a.world.units[1].motor;
        require(m.yaw>=0 && m.yaw<3600 && m.speed>=0 && m.speed<=68,"drive limits");
        peak=std::max(peak,m.speed);
        if (m.speed && m.speed<prior) slowed=true;
        prior=m.speed;
    }
    require(slowed && peak>40 && !prior && a.world.units[1].at==Cell{5,6},"braking ramp");
    std::cout<<"COPPER motor peak="<<peak<<" brake=ok wait=ok released=ok waypoints=ok\n";
}
void playtests() {
    driving();
    for (auto rule:{Rule::cardinal,Rule::octile,Rule::drive}) {
        Session idle(rule,1);
        play(idle,10000);
        std::cout<<"COPPER idle rule="<<int(rule)<<" result="<<int(idle.world.result)<<" end="<<idle.world.tick<<"\n";
        int wins=0;
        for (Word t:{540,900,1260,1800}) {
            Session s(rule,1);
            opening(s);
            play(s,t);
            if (s.world.result==Result::victory) ++wins;
            std::cout<<"COPPER start="<<t<<" rule="<<int(rule)<<" result="<<int(s.world.result)
                     <<" end="<<s.world.tick<<" hp="<<s.world.base[0].hp<<"/"<<s.world.base[1].hp
                     <<" hash="<<signature(s.world)<<"\n";
        }
        require(idle.world.result==Result::defeat && wins>0,"need a decisive game");
        for (Word seed=1;seed<=8;++seed) {
            Session a(rule,seed),b(rule,seed);
            opening(a); opening(b);
            play(a); play(b);
            require(a==b && a.world.result!=Result::live,"repeat game");
            Session replay(rule,seed);
            while (replay.world.tick<a.world.tick) require(replay.playbackFrame(a),"mid replay");
            require(replay.playbackFrame(a) && replay.world==a.world,"end replay");
            auto frozen=a;
            a.advance();
            require(!a.send(Order::train) && frozen==a,"frozen result");
            if (seed==1) checkSave(a);
        }
        Session s(rule,21);
        require(!s.send(Order::move,1,{12,7}) && !s.send(Order::move,16,hq[0]),"bad order");
        require(s.send(Order::train) && s.send(Order::train) && !s.send(Order::train),"funds");
        require(s.send(Order::cancel) && s.send(Order::cancel) && !s.send(Order::cancel),"refund");
        opening(s);
        for (Word t:{0,1,17,18,99,100,101,180,721,900}) {
            while (s.world.tick<t && s.world.result==Result::live) s.advance();
            require(s.world.tick==t,"save boundary");
            checkSave(s);
        }
        require(s.world.base[0].built>=2 && s.world.base[0].earned>30,"economy");
        auto before=s.teams[0].members(s.world);
        require(before,"empty group");
        for (int i=0;i<capacity;++i) s.world.units[i].serial+=1000;
        require(!s.teams[0].members(s.world),"reused slot");
    }
    endurance();
    std::cout<<"COPPER repeated=24 memory_slots=30 corrupt=ok replay=ok groups=ok\n";
}
void disk(bool write) {
    int n=0;
    for (auto rule:{Rule::cardinal,Rule::octile,Rule::drive}) {
        Session s(rule,7);
        opening(s);
        for (Word tick:{1,179,180,181,719,720,721,1020}) {
            while (s.world.tick<tick && s.world.result==Result::live) s.advance();
            require(s.world.tick==tick,"disk boundary");
            const auto f="copper-"+std::to_string(++n)+".sav";
            if (write) {
                require(save(f,s).empty(),"save");
                auto next=s;
                require(next.send(Order::hold,next.world.live()),"last step input");
                require(save(f,next).empty(),"replace");
            } else {
                Session restored,changed;
                Preview info;
                require(inspect(f,info).empty() && info.tick==tick && info.rule==rule &&
                        info.format==(rule==Rule::drive?2u:1u),"slot metadata");
                require(load(f+".bak",restored).empty() && restored==s,"previous slot");
                auto next=s;
                next.send(Order::hold,next.world.live());
                require(load(f,changed).empty() && changed==next,"saved on command boundary");
                auto uninterrupted=s;
                play(restored); play(uninterrupted);
                require(uninterrupted==restored,"resumed branch");
            }
        }
    }
    if (!write) std::cout<<"COPPER cross_process="<<n<<" backup=ok continuation=ok\n";
}
}
int main(int argc,char** argv) {
    try {
        if (argc==1) playtests();
        else disk(std::string(argv[1])=="--write");
    } catch (const std::exception& e) {
        std::cerr<<"COPPER failure "<<e.what()<<"\n";
        return 1;
    }
}
