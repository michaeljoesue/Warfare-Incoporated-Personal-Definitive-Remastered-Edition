#include "wi/fleet.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <tuple>
#include <map>
#include <stdexcept>

namespace wi::atlas {
namespace {
constexpr int inf=10000000;
constexpr double tau=2*std::numbers::pi;
constexpr int dx[]={1,0,-1,0,1,-1,-1,1};
constexpr int dy[]={0,1,0,-1,1,1,-1,-1};
template<class F> void adjacent(const Terrain& field,int k,F visit) {
    int w=field.width(),x=k%w,y=k/w;
    for (int i=0;i<8;++i) {
        if (!field.open(x+dx[i],y+dy[i])) continue;
        if (i>=4 && (!field.open(x+dx[i],y) || !field.open(x,y+dy[i]))) continue;
        visit(k+dx[i]+w*dy[i]);
    }
}
}

double Timing::fraction(double offset) const {
    if (!duration) return 0;
    // Speed is constant within a tick and rises evenly from one to the
    // next: a quarter and three quarters of cruise for a two tick ramp.
    auto ramp=[](double t,int lost) {
        const double k=std::floor(t);
        return (k*k+(t-k)*(2*k+1))/(4*lost);
    };
    const double t=std::clamp(elapsed+offset,0.,double(duration));
    const double cruise=duration-entry-exit;
    if (t<2*entry) return ramp(t,entry)/cruise;
    if (duration-t<2*exit) return 1-ramp(duration-t,exit)/cruise;
    return (t-entry)/cruise;
}

namespace {
// The relative position is affine between ramp knots. Test its closest
// approach on every interval, including after the faster body stops.
bool timedPair(const Body& a,const Body& b,int radius) {
    auto gap=[](int x,int y,int u,int v) {
        return std::max(std::min(x,y),std::min(u,v))-std::min(std::max(x,y),std::max(u,v));
    };
    if (gap(a.start.x,a.end.x,b.start.x,b.end.x)>=radius ||
        gap(a.start.y,a.end.y,b.start.y,b.end.y)>=radius) return true;
    auto relative=[&](int t) {
        const double f=a.motion.fraction(t),g=b.motion.fraction(t);
        return std::pair{a.start.x-b.start.x+(a.end.x-a.start.x)*f-(b.end.x-b.start.x)*g,
                         a.start.y-b.start.y+(a.end.y-a.start.y)*f-(b.end.y-b.start.y)*g};
    };
    const int last=std::max(a.motion.remaining(),b.motion.remaining());
    auto [x,y]=relative(0);
    for (int t=0;t<last;) {
        int end=last;
        for (auto clock:{a.motion,b.motion}) {
            const int stop=clock.remaining();
            if (t>=stop) continue;
            end=std::min(end,stop);
            if (clock.elapsed+t<2*clock.entry || (clock.exit && stop-t<=2*clock.exit)) end=t+1;
            else if (clock.exit) end=std::min(end,stop-2*clock.exit);
        }
        auto [xx,yy]=relative(end);
        const double dx=xx-x,dy=yy-y,len=dx*dx+dy*dy;
        const double f=len?std::clamp(-(dx*x+dy*y)/len,0.,1.):0.;
        const double u=x+dx*f,v=y+dy*f;
        if (u*u+v*v+1e-8<radius*radius) return false;
        x=xx; y=yy; t=end;
    }
    return true;
}
}

bool safePair(const Body& a,const Body& b,int spare) {
    // A common monotone progress curve means the relative motion sweeps
    // exactly one segment. Test its minimum, including non-integral times.
    const int x=a.start.x-b.start.x,y=a.start.y-b.start.y;
    const int u=a.end.x-b.end.x-x,v=a.end.y-b.end.y-y;
    const int radius=a.radius()+b.radius()+1+spare;
    if (a.motion!=b.motion && (a.motion.elapsed || b.motion.elapsed || (a.moving() && b.moving())))
        return timedPair(a,b,radius);
    const int denom=u*u+v*v, dot=-x*u-y*v;
    if (dot<=0) return x*x+y*y>=radius*radius;
    if (dot>=denom) return separation(a.end,b.end)>=radius*radius;
    return std::int64_t(x*x+y*y-radius*radius)*denom>=std::int64_t(dot)*dot;
}

Fleet::Fleet(Terrain map): field(std::move(map)),ground(field),w(field.width()),h(field.height()),
    owner(w*h,-1),taken(w*h,0) {
    for (auto& o:orders) {
        o.bay.resize(w*h); o.step.resize(w*h); o.distance.resize(w*h);
    }
    queue.reserve(w*h);
}

bool Fleet::add(int x,int y,Kind type,int g) {
    if (stats.ticks || !field.open(x,y) || g<0 || g>1 || int(type)<0 || int(type)>3) return false;
    auto p=centre(x,y);
    if (owner[id(p)]>=0) return false;
    owner[id(p)]=int(cars.size());
    cars.push_back({p,p,type,g}); peer.push_back(-1);
    dirty=true;
    return true;
}

void Fleet::enlist(Point p,Kind type) {
    if (stats.ticks || p.x<0 || p.y<0 || !field.open(p.x/32,p.y/32)) throw std::logic_error("Atlas roster");
    const int i=int(cars.size());
    cars.push_back({p,p,type,0}); peer.push_back(-1);
    enter(i,id(p));
    dirty=true;
}

// A cell lists everybody whose leg begins there. At most one of them is at
// rest, and it comes first.
void Fleet::enter(int i,int k) {
    const int head=owner[k];
    if (head>=0 && !cars[head].moving()) { peer[i]=peer[head]; peer[head]=i; }
    else { peer[i]=head; owner[k]=i; }
}
void Fleet::leave(int i,int k) {
    if (owner[k]==i) owner[k]=peer[i];
    else for (int j=owner[k];j>=0;j=peer[j]) if (peer[j]==i) { peer[j]=peer[i]; break; }
    peer[i]=-1;
}

bool Fleet::order(int x,int y,int g) {
    if (!field.open(x,y) || g<0 || g>1) return false;
    if (orders[g].goal==y*w+x) return true;
    orders[g].goal=y*w+x; dirty=true; idle=false;
    ++stats.changes;
    return true;
}

void Fleet::stop(int g) {
    if (g<0 || g>1) return;
    orders[g].goal=-1; dirty=true; idle=false;
}
bool Fleet::translate(int x,int y,int g) {
    if (duration || g<0 || g>1 || orders[0].goal>=0 || orders[1].goal>=0 ||
        x<-3 || x>3 || y<-3 || y>3 || (!x && !y) || x*x+y*y>9) return false;
    std::fill(taken.begin(),taken.end(),0);
    priority.clear();
    for (int i=0;i<int(cars.size());++i) if (cars[i].group==g) {
        Point p=cars[i].start;
        if (!field.open(p.x/32+x,p.y/32+y)) return false;
        priority.push_back(i);
    }
    if (priority.empty()) return false;
    auto along=[&](int i) { return cars[i].start.x*x+cars[i].start.y*y; };
    std::sort(priority.begin(),priority.end(),[&](int a,int b) {
        return std::pair{along(a),a}>std::pair{along(b),b};
    });
    const int before=stats.follows;
    for (int i:priority) {
        Point p=cars[i].start;
        if (!reserve(i,id(p)+x+y*w)) {
            for (auto& a:cars) a.end=a.start;
            stats.follows=before;
            return false;
        }
    }
    for (int i:priority)
        cars[i].turn=std::remainder(std::atan2(double(y),double(x))-cars[i].facing,tau);
    duration=24; dirty=false; idle=false;
    ++stats.cycles;
    stats.moving=int(priority.size()); stats.arrived=stats.ordered=stats.unreachable=0;
    escape.clear(); single.clear(); yielding=-1;
    return true;
}

Point Fleet::target(int g) const {
    return g<0 || g>1 || orders[g].goal<0 ? Point{-1,-1}:pos(orders[g].goal);
}
bool Fleet::toggle(int x,int y) {
    if (x<0 || y<0 || x>=w || y>=h) return false;
    const bool closing=field.open(x,y);
    if (closing) {
        field.edit(x,y,true);
        for (const auto& car:cars) if (!field.clear(car.start,car.end,car.radius())) {
            field.edit(x,y,false);
            return false;
        }
    } else field.edit(x,y,false);
    dirty=true; idle=false;
    ++stats.edits;
    return true;
}

void Fleet::dispatch(const std::vector<Request>& batch,Pullout& pullout) {
    if (stats.ticks || batch.size()!=cars.size() || !live.empty())
        throw std::logic_error("Atlas dispatch requires a fresh roster");
    using Key=std::tuple<int,int,int,int,int,bool>;
    std::map<Key,int> groups;
    live=batch;
    seats.resize(cars.size()); fresh.assign(cars.size(),0);
    rolling.assign(cars.size(),0); course.assign(cars.size(),0);
    for (int i=0;i<int(cars.size());++i) seats[i]=id(cars[i].start);
    for (int i=0;i<int(cars.size());++i) {
        auto& a=cars[i];
        const auto& r=live[i];
        if (r.goal< -1 || r.goal>=w*h || r.reach<0 || r.reach>16 ||
            r.width<1 || r.width>w || r.height<1 || r.height>h)
            throw std::invalid_argument("Atlas order");
        if (r.press<0 || r.press>hold || (r.soft && r.goal>=0)) throw std::invalid_argument("Atlas claim");
        if (r.speed<1 || r.speed>256 || r.committed< -1 || r.committed>=w*h)
            throw std::invalid_argument("Atlas motion");
        if (r.nimble && a.start!=r.from) throw std::logic_error("Atlas place");
        if (r.committed>=0) {
            a.end=r.nimble?r.to:pos(r.committed); a.motion=r.motion;
            if (a.motion.remaining()<=0 || !a.moving()) throw std::logic_error("Invalid committed leg");
        }
        Key key{r.goal,r.reach,r.width,r.height,r.team,r.tiles};
        const int g=groups.emplace(key,int(groups.size())).first->second;
        if (g>=int(orders.size())) {
            auto& o=orders.emplace_back();
            o.bay.resize(w*h); o.step.resize(w*h); o.distance.resize(w*h);
        }
        orders[g].goal=r.goal; a.group=g; a.wait=r.waited;
    }
    for (int i=0;i<int(cars.size());++i) leave(i,seats[i]);
    for (int i=0;i<int(cars.size());++i) enter(i,seats[i]);
    strength.assign(orders.size(),0); places.assign(orders.size(),{});
    lead.assign(orders.size(),inf);
    pressed.assign(cars.size(),0); claim.assign(w*h,-1);
    for (int i=0;i<int(cars.size());++i) {
        const int g=cars[i].group;
        ++strength[g]; lead[g]=std::min(lead[g],i);
        pressed[i]=live[i].goal>=0?std::max(0,live[i].press-1):0;
    }
    // A stopped leader reserves its cell but the centre of its formation
    // is still a valid search origin. Build surrounding bays before making
    // parked bodies into hard walls for routing.
    buildBays();
    for (int i=0;i<int(cars.size());++i) if (const auto& a=cars[i];
        !a.moving() && orders[a.group].goal<0 && !live[i].soft && a.start==pos(seats[i]))
        field.edit(seats[i]%w,seats[i]/w,true);
    for (const auto& [key,g]:groups) {
        auto& o=orders[g];
        const auto [goal,r,bw,bh,side,tiles]=key;
        o.crowd=!r && goal>=0 && strength[g]>1;
        if (!r || goal<0) continue;
        // All valid firing, harvesting or capture positions are equivalent.
        std::fill(o.bay.begin(),o.bay.end(),0);
        const int x=goal%w,y=goal/w;
        for (int j=y-r;j<y+bh+r;++j) for (int i=x-r;i<x+bw+r;++i) {
            if (!field.open(i,j)) continue;
            if (square(i-std::clamp(i,x,x+bw-1))+square(j-std::clamp(j,y,y+bh-1))<=r*r+(tiles?r:0))
                o.bay[j*w+i]=1;
        }
    }
    if (pullout.member>=0 && pullout.member<int(cars.size()) &&
        live[pullout.member].goal>=0) {
        yielding=pullout.member; escape=pullout.path;
    }
    tick();
    if (yielding>=0 && !escape.empty()) {
        // A new order may have sent the driver elsewhere meanwhile.
        const Point at=cars[yielding].end,on=pos(escape.back());
        if (std::abs(at.x/32-on.x/32)>1 || std::abs(at.y/32-on.y/32)>1) { yielding=-1; escape.clear(); }
    }
    pullout={yielding,escape};
}

// Places are only ever traded inwards. A driver who has come in never has
// to leave again, so the number still outside cannot go up and down.
bool Fleet::deeper(const Order& o,int from,int to) {
    return !o.crowd || !o.bay[from] || (o.bay[to] && o.rest[to]<o.rest[from]);
}

bool Fleet::settled(int i) const {
    const auto& o=orders[cars[i].group];
    const int k=seat(i);
    return o.bay[k] && (!o.crowd || o.rest[k]<=o.distance[k] || !deeper(o,k,o.step[k]));
}

bool Fleet::parked(int i) const {
    const auto& a=cars.at(i);
    return !a.moving() && orders[a.group].bay[seat(i)]!=0 && (!nimble(i) || a.start==pos(seat(i)));
}

void Fleet::buildBays() {
    dirty=false; escape.clear(); yielding=-1;
    single.clear(); current=-1;
    stats.ordered=0;
    std::fill(taken.begin(),taken.end(),0);
    for (int i=0;i<int(cars.size());++i) {
        if (orders[cars[i].group].goal<0) taken[seat(i)]=1;
        else ++stats.ordered;
    }
    for (int g=0;g<int(orders.size());++g) {
        auto& o=orders[g];
        std::fill(o.bay.begin(),o.bay.end(),0);
        if (o.goal<0 || !field.open(o.goal%w,o.goal/w)) continue;
        // Coming within reach of a place does not book it.
        if (!live.empty() && live[lead[g]].reach) continue;
        int left=int(std::count_if(cars.begin(),cars.end(),[g](const auto& a){return a.group==g;}));
        std::fill(o.distance.begin(),o.distance.end(),inf);
        queue.clear(); queue.push_back(o.goal); o.distance[o.goal]=0;
        for (std::size_t i=0;i<queue.size() && left;++i) {
            int k=queue[i];
            if (!taken[k]) { o.bay[k]=1; taken[k]=1; --left; }
            adjacent(field,k,[&](int v) {
                if (o.distance[v]==inf) {
                    o.distance[v]=o.distance[k]+1;
                    queue.push_back(v);
                }
            });
        }
    }
    if (live.empty() && cars.size()==1 && stats.ordered) {
        const auto& a=cars[0];
        single=Navigator(field,a.radius()).plan(a.start,target(a.group)).path;
        current=1;
    }
}

// Does anybody in this group have a decision to make now?
bool Fleet::waiting(int g) const {
    for (int i=0;i<int(cars.size());++i) if (cars[i].group==g) {
        const auto& a=cars[i];
        if (!a.moving() || (nimble(i) && (live[i].turned || a.motion.remaining()<=2*a.motion.exit+3))) return true;
    }
    return false;
}

// Build a shared descent field from unclaimed places. A place vacated in
// this round is eligible again on the next one. Idle obstacles are hard.
void Fleet::wave(Order& o) {
    if (!live.empty()) {
        // Opposing queues cost a little more than open ground, so columns
        // meeting in a wide pass peel into lanes instead of locking bumpers.
        // Resting allies are a last resort. They have to be asked to move.
        std::fill(o.distance.begin(),o.distance.end(),inf);
        // A straight step costs five and a diagonal one seven.
        constexpr int span=64;
        // Scratch space only. Nothing in it outlives the call.
        static thread_local std::array<std::vector<int>,span> ring;
        static thread_local std::vector<unsigned char> toll,awaited;
        static thread_local std::vector<int> depth;
        static thread_local std::vector<std::pair<int,int>> free;
        for (auto& r:ring) r.clear();
        int left=0;
        if (links.empty()) {
            links.resize(w*h);
            for (int k=0;k<w*h;++k) {
                const int x=k%w,y=k/w;
                for (int i=0;i<8;++i)
                    if (field.open(x+dx[i],y+dy[i]) && (i<4 || (field.open(x+dx[i],y) && field.open(x,y+dy[i])))) links[k]|=1<<i;
            }
        }
        const int near[]{1,w,-1,-w,1+w,w-1,-1-w,1-w};
        toll.assign(w*h,1); awaited.assign(w*h,0);
        int seeking=0;
        for (int i=0;i<int(cars.size());++i) {
            const auto& a=cars[i];
            if (&orders[a.group]!=&o) { if (!a.moving()) toll[seats[i]]=orders[a.group].goal<0?9:3; }
            else for (int k:{seats[i],id(a.end)}) if (!awaited[k]) { awaited[k]=1; ++seeking; }
        }
        if (o.crowd) {
            std::int64_t sx=0,sy=0; int outside=0;
            for (const auto& a:cars) if (&orders[a.group]==&o && !o.bay[id(a.end)]) { sx+=a.start.x; sy+=a.start.y; ++outside; }
            if (outside) o.middle={int(sx/outside),int(sy/outside)};
            auto& list=places[&o-orders.data()];
            list.clear();
            for (int k=0;k<w*h;++k) if (o.bay[k]) list.push_back(k);
            // Depth is the walk from the nearest driver still outside.
            o.rest.assign(w*h,0);
            depth.assign(w*h,-1);
            queue.clear();
            for (const auto& a:cars) {
                const int k=id(a.end);
                if (&orders[a.group]==&o && !o.bay[k] && depth[k]<0) { depth[k]=0; queue.push_back(k); }
            }
            int places=strength[&o-orders.data()],deepest=0;
            for (std::size_t i=0;i<queue.size() && places;++i) {
                const int k=queue[i];
                if (o.bay[k]) { --places; deepest=depth[k]; }
                for (int set=links[k];set;set&=set-1) {
                    const int v=k+near[std::countr_zero(unsigned(set))];
                    if (depth[v]<0) { depth[v]=depth[k]+1; queue.push_back(v); }
                }
            }
            for (int k=0;k<w*h;++k) if (o.bay[k] && depth[k]>=0) o.rest[k]=10*(deepest-depth[k]);
        }
        free.clear();
        for (int k=0;k<w*h;++k)
            if (o.bay[k] && (owner[k]<0 || &orders[cars[owner[k]].group]!=&o)) {
                free.push_back({o.crowd?std::max(0,o.rest[k]):0,k}); ++left;
            }
        std::sort(free.begin(),free.end());
        std::size_t opened=0;
        for (int d=0;left;++d) {
            auto& now=ring[d%span];
            for (;opened<free.size() && free[opened].first==d;++opened) {
                const int k=free[opened].second;
                if (d<o.distance[k]) { o.step[k]=k; o.distance[k]=d; now.push_back(k); } else --left;
            }
            for (std::size_t i=0;i<now.size();++i,--left) {
                const int k=now[i];
                if (o.distance[k]!=d) continue;
                // Nobody looks uphill, so stop once every driver is reached.
                if (awaited[k]) { awaited[k]=0; if (!--seeking) return; }
                const int rate=toll[k];
                for (int set=links[k];set;set&=set-1) {
                    const int side=std::countr_zero(unsigned(set)),v=k+near[side];
                    const bool slant=side>3;
                    const int next=d+rate*(slant?7:5);
                    if (next<o.distance[v]) {
                        o.distance[v]=next; o.step[v]=k;
                        ring[next%span].push_back(v); ++left;
                    } else if (slant && next==o.distance[v] && o.step[v]!=v) {
                        // Change lanes at once, side by side, rather than one
                        // after another at the corner.
                        o.step[v]=k;
                    }
                }
            }
            now.clear();
        }
        return;
    }
    std::fill(o.distance.begin(),o.distance.end(),inf);
    queue.clear();
    for (int k=0;k<w*h;++k)
        if (o.bay[k] && (owner[k]<0 || &orders[cars[owner[k]].group]!=&o)) {
            queue.push_back(k); o.step[k]=k; o.distance[k]=0;
        }
    for (std::size_t i=0;i<queue.size();++i) {
        const int k=queue[i];
        adjacent(field,k,[&](int v) {
            if (owner[v]>=0 && orders[cars[owner[v]].group].goal<0 && (live.empty() || !cars[owner[v]].moving())) return;
            if (o.distance[v]==inf) {
                o.distance[v]=o.distance[k]+1; o.step[v]=k; queue.push_back(v);
            }
        });
    }
}

bool Fleet::reserve(int i,int k,Point to) {
    Body& a=cars[i];
    if (nimble(i) && separation(a.start,to)>square(32*a.range())) return false;
    if (a.start==to || taken[k] || !(nimble(i)?ground:field).clear(a.start,to,a.radius())) return false;
    if (!live.empty()) {
        const auto& r=live[i];
        if ((r.goal<0 && !r.soft && !r.nimble) || a.moving()) return false;
        if (claim[k]>=0 && claim[k]!=a.group && senior(claim[k],a.group)) return false;
        const int units=int(std::lround(length(a.start,to)*8));
        // Bound reaction distance, not velocity. Even the slowest driver
        // may start a diagonal immediately.
        if (!r.nimble && units>std::max(362,r.speed*24)) return false;
        const double direction=std::atan2(double(to.y-a.start.y),double(to.x-a.start.x));
        const int bearing=(10+int(std::lround(direction*8/tau)))%8;
        const int turn=std::abs(bearing-r.heading);
        int entry=r.heading<0 || std::min(turn,8-turn)>=2;
        int exit=orders[a.group].bay[k] && orders[a.group].step[k]==k && !r.waypoint;
        if (r.nimble) {
            // Two parked owners never share a cell, however small they are.
            if (owner[k]>=0 && owner[k]!=i && !cars[owner[k]].moving()) return false;
            // Every leg ends in a full stop and is normally replaced before
            // its brakes come on. Sharp turns take speed off, reversing all.
            const int pull=std::array{1,1,2,2}[int(a.kind)];
            exit=pull; entry=pull;
            if (rolling[i]) {
                const double bend=std::abs(std::remainder(direction-course[i],tau));
                entry=bend<tau/7?0:bend<tau/3.5?(pull+1)/2:2*pull;
            }
            if (units<(entry+exit)*r.speed) { entry=std::min(entry,1); exit=1; }
        }
        int duration=std::max(4,(units-r.carry+r.speed-1)/r.speed+entry+exit);
        // A follower can enter a vacated cell on the same tick as its
        // leader, but never before the old logical occupant has left.
        if (!r.nimble && owner[k]>=0 && cars[owner[k]].moving())
            duration=std::max(duration,cars[owner[k]].motion.remaining());
        a.motion={duration,0,entry,exit};
    }
    a.end=to;
    const int x=a.start.x/32,y=a.start.y/32;
    // Both endpoints can move six tiles along either axis. Index every
    // initial position once instead of iterating all pairs per proposal.
    int left=std::max(0,std::min(x,k%w)-8),right=std::min(w-1,std::max(x,k%w)+8);
    int top=std::max(0,std::min(y,k/w)-8),bottom=std::min(h-1,std::max(y,k/w)+8);
    for (int yy=top;yy<=bottom;++yy) for (int xx=left;xx<=right;++xx) {
        for (int j=owner[yy*w+xx];j>=0;j=peer[j])
            if (i!=j && !safePair(a,cars[j],cars[j].moving()?spare:0)) { a.end=a.start; a.motion={}; return false; }
    }
    if (owner[k]>=0 && owner[k]!=i) ++stats.follows;
    taken[k]=1;
    if (!fresh.empty()) fresh[i]=1;
    return true;
}

// Legs are renewed shortly before the brakes would come on, or at once when
// the order has changed. A driver about to park is left alone.
bool Fleet::due(int i) const {
    const auto& a=cars[i];
    const auto& r=live[i];
    if (!r.nimble || !a.moving()) return false;
    if (r.turned) return true;
    if (r.goal<0 || i==yielding) return false;
    if (a.motion.remaining()>2*a.motion.exit+3) return false;
    const auto& o=orders[a.group];
    const int k=id(a.end);
    if (!o.bay[k] || a.end!=pos(k)) return true;
    return !r.waypoint && o.crowd && o.rest[k]>o.distance[k] && deeper(o,k,o.step[k]);
}

// Trade the rest of a leg for a better one. The old leg stays booked until
// the new one is safe, so a driver is never left without a way to stop.
bool Fleet::renew(int i) {
    auto& a=cars[i];
    const Body old=a;
    const int held=id(a.end);
    const double f=a.motion.fraction();
    a.start={a.start.x+int(std::lround((a.end.x-a.start.x)*f)),a.start.y+int(std::lround((a.end.y-a.start.y)*f))};
    a.end=a.start; a.motion={};
    const int was=seats[i],now=id(a.start);
    taken[held]=0;
    if (was!=now) { leave(i,was); seats[i]=now; enter(i,now); }
    course[i]=std::atan2(double(old.end.y-old.start.y),double(old.end.x-old.start.x));
    rolling[i]=1;
    const bool moved=orders[a.group].goal<0?halt(i):cruise(i,live[i].turned || old.motion.remaining()<=2*old.motion.exit+1);
    rolling[i]=0;
    if (!moved) {
        a=old; taken[held]=1;
        if (was!=now) { leave(i,now); seats[i]=was; enter(i,was); }
    }
    return moved;
}

// Coming into the open, everybody picks the farthest free place of its own
// file rather than all of them the same one.
Point Fleet::berth(int i,Point nearest) const {
    const auto& a=cars[i];
    const auto& o=orders[a.group];
    const Point goal=pos(o.goal);
    const double x=goal.x-o.middle.x,y=goal.y-o.middle.y,far=std::hypot(x,y);
    if (far<32*std::sqrt(double(strength[a.group]))) return nearest;
    auto file=[&](Point p){ return (x*(p.y-goal.y)-y*(p.x-goal.x))/far; };
    const double own=file(a.start);
    Point best=nearest;
    double least=inf;
    for (int k:places[a.group]) {
        if (taken[k] || (owner[k]>=0 && !cars[owner[k]].moving())) continue;
        const double cost=o.rest[k]*3.2+std::abs(file(pos(k))-own);
        if (cost<least && ground.clear(a.start,pos(k),a.radius())) { least=cost; best=pos(k); }
    }
    return best;
}

// Keep a comfortable distance while there is a choice.
bool Fleet::cruise(int i,bool waiting) {
    if (!rolling[i] && cars[i].wait) return glide(i);
    spare=comfort;
    const bool moved=glide(i);
    spare=0;
    return moved || (waiting && glide(i));
}

// Head straight for the farthest point of the shared descent in plain view.
bool Fleet::glide(int i) {
    const auto& a=cars[i];
    const auto& o=orders[a.group];
    const int start=seat(i);
    int k=start;
    if (o.distance[k]==inf) return false;
    chain.clear();
    for (int n=0;n<w+h && o.step[k]!=k;++n) { k=o.step[k]; chain.push_back(k); }
    if (chain.empty()) return rolling[i]?halt(i):a.start!=pos(k) && reserve(i,k);
    const bool whole=o.step[k]==k;
    int seen=int(chain.size())-1;
    while (seen>0 && !field.clear(a.start,pos(chain[seen]),a.radius())) seen-=seen>12?3:1;
    const bool last=whole && seen==int(chain.size())-1;
    const Point mark=last && o.crowd?berth(i,pos(k)):pos(chain[seen]);
    const double span=length(a.start,mark);
    const int far=a.range()*32;
    const double here=o.distance[start];
    for (int n=std::min(far,int(std::ceil(span/32))*32);n>=32;n-=n>64?32:16) {
        const bool ends=n>=span;
        Point to=ends?mark:Point{a.start.x+int(std::lround((mark.x-a.start.x)*n/span)),
                                 a.start.y+int(std::lround((mark.y-a.start.y)*n/span))};
        const int to_=id(to);
        if (to_==start && !ends) continue;
        // Keep to what the traffic field thinks of the way there.
        if (o.distance[to_]>=here || !deeper(o,start,to_)) continue;
        if (o.bay[to_] || (ends && last)) to=pos(to_);
        if (reserve(i,to_,to)) return true;
    }
    for (int n=std::min(int(chain.size()),a.range())-1;n>=0;--n)
        if (deeper(o,start,chain[n]) && reserve(i,chain[n])) return true;
    if (rolling[i]) return false;
    bool found=false;
    adjacent(field,start,[&](int v) {
        if (!found && o.distance[v]<o.distance[start] && deeper(o,start,v) && reserve(i,v)) found=true;
    });
    // Out of the neighbours' way while there is nowhere to go.
    return found || (a.start!=pos(start) && reserve(i,start));
}

// Stop in the nearest cell ahead, or else in this one.
bool Fleet::halt(int i) {
    const auto& a=cars[i];
    const int here=id(a.start);
    const double x=std::cos(course[i]),y=std::sin(course[i]);
    const int on=id({a.start.x+int(std::lround(x*24)),a.start.y+int(std::lround(y*24))});
    const Point c=pos(here);
    const bool ahead=(c.x-a.start.x)*x+(c.y-a.start.y)*y>=0;
    if (ahead && reserve(i,here)) return true;
    if (on!=here && on>=0 && on<w*h && ground.open(on%w,on/w) && reserve(i,on)) return true;
    return reserve(i,here);
}

// Preserve Navigator's first clear run wherever the fleet can reserve it.
// A moving neighbour may force the usual shared descent instead.
bool Fleet::steer(int i) {
    const auto& a=cars[i];
    const auto& o=orders[a.group];
    if (strength[a.group]!=1 || live[i].reach || !o.bay[o.goal]) return false;
    auto plan=Navigator(field,a.radius()).plan(a.start,pos(o.goal));
    if (plan.path.size()<2) return false;
    const auto end=plan.path[1];
    const double span=length(a.start,end);
    for (int n=std::min(a.range(),int(std::ceil(span/32)));n>0;--n) {
        double f=std::min(1.,32*n/span);
        int x=int(a.start.x+(end.x-a.start.x)*f)/32;
        int y=int(a.start.y+(end.y-a.start.y)*f)/32;
        int k=y*w+x;
        if (o.distance[k]<o.distance[id(a.start)] && reserve(i,k)) return true;
    }
    return false;
}

bool Fleet::advance(int i) {
    const auto& a=cars[i];
    const auto& o=orders[a.group];
    if (nimble(i)) return cruise(i,true);
    int start=id(a.start),k=start;
    const int d=o.distance[k];
    if (d==inf || o.step[k]==k) return false;
    if (!live.empty() && steer(i)) return true;
    int path[6],count=0;
    while (count<a.range() && o.step[k]!=k) {
        k=o.step[k];
        if (separation(a.start,pos(k))>square(a.range()*32)) break;
        path[count++]=k;
    }
    while (count) if (--count,deeper(o,start,path[count]) && reserve(i,path[count])) return true;
    // A different downhill neighbour can bypass a queue.
    bool found=false;
    adjacent(field,start,[&](int v) {
        if (!found && o.distance[v]<d && deeper(o,start,v) && reserve(i,v)) found=true;
    });
    return found;
}

// Move an internal vacancy through a chain of settled allies. In a shared
// order the slots are interchangeable. Every hop descends toward the hole.
bool Fleet::shift(int g,int car) {
    const auto& o=orders[g];
    const bool independent=car>=0;
    if (!independent) {
        for (int i:priority) if (cars[i].group==g) { car=i; break; }
    }
    if (car<0) return false;
    int k=seat(car);
    std::vector<int> chain;
    while (o.step[k]!=k) {
        if (independent && (taken[k] || owner[k]<0 || cars[owner[k]].moving() || cars[owner[k]].group!=g))
            return false;
        if (!deeper(o,k,o.step[k])) return false;
        chain.push_back(k); k=o.step[k];
    }
    if (independent && (taken[k] || owner[k]>=0)) return false;
    bool moved=false;
    for (auto it=chain.rbegin();it!=chain.rend();++it) {
        int j=owner[*it];
        if (j>=0 && cars[j].group==g && reserve(j,o.step[*it])) {
            ++stats.yields; moved=true;
        }
    }
    return moved;
}

// In a mutual standstill clear one opposing vehicle off the oldest
// blocked driver's approach. Back up as many cells as the pullout needs.
bool Fleet::passing() {
    if (yielding>=0 && !escape.empty()) {
        if (reserve(yielding,escape.back())) { escape.pop_back(); ++stats.yields; return true; }
        escape.clear();
    }
    yielding=-1;
    if (live.empty() && (orders[0].goal<0 || orders[1].goal<0)) return false;
    std::vector<unsigned char> lane(w*h);
    std::vector<int> back(w*h);
    for (int i:priority) {
        const auto& a=cars[i];
        auto& o=orders[a.group];
        int k=seat(i);
        if (o.distance[k]==inf || o.bay[k]) continue;
        int blocker=-1;
        std::fill(lane.begin(),lane.end(),0);
        for (;;) {
            lane[k]=1;
            int j=owner[k];
            if (j>=0 && !cars[j].moving() && cars[j].group!=a.group && blocker<0 && orders[cars[j].group].goal>=0) blocker=j;
            if (o.step[k]==k) break;
            k=o.step[k];
        }
        if (blocker<0) continue;
        const int start=seat(blocker);
        std::fill(back.begin(),back.end(),-1);
        queue.clear(); queue.push_back(start); back[start]=start;
        for (std::size_t j=0;j<queue.size();++j) {
            int v=queue[j];
            if (!lane[v]) {
                for (;v!=start;v=back[v]) escape.push_back(v);
                yielding=blocker;
                if (reserve(blocker,escape.back())) { escape.pop_back(); ++stats.yields; return true; }
                escape.clear(); yielding=-1;
                break;
            }
            adjacent(field,v,[&](int nb) {
                if (owner[nb]<0 && back[nb]<0) { back[nb]=v; queue.push_back(nb); }
            });
        }
    }
    return false;
}

bool Fleet::senior(int g,int other) const {
    const bool a=orders[g].goal>=0,b=orders[other].goal>=0;
    return a!=b?a:lead[g]<lead[other];
}

bool Fleet::pushable(int j,int g) const {
    const auto& a=cars[j];
    if (a.moving() || a.group==g) return false;
    if (orders[a.group].goal<0) return live[j].soft && live[j].team==live[lead[g]].team;
    // Settled cars wait only for their own stragglers. Holding the road
    // against everyone else would stop those stragglers from arriving.
    return senior(g,a.group) || orders[a.group].bay[seat(j)];
}

void Fleet::claimLanes() {
    for (int i:priority) if (pressed[i]>0) {
        const int g=cars[i].group;
        const auto& o=orders[g];
        int k=seat(i);
        for (int n=0;n<lane && o.step[k]!=k;++n) {
            k=o.step[k];
            if (claim[k]<0 || senior(g,claim[k])) claim[k]=g;
        }
    }
}

bool Fleet::push(int i) {
    auto& a=cars[i];
    const int g=a.group;
    const auto& o=orders[g];
    const int start=seat(i);
    if (o.distance[start]==inf || o.step[start]==start) return false;
    const int next=o.step[start],j=owner[next];
    if (j<0 || cars[j].moving()) return false;
    if (cars[j].group==g) {
        // Followers inherit the claim, so the column goes through together.
        pressed[i]=std::max(pressed[i],pressed[j]-1);
        return false;
    }
    if (!pushable(j,g)) return false;
    pressed[i]=hold;
    static constexpr int reach=600;
    std::vector<int> from(w*h,-1),open{next};
    from[next]=next; from[start]=start;
    int hole=-1,spare=-1;
    for (std::size_t n=0;n<open.size() && n<reach && hole<0;++n)
        adjacent(field,open[n],[&](int v) {
            if (hole>=0 || from[v]>=0) return;
            const int c=owner[v];
            if (c<0) {
                if (taken[v]) return;
                from[v]=open[n];
                if (claim[v]<0 || !senior(claim[v],cars[j].group)) hole=v;
                else if (spare<0) spare=v;
            } else if (pushable(c,g)) { from[v]=open[n]; open.push_back(v); }
        });
    // Back along the lane only where there is no lay-by to turn into.
    if (hole<0) hole=spare;
    if (hole<0) return false;
    bool moved=false;
    for (int v=hole;v!=next;v=from[v]) {
        const int kept=claim[v];
        claim[v]=-1;
        if (!reserve(owner[from[v]],v)) { claim[v]=kept; break; }
        claim[v]=kept;
        pressed[owner[from[v]]]=0;
        ++stats.yields; moved=true;
    }
    return reserve(i,next) || moved;
}

void Fleet::count() {
    stats.arrived=0;
    for (int i=0;i<int(cars.size());++i) {
        const auto& a=cars[i];
        const auto& o=orders[a.group];
        if (o.goal>=0 && !a.moving() && (live.empty() && cars.size()==1 ? a.start==pos(o.goal):o.bay[seat(i)]!=0))
            ++stats.arrived;
    }
}

void Fleet::begin() {
    if (dirty) buildBays();
    count();
    stats.unreachable=0;
    if ((!stats.ordered || stats.arrived==stats.ordered) && live.empty()) { idle=true; return; }
    ++stats.cycles;
    if (live.empty() && cars.size()==1) {
        if (current<0 || current>=int(single.size())) { stats.unreachable=1; idle=true; return; }
        cars[0].end=single[current++];
    } else {
        std::fill(taken.begin(),taken.end(),0);
        if (!live.empty()) for (const auto& a:cars) if (a.moving()) taken[id(a.end)]=1;
        for (int g=0;g<int(orders.size());++g) if (orders[g].goal>=0 && (live.empty() || waiting(g))) wave(orders[g]);
        priority.clear();
        for (int i=0;i<int(cars.size());++i) {
            const auto& a=cars[i];
            const auto& o=orders[a.group];
            if (a.moving()?!due(i):(nimble(i) && a.start!=pos(seat(i))?false:o.goal<0 || settled(i))) continue;
            if (o.goal<0) { priority.push_back(i); continue; }
            if (o.distance[seat(i)]==inf) ++stats.unreachable;
            if (o.distance[seat(i)]!=inf || (nimble(i) && !a.moving() && a.start!=pos(seat(i)))) priority.push_back(i);
        }
        const auto key=[&](int i) {
            const auto& a=cars[i];
            const bool claims=!live.empty() && pressed[i]>0;
            return std::tuple{claims?lead[a.group]:inf,orders[a.group].goal<0?0:orders[a.group].distance[seat(i)],-a.wait,i};
        };
        std::sort(priority.begin(),priority.end(),[&](int a,int b){return key(a)<key(b);});
        if (!live.empty()) claimLanes();
        bool any=false;
        const bool pulling=yielding>=0 && cars[yielding].moving();
        const bool escaping=!pulling && !escape.empty();
        if (escaping) any=passing();
        // A continued pullout must not cost a free driver elsewhere
        // a tick at the boundary between two reservations.
        if (!escaping || !live.empty()) {
            // Do not wait for the whole map to stall before freeing the
            // front row. Slide disjoint chains in parallel. A shared
            // interior car or claimed vacancy belongs to the first chain.
            for (int i:priority) {
                if (i==yielding || cars[i].moving()) continue;
                const int g=cars[i].group;
                auto& o=orders[g];
                if (o.goal<0 || settled(i)) continue;
                int next=o.step[seat(i)];
                if (o.bay[next] && owner[next]>=0 && cars[owner[next]].group==g)
                    any=shift(g,i) || any;
            }
            for (int i:priority) if (i!=yielding || cars[i].moving()) {
                if (cars[i].moving()?!fresh.empty() && !fresh[i] && live[i].nimble && renew(i):
                    orders[cars[i].group].goal<0 || settled(i) || (nimble(i) && orders[cars[i].group].distance[seat(i)]==inf)?
                    reserve(i,seat(i)):advance(i)) any=true;
            }
            if (!live.empty()) for (int i:priority)
                if (!cars[i].moving() && i!=yielding && (pressed[i]>0 || cars[i].wait>=patience) && push(i)) any=true;
            if (!pulling && !escaping && yielding>=0 && !live.empty() && any) {
                // Once the oncoming column has cleared the recess a remote
                // convoy should not force the yielding driver to wait.
                bool near=false;
                for (int j:priority) if (j!=yielding && cars[j].group!=cars[yielding].group &&
                    separation(cars[j].start,cars[yielding].start)<=square(3*32)) near=true;
                if (!near) { advance(yielding); yielding=-1; }
            }
            if (!any && !pulling && yielding>=0) {
                any=advance(yielding);
                yielding=-1;
            }
            if (!any && live.empty()) any=shift(0) || shift(1) || passing();
            if (!any && !live.empty()) {
                for (int g=0;g<int(orders.size()) && !any;++g)
                    if (strength[g]>1) any=shift(g);
                if (!any && !pulling) any=passing();
            }
        }
        if (!any) { idle=true; return; }
    }
    duration=24;
    for (auto& a:cars) {
        if (a.moving()) {
            ++stats.moving;
            if (cars.size()==1) duration=std::max(24,int(std::ceil(24*length(a.start,a.end)/(32*a.range()))));
            a.wait=0;
            int x=a.end.x-a.start.x,y=a.end.y-a.start.y;
            if (x && y && std::abs(x)!=std::abs(y)) ++stats.angled;
            a.turn=std::remainder(std::atan2(double(y),double(x))-a.facing,tau);
        } else if (orders[a.group].goal>=0 && !orders[a.group].bay[seat(int(&a-cars.data()))]) {
            a.wait+=duration;
            a.longest=std::max(a.longest,a.wait);
            stats.longest=std::max(stats.longest,a.wait);
        }
    }
    count();
}

void Fleet::tick() {
    ++stats.ticks;
    if (idle && !dirty) return;
    if (!duration) begin();
    if (!duration || ++elapsed<duration) return;
    duration=elapsed=stats.moving=0;
    for (auto& a:cars) owner[id(a.start)]=-1;
    for (int i=0;i<int(cars.size());++i) {
        auto& a=cars[i];
        a.start=a.end;
        a.facing=std::remainder(a.facing+a.turn,tau); a.turn=0;
        owner[id(a.start)]=i;
    }
    count();
    idle=!dirty && stats.arrived==stats.ordered;
}

double ease(double fraction) {
    const double u=std::clamp((fraction*24.-5.)/19.,0.,1.);
    return u*u*(3-2*u);
}
Pose Fleet::pose(int i) const {
    const auto& a=cars.at(i);
    if (!a.moving()) return {double(a.start.x),double(a.start.y),a.facing};
    const double u=std::clamp((elapsed-5.)/(duration-5.),0.,1.);
    const double t=u*u*(3-2*u);
    return {a.start.x+(a.end.x-a.start.x)*t,a.start.y+(a.end.y-a.start.y)*t,
            a.facing+a.turn*std::min(1.,elapsed/5.)};
}

std::uint64_t Fleet::hash() const {
    std::uint64_t key=14695981039346656037ull;
    auto put=[&](int value){key=(key^std::uint32_t(value))*1099511628211ull;};
    for (auto& row:field.rows()) for (char c:row) put(c);
    for (auto& o:orders) put(o.goal);
    put(elapsed); put(duration); put(dirty); put(idle); put(yielding);
    for (int k:escape) put(k);
    for (const auto& a:cars) {
        put(a.start.x); put(a.start.y); put(a.end.x); put(a.end.y);
        put(int(a.kind)); put(a.group); put(a.wait); put(a.longest);
    }
    return key;
}

Terrain landscape(int w,int h,unsigned seed) {
    if (w<36 || h<16 || w>256 || h>256) throw std::invalid_argument("Landscape size");
    std::vector<std::string> rows(h,std::string(w,'.'));
    const auto roll=[&](int n) { seed=seed*1664525u+1013904223u; return int((seed>>8)%unsigned(n)); };
    // Non-overlapping walls of different shapes. Each always leaves at
    // least one opening, but the planner is never told its position.
    for (int x=w/4+2;x<3*w/4-2;x+=6+roll(6)) {
        int a=roll(h-5)+1,b=roll(h-4),wide=1+roll(3),gap=1+roll(5);
        for (int y=0;y<h;++y) {
            if ((y>=a && y<a+gap) || (y>=b && y<b+3) || roll(16)==0) continue;
            for (int j=0;j<wide;++j) rows[y][x+j]='#';
        }
    }
    return Terrain(std::move(rows));
}

Fleet exercise(int n,unsigned seed,int active) {
    if (n<=0 || n>1000 || active>n) throw std::invalid_argument("Fleet size");
    if (active<0) active=n;
    int w=n<=100?80:n<=500?128:160,h=n<=100?44:n<=500?72:90;
    Fleet f(landscape(w,h,seed));
    // Spawn the stationary half behind the convoy in partial-load trials.
    for (int i=0;i<n;++i) {
        const int pitch=h-6;
        if (!f.add(w/4-2-i/pitch,3+i%pitch,Kind(i%4),i>=active))
            throw std::logic_error("Spawn");
    }
    if (active) f.order(w-6,h/2);
    return f;
}
}
