#include "wi/match.hpp"
#include <algorithm>
#include <iostream>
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
// Both sides played by the computer. Nobody may be left standing in a queue.
int duel(int map,int a,int b,int seed,int& longest) {
    auto m=Match::begin({Mode::skirmish,map,b,5000,2,seed});
    auto w=west(a,unsigned(seed));
    while (!m.world.result && m.world.ticks<75000) {
        m.step();
        if (m.world.result) break;
        w.think(m.world);
        if (m.world.ticks%50) continue;
        for (const auto& x:m.world.all) if (x.alive() && portable(x.kind)) longest=std::max(longest,x.wait);
        if (m.world.ticks%1000==0) {
            check(m.world.safe(),"overlap in a battle");
            Match copy;
            check(decode(encode(m),copy) && copy==m,"battle save");
        }
    }
    return m.world.result;
}
void ladder() {
    int longest=0,battles=0,higher=0;
    for (int seed=1;seed<3;++seed) for (int map=0;map<2;++map)
        for (int a=0;a<levels;++a) for (int b=0;b<levels;++b) if (a!=b) {
            const int won=duel(map,a,b,seed,longest);
            check(won==1 || won==2,"every battle ends");
            higher+=int(won==(a>b?1:2)); ++battles;
        }
    std::cout<<"LADDER battles="<<battles<<" higher="<<higher<<" longest wait="<<longest*2/25<<"s\n";
    check(higher*4>=battles*3,"a higher level is stronger");
    check(longest<1500,"somebody waited too long");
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
        check(b.world.spawn(0,cyclops,cell(2,2)) && !b.world.seen(1,*b.world.get(b.world.at(cell(2,2)))),"hidden gun");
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
void unattended() {
    // The last map is empty, so there is nobody to lose.
    for (int map=0;map<fields-1;++map) for (int level=0;level<levels;++level) {
        auto m=Match::begin({Mode::skirmish,map,level,5000,1+map%2,3});
        Match half;
        while (!m.world.result && m.world.ticks<20000) { m.step(); if (m.world.ticks==2000) check(decode(encode(m),half),"half way"); }
        check(m.world.result==2,"an idle player loses");
        while (half.world.ticks<m.world.ticks) half.step();
        check(half==m,"a loaded battle goes the same way");
        std::cout<<"IDLE "<<m.title()<<" "<<levelNames[level]<<" "<<m.world.ticks*2/25<<"s\n";
    }
}
void stories() {
    for (int n=0;n<missions;++n) for (int level=0;level<levels;++level) {
        auto lost=Match::begin({Mode::story,n,level,3000,2,1});
        while (!lost.world.result && lost.world.ticks<20000) lost.step();
        check(lost.world.result==2,"a mission can be lost");
        // The computer plays it as if it were a skirmish, so it may take a few tries.
        Match m;
        for (unsigned plan=1;plan<6 && m.world.result!=1;++plan) {
        m=Match::begin({Mode::story,n,level,3000,2,1});
        auto w=west(2,plan);
        if (n==3) for (const auto& a:m.world.all) if (a.alive() && a.side==0 && (a.kind==eagle || a.kind==guard))
            m.world.direct(a.id,mission(n).beacon,false,true);
        while (!m.world.result && m.world.ticks<40000) {
            m.step();
            if (m.world.result) break;
            if (n!=3 || m.linked) w.think(m.world);
            if (n==1 && m.world.ticks>1500*(m.signals+1)) m.signal();
            if (m.world.ticks%1000==0) { Match copy; check(decode(encode(m),copy) && copy==m,"mission save"); }
        }
        }
        if (m.world.result!=1) std::cout<<"LOST "<<m.title()<<" "<<levelNames[level]<<" at "<<m.world.ticks*2/25<<"s\n";
        check(m.world.result==1,"a mission can be won");
        std::cout<<"MISSION "<<m.title()<<" "<<levelNames[level]<<" lost="<<lost.world.ticks*2/25<<"s won="<<m.world.ticks*2/25<<"s\n";
    }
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
    auto m=Match::begin({Mode::skirmish,3,1,5000,2,9});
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
    auto story=Match::begin({Mode::story,0,1,3000,2,1});
    story.world.fog=0;
    check(!story.tools() && !decode(encode(story),copy),"missions keep their fog");
    std::cout<<"WORKSHOP empty map=played fog=saved\n";
}
}
int main(int argc,char**) {
// Any argument leaves out the long games.
    try { files(); traffic(); honest(); workshop(); unattended(); stories(); if (argc==1) ladder(); }
    catch (const std::exception& e) { std::cerr<<"MATCH "<<e.what()<<"\n"; return 1; }
}
