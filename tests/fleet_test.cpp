#include "wi/fleet.hpp"
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <set>

using namespace wi::atlas;
namespace {
void check(bool ok,const char* why) {
    if (!ok) throw std::runtime_error(why);
}

void inspect(const Fleet& f) {
    auto& cars=f.units();
    std::set<std::pair<int,int>> slots;
    const int stride=f.terrain().width()/14+1;
    std::vector<std::vector<int>> bins(stride*(f.terrain().height()/14+1));
    for (int i=0;i<int(cars.size());++i) {
        auto& a=cars[i];
        check(f.terrain().clear(a.start,a.end,a.radius()),"wall");
        check(slots.emplace(a.end.x,a.end.y).second,"duplicate");
        const int bx=a.start.x/(14*32),by=a.start.y/(14*32);
        for (int yy=std::max(by-1,0);yy<=std::min(f.terrain().height()/14,by+1);++yy)
          for (int xx=std::max(bx-1,0);xx<=std::min(stride-1,bx+1);++xx)
          for (int j:bins[yy*stride+xx]) {
            auto& b=cars[j];
            // Independent closest approach over the whole swept segment.
            if (std::abs(a.start.x-b.start.x)>430 || std::abs(a.start.y-b.start.y)>430) continue;
            double x=a.start.x-b.start.x,y=a.start.y-b.start.y;
            double u=a.end.x-b.end.x-x,v=a.end.y-b.end.y-y;
            double den=u*u+v*v;
            double t=den?std::clamp(-(x*u+y*v)/den,0.,1.):0.;
            check(std::hypot(x+t*u,y+t*v)>=a.radius()+b.radius()+.999,"separation");
        }
        bins[by*stride+bx].push_back(i);
    }
}

std::uint64_t finish(Fleet& f,int budget,bool audit=true) {
    auto& m=f.metrics();
    std::uint64_t history=0;
    int prior=-1;
    for (int i=0;i<budget && !f.done();++i) {
        f.tick();
        if (prior!=m.cycles) {
            prior=m.cycles;
            if (audit) inspect(f);
            history=history*1099511628211ull+f.hash();
        }
        if (f.holding()) break;
    }
    if (!f.done()) {
        std::cerr<<"FLEET incomplete n="<<f.units().size()<<" tick="<<m.ticks<<" arrived="<<m.arrived
                 <<" held="<<m.unreachable<<" cycles="<<m.cycles<<" yields="<<m.yields<<std::endl;
        throw std::runtime_error("arrival");
    }
    return history^f.hash();
}

void checkStrips() {
    const auto t=landscape(48,32,1441);
    unsigned seed=71293;
    auto rnd=[&](int n){ seed=1664525u*seed+1013904223u; return int((seed>>8)%unsigned(n)); };
    for (int trial=0;trial<40000;++trial) {
        int r=1+rnd(15);
        Point a{r+rnd(48*32-2*r+1),r+rnd(32*32-2*r+1)};
        Point b{r+rnd(48*32-2*r+1),r+rnd(32*32-2*r+1)};
        if (trial%4==0) a.x=b.x;
        if (trial%5==0) a.y=b.y;
        const int dx=b.x-a.x,dy=b.y-a.y;
        const int bound=(16+r)*(std::abs(dx)+std::abs(dy));
        bool clear=true;
        for (int j=0;j<32 && clear;++j) for (int i=0;i<48 && clear;++i) {
            if (t.open(i,j)) continue;
            auto c=centre(i,j);
            if (std::max(a.x,b.x)<=c.x-16-r || std::min(a.x,b.x)>=c.x+16+r ||
                std::max(a.y,b.y)<=c.y-16-r || std::min(a.y,b.y)>=c.y+16+r) continue;
            if (!bound || std::abs((c.x-a.x)*dy-(c.y-a.y)*dx)<bound) clear=false;
        }
        check(t.clear(a,b,r)==clear && t.clear(b,a,r)==clear,"strip versus projection");
    }
    std::cout<<"FLEET 40000 swept segments checked in both directions"<<std::endl;
}

void special() {
    Terrain diag({".#","#."});
    check(!diag.clear({16,16},{48,48}),"corner cut");
    check(!Navigator(diag).plan({16,16},{48,48}).found(),"island");
    bool invalid=false;
    try { Terrain bad({"..","."}); } catch (const std::invalid_argument&) { invalid=true; }
    check(invalid,"ragged input");
    Terrain dense=landscape(216,160,4);
    for (int y=2;y<158;y+=3) for (int x=2;x<51;x+=3) dense.edit(x,y,true);
    auto route=Navigator(dense).plan(centre(1,1),centre(211,150));
    check(route.found(),"dense fallback");
    for (std::size_t i=1;i<route.path.size();++i)
        check(dense.clear(route.path[i-1],route.path[i]),"dense shortcut");

    Fleet solo(landscape(60,40,19));
    check(solo.add(2,19,Kind::heavy) && solo.order(58,22),"solo");
    solo.tick();
    check(solo.route().size()>2 && !solo.toggle(2,19),"protected");
    check(!solo.order(80,22) && !solo.order(-1,-1),"invalid");
    finish(solo,12000);
    check(solo.units()[0].start==centre(58,22),"single goal");

    Fleet pass(Terrain({"###############","#######.#######","#.............#","###############"}));
    pass.add(1,2,Kind::heavy); pass.add(13,2,Kind::heavy,1);
    pass.order(13,2); pass.order(1,2,1);
    finish(pass,2000);
    check(pass.metrics().yields>0 && pass.units()[1].start==centre(1,2),"passing bay");

    std::vector<std::string> rows(17,std::string(35,'.'));
    for (auto& r:rows) r[17]='#';
    rows[3][17]=rows[11][17]='.';
    Fleet gates{Terrain(rows)};
    for (int i=0;i<24;++i) check(gates.add(i/12+1,i%12+1,Kind(i%4)),"add");
    gates.order(31,9);
    gates.tick();
    check(gates.toggle(17,3) && gates.toggle(17,11),"block road");
    for (int i=0;i<60;++i) gates.tick();
    check(gates.holding() && gates.metrics().unreachable==24,"held goal");
    check(gates.toggle(17,3),"remove barrier");
    gates.tick();
    check(gates.metrics().moving>0,"no recovery");
    finish(gates,8000);
    check(gates.metrics().angled>0 && gates.metrics().follows>0,"mixed metrics");
    Fleet step(Terrain({"......",".#....","......"}));
    step.add(1,0,Kind::heavy); step.add(2,0,Kind::light);
    const auto first=step.hash();
    check(!step.translate(0,1) && step.hash()==first,"partial translation");
    check(step.translate(1,0),"translate right");
    check(!step.translate(-1,0) && !step.toggle(3,0),"active segment");
    for (int tick=0;tick<24;++tick) step.tick();
    check(step.units()[0].start==centre(2,0) && step.units()[1].start==centre(3,0),"offsets");
    check(step.order(5,2),"new order");
    step.tick();
    step.stop(0);
    for (int tick=0;tick<25;++tick) step.tick();
    check(!step.travelling() && !step.metrics().ordered,"old order revived");

    Fleet lost(Terrain({".#.","..."}));
    lost.add(0,0,Kind::light); lost.order(2,0);
    check(lost.toggle(2,0),"goal edit");
    lost.tick(); check(lost.holding(),"blocked goal must hold");
    check(lost.toggle(2,0),"goal clear");
    finish(lost,1200);
    check(lost.units()[0].start==centre(2,0),"restored goal");

    std::cout<<"FLEET gates=24 opposing=2 yields="<<pass.metrics().yields
             <<" angled="<<gates.metrics().angled<<" follows="<<gates.metrics().follows<<std::endl;
}

std::pair<Tally,std::uint64_t> trial(int n,unsigned seed,bool audit) {
    Fleet f=exercise(n,seed);
    for (int i=0;i<50;++i) {
        f.tick();
        if (i%24==0 && audit) inspect(f);
    }
    const int goal=f.terrain().width()-4;
    check(f.order(goal,6) && f.order(goal,f.terrain().height()-8),"retarget");
    check(!f.order(goal,2000),"outside");
    auto key=finish(f,24*(n*4+300),audit);
    check(f.metrics().arrived==n && f.metrics().angled>0 && f.metrics().changes==3,"trial result");
    auto before=f.hash(); f.tick(); check(before==f.hash(),"arrival changed");
    return {f.metrics(),key};
}
}

int main() try {
    checkStrips();
    special();
    for (int n:{100,500,1000}) {
        Fleet trialScene=exercise(n);
        auto key=finish(trialScene,24*(n*4+300),true);
        std::cout<<"FLEET default="<<n<<" parked="<<trialScene.metrics().arrived
                 <<" cycles="<<trialScene.metrics().cycles<<" longest="<<trialScene.metrics().longest
                 <<" digest="<<key<<std::endl;
    }
    std::ofstream csv("t03-fleet.csv");
    csv<<"seed,count,cycles,follows,yields,angled,longest_ticks,digest\n";
    for (int i=1;i<=102;++i) {
        int n=i==102?1000:i==101?500:100;
        auto [m,d]=trial(n,i,true);
        const auto replay=trial(n,i,false);
        check(replay.second==d && replay.first.cycles==m.cycles,"replay");
        csv<<i<<','<<n<<','<<m.cycles<<','<<m.follows<<','<<m.yields<<','<<m.angled<<','<<m.longest<<','<<d<<'\n';
        if (i%20==0 || i>100)
            std::cout<<"FLEET seed="<<i<<" arrived="<<m.arrived<<" cycles="<<m.cycles
                     <<" yields="<<m.yields<<" follows="<<m.follows<<" longest="<<m.longest
                     <<" digest="<<d<<std::endl;
    }
    csv.close();
    check(bool(csv),"write csv");
    std::cout<<"FLEET 102 maps twice verified"<<std::endl;
} catch (const std::exception& e) { std::cerr<<"FLEET failure "<<e.what()<<std::endl; return 1; }
