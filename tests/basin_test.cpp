#include "wi/basin.hpp"
#include <iostream>
#include <stdexcept>
#include <filesystem>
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
void building() {
    auto w=World::start();
    const int id=w.first(0,hq);
    check(w.requirement(0,processor) && w.requirement(0,wall) && w.requirement(0,command),"locks");
    check(w.order(id,generator,cell(26,12)) && w.order(id,generator,cell(4,9)),"placement");
    check(!w.order(id,generator,cell(1,6)),"generator");
    run(w,60); resume(w,100);
    check(w.cancel(id) && w.team[0].credits==5000 && !w.at(cell(1,6)),"refund site");
    check(!w.order(id,generator,cell(1,6)),"generator again");
    run(w,125); check(w.grid(0).power==40,"power");
    check(!w.order(id,processor,cell(4,6)),"processor");
    run(w,187);
    check(w.grid(0).storage==3000 && w.first(0,bullpup),"processor gift");
    check(!w.order(id,warehouse,cell(1,12)),"storage");
    run(w,187); check(w.grid(0).storage==8000,"capacity");
    check(!w.requirement(0,vts) && w.requirement(0,rocket),"tower dependency");
    check(!w.order(id,radar,cell(8,9)),"radar");
    run(w,187); check(!w.requirement(0,rocket),"rocket unlock");
    const int tower=w.spawn(0,rocket,cell(8,12));
    check(!w.powered(*w.get(tower)),"brownout");
    w.spawn(0,generator,cell(1,16));
    check(w.powered(*w.get(tower)),"recovered");
    check(w.sell(w.first(0,radar)) && !w.powered(*w.get(tower)),"radar lost");
    auto* base=w.get(id); base->hp-=10; base->repair=1;
    const int credit=w.team[0].credits;
    run(w,10); check(base->hp==500 && w.team[0].credits>=credit-10,"repair");
    std::cout<<"BASIN build=ok capacity=8000 repair=ok radar=ok\n";
}
void industry() {
    World w;
    w.team[0].credits=50000;
    w.spawn(0,hq,cell(0,0)); w.spawn(0,generator,cell(5,0)); w.spawn(0,generator,cell(7,0));
    int barracks=w.spawn(0,hrc,cell(1,5)),plant=w.spawn(0,vts,cell(7,5)),rd=w.spawn(0,lab,cell(12,5));
    w.spawn(0,processor,cell(17,6));
    check(w.order(barracks,trooper) && w.order(plant,hydra) && w.order(barracks,scout),"tech bypass");
    check(!w.order(barracks,guard) && !w.order(rd,count) && w.order(rd,count+1),"tech jobs");
    run(w,100); resume(w,200);
    check(!w.get(barracks)->work && w.get(rd)->paid==300 && w.cancel(rd),"research pause");
    check(w.team[0].credits==50000 && !w.order(rd,count),"tech refund");
    run(w,250); check(w.team[0].tech==1 && !w.order(rd,count+1),"hrc tech");
    run(w,334); check(w.team[0].tech==3 && w.team[0].credits==48100,"vts cost");
    for (int k=guard;k<=dominion;++k) {
        if (k==scout || k==marksman) continue;
        const int f=k<=raider?barracks:plant;
        check(!w.order(f,k),"unit production");
        run(w,200);
        check(w.first(0,k)!=0,"unit delivery");
        w.erase(w.first(0,k));
    }
    for (int i=0;i<queueMax;++i) check(!w.order(plant,eagle),"enqueue");
    check(w.order(plant,eagle)!=nullptr,"queue full");
    w.team[0].credits=0; run(w,7); check(!w.get(plant)->work,"stall");
    w.team[0].credits=1000; run(w,50); check(w.get(plant)->paid==75 && w.cancel(plant) && w.team[0].credits==925,"tail");
    while (w.cancel(plant)) {}
    check(w.team[0].credits==1000,"head refund");
    check(!w.order(plant,eagle),"block");
    for (int x=7;x<10;++x) w.spawn(0,guard,cell(x,7));
    run(w,220); check(w.get(plant)->work==200 && !w.first(0,eagle),"blocked exit");
    w.erase(w.at(cell(8,7))); w.step(); check(w.first(0,eagle)>0,"free exit");
    std::cout<<"BASIN production=10 research=1750 queue=50 blocked=ok\n";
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
    w.regrowth=1; run(w,250); check(w.ore[cell(7,10)]==10,"regrowth");
    auto* second=w.get(w.spawn(0,bullpup,cell(1,12)));
    check(second!=nullptr,"second miner"); second->action=seek;
    for (int x=6;x<12;++x) w.paint(cell(x,15),50);
    run(w,300); resume(w,300);
    w.erase(w.first(0,processor));
    check(!second->home && !a->home,"stale home");
    const int home=w.spawn(0,processor,cell(11,7)); run(w,600);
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
        if (k>=gatling) {
            w.spawn(0,generator,cell(1,10)); w.spawn(0,radar,cell(5,10));
        }
        int enemy=w.spawn(1,wall,cell(5,3));
        w.step(); check(w.get(enemy)->hp==300,"auto wall");
        check(!w.direct(w.first(0,k),cell(5,3)),"attack wall");
        w.step(); check(w.get(enemy)->hp==300-spec[k].building,"weapon");
    }
    World w;
    int raid=w.spawn(0,raider,cell(1,8)),store=w.spawn(1,warehouse,cell(4,8));
    w.spawn(1,processor,cell(19,8));
    check(!w.direct(raid,cell(4,8)),"capture");
    run(w,90); check(!w.get(raid) && w.get(store)->side==0 && w.team[0].credits==7500,"transfer");
    int truck=w.spawn(0,dominion,cell(8,3));
    w.paint(cell(7,3),-1); check(!w.deploy(truck),"overlap");
    w.paint(cell(7,3),0); check(w.deploy(truck) && w.first(0,hq)==truck,"deploy");
    int gun=w.spawn(0,eagle,cell(11,4));
    check(!w.spawn(0,replicator,cell(17,7)),"portal overlap");
    int portal=w.spawn(0,replicator,cell(10,7));
    check(!w.direct(gun,cell(12,7)) && portal,"replicate");
    run(w,150); check(w.at(cell(11,11))==gun && w.at(cell(13,11)) && w.team[0].credits==7400,"copy");
    resume(w,10);
    std::cout<<"BASIN roster=25 weapons=ok deploy=ok copy=ok capture=ok\n";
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
}
int main() {
    try { building(); industry(); mining(); combat(); saves(); }
    catch (const std::exception& e) { std::cerr<<"BASIN failure "<<e.what()<<"\n"; return 1; }
}
