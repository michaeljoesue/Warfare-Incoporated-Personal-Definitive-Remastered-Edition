#include "wi/basin.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace wi::basin {
namespace {
atlas::Point centreOf(int p) { return atlas::centre(col(p),row(p)); }
atlas::Point rest(const Actor& a) {
    const auto c=centreOf(a.pos);
    return {c.x+a.lean.x,c.y+a.lean.y};
}
// How far the time given to a leg at full speed would go beyond it.
int surplus(const Actor& a) {
    return (a.motion.duration-a.motion.entry-a.motion.exit)*a.def().speed-int(std::lround(atlas::length(a.from,a.to)*8));
}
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
    if (!fog || a.side==side || visible(side,a.pos)) return true;
    for (int y=0;y<a.def().h;++y) for (int x=0;x<a.def().w;++x)
        if (visible(side,offset(a.pos,x,y))) return true;
    return false;
}
void World::reveal() {
    for (auto& v:sight) v&=3;
    // The original stencils: nine tiles across for units, eleven for
    // buildings. Terrain does not block them.
    static constexpr int unit[]{2,3,4,4,4,4,4,3,2},building[]{2,4,4,5,5,5,5,5,4,4,2};
    for (const auto& a:all) if (a.alive() && (a.ready() || portable(a.kind))) {
        const bool large=!portable(a.kind);
        const int r=large?5:4,p=a.pos;
        const int x=col(p)+a.def().w/2,y=row(p)+a.def().h/2;
        for (int j=-r;j<=r;++j) {
            const int half=large?building[j+r]:unit[j+r];
            for (int i=-half;i<=half;++i) if (const int k=cell(x+i,y+j);k>=0) sight[k]|=5<<a.side;
        }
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
    constexpr int body=10;
    const int x=col(p)*32,y=row(p)*32;
    for (const auto& a:all) if (a.alive() && a.id!=ignore && (a.next>=0 || a.lean!=atlas::Point{})) {
        const auto s=a.next>=0?a.from:rest(a),e=a.next>=0?a.to:s;
        if (std::min(s.x,e.x)-body<x+32 && std::max(s.x,e.x)+body>x &&
            std::min(s.y,e.y)-body<y+32 && std::max(s.y,e.y)+body>y) return true;
    }
    return false;
}

bool World::safe() const {
    auto map=ground(*this);
    std::vector<atlas::Body> bodies;
    for (const auto& a:all) if (a.alive() && portable(a.kind)) {
        const auto start=a.next<0?rest(a):a.from,end=a.next<0?start:a.to;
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
    bool busy=std::any_of(intents.begin(),intents.end(),[](const auto& r){return r.goal>=0;});
    for (const auto& a:all) busy=busy || (a.alive() && (a.next>=0?a.bound>=0:a.lean!=atlas::Point{}));
    if (!busy) {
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
        fleet.enlist(a.next>=0?a.from:rest(a),body(a.kind));
        auto r=intents[&a-all.data()];
        if (a.id==escape.member) retreat={int(units.size()),escape.path};
        r.waited=a.wait; r.team=a.side; r.tiles=true;
        r.speed=a.def().speed; r.carry=a.credit;
        r.heading=a.motion.duration?a.dir:-1;
        r.press=r.goal>=0?a.press:0;
        r.nimble=true; r.from=r.to=a.next>=0?a.from:rest(a);
        // Parked units and trucks queuing for a bay step aside on request.
        r.soft=r.goal<0 && a.next<0 && (a.action==idle ||
            (a.action==haul && a.ticket && !a.service));
        r.waypoint=a.stops>0 || a.action==patrol;
        if (a.next>=0) {
            r.committed=a.next; r.motion=a.motion; r.to=a.to;
            // Should the leg be replaced now, it starts from a whole pixel.
            const auto p=a.track();
            const double gained=((std::lround(p.x)-p.x)*(a.to.x-a.from.x)+(std::lround(p.y)-p.y)*(a.to.y-a.from.y))/
                atlas::length(a.from,a.to)*8;
            r.carry=std::clamp(a.credit-int(std::lround((1-a.motion.fraction())*surplus(a)+gained)),0,a.def().speed-1);
            r.turned=r.goal!=a.bound || (r.goal>=0 && r.reach!=a.within);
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
        if (a.next<0 || batch[i].goal>=0) a.press=fleet.pressure(i);
        if ((a.next>=0 && !fleet.renewed(i)) || (batch[i].goal<0 && !b.moving())) continue;
        if (!b.moving()) {
            if (fleet.parked(i) && (a.action==travel || a.action==sweep || a.action==patrol)) {
                a.wait=0;
                if (!pending[a.side*tiles+a.goal]) a.onward();
            } else a.wait=std::min(10000000,a.wait+1);
            continue;
        }
        const auto shown=a.place();
        a.slip={std::clamp(int(std::lround((shown.x-b.start.x)*256)),-512,512),
                std::clamp(int(std::lround((shown.y-b.start.y)*256)),-512,512)};
        a.pos=cell(b.start.x/32,b.start.y/32); a.next=cell(b.end.x/32,b.end.y/32);
        a.from=b.start; a.to=b.end; a.lean={}; a.bound=batch[i].goal; a.within=batch[i].reach;
        a.motion=b.motion;
        // Carry only sub-tick rounding. Queuing behind a slower leader
        // must never build up a burst of free movement.
        a.credit=std::clamp(batch[i].carry+surplus(a),0,a.def().speed-1);
        a.oldDir=a.dir;
        // Eight drawn bearings. Near the edge between two, keep the one shown.
        const double eighths=b.turn*4/std::numbers::pi;
        if (std::abs(std::remainder(eighths-(a.dir-2),8.))>.65) a.dir=(10+int(std::lround(eighths)))%8;
        a.wait=0;
        ++legs; transit=std::max(transit,a.motion.duration);
    }
}
}
