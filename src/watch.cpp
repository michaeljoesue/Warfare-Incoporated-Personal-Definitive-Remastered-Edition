#include "wi/watch.hpp"
#include "wi/fleet.hpp"
#include <algorithm>
#include <stdexcept>

namespace wi::watch {
namespace {
int dist(Cell a,Cell b) { return (a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y); }
bool inside(Cell p) { return p.x>=0 && p.x<width && p.y>=0 && p.y<height; }
Cell home(int i) { return {1,2+4*i}; }
int index(Cell p) { return p.x+p.y*width; }
unsigned face(Cell a,Cell b) {
    const Cell delta{(b.x>a.x)-(b.x<a.x),(b.y>a.y)-(b.y<a.y)};
    for (unsigned k=0;k<ux::compass.size();++k) if (delta==ux::compass[k]) return k;
    return 0;
}
}

const atlas::Terrain& ground() {
    static const auto map=[] {
        atlas::Terrain t(std::vector<std::string>(height,std::string(width,'.')));
        for (int y:{0,1,2,10,11,12}) {
            t.edit(12,y,true);
            if (y!=2 && y!=10) t.edit(11,y,true);
        }
        for (int y=5;y<=7;++y) for (int x=16;x<=18;++x) t.edit(x,y,true);
        for (int x:{5,6,7,20,21}) for (int y:{0,12}) t.edit(x,y,true);
        return t;
    }();
    return map;
}

bool clearShot(Cell a,Cell b,int range) {
    return inside(a) && inside(b) && range>=0 && range<=width && dist(a,b)<=range*range &&
        ground().clear(depot::pixel(a),depot::pixel(b),1);
}

Match::Match(Mode m,unsigned seed):mode(m),initial(seed),random(seed) {
    if (!seed || (m<Mode::delivery || m>Mode::beacon)) throw std::invalid_argument("watch setup");
    for (int i=0;i<guards;++i) create(i,home(i));
    vision();
}
void Match::create(int i,Cell c) {
    auto& a=pawns[i];
    a.at=a.next=a.goal=c;
    a.hp=i<guards?guardHP:raiderHP;
    a.gait.reset(unsigned(i));
    if (i>=guards) {
        a.order=Verb::attack;
        a.target=tower;
        a.gait.facing=6;
    }
}
int Match::enemies() const {
    int n=0;
    for (int i=guards;i<added;++i) n+=pawns[i].alive();
    return n;
}
unsigned Match::living() const {
    unsigned mask=0;
    for (int i=0;i<guards;++i) if (pawns[i].alive()) mask|=1u<<i;
    return mask;
}

void Match::record(Event e,int actor,int value) {
    events.push_back({clock(),unsigned(events.size())+1,e,actor,value});
    expose(events.back());
}
bool Match::legal(int i,int t) const {
    if (i<0 || i>=added || !pawns[i].alive()) return false;
    if (t==tower) return i>=guards && health>0;
    return t>=0 && t<added && pawns[t].alive() && (i<guards)!=(t<guards) &&
           spotted(i<guards?Side::west:Side::east,t);
}
bool Match::accepts(Side side,Command c) const {
    if (result!=Outcome::active) return false;
    if (c.verb==Verb::toggle)
        return side==Side::west && mode==Mode::manual && !pending && c.mask==0 && c.target==-1 && c.cell==Cell{};
    unsigned allowed=0;
    for (int i=0;i<added;++i) if ((i<guards)==(side==Side::west) && pawns[i].alive()) allowed|=1u<<i;
    if (!c.mask || (c.mask&~allowed)) return false;
    if (c.verb==Verb::retreat && side==Side::east) return false;
    switch (c.verb) {
        case Verb::move: return ground().open(c.cell.x,c.cell.y) && c.cell!=relay && c.target==-1;
        case Verb::hold: case Verb::retreat: return c.target==-1 && c.cell==Cell{};
        case Verb::attack:
            if (c.cell!=Cell{}) return false;
            for (int i=0;i<added;++i) if ((c.mask&(1u<<i)) && !legal(i,c.target)) return false;
            return true;
        default: return false;
    }
}

Cell Match::formation(unsigned mask,int i,Cell target) const {
    // Assign deterministic, distinct cells around a single click. A single
    // soldier gets the exact point unless another guard is already staying there.
    int rank=0;
    for (int j=0;j<i;++j) rank+=int((mask>>j)&1u);
    Cell ideal=target;
    ideal.y+=rank==1?-2:rank==2?2:0;
    int score=10000;
    Cell best=pawns[i].next;
    for (int y=0;y<height;++y) for (int x=0;x<width;++x) {
        Cell p{x,y};
        if (p==relay || !ground().open(x,y) || dist(ideal,p)>=score) continue;
        bool busy=false;
        for (int j=0;j<guards;++j) {
            if (j==i || !pawns[j].alive() || (j>i && (mask&(1u<<j)))) continue;
            const auto& b=pawns[j];
            if ((b.order==Verb::move || b.order==Verb::retreat?b.goal:b.next)==p) busy=true;
        }
        if (!busy) { best=p; score=dist(p,ideal); }
    }
    return best;
}

bool Match::send(Command c) {
    if (!apply(Side::west,c)) return false;
    tape.push_back({clock(),c});
    return true;
}
bool Match::apply(Side side,Command c) {
    if (!accepts(side,c)) return false;
    if (c.verb==Verb::toggle) { pending=true; return true; }
    for (int i=0;i<added;++i) if (c.mask&(1u<<i)) {
        auto& a=pawns[i];
        a.waiting=false;
        a.order=c.verb;
        a.target=c.target;
        a.goal=a.next;
        if (c.verb==Verb::move) a.goal=i<guards?formation(c.mask,i,c.cell):c.cell;
        if (c.verb==Verb::retreat) a.goal=home(i);
    }
    return true;
}

void Match::deploy() {
    const auto& op=rules();
    const int count=op.groups[waves];
    unsigned north=0,south=0;
    ++waves;
    arrival=0;
    record(Event::deploy,waves,count);
    for (int k=0;k<count;++k) {
        int row=2+3*k;
        if (op.industrial) row=(k%2?9:3)+(k/2-1);
        if (flank) row=height-1-row;
        // The player may already be at the entry point. Keep both ends
        // of each in-flight leg reserved when introducing new units.
        for (int j=0;j<2*height;++j) {
            Cell p{23+j/height,(row+j)%height};
            bool ok=true;
            for (int n=0;n<added;++n)
                if (pawns[n].alive() && (pawns[n].at==p || pawns[n].next==p)) ok=false;
            if (!ok) continue;
            const int id=added++;
            create(id,p);
            if (op.industrial) {
                const auto& ride=cpu.rear.vehicles().at(cpu.used++);
                auto& soldier=pawns[id];
                soldier.transport=ride.id;
                soldier.armored=ride.kind==depot::Product::tank;
                if (soldier.armored) soldier.hp+=10;
                (row<6?north:south)|=1u<<id;
            }
            break;
        }
    }
    assignGroup(north,4);
    assignGroup(south,8);
    second=waves<op.rounds()?clock()+op.interval:0;
}

// Called before the depot settles this step. Event timestamps denote
// the step being processed, including events observed before settlement.
void Match::triggers() {
    const Step now=clock()+1;
    auto edge=[&](Event e,int actor,int value) {
        events.push_back({now,unsigned(events.size())+1,e,actor,value});
        expose(events.back());
    };
    const auto& op=rules();
    execute(false);
    if (op.industrial) cpu.plan(now,op);
    if (pending) {
        pending=false;
        gate=!gate;
        edge(gate?Event::open:Event::close,0,credits());
        if (!gate) decision=0;
    }
    if (!gate || waves>=op.rounds() || arrival) return;
    if (op.industrial && !cpu.ready(op.groups[waves])) return;
    if (!decision && (!waves || now>=second)) decision=now+1;
    if (decision && now>=decision) {
        decision=0;
        if (!first) first=now;
        random^=random<<13; random^=random>>17; random^=random<<5;
        flank=int(random&1u);
        if (op.industrial) {
            int pressure=0;
            for (int i=0;i<guards;++i) if (spotted(Side::east,i))
                pressure+=pawns[i].at.y<6?1:-1;
            if (pressure) flank=pressure>0?1:0;
        }
        edge(Event::decide,waves+1,flank);
        arrival=now+1;
    }
}

int Match::nearest(int i,int range) const {
    int best=-1,distance=range*range+1;
    const auto here=pawns[i].at;
    for (int t=0;t<added;++t) if (legal(i,t)) {
        const int cost=dist(here,pawns[t].at);
        if (cost<distance && clearShot(here,pawns[t].at,range)) { distance=cost; best=t; }
    }
    return best;
}

// One simultaneous reservation round per beat. Traverse in compass order
// and keep the first hop to the closest reachable square, including when
// the requested target is a solid tower or an occupied enemy position.
void Match::advance(int i,Cell target) {
    auto& a=pawns[i];
    auto map=ground();
    map.edit(relay.x,relay.y,true);
    for (int j=0;j<added;++j) if (j!=i && pawns[j].alive()) {
        for (Cell c:{pawns[j].at,pawns[j].next}) map.edit(c.x,c.y,true);
    }
    std::array<bool,width*height> seen{};
    std::array<Cell,width*height> open{},hop{};
    int head=0,tail=1,best=dist(a.at,target);
    open[0]=a.at;
    seen[index(a.at)]=true;
    while (head<tail && best>0) {
        const Cell c=open[head++];
        for (Cell delta:ux::compass) {
            const Cell next{c.x+delta.x,c.y+delta.y};
            if (!map.open(next.x,next.y) || seen[index(next)] ||
                !map.clear(depot::pixel(c),depot::pixel(next),6)) continue;
            if (c==a.at) {
                const atlas::Body own{depot::pixel(c),depot::pixel(next),atlas::Kind::infantry,0};
                bool safe=true;
                for (int j=0;j<i;++j) if (pawns[j].alive()) {
                    const auto& b=pawns[j];
                    if (!atlas::safePair(own,{depot::pixel(b.at),depot::pixel(b.next),atlas::Kind::infantry,0}))
                        safe=false;
                }
                if (!safe) continue;
            }
            seen[index(next)]=true;
            open[tail++]=next;
            hop[index(next)]=c==a.at?next:hop[index(c)];
            const int d=dist(next,target);
            if (d<best) {
                best=d;
                a.next=hop[index(next)];
            }
        }
    }
}

void Match::engage() {
    std::array<int,maximum+1> damage{};
    for (int i=0;i<added;++i) {
        auto& a=pawns[i];
        if (!a.alive()) continue;
        if (a.reload) --a.reload;
        const bool blocked=a.waiting;
        a.waiting=false;
        auto walk=[&](Cell goal) {
            advance(i,goal);
            a.waiting=!a.moving();
            if (a.waiting && !blocked && rules().industrial) record(Event::blocked,i,0);
        };
        if (i>=guards && rules().industrial) march(i);
        if (a.order==Verb::move || a.order==Verb::retreat) {
            if (a.at!=a.goal) { walk(a.goal); continue; }
            a.order=Verb::hold;
        }
        const bool enemy=i>=guards;
        const int range=enemy?3:5;
        int target=a.target;
        if (enemy) {
            const int guard=nearest(i,4);
            target=guard<0?tower:guard;
            a.target=target;
        } else if (a.order!=Verb::attack || !legal(i,target)) {
            a.order=Verb::hold;
            a.target=-1;
            target=nearest(i,range);
        }
        if (!legal(i,target)) continue;
        const auto aim=target==tower?relay:pawns[target].at;
        if (!clearShot(a.at,aim,range)) {
            walk(aim);
            continue;
        }
        a.gait.facing=face(a.at,aim);
        if (a.reload) continue;
        a.reload=enemy?3:2;
        a.aim=aim;
        a.flashed=clock();
        damage[target]+=enemy?(target==tower?14:8):10;
        record(Event::shot,i,target);
    }
    // Every shot has been selected against the same start-of-beat roster.
    // Resolve the volley before removing targets so slot order cannot erase a shot.
    for (int i=0;i<added;++i) if (damage[i]) {
        auto& a=pawns[i];
        a.hp=std::max(0,a.hp-damage[i]);
        a.hit=clock();
        if (!a.alive()) {
            a.next=a.at;
            a.target=-1;
            record(Event::down,i,0);
        }
    }
    health=std::max(0,health-damage[tower]);
    for (int i=0;i<added;++i) {
        auto& a=pawns[i];
        if (a.alive() && a.target>=0 && !legal(i,a.target)) {
            a.target=i<guards?-1:tower;
            if (i<guards) a.order=Verb::hold;
        }
    }
}

void Match::tick() {
    if (result!=Outcome::active) return;
    const bool wasLinked=linked;
    triggers();
    economy.tick();
    if (rules().industrial) cpu.rear.tick();
    const bool incoming=arrival==clock();
    if (incoming) deploy();
    if (incoming || wasLinked!=linked) vision();
    const int part=int((clock()-1)%beat)+1;
    if (part==1) engage();
    for (int i=0;i<added;++i) {
        auto& a=pawns[i];
        if (!a.alive()) continue;
        if (a.moving()) {
            a.gait.begin({a.at,a.next,part,beat});
            if (part==beat) a.at=a.next;
        } else a.gait.rest(a.reload || a.order!=Verb::hold);
    }
    if (part==beat || part==1) vision();
    if (rules().hold && !linked) {
        bool present=false;
        for (int i=0;i<guards;++i) {
            const auto& a=pawns[i];
            if (a.alive() && !a.moving() && dist(a.at,outpost)<=1) present=true;
        }
        for (int i=guards;i<added;++i)
            if (pawns[i].alive() && dist(pawns[i].at,outpost)<=1) present=false;
        held=present?held+1:0;
        // Capture is observed by the task script on the following step.
    }
    execute(true);
}
}
