#include "wi/match.hpp"
#include <algorithm>
#include <cmath>

namespace wi::basin {
namespace {
int far(int a,int b) { return std::max(std::abs(col(a)-col(b)),std::abs(row(a)-row(b))); }
// Free tiles within three of p, at most 49. A crowd meets where this is high,
// not in a gap between rocks where it would block itself.
int room(const World& w,int p,int viewer=-1) {
    int n=0;
    for (int y=-3;y<=3;++y) for (int x=-3;x<=3;++x) {
        const int q=offset(p,x,y);
        if (!valid(q) || w.rock[q]) continue;
        const auto* b=viewer>=0 && !w.visible(viewer,q)?nullptr:w.get(w.at(q));
        n+=!b || portable(b->kind);
    }
    return n;
}
bool armed(const Actor& a) { return a.alive() && portable(a.kind) && a.def().period && a.kind!=raider; }
int worth(const Actor& a) { return a.def().price*a.hp/a.def().hp; }
// How often it looks, how big its army gets, when it first attacks, how long
// it rests, how many trucks work each processor and how many towers it wants.
struct Style { int pace,army,first,rest,trucks,towers,group; };
// An advance needs open ground. Beside a building will do.
void advance(World& w,int id,int to) {
    const auto* self=w.get(id);
    if (!self) return;
    for (int r=0;r<5;++r) for (int y=-r;y<=r;++y) for (int x=-r;x<=r;++x) {
        if (std::max(std::abs(x),std::abs(y))!=r) continue;
        const int p=offset(to,x,y);
        if (valid(p) && !w.rock[p]) if (const auto* b=w.get(w.at(p));!b || portable(b->kind)) {
            // A tile with somebody on it would turn this into an attack.
            if (b && b->side!=self->side) continue;
            w.direct(id,p,false,true); return;
        }
    }
}
// A stalled advance can keep asking for the same firing position at a
// corner. Ask Atlas for an open flank outside the arrival radius, then resume the original advance.
// Preserve accumulated pressure until the unit actually starts moving.
void regroup(World& w,Actor& a) {
    if ((!armed(a) && a.kind!=raider) || a.exitFrom>=0 || a.next>=0 || a.stops || a.wait<375 || a.delay) return;
    int dest=a.goal;
    if (a.action==attack) {
        const auto* target=w.get(a.target);
        if (!target || !w.seen(a.side,*target) || w.allied(a.side,target->side) ||
            target->range(a.pos)<=std::max(1,a.def().range)) return;
        dest=target->pos;
    } else if ((a.action!=travel && a.action!=sweep) || !valid(dest)) return;
    int best=-1,score=-10000;
    for (int y=-4;y<=4;++y) for (int x=-4;x<=4;++x) {
        const int p=offset(a.pos,x,y);
        if (!valid(p) || span(a.pos,p)!=4 || w.rock[p] || p==dest) continue;
        if (w.visible(a.side,p) && (w.at(p) || w.ore[p])) continue;
        const int value=room(w,p,a.side)-2*far(p,dest);
        if (value>score) { score=value; best=p; }
    }
    const int waited=a.wait;
    const bool engage=a.action==sweep;
    if (best<0 || w.direct(a.id,best)) return;
    a.wait=waited;
    w.direct(a.id,dest,true,engage);
}
constexpr Style styles[levels]{{38,14,3750,2400,1,1,4},{20,28,2600,1500,2,3,6},{10,48,1900,800,3,5,8}};
// The army it keeps. Money in the bank and a long war both raise it, by up
// to one more raiding group, so a quiet side does not sit on its savings and
// two matched sides cannot hold each other off for ever. More than that
// only crowds its own exits.
int armyCap(const Style& style,const World& w,int side,Rules rules) {
    if (rules<Rules::campaigns) return style.army;
    const int rich=std::max(0,w.team[side].credits-2500)/750;
    const int late=std::max(0,w.ticks-18750)/3750;
    return style.army+std::min(style.group,rich+late);
}
}
int Commander::roll(int n) {
    random^=random<<13; random^=random>>17; random^=random<<5;
    return n>0?int(random%unsigned(n)):0;
}
int Commander::home(const World& w) const {
    if (const auto* a=w.get(w.first(side,hq))) return offset(a->pos,1,1);
    for (const auto& a:w.all) if (a.ready() && a.side==side && !portable(a.kind)) return a.pos;
    for (const auto& a:w.all) if (a.alive() && a.side==side) return a.pos;
    return -1;
}
// Bases face each other, so an unseen one is looked for straight across.
int Commander::guess(const World& w) const {
    const int at=home(w);
    if (w.starts[side]>=0 || w.sides()>2) {
        // Only the public initial pads are known. Relocations require scouting.
        const int direction=waves%2?-1:1;
        for (int i=1;i<w.sides();++i) {
            const int enemy=(side+w.sides()+direction*i)%w.sides();
            if (!w.active(enemy) || w.allied(enemy,side)) continue;
            const int pad=w.starts[enemy]>=0?w.starts[enemy]:pads[1][enemy];
            return offset(pad,1,1);
        }
        return at;
    }
    return at<0?-1:cell(width-1-col(at),std::abs(2*row(at)-height)>height/3?height-1-row(at):row(at));
}
int Commander::front(const World& w) const {
    const int at=home(w),to=w.sides()>2?cell(31,31):guess(w);
    if (at<0 || to<0) return -1;
    const double n=std::max(1.,std::hypot(col(to)-col(at),row(to)-row(at)));
    for (int d:{9,8,10,7,11,6}) {
        const int p=cell(std::clamp(int(std::lround(col(at)+(col(to)-col(at))*d/n)),1,width-2),
                         std::clamp(int(std::lround(row(at)+(row(to)-row(at))*d/n)),1,height-2));
        const auto* b=w.get(w.at(p));
        if (!w.rock[p] && (!b || portable(b->kind))) return p;
    }
    return at;
}
// No field worth a trip that it knows of.
bool Commander::dry(const World& w) const {
    for (int p=0;p<tiles;++p) if (w.ore[p]>=20 && w.known(side,p)) return false;
    return true;
}
void Commander::observe(const World& w) {
    // A place in view without the building is a building gone.
    std::erase_if(known,[&](const Contact& c) {
        const auto* a=w.get(c.id);
        return w.visible(side,c.pos) && (!a || w.allied(a->side,side));
    });
    infantry=infantry*31/32; vehicles=vehicles*31/32;
    for (const auto& a:w.all) if (a.alive() && !w.allied(a.side,side) && w.seen(side,a)) {
        if (portable(a.kind)) { (a.kind<eagle?infantry:vehicles)+=a.def().price; continue; }
        if (std::none_of(known.begin(),known.end(),[&](auto& c){return c.id==a.id;})) known.push_back({a.pos,a.kind,a.id});
    }
}
// Rule 11 uses the live production records, including the paid unit still
// behind a door. Avoid a second, unsaved AI copy of the economy or orders.
namespace {
int pipeline(const World& w,int side,int kind) {
    int total=0;
    for (const auto& a:w.all) if (a.alive() && a.side==side && !a.selling()) {
        total+=a.kind==kind;
        if (kind==bullpup) total+=a.kind==processor && a.freeMiner;
        if (factory(a.kind)) {
            total+=a.recruit==kind;
            total+=int(std::count(a.queue.begin(),a.queue.begin()+a.n,kind));
        }
    }
    return total;
}
int committed(const World& w,int side) {
    int due=0;
    for (const auto& a:w.all) if (a.operating() && a.side==side && a.n) {
        due-=a.paid;
        for (int i=0;i<a.n;++i) due+=cost(a.queue[i]);
    }
    return due;
}
bool outsideBays(const World& w,int side,int p) {
    if (!valid(p) || w.rock[p]) return false;
    for (const auto& a:w.all) if (a.alive() && w.allied(a.side,side) && exitRows(a.kind) &&
        apron(a.kind,a.pos,a.facing,true).contains(p)) return false;
    return true;
}
int assemblyPoint(const World& w,const Actor& f,int post) {
    // Keep the landing strip and processor access free even if another
    // building has gone up since the rally marker was set.
    auto usable=[&](int p) {
        return outsideBays(w,f.side,p) && !w.blockedRally(f,p) && !w.ore[p];
    };
    if (usable(post)) return post;
    if (usable(f.rally)) return f.rally;
    if (valid(post)) for (int r=1;r<=4;++r)
        for (int j=-r;j<=r;++j) for (int i=-r;i<=r;++i)
            if (std::max(std::abs(i),std::abs(j))==r)
                if (const int p=offset(post,i,j);usable(p)) return p;
    return -1;
}
void freeBay(World& w,const Actor& f,int post) {
    // Atlas already handles idle units. Release only this commander's
    // stationary guards, never a crossing, miner, other team or combatant.
    if (!f.operating() || !(f.exitBlocked() || f.freeMiner)) return;
    const auto lanes=apron(f.kind,f.pos,f.facing,true);
    for (int p:lanes) {
        const auto* b=w.get(w.at(p));
        if (!b || b->side!=f.side || !armed(*b) || b->exitFrom>=0 || b->next>=0 ||
            (b->action!=guarding && b->action!=defend && b->action!=idle)) continue;
        const int to=assemblyPoint(w,f,post);
        if (valid(to) && !w.direct(b->id,to)) return;
    }
}
const Actor* captureGoal(const World& w,int side,int from) {
    const Actor* best=nullptr;
    int rank=-10000;
    for (const auto& a:w.all) {
        if (!a.alive() || w.allied(side,a.side) || portable(a.kind) || tower(a.kind) || a.kind==wall ||
            a.transition || !w.seen(side,a)) continue;
        const int range=a.range(from);
        const int value=a.kind==hq?65:a.kind==processor?38:a.kind==vts?28:a.kind==hrc?24:12;
        const int score=value-3*range;
        if (score>rank) {rank=score;best=&a;}
    }
    return best;
}
}
// A Dominion is a live base. Only issue a movement/deployment order; the
// simulation rechecks the destination, occupancy, health and timing.
void Commander::specialists(World& w) {
    for (auto& a:w.all) if (a.operating() && a.side==side && a.exitFrom<0) {
        if (a.kind==dominion && a.action!=settling && a.next<0) {
            const bool emergency=!w.first(side,hq);
            const int anchor=emergency?a.pos:front(w);
            if (!valid(anchor)) continue;
            bool placed=false;
            for (int radius=0;radius<=12 && !placed;++radius)
                for (int y=-radius;y<=radius && !placed;++y) for (int x=-radius;x<=radius;++x) {
                    if (std::max(std::abs(x),std::abs(y))!=radius) continue;
                    const int p=offset(anchor,x-1,y-1);
                    if (!valid(p) || !w.known(side,p) || !w.canSettle(a.id,p)) continue;
                    if (!w.settleAt(a.id,p,0)) {placed=true;break;}
                }
            if (!placed && a.action==idle) advance(w,a.id,front(w));
        } else if (a.kind==raider && a.action!=attack && !a.stops) {
            if (const auto* targetSite=captureGoal(w,side,a.pos)) {
                if (a.action!=travel || a.goal!=targetSite->pos) w.direct(a.id,targetSite->pos);
            } else if (a.action==idle && !known.empty()) {
                const auto nearest=std::min_element(known.begin(),known.end(),[&](const auto& x,const auto& y) {
                    return far(a.pos,x.pos)<far(a.pos,y.pos);
                });
                // Move on last sighting. No target id until visible again.
                if (!w.visible(side,nearest->pos)) w.direct(a.id,nearest->pos);
            }
        }
    }
}
int Commander::place(const World& w,int kind,int facing,Rules rules) const {
    const int at=home(w);
    if (at<0) return -1;
    // 1 blocks a footprint, 2 only spoils the lane we like to leave around it.
    std::vector<char> map(tiles);
    std::vector<const Actor*> base;
    for (int p=0;p<tiles;++p) map[p]=w.rock[p]?1:w.ore[p]?1:0;
    for (const auto& a:w.all) if (a.alive() && !portable(a.kind)) {
        if (rules>=Rules::commanders && !w.allied(side,a.side) && !w.seen(side,a)) continue;
        const int under=a.def().h+2*int((factory(a.kind) && a.facing<0) || a.kind==processor);
        if (a.facing>=0) for (int p:apron(a.kind,a.pos,a.facing)) if (valid(p)) map[p]=1;
        for (int y=0;y<under;++y) for (int x=0;x<a.def().w;++x) if (const int p=offset(a.pos,x,y);valid(p)) map[p]=1;
        if (a.side==side && a.ready() && !tower(a.kind)) base.push_back(&a);
    }
    // A turret on the bend of a rock face can leave only one way out
    // of the adjoining lane. A single truck then locks a whole column.
    // Test the permanent layout, not ore, aprons, mobile units or fogged
    // opponents. A diagonal cannot escape across two blocked corners.
    const bool protectLanes=tower(kind) && rules>=Rules::isolatedSites;
    std::vector<int> solid;
    if (protectLanes) {
        solid=w.rock;
        for (const auto& a:w.all) if (a.alive() && a.side==side && !portable(a.kind))
            for (int y=0;y<a.def().h;++y) for (int x=0;x<a.def().w;++x)
                solid[offset(a.pos,x,y)]=1;
    }
    const auto pinches=[&](int p) {
        constexpr int dx[]{0,1,0,-1},dy[]{-1,0,1,0};
        for (int d=0;d<4;++d) {
            const int q=offset(p,dx[d],dy[d]);
            if (!valid(q) || solid[q]) continue;
            int freeSides=0;
            for (int k=0;k<4;++k) {
                const int r=offset(q,dx[k],dy[k]);
                if (valid(r) && r!=p && !solid[r]) ++freeSides;
            }
            if (freeSides<2) return true;
        }
        return false;
    };
    int anchor=at;
    const int to=guess(w);
    if (kind==processor) {
        int best=1<<30;
        for (int p=0;p<tiles;++p) if (w.ore[p]>=30 && w.known(side,p)) {
            int n=far(p,at);
            for (const auto* a:base) if (a->kind==processor && far(a->pos,p)<8) n+=20;
            if (n<best) { best=n; anchor=p; }
        }
    } else if (tower(kind)) {
        anchor=front(w);
        // Spread them along the front.
        int count=0;
        for (const auto& a:w.all) if (a.alive() && a.side==side && tower(a.kind)) ++count;
        const int slide=(count%2?1:-1)*((count+1)/2)*3;
        if (const int p=std::abs(col(to)-col(at))>std::abs(row(to)-row(at))?offset(anchor,0,slide):offset(anchor,slide,0);valid(p)) anchor=p;
    } else if (factory(kind)) anchor=front(w);
    const auto& shape=footprint(kind,facing);
    const int wide=shape.w,high=shape.h+int((factory(kind) && facing<0) || kind==processor),reach=buildReach(kind);
    std::vector<std::pair<int,int>> list;
    for (int p=0;p<tiles;++p) if (far(p,at)<24) {
        const int x=col(p),y=row(p);
        if (x<1 || y<1 || x+wide>=width || y+high+1>=height) continue;
        bool close=false;
        for (const auto* a:base) if (col(a->pos)<x+wide+reach && col(a->pos)+a->def().w>x-reach &&
            row(a->pos)<y+shape.h+reach && row(a->pos)+a->def().h>y-reach) { close=true; break; }
        if (!close) continue;
        bool open=true; int tight=0;
        for (int j=-1;j<=high && open;++j) for (int i=-1;i<=wide;++i) {
            const bool under=i>=0 && j>=0 && i<wide && j<high;
            if (const char v=map[offset(p,i,j)]) { if (under) { open=false; break; } ++tight; }
        }
        if (!open || (protectLanes && pinches(p))) continue;
        const int cx=x+wide/2,cy=y+high/2;
        int n=4*(std::abs(cx-col(anchor))+std::abs(cy-row(anchor)))+(tower(kind)?tight:tight*60);
        // Quiet buildings keep away from the front.
        if (!factory(kind) && !tower(kind) && kind!=processor) n+=2*(48-far(p,to));
        if (kind==processor && far(offset(p,1,2),anchor)<3) n+=20;
        list.emplace_back(n,p);
    }
    std::sort(list.begin(),list.end());
    for (std::size_t i=0;i<list.size() && i<40;++i)
        if (w.fits(kind,list[i].second,0,facing) && w.near(side,list[i].second,kind,facing)) return list[i].second;
    return -1;
}
void Commander::build(World& w,Rules rules) {
    auto& s=w.team[side];
    const bool adapting=rules>=Rules::commanders;
    const bool incoming=adapting && std::any_of(w.all.begin(),w.all.end(),[&](const Actor& a){
        return a.side==side && a.operating() && ((a.kind==processor && a.freeMiner) ||
               (a.kind==vts && a.recruit==bullpup));
    });
    const bool mining=w.first(side,processor) && (w.first(side,bullpup) || incoming);
    if (adapting) {
        const int post=front(w);
        for (const auto& a:w.all) if (a.side==side && a.operating() && exitRows(a.kind)) freeBay(w,a,post);
        // Recover cash committed to optional training before scrapping a
        // building. Never cancel an already paid recruit or a needed miner.
        if (!mining && s.credits<cost(bullpup)) {
            for (auto& a:w.all) if (a.side==side && a.operating()) {
                a.repair=0;
                if (factory(a.kind) && a.n && a.queue[0]!=bullpup && a.paid>0) {
                    while (a.n && w.cancel(a.id)) {}
                }
            }
        }
    }
    for (auto& a:w.all) if (a.operating() && a.side==side && !portable(a.kind) && a.kind!=wall)
        if (!a.repair && a.hp*10<a.def().hp*8 && s.credits>300 &&
            (!adapting || (mining && s.credits>committed(w,side)+300))) a.repair=1;
    // Await the existing sale rather than selling another building every
    // time the economy is sampled before the first refund arrives.
    if (rules>=Rules::structures && std::any_of(w.all.begin(),w.all.end(),
        [&](const Actor& a){return a.side==side && a.selling();})) return;
    auto* yard=w.get(w.first(side,hq));
    if (!yard) return;
    // The included miner is delivered at handoff. Do not liquidate assets
    // or order a duplicate replacement while it is still being assembled.
    if (rules>=Rules::isolatedSites && std::any_of(w.all.begin(),w.all.end(),
        [&](const Actor& a){return a.side==side && a.transition>0 && a.freeMiner;})) return;
    const bool plant=w.first(side,processor)!=0;
    const bool lostIncome=!mining;
    // A side without income cannot wait forever for an unfinished optional
    // building. Use normal hold, cancellation and sale rules, never free money.
    const int busy=w.building(side);
    if (lostIncome && s.credits<10 && !w.finished(side)) {
        for (auto& a:w.all) if (a.ready() && a.side==side) a.repair=0;
        if (auto* job=w.get(busy)) {
            const int kind=job->queue[0];
            if (kind!=generator && kind!=processor && !(kind==vts && plant)) {
                if (job->enabled) w.cancel(busy);
                w.cancel(busy);
                return;
            }
        }
    }
    if (lostIncome && !w.finished(side)) {
        int need=busy?cost(w.get(busy)->queue[0])-w.get(busy)->paid:
            !w.first(side,generator)?cost(generator):!plant?cost(processor):
            w.first(side,vts)?cost(bullpup):cost(vts);
        if (adapting && !busy && plant && w.first(side,vts)) {
            for (const auto& a:w.all) if (a.side==side && a.operating() && a.kind==vts) {
                if (a.n && a.queue[0]==bullpup) need=std::min(need,cost(bullpup)-a.paid);
            }
        }
        if (s.credits<need) {
            for (int k:{gatling,rocket,warehouse}) if (const int id=w.first(side,k)) {
                // Selling a store also forfeits its share of the balance.
                if (k==warehouse && s.credits/std::max(1,w.grid(side).depots)>=cost(k)/2) continue;
                if (w.sell(id,rules)) {if (adapting) return;break;}
            }
            if (adapting && !w.first(side,bullpup) && !pipeline(w,side,bullpup)) {
                const int school=w.first(side,hrc);
                if (school && w.sell(school,rules)) return;
            }
        }
    }
    // A finished building goes down at once, or is given back if there is
    // nowhere left to put it.
    if (busy) {
        if (w.finished(side)) {
            const int kind=w.get(busy)->queue[0];
            int facing=rules>=Rules::facings && rotatable(kind)?0:-1;
            int p=place(w,kind,facing,rules);
            if (adapting && factory(kind)) {
                // Compare legal orientations using the actual two infantry
                // exits or the vehicle apron, not the north-west anchor.
                int best=-100000;
                const int rally=front(w);
                for (int turn=0;turn<4;++turn) {
                    const int site=turn?place(w,kind,turn,rules):p;
                    if (!valid(site)) continue;
                    const auto lanes=apron(kind,site,turn);
                    int score=0;
                    for (int q:lanes) score+=room(w,q)-3*far(q,rally)-(w.ore[q]?16:0);
                    if (score>best) {best=score;p=site;facing=turn;}
                }
            } else while (factory(kind) && facing>=0 && facing<3 && !valid(p)) p=place(w,kind,++facing,rules);
            if (!valid(p) || w.place(side,p,facing,rules)) w.cancel(busy);
        }
        return;
    }
    std::array<int,count> have{};
    for (const auto& a:w.all) if (a.alive() && a.side==side) ++have[std::size_t(a.kind)];
    auto g=w.grid(side);
    // Plan against the post-handoff grid without altering today's supply.
    if (adapting) for (const auto& a:w.all) if (a.side==side && a.alive() && a.transition>0) {
        g.power+=std::max(0,a.def().watts);g.load+=std::max(0,-a.def().watts);
    }
    const auto& style=styles[level];
    const int towers=have[gatling]+have[rocket];
    int want=-1;
    if (!have[generator]) want=generator;
    else if (!have[processor]) want=processor;
    else if (!have[bullpup] && !have[vts]) want=vts;
    else if (!have[bullpup]) return; // reserve cash for the replacement truck
    else if (adapting && g.brownout()) want=generator;
    else if (!have[hrc]) want=hrc;
    else if (!have[vts]) want=vts;
    else if (s.credits*10>g.storage*8 && have[warehouse]<2) want=warehouse;
    else if (towers<std::min(style.towers,1+waves)) want=towers%2?rocket:gatling;
    else if (level && have[processor]<2) want=processor;
    else if (towers<style.towers) want=towers%2?rocket:gatling;
    else if (level==2 && have[vts]<2) want=vts;
    else if (level==2 && have[processor]<3 && w.ticks>9000) want=processor;
    else if (level==2 && have[hrc]<2) want=hrc;
    // Broke, and without a truck or anything to mine: sell what does not
    // earn, and make soldiers of it.
    if (!lostIncome && dry(w) && s.credits<300) for (int k:{warehouse,gatling,rocket})
        if (const int id=w.first(side,k)) { if (w.sell(id,rules)) {if (adapting) return;break;} }
    if (want<0) return;
    if (want!=generator && g.power<g.load-spec[want].watts) want=generator;
    // An operating VTS normally calls for a military reserve. Without a
    // processor, however, there is no way to earn that extra money.
    const bool vital=!have[vts] || want==generator;
    const int reserve=want==processor && !plant?0:400;
    if (s.credits<(adapting && lostIncome?cost(want):vital?cost(want)/2:cost(want)+reserve)) return;
    if (w.requirement(side,want)) return;
    const int facing=rules>=Rules::facings && rotatable(want)?0:-1;
    for (int f=facing;f<=(facing>=0 && factory(want)?3:facing);++f)
        if (valid(place(w,want,f,rules))) { w.order(yard->id,want); break; }
}
int Commander::choose(const World& w,int where) {
    const int men=200+infantry,cars=250+vehicles;
    auto rate=[](int from,int to){ return burstHit(from,to)*100/std::max(1,interval(from)); };
    int best=-1,top=0;
    for (int k=where==hrc?int(guard):int(eagle);k<=(where==hrc?int(trooper):int(cyclops));++k) {
        if (w.requirement(side,k)) continue;
        const int harm=(rate(k,guard)*men+rate(k,broadsword)*cars)/(men+cars)+rate(k,hq)/2;
        const int n=harm*(spec[k].hp+40)*(spec[k].range+1)/spec[k].price*(60+roll(80));
        if (n>top) { top=n; best=k; }
    }
    return best;
}
void Commander::train(World& w,Rules rules) {
    auto& s=w.team[side];
    const auto& style=styles[level];
    const bool adapting=rules>=Rules::commanders;
    int trucks=0,plants=0,army=0,factories=0;
    for (const auto& a:w.all) if (a.alive() && a.side==side) {
        if (a.kind==bullpup || (rules>=Rules::isolatedSites && a.freeMiner && a.transition>0)) ++trucks;
        if (a.kind==processor) ++plants;
        if (armed(a)) ++army;
        if (a.kind==vts || a.kind==hrc) {
            ++factories;
            if (a.recruit>=0) ++army;
            for (int i=0;i<a.n;++i) (a.queue[std::size_t(i)]==bullpup?trucks:army)+=1;
        }
    }
    if (adapting) trucks=pipeline(w,side,bullpup);
    // Send new miners directly to a live processor as soon as they clear
    // the threshold. Do not redirect a loaded or queued truck.
    if (adapting) for (auto& a:w.all) if (a.operating() && a.side==side && a.kind==bullpup &&
        a.exitFrom<0 && a.action==travel && !a.cargo && !a.service && !a.ticket && !a.stops) {
        const Actor* closest=nullptr;
        for (const auto& b:w.all) if (b.side==side && b.kind==processor && b.operating() &&
            (!closest || b.range(a.pos)<closest->range(a.pos))) closest=&b;
        if (closest) w.direct(a.id,closest->pos);
    }
    // New trucks stop at the rally point, and somebody has to send them on.
    for (auto& a:w.all) if (a.alive() && a.side==side && a.kind==bullpup && a.action==idle) a.action=a.cargo?haul:seek;
    const int rally=front(w);
    const bool poor=(!w.first(side,vts) || !plants) && !dry(w);
    for (auto& a:w.all) if (a.operating() && a.side==side) {
        if (!factory(a.kind)) continue;
        const int destination=adapting?assemblyPoint(w,a,rally):rally;
        if (valid(destination) && a.rally!=destination) w.direct(a.id,destination);
        if (a.n>1 || (adapting && (a.exitBlocked() || (a.recruit>=0 && w.dispatchLane(a)<0)))) continue;
        if (a.kind==vts && trucks<plants*style.trucks && !w.requirement(side,bullpup)) {
            if (adapting && trucks && (a.n || s.credits-committed(w,side)<cost(bullpup))) continue;
            if (!w.order(a.id,bullpup)) ++trucks;
            continue;
        }
        // Until the base can make vehicles, a few guards are all it affords.
        if (!plants || !w.first(side,bullpup)) continue;
        if (army>=(poor?4:armyCap(style,w,side,rules)) || a.n>0 || s.credits<(poor?1200:250)) continue;
        if (adapting) {
            const int budget=s.credits-committed(w,side);
            const auto* base=w.get(w.first(side,hq));
            if (budget<0 || (w.grid(side).brownout() && budget<cost(generator))) continue;
            if (a.kind==vts && base && budget>=cost(dominion)+400 && !pipeline(w,side,dominion) &&
                pipeline(w,side,hq)==1 && (base->hp*2<base->def().hp ||
                (level==2 && waves>=2 && budget>=4500 && army>=style.group))) {
                if (!w.order(a.id,dominion)) continue;
            }
            if (a.kind==hrc && army>=3 && budget>=cost(raider)+300 &&
                !pipeline(w,side,raider) && captureGoal(w,side,a.pos)) {
                if (!w.order(a.id,raider)) continue;
            }
        }
        if (const int k=choose(w,a.kind);k>=0 && !w.order(a.id,k)) ++army;
    }
}
int Commander::pick(const World& w) {
    const int at=home(w);
    int best=-1,top=-(1<<30);
    for (const auto& c:known) {
        const int value=c.kind==hq?30:c.kind==processor?24:c.kind==vts?18:tower(c.kind)?-6:10;
        const int n=value*2-(at<0?0:far(c.pos,at))+roll(level==2?24:12);
        if (n>top) { top=n; best=c.pos; }
    }
    return best>=0?best:guess(w);
}
void Commander::guardBase(World& w,Rules rules) {
    // The nearest visible trouble to anything that earns or builds.
    const int at=home(w);
    int worst=-1,close=1<<30;
    for (const auto& e:w.all) if (e.alive() && !w.allied(e.side,side) && portable(e.kind) && e.kind!=bullpup && e.kind!=dominion && w.seen(side,e))
        for (const auto& a:w.all) if (a.alive() && a.side==side && (!portable(a.kind) || a.kind==bullpup) &&
            a.range(e.pos)<=(portable(a.kind)?5:8)) {
            if (const int n=far(e.pos,at);n<close) { close=n; worst=e.pos; }
            break;
        }
    const int post=front(w);
    // A raider can transfer the last headquarters in a single tick.
    // Divert nearby escorts as well, but never issue orders to allies.
    if (rules>=Rules::commanders) {
        for (const auto& enemy:w.all) if (enemy.alive() && enemy.kind==raider &&
            !w.allied(side,enemy.side) && w.seen(side,enemy)) {
            const bool threat=std::any_of(w.all.begin(),w.all.end(),[&](const Actor& b) {
                return b.side==side && b.operating() && !portable(b.kind) && b.range(enemy.pos)<=6;
            });
            if (!threat) continue;
            for (auto& guardUnit:w.all) if (guardUnit.side==side && armed(guardUnit) &&
                guardUnit.exitFrom<0 && far(guardUnit.pos,enemy.pos)<=7 && guardUnit.target!=enemy.id)
                w.direct(guardUnit.id,enemy.pos);
            return;
        }
    }
    int k=0;
    for (auto& a:w.all) if (armed(a) && a.side==side && a.id!=scout && std::find(raid.begin(),raid.end(),a.id)==raid.end()) {
        ++k;
        if (valid(worst)) {
            if (a.action==idle || (a.action==travel && far(a.goal,worst)>6)) advance(w,a.id,worst);
        } else if (a.action==idle && valid(post) && far(a.pos,post)>7) {
            // Stand loosely around the post rather than on one tile.
            const int p=cell(std::clamp(col(post)+k%5-2,0,width-1),std::clamp(row(post)+(k/5)%5-2,0,height-1));
            w.direct(a.id,w.rock[p]?post:p);
        }
    }
}
void Commander::campaign(World& w,Rules rules) {
    const auto& style=styles[level];
    const bool running=!raid.empty();
    std::erase_if(raid,[&](int id){ const auto* a=w.get(id); return !a || a->side!=side; });
    if (running && raid.empty()) {
        ++broken; phase=0; nextRaid=w.ticks+style.rest;
    }
    if (raid.empty()) {
        if (!builds || w.ticks<nextRaid || w.ticks<style.first) return;
        std::vector<int> ready;
        // New units wait at the factories' rally point. A stream of them to
        // one place keeps the ones already there marked as travelling, so
        // those near it count as ready too.
        const int rally=front(w);
        for (const auto& a:w.all) if (armed(a) && a.side==side && a.id!=scout && (a.action==idle ||
            (rules>=Rules::campaigns && a.action==travel && a.goal==rally && a.next<0 && valid(rally) && far(a.pos,rally)<=4))) ready.push_back(a.id);
        // With the ground mined out, or nobody new for long, it goes as it is.
        const int need=(w.team[side].credits<300 && dry(w)) || w.ticks>std::max(nextRaid,style.first)+3000?2:std::min(style.group+waves*(1+level),armyCap(style,w,side,rules)/2);
        if (int(ready.size())<need) return;
        // Every fourth stays at home, the rest go. After four failed attacks
        // everybody goes: an equal enemy is not beaten by holding back.
        for (std::size_t i=0;i<ready.size();++i) if (i%4!=3 || (rules>=Rules::campaigns && broken>=4)) raid.push_back(ready[i]);
        target=pick(w); phase=1; since=w.ticks; ++waves;
        // Gather two thirds of the way, along the shortest walk there.
        const int from=home(w);
        std::vector<int> back(tiles,-1),queue{target};
        back[target]=target;
        for (std::size_t i=0;i<queue.size() && back[from]<0;++i)
            for (int d=0;d<8;++d) {
                constexpr int dx[]{1,-1,0,0,1,1,-1,-1},dy[]{0,0,1,-1,1,-1,1,-1};
                const int p=queue[i],q=offset(p,dx[d],dy[d]);
                if (!valid(q) || back[q]>=0 || w.rock[q] || (d>3 && (w.rock[offset(p,dx[d],0)] || w.rock[offset(p,0,dy[d])]))) continue;
                back[q]=p; queue.push_back(q);
            }
        std::vector<int> path;
        if (back[from]>=0) for (int p=from;p!=target && path.size()<tiles;p=back[p]) path.push_back(p);
        stage=-1;
        if (path.size()>18 && rules<Rules::campaigns) stage=path[path.size()*11/20];
        else if (path.size()>18) {
            // Somewhere open about halfway, never in a gap between rocks.
            int most=-1;
            for (std::size_t i=path.size()*2/5;i<=path.size()*13/20;++i)
                if (const int r=room(w,path[i])*4-int(i>path.size()*11/20?i-path.size()*11/20:path.size()*11/20-i);r>most) { most=r; stage=path[i]; }
        }
        if (!valid(stage)) phase=2;
        for (int id:raid) advance(w,id,phase==1?stage:target);
        return;
    }
    int mine=0,theirs=0,x=0,y=0,here=0;
    for (int id:raid) { const auto& a=*w.get(id); mine+=worth(a); x+=col(a.pos); y+=row(a.pos); if (valid(stage) && far(a.pos,stage)<=6) ++here; }
    const int middle=cell(x/int(raid.size()),y/int(raid.size()));
    if (phase==1) {
        if (here*10<int(raid.size())*7 && w.ticks-since<1100) {
            for (int id:raid) if (auto& a=*w.get(id);a.action==idle && far(a.pos,stage)>6) advance(w,id,stage);
            return;
        }
        phase=2; since=w.ticks;
        for (int id:raid) advance(w,id,target);
        return;
    }
    std::vector<const Actor*> guns,walls;
    for (const auto& e:w.all) if (e.alive() && !w.allied(e.side,side) && e.kind!=wall && w.seen(side,e)) {
        if ((armed(e) || (tower(e.kind) && e.ready())) && far(e.pos,middle)<=10) theirs+=worth(e);
        (portable(e.kind)?guns:walls).push_back(&e);
    }
    // Each failed attack makes the next one more stubborn, so two equal
    // sides cannot keep turning each other back for ever.
    if (builds && level && theirs>mine*(rules>=Rules::campaigns?3+broken:3) && w.ticks-since>100) {
        const int post=front(w);
        for (int id:raid) w.direct(id,valid(post)?post:home(w));
        raid.clear(); phase=0; ++broken; nextRaid=w.ticks+style.rest;
        return;
    }
    auto nearest=[&](const std::vector<const Actor*>& list,const Actor& a,int within) {
        const Actor* best=nullptr; int n=within+1;
        for (const auto* e:list) if (const int d=e->range(a.pos);d<n) { n=d; best=e; }
        return best;
    };
    bool busy=false;
    for (int id:raid) {
        auto& a=*w.get(id);
        const auto* b=w.get(a.target);
        if (a.action==basin::attack) {
            busy=true;
            // Somebody shooting back comes before a building.
            if (b && !portable(b->kind)) if (const auto* e=nearest(guns,a,a.def().range+1)) if (armed(*e)) w.direct(id,e->pos);
            continue;
        }
        if (const auto* e=nearest(guns,a,5)) { busy=true; if (a.action==idle) w.direct(id,e->pos); continue; }
        if (const auto* e=nearest(walls,a,9)) { busy=true; w.direct(id,e->pos); continue; }
        if (far(a.pos,target)>5) { busy=true; if (a.action==idle) advance(w,id,target); }
    }
    if (busy && w.ticks-since<6000) return;
    // Nothing left here. Go on to the next place, or look for one.
    since=w.ticks;
    if (!known.empty()) target=pick(w);
    else if (const int p=guess(w);valid(p) && !w.visible(side,p)) target=p;
    else for (int n=0;n<60;++n) { target=roll(tiles); if (!w.rock[target] && !w.visible(side,target)) break; }
    if (w.rock[target]) target=guess(w);
    for (int id:raid) advance(w,id,target);
}
void Commander::think(World& w,Rules rules) {
    const auto& style=styles[level];
    if (w.ticks%style.pace) return;
    // Somebody else may have put its production on hold, for example a
    // player who switched to this side. It never holds anything itself, so
    // everything held goes back to work.
    if (rules>=Rules::campaigns)
        for (auto& a:w.all) if (a.operating() && a.side==side && a.n && !a.enabled && (a.kind==hq || factory(a.kind))) a.enabled=1;
    observe(w);
    if (builds) {
        if (rules>=Rules::commanders) specialists(w);
        build(w,rules); train(w,rules); guardBase(w,rules);
        // Mined out: somebody goes to find the next field.
        if (w.ticks/style.pace%16==0) {
            if (dry(w)) for (auto& a:w.all) if (armed(a) && a.side==side && a.action==idle && a.id!=scout) {
                int to=-1;
                for (int n=0;n<40 && to<0;++n) if (const int p=roll(tiles);!w.rock[p] && !(w.sight[p]&(1<<side))) to=p;
                if (to>=0) advance(w,a.id,to);
                break;
            }
        }
        // One fast look at the other side tells the first attack where to go.
        if (level && !scout && w.ticks>900)
            if (const int id=w.first(side,eagle)) {
                scout=id;
                if (w.sides()>2) advance(w,id,guess(w));
                else w.direct(id,guess(w));
            }
        if (scout && w.ticks>style.first+2000) { if (w.get(scout)) scout=0; if (!scout) scout=w.serial; }
    }
    campaign(w,rules);
    if (rules>=Rules::commanders) for (auto& a:w.all) if (a.side==side && a.wait>=375) regroup(w,a);
}
}
