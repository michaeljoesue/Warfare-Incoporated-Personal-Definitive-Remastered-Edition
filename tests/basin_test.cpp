#include "wi/match.hpp"
#include <iostream>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <filesystem>
#include <fstream>
using namespace wi::basin;
namespace {
void check(bool test,const char* why) { if (!test) throw std::runtime_error(why); }
void run(World& w,int n) { while (n-->0) w.step(); }
void resume(const World& w,int n) {
    World next,base=w;
    auto raw=encode(w);
    check(decode(raw,next) && next==w,"save roundtrip");
    raw.back()^=1;
    check(!decode(raw,next) && next==w,"bad save");
    for (int i=0;i<n;++i) { base.step(); next.step(); check(base==next,"continuation"); }
}
// Run until the first burst against the target has landed in full.
int burst(World& w,int shooter,int target) {
    const int before=w.get(target)->hp;
    for (int t=0;t<40 && !w.get(shooter)->delay;++t) w.step();
    check(w.get(shooter)->delay>0,"never fired");
    for (int t=0;t<9;++t) w.step();
    return before-w.get(target)->hp;
}
void stability() {
    for (int room:{0,1,9,10,11,19,20,21}) {
        World w;
        w.spawn(0,generator,cell(2,8));
        const int plant=w.spawn(0,processor,cell(4,4));
        auto* truck=w.get(w.spawn(0,bullpup,cell(5,6)));
        check(plant && truck,"remainder layout");
        truck->action=haul; truck->cargo=100; truck->home=plant; truck->service=dockIn;
        w.team[0].credits=3000-room;
        w.step();
        const int units=std::min(2,room/10);
        check(truck->cargo==100-units && w.team[0].credits==3000-room+10*units &&
              w.team[0].delivered==units*10,"fractional storage lost ore");
        resume(w,4);
        check(w.spawn(0,warehouse,cell(9,9)),"expand");
        run(w,80);
        check(truck->cargo==0 && w.team[0].delivered==1000,"odd load did not balance");
    }
    for (bool assigned:{false,true}) {
        World w; w.team[0].credits=0;
        const int reachable=w.spawn(0,processor,cell(2,15));
        const int isolated=w.spawn(0,processor,cell(17,7));
        for (int y=0;y<height;++y) check(w.paint(cell(15,y),-1),"divide plants");
        auto* truck=w.get(w.spawn(0,bullpup,cell(12,9)));
        check(reachable && isolated && truck,"two plants");
        truck->action=haul; truck->cargo=100; truck->home=assigned?isolated:0;
        w.step();
        if (!assigned) check(truck->home==reachable,"ignored connected plant");
        resume(w,140); run(w,900);
        check(w.team[0].delivered==1000 && !truck->cargo && w.safe(),"stranded load");
    }
    for (bool advance:{false,true}) {
        World w; w.fog=1;
        const int car=w.spawn(0,eagle,cell(8,10)),dest=cell(20,10);
        check(w.spawn(1,dominion,dest) && car,"fog layout");
        w.reveal();
        check(!w.direct(car,dest,false,advance) && w.get(car)->action==(advance?sweep:travel) &&
              !w.get(car)->target && w.get(car)->goal==dest,"unknown tile revealed enemy");
        check(!w.direct(car,dest,true,advance) && !w.get(car)->refs[0],"hidden contact queued");
        w.fog=0;
        check(!w.direct(car,dest) && w.get(car)->action==attack,"visible contact ignored");
    }
    for (int k:{eagle,gatling}) {
        World w;
        w.spawn(0,generator,cell(3,4));
        const int car=w.spawn(0,k,cell(8,10)),victim=w.spawn(1,dominion,cell(10,10));
        check(car && victim && burst(w,car,victim)==burstHit(k,dominion),"displayed burst");
    }
    std::cout<<"STABILITY capacity=8 cases balanced routes=divided+retarget fog=blind bursts=exact\n";
}
void solarClock() {
    Daylight d{Daylight::day,12,17};
    check(d.validAt(17) && !d.validAt(16) && d.position(17)==1 &&
          d.position(2267)==2 && d.position(4517)==3 && d.position(6767)==0 &&
          d.position(9017)==1 && d.position(9016,1)==1,"day length and wrap");
    d.changePeriod(2267,24);
    check(d.validAt(2267) && d.position(2267)==2 && d.position(6767)==3,"keep light changing speed");
    auto w=World::start(1);
    check(w.light.minutes==12 && encode(w).starts_with("BASIN-13 "),"new outpost lighting");
    auto other=w; other.light={Daylight::night,0};
    run(w,160); run(other,160); other.light=w.light;
    check(w==other,"lights changed simulation");
    w.light={Daylight::dusk,1,151}; resume(w,15); other=w;
    for (Daylight bad: {Daylight{-1,1},Daylight{4,0},Daylight{1,121},Daylight{2,1,161},Daylight{3,0,4}}) {
        auto invalid=w; invalid.light=bad;
        check(!decode(encode(invalid),other) && other==w,"reject invalid light save atomically");
    }
    const auto file=std::filesystem::path("daylight-regression.map");
    World layout; layout.light={Daylight::night,6,2}; layout.ticks=10;
    check(writeMap(file,layout) && readMap(file,other) && other.light==Daylight{3,6,0},"map initial light");
    { std::ofstream append(file,std::ios::app); append<<"light 2 1\n"; }
    check(!readMap(file,other) && other.light==Daylight{3,6,0},"duplicate daylight directive");
    std::filesystem::remove(file);
    std::cout<<"DAYLIGHT cycle=9000 ticks save=ok map=ok simulation=identical\n";
}
void waterways() {
    World w;
    check(encode(w).starts_with("BASIN-13 "),"world encoding");
    for (int y=0;y<height;++y) for (int x=24;x<=28;++x)
        check(w.landscape(cell(x,y),'~'),"river");
    for (int x=24;x<=28;++x) for (int y=16;y<=18;++y)
        check(w.landscape(cell(x,y),'='),"bridge deck");
    check(!w.landscape(cell(1,1),'=') && !w.fits(generator,cell(25,16)) &&
          w.fits(bullpup,cell(25,16)) && !w.fits(guard,cell(25,15)),"bridge and river rules");
    check(encode(w).starts_with("BASIN-13 ") && encode(w).find(w.land)!=std::string::npos,"custom world encoding");
    for (int kind:{guard,broadsword,bullpup}) {
        auto test=w;
        const int id=test.spawn(0,kind,cell(19,17)),goal=cell(34,17);
        check(id && test.direct(id,cell(26,15)) && !test.direct(id,goal),"crossing order");
        bool over=false;
        for (int i=0;i<300 && test.get(id)->pos!=goal;++i) {
            test.step();
            const int p=test.get(id)->pos;
            check(!test.rock[p] && test.safe(),"unsafe bridge movement");
            if (!over && test.surface(p)=='=') {
                check(!test.landscape(p,'~'),"painting under a crossing unit");
                resume(test,10);
                over=true;
            }
        }
        check(over && test.get(id)->pos==goal,"cross via Atlas");
    }
    std::cout<<"WATER river=blocked bridge=guard+tank+miner save=continued\n";
}
void structureClock() {
    static_assert(buildUp==50 && sellDown==50);
    World w;
    const int yard=w.spawn(0,hq,cell(3,9)),p=cell(1,6);
    check(yard && !w.order(yard,generator),"order at yard");
    run(w,duration(generator));
    auto old=w;
    check(!old.place(0,p,0,Rules::clearance) && !old.get(old.at(p))->transition &&
          old.effects.back().end-old.ticks==25,"old visual timing");
    const int legacy=old.at(p);
    check(old.sell(legacy,Rules::clearance) && !old.at(p) && old.team[0].credits==4625,"old immediate refund");
    auto prior=w;
    check(!prior.place(0,p,0,Rules::vulnerableSites) && prior.grid(0).power==40,"old immediate connection");
    for (int i=0;i<buildUp;++i) prior.step(Rules::vulnerableSites);
    check(prior.sell(prior.at(p),Rules::vulnerableSites) && prior.grid(0).power==40,"old sale power");
    check(!w.place(0,p,0),"place for exposure");
    check(w.grid(0).power==0,"new site isolated");
    for (int k:{hrc,vts,rocket}) {
        World load;
        const int f=load.spawn(0,k,cell(18,18));
        check(f!=0,"test load");
        load.get(f)->transition=1;
        run(load,buildUp-1);
        check(!load.grid(0).load && !load.get(f)->operating(),"load remains offline until handoff");
        load.step();
        check(load.grid(0).load==10 && load.get(f)->operating(),"load connected");
        check(load.sell(f) && !load.grid(0).load && load.at(cell(18,18))==f,"sale disconnects but occupies");
        resume(load,4);
    }
    const int id=w.at(p);
    auto impact=[&](int wait,int event) {
        const int when=w.ticks+wait;
        w.effects.push_back({cyclops,1,p,p,w.ticks,when,when+1,id,event});
    };
    check(w.get(id)->remaining(w.ticks)==50 && !w.sell(id) && !w.fits(generator,p),"occupied on placement");
    w.effects.clear(); // never use the optional FX pool as the clock
    check(encode(w).starts_with("BASIN-16 "),"phase encoding");
    // A real attack order, in addition to deterministic same-tick impacts.
    auto live=w;
    live.fog=0;
    const int gun=live.spawn(1,cyclops,cell(5,6));
    check(gun && !live.direct(gun,p) && burst(live,gun,id)==hitOn(cyclops,generator) &&
          live.get(id)->transition,"enemy targets the rising site");
    auto killed=[&](World target,int victim) {
        auto& a=*target.get(victim);
        const int tile=a.pos,kind=a.kind,facing=a.facing,credits=target.team[0].credits;
        a.hp=1;
        const int now=target.ticks;
        for (int j=0;j<2;++j)
            target.effects.push_back({cyclops,1,tile,tile,now,now+1,now+5,victim,shot});
        resume(target,3);
        target.step();
        check(!target.get(victim) && !target.at(tile) && target.fits(kind,tile,0,facing) &&
              !target.scars.empty() && target.team[0].lost==1 && target.team[1].kills==1,
              "lethal impact removes site and credits exactly one kill");
        for (int q:apron(kind,tile,facing)) check(target.fits(wall,q),"collapse frees exit");
        check(std::count_if(target.effects.begin(),target.effects.end(),[&](const Effect& e){
            return e.damage==destroyed && e.dest==tile && e.kind==kind && e.facing==facing &&
                   e.start==now+1 && e.end==e.start+wreck;
        })==1,"one normal directional wreck");
        check(std::none_of(target.effects.begin(),target.effects.end(),[](const Effect& e){
            return e.damage==salvaged;
        }),"no sale effect on destruction");
        resume(target,3);
        run(target,55);
        check(target.team[0].credits==credits && target.team[0].lost==1 && target.team[1].kills==1 &&
              !target.team[0].trained && !target.get(victim),"no sale, queue refund or second death");
    };
    killed(w,id);
    impact(1,shot);
    old=w;
    old.step(Rules::structures);
    check(old.get(id)->hp==spec[generator].hp,"revision 8 building still shielded");
    w.step();
    check(w.get(id)->hp==152 && !w.get(id)->damagedAppearance(),"first hit on placement");
    run(w,47);
    impact(1,forced); impact(1,shot);
    w.step();
    check(!w.grid(0).power && !w.sell(id) && w.get(id)->hp==56 && !w.get(id)->damagedAppearance() &&
          w.get(id)->remaining(w.ticks)==1,"last build tick retains normal pose");
    check(std::none_of(w.effects.begin(),w.effects.end(),[](const Effect& e){return e.damage==wounded;}),
          "no damage plume during construction");
    resume(w,2); w.step();
    check(w.grid(0).power==40 && w.get(id)->hp==56 && w.get(id)->damagedAppearance() && !w.get(id)->transition,
          "completed material follows actual HP");
    const int balance=w.team[0].credits;
    check(w.sell(id) && !w.grid(0).power && !w.sell(id) && w.team[0].credits==balance && !w.team[0].lost &&
          !w.get(id)->damagedAppearance(),"damaged sale starts once with normal pose");
    impact(1,shot);
    old=w;
    old.step(Rules::structures);
    check(old.get(id)->hp==56,"revision 8 sale still shielded");
    run(w,48);
    check(w.get(id)->hp==8,"incoming fire reaches seller");
    killed(w,id); // would have settled one tick later
    w.effects.push_back({guard,0,p,p,w.ticks,w.ticks+1,w.ticks+2,0,forced});
    w.step();
    check(w.at(p)==id && !w.fits(generator,p) && !w.sell(id) && w.get(id)->hp==5 &&
          !w.get(id)->damagedAppearance() && !w.team[0].lost && w.team[0].credits==balance,
          "forced fire hits occupied sale site on last tick");
    resume(w,3);
    auto bad=w;
    bad.get(id)->transition=-(w.ticks-sellDown+1);
    check(!decode(encode(bad),old),"expired sale rejected");
    w.step();
    check(!w.at(p) && w.fits(generator,p) && w.team[0].lost==1 && w.team[0].credits==balance+375 &&
          !w.sell(id) && !w.team[1].kills,"release and credit on tick 50");
    check(w.spawn(0,generator,p) && w.get(w.at(p))->canSell(),"same-site replacement has its own clock");
    run(w,50);
    check(w.team[0].credits==balance+375 && w.at(p)!=id,"no duplicate refund");
    for (int kind:{hrc,vts}) for (int facing=0;facing<4;++facing) {
        World gate;
        const int origin=cell(18,18),owner=gate.spawn(0,kind,origin,facing);
        const int unit=kind==hrc?guard:eagle;
        check(owner && gate.spawn(0,generator,cell(5,5)) && !gate.order(owner,unit),"sale gate setup");
        run(gate,duration(unit));
        check(gate.get(owner)->recruit==unit && gate.sell(owner),"sale at paid gate");
        const int paid=gate.team[0].credits;
        killed(gate,owner); // destruction also forfeits the paid recruit
        run(gate,sellDown-1);
        const auto exit=apron(kind,origin,facing);
        for (int q:exit) check(!gate.fits(wall,q),"apron locked until sale ends");
        check(gate.at(origin)==owner && !gate.team[0].trained && gate.team[0].credits==paid,"no early dispatch or refund");
        resume(gate,2); gate.step();
        for (int q:exit) check(gate.fits(wall,q),"apron released with footprint");
        check(gate.fits(kind,origin,0,facing) && gate.team[0].credits==5000+cost(kind)/2 &&
              !gate.team[0].spent && !gate.team[0].trained,"paid gate refunded on sale");
    }
    std::cout<<"R5 build=50 sale=50 damage=ok collapse=once paid-loss=ok legacy=ok boundary=ok resume=ok\n";
}
void building() {
    // Hash every length-prefixed exit path against T48's private map.
    std::uint32_t signature=2166136261u;
    const auto append=[&](int n) { signature=(signature^std::uint32_t(n))*16777619u; };
    for (int pose=150;pose<270;++pose) {
        const YardCycle cycle{0,pose,0};
        int lifts=0;
        while (lifts<=37 && cycle.returning(lifts)<270) ++lifts;
        check(lifts<=37,"unbounded crane withdrawal");
        append(lifts);
        for (int i=0;i<lifts;++i) append(cycle.returning(i));
        for (int i=0;i<90;++i) check(cycle.returning(lifts+i)==270+i,"single finish");
        check(!cycle.returning(lifts+90),"crane parked");
    }
    check(signature==4257235508u,"T48 withdrawal paths");
    const YardCycle early{0,28,12};
    check(early.returning(121)==149 && early.returning(122)==270 && !early.returning(212),"no premature weld");
    for (int i=0;i<12000;++i)
        check(YardCycle::working(i)==(i<150?i:150+(i-150)%120),"weld repeat");
    std::cout<<"YARD T48 exits=120 finish=once early=skip-weld\n";
    auto w=World::start();
    const int id=w.first(0,hq);
    check(spec[hq].w==4 && spec[hq].h==4 && w.at(cell(6,12))==id && !w.at(cell(7,12)),"yard footprint");
    World edge;
    const int mobile=edge.spawn(0,dominion,cell(63,63));
    check(!edge.canSettle(mobile,cell(61,60)) && !edge.canSettle(mobile,cell(60,61)) &&
          edge.deploy(mobile) && edge.get(mobile)->pos==cell(60,60) && edge.at(cell(63,63))==mobile,"yard at edge");
    check(w.requirement(0,processor) && w.requirement(0,wall) && w.requirement(0,gatling),"locks");
    // OpenD2K: the yard builds first, then the building is placed.
    check(w.order(id,processor),"needs a generator");
    check(!w.order(id,generator) && w.building(0)==id && w.order(id,warehouse),"one at a time");
    run(w,60); resume(w,40);
    const int paid=w.get(id)->paid;
    check(paid==750*6000/12500 && !w.finished(0) && !w.at(cell(1,6)),"paid as it goes");
    check(w.cancel(id) && w.get(id)->n && !w.get(id)->enabled,"hold");
    run(w,20); check(w.get(id)->paid==paid,"held");
    check(!w.order(id,generator) && w.get(id)->enabled,"resume");
    check(w.cancel(id) && w.cancel(id) && w.team[0].credits==5000 && !w.building(0),"refund");
    check(!w.order(id,generator),"generator again");
    run(w,125); check(w.finished(0) && w.team[0].credits==4250 && !w.grid(0).power,"finished in the yard");
    check(w.get(id)->yard.pose==180 && w.get(id)->yard.ready==w.ticks,"generator withdrawal");
    resume(w,52);
    check(w.place(0,cell(4,3)) && w.place(0,cell(3,9)) && w.finished(0),"placement rules");
    check(!w.place(0,cell(1,6)) && !w.grid(0).power && !w.building(0),"placed");
    check(!w.order(id,processor),"processor");
    run(w,25);
    check(w.get(id)->yard.pose==180 && w.get(id)->work==2500,"return does not block production");
    resume(w,35);
    run(w,25);
    check(w.get(id)->yard.ready==-1 && w.get(id)->yard.delay==48,"next pickup after return");
    resume(w,5);
    run(w,137); check(!w.place(0,cell(4,6)),"place processor");
    check(!w.first(0,bullpup),"miner waits for commissioning");
    run(w,buildUp);
    check(w.grid(0).storage==3000 && w.first(0,bullpup),"processor gift");
    check(!w.order(id,warehouse),"storage");
    run(w,187); check(!w.place(0,cell(1,12)),"place warehouse");
    run(w,buildUp);
    check(w.grid(0).storage==8000,"capacity");
    check(!w.requirement(0,vts) && !w.requirement(0,rocket) && !w.requirement(0,gatling),"towers need only power");
    const int tower=w.spawn(0,rocket,cell(8,12));
    check(w.powered(*w.get(tower)),"tower guides itself");
    w.spawn(0,gatling,cell(8,14)); w.spawn(0,gatling,cell(9,14));
    check(!w.powered(*w.get(tower)) && w.constructionPace(0)==100,"brownout stops towers, not the yard");
    w.spawn(0,generator,cell(1,16));
    check(w.powered(*w.get(tower)) && w.constructionPace(0)==100,"recovered");
    auto yardAt=[&](){ for (int p=0;p<tiles;++p) if (row(p)>20 && w.fits(hq,p)) return w.spawn(0,hq,p); return 0; };
    check(yardAt() && yardAt() && w.constructionPace(0)==100,"more yards are not faster");
    // Original reach: towers never extend the base.
    check(w.near(0,cell(10,14),gatling) && !w.near(0,cell(11,14),gatling) && !w.near(0,cell(10,14),generator),"original reach");
    auto* base=w.get(id); base->hp-=10; base->repair=1;
    const int credit=w.team[0].credits;
    run(w,10); check(base->hp==500 && w.team[0].credits>=credit-10,"repair");
    check(!w.order(id,gatling),"tower job");
    run(w,10);
    const int before=w.team[0].credits,owed=w.get(id)->paid;
    check(owed>0 && w.erase(id) && w.team[0].credits==before && !w.building(0),"a lost yard keeps nothing");
    std::cout<<"BASIN build=yard place=3tiles+tower4 hold=ok refund=ok pace=original towers=power\n";
}
int sentry(World& w,int p) {
    const int id=w.spawn(0,guard,p);
    check(id!=0,"hold the exit");
    w.get(id)->action=guarding;
    return id;
}
void rotatedFactories() {
    const int p=cell(18,18);
    constexpr int nearBay[]{cell(20,21),cell(17,20),cell(18,17),cell(21,18)};
    constexpr int vehicleBay[]{cell(22,22),cell(17,22),cell(17,17),cell(22,17)};
    for (int f=0;f<4;++f) for (int kind:{hrc,vts}) {
        World w;
        const int unit=kind==hrc?guard:eagle;
        const auto lanes=apron(kind,p,f);
        check(lanes.cells[0]==(kind==hrc?nearBay[f]:vehicleBay[f]),"rotated landing");
        check(!w.fits(kind,p,0,4) && !w.fits(kind,p,0,-2),"invalid angle");
        check(w.spawn(0,generator,cell(4,4),f)!=0,"power");
        const int id=w.spawn(0,kind,p,f);
        check(id && w.get(id)->def().w==(kind==hrc?3:4),"oriented footprint");
        for (int cellId:lanes)
            check(!w.paint(cellId,-1) && !w.fits(wall,cellId) && w.fits(unit,cellId),"reserved apron");
        auto file=std::filesystem::temp_directory_path()/"wi-rotated-factory.map";
        World loaded;
        check(writeMap(file,w) && readMap(file,loaded) &&
              loaded.get(loaded.first(0,kind))->facing==f,"directional map");
        std::filesystem::remove(file);
        // An exhausted vein under an exit must not grow back into it
        // and turn a legal late-game save into a blocked placement.
        const int bay=lanes.cells[0];
        w.vein[bay]=50;
        int neighbour=-1;
        for (int x:{-1,1}) for (int y:{-1,1}) {
            const int q=offset(bay,x,y);
            if (!w.at(q) && !lanes.contains(q)) neighbour=q;
        }
        check(valid(neighbour) && w.paint(neighbour,50),"neighbouring ore");
        w.regrow();
        check(!w.ore[bay],"active apron remains clear of ore");
        resume(w,1);
        check(w.paint(neighbour,0),"ore cleanup");
        {
            auto test=w;
            auto& actor=*test.get(id);
            check(!test.order(id,unit) && actor.roomLevel(test.ticks)==0,"first order light");
            run(test,2);
            const double level=actor.roomLevel(test.ticks);
            check(level>.34 && level<.36 && encode(test).starts_with("BASIN-15 "),"production rise");
            resume(test,6);
            check(test.cancel(id) && std::abs(actor.roomLevel(test.ticks)-level)<.001,"cancel from current level");
            run(test,1);
            const double fall=actor.roomLevel(test.ticks);
            check(fall>0 && fall<level,"gradual cancellation");
            resume(test,6);
            check(!test.order(id,unit) && std::abs(actor.roomLevel(test.ticks)-fall)<.001,"resume from current level");
            run(test,5);
            check(actor.roomLevel(test.ticks)==1 && encode(test).starts_with("BASIN-14 "),"settled production");
            actor.dispatch=actor.cycleTicks();
            check(actor.roomLevel(test.ticks)==1,"queued dispatch");
            actor.n=0;
            check(actor.roomLevel(test.ticks)<.08,"last dispatch");
        }
        check(!w.order(id,unit) && !w.order(id,unit),"two orders");
        w.team[0].credits=cost(unit);
        run(w,duration(unit));
        auto& b=*w.get(id);
        check(b.recruit==unit && b.dispatch==1 && !w.team[0].credits,"paid at zero credits");
        int block=sentry(w,lanes.cells[0]);
        int far=kind==hrc?sentry(w,lanes.cells[1]):0;
        run(w,b.openAt()+1);
        check(block && b.exitBlocked() && !w.team[0].trained,"hold at open door");
        check(w.dispatchLane(b)==-1,"render lane blocked");
        resume(w,3);
        check(w.erase(far?far:block),"unblock one bay");
        check(w.dispatchLane(b)==(far?1:0),"render lane matches next release");
        w.step();
        const int landing=lanes.cells[far?1:0];
        const auto* a=w.get(w.at(landing));
        check(a && a->kind==unit && a->exitFrom==p && a->exitFacing==f &&
              b.recruit<0 && !b.work && w.team[0].trained==1,"single paid release");
        check(encode(w).starts_with("BASIN-14 "),"extended encoding");
        resume(w,16);
        run(w,50);
        check(w.safe() && !b.dispatch && w.team[0].trained==1 && !w.at(landing),"Atlas clears bay");
    }
    World w;
    check(w.spawn(0,vts,p) && !w.at(offset(p,3,3)) && encode(w).starts_with("BASIN-13 "),"old factory");
    check(!w.fits(hrc,cell(0,0),0,2) && w.fits(hrc,cell(0,0),0,0),"only selected side reserved");
    std::cout<<"T07.1 facings=4 dual-exit=ok factory=4x4 map=ok saves=ok Atlas=ok\n";
}
void gateClearance() {
    const int p=cell(20,20);
    for (int kind:{hrc,vts}) for (int f=0;f<4;++f) {
        const int unit=kind==hrc?trooper:eagle;
        World w;
        const int id=w.spawn(0,kind,p,f);
        check(id && w.spawn(0,generator,cell(4,4)),"gate layout");
        auto& a=*w.get(id);
        auto& funds=w.team[0];
        const auto exitCells=apron(kind,p,f);
        check(!w.order(id,unit) && !w.order(id,unit),"gate queue");
        run(w,duration(unit));
        const int remaining=funds.credits;
        // Both infantry exits, or a single vehicle shoulder with a clear
        // landing. Neither case may produce through a stationary body.
        const int pos=exitCells.cells[kind==hrc?0:1+f%2];
        const int blocker=w.spawn(0,broadsword,pos);
        check(blocker!=0,"idle hull on threshold");
        if (kind==hrc) sentry(w,exitCells.cells[1]);
        World old=w;
        for (int i=0;i<40;++i) old.step(Rules::facings);
        check(old.team[0].trained==(kind==vts?1:0) && old.get(blocker)->pos==pos,"v6 gate behavior");
        run(w,a.openAt());
        check(a.exitBlocked() && !a.work && !a.paid && funds.credits==remaining &&
              w.get(blocker)->action==travel && !funds.trained,"idle yields before release");
        resume(w,36);
        funds.credits=0;
        run(w,64);
        check(!a.dispatch && a.recruit<0 && a.n==1 && !a.work && funds.trained==1 &&
              funds.spent==cost(unit) && w.get(blocker)->pos!=pos && !exitCells.contains(w.get(blocker)->pos) &&
              w.legs>0 && w.safe(),"Atlas clears gate, paid unit delivered exactly once");
        funds.credits=cost(unit);
        run(w,duration(unit)+80);
        check(funds.trained==2 && !a.n && !a.dispatch && w.safe(),"queue resumes");
    }
    for (int kind:{hrc,vts}) {
        World w;
        const int id=w.spawn(0,kind,p,0);
        const int unit=kind==hrc?guard:eagle;
        check(id && w.spawn(0,generator,cell(4,4)) && !w.order(id,unit),"enclosed gate");
        auto& a=*w.get(id);
        const auto exitCells=apron(kind,p,0);
        const int bay=exitCells.cells[0];
        // Enclose every outer edge. Even an empty landing is insufficient.
        for (int q:exitCells) for (int d:{-1,1,-width,width}) {
            const int n=q+d;
            if (!exitCells.contains(n) && !w.at(n) && !w.rock[n]) check(w.paint(n,-1),"seal exit");
        }
        run(w,duration(unit)+60);
        check(a.exitBlocked() && !w.team[0].trained,"gate cannot discharge into pocket");
        const int trapped=w.spawn(0,dominion,bay);
        check(trapped!=0,"trapped unit");
        run(w,24);
        check(a.exitBlocked() && w.get(trapped)->action==idle,"no safe pullout");
        resume(w,10);
        const int outside=bay+width;
        check(w.paint(outside,0) && w.erase(trapped),"reopen the road");
        const int hostile=w.spawn(1,dominion,bay);
        check(hostile!=0,"enemy blocker");
        run(w,12);
        check(!w.team[0].trained && w.get(hostile)->action==idle && w.get(hostile)->pos==bay,"enemy not pushed");
        check(w.erase(hostile),"enemy leaves");
        const int mover=w.spawn(0,guard,bay),goal=bay+width*5;
        check(mover && !w.direct(mover,goal),"explicit departure");
        w.step();
        check(w.get(mover)->goal==goal && !w.team[0].trained,"do not redirect a player order");
        run(w,100);
        check(w.team[0].trained==1 && w.safe(),"reopen after traffic");
    }
    std::cout<<"T07.2 gate=4x2 shoulders=ok pocket=hold idle=Atlas enemy=hold orders=preserved v6=ok\n";
}
void barracksDoor() {
    World w;
    const int power=w.spawn(0,generator,cell(3,3)),id=w.spawn(0,hrc,cell(6,3));
    auto& a=*w.get(id);
    check(a.def().w==3 && a.def().h==3 && !w.fits(generator,cell(8,3)) &&
          w.fits(generator,cell(9,3)) && !w.fits(hrc,cell(61,61)) && w.fits(hrc,cell(61,60)),"barracks footprint");
    for (int y=3;y<=5;++y) for (int x=6;x<=8;++x)
        check(w.at(cell(x,y))==id && !w.fits(guard,cell(x,y)),"all nine tiles occupied");
    check(!w.order(id,guard) && !w.order(id,guard) && !w.direct(id,cell(14,7)),"infantry queue");
    run(w,32);
    w.team[0].credits=0; run(w,40);
    check(a.work==32 && !a.dispatch && a.n==2,"cash stall");
    w.team[0].credits=1000;
    run(w,168);
    check(a.dispatch==1 && a.n==1 && a.recruit==guard && !w.team[0].trained,"opening");
    resume(w,40);
    run(w,doorOpen);
    const int soldier=w.first(0,guard);
    check(soldier && a.n==1 && a.work==doorOpen && w.get(soldier)->exitFrom==a.pos &&
          w.get(soldier)->pos==cell(7,6),"threshold");
    check(w.get(soldier)->display(w.ticks,0).y<w.get(soldier)->place().y,"walk out");
    resume(w,70);
    run(w,doorCycle-doorOpen);
    check(!a.dispatch && a.work==doorCycle && w.team[0].trained==1,"close and resume");
    check(w.cancel(id) && !a.n && !a.work && !a.dispatch,"cancel training");
    run(w,170);
    check(w.get(soldier)->pos==cell(14,7) && w.safe(),"Atlas rally");
    check(w.erase(power) && !w.order(id,guard),"low power order");
    const int l=sentry(w,cell(6,6)),mid=sentry(w,cell(7,6)),r=sentry(w,cell(8,6));
    run(w,200); check(a.work==100,"brownout half speed");
    run(w,240);
    check(l && mid && r && a.dispatch==doorOpen+1 && a.recruit==guard && w.team[0].trained==1,"exit occupied");
    resume(w,15);
    w.erase(r); w.step();
    check(w.team[0].trained==2 && a.recruit==-1 && w.at(cell(8,6)),"release once");
    resume(w,15);
    run(w,doorCycle);
    check(!a.dispatch && !a.n && w.team[0].trained==2 && w.safe(),"back to idle");
    std::cout<<"BARRACKS footprint=3x3 queue=ok cancel=ok stall=ok low_power=ok blocked=ok save=ok rally=ok\n";
}
World trainingGround(int y=10) {
    World w;
    check(w.spawn(0,hrc,cell(10,y)) && w.spawn(0,generator,cell(20,20)),"training ground");
    return w;
}
void blockDoor(World& w) {
    for (int x=10;x<=12;++x) sentry(w,cell(x,13));
}
void paidRecruits() {
    for (int k:{guard,trooper,raider}) {
        // Short by one credit, then spend the last credit. Even the next
        // order being unfunded must not keep a paid soldier in the doorway.
        for (bool blocked:{false,true}) {
            auto w=trainingGround();
            auto& funds=w.team[0];
            const int bar=w.first(0,hrc);
            const auto& a=*w.get(bar);
            if (blocked) blockDoor(w);
            funds.credits=cost(k)-1;
            check(!w.order(bar,k) && !w.order(bar,trooper),"two orders");
            run(w,230);
            check(a.work<duration(k) && a.recruit<0 && !a.dispatch && !funds.trained,"short of final payment");
            ++funds.credits;
            run(w,duration(k)-a.work);
            check(a.recruit==k && a.dispatch==1 && !funds.credits && a.n==1,"paid in full");
            resume(w,30);
            run(w,doorOpen);
            if (blocked) {
                run(w,80);
                check(a.exitBlocked() && !funds.trained && !a.work,"paid and blocked, next order unfunded");
                resume(w,15);
                check(w.erase(w.at(cell(11,13))),"clear middle bay");
                w.step();
            }
            check(funds.trained==1 && a.recruit<0 && w.at(cell(11,13)) &&
                  w.get(w.at(cell(11,13)))->kind==k,"release with zero credits");
            run(w,240);
            check(!a.dispatch && a.n==1 && !a.work && !a.paid && funds.trained==1 &&
                  funds.spent==cost(k) && !funds.credits && w.safe(),"only the next order stalls");
        }
        for (int t:{199,200,206,207,270}) {
            auto w=trainingGround();
            int bar=w.first(0,hrc);
            if (t==270) blockDoor(w);
            check(!w.order(bar,k) && !w.order(bar,trooper),"sale orders");
            run(w,t);
            const int delivered=int(t==207),charged=delivered*cost(k);
            const int balance=w.team[0].credits;
            check(w.sell(bar) && !w.sell(bar) && !w.cancel(bar) && w.order(bar,k),"only one sale");
            run(w,sellDown-1);
            check(w.get(bar) && w.team[0].credits==balance && w.team[0].trained==delivered,"undelivered frozen");
            resume(w,2); w.step();
            check(w.team[0].trained==delivered && w.team[0].credits==5500-charged &&
                  w.team[0].spent==charged,"refund exactly the undelivered orders");
        }
    }
    auto w=trainingGround();
    int bar=w.first(0,hrc);
    check(!w.order(bar,guard),"before capture");
    run(w,200);
    int thief=w.spawn(1,raider,cell(9,10));
    check(thief && !w.direct(thief,cell(10,10)),"take barracks");
    run(w,40);
    check(w.get(bar)->side==1 && w.team[0].credits==4850 && !w.team[0].trained &&
          !w.team[1].trained && w.get(bar)->recruit<0,"capture is not sale");
    std::cout<<"BARRACKS zero-cash=6 sale=15 capture=ok\n";
}
void barracksQueues() {
    auto train=[](World& w,int n,bool mixed=false) {
        int id=w.first(0,hrc);
        auto& a=*w.get(id);
        const int before=w.team[0].credits;
        int price=0;
        for (int i=0;i<n;++i) {
            int k=mixed?i%3:guard;
            check(!w.order(id,k),"train queue");
            price+=cost(k);
        }
        run(w,n*200+500);
        std::cout<<"BARRACKS batch pos="<<a.pos<<" rally="<<a.rally<<" trained="<<w.team[0].trained<<"/"<<n<<"\n";
        if (w.team[0].trained!=n) {
            std::cerr<<"gate "<<a.pos<<" facing="<<a.facing<<" dispatch="<<a.dispatch<<" work="<<a.work<<"\n";
            for (const auto& u:w.all) if (u.alive() && portable(u.kind) && span(a.pos,u.pos)<9)
                std::cerr<<u.pos<<" activity="<<u.action<<" next="<<u.next<<" goal="<<u.goal<<" wait="<<u.wait<<"\n";
        }
        check(w.team[0].trained==n && !a.n && a.recruit<0 && !a.dispatch &&
              before-w.team[0].credits==price && w.safe(),"all paid orders delivered");
    };
    for (int map=0;map<fields;++map) {
        auto m=Match::begin({Mode::skirmish,map,1,5000,2,1});
        auto& w=m.world;
        const int yard=w.first(0,hq),p=w.get(yard)->pos;
        for (int k:{generator,hrc}) {
            check(!w.order(yard,k),"map construction");
            run(w,duration(k));
            check(!w.place(0,k==generator?offset(p,-1,-2):offset(p,-3,0)),"map placement");
        }
        const int school=w.first(0,hrc);
        check(school && w.order(school,guard),"cannot train before commissioning");
        run(w,buildUp);
        train(w,12);
        Match copy;
        check(decode(encode(m),copy) && copy==m,"map training save");
    }
    for (int f=0;f<4;++f) {
        World w;
        check(w.spawn(0,hrc,cell(18,18),f) && w.spawn(0,generator,cell(1,1)),"oriented batch");
        w.team[0].credits=25000;
        train(w,f==0?queueMax:12,false);
    }
    for (int scenario=0;scenario<7;++scenario) {
        auto w=trainingGround(scenario==1?60:10);
        const int bar=w.first(0,hrc),target=cell(25,25);
        if (scenario==2) for (int x=8;x<=14;++x) check(w.paint(cell(x,14),50),"ore outside door");
        if (scenario>=3) check(!w.direct(bar,target),"open rally");
        if (scenario==3) {
            check(w.spawn(0,hq,cell(24,24)) && w.blockedRally(*w.get(bar),target),"rally covered later");
            check(w.direct(bar,cell(24,24)) && w.get(bar)->rally==target,"reject occupied rally");
        }
        if (scenario==4) {
            for (int dx:{-1,1}) for (int axis:{0,1})
                check(w.paint(offset(target,axis?dx:0,axis?0:dx),-1),"seal rally");
        }
        if (scenario>=5) w.team[0].credits=25000;
        if (scenario==6) check(!w.direct(bar,cell(11,13)),"near rally");
        train(w,scenario==5?queueMax:12,scenario==5);
    }
    {
        auto w=trainingGround();
        int bar=w.first(0,hrc);
        check(!w.order(bar,guard),"repeat");
        w.get(bar)->repeat=guard;
        run(w,3000);
        check(w.team[0].trained==14 && w.get(bar)->recruit==guard && w.safe(),"repeat clears exits");
    }
    {
        auto w=trainingGround();
        int first=w.first(0,hrc),second=w.spawn(0,hrc,cell(17,10));
        blockDoor(w);
        check(second && !w.order(first,guard),"blocked producer");
        run(w,240);
        check(w.producer(0,guard,first)==first && w.producer(0,guard)==second,"automatic and explicit producer");
        check(!w.order(w.producer(0,guard),guard),"automatic queue");
        run(w,260);
        check(w.get(first)->exitBlocked() && w.team[0].trained==1 && !w.get(second)->n,"free barracks trains");
    }
    std::cout<<"BARRACKS maps=3 edge=ok ore=ok rallies=ok repeat=ok automatic=ok\n";
}
void industry() {
    World w;
    w.team[0].credits=50000;
    w.spawn(0,hq,cell(0,0)); w.spawn(0,generator,cell(5,0)); w.spawn(0,generator,cell(7,0));
    int barracks=w.spawn(0,hrc,cell(1,5)),plant=w.spawn(0,vts,cell(7,5));
    w.spawn(0,processor,cell(17,6));
    check(!w.order(barracks,trooper) && !w.order(plant,hydra) && !w.order(barracks,raider),"every unit from the start");
    resume(w,20);
    while (w.cancel(barracks)) {}
    while (w.cancel(plant)) {}
    check(w.team[0].credits==50000,"refund");
    for (int k=guard;k<=dominion;++k) {
        const int f=k<=raider?barracks:plant;
        const int trained=w.team[0].trained;
        check(!w.order(f,k),"unit production");
        run(w,200);
        if (f==barracks) {
            check(w.get(f)->recruit==k && w.team[0].trained==trained,"paid recruit waits for the door");
            run(w,doorOpen);
        }
        check(w.first(0,k)!=0 && w.team[0].trained==trained+1,"unit delivery");
        w.erase(w.first(0,k));
    }
    for (int i=0;i<queueMax;++i) check(!w.order(plant,eagle),"enqueue");
    check(w.order(plant,eagle)!=nullptr,"queue full");
    w.team[0].credits=0; run(w,7); check(!w.get(plant)->work,"stall");
    w.team[0].credits=1000; run(w,50); check(w.get(plant)->paid==75 && w.cancel(plant) && w.team[0].credits==925,"tail");
    while (w.cancel(plant)) {}
    check(w.team[0].credits==1000,"head refund");
    check(!w.order(plant,eagle),"block");
    for (int x=7;x<10;++x) sentry(w,cell(x,7));
    run(w,220); check(w.get(plant)->work==200 && !w.first(0,eagle),"blocked exit");
    w.erase(w.at(cell(8,7))); w.step(); check(w.first(0,eagle)>0,"free exit");
    std::cout<<"BASIN production=10 queue=50 blocked=ok\n";
}
void mining() {
    World w;
    w.spawn(0,processor,cell(2,10));
    w.team[0].credits=2800;
    for (int x=7;x<=10;++x) w.paint(cell(x,10),50);
    auto* a=w.get(w.spawn(0,bullpup,cell(4,12)));
    check(a && !w.direct(a->id,cell(7,10)),"send miner");
    run(w,400);
    check(w.team[0].credits==3000 && a->cargo==80 && w.team[0].delivered==200,"storage stop");
    resume(w,50);
    w.spawn(0,warehouse,cell(12,3));
    run(w,600); check(w.team[0].delivered==2000 && !a->cargo,"storage resumed");
    // Nothing is left to spread from, so the field stays dead.
    w.regrowth=1; run(w,1300); check(!w.ore[cell(7,10)],"dead field regrew");
    w.ore[cell(8,10)]=10; w.regrow();
    check(w.ore[cell(7,10)]==10 && w.ore[cell(8,10)]==20 && w.ore[cell(9,10)]==10 && !w.ore[cell(10,10)],"regrowth spreads");
    for (int i=0;i<9;++i) w.regrow();
    check(w.ore[cell(8,10)]==30 && w.ore[cell(10,10)]==30,"regrowth stops at 60%");
    for (int x=7;x<=10;++x) w.ore[cell(x,10)]=0;
    w.regrowth=0;
    auto* second=w.get(w.spawn(0,bullpup,cell(1,12)));
    check(second!=nullptr,"second miner"); second->action=seek;
    for (int x=6;x<12;++x) w.paint(cell(x,15),50);
    run(w,300); resume(w,300);
    w.erase(w.first(0,processor));
    check(!second->home && !a->home,"stale home");
    const int home=w.spawn(0,processor,cell(11,7)); run(w,900);
    check(home && w.team[0].delivered>4000,"multiple miners reroute");
    std::cout<<"BASIN ore=2000 storage=ok regrowth=ok reroute=ok\n";
}
void combat() {
    for (int k=0;k<count;++k) {
        World w;
        check(w.spawn(0,k,cell(3,3)) && w.spawn(1,k,cell(22,14)),"roster");
        resume(w,3);
        if (k>=hrc && !constructible(k)) continue;
        if (!spec[k].range || k==raider) continue;
        if (k>=gatling) w.spawn(0,generator,cell(1,10));
        int enemy=w.spawn(1,wall,cell(5,3));
        w.step(); check(w.get(enemy)->hp==300,"auto wall");
        check(!w.direct(w.first(0,k),cell(5,3)),"attack wall");
        const int hit=spec[k].building/volleys(k)*volleys(k);
        check(burst(w,w.first(0,k),enemy)==hit,"weapon");
    }
    World w;
    int raid=w.spawn(0,raider,cell(1,8)),store=w.spawn(1,warehouse,cell(4,8));
    w.spawn(1,processor,cell(19,8));
    check(!w.direct(raid,cell(4,8)),"capture");
    run(w,90); check(!w.get(raid) && w.get(store)->side==0 && w.team[0].credits==7500,"transfer");
    int truck=w.spawn(0,dominion,cell(8,3));
    w.paint(cell(7,3),-1); check(!w.deploy(truck),"overlap");
    w.get(truck)->hp=80; w.paint(cell(7,3),0);
    check(w.deploy(truck) && w.first(0,hq)==truck && w.get(truck)->hp==200,"deploy");
    std::cout<<"BASIN roster="<<int(count)<<" weapons=ok deploy=ok capture=ok\n";
}
void exceptions() {
    World w;
    w.spawn(0,generator,cell(1,2));
    int tower=w.spawn(0,gatling,cell(6,6));
    int foe=w.spawn(1,raider,cell(8,6));
    check(w.direct(foe,cell(6,6))!=nullptr,"tower capture");
    check(burst(w,tower,foe)==15,"tower fires on its own");
    check(w.get(foe)->hp==35,"burst total");
    w.erase(w.first(0,generator)); run(w,30); check(w.get(foe)->hp==35,"unpowered tower");
    auto plant=w.spawn(0,processor,cell(9,6));
    auto truck=w.spawn(0,bullpup,cell(10,8));
    w.get(truck)->cargo=100; check(!w.direct(truck,cell(9,6)),"dock");
    check(!w.direct(foe,cell(9,6)),"raid processor");
    w.step(); check(!w.get(foe) && w.get(plant)->side==1 && w.get(truck)->side==1 &&
        w.team[1].credits==10000 && w.team[0].credits==0,"capture funds and dock");
    int convoy=w.spawn(0,broadsword,cell(2,12));
    check(!w.direct(convoy,cell(8,12)) && !w.direct(convoy,cell(8,17),true),"waypoints");
    for (int y=10;y<16;++y) w.paint(cell(5,y),-1);
    run(w,80); resume(w,250);
    run(w,350); check(w.get(convoy)->pos==cell(8,17),"detour");
    World loss;
    int leader=loss.spawn(0,hq,cell(3,3));
    loss.spawn(0,generator,cell(3,7));
    check(!loss.order(leader,processor),"start refinery");
    run(loss,50); int balance=loss.team[0].credits;
    check(balance<5000 && loss.cancel(leader) && loss.cancel(leader) && loss.team[0].credits==5000,"refund");
    std::cout<<"BASIN manual=ok blackout=ok capture_dock=ok health=ok waypoints=ok\n";
}
void duel() {
    World w;
    const int a=w.spawn(0,cyclops,cell(8,9)),b=w.spawn(1,cyclops,cell(11,9));
    w.get(a)->hp=w.get(b)->hp=24;
    check(w.fireAt(a,cell(11,9)) && !w.direct(b,cell(8,9)),"duel orders");
    w.get(a)->dir=2; w.get(b)->dir=6;
    run(w,2);
    check(w.get(a) && w.get(b) && w.effects.size()==2,"flight");
    resume(w,20);
    run(w,8);
    check(!w.get(a) && !w.get(b),"simultaneous impacts");
    std::cout<<"FIELD ordnance=ok simultaneous=ok airsave=ok\n";
}
void integrated() {
    const auto p=cell(51,38);
    for (int k=guard;k<hrc;++k) {
        World w;
        const int id=w.spawn(0,k,cell(45,38));
        check(!w.direct(id,p),"role order");
        w.step();
        check(w.legs==1 && w.get(id)->next>=0 && w.safe(),"role dispatched");
        check(!w.paint(w.get(id)->next,-1),"inflight reservation");
        run(w,190);
        check(w.get(id)->pos==p,"role arrival");
    }
    World w;
    for (int y=0;y<height;++y) w.paint(cell(32,y),-1);
    for (int i=0;i<24;++i) {
        const int id=w.spawn(0,i%hrc,cell(23-i%6,30+i/6));
        check(id && !w.direct(id,cell(41,32)),"formation");
    }
    run(w,18); check(!w.legs,"sealed");
    for (int j=30;j<=33;++j) check(w.paint(cell(32,j),0),"open road");
    run(w,6); check(w.safe() && w.legs,"unsealed"); resume(w,40);
    for (int i=0;i<180;++i) {
        run(w,16); check(w.safe(),"traffic collision");
        if (w.legs && !w.transit && std::none_of(w.all.begin(),w.all.end(),[](auto& a){ return a.alive() && a.action!=idle; })) break;
    }
    for (const auto& a:w.all) if (a.alive() && (col(a.pos)<=32 || a.action!=idle)) {
        std::cerr<<"STRANDED "<<a.id<<" at "<<col(a.pos)<<","<<row(a.pos)<<" wait "<<a.wait<<"\n";
        check(false,"formation arrival");
    }
    check(w.following+w.yields>0,"no fleet interaction");
    std::cout<<"FIELD roles="<<(hrc-guard)<<" gap=24 follow="<<w.following<<" yield="<<w.yields<<" legs="<<w.legs<<" resumed=ok\n";
    auto s=World::start();
    check(s.fog && s.known(0,cell(3,9)) && !s.visible(0,cell(58,51)) && s.bases==3,"vision");
    const int h=s.first(0,hq);
    auto raise=[&](int k,int where) {
        check(!s.order(h,k),"yard order");
        for (int i=0;i<2000 && !s.finished(0);++i) s.step();
        check(!s.place(0,where),"placed");
    };
    raise(generator,cell(1,6)); raise(processor,cell(4,6)); raise(hrc,cell(8,8));
    run(s,buildUp); int f=s.first(0,hrc);
    check(!s.order(f,guard) && !s.direct(f,cell(13,10)),"rally");
    run(s,500);
    check(s.first(0,guard) && s.get(s.first(0,guard))->pos==cell(13,10) && s.receipts>0,"economy chain");
    // No direct placement, extra credits or map edits in this match.
    auto make=[&](int builder,int k,int where=-1) {
        for (int i=0;s.team[0].credits<cost(k) && i<2500;++i) s.step();
        check(s.team[0].credits>=cost(k),"natural mining income");
        if (builder==hq) { raise(k,where); return; }
        check(!s.order(s.first(0,builder),k),"production requirement");
        run(s,duration(k)+2);
    };
    make(hq,vts,cell(4,13));
    make(hq,generator,cell(1,13));
    make(vts,cyclops);
    const int e=s.first(1,hq),gun=s.first(0,cyclops);
    check(gun && !s.direct(gun,cell(56,51),false,true),"long advance");
    run(s,125); resume(s,20);
    // Advancing units take on vehicles and towers. A building has to be
    // named, so wait for the HQ to come into view.
    for (int i=0;i<5000 && !s.seen(0,*s.get(e));++i) s.step();
    check(!s.result && s.get(e)->hp==spec[hq].hp && !s.direct(gun,s.get(e)->pos),"siege order");
    for (int i=0;i<5000 && !s.result;++i) s.step();
    if (!s.result) std::cerr<<"SIEGE stuck="<<s.get(gun)->pos<<" goal="<<s.get(gun)->goal<<"\n";
    check(!s.get(e) && s.result==1,"settlement");
    resume(s,10);
    std::cout<<"FIELD 64x64 hq=ok build=ok mining=ok training=ok rally=ok fog=ok spawn=0 grants=0 win=west receipts="<<s.receipts<<"\n";
}
void crossing() {
    World w;
    std::fill(w.rock.begin(),w.rock.end(),1);
    for (int i=3;i<=21;++i) w.rock[cell(i,20)]=0;
    w.rock[cell(13,19)]=0;
    int x=w.spawn(0,bullpup,cell(4,20)),y=w.spawn(0,dominion,cell(19,20));
    check(!w.direct(x,cell(21,20)) && !w.direct(y,cell(3,20)),"meeting orders");
    for (int i=0;i<125;++i) {
        run(w,16); check(w.safe(),"head-on overlap");
        if (w.get(x)->action==idle && w.get(y)->action==idle) break;
    }
    if (w.get(x)->pos!=cell(21,20) || w.get(y)->pos!=cell(3,20))
        std::cerr<<"PASSAGE "<<w.get(x)->pos<<" "<<w.get(y)->pos<<" yields="<<w.yields<<"\n";
    check(w.get(x)->pos==cell(21,20) && w.get(y)->pos==cell(3,20) && w.yields,"live passing");
    std::cout<<"FIELD single_lane=ok yields="<<w.yields<<"\n";
}
void finalDelivery() {
    World w;
    w.team[0].credits=0;
    const int plant=w.spawn(0,processor,cell(4,4));
    const int a=w.spawn(0,bullpup,cell(5,6)),b=w.spawn(0,bullpup,cell(5,8));
    for (int id:{a,b}) {
        w.get(id)->cargo=100;
        check(!w.direct(id,cell(4,4)),"send home");
    }
    run(w,dockIn+4);
    check(w.docked(plant)==a && w.get(b)->ticket>0 && w.get(a)->cargo==92,"dock queue");
    resume(w,140); run(w,300);
    check(!w.docked(plant) && !w.at(cell(5,6)) && w.team[0].delivered==2000 && w.receipts==100,"dry mine release");
    std::cout<<"FIELD dock=2 empty_field=ok credits=2000 receipts=100\n";
}
double axis(const Actor& a,bool vertical=false,double offset=0) {
    const auto p=a.place(offset);
    return (vertical?p.y:p.x)/32-.5;
}
void cruise() {
    int cases=0,steps=0;
    for (int k=guard;k<hrc;++k) for (int diagonal:{0,1}) {
        World w;
        const int id=w.spawn(0,k,cell(3,4)),goal=cell(23,4+20*diagonal);
        check(id && !w.direct(id,goal),"straight order");
        w.step();
        const auto* a=w.get(id);
        const int travelTime=(20*(diagonal?362:256)+spec[k].speed-1)/spec[k].speed;
        const int pull=k==eagle || k==hydra || k<eagle?1:2;
        double last=axis(*a);
        for (int t=0;t<travelTime+2*pull+4 && (a->next>=0 || a->pos!=goal);++t) {
            check(a->next>=0,"cruise broke reservation");
            const bool middle=t>=2*pull && t<travelTime-2*pull;
            const double before=axis(*a,false,1.);
            w.step();
            const double x=axis(*a),distance=(x-last)*(diagonal?362:256);
            check(distance>0 && std::abs(x-before)<1.e-3,"stall or jump");
            if (middle) { if (std::abs(distance-spec[k].speed)>=spec[k].speed*.12) std::cerr<<"k="<<k<<" t="<<t<<" d="<<distance<<" of "<<spec[k].speed<<"\n"; check(std::abs(distance-spec[k].speed)<spec[k].speed*.12,"cruise speed"); }
            if (diagonal) check(std::abs(axis(*a,true)-x-1)<1.e-3,"diagonal drift");
            last=x; ++steps;
        }
        if (!(a->pos==goal && a->action==idle && std::abs(w.ticks-travelTime-1-2*pull)<=3)) std::cerr<<"k="<<k<<" ticks="<<w.ticks<<" ideal="<<travelTime<<"\n";
        check(a->pos==goal && a->action==idle && std::abs(w.ticks-travelTime-1-2*pull)<=3,"arrival cadence");
        ++cases;
    }
    std::cout<<"CRUISE straight="<<cases<<" samples="<<steps<<" stalls=0 jumps=0\n";
}
void independentClocks() {
    wi::atlas::Body across{{0,32},{64,32},wi::atlas::Kind::infantry,0};
    wi::atlas::Body down{{32,0},{32,32},wi::atlas::Kind::infantry,1};
    across.motion=down.motion={32,0,0,0};
    check(safePair(across,down),"synchronized clearance");
    down.motion.duration=16;
    check(!safePair(across,down) && !safePair(down,across),"unequal clocks cross");
    across.motion.elapsed=24;
    check(safePair(across,down) && safePair(down,across),"cross after leader");
    // The centre lines cross halfway through an update, not at a sample.
    across.motion={5,0,0,0};
    down.end={32,64}; down.motion={5,0,1,1};
    check(!safePair(across,down),"sub-tick crossing");

    World w;
    const int slow=w.spawn(0,raider,cell(4,8)),fast=w.spawn(0,eagle,cell(4,14));
    const int miner=w.spawn(0,bullpup,cell(4,20));
    check(slow && fast && miner && !w.direct(slow,cell(30,8)),"first driver");
    run(w,7);
    check(!w.direct(fast,cell(10,14)) && !w.direct(fast,cell(30,14),true) &&
          !w.direct(miner,cell(30,20)),"delayed dispatch");
    w.step();
    const auto& a=*w.get(slow);
    const auto& b=*w.get(fast);
    const auto& c=*w.get(miner);
    check(a.motion.elapsed==7 && b.next>=0 && c.next>=0,"must not wait for another driver");
    resume(w,30);
    for (int i=0;i<140;++i) {
        const double x=axis(a),y=axis(b),z=axis(c);
        w.step();
        check(axis(a)>x && axis(b)>y && axis(c)>z && w.safe(),"independent lanes");
        check(b.next>=0,"waypoint continuity");
    }
    check(!b.stops && b.goal==cell(30,14) && axis(b)>axis(a),"waypoint consumed");
    const int reserved=b.next,seam=b.motion.remaining();
    const double was=axis(b);
    check(!w.direct(fast,cell(5,14)) && b.next==reserved,"retarget keeps reservation");
    // It turns where it is. It used to finish the leg first.
    int turned=0;
    while (turned<seam && axis(b)>=was) { w.step(); ++turned; check(w.safe(),"turning clearance"); }
    check(turned<=12 && b.goal==cell(5,14),"retarget under way");
    std::cout<<"CRUISE independent=3 waypoint=ok retarget=ok timed_crossing=ok\n";
}
void pace() {
    World slow;
    const int id=slow.spawn(0,raider,cell(4,20));
    check(id && !slow.direct(id,cell(24,20)),"pace order");
    while (slow.ticks<550 && slow.get(id)->action!=idle) slow.step();
    const int ideal=20*256/spec[raider].speed;
    check(slow.get(id)->pos==cell(24,20) && std::abs(slow.ticks-ideal)<=3,"solo travel credit");
    std::cout<<"FIELD pace=20 expected="<<ideal<<" ticks="<<slow.ticks<<"\n";
}
void liveLoad() {
    for (int n:{500,1000}) {
        World w;
        for (int i=0;i<n;++i) {
            int k=i%hrc,id=w.spawn(0,k,cell(1+i/60,2+i%60));
            check(id && !w.direct(id,cell(49,31)),"large roster order");
        }
        for (int i=0;i<5;++i) {
            run(w,16);
            check(w.safe() && w.legs,"large roster swept clearance");
        }
        auto raw=encode(w);
        World next;
        check(decode(raw,next) && next==w,"large roster save");
        std::cout<<"FIELD load="<<n<<" ticks="<<w.ticks<<" legs="<<w.legs<<" follows="<<w.following<<" save=ok clearance=ok\n";
    }
}
void commandChain() {
    World w;
    const int tank=w.spawn(0,broadsword,cell(2,5)),target=w.spawn(1,wall,cell(10,5));
    w.get(target)->hp=10;
    check(!w.direct(tank,cell(7,5)) && !w.direct(tank,cell(10,5),true) &&
          !w.direct(tank,cell(17,5),true,true),"mixed queue");
    run(w,50); resume(w,120);
    check(w.get(target) && w.get(tank)->stops==2,"attack preempted route");
    run(w,270);
    check(!w.get(target) && w.get(tank)->pos==cell(17,5) && w.team[0].kills==1 &&
          w.team[1].lost==1 && w.safe(),"attack then resume");
    const int hauler=w.spawn(0,bullpup,cell(20,5));
    check(w.protect(tank,cell(20,5),false,hauler) && !w.direct(hauler,cell(34,5)),"escort order");
    run(w,70); resume(w,80); run(w,300);
    check(w.get(tank)->action==escort && w.get(hauler)->range(w.get(tank)->pos)<=3 && w.safe(),"escort follows");
    w.erase(hauler); w.step();
    check(w.get(tank)->action==idle,"escort released");
    check(w.protect(tank,cell(38,6)),"post");
    run(w,170);
    const int foe=w.spawn(1,raider,cell(42,6));
    check(foe,"ambush");
    w.get(foe)->hp=1; run(w,200);
    check(!w.get(foe) && w.get(tank)->range(cell(38,6))<=1,"defend and return");
    const int origin=w.get(tank)->pos,end=cell(45,6);
    check(w.protect(tank,end,true),"patrol order");
    bool turned=false,back=false;
    for (int t=0;t<450;++t) {
        w.step();
        if (w.get(tank)->pos==end) turned=true;
        if (turned && w.get(tank)->pos==origin) { back=true; break; }
    }
    check(back && w.safe(),"patrol loop");
    World force;
    const int shooter=force.spawn(0,guard,cell(5,5)),obstacle=force.spawn(0,wall,cell(6,5));
    check(force.fireAt(shooter,cell(6,5)),"force order");
    force.get(obstacle)->hp=1; run(force,6);
    check(!force.get(obstacle) && !force.team[0].kills && force.team[0].lost==1,"force fire accounting");
    std::cout<<"PLAY mixed_orders=ok escort=ok defend=ok patrol=ok force=ok stats=ok\n";
}
void assignedMine() {
    World w;
    w.team[0].credits=0;
    w.spawn(0,processor,cell(4,4));
    const int m=w.spawn(0,bullpup,cell(5,6)),patch=cell(12,6);
    for (int x:{3,12,13,14}) w.paint(cell(x,6),50);
    check(!w.direct(m,patch),"pin field");
    for (int n=0;n<900 && w.team[0].delivered<1000;++n) w.step();
    check(w.team[0].delivered==1000 && row(w.get(m)->patch)==6 && col(w.get(m)->patch)>=12,"pinned load");
    resume(w,60);
    for (int n=0;n<300 && w.ore[cell(14,6)]==50;++n) w.step();
    check(w.ore[cell(14,6)]<50 && w.ore[cell(3,6)]==50 && w.safe(),"return to assigned patch");
    std::cout<<"PLAY assigned_mine=ok unload=ok return=ok\n";
}
// OpenD2K's right click on a unit: hold, then cancel one at a time, the
// unpaid tail first and the paid job last with a refund.
void unitHold() {
    World w;
    w.spawn(0,generator,cell(1,2));
    const int vts1=w.spawn(0,vts,cell(6,6));
    w.team[0].credits=5000;
    check(!w.order(vts1,eagle) && !w.order(vts1,hydra) && !w.order(vts1,eagle),"queue");
    run(w,10);
    const int paid=w.get(vts1)->paid,work=w.get(vts1)->work;
    check(paid>0 && w.hold(0,eagle)==1 && !w.get(vts1)->enabled,"hold");
    run(w,30);
    check(w.get(vts1)->work==work && w.get(vts1)->paid==paid,"held job waits");
    std::string bytes=encode(w); World back;
    check(decode(bytes,back) && back==w,"held save");
    check(w.resume(0,eagle) && w.get(vts1)->enabled && !w.resume(0,eagle),"resume");
    run(w,1); check(w.get(vts1)->work==work+1,"runs again");
    check(w.hold(0,eagle)==1,"hold again");
    const int before=w.team[0].credits;
    check(w.hold(0,eagle)==2 && w.get(vts1)->n==2 && w.get(vts1)->queue[1]==hydra && w.team[0].credits==before,"tail first");
    const int owed=w.get(vts1)->paid;
    check(w.hold(0,eagle)==2 && w.get(vts1)->n==1 && w.get(vts1)->queue[0]==hydra && w.get(vts1)->enabled &&
          w.team[0].credits==before+owed && !w.get(vts1)->paid,"paid job refunded");
    check(!w.hold(0,eagle) && !w.hold(0,generator),"nothing to hold");
    std::cout<<"PLAY unit_hold=ok tail_first=ok refund="<<owed<<"\n";
}
// Mirrored buildings see mirrored ground, and the outpost layouts keep
// roads and loading bays clear of the 4x4 yard.
void layoutSymmetry() {
    World w;
    w.fog=2;
    check(w.spawn(0,hq,cell(6,29)) && w.spawn(1,hq,cell(54,31)) &&
          w.spawn(0,generator,cell(12,20)) && w.spawn(1,generator,cell(50,42)),"mirrored buildings");
    w.reveal();
    int seen[2]{},mirrored=0;
    for (int p=0;p<tiles;++p) {
        for (int side:{0,1}) seen[side]+=w.visible(side,p);
        mirrored+=w.visible(0,p)!=w.visible(1,cell(width-1-col(p),height-1-row(p)));
    }
    check(seen[0]==seen[1] && !mirrored,"mirrored sight");
    for (int preset:{0,1}) {
        auto o=World::start(preset);
        for (const auto& a:o.all) if (a.ready() && a.kind==hq)
            for (int y=0;y<4;++y) for (int x=0;x<4;++x) check(o.surface(offset(a.pos,x,y))!='+',"road under the yard");
        for (const auto& a:o.all) if (a.ready() && a.kind==processor)
            for (int y=0;y<2;++y) for (int x=0;x<3;++x) {
                const auto* b=o.get(o.at(offset(a.pos,x,2+y)));
                check(!b || portable(b->kind),"processor bay blocked");
            }
    }
    std::cout<<"LAYOUT sight="<<seen[0]<<"/"<<seen[1]<<" roads=clear bays=clear\n";
}
void saves() {
    auto w=World::start(1);
    run(w,80); resume(w,80);
    auto good=w;
    w.all[0].pos=tiles; check(!decode(encode(w),good) && good.ticks==80,"invalid cell");
    w=good; w.all[1].kind=count+100;
    check(!decode(encode(w),good),"invalid definition");
    auto path=std::filesystem::path("basin-test.slot");
    auto old=path; old+=".bak";
    std::filesystem::remove(path); std::filesystem::remove(old);
    check(write(path,good),"first save");
    auto later=good; run(later,220);
    check(write(path,later) && read(old,w) && w==good && read(path,w) && w==later,"backup");
    std::filesystem::remove(path); std::filesystem::remove(old);
    std::cout<<"BASIN disk=ok corruption=ok backup=ok "<<encode(later).substr(0,encode(later).find('\n'))<<"\n";
}
// Two columns ordered through the same opening from opposite sides. Before
// claims were passed down a queue, 39 of these 90 layouts locked for good.
void columns() {
    int worst=0,peak=0;
    for (int n:{12,24,36}) for (int gap:{1,2,3,4,6}) for (int shift:{0,2,5}) {
        if (n==36 && shift) continue;
        World w;
        for (int y=0;y<height;++y) w.rock[cell(32,y)]=1;
        for (int j=0;j<gap;++j) w.rock[cell(32,30+j)]=0;
        constexpr int mix[]{eagle,broadsword,bullpup,guard,dominion,hydra};
        for (int i=0;i<n;++i) for (int s:{0,1}) {
            const int id=w.spawn(0,mix[i%6],cell(s?38+shift+i/8:26-shift-i/8,26+i%8));
            check(id && !w.direct(id,cell(s?14:50,30)),"column order");
        }
        auto left=[&] { return std::count_if(w.all.begin(),w.all.end(),[](auto& a){
            return a.alive() && (a.action!=idle || (a.id%2==1)!=(col(a.pos)>32)); }); };
        int wait=0;
        while (left() && w.ticks<4000) {
            w.step();
            for (const auto& a:w.all) wait=std::max(wait,a.wait);
            if (w.ticks%8==0) check(w.safe(),"column clearance");
            if (w.ticks==300 && n==24 && gap==2) resume(w,60);
        }
        if (left()) std::cerr<<"LOCKED n="<<n<<" gap="<<gap<<" shift="<<shift<<" left="<<left()<<"\n";
        check(!left(),"columns locked");
        if (w.ticks>1700)
            std::cout<<"COLUMNS n="<<n<<" gap="<<gap<<" shift="<<shift<<" ticks="<<w.ticks<<" max_wait="<<wait<<std::endl;
        peak=std::max(peak,wait);
        worst=std::max(worst,w.ticks);
    }
    std::cout<<"JAM layouts=35 units=72 arrived=all slowest="<<worst<<" max_wait="<<peak<<"\n";
    check(worst<=2586,"mixed convoy throughput regression");
}
// A column spreads out before a gate, then fills its formation from the far
// side. It used to file round one corner and park in its own doorway.
void parade() {
    for (auto [gap,n,limit_]:{std::tuple{1,12,640},{3,48,760},{6,24,680}}) {
        World w;
        for (int y=0;y<height;++y) if (y<30 || y>=30+gap) w.rock[cell(32,y)]=1;
        std::vector<int> ids;
        for (int i=0;i<n;++i) {
            ids.push_back(w.spawn(0,broadsword,cell(18+i%6,26+i/6)));
            check(ids.back() && !w.direct(ids.back(),cell(50,30)),"parade order");
        }
        auto left=[&]{ return std::count_if(ids.begin(),ids.end(),[&](int id){ return w.get(id)->action!=idle; }); };
        while (left() && w.ticks<limit_) { w.step(); if (w.ticks%8==0) check(w.safe(),"parade clearance"); }
        if (left()) std::cerr<<"SLOW gap="<<gap<<" n="<<n<<" left="<<left()<<"\n";
        check(!left(),"parade time");
        std::cout<<"PARADE gap="<<gap<<" n="<<n<<" ticks="<<w.ticks<<"\n";
    }
}
// A parked platoon in a pass opens up for its own side, and never for the other.
void standAside() {
    for (int side:{0,1}) {
        World w;
        for (int y=0;y<height;++y) if (y!=30) for (int x=20;x<26;++x) w.rock[cell(x,y)]=1;
        std::vector<int> parked;
        for (int x=20;x<26;++x) parked.push_back(w.spawn(side,bullpup,cell(x,30)));
        const int car=w.spawn(0,dominion,cell(15,30));
        check(!w.direct(car,cell(32,30)),"pass order");
        for (int t=0;t<900 && w.get(car)->action!=idle;++t) { w.step(); check(t%8 || w.safe(),"aside clearance"); }
        check((w.get(car)->pos==cell(32,30))==(side==0),side?"pushed an opponent":"ally in the way");
    }
    std::cout<<"JAM parked_allies=yield opponents=hold\n";
}
// Extra trucks wait their turn. They used to seal the door and earn less.
void fleetIncome() {
    int earned[3]{};
    for (int i=0;i<3;++i) {
        World w; w.team[0].credits=0;
        w.spawn(0,processor,cell(10,10));
        for (int j=0;j<12;++j) w.spawn(0,warehouse,cell(1+3*j,40));
        for (int y=16;y<28;++y) for (int x=22;x<34;++x) w.paint(cell(x,y),50);
        for (int j=0;j<4+i*4;++j) w.get(w.spawn(0,bullpup,cell(8+j%6,16+j/6*2)))->action=seek;
        for (int t=0;t<3750;++t) { w.step(); if (t%16==0) check(w.safe(),"dock clearance"); }
        earned[i]=w.team[0].delivered;
    }
    check(earned[0]>=16000 && earned[1]>=20000 && earned[2]>=earned[1]*95/100,"income falls with more trucks");
    std::cout<<"JAM trucks=4/8/12 income="<<earned[0]<<"/"<<earned[1]<<"/"<<earned[2]<<"\n";
}
void originalRules() {
    // Whole-tile distances, checked against the original table.
    check(span(cell(5,5),cell(6,6))==1 && span(cell(5,5),cell(7,6))==2 && span(cell(5,5),cell(7,7))==3 &&
          span(cell(5,5),cell(9,8))==5 && span(cell(0,0),cell(12,3))==12,"tile distance");
    for (int x=0;x<=5;++x) for (int y=0;y<=5;++y) for (int r=1;r<=5;++r)
        check((metric(x,y)<=r)==(x*x+y*y<=r*(r+1)),"Atlas range agrees");
    // Brownout: factories run at half rate.
    World w;
    const int plant=w.spawn(0,vts,cell(10,10));
    check(w.grid(0).brownout() && !w.order(plant,eagle),"order without power");
    run(w,100); check(w.get(plant)->work==50,"half rate");
    w.spawn(0,generator,cell(2,2)); run(w,100); check(w.get(plant)->work==150,"full rate");
    // Build reach is three tiles, four for towers, and towers do not chain.
    World b; b.spawn(0,hq,cell(20,20));
    check(b.near(0,cell(26,20),generator) && !b.near(0,cell(27,20),generator) && b.near(0,cell(27,20),gatling) &&
          !b.near(0,cell(28,20),gatling),"build reach");
    b.spawn(0,gatling,cell(27,20)); check(!b.near(0,cell(29,20),gatling),"tower chain");
    // Targets: rockets prefer vehicles, machine guns prefer infantry.
    for (int k:{hydra,eagle}) {
        World t;
        const int gun=t.spawn(0,k,cell(20,20));
        t.spawn(1,guard,cell(22,20)); t.spawn(1,eagle,cell(20,22));
        check(t.acquire(*t.get(gun),cell(20,20),3,false)->kind==(k==hydra?eagle:guard),"target choice");
    }
    // Idle units ignore buildings, and answer fire together.
    World r;
    const int near=r.spawn(0,broadsword,cell(20,20)),mate=r.spawn(0,broadsword,cell(17,20));
    const int store=r.spawn(1,warehouse,cell(22,20));
    run(r,60); check(r.get(store)->hp==200,"idle shot a building");
    const int sniper=r.spawn(1,cyclops,cell(20,24));
    check(!r.direct(sniper,cell(20,20)),"ambush");
    run(r,40);
    check(r.get(near)->hp<125 && r.get(near)->target==sniper && r.get(mate)->target==sniper,"return fire");
    resume(r,60); run(r,200); check(!r.get(sniper),"ambusher destroyed");
    // A Dominion drives to the chosen site first.
    World d; const int mobile=d.spawn(0,dominion,cell(5,5));
    check(!d.settleAt(mobile,cell(15,12)) && d.settleAt(mobile,cell(62,12)),"site order");
    run(d,60); resume(d,60); run(d,260);
    check(d.get(mobile)->kind==hq && d.get(mobile)->pos==cell(15,12),"settled on site");
    // Original fog: explored ground stays in view.
    World f; f.fog=2; const int scoutId=f.spawn(0,eagle,cell(5,5));
    f.step(); check(f.visible(0,cell(5,9)) && !f.visible(0,cell(5,10)) && !f.visible(0,cell(9,9)),"stencil");
    f.direct(scoutId,cell(30,5)); run(f,320);
    check(f.visible(0,cell(5,5)),"explored ground"); f.fog=1; check(!f.visible(0,cell(5,5)) && f.known(0,cell(5,5)),"modern fog");
    // Selling, like losing, counts against the owner.
    World m; const int home=m.spawn(0,generator,cell(5,5));
    check(m.sell(home) && !m.team[0].lost && m.team[0].credits==5000,"sale pending");
    run(m,sellDown);
    check(!m.get(home) && m.team[0].lost==1 && m.team[0].credits==5375,"sale");
    std::cout<<"RULES range=ok power=ok reach=ok targets=ok response=ok heal=ok settle=ok fog=ok sale=ok\n";
}
}
int main() {
    const std::pair<const char*,void(*)()> cases[]{
#define CASE(x) {#x,x}
        CASE(stability),CASE(solarClock),CASE(waterways),CASE(structureClock),CASE(building),CASE(barracksDoor),CASE(rotatedFactories),CASE(gateClearance),CASE(paidRecruits),CASE(barracksQueues),CASE(industry),CASE(mining),CASE(combat),CASE(exceptions),CASE(saves),
        CASE(commandChain),CASE(assignedMine),CASE(cruise),CASE(unitHold),CASE(layoutSymmetry),
        CASE(independentClocks),CASE(duel),CASE(integrated),CASE(crossing),CASE(finalDelivery),CASE(pace),
        CASE(liveLoad),CASE(originalRules),CASE(standAside),CASE(fleetIncome),CASE(columns),CASE(parade)
#undef CASE
    };
    int failed=0;
    for (const auto& test:cases) {
        try { test.second(); }
        catch (const std::exception& e) {
            std::cerr<<"BASIN failure "<<test.first<<": "<<e.what()<<"\n"; ++failed;
        }
    }
    return failed!=0;
}
