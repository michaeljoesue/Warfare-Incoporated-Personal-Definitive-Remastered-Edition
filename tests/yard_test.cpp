#include "wi/yard.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <set>

namespace {
using namespace wi;
using namespace wi::depot;
using P=Product;
void expect(bool v,const char* message) {
    if (!v) throw std::runtime_error(message);
}
void accept(Yard& y,Action a) {
    const auto before=y;
    expect(y.preview(a)==Result::ok && y==before,"bad preview");
    expect(y.send(a)==Result::ok,"command");
}
Action build(P k,int x,int y=11) { return {Act::place,k,{x,y}}; }
Action order(P k,int n=1) { return {Act::train,k,{},n}; }
Action drop(int id) { return {Act::cancelUnit,P::scout,{},id}; }
void audit(const Yard& y) {
    const auto& d=y.depot();
    int income=0,paid=0,refund=0,reserved=0,risk=0,id=0;
    Step tick=0;
    for (const auto& l:y.log()) {
        expect(l.seq==++id && l.tick>=tick && l.tick<=d.clock() && l.amount>0,"posting order");
        tick=l.tick;
        switch (l.type) {
            case Line::income:
                expect(d.ledger().at(l.source-1).amount==l.amount,"receipt reference");
                income+=l.amount; break;
            case Line::charge: paid+=l.amount; reserved-=l.amount; risk+=l.amount; break;
            case Line::refund: refund+=l.amount; risk-=l.amount; break;
            case Line::reserve: reserved+=l.amount; break;
            case Line::release: reserved-=l.amount; break;
            case Line::finish: risk-=l.amount; break;
        }
        expect(l.balance==100+income-paid+refund && l.reserved==reserved && risk==l.refundable &&
               risk>=0 && reserved>=0 && l.balance>=reserved,"ledger mismatch");
    }
    const auto& bank=y.funds();
    expect(bank.balance==100+income-paid+refund && bank.reserved==reserved &&
           bank.refundable==risk && bank.room()>=0 && bank.available()>=0,"account mismatch");
    expect(bank.capacity==111+64*y.count(P::silo),"capacity");
    int active=0,held=0;
    auto check=[&](const Task& t) { active+=t.paid; held+=spec(t.kind).cost-t.paid; };
    for (const auto& b:y.buildings()) if (!b.ready()) check(b);
    for (const auto& t:y.queue()) check(t);
    expect(active==risk && held==reserved && y.queue().size()<=50,"unmatched liabilities");
    for (int i=0;i<2;++i) {
        const auto& a=d.truck(i);
        expect(a.at.y<11 && !(a.at.x>=20 && a.at.y>=6),"truck in factory");
        income+=a.ore+a.cargo;
    }
    expect(income==192,"ore conservation");
    std::set<int> ids,occupied;
    for (const auto& u:y.vehicles()) {
        auto c=u.at();
        expect(ids.insert(u.id).second && occupied.insert(c.x+c.y*30).second,"spawn overlap");
        expect(u.path.front()==y.door() && u.path.back().x>=21,"exit or rally");
    }
}
void advance(Yard& y,int ticks) {
    for (int i=0;i<ticks;++i) { y.tick(); audit(y); }
}
Yard base() {
    Yard y;
    accept(y,build(P::generator,2));
    accept(y,build(P::silo,6));
    accept(y,build(P::factory,15));
    expect(y.funds().balance==100 && y.funds().reserved==60,"reserve before charge");
    advance(y,240);
    expect(y.powered() && y.funds().balance==40 && y.funds().capacity==175,"construction");
    return y;
}
void construction() {
    Yard y;
    const auto clean=y;
    expect(y.send(build(P::factory,3))==Result::badSite && y.send(order(P::scout))==Result::missing &&
           y.send(build(P::silo,12,15))==Result::badSite && y==clean,"invalid request");
    accept(y,build(P::silo,2));
    expect(y.send(build(P::generator,3,12))==Result::occupied,"overlap");
    advance(y,60);
    expect(y.funds().balance==94 && y.funds().reserved==6,"half built");
    accept(y,{Act::grid});
    const auto paused=y.buildings();
    advance(y,180);
    expect(y.buildings()==paused && !y.depot().plant(0).online,"outage");
    Action cancel{Act::cancelSite,P::silo,{},1};
    accept(y,cancel);
    expect(y.send(cancel)==Result::stale && y.funds().balance==100 && !y.funds().reserved,"site refund");
    accept(y,{Act::grid});
    accept(y,build(P::silo,2));
    accept(y,build(P::factory,15));
    expect(y.send(build(P::factory,15,13))==Result::duplicate,"second factory");
    advance(y,240);
    expect(!y.powered() && y.gridOn(),"overload");
    accept(y,order(P::scout));
    accept(y,build(P::generator,6));
    advance(y,149);
    expect(!y.queue().front().progress,"production under brownout");
    advance(y,1);
    expect(y.powered() && y.queue().front().progress==1,"grid recovery");
}

void clicks() {
    auto many=base(),one=many;
    auto start=many.commands().size();
    for (int i=0;i<5;++i) accept(many,order(P::scout));
    accept(one,order(P::scout,5));
    expect(many.commands().size()-start==5 && one.commands().size()-start==1,"input count");
    expect(many.queue()==one.queue() && many.log()==one.log(),"batch accounting");
    for (int t=0;t<900;++t) {
        if (t==171 || t==326) {
            Yard loaded;
            expect(loaded.restore(one.save()) && loaded==one,"load production in motion");
            one=loaded;
        }
        many.tick();
        one.tick();
        expect(many.log()==one.log() && many.queue()==one.queue() && many.vehicles()==one.vehicles() &&
               many.funds()==one.funds() && many.depot()==one.depot(),"batch replay");
    }
    expect(many.complete() && one.complete(),"batch not parked");
    std::cout<<"YARD equivalent orders "<<many.commands().size()-start<<" vs "
             <<one.commands().size()-start<<" parked="<<one.produced()<<"\n";
}

void assembly() {
    auto y=base();
    accept(y,{Act::gate});
    accept(y,order(P::tank,5));
    const auto snapshot=y;
    expect(y.send(order(P::scout,5))==Result::broke && y==snapshot,"partial bulk accepted");
    advance(y,72);
    accept(y,{Act::grid});
    advance(y,60);
    expect(y.queue().front().progress==72,"blackout progress");
    accept(y,{Act::grid});
    advance(y,240);
    expect(y.queue().front().ready() && !y.produced(),"blocked door");
    const auto paid=y.queue().front().paid;
    advance(y,60);
    expect(y.queue().front().paid==paid && !y.produced(),"blocked double bill");
    accept(y,{Act::rally,P::scout,{24,8}});
    Yard replay;
    auto bytes=y.save();
    expect(replay.restore(bytes) && replay==y && replay.save()==bytes,"restore blocked");
    bytes[5]^=1;
    expect(!replay.restore(bytes) && replay==y && !replay.restore("WI-YARD-0") && replay==y,"bad save");
    for (auto p:{&y,&replay}) accept(*p,{Act::gate});
    for (int t=0;t<950;++t) {
        if (t==2) {
            for (auto p:{&y,&replay}) accept(*p,{Act::rally,P::scout,{29,15}});
        }
        y.tick(); replay.tick();
        expect(y==replay,"replay divergence");
        audit(y);
    }
    expect(y.complete() && y.vehicles().size()==5 && y.queue().empty(),"batch incomplete");
    expect(y.vehicles()[0].at()==Cell{24,8} && y.vehicles()[1].at()==Cell{29,15},"changed destination");
    for (int i=1;i<5;++i) expect(y.vehicles()[i].target==Cell{29,15},"rally lost");
    expect(y.send({Act::rally,P::scout,{19,14}})==Result::badRally,"rally in lane");
    std::cout<<"YARD batch=5 orders=1 single=5 parked=5 receipts="<<y.depot().ledger().size()
             <<" checkpoint_bytes="<<y.save().size()<<" replay_ticks=950\n";
}

void refunds() {
    Yard y;
    accept(y,build(P::factory,15));
    advance(y,240);
    accept(y,{Act::gate});
    accept(y,order(P::tank));
    advance(y,3600);
    expect(y.queue().front().ready() && y.funds().room()==0 && y.funds().balance==103,"refund reserve");
    const auto id=y.queue().front().id;
    accept(y,drop(id));
    expect(y.funds().balance==111 && y.funds().room()==0 && !y.produced(),"full refund");
    auto copy=y;
    expect(y.send(drop(id))==Result::stale && y==copy,"repeat refund");
    Yard loaded;
    expect(loaded.restore(y.save()) && loaded==y && loaded.send(drop(id))==Result::stale,"stale after restore");
    accept(y,order(P::scout,5));
    advance(y,48);
    accept(y,drop(y.queue().back().id));
    accept(y,drop(y.queue().front().id));
    expect(y.funds().balance==111 && y.funds().reserved==12,"unstarted and partial refund");
    audit(y);
}

void repeatAndLimits() {
    auto y=base();
    accept(y,order(P::tank,5));
    accept(y,{Act::repeat,P::tank});
    accept(y,{Act::truck,P::silo,{1,0},0});
    accept(y,{Act::truck,P::silo,{1,0},1});
    advance(y,900);
    expect(y.repeating() && y.produced()==5 && y.funds().available()==0 && y.queue().empty(),"repeat starvation");
    for (int i=0;i<2;++i) accept(y,{Act::truck,P::silo,{0,0},i});
    advance(y,750);
    expect(y.produced()>5,"repeat restart");
    accept(y,{Act::repeat,P::tank});
    advance(y,400);
    expect(!y.repeating() && y.queue().empty(),"repeat stop");
    auto z=base();
    // Complete one more silo. 100 + 192 - 72 = 220, enough for 50 scouts.
    accept(z,build(P::silo,9));
    advance(z,10000);
    expect(z.depot().done() && z.funds().balance==220,"joint economy");
    for (int i=0;i<10;++i) accept(z,order(P::scout,5));
    expect(z.send(order(P::scout))==Result::full && z.queue().size()==50,"queue cap");
    for (int t=0;t<9000 && (!z.queue().empty() || z.busy());++t) z.tick();
    audit(z);
    expect(z.produced()==50 && z.complete() && z.funds().balance==20,"large batch");
    std::cout<<"YARD collected=192 charged=272 balance=20 parked=50\n";
}
}
int main() {
    try {
        construction();
        clicks();
        assembly();
        refunds();
        repeatAndLimits();
        std::cout<<"YARD fixtures passed\n";
    } catch (const std::exception& e) {
        std::cerr<<"YARD failure: "<<e.what()<<"\n";
        return 1;
    }
}
