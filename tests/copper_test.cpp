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
// Keep diagnostics independent from the save codec, so a missing field is visible.
std::string difference(const World& a,const World& b) {
    const auto describe=[](const std::string& entity,const auto& x,const auto& y) {
        std::string out;
        auto field=[&](const char* name,auto v,auto w) {
            if (out.empty() && v!=w) out=entity+"."+name+" expected="+std::to_string(static_cast<long long>(v))+
                                         " actual="+std::to_string(static_cast<long long>(w));
        };
        [[maybe_unused]] auto cell=[&](const char* name,Cell u,Cell v) {
            if (out.empty() && u!=v) out=entity+"."+name+" expected="+std::to_string(u.x)+","+std::to_string(u.y)+
                                         " actual="+std::to_string(v.x)+","+std::to_string(v.y);
        };
        if constexpr (requires { x.motor; }) {
            field("serial",x.serial,y.serial);
            field("hp",x.hp,y.hp);
            field("delay",x.delay,y.delay);
            field("job",x.job,y.job);
            field("fired",x.fired,y.fired);
            field("hit",x.hit,y.hit);
            field("pending",x.pending,y.pending);
            field("motor.distance",x.motor.distance,y.motor.distance);
            field("motor.speed",x.motor.speed,y.motor.speed);
            field("motor.yaw",x.motor.yaw,y.motor.yaw);
            field("motor.wait",x.motor.wait,y.motor.wait);
            field("motor.yields",x.motor.yields,y.motor.yields);
            field("motor.stoppedForFire",x.motor.stoppedForFire,y.motor.stoppedForFire);
            cell("at",x.at,y.at);
            cell("from",x.from,y.from);
            cell("target",x.target,y.target);
            cell("aim",x.aim,y.aim);
            cell("motor.to",x.motor.to,y.motor.to);
            for (int i=0;i<6;++i) cell(("route"+std::to_string(i)).c_str(),x.route[i],y.route[i]);
        } else if constexpr (requires { x.queue; }) {
            field("hp",x.hp,y.hp);
            field("credits",x.credits,y.credits);
            field("queue",x.queue,y.queue);
            field("work",x.work,y.work);
            field("earned",x.earned,y.earned);
            field("spent",x.spent,y.spent);
            field("built",x.built,y.built);
            field("automatic",x.automatic,y.automatic);
        } else {
            field("rule",x.rule,y.rule);
            field("tick",x.tick,y.tick);
            field("result",x.result,y.result);
            field("seed",x.seed,y.seed);
            field("random",x.random,y.random);
            field("nextSerial",x.nextSerial,y.nextSerial);
            field("nextRaid",x.nextRaid,y.nextRaid);
            field("owner[0]",x.owner[0],y.owner[0]);
            field("owner[1]",x.owner[1],y.owner[1]);
            field("control[0]",x.control[0],y.control[0]);
            field("control[1]",x.control[1],y.control[1]);
        }
        return out;
    };
    if (auto d=describe("world",a,b); !d.empty()) return d;
    for (int i=0;i<2;++i) if (a.base[i]!=b.base[i])
        return describe("base."+std::to_string(i),a.base[i],b.base[i]);
    for (int i=0;i<total;++i) if (a.units[i]!=b.units[i])
        return describe("vehicle."+std::to_string(i),a.units[i],b.units[i]);
    return "session metadata or command history";
}
void endurance(Rule rule) {
    // P4: keep the vehicles on guard around the crossings, with no final HQ rush.
    Session a(rule,1);
    opening(a);
    Session b=a,again(rule,1);
    auto sample=a.world;
    ++sample.units[1].motor.speed;
    require(difference(a.world,sample).starts_with("vehicle.1.motor.speed "),"P4 diagnostics");
    for (Word t=1;t<=10000;++t) {
        a.advance(); b.advance();
        if (t==5013) {
            Session restart;
            const auto error=unpack(pack(b),restart);
            if (!error.empty() || b!=restart)
                throw std::runtime_error("P4 restore "+error+" "+difference(b.world,restart.world));
            b=std::move(restart);
        }
        const bool matched=again.playbackFrame(a);
        if (!matched || (t%100==0 && (a!=b || a.world.tick!=t || a.world!=again.world))) {
            std::cerr<<"COPPER P4 stopped at "<<t<<" world="<<a.world.tick<<"\n";
            throw std::runtime_error("P4 interval "+difference(a.world,a!=b?b.world:again.world));
        }
    }
    require(again.playbackFrame(a) && a.checks.size()==100,"P4 final");
    if (rule==Rule::octile) require(signature(a.world)==1038412137u,"T06.1 baseline drift");
    std::cout<<"COPPER P4 rule="<<int(rule)<<" tick="<<a.world.tick<<" restored=5013 checks="<<a.checks.size()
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
        if (m.speed && m.speed<prior && !slowed) {
            checkSave(a);
            slowed=true;
        }
        prior=m.speed;
    }
    require(slowed && peak>40 && !prior && a.world.units[1].at==Cell{5,6},"braking ramp");
    Session route(Rule::drive,2);
    require(route.send(Order::move,1,{8,4}),"initial command");
    for (int i=0;i<6;++i) require(route.send(Order::append,1,{10+i,4}),"queued waypoint");
    const auto full=route;
    require(!route.send(Order::append,7,{19,4}) && route==full,"partial waypoint commit");
    for (int i=0;i<10;++i) route.advance();
    require(route.send(Order::hold,1) && !route.world.units[0].pending,"stop queue");
    for (int i=0;i<50;++i) route.advance();
    require(!route.world.units[0].motor.moving() && !route.world.units[0].motor.speed,"settle after stop");
    std::cout<<"COPPER motor peak="<<peak<<" brake=ok wait=ok released=ok waypoints=ok\n";
}
void playtests() {
    driving();
    for (auto rule:{Rule::cardinal,Rule::octile,Rule::drive}) {
        Session withRoute(rule,1);
        require(withRoute.send(Order::move,1,{8,4}) && withRoute.send(Order::append,1,{12,4}),"new file");
        for (int i=0;i<36;++i) withRoute.advance();
        require(withRoute.world.units[0].pending==1 && pack(withRoute)[8]==2,"extended format");
        checkSave(withRoute);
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
    for (auto rule:{Rule::cardinal,Rule::octile,Rule::drive}) endurance(rule);
    std::cout<<"COPPER repeated=24 memory_slots=30 corrupt=ok replay=ok groups=ok\n";
}
void disk(bool write,bool legacy=false) {
    int n=0;
    for (auto rule:{Rule::cardinal,Rule::octile,Rule::drive}) {
        if (legacy && rule==Rule::drive) break;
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
    if (legacy) std::cout<<"UPGRADE original=T06.1 slots="<<n<<" backups="<<n<<" all=ok\n";
    else if (!write) std::cout<<"COPPER cross_process="<<n<<" backup=ok continuation=ok\n";
}
}
int main(int argc,char** argv) {
    try {
        if (argc==1) playtests();
        else disk(std::string(argv[1])=="--write",std::string(argv[1])=="--legacy");
    } catch (const std::exception& e) {
        std::cerr<<"COPPER failure "<<e.what()<<"\n";
        return 1;
    }
}
