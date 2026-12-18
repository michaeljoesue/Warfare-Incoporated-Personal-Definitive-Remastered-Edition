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
    std::set<Word> ids;
    for (const auto& a:w.units) if (a.active()) {
        require(terrain().open(a.at.x,a.at.y) && a.at!=hq[0] && a.at!=hq[1],"terrain");
        require(ids.insert(a.serial).second,"serial");
    }
    for (const auto& b:w.base)
        require(b.credits>=0 && b.credits==rules.start+b.earned-b.spent && b.spent==b.built*rules.cost+rules.paid(b.work),"accounting");
    require(!(s.selected&~w.live()),"selection");
}
void play(Session& s,Word start=1200) {
    while (s.world.tick<20000 && s.world.result==Result::live) {
        if (s.world.tick>=start && !(s.world.tick%180)) s.send(Order::assault,s.world.live());
        s.advance();
        if (s.world.tick%18==1) audit(s);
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
void endurance() {
    // P4: keep the vehicles on guard around the crossings, with no final HQ rush.
    Session a(1);
    opening(a);
    Session b=a,again(1);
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
    std::cout<<"COPPER P4 tick="<<a.world.tick<<" restored=5013 checks="<<a.checks.size()
             <<" hash="<<signature(a.world)<<"\n";
}
void driving() {
    Session s(17);
    require(s.send(Order::move,1,{8,4}),"initial command");
    for (int i=0;i<6;++i) require(s.send(Order::append,1,{10+i,4}),"queued waypoint");
    const auto full=s;
    require(!s.send(Order::append,7,{19,4}) && s==full,"partial waypoint commit");
    while (s.world.tick<36) s.advance();
    require(s.world.units[0].motor.moving() && s.world.units[0].motor.speed>0,"under way");
    checkSave(s);
    while (s.world.units[0].pending>3 && s.world.tick<2000) s.advance();
    require(s.world.units[0].pending==3 && s.world.units[0].job==Order::move,"waypoints stalled");
    checkSave(s);
    require(s.send(Order::hold,1) && !s.world.units[0].pending,"stop queue");
    for (int i=0;i<400;++i) s.advance();
    const auto& motor=s.world.units[0].motor;
    require(!motor.moving() && !motor.speed && motor.yaw>=0 && motor.yaw<3600,"settle after stop");
    std::cout<<"COPPER motor waypoints=ok stop=ok saves=ok\n";
}
void playtests() {
    driving();
    Session idle(1);
    play(idle,30000);
    require(idle.world.result==Result::defeat,"unopposed raid");
    for (Word seed=1;seed<=8;++seed) {
        Session a(seed),b(seed);
        opening(a); opening(b);
        play(a); play(b);
        require(a==b && a.world.result!=Result::live,"repeat game");
        std::cout<<"COPPER seed="<<seed<<" result="<<int(a.world.result)<<" end="<<a.world.tick<<" hash="<<signature(a.world)<<"\n";
        Session replay(seed);
        while (replay.world.tick<a.world.tick) require(replay.playbackFrame(a),"mid replay");
        require(replay.playbackFrame(a) && replay.world==a.world,"end replay");
        auto frozen=a;
        a.advance();
        require(!a.send(Order::train) && frozen==a,"frozen result");
        if (seed==1) checkSave(a);
    }
    Session s(21);
    require(!s.send(Order::move,1,{12,7}) && !s.send(Order::move,16,hq[0]),"bad order");
    opening(s);
    for (Word t:{0,1,17,18,99,100,101,180,721,1200}) {
        while (s.world.tick<t && s.world.result==Result::live) s.advance();
        require(s.world.tick==t,"save boundary");
        checkSave(s);
    }
    require(s.world.base[0].built>=1 && s.world.base[0].earned>30,"economy");
    require(s.teams[0].members(s.world),"empty group");
    for (int i=0;i<capacity;++i) s.world.units[i].serial+=1000;
    require(!s.teams[0].members(s.world),"reused slot");
    endurance();
    std::cout<<"COPPER repeated=8 memory_slots=10 corrupt=ok replay=ok groups=ok\n";
}
void disk(bool write) {
    int n=0;
    for (Word seed:{7u,8u}) {
        Session s(seed);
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
                require(inspect(f,info).empty() && info.tick==tick && info.seed==seed && info.format==3,"slot metadata");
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
