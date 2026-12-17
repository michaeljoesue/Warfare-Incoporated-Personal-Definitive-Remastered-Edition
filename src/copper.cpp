#include "wi/copper.hpp"
#include <algorithm>
#include <stdexcept>
namespace wi::copper {
namespace {
constexpr Cell directions[]{{1,0},{0,1},{-1,0},{0,-1},{1,1},{-1,1},{-1,-1},{1,-1}};
constexpr int index(Cell c) { return c.y*cols+c.x; }
atlas::Point px(Cell c) { return atlas::centre(c.x,c.y); }
bool pass(Cell c) { return terrain().open(c.x,c.y) && c!=hq[0] && c!=hq[1]; }
bool sight(Cell a,Cell b,int distance) {
    return squareDistance(a,b)<=distance*distance && terrain().clear(px(a),px(b),1);
}
bool occupied(const World& w,Cell c) {
    for (const auto& a:w.units) if (a.active() && (a.at==c || a.from==c || a.motor.to==c)) return true;
    return false;
}
Cell firstStep(const World& w,int id,Cell goal) {
    const Cell here=w.units[id].at;
    std::array<bool,cols*rows> seen{};
    std::array<Cell,cols*rows> todo{},first{};
    for (int j=0;j<total;++j) if (j!=id && w.units[j].active()) {
        seen[index(w.units[j].at)]=true;
        seen[index(w.units[j].from)]=true;
        if (w.units[j].motor.moving()) seen[index(w.units[j].motor.to)]=true;
    }
    todo[0]=here;
    seen[index(here)]=true;
    int best=squareDistance(here,goal),tail=1;
    Cell answer=here;
    for (int head=0;head<tail && best>0;++head) {
        const Cell p=todo[head];
        for (int k=0;k<(w.rule==Rule::cardinal?4:8);++k) {
            Cell v=directions[k],to{p.x+v.x,p.y+v.y};
            if (!pass(to) || seen[index(to)]) continue;
            if (k>=4) {
                const Cell u{p.x,to.y},b{to.x,p.y};
                if (!pass(u) || !pass(b) || (head==0 && (occupied(w,u) || occupied(w,b)))) continue;
            }
            if (!terrain().clear(px(p),px(to),8)) continue;
            seen[index(to)]=true;
            todo[tail++]=to;
            const auto step=first[index(to)]=head==0?to:first[index(p)];
            const int distance=squareDistance(to,goal);
            if (distance<best) { best=distance; answer=step; }
        }
    }
    return answer;
}
}
const atlas::Terrain& terrain() {
    static const auto map=[] {
        std::vector<std::string> field(rows,std::string(cols,'.'));
        for (int y=0;y<rows;++y) {
            if ((y<3 || y>5) && (y<9 || y>11)) field[y][12]='#';
            if (y<=1 || y>=13 || y==7) field[y][7]=field[y][17]='#';
            if (y==6 || y==8) field[y][10]=field[y][14]='#';
        }
        return atlas::Terrain(std::move(field));
    }();
    return map;
}
int squareDistance(Cell a,Cell b) { return atlas::square(a.x-b.x)+atlas::square(a.y-b.y); }
World::World(Rule rules,Word start):rule(rules),seed(start),random(start) {
    if (!seed || (rules!=Rule::cardinal && rules!=Rule::octile && rules!=Rule::drive)) throw std::invalid_argument("copper setup");
    for (int side=0;side<2;++side) for (int i=0;i<3;++i) {
        auto& a=units[side*capacity+i];
        a.serial=nextSerial++;
        a.hp=hull;
        a.target=a.from=a.at={side?20:4,4+3*i};
        if (rules==Rule::drive && side) a.motor.yaw=1800;
    }
}
Word World::live(int team) const {
    Word mask=0;
    for (int k=0;k<capacity;++k) if (units[capacity*team+k].active()) mask|=1u<<k;
    return mask;
}
bool World::sees(int team,Cell c) const {
    if (sight(hq[team],c,5)) return true;
    for (int k=0;k<2;++k) if (owner[k]==team && sight(pump[k],c,4)) return true;
    for (int i=team*capacity;i<(team+1)*capacity;++i)
        if (units[i].active() && sight(units[i].location(),c,6)) return true;
    return false;
}
bool World::issue(int team,Order verb,Word mask,Cell c) {
    if (result!=Result::live || team<0 || team>1 || verb>Order::append) return false;
    auto& b=base[team];
    if (verb>=Order::train && verb<=Order::automatic) {
        if (mask || c!=off) return false;
        if (verb==Order::automatic) { b.automatic=!b.automatic; return true; }
        if (verb==Order::cancel) {
            if (!b.queue) return false;
            b.credits+=price; b.spent-=price;
            if (!--b.queue) b.work=0;
            return true;
        }
        if (b.credits<price || b.queue>=4) return false;
        b.credits-=price; b.spent+=price; ++b.queue;
        return true;
    }
    if (!mask || (mask&~live(team))) return false;
    const bool waypoint=verb==Order::append;
    if ((verb==Order::move || waypoint)?!pass(c):c!=off) return false;
    if (waypoint) for (int k=0;k<capacity;++k) {
        const auto& a=units[team*capacity+k];
        if ((mask&(1u<<k)) && a.pending>=int(a.route.size())) return false;
    }
    std::array<bool,cols*rows> reserved{};
    for (int k=0;k<capacity;++k) if (mask&(1u<<k)) {
        auto& a=units[team*capacity+k];
        if (!waypoint) {
            a.pending=0; a.route={};
            a.job=verb;
            a.target=verb==Order::assault?hq[1-team]:a.at;
            a.motor.stoppedForFire=false;
            if (verb!=Order::move) continue;
        }
        Cell destSlot{};
        // Nearest distinct arrival cells, with a stable tie break.
        int best=100000;
        for (int y=0;y<rows;++y) for (int x=0;x<cols;++x) {
            Cell dest{x,y};
            if (!pass(dest) || reserved[index(dest)]) continue;
            int cost=squareDistance(dest,c)*1000+squareDistance(dest,a.at);
            if (cost<best) { best=cost; destSlot=dest; }
        }
        reserved[index(destSlot)]=true;
        if (waypoint && a.job==Order::move) a.route[a.pending++]=destSlot;
        else { a.job=Order::move; a.target=destSlot; a.motor.stoppedForFire=false; }
    }
    return true;
}
void World::produce(int team) {
    auto& b=base[team];
    if (tick%60==0) {
        const auto amount=2+5*int(std::count(owner.begin(),owner.end(),team));
        b.credits+=amount;
        b.earned+=amount;
    }
    if (b.automatic && !b.queue) issue(team,Order::train);
    if (!b.queue) return;
    if (b.work<buildTime) ++b.work;
    if (b.work<buildTime) return;
    for (int k=0;k<capacity;++k) {
        auto& a=units[team*capacity+k];
        if (a.active()) continue;
        for (const Cell d:directions) {
            const Cell c{hq[team].x+d.x,hq[team].y+d.y};
            if (occupied(*this,c) || !pass(c)) continue;
            a={}; a.serial=nextSerial++; a.hp=hull;
            a.from=a.at=a.target=c;
            if (rule==Rule::drive && team) a.motor.yaw=1800;
            --b.queue; ++b.built; b.work=0;
            return;
        }
        return;
    }
}
void World::think() {
    if (tick%60==1 && base[1].queue<1) issue(1,Order::train);
    if (tick==120) {
        random^=random<<13; random^=random>>17; random^=random<<5;
        issue(1,Order::move,1u<<(random&1?0:2),pump[random&1?0:1]);
    }
    if (tick>=nextRaid) {
        issue(1,Order::assault,live(1));
        nextRaid+=420;
    }
}
void World::capture() {
    for (int j=0;j<2;++j) {
        bool flags[2]{};
        for (int i=0;i<total;++i) if (units[i].active() && squareDistance(units[i].location(),pump[j])<=1)
            flags[i/capacity]=true;
        if (flags[0]==flags[1]) continue;
        control[j]=std::clamp(control[j]+(flags[0]?1:-1),-90,90);
        if (!control[j]) owner[j]=-1;
        if (control[j]==90) owner[j]=0;
        if (control[j]==-90) owner[j]=1;
    }
}
namespace {
void arrive(Vehicle& a) {
    if (a.job!=Order::move || a.at!=a.target || a.motor.moving()) return;
    if (!a.pending) { a.job=Order::hold; return; }
    a.target=a.route[0];
    for (int k=1;k<a.pending;++k) a.route[k-1]=a.route[k];
    a.route[--a.pending]={};
}
int bearing(Cell from,Cell to) {
    const int x=to.x-from.x,y=to.y-from.y;
    if (!x) return y>0?900:2700;
    if (!y) return x>0?0:1800;
    return y>0?(x>0?450:1350):(x>0?3150:2250);
}
}
void World::drive() {
    // Rotate arbitration priority so a stopped column gets turns at the merge.
    for (int k=0;k<total;++k) {
        const int id=(k+int(tick/beat))%total;
        auto& a=units[id];
        auto& m=a.motor;
        if (!a.active()) continue;
        if (!m.moving()) {
            arrive(a);
            if (a.job==Order::hold || (a.job==Order::assault && m.stoppedForFire)) {
                m.speed=0; m.wait=0; continue;
            }
            if (m.wait && m.wait%6) { ++m.wait; continue; }
            const Cell next=firstStep(*this,id,a.target);
            if (next==a.at) {
                if (!m.wait) ++m.yields;
                ++m.wait; m.speed=0;
                continue;
            }
            m.to=next;
            m.wait=0;
        }
        const int angle=bearing(a.at,m.to);
        const int delta=(angle-m.yaw+5400)%3600-1800;
        m.yaw=(m.yaw+3600+std::clamp(delta,-100,100))%3600;
        if (std::abs(delta)>100) { m.speed=std::max(0,m.speed-12); continue; }
        const int room=a.leg()-m.distance;
        const bool stop=a.job==Order::hold || m.to==a.target || m.stoppedForFire;
        m.speed=std::min(m.speed+7,68);
        if (stop) {
            // Discrete stopping distance for a braking rate of 10 units per tick.
            while (m.speed>1) {
                const int n=(m.speed+9)/10;
                if (n*m.speed-5*n*(n-1)<=room) break;
                --m.speed;
            }
        }
        m.distance+=std::min(room,m.speed);
        if (m.distance==a.leg()) {
            a.at=a.from=m.to;
            m.to=off; m.distance=0;
            if (stop) m.speed=0;
            arrive(a);
        }
    }
}
void World::fight() {
    // Acquire and fire against one common snapshot. No side gets first damage.
    std::array<int,total+2> damage{};
    std::array<bool,total> drive{};
    for (auto& a:units) a.from=a.at;
    for (int i=0;i<total;++i) {
        auto& a=units[i];
        if (!a.active()) continue;
        if (a.delay) --a.delay;
        const int team=i/capacity,other=1-team;
        arrive(a);
        const auto pos=a.location();
        int hit=-1,best=17;
        for (int j=other*capacity;j<(other+1)*capacity;++j) {
            const auto& enemy=units[j];
            if (!enemy.active()) continue;
            int dist=squareDistance(pos,enemy.location());
            if (dist<best && sight(pos,enemy.location(),4)) { best=dist; hit=j; }
        }
        if (hit<0 && sight(pos,hq[other],4)) hit=total+other;
        if (hit>=0 && !a.delay) {
            a.aim=hit>=total?hq[other]:units[hit].location();
            a.fired=tick; a.delay=2;
            damage[hit]+=hit>=total?16:20;
        }
        if (rule==Rule::drive) a.motor.stoppedForFire=a.job==Order::assault && hit>=0;
        drive[i]=a.job==Order::move || (a.job==Order::assault && hit<0);
    }
    for (int i=0;i<total;++i) {
        auto& a=units[i];
        if (damage[i]) { a.hp=std::max(0,a.hp-damage[i]); a.hit=tick; }
        if (rule!=Rule::drive && a.active() && drive[i]) a.at=firstStep(*this,i,a.target);
    }
    for (int k=0;k<2;++k) base[k].hp=std::max(0,base[k].hp-damage[total+k]);
}
void World::step() {
    if (result!=Result::live) return;
    ++tick;
    think();
    for (int k=0;k<2;++k) produce(k);
    if (tick%beat==1) fight();
    if (rule==Rule::drive) drive();
    capture();
    if (!base[0].hp || !base[1].hp)
        result=base[0].hp==base[1].hp?Result::draw:base[1].hp?Result::defeat:Result::victory;
    else if (tick>=limit) result=Result::draw;
}
Word Group::members(const World& w) const {
    Word mask=0;
    for (int i=0;i<capacity;++i) if (w.units[i].active() && w.units[i].serial==tags[i]) mask|=1u<<i;
    return mask;
}
void Group::assign(const World& w,Word mask) {
    for (int i=0;i<capacity;++i) tags[i]=(mask&(1u<<i)) && w.units[i].active()?w.units[i].serial:0;
}
bool Session::send(Order order,Word mask,Cell where) {
    if (orders.size()>=maxOrders || !world.issue(0,order,mask,where)) return false;
    orders.push_back({world.tick,order,mask,where});
    return true;
}
void Session::advance() {
    if (world.result!=Result::live) return;
    world.step();
    selected&=world.live();
    if (world.tick%100==0) checks.push_back(signature(world));
}
bool Session::playbackFrame(const Session& source) {
    if (world.tick>source.world.tick) return false;
    while (orders.size()<source.orders.size()) {
        const auto& cmd=source.orders[orders.size()];
        if (cmd.tick>world.tick) break;
        if (cmd.tick<world.tick || !send(cmd.verb,cmd.mask,cmd.position)) return false;
    }
    if (world.tick==source.world.tick) return world==source.world && orders==source.orders && checks==source.checks;
    if (world.result!=Result::live) return false;
    advance();
    return checks.size()<=source.checks.size() &&
           (checks.empty() || checks.back()==source.checks[checks.size()-1]);
}
}
