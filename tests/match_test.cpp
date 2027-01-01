#include "wi/match.hpp"
#include <algorithm>
#include <iostream>
#include <future>
#include <stdexcept>
#include <string>
using namespace wi::basin;
namespace {
void check(bool test,const char* why) { if (!test) throw std::runtime_error(why); }
Commander west(int level,unsigned seed) {
    Commander c;
    c.side=0; c.level=level; c.builds=true; c.random=seed*777u+13;
    return c;
}
// Exercise editor-built layouts without exposing a test map in the lobby.
Match blank(int level,int seed) {
    auto m=Match::begin({Mode::skirmish,0,level,5000,2,seed});
    auto blank=World::start(2);
    blank.banner=m.world.banner; blank.starts=m.world.starts;
    blank.fog=2; blank.regrowth=1;
    for (auto& t:blank.team) t.credits=5000;
    m.world=std::move(blank);
    return m;
}
Match two(int index,int level,int fog,int seed) {
    Setup s{Mode::skirmish,index,level,5000,fog,seed};
    s.seats[2].role=s.seats[3].role=closed;
    return Match::begin(s);
}
// Both sides played by the computer. Nobody may be left standing in a queue.
struct Traffic {
    int wait=0,unit=0,at=-1,goal=-1,when=0,finish=0,result=0;
};
int duel(int map,int a,int b,int seed,int& longest,bool four=false,Traffic* log=nullptr) {
    auto m=four?Match::begin({Mode::skirmish,map,b,5000,2,seed}):two(map,b,2,seed);
    auto w=west(a,unsigned(seed));
    int blocked=-1,atTick=0;
    while (!m.world.result && m.world.ticks<75000) {
        m.step();
        if (m.world.result) break;
        w.think(m.world);
        // A column can start again just before a sampling boundary.
        for (const auto& x:m.world.all) if (x.alive() && portable(x.kind) && x.wait>longest) {
            longest=x.wait; blocked=x.pos; atTick=m.world.ticks;
            if (log) { log->unit=x.id; log->goal=x.goal; log->at=x.pos; log->when=atTick; }
        }
        if (log) for (const auto& stalled:m.world.all) if (stalled.alive() && stalled.wait==450) {
            std::string line="BLOCK seed="+std::to_string(seed)+" tick="+std::to_string(m.world.ticks)+
                " unit="+std::to_string(stalled.id)+" action="+std::to_string(stalled.action)+" nearby";
            for (const auto& nearby:m.world.all) if (nearby.alive() && span(stalled.pos,nearby.pos)<=2)
                line+=" "+std::to_string(nearby.side)+"/"+std::to_string(nearby.kind)+"@"+std::to_string(col(nearby.pos))+","+
                      std::to_string(row(nearby.pos))+"="+std::to_string(nearby.wait)+
                      "/action"+std::to_string(nearby.action)+"/goal"+std::to_string(nearby.goal);
            std::cout<<line<<std::endl;
        }
        if (m.world.ticks%1000==0) {
            check(m.world.safe(),"overlap in a battle");
            Match copy;
            if (!decode(encode(m),copy) || copy!=m) {
                World roundtrip;
                const auto& field=m.world;
                std::cerr<<"battle save map="<<map<<" seed="<<seed<<" tick="<<field.ticks
                         <<" decoded="<<decode(encode(field),roundtrip)<<" actors="<<(roundtrip.all==field.all)
                         <<" effects="<<(roundtrip.effects==field.effects)<<"\n";
                for (const auto& actor:field.all) if (actor.id && (actor.dispatch || actor.exitFrom>=0 ||
                    actor.facing>=0 || actor.exitFacing>=0)) {
                    std::cerr<<"actor "<<actor.id<<" kind="<<actor.kind<<" face="<<actor.facing
                             <<" exit="<<actor.exitFacing<<" source="<<actor.exitFrom<<" cell="<<actor.pos
                             <<" next="<<actor.next<<" age="<<field.ticks-actor.born<<" recruit="<<actor.recruit
                             <<" dispatch="<<actor.dispatch<<"\n";
                }
                check(false,"battle save");
            }
        }
    }
    if (!m.world.result) {
        const auto& field=m.world;
        for (int side=0;side<field.sides();++side) {
            const auto grid=field.grid(side);
            std::cerr<<"timeout seed="<<seed<<" side="<<side<<" units="<<grid.mobiles
                     <<" structures="<<grid.structures<<" credits="<<field.team[side].credits<<"\n";
            for (const auto& u:field.all) if (u.alive() && u.side==side &&
                 (factory(u.kind) || (portable(u.kind) && grid.mobiles<10)))
                std::cerr<<"  "<<u.def().name<<" pos="<<u.pos<<" action="<<u.action<<" goal="<<u.goal
                         <<" dispatch="<<u.dispatch<<" recruit="<<u.recruit<<" work="<<u.work<<" wait="<<u.wait<<"\n";
        }
    }
    if (log) log->finish=m.world.ticks;
    else if (longest>=200) std::cout<<fieldNames[map]<<" stalled at "<<col(blocked)<<","<<row(blocked)
                               <<" players="<<(four?4:2)<<" duration="<<m.world.ticks<<" tick="<<atTick<<" seed="<<seed<<" wait="<<longest<<std::endl;
    return m.world.result;
}
void commanderRules() {
    auto cpu=[] {Commander ai;ai.side=1;ai.builds=true;ai.level=1;return ai;};
    {
        World w;
        const int id=w.spawn(1,dominion,cell(30,30));
        auto legacy=w;
        cpu().think(legacy,Rules::isolatedSites);
        check(id && legacy.get(id)->action==idle,"old command rules");
        cpu().think(w);
        check(w.get(id)->action==settling,"reserve headquarters ignored");
        w.step();
        check(w.get(id) && w.get(id)->kind==hq,"reserve did not unfold");
    }
    {
        World w;
        const int school=w.spawn(0,hrc,cell(20,20),0);
        const int specialist=w.spawn(1,raider,cell(19,21));
        auto ai=cpu();
        w.fog=2;
        ai.think(w);
        check(school && specialist && !w.get(specialist)->target,"invisible capture");
        w.reveal();
        w.get(school)->transition=1;
        ai.think(w);
        check(!w.get(specialist)->target,"captured assembly");
        w.get(school)->transition=0;
        ai.think(w);
        check(w.get(specialist)->target==school,"no takeover order");
        w.step();
        check(w.team[1].captured==1 && !w.get(specialist) && w.get(school)->side==1,"takeover failed");
    }
    {
        World w;
        const int yard=w.spawn(1,hq,cell(10,10)),patrolUnit=w.spawn(1,guard,cell(8,11));
        const int intruder=w.spawn(0,raider,cell(7,11));
        check(yard && patrolUnit && intruder,"defence fixture");
        w.alliance[0]=w.alliance[1]=1;
        cpu().think(w);
        check(!w.get(patrolUnit)->target,"ally attacked");
        w.alliance[0]=0;
        cpu().think(w);
        check(w.get(patrolUnit)->target==intruder,"ignored visible takeover");
    }
    {
        World w;
        const int yard=w.spawn(1,hq,cell(12,12));
        check(yard && w.spawn(1,generator,cell(12,9)) && w.spawn(1,processor,cell(18,12)) &&
              w.spawn(1,hrc,cell(20,4),0) && w.spawn(1,bullpup,cell(22,12)),"grid fixture");
        const int factoryId=w.spawn(1,vts,cell(5,12),0);
        check(factoryId && w.spawn(1,rocket,cell(12,17)) && w.spawn(1,gatling,cell(14,17)) &&
              w.grid(1).brownout(),"outage fixture");
        cpu().think(w);
        check(w.building(1)==yard && w.get(yard)->queue[0]==generator,"unplanned grid deficit");
        auto* plant=w.get(factoryId);
        plant->n=0;plant->queue={};plant->recruit=bullpup;plant->dispatch=1;
        w.team[1].credits=0;
        check(w.erase(w.first(1,bullpup)),"miner loss");
        cpu().think(w);
        check(!plant->n && !w.get(w.first(1,gatling))->selling(),"paid miner counted twice or scrapped reserves");
    }
    {
        World w;
        const int hall=w.spawn(1,hrc,cell(18,18),0);
        auto* b=w.get(hall);
        check(b!=nullptr,"paid exit fixture");
        b->recruit=guard;b->dispatch=b->openAt()+1;
        std::vector<int> stuck;
        for (int p:apron(hrc,b->pos,0)) {
            const int id=w.spawn(1,guard,p);
            check(id!=0,"blocked apron");
            w.get(id)->action=guarding;stuck.push_back(id);
        }
        check(w.dispatchLane(*b)<0,"blocked guard test");
        cpu().think(w);
        check(std::any_of(stuck.begin(),stuck.end(),[&](int id){return w.get(id)->action==travel;}),
              "computer never freed its own exit");
    }
    {
        World w;
        const int start=cell(10,10), dest=cell(24,18);
        const int id=w.spawn(1,guard,start);
        check(id && !w.direct(id,dest,false,true),"regroup fixture");
        w.get(id)->wait=380;
        auto legacy=w;
        cpu().think(legacy,Rules::isolatedSites);
        check(!legacy.get(id)->stops && legacy.get(id)->goal==dest,"legacy reroute");
        cpu().think(w);
        const auto* unit=w.get(id);
        check(unit->wait==380 && unit->stops==1 && unit->route[0]==dest &&
              unit->orders[0]==sweep && span(unit->goal,start)==4,"reroute lost intent or hid wait");
        for (int i=0;i<40;++i) w.step();
        check(w.get(id) && w.get(id)->pos!=start && !w.get(id)->wait,"reroute did not move");
    }
    {
        World w;
        const int start=cell(30,8);
        const int unit=w.spawn(1,raider,start);
        const int school=w.spawn(0,hrc,cell(12,10),0);
        check(unit && school && !w.direct(unit,cell(12,10)),"raider reroute fixture");
        w.get(unit)->wait=380;
        auto ai=cpu();
        ai.think(w);
        const auto* a=w.get(unit);
        check(a && a->action==travel && a->wait==380 && a->stops==1 &&
              a->orders[0]==attack && a->refs[0]==school,"blocked takeover lost target");
        bool moved=false;
        for (int i=0;i<400 && w.get(unit);++i) {
            w.step();ai.think(w);
            if (const auto* actor=w.get(unit);actor && actor->pos!=start) moved=true;
        }
        check(moved && w.team[1].captured==1,"regrouped raider never completed its order");
    }
    std::cout<<"AI11 deployment=ok legacy=ok takeover=ok fog=ok ally=ok power=ok paid=ok exit=ok\n";
}
void specialOrders() {
    // Give the computer an actual operating base, including the two miners
    // expected at normal difficulty. Both specialists must be paid for.
    World w;
    const int yard=w.spawn(1,hq,cell(15,15)),school=w.spawn(1,hrc,cell(10,14),0);
    const int works=w.spawn(1,vts,cell(22,16),0);
    check(yard && school && works && w.spawn(1,generator,cell(10,10)) && w.spawn(1,processor,cell(18,10)) &&
          w.spawn(1,bullpup,cell(23,10)) && w.spawn(1,bullpup,cell(24,10)) && w.spawn(0,hq,cell(43,40)),
          "specialist production fixture");
    for (int x=10;x<=12;++x) check(w.spawn(1,guard,cell(x,22)),"specialist support");
    w.team[1].credits=10000;w.get(yard)->hp=200;
    Commander ai;ai.builds=true;ai.level=1;
    ai.think(w);
    check(w.get(school)->queue[0]==raider && w.get(works)->queue[0]==dominion,"specialist procurement");
    for (int n=0;n<280;++n) w.step();
    check(w.first(1,raider) && w.first(1,dominion) && w.team[1].spent>=cost(raider)+cost(dominion),
          "specialists bypassed payment or the gates");
    std::cout<<"AI11 queue=raider+dominion price=paid dispatch=ok\n";
}
void recovery() {
    World w;
    const int yard=w.spawn(1,hq,cell(50,50));
    check(yard && w.spawn(1,generator,cell(46,50)) && w.spawn(1,gatling,cell(45,47)),"recovery layout");
    check(w.spawn(1,rocket,cell(46,47)) && w.spawn(1,gatling,cell(47,47)) &&
          w.spawn(1,rocket,cell(48,47)),"reserves");
    check(!w.order(yard,hrc),"optional building");
    w.team[1].credits=100;
    for (int i=0;i<30;++i) w.step();
    check(w.team[1].credits<10 && w.building(1)==yard,"income outage");
    Commander ai; ai.builds=true; ai.level=2;
    ai.think(w);
    check(!w.building(1) && w.team[1].credits==100,"stalled job not refunded");
    for (int i=0;i<800 && !w.first(1,bullpup);++i) { w.step(); ai.think(w); }
    check(w.first(1,processor) && w.first(1,bullpup) && w.team[1].lost>0 && w.safe(),"economy not restarted");
    std::cout<<"ECONOMY stalled=refunded rebuilt=processor+truck\n";
}
// Destroy the sole processor while a warehouse still holds half the money.
// The first replacement has to pay for itself, even with a VTS already up.
void replaceProcessor() {
    for (bool vehicles:{true,false}) for (int balance:{1500,1499,1600,1899,1900}) {
        auto m=blank(0,1);
        auto& w=m.world;
        const int plant=w.spawn(1,processor,cell(47,43));
        check(plant && w.spawn(0,hq,cell(3,3)) && w.spawn(1,hq,cell(48,48)) &&
              w.spawn(1,generator,cell(43,48)) && w.spawn(1,warehouse,cell(54,49)) &&
              (!vehicles || w.spawn(1,vts,cell(48,54))),"replacement base");
        for (int x=48;x<=52;++x) check(w.paint(cell(x,40),50),"local seam");
        w.team[1].credits=2*balance;
        check(w.erase(plant) && w.team[1].credits==balance,"processor loss splits the balance");
        // Below cost, selling a tower is the only extra income available.
        const bool sale=balance<cost(processor);
        if (sale) check(w.spawn(1,gatling,cell(45,46))!=0,"sale reserve");
        m.survey(); w.settle();
        m.cpu.think(w);
        const int funds=balance+(sale?cost(gatling)/2:0);
        if (sale) {
            const int towerId=w.first(1,gatling);
            check(towerId && w.get(towerId)->selling() && w.team[1].credits==balance,"no advance on sale");
            Match selling;
            check(decode(encode(m),selling) && selling==m,"save AI sale");
            for (int elapsed=1;elapsed<=sellDown;++elapsed) {
                m.step(); selling.step();
                check(selling==m && bool(w.get(towerId))==(elapsed<sellDown),"AI sale boundary");
                check(w.team[1].credits+w.team[1].spent==(elapsed<sellDown?balance:funds),"no early or duplicate AI refund");
            }
            for (int i=0;i<100 && !w.building(1);++i) m.step();
        }
        const auto* yard=w.get(w.building(1));
        std::cout<<"REBUILD vts="<<vehicles<<" cash="<<balance<<" start="<<bool(yard)<<std::endl;
        check(yard && yard->queue[0]==processor && w.team[1].credits+w.team[1].spent==funds,"start replacement with available cash");
        Match resumed;
        for (int i=1;i<=2000 && !w.team[1].delivered;++i) {
            m.step();
            if (i==90) check(decode(encode(m),resumed) && resumed==m,"save during reconstruction");
            if (i>90) { resumed.step(); check(resumed==m,"resume through first deposit"); }
            const auto& s=w.team[1];
            check(s.credits>=0 && s.credits+s.spent==funds+s.delivered,"no recovery subsidy");
        }
        check(w.first(1,processor) && w.first(1,bullpup) && w.team[1].delivered>0,"resume deliveries");
    }
    std::cout<<"REBUILD balances=5 with+without VTS sale=ok restore=ok deposit=ok\n";
}
void duelObjective() {
    World w;
    const int yard=w.spawn(1,hq,cell(10,8)),reserve=w.spawn(1,dominion,cell(40,40));
    const int raiderId=w.spawn(0,raider,cell(9,8));
    check(w.spawn(0,hq,cell(3,2)) && yard && reserve && raiderId,"duel bases");
    w.step();
    check(!w.direct(raiderId,cell(10,8)),"send takeover specialist");
    for (int i=0;i<90 && w.get(raiderId);++i) w.step();
    check(w.get(yard) && w.get(yard)->side==0 && !w.first(1,hq) && !w.result,"reserve survives last yard capture");
    check(w.deploy(reserve),"unfold reserve yard");
    w.step();
    check(!w.result && w.first(1,hq)==reserve,"deployed base still counts");
    w.erase(reserve); w.step();
    check(w.result==1,"duel ends when both kinds of base are gone");
    std::cout<<"DUEL capture=ok dominion=ok deploy=ok last_base=ok\n";
}
// Use the shipped maps with no fresh AI orders. The destinations below
// stay live throughout the crossing. Clearing wait counters cannot pass it.
void checkColumn(Match& m,const char* label) {
    auto& w=m.world;
    std::vector<std::pair<int,int>> orders;
    for (const auto& a:w.all) if (a.alive() && portable(a.kind)) orders.emplace_back(a.id,a.goal);
    int longest=0;
    Match saved;
    for (int i=0;i<2000;++i) {
        w.step();
        if (w.ticks==150) check(decode(encode(m),saved) && saved==m,"save in queued column");
        if (w.ticks>150 && w.ticks<=210) {
            saved.world.step();
            check(saved==m,"deterministic passage after load");
        }
        bool done=true;
        for (const auto& [id,goal]:orders) {
            const auto* a=w.get(id);
            check(a && (a->action==idle || a->goal==goal),"column lost order");
            longest=std::max(longest,a->wait);
            if (a->action!=idle || a->next>=0) done=false;
        }
        if (w.ticks%8==0 || done) check(w.safe(),"column clearance");
        if (done) break;
    }
    std::cout<<label<<" units="<<orders.size()<<" ticks="<<w.ticks<<" wait="<<longest<<std::endl;
    for (const auto& [id,goal]:orders) {
        const auto* a=w.get(id);
        check(a->action==idle && a->next<0 && span(a->pos,goal)<=4,"column did not reach its destination");
    }
}
void turretLane() {
    // The Glacier bend has two rock faces. Ore restricts construction
    // without blocking movement. Leave precisely one place to build.
    for (auto rule:{Rules::vulnerableSites,Rules::isolatedSites}) for (bool bend:{true,false}) {
        auto w=World::start(2);
        const int id=w.spawn(1,hq,cell(9,46)),plot=cell(14,44);
        check(id && w.spawn(1,generator,cell(7,46)),"tower base");
        auto* yard=w.get(id);
        yard->queue[0]=gatling; yard->n=1;
        yard->work=100*duration(gatling); yard->paid=cost(gatling);
        std::fill(w.ore.begin(),w.ore.end(),30);
        w.ore[plot]=0;
        w.rock[cell(13,43)]=1;
        if (bend) w.rock[cell(14,42)]=1;
        Commander ai; ai.builds=true; ai.side=1;
        ai.think(w,rule);
        check(bool(w.at(plot))==(!bend || rule==Rules::vulnerableSites),"turret sealed the turn or rejected open land");
    }
    std::cout<<"TOWER corner=clear old=unchanged open=allowed\n";
}
void mapTraffic() {
    // At the north-west pass both columns funnel through (16,21).
    auto m=two(1,2,2,1);
    auto& w=m.world;
    constexpr int mix[]{guard,hydra,broadsword,liberator,cyclops,eagle};
    for (int n=0;n<18;++n) {
        const int a=w.spawn(0,mix[n%6],cell(10+n%6,15+n/6));
        const int b=w.spawn(0,mix[5-n%6],cell(14+n%6,28+n/6));
        check(a && b && !w.direct(a,cell(18,34)) && !w.direct(b,cell(12,10)),"pass orders");
    }
    checkColumn(m,"GLACIER columns");

    // West base after mining the seam beside the ridge. The rocket vehicle
    // at (9,20) needs to leave the pocket through another formation.
    m=two(0,2,2,2);
    for (int y=18;y<=24;++y) for (int x=2;x<=10;++x) w.ore[cell(x,y)]=0;
    check(w.spawn(0,vts,cell(5,18)) && w.spawn(0,generator,cell(3,22)) &&
          w.spawn(0,vts,cell(3,25)) && w.spawn(0,vts,cell(7,25)),"ridge buildings");
    for (int p:{cell(8,18),cell(9,18),cell(10,18),cell(8,19),cell(9,19),cell(10,19),
                cell(11,19),cell(8,20),cell(10,20),cell(11,20),cell(6,21),cell(6,22),
                cell(6,23),cell(8,23),cell(6,24),cell(7,24)}) {
        const int id=w.spawn(0,broadsword,p);
        check(id && !w.direct(id,cell(15,31)),"ridge orders");
    }
    const int rocketVehicle=w.spawn(0,hydra,cell(9,20));
    check(rocketVehicle && !w.direct(rocketVehicle,cell(15,28)),"escape the corner");
    checkColumn(m,"DELTA corner");
}
void historicalTraffic() {
    // Delta 2 and Glacier 1 previously stalled for 1150 and 698 ticks.
    // Also retain the older Glacier 7 regression.
    for (auto [map,seed]:{std::pair{0,2},std::pair{1,1},std::pair{1,7}}) {
        int wait=0;
        const int result=duel(map,2,2,seed,wait);
        std::cout<<fieldNames[map]<<" hard/hard seed="<<seed<<" result="<<result<<" max_wait_ticks="<<wait<<std::endl;
        check(result==1 || result==2,"historical duel did not finish");
        check(wait<500,"base or pass queue regression");
    }
}
void passEndurance() {
    int peak=0;
    // Independent matches. Keep each batch bounded and report in seed order.
    bool finished=true;
    for (bool four:{false,true}) for (int base:{1,5}) {
        std::array<std::future<Traffic>,4> batch;
        for (int i=0;i<4;++i) {
            const int seed=base+i;
            if (!four && (seed==1 || seed==7)) continue; // covered by historicalTraffic
            batch[i]=std::async(std::launch::async,[four,seed] {
                Traffic t;
                t.result=duel(1,2,2,seed,t.wait,four,&t);
                return t;
            });
        }
        for (int i=0;i<4;++i) if (batch[i].valid()) {
            const auto t=batch[i].get();
            std::cout<<"PASS players="<<(four?4:2)<<" seed="<<base+i<<" result="<<t.result
                     <<" duration="<<t.finish<<" max_wait_ticks="<<t.wait<<" tick="<<t.when
                     <<" unit="<<t.unit<<" at="<<col(t.at)<<","<<row(t.at)
                     <<" goal="<<col(t.goal)<<","<<row(t.goal)<<std::endl;
            finished&=t.result>0;
            peak=std::max(peak,t.wait);
        }
    }
    check(finished,"Glacier endurance battle did not finish");
    check(peak<500,"Glacier endurance queue regression");
}
void extendedCampaigns() {
    // Everybody, including the local seat here, issues ordinary orders.
    // Include an alliance and both extremes of the economy on the live maps.
    for (int i=0;i<4;++i) {
        const int map=i==0?0:i==1?1:2;
        const bool team=i==1 || i==3;
        Setup s{Mode::skirmish,map,2,i%2?10000:3000,1+i%2,17+i};
        s.growth=i%3;
        for (int j=0;j<s.capacity();++j) {
            if (team) s.seats[j].team=1+j/2;
            s.seats[j].skill=j==1?1:2;
            s.seats[j].spawn=(j+1)%s.capacity();
        }
        auto m=Match::begin(s);
        auto& field=m.world;
        auto lead=west(2,s.seed);
        int peak=0,captures=0,trained=0,delivered=0;
        int rotations=0;
        while (!field.result && field.ticks<75000) {
            m.step();
            if (field.active(0) && !field.result) lead.think(field);
            for (const auto& u:field.all) if (u.alive()) {
                if (portable(u.kind) && u.wait>peak) {
                    peak=u.wait;
                    if (peak==450) std::cout<<"CAMPAIGN BLOCK seed="<<s.seed<<" tick="<<field.ticks
                        <<" unit="<<u.id<<" kind="<<u.kind<<" action="<<u.action<<" at="<<col(u.pos)
                        <<","<<row(u.pos)<<" goal="<<u.goal<<" target="<<u.target<<std::endl;
                }
                if (factory(u.kind) && u.facing>=0) rotations|=1<<u.facing;

            }
            if (!(field.ticks%2500)) {
                Match copy;
                check(field.safe() && decode(encode(m),copy) && copy==m,"campaign snapshot");
            }
        }
        for (const auto& faction:field.team) {
            trained+=faction.trained;delivered+=faction.delivered;captures+=faction.captured;
            check(faction.credits>=0,"negative balance");
        }
        std::cout<<"CAMPAIGN map="<<map<<" seed="<<s.seed<<" team="<<team<<" funds="<<s.funds
                 <<" growth="<<s.growth<<" ticks="<<field.ticks<<" result="<<field.result
                 <<" trained="<<trained<<" delivered="<<delivered<<" rotations="<<rotations
                 <<" captures="<<captures<<" peak="<<peak<<std::endl;
        check(field.result && trained && delivered && rotations,"extended campaign stalled");
        check(peak<500,"extended campaign queue regression");
    }
}
void ladder() {
    int longest=0,battles=0,higher=0;
    for (int seed=1;seed<3;++seed) for (int map=0;map<2;++map) {
        std::array<std::future<Traffic>,levels*levels> games;
        for (int a=0;a<levels;++a) for (int b=0;b<levels;++b) if (a!=b)
            games[a*levels+b]=std::async(std::launch::async,[map,a,b,seed] {
                Traffic t;
                t.result=duel(map,a,b,seed,t.wait,false,&t);
                return t;
            });
        for (int a=0;a<levels;++a) for (int b=0;b<levels;++b) if (a!=b) {
            const auto t=games[a*levels+b].get();
            longest=std::max(longest,t.wait);
            if (t.wait>=250 || (map==1 && a==2 && b==1 && seed==2))
                std::cout<<fieldNames[map]<<" "<<levelNames[a]<<"/"<<levelNames[b]<<" seed="<<seed
                         <<" max_wait_ticks="<<t.wait<<" tick="<<t.when<<" at="<<col(t.at)<<","<<row(t.at)<<std::endl;
            check(t.result==1 || t.result==2,"every battle ends");
            higher+=int(t.result==(a>b?1:2)); ++battles;
        }
    }
    std::cout<<"LADDER battles="<<battles<<" higher="<<higher<<" longest wait="<<longest*2/25<<"s\n";
    check(higher*4>=battles*3,"a higher level is stronger");
    // Hard vs normal on Glacier (seed 2) reached 732 ticks.
    passEndurance();
    check(longest<500,"somebody waited too long");
}
void traffic() {
    // A tank asleep in the loading bay is moved on and the truck gets in.
    auto w=World::start(2);
    w.spawn(0,hq,cell(4,20)); w.spawn(0,generator,cell(4,24));
    const int plant=w.spawn(0,processor,cell(10,20));
    w.paint(cell(18,22),50);
    check(w.spawn(0,broadsword,cell(11,22)),"sleeper");
    const int truck=w.spawn(0,bullpup,cell(16,22));
    w.team[0].credits=0; w.get(truck)->cargo=100; w.get(truck)->action=haul;
    for (int i=0;i<400;++i) w.step();
    check(plant && w.team[0].delivered>=1000,"a blocked bay clears");
    // A whole company sent to the loading bay stops around it, not in it.
    std::vector<int> company;
    for (int i=0;i<20;++i) company.push_back(w.spawn(0,i%2?broadsword:guard,cell(20+i%5,28+i/5)));
    for (int id:company) check(id && !w.direct(id,cell(11,22)),"company order");
    w.get(truck)->cargo=100; w.get(truck)->action=haul;
    const int before=w.team[0].delivered;
    int queued=0;
    for (int i=0;i<1200;++i) { w.step(); queued=std::max(queued,w.get(truck)->wait); }
    check(w.team[0].delivered>before && queued<125,"trucks get past a company");
    for (int id:company) {
        const int x=col(w.get(id)->pos),y=row(w.get(id)->pos);
        check(!(x>=10 && x<=12 && y>=22 && y<=23),"nobody parks on the doorstep");
    }
    // Shut in behind rock: as near as it gets, then the order is over.
    for (int y=38;y<=42;++y) for (int x=38;x<=42;++x) if (x==38 || x==42 || y==38 || y==42) w.paint(cell(x,y),-1);
    const int scoutCar=w.spawn(0,eagle,cell(30,40));
    check(!w.direct(scoutCar,cell(40,40)),"order into a pocket");
    for (int i=0;i<500;++i) w.step();
    const auto* a=w.get(scoutCar);
    check(a->action==idle && span(a->pos,cell(40,40))<=4,"stops beside the pocket");
    // Somebody builds on the spot it was sent to.
    const int late=w.spawn(0,guard,cell(30,50));
    check(!w.direct(late,cell(45,50)),"order");
    for (int i=0;i<60;++i) w.step();
    check(w.spawn(0,generator,cell(45,50)),"built there");
    for (int i=0;i<700;++i) w.step();
    check(w.get(late)->action==idle && span(w.get(late)->pos,cell(45,50))<=2 && w.safe(),"stops beside the building");
    std::cout<<"TRAFFIC bay=cleared pocket=ok building=ok\n";
}
void honest() {
    // What the computer may not know, it does not act on. An opposing unit
    // out of its sight changes nothing.
    for (int level=0;level<levels;++level) {
        auto a=Match::begin({Mode::skirmish,0,level,5000,2,7}),b=a;
        const int hidden=cell(10,3);
        check(b.world.spawn(0,cyclops,hidden) && !b.world.seen(1,*b.world.get(b.world.at(hidden))),"hidden gun");
        for (int i=0;i<1500;++i) {
            a.step(); b.step();
            check(a.cpu==b.cpu && a.world.team[1]==b.world.team[1],"the computer knew");
        }
        // It starts with what the player starts with, and pays for the rest.
        const auto& t=a.world.team[1];
        check(t.spent+t.credits==5000+t.delivered,"the books balance");
    }
    std::cout<<"HONEST hidden units ignored, books balance\n";
}
void lobby() {
    for (int map=0;map<fields;++map) for (int c=0;c<8;++c) {
        Setup s{Mode::skirmish,map,1,5000,1,17};
        s.growth=c%3;
        for (int i=0;i<s.capacity();++i) {
            auto& p=s.seats[i];
            p.color=(c+i)%8; p.spawn=(i+1)%s.capacity(); p.skill=i%3;
        }
        if (map) {
            s.seats[1].team=s.seats[2].team=2;
            s.seats[3].role=closed;
            std::swap(s.seats[0].role,s.seats[2].role);
        }
        auto m=Match::begin(s);
        auto& w=m.world;
        check(w.sides()==(map?3:2) && w.regrowth==s.growth && w.serial==w.sides()+1,"active slots");
        for (int i=0;i<w.sides();++i) {
            const auto& seat=s.seats[s.seatFor(i)];
            check(w.banner[i]==paintBase+seat.color && w.get(w.first(i,hq))->pos==pads[map][seat.spawn],"seat binding");
        }
        if (map) {
            check(w.allied(0,2) && !w.allied(0,1) && m.cpu.level==0 && m.rivals[0].level==1 &&
                  w.visible(0,w.starts[2]),"shared team sight and AI levels");
            const int tank=w.spawn(0,broadsword,offset(w.starts[2],-1,1));
            check(tank && w.direct(tank,w.starts[2]),"allied yard protected");
            check(w.spawn(2,guard,offset(w.starts[2],-2,1)) && !w.acquire(*w.get(tank),w.get(tank)->pos,4,true),"no allied auto fire");
            w.erase(w.first(0,hq)); m.step();
            check(!w.result && w.active(2) && m.rivals[1]==Commander{},"team survives first elimination");
            w.erase(w.first(1,hq)); m.step();
            check(w.result==1,"allied victory");
        }
        Match copy;
        check(decode(encode(m),copy) && copy==m,"roster round trip");
    }
    Setup s{Mode::skirmish};
    s.seats[0].team=s.seats[1].team=1; check(s.problem(),"no enemy");
    s.seats[1].team=0; s.seats[1].color=0; check(s.problem(),"same color");
    std::cout<<"LOBBY maps=3 colors=8 starts=assigned sides=2+3+4 teams=ok levels=individual saves=ok\n";
}
void freeForAll() {
    const Setup setup{Mode::skirmish,1,1,5000,1,37};
    auto m=Match::begin(setup);
    auto& w=m.world;
    check(w.bases==15 && w.sides()==4 && w.safe() && !w.result,"four starting positions");
    check(m.cpu.side==1 && m.rivals[0].side==2 && m.rivals[1].side==3 &&
          m.cpu.random!=m.rivals[0].random && m.rivals[0].random!=m.rivals[1].random,"independent commanders");
    int ore=0;
    for (int p=0;p<tiles;++p) {
        ore+=w.ore[p];
        check(w.ore[p]==w.ore[cell(63-col(p),row(p))] && w.ore[p]==w.ore[cell(col(p),63-row(p))],"equal ore");
    }
    check(ore>=30000 && w.regrowth,"rich ore");
    for (int s=0;s<4;++s) {
        check(w.first(s,hq) && !w.first(s,bullpup) && !w.first(s,processor) && !w.first(s,generator) &&
              w.team[s].credits==setup.funds && w.serial==5,"one yard per side");
        for (int i=0;i<4;++i)
            check(w.visible(s,pads[1][i])==(s==i) && w.known(s,pads[1][i])==(s==i),"private sight");
    }
    Match saved;
    int cpuShots=0,attackers=0,firstShot=0;
    // No orders or extra units. Observe projectiles actually fired at other computers.
    while (!w.result && w.ticks<6000) {
        m.step();
        if (w.ticks==1400) check(decode(encode(m),saved) && saved==m,"four way save");
        if (w.ticks>1400 && w.ticks<=1450) {
            saved.step(); check(saved==m,"four way deterministic continuation");
        }
        for (const auto& e:w.effects) if (e.start==w.ticks && e.damage==shot && e.side>0) {
            const auto* victim=w.get(e.target);
            if (victim && victim->side>0 && victim->side!=e.side) {
                if (!firstShot) firstShot=w.ticks;
                ++cpuShots; attackers|=1<<e.side;
            }
        }
        if (!(w.ticks%250)) check(w.safe(),"four way traffic");
        if (w.ticks>=3500 && cpuShots>=10 && (attackers&(attackers-1))) break;
    }
    std::cout<<"RIVERS ore="<<ore<<" ticks="<<w.ticks<<" CPU shots="<<cpuShots
             <<" attackers="<<attackers<<" first="<<firstShot<<std::endl;
    check(cpuShots>0 && (attackers&(attackers-1)),"computers fought each other");
    for (int i=1;i<4;++i) check(w.team[i].builtCount && w.team[i].trained && w.team[i].delivered,"each AI built, trained and mined");
    check(!w.team[0].trained && !w.team[0].builtCount,"human retains control");
    check(decode(encode(m),saved) && saved==m,"raid state saved");
    for (int i=0;i<50;++i) { m.step(); saved.step(); check(m==saved,"raid resume"); }

    // Verify both directions for every pair, even if one base falls before they meet.
    m=Match::begin(setup);
    int units[4]{};
    for (int s=1;s<4;++s) {
        units[s]=w.spawn(s,guard,cell(29+s,31));
        check(units[s]!=0,"crossfire guard");
    }
    w.reveal();
    for (int s=1;s<4;++s) for (int t=1;t<4;++t) if (s!=t) {
        check(!w.direct(units[s],w.get(units[t])->pos) && w.get(units[s])->action==attack &&
              w.get(units[s])->target==units[t],"all computer pairs are hostile");
    }
    m=Match::begin(setup);
    const int tank=w.spawn(3,broadsword,cell(30,31)),enemy=w.spawn(2,guard,cell(31,31));
    check(tank && enemy,"crossfire units");
    w.get(enemy)->hp=1;
    for (int i=0;i<30 && w.get(enemy);++i) w.step();
    check(!w.get(enemy) && w.team[3].kills==1 && w.team[2].lost==1 && !w.team[0].kills,"AI kill attribution");
    const int reserve=w.spawn(2,dominion,cell(35,32));
    check(reserve && w.erase(w.first(2,hq)),"loss of one base");
    m.step(); check(!w.result && w.active(2),"mobile reserve keeps faction alive");
    w.erase(reserve); m.step();
    check(!w.result && !w.active(2) && !w.first(2,processor) && !w.spawn(2,guard,cell(32,32)),"one defeated");
    check(decode(encode(m),saved) && saved==m,"elimination saved");
    w.erase(w.first(1,hq)); m.step(); check(!w.result && w.active(3),"two defeated");
    w.erase(w.first(3,hq)); m.step(); check(w.result==1,"last base wins");
    m=Match::begin(setup); w.erase(w.first(0,hq)); m.step(); check(w.result==2,"human defeat");
    m=Match::begin(setup);
    for (int s=0;s<4;++s) w.erase(w.first(s,hq));
    m.step(); check(w.result==3,"four way draw");
}
void unattended() {
    // Exercise both capacities and each difficulty with one opponent.
    for (int map:{0,1,2}) for (int level=0;level<levels;++level) {
        auto m=two(map,level,1+map%2,3);
        Match half;
        while (!m.world.result && m.world.ticks<20000) { m.step(); if (m.world.ticks==2000) check(decode(encode(m),half),"half way"); }
        check(m.world.result==2,"an idle player loses");
        while (half.world.ticks<m.world.ticks) half.step();
        check(half==m,"a loaded battle goes the same way");
        std::cout<<"IDLE "<<m.title()<<" "<<levelNames[level]<<" "<<m.world.ticks*2/25<<"s\n";
    }
}
// Older saves are refused, not misread.
void oldSaves() {
    auto m=Match::begin({Mode::skirmish,1,1,5000,2,1});
    for (int i=0;i<300;++i) m.step();
    auto old=encode(m);
    check(old.starts_with("MATCH-5 "),"current save");
    for (const char* tag:{"MATCH-1","MATCH-2","MATCH-3"}) { old.replace(0,7,tag); Match copy; check(!decode(old,copy),"older save refused"); }
    auto legacy=blank(1,2);
    legacy.setup.legacy=true;
    legacy.world.banner={0,1,2,3}; legacy.world.starts.fill(-1);
    Match restored;
    check(decode(encode(legacy),restored) && restored==legacy,"MATCH-4 still loads");
    std::cout<<"OLD SAVES refused\n";
}
void files() {
    auto m=Match::begin({Mode::skirmish,1,2,10000,1,5});
    for (int i=0;i<700;++i) m.step();
    auto bytes=encode(m);
    Match out;
    check(decode(bytes,out) && out==m,"round trip");
    for (std::size_t i:{std::size_t(9),bytes.size()/2,bytes.size()-2}) { auto bad=bytes; bad[i]=bad[i]=='1'?'2':'1'; check(!decode(bad,out),"damage noticed"); }
    check(!decode("",out) && !decode(encode(m.world),out) && out==m,"other files refused");
    const std::filesystem::path file="match-test.sav",old="match-test.sav.bak";
    check(write(file,m),"write"); const auto first=m;
    for (int i=0;i<50;++i) m.step();
    check(write(file,m) && read(file,out) && out==m && read(old,out) && out==first,"one older copy");
    std::filesystem::remove(file); std::filesystem::remove(old);
    std::cout<<"FILES damage=refused backup=ok\n";
}
// The player's free tools next to a computer that plays on.
void workshop() {
    auto m=blank(1,9);
    for (int i=0;i<500;++i) m.step();
    check(!m.world.result && std::none_of(m.world.all.begin(),m.world.all.end(),[](auto& a){return a.alive();}),"an empty map waits");
    auto& w=m.world;
    check(w.spawn(0,hq,cell(4,30)) && w.spawn(1,hq,cell(56,30)),"headquarters");
    m.survey();
    for (int x=46;x<52;++x) w.paint(cell(x,38),50);
    for (int i=0;i<4000;++i) m.step();
    check(w.team[1].builtCount>=3 && w.team[1].delivered>0,"the computer settles a map made by hand");
    check(w.team[0].builtCount==0 && w.team[0].credits==5000,"and leaves the player's side alone");
    // Units given to it join its army, and any fog can be saved.
    const int gift=w.spawn(1,cyclops,cell(50,20));
    check(gift!=0,"gift");
    Match copy;
    for (int fog:{0,1,2}) { w.fog=fog; w.reveal(); check(decode(encode(m),copy) && copy==m,"save under any fog"); }
    for (int i=0;i<9000 && !w.result;++i) m.step();
    check(w.result==2 && w.safe(),"it still goes for the player");
    std::cout<<"WORKSHOP empty map=played fog=saved\n";
}
}
// A player who switched sides may hold the computer's production. The
// computer takes it off hold again instead of waiting forever.
// Both starts of a two-player field reveal the same amount of ground.
void fairStart() {
    for (int map=0;map<fields;++map) {
        auto m=Match::begin({Mode::skirmish,map,1,5000,2,1});
        int seen[4]{};
        for (int p=0;p<tiles;++p) for (int side=0;side<m.world.sides();++side) seen[side]+=m.world.visible(side,p);
        for (int side=1;side<m.world.sides();++side) check(seen[side]==seen[0],"uneven start vision");
        std::cout<<"START "<<fieldNames[map]<<" vision="<<seen[0]<<"\n";
    }
}
// The side passes of GLACIER PASS carry trucks to the ore behind them as
// well as armies. Two tiles locked up with traffic both ways.
void glacierPasses() {
    auto m=Match::begin({Mode::skirmish,1,1,5000,2,1});
    const auto& w=m.world;
    for (int y:{21,22,23,40,41,42}) for (int half:{0,1}) {
        int open=0;
        for (int x=half?40:13;x<(half?51:24);++x) open+=!w.rock[cell(x,y)];
        check(open>=4,"GLACIER side pass too narrow");
    }
    std::cout<<"GLACIER passes\n";
}
void heldProduction() {
    auto m=Match::begin({Mode::skirmish,0,1,5000,2,3});
    auto& w=m.world;
    auto busy=[&]{
        for (const auto& a:w.all) if (a.ready() && a.side==1 && factory(a.kind) && a.n) return true;
        return false;
    };
    for (int i=0;i<12000 && !(busy() && w.building(1));++i) m.step();
    int held=0;
    for (auto& a:w.all) if (a.ready() && a.side==1 && factory(a.kind) && a.n && w.hold(1,a.queue[0])==1) ++held;
    if (const int yard=w.building(1)) { w.cancel(yard); ++held; }
    check(held>0,"nothing to hold");
    const int trained=w.team[1].trained,built=w.team[1].builtCount;
    for (int i=0;i<4000 && !w.result;++i) m.step();
    for (const auto& a:w.all) if (a.ready() && a.side==1 && a.n) check(a.enabled,"production left on hold");
    check(w.team[1].trained+w.team[1].builtCount>trained+built,"production resumed");
    std::cout<<"HELD resumed="<<held<<"\n";
}
int main(int argc,char**) {
// Any argument leaves out the long games.
    try { lobby(); commanderRules(); specialOrders(); recovery(); heldProduction(); fairStart(); glacierPasses(); replaceProcessor(); duelObjective(); freeForAll(); files(); traffic(); turretLane(); mapTraffic(); honest(); workshop(); unattended(); oldSaves(); if (argc==1) { historicalTraffic(); extendedCampaigns(); ladder(); } }
    catch (const std::exception& e) { std::cerr<<"MATCH "<<e.what()<<"\n"; return 1; }
}
