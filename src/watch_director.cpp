#include "wi/watch.hpp"
#include <algorithm>
#include <stdexcept>

namespace wi::watch {
bool Commander::ready(int count) const {
    const auto& vehicles=rear.vehicles();
    return count>0 && used+count<=int(vehicles.size()) && vehicles[used+count-1].parked();
}

void Commander::plan(Step now,const Operation& op) {
    using depot::Product;
    using depot::Act;
    using depot::Result;
    if (dispatch==now) {
        dispatch=0;
        const bool redundant=(order.act==Act::grid && rear.gridOn()) ||
            (order.act==Act::gate && !rear.gateClosed()) ||
            (order.act==Act::dockGate && !rear.depot().plant(0).gateClosed);
        if (!redundant && rear.send(order)==Result::ok) {
            ++issued;
            if (order.act==Act::train) ++queued;
        }
    }
    if (now<nextReview || dispatch) return;
    nextReview=now+24;
    auto request=[&](depot::Action a) {
        if (rear.preview(a)!=Result::ok) return false;
        order=a;
        dispatch=now+1;
        return true;
    };
    // The same preview and debit path as human orders in T04. Do not
    // reserve production every tick or produce units from a negative balance.
    if (!rear.gridOn()) { request({Act::grid}); return; }
    if (rear.depot().plant(0).gateClosed) { request({Act::dockGate}); return; }
    for (int i=0;i<rear.depot().size();++i) {
        if (rear.depot().truck(i).job!=depot::Job::stopped) continue;
        request({Act::truck,Product::silo,{int(depot::Command::automatic),0},i});
        return;
    }
    if (rear.gateClosed()) { request({Act::gate}); return; }
    auto missing=[&](Product k) {
        return std::none_of(rear.buildings().begin(),rear.buildings().end(),
                            [k](const auto& t){ return t.kind==k; });
    };
    if (missing(Product::generator)) { request({Act::place,Product::generator,{2,11}}); return; }
    if (missing(Product::silo)) { request({Act::place,Product::silo,{6,11}}); return; }
    if (missing(Product::factory)) { request({Act::place,Product::factory,{15,11}}); return; }
    if (!rear.powered() || !rear.count(Product::factory)) return;
    if (rear.rally()!=Cell{23,12}) {
        request({Act::rally,Product::scout,{23,12}});
        return;
    }
    queued=unsigned(rear.produced())+unsigned(rear.queue().size());
    if (queued>=unsigned(op.forces()) || rear.queue().size()>=2) return;
    const auto kind=queued%3==2?Product::tank:Product::scout;
    request({Act::train,kind,{},1});
}

void Match::vision() {
    if (!rules().industrial) {
        for (auto& s:fog) { s.lit.fill(true); s.known.fill(true); }
        return;
    }
    for (auto& s:fog) {
        if (rules().refog) s.lit.fill(false);
        else s.lit=s.known;
    }
    auto& west=fog[0];
    if (health) west.cast(relay,5);
    if (linked) west.cast(outpost,8);
    for (int i=0;i<added;++i) if (pawns[i].alive())
        fog[i<guards?0:1].cast(pawns[i].at,i<guards?6:5);
    // A wall blocks the ray to its own centre. Show its near face, but
    // never use the revealed wall to extend a ray or reveal the next tile.
    for (auto& view:fog) {
        const auto visibleGround=view;
        for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
            if (ground().open(x,y)) continue;
            for (const auto d:ux::compass) {
                const Cell p{x+d.x,y+d.y};
                if (visibleGround.visible(p) && ground().open(p.x,p.y)) {
                    view.lit[y*width+x]=view.known[y*width+x]=true;
                    break;
                }
            }
        }
    }
    for (int i=0;i<added;++i) {
        auto& a=pawns[i];
        if (!a.alive() || a.target<0 || a.target==tower) continue;
        if (!spotted(i<guards?Side::west:Side::east,a.target)) {
            a.target=i<guards?-1:tower;
            if (i<guards) a.order=Verb::hold;
        }
    }
}
bool Match::spotted(Side side,int id) const {
    if (id<0 || id>=added || !pawns[id].alive()) return false;
    return (id<guards)==(side==Side::west) || sight(side).visible(pawns[id].at);
}
void Match::expose(const Record& e) {
    if (rules().industrial) {
        if (e.event==Event::decide || e.event==Event::deploy || e.event==Event::group) return;
        if ((e.event==Event::shot || e.event==Event::down || e.event==Event::blocked) &&
            e.actor>=guards && !sight(Side::west).visible(pawns[e.actor].at)) return;
    }
    Record copy=e;
    copy.serial=unsigned(feed.size())+1;
    feed.push_back(copy);
}
Intel Match::intel() const {
    Intel out;
    out.sight=sight(Side::west);
    for (int i=0;i<added;++i) if (spotted(Side::west,i)) {
        auto& a=out.units[i];
        a=pawns[i];
        if (i>=guards) {
            ++out.contacts;
            a.transport=a.lane=0;
            a.goal=a.at;
            a.target=-1;
            if (!out.sight.visible(a.next)) a.next=a.at;
        }
        if (a.flashed && !out.sight.visible(a.aim)) { a.aim={}; a.flashed=0; }
    }
    // Announce only fully defeated groups, including when waves overlap.
    int start=guards;
    for (int j=0;j<waves;++j) {
        bool alive=false;
        for (int k=0;k<rules().groups[j];++k) alive|=pawns[start++].alive();
        if (!alive) ++out.repelled;
    }
    out.lines=int(std::min(out.feed.size(),feed.size()));
    std::copy(feed.end()-out.lines,feed.end(),out.feed.begin());
    return out;
}

void Match::execute(bool settlement) {
    const auto& op=rules();
    const Step now=clock()+(settlement?0:1);
    const Facts f{credits(),held,linked,!health,waves==op.rounds() && !enemies()};
    const auto batch=script.run(op,f,now,settlement);
    auto emit=[&](Event e,int actor,int value) {
        events.push_back({now,unsigned(events.size())+1,e,actor,value});
        expose(events.back());
    };
    if (batch.delayed) emit(Event::delayed,0,script.overloads);
    for (int j=0;j<batch.count;++j) {
        const auto r=batch.fired[j];
        switch (r.effect) {
            case Effect::signal: pending=true; break;
            case Effect::link: linked=true; emit(Event::linked,r.id,0); break;
            case Effect::report: emit(Event::report,r.id,0); break;
            case Effect::victory: result=Outcome::won; emit(Event::won,0,health); break;
            case Effect::defeat:
                result=Outcome::lost;
                expired=r.condition==When::expired;
                if (expired) emit(Event::timeout,r.id,0);
                emit(Event::lost,0,health);
                break;
        }
    }
}

void Match::assignGroup(unsigned mask,int lane) {
    if (!mask) return;
    // Initial orders are part of the wave command committed on the previous tick.
    if (!apply(Side::east,{Verb::move,mask,{13,lane}}))
        throw std::logic_error("illegal squad assignment");
    for (int i=guards;i<added;++i) if (mask&(1u<<i)) pawns[i].lane=lane;
    ++cpu.divisions;
    record(Event::group,lane,int(mask));
}
void Match::march(int i) {
    auto& a=pawns[i];
    const int target=nearest(i,4);
    if (target>=0) {
        if (a.target!=target) apply(Side::east,{Verb::attack,1u<<i,{},target});
    } else if (a.lane && a.at.x>14) {
        if (a.order!=Verb::move) apply(Side::east,{Verb::move,1u<<i,{13,a.lane}});
    } else {
        a.lane=0;
        if (a.target!=tower || a.order!=Verb::attack) apply(Side::east,{Verb::attack,1u<<i,{},tower});
    }
}
}
