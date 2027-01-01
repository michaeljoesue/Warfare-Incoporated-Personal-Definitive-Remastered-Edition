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
void World::reveal(Rules rules) {
    for (auto& v:sight) v&=sideMask();
    int vision[maxSides]{};
    for (int i=0;i<sides();++i) for (int j=0;j<sides();++j)
        if (allied(i,j)) vision[i]|=sightBits(j);
    // The original stencils: nine tiles across for units, eleven for
    // buildings. Terrain does not block them.
    static constexpr int unit[]{2,3,4,4,4,4,4,3,2},building[]{2,4,4,5,5,5,5,5,4,4,2};
    for (const auto& a:all) if (a.alive() && (a.ready() || portable(a.kind))) {
        const bool large=!portable(a.kind);
        const int r=large?5:4,p=a.pos,w=a.def().w,h=a.def().h;
        // An even side has two middle tiles. Both centre the stencil, so a
        // building sees as far to the west as to the east.
        const int extra=rules>=Rules::vision?1:0;
        for (int x=col(p)+(w-extra)/2;x<=col(p)+w/2;++x) for (int y=row(p)+(h-extra)/2;y<=row(p)+h/2;++y)
            for (int j=-r;j<=r;++j) {
                const int half=large?building[j+r]:unit[j+r];
                for (int i=-half;i<=half;++i) if (const int k=cell(x+i,y+j);k>=0) sight[k]|=vision[a.side];
            }
    }
}
void World::settle(Rules rules) {
    if (result) return;
    int live=0;
    for (const auto& a:all) if (a.ready() && (a.kind==hq || a.kind==dominion)) live|=1<<a.side;
    bases|=live;
    if (bases!=sideMask() || live==bases || !ticks) return;
    if (sides()>2) {
        // A captured yard counts for its new owner. A deployed or mobile
        // reserve HQ keeps a side in play. Resolve all losses together.
        const int lost=bases & ~live & ~eliminated;
        if (lost) {
            eliminated|=lost;
            for (auto& a:all) if (a.alive() && (lost&(1<<a.side))) retire(a);
            reveal(rules);
        }
        int friends=0;
        for (int i=0;i<sides();++i) if (allied(0,i)) friends|=1<<i;
        if (!live) result=3;
        else if (!(live&friends)) result=2;
        else if (!(live&~friends)) result=1;
        return;
    }
    // One for the west, two for the east. Simultaneous losses draw.
    result=live?live:3;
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

void World::route(const std::vector<atlas::Request>& intents,Rules rules) {
    bool busy=std::any_of(intents.begin(),intents.end(),[](const auto& r){return r.goal>=0;});
    for (const auto& a:all) busy=busy || (a.alive() && (a.next>=0?a.bound>=0:a.lean!=atlas::Point{}));
    if (!busy) {
        if (!transit) escape={};
        return;
    }
    atlas::Fleet fleet(ground(*this));
    // Trucks and new units come and go here.
    for (const auto& a:all) if (a.ready() && exitRows(a.kind))
        for (int p:apron(a.kind,a.pos,a.facing,true)) if (valid(p)) fleet.keepClear(col(p),row(p));
    std::vector<Actor*> units;
    std::vector<atlas::Request> batch;
    // Pullouts persist by serial, never by a roster index which may be
    // reused when a vehicle dies or changes teams while passing.
    atlas::Pullout retreat;
    for (auto& a:all) if (a.alive() && portable(a.kind)) {
        fleet.enlist(a.next>=0?a.from:rest(a),body(a.kind));
        auto r=intents[&a-all.data()];
        if (a.id==escape.member) retreat={int(units.size()),escape.path};
        r.waited=a.wait; r.team=a.side;
        r.speed=a.def().speed; r.carry=a.credit;
        r.press=r.goal>=0?a.press:0;
        // Parked units, trucks queuing for a bay and those without a field to
        // go to step aside on request.
        r.soft=a.exitFrom<0 && r.goal<0 && a.next<0 && (a.action==idle ||
            (a.action==haul && a.ticket && !a.service) || (a.action==seek && a.goal<0));
        if (rules>=Rules::isolatedSites && a.action==seek && !a.timer && a.next<0 && a.exitFrom<0) {
            // A truck standing ON its seam has to step off before it can
            // gather. If boxed in, allow Atlas to move the vacancy through
            // this truck. A working or unloading truck stays put.
            if (r.goal<0 && a.wait>0 && a.pos==a.goal) r.soft=true;
            r.seekingOre=r.goal>=0 && r.reach==1 && a.wait>0;
        }
        r.waypoint=a.stops>0 || a.action==patrol;
        if (a.next>=0) {
            r.motion=a.motion; r.to=a.to;
            // Should the leg be replaced now, it starts from a whole pixel.
            const auto p=a.track();
            const double gained=((std::lround(p.x)-p.x)*(a.to.x-a.from.x)+(std::lround(p.y)-p.y)*(a.to.y-a.from.y))/
                atlas::length(a.from,a.to)*8;
            r.carry=std::clamp(a.credit-int(std::lround((1-a.motion.fraction())*surplus(a)+gained)),0,a.def().speed-1);
            r.turned=r.goal!=a.bound || (r.goal>=0 && r.reach!=a.within);
        }
        units.push_back(&a); batch.push_back(r);
    }
    using Policy=atlas::Fleet::Queues;
    fleet.dispatch(batch,retreat,rules<Rules::queues?Policy::original:
                                  rules<Rules::flow?Policy::priority:Policy::flow,rock);
    escape=retreat.member<0?atlas::Pullout{}:
        atlas::Pullout{units[retreat.member]->id,std::move(retreat.path)};
    following+=fleet.follows;
    yields+=fleet.yields;
    // Settled front ranks must stay in the formation while Atlas shifts
    // vacancies through them. Turning them into idle walls can seal the
    // last unclaimed bay. Release the order atomically per destination.
    std::vector<bool> pending(sides()*tiles);
    for (int i=0;i<int(units.size());++i)
        if (batch[i].goal>=0 && !batch[i].reach && !batch[i].visitor && !fleet.parked(i))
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
        const double eighths=std::atan2(double(b.end.y-b.start.y),double(b.end.x-b.start.x))*4/std::numbers::pi;
        if (std::abs(std::remainder(eighths-(a.dir-2),8.))>.65) a.dir=(10+int(std::lround(eighths)))%8;
        a.wait=0;
        ++legs; transit=std::max(transit,a.motion.duration);
    }
}
}
