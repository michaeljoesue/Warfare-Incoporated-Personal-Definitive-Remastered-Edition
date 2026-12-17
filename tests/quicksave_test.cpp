#include "wi/quicksave.hpp"
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace {
using namespace wi;
namespace fs=std::filesystem;
constexpr Nanoseconds step=StepClock::period;
void check(bool ok,const char* why) {
    if (!ok) { std::cerr<<"FAIL "<<why<<'\n'; std::exit(1); }
}
struct Trial {
    Session sim;
    ux::Squad team;
    TrialView view{{2,3},1.75,false};
    Nanoseconds now=0;
    explicit Trial(const Grid& g,bool large=true,bool crossing=true):sim(g),team(g) {
        sim.reset(now);
        check(team.mode(g,true,crossing,large),"Setup");
    }
    void advance(Nanoseconds delta=step) {
        now+=delta;
        team.advance(sim.update(now));
    }
    std::string save() const { return QuickSave::encode(sim,team,view); }
    SaveResult load(const std::string& bytes) {
        return QuickSave::decode(bytes,sim,team,view,now);
    }
    void order(Cell target,bool append=false) {
        const auto result=team.order(sim.world().map(),target,append);
        check(result==Result::accepted || result==Result::already_there,"Order");
    }
};
void equal(const Trial& a,const Trial& b) {
    const auto& x=*a.team.dispatch();
    const auto& y=*b.team.dispatch();
    if (a.save()!=b.save()) {
        std::cerr<<"Diverged at tick "<<a.sim.world().tick()<<" nodes "<<x.expanded()<<"/"<<y.expanded()<<'\n';
        for (unsigned i=0;i<x.fleet().count();++i)
            if (x.fleet().lane(i)!=y.fleet().lane(i)) std::cerr<<"Lane "<<i+1<<'\n';
        check(false,"Checkpoint mismatch");
    }
    const viewport::View v{{0,0,1080,612},{30,17},{0,0},36};
    const auto p=a.team.compose(v,true),q=b.team.compose(v,true);
    for (unsigned i=0;i<a.team.slots();++i)
        check(p.radar[i].x==q.radar[i].x && p.radar[i].y==q.radar[i].y,"Pose drift");
}
void compare(const Grid& g,unsigned tick,bool slow,bool split) {
    Trial a(g),b(g,false,false);
    a.team.slowPlan=slow;
    if (split) a.team.armSplit();
    for (unsigned i=0;i<tick;++i) a.advance();
    a.advance(step/3);
    a.team.assign(7);
    a.team.curves=false;
    const auto bytes=a.save();
    b.now=987'000'000'000;
    check(b.load(bytes)==SaveResult::ok,"Load pending");
    equal(a,b);
    for (int n=0;n<145;++n) {
        if (n==1 && slow) { a.team.toggleBudget(); b.team.toggleBudget(); }
        a.advance(); b.advance(); equal(a,b);
    }
    check(!b.team.dispatch()->failed() && b.team.fleet()->state()==traffic::State::ready,"No arrival");
    if (split) check(b.team.fleet()->lane(9).current.to==Cell{23,11},"Lost split");
    std::cout<<"T03.5 saved tick="<<tick<<" low="<<slow<<" split="<<split
             <<" bytes="<<bytes.size()<<" matched=145\n";
}

void clockAndQueue(const Grid& g) {
    Trial a(g,false,false),b(g);
    a.order({24,5}); a.order({23,11},true);
    a.sim.clock.doubleSpeed(true,a.now);
    a.advance(step*4+step/4);
    a.sim.clock.pause(true,a.now);
    b.now=30'000'000'000;
    check(b.load(a.save())==SaveResult::ok && b.sim.clock.fast() && b.sim.clock.paused(),"Paused speed");
    a.advance(); b.advance(200*step); equal(a,b);
    a.sim.clock.pause(false,a.now); b.sim.clock.pause(false,b.now);
    a.advance(0); b.advance(0); equal(a,b);
    check(b.sim.world().tick()==8,"Lost queued time");
    for (int i=0;i<120;++i) { a.advance(); b.advance(); equal(a,b); }
    check(b.team.fleet()->lane(0).current.to==Cell{23,11},"Missed waypoint");

    Trial door(g,false,false);
    check(door.team.gate(),"Gate close");
    door.order({24,5}); door.advance();
    check(door.team.fleet()->state()==traffic::State::held,"Held");
    check(b.load(door.save())==SaveResult::ok,"Gate load");
    equal(door,b);
    check(door.team.gate() && b.team.gate(),"Reopen");
    for (int i=0;i<120;++i) { door.advance(); b.advance(); equal(door,b); }
    check(b.team.fleet()->lane(0).current.to==Cell{24,5},"Gate resume");
}

void files(const Grid& g,const Grid& other) {
    const auto path=fs::temp_directory_path()/("wi-test-"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    Trial a(g),b(g,false,false);
    a.team.armSplit();
    for (int i=0;i<25;++i) a.advance();
    const auto bytes=a.save(),before=b.save();
    for (auto n:{std::size_t(0),std::size_t(11),bytes.size()/2,bytes.size()-1})
        check(b.load(bytes.substr(0,n))!=SaveResult::ok && b.save()==before,"Truncated");
    for (auto n:{std::size_t(0),std::size_t(7),std::size_t(11),bytes.size()/2,bytes.size()-1}) {
        auto bad=bytes; bad[n]^=1;
        check(b.load(bad)!=SaveResult::ok && b.save()==before,"Corrupt");
    }
    check(b.load(bytes+"x")==SaveResult::damaged && b.save()==before,"Trailing bytes");
    Session different(other);
    check(QuickSave::decode(bytes,different,b.team,b.view,0)==SaveResult::incompatible &&
          b.save()==before,"Wrong terrain");
    auto write=[&](){ check(QuickSave::write(path,a.sim,a.team,a.view)==SaveResult::ok,"Disk save"); };
    auto load=[&](bool prev){ return QuickSave::read(path,b.sim,b.team,b.view,b.now,prev); };
    check(load(false)==SaveResult::missing && b.save()==before,"Missing");
    write(); a.advance(); write();
    check(load(true)==SaveResult::ok && b.save()==bytes,"Backup");
    check(load(false)==SaveResult::ok,"Current"); equal(a,b);
    { std::ofstream corrupt(path/"quick.wis",std::ios::binary); corrupt<<"bad"; }
    check(load(false)==SaveResult::damaged && b.save()==a.save(),"Bad save changed session");
    a.advance(); write();
    check(load(true)==SaveResult::ok && b.save()==bytes,"Corrupt backup rotation");
    a.advance(); write();
    check(load(false)==SaveResult::ok,"Load replaced slot"); equal(a,b);
    fs::remove(path/"quick.wis"); fs::remove(path/"previous.wis"); fs::remove(path);
}
void mixed(const Grid& g) {
    Trial a(g,false,false),b(g,false,false);
    unsigned seed=0x8424abcdu,requests=0;
    auto roll=[&]() { seed=seed*1664525u+1013904223u; return seed>>8; };
    auto select=[&](unsigned mask) {
        const viewport::View v{{0,0,1080,612},{30,17},{0,0},36};
        check(a.team.select(a.team.compose(v,true),mask,false),"Selection");
    };
    for (int n=0;n<840;++n) {
        if (n%83==0) a.team.gate();
        if (n%47==0) { select(1u<<(roll()%4)); a.team.stop(); }
        if (n%11==0) {
            select(1+roll()%15);
            const bool append=roll()%4==0;
            const Cell goal{int(roll()%30),int(roll()%17)};
            if (a.team.order(g,goal,append)==Result::accepted) ++requests;
        }
        if (b.load(a.save())!=SaveResult::ok) {
            std::cerr<<"Mixed checkpoint at "<<n<<'\n';
            check(false,"Load mixed request");
        }
        a.advance(); b.advance(); equal(a,b);
    }
    check(requests==52,"Different mixed command trace");
    std::cout<<"T03.5 reloaded before each of 840 mixed steps, requests="<<requests<<'\n';
}
void endurance(const Grid& g) {
    Trial a(g),b(g);
    a.team.armSplit();
    unsigned seed=35123;
    for (int i=1;i<=10000;++i) {
        seed=seed*1664525u+1013904223u;
        if (i>150 && i%131==0) {
            const Cell dest=(seed>>31)?Cell{24,5}:Cell{4,8};
            a.order(dest); b.order(dest);
        }
        if (i%317==0) { a.team.toggleBudget(); b.team.toggleBudget(); }
        a.advance();
        if (i==25) {
            b.now=step*100;
            check(b.load(a.save())==SaveResult::ok,"Long replay load");
        } else if (i>25) b.advance();
        if (i>=25 && (i%100==0 || i<=150)) equal(a,b);
    }
    check(b.sim.world().tick()==10000,"Replay clock");
    std::cout<<"T03.5 10000 ticks, 100 checkpoints identical\n";
}
}
int main(int argc,char** argv) {
    if (argc!=3) return 2;
    std::ifstream input(argv[1]),other(argv[2]);
    const Grid g(input),different(other);
    for (unsigned n:{0u,1u,7u,18u,19u,20u,21u,22u,23u,24u,25u,26u,27u,28u,29u,30u,31u,32u,85u,114u})
        compare(g,n,false,true);
    for (unsigned n:{1u,7u,21u}) compare(g,n,true,false);
    clockAndQueue(g);
    files(g,different);
    mixed(g);
    endurance(g);
    std::cout<<"T03.5 quicksave passed\n";
}
