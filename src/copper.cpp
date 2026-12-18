#include "wi/copper.hpp"
#include <algorithm>
#include <stdexcept>
#include <map>
#include <numbers>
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
    for (const auto& a:w.units) if (a.active()) {
        if (a.at==c || a.from==c || a.motor.to==c) return true;
        // Everything a long leg sweeps is spoken for.
        if (w.rule==Rule::modern && a.motor.moving() && c.x>=std::min(a.at.x,a.motor.to.x) && c.x<=std::max(a.at.x,a.motor.to.x) &&
            c.y>=std::min(a.at.y,a.motor.to.y) && c.y<=std::max(a.at.y,a.motor.to.y)) return true;
    }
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
    if (!seed || (rules!=Rule::cardinal && rules!=Rule::octile && !motorized(rules))) throw std::invalid_argument("copper setup");
    const auto cfg=config();
    for (auto& b:base) { b.hp=cfg.baseHP; b.credits=cfg.start; }
    if (profiled(rule)) nextRaid=1800;
    for (int side=0;side<2;++side) for (int i=0;i<3;++i) {
        auto& a=units[side*capacity+i];
        a.serial=nextSerial++;
        a.hp=config().unitHP;
        a.target=a.from=a.at={side?20:4,4+3*i};
        if (motorized(rule) && side) a.motor.yaw=1800;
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
        const auto cfg=config();
        if (verb==Order::cancel) {
            if (!b.queue) return false;
            // Remove the last job. Only the active one has drawn installments.
            const int refund=cfg.installments?(b.queue==1?cfg.paid(b.work):0):cfg.cost;
            b.credits+=refund; b.spent-=refund;
            if (!--b.queue) b.work=0;
            return true;
        }
        if (b.queue>=cfg.queueMax) return false;
        if (!cfg.installments) {
            if (b.credits<cfg.cost) return false;
            b.credits-=cfg.cost; b.spent+=cfg.cost;
        }
        ++b.queue;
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
        if (rule==Rule::modern) {
            // Atlas spreads the group around one shared destination.
            if (waypoint && a.job==Order::move) a.route[a.pending++]=c;
            else { a.job=Order::move; a.target=c; a.motor.stoppedForFire=false; }
            continue;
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
int World::income(int team) const {
    const auto cfg=config();
    return cfg.stipend+cfg.well*int(std::count(owner.begin(),owner.end(),team));
}
void World::produce(int team) {
    const auto cfg=config();
    auto& b=base[team];
    if (tick%60==0) {
        const auto amount=income(team);
        b.credits+=amount;
        b.earned+=amount;
    }
    if (b.automatic && !b.queue) issue(team,Order::train);
    if (!b.queue) return;
    if (b.work<cfg.buildTicks) {
        if (cfg.installments) {
            const int charge=cfg.paid(b.work+1)-cfg.paid(b.work);
            if (b.credits<charge) return;
            b.credits-=charge; b.spent+=charge;
        }
        ++b.work;
    }
    if (b.work<cfg.buildTicks) return;
    for (int k=0;k<capacity;++k) {
        auto& a=units[team*capacity+k];
        if (a.active()) continue;
        for (const Cell d:directions) {
            const Cell c{hq[team].x+d.x,hq[team].y+d.y};
            if (occupied(*this,c) || !pass(c)) continue;
            a={}; a.serial=nextSerial++; a.hp=config().unitHP;
            a.from=a.at=a.target=c;
            if (motorized(rule) && team) a.motor.yaw=1800;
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
        nextRaid+=profiled(rule)?960:420;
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
// The same dispatcher as the Sandbox. Legs are committed on the original
// 80 ms updates and drawn at 60 Hz in between.
void World::atlasStep() {
    const bool update=(tick*5)/24!=((tick-1)*5)/24;
    if (update) {
        for (auto& a:units) if (a.active() && a.motor.moving()) {
            auto& m=a.motor;
            if (++m.clock.elapsed<m.clock.duration) continue;
            a.at=a.from=m.to; m.to=off; m.distance=m.speed=0; m.clock={};
        }
        static const auto ground=[] {
            auto map=terrain();
            for (auto c:hq) map.edit(c.x,c.y,true);
            return map;
        }();
        atlas::Fleet fleet(ground);
        std::vector<atlas::Request> batch;
        std::vector<int> ids;
        atlas::Pullout retreat;
        bool wanted=false;
        for (int i=0;i<total;++i) {
            const auto& a=units[i];
            const auto& m=a.motor;
            if (!a.active()) continue;
            if (!fleet.add(a.at.x,a.at.y,atlas::Kind::heavy)) throw std::logic_error("copper roster");
            atlas::Request r;
            if (a.job==Order::move) r.goal=index(a.target);
            // Any cell two from the HQ will do, all are well inside gun range.
            if (a.job==Order::assault && !m.stoppedForFire) { r.goal=index(hq[1-i/capacity]); r.reach=2; }
            r.team=i/capacity; r.tiles=true; r.waited=int(m.wait); r.carry=m.carry;
            r.speed=a.hp*2<config().unitHP?11:16;
            r.heading=((m.yaw+225)/450+2)%8;
            r.press=r.goal>=0?m.press:0;
            r.waypoint=a.pending>0;
            if (m.moving()) { r.committed=index(m.to); r.motion=m.clock; }
            r.soft=r.goal<0 && !m.moving();
            if (int(a.serial)==escape.member) retreat={int(ids.size()),escape.path};
            wanted|=r.goal>=0;
            ids.push_back(i); batch.push_back(r);
        }
        if (wanted) {
            fleet.dispatch(batch,retreat);
            escape=retreat.member<0?atlas::Pullout{}:
                atlas::Pullout{int(units[ids[retreat.member]].serial),std::move(retreat.path)};
            // An order is finished by all of its vehicles together.
            std::map<std::pair<int,int>,bool> pending;
            for (int k=0;k<int(ids.size());++k)
                if (batch[k].goal>=0 && !batch[k].reach && !fleet.parked(k)) pending[{batch[k].team,batch[k].goal}]=true;
            for (int k=0;k<int(ids.size());++k) {
                auto& a=units[ids[k]];
                auto& m=a.motor;
                const auto& b=fleet.units()[k];
                if (!m.moving() || batch[k].goal>=0) m.press=fleet.pressure(k);
                if (m.moving()) continue;
                if (b.moving()) {
                    m.to={b.end.x/32,b.end.y/32}; m.clock=b.motion; m.wait=0;
                    const int cruise=b.motion.duration-b.motion.entry-b.motion.exit;
                    m.carry=std::clamp(m.carry+cruise*batch[k].speed-
                        int(std::lround(atlas::length(b.start,b.end)*8)),0,batch[k].speed-1);
                    continue;
                }
                m.speed=0;
                if (batch[k].goal<0) { m.wait=0; m.press=0; continue; }
                if (!batch[k].reach && fleet.parked(k)) {
                    m.wait=0;
                    if (pending.contains({batch[k].team,batch[k].goal})) continue;
                    if (!a.pending) { a.job=Order::hold; a.target=a.at; m.press=0; }
                    else {
                        a.target=a.route[0];
                        for (int j=1;j<a.pending;++j) a.route[j-1]=a.route[j];
                        a.route[--a.pending]={};
                    }
                } else if (!batch[k].reach || !fleet.parked(k)) {
                    if (!m.wait) ++m.yields;
                    ++m.wait;
                }
            }
        } else {
            escape={};
            for (auto& a:units) if (a.active() && !a.motor.moving()) { a.motor.wait=0; a.motor.press=0; }
        }
    }
    const double between=(tick*5%24)/24.;
    for (auto& a:units) if (a.active() && a.motor.moving()) {
        auto& m=a.motor;
        const int was=m.distance;
        m.distance=std::max(was,std::min(a.leg()-1,int(std::lround(a.leg()*m.clock.fraction(between)))));
        m.speed=m.distance-was;
        const int angle=(int(std::lround(std::atan2(m.to.y-a.at.y,m.to.x-a.at.x)*1800/std::numbers::pi))+3600)%3600;
        const int delta=(angle-m.yaw+5400)%3600-1800;
        m.yaw=(m.yaw+3600+std::clamp(delta,-100,100))%3600;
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
    const auto cfg=config();
    Volley<total+2> damage;
    std::array<bool,total> drive{};
    for (auto& a:units) a.from=a.at;
    for (int i=0;i<total;++i) {
        auto& a=units[i];
        if (!a.active()) continue;
        if (a.delay) --a.delay;
        const int team=i/capacity,other=1-team;
        if (rule!=Rule::modern) arrive(a);
        const auto pos=a.location();
        int hit=-1,best=cfg.range*cfg.range+1;
        for (int j=other*capacity;j<(other+1)*capacity;++j) {
            const auto& enemy=units[j];
            if (!enemy.active()) continue;
            int dist=squareDistance(pos,enemy.location());
            if (dist<best && sight(pos,enemy.location(),cfg.range)) { best=dist; hit=j; }
        }
        if (hit<0 && sight(pos,hq[other],cfg.range)) hit=total+other;
        if (hit>=0 && !a.delay) {
            a.aim=hit>=total?hq[other]:units[hit].location();
            a.fired=tick; a.delay=cfg.reload;
            damage[hit]+=hit>=total?cfg.vsBase:cfg.vsUnit;
        }
        if (motorized(rule)) a.motor.stoppedForFire=a.job==Order::assault && hit>=0;
        drive[i]=a.job==Order::move || (a.job==Order::assault && hit<0);
    }
    for (int i=0;i<total;++i) {
        auto& a=units[i];
        if (damage[i]) { a.hp=damage.remaining(i,a.hp); a.hit=tick; }
        if (!motorized(rule) && a.active() && drive[i]) a.at=firstStep(*this,i,a.target);
    }
    for (int k=0;k<2;++k) base[k].hp=damage.remaining(total+k,base[k].hp);
}
void World::step() {
    if (result!=Result::live) return;
    ++tick;
    think();
    for (int k=0;k<2;++k) produce(k);
    if (profiled(rule) || tick%beat==1) fight();
    if (rule==Rule::modern) atlasStep();
    else if (motorized(rule)) drive();
    capture();
    if (!base[0].hp || !base[1].hp)
        result=basesLeft(base[0].hp>0,base[1].hp>0);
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
    if (world.rule!=source.world.rule || world.seed!=source.world.seed || world.tick>source.world.tick) return false;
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
