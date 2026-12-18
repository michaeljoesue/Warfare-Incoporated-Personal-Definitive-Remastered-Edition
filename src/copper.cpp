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
        if (a.at==c || a.motor.to==c) return true;
        // Everything a long leg sweeps is spoken for.
        if (a.motor.moving() && c.x>=std::min(a.at.x,a.motor.to.x) && c.x<=std::max(a.at.x,a.motor.to.x) &&
            c.y>=std::min(a.at.y,a.motor.to.y) && c.y<=std::max(a.at.y,a.motor.to.y)) return true;
    }
    return false;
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
World::World(Word start):seed(start),random(start) {
    if (!seed) throw std::invalid_argument("copper setup");
    for (int side=0;side<2;++side) for (int i=0;i<3;++i) {
        auto& a=units[side*capacity+i];
        a.serial=nextSerial++;
        a.hp=rules.unitHP;
        a.target=a.at={side?20:4,4+3*i};
        if (side) a.motor.yaw=1800;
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
            // Remove the last job. Only the active one has drawn installments.
            const int refund=b.queue==1?rules.paid(b.work):0;
            b.credits+=refund; b.spent-=refund;
            if (!--b.queue) b.work=0;
            return true;
        }
        if (b.queue>=rules.queueMax) return false;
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
    for (int k=0;k<capacity;++k) if (mask&(1u<<k)) {
        auto& a=units[team*capacity+k];
        if (!waypoint) {
            a.pending=0; a.route={};
            a.job=verb;
            a.target=verb==Order::assault?hq[1-team]:a.at;
            a.motor.stoppedForFire=false;
            if (verb!=Order::move) continue;
        }
        // Atlas spreads the group around one shared destination.
        if (waypoint && a.job==Order::move) a.route[a.pending++]=c;
        else { a.job=Order::move; a.target=c; a.motor.stoppedForFire=false; }
    }
    return true;
}
int World::income(int team) const {
    return rules.stipend+rules.well*int(std::count(owner.begin(),owner.end(),team));
}
void World::produce(int team) {
    auto& b=base[team];
    if (tick%60==0) {
        const auto amount=income(team);
        b.credits+=amount;
        b.earned+=amount;
    }
    if (b.automatic && !b.queue) issue(team,Order::train);
    if (!b.queue) return;
    if (b.work<rules.buildTicks) {
        const int charge=rules.paid(b.work+1)-rules.paid(b.work);
        if (b.credits<charge) return;
        b.credits-=charge; b.spent+=charge;
        ++b.work;
    }
    if (b.work<rules.buildTicks) return;
    for (int k=0;k<capacity;++k) {
        auto& a=units[team*capacity+k];
        if (a.active()) continue;
        for (const Cell d:directions) {
            const Cell c{hq[team].x+d.x,hq[team].y+d.y};
            if (occupied(*this,c) || !pass(c)) continue;
            a={}; a.serial=nextSerial++; a.hp=rules.unitHP;
            a.at=a.target=c;
            if (team) a.motor.yaw=1800;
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
        nextRaid+=960;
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
// The same dispatcher as the Sandbox. Legs are committed on the original
// 80 ms updates and drawn at 60 Hz in between.
void World::atlasStep() {
    const bool update=(tick*5)/24!=((tick-1)*5)/24;
    if (update) {
        for (auto& a:units) if (a.active() && a.motor.moving()) {
            auto& m=a.motor;
            if (++m.clock.elapsed<m.clock.duration) continue;
            a.at=m.to; m.to=off; m.distance=m.speed=0; m.clock={};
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
            r.speed=a.hp*2<rules.unitHP?11:16;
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
void World::fight() {
    // Acquire and fire against one common snapshot. No side gets first damage.
    Volley<total+2> damage;
    for (int i=0;i<total;++i) {
        auto& a=units[i];
        if (!a.active()) continue;
        if (a.delay) --a.delay;
        const int team=i/capacity,other=1-team;
        const auto pos=a.location();
        int hit=-1,best=rules.range*rules.range+1;
        for (int j=other*capacity;j<(other+1)*capacity;++j) {
            const auto& enemy=units[j];
            if (!enemy.active()) continue;
            int dist=squareDistance(pos,enemy.location());
            if (dist<best && sight(pos,enemy.location(),rules.range)) { best=dist; hit=j; }
        }
        if (hit<0 && sight(pos,hq[other],rules.range)) hit=total+other;
        if (hit>=0 && !a.delay) {
            a.aim=hit>=total?hq[other]:units[hit].location();
            a.fired=tick; a.delay=rules.reload;
            damage[hit]+=hit>=total?rules.vsBase:rules.vsUnit;
        }
        a.motor.stoppedForFire=a.job==Order::assault && hit>=0;
    }
    for (int i=0;i<total;++i) {
        auto& a=units[i];
        if (damage[i]) { a.hp=damage.remaining(i,a.hp); a.hit=tick; }
    }
    for (int k=0;k<2;++k) base[k].hp=damage.remaining(total+k,base[k].hp);
}
void World::step() {
    if (result!=Result::live) return;
    ++tick;
    think();
    for (int k=0;k<2;++k) produce(k);
    fight();
    atlasStep();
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
    if (world.seed!=source.world.seed || world.tick>source.world.tick) return false;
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
