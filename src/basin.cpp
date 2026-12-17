#include "wi/basin.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace wi::basin {
namespace {
constexpr int dx[]{0,1,1,1,0,-1,-1,-1},dy[]{-1,-1,0,1,1,1,0,-1};
constexpr int sq(int v) { return v*v; }
int dist(int a,int b) { return sq(col(a)-col(b))+sq(row(a)-row(b)); }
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
    a.action=idle; a.target=0; a.goal=-1; a.timer=0; a.wait=0; a.stops=0;
}
void finish(Actor& a) {
    for (int i=1;i<a.n;++i) a.queue[i-1]=a.queue[i];
    if (a.n) a.queue[--a.n]=0;
    a.site=a.paid=a.work=0;
}
}
bool Actor::covers(int p) const {
    const int x=col(p)-col(pos),y=row(p)-row(pos);
    return x>=0 && y>=0 && x<def().w && y<def().h;
}
int Actor::distance(int p) const {
    const int x=col(pos),y=row(pos);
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
        return (a.action==attack || first(a.side,radar)) && !grid(a.side).brownout();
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
        for (const auto& a:all) if (a.alive() && a.id!=ignore) {
            if (a.covers(q) || a.next==q) return false;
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
        a={}; a.id=serial++; a.kind=k; a.side=side; a.pos=pos; a.hp=spec[k].hp; a.dir=side?6:2;
        return a.id;
    }
    return 0;
}
bool World::paint(int p,int amount) {
    if (!valid(p) || amount< -1 || amount>50 || amount%10>0 || at(p)) return false;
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
    return nullptr;
}
bool World::cancel(int id) {
    auto* a=get(id);
    if (!a || !a->n) return false;
    if (a->n>1) { a->queue[--a->n]=0; return true; }
    auto& s=team[a->side];
    s.credits+=a->paid; s.spent-=a->paid;
    if (auto* site=get(a->site)) *site={};
    finish(*a);
    return true;
}
void World::retire(Actor& a,bool take,int owner) {
    const int prev=a.side;
    if (a.builder) if (auto* b=get(a.builder)) finish(*b);
    if (auto* b=get(a.site)) *b={};
    if (a.ready() && capacity(a.kind)) {
        const int share=team[prev].credits/std::max(1,grid(prev).depots);
        team[prev].credits-=share;
        if (take) team[owner].credits+=share;
    }
    int dock=0;
    if (a.kind==processor && take) for (const auto& b:all) if (b.alive() && b.home==a.id &&
        b.action==haul && a.distance(b.pos)<=1 && (!dock || b.id<dock)) dock=b.id;
    if (a.kind==processor) for (auto& b:all) if (b.alive() && b.home==a.id) {
        if (b.id==dock) b.side=owner;
        b.home=0;
    }
    if (take) {
        a.side=owner; a.repair=a.n=a.paid=a.work=a.site=a.freeMiner=0;
        a.queue={}; a.rally=-1; stop(a);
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
    retire(*a); team[side].credits+=refund;
    return true;
}
bool World::deploy(int id) {
    auto* a=get(id);
    if (!a || a->kind!=dominion || a->next>=0) return false;
    const int p=cell(std::clamp(col(a->pos)-1,0,width-3),std::clamp(row(a->pos)-1,0,height-2));
    if (!fits(hq,p,id)) return false;
    const int side=a->side;
    const int health=std::max(1,a->hp*spec[hq].hp/a->def().hp);
    *a={}; a->id=id; a->side=side; a->kind=hq; a->pos=p; a->hp=health;
    return true;
}
int World::release(Actor& a,int k) {
    for (int i:{1,0,2}) {
        const int id=spawn(a.side,k,offset(a.pos,i,a.def().h));
        if (!id) continue;
        auto* b=get(id);
        if (k==bullpup) { b->action=seek; if (a.kind==processor) b->home=a.id; }
        if (valid(a.rally)) direct(id,a.rally);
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
        const int payment=k>=count?std::min(cost(k),3*(a.work+1)):cost(k)*(a.work+1)/time;
        if (s.credits<payment-a.paid) return;
        s.credits-=payment-a.paid; s.spent+=payment-a.paid;
        if (site) {
            const int delta=site->def().hp*(a.work+1)/time-site->def().hp*a.work/time;
            site->hp=std::min(site->hp+delta,site->def().hp);
        }
        a.paid=payment;
        if (++a.work<time) return;
    }
    if (site) {
        site->builder=0;
        if (k==processor && !release(*site,bullpup)) site->freeMiner=1;
    } else if (k>=count) s.tech|=1<<(k-count);
    else if (!release(a,k)) return;
    finish(a);
}

const char* World::direct(int id,int dest,bool append,bool attackMove) {
    auto* a=get(id);
    if (!a || !a->ready() || !valid(dest) || rock[dest]) return "INVALID ORDER";
    if (factory(a->kind)) { a->rally=dest; return nullptr; }
    if (dest==a->pos && a->next<0 && !append && !ore[dest]) { stop(*a); return nullptr; }
    auto* b=get(at(dest));
    if (b==a) b=nullptr;
    if (b && b->side!=a->side && b->kind!=replicator) {
        if (a->kind==raider) {
            if (!capturable(*b)) return "CANNOT CAPTURE THIS TARGET";
        } else if (!a->def().range) return "UNARMED";
        if (!portable(a->kind) && b->distance(a->pos)>sq(a->def().range)) return "OUT OF RANGE";
        stop(*a); a->action=attack; a->target=b->id; return nullptr;
    }
    if (!portable(a->kind)) return "SELECT MOBILE UNIT";
    if (b && b->kind==replicator) {
        stop(*a); a->action=duplicate; a->target=b->id; return nullptr;
    }
    if (a->kind==bullpup) {
        if (b && b->kind==processor && b->ready()) {
            stop(*a); a->home=b->id; a->action=a->cargo?haul:seek; return nullptr;
        }
        if (ore[dest]) { stop(*a); a->goal=dest; a->action=seek; return nullptr; }
    }
    if (b && !portable(b->kind)) return "OCCUPIED";
    if (append && (a->action==travel || a->action==sweep)) {
        if (a->stops>=6) return "ROUTE FULL";
        a->route[a->stops++]=dest; return nullptr;
    }
    stop(*a); a->action=attackMove?sweep:travel; a->goal=dest;
    return nullptr;
}
// Find a free perimeter cell with a legal first edge. Both ends stay
// reserved while a unit traverses the edge, including while turning.
void World::move(Actor& a,int to,int range,int object) {
    if (!valid(to)) return;
    if (a.wait>0 && a.wait%5) { ++a.wait; return; }
    std::array<bool,tiles> closed{};
    for (int p=0;p<tiles;++p) closed[p]=rock[p]!=0;
    for (const auto& b:all) if (b.alive() && b.id!=a.id) {
        for (int y=0;y<b.def().h;++y) for (int x=0;x<b.def().w;++x) closed[offset(b.pos,x,y)]=true;
        if (b.next>=0) closed[b.next]=true;
    }
    const Actor* target=get(object);
    auto distance=[&](int p){ return target?target->distance(p):dist(p,to); };
    std::array<int,tiles> todo{},firstDir{};
    todo[0]=a.pos; closed[a.pos]=true;
    int tail=1,dir=-1,nearest=distance(a.pos);
    for (int n=0;n<tail && nearest>range*range;++n) {
        const int p=todo[n];
        for (int j=0;j<8;++j) {
            const int d=(j*2+j/4)%8,q=offset(p,dx[d],dy[d]);
            if (q<0 || closed[q]) continue;
            if ((d&1) && (closed[offset(p,dx[d],0)] || closed[offset(p,0,dy[d])])) continue;
            closed[q]=true;
            firstDir[q]=n?firstDir[p]:d;
            todo[tail++]=q;
            const int r=distance(q);
            if (r<nearest) { nearest=r; dir=firstDir[q]; }
            if (r<=range*range) break;
        }
    }
    if (dir<0) { ++a.wait; return; }
    a.wait=0;
    const int turn=(dir-a.dir+8)%8;
    if (turn) { a.dir=(a.dir+(turn<=4?1:7))%8; return; }
    a.next=offset(a.pos,dx[dir],dy[dir]); a.progress=0;
}
void World::gather(Actor& a) {
    if (a.action==seek && a.cargo==100) a.action=haul;
    if (a.action==seek) {
        if (!valid(a.goal) || !ore[a.goal] || a.wait>=40) {
            const int skip=a.wait>=40?a.goal:-1;
            a.wait=0; a.goal=-1;
            int best=100000;
            for (int p=0;p<tiles;++p) if (ore[p] && p!=skip) {
                int d=dist(a.pos,p);
                for (const auto& b:all) if (b.alive() && b.id!=a.id && b.action==seek && b.goal==p) d+=30;
                if (d<best) { a.goal=p; best=d; }
            }
            if (a.goal<0) {
                if (a.cargo) a.action=haul;
                return;
            }
        }
        if (dist(a.pos,a.goal)>2) { move(a,a.goal,1); return; }
        if (++a.timer<7) return;
        a.timer=0; a.cargo+=10; ore[a.goal]-=10;
        if (a.cargo>=100) { a.action=haul; a.goal=-1; }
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
        if (!home) { a.home=0; return; }
        a.home=home->id; a.wait=0;
    }
    if (home->distance(a.pos)>1) { move(a,home->pos,1,a.home); return; }
    // A processor has a single service lane. Waiting miners yield by serial.
    for (const auto& b:all) if (b.alive() && b.action==haul && b.home==a.home && b.id<a.id &&
        home->distance(b.pos)<=1) return;
    auto& s=team[a.side];
    const int room=grid(a.side).storage-s.credits;
    if (room<=0) return;
    const int amount=std::min(2,a.cargo),payment=std::min(room,10*amount);
    a.cargo-=amount; s.credits+=payment; s.delivered+=payment;
    if (!a.cargo) { a.action=seek; a.goal=-1; }
}
void World::act(Actor& a) {
    if (a.delay>0) --a.delay;
    if (a.flash>0) --a.flash;
    if (a.next>=0) {
        a.progress+=a.def().speed;
        if (a.progress>=((a.dir&1)?362:256)) {
            a.pos=a.next; a.next=-1; a.progress=0;
        }
        return;
    }
    if (a.action==seek || a.action==haul) { gather(a); return; }
    auto* b=get(a.target);
    if (a.action==duplicate) {
        if (!b || b->kind!=replicator) { stop(a); return; }
        const int entry=offset(b->pos,2,-1),out=offset(b->pos,1,4),copy=offset(b->pos,3,4);
        if (!valid(entry) || !valid(out) || !valid(copy)) { stop(a); return; }
        if (a.pos!=entry) { move(a,entry,0); return; }
        const int fee=a.def().price/3;
        auto& s=team[a.side];
        if (!b->enabled || s.credits<fee || !fits(a.kind,out) || !fits(a.kind,copy)) return;
        const int twin=spawn(a.side,a.kind,copy);
        if (!twin) return;
        s.credits-=fee; s.spent+=fee; get(twin)->hp=a.hp;
        a.pos=out; a.cargo=0; stop(a); return;
    }
    if (a.action==travel || a.action==sweep) {
        if (a.pos==a.goal) {
            if (!a.stops) stop(a);
            else {
                a.goal=a.route[0];
                for (int j=1;j<a.stops;++j) a.route[j-1]=a.route[j];
                a.route[--a.stops]=0;
            }
        }
        if (a.action==travel) { move(a,a.goal,0); return; }
    }
    if (a.kind==raider && a.action==attack) {
        if (!b || !capturable(*b) || b->side==a.side) { stop(a); return; }
        if (b->distance(a.pos)>1) { move(a,b->pos,1,b->id); return; }
        retire(*b,true,a.side); a={}; return;
    }
    const auto& def=a.def();
    if (a.action==attack && (!b || b->side==a.side)) { stop(a); b=nullptr; }
    if (!b && def.range && a.kind!=raider && a.action!=guarding &&
        ((a.kind!=gatling && a.kind!=rocket) || powered(a))) {
        int best=100000;
        for (auto& e:all) if (e.alive() && e.side!=a.side && e.kind!=wall && e.kind!=replicator) {
            const int d=e.distance(a.pos);
            const int score=d+(portable(e.kind)?0:100);
            if (d<=sq(def.range) && score<best) { best=score; b=&e; }
        }
    }
    if (!b) { if (a.action==sweep) move(a,a.goal,0); return; }
    if (b->distance(a.pos)>sq(def.range)) {
        if (portable(a.kind)) move(a,b->pos,def.range,b->id);
        else stop(a);
        return;
    }
    if (a.delay || !def.period || !powered(a)) return;
    a.aim=b->pos; a.flash=3; a.delay=def.period;
    const int damage=b->kind<eagle?def.infantry:portable(b->kind)?def.vehicle:def.building;
    if (b->hp<=damage) retire(*b); else b->hp-=damage;
}
void World::step() {
    if (ticks>=10000000) return;
    ++ticks;
    if (regrowth && ticks%(regrowth==1?1250:2500)==0)
        for (int p=0;p<tiles;++p) if (ore[p]<vein[p] && !rock[p] && !at(p)) ore[p]+=10;
    const int before=serial;
    for (auto& a:all) if (a.ready() && !portable(a.kind)) produce(a);
    for (auto& a:all) if (a.ready() && a.id<before && (portable(a.kind)||a.def().range)) act(a);
}
World World::start(int preset) {
    World w;
    if (preset==2) return w;
    for (int s=0;s<2;++s) {
        const int x=s?26:3;
        w.spawn(s,hq,cell(x,9));
        for (int j=0;j<3;++j) for (int i=0;i<5;++i) {
            w.paint(cell((s?21:6)+i,2+j),50);
            w.paint(cell((s?21:6)+i,17+j),50);
        }
        if (preset==1) {
            for (int y:{1,4,13}) w.spawn(s,generator,cell(s?29:1,y));
            w.spawn(s,processor,cell(s?25:4,6));
            w.spawn(s,hrc,cell(s?21:8,8));
            w.spawn(s,vts,cell(s?25:4,12));
            w.spawn(s,lab,cell(s?21:9,12));
            w.spawn(s,radar,cell(s?21:9,5));
            w.spawn(s,warehouse,cell(s?28:2,17));
            w.spawn(s,broadsword,cell(s?19:12,9));
            const int id=w.spawn(s,bullpup,cell(x+1,8));
            if (auto* a=w.get(id)) a->action=seek;
            w.team[s].credits=4500;
        }
    }
    for (int y:{0,1,2,7,14,19,20,21}) {
        w.paint(cell(15,y),-1); w.paint(cell(16,y),-1);
    }
    if (preset==1) w.spawn(0,replicator,cell(14,9));
    return w;
}
}
