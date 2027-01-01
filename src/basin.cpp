#include "wi/basin.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace wi::basin {
namespace {
constexpr int sq(int v) { return v*v; }
int facing16(int a,int b) {
    const double x=col(b)-col(a),y=row(b)-row(a);
    return x==0 && y==0?-1:(int(std::lround(std::atan2(y,x)*8/3.14159265358979323846))+20)%16;
}
int dist(int a,int b) { return atlas::square(col(a)-col(b))+atlas::square(row(a)-row(b)); }
bool capturable(const Actor& a) {
    return a.ready() && !a.transition && !portable(a.kind) && a.kind!=wall && a.kind!=gatling && a.kind!=rocket;
}
int source(int k) {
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
    a.paid=a.work=0;
    a.yard.delay=0;
}
}
int YardCycle::returning(int frame) const {
    if (pose<0) return 0;
    // Early completion finishes positioning, without entering a weld pass.
    if (pose<150) {
        if (pose+frame<150) return pose+frame;
        frame-=150-pose;
    } else if (pose>=154 && pose<=260) {
        // T48 dryExitByOffset. Retrace the first pass or continue out of
        // the second. Move quickly off the seam, then lift one pose/frame.
        int p=pose;
        if (p<210) {
            while (p>180) {
                if (!frame) return p;
                --frame;
                p-=p>=183?3:2;
            }
            const int lift=std::min(27,pose-153);
            if (frame<lift) return p-frame;
            frame-=lift;
        } else {
            while (p<238) {
                if (!frame) return p;
                --frame;
                p+=p<=235?3:2;
            }
            const int end=pose<238 && pose%3==2?260:261;
            if (p+frame<=end) return p+frame;
            frame-=end-p+1;
        }
    }
    return frame<90?270+frame:0;
}
void Actor::clearOrders() {
    if (kind==dominion) facing=-1;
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
    if (action==attack) goal=-1;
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
int Actor::range(int p) const {
    const int x=col(pos),y=row(pos);
    return metric(std::clamp(col(p),x,x+def().w-1)-col(p),std::clamp(row(p),y,y+def().h-1)-row(p));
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
int World::producer(int side,int k,int preferred,Rules rules) const {
    int best=0,backlog=std::numeric_limits<int>::max();
    for (const auto& a:all) if (a.operating() && a.side==side && a.kind==source(k)) {
        if (a.id==preferred) return a.id;
        int load=a.n;
        if (a.kind==hrc || (a.kind==vts && (a.facing>=0 || rules>=Rules::clearance))) {
            // Use the same gate check for automatic orders and dispatch.
            const bool open=openLane(a,k,rules)>=0;
            const int rank=a.n>=queueMax?2:(!open || !a.enabled);
            load+=rank*(queueMax+2)+int(a.recruit>=0);
        }
        if (load<backlog) { best=a.id; backlog=load; }
    }
    return best;
}
Grid World::grid(int side) const {
    Grid g;
    for (const auto& a:all) if (a.ready() && a.side==side) {
        if (a.connected()) {
            g.power+=std::max(0,a.def().watts);
            g.load+=std::max(0,-a.def().watts);
        }
        g.storage+=capacity(a.kind); g.depots+=int(capacity(a.kind)>0);
        if (portable(a.kind)) ++g.mobiles; else ++g.structures;
    }
    return g;
}
bool World::powered(const Actor& a) const {
    // Towers guide themselves. They only need the power to run.
    if (!a.connected()) return false;
    if (tower(a.kind)) return !grid(a.side).brownout();
    return true;
}
// As in the original, construction runs at one speed. More yards do not
// hasten it and the yard needs no power.
int World::constructionPace(int side) const {
    return first(side,hq)?100:0;
}
const char* World::requirement(int side,int k) const {
    if (k<0 || k>=count || !active(side) || source(k)<0) return "NOT BUILT";
    if (!first(side,source(k))) return source(k)==hq?"NEED YARD":source(k)==hrc?"NEED BARRACKS":"NEED VTS";
    if (constructible(k) && k!=generator && !first(side,generator)) return "GENERATOR";
    if ((k==warehouse || k==bullpup) && !first(side,processor)) return "PROCESSOR";
    return nullptr;
}
bool World::fits(int k,int p,int ignore,int facing) const {
    if (k<0 || k>=count || !valid(p) || facing< -1 || facing>3 || (facing>=0 && !rotatable(k))) return false;
    auto clear=[&](int q) {
        if (!valid(q) || rock[q] || (!portable(k) && (ore[q] || (!land.empty() && land[q]=='=')))) return false;
        if (protectedCell(q,ignore)) return false;
        for (const auto& a:all) if (a.alive() && a.id!=ignore) {
            if (a.covers(q)) return false;
            if (!portable(k) && apron(a.kind,a.pos,a.facing).contains(q)) return false;
        }
        return true;
    };
    const auto& d=footprint(k,facing);
    for (int y=0;y<d.h;++y) for (int x=0;x<d.w;++x)
        if (!clear(offset(p,x,y))) return false;
    for (int q:apron(k,p,facing)) if (!clear(q)) return false;
    return true;
}
bool World::near(int side,int pos,int k,int facing) const {
    if (!valid(pos) || k<0 || k>=count) return false;
    const auto& d=footprint(k,facing);
    // Towers may stand one tile further out, but never extend the base.
    const int r=buildReach(k);
    for (const auto& a:all) if (a.ready() && a.side==side && !portable(a.kind) && !tower(a.kind))
        if (col(a.pos)<col(pos)+d.w+r && col(a.pos)+a.def().w>col(pos)-r &&
            row(a.pos)<row(pos)+d.h+r && row(a.pos)+a.def().h>row(pos)-r) return true;
    return false;
}
int World::spawn(int side,int k,int pos,int facing) {
    if (!active(side) || !fits(k,pos,0,facing) || serial>=10000000) return 0;
    for (auto& a:all) if (!a.alive()) {
        // Allocate only at stable indices so route requests survive births.
        if (!requests.empty()) requests[&a-all.data()]={};
        a={}; a.id=serial++; a.kind=k; a.facing=facing; a.side=side; a.pos=pos; a.hp=spec[k].hp;
        a.oldDir=a.dir=(side==1 || side==2)?6:2; a.turret=a.dir*2; a.born=ticks;
        return a.id;
    }
    return 0;
}
bool World::paint(int p,int amount) {
    if (!valid(p) || amount< -1 || amount>50 || amount%10>0 || at(p) || protectedCell(p)) return false;
    for (const auto& a:all) if (a.alive() && (a.next==p ||
        apron(a.kind,a.pos,a.facing).contains(p))) return false;
    if (!land.empty()) land[p]='.';
    rock[p]=int(amount<0); ore[p]=vein[p]=std::max(0,amount); return true;
}
const char* World::order(int id,int k,int pos) {
    auto* a=get(id);
    if (!a || !a->operating() || k<0 || k>=count || source(k)!=a->kind) return "SELECT PRODUCER";
    (void)pos;
    if (a->kind==hq) {
        // One building at a time for the whole side, as in OpenD2K. Picking
        // the building on hold resumes it.
        for (auto& b:all) if (b.operating() && b.side==a->side && b.kind==hq && b.n) {
            if (b.queue[0]==k && !b.enabled) { b.enabled=1; return nullptr; }
            return b.work>=duration(b.queue[0])*100?"PLACE IT FIRST":"YARD BUSY";
        }
    }
    if (const auto err=requirement(a->side,k)) return err;
    if (a->n>=(factory(a->kind)?queueMax:1)) return "QUEUE FULL";
    if (a->kind==hq) a->enabled=1;
    if (!a->n) a->changeRoom(ticks);
    a->queue[a->n++]=k;
    if (factory(a->kind)) a->last=k;
    return nullptr;
}
void World::book(int side,int amount,bool refund) {
    auto& s=team[side];
    s.credits+=refund?amount:-amount;
    s.spent+=refund?-amount:amount;
}
bool World::cancel(int id) {
    auto* a=get(id);
    if (!a || a->selling() || !a->n) return false;
    a->repeat=-1;
    // A yard's first cancel holds an unfinished building, the second gives
    // back what was paid.
    if (a->kind==hq && a->enabled && a->work<duration(a->queue[0])*100) { a->enabled=0; return true; }
    if (a->n>1) { a->queue[--a->n]=0; return true; }
    book(a->side,a->paid,true);
    a->changeRoom(ticks,productionLane(*a));
    if (a->kind==vts && a->facing>=0 && a->work) a->cancelTick=ticks;
    finish(*a);
    a->enabled=1;
    return true;
}
int World::hold(int side,int k) {
    if (k<0 || k>=count || !factory(source(k))) return 0;
    auto making=[&](const Actor& b) { return b.operating() && b.side==side && factory(b.kind) && b.n; };
    bool held=false;
    for (auto& b:all) if (making(b) && b.queue[0]==k && b.enabled) { b.enabled=0; held=true; }
    if (held) return 1;
    // The unpaid tail goes first, so the job on hold is cancelled last.
    for (auto& b:all) if (making(b)) for (int i=b.n-1;i>0;--i) if (b.queue[i]==k) {
        for (int j=i+1;j<b.n;++j) b.queue[j-1]=b.queue[j];
        b.queue[--b.n]=0; b.repeat=-1; return 2;
    }
    for (auto& b:all) if (making(b) && b.queue[0]==k) {
        if (b.n==1) b.changeRoom(ticks,productionLane(b));
        if (b.kind==vts && b.facing>=0 && b.work) b.cancelTick=ticks;
        book(side,b.paid,true); finish(b); b.enabled=1; b.repeat=-1; return 2;
    }
    return 0;
}
bool World::resume(int side,int k) {
    bool resumed=false;
    for (auto& b:all) if (b.operating() && b.side==side && factory(b.kind) && b.n && b.queue[0]==k && !b.enabled) {
        b.enabled=1; resumed=true;
    }
    return resumed;
}
int World::building(int side) const {
    for (const auto& a:all) if (a.operating() && a.side==side && a.kind==hq && a.n) return a.id;
    return 0;
}
bool World::finished(int side) const {
    const auto* a=get(building(side));
    return a && a->work>=duration(a->queue[0])*100;
}
const char* World::place(int side,int p,int facing,Rules rules) {
    auto* a=get(building(side));
    if (!a || !finished(side)) return "NOTHING TO PLACE";
    const int k=a->queue[0];
    if (!fits(k,p,0,facing)) return "BLOCKED FOOTPRINT";
    if (!near(side,p,k,facing)) return "BUILD NEAR BASE";
    const int id=spawn(side,k,p,facing);
    if (!id) return "FIELD FULL";
    auto* b=get(id);
    ++team[side].builtCount;
    if (rules>=Rules::structures) {
        b->transition=ticks+1;
        b->legacyConnection=rules<Rules::isolatedSites;
    }
    else if (effects.size()<limit*3) effects.push_back({k,side,p,p,ticks,ticks,ticks+legacyFade,0,placed,0,facing});
    if (k==processor && (!b->connected() || !release(*b,bullpup,rules))) b->freeMiner=1;
    finish(*a);
    return nullptr;
}
void World::signal(const Actor& a,int event) {
    if (effects.size()<limit*3)
        effects.push_back({a.kind,a.side,a.pos,a.pos,ticks,ticks,ticks+12,0,event,0,rotatable(a.kind)?a.facing:-1});
}
void World::retire(Actor& a,bool take,int owner) {
    const int prev=a.side;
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
        a.dispatch=0; a.recruit=-1; a.yard={}; a.cancelTick=a.lightTick=-1; a.lightFrom=a.fadingLane=0;
        a.side=owner; a.repair=a.n=a.paid=a.work=a.freeMiner=0; a.enabled=1;
        a.queue={}; a.repeat=a.last=a.rally=-1; stop(a);
        ++team[owner].captured; ++team[prev].lost; ++team[owner].kills; signal(a,taken);
    } else a={};
}
bool World::erase(int id) {
    auto* a=get(id);
    if (!a) return false;
    retire(*a); return true;
}
bool World::sell(int id,Rules rules) {
    auto* a=get(id);
    if (!a || !a->canSell()) return false;
    if (rules<Rules::structures) { completeSale(*a); return true; }
    // Freeze the paid head and the undelivered recruit in their existing
    // validated slots. Do not cancel (and credit) anything before removal.
    a->legacyConnection=rules<Rules::isolatedSites;
    a->transition=-(ticks+1);
    a->repair=0; a->repeat=-1;
    if (a->n) a->enabled=0;
    a->yard={}; a->lightTick=a->cancelTick=-1;
    a->lightFrom=a->fadingLane=0;
    return true;
}
void World::completeSale(Actor& a) {
    const int refund=a.def().price/2,side=a.side;
    // Only a voluntary sale refunds paid recruits still behind the door.
    // Retain the order of credits and storage forfeiture for old replays.
    if (a.n) book(side,a.paid,true);
    if (a.recruit>=0) book(side,cost(a.recruit),true);
    signal(a,salvaged); retire(a); team[side].credits+=refund; ++team[side].lost;
}
bool World::canSettle(int id,int p) const {
    return valid(p) && col(p)+spec[hq].w<=width && row(p)+spec[hq].h<=height && fits(hq,p,id);
}
bool World::deploy(int id,int at) {
    auto* a=get(id);
    if (!a || a->kind!=dominion || a->next>=0) return false;
    const int p=at>=0?at:cell(std::clamp(col(a->pos)-1,0,width-spec[hq].w),
                             std::clamp(row(a->pos)-1,0,height-spec[hq].h));
    if (!canSettle(id,p)) return false;
    const int side=a->side;
    const int health=std::max(1,a->hp*spec[hq].hp/a->def().hp);
    const int facing=a->facing;
    *a={}; a->id=id; a->side=side; a->kind=hq; a->facing=facing; a->pos=p; a->hp=health; a->born=ticks;
    signal(*a,expanded);
    return true;
}
const char* World::settleAt(int id,int p,int facing) {
    if (facing< -1 || facing>3) return "INVALID FACING";
    auto* a=get(id);
    if (!a || a->kind!=dominion) return "SELECT A DOMINION";
    if (!canSettle(id,p)) return "CANNOT DEPLOY THERE";
    stop(*a);
    a->action=settling; a->facing=facing; a->post=p; a->goal=offset(p,1,1);
    return nullptr;
}
namespace {
constexpr int around[][2]={{0,1},{1,0},{0,-1},{-1,0},{1,1},{1,-1},{-1,-1},{-1,1}};
}
// A door needs a landing and at least one unobstructed step off the apron.
// The two shoulder cells of a diagonal vehicle gate must both be clear
// throughout the crossing. Infantry doors are independent alternatives.
int World::openLane(const Actor& a,int k,Rules rules) const {
    const auto pads=apron(a.kind,a.pos,a.facing);
    const bool vehicle=a.kind==vts && a.facing>=0;
    const bool check=rules>=Rules::clearance && factory(a.kind);
    if (check && vehicle)
        for (int q:pads) if (!fits(k,q)) return -1;
    constexpr int priority[]{1,0,2};
    for (int lane=0;lane<(vehicle?1:pads.size);++lane) {
        const int i=a.facing<0?priority[lane]:lane;
        if (!(check && vehicle) && !fits(k,pads.cells[i])) continue;
        if (!check) return i;
        for (int p:pads) if (vehicle || p==pads.cells[i]) {
            for (int j=0;j<4;++j) {
                const int q=offset(p,around[j][0],around[j][1]);
                if (!pads.contains(q) && fits(k,q)) return i;
            }
        }
    }
    return -1;
}

void World::clearExit(const Actor& a) {
    const auto pads=apron(a.kind,a.pos,a.facing);
    // Never displace a player order, another side, a moving hull or a
    // recruit still crossing the threshold. Atlas owns the actual move.
    auto willing=[&](const Actor* b) {
        return b && b->side==a.side && portable(b->kind) && b->action==idle &&
               b->next<0 && b->exitFrom<0 && !b->stops && !b->target && !b->service;
    };
    auto yield=[&](int p) {
        const auto* b=get(at(p));
        if (!willing(b)) return false;
        // In a full assembly area a one-cell pullout can be impossible.
        // Pick a vacancy beyond a short row of idle friendlies and let
        // Atlas pass the vacancy back. Never order the rest of the row.
        int best=-1,score=std::numeric_limits<int>::max();
        for (const auto& d:around) {
            const bool diagonal=d[0] && d[1];
            if (diagonal && (!fits(b->kind,offset(p,d[0],0),b->id) ||
                             !fits(b->kind,offset(p,0,d[1]),b->id))) continue;
            int q=offset(p,d[0],d[1]);
            if (!diagonal)
                for (int n=1;n<8 && valid(q) && willing(get(at(q)));++n)
                    q=offset(q,d[0],d[1]);
            if (!valid(q) || pads.contains(q) || (ore[q] && b->kind==bullpup) || !fits(b->kind,q,b->id)) continue;
            const bool claimed=std::any_of(all.begin(),all.end(),[&](const Actor& other) {
                if (!other.alive()) return false;
                if (portable(other.kind)) return other.goal==q || other.next==q;
                return apron(other.kind,other.pos,other.facing,true).contains(q);
            });
            if (claimed) continue;
            // Avoid shuffling the same soldiers between two exit neighbours.
            int gap=tiles;
            for (int bay:pads) gap=std::min(gap,dist(q,bay));
            const int penalty=(ore[q]?256:0)+(gap==1?128:0)+dist(p,q);
            if (penalty<score) { best=q; score=penalty; }
        }
        return valid(best) && !direct(b->id,best);
    };
    // Move at most one blocker per tick. Try the outer ring only if the
    // landing is free but every outward step is occupied.
    for (int p:pads) if (yield(p)) return;
    if (a.kind==vts && a.facing>=0)
        for (int p:pads) if (!fits(guard,p)) return;
    for (int p:pads) if (fits(guard,p))
        for (int j=0;j<4;++j) {
            const int q=offset(p,around[j][0],around[j][1]);
            if (!pads.contains(q) && yield(q)) return;
        }
}

int World::release(Actor& a,int k,Rules rules) {
    const bool oriented=a.facing>=0 && factory(a.kind);
    const int i=openLane(a,k,rules);
    if (i<0) {
        if (rules>=Rules::clearance && factory(a.kind)) clearExit(a);
        return 0;
    }
    const int id=spawn(a.side,k,apron(a.kind,a.pos,a.facing).cells[i]);
    if (id) {
        auto* b=get(id);
        b->dir=b->oldDir=4; b->turret=8;
        if (a.kind==hrc || oriented) {
            b->exitFrom=a.pos; b->exitFacing=a.facing;
            b->dir=b->oldDir=oriented?((a.kind==vts?3:i==0?4:2)+2*a.facing)%8:i==1?4:i==0?5:3;
            b->turret=b->dir*2;
        }
        if (k==bullpup) { b->action=seek; if (a.kind==processor) b->home=a.id; }
        const bool ordered=valid(a.rally) && !direct(id,a.rally);
        if ((a.kind==hrc || (oriented && k!=bullpup)) && (!ordered || b->action==idle ||
            (b->action==travel && approach(b->pos,a.rally)!=a.rally))) {
            // A rally can become unusable between setting it and dispatch.
            // Keep the marker for later recruits. Only assign a destination
            // here; the existing walk-out and Atlas handle all movement.
            const int dx=oriented?int(b->dir>=1 && b->dir<=3)-int(b->dir>=5):0;
            const int dy=oriented?int(b->dir>=3 && b->dir<=5)-int(b->dir==0 || b->dir==1 || b->dir==7):1;
            const int ahead=offset(b->pos,dx,dy);
            const auto pads=apron(a.kind,a.pos,a.facing);
            const int p=approach(b->pos,valid(ahead)?ahead:b->pos,true,
                                 rules>=Rules::clearance?&pads:nullptr);
            if (valid(p)) direct(id,p);
            else stop(*b);
        }
        if (factory(a.kind)) { ++team[a.side].trained; signal(*b,built); }
        return id;
    }
    return 0;
}
void World::produce(Actor& a,Rules rules) {
    auto& s=team[a.side];
    if (a.repair && a.hp<a.def().hp && s.credits>0) {
        --s.credits; ++s.spent; ++a.hp;
        if (a.hp==a.def().hp) a.repair=0;
    }
    if (a.freeMiner && release(a,bullpup)) a.freeMiner=0;
    // A paid recruit is independent of the next job. Finish the door
    // motion even during a power loss, research or cancellation of the tail.
    if (a.lightTick>=0 && ticks-a.lightTick>=(a.n?5:4)) {
        a.lightTick=-1;
        a.lightFrom=a.fadingLane=0;
    }
    if (a.cancelTick>=0 && ticks-a.cancelTick>=4) a.cancelTick=-1;
    if (a.dispatch) {
        if (a.recruit>=0 && a.dispatch>=a.openAt()) {
            // Hold the first fully open simulation pose. When a bay
            // clears, the walk still gets the complete open interval.
            if (!release(a,a.recruit,rules)) { a.dispatch=a.openAt()+1; return; }
            a.dispatch=a.openAt();
            a.recruit=-1;
        }
        if (++a.dispatch>a.cycleTicks()) a.dispatch=0;
        // Keep the door clock running but do not charge the next job behind
        // a blocked paid unit, including the opening frames.
        if (rules>=Rules::clearance && a.recruit>=0 && a.n && openLane(a,a.recruit,rules)<0) return;
    }
    // The crane returns even after placement, without consuming funds or
    // blocking another order. Start its next pickup only when it is free.
    if (a.yard.ready>=0 && !a.yard.returning((ticks-a.yard.ready)*12/5)) {
        a.yard={};
        if (a.n && a.work<duration(a.queue[0])*100) a.yard.delay=a.work/100;
    }
    if (!a.n || !powered(a) || !a.enabled) return;
    const int k=a.queue[0],time=duration(k);
    if (a.kind==hq) {
        // Built in the yard, paid as it goes and placed when complete.
        const int full=time*100;
        if (!a.enabled || a.work>=full) return;
        const int step=constructionPace(a.side);
        if (!step) return;
        const int next=std::min(full,a.work+step);
        const int payment=int(std::int64_t(cost(k))*next/full);
        if (s.credits<payment-a.paid) return;
        book(a.side,payment-a.paid,false);
        a.paid=payment; a.work=next;
        if (a.work==full) {
            a.yard={0,YardCycle::working((time-a.yard.delay)*12/5),ticks};
            signal(a,built);
        }
        return;
    }
    // Factories run at half rate in a brownout.
    if (grid(a.side).brownout() && ticks%2) return;
    if (a.work<time) {
        if (!a.canPayTraining(s.credits)) return;
        const int payment=cost(k)*(a.work+1)/time;
        book(a.side,payment-a.paid,false);
        a.paid=payment;
        if (++a.work<time) return;
    }
    if (a.kind==hrc || (a.kind==vts && a.facing>=0)) {
        a.lightTick=-1; a.lightFrom=a.fadingLane=0;
        a.dispatch=1; a.recruit=k;
    } else if (!release(a,k,rules)) return;
    finish(a);
    if (factory(a.kind) && a.repeat>=0 && !requirement(a.side,a.repeat)) a.queue[a.n++]=a.repeat;
}

bool World::blockedRally(const Actor& barracks,int dest) const {
    if ((barracks.kind!=hrc && !(barracks.kind==vts && barracks.facing>=0)) || !valid(dest)) return false;
    if (barracks.facing>=0 && apron(barracks.kind,barracks.pos,barracks.facing).contains(dest)) return true;
    if (rock[dest]) return true;
    const auto* b=get(at(dest));
    // Keep hostile targets legal and do not reveal hidden occupants.
    return b && seen(barracks.side,*b) && allied(barracks.side,b->side) &&
           (b->side!=barracks.side || !portable(b->kind));
}
const char* World::direct(int id,int dest,bool append,bool attackMove) {
    auto* a=get(id);
    if (!a || !a->operating() || !valid(dest) || rock[dest]) return "INVALID ORDER";
    if (factory(a->kind)) {
        if (blockedRally(*a,dest)) return "RALLY BLOCKED   /   CHOOSE OPEN GROUND";
        a->rally=dest; return nullptr;
    }
    if (dest==a->pos && a->next<0 && !append && !ore[dest]) { stop(*a); return nullptr; }
    auto* b=get(at(dest));
    // Hidden occupants cannot change the order, target id or feedback.
    if (b==a || (b && !seen(a->side,*b))) b=nullptr;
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
    if (b && b->side!=a->side) {
        if (allied(b->side,a->side)) return "ALLIED TARGET";
        if (a->kind==raider) {
            if (!capturable(*b)) return "CANNOT CAPTURE THIS TARGET";
        } else if (!a->def().range) return "UNARMED";
        if (!portable(a->kind) && b->range(a->pos)>a->def().range) return "OUT OF RANGE";
        return give(attack,b->id);
    }
    if (!portable(a->kind)) return "SELECT MOBILE UNIT";
    if (a->kind==bullpup) {
        if (b && b->kind==processor && b->operating()) {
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
// The place nearest to the goal that can be driven to, the goal itself if so.
int World::approach(int from,int goal,bool parking,const Apron* exit) const {
    std::vector<char> shut(tiles);
    for (int p=0;p<tiles;++p) shut[p]=char(rock[p]!=0);
    for (const auto& a:all) if (a.alive() && !portable(a.kind))
        for (int y=0;y<a.def().h;++y) for (int x=0;x<a.def().w;++x)
            if (const int q=offset(a.pos,x,y);valid(q)) shut[q]=1;
    // Parking exclusions apply to the endpoint only. A recruit may walk
    // through an exit, a friendly formation or an ore field on the way out.
    std::vector<char> occupied;
    if (parking) {
        occupied.resize(tiles);
        for (const auto& a:all) if (a.alive()) {
            if (portable(a.kind)) {
                occupied[a.pos]=1;
                if (valid(a.next)) occupied[a.next]=1;
                if (a.exitFrom>=0 && valid(a.goal)) occupied[a.goal]=1;
            }
            for (int q:apron(a.kind,a.pos,a.facing,true)) if (valid(q)) occupied[q]=1;
        }
    }
    const auto solid=shut;
    std::vector<int> open{from};
    shut[from]=1;
    int best=-1,score=std::numeric_limits<int>::max();
    for (std::size_t i=0;i<open.size();++i) {
        const int p=open[i];
        if (!parking || !occupied[p]) {
            // Use ore only when there is no reachable bare ground.
            // Default assembly should leave an outward step for the next
            // recruit. Prefer a nearby second rank; tight maps can still use
            // the first rank. An explicit player rally keeps its exact goal.
            const bool throat=exit && std::any_of(exit->begin(),exit->end(),[&](int q){return dist(p,q)==1;});
            const int n=dist(p,goal)+(throat?64:0)+(parking && ore[p]?width*width+height*height:0);
            if (!n) return p;
            if (n<score) { best=p; score=n; }
        }
        for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
            const int q=offset(p,x,y);
            // Corners cannot be cut.
            if (!valid(q) || shut[q]) continue;
            if (x && y && (solid[offset(p,x,0)] || solid[offset(p,0,y)])) continue;
            shut[q]=1; open.push_back(q);
        }
    }
    return best;
}
int World::docked(int id) const {
    const auto* plant=get(id);
    if (!plant || plant->kind!=processor) return 0;
    const int pad=offset(plant->pos,1,2);
    for (const auto& a:all) if (a.alive() && a.home==id && a.kind==bullpup &&
        a.action==haul && a.pos==pad && a.next<0) return a.id;
    return 0;
}

// Cost of a trip is the way there plus the way back to the processor.
// Crowded tiles and those another truck works on count as further away.
int World::findOre(const Actor& a) const {
    const int from=valid(a.patch)?a.patch:a.pos;
    const auto* plant=get(a.home);
    if (!plant || plant->kind!=processor) plant=get(first(a.side,processor));
    const int door=plant?offset(plant->pos,1,2):-1;
    auto reach=[](int p,int q){ return std::max(std::abs(col(p)-col(q)),std::abs(row(p)-row(q))); };
    std::vector<int> claims;
    std::vector<char> taken(tiles);
    for (const auto& b:all) if (b.alive()) {
        for (int y=0;y<b.def().h;++y) for (int x=0;x<b.def().w;++x)
            if (const int q=offset(b.pos,x,y);valid(q)) taken[q]=1;
        if (b.next>=0) taken[b.next]=1;
        if (b.id!=a.id && b.side==a.side && b.action==seek && valid(b.goal)) claims.push_back(b.goal);
    }
    for (bool wide:{false,true}) {
        int best=-1,cost=1<<30;
        for (int p=0;p<tiles;++p) if (ore[p] && (wide || reach(from,p)<=16) && known(a.side,p)) {
            int n=reach(from,p),open=0;
            if (door>=0) n+=reach(p,door);
            for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
                const int q=offset(p,x,y);
                if ((x || y) && valid(q) && !rock[q] && (!taken[q] || q==a.pos)) ++open;
            }
            if (!open) continue;
            if (open<3) n+=4;
            if (std::find(claims.begin(),claims.end(),p)!=claims.end()) n+=6;
            if (p==a.avoid) n+=40;
            if (n<cost) { cost=n; best=p; }
        }
        if (best>=0) return best;
    }
    return -1;
}
int World::findPlant(const Actor& a,int skip) const {
    int best=0,cost=1<<30;
    for (const auto& b:all) if (b.operating() && b.kind==processor && b.side==a.side) {
        const int door=offset(b.pos,1,2);
        int n=std::max(std::abs(col(door)-col(a.pos)),std::abs(row(door)-row(a.pos)));
        for (const auto& c:all) if (c.alive() && c.id!=a.id && c.home==b.id && c.kind==bullpup && c.action==haul) n+=8;
        if (b.id==a.home) n-=2;
        // Use the same terrain and no-corner-cutting reachability test as
        // ground orders. Atlas still chooses and reserves every actual leg.
        if (b.id!=skip && n<cost && approach(a.pos,door)==door) { cost=n; best=b.id; }
    }
    return best;
}
void World::gather(Actor& a) {
    if (a.cargo>90 && a.action==seek) { a.action=haul; a.home=0; }
    if (a.action==seek) {
        a.service=a.ticket=0;
        if (!valid(a.goal) || !ore[a.goal] || a.wait>=40) {
            if (a.wait>=40) a.avoid=a.goal;
            a.wait=0;
            a.goal=findOre(a);
            if (a.goal<0) {
                if (a.cargo) { a.action=haul; a.home=0; return; }
                // Nothing to do, but not on somebody's doorstep.
                for (const auto& b:all) if (b.operating() && b.kind==processor) {
                    const int pad=offset(b.pos,1,2);
                    if (!valid(pad) || span(a.pos,pad)>3) continue;
                    // Once on its way out it goes all the way.
                    if (a.next>=0 && a.bound!=pad && valid(a.bound) && span(a.bound,pad)<=4) { move(a,a.bound,0); return; }
                    if (span(a.pos,pad)>1) continue;
                    for (const auto& [x,y]:{std::pair{3,1},{-3,1},{2,2},{-2,2},{0,3},{4,0},{-4,0}})
                        if (const int out=offset(pad,x,y);valid(out) && fits(a.kind,out)) { move(a,out,0); return; }
                }
                return;
            }
            a.patch=a.goal;
        }
        if (a.next>=0) { a.timer=0; move(a,a.goal,1); return; }
        if (a.pos==a.goal) {
            for (int d:{-width,-width+1,1,width+1,width,width-1,-1,-width-1}) {
                const int edge=a.pos+d;
                if (valid(edge) && span(a.pos,edge)==1 && fits(bullpup,edge)) {
                    move(a,edge,0); return;
                }
            }
            ++a.wait; return;
        }
        if (span(a.pos,a.goal)>1) { a.timer=0; move(a,a.goal,1); return; }
        a.avoid=-1;
        const int face=facing16(a.pos,a.goal)/2;
        if (!a.timer && a.dir!=face) {
            // One eighth of a turn every other update, as the original.
            if (ticks%2) { a.oldDir=a.dir; a.dir=(a.dir+((face-a.dir+8)%8<=4?1:7))%8; }
            return;
        }
        if (++a.timer<8) return;
        a.timer=0; a.cargo+=10; ore[a.goal]-=10;
        if (a.cargo>90) { a.action=haul; a.home=0; }
        return;
    }
    auto* home=get(a.home);
    if (!home || home->side!=a.side || home->kind!=processor || !home->operating()) {
        a.ticket=a.service=0;
        // Throttle repeated searches when no pad is connected.
        if (!a.home && a.wait && ticks%25!=a.id%25) return;
        a.home=findPlant(a);
        a.wait=a.home?0:1;
        home=get(a.home);
        if (!home) return;
    }
    int pad=offset(home->pos,1,2);
    // A route may close after a truck has committed. Never interrupt service,
    // skip a working bay because storage is full, or re-ticket a waiting tail.
    if (a.next<0 && a.pos!=pad && a.wait>=100 && a.wait%50==0) {
        const bool blocked=approach(a.pos,pad)!=pad;
        const int next=blocked || !docked(home->id)?findPlant(a,home->id):0;
        if (blocked || next) {
            a.home=next; a.ticket=a.service=0; a.wait=next?0:1;
            if (!next) return;
            home=get(next);
            pad=offset(home->pos,1,2);
        }
    }
    if (a.next>=0 || a.pos!=pad) {
        a.service=0;
        // The queue stands back so a departing truck always has a way out.
        // Only its head comes up to the door, and drives in once the truck
        // inside is on its way.
        constexpr int apron=4,threshold=1;
        // With a ticket it keeps its place, even where the way in first leads
        // out again round whoever stands in between.
        if (!a.ticket && span(a.pos,pad)>apron) { move(a,pad,apron); return; }
        if (!a.ticket) a.ticket=nextTicket++;
        // The oldest ticket goes first.
        int first=0,oldest=0;
        for (const auto& b:all) if (b.alive() && b.home==a.home && b.action==haul)
            if (b.ticket && (!oldest || b.ticket<oldest)) { first=b.id; oldest=b.ticket; }
        if (first!=a.id) return;
        const auto* inside=get(at(pad));
        // Anybody but a truck at work is asked to leave the bay.
        if (inside && inside->side==a.side && inside->action==idle && inside->next<0) {
            for (const auto& [x,y]:{std::pair{-2,1},{2,1},{0,2},{-3,0},{3,0}})
                if (const int out=offset(pad,x,y);valid(out) && fits(inside->kind,out)) {
                    auto* b=get(inside->id);
                    b->action=travel; b->goal=out; break;
                }
        }
        if (!inside || inside->next>=0 || inside->id!=docked(a.home)) {
            move(a,pad,0);
            requests[&a-all.data()].visitor=true;
        }
        else if (span(a.pos,pad)>threshold) move(a,pad,threshold);
        return;
    }
    a.ticket=0;
    if (a.service<dockIn) { a.dir=a.oldDir=4; ++a.service; return; }
    if (!a.cargo) {
        if (a.service<dockIn+dockOut) { ++a.service; return; }
        // Empty trucks must vacate the bay even after the last seam runs
        // dry. Keep the berth booked until an Atlas leg can be requested.
        a.action=seek; a.service=0; a.goal=findOre(a);
        if (a.goal>=0) { a.patch=a.goal; move(a,a.goal,1); return; }
        for (int i:{-1,1,0}) {
            const int exit=offset(pad,i,i==0?1:0);
            if (fits(bullpup,exit)) { move(a,exit,0); break; }
        }
        return;
    }
    auto& s=team[a.side];
    const int room=grid(a.side).storage-s.credits;
    const int amount=std::min({room/oreValue,2,a.cargo});
    if (amount<=0) return;
    const int payment=amount*oreValue;
    s.credits+=payment; s.delivered+=payment; a.cargo-=amount; a.receipt=++receipts;
}
bool World::fireAt(int id,int dest) {
    auto* a=get(id);
    if (!a || !valid(dest) || !a->operating() || !a->def().period || a->kind==raider ||
        (!portable(a->kind) && span(a->pos,dest)>a->def().range)) return false;
    stop(*a);
    a->action=barrage; a->goal=dest;
    return true;
}

// Turrets and bodies come round one step per update before they can fire.
bool World::aim(Actor& a,int pos) {
    const int want=facing16(a.pos,pos);
    if (want<0) return true;
    if (turreted(a.kind)) {
        if (a.turret==want) return true;
        a.turret=(a.turret+((want-a.turret+16)%16<=8?1:15))%16;
        return false;
    }
    const int face=((want+1)/2)%8;
    if (a.dir==face) return true;
    a.oldDir=a.dir; a.dir=(a.dir+((face-a.dir+8)%8<=4?1:7))%8;
    return false;
}
void World::fire(Actor& a,int pos,const Actor* enemy) {
    const auto& gun=a.def();
    a.aim=pos;
    if (!gun.period || !powered(a)) return;
    if (a.next>=0) { if (turreted(a.kind)) aim(a,pos); return; }
    if (!aim(a,pos) || a.delay) return;
    a.flash=3; a.delay=gun.period;
    // Every shot flies. It lands on its target even after the shooter dies.
    const int flight=int(std::sqrt(double(dist(a.pos,pos)))*256)/velocity(a.kind)+1;
    for (int n=0;n<volleys(a.kind);++n) {
        const int at=ticks+n*cadence(a.kind);
        effects.push_back({a.kind,a.side,a.pos,pos,at,at+flight,at+flight+4,
            enemy?enemy->id:0,a.action==barrage?forced:shot,a.id});
    }
}
// What this weapon does per second against what is left of the target, plus
// what the target does back, doubled once we are nearly in its reach.
int World::score(const Actor& a,const Actor& b) const {
    auto rate=[](int from,int to){ return interval(from)?burstHit(from,to)*100/interval(from):0; };
    const int far=b.range(a.pos),mine=rate(a.kind,b.kind);
    if (!mine) return -10000-far;
    int threat=rate(b.kind,a.kind);
    if (far<=b.def().range+1) threat*=2;
    return mine*256/std::max(1,b.hp)+threat-far*4;
}
const Actor* World::acquire(const Actor& a,int from,int range,bool towers) const {
    const Actor* best=nullptr;
    int rank=0;
    for (const auto& e:all) if (e.alive() && !allied(e.side,a.side) && portable(e.kind) &&
        e.range(from)<=range && seen(a.side,e)) {
        const int n=score(a,e);
        if (!best || n>rank) { rank=n; best=&e; }
    }
    if (best || !towers) return best;
    for (const auto& e:all) if (e.ready() && !allied(e.side,a.side) && tower(e.kind) &&
        e.range(from)<=range && seen(a.side,e)) {
        const int n=-e.range(from);
        if (!best || n>rank) { rank=n; best=&e; }
    }
    return best;
}
// Being hit, or opening fire, calls idle allies within four tiles to help.
void World::alarm(Actor& a,int assailant) {
    const auto* foe=get(assailant);
    if (!foe || allied(foe->side,a.side)) return;
    auto answer=[&](Actor& b) {
        if (b.action!=idle || !portable(b.kind) || !b.def().period || b.kind==raider ||
            b.id==foe->id || !seen(b.side,*foe)) return;
        b.action=attack; b.target=foe->id; b.goal=-1;
    };
    answer(a);
    if (a.alarm && ticks-a.alarm<2) return;
    a.alarm=ticks;
    for (auto& b:all) if (b.alive() && b.id!=a.id && b.side==a.side && portable(b.kind) &&
        std::max(std::abs(col(b.pos)-col(a.pos)),std::abs(row(b.pos)-row(a.pos)))<=4) answer(b);
}

void World::impacts(Rules rules) {
    std::erase_if(effects,[&](auto& e){return e.end<=ticks;});
    // Everything that lands in an update does so at once.
    std::array<int,limit> damage{};
    std::array<int,limit> hostile{};
    std::array<int,limit> attacker{};
    for (auto& e:effects) if ((e.damage==shot || e.damage==forced) && e.due==ticks) {
        const int i=index(e.target?e.target:at(e.dest));
        if (i<0 || legacyProtection(all[i],rules) || (allied(all[i].side,e.side) && (e.damage!=forced || all[i].side!=e.side))) continue;
        if (all[i].side!=e.side) {
            hostile[i]=e.from?e.from:-1;
            attacker[i]=e.side; // The shooter may already be dead when its shell lands.
        }
        e.dest=all[i].pos;
        damage[i]+=hitOn(e.kind,all[i].kind)/volleys(e.kind);
    }
    for (int i=0;i<limit;++i) if (damage[i] && all[i].alive()) {
        auto& a=all[i];
        const int left=std::max(0,a.hp-damage[i]);
        if (left) {
            const bool sound=a.hp*2>=a.def().hp;
            a.hp=left;
            if (sound && a.damagedAppearance() && !portable(a.kind)) {
                signal(a,wounded);
                if (!effects.empty() && effects.back().damage==wounded) effects.back().end=ticks+wreck;
            }
            if (hostile[i]>0) alarm(a,hostile[i]);
        }
        else {
            if (hostile[i]>0) alarm(a,hostile[i]);
            ++team[a.side].lost;
            if (hostile[i]) ++team[attacker[i]].kills;
            effects.push_back({a.kind,a.side,a.pos,a.pos,ticks,ticks,
                               ticks+(a.kind<eagle?corpse:portable(a.kind)?20:wreck),0,0,0,rotatable(a.kind)?a.facing:-1});
            if (!portable(a.kind)) {
                // One to four marks, sized to fit the ground it stood on.
                unsigned roll=unsigned(a.id)*2654435761u^unsigned(ticks)*40503u;
                auto dice=[&](int n){ roll=roll*1664525u+1013904223u; return int((roll>>9)%unsigned(n)); };
                constexpr int wide[]{11,21,43,64},tall[]{11,21,21,64};
                for (int n=1+dice(4);n>0;--n) {
                    int size;
                    do size=dice(4); while (wide[size]>a.def().w*32 || tall[size]>a.def().h*32);
                    if (int(scars.size())>=scarMax) scars.erase(scars.begin());
                    scars.push_back({col(a.pos)*32+wide[size]/2+dice(a.def().w*32-wide[size]+1),
                                     row(a.pos)*32+tall[size]/2+dice(a.def().h*32-tall[size]+1),size});
                }
            }
            retire(a);
        }
    }
}

void World::act(Actor& a) {
    if (a.delay>0) --a.delay;
    if (a.flash>0) --a.flash;
    // A driver under way keeps asking for the same move. Once it no longer
    // does, or asks for another one, Atlas stops or turns it.
    if (a.next<0 && a.action==idle && a.def().period && portable(a.kind) && !a.delay && !fidget(a,ticks)) {
        const unsigned roll=(unsigned(a.id)*2654435761u^unsigned(ticks)*2246822519u)>>13;
        if (turreted(a.kind)) a.turret=(a.turret+(roll&1?1:15))%16;
        else if (a.kind<eagle && (roll&3)<2) { a.dir=(a.dir+(roll&1?1:7))%8; a.oldDir=a.dir; }
    }
    if (a.action==seek || a.action==haul) { gather(a); return; }
    auto* b=get(a.target);
    if ((a.action==travel || a.action==sweep) && a.wait>=40 && valid(a.goal)) {
        // Twelve seconds in a crowd this close to the place count as arrival.
        if (a.wait>=150 && a.next<0 && span(a.pos,a.goal)<=3) { a.onward(); return; }
        // Shut in by rock, or somebody built there. The closest it can get
        // has to do.
        if (a.wait%50==40 && a.next<0) if (const int near=approach(a.pos,a.goal);near!=a.goal) {
            if (near==a.pos) { a.onward(); return; }
            a.goal=near;
        }
    }
    if (a.action==travel) { move(a,a.goal,0); return; }
    if (a.action==settling) {
        if (a.next>=0 || a.pos!=a.goal) { if (canSettle(a.id,a.post)) move(a,a.goal,0); else stop(a); return; }
        const int site=a.post;
        if (!deploy(a.id,site)) stop(a);
        return;
    }
    if (a.action==defend || a.action==escort) {
        if (a.action==escort) {
            if (!b || b->side!=a.side) { stop(a); return; }
            a.goal=b->pos;
        }
        const int anchor=a.goal;
        const int reach=a.def().range;
        const Actor* threat=acquire(a,anchor,5,true);
        if (!threat) threat=acquire(a,a.pos,5,true);
        if (threat && span(a.pos,anchor)<=8) {
            if (threat->range(a.pos)<=reach) fire(a,threat->pos,threat);
            else move(a,threat->pos,reach,threat->id);
        } else if (b?b->range(a.pos)>2:span(a.pos,anchor)>1)
            move(a,anchor,1,a.target);
        return;
    }
    if (a.kind==raider && a.action==attack) {
        if (!b || !capturable(*b) || allied(b->side,a.side) || !seen(a.side,*b)) { a.onward(); return; }
        if (b->range(a.pos)>1) { move(a,b->pos,1,b->id); return; }
        retire(*b,true,a.side); a={}; return;
    }
    const auto& def=a.def();
    if (a.action==barrage) {
        if (span(a.pos,a.goal)>def.range) move(a,a.goal,def.range);
        else fire(a,a.goal,nullptr);
        return;
    }
    if (a.action==attack && (!b || allied(b->side,a.side) || !seen(a.side,*b))) { a.onward(); return; }
    if (!b && def.range && a.kind!=raider && a.action!=guarding && (!tower(a.kind) || powered(a))) {
        const auto* found=acquire(a,a.pos,def.range,a.action==sweep || a.action==patrol);
        if (tower(a.kind)) {
            // Stay on the current target until another is clearly better.
            const auto* held=get(a.lock);
            if (held && !allied(held->side,a.side) && portable(held->kind) && held->range(a.pos)<=def.range &&
                seen(a.side,*held) && found) {
                const int n=score(a,*held);
                if (score(a,*found)<=n+std::abs(n)/8+2) found=held;
            }
            a.lock=found?found->id:0;
        }
        if (found) b=get(found->id);
        if (b && portable(a.kind) && a.action==idle && !a.delay) alarm(a,b->id);
    }
    if (!b) { if (a.action==sweep || a.action==patrol) move(a,a.goal,0); return; }
    if (b->range(a.pos)>def.range) {
        if (portable(a.kind)) move(a,b->pos,def.range,b->id);
        else stop(a);
        return;
    }
    fire(a,b->pos,b);
}
// Mined fields come back to at most 60% and spread from what is left.
void World::regrow() {
    std::vector<int> grow;
    for (int p=0;p<tiles;++p) if (vein[p]) {
        const int cap=(vein[p]/10*6+9)/10*10;
        if (ore[p]>=cap || rock[p]) continue;
        const auto* a=get(at(p));
        if (a && !portable(a->kind)) continue;
        bool near=ore[p]>0;
        for (int y=-1;y<=1 && !near;++y) for (int x=-1;x<=1;++x) {
            const int q=offset(p,x,y);
            near=near || (valid(q) && ore[q]);
        }
        if (near) grow.push_back(p);
    }
    for (const auto& a:all) if (a.alive() && a.facing>=0 && factory(a.kind))
        for (int q:apron(a.kind,a.pos,a.facing)) std::erase(grow,q);
    for (int p:grow) ore[p]+=10;
}
void World::step(Rules rules) {
    if (ticks>=10000000) return;
    ++ticks;
    // [start, start + 50). Expire before commands, production, fire and
    // routing see this tick. The footprint and apron survive up to here.
    for (auto& a:all) if (a.transition && a.remaining(ticks)<=0) {
        if (a.selling()) completeSale(a);
        else { a.transition=0; a.legacyConnection=false; }
    }
    if (regrowth && ticks%(regrowth==1?1250:2500)==0) regrow();
    transit=0;
    for (auto& a:all) if (a.alive() && a.next>=0) {
        ++a.motion.elapsed;
        const bool through=a.next==a.goal && (((a.action==travel || a.action==sweep) && a.stops) || a.action==patrol);
        if (!a.motion.remaining()) {
            a.pos=a.next; a.next=-1; a.oldDir=a.dir;
            const auto c=atlas::centre(col(a.pos),row(a.pos));
            a.lean={a.to.x-c.x,a.to.y-c.y}; a.from=a.to=a.slip={}; a.bound=-1; a.within=0;
            if (through) a.onward();
        } else {
            const auto at=a.track();
            a.pos=cell(int(std::lround(at.x))/32,int(std::lround(at.y))/32);
            transit=std::max(transit,a.motion.remaining());
            // Round a waypoint without braking for it.
            if (through && a.motion.remaining()<=2*a.motion.exit+3) a.onward();
        }
    }
    reveal(rules);
    requests.resize(limit);
    const int before=serial;
    // Production has priority over orders issued by this tick's new arrivals.
    for (auto& a:all) if (a.operating() && !portable(a.kind)) produce(a,rules);
    for (auto& a:all) if (a.operating() && a.id<before && (portable(a.kind)||a.def().range)) {
        if (a.exitFrom>=0) {
            if (ticks-a.born<a.crossing()) continue;
            a.exitFrom=a.exitFacing=-1;
        }
        act(a);
    }
    // A turret leads the hull towards the destination.
    for (auto& a:all) if (a.alive() && a.next>=0 && turreted(a.kind))
        if (const int p=requests[&a-all.data()].goal;p>=0) aim(a,p);
    impacts(rules);
    route(requests,rules); requests.clear();
    for (auto& a:all) if (a.next<0) { a.motion={}; a.credit=0; }
    settle(rules);
}
World World::start(int preset) {
    World w;
    w.light.minutes=12;
    if (preset==2) return w;
    for (int s=0;s<2;++s) {
        auto tile=[s](int x,int y,int size=1) { return cell(s?width-size-x:x,s?y+42:y); };
        auto build=[&](int k,int x,int y){ return w.spawn(s,k,tile(x,y,spec[k].w)); };
        build(hq,3,9);
        if (preset==1) {
            for (int y:{1,4,13}) build(generator,1,y);
            // The processor's two loading rows end above the yard.
            build(processor,4,5); build(hrc,8,8); build(vts,4,13);
            build(warehouse,2,17);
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
    w.fog=preset==0?2:0;
    w.reveal(); w.settle();
    return w;
}
}
