#include "wi/basin.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include "wi/yard.hpp"

namespace wi::basin {
namespace {
constexpr int sq(int v) { return v*v; }
int dist(int a,int b) { return atlas::square(col(a)-col(b))+atlas::square(row(a)-row(b)); }
bool capturable(const Actor& a) {
    return a.ready() && !portable(a.kind) && a.kind!=wall && a.kind!=replicator && a.kind!=gatling && a.kind!=rocket;
}
int reserved(int k) { return spec[k].h+int(factory(k)||k==processor); }
int source(int k) {
    if (k>=count) return lab;
    if (k<=raider) return hrc;
    if (k>=eagle && k<=dominion) return vts;
    return constructible(k)?hq:-1;
}
void stop(Actor& a) {
    a.clearOrders();
}
void finish(Actor& a) {
    for (int i=1;i<a.n;++i) a.queue[i-1]=a.queue[i];
    if (a.n) a.queue[--a.n]=0;
    a.site=a.paid=a.work=0;
}
}
void Actor::clearOrders() {
    action=idle; target=0; goal=post=patch=-1; timer=wait=stops=service=ticket=0;
    route={}; orders={}; refs={};
}
void Actor::onward() {
    if (!stops) {
        if (action==patrol && valid(post)) { std::swap(post,goal); wait=0; }
        else clearOrders();
        return;
    }
    action=orders[0]; target=refs[0]; goal=route[0]; wait=0;
    if (action==attack || action==duplicate) goal=-1;
    if (action==seek) { patch=goal; if (cargo>90) { action=haul; goal=-1; } }
    for (auto* list:{&route,&orders,&refs}) {
        for (int j=1;j<stops;++j) (*list)[j-1]=(*list)[j];
        (*list)[stops-1]=0;
    }
    --stops;
}
bool Actor::covers(int p) const {
    const int x=col(p)-col(pos),y=row(p)-row(pos);
    return x>=0 && y>=0 && x<def().w && y<def().h;
}
int Actor::distance(int p) const {
    const int x=col(location()),y=row(location());
    return sq(std::clamp(col(p),x,x+def().w-1)-col(p))+sq(std::clamp(row(p),y,y+def().h-1)-row(p));
}
int World::index(int id) const {
    if (id<=0) return -1;
    for (int i=0;i<limit;++i) if (all[i].id==id && all[i].alive()) return i;
    return -1;
}
Actor* World::get(int id) { const int i=index(id); return i<0?nullptr:&all[i]; }
const Actor* World::get(int id) const { const int i=index(id); return i<0?nullptr:&all[i]; }
int World::at(int p) const {
    if (valid(p)) for (const auto& a:all) if (a.alive() && a.covers(p)) return a.id;
    return 0;
}
int World::first(int side,int k) const {
    for (const auto& a:all) if (a.side==side && a.kind==k && a.ready()) return a.id;
    return 0;
}
int World::producer(int side,int k,int preferred) const {
    int best=0,backlog=queueMax+1;
    for (const auto& a:all) if (a.ready() && a.side==side && a.kind==source(k)) {
        if (a.id==preferred) return a.id;
        if (a.n<backlog) { best=a.id; backlog=a.n; }
    }
    return best;
}
Grid World::grid(int side) const {
    Grid g;
    for (const auto& a:all) if (a.ready() && a.side==side) {
        g.power+=std::max(0,a.def().watts); g.load+=std::max(0,-a.def().watts);
        g.storage+=capacity(a.kind); g.depots+=int(capacity(a.kind)>0);
        if (portable(a.kind)) ++g.mobiles; else ++g.structures;
    }
    return g;
}
int World::research(int side) const {
    for (const auto& a:all) if (a.ready() && a.side==side && a.kind==lab && a.n)
        return a.queue[0]==count?hrc:vts;
    return -1;
}
bool World::powered(const Actor& a) const {
    if (a.kind==replicator) return a.enabled!=0;
    if (a.kind==gatling || a.kind==rocket)
        return (a.action==attack || a.action==barrage || first(a.side,radar)) && !grid(a.side).brownout();
    if (factory(a.kind)) return research(a.side)!=a.kind && !grid(a.side).brownout();
    return (a.kind!=lab && a.kind!=radar) || !grid(a.side).brownout();
}
const char* World::requirement(int side,int k) const {
    if (k<0 || k>count+1 || side<0 || side>1 || source(k)<0) return "LAB ONLY";
    if (k>=count) {
        if (!first(side,lab)) return "NEED R&D";
        if (team[side].tech&(1<<(k-count))) return "COMPLETE";
        if (research(side)>=0) return "RESEARCHING";
        if (!first(side,k==count?hrc:vts)) return k==count?"NEED HRC":"NEED VTS";
        return nullptr;
    }
    if (!first(side,source(k))) return source(k)==hq?"NEED HQ":source(k)==hrc?"NEED HRC":"NEED VTS";
    if (constructible(k) && k!=generator && !first(side,generator)) return "GENERATOR";
    if ((k==warehouse || k==bullpup) && !first(side,processor)) return "PROCESSOR";
    if ((k==gatling || k==rocket) && !first(side,radar)) return "SURVEILLANCE";
    if ((k==trooper || k==raider) && !(team[side].tech&1)) return "HRC UPGRADE";
    if ((k==hydra || k==liberator || k==cyclops || k==dominion) && !(team[side].tech&2)) return "VTS UPGRADE";
    return nullptr;
}
bool World::fits(int k,int p,int ignore) const {
    if (k<0 || k>=count || !valid(p)) return false;
    if (k==replicator && (row(p)==0 || row(p)+spec[k].h>=height)) return false;
    for (int y=0;y<reserved(k);++y) for (int x=0;x<spec[k].w;++x) {
        const int q=offset(p,x,y);
        if (!valid(q) || rock[q] || (!portable(k) && ore[q])) return false;
        if (protectedCell(q,ignore)) return false;
        for (const auto& a:all) if (a.alive() && a.id!=ignore) {
            if (a.covers(q)) return false;
            if (!portable(k) && row(q)==row(a.pos)+a.def().h && reserved(a.kind)>a.def().h &&
                col(q)>=col(a.pos) && col(q)<col(a.pos)+a.def().w) return false;
        }
    }
    return true;
}
bool World::near(int side,int pos,int k) const {
    for (const auto& a:all) if (a.ready() && a.side==side && !portable(a.kind) && a.kind!=wall) {
        for (int i=0;i<spec[k].w;++i) for (int j=0;j<spec[k].h;++j)
            if (a.distance(offset(pos,i,j))<=25) return true;
    }
    return false;
}
int World::spawn(int side,int k,int pos) {
    if (side<0 || side>1 || !fits(k,pos) || serial>=10000000) return 0;
    for (auto& a:all) if (!a.alive()) {
        // Allocate only at stable indices so route requests survive births.
        if (!requests.empty()) requests[&a-all.data()]={};
        a={}; a.id=serial++; a.kind=k; a.side=side; a.pos=pos; a.hp=spec[k].hp; a.oldDir=a.dir=side?6:2; a.born=ticks;
        return a.id;
    }
    return 0;
}
bool World::paint(int p,int amount) {
    if (!valid(p) || amount< -1 || amount>50 || amount%10>0 || at(p) || protectedCell(p)) return false;
    for (const auto& a:all) if (a.alive() && (a.next==p ||
        (reserved(a.kind)>a.def().h && row(p)==row(a.pos)+a.def().h &&
         col(p)>=col(a.pos) && col(p)<col(a.pos)+a.def().w))) return false;
    rock[p]=int(amount<0); ore[p]=vein[p]=std::max(0,amount); return true;
}
const char* World::order(int id,int k,int pos) {
    auto* a=get(id);
    if (!a || !a->ready() || k<0 || k>count+1 || source(k)!=a->kind) return "SELECT PRODUCER";
    if (const auto err=requirement(a->side,k)) return err;
    if (a->n>=(factory(a->kind)?queueMax:1)) return "QUEUE FULL";
    if (a->kind==hq) {
        if (!fits(k,pos)) return "BLOCKED FOOTPRINT";
        if (!near(a->side,pos,k)) return "BUILD NEAR BASE";
        const int site=spawn(a->side,k,pos);
        if (!site) return "FIELD FULL";
        a->site=site;
        auto* child=get(site);
        child->builder=id; child->hp=1;
    }
    a->queue[a->n++]=k;
    if (factory(a->kind)) a->last=k;
    return nullptr;
}
int World::refundable(int side) const {
    int total=0;
    for (const auto& a:all) if (a.alive() && a.side==side) total+=a.paid;
    return total;
}
void World::book(int side,int amount,bool refund) {
    auto& s=team[side];
    depot::Account bank{grid(side).storage,s.credits,refund?0:amount,refundable(side)};
    depot::postTo(bank,refund?depot::Line::refund:depot::Line::charge,amount);
    s.credits=bank.balance;
    s.spent+=refund?-amount:amount;
}
bool World::cancel(int id) {
    auto* a=get(id);
    if (!a || !a->n) return false;
    a->repeat=-1;
    if (a->n>1) { a->queue[--a->n]=0; return true; }
    book(a->side,a->paid,true);
    if (auto* site=get(a->site)) *site={};
    finish(*a);
    return true;
}
void World::signal(const Actor& a,int event) {
    if (effects.size()<limit*3)
        effects.push_back({a.kind,a.side,a.pos,a.pos,ticks,ticks,ticks+12,0,event});
}
void World::retire(Actor& a,bool take,int owner) {
    const int prev=a.side;
    if (a.builder) if (auto* b=get(a.builder)) finish(*b);
    if (auto* b=get(a.site)) *b={};
    if (a.id==escape.member) escape={};
    if (a.ready() && capacity(a.kind)) {
        const int share=team[prev].credits/std::max(1,grid(prev).depots);
        team[prev].credits-=share;
        if (take) team[owner].credits+=share;
    }
    const int dock=a.kind==processor && take?docked(a.id):0;
    if (a.kind==processor) for (auto& b:all) if (b.alive() && b.home==a.id) {
        if (b.id==dock) b.side=owner;
        b.home=b.service=b.ticket=0;
    }
    if (take) {
        a.side=owner; a.repair=a.n=a.paid=a.work=a.site=a.freeMiner=0;
        a.queue={}; a.repeat=a.last=a.rally=-1; stop(a);
        ++team[owner].captured; signal(a,taken);
    } else a={};
}
bool World::erase(int id) {
    auto* a=get(id);
    if (!a) return false;
    retire(*a); return true;
}
bool World::sell(int id) {
    auto* a=get(id);
    if (!a || !a->ready() || portable(a->kind) || a->kind==command || a->kind==replicator || a->kind==wall) return false;
    const int refund=a->def().price/2,side=a->side;
    while (a->n) cancel(id);
    signal(*a,salvaged); retire(*a); team[side].credits+=refund;
    return true;
}
bool World::deploy(int id) {
    auto* a=get(id);
    if (!a || a->kind!=dominion || a->next>=0) return false;
    const int p=cell(std::clamp(col(a->pos)-1,0,width-3),std::clamp(row(a->pos)-1,0,height-2));
    if (!fits(hq,p,id)) return false;
    const int side=a->side;
    const int health=std::max(1,a->hp*spec[hq].hp/a->def().hp);
    *a={}; a->id=id; a->side=side; a->kind=hq; a->pos=p; a->hp=health; a->born=ticks;
    signal(*a,expanded);
    return true;
}
int World::release(Actor& a,int k) {
    for (int i:{1,0,2}) {
        const int id=spawn(a.side,k,offset(a.pos,i,a.def().h));
        if (!id) continue;
        auto* b=get(id);
        if (k==bullpup) { b->action=seek; if (a.kind==processor) b->home=a.id; }
        if (valid(a.rally)) direct(id,a.rally);
        if (factory(a.kind)) { ++team[a.side].trained; signal(*b,built); }
        return id;
    }
    return 0;
}
void World::produce(Actor& a) {
    auto& s=team[a.side];
    if (a.repair && a.hp<a.def().hp && s.credits>0) {
        --s.credits; ++s.spent; ++a.hp;
        if (a.hp==a.def().hp) a.repair=0;
    }
    if (a.freeMiner && release(a,bullpup)) a.freeMiner=0;
    if (!a.n || !powered(a)) return;
    const int k=a.queue[0],time=duration(k);
    auto* site=get(a.site);
    if (a.work<time) {
        const int payment=k>=count?std::min(cost(k),3*(a.work+1)):depot::installment(a.work+1,cost(k),time);
        if (s.credits<payment-a.paid) return;
        book(a.side,payment-a.paid,false);
        if (site) {
            const int delta=site->def().hp*(a.work+1)/time-site->def().hp*a.work/time;
            site->hp=std::min(site->hp+delta,site->def().hp);
        }
        a.paid=payment;
        if (++a.work<time) return;
    }
    if (site) {
        site->builder=0; site->born=ticks; ++s.builtCount; signal(*site,built);
        if (k==processor && !release(*site,bullpup)) site->freeMiner=1;
    } else if (k>=count) { s.tech|=1<<(k-count); signal(a,upgraded); }
    else if (!release(a,k)) return;
    finish(a);
    if (factory(a.kind) && a.repeat>=0 && !requirement(a.side,a.repeat)) a.queue[a.n++]=a.repeat;
}

const char* World::direct(int id,int dest,bool append,bool attackMove) {
    auto* a=get(id);
    if (!a || !a->ready() || !valid(dest) || rock[dest]) return "INVALID ORDER";
    if (factory(a->kind)) { a->rally=dest; return nullptr; }
    if (dest==a->pos && a->next<0 && !append && !ore[dest]) { stop(*a); return nullptr; }
    auto* b=get(at(dest));
    if (b==a) b=nullptr;
    if (!b && portable(a->kind) && !attackMove) {
        const auto* gate=get(at(offset(dest,0,1)));
        if (gate && gate->kind==replicator && dest==offset(gate->pos,2,-1) && seen(a->side,*gate))
            b=get(gate->id);
    }
    auto give=[&](int mode,int ref=0)->const char* {
        if (append && portable(a->kind) && (a->action==travel || a->action==sweep || a->action==attack)) {
            if (a->stops>=int(a->route.size())) return "ROUTE FULL";
            const int i=a->stops++;
            a->route[i]=dest; a->orders[i]=mode; a->refs[i]=ref;
        } else {
            stop(*a); a->action=mode; a->target=ref;
            if (mode==travel || mode==sweep || mode==seek) a->goal=dest;
            if (mode==seek) {
                a->patch=dest;
                if (a->cargo>90) { a->action=haul; a->goal=-1; }
            }
        }
        return nullptr;
    };
    if (b && b->side!=a->side && b->kind!=replicator) {
        if (!seen(a->side,*b)) return "TARGET OUT OF SIGHT";
        if (a->kind==raider) {
            if (!capturable(*b)) return "CANNOT CAPTURE THIS TARGET";
        } else if (!a->def().range) return "UNARMED";
        if (!portable(a->kind) && b->distance(a->pos)>sq(a->def().range)) return "OUT OF RANGE";
        return give(attack,b->id);
    }
    if (!portable(a->kind)) return "SELECT MOBILE UNIT";
    if (b && b->kind==replicator && seen(a->side,*b)) {
        return give(duplicate,b->id);
    }
    if (a->kind==bullpup) {
        if (b && b->kind==processor && b->ready()) {
            stop(*a); a->home=b->id; a->action=a->cargo?haul:seek; return nullptr;
        }
        if (ore[dest]) return give(seek);
    }
    if (b && !portable(b->kind)) return "OCCUPIED";
    return give(attackMove?sweep:travel);
}
bool World::protect(int id,int p,bool patrolRoute,int ally) {
    auto* a=get(id);
    if (!a || !portable(a->kind) || a->kind==raider || !a->def().period ||
        !valid(p) || rock[p]) return false;
    const auto* friendUnit=get(ally);
    if (ally && (!friendUnit || id==ally || friendUnit->side!=a->side)) return false;
    if (patrolRoute && (p==a->pos || (at(p) && !portable(get(at(p))->kind)))) return false;
    stop(*a);
    a->action=patrolRoute?patrol:ally?escort:defend;
    a->target=ally; a->goal=p;
    a->post=patrolRoute?a->pos:p;
    return true;
}
void World::move(Actor& a,int to,int range,int object) {
    if (!valid(to)) return;
    auto& request=requests[&a-all.data()];
    request.goal=to; request.reach=range;
    if (auto* b=get(object)) {
        request.width=b->def().w; request.height=b->def().h;
    }
}
int World::docked(int id) const {
    const auto* plant=get(id);
    if (!plant || plant->kind!=processor) return 0;
    const int pad=offset(plant->pos,1,2);
    for (const auto& a:all) if (a.alive() && a.home==id && a.kind==bullpup &&
        a.action==haul && a.pos==pad && a.next<0) return a.id;
    return 0;
}

void World::gather(Actor& a) {
    if (a.cargo>90 && a.action==seek) a.action=haul;
    if (a.action==seek) {
        a.service=a.ticket=0;
        if (!valid(a.goal) || !ore[a.goal] || a.wait>=40) {
            const int skip=a.wait>=40?a.goal:-1;
            a.wait=0; a.goal=-1;
            int best=100000;
            for (int p=0;p<tiles;++p) if (ore[p] && p!=skip) {
                int d=dist(valid(a.patch)?a.patch:a.pos,p);
                for (const auto& b:all) if (b.alive() && b.id!=a.id && b.action==seek && b.goal==p) d+=30;
                if (d<best) { a.goal=p; best=d; }
            }
            if (a.goal<0) {
                if (a.cargo) a.action=haul;
                return;
            }
        }
        if (a.pos==a.goal) {
            for (int d:{1,-1,width,-width}) {
                const int edge=a.pos+d;
                if (valid(edge) && dist(a.pos,edge)==1 && fits(bullpup,edge)) {
                    move(a,edge,0); return;
                }
            }
            ++a.wait; return;
        }
        if (dist(a.pos,a.goal)>2) { move(a,a.goal,1); return; }
        if (++a.timer<7) return;
        a.timer=0; a.cargo+=10; ore[a.goal]-=10;
        if (a.cargo>90) { a.action=haul; a.goal=-1; }
        return;
    }
    auto* home=get(a.home);
    if (!home || home->side!=a.side || home->kind!=processor || !home->ready() || a.wait>=60) {
        home=nullptr;
        int best=100000;
        for (auto& b:all) if (b.ready() && b.kind==processor && b.side==a.side) {
            int d=b.distance(a.pos);
            if (a.wait>=60 && a.home==b.id) d+=tiles*4;
            if (d<best) { home=&b; best=d; }
        }
        if (!home) { a.home=a.ticket=a.service=0; return; }
        a.home=home->id; a.wait=a.service=a.ticket=0;
    }
    const int pad=offset(home->pos,1,2);
    if (a.pos!=pad) {
        a.service=0;
        if (dist(a.pos,pad)>9) { move(a,pad,2); return; }
        if (!a.ticket) a.ticket=nextTicket++;
        depot::DockQueue queue;
        for (const auto& b:all) if (b.alive() && b.home==a.home && b.action==haul)
            queue.offer(b.id,b.ticket);
        if (queue.first==a.id && !docked(a.home)) move(a,pad,0);
        return;
    }
    a.ticket=0;
    // Door opening, unloading (including storage backpressure), departure.
    if (a.service<6) { ++a.service; return; }
    if (!a.cargo) {
        if (a.service<11) { ++a.service; return; }
        // Empty trucks must vacate the bay even after the last seam runs
        // dry. Keep the berth booked until an Atlas leg can be requested.
        for (int i:{-1,1,0}) {
            const int exit=offset(pad,i,i==0?1:0);
            if (!fits(bullpup,exit)) continue;
            a.action=seek; a.service=0; a.goal=-1;
            move(a,exit,0); break;
        }
        return;
    }
    auto& s=team[a.side];
    depot::Account bank{grid(a.side).storage,s.credits,0,refundable(a.side)};
    const int payment=depot::transfer(bank,a.cargo,2,10);
    if (!payment) return;
    s.credits=bank.balance; s.delivered+=payment; a.receipt=++receipts;
}
bool World::fireAt(int id,int dest) {
    auto* a=get(id);
    if (!a || !valid(dest) || !a->ready() || !a->def().period || a->kind==raider ||
        (!portable(a->kind) && dist(a->pos,dest)>sq(a->def().range))) return false;
    stop(*a);
    a->action=barrage; a->goal=dest;
    return true;
}

void World::fire(Actor& a,int pos,const Actor* enemy) {
    const auto& gun=a.def();
    if (a.delay || !gun.period || !powered(a)) return;
    a.aim=pos; a.flash=3; a.delay=gun.period;
    // Small arms hit on this frame. Ordnance crossing more than two
    // squares has real flight time and survives destruction of the shooter.
    const bool shell=(a.kind==cyclops || a.kind==hydra || a.kind==rocket || a.kind==liberator);
    const int delay=shell && dist(a.pos,pos)>4?4:0;
    effects.push_back({a.kind,a.side,a.pos,pos,ticks,ticks+delay,ticks+delay+4,
        enemy?enemy->id:0,a.action==barrage?forced:shot});
}

void World::impacts() {
    std::erase_if(effects,[&](auto& e){return e.end<=ticks;});
    copper::Volley<limit> damage;
    std::array<bool,limit> hostile{};
    for (auto& e:effects) if ((e.damage==shot || e.damage==forced) && e.due==ticks) {
        const int i=index(e.target?e.target:at(e.dest));
        if (i<0 || (e.damage!=forced && all[i].side==e.side) || all[i].kind==replicator) continue;
        if (all[i].side!=e.side) hostile[i]=true;
        const auto& gun=spec[e.kind];
        const int k=all[i].kind;
        e.dest=all[i].location();
        damage[i]+=k<eagle?gun.infantry:portable(k)?gun.vehicle:gun.building;
    }
    for (int i=0;i<limit;++i) if (damage[i] && all[i].alive()) {
        auto& a=all[i];
        const int left=damage.remaining(i,a.hp);
        if (left) a.hp=left;
        else {
            ++team[a.side].lost;
            if (hostile[i]) ++team[1-a.side].kills;
            effects.push_back({a.kind,a.side,a.location(),a.location(),ticks,ticks,
                               ticks+(portable(a.kind)?10:18),0,0});
            retire(a);
        }
    }
}

void World::act(Actor& a) {
    if (a.delay>0) --a.delay;
    if (a.flash>0) --a.flash;
    if (a.next>=0) return;
    if (a.action==seek || a.action==haul) { gather(a); return; }
    auto* b=get(a.target);
    if (a.action==duplicate) {
        if (!b || b->kind!=replicator) { a.onward(); return; }
        const int entry=offset(b->pos,2,-1),out=offset(b->pos,1,4),copy=offset(b->pos,3,4);
        if (!valid(entry) || !valid(out) || !valid(copy)) { stop(a); return; }
        if (a.pos!=entry) { move(a,entry,0); return; }
        const int fee=a.def().price/3;
        auto& s=team[a.side];
        if (!b->enabled || s.credits<fee) return;
        // Only move our own idle units out of the exits. Never push
        // an opponent, cancel someone's order or teleport an obstruction.
        if (!fits(a.kind,out) || !fits(a.kind,copy)) {
            for (int p:{out,copy}) {
                auto* blocker=get(at(p));
                if (!blocker || blocker->side!=a.side || blocker->action!=idle ||
                    !portable(blocker->kind) || blocker->next>=0) continue;
                const int sign=p==out?-1:1;
                for (int d:{sign,0,-sign}) {
                    const int clear=offset(p,d,1);
                    if (!fits(blocker->kind,clear)) continue;
                    blocker->action=travel; blocker->goal=clear;
                    move(*blocker,clear,0);
                    break;
                }
            }
            return;
        }
        const int twin=spawn(a.side,a.kind,copy);
        if (!twin) return;
        s.credits-=fee; s.spent+=fee; get(twin)->hp=a.hp;
        a.pos=out; a.cargo=0; ++s.copies; signal(*b,copied); a.onward();
        for (auto* unit:{&a,get(twin)}) if (unit->action==idle) {
            const int outside=unit==&a?-1:1;
            for (int dx:{outside,0}) {
                const int clear=offset(unit->pos,dx,1);
                if (fits(unit->kind,clear)) { unit->goal=clear; unit->action=travel; break; }
            }
        }
        return;
    }
    if (a.action==travel) { move(a,a.goal,0); return; }
    if (a.action==defend || a.action==escort) {
        if (a.action==escort) {
            if (!b || b->side!=a.side) { stop(a); return; }
            a.goal=b->location();
        }
        const int anchor=a.goal;
        const Actor* threat=nullptr;
        int rank=100000;
        const int reach=a.def().range;
        for (const auto& e:all) if (e.alive() && e.side!=a.side && e.kind!=wall &&
            e.kind!=replicator && e.distance(anchor)<=sq(5) && seen(a.side,e)) {
            const int score=e.distance(a.pos)+(portable(e.kind)?0:100);
            if (score<rank) { rank=score; threat=&e; }
        }
        if (threat && dist(a.pos,anchor)<=sq(8)) {
            if (threat->distance(a.pos)<=sq(reach)) fire(a,threat->location(),threat);
            else move(a,threat->location(),reach,threat->id);
        } else if (b?b->distance(a.pos)>4:dist(a.pos,anchor)>1)
            move(a,anchor,b?2:1,a.target);
        return;
    }
    if (a.kind==raider && a.action==attack) {
        if (!b || !capturable(*b) || b->side==a.side || !seen(a.side,*b)) { a.onward(); return; }
        if (b->distance(a.pos)>1) { move(a,b->pos,1,b->id); return; }
        retire(*b,true,a.side); a={}; return;
    }
    const auto& def=a.def();
    if (a.action==barrage) {
        if (dist(a.pos,a.goal)>sq(def.range)) move(a,a.goal,def.range);
        else fire(a,a.goal,nullptr);
        return;
    }
    if (a.action==attack && (!b || b->side==a.side || !seen(a.side,*b))) { a.onward(); return; }
    if (!b && def.range && a.kind!=raider && a.action!=guarding &&
        ((a.kind!=gatling && a.kind!=rocket) || powered(a))) {
        int best=100000;
        for (auto& e:all) if (e.alive() && e.side!=a.side && e.kind!=wall && e.kind!=replicator && seen(a.side,e)) {
            const int d=e.distance(a.pos);
            const int score=d+(portable(e.kind)?0:100);
            if (d<=sq(def.range) && score<best) { best=score; b=&e; }
        }
    }
    if (!b) { if (a.action==sweep || a.action==patrol) move(a,a.goal,0); return; }
    if (b->distance(a.pos)>sq(def.range)) {
        if (portable(a.kind)) move(a,b->location(),def.range,b->id);
        else stop(a);
        return;
    }
    fire(a,b->location(),b);
}
void World::step() {
    if (ticks>=10000000) return;
    ++ticks;
    if (regrowth && ticks%(regrowth==1?1250:2500)==0)
        for (int p=0;p<tiles;++p) if (ore[p]<vein[p] && !rock[p] && !at(p)) ore[p]+=10;
    transit=0;
    for (auto& a:all) if (a.alive() && a.next>=0) {
        ++a.motion.elapsed;
        if (!a.motion.remaining()) {
            a.pos=a.next; a.next=-1; a.oldDir=a.dir;
            if (((a.action==travel || a.action==sweep) && a.stops && a.goal==a.pos) ||
                (a.action==patrol && a.goal==a.pos)) a.onward();
        } else transit=std::max(transit,a.motion.remaining());
    }
    reveal();
    requests.resize(limit);
    const int before=serial;
    // Production has priority over orders issued by this tick's new arrivals.
    for (auto& a:all) if (a.ready() && !portable(a.kind)) produce(a);
    for (auto& a:all) if (a.ready() && a.id<before && (portable(a.kind)||a.def().range)) act(a);
    impacts();
    route(requests); requests.clear();
    for (auto& a:all) if (a.next<0) { a.motion={}; a.credit=0; }
    settle();
}
World World::start(int preset) {
    World w;
    if (preset==2) return w;
    for (int s=0;s<2;++s) {
        auto tile=[s](int x,int y,int size=1) { return cell(s?width-size-x:x,s?y+42:y); };
        auto build=[&](int k,int x,int y){ return w.spawn(s,k,tile(x,y,spec[k].w)); };
        build(hq,3,9);
        if (preset==1) {
            for (int y:{1,4,13}) build(generator,1,y);
            build(processor,4,6); build(hrc,8,8); build(vts,4,12);
            build(lab,9,12); build(radar,9,5); build(warehouse,2,17);
            build(broadsword,12,9);
            if (auto* a=w.get(build(bullpup,5,8))) a->action=seek;
            w.team[s].credits=4500;
        }
    }
    // Twin basins. The west and east players have equal ore and mirrored
    // passes, including a single-file notch and two wide flanking roads.
    auto pair=[&](int x,int y,int material) {
        w.paint(cell(x,y),material); w.paint(cell(63-x,63-y),material);
    };
    for (int x=0;x<32;++x) for (int y=0;y<64;++y) {
        const int bend=(y/6)%3;
        if ((x>=26+bend && x<=29+bend && y>1 && y<29 && (y<8 || y>12) && y!=21) ||
            (x>=14 && x<=17 && y>3 && y<28 && (y<7 || y>13) && (y<16 || y>19)) ||
            (x<20 && x>1 && y>=28+x%2 && y<=30 && (x<6 || x>10)) ||
            (sq(x-22)+sq(y-39)<20) || (sq(x-8)+sq(y-49)<14) ||
            (sq(x-19)+sq(y-58)<10)) pair(x,y,-1);
    }
    for (const auto& [x,y]:{std::pair{8,3},{8,18},{21,6},{21,24},{5,38},{13,57},{26,35}})
        for (int j=-2;j<=2;++j) for (int i=-3;i<=3;++i)
            if (i*i+2*j*j<=7 && !w.rock[cell(x+i,y+j)]) pair(x+i,y+j,50);
    if (preset==1 && !w.spawn(0,replicator,cell(30,29)))
        throw std::logic_error("Blocked central replicator");
    w.fog=preset==0;
    w.reveal(); w.settle();
    return w;
}
}
