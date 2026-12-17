#include "wi/basin.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace wi::basin {
namespace {
atlas::Point centreOf(int p) { return atlas::centre(col(p),row(p)); }
atlas::Terrain ground(const World& world) {
    std::vector<std::string> rows(height,std::string(width,'.'));
    for (int k=0;k<tiles;++k) if (world.rock[k]) rows[row(k)][col(k)]='#';
    for (const auto& a:world.all) if (a.alive() && !portable(a.kind))
        for (int j=0;j<a.def().h;++j) for (int i=0;i<a.def().w;++i)
            rows[row(a.pos)+j][col(a.pos)+i]='#';
    return atlas::Terrain(std::move(rows));
}
}

bool World::seen(int side,const Actor& a) const {
    if (!fog || a.side==side || visible(side,a.location())) return true;
    for (int y=0;y<a.def().h;++y) for (int x=0;x<a.def().w;++x)
        if (visible(side,offset(a.pos,x,y))) return true;
    return false;
}
void World::reveal() {
    for (auto& v:sight) v&=3;
    std::vector<std::string> rows(height,std::string(width,'.'));
    for (int i=0;i<tiles;++i) if (rock[i]) rows[row(i)][col(i)]='#';
    atlas::Terrain map(std::move(rows));
    for (const auto& a:all) if (a.alive()) {
        const int p=a.location();
        const int radius=!a.ready()?2:a.kind==radar && powered(a)?12:
            a.kind==scout?9:a.kind==wall?2:std::max(6,a.def().range+2);
        const Cell origin{col(p)+a.def().w/2,row(p)+a.def().h/2};
        watch::reveal(origin,radius,width,height,[&](Cell u,Cell v,int r){
            const auto start=atlas::centre(u.x,u.y),end=atlas::centre(v.x,v.y);
            return atlas::separation(start,end)<=atlas::square(r*32) &&
                (rock[cell(v.x,v.y)] || map.clear(start,end,1));
        },[&](int k){sight[k]|=5<<a.side;});
    }
}
void World::settle() {
    if (result) return;
    int live=0;
    for (const auto& a:all) if (a.ready() && (a.kind==hq || a.kind==dominion)) live|=1<<a.side;
    bases|=live;
    if (bases!=3 || live==3 || !ticks) return;
    // Use Watch's post-combat rule priority. Simultaneous losses draw.
    static const watch::Operation duel{65,{1,1,0},1,0,false,true,0,0,{
        {1,watch::When::destroyed,watch::Effect::defeat,0,0,100},
        {2,watch::When::cleared,watch::Effect::victory,0,0,10}}};
    watch::Script script;
    const auto events=script.run(duel,{0,0,false,!(live&1),!(live&2)},ticks,true);
    if (events.count) result=int(copper::basesLeft((live&1)!=0,(live&2)!=0));
}

atlas::Kind World::body(int k) {
    if (k<eagle) return atlas::Kind::infantry;
    if (k==bullpup) return atlas::Kind::miner;
    if (k==eagle || k==hydra) return atlas::Kind::light;
    return atlas::Kind::heavy;
}

bool World::protectedCell(int p,int ignore) const {
    if (!transit) return false;
    for (const auto& a:all) if (a.alive() && a.id!=ignore && a.next>=0 &&
        col(p)>=std::min(col(a.pos),col(a.next)) && col(p)<=std::max(col(a.pos),col(a.next)) &&
        row(p)>=std::min(row(a.pos),row(a.next)) && row(p)<=std::max(row(a.pos),row(a.next)))
        return true;
    return false;
}

bool World::safe() const {
    auto map=ground(*this);
    std::vector<atlas::Body> bodies;
    for (const auto& a:all) if (a.alive() && portable(a.kind)) {
        auto start=centreOf(a.pos),end=a.next<0?start:centreOf(a.next);
        atlas::Body car{start,end,body(a.kind),0};
        car.motion=a.motion;
        if (!map.clear(start,end,car.radius())) return false;
        if (a.next>=0 && (a.motion.remaining()<=0 || a.motion.remaining()>transit || start==end ||
            atlas::separation(start,end)>atlas::square(32*car.range()))) return false;
        for (const auto& b:bodies) if (!atlas::safePair(car,b)) return false;
        bodies.push_back(car);
    }
    return true;
}

void World::route(const std::vector<atlas::Request>& intents) {
    if (std::none_of(intents.begin(),intents.end(),[](auto r){return r.goal>=0;})) {
        if (!transit) escape={};
        return;
    }
    atlas::Fleet fleet(ground(*this));
    std::vector<Actor*> units;
    std::vector<atlas::Request> batch;
    // Pullouts persist by serial, never by a roster index which may be
    // reused when a vehicle dies or changes teams while passing.
    atlas::Pullout retreat;
    for (auto& a:all) if (a.alive() && portable(a.kind)) {
        if (!fleet.add(col(a.pos),row(a.pos),body(a.kind))) throw std::logic_error("Invalid roster");
        auto r=intents[&a-all.data()];
        if (a.id==escape.member) retreat={int(units.size()),escape.path};
        r.waited=a.wait; r.team=a.side;
        r.speed=a.def().speed; r.carry=a.credit;
        r.heading=a.motion.duration?a.dir:-1;
        r.waypoint=a.stops>0;
        if (a.next>=0) {
            r.committed=a.next; r.motion=a.motion;
            if (a.action==travel || a.action==sweep) r.goal=a.goal;
        }
        units.push_back(&a); batch.push_back(r);
    }
    fleet.dispatch(batch,retreat);
    escape=retreat.member<0?atlas::Pullout{}:
        atlas::Pullout{units[retreat.member]->id,std::move(retreat.path)};
    following+=fleet.metrics().follows;
    yields+=fleet.metrics().yields;
    // Settled front ranks must stay in the formation while Atlas shifts
    // vacancies through them. Turning them into idle walls can seal the
    // last unclaimed bay. Release the order atomically per destination.
    std::vector<bool> pending(2*tiles);
    for (int i=0;i<int(units.size());++i)
        if (batch[i].goal>=0 && !batch[i].reach && !fleet.parked(i))
            pending[batch[i].team*tiles+batch[i].goal]=true;
    for (int i=0;i<int(units.size());++i) {
        auto& a=*units[i];
        const auto& b=fleet.units()[i];
        if (a.next>=0 || batch[i].goal<0) continue;
        if (!b.moving()) {
            if (fleet.parked(i) && (a.action==travel || a.action==sweep)) {
                a.wait=0;
                if (!pending[a.side*tiles+a.goal]) {
                    if (a.stops) {
                        a.goal=a.route[0];
                        for (int j=1;j<a.stops;++j) a.route[j-1]=a.route[j];
                        a.route[--a.stops]=0;
                    } else { a.action=idle; a.goal=-1; }
                }
            } else a.wait=std::min(10000000,a.wait+1);
            continue;
        }
        a.next=cell(b.end.x/32,b.end.y/32);
        a.motion=b.motion;
        const int cruise=a.motion.duration-a.motion.entry-a.motion.exit;
        const int distance=int(std::lround(atlas::length(b.start,b.end)*8));
        // Carry only sub-tick rounding. Queuing behind a slower leader
        // must never build up a burst of free movement.
        a.credit=std::clamp(a.credit+cruise*a.def().speed-distance,0,a.def().speed-1);
        a.oldDir=a.dir;
        a.dir=(10+int(std::lround(b.turn*4/std::numbers::pi)))%8;
        a.wait=0;
        ++legs; transit=std::max(transit,a.motion.duration);
    }
}
}
